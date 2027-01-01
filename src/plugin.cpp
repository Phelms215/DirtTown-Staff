// Staff: trucks that bring what you order, and drivers you hire. This is the plugin's way in; game addresses belong in src/game
#include "core.h"
#include "../sdk/staff.h"
#include "depot.h"
#include "errands.h"
#include "game/blade.h"
#include "game/coupling.h"
#include "game/fitted.h"
#include "game/game.h"
#include "game/people.h"
#include "grading.h"
#include "guests.h"
#include "hr.h"
#include "keep.h"
#include "names.h"
#include "off.h"
#include "routes.h"
#include "trenches.h"
#include "work/pick.h"
#include <cmath>
#include <cstring>

using namespace core;
static uintptr_t open_site = 0;
static bool ready = false, shared = false;                         // ready: it is not off. shared: others are in the game

static void Copy(char* out, int n, const std::string& s) { if (out && n > 0) { const size_t k = std::min((size_t)n - 1, s.size()); memcpy(out, s.data(), k); out[k] = 0; } }
static const StaffApi API = {
    STAFF_API,
    [](const char* mod, const StaffOrder* o, void (*done)(uint32_t, int, double), char* why, int n) -> uint32_t {
        std::string no;
        uint32_t id = 0;
        if (!mod || !o || !o->item || !*o->item || o->sort < STAFF_GOODS || o->sort > STAFF_MACHINE || !std::isfinite(o->at[0]) || !std::isfinite(o->at[1]) || (o->sort == STAFF_LOOSE && !(o->left > 0 && o->left <= 1000))) no = "The order makes no sense";
        else if (!open_site || shared || ticks < 300) no = "No map is open yet";
        else {
            work::Order w;
            w.item = o->item; w.title = o->title && *o->title ? o->title : o->item; w.sort = (work::Sort)o->sort; w.left = o->sort == STAFF_LOOSE ? o->left : 1; w.at[0] = o->at[0]; w.at[1] = o->at[1];
            id = depot::Send(mod, w, done, &no);
        }
        Copy(why, n, no);
        return id;
    },
    [](uint32_t id) { depot::Cancel(id); },
    [](uint32_t id, char* out, int n) -> int { for (const depot::Waiting& w : depot::Orders()) if (w.id == id) { Copy(out, n, w.doing); return 1; } Copy(out, n, ""); return 0; },
    [](int which, double at[2]) -> int { if (which < 0 || which >= depot::FLAGS || !at) return 0; const depot::Flag& f = depot::Place((depot::Which)which); at[0] = f.x; at[1] = f.z; return f.set; },
    []() -> int { return hr::Hired(); },
    guests::Know, guests::Worker, guests::GoTo, guests::Going, guests::Halt, guests::Stand, guests::Hold, guests::Leave, guests::People, guests::Say, guests::End
};
extern "C" __declspec(dllexport) const StaffApi* StaffGet(int version) { return ready && version >= 1 && version <= STAFF_API ? &API : nullptr; }

static void Keys(uintptr_t site, const double me[3]) {
    if (eco && eco->IsOpen()) return;
    const struct { const char* key; depot::Which w; } flags[] = { { "delivery flag", depot::DROP }, { "spawn flag", depot::GATE }, { "loading flag", depot::LOAD }, { "tipping flag", depot::TIP } };
    std::vector<std::string> down;                                 // all that went down in this tick
    bool set[depot::FLAGS] = {};
    for (const auto& f : flags) if (ml->KeyPressed(MOD, f.key)) { set[f.w] = true; down.push_back(Setting(f.key)); }
    if (ml->KeyPressed(MOD, "worker key")) down.push_back(Setting("worker key"));
    for (const auto& f : flags) if (set[f.w] && work::Meant(Setting(f.key), down)) depot::SetHere(site, f.w, me);
    std::string s;
    if (ml->KeyPressed(MOD, "test delivery")) { if (depot::Test(&s)) Say("A test delivery is on its way. It costs nothing"); else Say(s); }
    if (ml->KeyPressed(MOD, "stop all trucks")) { depot::CancelAll(); Say("All deliveries are called off, and the drivers stop"); }
    if (ml->KeyPressed(MOD, "names key")) { names::Show(!names::Shown()); Say(names::Shown() ? "Workers near you have their names over their heads" : "The workers' names are off"); down.push_back(Setting("names key")); }
    const bool load = ml->KeyPressed(MOD, "load up") != 0 && work::Meant(Setting("load up"), down);
    if (hr::Quick(site)) return;
    if (!depot::CanLoadUp(me, &s)) return;
    if (load) { depot::LoadUp(site, me); return; }
    const std::string key = Key("load up");
    MLCard c{};
    c.title = "Your order"; c.state = s.c_str(); c.keys = 1; c.key[0] = key.c_str(); c.what[0] = "Load it up";
    ml->Card(&c);
}
static void TickBody(uintptr_t site) {
    static bool met = false;
    if (!met) {
        met = true;
        eco = EconomyBind();
        if (eco) { depot::Join(); hr::Join(); }
        ml->Log(MOD, "%s", !eco ? "Economy is not here: only test deliveries and those of other mods" : Carries() ? "brings what the company orders" : "this Economy does not hand over its deliveries yet: test deliveries and hired drivers only");
    }
    static bool quiet = false;                                     // closed, as others play along
    static std::string map;
    bool other = site != open_site;
    if (site && !other && ticks % 30 == 7) {                       // another map may lie where the last one was
        char file[1024] = "", save[1024] = "", title[256] = "";
        if (game::SiteFiles(site, file, save, title, sizeof file, sizeof save, sizeof title) && *file) { other = !map.empty() && map != file; map = file; }
    }
    if (other) { if (open_site) { keep::Close(); routes::Close(); } open_site = site; ticks = 0; quiet = false; map.clear(); if (site) depot::Open(site); else depot::Close(); }
    if (!site) return;
    ticks++;
    shared = ml->Session(nullptr) != 0;
    if (shared) { static bool said = false; if (!said) { said = true; Say("Staff does nothing in multiplayer"); } if (!quiet) { quiet = true; keep::Close(); depot::Close(); } return; }
    if (quiet) return;                                             // alone again: from the next map on
    if (ticks == 60) keep::Open(site);                             // by now a new map has its names
    double me[3];
    if (!ml->PlayerPos(site, me)) return;
    if (ticks > 60) Keys(site, me);
    depot::Tick(site, me);
    hr::Tick(site);
    keep::Tick(site);
}
static void Tick(uintptr_t site) { TickBody(site); }
static bool Ours(uintptr_t site) { return site && site == open_site && !shared && ticks > 60; }
static void People(uintptr_t site) { if (Ours(site)) guests::InPicture(site); }
static void Frame(uintptr_t site) { if (Ours(site)) names::Frame(site); }
static void Draw(uintptr_t site) { if (site == open_site && !shared && ticks > 60) { depot::Draw(site); guests::Draw(site); } }

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    ml = MLBind();
    if (!ml) return TRUE;
    if (ml->version < 5) { ml->Log(MOD, "off: it needs Dirt Town Mod Loader 4.0 or newer"); return TRUE; }
    wchar_t at[MAX_PATH] = L"";
    GetModuleFileNameW(h, at, MAX_PATH);
    if (wchar_t* cut = wcsrchr(at, L'\\')) cut[1] = 0;
    char u[MAX_PATH * 3] = "";
    WideCharToMultiByte(CP_UTF8, 0, at, -1, u, sizeof u, nullptr, nullptr);
    for (char* c = u; *c; c++) if (*c == '\\') *c = '/';
    folder = u;
    if (!game::Init(ml, MOD, &Draw)) { off::Say(ml, MOD, "Staff", FindBuild(ml->game_id) != nullptr); return TRUE; }
    people::Init(ml, MOD, &People);
    game::InitCoupling(ml, MOD);
    depot::Init(folder);
    errands::Join();
    fitted::Init(ml, MOD);
    trenches::Join();
    if (blade::Init(ml, MOD)) grading::Join();
    guests::Join([] { return open_site != 0 && !shared; });
    keep::Join();
    ready = ml->Subscribe(MOD, ML_TICK, (void*)&Tick) != 0;
    ml->Subscribe(MOD, ML_FRAME, (void*)&Frame);
    ml->Log(MOD, ready ? "ready" : "off: the loader does not call it");
    return TRUE;
}
