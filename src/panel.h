// The information at the edge of the screen: sections of a few lines, each where it has been put, those in the same place one below the
// other, and all of them clear of the game's bars and ammo.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../sdk/trml.hpp"
#include "sections.h"
#include "text.h"

namespace panel {

enum Place { TOP_LEFT, TOP, TOP_RIGHT, BOTTOM_LEFT, BOTTOM, BOTTOM_RIGHT };
enum Size { LARGE, MEDIUM, SMALL };
struct Part {                                     // of a line
    std::string name, value;                      // the name is darker, and in the player's language already; it can be empty
    int room = 0;                                 // so many digits have always room: what is beside it stays still while the value changes
};
struct Line {
    Size size;
    Ink ink;                                      // of the values
    std::vector<Part> parts;
};
using Lines = std::vector<Line>;

void init(trml::Mod& mod);                        // in mod_init, before the sections: the row that is one for all
// In mod_init, up to three: a section below those before it. Its first rows (whether it is shown, where, and the key), and its view.
// width: in hundredths of the height of the time with the best time. fill: its lines now, none: it is not there. The loader's thread for views.
void section(trml::Mod& mod, sections::Section is, const char* view, const char* row, Place begins, int width, void (*fill)(Lines& to));

}  // namespace panel
