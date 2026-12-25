// A small bar above the enemy Lara's guns point at: the health it has left.
#pragma once
#include <cstdint>

#include "../sdk/trml.hpp"

namespace target {

void init(trml::Mod& mod);                        // in mod_init: its row in the menu and its view
void take();                                      // the game's thread, in every picture, after scene::take
constexpr int LINES = 7;                          // how much of the screen it takes above a head, of tomb::HUD_LINES
bool above(const uint8_t* item);                  // is it above this one now? The game's thread

}  // namespace target
