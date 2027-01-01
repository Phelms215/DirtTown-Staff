#include "arm.h"
#include <algorithm>

namespace work {
static constexpr double PI = 3.14159265358979323846;
static double Near(double a, double lo, double hi) { const double mid = (lo + hi) / 2; return mid + std::remainder(a - mid, 2 * PI); }
Spot3 Teeth(const Arm& a, const Joints& j) {
    const double s = j.boom - j.stick, d = s - j.bucket + a.bent;
    const double r = a.ahead + a.boom * std::cos(j.boom) + a.stick * std::cos(s) + a.tooth * std::cos(d);
    return { j.turn + std::atan2(a.left, r), std::hypot(r, a.left), a.high + a.boom * std::sin(j.boom) + a.stick * std::sin(s) + a.tooth * std::sin(d), d };
}
static bool Exact(const Arm& a, double r, double h, double dip, Joints* o) {
    const double x = r - a.ahead - a.tooth * std::cos(dip), y = h - a.high - a.tooth * std::sin(dip), d = std::hypot(x, y);
    if (d > a.boom + a.stick - .01 || d < std::fabs(a.boom - a.stick) + .01) return false;
    const double in = std::acos(std::clamp((a.boom * a.boom + d * d - a.stick * a.stick) / (2 * a.boom * d), -1., 1.));
    o->boom = Near(std::atan2(y, x) + in, a.lo[0], a.hi[0]);
    o->stick = Near(o->boom - std::atan2(y - a.boom * std::sin(o->boom), x - a.boom * std::cos(o->boom)), a.lo[1], a.hi[1]);
    o->bucket = Near(o->boom - o->stick + a.bent - dip, a.lo[2], a.hi[2]);
    const double v[3] = { o->boom, o->stick, o->bucket };
    for (int k = 0; k < 3; k++) if (v[k] < a.lo[k] - 1e-6 || v[k] > a.hi[k] + 1e-6) return false;
    return true;
}
bool Solve(const Arm& a, const Spot3& to, Joints* out, double slack) {
    if (!(to.reach > std::fabs(a.left) + .1)) return false;
    Joints j;
    j.turn = to.turn - std::asin(a.left / to.reach);
    const double r = std::sqrt(to.reach * to.reach - a.left * a.left);
    for (double off = 0; off <= slack + 1e-9; off += .07) for (const double d : { to.dip - off, to.dip + off }) if (Exact(a, r, to.up, d, &j)) { *out = j; return true; }
    return false;
}
Spot3 ArmNow::Seen(double px, double py, double pz, double dip) const {
    const double d[3] = { px - x, py - y, pz - z };
    const auto on = [&](const double* v) { return d[0] * v[0] + d[1] * v[1] + d[2] * v[2]; };
    return { std::atan2(on(left), on(ahead)), std::hypot(on(left), on(ahead)), on(up), dip };
}
bool ArmNow::Measure() {
    Arm a = arm;
    a.tooth = a.bent = 0;
    const Spot3 pin = Teeth(a, at), t = Seen(teeth[0], teeth[1], teeth[2], 0);
    const double r = t.reach * t.reach > a.left * a.left ? std::sqrt(t.reach * t.reach - a.left * a.left) : 0, p = std::sqrt(std::max(0., pin.reach * pin.reach - a.left * a.left)), dx = r - p, dy = t.up - pin.up;
    arm.tooth = std::hypot(dx, dy);
    if (!(arm.tooth > .15 && arm.tooth < 4)) return false;
    arm.bent = std::remainder(std::atan2(dy, dx) - (at.boom - at.stick - at.bucket), 2 * PI);
    return t.reach < 1 || std::fabs(std::remainder(t.turn - Teeth(arm, at).turn, 2 * PI)) * t.reach < .8;
}
}
