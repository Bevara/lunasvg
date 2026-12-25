/*
 *  The substitute fonts (see fonts/make_fonts.py).
 *
 *  This file is part of the Bevara filters, LGPL-2.1-or-later; the fonts are
 *  under the SIL Open Font License 1.1 (fonts/LICENSE).
 */
#include "page_fonts.h"

#pragma clang diagnostic ignored "-Wc23-extensions"

static const unsigned char sans[] = {
#embed "fonts/sans.ttf"
};
static const unsigned char sans_bold[] = {
#embed "fonts/sans-bold.ttf"
};
static const unsigned char sans_italic[] = {
#embed "fonts/sans-italic.ttf"
};
static const unsigned char sans_bolditalic[] = {
#embed "fonts/sans-bolditalic.ttf"
};
static const unsigned char serif[] = {
#embed "fonts/serif.ttf"
};
static const unsigned char serif_bold[] = {
#embed "fonts/serif-bold.ttf"
};
static const unsigned char serif_italic[] = {
#embed "fonts/serif-italic.ttf"
};
static const unsigned char serif_bolditalic[] = {
#embed "fonts/serif-bolditalic.ttf"
};
static const unsigned char mono[] = {
#embed "fonts/mono.ttf"
};
static const unsigned char mono_bold[] = {
#embed "fonts/mono-bold.ttf"
};

#define FONT(x) { x, sizeof(x) }

static const struct { const unsigned char *data; unsigned size; } fonts[PAGE_FONT_COUNT] =
{
	FONT(sans), FONT(sans_bold), FONT(sans_italic), FONT(sans_bolditalic),
	FONT(serif), FONT(serif_bold), FONT(serif_italic), FONT(serif_bolditalic),
	/* no italics: text in a typewriter font is rare here */
	FONT(mono), FONT(mono_bold), FONT(mono), FONT(mono_bold)
};

const unsigned char *page_font_data(int index, unsigned *size)
{
	if (index < 0 || index >= PAGE_FONT_COUNT)
		index = PAGE_FONT_SANS;
	*size = fonts[index].size;
	return fonts[index].data;
}
