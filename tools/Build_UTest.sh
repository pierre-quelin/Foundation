#!/usr/bin/env bash

${0%/*}/Build_Gen.sh
if [ $? -ne 0 ] ; then
   exit 1
fi

cd "${0%/*}/../build" || exit 1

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
python3 "${0%/*}/UTestSummary.py" \
   --log "$LOG" \
   --target "$TARGET" \
   --artifact-name "foundation-${TARGET}-utest" \
   --exit-code "$TEST_EXIT" || exit 1

exit "$TEST_EXIT"
