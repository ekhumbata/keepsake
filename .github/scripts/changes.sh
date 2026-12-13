#!/usr/bin/env bash
# Decides whether a CI run needs the firmware build, unit tests and fuzzers, or whether the change
# is docs-only (#185). Writes code=true|false to $GITHUB_OUTPUT. Any doubt (unknown event, a git
# error, an empty diff) means code=true: this only ever skips work when it's sure.
#
# Docs-only means every changed file is one of: docs/**, tools/print/** (the printed guide),
# any *.md, LICENSE. Nothing under those is compiled, embedded or read by a test.
#
# Needs a checkout with fetch-depth: 2 (a PR's merge commit plus its base parent).
# Env: EVENT (github.event_name), BEFORE (github.event.before, for push).
set -uo pipefail

out=${GITHUB_OUTPUT:-/dev/stdout}
summary=${GITHUB_STEP_SUMMARY:-/dev/null}

decide() {
  echo "code=$1" >> "$out"
  echo "$2"
  echo "$2" >> "$summary"
  exit 0
}

case "${EVENT:-}" in
  pull_request)
    # The PR's merge commit against its first parent, the base branch it was merged onto.
    files=$(git diff --name-only HEAD^1 HEAD) || decide true "Couldn't diff the PR; running everything."
    ;;
  push)
    if [ -z "${BEFORE:-}" ] || [ "${BEFORE}" = "0000000000000000000000000000000000000000" ]; then
      decide true "New branch push; running everything."
    fi
    git fetch --quiet --depth=1 origin "$BEFORE" || decide true "Couldn't fetch $BEFORE; running everything."
    files=$(git diff --name-only "$BEFORE" HEAD) || decide true "Couldn't diff the push; running everything."
    ;;
  *)
    decide true "Event ${EVENT:-unknown}: running everything."
    ;;
esac

[ -n "$files" ] || decide true "No changed files found; running everything."

while IFS= read -r f; do
  case "$f" in
    docs/*|tools/print/*|*.md|LICENSE) ;;
    *) decide true "Code change ($f): running the full CI." ;;
  esac
done <<< "$files"

decide false "Docs-only change ($(wc -l <<< "$files") files under docs/, tools/print/ or *.md): firmware build, unit tests and fuzzing skipped."
