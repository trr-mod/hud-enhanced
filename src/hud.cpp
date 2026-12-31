// HUD Enhanced: more to see on the screen while one plays, each thing with its own switch in the loader's menu, and each section of them
// with one more and a key (sections.cpp). What there is:
// at the edge of the screen (panel.cpp) the clock and the best time (clock.cpp), the level's counters (counters.cpp) and the technical data
// (technical.cpp); the numbers on the bars (values.cpp), what enemies lose when they are hurt (damage.cpp) and what Lara does (health.cpp),
// the health of the one she aims at (target.cpp).
#include "../sdk/trml.hpp"
#include "bars.h"
#include "best.h"
#include "clock.h"
#include "counters.h"
#include "damage.h"
#include "folders.h"
#include "games.h"
#include "health.h"
#include "panel.h"
#include "scene.h"
#include "sections.h"
#include "target.h"
#include "technical.h"
#include "values.h"

TRML_MOD("hud", "HUD Enhanced", "1.1.0", "TRR Mod", TRML_GAME_TR1 | TRML_GAME_TR2 | TRML_GAME_TR3, TRML_BUILD_STEAM | TRML_BUILD_GOG)

bool mod_init(trml::Mod& mod) {
    tomb::now = &tomb::game(trml::game(), trml::build());
    tomb::base = trml::game_base();
    if (!folders::init()) return false;
    mod.page("HUD Enhanced", "More to see on the screen while you play");
    panel::init(mod);
    mod.heading("Clock");
    if (!clock_hud::init(mod)) return false;
    mod.heading("Level information");
    counters::init(mod);
    mod.heading("Technical data");
    technical::init(mod);
    mod.heading("Bars and enemies");
    sections::toggle(mod, sections::BARS);
    sections::key(mod, sections::BARS);
    values::init(mod);
    target::init(mod);
    damage::init(mod);
    health::init(mod);
    mod.on_tick([](int phase) {
        damage::tick(phase);
        health::tick(phase);
        counters::tick(phase);
        technical::tick(phase);
        best::tick(phase);
    });
    bars::init([] {
        scene::take();
        values::take();
        target::take();
        technical::picture();
    });
    return true;
}
