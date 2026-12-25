// The numbers on the bars: what is left / the most there can be.
#pragma once
#include "../sdk/trml.hpp"
#include "text.h"

namespace values {

void init(trml::Mod& mod);                        // in mod_init: its row in the menu and its views
void take();                                      // the game's thread, in every picture (bars::init)
bool wanted();                                    // are they switched on?
void write(const Picture& bar, int left, int most);   // on a picture of a bar, in its middle

}  // namespace values
