#include "kept.h"

#include <windows.h>

#include <algorithm>
#include <cstring>

#include "../sdk/trml.hpp"
#include "font.h"
#include "games.h"

namespace {

int saved(const wchar_t* ini, const std::wstring& id) {   // in a mod's file of settings; -1: nothing. (The loader writes there only what has been changed)
    return static_cast<int>(GetPrivateProfileIntW(L"settings", id.c_str(), -1, (kept::mods + ini).c_str()));
}

void begin(const char* row, int value) {          // once: from then on it has one of its own, or this is what it is without
    if (saved(L"hud.ini", std::wstring(row, row + strlen(row))) < 0) trml::Value(row).set(value);
}

}  // namespace

bool kept::init() {
    wchar_t dll[MAX_PATH];                        // <the games>\<1, 2, 3>\tomb1_orig.dll
    if (!GetModuleFileNameW(reinterpret_cast<HMODULE>(tomb::base), dll, MAX_PATH)) return false;
    const std::wstring game(dll, wcsrchr(dll, L'\\') + 1);
    mods = game + L"mods\\";
    font::from(game + L"TEX\\");
    return true;
}

// Until 0.4 one row said both whether there was a clock (0: no, and nothing with it) and where, and one was for the best time; before that they
// were in Level Select, until its 0.6. In what became the 0.5 one row was for all the counters. Who had them on the screen still has them.
void kept::take() {
    const auto was = [](const wchar_t* id) {
        const int here = saved(L"hud.ini", id);
        return here < 0 ? saved(L"levels.ini", id) : here;
    };
    const int at = was(L"clock_at"), best = was(L"clock_best"), counters = saved(L"hud.ini", L"counters");
    if (at < 0 && best < 0 && counters < 0) return;
    const bool there = at != 0;
    const int place = std::clamp(at - 1, 0, 5);
    begin("clock_moves", saved(L"levels.ini", L"clock_moves") == 1);
    begin("clock_on", there);
    begin("info_at", place);
    begin("pb", best != 0);
    if (saved(L"hud.ini", L"clock_at") >= 0) begin("bars_on", 1);   // (they were always there)
    if (counters < 0) return;
    begin("level_on", there && counters);
    begin("level_at", place);
}
