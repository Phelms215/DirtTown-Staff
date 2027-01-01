// Machines that are made from an item's file, as the game has them while they stand on the map: where their parts and hinges are, and the edge of their blade
// or bucket. What the file says about them is work::Plant. When something here does not match this build of the game, only these machines are off
#pragma once
#include "../../third_party/modloader/modloader.h"
#include "../work/plant.h"
#include <memory>
#include <string>
#include <vector>

namespace fitted {
bool Init(const MLApi* api, const char* mod);                      // after game::Init. false: off, and the log says so
bool Is(uintptr_t machine);                                        // it is made from a file
void Know(uintptr_t machine, std::shared_ptr<const work::Plant> plant);      // what its file says. Null: nothing
std::shared_ptr<const work::Plant> Of(uintptr_t machine);          // null: it is none of these, or nobody has told
bool Edge(uintptr_t machine, void* out);                           // as the game gives it: see blade::Edge. out: 0x80 bytes or more, at a multiple of 32
bool ArmOf(uintptr_t machine, work::ArmNow* out, std::string* why);
bool Parts(uintptr_t machine, std::vector<double>* out);           // where each of its parts is, x y z
}
