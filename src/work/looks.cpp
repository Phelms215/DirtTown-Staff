#include "looks.h"
#include <algorithm>
#include <cmath>

namespace work {
static uint32_t Mix(uint32_t v) { v ^= v >> 16; v *= 0x7FEB352Du; v ^= v >> 15; v *= 0x846CA68Bu; return v ^ (v >> 16); }
static constexpr Color SKIN[] = { { 1, 1, 1 }, { .80f, .66f, .56f }, { .46f, .33f, .26f }, { .92f, .80f, .70f }, { .30f, .21f, .17f }, { .62f, .47f, .37f } };
static constexpr Color HAIR[] = { { 1, 1, 1 }, { .35f, .32f, .32f }, { 1.5f, 1.25f, .85f }, { 1.35f, .75f, .5f }, { 1.5f, 1.5f, 1.55f } };
static constexpr Color TOP[] = { { 1, 1, 1 }, { .55f, .75f, 1.15f }, { .7f, 1, .65f }, { 1.15f, .95f, .5f }, { .6f, .6f, .65f }, { 1.2f, .75f, .45f } };
static constexpr Color PANTS[] = { { 1, 1, 1 }, { .6f, .7f, .95f }, { .55f, .5f, .45f }, { .45f, .45f, .5f } };
template <size_t N> static Color Of(const Color (&all)[N], uint32_t i) { return all[i % N]; }

Look LookOf(uint32_t person, const Wardrobe& from, bool snow) {
    Look l;
    const auto& all = snow && !from.winter.empty() ? from.winter : from.summer;
    if (all.empty()) return l;
    // One after the other for those hired one after the other, so that the first few never look alike; the rest is left to chance
    const uint32_t r = Mix(person * 2654435761u + 77), i = person;
    const auto& outfit = all[(i + i / (uint32_t)all.size()) % all.size()];
    l.skin = Of(SKIN, i * 5 + 1); l.tall = .96f + .08f * (float)(r >> 8 & 255) / 255;
    const auto wear = [&](int what, Color c) { if (std::find(l.wears.begin(), l.wears.end(), what) == l.wears.end()) { l.wears.push_back(what); l.colors.push_back(c); } };
    const bool cap = !snow && !from.winter.empty() && i % 3 != 0;  // in summer two in three wear one of the winter's caps, the third has the hair
    const auto& head = cap ? from.winter[(i / 3 + i) % from.winter.size()] : outfit;
    for (size_t k = 0; k < outfit.size(); k++) {
        if (k == 0) wear(head.empty() ? outfit[0] : head[0], cap || snow ? Of(TOP, r >> 3) : Of(HAIR, r >> 5));
        else if (k == 1) { if ((r >> 12) % 4 == 0) wear(outfit[1], {}); }
        else if (k == 2) wear(outfit[2], {});
        else if (k == 3) { const bool warm = !from.winter.empty() && from.winter[0].size() > 3 && (r >> 15) % 5 != 0; wear(warm ? from.winter[0][3] : outfit[3], Of(PANTS, i + (r >> 18) % 2)); }
        else wear(outfit[k], k + 1 == outfit.size() ? Of(TOP, i) : Color{});
    }
    return l;
}

Seen SeenFrom(const double eye[3], double yaw, double pitch, double fov, double wide, double high, const double at[3]) {
    Seen s;
    const double cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch), d[3] = { at[0] - eye[0], at[1] - eye[1], at[2] - eye[2] };
    const double ahead = d[0] * cp * sy + d[1] * sp - d[2] * cp * cy, right = d[0] * cy + d[2] * sy, up = -d[0] * sp * sy + d[1] * cp + d[2] * sp * cy;
    s.away = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(ahead > .2) || !(fov > 1 && fov < 179) || !(high > 0)) return s;
    const double k = high / 2 / std::tan(fov * 3.14159265358979 / 360);
    s.x = wide / 2 + right / ahead * k; s.y = high / 2 - up / ahead * k; s.there = std::isfinite(s.x) && std::isfinite(s.y);
    return s;
}
double NameShows(double away, double within) { return within > 0 ? std::clamp((within - away) / (within * .25), 0., 1.) : 0; }
}
