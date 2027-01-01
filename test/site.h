// Made-up ground in small cells, and a dozer on it: it stands on what is under its tracks, its blade is held to the mark by a servo as the game's is, takes off
// what is over its edge, carries so much, loses the rest to both sides, and has to be strong enough for what it pushes. No dirt is made or lost
#pragma once
#include "../src/work/leveler.h"
#include "world.h"

struct Site : World, grade::Ground {
    static constexpr double C = .25; int n; std::vector<double> y; grade::Marks marks; bool gone = false, no_hold = false;
    road::State s; double left = 0, right = 0, vl = 0, vr = 0, rise = 0, tall = 0, pitch = 0, load = 0, skew = 0, turn = 0, over = grade::UP, strong = 6.5, hard = 0, quick = getenv("QUICK") ? atof(getenv("QUICK")) : .45; bool held = false, hit = false; int flips = 1; float lift = 0;
    double lead = 3.6, width = 4.2, stay = 0, holds = 3.7, gauge = 2.6;
    Site(int m, const std::function<double(double, double)>& h) : n((int)(m / C)), y((size_t)n * (size_t)n) { for (int k = 0; k < n; k++) for (int i = 0; i < n; i++) y[(size_t)(k * n + i)] = h((i + .5) * C - n * C / 2, (k + .5) * C - n * C / 2); }
    int At(double x, double z) const { const int i = (int)std::floor(x / C + n / 2.), k = (int)std::floor(z / C + n / 2.); return i >= 0 && k >= 0 && i < n && k < n ? k * n + i : -1; }
    double H(double x, double z) const { const int c = At(x, z); return c < 0 ? 0 : y[(size_t)c]; }
    double Sum() const { double v = load; for (const double h : y) v += h * C * C; return v; }
    // Ground
    double Height(double x, double z) override { return At(x, z) < 0 ? NAN : H(x, z); }
    bool Mark(double x, double z, double* out) override { return Surface(marks, x, z, out); }
    static bool Surface(const grade::Marks& m, double x, double z, double* out) {
        if (m.sticks.empty()) return false;
        const auto S = [&](int i) { return m.sticks[(size_t)i]; };
        for (const auto& f : m.faces) { const auto a = S(f[0]), b = S(f[1]), c = S(f[2]); const double d = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z), u = ((x - a.x) * (c.z - a.z) - (c.x - a.x) * (z - a.z)) / d, v = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / d; if (u >= -1e-9 && v >= -1e-9 && u + v <= 1 + 1e-9) { *out = a.y + u * (b.y - a.y) + v * (c.y - a.y); return true; } }
        double best = 1e9; const auto line = [&](const grade::Stick& a, const grade::Stick& b) { const double dx = b.x - a.x, dz = b.z - a.z, l = std::max(1e-9, dx * dx + dz * dz), t = std::clamp(((x - a.x) * dx + (z - a.z) * dz) / l, 0., 1.), d = std::hypot(x - a.x - dx * t, z - a.z - dz * t); if (d < best) { best = d; *out = a.y + (b.y - a.y) * t; } };
        for (const auto& f : m.faces) for (int k = 0; k < 3; k++) line(S(f[(size_t)k]), S(f[(size_t)(k + 1) % 3]));
        if (m.faces.empty()) { if (m.course.size() == 1) { *out = S(m.course[0]).y; return true; } for (size_t i = 0; i + 1 < m.course.size(); i++) line(S(m.course[i]), S(m.course[i + 1])); }
        return true;
    }
    bool Read(int area, grade::Marks* out) override { if (gone || area != 2) return false; *out = marks; return true; }
    bool Blade(Truck, grade::Edge* e) override { const double sn = std::sin(s.yaw), cs = std::cos(s.yaw); *e = { s.x + sn * lead, tall + pitch * lead + rise, s.z + cs * lead, std::cos(s.yaw + skew), -std::sin(s.yaw + skew), width }; return true; }
    bool Hold(Truck, int, double o) override { if (no_hold) return false; held = true; over = o; return true; }
    void Turn(Truck, float lever) override { turn = lever; }
    void LetGo(Truck) override { held = false; over = 0; turn = 0; }
    std::vector<road::Round> Rounds() override { return trees; }
    // Yard
    bool There(Truck) override { return !full; }
    bool Look(Truck, road::State* o) override { *o = s; return true; }
    void Drive(Truck, const Rig&, const road::Input& in) override { left = in.brake > .5f ? 0 : std::clamp(in.gas - in.steer * flips, -1.f, 1.f); right = in.brake > .5f ? 0 : std::clamp(in.gas + in.steer * flips, -1.f, 1.f); }
    void Ask(int who, const road::Question& q) override { land = Flat((int)(n * C), (int)(n * C), [&](double x, double z) { return (float)H(x, z); }); World::Ask(who, q); }
    void Put(double x, double z, double v) { if (const int c = At(x, z); c >= 0) y[(size_t)c] += v / (C * C); }
    void Slump(double x, double z, double r) {                     // a wall of dirt does not stand
        const int i0 = std::max(1, (int)((x - r) / C + n / 2.)), i1 = std::min(n - 2, (int)((x + r) / C + n / 2.)), k0 = std::max(1, (int)((z - r) / C + n / 2.)), k1 = std::min(n - 2, (int)((z + r) / C + n / 2.));
        for (int k = k0; k <= k1; k++) for (int i = i0; i <= i1; i++) for (const int o : { 1, n, n - 1, n + 1 }) { double &a = y[(size_t)(k * n + i)], &b = y[(size_t)(k * n + i + o)]; const double most = C * .9 * (o == 1 || o == n ? 1 : 1.41), d = a - b; if (std::fabs(d) > most) { const double m = (std::fabs(d) - most) / 2.2 * (d > 0 ? 1 : -1); a -= m; b += m; } }
    }
    int beat = 0;
    void Go(double dt) {
        clock += dt; if (driven) { left = right = 0; }
        double sn = std::sin(s.yaw), cs = std::cos(s.yaw);
        const auto under = [&](double v) { double h = 0; for (const double u : { -1., 1. }) for (const double o : { -.4, 0., .4 }) h += H(s.x + sn * (v + o) + cs * u, s.z + cs * (v + o) - sn * u); return h / 6; };
        const double f = under(1.3), b = under(-1.3); const double soft = std::min(1., dt / .15); tall += ((f + b) / 2 - tall) * soft; pitch += ((f - b) / 2.6 - pitch) * soft;
        // the servo
        grade::Edge e; Blade(1, &e); double mark = 0; if (Mark(e.x, e.z, &mark) && held) rise += std::clamp((mark + over - e.y) * 4, -1., 1.) * quick * dt;
        rise = std::clamp(rise, -.45, .95); skew += turn * .3 * dt * flips; Blade(1, &e);
        // the tracks, as strong as they are
        double cut = 0; const double v0 = (vl + vr) / 2;
        const double need = load + hard * 3, most = 2.4 * std::max(0., 1 - std::max(0., need - 2) / (strong - 2));
        const auto track = [&](double& v, double lever) { double to = lever * 2.4; if (v0 > -.05 && to > most) to = most; to -= pitch * 1.2; if (lever == 0) to = 0; v += std::clamp(to - v, -2.5 * dt, 2.5 * dt); };
        track(vl, left); track(vr, right);
        s.speed = (vl + vr) / 2; const double w = (vr - vl) / gauge; const double yaw = s.yaw + w * dt, x = s.x + std::sin(yaw) * s.speed * dt, z = s.z + std::cos(yaw) * s.speed * dt;
        bool stop = false; for (double v = -4; v <= lead + .1; v += .5) for (const double u : { -1.5, 0., 1.5 }) { const double px = x + std::sin(yaw) * v + std::cos(yaw) * u, pz = z + std::cos(yaw) * v - std::sin(yaw) * u; for (const auto& t : trees) if (std::hypot(px - t.x, pz - t.z) < t.r + .3) stop = true; for (const auto& o : machines) if (road::Away(o, px, pz) < .3) stop = true; }
        if (stop) { vl = vr = 0; s.speed = 0; hit = true; } else { s.yaw = yaw; s.x = x; s.z = z; }
        // the blade
        Blade(1, &e); hard = 0; sn = std::sin(s.yaw); cs = std::cos(s.yaw);
        double gx = 0, mx = 0; if (held && Mark(e.x + e.ax, e.z + e.az, &gx) && Mark(e.x, e.z, &mx)) gx = std::clamp(gx - mx, -.2, .2); else gx = 0;
        const int q = (int)(width / .125); double low = 0;
        for (int i = 0; i < q; i++) {
            const double u = (i + .5) * width / q - width / 2, px = e.x + e.ax * u, pz = e.z + e.az * u, edge = e.y + gx * u; const int c = At(px, pz); if (c < 0) continue;
            double& h = y[(size_t)c]; low += std::max(0., edge - h) / q;
            if (h > edge) { const double t = h - edge; cut += t * C * C; load += t * C * C; h = edge; }
            else if (load > 0 && s.speed > .05 && edge - h < .6) { const double g = std::min(load, (edge - h) * C * C); h += g / (C * C); load -= g; }
        }
        hard = cut / std::max(.02, std::fabs(s.speed) * dt) / 2;   // m2 it cuts through
        hard = std::min(hard, 2.);
        if (load > holds) { const double g = (load - holds) * std::min(1., dt * 2); load -= g; for (const double u : { -width / 2 - .2, width / 2 + .2 }) Put(e.x + e.ax * u + sn * .2, e.z + e.az * u + cs * .2, g / 2); }
        if (load > 0 && (low > .25 || s.speed < -.05)) { const double g = std::min(load, 3 * dt + load * dt * 3); load -= g; for (int i = 0; i < 24; i++) { const double u = (i % 8 + .5) * width / 8 - width / 2, v = .2 + (i / 8) * .3; Put(e.x + e.ax * u + sn * v, e.z + e.az * u + cs * v, g / 24); } }
        if (++beat % 6 == 0) Slump(e.x, e.z, 3.2);
    }
};
