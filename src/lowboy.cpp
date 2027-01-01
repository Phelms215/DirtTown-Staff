#include "lowboy.h"
#include "core.h"
#include "base/file.h"
#include "game/coupling.h"
#include "road/trail.h"
#include <algorithm>
#include <cmath>
#include <mutex>
#include <set>

namespace lowboy {
using namespace core;
static std::mutex lock;
static work::Semis known;
void Wishes(const base::Data& d, const std::string& from, std::vector<std::string>* wrong) { const std::lock_guard<std::mutex> l(lock); known.Read(d, from, wrong); }
void Learn(const std::map<std::string, std::vector<std::string>>& files) {
    work::Semis s; { const std::lock_guard<std::mutex> l(lock); s = known; }
    std::set<std::string> read;
    for (const bool own : { false, true }) for (const auto& [item, all] : files) for (const std::string& f : all) {      // first those whose file has another name than the item
        const size_t cut = f.find_last_of("/\\"); const bool same = f.substr(cut == std::string::npos ? 0 : cut + 1) == item + ".toml";
        std::string text, why, said; work::Body b;
        if (same != own || read.count(f) || !base::ReadFile(f, &text) || !work::MayBe(text) || !work::Read(f, item, &b, &why)) continue;
        read.insert(f); s.Add(text, item, b, &said);
        if (!said.empty()) ml->Log(MOD, "%s", said.c_str());
    }
    s.Pair();
    ml->Log(MOD, "%d pairs of a truck and a lowboy go together", (int)s.All().size());
    const std::lock_guard<std::mutex> l(lock); known = std::move(s);
}
std::shared_ptr<const work::Semi> For(const std::string& item, const work::Body& b, double tons, const std::vector<std::string>& here) {
    const std::lock_guard<std::mutex> l(lock);
    return !game::Couples() || known.Has(item) || !work::Heavy(b, tons) ? nullptr : known.For(b.Wide(), b.Long(), tons, here);
}
bool Driven(const std::string& item, work::Rig* r) { const std::lock_guard<std::mutex> l(lock); return known.Driven(item, r); }
std::shared_ptr<const work::Body> Own(uintptr_t site, const std::string& item, const work::Rig* as) {
    static std::map<std::string, std::shared_ptr<const work::Body>> all;
    if (const auto i = all.find(item); i != all.end()) return i->second;
    auto& to = all[item]; if (!as) return to;
    work::Body b; const bool got = game::OwnBody(site, item, &b); const double wide = as->truck.half * 2, length = as->truck.nose + as->truck.tail;
    if (got && std::fabs(b.Wide() / wide - 1) < .35 && b.Long() > length * .5 && b.Long() < length * 1.6) { to = std::make_shared<work::Body>(std::move(b)); ml->Log(MOD, "%s is %.1f x %.1f m", item.c_str(), to->Wide(), to->Long()); }
    else ml->Log(MOD, "what %s looks like is not known (%.1f x %.1f m): it comes on its own wheels or tracks", item.c_str(), got ? b.Wide() : 0, got ? b.Long() : 0);
    return to;
}

constexpr double GIVES_UP = 12, ANEW = 3;                          // s: then it will not do it any more. Between two times the trailer is put in its place
struct Pair { std::shared_ptr<const work::Semi> semi; uintptr_t truck = 0, trailer = 0; double truck_off = 0, trailer_off = 0, clock = 0, put = 0, lost = 0; int state = 0; };      // off: the z of the game's place for it, in its file
static std::map<uintptr_t, Pair> pairs;
struct Letting { int couple = -1; double clock = 0; bool hangs = true, said = false; };
static std::map<uintptr_t, Letting> lets;                               // trucks that are to let go of what hangs on them
static std::vector<uintptr_t> alone;                               // trailers whose truck is gone

// Whether the game's place for a machine is the one its file counts from: the room it covers tells. A small difference is only the way the two are measured
static double Off(uintptr_t site, uintptr_t m, double from, double to) {
    float e[4]; const int i = game::Number(site, m);
    if (i < 0 || !game::Footprint(site, (size_t)i, e)) return 0;
    const double d = (from + to) / 2 - (e[2] + e[3]) / 2;
    return std::fabs(d) > 1.2 && std::fabs(d) < 12 ? d : 0;
}
// The game puts a machine on a height of the ground; its place is higher, somewhere in its frame. So never with the height of its place
static double Top(uintptr_t site, double x, double z, double yaw, double half, double nose, double tail) {
    double top = -1e9; const double sn = std::sin(yaw), cs = std::cos(yaw);
    for (const double u : { -half, 0., half }) for (const double v : { -tail * .8, 0., nose * .8 }) if (const float g = game::Ground(site, x + u * cs + v * sn, z - u * sn + v * cs); std::isfinite(g)) top = std::max(top, (double)g);
    return top;
}
static bool Behind(uintptr_t site, const Pair& p) {                // the trailer's eye over the truck's pin
    double yaw, up, at[3]; const int i = game::Number(site, p.trailer);
    if (i < 0 || !game::Stands(p.truck, &yaw, &up) || !game::Where(p.truck, at)) return false;
    const double back = p.semi->truck.pin[2] - p.truck_off - p.semi->trailer.eye[2] + p.trailer_off;
    const work::Lowboy& l = p.semi->trailer; const double x = at[0] + std::sin(yaw) * back, z = at[2] + std::cos(yaw) * back, mid = l.rear - p.trailer_off;
    const double top = Top(site, x + std::sin(yaw) * mid, z + std::cos(yaw) * mid, yaw, l.half, l.nose, l.tail); return top > -1e8 && game::Put(site, i, x, top + .15, z, (float)yaw);
}
void Hangs(uintptr_t site, uintptr_t truck, const std::string& item, const std::string& name, road::Trail* t) {
    work::Semi s; bool got = false;
    { const std::lock_guard<std::mutex> l(lock); for (const work::Semi& o : known.All()) if (o.truck.item == item && game::Is(name.c_str(), o.trailer.item.c_str())) { s = o; got = true; break; } }
    if (!got) return;
    *t = s.rig.truck.trail; t->pin = s.truck.pin[2] - Off(site, truck, s.truck.from, s.truck.to);
}
work::Truck Make(uintptr_t site, work::Yard& yard, const work::Rig& r, const road::Pose& at, std::string* why) {
    Pair p; p.semi = r.semi;
    const double sn = std::sin(at.yaw), cs = std::cos(at.yaw);
    work::Rig one = r; one.semi = nullptr; one.truck.trail = {};
    const road::Pose truck{ at.x - sn * p.semi->truck.rear, at.z - cs * p.semi->truck.rear, at.yaw };
    p.truck = (uintptr_t)yard.Make(one, truck, why);
    if (!p.truck) return 0;
    p.truck_off = Off(site, p.truck, p.semi->truck.from, p.semi->truck.to);
    if (p.truck_off != 0) if (const double top = Top(site, at.x, at.z, at.yaw, r.truck.half, r.truck.nose, r.truck.tail); top > -1e8) game::Put(site, game::Number(site, p.truck), truck.x + sn * p.truck_off, top + .15, truck.z + cs * p.truck_off, (float)at.yaw);
    const double back = r.truck.trail.pin - r.truck.trail.arm;     // from the truck's rear axles to the middle of the trailer's wheels
    one.item = p.semi->trailer.item; one.truck.half = p.semi->trailer.half; one.truck.nose = p.semi->trailer.nose; one.truck.tail = p.semi->trailer.tail;
    p.trailer = (uintptr_t)yard.Make(one, { at.x + sn * back, at.z + cs * back, at.yaw }, why);
    if (!p.trailer) { yard.Take(p.truck); return 0; }
    p.trailer_off = Off(site, p.trailer, p.semi->trailer.from, p.semi->trailer.to);
    Behind(site, p);
    if (p.truck_off != 0 || p.trailer_off != 0) ml->Log(MOD, "the game measures %s from %.2f m, and %s from %.2f m", r.item.c_str(), p.truck_off, one.item.c_str(), p.trailer_off);
    pairs[p.truck] = p;
    return p.truck;
}
static bool Hangs(uintptr_t site, uintptr_t truck) { for (size_t i = 0; i < game::Machines(site); i++) if (const uintptr_t m = game::Machine(site, i); m && m != truck && game::PulledBy(site, m) == truck) return true; return false; }
bool LetGo(uintptr_t site, uintptr_t truck) {
    if (!game::Couples() || !Hangs(site, truck)) { lets.erase(truck); return true; }
    const auto [i, fresh] = lets.try_emplace(truck);
    if (!fresh) return false;
    std::string couple; char name[128] = "";
    if (const auto p = pairs.find(truck); p != pairs.end()) couple = p->second.semi->truck.couple;
    else if (ml->MachineName(truck, name, sizeof name)) { const std::lock_guard<std::mutex> l(lock); for (const work::Semi& o : known.All()) if (game::Is(name, o.truck.item.c_str())) { couple = o.truck.couple; break; } }
    for (const std::string& c : { couple, std::string("attach"), std::string("couple") }) if (i->second.couple < 0 && !c.empty()) i->second.couple = game::ControlOf(truck, c);
    return false;
}
void Tick(uintptr_t site, work::Yard& yard) {
    for (auto i = lets.begin(); i != lets.end();) {
        Letting& o = i->second;
        if (game::Number(site, i->first) < 0) { i = lets.erase(i); continue; }
        o.clock += DT; o.hangs = Hangs(site, i->first);
        if (o.hangs && o.clock > 10 && !o.said) { o.said = true; ml->Log(MOD, "a truck does not let go of its trailer%s", o.couple < 0 ? ": it has no control for that" : ""); }
        ++i;
    }
    for (auto i = pairs.begin(); i != pairs.end();) {
        Pair& p = i->second;
        if (game::Number(site, p.truck) < 0) { alone.push_back(p.trailer); i = pairs.erase(i); continue; }
        const bool there = game::Number(site, p.trailer) >= 0, on = there && game::Pulled(p.trailer);      // it was put down just now, right behind its truck: nobody else has it
        if (on) { if (!p.state) ml->Log(MOD, "%s took its trailer after %.1f s%s", p.semi->truck.item.c_str(), p.clock, game::PulledBy(site, p.trailer) == p.truck ? "" : ". The game names another one as the one that pulls"); if (p.state >= 0) p.state = 1; p.lost = 0; }
        else if (lets.count(p.truck)) {}                            // it was told to
        else if (p.state > 0) { if (!there || (p.lost += DT) > 1) { p.state = -1; ml->Log(MOD, "%s lost its trailer", p.semi->truck.item.c_str()); } }
        else if (!p.state) {
            p.clock += DT; p.put += DT;
            if (!there || p.clock > GIVES_UP) { p.state = -1; ml->Log(MOD, "%s did not take its trailer", p.semi->truck.item.c_str()); }
            else if (p.put > ANEW) { p.put = 0; Behind(site, p); } // the engine runs by now, and the trailer stands on its nose no longer
        }
        ++i;
    }
    if (ticks % 10 == 0) std::erase_if(alone, [&](uintptr_t m) { return game::Number(site, m) < 0 || yard.Take(m); });
}
void Press(std::map<uintptr_t, game::Control>* control) {
    for (const auto& [m, p] : pairs) if (const auto c = control->find(m); c != control->end()) {
        c->second.couple = game::ControlOf(m, p.semi->truck.couple);
        c->second.join = p.state == 0 && !lets.count(m) && std::fmod(p.clock, .9) < .2 ? 1.f : 0.f;      // each new press counts: never again once it has it, that would let go of it
    }
    for (const auto& [m, o] : lets) {
        const auto [c, fresh] = control->try_emplace(m);
        if (fresh) c->second.kind = game::NAMED;
        c->second.couple = o.couple;
        c->second.join = o.hangs && std::fmod(o.clock, 1.) > .5 && std::fmod(o.clock, 1.) < .7 ? 1.f : 0.f;      // and the next one would take it again: none once it is off
    }
}
int Hitched(uintptr_t t) { const auto i = pairs.find(t); return i == pairs.end() ? 1 : i->second.state; }
uintptr_t Of(uintptr_t t) { const auto i = pairs.find(t); return i == pairs.end() ? 0 : i->second.trailer; }
bool Measured(uintptr_t t, road::State* s) {
    const auto i = pairs.find(t); if (i == pairs.end()) return false;
    const double d = i->second.semi->truck.rear - i->second.truck_off; s->x += std::sin(s->yaw) * d; s->z += std::cos(s->yaw) * d;
    if (double yaw, up; i->second.state > 0 && game::Stands(i->second.trailer, &yaw, &up)) s->tow = yaw;
    return true;
}
void Draw(uintptr_t site, uintptr_t truck, const work::Body& b, Pose p, double high) {
    const auto i = pairs.find(truck); if (i == pairs.end()) return;
    const work::Lowboy& l = i->second.semi->trailer; const int m = game::LoadModel(site, b.mesh.c_str()); if (m < 0) return;
    const double z = std::min(l.middle, l.middle + l.length / 2 - .1 - b.Long() / 2) - i->second.trailer_off;      // in the middle, or from its front on when it is longer
    const double up = std::fabs(high + l.low) < .25 ? -l.low : high;      // of its place over the ground. So little apart is only its springs
    const double off[3] = { -(b.lo[0] + b.hi[0]) / 2, l.top - l.low - up - b.lo[1], z - (b.lo[2] + b.hi[2]) / 2 };
    for (int k = 0; k < 3; k++) p.at[k] += p.x[k] * off[0] + p.y[k] * off[1] + p.z[k] * off[2];
    std::vector<Pose> parts(b.rest.size());
    for (size_t n = 0; n < parts.size(); n++) {
        const work::Rest& q = b.rest[n]; Pose& o = parts[n]; o = p;
        const auto turn = [&](const float v[3], float to[4]) { for (int k = 0; k < 3; k++) to[k] = p.x[k] * v[0] + p.y[k] * v[1] + p.z[k] * v[2]; };
        turn(q.x, o.x); turn(q.y, o.y); turn(q.z, o.z); for (int k = 0; k < 3; k++) o.at[k] = p.at[k] + p.x[k] * q.at[0] + p.y[k] * q.at[1] + p.z[k] * q.at[2];
    }
    game::Draw(site, m, parts, b.hide);
}
void Clear() { pairs.clear(); lets.clear(); alone.clear(); }
}
