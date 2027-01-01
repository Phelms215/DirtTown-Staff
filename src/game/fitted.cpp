#include "fitted.h"
#include "build.h"
#include <cmath>
#include <map>
#include <windows.h>

namespace fitted {
// code: pieces of the game that use the numbers below. They are the same in both builds: spec and parts of a machine, parent, child and place of a hinge
struct Build { const char* id; uint32_t vtable; int step_slot, edge_slot; Routine step, edge, row, name; };
static const Build kBuilds[] = {
    { "8bc760ee0dcf", 0x1F3F870, 0x18, 0x278, { 0x211F60, "415641554154555756534881ecd0020000c5f811b42480020000" }, { 0x1E1F40, "534881ece0000000c5f811b424d00000004c8b89701d0000450fb691d0100000" },
      { 0x1E1B54, "488bb2701d00004c8b5e40488b46384d89c249c1e3084989c9488d4c241f49c1e2084c0392801d00004901c34883e1e0c4c17e6f4260c4c17e7f014939c3746631db662e0f1f840000000000486350284c39c2753dc5fc5a4030c4c17c5a5220" },
      { 0x1D3DF5, "488b80701d0000488b68404885ed741c488b703831db48397e087427" } },
    { "d92831bb5c11", 0x1D1CB60, 0x18, 0x280, { 0x1EBF10, "4157415641554154555756534881ec28030000c5f811b424d0020000" }, { 0x1C2DE0, "534881ece0000000c5f811b424d00000004c8b89701d0000450fb691f0110000" },
      { 0x1C29F4, "488bb2701d00004c8b5e40488b46384d89c249c1e3084989c9488d4c241f49c1e2084c0392801d00004901c34883e1e0c4c17e6f4260c4c17e7f014939c3746631db662e0f1f840000000000486350284c39c2753dc5fc5a4030c4c17c5a5220" },
      { 0x1B1385, "488b80701d0000488b68404885ed741c488b703831db48397e087427" } },
};
enum : uint32_t { SPEC = 0x1D70, PARTS = 0x1D80, PART = 0x100, LEFT = 0x20, UP = 0x30, AHEAD = 0x40, PLACE = 0x60 };      // of the machine, and of each part
enum : uint32_t { JOINTS = 0x38, JOINT = 0x100, CHILD = 0x28, HINGE = 0x30 };      // of the spec, and of each joint: its name comes first
constexpr uint64_t MOST = 64;

static const MLApi* ml;
static const char* mod;
static const Build* B;
static std::map<uintptr_t, std::shared_ptr<const work::Plant>> known;

static bool Table(const Build& b) {
    __try { const uintptr_t g = (uintptr_t)ml->game, t = g + b.vtable; return At<uintptr_t>(t + b.step_slot) == g + b.step.rva && At<uintptr_t>(t + b.edge_slot) == g + b.edge.rva; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Init(const MLApi* api, const char* name) {
    ml = api; mod = name; B = nullptr;
    for (const Build& b : kBuilds) if (!strcmp(b.id, ml->game_id) && Matches(ml->game, b.step) && Matches(ml->game, b.edge) && Matches(ml->game, b.row) && Matches(ml->game, b.name) && Table(b)) B = &b;
    if (!B) ml->Log(mod, "workers only grade and dig with the game's own machines: those of mods are not what was expected in this version of the game");
    return B != nullptr;
}
bool Is(uintptr_t m) { if (!B || !m) return false; __try { return At<uintptr_t>(m) == (uintptr_t)ml->game + B->vtable; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
void Know(uintptr_t m, std::shared_ptr<const work::Plant> p) { if (p && Is(m)) known[m] = std::move(p); else known.erase(m); }
std::shared_ptr<const work::Plant> Of(uintptr_t m) { const auto i = known.find(m); return i != known.end() && Is(m) ? i->second : nullptr; }
bool Edge(uintptr_t m, void* out) {
    if (!Is(m)) return false;
    __try { return ((bool (*)(uintptr_t, void*))((uintptr_t)ml->game + B->edge.rva))(m, out); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

struct Part { float left[3], up[3], ahead[3]; double at[3]; };
static bool ReadPart(uintptr_t m, int i, Part* p) {
    __try {
        const uintptr_t list = At<uintptr_t>(m + PARTS); const uint64_t n = At<uint64_t>(m + PARTS + 8);
        if (!list || i < 0 || n > MOST || (uint64_t)i >= n) return false;
        const uintptr_t b = list + (uintptr_t)i * PART;
        memcpy(p->left, (const void*)(b + LEFT), 12); memcpy(p->up, (const void*)(b + UP), 12); memcpy(p->ahead, (const void*)(b + AHEAD), 12); memcpy(p->at, (const void*)(b + PLACE), 24);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool Good(const Part& p) {
    for (const float* v : { p.left, p.up, p.ahead }) if (!(std::fabs(std::hypot(v[0], v[1], v[2]) - 1) < .02f)) return false;
    return std::isfinite(p.at[0] + p.at[1] + p.at[2]);
}
static bool ReadHinge(uintptr_t m, const char* name, size_t len, int* child, float at[3]) {
    struct Text { const char* p; uint64_t n; };
    __try {
        const uintptr_t spec = At<uintptr_t>(m + SPEC); if (!spec) return false;
        const uintptr_t rows = At<uintptr_t>(spec + JOINTS); const uint64_t n = At<uint64_t>(spec + JOINTS + 8);
        if (!rows || n > MOST) return false;
        for (uint64_t i = 0; i < n; i++) {
            const uintptr_t r = rows + i * JOINT; const Text& t = At<Text>(r);
            if (t.n != len || !t.p || memcmp(t.p, name, len)) continue;
            *child = At<int>(r + CHILD); memcpy(at, (const void*)(r + HINGE), 12);
            return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}
bool Parts(uintptr_t m, std::vector<double>* out) {
    out->clear();
    if (!Is(m)) return false;
    for (int i = 0; i < (int)MOST; i++) { Part p; if (!ReadPart(m, i, &p)) break; out->insert(out->end(), p.at, p.at + 3); }
    return !out->empty();
}
bool ArmOf(uintptr_t m, work::ArmNow* o, std::string* why) {
    const auto p = Of(m);
    *why = "its arm cannot be read";
    if (!p) return false;
    if (!p->arm) { *why = "they cannot dig a trench with it" + (p->no_arm.empty() ? std::string() : ": " + p->no_arm); return false; }
    work::HingesNow h; Part base;
    if (!ReadPart(m, 0, &base) || !Good(base)) return false;
    for (int k = 0; k < 3; k++) { h.left[k] = base.left[k]; h.up[k] = base.up[k]; h.ahead[k] = base.ahead[k]; }
    for (int i = 0; i < 4; i++) {
        int child = -1; float at[3]; Part q;
        if (!ReadHinge(m, p->hinge[i].c_str(), p->hinge[i].size(), &child, at) || !ReadPart(m, child, &q) || !Good(q)) return false;
        for (int k = 0; k < 3; k++) h.at[i][k] = q.at[k] + q.left[k] * at[0] + q.up[k] * at[1] + q.ahead[k] * at[2];
        if (i == 3) for (int k = 0; k < 3; k++) h.bucket[k] = q.ahead[k];
    }
    struct alignas(32) { double at[4]; float across[4]; float width; float pad[19]; } e{};
    const bool edge = Edge(m, &e);
    for (int k = 0; k < 3; k++) h.teeth[k] = e.at[k];
    h.width = e.width;
    const std::string no = work::Stance(*p, h, o);
    static uintptr_t said = 0;                                     // once for each one that is taken: the first thing to look at when it digs wrong
    if (said != m) {
        said = m; const auto at = [&](int i) { return std::hypot(h.at[i][0] - h.at[i - 1][0], h.at[i][1] - h.at[i - 1][1], h.at[i][2] - h.at[i - 1][2]); };
        ml->Log(mod, "%s: its hinges are %.2f, %.2f and %.2f m apart, its file says %.2f and %.2f for the last two. Turn, boom, stick and bucket at %.2f %.2f %.2f %.2f%s%s", p->title.c_str(), at(1), at(2), at(3), p->boom, p->stick, o->at.turn, o->at.boom, o->at.stick, o->at.bucket, no.empty() ? "" : ": ", no.c_str());
        ml->Log(mod, "they go from %.2f to %.2f, %.2f to %.2f and %.2f to %.2f. Bucket%s %.2f m wide, teeth %.2f %.2f %.2f from the hinge of the house", p->lo[0], p->hi[0], p->lo[1], p->hi[1], p->lo[2], p->hi[2], edge ? "" : " (none)", h.width, h.teeth[0] - h.at[0][0], h.teeth[1] - h.at[0][1], h.teeth[2] - h.at[0][2]);
    }
    if (!edge) { *why = "it has no bucket on"; return false; }
    if (!(h.width > .15 && h.width < 4)) { *why = "what is on its arm is no bucket to dig a trench with"; return false; }
    if (!no.empty()) { *why = no; return false; }
    *why = "";
    return true;
}
}
