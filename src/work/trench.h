// A hired worker digs out a trench along a line of grade sticks with one of the player's excavators. It stands over the line, digs what is before it down to
// the bottom a layer at a time, puts the dirt beside it, and backs up. So it never has to cross what is open.
#pragma once
#include "job.h"

namespace work {
struct Ditch {
    std::vector<Mark> line;
    double width = 0, below = 0;                                   // 0: as wide as the bucket. below: how far under the marks the bottom is
    int side = 1;                                                  // where the dirt goes: 1 left, -1 right, looking from the first stick to the last
};
// A stretch of the line without a sharp bend. Past its ends it goes straight on
struct Leg {
    std::vector<Mark> at; std::vector<double> s;
    double Long() const { return s.empty() ? 0 : s.back(); }
    Mark On(double s) const;
    double Yaw(double s) const;                                    // where the line leads there
    Mark Beside(double s, double left) const;
    double Away(double x, double z, double past) const;            // from the line, which is taken to be `past` longer at its far end
};
std::string Legs(const std::vector<Mark>& line, std::vector<Leg>* out);      // "": it can be dug, otherwise why not

class Digger : public Job {
public:
    enum Phase { LOOK, TUCK, GO, LINE, DIG, HELD, OVER };          // TUCK: the arm is taken in. GO: a longer drive. LINE: the last of it, onto the spot. HELD: the player sits in it
    Digger(int who, uint32_t person, Truck truck, Rig rig, double pace, Ditch ditch);
    const char* Kind() const override { return "trench"; }
    void Step(double dt, Yard& yard) override;
    void Stop(Yard& yard) override;
    bool Over() const override { return phase == OVER; }
    bool Busy() const override { return phase != OVER && phase != HELD; }
    std::string Doing() const override;
    void Keep(base::Table& t) const override;
    static std::unique_ptr<Job> Load(const base::Table& t, int who, uint32_t person, Truck truck, const Rig& rig, double pace);
    Phase phase = LOOK;
    bool done = false;                                             // of OVER: it is dug out
    double moved = 0;                                              // m3 out of the trench
    const Ditch& What() const { return ditch; }
private:
    enum Bit { PICK, REACH, DOWN, DRAG, CURL, UP, SWING, DROP };
    struct Plan { std::vector<Leg> legs; size_t leg = 0; double from = 0, drive = 0; int side = 1; };      // from: so much of the leg is dug
    struct Stand { double at = 0, yaw = 0, in = 0, out = 0; Mark spot; };       // at: along the leg. in, out: how near and how far it digs from there
    void End(Yard& yard, const std::string& say, bool good = false);
    std::string Make(Yard& yard, std::vector<Mark> line, int side, Plan* out) const;
    std::string Room(Yard& yard, const Plan& p, double from, Stand* out) const;      // where it stands to go on from there
    std::string Clear(Yard& yard, const Plan& p, const Stand& s, double from) const;
    bool Reach(double bottom, double top, double ground, double* in, double* out) const;
    bool Open(Yard& yard, const Leg& leg, double s) const;
    double DugTo(Yard& yard, const Leg& leg) const;
    double Left(Yard& yard, const Leg& leg, double s, double off) const;      // m still to dig there
    std::vector<road::Box> Holes(Yard& yard) const;
    bool Crosses(Yard& yard, double x, double z) const;
    bool Dump(Yard& yard, const road::Around& a, double over);
    void Next(Yard& yard);
    void Lines(double dt, Yard& yard, const road::Around& a);
    void Digs(double dt, Yard& yard, const road::Around& a);
    void Pick(Yard& yard, const road::Around& a);
    bool To(double dt, Yard& yard, Spot3 goal, double fast, bool swing);      // true: it is there
    void Hold(double dt, Yard& yard, const Joints& to, bool free);
    bool Danger(const road::Around& a) const;
    double Level(double s) const;
    void Begin(Bit b) { bit = b; clock = stall = 0; }
    const Leg& On() const { return plan.legs[plan.leg]; }

    double half = 1.9, front = 2.6, size = 1;                      // half the width it needs, and how far its tracks reach, with a little to spare. size: of its arm, 1 is a large one
    Ditch ditch; Plan plan; Stand stand; ArmNow now; road::Pilot pilot;
    double wide = 1, high = 1, tooth = 0; std::vector<double> offs;      // wide: of the trench. high: the middle of the house over the ground. offs: where the bucket goes, beside the line
    Spot3 set; bool fresh = true;                                  // where the arm is led just now
    Bit bit = PICK; double clock = 0, stall = 0, marks = 0, waited = 0, age = 0; bool person = false, blocked = false;
    std::vector<double> level; double first = 0, off = 0, s = 0, end = 0, lift = 0, planned = 0, was = -1; int stalls = 0, poor = 0, bites = 0, most_bites = 0, held = 0; double got = 0, hoped = 0; bool rough = false;
    Mark heap; double safe = 0; bool other = false;
    double hand = 1, wrong = 0, back = 0, last_yaw = 0, last_x = 1e9, last_z = 0, still = 0; int flips = 0, drives = 0; bool rolls = false, near_enough = false;
    double odd[4] = {}, aim = 0, flat = 0; Joints last; Levers sent; bool seen = false;      // aim: where the arm swings to. flat: how high it is led over everything, seen from the house
};
}
