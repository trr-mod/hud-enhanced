// The best times of each level, one as a new game and one in New Game+, in a file of its own: <the game's folder>\mods\hud\times.txt.
#pragma once
#include <string>

namespace best {

// Reads the file; the folder is made when there is a time. As long as there is no file, the times are those in `before` (Level Select's
// own, which kept them until its version 0.6): that one is only read.
void open(const std::wstring& folder, const std::wstring& before, const char* const* names, int levels);
int ticks(int level, bool plus);                  // 0: none yet. Any thread
bool add(int level, bool plus, int ticks);        // the game's thread; true: the best so far
std::string text(int ticks);                      // 1:02:03.4

}  // namespace best
