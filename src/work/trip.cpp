#include "trip.h"
#include <algorithm>
#include <cstdio>

namespace work {
constexpr int TRIES = 8;                                           // s, for what is refused at first
constexpr double STILL = 60, LONGEST = 720, GOES = 20;             // s in one place; s for the way there or back; s at the end with the player close by. Then a truck is taken away
static std::string M3(double v) { char s[32]; snprintf(s, sizeof s, v < 10 ? "%.1f m3" : "%.0f m3", v); return s; }

// ---- emptying a bed. Once the bed is up the game turns the load into rock that rolls, and counts it as in the bed no longer, long before it is out of it.
// What is really left shows when the bed is down again and the rest has settled: that is what counts
constexpr double SLIDES = 9;                                       // s with the bed up after it let go of the load
constexpr double DOWN = 14;                                        // s from all the way up to all the way down
constexpr int ROUNDS = 4;
void Tipper::Start(double m3) { had = left = low = m3; clock = quiet = crept = down = 0; up = 1; flowed = turned = false; rounds = 0; }
Tipper::Now Tipper::Step(double dt, Truck t, const Rig& rig, const road::State& s, const road::Around& a, Yard& yard, double* gone) {
    *gone = 0;
    const double now = std::max(0., yard.Load(t));
    clock += dt; quiet += dt; crept += std::fabs(s.speed) * dt;
    road::Input in{ 0, 0, 1 };
    if (down > 0) {                                                // down, standing still, and look what is left
        yard.Drive(t, rig, in);
        yard.Tip(t, rig, -up, -up);
        if (std::fabs(now - low) > .02) { low = now; quiet = 0; }
        if ((down += dt) < DOWN || (quiet < 1.5 && down < DOWN + 10)) return TIPPING;
        down = 0;
        const double out = left - now;
        if (out > 0) { *gone = out; left = now; }
        if (now < std::max(.3, had * .04)) return EMPTY;
        if (++rounds >= ROUNDS || out < .3) return now < had * .5 ? EMPTY : WONT;
        clock = quiet = crept = 0; low = now; flowed = false;
        return TIPPING;
    }
    if (now < low - .02) { low = now; quiet = 0; flowed = true; }
    if ((flowed && quiet > SLIDES) || clock > 60) { down = dt; quiet = 0; low = now; yard.Drive(t, rig, in); return TIPPING; }
    if (!flowed && quiet > 18) {                                   // perhaps the lever goes the other way
        if (turned) { yard.Drive(t, rig, in); return WONT; }
        turned = true; up = -up; quiet = 0;
    }
    // a heap under the tail stops it: a little forward, as far as there is room
    bool room = true;
    for (const road::Box& b : a.boxes) if (road::Away(b, s.x + std::sin(s.yaw) * (rig.truck.nose + 1), s.z + std::cos(s.yaw) * (rig.truck.nose + 1)) < rig.truck.half + .5) room = false;
    if (a.person && std::hypot(a.px - s.x - std::sin(s.yaw) * rig.truck.nose, a.pz - s.z - std::cos(s.yaw) * rig.truck.nose) < 4) room = false;
    if (flowed && quiet > 3 && crept < 5 && room) in = { s.speed < .5 ? .35f : 0.f, 0, s.speed > .8 ? .5f : 0.f };
    yard.Drive(t, rig, in);
    yard.Tip(t, rig, up, up);
    return TIPPING;
}

// ---- the delivery
std::vector<size_t> Together(const std::vector<Lot>& waits) {
    std::vector<size_t> on;
    if (waits.empty()) return on;
    on.push_back(0);
    for (size_t i = 1; !waits[0].alone && i < waits.size(); i++) if (const Lot& w = waits[i]; !w.alone && std::hypot(w.x - waits[0].x, w.z - waits[0].z) <= 15) on.push_back(i);
    return on;
}
static std::string And(const std::string& title, size_t more) { return more ? title + " and " + std::to_string(more) + " more" : title; }
std::string Trip::Title() const { return And(order.title, more.size()); }
void Trip::NextOne() { order = std::move(more.front()); more.erase(more.begin()); tries = 1; clock = 0; }
bool Trip::Cancel(Yard& yard, uint32_t id) {
    const auto i = std::find_if(more.begin(), more.end(), [&](const Order& o) { return o.id == id; });
    if (i != more.end()) { const Order o = *i; more.erase(i); yard.GiveBack(o); return true; }
    if (order.id != id) return false;
    if (more.empty()) { Cancel(yard); return true; }
    const Order o = order;
    NextOne();
    yard.GiveBack(o);
    return true;
}
Trip::Trip(int id, Order o, Rig r, double seconds) : who(id), order(std::move(o)), rig(std::move(r)), wait(seconds) {}
road::Goal Trip::Goal() const {
    if (order.sort == LOOSE) return { order.at[0], order.at[1], 0, 1.8, true };
    if (order.sort == MACHINE) return { order.at[0], order.at[1], 0, 3, false };
    if (rig.semi) { road::Goal g{ order.at[0], order.at[1], rig.size + .8, rig.size + 7, false }; g.beside = true; return g; }      // it pulls up alongside, with room for the machine between
    return { order.at[0], order.at[1], rig.truck.half + 3, rig.truck.half + 7, false };      // beside the flag: the goods go down at it
}
std::string Trip::Doing() const {
    const std::string stop = pilot.driver.waits_for == road::Driver::PERSON ? ". It waits for you to step aside" : ". Something is in its way";
    switch (phase) {
        case WAIT: return "on its way to the map";
        case GATE: return "about to come in";
        case COMING: return "coming to the flag" + (waits ? stop : "");
        case TIP: return order.sort == GOODS ? "unloading" : "tipping";
        case LEAVING: case WAIT_GONE: return "leaving" + (waits ? stop : "");
        default: return "done";
    }
}
void Trip::Settle(Yard& yard, const std::string& why) {
    if (settled) return;
    settled = true;
    if (carries > 0 && order.sort == LOOSE && truck && yard.There(truck)) yard.Fill(truck, order.item, 0);      // or it would be there twice
    carries = 0;
    if (!why.empty()) yard.Say(Title() + ": " + why + (more.empty() ? ". It is" : ". They are") + " set down without the truck");
    yard.GiveBack(order);
    for (const Order& o : more) yard.GiveBack(o);
    more.clear();
}
void Trip::End(Yard& yard) { (void)yard; phase = OVER; truck = 0; pilot.Stop(); }
void Trip::Without(Yard& yard, const std::string& why) { yard.Say(order.title + " comes without a lowboy: " + why); again = true; End(yard); }
bool Trip::Late(double dt, const road::State& s) {
    under_way += dt;
    if (std::hypot(s.x - at_x, s.z - at_z) > 8) { at_x = s.x; at_z = s.z; still = 0; }
    return (still += dt) > STILL || under_way > LONGEST;
}
void Trip::Leave(Yard& yard) {
    clock = 0; waits = false; still = under_way = 0;
    if (own || !truck) { End(yard); return; }
    phase = LEAVING; asked = false;
}
void Trip::Cancel(Yard& yard) {
    if (phase == OVER || phase == LEAVING || phase == WAIT_GONE) return;
    Settle(yard, "called off");
    Leave(yard);
}
void Trip::Step(double dt, Yard& yard) {
    if (phase == OVER) return;
    clock += dt;
    if (phase == WAIT) {
        if (clock < wait) return;
        phase = GATE; asked = false; clock = 0;
    }
    if (phase == GATE) {
        if (!asked) {
            road::Question q;
            q.what = road::Question::GATE; q.truck = rig.truck; q.goal = Goal(); q.marked = gate_marked; q.gate_x = gate_x; q.gate_z = gate_z;
            yard.Ask(who, q); asked = true;
            return;
        }
        road::Answer a;
        if (!known) {
            if (!yard.Told(who, &a)) return;
            if (!a.ok) { if (rig.semi) { Without(yard, a.why); return; } Settle(yard, a.why); End(yard); return; }
            gate = a.gate; known = true; clock = 0; tries = 0;
        }
        if (!yard.Free(rig, gate)) { if (clock > 120) { if (rig.semi) { Without(yard, "something stands where trucks come in"); return; } Settle(yard, "something stands where trucks come in"); End(yard); } return; }
        if (order.sort == MACHINE) {                               // it comes on its own wheels, with the dealer's driver
            if (clock < tries) return;                             // once a second: what refuses it may be over in a moment
            truck = yard.Bring(order, gate, &rig);
            if (!truck) { if (++tries > TRIES) { Settle(yard, "it could not be brought to the edge of the map"); End(yard); } return; }
            settled = own = true;
        } else {
            std::string why;
            truck = yard.Make(rig, gate, &why);
            if (!truck && rig.semi) { Without(yard, why.empty() ? "no truck could come" : why); return; }
            if (!truck) { Settle(yard, why.empty() ? "no truck could come" : why); End(yard); return; }
        }
        fills = 0; carries = 0; clock = 0; asked = false; phase = COMING;
        pilot.driver.feel = {};
        pilot.Stop();
        if (order.sort == GOODS) carries = 1;
        return;
    }
    road::State s;
    if (!yard.There(truck) || !yard.Look(truck, &s)) {             // sold, sent back, or lost: what was on it still comes
        if (!settled) Settle(yard, "its truck is gone");
        truck = 0; End(yard);
        return;
    }
    if (yard.Taken(truck)) { pilot.Stop(); clock = 0; asked = false; waits = false; still = under_way = 0; return; }      // the player drives it. It goes on when they get out
    const road::Around around = yard.Around(truck);
    road::Input in{ 0, 0, 1 };
    if (rig.semi && phase != WAIT_GONE) {
        const int h = yard.Hitched(truck);
        if (h < 0) {                                               // it does not take its trailer: both go at once, and the order comes in another way. Or it lost it on the road: that ends as any truck that gets no further
            if (!settled && !hitched) { const Truck t = truck; if (!yard.Take(t) && clock < 20) { yard.Drive(t, rig, in); return; } Without(yard, "the truck did not take its trailer"); return; }
            if (!settled) Settle(yard, "the truck lost its trailer");
            pilot.Stop(); phase = WAIT_GONE; clock = 0; waits = false; yard.Drive(truck, rig, in); return;
        }
        if (!h) { clock = 0; yard.Drive(truck, rig, in); return; }
        hitched = true;
    }

    if ((phase == COMING || phase == LEAVING) && Late(dt, s)) {    // nobody waits for ever: what is still on it is set down without it, and it goes from where it stands
        const std::string why = waits ? pilot.driver.waits_for == road::Driver::PERSON ? "someone stood in its way" : "something stands in its way" : pilot.why.empty() ? "it got stuck" : pilot.why;
        yard.Drive(truck, rig, in);
        pilot.Stop(); waits = false; clock = 0;
        if (own) { char far[32]; snprintf(far, sizeof far, "%.0f m", std::hypot(s.x - order.at[0], s.z - order.at[1])); yard.Say(order.title + " stands " + far + " from the flag: " + why); End(yard); return; }
        if (!settled) Settle(yard, why);
        phase = WAIT_GONE; ask = 0;
        return;
    }
    if (phase == COMING) {
        if (order.sort == LOOSE && carries <= 0) {                 // it stands at the gate, empty
            if (clock < 1.5) { yard.Drive(truck, rig, in); return; }      // until it stands on its wheels
            const double m3 = order.left / std::max(1., std::ceil(order.left / rig.holds - .05));      // loads of the same size
            if (!yard.Fill(truck, order.item, m3)) { Settle(yard, "its truck could not be loaded"); Leave(yard); return; }
            carries = m3; fills++; clock = 0; asked = false;
        }
        if (!asked) { if (clock < 1.5) { yard.Drive(truck, rig, in); return; } asked = true; pilot.Start(who, rig.truck, Goal(), rig.truck.fast * (carries > 0 ? .85 : 1)); }
        const road::Pilot::Now n = pilot.Step(dt, s, around, yard, &in);
        yard.Drive(truck, rig, in);
        waits = n == road::Pilot::WAITING;
        if (n == road::Pilot::THERE) {
            clock = 0; waits = false;
            if (own) { yard.Say(order.title + " is here"); End(yard); return; }
            if (order.sort == LOOSE) { tipper.Start(std::max(0., yard.Load(truck))); phase = TIP; return; }
            tries = 0; phase = TIP;
        } else if (n == road::Pilot::FAILED) {
            if (own) { char far[32]; snprintf(far, sizeof far, "%.0f m", std::hypot(s.x - order.at[0], s.z - order.at[1])); yard.Say(order.title + " stands " + far + " from the flag: " + pilot.why); yard.Drive(truck, rig, { 0, 0, 1 }); End(yard); return; }
            Settle(yard, pilot.why);
            Leave(yard);
        }
        return;
    }
    if (phase == TIP && order.sort == GOODS) {                     // set down at the flag
        yard.Drive(truck, rig, in);
        if (clock < tries) return;
        const bool down = yard.Drop(order, order.at[0], order.at[1], s.yaw);
        if (!down && ++tries <= TRIES) return;
        if (down && !brought++) first = order.title;
        if (!more.empty()) {                                       // the next thing, a second later
            if (!down) { yard.Say(order.title + ": there was no room at the flag. It is set down without the truck"); yard.GiveBack(order); }
            NextOne();
            return;
        }
        if (down) { settled = true; carries = 0; } else Settle(yard, "there was no room at the flag");
        if (brought) yard.Say(And(first, (size_t)brought - 1) + " delivered");
        Leave(yard);
        return;
    }
    if (phase == TIP) {
        double gone = 0;
        const double before = carries;
        const Tipper::Now n = tipper.Step(dt, truck, rig, s, around, yard, &gone);
        if (gone > 0) {                                            // the same part of the order as of the bed: what lies loose takes up a little more room
            const double part = std::min(order.left, std::min(1., gone / (gone + std::max(0., yard.Load(truck)))) * before);
            yard.Delivered(order, part);
            gone_all += part;
            order.left -= part; carries = before - part;
        }
        if (n == Tipper::TIPPING) return;
        clock = 0;
        if (n == Tipper::WONT) { Settle(yard, "the load does not come out of the bed"); Leave(yard); return; }
        if (carries > 0) { yard.Fill(truck, order.item, 0); carries = 0; }      // what stuck to the bed is still to come
        if (order.left > std::max(.5, rig.holds * .15)) {          // for less than that no truck comes again
            if (fills > 60 || (fills > 2 && gone_all < rig.holds * .5 * fills)) { Settle(yard, "too little comes out of the bed"); Leave(yard); return; }
            phase = LEAVING; asked = false; still = under_way = 0;
            yard.Say(order.title + ": " + M3(order.left) + " still to come");
            return;
        }
        if (order.left > .001) Settle(yard, "");                   // crumbs
        settled = true;
        yard.Say(order.title + " delivered");
        Leave(yard);
        return;
    }
    if (phase == LEAVING) {
        if (!asked) { asked = true; road::Goal out{ gate.x, gate.z, 0, 5, false }; out.edge = rig.semi != nullptr; pilot.Start(who, rig.truck, out, rig.truck.fast); }
        const road::Pilot::Now n = pilot.Step(dt, s, around, yard, &in);
        yard.Drive(truck, rig, in);
        waits = n == road::Pilot::WAITING;
        if (n == road::Pilot::GOING || n == road::Pilot::WAITING) return;
        clock = 0; waits = false;
        if (!settled && n == road::Pilot::THERE) { phase = COMING; carries = 0; asked = false; still = under_way = 0; return; }      // the next load
        if (!settled) Settle(yard, pilot.why);
        phase = WAIT_GONE;
        return;
    }
    // it stands at the edge, or somewhere it does not get away from: it goes when nobody is close, or after a while all the same
    yard.Drive(truck, rig, in);
    if (((clock > 2 && yard.Eye(truck) > 12) || clock > GOES) && (ask -= dt) <= 0) { ask = .5; if (yard.Take(truck)) { truck = 0; End(yard); } }
}
}
