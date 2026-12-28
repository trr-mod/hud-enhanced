#include "counters.h"

#include <algorithm>
#include <bit>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

#include "games.h"
#include "items.h"

#include "panel.h"

namespace {

trml::Value on[counters::MOST];                   // in the order of the lines

std::mutex g_lock;                                // the game counts, the loader's thread for the views shows it
struct { int level = 0; counters::Line lines[counters::MOST]; } g_now;

// ---- how many enemies there are (the game's thread) ----
// No game says it. It is those who have been killed and those who can still be: so it is right also when one goes away, dies in a trap (the
// game counts only what Lara's weapons do) or comes later.

// The items that some trigger in the level sets off, by number. The words about a square are read as the game does: entries, the last one
// with the highest bit; that of the trigger says what sets it off (with an item, for a switch, a keyhole and a thing to pick up) and
// then what it does, the last one again with the highest bit. Turning the camera has a second word, and there that bit is in it.
std::vector<bool> g_called;
void read_triggers() {
    g_called.assign(0x400, false);
    const uint8_t* rooms = tomb::at<const uint8_t*>(tomb::now->world.rooms);
    const uint16_t* floor = tomb::at<const uint16_t*>(tomb::now->counts.floor_data);
    const int count = tomb::at<const int16_t>(tomb::now->world.room_count);
    if (!rooms || !floor) return;
    for (int r = 0; r < count; ++r) {
        const uint8_t* const room = rooms + r * static_cast<size_t>(tomb::ROOM_SIZE);
        const uint8_t* const sectors = *reinterpret_cast<const uint8_t* const*>(room + tomb::ROOM_SECTORS);
        const int squares = *reinterpret_cast<const int16_t*>(room + tomb::ROOM_NZ) * *reinterpret_cast<const int16_t*>(room + tomb::ROOM_NX);
        for (int s = 0; sectors && s < squares; ++s) {
            const uint16_t* word = floor + *reinterpret_cast<const uint16_t*>(sectors + s * static_cast<size_t>(tomb::SECTOR_STRIDE));
            if (word == floor) continue;
            for (bool last = false; !last;) {
                const uint16_t entry = *word++;
                const int is = entry & 0x1F;
                last = entry & 0x8000;
                if (is == 4) {
                    const int by = entry >> 8 & 0x3F;
                    ++word;                       // (for how long, how often)
                    bool end = by >= 2 && by <= 4 && *word++ & 0x8000;
                    while (!end) {
                        const uint16_t action = *word++;
                        const int what = action >> 10 & 0x1F;
                        end = (what == 1 ? *word++ : action) & 0x8000;
                        if (what == 0) g_called[action & 0x3FF] = true;
                    }
                } else if (is >= 1 && is <= 18 && is != 5 && is != 6) {
                    ++word;                       // (where it leads, how it slopes)
                } else if (is == 0 || is > 21) {
                    break;                        // (no entry of these games)
                }
            }
        }
    }
}

// Those who do nothing to Lara unless she hurts them first: nobody has to kill them.
bool friendly(uint8_t* item, int is, int level) {
    if (tomb::now->index == 1) return is == tomb::TR2_MONK || is == tomb::TR2_MONK_2;
    if (tomb::now->index != 2) return false;
    if (is != tomb::TR3_SOLDIER && is != tomb::TR3_PRISONER && (is != tomb::TR3_FLAMES || level == tomb::TR3_METEORITE_CAVERN || tomb::is_plus(level))) return false;
    const uint8_t* const creature = tomb::field<const uint8_t*>(item, tomb::ITEM_CREATURE);
    return !creature || !(creature[tomb::CREATURE_FLAGS] & tomb::CREATURE_HURT);
}

// Does it ever come? In II and III a few are in the level, but nothing sets them off, or only one of them. (Those the game puts there itself,
// with something else that is set off: the dragon, what the armed ones ride. In I, those in the pods; there everybody comes.)
bool comes(int number, uint8_t* item, int is) {
    if (tomb::now->index == 0 || (tomb::now->index == 1 && (is == tomb::TR2_DRAGON || is == tomb::TR2_SKIDOO))) return true;
    return tomb::field<uint16_t>(item, tomb::ITEM_FLAGS) & tomb::ITEM_ACTIVE || (static_cast<size_t>(number) < g_called.size() && g_called[static_cast<size_t>(number)]);
}

int still_to_kill(const uint8_t* lara, int level) {
    int n = 0;
    items::each([&](int number, uint8_t* item) {
        const int is = tomb::field<int16_t>(item, tomb::ITEM_OBJECT);
        n += item != lara && items::lives(is) && tomb::field<int16_t>(item, tomb::ITEM_HITPOINTS) > 0 &&
             !(tomb::now->index == 2 && is == tomb::TR3_SOPHIA) &&   // (her weapons cannot kill her)
             comes(number, item, is) && !friendly(item, is, level);
    });
    return n;
}

// III: the crystals still there. Those taken are in no room any more; a few are hidden until something sets them off, which in each level is there.
int crystals_left() {
    int n = 0;
    items::each([&](int, uint8_t* item) { n += tomb::field<int16_t>(item, tomb::ITEM_OBJECT) == tomb::TR3_CRYSTAL; });
    return n;
}

int secrets_of(int level) {
    const uint32_t of = tomb::now->counts.secrets_of;
    return tomb::now->index == 0 ? (&tomb::at<const int8_t>(of))[level] : tomb::now->index == 1 ? tomb::at<const uint16_t>(of) : (&tomb::at<const int16_t>(of))[level];
}

void show(panel::Lines& to) {
    counters::Line l[counters::MOST];
    const int level = tomb::level(), n = level < 1 ? 0 : counters::lines(level, l);
    for (int i = 0; i < n; ++i)                   // (in another colour when there is no more to do)
        to.push_back({panel::SMALL, l[i].have >= l[i].of ? DONE : VALUE,
                      {{trml::tr(l[i].name), std::to_string(l[i].have) + " / " + std::to_string(l[i].of)}}});
}

}  // namespace

void counters::init(trml::Mod& mod) {
    panel::section(mod, sections::LEVEL, "level", "level_at", panel::TOP_LEFT, 360, show);
    static constexpr const char* FOUND = "How many you have found, out of all there are in the level: the numbers of the game's statistics.";
    on[0] = mod.toggle("secrets", "Secrets", true, {.desc = FOUND});
    on[1] = mod.toggle("kills", "Kills", true,
                       {.desc = "How many enemies Lara has killed, out of all there are in the level. The game does not say how many: they are those killed and those still alive."});
    on[2] = mod.toggle("items", "Items", true, {.desc = FOUND});
    if (tomb::now->counts.crystals)
        on[3] = mod.toggle("crystals", "Crystals", true,
                           {.desc = "How many you have found, out of all there are in the level. The game does not say how many: they are those found and those still there."});
}

void counters::tick(int phase) {
    static int known = 0;                         // the level whose triggers have been read
    const tomb::Counts& c = tomb::now->counts;
    const uint8_t* const lara = tomb::at<const uint8_t*>(tomb::now->world.lara_item);
    if (phase != TRML_TICK_POST || !lara || !items::all()) return;
    const int level = tomb::level();
    if (level < 1 || level > tomb::now->levels) return;
    if (tomb::now->index && level != known) read_triggers();   // (in I everybody comes)
    known = level;
    const int kills = tomb::at<const int32_t>(c.kills), crystals = c.crystals ? tomb::at<const int32_t>(c.crystals) : 0;
    const Line now[MOST] = {{"Secrets", std::popcount(tomb::at<const uint16_t>(c.secrets)), secrets_of(level)},
                            {"Kills", kills, kills + still_to_kill(lara, level)},
                            {"Items", tomb::at<const uint8_t>(c.pickups), (&tomb::at<const int8_t>(c.pickups_of))[level]},
                            {"Crystals", crystals, c.crystals ? crystals + crystals_left() : 0}};
    const std::lock_guard hold(g_lock);
    g_now.level = level;
    std::copy(std::begin(now), std::end(now), g_now.lines);
}

int counters::lines(int level, Line (&to)[MOST]) {
    bool wanted[MOST];
    std::transform(std::begin(on), std::end(on), wanted, [](const trml::Value& v) { return bool{v}; });
    const std::lock_guard hold(g_lock);
    if (g_now.level != level) return 0;           // (nothing has been counted yet)
    int n = 0;
    for (int i = 0; i < MOST; ++i)
        if (const Line& l = g_now.lines[i]; wanted[i] && (l.have > 0 || l.of > 0)) to[n++] = l;
    return n;
}
