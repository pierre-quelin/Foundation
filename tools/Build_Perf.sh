#!/bin/sh

if [ -f "${0%/*}/../Description.xml" ] ; then
   # shellcheck source=ResolveDescription.sh
   . "${0%/*}/ResolveDescription.sh" || exit 1
elif [ -z "$BUILD_TARGET" ] ; then
   export BUILD_TARGET=linux-x86_64-trixie
fi

if [ -z "$BUILD_TARGET" ] ; then
   echo "[ERROR] BUILD_TARGET not set after Description resolve" >&2
   exit 1
fi
export BUILD_TARGET

ROOT_DIR="$(cd "${0%/*}/.." && pwd)"
PERF_DIR="${ROOT_DIR}/build-perf"

mkdir -p "${PERF_DIR}" || exit 1
cd "${PERF_DIR}" || exit 1

cmake -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_BENCHMARK=ON "${ROOT_DIR}" || exit 1
cmake --build . --target foundation_bench -- -j"$(nproc)" || exit 1

if ! command -v valgrind >/dev/null 2>&1 ; then
   echo "[ERROR] valgrind not found in PATH" >&2
   exit 1
fi

valgrind --tool=callgrind \
   --callgrind-out-file="${PERF_DIR}/callgrind.out" \
   ./tests/foundation_bench > "${PERF_DIR}/bench-summary.md" || exit 1

cat "${PERF_DIR}/bench-summary.md"

if command -v callgrind_annotate >/dev/null 2>&1 ; then
   callgrind_annotate --auto=yes "${PERF_DIR}/callgrind.out" > "${PERF_DIR}/callgrind-report.txt" || exit 1
fi

if command -v gprof2dot >/dev/null 2>&1 && command -v dot >/dev/null 2>&1 ; then
   gprof2dot -f callgrind -n 1.0 -e 0.5 "${PERF_DIR}/callgrind.out" | dot -Tsvg -o "${PERF_DIR}/callgrind.svg" || exit 1
fi

echo "Performance reports written to ${PERF_DIR}/"
