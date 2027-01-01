// The game's grade sticks, and its own grade hold on a dozer nobody sits in. When something here does not match this build of the game, only this is off
#pragma once
#include "../work/grade.h"
#include "game.h"

namespace blade {
constexpr int GROUPS = 8;                                          // of sticks, on every map
bool Init(const MLApi* api, const char* mod);                      // after game::Init. false: off, and the log says why
bool On();
uintptr_t Site();                                                  // the one that was stepped last
bool Read(uintptr_t site, int group, grade::Marks* out);           // false: no sticks in it
bool Mark(uintptr_t site, int group, double x, double z, double* y);      // how high the group wants the ground there
bool Has(uintptr_t machine);                                       // it is the game's own dozer, or one of a mod whose file tells how its blade is worked
bool Edge(uintptr_t machine, grade::Edge* out);
// Holds for a moment only, like game::Drive: ask in every tick. over: m over the mark, or grade::UP: as high as it goes. turn: the blade's angle, -1..1. After LetGo, or when nobody asks any more, the hold is off and all is as it was
void Hold(uintptr_t machine, int group, double over, float turn);
bool Holds(uintptr_t machine);                                     // the game does what was asked for
void LetGo(uintptr_t machine);
}
