#!/bin/sh

# Coverage is Linux-only; Description.xml may otherwise resolve to a Windows variant.
export BUILD_TARGET=linux-x86_64-trixie

ROOT_DIR="$(cd "${0%/*}/.." && pwd)"
COV_DIR="${ROOT_DIR}/build-cov"

mkdir -p "${COV_DIR}" || exit 1
cd "${COV_DIR}" || exit 1

cmake -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug -DENABLE_COVERAGE=ON "${ROOT_DIR}" || exit 1
cmake --build . --target foundation_utests -- -j"$(nproc)" || exit 1

CTEST_OUTPUT_ON_FAILURE=1 ctest --output-on-failure || exit 1

if ! command -v gcovr >/dev/null 2>&1 ; then
   echo "[ERROR] gcovr not found in PATH" >&2
   exit 1
fi

gcovr \
   --root "${ROOT_DIR}" \
   --object-directory "${COV_DIR}" \
   --filter "${ROOT_DIR}/src/" \
   --exclude "${ROOT_DIR}/tests/" \
   --exclude "${ROOT_DIR}/lib/" \
   --exclude ".*/generated/.*" \
   --exclude ".*_sm\\.cpp$" \
   --gcov-ignore-errors=no_working_dir_found \
   --gcov-ignore-parse-errors=negative_hits.warn \
   --print-summary \
   --html-details "${COV_DIR}/coverage.html" \
   --cobertura "${COV_DIR}/coverage.xml" \
   || exit 1

echo "Coverage reports written to:"
echo "  HTML: ${COV_DIR}/coverage.html"
echo "  XML : ${COV_DIR}/coverage.xml"

if command -v python3 >/dev/null 2>&1 && [ -f "${ROOT_DIR}/tools/CoverageSummary.py" ] ; then
   python3 -B "${ROOT_DIR}/tools/CoverageSummary.py" \
      --xml "${COV_DIR}/coverage.xml" || exit 1
fi
