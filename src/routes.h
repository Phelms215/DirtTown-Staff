// AutoDump, when it is installed: hired drivers can go by the routes the player drew there. Only through its public API (third_party/autodump).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace routes {
struct Stop { uint64_t id; std::string name; };
bool Ready();                                                      // it is there, and lets other mods start jobs
bool Off();                                                        // it is installed, but does not run: as on a version of the game it does not know
void Stops(std::vector<Stop>* load, std::vector<Stop>* tip);
bool Start(uint32_t person, const std::string& truck, uint64_t load, uint64_t tip, std::string* why);
void Stop_(uint32_t person);
bool Has(uint32_t person);
bool Uses(const std::string& truck);                               // someone goes round with it
bool Works(uint32_t person);
std::string Doing(uint32_t person);
void Tick();
void Close();                                                      // another map
}
