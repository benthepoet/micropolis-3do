/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * What the core needs from the platform: the seams of
 * docs/FUNCTION_MAP.md. Whoever links the core provides these. */
#ifndef PLATFORM_API_H
#define PLATFORM_API_H

/* Where a comment below says that the platform calls a core function because
 * the original's script does, it calls Kick straight after it if the
 * script's command does. Most of them do (SIMCMD_CALL_KICK in w_sim.c), and
 * the core function of the same name doesn't. Kick sets UpdateDelayed,
 * which is hashed, and queues an update. */

/* Stands in for the clock when the random-number generator is seeded:
 * the script's seed in a test, a varying number in play. */
int SeedValue(void);

/* Files. FileOpen's mode is fopen's, "r" or "w"; it returns null if it can't.
 * FileSize leaves the file at its start. FileRead and FileWrite move len
 * items of size bytes, as they are, and return how many were moved whole.
 * FileError is the text of the last file error, or "". */
void *FileOpen(const char *name, const char *mode);
int FileClose(void *f);
long FileSize(void *f);
int FileRead(void *buf, int size, int len, void *f);
int FileWrite(const void *buf, int size, int len, void *f);
const char *FileError(void);

/* The folder the scenarios are in, the platform's to set. */
extern char *ResourceDir;

/* Memory, cleared to zero. The core asks for the same blocks in the same
 * order as the original, and never checks for failure, so the platform
 * must stop with a message if there isn't enough. Every block starts at a
 * multiple of 4. */
void *MemAllocZero(int size);

/* The same, but not cleared. MemFree takes back what MemAlloc gave. */
void *MemAlloc(int size);
void MemFree(void *p);

/* The virtual clock (docs/TIMEBASE.md, section 3), where the original
 * reads gettimeofday: whole seconds and microseconds. */
void ClockNow(long *sec, long *usec);

/* Jobs the original hands to Tk. When the job comes due, the platform calls
 * the core function named here. */
#define CLOCK_START_TIMER	1	/* ReallyStartMicropolisTimer */
#define CLOCK_DELAYED_UPDATE	2	/* DelayedUpdate */
#define CLOCK_STOP_EARTHQUAKE	3	/* StopEarthquake */
#define CLOCK_SIM_TIMER		4	/* MicropolisTimerProc */

/* Tk_DoWhenIdle: run the job once, when no frame or event is waiting.
 * Queued jobs run in the order they were queued. */
void ClockIdle(int job);

/* Tk_CancelIdleCall: take the job out of the idle queue, if it is there. */
void ClockIdleCancel(int job);

/* Tk_CreateTimerHandler: run the job once, usec microseconds of virtual
 * time from now. Gives the timer's token, never 0. */
int ClockTimer(long usec, int job);

/* Tk_DeleteTimerHandler: cancel the timer with this token (from
 * ClockTimer). A token of 0 cancels nothing: DoEarthQuake and
 * StopEarthquake pass it. */
void ClockCancel(int token);

/* The bytes of res/stri.<id>, as the original reads them (GetResource and
 * ResourceSize). The same writable buffer for every call with one id: the
 * core writes into it. *size is its length. */
char *StringData(long id, long *size);

/* fprintf(stderr, text): a warning, for a debug build to show. */
void DebugPrint(const char *text);

/* The interface's commands (docs/STUB_SPEC.md). Each is logged with the
 * original's text, given here. */

/* UIInitializeSound */
void UIInitializeSound(void);

/* A city or scenario is starting, was loaded, made or saved, or was not.
 * What each does to the core is in docs/STUB_SPEC.md, sections 5 and 11.
 * UIPlayNewCity, UIStartLoad, UIStartScenario and, during play,
 * UIDidLoadCity start the game; UIDidntLoadCity clears the map (FillMap(0),
 * then UpdateMaps and Kick); UIDidGenerateNewCity runs sim_update. */
void UIPlayNewCity(void);
void UIReallyStartGame(void);
void UIStartLoad(void);
void UIStartScenario(int scenario);
void UIDidGenerateNewCity(void);
void UIDidLoadScenario(void);
void UIDidLoadCity(void);
void UIDidntLoadCity(const char *msg);
void UISaveCityAs(void);
void UIDidSaveCity(void);
void UIDidntSaveCity(const char *msg);

/* UIShutDownSound (never called) */
void UIShutDownSound(void);

/* UIStartSound channel id: a sound that goes on until UIStopSound id. */
void UIStartSound(const char *channel, const char *id);

/* UIStopSound id */
void UIStopSound(const char *id);

/* UISoundOff: every sound stops. */
void UISoundOff(void);

/* UINewGame
 * The platform sets its OldBudget to 0, calls InitGame and Kick, erases the
 * chalk from sim->overlay, gives the views their starting values, runs the
 * idle jobs, and calls UpdateMaps and Kick, in that order (section 11; the
 * exact calls are UINewGame's in ref/patches/headless/headless.tcl, and
 * of the views' commands Pan and MapState Kick too). So one update is waiting afterwards. */
void UINewGame(void);

/* sim_init's own start of the platform: the graphs' pictures and the map
 * views' drawing (the original's initGraphs and setUpMapProcs). */
void PlatformInit(void);

/* UIMakeSound "channel" "id"
 * An id may end in options, such as "HonkHonk-Low -speed 80". In
 * "Monster -speed [MonsterSpeed]" the speed is Rand(40) + 70, and the
 * platform must call Rand for it even if it plays nothing (section 9). */
void UIMakeSound(const char *channel, const char *id);

/* UISetSpeed speed */
void UISetSpeed(int speed);

/* UISetGameLevel level */
void UISetGameLevel(int level);

/* UISetCityName {name} */
void UISetCityName(const char *name);

/* UISetFunds {text}
 * The text is "Funds: " and the amount as makeDollarDecimalStr gives it. */
void UISetFunds(const char *text);

/* UISetDate {text} month year
 * The text is the month's name and the year, as "Jan 1900". */
void UISetDate(const char *text, int month, int year);

/* UISetDemand r c i */
void UISetDemand(int r, int c, int i);

/* UISetOptions autoBudget autoGo autoBulldoze disasters sound animation
 * messages notices: each 0 or 1. */
void UISetOptions(int a, int b, int c, int d, int e, int f, int g, int h);

/* UIUpdateBudget */
void UIUpdateBudget(void);

/* UIShowBudgetAndWait: returns at once (docs/STUB_SPEC.md section 3). The
 * platform calls Pause, UpdateBudget and UpdateBudgetWindow, each with
 * Kick. */
void UIShowBudgetAndWait(void);

/* UISetBudget {flow} {previous} {current} {collected} {tax} */
void UISetBudget(const char *flow, const char *previous,
                 const char *current, const char *collected, int tax);

/* UISetBudgetValues {roadGot} {roadWant} roadPercent {policeGot}
 * {policeWant} policePercent {fireGot} {fireWant} firePercent */
void UISetBudgetValues(const char *roadGot, const char *roadWant, int road,
                       const char *policeGot, const char *policeWant,
                       int police, const char *fireGot,
                       const char *fireWant, int fire);

struct SimView;

/* DrawGraphs: the platform redraws the graphs from ResHis and the other
 * histories (the original's doAllGraphs). It changes no core state. */
void DrawGraphs(void);

/* UIDidTool<name> <view> x y: a tool was used on the map. view is the
 * core's SimView, which the platform names; the core makes no call when
 * there is none, as for a bus. */
void UIDidTool(const char *name, const void *view, int x, int y);

/* UIShowZoneStatus {what} {density} {value} {crime} {pollution} {growth}
 * x y: the query tool's report on a tile, as texts from res/stri.219 and
 * stri.202. */
void UIShowZoneStatus(const char *str, const char *s0, const char *s1,
                      const char *s2, const char *s3, const char *s4,
                      int x, int y);

/* UISetToolState <view> state: the view's tool changed. view is the core's
 * SimView, which the platform names. */
void UISetToolState(const void *view, int state);

/* UIMakeSoundOn <view> "channel" "id": a sound on a view, such as a tool's
 * refusal. view is the core's SimView, which the platform names. */
void UIMakeSoundOn(const void *view, const char *channel, const char *id);

/* DoPendTool <view> tool x y: another player must vote on the tool
 * (STUB_SPEC, section 7). Not reached with one player. */
void DoPendTool(const void *view, int tool, int x, int y);

/* The map pixel under the point x, y of the view, as the original's
 * ViewToPixelCoords works it out: clamped to the map and to the tiles the
 * view shows. Scripts record tools at this layer. */
void ViewPixel(const void *view, int x, int y, int *outx, int *outy);

/* The view must be drawn again soon (the original's EventuallyRedrawView).
 * It changes no core state. */
void ViewRedraw(const void *view);

/* Forget a ViewRedraw that hasn't been served (CancelRedrawView): the
 * core is about to update the view itself. */
void ViewRedrawCancel(const void *view);

/* A view is new: show it (the original's FindXDisplay, IncRefDisplay,
 * GetPixmaps and DoResizeView). class is the original's Editor_Class or
 * Map_Class. The platform sets the view's w_width and w_height to w and
 * h, or to the size of its own screen. For an editor the original also
 * calls RedrawMaps here (DoAdjustPan), which sets sim_skip and the maps'
 * skip to 0; at the start of the program they are 0 already. */
void ViewInit(struct SimView *view, int class, int w, int h);

/* DoUpdateEditor's and DoUpdateMap's drawing, once for each update of a
 * visible view. redraw is 0 if the picture drawn last time still holds.
 * dx and dy are how far the screen has shaken, in pixels. The platform
 * draws what it likes, when it likes (docs/STUB_SPEC.md, section 7), and
 * changes nothing in the core. */
void DrawEditor(const void *view, int redraw, int dx, int dy);
void DrawMap(const void *view, int redraw, int dx, int dy);

/* The end of a screen update that the original sends to the display. */
void ShowFrame(void);

/* UISetMapState <view> state: what a map view shows. view is the core's
 * SimView, which the platform names. */
void UISetMapState(const void *view, int state);

/* A new chalk line, from the platform's free list or a new block of
 * MemAlloc's (the original's NewInk, then StartInk): next null, color
 * white, length 1 with its first point at x, y, and left, right, top,
 * bottom, last_x and last_y at x, y. A line taken from the free list
 * keeps its other fields. The core then sets x, y and color. */
struct Ink *InkStart(int x, int y);

/* The original's AddInk: the line goes on to x, y, and the platform
 * redraws the views it crosses. */
void InkAdd(struct Ink *ink, int x, int y);

/* The original's FreeInk: the line goes on the platform's free list, for
 * InkStart to use again. The core has already unlinked it. */
void InkErase(struct Ink *ink);

/* UISetEvaluation {changed} {score} {problem0} .. {problem3} {votes0} ..
 * {votes3} {population} {delta} {assessed} {class} {level} {yes} {no}
 * {title}: the evaluation screen's eighteen texts, in that order. */
void UISetEvaluation(const char *changed, const char *score,
                     const char *ps0, const char *ps1, const char *ps2,
                     const char *ps3, const char *pv0, const char *pv1,
                     const char *pv2, const char *pv3, const char *pop,
                     const char *delta, const char *assessed_dollars,
                     const char *cityclass, const char *citylevel,
                     const char *goodyes, const char *goodno,
                     const char *title);

/* UIPopUpMessage {text} (never called) */
void UIPopUpMessage(const char *text);

/* UISetMessage {text} */
void UISetMessage(const char *text);

/* UIAutoGoto x y
 * The editor's own auto-goto starts off, and then this does nothing
 * (section 7). */
void UIAutoGoto(int x, int y);

/* UIShowPicture id */
void UIShowPicture(int id);

/* UILoseGame
 * The platform calls Pause and Kick (section 4). */
void UILoseGame(void);

/* UIWinGame (never called) */
void UIWinGame(void);

/* UIEarthQuake */
void UIEarthQuake(void);

/* DropFireBombs
 * The platform calls FireBomb at once, then again 300, 600 and 900 ms of
 * virtual time later (section 11). */
void DropFireBombs(void);

#endif
