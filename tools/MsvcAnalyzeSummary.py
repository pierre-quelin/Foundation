#!/usr/bin/env python3
"""Summarize MSVC /analyze warnings into Markdown and optionally GITHUB_STEP_SUMMARY."""

from __future__ import annotations

import argparse
from collections import Counter
import os
from pathlib import Path
import re


def build_markdown(log_path: Path, artifact_name: str) -> str:
    label = os.environ.get("CMAKE_PRESET", "").strip() or "msvc-latest-x64-analyze"
    text = log_path.read_text(encoding="utf-8", errors="replace") if log_path.exists() else ""
    codes = Counter(re.findall(r"warning (C\d+):", text))
    total = sum(codes.values())
    lines = [
        f"## MSVC Code Analysis ({label})",
        "",
        f"Total warnings: **{total}** (log artifact: `{artifact_name}`)",
        "",
    ]
    if codes:
        lines.extend(["| Code | Count |", "| :--- | :---: |"])
        for code, count in codes.most_common(8):
            lines.append(f"| `{code}` | {count} |")
        lines.append("")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--log", type=Path, required=True)
    parser.add_argument("--artifact-name", default="msvc-latest-x86_64-msvc-analyze")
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
