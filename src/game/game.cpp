#include "game.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <windows.h>

namespace game {
struct Text { const char* p; uint64_t n; char buf[16]; };          // the game's std::string
static Text Str(const char* s) { return Text{ s, strlen(s), {} }; }

static const MLApi* ml;
static const char* mod;
static const GameBuild* B;
static void* orig_frame;
static void (*frame_cb)(uintptr_t);
static void (*orig_control)(uintptr_t);
static bool drives = false;
static void (*after_input)(uintptr_t);
void AfterInput(void (*fn)(uintptr_t site)) { after_input = fn; }
template <class F> static F Fn(const Routine& r) { return reinterpret_cast<F>(ml->game + r.rva); }

static void Flags(uintptr_t site) {
    __try { frame_cb(site); }
    __except (EXCEPTION_EXECUTE_HANDLER) { static bool said; if (!said) { said = true; ml->Log(mod, "drawing the flags failed"); } }
}
static void Frame(uintptr_t site) { ((void (*)(uintptr_t))orig_frame)(site); Flags(site); }
static void* FrameGives(void* to, uintptr_t site) { void* r = ((void* (*)(void*, uintptr_t))orig_frame)(to, site); Flags(site); return r; }

// ---- driving
constexpr size_t CHANNELS = 32;
constexpr ULONGLONG HOLDS = 250;                                   // ms: what was asked for is over by then, as after a pause
struct Want { uintptr_t m; Control c; ULONGLONG at; };
static Want wants[32];
static std::mutex lock;                                            // the step may run on another thread than our tick
static void Set(uint8_t* record, size_t at, float v) { memcpy(record + at, &v, 4); }
void SetControl(uint8_t* r, int k, float v) { if (k >= 0 && (size_t)k < CHANNELS) Set(r, B->channels + 4 * (size_t)k, v); }
static struct { uintptr_t m = 0; int at = -1; ULONGLONG when = 0; } pressed;
void Press(uintptr_t m, int k) { const std::lock_guard<std::mutex> l(lock); pressed = { m, k, GetTickCount64() }; }
static void Write(uintptr_t site) {
    const ULONGLONG now = GetTickCount64();
    const uint64_t n = At<uint64_t>(site + B->machines + 8), records = At<uint64_t>(site + B->inputs + 8), engines = At<uint64_t>(site + B->engines + 8);
    const uintptr_t list = At<uintptr_t>(site + B->machines), input = At<uintptr_t>(site + B->inputs), engine = At<uintptr_t>(site + B->engines);
    if (!list || !input || n > 4096 || records > 4096) return;
    const uintptr_t mine = ml->Controlled(site);
    for (const Want& w : wants) {
        if (!w.m || now - w.at > HOLDS || w.m == mine) continue;
        for (uint64_t i = 0; i < n && i < records; i++) {
            if (At<uintptr_t>(list + i * 8) != w.m) continue;
            uint8_t* r = (uint8_t*)(input + i * B->input_size);
            const Control& c = w.c;
            if (c.kind == NAMED) {
                const bool stop = c.sides && c.brake > .5f; const float v[5] = { stop ? 0 : c.sides ? std::clamp(c.gas - c.steer, -1.f, 1.f) : c.gas, stop ? 0 : c.sides ? std::clamp(c.gas + c.steer, -1.f, 1.f) : c.steer, c.brake, c.tip, c.gate };
                for (int k = 0; k < 5; k++) SetControl(r, c.at[k], v[k] * c.way[k]);
                for (const auto& l : c.more) SetControl(r, l.at, l.v);
                if (pressed.m == w.m) { if (now - pressed.when < HOLDS) SetControl(r, pressed.at, 1); pressed = {}; }
                SetControl(r, c.couple, c.join);
            } else {
                if (c.kind == OWN_TRACKS) { Set(r, B->tracks, c.brake > .5f ? 0 : std::clamp(c.gas - c.steer, -1.f, 1.f)); Set(r, B->tracks + 4, c.brake > .5f ? 0 : std::clamp(c.gas + c.steer, -1.f, 1.f)); }
                else { Set(r, 0x00, c.gas); Set(r, 0x04, c.steer); }
                Set(r, 0x10, c.brake);
                if (c.tip != 0) Set(r, 0x08, c.tip);
                if (c.gate != 0) Set(r, 0x0C, c.gate);
                if (c.arm) { Set(r, 0x08, c.boom); Set(r, 0x0C, c.bucket); Set(r, 0x18, c.slew); Set(r, 0x1C, c.stick); }      // the same places in both builds: src/game/digger.cpp has them checked
            }
            if (engine && i < engines && engines <= 4096) At<uint8_t>(engine + i) = 1;
            break;
        }
    }
}
static bool WriteSafely(uintptr_t site) { __try { Write(site); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static void Step(uintptr_t site) {
    orig_control(site);
    if (!drives) return;
    if (after_input) after_input(site);
    const std::lock_guard<std::mutex> l(lock);
    if (WriteSafely(site)) return;
    drives = false;
    ml->Log(mod, "driving a machine failed: no more of it until the game is started again");
}
void Drive(uintptr_t m, const Control& c) {
    if (!m || !drives) return;
    const ULONGLONG now = GetTickCount64();
    const std::lock_guard<std::mutex> l(lock);
    Want* to = nullptr;
    for (Want& w : wants) if (w.m == m) to = &w;
    for (Want& w : wants) if (!to && (!w.m || now - w.at > HOLDS)) to = &w;
    if (!to) return;
    to->m = m; to->c = c; to->at = now;
    for (float* v : { &to->c.gas, &to->c.steer, &to->c.brake, &to->c.tip, &to->c.gate, &to->c.slew, &to->c.boom, &to->c.stick, &to->c.bucket, &to->c.more[0].v, &to->c.more[1].v, &to->c.more[2].v, &to->c.more[3].v }) *v = std::isfinite(*v) ? std::clamp(*v, -1.f, 1.f) : 0;
}
bool Drives() { return drives; }
static int ChannelBody(uintptr_t m, const char* name, size_t len) {
    const uintptr_t spec = At<uintptr_t>(m + B->spec);
    const uintptr_t rows = At<uintptr_t>(spec + B->spec_levers);
    const uint64_t n = At<uint64_t>(spec + B->spec_levers + 8);
    if (!rows || n > 64) return -1;
    for (uint64_t i = 0; i < n; i++) {
        const Text& t = At<Text>(rows + i * B->lever_size);
        if (t.n == len && !memcmp(t.p, name, len)) return i < CHANNELS ? (int)i : -1;                         // the game hands them over by their place in the file. The number at 0xD0 is that of the panel one is on
    }
    return -1;
}
int ControlOf(uintptr_t m, const std::string& name) {
    if (!B || !m || name.empty() || !Matches(ml->game, B->levers_seen)) return -1;
    __try { return ChannelBody(m, name.c_str(), name.size()); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

bool Init(const MLApi* api, const char* name, void (*on_frame)(uintptr_t)) {
    ml = api; mod = name; frame_cb = on_frame;
    B = FindBuild(ml->game_id);
    if (!B) { ml->Log(mod, "off: this version of the game, %s, is not known", ml->game_id); return false; }
    const struct { const char* what; const Routine& r; } all[] = {
        { "make", B->make }, { "give", B->give }, { "send back", B->send_back }, { "recovery", B->recover }, { "footprint", B->foot }, { "free", B->free_sized }, { "vehicle count", B->vehicles },
        { "place at", B->place_at }, { "ground", B->ground }, { "water", B->water }, { "body place", B->body_at }, { "cell", B->cell }, { "bed owner", B->bed_owner }, { "bed load", B->bed_lay },
        { "load model", B->load_model }, { "alloc", B->alloc }, { "release", B->release }, { "frame", B->frame_fn }, { "input", B->control_fn } };
    for (const auto& a : all) if (!Matches(ml->game, a.r)) { ml->Log(mod, "off: the game's %s routine is not what was expected", a.what); B = nullptr; return false; }
    if (!ml->HookCall(mod, B->control.site, B->control.target, (void*)&Step, (void**)&orig_control)
        || !ml->HookCall(mod, B->frame.site, B->frame.target, B->frame_gives ? (void*)&FrameGives : (void*)&Frame, &orig_frame)) { ml->Log(mod, "off: a call of the game could not be hooked"); B = nullptr; return false; }
    drives = true;
    return true;
}

// ---- the open map
static bool Read(uintptr_t at, char* out, int n) {
    const Text& t = At<Text>(at);
    if (!t.p || !t.n || t.n >= (uint64_t)n) { *out = 0; return false; }
    memcpy(out, t.p, (size_t)t.n); out[t.n] = 0;
    return true;
}
static bool ReadName(uintptr_t at, char* out, int n) {
    if (!B->plain_names) return Read(at, out, n);
    const char* p = At<const char*>(at);
    const size_t k = p ? strnlen(p, (size_t)n) : 0;
    *out = 0;
    if (!k || k >= (size_t)n) return false;
    memcpy(out, p, k); out[k] = 0;
    return true;
}
bool SiteFiles(uintptr_t site, char* file, char* save, char* name, int nf, int ns, int nn) {
    if (!B) return false;
    __try { Read(site + B->site_name, name, nn); ReadName(site + B->site_save, save, ns); return ReadName(site + B->site_file, file, nf) && !strstr(file, "/data/ui/"); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// ---- drawing
static int LoadBody(uintptr_t site, const char* path) { Text t = Str(path); return Fn<int (*)(uintptr_t, const Text*)>(B->load_model)(site, &t); }
int LoadModel(uintptr_t site, const char* path) {
    if (!B) return -1;
    __try { return LoadBody(site, path); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
// One entry of the frame's draw list, as the game fills it for the rock drill.
#pragma pack(push, 1)
struct Item {
    Pose at;
    float scale[2]; float one; int32_t three; uint64_t z0; uint16_t model, range; uint8_t material, z1[3];
    uint8_t z2[26]; uint8_t ff, z3[5];
    float up[2]; uint8_t own, z4[3]; float one2; uint8_t z5[0x30];
    float axis[8]; uint8_t z6[0x20];
};
#pragma pack(pop)
static_assert(sizeof(Item) == 0x120 && offsetof(Item, model) == 0x78 && offsetof(Item, ff) == 0x9A && offsetof(Item, up) == 0xA0 && offsetof(Item, axis) == 0xE0);
struct Range { int32_t part; uint8_t material, rest[0x27]; };
static_assert(sizeof(Range) == 0x2C);
static uintptr_t ModelAt(uintptr_t site, int i) {                  // the models sit two to a block in a std::deque
    const uintptr_t d = site + B->models, first = At<uintptr_t>(d + 8), cur = At<uintptr_t>(d);
    const int64_t n = int64_t(cur - first) / B->model_size + i;
    return At<uintptr_t>(At<uintptr_t>(d + 0x18) + (n >> 1) * 8) + (n & 1) * B->model_size;
}
static void Append(uintptr_t site, const Item& it) {
    uintptr_t& list = At<uintptr_t>(site + B->items);
    uint64_t& count = At<uint64_t>(site + B->items + 8);
    uint64_t& room = At<uint64_t>(site + B->items + 16);
    if (count == room) {
        const uint64_t more = room ? room * 2 : 64;
        const uintptr_t to = Fn<uintptr_t (*)(size_t, size_t)>(B->alloc)(more * sizeof(Item), 32);
        if (!to) return;
        if (count) memcpy((void*)to, (void*)list, count * sizeof(Item));
        Fn<void (*)(uintptr_t, size_t)>(B->release)(list, 32);
        list = to; room = more;
    }
    memcpy((void*)(list + count * sizeof(Item)), &it, sizeof it);
    count++;
}
void Draw(uintptr_t site, int model, const Pose& at) {
    if (!B || model < 0) return;
    const uintptr_t m = ModelAt(site, model), ranges = At<uintptr_t>(m + 0x18);
    const uint64_t n = At<uint64_t>(m + 0x20);
    for (uint64_t i = 0; i < n && i < 64; i++) {
        Item it{};
        it.at = at;
        it.scale[0] = it.scale[1] = it.one = it.one2 = it.up[1] = it.axis[2] = 1;
        it.three = 3; it.ff = 0xFF; it.own = 1;
        it.model = (uint16_t)model; it.range = (uint16_t)i; it.material = At<Range>(ranges + i * sizeof(Range)).material;
        Append(site, it);
    }
}
void Draw(uintptr_t site, int model, const std::vector<Pose>& parts, const std::vector<char>& hide) {
    if (!B || model < 0) return;
    const uintptr_t m = ModelAt(site, model), ranges = At<uintptr_t>(m + 0x18); const uint64_t n = At<uint64_t>(m + 0x20);
    for (uint64_t i = 0; i < n && i < 2000; i++) {
        const Range& r = At<Range>(ranges + i * sizeof(Range)); if (r.part < 0 || (size_t)r.part >= parts.size() || hide[(size_t)r.part]) continue;
        Item it{}; it.at = parts[(size_t)r.part]; it.scale[0] = it.scale[1] = it.one = it.one2 = it.up[1] = it.axis[2] = 1; it.three = 3; it.ff = 0xFF; it.own = 1;
        it.model = (uint16_t)model; it.range = (uint16_t)i; it.material = r.material; Append(site, it);
    }
}

// ---- machines
size_t Machines(uintptr_t site) { return B ? (size_t)At<uint64_t>(site + B->machines + 8) : 0; }
uintptr_t Machine(uintptr_t site, size_t i) { return i < Machines(site) ? At<uintptr_t>(At<uintptr_t>(site + B->machines) + i * 8) : 0; }
int Number(uintptr_t site, uintptr_t m) { if (m) for (size_t i = 0; i < Machines(site); i++) if (Machine(site, i) == m) return (int)i; return -1; }
bool Name(uintptr_t m, char* out, int n) { return m && ml->MachineName(m, out, n) && *out; }
bool Is(const char* name, const char* item) {
    const size_t n = strlen(item);
    if (!strncmp(name, "delivered_", 10)) name += 10;
    if (strncmp(name, item, n)) return false;
    name += n;
    if (!*name) return true;
    if (*name++ != '_' || !*name) return false;
    for (; *name; name++) if (*name < '0' || *name > '9') return false;
    return true;
}
bool Where(uintptr_t m, double xyz[3]) {
    if (!B || !m) return false;
    alignas(32) double c[4] = {};                                  // the getter writes four
    __try { (*(void* (***)(double*, uintptr_t))m)[B->pos_slot](c, m); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    memcpy(xyz, c, 3 * sizeof(double));
    return std::isfinite(c[0]) && std::isfinite(c[1]) && std::isfinite(c[2]);
}
static bool AxesBody(uintptr_t m, float f[16]) { __try { (*(void* (***)(float*, uintptr_t))m)[B->axes_slot](f, m); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
bool Axes(uintptr_t m, Pose* out) {
    alignas(64) float f[32] = {};
    double at[3];
    if (!B || !m || !AxesBody(m, f) || !Where(m, at)) return false;
    for (int k = 0; k < 3; k++) if (!(std::fabs(std::hypot(f[k * 4], f[k * 4 + 1], f[k * 4 + 2]) - 1) < .02f)) return false;
    *out = {};
    memcpy(out->x, f, 12); memcpy(out->y, f + 4, 12); memcpy(out->z, f + 8, 12); memcpy(out->at, at, sizeof at);
    return true;
}
bool Stands(uintptr_t m, double* yaw, double* up) {
    Pose p;
    if (!Axes(m, &p)) return false;
    *yaw = std::atan2(p.z[0], p.z[2]); *up = p.y[1];
    return true;
}
struct Covers { float e[4]; uint64_t pad; uintptr_t from, to, end; };
static bool FootprintBody(uintptr_t site, size_t i, float e[4]) {
    Covers f{};
    const bool ok = Fn<bool (*)(uintptr_t, uint64_t, uint64_t, void*)>(B->foot)(site, i, 0, &f);
    if (f.from) Fn<void (*)(uintptr_t, uint64_t)>(B->free_sized)(f.from, f.end - f.from);
    memcpy(e, f.e, sizeof f.e);
    return ok;
}
bool Footprint(uintptr_t site, size_t i, float e[4]) {
    if (!B || !Machine(site, i)) return false;
    __try { if (!FootprintBody(site, i, e)) return false; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (e[0] > e[1]) std::swap(e[0], e[1]);
    if (e[2] > e[3]) std::swap(e[2], e[3]);
    return std::isfinite(e[0] + e[1] + e[2] + e[3]);
}
int Make(uintptr_t site, const char* item) {
    if (!B) return -1;
    const Text t = Str(item);
    __try {
        const int i = Fn<int (*)(uintptr_t, const Text*)>(B->make)(site, &t);
        // it must be the player's, or the game will not send it back
        if (i >= 0 && Machine(site, (size_t)i)) Fn<void (*)(uintptr_t, uint64_t, int)>(B->give)(site, (uint64_t)i, At<int>(site + B->player));
        return i;
    } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(mod, "making %s failed", item); return -1; }
}
bool Put(uintptr_t site, int machine, double x, double y, double z, float yaw) {
    if (!B || machine < 0 || !std::isfinite(x + y + z + yaw)) return false;
    alignas(32) const double p[4] = { x, y, z, z };
    __try { Fn<void (*)(uintptr_t, uint64_t, const double*, float, void*)>(B->place_at)(site, (uint64_t)machine, p, yaw, nullptr); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static void SendFree(uintptr_t site, int machine, Text* t) {       // the fee is 0 while our own call runs
    float& fee = At<float>(site + B->recovery);
    const float was = fee;
    if (!(was >= 0 && was < 1e6f)) { ml->Log(mod, "the recovery fee is not where it was expected: nothing is sent back"); return; }
    __try { fee = 0; Fn<int (*)(uintptr_t, int, void*)>(B->send_back)(site, machine, t); } __finally { fee = was; }
}
bool SendBack(uintptr_t site, int machine, char* why, int n) {
    if (n > 0) *why = 0;
    const uintptr_t was = machine < 0 ? 0 : Machine(site, (size_t)machine);
    if (!B || !was) return false;
    Text t{ nullptr, 0, {} };
    t.p = t.buf;
    __try {
        SendFree(site, machine, &t);
        if (t.n && t.n < (uint64_t)n) { memcpy(why, t.p, (size_t)t.n); why[t.n] = 0; }
        if (t.p != t.buf) Fn<void (*)(uintptr_t, uint64_t)>(B->free_sized)((uintptr_t)t.p, *(uint64_t*)t.buf + 1);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return Number(site, was) < 0;
}
int Vehicles(uintptr_t site) {
    if (!B) return -1;
    __try { return Fn<int (*)(uintptr_t)>(B->vehicles)(site); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
struct Row { const char *name, *title, *low; uint8_t kind, made, pad[6]; };
static_assert(sizeof(Row) == 0x20);
static int CatalogBody(const char** out, int room) {
    __try {
        const Row* rows = At<Row*>((uintptr_t)ml->game + B->store);
        const uint64_t n = At<uint64_t>((uintptr_t)ml->game + B->store + 8);
        int k = 0;
        if (rows && n <= 8192) for (uint64_t i = 0; i < n && k < room; i++) if (rows[i].name && *rows[i].name) out[k++] = rows[i].name;
        return k;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
std::vector<std::string> Catalog() {
    std::vector<const char*> p(8192);
    p.resize(B ? (size_t)CatalogBody(p.data(), (int)p.size()) : 0);
    return std::vector<std::string>(p.begin(), p.end());
}

// ---- beds: each a small ground of its own. 0x108 its size in cells, 0x118 how large one is, 0x128 the cells, 32 bytes each: the materials of four layers at
// 0xC, their thicknesses at 0x10. 0x190 the m3 of each material that is in no cell
constexpr size_t BED = 0x340, MATERIAL = 0x178;
struct Bed { int nx = 0, nz = 0; float d[2] = {}; const uint8_t* cells = nullptr; const double* dust = nullptr; size_t dusts = 0; int number = -1; };
static bool BedOf(uintptr_t site, uintptr_t m, Bed* out) {
    if (!B || !m) return false;
    __try {
        const uint64_t n = At<uint64_t>(site + B->beds + 8);
        for (uint64_t i = 0; i < n && i < 1024; i++) {
            if (Fn<uintptr_t (*)(uintptr_t, uint32_t)>(B->bed_owner)(site, (uint32_t)i) != m) continue;
            const uintptr_t b = At<uintptr_t>(site + B->beds) + i * BED;
            if (!At<uint8_t>(b)) continue;
            Bed o;
            o.nx = At<int>(b + 0x108); o.nz = At<int>(b + 0x10C); o.d[0] = At<float>(b + 0x118); o.d[1] = At<float>(b + 0x11C);
            o.cells = At<const uint8_t*>(b + 0x128); o.dust = At<const double*>(b + 0x190); o.dusts = (size_t)At<uint64_t>(b + 0x198); o.number = (int)i;
            if (o.nx > 0 && o.nz > 0 && o.nx <= 512 && o.nz <= 512 && o.cells && At<uint64_t>(b + 0x130) == (uint64_t)o.nx * (uint64_t)o.nz && o.d[0] > .001f && o.d[0] < 5 && o.d[1] > .001f && o.d[1] < 5 && o.dusts <= 64) { *out = o; return true; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}
static bool Copy(void* to, const void* from, size_t n) { __try { memcpy(to, from, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
bool HasBed(uintptr_t site, uintptr_t m) { Bed b; return BedOf(site, m, &b); }
static double LoadBody(const Bed& b, int material) {
    double v = 0, loose = 0;
    __try {
        for (size_t i = 0; i < (size_t)b.nx * (size_t)b.nz; i++) for (int k = 0; k < 4; k++) if (material < 0 || (b.cells[i * 32 + 0xC + (size_t)k] & 31) == material) v += *(const float*)(b.cells + i * 32 + 0x10 + 4 * (size_t)k);
        if (b.dust) for (size_t i = 0; i < b.dusts; i++) if (material < 0 || (int)i == material) loose += b.dust[i];
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
    v = v * b.d[0] * b.d[1] + loose;
    return std::isfinite(v) ? v : -1;
}
double Load(uintptr_t site, uintptr_t m, int material) { Bed b; return BedOf(site, m, &b) ? LoadBody(b, material) : -1; }
static bool Lay(uintptr_t site, uint32_t bed, const void* record) { __try { return Fn<bool (*)(uintptr_t, uint32_t, const void*)>(B->bed_lay)(site, bed, record); } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(mod, "laying a load failed"); return false; } }
static size_t Kinds(uintptr_t site) { __try { return (size_t)At<uint64_t>(site + B->materials + 8); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
bool Fill(uintptr_t site, uintptr_t m, int material, double m3, bool more) {
    Bed b;
    const size_t kinds = Kinds(site);
    if (!BedOf(site, m, &b) || !kinds || kinds > 32 || !(m3 >= 0) || m3 > 500 || (m3 > 0 && (material < 0 || (size_t)material >= kinds))) return false;
    const size_t n = (size_t)b.nx * (size_t)b.nz;
    std::vector<uint8_t> raw(n * 32);                              // empty cells: as in a save, only the layers are filled in
    if (more) { std::vector<uint8_t> now(n * 32); if (!Copy(now.data(), b.cells, now.size())) return false; for (size_t i = 0; i < n; i++) memcpy(&raw[i * 32 + 0xC], &now[i * 32 + 0xC], 20); }
    // heaped towards the middle, as from a loader. The same sum whatever the bed's size
    std::vector<float> high(n);
    double sum = 0;
    for (size_t i = 0; i < n; i++) {
        const double x = ((double)(i % (size_t)b.nx) + .5) / b.nx * 2 - 1, z = ((double)(i / (size_t)b.nx) + .5) / b.nz * 2 - 1;
        high[i] = (float)(std::fabs(x) > .92 || std::fabs(z) > .92 ? 0 : 1 + .35 * (1 - std::max(std::fabs(x), std::fabs(z))));
        sum += high[i];
    }
    const double by = sum > 0 ? m3 / (sum * b.d[0] * b.d[1]) : 0;
    if (m3 > 0) for (size_t i = 0; i < n; i++) {
        const float add = (float)(high[i] * by);
        if (!(add > 0)) continue;
        uint8_t* mat = &raw[i * 32 + 0xC];
        float thick[4]; memcpy(thick, &raw[i * 32 + 0x10], 16);
        int k = -1, top = -1;
        for (int j = 0; j < 4; j++) if (thick[j] > 0) top = j;
        if (top >= 0 && (mat[top] & 31) == material) k = top; else if (top < 3) k = top + 1;
        if (k < 0) k = 3;                                          // four different layers already: it is counted as the topmost
        if (k > top) mat[k] = (uint8_t)material;
        thick[k] += add;
        memcpy(&raw[i * 32 + 0x10], thick, 16);
    }
    std::vector<double> dust(kinds);
    if (more && b.dust && !Copy(dust.data(), b.dust, std::min(kinds, b.dusts) * 8)) return false;
    alignas(32) uint8_t record[0x140] = {};                        // as the reader of saves fills it
    const auto put = [&](size_t at, uint64_t v) { memcpy(record + at, &v, 8); };
    const int none = -1;
    memcpy(record, &b.nx, 4); memcpy(record + 4, &b.nz, 4); memcpy(record + 0x58, &none, 4);
    put(0x20, (uint64_t)raw.data()); put(0x28, n); put(0x30, n); put(0x88, (uint64_t)dust.data()); put(0x90, kinds); put(0x98, kinds);
    return Lay(site, (uint32_t)b.number, record);
}
static bool NameAt(uintptr_t site, int number, char out[64]) { __try { if (number < 0 || (uint64_t)number >= At<uint64_t>(site + B->materials + 8)) return false; const char* s = At<const char*>(At<uintptr_t>(site + B->materials) + (size_t)number * MATERIAL); int i = 0; for (; i < 63 && s[i]; i++) out[i] = s[i]; out[i] = 0; return i > 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
std::string MaterialName(uintptr_t site, int number) { char s[64]; return B && NameAt(site, number, s) ? s : ""; }
int Material(uintptr_t site, const char* name) {
    if (!B) return -1;
    __try {
        const uintptr_t list = At<uintptr_t>(site + B->materials);
        const uint64_t n = At<uint64_t>(site + B->materials + 8);
        for (uint64_t i = 0; i < n && i < 256; i++) { const Text& t = At<Text>(list + i * MATERIAL); if (t.n == strlen(name) && !memcmp(t.p, name, t.n)) return (int)i; }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return -1;
}

// ---- the ground
struct Grid { uint32_t w, h; float cell; int32_t ox, oz; };
static bool ReadGrid(uintptr_t site, Grid* g) {
    if (!B) return false;
    __try {
        const uintptr_t at = site + B->grid;
        *g = { At<uint32_t>(at + 0x9C), At<uint32_t>(at + 0xA0), At<float>(at + 0xAC), At<int32_t>(at + 0xBC), At<int32_t>(at + 0xC0) };
        return g->w && g->h && g->w <= 16384 && g->h <= 16384 && g->cell > 0.01f && g->cell < 100;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Extents(uintptr_t site, Extent* out) { Grid g; if (!ReadGrid(site, &g)) return false; *out = { (double)g.ox * g.cell, (double)g.oz * g.cell, ((double)g.ox + g.w) * g.cell, ((double)g.oz + g.h) * g.cell }; return true; }
bool Inside(uintptr_t site, double x, double z) { Extent e; return Extents(site, &e) && x >= e.x0 && z >= e.z0 && x < e.x1 && z < e.z1; }
float Ground(uintptr_t site, double x, double z) {
    if (!Inside(site, x, z)) return NAN;
    __try { return Fn<float (*)(uintptr_t, float, float)>(B->ground)(site, (float)x, (float)z); } __except (EXCEPTION_EXECUTE_HANDLER) { return NAN; }
}
float Water(uintptr_t site, double x, double z) {
    if (!B) return -1e9f;
    __try { return Fn<float (*)(uintptr_t, float, float)>(B->water)(site, (float)x, (float)z); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1e9f; }
}
int Top(uintptr_t site, double x, double z) {
    Grid g;
    if (!ReadGrid(site, &g)) return -1;
    const double ix = std::floor(x / g.cell) - g.ox, iz = std::floor(z / g.cell) - g.oz;
    if (!(ix >= 0 && iz >= 0 && ix < g.w && iz < g.h)) return -1;
    __try {
        const uint8_t* p = Fn<const uint8_t* (*)(uintptr_t, uint32_t)>(B->cell)(site + B->grid, (uint32_t)iz * g.w + (uint32_t)ix);
        if (!p) return -1;
        for (int k = 3; k >= 0; k--) if (*(const float*)(p + 0x10 + 4 * k) > .01f) return p[0xC + k] & 31;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return -1;
}
// A tree is a body of the game's physics (Jolt, in doubles) that stands still until it is felled: marked 3 where others have 0
static size_t TreesBody(uintptr_t site, Trunk* out, size_t room) {
    size_t n = 0;
    __try {
        const uintptr_t sys = At<uintptr_t>(At<uintptr_t>(site + B->physics + 0x28) + 0x38);
        const uint64_t all = At<uint64_t>(sys + 0x10);
        const uintptr_t* list = At<uintptr_t*>(sys + 0x20);
        if (all > 200000) return 0;
        for (uint64_t i = 0; i < all && n < room; i++) {
            const uintptr_t b = list[i];
            if (!b || (b & 1) || !At<uintptr_t>(b + 0x58) || At<uint32_t>(b + 0x60) != 3) continue;
            const float *lo = &At<float>(b + 0x30), *hi = &At<float>(b + 0x40);
            if (hi[1] - lo[1] >= 1.2f) out[n++] = { (lo[0] + hi[0]) / 2., (lo[2] + hi[2]) / 2. };
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return n;
}
std::vector<Trunk> Trees(uintptr_t site) { std::vector<Trunk> v(60000); v.resize(B ? TreesBody(site, v.data(), v.size()) : 0); return v; }
constexpr size_t ROCK = 0x480;
static size_t StonesBody(uintptr_t site, Stone* out, size_t room) {
    size_t n = 0;
    __try {
        const uint64_t all = At<uint64_t>(site + B->rocks + 8);
        const uintptr_t list = At<uintptr_t>(site + B->rocks);
        for (uint64_t i = 0; i < all && i < 20000 && n < room; i++) {
            const uintptr_t r = list + i * ROCK;
            if (At<int>(r) == -1) continue;
            alignas(32) Pose p{};
            Fn<void (*)(Pose*, uintptr_t, uint32_t)>(B->body_at)(&p, site + B->physics, At<uint32_t>(r));
            const float x = At<float>(r + 0x10), y = At<float>(r + 0x14), z = At<float>(r + 0x18);
            if (std::isfinite(p.at[0] + p.at[1] + p.at[2]) && x > 0 && y > 0 && z > 0 && x < 20 && y < 20 && z < 20) out[n++] = { p.at[0], p.at[1], p.at[2], std::max(x, z), y };
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return n; }
    return n;
}
std::vector<Stone> Stones(uintptr_t site) { std::vector<Stone> v(8000); v.resize(B ? StonesBody(site, v.data(), v.size()) : 0); return v; }
}
