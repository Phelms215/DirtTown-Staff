// The trucks there are: which one brings what, how large it is, and by which of its controls it is driven. They come from *.trucks.toml files,
// so another mod's truck needs no code.
#pragma once
#include "../base/data.h"
#include "../road/land.h"
#include <memory>
#include <string>
#include <vector>

namespace work {
struct Plant;                                                      // work/plant.h
enum Sort { GOODS, LOOSE, MACHINE };
const char* Name(Sort s);                                          // "goods", "loose", "machine"
struct Semi;
struct Rig {
    std::string item, title;                                       // the game's name for it
    bool brings[3] = {};                                           // by Sort
    double holds = 0, tons = 1;                                    // the m3 of loose material, and the weight of goods, it takes in one go
    double rank = 0;                                               // of two that can, the higher one goes
    road::Truck truck;
    // Its controls. Empty: it is one of the game's own machines, with the controls those have. Else the names in its item's file
    std::string gas, steer, brake, tip, tailgate;
    bool sides = false; std::shared_ptr<const Plant> plant;         // of another mod's machine: gas and steer are the levers of the left and the right track. And what else its own file says
    bool tracks = false;                                           // the game's own with tracks: steered by a lever for each side
    double load[3] = { 0, 1, -1.6 };                               // where goods lie on it: left, up from the ground, forward from its place. With a deck: the middle of its front edge
    double deck = 0;                                               // m of a flat deck that is put on it for goods and machines. 0: it has a bed of its own
    double size = 0;                                               // m from the middle of the machine on a lowboy to its farthest side
    std::shared_ptr<const Semi> semi;                              // it comes with a lowboy: semi.h. Its sizes count from the middle of its rear axles then
};
class Rigs {
public:
    void Read(const base::Data& d, const std::string& from, std::vector<std::string>* wrong);      // a later one of the same item replaces the earlier
    const Rig* For(Sort s, double amount, const std::vector<std::string>& here) const;     // amount: m3, or tons. here: the items this game can make. Null: none
    const Rig* Of(const std::string& item) const;
    const std::vector<Rig>& All() const { return all; }
private:
    std::vector<Rig> all;
};
}
