#include "damage.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "bars.h"
#include "games.h"
#include "scene.h"
#include "target.h"
#include "text.h"

namespace {

trml::Value on;

// ---- the numbers on the screen (the game adds them, the loader's thread for the views shows them) ----

constexpr ULONGLONG LIFE = 1100, FADES = 700, SAME = 170;   // ms: how long one is there, when it begins to fade, and for how long what
                                                  // the enemy goes on losing is added to it: guns that fire fast, many pellets
constexpr int MOST = 12, STEPS = 16;              // that many at a time; the steps of the fading
struct Number {
    int item = -1, lost = 0, side = 0;
    bool last = false;                            // the one that killed it
    bool bar = false;                             // it rises from above the target's bar
    scene::Place at = {};
    ULONGLONG born = 0;
};
Number g_numbers[MOST];
std::mutex g_lock;

void add(int item, const scene::Place& at, int lost, bool last, bool bar) {
    static int turn = 0;
    const ULONGLONG now = GetTickCount64();
    const std::lock_guard hold(g_lock);
    Number* to = &g_numbers[0];
    for (Number& n : g_numbers) {
        if (n.item == item && now - n.born < SAME) {
            n.lost += lost;
            n.last |= last;
            return;
        }
        if (n.born < to->born) to = &n;
    }
    static constexpr int SIDES[] = {0, 1, -1};    // one after the other they do not cover each other
    *to = {item, lost, SIDES[turn++ % 3], last, bar, at, now};
}
void forget() {
    const std::lock_guard hold(g_lock);
    for (Number& n : g_numbers) n = {};
}

struct Shown {
    int lost = 0, step = 0;
    bool last = false;
    bool operator==(const Shown&) const = default;
} g_shown[MOST];                                  // the views' thread: what is to be drawn, from place to draw

template <int N> bool number_place(int w, int h, TrmlRect& r) {
    if (!on || !bars::alive()) return false;
    Number n;
    {
        const std::lock_guard hold(g_lock);
        n = g_numbers[N];
    }
    const ULONGLONG age = GetTickCount64() - n.born;
    double x, y;
    if (n.item < 0 || age >= LIFE || !scene::project(n.at, w, h, x, y)) return false;
    const int px = h * (n.last ? 62 : 46) / 1000;
    r.w = px * 4;
    r.h = px * 3 / 2;
    if (x < 0 || x > w || y > h) return false;
    const double left = 1 - static_cast<double>(age) / LIFE;
    const int bar = n.bar ? target::LINES * h / tomb::HUD_LINES : 0;
    x += n.side * px * 0.9;
    y -= h * 0.09 * (1 - left * left) + r.h / 2.0 + bar;   // (it rises, more and more slowly)
    r.x = std::clamp(static_cast<int>(x) - r.w / 2, 0, std::max(0, w - r.w));
    r.y = std::clamp(static_cast<int>(y) - r.h / 2, h / 40 + bar, std::max(h / 40 + bar, h - r.h));   // (a tall one near her: still on the screen)
    g_shown[N] = {n.lost, age < FADES ? STEPS : 1 + static_cast<int>((LIFE - age) * (STEPS - 1) / (LIFE - FADES)), n.last};
    return true;
}
template <int N> bool number_draw(const TrmlFrame& f) {
    static Shown drawn;
    const Shown& s = g_shown[N];
    if (!f.fresh && s == drawn) return false;
    drawn = s;
    memset(f.pixels, 0, static_cast<size_t>(f.w) * f.h * 4);
    const Picture p = {f.pixels, f.w, f.h};
    draw_outlined(p, std::to_string(s.lost).c_str(), f.h * 2 / 3, s.last ? 0xFF5A3C : 0xFFE9B0);
    fade(p, s.step, STEPS);
    return true;
}
template <int... N> void add_views(trml::Mod& mod, std::integer_sequence<int, N...>) {
    (mod.hud(("hit_" + std::to_string(N)).c_str(), {.place = number_place<N>, .draw = number_draw<N>}), ...);
}

// ---- the enemies (the game's thread) ----

struct Enemy { int16_t object = -1, points = 0, most = 0; };
std::vector<Enemy> g_enemies;                     // by the number of the item; object -1: none, or not seen yet

uint8_t* items() { return tomb::at<uint8_t*>(tomb::now->world.items); }
const uint8_t* object(int number) { return &tomb::at<const uint8_t>(tomb::now->world.objects + static_cast<uint32_t>(number) * tomb::OBJECT_STRIDE); }
bool lives(int number) { return number >= 0 && object(number)[tomb::OBJECT_FLAGS] & 2; }

// Everybody who is in a room now and was not there before.
void look_round(const uint8_t* lara) {
    const uint8_t* rooms = tomb::at<const uint8_t*>(tomb::now->world.rooms);
    const int count = tomb::at<const int16_t>(tomb::now->world.room_count);
    int left = 0x8000;                            // (more than there can be: a list that goes round has an end too)
    for (int r = 0; rooms && r < count; ++r)
        for (int i = *reinterpret_cast<const int16_t*>(rooms + r * tomb::ROOM_SIZE + tomb::ROOM_ITEM_LIST); i >= 0 && left-- > 0;) {
            uint8_t* const item = items() + i * static_cast<size_t>(tomb::ITEM_STRIDE);
            const int16_t is = tomb::field<int16_t>(item, tomb::ITEM_OBJECT);
            if (item != lara && lives(is)) {
                if (static_cast<size_t>(i) >= g_enemies.size()) g_enemies.resize(static_cast<size_t>(i) + 1);
                if (Enemy& e = g_enemies[static_cast<size_t>(i)]; e.object != is) {
                    const int16_t points = tomb::field<int16_t>(item, tomb::ITEM_HITPOINTS);
                    e = {is, points, points};
                }
            }
            i = tomb::field<int16_t>(item, tomb::ITEM_NEXT_ITEM);
        }
}

// Those who do not lose hit points for good, or not yet: the game fills them up again.
bool spared(uint8_t* item, int is) {
    if (tomb::now->index == 0) return is == tomb::TR1_DOUBLE;
    return tomb::now->index == 2 && (is == tomb::TR3_SOPHIA || (is == tomb::TR3_TONY && tomb::field<int16_t>(item, tomb::ITEM_PHASE) != 2));
}

// Some fight each other, also where she is not: only what she or the camera has in sight.
bool in_sight(const tomb::Point& middle, uint8_t* lara) {
    const tomb::World& w = tomb::now->world;
    const auto from = [&](tomb::Point p) {
        tomb::Point to = middle;                  // (the game changes it)
        return p.room >= 0 && p.room < tomb::at<const int16_t>(w.room_count) && tomb::call<int(tomb::Point*, tomb::Point*)>(w.sight, &p, &to) != 0;
    };
    const int32_t* at = &tomb::field<int32_t>(lara, tomb::ITEM_POS);
    return from({at[0], at[1] - 700, at[2], tomb::field<int16_t>(lara, tomb::ITEM_ROOM)}) || from(tomb::at<const tomb::Point>(w.camera));
}

void hurt(int number, uint8_t* item, uint8_t* lara, int lost, bool last) {
    const tomb::World& w = tomb::now->world;
    const int16_t* box = tomb::call<int16_t*(uint8_t*)>(w.bounds, item);
    if (!box) return;
    const int32_t* at = &tomb::field<int32_t>(item, tomb::ITEM_POS);
    const int top = at[1] + box[2], middle = at[1] + (box[2] + box[3]) / 2;
    if (item == tomb::at<uint8_t*>(w.lara_info + tomb::INFO_TARGET) || in_sight({at[0], middle, at[2], tomb::field<int16_t>(item, tomb::ITEM_ROOM)}, lara))
        add(number, {static_cast<double>(at[0]), static_cast<double>(top), static_cast<double>(at[2])}, lost, last, target::above(item));
}

}  // namespace

void damage::init(trml::Mod& mod) {
    on = mod.toggle("damage", "Damage numbers", true,
                    {.desc = "Every time an enemy is hurt, how many hit points it has lost rises above it. The hit that kills is larger and red."});
    add_views(mod, std::make_integer_sequence<int, MOST>());
    mod.on_tick(tick);
}

// Looked at before and after her move: what her guns do is in it, all the rest (grenades, fire, traps, other enemies) between two of them.
void damage::tick(int phase) {
    static const uint8_t* level = nullptr;        // the table's level, and its items: another level, or a save that was loaded
    static int number = -1, timer = 0;
    uint8_t* const lara = tomb::at<uint8_t*>(tomb::now->world.lara_item);
    if (!lara || !items()) return;
    if (phase == TRML_TICK_PRE) {
        const int now = tomb::at<const int32_t>(tomb::now->level_timer);
        const int is = *reinterpret_cast<const int32_t*>(tomb::at<const uint8_t*>(tomb::now->iface) + tomb::IFACE_LEVEL);
        if (level != items() || number != is || now < timer || now > timer + 1) {
            g_enemies.clear();
            forget();
        }
        level = items();
        number = is;
        timer = now;
        look_round(lara);
    }
    for (size_t i = 0; i < g_enemies.size(); ++i) {
        Enemy& e = g_enemies[i];
        if (e.object < 0) continue;
        uint8_t* const item = items() + i * tomb::ITEM_STRIDE;
        const int16_t is = tomb::field<int16_t>(item, tomb::ITEM_OBJECT), points = tomb::field<int16_t>(item, tomb::ITEM_HITPOINTS);
        if (is != e.object) {                     // the place of one that is gone has been taken
            e.object = -1;
            continue;
        }
        const int had = std::exchange(e.points, points);
        e.most = std::max(e.most, points);
        if (!on || had < 1 || points >= had || spared(item, is)) continue;
        // Blown up: at once GONE. (So is who only goes away, but nothing has hit him.)
        const uint16_t flags = tomb::field<uint16_t>(item, tomb::ITEM_FLAGS);
        const bool gone = points <= tomb::GONE;
        if (gone ? !(flags & tomb::ITEM_HIT) : (flags & tomb::ITEM_INVISIBLE) == tomb::ITEM_INVISIBLE) continue;
        hurt(static_cast<int>(i), item, lara, gone ? had : had - points, points < 1);
    }
}

bool damage::counts(uint8_t* item) {
    const int is = tomb::field<int16_t>(item, tomb::ITEM_OBJECT);
    return lives(is) && !spared(item, is);
}

int damage::most(uint8_t* item) {
    const size_t i = static_cast<size_t>(item - items()) / tomb::ITEM_STRIDE;
    const int is = tomb::field<int16_t>(item, tomb::ITEM_OBJECT), points = tomb::field<int16_t>(item, tomb::ITEM_HITPOINTS);
    int full = lives(is) ? *reinterpret_cast<const int16_t*>(object(is) + tomb::OBJECT_HITPOINTS) : 0;
    uint8_t* const table = tomb::at<uint8_t*>(tomb::now->iface);
    if (tomb::field<uint32_t>(table, tomb::IFACE_CHALLENGE) & 1)
        full = std::max(1, full * (&tomb::at<const int16_t>(tomb::now->world.toughness))[table[tomb::IFACE_TOUGHNESS]] / 100);
    return std::max({full, points, i < g_enemies.size() && g_enemies[i].object == is ? int{g_enemies[i].most} : 0});
}
