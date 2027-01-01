// The game's own excavator: where its arm is, and the grade sticks a trench is marked with. Reads only; the levers go through game::Drive
#pragma once
#include "../../third_party/modloader/modloader.h"
#include "../work/arm.h"
#include <string>
#include <vector>

namespace game {
bool InitArm(const MLApi* api, const char* mod);                   // false: this build's excavator is not as expected. Only digging is off then, and the log says so
bool Digs(uintptr_t machine);                                      // it is one of the game's excavators
bool Tracks(uintptr_t machine, double* yaw, double* up);          // where its tracks point: the machine's own direction is that of its house
bool ArmOf(uintptr_t machine, work::ArmNow* out, std::string* why);      // without tooth and bent: ArmNow::Measure() has those
struct Sticks { int group = 0; std::vector<work::Mark> at; };
std::vector<Sticks> RoadSticks(uintptr_t site);                    // the groups that are set to road, in the order they were put down
bool Same(const std::vector<work::Mark>& a, const std::vector<work::Mark>& b);
}
