#include "haul.h"
#include <algorithm>

namespace work {
Haul::Haul(int id, uint32_t p, Truck t, Rig r, double share, const double l[2], const double d[2]) : who(id), person(p), truck(t), load{ l[0], l[1] }, tip{ d[0], d[1] }, pace(share), rig(std::move(r)) {}
void Haul::Begin(Phase p) { phase = p; started = false; clock = quiet = 0; waits = false; }
const char* Haul::SendOn() {
    if (phase != LOADING) return "The truck is not at the loading flag yet";
    if (last <= .05) return "There is nothing in the bed yet";
    send = true;
    return "";
}
void Haul::Stop(Yard& yard) {
    if (phase == STOPPED) return;
    if (yard.There(truck) && !yard.Taken(truck)) yard.Drive(truck, rig, { 0, 0, 1 });
    pilot.Stop(); phase = STOPPED;
}
std::string Haul::Doing() const {
    const std::string stop = !waits ? "" : pilot.driver.waits_for == road::Driver::PERSON ? ", waits for you to step aside" : ", something is in the way";
    switch (phase) {
        case TO_LOAD: return "driving to be loaded" + stop;
        case LOADING: return "waiting to be loaded";
        case TO_TIP: return "driving to tip" + stop;
        case TIPPING: return "tipping";
        case HELD: return "you have the truck";
        default: return why.empty() ? "stopped" : why;
    }
}
void Haul::Step(double dt, Yard& yard) {
    if (phase == STOPPED) return;
    road::State s;
    if (!yard.There(truck) || !yard.Look(truck, &s)) { why = "the truck is gone"; phase = STOPPED; pilot.Stop(); return; }
    if (yard.Taken(truck)) { if (phase != HELD) { was = phase; phase = HELD; pilot.Stop(); } return; }
    if (phase == HELD) Begin(was == TIPPING ? TO_TIP : was == LOADING ? TO_LOAD : was);
    clock += dt;
    const road::Around a = yard.Around(truck);
    road::Input in{ 0, 0, 1 };
    const double have = std::max(0., yard.Load(truck));
    if (phase == LOADING) {
        yard.Drive(truck, rig, in);
        if (have > last + .02) quiet = 0; else quiet += dt;
        last = have;
        if (have >= rig.holds * .9 || (send && have > .05) || (have > rig.holds * .5 && quiet > 25)) { send = false; Begin(TO_TIP); }
        return;
    }
    send = false;
    if (phase == TIPPING) {
        double gone = 0;
        const Tipper::Now n = tipper.Step(dt, truck, rig, s, a, yard, &gone);
        moved += gone;
        if (n == Tipper::TIPPING) return;
        if (n == Tipper::WONT) { why = "the load does not come out of the bed"; Stop(yard); return; }
        loads++; failed = 0; Begin(TO_LOAD);
        return;
    }
    if (!started) {
        started = true;
        if (phase == TO_LOAD && have >= rig.holds * .5) { Begin(TO_TIP); return; }      // it is loaded already
        pilot.Start(who, rig.truck, phase == TO_LOAD ? road::Goal{ load[0], load[1], 0, 2, false } : road::Goal{ tip[0], tip[1], 0, 2, true }, rig.truck.fast * pace);
    }
    const road::Pilot::Now n = pilot.Step(dt, s, a, yard, &in);
    yard.Drive(truck, rig, in);
    waits = n == road::Pilot::WAITING;
    if (n == road::Pilot::THERE) {
        failed = 0;
        if (phase == TO_LOAD) { Begin(LOADING); last = have; }
        else { tipper.Start(have); Begin(TIPPING); }
    } else if (n == road::Pilot::FAILED) {
        why = pilot.why;
        if (++failed >= 2) { yard.Say(rig.title + ": " + why + ". The driver waits for you"); Stop(yard); return; }
        Begin(phase);
    }
}
}
