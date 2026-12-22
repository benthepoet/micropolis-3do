# Function-level comparison

The original's functions and the port's, linked into one PC program. Each
ported function is called with the same state as the original's, then every
global is compared (PORT_PLAN, "Function-level comparison").

The engine here is a protected path, like the rest of `tests/harness`. The
cases are in `tests/compare/`, one file for each part of the port. They are
ordinary files: each `core/` PR adds its own.

## What it checks

- **Starting values.** Before anything runs, every global and table in the
  port equals the original's.
- **Results and globals.** After each case, what the functions returned and
  every global the port has.
- **Memory.** Both sides allocate and free the same blocks in the same order,
  and the blocks hold the same bytes, including a gap after each one that
  nothing should write.
- **Globals the port lacks.** If the original's function changes one, the
  case fails. A write can't be lost because its variable isn't ported yet.
- **UI calls.** Both sides make the same calls to the interface, in the same
  order, with the same text.
- **The port's own functions and globals.** A function the original doesn't
  have stops the build. So does a global the original doesn't have, one of
  another size, or a `const` one: the original has none, and it couldn't be
  compared.
- **Coverage.** Every function in the port's files has a case. Its case
  must check something, and call both the original's function and the
  port's, equally often. The engine counts the calls.

## How it works

`build.py` takes the finished reference build (gcc `-O0`) and gives all its
symbols the prefix `ref_`. The machine code isn't changed. The seed and the
clock are replaced in the same way as in `refsim` (`ref/patches/README.md`).

Static variables become visible as `file__name`, so `next` in `rand.c` is
`rand__next` in the port and `ref_rand__next` in the original. The port's
file must have the original's name. A second static of the same name in one
file is `file__name_2`.

The original's static functions become visible as `ref_name`, such as
`ref_DelayedUpdate`. The port's copy drops the word `static`: the platform
calls some of them (the timer's), and the cases must be able to call all of
them. A function left static in the port stops the build at the link.

## Memory and pointers

The simulation's `malloc`, `calloc` and `free` go to two areas of the
engine's, one for each side. Both fill in the same order, so the same block
is at the same offset in both. The port must allocate in the original's
order for this to hold.

A global that holds addresses, such as `Map`, is listed in `pointers.txt`.
Its values are compared by the place they point to: the same offset in the
two areas, or in the same global. `cmp_sync` translates them for the port,
and `cmp_pointer` compares two returned addresses. If both sides hold the same place in
their own areas and the global isn't listed, the case fails. A number that
only looks like an address doesn't.

A block that holds addresses, such as a sprite with its link to the next
one, is listed there too, by its size and the bytes where the addresses
start. They are translated and compared in the same way. Any other address in
allocated memory fails the case. An address that was never set still holds
`malloc`'s pattern, and that is allowed if both sides have it. Blocks are told
apart only by size, so a second kind of block must not have a listed size.
The build stops if two kinds share one.

A block with an address in every word, such as `GetIndString`'s list of
lines, is an `array`, listed by each size it has. The list is four bytes for
each byte of the file it indexes, so its sizes are those of the files.

A global whose every word is the address of constant text, such as
`dateStr`'s month names, is listed as `text`. Each side has its own copy of
the text, so its words are compared by the text they point to: both null,
or the same text. `cmp_sync` leaves the port's own addresses there.
`CityName` is one too, though a loaded city's name is in allocated memory. A
word that points there is translated and compared by place, as above, and the
port's may not point there if the original's doesn't.

A name in allocated memory is a block like any other. A case must not use a
name whose size, with its final zero, is one of a listed block's.

Memory one side allocates to set up a case, such as a file the platform has
read, the other side must allocate too, in the same order. The original's
`GetResource` and the port's platform stand-in both have to have read a
file before `GetIndString` is compared with it read.

Each case starts with empty areas and both sides' starting values, so it
gives the same result alone as in a full run. A port file that calls another
allocator, such as `realloc`, stops the build.

Within a case memory is never reused, and `malloc`'s starts with a pattern, so a use of
freed or unset memory doesn't pass by luck.

## UI calls

Every UI call of the original ends in `Tcl_Eval`. `build.py` sends that to
the engine instead, so Tcl never runs. The engine logs the command's text,
unevaluated, as the reference's call log does (`docs/STUB_SPEC.md`, section
10).

The port calls the functions of `core/platform_api.h`. Their stand-ins in
`tests/compare/seams.c` write the same command and pass it to `cmp_ui`.

Some calls change the simulation: a monster's roar draws a random number.
The stand-in does that to the port's state after `cmp_ui`. The engine calls
`cmp_ui_effect`, also in `seams.c`, to do it to the original's.

`cmp_check` compares the two logs. Calls that no `cmp_check` covers are
compared at the next `cmp_sync` or at the end of the case. If the
case has called no ported function since the last of these, the original made
its calls alone, to set up, and they are dropped. Each case
prints how many calls it compared.

## Writing a case

```c
ref_rand__next = cmp_random();  /* set up the original's state */
cmp_sync();                     /* copy it to the port */
a = ref_Rand(range);
b = Rand(range);
cmp_result("range", range, 0, a, b);
cmp_check("range", range, 0);   /* every global agrees */
```

`tests/compare/<name>.c` ends with a `cases_<name>` table that gives each
function its case. `compare Rand` runs the cases of one function.

## Not yet

- **Results that aren't integers.** `cmp_result` takes a `long`. The first
  group with a function that returns a `float` adds a comparison of its bits.
- **Recorded states** from scenario runs, beside the made-up ones.

## Known limits

- **Types aren't compared, only sizes.** Two `short`s in the port would pass
  for an `int` in the original, if their bytes matched. Review checks the
  declarations.
- **Structs are compared with their padding.** That could report a
  difference that isn't one, but never hide one.
- **`file__name_2` relies on the compiler's order.** If the two sides were
  ordered differently, unequal tables would fail the starting-value check.
  Equal ones could be swapped unnoticed. Both sides use the pinned gcc.

- **A UI call is compared by its text and order, not by the state when it is
  made.** A port that changed a global just after a call instead of just
  before would pass, if both end the same.
- **A UI call that no case reaches isn't compared.** The printed count shows
  whether a case reached any. Review checks that it reached them all.
- **An effect missing from both `seams.c` functions isn't noticed.** Review
  checks them against `docs/STUB_SPEC.md`.

## Its own test

`container/run.sh sh tests/harness/compare/selftest.sh` uses the original's
random-number, map memory, sprite list, sound and string table functions,
one static function of `s_fileio.c`, and two that set the city's names
(`setAnyCityName`, `SimCmdCityFileName`), compiled again by clang `-O2`, as
the port. They must match, and sixty-five planted mistakes, eight of them
in the engine itself, must each be caught. Tier 1 runs it.
