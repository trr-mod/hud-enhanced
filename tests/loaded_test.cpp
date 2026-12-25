// The finished mod in the finished loader, beside a copy of a game's own DLL that is not started (its exports are replaced in
// memory): loaded_test <the game: 1, 2, 3> <the loader's dist folder> <the game's DLL> <the DLLs of the mods, in the order they
// are loaded>..., in an empty folder. With other mods: each finds its places in the game's code still free.
#include <windows.h>

#include <fstream>
#include <sstream>
#include <string>

#include "check.h"

static void* replace(void* fn, void* with) {
    uint8_t jump[12] = {0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0};
    memcpy(jump + 2, &with, 8);
    DWORD old;
    VirtualProtect(fn, sizeof jump, PAGE_EXECUTE_READWRITE, &old);
    return memcpy(fn, jump, sizeof jump);
}

static std::string text_of(const char* file) {
    std::stringstream text;
    text << std::ifstream(file, std::ios::binary).rdbuf();
    return text.str();
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 5) return 2;
    const std::wstring n = argv[1], dist = std::wstring(argv[2]) + L"\\" + n + L"\\";
    const std::wstring tomb = L"tomb" + n + L".dll", orig = L"tomb" + n + L"_orig.dll";
    CreateDirectoryW(L"mods", nullptr);
    CreateDirectoryW(L"mods\\levels", nullptr);
    CHECK(CopyFileW((dist + tomb).c_str(), tomb.c_str(), TRUE) && CopyFileW((dist + L"trml.dll").c_str(), L"trml.dll", TRUE));
    CHECK(CopyFileW(argv[3], orig.c_str(), TRUE));
    std::string on = "[mods]\n";
    for (int i = 4; i < argc; ++i) {
        const std::wstring file = wcsrchr(argv[i], L'\\') + 1;
        CHECK(CopyFileW(argv[i], (L"mods\\" + file).c_str(), TRUE));
        on += std::string(file.begin(), file.end()) + "=1\n";
    }
    std::ofstream("loader.ini") << on;
    // What Level Select 0.6 has left: the choices for the clock, and a best time.
    const std::string settings = "[settings]\nclock_at=3\nclock_best=0\nclock_moves=1\nresources=2\n", times = "; x\r\n2 9000  5:00.0  x\r\n";
    std::ofstream("mods/levels.ini", std::ios::binary) << settings;
    std::ofstream("mods/levels/times.txt", std::ios::binary) << times;

    wchar_t path[MAX_PATH];
    GetFullPathNameW(tomb.c_str(), MAX_PATH, path, nullptr);
    HMODULE loader = LoadLibraryW(path), game = GetModuleHandleW(orig.c_str());
    CHECK(loader && game);
    if (!loader || !game) return finish();
    static bool reached = false;
    replace(reinterpret_cast<void*>(GetProcAddress(game, "run")), reinterpret_cast<void*>(+[] { reached = true; }));
    static uint8_t shared[0x1000] = {};   // what the exe gives to `run`; its language is English
    reinterpret_cast<void (*)(void*)>(reinterpret_cast<void*>(GetProcAddress(loader, "run")))(shared);
    CHECK(reached);

    const std::string log = text_of("loader.log");
    for (int i = 4; i < argc; ++i) {
        const std::wstring file = wcsrchr(argv[i], L'\\') + 1;
        CHECK(log.find("(" + std::string(file.begin(), file.end()) + "): running") != std::string::npos);
    }
    for (const char* bad : {"refused", "cannot", "crashed", "switched off", "another version", "another mod"}) CHECK(log.find(bad) == std::string::npos);
    CHECK(log.find("Level Select has kept until now") != std::string::npos);
    const std::string kept = text_of("mods/hud.ini");
    for (const char* line : {"info_at=2", "level_at=0", "tech_at=2", "\nclock=1", "pb=0", "clock_moves=1", "secrets=1", "kills=1", "items=1", "\nspeed=1", "\nfps=0", "clock_on=1", "clock_key=none",
                             "level_on=0", "tech_on=0", "bars_on=0", "bars_key=none", "lara_damage=1"}) CHECK(kept.find(line) != std::string::npos);
    CHECK((kept.find("crystals=1") != std::string::npos) == (n == L"3"));   // (the others have none to collect)
    CHECK(text_of("mods/levels/times.txt") == times && GetFileAttributesW(L"mods\\hud\\times.txt") == INVALID_FILE_ATTRIBUTES);
    if (g_failed) printf("%s\n%s\n", log.c_str(), kept.c_str());
    const int code = finish();
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));   // (the game's DLL is not asked to clean up)
}
