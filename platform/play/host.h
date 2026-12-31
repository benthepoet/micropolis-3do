/* SPDX-License-Identifier: GPL-3.0-or-later */
/* host.c's extras for main.c. */
#ifndef HOST_H
#define HOST_H

/* Seeds the city's random numbers when a game starts. */
extern unsigned long host_seed;
/* Reads a file of this many bytes into memory, for the core's next FileOpen
 * of that name. Returns 0 if it can't, or if the file isn't that long. */
int host_ready(const char *name, long size);
/* The file host_ready read last, until the core opens it, or NULL. */
const char *host_kept(void);
/* Frees it. */
void host_drop(void);

#endif
