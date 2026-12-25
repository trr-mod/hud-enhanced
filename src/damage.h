// What enemies lose when they are hurt, in numbers that rise above them.
#pragma once
#include <cstdint>

#include "../sdk/trml.hpp"

namespace damage {

void init(trml::Mod& mod);                        // in mod_init: its row in the menu and its views
void tick(int phase);                             // before and after the game moves Lara (Mod::on_tick)
bool counts(uint8_t* item);                       // is it an enemy that loses hit points for good? The game's thread
int most(uint8_t* item);                          // the hit points an enemy had, or can have, when it was unhurt. The game's thread

}  // namespace damage
