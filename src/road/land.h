// The ground as a truck sees it: heights, water, roads, and what stands about. Nothing in src/road knows of the game, so test/run.sh can try
// all of it alone. x and z are the game's, in meters; a yaw is atan2(x, z) of where the nose points, so it grows when one turns left.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace road {
constexpr double PI = 3.14159265358979323846;
inline double Turned(double a) { return std::remainder(a, 2 * PI); }

enum Kind : uint8_t { OFF, GROUND, ROAD, WATER };                  // OFF: beyond the edge of the map
struct Land {
    double x0 = 0, z0 = 0, cell = 1;                               // the corner of the first cell, and how large one is
    int w = 0, h = 0;
    std::vector<float> y;
    std::vector<uint8_t> kind;
    int At(double x, double z) const {                             // -1: outside
        const double i = std::floor((x - x0) / cell), k = std::floor((z - z0) / cell);
        return i >= 0 && k >= 0 && i < w && k < h ? (int)k * w + (int)i : -1;
    }
    double X(int i) const { return x0 + (i % w + .5) * cell; }
    double Z(int i) const { return z0 + (i / w + .5) * cell; }
};
// A machine or a thing from above: from its place, across from and to (+ is left), along from and to (+ is ahead)
struct Box { double x = 0, z = 0, yaw = 0; float e[4] = { -1, 1, -1, 1 }; };
struct Round { double x = 0, z = 0, r = .3; };                      // a tree, a rock, a person
double Away(const Box& b, double x, double z);                     // 0 inside it

// A trailer behind it. arm 0: there is none
struct Trail {
    double pin = 0, arm = 0;                                       // from the truck's place to the pin it hangs on (+ is ahead), and from there back to the middle of its wheels
    double half = 1.4, nose = 8, tail = 3;                         // from the middle of its wheels: half its width, how far it reaches ahead and back
};
// How a truck moves. It is measured from the place the game gives for it
struct Truck {
    double half = 1.4, nose = 4, tail = 4;                         // half its width, how far it reaches ahead and back
    double turn = 9;                                               // the radius of its tightest turn
    double fast = 7, climb = .30, lean = .18;                      // m/s; the steepest way up and the steepest slope across it, rise by run
    Trail trail{};                                                 // src/road/trail.*: with one it goes forward only
};

// What the way is looked for on: the land with everything that stands on it
struct Ways {
    Land land;
    std::vector<float> clear;                                      // m from the middle of a cell to the next thing one cannot drive on
    std::vector<float> gx, gz;                                     // the slope
    std::vector<float> cost;                                       // of a meter: less on a road, more on a slope
    double Clear(double x, double z) const { const int i = land.At(x, z); return i < 0 ? -1 : clear[(size_t)i]; }
};
constexpr float FAR_ENOUGH = 8;                                    // clear says no more than this
Ways Look(Land land, const Truck& truck, const std::vector<Box>& boxes, const std::vector<Round>& rounds);
// What it costs to get from each cell to the nearest of `to`, for something as wide as the truck. Infinite: there is no way
std::vector<float> Flow(const Ways& ways, const Truck& truck, const std::vector<int>& to);
}
