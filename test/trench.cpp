// A trench dug in made-up ground by a made-up excavator: its joints have speeds, its bucket fills, too deep a bite stops it, and dirt slides
#include "../src/work/trench.h"
#include "check.h"
#include "made.h"
#include "world.h"
#include <cstring>

struct Pit : World {
    static constexpr double C = .25; static constexpr int N = 360;  // 90 x 90 m around 0, 0
    std::vector<float> y, loose, was; std::vector<uint8_t> rock;
    Arm arm; Joints at{ 0, .9, 1.9, .6 }; double v[4] = {}; Levers lev; road::Input drive; bool sits = false, gone_sticks = false, arm_bad = false; double in = 0, holds = 1.1, stands = 1e9, slope = .7;
    double x = 0, z = -12, yaw = 0, hand = 1, slew_sign = 1, tx = 0, ty = 0, tz = 0, hurt = 1e9; int over = 0; bool near_person = false; std::vector<road::Box> things; double tracks = 2.2, beside = 1.5, lift = 1.1; std::vector<Mark> sticks;
    Pit(const std::function<double(double, double)>& h = [](double, double) { return 0.; }) {
        land = Flat(90, 90);
        for (int i = 0; i < N * N; i++) y.push_back((float)h(X(i % N), X(i / N)));
        was = y; loose.assign(y.size(), 0); rock.assign(y.size(), 0);
        arm.left = .05; arm.high = .9; arm.ahead = .4; arm.boom = 5.6; arm.stick = 2.9; arm.tooth = 1.45; arm.bent = .1; arm.width = 1.2;
        const double lo[3] = { -.9, .5, -.6 }, hi[3] = { 1.1, 2.6, 2.2 }; std::copy(lo, lo + 3, arm.lo); std::copy(hi, hi + 3, arm.hi);
        cars[1] = {}; next = 2;
    }
    static double X(int i) { return (i + .5) * C - N * C / 2; }
    int At(double px, double pz) const { const int i = (int)std::floor((px + N * C / 2) / C), k = (int)std::floor((pz + N * C / 2) / C); return i >= 0 && k >= 0 && i < N && k < N ? k * N + i : -1; }
    double Ground(double px, double pz) override { const int i = At(px, pz); return i < 0 ? NAN : y[(size_t)i]; }
    std::string Stuff(double px, double pz) override { const int i = At(px, pz); return i >= 0 && rock[(size_t)i] ? "granite" : "soil"; }
    bool There(Truck) override { return true; }
    bool Taken(Truck) override { return sits; }
    bool Look(Truck, road::State* s) override { *s = { x, z, yaw, 0, 1 }; return true; }
    road::Around Around(Truck) override { road::Around a; a.boxes = things; a.person = person; a.px = px; a.pz = pz; return a; }
    void Drive(Truck, const Rig&, const road::Input& i) override { drive = i; }
    void Work(Truck, const Rig&, const Levers& l) override { lev = l; }
    bool Marked(const std::vector<Mark>&) override { return !gone_sticks; }
    bool Told(int who, road::Answer* a) override {
        if (clock < when[who]) return false;
        road::Land l = land; for (size_t i = 0; i < l.y.size(); i++) l.y[i] = (float)Ground(l.X((int)i), l.Z((int)i));
        *a = road::Think(asked[who], l, things, trees); return true;
    }
    std::vector<road::Round> Trunks(double, double, double) override { return trees; }
    double High() { return Ground(x, z) + lift; }
    void Axes(double l[3], double u[3], double f[3]) {             // it leans with the ground under its tracks
        const double sn = std::sin(yaw), cs = std::cos(yaw), p = (Ground(x + sn * 2, z + cs * 2) - Ground(x - sn * 2, z - cs * 2)) / 4, q = (Ground(x + cs * 1.5, z - sn * 1.5) - Ground(x - cs * 1.5, z + sn * 1.5)) / 3, n = std::sqrt(1 + p * p);
        f[0] = sn / n; f[1] = p / n; f[2] = cs / n; l[0] = cs; l[1] = q; l[2] = -sn;
        const double on = l[0] * f[0] + l[1] * f[1] + l[2] * f[2]; for (int k = 0; k < 3; k++) l[k] -= f[k] * on; const double m = std::sqrt(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]); for (int k = 0; k < 3; k++) l[k] /= m;
        u[0] = f[1] * l[2] - f[2] * l[1]; u[1] = f[2] * l[0] - f[0] * l[2]; u[2] = f[0] * l[1] - f[1] * l[0];
    }
    void Place(const Joints& j, double* ax, double* ay, double* az) { const Spot3 t = Teeth(arm, j); double l[3], u[3], f[3]; Axes(l, u, f); const double a = std::sin(t.turn) * t.reach, b = std::cos(t.turn) * t.reach; *ax = x + l[0] * a + u[0] * t.up + f[0] * b; *ay = High() + l[1] * a + u[1] * t.up + f[1] * b; *az = z + l[2] * a + u[2] * t.up + f[2] * b; }
    bool ArmOf(Truck, ArmNow* n, std::string* why) override {
        if (arm_bad) { *why = "it has no bucket"; return false; }
        n->arm = arm; n->arm.tooth = 0; n->arm.bent = 0; n->at = at; n->x = x; n->y = High(); n->z = z;
        Axes(n->left, n->up, n->ahead);
        Place(at, &n->teeth[0], &n->teeth[1], &n->teeth[2]); return true;
    }
    void Slide(double px, double pz, double r) {                   // steep loose dirt goes down
        const int ci = At(px, pz), m = (int)(r / C); if (ci < 0) return;
        for (int pass = 0; pass < 3; pass++) for (int k = std::max(1, ci / N - m); k <= std::min(N - 2, ci / N + m); k++) for (int i = std::max(1, ci % N - m); i <= std::min(N - 2, ci % N + m); i++) {
            const size_t a = (size_t)(k * N + i);
            for (const int d : { 1, -1, N, -N }) {
                const size_t b = (size_t)((int)a + d); const double fall = y[a] - y[b], can = loose[a] > .001 ? slope : stands;
                if (fall <= can * C + .01) continue;
                double go = (fall - can * C) * .3; if (can == slope) go = std::min<double>(go, loose[a]);
                y[a] -= (float)go; y[b] += (float)go; loose[a] = std::max(0.f, loose[a] - (float)go); loose[b] += (float)go;
            }
        }
    }
    void Go(double dt) {
        clock += dt;
        const double to[4] = { lev.turn * .7 * slew_sign, lev.boom * .55, lev.stick * .8, lev.bucket * 1.2 };
        double ox, oy, oz; Place(at, &ox, &oy, &oz);
        double* j[4] = { &at.turn, &at.boom, &at.stick, &at.bucket };
        for (int k = 0; k < 4; k++) {
            v[k] += std::clamp(to[k] - v[k], -4 * dt, 4 * dt);
            const double b = *j[k]; *j[k] += v[k] * dt;
            if (k) *j[k] = std::clamp(*j[k], arm.lo[k - 1], arm.hi[k - 1]);
            double ax, ay, az; Place(at, &ax, &ay, &az);
            double under = 0; bool hard = false; const double side = yaw + at.turn;
            for (double u = -arm.width / 2 + .1; u <= arm.width / 2; u += .25) { const int c = At(ax + std::cos(side) * u, az - std::sin(side) * u); if (c < 0) continue; const double d = y[(size_t)c] - ay; under = std::max(under, d); if (d > .02 && rock[(size_t)c]) hard = true; }
            if ((hard || under > .62) && ay < oy + 1e-4) { *j[k] = b; v[k] = 0; }      // it holds, and only up is a way out
            else if ((hard || under > .62) && ay - oy < 1e-3 && std::hypot(ax - ox, az - oz) > 1e-3) { *j[k] = b; v[k] = 0; }
        }
        Place(at, &tx, &ty, &tz);
        const double side = yaw + at.turn, dip = -1.9 + road::Turned(Teeth(arm, at).dip + 1.9);
        const int cuts = (int)std::ceil((arm.width - .1) / .12);
        for (int i_ = 0; i_ <= cuts; i_++) {
            const double u = -arm.width / 2 + .05 + (arm.width - .1) * i_ / cuts;
            const int c = At(tx + std::cos(side) * u, tz - std::sin(side) * u); if (c < 0) continue; const size_t i = (size_t)c;
            if (y[i] > ty && !rock[i] && in < holds) { const double d = std::min<double>(y[i] - ty, (holds - in) / C / C); y[i] -= (float)d; loose[i] = std::max(0.f, loose[i] - (float)d); in += d * C * C; }
        }
        if (dip > -1.5 && in > 0) { const double out = std::min(in, (dip > -1.25 ? 2 : 1) * dt); in -= out; for (const double a : { -.3, 0., .3 }) for (const double b : { -.3, 0., .3 }) if (const int c = At(tx + a, tz + b); c >= 0) { y[(size_t)c] += (float)(out / 9 / C / C); loose[(size_t)c] += (float)(out / 9 / C / C); } Slide(tx, tz, 4); }
        if ((int)(clock * 60) % 6 == 0) Slide(tx, tz, 2.5);
        const double gas = drive.brake > .5 ? 0 : drive.gas, st = drive.brake > .5 ? 0 : drive.steer;
        yaw += hand * st * .6 * dt; x += std::sin(yaw) * gas * 1.4 * dt; z += std::cos(yaw) * gas * 1.4 * dt;
        for (const double a : { -tracks, -tracks / 2, 0., tracks / 2, tracks }) for (const double b : { -beside, 0., beside }) { const int c = At(x + std::sin(yaw) * a + std::cos(yaw) * b, z + std::cos(yaw) * a - std::sin(yaw) * b); if (c >= 0 && was[(size_t)c] - y[(size_t)c] > .35) over++; }
        if (person) { const double d = std::hypot(px - tx, pz - tz); if (d < 1.9 && std::hypot(tx - ox, tz - oz) / dt > .25) near_person = true; }
    }
};
static Rig Excavator() { Rig r; r.item = "excavator"; r.title = "Excavator"; r.tracks = true; r.truck = { 1.7, 7, 3.6, 5, 5 / 3.6, .3, .18 }; return r; }
struct Result { double low = 0, high = -1e9, near_edge = 0; int off = 0; };      // what is left at the bottom, what lies within 1 m of the edge
static Result Look(Pit& p, const Ditch& d) {
    Result r; std::vector<Leg> legs; Legs(d.line, &legs); const double w = std::max(d.width, p.arm.width); int n = 0;
    for (const Leg& l : legs) for (double s = .4; s < l.Long() - .4; s += .25) {
        for (double u = w < .5 ? 0 : -w / 2 + .2; u <= std::max(w / 2 - .19, .01); u += .2) { const Mark m = l.Beside(s, u); const double v = p.Ground(m.x, m.z) - (l.On(s).y - d.below); r.low = std::min(r.low, v); r.high = std::max(r.high, v); if (v > .36) r.off++; }
        for (const int side : { 1, -1 }) for (const double u : { .3, .6, .9 }) { const Mark m = l.Beside(s, side * (w / 2 + u)); bool other = false; for (const Leg& o : legs) if (&o != &l && o.Away(m.x, m.z, 0) < w / 2 + .3) other = true; const int c = p.At(m.x, m.z); if (!other && c >= 0) { n++; r.near_edge += std::max(0.f, p.y[(size_t)c] - p.was[(size_t)c]); } }
    }
    r.near_edge /= std::max(1, n);
    return r;
}
static double Run(Pit& p, Digger& d, double most, const std::function<void(double)>& each = {}) {
    double t = 0; static const bool talk = getenv("TALK"); double next = 0;
    for (; t < most && !d.Over(); t += 1 / 60.) { if (each) each(t); d.Step(1 / 60., p); p.Go(1 / 60.); if (talk && t > next) { next = t + 5; const Spot3 s = Teeth(p.arm, p.at); printf("%6.0f %s | at %.2f %.2f yaw %.2f turn %.2f reach %.2f up %.2f dip %.2f in %.2f y %.2f\n", t, d.Doing().c_str(), p.x, p.z, p.yaw, p.at.turn, s.reach, s.up, s.dip, p.in, p.ty); } }
    return t;
}
static std::string Last(const Pit& p) { return p.said.empty() ? "" : p.said.back(); }
static bool Has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }

static void Kinematics() {
    Pit p; int n = 0;
    for (double r = 3; r < 10; r += .37) for (double u = -5; u < 4; u += .31) for (double d = -3; d < -1; d += .4) { Joints j; if (!Solve(p.arm, { .3, r, u, d }, &j, 0)) continue; const Spot3 s = Teeth(p.arm, j); n++; NEAR(s.turn, .3, 1e-6); NEAR(s.reach, r, 1e-6); NEAR(s.up, u, 1e-6); NEAR(s.dip, d, 1e-6); }
    CHECK(n > 300);
    Joints j; CHECK(!Solve(p.arm, { 0, 14, 0, -1.9 }, &j)); CHECK(!Solve(p.arm, { 0, 5, -12, -1.9 }, &j));
    p.yaw = .7; p.at = { .4, .5, 1.6, .5 }; ArmNow a; std::string w; p.ArmOf(1, &a, &w); CHECK(a.Measure()); NEAR(a.arm.tooth, 1.45, 1e-6); NEAR(a.arm.bent, .1, 1e-6); NEAR(a.Yaw(), .7, 1e-9);
    a.at.turn = -.4; CHECK(!a.Measure());                          // a house that turns the other way than we think is noticed
}
static void Lines_() {
    std::vector<Leg> l;
    CHECK(Legs({ { 0, 0, 0 }, { 0, 0, 20 } }, &l).empty() && l.size() == 1); NEAR(l[0].Long(), 20, 1e-9); NEAR(l[0].Beside(5, 2).x, 2, 1e-9); NEAR(l[0].On(23).z, 23, 1e-9);
    CHECK(Legs({ { 0, 0, 0 }, { 0, -1, 10 }, { 10, -1, 10 } }, &l).empty() && l.size() == 2); NEAR(l[0].On(5).y, -.5, 1e-9);
    CHECK(!Legs({ { 0, 0, 0 }, { 0, 0, 10 }, { 1, 0, 1 } }, &l).empty()); CHECK(!Legs({ { 0, 0, 0 } }, &l).empty()); CHECK(!Legs({ { 0, 0, 0 }, { .1, 0, 0 } }, &l).empty());
    std::vector<Mark> arc; for (int i = 0; i <= 18; i++) arc.push_back({ 8 - 8 * std::cos(i * 5 * road::PI / 180), 0, 8 * std::sin(i * 5 * road::PI / 180) });
    CHECK(Legs(arc, &l).empty() && l.size() >= 2);
}
static void Digs(const char* what, Pit& p, const Ditch& d, double pace, double most, double heap = .06, const Rig& rig = Excavator()) {
    Digger g(7, 1, 1, rig, pace, d); const double t = Run(p, g, most); const Result r = Look(p, d);
    printf("%s: %.0f s, %.1f m3, bottom %.2f to %.2f m off, %d spots over, %.3f m of dirt near the edge, tracks over the hole %d. %s\n", what, t, g.moved, r.low, r.high, r.off, r.near_edge, p.over, Last(p).c_str());
    CHECK(g.done); CHECK(r.off == 0); CHECK(r.low > -.3); CHECK(p.over == 0); CHECK(r.near_edge < heap); CHECK(Has(Last(p), "the trench is dug"));
}
// One that is made from a file, as the game would have it: the arm as its hinges stand, its tracks, its bucket
static Rig Filed(const Made& m, Pit* p, double tooth, double width) {
    auto plant = std::make_shared<Plant>(); std::string why; CHECK(ReadPlant(m.Write(), plant.get(), &why) && plant->arm); Rig r = plant->AsRig("x"); r.plant = plant;
    std::map<std::string, double> a; for (const Hinge& h : m.hinges) a[h.name] = (h.start != 0 || h.lo > 0 || h.hi < 0 ? h.start : 0) * road::PI / 180;
    V3 wrist{}; for (const Hinge& h : m.hinges) if (h.name == plant->hinge[3]) wrist = h.at;
    ArmNow n; CHECK(Stance(*plant, Now(m, *plant, a, {}, { wrist[0], wrist[1] - .1, wrist[2] + tooth }, width), &n).empty() && n.Measure());
    p->arm = n.arm; p->at = n.at; p->tracks = plant->reach; p->beside = plant->half; p->holds = .5 * width * tooth * tooth; p->lift = m.hinges[0].at[1]; return r;
}
int main() {
    Kinematics(); Lines_();
    { Pit p; Digs("straight, 1.5 m deep", p, { { { 0, -1.5, 0 }, { 0, -1.5, 14 } }, 0, 0, 1 }, 1, 3600); }
    { Pit p; p.yaw = 2; p.x = -14; p.z = 9; Digs("2 m wide, 2 m below the marks, from the side", p, { { { 0, 0, 0 }, { 0, 0, 10 } }, 2, 2, -1 }, .64, 7200); }
    { Pit p; Digs("a bend", p, { { { 0, -1.2, 0 }, { 0, -1.2, 12 }, { 11, -1.2, 18 } }, 0, 0, 1 }, 1, 7200, .1); }
    { Pit p; Digs("a right angle, dirt inside", p, { { { 0, -1.2, 0 }, { 0, -1.2, 12 }, { 12, -1.2, 12 } }, 0, 0, 1 }, 1, 7200, .1); }
    { Pit p([](double, double z) { return z * .08; }); Digs("sloping ground, level bottom", p, { { { 0, -1, 0 }, { 0, -1, 14 } }, 0, 0, 1 }, 1, 7200); }
    { Pit p([](double x, double z) { return x * .06 + .1 * std::sin(x * 1.3) * std::cos(z * 1.1); }); Digs("leaning, bumpy ground", p, { { { 0, -1.4, 0 }, { 0, -1.4, 12 } }, 1.5, 0, -1 }, .8, 7200); }
    { Pit p; p.arm.boom = 3.6; p.arm.stick = 1.9; p.arm.tooth = .9; p.arm.width = .6; p.holds = .25; p.arm.high = .8; p.at = { 0, .6, 1.6, .4 }; Digs("a small one, 1 m wide", p, { { { 0, -.9, 0 }, { 0, -.9, 6 } }, 1, 0, 1 }, 1, 7200); }
    { Pit p; p.arm.boom = 6.6; p.arm.stick = 3.4; p.arm.tooth = 1.8; p.arm.width = 1.5; p.arm.bent = -.25; p.holds = 2; p.arm.high = 1.3; Digs("a big one, 3 m deep", p, { { { 0, -3, 0 }, { 0, -3, 9 } }, 0, 0, 1 }, 1, 7200); }
    { Pit p; const Rig r = Filed(Large(), &p, 1.4, 1.2); Digs("made from a file, 25 t", p, { { { 0, -2, 0 }, { 0, -2, 12 } }, 0, 0, 1 }, 1, 7200, .06, r); }
    { Pit p; const Rig r = Filed(Large(), &p, 1.4, 1.2); p.x = 12; p.z = 8; p.yaw = 2; Digs("made from a file, 25 t, a bend, 1.5 m wide", p, { { { 0, -1.5, 0 }, { 0, -1.5, 10 }, { -9, -1.5, 16 } }, 1.5, 0, 1 }, .7, 7200, .1, r); }
    { Pit p; const Rig r = Filed(Mini(), &p, .6, .5); Digs("made from a file, 3.5 t", p, { { { 0, -1, 0 }, { 0, -1, 10 } }, 0, 0, 1 }, 1, 7200, .06, r); }
    { Pit p; const Rig r = Filed(Mini(), &p, .6, .5); p.x = -9; p.z = 4; Digs("made from a file, 3.5 t, 1 m wide, a bend", p, { { { 0, -.8, 0 }, { 0, -.8, 6 }, { 5, -.8, 9 } }, 1, 0, -1 }, .7, 7200, .1, r); }
    { Made m = Mini(); for (Hinge& h : m.hinges) { for (double& v : h.at) v *= .55; } m.tracks = .44; m.wide = .2; m.length = 1.25; Pit p; const Rig r = Filed(m, &p, .35, .35); Digs("made from a file, 1 t", p, { { { 0, -.6, 0 }, { 0, -.6, 5 } }, 0, 0, 1 }, 1, 7200, .06, r); }
    { Pit p; const Rig r = Filed(Mini(), &p, .6, .5); Digger g(7, 1, 1, r, 1, { { { 0, -4, 0 }, { 0, -4, 9 } }, 0, 0, 1 }); Run(p, g, 60); printf("%s\n", Last(p).c_str()); CHECK(g.Over() && !g.done && p.y == p.was); CHECK(Has(Last(p), "only gets down to about")); }
    { Pit p; p.hand = -1; Digs("steers the other way", p, { { { 3, -1, 0 }, { 0, -1, 9 } }, 0, 0, 1 }, 1, 3600); }
    { Pit p; p.stands = 1.2; const Ditch d{ { { 0, -1, 0 }, { 0, -1, 9 } }, 0, 0, 1 }; Digger g(7, 1, 1, Excavator(), 1, d); const double t = Run(p, g, 7200); printf("sand: %.0f s. %s\n", t, Last(p).c_str()); CHECK(g.Over()); CHECK(p.over == 0); }
    { Pit p; Digger g(7, 1, 1, Excavator(), 1, { { { 0, -9, 0 }, { 0, -9, 14 } }, 0, 0, 1 }); Run(p, g, 60); printf("%s\n", Last(p).c_str()); CHECK(g.Over() && !g.done); CHECK(Has(Last(p), "only gets down to about")); CHECK(p.y == p.was); }
    { Pit p; for (int i = 0; i < Pit::N * Pit::N; i++) if (std::fabs(Pit::X(i / Pit::N) - 8) < 2) p.rock[(size_t)i] = 1; Digger g(7, 1, 1, Excavator(), 1, { { { 0, -1.2, 0 }, { 0, -1.2, 16 } }, 0, 0, 1 }); const double t = Run(p, g, 3600); printf("rock: %.0f s. %s\n", t, Last(p).c_str()); CHECK(g.Over() && !g.done); CHECK(Has(Last(p), "granite")); }
    { Pit p; p.things.push_back({ 0, 7, 1.57, { -.2f, .2f, -3, 3 } }); Digger g(7, 1, 1, Excavator(), 1, { { { 0, -1.2, 0 }, { 0, -1.2, 14 } }, 0, 0, 1 }); Run(p, g, 60); printf("%s\n", Last(p).c_str()); CHECK(g.Over() && !g.done); CHECK(Has(Last(p), "something lies in the line")); CHECK(p.y == p.was); }
    { Pit p; Digger g(7, 1, 1, Excavator(), 1, { { { 0, -1.2, 0 }, { 0, -1.2, 14 } }, 0, 0, 1 });      // one is laid there while it digs
      Run(p, g, 7200, [&](double t) { if (t > 100 && p.things.empty()) p.things.push_back({ 0, 11, 1.57, { -.2f, .2f, -3, 3 } }); }); printf("%s\n", Last(p).c_str()); CHECK(g.Over() && !g.done); CHECK(Has(Last(p), "something lies in the line")); }
    { Pit p; const Ditch d{ { { 0, -1, 0 }, { 0, -1, 8 } }, 0, 0, 1 }; Digger g(7, 1, 1, Excavator(), 1, d); int stood = 0, waits = 0;      // someone walks up to the heap, again and again
      Run(p, g, 7200, [&](double t) { p.person = std::fmod(t, 60) > 30 && std::fmod(t, 60) < 45; p.px = 4; p.pz = 4; if (p.person && g.phase == Digger::DIG) { stood++; if (Has(g.Doing(), "step back")) { waits++; CHECK(p.lev.turn == 0 && p.lev.boom == 0 && p.drive.brake == 1); } } });
      printf("a person in the swing: waits %d of %d ticks. %s\n", waits, stood, Last(p).c_str()); CHECK(waits > 500 && waits <= stood); CHECK(!p.near_person); CHECK(g.done); CHECK(Look(p, d).off == 0); }
    { Pit p; const Ditch d{ { { 0, -1.2, 0 }, { 0, -1.2, 12 } }, 0, 0, 1 }; Digger g(7, 1, 1, Excavator(), 1, d); bool held = false;      // the player takes it in the middle, drives it off to the side, and gets out
      Run(p, g, 7200, [&](double t) { p.sits = t > 120 && t < 130; if (p.sits) { held |= g.phase == Digger::HELD && !g.Busy(); p.x = -9; p.z = 5; p.yaw = 1; p.at.turn = 1; } });
      const Result r = Look(p, d); printf("taken over: %s, tracks over the hole %d\n", Last(p).c_str(), p.over); CHECK(held); CHECK(g.done); CHECK(r.off == 0); CHECK(p.over == 0); }
    { Pit p; const Ditch d{ { { 0, -1.2, 0 }, { 0, -1.2, 12 } }, 0, 0, 1 }; base::Table kept;                 // saved half way, and loaded
      { Digger g(7, 1, 1, Excavator(), 1, d); Run(p, g, 200); CHECK(!g.Over()); g.Keep(kept); }
      base::Data f; f.Add("job") = kept; base::Data b; std::string w; CHECK(base::Parse(base::Write(f), &b, &w)); p.lev = {}; p.in = 0;
      auto j = Digger::Load(*b.All("job")[0], 9, 1, 1, Excavator(), 1); CHECK(j != nullptr); if (j) { Digger& g = static_cast<Digger&>(*j); CHECK(g.What().line.size() == 2 && g.What().side == 1); Run(p, g, 7200); CHECK(g.done); CHECK(Look(p, d).off == 0); CHECK(p.over == 0); } CHECK(!Digger::Load({}, 1, 1, 1, Excavator(), 1)); }
    { Pit p; Digger g(7, 1, 1, Excavator(), 1, { { { 0, -1.2, 0 }, { 0, -1.2, 14 } }, 0, 0, 1 }); const double t = Run(p, g, 600, [&](double s) { p.gone_sticks = s > 90; }); CHECK(g.Over() && !g.done && t < 93); CHECK(Has(Last(p), "grade sticks")); CHECK(p.lev.turn == 0 && p.lev.boom == 0 && p.drive.brake == 1); }
    { Pit p; Digger g(7, 1, 1, Excavator(), 1, { { { 0, -1.2, 0 }, { 0, -1.2, 14 } }, 0, 0, 1 }); Run(p, g, 60); g.Stop(p); CHECK(g.Over() && p.lev.boom == 0); }
    { Pit p; p.slew_sign = -1; Digger g(7, 1, 1, Excavator(), 1, { { { 0, -1.2, 0 }, { 0, -1.2, 14 } }, 0, 0, 1 }); Run(p, g, 600); printf("%s\n", Last(p).c_str()); CHECK(g.Over() && !g.done); }
    { Pit p; p.arm_bad = true; Digger g(7, 1, 1, Excavator(), 1, { { { 0, -1.2, 0 }, { 0, -1.2, 14 } }, 0, 0, 1 }); Run(p, g, 5); CHECK(g.Over()); CHECK(Has(Last(p), "no bucket")); }
    return Done();
}
