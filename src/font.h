// The game's own letters: where each one is comes from the tables in its DLL, their pictures from the game's folder, where they stay. There are
// two of each: small and hard-edged for the old graphics, eight times as large for the new ones. The thread that draws the views only.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace font {

void from(const std::wstring& folder);            // where the pictures are, with \ at its end. They are looked for when they are needed
enum Script { WESTERN, JAPANESE, CHINESE };

// With the graphics in use now. digit: how tall a digit is, in pixels.
struct Letters {
    Script script;
    int digit;
    bool can(const std::wstring& s) const;        // is there every letter of it, and its picture? If not nothing can be done with it
    int width(const std::wstring& s) const;
    // Onto pixels of premultiplied BGRA, w of them in a line: x is where it begins, y the line the letters stand on.
    void write(const std::wstring& s, std::vector<uint32_t>& to, int w, int h, int x, int y) const;
};

}  // namespace font
