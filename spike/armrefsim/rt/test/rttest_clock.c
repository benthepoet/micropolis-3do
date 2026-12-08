/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * rttest links the runtime without the headless layer, whose
 * tk_events.c supplies the clock rt_core.c's gettimeofday calls.
 */
#include <sys/time.h>

int __wrap_gettimeofday(struct timeval *tv, void *tz)
{
  (void)tz;
  tv->tv_sec = 0;
  tv->tv_usec = 0;
  return 0;
}
