#include "bc7.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace {

// Which of two parts (a bit) or of three (two bits) each pixel is in, from the first one on; and in the parts after the first one the pixel
// whose place between the two colours has a bit less, as it is always nearer to the first of them.
constexpr uint16_t TWO[64] = {
    0xCCCC, 0x8888, 0xEEEE, 0xECC8, 0xC880, 0xFEEC, 0xFEC8, 0xEC80, 0xC800, 0xFFEC, 0xFE80, 0xE800, 0xFFE8, 0xFF00, 0xFFF0, 0xF000,
    0xF710, 0x008E, 0x7100, 0x08CE, 0x008C, 0x7310, 0x3100, 0x8CCE, 0x088C, 0x3110, 0x6666, 0x366C, 0x17E8, 0x0FF0, 0x718E, 0x399C,
    0xAAAA, 0xF0F0, 0x5A5A, 0x33CC, 0x3C3C, 0x55AA, 0x9696, 0xA55A, 0x73CE, 0x13C8, 0x324C, 0x3BDC, 0x6996, 0xC33C, 0x9966, 0x0660,
    0x0272, 0x04E4, 0x4E40, 0x2720, 0xC936, 0x936C, 0x39C6, 0x639C, 0x9336, 0x9CC6, 0x817E, 0xE718, 0xCCF0, 0x0FCC, 0x7744, 0xEE22};
constexpr uint32_t THREE[64] = {
    0xAA685050, 0x6A5A5040, 0x5A5A4200, 0x5450A0A8, 0xA5A50000, 0xA0A05050, 0x5555A0A0, 0x5A5A5050, 0xAA550000, 0xAA555500, 0xAAAA5500, 0x90909090,
    0x94949494, 0xA4A4A4A4, 0xA9A59450, 0x2A0A4250, 0xA5945040, 0x0A425054, 0xA5A5A500, 0x55A0A0A0, 0xA8A85454, 0x6A6A4040, 0xA4A45000, 0x1A1A0500,
    0x0050A4A4, 0xAAA59090, 0x14696914, 0x69691400, 0xA08585A0, 0xAA821414, 0x50A4A450, 0x6A5A0200, 0xA9A58000, 0x5090A0A8, 0xA8A09050, 0x24242424,
    0x00AA5500, 0x24924924, 0x24499224, 0x50A50A50, 0x500AA550, 0xAAAA4444, 0x66660000, 0xA5A0A5A0, 0x50A050A0, 0x69286928, 0x44AAAA44, 0x66666600,
    0xAA444444, 0x54A854A8, 0x95809580, 0x96969600, 0xA85454A8, 0x80959580, 0xAA141414, 0x96960000, 0xAAAA1414, 0xA05050A0, 0xA0A5A5A0, 0x96000000,
    0x40804080, 0xA9A8A9A8, 0xAAAAAA44, 0x2A4A5254};
constexpr uint8_t SECOND_OF_TWO[64] = {15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2,  8,  2,  2,  8,
                                       8,  15, 2,  8,  2,  2,  8,  8,  2,  2,  15, 15, 6,  8,  2,  8,  15, 15, 2,  8,  2,  2,
                                       2,  15, 15, 6,  6,  2,  6,  8,  15, 15, 2,  2,  15, 15, 15, 15, 15, 2,  2,  15};
constexpr uint8_t SECOND_OF_THREE[64] = {3,  3, 15, 15, 8, 3, 15, 15, 8,  8, 6,  6,  6, 5, 3,  3, 3, 3,  8,  15, 3,  3,
                                         6,  10, 5, 8,  8, 6, 8,  5,  15, 15, 8, 15, 3, 5, 6,  10, 8, 15, 15, 3, 15, 5,
                                         15, 15, 15, 15, 3, 15, 5, 5, 5,  8,  5, 10, 5, 10, 8, 13, 15, 12, 3, 3};
constexpr uint8_t THIRD_OF_THREE[64] = {15, 8,  8, 3,  15, 15, 3, 8,  15, 15, 15, 15, 15, 15, 15, 8,  15, 8,  15, 3,  15, 8,
                                        15, 8,  3, 15, 6,  10, 15, 15, 10, 8, 15, 3,  15, 10, 10, 8,  9,  10, 6,  15, 8,  15,
                                        3,  6,  6, 8,  15, 3,  15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 3,  15, 15, 8};
// How far between them, of 64, by how many bits say it.
constexpr uint8_t FAR_2[] = {0, 21, 43, 64}, FAR_3[] = {0, 9, 18, 27, 37, 46, 55, 64},
                  FAR_4[] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

// The eight ways a square can be written: how many parts; the bits for which parts, which channel is swapped with the alpha, which of the two
// places is the colour's; those of a channel of a colour and of an alpha; a last bit for each of the colours, or for both of a part; the places.
struct Way { uint8_t parts, which, swap, choice, colour, alpha, own_last, shared_last, place, second_place; };
constexpr Way WAYS[8] = {{3, 4, 0, 0, 4, 0, 1, 0, 3, 0}, {2, 6, 0, 0, 6, 0, 0, 1, 3, 0}, {3, 6, 0, 0, 5, 0, 0, 0, 2, 0}, {2, 6, 0, 0, 7, 0, 1, 0, 2, 0},
                         {1, 0, 2, 1, 5, 6, 0, 0, 2, 3}, {1, 0, 2, 0, 7, 8, 0, 0, 2, 2}, {1, 0, 0, 0, 7, 7, 1, 0, 4, 0}, {2, 6, 0, 0, 5, 5, 1, 0, 2, 0}};

int far_from_first(int bits, uint32_t place) { return bits == 2 ? FAR_2[place] : bits == 3 ? FAR_3[place] : FAR_4[place]; }

}  // namespace

void bc7::square(const uint8_t* bytes, uint32_t to[SIDE * SIDE]) {
    constexpr int ALL = SIDE * SIDE;
    std::fill_n(to, ALL, 0u);
    if (!bytes[0]) return;                        // (no way of writing it: nothing)
    const int kind = std::countr_zero(bytes[0]);
    const Way& way = WAYS[kind];
    uint64_t low, high;
    memcpy(&low, bytes, 8);
    memcpy(&high, bytes + 8, 8);
    int at = kind + 1;
    const auto next = [&](int bits) -> uint32_t {
        if (!bits) return 0;
        const uint64_t from = at >= 64 ? high >> (at - 64) : at ? low >> at | high << (64 - at) : low;
        at += bits;
        return static_cast<uint32_t>(from) & ((1u << bits) - 1);
    };
    const uint32_t which = next(way.which), swap = next(way.swap), choice = next(way.choice);
    // The two colours of each part.
    const int ends = way.parts * 2;
    uint32_t end[6][4];
    for (int c = 0; c < 3; ++c)
        for (int i = 0; i < ends; ++i) end[i][c] = next(way.colour);
    for (int i = 0; i < ends; ++i) end[i][3] = next(way.alpha);
    uint32_t last[6] = {};
    for (int i = 0; i < ends; ++i) last[i] = way.own_last ? next(1) : way.shared_last ? (i % 2 ? last[i - 1] : next(1)) : 0;
    for (int i = 0; i < ends; ++i)
        for (int c = 0; c < 4; ++c) {
            int bits = c < 3 ? way.colour : way.alpha;
            uint32_t v = end[i][c];
            if (!bits) {
                end[i][c] = 255;
                continue;
            }
            if (way.own_last || way.shared_last) v = v << 1 | last[i], ++bits;
            v <<= 8 - bits;
            end[i][c] = v | v >> bits;
        }
    // Where each pixel is between them.
    int part[ALL];
    uint32_t place[2][ALL] = {};
    for (int i = 0; i < ALL; ++i) {
        part[i] = way.parts == 2 ? TWO[which] >> i & 1 : way.parts == 3 ? static_cast<int>(THREE[which] >> 2 * i & 3) : 0;
        const bool less = !i || (way.parts == 2 && i == SECOND_OF_TWO[which]) || (way.parts == 3 && (i == SECOND_OF_THREE[which] || i == THIRD_OF_THREE[which]));
        place[0][i] = next(way.place - less);
    }
    if (way.second_place)
        for (int i = 0; i < ALL; ++i) place[1][i] = next(way.second_place - !i);
    for (int i = 0; i < ALL; ++i) {
        int colour = far_from_first(way.place, place[0][i]), alpha = way.second_place ? far_from_first(way.second_place, place[1][i]) : colour;
        if (choice) std::swap(colour, alpha);
        uint32_t v[4];
        for (int c = 0; c < 4; ++c) {
            const auto far = static_cast<uint32_t>(c < 3 ? colour : alpha);
            v[c] = ((64 - far) * end[part[i] * 2][c] + far * end[part[i] * 2 + 1][c] + 32) >> 6;
        }
        if (swap) std::swap(v[3], v[swap - 1]);
        to[i] = v[3] << 24 | v[0] << 16 | v[1] << 8 | v[2];
    }
}
