#!/usr/bin/env bash
set -euo pipefail

BOOST_VERSION="${1:-1.93.0}"
BOOST_SRC="${2:?Usage: $0 <boost-version> <path-to-extracted-boost> [output-zip]}"
OUT_ZIP="${3:-boost-${BOOST_VERSION}-slim.zip}"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

if ! command -v bcp >/dev/null 2>&1; then
    echo "bcp not found (install package libboost-tools-dev on Debian/Ubuntu)" >&2
    exit 1
fi

STAGE="$(mktemp -d)"
trap 'rm -rf "${STAGE}"' EXIT

mkdir -p "${STAGE}/slim"

# 1) Scan direct includes across Foundation (src/ and tests/)
mapfile -t SCAN_FILES < <(
    find "${REPO_ROOT}/src" "${REPO_ROOT}/tests" -type f \
        \( -name '*.h' -o -name '*.hpp' -o -name '*.ipp' -o -name '*.c' -o -name '*.cpp' \) | sort
)
bcp --boost="${BOOST_SRC}" --scan "${SCAN_FILES[@]}" "${STAGE}/slim"

# 2) Ensure platform/macro-conditional headers for header-only modules are present
bcp --boost="${BOOST_SRC}" signals2 msm test typeof preprocessor mpl "${STAGE}/slim"

# 3) Keep only headers (boost/) and license (drop pulled docs/tests/examples/build files)
cp "${BOOST_SRC}/LICENSE_1_0.txt" "${STAGE}/slim/LICENSE_1_0.txt"
rm -rf "${STAGE}/slim/libs" "${STAGE}/slim/doc" "${STAGE}/slim/more" \
       "${STAGE}/slim/tools" "${STAGE}/slim/status" "${STAGE}/slim/Jamroot" \
       "${STAGE}/slim/boost-build.jam" "${STAGE}/slim/boost.css" "${STAGE}/slim/boost.png"

# 4) Build deterministic archive layout: boost-<version>/boost/...
PKG_DIR="${STAGE}/boost_${BOOST_VERSION//./_}"
mkdir -p "${PKG_DIR}"
mv "${STAGE}/slim/boost" "${STAGE}/slim/LICENSE_1_0.txt" "${PKG_DIR}/"

OUT_ABS="$(realpath -m "${OUT_ZIP}")"
rm -f "${OUT_ABS}"
(cd "${STAGE}" && zip -rq -9 "${OUT_ABS}" "boost_${BOOST_VERSION//./_}")

echo "Created: ${OUT_ABS}"
echo "Files:   $(find "${PKG_DIR}" -type f | wc -l)"
echo "Size:    $(du -sh "${PKG_DIR}" | cut -f1) (zip: $(du -h "${OUT_ABS}" | cut -f1))"
