#include "semi.h"
#include <algorithm>
#include <cmath>

namespace work {
// The pieces of a file under [name] or [[name]], without their comments
static std::vector<std::string> Pieces(const std::string& text, const std::string& name) {
    std::vector<std::string> v; bool in = false;
    for (size_t i = 0; i < text.size();) {
        const size_t e = std::min(text.find('\n', i), text.size()); std::string line = text.substr(i, e - i); i = e + 1;
        bool quoted = false;
        for (size_t k = 0; k < line.size(); k++) { if (line[k] == '"') quoted = !quoted; else if ((line[k] == '#' && !quoted) || line[k] == '\r') { line.resize(k); break; } }
        if (!line.empty() && line[0] == '[') { const size_t a = line.find_first_not_of('['), z = line.find(']'); in = z != std::string::npos && a < z && line.substr(a, z - a) == name; if (in) v.emplace_back(); continue; }
        if (in) v.back() += line + "\n";
    }
    return v;
}
static std::string Value(const std::string& piece, const std::string& key) {      // what stands after "key =" at the start of a line, with all of its brackets
    for (size_t i = 0; i < piece.size();) {
        const size_t e = std::min(piece.find('\n', i), piece.size()), a = piece.find_first_not_of(" \t", i);
        if (a < e && piece.compare(a, key.size(), key) == 0) if (size_t k = piece.find_first_not_of(" \t", a + key.size()); k < e && piece[k] == '=') {
            int deep = 0; size_t end = ++k;
            for (; end < piece.size(); end++) { const char c = piece[end]; if (c == '[' || c == '{') deep++; else if (c == ']' || c == '}') deep--; else if (c == '\n' && deep <= 0) break; }
            const size_t from = piece.find_first_not_of(" \t", k); return from < end ? piece.substr(from, end - from) : "";
        }
        i = e + 1;
    }
    return "";
}
static std::string Word(const std::string& piece, const std::string& key) { const std::string v = Value(piece, key); const size_t a = v.find('"'), z = a == std::string::npos ? a : v.find('"', a + 1); return z == std::string::npos ? "" : v.substr(a + 1, z - a - 1); }
static std::vector<std::string> Words(const std::string& piece, const std::string& key) { std::vector<std::string> out; const std::string v = Value(piece, key); for (size_t a = v.find('"'); a != std::string::npos;) { const size_t z = v.find('"', a + 1); if (z == std::string::npos) break; out.push_back(v.substr(a + 1, z - a - 1)); a = v.find('"', z + 1); } return out; }
static std::vector<double> Row(const std::string& v) { std::vector<double> out; for (size_t i = 0; i < v.size();) { if (std::string("+-.0123456789").find(v[i]) == std::string::npos) { i++; continue; } char* end = nullptr; const double d = std::strtod(v.c_str() + i, &end); if (end == v.c_str() + i) { i++; continue; } out.push_back(d); i = (size_t)(end - v.c_str()); } return out; }
static double Num(const std::string& piece, const std::string& key, double otherwise) { const auto r = Row(Value(piece, key)); return r.size() == 1 && std::isfinite(r[0]) ? r[0] : otherwise; }
static bool Three(const std::string& piece, const std::string& key, double out[3]) { const auto r = Row(Value(piece, key)); if (r.size() != 3) return false; for (int k = 0; k < 3; k++) if (!(std::fabs(r[(size_t)k]) < 100)) return false; std::copy(r.begin(), r.end(), out); return true; }

struct Block { double half[3], at[3]; bool turned; };
static std::vector<Block> Blocks(const std::string& body) {        // the boxes a body is made of: { box = [half sizes], at = [its middle] }
    std::vector<Block> v; const std::string s = Value(body, "shape");
    for (size_t i = s.find('{'); i != std::string::npos; i = s.find('{', i + 1)) {
        const size_t e = s.find('}', i); if (e == std::string::npos) break;
        std::string one = s.substr(i + 1, e - i - 1); int deep = 0; for (char& c : one) { if (c == '[') deep++; else if (c == ']') deep--; else if (c == ',' && !deep) c = '\n'; }
        Block b{}; if (!Three(one, "box", b.half)) continue;
        Three(one, "at", b.at); for (const double d : Row(Value(one, "rot_deg"))) b.turned = b.turned || std::fabs(d) > 1;
        v.push_back(b);
    }
    return v;
}
static void Reach(const std::string& text, const Body& size, double* from, double* to) {
    double a = 1e9, z = -1e9;
    for (const std::string& b : Pieces(text, "body")) for (const Block& k : Blocks(b)) { a = std::min(a, k.at[2] - k.half[2]); z = std::max(z, k.at[2] + k.half[2]); }
    if (a > z) { a = size.lo[2]; z = size.hi[2]; }
    *from = a; *to = z;
}
struct Axles { double front = -1e9, back = 1e9, rear = 0, middle = 0, low = 1e9; int n = 0; };
static Axles Under(const std::string& text) {
    Axles a; const auto wheels = Pieces(text, "wheels"), all = Pieces(text, "axle"); const double r = wheels.empty() ? .5 : Num(wheels[0], "radius", .5);
    for (const std::string& p : all) { const double z = Num(p, "z", 0); a.front = std::max(a.front, z); a.back = std::min(a.back, z); a.low = std::min(a.low, Num(p, "y", r) - Num(p, "radius", r)); }
    double sum = 0; for (const std::string& p : all) if (const double z = Num(p, "z", 0); z < (a.front + a.back) / 2 + .01 || a.front - a.back < .8) { sum += z; a.n++; }
    a.rear = a.n ? sum / a.n : 0; a.middle = all.empty() ? 0 : (a.front + a.back) / 2; if (a.low > 1e8) a.low = 0;
    return a;
}
std::vector<std::pair<std::string, std::string>> Items(const std::string& text) { std::vector<std::pair<std::string, std::string>> v; for (const std::string& p : Pieces(text, "item")) if (auto id = Word(p, "id"), file = Word(p, "file"); !id.empty() && !file.empty()) v.push_back({ id, file }); return v; }
bool MayBe(const std::string& text) { return !Pieces(text, "tow_eye").empty() || (!Pieces(text, "hitch").empty() && !Pieces(text, "road_drive").empty()); }

bool ReadPuller(const std::string& text, const std::string& item, const Body& size, const Wish* wish, Puller* out, std::string* why) {
    why->clear(); if (wish && !wish->use) return false;
    const auto hitches = Pieces(text, "hitch"), drives = Pieces(text, "road_drive"); if (hitches.empty() || drives.empty()) return false;
    Puller p; p.item = item; p.rank = wish ? wish->rank : 0;
    std::vector<std::pair<std::string, std::string>> has;          // its controls: the name, and the piece
    for (const std::string& c : Pieces(text, "control")) has.push_back({ Word(c, "name"), c });
    const auto known = [&](std::string s) { if (const size_t dot = s.find(".value"); dot != std::string::npos && dot + 6 == s.size()) s.resize(dot); return std::any_of(has.begin(), has.end(), [&](const auto& h) { return h.first == s; }) ? s : std::string(); };
    bool any = false;
    for (const std::string& h : hitches) if (auto takes = Words(h, "takes"); !takes.empty() && Three(h, "at", p.pin)) { p.takes = std::move(takes); p.couple = known(Word(h, "couple")); any = true; break; }
    if (!any) return false;                                        // it pulls something, and does not say what
    Rig& r = p.rig; r = size.rig; r.item = item; r.title = "Semi truck";
    // where a script stands between the pedals and the drive, the pedals are still there: the keys everybody drives with find them
    const auto by = [&](const char* kind, const char* key) { for (const auto& [n, c] : has) if (!n.empty() && Word(c, "kind") == kind && Word(c, "key") == key) return n; return std::string(); };
    if (r.gas.empty() || r.steer.empty()) { r.gas = by("axis", "W / S"); r.steer = by("axis", "A / D"); }
    if (r.brake.empty()) r.brake = by("hold", "Space");
    if (wish) { if (!wish->gas.empty()) r.gas = wish->gas; if (!wish->steer.empty()) r.steer = wish->steer; if (!wish->brake.empty()) r.brake = wish->brake; if (!wish->couple.empty()) p.couple = wish->couple; }
    if (r.gas.empty() || r.steer.empty()) { *why = "its gas and steering are not among its controls"; return false; }
    if (p.couple.empty()) { *why = "the control that takes a trailer was not found"; return false; }
    const Axles a = Under(text); if (a.front - a.back < 1.5) { *why = "its axles were not found"; return false; }
    p.rear = a.rear; p.low = a.low; Reach(text, size, &p.from, &p.to);
    road::Truck& t = r.truck; const double lock = std::clamp(Num(drives[0], "steer_max_deg", 32), 15., 50.) * 3.14159265 / 180;
    t.half = std::clamp(std::min(size.Wide(), 3.6) / 2, .9, 1.8); t.nose = std::clamp(size.hi[2] - a.rear, 1., 20.); t.tail = std::clamp(a.rear - size.lo[2], .5, 12.);
    t.turn = std::clamp(((a.front - a.rear) / std::tan(lock) + 1.2) * 1.1, 8., 25.); t.fast = 20 / 3.6; t.climb = .16; t.lean = .11;
    *out = std::move(p); return true;
}
bool ReadLowboy(const std::string& text, const std::string& item, const Body& size, const Wish* wish, Lowboy* out, std::string* why) {
    why->clear(); if (wish && !wish->use) return false;
    const auto eyes = Pieces(text, "tow_eye"), bodies = Pieces(text, "body"); if (eyes.empty() || bodies.empty()) return false;
    Lowboy l; l.item = item; l.like = Word(eyes[0], "like"); l.reach = std::clamp(Num(eyes[0], "reach_y", .5), .05, 2.);
    if (l.like.empty() || !Three(eyes[0], "eye", l.eye) || l.eye[2] < 3) return false;
    if (!Pieces(text, "container").empty()) return false;          // a tipping trailer
    const auto decks = Pieces(text, "deck"); const bool told = wish && wish->deck[0] > 0;
    if (decks.empty() && !told && Pieces(text, "recovery").size() < 6) return false;      // no deck, and nothing to tie a machine down to: it carries something else
    const std::string on = decks.empty() ? "" : Word(decks[0], "body"); const std::string* body = &bodies[0];
    for (const std::string& b : bodies) if (!on.empty() && Word(b, "name") == on) body = &b;
    double best = 0;                                               // the largest flat piece of it
    for (const Block& b : Blocks(*body)) if (!b.turned && b.half[1] <= .3 && b.half[0] * b.half[2] > best) { best = b.half[0] * b.half[2]; l.wide = b.half[0] * 2; l.length = b.half[2] * 2; l.top = b.at[1] + b.half[1]; l.middle = b.at[2]; }
    if (told) { l.wide = wish->deck[0]; l.length = wish->deck[1]; l.top = wish->deck[2]; l.middle = wish->at; }
    if (l.wide < 1.8 || l.length < 4) { if (!decks.empty() || told) *why = "its deck was not found"; return false; }
    if (l.top > 2) return false;                                   // no lowboy
    const Axles a = Under(text); l.low = a.low; l.rear = a.middle; Reach(text, size, &l.from, &l.to);
    l.half = std::clamp(size.Wide() / 2, .9, 2.5); l.nose = std::clamp(size.hi[2] - l.rear, 3., 25.); l.tail = std::clamp(l.rear - size.lo[2], 1., 15.);
    if (wish) { l.rank = wish->rank; if (wish->tons > 0) l.tons = wish->tons; }
    *out = std::move(l); return true;
}
bool Heavy(const Body& b, double tons) { return tons >= 8 || b.Long() > 5.5 || !Fits(b); }
bool Goes(const Puller& p, const Lowboy& l) { return std::find(p.takes.begin(), p.takes.end(), l.like) != p.takes.end() && std::fabs((p.pin[1] - p.low) - (l.eye[1] - l.low)) <= l.reach; }

void Semis::Read(const base::Data& d, const std::string& from, std::vector<std::string>* wrong) {
    for (const char* kind : { "tractor", "trailer" }) for (const base::Table* t : d.All(kind)) {
        Wish w; w.item = t->Text("item"); w.rank = t->Number("rank", 0); w.use = t->Flag("use", true);
        const auto bad = [&](const std::string& what) { wrong->push_back(from + ": " + kind + " \"" + w.item + "\": " + what); };
        if (w.item.empty()) { bad("it has no item"); continue; }
        w.gas = t->Text("gas"); w.steer = t->Text("steer"); w.brake = t->Text("brake"); w.couple = t->Text("couple"); w.tons = std::clamp(t->Number("tons", 0), 0., 500.);
        if (w.gas.empty() != w.steer.empty()) { bad("gas and steer go together: the names of its controls"); continue; }
        if (t->Find("deck")) {
            const auto k = t->Numbers("deck"); w.at = t->Number("deck_at", 0);
            if (k.size() != 3 || !(k[0] >= 1.8 && k[0] <= 8 && k[1] >= 4 && k[1] <= 25 && k[2] > 0 && k[2] <= 2 && std::fabs(w.at) < 20)) { bad("deck is its width, its length and its height over the ground, in meters"); continue; }
            std::copy(k.begin(), k.end(), w.deck);
        }
        const auto i = std::find_if(wishes.begin(), wishes.end(), [&](const Wish& o) { return o.item == w.item; }); if (i == wishes.end()) wishes.push_back(w); else *i = w;
    }
}
const Wish* Semis::Of(const std::string& item) const { for (const Wish& w : wishes) if (w.item == item) return &w; return nullptr; }
void Semis::Add(const std::string& text, const std::string& item, const Body& size, std::string* said) {
    said->clear(); char s[200]; std::string why; const Wish* w = Of(item);
    if (Puller p; ReadPuller(text, item, size, w, &p, &why)) { std::erase_if(trucks, [&](const Puller& o) { return o.item == item; }); trucks.push_back(p); snprintf(s, sizeof s, " pulls trailers: gas \"%s\", steering \"%s\", turns in %.1f m", p.rig.gas.c_str(), p.rig.steer.c_str(), p.rig.truck.turn); *said = item + s; return; }
    if (!why.empty()) { *said = item + " pulls no lowboy: " + why; return; }
    if (Lowboy l; ReadLowboy(text, item, size, w, &l, &why)) { std::erase_if(trailers, [&](const Lowboy& o) { return o.item == item; }); trailers.push_back(l); snprintf(s, sizeof s, " is a lowboy: deck %.1f x %.1f m, %.2f m up", l.wide, l.length, l.top - l.low); *said = item + s; return; }
    if (!why.empty()) *said = item + " is not used as a lowboy: " + why;
}
void Semis::Pair() {
    pairs.clear();
    for (const Lowboy& l : trailers) for (const Puller& p : trucks) if (Goes(p, l)) {
        Semi s{ p, l, p.rig }; road::Trail& t = s.rig.truck.trail;
        t.pin = p.pin[2] - p.rear; t.arm = l.eye[2] - l.rear; t.half = l.half; t.nose = l.nose; t.tail = l.tail; pairs.push_back(std::move(s));
    }
    std::stable_sort(pairs.begin(), pairs.end(), [](const Semi& a, const Semi& b) { return a.trailer.rank != b.trailer.rank ? a.trailer.rank > b.trailer.rank : a.truck.rank > b.truck.rank; });
}
std::shared_ptr<const Semi> Semis::For(double wide, double length, double tons, const std::vector<std::string>& here) const {
    const auto can = [&](const std::string& item) { return std::find(here.begin(), here.end(), item) != here.end(); };
    for (const Semi& s : pairs) if (wide <= s.trailer.wide + 2 * SIDE && length <= s.trailer.length + PAST && tons <= s.trailer.tons && can(s.truck.item) && can(s.trailer.item)) {
        auto o = std::make_shared<Semi>(s); o->rig.truck.trail.half = std::max(s.trailer.half, wide / 2); return o;
    }
    return nullptr;
}
bool Semis::Driven(const std::string& item, Rig* r) const { for (const Puller& p : trucks) if (p.item == item) { *r = p.rig; r->truck.nose += p.rear; r->truck.tail -= p.rear; return true; } return false; }
bool Semis::Has(const std::string& item) const { return std::any_of(trucks.begin(), trucks.end(), [&](const Puller& p) { return p.item == item; }) || std::any_of(trailers.begin(), trailers.end(), [&](const Lowboy& l) { return l.item == item; }); }
}
