// A hired driver at work: one of the player's trucks goes round between the place where it is loaded and the place where it tips.
#pragma once
#include "job.h"

namespace work {
class Haul : public Job {
public:
    enum Phase { TO_LOAD, LOADING, TO_TIP, TIPPING, HELD, STOPPED };       // HELD: the player drives the truck
    Haul(int who, uint32_t person, Truck truck, Rig rig, double pace, const double load[2], const double tip[2]);
    const char* Kind() const override { return "haul"; }
    bool Over() const override { return phase == STOPPED; }
    bool Gone() const override { return false; }                   // why it stopped is there to read until they get something else to do
    bool Busy() const override { return phase != STOPPED && phase != HELD; }
    void Step(double dt, Yard& yard) override;
    const char* SendOn();                                          // it is full enough. "": off it goes, otherwise why not
    void Stop(Yard& yard) override;
    std::string Doing() const override;
    Phase phase = TO_LOAD;
    int loads = 0; double moved = 0;                               // m3
    std::string why;                                               // of STOPPED
    double load[2], tip[2];
private:
    void Begin(Phase p);
    road::Pilot pilot; Tipper tipper; Phase was = TO_LOAD;
    bool started = false, send = false, waits = false; double clock = 0, last = 0, quiet = 0; int failed = 0;
};
}
