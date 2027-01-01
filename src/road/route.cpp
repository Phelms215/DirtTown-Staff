#include "route.h"
#include "trail.h"
#include <algorithm>
#include <limits>
#include <queue>
#include <unordered_map>

namespace road {
constexpr double ROOM = .3;                                        // left at each side
constexpr double STEP = 1.6;
constexpr int WAYS = 36;                                           // how many directions are told apart

double Length(const Route& r) { double d = 0; for (size_t i = 1; i < r.size(); i++) d += std::hypot(r[i].x - r[i - 1].x, r[i].z - r[i - 1].z); return d; }
bool Reached(const Goal& g, const Truck& t, double x, double z, double yaw, double tow) {
    if (g.beside && t.trail.arm > 0) return Alongside(g, t, x, z, yaw, tow);
    if (g.tail) { x -= std::sin(yaw) * t.tail; z -= std::cos(yaw) * t.tail; }
    const double d = std::hypot(x - g.x, z - g.z);
    return d >= g.from && d <= g.to;
}
bool Fits(const Ways& w, const Truck& t, double x, double z, double yaw, double less) {
    const double s = std::sin(yaw), c = std::cos(yaw), need = t.half + ROOM - less;
    const double a = -t.tail + t.half, b = std::max(a, t.nose - t.half);
    const int n = std::max(1, (int)std::ceil((b - a) / 1.2));
    for (int i = 0; i <= n; i++) { const double u = a + (b - a) * i / n; if (w.Clear(x + s * u, z + c * u) < need) return false; }
    const int at = w.land.At(x, z);
    if (at < 0) return false;
    const double gx = w.gx[(size_t)at], gz = w.gz[(size_t)at];
    return std::fabs(gx * s + gz * c) <= t.climb + less * .1 && std::fabs(gx * c - gz * s) <= t.lean + less * .1;
}
static double Tight(const Ways& w, const Truck& t, const Pose& p) {      // how much less room than usual it has where it stands now
    for (double less = 0; less < t.half + ROOM + 1; less += .25) if (Fits(w, t, p.x, p.z, p.yaw, less)) return less;
    return t.half + ROOM + 1;
}

struct Node { Spot at; float g; int from; int8_t bend; };
Route Find(const Ways& w, const Truck& t, const Pose& from, const Goal& goal, const char** why) {
    if (t.trail.arm > 0) return FindTrail(w, t, from, goal, why);
    const char* none; if (!why) why = &none;
    *why = "";
    const Land& l = w.land;
    if (l.At(from.x, from.z) < 0) { *why = "the truck is off the map"; return {}; }
    // the cells it may end in tell how far it still is from anywhere else. A tail reaches the place from as far as the truck is long
    std::vector<int> ends;
    const double reach = goal.to + (goal.tail ? t.tail : 0), least = goal.tail ? std::max(0., t.tail - goal.to) : goal.from;
    const int r = (int)std::ceil(reach / l.cell);
    for (int k = -r; k <= r; k++) for (int i = -r; i <= r; i++) {
        const int c = l.At(goal.x + i * l.cell, goal.z + k * l.cell);
        if (c < 0) continue;
        const double d = std::hypot(l.X(c) - goal.x, l.Z(c) - goal.z);
        if (d <= reach && d >= least - l.cell && w.clear[(size_t)c] >= t.half) ends.push_back(c);
    }
    if (ends.empty()) { *why = "there is no room for a truck there"; return {}; }
    const std::vector<float> left = Flow(w, t, ends);
    const double tight = Tight(w, t, from);
    const auto Left = [&](double x, double z, bool near_) -> float {
        const int c = l.At(x, z);
        if (c < 0) return std::numeric_limits<float>::infinity();
        float f = left[(size_t)c];
        if (std::isinf(f) && near_) {                              // it stands too close to something for the flow: what the cells around say
            for (int k = -4; k <= 4; k++) for (int i = -4; i <= 4; i++) if (const int o = l.At(x + i * l.cell, z + k * l.cell); o >= 0) f = std::min(f, left[(size_t)o] + 2 * (float)std::hypot(i, k));
        }
        return f;
    };
    if (std::isinf(Left(from.x, from.z, true))) { *why = "no way leads there that a truck can drive"; return {}; }

    std::vector<Node> all;
    std::unordered_map<uint64_t, float> best;
    using At = std::pair<float, int>;
    std::priority_queue<At, std::vector<At>, std::greater<At>> open;
    const auto Key = [&](const Spot& s) {
        const int c = l.At(s.x, s.z);
        const int a = (int)std::floor((Turned(s.yaw) + PI) / (2 * PI) * WAYS + .5) % WAYS;
        return (uint64_t)c * (WAYS * 2) + (uint64_t)a * 2 + (s.back ? 1 : 0);
    };
    all.push_back({ { from.x, from.z, from.yaw, false }, 0, -1, 0 });
    open.push({ Left(from.x, from.z, true), 0 });
    constexpr double PULL = 1.15;                                  // a way a little longer than the best is fine when it is found much sooner
    constexpr size_t MOST = 600000;
    const double bend = 1 / (t.turn * 1.15);                       // not at the lock all the time: the driver needs some to spare
    while (!open.empty() && all.size() < MOST) {
        const int i = open.top().second;
        open.pop();
        const Node n = all[(size_t)i];
        if (n.from >= 0) { const auto b = best.find(Key(n.at)); if (b != best.end() && b->second < n.g) continue; }
        if (Reached(goal, t, n.at.x, n.at.z, n.at.yaw)) {
            Route out;
            for (int k = i; k >= 0; k = all[(size_t)k].from) out.push_back(all[(size_t)k].at);
            std::reverse(out.begin(), out.end());
            if (out.size() > 1) out[0].back = out[1].back;
            return out;
        }
        const bool start = std::hypot(n.at.x - from.x, n.at.z - from.z) < t.nose + t.tail + 2;
        for (int back = 0; back < 2; back++) for (int b = -2; b <= 2; b++) {
            const double k = bend * b / 2, ds = back ? -STEP : STEP, dy = k * ds, mid = n.at.yaw + dy / 2;
            Spot s{ n.at.x + std::sin(mid) * ds, n.at.z + std::cos(mid) * ds, Turned(n.at.yaw + dy), back != 0 };
            const int c = l.At(s.x, s.z);
            if (c < 0 || !Fits(w, t, s.x, s.z, s.yaw, start ? tight : 0)) continue;
            float g = n.g + (float)(STEP * w.cost[(size_t)c] * (back ? 2.2 : 1) + .25 * std::abs(b - n.bend) + (std::abs(b) == 2 ? .15 : 0));
            if (n.from >= 0 && n.at.back != s.back) g += 7;        // stopping and turning back takes a while
            const float f = Left(s.x, s.z, start);
            if (std::isinf(f)) continue;
            const uint64_t key = Key(s);
            const auto [had, fresh] = best.try_emplace(key, g);
            if (!fresh) { if (had->second <= g) continue; had->second = g; }
            all.push_back({ s, g, i, (int8_t)b });
            open.push({ g + (float)PULL * f, (int)all.size() - 1 });
        }
    }
    *why = all.size() >= MOST ? "the way there is too tangled" : "a truck cannot get round there";
    return {};
}

static bool Inward(const Ways& w, const Truck& t, const std::vector<float>& flow, int c, Pose* out) {      // stands there with its nose to where it is going
    const Land& l = w.land;
    int at = c;
    for (int step = 0; step < 14; step++) {                        // a few meters down the way
        int next = at;
        for (int k = -1; k <= 1; k++) for (int i = -1; i <= 1; i++) {
            const int x = at % l.w + i, z = at / l.w + k;
            if (x < 0 || z < 0 || x >= l.w || z >= l.h) continue;
            if (const int j = z * l.w + x; flow[(size_t)j] < flow[(size_t)next]) next = j;
        }
        if (next == at) break;
        at = next;
    }
    const double x = l.X(c), z = l.Z(c), yaw = at == c ? 0 : std::atan2(l.X(at) - x, l.Z(at) - z);
    for (int turn = 0; turn < 12; turn++) {
        const double a = yaw + (turn % 2 ? -1 : 1) * ((turn + 1) / 2) * PI / 6;
        if (Fits(w, t, x, z, a) && TrailFits(w, t, x, z, a, a)) { *out = { x, z, Turned(a) }; return true; }
    }
    return false;
}
static std::vector<float> Toward(const Ways& w, Truck t, double x, double z) {
    t.half = Wide(t);
    std::vector<int> to;
    const Land& l = w.land;
    for (double r = 0; r <= 14 && to.empty(); r += 2)              // the place itself can be too tight for a truck
        for (int a = 0; a < 16; a++) if (const int c = l.At(x + r * std::sin(a * PI / 8), z + r * std::cos(a * PI / 8)); c >= 0 && w.clear[(size_t)c] >= t.half) to.push_back(c);
    return Flow(w, t, to);
}
template <class Can> static bool First(const Ways& w, const Truck& t, const std::vector<float>& flow, const Can& can, const Good& good, Pose* out) {
    std::vector<Pose> bad;
    for (const auto& [cost, i] : can) {
        if (std::any_of(bad.begin(), bad.end(), [&, i = i](const Pose& p) { return std::hypot(p.x - w.land.X(i), p.z - w.land.Z(i)) < 12; })) continue;
        if (!Inward(w, t, flow, i, out)) continue;
        if (!good || good(*out)) return true;
        bad.push_back(*out);
        if (bad.size() >= 6) break;
    }
    return false;
}
bool Gate(const Ways& w, const Truck& t, double x, double z, Pose* out, const Good& good) {
    const Land& l = w.land;
    const std::vector<float> flow = Toward(w, t, x, z);
    // how far each cell is from the edge of the ground, counted in rings
    std::vector<int> ring(l.y.size(), -1), now, next;
    const int rings = (int)std::ceil((std::max(t.nose, Behind(t)) + 3) / l.cell);
    for (int i = 0; i < (int)l.y.size(); i++) {
        const int cx = i % l.w, cz = i / l.w;
        if (l.kind[(size_t)i] == OFF) continue;
        bool edge = !cx || !cz || cx == l.w - 1 || cz == l.h - 1;
        for (int k = 0; k < 4 && !edge; k++) edge = l.kind[(size_t)(i + (k == 0 ? -1 : k == 1 ? 1 : k == 2 ? -l.w : l.w))] == OFF;
        if (edge) { ring[(size_t)i] = 0; now.push_back(i); }
    }
    for (int d = 1; d <= rings; d++) {
        next.clear();
        for (int i : now) for (int k = 0; k < 4; k++) {
            const int cx = i % l.w + (k == 0 ? -1 : k == 1), cz = i / l.w + (k == 2 ? -1 : k == 3);
            if (cx < 0 || cz < 0 || cx >= l.w || cz >= l.h) continue;
            const int j = cz * l.w + cx;
            if (l.kind[(size_t)j] != OFF && ring[(size_t)j] < 0) { ring[(size_t)j] = d; next.push_back(j); }
        }
        now.swap(next);
    }
    std::vector<std::pair<float, int>> can;                        // the last ring: a truck stands there with all its length on the map
    for (int i : now) if (std::isfinite(flow[(size_t)i])) {
        const double d = std::hypot(l.X(i) - x, l.Z(i) - z);
        can.push_back({ flow[(size_t)i] + (l.kind[(size_t)i] == ROAD ? 0.f : 60.f) + (d < 30 ? 200.f : 0.f), i });      // not right beside where it is going: one wants to see it come
    }
    std::sort(can.begin(), can.end());
    return First(w, t, flow, can, good, out);
}
bool Near(const Ways& w, const Truck& t, double x, double z, double to_x, double to_z, Pose* out, const Good& good) {
    const Land& l = w.land;
    const std::vector<float> flow = Toward(w, t, to_x, to_z);
    std::vector<std::pair<double, int>> can;
    const int r = (int)std::ceil(25 / l.cell);
    for (int k = -r; k <= r; k++) for (int i = -r; i <= r; i++) if (const int c = l.At(x + i * l.cell, z + k * l.cell); c >= 0 && std::isfinite(flow[(size_t)c])) {
        const double d = std::hypot(l.X(c) - x, l.Z(c) - z);
        if (d <= 25) can.push_back({ d, c });
    }
    std::sort(can.begin(), can.end());
    return First(w, t, flow, can, good, out);
}
}
