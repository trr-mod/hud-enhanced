// Where the mod's files and the game's letters are.
#pragma once
#include <string>

namespace folders {

inline std::wstring mods;                         // the folder of the mods, with \ at its end
bool init();                                      // in mod_init, first of all. false: the mod cannot run

}  // namespace folders
