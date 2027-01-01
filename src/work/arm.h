// An excavator's arm as numbers: where its teeth are, and which way its joints have to go to put them somewhere. Lengths in meters, angles in radians.
#pragma once
#include <cmath>

namespace work {
struct Joints { double turn = 0, boom = 0, stick = 0, bucket = 0; };      // turn: of the house, + is left of the tracks. The others as the game counts them: boom + is up, stick + is in, bucket + is curled
// Seen from the middle of the house, without its tilt. dip: where the bucket points from its pin to its teeth, 0 straight ahead, -90 degrees down, -180 back to the machine
struct Spot3 { double turn = 0, reach = 0, up = 0, dip = 0; };
struct Arm {
    double left = 0, high = 1.5, ahead = .5;                       // where the boom is hinged
    double boom = 5.5, stick = 2.8, tooth = 1.4, bent = 0;         // the lengths; tooth: from the bucket's pin to its teeth. bent: how far that is off the bucket's own angle
    double lo[3] = {}, hi[3] = {};                                 // what boom, stick and bucket can do
    double width = 1;                                              // of the bucket
};
Spot3 Teeth(const Arm& a, const Joints& j);
// The joints for it. The dip gives way by up to `slack` when the bucket cannot turn that far. false: it is out of reach
bool Solve(const Arm& a, const Spot3& to, Joints* out, double slack = .7);
struct Mark { double x = 0, y = 0, z = 0; };                       // a grade stick: where it stands, and the height marked on it
struct Levers { double turn = 0, boom = 0, stick = 0, bucket = 0; };      // -1 to 1, + as with Joints
// What the arm is now, as the game has it
struct ArmNow {
    Arm arm; Joints at;
    double x = 0, y = 0, z = 0;                                    // the middle of the house
    double left[3] = { 1, 0, 0 }, up[3] = { 0, 1, 0 }, ahead[3] = { 0, 0, 1 };      // the tracks' own axes
    double teeth[3] = {};
    double Yaw() const { return std::atan2(ahead[0], ahead[2]); }   // where the tracks point
    Spot3 Seen(double px, double py, double pz, double dip) const;  // a place in the world
    bool Measure();                                                // tooth and bent, from where the teeth are. false: the numbers do not fit together
};
}
