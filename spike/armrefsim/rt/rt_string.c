/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARMulator refsim runtime: <string.h> and <ctype.h> functions.
 * Plain byte loops; speed doesn't matter here.
 */
#include <string.h>
#include <ctype.h>
#include "rt.h"

void *memcpy(void *dst, const void *src, size_t n)
{
  unsigned char *d = (unsigned char *)dst;
  const unsigned char *s = (const unsigned char *)src;
  while (n-- > 0) *d++ = *s++;
  return dst;
}

/* Norcroft calls _memcpy for structure copies. */
void *_memcpy(void *dst, const void *src, size_t n)
{
  return memcpy(dst, src, n);
}

void *memmove(void *dst, const void *src, size_t n)
{
  unsigned char *d = (unsigned char *)dst;
  const unsigned char *s = (const unsigned char *)src;
  if (d < s) {
    while (n-- > 0) *d++ = *s++;
  } else if (d > s) {
    d += n;
    s += n;
    while (n-- > 0) *--d = *--s;
  }
  return dst;
}

void *memset(void *dst, int c, size_t n)
{
  unsigned char *d = (unsigned char *)dst;
  while (n-- > 0) *d++ = (unsigned char)c;
  return dst;
}

/* Norcroft may call _memset for zeroing local aggregates. */
void *_memset(void *dst, int c, size_t n)
{
  return memset(dst, c, n);
}

int memcmp(const void *a, const void *b, size_t n)
{
  const unsigned char *p = (const unsigned char *)a;
  const unsigned char *q = (const unsigned char *)b;
  for (; n > 0; n--, p++, q++) {
    if (*p != *q) return *p < *q ? -1 : 1;
  }
  return 0;
}

void *memchr(const void *s, int c, size_t n)
{
  const unsigned char *p = (const unsigned char *)s;
  for (; n > 0; n--, p++) {
    if (*p == (unsigned char)c) return (void *)p;
  }
  return NULL;
}

size_t strlen(const char *s)
{
  const char *p = s;
  while (*p != '\0') p++;
  return (size_t)(p - s);
}

char *strcpy(char *dst, const char *src)
{
  char *d = dst;
  while ((*d++ = *src++) != '\0') {
  }
  return dst;
}

char *strncpy(char *dst, const char *src, size_t n)
{
  char *d = dst;
  while (n > 0 && *src != '\0') {
    *d++ = *src++;
    n--;
  }
  while (n > 0) {
    *d++ = '\0';
    n--;
  }
  return dst;
}

char *strcat(char *dst, const char *src)
{
  strcpy(dst + strlen(dst), src);
  return dst;
}

char *strncat(char *dst, const char *src, size_t n)
{
  char *d = dst + strlen(dst);
  while (n > 0 && *src != '\0') {
    *d++ = *src++;
    n--;
  }
  *d = '\0';
  return dst;
}

/* Compare as unsigned char, as glibc does. */
int strcmp(const char *a, const char *b)
{
  const unsigned char *p = (const unsigned char *)a;
  const unsigned char *q = (const unsigned char *)b;
  while (*p != '\0' && *p == *q) {
    p++;
    q++;
  }
  return *p < *q ? -1 : (*p > *q ? 1 : 0);
}

int strncmp(const char *a, const char *b, size_t n)
{
  const unsigned char *p = (const unsigned char *)a;
  const unsigned char *q = (const unsigned char *)b;
  for (; n > 0; n--, p++, q++) {
    if (*p != *q) return *p < *q ? -1 : 1;
    if (*p == '\0') return 0;
  }
  return 0;
}

char *strchr(const char *s, int c)
{
  for (;; s++) {
    if (*s == (char)c) return (char *)s;
    if (*s == '\0') return NULL;
  }
}

char *strrchr(const char *s, int c)
{
  const char *found = NULL;
  for (;; s++) {
    if (*s == (char)c) found = s;
    if (*s == '\0') return (char *)found;
  }
}

/* BSD name for strrchr, which the pinned sources use. */
char *rindex(const char *s, int c)
{
  return strrchr(s, c);
}

char *index(const char *s, int c)
{
  return strchr(s, c);
}

size_t strspn(const char *s, const char *accept)
{
  size_t n = 0;
  while (s[n] != '\0' && strchr(accept, s[n]) != NULL) n++;
  return n;
}

size_t strcspn(const char *s, const char *reject)
{
  size_t n = 0;
  while (s[n] != '\0' && strchr(reject, s[n]) == NULL) n++;
  return n;
}

char *strpbrk(const char *s, const char *accept)
{
  s += strcspn(s, accept);
  return *s != '\0' ? (char *)s : NULL;
}

char *strstr(const char *hay, const char *needle)
{
  size_t n = strlen(needle);
  if (n == 0) return (char *)hay;
  for (; *hay != '\0'; hay++) {
    if (*hay == *needle && strncmp(hay, needle, n) == 0) return (char *)hay;
  }
  return NULL;
}

char *strtok(char *s, const char *delim)
{
  static char *next = NULL;
  char *tok;
  if (s == NULL) s = next;
  if (s == NULL) return NULL;
  s += strspn(s, delim);
  if (*s == '\0') {
    next = NULL;
    return NULL;
  }
  tok = s;
  s += strcspn(s, delim);
  if (*s != '\0') {
    *s = '\0';
    next = s + 1;
  } else {
    next = NULL;
  }
  return tok;
}

/* ---- ctype: the macros read __ctype (rt_ctype.s); these are the
   function forms, plus the BSD isascii. C locale. */

int (isalnum)(int c) { return isalnum(c); }
int (isalpha)(int c) { return isalpha(c); }
int (iscntrl)(int c) { return iscntrl(c); }
int (isdigit)(int c) { return isdigit(c); }
int (isgraph)(int c) { return isgraph(c); }
int (islower)(int c) { return islower(c); }
int (isprint)(int c) { return isprint(c); }
int (ispunct)(int c) { return ispunct(c); }
int (isspace)(int c) { return isspace(c); }
int (isupper)(int c) { return isupper(c); }
int (isxdigit)(int c) { return isxdigit(c); }

int tolower(int c)
{
  return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

int toupper(int c)
{
  return (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
}

int isascii(int c)
{
  return (c & ~0x7f) == 0;
}
