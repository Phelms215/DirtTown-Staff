// A truck with a trailer: how the trailer swings in behind it, and a way for both. Nobody backs up with one, so every way here leads forward.
#pragma once
#include "route.h"
#include "drive.h"

namespace road {
constexpr double FOLD = .95;                                       // the sharpest angle between the two that is driven on purpose
double Wide(const Truck& t);                                       // half the width of the wider of the two
double Behind(const Truck& t);                                     // how far back all of it reaches when it stands straight
Pose Wheels(const Truck& t, double x, double z, double yaw, double tow);      // the middle of the trailer's wheels, and its yaw
double Swing(const Truck& t, double tow, const Pose& was, const Pose& is);      // the trailer's yaw after the truck went from one place to a near one
double Swung(const Truck& t, double tow, const Route& way);        // and after a piece of a way
bool TrailFits(const Ways& w, const Truck& t, double x, double z, double yaw, double tow, double less = 0);      // room for the trailer, and no crest it would ground on
bool Alongside(const Goal& g, const Truck& t, double x, double z, double yaw, double tow);
Route FindTrail(const Ways& w, const Truck& t, const Pose& from, const Goal& goal, const char** why);      // road::Find goes here by itself
// What the trailer would run into on the way ahead, on top of what its truck does. Negative: nothing. Else the m until then
double Cuts(const Truck& t, double tow, const Route& way, const std::vector<Box>& boxes, bool person, double px, double pz);
}
