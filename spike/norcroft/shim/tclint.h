/* SPDX-License-Identifier: GPL-3.0-or-later
 * M0a Norcroft spike: header shim. The 3DO has no such header. This
 * declares only what the pinned sim sources name; nothing here is
 * implemented. Not part of core/.
 */
#ifndef SHIM_TCLINT_H
#define SHIM_TCLINT_H
typedef char *ClientData;
typedef struct Tcl_Interp { char *result; void (*freeProc)(); int errorLine; } Tcl_Interp;
typedef struct Tcl_HashTable { int opaque[16]; } Tcl_HashTable;
typedef struct Tcl_HashEntry { struct Tcl_HashEntry *nextPtr; ClientData clientData; } Tcl_HashEntry;
typedef struct Tcl_HashSearch { int opaque[4]; } Tcl_HashSearch;
Tcl_HashEntry *Tcl_FindHashEntry(Tcl_HashTable *table, char *key);
Tcl_HashEntry *Tcl_CreateHashEntry(Tcl_HashTable *table, char *key, int *newPtr);
#define Tcl_GetHashValue(h) ((h)->clientData)
#define Tcl_SetHashValue(h, value) ((h)->clientData = (ClientData) (value))
typedef struct Tcl_CmdBuf_ *Tcl_CmdBuf;
/* src/tcl/tcl.h (non-debug build): */
#include <stdlib.h>
#define ckalloc(x) malloc(x)
#define ckfree(x) free(x)
#define TCL_OK 0
#define TCL_ERROR 1
#define TCL_STATIC ((void (*)()) 0)
#define TCL_VOLATILE ((void (*)()) 1)
#define TCL_GLOBAL_ONLY 1
#define TCL_STRING_KEYS 0
#endif
