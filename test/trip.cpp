#include "../src/work/haul.h"
#include "../src/work/crew.h"
#include "check.h"
#include "yard.h"
#include <map>
#include <random>
using namespace work;

struct World : Yard {
    road::Land land; std::vector<road::Round> trees; std::vector<road::Box> machines;
    struct Car { Toy toy; double load = 0, angle = 0, rolls = 0; road::Input in; float up = 0; double tipped_at = 1e9; bool sticks = false; };
    std::map<Truck, Car> cars; Truck next = 1;
    std::map<int, road::Question> asked; double delay = .5, clock = 0; std::map<int, double> when;
    bool full = false, clogged = false, driven = false, person = false, no_room = false; double px = 0, pz = 0, side = 1, shut = 0; int tip_sign = 1;
    double delivered = 0, given = 0; int refuse = 0, dropped = 0, gives = 0, takes = 0; std::vector<std::string> said; double heap_x = 0, heap_z = 0, heap = 0;

    Truck Make(const Rig& r, const road::Pose& at, std::string* why) override { if (full) { *why = "there are 20 vehicles on the map"; return 0; } Car c; c.toy.truck = r.truck; c.toy.side = side; c.toy.land = &land; c.toy.trees = trees; c.toy.walls = machines; c.toy.s.x = at.x; c.toy.s.z = at.z; c.toy.s.yaw = at.yaw; cars[next] = c; return next++; }
    bool Take(Truck t) override { takes++; return cars.erase(t) > 0; }
    bool There(Truck t) override { return cars.count(t) > 0; }
    bool Look(Truck t, road::State* s) override { *s = cars.at(t).toy.s; return true; }
    bool Taken(Truck) override { return driven; }
    road::Around Around(Truck) override { road::Around a; a.boxes = machines; a.person = person; a.px = px; a.pz = pz; return a; }
    void Drive(Truck t, const Rig&, const road::Input& in) override { cars.at(t).in = in; }
    void Tip(Truck t, const Rig&, float up, float) override { cars.at(t).up = up * (float)tip_sign; }
    double Load(Truck t) override { return cars.at(t).load; }
    bool Fill(Truck t, const std::string&, double m3) override { cars.at(t).load = m3; cars.at(t).rolls = 0; return true; }
    double Eye(Truck) override { return 50; }
    bool Free(const Rig&, const road::Pose&) override { return clock > shut; }
    bool Drop(const Order&, double, double, double) override { if (no_room || refuse-- > 0) return false; dropped++; return true; }
    void Delivered(const Order&, double m3) override { delivered += m3; }
    void GiveBack(const Order& o) override { gives++; given += o.left; }
    Truck Bring(const Order&, const road::Pose& at, Rig* r) override { if (refuse-- > 0) return 0; r->truck = { 1.2, 3, 3, 6, 4, .4, .25 }; dropped++; std::string w; return Make(*r, at, &w); }
    void Say(const std::string& s) override { said.push_back(s); if (getenv("SAY")) printf("  %.1f %s\n", clock, s.c_str()); }
    void Ask(int who, const road::Question& q) override { asked[who] = q; when[who] = clock + delay; }
    bool Told(int who, road::Answer* a) override { if (clock < when[who]) return false; *a = road::Think(asked[who], land, machines, trees); return true; }
    void Step(double dt) {
        clock += dt;
        for (auto& [id, c] : cars) {
            c.toy.Step(dt, c.in); c.angle = std::clamp(c.angle + c.up * dt * .25, 0., 1.); c.up = 0;
            if (c.angle > .55 && !clogged) { c.rolls += c.load; c.load = 0; }      // as the game does it: rock that rolls is not in the bed to it
            if (c.angle < .5) { c.load += c.rolls; c.rolls = 0; }
            if (c.angle > .55 && c.rolls > 0) {         // the heap grows under the tail and stops it until the truck has moved on
                const double x = c.toy.s.x - std::sin(c.toy.s.yaw) * c.toy.truck.tail, z = c.toy.s.z - std::cos(c.toy.s.yaw) * c.toy.truck.tail;
                if (std::hypot(x - heap_x, z - heap_z) > 1) { heap_x = x; heap_z = z; heap = 0; }
                const double out = std::min(c.rolls, 1.1 * dt); if (heap < 6) { c.rolls -= out; heap += out; }
            }
        }
    }
};
static Rig Dumper() { Rig r; r.item = "hauler"; r.brings[LOOSE] = true; r.holds = 10; r.truck = { 1.4, 4, 5, 9, 7, .3, .18 }; return r; }
static Rig Pickup() { Rig r; r.item = "truck"; r.brings[GOODS] = true; r.truck = { 1, 2.6, 2.6, 6.5, 8, .35, .2 }; return r; }
static road::Land Plain() { return Flat(130, 130, [](double x, double z) { return (float)(std::sin(x / 20) + std::cos(z / 25)); }); }
static double Run(World& w, Trip& t, double most, const std::function<void(double)>& each = [](double) {}) { double s = 0; for (; s < most && t.phase != Trip::OVER; s += 1 / 60.) { each(s); t.Step(1 / 60., w); w.Step(1 / 60.); } return s; }

int main() {
    { // goods: there and back
        World w; w.land = Plain(); Trip t(1, { 7, "lp_pole", "Pole", GOODS, 1, { 10, 5 } }, Pickup(), 2); const double s = Run(w, t, 400);
        printf("goods: %.0f s\n", s); CHECK(t.phase == Trip::OVER); CHECK(w.dropped == 1 && w.gives == 0 && t.settled); CHECK(w.cars.empty()); CHECK(w.said.size() == 1);
    }
    { // seven things on one truck. One of them is called off on the way
        World w; w.land = Plain(); Trip t(1, { 1, "a", "Cement", GOODS, 1, { 10, 5 } }, Pickup(), 2); for (uint32_t i = 2; i < 8; i++) t.Add({ i, "b", "Lumber", GOODS, 1, { 10, 5 } });
        CHECK(t.Title() == "Cement and 6 more"); CHECK(!t.Cancel(w, 99) && t.Cancel(w, 4) && t.More().size() == 5); Run(w, t, 400);
        CHECK(t.phase == Trip::OVER && w.dropped == 6 && w.gives == 1 && w.takes == 1 && w.cars.empty() && t.settled); CHECK(w.said.size() == 1 && w.said[0] == "Cement and 5 more delivered");
        World v; v.land = Plain(); Trip u(1, { 1, "a", "Cement", GOODS, 1, { 10, 5 } }, Pickup(), 0); u.Add({ 2, "b", "Lumber", GOODS, 1, { 10, 5 } }); CHECK(u.Cancel(v, 1) && u.What().id == 2 && u.More().empty() && !u.settled); Run(v, u, 400); CHECK(v.dropped == 1 && v.gives == 1);
        World f; f.land = Plain(); f.full = true; Trip g(1, { 1, "a", "Cement", GOODS, 1, { 10, 5 } }, Pickup(), 0); g.Add({ 2, "b", "Lumber", GOODS, 1, { 10, 5 } }); Run(f, g, 60); CHECK(g.phase == Trip::OVER && f.gives == 2 && f.dropped == 0);
        World n; n.land = Plain(); n.refuse = 9; Trip h(1, { 1, "a", "Cement", GOODS, 1, { 10, 5 } }, Pickup(), 0); h.Add({ 2, "b", "Lumber", GOODS, 1, { 10, 5 } }); Run(n, h, 400); CHECK(h.phase == Trip::OVER && n.gives + n.dropped == 2 && n.dropped >= 1);
    }
    { // what goes on one truck: not too heavy, for the same place, and nothing that fills a truck by itself
        CHECK(Together({}, 14).empty()); CHECK(Together({ { .4, 0, 0, false }, { .4, 1, 0, false }, { .4, 60, 0, false }, { 3, 0, 0, true }, { 14, 0, 0, false }, { .2, 0, 3, false } }, 14) == std::vector<size_t>({ 0, 1, 5 }));
        CHECK(Together({ { 3, 0, 0, true }, { .4, 0, 0, false } }, 14).size() == 1); CHECK(Together(std::vector<Lot>(40, { .4, 0, 0, false }), 14).size() == MOST_ON); CHECK(Together({ { 20, 0, 0, false }, { .4, 0, 0, false } }, 14).size() == 1);
    }
    { // 24 m3 in a truck that takes 10: three loads. Its lever tips the other way
        World w; w.land = Plain(); w.tip_sign = -1; w.side = -1; Trip t(1, { 8, "gravel", "Gravel", LOOSE, 24, { 10, 5 } }, Dumper(), 0); const double s = Run(w, t, 1500);
        printf("24 m3 of gravel: %.0f s, %.2f tipped, %.2f given back\n", s, w.delivered, w.given); CHECK(t.phase == Trip::OVER); NEAR(w.delivered + w.given, 24, 1e-6); CHECK(w.delivered > 23.4); CHECK(w.cars.empty()); CHECK(w.gives <= 1);
    }
    { // nothing comes out
        World w; w.land = Plain(); w.clogged = true; Trip t(1, { 8, "gravel", "Gravel", LOOSE, 12, { 10, 5 } }, Dumper(), 0); Run(w, t, 900); CHECK(t.phase == Trip::OVER); NEAR(w.given, 12, 1e-6); CHECK(w.gives == 1 && w.delivered == 0 && w.cars.empty());
    }
    { // the map is full; the flag lies on an island; no room at the flag
        World w; w.land = Plain(); w.full = true; Trip t(1, { 1, "a", "A", GOODS, 1, { 0, 0 } }, Pickup(), 0); Run(w, t, 60); CHECK(t.phase == Trip::OVER && w.gives == 1 && w.dropped == 0);
        World i; i.land = Flat(130, 130, [](double, double) { return 0.f; }, [](double x, double z) { const double r = std::hypot(x, z); return r > 15 && r < 25 ? (int)road::WATER : (int)road::GROUND; }); Trip u(1, { 1, "a", "A", GOODS, 1, { 0, 0 } }, Pickup(), 0); Run(i, u, 60); CHECK(u.phase == Trip::OVER && i.gives == 1 && i.cars.empty());
        World n; n.land = Plain(); n.no_room = true; Trip v(1, { 1, "a", "A", GOODS, 1, { 0, 0 } }, Pickup(), 0); Run(n, v, 400); CHECK(v.phase == Trip::OVER && n.gives == 1 && n.dropped == 0 && n.cars.empty());
    }
    { // something stands at the gate: it waits, but not for ever
        World w; w.land = Plain(); w.shut = 40; Trip t(1, { 1, "a", "A", GOODS, 1, { 0, 0 } }, Pickup(), 0); const double s = Run(w, t, 400); CHECK(s > 60 && w.dropped == 1 && w.gives == 0);
        World n; n.land = Plain(); n.shut = 1e9; Trip u(1, { 1, "a", "A", GOODS, 1, { 0, 0 } }, Pickup(), 0); Run(n, u, 400); CHECK(u.phase == Trip::OVER && n.dropped == 0 && n.gives == 1);
    }
    { // refused a few times first: "wait a moment"
        World w; w.land = Plain(); w.refuse = 4; Trip t(1, { 1, "a", "A", GOODS, 1, { 0, 0 } }, Pickup(), 0); Run(w, t, 400); CHECK(w.dropped == 1 && w.gives == 0 && w.cars.empty());
        World m; m.land = Plain(); m.refuse = 4; Trip u(1, { 1, "dozer", "Dozer", MACHINE, 1, { 5, 5 } }, Pickup(), 0); Run(m, u, 400); CHECK(m.dropped == 1 && m.gives == 0 && m.cars.size() == 1);
        World n; n.land = Plain(); n.refuse = 1000; Trip v(1, { 1, "dozer", "Dozer", MACHINE, 1, { 5, 5 } }, Pickup(), 0); Run(n, v, 400); CHECK(v.phase == Trip::OVER && n.dropped == 0 && n.gives == 1 && n.cars.empty());
    }
    { // the truck is sold on the way; the player takes it for a while; the order is called off
        World w; w.land = Plain(); Trip t(1, { 1, "gravel", "Gravel", LOOSE, 8, { 0, 0 } }, Dumper(), 0); Run(w, t, 60, [&](double s) { if (s > 12) w.cars.clear(); }); CHECK(t.phase == Trip::OVER); CHECK(w.gives == 1); NEAR(w.given, 8, 1e-6);
        World p; p.land = Plain(); Trip u(1, { 1, "a", "A", GOODS, 1, { 0, 0 } }, Pickup(), 0); Run(p, u, 500, [&](double s) { p.driven = (s > 8 && s < 20) || (s > 45 && s < 50); }); CHECK(u.phase == Trip::OVER && p.dropped == 1 && p.gives == 0 && p.cars.empty());
        World c; c.land = Plain(); Trip v(1, { 1, "gravel", "Gravel", LOOSE, 8, { 0, 0 } }, Dumper(), 0); Run(c, v, 500, [&](double s) { if (s > 10) v.Cancel(c); }); CHECK(v.phase == Trip::OVER && c.gives == 1 && c.cars.empty()); NEAR(c.given, 8, 1e-6);
    }
    { // a machine drives in and stays; when it cannot get there it stays where it is
        World w; w.land = Plain(); Trip t(1, { 1, "excavator", "Excavator", MACHINE, 1, { 5, 5 } }, Pickup(), 0); Run(w, t, 400); CHECK(t.phase == Trip::OVER && w.dropped == 1 && w.gives == 0 && w.cars.size() == 1); if (!w.cars.empty()) CHECK(std::hypot(w.cars.begin()->second.toy.s.x - 5, w.cars.begin()->second.toy.s.z - 5) < 5);
        World d; d.land = Plain(); Trip u(1, { 1, "excavator", "Excavator", MACHINE, 1, { 5, 5 } }, Pickup(), 0); Run(d, u, 400, [&](double) { for (auto& [i, c] : d.cars) c.toy.dead = true; }); CHECK(u.phase == Trip::OVER && d.dropped == 1 && d.gives == 0 && d.cars.size() == 1);
    }
    { // whatever happens, all of an order comes, and none of it twice
        std::mt19937 dice(11); std::uniform_real_distribution<double> d01(0, 1); int by_truck = 0, by_hand = 0; const int all = 60;
        for (int k = 0; k < all; k++) {
            World w; w.land = Plain(); w.side = d01(dice) < .5 ? -1 : 1; w.tip_sign = d01(dice) < .3 ? -1 : 1; w.clogged = d01(dice) < .08; w.no_room = d01(dice) < .1; const double fx = d01(dice) * 60 - 30, fz = d01(dice) * 60 - 30;
            for (int i = 0; i < 40; i++) { const double x = d01(dice) * 120 - 60, z = d01(dice) * 120 - 60; if (std::hypot(x - fx, z - fz) > 6) w.trees.push_back({ x, z, .3 }); }
            for (int i = 0; i < 4; i++) { const double x = d01(dice) * 90 - 45, z = d01(dice) * 90 - 45; if (std::hypot(x - fx, z - fz) > 10) w.machines.push_back({ x, z, d01(dice) * 6, { -1.5f, 1.5f, -3, 3 } }); }
            const bool loose = k % 2; const double m3 = 4 + 20 * d01(dice), gone = d01(dice) < .15 ? 10 + 60 * d01(dice) : 1e9, off = d01(dice) < .15 ? 10 + 80 * d01(dice) : 1e9, dead = d01(dice) < .15 ? 5 + 60 * d01(dice) : 1e9;
            Trip t(1, { 1, loose ? "gravel" : "a", "It", loose ? LOOSE : GOODS, loose ? m3 : 1, { fx, fz } }, loose ? Dumper() : Pickup(), 0);
            const double s = Run(w, t, 3000, [&](double at) { if (at > gone && at < gone + .02) w.cars.clear(); if (at > off && at < off + .02) t.Cancel(w); if (at > dead) for (auto& [i, c] : w.cars) c.toy.dead = true; w.person = std::fmod(at, 70) > 50; if (w.person) for (auto& [i, c] : w.cars) { w.px = c.toy.s.x + std::sin(c.toy.s.yaw) * 9; w.pz = c.toy.s.z + std::cos(c.toy.s.yaw) * 9; } });
            const bool over = t.phase == Trip::OVER; CHECK(over); if (!over) printf("%d: after %.0f s in phase %d\n", k, s, t.phase);
            if (loose) { NEAR(w.delivered + w.given, m3, 1e-6); if (w.gives > 1) printf("%d: given back %d times\n", k, w.gives); } else CHECK(w.dropped + w.gives == 1);
            CHECK(w.gives <= 1); CHECK(w.cars.empty()); (w.gives && w.given > .5 ? by_hand : by_truck)++;
        }
        printf("%d deliveries with trouble: %d by truck, %d set down without it\n", all, by_truck, by_hand); CHECK(by_truck > by_hand);
    }
    { // a hired driver goes round and round. The player loads, takes the truck for a while, and sends it on half full
        World w; w.land = Plain(); std::string why; const Truck t = w.Make(Dumper(), { -30, -30, 0 }, &why); const double load[2] = { -35, 20 }, tip[2] = { 35, -10 }; Haul h(5, 1, t, Dumper(), Pace(2), load, tip); double dug = 0, at = 0;
        for (double s = 0; s < 900; s += 1 / 60.) { at = s; if (h.phase == Haul::LOADING && w.cars.at(t).load < 9.5) { w.cars.at(t).load += .3 / 60; dug += .3 / 60; } w.driven = s > 20 && s < 25; if (s > 400 && s < 400.01) h.SendOn(); h.Step(1 / 60., w); w.Step(1 / 60.); }
        printf("hired: %d loads, %.0f of %.0f m3 in %.0f s, %s\n", h.loads, h.moved, dug, at, h.Doing().c_str()); CHECK(h.loads >= 5); NEAR(h.moved + w.cars.at(t).load, dug, .3 * h.loads); h.Stop(w); CHECK(h.phase == Haul::STOPPED);
        w.cars.clear(); Haul g(5, 1, t, Dumper(), 1, load, tip); g.Step(.1, w); CHECK(g.phase == Haul::STOPPED && !g.why.empty());
        World f; f.land = Plain(); const Truck u = f.Make(Dumper(), { 0, 0, 0 }, &why); f.cars.at(u).toy.dead = true; Haul d(5, 1, u, Dumper(), 1, load, tip); for (double s = 0; s < 900 && d.phase != Haul::STOPPED; s += 1 / 60.) { d.Step(1 / 60., f); f.Step(1 / 60.); } CHECK(d.phase == Haul::STOPPED); CHECK(d.Doing() == "it got stuck");
    }
    { // the list of trucks
        base::Data d; std::string why; std::vector<std::string> wrong; CHECK(base::Parse("[[truck]]\nitem = \"a\"\nbrings = [\"loose\"]\nholds = 5\n[[truck]]\nitem = \"b\"\nbrings = [\"loose\", \"goods\"]\nholds = 12\n[[truck]]\nitem = \"c\"\nbrings = [\"cake\"]\n[[truck]]\nitem = \"d\"\nwidth = 90\n", &d, &why));
        Rigs r; r.Read(d, "x", &wrong); CHECK(wrong.size() == 2); CHECK(r.All().size() == 3); CHECK(r.For(LOOSE, 4, { "a", "b" })->item == "a"); CHECK(r.For(LOOSE, 8, { "a", "b" })->item == "b"); CHECK(r.For(LOOSE, 40, { "a", "b" })->item == "b"); CHECK(r.For(LOOSE, 40, { "a" })->item == "a"); CHECK(!r.For(MACHINE, 1, { "a", "b" })); CHECK(r.For(GOODS, 1, { "b" })->item == "b"); d = {}; CHECK(base::Parse("[[truck]]\nitem = \"small\"\nbrings = [\"goods\"]\n[[truck]]\nitem = \"big\"\nbrings = [\"goods\"]\ntons = 12\n", &d, &why)); r.Read(d, "x", &wrong); CHECK(wrong.size() == 2); CHECK(r.For(GOODS, .4, { "small", "big" })->item == "small"); CHECK(r.For(GOODS, 3, { "small", "big" })->item == "big"); CHECK(r.For(GOODS, 90, { "small", "big" })->item == "big");
    }
    return Done();
}
