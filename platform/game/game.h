/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The part of the platform that the simulation can notice: the virtual
 * clock, the call log, and what the original's Tcl scripts do when the
 * player or the core calls them (docs/STUB_SPEC.md). Strict C89 with no
 * 3DO or OS calls, so the PC and the 3DO run the same code. What is left
 * to each host (files, memory, strings, the seed) is in
 * platform/runner/host.c for the script runner. */
#ifndef GAME_H
#define GAME_H

/* The host's: stops the program and shows the message. */
void GameFatal(const char *msg);

/* calls.c: the call log. CallLog takes one UI call with the original's
 * text; Call formats it first. CallHash is the hash of every call so far
 * (docs/SCRIPT_FORMAT.md, section 5). CallShow, if set, also gets each
 * text. */
extern unsigned long CallHash;
extern void (*CallShow)(const char *text);
void CallLog(const char *text);
void Call(const char *format, ...);

/* clock.c: the virtual clock (docs/TIMEBASE.md, section 3). */
/* A job of the platform's own, beside platform_api.h's CLOCK_ jobs. */
#define CLOCK_FIRE_BOMB 100
/* Tcl's "update": runs idle jobs until none is left. */
void ClockSettle(void);
/* One step of the event loop: a timer that is due, else the idle jobs,
 * else the next timer, moving the clock to it. Returns 0 if nothing is
 * left to do: the game is paused and waits for the player. */
int ClockStep(void);

/* view.c: the editor view's place on the map, for the tools. */
typedef struct EditorPlace {
    int tile_x, tile_y;           /* the first tile shown */
    int tile_width, tile_height;  /* how many are */
    int m_width, m_height;        /* the most pixels it can show */
    int tool_x_const, tool_y_const;  /* a constrained drag, or -1 */
} EditorPlace;
extern EditorPlace editor_place;
struct SimView;
extern struct SimView *editor_view, *map_view;
/* The editor's size in pixels: 256x256, as the reference's. A host with a
 * screen sets the size it shows, before StartGame, so that a tool can
 * reach every tile on it (docs/STUB_SPEC.md, section 7). */
extern int editor_w, editor_h;
/* How far the screen has shaken, in pixels, at the editor's last update:
 * the core's own random steps, 0 unless there is an earthquake. */
extern int editor_shake_x, editor_shake_y;
void EditorMake(void);
void MapMake(void);
void EditorPan(int x, int y);
void EditorLook(int x, int y);
void EditorConstrain(int x, int y);
void EraseOverlay(void);

/* game.c: what the player can do. Each is one of the original's UI
 * procedures, named beside its definition. */
/* StartGame is main and tk_main's start, after Startup, StartupGameLevel
 * and StartupName are set. Startup is a scenario, a city or a new city,
 * never 0: the views are made only if a game starts (section 5). */
void StartGame(void);
/* Another game after the first, from the player's menu (docs/STUB_SPEC.md,
 * section 5). path must be writable: LoadCity cuts its ending off. The
 * caller has checked that the file is there and whole. */
void GameLoadCity(char *path);
void GameLoadScenario(int scenario);
/* Level 0 to 2, easy to hard. */
void GameNewCity(int level);
void GameSetTool(int state);
void GamePan(int x, int y);
void GameToolDown(int constrain, int x, int y);
void GameToolDrag(int x, int y);
void GameToolUp(int x, int y);
void GamePriority(int priority);
int GamePriorityNow(void);       /* as last chosen */
void GameSpeed(int speed);
void GameTogglePause(void);
void GameMonster(void);
/* The editor's own auto-goto, not the core's autoGo. */
void GameEditorAutoGoto(int on);
int GameAutoGoto(void);
/* The budget screen (docs/STUB_SPEC.md, section 3). */
extern int budget_open;
void BudgetOpen(void);
void BudgetContinue(void);
void BudgetReset(void);
void BudgetCancel(void);
/* Set when a scenario is lost: that game can't go on (section 4). Only
 * another game clears it. */
extern int game_lost;
/* How often the notice of a scenario won has been shown. */
extern int game_wins;

#endif
