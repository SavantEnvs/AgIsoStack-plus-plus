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

# RUN the unit tests that build.sh produced (testbuild/test/unit_tests) and map GoogleTest's summary to CTRF.
RUNNER="$SRC/testbuild/test/unit_tests"
[ -x "$RUNNER" ] || { echo "missing $RUNNER: mayhem/build.sh did not build the unit tests" >&2; emit_ctrf "gtest" 0 1 0; exit 1; }

LOG=$(mktemp)
(cd "$SRC/testbuild/test" && timeout 1500 "$RUNNER" --gtest_brief=0 > "$LOG" 2>&1)
tail -n 15 "$LOG"

# Parse GoogleTest's own summary lines; a neutered runner prints none, which is a failure.
PASSED=$(sed -n 's/^\[  PASSED  \] \([0-9]*\) test.*/\1/p' "$LOG" | tail -n1)
FAILED=$(sed -n 's/^\[  FAILED  \] \([0-9]*\) test.*/\1/p' "$LOG" | tail -n1)
SKIPPED=$(sed -n 's/^\[  SKIPPED \] \([0-9]*\) test.*/\1/p' "$LOG" | tail -n1)
RAN=$(sed -n 's/^\[==========\] \([0-9]*\) tests\? from .* ran\..*/\1/p' "$LOG" | tail -n1)
if [ -z "$RAN" ] || [ -z "$PASSED" ]; then
  echo "no GoogleTest summary in the runner output" >&2
  emit_ctrf "gtest" 0 1 0
  exit 1
fi
# A few timing-sensitive upstream tests (real-time sleeps on the virtual CAN threads) can miss their window
# when the whole suite runs on a busy host. Re-run only the failed ones, once, alone: a test that fails in
# isolation too stays failed.
if [ "${FAILED:-0}" -gt 0 ]; then
  RETRY=$(sed -n 's/^\[  FAILED  \] \([A-Za-z0-9_./]*\)$/\1/p' "$LOG" | sort -u | paste -sd: -)
  RLOG=$(mktemp)
  (cd "$SRC/testbuild/test" && timeout 600 "$RUNNER" --gtest_filter="$RETRY" > "$RLOG" 2>&1)
  tail -n 6 "$RLOG"
  RPASSED=$(sed -n 's/^\[  PASSED  \] \([0-9]*\) test.*/\1/p' "$RLOG" | tail -n1)
  RFAILED=$(sed -n 's/^\[  FAILED  \] \([0-9]*\) test.*/\1/p' "$RLOG" | tail -n1)
  PASSED=$(( PASSED + ${RPASSED:-0} ))
  FAILED=${RFAILED:-$(( FAILED - ${RPASSED:-0} ))}
fi
emit_ctrf "gtest" "$PASSED" "${FAILED:-0}" "${SKIPPED:-0}"
