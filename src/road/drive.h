// Driving along a route: how much gas, which way to steer, when to stop. It learns how a truck answers to its wheel while it drives.
#pragma once
#include "route.h"

namespace road {
struct Input { float gas = 0, steer = 0, brake = 0; };             // -1 to 1; gas below 0 backs up; brake 0 to 1
struct State { double x = 0, z = 0, yaw = 0, speed = 0, up = 1, tow = NAN; };  // speed: m/s to where the nose points. up: 1 upright, 0 on its side
struct Around {                                                    // what stands or goes about, without the truck itself
    std::vector<Box> boxes;
    bool person = false; double px = 0, pz = 0;                    // the player on foot
};
struct Feel { double answer = 0; double sure = 0; };                // answer: the curve (1/m, + is left) at full steer, + or -. 0: not known yet

class Driver {
public:
    enum Now { DRIVING, WAITING, THERE, NEW_ROUTE, STUCK };        // NEW_ROUTE: something is in the way for good, or it got off the way. STUCK: it does not move
    enum Why { NOTHING, PERSON, MACHINE };
    void Go(Route route, const Truck& truck, double fast);         // fast: at most, m/s
    void Most(double v) { fast = v < truck.fast ? v : truck.fast; }      // at most, from now on
    // The way changes while it drives. Ahead: the piece it goes on with for so many meters, from where it is. false: it is about to turn back, or has none
    bool Ahead(double m, Route* out) const;
    void Onto(Route route, const State& s);                        // a way that begins with that piece. It drives on without a stop
    void Halt();                                                   // stand still until the next Go
    Now Step(double dt, const State& s, const Around& a, Input* out);
    Why waits_for = NOTHING;
    double waited = 0;                                             // s, for what is in the way now
    double Left() const;                                           // m to the end of the route
    double Hint(const State& s, const Around& a) const;            // m of free way ahead, at most as far as it looks
    Feel feel;
private:
    void Learn(double dt, const State& s);
    Route way; Truck truck;
    double fast = 5, held = 0, held_yaw = 0, last_yaw = 0, curve = 0, sum = 0, still = 0, begun = 0, against = 0, moved_x = 0, moved_z = 0;
    size_t at = 0; double part = 0;                                // the piece of the way it is on, and how far along that
    bool fresh = true;
};
}
