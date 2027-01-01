// The few things we ask of the game itself. Everything here runs on the game's main thread and guards its reads
#pragma once
#include "../../third_party/modloader/modloader.h"
#include "build.h"
#include <string>
#include <vector>

struct Pose { float x[4], y[4], z[4], pad[4]; double at[4]; };     // the game's own layout: left, up, forward, place
static_assert(sizeof(Pose) == 0x60);

namespace game {
bool Init(const MLApi* api, const char* mod, void (*on_frame)(uintptr_t site));

bool SiteFiles(uintptr_t site, char* file, char* save, char* name, int nf, int ns, int nn);     // the open map's own file, its save and its title; false on the main menu
int LoadModel(uintptr_t site, const char* path);                   // -1: it did not load. The game keeps one per path
void Draw(uintptr_t site, int model, const Pose& at);              // only from on_frame
void Draw(uintptr_t site, int model, const std::vector<Pose>& parts, const std::vector<char>& hide);      // each part in its own place

// machines
size_t Machines(uintptr_t site);
uintptr_t Machine(uintptr_t site, size_t i);
int Number(uintptr_t site, uintptr_t machine);                     // its place in the list now, or -1
bool Name(uintptr_t machine, char* out, int n);                    // "hauler_2"
bool Is(const char* name, const char* item);                       // "hauler_2" is a hauler, "hauler_long_2" is not
bool Where(uintptr_t machine, double xyz[3]);
bool Stands(uintptr_t machine, double* yaw, double* up);           // where its nose points, and how upright it is
bool Axes(uintptr_t machine, Pose* out);
bool Footprint(uintptr_t site, size_t i, float e[4]);              // what it covers, in its own frame: across from, to, along from, to
int Make(uintptr_t site, const char* item);                        // the player's own; its number, or -1
bool Put(uintptr_t site, int machine, double x, double y, double z, float yaw);
bool SendBack(uintptr_t site, int machine, char* why, int n);      // without the fee
int Vehicles(uintptr_t site);                                      // how many count towards the site's 20
std::vector<std::string> Catalog();                                // all the game can make

// Driving one nobody sits in. What is asked for holds for a moment only: ask in every tick
enum { OWN_WHEELS, OWN_TRACKS, NAMED };                            // OWN: the game's own machines. NAMED: made from an item's file, its controls go by their names there
struct Control { int kind = OWN_WHEELS; float gas = 0, steer = 0, brake = 1, tip = 0, gate = 0; int at[5] = { -1, -1, -1, -1, -1 };
    int couple = -1; float join = 0;                               // NAMED: the control it takes and lets go of a trailer with, and how far it is pressed
    bool arm = false; float slew = 0, boom = 0, stick = 0, bucket = 0;      // an excavator's arm: + is right, up, in, curled. at: NAMED, the numbers of its controls: gas, steer, brake, tip, tailgate
    float way[5] = { 1, 1, 1, 1, 1 }; bool sides = false; struct { int at = -1; float v = 0; } more[4]; };      // NAMED too. way: -1, that control goes the other way round. sides: gas and steer are the levers of the left and the right track. more: the arm's controls
int ControlOf(uintptr_t machine, const std::string& name);         // the number of a control by its name, or -1
void Drive(uintptr_t machine, const Control& c);
void Press(uintptr_t machine, int control);                        // a button, for one step of the game
void SetControl(uint8_t* record, int control, float v);            // of a machine's input record, in AfterInput
void AfterInput(void (*fn)(uintptr_t site));                       // for game/blade.cpp: called in each step of the game, when the levers were read and before the machines move
bool Drives();                                                     // false: the game would not take it, and the log says why

// beds
bool HasBed(uintptr_t site, uintptr_t machine);
double Load(uintptr_t site, uintptr_t machine, int material = -1);  // m3 in it, of one material or of all. Below 0: it has none
bool Fill(uintptr_t site, uintptr_t machine, int material, double m3, bool more);     // more: on what lies in it. Else in its place, 0 empties it
int Material(uintptr_t site, const char* name);                    // its number on this map, or -1
std::string MaterialName(uintptr_t site, int number);

// the ground
struct Extent { double x0, z0, x1, z1; };
bool Extents(uintptr_t site, Extent* out);                         // of the part of the map that has ground
bool Inside(uintptr_t site, double x, double z);
float Ground(uintptr_t site, double x, double z);                  // NAN off the map
float Water(uintptr_t site, double x, double z);                   // how high the water stands there, far below everything where it is dry
int Top(uintptr_t site, double x, double z);                       // the material on top, or -1
struct Trunk { double x, z; };
std::vector<Trunk> Trees(uintptr_t site);                          // those that stand
struct Stone { double x, y, z, r, high; };
std::vector<Stone> Stones(uintptr_t site);                         // the map's loose rocks, and what other mods made of such
}
