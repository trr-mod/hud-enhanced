// The mod on the code of a game's own DLL (a copy, not started): hud_test <the game: 1, 2, 3> <its DLL>, in an empty folder.
// What the game does after a level (in II and III the level's script) is the real code, and so are its camera, its line of sight and the
// boxes around its items, in a small level made here; the playing of the level, the statistics, the films and cut scenes, the drawing of
// the bars and the exe's part are played by the test.
// Without arguments: only what needs no game.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "../src/bars.h"
#include "../src/best.h"
#include "../src/damage.h"
#include "../src/games.h"
#include "../src/names.h"
#include "../src/scene.h"
#include "../src/text.h"
#include "check.h"
#include "hook.h"

extern "C" int trml_mod_init(const TrmlHost*, TrmlMod*);

// ---- a loader of our own ----

struct Row { TrmlRow row; double value; std::string text; };
static std::map<std::string, Row> g_rows;
static std::map<std::string, TrmlView> g_views;
static uint8_t* g_base = nullptr;
static int g_number = 1;
static std::string g_log;
static TrmlTickFn g_tick = nullptr;
static const TrmlHost kHost = {
    sizeof(TrmlHost), TRML_API,
    [](TrmlMod*, const char* t) { g_log += std::string(t) + "\n"; },
    [](TrmlMod*, const char*, const char*, int32_t) { return 1; },
    [](TrmlMod*, const TrmlRow* r) {
        if (r->id) g_rows[r->id] = {*r, r->value, r->unit ? r->unit : ""};
        return 1;
    },
    [](TrmlMod*, const char* id) { return g_rows.at(id).value; },
    [](TrmlMod*, const char* id, double v) { g_rows.at(id).value = v; return 1; },
    [](TrmlMod*, const char* id, const char* t) { g_rows.at(id).text = t; return 1; },
    [](TrmlMod*, const char*, int) { return 1; },
    [](TrmlMod*, TrmlTickFn fn, void*) { g_tick = fn; return 1; },
    [] { return 1; },
    [] { return uint32_t(1) << (g_number - 1); },
    [] { return g_base; },
    [] { return "en"; },
    [](TrmlMod*, const TrmlView* v) { g_views[v->id] = *v; return 1; },
    [](TrmlMod*, const char*, int) { return 1; },
    [](TrmlMod*, const char*, char*, int) { return 0; },
    [](TrmlMod*, uint32_t rva, const uint8_t* expect, int32_t size, const void* fn, void** original) {
        return patch_entry(g_base + rva, expect, static_cast<size_t>(size), fn, original) ? 1 : 0;
    },
    [](TrmlMod*, const char* en) { return en; },
    [](TrmlMod*, const char*, const char*) { return 1; }};

// ---- the game, and the exe's part ----

// Only for this test: what plays a level, what comes after it (I: after a completed level; II, III: the runner of the scripts), the
// scripts, how many levels they may ask for, the level being played, whether it is a challenge; what makes the camera's view out of where it
// is (Pose), the animations; what is not run, with what it returns.
struct Places {
    uint32_t start_game, after, scripts, most, level, challenge, make_view, anims;
    int done, mask;                                  // start_game's answer after a level played to its end, with the level in the mask
    struct { uint32_t rva; int64_t returns; } skipped[8];
};
static constexpr Places PLACES[] = {
    {0x17180, 0x17760, 0, 0, 0x105AB8, 0x4F4CA8, 0x74450, 0x420D80, 0x140, 0x3F, {{0x189E0, 0}, {0x55230, 0}, {0x9F870, 0}, {0x1A230, 0}, {0x73A60, 0}}},
    {0x25580, 0x26D90, 0xFA970, 0x434438, 0x15F208, 0x532DCC, 0xA7C20, 0x45EEE8, 0x600, 0xFF, {{0x25AE0, -1}, {0x86750, 0}, {0xC8A20, 0}, {0x25E90, 0}, {0x8980, 0}, {0x25520, 0}}},
    {0x3CE00, 0x3EC70, 0x14AAD0, 0x495498, 0x1B882C, 0x594F0C, 0xF6A50, 0x4C0D30, 0x600, 0xFF,
     {{0x3D450, -1}, {0xC5E90, 0}, {0xD0580, 0}, {0x121FE0, 0}, {0x3DB20, 0}, {0xAEEE0, 0}, {0x3CDA0, 0}, {0xA3BF0, 0}}}};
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
                      reinterpret_cast<const void*>(+[](int a, int b, int c) { if (!g_flying) g_air(a, b, c); }), reinterpret_cast<void**>(&g_air)));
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

// ---- the best times ----

static void best_times() {
    const std::string before = file_text("mods/levels/times.txt");
    CHECK(best::ticks(1, false) == 70 && best::ticks(2, true) == 90000 && listed(1) == "0:02.3" && listed(2) == "+ 50:00.0" && listed(3) == "-");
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
    CHECK(file_text("mods/levels/times.txt") == before && g_log.find("another mod") == std::string::npos);

    // Only a better one; not of a level that is left for another, started again (as Level Select does both), or a challenge; not at home.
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

    // As at the next start: from the mod's own file, and no more from the old one.
    const wchar_t *const folder = L"mods\\hud", *const old = L"mods\\levels\\times.txt";
    best::open(folder, old, tomb::TR3_LEVELS, G->levels);
    CHECK(best::ticks(1, false) == 59 && best::ticks(1, true) == 1059 && best::ticks(2, true) == 1058);
    const auto write = [](const char* s) { std::ofstream("mods/hud/times.txt", std::ios::binary) << s; };
    write("; 4 10\nnothing\n99 5\n-1 5\n5 -7\n4+\n1+ 70  0:02.3  x\n\n2 450");
    best::open(folder, old, tomb::TR3_LEVELS, G->levels);
    CHECK(best::ticks(2, false) == 450 && best::ticks(2, true) == 0 && best::ticks(1, true) == 70 && best::ticks(1, false) == 0);
    for (const int l : {3, 4, 5}) CHECK(best::ticks(l, false) == 0 && best::ticks(l, true) == 0);
    const auto locked = [&](const wchar_t* file) {   // a file that cannot be read is not written over
        const HANDLE h = CreateFileW(file, GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(h != INVALID_HANDLE_VALUE);
        best::open(folder, old, tomb::TR3_LEVELS, G->levels);
        CloseHandle(h);
        best::add(1, false, 5);
    };
    locked(L"mods\\hud\\times.txt");
    CHECK(file_text("mods/hud/times.txt").find("2 450") != std::string::npos);
    CHECK(DeleteFileW(L"mods\\hud\\times.txt"));
    locked(old);                                     // (nor are the old ones left behind)
    CHECK(GetFileAttributesW(L"mods\\hud\\times.txt") == INVALID_FILE_ATTRIBUTES);
    write("2 450\n2+ 700\n");
    best::open(folder, old, tomb::TR3_LEVELS, G->levels);
}

// ---- the clock ----

static void on_the_screen() {
    const TrmlView& clock = g_views.at("clock");
    TrmlRect r = {};
    // Where it begins: with what was chosen in Level Select, but for what cannot be.
    CHECK(g_rows.at("clock_at").value == 5 && g_rows.at("clock_best").value == 0 && g_rows.at("clock_moves").value == 0);
    g_rows.at("clock_best").value = 1;
    field<int32_t>(tomb::IFACE_LEVEL) = 2;
    g_rows.at("clock_at").value = 0;
    CHECK(clock.place(clock.user, 1920, 1080, &r) == 0);
    g_rows.at("clock_at").value = 1;
    field<int32_t>(tomb::IFACE_LEVEL) = 0;
    CHECK(clock.place(clock.user, 1920, 1080, &r) == 0);
    field<int32_t>(tomb::IFACE_LEVEL) = 2;
    mem<int32_t>(G->level_timer) = (12 * 60 + 34) * 30 + 15;
    mem<uint8_t>(G->plus) = 0;
    for (int at = 1; at < 7; ++at) {
        g_rows.at("clock_at").value = at;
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
        mem<uint8_t>(G->plus) = 1;
        CHECK(clock.draw(clock.user, &f) == 1 && pix != normal);
        mem<uint8_t>(G->plus) = 0;
        CHECK(clock.draw(clock.user, &f) == 1 && pix == normal);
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
        g_rows.at("clock_at").value = at;
        TrmlRect both = {};
        CHECK(clock.place(clock.user, 1920, 1080, &both) == 1);
        const auto drawing = [&](const TrmlRect& q) {
            std::vector<uint32_t> pix(static_cast<size_t>(q.w) * q.h);
            const TrmlFrame f = {sizeof f, q.w, q.h, pix.data(), 1, GetTickCount64(), nullptr};
            CHECK(clock.draw(clock.user, &f) == 1);
            return pix;
        };
        const auto with = drawing(both);
        g_rows.at("clock_best").value = 0;
        CHECK(clock.place(clock.user, 1920, 1080, &r) == 1);
        CHECK(r.w == both.w && r.x == both.x && r.h < both.h * 2 / 3 && (at < 4 ? r.y == both.y : r.y + r.h == both.y + both.h));
        const auto alone = drawing(r);
        const size_t row = static_cast<size_t>(r.w), last = row * (static_cast<size_t>(r.h) - 1);
        size_t lit = 0;
        for (size_t i = 0; i < alone.size(); ++i) lit += alone[i] >> 24 != 0;
        CHECK(lit > 500 && std::equal(alone.begin(), alone.begin() + static_cast<ptrdiff_t>(row * (static_cast<size_t>(r.h) * 9 / 10)), with.begin()));
        for (size_t i = 0; i < row; ++i) CHECK(!(alone[i] >> 24) && !(alone[last + i] >> 24));
        mem<uint8_t>(G->plus) = 1;
        CHECK(drawing(r) == alone);
        mem<uint8_t>(G->plus) = 0;
        g_rows.at("clock_best").value = 1;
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
        g_rows.at("clock_at").value = 3;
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
            g_rows.at("clock_at").value = 2;
            top();
            g_rows.at("clock_at").value = 3;
            const int dash = drawn(HEALTH | DASH), cold = drawn(HEALTH | DASH | COLD);
            CHECK(dash > line(graphics ? 31 : 45) && dash < line(graphics ? 36 : 50));
            CHECK(graphics ? cold == dash : cold > line(59) && cold < line(64));
        }
        g_rows.at("clock_at").value = 1;             // the other corner: chosen now, so without waiting
        CHECK(drawn(HEALTH | AMMO | DASH) == EDGE);
        g_flying = true;                             // (the cheats keep the air from being drawn)
        CHECK(drawn(HEALTH | AIR) == EDGE);
        g_flying = false;
        const int left = drawn(HEALTH | AIR);
        CHECK(graphics ? left > line(17) && left < line(22) : left == EDGE);
        if (g_number == 3) CHECK(graphics ? drawn(COLD) > line(31) : drawn(COLD) == EDGE);
        g_rows.at("clock_at").value = 5;
        CHECK(drawn(HEALTH | AIR | AMMO) + r.h == 1080 - EDGE);
        CHECK(drawn(0, 1) + r.h < line(218) && r.y + r.h > line(213));
        CHECK(drawn(0, 0b101) + r.h < line(190) && r.y + r.h > line(185));
        for (const int at : {2, 4, 6}) {             // nothing of the game's is there
            g_rows.at("clock_at").value = at;
            const int still = drawn(0);
            CHECK(drawn(31, 15) == still && (at == 2 ? still == EDGE : still + r.h == 1080 - EDGE));
        }
    }
    field<uint8_t>(tomb::IFACE_FLAGS) = 1;
    g_rows.at("clock_at").value = 3;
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
}

// ---- a small level: one room of 12 by 12 squares, a wall across it but for its ends; Lara, and some enemies ----

struct Pose { int32_t x, y, z; int16_t up, turn, roll; };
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
    mem<uint8_t*>(P->anims) = g_anim;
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

static std::vector<uint32_t> outlined(const TrmlRect& r, const std::string& s, int px, uint32_t colour) {
    std::vector<uint32_t> pix(static_cast<size_t>(r.w) * r.h);
    draw_outlined({pix.data(), r.w, r.h}, s.c_str(), px, colour);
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
// To look at: all that is on the screen now, on a picture of its own, with the bars as the game has them, more or less.
static void to_look_at(const char* file) {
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
        if (id == "clock" || !placed(id, r)) continue;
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
        return placed(view, r) && drawing(view, r) == outlined(r, text, r.h * 72 / 100, 0xFFFFFF);
    };
    TrmlRect r;
    for (const int h : {18, 27, 40, 81}) {           // digits in the middle of the bar, at any size ("/" reaches lower)
        const auto pix = outlined({0, 0, h * 11, h}, "1000", h * 72 / 100, 0xFFFFFF);
        const auto ink = [&](int y) { return std::any_of(pix.begin() + y * h * 11, pix.begin() + (y + 1) * h * 11, [](uint32_t p) { return (p & 0xFF) > 128; }); };
        int top = 0, below = 0;
        while (top < h && !ink(top)) ++top;
        while (below < h && !ink(h - 1 - below)) ++below;
        CHECK(top > 0 && below > 0 && std::abs(top - below) <= 1 + h / 20);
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
        const int px = g_h * (last ? 62 : 46) / 1000;
        return s.r.w == px * 4 && drawing(s.id, s.r) == outlined(s.r, text, s.r.h * 2 / 3, last ? 0xFF5A3C : 0xFFE9B0);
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
    to_look_at("damage.bmp");
    tick([] { points(1) -= 3; }, [] { points(1) = tomb::GONE; });   // it is dead: nothing more
    CHECK(seen().size() == 3);
    Sleep(1000);
    s = seen();
    CHECK(s.size() <= 1);                            // (fading)
    for (const auto& n : s) CHECK(drawing(n.id, n.r) != outlined(n.r, "24", n.r.h * 2 / 3, 0xFF5A3C));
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
    // How much of it is red, in parts of all, on the line under its rim; how much of the screen behind it can be seen through its rim.
    const auto red = [&] {
        const auto pix = drawing("target", r);
        const int inner = r.w - 2 * std::max(1, r.h / 13);
        int n = 0;
        for (int x = 0; x < r.w; ++x) n += (pix[static_cast<size_t>(r.h / 13 + 1) * r.w + x] >> 16 & 0xFF) > 0x80;
        return static_cast<double>(n) / inner;
    };
    const auto solid = [&] { return drawing("target", r)[0] >> 24; };
    // Where the top of the first one should be now, on the screen.
    const auto over = [&](double x, double z, double tall) {
        double px = 0, py = 0;
        CHECK(scene::project({x, -tall, z}, 1920, 1080, px, py));
        return std::abs(r.x + r.w / 2 - px) <= 1.5 && std::abs(r.y + 36 - py) <= 1.5;
    };

    nobody();
    CHECK(!seen());
    aim = item(1);
    points(1) = 13;
    CHECK(seen() && r.w == 216 && r.h == 27 && over(4.5 * 1024, 5.5 * 1024, TALL));
    // With the numbers of the other bars, or without them.
    const auto with = drawing("target", r);
    CHECK(std::abs(red() - 13 / 20.0) < 0.01 && solid() == 255);
    g_rows.at("bar_values").value = 0;
    CHECK(seen());
    const auto without = drawing("target", r);
    const auto digits = outlined(r, "13 / 20", r.h * 72 / 100, 0xFFFFFF);
    CHECK(with != without);
    for (size_t i = 0; i < with.size(); ++i)
        if (digits[i] == 0 ? with[i] != without[i] : digits[i] == 0xFFFFFFFF && with[i] != 0xFFFFFFFF) { CHECK(!"the numbers on it"); break; }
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
    field<int32_t>(tomb::IFACE_WHOLE_TICKS) = 1;
    CHECK(seen() && over(4.5 * 1024, 5.5 * 1024, TALL));
    field<int32_t>(tomb::IFACE_WHOLE_TICKS) = 0;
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
        CHECK(seen() && r.y >= 0 && r.y + r.h < h / 4 && std::abs(r.x + r.w / 2 - h * 8 / 9) <= 1 && r.h == 6 * h / 240);
    }
    g_h = 1080;
    const TrmlRect high = r;
    tick();
    points(1) -= 1;                                  // (its number is still above it)
    tick();
    TrmlRect number;
    bool any = false;
    for (int i = 0; i < 12; ++i)
        if (placed("hit_" + std::to_string(i), number)) any = number.y >= 27 + 36;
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
                else CHECK(std::abs(without_bar - number.y - 36) <= 4 && number.y + number.h <= r.y + 1);
            }
        CHECK(without_bar);
    }
    Sleep(150);
    picture(0);
    to_look_at("target.bmp");
    aim = nullptr;
}

static void on_the_game(const wchar_t* file) {
    P = &PLACES[g_number - 1];
    G = &tomb::game(uint32_t(1) << (g_number - 1));
    CHECK(CopyFileW(file, L"game.dll", TRUE) && CreateDirectoryW(L"mods", nullptr) && CreateDirectoryW(L"mods\\levels", nullptr));
    std::ofstream("mods/levels/times.txt", std::ios::binary) << "; as Level Select 0.6 wrote it\r\n1 70  0:02.3  x\r\n2+ 90000  50:00.0  x\r\n";
    std::ofstream("mods/levels.ini", std::ios::binary) << "[settings]\nresources=2\nclock_at=5\nclock_best=0\nclock_moves=9\n";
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
    for (const auto& b : G->bars) if (b.draw.rva) stub_bar(b.draw);
    stub_bar(G->enemy_bar);

    if (g_number != 2) cheats();                     // before this mod or after it: both find their place
    CHECK(trml_mod_init(&kHost, nullptr) == 1);
    if (g_number == 2) cheats();
    CHECK(g_rows.count("time_" + std::to_string(G->levels)) == 1 && !g_rows.count("time_" + std::to_string(G->levels + 1)));
    CHECK(g_rows.at("times").row.kind == TRML_PAGE);   // the best times are on a page of their own, and nothing else is
    for (const auto& [id, r] : g_rows) CHECK(!!(r.row.flags & TRML_ON_PAGE) == (id.rfind("time_", 0) == 0));
    CHECK(g_tick && g_rows.at("bar_values").value == 1 && g_rows.at("damage").value == 1 && g_rows.at("target_bar").value == 1 && g_views.size() == 1 + bars::ALL + 1 + 12);
    best_times();
    on_the_bars();
    on_the_enemies();
    on_the_target();
    mem<uint8_t*>(G->world.lara_item) = nullptr;
    on_the_screen();
    if (g_failed) printf("%s\n", g_log.c_str());
}

int wmain(int argc, wchar_t** argv) {
    CHECK(best::text(0) == "0:00.0" && best::text(1000) == "0:33.3" && best::text(200000) == "1:51:06.6");
    if (argc >= 3) {
        g_number = argv[1][0] - L'0';
        on_the_game(argv[2]);
    }
    const int code = finish();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));   // (the game's DLL is not asked to clean up)
}
