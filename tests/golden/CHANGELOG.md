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
