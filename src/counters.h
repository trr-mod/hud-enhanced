// What Lara has found, killed and picked up in the level, out of how much there is: lines under the clock, each with its own switch.
#pragma once
#include "../sdk/trml.hpp"

namespace counters {

constexpr int MOST = 3;
struct Line {
    const char* name = "";                        // in English
    int have = 0, of = 0;
};

void init(trml::Mod& mod, bool on);               // in mod_init: their rows in the menu, and whether they begin switched on
void tick(int phase);                             // before and after the game moves Lara (Mod::on_tick)
int lines(int level, Line (&to)[MOST]);           // those to be shown now, and how many they are. Any thread

}  // namespace counters
