// The time of the level and the best one: their section on the screen, and the list of the best times in the menu.
#pragma once
#include "../sdk/trml.hpp"

namespace clock_hud {

bool init(trml::Mod& mod);                        // in mod_init: its rows and its view. false: the mod cannot run

}  // namespace clock_hud
