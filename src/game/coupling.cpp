#include "coupling.h"
#include "build.h"
#include "game.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <windows.h>

namespace game {
// seen: the search for a trailer to take, where the game looks at both: whether it has an eye to be pulled by, and who pulls it
struct CoupleBuild { const char* id; uint32_t eye, by; Routine seen; };
static const CoupleBuild KNOWN[] = {
    { "8bc760ee0dcf", 0x1048, 0x1050, { 0x5A4930, "80b9481000000175e74883b9501000000075dd" } },
    { "d92831bb5c11", 0x1058, 0x1060, { 0x5C1BB0, "80b9581000000175e74883b9601000000075dd" } },
};
static const CoupleBuild* C;
static const GameBuild* G;
bool InitCoupling(const MLApi* api, const char* mod) {
    C = nullptr; G = FindBuild(api->game_id);
    for (const CoupleBuild& c : KNOWN) if (!strcmp(c.id, api->game_id) && Matches(api->game, c.seen)) C = &c;
    if (!C || !G) { C = nullptr; api->Log(mod, "trailers are hitched in another way in this version of the game: nothing comes on a lowboy, and nobody sees what a truck pulls"); return false; }
    return true;
}
bool Couples() { return C != nullptr; }
static uintptr_t By(uintptr_t m) { if (!C || !m) return 0; __try { return At<uint8_t>(m + C->eye) == 1 ? At<uintptr_t>(m + C->by) : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }

uintptr_t PulledBy(uintptr_t site, uintptr_t m) {                 // what stands there may be a place inside the machine that pulls: the nearest one before it then
    const uintptr_t p = By(m); uintptr_t best = 0; if (!p) return 0;
    for (size_t i = 0; i < Machines(site); i++) if (const uintptr_t o = Machine(site, i); o && o != m && o <= p && p - o < 0x4000 && o > best) best = o;
    return best;
}
bool Pulled(uintptr_t m) { return By(m) != 0; }

// ---- a loaded model, as game.cpp draws it: its parts, 0x50 bytes each, its ranges, 0x2C, its points, 0x1C, and the numbers of the points
struct Raw { uintptr_t parts, ranges, points, marks; uint64_t np, nr, nv, nm; };
static bool Get(void* to, uintptr_t from, size_t n) { __try { memcpy(to, (const void*)from, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static bool RawOf(uintptr_t site, int i, Raw* r) {
    __try {
        const uintptr_t d = site + G->models, first = At<uintptr_t>(d + 8), cur = At<uintptr_t>(d); const int64_t n = int64_t(cur - first) / G->model_size + i;      // as ModelAt in game.cpp
        const uintptr_t m = At<uintptr_t>(At<uintptr_t>(d + 0x18) + (n >> 1) * 8) + (n & 1) * G->model_size;
        *r = { At<uintptr_t>(m), At<uintptr_t>(m + 0x18), At<uintptr_t>(m + 0x30), At<uintptr_t>(m + 0x48), At<uint64_t>(m + 8), At<uint64_t>(m + 0x20), At<uint64_t>(m + 0x38), At<uint64_t>(m + 0x50) };
        return r->parts && r->ranges && r->points && r->marks && r->np && r->np <= 4096 && r->nr && r->nr <= 65536 && r->nv && r->nv <= 4000000 && r->nm && r->nm <= 16000000;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool OwnBody(uintptr_t site, const std::string& item, work::Body* out) {
    if (!C || !G || item.empty() || !std::all_of(item.begin(), item.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; })) return false;
    const std::string path = "machines/" + item + ".mesh";
    const int i = LoadModel(site, path.c_str()); Raw r{};
    if (i < 0 || !RawOf(site, i, &r)) return false;
    std::vector<uint8_t> parts(r.np * 0x50), ranges(r.nr * 0x2C), points(r.nv * 0x1C); std::vector<uint32_t> marks(r.nm);
    if (!Get(parts.data(), r.parts, parts.size()) || !Get(ranges.data(), r.ranges, ranges.size()) || !Get(points.data(), r.points, points.size()) || !Get(marks.data(), r.marks, marks.size() * 4)) return false;
    work::Body b; b.mesh = path; b.rig.item = item;
    for (int k = 0; k < 3; k++) { b.lo[k] = 1e9; b.hi[k] = -1e9; }
    const auto by = [](const work::Rest& o, const float v[3], float to[3], bool place) { for (int k = 0; k < 3; k++) to[k] = o.x[k] * v[0] + o.y[k] * v[1] + o.z[k] * v[2] + (place ? o.at[k] : 0); };
    for (uint64_t k = 0; k < r.np; k++) {
        int32_t on; float at[3], q[4]; const uint8_t* p = &parts[k * 0x50]; memcpy(&on, p + 0x20, 4); memcpy(at, p + 0x30, 12); memcpy(q, p + 0x40, 16);
        if (on >= (int64_t)k || on < -1 || !(std::fabs(std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]) - 1) < .01f) || !(std::fabs(at[0]) + std::fabs(at[1]) + std::fabs(at[2]) < 100)) return false;
        const float x = q[0], y = q[1], z = q[2], w = q[3], m[3][3] = { { 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w) }, { 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w) }, { 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y) } };
        const work::Rest under = on < 0 ? work::Rest{} : b.rest[(size_t)on]; work::Rest o;
        by(under, m[0], o.x, false); by(under, m[1], o.y, false); by(under, m[2], o.z, false); by(under, at, o.at, true); b.rest.push_back(o);
    }
    b.hide.assign(r.np, 0);
    for (uint64_t k = 0; k < r.nr; k++) {
        int32_t part; uint32_t n[3]; memcpy(&part, &ranges[k * 0x2C], 4); memcpy(n, &ranges[k * 0x2C + 8], 12);
        if (part < 0 || (uint64_t)part >= r.np || (uint64_t)n[0] + n[1] > r.nm) return false;
        for (uint64_t j = n[0]; j < (uint64_t)n[0] + n[1]; j++) {
            const uint64_t v = (uint64_t)marks[j] + n[2]; if (v >= r.nv) return false;
            float at[3], to[3]; memcpy(at, &points[v * 0x1C], 12); by(b.rest[(size_t)part], at, to, true);
            for (int a = 0; a < 3; a++) { if (!std::isfinite(to[a])) return false; b.lo[a] = std::min(b.lo[a], (double)to[a]); b.hi[a] = std::max(b.hi[a], (double)to[a]); }
        }
    }
    if (!(b.Wide() > .5 && b.Wide() < 12 && b.Long() > .5 && b.Long() < 40 && b.High() > .3 && b.High() < 20)) return false;
    *out = std::move(b); return true;
}
}
