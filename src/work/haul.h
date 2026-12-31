// A hired driver at work: one of the player's trucks goes round between the place where it is loaded and the place where it tips.
#pragma once
#include "trip.h"

namespace work {
class Haul {
public:
    enum Phase { TO_LOAD, LOADING, TO_TIP, TIPPING, HELD, STOPPED };       // HELD: the player drives the truck
    Haul(int who, uint32_t person, Truck truck, Rig rig, double pace, const double load[2], const double tip[2]);
    void Step(double dt, Yard& yard);
    const char* SendOn();                                          // it is full enough. "": off it goes, otherwise why not
    void Stop(Yard& yard);
    std::string Doing() const;
    const int who; const uint32_t person; const Truck truck;
    Phase phase = TO_LOAD;
    int loads = 0; double moved = 0;                               // m3
    std::string why;                                               // of STOPPED
    double load[2], tip[2], pace;
    const Rig& With() const { return rig; }
private:
    void Begin(Phase p);
    Rig rig; road::Pilot pilot; Tipper tipper; Phase was = TO_LOAD;
    bool started = false, send = false, waits = false; double clock = 0, last = 0, quiet = 0; int failed = 0;
};
}
