#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The comparison engine's own test. Run in the pinned container:
#   container/run.sh sh tests/harness/compare/selftest.sh
#
# In place of a port it uses the original's random-number, map memory,
# sprite list and string table functions, some of its sound functions and
# one static function of s_fileio.c, and two that set the city's names,
# compiled a second time (clang -O2). They must match. Copies with one
# planted mistake each must not, nor an engine with one.
set -e
cd "$(dirname "$0")/../../.."
make -s -C ref/build CC=gcc OPT=-O0
S=ref/micropolis-activity/src
W=build/compare/selftest
rm -rf "$W"
mkdir -p "$W"
PIN="-m32 -fno-pie -msse2 -mfpmath=sse -fwrapv -fno-strict-aliasing -ffp-contract=off"
C89="gcc $PIN -std=c89 -pedantic -Wall -Wextra -Werror -Itests/harness/compare"

# try NAME [SED-EXPRESSION FILE [FUNCTION]]: build and run one "port".
try() {
  d=$W/$1
  mkdir -p "$d/cases"
  cp $S/sim/rand.c "$d/rand.c"
  cp $S/sim/s_alloc.c "$d/s_alloc.c"
  { echo '#include "sim.h"'
    sed -n '/^Ptr$/,/^}/p' $S/sim/w_stubs.c
    # A table of the addresses of constant text.
    sed -n '/^char \*dateStr/,/^};/p' $S/sim/w_update.c
  } > "$d/w_stubs.c"
  { echo '#include "sim.h"'
    sed -n '/^MakeNewSim()/,/^}/p' $S/sim/w_x.c | sed '1i Sim *'
  } > "$d/w_x.c"
  # Globals of other files that these functions use come with them.
  { echo '#include "sim.h"'
    echo 'Sim *sim = NULL; short PolMaxX, PolMaxY;'
    echo 'SimSprite *GlobalSprites[OBJN]; SimSprite *FreeSprites = NULL;'
    for f in NewSprite InitSprite DestroySprite GetSprite; do
      case $f in NewSprite | GetSprite) echo 'SimSprite *' ;; esac
      sed -n "/^$f(.*[^;]\$/,/^}/p" $S/sim/w_sprite.c
    done
  } > "$d/w_sprite.c"
  { echo '#include "sim.h"'
    echo 'short UserSoundOn; int SoundInitialized = 0;'
    for f in InitializeSound MakeSound DoStartSound; do
      sed -n "/^$f(.*[^;]\$/,/^}/p" $S/sim/w_sound.c
    done
  } > "$d/w_sound.c"
  # The string tables, and the files they are read from.
  { echo '#include "sim.h"'
    echo 'char *ResourceDir;'
    sed -n '/^#else/,/^#endif/p' $S/sim/w_resrc.c | sed '1d;$d'
    sed -n '/^struct Resource \*Resources/,/^} \*StringTables;/p' $S/sim/w_resrc.c
    sed -n '/^Handle GetResource(/,/^}/p' $S/sim/w_resrc.c
    echo 'QUAD'
    sed -n '/^ResourceSize(/,/^}/p' $S/sim/w_resrc.c
    sed -n '/^GetIndString(/,/^}/p' $S/sim/w_resrc.c
  } > "$d/w_resrc.c"
  # A static function. The port drops the word static.
  { echo '#include "sim.h"'
    sed -n '/^#define NOOP_ON_BE/p' $S/sim/s_fileio.c
    echo 'void'
    sed -n '/^_half_swap_longs(/,/^}/p' $S/sim/s_fileio.c
  } > "$d/s_fileio.c"
  # The city's names.
  { echo '#include "sim.h"'
    echo 'char *CityName;'
    sed -n '/^setAnyCityName(/,/^}/p' $S/sim/w_util.c
  } > "$d/w_util.c"
  { echo '#include "sim.h"'
    echo 'char *CityFileName = NULL;'
    sed -n '/^int SimCmdCityFileName(/,/^}/p' $S/sim/w_sim.c
  } > "$d/w_sim.c"
  cp tests/compare/rand.c tests/compare/alloc.c \
    tests/harness/compare/selftest_ui.c tests/harness/compare/selftest_sprite.c \
    tests/harness/compare/selftest_string.c \
    tests/harness/compare/selftest_static.c \
    tests/harness/compare/selftest_names.c "$d/cases/"
  cp tests/harness/compare/pointers.txt tests/harness/compare/compare.c "$d/"
  { echo '#include "sim.h"'
    sed -n '/^#define RANDOM_RANGE/,/^RandomlySeedRand/p' $S/sim/s_sim.c |
      sed '$d'
    sed -n '/^SeedRand(int seed)/,/^}/p' $S/sim/s_sim.c
  } > "$d/s_sim.c"
  if [ -n "$2" ]; then
    cp "$d/$3" "$d/before"
    sed -i "$2" "$d/$3"
    ! cmp -s "$d/before" "$d/$3" || { echo "selftest: $1 not planted"; exit 1; }
  fi
  # Without builtins clang -O2 keeps GetIndString's strcpy of a string
  # constant a call, and gives the constant no symbol of its own.
  for f in rand s_sim s_alloc w_stubs w_x w_sprite w_sound w_resrc s_fileio \
      w_util w_sim; do
    clang $PIN -O2 -std=gnu89 -DIS_LINUX -DNO_AIRCRASH -w -Wno-return-type \
      $(test $f = w_resrc && echo -fno-builtin) \
      -I$S/sim/headers -I$S/tcl -I$S/tclx/src -I$S/tk -c "$d/$f.c" -o "$d/$f.o"
  done
  for f in rand alloc selftest_sprite selftest_ui selftest_string \
      selftest_static selftest_names; do
    $C89 -Wno-unused-function -c "$d/cases/$f.c" -o "$d/cases/$f.o"
  done
  $C89 -c "$d/compare.c" -o "$d/compare.o"
  CMP_POINTERS="$d/pointers.txt" python3 tests/harness/compare/build.py build/ref-gcc-O0 "$d/compare" \
    "$d/rand.o" "$d/s_sim.o" "$d/s_alloc.o" "$d/w_stubs.o" \
    "$d/w_x.o" "$d/w_sprite.o" "$d/w_sound.o" "$d/w_resrc.o" \
    "$d/s_fileio.o" "$d/w_util.o" "$d/w_sim.o" -- \
    "$d/cases/rand.o" "$d/cases/alloc.o" "$d/cases/selftest_sprite.o" \
    "$d/cases/selftest_ui.o" "$d/cases/selftest_string.o" \
    "$d/cases/selftest_static.o" "$d/cases/selftest_names.o" -- \
    "$d/compare.o" \
    > "$d/log" 2>&1 && "$d/compare" $4 >> "$d/log" 2>&1
}
# caught NAME SED FILE MESSAGE [FUNCTION]: the mistake must fail, with this message.
caught() {
  if try "$1" "$2" "$3" "$5"; then
    echo "selftest: FAIL: $1 not caught"; exit 1
  fi
  grep -q "$4" "$W/$1/log" || {
    echo "selftest: FAIL: $1 failed for another reason:"; cat "$W/$1/log"
    exit 1; }
  echo "caught $1: $(grep -m1 "$4" "$W/$1/log")"
}

try same || { cat "$W/same/log"; exit 1; }
cat "$W/same/log"
caught constant 's/+ 12345/+ 12347/' rand.c 'sim_rand, .*original returns'
caught boundary 's/>= maxMultiple/> maxMultiple/' s_sim.c '^Rand, .*original returns'
caught lost-write 's/^\tnext = seed;/\t;/' rand.c 'rand__next differs'
caught start-value 's/QUAD next = 1;/QUAD next = 2;/' rand.c \
  'initial values.*rand__next differs'
caught size 's/static unsigned QUAD next/static unsigned short next/' rand.c \
  '2 bytes in the port, 4 in the original'
caught new-global '$a int made_up;' rand.c 'the original has no such global'
# The port without the generator's state: it uses a C library variable.
caught no-global 's/^static unsigned QUAD next = 1;/extern int optind;\n#define next (*(unsigned *)\&optind)/' \
  rand.c 'rand__next differs.*no such global' SeedRand
caught new-function '$a int made_up(void) { return 0; }' s_sim.c \
  'the original has no such function'
caught no-case '/"SeedRand", run_SeedRand/d' cases/rand.c \
  'SeedRand: ported, but no case tests it'
caught const-table '$a const int made_up = 1;' rand.c 'const in the port'
caught wrong-case 's/"SeedRand", run_SeedRand/"SeedRand", run_sim_srand/' \
  cases/rand.c 'SeedRand: its case calls the original 0 times'
caught one-sided 's/short b = Rand(/short b = ref_Rand(/' cases/rand.c \
  '^Rand, .*original returns\|Rand: its case calls'
# The map and its memory.
caught map-row 's/auxPtr + i \* WORLD_Y/auxPtr + i * WORLD_X/' s_alloc.c \
  'Map\[1\] points to a different place' initMapArrays
caught wrong-array 's/auxTrfPtr = trfPtr/auxTrfPtr = polPtr/' s_alloc.c \
  'TrfDensity\[0\] points to a different place' initMapArrays
caught short-array 's/polPtr = NewPtr(HWLDX \* HWLDY)/polPtr = NewPtr(HWLDX)/' \
  s_alloc.c 'allocation [0-9]* differs: original 3000 bytes, port 60' initMapArrays
caught map-write 's/^  brettPtr = /  Map[3][4] = 7; brettPtr = /' s_alloc.c \
  'allocated memory differs: allocation 0 (24000 bytes), byte 608' initMapArrays
caught overrun 's/^  brettPtr = /  Map[119][100] = 7; brettPtr = /' s_alloc.c \
  'allocated memory differs: allocation 0 (24000 bytes), byte 24000' initMapArrays
caught wrong-return 's/return ((Ptr)calloc(size, sizeof(Byte)));/return ((Ptr)calloc(size, sizeof(Byte)) + 1);/' \
  w_stubs.c 'returned addresses are different places' NewPtr
caught unset-memory 's/calloc(size, sizeof(Byte))/malloc(size)/' w_stubs.c \
  'allocated memory differs.*port a5' NewPtr
caught other-heap 's/calloc(size, sizeof(Byte))/strdup("made up")/' w_stubs.c \
  'uses strdup' NewPtr
caught unlisted '/^Map$/d' pointers.txt 'call (0, 0): Map holds an address' initMapArrays
caught unlisted-sync '/^Map$/d' pointers.txt \
  'cmp_sync (0, 0): Map holds an address' NewPtr
# The sprites: addresses inside allocated memory.
caught wrong-link 's/sprite->next = sim->sprite;/sprite->next = NULL;/' w_sprite.c \
  '(SimSprite), byte 0, points to a different place' NewSprite
caught stale-name 's/^    sprite->name = NULL;/    ;/' w_sprite.c \
  '(SimSprite), byte 4, points to a different place' DestroySprite
caught foreign-link 's/^    for (i = 0; i <= TYPES; i++)/    ref_made[0]->next = made[0]->next = (Sprite *)"";\n&/' \
  cases/selftest_sprite.c "(SimSprite), byte 0, holds an address that can't be compared" GetSprite
caught sprite-field 's/sprite->speed = 100;/sprite->speed = 99;/' w_sprite.c \
  'allocated memory differs: allocation [0-9]* (104 bytes), byte 100' InitSprite
caught not-freed 's/^    ckfree(sprite->name);/    ;/' w_sprite.c \
  'allocation [0-9]* differs: original 8 bytes, freed, port 8 bytes ' DestroySprite
caught unlisted-block '/^block SimSprite/d' pointers.txt \
  'cmp_sync: allocation [0-9]* (104 bytes), byte [04], holds an address' GetSprite
caught bad-block 's/^block SimSprite 104 0 4/block SimSprite 104 0 102/' \
  pointers.txt 'SimSprite: in pointers.txt, but its addresses' NewSprite
# The string tables: arrays of addresses inside allocated memory.
caught wrong-line 's/^      st->strings\[i\] = buf;/      st->strings[i] = buf + 1;/' \
  w_resrc.c '(strings), byte 0, points to a different place' GetIndString
caught lost-terminator 's/^\tbuf\[i\] = 0;/\t;/' w_resrc.c \
  '(strings), byte 4, points to a different place' GetIndString
caught lost-table 's/^    st->next = StringTables;/    st->next = NULL;/' w_resrc.c \
  '(StringTable), byte 12, points to a different place' GetIndString
caught lost-file 's/^  r->next = Resources; Resources = r;/  r->next = NULL; Resources = r;/' \
  w_resrc.c '(Resource), byte 16, points to a different place' GetResource
caught unlisted-array '/^array strings/d' pointers.txt \
  'allocated memory differs: allocation [0-9]* (652 bytes), byte [0-3]:' GetIndString
caught bad-array 's/^array strings 652/array strings 650/' pointers.txt \
  'strings: in pointers.txt, but 650 bytes' GetIndString
caught two-kinds 's/^array strings 652/array strings 16 652/' pointers.txt \
  'two kinds of block 16 bytes' GetIndString
# The UI calls.
caught ui-lost 's/^  Eval(buf);/  ;/' w_sound.c \
  'UI call 1 differs: original UIStartSound edit 1, port (none)' DoStartSound
caught ui-extra 's/^  Eval(buf);/  Eval(buf); Eval("UIMadeUp");/' w_sound.c \
  'UI call 2 differs: original (none), port UIMadeUp' DoStartSound
caught ui-argument 's/, channel, id);/, id, channel);/' w_sound.c \
  'UI call 1 differs: original UIStartSound edit 1, port UIStartSound 1 edit' \
  DoStartSound
caught ui-order 's/^  if (!SoundInitialized) InitializeSound();/  ;/; s/^  Eval(buf);/&  if (!SoundInitialized) InitializeSound();/' \
  w_sound.c 'UI call 1 differs: original UIInitializeSound, port UIMakeSound' \
  MakeSound
caught ui-no-effect 's/^        Rand(40);/        (void)0;/' cases/selftest_ui.c \
  'rand__next differs' MakeSound
caught ui-unchecked 's/cmp_check("start", i, 0)/cmp_result("start", i, 0, 0, 0)/; s/^    Eval_port(text);/    (void)text;/' \
  cases/selftest_ui.c 'cmp_sync (0, 0): UI call 1 differs' DoStartSound
caught ui-unchecked-end 's/cmp_check("last", 0, 0)/cmp_result("last", 0, 0, 0, 0)/; s/^    Eval_port(text);/    if (text[2] != 73) Eval_port(text);/' \
  cases/selftest_ui.c 'end of the case (0, 0): UI call 1 differs' InitializeSound
caught ui-after-check 's/^    Eval_port(text);/    if (!strstr(text, "after")) Eval_port(text);/' \
  cases/selftest_ui.c 'end of the case (0, 0): UI call 1 differs: original UIStartSound after' \
  DoStartSound
# Mistakes in the engine itself: the cases must notice them.
caught engine-false-alarm 's/if (p == q && p < ref_heap.used)/if (p < ref_heap.used)/' \
  compare.c 'CityTime holds an address' NewPtr
caught engine-stale-port 's/memcpy(g->port, port_initial\[n\], g->size);/memcpy(g->port, port_initial[n], 0);/' \
  compare.c 'no map yet (0, 0): original returns 1, port 0' initMapArrays
caught engine-own-links 's/^                    memcpy(at, &p, 4);/                    ;/' \
  compare.c '(Sim), byte 36, points to a different place' GetSprite
caught engine-array-sync 's/^            if (h->size == ref_heap.size\[i\]) {/            if (h->size == ref_heap.size[i] \&\& h->place != EVERY) {/' \
  compare.c '(strings), byte 0, points to a different place' GetIndString
caught engine-array-place 's/return p->place == EVERY ? (p->size \& ~3UL) - 4 : p->place;/return p->place == EVERY ? 0 : p->place;/' \
  compare.c 'allocated memory differs: allocation [0-9]* (652 bytes), byte [4-7]:' GetIndString
caught engine-stale-ui 's/^    ref_ui.used = ref_ui.calls = 0;/    ;/' compare.c \
  'UI call 1 differs: original UIInitializeSound, port UIStartSound' DoStartSound
# Tables of the addresses of constant text: compared by the text.
caught text-differs 's/"Jan"/"Jam"/' w_stubs.c \
  'initial values.*dateStr\[0\] is different text'
caught text-null 's/"Dec"/0/' w_stubs.c \
  'initial values.*dateStr\[11\] is null on one side only'
# The city's names: allocated, or constant text.
caught name-not-freed 's/^      ckfree(CityFileName);/      ;/' w_sim.c \
  'allocation 0 differs: original [0-9]* bytes, freed, port' SimCmdCityFileName
caught name-place 's/^      strcpy(CityFileName, argv\[2\]);/&  CityFileName++;/' w_sim.c \
  'CityFileName\[0\] points to a different place' SimCmdCityFileName
caught name-unlisted '/^CityFileName$/d' pointers.txt \
  'CityFileName holds an address' SimCmdCityFileName
caught name-differs 's/text\[\] = "Tokyo";/text[] = "Kyoto";/' \
  cases/selftest_names.c 'constant (0, 0): .*\[0\] is different text' \
  setAnyCityName
caught name-other-copy 's/^  CityName = name;/  CityName = strcmp(name, "kobe") ? name : "kobe";/' \
  w_util.c 'allocated (0, 0): CityName\[0\] points to a different place' \
  setAnyCityName
caught name-allocated 's/^    setAnyCityName(text);/    setAnyCityName(q);/' \
  cases/selftest_names.c 'constant (0, 0): CityName\[0\] points to a different place' \
  setAnyCityName
# ... or one of its globals, here a null address read as empty text.
caught name-global 's/^extern char \*ref_CityName, /&*CityFileName, /; s/"Tokyo"/""/g; s/^    setAnyCityName(text);/    setAnyCityName((char *)\&CityFileName);/' \
  cases/selftest_names.c 'constant (0, 0): CityName\[0\] points to a different place' \
  setAnyCityName
caught name-null 's/^  CityName = name;/  CityName = 0;/' w_util.c \
  'CityName\[0\] is null on one side only' setAnyCityName
caught engine-name-sync 's/if (known || g->pointers != 2)/if (g->pointers != 2)/' \
  compare.c 'allocated, after cmp_sync (0, 0): CityName\[0\] points to a different place' \
  setAnyCityName
caught engine-text-sync 's/^                if (known || g->pointers != 2)/                if (1)/' \
  compare.c "leaves the port's own (0, 0): original returns 1, port 0" \
  setAnyCityName
# A static function of the original's.
caught static-differs 's/<< 16/<< 15/' s_fileio.c \
  '^_half_swap_longs, swapped .*original returns' _half_swap_longs
caught static-no-case '/"_half_swap_longs", run/d' cases/selftest_static.c \
  '_half_swap_longs: ported, but no case tests it'
# Left static, and kept by the compiler: the engine's call counter for it,
# in tables.s, has nothing to jump to.
caught static-left 's/^void$/static __attribute__((used)) void/' s_fileio.c \
  'tables.o: in function .cmp_count__half_swap_longs' \
  _half_swap_longs
echo "selftest: OK"
