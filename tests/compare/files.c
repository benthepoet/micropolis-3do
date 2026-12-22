/* SPDX-License-Identifier: GPL-3.0-or-later */
/* s_fileio.c, what starts a city (s_gen.c, w_stubs.c), and the files.
 *
 * Both sides read and write real files, in a folder made for the case.
 * Each side is given the same names, so a file the original has written is
 * read back and removed before the port writes its own. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compare.h"
#include "state.h"

extern int mkdir(const char *, unsigned int), rmdir(const char *);
extern int chdir(const char *), getpid(void);
extern char *getcwd(char *, unsigned int);

#define SHORTS 128              /* in the small buffers */
#define FILE_BYTES 27120        /* a city */
#define MISC 1440               /* where MiscHis starts, in shorts */
#define HISTORY 1560            /* shorts before the map */

extern short *ref_MiscHis, *ref_MoneyHis, *ref_CrimeHis, *ref_PollutionHis;
extern short ref_autoBulldoze, ref_autoBudget, ref_autoGo, ref_UserSoundOn;
extern short ref_CityTax, ref_SimSpeed;
extern long ref_CityTime, ref_TotalFunds;
extern float ref_roadPercent, ref_policePercent, ref_firePercent;
extern int ref_TreeLevel, ref_LakeLevel, ref_CurveLevel, ref_CreateIsland;
extern char *ref_CityName, *CityName, *ref_CityFileName, *CityFileName;
extern char *ref_ResourceDir, *ResourceDir;
extern int ref_Startup;
extern short ref_AllMax;        /* the graphs' scale: the platform's */
extern char *ref_StartupName, *StartupName;

extern char **ref_GetResource(char *, long), *StringData(int, long *);
extern void cmp_strings_forget(void);

static char folder[32], home[256];
static char res[] = CITY_DIR "/../res", nowhere[] = "nowhere";

static void
stop(const char *what)
{
    printf("files: can't %s\n", what);
    exit(1);
}

static void
folder_start(void)
{
    sprintf(folder, "/tmp/cmp%07d", getpid() % 10000000);
    if (!getcwd(home, sizeof home) || mkdir(folder, 0755) || chdir(folder) ||
        mkdir("saves.old", 0755))
        stop("make the folder");
    ref_ResourceDir = ResourceDir = res;
}

static void
folder_end(void)
{
    if (rmdir("saves.old") || chdir(home) || rmdir(folder))
        stop("remove the folder");
}

static void
file_write(const char *name, const void *data, int size)
{
    FILE *f = fopen(name, "wb");

    if (!f || (int)fwrite(data, 1, size, f) != size || fclose(f))
        stop("write a file");
}

/* Reads a file and removes it: its size, or -1 if there is none. */
static long
file_take(const char *name, unsigned char *data)
{
    FILE *f = fopen(name, "rb");
    long size;

    if (!f)
        return -1;
    memset(data, 0, FILE_BYTES + 1);
    size = (long)fread(data, 1, FILE_BYTES + 1, f);
    fclose(f);
    if (remove(name))
        stop("remove a file");
    return size;
}

/* The number the next file opened gets: it rises when one is left open. */
extern int dup(int), close(int);

static int
next_file(void)
{
    int f = dup(1);

    close(f);
    return f;
}

static unsigned char taken[2][FILE_BYTES + 1];

static void
file_same(long i, const char *name, long ref_size)
{
    long k, size = file_take(name, taken[1]);

    cmp_result("the file's size", i, 0, ref_size, size);
    for (k = 0; k < size; k++)
        if (taken[0][k] != taken[1][k])
            break;
    cmp_result("the file's first different byte", i, 0, size < 0 ? 0 : size,
               k);
}

/* A city's file with random histories, and settings that are often out of
 * range. The map stays: a random one can put a power plant against the
 * edge, where the original writes outside the map (BUG-010). */
static void
city_random(unsigned char *data)
{
    static const long times[] = { -5, -1, 0, 1, 2, 47, 100000, 2000000000 };
    short v[8];
    int i;

    for (i = 0; i < HISTORY * 2; i++)
        data[i] = (unsigned char)state_random(0, 255);
    v[0] = (short)state_random(-1, 1);          /* auto-bulldoze */
    v[1] = (short)state_random(-1, 1);          /* auto-budget */
    v[2] = (short)state_random(-1, 1);          /* auto-goto */
    v[3] = (short)state_random(0, 1);           /* sound */
    v[4] = (short)state_random(-3, 23);         /* tax */
    v[5] = (short)state_random(-2, 5);          /* speed */
    for (i = 0; i < 6; i++) {
        data[(MISC + 52 + i) * 2] = (unsigned char)(v[i] >> 8);
        data[(MISC + 52 + i) * 2 + 1] = (unsigned char)v[i];
    }
    if (state_random(0, 3)) {
        long t = times[state_random(0, 7)];

        for (i = 0; i < 4; i++)
            data[(MISC + 8) * 2 + i] = (unsigned char)(t >> (24 - 8 * i));
    }
}

/* The three byte swaps. */
#define SWAP(name, type) \
extern void ref_##name(type *, int), name(type *, int); \
static void \
run_##name(void) \
{ \
    type ref[9], port[9]; \
    int i, k; \
\
    for (i = 0; i < 200; i++) { \
        for (k = 0; k < 9; k++) \
            ref[k] = port[k] = (type)cmp_random(); \
        cmp_sync(); \
        ref_##name(ref, i % 10); \
        name(port, i % 10); \
        for (k = 0; k < 9; k++) \
            cmp_result("swapped", i, k, ref[k], port[k]); \
        cmp_check("try", i, 0); \
    } \
}

SWAP(_swap_shorts, short)
SWAP(_swap_longs, long)
SWAP(_half_swap_longs, long)

/* From a file that is long enough, just too short, or empty. */
#define LOAD(name, type) \
extern int ref_##name(type *, int, FILE *), name(type *, int, void *); \
static void \
run_##name(void) \
{ \
    type ref[SHORTS], port[SHORTS]; \
    unsigned char data[SHORTS * 4]; \
    int i, k; \
\
    folder_start(); \
    for (i = 0; i < 60; i++) { \
        int len = state_random(0, SHORTS), whole = len * (int)sizeof(type); \
        int size = i % 3 == 0 ? whole : i % 3 == 1 ? whole + \
                   state_random(0, 9) : state_random(0, whole); \
        FILE *f, *g; \
\
        for (k = 0; k < SHORTS * 4; k++) \
            data[k] = (unsigned char)state_random(0, 255); \
        if (size > SHORTS * 4) \
            size = SHORTS * 4; \
        file_write("data", data, size); \
        for (k = 0; k < SHORTS; k++) \
            ref[k] = port[k] = (type)cmp_random(); \
        f = fopen("data", "rb"); \
        g = fopen("data", "rb"); \
        cmp_sync(); \
        cmp_result("loaded", i, 0, ref_##name(ref, len, f), \
                   name(port, len, g)); \
        cmp_result("where the file is", i, 0, ftell(f), ftell(g)); \
        for (k = 0; k < SHORTS; k++) \
            cmp_result("value", i, k, ref[k], port[k]); \
        cmp_check("try", i, 0); \
        fclose(f); \
        fclose(g); \
        remove("data"); \
    } \
    folder_end(); \
}

LOAD(_load_short, short)
LOAD(_load_long, long)

/* To a file, and to one that can't be written: then the values are left
 * in the file's order (BUG-023). */
#define SAVE(name, type) \
extern int ref_##name(type *, int, FILE *), name(type *, int, void *); \
static void \
run_##name(void) \
{ \
    type ref[SHORTS], port[SHORTS]; \
    int i, k; \
\
    folder_start(); \
    for (i = 0; i < 60; i++) { \
        int len = state_random(0, SHORTS); \
        const char *mode = i % 4 ? "wb" : "rb"; \
        FILE *f, *g; \
        long size; \
\
        for (k = 0; k < SHORTS; k++) \
            ref[k] = port[k] = (type)cmp_random(); \
        file_write("ref", "", 0); \
        file_write("port", "", 0); \
        f = fopen("ref", mode); \
        g = fopen("port", mode); \
        cmp_sync(); \
        cmp_result("saved", i, 0, ref_##name(ref, len, f), \
                   name(port, len, g)); \
        fclose(f); \
        fclose(g); \
        for (k = 0; k < SHORTS; k++) \
            cmp_result("value", i, k, ref[k], port[k]); \
        size = file_take("ref", taken[0]); \
        file_same(i, "port", size); \
        cmp_check("try", i, 0); \
    } \
    folder_end(); \
}

SAVE(_save_short, short)
SAVE(_save_long, long)

/* The files a load is tried with: every bundled city, random ones, larger
 * maps (the first part is read), and four that can't be loaded. Returns
 * the name. */
#define LOADS (CITIES + 40)

static const char *
load_file(int i)
{
    static unsigned char data[219121];
    static const char *const names[] = {
        "kobe.cty", "my-city.v2.cty", "saves.old/none", "saves.old/a_b.cty",
        "none"
    };
    const char *name = names[i % 5];
    long size = FILE_BYTES;
    char path[256];
    FILE *f;

    sprintf(path, "%s/%s", CITY_DIR, state_cities[i % CITIES]);
    f = fopen(path, "rb");
    if (!f || fread(data, 1, FILE_BYTES, f) != FILE_BYTES)
        stop("read a city");
    fclose(f);
    if (i >= CITIES) {
        city_random(data);
        switch (i % 10) {
        case 0: size = 99120; break;
        case 1: size = 219120; break;
        case 2: size = FILE_BYTES - 1; break;
        case 3: size = FILE_BYTES + 1; break;
        case 4: size = 0; break;
        case 5: return name;            /* no such file */
        }
    }
    file_write(name, data, (int)size);
    return name;
}

/* For each try: everything a load sets holds something else, 0 to 2 views
 * of each kind are linked in for the calls, and errno holds an earlier
 * error in half of them. */
static void
before(int i)
{
    old_game(i % CITIES);         /* not a random map: as city_random */
    screen_views();
    ref_AllMax = 0;
}

static void
after(int i)
{
    ref_AllMax = 0;
    screen_detach();
    screen_same(i, 0);
    screen_idle("idle jobs", i, 0);
    cmp_check("try", i, 0);
}

#define ERRNO(i) (errno = (i) & 1 ? ENOMEM : 0)

/* The original draws its graphs when a city starts, into these. */
extern unsigned char *ref_History10[6], *ref_History120[6];

static void
start(void)
{
    static unsigned char pictures[12][120];
    long size;
    int i;

    sim_start();
    for (i = 0; i < 6; i++) {
        ref_History10[i] = pictures[i];
        ref_History120[i] = pictures[6 + i];
    }
    screen_start();
    folder_start();
    /* The messages' file, read by both sides before any message is. */
    cmp_strings_forget();
    cmp_sync();
    ref_GetResource("stri", 301);
    StringData(301, &size);
}

extern int ref__load_file(char *, char *), _load_file(char *, char *);

static void
run__load_file(void)
{
    int i, a, b, files[2];

    start();
    for (i = 0; i < LOADS + 10; i++) {
        char name[64], *dir = i % 3 ? NULL : folder;

        before(i);
        if (i < LOADS) {
            strcpy(name, load_file(i));
        } else {
            sprintf(name, "snro.%d", (i - LOADS) * 111);
            dir = res;
        }
        cmp_sync();
        files[0] = next_file();
        a = ref__load_file(name, dir);
        files[1] = next_file();
        b = _load_file(name, dir);
        cmp_result("loaded", i, 0, a, b);
        cmp_result("files left open", i, 0, files[1] - files[0],
                   next_file() - files[1]);
        cmp_check("try", i, 0);
        if (i < LOADS)
            remove(name);
    }
    folder_end();
}

extern int ref_loadFile(char *), loadFile(char *);

static void
run_loadFile(void)
{
    int i;

    start();
    for (i = 0; i < LOADS; i++) {
        char name[64];

        before(i);
        strcpy(name, load_file(i));
        cmp_sync();
        screen_attach(i % 3, i / 3 % 3);
        cmp_result("loaded", i, 0, ref_loadFile(name), loadFile(name));
        after(i);
        remove(name);
    }
    folder_end();
}

/* LoadCity cuts the name it is given, so each side has its own copy. */
extern int ref_LoadCity(char *), LoadCity(char *);

static void
run_LoadCity(void)
{
    static char ref[64], port[64];
    int i, a, b;

    start();
    for (i = 0; i < LOADS; i++) {
        char name[64];

        before(i);
        strcpy(name, load_file(i));
        strcpy(ref, name);
        strcpy(port, name);
        cmp_sync();
        screen_attach(i % 3, i / 3 % 3);
        ERRNO(i);
        a = ref_LoadCity(ref);
        ERRNO(i);
        b = LoadCity(port);
        cmp_result("loaded", i, 0, a, b);
        cmp_result("the caller's names differ", i, 0, 0,
                   strcmp(ref, port) != 0);
        after(i);
        remove(name);
    }
    folder_end();
}

/* Everything a save writes, with settings and funding of any value. */
static void
save_state(int i)
{
    int k;

    before(i);
    for (k = 0; k < 240; k++) {
        ref_MoneyHis[k] = (short)cmp_random();
        ref_CrimeHis[k] = (short)cmp_random();
        ref_PollutionHis[k] = (short)cmp_random();
    }
    for (k = 0; k < 120; k++)
        ref_MiscHis[k] = (short)cmp_random();
    ref_autoBulldoze = (short)state_random(0, 1);
    ref_autoBudget = (short)state_random(0, 1);
    ref_autoGo = (short)state_random(0, 1);
    ref_CityTax = (short)state_random(0, 20);
    ref_TotalFunds = (long)cmp_random();
    ref_CityTime = (long)cmp_random();
    ref_roadPercent = (float)(state_random(0, 1000) / 1000.0);
    ref_policePercent = (float)(state_random(0, 100) / 100.0);
    ref_firePercent = (float)(state_random(0, 65536) / 65536.0);
}

/* Good names, a folder that isn't there, and two files that stop taking
 * bytes: a full disk after the histories, which the original says was saved
 * (BUG-024), and one of /proc's in the middle of them, which leaves a
 * history with its bytes swapped (BUG-023). */
#define SAVES 45
#define NAMES 9
static const char *const saves[] = {
    "kobe.cty", "my-city.v2.cty", "saves.old/none", "nowhere/kobe.cty",
    "/dev/full", "a b_c", "saves.old/99.cty", "saves.old",
    "/proc/self/oom_score_adj"
};

static long
save_take(const char *name, int side)
{
    if (name[0] == '/' || strcmp(name, "saves.old") == 0)
        return 0;
    return file_take(name, taken[side]);
}

static void
save_same(int i, const char *name, long ref_size)
{
    if (name[0] != '/' && strcmp(name, "saves.old") != 0)
        file_same(i, name, ref_size);
}

extern int ref_saveFile(char *), saveFile(char *);

static void
run_saveFile(void)
{
    int i;

    start();
    for (i = 0; i < SAVES; i++) {
        char name[64];
        long size;
        int a, b, files[2];

        strcpy(name, saves[i % NAMES]);
        save_state(i);
        cmp_sync();
        files[0] = next_file();
        a = ref_saveFile(name);
        size = save_take(name, 0);
        files[1] = next_file();
        b = saveFile(name);
        cmp_result("saved", i, 0, a, b);
        cmp_result("files left open", i, 0, files[1] - files[0],
                   next_file() - files[1]);
        save_same(i, name, size);
        cmp_check("try", i, 0);
    }
    folder_end();
}

extern int ref_SaveCity(void), ref_SaveCityAs(char *);
extern void SaveCity(void), SaveCityAs(char *);
extern char *ref_NewPtr(int), *NewPtr(int);

/* A city with no file, then one with each name. */
static void
run_SaveCity(void)
{
    int i;

    start();
    for (i = 0; i < SAVES; i++) {
        const char *name = saves[i % NAMES];
        long size;

        save_state(i);
        if (i % 11 == 0) {
            ref_CityFileName = NULL;
        } else {
            ref_CityFileName = ref_NewPtr(64);
            NewPtr(64);
            strcpy(ref_CityFileName, name);
        }
        cmp_sync();
        ERRNO(i);
        ref_SaveCity();
        size = save_take(name, 0);
        ERRNO(i);
        SaveCity();
        save_same(i, name, size);
        cmp_check("try", i, 0);
    }
    folder_end();
}

/* The city's name stays inside the caller's own copy (BUG-025). */
static void
run_SaveCityAs(void)
{
    static char ref[64], port[64];
    int i;

    start();
    for (i = 0; i < SAVES; i++) {
        const char *name = saves[i % NAMES];
        long size;

        save_state(i);
        ref_CityName = NULL;
        strcpy(ref, name);
        strcpy(port, name);
        cmp_sync();
        ERRNO(i);
        ref_SaveCityAs(ref);
        size = save_take(name, 0);
        ERRNO(i);
        SaveCityAs(port);
        save_same(i, name, size);
        cmp_result("the caller's names differ", i, 0, 0,
                   strcmp(ref, port) != 0);
        cmp_result("the city's name is in the caller's", i, 0,
                   ref_CityName ? ref_CityName - ref : -1,
                   CityName ? CityName - port : -1);
        cmp_check("try", i, 0);
    }
    folder_end();
}

/* Every scenario, two numbers past each end, and a folder without them:
 * the original goes on with the map it had. */
extern int ref_LoadScenario(short);
extern void LoadScenario(short);

static void
run_LoadScenario(void)
{
    int i;

    start();
    for (i = 0; i < 36; i++) {
        short s = (short)(i % 12 - 1);

        before(i);
        ref_ResourceDir = ResourceDir = i < 24 ? res : nowhere;
        if (i % 5 == 0) {
            ref_CityFileName = ref_NewPtr(32);
            NewPtr(32);
        }
        cmp_sync();
        screen_attach(i % 3, i / 3 % 3);
        ref_LoadScenario(s);
        LoadScenario(s);
        after(i);
    }
    folder_end();
}

extern int ref_GenerateSomeCity(int), ref_GenerateNewCity(void);
extern void GenerateSomeCity(int), GenerateNewCity(void);

static void
generate(int random)
{
    int i;

    start();
    for (i = 0; i < 48; i++) {
        int seed = i % 3 ? (int)cmp_random() : i;

        before(i);
        ref_TreeLevel = state_random(-1, 3);
        ref_LakeLevel = state_random(-1, 3);
        ref_CurveLevel = state_random(-1, 3);
        ref_CreateIsland = state_random(-1, 1);
        if (i % 4 == 0) {
            ref_CityFileName = ref_NewPtr(32);
            NewPtr(32);
        }
        cmp_sync();
        screen_attach(i % 3, i / 3 % 3);
        if (random) {
            ref_GenerateNewCity();
            GenerateNewCity();
        } else {
            ref_GenerateSomeCity(seed);
            GenerateSomeCity(seed);
        }
        after(i);
    }
    folder_end();
}

static void run_GenerateSomeCity(void) { generate(0); }
static void run_GenerateNewCity(void) { generate(1); }

/* Every way to start: a file, good or bad; a new city, named or not; the
 * start screen; each scenario. */
extern int ref_GameStarted(void);
extern void GameStarted(void);

static void
run_GameStarted(void)
{
    static char ref[64], port[64];
    int i;

    start();
    for (i = 0; i < 88; i++) {
        const char *name = NULL;

        before(i);
        ref_Startup = i % 11 - 2;
        if (ref_Startup == -2)
            name = load_file(CITIES + i / 11);
        else if (i % 2)
            name = "New.City 9";
        ref_StartupName = NULL;
        cmp_sync();
        if (name) {
            strcpy(ref, name);
            strcpy(port, name);
            ref_StartupName = ref;
            StartupName = port;
        }
        screen_attach(i % 3, i / 3 % 3);
        ERRNO(i);
        ref_GameStarted();
        ERRNO(i);
        GameStarted();
        cmp_result("StartupName is null", i, 0, ref_StartupName == NULL,
                   StartupName == NULL);
        cmp_result("StartupName is the name", i, 0, ref_StartupName == ref,
                   StartupName == port);
        ref_StartupName = StartupName = NULL;
        after(i);
        if (ref_Startup == -2)
            remove(name);
    }
    folder_end();
}

/* The calls that only tell the interface. */
#define TELL(name) \
extern int ref_##name(void); \
extern void name(void); \
static void \
run_##name(void) \
{ \
    cmp_sync(); \
    ref_##name(); \
    name(); \
    cmp_check("call", 0, 0); \
}

TELL(DidLoadScenario)
TELL(DidLoadCity)
TELL(DoSaveCityAs)
TELL(DidSaveCity)
TELL(DoPlayNewCity)
TELL(DoReallyStartGame)
TELL(DoStartLoad)

extern int ref_DidntLoadCity(char *), ref_DidntSaveCity(char *);
extern void DidntLoadCity(char *), DidntSaveCity(char *);

static void
run_DidntLoadCity(void)
{
    int i;

    start();
    for (i = 0; i < 9; i++) {
        before(i);
        cmp_sync();
        screen_attach(i % 3, i / 3);
        ref_DidntLoadCity(i % 2 ? "No such file." : "");
        DidntLoadCity(i % 2 ? "No such file." : "");
        after(i);
    }
    folder_end();
}

static void
run_DidntSaveCity(void)
{
    cmp_sync();
    ref_DidntSaveCity("Unable to save the city.");
    DidntSaveCity("Unable to save the city.");
    cmp_check("call", 0, 0);
}

extern int ref_DoStartScenario(int);
extern void DoStartScenario(int);

static void
run_DoStartScenario(void)
{
    int i;

    for (i = -1; i < 10; i++) {
        cmp_sync();
        ref_DoStartScenario(i);
        DoStartScenario(i);
        cmp_check("scenario", i, 0);
    }
}

#define CASE(name) { #name, run_##name }

const CmpCase cases_files[] = {
    CASE(_swap_shorts),
    CASE(_swap_longs),
    CASE(_half_swap_longs),
    CASE(_load_short),
    CASE(_load_long),
    CASE(_save_short),
    CASE(_save_long),
    CASE(_load_file),
    CASE(loadFile),
    CASE(saveFile),
    CASE(LoadScenario),
    CASE(LoadCity),
    CASE(SaveCity),
    CASE(SaveCityAs),
    CASE(DidLoadScenario),
    CASE(DidLoadCity),
    CASE(DidntLoadCity),
    CASE(DoSaveCityAs),
    CASE(DidSaveCity),
    CASE(DidntSaveCity),
    CASE(GenerateNewCity),
    CASE(GenerateSomeCity),
    CASE(GameStarted),
    CASE(DoPlayNewCity),
    CASE(DoReallyStartGame),
    CASE(DoStartLoad),
    CASE(DoStartScenario),
    { 0, 0 }
};
