/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A test's button presses, at the frames where they land (inputcheck.py).
 * The disc and the PC run the same ones. Plain C89 with no 3DO calls. */
#ifndef REPLAY_H
#define REPLAY_H

/* The text is numbers: the level, the priority, the speed, live.h's
 * 8 options, and then four for each
 * thing to do, in order: the frame, REPLAY_ kind, and two more. */
#define REPLAY_BUTTONS 0         /* cursor.h's, down for 2 blanks */
#define REPLAY_TAKE 1            /* a tool, as the tools' screen takes one */
#define REPLAY_ASK 2             /* a request of live.h's: kind, arg */

extern int replay_level, replay_priority, replay_speed, replay_options[];
/* text stays in use. */
void replay_read(const char *text, long size);
/* What is due after this many frames. */
void replay_frame(int done);
/* If set, gets each request. */
extern void (*replay_show)(int kind, int arg);

#endif
