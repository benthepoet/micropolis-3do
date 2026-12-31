/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Runs a test script (docs/SCRIPT_FORMAT.md) on the ported core and writes
 * its result file, which must equal the golden trace. The reference's own
 * runner is ref/patches/headless/driver.c; the reasons a run stops use its
 * words, because a stop is part of the result. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../core/sim.h"
#include "../../core/w_sim.h"
#include "../../core/platform_api.h"
#include "../../tests/harness/mps.h"
#include "../game/game.h"
#include "statehash.h"

static MpsScript script;
static const char *sim_home;         /* -H, for the cities */
static long next_event;
static unsigned long chain;
static long last_written = -1;
/* What the chain took for the last frame: a run that stops shows these,
 * not the state after that frame's events. */
static long last_time, last_funds;
static unsigned long last_state, last_calls;
static int all_frames;
static long dump_frame = -1;
static const char *dump_path;
static FILE *call_file;
static char why[300];

void
GameFatal(const char *msg)
{
    fflush(stdout);
    fprintf(stderr, "portsim: fatal: %s (frame %d)\n", msg, sim_loops);
    exit(2);
}

/* The script's seed, where the original reads the clock. */
int
SeedValue(void)
{
    return (int)script.seed;
}

static void
show_call(const char *text)
{
    fprintf(call_file, "%d\t%s\n", sim_loops, text);
}

static int
script_error(const MpsEvent *e, const char *text)
{
    sprintf(why, "script-error line %d: %s", e->line, text);
    return -1;
}

/* A point of the map as the editor's window has it, the other way round
 * from ViewPixel. One outside the tiles shown is a script error: ViewPixel
 * would move it. */
static int
window_point(const MpsEvent *e, int *x, int *y)
{
    const EditorPlace *p = &editor_place;
    long tx = e->a >> 4, ty = e->b >> 4;

    if (tx < p->tile_x || tx >= p->tile_x + p->tile_width ||
        ty < p->tile_y || ty >= p->tile_y + p->tile_height) {
        sprintf(why, "script-error line %d: %ld %ld is outside the "
                "editor view (tiles %d-%d, %d-%d); pan first", e->line,
                e->a, e->b, p->tile_x, p->tile_x + p->tile_width - 1,
                p->tile_y, p->tile_y + p->tile_height - 1);
        return -1;
    }
    *x = (int)(e->a - editor_view->pan_x + (editor_view->w_width >> 1));
    *y = (int)(e->b - editor_view->pan_y + (editor_view->w_height >> 1));
    return 0;
}

/* STUB_SPEC, sections 4 and 12. */
static int
check_dialogs(const MpsEvent *e)
{
    int needs_open = e->kind == MPS_EV_FUND ||
                     (e->kind == MPS_EV_BUDGET && e->a != MPS_BUD_OPEN);
    int allowed = needs_open || e->kind == MPS_EV_TAX ||
                  (e->kind == MPS_EV_OPTION && e->a == MPS_OPT_AUTOBUDGET);

    if (game_lost && e->kind != MPS_EV_START)
        return script_error(e, "event after losing");
    if (needs_open && !budget_open)
        return script_error(e, "the budget is not open");
    if (budget_open && !allowed)
        return script_error(e, "the budget is open");
    return 0;
}

static void
set_option(int option, int on)
{
    switch (option) {
    case MPS_OPT_AUTOBUDGET: SetAutoBudget(on); break;
    case MPS_OPT_AUTOGOTO: GameEditorAutoGoto(on); break;
    case MPS_OPT_AUTOBULLDOZE: SetAutoBulldoze(on); break;
    case MPS_OPT_DISASTERS: SetDisasters(on); break;
    case MPS_OPT_SOUND: SetSound(on); break;
    case MPS_OPT_ANIMATION: SetDoAnimation(on); break;
    case MPS_OPT_MESSAGES: SetDoMessages(on); break;
    case MPS_OPT_NOTICES: SetDoNotices(on); break;
    }
}

/* Another game after the first (STUB_SPEC, section 5). LoadCity writes into
 * its path. */
static void
start_game(int start, int n)
{
    char *path;

    if (start == MPS_START_SCENARIO)
        GameLoadScenario(n);
    else if (start == MPS_START_GENERATE)
        GameNewCity(n - 1);
    else {
        path = (char *)MemAlloc((int)(strlen(sim_home) +
                                      strlen(script.cities[n]) + 9));
        sprintf(path, "%s/cities/%s", sim_home, script.cities[n]);
        GameLoadCity(path);
        MemFree(path);
    }
}

static int
run_event(const MpsEvent *e)
{
    int a = (int)e->a, b = (int)e->b;
    int x, y;

    if (check_dialogs(e))
        return -1;
    if (call_file != NULL)
        fprintf(call_file, "%d\t# script line %d: event %d, %d %d\n",
                sim_loops, e->line, e->kind, a, b);
    switch (e->kind) {
    case MPS_EV_TOOL:
        GameSetTool(a);
        break;
    case MPS_EV_PAN:
        GamePan(a, b);
        break;
    case MPS_EV_DOWN:
    case MPS_EV_CDOWN:
        if (window_point(e, &x, &y))
            return -1;
        GameToolDown(e->kind == MPS_EV_CDOWN, x, y);
        break;
    case MPS_EV_DRAG:
        if (window_point(e, &x, &y))
            return -1;
        GameToolDrag(x, y);
        break;
    case MPS_EV_UP:
        if (window_point(e, &x, &y))
            return -1;
        GameToolUp(x, y);
        break;
    case MPS_EV_TAX:
        SetTaxRate(a);
        break;
    case MPS_EV_FUND:
        if (a == MPS_FUND_ROAD)
            SetRoadFund(b);
        else if (a == MPS_FUND_FIRE)
            SetFireFund(b);
        else
            SetPoliceFund(b);
        break;
    case MPS_EV_BUDGET:
        if (a == MPS_BUD_OPEN)
            BudgetOpen();
        else if (a == MPS_BUD_CONTINUE)
            BudgetContinue();
        else if (a == MPS_BUD_RESET)
            BudgetReset();
        else
            BudgetCancel();
        break;
    case MPS_EV_PRIORITY:
        GamePriority(a);
        break;
    case MPS_EV_SPEED:
        GameSpeed(a);
        break;
    case MPS_EV_PAUSE:
        if (SimSpeed == 0)
            return script_error(e, "pause while paused");
        GameTogglePause();
        break;
    case MPS_EV_RESUME:
        if (SimSpeed != 0)
            return script_error(e, "resume while running");
        GameTogglePause();
        break;
    case MPS_EV_OPTION:
        set_option(a, b);
        break;
    case MPS_EV_DISASTER:
        switch (a) {
        case MPS_DIS_FIRE: MakeFire(); break;
        case MPS_DIS_FLOOD: MakeFlood(); break;
        case MPS_DIS_MELTDOWN: MakeMeltdown(); break;
        case MPS_DIS_TORNADO: MakeTornado(); break;
        case MPS_DIS_EARTHQUAKE: MakeEarthquake(); break;
        case MPS_DIS_MONSTER: GameMonster(); break;
        default: return script_error(e, "unknown disaster");
        }
        break;
    case MPS_EV_START:
        start_game(a, b);
        break;
    default:
        return script_error(e, "unknown event");
    }
    return 0;
}

/* The header's settings, in SCRIPT_FORMAT section 3's order. */
static int
run_header(void)
{
    MpsEvent e;
    int i;

    memset(&e, 0, sizeof e);
    e.kind = MPS_EV_PRIORITY;
    e.a = script.priority;
    if (run_event(&e))
        return -1;
    e.kind = MPS_EV_SPEED;
    e.a = script.speed;
    if (run_event(&e))
        return -1;
    e.kind = MPS_EV_OPTION;
    for (i = 0; i < MPS_NOPTS; i++) {
        e.a = i;
        e.b = script.opt[i];
        if (run_event(&e))
            return -1;
    }
    return 0;
}

/* The events at this frame, then the header's standing answer. */
static int
run_events(long frame)
{
    while (next_event < script.nev && script.ev[next_event].frame == frame) {
        if (run_event(&script.ev[next_event]))
            return -1;
        next_event++;
    }
    if (script.answer != MPS_BUD_NONE && budget_open) {
        MpsEvent e;

        memset(&e, 0, sizeof e);
        e.kind = MPS_EV_BUDGET;
        e.a = script.answer;
        e.line = script.answer_line;
        if (run_event(&e))
            return -1;
    }
    if (SimSpeed == 0 && next_event < script.nev)
        return script_error(&script.ev[next_event],
                            budget_open ? "event after a budget with no answer"
                                        : "event after a pause with no resume");
    return 0;
}

static void
write_line(void)
{
    printf("F %d %ld %ld %08lx %08lx\n", sim_loops, last_time, last_funds,
           last_state, last_calls);
    last_written = sim_loops;
}

static void
end_frame(void)
{
    last_time = (long)CityTime;
    last_funds = (long)TotalFunds;
    if (sim_loops == dump_frame) {
        FILE *f = fopen(dump_path, "w");

        if (f == NULL)
            GameFatal("can't write the dump file");
        fprintf(f, "# micropolis-dump 1\n# frame %d\n", sim_loops);
        last_state = state_dump(f);
        fclose(f);
    } else
        last_state = state_hash();
    last_calls = CallHash;
    chain = mps_chain(chain, (unsigned long)sim_loops, last_state,
                      last_calls);
    if (all_frames || sim_loops % script.every == 0 ||
        sim_loops == script.frames)
        write_line();
}

static void
finish(const char *reason, const char *more)
{
    if (sim_loops > 0 && last_written != sim_loops)
        write_line();
    printf("E %d %08lx %s%s\n", sim_loops, chain, reason, more);
}

static void
run_script(void)
{
    int frame;

    if (run_header() || run_events(0L)) {
        finish("stopped ", why);
        return;
    }
    frame = sim_loops;
    while (sim_loops < script.frames) {
        if (!ClockStep()) {
            finish("stopped ", "no-pending-events");
            return;
        }
        if (sim_loops == frame)
            continue;
        if (sim_loops != frame + 1)
            GameFatal("frame counter skipped");
        frame = sim_loops;
        end_frame();
        if (sim_loops < script.frames && run_events((long)sim_loops)) {
            finish("stopped ", why);
            return;
        }
    }
    finish("done", "");
}

/* Reads and checks the script, and sets how the game starts from it. */
static void
load_script(const char *path, const char *home, char sha[65])
{
    const char *base;
    char *text;
    long size;
    void *f = FileOpen(path, "r");

    if (f == NULL) {
        fprintf(stderr, "portsim: can't read %s\n", path);
        exit(1);
    }
    size = FileSize(f);
    text = (char *)MemAlloc((int)size + 1);
    if (FileRead(text, 1, (int)size, f) != size) {
        fprintf(stderr, "portsim: can't read %s\n", path);
        exit(1);
    }
    FileClose(f);
    mps_sha256_hex((const unsigned char *)text, (unsigned long)size, sha);
    if (mps_parse(text, size, &script)) {
        fprintf(stderr, "portsim: %s: %s\n", path, script.err);
        exit(1);
    }
    MemFree(text);
    base = strrchr(path, '/');
    base = base != NULL ? base + 1 : path;
    if (strlen(base) != strlen(script.name) + 4 ||
        strncmp(base, script.name, strlen(script.name)) != 0 ||
        strcmp(base + strlen(script.name), ".mps") != 0) {
        fprintf(stderr, "portsim: %s: name %s does not match the file name\n",
                path, script.name);
        exit(1);
    }
    if (script.start == MPS_START_SCENARIO)
        Startup = script.start_n;
    else if (script.start == MPS_START_CITY) {
        Startup = -2;
        StartupName = (char *)MemAlloc((int)(strlen(home) +
                                             strlen(script.city) + 9));
        sprintf(StartupName, "%s/cities/%s", home, script.city);
    } else {
        Startup = -1;
        StartupGameLevel = script.start_n - 1;
    }
}

static void
usage(void)
{
    fprintf(stderr,
            "usage: portsim -H simhome -r file.mps [options]\n"
            "  -H dir      the folder with the original's res and cities\n"
            "  -r file.mps run a test script and write its result file\n"
            "              to stdout (docs/SCRIPT_FORMAT.md)\n"
            "  -c file     write the call log\n"
            "  -a          write an F line every frame\n"
            "  -D N        with -O: dump the state at the end of frame N\n"
            "  -O file     the dump file for -D\n");
    exit(1);
}

int
main(int argc, char **argv)
{
    const char *home = NULL, *path = NULL;
    char sha[65];
    int i;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        const char *v = i + 1 < argc ? argv[i + 1] : NULL;

        if (strcmp(a, "-a") == 0) {
            all_frames = 1;
            continue;
        }
        if (v == NULL)
            usage();
        i++;
        if (strcmp(a, "-H") == 0)
            home = v;
        else if (strcmp(a, "-r") == 0)
            path = v;
        else if (strcmp(a, "-D") == 0)
            dump_frame = atol(v);
        else if (strcmp(a, "-O") == 0)
            dump_path = v;
        else if (strcmp(a, "-c") == 0) {
            call_file = fopen(v, "w");
            if (call_file == NULL) {
                fprintf(stderr, "portsim: can't write %s\n", v);
                return 1;
            }
            CallShow = show_call;
        } else
            usage();
    }
    if (home == NULL || path == NULL ||
        (dump_frame != -1) != (dump_path != NULL) || dump_frame == 0)
        usage();
    ResourceDir = (char *)MemAlloc((int)strlen(home) + 6);
    sprintf(ResourceDir, "%s/res/", home);
    sim_home = home;
    load_script(path, home, sha);

    StartGame();
    printf("# micropolis-result 1\n");
    printf("# script %s sha256 %s\n", script.name, sha);
    printf("# runner %s\n", RUNNER);
    printf("# checksum-format 1\n");
    run_script();
    if (call_file != NULL)
        fclose(call_file);
    return 0;
}
