#include "clock.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string>

#include "best.h"
#include "finish.h"
#include "games.h"
#include "kept.h"
#include "names.h"
#include "panel.h"

namespace {

constexpr int MOST = std::max({tomb::TR1.levels, tomb::TR2.levels, tomb::TR3.levels});
static_assert(std::size(tomb::TR1_LEVELS) == tomb::TR1.levels && std::size(tomb::TR2_LEVELS) == tomb::TR2.levels &&
              std::size(tomb::TR3_LEVELS) == tomb::TR3.levels && MOST <= 32);

trml::Value with_time, with_best, times[MOST];
char ids[MOST][12];

void lines(panel::Lines& to) {
    const int level = tomb::level();
    if (level < 1) return;
    if (with_time)
        to.push_back({panel::LARGE, trml::theme().bright, {{"", best::text(std::max(0, static_cast<int>(tomb::at<const volatile int32_t>(tomb::now->level_timer))))}}});
    if (with_best) {
        const int best = best::ticks(level, tomb::is_plus(level));
        to.push_back({panel::MEDIUM, trml::theme().hi, {{"", "PB " + (best ? best::text(best) : "-:--.-")}}});
    }
}

// ---- the best times ----

void list(int level) {                            // "5:14.1   + 6:02.3", with what there is; it needs no translation
    const int normal = best::ticks(level, false), plus = best::ticks(level, true);
    std::string s = normal ? best::text(normal) : "";
    if (plus) s += (normal ? "   + " : "+ ") + best::text(plus);
    times[level - 1].text(s.empty() ? "-" : s.c_str());
}

void completed(int level) {
    const uint8_t* table = tomb::at<uint8_t*>(tomb::now->iface);
    if (level < 1 || level > tomb::now->levels || *reinterpret_cast<const uint32_t*>(table + tomb::IFACE_CHALLENGE) & 1) return;
    if (best::add(level, tomb::is_plus(level), tomb::at<int32_t>(tomb::now->level_timer))) list(level);
}

}  // namespace

bool clock_hud::init(trml::Mod& mod) {
    const tomb::Game& g = *tomb::now;
    const char* const* names = g.index == 2 ? tomb::TR3_LEVELS : g.index == 1 ? tomb::TR2_LEVELS : tomb::TR1_LEVELS;
    best::open(kept::mods + L"hud", kept::mods + L"levels\\times.txt", names, g.levels);
    panel::section(mod, sections::CLOCK, "clock", "info_at", panel::TOP_LEFT, 333, lines);
    with_time = mod.toggle("clock", "Time of the level", true, {.desc = "Shows the time of the level while you play, the same the game counts for its statistics."});
    with_best = mod.toggle("pb", "Best time (PB)", false,
                           {.desc = "Your best time for the level: a new game and New Game+ have one each. With this off the best times are kept all the same."});
    mod.subpage("times", "View PB", "Best times (PB)",
                {.desc = "Your best time as a new game, and after a + the one in New Game+. It counts when you get to the end of the level."}, [&] {
        for (int i = 0; i < g.levels; ++i) {
            if (i == g.bonus - 1) mod.heading("Bonus levels");
            snprintf(ids[i], sizeof ids[i], "time_%d", i + 1);
            times[i] = mod.info(ids[i], names[i], "-");
            list(i + 1);
        }
    });
    return finish::init(completed);
}
