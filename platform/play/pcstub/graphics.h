/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Just enough of the 3DO's drawing calls for zoomtest.c to run the views on
 * the PC, and for begintest.c. Written for those tests: not the SDK's headers. The cel's fields and
 * where they are in its two PRE words are the hardware's. */
#ifndef PCSTUB_GRAPHICS_H
#define PCSTUB_GRAPHICS_H

#include <stddef.h>

typedef unsigned short u16;
typedef unsigned long u32;           /* 32 bits, with -m32 */
typedef long s32;
typedef int Err;
typedef int Item;
typedef int Coord;
typedef void CelData;

typedef struct CCB {
    u32 ccb_Flags;
    struct CCB *ccb_NextPtr;
    CelData *ccb_SourcePtr;
    void *ccb_PLUTPtr;
    Coord ccb_XPos, ccb_YPos;
    s32 ccb_HDX, ccb_HDY, ccb_VDX, ccb_VDY, ccb_HDDX, ccb_HDDY;
    u32 ccb_PIXC, ccb_PRE0, ccb_PRE1;
    s32 ccb_Width, ccb_Height;
} CCB;

typedef struct GrafCon { int pen; } GrafCon;
typedef struct Rect {
    int rect_XLeft, rect_YTop, rect_XRight, rect_YBottom;
} Rect;

/* The test looks at the last three only. */
#define CCB_NPABS 0
#define CCB_SPABS 0
#define CCB_PPABS 0
#define CCB_LDSIZE 0
#define CCB_LDPRS 0
#define CCB_LDPPMP 0
#define CCB_CCBPRE 0
#define CCB_YOXY 0
#define CCB_ACW 0
#define CCB_ACCW 0
#define CCB_ACE 0
#define CCB_USEAV 0
#define CCB_BGND 0
#define CCB_NOBLK 0
#define CCB_LDPLUT 1
#define CCB_LAST 2
#define CCB_SKIP 4

#define PRE0_BPP_1 1
#define PRE0_BPP_4 3
#define PRE0_BPP_16 6
#define PRE0_LINEAR 16
#define PRE0_VCNT_SHIFT 6
#define PRE0_VCNT_PREFETCH 1
#define PRE1_TLLSB_PDC0 0x1000
#define PRE1_WOFFSET8_SHIFT 24
#define PRE1_WOFFSET_PREFETCH 2
#define PRE1_TLHPCNT_SHIFT 0
#define PRE1_TLHPCNT_PREFETCH 1

#define MEMTYPE_ANY 0
#define MEMTYPE_CEL 0
#define MEMTYPE_VRAM 0
#define MakeRGB15(r, g, b) (((r) << 10) | ((g) << 5) | (b))
#define SetFGPen(gc, colour) ((gc)->pen = (colour))

void *LoadFile(const char *name, s32 *size, u32 type);
void UnloadFile(void *file);
void *AllocMem(s32 size, u32 type);
void FillRect(Item bitmap, GrafCon *gc, const Rect *r);
void DrawCels(Item bitmap, CCB *first);

#endif
