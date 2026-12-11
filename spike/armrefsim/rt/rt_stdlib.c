/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARMulator refsim runtime: <stdlib.h> conversions and sorting, and the
 * math functions (which stop the run).
 */
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <fcntl.h>
#include "rt.h"

static int digit_value(int c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'z') return c - 'a' + 10;
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  return 99;
}

/* The common part of strtol and strtoul, as glibc parses: leading
   space, an optional sign, a 0x prefix for base 0 or 16 (only when a hex
   digit follows), a leading 0 meaning octal for base 0. *overflow is set
   when the magnitude doesn't fit in an unsigned long. */
static unsigned long parse_ulong(const char *s, char **end, int base,
                                 int *neg, int *overflow)
{
  const char *p = s;
  const char *digits_start;
  unsigned long v = 0;

  *neg = 0;
  *overflow = 0;
  if (base < 0 || base == 1 || base > 36) {
    rt_set_errno(EINVAL);
    if (end != NULL) *end = (char *)s;
    return 0;
  }
  while (isspace((unsigned char)*p)) p++;
  if (*p == '-') {
    *neg = 1;
    p++;
  } else if (*p == '+') {
    p++;
  }
  if ((base == 0 || base == 16) && p[0] == '0' &&
      (p[1] == 'x' || p[1] == 'X') && digit_value((unsigned char)p[2]) < 16) {
    p += 2;
    base = 16;
  } else if (base == 0) {
    base = (p[0] == '0') ? 8 : 10;
  }
  digits_start = p;
  while (digit_value((unsigned char)*p) < base) {
    unsigned long d = (unsigned long)digit_value((unsigned char)*p);
    if (v > (ULONG_MAX - d) / (unsigned long)base) *overflow = 1;
    else v = v * (unsigned long)base + d;
    p++;
  }
  if (p == digits_start) {
    /* No digits: nothing is consumed. */
    if (end != NULL) *end = (char *)s;
    *neg = 0;
    return 0;
  }
  if (end != NULL) *end = (char *)p;
  return v;
}

long strtol(const char *s, char **end, int base)
{
  int neg, overflow;
  unsigned long v = parse_ulong(s, end, base, &neg, &overflow);
  if (!neg && (overflow || v > (unsigned long)LONG_MAX)) {
    rt_set_errno(ERANGE);
    return LONG_MAX;
  }
  if (neg && (overflow || v > (unsigned long)LONG_MAX + 1UL)) {
    rt_set_errno(ERANGE);
    return LONG_MIN;
  }
  return neg ? (long)(0UL - v) : (long)v;
}

/* glibc: a leading minus negates the value as unsigned. */
unsigned long strtoul(const char *s, char **end, int base)
{
  int neg, overflow;
  unsigned long v = parse_ulong(s, end, base, &neg, &overflow);
  if (overflow) {
    rt_set_errno(ERANGE);
    return ULONG_MAX;
  }
  return neg ? 0UL - v : v;
}

/* glibc's atoi and atol are (int)strtol(s, NULL, 10). */
int atoi(const char *s)
{
  return (int)strtol(s, (char **)NULL, 10);
}

long atol(const char *s)
{
  return strtol(s, (char **)NULL, 10);
}

/* Only the "not a number" case. Tcl's expr tries strtod on any operand
   that starts with a digit, '-' or '.' and isn't a whole integer
   (tclexpr.c:209-222), such as the window path ".head0" that FollowView
   compares. With no digits, C converts nothing: it returns 0 and sets
   *end to s. A real floating-point number is still unsupported. */
double strtod(const char *s, char **end)
{
  const char *p = s;

  while (*p == ' ' || (*p >= '\t' && *p <= '\r')) p++;
  if (*p == '+' || *p == '-') p++;
  if (*p == '.') p++;
  if (*p >= '0' && *p <= '9') {
    rt_unsupported("strtod");
    return 0;
  }
  if (end != NULL) *end = (char *)s;
  return 0;
}

double atof(const char *s)
{
  (void)s;
  rt_unsupported("atof");
  return 0;
}

int abs(int x) { return x < 0 ? -x : x; }
long labs(long x) { return x < 0 ? -x : x; }

/* glibc 2.36 (the image's) sorts with a merge sort when the temporary
   buffer is available, so equal elements keep their order. Do the same:
   a stable merge sort. */
static void merge_sort(char *base, char *tmp, size_t n, size_t size,
                       int (*cmp)(const void *, const void *))
{
  size_t n1, n2;
  char *a, *b, *out;

  if (n <= 1) return;
  n1 = n / 2;
  n2 = n - n1;
  merge_sort(base, tmp, n1, size, cmp);
  merge_sort(base + n1 * size, tmp, n2, size, cmp);
  a = base;
  b = base + n1 * size;
  out = tmp;
  while (n1 > 0 && n2 > 0) {
    if ((*cmp)(a, b) <= 0) {
      memcpy(out, a, size);
      a += size;
      n1--;
    } else {
      memcpy(out, b, size);
      b += size;
      n2--;
    }
    out += size;
  }
  if (n1 > 0) memcpy(out, a, n1 * size);
  memcpy(base, tmp, (n - n2) * size);
}

void qsort(void *base, size_t n, size_t size,
           int (*cmp)(const void *, const void *))
{
  char *tmp;
  if (n <= 1 || size == 0) return;
  tmp = (char *)malloc(n * size);
  merge_sort((char *)base, tmp, n, size, cmp);
  free(tmp);
}

int system(const char *cmd)
{
  (void)cmd;
  rt_unsupported("system");
  return -1;
}

int rand(void) { rt_unsupported("rand"); return 0; }
void srand(unsigned int s) { (void)s; rt_unsupported("srand"); }

/* ---- math ------------------------------------------------------------- */

/* The headless runs don't reach these (w_editor.c's auto-goto panning
   and the pie menus). The port uses the shared math implementation. */
double sqrt(double x) { (void)x; rt_unsupported("sqrt"); return 0; }
double sin(double x) { (void)x; rt_unsupported("sin"); return 0; }
double cos(double x) { (void)x; rt_unsupported("cos"); return 0; }
double atan2(double y, double x)
{
  (void)y;
  (void)x;
  rt_unsupported("atan2");
  return 0;
}
