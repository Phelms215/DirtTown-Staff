// Where one build of the game keeps what we use. Every routine is checked by its first bytes, so on a wrong build Staff stays off
#pragma once
#include <cstdint>
#include <cstring>

struct Routine { uint32_t rva; const char* bytes; };
struct Call { uint32_t site, target; };

struct GameBuild {
    const char* id;
    // of the site
    uint32_t machines, player, models, items, poses;
    uint32_t site_name, site_file, site_save;                      // texts
    uint32_t physics, rocks, materials, grid, beds;
    uint32_t inputs, engines;                                      // inputs: 0xE4 bytes for each machine. engines: a byte for each, 1 while it is to run
    int pos_slot, axes_slot;                                       // of a machine's table of methods
    Routine make, give, send_back, recover, foot, free_sized, vehicles, place_at, ground, water, body_at, cell, bed_owner, bed_lay, load_model, alloc, release;
    uint32_t recovery, store;                                      // of the site: what the game takes for a machine sent back. Of the game: the list of all it can make
    Call frame; Routine frame_fn;                                  // once for each picture's list of what is drawn
    Call control; Routine control_fn;                              // gathers the players' input, once each step. Ours is written right after it
    // of a machine made from an item's file: what that file says, and the list of its controls there
    uint32_t spec, spec_levers; Routine levers_seen;               // levers_seen: code the two were read from
};

inline const GameBuild kBuilds[] = {
    { "8bc760ee0dcf",
      0x15760, 0x15C14, 0x11A58, 0x16CB0, 0x171B0,
      0x5C78, 0x5D20, 0x5DA0,
      0x4A40, 0x11B30, 0x31B8, 0x3978, 0x16710,
      0x15958, 0x15E60,
      30, 31,
      { 0x10B36F0, "415641554154555756534881ec100100" },
      { 0x109EEE0, "4157415641554154555756534881ecb8" },
      { 0x10BF3A0, "5756534883ec404989ca4189d34c89c3" },
      { 0xD5AA00, "534883ec304989ca80b940070100000f" },
      { 0xD4E440, "4157415641554154555756534881ec58" },
      { 0x1CFA990, "e9dbffffff9090909090909090909090" },
      { 0xD52640, "555756534883ec484c8b896857010048" },
      { 0xFA56B0, "4157415641554154555756534881ec68" },
      { 0xD19D00, "c5e057db448b81202c0000c5fa10a124" },
      { 0xD196A0, "534883ec404989c980b960790000000f" },
      { 0x4B4180, "534883ec20488b4228488b5038448944" },
      { 0x8F9FB0, "5756534c8b89580800" },
      { 0x11D5460, "415641554154555756534881ecd00100" },
      { 0x11DBD90, "4157415641554154555756534881ec08" },
      { 0xF7D020, "4157415641554154555756534881ec68" },
      { 0x1CFAA80, "5756534883ec20488d42ff4889d34831" },
      { 0x1CFA980, "4883ec28ff15aea65c00904883c428c3" },
      0x2CB8, 0x20952E0,
      { 0xEACF04, 0xF0E630 }, { 0xF0E630, "5756534883ec30c5f9efc04889cec5fa" },
      { 0x11B3F90, 0x1009BC0 }, { 0x1009BC0, "41574156415541545557565348""81ec68" },
      0x1D70, 0xD00, { 0x1D3EF3, "488b80701d0000488bb8080d00004885ff7424488b98000d0000" } },
};

inline const GameBuild* FindBuild(const char* id) {
    for (const GameBuild& b : kBuilds) if (id && !strcmp(id, b.id)) return &b;
    return nullptr;
}
inline bool Matches(const uint8_t* game, const Routine& r) {
    auto hex = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (int i = 0; r.bytes[i * 2]; i++) if (game[r.rva + i] != hex(r.bytes[i * 2]) * 16 + hex(r.bytes[i * 2 + 1])) return false;
    return true;
}
template <class T> T& At(uintptr_t p) { return *reinterpret_cast<T*>(p); }
