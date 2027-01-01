#include "plant.h"
#include "../base/file.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace work {
static constexpr double PI = 3.14159265358979323846, RAD = PI / 180;
constexpr double TOO_WIDE = 4.5;                                   // m over its tracks: no machine for a trench

// ---- these files use all of TOML, our own reader does not: tables in tables
struct Node {
    enum { NONE, VALUE, LIST, TABLE } kind = NONE; double number = NAN; bool text_ = false; std::string text; std::vector<Node> list; std::vector<std::pair<std::string, Node>> keys;
    const Node& operator[](const char* k) const { static const Node none; for (const auto& p : keys) if (p.first == k) return p.second; return none; }
    Node& Key(const std::string& k) { kind = TABLE; for (auto& p : keys) if (p.first == k) return p.second; keys.emplace_back(k, Node{}); return keys.back().second; }
    explicit operator bool() const { return kind != NONE; }
    double Or(double d) const { return std::isfinite(number) ? number : d; }
    bool On() const { return !text_ && text == "true"; }
    bool Three(double v[3]) const { if (list.size() != 3) return false; for (size_t i = 0; i < 3; i++) if (!std::isfinite(v[i] = list[i].number)) return false; return true; }
    const std::vector<Node>& All() const { static const std::vector<Node> none; return kind == LIST ? list : none; }
    const Node& First() const { static const Node none; return kind == LIST ? list.empty() ? none : list[0] : *this; }      // [[x]] or [x]
};
struct Toml {
    const std::string& s; size_t at = 0; int deep = 0; bool bad = false;
    char C() const { return at < s.size() ? s[at] : '\0'; }
    void Skip(bool lines) {
        for (;; at++) { const char c = C(); if (c == '#') { while (at < s.size() && s[at] != '\n') at++; at--; } else if (c != ' ' && c != '\t' && c != '\r' && !(lines && c == '\n')) return; if (at >= s.size()) return; }
    }
    std::string String() {
        const char q = C(); const bool three = s.compare(at, 3, std::string(3, q)) == 0; at += three ? 3 : 1; std::string o;
        for (; at < s.size(); at++) {
            if (three ? s.compare(at, 3, std::string(3, q)) == 0 : s[at] == q) { at += three ? 3 : 1; return o; }
            if (!three && s[at] == '\n') break;
            if (s[at] == '\\' && q == '"' && at + 1 < s.size()) { const char c = s[++at]; o += c == 'n' ? '\n' : c == 't' ? '\t' : c; } else o += s[at];
        }
        bad = true; return o;
    }
    std::string Word() { if (C() == '"' || C() == '\'') return String(); const size_t a = at; while (isalnum((unsigned char)C()) || C() == '_' || C() == '-') at++; if (a == at) bad = true; return s.substr(a, at - a); }
    std::vector<std::string> Path() { std::vector<std::string> v; do { Skip(false); v.push_back(Word()); Skip(false); } while (!bad && C() == '.' && ++at); return v; }
    Node Value() {
        Node n; const char c = C();
        if (++deep > 30) { bad = true; return n; }
        if (c == '"' || c == '\'') { n.kind = Node::VALUE; n.text_ = true; n.text = String(); }
        else if (c == '[') { n.kind = Node::LIST; for (at++, Skip(true); !bad && C() != ']'; Skip(true)) { n.list.push_back(Value()); Skip(true); if (C() == ',') at++; else if (C() != ']') bad = true; } at++; }
        else if (c == '{') { n.kind = Node::TABLE; for (at++, Skip(true); !bad && C() != '}'; Skip(true)) { Pair(n); Skip(true); if (C() == ',') at++; else if (C() != '}') bad = true; } at++; }
        else {
            n.kind = Node::VALUE; while (at < s.size() && !strchr(",]}#\n\r \t", s[at])) n.text += s[at++];
            std::string d = n.text; d.erase(std::remove(d.begin(), d.end(), '_'), d.end()); char* e = nullptr; const double v = strtod(d.c_str(), &e); if (d.empty()) bad = true; else if (!*e && std::isfinite(v)) n.number = v;
        }
        deep--; return n;
    }
    void Pair(Node& in) { const auto p = Path(); Skip(false); if (bad || C() != '=') { bad = true; return; } at++; Skip(false); Node* n = &in; for (const std::string& k : p) n = &n->Key(k); *n = Value(); }
    bool Read(Node* top) {
        top->kind = Node::TABLE; Node* in = top;
        for (Skip(true); at < s.size() && !bad; Skip(true)) {
            if (C() != '[') { Pair(*in); Skip(false); if (C() && C() != '\n') bad = true; continue; }
            const bool many = s.compare(at, 2, "[[") == 0; at += many ? 2 : 1; const auto p = Path(); if (bad || C() != ']') return false; at += many ? 2 : 1;
            in = top;
            for (size_t i = 0; i < p.size(); i++) {
                in = &in->Key(p[i]);
                if (many && i + 1 == p.size()) { if (in->kind == Node::NONE) in->kind = Node::LIST; if (in->kind != Node::LIST) return false; in->list.emplace_back(); in = &in->list.back(); in->kind = Node::TABLE; }
                else if (in->kind == Node::LIST) { if (in->list.empty()) return false; in = &in->list.back(); }
            }
        }
        return !bad;
    }
};
static bool Parse(const std::string& text, Node* out) { if (text.size() > (8u << 20)) return false; const size_t from = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; Toml t{ text, from }; return t.Read(out); }


// ---- words
static std::vector<std::string> Words(const std::string& s) { std::vector<std::string> v(1); for (const char c : s) if (isalnum((unsigned char)c)) v.back() += (char)tolower((unsigned char)c); else if (!v.back().empty()) v.emplace_back(); return v; }
static bool Says(const std::string& s, std::initializer_list<const char*> any) { for (const std::string& w : Words(s)) for (const char* a : any) if (w == a) return true; return false; }

// ---- the file as a whole
struct Joint { std::string name, parent, child, kind; double at[3] = {}, axis[3] = {}, lo = 0, hi = 0, start = 0; bool turns = false; const Node* axes = nullptr; };
struct Ram { std::string joint, axis; Grip ask; };
struct File {
    Node top; std::vector<Joint> joints; std::vector<Ram> rams; std::string base;
    const Node* Control(const std::string& n) const { const auto& all = top["control"].All(); for (size_t i = 0; i < all.size() && i < 32; i++) if (all[i]["name"].text == n) return &all[i]; return nullptr; }      // the game has a place for so many
    Grip Ref(const Node& n) const {                                // "lever.value" or "-lever.value", and a control of that name
        std::string s = n.text; Grip g; double sign = 1; if (!n.text_) return g; if (!s.empty() && s[0] == '-') { sign = -1; s.erase(0, 1); }
        if (s.size() < 7 || s.compare(s.size() - 6, 6, ".value")) return g; s.resize(s.size() - 6);
        if (const Node* c = Control(s); c && (*c)["kind"].text != "select") { g.name = s; g.sign = sign; } return g;
    }
    const Joint* Under(const std::string& body) const { for (const Joint& j : joints) if (j.child == body) return &j; return nullptr; }
    std::vector<const Joint*> Chain(const std::string& body) const {      // from the undercarriage out to it. Empty: it does not hang on that
        std::vector<const Joint*> v; std::string b = body;
        while (b != base) { const Joint* j = Under(b); if (!j || v.size() > 40) return {}; v.insert(v.begin(), j); b = j->parent; }
        return v;
    }
    Grip Asks(const std::string& joint, const std::string& axis = "") const { for (const Ram& r : rams) if (r.joint == joint && r.axis == axis && r.ask) return r.ask; return {}; }
};
static bool Open(const std::string& text, File* f) {
    if (!Parse(text, &f->top) || f->top["body"].All().empty()) return false;
    f->base = f->top["body"].list[0]["name"].text;
    for (const Node& n : f->top["joint"].All()) {
        Joint j; j.name = n["name"].text; j.parent = n["parent"].text; j.child = n["child"].text; j.kind = n["kind"].text; j.turns = n["turns"].On(); j.lo = n["min_deg"].Or(0); j.hi = n["max_deg"].Or(0); j.start = n["start_deg"].Or(0);
        if (!n["at"].Three(j.at)) continue;
        if (n["axis"].Three(j.axis)) { const double l = std::sqrt(j.axis[0] * j.axis[0] + j.axis[1] * j.axis[1] + j.axis[2] * j.axis[2]); if (!(l > .5)) continue; for (double& v : j.axis) v /= l; }
        if (n["axes"]) j.axes = &n["axes"];
        f->joints.push_back(j);
    }
    for (const Node& n : f->top["ram"].All()) { Ram r; r.joint = n["joint"].text; r.ask = f->Ref(n["ask"]); if (const size_t d = r.joint.find('.'); d != std::string::npos) { r.axis = r.joint.substr(d + 1); r.joint.resize(d); } f->rams.push_back(r); }
    return true;
}
static const Node* BodyOf(const File& f, const std::string& name) { for (const Node& b : f.top["body"].All()) if (b["name"].text == name) return &b; return nullptr; }
template <class F> static void Points(const Node& body, F f) {     // the ends of its shapes: x, y, z
    for (const Node& s : body["shape"].All()) {
        double at[3] = {}, b[3]; s["at"].Three(at);
        if (s["box"].Three(b)) for (const double x : { -1., 1. }) for (const double y : { -1., 1. }) for (const double z : { -1., 1. }) f(at[0] + x * b[0], at[1] + y * b[1], at[2] + z * b[2]);
        for (const Node& q : s["profile"].All()) if (q.list.size() == 2) for (const double x : { -.5, .5 }) f(at[0] + x * s["width"].Or(0), at[1] + q.list[0].Or(0), at[2] + q.list[1].Or(0));
    }
}

// ---- the undercarriage
static void Undercarriage(const File& f, Plant* p) {
    const Node &t = f.top["track_pair"].First(), &d = f.top["hydrostatic_drive"].First();
    const double x = std::fabs(t["x"].Or(0)), w = t["width"].Or(0), n = t["stations"].Or(0), by = t["spacing"].Or(0), r = t["radius"].Or(0), z = t["z"].Or(0);
    if (!t || !(x > .2 && x < 10 && w > .05 && w < 5 && n >= 2 && n < 40 && by > .05 && by < 5)) { p->no_drive = "it does not go on tracks"; return; }
    if (const std::string on = t["body"].text; !on.empty() && on != f.base) { p->no_drive = "its tracks are not on the part it stands on"; return; }
    p->tracks = true; p->half = x + w / 2; p->reach = (n - 1) * by / 2 + r; p->front = p->reach + z; p->back = p->reach - z;
    p->fast = std::clamp(d["top_speed"].Or(2) * .6, .5, 2.2);
    for (const Node& b : f.top["body"].All()) {
        const auto chain = f.Chain(b["name"].text); if ((chain.empty() && b["name"].text != f.base) || std::any_of(chain.begin(), chain.end(), [](const Joint* j) { return j->turns || (std::fabs(j->axis[1]) > .9 && j->hi - j->lo > 180); })) continue;
        Points(b, [&](double px, double, double pz) { if (std::fabs(px) < 6 && std::fabs(pz) < 12) { p->front = std::max(p->front, pz); p->back = std::max(p->back, -pz); } });
    }
    // the levers. Ends are what the player reads: [what - does, what + does]
    const auto ends = [&](const Node& c, std::initializer_list<const char*> minus, std::initializer_list<const char*> plus) {
        const auto& e = c["ends"].All(); if (e.size() != 2) return 0.;
        return Says(e[0].text, minus) && Says(e[1].text, plus) ? 1. : Says(e[0].text, plus) && Says(e[1].text, minus) ? -1. : 0.;
    };
    const auto ahead = [&](const Node& c) { return ends(c, { "reverse", "back", "backward" }, { "forward", "ahead" }); };
    const auto round = [&](const Node& c) { return ends(c, { "right" }, { "left" }); };
    const auto with = [&](Grip g, double said) { if (said) g.sign = said; return g; };      // what the lever says of itself counts, else the file's own sign
    p->brake = f.Ref(d["brake"]);
    const std::string l = d["left"].text, rr = d["right"].text; const size_t dot = l.find('.');
    if (const Grip a = f.Ref(d["left"]), b = f.Ref(d["right"]); a && b) { p->left = with(a, ahead(*f.Control(a.name))); p->right = with(b, ahead(*f.Control(b.name))); return; }
    if (dot != std::string::npos && l.substr(dot) == ".left" && rr == l.substr(0, dot) + ".right") for (const Node& n2 : f.top["filter"].All()) if (n2["name"].text == l.substr(0, dot)) {
        if (const Grip a = f.Ref(n2["throttle"]), b = f.Ref(n2["steer"]); a && b) { p->gas = with(a, ahead(*f.Control(a.name))); p->steer = with(b, round(*f.Control(b.name))); if (!round(*f.Control(b.name))) p->steer.sign *= -1; return; }
    }
    // a script stands between: then by what the levers say of themselves, without those that move a ram
    std::vector<Grip> go, turn, side[2];
    for (const Node& c : f.top["control"].All()) {
        const std::string &name = c["name"].text, all = name + " " + c["label"].text; if (c["kind"].text != "axis" || !f.Control(name) || std::any_of(f.rams.begin(), f.rams.end(), [&](const Ram& q) { return q.ask.name == name; })) continue;
        const bool sl = Says(all, { "left" }), sr = Says(all, { "right" });
        if (const double s = ahead(c)) { if (sl != sr) side[sr].push_back({ name, s }); else go.push_back({ name, s }); }
        else if (const double q = round(c)) turn.push_back({ name, q });
    }
    if (go.size() == 1 && turn.size() == 1) { p->gas = go[0]; p->steer = turn[0]; }
    else if (side[0].size() == 1 && side[1].size() == 1) { p->left = side[0][0]; p->right = side[1][0]; }
    else p->no_drive = "its file does not tell which of its controls drive it";
}

// ---- a blade
static void Blade(const File& f, Plant* p) {
    const Node* hold = nullptr; for (const Node& h : f.top["grade_hold"].All()) if (h["edge"].kind == Node::TABLE) hold = &h;
    if (!hold) return;
    const auto no = [&](const char* why) { p->no_blade = why; };
    if (!p->tracks) return no("it steers with wheels, and the work goes by turning on the spot");
    if (!p->Drives()) return no(p->no_drive.c_str());
    const std::string body = (*hold)["edge"]["body"].text; const Node* b = BodyOf(f, body); const auto chain = f.Chain(body); p->wide = (*hold)["edge"]["width"].Or(0);
    if (!b || chain.empty() || !(p->wide > 1 && p->wide < 12)) return no("its file does not tell how its blade hangs on it");
    double z = 0; bool any = false; Points(*b, [&](double, double, double pz) { z = any ? std::max(z, pz) : pz; any = true; });
    if (!any) { double o[3]; if (!(*b)["origin"].Three(o)) return no("its file does not tell where its blade is"); z = o[2]; }
    if (!(z > p->reach * .5)) return no("its blade is not before its tracks");
    double far_ = 0;
    const auto take = [&](const double a[3], const Joint& j, const Grip& g) {
        if (!g) return;
        if (std::fabs(a[1]) > .9) p->angle = g;
        else if (std::fabs(a[2]) > .9) p->tilt = g;
        else if (std::fabs(a[0]) > .9) { Grip s = g; s.sign *= a[0] < 0 ? 1 : -1; const double d = z - j.at[2]; if (d > far_) { if (p->lift) p->pitch = p->lift; p->lift = s; far_ = d; } else p->pitch = s; }      // round an axis to the right the front goes up
    };
    for (const Joint* j : chain) {
        if (j->axes) { for (const Node& a : j->axes->All()) if (double v[3]; a["axis"].Three(v)) take(v, *j, f.Asks(j->name, a["name"].text)); }
        else if (j->kind == "hinge") take(j->axis, *j, f.Asks(j->name));
    }
    if (!p->lift || far_ < .8) return no("its file does not tell which control lifts its blade");
    p->front = std::max(p->front, z); p->blade = true;
}

// ---- an arm
static void Arm_(const File& f, Plant* p) {
    std::string tool = f.top["coupler"].First()["body"].text; if (tool.empty()) tool = f.top["bracket"].First()["body"].text;
    const auto vertical = [](const Joint* j) { return j->kind == "hinge" && std::fabs(j->axis[1]) > .97; };
    const auto across = [](const Joint* j) { return j->kind == "hinge" && std::fabs(j->axis[0]) > .97; };
    if (tool.empty()) { size_t most = 3; for (const Node& b : f.top["body"].All()) if (const auto c = f.Chain(b["name"].text); c.size() > most && vertical(c[0]) && std::all_of(c.begin() + 1, c.end(), [&](const Joint* j) { return across(j) && f.Asks(j->name); })) { most = c.size(); tool = b["name"].text; } }
    auto chain = f.Chain(tool); if (tool.empty() || chain.size() < 4 || !vertical(chain[0])) return;      // nothing that turns round with an arm on it
    const auto no = [&](const std::string& why) { p->no_arm = why; };
    if (p->tracks && p->half * 2 > TOO_WIDE) return no("it is far too big to dig a trench with");
    if (!p->tracks) return no("it goes on wheels, and the work goes by turning on the spot");
    if (!p->Drives()) return no(p->no_drive);
    std::erase_if(chain, [](const Joint* j) { return j->kind == "hinge" && !j->turns && j->hi - j->lo < 1.5; });      // a catch, no joint
    std::vector<const Joint*> arm, foot;
    for (const Joint* j : chain) {
        if (j == chain[0]) continue;
        if (arm.empty() && vertical(j)) { foot.push_back(j); continue; }      // the whole arm can swing a little to one side: it stays as it is
        if (!across(j)) return no("there is a joint between its arm and its bucket that turns to the side, like a tiltrotator");
        arm.push_back(j);
    }
    if (arm.size() != 3) return no("its arm has " + std::to_string(arm.size()) + " joints, and they work with three");
    const Joint* all[4] = { chain[0], arm[0], arm[1], arm[2] };
    for (int k = 0; k < 4; k++) { p->hinge[k] = all[k]->name; p->move[k] = f.Asks(all[k]->name); if (!p->move[k]) return no("its file does not tell which control moves its " + all[k]->name); }
    if (!std::any_of(f.top["grade_hold"].All().begin(), f.top["grade_hold"].All().end(), [](const Node& h) { return h["edge"].text == "pinned"; })) return no("its file does not tell where the edge of its bucket is");
    // as it is drawn, with every hinge at 0: which way the arm goes out, and how steep each piece and the bucket are
    const double *h1 = arm[0]->at, *h2 = arm[1]->at, *h3 = arm[2]->at, out = h2[2] - h1[2] >= 0 ? 1 : -1;
    const auto steep = [&](const double* a, const double* b) { return std::atan2(b[1] - a[1], (b[2] - a[2]) * out); };
    p->boom = std::hypot(h2[1] - h1[1], h2[2] - h1[2]); p->stick = std::hypot(h3[1] - h2[1], h3[2] - h2[2]);
    if (!(p->boom > .6 && p->boom < 9 && p->stick > .35 && p->stick < 6)) return no("the lengths of its arm make no sense");
    const double e[3] = { steep(h1, h2), steep(h2, h3), out > 0 ? 0 : PI };
    double s[3]; for (int k = 0; k < 3; k++) s[k] = -arm[(size_t)k]->axis[0] * out > 0 ? 1 : -1;      // + of the hinge raises what hangs on it
    const double zero[3] = { e[0], e[0] - e[1], e[1] - e[2] }, way[3] = { s[0], -s[1], -s[2] };      // boom + is up, stick and bucket + are in
    for (int k = 0; k < 3; k++) {
        const double a = zero[k] + way[k] * arm[(size_t)k]->lo * RAD, b = zero[k] + way[k] * arm[(size_t)k]->hi * RAD; p->lo[k] = std::min(a, b); p->hi[k] = std::max(a, b); p->move[k + 1].sign *= way[k];
        if (!(p->hi[k] - p->lo[k] > .3 && p->hi[k] - p->lo[k] < 6)) return no("its file does not tell how far its " + arm[(size_t)k]->name + " goes");
    }
    if (!(p->hi[0] < 1.5 && p->lo[0] > -1.5)) return no("its boom goes up past straight");
    p->move[0].sign *= chain[0]->axis[1] > 0 ? 1 : -1;
    double x = h1[0], z = h1[2];                                   // where the boom begins, with the arm the way it stands at first
    for (size_t k = foot.size(); k--;) { const double a = foot[k]->start * RAD * foot[k]->axis[1], dx = x - foot[k]->at[0], dz = z - foot[k]->at[2]; x = foot[k]->at[0] + dx * std::cos(a) + dz * std::sin(a); z = foot[k]->at[2] + dz * std::cos(a) - dx * std::sin(a); }
    p->ahead = z - chain[0]->at[2];
    for (const Node& b : f.top["body"].All()) if (const auto c = f.Chain(b["name"].text); !c.empty() && c[0] == chain[0] && std::find(c.begin(), c.end(), arm[0]) == c.end() && c.size() < 2) Points(b, [&](double px, double, double pz) { p->round = std::max(p->round, std::hypot(px - chain[0]->at[0], pz - chain[0]->at[2])); });
    p->round = std::clamp(p->round, p->half, 5.); p->arm = true;
}

bool ReadPlant(const std::string& text, Plant* out, std::string* why) {
    File f; *out = {};
    if (!Open(text, &f)) { *why = "its file cannot be read"; return false; }
    out->title = f.top["name"].text; if (const size_t cut = out->title.find(" - "); cut != std::string::npos && cut > 2) out->title.resize(cut);
    if (f.top["control"].All().empty() || !f.top["engine"]) { *why = "it does not go by itself"; return false; }
    Undercarriage(f, out); Blade(f, out); Arm_(f, out);
    for (const Node& c : f.top["control"].All()) if (c["kind"].text == "press" && f.Control(c["name"].text)) if (const std::string all = c["name"].text + " " + c["label"].text; (Says(all, { "safety" }) || Says(all, { "hydraulic", "hydraulics" })) && Says(all, { "lock", "lever", "safety" })) out->unlock = c["name"].text;
    return true;
}
std::shared_ptr<const Plant> FindPlant(const std::vector<std::string>& files, const std::string& item, std::string* said) {
    for (const std::string& f : files) {
        std::string text, why; auto p = std::make_shared<Plant>();
        if (!base::ReadFile(f, &text) || !ReadPlant(text, p.get(), &why)) continue;
        *said = p->Drives() ? item + ": workers can drive it" + (p->blade ? ", grade with it" : "") + (p->arm ? ", dig trenches with it" : "") : "";
        if (!p->no_blade.empty()) *said += (said->empty() ? item + ": no" : ", no") + " grading with it, " + p->no_blade;
        if (!p->no_arm.empty()) *said += (said->empty() ? item + ": no" : ", no") + " trenches with it, " + p->no_arm;      // a truck that is driven another way says nothing here
        return p;
    }
    return nullptr;
}
Rig Plant::AsRig(const std::string& item) const {
    Rig r; r.item = item; r.title = title.empty() ? item : title; if (title.empty()) std::replace(r.title.begin(), r.title.end(), '_', ' ');
    r.gas = gas ? gas.Said() : left.Said(); r.steer = gas ? steer.Said() : right.Said(); r.sides = !gas; r.brake = brake.Said(); r.tracks = true;
    r.truck.half = blade ? std::max(half, wide / 2) : half; r.truck.nose = arm ? std::max(front, ahead + .75 * (boom + stick)) : front + .2; r.truck.tail = std::max({ back, reach, round }) + .2;
    r.truck.turn = std::clamp(r.truck.half * 2.9, 2., 11.); r.truck.fast = fast; r.truck.climb = .3; r.truck.lean = .18;
    return r;
}

// ---- the arm as it is now
std::string Stance(const Plant& p, const HingesNow& h, ArmNow* o) {
    static const std::string OFF = "its arm is not as its file says";
    const auto on = [](const double* d, const double* v) { return d[0] * v[0] + d[1] * v[1] + d[2] * v[2]; };
    double d1[3], d2[3], o1[3]; for (int k = 0; k < 3; k++) { d1[k] = h.at[2][k] - h.at[1][k]; d2[k] = h.at[3][k] - h.at[2][k]; o1[k] = h.at[1][k] - h.at[0][k]; if (!std::isfinite(d1[k] + d2[k] + o1[k] + h.teeth[k] + h.bucket[k])) return OFF; }
    const double l = on(d1, h.left), f = on(d1, h.ahead); if (!(std::hypot(l, f) > .03)) return OFF;
    const double turn = std::atan2(l, f), sn = std::sin(turn), cs = std::cos(turn); double q[3], side[3]; for (int k = 0; k < 3; k++) { q[k] = h.left[k] * sn + h.ahead[k] * cs; side[k] = h.left[k] * cs - h.ahead[k] * sn; }
    const double boom = std::hypot(on(d1, q), on(d1, h.up)), stick = std::hypot(on(d2, q), on(d2, h.up));
    if (std::fabs(boom - p.boom) > .05 + .03 * p.boom || std::fabs(stick - p.stick) > .05 + .03 * p.stick || std::fabs(on(d2, side)) > .15) return OFF;
    const double e1 = std::atan2(on(d1, h.up), on(d1, q)), e2 = std::atan2(on(d2, h.up), on(d2, q)), e3 = std::atan2(on(h.bucket, h.up), on(h.bucket, q));
    *o = {}; double v[3] = { e1, e1 - e2, e2 - e3 };
    for (int k = 0; k < 3; k++) { const double mid = (p.lo[k] + p.hi[k]) / 2; v[k] = mid + std::remainder(v[k] - mid, 2 * PI); o->arm.lo[k] = p.lo[k]; o->arm.hi[k] = p.hi[k]; if (v[k] < p.lo[k] - .3 || v[k] > p.hi[k] + .3) return OFF; }
    o->at = { turn, v[0], v[1], v[2] }; o->x = h.at[0][0]; o->y = h.at[0][1]; o->z = h.at[0][2];
    o->arm.left = on(o1, side); o->arm.high = on(o1, h.up); o->arm.ahead = on(o1, q); o->arm.boom = boom; o->arm.stick = stick; o->arm.width = h.width;
    for (int k = 0; k < 3; k++) { o->left[k] = h.left[k]; o->up[k] = h.up[k]; o->ahead[k] = h.ahead[k]; o->teeth[k] = h.teeth[k]; }
    return "";
}

Latch::Do Latch::Step(double dt, bool asks, const std::vector<double>& places) {
    if (rest > 0) { rest -= dt; from = places; asked = 0; return REST; }
    double far_ = 0; if (from.size() == places.size()) for (size_t i = 0; i < places.size(); i++) far_ = std::max(far_, std::fabs(places[i] - from[i])); else from = places;
    if (far_ > .03) { went = true; tries = 0; asked = 0; from = places; return GO; }
    asked = asks ? asked + dt : std::max(0., asked - dt); if (asked <= 0) from = places;
    if (asked < (went ? 4 : 1.5) || tries >= 8) return GO;
    tries++; asked = 0; rest = 1.3; return PRESS;
}
}
