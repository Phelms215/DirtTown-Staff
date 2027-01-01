// Semi trucks and lowboys out of other mods: which truck pulls which trailer, where its deck is, and which pair brings a machine. All of it comes from the
// files of those mods on the player's own disk, read while the game runs. Nothing of them is in here.
#pragma once
#include "show.h"
#include <memory>
#include <utility>

namespace work {
struct Puller {
    std::string item, couple;                                      // couple: the control it takes a trailer with
    std::vector<std::string> takes;
    double pin[3] = {};                                            // where a trailer hangs on it, in its file's own place: left, up, forward
    double rear = 0, low = 0, from = 0, to = 0;                    // in that place: the middle of its rear axles, the ground, how far it reaches back and ahead
    double rank = 0;
    Rig rig;                                                       // measured from the middle of its rear axles, not from the game's place for it
};
struct Lowboy {
    std::string item, like;
    double eye[3] = {}, reach = .5;                                // reach: how much higher or lower the pin may be
    double wide = 0, length = 0, top = 0, middle = 0;              // of its deck: the height of its top and the z of its middle, in its file's own place
    // rear: the middle of its wheels there. nose and tail count from it
    double half = 1.3, nose = 8, tail = 3, rear = 0, low = 0, from = 0, to = 0, tons = 50, rank = 0;
};
struct Semi { Puller truck; Lowboy trailer; Rig rig; };            // rig: the truck's, with the trailer behind it. With a load as wide as it is
struct Wish { std::string item, gas, steer, brake, couple; double rank = 0, tons = 0, deck[3] = {}, at = 0; bool use = true; };      // what a *.trucks.toml says about one
constexpr double SIDE = .5, PAST = 2.2;                             // m a machine may stand out over the deck: at each side, and behind

// From the text of an item's file. size: how large its model is. false: it is none, and why says why not where it looked like one
bool ReadPuller(const std::string& text, const std::string& item, const Body& size, const Wish* wish, Puller* out, std::string* why);
bool ReadLowboy(const std::string& text, const std::string& item, const Body& size, const Wish* wish, Lowboy* out, std::string* why);
std::vector<std::pair<std::string, std::string>> Items(const std::string& text);      // of a mod.toml: the names its items go by in the game, and the file of each
bool MayBe(const std::string& text);                               // worth a closer look
bool Heavy(const Body& b, double tons);                            // too large or too heavy for the deck of an ordinary truck
bool Goes(const Puller& p, const Lowboy& l);                       // they can be hitched

class Semis {
public:
    void Read(const base::Data& d, const std::string& from, std::vector<std::string>* wrong);      // [[tractor]] and [[trailer]]. A later one of the same item replaces the earlier
    const Wish* Of(const std::string& item) const;
    void Add(const std::string& text, const std::string& item, const Body& size, std::string* said);      // said: a line for the log, or empty
    void Pair();                                                   // all that go together, the ones liked best first
    std::shared_ptr<const Semi> For(double wide, double length, double tons, const std::vector<std::string>& here) const;      // null: it fits on none
    bool Driven(const std::string& item, Rig* r) const;            // how one drives such a truck, measured from its file's own place
    bool Has(const std::string& item) const;                       // it is such a truck or such a trailer itself
    const std::vector<Semi>& All() const { return pairs; }
private:
    std::vector<Wish> wishes; std::vector<Puller> trucks; std::vector<Lowboy> trailers; std::vector<Semi> pairs;
};
}
