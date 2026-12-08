/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARMulator refsim runtime: <stdio.h>.
 *
 * Files are host files opened through the Demon semihosting SWIs, always
 * in binary mode (the host is Linux, so text mode is the same). stderr,
 * and stdout unless rt_entry was given --rt-stdout=PATH, go to the
 * armsd console. stdin has no input.
 *
 * The printf family implements glibc's integer, character, string and
 * pointer conversions. Floating-point conversions (%e %f %g) and the
 * scanf family stop the run: the headless runs don't reach them, and a
 * correctly rounded decimal conversion is a separate piece of work.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <fcntl.h>
#include "rt.h"

#define F_READ    1
#define F_WRITE   2
#define F_EOF     4
#define F_ERR     8
#define F_CONSOLE 16
#define F_INUSE   32

#define RT_BUFSIZ 4096
#define RT_MAX_FILES 16

struct __FILE {
  int flags;
  int handle;              /* semihosting handle; -1 for the console */
  long pos;                /* file offset of buf[0] */
  int n;                   /* read: bytes in buf; write: bytes pending */
  int i;                   /* read: next byte in buf */
  int ungot;               /* ungetc byte, or EOF */
  unsigned char *buf;
};

FILE __stdin, __stdout, __stderr;
static FILE files[RT_MAX_FILES];
static unsigned char stdout_buf[RT_BUFSIZ];
static unsigned char stderr_buf[256];

static void init_file(FILE *f, int flags, int handle, unsigned char *buf)
{
  f->flags = flags | F_INUSE;
  f->handle = handle;
  f->pos = 0;
  f->n = 0;
  f->i = 0;
  f->ungot = EOF;
  f->buf = buf;
}

void rt_stdio_init(const char *stdout_path)
{
  init_file(&__stdin, F_READ | F_CONSOLE, -1, NULL);
  init_file(&__stderr, F_WRITE | F_CONSOLE, -1, stderr_buf);
  if (stdout_path != NULL) {
    int h = rt_swi_open(stdout_path, RT_OPEN_WB);
    if (h == -1) {
      rt_console("rt: can't open --rt-stdout file\n");
      exit(1);
    }
    init_file(&__stdout, F_WRITE, h, stdout_buf);
  } else {
    init_file(&__stdout, F_WRITE | F_CONSOLE, -1, stdout_buf);
  }
}

/* ---- low level -------------------------------------------------------- */

static int flush_write(FILE *f)
{
  if (!(f->flags & F_WRITE) || f->n == 0) return 0;
  if (f->flags & F_CONSOLE) {
    char chunk[129];
    int k = 0;
    while (k < f->n) {
      int m = f->n - k;
      if (m > 128) m = 128;
      memcpy(chunk, f->buf + k, (size_t)m);
      chunk[m] = '\0';
      rt_console(chunk);
      k += m;
    }
  } else if (rt_swi_write(f->handle, f->buf, (unsigned int)f->n) != 0) {
    f->flags |= F_ERR;
    f->n = 0;
    return EOF;
  }
  f->pos += f->n;
  f->n = 0;
  return 0;
}

int fflush(FILE *f)
{
  int i, r = 0;
  if (f != NULL) return flush_write(f);
  if (flush_write(&__stdout) != 0) r = EOF;
  if (flush_write(&__stderr) != 0) r = EOF;
  for (i = 0; i < RT_MAX_FILES; i++) {
    if ((files[i].flags & F_INUSE) && flush_write(&files[i]) != 0) r = EOF;
  }
  return r;
}

void rt_flush_all(void)
{
  (void)fflush(NULL);
}

static int put_byte(FILE *f, int c)
{
  int size = (f == &__stderr) ? (int)sizeof(stderr_buf) : RT_BUFSIZ;
  if (!(f->flags & F_WRITE)) {
    f->flags |= F_ERR;
    return EOF;
  }
  f->buf[f->n++] = (unsigned char)c;
  if (f->n >= size || (f == &__stderr && c == '\n')) {
    if (flush_write(f) != 0) return EOF;
  }
  return (unsigned char)c;
}

static int fill(FILE *f)
{
  int left;
  if (f->flags & F_CONSOLE) rt_unsupported("reading stdin");
  f->pos += f->n;
  left = rt_swi_read(f->handle, f->buf, RT_BUFSIZ);
  f->n = RT_BUFSIZ - left;
  f->i = 0;
  if (f->n <= 0) {
    f->n = 0;
    f->flags |= F_EOF;
    return EOF;
  }
  return 0;
}

static int get_byte(FILE *f)
{
  int c;
  if (!(f->flags & F_READ)) {
    f->flags |= F_ERR;
    return EOF;
  }
  if (f->ungot != EOF) {
    c = f->ungot;
    f->ungot = EOF;
    return c;
  }
  if (f->i >= f->n && fill(f) == EOF) return EOF;
  return f->buf[f->i++];
}

/* ---- opening and closing ---------------------------------------------- */

FILE *fopen(const char *name, const char *mode)
{
  int i, h, sw, flags;
  int plus = strchr(mode, '+') != NULL;
  FILE *f = NULL;

  for (i = 0; i < RT_MAX_FILES; i++) {
    if (!(files[i].flags & F_INUSE)) {
      f = &files[i];
      break;
    }
  }
  if (f == NULL) rt_unsupported("fopen (too many open files)");
  switch (mode[0]) {
  case 'r': sw = RT_OPEN_RB; flags = F_READ; break;
  case 'w': sw = RT_OPEN_WB; flags = F_WRITE; break;
  case 'a': sw = RT_OPEN_AB; flags = F_WRITE; break;
  default:
    rt_set_errno(EINVAL);
    return NULL;
  }
  if (plus) rt_unsupported("fopen update mode");
  h = rt_swi_open(name, sw);
  if (h == -1) {
    rt_set_errno(ENOENT);
    return NULL;
  }
  init_file(f, flags, h, (unsigned char *)malloc(RT_BUFSIZ));
  if (mode[0] == 'a') f->pos = rt_swi_flen(h);
  return f;
}

int fclose(FILE *f)
{
  int r = flush_write(f);
  if (f->flags & F_CONSOLE) return r;
  if (rt_swi_close(f->handle) != 0) r = EOF;
  free(f->buf);
  f->flags = 0;
  return r;
}

FILE *fdopen(int fd, const char *mode)
{
  (void)fd;
  (void)mode;
  rt_unsupported("fdopen");
  return NULL;
}

int fileno(FILE *f)
{
  if (f == &__stdin) return 0;
  if (f == &__stdout) return 1;
  if (f == &__stderr) return 2;
  rt_unsupported("fileno");
  return -1;
}

/* ---- reading ---------------------------------------------------------- */

int fgetc(FILE *f) { return get_byte(f); }
int getc(FILE *f) { return get_byte(f); }
int (getchar)(void) { return get_byte(&__stdin); }

int ungetc(int c, FILE *f)
{
  if (c == EOF || f->ungot != EOF) return EOF;
  f->ungot = (unsigned char)c;
  f->flags &= ~F_EOF;
  return (unsigned char)c;
}

char *fgets(char *s, int n, FILE *f)
{
  int k = 0, c = 0;
  if (n <= 0) return NULL;
  while (k < n - 1 && (c = get_byte(f)) != EOF) {
    s[k++] = (char)c;
    if (c == '\n') break;
  }
  if (k == 0 && c == EOF) return NULL;
  s[k] = '\0';
  return s;
}

size_t fread(void *ptr, size_t size, size_t count, FILE *f)
{
  unsigned char *p = (unsigned char *)ptr;
  unsigned long total = (unsigned long)size * (unsigned long)count;
  unsigned long got = 0;
  int c;
  if (size == 0) return 0;
  while (got < total && (c = get_byte(f)) != EOF) p[got++] = (unsigned char)c;
  return (size_t)(got / size);
}

int feof(FILE *f) { return (f->flags & F_EOF) != 0; }
int ferror(FILE *f) { return (f->flags & F_ERR) != 0; }
void clearerr(FILE *f) { f->flags &= ~(F_EOF | F_ERR); }

long ftell(FILE *f)
{
  if (f->flags & F_CONSOLE) rt_unsupported("ftell on the console");
  if (f->flags & F_WRITE) return f->pos + f->n;
  return f->pos + f->i - (f->ungot != EOF ? 1 : 0);
}

int fseek(FILE *f, long off, int whence)
{
  long target;
  if (f->flags & F_CONSOLE) rt_unsupported("fseek on the console");
  if (flush_write(f) != 0) return -1;
  switch (whence) {
  case SEEK_SET: target = off; break;
  case SEEK_CUR: target = ftell(f) + off; break;
  case SEEK_END: target = rt_swi_flen(f->handle) + off; break;
  default:
    rt_set_errno(EINVAL);
    return -1;
  }
  if (target < 0 || rt_swi_seek(f->handle, target) != 0) {
    rt_set_errno(EINVAL);
    return -1;
  }
  f->pos = target;
  f->n = 0;
  f->i = 0;
  f->ungot = EOF;
  f->flags &= ~F_EOF;
  return 0;
}

void rewind(FILE *f)
{
  (void)fseek(f, 0L, SEEK_SET);
  clearerr(f);
}

/* ---- writing ---------------------------------------------------------- */

int fputc(int c, FILE *f) { return put_byte(f, c); }
int putc(int c, FILE *f) { return put_byte(f, c); }
int (putchar)(int c) { return put_byte(&__stdout, c); }

int fputs(const char *s, FILE *f)
{
  while (*s != '\0') {
    if (put_byte(f, (unsigned char)*s++) == EOF) return EOF;
  }
  return 0;
}

int puts(const char *s)
{
  if (fputs(s, &__stdout) == EOF) return EOF;
  return put_byte(&__stdout, '\n') == EOF ? EOF : 1;
}

size_t fwrite(const void *ptr, size_t size, size_t count, FILE *f)
{
  const unsigned char *p = (const unsigned char *)ptr;
  unsigned long total = (unsigned long)size * (unsigned long)count;
  unsigned long k;
  if (size == 0) return 0;
  for (k = 0; k < total; k++) {
    if (put_byte(f, p[k]) == EOF) break;
  }
  return (size_t)(k / size);
}

/* ---- formatted output ------------------------------------------------- */

typedef struct Sink {
  FILE *f;                 /* or NULL for a string */
  char *s;
  int count;
} Sink;

static void emit(Sink *k, int c)
{
  if (k->f != NULL) {
    (void)put_byte(k->f, c);
  } else {
    *k->s++ = (char)c;
  }
  k->count++;
}

static void emit_pad(Sink *k, int c, int n)
{
  while (n-- > 0) emit(k, c);
}

#define FL_MINUS 1
#define FL_PLUS  2
#define FL_SPACE 4
#define FL_HASH  8
#define FL_ZERO  16

/* One integer conversion, laid out as glibc does: sign or prefix, then
   zero padding to the precision (or to the width with the 0 flag), then
   the digits. */
static void emit_int(Sink *k, unsigned long u, int neg, int base, int upper,
                     int flags, int width, int prec, int conv)
{
  char digits[24];
  const char *set = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  const char *prefix = "";
  int nd = 0, zeros, pad, plen;

  if (!(prec == 0 && u == 0)) {
    do {
      digits[nd++] = set[u % (unsigned long)base];
      u /= (unsigned long)base;
    } while (u != 0);
  }
  if (conv == 'd' || conv == 'i') {
    if (neg) prefix = "-";
    else if (flags & FL_PLUS) prefix = "+";
    else if (flags & FL_SPACE) prefix = " ";
  } else if ((flags & FL_HASH) && base == 16 && nd > 0 &&
             !(nd == 1 && digits[0] == '0')) {
    prefix = upper ? "0X" : "0x";
  }
  if (conv == 'p' && nd > 0) prefix = "0x";
  zeros = prec > nd ? prec - nd : 0;
  /* %#o: the first digit must be 0. */
  if ((flags & FL_HASH) && base == 8 && zeros == 0 &&
      (nd == 0 || digits[nd - 1] != '0')) {
    zeros = 1;
  }
  plen = (int)strlen(prefix);
  pad = width - (plen + zeros + nd);
  if (pad < 0) pad = 0;
  if ((flags & FL_ZERO) && !(flags & FL_MINUS) && prec < 0) {
    zeros += pad;
    pad = 0;
  }
  if (!(flags & FL_MINUS)) emit_pad(k, ' ', pad);
  while (*prefix != '\0') emit(k, *prefix++);
  emit_pad(k, '0', zeros);
  while (nd > 0) emit(k, digits[--nd]);
  if (flags & FL_MINUS) emit_pad(k, ' ', pad);
}

static int format(Sink *k, const char *fmt, va_list ap)
{
  for (; *fmt != '\0'; fmt++) {
    int flags = 0, width = 0, prec = -1, lmod = 0;
    int c;

    if (*fmt != '%') {
      emit(k, (unsigned char)*fmt);
      continue;
    }
    fmt++;
    for (;; fmt++) {
      if (*fmt == '-') flags |= FL_MINUS;
      else if (*fmt == '+') flags |= FL_PLUS;
      else if (*fmt == ' ') flags |= FL_SPACE;
      else if (*fmt == '#') flags |= FL_HASH;
      else if (*fmt == '0') flags |= FL_ZERO;
      else break;
    }
    if (*fmt == '*') {
      width = va_arg(ap, int);
      if (width < 0) {
        flags |= FL_MINUS;
        width = -width;
      }
      fmt++;
    } else {
      while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
    }
    if (*fmt == '.') {
      fmt++;
      prec = 0;
      if (*fmt == '*') {
        prec = va_arg(ap, int);
        if (prec < 0) prec = -1;
        fmt++;
      } else {
        while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
      }
    }
    if (*fmt == 'h') {
      lmod = 'h';
      fmt++;
    } else if (*fmt == 'l') {
      lmod = 'l';
      fmt++;
      if (*fmt == 'l') rt_unsupported("printf %ll");
    } else if (*fmt == 'L') {
      rt_unsupported("printf %L");
    }
    c = *fmt;
    switch (c) {
    case 'd': case 'i': {
      long v = va_arg(ap, long);
      if (lmod == 'h') v = (short)v;
      emit_int(k, v < 0 ? 0UL - (unsigned long)v : (unsigned long)v, v < 0,
               10, 0, flags, width, prec, c);
      break;
    }
    case 'u': case 'o': case 'x': case 'X': {
      unsigned long v = va_arg(ap, unsigned long);
      if (lmod == 'h') v = (unsigned short)v;
      emit_int(k, v, 0, c == 'u' ? 10 : (c == 'o' ? 8 : 16), c == 'X',
               flags, width, prec, c);
      break;
    }
    case 'p': {
      void *v = va_arg(ap, void *);
      if (v == NULL) {
        const char *nil = "(nil)";
        int pad = width - 5;
        if (!(flags & FL_MINUS)) emit_pad(k, ' ', pad);
        while (*nil != '\0') emit(k, *nil++);
        if (flags & FL_MINUS) emit_pad(k, ' ', pad);
      } else {
        emit_int(k, (unsigned long)v, 0, 16, 0, flags & ~FL_HASH, width,
                 prec, 'p');
      }
      break;
    }
    case 'c': {
      int ch = va_arg(ap, int);
      if (!(flags & FL_MINUS)) emit_pad(k, ' ', width - 1);
      emit(k, (unsigned char)ch);
      if (flags & FL_MINUS) emit_pad(k, ' ', width - 1);
      break;
    }
    case 's': {
      const char *s = va_arg(ap, const char *);
      int len, n;
      if (s == NULL) s = (prec < 0 || prec >= 6) ? "(null)" : "";
      len = (int)strlen(s);
      if (prec >= 0 && prec < len) len = prec;
      if (!(flags & FL_MINUS)) emit_pad(k, ' ', width - len);
      for (n = 0; n < len; n++) emit(k, (unsigned char)s[n]);
      if (flags & FL_MINUS) emit_pad(k, ' ', width - len);
      break;
    }
    case '%':
      emit(k, '%');
      break;
    case 'e': case 'E': case 'f': case 'g': case 'G':
      rt_unsupported("printf floating-point conversion");
      break;
    default:
      rt_unsupported("printf conversion");
      break;
    }
  }
  return k->count;
}

int vfprintf(FILE *f, const char *fmt, va_list ap)
{
  Sink k;
  k.f = f;
  k.s = NULL;
  k.count = 0;
  return format(&k, fmt, ap);
}

int vsprintf(char *s, const char *fmt, va_list ap)
{
  Sink k;
  k.f = NULL;
  k.s = s;
  k.count = 0;
  (void)format(&k, fmt, ap);
  *k.s = '\0';
  return k.count;
}

int vprintf(const char *fmt, va_list ap)
{
  return vfprintf(&__stdout, fmt, ap);
}

int fprintf(FILE *f, const char *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfprintf(f, fmt, ap);
  va_end(ap);
  return r;
}

int printf(const char *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfprintf(&__stdout, fmt, ap);
  va_end(ap);
  return r;
}

int sprintf(char *s, const char *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vsprintf(s, fmt, ap);
  va_end(ap);
  return r;
}

/* Norcroft calls these names when the format string has no
   floating-point conversion. */
int _fprintf(FILE *f, const char *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfprintf(f, fmt, ap);
  va_end(ap);
  return r;
}

int _printf(const char *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfprintf(&__stdout, fmt, ap);
  va_end(ap);
  return r;
}

int _sprintf(char *s, const char *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vsprintf(s, fmt, ap);
  va_end(ap);
  return r;
}

int sscanf(const char *s, const char *fmt, ...)
{
  (void)s;
  (void)fmt;
  rt_unsupported("sscanf");
  return EOF;
}

/* ---- errors ----------------------------------------------------------- */

/* glibc's messages for the errno values this runtime sets. */
char *strerror(int e)
{
  static char buf[32];
  switch (e) {
  case 0: return "Success";
  case ENOENT: return "No such file or directory";
  case EBADF: return "Bad file descriptor";
  case EACCES: return "Permission denied";
  case EEXIST: return "File exists";
  case ENOTDIR: return "Not a directory";
  case EINVAL: return "Invalid argument";
  case EDOM: return "Numerical argument out of domain";
  case ERANGE: return "Numerical result out of range";
  default:
    sprintf(buf, "Unknown error %d", e);
    return buf;
  }
}

void perror(const char *s)
{
  if (s != NULL && *s != '\0') fprintf(&__stderr, "%s: ", s);
  fprintf(&__stderr, "%s\n", strerror(__rt_errno));
}
