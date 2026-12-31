#include "rigs.h"
#include <algorithm>

namespace work {
const char* Name(Sort s) { return s == GOODS ? "goods" : s == LOOSE ? "loose" : "machine"; }
void Rigs::Read(const base::Data& d, const std::string& from, std::vector<std::string>* wrong) {
    for (const base::Table* t : d.All("truck")) {
        Rig r;
        r.item = t->Text("item"); r.title = t->Text("title", r.item);
        const auto bad = [&](const std::string& what) { wrong->push_back(from + ": truck \"" + r.item + "\": " + what); };
        if (r.item.empty()) { bad("it has no item"); continue; }
        for (const std::string& s : t->Texts("brings")) {
            bool known = false;
            for (const Sort k : { GOODS, LOOSE, MACHINE }) if (s == Name(k)) r.brings[k] = known = true;
            if (!known) bad("it cannot bring \"" + s + "\". There are goods, loose and machine");
        }
        r.holds = std::clamp(t->Number("holds", 0), 0., 200.); r.tons = std::clamp(t->Number("tons", 1), .01, 500.); r.rank = t->Number("rank", 0);
        if (r.brings[LOOSE] && r.holds <= 0) { bad("holds is missing: the m3 it takes"); r.brings[LOOSE] = false; }
        road::Truck& k = r.truck;
        k.half = t->Number("width", 2.8) / 2; k.nose = t->Number("nose", 4); k.tail = t->Number("tail", 4); k.turn = t->Number("turns", 9);
        k.fast = t->Number("fast", 25) / 3.6; k.climb = t->Number("climbs", 30) / 100; k.lean = t->Number("leans", 18) / 100;
        if (!(k.half >= .4 && k.half <= 5 && k.nose >= .5 && k.nose <= 25 && k.tail >= .5 && k.tail <= 25 && k.turn >= 1 && k.turn <= 40 && k.fast >= .5 && k.fast <= 30 && k.climb >= .02 && k.climb <= 1 && k.lean >= .02 && k.lean <= 1)) { bad("a size or speed makes no sense"); continue; }
        r.gas = t->Text("gas"); r.steer = t->Text("steer"); r.brake = t->Text("brake"); r.tip = t->Text("tip"); r.tailgate = t->Text("tailgate"); r.tracks = t->Flag("tracks");
        if (r.gas.empty() != r.steer.empty()) { bad("gas and steer go together: the names of its controls"); continue; }
        if (const auto at = t->Numbers("load"); at.size() == 3) std::copy(at.begin(), at.end(), r.load);
        r.deck = std::clamp(t->Number("deck", 0), 0., 20.);
        const auto i = std::find_if(all.begin(), all.end(), [&](const Rig& o) { return o.item == r.item; });
        if (i == all.end()) all.push_back(r); else *i = r;
    }
}
const Rig* Rigs::Of(const std::string& item) const { for (const Rig& r : all) if (r.item == item) return &r; return nullptr; }
const Rig* Rigs::For(Sort s, double amount, const std::vector<std::string>& here) const {
    const Rig* best = nullptr;
    const auto better = [&](const Rig& a, const Rig& b) {          // the smallest that takes it in one go, else the largest
        if (a.rank != b.rank) return a.rank > b.rank;
        const double m = s == LOOSE ? a.holds : a.tons, n = s == LOOSE ? b.holds : b.tons;
        const bool one = m >= amount, two = n >= amount;
        return one != two ? one : one ? m < n : m > n;
    };
    for (const Rig& r : all) if (r.brings[s] && std::find(here.begin(), here.end(), r.item) != here.end() && (!best || better(r, *best))) best = &r;
    return best;
}
}
