# tools/ci: what CI runs

`.github/workflows/ci.yml` runs on every pull request and every push to
`main`, on GitHub-hosted runners, in the pinned image (built from
`container/Dockerfile`, cached between runs). It uses no secrets: the
emulator boots with Opera's built-in open boot ROM, and a 3DO BIOS is
never uploaded anywhere.

| Job | Runs | Fails when |
|---|---|---|
| Tier 1 | `ref/build/crosscheck.sh` | gcc/clang at -O0/-O2, or a repeated run, give different traces |
| Tier 1 | `tools/fmap/fmap.py check` | `docs/FUNCTION_MAP.md` is out of date, or a function breaks a rule of the map (for example, a core function that calls display code) |
| Tier 1 | `tools/fmap/plant.sh` | the function map check passes a planted mistake, or fails it for the wrong reason |
| Tier 1 | `tools/fmap/floats.py` | a ported function uses floating point and isn't in `docs/FLOATS.md`, or the reverse, or one calls the C math library |
| Tier 1 | `tools/fmap/plant-floats.sh` | the float inventory check passes a planted mistake, or fails it for the wrong reason |
| Tier 1 | `tools/fmap/manifest.py` | a global, or a field of a sprite or view, isn't on exactly one line of `tests/STATE_MANIFEST`, has the wrong size there, or is left out with no reason; or a worked example of the hash is wrong; or `ref/patches/headless/statelist.h` isn't what the manifest gives |
| Tier 1 | `tools/fmap/plant-manifest.sh` | the state manifest check passes a planted mistake, or fails it for the wrong reason |
| Tier 1 | `tests/harness/dialogs.py` | the reference's budget, scenario end or auto-goto doesn't follow `docs/STUB_SPEC.md`, or differs between the builds |
| Tier 1 | `tests/harness/plant.sh` | the dump tool, run on the reference against a build with one planted change, does not report that change's first frame and values |
| Tier 1 | `tests/harness/golden.sh verify` | `tests/golden` is not exactly the results of `refsim` built from the tag in `tests/golden/REFERENCE`, for today's scripts, apart from those in `tests/scripts/PENDING`. It warns, without failing, when they wait for one, or when today's reference gives different results |
| 3DO builds | `tools/ci/isos.sh` | a disc fails to build, two clean builds differ, or a disc's sha256 isn't the one in `iso-sha256.txt` |
| Tier 2 | `make -C tools/emu speedcheck` | the 3DO build of the reference sim, in Opera, differs from the PC reference (Scenarios 1-8) |
| Tier 2 | `make -C tools/emu scriptcheck` | a test script run on the 3DO test-mode disc in Opera gives a result file different from the PC reference's, or the crash display misreports its two planted failures |
| Tier 2 | `make -C platform/m1 fbcheck` | the M1 map view, in Opera, differs from `tools/m1/render.py` at any of its 5 check positions |
| Tier 2 | `make -C platform/uimock check` | an original string does not fit its screen in the interface mockups, or a mockup shown on the 3DO, in Opera, differs from the PC picture |
| Tier 2 | `make -C spike/hudblend check` | the HUD drawn by the cel engine over the map, solid or see-through, in Opera, differs from the PC picture |

Each check runs the same way locally, through `container/run.sh`.

`.github/workflows/long.yml` runs `tests/scripts/long`, 50 game years
each, on the 3DO test disc: every Monday, and by hand for a milestone's PR.
It has 13 parts of four scripts (`make -C tools/emu longcheck`).

`.github/workflows/golden.yml` is run by hand from `main`, with a
reference tag and a reason. It is the only writer of `tests/golden`
(`tests/golden/CHANGELOG.md`); it pushes a `golden/<tag>` branch for a
pull request.

`iso-sha256.txt` holds the bytes of the discs tested on the FZ-1. A PR
that changes a disc on purpose updates the file and says why.

To come, as M0c and later milestones add them: the function-level
comparison and the port's script suite (Tier 1), and the strict C89
build of `core/`.
