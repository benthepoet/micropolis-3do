/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Headless reference: no-op stand-ins for the Tk, X11, Xpm and XShm
 * functions the pinned Micropolis source links against.
 *
 * Part of the reviewed patch layer (ref/patches/README.md). Only the
 * reference build uses it; it is never part of core/ or the 3DO build.
 *
 * Every function here only draws, talks to the X server or manages
 * windows. None of them is reached on a path that changes simulation
 * state, except through its return value, so each returns 0 (failure,
 * None or NULL). The functions with behaviour the simulation can
 * observe (timers, idle callbacks, Tcl_Eval, Tk_GetUid) live in
 * tk_events.c instead.
 *
 * The list was generated from the link's undefined symbols. Definitions
 * are deliberately unprototyped (K&R) so one stub fits every signature
 * under the i386 cdecl ABI. Every caller passes and returns ints or
 * pointers, never doubles or structs.
 */

/* Tk globals (types from src/tk/tkint.h, tk.h, tkcolor.c). */
char *TK_CreateColormap = 0;
char *TK_Library = "/nonexistent";
int tkCollapseMotion = 1;
int tkMustExit = 0;
char *tkDisabledUid = "disabled";
char *tkNormalUid = "normal";
unsigned long tk_RootWindow = 0;

int TkBindError() { return 0; }
int TkDisplayChars() { return 0; }
int TkMeasureChars() { return 0; }
int Tk_3DBorderColor() { return 0; }
int Tk_ChangeWindowAttributes() { return 0; }
int Tk_ConfigureInfo() { return 0; }
int Tk_ConfigureWidget() { return 0; }
int Tk_CreateEventHandler() { return 0; }
int Tk_CreateFileHandler() { return 0; }
int Tk_CreateMainWindow() { return 0; }
int Tk_CreateWindowFromPath() { return 0; }
int Tk_DefaultColormap() { return 0; }
int Tk_DefaultDepth() { return 0; }
int Tk_DefaultGC() { return 0; }
int Tk_DefaultVisual() { return 0; }
int Tk_DeleteFileHandler() { return 0; }
int Tk_DestroyWindow() { return 0; }
int Tk_Draw3DRectangle() { return 0; }
int Tk_EventuallyFree() { return 0; }
int Tk_Fill3DRectangle() { return 0; }
int Tk_Free3DBorder() { return 0; }
int Tk_FreeColor() { return 0; }
int Tk_FreeCursor() { return 0; }
int Tk_FreeFontStruct() { return 0; }
int Tk_FreeGC() { return 0; }
int Tk_FreePixmap() { return 0; }
int Tk_GeometryRequest() { return 0; }
int Tk_Get3DBorder() { return 0; }
int Tk_GetColor() { return 0; }
int Tk_GetGC() { return 0; }
int Tk_GetPixmap() { return 0; }
int Tk_MainLoop() { return 0; }
int Tk_MakeWindowExist() { return 0; }
int Tk_MapWindow() { return 0; }
int Tk_MoveWindow() { return 0; }
int Tk_NameToWindow() { return 0; }
int Tk_Preserve() { return 0; }
int Tk_Release() { return 0; }
int Tk_SetBackgroundFromBorder() { return 0; }
int Tk_SetClass() { return 0; }
int Tk_SetInternalBorder() { return 0; }
int Tk_SetWindowBackground() { return 0; }
int Tk_ShareEvents() { return 0; }
int Tk_SizeOfPixmap() { return 0; }
int Tk_UnmapWindow() { return 0; }
int Tk_UnshareEvents() { return 0; }
int XClearArea() { return 0; }
int XClearWindow() { return 0; }
int XCopyArea() { return 0; }
int XCreateGC() { return 0; }
int XCreateImage() { return 0; }
int XCreatePixmap() { return 0; }
int XCreatePixmapFromBitmapData() { return 0; }
int XDrawLine() { return 0; }
int XDrawLines() { return 0; }
int XDrawRectangle() { return 0; }
int XDrawSegments() { return 0; }
int XDrawString() { return 0; }
int XFillArc() { return 0; }
int XFillRectangle() { return 0; }
int XFlush() { return 0; }
int XFreeGC() { return 0; }
int XFreePixmap() { return 0; }
int XGrabPointer() { return 0; }
int XPutImage() { return 0; }
int XQueryExtension() { return 0; }
int XQueryPointer() { return 0; }
int XRaiseWindow() { return 0; }
int XServerVendor() { return 0; }
int XSetBackground() { return 0; }
int XSetClipMask() { return 0; }
int XSetClipOrigin() { return 0; }
int XSetDashes() { return 0; }
int XSetErrorHandler() { return 0; }
int XSetFillStyle() { return 0; }
int XSetFont() { return 0; }
int XSetForeground() { return 0; }
int XSetGraphicsExposures() { return 0; }
int XSetLineAttributes() { return 0; }
int XSetStipple() { return 0; }
int XSetTSOrigin() { return 0; }
int XShapeCombineMask() { return 0; }
int XShapeQueryExtension() { return 0; }
int XShmAttach() { return 0; }
int XShmCreateImage() { return 0; }
int XShmCreatePixmap() { return 0; }
int XShmDetach() { return 0; }
int XShmQueryVersion() { return 0; }
int XSync() { return 0; }
int XSynchronize() { return 0; }
int XTextExtents() { return 0; }
int XUngrabPointer() { return 0; }
int XWarpPointer() { return 0; }
int XpmReadFileToImage() { return 0; }
int XpmReadFileToPixmap() { return 0; }
