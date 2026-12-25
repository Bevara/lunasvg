/*
 *  The substitute fonts (see fonts/make_fonts.py).
 *
 *  This file is part of the Bevara filters, LGPL-2.1-or-later; the fonts are
 *  under the SIL Open Font License 1.1 (fonts/LICENSE).
 */
#ifndef PAGE_FONTS_H
#define PAGE_FONTS_H

#ifdef __cplusplus
extern "C" {
#endif

/* each family's four styles follow one another: regular, bold, italic, both */
enum { PAGE_FONT_SANS = 0, PAGE_FONT_SERIF = 4, PAGE_FONT_MONO = 8, PAGE_FONT_COUNT = 12 };

const unsigned char *page_font_data(int index, unsigned *size);

#ifdef __cplusplus
}
#endif
#endif
