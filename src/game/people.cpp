#include "people.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <windows.h>

// How the game does it: an entry in the picture's list with the number of a skin and the number of a set of matrices. One routine makes both from a pose, another
// copies the entry for each garment. A pose is a place and a turn for each joint, and the game's own clips give one for a moment of theirs.
namespace people {
static const MLApi* ml; static const char* mod;
static const GameBuild* B;
static void (*in_picture)(uintptr_t) = nullptr;
static bool broken = false, inside = false, snow = false;          // snow: the game's own people have their winter clothes on
static std::map<std::pair<uint32_t, bool>, work::Look> looks;
struct Bone { float at[4], turn[4]; };
struct Layer { int32_t clip; float moment, weight; uint8_t loops, pad[3]; };      // moment: 0..1 of the clip
struct List { uintptr_t at; uint64_t n; };
static_assert(sizeof(Bone) == 0x20 && sizeof(Layer) == 16);
constexpr size_t JOINTS = 80;
constexpr float CYCLE = 1.47f;                                     // m that the game's figure walks in one round of its clip
struct alignas(32) Bones { Bone b[JOINTS]; };
template <class F> static F Fn(const Routine& r) { return reinterpret_cast<F>(ml->game + r.rva); }

// what is asked of the skin once
static struct Skin { uintptr_t at = 0, joints = 0; int n = 0, still = -1, walk = -1, reach = -1, hand = -1; std::vector<int> parent, arm; float high = 0; } skin;
static work::Wardrobe wardrobe;
static std::string JointName(uintptr_t j) { const char* p = At<const char*>(j); const uint64_t n = At<uint64_t>(j + 8); return p && n && n < 64 ? std::string(p, (size_t)n) : ""; }
static std::vector<std::vector<int>> Lists(uintptr_t at, uint64_t skins) {
    std::vector<std::vector<int>> out; const uintptr_t p = At<uintptr_t>(at); const uint64_t n = At<uint64_t>(at + 8);
    for (uint64_t i = 0; p && i < n && n < 64; i++) {
        const int32_t* g = At<const int32_t*>(p + i * 24); const uint64_t k = At<uint64_t>(p + i * 24 + 8); std::vector<int> v;
        for (uint64_t j = 0; g && j < k && k < 64; j++) if (g[j] > 0 && (uint64_t)g[j] < skins) v.push_back(g[j]);
        if (v.size() >= 4) out.push_back(v);
    }
    return out;
}
static bool Read(uintptr_t site) {
    const uintptr_t s = At<uintptr_t>(site + B->skins); const uint64_t n = At<uint64_t>(site + B->skins + 8);
    if (!s || !n || n > 4096) return false;
    if (skin.at == s && skin.joints == At<uintptr_t>(s)) return skin.hand >= 0;
    skin = {}; looks.clear(); skin.at = s; skin.joints = At<uintptr_t>(s); skin.high = At<float>(s + 0x60);
    const uint64_t k = At<uint64_t>(s + 8);
    if (!skin.joints || k < 10 || k > JOINTS || !(skin.high > .3f && skin.high < 5)) return false;
    skin.n = (int)k;
    bool sound = true; int hand = -1;
    for (int i = 0; i < skin.n; i++) {
        const uintptr_t j = skin.joints + (size_t)i * 0x90; const std::string name = JointName(j); const int p = At<int32_t>(j + 0x20);
        skin.parent.push_back(p); sound = sound && p < i;
        if (name == "RightHand") hand = i;
        if (name.starts_with("Right") && (name.find("Arm") != std::string::npos || name.find("Hand") != std::string::npos || name.find("Shoulder") != std::string::npos || name.find("Elbow") != std::string::npos || name.find("Deltoid") != std::string::npos)) skin.arm.push_back(i);
    }
    const auto clip = [&](const char* name) { return Fn<int (*)(uintptr_t, const char*)>(B->clip_named)(s, name); };
    skin.still = clip("Idle_11"); skin.walk = clip("Walking"); skin.reach = clip("Remote_Raise");
    wardrobe = { Lists(site + B->garments, n), Lists(site + B->garments_winter, n) };
    if (sound && hand >= 0 && skin.still >= 0 && skin.walk >= 0) skin.hand = hand;
    ml->Log(mod, "workers on foot: the game's figure has %d joints, %d and %d outfits%s", skin.n, (int)wardrobe.summer.size(), (int)wardrobe.winter.size(), skin.hand >= 0 ? "" : ", but not what we need: they stay as they were");
    return skin.hand >= 0;
}

static void Sample(const Layer* l, uint64_t n, Bones* out) {
    for (Bone& b : out->b) b = { {}, { 0, 0, 0, 1 } };
    const List layers{ (uintptr_t)l, n };
    Fn<void (*)(uintptr_t, const List*, Bones*)>(B->play)(skin.at, &layers, out);
}
struct Mat { double r[3][3], t[3]; };
static Mat Of(const Bone& b) {
    const double x = b.turn[0], y = b.turn[1], z = b.turn[2], w = b.turn[3];
    return { { { 1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w) }, { 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w) }, { 2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y) } }, { b.at[0], b.at[1], b.at[2] } };
}
static void Hand(const Bones& pose, double out[3]) {               // from the feet, as the skin is made: left, up, ahead
    double p[3] = { 0, .09, 0 };                                   // the palm, a little further than the wrist
    for (int i = skin.hand; i >= 0; i = skin.parent[(size_t)i]) { const Mat m = Of(pose.b[i]); double q[3]; for (int k = 0; k < 3; k++) q[k] = m.r[k][0] * p[0] + m.r[k][1] * p[1] + m.r[k][2] * p[2] + m.t[k]; memcpy(p, q, sizeof p); }
    memcpy(out, p, sizeof p);
}

static bool Body(uintptr_t site, const Person& p, Pose* grip) {
    if (!Read(site)) return false;
    Bones pose, arm;
    const float walks = (float)std::clamp(p.walks, 0., 1.), hand = (float)std::clamp(p.hand, 0., 1.), grips = (float)std::clamp(p.grips, 0., 1.);
    auto known = looks.find({ p.who, snow }); if (known == looks.end()) known = looks.emplace(std::pair{ p.who, snow }, work::LookOf(p.who, wardrobe, snow)).first;
    const work::Look& look = known->second;
    const float height = At<float>(site + B->figure + 4), tall = look.tall * height / skin.high;
    if (!(tall > .3f && tall < 3)) return false;
    const auto part = [](double v) { return (float)(v - std::floor(v)); };
    Layer l[2] = { { skin.still, part(p.still / 1.8667 + p.who * .37), 1 - walks, 1, {} }, { skin.walk, part(p.walked / (CYCLE * look.tall) + p.who * .21), walks, 1, {} } };
    Sample(l, 2, &pose);
    if (grips > 0 && skin.reach >= 0) {
        const Layer up{ skin.reach, .45f + .54f * hand, 1, 0, {} }; Sample(&up, 1, &arm);
        for (const int i : skin.arm) {
            Bone &to = pose.b[i]; const Bone& from = arm.b[i]; float same = 0, size = 0;
            for (int k = 0; k < 4; k++) same += to.turn[k] * from.turn[k];
            for (int k = 0; k < 4; k++) { to.at[k] += (from.at[k] - to.at[k]) * grips; to.turn[k] = to.turn[k] * (1 - grips) + from.turn[k] * (same < 0 ? -grips : grips); size += to.turn[k] * to.turn[k]; }
            for (float& v : to.turn) v /= std::sqrt(size);
        }
    }
    const uint64_t first = At<uint64_t>(site + B->items + 8);
    const List a{ At<uintptr_t>(site + B->figure_extra), At<uint64_t>(site + B->figure_extra + 8) }, b{ At<uintptr_t>(site + B->figure_extra + 0x18), At<uint64_t>(site + B->figure_extra + 0x20) },
               c{ At<uintptr_t>(site + B->figure_extra + 0x30), At<uint64_t>(site + B->figure_extra + 0x38) }, none{ 0, 0 };
    alignas(32) double at[4] = { p.at[0], p.at[1], p.at[2], p.at[2] };
    alignas(32) uint8_t how[0x100] = {}; const float off = -1; memcpy(how + 0x58, &off, 4);
    Fn<void (*)(uintptr_t, uintptr_t, uintptr_t, uint32_t, uintptr_t, const List*, const List*, const List*, const double*, float, const void*, uintptr_t, const Bones*, const List*, float)>(B->person)(
        site + B->items, site + B->matrices, skin.at, 0, site + B->figure, &a, &b, &c, at, (float)(3.14159265358979 - p.yaw), how, site + B->figure_more, &pose, &none, look.tall);
    const uintptr_t body = At<uintptr_t>(site + B->items) + first * 0x120;
    if (At<uint64_t>(site + B->items + 8) != first + 1 || At<int32_t>(body + 0x6C) != 5 || At<uint16_t>(body + 0x78) != 0) { broken = true; ml->Log(mod, "workers on foot: the game did not draw its figure as expected, so they look as they did before"); return true; }
    if (!look.wears.empty()) {                                     // our own list of one outfit, which the game puts on as if it were one of its own
        List one{ (uintptr_t)look.wears.data(), look.wears.size() }; const List outfits{ (uintptr_t)&one, 1 }; const uintptr_t skins = skin.at;
        const struct { const List* lists; uintptr_t site, again; const uintptr_t* skin; } dress{ &outfits, site, site, &skins };
        Fn<void (*)(const void*, uint64_t, int)>(B->dress)(&dress, first, 1);
    }
    const uint64_t n = At<uint64_t>(site + B->items + 8); const uintptr_t items = At<uintptr_t>(site + B->items);
    for (uint64_t i = first; i < n; i++) {
        const int of = At<uint16_t>(items + i * 0x120 + 0x78); work::Color t = look.skin;
        for (size_t k = 0; k < look.wears.size(); k++) if (look.wears[k] == of) t = look.colors[k];
        memcpy((void*)(items + i * 0x120 + 0x60), &t, sizeof t);
    }
    if (grip) {
        double h[3]; Hand(pose, h); const double s = std::sin(p.yaw), co = std::cos(p.yaw), k = tall;
        *grip = {}; grip->at[0] = p.at[0] + (h[0] * co + h[2] * s) * k; grip->at[1] = p.at[1] + h[1] * k; grip->at[2] = p.at[2] + (-h[0] * s + h[2] * co) * k;
    }
    return true;
}
static int Guarded(uintptr_t site, const Person* p, Pose* grip) { __try { return Body(site, *p, grip); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; } }
bool Draw(uintptr_t site, const Person& p, Pose* grip) {
    if (!B || broken || !inside) return false;
    const int ok = Guarded(site, &p, grip);
    if (ok < 0) { broken = true; ml->Log(mod, "workers on foot: drawing the game's figure failed, so they look as they did before"); }
    return ok > 0 && !broken;
}

static void Weather(uintptr_t site) {                              // by the pants of whoever is in the picture. Nobody there: as before
    __try {
        if (wardrobe.winter.empty() || wardrobe.summer.empty()) return;
        const int cold = wardrobe.winter[0][3], warm = wardrobe.summer[0][3]; const uintptr_t items = At<uintptr_t>(site + B->items);
        for (uint64_t i = At<uint64_t>(site + B->people_end - 8), n = At<uint64_t>(site + B->items + 8); cold != warm && i < n; i++) {
            const int of = At<int32_t>(items + i * 0x120 + 0x6C) == 5 ? At<uint16_t>(items + i * 0x120 + 0x78) : -1;
            if (of == cold || of == warm) { snow = of == cold; return; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
}
using Gather = uint64_t (*)(uintptr_t, uint64_t, uint64_t, uint64_t, uint64_t);
static void* gathered = nullptr;
static uint64_t People(uintptr_t site, uint64_t a, uint64_t from, uint64_t b, uint64_t to) {      // the game has all its people in the list and takes stock of them
    Weather(site); inside = true; in_picture(site); inside = false;
    At<uint64_t>(site + B->people_end) = At<uint64_t>(site + B->items + 8);
    return ((Gather)gathered)(site, a, from, b, to);
}
bool Init(const MLApi* api, const char* name, void (*fn)(uintptr_t)) {
    ml = api; mod = name; in_picture = fn;
    const GameBuild* b = FindBuild(ml->game_id);
    if (!b) return false;
    for (const Routine* r : { &b->person, &b->dress, &b->play, &b->clip_named }) if (!Matches(ml->game, *r)) { ml->Log(mod, "workers on foot: a routine of the game is not what was expected, so they look as they did before"); return false; }
    B = b;
    if (!ml->HookCall(mod, b->people.site, b->people.target, (void*)&People, &gathered)) { B = nullptr; ml->Log(mod, "workers on foot: a call of the game could not be hooked, so they look as they did before"); return false; }
    return true;
}
bool EyeOf(uintptr_t site, Eye* out) {
    const GameBuild* b = B ? B : FindBuild(ml ? ml->game_id : nullptr);
    if (!b || !site) return false;
    struct View { double at[4]; float yaw, pitch, fov; };
    __try { const View& v = At<View>(site + b->camera); *out = { { v.at[0], v.at[1], v.at[2] }, v.yaw, v.pitch, v.fov }; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return std::isfinite(out->at[0] + out->at[1] + out->at[2] + out->yaw + out->pitch) && out->fov > 5 && out->fov < 170;
}
}
