/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The call log (docs/STUB_SPEC.md, section 10), and the UI calls that do
 * nothing to the core: section 11's "None". The rest are in game.c. The
 * texts are the original's, from its Eval calls. */
#include "stdarg.h"
#include "stdio.h"

#include "../../core/sim.h"
#include "../../core/platform_api.h"
#include "game.h"

unsigned long CallHash = 2166136261UL;
void (*CallShow)(const char *text);

/* FNV-1a over each text and a newline, as hl_calllog in
 * ref/patches/headless/driver.c. */
void
CallLog(const char *text)
{
    const char *s;
    unsigned long h = CallHash;

    for (s = text; *s; s++)
        h = ((h ^ (unsigned long)(unsigned char)*s) * 16777619UL)
            & 0xffffffffUL;
    CallHash = ((h ^ 10UL) * 16777619UL) & 0xffffffffUL;
    if (CallShow)
        CallShow(text);
}

/* The longest text is an evaluation's or a file name's, well under this. */
void
Call(const char *format, ...)
{
    static char text[2048];
    va_list args;

    va_start(args, format);
    vsprintf(text, format, args);
    va_end(args);
    CallLog(text);
}

static const char *
view_name(const void *view)
{
    if (view != NULL && view == (const void *)editor_view)
        return ".head0.col2.editor1.centerframe.view";
    if (view != NULL && view == (const void *)map_view)
        return ".head0.col1.w2.map2.centerframe.view";
    return "?";
}

void
UIInitializeSound(void)
{
    CallLog("UIInitializeSound");
}

void
UIShutDownSound(void)
{
    CallLog("UIShutDownSound");
}

void
UIStartSound(const char *channel, const char *id)
{
    Call("UIStartSound %s %s", channel, id);
}

void
UIStopSound(const char *id)
{
    Call("UIStopSound %s", id);
}

void
UISoundOff(void)
{
    CallLog("UISoundOff");
}

void
UIMakeSoundOn(const void *view, const char *channel, const char *id)
{
    Call("UIMakeSoundOn %s \"%s\" \"%s\"", view_name(view), channel, id);
}

void
UIReallyStartGame(void)
{
    CallLog("UIReallyStartGame");
}

void
UIDidLoadScenario(void)
{
    CallLog("UIDidLoadScenario");
}

void
UISaveCityAs(void)
{
    CallLog("UISaveCityAs");
}

void
UIDidSaveCity(void)
{
    CallLog("UIDidSaveCity");
}

void
UIDidntSaveCity(const char *msg)
{
    Call("UIDidntSaveCity {%s}", msg);
}

void
UISetSpeed(int speed)
{
    Call("UISetSpeed %d", speed);
}

void
UISetCityName(const char *name)
{
    Call("UISetCityName {%s}", name);
}

void
UISetFunds(const char *text)
{
    Call("UISetFunds {%s}", text);
}

void
UISetDate(const char *text, int month, int year)
{
    Call("UISetDate {%s} %d %d", text, month, year);
}

void
UISetDemand(int r, int c, int i)
{
    Call("UISetDemand %d %d %d", r, c, i);
}

void
UISetOptions(int a, int b, int c, int d, int e, int f, int g, int h)
{
    Call("UISetOptions %d %d %d %d %d %d %d %d", a, b, c, d, e, f, g, h);
}

void
UIUpdateBudget(void)
{
    CallLog("UIUpdateBudget");
}

void
UISetBudget(const char *flow, const char *previous, const char *current,
            const char *collected, int tax)
{
    Call("UISetBudget {%s} {%s} {%s} {%s} {%d}", flow, previous, current,
         collected, tax);
}

void
UISetBudgetValues(const char *roadGot, const char *roadWant, int road,
                  const char *policeGot, const char *policeWant, int police,
                  const char *fireGot, const char *fireWant, int fire)
{
    Call("UISetBudgetValues {%s} {%s} %d {%s} {%s} %d {%s} {%s} %d",
         roadGot, roadWant, road, policeGot, policeWant, police,
         fireGot, fireWant, fire);
}

void
UIDidTool(const char *name, const void *view, int x, int y)
{
    Call("UIDidTool%s %s %d %d", name, view_name(view), x, y);
}

void
UIShowZoneStatus(const char *str, const char *s0, const char *s1,
                 const char *s2, const char *s3, const char *s4, int x, int y)
{
    Call("UIShowZoneStatus {%s} {%s} {%s} {%s} {%s} {%s} %d %d",
         str, s0, s1, s2, s3, s4, x, y);
}

void
UISetToolState(const void *view, int state)
{
    Call("UISetToolState %s %d", view_name(view), state);
}

void
UISetMapState(const void *view, int state)
{
    Call("UISetMapState %s %d", view_name(view), state);
}

void
DoPendTool(const void *view, int tool, int x, int y)
{
    Call("DoPendTool %s %d %d %d", view_name(view), tool, x, y);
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
    Call("UISetEvaluation {%s} {%s} {%s} {%s} {%s} {%s} {%s} {%s} {%s} "
         "{%s} {%s} {%s} {%s} {%s} {%s} {%s} {%s} {%s}",
         changed, score, ps0, ps1, ps2, ps3, pv0, pv1, pv2, pv3, pop, delta,
         assessed_dollars, cityclass, citylevel, goodyes, goodno, title);
}

void
UIPopUpMessage(const char *text)
{
    Call("UIPopUpMessage {%s}", text);
}

void
UISetMessage(const char *text)
{
    Call("UISetMessage {%s}", text);
}

void
UIShowPicture(int id)
{
    Call("UIShowPicture %d", id);
    /* As UIShowPictureOn (micropolis.tcl). */
    if (id == 100 && DoNotices)
        game_wins++;
}

void
UIWinGame(void)
{
    CallLog("UIWinGame");
}

void
UIEarthQuake(void)
{
    CallLog("UIEarthQuake");
}
