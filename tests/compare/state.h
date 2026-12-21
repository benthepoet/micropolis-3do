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

extern const char *const state_cities[];        /* their files' names */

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

/* As in view.h, with CAM not defined. */
typedef struct {
    int editors;
    unsigned char *editor;
    int maps;
    void *map;
    int graphs;
    void *graph;
    int dates;
    void *date;
    int sprites;
    Sprite *sprite;
    void *overlay;
} Sim;

#define TYPES 8                 /* 1 to 8 */
#define SPRITES 12

extern Sim *ref_sim, *sim;
extern Sprite *ref_GlobalSprites[TYPES + 1];
extern short ref_Cycle, ref_TotalPop, ref_PolMaxX, ref_PolMaxY;
extern short ref_MessagePort, ref_LastPicNum;
extern int ref_DoAnimation;


/* Each side's SPRITES sprites, of every type at least once. */
extern Sprite *ref_made[SPRITES], *made[SPRITES];

/* state_start, and an empty sprite list. */
void sim_start(void);

/* ... and the sprites. */
void sprites_start(void);

/* New values for a sprite, on the map or a little off it. */
void sprite_random(Sprite *s);

/* New values for the sprites, and for what a generator or a message can
 * depend on. Every fourth i, one type's sprite is missing. */
void world_random(int i);

/* core/sim.h's SimView. */
struct port_view {
    void *next;
    void *follow;
    char *title;
    short map_state, tool_state, tool_state_save, super_user;
    int visible, invalid, skips, skip, update, updates;
    short tool_x, tool_y;
    int w_width, w_height, pan_x, pan_y, last_x, last_y;
    char *track_info;
    int overlay_mode;
};

/* Two editor views and two map views (screen.c), the same on both sides.
 * Once a case; then new values for all four; then linked into each sim for
 * the calls only, because they are outside the engine's memory; and
 * compared. */
void screen_start(void);
void screen_views(void);
void screen_attach(int editors, int maps);
void screen_detach(void);
void screen_same(long a, long b);

/* State k's map, and everything a start sets, holding something else
 * (start.c). */
void old_game(int k);

/* The jobs waiting in the original's idle queue against the port's: how
 * many, and nothing else is there but the drawing of views. Then both are
 * emptied. */
void screen_idle(const char *what, long a, long b);

#endif
