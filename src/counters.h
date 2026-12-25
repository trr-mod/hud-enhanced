// The level information: what Lara has found, killed and picked up, out of how much there is. A line each, each with its own switch.
#pragma once
#include "../sdk/trml.hpp"

namespace counters {

constexpr int MOST = 4;
struct Line {
    const char* name = "";                        // in English
    int have = 0, of = 0;
};

void init(trml::Mod& mod);                        // in mod_init: their rows in the menu and their view
void tick(int phase);                             // before and after the game moves Lara (Mod::on_tick)
int lines(int level, Line (&to)[MOST]);           // those to be shown now, and how many they are. Any thread

}  // namespace counters
