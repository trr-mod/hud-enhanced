#include "folders.h"

#include <windows.h>

#include "font.h"
#include "games.h"

bool folders::init() {
    wchar_t dll[MAX_PATH];                        // <the games>\<1, 2, 3>\tomb1_orig.dll
    if (!GetModuleFileNameW(reinterpret_cast<HMODULE>(tomb::base), dll, MAX_PATH)) return false;
    const std::wstring game(dll, wcsrchr(dll, L'\\') + 1);
    mods = game + L"mods\\";
    font::from(game + L"TEX\\");
    return true;
}
