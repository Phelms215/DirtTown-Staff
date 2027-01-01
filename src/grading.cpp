#include "grading.h"
#include "core.h"
#include "depot.h"
#include "game/blade.h"
#include "work/leveler.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <map>

using grade::Leveler; using grade::Marks;
namespace grading {
using blade::Site;
struct Real : grade::Ground {                                      // one for each group: what the sticks say at a place depends on the group
    int group = 0; std::map<work::Truck, float> turned;
    double Height(double x, double z) override { const float g = game::Ground(Site(), x, z); return std::isfinite(g) && game::Water(Site(), x, z) > g + .6f ? NAN : g; }      // no dozer goes in there
    bool Mark(double x, double z, double* y) override { return blade::Mark(Site(), group, x, z, y); }
    bool Read(int area, Marks* out) override { return blade::Read(Site(), area, out); }
    bool Blade(work::Truck t, grade::Edge* out) override { return blade::Edge((uintptr_t)t, out); }
    bool Hold(work::Truck t, int area, double over) override {
        const auto i = turned.find(t); const float turn = i == turned.end() ? 0 : i->second;
        blade::Hold((uintptr_t)t, area, over, turn);
        const bool holds = blade::Holds((uintptr_t)t);
        if (grade::Edge e; core::ticks % 60 == 0 && core::Yes("write what the trucks do into the log") && Blade(t, &e)) {
            double mark = NAN; Mark(e.x, e.z, &mark);
            core::ml->Log(core::MOD, "blade at %.2f %.2f: edge %.3f m, mark %.3f, ground %.3f, wanted %s%.3f over it, %s, turned by %.1f", e.x, e.z, e.y, mark, Height(e.x, e.z), over >= grade::UP ? "up, not " : "", over >= grade::UP ? 0 : over, holds ? "held" : "NOT held", turn);
        }
        return holds;
    }
    void Turn(work::Truck t, float lever) override { if (lever == 0) turned.erase(t); else turned[t] = lever; }
    void LetGo(work::Truck t) override { turned.erase(t); blade::LetGo((uintptr_t)t); }
    std::vector<road::Round> Rounds() override {
        std::vector<road::Round> v;
        for (const game::Trunk& t : game::Trees(Site())) v.push_back({ t.x, t.z, .35 });
        for (const game::Stone& s : game::Stones(Site()))          // it pushes the smaller ones along
            if (const float g = game::Ground(Site(), s.x, s.z); s.high > .3 && std::isfinite(g) && s.y - s.high < g + .5 && s.y + s.high > g) v.push_back({ s.x, s.z, std::min(s.r, 4.) });
        return v;
    }
};
static Real& Of(int group) { static Real all[blade::GROUPS]; Real& r = all[std::clamp(group, 0, blade::GROUPS - 1)]; r.group = std::clamp(group, 0, blade::GROUPS - 1); return r; }

static constexpr double WIDTHS[] = { 0, 4, 8, 10, 12 }; static size_t width = 0;      // m of a road, as the player chose it last. 0: as the game draws it
static int chosen = -1;                                            // the group the player turned to last
static std::string Text(const Marks& m, const double me[3]) {
    char s[96]; double away = 1e9;
    for (const grade::Stick& k : m.sticks) away = std::min(away, std::hypot(k.x - me[0], k.z - me[2]));
    snprintf(s, sizeof s, "%s, %zu stick%s, %.0f m from here", m.road ? "Road" : "Pad", m.sticks.size(), m.sticks.size() == 1 ? "" : "s", away);
    return s;
}
static void Offers(uintptr_t site, const depot::Free& m, std::vector<depot::Offer>* out) {
    double me[3];
    if (!blade::On() || !blade::Has(m.machine) || !core::ml->PlayerPos(site, me)) return;
    struct Group { int i; double away; std::string text; bool road; double drawn; }; std::vector<Group> all;
    for (int i = 0; i < blade::GROUPS; i++) if (Marks k; blade::Read(site, i, &k)) { double away = 1e9; for (const grade::Stick& s : k.sticks) away = std::min(away, std::hypot(s.x - me[0], s.z - me[2])); all.push_back({ i, away, Text(k, me), k.road, k.half * 2 }); }
    if (all.empty()) return;
    std::stable_sort(all.begin(), all.end(), [](const Group& a, const Group& b) { return a.away < b.away; });
    size_t at = 0;
    while (at < all.size() && all[at].i != chosen) at++;
    if (at == all.size()) at = 0;
    if (all.size() > 1) out->push_back({ "Sticks: " + all[at].text, {}, [next = all[(at + 1) % all.size()].i] { chosen = next; } });
    const double wide = all[at].road ? WIDTHS[width] : 0;
    if (all[at].road) { char s[64]; if (wide > 0) snprintf(s, sizeof s, "Width: %g m", wide); else snprintf(s, sizeof s, "Width: as drawn, %g m", std::round(all[at].drawn * 10) / 10); out->push_back({ s, {}, [] { width = (width + 1) % std::size(WIDTHS); } }); }
    out->push_back({ all.size() > 1 ? "Grade what the sticks mark" : "Grade what the sticks mark: " + all[at].text, [m, wide, i = all[at].i](int who, uint32_t person, double pace) -> std::unique_ptr<work::Job> {
        return std::make_unique<Leveler>(who, person, m.machine, m.rig, pace, i, Of(i), wide); }, {} });
}
static std::unique_ptr<work::Job> Load(const base::Table& kept, int who, uint32_t person, work::Truck truck, const work::Rig& rig, double pace) {
    if (!blade::On() || !blade::Has((uintptr_t)truck)) return nullptr;
    const int i = Leveler::Kept(kept, Of(0));
    if (i < 0) { core::Say(rig.title + ": The sticks it was grading by are gone"); return nullptr; }
    return std::make_unique<Leveler>(who, person, truck, rig, pace, i, Of(i), Leveler::Wide(kept));
}
void Join() { depot::Know({ "grade", &Offers, &Load }); }
}
