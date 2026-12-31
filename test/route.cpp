#include "check.h"
#include "yard.h"
#include "../src/road/pilot.h"
#include <algorithm>
#include <chrono>
#include <random>
using namespace road;

static bool Clean(const Ways& w, const Truck& t, const Route& r) { return std::all_of(r.begin(), r.end(), [&](const Spot& s) { return Fits(w, t, s.x, s.z, s.yaw, .01); }); }
static bool Smooth(const Truck& t, const Route& r) {
    for (size_t i = 1; i < r.size(); i++) { const double d = std::hypot(r[i].x - r[i - 1].x, r[i].z - r[i - 1].z); if (d > 1.7 || std::fabs(Turned(r[i].yaw - r[i - 1].yaw)) > 1.7 / t.turn) return false; }
    return true;
}
// drives it with the toy truck and says how it ended
static Driver::Now Run(Toy& toy, Driver& d, const Around& a, double seconds) {
    Input in; Driver::Now n = Driver::DRIVING;
    for (double t = 0; t < seconds; t += 1 / 60.) { n = d.Step(1 / 60., toy.s, a, &in); if (n != Driver::DRIVING && n != Driver::WAITING) return n; toy.Step(1 / 60., in); }
    return n;
}
struct Here : Guide {                                              // answers at once
    Answer a; Land land; std::vector<Round> trees; int asked = 0;
    Here(Answer x, Land l, std::vector<Round> t) : a(x), land(std::move(l)), trees(std::move(t)) {}
    void Ask(int, const Question& q) override { a = Think(q, land, {}, trees); asked++; }
    bool Told(int, Answer* out) override { *out = a; return true; }
};
int main() {
    const Truck t{ 1.4, 5, 5, 9, 7, .3, .18 }; const char* why = "";
    CHECK(Away({ 0, 0, PI / 2, { -1, 1, -5, 5 } }, 4, 0) == 0); NEAR(Away({ 0, 0, PI / 2, { -1, 1, -5, 5 } }, 0, 3), 2, 1e-6);

    { // open ground, straight and round
        const Ways w = Look(Flat(120, 120), t, {}, {});
        const Route r = Find(w, t, { 0, -40, 0 }, { 0, 40, 4, 8, false }, &why);
        CHECK(!r.empty()); CHECK(Length(r) < 80); CHECK(Clean(w, t, r)); CHECK(Smooth(t, r));
        const Route back = Find(w, t, { 0, 0, PI }, { 0, 40, 4, 8, false }, &why); CHECK(!back.empty()); CHECK(Smooth(t, back));
        const Route tail = Find(w, t, { 0, -40, 0 }, { 10, 20, 0, 1.5, true }, &why); CHECK(!tail.empty()); CHECK(Reached({ 10, 20, 0, 1.5, true }, t, tail.back().x, tail.back().z, tail.back().yaw));
    }
    { // a wall with one gap, trees, a pond
        std::vector<Box> wall{ { -31, 0, 0, { -29, 29, -1, 1 } }, { 31, 0, 0, { -29, 24, -1, 1 } } }; std::vector<Round> trees{ { 0, -14, .3 }, { 4, 12, .3 } };
        const Ways w = Look(Flat(120, 120, [](double, double) { return 0.f; }, [](double x, double z) { return std::hypot(x - 10, z + 25) < 8 ? (int)WATER : (int)GROUND; }), t, wall, trees);
        const Route r = Find(w, t, { 10, -45, 0 }, { 0, 35, 3, 7, false }, &why); CHECK(!r.empty()); CHECK(Clean(w, t, r));
        for (const Spot& s : r) { CHECK(std::hypot(s.x - 10, s.z + 25) > 8); if (std::fabs(s.z) < 1) CHECK(s.x > -2 && s.x < 60); }
        wall[1].e[0] = -40; const Ways shut = Look(Flat(120, 120), t, { { 0, 0, 0, { -60, 60, -1, 1 } } }, {}); CHECK(Find(shut, t, { 0, -45, 0 }, { 0, 35, 3, 7, false }, &why).empty()); CHECK(*why);
    }
    { // a steep bank with a ramp
        const auto y = [](double x, double z) { const double up = std::fabs(x - 30) < 8 ? std::clamp((z + 20) / 40, 0., 1.) : z > 0 ? 1. : 0.; return (float)(6 * up); };
        const Ways w = Look(Flat(120, 120, y), t, {}, {}); const Route r = Find(w, t, { -20, -45, 0 }, { -20, 40, 3, 7, false }, &why); CHECK(!r.empty());
        bool ramp = false; for (const Spot& s : r) { if (std::fabs(s.z) < 3 && std::fabs(s.x - 30) < 8) ramp = true; CHECK(!(std::fabs(s.z) < 1 && std::fabs(s.x - 30) > 9)); } CHECK(ramp);
    }
    { // a dead end: it has to back up to come out
        const Ways w = Look(Flat(100, 100), t, { { -4, 0, 0, { -1, 1, -16, 16 } }, { 4, 0, 0, { -1, 1, -16, 16 } }, { 0, 16, 0, { -5, 5, -1, 1 } } }, {});
        const Route r = Find(w, t, { 0, 5, 0 }, { 30, 0, 0, 4, false }, &why); CHECK(!r.empty()); CHECK(!r.empty() && r[1].back); CHECK(Clean(w, t, r));
    }
    { // the gate: on the road when there is one, with room for the truck
        const auto road_ = [](double x, double z) { return std::hypot(x, z) > 55 ? (int)OFF : std::fabs(z - 10) < 4 && x < 0 ? (int)ROAD : (int)GROUND; };
        const Ways w = Look(Flat(140, 140, [](double, double) { return 0.f; }, road_), t, {}, {}); Pose g; CHECK(Gate(w, t, 0, 0, &g)); CHECK(g.x < -40 && std::fabs(g.z - 10) < 5); CHECK(Fits(w, t, g.x, g.z, g.yaw)); CHECK(std::fabs(Turned(g.yaw - PI / 2)) < .8);
        Pose n; CHECK(Near(w, t, 20, 20, 0, 0, &n)); CHECK(std::hypot(n.x - 20, n.z - 20) < 3);
        const Ways no = Look(Flat(60, 60, [](double, double) { return 0.f; }, [](double x, double z) { return std::hypot(x, z) < 12 ? (int)GROUND : (int)WATER; }), t, {}, {}); CHECK(!Gate(no, t, 0, 0, &g));
        int asked = 0; Pose first, second;                         // the nearest one is refused: another one, some way off
        CHECK(Gate(w, t, 0, 0, &first) && Gate(w, t, 0, 0, &second, [&](const Pose&) { return ++asked > 1; }) && asked == 2 && std::hypot(first.x - second.x, first.z - second.z) >= 12);
        CHECK(!Gate(w, t, 0, 0, &second, [](const Pose&) { return false; }));
    }
    { // driving: both senses of the wheel, slow and quick steering
        std::mt19937 dice(7); std::uniform_real_distribution<double> d01(0, 1); int there = 0, all = 0, hits = 0; double worst = 0;
        for (int k = 0; k < 24; k++) {
            std::vector<Round> trees; for (int i = 0; i < 45; i++) { const double x = d01(dice) * 90 - 45, z = d01(dice) * 90 - 45; if (std::hypot(x + 40, z + 40) > 12 && std::hypot(x - 35, z - 35) > 12) trees.push_back({ x, z, .3 }); }
            const Land land = Flat(110, 110, [&](double x, double z) { return (float)(1.5 * std::sin(x / 17 + k) + 1.2 * std::cos(z / 15)); }); const Ways w = Look(land, t, {}, trees);
            const Goal goal{ 35, 35, 0, 1.6, k % 2 == 1 }; const Route r = Find(w, t, { -40, -40, PI / 4 }, goal, &why); if (r.empty()) { CHECK(*why); continue; }
            all++; Toy toy; toy.truck = t; toy.truck.turn = 7 + d01(dice) * 2.2; toy.side = k % 3 ? 1 : -1; toy.lag = .5 + d01(dice); toy.trees = trees; toy.land = &land; toy.s.x = -40; toy.s.z = -40; toy.s.yaw = PI / 4;
            Pilot d; Here guide{ {}, land, trees }; d.Start(1, t, goal, 7); Pilot::Now n = Pilot::GOING; Input in; double took = 0;
            for (; took < 400 && (n == Pilot::GOING || n == Pilot::WAITING); took += 1 / 60.) { n = d.Step(1 / 60., toy.s, {}, guide, &in); toy.Step(1 / 60., in); }
            const Goal near_{ 35, 35, 0, 3.2, goal.tail }; if (n == Pilot::THERE && Reached(near_, t, toy.s.x, toy.s.z, toy.s.yaw)) there++; else printf("try %d: ended with %d (%s) after %d ways at %.1f %.1f, hit %d, answer %.3f\n", k, n, d.why.c_str(), guide.asked, toy.s.x, toy.s.z, toy.hit, d.driver.feel.answer); worst = std::max(worst, (double)guide.asked); hits += toy.hit;
        }
        printf("%d of %d drives through trees arrived, at most %g ways asked for, %d touched a tree\n", there, all, worst, hits); CHECK(all >= 15); CHECK(there == all);
    }
    { // a person in the way, then gone; a machine that stays; a truck that does not move
        const Ways w = Look(Flat(120, 120), t, {}, {}); const Route r = Find(w, t, { 0, -50, 0 }, { 0, 50, 0, 2, false }, &why); Toy toy; toy.truck = t; toy.s.z = -50; Driver d; d.Go(r, t, 7);
        Around a; a.person = true; a.px = .5; a.pz = -10; Driver::Now n = Run(toy, d, a, 22); CHECK(n == Driver::WAITING && d.waits_for == Driver::PERSON); CHECK(toy.s.z + t.nose < -10.5); CHECK(std::fabs(toy.s.speed) < .05); a.person = false; CHECK(Run(toy, d, a, 60) == Driver::THERE);
        Toy two; two.truck = t; two.s.z = -50; d.Go(r, t, 7); Around b; b.boxes.push_back({ 0, 0, 0, { -2, 2, -3, 3 } }); two.walls = b.boxes; CHECK(Run(two, d, b, 60) == Driver::NEW_ROUTE); CHECK(!two.hit); CHECK(d.waits_for == Driver::MACHINE);
        Toy dead; dead.truck = t; dead.dead = true; dead.s.z = -50; d.Go(r, t, 7); CHECK(Run(dead, d, {}, 30) == Driver::STUCK);
    }
    { // someone runs out in front of it at full speed
        const Ways w = Look(Flat(160, 160), t, {}, {}); const Route r = Find(w, t, { 0, -70, 0 }, { 0, 70, 0, 2, false }, &why); Toy toy; toy.truck = t; toy.s.z = -70; Driver d; d.feel = { 1 / 9., 1 }; d.Go(r, t, 7); Input in; Around a; double near_ = 99;
        for (int i = 0; i < 60 * 40; i++) { if (toy.s.z > -10 && !a.person) { a.person = true; a.px = 0; a.pz = toy.s.z + t.nose + 6; } d.Step(1 / 60., toy.s, a, &in); toy.Step(1 / 60., in); if (a.person) near_ = std::min(near_, a.pz - toy.s.z - t.nose); if (a.person && toy.s.speed == 0) break; }
        printf("with someone 6 m before it at full speed it stops %.1f m short\n", near_); CHECK(near_ > .3);
    }
    { // a large map does not take long
        std::mt19937 dice(3); std::uniform_real_distribution<double> d01(0, 1); std::vector<Round> trees; for (int i = 0; i < 9000; i++) trees.push_back({ d01(dice) * 780 - 390, d01(dice) * 780 - 390, .3 });
        const auto t0 = std::chrono::steady_clock::now(); const Ways w = Look(Flat(800, 800, [](double x, double z) { return (float)(6 * std::sin(x / 60) + 5 * std::cos(z / 45)); }), t, {}, trees); const Route r = Find(w, t, { -380, -380, 0 }, { 370, 370, 0, 5, false }, &why);
        printf("800 x 800 m with 9000 trees: %.1f s, %.0f m, %s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), Length(r), why);
    }
    return Done();
}
