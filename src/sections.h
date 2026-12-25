// The sections of the mod's page: each can be hidden as a whole, from the menu or with a key, and what is switched on in it stays as it is.
#pragma once
#include "../sdk/trml.hpp"

namespace sections {

enum Section { CLOCK, LEVEL, TECHNICAL, BARS, ALL };
void toggle(trml::Mod& mod, Section s);           // in mod_init: the first row of the section...
void key(trml::Mod& mod, Section s);              // ...and the one after it, or after the one that says where the section is
bool shown(Section s);                            // any thread

}  // namespace sections
