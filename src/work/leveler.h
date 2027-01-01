// A hired worker with a dozer: looks at the ground, picks the pass that helps most, drives to where it starts, pushes, backs up, and looks again, until the
// ground is where the sticks want it. It asks the game for everything, so test/grade.cpp can try it on made-up ground.
#pragma once
#include "grade.h"
#include "job.h"

namespace grade {
struct Ground : Source {                                           // what it asks of the game besides what every driver asks
    virtual bool Read(int area, Marks* out) = 0;                   // the sticks of that group as they stand now. false: there are none
    virtual bool Blade(work::Truck t, Edge* out) = 0;
    virtual bool Hold(work::Truck t, int area, double over) = 0;   // the edge is to be held so far over the mark: asked for in every tick. UP: as high as it goes. false: the game does not
    virtual void Turn(work::Truck t, float lever) = 0;             // the blade to one side, to straighten it
    virtual void LetGo(work::Truck t) = 0;                         // the blade is the player's again, as it was before
    virtual std::vector<road::Round> Rounds() = 0;                 // trees and rocks
};
constexpr double UP = 1e3;

class Leveler : public work::Job {
public:
    enum Phase { LOOK, ASIDE, DRIVE, LINE_UP, PUSH, BACK, HELD, DONE, STOPPED };      // ASIDE: to where it has room to turn. HELD: the player drives the dozer. DONE: it is on grade
    Leveler(int who, uint32_t person, work::Truck truck, work::Rig rig, double pace, int area, Ground& ground, double wide = 0);      // wide: m of a road, 0: as the game draws it
    const char* Kind() const override { return "grade"; }
    void Step(double dt, work::Yard& yard) override;
    void Stop(work::Yard& yard) override;
    bool Over() const override { return phase == DONE || phase == STOPPED; }
    bool Busy() const override { return !Over() && phase != HELD; }
    std::string Doing() const override;
    void Keep(base::Table& t) const override;
    // which group of sticks was kept: the one with a stick where its first one stood. -1: it is gone
    static int Kept(const base::Table& t, Ground& ground);
    static double Wide(const base::Table& t) { const double w = t.Number("width"); return w >= 1 && w <= 30 ? w : 0; }      // and the road's width
    const int area; const double broad;
    Phase phase = LOOK;
    std::string why;                                               // of DONE and STOPPED, one sentence
    int passes = 0; Sum now;
    const Marks& On() const { return marks; }
    const Pass& At() const { return pass; }
private:
    void Begin(Phase p);
    void Rest(work::Yard& yard);                                   // stands, and lets go of the blade
    void End(Phase p, const std::string& say, work::Yard& yard);
    void Judge(work::Yard& yard);                                  // the ground was looked at: is it done, does it still get on?
    void Again();
    void Skip(work::Yard& yard, const std::string& say);           // it did not get to where the pass starts: another one. say: when that is so again and again
    bool Blocked(const road::State& s, const road::Around& a, int way, bool* person_) const;      // way: 1 ahead, -1 back, 0 turning on the spot
    bool FreeTo(const road::State& s, double x, double z, double yaw) const;
    bool Head(double dt, const road::State& s, double yaw, road::Input* in);      // turns on the spot. true: it points there
    void Move(double dt, const road::State& s, double speed, double yaw, road::Input* in);
    double Along(const Edge& e, double* rest, double* off, double* to_x, double* to_z);      // where the blade is on its pass, and how far over the mark it is held there
    bool Plan(work::Yard& yard, const road::State& s);             // a little of looking and planning. true: both are finished
    Ground& ground; road::Pilot pilot; Marks marks; Plot plot; Planner planner; Tool tool; Pass pass;
    enum { LOOKING, PLANNING, READY } plan = LOOKING;
    double clock = 0, blocked = 0, slow = 0, gas = 0, ease = 0, trim = 0, brisk = 1, lead = 0, sign = 1, wrong = 0, last_yaw = 0, rate = 0, checked = 0, best_off = 1e18, last_off = 0, angle_sign = 1, angle_was = 0, angle_clock = 0, no_hold = 0;
    size_t at = 0; int idle = 0, lost = 0, misses = 0;             // idle: passes one after the other that did not help. lost: starts it did not get to
    bool started = false, waits = false, waits_person = false, by_pilot = false, straight = false, down = false, seen_yaw = false, again_all = false, pushed = false, aside = false; Point aside_at; double aside_yaw = 0;
};
}
