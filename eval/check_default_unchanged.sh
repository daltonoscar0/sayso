#!/bin/sh
# Prove that the default output has not moved by a single byte.
#
#   ./eval/check_default_unchanged.sh <ref>
#
# Builds the binary at <ref> (default: main) and the binary in the working tree,
# runs both over every input string the suites and slices exercise, in both
# directions and every flag combination that is not --domain, and compares the
# results byte for byte. Also compares --json, so the pipeline contract is
# covered and not only the text.
#
# Other front ends compile this source. A normaliser whose default output moves
# is a normaliser nobody can depend on, so this is the check that any new
# option has to pass, and it is a shell script rather than a C++ test because
# the thing being tested is a whole binary against a whole corpus: a handful of
# in-tree cases cannot say what thirty thousand do. sales_tests.cpp carries the
# part that fits in a test -- the speaking direction, and the registry property
# that no sales grammar is reachable under Domain::General.
set -e

REF=${1:-main}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

# Every double-quoted literal in the C++ suites, and every column of every TSV
# under tests/ and eval/. Over-collecting is free: a literal that is not an
# input still has to come out of the binary unchanged.
inputs() {
  for file in "$ROOT"/*_tests.cpp "$ROOT"/eval/*.cpp; do
    [ -f "$file" ] || continue
    grep -o '"\([^"\\]\|\\.\)*"' "$file" | sed 's/^"//; s/"$//'
  done
  for file in "$ROOT"/tests/data/*.tsv "$ROOT"/eval/data/*.tsv; do
    [ -f "$file" ] || continue
    grep -v '^#' "$file" | tr '\t' '\n'
  done
}
inputs | sed 's/^[[:space:]]*//; s/[[:space:]]*$//' | grep -v '^$' | \
  awk '!seen[$0]++' > "$WORK/inputs.txt"
echo "$(wc -l < "$WORK/inputs.txt") input strings"

# One binary per side. The <ref> build happens in a throwaway worktree so the
# working tree is never touched.
git -C "$ROOT" worktree add --detach "$WORK/ref" "$REF" >/dev/null 2>&1
make -C "$WORK/ref" sayso >/dev/null
make -C "$ROOT" sayso >/dev/null

sweep() {
  binary=$1 out=$2
  mkdir -p "$out"
  for dir in tts itn; do
    for style in plain phone; do
      for order in canonical preserve; do
        "$binary" normalize --direction $dir --style $style --date-order $order \
          < "$WORK/inputs.txt" > "$out/$dir-$style-$order.txt"
      done
    done
    "$binary" normalize --direction $dir --json < "$WORK/inputs.txt" \
      > "$out/$dir-json.txt"
  done
}
sweep "$WORK/ref/sayso" "$WORK/before"
sweep "$ROOT/sayso" "$WORK/after"

status=0
for file in "$WORK"/before/*; do
  name=$(basename "$file")
  if cmp -s "$file" "$WORK/after/$name"; then
    echo "identical  $name"
  else
    echo "DIFFERS    $name"
    diff "$file" "$WORK/after/$name" | head -20
    status=1
  fi
done

git -C "$ROOT" worktree remove --force "$WORK/ref" >/dev/null 2>&1 || true
[ $status -eq 0 ] && echo "\ndefault output is byte-identical to $REF"
exit $status
