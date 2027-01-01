// Semi trucks and lowboys: what their files say, which go together and what fits on them, and a machine brought by one. All the files here are made up
#include "../src/road/trail.h"
#include "../src/work/errand.h"
#include "../src/work/semi.h"
#include "check.h"
#include "world.h"
#include <chrono>
#include <random>

static const char* const TRACTOR = R"([scripts]
step = "x.luau"
[[axle]]
z = 3.0
y = 0.5
[[axle]]   # the two behind
z = -2.0
y = 0.5
[[axle]]
z = -3.0
y = 0.5
[wheels]
radius = 0.5
[[control]]
name = "pedal"
kind = "axis"
key = "W / S"
[[control]]
name = "wheel"
kind = "axis"
key = "A / D"
[[control]]
name = "stop"
kind = "hold"
key = "Space"
[[control]]
name = "hook"   # "takes" it
kind = "press"
key = "T"
[[road_drive]]
throttle = "asked.value"
steer = "turned.value"
steer_max_deg = 40
[[hitch]]
at = [0.0, 1.2, -2.2]
couple = "hook.value"
takes = ["low", "trailer"]
)";
static const char* const TRAILER = R"([[body]]
name = "frame"
inertia_box = [{ box = [9, 9, 9], at = [0, 0, 0] }]
shape = [
  { box = [1.5, 0.1, 4.0], at = [0, 0.9, 1.0] },   # the deck, { and ] in a comment
  { box = [1.5, 0.1, 6.0], at = [0, 1.9, 1.0], rot_deg = [20, 0, 0] },
  { box = [0.5, 0.2, 1.5], at = [0, 1.5, 7.5] },
]
[[body]]
name = "ramps"
shape = [{ box = [1.4, 0.05, 1.0], at = [0, 1.0, -4.0] }]
[deck]
body = "frame"
[tow_eye]
like = "trailer"
eye = [0, 1.3, 8.5]
reach_y = 0.5
[wheels]
radius = 0.4
[[axle]]
z = 0.7
y = 0.4
[[axle]]
z = -0.7
y = 0.4
)";
static std::string With(std::string s, const std::string& a, const std::string& b) { const size_t i = s.find(a); CHECK(i != std::string::npos); if (i != std::string::npos) s.replace(i, a.size(), b); return s; }
static Body Sized(double wide, double back, double ahead) { Body b; b.lo[0] = -wide / 2; b.hi[0] = wide / 2; b.lo[1] = 0; b.hi[1] = 3; b.lo[2] = -back; b.hi[2] = ahead; return b; }
static Semis Large() { Semis s; std::string said; s.Add(TRACTOR, "pull", Sized(2.7, 4, 4.5), &said); s.Add(With(TRAILER, "eye = [0, 1.3, 8.5]", "eye = [0, 1.3, 15]"), "low", Sized(4.1, 3.2, 16), &said); s.Pair(); return s; }      // 15 m from the pin to its wheels
static Semis Known() { Semis s; std::string said; s.Add(TRACTOR, "pull", Sized(2.7, 4, 4.5), &said); CHECK(said.find("pulls trailers") != std::string::npos); s.Add(TRAILER, "low", Sized(3, 5, 9), &said); CHECK(said.find("3.0 x 8.0") != std::string::npos); s.Pair(); return s; }
static Rig Brought(double wide = 3.2, double length = 7, bool large = false) { const Semis s = large ? Large() : Known(); const auto p = s.For(wide, length, 20, { "pull", "low" }); CHECK(p != nullptr); Rig r = p->rig; r.semi = p; r.size = std::hypot(wide, length) / 2; return r; }
static Order Dozer(double x, double z) { return { 1, "dozer", "Dozer", GOODS, 1, { x, z } }; }
static road::Land Plain(int n = 170) { return Flat(n, n, [](double x, double z) { return (float)(.7 * std::sin(x / 24) + .7 * std::cos(z / 29)); }); }
static double Run(World& w, Trip& t, double most, const std::function<void(double)>& each = [](double) {}) { double s = 0; for (; s < most && t.phase != Trip::OVER; s += 1 / 60.) { each(s); t.Step(1 / 60., w); w.Step(1 / 60.); for (const auto& [i, c] : w.cars) { if (c.toy.hit || c.toy.folded || c.toy.most_back < -.15) { printf("after %.1f s in phase %d: hit %d, folded %d, backed up %.2f m, at %.1f %.1f, yaw %.2f, trailer %.2f\n", s, (int)t.phase, (int)c.toy.hit, (int)c.toy.folded, c.toy.most_back, c.toy.s.x, c.toy.s.z, c.toy.s.yaw, c.toy.s.tow); CHECK(!"hit something, folded or backed up"); return s; } } } return s; }

int main() {
    { // the files
        Puller p; Lowboy l; std::string why; const Body big = Sized(2.7, 4, 4.5), low = Sized(3, 5, 9);
        CHECK(ReadPuller(TRACTOR, "pull", big, nullptr, &p, &why)); CHECK(p.rig.gas == "pedal" && p.rig.steer == "wheel" && p.rig.brake == "stop" && p.couple == "hook"); NEAR(p.rear, -2.5, 1e-9); NEAR(p.low, 0, 1e-9); NEAR(p.rig.truck.nose, 7, 1e-9); NEAR(p.rig.truck.tail, 1.5, 1e-9); CHECK(p.takes.size() == 2);
        CHECK(ReadLowboy(TRAILER, "low", low, nullptr, &l, &why)); NEAR(l.wide, 3, 1e-9); NEAR(l.length, 8, 1e-9); NEAR(l.top, 1, 1e-9); NEAR(l.middle, 1, 1e-9); NEAR(l.rear, 0, 1e-9); NEAR(l.from, -5, 1e-9); NEAR(l.to, 9, 1e-9); CHECK(l.like == "trailer" && Goes(p, l));
        { Lowboy m; CHECK(ReadLowboy(With(With(TRAILER, "z = 0.7", "z = -0.3"), "z = -0.7", "z = -1.7"), "x", low, nullptr, &m, &why)); NEAR(m.rear, -1, 1e-9); NEAR(m.nose, 10, 1e-9); NEAR(m.tail, 4, 1e-9); Semis s; std::string said; s.Add(TRACTOR, "pull", big, &said); s.Add(With(With(TRAILER, "z = 0.7", "z = -0.3"), "z = -0.7", "z = -1.7"), "x", low, &said); s.Pair(); CHECK(s.All().size() == 1); if (!s.All().empty()) { NEAR(s.All()[0].rig.truck.trail.arm, 9.5, 1e-9); NEAR(s.All()[0].rig.truck.trail.pin, .3, 1e-9); } }      // its wheels are not where its file counts from
        CHECK(!ReadPuller(TRAILER, "low", low, nullptr, &p, &why) && why.empty()); CHECK(!ReadLowboy(TRACTOR, "pull", big, nullptr, &l, &why) && why.empty()); CHECK(MayBe(TRACTOR) && MayBe(TRAILER) && !MayBe("[[body]]\nname = \"a\"\n"));
        CHECK(!ReadPuller(With(TRACTOR, "\"A / D\"", "\"Q / E\""), "x", big, nullptr, &p, &why) && !why.empty()); CHECK(!ReadPuller(With(TRACTOR, "takes = ", "# takes = "), "x", big, nullptr, &p, &why)); CHECK(!ReadPuller(With(TRACTOR, "hook.value", "script.value"), "x", big, nullptr, &p, &why) && !why.empty());
        CHECK(!ReadLowboy(std::string(TRAILER) + "[[container]]\nname = \"bed\"\n", "x", low, nullptr, &l, &why)); CHECK(!ReadLowboy(With(TRAILER, "[deck]\nbody = \"frame\"\n", ""), "x", low, nullptr, &l, &why)); CHECK(!ReadLowboy(With(TRAILER, "[0, 0.9, 1.0]", "[0, 2.6, 1.0]"), "x", low, nullptr, &l, &why));
        std::string rings = With(TRAILER, "[deck]\nbody = \"frame\"\n", ""); for (int i = 0; i < 6; i++) rings += "[[recovery]]\nbody = \"frame\"\n"; CHECK(ReadLowboy(rings, "x", low, nullptr, &l, &why)); NEAR(l.length, 8, 1e-9);
        for (const std::string& junk : { std::string("[[hitch]]\nat = [\n[[road_drive]]\n"), std::string("[tow_eye]\nlike = \"a\neye = [1,2\n[[body]]\nshape = [{ box = [1,"), std::string("[[axle]\nz = nan\n") }) { CHECK(!ReadPuller(junk, "x", big, nullptr, &p, &why)); CHECK(!ReadLowboy(junk, "x", low, nullptr, &l, &why)); }
        CHECK(Items("id = \"m\"\n[[item]]\nid = \"a_b\"\nfile = \"b.toml\"\n[[item]]\nid = \"c\"\n") == (std::vector<std::pair<std::string, std::string>>{ { "a_b", "b.toml" } }));
    }
    { // pairs: by what they take, not by their names. What does not fit comes as before
        Semis s = Known(); Rig own; CHECK(s.Driven("pull", &own) && !s.Driven("low", &own)); NEAR(own.truck.nose, 4.5, 1e-9); NEAR(own.truck.tail, 4, 1e-9); CHECK(s.All().size() == 1 && s.Has("pull") && s.Has("low") && !s.Has("dozer")); const std::vector<std::string> here{ "pull", "low", "other", "wide" };
        CHECK(s.For(3.2, 7, 20, here)); CHECK(!s.For(4.3, 7, 20, here)); CHECK(!s.For(3, 11, 20, here)); CHECK(!s.For(3, 7, 90, here)); CHECK(!s.For(3, 7, 20, { "pull" })); NEAR(s.For(3.8, 7, 20, here)->rig.truck.trail.half, 1.9, 1e-9);
        std::string said; s.Add(With(TRAILER, "like = \"trailer\"", "like = \"caravan\""), "other", Sized(3, 5, 9), &said); s.Pair(); CHECK(s.All().size() == 1); s.Add(With(TRAILER, "eye = [0, 1.3", "eye = [0, 2.4"), "other", Sized(3, 5, 9), &said); s.Pair(); CHECK(s.All().size() == 1);      // another hook; too high
        base::Data d; std::string why; std::vector<std::string> wrong; CHECK(base::Parse("[[trailer]]\nitem = \"wide\"\nrank = 3\ntons = 60\ndeck = [4, 9, 0.9]\ndeck_at = 1\n[[trailer]]\nitem = \"bad\"\ndeck = [1]\n[[tractor]]\nitem = \"pull\"\nrank = 1\n[[tractor]]\nrank = 1\n[[trailer]]\nitem = \"low\"\nrank = 1\n", &d, &why)); s = {}; s.Read(d, "x", &wrong); CHECK(wrong.size() == 2);
        for (const char* i : { "low", "wide" }) s.Add(TRAILER, i, Sized(3, 5, 9), &said); s.Add(TRACTOR, "pull", Sized(2.7, 4, 4.5), &said); s.Pair(); CHECK(s.All().size() == 2 && s.For(3, 7, 20, here)->trailer.item == "wide" && s.For(4.8, 10, 55, here) && s.For(3, 7, 20, { "pull", "low" })->trailer.item == "low");
        CHECK(Heavy(Sized(3, 3, 4), 1) && Heavy(Sized(2, 1, 2), 9) && !Heavy(Sized(2, 1.5, 1.5), 3));
    }
    { // there, set down beside the flag, and away. It never stands on the flag
        World w; w.land = Plain(); Trip t(1, Dozer(12, 8), Brought(), 2); w.hitch_at = 6; double close = 1e9; const double s = Run(w, t, 600, [&](double) { if (t.phase == Trip::TIP && !w.cars.empty()) { const auto& c = w.cars.begin()->second.toy; road::Goal g{ 12, 8, 0, 1e9, false }; g.beside = true; for (double d = 0; d < 20; d += .1) { g.to = d; if (road::Alongside(g, c.truck, c.s.x, c.s.z, c.s.yaw, c.s.tow)) { close = std::min(close, d); break; } } } });
        printf("a dozer on a lowboy: %.0f s, %.1f m beside the flag\n", s, close); CHECK(t.phase == Trip::OVER && w.dropped == 1 && w.gives == 0 && t.settled && !t.again && w.cars.empty()); CHECK(close > 3 && close < 14); CHECK(w.said.size() == 1);
    }
    { // no way for it, and nothing lost: the order is as it was, and comes in another way. One sentence each
        const auto none = [&](World& w, const char* what, double most = 300) { Trip t(1, Dozer(0, 0), Brought(), 0); Run(w, t, most); const bool ok = t.phase == Trip::OVER && t.again && !t.settled && w.dropped == 0 && w.gives == 0 && w.cars.empty() && w.said.size() == 1; CHECK(ok); printf("%s: %s\n", what, w.said.empty() ? "-" : w.said[0].c_str()); };
        World full; full.land = Plain(); full.full = true; none(full, "no room on the map");
        World island; island.land = Flat(150, 150, [](double, double) { return 0.f; }, [](double x, double z) { const double r = std::hypot(x, z); return r > 25 && r < 35 ? (int)road::WATER : (int)road::GROUND; }); none(island, "an island");
        World lane; lane.land = Flat(150, 150, [](double, double) { return 0.f; }, [](double x, double z) { const bool on = (std::fabs(x - 20) < 2.6 && z < 2.6) || (std::fabs(z) < 2.6 && x < 22.6 && x > -12); return on ? (int)road::ROAD : (int)road::WATER; }); none(lane, "a narrow road with a right angle");
        World hitch; hitch.land = Plain(); hitch.hitch = -1; none(hitch, "it does not take its trailer");
        World shut; shut.land = Plain(); shut.shut = 1e9; none(shut, "something stands at the gate");
    }
    { // called off: on its way in, hitching, driving, setting down. Each time it is given back once, and both go
        for (const double at : { .5, 3., 14., 40. }) { World w; w.land = Plain(); w.hitch_at = 5; Trip t(1, Dozer(10, 5), Brought(), 1); bool off = false; Run(w, t, 700, [&](double s) { if (s > at && !off) { off = true; t.Cancel(w); } }); CHECK(t.phase == Trip::OVER && w.dropped + w.gives == 1 && !t.again && w.cars.empty()); }
    }
    { // it loses the trailer on the way; the truck is sold; the player takes it for a while; there is no room to set the machine down; it gets stuck
        World w; w.land = Plain(); Trip t(1, Dozer(10, 5), Brought(), 0); Run(w, t, 300, [&](double s) { if (s > 15) w.hitch = -1; }); CHECK(t.phase == Trip::OVER && w.gives == 1 && w.dropped == 0 && !t.again && w.cars.empty());
        World g; g.land = Plain(); Trip u(1, Dozer(10, 5), Brought(), 0); Run(g, u, 300, [&](double s) { if (s > 12) g.cars.clear(); }); CHECK(u.phase == Trip::OVER && g.gives == 1 && !u.again);
        World p; p.land = Plain(); Trip v(1, Dozer(10, 5), Brought(), 0); Run(p, v, 700, [&](double s) { p.driven = s > 12 && s < 20; }); CHECK(v.phase == Trip::OVER && p.dropped == 1 && p.gives == 0 && p.cars.empty());
        World n; n.land = Plain(); n.no_room = true; Trip x(1, Dozer(10, 5), Brought(), 0); Run(n, x, 700); CHECK(x.phase == Trip::OVER && n.dropped == 0 && n.gives == 1 && n.cars.empty());
        World d; d.land = Plain(); Trip y(1, Dozer(10, 5), Brought(), 0); Run(d, y, 900, [&](double s) { if (s > 12) for (auto& [i, c] : d.cars) c.toy.dead = true; }); CHECK(y.phase == Trip::OVER && d.dropped == 0 && d.gives == 1 && d.cars.empty());
    }
    { // a tight site, the flag in its corner, one way in; people and machines about
        World w; w.land = Flat(150, 150); for (const road::Box& b : { road::Box{ -35, 0, 0, { -1, 1, -35, 35 } }, road::Box{ 35, 0, 0, { -1, 1, -35, 35 } }, road::Box{ 0, 35, 0, { -35, 35, -1, 1 } }, road::Box{ -23, -35, 0, { -12, 12, -1, 1 } }, road::Box{ 23, -35, 0, { -12, 12, -1, 1 } } }) w.machines.push_back(b);
        w.machines.push_back({ 8, 5, .5, { -1.5f, 1.5f, -3, 3 } }); Trip t(1, Dozer(24, 24), Brought(), 0);
        const double s = Run(w, t, 900, [&](double at) { w.person = std::fmod(at, 60) > 50; for (auto& [i, c] : w.cars) if (w.person) { w.px = c.toy.s.x + std::sin(c.toy.s.yaw) * 11; w.pz = c.toy.s.z + std::cos(c.toy.s.yaw) * 11; } });
        printf("a fenced site, the flag in its corner: %.0f s, %s\n", s, w.said.empty() ? "-" : w.said.back().c_str()); CHECK(t.phase == Trip::OVER && (w.dropped == 1 || t.again) && w.gives == 0 && w.cars.empty());
    }
    { // whatever happens, the machine comes once: on the lowboy, given back, or again in another way
        std::mt19937 dice(3); std::uniform_real_distribution<double> d01(0, 1); int by = 0, back = 0, other = 0; const auto from = std::chrono::steady_clock::now();
        for (int k = 0; k < 30; k++) {
            World w; w.land = Plain(); w.side = d01(dice) < .5 ? -1 : 1; w.no_room = d01(dice) < .1; w.hitch_at = d01(dice) * 15; const double fx = d01(dice) * 80 - 40, fz = d01(dice) * 80 - 40;
            for (int i = 0; i < 30; i++) { const double x = d01(dice) * 160 - 80, z = d01(dice) * 160 - 80; if (std::hypot(x - fx, z - fz) > 8) w.trees.push_back({ x, z, .3 }); }
            for (int i = 0; i < 4; i++) { const double x = d01(dice) * 110 - 55, z = d01(dice) * 110 - 55; if (std::hypot(x - fx, z - fz) > 12) w.machines.push_back({ x, z, d01(dice) * 6, { -1.5f, 1.5f, -3, 3 } }); }
            const double off = d01(dice) < .2 ? 100 * d01(dice) : 1e9, gone = d01(dice) < .15 ? 100 * d01(dice) : 1e9, lost = d01(dice) < .15 ? 20 + 60 * d01(dice) : 1e9; bool did = false;
            Trip t(1, Dozer(fx, fz), Brought(3.2, 7, k % 2 == 1), 0); Run(w, t, 1500, [&](double s) { if (s > off && !did) { did = true; t.Cancel(w); } if (s > gone && s < gone + .02) w.cars.clear(); if (s > lost) w.hitch = -1; });
            CHECK(t.phase == Trip::OVER && w.cars.empty()); CHECK(w.dropped + w.gives + (t.again ? 1 : 0) == 1); (w.dropped ? by : w.gives ? back : other)++;
        }
        printf("30 machines with trouble: %d on the lowboy, %d set down without it, %d sent another way, in %.0f s of this computer\n", by, back, other, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count()); CHECK(by > 12);
    }
    { // a worker with a trailer hitched: goes where it can go forward, refuses in one sentence where it cannot, and does not tip with one
        const auto send = [&](World& w, Errand::What what, double x, double z, double most, double yaw = 0) { Rig r; r.item = r.title = "Truck"; r.holds = 10; r.truck = { 1.3, 4, 4, 8, 6, .3, .2, {} }; Rig one = r; one.truck.trail = w.hangs; std::string why; const Truck t = w.Make(one, { 0, 0, yaw }, &why); if (what == Errand::DELIVER) w.cars.at(t).load = 5; Errand e(1, 1, t, r, 1, what, { x, z, 0, 3, "the green flag" }); for (double s = 0; s < most && !e.Over(); s += 1 / 60.) { e.Step(1 / 60., w); w.Step(1 / 60.); } CHECK(!w.cars.at(t).toy.folded && !w.cars.at(t).toy.hit && w.cars.at(t).toy.most_back > -.15); return e.Over(); };
        World w; w.land = Plain(); w.hangs = { -4, 7, 1.3, 7, 2 }; CHECK(send(w, Errand::GO, 15, -30, 400) && w.said.size() == 1 && w.said[0].find("is at the green flag") != std::string::npos);
        World d; d.land = Flat(120, 120); d.hangs = { -4, 7, 1.3, 7, 2 }; d.machines = { { -4, 0, 0, { -1, 1, -25, 15 } }, { 4, 0, 0, { -1, 1, -25, 15 } }, { 0, 15, 0, { -5, 5, -1, 1 } } }; CHECK(send(d, Errand::GO, 30, 0, 300) && d.said.size() == 1 && d.said[0].find("back up") != std::string::npos); printf("%s\n", d.said.empty() ? "-" : d.said[0].c_str());
        World u; u.land = Plain(); u.hangs = { -4, 7, 1.3, 7, 2 }; CHECK(send(u, Errand::DELIVER, 30, 0, 100) && u.said.size() == 1 && u.said[0].find("Unhitch") != std::string::npos);
        World f; f.land = Plain(200); f.hangs = { -4, 7, 1.3, 7, 2 }; f.person = true; f.pz = 15; Rig r; r.item = r.title = "Truck"; r.truck = { 1.3, 4, 4, 8, 6, .3, .2, {} }; Rig one = r; one.truck.trail = f.hangs; std::string why; const Truck t = f.Make(one, { 0, 0, 0 }, &why); Errand e(1, 1, t, r, 1, Errand::FOLLOW, {});
        for (double s = 0; s < 150; s += 1 / 60.) { if (s < 60) { f.px = 35 * std::sin(s / 25); f.pz = 15 + 35 * (1 - std::cos(s / 25)); } e.Step(1 / 60., f); f.Step(1 / 60.); } const auto& c = f.cars.at(t).toy; CHECK(!c.folded && !c.hit && c.most_back > -.15); CHECK(std::hypot(c.s.x - f.px, c.s.z - f.pz) < 20); printf("follows with a trailer: %.0f m behind in the end, %s\n", std::hypot(c.s.x - f.px, c.s.z - f.pz), e.Doing().c_str());
    }
    return Done();
}
