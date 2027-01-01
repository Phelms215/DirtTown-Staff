// Other mods' jobs for hired workers, offered through sdk/staff.h, and the workers that stand about on foot.
#pragma once
#include "../sdk/staff.h"
#include "base/data.h"
#include "road/drive.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace guests {
void Join(bool (*open)());                                         // open: a map is there, and Staff does its work on it
std::string Why();                                                 // why the last one could not be started
void Boxes(std::vector<road::Box>* out);                           // the people who stand on the ground, as something in the way
void Others(base::Data* d, const std::function<bool(uint32_t person)>& busy);      // jobs of mods that are not here now: they stay in the save
void InPicture(uintptr_t site);                                    // the game puts its people into the picture: now ours, as people of its kind
void Draw(uintptr_t site);                                         // what they hold, and a plain figure for those who were not drawn so
struct Named { std::string name; double at[3]; };                  // at: over the head
std::vector<Named> Names(uintptr_t site);
void Close(bool closing);                                          // around closing a map: what ends then is only forgotten
// for the table in plugin.cpp
int Know(const StaffKind* kind);
int Worker(uint32_t job, StaffWorker* out);
int GoTo(uint32_t job, double x, double z, double from, double to);
int Going(uint32_t job, char* why, int n);
void Halt(uint32_t job);
void Stand(uint32_t job, const double at[3], double yaw);
void Hold(uint32_t job, const char* mesh, double turned, int up);
void Leave(uint32_t job);
int People(int i, StaffPerson* out);
void Say(uint32_t job, const char* text);
void End(uint32_t job, const char* text);
}
