/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platform's side of core/platform_api.h, for the comparison. The
 * seeds are in seed.c, with the case that sets them. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compare.h"
#include "../../core/sim.h"
#include "../../core/platform_api.h"

extern void *cmp_port_malloc(unsigned int n);
extern void *cmp_port_calloc(unsigned int n, unsigned int size);
extern void cmp_port_free(void *p);

extern short ref_Rand(short), Rand(short);
extern int ref_FireBomb(void);
extern void FireBomb(void);
extern int ref_Pause(void);
extern void Pause(void);
extern int ref_UpdateBudget(void), ref_UpdateBudgetWindow(void);
extern void UpdateBudget(void), UpdateBudgetWindow(void);
extern short *ref_Map[WORLD_X];
extern int ref_InitGame(void), ref_sim_update(void), ref_Kick(void);
extern void sim_update(void);
extern int SimCmdFill(int);
extern void ref_UpdateMaps(void);

/* What the original's UI calls do to its state (docs/STUB_SPEC.md): a
 * monster's roar draws its speed, DropFireBombs drops the first bomb at
 * once (the other three come on the clock, which no case moves), and
 * losing a scenario pauses, and the budget screen pauses and brings its
 * figures up to date (section 3; remembering the funding is the
 * platform's own and changes nothing here). A new game runs InitGame and
 * UpdateMaps; the chalk, the views' starting values and the idle jobs are
 * left to the script suite. A generated city runs sim_update, and one that
 * can't be loaded clears the map and calls UpdateMaps. The calls that start
 * the game (UIPlayNewCity, UIStartLoad, UIStartScenario, UIDidLoadCity) are
 * left to the script suite too. Each of these is a script's command, and
 * all but FireBomb, sim_update and the clearing also call Kick. UIAutoGoto
 * does nothing: the editor's own auto-goto starts off (section 7). */
void
cmp_ui_effect(const char *text)
{
    if (strstr(text, "[MonsterSpeed]"))
        ref_Rand(40);
    if (strcmp(text, "DropFireBombs") == 0)
        ref_FireBomb();
    if (strcmp(text, "UILoseGame") == 0) {
        ref_Pause();
        ref_Kick();
    }
    if (strcmp(text, "UINewGame") == 0) {
        ref_InitGame();
        ref_Kick();
        ref_UpdateMaps();
        ref_Kick();
    }
    if (strcmp(text, "UIDidGenerateNewCity") == 0)
        ref_sim_update();
    if (strncmp(text, "UIDidntLoadCity ", 16) == 0) {
        int x, y;

        for (x = 0; x < WORLD_X; x++)
            for (y = 0; y < WORLD_Y; y++)
                ref_Map[x][y] = 0;
        ref_UpdateMaps();
        ref_Kick();
    }
    if (strcmp(text, "UIShowBudgetAndWait") == 0) {
        ref_Pause();
        ref_Kick();
        ref_UpdateBudget();
        ref_Kick();
        ref_UpdateBudgetWindow();
        ref_Kick();
    }
}

void
UIInitializeSound(void)
{
    cmp_ui("UIInitializeSound");
}

void
UIMakeSound(const char *channel, const char *id)
{
    char text[256];

    sprintf(text, "UIMakeSound \"%s\" \"%s\"", channel, id);
    cmp_ui(text);
    if (strstr(id, "[MonsterSpeed]"))
        Rand(40);
}

void
UIPlayNewCity(void)
{
    cmp_ui("UIPlayNewCity");
}

void
UIReallyStartGame(void)
{
    cmp_ui("UIReallyStartGame");
}

void
UIStartLoad(void)
{
    cmp_ui("UIStartLoad");
}

void
UIDidLoadScenario(void)
{
    cmp_ui("UIDidLoadScenario");
}

void
UIDidLoadCity(void)
{
    cmp_ui("UIDidLoadCity");
}

void
UISaveCityAs(void)
{
    cmp_ui("UISaveCityAs");
}

void
UIDidSaveCity(void)
{
    cmp_ui("UIDidSaveCity");
}

void
UIStartScenario(int scenario)
{
    char text[64];

    sprintf(text, "UIStartScenario %d", scenario);
    cmp_ui(text);
}

void
UIDidGenerateNewCity(void)
{
    cmp_ui("UIDidGenerateNewCity");
    sim_update();
}

void
UIDidntLoadCity(const char *msg)
{
    char text[1200];

    sprintf(text, "UIDidntLoadCity {%s}", msg);
    cmp_ui(text);
    SimCmdFill(0);
    UpdateMaps();
    Kick();
}

void
UIDidntSaveCity(const char *msg)
{
    char text[1200];

    sprintf(text, "UIDidntSaveCity {%s}", msg);
    cmp_ui(text);
}

/* Files: the PC's own, as the original uses them. */
char *ResourceDir;

void *
FileOpen(const char *name, const char *mode)
{
    return fopen(name, mode);
}

int
FileClose(void *f)
{
    return fclose((FILE *)f);
}

long
FileSize(void *f)
{
    long size;

    fseek((FILE *)f, 0L, SEEK_END);
    size = ftell((FILE *)f);
    fseek((FILE *)f, 0L, SEEK_SET);
    return size;
}

int
FileRead(void *buf, int size, int len, void *f)
{
    return (int)fread(buf, size, len, (FILE *)f);
}

int
FileWrite(const void *buf, int size, int len, void *f)
{
    return (int)fwrite(buf, size, len, (FILE *)f);
}

const char *
FileError(void)
{
    return errno ? strerror(errno) : "";
}

void
UIShutDownSound(void)
{
    cmp_ui("UIShutDownSound");
}

void
UIStartSound(const char *channel, const char *id)
{
    char text[256];

    sprintf(text, "UIStartSound %s %s", channel, id);
    cmp_ui(text);
}

void
UIStopSound(const char *id)
{
    char text[256];

    sprintf(text, "UIStopSound %s", id);
    cmp_ui(text);
}

void
UISoundOff(void)
{
    cmp_ui("UISoundOff");
}

void
UINewGame(void)
{
    cmp_ui("UINewGame");
    InitGame();
    Kick();
    UpdateMaps();
    Kick();
}

int cmp_platform_inits;

void
PlatformInit(void)
{
    cmp_platform_inits++;
}

void
UIEarthQuake(void)
{
    cmp_ui("UIEarthQuake");
}

void
DropFireBombs(void)
{
    cmp_ui("DropFireBombs");
    FireBomb();
}

void
UISetDate(const char *text, int month, int year)
{
    char line[512];

    sprintf(line, "UISetDate {%s} %d %d", text, month, year);
    cmp_ui(line);
}

void
UISetDemand(int r, int c, int i)
{
    char text[64];

    sprintf(text, "UISetDemand %d %d %d", r, c, i);
    cmp_ui(text);
}

void
UISetOptions(int a, int b, int c, int d, int e, int f, int g, int h)
{
    char text[64];

    sprintf(text, "UISetOptions %d %d %d %d %d %d %d %d",
            a, b, c, d, e, f, g, h);
    cmp_ui(text);
}

void
UIUpdateBudget(void)
{
    cmp_ui("UIUpdateBudget");
}

void
UIShowBudgetAndWait(void)
{
    cmp_ui("UIShowBudgetAndWait");
    Pause();
    Kick();
    UpdateBudget();
    Kick();
    UpdateBudgetWindow();
    Kick();
}

void
UISetBudget(const char *flow, const char *previous, const char *current,
            const char *collected, int tax)
{
    char text[1024];

    sprintf(text, "UISetBudget {%s} {%s} {%s} {%s} {%d}",
            flow, previous, current, collected, tax);
    cmp_ui(text);
}

void
UISetBudgetValues(const char *roadGot, const char *roadWant, int road,
                  const char *policeGot, const char *policeWant, int police,
                  const char *fireGot, const char *fireWant, int fire)
{
    char text[1024];

    sprintf(text, "UISetBudgetValues {%s} {%s} %d {%s} {%s} %d {%s} {%s} %d",
            roadGot, roadWant, road, policeGot, policeWant, police,
            fireGot, fireWant, fire);
    cmp_ui(text);
}

/* The original names the view by its Tk window's path. A case that passes
 * a view names it here, for the port's: cmp_view is named cmp_view_name.
 * Any other view is "?". */
const void *cmp_view;
const char *cmp_view_name;
/* A second editor, for the cases that have two. */
const void *cmp_view2;
const char *cmp_view2_name;

/* Two map views, for the cases of the screen's update (screen.c). */
const void *cmp_map[2];
const char *cmp_map_name[2];

/* Whether each view waits to be drawn (the original's
 * VIEW_REDRAW_PENDING): the two editors, then the two maps. */
int cmp_pending[4];

static int
view_index(const void *view)
{
    return view == NULL ? -1 : view == cmp_view ? 0 : view == cmp_view2 ? 1 :
        view == cmp_map[0] ? 2 : view == cmp_map[1] ? 3 : -1;
}

static const char *
view_name(const void *view)
{
    if (view_index(view) >= 2)
        return cmp_map_name[view_index(view) - 2];
    if (view != NULL && view == cmp_view)
        return cmp_view_name;
    if (view != NULL && view == cmp_view2)
        return cmp_view2_name;
    return "?";
}

void
UIDidTool(const char *name, const void *view, int x, int y)
{
    char text[256];

    sprintf(text, "UIDidTool%s %s %d %d", name, view_name(view), x, y);
    cmp_ui(text);
}

void
UIShowZoneStatus(const char *str, const char *s0, const char *s1,
                 const char *s2, const char *s3, const char *s4, int x, int y)
{
    char text[1024];

    sprintf(text, "UIShowZoneStatus {%s} {%s} {%s} {%s} {%s} {%s} %d %d",
            str, s0, s1, s2, s3, s4, x, y);
    cmp_ui(text);
}

void
UISetToolState(const void *view, int state)
{
    char text[256];

    sprintf(text, "UISetToolState %s %d", view_name(view), state);
    cmp_ui(text);
}

void
UIMakeSoundOn(const void *view, const char *channel, const char *id)
{
    char text[256];

    sprintf(text, "UIMakeSoundOn %s \"%s\" \"%s\"", view_name(view), channel,
            id);
    cmp_ui(text);
}

void
DoPendTool(const void *view, int tool, int x, int y)
{
    char text[256];

    sprintf(text, "DoPendTool %s %d %d %d", view_name(view), tool, x, y);
    cmp_ui(text);
}

/* The original's ViewToPixelCoords, for a view that shows the whole map
 * and has no tool_x_const or tool_y_const (-1): the cases give the
 * original's view those. */
void
ViewPixel(const void *view, int x, int y, int *outx, int *outy)
{
    const SimView *v = (const SimView *)view;

    x = v->pan_x - ((v->w_width >> 1) - x);
    y = v->pan_y - ((v->w_height >> 1) - y);
    if (x < 0) x = 0;
    if (x >= (WORLD_X << 4)) x = (WORLD_X << 4) - 1;
    if (y < 0) y = 0;
    if (y >= (WORLD_Y << 4)) y = (WORLD_Y << 4) - 1;
    *outx = x;
    *outy = y;
}

/* The original's EventuallyRedrawView and CancelRedrawView mark the view.
 * The drawing they queue is the platform's. */
void
ViewRedraw(const void *view)
{
    if (view_index(view) >= 0)
        cmp_pending[view_index(view)] = 1;
}

void
ViewRedrawCancel(const void *view)
{
    if (view_index(view) >= 0)
        cmp_pending[view_index(view)] = 0;
}

/* The last drawing of a view, and how many there were, for the cases to
 * check. */
int cmp_draws, cmp_draw_view, cmp_draw_redraw, cmp_draw_dx, cmp_draw_dy;
int cmp_frames, cmp_graphs;
/* Whether a view was drawn after one that comes later in an update: the
 * editors are first, then the maps, each list in its order. */
int cmp_draw_disorder;

static void
draw(const void *view, int redraw, int dx, int dy)
{
    if (cmp_draws++ && view_index(view) < cmp_draw_view)
        cmp_draw_disorder = 1;
    cmp_draw_view = view_index(view);
    cmp_draw_redraw = redraw;
    cmp_draw_dx = dx;
    cmp_draw_dy = dy;
}

void
DrawEditor(const void *view, int redraw, int dx, int dy)
{
    draw(view, redraw, dx, dy);
}

void
DrawMap(const void *view, int redraw, int dx, int dy)
{
    draw(view, redraw, dx, dy);
}

void
ShowFrame(void)
{
    cmp_frames++;
}

/* The original's DoResizeView, which sets these before it makes any
 * picture. */
int cmp_view_class;

void
ViewInit(SimView *view, int class, int w, int h)
{
    cmp_view_class = class;
    view->w_width = w;
    view->w_height = h;
}

void
UISetMapState(const void *view, int state)
{
    char text[256];

    sprintf(text, "UISetMapState %s %d", view_name(view), state);
    cmp_ui(text);
}

/* The original's NewInk, StartInk, AddInk and FreeInk (w_x.c), with the
 * same allocations in the port's area: the line, then 32 points. A line
 * longer than that makes the original call realloc, outside the engine's
 * memory, so the cases stay shorter and this stops. Reusing freed lines
 * is the platform's own (OldInk is a platform global), so the cases empty
 * the original's free list after every call (cmp_ink_forget, this one's):
 * a new line is always a new block. Within a call, FreeInk links each line
 * it frees to the one before. */
static Ink *freed;

void
cmp_ink_forget(void)
{
    freed = NULL;
}

Ink *
InkStart(int x, int y)
{
    Ink *ink;

    ink = (Ink *)MemAlloc(sizeof(Ink));
    ink->maxlength = 32;
    ink->points = (XPoint *)MemAlloc(32 * sizeof(XPoint));
    ink->length = 0;
    ink->color = COLOR_WHITE;
    ink->next = freed;
    freed = ink;
    ink->left = ink->right = ink->top = ink->bottom =
        ink->last_x = ink->last_y = -1;
    ink->length = 1;
    ink->left = ink->right = ink->last_x = ink->points[0].x = (short)x;
    ink->top = ink->bottom = ink->last_y = ink->points[0].y = (short)y;
    return ink;
}

void
InkAdd(Ink *ink, int x, int y)
{
    int dx = x - ink->last_x;
    int dy = y - ink->last_y;

    if ((dx != 0) || (dy != 0)) {
        int left, right, top, bottom;
        SimView *view;

        if (ink->length >= ink->maxlength) {
            fprintf(stderr, "InkAdd: a chalk line of over 32 points\n");
            abort();
        }
        ink->points[ink->length].x = (short)dx;
        ink->points[ink->length].y = (short)dy;
        ink->length++;
        if (x < ink->left)
            ink->left = x;
        if (x > ink->right)
            ink->right = x;
        if (y < ink->top)
            ink->top = y;
        if (y > ink->bottom)
            ink->bottom = y;
        if (ink->last_x < x) { left = ink->last_x; right = x; }
        else { left = x; right = ink->last_x; }
        if (ink->last_y < y) { top = ink->last_y; bottom = y; }
        else { top = y; bottom = ink->last_y; }
        left -= 5; right += 5; top -= 5; bottom += 5;
        for (view = sim->editor; view != NULL; view = view->next) {
            int vleft, vtop;

            if ((right >= (vleft = view->pan_x - (view->w_width / 2))) &&
                (left <= vleft + view->w_width) &&
                (bottom >= (vtop = view->pan_y - (view->w_height / 2))) &&
                (top <= vtop + view->w_height))
                view->overlay_mode = 0;
        }
        ink->last_x = x;
        ink->last_y = y;
    }
}

void
InkErase(Ink *ink)
{
    ink->next = freed;
    freed = ink;
}

/* The original's doAllGraphs isn't a UI call: it only fills the graphs'
 * pictures, which the port leaves to the platform. */
void
DrawGraphs(void)
{
    cmp_graphs++;
}

void
UISetEvaluation(const char *changed, const char *score, const char *ps0,
                const char *ps1, const char *ps2, const char *ps3,
                const char *pv0, const char *pv1, const char *pv2,
                const char *pv3, const char *pop, const char *delta,
                const char *assessed_dollars, const char *cityclass,
                const char *citylevel, const char *goodyes,
                const char *goodno, const char *title)
{
    char text[2048];

    sprintf(text, "UISetEvaluation {%s} {%s} {%s} {%s} {%s} {%s} {%s} {%s} "
            "{%s} {%s} {%s} {%s} {%s} {%s} {%s} {%s} {%s} {%s}",
            changed, score, ps0, ps1, ps2, ps3, pv0, pv1, pv2, pv3, pop,
            delta, assessed_dollars, cityclass, citylevel, goodyes, goodno,
            title);
    cmp_ui(text);
}

void
UIPopUpMessage(const char *text)
{
    char line[1024];

    sprintf(line, "UIPopUpMessage {%s}", text);
    cmp_ui(line);
}

void
UISetMessage(const char *text)
{
    char line[512];

    sprintf(line, "UISetMessage {%s}", text);
    cmp_ui(line);
}

void
UIAutoGoto(int x, int y)
{
    char text[64];

    sprintf(text, "UIAutoGoto %d %d", x, y);
    cmp_ui(text);
}

void
UIShowPicture(int id)
{
    char text[64];

    sprintf(text, "UIShowPicture %d", id);
    cmp_ui(text);
}

void
UILoseGame(void)
{
    cmp_ui("UILoseGame");
    Pause();
    Kick();
}

void
UIWinGame(void)
{
    cmp_ui("UIWinGame");
}

/* The original's warnings go to stderr, which nothing compares. */
void
DebugPrint(const char *text)
{
    (void)text;
}

/* As the original's GetResource reads a file (w_resrc.c, headers/mac.h): a
 * Resource block, then the file's bytes, each from the port's memory, and
 * the block put first in a list. The list is this file's, not the core's. */
typedef struct Resource {
    char *buf;
    long size;
    char name[4];
    long id;
    struct Resource *next;
} Resource;

static Resource *resources;

/* For a case to start again: its memory is new. */
void
cmp_strings_forget(void)
{
    resources = NULL;
}

char *
StringData(long id, long *size)
{
    char path[512];
    Resource *r;
    FILE *f;

    for (r = resources; r; r = r->next)
        if (r->id == id && strncmp(r->name, "stri", 4) == 0) {
            *size = r->size;
            return r->buf;
        }
    r = (Resource *)cmp_port_malloc(sizeof *r);
    memcpy(r->name, "stri", 4);
    r->id = id;
    sprintf(path, "%s/../res/stri.%ld", CITY_DIR, id);
    f = fopen(path, "rb");
    if (!f || fseek(f, 0, SEEK_END) || (r->size = ftell(f)) <= 0) {
        printf("seams: can't read %s\n", path);
        exit(1);
    }
    r->buf = (char *)cmp_port_malloc((unsigned int)r->size);
    rewind(f);
    if (fread(r->buf, 1, (size_t)r->size, f) != (size_t)r->size) {
        printf("seams: can't read %s\n", path);
        exit(1);
    }
    fclose(f);
    r->next = resources;
    resources = r;
    *size = r->size;
    return r->buf;
}

void
UISetSpeed(int speed)
{
    char text[64];

    sprintf(text, "UISetSpeed %d", speed);
    cmp_ui(text);
}

void
UISetGameLevel(int level)
{
    char text[64];

    sprintf(text, "UISetGameLevel %d", level);
    cmp_ui(text);
}

void
UISetCityName(const char *name)
{
    char text[1024];

    sprintf(text, "UISetCityName {%s}", name);
    cmp_ui(text);
}

void
UISetFunds(const char *funds)
{
    char text[256];

    sprintf(text, "UISetFunds {%s}", funds);
    cmp_ui(text);
}

/* The clock is the original's virtual clock (ref/patches/headless), and
 * the idle queue is kept here as jobs, for the cases to compare with the
 * original's queue. ClockCancel remembers the last token, and ClockTimer
 * counts its timers and remembers the last one's delay and job. */
extern void ref_hl_vclock_get(long *sec, long *usec);

#define IDLE_MAX 64
int cmp_idle[IDLE_MAX], cmp_idle_count, cmp_cancelled;
int cmp_timers, cmp_timer_job;
long cmp_timer_usec;

void
ClockNow(long *sec, long *usec)
{
    ref_hl_vclock_get(sec, usec);
}

void
ClockIdle(int job)
{
    if (cmp_idle_count == IDLE_MAX) {
        printf("seams: the idle queue is full\n");
        exit(1);
    }
    cmp_idle[cmp_idle_count++] = job;
}

void
ClockIdleCancel(int job)
{
    int i, j;

    for (i = 0, j = 0; i < cmp_idle_count; i++)
        if (cmp_idle[i] != job)
            cmp_idle[j++] = cmp_idle[i];
    cmp_idle_count = j;
}

int
ClockTimer(long usec, int job)
{
    cmp_timers++;
    cmp_timer_usec = usec;
    cmp_timer_job = job;
    return cmp_timers;
}

void
ClockCancel(int token)
{
    cmp_cancelled = token;
}

/* The port's memory area (tests/harness/compare/README.md). */
void *
MemAllocZero(int size)
{
    return cmp_port_calloc((unsigned int)size, 1);
}

void *
MemAlloc(int size)
{
    return cmp_port_malloc((unsigned int)size);
}

void
MemFree(void *p)
{
    cmp_port_free(p);
}
