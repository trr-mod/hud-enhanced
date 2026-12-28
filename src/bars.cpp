#include "bars.h"

#include <windows.h>

#include <algorithm>
#include <atomic>

extern "C" {   // for air_hook
uint32_t g_bars_seen = 0;                         // since the picture before. The game's thread
void* g_air_rest = nullptr;
}

namespace bars {

namespace {

constexpr uint32_t ENEMY = 1u << tomb::BARS;      // bit n: the bar n of the game; then those of the enemies

std::atomic<uint32_t> g_shown{0};
std::atomic<bool> g_known{false}, g_pictures{false};
std::atomic<ULONGLONG> g_last{0};                 // when the last picture was
void (*g_picture)() = nullptr;

// The game's functions, each called as often as its bar is drawn. What they are given and return goes through as it is.
using Fn = int64_t (*)(int64_t, int64_t, int64_t, int64_t);
Fn g_bar[tomb::BARS], g_enemy;

template <int N> int64_t bar_hook(int64_t a, int64_t b, int64_t c, int64_t d) {
    if (N != tomb::AMMO) {
        g_bars_seen |= 1u << N;
        return g_bar[N](a, b, c, d);
    }
    // The ammo comes first in every picture, shown or not: the one before is complete. (While a menu stops the game nothing changes.)
    g_shown = g_bars_seen;
    g_last = GetTickCount64();
    g_picture();
    const int64_t written = g_bar[N](a, b, c, d);
    g_bars_seen = static_cast<int32_t>(written) ? 1u << N : 0;
    return written;
}
int64_t enemy_hook(int64_t value, int64_t index, int64_t c, int64_t d) {
    if (const auto i = static_cast<uint32_t>(index); i < tomb::ENEMIES) g_bars_seen |= ENEMY << i;
    return g_enemy(value, index, c, d);
}
// Not at the beginning of the function but after its first instruction, which has kept a register on the stack: so it cannot be a
// function of its own, and only takes note.
static_assert(1u << tomb::AIR == 2);
__attribute__((naked)) void air_hook() {
    asm("orl $2, g_bars_seen(%rip)\n"
        "jmpq *g_air_rest(%rip)\n");
}

int end(Corner c, uint32_t of) {                  // the lowest of these
    const int g = tomb::new_graphics();
    int low = 0;
    for (int i = 0; i < tomb::BARS; ++i)
        if (const auto& b = tomb::now->bars[i]; of >> i & 1) low = std::max<int>(low, (c == LEFT ? b.left : b.right)[g]);
    return low;
}

}  // namespace

void init(void (*picture)()) {
    g_picture = picture;
    static constexpr Fn hooks[tomb::BARS] = {bar_hook<tomb::HEALTH>, nullptr, bar_hook<tomb::DASH>, bar_hook<tomb::COLD>, bar_hook<tomb::AMMO>};
    const auto hook = [](const tomb::Entry& e, Fn fn, Fn* original) {
        return tomb::hook(e, reinterpret_cast<void (*)()>(fn), reinterpret_cast<void**>(original));
    };
    // The ammo first: it also says when there is a picture, whatever becomes of the others.
    const bool pictures = hook(tomb::now->bars[tomb::AMMO].draw, hooks[tomb::AMMO], &g_bar[tomb::AMMO]);
    bool ok = pictures && hook(tomb::now->enemy_bar, enemy_hook, &g_enemy) && tomb::hook(tomb::now->bars[tomb::AIR].draw, air_hook, &g_air_rest);
    for (int i = 0; i < tomb::AMMO; ++i)
        if (const auto& b = tomb::now->bars[i]; hooks[i] && b.draw.rva) ok = ok && hook(b.draw, hooks[i], &g_bar[i]);
    g_pictures = pictures;
    g_known = ok;
    if (!ok) trml::log("another mod is where the bars are drawn: they have no numbers, and the information keeps clear of where they can be also as Dynamic");
    if (!pictures) trml::log("and it is where the ammo is drawn: no damage, no health above the enemies, no frames per second");
}

bool known() { return g_known; }

bool pictures() { return g_pictures; }

bool alive() { return GetTickCount64() - g_last < 250; }

bool shown(int bar) { return g_known && alive() && g_shown >> bar & 1; }

TrmlRect place(int bar, int w, int h) {
    const auto px = [h](int lines) { return lines * h / tomb::HUD_LINES; };
    const int width = px(tomb::BAR_WIDTH), height = px(tomb::BAR_HEIGHT);
    if (bar >= tomb::BARS) return {(w - width) / 2, px(tomb::ENEMY_LINE - tomb::ENEMY_STEP * (bar - tomb::BARS)), width, height};
    const auto& b = tomb::now->bars[bar];
    const int g = tomb::new_graphics();
    return {b.left[g] ? px(tomb::BAR_EDGE) : w - px(tomb::BAR_EDGE) - width, px(std::max(b.left[g], b.right[g]) - tomb::BAR_HEIGHT), width, height};
}

int shown_end(Corner c) { return end(c, g_shown); }

int shown_enemies() {
    const uint32_t now = g_shown;
    for (int i = tomb::ENEMIES - 1; i >= 0; --i)
        if (now & ENEMY << i) return tomb::ENEMY_LINE - tomb::ENEMY_STEP * i;
    return tomb::HUD_LINES;
}

int most_end(Corner c) { return end(c, (1u << tomb::AMMO) - 1); }

int ammo_room() { return tomb::now->bars[tomb::AMMO].right[tomb::new_graphics()] ? tomb::now->ammo_room : 0; }

Low most_low() {
    const int ends = tomb::new_graphics() ? 0 : tomb::now->ammo_low;
    return ends ? Low{ends - tomb::AMMO_HEIGHT, ends} : Low{tomb::HUD_LINES, tomb::HUD_LINES};
}

int shown_low() { return g_shown >> tomb::AMMO & 1 ? most_low().begins : tomb::HUD_LINES; }

}  // namespace bars
