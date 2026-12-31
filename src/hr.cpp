#include "hr.h"
#include "core.h"
#include "depot.h"
#include "keep.h"
#include "routes.h"
#include "work/crew.h"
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
static void Drivers(uintptr_t site, const EconomyPage* p) {
    p->Head("Your drivers");
    if (crew.Hired().empty()) { p->Text("You have no drivers. Hire one below."); return; }
    p->Text("Drivers take one of your dump trucks round between two flags. You load it, they do the rest. They are paid for the hours they drive, not for waiting without a truck.");
    Spot(site, p, depot::LOAD, "not marked yet"); Spot(site, p, depot::TIP, "not marked yet");
    const std::vector<depot::Free> trucks = depot::TrucksNear(site);
    std::vector<routes::Stop> load, tip;
    if (routes::Ready()) routes::Stops(&load, &tip);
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
        if (doing.empty()) doing = "has no truck";
        snprintf(s, sizeof s, "%s, %s an hour", Stars(w.skill).c_str(), Dollars(w.wage).c_str());
        p->Row(w.name.c_str(), s);
        p->Text(doing.c_str());
        std::string why;
        if (w.learns <= 0) {
            const bool has = !depot::Doing(w.id).empty() || routes::Has(w.id);
            if (has) {
                if (depot::Works(w.id)) { if (p->Button(("Loaded, off you go" + id).c_str(), 0)) { const char* no = depot::SendOn(w.id); if (*no) p->Say(no); } p->Beside(); }
                if (p->Button(("Stop" + id).c_str(), 0)) Idle(w.id);
                p->Beside();
            } else if (!trucks.empty()) {
                snprintf(s, sizeof s, "Drive the %s, %.0f m from here", trucks[0].title.c_str(), trucks[0].away);
                if (p->Button((s + id).c_str(), 1)) { if (depot::Start(site, w.id, w.skill, trucks[0].machine, &why)) p->Say((w.name + " takes the truck").c_str()); else p->Say(why.c_str()); }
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
