// What is on a truck: reading an item's file and its model, and where things lie on the deck. With files as arguments it says what it makes of those
#include "../src/work/show.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
using namespace work;
static bool At(double a, double b) { return std::fabs(a - b) < 1e-4; }
static void Put(const char* f, const std::string& s) { std::ofstream(f, std::ios::binary) << s; }
struct P { const char* name; int on; float v[7]; };
static std::string Mesh(const std::vector<P>& parts) {             // each part one triangle: 0 0 0, 1 0 0, 0 2 3
    std::string b = "DIGM"; const auto U = [&](uint32_t n) { b.append((const char*)&n, 4); }; const uint32_t n = (uint32_t)parts.size(); for (uint32_t x : { 4u, n, n, 3 * n, 3 * n }) U(x);
    for (const P& p : parts) { char name[32] = {}; snprintf(name, 32, "%s", p.name); b.append(name, 32); b.append((const char*)&p.on, 4); b.append((const char*)p.v, 28); }
    for (uint32_t i = 0; i < n; i++) for (uint32_t x : { i, 0u, 3 * i, 3u, 3 * i }) U(x);
    for (uint32_t i = 0; i < n; i++) for (const auto& t : { std::initializer_list<float>{ 0, 0, 0 }, { 1, 0, 0 }, { 0, 2, 3 } }) { for (float f : t) b.append((const char*)&f, 4); b.append(16, '\0'); }
    for (uint32_t i = 0; i < n; i++) for (uint32_t k = 0; k < 3; k++) U(k);
    return b + "more";
}
int main(int argc, char** argv) {
    Body b; std::string why;
    if (argc > 1) { for (int i = 1; i < argc; i++) { const std::string f = argv[i]; if (Read(f, "x", &b, &why)) printf("%-34s %.1f x %.1f x %.1f z %.1f..%.1f %s %s %s %s turn %.1f half %.2f\n", f.substr(f.rfind('/') + 1).c_str(), b.Wide(), b.Long(), b.High(), b.lo[2], b.hi[2], Fits(b) ? "deck" : b.rig.gas.empty() ? "TOO BIG" : "drives", b.rig.gas.c_str(), b.rig.steer.c_str(), b.rig.brake.c_str(), b.rig.truck.turn, b.rig.truck.half); else printf("%s: %s\n", f.c_str(), why.c_str()); } return 0; }
    Put("build-test/m.mesh", Mesh({ { "body", -1, { 0, 0, 0, 0, 0, 0, 1 } }, { "arm", 0, { 0, 1, 0, 0, .70710678f, 0, .70710678f } }, { "hand", 1, { 0, 0, 2, 0, 0, 0, 1 } }, { "cab_x", 0, { 0, 50, 0, 0, 0, 0, 1 } } }));
    Put("build-test/m.toml", "name = \"M\"\nodd = { a = [1, 2,\n 3] }\n[model]\nfile = \"m.mesh\"   # its shape\noffset = [0, -0.5, 0]\ninside = [\"cab_\"]\nframes = [\n  { body = \"x\" },\n]\n[[axle]]\nz = 2\ntrack = 1.8\n[[axle]]\nz = -1.5\ntrack = 1.6\n[[road_drive]]\nthrottle = \"go.value\"\nsteer = \"-wheel.value\"\npark = \"hold.value\"\nsteer_max_deg = 40\n[[control]]\nname = \"go\"\n[[control]]\nname = \"wheel\"\n");
    CHECK(Read("build-test/m.toml", "m", &b, &why)); CHECK(b.rest.size() == 4 && b.hide[3] && !b.hide[1]);
    // the arm is turned a quarter to the left: its forward looks left. The hand hangs 2 before it
    CHECK(At(b.rest[1].at[1], .5) && At(b.rest[1].z[0], 1) && At(b.rest[1].x[2], -1)); CHECK(At(b.rest[2].at[0], 2) && At(b.rest[2].at[1], .5) && At(b.rest[2].at[2], 0)); CHECK(At(b.hi[0], 5) && At(b.lo[1], -.5) && At(b.hi[1], 2.5) && At(b.lo[2], -1) && At(b.hi[2], 3));
    CHECK(b.rig.gas == "go" && b.rig.steer == "wheel" && b.rig.brake.empty() && b.rig.truck.turn > 5 && b.rig.truck.turn < 6 && At(b.rig.truck.half, 1.3));
    Put("build-test/n.toml", "[model]\nfile = \"m.mesh\"\naxes = [\"forward\", \"left\", \"up\"]\n[road_drive]\nthrottle = \"gaz.value\"\nsteer = \"wheel.value\"\n[[control]]\nname = \"wheel\"\n");
    CHECK(Read("build-test/n.toml", "n", &b, &why)); CHECK(At(b.rest[0].x[2], 1) && At(b.rest[0].y[0], 1) && At(b.rest[0].z[1], 1) && b.hi[2] > 4.9 && b.rig.gas.empty());      // a script is between the lever and the wheels
    Put("build-test/n.toml", "[model]\nfile = \"none.mesh\"\n"); CHECK(!Read("build-test/n.toml", "n", &b, &why) && !why.empty()); Put("build-test/n.toml", "[body]\n"); CHECK(!Read("build-test/n.toml", "n", &b, &why)); CHECK(!Read("build-test/none.toml", "n", &b, &why));
    { const std::string all = Mesh({ { "a", -1, { 0, 0, 0, 0, 0, 0, 1 } }, { "b", 0, { 0, 0, 0, 0, 0, 0, 1 } } }); Put("build-test/n.toml", "[model]\nfile = \"n.mesh\"\n"); for (size_t cut = 0; cut + 4 < all.size(); cut += 7) { Put("build-test/n.mesh", all.substr(0, cut)); CHECK(!Read("build-test/n.toml", "n", &b, &why)); }
      for (size_t i = 4; i < 200; i++) { std::string s = all; s[i] = (char)0xEE; Put("build-test/n.mesh", s); Read("build-test/n.toml", "n", &b, &why); } }      // broken files must not take the game down
    auto v = Lay({ { 1, 2 } }, 5.3); CHECK(v.size() == 1 && At(v[0].z, -2.65)); v = Lay({ { 2, 7 } }, 5.3); CHECK(v.size() == 1 && At(v[0].z, -3.6));
    v = Lay({ { 1, 1.12 }, { 1, 1.12 }, { 1, 9 }, { 1, 1.12 }, { 1, 1.12 }, { 1, 1.12 }, { 1, 1 } }, 5.3); CHECK(v.size() == 4 && v[2].which == 3 && v[0].z - v[1].z > 1.2 && v.back().z - .56 >= -5.3); CHECK(Lay({}, 5).empty());
    return Done();
}
