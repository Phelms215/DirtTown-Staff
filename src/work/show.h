// What is on a truck: how a thing looks, how big it is and whether it can drive in by itself, all of it from its item's file and its model.
// And where each thing lies on the deck. Nothing here asks the game
#pragma once
#include "rigs.h"
#include <cstdint>
#include <string>
#include <vector>

namespace work {
struct Rest { float x[3] = { 1, 0, 0 }, y[3] = { 0, 1, 0 }, z[3] = { 0, 0, 1 }, at[3] = {}; };      // how a part stands when nothing moves: left, up, forward, place
struct Body {
    std::string mesh;                                              // the model's file
    std::vector<Rest> rest;                                        // for each part, in the model's place with +x left, +y up, +z forward
    std::vector<char> hide;                                        // parts one sees from the seat only
    double lo[3] = {}, hi[3] = {};                                 // the room it takes
    Rig rig;                                                       // how to drive it. gas is empty: nobody can
    double Wide() const { return hi[0] - lo[0]; } double Long() const { return hi[2] - lo[2]; } double High() const { return hi[1] - lo[1]; }
};
bool Read(const std::string& toml, const std::string& item, Body* out, std::string* why);      // an item's file, and the model beside it
constexpr double WIDEST = 4.3, LONGEST = 8.2, OWN = 7;             // m of what still goes on a deck, though it may stand out behind. One that can be driven in and is longer than OWN comes by itself
bool Fits(const Body& b);
struct Size { double wide, length; };
struct Spot { size_t which; double z; };                           // z: its middle, from the front of the deck, below 0
std::vector<Spot> Lay(const std::vector<Size>& things, double deck);      // one behind the other. What does not find room is not shown. A single thing goes in the middle
}
