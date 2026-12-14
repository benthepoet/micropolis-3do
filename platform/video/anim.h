/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef ANIM_H
#define ANIM_H

#define ANIM_FRAMES 8
/* The frame the preview's check holds (platform/preview/check.sh). */
#define CHECK_FRAME 3

/* What tile t shows at frame f of the display's own clock:
 * anim_frames[f][t]. */
extern unsigned short anim_frames[ANIM_FRAMES][1024];

/* What map value v, with the animation bit (0x800) set, shows at (x, y).
 * Fires near each other start on different frames, so that they don't
 * flicker together. The simulation starts them at random ones. */
#define ANIM_IS_FIRE(v) (((v) & 1016) == 56)
#define ANIM_SHOWN(frames, v, x, y, f) \
    ((frames)[(ANIM_IS_FIRE(v) ? (f) + (x) * 5 + (y) * 3 : (f)) & \
              (ANIM_FRAMES - 1)][(v) & 1023])

void anim_init(void);

#endif
