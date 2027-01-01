#include "errand.h"
#include <algorithm>

namespace work {
static constexpr const char* WORDS[] = { "go", "deliver", "follow" };
Errand::Errand(int id, uint32_t p, Truck t, Rig r, double share, What w, Place to) : Job(id, p, t, std::move(r), share), phase(w == FOLLOW ? STAND : DRIVE), what(w), place(std::move(to)) {}
void Errand::End(Yard& yard, const std::string& say) {
    if (yard.There(truck) && !yard.Taken(truck)) yard.Drive(truck, rig, { 0, 0, 1 });
    pilot.Stop(); phase = OVER;
    if (!say.empty()) yard.Say(rig.title + say);
}
void Errand::Stop(Yard& yard) { if (phase != OVER) End(yard, ""); }
std::string Errand::Doing() const {
    const std::string stop = !waits ? "" : pilot.driver.waits_for == road::Driver::PERSON ? ", waits for you to step aside" : ", something is in the way";
    switch (phase) {
        case DRIVE: return (what == FOLLOW ? "follows you" : what == DELIVER ? "bringing its load to " + place.name : "driving to " + place.name) + stop;
        case TIP: return "tipping";
        case PARK: return "parking";
        case STAND: return "follows you, and waits while you stand";
        case LOST: return "finds no way to you, and waits";
        case HELD: return "you have it";
        default: return "stopped";
    }
}
void Errand::Step(double dt, Yard& yard) {
    if (phase == OVER) return;
    road::State s;
    if (!yard.There(truck) || !yard.Look(truck, &s)) { End(yard, " is gone"); return; }
    if (yard.Taken(truck)) {
        if (what == FOLLOW) { End(yard, ": you have it now. Your worker is free again"); return; }
        phase = HELD; pilot.Stop();
        return;
    }
    if (phase == HELD) { phase = DRIVE; started = false; }
    clock += dt;
    const road::Around a = yard.Around(truck);
    if (what == FOLLOW) { Follow(dt, yard, s, a); return; }
    road::Input in{ 0, 0, 1 };
    const double have = std::max(0., yard.Load(truck));
    const bool tips = what == DELIVER && rig.holds > 0 && have > .05;
    if (phase == TIP) {
        double gone = 0;
        const Tipper::Now n = tipper.Step(dt, truck, rig, s, a, yard, &gone);
        if (n == Tipper::WONT) End(yard, ": the load does not come out of the bed");
        else if (n == Tipper::EMPTY) End(yard, ": the load is tipped at " + place.name);
        return;
    }
    if (phase == PARK) {
        yard.Drive(truck, rig, in);
        if (clock > 1.5) End(yard, " is at " + place.name + (what == DELIVER ? ". What is on it stays on it, for you to unload" : ""));
        return;
    }
    if (!started) {                                                // what hangs on it goes along, and is taken into account
        rig.truck.trail = {}; yard.Trailer(truck, rig, &rig.truck.trail);
        if (tips && rig.truck.trail.arm > 0) { End(yard, " cannot tip with a trailer behind it. Unhitch it, and send them again"); return; }
    }
    if (!started) { started = true; pilot.Start(who, rig.truck, { place.x, place.z, tips ? 0 : place.from, place.to, tips }, rig.truck.fast * pace); }
    const road::Pilot::Now n = pilot.Step(dt, s, a, yard, &in);
    yard.Drive(truck, rig, in);
    waits = n == road::Pilot::WAITING;
    if (n == road::Pilot::THERE) { clock = 0; if (tips) { tipper.Start(have); phase = TIP; } else phase = PARK; }
    else if (n == road::Pilot::FAILED) { if (++failed >= 2 || rig.truck.trail.arm > 0) End(yard, ": " + pilot.why + ". It stays where it is"); else started = false; }
}
void Errand::Follow(double dt, Yard& yard, const road::State& s, const road::Around& a) {
    road::Input in{ 0, 0, 1 };
    Yard::Player p;
    if (!yard.Where(&p)) { yard.Drive(truck, rig, in); return; }
    const double step = last_x > 1e8 ? 0 : std::hypot(p.x - last_x, p.z - last_z) / dt;
    speed += ((step > 60 ? 0 : step) - speed) * std::min(1., dt / .5);      // farther than that in a moment: they were set down elsewhere
    last_x = p.x; last_z = p.z; since += dt;
    const double off = std::max(10., rig.truck.nose + (p.foot ? 5 : 9)) + .8 * std::min(speed, 12.), d = std::hypot(p.x - s.x, p.z - s.z);
    const double most = std::min(rig.truck.fast * pace, std::max(1.2, speed + .35 * (d - off)));
    const road::Goal goal{ p.x, p.z, off - 2, off + 1, false };
    const auto go = [&] { rig.truck.trail = {}; yard.Trailer(truck, rig, &rig.truck.trail); aim_x = p.x; aim_z = p.z; since = 0; from_x = s.x; from_z = s.z; phase = DRIVE; pilot.Start(who, rig.truck, goal, most); };
    waits = false;
    if (phase == STAND && d > off + 4 && std::hypot(p.x - rest_x, p.z - rest_z) > 3) go();
    else if (phase == LOST && (std::hypot(p.x - rest_x, p.z - rest_z) > 8 || since > 20)) go();
    if (phase != DRIVE) { yard.Drive(truck, rig, in); return; }
    if (d <= off) { pilot.Stop(); phase = STAND; rest_x = 1e9; yard.Drive(truck, rig, in); return; }
    if (since > 1 && std::hypot(p.x - aim_x, p.z - aim_z) > std::max(2.5, .2 * d)) { aim_x = p.x; aim_z = p.z; since = 0; pilot.Lead(goal); }
    pilot.driver.Most(most);
    if (std::hypot(s.x - from_x, s.z - from_z) > 8) told = false;  // it got on since: the next time is news again
    const road::Pilot::Now n = pilot.Step(dt, s, a, yard, &in);
    yard.Drive(truck, rig, in);
    waits = n == road::Pilot::WAITING;
    if (n == road::Pilot::THERE) { phase = STAND; rest_x = p.x; rest_z = p.z; }
    else if (n == road::Pilot::FAILED) {
        phase = LOST; rest_x = p.x; rest_z = p.z; since = 0;
        if (!told) yard.Say(rig.title + " finds no way to you, and waits where it is: " + pilot.why);
        told = true;
    }
}
void Errand::Keep(base::Table& t) const { t.Set("what", WORDS[what]).Set("to", base::Array{ place.x, place.z }).Set("near", base::Array{ place.from, place.to }).Set("place", place.name); }
std::unique_ptr<Job> Errand::Load(const base::Table& t, int id, uint32_t p, Truck m, const Rig& r, double share) {
    const auto to = t.Numbers("to"), by = t.Numbers("near");
    for (int w = GO; w <= FOLLOW; w++) if (t.Text("what") == WORDS[w] && to.size() == 2 && by.size() == 2)
        return std::make_unique<Errand>(id, p, m, r, share, (What)w, Place{ to[0], to[1], std::clamp(by[0], 0., 30.), std::clamp(by[1], 1., 40.), t.Text("place", "the place you marked") });
    return nullptr;
}
}
