// Workers drawn as the game draws its own people: its figure, its clothes, its way to stand and walk. Each picture anew, as the game does.
#pragma once
#include "../work/looks.h"
#include "game.h"

namespace people {
struct Person {
    uint32_t who = 0;
    double at[3] = {}; double yaw = 0;                             // the feet. yaw 0 looks to +z, as in all of Staff
    double still = 0, walked = 0, walks = 0;                       // seconds, m, and 0..1 how much of it is walking
    double grips = 0, hand = 0;                                    // 0..1 how much the right hand holds something, and how high: 1 is before the chest
};
bool Init(const MLApi* api, const char* mod, void (*in_picture)(uintptr_t site));      // in_picture: now is the time to Draw. false: they cannot be drawn so, and the log says why
bool Draw(uintptr_t site, const Person& p, Pose* grip);            // grip: where the right hand holds something. false: not drawn
struct Eye { double at[3]; double yaw, pitch, fov; };
bool EyeOf(uintptr_t site, Eye* out);                              // where the picture is seen from
}
