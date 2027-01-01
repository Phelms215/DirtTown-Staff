// What a machine of another mod is, by its own item file: what drives it, what holds its blade, how its arm is hinged. Everything is worked out from how the
// file is built: the chain of hinges from the undercarriage to the blade or the bucket, which control moves which ram, and the words at a control's two ends.
// No machine is known by its name. What cannot be worked out is not guessed: the reason stands beside it. Nothing here asks the game
#pragma once
#include "arm.h"
#include "rigs.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace work {
struct Grip { std::string name; double sign = 0; explicit operator bool() const { return sign != 0; } std::string Said() const { return sign < 0 ? "-" + name : name; } };      // a control, and which way round it is
struct Plant {
    std::string title;
    // the undercarriage. m, from the machine's place
    bool tracks = false; double half = 0, reach = 0, front = 0, back = 0, fast = 0;      // reach: of its tracks, ahead and back. front, back: with all that is on it and does not swing round
    Grip gas, steer, left, right, brake;                           // + is ahead and to the left. left and right instead of the first two, when it has a lever for each track only
    std::string unlock;                                            // the button that opens a hydraulic lock: without that nothing of it moves
    std::string no_drive;                                          // empty: it can be driven
    // a blade the game can hold to the grade sticks
    bool blade = false; Grip lift, tilt, angle, pitch; double wide = 0; std::string no_blade;
    // an arm with a bucket. slew to bucket: the names of its hinges
    bool arm = false; enum { SLEW, BOOM, STICK, BUCKET }; std::string hinge[4]; Grip move[4]; double lo[3] = {}, hi[3] = {}, boom = 0, stick = 0, ahead = 0, round = 0; std::string no_arm;      // round: how far its back swings out
    bool Drives() const { return no_drive.empty(); }
    Rig AsRig(const std::string& item) const;
};
// false: it is nothing that moves about by itself, or the file cannot be read
bool ReadPlant(const std::string& text, Plant* out, std::string* why);
std::shared_ptr<const Plant> FindPlant(const std::vector<std::string>& files, const std::string& item, std::string* said);      // the first of them that is one. said: a line for the log, what it is good for and what not

// The arm as the game has it: where its four hinges are, which way the undercarriage and the bucket look, and its teeth
struct HingesNow { double left[3] = {}, up[3] = {}, ahead[3] = {}, at[4][3] = {}, bucket[3] = {}, teeth[3] = {}, width = 0; };
std::string Stance(const Plant& p, const HingesNow& h, ArmNow* out);      // "": good, otherwise why not

// Opens a hydraulic lock: when nothing moves that is asked to, its button is pressed, and all levers are let go of until it is open. When that was wrong, it is pressed again
class Latch {
public:
    enum Do { GO, REST, PRESS };
    Do Step(double dt, bool asks, const std::vector<double>& places);      // places: of all its parts, x y z
private:
    std::vector<double> from; double asked = 0, rest = 0; int tries = 0; bool went = false;
};
}
