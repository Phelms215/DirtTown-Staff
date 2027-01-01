#include "../src/work/crew.h"
#include "../src/work/errand.h"
#include "../src/work/haul.h"
#include "../src/work/pick.h"
#include "check.h"
#include "world.h"

static Rig Dumper() { Rig r; r.item = "hauler"; r.title = "Dump truck"; r.holds = 10; r.truck = { 1.4, 4, 5, 9, 7, .3, .18 }; return r; }
static Rig Pickup() { Rig r; r.item = "truck"; r.title = "Pickup"; r.truck = { 1, 2.6, 2.6, 6.5, 8, .35, .2 }; return r; }
static Rig Dozer() { Rig r; r.item = "dozer"; r.title = "Dozer"; r.tracks = true; r.truck = { 2.1, 4.4, 4.2, 6, 2.2, .35, .2 }; return r; }
static road::Land Plain(int n = 130) { return Flat(n, n, [](double x, double z) { return (float)(std::sin(x / 20) + std::cos(z / 25)); }); }
struct Seen { double closest = 1e9,      /* while it moves: walking up to one that stands is their own business */ farthest = 0, late = 0; int stops = 0; };
// The player goes by `walk`; seen from second `from` on
static Seen After(World& w, Errand& e, double secs, const std::function<void(double)>& walk, double from = 0) {
    Seen k; double slow = 0; const double t0 = w.clock;
    for (double s = 0; s < secs && !e.Over(); s = w.clock - t0) {
        walk(s); e.Step(1 / 60., w); w.Step(1 / 60.);
        if (!w.cars.count(e.truck)) continue;
        const auto& c = w.cars.at(e.truck).toy; const double d = std::hypot(w.px - c.s.x, w.pz - c.s.z), sn = std::sin(c.s.yaw), cs = std::cos(c.s.yaw), u = (w.px - c.s.x) * cs - (w.pz - c.s.z) * sn, v = (w.px - c.s.x) * sn + (w.pz - c.s.z) * cs;
        const double gap = std::hypot(std::max(0., std::fabs(u) - c.truck.half), v > 0 ? std::max(0., v - c.truck.nose) : std::max(0., -v - c.truck.tail));
        if (std::fabs(c.s.speed) > .5) k.closest = std::min(k.closest, gap); if (s < from) continue;
        k.farthest = std::max(k.farthest, d); if (std::fabs(c.s.speed) < .2) { if (slow >= 0 && (slow += 1 / 60.) > .5) { k.stops++; slow = -1; } } else slow = 0;
    }
    k.late = std::hypot(w.px - (w.cars.count(e.truck) ? w.cars.at(e.truck).toy.s.x : 1e9), w.pz - (w.cars.count(e.truck) ? w.cars.at(e.truck).toy.s.z : 1e9));
    return k;
}
static Truck Stand(World& w, const Rig& r, double x, double z, double yaw) { std::string why; return w.Make(r, { x, z, yaw }, &why); }
static const Errand::Place FLAG{ 30, 20, 0, 3, "the green flag" };

int main() {
    const auto still = [](double) {};
    for (const Rig& r : { Dumper(), Pickup(), Dozer() }) { // go there, on the flat and around a wall with one gap
        World w; w.land = Plain(); w.px = -60; const Truck t = Stand(w, r, -30, -30, 2); Errand e(1, 7, t, r, 1, Errand::GO, FLAG); CHECK(e.Busy()); After(w, e, 300, still);
        CHECK(e.Over() && e.Gone() && !e.Busy()); CHECK(std::hypot(w.cars.at(t).toy.s.x - 30, w.cars.at(t).toy.s.z - 20) < 6); CHECK(w.said.size() == 1 && w.said[0] == r.title + " is at the green flag"); CHECK(w.cars.at(t).in.brake == 1 && !w.cars.at(t).toy.hit);
        World b; b.land = Plain(); b.px = -60; b.machines = { { 0, 20, 0, { -1, 1, -60, 20 } } }; b.trees = { { 10, 47, .4 } }; const Truck u = Stand(b, r, -30, -10, 1.5); Errand f(1, 7, u, r, 1, Errand::GO, FLAG); After(b, f, 400, still);
        CHECK(f.Over() && !b.cars.at(u).toy.hit && std::hypot(b.cars.at(u).toy.s.x - 30, b.cars.at(u).toy.s.z - 20) < 6);
    }
    { // to where the player stands: not on top of them
        World w; w.land = Plain(); w.person = true; w.px = 30; w.pz = 20; const Truck t = Stand(w, Pickup(), -30, -30, 0); Errand e(1, 7, t, Pickup(), .8, Errand::GO, { 30, 20, 5, 9, "where you stood" }); const Seen k = After(w, e, 300, still); CHECK(e.Over() && k.closest > 1.5 && k.late < 12);
    }
    { // no way: says so once and is free
        World i; i.land = Flat(130, 130, [](double, double) { return 0.f; }, [](double x, double z) { const double r = std::hypot(x - 30, z - 20); return r > 12 && r < 22 ? (int)road::WATER : (int)road::GROUND; }); i.px = -60;
        const Truck t = Stand(i, Pickup(), -30, -30, 0); Errand e(1, 7, t, Pickup(), 1, Errand::GO, FLAG); After(i, e, 300, still); CHECK(e.Over() && i.said.size() == 1 && i.cars.count(t)); if (i.said.size()) printf("no way: %s\n", i.said[0].c_str());
        // the same when it is to follow: it waits, says so once, and comes when the player is back on this side
        World f; f.land = i.land; f.person = true; f.px = 30; f.pz = 20; const Truck u = Stand(f, Pickup(), -30, -30, 0); Errand g(1, 7, u, Pickup(), 1, Errand::FOLLOW, {}); After(f, g, 120, still); CHECK(g.phase == Errand::LOST && f.said.size() == 1); if (f.said.size()) printf("no way: %s\n", f.said[0].c_str());
        f.px = -30; f.pz = 30; const Seen k = After(f, g, 60, still); CHECK(!g.Over() && g.phase == Errand::STAND && k.late < 15 && f.said.size() == 1);
    }
    { // what is in the bed is tipped at the flag, and it stays there
        World w; w.land = Plain(); w.px = -60; const Truck t = Stand(w, Dumper(), -30, -30, 0); w.cars.at(t).load = 9; Errand e(1, 7, t, Dumper(), 1, Errand::DELIVER, FLAG); After(w, e, 400, still);
        CHECK(e.Over() && w.cars.at(t).load < .5 && w.cars.at(t).angle < .2 && std::hypot(w.heap_x - 30, w.heap_z - 20) < 9); CHECK(w.said.size() == 1 && w.said[0] == "Dump truck: the load is tipped at the green flag");
        World c; c.land = Plain(); c.px = -60; c.clogged = true; const Truck q = Stand(c, Dumper(), -30, -30, 0); c.cars.at(q).load = 9; Errand d(1, 7, q, Dumper(), 1, Errand::DELIVER, FLAG); After(c, d, 600, still); CHECK(d.Over() && c.cars.at(q).load == 9 && c.said.size() == 1);
        World p; p.land = Plain(); p.px = -60; const Truck v = Stand(p, Pickup(), -30, -30, 0); Errand f(1, 7, v, Pickup(), 1, Errand::DELIVER, FLAG); After(p, f, 400, still); CHECK(f.Over() && p.said.size() == 1); printf("deliver: %s\n", p.said[0].c_str());
    }
    { // taken over on the way: it goes on when the player gets out. Gone: it ends. Stop: it brakes
        World w; w.land = Plain(); w.px = -60; const Truck t = Stand(w, Pickup(), -30, -30, 0); Errand e(1, 7, t, Pickup(), 1, Errand::GO, FLAG); After(w, e, 6, still); w.driven = true; w.cars.at(t).in = {}; After(w, e, 3, still); CHECK(e.phase == Errand::HELD && !e.Busy() && !e.Over()); w.driven = false; After(w, e, 300, still); CHECK(e.Over() && w.said.size() == 1);
        World g; g.land = Plain(); const Truck u = Stand(g, Pickup(), -30, -30, 0); Errand f(1, 7, u, Pickup(), 1, Errand::GO, FLAG); After(g, f, 6, still); g.cars.clear(); f.Step(1 / 60., g); CHECK(f.Over() && g.said.size() == 1 && g.said[0] == "Pickup is gone");
        World s; s.land = Plain(); const Truck v = Stand(s, Pickup(), -30, -30, 0); Errand h(1, 7, v, Pickup(), 1, Errand::GO, FLAG); After(s, h, 6, still); h.Stop(s); CHECK(h.Over() && s.said.empty() && s.cars.at(v).in.brake == 1);
        World o; o.land = Plain(); o.person = true; o.px = 20; const Truck x = Stand(o, Pickup(), -30, -30, 0); Errand k(1, 7, x, Pickup(), 1, Errand::FOLLOW, {}); After(o, k, 8, still); o.driven = true; k.Step(1 / 60., o); CHECK(k.Over() && o.said.size() == 1);
    }
    for (const Rig& r : { Dumper(), Pickup(), Dozer() }) for (const double side : { 1., -1. }) { // after the player, on foot
        World w; w.land = Plain(); w.person = true; w.side = side; w.px = 0; w.pz = 0; const Truck t = Stand(w, r, -40, 0, 0); Errand e(1, 7, t, r, 1, Errand::FOLLOW, {});
        Seen k = After(w, e, 90, still); CHECK(e.phase == Errand::STAND && k.late > 8 && k.late < 15.5 && k.closest > 2);      // they stand: it comes near and stops
        const auto at = w.cars.at(t).toy.s; k = After(w, e, 30, still); CHECK(std::hypot(w.cars.at(t).toy.s.x - at.x, w.cars.at(t).toy.s.z - at.z) < .5);
        k = After(w, e, 120, [&](double s) { w.px = 5 * std::sin(s * .28); w.pz = 5 * std::cos(s * .28); }); CHECK(k.closest > 1.5 && k.farthest < 30);      // round in small circles
        k = After(w, e, 200, [&](double s) { w.px = 38 * std::sin(s * .037); w.pz = 38 * std::cos(s * .037); }, 20); CHECK(k.closest > 1.5 && !w.cars.at(t).toy.hit); printf("%s, round a large circle on foot: %.1f m behind at most, %d stops\n", r.title.c_str(), k.farthest, k.stops); CHECK(k.farthest < (r.tracks ? 45 : 28)); CHECK(w.said.empty());
        k = After(w, e, 60, still); CHECK(e.phase == Errand::STAND);
        // straight at it, and past it: it stands or stops
        const double x0 = w.px, z0 = w.pz, tx = w.cars.at(t).toy.s.x, tz = w.cars.at(t).toy.s.z; k = After(w, e, 12, [&](double s) { const double f = std::min(.75, s / 8); w.px = x0 + (tx - x0) * f; w.pz = z0 + (tz - z0) * f; }); CHECK(std::hypot(w.cars.at(t).toy.s.x - tx, w.cars.at(t).toy.s.z - tz) < 1);
    }
    { // the player drives: faster than it can, a long way. It comes after and is there in the end, without a stop at each new look
        World w; w.land = Plain(500); w.px = -220; w.pz = -150; const Truck t = Stand(w, Pickup(), -235, -150, 1.57); Errand e(1, 7, t, Pickup(), 1, Errand::FOLLOW, {});
        Seen k = After(w, e, 40, [&](double s) { w.px = -220 + 11 * s; w.pz = -150 + 60 * std::sin(s / 9); }, 8); printf("driving away at 40 km/h: %.0f m behind, %d stops\n", k.late, k.stops); CHECK(k.stops == 0 && !e.Over()); k = After(w, e, 120, still); CHECK(e.phase == Errand::STAND && k.late < 17 && w.said.empty() && !w.cars.at(t).toy.hit);
        // they turn back and drive past it: it has to turn round first, and catches up. From then on it keeps up
        k = After(w, e, 80, [&](double s) { w.px = 220 - 5 * s; }); printf("past it the other way at 18 km/h: %.0f m behind at most, %.0f after 80 s\n", k.farthest, k.late); CHECK(!e.Over() && !w.cars.at(t).toy.hit && k.late < 110); After(w, e, 60, still); CHECK(e.phase == Errand::STAND);
        k = After(w, e, 70, [&](double s) { w.px = -180 + 5 * s; }); After(w, e, 60, still); CHECK(e.phase == Errand::STAND);
        k = After(w, e, 55, [&](double s) { w.pz = std::min(200., -208 + 4 * s + 4 * s * (s > 20)); }, 15); printf("ahead of it at 14 to 29 km/h: %.0f m behind at most, %d stops\n", k.farthest, k.stops); CHECK(k.closest > 1.5 && w.said.empty());
    }
    { // around trees and machines, with an answer that takes three seconds
        World w; w.land = Plain(); w.person = true; w.delay = 3; for (int i = -5; i <= 5; i++) w.trees.push_back({ i * 11., (i & 1) * 9., .4 }); w.machines = { { -20, 20, .5, { -2, 2, -4, 4 } }, { 25, -25, 0, { -2, 2, -4, 4 } } }; w.px = -45; w.pz = -45; const Truck t = Stand(w, Pickup(), -55, -55, .8); Errand e(1, 7, t, Pickup(), 1, Errand::FOLLOW, {});
        const Seen k = After(w, e, 240, [&](double s) { const double f = s * .03; w.px = 46 * std::sin(f - 2.3); w.pz = 46 * std::cos(f * 1.7 - 2.3); }); printf("trees, slow answers: %.0f m behind at most, %.0f in the end\n", k.farthest, k.late); CHECK(!e.Over() && !w.cars.at(t).toy.hit && k.closest > 1);
    }
    { // over a save
        World w; w.land = Plain(); Errand e(1, 7, 1, Pickup(), .7, Errand::DELIVER, { 3, -4, 5, 9, "the \"red\" flag" }); base::Data d, x; std::string why; e.Keep(d.Add("job")); CHECK(base::Parse(base::Write(d), &x, &why)); const auto back = Errand::Load(*x.All("job")[0], 2, 7, 1, Pickup(), .7);
        CHECK(back && back->Doing() == e.Doing() && back->person == 7); base::Table none; CHECK(!Errand::Load(none, 2, 7, 1, Pickup(), 1)); none.Set("what", "follow"); CHECK(!Errand::Load(none, 2, 7, 1, Pickup(), 1));
    }
    { // one key: a tap is the next line, holding takes it
        Picker p; const auto press = [&](double secs, size_t n) { Picker::Now got = Picker::NOTHING; for (double s = 0; s < secs; s += .02) if (const auto g = p.Step(.02, true, n); g != Picker::NOTHING) got = g; if (const auto g = p.Step(.02, false, n); g != Picker::NOTHING) got = g; return got; };
        CHECK(p.Step(.02, false, 3) == Picker::NOTHING); CHECK(press(2, 3) == Picker::OPENED && p.open && p.at == 0); CHECK(press(.2, 3) == Picker::NEXT && p.at == 1); press(.2, 3); CHECK(press(.2, 3) == Picker::NEXT && p.at == 0); press(.1, 3); CHECK(press(2, 3) == Picker::TAKEN && !p.open && p.at == 1);
        CHECK(press(.1, 3) == Picker::OPENED); Picker::Now g = Picker::NOTHING; for (int i = 0; i < 500 && g == Picker::NOTHING; i++) g = p.Step(.02, false, 3); CHECK(g == Picker::CLOSED && !p.open); press(.1, 3); CHECK(p.Step(.02, false, 0) == Picker::CLOSED);
        CHECK(!Meant("F4", { "F4", "Ctrl+F4" }) && Meant("Ctrl+F4", { "F4", "Ctrl+F4" }) && Meant("F4", { "F4", "F11" }) && Meant("F1", { "F11" }) && !Meant("f4", { "Ctrl + F4" }) && !Meant("G or F4", { "Shift+F4 or P" }) && Meant("none", { "none", "F4" }) && Meant("", {}));
    }
    return Done();
}
