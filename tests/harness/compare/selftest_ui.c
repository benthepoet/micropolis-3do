/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The self-test's UI call cases. They run against the original's own sound
 * functions compiled twice (selftest.sh), not against core/. */
#include <string.h>
#include "compare.h"

extern short ref_UserSoundOn;
extern int ref_SoundInitialized;
extern int ref_InitializeSound(void), InitializeSound(void);
extern int ref_MakeSound(char *, char *), MakeSound(char *, char *);
extern int ref_DoStartSound(char *, char *), DoStartSound(char *, char *);
extern short ref_Rand(short), Rand(short);

static char roar[] = "Monster -speed [MonsterSpeed]";

static void
Eval_port(const char *text)
{
    cmp_ui(text);
    if (strstr(text, "[MonsterSpeed]"))
        Rand(40);
}

/* The compiled-again functions call the original's Eval by name. */
int
Eval(char *text)
{
    Eval_port(text);
    return 0;
}

/* A monster's roar draws a number (docs/STUB_SPEC.md, section 9). */
void
cmp_ui_effect(const char *text)
{
    if (strstr(text, "[MonsterSpeed]"))
        ref_Rand(40);
}

/* Sound on and off. The last check is the only one that sees its call. */
static void
run_InitializeSound(void)
{
    ref_UserSoundOn = 0;
    cmp_sync();
    ref_InitializeSound();
    InitializeSound();
    cmp_check("off", 0, 0);
    ref_UserSoundOn = 1;
    cmp_sync();
    ref_InitializeSound();
    InitializeSound();
    cmp_check("last", 0, 0);
}

/* Every mix of sound on, sound started, and an ordinary sound or a roar. */
static void
run_MakeSound(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        char *id = i & 4 ? roar : "Siren";

        ref_UserSoundOn = (short)(i & 1);
        ref_SoundInitialized = i >> 1 & 1;
        cmp_sync();
        ref_MakeSound("city", id);
        MakeSound("city", id);
        cmp_check("sound", i, 0);
    }
}

/* The original's calls before the first cmp_sync are setting up.
 * Those after the last cmp_check are still compared. */
static void
run_DoStartSound(void)
{
    int i;

    ref_UserSoundOn = 1;
    ref_MakeSound("made", "up");
    for (i = 0; i < 3; i++) {
        cmp_sync();
        ref_DoStartSound("edit", "1");
        DoStartSound("edit", "1");
        cmp_check("start", i, 0);
    }
    ref_DoStartSound("after", "check");
    DoStartSound("after", "check");
}

const CmpCase cases_selftest_ui[] = {
    { "InitializeSound", run_InitializeSound },
    { "MakeSound", run_MakeSound },
    { "DoStartSound", run_DoStartSound },
    { 0, 0 }
};
