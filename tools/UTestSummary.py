#!/usr/bin/env python3
"""Write a concise unit-test summary from a captured Boost.Test/CTest log."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import sys


def read_log(path: Path) -> str:
    data = path.read_bytes()
    if data.startswith((b"\xff\xfe", b"\xfe\xff")):
        return data.decode("utf-16", errors="replace")
    if data.startswith(b"\xef\xbb\xbf"):
        return data.decode("utf-8-sig", errors="replace")
    return data.decode("utf-8", errors="replace")


def build_summary(log: str, target: str, artifact_name: str, exit_code: int) -> str:
    status = "PASSED" if exit_code == 0 else f"FAILED (exit code {exit_code})"
    lines = [
        f"## Unit Tests: {target}",
        "",
        f"Result: **{status}**. Full output: `{artifact_name}`.",
        "",
    ]

    highlights = [
        line.strip()
        for line in log.splitlines()
        if re.search(
            r"no errors detected|failures? detected|tests? passed|tests? failed|"
            r"running \d+ test cases|test #\d+.*(passed|failed)",
            line,
            re.IGNORECASE,
        )
    ]
    if highlights:
        lines.extend(["```text", *highlights[-10:], "```", ""])

    lines.extend(["<details>", "<summary>Final test output</summary>", "", "```text"])
    lines.extend(log.splitlines()[-30:])
    lines.extend(["```", "", "</details>", ""])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", required=True, type=Path, help="Captured unit-test output")
    parser.add_argument("--target", required=True, help="Build target name")
    parser.add_argument("--artifact-name", required=True, help="Unit-test log artifact name")
    parser.add_argument("--exit-code", required=True, type=int, help="Unit-test process exit code")
    args = parser.parse_args()

    if not args.log.is_file():
        print(f"[ERROR] Unit-test log not found: {args.log}", file=sys.stderr)
        return 1

    preset = os.environ.get("CMAKE_PRESET", "").strip()
    display_target = preset or args.target
    artifact_name = os.environ.get("CI_ARTIFACT_NAME", "").strip() or args.artifact_name
    summary = build_summary(read_log(args.log), display_target, artifact_name, args.exit_code)
    summary_path = args.log.with_name("foundation_utests-summary.md")
    summary_path.write_text(summary, encoding="utf-8")
    print(summary)

    github_summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if github_summary:
        path = Path(github_summary)
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("a", encoding="utf-8") as stream:
            stream.write(summary)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
