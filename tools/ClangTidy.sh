#!/usr/bin/env bash
# Apply or check clang-tidy using a clang-tidy binary available on PATH.
#
# Usage (from repo root or tools/) :
#   tools/ClangTidy.sh                  dry-run on src/
#   tools/ClangTidy.sh -i               apply fixes (--fix) on src/
#   tools/ClangTidy.sh path/to/file.cpp dry-run on that path (file or directory)
#
# Env :
#   CLANG_TIDY = full path to clang-tidy binary (optional override)
#   BUILD_DIR  = CMake build dir with compile_commands.json (optional override)
#   CHECKS     = optional --checks override

set +u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

CT="${CLANG_TIDY:-}"
if [ -z "$CT" ] || [ ! -x "$CT" ]; then
    CT=""
    for candidate in clang-tidy clang-tidy-19 clang-tidy-20 clang-tidy-21 clang-tidy-22 clang-tidy-23; do
        if command -v "$candidate" >/dev/null 2>&1; then
            CT="$(command -v "$candidate")"
            break
        fi
    done
fi

if [ -z "$CT" ]; then
    echo "[ERROR] clang-tidy not found."
    exit 1
fi

find_build_dir() {
    if [ -n "${BUILD_DIR:-}" ] && [ -f "$BUILD_DIR/compile_commands.json" ]; then
        echo "$BUILD_DIR"
        return 0
    fi
    for dir in build/linux-clang-release build/linux-gcc-release build/*; do
        if [ -f "$dir/compile_commands.json" ]; then
            echo "$dir"
            return 0
        fi
    done
    return 1
}

DB_DIR="$(find_build_dir)"
if [ -z "$DB_DIR" ]; then
    echo "[INFO] generating compile_commands.json (preset: linux-clang-release)"
    cmake --preset linux-clang-release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON || exit 1
    DB_DIR="$(find_build_dir)"
fi

if [ -z "$DB_DIR" ]; then
    echo "[ERROR] compile_commands.json not found."
    exit 1
fi

echo "[INFO] using \"$CT\" (db: $DB_DIR)"
"$CT" --version | head -n 1

MODE="dry"
TARGETS=()

usage() {
    echo "Usage: $(basename "$0") [-i|--apply] [path ...]"
    echo "  default path: src/"
    echo "  default mode: dry-run; -i passes --fix"
    exit 0
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        -i|--apply)
            MODE="write"
            shift
            ;;
        -h|--help)
            usage
            ;;
        *)
            TARGETS+=("$1")
            shift
            ;;
    esac
done

if [ ${#TARGETS[@]} -eq 0 ] && [ -d "src" ]; then
    TARGETS+=("src")
fi

EXTRA_ARGS=(-p "$DB_DIR" --quiet)
if [ -n "${CHECKS:-}" ]; then
    EXTRA_ARGS+=(--checks="$CHECKS")
fi
if [ "$MODE" = "write" ]; then
    EXTRA_ARGS+=(--fix)
fi

FAILED=0
COUNT=0

one_file() {
    local file="$1"
    local abs_file
    abs_file="$(cd "$(dirname "$file")" && pwd)/$(basename "$file")"
    if ! grep -Fq "$abs_file" "$DB_DIR/compile_commands.json"; then
        return
    fi

    COUNT=$((COUNT + 1))
    local out
    out="$("$CT" "${EXTRA_ARGS[@]}" "$abs_file" 2>/dev/null)"
    if [ -n "$out" ]; then
        echo "[DIFF] $file"
        printf '%s\n' "$out"
        FAILED=1
    fi
}

scan_target() {
    local target="$1"
    if [ -d "$target" ]; then
        while IFS= read -r -d '' file; do
            one_file "$file"
        done < <(find "$target" -type f \( -name '*.cpp' -o -name '*.cxx' -o -name '*.cc' \) -print0)
    elif [ -f "$target" ]; then
        one_file "$target"
    else
        echo "[WARN] skip missing $target"
    fi
}

for target in "${TARGETS[@]}"; do
    scan_target "$target"
done

echo "[INFO] files checked/updated: $COUNT"

[ "$FAILED" = "1" ] && exit 1
exit 0
