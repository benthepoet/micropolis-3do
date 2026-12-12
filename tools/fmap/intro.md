# Function map

Every function and global the pinned source compiles, and whether the
port keeps it. `CLAUDE.md` porting rule 6 and PORT_PLAN's coverage
checklist both work from this file.

**This file is generated.** The decisions are in
`tools/fmap/classes.txt`; the facts (what calls what, what writes what)
are read from the reference's own gcc -O0 object files. To change the
map, edit `classes.txt` and run, after `make -C ref/build`:

    container/run.sh python3 tools/fmap/fmap.py

CI runs `fmap.py check`, which fails if this file is out of date or if a
rule below is broken.

## Classes

| Class | Meaning |
| --- | --- |
| core | Ported line for line into `core/`. Touches nothing outside it. |
| split | Ported into `core/`, and reaches the platform through the named seams in `core/platform_api.h`. |
| platform | Not ported. The 3DO layer does this job its own way. |
| out | Not ported, and nothing replaces it. The note says why. PORT_PLAN's three tags count this as platform. |

Rules the check enforces:

1. Every function has exactly one class.
2. A core function calls only core and split functions, and C string and
   character functions.
3. Everything a split function reaches outside the core is covered by a
   named seam, and a function that reaches nothing outside isn't split.
   The map names each function of the original that a seam replaces, so
   none can drop out of the port unseen.
4. A function that isn't ported writes no core global, unless
   `classes.txt` says why that is harmless.

Rule 4 sees direct stores and stores into arrays by name (`Map[x][y] =`).
It does not see a store through some other pointer, such as a sprite, a
view, or a map row held in a local variable, so it is a lower bound: a
review of the platform rows still matters. `tools/fmap/plant.sh` runs in
CI and shows that each rule fails when it is broken.

`g_cam.c`, `w_cam.c` and `w_net.c` compile to nothing here (`CAM` and
`NET` are off), so they have no rows. `w_print.c` (printing a city) has
none either: neither the original's makefile nor the reference builds it.

## How the seams work

- **`UI...`, `DoPendTool` and `DropFireBombs`** are the Tcl commands the
  original sends its interface. The seam has the command's name and
  arguments, and is called at the point where the original calls `Eval`.
  The text building before it (`sprintf`, `makeDollarDecimalStr`) is
  core code, because the call log records the finished text. Where a
  command names a window, the seam takes the view.
- **Some of those commands call back into the simulation.** Their Tcl
  runs `sim ...` commands that change state: `UINewGame`,
  `UIDidGenerateNewCity`, `UIStartScenario`, `UIShowBudgetAndWait`,
  `UILoseGame`, `DropFireBombs` and others. What each does is
  `docs/STUB_SPEC.md`'s job, not a free choice of the platform layer.
- **`Clock...`** is the virtual clock and its timers and idle queue
  (TIMEBASE section 3), never the 3DO's clock.
- **`Set...`** replace `sim` commands that write a global directly. The
  interface and the scripts call them, so they run from platform to
  core.
- **`DrawEditor` and `DrawMap`** may draw anything or nothing. The state
  changes in `DoUpdateEditor` and `DoUpdateMap` stay in the core and run
  every frame, drawn or not.

The signatures are settled with STUB_SPEC; this file fixes the names and
the places they are called from.

## Findings

1. **The headless reference misses a random-number call.** A monster
   appearing, and its later roars, run
   `MakeSound("city", "Monster -speed [MonsterSpeed]")` (`s_msg.c:343`,
   `w_sprite.c:1005`). Tcl evaluates the brackets, and `MonsterSpeed`
   (`res/micropolis.tcl:1027`) calls `sim Rand 40`. So with sound on,
   each roar steps the simulation's generator. `headless.tcl` has no
   `MonsterSpeed`, so its `unknown` handler returns nothing and the
   generator is not stepped. Tested by adding the proc to a copy of
   `headless.tcl` and running the `smoke-tools` script with sound on:
   the traces part at frame 101, the frame after the monster is made,
   and `ref_rand_next` still differs at the end. The three committed
   scripts give the same traces either way.
2. **The headless reference doesn't mirror `UINewGame`.** Every load,
   scenario and new city runs it (`InitWillStuff`, `DoNewGame`), and it
   calls `sim InitGame`, `update` and `sim UpdateMaps`
   (`res/micropolis.tcl:5201`). Tested the same way on the three
   committed scripts: the only value that differs at frame 1 and at the
   last frame is the call log's hash, because more calls are made.
   Since the hash covers the log, adding it changes every golden trace.
3. Both need a reference PR, which needs the owner's approval. The port
   must follow the original, so M2 should not start on messages,
   sprites or file loading until they are settled.
4. **Tcl steps the simulation's generator in three places.** The port's
   interface must make the same calls in the same order:

   | Tcl | When | Calls | Headless reference |
   | --- | --- | --- | --- |
   | `UIMakeMonster` (`micropolis.tcl:4933`) | Monster chosen from the disaster menu | `Rand 120`, then `Rand 100`; the results are not used | Mirrored |
   | `UIGenerateNewCity` (`micropolis.tcl:4835`) | New city | `Rand16()` once, for the city's seed | Mirrored |
   | `MonsterSpeed` (`micropolis.tcl:1027`) | A monster's roar, with sound on | `Rand 40` | **Missing** (finding 1) |

   `ExplosionPitch` and `HonkPitch` would too, but nothing calls them.
5. **The number of views is a simulation input.** During an earthquake
   every editor view and every map view that passes its skip and
   visibility tests makes `2 x ShakeNow` `Rand(16)` calls
   (`w_editor.c:906`, `w_map.c:397`). The reference has one editor view
   and one map view, both always visible (`ref/patches/README.md`,
   "Display views"), and the core must keep exactly those two, whatever
   the 3DO shows. `ditherMap` and `FindXDisplay` also call `Rand`, but
   only on a black-and-white display and when a colour can't be
   allocated; the reference does neither.
6. **A failed load clears the map.** `UIDidntLoadCity`
   (`micropolis.tcl:5192`) runs `sim Fill 0` and `sim UpdateMaps`. The
   core keeps this as `FillMap`. STUB_SPEC, still to be written, has to
   say when the port calls it.
7. **Setting commands run extra updates.** `Kick` queues `DelayedUpdate`,
   which runs a whole `sim_update` outside a frame: messages, the date
   and tile animation. Most `sim` commands call it.
8. **Nothing may redraw through the update functions between frames.**
   `DisplayTileView` calls `DoUpdateEditor` when a mapped window needs
   repainting, so in the original game uncovering a window during an
   earthquake steps the generator. The reference has no mapped window
   and never does this; nor may the port.
9. **Dead code.** `random.c`, `FindPTele`, `GenerateBus`, `DoWinGame`,
   `_load_long`, `_save_long`, `ShutDownSound` and `DoPopUpMessage` are
   never reached. The ones in core files are ported anyway (rule 3 of
   CLAUDE.md: no cleanup); `random.c` is left out whole.

## Left out, for the owner to confirm

| What | Why |
| --- | --- |
| Typed cheats and tool hot keys (`doKeyDown`, `doKeyUp`) | The 3DO has no keyboard. Typing "fund" gives money and others start disasters. `ResetLastKeys` stays, because it clears `PunishCnt`, which is hashed. |
| The heat toy (`sim_heat`, `SimCmdHeat*`) | Only a typed cheat or the Tcl console reaches it. TIMEBASE section 1 already leaves it out. |
| Network voting on tools (`SimCmdPlayers`, `SimCmdVotes`) | One player. `Players` stays 1, so no tool waits for a vote. |
