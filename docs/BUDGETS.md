# Memory and audio budgets

Version 1, for M0b. The plan has this table updated at every milestone.
1 KB is 1,024 bytes.

**Everything fits.** The game uses about 1,345 KB of the 1,472 KB of main
memory a program gets, with every sound it needs loaded. That leaves
127 KB spare, and about 235 KB of video memory besides.

## What there is

Measured by `spike/membudget`, a small disc, in Opera:

| Memory | Free | When |
| --- | --- | --- |
| DRAM | 1,472 KB, in one block | After the system has started, with a 9 KB program running. The rest of the 2 MB is the system's. |
| VRAM | 1,008 KB | Before the display is set up |
| VRAM | 708 KB | With a two-screen display |

Opening the audio folio took nothing from these. The disc brings its own
system, so the FZ-1 should give the same figures, but this hasn't been run
there.

## Main memory

| Use | KB | Basis |
| --- | --- | --- |
| Simulation: code, data, map and overlays | 263 | Measured, and an upper limit. All the original's files built with Norcroft (213), plus the arrays it allocates (50). The port leaves out much of the `w_*.c` and `g_*.c` interface code. |
| Soft-float library | 11 | Measured |
| 3DO layer: drawing, input, storage, audio, screens, text, libraries | 100 | Estimate |
| Stacks | 16 | Estimate. The reference used 6. |
| Map tiles, 960 at 16x16, 4-bit | 120 | Measured |
| Zoomed-out tiles, 960 at 8x8, 4-bit | 30 | Measured |
| Zoomed-out view: its picture, and what is in it | 52 | Calculated from `platform/video/zoomview.c` |
| Sprites, 61 pictures, 4-bit | 58 | Calculated from the original's pictures |
| The same at half the size, for the zoomed-out view | 15 | Measured |
| City map: its tiles, 960 at 2x2, 16-bit, the 14 titles, and what is beside it | 23 | Measured |
| Overlays: their areas, tinted palettes, and up to 352 cels for the zoomed-out view | 29 | Calculated from `platform/video/overlay.h`, `mapview.c` and `zoomview.c` |
| Interface art: font, tool icons, panels | 60 | Estimate |
| Sounds | 560 | Calculated (below) |
| **Total** | **1,337** | |
| Rounding and allocation overhead | 8 | Estimate |
| **Spare** | **127** | |

While a city is loaded, or chosen on the Start screen, its file takes 27 KB of
the spare. The core reads it from there.

The harness, its traces and the test scripts aren't here, because test
builds don't load sounds.

## Video memory

Nothing in main memory has to move here, but these are short-lived or
drawn rarely, so they go here first:

| Use | KB |
| --- | --- |
| Full-screen picture (title, notices), 16-bit. The Start screen, its list and the briefings take 38 KB at most of the same room | 150 |
| Saving: the packer's memory, the city and the packed save (`docs/SAVE_SIZES.md`) | 71 |
| Text and HUD bitmaps | 40 |
| The city map's picture (`platform/video/citymap.c`), kept all the time | 94 |
| Chalk: its lines twice, and 800 cels (`platform/video/chalk.h`, `chalkview.c`), kept all the time | 94 |
| The Start screen's small map (`platform/video/startview.c`), kept all the time | 24 |
| **Spare** | **235** |

## Tiles and palettes

**A coded cel can use 32 palette entries.** The probe drew cels holding
every pixel value with a 64-entry palette. 4-bit cels showed 16 colours,
6-bit and 8-bit cels 32. The plan left this to be checked.

The original's tiles use 14 colours, so 4-bit tiles lose nothing and take
half of what the plan allowed for 8-bit. A 32-colour enhanced tileset
(a stretch goal) needs 6-bit cels, 180 KB, which the spare covers.

## Sounds

The original's sounds are 22,050 Hz, 16-bit, mono. They load once at
startup, so the disc is never read during play.

**Format: SDX2**, the 3DO's own 2:1 compression, at the original's
22,050 Hz. The sound chip unpacks it, so it costs the ARM no time. The
probe loaded six such voices with a mixer. The 4:1 ADPCM format would
halve the size again, but its instruments didn't load in the probe. With
room to spare, that wasn't pursued.

| Group | Sounds | KB |
| --- | --- | --- |
| City: 3 horns, siren, monster, 2 explosions, helicopter (`HeavyTraffic`) | 8 | 308 |
| Using tools: `UhUh`, `Sorry`, `Rumble`, `O`, `A`, `E` | 6 | 28 |
| Choosing a tool: one for each | 18 | 199 |
| Interface: `Boing`, `Skid` | 2 | 24 |
| **Loaded** (rows are rounded) | **34** | **560** |
| Left out: `Computer`, `QuackQuack` | 2 | 79 |
| Left out: `Zone`, `Build`, `Woosh` | 3 | 23 |
| Left out: `Oop`, `Aaah` | 2 | 28 |
| Left out: never played by the pinned game | 8 | |

The sounds left out play only from parts of the original that the port
doesn't have:

- `Computer` and `QuackQuack`: two of the three clickable pictures on the
  notice window.
- `Zone`, `Build` and `Woosh`: the pop-up tool menus.
- `Oop` and `Aaah`: the pop-up tool menus, and network voting on tools
  (`docs/FUNCTION_MAP.md`).

**Voices: 4 at once**, which leaves two to spare. The original starts a
separate player for each sound and has no limit. When all four are busy,
the oldest stops. Sounds never change the simulation, whatever the
platform does with them (`docs/STUB_SPEC.md`, section 9).

**Pitch:** the original asks for some sounds at other speeds (the
monster's roar, `O`, `A` and `E`), but the pinned version's player ignores
that and plays them all at normal speed. The 3DO can do either. M9 asks
the owner.

M9 needs an SDX2 encoder: the pinned devkit has none. It's a small script.

## If memory runs short

In this order, before anything is dropped:

1. Move the interface art, the zoomed-out tiles and the zoomed-out view's
   picture to video memory: 131 KB.
   Measure the drawing cost first (`docs/DRAWING.md`).
2. Choosing-a-tool sounds at 11,025 Hz: 99 KB.
3. `Explosion-Low`, five seconds long, at 11,025 Hz: 55 KB.

## Checking

`container/run.sh make -C spike/membudget run` prints the probe's
figures. Each milestone updates the tables with measured sizes, and says
so if the spare falls below 100 KB.
