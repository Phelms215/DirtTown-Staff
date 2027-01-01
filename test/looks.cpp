// Who wears what, and where a name stands in the picture
#include "check.h"
#include "../src/work/looks.h"
#include "../src/work/guest.h"
#include <set>
using namespace work;
int main() {
    const Wardrobe all{ { { 1, 2, 3, 4, 5, 6 }, { 1, 2, 3, 4, 5, 7 }, { 1, 2, 3, 4, 5, 8 }, { 1, 2, 3, 4, 9 } }, { { 10, 11, 3, 12, 13, 14 }, { 15, 11, 3, 12, 13, 16 }, { 17, 11, 3, 12, 13, 18 }, { 19, 11, 3, 12, 13, 20 } } };
    for (const bool snow : { false, true }) for (uint32_t first = 1; first < 60; first++) {
        std::set<std::string> seen;                                // any eight hired one after the other
        for (uint32_t p = first; p < first + 8; p++) {
            const Look l = LookOf(p, all, snow); std::string s; CHECK(l.wears.size() == l.colors.size() && l.wears.size() >= 4 && l.tall > .95 && l.tall < 1.05);
            std::set<int> once(l.wears.begin(), l.wears.end()); CHECK(once.size() == l.wears.size() && once.count(3));       // each garment once, and never without boots
            CHECK(once.count(4) + once.count(12) == 1); CHECK(once.count(1) + once.count(10) + once.count(15) + once.count(17) + once.count(19) == 1);
            if (snow) CHECK(!once.count(5) && once.count(13)); else CHECK(once.count(5) || once.count(9));
            for (size_t i = 0; i < l.wears.size(); i++) s += std::to_string(l.wears[i]) + ":" + std::to_string(l.colors[i].r) + std::to_string(l.colors[i].b) + " ";
            seen.insert(s + std::to_string(l.skin.r));
            const Look again = LookOf(p, all, snow); CHECK(again.wears == l.wears && again.skin.r == l.skin.r);
        }
        CHECK(seen.size() == 8);
    }
    CHECK(LookOf(3, {}, false).wears.empty()); CHECK(LookOf(3, { all.summer, {} }, true).wears.size() >= 4);
    const double eye[3] = { 10, 2, 10 };
    { const double at[3] = { 10, 2, 0 }; const Seen s = SeenFrom(eye, 0, 0, 90, 1600, 900, at); CHECK(s.there); NEAR(s.x, 800, 1e-6); NEAR(s.y, 450, 1e-6); NEAR(s.away, 10, 1e-9); }
    { const double at[3] = { 12, 3, 0 }; const Seen s = SeenFrom(eye, 0, 0, 90, 1600, 900, at); NEAR(s.x, 800 + 90, 1e-6); NEAR(s.y, 450 - 45, 1e-6); }       // right and up
    { const double at[3] = { 20, 2, 10 }; const Seen s = SeenFrom(eye, 1.5707963267949, 0, 90, 1600, 900, at); CHECK(s.there); NEAR(s.x, 800, 1e-3); }          // more yaw is to the east
    { const double at[3] = { 10, 12, 0 }; const Seen s = SeenFrom(eye, 0, .785398163397448, 90, 1600, 900, at); NEAR(s.y, 450, 1e-3); }                          // pitch up
    { const double at[3] = { 10, 2, 20 }; CHECK(!SeenFrom(eye, 0, 0, 90, 1600, 900, at).there); }
    NEAR(NameShows(3, 12), 1, 1e-9); NEAR(NameShows(12, 12), 0, 1e-9); NEAR(NameShows(30, 12), 0, 1e-9); CHECK(NameShows(11, 12) > .2 && NameShows(11, 12) < .5);
    { // the legs: they walk while the figure moves, stand when it stands, and a new place far off is no step
        Figure f; f.Stand(0, NAN, 0, 0); f.Step(1 / 60.); CHECK(f.walks == 0 && f.walked == 0);
        for (int i = 1; i <= 60; i++) { f.Stand(0, NAN, i * 1.4 / 60, 0); f.Step(1 / 60.); }
        NEAR(f.walked, 1.4, 1e-9); CHECK(f.walks == 1); for (int i = 0; i < 60; i++) f.Step(1 / 60.); CHECK(f.walks == 0); NEAR(f.still, 121 / 60., 1e-9);
        f.Stand(0, NAN, 50, 0); f.Step(1 / 60.); NEAR(f.walked, 1.4, 1e-9); CHECK(f.walks == 0 && f.grips == 0); f.Hold("x", 0, true); for (int i = 0; i < 30; i++) f.Step(1 / 60.); CHECK(f.grips == 1);
    }
    return Done();
}
