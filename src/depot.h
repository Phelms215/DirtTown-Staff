// The trucks on the open map: deliveries on their way, orders waiting to be picked up, hired drivers at work, and the flags they go by.
#pragma once
#include "base/data.h"
#include "work/haul.h"
#include <cstdint>
#include <string>
#include <vector>

namespace depot {
struct Flag { bool set = false; double x = 0, z = 0; };
enum Which { DROP, GATE, LOAD, TIP, FLAGS };                       // where deliveries go, where trucks come in, where hired drivers are loaded and where they tip
const Flag& Place(Which w);
void SetHere(uintptr_t site, Which w, const double me[3]);         // where the player stands

void Init(const std::string& own_folder);                          // reads the *.trucks.toml files of all mods
void Join();                                                       // Economy is there: be asked about its orders
void Open(uintptr_t site);                                         // a map was opened: nothing of the last one is left
void Restore(const base::Data& was);                               // what was kept with its save
void Close();
void Tick(uintptr_t site, const double me[3]);
void Draw(uintptr_t site);
base::Data Save();

// ---- orders
struct Waiting { uint32_t id; std::string title, doing; work::Sort sort; double left; bool here, pickup; };      // here: its truck is on the map
std::vector<Waiting> Orders();
bool Test(std::string* why);                                       // an order that costs nothing, of what the setting names
// Other mods' orders. done is called once: 1 it was delivered, 0 what is left was not, and is the owner's again. 0: why says why not
uint32_t Send(const std::string& mod, const work::Order& o, void (*done)(uint32_t id, int delivered, double left), std::string* why);
void Cancel(uint32_t id);
void CancelAll();                                                  // deliveries and hired drivers
void Pickup(uint32_t id, bool self);                               // the player fetches it at the gate, or a truck brings it after all
bool CanLoadUp(const double me[3], std::string* what);
bool LoadUp(uintptr_t site, const double me[3]);                   // at the gate, the key was pressed

// ---- hired drivers
struct Free { uintptr_t machine; std::string name, title; double away; };
std::vector<Free> TrucksNear(uintptr_t site);                      // that a driver can take, the nearest first
bool Start(uintptr_t site, uint32_t person, int skill, uintptr_t machine, std::string* why);
void Stop(uint32_t person);
const char* SendOn(uint32_t person);                           // "": off it goes, otherwise why not
bool Works(uint32_t person);                                       // it is under way, or waits to be loaded
std::string Doing(uint32_t person);                                // "" when they have no truck
}
