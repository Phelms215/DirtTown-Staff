// One key for a short list: a tap goes to the next line, holding it takes the line. And which of several keys was meant.
#pragma once
#include <string>
#include <vector>

namespace work {
struct Picker {
    enum Now { NOTHING, OPENED, NEXT, TAKEN, CLOSED };
    static constexpr double HOLD = .6, LASTS = 8;                  // s
    bool open = false; size_t at = 0;
    Now Step(double dt, bool down, size_t lines) {
        const bool pressed = down && !was; was = down;
        if (!down) used = false;
        if (!open) { if (!pressed) return NOTHING; open = true; used = true; at = 0; held = idle = 0; return OPENED; }
        if (!lines) { open = false; return CLOSED; }
        if (at >= lines) at = 0;
        if (down) {
            idle = 0;
            if (used) return NOTHING;                              // the press that opened it, or that took a line already
            if ((held += dt) < HOLD) return NOTHING;
            held = 0; used = true; open = false;
            return TAKEN;
        }
        if (held > 0) { held = 0; at = (at + 1) % lines; return NEXT; }
        if ((idle += dt) > LASTS) { open = false; return CLOSED; }
        return NOTHING;
    }
private:
    bool was = false, used = false; double held = 0, idle = 0;
};
// The loader hears "F4" while Ctrl or Shift is held too. Of settings whose keys went down together, "F4" was not meant when "Ctrl+F4" was.
// As they stand in the settings: "Ctrl+F4", "Up or O"
inline std::vector<std::string> Keys(const std::string& setting) {
    std::vector<std::string> v(1);
    std::string s;
    for (const char c : setting) s += c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
    for (size_t i = 0; i < s.size(); i++) if (!s.compare(i, 4, " or ")) { v.emplace_back(); i += 3; } else if (s[i] != ' ') v.back() += s[i];
    return v;
}
inline bool Meant(const std::string& setting, const std::vector<std::string>& down) {
    for (const std::string& k : Keys(setting)) for (const std::string& other : down) for (const std::string& o : Keys(other))
        if (!k.empty() && o.size() > k.size() + 1 && o[o.size() - k.size() - 1] == '+' && !o.compare(o.size() - k.size(), k.size(), k)) return false;
    return true;
}
}
