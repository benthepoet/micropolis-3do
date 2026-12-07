/* SPDX-License-Identifier: GPL-3.0-or-later
 * M0a Norcroft spike: header shim. The 3DO has no such header. This
 * declares only what the pinned sim sources name; nothing here is
 * implemented. Not part of core/.
 */
#ifndef SHIM_TKINT_H
#define SHIM_TKINT_H
#include "tclint.h"
#include <X11/Xlib.h>
typedef struct Tk_Window_ *Tk_Window;
typedef struct Tk_TimerToken_ *Tk_TimerToken;
typedef struct TkDisplay { Display *display; unsigned long lastEventTime; } TkDisplay;
typedef struct TkWindow { Display *display; TkDisplay *dispPtr; Window window; } TkWindow;
typedef char *Tk_Uid;
typedef struct Tk_3DBorder_ *Tk_3DBorder;
typedef struct Tk_ConfigSpec {
  int type; char *argvName; char *dbName; char *dbClass;
  char *defValue; int offset; int specFlags; void *customPtr;
} Tk_ConfigSpec;
#define Tk_Offset(type, field) ((int) ((char *) &((type *) 0)->field))
/* Values copied from src/tk/tk.h. */
#define TK_CONFIG_BOOLEAN 1
#define TK_CONFIG_INT 2
#define TK_CONFIG_DOUBLE 3
#define TK_CONFIG_STRING 4
#define TK_CONFIG_UID 5
#define TK_CONFIG_COLOR 6
#define TK_CONFIG_FONT 7
#define TK_CONFIG_BITMAP 8
#define TK_CONFIG_BORDER 9
#define TK_CONFIG_RELIEF 10
#define TK_CONFIG_CURSOR 11
#define TK_CONFIG_SYNONYM 15
#define TK_CONFIG_PIXELS 18
#define TK_CONFIG_END 22
#define TK_CONFIG_ARGV_ONLY 1
#define TK_CONFIG_COLOR_ONLY 1
#define TK_CONFIG_MONO_ONLY 2
#define TK_RELIEF_FLAT 2
/* src/tk/tk.h: window accessors are macros over Tk_FakeWin. */
typedef struct Tk_FakeWin { Display *display; char *dummy1; int screenNum;
  Visual *visual; int depth; Window window; char *dummy2; char *dummy3;
  struct Tk_FakeWin *parentPtr; char *dummy4; char *dummy5; char *pathName;
  Tk_Uid nameUid; Tk_Uid classUid; } Tk_FakeWin;
#define Tk_PathName(tkwin) (((Tk_FakeWin *) (tkwin))->pathName)
#define Tk_WindowId(tkwin) (((Tk_FakeWin *) (tkwin))->window)
#define Tk_Display(tkwin) (((Tk_FakeWin *) (tkwin))->display)
/* Pointer-returning Tk functions the sources call without declaring. */
Tk_Window Tk_CreateWindowFromPath(Tcl_Interp *interp, Tk_Window tkwin,
                                  char *pathName, char *screenName);
Tk_TimerToken Tk_CreateTimerHandler(int milliseconds, void (*proc)(),
                                    ClientData clientData);
Tk_TimerToken Tk_CreateMicroTimerHandler(int seconds, int microseconds,
                                         void (*proc)(), ClientData clientData);
Tk_Window Tk_NameToWindow(Tcl_Interp *interp, char *pathName, Tk_Window tkwin);
#endif
