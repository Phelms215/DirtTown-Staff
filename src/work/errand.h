// A hired worker takes a machine somewhere: to a place, to a place with what is in it, or after the player.
#pragma once
#include "job.h"

namespace work {
class Errand : public Job {
public:
    enum What { GO, DELIVER, FOLLOW };
    enum Phase { DRIVE, TIP, PARK, STAND, LOST, HELD, OVER };      // STAND, LOST: following, near enough, or without a way. HELD: the player drives it
    struct Place { double x = 0, z = 0, from = 0, to = 3; std::string name; };     // how near it comes, and how far it stays off. name: "the green flag"
    Errand(int who, uint32_t person, Truck truck, Rig rig, double pace, What what, Place to);
    const char* Kind() const override { return "errand"; }
    void Step(double dt, Yard& yard) override;
    void Stop(Yard& yard) override;
    bool Over() const override { return phase == OVER; }
    bool Busy() const override { return phase != OVER && phase != HELD; }
    std::string Doing() const override;
    void Keep(base::Table& t) const override;
    static std::unique_ptr<Job> Load(const base::Table& t, int who, uint32_t person, Truck truck, const Rig& rig, double pace);      // null: it makes no sense
    Phase phase = DRIVE;
    const What what;
private:
    void End(Yard& yard, const std::string& say);
    void Follow(double dt, Yard& yard, const road::State& s, const road::Around& a);
    Place place; road::Pilot pilot; Tipper tipper;
    bool started = false, waits = false, told = false; int failed = 0; double clock = 0;
    // following
    double speed = 0, last_x = 1e9, last_z = 0, aim_x = 0, aim_z = 0, rest_x = 1e9, rest_z = 0, since = 0, from_x = 0, from_z = 0;
};
}
