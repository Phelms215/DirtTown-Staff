#include "../src/work/crew.h"
#include "check.h"
#include "made.h"
#include "site.h"
using namespace grade;

static Rig Dozer() { Rig r; r.item = "dozer"; r.title = "Dozer"; r.tracks = true; r.truck = { 2.1, 4.4, 4.2, 6, 2.2, .35, .2 }; return r; }
static Marks Road(std::vector<Stick> s) { Marks m; m.road = true; m.sticks = std::move(s); for (size_t i = 0; i < m.sticks.size(); i++) m.course.push_back((int)i); return m; }
static Marks Pad(double a, double b, double y0, double slope) { Marks m; m.sticks = { { -a, -b, y0 - slope * a }, { a, -b, y0 + slope * a }, { a, b, y0 + slope * a }, { -a, b, y0 - slope * a } }; m.faces = { { 0, 1, 2 }, { 0, 2, 3 } }; return m; }
static void Talk(const Site& w, const Leveler& l) {             // what each pass was to do, and what it did
    static int was = -1; static double off = 0, t = 0, peak = 0; if (l.phase == Leveler::PUSH) peak = std::max(peak, w.load); if (l.phase == Leveler::PUSH && atoi(getenv("TALK")) > 1 && std::fmod(w.clock, .5) < 1 / 60.) { Edge e; const_cast<Site&>(w).Blade(1, &e); double m = 0; const_cast<Site&>(w).Mark(e.x, e.z, &m); printf("       %.1f %.1f v %.2f edge %+.2f asked %+.2f ground there %+.2f ahead %+.2f rise %.2f pitch %.2f load %.1f\n", e.x, e.z, w.s.speed, e.y - m, w.over, w.H(e.x, e.z) - m, w.H(e.x + std::sin(w.s.yaw), e.z + std::cos(w.s.yaw)) - m, w.rise, w.pitch, w.load); }
    if ((int)l.phase == was) return;
    if (l.phase == Leveler::DRIVE) { const auto& p = l.At(); printf(" %5.0f off %.1f (%+.2f) | next: gain %.2f, %.0f m from %.1f %.1f yaw %.2f, over %.2f..%.2f%s\n", w.clock, l.now.off, l.now.off - off, p.gain, (double)p.way.size() * STEP, p.way[0].x, p.way[0].z, p.Yaw(), p.over[0], p.over.back(), p.out ? ", out" : ""); off = l.now.off; }
    if (l.phase == Leveler::BACK) { printf("       pushed for %.0f s, at most %.1f m3, now at %.1f %.1f\n", w.clock - t, peak, w.s.x, w.s.z); peak = 0; }
    t = w.clock; was = l.phase;
}
struct Ran { double secs; bool moved_dirt; };
static Ran Run(Site& w, Leveler& l, double most, const std::function<void(double)>& each = [](double) {}) {
    const double had = w.Sum(), t0 = w.clock;
    while (w.clock - t0 < most && !l.Over()) { each(w.clock - t0); l.Step(1 / 60., w); w.Go(1 / 60.); if (getenv("TALK")) Talk(w, l); }
    NEAR(w.Sum(), had, .5);
    return { w.clock - t0, std::fabs(had) > 0 };
}
static double Bump(double x, double z, double at_x, double at_z, double r, double h) { const double d = std::hypot(x - at_x, z - at_z); return d < r ? h * (1 + std::cos(road::PI * d / r)) / 2 : 0; }
static void Tell(const char* what, const Site& w, const Leveler& l, double secs) { const auto s = l.now; printf("%s: %.0f s, %d passes, %.0f%% good, over %.1f under %.1f of %.0f m2: %s\n", what, secs, l.passes, s.good * 100, s.over, s.under, s.area, l.why.c_str()); if (getenv("MAP")) for (double z = 12; z >= -12; z -= 1) { for (double x = -14; x <= 14; x += 1) { double m = 0; const_cast<Site&>(w).Mark(x, z, &m); printf("%4.0f", (w.H(x, z) - m) * 100); } printf("\n"); } }
static void At(Site& w, double x, double z, double yaw) { w.s.x = x; w.s.z = z; w.s.yaw = yaw; w.tall = w.H(x, z); }

int main(int argc, char** argv) {
    const std::string only = argc > 1 ? argv[1] : "";
    const auto want = [&](const char* s) { return only.empty() || only == s; };
    if (want("marks")) { // what belongs to it
        const Marks r = Road({ { 0, 0, 0 }, { 0, 20, 1 }, { 20, 20, 1 } }); NEAR(Inside(r, 0, 10), 3, .01); NEAR(Inside(r, 2, 10), 1, .01); CHECK(Inside(r, 0, -1) < 0 && Inside(r, 21, 20) < 0 && Inside(r, 10, 24) < 0); CHECK(Inside(r, -1, 21) > 0);
        Marks one; one.sticks = { { 5, 5, 0 } }; one.course = { 0 }; NEAR(Inside(one, 5, 5), 3, .01); CHECK(Inside(one, 7.9, 7.9) > 0 && Inside(one, 8.2, 5) < 0);
        const Marks p = Pad(10, 8, 0, 0); NEAR(Inside(p, 0, 0), 8, .01); CHECK(Inside(p, 11, 0) < 0 && Inside(p, 9.5, 7.5) > 0); CHECK(p.Same(p) && !p.Same(r));
        Plot big; Marks far_ = Road({ { 0, 0, 0 }, { 5000, 0, 0 } }); CHECK(!big.Lay(far_)); CHECK(!big.Lay({})); far_ = Road({ { 0, 0, 0 }, { 300, 200, 0 } }); CHECK(big.Lay(far_));
    }
    if (want("pad")) { // a pad on rough ground, about as much over as under
        Site w(70, [](double x, double z) { return Bump(x, z, -4, 2, 6, .5) - Bump(x, z, 5, -3, 6, .5); }); w.marks = Pad(10, 8, 0, 0); At(w, -22, -20, 2); Leveler l(1, 7, 1, Dozer(), 1, 2, w); CHECK(l.Busy());
        const Ran r = Run(w, l, 3600); Tell("pad", w, l, r.secs); CHECK(l.phase == Leveler::DONE && l.why.rfind("The pad is on grade", 0) == 0); CHECK(!w.held && w.said.size() == 1 && !l.Busy());
    }
    if (want("slope")) { // a pad that is to slope by 5 %, on level ground
        Site w(70, [](double, double) { return 0; }); w.marks = Pad(9, 7, 0, .05); At(w, 20, 0, 0); Leveler l(1, 7, 1, Dozer(), 1, 2, w); const Ran r = Run(w, l, 3600); Tell("slope", w, l, r.secs); CHECK(l.phase == Leveler::DONE);
    }
    if (want("road")) { // a road uphill with a bend, across a hump and a dip
        Site w(110, [](double x, double z) { return z * .04 + Bump(x, z, 0, -12, 7, .6) - Bump(x, z, 2, 6, 7, .6) + .05 * std::sin(x) * std::sin(z); }); w.marks = Road({ { 0, -30, -1.2 }, { 0, 0, 0 }, { 12, 24, .96 } }); At(w, -20, -30, 1); Leveler l(1, 7, 1, Dozer(), 1, 2, w);
        const Ran r = Run(w, l, 5400); Tell("road", w, l, r.secs); CHECK(l.phase == Leveler::DONE && l.why.rfind("The road is on grade", 0) == 0);
    }
    if (want("servo")) for (const double quick : { .25, .9 }) { // how fast the game moves the blade is not known: a slow and a quick one
        Site w(70, [](double x, double z) { return z * .03 + Bump(x, z, -4, 2, 6, .5) - Bump(x, z, 5, -3, 6, .5); }); w.quick = quick; w.marks = Pad(10, 8, 0, 0); At(w, -20, -20, 2); Leveler l(1, 7, 1, Dozer(), 1, 2, w);
        const Ran r = Run(w, l, 5400); Tell(quick < .5 ? "slow blade" : "quick blade", w, l, r.secs); CHECK(l.phase == Leveler::DONE && l.now.good > .8);
    }
    if (want("short")) { // not enough dirt: it uses what there is, and says how much is missing
        Site w(70, [](double x, double z) { return -.25 + Bump(x, z, 0, 0, 5, .5); }); w.marks = Pad(9, 8, 0, 0); At(w, -20, 0, 1.5); Leveler l(1, 7, 1, Dozer(), 1, 2, w);
        const Ran r = Run(w, l, 5400); Tell("not enough", w, l, r.secs); CHECK(l.phase == Leveler::STOPPED && l.why.rfind("There is not enough dirt here: ", 0) == 0);
    }
    if (want("much")) { // too much: it goes over the edge
        Site w(70, [](double x, double z) { return .25 + Bump(x, z, 2, 0, 5, .3); }); w.marks = Pad(7, 6, 0, 0); for (auto& h : w.y) h = h; At(w, -20, 0, 1.5); Leveler l(1, 7, 1, Dozer(), 1, 2, w);
        const Ran r = Run(w, l, 7200); Tell("too much", w, l, r.secs); CHECK(l.phase == Leveler::DONE);
    }
    if (want("one")) { // one stick: three meters to each side
        Site w(60, [](double x, double z) { return .1 + Bump(x, z, 1, 1, 3, .3); }); w.marks.sticks = { { 0, 0, .1 } }; w.marks.course = { 0 }; At(w, 15, 10, 3); Leveler l(1, 7, 1, Dozer(), 1, 2, w);
        const Ran r = Run(w, l, 2400); Tell("one stick", w, l, r.secs); CHECK(l.phase == Leveler::DONE);
    }
    if (want("gone")) { // the sticks are moved, then pulled, in the middle of it
        Site w(70, [](double x, double z) { return Bump(x, z, -4, 2, 6, .5) - Bump(x, z, 5, -3, 6, .5); }); w.marks = Pad(10, 8, 0, 0); At(w, -20, 0, 1.5); Leveler l(1, 7, 1, Dozer(), 1, 2, w);
        Run(w, l, 200, [&](double t) { if (t > 40) for (auto& s : w.marks.sticks) s.y = .05; if (t > 75) w.gone = true; }); CHECK(l.phase == Leveler::STOPPED && l.why == "The sticks are gone" && !w.held && w.left == 0);
    }
    if (want("tree")) { // a tree and a rock stand on it, and another machine beside it
        Site w(70, [](double x, double z) { return Bump(x, z, -5, 3, 5, .5) - Bump(x, z, 5, -3, 5, .5); }); w.marks = Pad(11, 10, 0, 0); w.trees = { { 2, 6, .35 }, { -6, -7, .8 } }; w.machines = { { 15, -3, 0, { -1.5, 1.5, -3, 3 } } }; At(w, -22, 0, 1.5); Leveler l(1, 7, 1, Dozer(), 1, 2, w);
        const Ran r = Run(w, l, 5400); Tell("tree", w, l, r.secs); CHECK(l.Over() && !w.hit); CHECK(l.now.good > .8);
    }
    if (want("taken")) { // the player gets in and drives off with it, and leaves it elsewhere. Someone stands before it. Stop
        Site w(70, [](double x, double z) { return Bump(x, z, -4, 2, 6, .5) - Bump(x, z, 5, -3, 6, .5); }); w.marks = Pad(10, 8, 0, 0); At(w, -20, 0, 1.5); Leveler l(1, 7, 1, Dozer(), .8, 2, w); bool let = false;
        Run(w, l, 80, [&](double t) { w.driven = t > 40; if (t > 41) { let = !w.held; CHECK(l.phase == Leveler::HELD && !l.Busy()); } }); CHECK(let); At(w, 20, 15, 0); w.driven = false; Run(w, l, 5); CHECK(l.Busy() && w.held);
        Run(w, l, 400, [&](double) { if (!w.person && l.phase == Leveler::PUSH && w.s.speed > .8) { w.person = true; w.px = w.s.x + std::sin(w.s.yaw) * 7; w.pz = w.s.z + std::cos(w.s.yaw) * 7; } });
        CHECK(w.person && std::fabs(w.s.speed) < .05 && l.Doing().find("waits for you to step aside") != std::string::npos); CHECK(std::hypot(w.px - w.s.x - std::sin(w.s.yaw) * w.lead, w.pz - w.s.z - std::cos(w.s.yaw) * w.lead) > 1);
        w.person = false; Run(w, l, 60); CHECK(l.Busy()); l.Stop(w); CHECK(l.Over() && !w.held && w.left == 0 && w.right == 0);
    }
    if (want("levers")) { // the levers are the other way round, and the blade was left at an angle
        Site w(60, [](double x, double z) { return Bump(x, z, -3, 0, 4, .4) - Bump(x, z, 3, 0, 4, .4); }); w.flips = -1; w.skew = .4; w.marks = Pad(7, 6, 0, 0); At(w, -20, 0, 1.5); Leveler l(1, 7, 1, Dozer(), 1, 2, w);
        const Ran r = Run(w, l, 3600); Tell("levers", w, l, r.secs); CHECK(l.phase == Leveler::DONE && std::fabs(w.skew) < .08);
    }
    if (want("weak")) { // ground the blade cannot get through, a blade that is not held, a dozer that is gone
        Site w(60, [](double x, double z) { return Bump(x, z, -3, 0, 4, .6); }); w.strong = 2.05; w.marks = Pad(7, 6, 0, 0); At(w, -20, 0, 1.5); Leveler l(1, 7, 1, Dozer(), 1, 2, w); const Ran r = Run(w, l, 5400); Tell("weak", w, l, r.secs); CHECK(l.Over());
        Site a(60, [](double, double) { return .3; }); a.no_hold = true; a.marks = Pad(7, 6, 0, 0); Leveler b(1, 7, 1, Dozer(), 1, 2, a); Run(a, b, 60); CHECK(b.why == "The blade does not hold to the sticks");
        Site g(60, [](double, double) { return .3; }); g.marks = Pad(7, 6, 0, 0); Leveler c(1, 7, 1, Dozer(), 1, 2, g); Run(g, c, 5); g.full = true; c.Step(1 / 60., g); CHECK(c.why == "The dozer is gone");
    }
    if (want("widths")) for (const double wide : { 4., 8., 12. }) { // a road as wide as the player wants it: that much is flat across, and what lies beside it stays
        const auto ground = [](double x, double z) { return .25 + z / 90 + Bump(x, z, 3, -8, 5, .4) - Bump(x, z, -3, 4, 5, .4) + .04 * std::sin(x) * std::sin(z); };
        Site w(90, ground); w.marks = Road({ { 0, -18, 0 }, { 0, 18, .4 } }); At(w, -20, -24, 1); Leveler l(1, 7, 1, Dozer(), 1, 2, w, wide); const Ran r = Run(w, l, 9000); char what[32]; snprintf(what, sizeof what, "%g m wide", wide); Tell(what, w, l, r.secs);
        CHECK(l.phase == Leveler::DONE); NEAR(l.On().half, wide / 2, 1e-9); NEAR(l.now.area, (wide - 1) * 36, 20); int off = 0, all = 0; for (double z = -17; z <= 17; z += .5) for (double x = -wide / 2 + .4; x <= wide / 2 - .39; x += .4) { double m = 0; w.Mark(x, z, &m); all++; off += std::fabs(w.H(x, z) - m) > .12; } CHECK(off < all / 12);
        if (wide < 5) { double most = 0; for (double z = -17; z <= 17; z += .5) most = std::max(most, std::fabs(w.H(9, z) - ground(9, z))); CHECK(most < .05); }
        base::Table t; l.Keep(t); CHECK(Leveler::Wide(t) == wide); }
    if (want("made")) { // dozers that are made from a file: one of about 24 t, and a giant. Both ways round of steering
        Plant p; std::string why; CHECK(ReadPlant(Pusher().Write(), &p, &why) && p.blade); Made g = Pusher(); g.tracks = 1.86; g.wide = 2; g.length = 6.1; Plant giant; CHECK(ReadPlant(g.Write(), &giant, &why) && giant.blade);
        for (const int flips : { 1, -1 }) { Site w(70, [](double x, double z) { return Bump(x, z, -4, 2, 6, .5) - Bump(x, z, 5, -3, 6, .5); }); w.flips = flips; w.width = 4.18; w.lead = 3.43; w.gauge = 2.2; w.marks = Pad(10, 8, 0, 0); At(w, -22, -20, 2); Leveler l(1, 7, 1, p.AsRig("x"), 1, 2, w); const Ran r = Run(w, l, 5400); Tell("from a file", w, l, r.secs); CHECK(l.phase == Leveler::DONE); }
        for (const int flips : { 1, -1 }) { Site w(120, [](double x, double z) { return Bump(x, z, -7, 2, 9, .7) - Bump(x, z, 8, -3, 9, .7); }); w.flips = flips; w.width = 7.4; w.lead = 6.02; w.holds = 14; w.strong = 22; w.gauge = 3.7; Rig r_ = giant.AsRig("x"); r_.truck.nose = 6.6; w.marks = Road({ { -25, 0, 0 }, { 25, 0, 0 } }); At(w, -40, -20, 2); Leveler l(1, 7, 1, r_, 1, 2, w, 12); const Ran r = Run(w, l, 5400); Tell("a giant", w, l, r.secs); CHECK(l.phase == Leveler::DONE); }
    }
    if (want("save")) { // over a save
        Site w(60, [](double, double) { return .3; }); w.marks = Pad(7, 6, 0, 0); Leveler l(1, 7, 1, Dozer(), 1, 2, w); Run(w, l, 2); base::Table t; l.Keep(t); CHECK(t.Number("width", -1) == -1 && Leveler::Wide(t) == 0); CHECK(Leveler::Kept(t, w) == 2); w.marks.sticks[0].x += 3; CHECK(Leveler::Kept(t, w) == -1); w.gone = true; CHECK(Leveler::Kept(t, w) == -1);
        base::Data d, back; d.Add("job") = t; std::string why; CHECK(base::Parse(base::Write(d), &back, &why) && back.All("job").size() == 1); w.gone = false; w.marks.sticks[0].x -= 3; CHECK(Leveler::Kept(*back.All("job")[0], w) == 2);
    }
    return Done();
}
