// Other mods' jobs: taken, driven, told, stopped, kept and taken up again. And the worker's figure
#include "../src/work/guest.h"
#include "check.h"
#include "world.h"

static std::vector<std::string> log_;
static int step_to = 0; static bool refuse = false, paid = true;      // step_to: what the mod does in its first step. 1: drive, 2: stand, 3: end
static Guest* G(uint32_t job) { return Guest::Of(job); }
static StaffKind Kind_(int needs) {
    StaffKind k{}; k.size = sizeof k; k.mod = "a_mod"; k.name = "a job"; k.needs = needs;
    k.Offers = [](const StaffMachine* m, StaffLine add, void* to) { add(to, 1, m ? m->title : "stand there", 0); add(to, 2, "Width: 1 m", 1); add(to, 3, "", 0); };
    k.Start = [](uint32_t job, int choice, const char* kept, char* why, int n) { if (refuse) { snprintf(why, (size_t)n, "no room"); return 0; } log_.push_back("start " + std::to_string(choice) + (kept ? std::string(" ") + kept : "")); return G(job) ? 1 : 0; };
    k.Step = [](uint32_t job, double) { const int go = step_to; step_to = 0; if (go == 1) CHECK(G(job)->GoTo(40, 30, 6, 9)); if (go == 2) G(job)->figure.Stand(3, NAN, 4, 1); if (go == 3) { G(job)->End("all done"); CHECK(!G(job)); } };
    k.Stop = [](uint32_t job, int gone) { log_.push_back(gone ? "gone" : "stop"); CHECK(!G(job)); };
    k.Doing = [](uint32_t, char* out, int n) { snprintf(out, (size_t)n, "busy"); return paid ? 1 : 0; };
    k.Keep = [](uint32_t, char* out, int n) { snprintf(out, (size_t)n, "at 3 \"b\""); };
    k.Orders = [](uint32_t, StaffLine add, void* to) { add(to, 7, "Higher", 0); };
    k.Told = [](uint32_t, int c) { log_.push_back("told " + std::to_string(c)); };
    return k;
}
static Rig Van() { Rig r; r.item = "lp_bucket_truck"; r.title = "Bucket truck"; r.truck = { 1.3, 3.6, 5.6, 9, 9, .3, .18 }; return r; }
int main() {
    Guest::Hooks with{ Kind_(STAFF_WITH_MACHINE), "a_mod", "a job" }, foot{ Kind_(STAFF_ON_FOOT), "a_mod", "a job" }; std::string why;
    { // it is taken, drives there, and stands off as far as asked
        World w; w.land = Flat(160, 160); const Truck t = w.Make(Van(), { -40, -30, 0 }, &why); Guest g(5, 7, t, Van(), 1, with, "Bill Hodge");
        CHECK(Guest::Of(5) == &g && g.Start(1, nullptr, &why) && log_.back() == "start 1"); step_to = 1;
        std::string no; int s = 0; for (int i = 0; i < 60 * 120 && (i < 2 || s == STAFF_GOES); i++) { g.Step(1 / 60., w); w.Step(1 / 60.); s = g.Going(&no); }
        const auto& at = w.cars.at(t).toy.s; const double d = std::hypot(at.x - 40, at.z - 30); CHECK(s == STAFF_THERE && d > 5.5 && d < 9.6 && std::fabs(at.speed) < .1); printf("there after %.0f s, %.1f m off\n", w.clock, d);
        CHECK(g.Busy() && g.Doing() == "busy"); paid = false; CHECK(!g.Busy()); paid = true;
        // told something; the player gets in and out while it drives
        CHECK(g.Asks().size() == 1 && g.Asks()[0].text == "Higher"); g.Told(7); CHECK(log_.back() == "told 7");
        CHECK(g.GoTo(-40, -30, 0, 4)); for (int i = 0; i < 300; i++) { g.Step(1 / 60., w); w.Step(1 / 60.); } w.driven = true; g.Step(1 / 60., w); CHECK(g.taken && !g.Busy() && g.Doing() == "you have it" && g.Asks().empty());
        w.driven = false; for (int i = 0; i < 60 * 120 && g.Going(&no) != STAFF_THERE; i++) { g.Step(1 / 60., w); w.Step(1 / 60.); } CHECK(g.Going(&no) == STAFF_THERE && std::hypot(at.x + 40, at.z + 30) < 5);
        CHECK(!g.GoTo(NAN, 0, 0, 3) && !g.GoTo(0, 0, 5, 5)); g.Stop(w); CHECK(g.Over() && log_.back() == "stop" && !Guest::Of(5) && !g.GoTo(1, 1, 0, 3));
    }
    const size_t n = log_.size();
    { // no way there: it says so, and does not stop by itself
        World w; w.land = Flat(160, 160, [](double x, double) { return x > 0 && x < 6 ? 9.f : 0.f; }); const Truck t = w.Make(Van(), { -40, 0, 0 }, &why); Guest g(6, 7, t, Van(), 1, with, "B"); g.Start(1, nullptr, &why); g.GoTo(40, 0, 0, 4);
        std::string no; for (int i = 0; i < 60 * 200 && g.Going(&no) != STAFF_FAILED; i++) { g.Step(1 / 60., w); w.Step(1 / 60.); } CHECK(g.Going(&no) == STAFF_FAILED && !no.empty() && !g.Over()); printf("no way: %s\n", no.c_str());
        w.cars.clear(); g.Step(1 / 60., w); CHECK(g.Over() && log_.back() == "stop" && !w.said.empty());      // its machine was sold
    }
    CHECK(log_.size() == n + 2);
    { // refused; done by itself; closed with the map
        World w; w.land = Flat(20, 20); refuse = true; { Guest g(8, 1, 0, {}, 1, foot, "B"); CHECK(!g.Start(1, nullptr, &why) && why == "no room" && g.Over()); } refuse = false; CHECK(log_.back() == "stop");
        { Guest g(9, 1, 0, {}, 1, foot, "Ann Lee"); g.Start(1, nullptr, &why); step_to = 3; g.Step(1 / 60., w); CHECK(g.Over() && w.said.size() == 1 && w.said[0] == "Ann Lee: all done" && !g.GoTo(1, 1, 0, 3)); } CHECK(log_.back() == "start 1");
        Guest::closing = true; { Guest g(10, 1, 0, {}, 1, foot, "B"); g.Start(1, nullptr, &why); } Guest::closing = false; CHECK(log_.back() == "gone" && Guest::All().empty());
    }
    { // over a save, as text
        World w; base::Data d, x; { Guest g(11, 3, 0, {}, 1, foot, "B"); g.Start(1, nullptr, &why); g.Keep(d.Add("job")); g.Stop(w); } CHECK(base::Parse(base::Write(d), &x, &why)); const base::Table& t = *x.All("job")[0]; CHECK(t.Text("mod") == "a_mod" && t.Text("name") == "a job" && t.Text("kept") == "at 3 \"b\"");
        Guest g(12, 3, 0, {}, 1, foot, "B"); CHECK(g.Start(-1, t.Text("kept").c_str(), &why) && log_.back() == "start -1 at 3 \"b\"");
    }
    { const auto v = Lines([&](StaffLine add, void* to) { with.k.Offers(nullptr, add, to); }); CHECK(v.size() == 2 && v[0].text == "stand there" && !v[0].turns && v[1].turns && v[1].choice == 2); }
    { // the figure: it turns in a moment, its hand is where its arm ends, and the staff stays upright
        Figure f; f.Stand(10, NAN, 20, 0); CHECK(f.there && !f.floats && f.yaw == 0); f.Hold("x", 0, true); f.Stand(10, NAN, 20, 3); f.Step(.1); CHECK(f.yaw > 0 && f.yaw < .4); for (int i = 0; i < 200; i++) f.Step(1 / 60.); NEAR(f.yaw, 3, 1e-9);
        f.Stand(10, NAN, 20, -3); for (int i = 0; i < 10; i++) f.Step(1 / 60.); CHECK(std::fabs(f.yaw) > 3 - 1e-6);      // the short way round
        f.Stand(10, 7, 20, 0); for (int i = 0; i < 300; i++) f.Step(1 / 60.); Axes p[Figure::PARTS], h; f.Pose(99, p, &h); NEAR(p[Figure::BODY].at[1], 7, 1e-9);
        CHECK(h.at[0] < 10 - .2 && h.at[2] > 20.25 && h.at[1] > 7.9 && h.at[1] < 8.5 && h.y[1] == 1); printf("hand: %.2f to the right, %.2f up, %.2f ahead\n", 10 - h.at[0], h.at[1] - 7, h.at[2] - 20);
        for (const Axes& a : p) { double xy = 0, xz = 0, yy = 0; for (int k = 0; k < 3; k++) { xy += a.x[k] * a.y[k]; xz += a.y[k] * a.z[k]; yy += a.y[k] * a.y[k]; } NEAR(xy, 0, 1e-9); NEAR(xz, 0, 1e-9); NEAR(yy, 1, 1e-9); const double cx = a.y[1] * a.z[2] - a.y[2] * a.z[1]; NEAR(cx, a.x[0], 1e-9); }
        const Axes &a = p[Figure::ARM_R], &b = p[Figure::FORE_R]; for (int k = 0; k < 3; k++) { NEAR(a.at[k] - a.y[k] * .29, b.at[k], 1e-9); NEAR(b.at[k] - b.y[k] * .27, h.at[k], 1e-9); }
        f.Hold("x", 180, true); f.Step(.1); CHECK(f.turned > .4 && f.turned < .6); for (int i = 0; i < 100; i++) f.Step(1 / 60.); f.Pose(0, p, &h); CHECK(h.z[2] < -.99); f.Stand(NAN, 0, 0, 0); CHECK(f.x == 10);
    }
    return Done();
}
