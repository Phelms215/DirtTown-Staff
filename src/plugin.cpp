// Staff: trucks that bring what you order, and drivers you hire. This is the plugin's way in; game addresses belong in src/game
#include "core.h"
#include "../sdk/staff.h"
#include "depot.h"
#include "game/game.h"
#include "hr.h"
#include "keep.h"
#include "off.h"
#include "routes.h"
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
    []() -> int { return hr::Hired(); }
};
extern "C" __declspec(dllexport) const StaffApi* StaffGet(int version) { return ready && version >= 1 && version <= STAFF_API ? &API : nullptr; }

static void Keys(uintptr_t site, const double me[3]) {
    if (eco && eco->IsOpen()) return;
    const struct { const char* key; depot::Which w; } flags[] = { { "delivery flag", depot::DROP }, { "gate flag", depot::GATE }, { "loading flag", depot::LOAD }, { "tipping flag", depot::TIP } };
    for (const auto& f : flags) if (ml->KeyPressed(MOD, f.key)) depot::SetHere(site, f.w, me);
    std::string s;
    if (ml->KeyPressed(MOD, "test delivery")) { if (depot::Test(&s)) Say("A test delivery is on its way. It costs nothing"); else Say(s); }
    if (ml->KeyPressed(MOD, "stop all trucks")) { depot::CancelAll(); Say("All deliveries are called off, and the drivers stop"); }
    const bool load = ml->KeyPressed(MOD, "load up") != 0;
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
    if (!site) return;
    if (site != open_site) { if (open_site) { keep::Close(); routes::Close(); } open_site = site; ticks = 0; depot::Open(site); }
    ticks++;
    shared = ml->Session(nullptr) != 0;
    if (shared) { static bool said = false; if (!said) { said = true; Say("Staff does nothing in multiplayer"); depot::Close(); } return; }
    if (ticks == 60) keep::Open(site);                             // by now a new map has its names
    double me[3];
    if (!ml->PlayerPos(site, me)) return;
    if (ticks > 60) Keys(site, me);
    depot::Tick(site, me);
    hr::Tick(site);
    keep::Tick(site);
}
static void Tick(uintptr_t site) { TickBody(site); }
static void Draw(uintptr_t site) { if (site == open_site && !shared && ticks > 60) depot::Draw(site); }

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
    depot::Init(folder);
    keep::Join();
    ready = ml->Subscribe(MOD, ML_TICK, (void*)&Tick) != 0;
    ml->Log(MOD, ready ? "ready" : "off: the loader does not call it");
    return TRUE;
}
