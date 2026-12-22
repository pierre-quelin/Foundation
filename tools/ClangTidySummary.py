#!/usr/bin/env python3
"""Summarize clang-tidy warnings into Markdown and optionally GITHUB_STEP_SUMMARY."""

from __future__ import annotations

import argparse
from collections import Counter
import os
from pathlib import Path
import re


def build_markdown(log_path: Path, artifact_name: str) -> str:
    label = os.environ.get("CMAKE_PRESET", "").strip() or "linux-clang-release"
    text = log_path.read_text(encoding="utf-8", errors="replace") if log_path.exists() else ""
    raw = re.findall(r": warning: .* \[([a-zA-Z0-9_.,-]+)\]$", text, re.MULTILINE)
    checks = Counter(c.strip() for item in raw for c in item.split(",") if c.strip())
    total = sum(checks.values())
    lines = [
        f"## Clang-Tidy Static Analysis ({label})",
        "",
        f"Total warnings: **{total}** (report artifact: `{artifact_name}`)",
        "",
    ]
    if checks:
        lines.extend(["| Check | Count |", "| :--- | :---: |"])
        for name, count in checks.most_common(8):
            lines.append(f"| `{name}` | {count} |")
        lines.append("")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--log", type=Path, required=True)
    parser.add_argument("--artifact-name", default="trixie-clang-tidy")
    parser.add_argument("--github-summary", action="store_true")
    args = parser.parse_args()

    artifact_name = os.environ.get("CI_ARTIFACT_NAME", "").strip() or args.artifact_name
    md = build_markdown(args.log, artifact_name)
    if args.github_summary and os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as fh:
            fh.write(md + "\n")
    else:
        print(md)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
