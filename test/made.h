// Made-up machines as an item's file describes them: parts that hang on each other by hinges, rams, controls, tracks. Write() puts one into such a file, Stand()
// says where its parts are when its hinges are turned, worked out from the hinges alone
#pragma once
#include "../src/work/plant.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using V3 = std::array<double, 3>;
struct Hinge { std::string name, parent, child; V3 at, axis; double lo, hi, start = 0; std::string ask, more; };      // degrees. more: what else stands in it
struct Made {
    std::string name = "Made up", drive, extra; std::vector<Hinge> hinges; std::map<std::string, V3> boxes;      // boxes: half sizes, around each part's own middle
    struct Lever { std::string name, minus, plus, kind = "axis", label; }; std::vector<Lever> levers; std::string tool = "bucket"; double tracks = 1, wide = .6, length = 4; bool pinned = true;
    static std::string N(const V3& v) { char s[96]; snprintf(s, sizeof s, "[%.4f, %.4f, %.4f]", v[0], v[1], v[2]); return s; }
    std::string Write() const {
        std::string o = "# made up\nname = \"" + name + " - a longer text\"\nnumbers = { a = [1, 2.5e0, -3], b = { c = 'x' } } # and so on\n[engine]\nname = \"engine\"\n"; char s[400];
        o += "[[body]]\nname = \"frame\"\norigin = [0.0, 0.5, 0.0]\n[[body.shape]]\nbox = [" + std::to_string(tracks) + ", 0.3, 1.0]\n";
        for (const Hinge& h : hinges) { const auto b = boxes.find(h.child); const V3 half = b == boxes.end() ? V3{ .1, .1, .1 } : b->second; o += "[[body]]\nname = \"" + h.child + "\"\norigin = " + N(h.at) + "\n  [[body.shape]]\n  box = " + N(half) + "\n  at = " + N(h.at) + "\n"; }
        for (const Hinge& h : hinges) { snprintf(s, sizeof s, "min_deg = %.2f\nmax_deg = %.2f\nstart_deg = %.2f\n", h.lo, h.hi, h.start); o += "[[joint]]\nname = \"" + h.name + "\"\nkind = \"hinge\"\nparent = \"" + h.parent + "\"\nchild = \"" + h.child + "\"\nat = " + N(h.at) + "\naxis = " + N(h.axis) + "\n" + s + h.more + "\n"; }
        for (const Hinge& h : hinges) if (!h.ask.empty()) o += "[[ram]]\njoint = \"" + h.name + "\"\nask = \"" + (h.ask[0] == '-' ? "-" + h.ask.substr(1) : h.ask) + ".value\"\n";
        for (const Lever& l : levers) { o += "[[control]]\nname = \"" + l.name + "\"\nkind = \"" + l.kind + "\"\n"; if (!l.label.empty()) o += "label = \"" + l.label + "\"\n"; if (!l.minus.empty()) o += "ends = [\n  \"" + l.minus + "\",\n  \"" + l.plus + "\", # the other end\n]\n"; }
        const double r = .4, n = 8; if (tracks > 0) { snprintf(s, sizeof s, "[[track_pair]]\nname = \"tracks\"\nbody = \"frame\"\nx = %.3f\nwidth = %.3f\nstations = 8\nspacing = %.4f\nradius = %.2f\n", tracks, wide, (length - 2 * r) / (n - 1), r); o += s; }
        if (!tool.empty()) o += "[coupler]\nbody = \"" + tool + "\"\n";
        if (pinned) o += "[[grade_hold]]\nedge = \"pinned\"\n";
        return o + drive + extra;
    }
};
inline V3 Spin(const V3& v, const V3& a, double by) {              // turned round an axis
    const double c = std::cos(by), s = std::sin(by), d = (v[0] * a[0] + v[1] * a[1] + v[2] * a[2]) * (1 - c);
    return { v[0] * c + (a[1] * v[2] - a[2] * v[1]) * s + a[0] * d, v[1] * c + (a[2] * v[0] - a[0] * v[2]) * s + a[1] * d, v[2] * c + (a[0] * v[1] - a[1] * v[0]) * s + a[2] * d };
}
struct Place { V3 x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 }, at{}; V3 Of(const V3& p) const { V3 o; for (size_t k = 0; k < 3; k++) o[k] = at[k] + x[k] * p[0] + y[k] * p[1] + z[k] * p[2]; return o; } V3 Way(const V3& p) const { V3 o; for (size_t k = 0; k < 3; k++) o[k] = x[k] * p[0] + y[k] * p[1] + z[k] * p[2]; return o; } };
inline std::map<std::string, Place> Stand(const Made& m, const std::map<std::string, double>& angle, const Place& frame) {      // angles in radians, by the hinge
    std::map<std::string, Place> p{ { "frame", frame } };
    for (size_t round = 0; round < m.hinges.size(); round++) for (const Hinge& h : m.hinges) if (p.count(h.parent) && !p.count(h.child)) {
        const Place& on = p[h.parent]; const double a = angle.count(h.name) ? angle.at(h.name) : h.start * 3.14159265358979 / 180; Place q;
        q.x = on.Way(Spin({ 1, 0, 0 }, h.axis, a)); q.y = on.Way(Spin({ 0, 1, 0 }, h.axis, a)); q.z = on.Way(Spin({ 0, 0, 1 }, h.axis, a));
        const V3 back = Spin(h.at, h.axis, a); q.at = on.Of({ h.at[0] - back[0], h.at[1] - back[1], h.at[2] - back[2] }); p[h.child] = q;
    }
    return p;
}
inline work::HingesNow Now(const Made& m, const work::Plant& p, const std::map<std::string, double>& angle, const Place& frame, const V3& teeth, double width) {      // teeth: with every hinge at 0
    const auto all = Stand(m, angle, frame); work::HingesNow h; const auto to = [](const V3& v, double* d) { for (size_t k = 0; k < 3; k++) d[k] = v[k]; };
    to(frame.x, h.left); to(frame.y, h.up); to(frame.z, h.ahead); h.width = width;
    for (size_t i = 0; i < 4; i++) for (const Hinge& q : m.hinges) if (q.name == p.hinge[i]) { to(all.at(q.child).Of(q.at), h.at[i]); if (i == 3) { to(all.at(q.child).z, h.bucket); to(all.at(q.child).Of(teeth), h.teeth); } }
    return h;
}

// ---- a few of them
constexpr const char* TRAVEL = "[[filter]]\nname = \"travel\"\nthrottle = \"go.value\"\nsteer = \"round.value\"\n[[hydrostatic_drive]]\nleft = \"travel.left\"\nright = \"travel.right\"\nbrake = \"stop.value\"\ntop_speed = 2.5\n";
inline Made Large() {                                              // about 25 t, its arm drawn ahead of it. A script drives the tracks, and there is a lever for each track too
    Made m; m.name = "Large one"; m.tracks = 1.2; m.wide = .6; m.length = 4.3; m.tool = "hitch";
    m.hinges = { { "turntable", "frame", "house", { 0, 1.1, 0 }, { 0, -1, 0 }, -180, 180, 0, "slewing", "turns = true" }, { "foot", "house", "boom", { -.1, 1.8, .1 }, { -1, 0, 0 }, -40, 30, 0, "up_down", "" }, { "elbow", "boom", "stick", { -.1, 4, 5.4 }, { 1, 0, 0 }, -60, 36, 0, "in_out", "" },
        { "wrist", "stick", "hitch", { -.1, 1.15, 5.1 }, { 1, 0, 0 }, 50, 175, 90, "curl", "" }, { "catch", "hitch", "latch", { -.1, 1, 5.1 }, { 1, 0, 0 }, 0, 1, 0, "", "" } };
    m.boxes["house"] = { 1.3, .9, 2.6 };
    m.levers = { { "drive", "reverse", "forward", "axis", "" }, { "drive_steer", "left", "right", "axis", "" }, { "left_track", "reverse", "forward", "axis", "" }, { "right_track", "reverse", "forward", "axis", "" }, { "up_down", "lower", "raise", "axis", "" }, { "slewing", "left", "right", "axis", "" }, { "in_out", "out", "in", "axis", "" }, { "curl", "dump", "curl", "axis", "" }, { "stop", "", "", "hold", "" },
        { "safe", "", "", "press", "Hydraulic lock" }, { "lock", "", "", "press", "Attachment lock" } };
    m.drive = "[[hydrostatic_drive]]\nleft = \"script_left.value\"\nright = \"script_right.value\"\nbrake = \"stop.value\"\ntop_speed = 2.2\n"; return m;
}
inline Made Mini() {                                               // 3.5 t: its arm is drawn folded back over it, and its foot swings to the side. Most controls are the other way round
    Made m; m.name = "Small one"; m.tracks = .72; m.wide = .3; m.length = 2.1; m.tool = "hitch";
    m.hinges = { { "turntable", "frame", "house", { 0, .55, 0 }, { 0, 1, 0 }, -180, 180, 0, "-slewing", "turns = true" }, { "offset", "house", "foot", { 0, .6, .85 }, { 0, -1, 0 }, 105, 235, 180, "offset", "" }, { "boom", "foot", "boom", { .05, .75, .7 }, { 1, 0, 0 }, -50, 65, 38, "up_down", "" },
        { "stick", "boom", "stick", { .05, 1.1, -1.72 }, { 1, 0, 0 }, -150, -30, -90, "-in_out", "" }, { "bucket", "stick", "hitch", { .05, 1.2, -3.04 }, { -1, 0, 0 }, -162, 17, -60, "curl", "" }, { "dozer", "frame", "dozer", { 0, .4, 1.5 }, { -1, 0, 0 }, -20, 20, 0, "dozer", "" } };
    m.boxes["house"] = { .7, .5, 1 }; m.boxes["dozer"] = { .8, .2, .05 };
    m.levers = { { "go", "forward", "reverse", "axis", "" }, { "round", "right", "left", "axis", "" }, { "up_down", "lower", "raise", "axis", "" }, { "slewing", "right", "left", "axis", "" }, { "in_out", "in", "out", "axis", "" }, { "curl", "dump", "curl", "axis", "" }, { "offset", "left", "right", "axis", "" }, { "dozer", "lower", "raise", "axis", "" }, { "stop", "", "", "hold", "" } };
    m.drive = TRAVEL; return m;
}
inline Made Pusher() {                                             // a dozer: two arms, and a ball joint that tilts, angles and pitches the blade
    Made m; m.name = "Pusher"; m.tracks = 1.1; m.wide = .8; m.length = 3.9; m.tool = ""; m.pinned = false;
    m.hinges = { { "arms", "frame", "arms", { 0, .5, .8 }, { -1, 0, 0 }, -15, 25, 0, "lift", "" } };
    m.levers = { { "go", "reverse", "forward", "axis", "" }, { "round", "left", "right", "axis", "" }, { "lift", "lower", "raise", "axis", "" }, { "tilt", "right down", "left down", "axis", "" }, { "angle", "angle right", "angle left", "axis", "" }, { "pitch", "top forward", "top back", "axis", "" }, { "stop", "", "", "hold", "" } };
    m.drive = TRAVEL;
    m.extra = "[[body]]\nname = \"blade\"\norigin = [0, .5, 3.2]\n[[body.shape]]\nprofile = [[-0.5, 0.1], [0.5, 0.0], [0.6, 0.3]]\nwidth = 4.1\nat = [0, .5, 3.0]\n[[joint]]\nname = \"ball\"\nkind = \"gimbal\"\nparent = \"arms\"\nchild = \"blade\"\nat = [0, .5, 2.6]\naxes = [\n { name = \"angle\", axis = [0, 1, 0], min_deg = -25, max_deg = 25 },\n { name = \"tilt\", axis = [0, 0, -1] }, { name = \"pitch\", axis = [-1, 0, 0] },\n]\n"
        "[[ram]]\njoint = \"ball.angle\"\nask = \"angle.value\"\n[[ram]]\njoint = \"ball.tilt\"\nask = \"tilt.value\"\n[[ram]]\njoint = \"ball.pitch\"\nask = \"pitch.value\"\n[[grade_hold]]\nedge = { body = \"blade\", across = [1, 0, 0], width = 4.1 }\n";
    return m;
}
