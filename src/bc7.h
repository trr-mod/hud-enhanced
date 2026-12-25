// BC7, the way the pictures of the new graphics are kept: 16 bytes for a square of 4 x 4 pixels. https://learn.microsoft.com/windows/win32/direct3d11/bc7-format
#pragma once
#include <cstdint>

namespace bc7 {

constexpr int SIDE = 4, BYTES = 16;
void square(const uint8_t* bytes, uint32_t to[SIDE * SIDE]);   // 0xAARRGGBB, line by line

}  // namespace bc7
