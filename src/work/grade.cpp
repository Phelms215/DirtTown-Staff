#include "grade.h"
#include <algorithm>
#include <map>

namespace grade {
bool Marks::Same(const Marks& o) const {
    if (road != o.road || sticks.size() != o.sticks.size() || faces != o.faces || course != o.course) return false;
    for (size_t i = 0; i < sticks.size(); i++) if (std::fabs(sticks[i].x - o.sticks[i].x) + std::fabs(sticks[i].z - o.sticks[i].z) + std::fabs(sticks[i].y - o.sticks[i].y) > .004) return false;
    return true;
}
struct Near_ { double away, past; };                               // m to a piece from a to b, and how far beyond its ends the place lies: below 0 before a, above 0 after b
static Near_ To(const Stick& a, const Stick& b, double x, double z) {
    const double dx = b.x - a.x, dz = b.z - a.z, l = std::hypot(dx, dz);
    if (l < 1e-6) return { std::hypot(x - a.x, z - a.z), 0 };
    const double s = ((x - a.x) * dx + (z - a.z) * dz) / l, t = std::clamp(s, 0., l);
    return { std::hypot(x - a.x - dx * t / l, z - a.z - dz * t / l), s < 0 ? s : s > l ? s - l : 0 };
}
double Inside(const Marks& m, double x, double z) {
    const auto S = [&](int i) -> const Stick& { return m.sticks[(size_t)i]; };
    if (!m.faces.empty()) {
        bool in = false; double away = 1e9; std::map<std::pair<int, int>, int> sides;
        for (const auto& f : m.faces) for (int k = 0; k < 3; k++) { const int a = f[(size_t)k], b = f[(size_t)(k + 1) % 3]; sides[{ std::min(a, b), std::max(a, b) }]++; }
        for (const auto& f : m.faces) {
            int plus = 0, minus = 0;
            for (int k = 0; k < 3; k++) { const Stick &a = S(f[(size_t)k]), &b = S(f[(size_t)(k + 1) % 3]); const double c = (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x); if (c > 0) plus++; else if (c < 0) minus++; }
            in = in || !plus || !minus;
        }
        for (const auto& [s, n] : sides) if (n == 1) away = std::min(away, To(S(s.first), S(s.second), x, z).away);
        return in ? away : -away;
    }
    if (m.course.empty()) return -1e9;
    if (m.course.size() == 1) return m.half - std::max(std::fabs(x - S(m.course[0]).x), std::fabs(z - S(m.course[0]).z));
    double best = 1e9, past = 0;
    for (size_t i = 0; i + 1 < m.course.size(); i++) {
        const Near_ n = To(S(m.course[i]), S(m.course[i + 1]), x, z);
        if (n.away < best) { best = n.away; past = (i == 0 && n.past < 0) || (i + 2 == m.course.size() && n.past > 0) ? std::fabs(n.past) : 0; }
    }
    return past > 0 ? std::min(-past, m.half - best) : m.half - best;
}

// ---- the plot
bool Plot::Lay(const Marks& m) {
    *this = {};
    if (m.sticks.empty() || (m.faces.empty() && m.course.empty())) return false;
    double lx = 1e9, lz = 1e9, hx = -1e9, hz = -1e9;
    for (const Stick& s : m.sticks) { lx = std::min(lx, s.x); lz = std::min(lz, s.z); hx = std::max(hx, s.x); hz = std::max(hz, s.z); }
    const double more = ROUND_IT + (m.faces.empty() ? m.half : 0);
    lx -= more; lz -= more; hx += more; hz += more;
    if (!(hx - lx < 1000 && hz - lz < 1000)) return false;
    for (cell = .5;; cell += .25) {
        w = (int)std::ceil((hx - lx) / cell); h = (int)std::ceil((hz - lz) / cell); x0 = lx; z0 = lz;
        kind.assign((size_t)w * (size_t)h, NOT); list.clear();
        // first roughly: a long road fills little of the square round it
        const int block = 8; const double reach = block * cell * .75;
        for (int bk = 0; bk < h; bk += block) for (int bi = 0; bi < w; bi += block) {
            if (Inside(m, x0 + (bi + block / 2.) * cell, z0 + (bk + block / 2.) * cell) < -ROUND_IT - reach) continue;
            for (int k = bk; k < std::min(h, bk + block); k++) for (int i = bi; i < std::min(w, bi + block); i++) {
                const double in = Inside(m, x0 + (i + .5) * cell, z0 + (k + .5) * cell);
                if (in < -ROUND_IT) continue;
                const int c = k * w + i;
                kind[(size_t)c] = in >= .5 ? IN_IT : in > -.6 ? RIM : in > -3 ? BESIDE : OUTSIDE; list.push_back(c);
            }
        }
        if (list.size() <= 60000) break;
        if (cell >= 1.5) return false;
    }
    solid.assign(kind.size(), 0); mark.assign(kind.size(), NAN); y = first = mark;
    return !list.empty();
}
bool Plot::Step(Source& s, int cells) {
    for (; at < list.size() && cells > 0; at++, cells--) {
        const size_t c = (size_t)list[at]; const double x = x0 + ((int)c % w + .5) * cell, z = z0 + ((int)c / w + .5) * cell;
        if (std::isnan(mark[c])) { double v = 0; if (s.Mark(x, z, &v) && std::isfinite(v)) mark[c] = (float)v; }
        y[c] = (float)s.Height(x, z); if (std::isnan(first[c])) first[c] = y[c];
    }
    return at >= list.size();
}
void Plot::Solid(const std::vector<road::Round>& rounds, const std::vector<road::Box>& boxes) {
    std::fill(solid.begin(), solid.end(), (uint8_t)0);
    const auto round = [&](double x, double z, double r, const auto& hit) {
        const int i0 = std::max(0, (int)((x - r - x0) / cell)), i1 = std::min(w - 1, (int)((x + r - x0) / cell)), k0 = std::max(0, (int)((z - r - z0) / cell)), k1 = std::min(h - 1, (int)((z + r - z0) / cell));
        for (int k = k0; k <= k1; k++) for (int i = i0; i <= i1; i++) if (hit(x0 + (i + .5) * cell, z0 + (k + .5) * cell)) solid[(size_t)(k * w + i)] = 1;
    };
    for (const road::Round& o : rounds) round(o.x, o.z, o.r + .4, [&](double x, double z) { return std::hypot(x - o.x, z - o.z) < o.r + .4; });
    for (const road::Box& b : boxes) round(b.x, b.z, std::hypot(std::max(std::fabs(b.e[0]), std::fabs(b.e[1])), std::max(std::fabs(b.e[2]), std::fabs(b.e[3]))) + .5, [&](double x, double z) { return road::Away(b, x, z) < .4; });
}
Sum Plot::Count() const {
    Sum s; double near_ = 0; const double a = cell * cell;
    for (const int c : list) {
        if (kind[(size_t)c] != IN_IT || solid[(size_t)c]) continue;
        const double e = y[(size_t)c] - mark[(size_t)c];
        if (!std::isfinite(e)) continue;
        s.area += a; (e > 0 ? s.over : s.under) += std::fabs(e) * a;
        if (std::fabs(e) <= NEAR_ENOUGH) near_ += a;
    }
    s.off = s.over + s.under; s.good = s.area > 0 ? near_ / s.area : 1;
    return s;
}
bool Plot::SolidInside() const { for (const int c : list) if (solid[(size_t)c] && kind[(size_t)c] == IN_IT) return true; return false; }
bool Good(const Sum& s) { return s.good >= .95; }

// ---- passes
double Pass::Yaw() const { if (way.size() < 2) return 0; const Point &a = way[0], &b = way[std::min<size_t>(way.size() - 1, 4)]; return std::atan2(b.x - a.x, b.z - a.z); }
void Planner::Avoid(const Pass& p) { if (!p.way.empty()) bad.push_back({ p.way[0].x, p.way[0].z, p.Yaw() }); }

constexpr double GRIP = 1.3;                                       // m before and behind its place the tracks carry it
constexpr double ROUGH = .03;                                      // m a blade leaves, however well it is held
constexpr double AFTER = 7;                                        // m a pass may go on beyond the area, to leave there what is too much
void Planner::Straight(const Plot& plot, double x, double z, double yaw, double length, double before) {
    Lane l; const double sn = std::sin(yaw), cs = std::cos(yaw); int first = -1, last = -1;
    for (int i = 0; i <= (int)((before + length + AFTER) / STEP); i++) {
        const double u = i * STEP - before; l.p.push_back({ x + sn * u, z + cs * u });
        const int c = plot.At(l.p.back().x, l.p.back().z);
        if (c >= 0 && plot.kind[(size_t)c] >= RIM) { if (first < 0) first = i; last = i; }
    }
    if (first < 0) return;
    l.p.resize(std::min(l.p.size(), (size_t)last + (size_t)(AFTER / STEP) + 1));
    l.from = std::max(0, first - 1); l.to = last; lanes.push_back(std::move(l));
}
void Planner::Start(const Plot& plot, const Marks& m, const Tool& t, double x, double z) {
    lanes.clear(); lane = 0; start = 0; tool = t; from_x = x; from_z = z; best = {}; best_rate = 0; surplus = plot.Count().Net();
    const double before = tool.lead + tool.tail + 1;
    const auto S = [&](int i) -> const Stick& { return m.sticks[(size_t)i]; };
    if (!m.faces.empty() || m.course.size() < 2) {                 // a pad: lanes in every direction
        double lx = 1e9, lz = 1e9, hx = -1e9, hz = -1e9, turn = 0, longest = 0; const double more = m.faces.empty() ? m.half : 0;
        for (const Stick& s : m.sticks) { lx = std::min(lx, s.x - more); lz = std::min(lz, s.z - more); hx = std::max(hx, s.x + more); hz = std::max(hz, s.z + more); }
        for (const auto& f : m.faces) for (int k = 0; k < 3; k++) { const Stick &a = S(f[(size_t)k]), &b = S(f[(size_t)(k + 1) % 3]); if (const double l = std::hypot(b.x - a.x, b.z - a.z); l > longest && std::min(Inside(m, (a.x + b.x) / 2, (a.z + b.z) / 2), 1.) < .05) { longest = l; turn = std::atan2(b.x - a.x, b.z - a.z); } }
        const double cx = (lx + hx) / 2, cz = (lz + hz) / 2, r = std::hypot(hx - lx, hz - lz) / 2, apart = std::max(tool.width * .5, r / 15);
        for (int d = 0; d < 16; d++) {
            const double yaw = turn + d * road::PI / 8, sn = std::sin(yaw), cs = std::cos(yaw); const int n = (int)std::ceil(r / apart);
            for (int k = -n; k <= n; k++) Straight(plot, cx - sn * r + cs * k * apart, cz - cs * r - sn * k * apart, yaw, 2 * r, before);
        }
        return;
    }
    // a road: lanes along it both ways, and short ones across it
    std::vector<Point> mid;
    for (size_t i = 0; i + 1 < m.course.size(); i++) {
        const Stick &a = S(m.course[i]), &b = S(m.course[i + 1]); const double l = std::hypot(b.x - a.x, b.z - a.z); const int n = std::max(1, (int)std::lround(l / STEP));
        for (int k = mid.empty() ? 0 : 1; k <= n; k++) mid.push_back({ a.x + (b.x - a.x) * k / n, a.z + (b.z - a.z) * k / n });
    }
    for (int round = 0; round < 3; round++) {                      // a dozer does not take a corner on the spot
        const std::vector<Point> was = mid; const int n = (int)was.size();
        for (int i = 1; i + 1 < n; i++) { const int q = std::min({ 3, i, n - 1 - i }); Point s; for (int k = -q; k <= q; k++) { s.x += was[(size_t)(i + k)].x; s.z += was[(size_t)(i + k)].z; } mid[(size_t)i] = { s.x / (2 * q + 1), s.z / (2 * q + 1) }; }
    }
    if (mid.size() < 2) return;
    const auto Dir = [&](int i) { const int n = (int)mid.size(); const Point &a = mid[(size_t)std::max(0, i - 2)], &b = mid[(size_t)std::min(n - 1, i + 2)]; return std::atan2(b.x - a.x, b.z - a.z); };
    const double side = std::max(0., m.half - tool.width / 2); const int lanes_ = side > .2 ? std::max(1, (int)std::ceil(side / (tool.width * .6))) : 0;
    for (int back = 0; back < 2; back++) for (int k = -lanes_; k <= lanes_; k++) {
        Lane l; const int n = (int)mid.size(), pre = (int)(before / STEP), post = (int)(AFTER / STEP); const double u = lanes_ ? side * k / lanes_ : 0;
        for (int i = -pre; i < n + post; i++) {
            const int q = std::clamp(i, 0, n - 1), j = back ? n - 1 - q : q; const double yaw = Dir(j) + (back ? road::PI : 0), on = (i - q) * STEP, sn = std::sin(yaw), cs = std::cos(yaw);
            l.p.push_back({ mid[(size_t)j].x + cs * u + sn * on, mid[(size_t)j].z - sn * u + cs * on });
        }
        l.from = pre - 1; l.to = pre + n - 1; lanes.push_back(std::move(l));
    }
    for (int i = 2; i + 2 < (int)mid.size(); i += std::max(4, (int)mid.size() / 150)) for (const double q : { road::PI / 2, -road::PI / 2 }) {
        const double yaw = Dir(i) + q; Straight(plot, mid[(size_t)i].x - std::sin(yaw) * (m.half + .5), mid[(size_t)i].z - std::cos(yaw) * (m.half + .5), yaw, 2 * m.half + 1, before);
    }
}
bool Planner::Step(const Plot& plot, int cells) {
    while (cells > 0) {
        if (lane >= lanes.size()) return true;
        const Lane& l = lanes[lane]; start = std::max(start, l.from);
        if (start > l.to) { lane++; start = 0; continue; }
        cells -= (int)Try(plot, l, start); start += 3;
    }
    return lane >= lanes.size();
}
double Planner::Try(const Plot& plot, const Lane& l, int s0) {
    const int n = (int)l.p.size(), across = std::max(3, (int)std::ceil(tool.width / plot.cell)), ahead = 3; const double wide = tool.width / across, a = STEP * wide; double seen = 1;
    const auto Dir = [&](int i, double* sn, double* cs) { const Point &p = l.p[(size_t)std::max(0, i - 1)], &q = l.p[(size_t)std::min(n - 1, i + 1)]; const double d = std::max(1e-6, std::hypot(q.x - p.x, q.z - p.z)); *sn = (q.x - p.x) / d; *cs = (q.z - p.z) / d; };
    double sn, cs; Dir(s0, &sn, &cs);
    const double yaw = std::atan2(sn, cs); const Point& p0 = l.p[(size_t)s0];
    for (const Was& b : bad) if (std::hypot(b.x - p0.x, b.z - p0.z) < 1.8 && std::fabs(road::Turned(b.yaw - yaw)) < .5) return seen;
    { // something to take along right at the start, or a later start does the same
        double e = -1e9; for (int i = s0; i < std::min(n, s0 + 5); i++) if (const int c = plot.At(l.p[(size_t)i].x, l.p[(size_t)i].z); c >= 0 && plot.kind[(size_t)c] >= RIM && std::isfinite(plot.y[(size_t)c])) e = std::max<double>(e, plot.y[(size_t)c] - plot.mark[(size_t)c]);
        for (const double u : { -.35, .35 }) for (int i = s0; i < std::min(n, s0 + 5); i += 2) if (const int c = plot.At(l.p[(size_t)i].x + cs * u * tool.width, l.p[(size_t)i].z - sn * u * tool.width); c >= 0 && plot.kind[(size_t)c] >= RIM && std::isfinite(plot.y[(size_t)c])) e = std::max<double>(e, plot.y[(size_t)c] - plot.mark[(size_t)c]);
        seen += 10;
        if (e < .02) return seen;
    }
    // room for the dozer behind its blade
    double last = NAN; std::vector<double> behind;
    for (double v = 0; v <= tool.lead + tool.tail; v += 1) {
        double mid = NAN; for (const double u : { 0., -tool.half, tool.half }) { const int c = plot.At(p0.x - sn * v + cs * u, p0.z - cs * v - sn * u); if (c < 0 || plot.solid[(size_t)c] || !std::isfinite(plot.y[(size_t)c])) return seen; if (u == 0) mid = plot.y[(size_t)c]; }
        if (std::isfinite(last) && std::fabs(mid - last) > .55) return seen;
        last = mid; behind.push_back(mid); seen += 3;
    }
    // the ground along it, as far as nothing stands there
    ground.clear(); marks.clear(); kinds.clear(); high.clear(); mean.clear(); floor_.clear(); int len = 0; constexpr int MOST = 130;
    for (int i = s0; i < n && len < MOST; i++, len++) {
        double si, co; Dir(i, &si, &co); bool stop = false; float out = -1e9f, sum = 0, was = 0; int beside = 0;
        for (int k = 0; k < across; k++) {
            const double u = (k + .5) * wide - tool.width / 2; const int c = plot.At(l.p[(size_t)i].x + co * u, l.p[(size_t)i].z - si * u);
            if (c < 0 || plot.solid[(size_t)c] || !std::isfinite(plot.y[(size_t)c]) || !std::isfinite(plot.mark[(size_t)c])) { stop = true; break; }
            const float e = plot.y[(size_t)c] - plot.mark[(size_t)c]; ground.push_back(e); kinds.push_back(plot.kind[(size_t)c]); sum += e;
            if (plot.kind[(size_t)c] < RIM) { const float o = plot.first[(size_t)c] - plot.mark[(size_t)c]; out = std::max(out, o); was += o; beside++; }
            if (k == across / 2) marks.push_back(plot.mark[(size_t)c]);
        }
        seen += across;
        if (stop) { ground.resize((size_t)len * (size_t)across); kinds.resize(ground.size()); marks.resize((size_t)len); len -= ahead; break; }
        mean.push_back(sum / (float)across);
        // never into what lies outside. What is too much is spread there in layers, it is no wall then that the next pass cannot get over
        floor_.push_back(beside == across ? was / (float)across + std::max((float)tool.fill, mean.back() - was / (float)across - (float)tool.layer) : beside ? out + .05f : -1e9f);
    }
    if (len < 5) return seen;
    // How high the edge is held. Both cut and fill go in layers, and along the ground as it is without its bumps: a dozer that digs a step or dumps one
    // rocks on it the next time, and its blade with it
    for (int i = 0; i < len; i++) {
        float t = 0; int m = 0; for (int q = std::max(0, i - 3); q <= std::min((int)mean.size() - 1, i + 3); q++, m++) t += mean[(size_t)q];
        t /= (float)m; const float cut = (float)tool.layer, fill = (float)tool.fill;
        high.push_back(std::max(t > cut ? t - cut : t < -fill ? t + fill : 0.f, floor_[(size_t)i]));
        // how far it gets over and under the tracks, which stand on what the blade left and lean with it
        const auto stands = [&](double v) {                        // the ground v m along the pass from here
            const int b = i + (int)std::lround(v / STEP); if (b < 0) return behind[std::min(behind.size() - 1, (size_t)(-b * STEP))];
            if (b > i) return (double)marks[(size_t)i] + high[(size_t)i];      // not worked out yet
            return (double)marks[(size_t)b] + std::min(high[(size_t)b], *std::max_element(ground.begin() + b * across, ground.begin() + (b + 1) * across));
        };
        const double f = stands(-tool.lead + GRIP), b = stands(-tool.lead - GRIP), at = (f + b) / 2 + std::clamp((f - b) / (2 * GRIP), -.4, .4) * tool.lead;
        high.back() = (float)std::clamp<double>(high.back(), at - tool.down - marks[(size_t)i], at + tool.up - marks[(size_t)i]);
    }
    constexpr float RAMP = .15f * (float)STEP;
    for (int i = 1; i < len; i++) high[(size_t)i] = std::max(high[(size_t)i], high[(size_t)i - 1] - RAMP);
    for (int i = len - 2; i >= 0; i--) high[(size_t)i] = std::max(high[(size_t)i], high[(size_t)i + 1] - RAMP);
    // what it does to the ground
    double load = 0, gain = 0, lost = 0, moved = 0; const double way = std::hypot(p0.x - from_x, p0.z - from_z); int good = -1; double good_rate = best_rate, good_gain = 0; bool good_out = false;
    for (int i = 0; i < len; i++) {
        const float* e = &ground[(size_t)(i * across)]; const uint8_t* kn = &kinds[(size_t)(i * across)]; const double v = high[(size_t)i]; double cut = 0, gap = 0, top = -1e9;
        for (int k = 0; k < across; k++) { if (e[k] > v) cut += std::max(0., e[k] - v - ROUGH) * a; else gap += std::max(0., v - e[k] - ROUGH) * a; top = std::max<double>(top, e[k]); }
        const double takes = cut > 0 ? std::min(1., std::max(0., tool.holds - load) / cut) : 0;
        if (cut > .01 && takes < .3) high[(size_t)i] = (float)std::max<double>(v, top - .03);      // it is full: over the rest it goes
        load += cut * takes; moved += cut * takes;
        const double gives = gap > 0 ? std::min(1., load / gap) : 0; load -= gap * gives;
        for (int k = 0; k < across; k++) {
            const double to = e[k] > v ? e[k] - std::max(0., e[k] - v - ROUGH) * takes : e[k] + std::max(0., v - e[k] - ROUGH) * gives;
            if (kn[k] == IN_IT) gain += (std::fabs(e[k]) - std::fabs(to)) * a; else if (kn[k] < RIM) lost += (to - e[k]) * a;
        }
        if (i < 5) continue;
        // and when it ended here, with what is before the blade left there
        double left = 0, away = lost, bury = 0; const double each = load / (ahead * across * a);
        for (int j = i + 1; j <= i + ahead; j++) for (int k = 0; k < across; k++) {
            const size_t g = (size_t)(j * across + k);
            if (g >= ground.size()) { away += each * a; continue; }      // the last of its lane lies outside
            if (kinds[g] == IN_IT) left += (std::fabs(ground[g] + each) - std::fabs(ground[g])) * a; else { away += each * a; if (kinds[g] != OUTSIDE) bury += each * a; }
        }
        const double worth = gain - left - std::max(0., away - std::max(0., surplus)) - bury * .7, takes_s = (i * STEP) * 1.7 + way * .6 + 12, rate = worth / takes_s;
        if (worth > .12 && moved > .1 && rate > good_rate) { good_rate = rate; good = i; good_gain = worth; good_out = away > .3; }
    }
    seen += len * across;
    if (good < 0) return seen;
    best_rate = good_rate; best = {}; best.gain = good_gain; best.out = good_out;
    best.way.assign(l.p.begin() + s0, l.p.begin() + s0 + good + 1); best.over.assign(high.begin(), high.begin() + good + 1);
    return seen;
}
}
