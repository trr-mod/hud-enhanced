// HUD Enchanted: more to see on the screen while one plays, each thing with its own switch in the loader's menu. What there is:
// the clock and the best time (clock.cpp) with the level's counters under them (counters.cpp), the numbers on the bars (values.cpp), what
// enemies lose when they are hurt (damage.cpp), the health of the one Lara aims at (target.cpp).
#include "../sdk/trml.hpp"
#include "bars.h"
#include "clock.h"
#include "counters.h"
#include "damage.h"
#include "games.h"
#include "scene.h"
#include "target.h"
#include "values.h"

TRML_MOD("hud", "HUD Enchanted", "0.5", "TR Mod Loader", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3)

bool mod_init(trml::Mod& mod) {
    tomb::now = &tomb::game(trml::game());
    tomb::base = trml::game_base();
    mod.page("HUD Enchanted", "More to see on the screen while you play");
    mod.heading("Information");
    if (!clock_hud::init(mod)) return false;
    mod.heading("Bars and enemies");
    values::init(mod);
    target::init(mod);
    damage::init(mod);
    mod.on_tick([](int phase) {
        damage::tick(phase);
        counters::tick(phase);
    });
    bars::init([] {
        scene::take();
        values::take();
        target::take();
    });
    return true;
}
