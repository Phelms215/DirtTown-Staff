// One delivery, from the edge of the map to the flag and back. The order itself is paid for and kept by whoever took it (Economy, or our own test
// order). Here it is only carried, and of each part of it exactly one thing happens: it is put down at the flag, or it is given back.
#pragma once
#include "../road/pilot.h"
#include "rigs.h"

namespace work {
struct Order {
    uint32_t id = 0;
    std::string item, title;                                       // item: of loose material, the game's name for the material
    Sort sort = GOODS;
    double left = 1;                                               // m3 still to come, for loose material
    double at[2] = {};                                             // where it is to go
};
// Goods that were ordered together come together. Which of those that wait go along with the first one, itself among them: as much as one truck takes
struct Lot { double tons, x, z; bool alone; };                     // alone: a trailer, or another thing that fills a truck
constexpr size_t MOST_ON = 16;                                     // things on one truck, however light
std::vector<size_t> Together(const std::vector<Lot>& waits, double tons);
using Truck = uint64_t;                                            // which machine. 0: none

// What a delivery asks of the game. test/trip.cpp has one that is made up
struct Yard : road::Guide {
    virtual bool Free(const Rig& rig, const road::Pose& at) = 0;      // nothing stands where it would come in
    virtual Truck Make(const Rig& rig, const road::Pose& at, std::string* why) = 0;
    virtual bool Take(Truck t) = 0;                                // off the map, with what is still in it. false: not now
    virtual bool There(Truck t) = 0;
    virtual bool Look(Truck t, road::State* s) = 0;
    virtual bool Taken(Truck t) = 0;                               // someone sits in it
    virtual road::Around Around(Truck t) = 0;
    virtual void Drive(Truck t, const Rig& rig, const road::Input& in) = 0;
    virtual void Tip(Truck t, const Rig& rig, float up, float gate) = 0;      // -1 to 1, held as long as it is asked for
    virtual double Load(Truck t) = 0;                              // m3 in its bed. Below 0: it has none
    virtual bool Fill(Truck t, const std::string& material, double m3) = 0;      // in place of what is in it
    virtual double Eye(Truck t) = 0;                               // m from the player to it
    // the order. Each returns whether it was done, and nothing is put down or given back when it returns false
    virtual bool Drop(const Order& o, double x, double z, double yaw) = 0;
    virtual void Delivered(const Order& o, double m3) = 0;         // so much of it was tipped out of the bed
    virtual void GiveBack(const Order& o) = 0;                     // what is left of it comes without a truck
    virtual Truck Bring(const Order& o, const road::Pose& at, Rig* rig) = 0;      // a machine that was ordered, put down at the edge of the map: from then on it is delivered. 0: it was not
    virtual void Say(const std::string& text) = 0;
};

// Emptying a bed on the spot, the same for deliveries and for hired drivers
class Tipper {
public:
    enum Now { TIPPING, EMPTY, WONT };                             // WONT: nothing comes out
    void Start(double had);
    // *gone: m3 that came out since the last call. It ends with the bed down
    Now Step(double dt, Truck t, const Rig& rig, const road::State& s, const road::Around& a, Yard& yard, double* gone);
private:
    double had = 0, left = 0, low = 0, clock = 0, quiet = 0, crept = 0, down = 0; float up = 1; bool flowed = false, turned = false; int rounds = 0;
};

class Trip {
public:
    enum Phase { WAIT, GATE, COMING, TIP, LEAVING, WAIT_GONE, OVER };
    Trip(int who, Order order, Rig rig, double wait);
    void Mark(bool marked, double x, double z) { gate_marked = marked; gate_x = x; gate_z = z; }
    void Step(double dt, Yard& yard);
    void Add(Order o) { more.push_back(std::move(o)); }            // before it starts: more goods on the same truck, for the same place
    void Cancel(Yard& yard);                                       // the player called it off: what is left is given back, and the truck leaves
    bool Cancel(Yard& yard, uint32_t id);                          // one order of it. false: it does not carry that one
    const Order& What() const { return order; }
    const std::vector<Order>& More() const { return more; }        // what else is on it. One after the other becomes What()
    std::string Title() const;                                     // "Cement and 4 more"
    const Rig& With() const { return rig; }
    const road::Pose* Gate() const { return known ? &gate : nullptr; }
    Phase phase = WAIT;
    Truck truck = 0;
    double carries = 0;                                            // m3 in the bed that belong to the order; for goods 1 while they are on it
    bool settled = false;                                          // nothing of the order is left to do
    std::string Doing() const;                                     // for the player
    road::Pilot pilot;
    const int who;
private:
    void Settle(Yard& yard, const std::string& why);               // gives back what is left
    void Leave(Yard& yard);
    void End(Yard& yard);
    road::Goal Goal() const;
    void NextOne();
    Order order; std::vector<Order> more; Rig rig; int brought = 0; std::string first;
    double wait = 0, clock = 0, gone_all = 0; int fills = 0;
    bool gate_marked = false, asked = false, known = false, own = false, waits = false; int tries = 0; double gate_x = 0, gate_z = 0;      // known: where it comes in. own: it is a machine that was ordered, and stays
    road::Pose gate;
    Tipper tipper;
};
}
