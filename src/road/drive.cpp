#include "drive.h"
#include "trail.h"
#include <algorithm>

namespace road {
constexpr double SLOWS = 1.6;                                      // m/s2 it brakes with when there is time
void Driver::Go(Route route, const Truck& t, double most) {
    way = std::move(route); truck = t; fast = std::min(most, t.fast); at = 0; part = 0; fresh = true; sum = still = waited = begun = 0; waits_for = NOTHING;
    if (feel.answer == 0) feel.answer = 1 / t.turn;
}
void Driver::Halt() { way.clear(); sum = 0; waited = 0; waits_for = NOTHING; }
bool Driver::Ahead(double m, Route* out) const {
    out->clear();
    if (way.size() < 2 || at + 1 >= way.size() || way[at + 1].back) return false;
    const Spot &p = way[at], &q = way[at + 1];
    const double d = std::max(.01, std::hypot(q.x - p.x, q.z - p.z)), f = std::clamp(part / d, 0., 1.);
    out->push_back({ p.x + (q.x - p.x) * f, p.z + (q.z - p.z) * f, p.yaw + Turned(q.yaw - p.yaw) * f, false });
    double got = d * (1 - f);
    out->push_back(q);
    for (size_t i = at + 2; i < way.size() && !way[i].back && got < m; i++) { got += std::hypot(way[i].x - way[i - 1].x, way[i].z - way[i - 1].z); out->push_back(way[i]); }
    return true;
}
void Driver::Onto(Route route, const State& s) {
    way = std::move(route); at = 0; part = 0;
    double off = 1e9, went = 0;
    for (size_t i = 0; i + 1 < way.size() && !way[i + 1].back && went < 60; i++) {      // where it is on it by now
        const double dx = way[i + 1].x - way[i].x, dz = way[i + 1].z - way[i].z, d = std::max(.01, std::hypot(dx, dz)), f = std::clamp(((s.x - way[i].x) * dx + (s.z - way[i].z) * dz) / (d * d), 0., 1.);
        const double away = std::hypot(way[i].x + dx * f - s.x, way[i].z + dz * f - s.z);
        if (away < off - 1e-6) { off = away; at = i; part = f * d; }
        went += d;
    }
}
double Driver::Left() const {
    if (way.size() < 2 || at + 1 >= way.size()) return 0;
    double d = -part;
    for (size_t i = at; i + 1 < way.size(); i++) d += std::hypot(way[i + 1].x - way[i].x, way[i + 1].z - way[i].z);
    return std::max(0., d);
}
// What it steered a moment ago against the curve it drives now. The game may take + for the right as well as for the left
void Driver::Learn(double dt, const State& s) {
    const double rate = Turned(s.yaw - last_yaw) / dt;
    last_yaw = s.yaw;
    if (std::fabs(s.speed) < .6 || std::fabs(rate) > 3) { against = 0; return; }
    curve += (rate / s.speed - curve) * std::min(1., dt / .35);
    if (std::fabs(held) < .2) return;
    const double got = curve / held;
    if (got * feel.answer < 0 && std::fabs(curve) > .02) {
        against += dt;
        if (against > .7) { feel.answer = -feel.answer; feel.sure = 0; against = 0; }
        return;
    }
    against = 0;
    const double most = 3 / truck.turn, least = .4 / truck.turn, sign = feel.answer < 0 ? -1 : 1;
    feel.answer += (sign * std::clamp(std::fabs(got), least, most) - feel.answer) * std::min(1., dt / 2.5);
    feel.sure = std::min(1., feel.sure + dt / 6);
}
// The free way ahead, seen along the route
double Driver::Hint(const State& s, const Around& a) const {
    const double sight = s.speed * s.speed / (2 * SLOWS) + 6, wide = truck.half + .45;
    double gone = 0, x = s.x, z = s.z, yaw = s.yaw;
    const bool back = at + 1 < way.size() && way[at + 1].back;
    const double end = back ? -truck.tail + truck.half : truck.nose - truck.half;
    const auto hit = [&](double px, double pz) {
        const double ex = px + std::sin(yaw) * end, ez = pz + std::cos(yaw) * end;
        for (const Box& b : a.boxes) if (Away(b, ex, ez) < wide) return true;
        if (a.person) {
            const double s_ = std::sin(yaw), c = std::cos(yaw), dx = a.px - px, dz = a.pz - pz, u = dx * c - dz * s_, v = dx * s_ + dz * c;
            if (std::fabs(u) < truck.half + .9 && (back ? v < 0 && v > -truck.tail - 1.2 : v > 0 && v < truck.nose + 1.2)) return true;
        }
        return false;
    };
    if (hit(x, z)) return 0;
    for (size_t i = at; i + 1 < way.size() && way[i + 1].back == back && gone < sight; i++) {
        const Spot &p = way[i], &q = way[i + 1];
        const double d = std::hypot(q.x - p.x, q.z - p.z), from = i == at ? std::min(part, d) : 0;
        for (double u = from + .8; u < d + .8; u += .8) {
            const double f = std::min(1., u / std::max(.01, d));
            x = p.x + (q.x - p.x) * f; z = p.z + (q.z - p.z) * f; yaw = p.yaw + Turned(q.yaw - p.yaw) * f;
            if (hit(x, z)) return gone + std::min(u, d) - from;
        }
        gone += d - from;
    }
    if (truck.trail.arm > 0 && !back && at + 1 < way.size()) {     // and what the trailer cuts in to
        Route on{ { s.x, s.z, s.yaw, false } }; double d = -part;
        for (size_t i = at + 1; i < way.size() && d < sight; i++) { on.push_back(way[i]); d += std::hypot(way[i].x - way[i - 1].x, way[i].z - way[i - 1].z); }
        if (const double c = Cuts(truck, s.tow, on, a.boxes, a.person, a.px, a.pz); c >= 0) return c;
    }
    return std::max(gone, 0.) + 100;                               // nothing is in the way
}
Driver::Now Driver::Step(double dt, const State& s, const Around& a, Input* out) {
    *out = { 0, 0, 1 };
    if (way.size() < 2) { held = 0; return THERE; }
    if (fresh) { fresh = false; last_yaw = s.yaw; curve = 0; held_yaw = s.yaw; moved_x = s.x; moved_z = s.z; }
    Learn(dt, s);
    begun += dt;

    // where it is on the way: the nearest point a little on, but not past the next place where it turns back
    double off = 1e9;
    { size_t best = at; double best_part = part, went = 0;
      const bool back = way[at + 1].back;
      for (size_t i = at; i + 1 < way.size() && way[i + 1].back == back && went < 12; i++) {
          const Spot &p = way[i], &q = way[i + 1];
          const double dx = q.x - p.x, dz = q.z - p.z, d = std::max(.01, std::hypot(dx, dz)), f = std::clamp(((s.x - p.x) * dx + (s.z - p.z) * dz) / (d * d), 0., 1.);
          const double away = std::hypot(p.x + dx * f - s.x, p.z + dz * f - s.z);
          if (away < off - 1e-6 && (i > at || f * d >= part - .5)) { off = away; best = i; best_part = f * d; }
          went += d;
      }
      if (off < 1e8) { at = best; part = best_part; } }
    if (off > 3.5) { sum = 0; return NEW_ROUTE; }

    // the way to the end, or to where it goes the other way
    const bool back = way[at + 1].back;
    size_t last = at + 1;
    while (last + 1 < way.size() && way[last + 1].back == back) last++;
    double rest = std::hypot(way[at + 1].x - way[at].x, way[at + 1].z - way[at].z) - part;
    for (size_t i = at + 1; i < last; i++) rest += std::hypot(way[i + 1].x - way[i].x, way[i + 1].z - way[i].z);
    const double going = back ? -s.speed : s.speed;                // toward where it should
    if (rest < .5 || (rest < 1.2 && going < .15 && still > 1.5)) {
        if (std::fabs(s.speed) > .25) { held += (0 - held) * std::min(1., dt * 4); return DRIVING; }
        if (last + 1 >= way.size()) { Halt(); held = 0; return THERE; }
        at = last; part = 0; sum = still = 0;                      // now the other way
        return DRIVING;
    }
    if (going < -.4) { sum = 0; return DRIVING; }                  // it still rolls the wrong way: brake

    // steering: a circle through a point further on
    const double ahead = std::clamp(2.6 + .8 * std::fabs(s.speed), 3., 8.);
    double need = ahead, tx = way[last].x, tz = way[last].z;
    { double skip = part;
      bool found = false;
      for (size_t i = at; i < last && !found; i++) {
          const double d = std::max(.01, std::hypot(way[i + 1].x - way[i].x, way[i + 1].z - way[i].z));
          if (need <= d - skip) { const double f = (skip + need) / d; tx = way[i].x + (way[i + 1].x - way[i].x) * f; tz = way[i].z + (way[i + 1].z - way[i].z) * f; found = true; }
          need -= d - skip; skip = 0;
      }
      if (!found) { const double e = (back ? -1 : 1) * need; tx += std::sin(way[last].yaw) * e; tz += std::cos(way[last].yaw) * e; } }
    const double dx = tx - s.x, dz = tz - s.z, sn = std::sin(s.yaw), cs = std::cos(s.yaw), u = dx * cs - dz * sn, v = dx * sn + dz * cs;
    const double want = std::clamp(2 * u / std::max(1., u * u + v * v), -1.3 / truck.turn, 1.3 / truck.turn);
    double steer = want / feel.answer;
    if (std::fabs(s.speed) > .8) steer += .6 * (want - curve) / feel.answer;
    const bool feels = truck.trail.arm > 0 && feel.sure < .15;     // it cannot back off when it turned the wrong way: gently, until it knows which way it turns
    steer = std::clamp(steer, feels ? -.4 : -1., feels ? .4 : 1.);
    held += (steer - held) * std::min(1., dt / .3);                // about as fast as the wheels follow. What Learn compares with
    out->steer = (float)steer;

    // how fast
    double most = back ? std::min(fast, 2.2) : fast;
    { double d = -part; double bend = std::fabs(want);
      for (size_t i = at; i < last && d < 14; i++) { d += std::hypot(way[i + 1].x - way[i].x, way[i + 1].z - way[i].z); bend = std::max(bend, std::fabs(Turned(way[i + 1].yaw - way[i].yaw)) / std::max(.5, std::hypot(way[i + 1].x - way[i].x, way[i + 1].z - way[i].z))); }
      most = std::min(most, std::sqrt(1.3 / std::max(.01, bend))); }
    if (feel.sure < .3) most = std::min(most, feels ? 1.2 : 2.5);  // it does not know its truck yet
    most = std::min(most, std::max(.6, std::sqrt(2 * SLOWS * .5 * std::max(0., rest - .4))));
    most /= 1 + off;
    const double free_ = Hint(s, a);
    Why why = NOTHING;
    if (free_ < 99) {
        Around person = a; person.boxes.clear();
        why = Hint(s, person) < 99 ? PERSON : MACHINE;
        most = std::min(most, std::sqrt(2 * SLOWS * .5 * std::max(0., free_ - 1.6)));
    }
    if (why != NOTHING && most < .5) {
        if (going < .3) { waits_for = why; waited += dt; still = 0; sum = 0; *out = { 0, out->steer, 1 }; return why == MACHINE && waited > 8 ? NEW_ROUTE : why == PERSON && waited > 25 ? NEW_ROUTE : WAITING; }
        *out = { 0, out->steer, 1 };
        return DRIVING;
    }
    waited = std::max(0., waited - dt * 2); if (waited == 0) waits_for = NOTHING;
    const double wrong = most - going;
    if (wrong < -.7) { out->gas = 0; out->brake = (float)std::clamp(-wrong * .35, .1, 1.); sum = std::max(0., sum - dt); }
    else {
        sum = std::clamp(sum + wrong * dt * .25, 0., .8);
        out->brake = 0;
        out->gas = (float)((back ? -1 : 1) * std::clamp(.12 + .35 * wrong + sum, 0., 1.));
    }

    // does it move? A cold engine needs a few seconds first
    if (std::hypot(s.x - moved_x, s.z - moved_z) > .4) { moved_x = s.x; moved_z = s.z; still = 0; }
    else if (begun > 4) still += dt;
    if (still > 6) { still = 0; sum = 0; *out = { 0, 0, 1 }; return STUCK; }
    return DRIVING;
}
}
