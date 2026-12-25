// What the mod knows of each game: addresses in its DLL (offsets from where it is loaded). For Steam build 25209630: tomb1.dll with
// SHA-256 979990f9...1687, tomb2.dll with c91e8fe7...3d1a, tomb3.dll with 067a1861...2e30; the loader starts no mod with any other.
#pragma once
#include <cstdint>

#include "../sdk/trml.hpp"

namespace tomb {

// The exe's table of callbacks and shared fields.
constexpr uint32_t IFACE_LEVEL     = 0x340;       // int32: the level loaded
constexpr uint32_t IFACE_WHOLE_TICKS = 0x374;     // int32: not 0 = things are drawn where the last tick left them, not between two of them
constexpr uint32_t IFACE_FLAGS     = 0x854;       // uint8: bit 0 = the new graphics, where the bars and the ammo have other places
constexpr uint32_t IFACE_CHALLENGE = 0xA94;       // uint32: bit 0 = a challenge is on
constexpr uint32_t IFACE_TOUGHNESS = 0x9E9;       // uint8: which of the scales the challenge has chosen for what enemies can take

// LARA_INFO
constexpr uint32_t INFO_AIR    = 0x16;            // int16: at most MOST_AIR, or LONG_AIR in some challenges
constexpr uint32_t INFO_SPRINT = 0x34;            // int16, III: what is left of her sprint
constexpr uint32_t INFO_WARMTH = 0x36;            // int16, III: what is left of it in icy water
constexpr uint32_t INFO_TARGET = 0xF0;            // ITEM*: what her guns point at
constexpr int MOST_AIR = 0x708, LONG_AIR = 0xA8C, MOST_SPRINT = 120, MOST_WARMTH = 0x258;
// ITEM
constexpr uint32_t ITEM_STRIDE    = 0xE50;
constexpr uint32_t ITEM_OBJECT    = 0x10;         // int16
constexpr uint32_t ITEM_ANIM      = 0x18;         // int16: its animation
constexpr uint32_t ITEM_FRAME     = 0x1A;         // int16: its frame, counted with those of all the animations before
constexpr uint32_t ITEM_ROOM      = 0x1C;         // int16
constexpr uint32_t ITEM_NEXT_ITEM = 0x1E;         // int16: the next one in the room
constexpr uint32_t ITEM_SPEED     = 0x22;         // int16: along the ground, in a tick
constexpr uint32_t ITEM_HITPOINTS = 0x26;         // int16: under 1 = dead, and GONE a little later
constexpr uint32_t ITEM_PHASE     = 0x40;         // int16, Tony's (III): 2 = he can be hurt
constexpr uint32_t ITEM_CREATURE  = 0x50;         // CREATURE* of an enemy that has been set off; null: not yet
constexpr uint32_t ITEM_POS       = 0x58;         // int32 x, y, z; y grows downward
constexpr uint32_t ITEM_TURN      = 0x66;         // uint16: which way it faces, 0x10000 all around
constexpr uint32_t ITEM_POS_BEFORE = 0x6C;        // the same as ITEM_POS, a tick before
constexpr uint32_t ITEM_FLAGS     = 0x1E4;        // uint16
constexpr uint16_t ITEM_ACTIVE    = 0x01;         // it has been set off
constexpr uint16_t ITEM_INVISIBLE = 0x06;         // these two bits
constexpr uint16_t ITEM_HIT       = 0x10;         // it has just been hit
constexpr int16_t  GONE           = -0x4000;
constexpr uint32_t CREATURE_FLAGS = 0x10;         // uint8, III
constexpr uint8_t  CREATURE_HURT  = 0x10;         // Lara has hurt it
// OBJECT_INFO, one for each kind of item
constexpr uint32_t OBJECT_STRIDE    = 0x900;
constexpr uint32_t OBJECT_HITPOINTS = 0x4A;       // int16: what one begins with
constexpr uint32_t OBJECT_FLAGS     = 0x56;       // uint16, bit 1: it is alive
constexpr int16_t  TR1_DOUBLE = 6, TR2_DRAGON = 22, TR2_SKIDOO = 51 /* the armed one */, TR2_MONK = 53, TR2_MONK_2 = 54,
                   TR3_SOLDIER = 37 /* of the Crash Site */, TR3_FLAMES = 50 /* with a flamethrower */, TR3_SOPHIA = 57, TR3_PRISONER = 62, TR3_TONY = 73, TR3_CRYSTAL = 180;
constexpr int      TR3_METEORITE_CAVERN = 19;     // the level
// ANIM
constexpr uint32_t ANIM_STRIDE = 0x28;
constexpr uint32_t ANIM_FIRST  = 0x14, ANIM_LAST = 0x16;    // int16: its frames
// ROOM
constexpr uint32_t ROOM_SIZE      = 0xA8;
constexpr uint32_t ROOM_SECTORS   = 0x10;         // SECTOR*: ROOM_NX * ROOM_NZ of them
constexpr uint32_t ROOM_NZ        = 0x3C, ROOM_NX = 0x3E;   // int16
constexpr uint32_t ROOM_ITEM_LIST = 0x60;         // int16: the first item in the room, -1 none
constexpr uint32_t SECTOR_STRIDE  = 0x0C;         // it begins with a uint16: where the words about it are in the level's floor data, 0 none
// A place in the level, as the game's functions take it.
struct Point { int32_t x, y, z; int16_t room; };
// One of the big enemies whose bars are shown.
struct Boss { uint8_t* item; int32_t ticks, percent, before; };   // ticks: for how long still
static_assert(sizeof(Boss) == 0x18);

constexpr int TICKS = 30;                         // a second
constexpr int BLOCK = 1024;                       // how long a square of the level is

// A place in the game's code where the mod comes in, and the whole instructions that are there.
struct Entry { uint32_t rva; uint8_t bytes[13], size; };   // rva 0: not in this game

// What the game writes in the upper corners while one plays, in its lines (the screen has HUD_LINES), and the functions that do it.
constexpr int HUD_LINES = 240;
constexpr int ENEMY_LINE = 218, ENEMY_STEP = 14, ENEMIES = 4;   // the bars of the big enemies, at the bottom in the middle: where the first one begins, the others above it
constexpr int AMMO_HEIGHT = 16;                   // no more than that, with a little room above it
constexpr int BAR_WIDTH = 104, BAR_HEIGHT = 9, BAR_EDGE = 6;    // any bar; in the upper corners, how far it is from the side of the screen
enum { HEALTH, AIR, DASH, COLD, AMMO, BARS };
struct Bar {
    Entry   draw;                                 // called when it is drawn; that of the ammo always, int (): 1 = it is written.
                                                  // That of the air is its second instruction: the first one is where the cheats mod comes in
    uint8_t left[2], right[2];                    // where it ends, 0: not in this corner. [1]: with the new graphics
};

// What else the mod reads of the level, and some functions of the game that only tell something.
struct World {
    uint32_t lara_item;                           // ITEM*, null between levels
    uint32_t lara_info;                           // LARA_INFO
    uint32_t most_health;                         // uint16 (): 1000, or what a challenge makes of it
    uint32_t modifier;                            // uint8 (int): is this one of the challenge on; 4: LONG_AIR
    uint32_t bosses;                              // Boss[ENEMIES]
    uint32_t toughness;                           // int16[]: percent, by IFACE_TOUGHNESS
    // The camera of the picture, as the game's drawing uses it.
    uint32_t view;                                // int32[3][4]: the rotation in 1/16384, and in the last column where it is
    uint32_t fov, fov_before;                     // float: the tangent of half the height it sees, now and in the tick before
    uint32_t frame_frac;                          // int32 0..256: how far the picture is from that tick to this one
    uint32_t camera;                              // Point
    // The level.
    uint32_t room_count;                          // int16
    uint32_t rooms;                               // ROOM*
    uint32_t items;                               // ITEM*
    uint32_t objects;                             // OBJECT_INFO[]
    uint32_t anims;                               // ANIM*, of all the kinds of items one after the other
    uint32_t bounds;                              // int16* (ITEM*): the box around it as it is posed: x from, to, y from, to, z from, to
    uint32_t sight;                               // int (Point* from, Point* to): 1 = nothing of the level is between; `to` is changed
};

// What the game counts for its statistics, and how many there are in a level.
struct Counts {
    uint32_t secrets;                             // uint16: a bit for each one found
    uint32_t pickups;                             // uint8
    uint32_t kills;                               // uint32: whom Lara's weapons have killed. How many there are, no game says
    uint32_t secrets_of;                          // I: int8[], III: int16[], by level; II: uint16, of this level
    uint32_t pickups_of;                          // int8[], by level
    uint32_t floor_data;                          // uint16*
    uint32_t crystals;                            // int32, III: those found; 0: the game has none to collect. How many there are, it does not say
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
    int      ammo_low;                            // where it ends when it is written at the bottom of the screen: with the old graphics; 0: never
    World    world;
    Counts   counts;
    uint32_t letters;                             // the tables of its letters: font.cpp knows what is where in them, the same in all three
};

inline constexpr Game TR1 = {
    0, 0x420D70, 0x4F4BEA, 0x4F4BD0, 19, 16, 16, 19,
    {{0x17787, {0xB8, 0x01, 0x00, 0x00, 0x00, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 13}, {}},
    {{{0x70BA0, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0x71305, {0x48, 0x89, 0x6C, 0x24, 0x18}, 5}, {0, 17}, {31, 0}}, {}, {},
     {{0x1B5C0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {40, 40}}},
    {0x70810, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 56, 0,
    {0x33EA90, 0x33E8E0, 0x5AE40, 0x76240, 0x12CF50, 0x127140, 0x2CB920, 0x314B48, 0x314304, 0x2CB8D8, 0x420C40, 0x420C30, 0x420D68, 0x420D78, 0x420DA0, 0x420D80, 0x553E0, 0x59760},
    {0x4F4BE4, 0x4F4BE6, 0x4F4BDC, 0xC7708, 0xC76F0, 0x420A60, 0}, 0xCF740};

inline constexpr Game TR2 = {
    1, 0x434EB0, 0x532D46, 0x532D2C, 23, 19, 19, 23,
    {{0x271CA, {0x8B, 0xC3, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 10}, {0x27247, {0x8B, 0xC3, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 10}},
    {{{0xA1E00, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0xA2565, {0x48, 0x89, 0x6C, 0x24, 0x18}, 5}, {0, 17}, {31, 0}}, {}, {},
     {{0x365F0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {54, 40}}},
    {0xA1A70, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 56, 0,
    {0x37CBB0, 0x37CA00, 0x8C340, 0xBC8F0, 0x16B2C0, 0x165720, 0x309A20, 0x352C68, 0x352424, 0x309A58, 0x434E20, 0x434D30, 0x45EEE0, 0x532700, 0x45EF00, 0x45EEE8, 0x86900, 0x8ABB0},
    {0x532D40, 0x532D42, 0x532D38, 0x13FEA8, 0xFAC88, 0x434B58, 0}, 0x102D60};

inline constexpr Game TR3 = {
    2, 0x496C58, 0x594E54, 0x594E28, 26, 21, 20, 26,
    {{0x3F0C7, {0x41, 0x8B, 0xC5, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 11}, {0x3F10A, {0x41, 0x8B, 0xC5, 0xD3, 0xE0, 0x09, 0x82, 0xA8, 0x0A, 0x00, 0x00}, 11}},
    {{{0xEEDF0, {0x48, 0x89, 0x5C, 0x24, 0x10}, 5}, {}, {17, 17}}, {{0xEF755, {0x48, 0x89, 0x6C, 0x24, 0x18}, 5}, {0, 17}, {31, 0}},
     {{0xEFC50, {0x40, 0x55, 0x48, 0x81, 0xEC, 0xA0}, 9}, {}, {45, 31}}, {{0xEFF10, {0x40, 0x55, 0x48, 0x81, 0xEC, 0xA0}, 9}, {0, 31}, {59, 0}},
     {{0x49FE0, {0x48, 0x81, 0xEC, 0x88}, 7}, {}, {0, 54}}},   // (with the old graphics the ammo is at the bottom right: ammo_low)
    {0xEEA60, {0x4C, 0x8B, 0xDC, 0x55, 0x48, 0x83, 0xEC, 0x60}, 8}, 66, 204,
    {0x3D6AD0, 0x3D6920, 0xF3FF0, 0x10D000, 0x1C4D70, 0x1BF3E0, 0x363960, 0x398B68, 0x398324, 0x363904, 0x496C80, 0x495E30, 0x496D00, 0x4C0D28, 0x4C0D40, 0x4C0D30, 0xD0730, 0xD4BE0},
    {0x594E3C, 0x594E3E, 0x594E34, 0x14ADE0, 0x14AE18, 0x495C58, 0x594E20}, 0x153680};

constexpr const Game& game(uint32_t bit) { return bit == TRML_GAME_TR3 ? TR3 : bit == TRML_GAME_TR2 ? TR2 : TR1; }

inline const Game* now = &TR1;                    // the one that runs, and where its DLL is: set once, as the mod starts
inline uint8_t* base = nullptr;
template <class T> T& at(uint32_t rva) { return *reinterpret_cast<T*>(base + rva); }
template <class T> T& field(uint8_t* of, uint32_t offset) { return *reinterpret_cast<T*>(of + offset); }
template <class F, class... A> auto call(uint32_t rva, A... a) { return reinterpret_cast<F*>(base + rva)(a...); }   // the game's thread only

inline int level() {                              // the one being played; 0: at home, or none. Any thread
    const uint8_t* const table = at<uint8_t* volatile>(now->iface);
    return table ? *reinterpret_cast<const volatile int32_t*>(table + IFACE_LEVEL) : -1;
}
inline bool new_graphics() { return at<uint8_t* volatile>(now->iface)[IFACE_FLAGS] & 1; }   // the player can change it at any time. Any thread
inline bool has_plus(int level) { return level < now->no_plus_first || level > now->no_plus_last; }
inline bool is_plus(int level) { return at<volatile uint8_t>(now->plus) && has_plus(level); }   // of the one being played. Any thread

// In mod_init. fn is jumped to; *original goes on with the instructions of the entry and the rest of the game's code.
inline bool hook(const Entry& e, void (*fn)(), void** original) {
    return trml::detail::host->hook(trml::detail::self, e.rva, e.bytes, e.size, reinterpret_cast<const void*>(fn), original) != 0;
}

}  // namespace tomb
