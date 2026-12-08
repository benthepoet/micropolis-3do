/* SPDX-License-Identifier: GPL-3.0-or-later
 * M0a Norcroft spike: header shim. The 3DO has no such header. This
 * declares only what the pinned sim sources name; nothing here is
 * implemented. Not part of core/.
 */
#ifndef SHIM_XLIB_H
#define SHIM_XLIB_H
typedef unsigned long XID;
typedef XID Window, Pixmap, Colormap, Cursor, Drawable, Font, KeySym;
typedef unsigned long Atom, Time, VisualID;
typedef int Bool, Status;
typedef struct _XDisplay Display;
typedef struct _XGC *GC;
typedef struct _Visual Visual;
typedef struct _Screen Screen;
typedef struct _XImage XImage;
typedef struct _XFontStruct { Font fid; int ascent, descent; } XFontStruct;
typedef struct { short x, y; } XPoint;
typedef struct { short x, y; unsigned short width, height; } XRectangle;
typedef struct { unsigned long pixel; unsigned short red, green, blue; char flags, pad; } XColor;
typedef struct { int type; int count; } XExposeEvent;
typedef struct { int type; int state; } XVisibilityEvent;
typedef struct { int type; int width, height; } XConfigureEvent;
typedef union { int type; XExposeEvent xexpose; XVisibilityEvent xvisibility;
                XConfigureEvent xconfigure; long pad[24]; } XEvent;
/* Event types, masks and GC enums (values from X11/X.h). */
#define Expose 12
#define VisibilityNotify 15
#define DestroyNotify 17
#define UnmapNotify 18
#define MapNotify 19
#define ConfigureNotify 22
#define ExposureMask (1L<<15)
#define VisibilityChangeMask (1L<<16)
#define StructureNotifyMask (1L<<17)
#define VisibilityFullyObscured 2
#define LineSolid 0
#define CapButt 1
#define JoinMiter 0
#define JoinBevel 2
#define FillSolid 0
#define FillOpaqueStippled 3
#define CoordModeOrigin 0
typedef struct { int function; } XGCValues;
#define None 0L
#define True 1
#define False 0
#endif
