#include "hr.h"
#include "core.h"
#include "depot.h"
#include "keep.h"
#include "names.h"
#include "routes.h"
#include "work/crew.h"
#include "work/pick.h"
#include <algorithm>
#include <cstdio>
#include <random>
#include <set>

using namespace core;
namespace hr {
static work::Crew crew;
static std::string Dollars(double d) { char s[32]; snprintf(s, sizeof s, "$%.0f", d); return s; }
static std::string Stars(int n) { static const char* const WORDS[] = { "", "beginner", "some practice", "good", "very good", "as good as it gets" }; return WORDS[std::clamp(n, 1, work::BEST)]; }

base::Data Save() { return crew.Save(); }
void Load(const base::Data& d) {
    crew.Load(d);
    if (crew.mark.empty()) {                                       // a new crew: its payments must not be taken for those of an earlier one
        std::random_device any;
        char s[24]; snprintf(s, sizeof s, "%08x%08x", (unsigned)any(), (unsigned)GetTickCount64());
        crew.mark = s;
    }
}
int Hired() { return (int)crew.Hired().size(); }
std::string Name(uint32_t p) { const work::Person* w = crew.Find(p); return w ? w->name : "Your worker"; }
static bool Pay(const std::string& id, double dollars, const std::string& why) { return Founded() && eco->Pay(id.c_str(), -dollars, why.c_str()) != 0; }
static bool Busy(uint32_t p) { return depot::Works(p) || routes::Works(p); }
static void Idle(uint32_t p) { depot::Stop(p); routes::Stop_(p); }

void Tick(uintptr_t) {
    if (ticks < 300 || ticks % 60) return;
    routes::Tick();
    if (!Founded() || crew.mark.empty()) return;
    for (const work::Crew::News& n : crew.Pass(1 / 300., Busy, Pay)) {      // five minutes of play are an hour of work, as in Economy
        if (n.what == work::Crew::News::LEARNED) Say(n.who.name + " is done with training: " + Stars(n.who.skill) + " now");
        else if (n.what == work::Crew::News::UNPAID) Say("There is no money for the wages of " + n.who.name);
        else { Idle(n.who.id); Say(n.who.name + " was not paid and has left"); }
        keep::CrewChanged();
    }
    if (ticks % 600 == 0) keep::CrewChanged();
}

// ---- the site
static const char* const SPOTS[depot::FLAGS] = { "Deliveries go to", "Trucks come in at", "Drivers are loaded at", "Drivers tip at" };
static void Spot(uintptr_t site, const EconomyPage* p, depot::Which w, const char* none) {
    const depot::Flag& f = depot::Place(w);
    double me[3];
    char s[64]; snprintf(s, sizeof s, "%.0f, %.0f", f.x, f.z);
    p->Row(SPOTS[w], f.set ? s : none);
    char id[64]; snprintf(id, sizeof id, "Put this flag where I stand##spot%d", (int)w);
    if (p->Button(id, 0) && ml->PlayerPos(site, me)) depot::SetHere(site, w, me);
}
static void Deliveries(uintptr_t site, const EconomyPage* p) {
    p->Head("Deliveries");
    const std::vector<depot::Waiting> all = depot::Orders();
    if (!Carries()) p->Text("This Economy is too old to hand its deliveries to trucks. They come as they always did. A test delivery works.");
    else if (all.empty()) p->Text("Nothing is on its way. What you order comes by truck, to the flag you put down for it.");
    for (const depot::Waiting& w : all) {
        const std::string id = "##" + std::to_string(w.id);
        p->Row(w.title.c_str(), w.doing.c_str());
        if (w.pickup) { if (p->Button(("Send a truck after all" + id).c_str(), 0)) depot::Pickup(w.id, false); p->Beside(); }
        else if (!w.here && w.doing == "waits for a truck") { if (p->Button(("I pick it up myself" + id).c_str(), 0)) depot::Pickup(w.id, true); p->Beside(); }
        if (p->Button(("No truck: let it come by itself" + id).c_str(), 0)) depot::Cancel(w.id);
    }
    if (all.size() > 1 && p->Button("Call all of them off", 0)) for (const depot::Waiting& w : all) depot::Cancel(w.id);
    Spot(site, p, depot::DROP, "where you stood when you ordered");
    Spot(site, p, depot::GATE, "the nearest edge with a way to it");
    if (p->Button("Send a test delivery, free", 0)) { std::string why; p->Say(depot::Test(&why) ? "It is on its way to the green flag" : why.c_str()); }
}
// ---- work with any machine
static uint32_t given = 0;                                         // who is being told what to do
static size_t which = 0;                                           // with the how manieth machine
static void Work(uintptr_t site, const EconomyPage* p, const work::Person& w) {
    const std::vector<depot::Free> all = depot::MachinesNear(site);
    if (all.empty()) p->Text("There is no free machine here that can be driven.");
    else {
        which %= all.size();
        const depot::Free m = all[which];
        char s[128]; snprintf(s, sizeof s, "%s, %.0f m from here", m.title.c_str(), m.away);
        p->Row("With", s);
        if (all.size() > 1 && p->Button("Another machine", 0)) which++;
        for (const depot::Offer& o : depot::Offers(site, m)) if (p->Button(o.text.c_str(), 0)) {
            std::string why;
            if (o.turn) o.turn();
            else if (depot::Give(site, w.id, w.skill, m, o, &why)) { given = 0; p->Say((w.name + " takes the " + m.title).c_str()); }
            else p->Say(why.c_str());
        }
        if (!depot::Place(depot::DROP).set) p->Text("Put down a flag to send them there.");
    }
    const std::vector<depot::Offer> foot = depot::Offers(site, {});
    if (!foot.empty()) p->Row("On foot", "");
    for (const depot::Offer& o : foot) if (p->Button((o.text + "##foot").c_str(), 0)) {
        std::string why;
        if (o.turn) o.turn(); else if (depot::Give(site, w.id, w.skill, {}, o, &why)) { given = 0; p->Say((w.name + " is on it").c_str()); } else p->Say(why.c_str());
    }
    if (p->Button("Nothing for now", 0)) given = 0;
}
static work::Picker pick;
bool Quick(uintptr_t site) {
    static uint32_t person = 0; static int skill = 1; static depot::Free with; static bool any = false; static uintptr_t on = 0;
    struct Line { std::string text; uint32_t stop; depot::Offer offer; bool foot = false; std::string who = {}; };      // who: told to someone at work
    std::vector<Line> lines;
    if (on != site) { on = site; pick = {}; }
    const bool down = Founded() && ml->KeyHeld(MOD, "worker key") != 0;
    const auto fill = [&] {
        for (const work::Person& w : crew.Hired()) for (depot::Offer& o : depot::Asks(w.id)) lines.push_back({ o.text, 0, std::move(o), false, w.name });      // first: one is waiting for it
        if (any) for (depot::Offer& o : depot::Offers(site, with)) lines.push_back({ o.text, 0, std::move(o) });
        if (person) for (depot::Offer& o : depot::Offers(site, {})) lines.push_back({ "On foot: " + o.text, 0, std::move(o), true });
        for (const work::Person& w : crew.Hired()) if (depot::Works(w.id)) lines.push_back({ "Stop " + w.name + ". " + depot::Doing(w.id), w.id, {} });
    };
    if (pick.open) fill();
    const size_t at = pick.at;
    const work::Picker::Now now = pick.Step(DT, down, lines.size());
    if (now == work::Picker::OPENED) {
        person = 0; any = false;
        for (const work::Person& w : crew.Hired()) if (!person && w.learns <= 0 && depot::Doing(w.id).empty() && !routes::Has(w.id)) { person = w.id; skill = w.skill; }
        if (const auto all = depot::MachinesNear(site); person && !all.empty()) { with = all[0]; any = true; }
        fill();
        if (lines.empty()) { pick = {}; pick.Step(0, down, 0); pick.open = false; Say(crew.Hired().empty() ? "You have no workers. Hire one on LinkedDig" : person ? "There is no free machine here that can be driven" : "All your workers are in training"); return false; }
    }
    if (now == work::Picker::TAKEN && at < lines.size()) {
        const Line& l = lines[at]; const work::Person* w = crew.Find(l.stop ? l.stop : person); std::string why;
        if (l.stop) { Idle(l.stop); if (w) Say(w->name + " stops"); }
        else if (l.offer.turn) { l.offer.turn(); if (l.who.empty()) { pick.open = true; pick.at = at; } }
        else if (w && depot::Give(site, person, skill, l.foot ? depot::Free{} : with, l.offer, &why)) Say(w->name + (l.foot ? " is on it" : " takes the " + with.title));
        else Say(w ? why : "They do not work for you any more");
    }
    if (!pick.open || pick.at >= lines.size()) return false;
    const work::Person* w = crew.Find(person);
    const std::string key = Key("worker key"), hold = "Hold " + key, title = !lines[pick.at].who.empty() ? "Tell " + lines[pick.at].who : lines[pick.at].stop || !w ? "Your workers" : lines[pick.at].foot ? w->name : w->name + ", " + with.title;
    char n[48]; snprintf(n, sizeof n, "%d of %d", (int)pick.at + 1, (int)lines.size());
    MLCard c{};
    c.title = title.c_str(); c.state = lines[pick.at].text.c_str(); c.keys = 2; c.key[0] = key.c_str(); c.what[0] = "Next"; c.key[1] = hold.c_str(); c.what[1] = "Do it"; c.hint = n;
    ml->Card(&c);
    return true;
}
static void Drivers(uintptr_t site, const EconomyPage* p) {
    p->Head("Your workers");
    if (p->Button(names::Shown() ? "Names over their heads: on" : "Names over their heads: off", 0)) names::Show(!names::Shown());
    if (crew.Hired().empty()) { p->Text("You have no workers. Hire one below."); return; }
    p->Text("They take one of your dump trucks round between two flags: you load it, they do the rest. Or give them something else to do with any machine that can be driven. They are paid for the hours they work, not for standing about.");
    Spot(site, p, depot::LOAD, "not marked yet"); Spot(site, p, depot::TIP, "not marked yet");
    const std::vector<depot::Free> trucks = depot::TrucksNear(site);
    std::vector<routes::Stop> load, tip;
    if (routes::Ready()) routes::Stops(&load, &tip);
    else if (routes::Off()) p->Text("AutoDump is installed but does not run, so its routes cannot be used. mods\\modloader.log says why. Your drivers go between the two flags.");
    static size_t from = 0, to = 0;                                // which of AutoDump's stations
    if (!load.empty() && !tip.empty()) {
        from %= load.size(); to %= tip.size();
        p->Row("AutoDump's route", (load[from].name + " to " + tip[to].name).c_str());
        if (load.size() > 1) { if (p->Button("Another loading station", 0)) from++; if (tip.size() > 1) p->Beside(); }
        if (tip.size() > 1 && p->Button("Another tipping station", 0)) to++;
        from %= load.size(); to %= tip.size();
    }
    const std::vector<work::Person> people = crew.Hired();         // the list may change below
    for (const work::Person& w : people) {
        const std::string id = "##" + std::to_string(w.id);
        char s[160];
        std::string doing = w.learns > 0 ? "" : !depot::Doing(w.id).empty() ? depot::Doing(w.id) : routes::Doing(w.id);
        if (w.learns > 0) { snprintf(s, sizeof s, "in training, %.1f hours to go", w.learns); doing = s; }
        if (doing.empty()) doing = "has nothing to do";
        snprintf(s, sizeof s, "%s, %s an hour", Stars(w.skill).c_str(), Dollars(w.wage).c_str());
        p->Row(w.name.c_str(), s);
        p->Text(doing.c_str());
        std::string why;
        if (w.learns <= 0) {
            const bool has = !depot::Doing(w.id).empty() || routes::Has(w.id);
            if (has) {
                if (depot::Hauls(w.id)) { if (p->Button(("Loaded, off you go" + id).c_str(), 0)) { const char* no = depot::SendOn(w.id); if (*no) p->Say(no); } p->Beside(); }
                for (const depot::Offer& o : depot::Asks(w.id)) if (p->Button((o.text + id).c_str(), 0)) { o.turn(); break; }
                if (p->Button(("Stop" + id).c_str(), 0)) Idle(w.id);
                p->Beside();
            } else if (given == w.id) { Work(site, p, w); continue; }
            else {
                if (p->Button(("Give them work" + id).c_str(), 1)) { given = w.id; which = 0; }
                p->Beside();
            }
            if (!has && !trucks.empty()) {
                snprintf(s, sizeof s, "Haul with the %s, %.0f m from here", trucks[0].title.c_str(), trucks[0].away);
                if (p->Button((s + id).c_str(), 0)) { if (depot::Start(site, w.id, w.skill, trucks[0].machine, &why)) p->Say((w.name + " takes the truck").c_str()); else p->Say(why.c_str()); }
                p->Beside();
                if (!load.empty() && !tip.empty()) { if (p->Button(("The same by AutoDump's route" + id).c_str(), 0)) p->Say(routes::Start(w.id, trucks[0].name, load[from].id, tip[to].id, &why) ? (w.name + " takes the truck").c_str() : why.c_str()); p->Beside(); }
            }
            if (const double cost = work::Training(w); cost > 0) {
                snprintf(s, sizeof s, "Train, %s", Dollars(cost).c_str());
                if (p->Button((s + id).c_str(), 0)) { if (crew.Train(w.id, Pay)) { Idle(w.id); keep::CrewChanged(); p->Say((w.name + " is in training for 4 hours of work").c_str()); } else p->Say("There is not enough money for that"); }
                p->Beside();
            }
        }
        static uint32_t sure = 0; static ULONGLONG until = 0;
        const bool asks = sure == w.id && GetTickCount64() < until;
        if (p->Button(((asks ? "Really let them go?" : "Let them go") + id).c_str(), 0)) {
            if (!asks) { sure = w.id; until = GetTickCount64() + 5000; }
            else { const double owed = std::max(0., w.worked - w.paid) * w.wage;
                   if (owed >= 1) Pay("staff." + crew.mark + ".last." + std::to_string(w.id), owed, "Last wages, " + w.name);
                   Idle(w.id); crew.Fire(w.id); sure = 0; keep::CrewChanged(); }
        }
    }
    if (trucks.empty()) p->Text("There is no free dump truck of yours on this map.");
}
static void Applicants(const EconomyPage* p) {
    p->Head("Looking for work today");
    const std::vector<work::Person> all = crew.Asking();
    if (all.empty()) p->Text("Nobody. Others come tomorrow.");
    for (const work::Person& a : all) {
        char s[96]; snprintf(s, sizeof s, "%s, %s an hour", Stars(a.skill).c_str(), Dollars(a.wage).c_str());
        p->Row(a.name.c_str(), s);
        if (p->Button(("Hire##" + std::to_string(a.id)).c_str(), 1) && crew.Hire(a.id)) { keep::CrewChanged(); p->Say((a.name + " works for you now").c_str()); }
    }
    p->Text("The better they are, the faster they drive. Training makes them better, and they want more for it.");
}
static void Page(uintptr_t site, const EconomyPage* p) {
    if (p->start || ticks < 300) { p->Text(p->start ? "Open a map first. Your crew is waiting there." : "One moment."); return; }
    Deliveries(site, p);
    if (!Founded()) { p->Text("Without a company there is nobody to pay wages: found one to hire drivers."); return; }
    Drivers(site, p);
    Applicants(p);
}
void Join() {
    EconomySite s{};
    s.address = SITE; s.title = SITE_TITLE; s.slogan = "Drivers for hire, and what your trucks are up to";
    s.page = "#eef2f6"; s.panel = "#ffffff"; s.ink = "#1c2733"; s.muted = "#66758a"; s.accent = "#c2571a"; s.on_accent = "#ffffff"; s.head = "#22384f"; s.on_head = "#ffb27a"; s.round = 8;
    s.draw = &Page;
    if (!eco->Site(&s)) ml->Log(MOD, "Economy did not take the site for hiring");
}
}
