/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screen's update: the views (w_editor.c, w_map.c, w_x.c, w_util.c,
 * w_tk.c), what sim.c's sim_update calls, and the timer that runs the
 * frames. sim_update itself, and what runs a whole frame, are in loop.c. */
#include <string.h>
#include "compare.h"
#include "state.h"

#define COUNT(a) ((int)(sizeof (a) / sizeof (a)[0]))

/* The original's view is 360 bytes (32-bit), and these are where its
 * fields start. */
#define V_NEXT 0
#define V_TITLE 4
#define V_TYPE 8
#define V_CLASS 12
#define V_PIXELS 16
#define V_VISIBLE 44
#define V_INVALID 48
#define V_SKIPS 52
#define V_SKIP 56
#define V_UPDATE 60
#define V_MAP_STATE 68
#define V_SHOW_EDITORS 72
#define V_TOOL_SHOWING 82
#define V_TOOL_MODE 84
#define V_TOOL_X 86
#define V_TOOL_Y 88
#define V_TOOL_STATE 94
#define V_TOOL_STATE_SAVE 96
#define V_SUPER_USER 98
#define V_SHOW_ME 100
#define V_W_WIDTH 124
#define V_W_HEIGHT 128
#define V_I_WIDTH 140
#define V_I_HEIGHT 144
#define V_PAN_X 148
#define V_PAN_Y 152
#define V_LAST_X 196
#define V_LAST_Y 200
#define V_TRACK_INFO 208
#define V_TKWIN 216
#define V_FLAGS 224             /* bit 0: VIEW_REDRAW_PENDING */
#define V_X 228
#define V_UPDATES 276
#define V_FOLLOW 328
#define V_SHOW_OVERLAY 344
#define V_OVERLAY_MODE 348
#define V_SIZE 360

#define Editor_Class 0          /* headers/view.h */
#define Map_Class 1

#define VIEWS 4                 /* two editors, then two maps */

typedef union {
    void *p[V_SIZE / 4];
    int i[V_SIZE / 4];
    short s[V_SIZE / 2];
} RefView;

static RefView rv[VIEWS];
static struct port_view pv[VIEWS];

#define RI(v, field) rv[v].i[(field) / 4]
#define RP(v, field) rv[v].p[(field) / 4]
#define RS(v, field) rv[v].s[(field) / 2]

/* The X display behind the original's views: it draws, into stubs that do
 * nothing (ref/patches/headless/toolkit_stubs.c), and these are what it
 * reads on the way. An XDisplay is 29 words. */
#define X_TKDISPLAY 3
#define X_COLOR 9
#define X_PIXELS 11
#define X_DPY 4
#define X_OBJECTS 19
#define X_GRAY25 21
static void *rx[29], *rwin[VIEWS][196 / 4];
static int rpixels[32], rdpy[512], rtk[512], pictures[64];
static void *objects[16];
static char *const paths[VIEWS] = {
    ".editor0.view", ".head0.editor1", ".map0.view", ".head0.map1"
};

/* A spare chalk line, for the one DrawMapInk borrows to draw with. */
static int rink[13], rink_points[32];
extern void *ref_OldInk;

extern const void *cmp_view, *cmp_view2, *cmp_map[2];
extern const char *cmp_view_name, *cmp_view2_name, *cmp_map_name[2];
extern int cmp_pending[4];
extern int cmp_draws, cmp_draw_view, cmp_draw_redraw, cmp_draw_dx;
extern int cmp_draw_dy, cmp_frames, cmp_view_class, cmp_graphs;
extern int cmp_draw_disorder;

/* The reference's event queues (ref/patches/headless/tk_events.c). */
typedef struct {
    int active;
    long sec, usec;
    unsigned long seq;
    void (*proc)(void *);
    void *data;
} RefTimer;
extern RefTimer ref_tk_events__timers[64];
extern struct { void (*proc)(void *); void *data; } ref_tk_events__idles[256];
extern int ref_tk_events__idle_count, cmp_idle[], cmp_idle_count;
extern long ref_tk_events__vclock_sec, ref_tk_events__vclock_usec;
extern void *ref_Tk_CreateTimerHandler(int, void (*)(void *), void *);
extern int cmp_cancelled, cmp_timers, cmp_timer_job;
extern long cmp_timer_usec;
#define START_TIMER 1           /* platform_api.h's CLOCK_START_TIMER */
#define SIM_TIMER 4             /* and CLOCK_SIM_TIMER */

extern int ref_sim_skips, ref_sim_skip, ref_sim_delay, ref_TilesAnimated;
extern int ref_NeedRest, ref_sim_timer_idle, ref_sim_timer_set;
extern void *ref_sim_timer_token;
extern int sim_timer_token;
extern short ref_ShakeNow, ref_NewMap, ref_NewMapFlags[15], ref_SimSpeed;
extern short ref_CensusChanged, ref_NewGraph, ref_AllMax, ref_EvalChanged;
extern int ref_MustDrawCurrPercents, ref_MustDrawBudgetWindow;
extern int ref_PendingTool, ref_PendingX, ref_PendingY, ref_heat_steps;
extern short ref_MustUpdateOptions, ref_MustUpdateFunds, ref_ValveFlag;
extern unsigned char *ref_History10[6], *ref_History120[6];
extern short ref_Rand(short);
extern char *ref_ResourceDir;
extern char **ref_GetResource(char *, long);
extern char *StringData(long, long *);
extern void cmp_strings_forget(void);

void
screen_start(void)
{
    int i;

    memset(rx, 0, sizeof rx);
    rx[X_DPY] = rdpy;
    rx[X_TKDISPLAY] = rtk;      /* no button held, no grab */
    rx[X_COLOR] = (void *)1;
    rx[X_PIXELS] = rpixels;
    for (i = 0; i < COUNT(objects); i++)
        objects[i] = pictures;
    rx[X_OBJECTS] = objects;
    for (i = 0; i < 6; i++)     /* the six stipples: already made */
        rx[X_GRAY25 + i] = (void *)1;
    memset(rink, 0, sizeof rink);
    rink[5] = COUNT(rink_points);       /* maxlength; points */
    ((void **)rink)[6] = rink_points;
    memset(pv, 0, sizeof pv);
    memset(rv, 0, sizeof rv);
    cmp_view = &pv[0];
    cmp_view2 = &pv[1];
    cmp_map[0] = &pv[2];
    cmp_map[1] = &pv[3];
    cmp_view_name = paths[0];
    cmp_view2_name = paths[1];
    cmp_map_name[0] = paths[2];
    cmp_map_name[1] = paths[3];
    memset(cmp_pending, 0, sizeof cmp_pending);
    cmp_draw_disorder = 0;
    ref_tk_events__idle_count = cmp_idle_count = 0;
}

void
screen_views(void)
{
    int v;

    for (v = 0; v < VIEWS; v++) {
        struct port_view *p = &pv[v];

        memset(p, 0, sizeof *p);
        memset(&rv[v], 0, sizeof rv[v]);
        p->visible = state_random(0, 5) != 0;
        p->invalid = state_random(0, 1);
        p->skips = state_random(0, 1) ? state_random(0, 4) : 0;
        p->skip = state_random(0, 1) ? state_random(0, 4) : 0;
        p->update = state_random(0, 3) == 0;
        p->updates = state_random(0, 1000);
        p->map_state = (short)state_random(0, 14);
        p->tool_state = (short)state_random(0, 18);
        p->tool_state_save = (short)state_random(-1, 18);
        p->tool_x = (short)state_random(0, WORLD_X * 16);
        p->tool_y = (short)state_random(0, WORLD_Y * 16);
        p->w_width = p->w_height = v < 2 ? 256 : v == 2 ? 360 : 300;
        p->pan_x = state_random(0, WORLD_X * 16);
        p->pan_y = state_random(0, WORLD_Y * 16);
        RI(v, V_TYPE) = -1;             /* no tiles drawn, as in refsim */
        RI(v, V_CLASS) = v < 2 ? Editor_Class : Map_Class;
        RP(v, V_PIXELS) = rpixels;
        RI(v, V_VISIBLE) = p->visible;
        RI(v, V_INVALID) = p->invalid;
        RI(v, V_SKIPS) = p->skips;
        RI(v, V_SKIP) = p->skip;
        RI(v, V_UPDATE) = p->update;
        RI(v, V_UPDATES) = p->updates;
        RS(v, V_MAP_STATE) = p->map_state;
        RI(v, V_SHOW_EDITORS) = state_random(0, 1);
        RS(v, V_TOOL_SHOWING) = (short)state_random(0, 1);
        RS(v, V_TOOL_MODE) = (short)state_random(-1, 1);
        RS(v, V_TOOL_X) = p->tool_x;
        RS(v, V_TOOL_Y) = p->tool_y;
        RS(v, V_TOOL_STATE) = p->tool_state;
        RS(v, V_TOOL_STATE_SAVE) = p->tool_state_save;
        RS(v, V_SHOW_ME) = (short)state_random(0, 1);
        RI(v, V_W_WIDTH) = p->w_width;
        RI(v, V_W_HEIGHT) = p->w_height;
        RI(v, V_I_WIDTH) = WORLD_X * 16;
        RI(v, V_I_HEIGHT) = WORLD_Y * 16;
        RI(v, V_PAN_X) = p->pan_x;
        RI(v, V_PAN_Y) = p->pan_y;
        RI(v, V_SHOW_OVERLAY) = 1;
        RP(v, V_X) = rx;
        rwin[v][0] = rdpy;
        rwin[v][32 / 4] = paths[v];
        RP(v, V_TKWIN) = rwin[v];
        cmp_pending[v] = state_random(0, 1);
        RI(v, V_FLAGS) = cmp_pending[v];
    }
    cmp_draws = cmp_draw_disorder = cmp_frames = cmp_graphs = 0;
}

static void
link_views(int first, int count)
{
    int k;

    for (k = 0; k < count; k++) {
        int last = k == count - 1;

        RP(first + k, V_NEXT) = last ? 0 : (void *)&rv[first + k + 1];
        pv[first + k].next = last ? 0 : (void *)&pv[first + k + 1];
    }
}

void
screen_attach(int editors, int maps)
{
    link_views(0, editors);
    link_views(2, maps);
    ref_sim->editor = editors ? (unsigned char *)&rv[0] : 0;
    sim->editor = editors ? (unsigned char *)&pv[0] : 0;
    ref_sim->map = maps ? (void *)&rv[2] : 0;
    sim->map = maps ? (void *)&pv[2] : 0;
    ref_OldInk = rink;
}

void
screen_detach(void)
{
    ref_sim->editor = sim->editor = 0;
    ref_sim->map = sim->map = 0;
    ref_OldInk = 0;
}

/* Every field a function here writes. */
void
screen_same(long a, long b)
{
    int v;

    for (v = 0; v < VIEWS; v++) {
        struct port_view *p = &pv[v];
        long n = a * 10 + v;

        cmp_result("view visible", n, b, RI(v, V_VISIBLE), p->visible);
        cmp_result("view invalid", n, b, RI(v, V_INVALID), p->invalid);
        cmp_result("view skips", n, b, RI(v, V_SKIPS), p->skips);
        cmp_result("view skip", n, b, RI(v, V_SKIP), p->skip);
        cmp_result("view update", n, b, RI(v, V_UPDATE), p->update);
        cmp_result("view updates", n, b, RI(v, V_UPDATES), p->updates);
        cmp_result("view map_state", n, b, RS(v, V_MAP_STATE), p->map_state);
        cmp_result("view tool_state", n, b, RS(v, V_TOOL_STATE),
                   p->tool_state);
        cmp_result("view tool_state_save", n, b, RS(v, V_TOOL_STATE_SAVE),
                   p->tool_state_save);
        cmp_result("view super_user", n, b, RS(v, V_SUPER_USER),
                   p->super_user);
        cmp_result("view drawn out of order", n, b, 0, cmp_draw_disorder);
        cmp_result("view waiting", n, b, RI(v, V_FLAGS) & 1, cmp_pending[v]);
    }
}

void
screen_idle(const char *what, long a, long b)
{
    int i, jobs = 0;

    for (i = 0; i < ref_tk_events__idle_count; i++)
        if (ref_tk_events__idles[i].data == 0)  /* a view's is the view */
            jobs++;
    cmp_result(what, a, b, jobs, cmp_idle_count);
    ref_tk_events__idle_count = cmp_idle_count = 0;
}

/* What decides whether a view is updated and drawn. */
static void
update_state(void)
{
    ref_ShakeNow = (short)(state_random(0, 2) ? 0 : state_random(1, 4));
    ref_sim_skips = state_random(0, 1) ? 0 : state_random(1, 5);
    ref_sim_skip = state_random(0, 1) ? 0 : state_random(1, 5);
    ref_NewMap = (short)(state_random(0, 2) == 0);
    ref_DoAnimation = state_random(0, 3) != 0;
    ref_SimSpeed = (short)state_random(0, 3);
    ref_heat_steps = state_random(0, 7) == 0;
    ref_TilesAnimated = state_random(0, 2) == 0;
    /* Tools that show no picture while pending: one that does makes
     * DrawPending read the clock into now_time. */
    ref_PendingTool = state_random(0, 3) ? -1 : state_random(6, 11);
    ref_PendingX = state_random(0, WORLD_X - 1);
    ref_PendingY = state_random(0, WORLD_Y - 1);
    ref_rand__next = cmp_random();
}

/* The next numbers of the generator that the original began with: how far
 * the screen shakes. */
static void
shaken(unsigned long seed, int *dx, int *dy)
{
    unsigned long now = ref_rand__next;
    int i;

    ref_rand__next = seed;
    for (*dx = *dy = i = 0; i < ref_ShakeNow; i++) {
        *dx += ref_Rand(16) - 8;
        *dy += ref_Rand(16) - 8;
    }
    ref_rand__next = now;
}

extern int ref_DoUpdateEditor(void *), ref_DoUpdateMap(void *);
extern void DoUpdateEditor(void *);
extern int DoUpdateMap(void *);

/* One view updated: as the original, and drawn exactly when the original
 * reaches its drawing, with what it would draw. */
static void
run_update(int map)
{
    int i, v, dx, dy;

    sprites_start();
    screen_start();
    for (i = 0; i < 6000; i++) {
        int redraw, skipped;
        unsigned long seed;

        if (i % 250 == 0)
            state_set(i / 250 % STATES);
        world_random(i);
        update_state();
        screen_views();
        v = (map ? 2 : 0) + state_random(0, 1);
        seed = ref_rand__next;
        skipped = !ref_ShakeNow && !pv[v].update &&
            (ref_sim_skips ? ref_sim_skip > 0 :
             pv[v].skips && pv[v].skip > 0);
        redraw = map ? pv[v].invalid || ref_NewMap || ref_ShakeNow :
            pv[v].invalid;
        cmp_sync();
        screen_attach(2, 2);
        if (map)
            cmp_result("try", i, v, ref_DoUpdateMap(&rv[v]),
                       DoUpdateMap(&pv[v]));
        else {
            ref_DoUpdateEditor(&rv[v]);
            DoUpdateEditor(&pv[v]);
        }
        screen_detach();
        screen_same(i, v);
        cmp_result("drawn", i, v, pv[v].visible && !skipped, cmp_draws);
        if (cmp_draws) {
            shaken(seed, &dx, &dy);
            cmp_result("drawn view", i, v, v, cmp_draw_view);
            cmp_result("drawn again", i, v, redraw != 0,
                       cmp_draw_redraw != 0);
            cmp_result("shaken x", i, v, dx, cmp_draw_dx);
            cmp_result("shaken y", i, v, dy, cmp_draw_dy);
        }
        cmp_check("try, view", i, v);
    }
}

static void run_DoUpdateEditor(void) { run_update(0); }
static void run_DoUpdateMap(void) { run_update(1); }

/* A second view goes first in the list. */
#define NEW(name, list, count_field, first) \
extern int ref_##name(void *); \
extern void name(void *); \
static void \
run_##name(void) \
{ \
    int i; \
\
    sim_start(); \
    screen_start(); \
    for (i = 0; i < 40; i++) { \
        int had = i % 2, v = first + had; \
\
        screen_views(); \
        ref_NewMap = (short)state_random(0, 1); \
        ref_sim->count_field = state_random(0, 3); \
        cmp_sync(); \
        if (first) screen_attach(2, had); else screen_attach(had, 2); \
        ref_##name(&rv[v]); \
        name(&pv[v]); \
        cmp_result("first", i, 0, (void *)ref_sim->list == (void *)&rv[v], \
                   (void *)sim->list == (void *)&pv[v]); \
        cmp_result("next", i, 0, RP(v, V_NEXT) == (void *)&rv[first], \
                   pv[v].next == (void *)&pv[first]); \
        cmp_result("last", i, 0, RP(v, V_NEXT) == 0, pv[v].next == 0); \
        screen_detach(); \
        screen_same(i, 0); \
        cmp_check("try", i, 0); \
    } \
}

NEW(DoNewEditor, editor, editors, 0)
NEW(DoNewMap, map, maps, 2)

/* Every view of one kind, or both: none, one or two of them. */
#define ALL(name) \
extern int ref_##name(void); \
extern void name(void); \
static void \
run_##name(void) \
{ \
    int i; \
\
    all_start(); \
    for (i = 0; i < 3600; i++) { \
        all_state(i); \
        ref_AllMax = 0; \
        cmp_sync(); \
        screen_attach(i % 3, i / 3 % 3); \
        ref_##name(); \
        name(); \
        screen_detach(); \
        /* doAllGraphs' own, for the graphs it draws. */ \
        ref_AllMax = 0; \
        screen_same(i, 0); \
        screen_idle("idle jobs", i, 0); \
        cmp_check("try", i, 0); \
    } \
}

static unsigned char graphs[12][120];
static char resdir[] = CITY_DIR "/../res";

static void
all_start(void)
{
    long size;
    int i;

    sprites_start();
    screen_start();
    for (i = 0; i < 6; i++) {
        ref_History10[i] = graphs[i];
        ref_History120[i] = graphs[6 + i];
    }
    cmp_strings_forget();
    ref_ResourceDir = resdir;
    cmp_sync();
    ref_GetResource("stri", 301);
    StringData(301, &size);
}

static void
all_state(int i)
{
    int m;

    if (i % 120 == 0)
        state_set(i / 120 % STATES);
    world_random(1);
    update_state();
    screen_views();
    /* Often only one kind of map is new, and often one that shows. */
    for (m = 0; m < 15; m++)
        ref_NewMapFlags[m] = (short)(state_random(0, 9) == 0);
    if (state_random(0, 1))
        ref_NewMapFlags[pv[2].map_state] = 1;
    ref_CensusChanged = (short)state_random(0, 1);
    ref_NewGraph = (short)state_random(0, 1);
    ref_EvalChanged = (short)state_random(0, 1);
    ref_MustDrawCurrPercents = state_random(0, 1);
    ref_MustDrawBudgetWindow = state_random(0, 1);
    ref_MustUpdateOptions = (short)state_random(0, 1);
    ref_MustUpdateFunds = (short)state_random(0, 1);
    ref_ValveFlag = (short)state_random(0, 1);
}

ALL(InvalidateMaps)
ALL(RedrawMaps)
ALL(RedrawEditors)
ALL(UpdateEditors)
ALL(UpdateMaps)
ALL(sim_update_editors)
ALL(sim_update_maps)
ALL(sim_update_graphs)
ALL(sim_update_budgets)
ALL(sim_update_evaluations)

/* The graphs are drawn again when the census or the graphs are new. The
 * original's doAllGraphs and redraw leave nothing to compare that with. */
extern int ref_graphDoer(void);
extern void graphDoer(void);

static void
run_graphDoer(void)
{
    int i;

    all_start();
    for (i = 0; i < 40; i++) {
        int new;

        all_state(i);
        ref_AllMax = 0;
        new = ref_CensusChanged || ref_NewGraph;
        cmp_sync();
        ref_graphDoer();
        graphDoer();
        ref_AllMax = 0;         /* doAllGraphs' own */
        cmp_result("drawn", i, 0, new, cmp_graphs);
        cmp_check("try", i, 0);
    }
}

/* The end of an update: skipped, or shown. */
extern int ref_UpdateFlush(void);
extern void UpdateFlush(void);

static void
run_UpdateFlush(void)
{
    int skips, skip;

    sim_start();
    screen_start();
    for (skips = -1; skips < 6; skips++)
        for (skip = -1; skip < 6; skip++) {
            ref_sim_skips = skips;
            ref_sim_skip = skip;
            cmp_frames = 0;
            cmp_sync();
            ref_UpdateFlush();
            UpdateFlush();
            cmp_result("shown: skips, skip", skips, skip,
                       !(skips > 0 && skip > 0), cmp_frames);
            cmp_check("skips, skip", skips, skip);
        }
}

extern int ref_DoSetMapState(void *, short);
extern void DoSetMapState(void *, short);

static void
run_DoSetMapState(void)
{
    int i, state;

    sim_start();
    screen_start();
    for (i = 0; i < 4; i++)
        for (state = -1; state < 16; state++) {
            screen_views();
            cmp_sync();
            ref_DoSetMapState(&rv[2 + i % 2], (short)state);
            DoSetMapState(&pv[2 + i % 2], (short)state);
            screen_same(i, state);
            screen_idle("idle jobs", i, state);
            cmp_check("try, state", i, state);
        }
}

/* A new view, over whatever its memory held. The original finds its
 * display in the list, then can't make a picture without X and says so on
 * stderr and in tkMustExit, both the process's own, which are put back.
 * An editor's last steps are never reached: DoAdjustPan would set invalid
 * to 1, overlay_mode to 0, and every map's skip and sim_skip to 0. The
 * first two are set again or already so (DoNewEditor); the port leaves the
 * rest out (core/platform_api.h, ViewInit). */
extern void *ref_InitNewView(void *, char *, int, int, int);
extern void *InitNewView(void *, char *, int, int, int);
extern void *ref_XDisplays;
extern int ref_tkMustExit, ref_ExitReturn;

static void
run_InitNewView(void)
{
    static const struct { const char *title; int class, w, h; } made[] = {
        { "MicropolisEditor", Editor_Class, WORLD_X * 16, WORLD_Y * 16 },
        { "MicropolisMap", Map_Class, WORLD_X * 3, WORLD_Y * 3 },
        { "", Editor_Class, 321, WORLD_Y * 16 },
        { "x", Map_Class, WORLD_X * 16, 77 }
    };
    int i;

    sim_start();
    screen_start();
    for (i = 0; i < COUNT(made); i++) {
        int must = ref_tkMustExit, ret = ref_ExitReturn;
        void *r, *p;

        memset(&rv[0], 0xa5, sizeof rv[0]);
        memset(&pv[0], 0xa5, sizeof pv[0]);
        rwin[0][0] = rdpy;
        RP(0, V_TKWIN) = rwin[0];
        RI(0, V_FLAGS) = cmp_pending[0] = 1;
        cmp_view_class = -1;
        cmp_sync();
        ref_XDisplays = rx;     /* its screen is null, as the window's */
        r = ref_InitNewView(&rv[0], (char *)made[i].title, made[i].class,
                            made[i].w, made[i].h);
        ref_XDisplays = 0;
        p = InitNewView(&pv[0], (char *)made[i].title, made[i].class,
                        made[i].w, made[i].h);
        ref_tkMustExit = must;
        ref_ExitReturn = ret;
        cmp_result("view", i, 0, r == (void *)&rv[0], p == (void *)&pv[0]);
        cmp_result("class", i, 0, RI(0, V_CLASS), cmp_view_class);
        cmp_result("next", i, 0, RP(0, V_NEXT) == 0, pv[0].next == 0);
        cmp_pointer("title", i, 0, RP(0, V_TITLE), pv[0].title);
        cmp_result("follow", i, 0, RP(0, V_FOLLOW) == 0, pv[0].follow == 0);
        cmp_result("tool_x", i, 0, RS(0, V_TOOL_X), pv[0].tool_x);
        cmp_result("tool_y", i, 0, RS(0, V_TOOL_Y), pv[0].tool_y);
        cmp_result("w_width", i, 0, RI(0, V_W_WIDTH), pv[0].w_width);
        cmp_result("w_height", i, 0, RI(0, V_W_HEIGHT), pv[0].w_height);
        cmp_result("pan_x", i, 0, RI(0, V_PAN_X), pv[0].pan_x);
        cmp_result("pan_y", i, 0, RI(0, V_PAN_Y), pv[0].pan_y);
        cmp_result("last_x", i, 0, RI(0, V_LAST_X), pv[0].last_x);
        cmp_result("last_y", i, 0, RI(0, V_LAST_Y), pv[0].last_y);
        cmp_result("track_info", i, 0, RP(0, V_TRACK_INFO) == 0,
                   pv[0].track_info == 0);
        cmp_result("overlay_mode", i, 0, RI(0, V_OVERLAY_MODE),
                   pv[0].overlay_mode);
        screen_same(i, 0);
        cmp_check("made", i, 0);
    }
}

/* The timer for the next frame: how long it waits, and that an earlier
 * one is cancelled. */
extern void *ref_XDisplays;
extern void ref_ReallyStartMicropolisTimer(void *);
extern void ReallyStartMicropolisTimer(void);

static void
never(void *data)
{
    (void)data;
}

static void
run_ReallyStartMicropolisTimer(void)
{
    static const int delays[] = {
        0, 5, 50, 5000, 25000, 49999, 50000, 50001, 100000, 500000, 1000000,
        2500000
    };
    int i;

    sim_start();
    screen_start();
    for (i = 0; i < 2000; i++) {
        RefTimer *was = 0, *t;
        int k, active = 0;

        for (k = 0; k < 64; k++)
            ref_tk_events__timers[k].active = 0;
        ref_sim_delay = delays[i % COUNT(delays)];
        ref_NeedRest = state_random(0, 1) ? 0 : state_random(1, 5);
        ref_ShakeNow = (short)(state_random(0, 1) ? 0 : state_random(1, 3));
        ref_tk_events__vclock_usec = state_random(0, 999999);
        ref_sim_timer_idle = state_random(0, 1);
        ref_sim_timer_set = state_random(0, 1);
        ref_sim_timer_token = 0;
        if (state_random(0, 3)) {
            was = (RefTimer *)ref_Tk_CreateTimerHandler(50, never, 0);
            ref_sim_timer_token = was;
        }
        cmp_cancelled = 0;
        cmp_timers = 0;
        cmp_sync();
        ref_XDisplays = rx;     /* the rest needs a display */
        ref_ReallyStartMicropolisTimer(0);
        ref_XDisplays = 0;
        ReallyStartMicropolisTimer();
        for (k = 0; k < 64; k++)
            active += ref_tk_events__timers[k].active &&
                ref_tk_events__timers[k].proc != never;
        cmp_result("timers", i, 0, active, cmp_timers);
        t = (RefTimer *)ref_sim_timer_token;
        cmp_result("token", i, 0, t != 0 && t->active, sim_timer_token != 0);
        cmp_result("wait", i, 0,
                   (t->sec - ref_tk_events__vclock_sec) * 1000000L +
                   t->usec - ref_tk_events__vclock_usec, cmp_timer_usec);
        cmp_result("job", i, 0, SIM_TIMER, cmp_timer_job);
        /* The one before was cancelled: gone, or its place used again. */
        if (was)
            cmp_result("cancelled", i, 0, was->proc != never || !was->active,
                       cmp_cancelled == (int)was);
        else
            cmp_result("cancelled", i, 0, 0, cmp_cancelled != 0);
        /* Each side's token is its own: now they are the same number. */
        ref_sim_timer_token = (void *)sim_timer_token;
        cmp_check("try", i, 0);
    }
}

#define CASE(name) { #name, run_##name }

const CmpCase cases_screen[] = {
    CASE(DoNewEditor),
    CASE(DoNewMap),
    CASE(DoUpdateEditor),
    CASE(DoUpdateMap),
    CASE(InvalidateMaps),
    CASE(RedrawMaps),
    CASE(RedrawEditors),
    CASE(UpdateEditors),
    CASE(UpdateMaps),
    CASE(sim_update_editors),
    CASE(sim_update_maps),
    CASE(sim_update_graphs),
    CASE(sim_update_budgets),
    CASE(sim_update_evaluations),
    CASE(graphDoer),
    CASE(UpdateFlush),
    CASE(DoSetMapState),
    CASE(InitNewView),
    CASE(ReallyStartMicropolisTimer),
    { 0, 0 }
};
