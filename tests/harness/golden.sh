#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Golden traces (docs/PORT_PLAN.md, "Governance of protected paths"):
# the result file of every tests/scripts/**/*.mps, made by refsim built
# from a tagged reference commit. Runs on the host; builds and runs go
# through container/run.sh.
#
#   sh tests/harness/golden.sh verify
#       Tier 1, every PR. Rebuilds refsim from the tag tests/golden/
#       REFERENCE names and checks that tests/golden holds exactly its
#       results for today's scripts. Warns (does not fail) when today's
#       reference gives different results: the goldens need a new tag.
#
#   sh tests/harness/golden.sh generate <tag> <reason>
#       CI only (.github/workflows/golden.yml). Writes tests/golden from
#       the tag and adds a tests/golden/CHANGELOG.md entry.
#
# A new or changed script has no golden trace until CI makes one from
# main, so its PR lists it in tests/scripts/PENDING, one <group>/<name> a
# line. verify leaves out only those, and platform/runner compares the
# port with the reference itself on them. generate covers every script
# and removes the list.
#
# Only gcc -O0 makes goldens. crosscheck.sh shows the other builds agree.
set -e
cd "$(dirname "$0")/../.."
G=tests/golden
W=build/golden

say() { echo "golden: $*"; }
die() { echo "golden: $*" >&2; exit 1; }
warn() {
  if [ "$GITHUB_ACTIONS" = true ]; then echo "::warning::golden: $*"; fi
  echo "golden: WARNING: $*"
}

P=tests/scripts/PENDING
scripts() { find tests/scripts -name '*.mps' | LC_ALL=C sort; }
pending() { [ ! -f "$P" ] || grep -v '^#' "$P" | grep . || true; }
# From a list of ./<group>/<name>.result, those that aren't pending.
settled() {
  pending | sed 's#.*#./&.result#' > "$W/pending"
  LC_ALL=C grep -Fxv -f "$W/pending" || true
}

# Script names are unique across groups: a result file names its script
# only by name (docs/SCRIPT_FORMAT.md, section 2).
check_names() {
  dups=$(scripts | sed 's#.*/##' | LC_ALL=C sort | uniq -d)
  [ -z "$dups" ] || die "duplicate script names: $dups"
}

# Extract the tag's tree and build its refsim at gcc -O0, in today's
# image. generate needs the tag's own image; verify only warns, so that
# the PR changing container/ can pass. Its order: merge it, then tag
# and regenerate (tests/golden/CHANGELOG.md).
build_tag() {
  tag=$1 mode=$2
  git rev-parse -q --verify "refs/tags/$tag" >/dev/null ||
    die "no tag $tag (CI checks out with tags: fetch-depth 0)"
  if ! git diff --quiet "$tag" HEAD -- container; then
    [ "$mode" = verify ] ||
      die "container/ changed since $tag: tag a commit with today's image"
    warn "container/ changed since $tag: checked in today's image; tag and regenerate after merge"
  fi
  rm -rf "$W/src"
  mkdir -p "$W/src"
  git archive "$tag" | tar -x -C "$W/src"
  container/run.sh make -s -C "$W/src/ref/build" CC=gcc OPT=-O0 >/dev/null
}

# run <refsim tree root> <out dir> <all|settled>: one result file per
# script, or per script that isn't pending (the tag's reference may not know
# what a new script uses), in
# out/<group>/<name>.result, from that tree's refsim, upstream copy and
# headless.tcl. refsim runs from the tree's root with -H spelled
# ref/micropolis-activity, as crosscheck.sh runs it: UIStartMicropolis
# is called with that path, and the call log hashes it.
run() {
  t=$1 out=$2
  : > "$W/skip"
  [ "$3" = all ] || pending | sed 's#.*#/work/tests/scripts/&.mps#' > "$W/skip"
  rm -rf "$out"
  mkdir -p "$out"
  (cd tests/scripts && find . -type d) | (cd "$out" && xargs mkdir -p)
  # As many at once as there are processors. Each writes its own file.
  container/run.sh sh -c 'cd "$1" && find /work/tests/scripts -name "*.mps" |
    { LC_ALL=C grep -Fxv -f "/work/$3" || true; } |
    xargs -P "$(nproc)" -I{} sh -c '\''r=${2#/work/tests/scripts/}
      build/ref-gcc-O0/refsim -H ref/micropolis-activity \
        -T ref/patches/headless/headless.tcl -r "$2" \
        > "/work/$1/${r%.mps}.result"'\'' one "$2" {}' run "$t" "$out" "$W/skip"
}

field() { sed -n "s/^$1 //p" "$G/REFERENCE"; }

# The checksum format a result directory's files declare (empty if none).
format_of() {
  f=$(find "$1" -name '*.result' | LC_ALL=C sort | head -1)
  [ -z "$f" ] || sed -n 's/^# checksum-format //p' "$f"
}

case "$1" in
verify)
  check_names
  if [ ! -f "$G/REFERENCE" ]; then
    n=$(find "$G" -name '*.result' 2>/dev/null | wc -l)
    [ "$n" = 0 ] || die "$n result files but no $G/REFERENCE"
    say "no golden traces yet"
    exit 0
  fi
  tag=$(field tag)
  echo "$tag" | LC_ALL=C grep -Eq '^ref-[0-9]+$' ||
    die "REFERENCE names tag '$tag', not ref-<n>"
  [ "$(git rev-parse "$tag^{commit}")" = "$(field commit)" ] ||
    die "tag $tag no longer points at $(field commit)"
  build_tag "$tag" verify
  run "$W/src" "$W/tag" settled
  for n in $(pending); do
    [ -f "tests/scripts/$n.mps" ] || die "$P names $n, which is not a script"
  done
  # Exactly the same files, with the same bytes.
  (cd "$G" && find . -name '*.result' | LC_ALL=C sort) | settled > "$W/have"
  (cd "$W/tag" && find . -name '*.result' | LC_ALL=C sort) | settled > "$W/want"
  cmp -s "$W/have" "$W/want" ||
    { diff "$W/have" "$W/want" | sed 's/^</  extra golden:/;s/^>/  missing golden:/' | grep golden;
      die "tests/golden and tests/scripts do not match: regenerate"; }
  fail=0
  for f in $(cat "$W/want"); do
    if ! cmp -s "$G/$f" "$W/tag/$f"; then
      echo "  ${f#./}: differs from $tag's result"; fail=1
    fi
  done
  [ $fail = 0 ] || die "golden traces are not $tag's results"
  fmt=$(format_of "$W/tag")
  [ -z "$fmt" ] || [ "$fmt" = "$(field checksum-format)" ] ||
    die "REFERENCE says checksum-format $(field checksum-format), results say $fmt"
  say "$(wc -l < "$W/want") golden traces are exactly $tag's results"
  n=$(pending | wc -l)
  [ "$n" = 0 ] ||
    warn "$n scripts in $P have no golden trace yet: tag and regenerate after merge"
  # Today's reference: a difference is expected after a reference PR that
  # changes behaviour, until the goldens are regenerated from a new tag.
  container/run.sh make -s -C ref/build CC=gcc OPT=-O0 >/dev/null
  run . "$W/head" settled
  for f in $(cat "$W/want"); do
    cmp -s "$W/tag/$f" "$W/head/$f" ||
      warn "${f#./}: today's reference differs from $tag; regenerate from a new tag after merge"
  done
  ;;
generate)
  [ "$GITHUB_ACTIONS" = true ] ||
    die "goldens are generated only in CI (.github/workflows/golden.yml)"
  tag=$2 reason=$3
  echo "$tag" | LC_ALL=C grep -Eq '^ref-[0-9]+$' || die "tag must be ref-<n>, got '$tag'"
  [ "$(printf '%s' "$reason" | wc -l)" = 0 ] &&
    printf '%s\n' "$reason" | LC_ALL=C grep -Eqx '^[ -~]{10,200}$' ||
    die "reason must be one line of 10-200 printable characters"
  git merge-base --is-ancestor "$tag" HEAD || die "$tag is not on this branch"
  check_names
  build_tag "$tag" generate
  run "$W/src" "$W/tag" all
  find "$G" -name '*.result' -delete 2>/dev/null || true
  (cd "$W/tag" && find . -name '*.result') | while read -r f; do
    mkdir -p "$G/$(dirname "$f")"
    cp "$W/tag/$f" "$G/$f"
  done
  find "$G" -type d -empty -delete
  rm -f "$P"
  fmt=$(format_of "$G")
  [ -n "$fmt" ] || die "no scripts, so no goldens to write"
  commit=$(git rev-parse "$tag^{commit}")
  url="$GITHUB_SERVER_URL/$GITHUB_REPOSITORY/actions/runs/$GITHUB_RUN_ID"
  { echo "tag $tag"
    echo "commit $commit"
    echo "checksum-format $fmt"; } > "$G/REFERENCE"
  n=$(find "$G" -name '*.result' | wc -l)
  { echo
    echo "## $(date -u +%Y-%m-%d) $tag"
    echo
    echo "- Commit: \`$commit\`"
    echo "- Checksum format: $fmt"
    echo "- Scripts: $n"
    echo "- Run: $url"
    echo "- Reason: $reason"; } >> "$G/CHANGELOG.md"
  say "wrote $n golden traces from $tag"
  ;;
*)
  die "usage: golden.sh verify | generate <tag> <reason>"
  ;;
esac
