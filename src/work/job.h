// What a hired worker does with one of the player's machines. Every kind of job is one of these: the hiring site, the wages, Stop and the saves need no more
// of it. What a job can be given for, and how it is read back from a save, is told to depot::Know() (see src/errands.cpp).
#pragma once
#include "trip.h"

namespace work {
struct Line { std::string text; int choice; bool turns; };         // something to choose from a list
struct Job {
    Job(int id, uint32_t p, Truck t, Rig r, double share) : who(id), person(p), truck(t), pace(share), rig(std::move(r)) {}
    virtual ~Job() = default;
    virtual const char* Kind() const = 0;                          // the word it goes by in a save
    virtual void Step(double dt, Yard& yard) = 0;
    virtual void Stop(Yard& yard) = 0;
    virtual bool Over() const = 0;                                 // the machine is free again
    virtual bool Gone() const { return Over(); }                   // and nothing is left to read about it: it is forgotten
    virtual bool Busy() const = 0;                                 // they are paid for it now
    virtual std::string Doing() const = 0;                         // for the player: "driving to the green flag"
    virtual void Keep(base::Table&) const {}                       // what it needs besides the person, the machine and the pace
    virtual std::vector<Line> Asks() const { return {}; }          // what they can be told while they are at it
    virtual void Told(int) {}                                      // one of those: its choice
    const Rig& With() const { return rig; }
    const int who; const uint32_t person; const Truck truck; double pace;
protected:
    Rig rig;
};
}
