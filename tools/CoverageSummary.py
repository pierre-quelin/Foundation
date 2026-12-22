#!/usr/bin/env python3
"""Summarize a gcovr Cobertura XML report to stdout and GitHub Actions Step Summary."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import sys
import xml.etree.ElementTree as ET


def _status_icon(pct: float) -> str:
    if pct >= 80.0:
        return "🟢"
    if pct >= 50.0:
        return "🟡"
    return "🔴"


def _bar(pct: float, width: int = 10) -> str:
    filled = max(0, min(width, round(pct * width / 100.0)))
    return "█" * filled + "░" * (width - filled)


def parse_coverage(xml_path: Path) -> dict:
    tree = ET.parse(xml_path)
    root = tree.getroot()

    lines_covered = int(root.get("lines-covered", "0"))
    lines_valid = int(root.get("lines-valid", "0"))
    branches_covered = int(root.get("branches-covered", "0"))
    branches_valid = int(root.get("branches-valid", "0"))
    line_pct = float(root.get("line-rate", "0")) * 100.0
    branch_pct = float(root.get("branch-rate", "0")) * 100.0

    packages = []
    files = []
    for pkg in root.findall("./packages/package"):
        pkg_name = pkg.get("name", "").replace(".", "/")
        pkg_lines_cov = 0
        pkg_lines_tot = 0
        pkg_branches_cov = 0
        pkg_branches_tot = 0

        # Aggregate exact counts from <line> elements when present, fallback to rates
        seen_files: set[str] = set()
        for cls in pkg.findall("./classes/class"):
            filename = cls.get("filename", cls.get("name", ""))
            cls_lines = cls.findall("./lines/line")
            f_lines_tot = len(cls_lines)
            f_lines_cov = sum(1 for ln in cls_lines if int(ln.get("hits", "0")) > 0)

            pkg_lines_tot += f_lines_tot
            pkg_lines_cov += f_lines_cov

            if filename not in seen_files:
                seen_files.add(filename)
                f_line_pct = float(cls.get("line-rate", "0")) * 100.0
                f_branch_pct = float(cls.get("branch-rate", "0")) * 100.0
                files.append(
                    {
                        "filename": filename,
                        "line_pct": f_line_pct,
                        "branch_pct": f_branch_pct,
                        "lines_cov": f_lines_cov,
                        "lines_tot": f_lines_tot,
                    }
                )

        pkg_line_pct = float(pkg.get("line-rate", "0")) * 100.0
        pkg_branch_pct = float(pkg.get("branch-rate", "0")) * 100.0
        packages.append(
            {
                "name": pkg_name,
                "line_pct": pkg_line_pct,
                "branch_pct": pkg_branch_pct,
                "lines_cov": pkg_lines_cov,
                "lines_tot": pkg_lines_tot,
                "branches_cov": pkg_branches_cov,
                "branches_tot": pkg_branches_tot,
            }
        )

    return {
        "lines_covered": lines_covered,
        "lines_valid": lines_valid,
        "branches_covered": branches_covered,
        "branches_valid": branches_valid,
        "line_pct": line_pct,
        "branch_pct": branch_pct,
        "packages": packages,
        "files": files,
    }


def build_markdown(data: dict, artifact_name: str) -> str:
    lines_cov = data["lines_covered"]
    lines_tot = data["lines_valid"]
    lines_uncov = max(0, lines_tot - lines_cov)
    branches_cov = data["branches_covered"]
    branches_tot = data["branches_valid"]
    line_pct = data["line_pct"]
    branch_pct = data["branch_pct"]

    preset = os.environ.get("CMAKE_PRESET", "").strip()
    engine = "LLVM" if "clang" in preset else "gcovr"
    out: list[str] = [
        f"## Code Coverage ({engine})",
        "",
        f"Full HTML & Cobertura XML report artifact: `{artifact_name}`",
        "",
    ]

    if lines_tot > 0:
        out.extend(
            [
                "```mermaid",
                "pie showData",
                f'    title Line Coverage ({line_pct:.1f}%)',
                f'    "Covered" : {lines_cov}',
                f'    "Uncovered" : {lines_uncov}',
                "```",
                "",
            ]
        )

    out.extend(
        [
            "| Metric | Covered | Total | Coverage |",
            "| --- | ---: | ---: | ---: |",
            f"| {_status_icon(line_pct)} **Lines** | {lines_cov} | {lines_tot} | **{line_pct:.1f}%** |",
            f"| {_status_icon(branch_pct)} **Branches** | {branches_cov} | {branches_tot} | **{branch_pct:.1f}%** |",
        ]
    )

    packages = sorted(data["packages"], key=lambda p: (p["line_pct"], p["name"]))
    if packages:
        out.extend(
            [
                "",
                "### Coverage by Package",
                "",
                "| Package | Lines | Branches | Progress |",
                "| --- | ---: | ---: | --- |",
            ]
        )
        for pkg in packages:
            icon = _status_icon(pkg["line_pct"])
            ratio = f"{pkg['lines_cov']}/{pkg['lines_tot']}" if pkg["lines_tot"] else "-"
            out.append(
                f"| {icon} `{pkg['name']}` | {pkg['line_pct']:.1f}% ({ratio}) | {pkg['branch_pct']:.1f}% | `{_bar(pkg['line_pct'])}` |"
            )

    low_files = [
        f
        for f in sorted(data["files"], key=lambda item: (item["line_pct"], -item["lines_tot"], item["filename"]))
        if f["lines_tot"] > 0 and f["line_pct"] < 80.0
    ]
    if low_files:
        out.extend(
            [
                "",
                "<details>",
                f"<summary>Files below 80% line coverage ({len(low_files)} files)</summary>",
                "",
                "| File | Lines | Branches |",
                "| --- | ---: | ---: |",
            ]
        )
        for f in low_files[:40]:
            icon = _status_icon(f["line_pct"])
            out.append(
                f"| {icon} `{f['filename']}` | {f['line_pct']:.1f}% ({f['lines_cov']}/{f['lines_tot']}) | {f['branch_pct']:.1f}% |"
            )
        if len(low_files) > 40:
            out.append("")
            out.append(f"_Showing lowest 40 of {len(low_files)} files; see `{artifact_name}` for full details._")
        out.extend(["", "</details>"])

    out.append("")
    return "\n".join(out)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xml", required=True, type=Path, help="Path to gcovr Cobertura coverage.xml")
    parser.add_argument("--artifact-name", default="foundation-trixie-coverage", help="Uploaded artifact name")
    parser.add_argument(
        "--github-summary",
        default=os.environ.get("GITHUB_STEP_SUMMARY", ""),
        help="Path to GitHub step summary file (defaults to $GITHUB_STEP_SUMMARY)",
    )
    args = parser.parse_args()

    if not args.xml.is_file():
        print(f"[ERROR] Coverage XML not found: {args.xml}", file=sys.stderr)
        return 1

    data = parse_coverage(args.xml)
    print(
        f"Coverage summary: lines={data['line_pct']:.1f}% ({data['lines_covered']}/{data['lines_valid']}), "
        f"branches={data['branch_pct']:.1f}% ({data['branches_covered']}/{data['branches_valid']})"
    )

    artifact_name = os.environ.get("CI_ARTIFACT_NAME", "").strip() or args.artifact_name
    if args.github_summary:
        md = build_markdown(data, artifact_name)
        summary_path = Path(args.github_summary)
        summary_path.parent.mkdir(parents=True, exist_ok=True)
        with summary_path.open("a", encoding="utf-8") as fh:
            fh.write(md)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
