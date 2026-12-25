// HUD Enchanted: more to see on the screen while one plays, each thing with its own switch in the loader's menu. What there is:
// the clock (clock.cpp).
#include "../sdk/trml.hpp"
#include "clock.h"
#include "games.h"

TRML_MOD("hud", "HUD Enchanted", "0.2.1", "TR Mod Loader", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3)

bool mod_init(trml::Mod& mod) {
    tomb::now = &tomb::game(trml::game());
    tomb::base = trml::game_base();
    mod.page("HUD Enchanted", "More to see on the screen while you play");
    return clock_hud::init(mod);
}
