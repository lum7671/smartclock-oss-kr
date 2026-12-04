#include "kr_font.h"
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <algorithm>
#include <cstring>
#include "kr_font_data.h"

namespace {

// 8x4x4 composition rules for 16x16 font.
constexpr uint8_t CHO_NO_JONG[21] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 3, 3, 3, 1, 2, 4, 4, 4, 2, 1, 3, 0};
constexpr uint8_t CHO_WITH_JONG[21] = {5, 5, 5, 5, 5, 5, 5, 5, 6, 7, 7, 7, 6, 6, 7, 7, 7, 6, 6, 7, 5};
constexpr uint8_t JONG_BY_JUNG[21] = {0, 2, 0, 2, 1, 2, 1, 2, 3, 0, 2, 1, 3, 3, 1, 2, 1, 3, 3, 1, 1};

// Compatibility Jamo (U+3131..U+314E -> cho 0..18, or 0xFF if jong-only).
constexpr uint8_t COMPAT_CHO[30] = {
    0, 1, 0xFF, 2, 0xFF, 0xFF, 3, 4, 5, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 6, 7, 8, 0xFF, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18
};

bool hasNonAscii(const char* s) {
  for (; *s; ++s) if ((uint8_t)*s >= 0x80) return true;
  return false;
}

bool isHangul(uint32_t cp) {
  return (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0x3131 && cp <= 0x3163);
}

int hangulAdvance(uint8_t font) {
  return font >= 4 ? 24 : 16;
}

int degreeWidth(uint8_t font) {
  return font >= 4 ? 9 : 6;
}

void orGlyph(uint16_t index, uint16_t rows[16]) {
  if (index >= 344) return;
  uint16_t off = pgm_read_word(&KR_GLYPH_OFF[index]);
  uint8_t b0 = pgm_read_byte(&KR_GLYPH_DATA[off]);
  uint8_t b1 = pgm_read_byte(&KR_GLYPH_DATA[off + 1]);
  if (b0 == 0xFF && b1 == 0xFF) return;
  int x0 = b0 >> 4, y0 = b0 & 0x0F;
  int w = (b1 >> 4) + 1, h = (b1 & 0x0F) + 1;
  const uint8_t* bits = &KR_GLYPH_DATA[off + 2];
  int idx = 0;
  for (int py = 0; py < h; ++py) {
    uint16_t row = 0;
    for (int px = 0; px < w; ++px, ++idx) {
      if (pgm_read_byte(&bits[idx >> 3]) & (0x80 >> (idx & 7))) {
        row |= (uint16_t)(0x8000 >> (x0 + px));
      }
    }
    if (y0 + py < 16) rows[y0 + py] |= row;
  }
}

void orGlyph24(uint16_t index, uint32_t rows[24]) {
  if (index >= 191) return;
  uint16_t off = pgm_read_word(&KR24_GLYPH_OFF[index]);
  uint8_t b0 = pgm_read_byte(&KR24_GLYPH_DATA[off]);
  uint8_t b1 = pgm_read_byte(&KR24_GLYPH_DATA[off + 1]);
  uint8_t b2 = pgm_read_byte(&KR24_GLYPH_DATA[off + 2]);
  if (b0 == 0xFF && b1 == 0xFF && b2 == 0xFF) return;
  uint32_t hdr = (uint32_t)b0 | ((uint32_t)b1 << 8) | ((uint32_t)b2 << 16);
  int x0 = hdr & 0x1F, y0 = (hdr >> 5) & 0x1F;
  int w = ((hdr >> 10) & 0x1F) + 1, h = ((hdr >> 15) & 0x1F) + 1;
  const uint8_t* bits = &KR24_GLYPH_DATA[off + 3];
  int idx = 0;
  for (int py = 0; py < h; ++py) {
    uint32_t row = 0;
    for (int px = 0; px < w; ++px, ++idx) {
      if (pgm_read_byte(&bits[idx >> 3]) & (0x80 >> (idx & 7))) {
        row |= (1u << (23 - (x0 + px)));
      }
    }
    if (y0 + py < 24) rows[y0 + py] |= row;
  }
}

void drawHangul16(TFT_eSPI& d, int32_t x, int32_t y, const uint16_t rows[16], uint16_t fg) {
  for (int r = 0; r < 16; ++r) {
    uint16_t bits = rows[r];
    if (!bits) continue;
    for (int c = 0; c < 16; ++c) {
      if (bits & (0x8000 >> c)) d.drawPixel(x + c, y + r, fg);
    }
  }
}

void drawHangul24(TFT_eSPI& d, int32_t x, int32_t y, const uint32_t rows[24], uint16_t fg) {
  for (int r = 0; r < 24; ++r) {
    uint32_t bits = rows[r];
    if (!bits) continue;
    for (int c = 0; c < 24; ++c) {
      if (bits & (1u << (23 - c))) d.drawPixel(x + c, y + r, fg);
    }
  }
}

}  // namespace

uint32_t utf8Next(const char*& p) {
  uint8_t b0 = (uint8_t)*p;
  if (!b0) return 0;
  ++p;
  if (b0 < 0x80) return b0;
  if ((b0 & 0xE0) == 0xC0) {
    uint8_t b1 = (uint8_t)*p;
    if ((b1 & 0xC0) != 0x80) return '?';
    ++p;
    return ((uint32_t)(b0 & 0x1F) << 6) | (b1 & 0x3F);
  }
  if ((b0 & 0xF0) == 0xE0) {
    uint8_t b1 = (uint8_t)p[0], b2 = (uint8_t)p[1];
    if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) return '?';
    p += 2;
    return ((uint32_t)(b0 & 0x0F) << 12) | ((uint32_t)(b1 & 0x3F) << 6) | (b2 & 0x3F);
  }
  if ((b0 & 0xF8) == 0xF0) {
    uint8_t b1 = (uint8_t)p[0], b2 = (uint8_t)p[1], b3 = (uint8_t)p[2];
    if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) return '?';
    p += 3;
    return ((uint32_t)(b0 & 0x07) << 18) | ((uint32_t)(b1 & 0x3F) << 12) |
           ((uint32_t)(b2 & 0x3F) << 6) | (b3 & 0x3F);
  }
  return '?';
}

bool krCompose(uint32_t cp, uint16_t rows[16]) {
  memset(rows, 0, sizeof(uint16_t) * 16);
  if (cp >= 0xAC00 && cp <= 0xD7A3) {
    uint32_t idx = cp - 0xAC00;
    uint8_t cho = idx / 588;
    uint8_t jung = (idx % 588) / 28;
    uint8_t jong = idx % 28;
    uint8_t choKind = jong == 0 ? CHO_NO_JONG[jung] : CHO_WITH_JONG[jung];
    uint8_t jungKind = (jong == 0 ? 0 : 2) + ((cho == 0 || cho == 15) ? 0 : 1);
    orGlyph((uint16_t)choKind * 19 + cho, rows);
    orGlyph((uint16_t)152 + jungKind * 21 + jung, rows);
    if (jong > 0) {
      uint8_t jongKind = JONG_BY_JUNG[jung];
      orGlyph((uint16_t)236 + jongKind * 27 + (jong - 1), rows);
    }
    return true;
  }
  if (cp >= 0x3131 && cp <= 0x314E) {
    uint8_t cho = COMPAT_CHO[cp - 0x3131];
    if (cho != 0xFF) { orGlyph(cho, rows); return true; }
  }
  if (cp >= 0x314F && cp <= 0x3163) {
    orGlyph((uint16_t)152 + 21 + (cp - 0x314F), rows);
    return true;
  }
  return false;
}

bool krCompose24(uint32_t cp, uint32_t rows[24]) {
  memset(rows, 0, sizeof(uint32_t) * 24);
  if (cp >= 0xAC00 && cp <= 0xD7A3) {
    uint32_t idx = cp - 0xAC00;
    uint8_t cho = idx / 588;
    uint8_t jung = (idx % 588) / 28;
    uint8_t jong = idx % 28;
    uint8_t jg = pgm_read_byte(&KR24_JUNG_GROUP[jung]);
    uint8_t ti = jg * 2 + (jong > 0 ? 1 : 0);
    uint8_t cb = pgm_read_byte(&KR24_TRIPLES[ti][0]);
    uint8_t jb = pgm_read_byte(&KR24_TRIPLES[ti][1]);
    uint8_t kb = pgm_read_byte(&KR24_TRIPLES[ti][2]);
    orGlyph24((uint16_t)cb * 19 + cho, rows);
    orGlyph24((uint16_t)95 + jb * 21 + jung, rows);
    if (jong > 0) orGlyph24((uint16_t)137 + kb * 27 + (jong - 1), rows);
    return true;
  }
  if (cp >= 0x3131 && cp <= 0x314E) {
    uint8_t cho = COMPAT_CHO[cp - 0x3131];
    if (cho != 0xFF) { orGlyph24(cho, rows); return true; }
  }
  if (cp >= 0x314F && cp <= 0x3163) {
    orGlyph24((uint16_t)95 + (cp - 0x314F), rows);
    return true;
  }
  return false;
}

int16_t uiTextWidth(TFT_eSPI& d, const char* s, uint8_t font) {
  if (!s || !*s) return 0;
  if (!hasNonAscii(s)) return d.textWidth(s, font);
  int16_t total = 0;
  char ascii[64];
  int ai = 0;
  auto flushAscii = [&]() {
    if (ai > 0) {
      ascii[ai] = 0;
      total += d.textWidth(ascii, font);
      ai = 0;
    }
  };
  const char* p = s;
  while (*p) {
    uint32_t cp = utf8Next(p);
    if (cp >= 32 && cp <= 127) {
      ascii[ai++] = (char)cp;
      if (ai == (int)sizeof(ascii) - 1) flushAscii();
    } else if (isHangul(cp)) {
      flushAscii();
      total += hangulAdvance(font);
    } else {
      flushAscii();
      if (cp == 0x00B0) total += degreeWidth(font);
    }
  }
  flushAscii();
  return total;
}

int16_t uiDrawText(TFT_eSPI& d, const char* s, int32_t x, int32_t y, uint8_t font,
                   uint16_t fg, uint16_t bg, uint8_t datum, int pad, bool transparent) {
  if (!s) return 0;
  if (!hasNonAscii(s)) {
    if (transparent) d.setTextColor(fg);
    else d.setTextColor(fg, bg);
    d.setTextDatum(datum);
    d.setTextPadding(pad);
    int16_t w = d.drawString(s, x, y, font);
    d.setTextPadding(0);
    return w;
  }

  int16_t cw = uiTextWidth(d, s, font);
  int16_t ch = d.fontHeight(font);
  int32_t ox = x, oy = y;
  switch (datum) {
    case TC_DATUM: ox -= cw / 2; break;
    case TR_DATUM: ox -= cw; break;
    case ML_DATUM: oy -= ch / 2; break;
    case MC_DATUM: ox -= cw / 2; oy -= ch / 2; break;
    case MR_DATUM: ox -= cw; oy -= ch / 2; break;
    case BL_DATUM: oy -= ch; break;
    case BC_DATUM: ox -= cw / 2; oy -= ch; break;
    case BR_DATUM: ox -= cw; oy -= ch; break;
    default: break;
  }

  if (!transparent) {
    int32_t bx = ox, bw = std::max<int>(cw, pad);
    if (pad > cw) {
      if (datum == TC_DATUM || datum == MC_DATUM || datum == BC_DATUM) bx = x - bw / 2;
      else if (datum == TR_DATUM || datum == MR_DATUM || datum == BR_DATUM) bx = x - bw;
    }
    d.fillRect(bx, oy, bw, ch, bg);
  }

  int32_t cx = ox;
  int32_t ky16 = oy + std::max(0, (ch - 16) / 2);
  int32_t ky24 = oy + std::max(0, (ch - 24) / 2);
  char ascii[64];
  int ai = 0;
  auto flushAscii = [&]() {
    if (ai > 0) {
      ascii[ai] = 0;
      if (transparent) d.setTextColor(fg);
      else d.setTextColor(fg, bg);
      d.setTextDatum(TL_DATUM);
      d.setTextPadding(0);
      cx += d.drawString(ascii, cx, oy, font);
      ai = 0;
    }
  };

  uint16_t rows16[16];
  uint32_t rows24[24];
  const char* p = s;
  while (*p) {
    uint32_t cp = utf8Next(p);
    if (cp >= 32 && cp <= 127) {
      ascii[ai++] = (char)cp;
      if (ai == (int)sizeof(ascii) - 1) flushAscii();
    } else if (isHangul(cp)) {
      flushAscii();
      if (font >= 4) {
        if (krCompose24(cp, rows24)) {
          drawHangul24(d, cx, ky24, rows24, fg);
          cx += 24;
        }
      } else {
        if (krCompose(cp, rows16)) {
          drawHangul16(d, cx, ky16, rows16, fg);
          cx += 16;
        }
      }
    } else if (cp == 0x00B0) {
      flushAscii();
      if (font >= 4) {
        d.drawSmoothCircle(cx + 3, oy + 5, 3, fg, transparent ? fg : bg);
        cx += 9;
      } else {
        d.drawSmoothCircle(cx + 2, oy + 3, 2, fg, transparent ? fg : bg);
        cx += 6;
      }
    } else {
      flushAscii();
    }
  }
  flushAscii();
  return cx - ox;
}
