/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The core's two views, one editor and one map (docs/STUB_SPEC.md,
 * section 7), and the chalk's lines. How many views there are and when
 * each updates is state; where the editor looks decides only which point
 * of the map a tool gets. Nothing here draws. */
#include "string.h"

#include "../../core/sim.h"
#include "../../core/platform_api.h"
#include "game.h"

#define MAP_PIXELS_W (WORLD_X * 16)
#define MAP_PIXELS_H (WORLD_Y * 16)
#define POINT_BATCH 32

SimView *editor_view, *map_view;
int editor_w = 256, editor_h = 256;
int editor_shake_x, editor_shake_y;
EditorPlace editor_place = { 0, 0, 0, 0, 0, 0, -1, -1 };

/* DoAdjustPan (w_x.c): which tiles the view shows. */
static void
adjust_place(const SimView *view)
{
    EditorPlace *p = &editor_place;
    int ww2 = view->w_width >> 1, wh2 = view->w_height >> 1;
    int px = view->pan_x, py = view->pan_y;

    if ((p->tile_x = ((px - ww2) >> 4)) < 0)
        p->tile_x = 0;
    if ((p->tile_y = ((py - wh2) >> 4)) < 0)
        p->tile_y = 0;
    p->tile_width = ((15 + px + ww2) >> 4);
    p->tile_height = ((15 + py + wh2) >> 4);
    if (p->tile_width > WORLD_X)
        p->tile_width = WORLD_X;
    p->tile_width -= p->tile_x;
    if (p->tile_height > WORLD_Y)
        p->tile_height = WORLD_Y;
    p->tile_height -= p->tile_y;
    if (p->tile_width > (p->m_width >> 4))
        p->tile_width = (p->m_width >> 4);
    if (p->tile_height > (p->m_height >> 4))
        p->tile_height = (p->m_height >> 4);
}

/* DoAdjustPan, without its drawing. */
static void
adjust_pan(SimView *view)
{
    adjust_place(view);
    view->overlay_mode = 0;
    view->invalid = 1;
    if (SimSpeed == 0)
        ViewRedraw(view);
    RedrawMaps();
}

/* DoResizeView (w_x.c): the sizes. */
void
ViewInit(SimView *view, int class, int w, int h)
{
    view->w_width = w;
    view->w_height = h;
    if (class == Editor_Class) {
        editor_place.m_width = (w + 31) & (~15);
        editor_place.m_height = (h + 31) & (~15);
        adjust_pan(view);
    }
}

/* EditorCmdPan and DoPanTo (w_editor.c, w_x.c). Its "x > i_width" lets
 * i_width itself through. */
void
EditorPan(int x, int y)
{
    SimView *view = editor_view;

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > MAP_PIXELS_W) x = MAP_PIXELS_W - 1;
    if (y > MAP_PIXELS_H) y = MAP_PIXELS_H - 1;
    if ((view->pan_x != x) || (view->pan_y != y)) {
        view->pan_x = x;
        view->pan_y = y;
        adjust_pan(view);
    }
    Kick();
}

/* The camera is the platform's (docs/STUB_SPEC.md, section 7): this moves it
 * so that the editor shows a point of the map, and changes no state. */
void
EditorLook(int x, int y)
{
    editor_view->pan_x = x;
    editor_view->pan_y = y;
    adjust_place(editor_view);
}

/* EditorCmdToolConstrain, with ViewToTileCoords (w_x.c). x or y of -1
 * leaves that way free. */
void
EditorConstrain(int x, int y)
{
    EditorPlace *p = &editor_place;
    int tx, ty;

    tx = (editor_view->pan_x - ((editor_view->w_width >> 1) - x)) >> 4;
    ty = (editor_view->pan_y - ((editor_view->w_height >> 1) - y)) >> 4;
    if (tx < 0) tx = 0;
    if (tx >= WORLD_X) tx = WORLD_X - 1;
    if (ty < 0) ty = 0;
    if (ty >= WORLD_Y) ty = WORLD_Y - 1;
    if (tx < p->tile_x)
        tx = p->tile_x;
    if (tx >= p->tile_x + p->tile_width)
        tx = p->tile_x + p->tile_width - 1;
    if (ty < p->tile_y)
        ty = p->tile_y;
    if (ty >= p->tile_y + p->tile_height)
        ty = p->tile_y + p->tile_height - 1;
    p->tool_x_const = (x == -1) ? -1 : tx;
    p->tool_y_const = (y == -1) ? -1 : ty;
}

/* ViewToPixelCoords (w_x.c). Only the editor has tools. */
void
ViewPixel(const void *view, int x, int y, int *outx, int *outy)
{
    const SimView *v = (const SimView *)view;
    const EditorPlace *p = &editor_place;

    x = v->pan_x - ((v->w_width >> 1) - x);
    y = v->pan_y - ((v->w_height >> 1) - y);
    if (x < 0) x = 0;
    if (x >= (WORLD_X << 4)) x = (WORLD_X << 4) - 1;
    if (y < 0) y = 0;
    if (y >= (WORLD_Y << 4)) y = (WORLD_Y << 4) - 1;

    if (x < (p->tile_x << 4))
        x = (p->tile_x << 4);
    if (x >= ((p->tile_x + p->tile_width) << 4))
        x = ((p->tile_x + p->tile_width) << 4) - 1;
    if (y < (p->tile_y << 4))
        y = (p->tile_y << 4);
    if (y >= ((p->tile_y + p->tile_height) << 4))
        y = ((p->tile_y + p->tile_height) << 4) - 1;

    if (p->tool_x_const != -1)
        x = (p->tool_x_const << 4) + 8;
    if (p->tool_y_const != -1)
        y = (p->tool_y_const << 4) + 8;
    *outx = x;
    *outy = y;
}

/* headless_new_editor and headless_new_map (driver.c), which stand for
 * the original's editorview and mapview commands (w_tk.c, TileViewCmd). The
 * rest of each window script is make_editor and make_map, in game.c. */
void
EditorMake(void)
{
    editor_view = (SimView *)MemAllocZero(sizeof(SimView));
    InitNewView(editor_view, "MicropolisEditor", Editor_Class, editor_w,
                editor_h);
    DoNewEditor(editor_view);
    ViewRedraw(editor_view);
    editor_view->visible = 1;
}

void
MapMake(void)
{
    map_view = (SimView *)MemAllocZero(sizeof(SimView));
    InitNewView(map_view, "MicropolisMap", Map_Class, MAP_W, MAP_H);
    DoNewMap(map_view);
    ViewRedraw(map_view);
    map_view->invalid = 1;
    map_view->update = 1;
    DoUpdateMap(map_view);
    map_view->visible = 1;
}

/* Nothing is drawn yet, so nothing waits to be. In the original a redraw
 * runs DisplayTileView, which updates the view again if its window shows.
 * The reference's windows never do (driver.c), and the platform draws from
 * the core's arrays instead (docs/STUB_SPEC.md, section 7). */
void
ViewRedraw(const void *view)
{
    (void)view;
}

void
ViewRedrawCancel(const void *view)
{
    (void)view;
}

void
DrawEditor(const void *view, int redraw, int dx, int dy)
{
    (void)view;
    (void)redraw;
    editor_shake_x = dx;
    editor_shake_y = dy;
}

void
DrawMap(const void *view, int redraw, int dx, int dy)
{
    (void)view;
    (void)redraw;
    (void)dx;
    (void)dy;
}

void
DrawGraphs(void)
{
}

void
ShowFrame(void)
{
}

/* The original's NewInk, StartInk, AddInk, FreeInk and EraseOverlay
 * (w_x.c). Where AddInk calls realloc, a line grows by a new block and a
 * copy. */
static Ink *old_ink;

Ink *
InkStart(int x, int y)
{
    Ink *ink;

    if (old_ink) {
        ink = old_ink;
        old_ink = old_ink->next;
    } else {
        ink = (Ink *)MemAlloc(sizeof(Ink));
        ink->maxlength = POINT_BATCH;
        ink->points = (XPoint *)MemAlloc(POINT_BATCH * (int)sizeof(XPoint));
    }
    ink->color = COLOR_WHITE;
    ink->next = NULL;
    ink->length = 1;
    ink->left = ink->right = ink->last_x = x;
    ink->top = ink->bottom = ink->last_y = y;
    ink->points[0].x = (short)x;
    ink->points[0].y = (short)y;
    return ink;
}

void
InkAdd(Ink *ink, int x, int y)
{
    SimView *view = editor_view;
    int dx = x - ink->last_x;
    int dy = y - ink->last_y;
    int left, right, top, bottom, vleft, vtop;

    if ((dx == 0) && (dy == 0))
        return;
    if (ink->length >= ink->maxlength) {
        XPoint *points = (XPoint *)MemAlloc((ink->maxlength + POINT_BATCH) *
                                            (int)sizeof(XPoint));

        memcpy(points, ink->points, ink->length * sizeof(XPoint));
        MemFree(ink->points);
        ink->points = points;
        ink->maxlength += POINT_BATCH;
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

    left = ((ink->last_x < x) ? ink->last_x : x) - 5;
    right = ((ink->last_x < x) ? x : ink->last_x) + 5;
    top = ((ink->last_y < y) ? ink->last_y : y) - 5;
    bottom = ((ink->last_y < y) ? y : ink->last_y) + 5;
    vleft = view->pan_x - (view->w_width / 2);
    vtop = view->pan_y - (view->w_height / 2);
    if ((right >= vleft) && (left <= vleft + view->w_width) &&
        (bottom >= vtop) && (top <= vtop + view->w_height)) {
        view->overlay_mode = 0;
        ViewRedraw(view);
    }
    ink->last_x = x;
    ink->last_y = y;
}

void
InkErase(Ink *ink)
{
    ink->next = old_ink;
    old_ink = ink;
}

void
EraseOverlay(void)
{
    Ink *ink;

    while (sim->overlay) {
        ink = sim->overlay;
        sim->overlay = ink->next;
        InkErase(ink);
    }
}
