# Micropolis 3DO port

This repo ports the GPL Micropolis (original SimCity) simulation to the 3DO. `docs/PORT_PLAN.md` is the master plan, with the milestones, gates and rules. Read it before starting any work.

## The one rule

Accuracy means matching the original exactly, bugs included. Never change simulation behaviour without the function-level comparison and the trace suite proving that the change is intended.

## Layout

- `ref/micropolis-activity/` holds the original source, pinned to the reference commit. It is never edited.
- `ref/patches/` holds the reviewed patch layer for the headless reference: interface stubs, the trace hook, seed injection and shared math functions. It's a protected path.
- All builds run in the pinned container image, tagged with the reference and devkit commits: gcc, clang, 32-bit libraries, and the 3do-devkit's native Linux Norcroft ARM C 4.91 (build 130). Never build with tools from outside it.
- `ref/build/` builds the reference. Use pinned gcc with `-m32 -msse2 -mfpmath=sse -std=gnu89 -fwrapv -fno-strict-aliasing -ffp-contract=off -O0`, and cross-check with clang and at `-O2`. The reference is built as `gnu89` because the pinned source uses `//` comments; `core/` stays strict `-std=c89 -pedantic`.
- `core/` holds the ported sim core, in C89. It's built for both PC and 3DO.
- `platform/` holds the 3DO layer: video, input (controller and mouse), audio, storage, and the test-mode checksum display.
- `tests/` holds the function-level harness, the scripts, the golden traces, `STATE_MANIFEST` and the trace diff/dump tool.
- `docs/` holds `PORT_PLAN.md`, `FUNCTION_MAP.md`, `TIMEBASE.md`, `STUB_SPEC.md`, `BUG_REGISTER.md` and `LICENSES.md`.

Adjust these paths to the actual repo, but keep the core/platform split and the protected paths.

## Porting rules for `core/`

1. Translate line for line from `ref/micropolis-activity/src/sim/`. Keep the original function names, globals, loop order and integer math.
2. Put `/* from <file>.c: <Function> */` above every ported function.
3. Do no cleanup or refactoring, and don't "fix" odd code. If something looks like a bug, add it to `docs/BUG_REGISTER.md` and leave it as it is.
4. Every UI call in the original becomes a call to a stub in `core/platform_api.h`, and every stub call is logged in the trace. Never delete one.
5. If an expression has more than one random-number call or other side-effecting call, split it into separate statements. Order them as the reference build actually runs them, and check that order with the harness.
6. Classify code by function, using `docs/FUNCTION_MAP.md`, not by file. Functions marked split get a seam in the platform API. Settings the original kept in Tcl variables become explicit setters.
7. Copy no logic from MicropolisCore or micropolisJS. They are reading aids only.
8. Never use C library `rand()`, and never read the wall clock in `core/`.
9. The core must have no 3DO or OS includes.
10. Behaviour-changing fixes or options only arrive in a dedicated PR, off by default. That PR must show the traces are unchanged with the option off.

## C89 and portability (applies to every file)

- Write strict C89, checked with `-std=c89 -pedantic` on PC. That means no `//` comments, no mixed declarations and code, no `long long`, no `inline` and no `stdint.h`.
- Use the negative-array typedef trick for static asserts of 16-bit `short` and 32-bit `int` and `long`.
- Make every `char` used as a number explicitly `signed char` or `unsigned char`. ARM `char` is unsigned.
- Byte order: the 3DO is big-endian. Saved files and the checksum use the canonical big-endian form written field by field. Never use raw `memcpy` of structs, and never put bitfields in saved or hashed data.
- Signed arithmetic must wrap exactly as the `-fwrapv` reference does.
- Floats: pin intermediate precision with explicit casts and temporaries. Transcendental math goes through the shared implementation, never the platform's math library.
- Frames come from a fixed counter, as defined in `docs/TIMEBASE.md`.

## Git workflow (required)

- Never commit to `main`. Every change goes on its own branch, in its own git worktree, and reaches `main` only through a pull request.
- Name each branch after its milestone or purpose: `m2/zones`, `m4/zoom-view`, `fix/m3-anim-cadence`, `stretch/tileset`. Keep each branch to one coverage-checklist group or one feature.
- Make a worktree per branch: `git worktree add ../micropolis-<branch-slug> -b <branch>`. Never switch branches inside an existing worktree to start new work. Remove the worktree after the PR merges.
- **Protected paths:** `ref/` (including `ref/patches/`), `tests/golden/`, `tests/scripts/`, `tests/STATE_MANIFEST`, the test harness, `platform/runner/` (the port's script checks), `docs/STUB_SPEC.md`, `docs/PORT_PLAN.md`, `CLAUDE.md` and `.claude/agents/`.
  - Don't touch these in a normal PR.
  - If one needs changing, open a separate "reference PR" that explains why. The owner must approve it.
- Never regenerate golden traces yourself. CI regenerates them from a tagged reference build, and every regeneration is logged in `tests/golden/CHANGELOG.md`.
- Before opening a PR, these must pass:
  - both builds,
  - the function-level comparison,
  - the full script suite on PC (Tier 1),
  - the emulator suite (Tier 2), once it exists.
- If the PR touches `core/`, update `docs/FUNCTION_MAP.md` and `docs/BUG_REGISTER.md`.
- Leave a milestone PR open until the Tier 3 FZ-1 result and the owner's hardware checklist are recorded in it.
- Never force-push to `main`, and never bypass required checks.

## Roles

- **Implementer: Claude Opus.** Run the main Claude Code session on Opus.
- **Adversarial reviewer: Claude Sonnet.** The `pr-reviewer` subagent runs on Sonnet and never edits code. Always run it from the definition on `main`, not from your branch's copy (`git show main:.claude/agents/pr-reviewer.md`). Once CI runs the reviewer, use that instead.
- After opening or updating a PR, run `pr-reviewer` on it. Paste its report into the PR unedited.
- Fix every high finding. For each medium or low finding, either fix it or reply in the PR with a written reason. Never dismiss a finding silently. Don't give the reviewer your own explanation of the change. It reads the code and the earlier PR comments itself.
- After 3 review rounds with blocking findings still open, stop and hand the PR to the owner.
- Don't merge. The owner merges.

## Testing

- **Tier 1, PC, every PR:** run the function-level comparison and the full script suite against golden traces.
- **Tier 2, emulator headless, every PR:** run the suite on the 3DO build in the Opera core, all but the 50-year scripts (`tests/scripts/long`). Those run weekly and at every milestone (`.github/workflows/long.yml`).
- **Tier 3, FZ-1, every milestone:** run the reduced suite in the test-mode build, which shows one checksum per script. Test mode never writes to NVRAM.
- Test-mode and debug builds must show asserts and crashes on screen, giving the script, frame and failing check.
- Any mismatch is a stop. Use the dump tool to find the first differing value and frame, then compare against the reference source.
- Saves must round-trip their fields losslessly. The save, load and continue scripts must match the reference running the same steps.

## Drawing

- Frame time is precious. Every change under `platform/` that draws follows `docs/DRAWING.md`, and its PR gives the measured cost.

## Licensing

- The game ships as "Micropolis". Never use the SimCity name, logo or Maxis branding.
- Everything is GPLv3, with EA's additional terms. Keep license headers, and keep asset conversion scripts and build scripts in the repo.
- Never commit 3DO SDK or Portfolio OS files into `core/` or `platform/`.
- Record every new asset or third-party component in `docs/LICENSES.md`.

## Toolchain

- 3DO: trapexit's 3do-devkit (Norcroft ARM C 4.91, native Linux build 130; Portfolio 2.5). `make` produces the ISO.
- Test daily in the Opera libretro core. Test on the FZ-1 through the ODE at least once per milestone. The emulator is not authoritative for timing or load times.
