#include "trenches.h"
#include "core.h"
#include "depot.h"
#include "game/digger.h"
#include "game/fitted.h"
#include "game/game.h"
#include "work/trench.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using work::Digger;
namespace trenches {
static constexpr double WIDTHS[] = { 0, 1, 1.5, 2 }, DEPTHS[] = { 1, 1.5, 2, 2.5, 3, .5 };
static int width = 0, depth = 0; static size_t line = 0; static bool far_side = false;      // what the player chose last

static double Off(const std::vector<work::Mark>& l, double x, double z, double* side) {      // how far a place is from the line, and on which side of it: + left
    double best = 1e9;
    for (size_t i = 1; i < l.size(); i++) {
        const double dx = l[i].x - l[i - 1].x, dz = l[i].z - l[i - 1].z, n = std::max(1e-6, std::hypot(dx, dz)), px = x - l[i - 1].x, pz = z - l[i - 1].z, t = std::clamp((px * dx + pz * dz) / n, 0., n), d = std::hypot(px - dx / n * t, pz - dz / n * t);
        if (d < best) { best = d; *side = px * dz / n - pz * dx / n; }
    }
    return best;
}
static void Offers(uintptr_t site, const depot::Free& m, std::vector<depot::Offer>* out) {
    const auto made = fitted::Of(m.machine);
    if (!game::Digs(m.machine) && !(made && made->arm)) {
        if (made && !made->no_arm.empty() && !game::RoadSticks(site).empty()) out->push_back({ "No trench with this one: " + made->no_arm, {}, [] {} });
        return;
    }
    std::vector<game::Sticks> all = game::RoadSticks(site);
    double me[3];
    if (all.empty() || !core::ml->PlayerPos(site, me)) return;
    double side = 0;
    std::stable_sort(all.begin(), all.end(), [&](const game::Sticks& a, const game::Sticks& b) { double s; return Off(a.at, me[0], me[2], &s) < Off(b.at, me[0], me[2], &s); });
    line %= all.size();
    const std::vector<work::Mark>& l = all[line].at;
    const double away = Off(l, me[0], me[2], &side);
    double along = 0, over = 0; bool ground = true;                // ground: the marks are where the ground is, so they say nothing about the bottom
    for (size_t i = 0; i < l.size(); i++) { if (i) along += std::hypot(l[i].x - l[i - 1].x, l[i].z - l[i - 1].z); over = l[i].y - game::Ground(site, l[i].x, l[i].z); if (!(over > -.3)) ground = false; }
    char s[128];
    const auto turn = [&](const char* text, void (*next)()) { out->push_back({ text, {}, next }); };
    if (all.size() > 1) { snprintf(s, sizeof s, "Sticks: %d of them, %.0f m long, %.0f m from here", (int)l.size(), along, away); turn(s, [] { line++; }); }
    if (WIDTHS[width] > 0) snprintf(s, sizeof s, "Width: %g m", WIDTHS[width]); else snprintf(s, sizeof s, "Width: one bucket");
    turn(s, [] { width = (width + 1) % 4; });
    if (ground) { snprintf(s, sizeof s, "Depth: %g m under the marks", DEPTHS[depth]); turn(s, [] { depth = (depth + 1) % 6; }); }
    turn(far_side ? "Dirt: on the other side of the line" : "Dirt: on the side where I stand", [] { far_side = !far_side; });
    work::Ditch d;
    d.line = l; d.width = WIDTHS[width]; d.below = ground ? DEPTHS[depth] : 0; d.side = (side >= 0) != far_side ? 1 : -1;
    snprintf(s, sizeof s, ground ? "Dig a trench along the sticks, %.0f m long" : "Dig a trench along the sticks, %.0f m long, down to their marks", along);
    out->push_back({ s, [m, d](int who, uint32_t person, double pace) { return std::make_unique<Digger>(who, person, m.machine, m.rig, pace, d); }, {} });
}
void Join() { if (game::InitArm(core::ml, core::MOD)) depot::Know({ "trench", &Offers, &Digger::Load }); }
}
