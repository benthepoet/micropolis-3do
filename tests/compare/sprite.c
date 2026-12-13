/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The functions of w_sprite.c that make no sound, with MakeNewSim (w_x.c)
 * and tally (w_tool.c). GetSprite is in traffic.c. */
#include "compare.h"
#include "state.h"

#define TYPES 8                 /* 1 to 8 */
#define SPRITES 12
#define LOMASK 1023
#define ZONEBIT 1024
#define TRA 1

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

extern Sim *ref_sim, *sim;
extern Sprite *ref_GlobalSprites[TYPES + 1];
extern short ref_Cycle, ref_TotalPop, ref_PolMaxX, ref_PolMaxY;
extern short ref_MessagePort, ref_LastPicNum;
extern int ref_DoAnimation;

extern Sim *ref_MakeNewSim(void), *MakeNewSim(void);
extern Sprite *ref_NewSprite(char *, int, int, int);
extern Sprite *NewSprite(char *, int, int, int);
extern Sprite *ref_MakeSprite(int, int, int), *MakeSprite(int, int, int);
extern Sprite *ref_MakeNewSprite(int, int, int);
extern Sprite *MakeNewSprite(int, int, int);
extern int ref_InitSprite(Sprite *, int, int);
extern void InitSprite(Sprite *, int, int);
extern int ref_DestroyAllSprites(void), ref_DestroySprite(Sprite *);
extern void DestroyAllSprites(void), DestroySprite(Sprite *);
extern int ref_DoTrainSprite(Sprite *);
extern void DoTrainSprite(Sprite *);
extern int ref_CheckSpriteCollision(Sprite *, Sprite *);
extern int CheckSpriteCollision(Sprite *, Sprite *);
extern short ref_SpriteNotInBounds(Sprite *), SpriteNotInBounds(Sprite *);
extern short ref_GetChar(int, int), GetChar(int, int);
extern short ref_TurnTo(int, int), TurnTo(int, int);
extern short ref_GetDir(int, int, int, int), GetDir(int, int, int, int);
extern int ref_GetDis(int, int, int, int), GetDis(int, int, int, int);
extern int ref_TryOther(int, int, int), TryOther(int, int, int);
extern int ref_CanDriveOn(int, int), CanDriveOn(int, int);
extern int ref_checkWet(int), checkWet(int);
extern int ref_tally(short), tally(short);
extern int ref_FireZone(int, int, int);
extern int ref_OFireZone(int, int, int);
extern void OFireZone(int, int, int);
extern int ref_MakeShipHere(int, int, int);
extern void MakeShipHere(int, int);

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
#define AT(name) extern int ref_##name(int, int); extern void name(int, int);
NOARGS(MakeAirCrash) NOARGS(GenerateShip) NOARGS(MakeMonster)
NOARGS(MakeTornado)
AT(Destroy) AT(StartFire) AT(GenerateTrain) AT(GenerateBus) AT(MonsterHere)
AT(GenerateCopter) AT(GeneratePlane) AT(MakeExplosion) AT(MakeExplosionAt)

static Sprite *ref_made[SPRITES], *made[SPRITES];

/* The map and an empty sprite list. Once a case. */
static void
start(void)
{
    state_start();
    ref_sim = ref_MakeNewSim();
    sim = MakeNewSim();
}

/* And some sprites, of every type at least once. A named one isn't
 * destroyed when its frame is 0. */
static void
start_sprites(void)
{
    int i;

    start();
    for (i = 0; i < SPRITES; i++) {
        char *name = i % 3 ? "" : "named";

        ref_made[i] = ref_NewSprite(name, i % TYPES + 1, 0, 0);
        made[i] = NewSprite(name, i % TYPES + 1, 0, 0);
    }
}

/* New values for a sprite, on the map or a little off it. */
static void
random_sprite(Sprite *s)
{
    s->frame = state_random(0, 3) ? state_random(1, 8) : 0;
    s->x = state_random(-100, WORLD_X * 16 + 50);
    s->y = state_random(-100, WORLD_Y * 16 + 50);
    s->x_hot = state_random(0, 48);
    s->y_hot = state_random(-8, 40);
    s->dest_x = state_random(0, WORLD_X * 16);
    s->dest_y = state_random(0, WORLD_Y * 16);
    s->count = state_random(0, 300);
    s->sound_count = state_random(0, 3);
    s->dir = state_random(0, 4);
    s->control = state_random(-2, 3);
}

/* What a generator or a message can depend on. Each type's sprite is
 * missing, or there but with no frame, or there. */
static void
next_world(int i)
{
    int type;

    for (type = 1; type <= TYPES; type++) {
        ref_GlobalSprites[type] = ref_made[type - 1];
        random_sprite(ref_made[type - 1]);
        if (state_random(0, 2) == 0)
            ref_made[type - 1]->frame = 0;
    }
    /* Few, because making one takes memory. */
    if (i % 4 == 0)
        ref_GlobalSprites[i / 4 % TYPES + 1] = 0;
    ref_TotalPop = (short)state_random(0, 60);
    ref_PolMaxX = (short)state_random(0, WORLD_X - 1);
    ref_PolMaxY = (short)state_random(0, WORLD_Y - 1);
    ref_MessagePort = (short)state_random(-1, 1);
    ref_LastPicNum = (short)state_random(-23, -20);
    ref_Cycle = (short)state_random(0, 32767);
    ref_DoAnimation = state_random(0, 1);
    ref_rand__next = cmp_random();
}

static void
run_MakeNewSim(void)
{
    state_start();
    cmp_sync();
    ref_sim = ref_MakeNewSim();
    sim = MakeNewSim();
    cmp_check("sim", 0, 0);
}

static void
run_NewSprite(void)
{
    int i;

    start();
    for (i = 0; i < 400; i++) {
        char *name = i % 3 ? "" : "named";
        int type = state_random(1, TYPES);
        int x = state_random(-100, 2000), y = state_random(-100, 1700);

        cmp_sync();
        cmp_pointer("sprite", i, type, ref_NewSprite(name, type, x, y),
                    NewSprite(name, type, x, y));
        cmp_check("sprite, type", i, type);
    }
}

static void
run_InitSprite(void)
{
    int i, k;

    start_sprites();
    for (k = 0; k < 300; k++)
        for (i = 0; i < SPRITES; i++) {
            int x = state_random(-100, 2000), y = state_random(-100, 1700);

            /* Each side of every limit it tests. */
            if (k % 4 == 1)
                x = 64 * state_random(0, 1) + 1856 * state_random(0, 1) -
                    state_random(0, 1);
            if (k % 4 == 2)
                y = 64 * state_random(0, 1) + 1536 * state_random(0, 1) -
                    state_random(0, 1);
            if (k % 4 == 3) {
                x = (state_random(0, 1) ? 960 : 1600) + state_random(0, 1);
                y = 800 + state_random(0, 1);
            }
            random_sprite(ref_made[i]);
            if (k % 5 == 0)
                ref_GlobalSprites[i % TYPES + 1] = 0;
            ref_rand__next = cmp_random();
            cmp_sync();
            ref_InitSprite(ref_made[i], x, y);
            InitSprite(made[i], x, y);
            cmp_check("try, sprite", k, i);
        }
}

static void
run_DestroyAllSprites(void)
{
    int i;

    start_sprites();
    for (i = 0; i < 50; i++) {
        next_world(i);
        cmp_sync();
        ref_DestroyAllSprites();
        DestroyAllSprites();
        cmp_check("try", i, 0);
    }
}

/* From anywhere in the list, then made again from the free ones. */
static void
run_DestroySprite(void)
{
    int round, i;

    start_sprites();
    for (round = 0; round < 20; round++) {
        for (i = 0; i < SPRITES; i++) {
            int n = (5 * i + round) % SPRITES;

            cmp_sync();
            ref_DestroySprite(ref_made[n]);
            DestroySprite(made[n]);
            cmp_check("round, sprite", round, n);
        }
        for (i = 0; i < SPRITES; i++) {
            ref_made[i] = ref_NewSprite("", i % TYPES + 1, 0, 0);
            made[i] = NewSprite("", i % TYPES + 1, 0, 0);
            cmp_pointer("made again", round, i, ref_made[i], made[i]);
        }
    }
}

/* Views that follow a sprite let go of it, and only they. The original's
 * view is 360 bytes, with `follow` at byte 328. The port's is two
 * addresses. Neither is in the engine's memory, so they are attached only
 * for the call. */
static void
run_DestroySprite_followed(void)
{
    static void *ref_view[2][360 / 4], *view[2][2];
    int i;

    start_sprites();
    for (i = 0; i < SPRITES; i++) {
        int other = (i + 1) % SPRITES;

        cmp_sync();
        ref_view[0][0] = ref_view[1];
        view[0][0] = view[1];
        ref_view[i % 2][328 / 4] = ref_made[i];
        view[i % 2][1] = made[i];
        ref_view[1 - i % 2][328 / 4] = ref_made[other];
        view[1 - i % 2][1] = made[other];
        ref_sim->editor = (unsigned char *)ref_view;
        sim->editor = (unsigned char *)view;
        ref_DestroySprite(ref_made[i]);
        DestroySprite(made[i]);
        ref_sim->editor = sim->editor = 0;
        cmp_result("following", i, 0, ref_view[i % 2][328 / 4] == 0,
                   view[i % 2][1] == 0);
        cmp_result("following another", i, 0,
                   ref_view[1 - i % 2][328 / 4] == ref_made[other],
                   view[1 - i % 2][1] == made[other]);
        cmp_check("sprite", i, 0);
    }
}

static void
run_MakeSprite(void)
{
    int i;

    start_sprites();
    for (i = 0; i < 1000; i++) {
        int type = state_random(1, TYPES);
        int x = state_random(-100, 2000), y = state_random(-100, 1700);

        next_world(i);
        cmp_sync();
        cmp_pointer("try, type", i, type, ref_MakeSprite(type, x, y),
                    MakeSprite(type, x, y));
        cmp_check("try, type", i, type);
    }
}

static void
run_MakeNewSprite(void)
{
    int i;

    start_sprites();
    for (i = 0; i < 400; i++) {
        int type = state_random(1, TYPES);
        int x = state_random(-100, 2000), y = state_random(-100, 1700);

        next_world(i);
        cmp_sync();
        cmp_pointer("try, type", i, type, ref_MakeNewSprite(type, x, y),
                    MakeNewSprite(type, x, y));
        cmp_check("try, type", i, type);
    }
}

static void
run_GetChar(void)
{
    int k, i;

    start();
    for (k = 0; k < STATES; k += 8) {
        state_set(k);
        cmp_sync();
        for (i = 0; i < 5000; i++) {
            int x = state_random(-40, WORLD_X * 16 + 40);
            int y = state_random(-40, WORLD_Y * 16 + 40);

            cmp_result("x, y", x, y, ref_GetChar(x, y), GetChar(x, y));
        }
        cmp_check("state", k, 0);
    }
}

static void
run_TurnTo(void)
{
    int p, d;

    cmp_sync();
    for (p = -3; p < 20; p++)
        for (d = -3; d < 20; d++)
            cmp_result("from, to", p, d, ref_TurnTo(p, d), TurnTo(p, d));
    cmp_check("all", 0, 0);
}

static void
run_TryOther(void)
{
    int tile, from, to;

    cmp_sync();
    for (tile = 200; tile < 232; tile++)
        for (from = 0; from < 12; from++)
            for (to = 0; to < 12; to++)
                cmp_result("tile, directions", tile, 100 * from + to,
                           ref_TryOther(tile, from, to),
                           TryOther(tile, from, to));
    cmp_check("all", 0, 0);
}

static void
run_SpriteNotInBounds(void)
{
    int i;

    start_sprites();
    for (i = 0; i < 4000; i++) {
        Sprite *s = ref_made[0];

        random_sprite(s);
        if (i % 3 == 1)
            s->x = state_random(-1, 0) + state_random(0, 1) * 1920 - s->x_hot;
        if (i % 3 == 2)
            s->y = state_random(-1, 0) + state_random(0, 1) * 1600 - s->y_hot;
        cmp_sync();
        cmp_result("x, y", s->x, s->y, ref_SpriteNotInBounds(s),
                   SpriteNotInBounds(made[0]));
        cmp_check("x, y", s->x, s->y);
    }
}

static void
run_GetDir(void)
{
    int x, y, i;

    for (x = -40; x <= 40; x++)
        for (y = -40; y <= 40; y++) {
            cmp_sync();
            cmp_result("across, down", x, y, ref_GetDir(50, 60, 50 + x, 60 + y),
                       GetDir(50, 60, 50 + x, 60 + y));
            cmp_check("across, down", x, y);
        }
    for (i = 0; i < 5000; i++) {
        int x1 = state_random(-100, 2000), y1 = state_random(-100, 1700);

        x = state_random(-100, 2000);
        y = state_random(-100, 1700);
        cmp_sync();
        cmp_result("try", i, 0, ref_GetDir(x1, y1, x, y),
                   GetDir(x1, y1, x, y));
        cmp_check("try", i, 0);
    }
}

static void
run_GetDis(void)
{
    int i;

    cmp_sync();
    for (i = 0; i < 20000; i++) {
        int far = i % 4 ? 2000 : 40000;
        int x1 = state_random(-far, far), y1 = state_random(-far, far);
        int x2 = state_random(-far, far), y2 = state_random(-far, far);

        cmp_result("try", i, 0, ref_GetDis(x1, y1, x2, y2),
                   GetDis(x1, y1, x2, y2));
    }
    cmp_check("all", 0, 0);
}

static void
run_CheckSpriteCollision(void)
{
    int i;

    start_sprites();
    for (i = 0; i < 4000; i++) {
        Sprite *s = ref_made[0], *t = ref_made[1];

        random_sprite(s);
        random_sprite(t);
        t->x = s->x + s->x_hot - t->x_hot + state_random(-31, 31);
        t->y = s->y + s->y_hot - t->y_hot +
               (i % 2 ? 0 : state_random(-31, 31));
        cmp_sync();
        cmp_result("try", i, 0, ref_CheckSpriteCollision(s, t),
                   CheckSpriteCollision(made[0], made[1]));
        cmp_check("try", i, 0);
    }
}

/* Mostly beside a rail tile, as a train is. */
static void
run_DoTrainSprite(void)
{
    int k, i, j;

    start_sprites();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 200; i++) {
            Sprite *s = ref_made[0];

            next_world(1);
            s->frame = state_random(1, 5);
            for (j = 0; j < 400 && i % 8; j++) {
                int x = state_random(0, WORLD_X - 1);
                int y = state_random(0, WORLD_Y - 1);
                int tile = ref_Map[x][y] & LOMASK;

                if (tile < 221 || tile > 238)
                    continue;
                s->x = x * 16 - 39;
                s->y = y * 16 + 6;
                break;
            }
            if (i % 2)
                ref_Cycle &= ~3;
            cmp_sync();
            ref_DoTrainSprite(s);
            DoTrainSprite(made[0]);
            cmp_check("state, train", k, i);
        }
    }
}

static void
run_CanDriveOn(void)
{
    int k, i, tile;

    start();
    for (k = 0; k < STATES; k += 8) {
        state_set(k);
        cmp_sync();
        for (i = 0; i < 5000; i++) {
            int x = state_random(-2, WORLD_X + 1);
            int y = state_random(-2, WORLD_Y + 1);

            cmp_result("x, y", x, y, ref_CanDriveOn(x, y), CanDriveOn(x, y));
        }
        cmp_check("state", k, 0);
    }
    for (tile = 0; tile < 1024; tile++) {
        ref_Map[5][5] = (short)(tile | state_random(0, 63) << 10);
        cmp_sync();
        cmp_result("tile", tile, 0, ref_CanDriveOn(5, 5), CanDriveOn(5, 5));
        cmp_check("tile", tile, 0);
    }
}

static void
run_checkWet(void)
{
    int tile;

    cmp_sync();
    for (tile = -100; tile < 2000; tile++)
        cmp_result("tile", tile, 0, ref_checkWet(tile), checkWet(tile));
    cmp_check("all", 0, 0);
}

static void
run_tally(void)
{
    int tile;

    cmp_sync();
    for (tile = -100; tile < 2000; tile++)
        cmp_result("tile", tile, 0, ref_tally((short)tile),
                   tally((short)tile));
    cmp_check("all", 0, 0);
}

/* How far OFireZone reaches from a zone's centre. */
static int
reach(int tile)
{
    tile &= LOMASK;
    return tile < 693 ? 1 : tile == 716 ? 4 : 3;
}

/* Whether it would leave the map's memory, where the original crashes or
 * reads what isn't the map (BUG-007). */
static int
off_map(int x, int y, int tile)
{
    return x < 1 || x + reach(tile) >= WORLD_X || (x == 1 && y < 1);
}

static int
zone_tile(void)
{
    static const short centres[] = { 265, 436, 625, 693, 698, 716, 750, 765,
                                     774, 784, 800, 816 };

    return state_random(0, 1) ? centres[state_random(0, 11)] :
           state_random(0, 959);
}

/* The bottom edge included. */
static void
run_OFireZone(void)
{
    int k, i;

    start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 200; i++) {
            int tile = zone_tile() | state_random(0, 63) << 10;
            int x = state_random(1, WORLD_X - 1);
            int y = state_random(i % 4 ? 0 : WORLD_Y - 5, WORLD_Y - 1);

            if (off_map(x, y, tile))
                continue;
            cmp_sync();
            ref_OFireZone(x, y, tile);
            OFireZone(x, y, tile);
            cmp_check("x, y", x, y);
        }
    }
}

/* Past the right edge, where the original crashes, the port does what the
 * original's FireZone does: it skips those tiles. Away from the bottom the
 * two are otherwise the same. */
static void
run_OFireZone_edge(void)
{
    static const short tiles[] = { 716, 750, 765, 774, 784, 816 };
    int k, i, x;

    start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (x = 114; x < WORLD_X; x++)
            for (i = 0; i < 6; i++) {
                int y = state_random(1, 94);

                cmp_sync();
                ref_FireZone(x, y, tiles[i]);
                OFireZone(x, y, tiles[i]);
                cmp_check("x, tile", x, tiles[i]);
                /* The engine wants as many calls of the original. */
                ref_OFireZone(50, 50, 0);
            }
    }
}

/* Destroy and StartFire take a place in sixteenths of a tile. */
static void
run_Destroy(void)
{
    int k, i;

    start_sprites();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 150; i++) {
            int x = state_random(-20, WORLD_X * 16 + 20);
            int y = state_random(-20, WORLD_Y * 16 + 20);
            int tx = x >> 4, ty = y >> 4;

            next_world(1);
            if (tx >= 0 && tx < WORLD_X && ty >= 0 && ty < WORLD_Y) {
                int tile = ref_Map[tx][ty];

                if (i % 3 == 0)
                    tile = zone_tile() | state_random(0, 63) << 10;
                if (i % 3 == 1)
                    tile = state_random(15, 240) | state_random(0, 63) << 10;
                /* Every zone this big explodes, and that takes memory. */
                if (tile & ZONEBIT && (off_map(tx, ty, tile) ||
                                       state_random(0, 3)))
                    tile &= ~ZONEBIT;
                ref_Map[tx][ty] = (short)tile;
            }
            cmp_sync();
            ref_Destroy(x, y);
            Destroy(x, y);
            cmp_check("x, y", x, y);
        }
    }
}

static void
run_StartFire(void)
{
    int k, i;

    start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 200; i++) {
            int x = state_random(-20, WORLD_X * 16 + 20);
            int y = state_random(-20, WORLD_Y * 16 + 20);

            cmp_sync();
            ref_StartFire(x, y);
            StartFire(x, y);
            cmp_check("x, y", x, y);
        }
    }
}

/* Functions that may make a sprite, from 8 maps. */
#define EACH_WORLD \
    int k, i; \
    start_sprites(); \
    for (k = 0; k < 8; k++) \
        for (state_set(k * 8), i = 0; i < 100; i++)

#define RUN(name) \
static void \
run_##name(void) \
{ \
    EACH_WORLD { \
        next_world(i); \
        cmp_sync(); \
        ref_##name(); \
        name(); \
        cmp_check("state, try", k, i); \
    } \
}

#define RUN_AT(name, width, height) \
static void \
run_##name(void) \
{ \
    EACH_WORLD { \
        int x = state_random(-2, width + 1); \
        int y = state_random(-2, height + 1); \
        next_world(i); \
        cmp_sync(); \
        ref_##name(x, y); \
        name(x, y); \
        cmp_check("x, y", x, y); \
    } \
}

RUN(MakeAirCrash)
RUN(MakeMonster)
RUN(MakeTornado)
RUN_AT(GenerateTrain, WORLD_X, WORLD_Y)
RUN_AT(GenerateBus, WORLD_X, WORLD_Y)
RUN_AT(MonsterHere, WORLD_X, WORLD_Y)
RUN_AT(GenerateCopter, WORLD_X, WORLD_Y)
RUN_AT(GeneratePlane, WORLD_X, WORLD_Y)
RUN_AT(MakeExplosion, WORLD_X, WORLD_Y)
RUN_AT(MakeExplosionAt, WORLD_X * 16, WORLD_Y * 16)

static void
run_MakeShipHere(void)
{
    EACH_WORLD {
        int x = state_random(0, WORLD_X - 1);
        int y = state_random(0, WORLD_Y - 1);

        next_world(i);
        cmp_sync();
        ref_MakeShipHere(x, y, 0);
        MakeShipHere(x, y);
        cmp_check("x, y", x, y);
    }
}

/* With a channel at a place or two on an edge, or none. */
static void
run_GenerateShip(void)
{
    EACH_WORLD {
        int j;

        for (j = 0; j < WORLD_X; j++)
            ref_Map[j][0] = ref_Map[j][WORLD_Y - 1] = 2;
        for (j = 0; j < WORLD_Y; j++)
            ref_Map[0][j] = ref_Map[WORLD_X - 1][j] = 2;
        for (j = state_random(0, 8); j > 0; j--) {
            int side = state_random(0, 3);
            int x = side == 0 ? 0 : side == 1 ? WORLD_X - 1 :
                    state_random(0, WORLD_X - 1);
            int y = side == 2 ? 0 : side == 3 ? WORLD_Y - 1 :
                    state_random(0, WORLD_Y - 1);

            ref_Map[x][y] = 4;
        }
        next_world(i);
        cmp_sync();
        ref_GenerateShip();
        GenerateShip();
        cmp_check("state, try", k, i);
    }
}

#define CASE(name) { #name, run_##name }

const CmpCase cases_sprite[] = {
    CASE(MakeNewSim), CASE(NewSprite), CASE(InitSprite),
    CASE(DestroyAllSprites), CASE(DestroySprite),
    { "DestroySprite", run_DestroySprite_followed },
    CASE(MakeSprite), CASE(MakeNewSprite), CASE(GetChar), CASE(TurnTo),
    CASE(TryOther), CASE(SpriteNotInBounds), CASE(GetDir), CASE(GetDis),
    CASE(CheckSpriteCollision), CASE(DoTrainSprite), CASE(MakeAirCrash),
    CASE(CanDriveOn), CASE(checkWet), CASE(tally), CASE(OFireZone),
    { "OFireZone", run_OFireZone_edge },
    CASE(Destroy), CASE(StartFire), CASE(GenerateTrain), CASE(GenerateBus),
    CASE(GenerateShip), CASE(MakeShipHere), CASE(MakeMonster),
    CASE(MonsterHere), CASE(GenerateCopter), CASE(GeneratePlane),
    CASE(MakeTornado), CASE(MakeExplosion), CASE(MakeExplosionAt),
    { 0, 0 }
};
