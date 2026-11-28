// Text on the P10 frame buffer.
// 5x7 font (space - : . 0-9 A-Z, lowercase folded to uppercase), same glyphs
// as the C3 token-display firmware (huidu-protocol-core/font5x7.h).
// scale 1 = 5x7 (6 px per char), scale 2 = 10x14 (11 px per char: 3 digits fill one tile).
#ifndef FONT_H
#define FONT_H

int font_width(const char *s, int scale);               // pixels, no trailing gap
int font_text(int x, int y, const char *s, int scale);  // draws, returns x after the text
void font_center(int y, const char *s, int scale);      // centred on the full width

// Separate horizontal / vertical scale, e.g. sx=1 sy=2 = tall 5x14 (fits "A045" on one tile).
int font_width_xy(const char *s, int sx);
int font_text_xy(int x, int y, const char *s, int sx, int sy);

#endif
