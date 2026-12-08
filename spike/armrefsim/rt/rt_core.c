/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARMulator refsim runtime: startup, exit, errno, environment, signals
 * and assert.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/time.h>
#include <fcntl.h>
#include "rt.h"

extern int main(int argc, char **argv);
extern int __wrap_gettimeofday(struct timeval *tv, void *tz);

/* Stack below the top of memory; the heap ends here. */
#define RT_STACK_BYTES (512L * 1024L)
#define RT_MAX_ARGS 64

/* errno: Norcroft's <errno.h> names `volatile int __errno`; the posix
   shim maps errno in the sources to __rt_errno (posix/fcntl.h). Keep
   them equal. */
volatile int __errno;
int __rt_errno;

void rt_set_errno(int e)
{
  __errno = e;
  __rt_errno = e;
}

void rt_console(const char *s)
{
  rt_swi_write0(s);
}

static void rt_console_num(long n)
{
  char buf[16];
  int i = 15;
  int neg = n < 0;
  unsigned long u = neg ? 0UL - (unsigned long)n : (unsigned long)n;
  buf[i] = '\0';
  do {
    buf[--i] = (char)('0' + (int)(u % 10UL));
    u /= 10UL;
  } while (u != 0UL);
  if (neg) buf[--i] = '-';
  rt_console(buf + i);
}

/* ---- exit ------------------------------------------------------------- */

#define RT_MAX_ATEXIT 8
static void (*atexit_fns[RT_MAX_ATEXIT])(void);
static int atexit_count = 0;

int atexit(void (*fn)(void))
{
  if (atexit_count >= RT_MAX_ATEXIT) return -1;
  atexit_fns[atexit_count++] = fn;
  return 0;
}

/* The exit status is printed on the console as "rt: exit N"; the
   Demon SWI_Exit has no status. The compare script reads that line. */
static void rt_halt(int status)
{
  rt_console("rt: exit ");
  rt_console_num((long)status);
  rt_console("\n");
  for (;;) rt_swi_exit();
}

void exit(int status)
{
  while (atexit_count > 0) {
    atexit_fns[--atexit_count]();
  }
  rt_flush_all();
  rt_halt(status);
}

void _exit(int status)
{
  rt_flush_all();
  rt_halt(status);
}

/* glibc's abort raises SIGABRT; the shell reports status 134. */
void abort(void)
{
  rt_console("rt: abort\n");
  rt_flush_all();
  rt_halt(134);
}

void rt_unsupported(const char *name)
{
  rt_console("rt: unsupported runtime call: ");
  rt_console(name);
  rt_console("\n");
  rt_flush_all();
  rt_halt(3);
}

/* Called from rt_arm.s. x86 raises SIGFPE (status 136). */
void rt_divide_by_zero(void)
{
  rt_console("rt: integer division by zero\n");
  rt_flush_all();
  rt_halt(136);
}

/* Norcroft's assert() calls __assert(expr, file, line). */
void __assert(const char *expr, const char *file, int line)
{
  rt_console("rt: assertion failed: ");
  rt_console(expr);
  rt_console(" at ");
  rt_console(file);
  rt_console(":");
  rt_console_num((long)line);
  rt_console("\n");
  rt_flush_all();
  rt_halt(134);
}

/* ---- environment ------------------------------------------------------ */

#define RT_MAX_ENV 32
static char *env_table[RT_MAX_ENV + 1];
char **environ = env_table;

static int env_find(const char *name, size_t len)
{
  int i;
  for (i = 0; env_table[i] != NULL; i++) {
    if (strncmp(env_table[i], name, len) == 0 && env_table[i][len] == '=')
      return i;
  }
  return -1;
}

char *getenv(const char *name)
{
  int i = env_find(name, strlen(name));
  return i < 0 ? NULL : env_table[i] + strlen(name) + 1;
}

int setenv(const char *name, const char *value, int overwrite)
{
  size_t len = strlen(name);
  int i = env_find(name, len);
  char *s;

  if (len == 0 || strchr(name, '=') != NULL) {
    rt_set_errno(EINVAL);
    return -1;
  }
  if (i >= 0 && !overwrite) return 0;
  s = (char *)malloc(len + strlen(value) + 2);
  if (s == NULL) return -1;
  strcpy(s, name);
  s[len] = '=';
  strcpy(s + len + 1, value);
  if (i < 0) {
    for (i = 0; env_table[i] != NULL; i++) {
    }
    if (i >= RT_MAX_ENV) rt_unsupported("setenv (table full)");
    env_table[i + 1] = NULL;
  }
  env_table[i] = s;
  return 0;
}

/* ---- signals: recorded, never delivered ------------------------------ */

void __SIG_DFL(int sig) { (void)sig; }
void __SIG_ERR(int sig) { (void)sig; }
void __SIG_IGN(int sig) { (void)sig; }

#define RT_NSIG 32
static void (*sig_handlers[RT_NSIG])(int);

void (*signal(int sig, void (*fn)(int)))(int)
{
  void (*old)(int);
  if (sig <= 0 || sig >= RT_NSIG) {
    rt_set_errno(EINVAL);
    return __SIG_ERR;
  }
  old = sig_handlers[sig] != NULL ? sig_handlers[sig] : __SIG_DFL;
  sig_handlers[sig] = fn;
  return old;
}

/* ---- clock: the headless layer's virtual clock ----------------------- */

/* The gcc reference wraps gettimeofday at link time (--wrap). Here the
   runtime's gettimeofday is the wrapper. */
int gettimeofday(struct timeval *tv, void *tz)
{
  return __wrap_gettimeofday(tv, tz);
}

/* ---- startup ---------------------------------------------------------- */

/* Called from rt_arm.s with the semihosted command line ("image args"),
   the end of the image and the top of memory. One runtime option,
   --rt-stdout=PATH, sends stdout to a host file so the trace isn't mixed
   with console messages; it is removed before main sees argv. */
void rt_entry(char *cmdline, char *heap_base, char *mem_top)
{
  static char *argv[RT_MAX_ARGS + 1];
  static char line[1024];
  const char *stdout_path = NULL;
  int argc = 0;
  char *p;

  rt_heap_init(heap_base, mem_top - RT_STACK_BYTES);

  strncpy(line, cmdline, sizeof(line) - 1);
  line[sizeof(line) - 1] = '\0';
  p = line;
  for (;;) {
    while (*p == ' ') p++;
    if (*p == '\0') break;
    if (argc >= RT_MAX_ARGS) rt_unsupported("too many arguments");
    argv[argc] = p;
    while (*p != '\0' && *p != ' ') p++;
    if (*p == ' ') *p++ = '\0';
    if (strncmp(argv[argc], "--rt-stdout=", 12) == 0) {
      stdout_path = argv[argc] + 12;
    } else {
      argc++;
    }
  }
  argv[argc] = NULL;

  rt_stdio_init(stdout_path);
  exit(main(argc, argv));
}
