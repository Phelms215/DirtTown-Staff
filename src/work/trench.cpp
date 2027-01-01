#include "trench.h"
#include "plant.h"
#include <algorithm>
#include <functional>

namespace work {
using road::PI; using road::Turned;
static constexpr double DS = .25, FINE = .13;                      // m: how closely the line is looked at, and what may be left at the bottom
static constexpr double ENTER = -1.92, CARRY = -3.2, EMPTY = -.7;   // how the bucket is held, see Spot3::dip
static std::string M(double m) { char s[32]; snprintf(s, sizeof s, m < 9.95 ? "%.1f m" : "%.0f m", m); return s; }

static std::string Along(const std::vector<Leg>& legs, size_t leg, double t) {      // for the player: how far along the whole line
    for (size_t i = 0; i < leg && i < legs.size(); i++) t += legs[i].Long();
    return t < .5 ? "where it would begin" : M(t) + " along the line";
}

// ---- the line
Mark Leg::On(double t) const {
    if (at.size() < 2) return at.empty() ? Mark{} : at[0];
    size_t i = 1;
    while (i + 1 < at.size() && s[i] < t) i++;
    const double f = (t - s[i - 1]) / std::max(1e-6, s[i] - s[i - 1]), h = std::clamp(f, 0., 1.);
    const Mark &a = at[i - 1], &b = at[i];
    return { a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * h, a.z + (b.z - a.z) * f };
}
double Leg::Yaw(double t) const {
    size_t i = 1;
    while (i + 1 < at.size() && s[i] < t) i++;
    return at.size() < 2 ? 0 : std::atan2(at[i].x - at[i - 1].x, at[i].z - at[i - 1].z);
}
Mark Leg::Beside(double t, double left) const { Mark m = On(t); const double y = Yaw(t); m.x += std::cos(y) * left; m.z -= std::sin(y) * left; return m; }
double Leg::Away(double x, double z, double past) const {
    double best = 1e9;
    for (size_t i = 1; i < at.size(); i++) {
        const double dx = at[i].x - at[i - 1].x, dz = at[i].z - at[i - 1].z, l = std::max(1e-6, std::hypot(dx, dz));
        const double t = std::clamp(((x - at[i - 1].x) * dx + (z - at[i - 1].z) * dz) / l, 0., l + (i + 1 == at.size() ? past : 0));
        best = std::min(best, std::hypot(x - at[i - 1].x - dx / l * t, z - at[i - 1].z - dz / l * t));
    }
    return best;
}
std::string Legs(const std::vector<Mark>& line, std::vector<Leg>* out) {
    out->clear();
    std::vector<Mark> p;
    for (const Mark& m : line) {
        if (!std::isfinite(m.x + m.y + m.z)) return "the grade sticks cannot be read";
        if (p.empty() || std::hypot(m.x - p.back().x, m.z - p.back().z) > .3) p.push_back(m);
    }
    double all = 0;
    for (size_t i = 1; i < p.size(); i++) all += std::hypot(p[i].x - p[i - 1].x, p[i].z - p[i - 1].z);
    if (p.size() < 2 || all < 2) return "the grade sticks are too close together for a trench";
    if (all > 400) return "the line of grade sticks is longer than 400 m";
    Leg l; double turned = 0; size_t since = 0;                    // turned: in the last few meters
    const auto add = [&](const Mark& m) { l.s.push_back(l.at.empty() ? 0 : l.s.back() + std::hypot(m.x - l.at.back().x, m.z - l.at.back().z)); l.at.push_back(m); };
    add(p[0]);
    for (size_t i = 1; i < p.size(); i++) {
        add(p[i]);
        if (i + 1 == p.size()) break;
        const auto bend = [&](size_t k) { return Turned(std::atan2(p[k + 1].x - p[k].x, p[k + 1].z - p[k].z) - std::atan2(p[k].x - p[k - 1].x, p[k].z - p[k - 1].z)); };
        const double b = bend(i);
        if (std::fabs(b) > 115 * PI / 180) return "the line bends too sharply at stick " + std::to_string(i + 1);
        while (since + 1 < l.at.size() && l.s.back() - l.s[since + 1] > 7) since++;
        turned = b;
        for (size_t k = since + 1; k + 1 < l.at.size(); k++) turned += Turned(std::atan2(l.at[k + 1].x - l.at[k].x, l.at[k + 1].z - l.at[k].z) - std::atan2(l.at[k].x - l.at[k - 1].x, l.at[k].z - l.at[k - 1].z));
        if (std::fabs(b) > 20 * PI / 180 || std::fabs(turned) > 40 * PI / 180) { out->push_back(l); l = {}; since = 0; add(p[i]); }
    }
    out->push_back(l);
    return "";
}

// ---- what is to be done
Digger::Digger(int id, uint32_t p, Truck t, Rig r, double share, Ditch d) : Job(id, p, t, std::move(r), share), ditch(std::move(d)) {
    if (const auto& m = rig.plant) { half = m->half + .35; front = std::max(m->front, m->reach) + .4; size = std::clamp((m->boom + m->stick) / 8.3, .3, 1.); }
}
double Digger::Left(Yard& yard, const Leg& leg, double at, double beside) const {
    double sum = 0, top = -1e9; const double w = now.arm.width, edge = rig.plant ? std::clamp(w / 2 - .13, 0., .4 * w) : .4 * w;      // the ground comes in cells of about that: a narrow bucket does not get all of the one beside it
    for (const double u : { -edge, 0., edge }) { const Mark m = leg.Beside(at, beside + u); const double g = yard.Ground(m.x, m.z); sum += g; top = std::max(top, g); }
    return std::max(sum / 3, top - .15) - (leg.On(at).y - ditch.below);      // a crumb at its side does not count as much
}
bool Digger::Open(Yard& yard, const Leg& leg, double at) const {
    const Mark c = leg.On(at), l = leg.Beside(at, wide / 2 + 1.2), r = leg.Beside(at, -wide / 2 - 1.2);
    return std::min(yard.Ground(l.x, l.z), yard.Ground(r.x, r.z)) - yard.Ground(c.x, c.z) > .4;
}
double Digger::DugTo(Yard& yard, const Leg& leg) const {
    double at = 0;
    for (; at < leg.Long(); at += DS) for (const double o : offs) if (!(Left(yard, leg, at, o) <= FINE + .05)) return at < .5 ? 0 : at;
    return leg.Long();
}
bool Digger::Reach(double bottom, double top, double ground, double* in, double* out) const {      // the stretch before it where the bucket gets to both
    const double y = ground + high;
    double lo = 0, hi = 0;
    for (double r = 11; r >= 3.55 * size; r -= .1) {
        Joints j;
        const bool ok = Solve(now.arm, { 0, r, bottom - .05 - y, ENTER - .2 }, &j, .6) && Solve(now.arm, { 0, r, top + .5 * size - y, ENTER }, &j, .6) && Solve(now.arm, { 0, r, top + .9 * size - y, CARRY }, &j, .9);
        if (ok) { if (hi == 0) hi = r; lo = r; } else if (hi > 0) break;
    }
    lo = std::max(lo, front + size);
    *in = lo; *out = std::min(hi, lo + 3.2 * size);
    return hi - lo >= size;
}
std::string Digger::Room(Yard& yard, const Plan& p, double from, Stand* o) const {
    const Leg& leg = p.legs[p.leg];
    const double all = leg.Long();
    double lo = 1e9, hi = -1e9, at = from + 6 * size;
    for (double t = from; t <= std::min(all, from + 3.5 * size) + .01; t += DS) for (const double b : offs) { lo = std::min(lo, leg.On(t).y - ditch.below); const Mark m = leg.Beside(t, b); hi = std::max(hi, (double)yard.Ground(m.x, m.z)); }
    for (int i = 0; i < 4; i++) {
        const Mark c = leg.On(at);
        const double g = yard.Ground(c.x, c.z);
        if (!std::isfinite(g) || !std::isfinite(hi)) return "there is no room for it to stand at the end of the line, that is off the map";
        if (!Reach(lo, hi, g, &o->in, &o->out)) {
            double can = 0, a, b;
            for (double d = .1; d < 9 && Reach(hi - d, hi, g, &a, &b); d += .1) can = d;
            return "the trench is " + M(hi - lo) + " deep " + Along(p.legs, p.leg, from) + ". From where it stands it only gets down to about " + M(can);
        }
        at = std::min(std::max(0., from - (from > 0 ? .3 : 0)) + o->out, all + o->in);
    }
    o->at = at; o->spot = leg.On(at); o->yaw = Turned(leg.Yaw(at) + PI);
    return "";
}
std::string Digger::Clear(Yard& yard, const Plan& p, const Stand& st, double from) const {
    const Leg& leg = p.legs[p.leg];
    const road::Around a = yard.Around(truck);
    const Mark& c = st.spot;
    const auto trees = yard.Trunks(c.x, c.z, 9);
    for (double t = std::max(0., from); t <= st.at + front; t += .5) {
        const Mark m = leg.On(t);
        const bool dig = t <= leg.Long();
        const double r = t < st.at - front ? wide / 2 + .2 : half;
        for (const road::Box& b : a.boxes) if (road::Away(b, m.x, m.z) < r) return dig ? "something lies in the line of the trench, " + Along(p.legs, p.leg, t) + ". Take it away first" : "something stands at the end of the line, where the excavator needs room";
        for (const road::Round& b : trees) if (std::hypot(b.x - m.x, b.z - m.z) < r + b.r) return "a tree or a rock is in the way, " + Along(p.legs, p.leg, std::min(t, leg.Long()));
    }
    const double sn = std::sin(st.yaw), cs = std::cos(st.yaw), g = yard.Ground(c.x, c.z);
    for (const double u : { -1., 1. }) {
        const double l = front - .6, w = half - .5, ahead = yard.Ground(c.x + sn * l * u, c.z + cs * l * u), side = yard.Ground(c.x + cs * w * u, c.z - sn * w * u);
        if (!std::isfinite(ahead + side)) return "there is no room for it to stand at the end of the line, that is off the map";
        if (std::fabs(ahead - g) > std::max(.3, .45 * l) || std::fabs(side - g) > std::max(.25, .393 * w)) return "the ground is too steep or too rough to stand on, " + Along(p.legs, p.leg, std::min(st.at, leg.Long()));
    }
    for (const double t : { .8 - front, 0., front - .8 }) if (Open(yard, leg, st.at + t) && st.at + t > from + .3 && st.at + t < leg.Long() + .5) return "the trench is open already where the excavator has to stand, " + Along(p.legs, p.leg, std::min(st.at, leg.Long()));
    for (size_t i = 0; i < p.leg; i++) {                           // and not at, or on the way past, what is open by then
        const Leg& before = p.legs[i];
        const Mark old = before.On(before.Long() + st.in);
        for (double f = i + 1 == p.leg && from < .1 ? 0 : 1; f <= 1; f += .1) if (before.Away(old.x + (c.x - old.x) * f, old.z + (c.z - old.z) * f, 0) < half - .2 + wide / 2) return "the line turns back on itself too sharply to get round the bend";
    }
    return "";
}
std::string Digger::Make(Yard& yard, std::vector<Mark> line, int side, Plan* out) const {
    *out = {}; out->side = side;
    if (std::string no = Legs(line, &out->legs); !no.empty()) return no;
    bool any = false;
    for (; out->leg < out->legs.size(); out->leg++) {
        double from = DugTo(yard, out->legs[out->leg]);
        for (int guard = 0; from < out->legs[out->leg].Long() - .2 && guard < 500; guard++) {
            Stand st;
            if (std::string no = Room(yard, *out, from, &st); !no.empty()) return no;
            if (std::string no = Clear(yard, *out, st, from); !no.empty()) return no;
            if (!any) { any = true; out->drive = std::hypot(st.spot.x - now.x, st.spot.z - now.z); }
            from = st.at - st.in;
        }
    }
    out->leg = 0; out->from = DugTo(yard, out->legs[0]);
    return any ? "" : "-";                                         // nothing is left to dig
}
std::vector<road::Box> Digger::Holes(Yard& yard) const {
    std::vector<road::Box> v;
    const float h = (float)(wide / 2 + .3);
    for (const Leg& l : plan.legs) for (double t = .5; t < l.Long() + .5; t += 1) if (Open(yard, l, std::min(t, l.Long() - .1))) { const Mark m = l.On(t); v.push_back({ m.x, m.z, l.Yaw(t), { -h, h, -.55f, .55f } }); }
    return v;
}
bool Digger::Crosses(Yard& yard, double x, double z) const {      // the straight way there: over what is open, or into a tree
    const double d = std::hypot(x - now.x, z - now.z);
    for (const road::Round& b : yard.Trunks(now.x, now.z, d + 3)) for (double t = 0; t <= d + .01; t += .5) if (std::hypot(b.x - now.x - (x - now.x) * t / std::max(d, .01), b.z - now.z - (z - now.z) * t / std::max(d, .01)) < half + b.r) return true;
    for (const road::Box& b : Holes(yard)) for (double t = 0; t <= d + .01; t += .5) if (road::Away(b, now.x + (x - now.x) * t / std::max(d, .01), now.z + (z - now.z) * t / std::max(d, .01)) < half - .1) return true;
    return false;
}

// ---- the arm
void Digger::Hold(double dt, Yard& yard, const Joints& to, bool free) {
    const double most = .5 + .5 * pace, err[4] = { Turned(to.turn - now.at.turn), to.boom - now.at.boom, to.stick - now.at.stick, to.bucket - now.at.bucket };
    const double went[4] = { Turned(now.at.turn - last.turn), now.at.boom - last.boom, now.at.stick - last.stick, now.at.bucket - last.bucket };
    double* v[4] = { &sent.turn, &sent.boom, &sent.stick, &sent.bucket };
    for (int k = 0; k < 4; k++) {
        odd[k] = free && seen && std::fabs(*v[k]) > .3 && went[k] * *v[k] < -.03 * dt * std::fabs(*v[k]) ? odd[k] + dt : std::max(0., odd[k] - 2 * dt);
        const double want = std::fabs(err[k]) < .004 ? 0 : std::clamp(err[k] * (k ? 5 : 3), -most, most);
        *v[k] += std::clamp(want - *v[k], -7 * dt, 7 * dt);
    }
    yard.Work(truck, rig, sent);
}
bool Digger::To(double dt, Yard& yard, Spot3 goal, double fast, bool swing) {
    Spot3 is = Teeth(now.arm, now.at);
    is.dip = -1.9 + Turned(is.dip + 1.9);
    if (fresh) { set = is; fresh = false; }
    aim = goal.turn;
    Spot3 g = goal;
    if (swing && std::fabs(Turned(goal.turn - is.turn)) * goal.reach > .6 * size) {      // over everything first, then round, then down
        g.up = std::max(goal.up, flat);
        if (is.up < flat - .35 * size) { g.turn = set.turn; g.reach = set.reach; }
    }
    const double lag = std::max({ std::fabs(is.reach - set.reach), std::fabs(is.up - set.up), std::fabs(Turned(is.turn - set.turn)) * 2.5 * size });
    if (lag < .8 * size) {
        const double by = fast * (.4 + .6 * pace) * dt;
        set.turn += std::clamp(Turned(g.turn - set.turn), -.75 * by, .75 * by); set.reach += std::clamp(g.reach - set.reach, -1.7 * size * by, 1.7 * size * by);
        set.up += std::clamp(g.up - set.up, -1.4 * size * by, 1.4 * size * by); set.dip += std::clamp(g.dip - set.dip, -1.6 * by, 1.6 * by);
    }
    Joints j; Spot3 q = set; bool ok = false;
    for (int i = 0; i < 12 && !ok; i++) { ok = Solve(now.arm, q, &j, .6) || Solve(now.arm, q, &j, 1.3); if (!ok && q.reach > 4 * size) q.reach -= .1; }
    if (!ok) {                                                     // it cannot be led from where it is: each joint by itself then, and without swinging round
        fresh = true;
        if (!Solve(now.arm, goal, &j, 1.3)) { yard.Work(truck, rig, {}); return false; }
        j.turn = now.at.turn;
    }
    Hold(dt, yard, j, swing);
    const Spot3 to = Teeth(now.arm, j); const double near_ = .25 * std::max(.5, size);
    return ok && std::fabs(Turned(set.turn - goal.turn)) + std::fabs(set.reach - goal.reach) + std::fabs(set.up - goal.up) + std::fabs(set.dip - goal.dip) < .02 && std::fabs(to.reach - is.reach) < near_ && std::fabs(to.up - is.up) < near_ && std::fabs(Turned(to.turn - is.turn)) * is.reach < near_ && std::fabs(Turned(to.dip - is.dip)) < .3;
}

// ---- digging
double Digger::Level(double at) const {
    if (level.empty()) return 0;
    const double k = std::clamp((at - first) / DS, 0., (double)level.size() - 1); const size_t i = std::min((size_t)k, level.size() - 1), n = std::min(i + 1, level.size() - 1);
    return level[i] + (level[n] - level[i]) * (k - (double)i);
}
bool Digger::Dump(Yard& yard, const road::Around& a, double over) {             // where this bucket goes: 1 m off the edge at the least, the lowest spot that is in reach
    const Leg& leg = On();
    double deep = 0;
    for (double t = std::max(0., stand.at - stand.out); t <= std::min(leg.Long(), stand.at - stand.in); t += .5) { const Mark c = leg.Beside(t, plan.side * (wide / 2 + 1.2)); deep = std::max(deep, yard.Ground(c.x, c.z) - leg.On(t).y + ditch.below); }
    const double r = std::clamp(std::sqrt(wide * std::max(.3, deep) * 1.8), std::max(.6, size), 3.), edge = wide / 2 + std::max(.6, size), base = std::max(edge, half) + r, mine = yard.Ground(stand.spot.x, stand.spot.z);      // r: how far the heap spreads
    for (const int side : { plan.side, -plan.side }) {
        double best = 1e9;
        for (double out : { 0., .6, 1.2, 1.8 }) for (double by : { 1., 2., 3., 4., 0. }) {
            out *= size; by *= size;
            const Mark c = leg.Beside(stand.at - by, side * (base + out));
            const double g = yard.Ground(c.x, c.z);
            if (!std::isfinite(g) || (stand.at - by < 0 && leg.Away(c.x, c.z, 0) < edge + r)) continue;
            bool ok = true;
            for (size_t i = 0; i < plan.legs.size() && ok; i++) if (i != plan.leg) ok = plan.legs[i].Away(c.x, c.z, 7) > std::max(edge, half) + r * .9;
            if (!ok) continue;
            double y = std::max(g + 1.6 * size, over), shut = 0; Spot3 t; bool gets = false;      // shut: how much less it opens there than it should
            for (int i = 0; i < (rig.plant ? 5 : 1) && !gets; i++) {      // a small one may only get its bucket open higher up
                if (i) y += .3;
                t = now.Seen(c.x, y, c.z, CARRY); Joints j;
                if (!Solve(now.arm, t, &j, .9)) continue;
                t.dip = EMPTY; gets = Solve(now.arm, t, &j, rig.plant ? .75 : .5); if (gets && rig.plant) shut = std::fabs(Turned(Teeth(now.arm, j).dip - EMPTY));
            }
            if (!gets) continue;
            for (const road::Box& b : a.boxes) for (double f = 0; f <= 1.001 && ok; f += .125) for (const double k : { .6, 1. }) {      // and nothing stands where the arm goes round
                const double w = now.Yaw() + t.turn * f, d = t.reach * k;
                if (road::Away(b, now.x + std::sin(w) * d, now.z + std::cos(w) * d) < (f > .99 ? .8 + r * .5 : .9) * std::max(.6, size)) ok = false;
            }
            if (!ok) continue;
            if (const double v = g - mine + .1 * out + .05 * std::fabs(by - 2) + .8 * std::max(0., shut - .5); v < best) { best = v; heap = { c.x, y, c.z }; }
        }
        if (best < 1e8) {
            if (side != plan.side && !other) { other = true; yard.Say(rig.title + ": there is no room for the dirt on that side here, so it goes on the other"); }
            if (side == plan.side) other = false;
            return true;
        }
    }
    return false;
}
void Digger::Pick(Yard& yard, const road::Around& a) {
    const Leg& leg = On();
    const double a0 = std::max(0., stand.at - stand.out), a1 = std::min(leg.Long(), stand.at - stand.in), strip = wide / (double)offs.size();
    const int n = std::max(1, (int)std::floor((a1 - a0) / DS + 1.01));
    std::vector<std::vector<double>> left(offs.size());
    double most = -1, all = 0, top = -1e9; size_t best = 0;
    for (size_t o = 0; o < offs.size(); o++) for (int k = 0; k < n; k++) {
        const double v = Left(yard, leg, a0 + k * DS, offs[o]);
        left[o].push_back(v); all += std::max(0., v) * DS * strip; top = std::max(top, v + leg.On(a0 + k * DS).y - ditch.below);
        if (v > most + (o == best ? 0 : .08)) { most = v; best = o; }
    }
    const double holds = std::clamp(.45 * now.arm.width * tooth * tooth, .02, 3.);
    if (was >= 0) {
        const double out = was - all;
        moved += std::max(0., out);
        if (out < .2 * planned) { poor++; got += out; hoped += planned; } else { poor = 0; got = hoped = 0; }
    } else { poor = bites = 0; got = hoped = 0; most_bites = 16 + (int)(4 * all / holds); }
    was = all;
    const bool tired = poor >= 6 || bites >= most_bites;
    if (most <= FINE || (tired && most <= .35)) {
        if (most > FINE) rough = true;
        plan.from = stand.at - stand.in >= leg.Long() - .2 ? leg.Long() : stand.at - stand.in;
        Next(yard);
        return;
    }
    if (tired) {
        size_t k = 0; for (size_t i = 0; i < left[best].size(); i++) if (left[best][i] >= most - 1e-9) k = i;
        const Mark m = leg.Beside(a0 + (double)k * DS, offs[best]); const std::string stuff = yard.Stuff(m.x, m.z), where = Along(plan.legs, plan.leg, a0 + (double)k * DS);
        End(yard, got < .06 * hoped ? "the bucket does not get into the " + (stuff.empty() ? "ground" : stuff) + " " + where + ". " + M(most) + " are still to go there" : "the sides keep falling in " + where + ", and it gets no deeper there");
        return;
    }
    safe = std::max(top, yard.Ground(stand.spot.x, stand.spot.z)) + 1.1 * size;
    if (!Dump(yard, a, safe)) { End(yard, "there is no room for the dirt beside the trench here"); return; }
    static constexpr double LAYER[] = { .38, .38, .25, .18, .12, .1, .1 };
    const double layer = LAYER[std::min(poor, 6)] * std::max(.5, size);
    int k = 0;
    while (k < n - 1 && left[best][(size_t)k] < std::max(FINE * .8, most - layer * .7)) k++;
    k = std::min(k, std::max(0, n - 3));                           // the last little piece wants a run-up
    off = offs[best]; first = a0 + k * DS; level.clear(); planned = 0; end = first;
    for (int i = k; i < n; i++) {
        const double at = a0 + i * DS, v = left[best][(size_t)i], bottom = leg.On(at).y - ditch.below, cut = std::clamp(v, 0., layer);
        level.push_back(v > 0 ? bottom + v - cut - (v <= layer ? .03 : 0) : bottom + v + .05);
        if (planned < holds) { planned += cut * DS * now.arm.width; end = at; }
    }
    end = std::max(end, first + .5); if (end > a1 - .5) end = a1 + .25;      // a little past it, or the last of it never goes
    planned = std::min(planned, holds); safe = heap.y;
    bites++; lift = 0; stalls = 0; s = first;
    Begin(REACH);
}
void Digger::Digs(double dt, Yard& yard, const road::Around& a) {
    const Leg& leg = On();
    yard.Drive(truck, rig, { 0, 0, 1 });
    clock += dt; flat = safe - now.y;
    const auto at = [&](double t, double y, double dip) { const Mark m = leg.Beside(t, off); return now.Seen(m.x, y, m.z, dip); };
    const Spot3 is = Teeth(now.arm, now.at);
    const auto late = [&](double most) { if (clock < most) return false; if (++held >= 4) End(yard, "something holds the arm. Free it and send them again"); return true; };
    switch (bit) {
        case PICK: Pick(yard, a); if (phase != DIG || bit == PICK) yard.Work(truck, rig, {}); return;
        case REACH: if (To(dt, yard, at(first, Level(first) + .7 * size, ENTER), 1, true)) { held = 0; Begin(DOWN); } else if (late(25)) Begin(DOWN); return;
        case DOWN: {
            const Spot3 g = at(first, Level(first), ENTER);
            const bool there = To(dt, yard, g, .8, false);
            if (std::fabs(is.up - g.up) < .1 || there || clock > 4) { s = first; Begin(DRAG); }
            return;
        }
        case DRAG: {
            const double part = std::clamp((s - first) / std::max(.5, end - first), 0., 1.);
            const Spot3 g = at(s, Level(s) + lift, ENTER - .5 * part);
            set = g; fresh = false;
            Joints j; if (Solve(now.arm, g, &j, 1.2)) Hold(dt, yard, j, false); else yard.Work(truck, rig, {});
            const double lag = std::max(std::fabs(is.reach - g.reach), std::fabs(is.up - g.up)), v = std::hypot(now.at.boom - last.boom, now.at.stick - last.stick) / dt;
            if (lag < .3 && s < end) s += .9 * std::max(.45, size) * (.4 + .6 * pace) * dt;
            stall = lag > .22 && v < .02 ? stall + dt : std::max(0., stall - dt);      // too much for it: a little higher
            if (stall > .5) { stall = 0; lift += .07; stalls++; }
            if ((s >= end && lag < .12) || stalls >= 6 || clock > 15) { set = { is.turn, is.reach, is.up, ENTER - .5 * part }; Begin(CURL); }
            return;
        }
        case CURL: {
            const bool there = To(dt, yard, { set.turn, std::max(stand.in - .2, set.reach), set.up + .5 * dt, CARRY }, 1, false);
            if (there || std::fabs(Turned(is.dip - CARRY)) < .25 || clock > 3) Begin(UP);
            return;
        }
        case UP: {
            const bool there = To(dt, yard, { set.turn, std::max(stand.in, set.reach), flat, CARRY }, 1, false);
            if (there || is.up > flat - .3 * size) Begin(SWING); else if (late(9)) Begin(SWING);
            return;
        }
        case SWING: if (To(dt, yard, now.Seen(heap.x, heap.y, heap.z, CARRY), 1, true)) { held = 0; Begin(DROP); } else if (late(25)) Begin(DROP); return;
        case DROP: {
            const bool there = To(dt, yard, now.Seen(heap.x, heap.y, heap.z, EMPTY), 1.3, false);
            if ((there && clock > 1) || clock > 3.5) Begin(PICK);
            return;
        }
    }
}

// ---- getting about
void Digger::Next(Yard& yard) {
    while (plan.leg < plan.legs.size() && plan.from >= On().Long() - .2) if (++plan.leg < plan.legs.size()) plan.from = DugTo(yard, On());
    if (plan.leg >= plan.legs.size()) {
        double all = 0; for (const Leg& l : plan.legs) all += l.Long();
        End(yard, "the trench is dug, " + M(all) + " long. " + std::to_string((int)std::lround(moved)) + " m3 came out" + (rough ? ". It is a little rough in places" : ""), true);
        return;
    }
    std::string no = Room(yard, plan, plan.from, &stand);
    if (no.empty()) no = Clear(yard, plan, stand, plan.from);
    if (!no.empty()) { End(yard, no); return; }
    was = -1; held = 0; phase = TUCK; clock = 0; rolls = near_enough = false; still = 0;
}
struct Round : road::Guide {                                       // open ground is in the way like anything else
    Yard& yard; std::function<std::vector<road::Box>()> look;
    Round(Yard& y, std::function<std::vector<road::Box>()> l) : yard(y), look(std::move(l)) {}
    void Ask(int who, const road::Question& q) override { road::Question o = q; const auto holes = look(); o.also.insert(o.also.end(), holes.begin(), holes.end()); yard.Ask(who, o); }
    bool Told(int who, road::Answer* a) override { return yard.Told(who, a); }
};
void Digger::Lines(double dt, Yard& yard, const road::Around& a) {      // onto the spot and round to the right way. Tracks can turn where they stand
    const double dx = stand.spot.x - now.x, dz = stand.spot.z - now.z, d = std::hypot(dx, dz), yaw = now.Yaw(), turned = Turned(yaw - last_yaw);
    const double went = last_x > 1e8 ? 0 : (now.x - last_x) * std::sin(yaw) + (now.z - last_z) * std::cos(yaw);
    road::Input in{ 0, 0, 0 };
    if (!near_enough && d < .15) { near_enough = true; rolls = false; }
    if (near_enough && d > .7) near_enough = false;
    const double bearing = std::atan2(dx, dz), way = std::fabs(Turned(bearing - yaw)) > PI / 2 ? -1 : 1, off_by = near_enough ? Turned(stand.yaw - yaw) : Turned(bearing - yaw + (way < 0 ? PI : 0));
    if (near_enough && std::fabs(off_by) < .05) { yard.Drive(truck, rig, { 0, 0, 1 }); if ((clock += dt) > .8) { phase = DIG; fresh = true; Begin(PICK); } return; }
    clock = 0;
    for (const road::Box& b : a.boxes) if (road::Away(b, now.x + std::sin(yaw) * way * (near_enough ? 0 : 1), now.z + std::cos(yaw) * way * (near_enough ? 0 : 1)) < half + .4) blocked = true;
    if (blocked) { yard.Drive(truck, rig, { 0, 0, 1 }); return; }
    if (near_enough || std::fabs(off_by) > (rolls ? .5 : .1)) { rolls = false; in.steer = (float)(hand * std::copysign(std::clamp(std::fabs(off_by) * 1.2, .35, .8), off_by)); }
    else { rolls = true; in.gas = (float)(way * std::clamp(d * .6, .28, .7)); in.steer = (float)(hand * std::clamp(off_by * 1.5, -.3, .3)); }
    yard.Drive(truck, rig, in);
    wrong = !rolls && std::fabs(in.steer) > .3 && turned * in.steer * hand < -.03 * dt ? wrong + dt : std::max(0., wrong - dt);
    if (wrong > .6) { wrong = 0; hand = -hand; if (++flips > 2) { End(yard, "it does not turn the way it is steered"); return; } }
    back = rolls && std::fabs(went) > .1 * dt && went * way < 0 ? back + std::fabs(went) : std::max(0., back - std::fabs(went));
    if (back > .8) { End(yard, "it does not go the way it is driven"); return; }
    still = std::fabs(went) < .03 * dt && std::fabs(turned) < .01 * dt ? still + dt : 0;
    if (still > 12) End(yard, "the excavator is stuck");
}
bool Digger::Danger(const road::Around& a) const {
    if (!a.person) return false;
    const double dx = a.px - now.x, dz = a.pz - now.z, d = std::hypot(dx, dz);
    if (phase != DIG) return d < 5;
    if (d < 3.3 || std::hypot(a.px - now.teeth[0], a.pz - now.teeth[2]) < 2.4) return true;      // its tail swings round too
    const Spot3 is = Teeth(now.arm, now.at);
    if (d > std::max(is.reach, set.reach) + 1.8) return false;
    const double p = Turned(std::atan2(dx, dz) - now.Yaw() - is.turn), to = Turned(aim - is.turn);
    return p > std::min(0., to) - .45 && p < std::max(0., to) + .45;
}

void Digger::End(Yard& yard, const std::string& say, bool good) {
    if (phase == OVER) return;
    if (yard.There(truck) && !yard.Taken(truck)) { yard.Drive(truck, rig, { 0, 0, 1 }); yard.Work(truck, rig, {}); }
    pilot.Stop(); phase = OVER; done = good;
    if (!say.empty()) yard.Say(rig.title + ": " + say);
}
void Digger::Stop(Yard& yard) { End(yard, ""); }
std::string Digger::Doing() const {
    if (phase == OVER) return "stopped";
    if (phase == HELD) return "you have it. They go on with the trench when you get out";
    const std::string stop = person ? ", waits for you to step back" : blocked ? ", something is in the way" : "";
    if (phase == LOOK || plan.legs.empty() || plan.leg >= plan.legs.size()) return "looking at the line" + stop;
    double all = 0, is = plan.from;
    for (size_t i = 0; i < plan.legs.size(); i++) { all += plan.legs[i].Long(); if (i < plan.leg) is += plan.legs[i].Long(); }
    return (phase == GO ? "driving to the trench, " : "digging the trench, ") + M(is) + " of " + M(all) + stop;
}
void Digger::Step(double dt, Yard& yard) {
    if (phase == OVER) return;
    if (!yard.There(truck)) { End(yard, "it is gone"); return; }
    if (yard.Taken(truck)) { if (phase != HELD) { phase = HELD; pilot.Stop(); } person = blocked = false; return; }
    if (phase == HELD) { phase = LOOK; age = 0; }
    std::string why = "its arm cannot be worked";
    ArmNow n;
    if (!yard.ArmOf(truck, &n, &why)) { End(yard, why); return; }
    last = now.at; last_yaw = now.Yaw(); const double lx = seen ? now.x : n.x, lz = seen ? now.z : n.z; last_x = lx; last_z = lz;
    now = n;
    if (!seen) { last = now.at; last_yaw = now.Yaw(); }
    if (now.up[1] < .6) { End(yard, "it fell over"); return; }
    if (!now.Measure()) { End(yard, "they cannot tell where its bucket is"); return; }
    if (phase == LOOK) tooth = now.arm.tooth;
    if (std::fabs(tooth - now.arm.tooth) > .35) { End(yard, "its bucket is not the one they began with"); return; }
    age += dt;
    if ((marks += dt) > 1) { marks = 0; if (!yard.Marked(ditch.line)) { End(yard, "the grade sticks of the trench were moved or taken away"); return; } }
    if (phase == LOOK) {
        yard.Drive(truck, rig, { 0, 0, 1 }); yard.Work(truck, rig, {}); sent = {}; fresh = true; seen = true;
        if (age < 1) return;                                       // it stands still by then
        wide = std::max(ditch.width, now.arm.width); offs.clear();
        const int lanes = std::max(1, (int)std::ceil((wide - .12) / now.arm.width));
        for (int i = 0; i < lanes; i++) offs.push_back(lanes == 1 ? 0 : -(wide - now.arm.width) / 2 + i * (wide - now.arm.width) / (lanes - 1));
        const double g = yard.Ground(now.x, now.z); high = std::isfinite(g) ? std::clamp(now.y - g, .2, 3.) : 1;
        double deep = -1e9; for (size_t i = 0; i < ditch.line.size(); i++) { const Mark& m = ditch.line[i]; const double v = yard.Ground(m.x, m.z); if (!std::isfinite(v)) { End(yard, "a grade stick stands off the map"); return; } deep = std::max(deep, v - m.y + ditch.below); }
        Plan one, two;
        std::vector<Mark> turned(ditch.line.rbegin(), ditch.line.rend());
        const std::string a = Make(yard, ditch.line, ditch.side, &one), b = Make(yard, turned, -ditch.side, &two);
        if (a == "-" || b == "-") { End(yard, deep < -.3 ? "the marks are above the ground, there is nothing to dig" : "the trench is as deep as it is marked", true); return; }
        if (!a.empty() && !b.empty()) { End(yard, a); return; }
        plan = b.empty() && (!a.empty() || two.drive < one.drive) ? two : one;
        Next(yard);
        return;
    }
    const road::Around a = yard.Around(truck);
    person = Danger(a);
    if (person) { yard.Drive(truck, rig, { 0, 0, 1 }); yard.Work(truck, rig, {}); sent = {}; fresh = bit != DRAG; pilot.driver.waited = 0; return; }
    if (phase == DIG) { blocked = false; Digs(dt, yard, a); }
    else {
        const double h = yard.Ground(stand.spot.x, stand.spot.z); safe = std::max(std::isfinite(h) ? h : now.y, now.y - high) + 1.4 * size; flat = safe - now.y;
        const bool in = To(dt, yard, { 0, stand.in + .4, flat, CARRY }, 1, true);
        clock += phase == TUCK ? dt : 0; blocked = false;
        if (phase == TUCK) {
            yard.Drive(truck, rig, { 0, 0, 1 });
            if (!in && clock < 15) return;
            if (!in && std::fabs(Turned(now.at.turn)) > .3) { End(yard, "something holds the arm. Free it and send them again"); return; }
            clock = 0;
            if (std::hypot(stand.spot.x - now.x, stand.spot.z - now.z) < 9 && !Crosses(yard, stand.spot.x, stand.spot.z)) { phase = LINE; drives = 0; }
            else if (++drives > 3) End(yard, "there is no clear way onto its spot at the trench");
            else { phase = GO; pilot.Start(who, rig.truck, { stand.spot.x, stand.spot.z, 0, 1.5, false }, rig.truck.fast * pace); }
        } else if (phase == GO) {
            road::State st{ now.x, now.z, now.Yaw(), ((now.x - last_x) * std::sin(now.Yaw()) + (now.z - last_z) * std::cos(now.Yaw())) / dt, now.up[1] }; road::Input to{ 0, 0, 1 };
            Round guide(yard, [&] { return Holes(yard); });
            const road::Pilot::Now r = pilot.Step(dt, st, a, guide, &to);
            yard.Drive(truck, rig, to);
            blocked = r == road::Pilot::WAITING;
            if (r == road::Pilot::THERE) { phase = TUCK; clock = 0; }
            else if (r == road::Pilot::FAILED) End(yard, pilot.why);
        } else {
            Lines(dt, yard, a);
            if (blocked && (waited += dt) > 30) End(yard, "something stands in its way at the trench");
            if (!blocked) waited = 0;
        }
    }
    if (phase != OVER && *std::max_element(odd, odd + 4) > .9) End(yard, "its arm does not go the way it is moved");
}

// ---- over a save
void Digger::Keep(base::Table& t) const {
    base::Array x, y, z;
    for (const Mark& m : ditch.line) { x.push_back(m.x); y.push_back(m.y); z.push_back(m.z); }
    t.Set("x", x).Set("y", y).Set("z", z).Set("width", ditch.width).Set("below", ditch.below).Set("side", (double)ditch.side);
}
std::unique_ptr<Job> Digger::Load(const base::Table& t, int id, uint32_t p, Truck m, const Rig& r, double share) {
    const auto x = t.Numbers("x"), y = t.Numbers("y"), z = t.Numbers("z");
    if (x.size() < 2 || x.size() > 1000 || y.size() != x.size() || z.size() != x.size()) return nullptr;
    Ditch d;
    for (size_t i = 0; i < x.size(); i++) d.line.push_back({ x[i], y[i], z[i] });
    d.width = std::clamp(t.Number("width"), 0., 4.); d.below = std::clamp(t.Number("below"), 0., 5.); d.side = t.Number("side", 1) < 0 ? -1 : 1;
    return std::make_unique<Digger>(id, p, m, r, share, std::move(d));
}
}
