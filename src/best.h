// The best times of each level, one as a new game and one in New Game+, in a file of its own: <the game's folder>\mods\hud\times.txt.
#pragma once
#include <string>

namespace best {

// Reads the file; the folder is made when there is a time.
void open(const std::wstring& folder, const char* const* names, int levels);
int ticks(int level, bool plus);                  // 0: none yet. Any thread
bool add(int level, bool plus, int ticks);        // the game's thread; true: the best so far
void tick(int phase);                             // the same thread: a time that could not be written is tried again every few seconds
std::string text(int ticks);                      // 1:02:03.4

}  // namespace best
