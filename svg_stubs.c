/*
 *  C library functions that lunasvg and the C++ runtime call but that
 *  the player's solvers do not all export: without these the module still
 *  loads, but the first call would end it. There is one locale here, the C
 *  one, with UTF-8 characters. A native build keeps its own C library.
 *
 *  This file is part of the Bevara filters, LGPL-2.1-or-later.
 */
#ifdef __EMSCRIPTEN__

#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wchar.h>
#include <iconv.h>

/* ---- numbers ---- */

float atan2f(float y, float x) { return (float)atan2(y, x); }
float cosf(float x) { return (float)cos(x); }
float sinf(float x) { return (float)sin(x); }
float tanf(float x) { return (float)tan(x); }

double hypot(double x, double y)
{
	double a = __builtin_fabs(x), b = __builtin_fabs(y), r;
	if (a < b)
	{
		r = a;
		a = b;
		b = r;
	}
	if (a == 0 || a > 1.7e308)
		return a;
	r = b / a;
	return a * __builtin_sqrt(1 + r * r);
}

long lround(double x)
{
	const double whole = __builtin_trunc(x), rest = x - whole;
	return (long)whole + (rest >= 0.5) - (rest <= -0.5);
}

/* exact: each step takes the largest multiple y * 2^n off x */
double fmod(double x, double y)
{
	double a = __builtin_fabs(x);
	const double b = __builtin_fabs(y);
	if (b == 0 || a != a || b != b || a > 1.7976931348623157e308)
		return __builtin_nan("");
	if (b > 1.7976931348623157e308)
		return x;
	while (a >= b)
	{
		double step = b;
		while (step <= a / 2)
			step *= 2;
		a -= step;
	}
	return __builtin_copysign(a, x);
}

float fmodf(float x, float y) { return (float)fmod(x, y); }

int __fpclassifyf(float x)
{
	union { float f; unsigned i; } u = { x };
	const unsigned e = u.i >> 23 & 0xff;
	if (!e)
		return u.i << 1 ? FP_SUBNORMAL : FP_ZERO;
	return e == 0xff ? (u.i << 9 ? FP_NAN : FP_INFINITE) : FP_NORMAL;
}

int isxdigit(int c) { return (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'f'); }

unsigned long strtoul(const char *s, char **end, int base)
{
	const char *p = s;
	unsigned long value = 0;
	int negative = 0, any = 0, over = 0;
	while (*p == ' ' || (*p >= '\t' && *p <= '\r'))
		p++;
	if (*p == '+' || *p == '-')
		negative = *p++ == '-';
	if ((base == 0 || base == 16) && p[0] == '0' && (p[1] | 32) == 'x' && isxdigit((unsigned char)p[2]))
	{
		p += 2;
		base = 16;
	}
	else if (base == 0)
		base = *p == '0' ? 8 : 10;
	for (;; p++)
	{
		const int c = *p | 32;
		const int digit = *p >= '0' && *p <= '9' ? *p - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : 99;
		if (digit >= base)
			break;
		any = 1;
		if (value > (ULONG_MAX - digit) / base)
			over = 1;
		value = value * base + digit;
	}
	if (end)
		*end = (char *)(any ? p : s);
	if (over)
	{
		errno = ERANGE;
		return ULONG_MAX;
	}
	return negative ? -value : value;
}

/* ---- characters ---- */

int toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
size_t __ctype_get_mb_cur_max(void) { return 4; }

size_t wcslen(const wchar_t *s)
{
	size_t n = 0;
	while (s[n])
		n++;
	return n;
}

size_t mbrtowc(wchar_t *to, const char *s, size_t n, mbstate_t *state)
{
	const unsigned char *p = (const unsigned char *)s;
	unsigned code;
	size_t length, i;
	(void)state;
	if (!s)
		return 0;
	if (!n)
		return (size_t)-2;
	length = p[0] < 0x80 ? 1 : p[0] >= 0xc2 && p[0] < 0xe0 ? 2 : p[0] >= 0xe0 && p[0] < 0xf0 ? 3 : p[0] >= 0xf0 && p[0] < 0xf5 ? 4 : 0;
	if (!length)
	{
		errno = EILSEQ;
		return (size_t)-1;
	}
	code = length == 1 ? p[0] : p[0] & (0x7f >> length);
	for (i = 1; i < length; i++)
	{
		if (i >= n)
			return (size_t)-2;
		if ((p[i] & 0xc0) != 0x80)
		{
			errno = EILSEQ;
			return (size_t)-1;
		}
		code = code << 6 | (p[i] & 0x3f);
	}
	if (to)
		*to = (wchar_t)code;
	return code ? length : 0;
}

size_t wcrtomb(char *s, wchar_t c, mbstate_t *state)
{
	const unsigned code = (unsigned)c;
	(void)state;
	if (!s)
		return 1;
	if (code < 0x80)
	{
		s[0] = (char)code;
		return 1;
	}
	if (code < 0x800)
	{
		s[0] = (char)(0xc0 | code >> 6);
		s[1] = (char)(0x80 | (code & 0x3f));
		return 2;
	}
	if (code < 0x10000)
	{
		s[0] = (char)(0xe0 | code >> 12);
		s[1] = (char)(0x80 | (code >> 6 & 0x3f));
		s[2] = (char)(0x80 | (code & 0x3f));
		return 3;
	}
	if (code < 0x110000)
	{
		s[0] = (char)(0xf0 | code >> 18);
		s[1] = (char)(0x80 | (code >> 12 & 0x3f));
		s[2] = (char)(0x80 | (code >> 6 & 0x3f));
		s[3] = (char)(0x80 | (code & 0x3f));
		return 4;
	}
	errno = EILSEQ;
	return (size_t)-1;
}

size_t mbrlen(const char *s, size_t n, mbstate_t *state) { return mbrtowc(NULL, s, n, state); }

int mbtowc(wchar_t *to, const char *s, size_t n)
{
	const size_t r = mbrtowc(to, s, n, NULL);
	return r == (size_t)-2 ? -1 : (int)r;
}

int wctomb(char *s, wchar_t c) { return s ? (int)wcrtomb(s, c, NULL) : 0; }

size_t mbsnrtowcs(wchar_t *to, const char **from, size_t bytes, size_t n, mbstate_t *state)
{
	const char *s = *from;
	size_t count = 0;
	while (bytes && (!to || count < n))
	{
		wchar_t c = 0;
		const size_t r = mbrtowc(&c, s, bytes, state);
		if (r == (size_t)-1)
		{
			if (to)
				*from = s;
			return r;
		}
		if (r == (size_t)-2)
			break;
		if (to)
			to[count] = c;
		if (!r)
		{
			if (to)
				*from = NULL;
			return count;
		}
		s += r;
		bytes -= r;
		count++;
	}
	if (to)
		*from = s;
	return count;
}

size_t mbsrtowcs(wchar_t *to, const char **from, size_t n, mbstate_t *state)
{
	return mbsnrtowcs(to, from, strlen(*from) + 1, n, state);
}

size_t wcsnrtombs(char *to, const wchar_t **from, size_t wide, size_t n, mbstate_t *state)
{
	const wchar_t *s = *from;
	size_t count = 0;
	for (; wide; wide--, s++)
	{
		char c[4];
		const size_t r = wcrtomb(c, *s, state);
		if (r == (size_t)-1)
			return r;
		if (to && count + r > n)
			break;
		if (to)
			memcpy(to + count, c, r);
		if (!*s)
		{
			if (to)
				*from = NULL;
			return count;
		}
		count += r;
	}
	if (to)
		*from = s;
	return count;
}

/* ---- the locale ---- */

static int the_locale;

locale_t newlocale(int mask, const char *name, locale_t base)
{
	(void)mask;
	(void)name;
	(void)base;
	return (locale_t)&the_locale;
}

void freelocale(locale_t locale) { (void)locale; }

locale_t uselocale(locale_t locale)
{
	(void)locale;
	return (locale_t)&the_locale;
}

struct lconv *localeconv(void)
{
	static struct lconv c;
	c.decimal_point = ".";
	c.thousands_sep = c.grouping = c.int_curr_symbol = c.currency_symbol = c.mon_decimal_point = c.mon_thousands_sep = c.mon_grouping = c.positive_sign = c.negative_sign = "";
	c.int_frac_digits = c.frac_digits = c.p_cs_precedes = c.p_sep_by_space = c.n_cs_precedes = c.n_sep_by_space = c.p_sign_posn = c.n_sign_posn = CHAR_MAX;
	return &c;
}

double strtod_l(const char *s, char **end, locale_t locale) { (void)locale; return strtod(s, end); }
float strtof_l(const char *s, char **end, locale_t locale) { (void)locale; return (float)strtod(s, end); }
long double strtold_l(const char *s, char **end, locale_t locale) { (void)locale; return strtod(s, end); }

/* the dates of a document: none is drawn */
size_t strftime_l(char *to, size_t n, const char *format, const struct tm *date, locale_t locale)
{
	(void)format;
	(void)date;
	(void)locale;
	if (n)
		to[0] = 0;
	return 0;
}

struct tm *gmtime(const time_t *t)
{
	static struct tm epoch;
	(void)t;
	epoch.tm_year = 70;
	epoch.tm_mday = 1;
	return &epoch;
}

/* ---- the rest ---- */

int vasprintf(char **to, const char *format, va_list args)
{
	va_list again;
	int n;
	va_copy(again, args);
	n = vsnprintf(NULL, 0, format, again);
	va_end(again);
	if (n < 0 || !(*to = (char *)malloc((size_t)n + 1)))
		return -1;
	return vsnprintf(*to, (size_t)n + 1, format, args);
}

int strerror_r(int error, char *to, size_t n)
{
	return snprintf(to, n, "error %d", error) < 0 ? EINVAL : 0;
}

void *aligned_alloc(size_t alignment, size_t size)
{
	void *p = NULL;
	return posix_memalign(&p, alignment < sizeof(void *) ? sizeof(void *) : alignment, size) ? NULL : p;
}

double fmax(double a, double b) { return a != a ? b : b != b ? a : a > b ? a : b; }
int isalpha(int c) { return ((unsigned)c | 32) - 'a' < 26; }
/* (no file is read here: pictures come from memory) */
int feof(FILE *f) { (void)f; return 1; }
int ungetc(int c, FILE *f) { (void)c; (void)f; return EOF; }
/* (no thread either) */
int pthread_cond_broadcast(pthread_cond_t *c) { (void)c; return 0; }
/* as in musl, whose iconv the module carries: a descriptor with bit 0 set is a
 * plain number, the others are allocated */
int iconv_close(iconv_t cd)
{
	if (!((size_t)cd & 1))
		free((void *)cd);
	return 0;
}

#endif
