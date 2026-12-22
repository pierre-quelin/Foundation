#!/usr/bin/env python3
"""Summarize libFuzzer smoke-test logs into Markdown and optionally GITHUB_STEP_SUMMARY."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import re


def build_markdown(report_dir: Path, targets: list[str], artifact_name: str) -> str:
    label = os.environ.get("CMAKE_PRESET", "").strip() or "linux-clang-fuzz"
    lines = [
        f"## libFuzzer Smoke Tests ({label})",
        "",
        f"Full logs artifact: `{artifact_name}`",
        "",
        "| Target | Runs | Time | Status |",
        "| :--- | :---: | :---: | :---: |",
    ]
    for target in targets:
        log = report_dir / f"{target}.log"
        text = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
        matches = re.findall(r"Done (\d+) runs in (\d+) second\(s\)", text)
        if matches:
            runs, secs = matches[-1]
            lines.append(f"| `{target}` | {int(runs):,} | {secs} s | **PASSED** |")
        else:
            status = "**FAILED**" if text else "MISSING"
            lines.append(f"| `{target}` | - | - | {status} |")
    lines.append("")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--report-dir", type=Path, required=True)
    parser.add_argument("--targets", nargs="+", default=["fuzz_json", "fuzz_config", "fuzz_smd_parser"])
    parser.add_argument("--artifact-name", default="trixie-clang-fuzz")
    parser.add_argument("--github-summary", action="store_true")
    args = parser.parse_args()

    artifact_name = os.environ.get("CI_ARTIFACT_NAME", "").strip() or args.artifact_name
    md = build_markdown(args.report_dir, args.targets, artifact_name)
    if args.github_summary and os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as fh:
            fh.write(md + "\n")
    else:
        print(md)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
