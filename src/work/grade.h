// Grading what the game's grade sticks mark: which ground belongs to it, what is over and under the mark, and which pass of a dozer's blade gets it
// furthest. Nothing here knows of the game: where the marks are and how high the ground is, is asked for. test/grade.cpp has a made-up one.
#pragma once
#include "../road/land.h"
#include <array>
#include <string>
#include <vector>

namespace grade {
struct Stick { double x = 0, z = 0, y = 0; };                       // y: the height of the mark
// One group of sticks, as the game itself lays it out. A pad of three and more is made of faces. All else is a strip along the course from stick to
// stick, half to each side; a single stick is a square, half to each side
struct Marks {
    bool road = false;
    std::vector<Stick> sticks; std::vector<std::array<int, 3>> faces; std::vector<int> course;
    double half = 3;
    bool Same(const Marks& o) const;
};
double Inside(const Marks& m, double x, double z);                 // m to the edge of what is marked, below 0 outside of it
struct Edge { double x = 0, y = 0, z = 0, ax = 1, az = 0, width = 4; };      // the blade's cutting edge: its middle, which way it lies, how long it is

struct Source {
    virtual ~Source() = default;
    virtual double Height(double x, double z) = 0;                 // of the ground. NAN: there is none
    virtual bool Mark(double x, double z, double* y) = 0;          // how high it is to be. The game knows that beside the area too
};

// ---- the area and a strip round it, in cells
enum Cell : uint8_t { NOT, OUTSIDE, BESIDE, RIM, IN_IT };          // NOT: not looked at. BESIDE: outside, but what is heaped there slides back in. RIM: the last bit at its edge: graded along, but not judged
struct Sum { double over = 0, under = 0, off = 0, good = 1, area = 0; double Net() const { return over - under; } };      // m3 over and under the mark; off: both; good: the share that is near enough
class Plot {
public:
    bool Lay(const Marks& m);                                      // false: it is too large, or nothing
    void Look() { at = 0; }                                        // look at the ground anew
    bool Step(Source& s, int cells);                               // true: all of it was looked at
    void Solid(const std::vector<road::Round>& rounds, const std::vector<road::Box>& boxes);      // what stands there and is not to be touched
    Sum Count() const;
    bool SolidInside() const;
    int At(double x, double z) const { const double i = std::floor((x - x0) / cell), k = std::floor((z - z0) / cell); return i >= 0 && k >= 0 && i < w && k < h ? (int)k * w + (int)i : -1; }
    double x0 = 0, z0 = 0, cell = .5; int w = 0, h = 0;
    std::vector<uint8_t> kind, solid; std::vector<float> mark, y, first;      // first: as it was when the job began. What lies higher beside the area now was pushed there
private:
    std::vector<int> list; size_t at = 0;
};
constexpr double NEAR_ENOUGH = .08;                                // m over or under the mark
constexpr double ROUND_IT = 11;                                    // m round the area that are looked at: a dozer stands there
bool Good(const Sum& s);

// ---- a pass
struct Tool {                                                      // the dozer and its blade
    double width = 4.2, lead = 4, tail = 4.2, half = 1.6;          // lead: from its place to the edge. tail: from its place back
    double holds = 3.7, layer = .15, fill = .12, up = .9, down = .45;          // m3 before the blade, m it takes off and lays down in one go, how far the edge goes over and under the tracks
};
struct Point { double x = 0, z = 0; };
constexpr double STEP = .5;                                        // m between two points of a pass
struct Pass {
    std::vector<Point> way;                                        // of the edge's middle
    std::vector<float> over;                                       // how far over the mark the edge is held at each
    double gain = 0;                                               // m3 that get to where they belong
    bool out = false;                                              // it ends outside: there is too much dirt
    double Yaw() const;                                            // where it starts to
};
class Planner {
public:
    void Start(const Plot& plot, const Marks& m, const Tool& t, double x, double z);      // from where the dozer is
    bool Step(const Plot& plot, int cells);                        // true: done
    Pass best;                                                     // without a way: there is nothing left that is worth a pass
    void Avoid(const Pass& p);                                     // the dozer did not get to where that one starts
    void Forgive() { bad.clear(); }
private:
    struct Lane { std::vector<Point> p; int from = 0, to = 0; };   // its points from..to are where a pass may start
    void Straight(const Plot& plot, double x, double z, double yaw, double length, double before);
    double Try(const Plot& plot, const Lane& l, int start);        // what was looked at. Sets best when it is better
    std::vector<Lane> lanes; size_t lane = 0; int start = 0; Tool tool; double from_x = 0, from_z = 0, surplus = 0, best_rate = 0;
    struct Was { double x, z, yaw; }; std::vector<Was> bad;
    std::vector<float> ground, marks, mean, floor_, high; std::vector<uint8_t> kinds;
};
}
