#include "values.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <string>
#include <utility>

#include "bars.h"
#include "damage.h"
#include "sections.h"

namespace {

trml::Value on;
std::atomic<uint32_t> g_values[bars::ALL];        // what is left, and above it the most: 16 bits each

void set(int bar, int left, int most) {
    most = std::clamp(most, 0, 0xFFFF);
    g_values[bar] = static_cast<uint32_t>(std::clamp(left, 0, most) | most << 16);
}

template <int BAR> bool value_place(int w, int h, TrmlRect& r) {
    if (!values::wanted() || !bars::shown(BAR) || !(g_values[BAR] >> 16)) return false;
    r = bars::place(BAR, w, h);
    return true;
}
template <int BAR> bool value_draw(const TrmlFrame& f) {
    static uint32_t drawn = 0;
    static bool as = false;
    const uint32_t v = g_values[BAR];
    const bool now = tomb::new_graphics();
    if (!f.fresh && v == drawn && now == as) return false;
    drawn = v;
    as = now;
    memset(f.pixels, 0, static_cast<size_t>(f.w) * f.h * 4);
    values::write({f.pixels, f.w, f.h}, static_cast<int>(v & 0xFFFF), static_cast<int>(v >> 16));
    return true;
}
template <int... BAR> void add(trml::Mod& mod, std::integer_sequence<int, BAR...>) {
    (mod.hud(("bar_" + std::to_string(BAR)).c_str(), {.place = value_place<BAR>, .draw = value_draw<BAR>}), ...);
}

}  // namespace

void values::init(trml::Mod& mod) {
    on = mod.toggle("bar_values", "Numbers on the bars", true,
                    {.desc = "On every bar, how much is left and the most there can be: health, air, sprint, cold, and the health of the biggest enemies."});
    static_assert(tomb::AMMO == tomb::BARS - 1);  // (which is no bar: it never has a value)
    add(mod, std::make_integer_sequence<int, bars::ALL>());
}

bool values::wanted() { return on && sections::shown(sections::BARS); }

void values::write(const Picture& bar, int left, int most) {
    draw_outlined(bar, (std::to_string(left) + " / " + std::to_string(most)).c_str(), bar.h * 64 / 100, ON_BAR);
}

void values::take() {
    const tomb::World& w = tomb::now->world;
    uint8_t* const lara = tomb::at<uint8_t*>(w.lara_item);
    if (!wanted() || !lara) return;
    const auto info = [&](uint32_t offset) { return tomb::at<const int16_t>(w.lara_info + offset); };
    set(tomb::HEALTH, tomb::field<int16_t>(lara, tomb::ITEM_HITPOINTS), tomb::call<uint16_t()>(w.most_health));
    set(tomb::AIR, info(tomb::INFO_AIR), tomb::call<uint8_t(int)>(w.modifier, 4) ? tomb::LONG_AIR : tomb::MOST_AIR);
    if (tomb::now->bars[tomb::DASH].draw.rva) set(tomb::DASH, info(tomb::INFO_SPRINT), tomb::MOST_SPRINT);
    if (tomb::now->bars[tomb::COLD].draw.rva) set(tomb::COLD, info(tomb::INFO_WARMTH), tomb::MOST_WARMTH);
    for (int i = 0; i < tomb::ENEMIES; ++i) {
        const tomb::Boss& b = (&tomb::at<const tomb::Boss>(w.bosses))[i];
        if (b.item && b.ticks > 0) set(tomb::BARS + i, tomb::field<int16_t>(b.item, tomb::ITEM_HITPOINTS), damage::most(b.item));
    }
}
