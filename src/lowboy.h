// A semi truck with its lowboy on the map: put down one behind the other, hitched by the truck's own control, and watched until both are gone.
// The machine on it is shown there, as loads on other trucks are: the real one is set down at the flag.
#pragma once
#include "game/game.h"
#include "work/semi.h"
#include "work/trip.h"
#include <map>
#include <string>
#include <vector>

namespace lowboy {
constexpr int TAKES = 3;                                           // vehicles: the truck, the trailer, and the machine when it is set down
// which there are. The wishes come from the *.trucks.toml files, before Learn; Learn runs on the thread that reads the items' files
void Wishes(const base::Data& d, const std::string& from, std::vector<std::string>* wrong);
void Learn(const std::map<std::string, std::vector<std::string>>& files);      // by the item's name, the files it may be in
std::shared_ptr<const work::Semi> For(const std::string& item, const work::Body& b, double tons, const std::vector<std::string>& here);      // null: it does not come on one
bool Driven(const std::string& item, work::Rig* r);                // a truck that pulls, also where a script stands between its pedals and its drive
std::shared_ptr<const work::Body> Own(uintptr_t site, const std::string& item, const work::Rig* as);      // how a machine of the game's own looks. as: what we know of its size. null: not as expected
// one on the map
work::Truck Make(uintptr_t site, work::Yard& yard, const work::Rig& r, const road::Pose& at, std::string* why);      // yard.Make puts down each of the two
void Tick(uintptr_t site, work::Yard& yard);                       // before the trips: hitches them, and takes a trailer away whose truck is gone
void Press(std::map<uintptr_t, game::Control>* control);           // adds the hitch control to what the trucks are told
bool LetGo(uintptr_t site, uintptr_t truck);                       // true: nothing hangs on it. Else its own control is pressed until that is so. The game takes no truck off the map that pulls something
int Hitched(uintptr_t truck);                                      // as work::Yard says
uintptr_t Of(uintptr_t truck);                                     // its trailer, hitched or not yet. 0: it is none of ours
bool Measured(uintptr_t truck, road::State* s);                    // from the middle of its rear axles, where its rig counts from, and with the trailer's yaw
void Draw(uintptr_t site, uintptr_t truck, const work::Body& machine, Pose trailer, double high);      // on its deck. trailer: how it stands. high: its place over the ground
void Hangs(uintptr_t site, uintptr_t truck, const std::string& item, const std::string& name, road::Trail* t);      // a pair the player hitched, when their files are known. Else t stays
void Clear();
}
