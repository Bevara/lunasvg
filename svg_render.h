/*
 *  An SVG drawing as a picture, by lunasvg: what the filter asks of the
 *  library, free of GPAC's types so that it also builds natively.
 *
 *  This file is part of the Bevara filters, LGPL-2.1-or-later.
 */
#ifndef SVG_RENDER_H
#define SVG_RENDER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
	SVG_OK = 0,
	SVG_NO_MEMORY,
	SVG_DAMAGED
} SVGStatus;

typedef struct
{
	unsigned char *rgb;  /* width * height * 3 bytes, to free() */
	int width, height;
	float own_width, own_height;  /* what the document asks for, in pixels */
} SVGPicture;

/* data: SVG, or SVG compressed with gzip */
SVGStatus svg_render(const unsigned char *data, size_t size, SVGPicture *out);

#ifdef __cplusplus
}
#endif
#endif
