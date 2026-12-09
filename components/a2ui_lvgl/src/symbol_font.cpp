// Copyright 2026 The a2ui-lvgl Authors
// SPDX-License-Identifier: Apache-2.0
//
// Built-in vector fallback font for common Unicode symbols missing from LVGL's
// Montserrat fonts (arrows, stars, weather, dashes, curly quotes, middle dot,
// math operators, checkmarks). Glyphs are stored as compact 24 x 24 SVG paths
// and rasterized on demand with render_svg_path() at the primary font's
// ascender height, so one tiny table works at every font size with zero
// persistent glyph cache in RAM.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#include "a2ui_lvgl/theme.h"
#include "catalog/basic/svg_path.h"

namespace a2ui_lvgl {

namespace {

struct SymbolGlyph {
  uint32_t codepoint;
  uint8_t box_24;  // Bounding width in 24ths of the glyph's square size (1..24).
  uint8_t adv_24;  // Advance width in 24ths of the glyph's square size.
  const char* path;
};

// Sorted by codepoint for binary search. Paths live in a 24 x 24 box whose
// baseline sits near y = 22 and whose cap center sits near y = 13.5, so
// full-height symbols align with Montserrat's uppercase letters.
constexpr SymbolGlyph kGlyphs[] = {
    // U+00B1 ± PLUS-MINUS SIGN
    {0x00B1, 18, 20, "M3 10h12v2.2H3z M7.9 5h2.2v12.2H7.9z M3 19.4h12v2.2H3z"},
    // U+00B7 · MIDDLE DOT
    {0x00B7, 10, 10, "M5 11.2a2.3 2.3 0 1 1 0 4.6a2.3 2.3 0 1 1 0-4.6z"},
    // U+00D7 × MULTIPLICATION SIGN
    {0x00D7, 18, 20, "M4.5 7.4L15.1 18L13.5 19.6L2.9 9z M13.5 7.4L15.1 9L4.5 19.6L2.9 18z"},
    // U+00F7 ÷ DIVISION SIGN
    {0x00F7, 18, 20,
     "M3 12.4h12v2.2H3z M9 6.2a2 2 0 1 1 0 4a2 2 0 1 1 0-4z M9 16.8a2 2 0 1 1 0 4a2 2 0 1 1 0-4z"},
    // U+2013 – EN DASH
    {0x2013, 16, 18, "M1 12.5h14v2.2H1z"},
    // U+2014 — EM DASH
    {0x2014, 24, 24, "M0 12.5h24v2.2H0z"},
    // U+2018 ‘ LEFT SINGLE QUOTATION MARK
    {0x2018, 9, 10,
     "M6.5 5.2C3.6 6.2 2 8.4 2 11.2c0 1.4 1 2.4 2.4 2.4c1.3 0 2.3-1 2.3-2.2c0-1.1-.8-1.9-1.9-2c.3-1.2 1.1-2.2 2.4-2.8z"},
    // U+2019 ’ RIGHT SINGLE QUOTATION MARK
    {0x2019, 9, 10,
     "M2.5 13.6C5.4 12.6 7 10.4 7 7.6c0-1.4-1-2.4-2.4-2.4c-1.3 0-2.3 1-2.3 2.2c0 1.1.8 1.9 1.9 2c-.3 1.2-1.1 2.2-2.4 2.8z"},
    // U+201C “ LEFT DOUBLE QUOTATION MARK
    {0x201C, 16, 16,
     "M6 5.2C3.1 6.2 1.5 8.4 1.5 11.2c0 1.4 1 2.4 2.4 2.4c1.3 0 2.3-1 2.3-2.2c0-1.1-.8-1.9-1.9-2c.3-1.2 1.1-2.2 2.4-2.8z"
     " M13 5.2C10.1 6.2 8.5 8.4 8.5 11.2c0 1.4 1 2.4 2.4 2.4c1.3 0 2.3-1 2.3-2.2c0-1.1-.8-1.9-1.9-2c.3-1.2 1.1-2.2 2.4-2.8z"},
    // U+201D ” RIGHT DOUBLE QUOTATION MARK
    {0x201D, 16, 16,
     "M2.5 13.6C5.4 12.6 7 10.4 7 7.6c0-1.4-1-2.4-2.4-2.4c-1.3 0-2.3 1-2.3 2.2c0 1.1.8 1.9 1.9 2c-.3 1.2-1.1 2.2-2.4 2.8z"
     " M9.5 13.6C12.4 12.6 14 10.4 14 7.6c0-1.4-1-2.4-2.4-2.4c-1.3 0-2.3 1-2.3 2.2c0 1.1.8 1.9 1.9 2c-.3 1.2-1.1 2.2-2.4 2.8z"},
    // U+2026 … HORIZONTAL ELLIPSIS
    {0x2026, 22, 24,
     "M4 18a1.9 1.9 0 1 1 0 3.8a1.9 1.9 0 1 1 0-3.8z"
     " M11 18a1.9 1.9 0 1 1 0 3.8a1.9 1.9 0 1 1 0-3.8z"
     " M18 18a1.9 1.9 0 1 1 0 3.8a1.9 1.9 0 1 1 0-3.8z"},
    // U+2190 ← LEFTWARDS ARROW
    {0x2190, 24, 26, "M2 13.5L9.2 6.8L10.9 8.5L6.8 12.3H22v2.4H6.8l4.1 3.8l-1.7 1.7z"},
    // U+2191 ↑ UPWARDS ARROW
    {0x2191, 20, 22, "M10 4L16.5 10.8L14.8 12.4L11.2 8.6V22H8.8V8.6L5.2 12.4L3.5 10.8z"},
    // U+2192 → RIGHTWARDS ARROW
    {0x2192, 24, 26, "M22 13.5L14.8 6.8L13.1 8.5L17.2 12.3H2v2.4h15.2l-4.1 3.8l1.7 1.7z"},
    // U+2193 ↓ DOWNWARDS ARROW
    {0x2193, 20, 22, "M10 22L16.5 15.2L14.8 13.6L11.2 17.4V4H8.8v13.4L5.2 13.6L3.5 15.2z"},
    // U+2194 ↔ LEFT RIGHT ARROW
    {0x2194, 24, 26,
     "M1 13.5L7.2 7.6L8.8 9.2L5.6 12.3H18.4L15.2 9.2L16.8 7.6L23 13.5L16.8 19.4L15.2 17.8L18.4 14.7H5.6L8.8 17.8L7.2 19.4z"},
    // U+2212 − MINUS SIGN
    {0x2212, 16, 18, "M2 12.4h12v2.2H2z"},
    // U+2600 ☀ BLACK SUN WITH RAYS
    {0x2600, 24, 26,
     "M12 8.2a4.8 4.8 0 1 1 0 9.6a4.8 4.8 0 1 1 0-9.6z"
     " M10.9 2.5h2.2v3.7h-2.2z M10.9 19.8h2.2v3.7h-2.2z"
     " M1.5 11.9h3.7v2.2H1.5z M18.8 11.9h3.7v2.2h-3.7z"
     " M4.4 6.5L6 4.9l2.6 2.6L7 9.1z M15.4 17.5L17 15.9l2.6 2.6L18 20.1z"
     " M18 4.9l1.6 1.6L17 9.1L15.4 7.5z M7 15.9l1.6 1.6L6 20.1L4.4 18.5z"},
    // U+2601 ☁ CLOUD
    {0x2601, 24, 26,
     "M6.8 20.5h11.2a4 4 0 0 0 .4-8a5.6 5.6 0 0 0-10.7-1.6a4.6 4.6 0 0 0-.9 9.6z"},
    // U+2605 ★ BLACK STAR
    {0x2605, 24, 26,
     "M12 3.4L14.9 9.6L21.7 10.5L16.7 15.2L18 22L12 18.7L6 22L7.3 15.2L2.3 10.5L9.1 9.6z"},
    // U+2606 ☆ WHITE STAR (outer CW, inner CCW for nonzero hole)
    {0x2606, 24, 26,
     "M12 3.4L14.9 9.6L21.7 10.5L16.7 15.2L18 22L12 18.7L6 22L7.3 15.2L2.3 10.5L9.1 9.6z"
     " M12 8L10.3 11.5L6.5 12L9.3 14.7L8.6 18.5L12 16.6L15.4 18.5L14.7 14.7L17.5 12L13.7 11.5z"},
    // U+26A0 ⚠ WARNING SIGN (triangle CW, exclamation cutouts CCW)
    {0x26A0, 24, 26,
     "M12 3.5L22.5 21.5H1.5z"
     " M10.9 9.5V15.3H13.1V9.5z"
     " M10.9 17V19.3H13.1V17z"},
    // U+26A1 ⚡ HIGH VOLTAGE SIGN
    {0x26A1, 22, 24, "M13.5 3L5 14.5h6L9.5 23L19 11.5h-6z"},
    // U+26C5 ⛅ SUN BEHIND CLOUD (sun upper-right with rays + cloud lower-left)
    {0x26C5, 24, 26,
     "M15.8 6.4a3.6 3.6 0 1 1 0 7.2a3.6 3.6 0 1 1 0-7.2z"
     " M14.9 2.2h1.8v2.6h-1.8z M20.8 9.1h2.6v1.8h-2.6z"
     " M19.7 4.4l1.3 1.3l-1.9 1.9l-1.3-1.3z M10.6 5.7l1.3-1.3l1.9 1.9l-1.3 1.3z"
     " M5.6 21.2h10.8a3.6 3.6 0 0 0 .3-7.2a4.8 4.8 0 0 0-9.2-1.2a4 4 0 0 0-1.9 8.4z"},
    // U+2713 ✓ CHECK MARK
    {0x2713, 22, 24, "M3 14.2L5 12.2L9 16.2L17.6 6.4L19.6 8.2L9.1 20z"},
    // U+2714 ✔ HEAVY CHECK MARK
    {0x2714, 22, 24, "M2.5 14.2L5 11.7L9 15.7L17.4 6L20 8.3L9.1 20.5z"},
    // U+2715 ✕ MULTIPLICATION X
    {0x2715, 20, 22, "M4.5 6.4L17.1 19L15.5 20.6L2.9 8z M15.5 6.4L17.1 8L4.5 20.6L2.9 19z"},
    // U+2716 ✖ HEAVY MULTIPLICATION X
    {0x2716, 20, 22, "M4.8 5.8L17.6 18.6L15.2 21L2.4 8.2z M15.2 5.8L17.6 8.2L4.8 21L2.4 18.6z"},
    // U+2744 ❄ SNOWFLAKE
    {0x2744, 24, 26,
     "M10.9 3h2.2v20h-2.2z"
     " M2.8 8.9L3.9 7L21.2 17L20.1 18.9z"
     " M20.1 7L21.2 8.9L3.9 18.9L2.8 17z"
     " M12 10.4a2.6 2.6 0 1 1 0 5.2a2.6 2.6 0 1 1 0-5.2z"},
};

constexpr size_t kGlyphCount = sizeof(kGlyphs) / sizeof(kGlyphs[0]);

int find_glyph(uint32_t codepoint) {
  size_t lo = 0;
  size_t hi = kGlyphCount;
  while (lo < hi) {
    const size_t mid = lo + (hi - lo) / 2;
    if (kGlyphs[mid].codepoint < codepoint) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return (lo < kGlyphCount && kGlyphs[lo].codepoint == codepoint) ? static_cast<int>(lo) : -1;
}

bool symbol_get_glyph_dsc(const lv_font_t* font, lv_font_glyph_dsc_t* dsc_out, uint32_t letter,
                          uint32_t /*letter_next*/) {
  if (!font || !dsc_out) return false;
  // Variation selectors (U+FE0E text, U+FE0F emoji) are invisible by definition.
  if (letter == 0xFE0E || letter == 0xFE0F) {
    dsc_out->adv_w = 0;
    dsc_out->box_w = 0;
    dsc_out->box_h = 0;
    dsc_out->ofs_x = 0;
    dsc_out->ofs_y = 0;
    dsc_out->format = LV_FONT_GLYPH_FORMAT_NONE;
    dsc_out->is_placeholder = 0;
    return true;
  }
  const int idx = find_glyph(letter);
  if (idx < 0) return false;

  const SymbolGlyph& g = kGlyphs[idx];
  int32_t em = font->line_height - font->base_line;
  if (em < 8) em = 8;
  if (em > 96) em = 96;

  int32_t box_w = (em * g.box_24 + 23) / 24;
  if (box_w < 1) box_w = 1;
  if (box_w > em) box_w = em;
  int32_t adv_w = (em * g.adv_24 + 12) / 24;
  if (adv_w < box_w) adv_w = box_w;

  dsc_out->gid.index = static_cast<uint32_t>(idx);
  dsc_out->format = LV_FONT_GLYPH_FORMAT_A8;
  dsc_out->adv_w = static_cast<uint16_t>(adv_w);
  dsc_out->box_w = static_cast<uint16_t>(box_w);
  dsc_out->box_h = static_cast<uint16_t>(em);
  dsc_out->ofs_x = static_cast<int16_t>((adv_w - box_w) / 2);
  dsc_out->ofs_y = 0;
  dsc_out->stride = 0;
  dsc_out->is_placeholder = 0;
  return true;
}

const void* symbol_get_glyph_bitmap(lv_font_glyph_dsc_t* g_dsc, lv_draw_buf_t* draw_buf) {
  if (!g_dsc || !draw_buf || g_dsc->gid.index >= kGlyphCount) return nullptr;
  const int size = static_cast<int>(g_dsc->box_h);
  if (size <= 0 || g_dsc->box_w == 0) return nullptr;

  std::vector<uint8_t> mask;
  if (!basic::render_svg_path(kGlyphs[g_dsc->gid.index].path, size, &mask)) return nullptr;

  const uint32_t stride = draw_buf->header.stride;
  const uint32_t copy_w = g_dsc->box_w < static_cast<uint32_t>(size) ? g_dsc->box_w : static_cast<uint32_t>(size);
  for (int y = 0; y < size; ++y) {
    uint8_t* dst = draw_buf->data + static_cast<size_t>(y) * stride;
    std::memcpy(dst, mask.data() + static_cast<size_t>(y) * size, copy_w);
    if (copy_w < stride) std::memset(dst + copy_w, 0, stride - copy_w);
  }
  lv_draw_buf_flush_cache(draw_buf, nullptr);
  return draw_buf;
}

lv_font_t make_symbol_font() {
  lv_font_t f{};
  f.get_glyph_dsc = symbol_get_glyph_dsc;
  f.get_glyph_bitmap = symbol_get_glyph_bitmap;
  f.line_height = 16;
  f.base_line = 3;
  f.subpx = LV_FONT_SUBPX_NONE;
  f.kerning = LV_FONT_KERNING_NONE;
  f.static_bitmap = 0;
  return f;
}

}  // namespace

const lv_font_t* symbol_fallback_font() {
  static const lv_font_t kFont = make_symbol_font();
  return &kFont;
}

}  // namespace a2ui_lvgl
