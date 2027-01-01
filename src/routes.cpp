#include "routes.h"
#include "core.h"
#include "../third_party/autodump/autodump_api.h"
#include <algorithm>
#include <map>

namespace routes {
static const AdApi* ad = nullptr;
static uint32_t me = 0;
struct Job { AdId request = 0, job = 0; bool over = false; std::string text, truck; };
static std::map<uint32_t, Job> jobs;                               // by person

static bool Bound() {
    static ULONGLONG next = 0;
    if (!ad && GetTickCount64() >= next) { next = GetTickCount64() + 2000; ad = AdBind(); }
    if (ad && !me && ad->Connect(core::MOD, "Staff", &me) < 0) me = 0;
    return ad && me;
}
static bool Stopped() {
    AdStatus s;
    AD_INIT(s);
    return ad->Status(&s) < 0 || s.state == AD_STATE_OFF;
}
bool Off() {
    if (core::ticks < 600) return false;                           // it may take a while to answer on a new map
    if (Bound() ? !Stopped() : !GetModuleHandleW(L"autopilot.dll")) return false;
    static bool said = false;
    if (!said) { said = true; core::ml->Log(core::MOD, "AutoDump is installed but does not run: its routes cannot be used, drivers go between the two flags"); }
    return true;
}
bool Ready() {
    if (!Bound() || Stopped()) return false;
    AdClient c;
    AD_INIT(c);
    return ad->ClientGet(me, &c) >= 0 && (c.access & AD_ACCESS_JOBS) && !c.held;
}
void Stops(std::vector<Stop>* load, std::vector<Stop>* tip) {
    if (!Bound()) return;
    std::vector<AdStation> s(256);
    uint32_t n = 0;
    if (ad->Stations(s.data(), sizeof s[0], (uint32_t)s.size(), &n) < 0) return;
    for (uint32_t i = 0; i < std::min<uint32_t>(n, (uint32_t)s.size()); i++) {
        s[i].name[sizeof s[i].name - 1] = 0;
        if (s[i].type == AD_ST_LOAD) load->push_back({ s[i].id, s[i].name }); else if (s[i].type == AD_ST_TIP) tip->push_back({ s[i].id, s[i].name });
    }
}
bool Start(uint32_t person, const std::string& truck, uint64_t load, uint64_t tip, std::string* why) {
    if (!Ready()) { *why = "AutoDump does not let other mods drive just now. Its settings say so under \"other mods\""; return false; }
    AdId m = 0, request = 0;
    AdResult r = ad->MachineFind(truck.c_str(), &m);
    if (r < 0) { *why = "AutoDump does not know this truck"; return false; }
    AdJobSpec s;
    AD_INIT(s);
    s.kind = AD_JOB_HAUL; s.machine = m; s.flags = AD_JF_LOOP | AD_JF_STOP_IF_SILENT; s.from[0] = load; s.to[0] = tip; s.tag = person;
    r = ad->JobStart(me, &s, &request);
    if (r < 0) { *why = std::string("AutoDump refused: ") + ad->ResultName(r); return false; }
    Stop_(person);
    jobs[person] = { request, 0, false, "about to start", truck };
    return true;
}
void Stop_(uint32_t person) {
    const auto j = jobs.find(person);
    if (j == jobs.end()) return;
    AdId request = 0;
    if (Bound() && !j->second.over) ad->JobStop(me, j->second.job ? j->second.job : j->second.request, &request);
    jobs.erase(j);
}
bool Has(uint32_t p) { return jobs.count(p) > 0; }
bool Uses(const std::string& truck) { return std::any_of(jobs.begin(), jobs.end(), [&](const auto& j) { return !j.second.over && j.second.truck == truck; }); }
bool Works(uint32_t p) { const auto j = jobs.find(p); return j != jobs.end() && j->second.job && !j->second.over; }
std::string Doing(uint32_t p) { const auto j = jobs.find(p); return j == jobs.end() ? "" : j->second.text; }
void Tick() {
    if (jobs.empty() || !Bound()) return;
    for (auto& [person, j] : jobs) {
        if (j.over) continue;
        if (!j.job) {
            AdRequest r;
            AD_INIT(r);
            if (ad->RequestGet(me, j.request, &r) < 0) { j.over = true; j.text = "AutoDump lost track of it"; continue; }
            r.text[sizeof r.text - 1] = 0;
            if (r.state == AD_RQ_REFUSED) { j.over = true; j.text = r.text; core::Say(std::string("AutoDump: ") + r.text); }
            else if (r.state == AD_RQ_DONE) j.job = r.job;
            continue;
        }
        AdJob a;
        AD_INIT(a);
        if (ad->JobGet(me, j.job, &a) < 0) { j.over = true; j.text = "its route ended"; continue; }
        a.text[sizeof a.text - 1] = 0;
        j.over = a.state == AD_JS_ENDED;
        j.text = "AutoDump: " + std::string(a.text) + ". " + std::to_string(a.loads) + " loads";
    }
}
void Close() { for (const auto& [person, j] : std::map<uint32_t, Job>(jobs)) Stop_(person); }
}
