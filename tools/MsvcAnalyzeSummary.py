#!/usr/bin/env python3
"""Summarize MSVC /analyze warnings into Markdown and optionally GITHUB_STEP_SUMMARY."""

from __future__ import annotations

import argparse
from collections import Counter
import os
from pathlib import Path
import re


def read_log(log_path: Path) -> str:
    if not log_path.exists():
        return ""
    raw = log_path.read_bytes()
    if raw.startswith((b"\xff\xfe", b"\xfe\xff")):
        return raw.decode("utf-16", errors="replace")
    return raw.decode("utf-8-sig", errors="replace")


def build_markdown(log_path: Path, artifact_name: str) -> str:
    label = os.environ.get("CMAKE_PRESET", "").strip() or "msvc-latest-x64-analyze"
    text = read_log(log_path)

    pattern = re.compile(
        r"^\s*(?:\d+>)?(?P<loc>.+?)\s*:\s*warning\s+(?P<code>C\d+)\s*:\s*(?P<msg>.+?)(?:\s*\[[^\]]+\.vcxproj\])?\s*$"
    )
    seen: set[tuple[str, str]] = set()
    counts: Counter[str] = Counter()
    descriptions: dict[str, str] = {}

    for line in text.splitlines():
        match = pattern.match(line)
        if not match:
            continue
        loc = match.group("loc").strip()
        code = match.group("code")
        msg = " ".join(match.group("msg").split())
        key = (loc, code)
        if key in seen:
            continue
        seen.add(key)
        counts[code] += 1
        descriptions.setdefault(code, msg[:90] + ("..." if len(msg) > 90 else ""))

    total = sum(counts.values())
    lines = [
        f"## MSVC Code Analysis ({label})",
        "",
        f"Total warnings: **{total}** (log artifact: `{artifact_name}`)",
        "",
    ]
    if counts:
        lines.extend(["| Code | Description | Count |", "| :--- | :--- | :---: |"])
        for code, count in counts.most_common(10):
            desc = descriptions[code].replace("|", "\\|")
            lines.append(f"| `{code}` | {desc} | {count} |")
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
