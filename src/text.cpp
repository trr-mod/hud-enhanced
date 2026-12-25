#include "text.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace {

HDC g_dc = nullptr;                      // white on black: the brightness is how much of a pixel the text covers
HBITMAP g_bmp = nullptr;
uint32_t* g_bits = nullptr;
int g_w = 0, g_h = 0;
const wchar_t* g_asian = nullptr;         // the typeface for Japanese or Chinese

std::wstring wide(const char* s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 1 ? static_cast<size_t>(n) - 1 : 0, 0);
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

SIZE begin(const std::wstring& s, Face face, int px) {
    if (!g_dc) {
        g_dc = CreateCompatibleDC(nullptr);
        SetBkMode(g_dc, TRANSPARENT);
        SetTextColor(g_dc, RGB(255, 255, 255));
    }
    static std::map<std::tuple<int, int, const wchar_t*>, HFONT> fonts;
    if (fonts.size() > 32) {             // (a window that keeps being resized)
        SelectObject(g_dc, GetStockObject(SYSTEM_FONT));
        for (auto& f : fonts) DeleteObject(f.second);
        fonts.clear();
    }
    HFONT& f = fonts[{face, px, g_asian}];
    if (!f)
        f = CreateFontW(-px, 0, 0, 0, face == FACE_TITLE ? FW_NORMAL : FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                        CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                        g_asian ? g_asian : face == FACE_TITLE ? L"Palatino Linotype" : L"Segoe UI");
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

// Writes it into g_bits, m pixels from its corner, on black. w, h: with m all around; false: nothing to draw.
bool write(const std::wstring& s, Face face, int px, int m, SIZE& size, int& w, int& h) {
    if (s.empty()) return false;
    size = begin(s, face, px);
    w = size.cx + 2 * m;
    h = size.cy + 2 * m;
    if (!room_for(w, h)) return false;
    for (int i = 0; i < h; ++i) std::fill_n(g_bits + static_cast<size_t>(i) * g_w, w, 0u);
    TextOutW(g_dc, m, m, s.c_str(), static_cast<int>(s.size()));
    GdiFlush();
    return true;
}

// `a` of 255 parts of the colour over what is there.
void blend(uint32_t& d, uint32_t colour, uint32_t a) {
    const uint32_t src = colour | 0xFF000000u;
    uint32_t out = 0;
    for (int c = 0; c < 32; c += 8) out |= ((((src >> c) & 0xFF) * a + ((d >> c) & 0xFF) * (255 - a) + 127) / 255) << c;
    d = out;
}

}  // namespace

void text_language(const char* code) {
    g_asian = !strcmp(code, "ja") ? L"Yu Gothic UI" : !strcmp(code, "zh") ? L"Microsoft YaHei UI" : nullptr;
}

int text_width(const char* utf8, Face face, int px) { return begin(wide(utf8), face, px).cx; }

void draw_text(const Picture& p, const char* utf8, Face face, int px, int x, int y, Align align, uint32_t colour) {
    const int m = 2;                     // (some letters reach out of their box)
    SIZE size;
    int w, h;
    if (!write(wide(utf8), face, px, m, size, w, h)) return;
    if (align == ALIGN_CENTRE) x -= size.cx / 2;
    else if (align == ALIGN_RIGHT) x -= size.cx;
    x -= m;
    y -= h / 2;
    const uint32_t rgb[2] = {0, colour};
    const int drop = std::max(1, px / 16);
    for (int pass = 0; pass < 2; ++pass) {
        const int ox = x + (pass ? 0 : drop), oy = y + (pass ? 0 : drop);
        for (int i = std::max(0, -oy); i < h && oy + i < p.h; ++i)
            for (int j = std::max(0, -ox); j < w && ox + j < p.w; ++j) {
                uint32_t a = g_bits[static_cast<size_t>(i) * g_w + j] & 0xFF;
                if (!a) continue;
                if (!pass) a = a * 4 / 5;
                blend(p.pix[static_cast<size_t>(oy + i) * p.w + ox + j], rgb[pass], a);
            }
    }
}

void draw_outlined(const Picture& p, const char* utf8, int px, uint32_t colour) {
    const int edge = std::max(1, px / 14), m = edge + 2;
    SIZE size;
    int w, h;
    if (!write(wide(utf8), FACE_TEXT, px, m, size, w, h)) return;
    // The edge: what is at most that far from the text, first along the lines and then across them.
    static std::vector<uint8_t> along, around;
    const size_t all = static_cast<size_t>(w) * h;
    along.assign(all, 0);
    around.assign(all, 0);
    const auto text = [&](int i, int j) { return static_cast<uint8_t>(g_bits[static_cast<size_t>(i) * g_w + j]); };
    for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j)
            for (int k = std::max(0, j - edge); k <= std::min(w - 1, j + edge); ++k)
                along[static_cast<size_t>(i) * w + j] = std::max(along[static_cast<size_t>(i) * w + j], text(i, k));
    for (int i = 0; i < h; ++i)
        for (int k = std::max(0, i - edge); k <= std::min(h - 1, i + edge); ++k)
            for (int j = 0; j < w; ++j)
                around[static_cast<size_t>(i) * w + j] = std::max(around[static_cast<size_t>(i) * w + j], along[static_cast<size_t>(k) * w + j]);
    // The middle of the digits, not of the line: that has room below for letters like "g".
    TEXTMETRICW line = {};
    GLYPHMETRICS digit = {};
    static constexpr MAT2 AS_IT_IS = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    GetTextMetricsW(g_dc, &line);
    const bool known = GetGlyphOutlineW(g_dc, L'0', GGO_METRICS, &digit, 0, nullptr, &AS_IT_IS) != GDI_ERROR;
    const int twice = known ? 2 * (m + line.tmAscent - digit.gmptGlyphOrigin.y) + static_cast<int>(digit.gmBlackBoxY) : h;
    const int x = (p.w - w) / 2, y = (p.h - twice) / 2;
    for (int i = std::max(0, -y); i < h && y + i < p.h; ++i)
        for (int j = std::max(0, -x); j < w && x + j < p.w; ++j) {
            uint32_t& d = p.pix[static_cast<size_t>(y + i) * p.w + x + j];
            if (const uint32_t a = around[static_cast<size_t>(i) * w + j]) blend(d, 0, a * 9 / 10);
            if (const uint32_t a = text(i, j)) blend(d, colour, a);
        }
}

void fade(const Picture& p, int step, int steps) {
    if (step >= steps) return;
    auto* const bytes = reinterpret_cast<uint8_t*>(p.pix);
    std::for_each(bytes, bytes + static_cast<size_t>(p.w) * p.h * 4, [&](uint8_t& b) { b = static_cast<uint8_t>(b * step / steps); });
}
