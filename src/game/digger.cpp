#include "digger.h"
#include "build.h"
#include <algorithm>
#include <cmath>
#include <windows.h>

namespace game {
using work::ArmNow; using work::Mark;
// code: pieces of the game that use the numbers of this table. When each is as it was, so are the numbers
struct ArmBuild {
    const char* id;
    uint32_t vtable; int step_slot, edge_slot;                     // of the excavator's table of methods: its step, and the place of its tool's edge
    Routine step, edge;
    uint32_t spec, tool, tilts, basis, place, house, angles;       // of the machine. basis, place: of its tracks. house: the same after the slew. angles: slew, boom, stick, bucket
    uint32_t pivot, boom, stick, limits;                           // of the spec. limits, in degrees: three for each joint, the least, the most and the speed
    uint32_t sticks; bool sticks_in;                               // of the site: eight groups of 32 bytes. in: a pointer to them
    Routine code[20];
};
static const ArmBuild ARMS[] = {
    { "8bc760ee0dcf", 0x1F43A20, 3, 79, { 0x2F8F30, "41574156415541545557565348" "81ec28030000c5" }, { 0x2DEB80, "575653" "4881ec900000004889ce488d5c245f488d" },
      0x1620, 0x1060, 0x15A9, 0x1740, 0x1780, 0x17A0, 0x1864, 0x8C0, 0x8D0, 0x8D4, 0x8D8, 0x1650, false,
      { { 0x2F9CB8, "c4c17a104e08" }, { 0x2F9C80, "c4c17a104e1c" }, { 0x2F9C9C, "c4c17a104e18" }, { 0x2F9CD4, "c4c17a104e0c" },      // the levers, in the input record
        { 0x2EA765, "80b9a915000000" }, { 0x2E71A7, "c5d259aa68180000" }, { 0x2E71C4, "488b8a20160000" }, { 0x2E7376, "c4e2791899c0080000" }, { 0x2E7432, "c5ca59b26c180000" },
        { 0x2E7453, "c5fa1080d0080000" }, { 0x2E772B, "c5fa1080d4080000" }, { 0x2E79A5, "c5fa109270180000" }, { 0x2E7E8B, "c5fa109964180000" }, { 0x2E7F8F, "c5f810a940170000" },
        { 0x2E800A, "c5fd588180170000" }, { 0x2E8012, "c5fe7f89a0170000" }, { 0x2EB400, "c5fa7e95d8080000" }, { 0x2EB3DF, "c5fa7e95dc080000" }, { 0x2DEBD4, "488b8e60100000" }, { 0x11CB8D7, "c4e3d922a16016000001" } } },
    { "d92831bb5c11", 0x1D20EB0, 3, 80, { 0x319440, "41574156415541545557565348" "81ec08030000c5" }, { 0x2FC9E0, "575653" "4881ec900000004889ce488d5c245f488d" },
      0x1640, 0x1070, 0x15C9, 0x1780, 0x17C0, 0x17E0, 0x18A4, 0x8B0, 0x8C0, 0x8C4, 0x8C8, 0x910, true,
      { { 0x319C7C, "c4c17a104e08" }, { 0x319CBA, "c4c17a10561c" }, { 0x319D0E, "c4c17a105618" }, { 0x319C00, "c4c17a104e0c" },
        { 0x31956E, "80bbc915000000" }, { 0x30AA87, "c5d259aaa8180000" }, { 0x30AAA4, "488b8a40160000" }, { 0x30AC56, "c4e2791899b0080000" }, { 0x30AD12, "c5ca59b2ac180000" },
        { 0x30AD33, "c5fa1080c0080000" }, { 0x30B00B, "c5fa1080c4080000" }, { 0x30B285, "c5fa1092b0180000" }, { 0x30B75D, "c5fa10a1a4180000" }, { 0x30B850, "c5f810a180170000" },
        { 0x30B8D3, "c5f55889c0170000" }, { 0x30B8DB, "c5fe7f81e0170000" }, { 0x3112D8, "c5fa7e88c8080000" }, { 0x3116B6, "c5fa7e88cc080000" }, { 0x2FCA34, "488b8e70100000" }, { 0x10B5D34, "488b8110090000" } } },
};
static const MLApi* ml;
static const ArmBuild* A;
static const char* mod;

static bool Table(const ArmBuild& a) {
    const uintptr_t base = (uintptr_t)ml->game;
    __try { const uint64_t* t = &At<uint64_t>(base + a.vtable); return t[a.step_slot] == base + a.step.rva && t[a.edge_slot] == base + a.edge.rva; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool InitArm(const MLApi* api, const char* name) {
    ml = api; mod = name; A = nullptr;
    for (const ArmBuild& a : ARMS) if (!strcmp(a.id, ml->game_id)) {
        bool ok = Matches(ml->game, a.step) && Matches(ml->game, a.edge) && Table(a);
        for (const Routine& r : a.code) ok = ok && Matches(ml->game, r);
        if (ok) A = &a;
    }
    if (!A) ml->Log(mod, "workers cannot dig trenches: the game's excavator is not what was expected");
    return A != nullptr;
}
bool Digs(uintptr_t m) { if (!A || !m) return false; __try { return At<uintptr_t>(m) == (uintptr_t)ml->game + A->vtable; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }

struct Raw { float axes[12], house[12], angle[4], pivot[3], boom, stick, limit[9]; double at[3]; uint8_t tilts; bool tool, edge; uint8_t room[0xA0], *out; };      // out: in room, where the game wants it: at a multiple of 32
static bool Read(uintptr_t m, Raw* r) {
    r->out = (uint8_t*)(((uintptr_t)r->room + 31) & ~(uintptr_t)31);
    __try {
        const uintptr_t spec = At<uintptr_t>(m + A->spec);
        if (!spec) return false;
        memcpy(r->axes, (void*)(m + A->basis), sizeof r->axes); memcpy(r->house, (void*)(m + A->house), sizeof r->house); memcpy(r->angle, (void*)(m + A->angles), sizeof r->angle); memcpy(r->at, (void*)(m + A->place), sizeof r->at);
        memcpy(r->pivot, (void*)(spec + A->pivot), sizeof r->pivot); memcpy(r->limit, (void*)(spec + A->limits), sizeof r->limit); r->boom = At<float>(spec + A->boom); r->stick = At<float>(spec + A->stick);
        r->tilts = At<uint8_t>(m + A->tilts); r->tool = At<uintptr_t>(m + A->tool) != 0;
        r->edge = r->tool && (*(bool (***)(uintptr_t, void*))m)[A->edge_slot](m, r->out);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Tracks(uintptr_t m, double* yaw, double* up) {
    Raw r{};
    if (!Digs(m) || !Read(m, &r)) return false;
    for (int k = 0; k < 3; k++) if (!(std::fabs(std::hypot(r.axes[k * 4], r.axes[k * 4 + 1], r.axes[k * 4 + 2]) - 1) < .02f)) return false;
    *yaw = std::atan2(r.axes[8], r.axes[10]); *up = r.axes[5];
    return true;
}
bool ArmOf(uintptr_t m, ArmNow* o, std::string* why) {
    Raw r{};
    *why = "its arm cannot be read";
    if (!Digs(m) || !Read(m, &r)) return false;
    static uintptr_t said = 0;                                     // once for each one that is taken: the first thing to look at when it digs wrong
    if (said != m) {
        said = m; double t[3]; memcpy(t, r.out, sizeof t); float w; memcpy(&w, r.out + 0x30, 4);
        ml->Log(mod, "excavator: hinge %.2f %.2f %.2f, boom %.2f m, stick %.2f m, bucket %.2f m wide%s%s, at %.2f %.2f %.2f, teeth %.2f %.2f %.2f", r.pivot[0], r.pivot[1], r.pivot[2], r.boom, r.stick, w, r.edge ? "" : " (none)", r.tilts ? ", tiltrotator" : "", r.at[0], r.at[1], r.at[2], t[0], t[1], t[2]);
        ml->Log(mod, "its slew, boom, stick and bucket are at %.2f %.2f %.2f %.2f, and go from %.0f to %.0f, %.0f to %.0f and %.0f to %.0f degrees", r.angle[0], r.angle[1], r.angle[2], r.angle[3], r.limit[0], r.limit[1], r.limit[3], r.limit[4], r.limit[6], r.limit[7]);
    }
    if (!r.edge) { *why = "it has no bucket on"; return false; }
    if (r.tilts) { *why = "take the tiltrotator off first. They can only work with a bucket that sits right on the arm"; return false; }
    for (const float* b : { r.axes, r.house }) for (int k = 0; k < 3; k++) if (!(std::fabs(std::hypot(b[k * 4], b[k * 4 + 1], b[k * 4 + 2]) - 1) < .02f)) return false;
    float width; double teeth[3]; memcpy(teeth, r.out, sizeof teeth); memcpy(&width, r.out + 0x30, 4);
    for (const float v : r.angle) if (!(std::fabs(v) < 1000)) return false;
    for (const float v : r.pivot) if (!(std::fabs(v) < 6)) return false;
    if (!(r.boom > 1 && r.boom < 20 && r.stick > .5f && r.stick < 15 && std::isfinite(r.at[0] + r.at[1] + r.at[2]) && std::isfinite(teeth[0] + teeth[1] + teeth[2]))) return false;
    if (!(width > .25f && width < 4)) { *why = "what is on its arm is no bucket to dig a trench with"; return false; }
    *o = {};
    constexpr double RAD = 3.14159265358979323846 / 180;
    for (int k = 0; k < 3; k++) {
        o->left[k] = r.axes[k]; o->up[k] = r.axes[4 + k]; o->ahead[k] = r.axes[8 + k]; o->teeth[k] = teeth[k];
        o->arm.lo[k] = r.limit[k * 3] * RAD; o->arm.hi[k] = r.limit[k * 3 + 1] * RAD;
        if (!(o->arm.lo[k] < o->arm.hi[k] && o->arm.lo[k] > -7 && o->arm.hi[k] < 7)) return false;
    }
    o->x = r.at[0]; o->y = r.at[1]; o->z = r.at[2];
    o->at = { -std::remainder((double)r.angle[0], 360 * RAD), r.angle[1], r.angle[2], r.angle[3] };      // the game counts its slew to the right
    o->arm.left = r.pivot[0]; o->arm.high = r.pivot[1]; o->arm.ahead = r.pivot[2]; o->arm.boom = r.boom; o->arm.stick = r.stick; o->arm.width = width;
    double turned = 0;                                             // the house as it stands has to fit that: else left and right are not what we take them for
    for (int k = 0; k < 3; k++) turned += r.house[8 + k] * (o->ahead[k] * std::cos(o->at.turn) + o->left[k] * std::sin(o->at.turn));
    if (!(turned > .99)) return false;
    *why = "";
    return true;
}

// ---- the grade sticks
constexpr int GROUPS = 8; constexpr uint64_t MOST = 400;
struct Stick { float x, z, y; uint32_t rest[3]; };                // in this order: y is the height mark
static_assert(sizeof(Stick) == 24);
static size_t Group(uintptr_t site, int g, Stick* out) {
    __try {
        uintptr_t at = site + A->sticks;
        if (A->sticks_in) at = At<uintptr_t>(at);
        if (!at) return 0;
        at += (uintptr_t)g * 32;
        const uint64_t n = At<uint64_t>(at + 0x10);
        const uintptr_t list = At<uintptr_t>(at + 8);
        if (At<uint8_t>(at) != 1 || !list || n < 2 || n > MOST) return 0;
        memcpy(out, (void*)list, n * sizeof(Stick));
        return (size_t)n;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
std::vector<Sticks> RoadSticks(uintptr_t site) {
    std::vector<Sticks> v;
    static Stick raw[MOST];
    if (A && site) for (int g = 0; g < GROUPS; g++) {
        Sticks s; s.group = g;
        const size_t n = Group(site, g, raw);
        for (size_t i = 0; i < n; i++) { if (!(std::fabs(raw[i].x) < 1e5f && std::fabs(raw[i].y) < 1e5f && std::fabs(raw[i].z) < 1e5f)) { s.at.clear(); break; } s.at.push_back({ raw[i].x, raw[i].y, raw[i].z }); }
        if (s.at.size() >= 2) v.push_back(std::move(s));
    }
    return v;
}
bool Same(const std::vector<Mark>& a, const std::vector<Mark>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) if (std::hypot(a[i].x - b[i].x, a[i].z - b[i].z) > .3 || std::fabs(a[i].y - b[i].y) > .1) return false;
    return true;
}
}
