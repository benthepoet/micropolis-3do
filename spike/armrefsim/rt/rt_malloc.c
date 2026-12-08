/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARMulator refsim runtime: heap.
 *
 * Address-ordered free list, first fit, with neighbours merged on free.
 * Blocks are 8-byte aligned. The heap is the memory between the end of
 * the image and the stack, given by rt_entry.
 *
 * glibc's allocator places blocks differently. That can only matter to
 * code that reads uninitialised heap memory (valgrind finds none in the
 * gcc reference) or that orders things by address, which the compare
 * runs would show as a difference.
 */
#include <stdlib.h>
#include <string.h>
#include "rt.h"

typedef struct Block {
  struct Block *next;      /* free list only */
  unsigned long units;     /* size in 8-byte units, header included */
} Block;

#define UNIT 8UL

static Block *free_list = NULL;   /* address order */
static unsigned long heap_bytes_free = 0;
static unsigned long heap_least_free = 0;  /* low-water mark */

void rt_heap_init(char *base, char *top)
{
  unsigned long b = ((unsigned long)base + UNIT - 1) & ~(UNIT - 1);
  unsigned long t = (unsigned long)top & ~(UNIT - 1);
  if (t <= b + 2 * UNIT) rt_unsupported("heap (no memory above image)");
  free_list = (Block *)b;
  free_list->next = NULL;
  free_list->units = (t - b) / UNIT;
  heap_bytes_free = t - b;
  heap_least_free = heap_bytes_free;
}

unsigned long rt_heap_least_free(void)
{
  return heap_least_free;
}

void *malloc(size_t n)
{
  unsigned long units;
  Block *p, **link;

  if (n == 0) n = 1;
  units = ((unsigned long)n + sizeof(Block) + UNIT - 1) / UNIT;
  for (link = &free_list; (p = *link) != NULL; link = &p->next) {
    if (p->units >= units) {
      if (p->units - units >= 2) {
        /* Split: hand out the front, keep the rest free. */
        Block *rest = (Block *)((char *)p + units * UNIT);
        rest->units = p->units - units;
        rest->next = p->next;
        *link = rest;
        p->units = units;
      } else {
        *link = p->next;
      }
      heap_bytes_free -= p->units * UNIT;
      if (heap_bytes_free < heap_least_free) heap_least_free = heap_bytes_free;
      p->next = NULL;
      return (void *)(p + 1);
    }
  }
  rt_console("rt: malloc of ");
  rt_console_num((long)n);
  rt_console(" failed, ");
  rt_console_num((long)heap_bytes_free);
  rt_console(" free\n");
  rt_unsupported("malloc (heap exhausted)");
  return NULL;
}

void free(void *ptr)
{
  Block *b, *p, **link;

  if (ptr == NULL) return;
  b = (Block *)ptr - 1;
  heap_bytes_free += b->units * UNIT;
  link = &free_list;
  p = NULL;
  while (*link != NULL && *link < b) {
    p = *link;
    link = &p->next;
  }
  b->next = *link;
  *link = b;
  /* Merge with the following block. */
  if (b->next != NULL &&
      (char *)b + b->units * UNIT == (char *)b->next) {
    b->units += b->next->units;
    b->next = b->next->next;
  }
  /* Merge with the preceding block. */
  if (p != NULL && (char *)p + p->units * UNIT == (char *)b) {
    p->units += b->units;
    p->next = b->next;
  }
}

void *calloc(size_t count, size_t size)
{
  void *p;
  unsigned long n = (unsigned long)count * (unsigned long)size;
  if (size != 0 && n / size != count) rt_unsupported("calloc (overflow)");
  p = malloc(n);
  memset(p, 0, n);
  return p;
}

void *realloc(void *ptr, size_t n)
{
  Block *b;
  unsigned long have;
  void *q;

  if (ptr == NULL) return malloc(n);
  if (n == 0) {
    free(ptr);
    return NULL;
  }
  b = (Block *)ptr - 1;
  have = b->units * UNIT - sizeof(Block);
  if (have >= n) return ptr;
  q = malloc(n);
  memcpy(q, ptr, have);
  free(ptr);
  return q;
}
