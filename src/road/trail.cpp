#include "trail.h"
#include <algorithm>
#include <limits>
#include <queue>
#include <unordered_map>

namespace road {
constexpr double ROOM = .3, STEP = 1.6;                            // as in route.cpp
constexpr int WAYS = 36, BENDS = 9;                                // directions told apart, and angles between truck and trailer
constexpr double CREST = .4;                                       // m the ground may stand up under the middle of a trailer

double Wide(const Truck& t) { return t.trail.arm > 0 ? std::max(t.half, t.trail.half) : t.half; }
double Behind(const Truck& t) { return t.trail.arm > 0 ? std::max(t.tail, t.trail.arm + t.trail.tail - t.trail.pin) : t.tail; }
static double Tow(double yaw, double tow) { return std::isfinite(tow) ? tow : yaw; }
Pose Wheels(const Truck& t, double x, double z, double yaw, double tow) {
    tow = Tow(yaw, tow);
    return { x + std::sin(yaw) * t.trail.pin - std::sin(tow) * t.trail.arm, z + std::cos(yaw) * t.trail.pin - std::cos(tow) * t.trail.arm, tow };
}
double Swing(const Truck& t, double tow, const Pose& was, const Pose& is) {      // its wheels do not slip sideways: they go to where the pin pulls them
    tow = Tow(was.yaw, tow);
    const double dy = Turned(is.yaw - was.yaw);
    const int n = std::max(1, (int)std::ceil((std::hypot(is.x - was.x, is.z - was.z) + std::fabs(t.trail.pin * dy)) / .4));
    Pose a = Wheels(t, was.x, was.z, was.yaw, tow);
    for (int i = 1; i <= n; i++) {
        const double f = (double)i / n, yaw = was.yaw + dy * f, px = was.x + (is.x - was.x) * f + std::sin(yaw) * t.trail.pin, pz = was.z + (is.z - was.z) * f + std::cos(yaw) * t.trail.pin;
        if (std::hypot(px - a.x, pz - a.z) > .01) a.yaw = std::atan2(px - a.x, pz - a.z);
        a.x = px - std::sin(a.yaw) * t.trail.arm; a.z = pz - std::cos(a.yaw) * t.trail.arm;
    }
    return a.yaw;
}
double Swung(const Truck& t, double tow, const Route& way) {
    for (size_t i = 1; i < way.size(); i++) tow = Swing(t, tow, { way[i - 1].x, way[i - 1].z, way[i - 1].yaw }, { way[i].x, way[i].z, way[i].yaw });
    return tow;
}
bool TrailFits(const Ways& w, const Truck& t, double x, double z, double yaw, double tow, double less) {
    const Trail& b = t.trail;
    if (b.arm <= 0) return true;
    const Pose a = Wheels(t, x, z, yaw, tow);
    const double s = std::sin(a.yaw), c = std::cos(a.yaw), need = b.half + ROOM - less, from = -b.tail + b.half, to = std::max(from, b.nose - b.half);
    const int n = std::max(1, (int)std::ceil((to - from) / 1.2));
    for (int i = 0; i <= n; i++) { const double u = from + (to - from) * i / n; if (w.Clear(a.x + s * u, a.z + c * u) < need) return false; }
    const int at = w.land.At(a.x, a.z), mid = w.land.At(a.x + s * b.arm / 2, a.z + c * b.arm / 2), pin = w.land.At(a.x + s * b.arm, a.z + c * b.arm);
    if (at < 0 || mid < 0 || pin < 0) return false;
    const auto& y = w.land.y;
    if (y[(size_t)mid] - (y[(size_t)at] + y[(size_t)pin]) / 2 > CREST + less) return false;
    return std::fabs(w.gx[(size_t)at] * c - w.gz[(size_t)at] * s) <= t.lean + .04 + less * .1;
}
bool Alongside(const Goal& g, const Truck& t, double x, double z, double yaw, double tow) {
    const Trail& b = t.trail;
    const Pose a = Wheels(t, x, z, yaw, tow);
    const double off = std::min(Away({ x, z, yaw, { (float)-t.half, (float)t.half, (float)-t.tail, (float)t.nose } }, g.x, g.z), Away({ a.x, a.z, a.yaw, { (float)-b.half, (float)b.half, (float)-b.tail, (float)b.nose } }, g.x, g.z));
    const double ahead = (g.x - x) * std::sin(yaw) + (g.z - z) * std::cos(yaw);
    return off >= g.from && off <= g.to && ahead <= t.nose - 1;
}
static bool Leaves(const Land& l, const Truck& t, double x, double z, double yaw) {      // its nose is at the edge of the map
    const int i = l.At(x + std::sin(yaw) * (t.nose + 4), z + std::cos(yaw) * (t.nose + 4));
    return i < 0 || l.kind[(size_t)i] == OFF;
}
static std::vector<int> Rim(const Ways& w, const Truck& t) {       // where the nose can be at the edge
    const Land& l = w.land;
    const double r = t.nose + 4;
    std::vector<int> v;
    for (int i = 0; i < (int)l.y.size(); i++) if (w.clear[(size_t)i] >= Wide(t)) for (int a = 0; a < 8; a++) if (Leaves(l, t, l.X(i), l.Z(i), a * PI / 4) && w.clear[(size_t)i] < r + 1) { v.push_back(i); break; }
    return v;
}
struct Two { Spot at; double tow; float g; int from; int8_t bend; };
static Route Search(const Ways& w, const Truck& t, const Pose& from, const Goal& goal, bool edge, const char** why) {
    *why = "";
    const Land& l = w.land;
    Truck wide = t;
    wide.half = Wide(t);
    std::vector<int> ends;
    if (edge) ends = Rim(w, t);
    else {
        const double reach = goal.to + (goal.beside ? wide.half : 0), least = goal.from;
        const int r = (int)std::ceil(reach / l.cell);
        for (int k = -r; k <= r; k++) for (int i = -r; i <= r; i++) {
            const int c = l.At(goal.x + i * l.cell, goal.z + k * l.cell);
            if (c < 0) continue;
            const double d = std::hypot(l.X(c) - goal.x, l.Z(c) - goal.z);
            if (d <= reach && d >= least - l.cell && w.clear[(size_t)c] >= wide.half) ends.push_back(c);
        }
    }
    if (ends.empty()) { *why = "there is no room for a truck and its trailer there"; return {}; }
    const std::vector<float> left = Flow(w, wide, ends);
    const auto Left = [&](double x, double z, bool near_) -> float {
        const int c = l.At(x, z);
        if (c < 0) return std::numeric_limits<float>::infinity();
        float f = left[(size_t)c];
        if (std::isinf(f) && near_) for (int k = -4; k <= 4; k++) for (int i = -4; i <= 4; i++) if (const int o = l.At(x + i * l.cell, z + k * l.cell); o >= 0) f = std::min(f, left[(size_t)o] + 2 * (float)std::hypot(i, k));
        return f;
    };
    if (std::isinf(Left(from.x, from.z, true))) { *why = "no way leads there that is wide enough for its trailer"; return {}; }
    const double tow = Tow(from.yaw, from.tow), fold = std::max(FOLD, std::fabs(Turned(from.yaw - tow)) + .05);
    double tight = 0;
    while (tight < wide.half + ROOM + 1 && !(Fits(w, t, from.x, from.z, from.yaw, tight) && TrailFits(w, t, from.x, from.z, from.yaw, tow, tight))) tight += .25;

    std::vector<Two> all;
    std::unordered_map<uint64_t, float> best;
    using At = std::pair<float, int>;
    std::priority_queue<At, std::vector<At>, std::greater<At>> open;
    const auto Key = [&](const Two& n) {
        const int a = (int)std::floor((Turned(n.at.yaw) + PI) / (2 * PI) * WAYS + .5) % WAYS, b = std::clamp((int)std::lround(Turned(n.at.yaw - n.tow) / .25) + BENDS / 2, 0, BENDS - 1);
        return ((uint64_t)l.At(n.at.x, n.at.z) * WAYS + (uint64_t)a) * BENDS + (uint64_t)b;
    };
    all.push_back({ { from.x, from.z, from.yaw, false }, tow, 0, -1, 0 });
    open.push({ Left(from.x, from.z, true), 0 });
    constexpr double PULL = 1.15;
    constexpr size_t MOST = 350000;
    const double bend = 1 / (t.turn * 1.15);
    while (!open.empty() && all.size() < MOST) {
        const int i = open.top().second;
        open.pop();
        const Two n = all[(size_t)i];
        if (n.from >= 0) { const auto b = best.find(Key(n)); if (b != best.end() && b->second < n.g) continue; }
        if (edge ? Leaves(l, t, n.at.x, n.at.z, n.at.yaw) : Reached(goal, t, n.at.x, n.at.z, n.at.yaw, n.tow)) {
            Route out;
            for (int k = i; k >= 0; k = all[(size_t)k].from) out.push_back(all[(size_t)k].at);
            std::reverse(out.begin(), out.end());
            return out;
        }
        const bool start = std::hypot(n.at.x - from.x, n.at.z - from.z) < t.nose + Behind(t) + 2;
        for (int b = -2; b <= 2; b++) {
            const double dy = bend * b / 2 * STEP, mid = n.at.yaw + dy / 2;
            Two s{ { n.at.x + std::sin(mid) * STEP, n.at.z + std::cos(mid) * STEP, Turned(n.at.yaw + dy), false }, 0, 0, i, (int8_t)b };
            const int c = l.At(s.at.x, s.at.z);
            if (c < 0 || !Fits(w, t, s.at.x, s.at.z, s.at.yaw, start ? tight : 0)) continue;
            s.tow = Swing(t, n.tow, { n.at.x, n.at.z, n.at.yaw }, { s.at.x, s.at.z, s.at.yaw });
            if (std::fabs(Turned(s.at.yaw - s.tow)) > fold || !TrailFits(w, t, s.at.x, s.at.z, s.at.yaw, s.tow, start ? tight : 0)) continue;
            s.g = n.g + (float)(STEP * w.cost[(size_t)c] + .25 * std::abs(b - n.bend) + (std::abs(b) == 2 ? .15 : 0));
            const float f = Left(s.at.x, s.at.z, start);
            if (std::isinf(f)) continue;
            const auto [had, fresh] = best.try_emplace(Key(s), s.g);
            if (!fresh) { if (had->second <= s.g) continue; had->second = s.g; }
            all.push_back(s);
            open.push({ s.g + (float)PULL * f, (int)all.size() - 1 });
        }
    }
    *why = "it would have to back up on the way there, and it does not do that with a trailer";
    return {};
}
Route FindTrail(const Ways& w, const Truck& t, const Pose& from, const Goal& goal, const char** why) {
    const char* none; if (!why) why = &none;
    *why = "";
    if (w.land.At(from.x, from.z) < 0) { *why = "the truck is off the map"; return {}; }
    Route r = Search(w, t, from, goal, false, why);
    if (r.empty() && goal.edge) { const char* no; r = Search(w, t, from, goal, true, &no); }
    return r;
}
double Cuts(const Truck& t, double tow, const Route& way, const std::vector<Box>& boxes, bool person, double px, double pz) {
    const Trail& b = t.trail;
    if (b.arm <= 0 || way.size() < 2) return -1;
    const double from = -b.tail + b.half, to = std::max(from, b.nose - b.half);
    const auto hits = [&](const Pose& a, auto&& off, double wide) {
        const int n = std::max(1, (int)std::ceil((to - from) / 1.2));
        for (int i = 0; i <= n; i++) { const double u = from + (to - from) * i / n; if (off(a.x + std::sin(a.yaw) * u, a.z + std::cos(a.yaw) * u) < wide) return true; }
        return false;
    };
    // what is that close to it already does not count: it slides past, or the truck would never get away
    std::vector<const Box*> see;
    const Pose now = Wheels(t, way[0].x, way[0].z, way[0].yaw, tow);
    for (const Box& o : boxes) if (std::hypot(o.x - now.x, o.z - now.z) < 40 && !hits(now, [&](double x, double z) { return Away(o, x, z); }, b.half + .3)) see.push_back(&o);
    const auto body = [&](double x, double z) { return std::hypot(x - px, z - pz); };
    person = person && !hits(now, body, b.half + .5);
    double gone = 0;
    for (size_t i = 1; i < way.size(); i++) {
        tow = Swing(t, tow, { way[i - 1].x, way[i - 1].z, way[i - 1].yaw }, { way[i].x, way[i].z, way[i].yaw });
        const Pose a = Wheels(t, way[i].x, way[i].z, way[i].yaw, tow);
        for (const Box* o : see) if (hits(a, [&](double x, double z) { return Away(*o, x, z); }, b.half + .1)) return gone;
        if (person && hits(a, body, b.half + .6)) return gone;
        gone += std::hypot(way[i].x - way[i - 1].x, way[i].z - way[i - 1].z);
    }
    return -1;
}
}
