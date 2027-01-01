#include "errands.h"
#include "core.h"
#include "depot.h"
#include "work/errand.h"

using work::Errand;
namespace errands {
static depot::Offer To(const depot::Free& m, Errand::What what, const std::string& text, const Errand::Place& to) {
    return { text, [m, what, to](int who, uint32_t person, double pace) { return std::make_unique<Errand>(who, person, m.machine, m.rig, pace, what, to); }, {} };
}
static void Offers(uintptr_t site, const depot::Free& m, std::vector<depot::Offer>* out) {
    out->push_back(To(m, Errand::FOLLOW, "Follow me", {}));
    double me[3];
    if (core::ml->PlayerPos(site, me)) out->push_back(To(m, Errand::GO, "Come to where I stand", { me[0], me[2], 5, 9, "the place where you stood" }));
    const depot::Flag& drop = depot::Place(depot::DROP);
    if (drop.set) {
        if (!m.rig.tracks) out->push_back(To(m, Errand::DELIVER, "Deliver what is on it to the green flag", { drop.x, drop.z, 0, 3, "the green flag" }));
        out->push_back(To(m, Errand::GO, "Go to the green flag", { drop.x, drop.z, 0, 3, "the green flag" }));
    }
    const struct { depot::Which w; const char* name; } more[] = { { depot::LOAD, "the yellow flag" }, { depot::TIP, "the red flag" } };
    for (const auto& f : more) if (const depot::Flag& p = depot::Place(f.w); p.set) out->push_back(To(m, Errand::GO, std::string("Go to ") + f.name, { p.x, p.z, 0, 3, f.name }));
}
void Join() { depot::Know({ "errand", &Offers, &Errand::Load }); }
}
