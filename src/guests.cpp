#include "guests.h"
#include "core.h"
#include "depot.h"
#include "game/game.h"
#include "game/people.h"
#include "hr.h"
#include "work/guest.h"
#include <algorithm>
#include <cstring>
#include <map>

using namespace core;
using work::Guest;
namespace guests {
static std::vector<std::unique_ptr<Guest::Hooks>> kinds;           // never taken away again: jobs point to them
static std::vector<base::Table> orphans;                           // kept jobs of mods that are not here
static std::string refused;
static bool (*is_open)() = nullptr;
static void Copy(char* out, int n, const std::string& s) { if (out && n > 0) { const size_t k = std::min((size_t)n - 1, s.size()); memcpy(out, s.data(), k); out[k] = 0; } }
std::string Why() { return refused.empty() ? "That cannot be done now" : refused; }

static std::unique_ptr<work::Job> New(const Guest::Hooks& h, int who, uint32_t person, work::Truck truck, const work::Rig& rig, double pace, int choice, const char* kept) {
    work::Rig r = rig;
    if (!truck) r.title = "On foot";
    auto g = std::make_unique<Guest>(who, person, truck, std::move(r), pace, h, hr::Name(person));
    refused.clear();
    if (g->Start(choice, kept, &refused)) return g;
    if (kept) ml->Log(MOD, "%s does not go on with \"%s\": %s", g->called.c_str(), h.name.c_str(), refused.c_str());
    return nullptr;
}
static void Offers(uintptr_t, const depot::Free& m, std::vector<depot::Offer>* out) {
    const StaffMachine now{ (uint64_t)m.machine, m.rig.item.c_str(), m.name.c_str(), m.title.c_str(), m.away };
    for (const auto& h : kinds) {
        if ((h->k.needs == STAFF_WITH_MACHINE) != (m.machine != 0)) continue;
        for (const work::Line& l : work::Lines([&](StaffLine add, void* to) { h->k.Offers(m.machine ? &now : nullptr, add, to); })) {
            const Guest::Hooks* of = h.get(); const int choice = l.choice;
            if (l.turns) { if (of->k.Turn) out->push_back({ l.text, {}, [of, choice] { of->k.Turn(choice); } }); }
            else out->push_back({ l.text, [of, choice, m](int who, uint32_t person, double pace) { return New(*of, who, person, m.machine, m.rig, pace, choice, nullptr); }, {} });
        }
    }
}
static std::unique_ptr<work::Job> Load(const base::Table& kept, int who, uint32_t person, work::Truck truck, const work::Rig& rig, double pace) {
    for (const auto& h : kinds) if (h->mod == kept.Text("mod") && h->name == kept.Text("name")) return New(*h, who, person, truck, rig, pace, -1, kept.Text("kept").c_str());
    orphans.push_back(kept);
    ml->Log(MOD, "\"%s\" is a job of the mod %s, which is not here: it is kept for later", kept.Text("name").c_str(), kept.Text("mod").c_str());
    return nullptr;
}
void Others(base::Data* d, const std::function<bool(uint32_t)>& busy) { for (const base::Table& t : orphans) if (!busy((uint32_t)std::clamp(t.Number("person"), 0., 1e9))) d->Add("job") = t; }
void Join(bool (*open)()) { is_open = open; depot::Know({ "guest", &Offers, &Load, true }); }
void Close(bool closing) { Guest::closing = closing; if (!closing) orphans.clear(); }

void Boxes(std::vector<road::Box>* out) {
    constexpr float H = (float)work::Figure::HALF;
    for (const Guest* g : Guest::All()) if (g->figure.there && !g->figure.floats) out->push_back({ g->figure.x, g->figure.z, 0, { -H, H, -H, H } });
}
static Pose Of(const work::Axes& a) { Pose p{}; for (int k = 0; k < 3; k++) { p.x[k] = (float)a.x[k]; p.y[k] = (float)a.y[k]; p.z[k] = (float)a.z[k]; p.at[k] = a.at[k]; } return p; }
static std::map<const Guest*, Pose> drawn;                          // in this picture, by the game's own figure: where the right hand is
static uint32_t Whose(const Guest* g) { return g->person ? g->person : 1000 + (uint32_t)g->who; }
void InPicture(uintptr_t site) {
    constexpr double SEEN = 120; constexpr size_t MOST = 12;       // m, and how many at once: each is as much work for the game as another player
    drawn.clear();
    people::Eye eye; const bool eyes = people::EyeOf(site, &eye);
    std::vector<std::pair<double, const Guest*>> near_;
    for (const Guest* g : Guest::All()) if (g->figure.there) { const double away = eyes ? std::hypot(g->figure.x - eye.at[0], g->figure.z - eye.at[2]) : 0; if (away < SEEN) near_.push_back({ away, g }); }
    std::sort(near_.begin(), near_.end());
    if (near_.size() > MOST) near_.resize(MOST);
    for (const auto& [away, g] : near_) {
        const work::Figure& f = g->figure; people::Person p; Pose grip;
        p.who = Whose(g); p.at[0] = f.x; p.at[1] = f.floats ? f.y : game::Ground(site, f.x, f.z); p.at[2] = f.z; p.yaw = f.yaw;
        p.still = f.still; p.walked = f.walked; p.walks = f.walks; p.grips = f.grips; p.hand = f.raised;
        if (std::isfinite(p.at[1]) && people::Draw(site, p, &grip)) drawn[g] = grip;
    }
}
std::vector<Named> Names(uintptr_t site) {
    std::vector<Named> v;
    for (const Guest* g : Guest::All()) if (g->figure.there) {
        const work::Figure& f = g->figure; const double y = f.floats ? f.y : game::Ground(site, f.x, f.z);
        if (std::isfinite(y)) v.push_back({ g->called, { f.x, y + work::Figure::HIGH + .22, f.z } });
    }
    return v;
}
void Draw(uintptr_t site) {
    for (const Guest* g : Guest::All()) {
        const work::Figure& f = g->figure;
        if (!f.there) continue;
        const float ground = f.floats ? 0 : game::Ground(site, f.x, f.z);
        if (!std::isfinite(ground)) continue;
        work::Axes part[work::Figure::PARTS], held;
        f.Pose(ground, part, &held);
        const auto as_people = drawn.find(g);
        if (as_people != drawn.end()) memcpy(held.at, as_people->second.at, sizeof held.at);
        else if (const int m = game::LoadModel(site, (folder + "staff_models/staff_worker.mesh").c_str()); m >= 0) {
            std::vector<Pose> parts;
            for (const work::Axes& a : part) parts.push_back(Of(a));
            game::Draw(site, m, parts, std::vector<char>(parts.size(), 0));
        }
        if (const int m = f.holds.empty() ? -1 : game::LoadModel(site, f.holds.c_str()); m >= 0) game::Draw(site, m, Of(held));
    }
}

// ---- the table
int Know(const StaffKind* k) {
    if (!k || k->size < (int)sizeof(StaffKind) || !k->mod || !*k->mod || !k->name || !*k->name || (k->needs != STAFF_ON_FOOT && k->needs != STAFF_WITH_MACHINE) || !k->Offers || !k->Start || !k->Step || !k->Stop || !k->Doing) return 0;
    if (std::any_of(kinds.begin(), kinds.end(), [&](const auto& h) { return h->mod == k->mod && h->name == k->name; })) return 0;
    auto h = std::make_unique<Guest::Hooks>();
    h->k = *k; h->mod = k->mod; h->name = k->name; h->k.mod = h->mod.c_str(); h->k.name = h->name.c_str();
    ml->Log(MOD, "%s has work for hired workers: %s", k->mod, k->name);
    kinds.push_back(std::move(h));
    return 1;
}
int Worker(uint32_t job, StaffWorker* out) {
    const Guest* g = Guest::Of(job);
    if (!g || !out) return 0;
    *out = {}; out->person = g->person; out->pace = g->pace; out->machine = g->truck; Copy(out->name, sizeof out->name, g->called);
    out->taken = g->truck && is_open && is_open() && game::Number(depot::OpenSite(), (uintptr_t)g->truck) >= 0 && ml->Controlled(depot::OpenSite()) == (uintptr_t)g->truck;
    return 1;
}
int GoTo(uint32_t job, double x, double z, double from, double to) { Guest* g = Guest::Of(job); return g && g->GoTo(x, z, from, to); }
int Going(uint32_t job, char* why, int n) { const Guest* g = Guest::Of(job); std::string s; const int now = g ? g->Going(&s) : (int)STAFF_STANDS; Copy(why, n, s); return now; }
void Halt(uint32_t job) { if (Guest* g = Guest::Of(job)) g->Halt(); }
void Stand(uint32_t job, const double at[3], double yaw) { if (Guest* g = Guest::Of(job); g && at) { if (g->truck) g->Halt(); g->figure.Stand(at[0], at[1], at[2], yaw); } }
void Hold(uint32_t job, const char* mesh, double turned, int up) { if (Guest* g = Guest::Of(job)) g->figure.Hold(mesh, turned, up != 0); }
void Leave(uint32_t job) { if (Guest* g = Guest::Of(job)) g->figure.there = false; }
int People(int i, StaffPerson* out) {
    if (!out || i < 0 || !is_open || !is_open()) return 0;
    for (const Guest* g : Guest::All()) {
        const work::Figure& f = g->figure;
        if (!f.there || i--) continue;
        *out = {}; out->job = (uint32_t)g->who; Copy(out->mod, sizeof out->mod, g->of.mod); Copy(out->kind, sizeof out->kind, g->of.name);
        const float y = f.floats ? (float)f.y : game::Ground(depot::OpenSite(), f.x, f.z);
        out->at[0] = f.x; out->at[1] = std::isfinite(y) ? y : 0; out->at[2] = f.z; out->yaw = f.yaw; out->turned = f.turned * 180 / road::PI; out->up = f.up;
        return 1;
    }
    return 0;
}
void Say(uint32_t job, const char* text) { if (Guest* g = Guest::Of(job); g && text && *text) g->Say(text); }
void End(uint32_t job, const char* text) { if (Guest* g = Guest::Of(job)) g->End(text ? text : ""); }
}
