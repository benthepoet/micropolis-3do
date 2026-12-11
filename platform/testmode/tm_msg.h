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

typedef struct {
  long kind;
  long frame;
  char text[TM_TEXT + 1];
} TmPacket;

#endif
