# Micropolis (SimCity) 3DO Port Plan

This file in the repo (`docs/PORT_PLAN.md`) is the master copy of the plan. The Claude Doc of the same name mirrors it for comments and sign-offs. If they disagree, this file wins. Changes to this file need owner approval (see Governance).

Items marked **[verify in M0]** come from memory of the original source or the 3DO SDK. Confirm them against `ref/` and the SDK docs before relying on them.

## Scope and assumptions

The port reproduces the original SimCity simulation on 3DO by translating the GPL Micropolis source nearly line for line, and replaces only the presentation layer (graphics, input, sound, storage). The whole simulation is ported and proven against the original in M2. Every later milestone adds display, controls or hardware on top and must keep passing the same trace tests.

- **Source base.** The port follows the C/Tcl Micropolis release (micropolis-activity), the GPL code EA published in 2008 from the Unix/X11 SimCity, pinned to one commit and tagged as the reference. Simulation logic lives in `src/sim/`. MicropolisCore (C++) and micropolisJS are later rewrites with renamed code and some changed behavior. Use them only to understand the C code, never as the source of a ported line.
- **Name.** The GPL release forbids using the SimCity name, so the 3DO build ships as Micropolis. "SimCity" stays in internal notes only.
- **License.** The release is GPLv3 with additional terms from EA. The 3DO build must ship with its full source, including our platform layer. See Licensing and release.
- **Language.** Port to C89, not C++. The 3DO compiler (Norcroft ARM C) is C89-era, and the original `src/sim/` code is already C.
- **Region.** NTSC only (the FZ-1 is an NTSC console). PAL is out of scope.
- **Done means:** a player can start a new city or any of the 8 scenarios, play to the end, save and load, and every simulation value matches the reference build for the same inputs.

## Target platform constraints

The 3DO has enough CPU for the simulation, but screen size, the controller, memory and 32 KB of shared save memory force real design work. The figures below are from memory; confirm them against the SDK docs in M0.

| Constraint | 3DO value | Effect on the port |
| --- | --- | --- |
| CPU | ARM60, 12.5 MHz, no FPU, big-endian | Floats are software-emulated and slow; every byte-level format needs byte-order care; scan passes over 12,000 tiles must be timed per phase from M2 |
| Memory | 2 MB DRAM + 1 MB VRAM | A memory budget table (code, sim arrays, histories, tile sets, sprites, UI, audio, trace tables, stack, frame buffers) is an M0 deliverable, updated every milestone |
| Tiles | 960 tiles at 16x16 | The original's tiles use 14 colours, so 4-bit coded cels hold them: 120 KB, and 30 KB for a pre-scaled 8x8 zoom set. A coded cel can use up to 32 palette (PLUT) entries, measured in M0b (`docs/BUDGETS.md`) |
| Display | 320x240, NTSC, 60 Hz | Only 20x15 tiles visible; HUD and cursor stay inside a defined safe area for CRT overscan |
| Graphics | Cel engine (hardware sprite/quad blitter) | Draw the map as tile cels or one composited bitmap; sprites as cels |
| Input | D-pad, A/B/C, L/R, P, X; optional 3DO mouse | Every tool and dialog must work with the controller alone; the mouse is optional. The input layer must reproduce the original's tool call sequence (see Input and tools) |
| Audio | DSP, samples from disc | Format, sample count and RAM budget set in M0; audio never touches simulation state |
| Save memory | 32 KB NVRAM, shared by all games, with file-system overhead | A raw .cty city file is 27,120 bytes (24,000 map, 3,120 history), so saves must be compressed losslessly. A tile-aware compressor targets 8 KB per save, and space is checked against actual free NVRAM at save time (see Saves) |
| Media | 2x CD-ROM | Ships as an ISO; load scenarios and art from disc |

**Toolchain.** Use trapexit's [3do-devkit](https://github.com/trapexit/3do-devkit), which builds a bootable ISO with `make` and targets Portfolio OS 2.5 and Toolkit 1.5 with the Norcroft ARM C compiler. M0 confirms that a devkit-built ISO boots on a retail FZ-1 through the ODE. Test in an emulator (the Opera libretro core) every day. Test on real hardware, a Panasonic FZ-1 with an optical drive emulator (ODE), at least once per milestone; no milestone is signed off on the emulator alone. The emulator is not authoritative for timing, cache behaviour or load times; the ODE also loads faster than a real CD drive.

## Accuracy strategy

Missing logic is caught by running the original code and the port on the same inputs and comparing all simulation state at every frame. Reading the code carefully is necessary but not enough; the comparison is what proves it.

### Porting rules

1. **Translate, don't redesign.** The sim core keeps the original function names, globals, loop order and integer math. A comment above every ported function names its source: `/* from s_zone.c: DoResidential */`.
2. **No "cleanup" inside the sim core.** Odd-looking code (magic numbers, overflow, uninitialized reads) stays until a test proves it is a bug in the original, and then it is still kept and documented. Accuracy means matching the original, bugs included, visual bugs too. Each known bug goes in `docs/BUG_REGISTER.md` (location in the source, what the player sees).
3. **Every UI hook stays a call.** Each call the original makes to the UI (Tcl `Eval`, update and redraw calls, messages, sounds) becomes a call to a stub in `core/platform_api.h`. No side effect is silently dropped, and every stub call is logged in the trace.
4. **Ordered side effects.** Any expression with more than one random-number call or other side-effecting call is rewritten as separate statements in the order the reference build actually executes them (C does not fix argument or operand evaluation order, and Norcroft may differ from gcc).
5. **Option-guarded fixes only through their own PR type.** A later bug fix or enhancement that changes simulation behaviour sits behind an option that is off by default. It arrives in a dedicated PR, and that PR must show the traces are unchanged with the option off.
6. **One owner per function.** The function map and coverage checklist track each original function to a ported function, a test and a sign-off.

### Timebase

The trace unit is one frame: one iteration of the original's simulation loop. **[verify in M0]** From memory, each frame runs one of 16 phases of the simulation (`Simulate(Fcycle & 15)`), the city date advances only in phase 0, speed settings skip frames (`Spdcycle`), and sprites (`MoveObjects`) and tile animation run in the loop around the phases, gated by the animation and speed settings. M0 documents the real loop in `docs/TIMEBASE.md`.

- The checksum is taken after every frame, and the frame counter, phase and speed counters are part of the hashed state.
- Test scripts say which frame each input lands on. Inputs include tool calls, tax and budget changes, budget-dialog responses, speed changes, option toggles, disasters, save and load.
- Each script's header fixes the starting state: city or scenario, random seed, speed, and every option flag (animation, disasters, auto-bulldoze, auto-budget, game level, and any others the M0 function map finds).

**Real-time pace.** TIMEBASE also records how many frames per second the original runs at each speed setting, measured from the GUI game in M0a. M2's full-speed target and M11's gate are set from those numbers.

### Reference build

The reference is the original `src/sim/` code built headless on a PC. Running it without its Tcl/X11 interface needs some changes, and those changes are reviewed, not hidden.

1. **Pinned source plus a patch layer.** `ref/micropolis-activity/` stays exactly as pinned. Everything needed to run it headless lives in `ref/patches/` and is applied at build time: interface stubs, the trace hook, seed injection (the original seeds from the clock when generating a city **[verify in M0]**), and shared math functions (see Floating point).
2. **Stub behaviour spec.** Where the interface controlled behaviour, the stub's choice is written in `docs/STUB_SPEC.md` and signed off by the owner. This covers at least: the budget dialog (the non-auto budget pauses the simulation and its settings feed back in), win and lose handling, what happens after a scenario ends, messages, and every interface-backed setting the simulation reads.
3. **Pinned compiler.** Build with a fixed gcc version and flags: `-m32 -msse2 -mfpmath=sse -std=gnu89 -fwrapv -fno-strict-aliasing -ffp-contract=off`, at `-O0`. The dialect is `gnu89`, not `c89`, because the pinned source uses `//` comments that gcc rejects under strict C89 in 20 files of the upstream build (18 in `src/sim`, plus `src/tcl/tclint.h` and `src/tk/tk.h`); this lets it build unmodified. The port in `core/` is still built as strict `-std=c89 -pedantic`. Also build with clang and at `-O2`; traces must be identical across all four builds, or each difference is traced to a cause and recorded in the bug register.
4. **Determinism.** Reference traces are identical across repeated runs. Allocations are zero-filled in both the reference and the port, and the reference is run under a memory checker and UBSan once in M0.

**Pinned environment.** The pinned gcc and clang, the 32-bit libraries and the 3do-devkit's Norcroft toolchain live in one container image, tagged with the reference and devkit commits. The 3DO compiler is the devkit's native Linux Norcroft ARM C 4.91 (build 130), chosen by the owner in M0a over the Windows build 128 under Wine, which needs Microsoft's MFC42.DLL. Whether builds 128 and 130 generate identical code is untested; Tier 3 on the FZ-1 is the check on real hardware. CI and local builds use the same image.

**The original game, once.** From M0a the original GUI game is run on a 32-bit Linux machine (Debian's micropolis-activity package or a container). It is used to check every stub-spec choice against real behaviour and to measure the pace of each speed setting. A screen is captured from it only when a question about the original's look needs one. It is a check on the headless reference, not a replacement for it.

### State checksum and call log

- **State manifest.** The list of hashed state is generated from the ctags list of every global and array in `src/sim/`, saved as `tests/STATE_MANIFEST`. Leaving anything out needs a written reason in that file. It includes at least: the map and every overlay array; census, averages and history arrays; demand valves; funds, cash flow, tax rate and all budget and funding variables; frame, phase, speed and date counters; evaluation variables; scenario and disaster counters; message state; the random-number state; and the full sprite list.
- **Canonical form.** Each value is written field by field as big-endian 16 or 32 bits before hashing, never as raw memory, so the checksum is the same on PC and 3DO when the values are the same.
- **Call log.** Every stub call (function name and arguments, in order) is part of the trace, which makes "every UI hook stays a call" testable.

### Function-level comparison

The original and the port are linked into one PC test program, with the reference's symbols renamed by prefix. For each ported function, the harness sets both copies to the same state (recorded states from scenario runs, plus random states), calls both, and compares all globals afterwards. This finds a wrong function before full simulation runs are possible, and it runs on every PR that touches `core/`.

### Test tiers

| Tier | Where | When | What runs |
| --- | --- | --- | --- |
| 1 | PC (CI) | Every PR | Function-level comparison; full script suite on the ported core vs golden traces |
| 2 | Emulator, headless (CI) | Every PR; the long scripts weekly and at every milestone | The script suite on the 3DO build in the Opera core, writing a result file. The 50-year scripts (`tests/scripts/long`) take six to eight minutes each, so they run in their own workflow (`.github/workflows/long.yml`), not on every PR |
| 3 | FZ-1 through the ODE | Every milestone | A reduced script set in a test-mode build that shows one chained checksum per script on screen, and the first mismatched frame on failure. Test mode never writes to NVRAM |

**Test set:** the 8 scenarios run to their end condition, then for the post-scenario period the stub spec defines; the bundled sample cities for 50 game years; generated maps from 20 fixed seeds for 50 game years; and a 1,000-year soak in M11 (where the reference's own overflow behaviour is the authority). Every tool, every disaster, every option flag, save and load, and every budget-dialog path appear in at least one script.

**Crash display.** Test-mode and debug builds catch asserts and crashes and show the script, frame and failing check on screen, so a failure on the FZ-1 is never just a frozen picture.

### Portability hazards

- **Byte order.** The 3DO is big-endian; the PC is little-endian. City files are big-endian; never byte-swap twice. Hash only the canonical form.
- **`char` signedness.** ARM `char` is unsigned; x86 is signed. Every `char` used as a number becomes explicitly `signed char` or `unsigned char`, matching the reference.
- **Integer sizes.** 16-bit `short`, 32-bit `int` and `long`; the reference is built `-m32`. C89 static asserts (the negative-array typedef trick) check this on both builds.
- **Signed overflow.** The original relies on wraparound in places. The reference uses `-fwrapv`; the port's arithmetic must wrap the same way, and the function-level comparison tests those paths.
- **Evaluation order.** See porting rule 4.
- **Random numbers.** The original's own generator, ported exactly. M0 includes a test that the port and the reference produce the same sequence from a known seed.
- **Floating point.** M0 lists every float and double use and every math-library call in `src/sim/`. Basic operations (`+ - * /`, `sqrt`) match between SSE and IEEE soft-float. Any transcendental call (`sin`, `pow`, `exp` and so on) is replaced by one self-contained implementation compiled into both the reference (through `ref/patches/`) and the port. Each intermediate's precision is pinned with explicit casts and temporaries.
- **C89 dialect.** The core builds as strict C89 on the PC (`-std=c89 -pedantic`) so Norcroft problems show up on every PR. No `//` comments, no mixed declarations and code, no `long long`, no `inline`, no `stdint.h`, no bitfields in saved or hashed data. M0 compiles the whole core with Norcroft to confirm the list.
- **Timing.** Frames come from a fixed counter, never from wall-clock time. Frame drops never skip or repeat a frame.

## Architecture

The code splits into a portable sim core (ported verbatim, built for both PC and 3DO) and a 3DO platform layer (written new). Micropolis mixes simulation and interface code inside the same files, so the split is made function by function, not file by file.

- **Function map.** M0 generates `docs/FUNCTION_MAP.md` from ctags: every function and global in `src/sim/`, tagged core, platform or split. Each split function gets a defined seam in `core/platform_api.h`.
- **Interface-backed settings.** Settings the original kept in Tcl variables (game level, speed, delay, option toggles) become explicit setters in the platform API, logged in the trace like any other input.
- **Starting guess by file** (superseded by the function map in M0):

| Original files (src/sim/) | What they do | Likely home |
| --- | --- | --- |
| s_sim.c, s_zone.c, s_traf.c, s_power.c, s_scan.c | Main loop, phases, zones, traffic, power, overlay scans | Core |
| s_eval.c, s_budget.c, s_disast.c, s_gen.c, s_msg.c | Evaluation, budget, disasters, terrain generator, messages and scenario checks | Core, with display parts split out |
| s_fileio.c, s_init.c, s_alloc.c | Load, save, init, memory | Core; storage backend in platform |
| w_sprite.c, w_tool.c, g_ani.c | Sprites, tool rules, tile animation | **Core** (they change simulation state) |
| w_update.c, w_util.c, w_inter.c, w_stubs.c, w_budget.c, w_eval.c | Fund and date updates, the random-number generator (likely), loop control, budget and evaluation windows | **Split** (state and display mixed) |
| w_graph.c, w_map.c, g_map.c, g_smmaps.c | Graphs and mini-maps | Platform, reading core data |
| w_tk.c, w_x.c, w_editor.c, g_bigmap.c, w_sound.c and other Tcl/X11 glue | Windowing, drawing, input, sound | Replaced by platform layer |

The platform layer has five parts: video (tile renderer, overlays, sprites, UI panels), input (controller and mouse), audio, storage (NVRAM saves, disc assets) and the test-mode trace display.

### Input and tools

In the original, drawing tools act cell by cell as the pointer moves (`ToolDown`, `ToolDrag`, `ToolUp` **[verify in M0]**), and auto-connect depends on that sequence. The platform input layer must emit the same sequence of core tool calls, in the same cell order, that the original produces for the equivalent mouse path. Scripts record tool input at that layer. Controller conveniences such as drag-to-build lines are allowed only if they produce the same call sequence as a mouse drag over the same cells.

### Saves

Saves are made as small as possible first; running out of space is a clear, recoverable message that never loses a save. There is no fixed per-save allowance: 8 KB is the target for real cities, not a hard limit.

1. **Tile-aware lossless compression.** Each tile, with its flags and power, is guessed from its neighbours and its building's pattern, and only wrong guesses are spelled out. History graphs are stored as differences from one entry to the next. An arithmetic coder stores the result. The compressor is `platform/save/`, measured in `docs/SAVE_SIZES.md`.
2. **Space checked at save time.** The city is compressed first, then its size is compared with the actual free NVRAM, and the size is shown before writing.
3. **When it does not fit.** The player is told exactly what is needed ("This city needs 9 KB; 6 KB is free") and can delete older Micropolis saves from the save screen. Micropolis never deletes other games' saves; the message points the player to a storage manager for those.
4. **Safe overwrite.** A new save is written and read back to verify it before the old one is deleted. If there is only room to overwrite in place, the player is warned that an interrupted write could lose the old save and chooses whether to continue.
5. **No save codes or other media.** Extreme, chaotic cities that cannot fit get the message in step 3.

## Development workflow

All work happens on a separate branch in its own git worktree and reaches `main` only through a reviewed pull request. Nobody, human or Claude Code, commits to `main` directly.

1. **One branch per unit of work**, named by milestone: `m2/zones`, `m4/zoom-view`, `fix/m3-anim-cadence`, `stretch/tileset`. Keep each branch to one coverage-checklist group or one feature, so a trace mismatch points at a small diff.
2. **One worktree per branch**: `git worktree add ../micropolis-m2-zones -b m2/zones`. Parallel work runs in separate worktrees, never by switching branches in one folder. Remove the worktree after merge.
3. **Required checks before merge:** PC and 3DO ISO builds; Tier 1 and Tier 2 tests; the function-coverage check (every function in the function map tagged core exists in `core/` or is listed as not yet ported); the UI-hook check (every UI call pattern in the original maps to a stub); and the protected-path check.
4. **Milestone PRs** also need the Tier 3 FZ-1 result and the owner's hardware checklist recorded in the PR before merge.
5. **Protect `main`**: required checks, one approval, no force pushes, branch up to date with `main` before merge. Tag each milestone merge (`m2-done`).

### Roles

Claude Opus implements; Claude Sonnet reviews every pull request adversarially; the owner merges.

| Role | Who | Does | Never does |
| --- | --- | --- | --- |
| Implementer | Claude Opus (Claude Code main session) | Works in the branch's worktree, ports code, runs builds and tests, opens the PR, answers every review finding in the PR | Merges, dismisses a finding without a written reason, changes protected paths in a normal PR |
| Adversarial reviewer | Claude Sonnet (`pr-reviewer` subagent, run from the copy on `main`) | Assumes the diff is wrong and tries to prove it; compares each changed function against `ref/`; reads earlier review rounds and answers in the PR; reports findings with evidence | Edits code, approves on a passing trace alone |
| Owner | Project owner | Hardware checks on the FZ-1, approves protected-path changes, settles disputes, merges | — |

- **Evidence.** Every high finding must give the reference line, the port line and a concrete input or situation that would expose the difference. A high without evidence counts as medium.
- **Rounds.** After fixes, the reviewer reviews again from a fresh context, reading the earlier findings and the implementer's written answers in the PR. After 3 rounds with blocking findings still open, the PR goes to the owner to decide.
- **Independence.** The reviewer is always run from the definition on `main`, never from a PR's copy. Once CI exists, CI runs it. The mechanical checks and the function-level comparison are the non-Claude safety net under both models.

### Governance of protected paths

These paths change only through a "reference PR" that the owner approves, enforced with CODEOWNERS: `ref/` (including `ref/patches/`), `tests/golden/`, `tests/scripts/`, `tests/STATE_MANIFEST`, the test harness, `platform/runner/` (the port's script checks), `docs/STUB_SPEC.md`, `docs/PORT_PLAN.md`, `CLAUDE.md` and `.claude/agents/`.

- Golden traces are generated only by CI from a tagged reference build, and stored with that tag and the checksum-format version.
- Every regeneration is logged in `tests/golden/CHANGELOG.md` with its reason.
- A normal PR that touches any protected path is a high finding for the reviewer and fails the protected-path check.

## Roadmap at a glance

| Phase | Milestones |
| --- | --- |
| Foundation | M0a Feasibility spike, M0b Specs and budgets, M0c Test infrastructure, M1 Static city, M1b Interface design, **M2 Full sim core** |
| Playable city | M3 Living map and sprites, M4 Mini-map/zoom/overlays, M5 Tools and controls |
| Full game | M6 Scenarios and disasters, M7 Info screens, M8 New cities and saves |
| Ship | M9 Sound, M10 Polish, M11 Release |

M2 is where the whole simulation is proven against the original. Every later milestone is display, controls or hardware built on that core, and must keep passing the same tests.

## Milestones

Each milestone is signed off only when its tests pass at the tiers listed and, from M1 on, the owner's hardware checklist is complete. No milestone may break an earlier gate.

**Owner's hardware checklist (FZ-1 and CRT).** Exact pixel matching is automated in the emulator, so the owner checks only what hardware shows: everything inside the safe area with no overscan clipping; colours and readability on a CRT; no flicker or tearing; load times from the ODE; controller feel and response; and the Tier 3 checksum on screen. The developer hands over the ISO and the checklist, with a screenshot of the original where one helps. Differences that come from known bugs in the original are checked against the bug register, not fixed.

| # | Milestone | What you will see | Gate |
| --- | --- | --- | --- |
| M0a | Feasibility spike | A devkit-built test ISO boots on the FZ-1 through the ODE and shows the tile sheet; the original sim core, compiled with Norcroft, runs a large city on the FZ-1 with its frame time on screen; the PC reference prints checksums; the original GUI game's pace at each speed setting is measured | Reference results identical across repeated runs; original core compiles under Norcroft (fixes needed are listed); speed, compiler-change, memory, boot and repeatability results graded against the M0a pass/fail criteria; amber results become named tasks; red results go to the owner after at most one week of investigation |
| M0b | Specs, budgets and the original game | The original GUI game running on a 32-bit Linux machine | Reference identical across gcc/clang at -O0/-O2; random sequence test passes; delivered: TIMEBASE (with real-time pace per speed), FUNCTION_MAP, STATE_MANIFEST, STUB_SPEC signed after checking it against the GUI game, float inventory, memory and audio budgets v1, LICENSES.md, save sizes of sample and mature cities measured with the tile-aware compressor, PLUT limit confirmed |
| M0c | Test infrastructure | A PR triggers CI: PC build, ISO build (native Norcroft), and one script run headless in the emulator with its result file; the dump tool points at a deliberately planted difference | Tier 1 and Tier 2 run automatically on every PR in a pinned container image; script format documented; the 3DO test build loads scripts from disc and shows an on-screen crash/assert report; golden traces regenerate only in CI from a tagged reference; the reviewer runs from the definition on main |
| M1 | Static city on screen | A bundled scenario city loads from disc and scrolls with the D-pad across all 120x100 tiles | No simulation yet. Loaded map equals the reference (canonical checksum); emulator framebuffer matches a PC render of the same tiles and palette exactly at 5 scroll positions |
| M1b | Interface design | Mockups of every screen at 320x240: map with HUD, tool selection, menus, budget, evaluation, graphs, messages, query and save screens, in the chosen bitmap font, viewed on a CRT | Owner approves the mockups; every original message and dialog string fits its screen at the chosen font size; everything sits inside the safe area |
| M2 | Full sim core | The whole simulation runs headless on 3DO; a debug display shows date, funds, population and the running checksum | Every core function passes the function-level comparison; full script suite passes at Tiers 1 and 2; Tier 3 subset passes on the FZ-1; time per phase logged |
| M3 | Living map and sprites | Zones grow and decay on screen; animated tiles; trains, planes, helicopter, ships, monster, tornado and explosions drawn | Display reads core state only (no new core logic); all traces still pass; emulator framebuffer matches PC renders at fixed frames |
| M4 | Mini-map, zoom and overlays | Full-screen mini-map (2 px per tile); one-button 8x8 zoomed-out view (40x30 tiles) keeping the cursor centred; every overlay at both zooms | Overlay renders match PC renders of the same data; switching zoom mid-run leaves traces unchanged; 8x8 cursor readable on the FZ-1 and a CRT |
| M5 | Tools and controls | A city built from scratch with the controller using every tool | Controller input produces the same tool call sequence as the reference mouse path for every tool script, including drags, map edges, water, overlaps, no funds and auto-connect |
| M6 | Scenarios and disasters | All 8 scenarios open with their briefing, show their disasters and end on the win or lose screen the stub spec defines | Full-length scenario scripts match, including outcome and post-scenario behaviour |
| M7 | Information screens | Budget (yearly dialog and auto-budget), evaluation and poll, 10- and 120-year graphs, messages, query tool | Every on-screen number equals the reference value at the same frame; scripted budget-dialog responses match |
| M8 | New cities and saves | Generated terrain from a seed; save and load with the save size and free space shown; deleting older Micropolis saves from the save screen; the not-enough-space message | Generator matches for 20 seeds; the save, load and continue script matches the reference running the same script; the saved fields round-trip losslessly; state the original drops on load is still dropped (documented); every test city compresses under 8 KB and round-trips exactly; the not-enough-space, delete-old-save and safe-overwrite paths each work on the FZ-1; an interrupted save never corrupts the previous one |
| M9 | Sound | Sound effects for the original's sound calls | Audio never touches simulation state; sound stub calls in the trace unchanged since M2; audio within its memory budget |
| M10 | Polish | Mouse driving every tool and screen, speed settings, pause, controller help, and the GPL legal-notice screen | Traces pass with mouse and audio active; mouse drags produce the same tool calls as the reference |
| M11 | Performance and release | A large late-game city at full speed on the FZ-1; final ISO | Worst-case frame time under the target set in M2 at every speed; 1,000-year soak matches; memory budget final; ISO ships with source on disc and a written offer, LICENSES.md and the legal notices |

The sim core (M2) is ported on the PC in parallel with M0c, M1 and M1b, once M0a has passed. Within M2, each coverage-checklist group is its own PR, gated by the function-level comparison; the full script gate applies when the last group lands.

### Stretch goal: enhanced tileset

An optional, prettier tileset can be added any time after M4. It never blocks a core milestone, and the original tileset stays the default.

- **One-for-one swap.** Same tile count, each index drawing the same thing; same zone footprints (3x3 zones, 4x4 plants, 6x6 airport); same animation cycle lengths; same sprite frames and directions. Only the pictures change.
- **Size and memory.** Stay at 16x16 plus a matching 8x8 zoom set, within the memory budget.
- **Licensing.** All new art is drawn from scratch and licensed GPL-compatible (GPL, CC0, CC BY or CC BY-SA 4.0), with source files in the repo. No art or close redraws from other SimCity releases.
- **Selectable.** A menu option switches tilesets; emulator render checks always use the original set.
- **Gate.** A script confirms the enhanced set matches the original's tile count, animation sequences and sprite layout; traces pass with either set active; the art is reviewed on the FZ-1 and a CRT.

## Schedule, bottlenecks and cut list

Time estimates are set after M0a, once the riskiest unknowns are measured, and each milestone's estimate is revisited at its sign-off.

- **Kill and rethink criteria for M0a** are set out in M0a pass/fail criteria below and were approved by the owner on 7 December 2026.
- **The owner is the main bottleneck.** Tier 3 FZ-1 runs, hardware checklists, protected-path approvals, the stub-spec sign-off and the interface-design approval all need the owner. Hardware checks are batched into one session per milestone.
- **Review turnaround** is capped at 3 rounds per PR before the owner decides.
- **Parallel tracks:** after M0a, the sim-core port on the PC runs alongside test infrastructure (M0c), the static city (M1) and interface design (M1b).

### M0a pass/fail criteria

Each check is graded green (proceed), amber (proceed with a named task) or red (stop; investigate for at most one week, then the owner decides). Everything is measured on the FZ-1, never the emulator, using the original code built with Norcroft and no rendering. The figures are deliberately cautious starting points.

**Speed.** Test cities: the largest bundled city after 50 years of reference play, plus a worst case with a fire spreading through a dense area and every sprite active. Measure the worst single frame, not the average. The original GUI game's pace at each speed setting is measured in M0a so the red line is a real number.

| Grade | Worst single frame (simulation only) | Action |
| --- | --- | --- |
| Green | 8 ms or less | Proceed; half of each 16.7 ms frame stays free for drawing and input |
| Amber | 8–33 ms | Proceed; design time-slicing of the heavy phases across display frames, without changing their order, before M2 |
| Red | Cannot keep up with the original's normal speed even with every frame given to the simulation | Owner chooses: cap the fastest speed, hand-optimise hot loops (proven identical by the function-level comparison), or rethink |

**Compiler changes.** Measured as a share of the original's functions.

| Grade | What compiling under Norcroft took | Action |
| --- | --- | --- |
| Green | Only mechanical dialect fixes (old-style declarations, comment style, declaration placement, header and type shims); no expression changes meaning | Proceed |
| Amber | Up to about 5% of functions restructured for compiler limits or bugs, each proven identical by the function-level comparison | Proceed; keep a list of compiler workarounds |
| Red | More than 5% restructured, a miscompile with no workaround, or wide dependence on types the compiler lacks | Owner chooses: another compiler for the core if one links with the 3DO system, heavier manual porting, or rethink |

**Other checks.**

| Check | Green | Amber | Red |
| --- | --- | --- | --- |
| Memory: simulation code, data and stack | 512 KB or less | 512 KB–1 MB (budget tight; enhanced tileset likely dropped) | Over 1 MB |
| Boot: devkit ISO on the FZ-1 through the ODE | Boots | — | Does not boot; fix before anything else |
| Repeatable reference after patch-layer fixes | Identical every run | — | Not identical |

**Cut list**, in the order features are dropped if the project falls behind:

1. Enhanced tileset (already a stretch goal)
2. Mouse support
3. 8x8 zoomed-out view
4. Sound polish (sound calls stay stubbed and logged)

Never cut: accuracy gates, the controller interface, scenarios, saves and the information screens.

## Source coverage checklist

Nothing in the core counts as ported until its rows in `docs/FUNCTION_MAP.md` are checked and its functions pass the function-level comparison. The groups below are the sign-off order within M2.

- [ ] State manifest, canonical checksum and call log in place on both builds
- [ ] Globals and data tables: tile constants, zone tables, tool cost table, animation table, sprite tables, message strings
- [ ] Random number generator, ported exactly, with its seeding seam
- [ ] Main loop and timebase: frames, phases, speed skipping, census, tax collection timing
- [ ] Map scan: every tile type handler (roads, rail, wires, bridges, fire, radiation, flood, special buildings)
- [ ] Zones: residential, commercial, industrial growth and decline, hospitals and churches, building placement
- [ ] Traffic: trip generation, path search, traffic density map
- [ ] Power: plant capacity and grid flood fill
- [ ] Overlay scans: pollution, land value, crime, density, growth rate, police and fire coverage, smoothing
- [ ] Budget and funding effects on roads, police and fire
- [ ] Evaluation: score, problems, approval poll, city class
- [ ] Disasters: each trigger, its spread, and scenario-scheduled disasters
- [ ] Sprites: each type's movement, spawning rules and collisions
- [ ] Tile animation
- [ ] Tools: each tool's rules, costs, auto-connect and bulldozer cases
- [ ] Messages and scenario win/lose checks
- [ ] Terrain generator
- [ ] City file load and save (byte order, history arrays, settings, what load resets)
- [ ] Every UI callback mapped to a platform stub (checked mechanically)

## Risks and mitigations

| Risk | Effect | Mitigation |
| --- | --- | --- |
| Interface code that changes simulation state is treated as display | Silent divergence | Function-level map with split seams; call log in the trace; sprites, tools and animation in the core |
| Headless reference stubs make behavioural choices | The "original" tested against is not the original | Stub behaviour spec signed by the owner; patches kept outside the pinned source |
| Compiler differences (evaluation order, overflow, floats) | Desyncs that appear only on hardware | Pinned flags with -fwrapv; four-way reference cross-check; ordered side effects; shared math functions; Tier 2 and 3 tests |
| Golden traces or scripts changed to force a pass | False confidence | Protected paths, CODEOWNERS, CI-only regeneration, changelog |
| Reviewer and implementer share blind spots, or reviews never converge | Missed bugs or stalled PRs | Mechanical checks and function-level comparison; evidence rule; 3-round cap, then the owner |
| Mature cities do not compress into the save budget | Players cannot save | Tile-aware compression measured in M0; free space checked at save time; in-game deletion of older Micropolis saves; safe overwrite |
| Large cities run slowly on a 12.5 MHz ARM60 | Slowdown at high speed | Per-phase timing from M2; spread work across frames without changing order or moving it across an input |
| 20x15 visible tiles feel cramped | Hard to plan a city | 8x8 zoom view and full-screen mini-map (M4) |
| Controller conveniences change tool call sequences | Different city from the same intent | Input layer must reproduce reference call sequences (M5 gate) |

## Licensing and release

- **M0:** read EA's additional GPL terms in full and list each obligation; produce `LICENSES.md` listing every component, its license and source (original code, assets, fonts, sounds, devkit parts, new code and art, including AI-assisted work).
- **M10:** add the legal-notice screen GPLv3 requires for interactive programs.
- **M11:** ship the complete source (including build scripts and asset conversion tools) on the disc and with any download, plus a written offer.
- **Before public release:** get legal advice on redistributing the 3DO system software and linked SDK libraries inside the ISO. Never commit 3DO SDK or Portfolio OS files into `core/` or `platform/`.

## Open questions

None at present.

## Decisions

- Port from micropolis-activity `src/sim/`, pinned to one commit, with reviewed patches kept separate.
- Keep the original's bugs, visual ones included; any fix goes behind an off-by-default option through its own PR type.
- Support the mouse as an optional input; the controller is the full path.
- Test on an FZ-1 with an ODE; NTSC only; English only.
- Offer 16x16 and 8x8 zoom levels.
- Save only to the built-in 32 KB NVRAM, with no support for the FZ-EM256 or other expansion memory; tile-aware compression with an 8 KB target, free space checked at save time, and safe overwrite.
- An enhanced tileset is a stretch goal, never a requirement.
- All work goes through a branch, its own worktree and a pull request.
- Opus implements; Sonnet reviews every pull request adversarially; the owner merges.
- This repo file is the master copy of the plan.
