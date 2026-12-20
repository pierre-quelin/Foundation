**:gb: English** · [:fr: Français](CONTRIBUTING.fr.md)

# Contributing to Foundation

Thank you for your interest in contributing to **Foundation**! Please follow these guidelines so that changes integrate cleanly across Linux (x86_64 / ARM64) and Windows (MSVC / MinGW64).

## Contributor License Agreement

By submitting a Pull Request, you agree to the terms of the [Contributor License Agreement (CLA)](CLA.md), which allows the maintainer to distribute your contribution under both **LGPL-3.0** and **alternative commercial licensing terms**.

## Prerequisites

- **C++20 compiler:** Clang 19+ (primary on Linux and Windows MinGW64 UCRT64), GCC 14+, or MSVC (Visual Studio 2022/2026).
- **CMake 3.25+** with Ninja or Make / MSBuild.
- **Python 3** with `xmlschema` (`pip install -r tools/requirements.txt` on Windows, or `python3-xmlschema` on Debian).
- **Quality & Docs tools (recommended):** `clang-format`, `clang-tidy`, `cppcheck`, `doxygen`, and `graphviz`.

## Building & Testing Locally

All build and verification workflows are driven through `CMakePresets.json` and the unified entrypoints (`./Build.sh` on Linux, `.\Build.ps1` on Windows).

### Linux (Debian / Ubuntu)
```bash
# Fetch third-party dependencies declared in Description.xml
./Build.sh fetch

# Configure, build, and install (Clang release by default)
./Build.sh gen

# Run unit tests
./Build.sh utest

# Run static analysis (Cppcheck) and generate Doxygen documentation
./Build.sh check
./Build.sh doc
```

### Windows (PowerShell)
```powershell
# Fetch third-party dependencies
.\Build.ps1 fetch

# Configure, build, and install (MSVC or MinGW64 Clang preset)
.\Build.ps1 gen
.\Build.ps1 -Preset mingw64-release gen

# Run unit tests, Cppcheck, and Doxygen documentation
.\Build.ps1 utest
.\Build.ps1 check
.\Build.ps1 doc
```

## Code Style & Formatting

- Follow the rules defined in `.clang-format` and `.clang-tidy`.
- Run `clang-format` before submitting changes:
  - **Linux:** `./tools/ClangFormat.sh` (dry-run) / `./tools/ClangFormat.sh -i` (in-place)
  - **Windows:** `.\tools\ClangFormat.ps1` (dry-run) / `.\tools\ClangFormat.ps1 -InPlace` (in-place)
- Compiler warnings are treated as errors (`-Wall -Wextra -Werror` on Clang/GCC, `/W4 /WX` on MSVC). New code must compile with **zero warnings**.

## Quality & Concurrency Checks

- **Unit Tests:** Add or update Boost.Test cases under `tests/` for any new feature or bug fix. Keep Boost.Test assertions (`BOOST_TEST`, `BOOST_REQUIRE`, etc.) on the main test thread.
- **Sanitizers:** When modifying memory ownership, timers, sockets, or multithreaded code, verify your changes with the sanitizer presets:
  ```bash
  cmake --preset linux-gcc-asan-ubsan && cmake --build --preset linux-gcc-asan-ubsan --parallel
  ctest --preset linux-gcc-asan-ubsan --output-on-failure

  cmake --preset linux-gcc-tsan && cmake --build --preset linux-gcc-tsan --parallel
  ctest --preset linux-gcc-tsan --output-on-failure
  ```
- **Static Analysis:** Ensure `./Build.sh check` / `.\Build.ps1 check` reports **0 errors** and **0 performance warnings**.

## Pull Request Process

1. Create a focused branch from `main` (e.g., `feat/...`, `fix/...`, `docs/...`).
2. Keep commit messages clear and scoped (Conventional Commits style: `feat(ipc): ...`, `fix(timer): ...`, `docs(readme): ...`).
3. Ensure all GitHub Actions checks pass (Debian Trixie Clang/GCC, ASan+UBSan, TSan, ARM64 cross-build, Windows MinGW64, and Windows MSVC).
4. Reference related issues in the PR description using `Closes #<number>`.
