/*
 *  An SVG drawing as a picture, by lunasvg, on white.
 *
 *  This file is part of the Bevara filters, LGPL-2.1-or-later.
 */
#include "svg_render.h"
#include "page_fonts.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <string_view>

#include <lunasvg.h>
#include <plutovg.h>
#include <zlib.h>

namespace
{
/* A drawing has no size of its own but the one it asks for, often that of an
 * icon: smaller ones are drawn larger, so that they are worth keeping. */
const double LEAST_SIDE = 1024;
const double MOST_SIDE = 16000;
const double MOST_PIXELS = 48.0 * 1024 * 1024;
/* a text that grows past this when decompressed is not a drawing */
const size_t MOST_TEXT = 128 * 1024 * 1024;
/* lunasvg goes through the elements recursively, on a small stack */
const int MOST_DEPTH = 256;

bool gunzip(const unsigned char *data, size_t size, std::string &text)
{
	static unsigned char part[65536];
	z_stream z;
	int status = Z_OK;
	std::memset(&z, 0, sizeof(z));
	if (inflateInit2(&z, 15 + 32) != Z_OK)
		return false;
	z.next_in = const_cast<unsigned char *>(data);
	z.avail_in = static_cast<uInt>(size);
	while (status == Z_OK && text.size() <= MOST_TEXT)
	{
		z.next_out = part;
		z.avail_out = sizeof(part);
		status = inflate(&z, Z_NO_FLUSH);
		text.append(reinterpret_cast<char *>(part), sizeof(part) - z.avail_out);
	}
	inflateEnd(&z);
	return status == Z_STREAM_END;
}

/* UTF-16, that XML allows and lunasvg does not read. */
void from_utf16(std::string &text)
{
	const unsigned char *s = reinterpret_cast<const unsigned char *>(text.data());
	const size_t n = text.size();
	std::string out;
	size_t i;
	int big;
	if (n < 4 || !((s[0] == 0xFE && s[1] == 0xFF) || (s[0] == 0xFF && s[1] == 0xFE)))
		return;
	big = s[0] == 0xFE;
	for (i = 2; i + 1 < n; i += 2)
	{
		unsigned c = big ? s[i] << 8 | s[i + 1] : s[i + 1] << 8 | s[i];
		if (c >= 0xD800 && c < 0xDC00 && i + 3 < n)
		{
			const unsigned d = big ? s[i + 2] << 8 | s[i + 3] : s[i + 3] << 8 | s[i + 2];
			c = 0x10000 + ((c - 0xD800) << 10) + ((d - 0xDC00) & 0x3FF);
			i += 2;
		}
		if (c < 0x80)
			out += static_cast<char>(c);
		else if (c < 0x800)
		{
			out += static_cast<char>(0xC0 | c >> 6);
			out += static_cast<char>(0x80 | (c & 63));
		}
		else if (c < 0x10000)
		{
			out += static_cast<char>(0xE0 | c >> 12);
			out += static_cast<char>(0x80 | (c >> 6 & 63));
			out += static_cast<char>(0x80 | (c & 63));
		}
		else
		{
			out += static_cast<char>(0xF0 | c >> 18);
			out += static_cast<char>(0x80 | (c >> 12 & 63));
			out += static_cast<char>(0x80 | (c >> 6 & 63));
			out += static_cast<char>(0x80 | (c & 63));
		}
	}
	text.swap(out);
}

/* The entities a document defines in its DOCTYPE, that lunasvg does not know:
 * their references are replaced before it reads the text. */
class Entities
{
public:
	explicit Entities(std::string_view s)
	{
		size_t i = s.find("<!DOCTYPE"), end;
		if (i == std::string_view::npos)
			return;
		end = s.find_first_of("[>", i);
		if (end == std::string_view::npos || s[end] != '[')
			return;
		i = end;
		while (i < s.size() && s[i] != ']')
			if (s.compare(i, 4, "<!--") == 0)
				i = after(s, i, "-->");
			else if (s.compare(i, 8, "<!ENTITY") == 0)
				i = entity(s, i + 8);
			else
				i++;
		m_end = i < s.size() ? i : 0;
	}
	bool any() const { return m_end && !m_all.empty(); }
	/* false when the text grows beyond reason */
	bool expand(const std::string &text, std::string &out) const
	{
		out.assign(text, 0, m_end);
		return expand(std::string_view(text).substr(m_end), out, 0);
	}

private:
	static size_t after(std::string_view s, size_t i, const char *end)
	{
		i = s.find(end, i);
		return i == std::string_view::npos ? s.size() : i + std::strlen(end);
	}
	static bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
	size_t entity(std::string_view s, size_t i)
	{
		size_t from, to;
		while (i < s.size() && space(s[i]))
			i++;
		for (from = i; i < s.size() && !space(s[i]) && s[i] != '>'; i++)
			;
		const std::string name(s.substr(from, i - from));
		while (i < s.size() && space(s[i]))
			i++;
		/* one in another file, or a parameter entity, is left out */
		if (i >= s.size() || (s[i] != '"' && s[i] != '\'') || name == "%")
			return after(s, i, ">");
		to = s.find(s[i], i + 1);
		if (to == std::string_view::npos)
			return s.size();
		m_all.emplace(name, s.substr(i + 1, to - i - 1));
		return after(s, to, ">");
	}
	bool expand(std::string_view s, std::string &out, int level) const
	{
		size_t i = 0;
		while (i < s.size())
		{
			const size_t amp = s.find('&', i), semi = amp == std::string_view::npos ? amp : s.find(';', amp);
			if (semi == std::string_view::npos)
			{
				out.append(s.substr(i));
				break;
			}
			const auto e = m_all.find(std::string(s.substr(amp + 1, std::min<size_t>(semi - amp - 1, 256))));
			if (e == m_all.end())
			{
				out.append(s.substr(i, amp + 1 - i));
				i = amp + 1;
				continue;
			}
			out.append(s.substr(i, amp - i));
			if (level >= 8 || out.size() > MOST_TEXT / 4 || !expand(e->second, out, level + 1))
				return false;
			i = semi + 1;
		}
		return out.size() <= MOST_TEXT;
	}
	std::map<std::string, std::string> m_all;
	size_t m_end = 0;
};

/* The background that the style of the root element gives the page, as web
 * browsers paint it: RGBA, white without one. */
unsigned background(const std::string &text)
{
	/* (lunasvg keeps no property that it does not know) */
	const size_t from = text.find("<svg"), to = from == std::string::npos ? from : text.find('>', from);
	std::string style;
	if (to != std::string::npos)
	{
		const std::string tag = text.substr(from, to - from);
		const size_t at = tag.find("style=");
		if (at != std::string::npos && at + 7 < tag.size() && std::isspace(static_cast<unsigned char>(tag[at - 1])))
			style = tag.substr(at + 7, tag.find(tag[at + 6], at + 7) - at - 7);
	}
	plutovg_color_t c;
	size_t i = style.find("background");
	if (i == std::string::npos || (i && std::isalpha(static_cast<unsigned char>(style[i - 1]))) || (i = style.find(':', i)) == std::string::npos)
		return 0xFFFFFFFF;
	for (i++; i < style.size() && style[i] == ' '; i++)
		;
	if (plutovg_color_parse(&c, style.c_str() + i, static_cast<int>(std::min(style.find(';', i), style.size()) - i)) <= 0)
		return 0xFFFFFFFF;
	c.r = c.r * c.a + 1 - c.a;
	c.g = c.g * c.a + 1 - c.a;
	c.b = c.b * c.a + 1 - c.a;
	c.a = 1;
	return plutovg_color_to_rgba32(&c);
}

/* How deep the elements go inside one another. */
int depth(std::string_view s)
{
	int now = 0, most = 0;
	size_t i = 0;
	while ((i = s.find('<', i)) != std::string_view::npos)
	{
		if (s.compare(i, 4, "<!--") == 0)
			i = s.find("-->", i);
		else if (s.compare(i, 9, "<![CDATA[") == 0)
			i = s.find("]]>", i);
		else if (i + 1 < s.size() && s[i + 1] == '/')
		{
			now--;
			i = s.find('>', i);
		}
		else if (i + 1 < s.size() && (s[i + 1] == '?' || s[i + 1] == '!'))
			i++;
		else
		{
			char quote = 0;
			for (i++; i < s.size() && (quote || s[i] != '>'); i++)
				if (quote ? s[i] == quote : s[i] == '"' || s[i] == '\'')
					quote = quote ? 0 : s[i];
			if (i < s.size() && s[i - 1] != '/' && ++now > most)
				most = now;
		}
		if (i == std::string_view::npos)
			break;
	}
	return most;
}

void add_fonts()
{
	static const struct { const char *family; int face; } families[] = {
		{"sans-serif", PAGE_FONT_SANS}, {"serif", PAGE_FONT_SERIF}, {"monospace", PAGE_FONT_MONO},
		/* the names lunasvg gives the other generic families, and none at all */
		{"Arial", PAGE_FONT_SANS}, {"DejaVu Sans", PAGE_FONT_SANS}, {"Comic Sans MS", PAGE_FONT_SANS}, {"Impact", PAGE_FONT_SANS},
		{"Times New Roman", PAGE_FONT_SERIF}, {"DejaVu Serif", PAGE_FONT_SERIF},
		{"Courier New", PAGE_FONT_MONO}, {"DejaVu Sans Mono", PAGE_FONT_MONO},
		/* those often asked for without a generic one after them */
		{"Times", PAGE_FONT_SERIF}, {"Georgia", PAGE_FONT_SERIF}, {"Bitstream Vera Serif", PAGE_FONT_SERIF}, {"Liberation Serif", PAGE_FONT_SERIF},
		{"Garamond", PAGE_FONT_SERIF}, {"Cambria", PAGE_FONT_SERIF}, {"Palatino", PAGE_FONT_SERIF},
		{"Courier", PAGE_FONT_MONO}, {"Consolas", PAGE_FONT_MONO}, {"Menlo", PAGE_FONT_MONO}, {"Monaco", PAGE_FONT_MONO},
		{"Bitstream Vera Sans Mono", PAGE_FONT_MONO}, {"Liberation Mono", PAGE_FONT_MONO}};
	static bool done = false;
	if (done)
		return;
	done = true;
	for (const auto &f : families)
		for (int style = 0; style < 4; style++)
		{
			unsigned size;
			const unsigned char *data = page_font_data(f.face + style, &size);
			lunasvg_add_font_face_from_data(f.family, style & 1, style & 2, data, size, nullptr, nullptr);
		}
}
}

SVGStatus svg_render(const unsigned char *data, size_t size, SVGPicture *out)
{
	std::string text;
	double w, h, scale;
	int x, y;

	std::memset(out, 0, sizeof(*out));
	if (size >= 2 && data[0] == 0x1F && data[1] == 0x8B)
	{
		if (!gunzip(data, size, text))
			return SVG_DAMAGED;
	}
	else
		text.assign(reinterpret_cast<const char *>(data), size);
	from_utf16(text);
	{
		const Entities entities(text);
		std::string whole;
		if (entities.any())
		{
			if (!entities.expand(text, whole))
				return SVG_DAMAGED;
			text.swap(whole);
		}
	}
	if (depth(text) > MOST_DEPTH)
		return SVG_DAMAGED;

	add_fonts();
	const auto document = lunasvg::Document::loadFromData(text);
	if (!document)
		return SVG_DAMAGED;
	/* text without a font is in the serif one, as in web browsers */
	lunasvg::Element root = document->documentElement();
	if (!root.hasAttribute("font-family"))
	{
		root.setAttribute("font-family", "serif");
		document->forceLayout();
	}
	w = document->width();
	h = document->height();
	if (!(w > 0 && h > 0 && w < 1e7 && h < 1e7))
		return SVG_DAMAGED;
	scale = std::fmax(1, LEAST_SIDE / std::fmax(w, h));
	if (w * scale * h * scale > MOST_PIXELS)
		scale = std::sqrt(MOST_PIXELS / (w * h));
	if (std::fmax(w, h) * scale > MOST_SIDE)
		scale = MOST_SIDE / std::fmax(w, h);
	x = static_cast<int>(std::fmax(1, std::floor(w * scale + 0.5)));
	y = static_cast<int>(std::fmax(1, std::floor(h * scale + 0.5)));

	const auto bitmap = document->renderToBitmap(x, y, background(text));
	if (bitmap.isNull())
		return SVG_NO_MEMORY;
	out->rgb = static_cast<unsigned char *>(std::malloc(static_cast<size_t>(x) * y * 3));
	if (!out->rgb)
		return SVG_NO_MEMORY;
	/* on a background without transparency: 32-bit ARGB, whatever the machine */
	for (int j = 0; j < y; j++)
	{
		const unsigned char *from = bitmap.data() + static_cast<size_t>(j) * bitmap.stride();
		unsigned char *to = out->rgb + static_cast<size_t>(j) * x * 3;
		for (int i = 0; i < x; i++, from += 4, to += 3)
		{
			unsigned int p;
			std::memcpy(&p, from, 4);
			to[0] = static_cast<unsigned char>(p >> 16);
			to[1] = static_cast<unsigned char>(p >> 8);
			to[2] = static_cast<unsigned char>(p);
		}
	}
	out->width = x;
	out->height = y;
	out->own_width = static_cast<float>(w);
	out->own_height = static_cast<float>(h);
	return SVG_OK;
}
