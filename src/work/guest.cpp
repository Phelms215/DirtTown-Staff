#include "guest.h"
#include <algorithm>

namespace work {
static constexpr double PI = road::PI;
static double Toward(double at, double to, double by) { const double d = std::remainder(to - at, 2 * PI); return std::fabs(d) <= by ? to : at + (d > 0 ? by : -by); }
void Figure::Stand(double a, double b, double c, double to) {
    if (!std::isfinite(a) || !std::isfinite(c) || !std::isfinite(to)) return;
    if (!there) { yaw = to; turned = to_turned; raised = up; }
    there = true; x = a; z = c; floats = std::isfinite(b); y = floats ? b : 0; to_yaw = to;
}
void Figure::Hold(const char* mesh, double deg, bool high) { holds = mesh ? mesh : ""; up = high; if (std::isfinite(deg)) to_turned = deg * PI / 180; }
void Figure::Step(double dt) {
    yaw = Toward(yaw, to_yaw, 3 * dt); turned = Toward(turned, to_turned, 5 * dt);
    raised = std::clamp(raised + (up ? 2. : -2.) * dt, 0., 1.);
    grips = std::clamp(grips + (holds.empty() ? -4. : 4.) * dt, 0., 1.);
    const double went = was && there ? std::hypot(x - was_x, z - was_z) : 0; was = there; was_x = x; was_z = z;
    const bool goes = dt > 0 && went > .2 * dt && went < 8 * dt;     // more than that is no step but a new place
    still += dt; if (goes) walked += went;
    walks = std::clamp(walks + (goes ? 5. : -4.) * dt, 0., 1.);
}
void Figure::Pose(double ground, Axes part[PARTS], Axes* held) const {
    const double s = std::sin(yaw), c = std::cos(yaw), foot = floats ? y : ground;
    const auto at = [&](double left, double high, double ahead, double out[3]) { out[0] = x + left * c + ahead * s; out[1] = foot + high; out[2] = z - left * s + ahead * c; };
    const auto swung = [&](double deg, Axes* a) {                  // about the left axis: an arm that hangs comes forward
        const double v = deg * PI / 180, u = std::cos(v), w = std::sin(v);
        a->x[0] = c; a->x[1] = 0; a->x[2] = -s;
        a->y[0] = -w * s; a->y[1] = u; a->y[2] = -w * c;           // its upper end leans back as far as its hand comes forward
        a->z[0] = u * s; a->z[1] = w; a->z[2] = u * c;
    };
    constexpr double SIDE = .25, SHOULDER = 1.43, UPPER = .29, FORE = .27;      // m, as tools/models.py builds them
    swung(0, &part[BODY]); at(0, 0, 0, part[BODY].at);
    for (const int right : { 0, 1 }) {
        const double side = right ? -SIDE : SIDE, lift = right ? raised : 0, hands = right && !holds.empty();
        const double a = 4 + 21 * lift, b = a + 10 + hands * 66 * std::max(lift, .25);      // degrees forward: the upper arm, the forearm
        Axes &q = part[right ? ARM_R : ARM_L], &f = part[right ? FORE_R : FORE_L];
        swung(a, &q); at(side, SHOULDER, 0, q.at);
        const double down = UPPER * std::cos(a * PI / 180), ahead = UPPER * std::sin(a * PI / 180);
        swung(b, &f); at(side, SHOULDER - down, ahead, f.at);
        if (!right || !held) continue;
        at(side, SHOULDER - down - FORE * std::cos(b * PI / 180), ahead + FORE * std::sin(b * PI / 180), held->at);
        const double h = yaw + turned, hs = std::sin(h), hc = std::cos(h);
        held->x[0] = hc; held->x[1] = 0; held->x[2] = -hs; held->y[0] = held->y[2] = 0; held->y[1] = 1; held->z[0] = hs; held->z[1] = 0; held->z[2] = hc;
    }
}

static std::vector<Guest*>& Those() { static std::vector<Guest*> all; return all; }
const std::vector<Guest*>& Guest::All() { return Those(); }
Guest* Guest::Of(uint32_t job) { for (Guest* g : Those()) if ((uint32_t)g->who == job && !g->over) return g; return nullptr; }
std::vector<Line> Lines(const std::function<void(StaffLine, void*)>& ask) {
    std::vector<Line> v;
    ask([](void* to, int choice, const char* text, int turns) { auto& all = *(std::vector<Line>*)to; if (text && *text && all.size() < 40) all.push_back({ text, choice, turns != 0 }); }, &v);
    return v;
}

Guest::Guest(int id, uint32_t p, Truck t, Rig r, double share, const Hooks& h, std::string n) : Job(id, p, t, std::move(r), share), called(std::move(n)), of(h) { Those().push_back(this); }
Guest::~Guest() {
    if (begun && !over) { over = true; of.k.Stop((uint32_t)who, closing); }
    std::erase(Those(), this);
}
bool Guest::Start(int choice, const char* kept, std::string* why) {
    char no_[160] = "";
    begun = of.k.Start((uint32_t)who, choice, kept, no_, sizeof no_) != 0;
    if (!begun) { over = true; *why = *no_ ? no_ : "That cannot be done now"; }
    return begun;
}
bool Guest::GoTo(double x, double z, double from, double to) {
    if (!truck || over || !std::isfinite(x) || !std::isfinite(z) || !(from >= 0) || !(to > from)) return false;
    goal = { x, z, from, to, false }; state = STAFF_GOES; failed = 0; drives = false; no.clear(); figure.there = false;      // they are at the wheel
    return true;
}
void Guest::Halt() { pilot.Stop(); drives = false; state = STAFF_STANDS; }
void Guest::End(const std::string& text) { if (over) return; over = true; Halt(); figure.there = false; if (!text.empty()) Say(text); }
void Guest::Stop(Yard& yard) {
    if (over) return;
    over = true; Halt(); figure.there = false;
    of.k.Stop((uint32_t)who, 0);
    if (truck && yard.There(truck) && !yard.Taken(truck)) yard.Drive(truck, rig, { 0, 0, 1 });
}
bool Guest::Busy() const { char s[8] = ""; return !over && !taken && of.k.Doing((uint32_t)who, s, sizeof s) != 0; }
std::string Guest::Doing() const {
    if (over) return "done";
    if (taken) return "you have it";
    char s[200] = ""; of.k.Doing((uint32_t)who, s, sizeof s); s[sizeof s - 1] = 0;
    std::string t = *s ? s : "at work";
    if (state == STAFF_WAITS) t += pilot.driver.waits_for == road::Driver::PERSON ? ", waits for you to step aside" : ", something is in the way";
    return t;
}
void Guest::Keep(base::Table& t) const {
    std::vector<char> s(4096, 0);
    if (of.k.Keep) of.k.Keep((uint32_t)who, s.data(), (int)s.size());
    s.back() = 0;
    t.Set("mod", of.mod).Set("name", of.name).Set("kept", std::string(s.data()));
}
std::vector<Line> Guest::Asks() const { if (over || taken || !of.k.Orders || !of.k.Told) return {}; return Lines([&](StaffLine add, void* to) { of.k.Orders((uint32_t)who, add, to); }); }
void Guest::Told(int choice) { if (!over && of.k.Told) of.k.Told((uint32_t)who, choice); }
void Guest::Step(double dt, Yard& yard) {
    if (over) { for (const std::string& s : says) yard.Say(s); says.clear(); return; }
    if (truck) {
        road::State s;
        if (!yard.There(truck) || !yard.Look(truck, &s)) { over = true; figure.there = false; of.k.Stop((uint32_t)who, 0); yard.Say(rig.title + " is gone"); return; }
        taken = yard.Taken(truck);
        if (taken) { pilot.Stop(); drives = false; }
        else {
            road::Input in{ 0, 0, 1 };
            if (state == STAFF_GOES || state == STAFF_WAITS) {
                if (!drives) { drives = true; clock = 0; pilot.Start(who, rig.truck, goal, rig.truck.fast * pace); }
                const road::Around a = yard.Around(truck);
                const road::Pilot::Now n = clock > 0 ? road::Pilot::THERE : pilot.Step(dt, s, a, yard, &in);
                state = n == road::Pilot::WAITING ? STAFF_WAITS : STAFF_GOES;
                if (n == road::Pilot::THERE) { in = { 0, 0, 1 }; if ((clock += dt) > 1.2) { state = STAFF_THERE; drives = false; } }      // it comes to rest first
                else if (n == road::Pilot::FAILED) { drives = false; if (++failed >= 2) { state = STAFF_FAILED; no = pilot.why; } }
            }
            yard.Drive(truck, rig, in);
        }
    }
    figure.Step(dt);
    of.k.Step((uint32_t)who, dt);
    for (const std::string& s : says) yard.Say(s);
    says.clear();
}
}
