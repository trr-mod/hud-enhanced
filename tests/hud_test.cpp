// The mod on the code of a game's own DLL (a copy, not started): hud_test <the game: 1, 2, 3> <its DLL>, in an empty folder.
// What the game does after a level (in II and III the level's script) is the real code; the playing of the level, the statistics, the
// films and cut scenes, the drawing of the bars and the exe's part are played by the test.
// Without arguments: only what needs no game.
#include <windows.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "../src/bars.h"
#include "../src/best.h"
#include "../src/games.h"
#include "../src/names.h"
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
    [](TrmlMod*, TrmlTickFn, void*) { return 1; },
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
// scripts, how many levels they may ask for, the level being played, whether it is a challenge; what is not run, with what it returns.
struct Places {
    uint32_t start_game, after, scripts, most, level, challenge;
    int done, mask;                                  // start_game's answer after a level played to its end, with the level in the mask
    struct { uint32_t rva; int64_t returns; } skipped[8];
};
static constexpr Places PLACES[] = {
    {0x17180, 0x17760, 0, 0, 0x105AB8, 0x4F4CA8, 0x140, 0x3F, {{0x189E0, 0}, {0x55230, 0}, {0x9F870, 0}, {0x1A230, 0}, {0x73A60, 0}}},
    {0x25580, 0x26D90, 0xFA970, 0x434438, 0x15F208, 0x532DCC, 0x600, 0xFF, {{0x25AE0, -1}, {0x86750, 0}, {0xC8A20, 0}, {0x25E90, 0}, {0x8980, 0}, {0x25520, 0}}},
    {0x3CE00, 0x3EC70, 0x14AAD0, 0x495498, 0x1B882C, 0x594F0C, 0x600, 0xFF,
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
    bars::init();                                    // refused, as another mod is there already (this one): then as if it were fixed
    CHECK(drawn(0) == fixed && g_log.find("another mod") != std::string::npos);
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
    best_times();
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
