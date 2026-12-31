#include "core.h"

namespace core {
const MLApi* ml = nullptr;
const EconomyApi* eco = nullptr;
std::string folder;
unsigned ticks = 0;
bool Founded() { return eco && eco->Founded(); }
bool Carries() { return eco && eco->version >= 2; }
std::string Setting(const char* name) { char s[128] = ""; return ml->Setting(MOD, name, s, sizeof s) ? s : ""; }
bool Yes(const char* name) { const std::string s = Setting(name); return !s.empty() && (s[0] == 'y' || s[0] == 'Y' || s[0] == '1'); }
std::string Key(const char* name) { char s[64] = ""; return ml->KeyName(MOD, name, s, sizeof s) && *s ? s : "(no key)"; }
void Say(const std::string& text) { if (eco && eco->version >= 3) eco->Notify("Staff", text.c_str()); else ml->Toast(text.c_str()); ml->Log(MOD, "%s", text.c_str()); }      // Economy keeps it under Notifications
}
