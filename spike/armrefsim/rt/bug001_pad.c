/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * BUG-001 layout pad for the ARMulator refsim (see the Makefile and
 * docs/M0A_ARMULATOR.md). Linked straight after s_eval.o, so the
 * out-of-bounds ProblemVotes[10]++ in VoteProblems lands here, as it
 * lands in the dead ProblemOrder[0] in the gcc reference, rather than in
 * s_msg.c's LastMessage. Nothing reads it. Large enough that Norcroft
 * places it in the zero-initialised area (it puts small objects in the
 * initialised data area).
 */
short bug001_pad[16];
