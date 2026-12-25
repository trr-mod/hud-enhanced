#include "enemy_bar.h"

#include <algorithm>

namespace {

// Nine lines from top to bottom: the frame, a dark one, five for what is in it, a dark one, the frame.
constexpr int LINES = 9, FIRST = 2, INSIDE = 5;
int edge(int line, int h) { return line <= LINES / 2 ? line * h / LINES : h - (LINES - line) * h / LINES; }   // where it begins: the same from either side

constexpr uint32_t DARK = 0xFF4C504C, LIGHT = 0xFF748474;   // the frame, above and on the left, and below and on the right
constexpr uint32_t OLD[INSIDE] = {0xFF78240C, 0xFFB04020, 0xFF78240C, 0xFF551908, 0xFF271306};
// New graphics: one colour, a lighter line in it; over it a shade that goes from the first of these to the second in each line, of 255 parts;
// and what is behind it can be seen where the bar is empty.
constexpr uint32_t NEW = 0xFFA03010, NEW_LINE = 0xFFB04020;
constexpr int BRIGHT = 1;
constexpr int SHADE[INSIDE][2] = {{0x5F, 0x1F}, {0, 0}, {0x1F, 0x5F}, {0x5F, 0x8F}, {0x8F, 0x9F}};
constexpr uint32_t EMPTY = 0x9F000000, RIM = 0xCF000000;

uint32_t shaded(uint32_t c, int by) {             // black over it, by of 255 parts; premultiplied
    uint32_t out = 0;
    for (int i = 0; i < 24; i += 8) out |= (c >> i & 0xFF) * static_cast<uint32_t>(255 - by) / 255 << i;
    return out | (static_cast<uint32_t>(by) + (c >> 24) * static_cast<uint32_t>(255 - by) / 255) << 24;
}

}  // namespace

void draw_enemy_bar(const Picture& p, int part, bool new_graphics) {
    const int rim = std::max(1, edge(1, p.h)), in = std::max(rim + 1, edge(FIRST, p.h)), wide = p.w - 2 * in;
    const int full = part > 0 ? std::max(1, wide * part / 1000) : 0;
    for (int y = 0; y < p.h; ++y) {
        uint32_t* const to = p.pix + static_cast<size_t>(y) * p.w;
        const int line = [&] { int l = 0; while (l + 1 < LINES && y >= edge(l + 1, p.h)) ++l; return l - FIRST; }();
        const bool inside = line >= 0 && line < INSIDE && y >= in && y < p.h - in;
        uint32_t filled = 0, empty = 0xFF000000;
        if (inside && new_graphics) {
            const int from = edge(line + FIRST, p.h), high = edge(line + FIRST + 1, p.h) - from;
            const int by = SHADE[line][0] + (SHADE[line][1] - SHADE[line][0]) * (2 * (y - from) + 1) / (2 * high);
            filled = shaded(line == BRIGHT ? NEW_LINE : NEW, by);
            empty = shaded(EMPTY, by);
        } else if (inside) {
            filled = OLD[line];
        }
        for (int x = 0; x < p.w; ++x) {
            if (y >= p.h - rim) to[x] = LIGHT;
            else if (y < rim || x < rim) to[x] = DARK;
            else if (x >= p.w - rim) to[x] = LIGHT;
            else if (!inside || x < in || x >= p.w - in) to[x] = new_graphics ? RIM : 0xFF000000;
            else to[x] = x - in < full ? filled : empty;
        }
    }
}
