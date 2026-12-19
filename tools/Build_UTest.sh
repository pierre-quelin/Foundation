#!/usr/bin/env bash

SCRIPT_DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
"${SCRIPT_DIR}/Build_Gen.sh" || exit 1

if [ -n "$CMAKE_PRESET" ] ; then
   ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
   BIN_DIR="${ROOT_DIR}/build/${CMAKE_PRESET}"
   LOG="${BIN_DIR}/foundation_utests.log"
   ctest --preset "$CMAKE_PRESET" --verbose 2>&1 | tee "$LOG"
   TEST_EXIT=${PIPESTATUS[0]}
   TARGET="${BUILD_TARGET:-$CMAKE_PRESET}"
   python3 "${SCRIPT_DIR}/UTestSummary.py" \
      --log "$LOG" \
      --target "$TARGET" \
      --artifact-name "foundation-${TARGET}-utest" \
      --exit-code "$TEST_EXIT" || exit 1
   exit "$TEST_EXIT"
fi

cd "${SCRIPT_DIR}/../build" || exit 1

if [ ! -f CMakeCache.txt ] ; then
   echo "ERROR: build directory not configured. Run Build.sh gen first."
   exit 1
fi

cmake --build . --target foundation_utests
if [ $? -ne 0 ] ; then
   exit 1
fi

LOG=foundation_utests.log
ctest --verbose 2>&1 | tee "$LOG"
TEST_EXIT=${PIPESTATUS[0]}

TARGET="${BUILD_TARGET:-linux}"
python3 "${SCRIPT_DIR}/UTestSummary.py" \
   --log "$LOG" \
   --target "$TARGET" \
   --artifact-name "foundation-${TARGET}-utest" \
   --exit-code "$TEST_EXIT" || exit 1

exit "$TEST_EXIT"
