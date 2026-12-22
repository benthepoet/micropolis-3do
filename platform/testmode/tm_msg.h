/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Test mode: what the runner task (tm_child.c) sends the launcher
 * (tm_launch.c). Each packet goes by reference in a Portfolio message;
 * the runner waits for the reply before it touches the packet again, so
 * the launcher reads it in place.
 */
#ifndef TM_MSG_H
#define TM_MSG_H

#define TM_PORT_NAME "micropolis-test"
#define TM_TEXT 120              /* longest line kept; script lines are <= 120 */

#define TM_FRAME 1               /* a frame is starting: frame = its number */
#define TM_LINE  2               /* a console line, without its newline */
#define TM_TIMES 3               /* the run is over: the times below */

/* What is timed: the 16 phases of a simulation step (docs/TIMEBASE.md),
   then the tiles' animation. Not the state hash, nor these messages. */
#define TM_PARTS 17
#define TM_ANIMATE 16
typedef struct {
  unsigned long count, sum, worst;       /* microseconds */
} TmTime;

typedef struct {
  long kind;
  long frame;
  long city_time, year, funds, population;   /* with TM_FRAME */
  char text[TM_TEXT + 1];
  TmTime times[TM_PARTS];
} TmPacket;

#endif
