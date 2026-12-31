// The mod on the code of a game's own DLL (a copy, not started): hud_test <the game: 1, 2, 3> <its DLL> <its folder TEX>, in an empty folder.
// What the game does after a level (in II and III the level's script) is the real code, and so are its camera, its line of sight and the
// boxes around its items, in a small level made here; the playing of the level, the statistics, the films and cut scenes, the drawing of
// the bars and the exe's part are played by the test.
// It is in three parts that need nothing of each other: with "screen" after those, what is at the edge of the screen; with "lara", what she
// loses and gets back; without, all the rest.
// Without arguments: only what needs no game.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../src/bars.h"
#include "../src/bc7.h"
#include "../src/best.h"
#include "../src/counters.h"
#include "../src/damage.h"
#include "../src/enemy_bar.h"
#include "../src/font.h"
#include "../src/games.h"
#include "../src/names.h"
#include "../src/panel.h"
#include "../src/scene.h"
#include "../src/technical.h"
#include "../src/text.h"
#include "build.h"
#include "check.h"
#include "hook.h"

extern "C" int trml_mod_init(const TrmlHost*, TrmlMod*);

// ---- a loader of our own ----

struct Row { TrmlRow row; double value; std::string text; };
static std::map<std::string, Row> g_rows;
static std::string g_page;                           // the ids of the rows and the "[headings]" of the mod's page, as they come
static int g_in_level = 1;
static std::map<std::string, TrmlView> g_views;
static uint8_t* g_base = nullptr;
static int g_number = 1;
static uint32_t g_build = TRML_BUILD_STEAM;          // Steam's game or GOG's: that of the DLL build.ps1 has found
static std::string g_log;
static TrmlTickFn g_tick = nullptr;
static std::string g_language = "en";
static std::map<std::string, std::string> g_said;    // the texts in it
static const TrmlHost kHost = {
    sizeof(TrmlHost), TRML_API,
    [](TrmlMod*, const char* t) { g_log += std::string(t) + "\n"; },
    [](TrmlMod*, const char*, const char*, int32_t) { return 1; },
    [](TrmlMod*, const TrmlRow* r) {
        if (r->id) g_rows[r->id] = {*r, r->value, r->unit ? r->unit : ""};
        if (!(r->flags & TRML_ON_PAGE)) g_page += (g_page.empty() ? "" : " ") + (r->id ? std::string(r->id) : "[" + std::string(r->label) + "]");
        return 1;
    },
    [](TrmlMod*, const char* id) { return g_rows.at(id).value; },
    [](TrmlMod*, const char* id, double v) { g_rows.at(id).value = v; return 1; },
    [](TrmlMod*, const char* id, const char* t) { g_rows.at(id).text = t; return 1; },
    [](TrmlMod*, const char*, int) { return 1; },
    [](TrmlMod*, TrmlTickFn fn, void*) { g_tick = fn; return 1; },
    [] { return g_in_level; },
    [] { return uint32_t(1) << (g_number - 1); },
    [] { return g_base; },
    [] { return g_language.c_str(); },
    [](TrmlMod*, const TrmlView* v) { g_views[v->id] = *v; return 1; },
    [](TrmlMod*, const char*, int) { return 1; },
    [](TrmlMod*, const char*, char*, int) { return 0; },
    [](TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original) {
        return patch_entry(g_base + rva, expect, static_cast<size_t>(size), fn, original) ? 1 : 0;
    },
    [](TrmlMod*, const char* en) { const auto t = g_said.find(en); return t == g_said.end() ? en : t->second.c_str(); },
    [](TrmlMod*, const char*, const char*) { return 1; },
    nullptr, nullptr, nullptr,
    [] { return g_build; }};

// ---- the game, and the exe's part ----

// Only for this test: what plays a level, what comes after it (I: after a completed level; II, III: the runner of the scripts), the
// scripts, how many levels they may ask for, the level being played, whether it is a challenge; what makes the camera's view out of where it
// is (Pose); what draws four corners with a colour each, and says on what; what is not run, with what it returns.
struct Places {
    uint32_t start_game, after, scripts, most, level, challenge, make_view, corners, on_what;
    int done, mask;                                  // start_game's answer after a level played to its end, with the level in the mask
    struct { uint32_t rva; int64_t returns; } skipped[8];
};
static constexpr Places PLACES[2][3] = {             // Steam's, GOG's
    {{0x17180, 0x17760, 0, 0, 0x105AB8, 0x4F4CA8, 0x74450, 0x5E660, 0x5D8E0, 0x140, 0x3F, {{0x189E0, 0}, {0x55230, 0}, {0x9F870, 0}, {0x1A230, 0}, {0x73A60, 0}}},
     {0x25580, 0x26D90, 0xFA970, 0x434438, 0x15F208, 0x532DCC, 0xA7C20, 0x8FB60, 0x8EDE0, 0x600, 0xFF, {{0x25AE0, -1}, {0x86750, 0}, {0xC8A20, 0}, {0x25E90, 0}, {0x8980, 0}, {0x25520, 0}}},
     {0x3CE00, 0x3EC70, 0x14AAD0, 0x495498, 0x1B882C, 0x594F0C, 0xF6A50, 0xD6AF0, 0xD5D70, 0x600, 0xFF,
      {{0x3D450, -1}, {0xC5E90, 0}, {0xD0580, 0}, {0x121FE0, 0}, {0x3DB20, 0}, {0xAEEE0, 0}, {0x3CDA0, 0}, {0xA3BF0, 0}}}},
    {{0x17130, 0x17710, 0, 0, 0x104AB8, 0x4F3D68, 0x73F50, 0x5E5D0, 0x5D860, 0x140, 0x3F, {{0x18980, 0}, {0x55240, 0}, {0x9F4A0, 0}, {0x1A1D0, 0}, {0x73560, 0}}},
     {0x254D0, 0x26CB0, 0xFA840, 0x4334F8, 0x15E2C8, 0x531E8C, 0xA7C20, 0x8FF90, 0x8F220, 0x600, 0xFF, {{0x25A10, -1}, {0x86C10, 0}, {0xC8C30, 0}, {0x25DB0, 0}, {0x8950, 0}, {0x25470, 0}}},
     {0x3CCA0, 0x3EAD0, 0x1489A0, 0x492558, 0x1B58EC, 0x591FCC, 0xF4950, 0xD4F80, 0xD4200, 0x600, 0xFF,
      {{0x3D2F0, -1}, {0xC4400, 0}, {0xCE990, 0}, {0x120020, 0}, {0x3D9A0, 0}, {0xAD550, 0}, {0x3CC40, 0}, {0xA21F0, 0}}}}};
static constexpr uint32_t COMPLETED = 0xAA8;         // of the exe's table: uint32[3], a game each: bit n = level n + 1 was completed
static const Places* P;
static const tomb::Game* G;
static uint8_t g_table[0x1000];
template <class T> static T& mem(uint32_t rva) { return *reinterpret_cast<T*>(g_base + rva); }
template <class T> static T& field(uint32_t at) { return *reinterpret_cast<T*>(g_table + at); }

static void stub(uint32_t rva, const void* fn) {
    DWORD old;
    VirtualProtect(g_base + rva, 32, PAGE_EXECUTE_READWRITE, &old);
    jump_to(g_base + rva, fn);
}

static int g_time = 0, g_left = 0, g_played = 0;     // the level's time as it ends; not 0: left for this level; how many were played
static int start_game(int level, int) {
    ++g_played;
    mem<int32_t>(P->level) = level;
    mem<int32_t>(G->level_timer) = g_time;
    return g_left ? g_left : P->done | level;
}
// Plays the level as the game's main loop does, and what comes after it. type: 1, or 2 for a saved game.
static void play(int level, int plus, int time, int left = 0, int type = 1) {
    g_time = time;
    g_left = left;
    g_played = 0;
    mem<uint8_t>(G->plus) = static_cast<uint8_t>(plus);
    if (g_number > 1) {
        reinterpret_cast<int (*)(const int16_t*, int)>(g_base + P->after)(mem<const int16_t*>(P->scripts + 8 * static_cast<uint32_t>(level)), type);
    } else {
        const int next = reinterpret_cast<int (*)(int, int)>(g_base + P->start_game)(level, type);
        if ((next & ~P->mask) == P->done) reinterpret_cast<int (*)(int)>(g_base + P->after)(next & P->mask);
    }
    CHECK(g_played == 1);
}
static uint32_t& done() { return field<uint32_t>(COMPLETED + 4 * static_cast<uint32_t>(g_number - 1)); }
static const std::string& listed(int level) { return g_rows.at("time_" + std::to_string(level)).text; }

// The sections at the edge of the screen, from top to bottom: their views, their rows for where they are, those for what is in them.
enum { CLOCK, LEVEL, TECHNICAL, SECTIONS };
static constexpr const char *VIEWS[] = {"clock", "level", "technical"}, *WHERE[] = {"info_at", "level_at", "tech_at"};
static std::vector<const char*> PARTS[] = {{"clock", "pb"}, {"secrets", "kills", "items" /* and "crystals" in III */}, {"speed", "speed_up", "position", "angle", "room", "animation", "fps"}};
static void put(int section, int at) { g_rows.at(WHERE[section]).value = at - 1; }   // 1: top left ... 6: bottom right, as they are listed
static void put_at(int at) { for (int s = 0; s < SECTIONS; ++s) put(s, at); }
static void show(int section, unsigned mix) { for (size_t i = 0; i < PARTS[section].size(); ++i) g_rows.at(PARTS[section][i]).value = mix >> i & 1; }
static void show_all(bool on) { for (int s = 0; s < SECTIONS; ++s) show(s, on ? ~0u : 0); }

static void press(const char* key) {                 // the key of that row, as the loader does it
    const TrmlRow& r = g_rows.at(key).row;
    CHECK(r.kind == TRML_KEY && r.on_press);
    r.on_press(r.user, key);
}

static std::string file_text(const char* file) {
    std::ifstream f(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

// The game's functions that draw the bars, after the instructions the mod's hooks keep: what those did to the stack is undone.
static int64_t g_given[3];
static int g_ammo = 0;                               // what the one of the ammo returns
static void stub_bar(const tomb::Entry& e) {
    static constexpr uint8_t undo_ammo[] = {0x48, 0x81, 0xC4, 0x88, 0, 0, 0}, undo_wide[] = {0x48, 0x81, 0xC4, 0xA0, 0, 0, 0, 0x5D},
                             undo_enemy[] = {0x48, 0x83, 0xC4, 0x60, 0x5D};
    const uint8_t* undo = e.size == 7 ? undo_ammo : e.size == 9 ? undo_wide : undo_enemy;
    const uint32_t n = e.size == 7 ? sizeof undo_ammo : e.size == 9 ? sizeof undo_wide : e.size == 8 ? sizeof undo_enemy : 0, after = e.rva + e.size;
    const auto drawn = +[](int64_t a, int64_t b, int64_t c) { g_given[0] = a; g_given[1] = b; g_given[2] = c; return g_ammo; };
    stub(after + n, reinterpret_cast<const void*>(drawn));
    DWORD old;
    VirtualProtect(g_base + after, 16, PAGE_EXECUTE_READWRITE, &old);
    memcpy(g_base + after, undo, n);
}
// The cheats mod is at the beginning of the function for the air: while Lara flies, it is not drawn.
static constexpr uint32_t AIR_FIRST = 5;
static bool g_flying = false;
static void (*g_air)(int, int, int) = nullptr;
static void cheats() {
    static constexpr uint8_t first[] = {0x48, 0x89, 0x5C, 0x24, 0x10};
    CHECK(patch_entry(g_base + G->bars[tomb::AIR].draw.rva - AIR_FIRST, first, sizeof first,
                      reinterpret_cast<const void*>(+[](int a, int b, int c) { if (!g_flying) g_air(a, b, c); }), reinterpret_cast<void**>(&g_air),
                      TRML_RESULT_NONE));
}
// A picture as the game draws it: the ammo first, then these bars (bit n: tomb::HEALTH...), then those of the big enemies.
static void picture(uint32_t bars, uint32_t enemies = 0) {
    const auto call = [](uint32_t rva, int a, int b, int c) { return reinterpret_cast<int (*)(int, int, int)>(g_base + rva)(a, b, c); };
    g_ammo = bars >> tomb::AMMO & 1;
    CHECK(call(G->bars[tomb::AMMO].draw.rva, 0, 0, 0) == g_ammo);
    for (int i = 0; i < tomb::ENEMIES; ++i)
        if (enemies >> i & 1) {
            call(G->enemy_bar.rva, 70, i, 1);
            CHECK(g_given[0] == 70 && g_given[1] == i && g_given[2] == 1);
        }
    for (int i = 0; i < tomb::AMMO; ++i)
        if (bars >> i & 1 && G->bars[i].draw.rva) {
            g_given[0] = -1;
            call(G->bars[i].draw.rva - (i == tomb::AIR ? AIR_FIRST : 0), 40 + i, 1, 0);
            CHECK(i == tomb::AIR && g_flying ? g_given[0] == -1 : g_given[0] == 40 + i && g_given[1] == 1);
        }
}

// ---- the look of the game: its letters, its bars ----

static std::wstring g_letters;                       // the game's folder TEX
static const char* const NAMES[] = {"Speed", "Vertical speed", "Angle", "Room", "Animation", "Frame", "Secrets", "Kills", "Items", "Crystals"};   // on the screen
static void speak(const std::string& file);
static std::vector<std::string> languages();
static bool at_the_edge(const std::vector<uint32_t>& pix, const TrmlRect& r);
static bool meet(const TrmlRect& a, const TrmlRect& b);

static std::wstring wide(const std::string& s) {
    std::wstring w(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), static_cast<int>(w.size()));
    w.pop_back();
    return w;
}
static uint32_t light(uint32_t p) { return std::max({p & 0xFF, p >> 8 & 0xFF, p >> 16 & 0xFF}); }

// The bar the game draws for a big enemy with 65% left, by its own code, on 105 by 9 pixels: what it asks for is painted here.
struct Corners { int x0, y0, x1, y1; uint32_t c[4]; };   // 0xAABBGGRR, clockwise from the one above on the left
static std::vector<Corners> g_painted;
static constexpr int GAME_W = 105, GAME_H = 9;
static std::vector<uint32_t> bar_of_the_game(bool fresh) {
    stub(P->on_what, reinterpret_cast<const void*>(+[] {}));
    stub(P->corners, reinterpret_cast<const void*>(+[](int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint8_t) {
        CHECK(x0 == x3 && x1 == x2 && y0 == y1 && y2 == y3 && x0 < x1 && y0 < y2);
        g_painted.push_back({x0, y0, x1, y2, {a, b, c, d}});
    }));
    g_painted.clear();
    field<uint8_t>(tomb::IFACE_FLAGS) = fresh;
    reinterpret_cast<void (*)(int, int, int)>(g_base + G->enemy_bar.rva)(65, 0, 1);
    int left = INT_MAX, top = INT_MAX, right = INT_MIN, down = INT_MIN;
    for (const Corners& q : g_painted) left = std::min(left, q.x0), top = std::min(top, q.y0), right = std::max(right, q.x1), down = std::max(down, q.y1);
    CHECK(g_painted.size() > 9 && right - left == GAME_W && down - top == GAME_H);
    std::vector<double> all(GAME_W * GAME_H * 4);    // blue, green, red, how much it covers
    for (const Corners& q : g_painted)
        for (int y = q.y0; y < q.y1; ++y)
            for (int x = q.x0; x < q.x1; ++x) {
                const double u = (x - q.x0 + 0.5) / (q.x1 - q.x0), v = (y - q.y0 + 0.5) / (q.y1 - q.y0);
                const auto mix = [&](int bit) {
                    const auto at = [&](int i) { return (q.c[i] >> bit & 0xFF) / 255.0; };
                    return (at(0) * (1 - u) + at(1) * u) * (1 - v) + (at(3) * (1 - u) + at(2) * u) * v;
                };
                double* const to = &all[static_cast<size_t>((y - top) * GAME_W + x - left) * 4];
                const double a = mix(24);
                for (int c = 0; c < 3; ++c) to[c] = to[c] * (1 - a) + mix(16 - 8 * c) * a;
                to[3] = to[3] * (1 - a) + a;
            }
    std::vector<uint32_t> pix(GAME_W * GAME_H);
    for (size_t i = 0; i < pix.size(); ++i)
        for (int c = 0; c < 4; ++c) pix[i] |= static_cast<uint32_t>(std::lround(all[i * 4 + static_cast<size_t>(c)] * 255)) << 8 * c;
    return pix;
}
static int farthest(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {   // the two pixels that differ most, in 255 parts
    int most = a.size() == b.size() ? 0 : 999;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i)
        for (int c = 0; c < 32; c += 8) most = std::max(most, std::abs(static_cast<int>(a[i] >> c & 0xFF) - static_cast<int>(b[i] >> c & 0xFF)));
    return most;
}

static void the_games_look(const std::vector<uint32_t> (&theirs)[2]) {
    for (const bool fresh : {false, true}) {
        std::vector<uint32_t> mine(GAME_W * GAME_H);
        draw_enemy_bar({mine.data(), GAME_W, GAME_H}, 654, fresh);   // (66 of the 101 pixels there are inside, as the game does)
        const int off = farthest(mine, theirs[fresh]);
        if (off > 3) printf("the bar, graphics %d: %d of 255 parts from the game's\n", fresh, off);
        CHECK(off <= (fresh ? 3 : 0));
    }
    // A letter of the old graphics as large as in its picture is just what is there. ("0": where it is, and where it goes.)
    struct { int u, v, w, h, x, y, digit; } constexpr ZERO[] = {{135, 22, 14, 15, -1, -14, 12}, {135, 22, 14, 15, -1, -14, 12}, {199, 32, 12, 18, 0, -16, 14}};
    const auto& zero = ZERO[g_number - 1];
    std::ifstream file((g_letters + L"FONT0_OG.DDS").c_str(), std::ios::binary);
    std::string bytes(std::istreambuf_iterator<char>(file), {});
    CHECK(bytes.size() == 128 + 256 * 256 * 4);
    field<uint8_t>(tomb::IFACE_FLAGS) = 0;
    constexpr int W = 420, H = 60, X = 10, Y = 40;
    std::vector<uint32_t> pix(W * H);
    font::Letters{font::WESTERN, zero.digit}.write(L"0", pix, W, H, X, Y);
    bool same = bytes.size() > 128;
    int covered = 0;
    for (int y = 0; y < H && same; ++y)
        for (int x = 0; x < W; ++x) {
            const int i = x - X - zero.x, j = y - Y - zero.y;
            uint32_t p = 0;
            if (i >= 0 && i < zero.w && j >= 0 && j < zero.h) memcpy(&p, &bytes[static_cast<size_t>(128 + ((zero.v + j) * 256 + zero.u + i) * 4)], 4);
            const uint32_t is = pix[static_cast<size_t>(y * W + x)];
            covered += p >> 24 == 255;
            same &= p >> 24 == is >> 24 && (p >> 24 != 255 || p == is);
        }
    CHECK(same && covered > 60);
    // Those of the new graphics are the same letters, in the same places: each is more like that one of the old ones than like any other.
    constexpr int BOX = 64;
    for (const auto& [script, text] : {std::pair{font::WESTERN, std::wstring(L"ABCGHQRSadegkpqy0123456789/")}, {font::JAPANESE, std::wstring(L"\u901F\u5EA6\u5411\u304D\u30E0")},
                                       {font::CHINESE, std::wstring(L"\u901F\u5EA6\u52A8\u753B\u5411")}}) {
        std::vector<std::vector<uint32_t>> both[2];
        for (const uint8_t fresh : {0, 1}) {
            field<uint8_t>(tomb::IFACE_FLAGS) = fresh;
            for (const wchar_t c : text) {
                const font::Letters l = {script, 2 * zero.digit};
                CHECK(l.can({c}) && l.width({c}) > 10 && l.width({c}) < 50);
                l.write({c}, both[fresh].emplace_back(BOX * BOX), BOX, BOX, X, Y);
            }
        }
        for (size_t i = 0; i < text.size(); ++i) {
            const auto alike = [&](size_t other) {   // 1: the same. (A thin line can be a little beside where it was)
                double most = 0;
                for (int by = 0; by < 25; ++by) {
                    double both_lit = 0, one = 0, two = 0;
                    for (int y = 2; y < BOX - 2; ++y)
                        for (int x = 2; x < BOX - 2; ++x) {
                            const double a = light(both[1][i][static_cast<size_t>(y * BOX + x)]), b = light(both[0][other][static_cast<size_t>((y + by / 5 - 2) * BOX + x + by % 5 - 2)]);
                            both_lit += a * b, one += a * a, two += b * b;
                        }
                    most = std::max(most, both_lit / std::sqrt(one * two));
                }
                return most;
            };
            size_t nearest = 0;
            for (size_t other = 1; other < text.size(); ++other)
                if (alike(other) > alike(nearest)) nearest = other;
            if (nearest != i) printf("letter %d of script %d is like %d\n", static_cast<int>(i), script, static_cast<int>(nearest));
            CHECK(nearest == i);
        }
    }
    // Whatever the mod writes on the screen can be written with them, in every language and with both graphics; but for a sign of the Chinese.
    std::string without;
    for (const std::string& language : languages()) {
        speak(language);
        const font::Script script = g_language == "ja" ? font::JAPANESE : g_language == "zh" ? font::CHINESE : font::WESTERN;
        for (const uint8_t fresh : {0, 1}) {
            field<uint8_t>(tomb::IFACE_FLAGS) = fresh;
            for (const char* name : NAMES)
                if (!font::Letters{script, 20}.can(wide(trml::tr(name)))) without += g_language + " " + name + " ";
            CHECK((font::Letters{font::WESTERN, 20}.can(L"0123456789 / : . + - \u00B0 X Y Z PB FPS")));
        }
    }
    speak("");
    if (without != "zh Frame zh Frame ") printf("not in the game's letters: %s\n", without.c_str());
    CHECK(without == "zh Frame zh Frame ");
    const auto name = [](const char* language, const char* text) {
        std::vector<uint32_t> p(W * H);
        text_language(language);
        draw_text({p.data(), W, H}, text, 24, X, H / 2, ALIGN_LEFT, NAME);
        const int w = text_width(text, 24);
        text_language("en");
        return std::pair{p, w};
    };
    for (const char* text : {"X", "Y", "Z", "FPS"}) CHECK(name("ja", text) == name("en", text) && name("zh", text) == name("en", text));   // (their own have none of these)
    CHECK(name("ja", "\u901F\u5EA6") != name("zh", "\u901F\u5EA6") && name("zh", "\u5E27") != name("en", "X"));
    // As large as they are asked to be, in the graphics in use. Without the pictures there is a typeface of Windows.
    const auto drawn = [&](int px) {
        std::vector<uint32_t> p(W * H * 4);
        draw_text({p.data(), W, H * 4}, "0", px, W / 2, H * 2, ALIGN_CENTRE, VALUE);
        int top = H * 4, down = 0;
        for (int i = 0; i < W * H * 4; ++i)
            if (p[static_cast<size_t>(i)] >> 24 == 255 && light(p[static_cast<size_t>(i)]) > 0x60) top = std::min(top, i / W), down = std::max(down, i / W);
        return std::tuple{p, down - top + 1, top + down + 1};
    };
    for (const int px : {20, 50, 100}) {
        std::vector<std::vector<uint32_t>> looks;
        for (const auto& [folder, fresh] : {std::pair{g_letters, 0}, {g_letters, 1}, {std::wstring(L"nowhere\\"), 1}}) {
            font::from(folder);
            field<uint8_t>(tomb::IFACE_FLAGS) = static_cast<uint8_t>(fresh);
            CHECK((font::Letters{font::WESTERN, 20}.can(L"0")) == (folder == g_letters));
            const auto [p, tall, twice_middle] = drawn(px);
            if (std::abs(tall - px * 7 / 10) > 1 + px / 12 || std::abs(twice_middle - H * 4) > 2 + px / 8) printf("%d: tall %d, middle %.1f\n", px, tall, twice_middle / 2.0 - H * 2);
            CHECK(std::abs(tall - px * 7 / 10) <= 1 + px / 12 && std::abs(twice_middle - H * 4) <= 2 + px / 8);
            looks.push_back(p);
        }
        CHECK(looks[0] != looks[1] && looks[1] != looks[2]);
    }
    font::from(g_letters);
}

// ---- the best times ----

static void best_times() {
    for (int l = 1; l <= G->levels; ++l) CHECK(best::ticks(l, false) == 0 && best::ticks(l, true) == 0 && listed(l) == "-");
    CHECK(GetFileAttributesW(L"mods\\hud") == INVALID_FILE_ATTRIBUTES);   // (nothing is written until there is a time)

    // Every level, played to its end; the bonus ones have no New Game+. The game still writes it down for itself.
    for (int l = 1; l <= G->levels; ++l)
        for (const int plus : {0, 1}) {
            const bool counts = plus && (l < G->no_plus_first || l > G->no_plus_last);
            const int time = 60 - l - 30 * (plus && !counts) + 1000 * counts;
            done() = 0;
            play(l, plus, time, 0, 1 + (g_number > 1 && l % 2));
            CHECK(best::ticks(l, counts) == time);
            CHECK(done() == 1u << (l - 1));
            if (plus && !counts) CHECK(best::ticks(l, true) == 0);
        }
    const std::string all = file_text("mods/hud/times.txt");
    for (int l = 1; l <= G->levels; ++l) CHECK(all.find("\r\n" + std::to_string(l) + " ") != std::string::npos);
    CHECK(all.find("\r\n1+ 1059  0:35.3  ") != std::string::npos && listed(1) == "0:01.9   + 0:35.3");
    CHECK(g_log.find("another mod") == std::string::npos);

    // Only a better one; not of a level that is left for another, started again (as Level Selector does both), or a challenge; not at home.
    play(3, 0, 500);
    CHECK(best::ticks(3, false) == 57 && file_text("mods/hud/times.txt") == all);
    done() = 0;
    play(3, 0, 5, 2);
    play(3, 0, 5, 3);
    play(3, 0, 5, 3, 2);
    CHECK(done() == 0);
    for (int l = 1; l <= G->levels; ++l) {
        field<uint32_t>(tomb::IFACE_CHALLENGE) = 1;
        mem<uint8_t>(P->challenge) |= 1;
        play(l, 0, 5);
        field<uint32_t>(tomb::IFACE_CHALLENGE) = 0;
        mem<uint8_t>(P->challenge) &= 0xFE;
    }
    CHECK(done() == (1u << G->levels) - 1);
    CHECK(file_text("mods/hud/times.txt") == all);

    // The file is held by another program, as a backup does: the time is written as soon as it can be.
    {
        const HANDLE h = CreateFileW(L"mods\\hud\\times.txt", GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(h != INVALID_HANDLE_VALUE);
        const auto some = [](int n) { while (n--) best::tick(TRML_TICK_PRE), best::tick(TRML_TICK_POST); };
        play(3, 0, 41);
        CHECK(best::ticks(3, false) == 41 && listed(3).rfind("0:01.3", 0) == 0 && g_log.find("could not be written") != std::string::npos);
        some(700);
        CHECK(file_text("mods/hud/times.txt") == all && g_log.find("is written now") == std::string::npos);
        CloseHandle(h);
        some(300);
        CHECK(file_text("mods/hud/times.txt").find("\r\n3 41  0:01.3  ") != std::string::npos && g_log.find("is written now") != std::string::npos);
        CHECK(DeleteFileW(L"mods\\hud\\times.txt"));
        some(1000);                                  // (once is enough)
        CHECK(GetFileAttributesW(L"mods\\hud\\times.txt") == INVALID_FILE_ATTRIBUTES);
        std::ofstream("mods/hud/times.txt", std::ios::binary) << all;
    }

    // As at the next start: from the file.
    const wchar_t* const folder = L"mods\\hud";
    best::open(folder, tomb::TR3_LEVELS, G->levels);
    CHECK(best::ticks(1, false) == 59 && best::ticks(1, true) == 1059 && best::ticks(2, true) == 1058);
    const auto write = [](const char* s) { std::ofstream("mods/hud/times.txt", std::ios::binary) << s; };
    write("; 4 10\nnothing\n99 5\n-1 5\n5 -7\n4+\n1+ 70  0:02.3  x\n\n2 450");
    best::open(folder, tomb::TR3_LEVELS, G->levels);
    CHECK(best::ticks(2, false) == 450 && best::ticks(2, true) == 0 && best::ticks(1, true) == 70 && best::ticks(1, false) == 0);
    for (const int l : {3, 4, 5}) CHECK(best::ticks(l, false) == 0 && best::ticks(l, true) == 0);
    {   // A file that cannot be read is not written over, not even later.
        const HANDLE h = CreateFileW(L"mods\\hud\\times.txt", GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(h != INVALID_HANDLE_VALUE);
        best::open(folder, tomb::TR3_LEVELS, G->levels);
        CloseHandle(h);
        best::add(1, false, 5);
        for (int i = 0; i < 1000; ++i) best::tick(TRML_TICK_PRE);
        CHECK(file_text("mods/hud/times.txt").find("2 450") != std::string::npos);
    }
    write("2 450\n2+ 700\n");
    best::open(folder, tomb::TR3_LEVELS, G->levels);
}

struct Pose { int32_t x, y, z; int16_t up, turn, roll; };
static void level();

// ---- the clock ----

static void on_the_screen() {
    const TrmlView& clock = g_views.at("clock");
    TrmlRect r = {};
    g_rows.at("clock_moves").value = 0;
    g_rows.at("pb").value = 0;
    g_rows.at("clock").value = 0;                    // with nothing to show it is not there
    field<int32_t>(tomb::IFACE_LEVEL) = 2;
    CHECK(clock.place(clock.user, 1920, 1080, &r) == 0);
    g_rows.at("clock").value = 1;
    g_rows.at("pb").value = 1;
    put_at(1);
    field<int32_t>(tomb::IFACE_LEVEL) = 0;
    CHECK(clock.place(clock.user, 1920, 1080, &r) == 0);
    field<int32_t>(tomb::IFACE_LEVEL) = 2;
    mem<int32_t>(G->level_timer) = (12 * 60 + 34) * 30 + 15;
    mem<uint8_t>(G->plus) = 0;
    best::add(2, true, 90000);                       // (none as a new game)
    for (int at = 1; at < 7; ++at) {
        put_at(at);
        CHECK(clock.place(clock.user, 1920, 1080, &r) == 1);
        CHECK(r.x > 0 && r.y > 0 && r.x + r.w < 1920 && r.y + r.h < 1080);
        CHECK((r.y < 540) == (at < 4) && (at % 3 == 1 ? r.x < 100 : at % 3 == 2 ? abs(2 * r.x + r.w - 1920) < 3 : r.x + r.w > (at == 3 ? 1600 : 1820)));
        for (const uint8_t graphics : {0, 1}) {      // what the game writes there itself, in its lines, is not covered
            field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
            CHECK(clock.place(clock.user, 1920, 1080, &r) == 1);
            // Where the bars end; the ammo is written lower, or, in III with the old graphics, at the bottom of the screen.
            static constexpr double RIGHT[3][2] = {{31, 17}, {31, 17}, {59, 31}}, LEFT[3] = {17, 17, 31}, AMMO[3] = {48, 48, 56};
            if (at == 1 && graphics) CHECK(r.y > LEFT[g_number - 1] * 4.5);
            if (at == 1 && graphics) CHECK(r.y < (LEFT[g_number - 1] + 5) * 4.5);
            if (at == 3) CHECK(r.y > RIGHT[g_number - 1][graphics] * 4.5 && r.y < (RIGHT[g_number - 1][graphics] + 5) * 4.5);
            if (at == 3) CHECK(g_number == 3 && !graphics ? r.x + r.w > 1820 : r.x + r.w < 1920 - (AMMO[g_number - 1] + 6) * 4.5);
            if (at == 5) CHECK(r.y + r.h < 218 * 4.5);
        }
        std::vector<uint32_t> pix(static_cast<size_t>(r.w) * r.h);
        TrmlFrame f = {sizeof f, r.w, r.h, pix.data(), 1, GetTickCount64(), nullptr};
        CHECK(clock.draw(clock.user, &f) == 1);
        size_t lit = 0, edge = 0;
        for (int y = 0; y < r.h; ++y)
            for (int x = 0; x < r.w; ++x) {
                const bool on = pix[static_cast<size_t>(y) * r.w + x] >> 24;
                lit += on;
                edge += on && (y == 0 || y == r.h - 1 || x == 0 || x == r.w - 1);
            }
        CHECK(lit > 500 && !edge);
        f.fresh = 0;
        CHECK(clock.draw(clock.user, &f) == 0);
        const auto normal = pix;                     // the best time is that of what is being played
        const auto again = [&] { return clock.place(clock.user, 1920, 1080, &r) == 1 && clock.draw(clock.user, &f) == 1; };
        CHECK(!again());
        mem<uint8_t>(G->plus) = 1;
        CHECK(again() && pix != normal);
        mem<uint8_t>(G->plus) = 0;
        CHECK(again() && pix == normal);
        if (at > 3) continue;
        BITMAPFILEHEADER h = {0x4D42, static_cast<DWORD>(54 + pix.size() * 4), 0, 0, 54};   // (to look at)
        BITMAPINFOHEADER i = {40, r.w, -r.h, 1, 32, 0, 0, 0, 0, 0, 0};
        if (FILE* out = fopen(at == 1 ? "clock-left.bmp" : at == 2 ? "clock.bmp" : "clock-right.bmp", "wb")) {
            fwrite(&h, sizeof h, 1, out);
            fwrite(&i, sizeof i, 1, out);
            fwrite(pix.data(), 4, pix.size(), out);
            fclose(out);
        }
    }
    // Without the best time: only the time, as large as before, and nothing else changes with the best time.
    for (const int at : {1, 3, 5}) {
        put_at(at);
        TrmlRect both = {};
        CHECK(clock.place(clock.user, 1920, 1080, &both) == 1);
        const auto drawing = [&](const TrmlRect& q) {
            std::vector<uint32_t> pix(static_cast<size_t>(q.w) * q.h);
            const TrmlFrame f = {sizeof f, q.w, q.h, pix.data(), 1, GetTickCount64(), nullptr};
            CHECK(clock.draw(clock.user, &f) == 1);
            return pix;
        };
        const auto with = drawing(both);
        g_rows.at("pb").value = 0;
        CHECK(clock.place(clock.user, 1920, 1080, &r) == 1);
        CHECK(r.w == both.w && r.x == both.x && r.h < both.h * 2 / 3 && (at < 4 ? r.y == both.y : r.y + r.h == both.y + both.h));
        const auto alone = drawing(r);
        const size_t row = static_cast<size_t>(r.w), last = row * (static_cast<size_t>(r.h) - 1);
        size_t lit = 0;
        for (size_t i = 0; i < alone.size(); ++i) lit += alone[i] >> 24 != 0;
        CHECK(lit > 500 && std::equal(alone.begin(), alone.begin() + static_cast<ptrdiff_t>(row * (static_cast<size_t>(r.h) * 9 / 10)), with.begin()));
        for (size_t i = 0; i < row; ++i) CHECK(!(alone[i] >> 24) && !(alone[last + i] >> 24));
        mem<uint8_t>(G->plus) = 1;
        CHECK(clock.place(clock.user, 1920, 1080, &r) == 1 && drawing(r) == alone);
        mem<uint8_t>(G->plus) = 0;
        g_rows.at("pb").value = 1;
    }
    // It moves for the bars that are there: at once, and back a while after they are gone.
    g_rows.at("clock_moves").value = 1;
    const auto top = [&] { return clock.place(clock.user, 1920, 1080, &r) == 1 ? r.y : -1; };
    const auto drawn = [&](uint32_t bars, uint32_t enemies = 0) { picture(bars, enemies); picture(bars, enemies); return top(); };
    const auto line = [](double n) { return static_cast<int>(n * 4.5); };
    constexpr uint32_t HEALTH = 1, AIR = 2, DASH = 4, COLD = 8, AMMO = 16;
    constexpr int EDGE = 32;                         // 3% of 1080
    for (const uint8_t graphics : {1, 0}) {
        field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
        put_at(3);
        drawn(0);
        Sleep(750);
        CHECK(top() == EDGE);
        const int health = drawn(HEALTH);
        CHECK(health > line(17) && health < line(22));
        picture(0);
        CHECK(top() == health);                      // (the picture before had it; then it waits)
        picture(0);
        CHECK(top() == health);
        Sleep(300);
        CHECK(top() == health && drawn(HEALTH) == health);
        drawn(0);
        Sleep(500);
        CHECK(top() == health);
        Sleep(250);
        CHECK(top() == EDGE);
        const int air = drawn(HEALTH | AIR);
        CHECK(graphics ? air == health : air > line(31) && air < line(36));
        const int ammo = drawn(HEALTH | AMMO), where = g_number == 2 && !graphics ? 54 : g_number == 3 ? 54 : 40;
        if (g_number == 3 && !graphics) CHECK(ammo == air);   // (it is elsewhere on the screen; still kept from the air)
        else CHECK(ammo > line(where) && ammo < line(where + 5));
        if (g_number == 3) {
            put_at(2);
            top();
            put_at(3);
            const int dash = drawn(HEALTH | DASH), cold = drawn(HEALTH | DASH | COLD);
            CHECK(dash > line(graphics ? 31 : 45) && dash < line(graphics ? 36 : 50));
            CHECK(graphics ? cold == dash : cold > line(59) && cold < line(64));
        }
        put_at(1);             // the other corner: chosen now, so without waiting
        CHECK(drawn(HEALTH | AMMO | DASH) == EDGE);
        g_flying = true;                             // (the cheats keep the air from being drawn)
        CHECK(drawn(HEALTH | AIR) == EDGE);
        g_flying = false;
        const int left = drawn(HEALTH | AIR);
        CHECK(graphics ? left > line(17) && left < line(22) : left == EDGE);
        if (g_number == 3) CHECK(graphics ? drawn(COLD) > line(31) : drawn(COLD) == EDGE);
        put_at(5);
        CHECK(drawn(HEALTH | AIR | AMMO) + r.h == 1080 - EDGE);
        CHECK(drawn(0, 1) + r.h < line(218) && r.y + r.h > line(213));
        CHECK(drawn(0, 0b101) + r.h < line(190) && r.y + r.h > line(185));
        for (const int at : {2, 4, 6}) {             // nothing of the game's is there
            put_at(at);
            const int still = drawn(0);
            CHECK(drawn(31, 15) == still && (at == 2 ? still == EDGE : still + r.h == 1080 - EDGE));
        }
    }
    field<uint8_t>(tomb::IFACE_FLAGS) = 1;
    put_at(3);
    g_rows.at("clock_moves").value = 0;              // fixed: whatever is there
    drawn(0);
    const int fixed = top();
    CHECK(drawn(31) == fixed && fixed > line(g_number == 3 ? 31 : 17) && r.x + r.w < 1920 - line(53));
    g_rows.at("clock_moves").value = 1;
    CHECK(drawn(0) == EDGE && r.x + r.w == 1920 - EDGE);
    CHECK(bars::shown(tomb::HEALTH) == false && (picture(1), picture(1), bars::shown(tomb::HEALTH)));
    bars::init([] {});                               // refused, as another mod is there already (this one): then as if it were fixed
    CHECK(drawn(0) == fixed && g_log.find("another mod") != std::string::npos);
    picture(1);
    picture(1);
    CHECK(bars::alive() && !bars::shown(tomb::HEALTH));
    show(TECHNICAL, ~0u);                            // (nor is it known when there is a picture)
    level();
    g_tick(nullptr, TRML_TICK_POST);
    panel::Lines l;
    technical::lines(l);
    CHECK(l.size() == PARTS[TECHNICAL].size() - 1 && l.back().parts.size() == 2);

    // The other mod is only where the bars are, not where the ammo is: what needs to know of each picture goes on.
    const tomb::Entry& ammo = G->bars[tomb::AMMO].draw;
    DWORD was;
    CHECK(VirtualProtect(g_base + ammo.rva, ammo.size, PAGE_EXECUTE_READWRITE, &was));
    memcpy(g_base + ammo.rva, ammo.bytes, ammo.size);
    static int seen = 0;
    g_log.clear();
    bars::init([] { ++seen; });
    CHECK(!bars::known() && bars::pictures() && g_log.find("where the bars are drawn") != std::string::npos && g_log.find("where the ammo is drawn") == std::string::npos);
    picture(1);
    picture(1);
    CHECK(seen == 2 && bars::alive() && !bars::shown(tomb::HEALTH) && drawn(0) == fixed);
    l.clear();
    technical::lines(l);
    CHECK(l.size() == PARTS[TECHNICAL].size() && l.back().parts.size() == 1);
}

// ---- a small level: one room of 12 by 12 squares, a wall across it but for its ends; Lara, and some enemies ----

static constexpr int SIDE = 12, WALL = 6, KIND = 7, TALL = 600, ITEMS = 8;
static uint8_t g_room[tomb::ROOM_SIZE], g_sectors[SIDE * SIDE * 12], g_items[ITEMS * tomb::ITEM_STRIDE], g_anim[0x28];
static int16_t g_frame[64] = {-150, 150, -TALL, 0, -200, 200};
static uint8_t* item(int n) { return g_items + static_cast<size_t>(n) * tomb::ITEM_STRIDE; }
static int16_t& points(int n) { return tomb::field<int16_t>(item(n), tomb::ITEM_HITPOINTS); }
static int16_t& kind(int n) { return tomb::field<int16_t>(item(n), tomb::ITEM_OBJECT); }
static uint8_t* object(int n) { return g_base + G->world.objects + static_cast<uint32_t>(n) * tomb::OBJECT_STRIDE; }
static void put(int n, double x, double z, int16_t is, int16_t hp) {   // in squares
    int32_t* at = &tomb::field<int32_t>(item(n), tomb::ITEM_POS);
    at[0] = static_cast<int32_t>(x * 1024);
    at[1] = 0;
    at[2] = static_cast<int32_t>(z * 1024);
    memcpy(&tomb::field<int32_t>(item(n), tomb::ITEM_POS_BEFORE), at, 12);
    tomb::field<uint16_t>(item(n), tomb::ITEM_FLAGS) = 0;
    kind(n) = is;
    points(n) = hp;
}
static void listed_items(std::vector<int> n) {
    *reinterpret_cast<int16_t*>(g_room + tomb::ROOM_ITEM_LIST) = static_cast<int16_t>(n.empty() ? -1 : n[0]);
    for (size_t i = 0; i < n.size(); ++i) tomb::field<int16_t>(item(n[i]), tomb::ITEM_NEXT_ITEM) = static_cast<int16_t>(i + 1 < n.size() ? n[i + 1] : -1);
}
static void look(const Pose& from) {
    reinterpret_cast<void (*)(const Pose*)>(g_base + P->make_view)(&from);
    mem<tomb::Point>(G->world.camera) = {from.x, from.y, from.z, 0};
}
static void level() {
    const tomb::World& w = G->world;
    for (int i = 0; i < SIDE * SIDE; ++i) {
        uint8_t* s = g_sectors + i * 12;
        const int x = i / SIDE, z = i % SIDE;
        const bool wall = x == 0 || z == 0 || x == SIDE - 1 || z == SIDE - 1 || (x == WALL && z < 10);
        memset(s, 0, 12);
        s[8] = s[10] = 255;
        s[9] = static_cast<uint8_t>(wall ? -127 : 0);
        s[11] = static_cast<uint8_t>(wall ? -127 : -16);
    }
    *reinterpret_cast<uint8_t**>(g_room + 0x10) = g_sectors;
    *reinterpret_cast<int16_t*>(g_room + 0x3C) = *reinterpret_cast<int16_t*>(g_room + 0x3E) = SIDE;
    *reinterpret_cast<int32_t*>(g_room + 0x38) = -16 * 256;
    mem<uint8_t*>(w.rooms) = g_room;
    mem<int16_t>(w.room_count) = 1;
    mem<uint8_t*>(w.items) = g_items;
    mem<uint8_t*>(w.lara_item) = item(0);
    // The way its animation is written down: one frame; in II and III its length is with it.
    *reinterpret_cast<const int16_t**>(g_anim) = g_frame;
    g_anim[8] = 1;
    g_anim[9] = g_number > 1 ? 20 : 0;
    mem<uint8_t*>(w.anims) = g_anim;
    for (const int k : {0, KIND, KIND + 1}) {
        *reinterpret_cast<int16_t*>(object(k)) = 5;
        object(k)[tomb::OBJECT_FLAGS] = k == KIND + 1 ? 1 : 3;     // (the last one is no enemy: a thing)
        *reinterpret_cast<int16_t*>(object(k) + tomb::OBJECT_HITPOINTS) = 20;
    }
    put(0, 2.5, 5.5, 0, 734);
    put(1, 4.5, 5.5, KIND, 20);
    put(2, 8.5, 5.5, KIND, 20);                      // (behind the wall)
    put(3, 4.5, 3.5, KIND + 1, 20);
    listed_items({3, 0, 1, 2});
    mem<float>(w.fov) = 0.6f;
    mem<float>(w.fov_before) = 0.5f;
    mem<int32_t>(w.frame_frac) = 256;
    look({1536, -1000, 5632, 0, 0x4000, 0});         // behind her, towards the first one
    mem<int32_t>(G->level_timer) = 900;
}

static std::vector<uint32_t> outlined(const TrmlRect& r, const std::string& s, int px, Ink ink) {
    std::vector<uint32_t> pix(static_cast<size_t>(r.w) * r.h);
    draw_outlined({pix.data(), r.w, r.h}, s.c_str(), px, ink);
    return pix;
}
static int g_h = 1080;
static bool placed(const std::string& view, TrmlRect& r) {
    const TrmlView& v = g_views.at(view);
    r = {};
    return v.place(v.user, g_h * 16 / 9, g_h, &r) == 1;
}
static std::vector<uint32_t> drawing(const std::string& view, const TrmlRect& r) {
    const TrmlView& v = g_views.at(view);
    std::vector<uint32_t> pix(static_cast<size_t>(r.w) * r.h);
    TrmlFrame f = {sizeof f, r.w, r.h, pix.data(), 1, GetTickCount64(), nullptr};
    CHECK(v.draw(v.user, &f) == 1);
    f.fresh = 0;
    CHECK(v.draw(v.user, &f) == 0);                  // (nothing has changed)
    return pix;
}
// With the other graphics it is drawn again, in another way, and back.
static bool follows_the_graphics(const std::string& view) {
    const TrmlView& v = g_views.at(view);
    TrmlRect r;
    if (!placed(view, r)) return false;
    const auto before = drawing(view, r);
    auto pix = before;
    TrmlFrame f = {sizeof f, r.w, r.h, pix.data(), 0, GetTickCount64(), nullptr};
    uint8_t& graphics = field<uint8_t>(tomb::IFACE_FLAGS);
    graphics ^= 1;
    const bool there = placed(view, r) && r.w == f.w && r.h == f.h && v.draw(v.user, &f) == 1 && pix != before;
    graphics ^= 1;
    return placed(view, r) && v.draw(v.user, &f) == 1 && pix == before && there;
}
// To look at: all that is on the screen now, on a picture of its own, with the bars as the game has them, more or less.
static void to_look_at(const char* file, bool clock = false) {   // clock: also the sections at the edge
    const int w = g_h * 16 / 9;
    std::vector<uint32_t> all(static_cast<size_t>(w) * g_h);
    for (int y = 0; y < g_h; ++y)
        for (int x = 0; x < w; ++x) all[static_cast<size_t>(y) * w + x] = 0xFF000000u | static_cast<uint32_t>(0x3A3226 + (x / 90 + y / 90) % 2 * 0x141210);
    for (int b = 0; b < bars::ALL; ++b)
        if (bars::shown(b) && b != tomb::AMMO) {
            const TrmlRect r = bars::place(b, w, g_h);
            const int t = g_h / tomb::HUD_LINES;
            static constexpr uint32_t COLOURS[] = {0xFFB03020, 0xFF3070C0, 0xFF40A040, 0xFF70B0D0, 0, 0xFFC09020, 0xFFC09020, 0xFFC09020, 0xFFC09020};
            for (int y = 0; y < r.h; ++y)
                for (int x = 0; x < r.w; ++x) {
                    const bool rim = y < t || x < t || y >= r.h - t || x >= r.w - t;
                    all[static_cast<size_t>(r.y + y) * w + r.x + x] = rim ? 0xFF748474 : x < r.w * 7 / 10 ? COLOURS[b] : 0xFF000000;
                }
        }
    for (const auto& [id, v] : g_views) {
        TrmlRect r;
        if ((!clock && std::find(std::begin(VIEWS), std::end(VIEWS), id) != std::end(VIEWS)) || !placed(id, r)) continue;
        std::vector<uint32_t> pix(static_cast<size_t>(r.w) * r.h);
        const TrmlFrame f = {sizeof f, r.w, r.h, pix.data(), 1, GetTickCount64(), nullptr};
        v.draw(v.user, &f);
        for (int y = 0; y < r.h; ++y)
            for (int x = 0; x < r.w; ++x) {
                const uint32_t s = pix[static_cast<size_t>(y) * r.w + x], a = 255 - (s >> 24);
                uint32_t& d = all[static_cast<size_t>(r.y + y) * w + r.x + x];
                uint32_t out = 0;
                for (int c = 0; c < 32; c += 8) out |= std::min(255u, ((s >> c) & 0xFF) + ((d >> c) & 0xFF) * a / 255) << c;
                d = out;
            }
    }
    const BITMAPFILEHEADER h = {0x4D42, static_cast<DWORD>(54 + all.size() * 4), 0, 0, 54};
    const BITMAPINFOHEADER i = {40, w, -g_h, 1, 32, 0, 0, 0, 0, 0, 0};
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&h), sizeof h);
    out.write(reinterpret_cast<const char*>(&i), sizeof i);
    out.write(reinterpret_cast<const char*>(all.data()), static_cast<std::streamsize>(all.size() * 4));
}

// ---- the numbers on the bars ----

static void on_the_bars() {
    level();
    const uint32_t mine = g_number == 3 ? 15 : 3;    // the bars of this game
    int16_t* const info = &mem<int16_t>(G->world.lara_info);
    info[tomb::INFO_AIR / 2] = 1234;
    if (g_number == 3) {
        info[tomb::INFO_SPRINT / 2] = 77;
        info[tomb::INFO_WARMTH / 2] = 345;
    }
    tomb::Boss* const bosses = &mem<tomb::Boss>(G->world.bosses);
    points(1) = 13;
    bosses[0] = {item(1), 30, 65, 65};
    const auto is = [](int bar, const std::string& text) {
        TrmlRect r;
        const std::string view = "bar_" + std::to_string(bar);
        return placed(view, r) && drawing(view, r) == outlined(r, text, r.h * 64 / 100, ON_BAR);
    };
    TrmlRect r;
    for (const int h : {18, 27, 40, 81}) {           // digits in the middle of the bar, at any size ("/" reaches lower)
        const auto pix = outlined({0, 0, h * 11, h}, "1000", h * 64 / 100, ON_BAR);
        const auto ink = [&](int y) { return std::any_of(pix.begin() + y * h * 11, pix.begin() + (y + 1) * h * 11, [](uint32_t p) { return p >> 24 > 0xA0; }); };
        int top = 0, below = 0;
        while (top < h && !ink(top)) ++top;
        while (below < h && !ink(h - 1 - below)) ++below;
        CHECK(top > 0 && below > 0 && std::abs(top - below) <= 1 + h / 15);
    }
    for (const uint8_t graphics : {1, 0}) {
        field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
        picture(mine, 1);
        picture(mine, 1);
        CHECK(is(tomb::HEALTH, "734 / 1000") && is(tomb::AIR, "1234 / 1800") && is(tomb::BARS, "13 / 20"));
        CHECK(g_number == 3 ? is(tomb::DASH, "77 / 120") && is(tomb::COLD, "345 / 600") : !placed("bar_2", r) && !placed("bar_3", r));
        CHECK(!placed("bar_4", r) && !placed("bar_6", r));
        // On them, line for line.
        CHECK(placed("bar_0", r) && r.x == 1920 - 495 && r.y == 36 && r.w == 468 && r.h == 40);
        CHECK(placed("bar_1", r) && r.x == (graphics ? 27 : 1920 - 495) && r.y == (graphics ? 36 : 99));
        CHECK(placed("bar_5", r) && r.x == 960 - 234 && r.y == 981);
        if (g_number == 3) {
            CHECK(placed("bar_2", r) && r.x == 1920 - 495 && r.y == (graphics ? 99 : 162));
            CHECK(placed("bar_3", r) && r.x == (graphics ? 27 : 1920 - 495) && r.y == (graphics ? 99 : 225));
        }
        CHECK(follows_the_graphics("bar_0") && follows_the_graphics("bar_5"));
        to_look_at(graphics ? "bars.bmp" : "bars-old.bmp");
    }
    field<uint8_t>(tomb::IFACE_FLAGS) = 1;
    picture(1);                                      // only what is there; it follows what changes
    picture(1);
    points(0) = -5;
    picture(1);
    CHECK(is(tomb::HEALTH, "0 / 1000") && !placed("bar_1", r) && !placed("bar_5", r));
    points(0) = 734;
    // A challenge: scales, in percent, of how much she can have and of how much they can take. The game writes them down when it starts, so
    // here they are empty. (Hers are 0x266 before theirs in all three.)
    field<uint32_t>(tomb::IFACE_CHALLENGE) = 1;
    int16_t* const scale = &mem<int16_t>(G->world.toughness);
    int16_t* const hers = &mem<int16_t>(G->world.toughness - 0x266);
    CHECK(!hers[field<uint8_t>(0x9E4)] && !scale[2]);
    hers[field<uint8_t>(0x9E4)] = 120;
    scale[2] = 150;
    field<uint8_t>(tomb::IFACE_TOUGHNESS) = 2;
    picture(1, 1);
    picture(1, 1);
    CHECK(is(tomb::HEALTH, "734 / 1200") && is(tomb::BARS, "13 / 30"));
    hers[field<uint8_t>(0x9E4)] = 50;                // (more than she can have: there is no such bar)
    picture(1, 1);
    CHECK(is(tomb::HEALTH, "500 / 500"));
    hers[field<uint8_t>(0x9E4)] = scale[2] = 0;
    field<uint32_t>(tomb::IFACE_CHALLENGE) = 0;
    picture(1);
    // Between levels; when nothing is being drawn (a film); switched off.
    mem<uint8_t*>(G->world.lara_item) = nullptr;
    picture(1);
    mem<uint8_t*>(G->world.lara_item) = item(0);
    CHECK(placed("bar_0", r));
    Sleep(300);
    CHECK(!placed("bar_0", r));
    picture(1);
    CHECK(placed("bar_0", r));
    g_rows.at("bar_values").value = 0;
    CHECK(!placed("bar_0", r));
    g_rows.at("bar_values").value = 1;
    bosses[0] = {};
}

// ---- what enemies lose ----

static void on_the_enemies() {
    level();
    const auto tick = [](auto&& hers, auto&& others) {   // one of the game's: her move, then all the rest
        g_tick(nullptr, TRML_TICK_PRE);
        hers();
        g_tick(nullptr, TRML_TICK_POST);
        others();
        ++mem<int32_t>(G->level_timer);
    };
    const auto nothing = [] {};
    struct Seen { std::string id; TrmlRect r; };
    const auto seen = [] {
        picture(0);
        std::vector<Seen> all;
        for (int i = 0; g_views.count("hit_" + std::to_string(i)); ++i)
            if (Seen s = {"hit_" + std::to_string(i), {}}; placed(s.id, s.r)) all.push_back(s);
        return all;
    };
    const auto is = [&](const Seen& s, const std::string& text, bool last) {
        const int px = g_h * (last ? 54 : 40) / 1000;
        return s.r.w == px * 4 && drawing(s.id, s.r) == outlined(s.r, text, s.r.h * 2 / 3, last ? KILLED : HURT);
    };
    const auto again = [&] {                         // as after another level: nobody has been seen yet, no number is there
        level();
        mem<int32_t>(G->level_timer) += 100;
        tick(nothing, nothing);
        CHECK(seen().empty());
    };

    // Her shot, once. It is above the enemy, seen from where the camera is, and rises.
    again();
    tick([] { points(1) -= 2; }, nothing);
    auto s = seen();
    CHECK(s.size() == 1 && is(s[0], "2", false));
    const TrmlRect first = s[0].r;
    const double ahead = 4.5 * 1024 - 1536, down = 1000 - TALL;   // the camera looks along x
    const double y = 540 + down / ahead / 0.6 * 540;
    CHECK(std::abs(first.x + first.w / 2 - 960) <= 1 && first.y + first.h <= y + 1 && first.y + first.h > y - 30);
    Sleep(300);
    s = seen();
    CHECK(s.size() == 1 && s[0].r.y < first.y - 30 && s[0].r.y > first.y - 97 && s[0].r.x == first.x);
    mem<int32_t>(G->world.frame_frac) = 0;           // the picture of a tick before: it still saw less, so all is larger
    CHECK((s = seen()).size() == 1);
    double px = 0, py = 0;
    CHECK(scene::project({4.5 * 1024, 0, 5.5 * 1024 + 512}, 1920, 1080, px, py) && std::abs(px - (960 - 512 / ahead / 0.5 * 540)) < 1.5 &&
          std::abs(py - (540 + 1000 / ahead / 0.5 * 540)) < 1.5);
    mem<int32_t>(G->world.frame_frac) = 256;
    look({1536, -1000, 5632, 0, -0x4000, 0});        // she looks away, and back
    CHECK(seen().empty());
    look({1536, -1000, 5632, 0, 0x4000, 0});
    CHECK(seen().size() == 1);
    // The next ones are beside it; what is lost at once is one number; the last one is large. Then they are gone.
    tick(nothing, [] { points(1) -= 4; });           // (a grenade, fire, another enemy: not in her move)
    tick([] { points(1) -= 1; }, nothing);
    s = seen();
    CHECK(s.size() == 2 && is(s[1], "5", false) && s[1].r.x > first.x + 20);
    Sleep(200);
    tick([] { points(1) -= 24; }, nothing);
    s = seen();
    CHECK(s.size() == 3 && is(s[2], "24", true) && s[2].r.x < first.x);
    CHECK(follows_the_graphics(s[0].id));
    to_look_at("damage.bmp");
    tick([] { points(1) -= 3; }, [] { points(1) = tomb::GONE; });   // it is dead: nothing more
    CHECK(seen().size() == 3);
    Sleep(1000);
    s = seen();
    CHECK(s.size() <= 1);                            // (fading)
    for (const auto& n : s) CHECK(drawing(n.id, n.r) != outlined(n.r, "24", n.r.h * 2 / 3, KILLED));
    Sleep(200);
    CHECK(seen().empty());

    // Blown up: it is out of the room's list at once. One that only goes away was not hit.
    again();
    tick([] { points(1) = tomb::GONE; tomb::field<uint16_t>(item(1), tomb::ITEM_FLAGS) = tomb::ITEM_HIT; listed_items({3, 0, 2}); }, nothing);
    CHECK((s = seen()).size() == 1 && is(s[0], "20", true));
    tomb::field<uint16_t>(item(1), tomb::ITEM_FLAGS) = 0;
    again();
    tick([] { points(1) = tomb::GONE; }, nothing);
    CHECK(seen().empty());
    // Behind the wall: not shown, but for the one her guns point at, or when the camera is on its side.
    again();
    tick([] { points(2) -= 3; }, nothing);
    CHECK(seen().empty());
    mem<uint8_t*>(G->world.lara_info + tomb::INFO_TARGET) = item(2);
    tick([] { points(2) -= 3; }, nothing);
    CHECK((s = seen()).size() == 1 && is(s[0], "3", false));
    mem<uint8_t*>(G->world.lara_info + tomb::INFO_TARGET) = nullptr;
    again();
    look({10 * 1024, -1000, 5632, 0, -0x4000, 0});
    tick([] { points(2) -= 3; }, nothing);
    CHECK((s = seen()).size() == 1 && is(s[0], "3", false));
    // Who is healed, who comes to the place of another, who is invisible, a thing, Lara: nothing.
    again();
    tick([] { points(1) += 5; points(3) -= 1; points(0) -= 100; tomb::field<uint16_t>(item(2), tomb::ITEM_FLAGS) = tomb::ITEM_INVISIBLE; points(2) -= 1; }, nothing);
    tick([] { kind(1) = 0; points(1) = 3; }, nothing);
    tick(nothing, nothing);
    CHECK(seen().empty() && damage::most(item(1)) == 20);
    tomb::field<uint16_t>(item(2), tomb::ITEM_FLAGS) = 0;
    // A save that was loaded, another level: what is different now nobody has lost.
    for (const int later : {-300, 2, 5000}) {
        again();
        tick([] { points(1) -= 1; }, nothing);
        CHECK(seen().size() == 1);
        mem<int32_t>(G->level_timer) += later;
        points(1) = 4;
        tick(nothing, nothing);
        CHECK(seen().empty());
    }
    again();
    ++field<int32_t>(tomb::IFACE_LEVEL);
    points(1) = 4;
    tick(nothing, nothing);
    --field<int32_t>(tomb::IFACE_LEVEL);
    CHECK(seen().empty());
    // Those the game fills up again.
    for (const int is_kind : {int{tomb::TR1_DOUBLE}, int{tomb::TR3_SOPHIA}, int{tomb::TR3_TONY}}) {
        object(is_kind)[tomb::OBJECT_FLAGS] = 3;
        again();
        kind(1) = static_cast<int16_t>(is_kind);
        tick(nothing, nothing);
        const auto hit = [&] { tick([] { points(1) -= 1; }, nothing); return seen().size(); };
        CHECK(hit() == (is_kind == tomb::TR1_DOUBLE ? g_number != 1 : g_number != 3));
        again();
        kind(1) = static_cast<int16_t>(is_kind);
        tomb::field<int16_t>(item(1), tomb::ITEM_PHASE) = 2;
        tick(nothing, nothing);
        CHECK(hit() == (is_kind == tomb::TR3_TONY || (is_kind == tomb::TR1_DOUBLE ? g_number != 1 : g_number != 3)));
        tomb::field<int16_t>(item(1), tomb::ITEM_PHASE) = 0;
    }
    // Many at once: no more than there is room for. Near and tall: still on the screen. Small windows. Switched off.
    again();
    look({4 * 1024, -100, 5632, 0, 0x4000, 0});
    tick([] { points(1) -= 1; }, nothing);
    for (const int h : {480, 1080, 2160}) {
        g_h = h;
        s = seen();
        CHECK(s.size() == 1 && s[0].r.y >= 0 && s[0].r.x >= 0 && s[0].r.x + s[0].r.w <= h * 16 / 9 && s[0].r.y + s[0].r.h <= h && is(s[0], "1", false));
    }
    g_h = 1080;
    g_rows.at("damage").value = 0;
    CHECK(seen().empty());
    Sleep(200);
    tick([] { points(1) -= 1; }, nothing);
    g_rows.at("damage").value = 1;
    CHECK(seen().size() == 1);                       // (only the one of before)
    // The most one can have: what it began with, if that is more than others of its kind.
    again();
    points(1) = 8;
    CHECK(damage::most(item(1)) == 20);
    level();
    points(1) = 90;
    mem<int32_t>(G->level_timer) += 1000;
    tick(nothing, nothing);
    points(1) = 8;
    CHECK(damage::most(item(1)) == 90);
}

// ---- what Lara loses, and gets back ----

static void on_lara() {
    level();
    int16_t& hers = points(0);
    const auto tick = [](auto&& in_her_move, auto&& after) {
        g_tick(nullptr, TRML_TICK_PRE);
        in_her_move();
        g_tick(nullptr, TRML_TICK_POST);
        after();
        ++mem<int32_t>(G->level_timer);
    };
    const auto nothing = [] {};
    const auto idle = [&] { tick(nothing, nothing); };
    struct Seen { std::string id; TrmlRect r; };
    const auto seen = [] {                           // from top to bottom: the newest first
        picture(1);
        std::vector<Seen> all;
        for (int i = 0; g_views.count("lara_" + std::to_string(i)); ++i)
            if (Seen s = {"lara_" + std::to_string(i), {}}; placed(s.id, s.r)) all.push_back(s);
        std::sort(all.begin(), all.end(), [](const Seen& a, const Seen& b) { return a.r.y + a.r.h / 2 < b.r.y + b.r.h / 2; });
        return all;
    };
    const auto is = [&](const Seen& s, const std::string& text, bool last = false) {
        std::vector<uint32_t> pix(static_cast<size_t>(s.r.w) * s.r.h);
        draw_outlined({pix.data(), s.r.w, s.r.h}, text.c_str(), s.r.h * 2 / 3, text[0] == '-' ? KILLED : HEALED, ALIGN_RIGHT);
        return s.r.w == g_h * (last ? 54 : 40) / 1000 * 5 && drawing(s.id, s.r) == pix;
    };
    const auto again = [&](int16_t with = 734) {     // as after a save that was loaded
        level();
        hers = with;
        mem<int32_t>(G->level_timer) += 7000;
        static bool there = false;                   // (somewhere else than the time before)
        tomb::field<int32_t>(item(0), tomb::ITEM_POS) += (there = !there) ? 4000 : 2000;
        idle();
        CHECK(seen().empty());
    };
    const TrmlRect bar = bars::place(tomb::HEALTH, 1920, 1080);

    // Hurt, in her move or after it: beside her bar, as high as it is. It stays there.
    for (const bool after : {false, true}) {
        again();
        const auto bite = [&] { hers -= 100; };
        if (after) tick(nothing, bite);
        else tick(bite, nothing);
        idle();
        auto s = seen();
        CHECK(s.size() == 1 && is(s[0], "-100") && s[0].r.x + s[0].r.w < bar.x && s[0].r.x + s[0].r.w > bar.x - 20);
        CHECK(std::abs(2 * s[0].r.y + s[0].r.h - 2 * bar.y - bar.h) <= 2 && follows_the_graphics(s[0].id));
        const auto first = s[0].r;
        Sleep(300);
        s = seen();
        CHECK(s.size() == 1 && s[0].r.y == first.y && is(s[0], "-100"));
    }
    // Another one is a number of its own, and the one before makes room; then a medipack, all that was left, and nothing more.
    tick([&] { hers -= 35; }, nothing);
    idle();
    Sleep(150);
    auto s = seen();
    CHECK(s.size() == 2 && is(s[0], "-35") && is(s[1], "-100") && !meet({s[0].r.x, s[0].r.y + s[0].r.h / 5, s[0].r.w, s[0].r.h * 3 / 5}, {s[1].r.x, s[1].r.y + s[1].r.h / 5, s[1].r.w, s[1].r.h * 3 / 5}));
    tick(nothing, [&] { hers = std::min(1000, hers + 500); });
    idle();
    Sleep(150);
    s = seen();
    CHECK(hers == 1000 && s.size() == 3 && is(s[0], "+401"));
    Sleep(110);
    tick([&] { hers = -1; }, nothing);               // (what kills at once; a hit that is more than she had left)
    idle();
    Sleep(150);
    for (const uint8_t graphics : {1, 0}) {
        field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
        picture(1);
        to_look_at(graphics ? "lara.bmp" : "lara-old.bmp");
    }
    field<uint8_t>(tomb::IFACE_FLAGS) = 1;
    s = seen();
    CHECK(s.size() >= 3 && is(s[0], "-1000", true) && is(s[1], "+401"));
    tick([&] { hers = -30; }, [&] { hers = tomb::GONE; });
    idle();
    CHECK(seen().size() <= 4 && is(seen()[0], "-1000", true));
    Sleep(1500);
    s = seen();
    CHECK(s.size() == 1 && !is(s[0], "-1000", true));   // (fading)
    Sleep(300);
    CHECK(seen().empty());
    again(40);
    tick([&] { hers -= 100; }, nothing);
    idle();
    CHECK((s = seen()).size() == 1 && is(s[0], "-40", true));

    // Fire: a little in every tick is one number that grows, and stays as long as it goes on.
    again(1000);
    for (int i = 0; i < 70; ++i) {
        tick(nothing, [&] { hers -= 7; });
        Sleep(30);
        if (i > 0) CHECK(seen().size() == 1);
        if (i == 40) CHECK(is(seen()[0], "-" + std::to_string(7 * 40)));
    }
    idle();
    CHECK((s = seen()).size() == 1 && is(s[0], "-490"));
    tick(nothing, [&] { hers += 100; });             // (in the meantime something else)
    tick(nothing, [&] { hers -= 7; });
    idle();
    Sleep(150);
    CHECK((s = seen()).size() == 2 && is(s[0], "+100") && is(s[1], "-497"));

    // God Mode gives back what she has lost, before this mod's turn or after it, in her move or after: nothing.
    again(1000);
    for (int i = 0; i < 4; ++i) {
        const auto hurt = [&] { hers -= 90; };
        const auto back = [&] { hers = 1000; };
        const bool after = i & 1, late = i & 2;
        for (int n = 0; n < 3; ++n) {
            if (n == 1 && !after) hurt();
            if (!late) back();
            g_tick(nullptr, TRML_TICK_PRE);
            back();
            if (n == 1 && after) hurt();
            if (!late) back();
            g_tick(nullptr, TRML_TICK_POST);
            back();
            ++mem<int32_t>(G->level_timer);
        }
        CHECK(seen().empty());
    }

    // While the inventory is open the level's time goes on by itself, and she does not move: a medipack from there counts, also when something
    // pushes her as it closes. A save that was loaded, another level, a new beginning: what is different then she has not lost or got back.
    int32_t* const at = &tomb::field<int32_t>(item(0), tomb::ITEM_POS);
    again(300);
    mem<int32_t>(G->level_timer) += 200;
    hers += 500;
    at[2] += 100;
    idle();
    CHECK((s = seen()).size() == 1 && is(s[0], "+500"));
    for (int i = 0; i < 6; ++i) {
        again(300);
        tick([&] { hers -= 10; }, nothing);
        idle();
        CHECK(seen().size() == 1);
        hers = 900;
        if (i == 0) mem<int32_t>(G->level_timer) -= 300;
        if (i == 1) mem<int32_t>(G->level_timer) += 300, at[0] -= 700;
        if (i == 2) mem<int32_t>(G->level_timer) += 300, at[1] += 256;
        if (i == 3) mem<int32_t>(G->level_timer) += 300, ++tomb::field<int16_t>(item(0), tomb::ITEM_ANIM);
        if (i == 4) ++field<int32_t>(tomb::IFACE_LEVEL);
        if (i == 5) mem<int32_t>(G->level_timer) = 0;
        idle();
        idle();
        CHECK(seen().empty());
        if (i == 3) --tomb::field<int16_t>(item(0), tomb::ITEM_ANIM);
        if (i == 4) --field<int32_t>(tomb::IFACE_LEVEL);
    }
    mem<uint8_t*>(G->world.lara_item) = nullptr;     // (between levels)
    idle();
    CHECK(seen().empty());
    mem<uint8_t*>(G->world.lara_item) = item(0);

    // More than there is room for; at every size, clear of the bars and on the screen; nothing while no picture is drawn; switched off.
    again(1000);
    for (int i = 0; i < 6; ++i) {
        tick([&] { hers += i % 2 ? 50 : -100; }, nothing);
        idle();
    }
    CHECK((s = seen()).size() == 2);                 // (all at once: what she lost, and what she got back)
    again(1000);
    for (int i = 0; i < 6; ++i) {
        tick([&] { hers -= 101 + i; }, nothing);
        idle();
        if (i < 5) Sleep(260);
    }
    Sleep(130);
    s = seen();
    CHECK(s.size() == 4 && is(s[0], "-106") && is(s[3], "-103"));
    again(1000);
    tick([&] { hers = 0; }, nothing);
    idle();
    for (const int h : {480, 768, 1080, 1440, 2160}) {
        g_h = h;
        for (const uint8_t graphics : {1, 0}) {
            field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
            s = seen();
            const TrmlRect b = bars::place(tomb::HEALTH, h * 16 / 9, h);
            if (at_the_edge(drawing(s[0].id, s[0].r), s[0].r)) printf("%d lines, graphics %d: %d by %d, the text takes %d\n", h, graphics, s[0].r.w, s[0].r.h, text_width("-1000", s[0].r.h * 2 / 3));
            CHECK(s.size() == 1 && s[0].r.x > h && s[0].r.y >= 0 && s[0].r.x + s[0].r.w < b.x && is(s[0], "-1000", true) && !at_the_edge(drawing(s[0].id, s[0].r), s[0].r));
        }
    }
    field<uint8_t>(tomb::IFACE_FLAGS) = 1;
    g_h = 1080;
    TrmlRect r;
    Sleep(300);
    CHECK(!placed(s[0].id, r));
    CHECK(seen().size() == 1);
    g_rows.at("lara_damage").value = 0;
    CHECK(seen().empty());
    hers = 500;
    idle();
    idle();
    g_rows.at("lara_damage").value = 1;
    CHECK((s = seen()).size() == 1 && is(s[0], "-1000", true));   // (only the one of before)
}

// ---- the health of the one she aims at ----

static void on_the_target() {
    level();
    mem<int32_t>(G->level_timer) += 5000;            // (nothing is known of the enemies of before)
    const auto tick = [] { g_tick(nullptr, TRML_TICK_PRE); g_tick(nullptr, TRML_TICK_POST); ++mem<int32_t>(G->level_timer); };
    tick();
    uint8_t*& aim = mem<uint8_t*>(G->world.lara_info + tomb::INFO_TARGET);
    TrmlRect r;
    const auto seen = [&] { picture(0); return placed("target", r); };
    const auto nobody = [&] { aim = nullptr; mem<uint8_t*>(G->world.lara_item) = nullptr; picture(0); mem<uint8_t*>(G->world.lara_item) = item(0); };
    // How much of it is red, in parts of all, on the first line that is; how much of the screen behind it can be seen through its rim.
    const auto red = [&] {                           // (without the numbers, which are over it)
        double& numbers = g_rows.at("bar_values").value;
        const double were = std::exchange(numbers, 0);
        CHECK(placed("target", r));
        const auto pix = drawing("target", r);
        numbers = were;
        CHECK(placed("target", r));
        const int rim = r.h * 2 / 9;
        int n = 0;
        for (int x = rim; x < r.w - rim; ++x) n += (pix[static_cast<size_t>(rim) * r.w + x] >> 16 & 0xFF) > 0x40;
        return static_cast<double>(n) / (r.w - 2 * rim);
    };
    const auto solid = [&] { return drawing("target", r)[0] >> 24; };
    // Where the top of the first one should be now, on the screen.
    const auto over = [&](double x, double z, double tall) {
        double px = 0, py = 0;
        CHECK(scene::project({x, -tall, z}, 1920, 1080, px, py));
        return std::abs(r.x + r.w / 2 - px) <= 1.5 && std::abs(r.y + 31 - py) <= 1.5;
    };

    nobody();
    CHECK(!seen());
    aim = item(1);
    points(1) = 13;
    CHECK(seen() && r.w == 189 && r.h == 22 && over(4.5 * 1024, 5.5 * 1024, TALL));
    for (const uint8_t graphics : {0, 1}) {          // (it ends with the new ones)
        field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
        CHECK(seen() && std::abs(red() - 13 / 20.0) < 0.01 && follows_the_graphics("target"));
        to_look_at(graphics ? "target-new.bmp" : "target-old.bmp");
    }
    // With the numbers of the other bars, or without them.
    const auto with = drawing("target", r);
    CHECK(std::abs(red() - 13 / 20.0) < 0.01 && solid() == 255);
    g_rows.at("bar_values").value = 0;
    CHECK(seen());
    const auto without = drawing("target", r);
    const auto digits = outlined(r, "13 / 20", r.h * 64 / 100, ON_BAR);
    CHECK(with != without);
    for (size_t i = 0; i < with.size(); ++i)
        if (digits[i] == 0 ? with[i] != without[i] : digits[i] >> 24 == 255 && with[i] != digits[i]) { CHECK(!"the numbers on it"); break; }
    std::vector<uint32_t> bar(without.size());
    draw_enemy_bar({bar.data(), r.w, r.h}, 650, true);
    CHECK(without == bar);
    g_rows.at("bar_values").value = 1;
    points(1) = 1;
    CHECK(seen() && red() > 0.04 && red() < 0.06);
    points(1) = 20;
    CHECK(seen() && red() > 0.99);
    // It goes with the enemy, also between two ticks.
    int32_t* const was = &tomb::field<int32_t>(item(1), tomb::ITEM_POS_BEFORE);
    was[2] -= 200;
    mem<int32_t>(G->world.frame_frac) = 0;
    CHECK(seen() && over(4.5 * 1024, 5.5 * 1024 - 200, TALL));
    mem<int32_t>(G->world.frame_frac) = 128;
    CHECK(seen() && over(4.5 * 1024, 5.5 * 1024 - 100, TALL));
    was[2] -= 5000;                                  // (it has been put here)
    CHECK(seen() && over(4.5 * 1024, 5.5 * 1024, TALL));
    was[2] += 5200;
    mem<int32_t>(G->world.frame_frac) = 256;
    // It does not nod with it.
    g_frame[2] = -TALL - 200;
    CHECK(seen() && !over(4.5 * 1024, 5.5 * 1024, TALL + 200));
    const int soon = r.y;
    for (int i = 0; i < 100; ++i) { Sleep(10); picture(0); }
    CHECK(seen() && r.y < soon - 10 && over(4.5 * 1024, 5.5 * 1024, TALL + 200));
    g_frame[2] = -TALL;
    nobody();
    CHECK(!seen());
    // Her guns leave it: it stays a little, and fades. Another one: at once.
    aim = item(1);
    CHECK(seen() && over(4.5 * 1024, 5.5 * 1024, TALL));
    aim = nullptr;
    Sleep(100);
    CHECK(seen() && solid() == 255);
    Sleep(350);
    CHECK(seen() && solid() < 200 && solid() > 20);
    Sleep(300);
    CHECK(!seen());
    aim = item(1);
    CHECK(seen() && solid() == 255);
    aim = item(2);
    points(2) = 5;
    CHECK(seen() && std::abs(red() - 0.25) < 0.01 && over(8.5 * 1024, 5.5 * 1024, TALL));
    kind(2) = KIND + 1;                              // its place has been taken
    aim = nullptr;
    CHECK(!seen());
    kind(2) = KIND;
    // Killed: empty for a little. Blown up: also, where it was.
    aim = item(1);
    CHECK(seen());
    points(1) = -4;
    CHECK(seen() && red() == 0 && drawing("target", r) != with);
    to_look_at("target-dead.bmp");
    Sleep(700);
    CHECK(!seen());
    points(1) = 20;
    CHECK(seen());
    points(1) = tomb::GONE;
    tomb::field<uint16_t>(item(1), tomb::ITEM_FLAGS) = tomb::ITEM_INVISIBLE | tomb::ITEM_HIT;
    aim = nullptr;
    tomb::field<int32_t>(item(1), tomb::ITEM_POS) = 0;
    CHECK(seen() && red() == 0 && over(4.5 * 1024, 5.5 * 1024, TALL));
    nobody();
    // Nobody to show: invisible, a thing, those the game fills up again.
    level();
    aim = item(1);
    tomb::field<uint16_t>(item(1), tomb::ITEM_FLAGS) = tomb::ITEM_INVISIBLE;
    CHECK(!seen());
    tomb::field<uint16_t>(item(1), tomb::ITEM_FLAGS) = 0;
    aim = item(3);
    CHECK(!seen());
    aim = item(1);
    for (const auto& [is, game] : {std::pair{int{tomb::TR1_DOUBLE}, 1}, {int{tomb::TR3_SOPHIA}, 3}, {int{tomb::TR3_TONY}, 3}}) {
        object(is)[tomb::OBJECT_FLAGS] = 3;
        kind(1) = static_cast<int16_t>(is);
        CHECK(seen() == (g_number != game));
        nobody();
        aim = item(1);
    }
    kind(1) = KIND;
    // Behind her; near and tall; switched off; between levels.
    CHECK(seen());
    look({1536, -1000, 5632, 0, -0x4000, 0});
    CHECK(!seen());
    look({4 * 1024, -100, 5632, 0, 0x4000, 0});
    for (const int h : {480, 1080, 2160}) {
        g_h = h;
        CHECK(seen() && r.y >= 0 && r.y + r.h < h / 4 && std::abs(r.x + r.w / 2 - h * 8 / 9) <= 1 && r.h == 5 * h / 240);
    }
    g_h = 1080;
    const TrmlRect high = r;
    tick();
    points(1) -= 1;                                  // (its number is still above it)
    tick();
    TrmlRect number;
    bool any = false;
    for (int i = 0; i < 12; ++i)
        if (placed("hit_" + std::to_string(i), number)) any = number.y >= 27 + 31;
    CHECK(any && placed("target", r) && r.y == 27 && high.y == 54);
    look({1536, -1000, 5632, 0, 0x4000, 0});
    g_rows.at("target_bar").value = 0;
    CHECK(!seen());
    g_rows.at("target_bar").value = 1;
    CHECK(seen());
    mem<uint8_t*>(G->world.lara_item) = nullptr;
    CHECK(!seen());
    mem<uint8_t*>(G->world.lara_item) = item(0);

    // What it loses rises from above the bar, not over it.
    int without_bar = 0;
    for (const bool bar : {false, true}) {
        level();
        mem<int32_t>(G->level_timer) += 1000;
        tick();
        aim = item(1);
        g_rows.at("target_bar").value = bar;
        CHECK(seen() == bar);
        tick();
        points(1) -= 7;
        tick();
        CHECK(seen() == bar);
        for (int i = 0; i < 12; ++i)
            if (placed("hit_" + std::to_string(i), number)) {
                if (!bar) without_bar = number.y;
                else CHECK(std::abs(without_bar - number.y - 31) <= 4 && number.y + number.h <= r.y + 1);
            }
        CHECK(without_bar);
    }
    Sleep(150);
    picture(0);
    to_look_at("target.bmp");
    aim = nullptr;
}

// ---- the key that hides the numbers on the bars, the bar on the target and the damage, all together ----

static void the_key_of_the_bars() {
    level();
    mem<int32_t>(G->level_timer) += 9000;            // (nothing is known of the enemies of before)
    const auto tick = [] { g_tick(nullptr, TRML_TICK_PRE); g_tick(nullptr, TRML_TICK_POST); ++mem<int32_t>(G->level_timer); };
    const auto numbers = [] {                        // how many damage numbers there are
        TrmlRect r;
        int n = 0;
        for (const auto& [id, v] : g_views) n += id.rfind("hit_", 0) == 0 && placed(id, r);
        return n;
    };
    const auto of_lara = [] {
        TrmlRect r;
        int n = 0;
        for (const auto& [id, v] : g_views) n += id.rfind("lara_", 0) == 0 && placed(id, r);
        return n;
    };
    TrmlRect r;
    mem<uint8_t*>(G->world.lara_info + tomb::INFO_TARGET) = item(1);
    tick();
    const auto hit = [&] { points(1) = static_cast<int16_t>(points(1) - 3); points(0) -= 20; tick(); picture(1); picture(1); };
    hit();
    CHECK(placed("bar_0", r) && placed("target", r) && numbers() == 1 && of_lara() == 1);
    const auto bar = drawing("target", r);
    press("bars_key");
    CHECK(g_rows.at("bars_on").value == 0 && !placed("bar_0", r) && !placed("target", r) && numbers() == 0 && of_lara() == 0);
    hit();                                           // (while it is hidden: it is not told later)
    CHECK(!placed("bar_0", r) && !placed("target", r) && numbers() == 0 && of_lara() == 0);
    for (const char* id : {"bar_values", "target_bar", "damage", "lara_damage"}) CHECK(g_rows.at(id).value == 1);
    Sleep(1900);
    press("bars_key");
    picture(1);
    picture(1);
    CHECK(placed("bar_0", r) && placed("target", r) && numbers() == 0 && of_lara() == 0);
    CHECK(drawing("target", r) != bar);              // (it has lost some of its health)
    hit();
    CHECK(numbers() == 1 && of_lara() == 1);
    mem<uint8_t*>(G->world.lara_info + tomb::INFO_TARGET) = nullptr;
    mem<uint8_t*>(G->world.lara_item) = nullptr;
}

// ---- the technical data ----

static std::string technical_lines() {               // "Speed 47|X 1 Y 2 Z 3"
    panel::Lines lines;
    technical::lines(lines);
    std::string all;
    for (const panel::Line& l : lines) {
        if (!all.empty()) all += "|";
        for (size_t i = 0; i < l.parts.size(); ++i) all += (i ? " " : "") + l.parts[i].name + " " + l.parts[i].value;
    }
    return all;
}

static void technical_data() {
    level();
    static uint8_t anims[5 * tomb::ANIM_STRIDE];
    mem<uint8_t*>(G->world.anims) = anims;
    tomb::field<int16_t>(anims + 3 * tomb::ANIM_STRIDE, tomb::ANIM_FIRST) = 100;
    tomb::field<int16_t>(anims + 3 * tomb::ANIM_STRIDE, tomb::ANIM_LAST) = 121;
    int32_t& number = field<int32_t>(tomb::IFACE_LEVEL);
    number = 2;
    const auto only = [](const char* id) { for (const char* p : PARTS[TECHNICAL]) g_rows.at(p).value = !strcmp(p, id); };
    const auto step = [] { g_tick(nullptr, TRML_TICK_PRE); g_tick(nullptr, TRML_TICK_POST); };
    int32_t* const at = &tomb::field<int32_t>(item(0), tomb::ITEM_POS);
    int16_t& own = tomb::field<int16_t>(item(0), tomb::ITEM_SPEED);
    const auto move = [&](int x, int y, int z, int speed) {
        own = static_cast<int16_t>(speed);
        at[0] += x; at[1] += y; at[2] += z;
        step();
        return technical_lines();
    };
    // Nothing until a tick, and nothing that is not switched on.
    show(TECHNICAL, ~0u);
    CHECK(technical_lines().empty());
    tomb::field<uint16_t>(item(0), tomb::ITEM_TURN) = 0x4000;
    tomb::field<int16_t>(item(0), tomb::ITEM_ROOM) = 17;
    tomb::field<int16_t>(item(0), tomb::ITEM_ANIM) = 3;
    tomb::field<int16_t>(item(0), tomb::ITEM_FRAME) = 104;
    step();
    CHECK(technical_lines() == "Speed 0|Vertical speed 0|X 2560 Y 0 Z 5632|Angle 90.0\u00B0|Room 17|Animation 3 Frame 5 / 22|FPS -");
    CHECK(move(40, -256, -6000, 0) == "Speed 0|Vertical speed 0|X 2600 Y -256 Z -368|Angle 90.0\u00B0|Room 17|Animation 3 Frame 5 / 22|FPS -");
    show(TECHNICAL, 0);
    TrmlRect r;
    CHECK(technical_lines().empty() && !placed("technical", r));
    // Each by itself. The speed is the way she has gone: the game's own when it is only rounded, what she does against a wall or in the water when not.
    only("speed");
    CHECK(move(0, 0, 47, 47) == "Speed 47" && move(33, 5, 33, 47) == "Speed 47" && move(-32, 0, -33, 47) == "Speed 47" && move(30, 0, -40, 0) == "Speed 50");
    CHECK(move(0, 0, 0, 47) == "Speed 0" && move(-10, 0, 0, -10) == "Speed 10" && move(0, 90, 0, 0) == "Speed 0");
    CHECK(move(3000, 0, 0, 47) == "Speed 0" && move(0, 0, 47, 47) == "Speed 47");   // (put elsewhere)
    only("speed_up");
    CHECK(move(0, -30, 47, 47) == "Vertical speed +30" && move(0, 128, 0, 0) == "Vertical speed -128" && move(9, 0, 0, 9) == "Vertical speed 0");
    CHECK(move(0, 5000, 0, 0) == "Vertical speed 0");
    mem<uint8_t*>(G->world.lara_item) = item(1);     // (another one is Lara now: she has not gone there)
    step();
    CHECK(technical_lines() == "Vertical speed 0");
    mem<uint8_t*>(G->world.lara_item) = item(0);
    only("position");
    at[0] = 102400, at[1] = -25600, at[2] = 7;
    CHECK(move(0, 0, 0, 0) == "X 102400 Y -25600 Z 7");
    only("angle");
    for (const auto& [turn, is] : {std::pair{0, "0.0"}, {0x8000, "180.0"}, {0xC000, "270.0"}, {0x2000, "45.0"}, {0xFFFF, "0.0"}, {0xFFE0, "359.8"}, {0x0123, "1.6"}}) {
        tomb::field<uint16_t>(item(0), tomb::ITEM_TURN) = static_cast<uint16_t>(turn);
        CHECK(move(0, 0, 0, 0) == std::string("Angle ") + is + "\u00B0");
    }
    only("room");
    CHECK(technical_lines() == "Room 17");
    only("animation");
    tomb::field<int16_t>(item(0), tomb::ITEM_FRAME) = 121;
    CHECK(move(0, 0, 0, 0) == "Animation 3 Frame 22 / 22");
    mem<uint8_t*>(G->world.anims) = nullptr;
    CHECK(move(0, 0, 0, 0) == "Animation 3 Frame 0 / 0");
    mem<uint8_t*>(G->world.anims) = anims;
    // The pictures in a second, counted for half of one; what is before a stop of the game is not in them.
    only("fps");
    CHECK(technical_lines() == "FPS -");
    const auto draw_for = [](int ms, int each) {     // how many a second they were
        LARGE_INTEGER from, now, second;
        QueryPerformanceFrequency(&second);
        QueryPerformanceCounter(&from);
        int n = 0;
        do {
            picture(1);
            ++n;
            Sleep(static_cast<DWORD>(each));
            QueryPerformanceCounter(&now);
        } while ((now.QuadPart - from.QuadPart) * 1000 < ms * second.QuadPart);
        return static_cast<double>(n) * static_cast<double>(second.QuadPart) / static_cast<double>(now.QuadPart - from.QuadPart);
    };
    const auto fps = [] { const std::string s = technical_lines(); return s.rfind("FPS ", 0) == 0 && s != "FPS -" ? std::stoi(s.substr(4)) : -1; };
    const double quick = draw_for(620, 5);
    CHECK(fps() > quick * 0.8 && fps() < quick * 1.25);
    const int was = fps();
    Sleep(600);
    picture(1);
    CHECK(fps() == was);
    const double slow = draw_for(620, 40);
    CHECK(fps() > slow * 0.8 && fps() < slow * 1.25 && fps() < was);
    // At home it is there too, unlike the clock and the counters; not of a level that is over, nor without Lara.
    only("room");
    show(CLOCK, 1);
    CHECK(placed("clock", r) && placed("technical", r));
    number = 0;
    CHECK(technical_lines().empty());
    step();
    CHECK(technical_lines() == "Room 17" && placed("technical", r) && !placed("clock", r) && !placed("level", r));
    number = 3;
    CHECK(technical_lines().empty() && !placed("technical", r));
    number = 2;
    step();
    CHECK(technical_lines() == "Room 17");
    mem<uint8_t*>(G->world.lara_item) = nullptr;
    step();
    CHECK(technical_lines().empty());
    show_all(0);
}

// ---- the sections at the edge of the screen: each where it has been put, those in the same place one below the other ----

static void speak(const std::string& file) {         // the game is in this language (it.txt...); "": in English
    g_said.clear();
    g_language = file.empty() ? "en" : file.substr(0, 2);
    std::ifstream in("..\\..\\..\\lang\\" + file, std::ios::binary);
    for (std::string line; !file.empty() && std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (const size_t cut = line.find(" = "); cut != std::string::npos) g_said[line.substr(0, cut)] = line.substr(cut + 3);
    }
    CHECK(file.empty() || (g_said.count("Kills") && g_said.count("Frame")));
}
static std::vector<std::string> languages() {
    std::vector<std::string> all = {""};
    WIN32_FIND_DATAA found;
    const HANDLE files = FindFirstFileA("..\\..\\..\\lang\\*.txt", &found);
    do all.push_back(found.cFileName); while (FindNextFileA(files, &found));
    FindClose(files);
    CHECK(all.size() == 20);
    return all;
}
static bool at_the_edge(const std::vector<uint32_t>& pix, const TrmlRect& r) {   // is something cut, or nearly?
    bool lit = false;
    for (int y = 0; y < r.h; ++y)
        for (int x = 0; x < r.w; ++x)
            if (y == 0 || y == r.h - 1 || x == 0 || x == r.w - 1) lit |= pix[static_cast<size_t>(y) * r.w + x] >> 24 != 0;
    return lit;
}
static bool meet(const TrmlRect& a, const TrmlRect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

// A level with something to count, and Lara on her way, as far from the middle of it as she can be.
static void to_show() {
    level();
    field<int32_t>(tomb::IFACE_LEVEL) = 2;
    static uint16_t floor[] = {0, 0x8001};
    mem<const uint16_t*>(G->counts.floor_data) = floor;
    mem<uint16_t>(G->counts.secrets) = 0b101;
    mem<uint8_t>(G->counts.pickups) = 4;
    mem<uint32_t>(G->counts.kills) = 113;
    if (G->counts.crystals) mem<int32_t>(G->counts.crystals) = 3, kind(3) = tomb::TR3_CRYSTAL;
    mem<int32_t>(G->level_timer) = (1 * 3600 + 12 * 60 + 34) * 30 + 15;
    static uint8_t anims[300 * tomb::ANIM_STRIDE];
    mem<uint8_t*>(G->world.anims) = anims;
    tomb::field<int16_t>(anims + 288 * tomb::ANIM_STRIDE, tomb::ANIM_LAST) = 167;
    int32_t* const at = &tomb::field<int32_t>(item(0), tomb::ITEM_POS);
    at[0] = 102400 - 100, at[1] = -25600 + 128, at[2] = 208896 - 75;
    tomb::field<uint16_t>(item(0), tomb::ITEM_TURN) = 0xE000;
    tomb::field<int16_t>(item(0), tomb::ITEM_ROOM) = 188;
    tomb::field<int16_t>(item(0), tomb::ITEM_ANIM) = 288;
    tomb::field<int16_t>(item(0), tomb::ITEM_FRAME) = 128;
    g_tick(nullptr, TRML_TICK_POST);
    at[0] += 100, at[1] -= 128, at[2] += 75;
    g_tick(nullptr, TRML_TICK_POST);
    CHECK(tomb::field<int16_t>(item(0), tomb::ITEM_NEXT_ITEM) == 1);
}

static void on_the_sections() {
    to_show();
    g_rows.at("clock_moves").value = 0;
    field<uint8_t>(tomb::IFACE_FLAGS) = 1;
    picture(0);
    constexpr int FULL = 86, GAP = 6, EDGE = 32;     // 8% and 3% of 1080
    TrmlRect r[SECTIONS];

    // In every language, all inside, on whatever side: with the letters of either graphics, and without them. (To look at: a few.)
    show_all(1);
    for (const auto& [folder, fresh] : {std::pair{std::wstring(L"nowhere\\"), 1}, {g_letters, 0}, {g_letters, 1}}) {
        font::from(folder);
        field<uint8_t>(tomb::IFACE_FLAGS) = static_cast<uint8_t>(fresh);
        for (const std::string& file : languages()) {
            speak(file);
            for (const int at : {1, 5, 6}) {
                put_at(at);
                for (int s = 0; s < SECTIONS; ++s) {
                    CHECK(placed(VIEWS[s], r[s]));
                    const auto pix = drawing(VIEWS[s], r[s]);
                    if (at_the_edge(pix, r[s])) printf("%s %s, graphics %d: too large\n", g_language.c_str(), VIEWS[s], folder == g_letters ? fresh : 2);
                    CHECK(!at_the_edge(pix, r[s]));
                    CHECK(std::count_if(pix.begin(), pix.end(), [](uint32_t p) { return p >> 24 == 255 && light(p) > 0x60; }) > 300);
                }
            }
            for (const auto& [name, at] : {std::pair{"", 3}, {"it.txt", 1}, {"de.txt", 6}, {"el.txt", 1}, {"ja.txt", 2}, {"zh.txt", 1}})
                if (file == name) {
                    put_at(at);
                    to_look_at(("sections" + (file.empty() ? "" : "-" + file.substr(0, 2)) + (folder != g_letters ? "-windows" : fresh ? "" : "-old") + ".bmp").c_str(), true);
                }
        }
    }
    speak("");
    for (const char* view : VIEWS) CHECK(follows_the_graphics(view));
    // Small and large windows.
    for (const int h : {400, 720, 2160})
        for (const int at : {1, 6}) {
            g_h = h;
            put_at(at);
            for (int s = 0; s < SECTIONS; ++s) {
                CHECK(placed(VIEWS[s], r[s]) && r[s].x > 0 && r[s].y > 0 && r[s].x + r[s].w < h * 16 / 9 && r[s].y + r[s].h < h);
                const bool cut = at_the_edge(drawing(VIEWS[s], r[s]), r[s]);
                if (cut) printf("%s at %d, %d lines: too large\n", VIEWS[s], at, h);
                CHECK(!cut);
            }
        }
    g_h = 1080;

    // Each line by itself, in any mix: only what is on, from the top without gaps, each as it is with the others, and never cut.
    for (int s = 0; s < SECTIONS; ++s) {
        const auto tall = [&](size_t part) { return s == CLOCK ? (part ? 38 : 62) : 28; };
        const auto rows_of = [&](const std::vector<uint32_t>& all, int from, int to) {
            return std::vector<uint32_t>(all.begin() + static_cast<ptrdiff_t>(from) * r[s].w, all.begin() + static_cast<ptrdiff_t>(to) * r[s].w);
        };
        show_all(0);
        CHECK(!placed(VIEWS[s], r[s]));
        std::vector<std::vector<uint32_t>> lone;
        put_at(1);
        for (unsigned i = 0; i < PARTS[s].size(); ++i) {
            show(s, 1u << i);
            CHECK(placed(VIEWS[s], r[s]));
            lone.push_back(drawing(VIEWS[s], r[s]));
            CHECK(std::count_if(lone[i].begin(), lone[i].end(), [](uint32_t p) { return p >> 24 != 0; }) > 100);
        }
        for (unsigned mix = 1; mix < 1u << PARTS[s].size(); ++mix) {
            const int at = mix % 2 ? 1 : 6;
            for (const int where : {at, 1}) {
                put_at(where);
                show(s, mix);
                CHECK(placed(VIEWS[s], r[s]) && (where == 1 ? r[s].y > 0 && r[s].x == EDGE : r[s].y + r[s].h == 1080 - EDGE));
                const auto all = drawing(VIEWS[s], r[s]);
                CHECK(!at_the_edge(all, r[s]));
                int from = 0;
                for (unsigned i = 0; i < PARTS[s].size(); ++i) {
                    if (!(mix >> i & 1)) continue;
                    const int begins = FULL * from / 100, high = FULL * tall(i) / 100;
                    if (where == 1) {                // (rounded, it can be a line higher or lower; its own middle, clear of what is beside it)
                        bool same = false;
                        for (const int by : {-1, 0, 1})
                            if (begins + by >= 0 && begins + by + high <= r[s].h)
                                same |= rows_of(all, begins + by + high / 4, begins + by + high * 3 / 4) == rows_of(lone[i], high / 4, high * 3 / 4);
                        CHECK(same);
                    }
                    from += tall(i);
                }
                CHECK(r[s].h >= FULL * from / 100 && r[s].h <= FULL * from / 100 + 8);
            }
        }
    }

    // Wherever each is, and whichever there are: those in the same place are one below the other in their order, from the edge or down to it,
    // and as large as alone; the others do not matter to them. None is over another.
    show_all(1);
    TrmlRect alone[SECTIONS][7];
    for (int s = 0; s < SECTIONS; ++s)
        for (int at = 1; at < 7; ++at) {
            show_all(0);
            show(s, ~0u);
            put_at(at);
            CHECK(placed(VIEWS[s], alone[s][at]));
            CHECK((alone[s][at].y < 540) == (at < 4));
        }
    CHECK(alone[TECHNICAL][1].w > alone[CLOCK][1].w && alone[LEVEL][1].w == alone[CLOCK][1].w);
    for (unsigned mix = 1; mix < 8; ++mix)
        for (int all = 0; all < 216; ++all) {
            const int at[SECTIONS] = {all % 6 + 1, all / 6 % 6 + 1, all / 36 + 1};
            for (int s = 0; s < SECTIONS; ++s) {
                put(s, at[s]);
                show(s, mix >> s & 1 ? ~0u : 0);
            }
            bool there = true, right = true, over = false;
            int tall[7] = {}, first[7] = {};
            for (int s = 0; s < SECTIONS; ++s) {
                there &= placed(VIEWS[s], r[s]) == (mix >> s & 1);
                if (mix >> s & 1) tall[at[s]] += alone[s][at[s]].h + (tall[at[s]] ? GAP : 0);
            }
            for (int s = 0; s < SECTIONS; ++s) {
                if (!(mix >> s & 1)) continue;
                const TrmlRect& a = alone[s][at[s]];
                int& y = first[at[s]];
                if (!y) y = at[s] < 4 ? a.y : a.y + a.h - tall[at[s]];
                right &= r[s].x == a.x && r[s].w == a.w && r[s].h == a.h && r[s].y == y;
                y += a.h + GAP;
                for (int t = 0; t < s; ++t) over |= (mix >> t & 1) && meet(r[s], r[t]);
            }
            CHECK(there);
            CHECK(right);
            CHECK(!over);
        }
    // One picture is as it is alone, also with the others above it; the clock runs without the others being drawn again.
    show_all(1);
    put_at(1);
    for (int s = 0; s < SECTIONS; ++s) {
        show_all(1);
        CHECK(placed(VIEWS[s], r[s]));
        const auto with = drawing(VIEWS[s], r[s]);
        show_all(0);
        show(s, ~0u);
        CHECK(placed(VIEWS[s], r[s]) && drawing(VIEWS[s], r[s]) == with);
    }
    show_all(1);
    std::vector<uint32_t> pix[SECTIONS];
    const auto drawn = [&](int s, bool fresh) {
        CHECK(placed(VIEWS[s], r[s]));
        pix[s].resize(static_cast<size_t>(r[s].w) * r[s].h);
        const TrmlFrame f = {sizeof f, r[s].w, r[s].h, pix[s].data(), fresh, GetTickCount64(), nullptr};
        return g_views.at(VIEWS[s]).draw(g_views.at(VIEWS[s]).user, &f);
    };
    for (int s = 0; s < SECTIONS; ++s) CHECK(drawn(s, true) == 1);
    mem<int32_t>(G->level_timer) += 30;
    CHECK(drawn(CLOCK, false) == 1 && drawn(LEVEL, false) == 0 && drawn(TECHNICAL, false) == 0);
    tomb::field<int32_t>(item(0), tomb::ITEM_POS) += 7;
    g_tick(nullptr, TRML_TICK_POST);
    CHECK(drawn(CLOCK, false) == 0 && drawn(LEVEL, false) == 0 && drawn(TECHNICAL, false) == 1);
    // The key of a section hides all of it, and brings it back as it was; what is below it goes up, as if there were nothing in it. The row in
    // the menu is the same as the key. Not where one does not play.
    static constexpr const char *KEYS[] = {"clock_key", "level_key", "tech_key"}, *SHOWN[] = {"clock_on", "level_on", "tech_on"};
    for (const int at : {1, 5, 6}) {
        put_at(at);
        const auto rects = [&](unsigned there) {
            std::vector<int> all;
            for (int s = 0; s < SECTIONS; ++s) {
                CHECK(placed(VIEWS[s], r[s]) == (there >> s & 1));
                if (there >> s & 1) all.insert(all.end(), {r[s].x, r[s].y, r[s].w, r[s].h});
            }
            return all;
        };
        const auto before = rects(7);
        for (int s = 0; s < SECTIONS; ++s) {
            show(s, 0);
            const auto nothing = rects(7 & ~(1u << s));
            show(s, ~0u);
            press(KEYS[s]);
            CHECK(rects(7 & ~(1u << s)) == nothing && g_rows.at(SHOWN[s]).value == 0);
            for (const char* id : PARTS[s]) CHECK(g_rows.at(id).value == 1);
            g_in_level = 0;
            press(KEYS[s]);
            CHECK(g_rows.at(SHOWN[s]).value == 0);
            g_in_level = 1;
            press(KEYS[s]);
            CHECK(rects(7) == before && g_rows.at(SHOWN[s]).value == 1);
            g_rows.at(SHOWN[s]).value = 0;
            CHECK(rects(7 & ~(1u << s)) == nothing);
            g_rows.at(SHOWN[s]).value = 1;
        }
        for (const char* key : KEYS) press(key);
        CHECK(rects(0).empty());
        for (const char* key : KEYS) press(key);
        CHECK(rects(7) == before);
    }
    // (To look at: each in a place of its own, a few lines.)
    put(CLOCK, 2);
    put(LEVEL, 1);
    put(TECHNICAL, 4);
    show(TECHNICAL, 0b1000101);
    to_look_at("sections-apart.bmp", true);
    show_all(0);
}

// ---- the level's counters ----

static void on_the_counters() {
    level();
    int32_t& number = field<int32_t>(tomb::IFACE_LEVEL);
    const tomb::Counts& c = G->counts;
    counters::Line l[counters::MOST];
    const auto count = [&] { g_tick(nullptr, TRML_TICK_PRE); g_tick(nullptr, TRML_TICK_POST); ++mem<int32_t>(G->level_timer); return counters::lines(number, l); };
    const auto is = [&](int i, const std::string& name, int have, int of) { return l[i].name == name && l[i].have == have && l[i].of == of; };
    const auto kills = [&] { return count() == 3 && l[1].have == static_cast<int>(mem<uint32_t>(c.kills)) ? l[1].of - l[1].have : -1; };   // how many are left
    // What sets off the first enemy: a trigger after a slope, by a switch, that also turns the camera (which has a word more, and only there
    // the end). Another one, for the camera only, whose words look like the second enemy's; a square that kills, and one with nothing.
    static uint16_t floor[] = {0, 0x0002, 0x1234, 0x8204, 0x3F00, 0x0063, 0x0405, 0x0002, 0x8001, 0x8004, 0x3F00, 0x0402, 0x8002, 0x8005, 0xFFFF};
    mem<const uint16_t*>(c.floor_data) = floor;
    for (const auto& [square, word] : {std::pair{30, 1}, {31, 9}, {32, 13}}) *reinterpret_cast<uint16_t*>(g_sectors + square * 12) = static_cast<uint16_t>(word);
    number = 2;
    mem<uint16_t>(c.secrets) = 0b101;
    mem<uint8_t>(c.pickups) = 4;
    mem<uint32_t>(c.kills) = 3;
    if (c.crystals) mem<int32_t>(c.crystals) = 0;
    show(LEVEL, ~0u);
    number = 5;
    CHECK(counters::lines(number, l) == 0);          // (not counted yet)
    number = 2;
    CHECK(count() == 3);
    static constexpr int SECRETS[] = {3, 3, 4}, ITEMS_THERE[] = {13, 30, 43};     // Vilcabamba, Venice, the Temple Ruins
    const int both = g_number == 1 ? 2 : 1;          // (in I everybody comes)
    CHECK(is(0, "Secrets", 2, SECRETS[g_number - 1]) && is(1, "Kills", 3, 3 + both) && is(2, "Items", 4, ITEMS_THERE[g_number - 1]));
    uint16_t& second = tomb::field<uint16_t>(item(2), tomb::ITEM_FLAGS);
    second = tomb::ITEM_ACTIVE;                      // it has come all the same
    CHECK(kills() == 2);
    points(1) = -3;                                  // killed; then one by a trap: there is one less to kill
    ++mem<uint32_t>(c.kills);
    CHECK(kills() == 1 && l[1].of == 5);
    points(2) = 0;
    CHECK(kills() == 0 && is(1, "Kills", 4, 4));
    points(1) = points(2) = 20;
    listed_items({3, 0, 1});                         // the other one has gone away
    CHECK(kills() == 1);
    listed_items({3, 0, 1, 2});
    second = 0;
    // Who is a friend, who cannot be killed, whom the game itself puts there.
    static uint8_t creature[0x40];
    const auto first = [&](int16_t as) {             // how many there are to kill, if the first one is such a one
        object(as)[tomb::OBJECT_FLAGS] = 3;
        kind(1) = as;
        points(2) = 0;
        const int n = kills();
        kind(1) = KIND;
        points(2) = 20;
        return n;
    };
    const auto other = [&](int16_t as) {             // and the second one, that nothing sets off
        object(as)[tomb::OBJECT_FLAGS] = 3;
        kind(2) = as;
        points(1) = 0;
        const int n = kills();
        kind(2) = KIND;
        points(1) = 20;
        return n;
    };
    CHECK(first(KIND) == 1 && other(KIND) == (g_number == 1));
    for (const int16_t monk : {tomb::TR2_MONK, tomb::TR2_MONK_2}) CHECK(first(monk) == (g_number != 2));
    for (const int16_t armed : {tomb::TR2_DRAGON, tomb::TR2_SKIDOO}) CHECK(other(armed) == (g_number != 3));
    CHECK(first(tomb::TR3_SOPHIA) == (g_number != 3) && first(tomb::TR3_TONY) == 1);
    for (const int16_t friendly : {tomb::TR3_SOLDIER, tomb::TR3_PRISONER, tomb::TR3_FLAMES}) {
        CHECK(first(friendly) == (g_number != 3));
        tomb::field<uint8_t*>(item(1), tomb::ITEM_CREATURE) = creature;
        CHECK(first(friendly) == (g_number != 3));
        creature[tomb::CREATURE_FLAGS] = tomb::CREATURE_HURT;
        CHECK(first(friendly) == 1);
        creature[tomb::CREATURE_FLAGS] = 0;
        mem<uint8_t>(G->plus) = 1;
        CHECK(first(friendly) == (g_number != 3 || friendly == tomb::TR3_FLAMES));
        mem<uint8_t>(G->plus) = 0;
        number = tomb::TR3_METEORITE_CAVERN;         // (it has no secrets; the last ones of I and II have them)
        mem<uint16_t>(c.secrets) = 0;
        points(2) = 0;
        kind(1) = friendly;
        CHECK(count() == (g_number == 3 ? 2 : 3));
        mem<uint16_t>(c.secrets) = 0b101;
        const counters::Line& k = l[g_number == 3 ? 0 : 1];
        CHECK(k.name == std::string("Kills") && k.of - k.have == (g_number != 3 || friendly == tomb::TR3_FLAMES));
        kind(1) = KIND;
        points(2) = 20;
        number = 2;
        tomb::field<uint8_t*>(item(1), tomb::ITEM_CREATURE) = nullptr;
    }
    // A level with nobody, and without secrets: no line for them. Those of II are in its script.
    if (g_number > 1) {
        const uint16_t were = mem<uint16_t>(c.secrets_of);
        if (g_number == 2) mem<uint16_t>(c.secrets_of) = 0;
        else number = 4;
        mem<uint16_t>(c.secrets) = 0;
        mem<uint32_t>(c.kills) = 0;
        listed_items({3, 0});
        CHECK(count() == 1 && l[0].name == std::string("Items"));
        listed_items({3, 0, 1, 2});
        if (g_number == 2) mem<uint16_t>(c.secrets_of) = were;
        mem<uint32_t>(c.kills) = 4;
        mem<uint16_t>(c.secrets) = 0b101;
        number = 2;
    }
    // The crystals of III, those left and those taken, which are in no room. In I and II whatever has their number is something else, and so
    // are the ones that save the game in I (83).
    CHECK(g_rows.count("crystals") == (g_number == 3) && count() == 3);
    for (const int n : {4, 5, 6}) put(n, 2.5, 3.5, n == 6 && g_number == 1 ? 83 : tomb::TR3_CRYSTAL, 0);
    listed_items({3, 0, 1, 2, 4, 5, 6});
    if (g_number != 3) {
        CHECK(count() == 3);
    } else {
        int32_t& taken = mem<int32_t>(c.crystals);
        CHECK(taken == 0 && count() == 4 && is(3, "Crystals", 0, 3));
        taken = 1;
        listed_items({3, 0, 1, 2, 4, 6});
        CHECK(count() == 4 && is(3, "Crystals", 1, 3) && kills() == -1);
        g_rows.at("crystals").value = 0;
        CHECK(count() == 3 && is(2, "Items", 4, ITEMS_THERE[g_number - 1]));
        g_rows.at("crystals").value = 1;
        uint16_t& hidden = tomb::field<uint16_t>(item(4), tomb::ITEM_FLAGS);
        hidden = tomb::ITEM_INVISIBLE;               // (it is there as soon as something sets it off)
        CHECK(count() == 4 && is(3, "Crystals", 1, 3));
        hidden = 0;
        taken = 3;                                   // all of them
        listed_items({3, 0, 1, 2});
        CHECK(count() == 4 && is(3, "Crystals", 3, 3));
        taken = 0;                                   // a level without them
        CHECK(count() == 3);
    }
    listed_items({3, 0, 1, 2});
    // At home, between levels: nothing is counted. Another level: not the numbers of the one before.
    CHECK(count() == 3);
    number = 0;
    CHECK(count() == 0);
    mem<uint8_t*>(G->world.lara_item) = nullptr;
    number = 3;
    CHECK(count() == 0);
    mem<uint8_t*>(G->world.lara_item) = item(0);
    CHECK(count() == 3);
    number = 2;
    CHECK(counters::lines(number, l) == 0 && count() == 3);

    // On the screen: drawn again when a number changes, and in another colour when there is no more to do.
    const TrmlView& v = g_views.at("level");
    TrmlRect r;
    put_at(6);
    CHECK(placed("level", r));
    std::vector<uint32_t> pix(static_cast<size_t>(r.w) * r.h);
    TrmlFrame f = {sizeof f, r.w, r.h, pix.data(), 1, GetTickCount64(), nullptr};
    const auto done = [&] {                          // (the colour is there from dark to light: the parts of it are always the same)
        static constexpr uint32_t DONE_IN[] = {0xF4F4FF, 0xFFD060, 0xFFC850};
        return std::count_if(pix.begin(), pix.end(), [&](uint32_t p) {
            bool is = p >> 24 == 255 && light(p) > 0x90;
            for (int c = 0; c < 24; c += 8) is &= std::abs(static_cast<int>(p >> c & 0xFF) - static_cast<int>((DONE_IN[g_number - 1] >> c & 0xFF) * light(p) / 255)) <= 6;
            return is;
        });
    };
    CHECK(v.draw(v.user, &f) == 1 && done() == 0);
    f.fresh = 0;
    CHECK(placed("level", r) && v.draw(v.user, &f) == 0);
    points(1) = points(2) = 0;
    mem<uint32_t>(c.kills) = 6;
    CHECK(count() == 3 && is(1, "Kills", 6, 6));
    CHECK(placed("level", r) && v.draw(v.user, &f) == 1 && done() > 30);
    mem<uint8_t*>(G->world.lara_item) = nullptr;
}

// ---- all of it out of the way of the bars and the ammo ----

static void out_of_the_way() {
    to_show();
    const auto line = [](double n) { return static_cast<int>(n * 4.5); };
    const auto ammo = [&](int graphics) {            // where it is written: digits stand on that line
        const int wide = g_number == 3 ? 66 : 56, on = g_number == 1 ? 40 : g_number == 2 ? (graphics ? 40 : 54) : graphics ? 54 : 204;
        return TrmlRect{1920 - line(wide), line(on - 12), line(wide), line(12)};
    };
    const auto shown = [](uint32_t mask, uint32_t enemies = 0) { picture(mask, enemies); picture(mask, enemies); };
    constexpr unsigned TIME = 1, BOTH = 3;           // of the clock
    // All that there is, as one: false: not all of it is there.
    const auto all_of = [](unsigned sections, TrmlRect& r) {
        bool there = true, first = true;
        for (int s = 0; s < SECTIONS; ++s) {
            TrmlRect one;
            if (placed(VIEWS[s], one) != (sections >> s & 1)) there = false;
            if (!(sections >> s & 1)) continue;
            const int right = std::max(first ? 0 : r.x + r.w, one.x + one.w), down = std::max(first ? 0 : r.y + r.h, one.y + one.h);
            r.x = first ? one.x : std::min(r.x, one.x);
            r.y = first ? one.y : std::min(r.y, one.y);
            r.w = right - r.x;
            r.h = down - r.y;
            first = false;
        }
        return there;
    };
    struct { unsigned sections, clock; } constexpr MIXES[] = {{1, TIME}, {1, BOTH}, {2, 0}, {4, 0}, {3, BOTH}, {6, 0}, {7, BOTH}};
    const auto show_mix = [&](unsigned sections, unsigned clock) {
        show(CLOCK, clock);
        show(LEVEL, sections & 2 ? ~0u : 0);
        show(TECHNICAL, sections & 4 ? ~0u : 0);
    };
    TrmlRect r = {};
    for (const int moves : {0, 1})
        for (int at = 1; at < 7; ++at)
            for (const auto& mix : MIXES)
                for (const uint8_t graphics : {0, 1}) {
                    field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
                    g_rows.at("clock_moves").value = moves;
                    put_at(at);
                    show_mix(mix.sections, mix.clock);
                    shown(0);
                    CHECK(all_of(mix.sections, r));
                    const TrmlRect first = r;
                    bool covers = false, moved = false, out = false;
                    for (uint32_t mask = 0; mask < 32; ++mask)
                        for (const uint32_t enemies : {0u, 1u, 3u}) {
                            if (enemies == 3 && !moves) continue;   // (fixed, there is room for one of them)
                            if (enemies && at != 5) continue;       // (they are at the bottom in the middle)
                            shown(mask, enemies);
                            out |= !all_of(mix.sections, r) || r.x < 0 || r.y < 0 || r.x + r.w > 1920 || r.y + r.h > 1080;
                            moved |= r.x != first.x || r.y != first.y || r.w != first.w || r.h != first.h;
                            for (int b = 0; b < bars::ALL; ++b)
                                if (bars::shown(b)) covers |= meet(r, b == tomb::AMMO ? ammo(graphics) : bars::place(b, 1920, 1080));
                        }
                    CHECK(!covers);
                    CHECK(!out);
                    CHECK(moves || !moved);
                }
    // In III with the old graphics the ammo is at the bottom on the right: what does not reach it stays, the rest goes above it and comes
    // back, or, fixed, is beside it. In the others there is nothing to get away from.
    constexpr uint32_t AMMO = 1u << tomb::AMMO;
    for (const uint8_t graphics : {0, 1}) {
        const bool there = g_number == 3 && !graphics;
        field<uint8_t>(tomb::IFACE_FLAGS) = graphics;
        put_at(6);
        for (const unsigned sections : {1u, 3u, 7u}) {
            const auto now = [&](uint32_t mask) { shown(mask); return all_of(sections, r) ? r.y + r.h : -1; };
            const bool high = there && sections > 1;
            show_mix(sections, BOTH);
            g_rows.at("clock_moves").value = 0;
            CHECK(now(0) == 1080 - 32 && (r.x + r.w == 1920 - 32) == !high);
            const int x = r.x;
            CHECK(now(AMMO) == 1080 - 32 && r.x == x);
            g_rows.at("clock_moves").value = 1;
            CHECK(now(0) == 1080 - 32 && r.x + r.w == 1920 - 32);
            const int up = now(AMMO);
            CHECK(high ? up < line(204 - 12) && up > line(204 - 24) : up == 1080 - 32);
            CHECK(r.x + r.w == 1920 - 32);
            if (high) to_look_at(sections == 7 ? "sections-ammo.bmp" : "counters-ammo.bmp", true);
            CHECK(now(0) == up);
            Sleep(750);
            CHECK(now(0) == 1080 - 32);
        }
    }
    // Each place on its own: where a bar goes away it waits, and where nothing changes nothing moves.
    field<uint8_t>(tomb::IFACE_FLAGS) = 1;
    show_mix(7, BOTH);
    put(CLOCK, 1);
    put(LEVEL, 3);
    put(TECHNICAL, 5);
    TrmlRect q[SECTIONS];
    const auto where = [&](uint32_t mask, uint32_t enemies) {
        shown(mask, enemies);
        for (int s = 0; s < SECTIONS; ++s) CHECK(placed(VIEWS[s], q[s]));
        return std::vector<int>{q[CLOCK].y, q[LEVEL].y, q[TECHNICAL].y + q[TECHNICAL].h};
    };
    const std::vector<int> rest = where(0, 0), health = where(1, 0), all = where(3, 1);
    CHECK(rest == std::vector<int>({32, 32, 1080 - 32}));
    CHECK(health[0] == 32 && health[1] > line(17) && health[2] == rest[2]);
    CHECK(all[0] > line(17) && all[1] == health[1] && all[2] < line(218));
    to_look_at("sections-bars.bmp", true);
    CHECK(where(0, 0) == all);
    Sleep(750);
    CHECK(where(0, 0) == rest);
    CHECK(bars::known());                            // (else all of it would have been as if fixed)
    show_all(0);
    field<int32_t>(tomb::IFACE_LEVEL) = 3;           // (the counters are no more those of the level that comes next)
    g_tick(nullptr, TRML_TICK_PRE);
    g_tick(nullptr, TRML_TICK_POST);
    mem<uint8_t*>(G->world.lara_item) = nullptr;
}

static void on_the_game(const wchar_t* file, const std::wstring& part) {
    const bool screen = part == L"screen";
    g_build = build_of(g_number);
    P = &PLACES[g_build == TRML_BUILD_GOG][g_number - 1];
    G = &tomb::game(uint32_t(1) << (g_number - 1), g_build);
    CHECK(CopyFileW(file, L"game.dll", TRUE) && CreateDirectoryW(L"mods", nullptr));
    wchar_t path[MAX_PATH];
    GetFullPathNameW(L"game.dll", MAX_PATH, path, nullptr);
    g_base = reinterpret_cast<uint8_t*>(LoadLibraryW(path));
    CHECK(g_base);
    if (!g_base) return;
    mem<uint8_t*>(G->iface) = g_table;
    for (uint32_t i = 0; i < 0x340; i += 8) field<int (*)()>(i) = [] { return 0; };
    field<int (*)()>(0x18) = [] { return g_number - 1; };   // which game it is
    field<int32_t>(tomb::IFACE_LEVEL) = -1;
    if (P->most) mem<int16_t>(P->most) = 100;
    for (const auto& s : P->skipped)
        if (s.rva) stub(s.rva, s.returns ? reinterpret_cast<const void*>(+[] { return int64_t(-1); }) : reinterpret_cast<const void*>(+[] { return int64_t(0); }));
    stub(P->start_game, reinterpret_cast<const void*>(start_game));
    const std::vector<uint32_t> theirs[2] = {bar_of_the_game(false), bar_of_the_game(true)};
    for (const auto& b : G->bars) if (b.draw.rva) stub_bar(b.draw);
    stub_bar(G->enemy_bar);

    if (g_number != 2) cheats();                     // before this mod or after it: both find their place
    CHECK(trml_mod_init(&kHost, nullptr) == 1);
    if (g_number == 2) cheats();
    font::from(g_letters);                           // (beside this copy of the DLL there are none)
    CHECK(g_rows.count("time_" + std::to_string(G->levels)) == 1 && !g_rows.count("time_" + std::to_string(G->levels + 1)));
    const auto begins = [](const char* id) { return static_cast<int>(g_rows.at(id).value); };
    // How the rows begin.
    std::map<std::string, int> first = {{"clock_moves", 1}, {"info_at", 0}, {"level_at", 0}, {"tech_at", 2}, {"clock", 1}, {"pb", 0}, {"secrets", 1}, {"kills", 1}, {"items", 1},
                                        {"speed", 1}, {"speed_up", 1}, {"position", 1}, {"angle", 1}, {"room", 1}, {"animation", 0}, {"fps", 0},
                                        {"clock_on", 0}, {"level_on", 0}, {"tech_on", 0}, {"bars_on", 0}, {"clock_key", 0}, {"level_key", 0}, {"tech_key", 0}, {"bars_key", 0}};
    if (g_number == 3) first["crystals"] = 1, PARTS[LEVEL].push_back("crystals");
    for (const auto& [id, value] : first) {
        if (begins(id.c_str()) != value) printf("%s begins as %d\n", id.c_str(), begins(id.c_str()));
        CHECK(begins(id.c_str()) == value);
    }
    for (const char* id : {"clock_on", "level_on", "tech_on", "bars_on"}) g_rows.at(id).value = 1;   // (from here on all sections are there, and are empty)
    show_all(0);
    CHECK(g_page == "clock_moves [Clock] clock_on info_at clock_key clock pb times [Level information] level_on level_at level_key secrets kills items " +
                    std::string(g_number == 3 ? "crystals " : "") + "[Technical data] tech_on tech_at tech_key speed speed_up position angle room animation fps "
                    "[Bars and enemies] bars_on bars_key bar_values target_bar damage lara_damage");
    CHECK(g_rows.at("times").row.kind == TRML_PAGE);   // the best times are on a page of their own, and nothing else is
    for (const auto& [id, r] : g_rows) CHECK(!!(r.row.flags & TRML_ON_PAGE) == (id.rfind("time_", 0) == 0));
    CHECK(g_tick && g_rows.at("bar_values").value == 1 && g_rows.at("damage").value == 1 && g_rows.at("target_bar").value == 1 && g_rows.at("lara_damage").value == 1 &&
          g_views.size() == SECTIONS + bars::ALL + 1 + 12 + 4);
    if (screen) {
        technical_data();
        on_the_sections();
        out_of_the_way();
        on_the_counters();
        show(LEVEL, 0);
        on_the_screen();                             // (the last one: it ends with another mod where the bars are drawn)
    } else if (part == L"lara") {
        on_lara();
    } else {
        the_games_look(theirs);
        best_times();
        on_the_bars();
        on_the_enemies();
        on_the_target();
        the_key_of_the_bars();
    }
    if (g_failed) printf("%s\n", g_log.c_str());
}

static constexpr uint32_t BC7_SUM = 0x93F3F005;

int wmain(int argc, wchar_t** argv) {
    CHECK(best::text(0) == "0:00.0" && best::text(1000) == "0:33.3" && best::text(200000) == "1:51:06.6");
    // Squares of BC7 in each of the eight ways, out of thin air: the sum is that of what Direct3D makes of them.
    uint32_t random = 7, sum = 0x811C9DC5;
    for (int i = 0; i < 4096; ++i) {
        uint8_t square[bc7::BYTES];
        for (uint8_t& b : square) b = static_cast<uint8_t>((random = random * 1664525 + 1013904223) >> 24);
        square[0] = static_cast<uint8_t>((square[0] >> i % 8 | 1) << i % 8);
        uint32_t pix[bc7::SIDE * bc7::SIDE];
        bc7::square(square, pix);
        for (const uint32_t p : pix) sum = (sum ^ p) * 0x01000193;
    }
    if (sum != BC7_SUM) printf("the sum is %08x\n", sum);
    CHECK(sum == BC7_SUM);
    if (argc >= 4) {
        g_number = argv[1][0] - L'0';
        g_letters = argv[3] + std::wstring(L"\\");
        on_the_game(argv[2], argc > 4 ? argv[4] : L"");
    }
    const int code = finish();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));   // (the game's DLL is not asked to clean up)
}
