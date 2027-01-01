#include "leveler.h"
#include <algorithm>
#include <cstdio>

namespace grade {
constexpr int CELLS = 1500, TRIES = 25000;                         // looked at and planned in one tick
constexpr double CREEP = 1.5, BACKS = 2.2, GOES = 2.6;             // m/s: pushing, backing up, driving round on the site
constexpr int NO_GAIN = 12, GIVE_UP = 6;
static std::string Amount(double m3) { char s[32]; snprintf(s, sizeof s, m3 < 10 ? "%.1f" : "%.0f", m3); return s; }

Leveler::Leveler(int id, uint32_t p, work::Truck t, work::Rig r, double share, int which, Ground& g, double w) : Job(id, p, t, std::move(r), share), area(which), broad(w), ground(g) {
    tool.half = rig.truck.half; tool.tail = rig.truck.tail; tool.lead = rig.truck.nose;
}
void Leveler::Begin(Phase p) { phase = p; clock = blocked = slow = 0; gas = 0; started = waits = down = false; if (p == PUSH) { aside = false; ease = trim = 0; at = 0; } }
void Leveler::Again() { plot.Look(); plan = LOOKING; aside = false; Begin(LOOK); }
void Leveler::Rest(work::Yard& yard) {
    if (yard.There(truck)) { ground.LetGo(truck); if (!yard.Taken(truck)) yard.Drive(truck, rig, { 0, 0, 1 }); }
    pilot.Stop();
}
void Leveler::End(Phase p, const std::string& say, work::Yard& yard) { Rest(yard); phase = p; why = say; yard.Say(rig.title + ": " + say); }
void Leveler::Stop(work::Yard& yard) { if (!Over()) { Rest(yard); phase = STOPPED; why = "stopped"; } }
void Leveler::Skip(work::Yard& yard, const std::string& say) {
    planner.Avoid(pass); misses = 0;
    if (++lost >= GIVE_UP) End(STOPPED, say, yard); else Again();
}
std::string Leveler::Doing() const {
    std::string more = !waits ? "" : waits_person ? ", waits for you to step aside" : ", something is in the way";
    char left[64] = ""; if (now.area > 0) snprintf(left, sizeof left, ". %.0f%% is on grade", std::floor(now.good * 100));
    more += left;
    switch (phase) {
        case LOOK: return "looks at the ground" + more;
        case ASIDE: case DRIVE: case LINE_UP: return "drives to the next pass" + more;
        case PUSH: return "pushes dirt" + more;
        case BACK: return "backs up" + more;
        case HELD: return "you have it";
        default: return why;
    }
}
void Leveler::Keep(base::Table& t) const { t.Set("group", (double)area); if (broad > 0) t.Set("width", broad); if (!marks.sticks.empty()) t.Set("stick", base::Array{ marks.sticks[0].x, marks.sticks[0].z }); }
int Leveler::Kept(const base::Table& t, Ground& ground) {
    const auto at = t.Numbers("stick"); const int was = (int)std::clamp(t.Number("group", -1), -1., 7.); Marks m;
    if (at.size() != 2) return was >= 0 && ground.Read(was, &m) ? was : -1;
    for (int i = 0; i < 8; i++) if (const int a = (std::max(was, 0) + i) % 8; ground.Read(a, &m)) for (const Stick& s : m.sticks) if (std::hypot(s.x - at[0], s.z - at[1]) < .5) return a;
    return -1;
}

// ---- driving on the site, by the levers of the tracks: it turns on the spot
void Leveler::Move(double dt, const road::State& s, double speed, double yaw, road::Input* in) {
    const double off = road::Turned(yaw - s.yaw), want = speed - s.speed;
    gas = std::clamp(gas + want * dt * .8, -1., 1.); if (gas * speed < 0) gas = 0;
    in->gas = (float)std::clamp(gas + want * .5, -1., 1.); in->brake = 0;
    in->steer = (float)(sign * std::clamp(off * 2.2 - rate * .25, -.7, .7));
}
bool Leveler::Head(double dt, const road::State& s, double yaw, road::Input* in) {
    const double off = road::Turned(yaw - s.yaw); gas = 0;
    if (std::fabs(off) < .035 && std::fabs(rate) < .12) { *in = { 0, 0, 1 }; return true; }
    *in = { 0, 0, 0 };
    if (std::fabs(s.speed) > .5) { in->brake = 1; return false; }
    in->steer = (float)(sign * std::clamp(off * 1.6 - rate * .5 + (off > 0 ? .18 : -.18), -1., 1.));
    // it turns away from there for a while: then + is the other side here
    if (rate * off < 0 && std::fabs(rate) > .08 && std::fabs(off) < 2.9) { if ((wrong += dt) > 1) { sign = -sign; wrong = 0; } } else wrong = std::max(0., wrong - dt * 2);
    return false;
}
bool Leveler::Blocked(const road::State& s, const road::Around& a, int way, bool* person_) const {
    const double sn = std::sin(s.yaw), cs = std::cos(s.yaw), wide = std::max(tool.half, tool.width / 2), stop = .8 + s.speed * s.speed / 2;
    const auto hit = [&](const auto& away, double room) {
        if (way == 0) return away(s.x, s.z) < std::hypot(std::max(lead, tool.tail), tool.half) + room;
        const double end = way > 0 ? lead : tool.tail;
        for (double v = 0; v <= end + stop; v += .7) for (const double u : { -wide + .5, 0., wide - .5 }) if (away(s.x + sn * v * way + cs * u, s.z + cs * v * way - sn * u) < .5 + room) return true;
        return false;
    };
    if (a.person && hit([&](double x, double z) { return std::hypot(x - a.px, z - a.pz); }, way ? .8 : .5)) { *person_ = true; return true; }
    for (const road::Box& b : a.boxes) if (hit([&](double x, double z) { return road::Away(b, x, z); }, .1)) { *person_ = false; return true; }
    return false;
}
bool Leveler::FreeTo(const road::State& s, double x, double z, double yaw) const {      // straight there, with room to turn at both ends
    const auto clear = [&](double px, double pz, double r) {
        for (double a = -r; a <= r; a += plot.cell) for (double b = -r; b <= r; b += plot.cell) if (std::hypot(a, b) <= r) { const int c = plot.At(px + a, pz + b); if (c < 0 || plot.solid[(size_t)c] || plot.kind[(size_t)c] == NOT || !std::isfinite(plot.y[(size_t)c])) return false; }
        return true;
    };
    const double d = std::hypot(x - s.x, z - s.z), round = std::hypot(std::max(lead, tool.tail), tool.half); double go = s.yaw; bool back = false;
    if (d > .6) { go = std::atan2(x - s.x, z - s.z); if (std::fabs(road::Turned(go - s.yaw)) > road::PI / 2) { go += road::PI; back = true; } }
    if (std::fabs(road::Turned(go - s.yaw)) > .3 && !clear(s.x, s.z, round)) return false;
    if (std::fabs(road::Turned(yaw - go)) > .3 && !clear(x, z, round)) return false;
    double last = NAN; const double wide = std::max(tool.half, tool.width / 2);
    for (const double end : { -tool.tail, lead }) for (double v = end; std::fabs(v) > wide; v += end < 0 ? .7 : -.7) {      // its own ends, there
        const double a = d > .6 ? go : s.yaw; if ((back ? v < 0 : v > 0) && !clear(x + std::sin(a) * v, z + std::cos(a) * v, wide)) return false;
    }
    for (double u = 0; u <= d; u += 1) {
        const double px = s.x + (x - s.x) * u / std::max(.01, d), pz = s.z + (z - s.z) * u / std::max(.01, d);
        if (!clear(px, pz, wide)) return false;
        const double h = plot.y[(size_t)plot.At(px, pz)];
        if (std::isfinite(last) && std::fabs(h - last) > .7) return false;
        last = h;
    }
    return true;
}

// ---- looking and planning
bool Leveler::Plan(work::Yard& yard, const road::State& s) {
    if (plan == LOOKING) {
        if (!plot.Step(ground, CELLS)) return false;
        plot.Solid(ground.Rounds(), yard.Around(truck).boxes);
        now = plot.Count(); plan = PLANNING;
        planner.Start(plot, marks, tool, s.x, s.z);
        return false;
    }
    if (plan == PLANNING && planner.Step(plot, TRIES)) plan = READY;
    return plan == READY;
}
void Leveler::Judge(work::Yard& yard) {
    const std::string it = marks.road ? "The road" : "The pad"; const double missing = -now.Net();
    if (now.area <= 0) { End(STOPPED, "The marked ground cannot be reached: it is off the map, under water, or something stands on it", yard); return; }
    if (Good(now)) { End(DONE, it + " is on grade", yard); return; }
    if (pushed && last_off - now.off < .3 * pass.gain) planner.Avoid(pass);      // it did much less than it was to do: not the same once more
    pushed = false; last_off = now.off;
    if (now.off < best_off - std::max(.15, best_off * .004)) { best_off = now.off; idle = 0; again_all = false; } else idle++;
    if (!planner.best.way.empty() && idle < NO_GAIN) { pass = planner.best; Begin(DRIVE); return; }
    if (!again_all) { again_all = true; lost = 0; idle = NO_GAIN / 2; planner.Forgive(); Again(); return; }      // what it did not get to or did badly, once more
    if (now.good >= .8 && missing < std::max(1., now.area * .03)) End(DONE, it + " is on grade, but for a few spots", yard);
    else if (missing > std::max(.5, now.over * 1.2)) End(STOPPED, "There is not enough dirt here: " + Amount(missing) + " m3 are missing", yard);
    else if (plot.SolidInside()) End(STOPPED, "Something stands on the marked ground, and the dozer gets no further", yard);
    else if (now.good > .5) { char n[16]; snprintf(n, sizeof n, "%.0f%%", std::floor(now.good * 100)); End(STOPPED, std::string("The dozer gets it no flatter. ") + n + " of it is on grade", yard); }
    else End(STOPPED, "The dozer is stuck: " + Amount(now.over) + " m3 are still too high, and it cannot push them away", yard);
}
double Leveler::Along(const Edge& e, double* rest, double* off, double* to_x, double* to_z) {
    size_t best = at; double away = 1e9; const size_t n = pass.way.size();
    for (size_t i = at; i < std::min(n, at + 8); i++) if (const double d = std::hypot(pass.way[i].x - e.x, pass.way[i].z - e.z); d < away) { away = d; best = i; }
    at = best; *rest = (double)(n - 1 - at) * STEP;
    const Point &a = pass.way[at], &b = pass.way[std::min(n - 1, at + 1)], &c = pass.way[at ? at - 1 : 0]; const double d = std::max(1e-6, std::hypot(b.x - c.x, b.z - c.z)), sn = (b.x - c.x) / d, cs = (b.z - c.z) / d;
    if (at + 1 == n) *rest = -((e.x - a.x) * sn + (e.z - a.z) * cs);
    *off = (e.x - a.x) * cs - (e.z - a.z) * sn;
    // its place is steered, and the blade is ahead of that: aim well before the blade
    const size_t to = std::min(n - 1, at + 5); const double more = (double)(at + 5 - to) * STEP;
    *to_x = pass.way[to].x + sn * more; *to_z = pass.way[to].z + cs * more;
    return std::max(pass.over[at], pass.over[std::min(n - 1, at + 1)]);      // of the next half meter, if that is higher: the blade needs a moment
}

void Leveler::Step(double dt, work::Yard& yard) {
    if (Over()) return;
    road::State s; Edge e;
    if (!yard.There(truck) || !yard.Look(truck, &s)) { pilot.Stop(); phase = STOPPED; why = "The dozer is gone"; yard.Say(rig.title + ": " + why); return; }
    if (yard.Taken(truck)) { if (phase != HELD) { ground.LetGo(truck); pilot.Stop(); phase = HELD; } return; }
    if (s.up < .5) { End(STOPPED, "The dozer fell over", yard); return; }
    if (phase == HELD) { marks = {}; lead = 0; straight = false; checked = 0; Begin(LOOK); }      // it may stand elsewhere, and the ground be another
    clock += dt;
    if (seen_yaw) rate += (road::Turned(s.yaw - last_yaw) / dt - rate) * std::min(1., dt / .15);
    last_yaw = s.yaw; seen_yaw = true;
    if (!ground.Blade(truck, &e)) { End(STOPPED, "This machine has no blade that can be held to the sticks", yard); return; }
    if (lead <= 0) { lead = std::clamp((e.x - s.x) * std::sin(s.yaw) + (e.z - s.z) * std::cos(s.yaw), 1., 8.); tool.lead = lead; tool.width = std::clamp(e.width, 1., 8.); tool.holds = tool.width * .75; }
    if ((checked -= dt) <= 0) {                                    // the sticks may be moved or pulled at any time
        checked = .5; Marks m;
        if (!ground.Read(area, &m)) { End(STOPPED, "The sticks are gone", yard); return; }
        if (m.road && broad > 0) m.half = broad / 2;
        if (!m.Same(marks)) {
            marks = std::move(m);
            if (!plot.Lay(marks)) { End(STOPPED, "The marked ground is too large for one job", yard); return; }
            best_off = 1e18; idle = lost = 0; again_all = false; now = {}; planner.Forgive(); pilot.Stop(); Again();
        }
    }
    const road::Around around = yard.Around(truck);
    road::Input in{ 0, 0, 1 }; double over = UP;
    const auto stands = [&](int way) {                             // somebody or something is in the way: it waits until that is gone
        bool p = false; waits = Blocked(s, around, way, &p);
        if (!waits) { blocked = std::max(0., blocked - dt); return false; }
        waits_person = p; blocked += dt; gas = slow = 0;
        return true;
    };
    const auto back_up = [&] { Begin(BACK); plot.Look(); plan = LOOKING; };
    static const char* const STUCK = "The dozer is stuck";
    switch (phase) {
    case LOOK: {
        if (!straight) {                                           // a blade that somebody left at an angle
            double skew = road::Turned(std::atan2(-e.az, e.ax) - s.yaw); if (std::fabs(skew) > road::PI / 2) skew = road::Turned(skew + road::PI);
            if (std::fabs(skew) < .05 || clock > 10) { straight = true; ground.Turn(truck, 0); }
            else {
                ground.Turn(truck, (float)(angle_sign * std::clamp(skew * 3, -1., 1.)));
                if ((angle_clock += dt) > .8) { if (angle_was != 0 && std::fabs(skew) > std::fabs(angle_was) + .01) angle_sign = -angle_sign; angle_clock = 0; angle_was = skew; }
            }
        }
        if (Plan(yard, s) && straight) Judge(yard);
        break; }
    case ASIDE: {
        const double ahead = (aside_at.x - s.x) * std::sin(aside_yaw) + (aside_at.z - s.z) * std::cos(aside_yaw);
        if (std::fabs(ahead) < .25 || clock > 12) { Begin(DRIVE); break; }
        if (!stands(ahead > 0 ? 1 : -1)) Move(dt, s, std::clamp(ahead, -1., 1.) * BACKS * pace, aside_yaw, &in);
        break; }
    case DRIVE: {
        const double yaw = pass.Yaw(), x = pass.way[0].x - std::sin(yaw) * (lead + .3), z = pass.way[0].z - std::cos(yaw) * (lead + .3), d = std::hypot(x - s.x, z - s.z);
        if (!started && std::fabs(s.speed) > .2 && clock < 3) break;      // it still rolls: where it comes to stand is where it turns
        if (!started) {
            started = true; by_pilot = !FreeTo(s, x, z, yaw);
            if (by_pilot && !aside && !FreeTo(s, s.x, s.z, s.yaw + road::PI / 2)) for (const double f : { 1., -1., 2., -2., 3., -3., 4., -4., 5., 6. }) {      // no room to turn where it stands: first straight to where there is
                const double px = s.x + std::sin(s.yaw) * f, pz = s.z + std::cos(s.yaw) * f;
                if (FreeTo(s, px, pz, s.yaw + road::PI / 2)) { Begin(ASIDE); aside = true; aside_at = { px, pz }; aside_yaw = s.yaw; break; }
            }
            if (phase == ASIDE) break;
            road::Truck t = rig.truck; t.half += .3; if (by_pilot) pilot.Start(who, t, { x, z, 0, 1.5, false }, rig.truck.fast * pace); }
        if (by_pilot) {
            const road::Pilot::Now n = pilot.Step(dt, s, around, yard, &in);
            waits = n == road::Pilot::WAITING; waits_person = pilot.driver.waits_for == road::Driver::PERSON;
            if (n == road::Pilot::THERE) Begin(LINE_UP);
            else if (n == road::Pilot::FAILED) Skip(yard, "The dozer does not get there: " + pilot.why);
            break;
        }
        if (d < .45 || clock > 60) { Begin(LINE_UP); break; }
        double go = std::atan2(x - s.x, z - s.z); const bool back = std::fabs(road::Turned(go - s.yaw)) > road::PI / 2; if (back) go += road::PI;
        const int way = std::fabs(road::Turned(go - s.yaw)) > .25 && d > 1 ? 0 : back ? -1 : 1;
        if (stands(way)) { if (blocked > 8 && !waits_person) Skip(yard, "Something is in the way of the dozer"); break; }
        if (way == 0) Head(dt, s, go, &in);
        else Move(dt, s, (back ? -1 : 1) * std::min((back ? BACKS : GOES) * pace, .35 + d * .8), d > 1 ? go : s.yaw, &in);
        slow = way == 0 ? slow + dt * .25 : std::fabs(s.speed) < .12 ? slow + dt : 0;
        if (slow > 7) Skip(yard, STUCK);
        break; }
    case LINE_UP: {
        if (stands(0)) { if (blocked > 8 && !waits_person) Skip(yard, "Something is in the way of the dozer"); break; }
        const double yaw = pass.Yaw();
        if (!Head(dt, s, yaw, &in) && clock < 20) break;
        const double dx = e.x - pass.way[0].x, dz = e.z - pass.way[0].z, side = dx * std::cos(yaw) - dz * std::sin(yaw), along = dx * std::sin(yaw) + dz * std::cos(yaw);
        if (std::fabs(side) < .9 && along < 2 && along > -3 && std::fabs(road::Turned(yaw - s.yaw)) < .15) { misses = 0; Begin(PUSH); }
        else if (++misses > 3) Skip(yard, STUCK);
        else Begin(DRIVE);
        break; }
    case PUSH: {
        double rest, off, tx, tz; over = Along(e, &rest, &off, &tx, &tz);
        if (rest <= .1 || clock > 240) { passes++; lost = 0; pushed = true; tool.layer = std::min(.15, tool.layer * 1.15); back_up(); break; }
        if (std::fabs(off) > 1.5) { back_up(); break; }
        if (stands(1)) { over += ease; if (blocked > 8 && !waits_person) back_up(); break; }
        double mark = 0; const bool known = ground.Mark(e.x, e.z, &mark);      // the blade goes down first, as far as it goes
        if (!down && clock < 4 && known && e.y > mark + over + .08) break;
        if (!down) { down = true; slow = 0; }
        // it goes slower while the edge is not where it should be, and asks for a little more than that when it stays away
        const double wrong_ = known ? e.y - mark - over : 0; trim = std::clamp(trim - wrong_ * dt * .8, -.12, .12); over += trim;
        brisk = std::clamp(brisk + (std::fabs(wrong_) > .05 ? -.12 : .03) * dt, .35, 1.);      // a blade that is slow to follow needs a slow dozer
        Move(dt, s, CREEP * brisk * (.7 + .3 * pace) * (1 - std::clamp((std::fabs(wrong_) - .02) * 10, 0., .75)), std::atan2(tx - s.x, tz - s.z), &in);
        in.steer = std::clamp(in.steer, -.45f, .45f);
        // too much before it: the blade a little higher, until it moves again
        if (std::fabs(s.speed) < .25) { slow += dt; if (slow > 1) ease = std::min(.6, ease + dt * .12); } else { slow = std::max(0., slow - dt * 2); if (s.speed > .7) ease = std::max(0., ease - dt * .03); }
        over += ease;
        if (slow > 7) { tool.layer = std::max(.05, tool.layer * .7); passes++; pushed = true; if (at < 4) { planner.Avoid(pass); if (++lost >= GIVE_UP) { End(STOPPED, STUCK, yard); return; } } back_up(); }
        break; }
    case BACK: {                                                   // straight back. What comes next is found out on the way
        if (clock < .8) break;                                     // the blade comes up first
        if (Plan(yard, s) && clock > 2.5) { Judge(yard); break; }
        double to = s.yaw; if (at > 2) { const size_t from = at > 12 ? at - 12 : 0; to = std::atan2(pass.way[at].x - pass.way[from].x, pass.way[at].z - pass.way[from].z); }
        if (clock > 15 || !FreeTo(s, s.x - std::sin(s.yaw) * 1.5, s.z - std::cos(s.yaw) * 1.5, s.yaw) || stands(-1)) break;      // no further back: it waits there
        Move(dt, s, -BACKS * pace, std::fabs(road::Turned(to - s.yaw)) < .5 ? to : s.yaw, &in);
        break; }
    default: break;
    }
    if (Over()) return;
    yard.Drive(truck, rig, in);
    if (ground.Hold(truck, area, over)) no_hold = 0;
    else if ((no_hold += dt) > 10) End(STOPPED, "The blade does not hold to the sticks", yard);
}
}
