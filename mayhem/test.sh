#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# RUN upstream's own Catch2 unit tests for the fuzzed modules (built by mayhem/build.sh with normal
# flags into mayhem/out/tests/). Counts come from each suite's Catch2 summary line, so a neutered binary
# (no output) counts as a failure. Suites run in a scratch cwd: the tar test unpacks into its cwd.
TESTS_DIR="$SRC/mayhem/out/tests"
SUITES="cellular-cmux cellular-response unittest_ATStream pdu utf8 ucs2 tar json11"
passed=0; failed=0
work=$(mktemp -d "${TMPDIR:-/tmp}/muditaos-tests.XXXXXX")
for s in $SUITES; do
  bin="$TESTS_DIR/$s"
  if [ ! -x "$bin" ]; then echo "test.sh: missing $bin (build.sh did not build it)" >&2; failed=$((failed+1)); continue; fi
  mkdir -p "$work/$s"
  out=$(cd "$work/$s" && "$bin" 2>&1); rc=$?
  line=$(printf '%s\n' "$out" | grep -E '^(All tests passed|test cases:)' | tail -1)
  if [[ "$line" =~ ^All\ tests\ passed\ \(([0-9]+)\ assertions?\ in\ ([0-9]+)\ test\ cases?\) ]] && [ $rc -eq 0 ] && [ "${BASH_REMATCH[1]}" -gt 0 ]; then
    p=${BASH_REMATCH[2]}; f=0
  elif [[ "$line" =~ test\ cases:\ +([0-9]+)\ \|\ +([0-9]+)\ passed\ \|\ +([0-9]+)\ failed ]]; then
    p=${BASH_REMATCH[2]}; f=${BASH_REMATCH[3]}; [ "$f" -gt 0 ] || f=1
  else
    p=0; f=1
  fi
  echo "suite $s: passed=$p failed=$f (rc=$rc) :: $line"
  [ "$f" -eq 0 ] || printf '%s\n' "$out" | tail -30
  passed=$((passed+p)); failed=$((failed+f))
done
rm -rf "$work"
emit_ctrf "catch2" "$passed" "$failed" 0
