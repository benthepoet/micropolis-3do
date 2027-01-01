/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * What the original's Tcl scripts do to the simulation (docs/STUB_SPEC.md):
 * the UI calls that change the core, and what the player can do. Each
 * function names its procedure in res/micropolis.tcl. The reference's
 * ref/patches/headless/headless.tcl mirrors the same ones.
 *
 * The scripts reach the core through "sim" and view commands. Many of
 * those end with Kick() (SIMCMD_CALL_KICK in w_sim.c, and the views'
 * Pan, ToolDown, ToolDrag, ToolUp and MapState). Kick follows the core's
 * function here wherever the command has it. The setters of core/w_sim.h
 * have their own. */
#include "string.h"

#include "../../core/sim.h"
#include "../../core/w_sim.h"
#include "../../core/platform_api.h"
#include "game.h"

/* The scripts' own variables: State is "play", Priority, GameLevel,
 * OldBudget, BudgetRoadFund and the rest, and the editor's AutoGoto. */
static int playing;
static int priority = 2;
static int game_level;
static int old_budget;
static int old_road, old_fire, old_police, old_tax;
static int editor_auto_goto;
int budget_open;
int game_lost;
int game_wins;

/* The editor's TrackState: a constrained drag that has not yet chosen its
 * way, and where it started. */
static int constrain_start, constrain_x, constrain_y;

/* ---- starting --------------------------------------------------------- */

/* "sim Speed" */
static void
set_speed(int speed)
{
    setSpeed((short)speed);
    Kick();
}

/* SetPriority */
static void
set_priority(int index)
{
    static const long delays[5] = { 500000L, 100000L, 25000L, 5000L, 5L };
    static const int skips[5] = { 0, 0, 0, 20, 500 };

    SetDelay((int)delays[index]);
    setSkips(skips[index]);
    Kick();
}

/* InitHead */
static void
init_head(void)
{
    UpdateHeads();
    Kick();
}

/* InitEditor. The state behind the bulldozer's button is 7. */
static void
init_editor(void)
{
    setWandState(editor_view, dozeState);
    EditorPan(960, 800);
    constrain_start = 0;
}

/* InitMap */
static void
init_map(void)
{
    DoSetMapState(map_view, ALMAP);
    Kick();
}

/* ShowEditorOf, with NewEditorOf and MakeWindow.editor (weditor.tcl) */
static void
show_editor(void)
{
    if (editor_view == NULL) {
        EditorMake();
        editor_auto_goto = 0;
        init_editor();
        ClockSettle();
    }
    ClockSettle();
    UpdateEditors();
    Kick();
    UpdateMaps();
    Kick();
}

/* ShowMapOf, with NewMapOf and MakeWindow.map (wmap.tcl) */
static void
show_map(void)
{
    if (map_view == NULL) {
        MapMake();
        init_map();
    }
    ClockSettle();
    UpdateMaps();
    Kick();
}

/* UIPlayGame. When the program starts a game the views don't exist yet, as
 * in the original, and StartGame makes them. */
static void
play_game(void)
{
    playing = 1;
    Resume();
    Kick();
    set_speed(3);
    SetAutoGoto(1);
    set_priority(priority);
    if (editor_view != NULL) {
        init_head();
        show_editor();
        show_map();
    }
    SetNeedRest(10);
}

/* The original names its script and folders in the first calls it logs.
 * The port logs the reference's (docs/STUB_SPEC.md, section 10). */
void
StartGame(void)
{
    sim = MakeNewSim();
    CallLog("source ref/patches/headless/headless.tcl");
    sim_init();
    CallLog("UIStartMicropolis {ref/micropolis-activity} "
            "{ref/micropolis-activity/res/} {}");
    /* UIStartMicropolis */
    InitGame();
    Kick();
    GameStarted();
    Kick();
    ClockSettle();
    /* AddPlayer, PrepHead */
    if (playing) {
        show_editor();
        show_map();
        init_head();
    }
}

void
PlatformInit(void)
{
}

/* UINewGame */
void
UINewGame(void)
{
    CallLog("UINewGame");
    old_budget = 0;
    InitGame();
    Kick();
    EraseOverlay();
    if (editor_view != NULL)
        init_editor();
    if (map_view != NULL)
        init_map();
    ClockSettle();
    UpdateMaps();
    Kick();
}

/* UIStartScenario. The original keeps a history of the maps it has shown,
 * and does nothing if the last one is asked for again. The port has no
 * map history, and always loads. */
void
UIStartScenario(int scenario)
{
    Call("UIStartScenario %d", scenario);
    LoadScenario((short)scenario);
    play_game();
}

/* UIStartLoad: LoadCity has loaded it already. */
void
UIStartLoad(void)
{
    CallLog("UIStartLoad");
    play_game();
}

/* UIDidLoadCity */
void
UIDidLoadCity(void)
{
    CallLog("UIDidLoadCity");
    game_level = -1;
    if (playing)
        play_game();
}

/* UIDidntLoadCity: the city's file is missing or isn't a city. */
void
UIDidntLoadCity(const char *msg)
{
    Call("UIDidntLoadCity {%s}", msg);
    FillMap(0);
    UpdateMaps();
    Kick();
}

/* UIGenerateNewCity, DoNewCity. The city's level is the last one
 * UISetGameLevel reported. The four levels of the terrain are set to
 * what they are. setCityName may write into the name, and CityName goes on
 * pointing at it. */
static void
new_city(void)
{
    static char name[8];
    int level, seed;

    if (game_level == -1)
        game_level = 0;
    level = game_level;
    seed = Rand16();
    SetTreeLevel(TreeLevel);
    SetLakeLevel(LakeLevel);
    SetCurveLevel(CurveLevel);
    SetCreateIsland(CreateIsland);
    GenerateSomeCity(seed);
    strcpy(name, "NowHere");
    setCityName(name);
    SetGameLevelFunds((short)level);
    play_game();
}

/* UIPlayNewCity */
void
UIPlayNewCity(void)
{
    CallLog("UIPlayNewCity");
    new_city();
}

/* UIDidGenerateNewCity */
void
UIDidGenerateNewCity(void)
{
    CallLog("UIDidGenerateNewCity");
    sim_update();
}

/* UISetGameLevel */
void
UISetGameLevel(int level)
{
    Call("UISetGameLevel %d", level);
    game_level = level;
}

/* ---- calls that change the core ---------------------------------------- */

/* UIMakeSound. A monster's roar asks for MonsterSpeed, which is Rand(40) +
 * 70 from the simulation's generator (docs/STUB_SPEC.md, section 9). */
void
UIMakeSound(const char *channel, const char *id)
{
    Call("UIMakeSound \"%s\" \"%s\"", channel, id);
    if (strstr(id, "[MonsterSpeed]"))
        Rand(40);
}

/* UIAutoGoto. The map moves only if the editor's own switch is on. */
void
UIAutoGoto(int x, int y)
{
    Call("UIAutoGoto %d %d", x, y);
    if (editor_auto_goto) {
        UpdateMaps();
        Kick();
    }
}

/* DropFireBombs */
void
DropFireBombs(void)
{
    CallLog("DropFireBombs");
    FireBomb();
    ClockTimer(300000L, CLOCK_FIRE_BOMB);
    ClockTimer(600000L, CLOCK_FIRE_BOMB);
    ClockTimer(900000L, CLOCK_FIRE_BOMB);
}

/* UILoseGame */
void
UILoseGame(void)
{
    CallLog("UILoseGame");
    game_lost = 1;
    Pause();
    Kick();
}

/* ---- the budget (docs/STUB_SPEC.md, section 3) ------------------------- */

/* What "sim RoadFund" and the others give: the percent, cut twice
 * (BUG-004). */
static int
percent_of(float fund)
{
    return (int)((double)fund * 100.0);
}

/* UIShowBudgetAndWait, the procedure. The menu's Budget entry runs it
 * itself (whead.tcl:365), so that is not a logged call. */
void
BudgetOpen(void)
{
    if (old_budget == 0) {
        old_road = percent_of(roadPercent);
        old_fire = percent_of(firePercent);
        old_police = percent_of(policePercent);
        old_tax = CityTax;
        old_budget = 1;
    }
    budget_open = 1;
    Pause();
    Kick();
    UpdateBudget();
    Kick();
    UpdateBudgetWindow();
    Kick();
}

/* The core's call. It returns at once; the frame goes on and spends. */
void
UIShowBudgetAndWait(void)
{
    CallLog("UIShowBudgetAndWait");
    BudgetOpen();
}

/* BudgetContinue */
void
BudgetContinue(void)
{
    old_budget = 0;
    budget_open = 0;
    Resume();
    Kick();
}

/* BudgetReset */
void
BudgetReset(void)
{
    SetRoadFund(old_road);
    SetFireFund(old_fire);
    SetPoliceFund(old_police);
    SetTaxRate(old_tax);
    old_budget = 0;
}

/* BudgetCancel */
void
BudgetCancel(void)
{
    BudgetReset();
    budget_open = 0;
    Resume();
    Kick();
}

/* ---- the player -------------------------------------------------------- */

/* DoLoadCity. UIDidLoadCity plays it. */
void
GameLoadCity(char *path)
{
    game_lost = 0;
    budget_open = 0;
    LoadCity(path);
}

/* UIStartScenario, as the scenario picker runs it. */
void
GameLoadScenario(int scenario)
{
    game_lost = 0;
    budget_open = 0;
    LoadScenario((short)scenario);
    play_game();
}

/* UIPlayNewCity, as the player asks for it. */
void
GameNewCity(int level)
{
    game_lost = 0;
    budget_open = 0;
    game_level = level;
    new_city();
}

/* EditorSetTool */
void
GameSetTool(int state)
{
    setWandState(editor_view, (short)state);
}

/* PanView, with FollowView. The editor's skips goes to 0, or to 999999 when
 * animation is off. The original first takes the least skips of the
 * window's editors, but there is one, and its skips is only ever 0 or
 * 999999, which FollowView turns to 0. "Update" then sets skip to 0. */
void
GamePan(int x, int y)
{
    editor_view->follow = NULL;
    editor_view->skips = DoAnimation ? 0 : 999999;
    editor_view->skip = 0;
    EditorPan(x, y);
}

/* EditorTool, before its view command: a constrained drag picks its way
 * once it is more than a tile from where it started. */
static void
track_drag(int x, int y)
{
    int dx, dy;

    if (!constrain_start)
        return;
    dx = x - constrain_x;
    dy = y - constrain_y;
    if ((dx > 16) || (dx < -16)) {
        EditorConstrain(-1, constrain_y);
        constrain_start = 0;
    } else if ((dy > 16) || (dy < -16)) {
        EditorConstrain(constrain_x, -1);
        constrain_start = 0;
    }
}

/* EditorToolDown. x and y are in the editor's window. */
void
GameToolDown(int constrain, int x, int y)
{
    constrain_start = constrain;
    if (constrain) {
        constrain_x = x;
        constrain_y = y;
        EditorConstrain(x, y);
    }
    ToolDown(editor_view, x, y);
    Kick();
    SetNeedRest(5);
}

/* EditorToolDrag */
void
GameToolDrag(int x, int y)
{
    track_drag(x, y);
    ToolDrag(editor_view, x, y);
    Kick();
    SetNeedRest(5);
}

/* EditorToolUp */
void
GameToolUp(int x, int y)
{
    track_drag(x, y);
    ToolUp(editor_view, x, y);
    Kick();
    constrain_start = 0;
    EditorConstrain(-1, -1);
    UpdateMaps();
    Kick();
    UpdateEditors();
    Kick();
    SetNeedRest(5);
}

/* The Priority menu (whead.tcl:313-337) */
void
GamePriority(int index)
{
    priority = index;
    set_priority(index);
}

int
GamePriorityNow(void)
{
    return priority;
}

/* SetSpeedTime */
void
GameSpeed(int speed)
{
    set_speed(speed);
}

/* TogglePause: it always resumes at speed 3. */
void
GameTogglePause(void)
{
    set_speed((!playing || SimSpeed) ? 0 : 3);
}

/* UIMakeMonster. Tcl draws the two numbers before it calls MakeMonster,
 * which takes no notice of them. */
void
GameMonster(void)
{
    Rand(120);
    Rand(100);
    MakeMonster();
}

/* SetEditorAutoGoto */
void
GameEditorAutoGoto(int on)
{
    editor_auto_goto = on;
}

int
GameAutoGoto(void)
{
    return editor_auto_goto;
}
