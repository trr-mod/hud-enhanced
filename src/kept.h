// What was chosen in the versions before, when the rows of the menu were others.
#pragma once
#include <string>

namespace kept {

inline std::wstring mods;                         // the folder of the mods, with \ at its end
bool init();                                      // in mod_init, first of all. false: the mod cannot run
void take();                                      // in mod_init, after the rows: those that have no value of their own yet get what was chosen before

}  // namespace kept
