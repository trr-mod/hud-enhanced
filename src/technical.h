// The technical data: how fast Lara goes, where she is, what she is doing, how many pictures a second. A line each, each with its own switch.
#pragma once
#include "../sdk/trml.hpp"
#include "panel.h"

namespace technical {

void init(trml::Mod& mod);                        // in mod_init: its rows in the menu and its view
void tick(int phase);                             // before and after the game moves Lara (Mod::on_tick)
void picture();                                   // the game's thread, in every picture (bars::init)
void lines(panel::Lines& to);                     // those to be shown now. Any thread

}  // namespace technical
