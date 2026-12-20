/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platform's side of core/platform_api.h, for the comparison. The
 * seeds are in seed.c, with the case that sets them. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compare.h"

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

/* What the original's UI calls do to its state (docs/STUB_SPEC.md): a
 * monster's roar draws its speed, DropFireBombs drops the first bomb at
 * once (the other three come on the clock, which no case moves), and
 * losing a scenario pauses, and the budget screen pauses and brings its
 * figures up to date (section 3; remembering the funding is the
 * platform's own and changes nothing here). UIAutoGoto does nothing: the editor's own
 * auto-goto starts off (section 7). */
void
cmp_ui_effect(const char *text)
{
    if (strstr(text, "[MonsterSpeed]"))
        ref_Rand(40);
    if (strcmp(text, "DropFireBombs") == 0)
        ref_FireBomb();
    if (strcmp(text, "UILoseGame") == 0)
        ref_Pause();
    if (strcmp(text, "UIShowBudgetAndWait") == 0) {
        ref_Pause();
        ref_UpdateBudget();
        ref_UpdateBudgetWindow();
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
    UpdateBudget();
    UpdateBudgetWindow();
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

void
UIDidTool(const char *name, const void *view, int x, int y)
{
    char text[256];

    sprintf(text, "UIDidTool%s %s %d %d", name,
            view != NULL && view == cmp_view ? cmp_view_name : "?", x, y);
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

    sprintf(text, "UISetToolState %s %d",
            view != NULL && view == cmp_view ? cmp_view_name : "?", state);
    cmp_ui(text);
}

/* The original's doAllGraphs isn't a UI call: it only fills the graphs'
 * pictures, which the port leaves to the platform. */
void
DrawGraphs(void)
{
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
