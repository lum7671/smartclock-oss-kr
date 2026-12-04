#pragma once
#include <stdint.h>

class TFT_eSPI;

// Decode next UTF-8 codepoint and advance p; returns 0 at end of string.
uint32_t utf8Next(const char*& p);

// Compose a modern Hangul syllable (0xAC00..0xD7A3) or compat jamo (0x3131..0x3163)
// into 16x16 or 24x24 MSB-first row bitmaps. Returns false for unsupported codepoints.
bool krCompose(uint32_t cp, uint16_t rows[16]);
bool krCompose24(uint32_t cp, uint32_t rows[24]);

// Pixel width of UTF-8 string s in TFT_eSPI font (supports ASCII + Hangul).
int16_t uiTextWidth(TFT_eSPI& d, const char* s, uint8_t font);

// Draw UTF-8 string s (ASCII + Hangul) with datum and optional background/padding.
int16_t uiDrawText(TFT_eSPI& d, const char* s, int32_t x, int32_t y, uint8_t font,
                   uint16_t fg, uint16_t bg, uint8_t datum, int pad = 0, bool transparent = false);
