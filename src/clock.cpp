#include "clock.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

#include "bars.h"
#include "best.h"
#include "counters.h"
#include "finish.h"
#include "games.h"
#include "names.h"
#include "text.h"

namespace {

constexpr int MOST = std::max({tomb::TR1.levels, tomb::TR2.levels, tomb::TR3.levels});
static_assert(std::size(tomb::TR1_LEVELS) == tomb::TR1.levels && std::size(tomb::TR2_LEVELS) == tomb::TR2.levels &&
              std::size(tomb::TR3_LEVELS) == tomb::TR3.levels && MOST <= 32);

trml::Value moves, place, with_time, with_best, times[MOST];
char ids[MOST][12];

enum { TOP_LEFT, TOP, TOP_RIGHT, BOTTOM_LEFT, BOTTOM, BOTTOM_RIGHT };

int playing() {                                   // the level; not above 0: none, or at home. Any thread
    const uint8_t* table = tomb::at<uint8_t* volatile>(tomb::now->iface);
    return table ? *reinterpret_cast<const volatile int32_t*>(table + tomb::IFACE_LEVEL) : -1;
}

// ---- the clock, the best time and the counters, one below the other: what is switched on (all of it on the loader's thread for the views) ----

// It makes room at once, and goes back only when that has been free for a while: some bars come and go.
int clear(int where, bool fixed, int taken) {
    static int kept = 0, last = 0;
    static ULONGLONG since = 0;
    const ULONGLONG now = GetTickCount64();
    const int is = where * 2 + fixed;
    if (fixed || taken >= kept || is != last || now - since > 700) {
        kept = taken;
        since = now;
    }
    last = is;
    return kept;
}
// The heights, in % of that of the time and the best time together. The width is always the same, so all is as large, whatever there is.
constexpr int TIME = 62, BEST = 38, COUNTER = 28;
int full_height(int width) { return (width * 3 + 9) / 10; }
struct {                                          // what there is, from place to draw
    bool time = false, best = false;
    int count = 0;
    counters::Line counted[counters::MOST];
} g_there;
int best_begins() { return g_there.time ? TIME : 0; }
int counter_begins(int i) { return best_begins() + (g_there.best ? BEST : 0) + i * COUNTER; }
bool clock_place(int w, int h, TrmlRect& r) {
    const int where = place.index(), edge = h * 3 / 100, level = playing();
    if (level < 1) return false;
    const int full = std::max(36, h * 9 / 100);
    g_there.time = bool{with_time};
    g_there.best = bool{with_best};
    g_there.count = counters::lines(level, g_there.counted);
    if (!g_there.time && !g_there.best && !g_there.count) return false;
    r.w = full * 10 / 3;
    r.h = full * counter_begins(g_there.count) / 100 + (g_there.count ? full * 6 / 100 + 2 : 0);
    r.x = where == TOP_LEFT || where == BOTTOM_LEFT ? edge : where == TOP || where == BOTTOM ? (w - r.w) / 2 : w - r.w - edge;
    // All of it clear of the bars and the ammo. Fixed: below all the bars there can be, and beside the ammo, which is written below them.
    // Dynamic: below what is there now. At the bottom, above. (What it needs is asked in lines from the edge.)
    const bool fixed = moves.index() == 0 || !bars::known();
    bool beside = where == TOP_RIGHT && bars::ammo_room();   // is it as high as the ammo?
    int taken = 0;
    if (where == TOP_LEFT || where == TOP_RIGHT) {
        const bars::Corner corner = where == TOP_LEFT ? bars::LEFT : bars::RIGHT;
        taken = fixed ? bars::most_end(corner) : bars::shown_end(corner);
    } else if (where == BOTTOM) {                 // (more than one big enemy is rare: fixed, there is room for one)
        taken = tomb::HUD_LINES - (fixed ? tomb::ENEMY_LINE : bars::shown_enemies());
    } else if (where == BOTTOM_RIGHT) {           // (the time alone has room below it)
        const bars::Low ammo = bars::most_low();
        beside = ammo.begins < tomb::HUD_LINES && h - edge - r.h < h * (ammo.ends + 2) / tomb::HUD_LINES;
        if (beside && !fixed) taken = tomb::HUD_LINES - bars::shown_low();
    }
    if (fixed && beside) r.x = w - r.w - std::max(edge, h * tomb::now->ammo_room / tomb::HUD_LINES);
    taken = clear(where, fixed, taken);
    const int away = taken ? std::max(edge, h * (taken + 2) / tomb::HUD_LINES) : edge;
    r.y = where < BOTTOM_LEFT ? away : h - r.h - away;
    return r.x >= 0;
}

// A line of time. Each character in a box of its own: the others stay where they are while one changes.
void clock_line(const TrmlFrame& f, const std::string& t, int px, int y, int edge, Align align, uint32_t colour) {
    const int digit = text_width("0", FACE_TEXT, px);
    const auto box = [&](char c) { return c >= '0' && c <= '9' ? digit : c == ':' || c == '.' ? digit * 6 / 10 : text_width(std::string(1, c).c_str(), FACE_TEXT, px); };
    int width = 0;
    for (const char c : t) width += box(c);
    int x = align == ALIGN_LEFT ? edge : align == ALIGN_RIGHT ? f.w - width - edge : (f.w - width) / 2;
    for (const char c : t) {
        const char one[2] = {c, 0};
        draw_text({f.pixels, f.w, f.h}, one, FACE_TEXT, px, x + box(c) / 2, y, ALIGN_CENTRE, colour);
        x += box(c);
    }
}

// "Kills 12 / 29", with the name darker, and the numbers in another colour when there is no more to do.
void counter_line(const TrmlFrame& f, const std::string& name, const std::string& value, bool all, int px, int y, int edge, Align align) {
    const Picture p = {f.pixels, f.w, f.h};
    const int before = text_width(name.c_str(), FACE_TEXT, px), width = before + text_width(value.c_str(), FACE_TEXT, px);
    const int x = align == ALIGN_LEFT ? edge : align == ALIGN_RIGHT ? f.w - width - edge : (f.w - width) / 2;
    draw_text(p, name.c_str(), FACE_TEXT, px, x, y, ALIGN_LEFT, trml::theme().muted);
    draw_text(p, value.c_str(), FACE_TEXT, px, x + before, y, ALIGN_LEFT, all ? trml::theme().hi : trml::theme().bright);
}

bool clock_draw(const TrmlFrame& f) {
    static std::string shown;
    const int where = place.index();
    const Align align = where == TOP_LEFT || where == BOTTOM_LEFT ? ALIGN_LEFT : where == TOP || where == BOTTOM ? ALIGN_CENTRE : ALIGN_RIGHT;
    const std::string t = g_there.time ? best::text(std::max(0, static_cast<int>(tomb::at<const volatile int32_t>(tomb::now->level_timer)))) : "";
    const int level = playing(), best = best::ticks(level, tomb::is_plus(level)), full = full_height(f.w), edge = std::max(3, full / 20);
    const std::string pb = g_there.best ? "PB " + (best ? best::text(best) : "-:--.-") : "";
    std::string all = t + pb + std::to_string(align), names[counters::MOST], values[counters::MOST];
    for (int i = 0; i < g_there.count; ++i) {
        const counters::Line& l = g_there.counted[i];
        names[i] = std::string(trml::tr(l.name)) + "  ";
        values[i] = std::to_string(l.have) + " / " + std::to_string(l.of);
        all += names[i] + values[i];
    }
    if (!f.fresh && all == shown) return false;
    shown = all;
    memset(f.pixels, 0, static_cast<size_t>(f.w) * f.h * 4);
    if (!t.empty()) clock_line(f, t, full / 2, full * 32 / 100, edge, align, trml::theme().bright);
    if (!pb.empty()) clock_line(f, pb, full * 3 / 10, full * (best_begins() + 16) / 100, edge, align, trml::theme().hi);
    text_language(trml::language());              // (only the names: digits look the same everywhere)
    for (int i = 0; i < g_there.count; ++i) {
        const counters::Line& l = g_there.counted[i];
        counter_line(f, names[i], values[i], l.have >= l.of, full / 4, full * (counter_begins(i) + COUNTER / 2) / 100, edge, align);
    }
    text_language("en");
    return true;
}

// ---- the best times ----

void list(int level) {                            // "5:14.1   + 6:02.3", with what there is; it needs no translation
    const int normal = best::ticks(level, false), plus = best::ticks(level, true);
    std::string s = normal ? best::text(normal) : "";
    if (plus) s += (normal ? "   + " : "+ ") + best::text(plus);
    times[level - 1].text(s.empty() ? "-" : s.c_str());
}

void completed(int level) {
    const uint8_t* table = tomb::at<uint8_t*>(tomb::now->iface);
    if (level < 1 || level > tomb::now->levels || *reinterpret_cast<const uint32_t*>(table + tomb::IFACE_CHALLENGE) & 1) return;
    if (best::add(level, tomb::is_plus(level), tomb::at<int32_t>(tomb::now->level_timer))) list(level);
}

}  // namespace

bool clock_hud::init(trml::Mod& mod) {
    const tomb::Game& g = *tomb::now;
    wchar_t dll[MAX_PATH];                        // <the games>\<1, 2, 3>\tomb1_orig.dll
    if (!GetModuleFileNameW(reinterpret_cast<HMODULE>(tomb::base), dll, MAX_PATH)) return false;
    const std::wstring mods = std::wstring(dll, wcsrchr(dll, L'\\')) + L"\\mods\\";
    const char* const* names = g.index == 2 ? tomb::TR3_LEVELS : g.index == 1 ? tomb::TR2_LEVELS : tomb::TR1_LEVELS;
    best::open(mods + L"hud", mods + L"levels\\times.txt", names, g.levels);

    // What was chosen before is what it begins with (the loader keeps it at once): in this mod until 0.4, when one row said both whether there
    // was a clock (0: no, and nothing with it) and where; before that in Level Select, until its 0.6.
    const auto kept = [&](const wchar_t* ini, const wchar_t* id, int most, int otherwise) {
        const int v = static_cast<int>(GetPrivateProfileIntW(L"settings", id, -1, (mods + ini).c_str()));
        return v >= 0 && v <= most ? v : otherwise;
    };
    const auto was = [&](const wchar_t* id, int most, int otherwise) { return kept(L"hud.ini", id, most, kept(L"levels.ini", id, most, otherwise)); };
    const int at = was(L"clock_at", 6, 1);
    // One for all there is at the edge of the screen. (Its id is from when there was only the clock.)
    moves = mod.choice("clock_moves", "Position of the information", {"Fixed", "Dynamic"}, kept(L"levels.ini", L"clock_moves", 1, 0),
                       {.desc = "For all the information below. Fixed: always clear of where the bars and the ammo can appear. "
                                "Dynamic: at the edge of the screen, and it moves only while one of them is there."});
    place = mod.choice("info_at", "Where on the screen", {"Top left", "Top", "Top right", "Bottom left", "Bottom", "Bottom right"}, std::max(0, at - 1),
                       {.desc = "The information you switch on is there, one line below the other."});
    with_time = mod.toggle("clock", "Clock", at != 0, {.desc = "Shows the time of the level while you play, the same the game counts for its statistics."});
    with_best = mod.toggle("pb", "Best time (PB)", at != 0 && was(L"clock_best", 1, 1),
                           {.desc = "Your best time for the level: a new game and New Game+ have one each. With this off the best times are kept all the same."});
    counters::init(mod, at != 0 && was(L"counters", 1, 1));
    mod.subpage("times", "View PB", "Best times (PB)",
                {.desc = "Your best time as a new game, and after a + the one in New Game+. It counts when you get to the end of the level."}, [&] {
        for (int i = 0; i < g.levels; ++i) {
            if (i == g.bonus - 1) mod.heading("Bonus levels");
            snprintf(ids[i], sizeof ids[i], "time_%d", i + 1);
            times[i] = mod.info(ids[i], names[i], "-");
            list(i + 1);
        }
    });

    mod.hud("clock", {.place = clock_place, .draw = clock_draw});
    return finish::init(completed);
}
