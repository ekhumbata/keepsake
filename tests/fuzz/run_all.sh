#!/usr/bin/env bash
# Runs every fuzz target in a fuzz build, several at once (one per CPU), each for a fixed time from
# its own corpus directory. A target that crashes leaves its input in <build>/findings/ and makes
# the script exit 1. Used by CI (.github/workflows/tests.yml, #185) and fine to run locally:
#
#   tests/fuzz/run_all.sh [build-dir]          # default build/fuzz
#
# Env: FUZZ_SECONDS (per target, default 60), FUZZ_JOBS (targets at once, default nproc),
#      FUZZ_MINIMIZE=1 (afterwards, shrink each corpus to the inputs that still add coverage).
set -uo pipefail

build=${1:-build/fuzz}
seconds=${FUZZ_SECONDS:-60}
jobs=${FUZZ_JOBS:-$(nproc)}
minimize=${FUZZ_MINIMIZE:-0}

mapfile -t targets < <(find "$build" -maxdepth 1 -type f -name 'fuzz_*' -perm -u+x | sort)
if [ ${#targets[@]} -eq 0 ]; then
  echo "No fuzz targets in $build (build with -DKEEPSAKE_FUZZ=ON first)." >&2
  exit 1
fi

mkdir -p "$build/findings" "$build/logs" "$build/corpus/fuzz_epub_book"
# Start the whole-book fuzzer from the generated test shelf (valid EPUB structure).
cp "$build"/fixtures/*.epub "$build/corpus/fuzz_epub_book/" 2>/dev/null || true

run_one() {
  local target=$1 name corpus log
  name=$(basename "$target")
  corpus="$build/corpus/$name"
  log="$build/logs/$name.log"
  mkdir -p "$corpus"
  if "$target" -max_total_time="$seconds" -max_len=4096 -print_final_stats=1 \
      -artifact_prefix="$build/findings/$name-" "$corpus" > "$log" 2>&1; then
    if [ "$minimize" = 1 ]; then
      rm -rf "$corpus.min" && mkdir -p "$corpus.min"
      if "$target" -merge=1 -max_len=4096 "$corpus.min" "$corpus" >> "$log" 2>&1; then
        rm -rf "$corpus" && mv "$corpus.min" "$corpus"
      else
        rm -rf "$corpus.min"
      fi
    fi
    echo ok > "$build/logs/$name.status"
  else
    echo fail > "$build/logs/$name.status"
  fi
}
export -f run_one
export build seconds minimize

echo "Fuzzing ${#targets[@]} targets for ${seconds} s each, ${jobs} at a time."
rm -f "$build"/logs/*.status
printf '%s\n' "${targets[@]}" | xargs -P "$jobs" -I{} bash -c 'run_one "$1"' _ {}

status=0
summary=${GITHUB_STEP_SUMMARY:-/dev/null}
{
  echo "### Fuzz: ${seconds} s per target"
  echo '| Target | Result | Runs | Corpus |'
  echo '|---|---|---:|---:|'
} >> "$summary"
for target in "${targets[@]}"; do
  name=$(basename "$target")
  log="$build/logs/$name.log"
  result=$(cat "$build/logs/$name.status" 2>/dev/null || echo fail)
  runs=$(sed -n 's/^stat::number_of_executed_units: *//p' "$log" | tail -1)
  files=$(find "$build/corpus/$name" -type f | wc -l)
  [ -n "${GITHUB_ACTIONS:-}" ] && echo "::group::$name ($result, ${runs:-?} runs, $files corpus files)"
  cat "$log"
  [ -n "${GITHUB_ACTIONS:-}" ] && echo "::endgroup::"
  if [ "$result" != ok ]; then
    status=1
    [ -n "${GITHUB_ACTIONS:-}" ] && echo "::error::$name failed; its crashing input is in the fuzz-findings artifact."
    echo "$name FAILED (log: $log)"
  fi
  echo "| \`$name\` | $([ "$result" = ok ] && echo ✅ || echo ❌) | ${runs:-?} | $files |" >> "$summary"
done
exit $status
