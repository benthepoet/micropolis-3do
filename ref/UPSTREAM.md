# Reference source

`ref/micropolis-activity/` is an unmodified copy of the `micropolis-activity/`
directory from the upstream Micropolis repository, pinned to one commit.
Never edit it. Headless-build changes live in `ref/patches/` and are applied
at build time.

| Field | Value |
| --- | --- |
| Upstream repository | https://github.com/SimHacker/micropolis |
| Directory | `micropolis-activity/` |
| Pinned commit | `71419f5d9ad52c26c6fcc568fea954e36824e881` (2009-02-28, the last commit touching that directory) |
| Extracted with | `git archive 71419f5d micropolis-activity \| tar -x` |
| Integrity | `ref/micropolis-activity.sha256` (`cd ref/micropolis-activity && sha256sum -c ../micropolis-activity.sha256`) |
| License | GPLv3 with EA's additional terms (`ref/micropolis-activity/COPYING`) |

The upstream Linux build uses `-DIS_LINUX -DNO_AIRCRASH` (`src/sim/makefile`).
The headless reference must use the same behaviour-affecting defines.
