#include "loki.h"

#include <stdio.h>
#include <stdlib.h>

extern bool
file_load_string(const char *filename, struct string *out)
{
	FILE *f = fopen(filename, "rb");

	fseek(f, 0, SEEK_END);

	out->length = ftell(f);
	char *p = malloc(out->length);
	out->s = p;

	fseek(f, 0, SEEK_SET);
	fread(p, out->length, 1, f);
	fclose(f);

	return true;
}

extern bool
sv_eq(struct string lhs, struct string rhs)
{
	extern int memcmp(const void *s1, const void *s2, size_t n);
	return lhs.length == rhs.length && 0 == memcmp(lhs.s, rhs.s, lhs.length);
}

extern bool
sv_parse_i64(struct string sv, i64 *ret)
{
	i64 val  = 0;
	i64 base = 10;

	enum
	{
		SEP = '\'',
	};

	const char *p = sv.s;
	const char *e = sv.s + sv.length;

	if (0 == sv.length)
		return false;

	switch (*p) {
	default:          return false;
	case '0' ... '0': goto parse_xxx;
	case '1' ... '9': goto parse_hex;
	}

parse_xxx:

	switch (*++p) {
	case 'x' ... 'x': base = 16; p++; goto parse_hex;
	case 'b' ... 'b': base = 2;  p++; goto parse_hex;
	case 'o' ... 'o': base = 8;  p++; goto parse_hex;
	case '0' ... '9': base = 10;      goto parse_hex;
	case SEP ... SEP: base = 10;      goto parse_hex;
	}

parse_hex:
	if (p == e)
		goto done;

	switch (*p) {
	case '0' ... '9': val *= base; val += 00 + *p++ - '0'; goto parse_hex;
	case 'a' ... 'f': val *= base; val += 10 + *p++ - 'a'; goto parse_hex;
	case 'A' ... 'F': val *= base; val += 10 + *p++ - 'A'; goto parse_hex;
	case SEP ... SEP: val *= 1;    val += 00 + *p++ - SEP; goto parse_hex;
	}

done:
	*ret = val;

	return true;
}


extern void
_lk_assert(const char *msg, const char *funcname, const char *filename, int lineno)
{
	log_fatal("%s:%i:%s(): %s", filename, lineno, funcname, msg);
}
