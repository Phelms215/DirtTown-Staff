#include "blade.h"
#include "../work/leveler.h"
#include "fitted.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <windows.h>

namespace blade {
struct Build {
    const char* id;
    uint32_t sticks; bool behind;                                  // of the site: the eight groups. behind: a pointer to them
    uint32_t half;                                                 // of the site: how far the game draws a road's grade to each side
    uint32_t dozer; int edge_slot, spec_slot, step_slot;           // the dozer's table of methods
    Routine surface, hold, edge, spec, step;
};
static const Build kBuilds[] = {
    { "8bc760ee0dcf", 0x1650, false, 0x1194C, 0x1F40CD0, 0x278, 0x270, 0x18,
      { 0xD2B4C0, "4883ec4831c083fa07775b89d2c5fa115c24204c8d817c1a" }, { 0xD2BDB0, "5756534881ecd0000000488b02488d74247f4889d34889cf" },
      { 0x1BDF310, "5756534883ec70488d5c243f4889ce4889d74889ca4883e3" }, { 0x1BDF3C0, "488b81901000004805c8040000c3" }, { 0x2D1150, "" } },
    { "d92831bb5c11", 0x910, true, 0xE354, 0x1D1DFB0, 0x280, 0x278, 0x18,
      { 0xC48A90, "4883ec4831c083fa07775c89d2488b8110090000c5fa115c" }, { 0xC49390, "5756534881ecd0000000488b02488d74247f4889d34889cf" },
      { 0x1A2FB60, "5756534883ec70488d5c243f4889ce4889d74889ca4883e3" }, { 0x1A2FC10, "488b81a01000004805b8040000c3" }, { 0x2F3E80, "" } },
};
// of a machine, the same in both builds
enum : uint32_t { HELD = 0x5EC, MOMENT = 0x5F6, TILT = 0x5FC, OVER = 0x608, GROUP = 0x60C };
// of its input record: lift, tilt, angle, pitch. Behind the two levers of the tracks: how much the levers count, and the blade let go to float
enum : uint32_t { LIFT = 0x08, LEAN = 0x0C, ANGLE = 0x18, PITCH = 0x1C, GAIN = 0x0C, FLOAT = 0x10 };
constexpr uint32_t GROUP_SIZE = 0x20, STICK_SIZE = 0x18, SHAPES = 0x100, SHAPE_SIZE = 0x60;

static const MLApi* ml;
static const char* mod;
static const Build* B;
static const GameBuild* G;
static bool on = false;
static std::atomic<uintptr_t> open_site = 0;
static uintptr_t Code(uint32_t rva) { return (uintptr_t)ml->game + rva; }

struct Want { uintptr_t m = 0; int group = 0; float over = 0, turn = 0; ULONGLONG at = 0, tried = 0; bool up = true, has = false, held = false; uint8_t was_tilt = 0; float was_over = 0; int was_group = -1; int file[4] = { -1, -1, -1, -1 }; float way[4] = {}; bool made = false; };      // has: it was changed by us, was_: as it was before. made: from an item's file, and file, way: its controls for lift, tilt, angle and pitch
static Want wants[16];
static std::mutex lock;                                            // the step may run on another thread than our tick
constexpr ULONGLONG HOLDS = 250;

static void Back(Want& w) {
    At<uint8_t>(w.m + HELD) = 0; At<uint8_t>(w.m + TILT) = w.was_tilt; At<float>(w.m + OVER) = w.was_over; At<int>(w.m + GROUP) = w.was_group;
}
static void One(uintptr_t site, Want& w, uint8_t* r, ULONGLONG now, uintptr_t mine) {
    if (At<uintptr_t>(w.m) != Code(B->dozer) && !(w.made && fitted::Is(w.m))) { w = {}; return; }
    if (!w.at || now - w.at > HOLDS || w.m == mine) { if (w.has) Back(w); w = {}; return; }
    if (!w.has) { w.was_tilt = At<uint8_t>(w.m + TILT); w.was_over = At<float>(w.m + OVER); w.was_group = At<int>(w.m + GROUP); w.has = true; At<uint8_t>(w.m + HELD) = 0; }
    const auto set = [&](uint32_t at, float v) { memcpy(r + at, &v, 4); };
    if (w.made) { const float v[4] = { w.up ? 1.f : 0.f, 0, w.turn, 0 }; for (int k = 0; k < 4; k++) game::SetControl(r, w.file[k], v[k] * w.way[k]); }
    else { set(LIFT, w.up ? 1.f : 0.f); set(LEAN, 0); set(ANGLE, w.turn); set(PITCH, 0); set(G->tracks + GAIN, 1); r[G->tracks + FLOAT] = 0; }
    if (w.up) { At<uint8_t>(w.m + HELD) = 0; w.tried = 0; w.held = true; return; }      // by its lever, as a player would: that ends the hold
    At<int>(w.m + GROUP) = w.group; At<float>(w.m + OVER) = w.over; At<uint8_t>(w.m + TILT) = 1; At<uint8_t>(w.m + MOMENT) = 0;
    if (!At<uint8_t>(w.m + HELD) && now - w.tried > 1000) { w.tried = now; ((int (*)(uintptr_t, uintptr_t))(Code(B->hold.rva)))(site, w.m); At<float>(w.m + OVER) = w.over; }
    w.held = At<uint8_t>(w.m + HELD) != 0;
}
static void Body(uintptr_t site) {
    const uint64_t n = At<uint64_t>(site + G->machines + 8), records = At<uint64_t>(site + G->inputs + 8);
    const uintptr_t list = At<uintptr_t>(site + G->machines), input = At<uintptr_t>(site + G->inputs), mine = ml->Controlled(site);
    if (!list || !input || n > 4096 || records > 4096) return;
    for (Want& w : wants) {
        if (!w.m) continue;
        uint64_t i = 0;
        while (i < n && i < records && At<uintptr_t>(list + i * 8) != w.m) i++;
        if (i < n && i < records) One(site, w, (uint8_t*)(input + i * G->input_size), GetTickCount64(), mine); else w = {};      // gone: there is nothing to put back
    }
}
static bool Safely(uintptr_t site) { __try { Body(site); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static void AfterInput(uintptr_t site) {                           // in the game's step, when the levers were read and before the machines move
    if (!on) return;
    open_site = site;
    const std::lock_guard<std::mutex> l(lock);
    if (Safely(site)) return;
    on = false;
    ml->Log(mod, "holding a blade failed: no grading until the game is started again");
}

bool Init(const MLApi* api, const char* name) {
    ml = api; mod = name; G = FindBuild(ml->game_id);
    for (const Build& b : kBuilds) if (!strcmp(b.id, ml->game_id)) B = &b;
    if (!B || !G) { ml->Log(mod, "no grading by hired workers: this version of the game is not known"); return false; }
    const struct { const char* what; const Routine& r; } all[] = { { "grade surface", B->surface }, { "grade hold", B->hold }, { "blade edge", B->edge }, { "blade", B->spec } };
    for (const auto& a : all) if (!Matches(ml->game, a.r)) { ml->Log(mod, "no grading by hired workers: the game's %s routine is not what was expected", a.what); return false; }
    const uintptr_t t = Code(B->dozer);
    if (At<uintptr_t>(t + B->edge_slot) != Code(B->edge.rva) || At<uintptr_t>(t + B->spec_slot) != Code(B->spec.rva) || At<uintptr_t>(t + B->step_slot) != Code(B->step.rva)) { ml->Log(mod, "no grading by hired workers: the game's dozer is not what was expected"); return false; }
    game::AfterInput(&AfterInput);
    return on = true;
}
uintptr_t Site() { return open_site; }
bool On() { return on && game::Drives(); }

static uintptr_t Groups(uintptr_t site) { return B->behind ? At<uintptr_t>(site + B->sticks) : site + B->sticks; }
struct Raw { int road; size_t sticks, faces, course; float half; float at[256][3]; int face[1024][3]; int line[256]; };
static bool ReadBody(uintptr_t site, int group, Raw* r) {
    __try {
        const uintptr_t g = Groups(site), own = g + GROUP_SIZE * (uint32_t)group, shape = g + SHAPES + SHAPE_SIZE * (uint32_t)group;
        if (!g) return false;
        r->road = At<uint8_t>(own) != 0; r->half = At<float>(site + B->half);
        const uintptr_t s = At<uintptr_t>(own + 8), f = At<uintptr_t>(shape), c = At<uintptr_t>(shape + 0x48);
        r->sticks = (size_t)At<uint64_t>(own + 0x10); r->faces = (size_t)At<uint64_t>(shape + 8); r->course = (size_t)At<uint64_t>(shape + 0x50);
        if (!s || !r->sticks || r->sticks > 256 || r->faces > 1024 || r->course > 256 || (r->faces && !f) || (r->course && !c)) return false;
        for (size_t i = 0; i < r->sticks; i++) memcpy(r->at[i], (const void*)(s + i * STICK_SIZE), 12);      // x, z, and the mark
        if (r->faces) memcpy(r->face, (const void*)f, r->faces * 12);
        if (r->course) memcpy(r->line, (const void*)c, r->course * 4);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Read(uintptr_t site, int group, grade::Marks* out) {
    static Raw r;
    if (!on || !site || group < 0 || group >= GROUPS || !ReadBody(site, group, &r)) return false;
    grade::Marks m; m.road = r.road != 0; m.half = r.half >= 1 && r.half <= 15 ? r.half : 3;
    for (size_t i = 0; i < r.sticks; i++) { const float* a = r.at[i]; if (!std::isfinite(a[0] + a[1] + a[2])) return false; m.sticks.push_back({ a[0], a[1], a[2] }); }
    const auto known = [&](int i) { return i >= 0 && (size_t)i < r.sticks; };
    for (size_t i = 0; i < r.faces; i++) { const int* f = r.face[i]; if (!known(f[0]) || !known(f[1]) || !known(f[2])) return false; m.faces.push_back({ f[0], f[1], f[2] }); }
    for (size_t i = 0; i < r.course; i++) { if (!known(r.line[i])) return false; m.course.push_back(r.line[i]); }
    if (m.faces.empty() && m.course.empty()) return false;         // the game has not worked it out yet
    *out = std::move(m);
    return true;
}
bool Mark(uintptr_t site, int group, double x, double z, double* y) {
    if (!on || !site || group < 0 || group >= GROUPS) return false;
    float h = NAN;
    __try { if (!((bool (*)(uintptr_t, int, float, float, float*, float*, float*))(Code(B->surface.rva)))(site, group, (float)x, (float)z, &h, nullptr, nullptr)) return false; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    *y = h;
    return std::isfinite(h);
}
static bool Own(uintptr_t m) { __try { return on && m && At<uintptr_t>(m) == Code(B->dozer); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
bool Has(uintptr_t m) { if (Own(m)) return true; const auto p = on ? fitted::Of(m) : nullptr; return p && p->blade; }
static bool EdgeOf(uintptr_t m, void* e) { if (!Own(m)) return fitted::Edge(m, e); __try { return ((bool (*)(uintptr_t, void*))(Code(B->edge.rva)))(m, e); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
bool Edge(uintptr_t m, grade::Edge* out) {
    if (!Has(m)) return false;
    struct alignas(32) { double at[4]; float across[4]; float width; float pad[19]; } e{};      // more room than it fills
    if (!EdgeOf(m, &e)) return false;
    const double l = std::hypot(e.across[0], e.across[2]);
    if (!std::isfinite(e.at[0] + e.at[1] + e.at[2] + e.width) || !(l > .2 && l < 1.1) || !(e.width > .5f && e.width < 12)) return false;
    *out = { e.at[0], e.at[1], e.at[2], e.across[0] / l, e.across[2] / l, e.width };
    return true;
}
static Want* Of(uintptr_t m) { for (Want& w : wants) if (w.m == m) return &w; return nullptr; }
void Hold(uintptr_t m, int group, double over, float turn) {
    if (!on || !m || group < 0 || group >= GROUPS) return;
    const std::lock_guard<std::mutex> l(lock);
    Want* w = Of(m);
    if (!w && (w = Of(0)) != nullptr) {
        *w = {}; w->m = m;
        if (const auto p = Own(m) ? nullptr : fitted::Of(m)) { w->made = true; const work::Grip* g[4] = { &p->lift, &p->tilt, &p->angle, &p->pitch }; for (int k = 0; k < 4; k++) { w->file[k] = *g[k] ? game::ControlOf(m, g[k]->name) : -1; w->way[k] = (float)g[k]->sign; } }
    }
    if (!w) return;
    w->group = group; w->up = over >= grade::UP; w->over = (float)std::clamp(std::isfinite(over) ? over : 0, -2., 2.); w->turn = std::isfinite(turn) ? std::clamp(turn, -1.f, 1.f) : 0; w->at = GetTickCount64();
}
bool Holds(uintptr_t m) { const std::lock_guard<std::mutex> l(lock); const Want* w = Of(m); return m && w && w->held; }
void LetGo(uintptr_t m) { const std::lock_guard<std::mutex> l(lock); if (Want* w = m ? Of(m) : nullptr) w->at = 0; }      // the next step puts it back
}
