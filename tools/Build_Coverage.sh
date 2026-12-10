#!/bin/sh

# Prefer Description.xml variant (respects pre-set BUILD_TARGET)
if [ -f "${0%/*}/../Description.xml" ] ; then
   # shellcheck source=ResolveDescription.sh
   . "${0%/*}/ResolveDescription.sh" || exit 1
elif [ -z "$BUILD_TARGET" ] ; then
   export BUILD_TARGET=linux-x86_64-trixie
   echo "unspecified BUILD_TARGET using [$BUILD_TARGET]"
fi

if [ -z "$BUILD_TARGET" ] ; then
   echo "[ERROR] BUILD_TARGET not set after Description resolve" >&2
   exit 1
fi
export BUILD_TARGET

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
