#include <stdint.h>
#include <stdio.h>
#include <font.h>
// -----------------------------------
//  Font Awesome 7 Free
// -----------------------------------
// font_converter.py FontAwesome7Free-Solid-900.otf --height 12 --add-range 0xf0ad,0xf129,0xf013 --bpp 4
// Copyright (c) Font Awesome
// The web's most popular icon set and toolkit.

static const uint8_t glyphs_font_awesome_7_free[209] = {
  0,  0,  4,221, 64,  0,  0,  0,  0,  9,255,144,  0,  0,  1,149, 78,255,228, 89, 16,  9,255,255,
255,255,255,160, 13,255,255,187,255,255,208,  2,223,247,  0,127,253, 32,  0,127,242,  0, 47,247,
  0,  2,223,247,  0,127,253, 32, 13,255,255,187,255,255,208,  9,255,255,255,255,255,160,  1,150,
 78,255,228, 89, 16,  0,  0,  9,255,144,  0,  0,  0,  0,  4,221, 64,  0,  0,  0,  0,  0,  2,102,
 16,  0,  0,  0,  7,255,243,  0,  0,  0,  4,255,244,  0, 16,  0,  0,159,246,  0,185,  0,  0, 11,
255, 80,191,160,  0,  0,191,255,255,247,  0,  0,175,255,255,253,  0,  0,175,255,254,234, 16,  0,
175,255,227,  0,  0,  0,175,255,227,  0,  0,  0, 63,255,227,  0,  0,  0,  3,255,227,  0,  0,  0,
  0,  6,146,  0,  0,  0,  0,  0,  2, 80,  0,207, 64,  5,160,  0,  0,  0,156,144,  9,239,  0,  8,
240,  0,143,  0,  8,240,  0,143,  0,  8,240, 13,255,245, 88,135, 16
};

// GLYPH DESCRIPTION
static const glyph_description_t glyph_dsc_font_awesome_7_free[3] = {
    {.width = 14, .height = 13, .lsb = -1, .tsb = 11, .advance = 12, .start_index =  0, },  // U+F013 ''
    {.width = 13, .height = 13, .lsb =  0, .tsb = 11, .advance = 14, .start_index = 91, },  // U+F0AD ''
    {.width =  5, .height = 13, .lsb =  0, .tsb = 11, .advance =  5, .start_index = 176, },  // U+F129 ''
};

static const uint32_t code_points_font_awesome_7_free[2] = {
 61613, 61737
};

const font_header_t f_font_awesome_7_free = {
    .magic = 0x005A54BE,
    .n_glyphs = 3,
    .map_start = 61459,
    .map_n = 1,
    .map_table = code_points_font_awesome_7_free,
    .glyph_description_table = glyph_dsc_font_awesome_7_free,
    .glyph_data_table = glyphs_font_awesome_7_free,
    .linespace = 12,
    .flags = FLAG_PIX_FORMAT_B,
    .name = "Font Awesome 7 Free"
};
