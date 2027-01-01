// One who drives to a place and copes with what happens on the way: asks for a new way round, backs off when stuck, waits for people, and gives up
// in the end. Finding a way takes a while, so it is asked for and answered later.
#pragma once
#include "drive.h"
#include <string>

namespace road {
struct Question {
    enum What { ROUTE, GATE } what = ROUTE;                        // GATE: where a truck to `goal` comes onto the map
    Truck truck; Pose from; Goal goal;
    bool marked = false; double gate_x = 0, gate_z = 0;            // the player marked where trucks come in
    std::vector<Box> also;                                         // things in the way that are not seen as such otherwise
};
struct Answer { bool ok = false; Route route; Pose gate; std::string why; };
struct Guide {                                                     // who answers. One question at a time for each `who`
    virtual ~Guide() = default;
    virtual void Ask(int who, const Question& q) = 0;
    virtual bool Told(int who, Answer* a) = 0;                     // false: not yet
};
Answer Think(const Question& q, Land land, const std::vector<Box>& boxes, const std::vector<Round>& rounds);      // the answer itself; it may run anywhere

class Pilot {
public:
    enum Now { GOING, WAITING, THERE, FAILED };
    void Start(int who, const Truck& truck, const Goal& goal, double fast);
    void Lead(const Goal& to) { goal = to; leads = true; }         // the goal moved on: a new way is looked for while it drives on by the old one
    void Stop() { state = IDLE; }
    Now Step(double dt, const State& s, const Around& a, Guide& guide, Input* out);
    std::string why;                                               // of FAILED, for the player
    bool thinking() const { return state == ASKED; }
    Driver driver;
private:
    enum { IDLE, ASK, ASKED, DRIVE, BACK_OFF } state = IDLE;
    int who = 0, tries = 0;
    Truck truck; Goal goal; double fast = 5, far_x = 0, far_z = 0, stood = 0;
    bool leads = false, asked = false; Route kept; double takes = 1, asked_for = 0;      // kept: what it drives of the old way until the new one begins. takes: s for an answer
    bool was_back = false; std::vector<Box> also;
    double pin_x = 1e9, pin_z = 0, pinned = 0;                     // since when it has not got anywhere
};
}
