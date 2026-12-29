#!/usr/bin/env bash
#
# mayhem/build.sh — builds the sanitized AgIsoStack++ libraries, every fuzz harness (libFuzzer +
# -standalone reproducer) and, with the project's NORMAL flags, the GoogleTest suite that test.sh runs.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# 1) The stack itself, sanitized and with SanCov edge counters (fuzzer-no-link) so the fuzzed code is
#    instrumented. Out of tree in `build/` (ignored by upstream's .gitignore, so git clean -ffdX removes it).
#    The threaded configuration is needed: the VT server only exists with threads.
FUZZ_FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link"
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE= \
  -DCMAKE_C_FLAGS="$FUZZ_FLAGS" \
  -DCMAKE_CXX_FLAGS="$FUZZ_FLAGS" \
  -DBUILD_TESTING=OFF -DBUILD_COVERAGE=OFF -DBUILD_EXAMPLES=OFF
cmake --build build -j"$MAYHEM_JOBS"

ISOBUS_LIB=$(find build -iname 'libisobus.a' | head -n1)
UTILITY_LIB=$(find build -iname 'libutility.a' | head -n1)
[ -n "$ISOBUS_LIB" ] && [ -n "$UTILITY_LIB" ] || { echo "stack libraries not found" >&2; exit 1; }
INCLUDES="-I$SRC/isobus/include -I$SRC/utility/include -I$SRC/hardware_integration/include -I$SRC/mayhem"

# 2) Harnesses: each linked twice, with the fuzzing engine and with the run-once driver.
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o /tmp/standalone_main.o
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o /tmp/lsan_off.o
$CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link $INCLUDES \
  -c "$SRC/mayhem/harness_common.cpp" -o /tmp/harness_common.o

# Without a sanitizer runtime nothing provides the SanCov callbacks in the run-once binaries
STANDALONE_EXTRA=""
if [ -z "$SANITIZER_FLAGS" ]; then
  STANDALONE_EXTRA="$($CC -print-file-name=libclang_rt.fuzzer_no_main-x86_64.a)"
fi

for t in ddop vt_server tc_server vt_client tc_client interfaces can_message; do
  $CXX -std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link $INCLUDES \
    -c "$SRC/mayhem/fuzz_$t.cpp" -o "/tmp/fuzz_$t.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "/tmp/fuzz_$t.o" /tmp/harness_common.o /tmp/lsan_off.o \
    "$SRC/$ISOBUS_LIB" "$SRC/$UTILITY_LIB" -lpthread -o "/mayhem/fuzz_$t"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link /tmp/standalone_main.o "/tmp/fuzz_$t.o" /tmp/harness_common.o /tmp/lsan_off.o \
    "$SRC/$ISOBUS_LIB" "$SRC/$UTILITY_LIB" $STANDALONE_EXTRA -lpthread -o "/mayhem/fuzz_$t-standalone"
done

# 3) The project's own unit tests with NORMAL flags (no sanitizers, no instrumentation), for test.sh.
cmake -S . -B testbuild \
  -DCMAKE_BUILD_TYPE= \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
  -DBUILD_TESTING=ON -DBUILD_COVERAGE=OFF -DBUILD_EXAMPLES=OFF
cmake --build testbuild -j"$MAYHEM_JOBS" --target unit_tests
