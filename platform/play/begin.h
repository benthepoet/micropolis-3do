/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The title, the Start screen, its list of cities, a scenario's briefing, and
 * how it ended (docs/INTERFACE.md, 00 to 02, 14, 18 and 20): what the buttons do
 * on them, and their files. They call nothing in the core (docs/STUB_SPEC.md, section 5).
 *
 * The display's task draws them and takes the buttons. The city's task, which
 * holds meanwhile, reads the disc for them: bg_serve and bg_used are its. A
 * map that is on the screen is the file that the game then starts with, so it
 * has been read whole and checked by then.
 */
#ifndef BEGIN_H
#define BEGIN_H

#include "types.h"
#include "graphics.h"

#define BG_NONE 0
#define BG_TITLE 1
#define BG_START 2
#define BG_CITIES 3
#define BG_BRIEF 4
#define BG_WON 5                     /* A goes back to the city */
#define BG_LOST 6                    /* and here to the Start screen */

#define CITY_BYTES 27120L            /* every city's and scenario's file */

/* The one that is there now. */
int bg_screen(void);
/* Shows one, or none. way_back: there is a game that B goes back to. */
void bg_open(int screen, int way_back);
/* The buttons that went down. Returns LIVE_PLACE's arg if a game is to start,
 * and BG_NOTHING or BG_LEFT if not. Both a game and BG_LEFT close it. */
#define BG_NOTHING (-1)
#define BG_LEFT (-2)
int bg_buttons(u32 pressed);
/* A counts only after this many calls with a new screen there, about 0.4
 * seconds. Otherwise a second tap on "Another city" would start a new one. */
#define BG_LOOKS 12
/* Blanks from one call to the next. */
#define BG_BLANKS 2
/* On BG_WON and BG_LOST, which come when the player doesn't expect them and may
 * be building. A second. */
#define BG_LOOKS_END 30
/* Draws all of it, if something has changed since this screen had it. Call it
 * for the two screens in turn. Returns 0 if there was nothing to do. */
int bg_draw(Item bitmap);
/* 1 if the next bg_draw needs the city's view on the bitmap, without the HUD. */
int bg_behind(void);

/* Reads what is wanted now. Returns 1 if it did anything. */
int bg_serve(void);
/* The game that was chosen has started. */
void bg_used(void);

#endif
