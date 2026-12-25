#include "target.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <mutex>

#include "bars.h"
#include "damage.h"
#include "games.h"
#include "scene.h"
#include "sections.h"
#include "text.h"
#include "values.h"

namespace {

trml::Value on;
bool wanted() { return on && sections::shown(sections::BARS); }

constexpr ULONGLONG STAYS = 600, FADES = 300;     // ms: how long it is there when her guns have left the enemy, or it is dead; when it begins to fade
constexpr int WIDTH = 48, HEIGHT = 6;             // in the game's lines; the rest of target::LINES is between it and the head
constexpr int STEPS = 16;                         // of the fading
constexpr double CALM = 150;                      // ms: how slowly the bar follows the head up and down: with every step an enemy takes it nods

struct State {
    scene::Place at = {};                         // the top of the enemy
    int left = 0, most = 0;                       // most 0: nobody
    ULONGLONG aimed = 0;                          // when her guns last pointed at it, and it lived
};
State g_state;                                    // the game writes it, the loader's thread for the views shows it
std::mutex g_lock;
uint8_t* g_item = nullptr;                        // whose it is. The game's thread

struct Shown {
    int left = 0, most = 0, step = 0;
    bool numbers = false;
    bool operator==(const Shown&) const = default;
} g_shown;                                        // the views' thread: what is to be drawn, from place to draw

bool place(int w, int h, TrmlRect& r) {
    if (!wanted() || !bars::alive()) return false;
    State s;
    {
        const std::lock_guard hold(g_lock);
        s = g_state;
    }
    const ULONGLONG age = GetTickCount64() - s.aimed;
    double x, y;
    if (!s.most || age >= STAYS || !scene::project(s.at, w, h, x, y) || x < 0 || x > w || y > h) return false;
    const auto px = [h](int lines) { return lines * h / tomb::HUD_LINES; };
    r.w = px(WIDTH);
    r.h = px(HEIGHT);
    r.x = std::clamp(static_cast<int>(x) - r.w / 2, 0, std::max(0, w - r.w));
    r.y = std::clamp(static_cast<int>(y) - px(target::LINES), h / 40, std::max(h / 40, h - r.h));   // (a tall one near her: still on the screen)
    g_shown = {s.left, s.most, age < FADES ? STEPS : 1 + static_cast<int>((STAYS - age) * (STEPS - 1) / (STAYS - FADES)), values::wanted()};
    return true;
}

bool draw(const TrmlFrame& f) {
    static Shown drawn;
    const Shown& s = g_shown;
    if (!f.fresh && s == drawn) return false;
    drawn = s;
    const int rim = std::max(1, f.h / 13), wide = f.w - 2 * rim, high = f.h - 2 * rim;
    const int full = s.left > 0 ? std::max(1, wide * s.left / s.most) : 0;
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            const int i = x - rim, j = y - rim;
            uint32_t c = 0xFF101010;              // the rim; then what is lost, and what is left: lighter at the top
            if (i >= 0 && i < wide && j >= 0 && j < high) {
                const auto part = [&](int top, int bottom) { return static_cast<uint32_t>(top + (bottom - top) * j / high); };
                c = i >= full ? 0xC0301410 : 0xFF000000 | part(0xE8, 0x98) << 16 | part(0x50, 0x18) << 8 | part(0x3C, 0x14);
            }
            f.pixels[static_cast<size_t>(y) * f.w + x] = c;
        }
    const Picture p = {f.pixels, f.w, f.h};
    if (s.numbers) values::write(p, s.left, s.most);
    fade(p, s.step, STEPS);
    return true;
}

}  // namespace

void target::init(trml::Mod& mod) {
    on = mod.toggle("target_bar", "Health bar on the target", true,
                    {.desc = "Above the enemy Lara's guns point at, a small bar with the health it has left. It has numbers too, if the other bars have them."});
    mod.hud("target", {.place = place, .draw = draw});
}

void target::take() {
    static const uint8_t* level = nullptr;        // the table g_item is in
    static int16_t is = -1;                       // and what it was: its place can be taken by another one
    static double top = 0;                        // from its position to its top, calmed
    static ULONGLONG before = 0;                  // the last picture
    const tomb::World& w = tomb::now->world;
    const ULONGLONG now = GetTickCount64();
    uint8_t* const items = tomb::at<uint8_t*>(w.items);
    const auto nobody = [] {
        g_item = nullptr;
        const std::lock_guard hold(g_lock);
        g_state = {};
    };
    if (!wanted() || !tomb::at<uint8_t*>(w.lara_item) || !items) return nobody();
    if (items != level) nobody();
    level = items;

    // Her target, as long as it can be hurt; then for a little while the one she had.
    const auto there = [](uint8_t* item) { return (tomb::field<uint16_t>(item, tomb::ITEM_FLAGS) & tomb::ITEM_INVISIBLE) != tomb::ITEM_INVISIBLE; };
    uint8_t* const aim = tomb::at<uint8_t*>(w.lara_info + tomb::INFO_TARGET);
    const bool aimed = aim && tomb::field<int16_t>(aim, tomb::ITEM_HITPOINTS) > 0 && there(aim) && damage::counts(aim);
    const bool other = aimed && (aim != g_item || tomb::field<int16_t>(aim, tomb::ITEM_OBJECT) != is);
    if (other) {
        g_item = aim;
        is = tomb::field<int16_t>(aim, tomb::ITEM_OBJECT);
    }
    if (!g_item) return;
    if (tomb::field<int16_t>(g_item, tomb::ITEM_OBJECT) != is) return nobody();

    State s = g_state;                            // (nobody else writes it)
    if (aimed) s.aimed = now;
    else if (now - s.aimed >= STAYS) return nobody();
    s.left = std::max<int>(0, tomb::field<int16_t>(g_item, tomb::ITEM_HITPOINTS));
    if (aimed) s.most = damage::most(g_item);     // (dead, or gone: what it was)
    if (there(g_item)) {                          // (blown up: the bar stays where it was)
        // Where the picture shows it: between the last two ticks, as the game does it.
        const int32_t* const to = &tomb::field<int32_t>(g_item, tomb::ITEM_POS);
        const int32_t* const from = &tomb::field<int32_t>(g_item, tomb::ITEM_POS_BEFORE);
        const bool whole = tomb::field<uint32_t>(tomb::at<uint8_t*>(tomb::now->iface), tomb::IFACE_WHOLE_TICKS) != 0;
        const double part = whole ? 1 : tomb::at<const int32_t>(w.frame_frac) / 256.0;
        const auto between = [&](int i) {
            const double way = static_cast<double>(to[i]) - from[i];
            return std::abs(way) > 1024 ? to[i] : from[i] + way * part;   // (put elsewhere, it has not walked there)
        };
        if (const int16_t* const box = tomb::call<int16_t*(uint8_t*)>(w.bounds, g_item))
            top = other ? box[2] : box[2] + (top - box[2]) * std::exp(-static_cast<double>(now - before) / CALM);
        s.at = {between(0), between(1) + top, between(2)};
    }
    before = now;
    const std::lock_guard hold(g_lock);
    g_state = s;
}

bool target::above(const uint8_t* item) { return wanted() && item && item == g_item; }
