#include "land.h"
#include <algorithm>
#include <limits>
#include <queue>

namespace road {
double Away(const Box& b, double x, double z) {
    const double s = std::sin(b.yaw), c = std::cos(b.yaw), dx = x - b.x, dz = z - b.z, u = dx * c - dz * s, v = dx * s + dz * c;
    return std::hypot(std::max({ b.e[0] - u, u - b.e[1], 0. }), std::max({ b.e[2] - v, v - b.e[3], 0. }));
}
static float Side(const Land& l, int i, int di, int dk) {          // the height one cell on, or here when nothing is there
    const int x = i % l.w + di, z = i / l.w + dk;
    if (x < 0 || z < 0 || x >= l.w || z >= l.h) return l.y[(size_t)i];
    const size_t j = (size_t)(z * l.w + x);
    return l.kind[j] == OFF ? l.y[(size_t)i] : l.y[j];
}
Ways Look(Land land, const Truck& t, const std::vector<Box>& boxes, const std::vector<Round>& rounds) {
    Ways w;
    w.land = std::move(land);
    const Land& l = w.land;
    const size_t n = l.y.size();
    w.clear.assign(n, FAR_ENOUGH); w.gx.assign(n, 0); w.gz.assign(n, 0); w.cost.assign(n, 1);
    const float half = (float)l.cell / 2;
    for (int i = 0; i < (int)n; i++) {
        const size_t u = (size_t)i;
        if (l.kind[u] == OFF || l.kind[u] == WATER) { w.clear[u] = -half; continue; }
        const float a = Side(l, i, -1, 0), b = Side(l, i, 1, 0), c = Side(l, i, 0, -1), d = Side(l, i, 0, 1), here = l.y[u];
        w.gx[u] = (b - a) / (float)(2 * l.cell); w.gz[u] = (d - c) / (float)(2 * l.cell);
        const float steep = std::hypot(w.gx[u], w.gz[u]);
        const float ledge = std::max({ std::fabs(a - here), std::fabs(b - here), std::fabs(c - here), std::fabs(d - here) }) / (float)l.cell;
        if (steep > t.climb * 1.25 || ledge > t.climb * 1.6) w.clear[u] = 0;      // a bank, a trench, a wall
        w.cost[u] = (l.kind[u] == ROAD ? .7f : 1.f) + 5 * std::max(0.f, steep - .06f);
    }
    const auto near_ = [&](double x, double z, double r, const auto& away) {
        const int i0 = std::max(0, (int)std::floor((x - r - l.x0) / l.cell)), i1 = std::min(l.w - 1, (int)std::floor((x + r - l.x0) / l.cell));
        const int k0 = std::max(0, (int)std::floor((z - r - l.z0) / l.cell)), k1 = std::min(l.h - 1, (int)std::floor((z + r - l.z0) / l.cell));
        for (int k = k0; k <= k1; k++) for (int i = i0; i <= i1; i++) {
            const int c = k * l.w + i;
            w.clear[(size_t)c] = std::min(w.clear[(size_t)c], (float)away(l.X(c), l.Z(c)));
        }
    };
    constexpr double REACH = 6;                                    // beyond that it no longer matters
    for (const Round& r : rounds) near_(r.x, r.z, r.r + REACH, [&](double x, double z) { return std::max(0., std::hypot(x - r.x, z - r.z) - r.r); });
    for (const Box& b : boxes) near_(b.x, b.z, std::hypot(std::max(std::fabs(b.e[0]), std::fabs(b.e[1])), std::max(std::fabs(b.e[2]), std::fabs(b.e[3]))) + REACH,
        [&](double x, double z) { return Away(b, x, z); });
    // what lies in the ground itself spreads from cell to cell, there and back over the map
    const float s = (float)l.cell, q = s * 1.41421f;
    const auto from = [&](int i, int di, int dk, float d) {
        const int x = i % l.w + di, z = i / l.w + dk;
        if (x < 0 || z < 0 || x >= l.w || z >= l.h) return d - half;
        return w.clear[(size_t)(z * l.w + x)] + d;
    };
    for (int i = 0; i < (int)n; i++) w.clear[(size_t)i] = std::min({ w.clear[(size_t)i], from(i, -1, 0, s), from(i, 0, -1, s), from(i, -1, -1, q), from(i, 1, -1, q) });
    for (int i = (int)n - 1; i >= 0; i--) w.clear[(size_t)i] = std::min({ w.clear[(size_t)i], from(i, 1, 0, s), from(i, 0, 1, s), from(i, 1, 1, q), from(i, -1, 1, q) });
    for (size_t i = 0; i < n; i++) if (w.clear[i] < t.half + 1.5) w.cost[i] += 1.2f * (float)std::min(1.5, t.half + 1.5 - w.clear[i]);      // rather not so close
    return w;
}
std::vector<float> Flow(const Ways& w, const Truck& t, const std::vector<int>& to) {
    const Land& l = w.land;
    std::vector<float> all(l.y.size(), std::numeric_limits<float>::infinity());
    using At = std::pair<float, int>;
    std::priority_queue<At, std::vector<At>, std::greater<At>> open;
    for (int i : to) if (i >= 0 && i < (int)all.size()) { all[(size_t)i] = 0; open.push({ 0.f, i }); }
    while (!open.empty()) {
        const auto [d, i] = open.top();
        open.pop();
        if (d > all[(size_t)i]) continue;
        const int x = i % l.w, z = i / l.w;
        for (int dk = -1; dk <= 1; dk++) for (int di = -1; di <= 1; di++) {
            if ((!di && !dk) || x + di < 0 || z + dk < 0 || x + di >= l.w || z + dk >= l.h) continue;
            const size_t j = (size_t)((z + dk) * l.w + x + di);
            if (w.clear[j] < t.half) continue;
            const float c = d + (float)l.cell * (di && dk ? 1.41421f : 1.f) * (w.cost[j] + w.cost[(size_t)i]) / 2;
            if (c < all[j]) { all[j] = c; open.push({ c, (int)j }); }
        }
    }
    return all;
}
}
