// HUD Enchanted: more to see on the screen while one plays, each thing with its own switch in the loader's menu. What there is:
// the clock (clock.cpp), the numbers on the bars (values.cpp), what enemies lose when they are hurt (damage.cpp).
#include "../sdk/trml.hpp"
#include "bars.h"
#include "clock.h"
#include "damage.h"
#include "games.h"
#include "scene.h"
#include "values.h"

TRML_MOD("hud", "HUD Enchanted", "0.3", "TR Mod Loader", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3)

bool mod_init(trml::Mod& mod) {
    tomb::now = &tomb::game(trml::game());
    tomb::base = trml::game_base();
    mod.page("HUD Enchanted", "More to see on the screen while you play");
    if (!clock_hud::init(mod)) return false;
    values::init(mod);
    damage::init(mod);
    bars::init([] {
        scene::take();
        values::take();
    });
    return true;
}
