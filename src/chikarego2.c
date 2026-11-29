#include <stdint.h>
#include <stdio.h>
#include <font.h>
// -----------------------------------
//  ChiKareGo2
// -----------------------------------
// font_converter.py ChiKareGo2.ttf --add-ascii --height 16 --bpp 1
// GilesBooth

static const uint8_t glyphs_chikarego2[560] = {
255,243,192,153,144, 18, 18,127, 36, 36,254, 72, 72, 35,171,206, 56,231,171,136,110, 73, 37, 12,
128,128, 64, 76, 41, 36,145,128,120,204,205, 97,206,204,204,204,120,224, 43,109,182,200,128,137,
182,219,106,  0, 37, 93, 82,  0, 33, 62, 66,  0,246,248,240,  8, 68, 34, 17,  8,132,  0,123, 60,
243,207, 60,243,120,125,182,219, 96,122, 48,195, 24,198, 48,252,252, 99, 30, 12, 48,227,120, 12,
 56,178,104,223,195,  6, 12,255, 12, 62, 12, 48,227,120, 57,140, 62,207, 60,243,120,252, 48,195,
 24,195, 12, 48,123, 60,222,207, 60,243,120,123, 60,243,205,240,198,112,243,192,243,216, 25,153,
134, 24, 96,252, 15,192,195, 12, 51, 51,  0,122, 48,198, 48,192, 12, 48, 62, 32,167, 52,154,108,
217,  0,124,123, 60,243,255, 60,243,204,251, 60,243,251, 60,243,248,123, 28, 48,195, 12, 49,120,
251, 60,243,207, 60,243,248,255, 12, 48,251, 12, 48,252,255, 12, 48,251, 12, 48,192,123, 28, 48,
223, 60,243,120,207, 60,243,255, 60,243,204,255,255,192, 12, 48,195, 15, 60,243,120,199,155,103,
142, 30, 54,102,198,198, 49,140, 99, 24,248,128,240,126, 63,223,190,231, 56,142,  3,128,192,129,
193,225,177,153,141,135,131,129,123, 60,243,207, 60,243,120,251, 60,243,251, 12, 48,192,123, 60,
243,207, 60,243,120, 48,251, 60,243,251, 60,243,204,118,113,199, 28,115,112,252,195, 12, 48,195,
 12, 48,207, 60,243,207, 60,243,120,207, 60,243,207, 60,242,248,204,243, 60,207, 51,204,243, 60,
207, 50,255,  0,207, 60,243,123, 60,243,204,207, 60,243,120,195, 12, 48,252, 48,198, 49,140, 48,
252,251,109,182,219,128,132, 16,130, 16, 66,  8, 64,237,182,219,111,128, 34,162,255,136,128,122,
 55,243,207, 55,192,195, 15,179,207, 60,243,248,118,113,140,101,192, 12, 55,243,207, 60,243,124,
123, 60,255,195, 23,128, 59, 60,198, 49,140, 96,127, 60,243,207, 55,195,141,224,195, 15,179,207,
 60,243,204,207,255,192, 24,  6, 49,140, 99, 28,220,195, 12,246,243, 15, 54,204,255,255,192,251,
179, 60,207, 51,204,243, 60,204,251, 60,243,207, 60,192,123, 60,243,207, 55,128,251, 60,243,207,
 63,176,192,127, 60,243,207, 55,195, 12,223,241,140, 99,  0,118,120,227,205,192,102,246,102,102,
 48,207, 60,243,207, 55,192,207, 60,243,207, 47,  0,204,243, 60,207, 51,204,243, 47,240,207, 60,
204,207, 60,192,207, 60,243,207, 55,195,141,224,252, 33,  8, 67, 15,192, 41, 37, 18, 72,128,255,
224,137, 36, 82, 74,  0,102, 96
};

// GLYPH DESCRIPTION
static const glyph_description_t glyph_dsc_chikarego2[95] = {
    {.width =  0, .height =  0, .lsb =  0, .tsb =  0, .advance =  5, .start_index =  0, },  // U+0020 ' '
    {.width =  2, .height =  9, .lsb =  0, .tsb =  9, .advance =  4, .start_index =  0, },  // U+0021 '!'
    {.width =  4, .height =  3, .lsb =  0, .tsb =  9, .advance =  6, .start_index =  3, },  // U+0022 '"'
    {.width =  8, .height =  8, .lsb =  0, .tsb = 10, .advance = 10, .start_index =  5, },  // U+0023 '#'
    {.width =  5, .height = 11, .lsb =  0, .tsb = 10, .advance =  7, .start_index = 13, },  // U+0024 '$'
    {.width =  9, .height = 10, .lsb =  0, .tsb = 10, .advance = 11, .start_index = 20, },  // U+0025 '%'
    {.width =  8, .height =  9, .lsb =  0, .tsb =  9, .advance = 10, .start_index = 32, },  // U+0026 '&'
    {.width =  1, .height =  3, .lsb =  0, .tsb =  9, .advance =  3, .start_index = 41, },  // U+0027 '''
    {.width =  3, .height = 11, .lsb =  0, .tsb = 10, .advance =  5, .start_index = 42, },  // U+0028 '('
    {.width =  3, .height = 11, .lsb =  0, .tsb = 10, .advance =  5, .start_index = 47, },  // U+0029 ')'
    {.width =  5, .height =  5, .lsb =  0, .tsb =  9, .advance =  7, .start_index = 52, },  // U+002A '*'
    {.width =  5, .height =  5, .lsb =  0, .tsb =  7, .advance =  7, .start_index = 56, },  // U+002B '+'
    {.width =  2, .height =  4, .lsb =  0, .tsb =  2, .advance =  4, .start_index = 60, },  // U+002C ','
    {.width =  5, .height =  1, .lsb =  0, .tsb =  5, .advance =  7, .start_index = 61, },  // U+002D '-'
    {.width =  2, .height =  2, .lsb =  0, .tsb =  2, .advance =  4, .start_index = 62, },  // U+002E '.'
    {.width =  5, .height = 10, .lsb =  0, .tsb = 10, .advance =  7, .start_index = 63, },  // U+002F '/'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 70, },  // U+0030 '0'
    {.width =  3, .height =  9, .lsb =  0, .tsb =  9, .advance =  5, .start_index = 77, },  // U+0031 '1'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 81, },  // U+0032 '2'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 88, },  // U+0033 '3'
    {.width =  7, .height =  9, .lsb =  0, .tsb =  9, .advance =  9, .start_index = 95, },  // U+0034 '4'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 103, },  // U+0035 '5'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 110, },  // U+0036 '6'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 117, },  // U+0037 '7'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 124, },  // U+0038 '8'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 131, },  // U+0039 '9'
    {.width =  2, .height =  5, .lsb =  0, .tsb =  5, .advance =  4, .start_index = 138, },  // U+003A ':'
    {.width =  2, .height =  7, .lsb =  0, .tsb =  5, .advance =  4, .start_index = 140, },  // U+003B ';'
    {.width =  5, .height =  7, .lsb =  0, .tsb =  8, .advance =  7, .start_index = 142, },  // U+003C '<'
    {.width =  6, .height =  3, .lsb =  0, .tsb =  6, .advance =  8, .start_index = 147, },  // U+003D '='
    {.width =  5, .height =  7, .lsb =  0, .tsb =  8, .advance =  7, .start_index = 150, },  // U+003E '>'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 155, },  // U+003F '?'
    {.width =  9, .height =  8, .lsb =  0, .tsb =  8, .advance = 11, .start_index = 162, },  // U+0040 '@'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 171, },  // U+0041 'A'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 178, },  // U+0042 'B'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 185, },  // U+0043 'C'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 192, },  // U+0044 'D'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 199, },  // U+0045 'E'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 206, },  // U+0046 'F'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 213, },  // U+0047 'G'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 220, },  // U+0048 'H'
    {.width =  2, .height =  9, .lsb =  0, .tsb =  9, .advance =  4, .start_index = 227, },  // U+0049 'I'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 230, },  // U+004A 'J'
    {.width =  7, .height =  9, .lsb =  0, .tsb =  9, .advance =  9, .start_index = 237, },  // U+004B 'K'
    {.width =  5, .height =  9, .lsb =  0, .tsb =  9, .advance =  7, .start_index = 245, },  // U+004C 'L'
    {.width = 10, .height =  9, .lsb =  0, .tsb =  9, .advance = 12, .start_index = 251, },  // U+004D 'M'
    {.width =  8, .height =  9, .lsb =  0, .tsb =  9, .advance = 10, .start_index = 263, },  // U+004E 'N'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 272, },  // U+004F 'O'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 279, },  // U+0050 'P'
    {.width =  6, .height = 10, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 286, },  // U+0051 'Q'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 294, },  // U+0052 'R'
    {.width =  5, .height =  9, .lsb =  0, .tsb =  9, .advance =  7, .start_index = 301, },  // U+0053 'S'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 307, },  // U+0054 'T'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 314, },  // U+0055 'U'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 321, },  // U+0056 'V'
    {.width = 10, .height =  9, .lsb =  0, .tsb =  9, .advance = 12, .start_index = 328, },  // U+0057 'W'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 340, },  // U+0058 'X'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 347, },  // U+0059 'Y'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 354, },  // U+005A 'Z'
    {.width =  3, .height = 11, .lsb =  0, .tsb = 10, .advance =  5, .start_index = 361, },  // U+005B '['
    {.width =  5, .height = 10, .lsb =  0, .tsb = 10, .advance =  7, .start_index = 366, },  // U+005C '\'
    {.width =  3, .height = 11, .lsb =  0, .tsb = 10, .advance =  5, .start_index = 373, },  // U+005D ']'
    {.width =  5, .height =  3, .lsb =  0, .tsb = 10, .advance =  7, .start_index = 378, },  // U+005E '^'
    {.width =  8, .height =  1, .lsb =  0, .tsb =  1, .advance = 10, .start_index = 380, },  // U+005F '_'
    {.width =  3, .height =  3, .lsb =  0, .tsb =  9, .advance =  5, .start_index = 381, },  // U+0060 '`'
    {.width =  6, .height =  7, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 383, },  // U+0061 'a'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 389, },  // U+0062 'b'
    {.width =  5, .height =  7, .lsb =  0, .tsb =  7, .advance =  7, .start_index = 396, },  // U+0063 'c'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 401, },  // U+0064 'd'
    {.width =  6, .height =  7, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 408, },  // U+0065 'e'
    {.width =  5, .height =  9, .lsb =  0, .tsb =  9, .advance =  7, .start_index = 414, },  // U+0066 'f'
    {.width =  6, .height = 10, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 420, },  // U+0067 'g'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 428, },  // U+0068 'h'
    {.width =  2, .height =  9, .lsb =  0, .tsb =  9, .advance =  4, .start_index = 435, },  // U+0069 'i'
    {.width =  5, .height = 11, .lsb =  0, .tsb =  9, .advance =  7, .start_index = 438, },  // U+006A 'j'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  9, .advance =  8, .start_index = 445, },  // U+006B 'k'
    {.width =  2, .height =  9, .lsb =  0, .tsb =  9, .advance =  4, .start_index = 452, },  // U+006C 'l'
    {.width = 10, .height =  7, .lsb =  0, .tsb =  7, .advance = 12, .start_index = 455, },  // U+006D 'm'
    {.width =  6, .height =  7, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 464, },  // U+006E 'n'
    {.width =  6, .height =  7, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 470, },  // U+006F 'o'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 476, },  // U+0070 'p'
    {.width =  6, .height =  9, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 483, },  // U+0071 'q'
    {.width =  5, .height =  7, .lsb =  0, .tsb =  7, .advance =  7, .start_index = 490, },  // U+0072 'r'
    {.width =  5, .height =  7, .lsb =  0, .tsb =  7, .advance =  7, .start_index = 495, },  // U+0073 's'
    {.width =  4, .height =  9, .lsb =  0, .tsb =  9, .advance =  6, .start_index = 500, },  // U+0074 't'
    {.width =  6, .height =  7, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 505, },  // U+0075 'u'
    {.width =  6, .height =  7, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 511, },  // U+0076 'v'
    {.width = 10, .height =  7, .lsb =  0, .tsb =  7, .advance = 12, .start_index = 517, },  // U+0077 'w'
    {.width =  6, .height =  7, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 526, },  // U+0078 'x'
    {.width =  6, .height = 10, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 532, },  // U+0079 'y'
    {.width =  6, .height =  7, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 540, },  // U+007A 'z'
    {.width =  3, .height = 11, .lsb =  0, .tsb = 10, .advance =  5, .start_index = 546, },  // U+007B '{'
    {.width =  1, .height = 11, .lsb =  0, .tsb = 10, .advance =  3, .start_index = 551, },  // U+007C '|'
    {.width =  3, .height = 11, .lsb =  0, .tsb = 10, .advance =  5, .start_index = 553, },  // U+007D '}'
    {.width =  6, .height =  2, .lsb =  0, .tsb =  7, .advance =  8, .start_index = 558, },  // U+007E '~'
};

const font_header_t f_chikarego2 = {
    .magic = 0x005A54BE,
    .n_glyphs = 95,
    .map_start = 32,
    .map_n = 95,
    .map_table = NULL,
    .glyph_description_table = glyph_dsc_chikarego2,
    .glyph_data_table = glyphs_chikarego2,
    .linespace = 16,
    .flags = 0,
    .name = "ChiKareGo2"
};
