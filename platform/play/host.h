/* SPDX-License-Identifier: GPL-3.0-or-later */
/* host.c's extras for main.c. */
#ifndef HOST_H
#define HOST_H

/* Seeds the city's random numbers when a game starts. */
extern unsigned long host_seed;
/* The length of a file on the disc, or -1 if it can't be read. */
long host_file_size(const char *name);

#endif
