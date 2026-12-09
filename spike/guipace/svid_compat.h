/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Build shim for the original GUI game on current glibc.
 *
 * TclX's tclxfmat.c (Linux config) defines the SVID matherr() hook and
 * names its error types. glibc 2.27 removed that interface: the names
 * are gone and matherr() is never called. Declaring them lets the file
 * compile; since nothing calls matherr(), no behaviour changes.
 */
#ifndef SVID_COMPAT_H
#define SVID_COMPAT_H
#ifndef DOMAIN
#define DOMAIN    1
#define SING      2
#define OVERFLOW  3
#define UNDERFLOW 4
#define TLOSS     5
#define PLOSS     6
struct exception {
  int type;
  char *name;
  double arg1;
  double arg2;
  double retval;
};
#endif
#endif
