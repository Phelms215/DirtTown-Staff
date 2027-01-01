// An example for the Staff SDK. Alt+Y has 5 m3 of gravel brought to where you stand. And it has a job for hired workers, in the list on Shift+F4 and on
// LinkedDig: "Hold a paddle where I stand". Two who do it take turns: one shows SLOW while the other shows STOP, and in between both show STOP for a moment.
#include "../../third_party/modloader/modloader.h"
#include "staff.h"
#include <cstdio>
#include <cmath>
#include <map>
#include <string>

static const char* const MOD = "staff_example";
static const MLApi* ml;
static const StaffApi* staff;
static uintptr_t here = 0;
static std::string paddle;                                         // our own model: one side is red, the other orange
static void Done(uint32_t, int delivered, double left) { ml->Log(MOD, delivered ? "all of it is here" : "%.1f m3 did not come", left); }

// ---- two people with paddles
struct Holder { double x, z, yaw; bool slow = false; };
static std::map<uint32_t, Holder> holders;                         // by the number of the job
constexpr double TURN = 20, BOTH = 4;                              // s that one lets them through, and s that both hold them
static double clock_ = 0; static uint32_t turn = 0;                // whose turn it is
static void Offers(const StaffMachine*, StaffLine add, void* to) { if (double me[3]; here && ml->PlayerPos(here, me)) add(to, 0, "Hold a paddle where I stand", 0); }
static int Start(uint32_t job, int, const char* kept, char* why, int n) {
    Holder h{};
    double me[3];
    if (kept) { if (sscanf_s(kept, "%lf %lf %lf", &h.x, &h.z, &h.yaw) != 3) return 0; }      // as Keep() wrote it
    else {
        if (!here || !ml->PlayerPos(here, me)) { snprintf(why, (size_t)n, "No map is open"); return 0; }
        h.x = me[0]; h.z = me[2];
        for (const auto& [other, o] : holders) h.yaw = std::atan2(h.x - o.x, h.z - o.z);      // the second one looks away from the first, and the first from the second
        for (auto& [other, o] : holders) o.yaw = h.yaw + 3.14159265;
    }
    holders[job] = h;
    return 1;
}
static void Step(uint32_t job, double) {
    const auto i = holders.find(job);
    if (i == holders.end()) return;
    Holder& h = i->second;
    const double at[3] = { h.x, NAN, h.z };                        // NAN: on the ground
    h.slow = turn == job && clock_ > BOTH;
    staff->Stand(job, at, h.yaw);
    staff->Hold(job, paddle.c_str(), h.slow ? 180 : 0, 1);         // what the cars see: STOP, or the other side
}
static void Turns() {                                              // what they say to each other on the radio
    if (holders.empty()) { turn = 0; return; }
    clock_ += 1 / 60.;
    if (turn && holders.count(turn) && clock_ < TURN) return;
    auto next = holders.upper_bound(turn);
    if (next == holders.end()) next = holders.begin();
    turn = next->first; clock_ = 0;
}
static void Stop(uint32_t job, int) { holders.erase(job); }
static int Doing(uint32_t job, char* out, int n) { const auto i = holders.find(job); snprintf(out, (size_t)n, "%s", i != holders.end() && i->second.slow ? "lets them through" : "holds them"); return 1; }
static void Keep(uint32_t job, char* out, int n) { if (const auto i = holders.find(job); i != holders.end()) snprintf(out, (size_t)n, "%.2f %.2f %.3f", i->second.x, i->second.z, i->second.yaw); }
static void Orders(uint32_t, StaffLine add, void* to) { add(to, 1, "Change over now", 0); }
static void Told(uint32_t, int) { clock_ = TURN; }

static void Tick(uintptr_t site) {
    static bool asked = false;
    if (!asked) {
        asked = true; staff = StaffBind();
        if (staff && staff->version >= 2) {                        // an older one has no Know()
            StaffKind k{};
            k.size = sizeof k; k.mod = MOD; k.name = "paddle"; k.needs = STAFF_ON_FOOT;
            k.Offers = &Offers; k.Start = &Start; k.Step = &Step; k.Stop = &Stop; k.Doing = &Doing; k.Keep = &Keep; k.Orders = &Orders; k.Told = &Told;
            staff->Know(&k);
        }
    }
    here = site;
    Turns();
    double me[3];
    if (!site || !staff || !ml->KeyPressed(MOD, "gravel, please") || !ml->PlayerPos(site, me)) return;
    const StaffOrder order = { "gravel", "Gravel", STAFF_LOOSE, 5, { me[0], me[2] } };
    char why[128];
    if (!staff->Send(MOD, &order, &Done, why, sizeof why)) ml->Toast(why);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH || (ml = MLBind()) == nullptr) return TRUE;
    wchar_t at[MAX_PATH] = L"";
    GetModuleFileNameW(h, at, MAX_PATH);
    if (wchar_t* cut = wcsrchr(at, L'\\')) cut[1] = 0;
    char u[MAX_PATH * 3] = "";
    WideCharToMultiByte(CP_UTF8, 0, at, -1, u, sizeof u, nullptr, nullptr);
    paddle = u;
    for (char& c : paddle) if (c == '\\') c = '/';
    paddle += "staff_example_paddle.mesh";
    ml->Subscribe(MOD, ML_TICK, (void*)&Tick);
    return TRUE;
}
