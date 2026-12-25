#include "sections.h"

namespace {

using namespace sections;

trml::Value on[ALL];

template <int N> void flip() {
    if (trml::in_level()) on[N].set(!on[N]);
}

struct { const char *toggle, *key; void (*flip)(); } constexpr ROWS[ALL] = {
    {"clock_on", "clock_key", flip<CLOCK>}, {"level_on", "level_key", flip<LEVEL>}, {"tech_on", "tech_key", flip<TECHNICAL>}, {"bars_on", "bars_key", flip<BARS>}};

}  // namespace

void sections::toggle(trml::Mod& mod, Section s) {
    on[s] = mod.toggle(ROWS[s].toggle, "Show this section", false, {.desc = "While it is off nothing of this section is on the screen. What you choose below stays as it is."});
}

void sections::key(trml::Mod& mod, Section s) {
    mod.key(ROWS[s].key, "Key to show or hide it", 0, {.desc = "Press it while you play: the whole section goes away, or comes back.", .pressed = ROWS[s].flip});
}

bool sections::shown(Section s) { return bool{on[s]}; }
