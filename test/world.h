// The game as a delivery or a worker sees it, made up
#pragma once
#include "../src/work/trip.h"
#include "yard.h"
#include <map>
using namespace work;

struct World : Yard {
    road::Land land; std::vector<road::Round> trees; std::vector<road::Box> machines;
    struct Car { Toy toy; double load = 0, angle = 0, rolls = 0; road::Input in; float up = 0; double tipped_at = 1e9; bool sticks = false; };
    std::map<Truck, Car> cars; Truck next = 1;
    std::map<int, road::Question> asked; double delay = .5, clock = 0; std::map<int, double> when;
    bool full = false, clogged = false, driven = false, person = false, no_room = false; double px = 0, pz = 0, side = 1, shut = 0; int tip_sign = 1;
    double delivered = 0, given = 0; int refuse = 0, dropped = 0, gives = 0, takes = 0; std::vector<std::string> said; double heap_x = 0, heap_z = 0, heap = 0;

    Truck Make(const Rig& r, const road::Pose& at, std::string* why) override { if (full) { *why = "there are 20 vehicles on the map"; return 0; } Car c; c.toy.truck = r.truck; c.toy.side = side; c.toy.land = &land; c.toy.trees = trees; c.toy.walls = machines; c.toy.s.x = at.x; c.toy.s.z = at.z; c.toy.s.yaw = at.yaw; if (r.truck.trail.arm > 0) c.toy.s.tow = at.yaw; cars[next] = c; return next++; }
    int hitch = 1; double hitch_at = 0; road::Trail hangs;         // what its truck says of its trailer, and from when on. hangs: on every machine, for errands
    int Hitched(Truck) override { return clock < hitch_at ? 0 : hitch; }
    bool Trailer(Truck, const Rig&, road::Trail* t) override { if (hangs.arm > 0) *t = hangs; return hangs.arm > 0; }
    int keeps = 0;                                                 // how often the game does not let a truck go off the map
    bool Take(Truck t) override { takes++; if (keeps > 0) { keeps--; return false; } return cars.erase(t) > 0; }
    bool There(Truck t) override { return cars.count(t) > 0; }
    bool Look(Truck t, road::State* s) override { *s = cars.at(t).toy.s; return true; }
    bool Taken(Truck) override { return driven; }
    road::Around Around(Truck) override { road::Around a; a.boxes = machines; a.person = person; a.px = px; a.pz = pz; return a; }
    void Drive(Truck t, const Rig&, const road::Input& in) override { cars.at(t).in = in; }
    void Tip(Truck t, const Rig&, float up, float) override { cars.at(t).up = up * (float)tip_sign; }
    double Load(Truck t) override { return cars.at(t).load; }
    bool Fill(Truck t, const std::string&, double m3) override { cars.at(t).load = m3; cars.at(t).rolls = 0; return true; }
    bool Where(Player* p) override { *p = { px, pz, person }; return true; }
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
