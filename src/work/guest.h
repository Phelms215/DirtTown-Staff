// A job that another mod offers through sdk/staff.h. What is done and how is that mod's: here it is a worker's job like any other, with the machine driven
// for it, and with the worker as a figure that can stand somewhere. No calls into the game.
#pragma once
#include "../../sdk/staff.h"
#include "job.h"

namespace work {
struct Axes { double x[3], y[3], z[3], at[3]; };                   // left, up, ahead, place
// The worker on foot. What is asked for is reached in a moment, not at once
struct Figure {
    static constexpr double HALF = .3, HIGH = 1.85;                // m: what cars and trucks have to keep clear of
    enum Part { BODY, ARM_L, FORE_L, ARM_R, FORE_R, PARTS };       // of staff_worker.mesh
    bool there = false, floats = false, up = false;                // floats: y was given, they stand on something that is not the ground
    double x = 0, y = 0, z = 0, yaw = 0, turned = 0;               // as they are now
    double to_yaw = 0, to_turned = 0, raised = 0;                  // raised 0..1
    double still = 0, walked = 0, walks = 0, grips = 0;            // for the legs and arms of the game's figure: seconds, m, 0..1 how much they walk, 0..1 how much they hold something
    std::string holds;                                             // the mesh
    void Stand(double x, double y, double z, double yaw);          // y: NAN for the ground
    void Hold(const char* mesh, double turned, bool up);
    void Step(double dt);
    void Pose(double ground, Axes part[PARTS], Axes* held) const;
private:
    double was_x = 0, was_z = 0; bool was = false;
};
class Guest : public Job {
public:
    struct Hooks { StaffKind k; std::string mod, name; };          // k.mod and k.name point into mod and name
    Guest(int who, uint32_t person, Truck truck, Rig rig, double pace, const Hooks& of, std::string called);
    ~Guest() override;
    Guest(const Guest&) = delete; Guest& operator=(const Guest&) = delete;
    bool Start(int choice, const char* kept, std::string* why);
    const char* Kind() const override { return "guest"; }
    void Step(double dt, Yard& yard) override;
    void Stop(Yard& yard) override;
    bool Over() const override { return over; }
    bool Busy() const override;
    std::string Doing() const override;
    void Keep(base::Table& t) const override;
    std::vector<Line> Asks() const override;
    void Told(int choice) override;

    // what that mod asks for
    bool GoTo(double x, double z, double from, double to);
    int Going(std::string* why) const { *why = no; return state; }
    void Halt();
    void End(const std::string& text);
    void Say(const std::string& text) { says.push_back(called + ": " + text); }
    bool taken = false;
    Figure figure;
    const std::string called;                                      // the worker's name
    const Hooks& of;
    static Guest* Of(uint32_t job);                                // of all there are. Null: there is none of that number
    static const std::vector<Guest*>& All();
    static inline bool closing = false;                            // the map is going: those that end now are only to be forgotten
private:
    road::Pilot pilot; road::Goal goal; int state = STAFF_STANDS, failed = 0; double clock = 0;
    bool over = false, begun = false, drives = false;              // drives: the pilot has been told to
    std::string no; std::vector<std::string> says;
};
std::vector<Line> Lines(const std::function<void(StaffLine add, void* to)>& ask);      // what a mod adds, as a list
}
