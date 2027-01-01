// Finding a way for a truck: one it can steer, with room for its whole length, backing up where it has to.
#pragma once
#include "land.h"
#include <functional>

namespace road {
struct Spot { double x = 0, z = 0, yaw = 0; bool back = false; };   // back: it is driven to in reverse
using Route = std::vector<Spot>;
double Length(const Route& r);
struct Goal {
    double x = 0, z = 0, from = 0, to = 3;                         // how near its place has to come, and how far it has to stay
    bool tail = false;                                             // it is the tail that goes there: for tipping
    bool beside = false;                                           // with a trailer: from and to count from its sides, and the place is not in front of it
    bool edge = false;                                             // with a trailer: when it cannot turn round to get there, any edge of the map will do
};
struct Pose { double x = 0, z = 0, yaw = 0, tow = NAN; };           // tow: the trailer's yaw. NAN: straight behind
bool Reached(const Goal& g, const Truck& t, double x, double z, double yaw, double tow = NAN);
// Room for all of it there. less: how much closer than usual it may come
bool Fits(const Ways& w, const Truck& t, double x, double z, double yaw, double less = 0);
// Empty: there is no way. why: in words for the player
Route Find(const Ways& w, const Truck& t, const Pose& from, const Goal& goal, const char** why);
// Where a truck best comes onto the map on its way to x, z: at the edge, by a road if there is one, with its nose inward
using Good = std::function<bool(const Pose&)>;                     // whether it really gets there from that place. The first few places are asked, and the nearest good one is taken
bool Gate(const Ways& w, const Truck& t, double x, double z, Pose* out, const Good& good = {});
// Where a truck can stand near a place one has marked, nose inward to where it is wanted. false: there is no room within 25 m
bool Near(const Ways& w, const Truck& t, double x, double z, double to_x, double to_z, Pose* out, const Good& good = {});
}
