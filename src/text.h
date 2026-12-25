// Text on a picture of premultiplied BGRA pixels, in the game's own letters, those of the graphics in use. Where they cannot be had (a letter
// they do not have, files that are not as expected) in a typeface of Windows. The drawing thread only.
#pragma once
#include <cstdint>

struct Picture {
    uint32_t* pix;
    int w, h;
};
enum Ink { VALUE, NAME, DONE, ON_BAR, HURT, KILLED, HEALED };   // what it is: its colour. DONE: there is no better or no more. KILLED: also what Lara loses
enum Align { ALIGN_LEFT, ALIGN_CENTRE, ALIGN_RIGHT };

void text_language(const char* code);             // "ja" and "zh" have letters of their own
int text_width(const char* utf8, int px);         // px: a digit is 7/10 of that
// x: its left edge, middle or right edge; y: the middle of its digits.
void draw_text(const Picture& p, const char* utf8, int px, int x, int y, Align align, Ink ink);
// Digits, in the middle of the picture or on one side of it, with a dark edge all around: to be read on anything.
void draw_outlined(const Picture& p, const char* utf8, int px, Ink ink, Align align = ALIGN_CENTRE);
void fade(const Picture& p, int step, int steps);   // what is drawn: step of steps of it, the rest is seen through
