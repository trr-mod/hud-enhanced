#include "health.h"

#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>

#include "bars.h"
#include "games.h"
#include "items.h"
#include "sections.h"
#include "text.h"

namespace {

trml::Value on;
bool wanted() { return on && sections::shown(sections::BARS); }

// ---- the numbers on the screen (the game adds them, the loader's thread for the views shows them) ----

constexpr ULONGLONG LIFE = 1800, FADES = 1300;    // ms: how long one is there after the last that was added to it; when it begins to fade
constexpr ULONGLONG SAME = 250, MOVES = 90;       // ms: what comes within so long is added to it; how long it takes to make room for a new one
constexpr int MOST = 4, STEPS = 16;               // that many at a time; the steps of the fading
constexpr int GAP = 2, LINE = 11;                 // in the game's lines: from the bar to them, and from one to the next
struct Number {
    int by = 0;                                   // under 0: lost; 0: there is none
    bool last = false;                            // it was all she had
    ULONGLONG born = 0, added = 0;
};
Number g_numbers[MOST];
std::mutex g_lock;

void add(int by, bool last) {
    const ULONGLONG now = GetTickCount64();
    const std::lock_guard hold(g_lock);
    for (Number& n : g_numbers)
        if (n.by && (n.by < 0) == (by < 0) && now - n.added < SAME) {   // (what burns her takes a little in every tick)
            n = {n.by + by, last, n.born, now};
            return;
        }
    *std::min_element(g_numbers, g_numbers + MOST, [](const Number& a, const Number& b) { return a.born < b.born; }) = {by, last, now, now};
}
void forget() {
    const std::lock_guard hold(g_lock);
    for (Number& n : g_numbers) n = {};
}

struct Shown {
    int by = 0, step = 0;
    bool last = false, fresh = false;             // fresh: with the new graphics
    bool operator==(const Shown&) const = default;
} g_shown[MOST];                                  // the views' thread: what is to be drawn, from place to draw

// The newest is beside the bar, those before it one below the other.
template <int N> bool number_place(int w, int h, TrmlRect& r) {
    if (!wanted() || !bars::alive()) return false;
    const ULONGLONG now = GetTickCount64();
    Number n;
    int newer = 0;
    ULONGLONG newest = 0;
    {
        const std::lock_guard hold(g_lock);
        n = g_numbers[N];
        for (const Number& other : g_numbers) {
            if (!other.by || now - other.added >= LIFE) continue;
            newer += other.born > n.born || (other.born == n.born && &other > &g_numbers[N]);
            newest = std::max(newest, other.born);
        }
    }
    const ULONGLONG age = now - n.added;
    if (!n.by || age >= LIFE) return false;
    const TrmlRect bar = bars::place(tomb::HEALTH, w, h);
    const int px = h * (n.last ? 54 : 40) / 1000;
    const double moved = std::min(1.0, static_cast<double>(now - newest) / MOVES), below = newer ? newer - 1 + moved : 0;
    r.w = px * 5;
    r.h = px * 3 / 2;
    r.x = std::max(0, bar.x - GAP * h / tomb::HUD_LINES - r.w);
    r.y = std::max(0, bar.y + bar.h / 2 - r.h / 2 + static_cast<int>(below * LINE * h / tomb::HUD_LINES));
    g_shown[N] = {n.by, age < FADES ? STEPS : 1 + static_cast<int>((LIFE - age) * (STEPS - 1) / (LIFE - FADES)), n.last, tomb::new_graphics()};
    return true;
}
template <int N> bool number_draw(const TrmlFrame& f) {
    static Shown drawn;
    const Shown& s = g_shown[N];
    if (!f.fresh && s == drawn) return false;
    drawn = s;
    memset(f.pixels, 0, static_cast<size_t>(f.w) * f.h * 4);
    const Picture p = {f.pixels, f.w, f.h};
    draw_outlined(p, ((s.by < 0 ? "-" : "+") + std::to_string(std::abs(s.by))).c_str(), f.h * 2 / 3, s.by < 0 ? KILLED : HEALED, ALIGN_RIGHT);
    fade(p, s.step, STEPS);
    return true;
}
template <int... N> void add_views(trml::Mod& mod, std::integer_sequence<int, N...>) {
    (mod.hud(("lara_" + std::to_string(N)).c_str(), {.place = number_place<N>, .draw = number_draw<N>}), ...);
}

// ---- Lara (the game's thread) ----

// Where she was, and as what she moved, when she was last looked at.
struct Pose {
    int32_t at[3] = {};
    int16_t animation = -1;
} g_pose;
Pose pose(uint8_t* lara) {
    Pose p;
    memcpy(p.at, &tomb::field<int32_t>(lara, tomb::ITEM_POS), sizeof p.at);
    p.animation = tomb::field<int16_t>(lara, tomb::ITEM_ANIM);
    return p;
}

// Before her move: is it still the game of the tick before? In another level, or a save that was loaded, she has not lost or got back what is
// different. The level's time goes on by one in every tick; but by more while the inventory is open, where the medipacks are. Then she is still
// where she was.
bool goes_on(uint8_t* lara) {
    static const uint8_t* level = nullptr;
    static int number = -1, timer = 0;
    const int now = tomb::at<const int32_t>(tomb::now->level_timer);
    const int is = *reinterpret_cast<const int32_t*>(tomb::at<const uint8_t*>(tomb::now->iface) + tomb::IFACE_LEVEL);
    const Pose p = pose(lara);
    bool there = p.animation == g_pose.animation;
    for (int i = 0; i < 3; ++i) there &= std::abs(static_cast<int64_t>(p.at[i]) - g_pose.at[i]) < tomb::BLOCK / 4;   // (something can have pushed her)
    const bool same = level == items::all() && number == is && now >= timer && (now <= timer + 1 || there);
    level = items::all();
    number = is;
    timer = now;
    return same;
}

}  // namespace

void health::init(trml::Mod& mod) {
    on = mod.toggle("lara_damage", "Damage to Lara", true,
                    {.desc = "Beside her health bar, how much she has just lost, in red, or got back, in green, as with a medipack. What hurts her for a while, like fire, is one number that grows."});
    add_views(mod, std::make_integer_sequence<int, MOST>());
}

// Looked at before and after her move, and a change is told the next time: with God Mode on, the cheats mod gives back what she has lost, and
// before this one or after it. What she has again at once, she has not lost.
void health::tick(int phase) {
    static int told = 0, seen = 0;
    uint8_t* const lara = tomb::at<uint8_t*>(tomb::now->world.lara_item);
    if (!lara || !items::all()) return;
    const int points = std::max<int>(0, tomb::field<int16_t>(lara, tomb::ITEM_HITPOINTS));   // (dead: what she had left is what she lost)
    if (phase == TRML_TICK_PRE && !goes_on(lara)) {
        forget();
        told = seen = points;
    }
    g_pose = pose(lara);
    if (seen != told && !(seen < told && points >= told)) {
        if (wanted()) add(seen - told, seen == 0);
        told = seen;
    }
    seen = points;
}
