// Tells when a level has been played to its end.
#pragma once

namespace finish {

// In mod_init. fn is called on the game's thread, when the game itself takes the level for completed: not when it is left for another one or
// started again; also in a challenge. level: from 1; numbers that are no level (0, the cut scenes of I) can come too. false: it cannot be told.
bool init(void (*fn)(int level));

}  // namespace finish
