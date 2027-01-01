# Licenses

What the licences ask of this port, then every component in the repo, its
license and where it came from. This is our reading, not legal advice.

## What we must do

EA's additional terms are in `ref/micropolis-activity/README`, under
"ADDITIONAL TERMS per GNU GPL Section 7". They apply to the whole game.

### EA's additional terms

| # | Term | What it means here | Where it's met |
| --- | --- | --- | --- |
| E1 | No rights to the SimCity trademark or any other EA trademark | The game, disc, box, icons and web pages use only "Micropolis" | Every release: search the disc's files and our text (see below) |
| E2 | Don't claim affiliation or association with EA or its employees | Say that the port is independent. Credits name people as authors of the original, never as backers of the port | `README.md` now; legal screen (M10) |
| E3 | Every copy includes EA's copyright notice and these terms | The notice and the full terms go on the disc and with every download. Ported files keep them in their header | Each `core/` file from M2; disc (M11) |
| E4 | If we promise users anything by contract, such as a warranty or support, we cover EA's resulting liability | Offer no warranty or support contract | Release text (M11) |
| E5 | Don't misrepresent the origin. Mark modified versions as modified, not as the original program | Call it a modified version, ported to the 3DO, on the legal screen and in the release text | Legal screen (M10), release text (M11) |
| E6 | EA's disclaimer of warranty | Goes with the terms in E3 | As E3 |

### GPLv3

| # | Section | What it means here | Where it's met |
| --- | --- | --- | --- |
| G1 | 4 | Keep all notices and give every user a copy of the GPL | Disc: `COPYING` (M11) |
| G2 | 5a | Say prominently that we changed the work, with a date | Each `core/` file's header from M2; legal screen (M10) |
| G3 | 5b, 5c | The whole game is under GPLv3 with EA's terms. Nothing in it may have a licence that conflicts | This file: a row for each part |
| G4 | 5d | The program shows its legal notices: copyright, no warranty, that it may be passed on under the GPL, and how to read the licence | Legal screen (M10) |
| G5 | 6 | Give the complete source, with build scripts and asset converters, to everyone who gets the game | Source on the disc and with downloads, plus a written offer (M11) |
| G6 | 7 | State the additional terms, or where to find them, in each source file they apply to | Each `core/` file's header from M2 |

### Other notices the game must carry

| # | Part | What to do |
| --- | --- | --- |
| N1 | `rand.c`, the simulation's random numbers (University of California, 1990) | Keep its notice in the ported file, and put the notice in the disc's documentation (its condition 2). Never use the University's name to promote the game (condition 4). Condition 3, the credit in advertising, conflicts with the GPL, but the University withdrew it for all its BSD code on 22 July 1999. Micropolis's `README` also gives this file under a plain permissive notice |
| N2 | Berkeley SoftFloat, in `platform/softfp/` | Put `SOFTFLOAT-NOTICES` in the disc's documentation. Its open question is in the table below |

### Not settled

- **The 3DO system software.** Every disc needs Portfolio files, the boot
  code and linked SDK libraries, which are proprietary. Whether they may be
  passed on, and whether they may be combined with GPL code, needs legal
  advice before any public release (`docs/PORT_PLAN.md`, "Licensing and
  release"). Until then, no ISO is published.
- **SoftFloat Release 2's indemnity clause** beside the GPL (N2).

### Trademark search

Done 2026-12-13 on the pinned source, ignoring the licence text itself:

- The text the game shows (`res/stri.*`, `res/micropolis.tcl`) never says
  SimCity.
- `sim.c:621` prints "Copyright (C) 2002 by Electronic Arts, Maxis". It is
  start-up text for a terminal, and the 3DO doesn't show it.
- `cities/neatmap.cty` holds the word at byte 551, inside the numbers for
  its history graphs. It looks like leftover memory from the Mac that saved
  it. The game never shows it as text. The game's disc carries this city since
  M6, so the release check will find it there and has to decide.
- Every other use is in a source comment or in a file the port doesn't use,
  such as the manual and the desktop launcher. Any of these that go on the
  disc as part of the source (G5) stay as they are.

Not searched: words drawn inside pictures. The release check (M11) repeats
the search on the final disc and looks at each picture.

## Components

| Component | Path | License | Source | Ships on the 3DO disc |
| --- | --- | --- | --- | --- |
| Micropolis (micropolis-activity) | `ref/micropolis-activity/` | GPLv3 with EA's additional terms under GPL section 7 (`README` lines 53 onward: no SimCity trademark, keep the notice and terms, liability indemnity) | https://github.com/SimHacker/micropolis at `71419f5` | As source (GPL); the port in `core/` is derived from it |
| Random number generator (bundled with Micropolis) | `ref/micropolis-activity/src/sim/rand.c` | BSD, copyright 1990 Regents of the University of California (N1 above) | Same | Yes, ported to `core/` in M2. `random.c`, under the same terms (1983), isn't used |
| Sounds | `ref/micropolis-activity/res/sounds/` | GPLv3 with EA's additional terms: the `README` names them as part of Micropolis | Same | Yes, 34 of them, converted (`docs/BUDGETS.md`) |
| Cities, scenarios, text and pictures | `cities/`, `res/snro.*`, `res/stri.*`, `res/hexa.*` and `images/` in `ref/micropolis-activity/` | GPLv3 with EA's additional terms, as the sounds | Same | Yes, those the game uses, converted |
| DejaVu LGC fonts (bundled with Micropolis) | `ref/micropolis-activity/res/dejavu-lgc/` | Bitstream Vera licence; DejaVu's changes are public domain; Arev glyphs copyright Tavmjong Bah | Same; http://dejavu.sourceforge.net | No. The port has its own font (`tools/ui/`) |
| Pie menus (bundled with Micropolis) | `ref/micropolis-activity/src/sim/w_piem.c` | Permissive notice, copyright 1992 Don Hopkins | Same | No. The 3DO has its own menus |
| Tcl 6.4 (bundled with Micropolis) | `ref/micropolis-activity/src/tcl/` | UC Berkeley permissive notice (copyright 1987-1992 Regents of the University of California) | Same | No. Reference build only |
| Tk (bundled with Micropolis) | `ref/micropolis-activity/src/tk/` | UC Berkeley permissive notice | Same | No. Headers only, for the reference build |
| TclX (bundled with Micropolis) | `ref/micropolis-activity/src/tclx/` | Permissive notice (copyright 1992 Karl Lehenbauer and Mark Diekhans) | Same | No. Headers only, for the reference build |
| Headless reference layer | `ref/patches/`, `ref/build/` | GPLv3 (new code, AI-assisted) | This repo | No |
| 3do-devkit (Norcroft ARM C 4.91 SDT 2.51, Portfolio 2.5 headers and libraries, trapexit's tools) | container image only, `/opt/3do-devkit` | Mixed: ARM SDT and the 3DO SDK are proprietary; trapexit's components carry their own licenses (devkit README) | https://github.com/trapexit/3do-devkit at `e997dc3` | Linked Portfolio libraries, and from M0a the devkit's `takeme/` disc base (Portfolio OS binaries, the patched Game Guru `boot_code`, `signatures`; devkit README, "Boot code provenance") on the test ISOs. Every 3DO disc needs these to boot. Get legal advice before release (PORT_PLAN, Licensing). Never committed to this repo |
| Opera libretro core, with its built-in Opera Boot ROM | container image only, `/opt/opera` | Opera: FreeDO's modified LGPL (non-commercial use with credit; commercial use needs the FreeDO owners' approval), trapexit's contributions LGPL-2.1-or-later (Opera `LICENSE`). Opera Boot: GPL-2.0-only | https://github.com/libretro/opera-libretro at `973f5dd`; https://github.com/trapexit/opera-boot | Test tool only, for the headless emulator tests (`tools/emu/oprun`). Never linked into or shipped with the game. Never committed to this repo |
| oprun, the headless Opera runner | `tools/emu/` | GPLv3 (new code, AI-assisted) | This repo | Test tool only |
| Soft-float library | `platform/softfp/` | GPLv3 for our code, AI-assisted. `softfp.c` is a derivative work of John R. Hauser's Berkeley SoftFloat (it follows Release 2; the same algorithms are in Release 3e). The Release 2c notice is kept in the `softfp.c` header, and both the 2c notice and the 3e BSD-3 licence are in `platform/softfp/SOFTFLOAT-NOTICES`. **Open for legal review:** Release 2's indemnity clause and GPLv3 compatibility | This repo; notices from http://www.jhauser.us/arithmetic/SoftFloat-2c.zip and https://github.com/ucb-bar/berkeley-softfloat-3 | Yes, linked into the 3DO build |
| Norcroft spike shims | `spike/norcroft/` | GPLv3 (new code, AI-assisted) | This repo | No |
| ARMulator reference rig: POSIX headers and freestanding C runtime | `spike/armrefsim/` | GPLv3 (new code, AI-assisted) | This repo | No. Test rig only |
| X11 and Xpm headers | container image only, `/usr/include/X11` (Debian libx11-dev, libxpm-dev) | MIT/X11-style permissive notices | Debian bookworm packages, pinned by the snapshot date above | No. Read at build time by the gcc reference and `spike/armrefsim`; never committed |
| GUI pace probe, run script and rate script | `spike/guipace/` | GPLv3 (new code, AI-assisted) | This repo | Measurement only. It builds and runs the pinned original game (Micropolis with its bundled Tcl 6.x, Tk 3.x and TclX, under their upstream licenses) in the container; the built game is never committed or shipped |
| FZ-1 boot test program and tile-page script | `spike/fz1boot/` | GPLv3 (new code, AI-assisted) | This repo | Test ISO only, never a release disc |
| FZ-1 speed test: Portfolio runtime layer, timing wrappers, menu and results screen | `spike/fz1speed/` | GPLv3 (new code, AI-assisted) | This repo | Test ISO only, never a release disc. The disc also carries the original's `res/` files (less the DejaVu fonts) and `cities/`, which are part of Micropolis (GPLv3 with EA's additional terms), and the devkit's `takeme/` (row above) |
| Original tile art (`tiles.xpm`), cut into pages | built into `build/fz1boot/`, from `ref/micropolis-activity/images/tiles.xpm` | GPLv3 with EA's additional terms (part of Micropolis) | Converted at build time by `spike/fz1boot/tilepages.py` and 3it; the converted files are never committed | Test ISO only for now |
| M1 static city: map view, program, tile converter, PC render, reference map checksum | `platform/video/`, `platform/m1/`, `tools/m1/` | GPLv3 (new code, AI-assisted) | This repo | The M1 disc also carries the original's tile art (converted to 4-bit cels by `tools/m1/tiles4.py`, never committed), the 8 scenario files `res/snro.*` and `cities/*.cty`, all part of Micropolis (GPLv3 with EA's additional terms), and the devkit's `takeme/` (row above) |
| Preview disc: a running city | `platform/preview/`, `platform/video/spriteview.c`, `tools/m1/sprites4.py` | GPLv3 (new code, AI-assisted); `city.c` is part of a modified Micropolis, with EA's additional terms | This repo | Test ISO only, never a release disc. It also carries the original's tile art, its sprite pictures (`images/obj*.xpm`, converted to 4-bit cels by `tools/m1/sprites4.py`, never committed), the messages `res/stri.301` and six `cities/*.cty`, all part of Micropolis (GPLv3 with EA's additional terms), and the devkit's `takeme/` (row above) |
| The simulation's platform side and the PC script runner | `platform/game/`, `platform/runner/` | GPLv3 (new code, AI-assisted); part of a modified Micropolis, with EA's additional terms | This repo | `platform/game/` will ship. The runner is a test tool, never on a release disc. It reads the original's `res/` and `cities/`, all part of Micropolis (GPLv3 with EA's additional terms) |
| The game's disc, its controls, cursor, chalk, HUD and tools' screen, its title and Start screens, its zoomed-out view, its city map and its overlays | `platform/play/`, `platform/input/`, `platform/video/cursorview.c`, `platform/video/chalk.c`, `platform/video/chalkview.c`, `platform/video/bars.c`, `platform/video/hud.c`, `platform/video/text.c`, `platform/video/toolview.c`, `platform/video/startview.c`, `platform/video/zoomview.c`, `platform/video/citymap.c`, `platform/video/overlay.c`, `tools/m1/small.py`, `tools/m1/mini.py`, `tools/m1/overlays.py`, `tools/ui/mapside.py`, `tools/ui/hudfont.py`, `tools/ui/toolart.py`, `tools/ui/startart.py` | GPLv3 (new code, AI-assisted); part of a modified Micropolis, with EA's additional terms | This repo | It becomes the release disc. It carries the original's tile art and sprite pictures, at full size and smaller, and its tool icons (`images/ic*.xpm`), without their dotted greys (made at build time by `tools/m1/tiles4.py`, `sprites4.py`, `small.py`, `mini.py` and `tools/ui/toolart.py`, never committed), its `res/`, all 24 `cities/*.cty`, the key for a scenario won (`images/key2city.xpm`), and the logo of the original's start window (`images/background-micropolis.xpm`), all part of Micropolis (GPLv3 with EA's additional terms), and the devkit's `takeme/` (row above) |
| M1b HUD blend test | `spike/hudblend/` | GPLv3 (new code, AI-assisted) | This repo | Test ISO only, never a release disc. It also carries the original's tile art and `kamakura.cty`, part of Micropolis (GPLv3 with EA's additional terms), and the devkit's `takeme/` (row above) |
| M1b interface mockups: renderer, bitmap font, slideshow disc | `tools/ui/`, `platform/uimock/` | GPLv3 (new code and a new font drawn for this port, AI-assisted) | This repo | No. The mockup disc is for review only. Its pictures show the original's tiles, icons, strings, cities and Micropolis logo (`images/background-micropolis.xpm`), part of Micropolis (GPLv3 with EA's additional terms), and it carries the devkit's `takeme/` (row above). The game may use the font later |
| City compressor, its tests and the 3DO timing disc | `platform/save/`, `tools/savesize/` | GPLv3 (new code, AI-assisted) | This repo | The compressor will ship with M8. The timing disc is a test only: it carries four of the original's cities, part of Micropolis (GPLv3 with EA's additional terms), and the devkit's `takeme/` (row above) |
| Memory and palette probe | `spike/membudget/` | GPLv3 (new code, AI-assisted) | This repo | Test ISO only, never a release disc. It carries the devkit's `takeme/` (row above) |
| Time-slicing prototype | `spike/timeslice/` | GPLv3 (new code, AI-assisted) | This repo | Test ISOs only, never a release disc. They carry what the FZ-1 speed test's disc does, and the M1 tiles (rows above) |
| README pictures | `docs/images/` | GPLv3 with EA's additional terms: they show the original's tiles, icons, city and logo | Four pictures from `tools/ui/mockups.py` (row above) | No |
| Build container | `container/` | GPLv3 (new code, AI-assisted) | This repo; base image `debian:bookworm-20251208`, packages from snapshot.debian.org `20251208T000000Z` | No |
