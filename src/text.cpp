#include "text.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "../sdk/trml.hpp"
#include "font.h"
#include "games.h"

namespace {

font::Script g_script = font::WESTERN;

std::wstring wide(const char* s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 1 ? static_cast<size_t>(n) - 1 : 0, 0);
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

// Something written, on pixels of its own.
struct Run {
    std::vector<uint32_t> pix;
    int w = 0, h = 0;
    int wide = 0, margin = 0;                     // of the text, and what is on either side of it
    int middle = 0;                               // of its digits, from the top
    bool own = false;                             // in the game's letters, and of which script
    font::Script script = font::WESTERN;
};

// ---- in the game's letters ----

// Those of the language, or, as Japanese and Chinese have none for "X", the western ones. false: neither can write it.
bool letters(const std::wstring& s, int px, font::Letters& l) {
    for (const font::Script script : {g_script, font::WESTERN})
        if (l = {script, std::max(1, (px * 7 + 5) / 10)}; l.can(s)) return true;
    return false;
}

// They have colours of their own: a value is as they are, the others darker or in another colour, but as light and dark as they are.
void colour(std::vector<uint32_t>& pix, font::Script script, Ink ink) {
    static constexpr struct { uint32_t done, on_bar, light; } COLOURS[] = {   // (they are golden, green, white; light: in hundredths, to make the lightest of them full)
        {0xF4F4FF, 0xFFF4D8, 115}, {0xFFD060, 0xE8FFE0, 130}, {0xFFC850, 0xFFFFFF, 106}};
    if (ink == VALUE || ink == HURT) return;
    const auto& in = COLOURS[tomb::now->index];
    const uint32_t to = ink == KILLED ? 0xFF4A30 : ink == HEALED ? 0x58E850 : ink == ON_BAR ? in.on_bar : in.done;
    for (uint32_t& p : pix) {
        const uint32_t light = std::min(p >> 24, std::max({p & 0xFF, p >> 8 & 0xFF, p >> 16 & 0xFF}) * in.light / 100);
        uint32_t out = p & 0xFF000000;
        for (int c = 0; c < 24; c += 8) out |= (ink == NAME ? (p >> c & 0xFF) * (script == font::WESTERN ? 80 : 95) / 100 : (to >> c & 0xFF) * light / 255) << c;
        p = out;
    }
}

bool own(const std::wstring& s, int px, Ink ink, Run& r) {
    font::Letters l;
    if (!letters(s, px, l)) return false;
    r.own = true;
    r.script = l.script;
    r.wide = l.width(s);
    r.margin = l.digit / 2 + 2;                   // (some reach out of their place, and accents are above the digits)
    r.w = r.wide + 2 * r.margin;
    r.h = l.digit * 5 / 2 + 2 * r.margin;
    const int line = r.h / 2 + l.digit / 2;
    r.middle = line - l.digit / 2;
    r.pix.assign(static_cast<size_t>(r.w) * r.h, 0);
    l.write(s, r.pix, r.w, r.h, r.margin, line);
    colour(r.pix, l.script, ink);
    return true;
}

// ---- in a typeface of Windows ----

HDC g_dc = nullptr;                               // white on black: the brightness is how much of a pixel the text covers
HBITMAP g_bmp = nullptr;
uint32_t* g_bits = nullptr;
int g_w = 0, g_h = 0;

SIZE begin(const std::wstring& s, int px) {
    if (!g_dc) {
        g_dc = CreateCompatibleDC(nullptr);
        SetBkMode(g_dc, TRANSPARENT);
        SetTextColor(g_dc, RGB(255, 255, 255));
    }
    static std::map<std::pair<int, int>, HFONT> fonts;
    if (fonts.size() > 32) {                      // (a window that keeps being resized)
        SelectObject(g_dc, GetStockObject(SYSTEM_FONT));
        for (auto& f : fonts) DeleteObject(f.second);
        fonts.clear();
    }
    HFONT& f = fonts[{g_script, px}];
    if (!f)
        f = CreateFontW(-px, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                        DEFAULT_PITCH | FF_DONTCARE, g_script == font::JAPANESE ? L"Yu Gothic UI" : g_script == font::CHINESE ? L"Microsoft YaHei UI" : L"Segoe UI");
    SelectObject(g_dc, f);
    SIZE size = {};
    GetTextExtentPoint32W(g_dc, s.c_str(), static_cast<int>(s.size()), &size);
    return size;
}

bool room_for(int w, int h) {
    if (g_bmp && w <= g_w && h <= g_h) return true;
    w = std::max(w, g_w);
    h = std::max(h, g_h);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP b = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!b) return false;
    SelectObject(g_dc, b);
    if (g_bmp) DeleteObject(g_bmp);
    g_bmp = b;
    g_bits = static_cast<uint32_t*>(bits);
    g_w = w;
    g_h = h;
    return true;
}

bool of_windows(const std::wstring& s, int px, Ink ink, Run& r) {
    const SIZE size = begin(s, px);
    r.margin = 2 + std::max(1, px / 14);          // (some letters reach out of their box)
    r.wide = size.cx;
    r.w = size.cx + 2 * r.margin;
    r.h = size.cy + 2 * r.margin;
    if (!room_for(r.w, r.h)) return false;
    for (int i = 0; i < r.h; ++i) std::fill_n(g_bits + static_cast<size_t>(i) * g_w, r.w, 0u);
    TextOutW(g_dc, r.margin, r.margin, s.c_str(), static_cast<int>(s.size()));
    GdiFlush();
    TEXTMETRICW line = {};
    GLYPHMETRICS digit = {};
    static constexpr MAT2 AS_IT_IS = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    GetTextMetricsW(g_dc, &line);
    const bool known = GetGlyphOutlineW(g_dc, L'0', GGO_METRICS, &digit, 0, nullptr, &AS_IT_IS) != GDI_ERROR;
    r.middle = known ? r.margin + line.tmAscent - digit.gmptGlyphOrigin.y + static_cast<int>(digit.gmBlackBoxY) / 2 : r.h / 2;
    const TrmlTheme& t = trml::theme();
    const uint32_t rgb[] = {t.bright, t.muted, t.hi, 0xFFFFFF, 0xFFE9B0, 0xFF5A3C, 0x6CEB64};
    r.pix.resize(static_cast<size_t>(r.w) * r.h);
    for (int i = 0; i < r.h; ++i)
        for (int j = 0; j < r.w; ++j) {
            const uint32_t a = g_bits[static_cast<size_t>(i) * g_w + j] & 0xFF;
            uint32_t out = a << 24;
            for (int c = 0; c < 24; c += 8) out |= ((rgb[ink] >> c & 0xFF) * a + 127) / 255 << c;
            r.pix[static_cast<size_t>(i) * r.w + j] = out;
        }
    return true;
}

// ---- onto the picture ----

bool write(const char* utf8, int px, Ink ink, Run& r) {
    const std::wstring s = wide(utf8);
    return !s.empty() && (own(s, px, ink, r) || of_windows(s, px, ink, r));
}

void over(uint32_t& d, uint32_t s) {              // both premultiplied
    const uint32_t rest = 255 - (s >> 24);
    uint32_t out = 0;
    for (int c = 0; c < 32; c += 8) out |= std::min(255u, (s >> c & 0xFF) + ((d >> c & 0xFF) * rest + 127) / 255) << c;
    d = out;
}

// With its corner at x, y. shade: something as large as it, of which only how much it covers counts, to be black under it.
void put(const Picture& p, const Run& r, int x, int y, const std::vector<uint8_t>& shade) {
    for (int i = std::max(0, -y); i < r.h && y + i < p.h; ++i)
        for (int j = std::max(0, -x); j < r.w && x + j < p.w; ++j) {
            uint32_t& d = p.pix[static_cast<size_t>(y + i) * p.w + x + j];
            const size_t at = static_cast<size_t>(i) * r.w + j;
            if (shade[at]) over(d, static_cast<uint32_t>(shade[at]) << 24);
            if (r.pix[at] >> 24) over(d, r.pix[at]);
        }
}

// What is at most `edge` pixels from it, first along the lines and then across them; parts: of 100, how dark.
std::vector<uint8_t> around(const Run& r, int edge, uint32_t parts) {
    std::vector<uint8_t> along(r.pix.size()), all(r.pix.size());
    for (int i = 0; i < r.h; ++i)
        for (int j = 0; j < r.w; ++j)
            for (int k = std::max(0, j - edge); k <= std::min(r.w - 1, j + edge); ++k)
                along[static_cast<size_t>(i) * r.w + j] = std::max(along[static_cast<size_t>(i) * r.w + j], static_cast<uint8_t>(r.pix[static_cast<size_t>(i) * r.w + k] >> 24));
    for (int i = 0; i < r.h; ++i)
        for (int k = std::max(0, i - edge); k <= std::min(r.h - 1, i + edge); ++k)
            for (int j = 0; j < r.w; ++j)
                all[static_cast<size_t>(i) * r.w + j] = std::max(all[static_cast<size_t>(i) * r.w + j], along[static_cast<size_t>(k) * r.w + j]);
    for (uint8_t& a : all) a = static_cast<uint8_t>(a * parts / 100);
    return all;
}

}  // namespace

void text_language(const char* code) { g_script = !strcmp(code, "ja") ? font::JAPANESE : !strcmp(code, "zh") ? font::CHINESE : font::WESTERN; }

int text_width(const char* utf8, int px) {
    const std::wstring s = wide(utf8);
    font::Letters l;
    return letters(s, px, l) ? l.width(s) : begin(s, px).cx;
}

void draw_text(const Picture& p, const char* utf8, int px, int x, int y, Align align, Ink ink) {
    Run r;
    if (!write(utf8, px, ink, r)) return;
    if (align == ALIGN_CENTRE) x -= r.wide / 2;
    else if (align == ALIGN_RIGHT) x -= r.wide;
    std::vector<uint8_t> shade;
    if (r.own) {                                  // (the signs have no edge of their own: the game too gives them one)
        shade = around(r, std::max(1, px / 20), r.script == font::WESTERN ? 45 : 90);
    } else {                                      // a soft shadow
        shade.assign(r.pix.size(), 0);
        const int drop = std::max(1, px / 16);
        for (int i = drop; i < r.h; ++i)
            for (int j = drop; j < r.w; ++j)
                shade[static_cast<size_t>(i) * r.w + j] = static_cast<uint8_t>((r.pix[static_cast<size_t>(i - drop) * r.w + j - drop] >> 24) * 4 / 5);
    }
    put(p, r, x - r.margin, y - r.middle, shade);
}

void draw_outlined(const Picture& p, const char* utf8, int px, Ink ink, Align align) {
    Run r;
    if (!write(utf8, px, ink, r)) return;
    const int edge = std::max(1, px / 14), room = p.w - r.wide;
    const int x = align == ALIGN_CENTRE ? (p.w - r.w) / 2 : (align == ALIGN_LEFT ? 2 * edge + 1 : room - 2 * edge - 1) - r.margin;
    put(p, r, x, p.h / 2 - r.middle, around(r, edge, 90));
}

void fade(const Picture& p, int step, int steps) {
    if (step >= steps) return;
    auto* const bytes = reinterpret_cast<uint8_t*>(p.pix);
    std::for_each(bytes, bytes + static_cast<size_t>(p.w) * p.h * 4, [&](uint8_t& b) { b = static_cast<uint8_t>(b * step / steps); });
}
