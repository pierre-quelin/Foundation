#!/bin/sh

export BUILD_TARGET=linux-x86_64-trixie

ROOT_DIR="$(cd "${0%/*}/.." && pwd)"
COV_DIR="${ROOT_DIR}/build-cov"

rm -rf "${COV_DIR}"
mkdir -p "${COV_DIR}" || exit 1
cd "${COV_DIR}" || exit 1

_CC=clang
_CXX=clang++
if [ "${CMAKE_PRESET}" = "linux-gcc-coverage" ]; then
   _CC=gcc
   _CXX=g++
fi

cmake -G "Unix Makefiles" \
   -DCMAKE_BUILD_TYPE=Debug \
   -DCMAKE_C_COMPILER="${_CC}" \
   -DCMAKE_CXX_COMPILER="${_CXX}" \
   -DENABLE_COVERAGE=ON \
   "${ROOT_DIR}" || exit 1

cmake --build . --target foundation_utests -- -j"$(nproc)" || exit 1

if [ "${_CXX}" = "clang++" ]; then
   LLVM_PROFILE_FILE="${COV_DIR}/default-%p.profraw" CTEST_OUTPUT_ON_FAILURE=1 ctest --output-on-failure || exit 1

   _LLVM_PROFDATA=$(command -v llvm-profdata || ls /usr/bin/llvm-profdata-[0-9]* 2>/dev/null | sort -V | tail -n1)
   _LLVM_COV=$(command -v llvm-cov || ls /usr/bin/llvm-cov-[0-9]* 2>/dev/null | sort -V | tail -n1)
   if [ -z "${_LLVM_PROFDATA}" ] || [ -z "${_LLVM_COV}" ]; then
      echo "[ERROR] llvm-profdata / llvm-cov not found in PATH (install package 'llvm')" >&2
      exit 1
   fi

   "${_LLVM_PROFDATA}" merge -sparse "${COV_DIR}"/default-*.profraw -o "${COV_DIR}/coverage.profdata" || exit 1

   _IGNORE_REGEX='(.*/lib/.*|.*/tests/.*|.*/generated/.*|.*_sm\.cpp$)'

   "${_LLVM_COV}" export ./tests/foundation_utests \
      -instr-profile="${COV_DIR}/coverage.profdata" \
      -format=lcov \
      -ignore-filename-regex="${_IGNORE_REGEX}" \
      > "${COV_DIR}/coverage.lcov" || exit 1

   "${_LLVM_COV}" report ./tests/foundation_utests \
      -instr-profile="${COV_DIR}/coverage.profdata" \
      -ignore-filename-regex="${_IGNORE_REGEX}" || exit 1

   if command -v gcovr >/dev/null 2>&1 ; then
      gcovr \
         --root "${ROOT_DIR}" \
         --llvm-profdata-executable "${_LLVM_PROFDATA}" \
         --llvm-cov-executable "${_LLVM_COV}" \
         --filter "${ROOT_DIR}/src/" \
         --exclude "${ROOT_DIR}/tests/" \
         --exclude "${ROOT_DIR}/lib/" \
         --exclude ".*/generated/.*" \
         --exclude ".*_sm\\.cpp$" \
         --html-details "${COV_DIR}/coverage.html" \
         --cobertura "${COV_DIR}/coverage.xml" || exit 1
   fi
else
   CTEST_OUTPUT_ON_FAILURE=1 ctest --output-on-failure || exit 1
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
      --cobertura "${COV_DIR}/coverage.xml" || exit 1
fi

if command -v python3 >/dev/null 2>&1 && [ -f "${ROOT_DIR}/tools/CoverageSummary.py" ] ; then
   python3 -B "${ROOT_DIR}/tools/CoverageSummary.py" \
      --xml "${COV_DIR}/coverage.xml" || exit 1
fi
