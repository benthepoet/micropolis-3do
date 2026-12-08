/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARMulator refsim runtime test. Built twice: with gcc against glibc
 * (the reference's C library) and with Norcroft against spike/armrefsim/rt,
 * run in armsd. The two outputs must be identical (make rt-test).
 *
 * Covers what the runtime implements rather than stops on: printf's
 * integer, character and string conversions, strtol/strtoul/atoi,
 * string comparisons and searches, ctype, and qsort's order for equal
 * keys.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <errno.h>
#include <fcntl.h>

static int sign(int x)
{
  return x < 0 ? -1 : (x > 0 ? 1 : 0);
}

static void test_printf(void)
{
  char buf[256];
  static const long ivals[] = { 0L, 1L, -1L, 7L, -42L, 255L, 65535L,
                                70000L, 2147483647L, -2147483647L - 1L };
  static const char *ifmts[] = {
    "%d", "%5d", "%-5d|", "%05d", "%+d", "% d", "%.3d", "%.0d", "%5.3d",
    "%-08d|", "%+05d", "%i", "%hd", "%x", "%#x", "%X", "%#X", "%o", "%#o",
    "%#.0o", "%u", "%08x", "%.0x", "%#5x|", "%-#8o|", "%hu", "%3c|"
  };
  static const char *lfmts[] = { "%ld", "%lu", "%lx", "%08lx", "%-12ld|" };
  static const char *strs[] = { "", "a", "hello", "Micropolis" };
  static const char *sfmts[] = { "%s|", "%5s|", "%-5s|", "%.2s|", "%8.3s|",
                                 "%-8.3s|", "%.0s|" };
  unsigned int i, j;

  for (i = 0; i < sizeof(ifmts) / sizeof(ifmts[0]); i++) {
    for (j = 0; j < sizeof(ivals) / sizeof(ivals[0]); j++) {
      int n = sprintf(buf, ifmts[i], (int)ivals[j]);
      printf("printf %s %ld -> [%s] %d\n", ifmts[i], ivals[j], buf, n);
    }
  }
  for (i = 0; i < sizeof(lfmts) / sizeof(lfmts[0]); i++) {
    for (j = 0; j < sizeof(ivals) / sizeof(ivals[0]); j++) {
      int n = sprintf(buf, lfmts[i], ivals[j]);
      printf("printf %s %ld -> [%s] %d\n", lfmts[i], ivals[j], buf, n);
    }
  }
  for (i = 0; i < sizeof(sfmts) / sizeof(sfmts[0]); i++) {
    for (j = 0; j < sizeof(strs) / sizeof(strs[0]); j++) {
      int n = sprintf(buf, sfmts[i], strs[j]);
      printf("printf %s \"%s\" -> [%s] %d\n", sfmts[i], strs[j], buf, n);
    }
  }
  sprintf(buf, "%*d|%-*d|%.*s|%%|%c%c", 6, 42, 6, 42, 3, "abcdef", 'x', 'y');
  printf("printf star -> [%s]\n", buf);
  sprintf(buf, "%*d|", -6, 42);
  printf("printf negative star -> [%s]\n", buf);
  sprintf(buf, "%s %d %s", "city", 1900, "year");
  printf("printf mixed -> [%s]\n", buf);
  fprintf(stdout, "fprintf %d %s\n", 12, "ok");
  puts("puts ok");
  fputs("fputs ok\n", stdout);
  putc('p', stdout);
  fputc('\n', stdout);
}

static void test_strtol(void)
{
  static const char *in[] = {
    "123", "  -45xyz", "0x1F", "0X", "0x", "0xg", "017", "08", "+7", "",
    "   ", "-", "2147483647", "2147483648", "-2147483648", "-2147483649",
    "4294967295", "4294967296", "-1", "-4294967295", "99999999999999999999",
    "\t\n 12", "1e5", "0", "-0", "  +0x10"
  };
  static const int bases[] = { 0, 10, 16, 8, 36, 2 };
  unsigned int i, j;

  for (i = 0; i < sizeof(in) / sizeof(in[0]); i++) {
    for (j = 0; j < sizeof(bases) / sizeof(bases[0]); j++) {
      char *end;
      long l;
      unsigned long u;
      int el, eu;
      errno = 0;
      l = strtol(in[i], &end, bases[j]);
      el = errno == ERANGE;
      printf("strtol \"%s\" %d -> %ld erange=%d end=%d\n", in[i], bases[j],
             l, el, (int)(end - in[i]));
      errno = 0;
      u = strtoul(in[i], &end, bases[j]);
      eu = errno == ERANGE;
      printf("strtoul \"%s\" %d -> %lu erange=%d end=%d\n", in[i], bases[j],
             u, eu, (int)(end - in[i]));
    }
    printf("atoi \"%s\" -> %d atol -> %ld\n", in[i], atoi(in[i]),
           atol(in[i]));
  }
}

static void test_strings(void)
{
  static const char *w[] = { "", "a", "ab", "abc", "b", "\200", "A" };
  unsigned int i, j;
  char buf[64];

  for (i = 0; i < sizeof(w) / sizeof(w[0]); i++) {
    for (j = 0; j < sizeof(w) / sizeof(w[0]); j++) {
      printf("cmp %u %u: strcmp %d strncmp2 %d memcmp %d\n", i, j,
             sign(strcmp(w[i], w[j])), sign(strncmp(w[i], w[j], 2)),
             sign(memcmp(w[i], w[j], 1)));
    }
  }
  printf("strchr %d %d %d\n", (int)(strchr("hello", 'l') - "hello"),
         strchr("hello", 'z') == NULL, (int)(strchr("hello", '\0') - "hello"));
  printf("strrchr %d %d\n", (int)(strrchr("hello", 'l') - "hello"),
         strrchr("hello", 'z') == NULL);
  printf("strstr %d %d %d\n", (int)(strstr("hello", "ll") - "hello"),
         strstr("hello", "lo!") == NULL, (int)(strstr("hello", "") - "hello"));
  printf("strspn %d strcspn %d %d\n", (int)strspn("aabbc", "ab"),
         (int)strcspn("hello world", " "), (int)strcspn("abc", "x"));
  strcpy(buf, "abc");
  strcat(buf, "def");
  strncat(buf, "ghijk", 2);
  printf("strcat [%s] len %d\n", buf, (int)strlen(buf));
  memset(buf, 'x', 8);
  strncpy(buf, "ab", 5);
  printf("strncpy %d %d %d %c\n", buf[2], buf[3], buf[4], buf[5]);
  strcpy(buf, "0123456789");
  memmove(buf + 2, buf, 5);
  printf("memmove up [%s]\n", buf);
  memmove(buf, buf + 3, 5);
  printf("memmove down [%s]\n", buf);
}

static void test_ctype(void)
{
  int c;
  for (c = -1; c < 256; c++) {
    printf("ctype %d: %d%d%d%d%d%d%d%d%d%d%d %d %d\n", c,
           isalnum(c) != 0, isalpha(c) != 0, iscntrl(c) != 0,
           isdigit(c) != 0, isgraph(c) != 0, islower(c) != 0,
           isprint(c) != 0, ispunct(c) != 0, isspace(c) != 0,
           isupper(c) != 0, isxdigit(c) != 0, tolower(c), toupper(c));
  }
}

typedef struct Pair { int key; int order; } Pair;

static int by_key(const void *a, const void *b)
{
  return ((const Pair *)a)->key - ((const Pair *)b)->key;
}

static void test_qsort(void)
{
  Pair p[40];
  int i;
  unsigned long x = 12345;
  for (i = 0; i < 40; i++) {
    x = x * 1103515245UL + 12345UL;
    p[i].key = (int)((x >> 16) % 5UL);
    p[i].order = i;
  }
  qsort(p, 40, sizeof(Pair), by_key);
  printf("qsort");
  for (i = 0; i < 40; i++) printf(" %d.%d", p[i].key, p[i].order);
  printf("\n");
}

int main(void)
{
  test_printf();
  test_strtol();
  test_strings();
  test_ctype();
  test_qsort();
  printf("done\n");
  return 0;
}
