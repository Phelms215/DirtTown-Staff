// The trucks on the open map: deliveries on their way, orders waiting to be picked up, hired drivers at work, and the flags they go by.
#pragma once
#include "base/data.h"
#include "work/job.h"
#include <functional>
#include <memory>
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
void Restore(base::Data was);                                      // what was kept with its save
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

// ---- hired workers
struct Free { uintptr_t machine; std::string name, title; double away; work::Rig rig; };
std::vector<Free> TrucksNear(uintptr_t site);                      // that a driver can take round between the flags, the nearest first
std::vector<Free> MachinesNear(uintptr_t site);                    // all that someone can be sent off with, the nearest first
// What workers can be given to do with a machine. Each kind of job is told to Know() once, and is on the hiring site, in the quick list and in the saves then
struct Offer {
    std::string text;                                              // on the button: "Go to the green flag"
    std::function<std::unique_ptr<work::Job>(int who, uint32_t person, double pace)> make;
    std::function<void()> turn;                                    // instead of make: a choice that goes before it, "Width: 1 m". It is turned to the next
};
struct Kind {
    const char* name;                                              // what Job::Kind() says
    void (*offers)(uintptr_t site, const Free& machine, std::vector<Offer>* out);
    std::unique_ptr<work::Job> (*load)(const base::Table& kept, int who, uint32_t person, work::Truck truck, const work::Rig& rig, double pace);      // null: what was kept makes no sense
    bool foot = false;                                             // it is asked for work on foot too: a machine of 0, and no item
};
void Know(const Kind& kind);
std::vector<Offer> Offers(uintptr_t site, const Free& machine);
bool Give(uintptr_t site, uint32_t person, int skill, const Free& machine, const Offer& offer, std::string* why);
bool Start(uintptr_t site, uint32_t person, int skill, uintptr_t machine, std::string* why);
void Stop(uint32_t person);
const char* SendOn(uint32_t person);                           // "": off it goes, otherwise why not
bool Works(uint32_t person);                                       // they are paid for it now
bool Hauls(uint32_t person);                                       // between the flags: SendOn means something
std::string Doing(uint32_t person);                                // "" when they have nothing to do
std::vector<Offer> Asks(uint32_t person);                          // what they can be told while they are at it: each has a turn
uintptr_t OpenSite();
}
