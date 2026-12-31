// What of ours goes with a save of the game, and the crew, which goes with the company and not with a map
#pragma once
#include <cstdint>
#include <string>

namespace keep {
void Join();                                                       // once
void Open(uintptr_t site);                                         // the map has its names by now
void Tick(uintptr_t site);                                         // writes when something changed, and notices when the game saves
void Close();
void CrewChanged();
}
