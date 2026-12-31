#include "show.h"
#include "../base/file.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace work {
// These files hold much that our own reader does not know. Only the sections asked for are taken out, each on its own
static std::vector<base::Table> Sections(const std::string& text, const std::string& name) {
    std::vector<base::Table> v; std::string part; bool in = false;
    const auto end = [&] { if (!in) return; base::Data d; std::string why; if (base::Parse(part, &d, &why)) v.push_back(d.top); in = false; part.clear(); };
    for (size_t i = 0; i < text.size();) {
        const size_t e = std::min(text.find('\n', i), text.size()); std::string line = text.substr(i, e - i); i = e + 1; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && line[0] == '[') { end(); const size_t a = line.find_first_not_of('['), z = line.find(']'); in = z != std::string::npos && a < z && line.substr(a, z - a) == name; continue; }
        if (in) part += line + "\n";
    }
    end(); return v;
}
// One key of it, when the whole of a section could not be read
static std::string Line(const std::string& text, const std::string& name, const std::string& key) {
    bool in = false;
    for (size_t i = 0; i < text.size();) {
        const size_t e = std::min(text.find('\n', i), text.size()); std::string line = text.substr(i, e - i); i = e + 1; if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && line[0] == '[') { const size_t a = line.find_first_not_of('['), z = line.find(']'); in = z != std::string::npos && a < z && line.substr(a, z - a) == name; continue; }
        if (in && line.compare(0, key.size(), key) == 0 && line.find_first_not_of(" \t", key.size()) != std::string::npos && line[line.find_first_not_of(" \t", key.size())] == '=') return line + "\n";
    }
    return "";
}
static base::Table Keys(const std::string& text, const std::string& name, std::initializer_list<const char*> keys) {
    base::Table t;
    for (const char* k : keys) { base::Data d; std::string why; if (const std::string l = Line(text, name, k); !l.empty() && base::Parse(l, &d, &why)) if (const base::Value* v = d.top.Find(k)) t.Set(k, *v); }
    return t;
}
static void Turn(const float q[4], Rest* r) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    const float m[3][3] = { { 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w) }, { 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w) }, { 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y) } };
    std::memcpy(r->x, m[0], 12); std::memcpy(r->y, m[1], 12); std::memcpy(r->z, m[2], 12);
}
static void Of(const Rest& r, const float v[3], float out[3], bool place) { for (int k = 0; k < 3; k++) out[k] = r.x[k] * v[0] + r.y[k] * v[1] + r.z[k] * v[2] + (place ? r.at[k] : 0); }
static Rest On(const Rest& under, const Rest& r) { Rest o; Of(under, r.x, o.x, false); Of(under, r.y, o.y, false); Of(under, r.z, o.z, false); Of(under, r.at, o.at, true); return o; }

static bool Model(const std::string& path, const Rest& frame, const std::vector<std::string>& inside, Body* out, std::string* why) {
    std::string b; if (!base::ReadFile(path, &b)) { *why = "its model cannot be read"; return false; }
    uint32_t h[6]; if (b.size() < 24 || b.compare(0, 4, "DIGM")) { *why = "its model is of a kind we do not know"; return false; }
    std::memcpy(h, b.data(), 24); const uint64_t parts = h[2], ranges = h[3], points = h[4], marks = h[5];
    if (!parts || parts > 4096 || ranges > 65536 || points > 50000000 || marks > 200000000 || 24 + 64 * parts + 20 * ranges + 28 * points + 4 * marks > b.size()) { *why = "its model is of a kind we do not know"; return false; }
    const char* p = b.data() + 24; out->rest.clear(); out->hide.clear();
    for (uint64_t i = 0; i < parts; i++, p += 64) {
        int32_t on; float v[7]; std::memcpy(&on, p + 32, 4); std::memcpy(v, p + 36, 28); const std::string name(p, strnlen(p, 32));
        if (on >= (int64_t)i) { *why = "the parts of its model are out of order"; return false; }
        Rest r; Turn(v + 3, &r); std::memcpy(r.at, v, 12); out->rest.push_back(On(on < 0 ? frame : out->rest[(size_t)on], r));
        out->hide.push_back(std::any_of(inside.begin(), inside.end(), [&](const std::string& s) { return !s.empty() && name.rfind(s, 0) == 0; }));
    }
    const char *range = p, *point = p + 20 * ranges, *mark = point + 28 * points; for (int k = 0; k < 3; k++) { out->lo[k] = 1e9; out->hi[k] = -1e9; }
    for (uint64_t i = 0; i < ranges; i++) {
        uint32_t r[5]; std::memcpy(r, range + 20 * i, 20); if (r[0] >= parts || (uint64_t)r[2] + r[3] > marks) { *why = "a piece of its model is not there"; return false; }
        if (out->hide[r[0]]) continue;
        for (uint64_t k = r[2]; k < (uint64_t)r[2] + r[3]; k++) {
            uint32_t n; std::memcpy(&n, mark + 4 * k, 4); if ((uint64_t)n + r[4] >= points) { *why = "a piece of its model is not there"; return false; }
            float v[3], at[3]; std::memcpy(v, point + 28 * ((uint64_t)n + r[4]), 12); Of(out->rest[r[0]], v, at, true);
            for (int j = 0; j < 3; j++) { out->lo[j] = std::min(out->lo[j], (double)at[j]); out->hi[j] = std::max(out->hi[j], (double)at[j]); }
        }
    }
    const double all = out->Wide() + out->High() + out->Long(); if (!(all > .01 && all < 300)) { *why = "its model is empty"; return false; }
    out->mesh = path; return true;
}
static void Drives(const std::string& text, const std::string& item, const double off[3], Body* b) {      // with the controls the player has in it
    Rig& r = b->rig; r = {}; r.item = item; const base::Table d = Keys(text, "road_drive", { "throttle", "steer", "park", "steer_max_deg" }); std::vector<std::string> has;
    for (const base::Table& c : Sections(text, "control")) has.push_back(c.Text("name"));
    const auto name = [&](const char* key) { std::string s = d.Text(key); if (!s.empty() && s[0] == '-') s.erase(0, 1); const size_t dot = s.find(".value"); if (dot == std::string::npos || dot + 6 != s.size()) return std::string(); s.resize(dot); return std::find(has.begin(), has.end(), s) != has.end() ? s : std::string(); };
    const std::string gas = name("throttle"), steer = name("steer"), stop = name("park"); if (gas.empty() || steer.empty()) return;      // a script stands between: we cannot know what it wants
    double front = -1e9, back = 1e9, track = 0; for (const base::Table& a : Sections(text, "axle")) { const double z = a.Number("z"); front = std::max(front, z); back = std::min(back, z); track = std::max(track, a.Number("track")); }
    if (front - back < .8) return;
    const double turn = std::clamp(d.Number("steer_max_deg", 30), 10., 60.) * 3.14159265 / 180;
    r.gas = gas; r.steer = steer; r.brake = stop; r.truck.half = std::clamp(std::min(b->Wide(), track > .5 ? track + .8 : 99.) / 2, .5, 4.); r.truck.nose = std::clamp(b->hi[2], .6, 20.); r.truck.tail = std::clamp(-b->lo[2], .6, 20.);
    (void)off; r.truck.turn = std::clamp((front - back) / std::tan(turn) + 1.2, 4., 25.); r.truck.fast = 18 / 3.6; r.truck.climb = .22; r.truck.lean = .12;
}
bool Read(const std::string& toml, const std::string& item, Body* out, std::string* why) {
    std::string text; if (!base::ReadFile(toml, &text)) { *why = "its file cannot be read"; return false; }
    const base::Table m = Keys(text, "model", { "file", "axes", "offset", "inside" }); const std::string file = m.Text("file"); if (file.empty()) { *why = "its file names no model"; return false; }
    Rest frame; const auto axes = m.Texts("axes");                 // which way the model's own three directions go
    if (axes.size() == 3) { float* to[3] = { frame.x, frame.y, frame.z }; for (int k = 0; k < 3; k++) { std::string a = axes[(size_t)k]; float s = 1; if (!a.empty() && a[0] == '-') { s = -1; a.erase(0, 1); }
        if (a == "right") { a = "left"; s = -s; } else if (a == "down") { a = "up"; s = -s; } else if (a == "back" || a == "backward") { a = "forward"; s = -s; }
        const int w = a == "left" ? 0 : a == "up" ? 1 : a == "forward" ? 2 : -1; if (w < 0) { *why = "its model lies in a way we do not know"; return false; } to[k][0] = to[k][1] = to[k][2] = 0; to[k][w] = s; } }
    double off[3] = {}; if (const auto o = m.Numbers("offset"); o.size() == 3) for (int k = 0; k < 3; k++) { off[k] = o[(size_t)k]; frame.at[k] = (float)off[k]; }
    const size_t cut = toml.find_last_of("/\\"); if (!Model((cut == std::string::npos ? std::string() : toml.substr(0, cut + 1)) + file, frame, m.Texts("inside"), out, why)) return false;
    Drives(text, item, off, out); return true;
}
bool Fits(const Body& b) { return b.Wide() <= WIDEST && b.Long() <= (b.rig.gas.empty() ? LONGEST : OWN); }
std::vector<Spot> Lay(const std::vector<Size>& things, double deck) {
    std::vector<Spot> v; double z = -.1;
    for (size_t i = 0; i < things.size(); i++) { const double l = things[i].length; if (!v.empty() && z - l < -deck) continue; v.push_back({ i, z - l / 2 }); z -= l + .15; }
    if (v.size() == 1) v[0].z = std::min(v[0].z, -deck / 2);       // the middle, unless it is so long that it has to begin at the front
    return v;
}
}
