#include "panel.h"

#include <windows.h>

#include <algorithm>
#include <cstring>

#include "bars.h"
#include "games.h"

#include "text.h"

namespace {

using namespace panel;

constexpr int PLACES = BOTTOM_RIGHT + 1;
Align side(int place) { return place % 3 == 0 ? ALIGN_LEFT : place % 3 == 1 ? ALIGN_CENTRE : ALIGN_RIGHT; }

trml::Value moves;

// All below is for the loader's thread for the views: it asks each view where it is and has it drawn, one after the other.
constexpr int MOST = 3;
struct Section {
    sections::Section is = sections::CLOCK;       // of the menu
    trml::Value where;
    int width = 0;
    void (*fill)(Lines&) = nullptr;
    int place = 0;                                // these from `arrange` to `draw`
    Lines lines;
    TrmlRect rect = {};
    std::string shown;                            // what is on its picture
} g_sections[MOST];
int g_count = 0;

// The heights, in hundredths of that of the time and the best time together: so all is as large, whatever there is.
struct { int height, middle, text; } constexpr SIZES[] = {{62, 32, 50}, {38, 16, 30}, {28, 14, 25}};
int g_full = 0;

int height(const Lines& lines) {
    int all = 0;
    for (const Line& l : lines) all += SIZES[l.size].height;
    return g_full * all / 100 + (!lines.empty() && lines.back().size == SMALL ? g_full * 6 / 100 + 2 : 0);   // (its letters go lower than digits)
}

// How much a place has to keep clear, in the game's lines. It makes room at once, and goes back only when that has been free for a while: some
// bars come and go.
struct Clear { int lines = 0; bool fixed = false; ULONGLONG since = 0; } g_clear[PLACES];
int clear(Clear& c, bool fixed, int taken) {
    const ULONGLONG now = GetTickCount64();
    if (fixed || c.fixed || taken >= c.lines || now - c.since > 700) {
        c.lines = taken;
        c.since = now;
    }
    c.fixed = fixed;
    return c.lines;
}

// Where all the sections are now, in a window of this size.
void arrange(int w, int h) {
    g_full = std::max(36, h * 9 / 100);
    const int edge = h * 3 / 100, gap = g_full * 8 / 100;
    for (Section& s : g_sections) {
        s.lines.clear();
        if (s.fill && sections::shown(s.is)) s.fill(s.lines);
        s.place = s.fill ? s.where.index() : 0;
        s.rect = {0, 0, g_full * s.width / 100, height(s.lines)};
    }
    for (int place = 0; place < PLACES; ++place) {
        int tall = -gap;
        for (const Section& s : g_sections)
            if (s.place == place && !s.lines.empty()) tall += s.rect.h + gap;
        if (tall < 0) {                           // (nobody is there: who comes does not wait for what was)
            g_clear[place] = {};
            continue;
        }
        // All of it clear of the bars and the ammo. Fixed: below all the bars there can be, and beside the ammo, which is written below them.
        // Dynamic: below what is there now. At the bottom, above. (What it needs is asked in lines from the edge.)
        const bool fixed = moves.index() == 0 || !bars::known();
        bool beside = place == TOP_RIGHT && bars::ammo_room();   // is it as high as the ammo?
        int taken = 0;
        if (place == TOP_LEFT || place == TOP_RIGHT) {
            const bars::Corner corner = place == TOP_LEFT ? bars::LEFT : bars::RIGHT;
            taken = fixed ? bars::most_end(corner) : bars::shown_end(corner);
        } else if (place == BOTTOM) {             // (more than one big enemy is rare: fixed, there is room for one)
            taken = tomb::HUD_LINES - (fixed ? tomb::ENEMY_LINE : bars::shown_enemies());
        } else if (place == BOTTOM_RIGHT) {       // (the time alone has room below it)
            const bars::Low ammo = bars::most_low();
            beside = ammo.begins < tomb::HUD_LINES && h - edge - tall < h * (ammo.ends + 2) / tomb::HUD_LINES;
            if (beside && !fixed) taken = tomb::HUD_LINES - bars::shown_low();
        }
        const int from_side = fixed && beside ? std::max(edge, h * tomb::now->ammo_room / tomb::HUD_LINES) : edge;
        taken = clear(g_clear[place], fixed, taken);
        const int away = taken ? std::max(edge, h * (taken + 2) / tomb::HUD_LINES) : edge;
        int y = place < BOTTOM_LEFT ? away : h - tall - away;
        for (Section& s : g_sections) {
            if (s.place != place || s.lines.empty()) continue;
            s.rect.x = side(place) == ALIGN_LEFT ? edge : side(place) == ALIGN_CENTRE ? (w - s.rect.w) / 2 : w - s.rect.w - from_side;
            s.rect.y = y;
            y += s.rect.h + gap;
        }
    }
}

// ---- drawing ----

// A value, each character in a box of its own: the others stay where they are while one changes. Returns how wide it is; p null: only that.
int write(const Picture* p, const std::string& s, int px, int x, int y, uint32_t colour) {
    const int digit = text_width("0", FACE_TEXT, px), from = x;
    for (size_t i = 0, n; i < s.size(); i += n) {
        for (n = 1; i + n < s.size() && (s[i + n] & 0xC0) == 0x80;) ++n;
        const std::string one = s.substr(i, n);
        const int box = one[0] >= '0' && one[0] <= '9' ? digit : one == ":" || one == "." ? digit * 6 / 10 : text_width(one.c_str(), FACE_TEXT, px);
        if (p) draw_text(*p, one.c_str(), FACE_TEXT, px, x + box / 2, y, ALIGN_CENTRE, colour);
        x += box;
    }
    return x - from;
}

void draw_line(const Picture& p, const Line& l, Align align, int y, int edge) {
    const int px = g_full * SIZES[l.size].text / 100, digit = text_width("0", FACE_TEXT, px), between = digit * 3 / 2;
    struct Wide { int name, value, box; };
    std::vector<Wide> parts;
    int all = -between;
    for (const Part& part : l.parts) {
        text_language(trml::language());          // (only the names: digits look the same everywhere)
        const int name = part.name.empty() ? 0 : text_width(part.name.c_str(), FACE_TEXT, px) + digit;
        text_language("en");
        const int value = write(nullptr, part.value, px, 0, 0, 0);
        parts.push_back({name, value, std::max(value, part.room * digit)});
        all += name + parts.back().box + between;
    }
    int x = align == ALIGN_LEFT ? edge : align == ALIGN_RIGHT ? p.w - all - edge : (p.w - all) / 2;
    for (size_t i = 0; i < parts.size(); ++i) {
        text_language(trml::language());
        if (parts[i].name) draw_text(p, l.parts[i].name.c_str(), FACE_TEXT, px, x, y, ALIGN_LEFT, trml::theme().muted);
        text_language("en");
        x += parts[i].name;
        write(&p, l.parts[i].value, px, align == ALIGN_RIGHT ? x + parts[i].box - parts[i].value : x, y, l.colour);
        x += parts[i].box + between;
    }
}

template <int N> bool place(int w, int h, TrmlRect& r) {
    arrange(w, h);
    r = g_sections[N].rect;
    return !g_sections[N].lines.empty() && r.x >= 0 && r.y >= 0;
}

template <int N> bool draw(const TrmlFrame& f) {
    Section& s = g_sections[N];
    std::string all = std::to_string(side(s.place));
    for (const Line& l : s.lines) {
        all += "\n" + std::to_string(l.size) + " " + std::to_string(l.colour);
        for (const Part& p : l.parts) all += "\t" + p.name + "\t" + p.value;
    }
    if (!f.fresh && all == s.shown) return false;
    s.shown = all;
    memset(f.pixels, 0, static_cast<size_t>(f.w) * f.h * 4);
    int top = 0;
    for (const Line& l : s.lines) {
        draw_line({f.pixels, f.w, f.h}, l, side(s.place), g_full * (top + SIZES[l.size].middle) / 100, std::max(3, g_full / 20));
        top += SIZES[l.size].height;
    }
    return true;
}

}  // namespace

void panel::init(trml::Mod& mod) {
    // (Its id is from when there was only the clock.)
    moves = mod.choice("clock_moves", "Position of the information", {"Fixed", "Dynamic"}, 1,
                       {.desc = "For all the information below. Fixed: always clear of where the bars and the ammo can appear. "
                                "Dynamic: at the edge of the screen, and it moves only while one of them is there."});
}

void panel::section(trml::Mod& mod, sections::Section is, const char* view, const char* row, Place begins, int width, void (*fill)(Lines&)) {
    static constexpr trml::Hud VIEWS[MOST] = {{.place = place<0>, .draw = draw<0>}, {.place = place<1>, .draw = draw<1>}, {.place = place<2>, .draw = draw<2>}};
    Section& s = g_sections[g_count];
    sections::toggle(mod, is);
    s.where = mod.choice(row, "Where on the screen", {"Top left", "Top", "Top right", "Bottom left", "Bottom", "Bottom right"}, begins,
                         {.desc = "Where this section is. Those in the same place are one below the other."});
    sections::key(mod, is);
    s.is = is;
    s.width = width;
    s.fill = fill;
    mod.hud(view, VIEWS[g_count++]);
}
