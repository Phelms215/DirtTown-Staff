// What a worker looks like: which of the game's garments they wear and in what color, the same each time for the same person. And how a name is placed on
// the screen. No calls into the game.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace work {
struct Color { float r = 1, g = 1, b = 1; };                       // what the game multiplies a picture's colors with
// The game's own lists, an outfit to a line: hair or a cap, goggles, boots, pants, and what is worn on top
struct Wardrobe { std::vector<std::vector<int>> summer, winter; };
struct Look {
    std::vector<int> wears; std::vector<Color> colors;             // one color for each garment
    Color skin; float tall = 1;                                    // of the game's own figure
};
Look LookOf(uint32_t person, const Wardrobe& from, bool snow);

// A place in the world, seen from the eye. yaw 0 looks to -z, and more is to the right. fov: degrees from top to bottom
struct Seen { bool there = false; double x = 0, y = 0, away = 0; };  // x, y: of the picture, from the left and from the top
Seen SeenFrom(const double eye[3], double yaw, double pitch, double fov, double wide, double high, const double at[3]);
double NameShows(double away, double within);                       // 0..1: full when near, gone at within
}
