#!/bin/sh

# Prefer Description.xml variant (respects pre-set BUILD_TARGET)
if [ -f "${0%/*}/../Description.xml" ] ; then
   # shellcheck source=ResolveDescription.sh
   . "${0%/*}/ResolveDescription.sh" || exit 1
fi

if [ -z "$BUILD_TARGET" ] ; then
   echo "[ERROR] BUILD_TARGET not set after Description resolve" >&2
   echo "[INFO]  Available targets in Description.xml:" >&2
   grep -oE '<build_target>[^<]+</build_target>' Description.xml \
      | sed 's|<[^>]*>||g' | sort -u | sed 's/^/  - /' >&2
   echo "[INFO]  Re-run with: BUILD_TARGET=<target> ./Build.sh all" >&2
   exit 1
fi

export BUILD_TARGET

TARGET=foundation

if [ -n "$CMAKE_PRESET" ] ; then
   ROOT_DIR="$(cd "${0%/*}/.." && pwd)"
   mkdir -p "${ROOT_DIR}/dist"
   cmake --preset "$CMAKE_PRESET" || exit 1
   cmake --build --preset "$CMAKE_PRESET" --target "$TARGET" --parallel "$(nproc)" || exit 1
   cmake --build --preset "$CMAKE_PRESET" --target foundation_utests --parallel "$(nproc)" || exit 1
   if [ "$CMAKE_PRESET" = "linux-gcc-coverage" ] ; then
      BIN_DIR="${ROOT_DIR}/build-cov"
   elif [ "$CMAKE_PRESET" = "linux-gcc-perf" ] ; then
      BIN_DIR="${ROOT_DIR}/build-perf"
   else
      BIN_DIR="${ROOT_DIR}/build/${CMAKE_PRESET}"
   fi
   cmake --install "$BIN_DIR" || exit 1
   exit 0
fi

if [ ! -d ${0%/*}/../build ] ; then
{
   echo "mkdir ${0%/*}/../build"
   mkdir ${0%/*}/../build
}
fi
if [ ! -d ${0%/*}/../dist ] ; then
{
   echo "mkdir ${0%/*}/../dist"
   mkdir ${0%/*}/../dist
}
fi

cd ${0%/*}/../build

if [ ! -f CMakeCache.txt ] ; then
    cmake -G "Unix Makefiles" ..
    if [ $? -ne 0 ]; then
    exit 1;
    fi
else
    cmake ..
    if [ $? -ne 0 ]; then
    exit 1;
    fi
fi

cmake --build . --target "$TARGET" -- -j`nproc`
if [ $? -ne 0 ]; then
   exit 1;
fi

cmake --build . --target foundation_utests -- -j`nproc`
if [ $? -ne 0 ]; then
   exit 1;
fi

cmake --install .
if [ $? -ne 0 ]; then
   exit 1;
fi
