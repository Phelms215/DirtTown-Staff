// What all parts of Staff share: the loader, Economy when it is there, and where our files are
#pragma once
#include "../third_party/modloader/modloader.h"
#include <windows.h>
#include "../third_party/economy/economy.h"
#include <string>

namespace core {
inline constexpr const char* MOD = "staff";
// The site for hiring. Its name is not settled yet: it stands here, in mod/staff.web.toml and in the README
inline constexpr const char* SITE = "linkeddig.dirt";
inline constexpr const char* SITE_TITLE = "LinkedDig";

extern const MLApi* ml;
extern const EconomyApi* eco;                                      // null: it is not installed
extern std::string folder;                                         // ours, with a slash
extern unsigned ticks;                                             // since the map was opened. 60 are a second
constexpr double DT = 1 / 60.;
bool Founded();                                                    // a company is being played
bool Carries();                                                    // Economy can hand its deliveries to us
std::string Setting(const char* name);
bool Yes(const char* name);
std::string Key(const char* name);                                 // "F4", for the player
void Say(const std::string& text);                                 // on the screen, and in the log
}
