#include "pilot.h"
#include "trail.h"

namespace road {
constexpr double PINNED = 45;                                      // s in one place, whatever it is doing there
constexpr int TRIES = 5;                                           // new ways one after the other, without getting on in between
Answer Think(const Question& q, Land land, const std::vector<Box>& boxes, const std::vector<Round>& rounds) {
    Answer a;
    std::vector<Box> all = boxes;
    all.insert(all.end(), q.also.begin(), q.also.end());
    const Ways w = Look(std::move(land), q.truck, all, rounds);
    if (q.what == Question::GATE) {
        const Good gets = [&](const Pose& p) {
            Goal g = q.goal;
            g.to += 5;                                             // as wide as it is taken in the end, below
            return !Find(w, q.truck, p, g, nullptr).empty();
        };
        a.ok = q.marked ? Near(w, q.truck, q.gate_x, q.gate_z, q.goal.x, q.goal.z, &a.gate, gets) : Gate(w, q.truck, q.goal.x, q.goal.z, &a.gate, gets);
        if (!a.ok) a.why = q.marked ? "no truck can get from the gate to the flag" : "no truck can get from the edge of the map to the flag";
        return a;
    }
    const char* why = "";
    a.route = Find(w, q.truck, q.from, q.goal, &why);
    for (const double wider : { 2., 5. }) {                        // as near as it can
        if (!a.route.empty()) break;
        Goal g = q.goal;
        g.to += wider;
        a.route = Find(w, q.truck, q.from, g, &why);
    }
    a.ok = !a.route.empty();
    if (!a.ok) a.why = why;
    return a;
}
void Pilot::Start(int id, const Truck& t, const Goal& g, double most) {
    who = id; truck = t; goal = g; fast = most; state = ASK; tries = 0; leads = asked = false; also.clear(); why.clear(); far_x = far_z = 1e9; stood = 0; pin_x = 1e9; pinned = 0;
}
Pilot::Now Pilot::Step(double dt, const State& s, const Around& a, Guide& guide, Input* out) {
    *out = { 0, 0, 1 };
    if (state == IDLE) return FAILED;
    if (s.up < .5) { state = IDLE; why = "the truck fell over"; return FAILED; }
    if (std::hypot(s.x - pin_x, s.z - pin_z) > 1) { pin_x = s.x; pin_z = s.z; pinned = 0; }
    else if ((pinned += dt) > PINNED) { pinned = 0; driver.Halt(); state = ASK; if (why.empty()) why = "it got stuck"; }
    if (state == ASK) {
        if (pinned < 10 && std::fabs(s.speed) > .3) return GOING;                 // it asks from where it stands
        if (std::hypot(s.x - far_x, s.z - far_z) > 25) { tries = 0; far_x = s.x; far_z = s.z; }      // it got on since: count anew
        if (++tries > TRIES) { state = IDLE; if (why.empty()) why = "it got stuck"; return FAILED; }
        Question q;
        q.truck = truck; q.from = { s.x, s.z, s.yaw, s.tow }; q.goal = goal; q.also = also;
        guide.Ask(who, q);
        leads = asked = false;
        state = ASKED;
        return GOING;
    }
    if (state == ASKED) {
        Answer r;
        if (!guide.Told(who, &r)) return GOING;
        if (!r.ok) {
            why = r.why;
            if (tries >= TRIES) { state = IDLE; return FAILED; }
            stood += dt;                                           // what is in the way may move on: ask again in a while
            state = ASK; also.clear();
            if (tries > 1) { state = BACK_OFF; driver.Halt(); }
            return GOING;
        }
        driver.Go(r.route, truck, fast);
        state = DRIVE; why.clear();
        return GOING;
    }
    if (state == BACK_OFF) {
        const Driver::Now n = driver.Step(dt, s, a, out);
        if (n == Driver::DRIVING || (n == Driver::WAITING && driver.waited < 5)) return GOING;
        *out = { 0, 0, 1 };
        state = ASK;
        return GOING;
    }
    if (asked) {
        Answer r;
        asked_for += dt;
        if (guide.Told(who, &r)) {
            asked = false; takes += (asked_for - takes) * .5;
            if (r.ok) { kept.insert(kept.end(), r.route.begin() + 1, r.route.end()); driver.Onto(std::move(kept), s); }      // else it goes on by the old one, and asks again at its end
        }
    } else if (leads && driver.Ahead(std::max(4., std::fabs(s.speed) * (1.5 * takes + .5) + 2), &kept)) {
        Question q;
        q.truck = truck; q.from = { kept.back().x, kept.back().z, kept.back().yaw, truck.trail.arm > 0 ? Swung(truck, s.tow, kept) : NAN }; q.goal = goal; q.also = also;
        guide.Ask(who, q);
        leads = false; asked = true; asked_for = 0;
    }
    const Driver::Now n = driver.Step(dt, s, a, out);
    if (n == Driver::THERE) {
        Goal g = goal;
        g.to += 6;                                                 // a way that ends a little short is still there
        if (g.beside) g.from = std::max(0., g.from - 1.5);
        if (Reached(g, truck, s.x, s.z, s.yaw, s.tow) || (g.edge && truck.trail.arm > 0)) { state = IDLE; return THERE; }
        state = ASK;
        return GOING;
    }
    if (n == Driver::DRIVING) { was_back = out->gas < 0 || (was_back && out->gas == 0); return GOING; }
    if (n == Driver::WAITING) return WAITING;
    if (n == Driver::NEW_ROUTE) {
        also.clear();
        if (driver.waits_for == Driver::PERSON && a.person) also.push_back({ a.px, a.pz, 0, { -.6f, .6f, -.6f, .6f } });
        if (driver.waits_for != Driver::NOTHING) why = driver.waits_for == Driver::PERSON ? "someone stands in the way" : "a machine stands in the way";
        state = ASK;
        return GOING;
    }
    // stuck: a few meters the other way, then look again. What held it is taken to be right before it
    const double sn = std::sin(s.yaw), cs = std::cos(s.yaw), way = was_back ? 1 : -1, end = was_back ? -truck.tail - .5 : truck.nose + .5;
    also.push_back({ s.x + sn * end, s.z + cs * end, s.yaw, { -1, 1, -.4f, .4f } });
    if (truck.trail.arm > 0) { why = "it got stuck"; state = ASK; return GOING; }      // nobody backs up with a trailer: another way forward, or none
    Route r;
    for (int i = 0; i <= 5; i++) r.push_back({ s.x + sn * way * i, s.z + cs * way * i, s.yaw, !was_back });
    why = "it got stuck";
    driver.Go(r, truck, 1.5);
    was_back = !was_back;
    state = BACK_OFF;
    return GOING;
}
}
