# Golden trace changelog

Golden traces are the reference's result files for `tests/scripts`
(`docs/SCRIPT_FORMAT.md`, section 5). Only CI writes them, with the
`golden` workflow, from a tagged reference commit (`ref-<n>` on `main`).
That workflow appends an entry here and pushes a `golden/<tag>` branch;
its pull request goes to the owner (`tests/golden/` is a protected path).

`tests/golden/REFERENCE` names the tag, its commit and the checksum
format. Tier 1 rebuilds `refsim` from that tag on every PR and fails if
any file here is not exactly its result (`tests/harness/golden.sh
verify`).

To regenerate:

1. The owner tags a `main` commit: `git tag -a ref-<n> -m "<why>"` and
   pushes the tag.
2. The owner runs the `golden` workflow (Actions, "Run workflow") with
   the tag and a one-line reason.
3. Open the pull request from the `golden/<tag>` branch it pushes.

A change to `container/` needs a new tag, since the goldens are built in
the tag's image. Until then Tier 1 warns, and still checks the goldens
with the tag built in today's image, so the container PR can pass. Its
order: merge it, tag a `main` commit that has it, and regenerate.

## 2026-12-11 ref-1

- Commit: `0d9ce1debcb695a02bbe7aea8969ba4bc5ea7072`
- Checksum format: 0
- Scripts: 3
- Run: https://github.com/benthepoet/micropolis-3do/actions/runs/48887348792
- Reason: First golden traces: the three M0c smoke scripts from the reference after PR #25

## 2026-12-12 ref-2

- Commit: `acc9b947b16f06b2729be4ce32a4e55cad3ac9f6`
- Checksum format: 0
- Scripts: 3
- Run: https://github.com/benthepoet/micropolis-3do/actions/runs/49022321386
- Reason: The reference mirrors UINewGame and MonsterSpeed (PR #29): UINewGame's calls change the call log, which every hash covers

## 2026-12-12 ref-3

- Commit: `32fed09176b3abcf69b0f1ff3f3180cdc586660b`
- Checksum format: 1
- Scripts: 3
- Run: https://github.com/benthepoet/micropolis-3do/actions/runs/49031247075
- Reason: The reference writes checksum format 1, as tests/STATE_MANIFEST defines it (PR #33)

## 2026-12-12 ref-4

- Commit: `c1517e74f6e894887e5ec8ce1047bf5a18997bb1`
- Checksum format: 1
- Scripts: 3
- Run: https://github.com/benthepoet/micropolis-3do/actions/runs/49038190354
- Reason: Auto-goto now updates the maps, as the original does; smoke-city runs with it on (PR #36)

## 2026-12-22 ref-5

- Commit: `f5f56e40e6ed236cbfe404d92df7f88269521be0`
- Checksum format: 1
- Scripts: 79
- Run: https://github.com/benthepoet/micropolis-3do/actions/runs/51157986765
- Reason: M2 script suite: first goldens for 52 long and 24 short scripts (PR #95)
