// What is made of a machine's file, tried on made-up ones: which control does what and which way round, and the arm's numbers in any stance.
// With files as arguments it says what it makes of them
#include "made.h"
#include "../src/base/file.h"
#include "check.h"
using namespace work;
static Plant Of(const Made& m) { Plant p; std::string why; if (!ReadPlant(m.Write(), &p, &why)) printf("%s: %s\n", m.name.c_str(), why.c_str()); return p; }
static double Rand(double a, double b) { static uint32_t s = 7; s = s * 1664525 + 1013904223; return a + (b - a) * (s >> 8) / double(1 << 24); }
static bool Near(double a, double b, double by = 1e-6) { return std::fabs(a - b) < by; }

static void Arms(const Made& m, double tooth) {                    // in many stances: the numbers fit the places, and each control does what it is taken for
    const Plant p = Of(m); CHECK(p.arm && p.Drives()); if (!p.arm) { printf("%s: %s%s\n", m.name.c_str(), p.no_arm.c_str(), p.no_drive.c_str()); return; }
    const V3 wrist = [&] { for (const Hinge& h : m.hinges) if (h.name == p.hinge[3]) return h.at; return V3{}; }(); const V3 teeth{ wrist[0], wrist[1] - .1, wrist[2] + tooth };
    int seen = 0;
    for (int n = 0; n < 400; n++) {
        Place f; const double yaw = Rand(-3, 3), lean = Rand(-.2, .2), side = Rand(-.1, .1); for (V3* v : { &f.x, &f.y, &f.z }) *v = Spin(Spin(Spin(*v, { 1, 0, 0 }, lean), { 0, 0, 1 }, side), { 0, 1, 0 }, yaw); f.at = { Rand(-500, 500), Rand(0, 40), Rand(-500, 500) };
        std::map<std::string, double> a; for (const Hinge& h : m.hinges) a[h.name] = Rand(h.lo, h.hi) * 3.14159265358979 / 180;
        ArmNow is; const std::string no = Stance(p, Now(m, p, a, f, teeth, .9), &is);
        if (std::cos(is.at.boom) < .05) continue;
        CHECK(no.empty()); if (!no.empty()) { printf("%s\n", no.c_str()); return; }
        seen++; CHECK(is.Measure()); CHECK(Near(is.arm.tooth, std::hypot(tooth, .1))); for (int k = 0; k < 3; k++) CHECK((&is.at.boom)[k] > is.arm.lo[k] - 1e-6 && (&is.at.boom)[k] < is.arm.hi[k] + 1e-6);
        const Spot3 t = Teeth(is.arm, is.at), w = is.Seen(is.teeth[0], is.teeth[1], is.teeth[2], t.dip); CHECK(Near(t.reach, w.reach) && Near(t.up, w.up) && Near(std::remainder(t.turn - w.turn, 6.283185307), 0));      // the same place by both ways
        for (int k = 0; k < 4; k++) for (const Hinge& h : m.hinges) if (h.name == p.hinge[k]) {      // a little of that control, and the hinge its ram moves
            auto b = a; const bool back = h.ask[0] == '-'; CHECK(p.move[k].name == (back ? h.ask.substr(1) : h.ask)); b[h.name] += .01 * p.move[k].sign * (back ? -1 : 1); ArmNow to; CHECK(Stance(p, Now(m, p, b, f, teeth, .9), &to).empty());
            const double went[4] = { std::remainder(to.at.turn - is.at.turn, 6.283185307), to.at.boom - is.at.boom, to.at.stick - is.at.stick, to.at.bucket - is.at.bucket }; for (int j = 0; j < 4; j++) CHECK(Near(went[j], j == k ? .01 : 0, 1e-6));
        }
    }
    CHECK(seen > 300);
}
static void Talk(const char* file) {
    std::string text, why; Plant p; if (!base::ReadFile(file, &text) || !ReadPlant(text, &p, &why)) { printf("%s: %s\n", file, why.c_str()); return; }
    const auto g = [](const Grip& q) { return q ? q.Said() : std::string("-"); };
    printf("%s\n  %s: tracks %.2f m to each side, %.2f ahead %.2f back. gas %s, steer %s, left %s, right %s, brake %s, unlock %s. %s\n", file, p.title.c_str(), p.half, p.front, p.back, g(p.gas).c_str(), g(p.steer).c_str(), g(p.left).c_str(), g(p.right).c_str(), g(p.brake).c_str(), p.unlock.c_str(), p.no_drive.c_str());
    if (p.blade) printf("  blade %.2f m: lift %s, tilt %s, angle %s, pitch %s\n", p.wide, g(p.lift).c_str(), g(p.tilt).c_str(), g(p.angle).c_str(), g(p.pitch).c_str()); else if (!p.no_blade.empty()) printf("  no blade: %s\n", p.no_blade.c_str());
    if (p.arm) printf("  arm: slew %s, boom %s %.2f m, stick %s %.2f m, bucket %s\n", g(p.move[0]).c_str(), g(p.move[1]).c_str(), p.boom, g(p.move[2]).c_str(), p.stick, g(p.move[3]).c_str()); else if (!p.no_arm.empty()) printf("  no arm: %s\n", p.no_arm.c_str());
}
int main(int argc, char** argv) {
    if (argc > 1) { for (int i = 1; i < argc; i++) Talk(argv[i]); return 0; }
    Arms(Large(), 1.3); Arms(Mini(), .6);
    { const Plant p = Of(Large()); CHECK(p.title == "Large one"); CHECK(p.gas.Said() == "drive" && p.steer.Said() == "-drive_steer" && p.brake.Said() == "stop"); CHECK(p.unlock == "safe" && !p.blade && p.no_blade.empty()); CHECK(Near(p.half, 1.5) && Near(p.boom, std::hypot(2.2, 5.3)) && p.round > 2.5);
      const Rig r = p.AsRig("x"); CHECK(r.gas == "drive" && r.steer == "-drive_steer" && r.tracks && !r.sides && r.title == "Large one" && r.truck.tail > 2.6); }
    { const Plant p = Of(Mini()); CHECK(p.gas.Said() == "-go" && p.steer.Said() == "round"); CHECK(p.front > 1.5 && p.front < 1.6); CHECK(p.unlock.empty()); CHECK(Near(p.ahead, 1)); }
    { const Plant p = Of(Pusher()); CHECK(p.blade && !p.arm && p.no_arm.empty()); CHECK(p.lift.Said() == "lift" && p.angle.Said() == "angle" && p.tilt.Said() == "tilt" && p.pitch.Said() == "pitch"); CHECK(Near(p.wide, 4.1) && Near(p.front, 3.3) && p.steer.Said() == "-round"); }
    { Made m = Pusher(); m.hinges[0].axis = { 1, 0, 0 }; CHECK(Of(m).lift.Said() == "-lift"); m.hinges[0].ask = "-lift"; CHECK(Of(m).lift.Said() == "lift"); m.hinges[0].ask = ""; const Plant p = Of(m); CHECK(!p.blade && p.no_blade.find("lifts") != std::string::npos); }
    { Made m = Pusher(); m.tracks = 0; const Plant p = Of(m); CHECK(!p.blade && !p.Drives() && p.no_blade.find("wheels") != std::string::npos); }
    { Made m = Large(); m.levers[0].name = "left_track2"; m.levers.erase(m.levers.begin() + 1); m.levers.erase(m.levers.begin()); const Plant p = Of(m); CHECK(!p.gas && p.left.Said() == "left_track" && p.right.Said() == "right_track" && p.arm); CHECK(p.AsRig("x").sides); }      // a lever for each track only
    { Made m = Large(); m.drive = "[[hydrostatic_drive]]\nleft = \"a.value\"\nright = \"-b.value\"\n"; m.levers.push_back({ "a", "reverse", "forward", "axis", "" }); m.levers.push_back({ "b", "forward", "reverse", "axis", "" }); const Plant p = Of(m); CHECK(p.left.Said() == "a" && p.right.Said() == "-b"); }
    { Made m = Large(); m.levers[0].minus = "slow"; for (int k : { 2, 3 }) m.levers[(size_t)k].plus = "fast"; const Plant p = Of(m); CHECK(!p.Drives() && !p.arm && !p.no_arm.empty()); }
    { Made m = Large(); m.hinges.back() = { "side", "hitch", "turner", { -.1, .9, 5.1 }, { 0, 0, 1 }, -40, 40, 0, "", "" }; m.tool = "turner"; const Plant p = Of(m); CHECK(!p.arm && p.no_arm.find("tiltrotator") != std::string::npos); }
    { Made m = Large(); m.tracks = 2.8; m.wide = 2; const Plant p = Of(m); CHECK(!p.arm && p.no_arm == "it is far too big to dig a trench with"); }
    { Made m = Large(); m.levers.insert(m.levers.begin(), 21, { "panel", "", "", "press", "" }); CHECK(Of(m).arm); m.levers.insert(m.levers.begin(), 4, { "panel", "", "", "press", "" }); const Plant p = Of(m); CHECK(p.Drives() && !p.arm && p.unlock.empty()); }      // more controls than the game has places for
    { Made m = Large(); m.tracks = 0; const Plant p = Of(m); CHECK(!p.arm && p.no_arm.find("wheels") != std::string::npos); }
    { Made m = Large(); m.pinned = false; CHECK(!Of(m).arm); m = Large(); m.hinges[2].ask = ""; CHECK(Of(m).no_arm.find("elbow") != std::string::npos); }
    { Made m = Large(); const Plant p = Of(m); m.hinges[2].at[2] += .6; ArmNow a; CHECK(!Stance(p, Now(m, p, {}, {}, { 0, 1, 6.4 }, 1), &a).empty()); HingesNow h; CHECK(!Stance(p, h, &a).empty()); h.at[1][0] = NAN; CHECK(!Stance(p, h, &a).empty()); }      // not as the file says
    { Plant p; std::string why; const std::string whole = Large().Write(); for (size_t n = 0; n < whole.size(); n += 7) ReadPlant(whole.substr(0, n), &p, &why); for (const char* bad : { "", "[", "[[", "a = [[[[", "[body]\nx = 1", "[[body]]\nname = 3\n[[control]]\n[engine]", "a = {", "a = \"", "[[a]]\n[a.b.c]\n[[a.b]]" }) ReadPlant(bad, &p, &why); ReadPlant("a = " + std::string(100000, '['), &p, &why); CHECK(!ReadPlant("x = 1", &p, &why) && !why.empty()); }
    { // the line for the log, and the first file that is a machine
      const auto put = [](const char* f, const std::string& t) { FILE* o = fopen(f, "wb"); CHECK(o != nullptr); if (o) { fwrite(t.data(), 1, t.size(), o); fclose(o); } }; put("build-test/thing.toml", "name = \"no machine\"\n"); put("build-test/made.toml", Large().Write()); Made big = Large(); big.tracks = 2.8; big.wide = 2; put("build-test/big.toml", big.Write()); Made car = Pusher(); car.tracks = 0; put("build-test/car.toml", car.Write()); std::string said;
      CHECK(FindPlant({ "build-test/none.toml", "build-test/thing.toml", "build-test/made.toml" }, "x", &said) != nullptr && said == "x: workers can drive it, dig trenches with it"); CHECK(!FindPlant({ "build-test/thing.toml" }, "x", &said));
      FindPlant({ "build-test/big.toml" }, "x", &said); CHECK(said == "x: workers can drive it, no trenches with it, it is far too big to dig a trench with"); FindPlant({ "build-test/car.toml" }, "x", &said); CHECK(said == "x: no grading with it, it steers with wheels, and the work goes by turning on the spot"); }
    { // a hydraulic lock, closed at first. It opens when the button goes down and the levers were at rest for half a second
      for (const bool open : { false, true }) { Latch l; bool on = open; double rest = 0, x = 0; int presses = 0; for (double t = 0; t < 20; t += 1 / 60.) { const Latch::Do d = l.Step(1 / 60., true, { x, 0, 0 }); if (d == Latch::PRESS) { presses++; on = !on; rest = 0; } rest = d == Latch::GO ? rest : rest + 1 / 60.; if (on && d == Latch::GO && (open || rest > .42)) x += .3 / 60; } CHECK(x > 4); CHECK(presses == (open ? 0 : 1)); }
      Latch l; int presses = 0; for (double t = 0; t < 200; t += 1 / 60.) presses += l.Step(1 / 60., true, { 0, 0, 0 }) == Latch::PRESS; CHECK(presses == 8);      // it never moves: no more after that
      Latch q; for (double t = 0; t < 60; t += 1 / 60.) CHECK(q.Step(1 / 60., false, { 0, 0, 0 }) == Latch::GO); }
    return Done();
}
