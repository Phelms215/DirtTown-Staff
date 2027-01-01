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
    uint32_t model_size;
    uint32_t site_name, site_file, site_save;                      // texts
    bool plain_names;                                              // file and save are plain C strings, no std::string
    uint32_t physics, rocks, materials, grid, beds;
    uint32_t inputs, engines;                                      // inputs: a record for each machine. engines: a byte for each, 1 while it is to run
    uint32_t input_size, tracks, channels;                         // of such a record: its bytes, the left and right track's lever, the first of the channels a machine's file names
    int pos_slot, axes_slot;                                       // of a machine's table of methods
    Routine make, give, send_back, recover, foot, free_sized, vehicles, place_at, ground, water, body_at, cell, bed_owner, bed_lay, load_model, alloc, release;
    uint32_t recovery, store;                                      // of the site: what the game takes for a machine sent back. Of the game: the list of all it can make
    Call frame; Routine frame_fn;                                  // once for each picture's list of what is drawn
    bool frame_gives;                                              // it takes a place for its result before the site
    Call control; Routine control_fn;                              // gathers the players' input, once each step. Ours is written right after it
    // of a machine made from an item's file: what that file says, and the list of its controls there
    uint32_t spec, spec_levers; Routine levers_seen;               // levers_seen: code the two were read from
    uint32_t lever_size;
    // the people of a picture, all of the site: the skins (the figure, then its garments), the outfits of summer and of winter, the matrices of this picture, the figure's
    // settings and two more things its routine asks for, where the list of what is drawn has the last of the people, and the eye
    uint32_t skins, garments, garments_winter, matrices, figure, figure_extra, figure_more, people_end, camera;
    Call people;                                                   // the first one after the last of them
    Routine person, dress, play, clip_named;                       // puts one into the picture, puts garments on, a pose from clips, a clip's number
};

inline const GameBuild kBuilds[] = {
    { "8bc760ee0dcf",
      0x15760, 0x15C14, 0x11A58, 0x16CB0, 0x171B0, 0xC0,
      0x5C78, 0x5D20, 0x5DA0, false,
      0x4A40, 0x11B30, 0x31B8, 0x3978, 0x16710,
      0x15958, 0x15E60, 0xE4, 0x30, 0x50,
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
      { 0xEACF04, 0xF0E630 }, { 0xF0E630, "5756534883ec30c5f9efc04889cec5fa" }, false,
      { 0x11B3F90, 0x1009BC0 }, { 0x1009BC0, "41574156415541545557565348""81ec68" },
      0x1D70, 0xD00, { 0x1D3EF3, "488b80701d0000488bb8080d00004885ff7424488b98000d0000" }, 0xF8,
      0x11A98, 0x11AB0, 0x11AC8, 0x11AF8, 0x13880, 0x13F40, 0x15B64, 0x16FB8, 0x35CC0,
      { 0xEACAE4, 0xE7FA60 },
      { 0x646C20, "4157415641554154555756534881ec580e0000" }, { 0xE6ED70, "4157415641554154555756534881eca8020000488b7908" }, { 0x52EF30, "4157b81815000041564155415455575653" }, { 0x529860, "4154555756534883ec204c8b61204889d5" } },
    { "d92831bb5c11",
      0x11820, 0x11B14, 0xE460, 0x124A0, 0x126D8, 0xD8,
      0x3F00, 0x3F90, 0x3FB0, true,
      0x2C60, 0xE538, 0x13E8, 0x1BB8, 0x12390,
      0x11A00, 0x11D60, 0xE8, 0x34, 0x54,
      31, 32,
      { 0xF88C60, "41564154555756534881ec1801000048" },
      { 0xF71EF0, "4157415641554154555756534881ec88" },
      { 0xD65050, "4154555756534883ec504889ce89d34d" },
      { 0xCF8A90, "534883ec404989ca80b9e8d80000000f" },
      { 0xC65D40, "4157415641554154555756534881ec68" },
      { 0x1B24C80, "e9dbffffff9090909090909090909090" },
      { 0xC69A20, "555756534883ec584c8b892818010048" },
      { 0xE4B690, "4157415641554154555756534881ec88" },
      { 0xC39920, "c5d857e4448b81f8100000c5fa109964" },
      { 0xC39170, "534883ec404989c980b960530000000f" },
      { 0x4EBA30, "56534881eca8000000488b4228488b50" },
      { 0x8B6410, "4883ec2889d04189d131d24989c8f7b1" },
      { 0x10CB230, "415641554154555756534881ecd00100" },
      { 0x10CD560, "4157415641554154555756534881ec08010000" },
      { 0xE431E0, "4157415641554154555756534883ec28" },
      { 0x1B24D70, "5756534883ec20488d42ff4889d34831" },
      { 0x1B24C70, "4883ec28ff15eeb35400904883c428c3" },
      0x1198, 0x1E3F3E0,
      { 0xD90857, 0xDFAD00 }, { 0xDFAD00, "555756534883ec58c5f811742440c5c9" }, true,
      { 0x109FAEE, 0xEC6050 }, { 0xEC6050, "4157415641554154555756534881ecb8040000" },
      0x1D70, 0xD00, { 0x1B1483, "488b80701d0000488bb8080d00004885ff7424488b98000d0000" }, 0x108,
      0xE4A0, 0xE4B8, 0xE4D0, 0xE500, 0xF950, 0x10010, 0x11A54, 0x125A0, 0x23CE0,
      { 0xD9042B, 0xD73E50 },
      { 0x662960, "4157b85817000041564155415455575653" }, { 0xD6A050, "4157415641554154555756534881eca8020000488b7908" }, { 0x567CF0, "4157b81815000041564155415455575653" }, { 0x5633E0, "4154555756534883ec204c8b61204889d5" } },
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
