// What hangs on what, and the look of the game's own machines. Reads only: a trailer is taken by the truck's own control, through game::Drive
#pragma once
#include "../../third_party/modloader/modloader.h"
#include "../work/show.h"

namespace game {
bool InitCoupling(const MLApi* api, const char* mod);              // false: this build couples in another way than expected. Nothing comes on a lowboy then, and the log says so
bool Couples();
bool Pulled(uintptr_t machine);                                    // something pulls it
uintptr_t PulledBy(uintptr_t site, uintptr_t machine);             // which machine that is. 0: none, or not one that stands here
bool OwnBody(uintptr_t site, const std::string& item, work::Body* out);      // of a machine that comes with the game: from its model, as the game has loaded it. false: it is not as expected
}
