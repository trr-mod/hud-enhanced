#include "technical.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>

#include "bars.h"
#include "games.h"
#include "items.h"
#include "panel.h"

namespace {

enum { SPEED, UP, POSITION, ANGLE, ROOM, ANIMATION, PICTURES, ALL };   // in the order of the lines
trml::Value on[ALL];

struct Data {
    int level = -1;                               // the one it is about; -1: none
    int speed = 0, up = 0, at[3] = {}, angle = 0 /* in tenths of a degree */, room = 0, animation = 0, frame = 0, frames = 0;
};
std::mutex g_lock;                                // the game's thread writes it, the loader's for the views shows it
Data g_now;
std::atomic<int> g_pictures{0};                   // a second; 0: not known yet

}  // namespace

void technical::lines(panel::Lines& to) {
    Data d;
    {
        const std::lock_guard hold(g_lock);
        d = g_now;
    }
    if (d.level < 0 || d.level != tomb::level()) return;
    const auto line = [&](int which, std::vector<panel::Part> parts) {
        if (on[which]) to.push_back({panel::SMALL, trml::theme().bright, std::move(parts)});
    };
    const auto n = [](int value) { return std::to_string(value); };
    line(SPEED, {{trml::tr("Speed"), n(d.speed), 3}});
    line(UP, {{trml::tr("Vertical speed"), (d.up > 0 ? "+" : "") + n(d.up), 4}});
    line(POSITION, {{"X", n(d.at[0]), 6}, {"Y", n(d.at[1]), 6}, {"Z", n(d.at[2]), 6}});
    line(ANGLE, {{trml::tr("Angle"), n(d.angle / 10) + "." + n(d.angle % 10) + "\u00B0", 5}});
    line(ROOM, {{trml::tr("Room"), n(d.room), 3}});
    line(ANIMATION, {{trml::tr("Animation"), n(d.animation), 3}, {trml::tr("Frame"), n(d.frame) + " / " + n(d.frames), 6}});
    const int pictures = g_pictures;
    if (bars::known()) line(PICTURES, {{"FPS", pictures ? n(pictures) : "-", 3}});   // (else nobody says when there is a picture)
}

void technical::init(trml::Mod& mod) {
    panel::section(mod, sections::TECHNICAL, "technical", "tech_at", panel::TOP_RIGHT, 480, lines);
    on[SPEED] = mod.toggle("speed", "Speed", true, {.desc = "How far Lara moves along the ground in one of the game's 30 steps a second. A block of the level is 1024 long."});
    on[UP] = mod.toggle("speed_up", "Vertical speed", true, {.desc = "The same, up (+) and down (-)."});
    on[POSITION] = mod.toggle("position", "Position (X, Y, Z)", true, {.desc = "Where Lara is in the level, in the game's own units: a block is 1024 long, and Y gets smaller as she goes up."});
    on[ANGLE] = mod.toggle("angle", "Angle", true, {.desc = "Which way Lara is facing, in degrees from 0 to 360."});
    on[ROOM] = mod.toggle("room", "Room", true, {.desc = "The number of the room Lara is in: the game's levels are made of rooms."});
    on[ANIMATION] = mod.toggle("animation", "Animation", false, {.desc = "The number of Lara's animation, and which of its frames she is at."});
    on[PICTURES] = mod.toggle("fps", "Frames per second (FPS)", false, {.desc = "How many pictures the game draws in a second."});
}

void technical::tick(int phase) {
    static const uint8_t* moved = nullptr;        // who was at `before` a tick ago
    static int before[3];
    if (phase != TRML_TICK_POST) return;
    uint8_t* const lara = items::all() ? tomb::at<uint8_t*>(tomb::now->world.lara_item) : nullptr;
    Data d;
    if (lara) {
        d.level = tomb::level();
        const int32_t* const at = &tomb::field<int32_t>(lara, tomb::ITEM_POS);
        int by[3];
        bool jumped = lara != moved;              // (another level, a saved game, a teleport: that is no speed)
        for (int i = 0; i < 3; ++i) {
            by[i] = at[i] - before[i];
            jumped |= std::abs(by[i]) > tomb::BLOCK;
            before[i] = d.at[i] = at[i];
        }
        if (!jumped) {
            d.up = -by[1];
            d.speed = static_cast<int>(std::lround(std::hypot(by[0], by[2])));
            // Each step is rounded down, so at an angle it would go back and forth between two numbers. The game's own does not, but it is also there
            // when a wall stops her, and not when she swims.
            const int own = std::abs(tomb::field<int16_t>(lara, tomb::ITEM_SPEED));
            if (std::abs(own - d.speed) <= 2) d.speed = own;
        }
        d.angle = (tomb::field<uint16_t>(lara, tomb::ITEM_TURN) * 3600 + 0x8000) / 0x10000 % 3600;
        d.room = tomb::field<int16_t>(lara, tomb::ITEM_ROOM);
        d.animation = tomb::field<int16_t>(lara, tomb::ITEM_ANIM);
        if (uint8_t* const anims = tomb::at<uint8_t*>(tomb::now->world.anims); anims && d.animation >= 0) {
            uint8_t* const anim = anims + static_cast<size_t>(d.animation) * tomb::ANIM_STRIDE;
            const int first = tomb::field<int16_t>(anim, tomb::ANIM_FIRST);
            d.frame = tomb::field<int16_t>(lara, tomb::ITEM_FRAME) - first + 1;
            d.frames = tomb::field<int16_t>(anim, tomb::ANIM_LAST) - first + 1;
        }
    }
    moved = lara;
    const std::lock_guard hold(g_lock);
    g_now = d;
}

void technical::picture() {                       // counted for half a second at a time
    static int64_t begins = 0, last = 0;
    static int n = 0;
    LARGE_INTEGER now, second;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&second);
    const int64_t half = second.QuadPart / 2, from = now.QuadPart - begins;
    if (now.QuadPart - last > half) {             // (the game was stopped)
        begins = now.QuadPart;
        n = 0;
    } else if (++n; from >= half) {
        g_pictures = static_cast<int>((n * second.QuadPart + from / 2) / from);
        begins = now.QuadPart;
        n = 0;
    }
    last = now.QuadPart;
}
