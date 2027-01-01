// A truck with a long trailer: only forward, and room for both
#include "check.h"
#include "yard.h"
#include "../src/road/pilot.h"
#include "../src/road/trail.h"
#include <algorithm>
#include <chrono>
#include <random>
using namespace road;

// made up, as large as such a pair is. Measured from the middle of the truck's rear wheels
static Truck Semi() { Truck t{ 1.35, 7.5, 1.5, 8.5, 6, .2, .14, {} }; t.trail = { .4, 10.5, 1.5, 11.6, 3.4 }; return t; }
static bool Clean(const Ways& w, const Truck& t, Route r, double tow) {
    if (!Fits(w, t, r[0].x, r[0].z, r[0].yaw, .01) || !TrailFits(w, t, r[0].x, r[0].z, r[0].yaw, tow, .01)) return false;
    for (size_t i = 1; i < r.size(); i++) {
        if (r[i].back) return false;
        tow = Swing(t, tow, { r[i - 1].x, r[i - 1].z, r[i - 1].yaw }, { r[i].x, r[i].z, r[i].yaw });
        if (!Fits(w, t, r[i].x, r[i].z, r[i].yaw, .01) || !TrailFits(w, t, r[i].x, r[i].z, r[i].yaw, tow, .05) || std::fabs(Turned(r[i].yaw - tow)) > FOLD + .05) return false;
    }
    return true;
}
struct Here : Guide {
    Answer a; Land land; std::vector<Box> boxes; std::vector<Round> trees; int asked = 0;
    void Ask(int, const Question& q) override { a = Think(q, land, boxes, trees); asked++; }
    bool Told(int, Answer* out) override { *out = a; return true; }
};
static Pilot::Now Go(Here& h, Toy& toy, const Goal& g, double most, std::string* why = nullptr, const std::function<void(double, Around&)>& each = {}) {
    Pilot p; Input in; toy.land = &h.land; toy.trees = h.trees; p.Start(1, toy.truck, g, toy.truck.fast);
    Around a; a.boxes = h.boxes;
    for (double s = 0; s < most; s += 1 / 60.) { if (each) each(s, a); toy.walls = a.boxes; const auto n = p.Step(1 / 60., toy.s, a, h, &in); toy.Step(1 / 60., in); if (n == Pilot::THERE || n == Pilot::FAILED) { if (why) *why = p.why; return n; } }
    if (why) *why = "time is up";
    return Pilot::GOING;
}
static Toy At(const Truck& t, double x, double z, double yaw) { Toy y; y.truck = t; y.s.x = x; y.s.z = z; y.s.yaw = yaw; y.s.tow = yaw; return y; }

int main() {
    const Truck t = Semi(); const char* why = "";
    { // the trailer runs in the truck's track, comes straight on a straight, and cuts the corner in a turn
        NEAR(Swing(t, 0, { 0, 0, 0 }, { 0, 5, 0 }), 0, 1e-9);
        double tow = .6; for (int i = 0; i < 60; i++) tow = Swing(t, tow, { 0, (double)i, 0 }, { 0, i + 1., 0 }); NEAR(tow, 0, .01);
        Pose p{ 0, 0, 0 }; tow = 0; const double r = 20; for (int i = 0; i < 400; i++) { const Pose q{ p.x + std::sin(p.yaw + .0125) * .5, p.z + std::cos(p.yaw + .0125) * .5, p.yaw + .5 / r }; tow = Swing(t, tow, p, q); p = q; }
        const Pose a = Wheels(t, p.x, p.z, p.yaw, tow); const double cx = p.x + std::cos(p.yaw) * r, cz = p.z - std::sin(p.yaw) * r; NEAR(std::hypot(a.x - cx, a.z - cz), std::sqrt(r * r + .16 - 10.5 * 10.5), .15);
        NEAR(Behind(t), 13.5, 1e-9); NEAR(Wide(t), 1.5, 1e-9); CHECK(Turned(p.yaw - tow) > .4);
    }
    { // open ground: there, round, and beside a place without standing on it
        const Ways w = Look(Flat(160, 160), t, {}, {});
        const Route r = Find(w, t, { 0, -50, 0 }, { 0, 45, 0, 4, false }, &why); CHECK(!r.empty() && Clean(w, t, r, 0));
        const Route round = Find(w, t, { 0, 0, 0 }, { 0, -50, 0, 5, false }, &why); CHECK(!round.empty() && Clean(w, t, round, 0) && Length(round) > 60);
        Goal by{ 5, 10, 6, 12, false }; by.beside = true; const Route b = Find(w, t, { 0, -50, 0 }, by, &why); CHECK(!b.empty() && Clean(w, t, b, 0));
        if (!b.empty()) { const double tow = Swung(t, 0, b); CHECK(Reached(by, t, b.back().x, b.back().z, b.back().yaw, tow)); CHECK((by.x - b.back().x) * std::sin(b.back().yaw) + (by.z - b.back().z) * std::cos(b.back().yaw) < t.nose); }
    }
    { // a narrow road with a bend: wide enough for the truck, and not for what its trailer cuts off. A little wider, and it goes
        const auto lane = [&](double half) { return Look(Flat(140, 140, [](double, double) { return 0.f; }, [=](double x, double z) { return (std::fabs(x) < half && z < half) || (std::fabs(z) < half && x > -half) ? (int)ROAD : (int)WATER; }), t, {}, {}); };
        Truck solo = t; solo.trail = {};
        const Ways tight = lane(4.2); CHECK(!Find(tight, solo, { 0, -40, 0 }, { 50, 0, 0, 5, false }, &why).empty()); CHECK(Find(tight, t, { 0, -40, 0 }, { 50, 0, 0, 5, false }, &why).empty()); CHECK(std::string(why).find("back up") != std::string::npos);
        const Ways wide = lane(7); const Route r = Find(wide, t, { 0, -40, 0 }, { 50, 0, 0, 5, false }, &why); CHECK(!r.empty() && Clean(wide, t, r, 0));
    }
    { // a dead end: a truck alone backs out of it, one with a trailer says why it does not
        std::vector<Box> pen{ { -4, 0, 0, { -1, 1, -25, 20 } }, { 4, 0, 0, { -1, 1, -25, 20 } }, { 0, 20, 0, { -5, 5, -1, 1 } } }; const Ways w = Look(Flat(120, 120), t, pen, {});
        Truck solo = t; solo.trail = {}; CHECK(!Find(w, solo, { 0, 5, 0 }, { 30, 0, 0, 4, false }, &why).empty()); CHECK(Find(w, t, { 0, 5, 0 }, { 30, 0, 0, 4, false }, &why).empty() && std::string(why).find("back up") != std::string::npos);
        const auto from = std::chrono::steady_clock::now(); Here h; h.land = Flat(120, 120); h.boxes = pen; Toy toy = At(t, 0, 5, 0); std::string say; CHECK(Go(h, toy, { 30, 0, 0, 4, false }, 300, &say) == Pilot::FAILED && say.find("back up") != std::string::npos && toy.most_back > -.1);
        printf("dead end: told after %d questions, %.1f s\n", h.asked, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count());
    }
    { // an island, and a crest it would ground on
        const Ways w = Look(Flat(130, 130, [](double, double) { return 0.f; }, [](double x, double z) { const double r = std::hypot(x, z); return r > 20 && r < 30 ? (int)WATER : (int)GROUND; }), t, {}, {});
        CHECK(Find(w, t, { 0, -45, PI / 2 }, { 0, 0, 0, 5, false }, &why).empty() && *why); Pose g; CHECK(!Gate(w, t, 0, 0, &g));
        const Ways hump = Look(Flat(130, 130, [](double, double z) { return (float)(1.2 * std::max(0., 1 - std::fabs(z) / 6.5)); }, [](double x, double) { return std::fabs(x) < 6 ? (int)GROUND : (int)WATER; }), t, {}, {}); CHECK(!TrailFits(hump, t, 0, 5, 0, 0)); CHECK(Find(hump, t, { 0, -40, 0 }, { 0, 40, 0, 5, false }, &why).empty());
    }
    { // where it comes in: all of it on the map, straight
        const Ways w = Look(Flat(160, 160, [](double, double) { return 0.f; }, [](double x, double z) { return x < 0 && std::fabs(z - 10) < 6 ? (int)ROAD : (int)GROUND; }), t, {}, {}); Pose g; CHECK(Gate(w, t, 10, 0, &g)); CHECK(g.x < -50 && std::fabs(g.z - 10) < 7); CHECK(TrailFits(w, t, g.x, g.z, g.yaw, g.yaw));
        // it cannot turn round, and there is another side of the map to leave by
        const auto strip = [](double x, double) { return std::fabs(x) < 7 ? (int)GROUND : (int)WATER; }; const Ways s = Look(Flat(60, 160, [](double, double) { return 0.f; }, strip), t, {}, {});
        Goal home{ 0, -60, 0, 5, false }; CHECK(Find(s, t, { 0, 0, 0 }, home, &why).empty()); home.edge = true; const Route out = Find(s, t, { 0, 0, 0 }, home, &why); CHECK(!out.empty() && out.back().z > 60 && Clean(s, t, out, 0));
    }
    { // driven: a loop and back, with trees about, its game steering the other way
        for (const double side : { 1., -1. }) {
            Here h; h.land = Flat(160, 160); h.trees = { { 20, 0, .3 }, { -20, 12, .3 }, { 3, 45, .3 } }; Toy toy = At(t, 0, -50, 0); toy.side = side; std::string say;
            CHECK(Go(h, toy, { 10, 30, 0, 4, false }, 300, &say) == Pilot::THERE); CHECK(Go(h, toy, { 0, -50, 0, 5, false }, 400, &say) == Pilot::THERE); if (!say.empty()) printf("loop: %s\n", say.c_str());
            CHECK(!toy.folded && !toy.hit && toy.most_back > -.1);
        }
    }
    { // a machine is driven into the corner its trailer cuts: it stops or goes round, and does not take it along. A person there: it waits
        const Route bend = Find(Look(Flat(140, 140), t, {}, {}), t, { 0, -40, 0 }, { 45, 0, 0, 4, false }, &why); CHECK(!bend.empty());
        double tow = 0; Pose in{}; for (size_t i = 1; i < bend.size(); i++) { tow = Swing(t, tow, { bend[i - 1].x, bend[i - 1].z, bend[i - 1].yaw }, { bend[i].x, bend[i].z, bend[i].yaw }); if (i == bend.size() * 2 / 3) in = Wheels(t, bend[i].x, bend[i].z, bend[i].yaw, tow); }
        CHECK(Cuts(t, 0, bend, { { in.x, in.z, 0, { -.5f, .5f, -.5f, .5f } } }, false, 0, 0) >= 0); CHECK(Cuts(t, 0, bend, {}, true, in.x, in.z) >= 0); CHECK(Cuts(t, 0, bend, { { -40, 40, 0, { -2, 2, -2, 2 } } }, false, 0, 0) < 0);
        Here h; h.land = Flat(140, 140); Toy toy = At(t, 0, -40, 0); std::string say;
        CHECK(Go(h, toy, { 45, 0, 0, 4, false }, 400, &say, [&](double s, Around& a) { if (s > 4 && a.boxes.empty()) { a.boxes.push_back({ in.x, in.z, .4, { -1.5f, 1.5f, -2, 2 } }); h.boxes = a.boxes; } a.person = s > 12 && s < 25; a.px = toy.s.x + std::sin(toy.s.yaw) * 10; a.pz = toy.s.z + std::cos(toy.s.yaw) * 10; }) == Pilot::THERE); CHECK(!toy.hit && !toy.folded);
    }
    { // many sites with trees and machines: whatever it does, it never backs up, folds or runs into anything
        std::mt19937 dice(5); std::uniform_real_distribution<double> d01(0, 1); int there = 0, told = 0; double longest = 0;
        for (int k = 0; k < 24; k++) {
            Here h; h.land = Flat(150, 150, [&](double x, double z) { return (float)(.8 * std::sin(x / 22 + k) + .8 * std::cos(z / 27)); });
            for (int i = 0; i < 25; i++) { const double x = d01(dice) * 140 - 70, z = d01(dice) * 140 - 70; if (std::hypot(x, z + 50) > 16) h.trees.push_back({ x, z, .3 }); }
            for (int i = 0; i < 4; i++) { const double x = d01(dice) * 110 - 55, z = d01(dice) * 90 - 25; h.boxes.push_back({ x, z, d01(dice) * 6, { -1.5f, 1.5f, -3, 3 } }); }
            Toy toy = At(t, 0, -48, 0); std::string say; Goal g{ d01(dice) * 80 - 40, d01(dice) * 60 - 10, 5, 11, false }; g.beside = true; const auto from = std::chrono::steady_clock::now();
            const auto n = Go(h, toy, g, 600, &say); longest = std::max(longest, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count());
            CHECK(!toy.hit && !toy.folded && toy.most_back > -.1); CHECK(n == Pilot::THERE || n == Pilot::FAILED); (n == Pilot::THERE ? there : told)++; if (n != Pilot::THERE) printf("%d: %s\n", k, say.c_str());
        }
        printf("with a trailer: %d of 24 got there, %d said why not, the slowest took %.1f s to work out and drive\n", there, told, longest); CHECK(there > 14);
    }
    return Done();
}
