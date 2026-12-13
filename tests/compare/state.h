/* SPDX-License-Identifier: GPL-3.0-or-later */
/* States to start the map functions from. */
#ifndef STATE_H
#define STATE_H

#define WORLD_X 120
#define WORLD_Y 100
#define HWLDX 60
#define HWLDY 50
#define QWX 30
#define QWY 25
#define SmX 15
#define SmY 13

extern short *ref_Map[WORLD_X];
extern unsigned char *ref_PopDensity[HWLDX], *ref_TrfDensity[HWLDX];
extern unsigned char *ref_PollutionMem[HWLDX], *ref_LandValueMem[HWLDX];
extern unsigned char *ref_CrimeMem[HWLDX], *ref_tem[HWLDX], *ref_tem2[HWLDX];
extern unsigned char *ref_TerrainMem[QWX], *ref_Qtem[QWX];
extern short ref_RateOGMem[SmX][SmY], ref_FireStMap[SmX][SmY];
extern short ref_PoliceMap[SmX][SmY], ref_PoliceMapEffect[SmX][SmY];
extern short ref_FireRate[SmX][SmY], ref_ComRate[SmX][SmY];
extern short ref_STem[SmX][SmY];
extern short ref_SMapX, ref_SMapY;
extern unsigned long ref_rand__next;

/* How many states state_set has: every bundled city, then random maps. */
#define CITIES 24
#define STATES (CITIES + 40)

/* Both sides get their memory. Once a case, before state_set. */
void state_start(void);

/* Sets the original's map to state k's, and fills every overlay and the
 * generator with random values. cmp_sync gives them to the port. */
void state_set(int k);

/* A random whole number from low to high. */
int state_random(int low, int high);

/* A SimSprite, as in view.h. */
typedef struct Sprite {
    struct Sprite *next;
    char *name;
    int type, frame, x, y, width, height, x_offset, y_offset, x_hot, y_hot;
    int orig_x, orig_y, dest_x, dest_y, count, sound_count, dir, new_dir;
    int step, flag, control, turn, accel, speed;
} Sprite;

#endif
