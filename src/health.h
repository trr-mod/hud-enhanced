// What Lara loses when she is hurt, and what she gets back, in numbers beside her health bar.
#pragma once
#include "../sdk/trml.hpp"

namespace health {

void init(trml::Mod& mod);                        // in mod_init: its row in the menu and its views
void tick(int phase);                             // before and after the game moves Lara (Mod::on_tick)

}  // namespace health
