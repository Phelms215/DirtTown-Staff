#include "depot.h"
#include "base/file.h"
#include "core.h"
#include "game/game.h"
#include "routes.h"
#include "road/pilot.h"
#include "work/crew.h"
#include "work/show.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

namespace depot {
using namespace core;
using namespace work;
constexpr int LIMIT = 20;                                          // vehicles the game allows on a map
constexpr int AT_ONCE = 2;                                         // deliveries on the map at the same time
constexpr double GATE_REACH = 18;                                  // m around the gate in which one can load up

static Rigs rigs;
static std::vector<std::string> can_make;

// ---- what the things that are ordered look like. Their files are found and read on a thread of its own: some are big
class Looks {
public:
    void Start(std::vector<std::filesystem::path> where) { std::thread([this, where] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); Run(where); }).detach(); started = true; }
    bool Ask(const std::string& item) {                            // true: it is known by now what there is to know
        if (!started) return true;
        const std::lock_guard<std::mutex> l(lock); const auto [i, fresh] = all.try_emplace(item); if (fresh) { wants.push_back(item); wake.notify_one(); } return i->second.done;
    }
    std::shared_ptr<const Body> Of(const std::string& item) { const std::lock_guard<std::mutex> l(lock); const auto i = all.find(item); return i == all.end() ? nullptr : i->second.body; }
private:
    struct One { bool done = false; std::shared_ptr<const Body> body; };
    void Run(const std::vector<std::filesystem::path>& where) {
        namespace fs = std::filesystem; std::map<std::string, std::vector<std::string>> files; const auto S = [](const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); };
        try {
            for (const fs::path& top : where) {
                std::error_code e; int seen = 0;
                for (fs::recursive_directory_iterator i(top, fs::directory_options::skip_permission_denied, e), end; !e && i != end && seen < 200000; i.increment(e), seen++) {
                    std::error_code no; if (i->is_directory(no)) { if (i.depth() > 6 || S(i->path().filename()) == "sites") i.disable_recursion_pending(); continue; }
                    if (i->path().extension() == L".toml") files[S(i->path().stem())].push_back(S(i->path()));
                }
            }
        } catch (const std::exception&) {}                         // what was found until then will do
        for (;;) {
            std::string item; { std::unique_lock<std::mutex> l(lock); wake.wait(l, [&] { return !wants.empty(); }); item = wants.front(); wants.pop_front(); }
            std::shared_ptr<Body> b; std::string why = "no file of it was found";
            try { for (const std::string& f : files[item]) { auto n = std::make_shared<Body>(); if (work::Read(f, item, n.get(), &why)) { b = n; break; } } } catch (const std::exception& x) { why = x.what(); b = nullptr; }
            if (b) ml->Log(MOD, "%s is %.1f x %.1f m: it comes %s", item.c_str(), b->Wide(), b->Long(), Fits(*b) ? "on a truck" : b->rig.gas.empty() ? "without a truck, it is too big for one" : "on its own wheels"); else ml->Log(MOD, "%s comes in a crate: %s", item.c_str(), why.c_str());
            const std::lock_guard<std::mutex> l(lock); all[item] = { true, b };
        }
    }
    std::mutex lock; std::condition_variable wake; std::map<std::string, One> all; std::deque<std::string> wants; bool started = false;
};
static Looks& looks = *new Looks;                                  // never taken down: the thread may outlive everything else
static const Rig* DrivesIn(const std::string& item) {                   // how it is driven, when it comes in by itself
    if (const Rig* r = rigs.Of(item)) return r;
    static std::map<std::string, Rig> found; const auto b = looks.Of(item); if (!b || Fits(*b) || b->rig.gas.empty()) return nullptr;
    return &(found[item] = b->rig);
}
static bool TooBig(const std::string& item) { const auto b = looks.Of(item); return b && !Fits(*b) && !DrivesIn(item); }
static Flag flags[FLAGS];
const Flag& Place(Which w) { return flags[w]; }
static uintptr_t open_site = 0;
static double player[3];
static bool on_foot = false;

// ---- the ground is looked at a little in each tick, and a thread of its own finds the ways over it
struct Survey { road::Land land; std::vector<road::Round> rounds; unsigned when = 0; };      // when: it was begun
static std::shared_ptr<const Survey> seen;                         // the last whole one
static struct { bool on = false; Survey s; size_t at = 0; std::vector<char> road; } looking;
static void StartLooking(uintptr_t site) {
    game::Extent e;
    if (looking.on || !game::Extents(site, &e)) return;
    looking.on = true; looking.at = 0; looking.s = {}; looking.s.when = ticks;
    road::Land& l = looking.s.land;
    l.cell = std::max(1., std::ceil(std::max(e.x1 - e.x0, e.z1 - e.z0) / 1200));
    l.x0 = e.x0; l.z0 = e.z0; l.w = (int)std::floor((e.x1 - e.x0) / l.cell); l.h = (int)std::floor((e.z1 - e.z0) / l.cell);
    l.y.assign((size_t)l.w * (size_t)l.h, 0); l.kind.assign(l.y.size(), road::OFF);
    looking.road.assign(32, 0);
    for (int m = 0; m < 32; m++) {
        const std::string n = game::MaterialName(site, m);
        for (const char* w : { "asphalt", "concrete", "gravel", "road", "paving" }) if (n.find(w) != std::string::npos) looking.road[(size_t)m] = 1;
    }
}
static void KeepLooking(uintptr_t site) {
    if (!looking.on) return;
    road::Land& l = looking.s.land;
    const auto from = std::chrono::steady_clock::now();
    while (looking.at < l.y.size()) {
        for (int k = 0; k < 64 && looking.at < l.y.size(); k++, looking.at++) {
            const size_t i = looking.at;
            const double x = l.X((int)i), z = l.Z((int)i);
            const float g = game::Ground(site, x, z);
            if (!std::isfinite(g)) continue;
            l.y[i] = g;
            const int top = game::Top(site, x, z);
            l.kind[i] = game::Water(site, x, z) > g + .3f ? road::WATER : top >= 0 && looking.road[(size_t)top] ? road::ROAD : road::GROUND;
        }
        if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() > 1) return;
    }
    for (const game::Trunk& t : game::Trees(site)) looking.s.rounds.push_back({ t.x, t.z, .35 });
    for (const game::Stone& s : game::Stones(site))                // those that lie on the ground, not in a bed
        if (const float g = game::Ground(site, s.x, s.z); s.high > .15 && std::isfinite(g) && s.y - s.high < g + .5) looking.s.rounds.push_back({ s.x, s.z, std::min(s.r, 4.) });
    seen = std::make_shared<const Survey>(std::move(looking.s));
    looking.on = false;
}
static struct Thinker {
    struct Job { int who; unsigned number; road::Question q; std::shared_ptr<const Survey> on; std::vector<road::Box> boxes; };
    std::mutex lock;
    std::condition_variable news;
    std::deque<Job> jobs;
    std::map<int, std::pair<unsigned, road::Answer>> told;
    bool started = false;
    void Run() {
        for (;;) {
            Job j;
            { std::unique_lock<std::mutex> l(lock); news.wait(l, [&] { return !jobs.empty(); }); j = std::move(jobs.front()); jobs.pop_front(); }
            road::Answer a;
            try { a = road::Think(j.q, j.on->land, j.boxes, j.on->rounds); } catch (const std::exception&) { a = {}; a.why = "the way could not be worked out"; }
            const std::lock_guard<std::mutex> l(lock);
            told[j.who] = { j.number, std::move(a) };
        }
    }
    void Add(Job j) {
        const std::lock_guard<std::mutex> l(lock);
        if (!started) { started = true; std::thread([this] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); Run(); }).detach(); }
        std::erase_if(jobs, [&](const Job& o) { return o.who == j.who; });
        jobs.push_back(std::move(j));
        news.notify_all();
    }
}& thinker = *new Thinker;                                         // never taken down: the thread may outlive everything else

// ---- what stands on the map
struct Standing { uintptr_t m; road::Box box; std::string name; double high; };
static std::vector<Standing> standing;
struct Cover { unsigned when = 0; bool known = false; float e[4] = { -1, 1, -1, 1 }; };
static std::map<uintptr_t, Cover> covers;                          // asked for anew every few seconds: arms and buckets move
static bool Person(const char* n) { return strstr(n, "walker") || strstr(n, "avatar"); }
static void LookAround(uintptr_t site) {
    standing.clear();
    char n[96];
    double at[3], yaw, up;
    std::set<uintptr_t> here;
    for (size_t i = 0; i < game::Machines(site); i++) {
        const uintptr_t m = game::Machine(site, i);
        if (!m || !game::Name(m, n, sizeof n) || Person(n) || !game::Where(m, at) || !game::Stands(m, &yaw, &up)) continue;
        here.insert(m);
        Cover& c = covers[m];
        if (!c.known || ticks - c.when > 180 + i % 60) { c.known = true; c.when = ticks; if (float e[4]; game::Footprint(site, i, e)) std::copy(e, e + 4, c.e); }
        const float g = game::Ground(site, at[0], at[2]);
        Standing s{ m, { at[0], at[2], yaw, {} }, n, std::isfinite(g) ? at[1] - g : 0 };
        std::copy(c.e, c.e + 4, s.box.e);
        standing.push_back(s);
    }
    std::erase_if(covers, [&](const auto& c) { return !here.count(c.first); });
}
static bool InTheWay(const Standing& s, uintptr_t without) { return s.m != without && s.high < 2.5; }

// ---- orders that are not Economy's: a test, or another mod's
struct Own { Order order; void (*done)(uint32_t, int, double); bool test; };
static std::map<uint32_t, Own> own;
constexpr uint32_t OURS = 0x40000000u;                             // their numbers start here, Economy's at 1
static uint32_t next_own = OURS;
static void Done(uint32_t id, bool delivered, double left) {
    const auto o = own.find(id);
    if (o == own.end()) return;
    const Own was = o->second;
    own.erase(o);                                                  // first: the owner may send the next one at once
    if (was.done) was.done(id, delivered, left);
}
static uintptr_t SetDown(uintptr_t site, const std::string& item, double x, double z, double yaw) {      // a thing of our own orders, as near as there is room
    const int i = game::Make(site, item.c_str());
    const uintptr_t m = i < 0 ? 0 : game::Machine(site, (size_t)i);
    if (!m) return 0;
    if (Founded()) eco->Paid(m);
    float e[4] = { -1, 1, -1, 1 };
    game::Footprint(site, (size_t)i, e);
    const double r = std::hypot(std::max(std::fabs(e[0]), std::fabs(e[1])), std::max(std::fabs(e[2]), std::fabs(e[3])));
    for (double d = 0; d <= 6; d += 1.5) for (int a = 0; a < (d > 0 ? 8 : 1); a++) {
        const double px = x + d * std::sin(a * road::PI / 4), pz = z + d * std::cos(a * road::PI / 4);
        const float g = game::Ground(site, px, pz);
        if (!std::isfinite(g) || std::hypot(player[0] - px, player[2] - pz) < r + .5) continue;
        if (std::any_of(standing.begin(), standing.end(), [&](const Standing& s) { return InTheWay(s, m) && road::Away(s.box, px, pz) < r + .2; })) continue;
        if (game::Put(site, i, px, g + .1, pz, (float)yaw)) return m;
    }
    char why[128];
    game::SendBack(site, i, why, sizeof why);
    return 0;
}

// ---- the game, as a delivery sees it
struct Real : Yard {
    uintptr_t site = 0;
    struct Asked { unsigned number = 0, when = 0; bool sent = false; road::Question q; };
    std::map<int, Asked> asks;
    unsigned numbers = 0;
    std::map<int, uintptr_t> truck_of;                             // by whose way it is: their own truck does not stand in it
    struct Moves { double x, z, speed; unsigned when; };
    std::map<uintptr_t, Moves> moves;                              // how fast each of our trucks goes, from where it was a tick ago
    std::map<uintptr_t, game::Control> control;                    // what each is to do in this tick

    static uintptr_t M(work::Truck t) { return (uintptr_t)t; }
    void Clear() { asks.clear(); truck_of.clear(); moves.clear(); control.clear(); site = 0; }

    void Ask(int who, const road::Question& q) override { Asked& a = asks[who]; a = {}; a.number = ++numbers; a.q = q; a.when = ticks; }
    void Tick() {
        for (auto& [who, a] : asks) {
            if (a.sent) continue;
            if (!seen || ticks - seen->when > 60 * 60) StartLooking(site);      // the ground changes while one digs. A look takes a while on a large map: until then the last one has to do
            if (!seen) continue;
            a.sent = true;
            std::vector<road::Box> boxes;
            const auto t = truck_of.find(who);
            for (const Standing& s : standing) if (InTheWay(s, t == truck_of.end() ? 0 : t->second)) boxes.push_back(s.box);
            thinker.Add({ who, a.number, a.q, seen, std::move(boxes) });
        }
    }
    bool Told(int who, road::Answer* out) override {
        const auto a = asks.find(who);
        if (a == asks.end() || !a->second.sent) return false;
        const std::lock_guard<std::mutex> l(thinker.lock);
        const auto t = thinker.told.find(who);
        if (t == thinker.told.end() || t->second.first != a->second.number) return false;
        *out = std::move(t->second.second);
        thinker.told.erase(t); asks.erase(a);
        return true;
    }

    bool Free(const Rig& r, const road::Pose& p) override {
        const double sn = std::sin(p.yaw), cs = std::cos(p.yaw);
        for (const Standing& s : standing) for (double v = -r.truck.tail; v <= r.truck.nose; v += 1) if (InTheWay(s, 0) && road::Away(s.box, p.x + sn * v, p.z + cs * v) < r.truck.half + .4) return false;
        return std::hypot(player[0] - p.x, player[2] - p.z) > std::max(r.truck.nose, r.truck.tail) + 2;
    }
    work::Truck Make(const Rig& r, const road::Pose& p, std::string* why) override {
        if (game::Vehicles(site) >= LIMIT) { *why = "there are " + std::to_string(LIMIT) + " vehicles on the map, and the game allows no more"; return 0; }
        double top = -1e9;                                         // the highest ground under it
        const double sn = std::sin(p.yaw), cs = std::cos(p.yaw);
        for (const double u : { -r.truck.half, 0., r.truck.half }) for (const double v : { -r.truck.tail * .8, 0., r.truck.nose * .8 })
            if (const float g = game::Ground(site, p.x + u * cs + v * sn, p.z - u * sn + v * cs); std::isfinite(g)) top = std::max(top, (double)g);
        const int i = top > -1e8 ? game::Make(site, r.item.c_str()) : -1;
        const uintptr_t m = i < 0 ? 0 : game::Machine(site, (size_t)i);
        if (!m) { *why = "the game did not let the truck come"; return 0; }
        char no[128];
        if (Founded()) {                                           // it is not the company's: it must neither be paid for nor kept
            const uint32_t tag = eco->Tag(m);
            if (!tag) { game::SendBack(site, i, no, sizeof no); *why = "the truck could not be told from one of yours"; return 0; }
            eco->Paid(m); eco->SetNote(tag, "staff", "delivery");
        }
        if (!game::Put(site, i, p.x, top + .15, p.z, (float)p.yaw)) { game::SendBack(site, i, no, sizeof no); *why = "the truck could not be set down"; return 0; }
        ml->Log(MOD, "%s comes in at %.0f %.0f", r.item.c_str(), p.x, p.z);
        return m;
    }
    bool Take(work::Truck t) override {
        const int i = game::Number(site, M(t));
        if (i < 0) return true;
        if (game::Load(site, M(t)) > 0) game::Fill(site, M(t), 0, 0, false);
        char why[128] = "";
        const bool gone = game::SendBack(site, i, why, sizeof why);
        static unsigned said = 0;
        if (!gone && (!said || ticks - said > 1800)) { said = ticks; ml->Log(MOD, "the game does not take the truck back: %s", *why ? why : "it did not say why"); }
        return gone;
    }
    bool There(work::Truck t) override { return game::Number(site, M(t)) >= 0; }
    bool Look(work::Truck t, road::State* s) override {
        double at[3];
        if (!game::Where(M(t), at) || !game::Stands(M(t), &s->yaw, &s->up)) return false;
        s->x = at[0]; s->z = at[2];
        const auto [i, fresh] = moves.try_emplace(M(t), Moves{ s->x, s->z, 0, ticks });
        Moves& m = i->second;
        if (m.when != ticks) {
            const double v = ((s->x - m.x) * std::sin(s->yaw) + (s->z - m.z) * std::cos(s->yaw)) / (DT * (ticks - m.when));
            m.speed = std::fabs(v) > 60 ? 0 : m.speed + (v - m.speed) * .3;      // it was set down elsewhere
            m.x = s->x; m.z = s->z; m.when = ticks;
        }
        s->speed = m.speed;
        return true;
    }
    bool Taken(work::Truck t) override { return ml->Controlled(site) == M(t); }
    road::Around Around(work::Truck t) override {
        road::Around a;
        if (double at[3]; game::Where(M(t), at)) for (const Standing& s : standing) if (InTheWay(s, M(t)) && std::hypot(s.box.x - at[0], s.box.z - at[2]) < 60) a.boxes.push_back(s.box);
        a.person = on_foot; a.px = player[0]; a.pz = player[2];
        return a;
    }
    game::Control& Of(work::Truck t, const Rig& r) {
        const auto [i, fresh] = control.try_emplace(M(t));
        game::Control& c = i->second;
        if (!fresh) return c;
        c.kind = !r.gas.empty() ? game::NAMED : r.tracks ? game::OWN_TRACKS : game::OWN_WHEELS;
        if (c.kind != game::NAMED) return c;
        const std::string* names[5] = { &r.gas, &r.steer, &r.brake, &r.tip, &r.tailgate };
        for (int k = 0; k < 5; k++) c.at[k] = game::ControlOf(M(t), *names[k]);
        return c;
    }
    void Drive(work::Truck t, const Rig& r, const road::Input& in) override { game::Control& c = Of(t, r); c.gas = in.gas; c.steer = in.steer; c.brake = in.brake; }
    void Tip(work::Truck t, const Rig& r, float up, float gate) override { game::Control& c = Of(t, r); c.tip = up; c.gate = gate; }
    void Send() { for (const auto& [m, c] : control) game::Drive(m, c); control.clear(); }
    double Load(work::Truck t) override { return game::Load(site, M(t)); }
    bool Fill(work::Truck t, const std::string& material, double m3) override {
        const int k = m3 > 0 ? game::Material(site, material.c_str()) : 0;
        return k >= 0 && game::Fill(site, M(t), k, m3, false);
    }
    double Eye(work::Truck t) override { double at[3]; return game::Where(M(t), at) ? std::hypot(at[0] - player[0], at[2] - player[2]) : 1e9; }

    uintptr_t Deliver(const Order& o, double x, double z, double yaw, bool exact) {
        if (o.id >= OURS) { const uintptr_t m = SetDown(site, o.item, x, z, yaw); if (m) Done(o.id, true, 0); return m; }
        char why[160] = "";
        const uintptr_t m = Carries() ? eco->Deliver(o.id, x, z, (float)yaw, exact, why, sizeof why) : 0;
        if (!m && *why) ml->Log(MOD, "%s was refused: %s", o.title.c_str(), why);
        return m;
    }
    bool Drop(const Order& o, double x, double z, double yaw) override { return Deliver(o, x, z, yaw, false) != 0; }
    work::Truck Bring(const Order& o, const road::Pose& p, Rig* r) override {
        const uintptr_t m = Deliver(o, p.x, p.z, p.yaw, true);
        if (const Rig* k = m ? DrivesIn(o.item) : nullptr) *r = *k;
        return m;
    }
    void Delivered(const Order& o, double m3) override {
        if (o.id < OURS) { if (Carries()) eco->Tipped(o.id, m3); return; }
        const auto i = own.find(o.id);
        if (i != own.end() && (i->second.order.left -= m3) < 1e-6) Done(o.id, true, 0);
    }
    void GiveBack(const Order& o) override {
        if (o.id < OURS) { if (Carries()) eco->GiveBack(o.id); return; }
        const auto i = own.find(o.id);
        if (i != own.end() && i->second.test && o.sort != LOOSE) SetDown(site, o.item, o.at[0], o.at[1], 0);      // loose material of a test cost nothing, and is not poured
        Done(o.id, false, o.left);
    }
    void Say(const std::string& s) override { core::Say(s); }
};
static Real& yard = *new Real;

// ---- deliveries
struct Queued { Order order; double tons; bool alone = false; unsigned since = ticks; };
static std::vector<std::unique_ptr<Trip>> trips;
static std::vector<std::unique_ptr<Haul>> hauls;
static std::deque<Queued> queue;                                   // no truck yet
static std::vector<Queued> fetch;                                  // the player picks them up
static int next_who = 1;
static unsigned last_in = 0;                                       // when the last order came in
static const Rig* RigFor(Order* o, double tons) {                  // may turn a machine that nobody can drive into goods
    if (o->sort == MACHINE) {
        if (const Rig* r = DrivesIn(o->item)) return r;                 // it comes on its own wheels
        o->sort = GOODS;
    }
    return rigs.For(o->sort, o->sort == LOOSE ? o->left : tons, can_make);
}
static int Take(uintptr_t site, const EconomyOrder* e) {           // Economy asks, once for each order
    if (!e || site != open_site || !game::Drives() || !Yes("deliveries come by truck")) return 0;
    Order o;
    o.id = e->id; o.item = e->item; o.title = e->title && *e->title ? e->title : e->item; o.left = e->left; o.at[0] = e->at[0]; o.at[1] = e->at[1];
    o.sort = e->sort == ECONOMY_LOOSE ? LOOSE : e->sort == ECONOMY_MACHINE ? MACHINE : GOODS;
    if (o.id >= OURS || !RigFor(&o, e->kg / 1000) || (o.sort == LOOSE && game::Material(site, o.item.c_str()) < 0)) return 0;
    if (o.sort == LOOSE) { char s[32]; snprintf(s, sizeof s, "%.0f m3 of ", o.left); o.title = s + o.title; }
    queue.push_back({ o, e->kg > 0 ? e->kg / 1000 : .5, e->sort == ECONOMY_MACHINE });
    if (o.sort != LOOSE) looks.Ask(o.item);
    last_in = ticks;
    return 1;
}
void Join() { if (Carries()) eco->Carries(MOD, &Take); }
static void Next() {                                               // the next truck, when there is room for one
    if (queue.empty() || (int)trips.size() >= AT_ONCE || std::any_of(trips.begin(), trips.end(), [](const auto& t) { return t->phase == Trip::WAIT || t->phase == Trip::GATE; })) return;
    if (Queued& q = queue.front(); q.order.sort != LOOSE) {
        if (!looks.Ask(q.order.item) && ticks - q.since < 1800) return;      // its files are being read
        if (q.alone && TooBig(q.order.item)) { const Order o = q.order; queue.pop_front(); core::Say(o.title + " is too big for a truck: it is set down for you"); yard.GiveBack(o); return; }
        if (q.alone && DrivesIn(q.order.item)) q.order.sort = MACHINE;
    }
    if (flags[DROP].set) for (Queued& q : queue) if (q.order.sort != LOOSE && q.order.id < OURS) { q.order.at[0] = flags[DROP].x; q.order.at[1] = flags[DROP].z; }      // a loose load has a flag of its own
    std::vector<Order> along;
    if (queue.front().order.sort == GOODS && !queue.front().alone) {      // one truck for as much as it takes. Economy hands over one order a second: wait until all of them are there
        const Rig* big = rigs.For(GOODS, 1e9, can_make);
        std::vector<Lot> waits;
        for (const Queued& q : queue) waits.push_back({ q.tons, q.order.at[0], q.order.at[1], q.alone || q.order.sort != GOODS });
        const std::vector<size_t> on = Together(waits, big ? big->tons : 0);
        if (ticks - last_in < 180 && on.size() < MOST_ON) return;
        for (size_t i = on.size(); i-- > 1;) { along.push_back(queue[on[i]].order); queue.front().tons += queue[on[i]].tons; queue.erase(queue.begin() + (ptrdiff_t)on[i]); }
        std::reverse(along.begin(), along.end());
    }
    Queued q = queue.front();
    queue.pop_front();
    const Rig* r = RigFor(&q.order, q.tons);
    if (!r) { yard.GiveBack(q.order); for (const Order& o : along) yard.GiveBack(o); return; }
    trips.push_back(std::make_unique<Trip>(next_who++, q.order, *r, 3));
    trips.back()->Mark(flags[GATE].set, flags[GATE].x, flags[GATE].z);
    for (const Order& o : along) trips.back()->Add(o);
    core::Say(trips.back()->Title() + (along.empty() ? " is on its way" : " are on their way, on one truck"));
}
std::vector<Waiting> Orders() {
    std::vector<Waiting> v;
    for (const auto& t : trips) {
        v.push_back({ t->What().id, t->What().title, t->Doing(), t->What().sort, t->What().left, t->truck != 0, false });
        for (const Order& o : t->More()) v.push_back({ o.id, o.title, t->phase == Trip::TIP ? "on the truck" : t->Doing(), o.sort, o.left, t->truck != 0, false });
    }
    for (const Queued& q : queue) v.push_back({ q.order.id, q.order.title, "waits for a truck", q.order.sort, q.order.left, false, false });
    for (const Queued& q : fetch) v.push_back({ q.order.id, q.order.title, "waits for you where trucks come in", q.order.sort, q.order.left, false, true });
    return v;
}
static uint32_t Add(const Order& order, void (*done)(uint32_t, int, double), bool test, std::string* why) {
    Order o = order;
    if (!open_site) { *why = "No map is open"; return 0; }
    if (!game::Drives()) { *why = "Trucks cannot be driven just now: mods/modloader.log says why"; return 0; }
    if (o.sort == LOOSE && game::Material(open_site, o.item.c_str()) < 0) { *why = "This map has no " + o.item; return 0; }
    if (o.sort != LOOSE && std::find(can_make.begin(), can_make.end(), o.item) == can_make.end()) { *why = "The game has no " + o.item; return 0; }
    if (!RigFor(&o, .5)) { *why = "There is no truck that brings this"; return 0; }
    o.id = next_own++;
    own[o.id] = { o, done, test };
    queue.push_back({ o, .5, order.sort == MACHINE });
    last_in = ticks;
    return o.id;
}
uint32_t Send(const std::string& mod, const Order& o, void (*done)(uint32_t, int, double), std::string* why) {
    const uint32_t id = Add(o, done, false, why);
    ml->Log(MOD, "%s sends %s: %s", mod.c_str(), o.title.c_str(), id ? "taken on" : why->c_str());
    return id;
}
bool Test(std::string* why) {
    if (!flags[DROP].set) { *why = "Put down the delivery flag first: " + Key("delivery flag"); return false; }
    const std::string s = Setting("test order");                   // "gravel 10": so many m3 of it. "excavator": one of those
    const size_t k = s.rfind(' ');
    const double m3 = k == std::string::npos ? 0 : atof(s.c_str() + k);
    Order o;
    o.item = m3 > 0 ? s.substr(0, k) : s; o.title = m3 > 0 ? s.substr(k + 1) + " m3 of " + o.item : o.item;
    o.sort = m3 > 0 ? LOOSE : rigs.Of(o.item) ? MACHINE : GOODS; o.left = m3 > 0 ? std::min(m3, 100.) : 1; o.at[0] = flags[DROP].x; o.at[1] = flags[DROP].z;
    return Add(o, nullptr, true, why) != 0;
}
void Cancel(uint32_t id) {
    for (auto& t : trips) if (t->Cancel(yard, id)) return;
    const auto from = [&](auto& list) {
        for (size_t i = 0; i < list.size(); i++) if (list[i].order.id == id) { const Order o = list[i].order; list.erase(list.begin() + (ptrdiff_t)i); yard.GiveBack(o); return true; }
        return false;
    };
    if (!from(queue)) from(fetch);
}
void CancelAll() { for (const Waiting& w : Orders()) Cancel(w.id); for (auto& h : hauls) h->Stop(yard); }

// ---- picking it up oneself, at the gate
static road::Pose gate;
static bool gate_known = false;
static int gate_asks = 0;
static bool GateAt(double* x, double* z) {
    if (flags[GATE].set) { *x = flags[GATE].x; *z = flags[GATE].z; return true; }
    if (gate_known) { *x = gate.x; *z = gate.z; }
    return gate_known;
}
static void FindGate() {                                           // where a truck would come in, when nobody marked it
    if (fetch.empty() || flags[GATE].set || gate_known) return;
    const Rig* r = rigs.For(LOOSE, 5, can_make);
    if (!r) return;
    if (!gate_asks) {
        gate_asks = next_who++;
        road::Question q;
        q.what = road::Question::GATE; q.truck = r->truck; q.goal = { fetch[0].order.at[0], fetch[0].order.at[1], 0, 5, false };
        yard.Ask(gate_asks, q);
        return;
    }
    road::Answer a;
    if (!yard.Told(gate_asks, &a)) return;
    gate_asks = 0;
    if (a.ok) { gate = a.gate; gate_known = true; core::Say("Your order waits at the edge of the map, at the blue flag"); return; }
    core::Say("No truck gets to the edge of the map from here: your order comes by itself");
    while (!fetch.empty()) Cancel(fetch.back().order.id);
}
void Pickup(uint32_t id, bool self) {
    if (self) { for (size_t i = 0; i < queue.size(); i++) if (queue[i].order.id == id) { fetch.push_back(queue[i]); queue.erase(queue.begin() + (ptrdiff_t)i); return; } }
    else for (size_t i = 0; i < fetch.size(); i++) if (fetch[i].order.id == id) { queue.push_front(fetch[i]); fetch.erase(fetch.begin() + (ptrdiff_t)i); return; }
}
bool CanLoadUp(const double me[3], std::string* what) {
    double x, z;
    if (fetch.empty() || !GateAt(&x, &z) || std::hypot(me[0] - x, me[2] - z) > GATE_REACH) return false;
    *what = fetch[0].order.title;
    return true;
}
static double Holds(const char* name) { for (const Rig& r : rigs.All()) if (r.holds > 0 && game::Is(name, r.item.c_str())) return r.holds; return 0; }
bool LoadUp(uintptr_t site, const double me[3]) {
    std::string what;
    if (!CanLoadUp(me, &what)) return false;
    Order& o = fetch[0].order;
    const uintptr_t seat = ml->Controlled(site);
    if (o.sort != LOOSE) {                                         // beside whatever the player came with
        double at[3] = { me[0], me[1], me[2] }, yaw = 0, up = 1;
        if (!on_foot) { game::Stands(seat, &yaw, &up); game::Where(seat, at); }
        const double side = on_foot ? 3 : 5;
        if (!yard.Drop(o, at[0] + std::cos(yaw) * side, at[2] - std::sin(yaw) * side, yaw)) { core::Say("It cannot be set down beside you here. Move on a little and try again"); return false; }
        core::Say(o.title + " is set down beside you. Load it up");
        fetch.erase(fetch.begin());
        return true;
    }
    uintptr_t truck = 0;
    char n[96] = "";
    double best = GATE_REACH;
    if (!on_foot && game::HasBed(site, seat)) truck = seat;
    else for (const Standing& s : standing) if (const double d = std::hypot(s.box.x - me[0], s.box.z - me[2]); d < best && Holds(s.name.c_str()) > 0 && game::HasBed(site, s.m)) { best = d; truck = s.m; }
    if (!truck || !game::Name(truck, n, sizeof n)) { core::Say("Come with a truck that has a bed"); return false; }
    const double holds = Holds(n) > 0 ? Holds(n) : 1, have = std::max(0., game::Load(site, truck)), add = std::min(o.left, holds - have);      // 1: of one we know nothing about
    if (add < .1 && add < o.left) { core::Say("The bed is full"); return false; }
    const int k = game::Material(site, o.item.c_str());
    if (k < 0 || !game::Fill(site, truck, k, add, have > .01)) { core::Say("It could not be loaded into this bed"); return false; }
    o.left -= add;
    const Order now = o;
    if (o.left < .05) fetch.erase(fetch.begin());
    yard.Delivered(now, now.left < .05 ? add + now.left : add);    // from here on it is the player's, in their own bed
    char s[96];
    snprintf(s, sizeof s, now.left >= .05 ? "%.1f m3 loaded, %.1f m3 still wait here" : "%.1f m3 loaded: that is all of it", add, now.left);
    core::Say(s);
    return true;
}

// ---- hired drivers
std::vector<depot::Free> TrucksNear(uintptr_t site) {
    std::vector<depot::Free> v;
    const uintptr_t seat = ml->Controlled(site);
    for (const Standing& s : standing) {
        if (s.m == seat || routes::Uses(s.name) || std::any_of(hauls.begin(), hauls.end(), [&](const auto& h) { return h->truck == s.m && h->phase != Haul::STOPPED; }) || std::any_of(trips.begin(), trips.end(), [&](const auto& t) { return t->truck == s.m; })) continue;
        for (const Rig& r : rigs.All()) if (r.holds > 0 && game::Is(s.name.c_str(), r.item.c_str()) && game::HasBed(site, s.m)) { v.push_back({ s.m, s.name, r.title, std::hypot(s.box.x - player[0], s.box.z - player[2]) }); break; }
    }
    std::sort(v.begin(), v.end(), [](const depot::Free& a, const depot::Free& b) { return a.away < b.away; });
    return v;
}
static Haul* HaulOf(uint32_t person) { for (auto& h : hauls) if (h->person == person) return h.get(); return nullptr; }
static bool Begin(uint32_t person, double pace, uintptr_t m, const char* name, const double load[2], const double tip[2]) {
    for (const Rig& r : rigs.All()) if (r.holds > 0 && game::Is(name, r.item.c_str())) {
        std::erase_if(hauls, [&](const auto& h) { return h->person == person || h->truck == m; });
        hauls.push_back(std::make_unique<Haul>(next_who++, person, m, r, pace, load, tip));
        yard.truck_of[hauls.back()->who] = m;
        return true;
    }
    return false;
}
bool Start(uintptr_t site, uint32_t person, int skill, uintptr_t m, std::string* why) {
    char n[96];
    if (!game::Drives()) { *why = "Trucks cannot be driven just now: mods/modloader.log says why"; return false; }
    if (!flags[LOAD].set || !flags[TIP].set) { *why = "Mark where the truck is loaded and where it tips first"; return false; }
    if (std::hypot(flags[LOAD].x - flags[TIP].x, flags[LOAD].z - flags[TIP].z) < 15) { *why = "The two places are too close together"; return false; }
    if (game::Number(site, m) < 0 || !game::Name(m, n, sizeof n)) { *why = "That truck is gone"; return false; }
    const double load[2] = { flags[LOAD].x, flags[LOAD].z }, tip[2] = { flags[TIP].x, flags[TIP].z };
    if (Begin(person, Pace(skill), m, n, load, tip)) return true;
    *why = "They cannot drive that";
    return false;
}
void Stop(uint32_t p) { if (Haul* h = HaulOf(p)) h->Stop(yard); std::erase_if(hauls, [&](const auto& h) { return h->person == p; }); }
const char* SendOn(uint32_t p) { Haul* h = HaulOf(p); return h ? h->SendOn() : ""; }
bool Works(uint32_t p) { const Haul* h = HaulOf(p); return h && h->phase != Haul::STOPPED && h->phase != Haul::HELD; }
std::string Doing(uint32_t p) {
    const Haul* h = HaulOf(p);
    if (!h) return "";
    char s[64];
    snprintf(s, sizeof s, ". %d loads, %.0f m3", h->loads, h->moved);
    return h->With().title + ": " + h->Doing() + (h->loads ? s : "");
}

// ---- over a save. A delivery truck that was on the map then is on it again when it is loaded: it goes. Economy offers anew what is left of a loose load;
// anything else that had not come was not paid for either
static const char* const NAMES[FLAGS] = { "delivery", "gate", "loading", "tipping" };
struct Left { std::string item; double x, z; bool haul; uint32_t person; double pace, load[2], tip[2]; };
static std::vector<Left> left;
base::Data Save() {
    base::Data d;
    double at[3];
    for (int i = 0; i < FLAGS; i++) if (flags[i].set) d.Add("flag").Set("what", NAMES[i]).Set("at", base::Array{ flags[i].x, flags[i].z });
    for (const auto& t : trips) if (t->truck && t->What().sort != MACHINE && game::Where((uintptr_t)t->truck, at)) d.Add("truck").Set("item", t->With().item).Set("at", base::Array{ at[0], at[2] });
    for (const auto& h : hauls) if (h->phase != Haul::STOPPED && game::Where((uintptr_t)h->truck, at))
        d.Add("driver").Set("person", (double)h->person).Set("item", h->With().item).Set("at", base::Array{ at[0], at[2] }).Set("pace", h->pace).Set("loading", base::Array{ h->load[0], h->load[1] }).Set("tipping", base::Array{ h->tip[0], h->tip[1] });
    return d;
}
void Close() {
    for (Flag& f : flags) f = {};
    trips.clear(); hauls.clear(); queue.clear(); fetch.clear(); left.clear(); standing.clear(); covers.clear(); own.clear(); yard.Clear();
    seen.reset(); looking.on = false; gate_known = false; gate_asks = 0; open_site = 0;
}
void Open(uintptr_t site) { Close(); open_site = site; yard.site = site; can_make = game::Catalog(); }
void Restore(const base::Data& was) {
    for (const base::Table* t : was.All("flag")) if (const auto at = t->Numbers("at"); at.size() == 2) for (int i = 0; i < FLAGS; i++) if (t->Text("what") == NAMES[i]) flags[i] = { true, at[0], at[1] };
    for (const base::Table* t : was.All("truck")) if (const auto at = t->Numbers("at"); at.size() == 2) left.push_back({ t->Text("item"), at[0], at[1], false, 0, 1, {}, {} });
    for (const base::Table* t : was.All("driver")) if (const auto at = t->Numbers("at"), l = t->Numbers("loading"), p = t->Numbers("tipping"); at.size() == 2 && l.size() == 2 && p.size() == 2)
        left.push_back({ t->Text("item"), at[0], at[1], true, (uint32_t)std::clamp(t->Number("person"), 0., 1e9), std::clamp(t->Number("pace", .6), .3, 1.), { l[0], l[1] }, { p[0], p[1] } });
}
static bool Marked(uintptr_t m) { char note[32] = ""; const uint32_t tag = eco->Tag(m); return tag && eco->Note(tag, "staff", note, sizeof note) && !strcmp(note, "delivery"); }
static void Sweep(uintptr_t site) {                                // once, when a map was opened and Economy knows its machines
    const std::vector<Standing> all = standing;
    for (const Left& l : left) {
        const Standing* found = nullptr;
        double best = 4;
        for (const Standing& s : all) if (const double d = std::hypot(s.box.x - l.x, s.box.z - l.z); d < best && game::Is(s.name.c_str(), l.item.c_str())) { best = d; found = &s; }
        if (!found) continue;
        if (l.haul) { Begin(l.person, l.pace, found->m, found->name.c_str(), l.load, l.tip); continue; }
        if (Founded()) continue;                                   // the note on it says so for certain: below
        if (yard.Take(found->m)) ml->Log(MOD, "%s was bringing something when the map was saved: it goes", found->name.c_str());
    }
    left.clear();
    if (Founded()) for (const Standing& s : all) if (game::Number(site, s.m) >= 0 && Marked(s.m) && std::none_of(trips.begin(), trips.end(), [&](const auto& t) { return t->truck == s.m; }) && yard.Take(s.m))
        ml->Log(MOD, "%s was bringing something when the map was saved: it goes", s.name.c_str());
}

void SetHere(uintptr_t site, Which w, const double me[3]) {
    static const char* const SAYS[FLAGS] = { "Deliveries come to this flag", "Trucks come in here", "Your drivers are loaded here", "Your drivers tip here" };
    if (!std::isfinite(game::Ground(site, me[0], me[2]))) { core::Say("That is off the map"); return; }
    flags[w] = { true, me[0], me[2] };
    core::Say(SAYS[w]);
}
void Tick(uintptr_t site, const double me[3]) {
    if (site != open_site) return;
    char n[96] = "";
    const uintptr_t seat = ml->Controlled(site);
    on_foot = seat && ml->MachineName(seat, n, sizeof n) && Person(n);
    std::copy(me, me + 3, player);
    if (ticks % 10 == 0) LookAround(site);
    if (ticks == 240) Sweep(site);                                 // Economy has looked at all its machines by then
    if (ticks < 300) return;
    if (ticks % 60 == 0) {
        if (Yes("I pick orders up myself")) for (const Queued& q : std::deque<Queued>(queue)) if (q.order.id < OURS) Pickup(q.order.id, true);
        Next();
    }
    KeepLooking(site);
    FindGate();
    yard.Tick();
    for (auto& t : trips) {
        t->Step(DT, yard);
        if (t->truck) yard.truck_of[t->who] = (uintptr_t)t->truck; else yard.truck_of.erase(t->who);
    }
    std::erase_if(trips, [](const auto& t) { return t->phase == Trip::OVER; });
    for (auto& h : hauls) h->Step(DT, yard);
    yard.Send();
    std::erase_if(yard.moves, [](const auto& m) { return ticks - m.second.when > 60; });
    if (ticks % 60 || !Yes("write what the trucks do into the log")) return;
    road::State s;
    for (const auto& t : trips) if (t->truck && yard.There(t->truck) && yard.Look(t->truck, &s))
        ml->Log(MOD, "%s: %s, at %.1f %.1f, %.1f km/h, %.0f m to go, bed %.2f m3, full steer turns %.3f/m (sure %.1f)", t->With().item.c_str(), t->Doing().c_str(), s.x, s.z, s.speed * 3.6, t->pilot.driver.Left(), yard.Load(t->truck), t->pilot.driver.feel.answer, t->pilot.driver.feel.sure);
    for (const auto& h : hauls) if (yard.There(h->truck) && yard.Look(h->truck, &s)) ml->Log(MOD, "driver %u: %s, at %.1f %.1f, %.1f km/h, bed %.2f m3", h->person, h->Doing().c_str(), s.x, s.z, s.speed * 3.6, yard.Load(h->truck));
}

// ---- what one sees: the flags, and the crates on a truck
static int Model(uintptr_t site, const char* name) { return game::LoadModel(site, (folder + "staff_models/" + name + ".mesh").c_str()); }
static void Wave(uintptr_t site, const char* model, double x, double z) {
    const float g = game::Ground(site, x, z);
    const int m = std::isfinite(g) ? Model(site, model) : -1;
    if (m < 0) return;
    const double t = (double)(GetTickCount64() % 1000000) / 1000, a = .3 * std::sin(t * 1.6);
    Pose p{};
    p.x[0] = (float)std::cos(a); p.x[2] = (float)-std::sin(a); p.y[1] = 1; p.z[0] = (float)std::sin(a); p.z[2] = (float)std::cos(a); p.at[0] = x; p.at[1] = g; p.at[2] = z;
    game::Draw(site, m, p);
}
// A truck's place is somewhere in its frame, for each kind elsewhere. How high that is over the ground is measured while it stands or drives on level ground
static double Height(uintptr_t site, const std::string& item, const Pose& p) {
    struct High { double sum = 0; int n = 0; }; static std::map<std::string, High> all; High& h = all[item];
    if (h.n < 400 && p.y[1] > .9995) {
        double lo = 1e9, hi = -1e9; for (int i = 0; i < 5; i++) { const double a = i == 1 ? 2.5 : i == 2 ? -2.5 : 0, b = i == 3 ? 1 : i == 4 ? -1 : 0; const double g = game::Ground(site, p.at[0] + p.z[0] * a + p.x[0] * b, p.at[2] + p.z[2] * a + p.x[2] * b); if (!std::isfinite(g)) { lo = -1e9; break; } lo = std::min(lo, g); hi = std::max(hi, g); }
        if (const double up = p.at[1] - (lo + hi) / 2; hi - lo < .08 && up > -.2 && up < 2.5) { h.sum += up; h.n++; if (h.n == 400) ml->Log(MOD, "%s: its place is %.2f m over the ground", item.c_str(), h.sum / h.n); }
    }
    return h.n ? h.sum / h.n : 1;
}
static Pose Beside(const Pose& p, double x, double y, double z) { Pose o = p; for (int k = 0; k < 3; k++) o.at[k] += p.x[k] * x + p.y[k] * y + p.z[k] * z; return o; }
static void Load(uintptr_t site, const Trip& t, const Pose& truck) {      // the deck, and on it what the truck brings
    const Rig& r = t.With(); const double* l = r.load; const Pose front = Beside(truck, l[0], l[1] - Height(site, r.item, truck), l[2]); const bool deck = r.deck > 0; constexpr double FLOOR = .26, CRATE = 1.12;
    if (deck) if (const int m = Model(site, "staff_deck"); m >= 0) { Pose d = front; const float s = (float)(r.deck / 5.3); for (float& v : d.z) v *= s; game::Draw(site, m, d); }
    if (t.carries <= 0) return;
    std::vector<std::shared_ptr<const Body>> all; std::vector<Size> size;
    const auto add = [&](const Order& o) { auto b = looks.Of(o.item); if (b && (deck ? !Fits(*b) : b->Wide() > 1.7 || b->Long() > 2.2)) b = nullptr; all.push_back(b); size.push_back({ b ? b->Wide() : CRATE, b ? b->Long() : CRATE }); };
    add(t.What()); for (const Order& o : t.More()) add(o);
    if (!deck) { all.resize(1); size.resize(1); }
    for (const Spot& s : Lay(size, r.deck)) {
        const Pose at = Beside(front, 0, deck ? FLOOR : 0, deck ? s.z : 0); const Body* b = all[s.which].get(); const int m = b ? game::LoadModel(site, b->mesh.c_str()) : -1;
        if (m < 0) { if (const int c = Model(site, "staff_crate"); c >= 0) game::Draw(site, c, at); continue; }
        const Pose foot = Beside(at, -(b->lo[0] + b->hi[0]) / 2, -b->lo[1], -(b->lo[2] + b->hi[2]) / 2); std::vector<Pose> parts(b->rest.size());
        for (size_t i = 0; i < parts.size(); i++) {
            const Rest& q = b->rest[i]; Pose& o = parts[i]; o = Beside(foot, q.at[0], q.at[1], q.at[2]);
            for (int k = 0; k < 3; k++) { o.x[k] = foot.x[k] * q.x[0] + foot.y[k] * q.x[1] + foot.z[k] * q.x[2]; o.y[k] = foot.x[k] * q.y[0] + foot.y[k] * q.y[1] + foot.z[k] * q.y[2]; o.z[k] = foot.x[k] * q.z[0] + foot.y[k] * q.z[1] + foot.z[k] * q.z[2]; }
        }
        game::Draw(site, m, parts, b->hide);
    }
}
void Draw(uintptr_t site) {
    if (site != open_site) return;
    static const char* const MODELS[FLAGS] = { "staff_flag_delivery", "staff_flag_gate", "staff_flag_loading", "staff_flag_tipping" };
    static bool show = true; static unsigned asked = 0;
    if (ticks - asked > 60) { asked = ticks; show = Yes("show the flags"); }
    if (show) {
        for (int i = 0; i < FLAGS; i++) if (flags[i].set) Wave(site, MODELS[i], flags[i].x, flags[i].z);
        if (double x, z; !flags[GATE].set && !fetch.empty() && GateAt(&x, &z)) Wave(site, MODELS[GATE], x, z);
    }
    for (const auto& t : trips) if (Pose p; t->truck && t->With().brings[GOODS] && t->What().sort != LOOSE && t->What().sort != MACHINE && game::Number(site, (uintptr_t)t->truck) >= 0 && game::Axes((uintptr_t)t->truck, &p)) Load(site, *t, p);
}

// ---- the list of trucks, from every mod that has one
void Init(const std::string& own_folder) {
    namespace fs = std::filesystem;
    const auto P = [](const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); };
    const auto S = [](const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); };
    std::error_code e;
    const fs::path mine = P(own_folder).parent_path();             // without the slash at its end
    std::vector<fs::path> dirs{ mine };                            // ours first, so that another mod's file can change what ours says
    for (const auto& d : fs::directory_iterator(mine.parent_path(), e)) if (std::error_code no; d.is_directory(no) && !fs::equivalent(d.path(), mine, no)) dirs.push_back(d.path());
    std::vector<std::string> wrong;
    for (const fs::path& dir : dirs) {
        std::error_code no;
        for (const auto& f : fs::directory_iterator(dir, no)) {
            const std::string name = S(f.path().filename());
            if (name.size() < 12 || name.compare(name.size() - 12, 12, ".trucks.toml")) continue;
            std::string text, why;
            base::Data d;
            if (!base::ReadFile(S(f.path()), &text)) continue;
            if (!base::Parse(text, &d, &why)) { wrong.push_back(name + ": " + why); continue; }
            rigs.Read(d, name, &wrong);
        }
    }
    const fs::path mods = mine.parent_path(); looks.Start({ mods, mods.parent_path().parent_path().parent_path() / "workshop" / "content" / "5275590" });
    for (const std::string& w : wrong) ml->Log(MOD, "%s", w.c_str());
    ml->Log(MOD, "%d trucks known", (int)rigs.All().size());
}
}
