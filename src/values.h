// The numbers on the bars: what is left / the most there can be.
#pragma once
#include "../sdk/trml.hpp"

namespace values {

void init(trml::Mod& mod);                        // in mod_init: its row in the menu and its views
void take();                                      // the game's thread, in every picture (bars::init)

}  // namespace values
