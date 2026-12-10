# Licenses

Every component in the repo, its license and where it came from. M0b
completes this file: it adds the full list of obligations from EA's
additional terms, fonts, art, audio and devkit parts.

| Component | Path | License | Source | Ships on the 3DO disc |
| --- | --- | --- | --- | --- |
| Micropolis (micropolis-activity) | `ref/micropolis-activity/` | GPLv3 with EA's additional terms under GPL section 7 (`README` lines 53 onward: no SimCity trademark, keep the notice and terms, liability indemnity) | https://github.com/SimHacker/micropolis at `71419f5` | As source (GPL); the port in `core/` is derived from it |
| Tcl 6.4 (bundled with Micropolis) | `ref/micropolis-activity/src/tcl/` | UC Berkeley permissive notice (copyright 1987-1992 Regents of the University of California) | Same | No. Reference build only |
| Tk (bundled with Micropolis) | `ref/micropolis-activity/src/tk/` | UC Berkeley permissive notice | Same | No. Headers only, for the reference build |
| TclX (bundled with Micropolis) | `ref/micropolis-activity/src/tclx/` | Permissive notice (copyright 1992 Karl Lehenbauer and Mark Diekhans) | Same | No. Headers only, for the reference build |
| Headless reference layer | `ref/patches/`, `ref/build/` | GPLv3 (new code, AI-assisted) | This repo | No |
| 3do-devkit (Norcroft ARM C 4.91 SDT 2.51, Portfolio 2.5 headers and libraries, trapexit's tools) | container image only, `/opt/3do-devkit` | Mixed: ARM SDT and the 3DO SDK are proprietary; trapexit's components carry their own licenses (devkit README) | https://github.com/trapexit/3do-devkit at `e997dc3` | Linked Portfolio libraries, and from M0a the devkit's `takeme/` disc base (Portfolio OS binaries, the patched Game Guru `boot_code`, `signatures`; devkit README, "Boot code provenance") on the test ISOs. Every 3DO disc needs these to boot. Get legal advice before release (PORT_PLAN, Licensing). Never committed to this repo |
| Soft-float library | `platform/softfp/` | GPLv3 for our code, AI-assisted. `softfp.c` is a derivative work of John R. Hauser's Berkeley SoftFloat (it follows Release 2; the same algorithms are in Release 3e). The Release 2c notice is kept in the `softfp.c` header, and both the 2c notice and the 3e BSD-3 licence are in `platform/softfp/SOFTFLOAT-NOTICES`. **Open for legal review:** Release 2's indemnity clause and GPLv3 compatibility | This repo; notices from http://www.jhauser.us/arithmetic/SoftFloat-2c.zip and https://github.com/ucb-bar/berkeley-softfloat-3 | Yes, linked into the 3DO build |
| Norcroft spike shims | `spike/norcroft/` | GPLv3 (new code, AI-assisted) | This repo | No |
| ARMulator reference rig: POSIX headers and freestanding C runtime | `spike/armrefsim/` | GPLv3 (new code, AI-assisted) | This repo | No. Test rig only |
| X11 and Xpm headers | container image only, `/usr/include/X11` (Debian libx11-dev, libxpm-dev) | MIT/X11-style permissive notices | Debian bookworm packages, pinned by the snapshot date above | No. Read at build time by the gcc reference and `spike/armrefsim`; never committed |
| GUI pace probe, run script and rate script | `spike/guipace/` | GPLv3 (new code, AI-assisted) | This repo | Measurement only. It builds and runs the pinned original game (Micropolis with its bundled Tcl 6.x, Tk 3.x and TclX, under their upstream licenses) in the container; the built game is never committed or shipped |
| FZ-1 boot test program and tile-page script | `spike/fz1boot/` | GPLv3 (new code, AI-assisted) | This repo | Test ISO only, never a release disc |
| FZ-1 speed test: Portfolio runtime layer, timing wrappers, menu and results screen | `spike/fz1speed/` | GPLv3 (new code, AI-assisted) | This repo | Test ISO only, never a release disc. The disc also carries the original's `res/` files (less the DejaVu fonts) and `cities/`, which are part of Micropolis (GPLv3 with EA's additional terms), and the devkit's `takeme/` (row above) |
| Original tile art (`tiles.xpm`), cut into pages | built into `build/fz1boot/`, from `ref/micropolis-activity/images/tiles.xpm` | GPLv3 with EA's additional terms (part of Micropolis) | Converted at build time by `spike/fz1boot/tilepages.py` and 3it; the converted files are never committed | Test ISO only for now |
| Build container | `container/` | GPLv3 (new code, AI-assisted) | This repo; base image `debian:bookworm-20251208`, packages from snapshot.debian.org `20251208T000000Z` | No |
