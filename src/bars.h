// Which of its bars the game is drawing and where, and whether the ammo is written: what is at the edge of the screen keeps clear of them.
#pragma once
#include "games.h"

namespace bars {

enum Corner { LEFT, RIGHT };                      // the upper ones

void init(void (*picture)());                     // in mod_init. picture: runs once in every picture, on the game's thread, before its bars
bool known();                                     // false: the game's code is not as expected; what is shown cannot be told
bool pictures();                                  // false: nobody says when there is one: `picture` never runs
bool alive();                                     // is the game drawing pictures with bars now? (not in a film, the inventory...). Any thread
// One bar: tomb::HEALTH..., and then those of the big enemies. Any thread.
constexpr int ALL = tomb::BARS + tomb::ENEMIES;
bool shown(int bar);
TrmlRect place(int bar, int w, int h);            // where it is, in a window of this size
// In the game's lines (tomb::HUD_LINES from top to bottom), for the graphics in use. Any thread.
int shown_end(Corner c);                          // where the lowest of what is shown there ends, with the ammo; 0: nothing
int shown_enemies();                              // where the bars of the big enemies begin, at the bottom in the middle; HUD_LINES: none
int most_end(Corner c);                           // where the lowest bar that there can be ends, without the ammo
int ammo_room();                                  // how much the ammo can take beside them, from the right edge; 0: it is not there
// At the bottom on the right, where III writes the ammo with the old graphics (it takes tomb::now->ammo_room from the edge there too).
struct Low { int begins, ends; };                 // begins == HUD_LINES: it is not there
Low most_low();                                   // where it is, when it is written
int shown_low();                                  // where it begins now

}  // namespace bars
