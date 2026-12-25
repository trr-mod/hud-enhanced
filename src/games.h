// What the mod knows of each game: addresses in its DLL (offsets from where it is loaded). For Steam build 25209630: tomb1.dll with
// SHA-256 979990f9...1687, tomb2.dll with c91e8fe7...3d1a, tomb3.dll with 067a1861...2e30; the loader starts no mod with any other.
#pragma once
#include <cstdint>

#include "../sdk/trml.hpp"

namespace tomb {

// The exe's table of callbacks and shared fields.
constexpr uint32_t IFACE_LEVEL     = 0x340;       // int32: the level loaded
constexpr uint32_t IFACE_FLAGS     = 0x854;       // uint8: bit 0 = the new graphics, where the bars and the ammo have other places
constexpr uint32_t IFACE_CHALLENGE = 0xA94;       // uint32: bit 0 = a challenge is on

constexpr int TICKS = 30;                         // a second

// A place in the game's code where the mod comes in, and the whole instructions that are there.
struct Entry { uint32_t rva; uint8_t bytes[13], size; };   // rva 0: not in this game

// What the game writes in the upper corners while one plays, in its lines (the screen has HUD_LINES), and the functions that do it.
constexpr int HUD_LINES = 240;
constexpr int ENEMY_LINE = 218, ENEMY_STEP = 14, ENEMIES = 4;   // the bars of the big enemies, at the bottom in the middle: where the first one begins, the others above it
enum { HEALTH, AIR, DASH, COLD, AMMO, BARS };
struct Bar {
    Entry   draw;                                 // called when it is drawn; that of the ammo always, int (): 1 = it is written.
                                                  // That of the air is its second instruction: the first one is where the cheats mod comes in
    uint8_t left[2], right[2];                    // where it ends, 0: not in this corner. [1]: with the new graphics
};

struct Game {
    int      index;                               // from 0
    uint32_t iface;                               // the exe's table
    uint32_t plus;                                // uint8: New Game+
    uint32_t level_timer;                         // int32: ticks played in this level; saved with the game
    int      levels, bonus;                       // how many; the first of the bonus ones
    int      no_plus_first, no_plus_last;         // the levels where New Game+ does not count
    // Where the game writes down that a level has been completed, for Challenge Mode: its bit into IFACE_COMPLETED. It comes here
    // only after a level played to its end, not when Level Select leaves it or starts it again. rcx is the level, from 0; rax is free.
    // In II and III one is for the last level of an adventure (its credits) and one for the others.
    Entry    completed[2];
    Bar      bars[BARS];
    Entry    enemy_bar;                           // void (int value, int index, int)
    int      ammo_room;                           // how far from the right edge the ammo can reach, in lines: 9999 A, in III 120/4
};

inline constexpr Game TR1 = {
    0, 0x420D70, 0x4F4BEA, 0x4F4BD0, 19, 16, 16, 19,
    {{0x17787, {0xB8, 0x01, 0x00, 0x00, 0x00, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 13}, {}},
    {{{0x70BA0, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0x71305, {0x48, 0x89, 0x6C, 0x24, 0x18}, 5}, {0, 17}, {31, 0}}, {}, {},
     {{0x1B5C0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {40, 40}}},
    {0x70810, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 56};

inline constexpr Game TR2 = {
    1, 0x434EB0, 0x532D46, 0x532D2C, 23, 19, 19, 23,
    {{0x271CA, {0x8B, 0xC3, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 10}, {0x27247, {0x8B, 0xC3, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 10}},
    {{{0xA1E00, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0xA2565, {0x48, 0x89, 0x6C, 0x24, 0x18}, 5}, {0, 17}, {31, 0}}, {}, {},
     {{0x365F0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {54, 40}}},
    {0xA1A70, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 56};

inline constexpr Game TR3 = {
    2, 0x496C58, 0x594E54, 0x594E28, 26, 21, 20, 26,
    {{0x3F0C7, {0x41, 0x8B, 0xC5, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 11}, {0x3F10A, {0x41, 0x8B, 0xC5, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 11}},
    {{{0xEEDF0, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0xEF755, {0x48, 0x89, 0x6C, 0x24, 0x18}, 5}, {0, 17}, {31, 0}},
     {{0xEFC50, {0x40, 0x55, 0x48, 0x81, 0xEC, 0xA0}, 9}, {}, {45, 31}}, {{0xEFF10, {0x40, 0x55, 0x48, 0x81, 0xEC, 0xA0}, 9}, {0, 31}, {59, 0}},
     {{0x49FE0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {0, 54}}},   // (with the old graphics the ammo is at the bottom right, above the clock)
    {0xEEA60, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 66};

constexpr const Game& game(uint32_t bit) { return bit == TRML_GAME_TR3 ? TR3 : bit == TRML_GAME_TR2 ? TR2 : TR1; }

inline const Game* now = &TR1;                    // the one that runs, and where its DLL is: set once, as the mod starts
inline uint8_t* base = nullptr;
template <class T> T& at(uint32_t rva) { return *reinterpret_cast<T*>(base + rva); }

inline bool has_plus(int level) { return level < now->no_plus_first || level > now->no_plus_last; }
inline bool is_plus(int level) { return at<volatile uint8_t>(now->plus) && has_plus(level); }   // of the one being played. Any thread

// In mod_init. fn is jumped to; *original goes on with the instructions of the entry and the rest of the game's code.
inline bool hook(const Entry& e, void (*fn)(), void** original) {
    return trml::detail::host->hook(trml::detail::self, e.rva, e.bytes, e.size, reinterpret_cast<const void*>(fn), original) != 0;
}

}  // namespace tomb
