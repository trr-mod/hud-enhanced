#include "font.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <tuple>

#include "bc7.h"
#include "games.h"

namespace {

using namespace font;

// ---- where each letter is: the tables in the game's DLL ----

constexpr int CELLS_SIDE = 256;                   // the places in a picture are for one of this size, whatever it has
struct Letter {
    uint32_t code;                                // of Unicode
    uint16_t advance, parts;
    struct { uint16_t cell; int8_t x, y; } part[2];   // the second one is an accent's letter
};
struct Cell { uint16_t picture; uint8_t u, v, w, h; int8_t x, y; };   // x, y: from the pen, on the line the letters stand on
static_assert(sizeof(Letter) == 16 && sizeof(Cell) == 8);

struct Set {
    uint32_t letters, cells;                      // from tomb::now->letters
    int letter_count, cell_count;
    const wchar_t* file;
    int digit;                                    // how tall one is, in the units of the tables
};
constexpr Set SETS[] = {{0x73A0, 0x9F00, 0x2B6, 0x1A3, L"FONT", 12}, {0xAC20, 0xD6A0, 0x2A8, 0x1AC, L"FONT", 14},   // I and II; III
                        {0x0, 0x4D10, 0x4D1, 0x4D1, L"FONT_JA", 11}, {0xE400, 0x14E40, 0x6A4, 0x6A4, L"FONT_CN", 11}};   // (no digits: signs that go well with them)
const Set& set_of(Script s) { return SETS[s == WESTERN ? tomb::now->index == 2 : s + 1]; }

bool find(const Set& set, uint32_t code, Letter& to) {
    const Letter* const first = &tomb::at<const Letter>(tomb::now->letters + set.letters);
    const Letter* const last = first + set.letter_count;
    const Letter* const l = std::lower_bound(first, last, code, [](const Letter& a, uint32_t c) { return a.code < c; });
    if (l != last && l->code == code) {
        to = *l;
        return to.parts <= 2 && std::all_of(to.part, to.part + to.parts, [&](const auto& p) { return p.cell < set.cell_count; });
    }
    // III has no such letter, but what it is made of.
    Letter accent;
    if (code != 0x3CD || !find(set, 0x3C5, to) || !find(set, 0x3CC, accent) || to.parts != 1 || accent.parts != 2) return false;
    to.part[to.parts++] = accent.part[0];
    return true;
}

// ---- the pictures ----

std::wstring g_folder;

struct Picture {
    HANDLE file = INVALID_HANDLE_VALUE;
    int times = 0;                                // how much larger than CELLS_SIDE; 0: it cannot be read
    int first = 0;                                // where its pixels begin
    bool packed = false;                          // BC7, else BGRA
};
bool read(const Picture& p, size_t at, void* to, size_t size) {
    OVERLAPPED from = {};
    from.Offset = static_cast<DWORD>(at);
    DWORD n = 0;
    return ReadFile(p.file, to, static_cast<DWORD>(size), &n, &from) && n == size;
}
Picture open(const std::wstring& path) {
    Picture p;
    p.file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    uint32_t h[37] = {};                          // DDS: a header of 32 words, and 5 more for the newer formats
    if (p.file == INVALID_HANDLE_VALUE || !read(p, 0, h, sizeof h) || h[0] != 0x20534444 || h[3] != h[4]) return p;
    constexpr uint32_t DX10 = 0x30315844, BC7_UNORM = 98, BC7_SRGB = 99;
    p.packed = h[21] == DX10 && (h[32] == BC7_UNORM || h[32] == BC7_SRGB);
    const bool plain = !h[21] && h[22] == 32 && h[23] == 0xFF0000 && h[24] == 0xFF00 && h[25] == 0xFF && h[26] == 0xFF000000;
    if ((p.packed || plain) && h[3] % CELLS_SIDE == 0 && h[3] <= 16u * CELLS_SIDE) p.times = static_cast<int>(h[3]) / CELLS_SIDE;
    p.first = p.packed ? 148 : 128;
    return p;
}
using Place = std::tuple<const Set*, int, bool>;   // which picture or cell of a set, and of which graphics: true, the new ones
std::map<Place, Picture> g_pictures;
const Picture& picture(const Set& set, int number, bool fresh) {
    const auto [at, unknown] = g_pictures.try_emplace({&set, number, fresh});
    if (unknown) at->second = open(g_folder + set.file + std::to_wstring(number) + (fresh ? L".DDS" : L"_OG.DDS"));
    return at->second;
}

// The picture of a letter, premultiplied. times 0: there is none.
struct Drawn { int w = 0, h = 0, times = 0; std::vector<uint32_t> pix; };
Drawn load(const Picture& p, const Cell& c) {
    Drawn d;
    if (!p.times) return d;
    d.w = c.w * p.times;
    d.h = c.h * p.times;
    d.pix.resize(static_cast<size_t>(d.w) * d.h);
    const int u = c.u * p.times, v = c.v * p.times, side = p.times * CELLS_SIDE;
    if (u + d.w > side || v + d.h > side) return d;
    if (!p.packed) {
        for (int y = 0; y < d.h; ++y)
            if (!read(p, p.first + (static_cast<size_t>(v + y) * side + u) * 4, &d.pix[static_cast<size_t>(y) * d.w], static_cast<size_t>(d.w) * 4)) return d;
    } else {
        const int from = u / bc7::SIDE, count = (u + d.w + bc7::SIDE - 1) / bc7::SIDE - from;
        std::vector<uint8_t> line(static_cast<size_t>(count) * bc7::BYTES);
        for (int row = v / bc7::SIDE; row * bc7::SIDE < v + d.h; ++row) {
            if (!read(p, p.first + (static_cast<size_t>(row) * (side / bc7::SIDE) + from) * bc7::BYTES, line.data(), line.size())) return d;
            for (int i = 0; i < count; ++i) {
                uint32_t square[bc7::SIDE * bc7::SIDE];
                bc7::square(&line[static_cast<size_t>(i) * bc7::BYTES], square);
                for (int k = 0; k < bc7::SIDE * bc7::SIDE; ++k) {
                    const int x = (from + i) * bc7::SIDE + k % bc7::SIDE - u, y = row * bc7::SIDE + k / bc7::SIDE - v;
                    if (x >= 0 && x < d.w && y >= 0 && y < d.h) d.pix[static_cast<size_t>(y) * d.w + x] = square[k];
                }
            }
        }
    }
    for (uint32_t& q : d.pix) {
        const uint32_t a = q >> 24;
        uint32_t out = a << 24;
        for (int i = 0; i < 24; i += 8) out |= ((q >> i & 0xFF) * a + 127) / 255 << i;
        q = out;
    }
    d.times = p.times;
    return d;
}

// A letter as large as it is asked for: each pixel is the mean of what is under it. So the small ones of the old graphics keep their hard
// edges, and the large ones of the new graphics are smooth.
struct Sized { int x = 0, y = 0, w = 0, h = 0; std::vector<uint32_t> pix; };   // x, y: from the pen
Sized resize(const Drawn& d, const Cell& c, double unit) {
    Sized s;
    const auto lay = [&](int from, int count, int& first, int& n) {   // the pixels that `count` units from `from` on fall on
        first = static_cast<int>(std::floor(from * unit));
        n = static_cast<int>(std::ceil((from + count) * unit)) - first;
    };
    lay(c.x, c.w, s.x, s.w);
    lay(c.y, c.h, s.y, s.h);
    const double step = d.times / unit;           // of the picture's pixels in one of these
    // Along the lines first, then across them. Both the same way: for each new one, how much of which old ones.
    const auto mean = [step](int first, double begins, int old, int n, auto&& take) {
        for (int i = 0; i < n; ++i) {
            const double from = (first + i) * step - begins, to = from + step;
            for (int k = std::max(0, static_cast<int>(std::floor(from))); k < old && k < to; ++k)
                if (const double part = std::min(to, k + 1.0) - std::max(from, static_cast<double>(k)); part > 0) take(i, k, static_cast<float>(part / step));
        }
    };
    std::vector<float> lines(static_cast<size_t>(s.w) * d.h * 4), all(static_cast<size_t>(s.w) * s.h * 4);
    mean(s.x, static_cast<double>(c.x) * d.times, d.w, s.w, [&](int i, int k, float part) {
        for (int y = 0; y < d.h; ++y)
            for (int b = 0; b < 4; ++b) lines[(static_cast<size_t>(y) * s.w + i) * 4 + b] += part * static_cast<float>(d.pix[static_cast<size_t>(y) * d.w + k] >> 8 * b & 0xFF);
    });
    mean(s.y, static_cast<double>(c.y) * d.times, d.h, s.h, [&](int i, int k, float part) {
        for (size_t x = 0; x < static_cast<size_t>(s.w) * 4; ++x) all[static_cast<size_t>(i) * s.w * 4 + x] += part * lines[static_cast<size_t>(k) * s.w * 4 + x];
    });
    s.pix.resize(static_cast<size_t>(s.w) * s.h);
    for (size_t i = 0; i < s.pix.size(); ++i)
        for (int b = 0; b < 4; ++b) s.pix[i] |= static_cast<uint32_t>(std::min(255.0f, all[i * 4 + b] + 0.5f)) << 8 * b;
    return s;
}

// Each is read and resized once.
std::map<Place, Drawn> g_drawn;
std::map<std::pair<Place, int>, Sized> g_sized;
const Cell& cell_of(const Set& set, int cell) { return (&tomb::at<const Cell>(tomb::now->letters + set.cells))[cell]; }
const Drawn& drawn(const Set& set, int cell, bool fresh) {
    const auto [at, unknown] = g_drawn.try_emplace({&set, cell, fresh});
    if (unknown) at->second = load(picture(set, cell_of(set, cell).picture, fresh), cell_of(set, cell));
    return at->second;
}
const Sized& sized(const Set& set, int cell, bool fresh, int digit) {
    if (g_sized.size() > 2000) g_sized.clear();   // (a window that keeps being resized)
    const auto [at, unknown] = g_sized.try_emplace({Place{&set, cell, fresh}, digit});
    if (unknown) at->second = resize(drawn(set, cell, fresh), cell_of(set, cell), static_cast<double>(digit) / set.digit);
    return at->second;
}

// Each letter with where its pen is; returns where that is after the last one.
template <class F> int each(const Set& set, int digit, const std::wstring& s, F&& f) {
    const double unit = static_cast<double>(digit) / set.digit;
    int pen = 0;                                  // (in the units of the tables)
    for (const wchar_t c : s) {
        Letter l;
        if (!find(set, c, l)) continue;
        f(l, static_cast<int>(std::lround(pen * unit)), unit);
        pen += l.advance;
    }
    return static_cast<int>(std::lround(pen * unit));
}

}  // namespace

void font::from(const std::wstring& folder) {
    for (const auto& p : g_pictures)
        if (p.second.file != INVALID_HANDLE_VALUE) CloseHandle(p.second.file);
    g_pictures.clear();
    g_drawn.clear();
    g_sized.clear();
    g_folder = folder;
}

bool Letters::can(const std::wstring& s) const {
    const Set& set = set_of(script);
    return digit > 0 && std::all_of(s.begin(), s.end(), [&](wchar_t c) {
        Letter l;
        return find(set, c, l) && std::all_of(l.part, l.part + l.parts, [&](const auto& p) { return drawn(set, p.cell, tomb::new_graphics()).times != 0; });
    });
}

int Letters::width(const std::wstring& s) const {
    return each(set_of(script), digit, s, [](const Letter&, int, double) {});
}

void Letters::write(const std::wstring& s, std::vector<uint32_t>& to, int w, int h, int x, int y) const {
    const Set& set = set_of(script);
    each(set, digit, s, [&](const Letter& l, int pen, double unit) {
        for (int i = 0; i < l.parts; ++i) {
            const Sized& from = sized(set, l.part[i].cell, tomb::new_graphics(), digit);
            const int left = x + pen + from.x + static_cast<int>(std::lround(l.part[i].x * unit)), top = y + from.y + static_cast<int>(std::lround(l.part[i].y * unit));
            for (int j = std::max(0, -top); j < from.h && top + j < h; ++j)
                for (int k = std::max(0, -left); k < from.w && left + k < w; ++k) {
                    const uint32_t q = from.pix[static_cast<size_t>(j) * from.w + k], rest = 255 - (q >> 24);
                    uint32_t& d = to[static_cast<size_t>(top + j) * w + left + k];
                    uint32_t out = 0;
                    for (int b = 0; b < 32; b += 8) out |= std::min(255u, (q >> b & 0xFF) + ((d >> b & 0xFF) * rest + 127) / 255) << b;
                    d = out;
                }
        }
    });
}
