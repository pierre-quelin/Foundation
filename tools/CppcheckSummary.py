#!/usr/bin/env python3
"""Summarize a Cppcheck XML v2 report to stdout and GitHub Actions Step Summary."""

from __future__ import annotations

import argparse
from collections import Counter
from pathlib import Path
import os
import sys
import xml.etree.ElementTree as ET

SEVERITY_ORDER = ("error", "warning", "performance", "portability", "style", "information")
SEVERITY_ICON = {
    "error": "🔴",
    "warning": "🟠",
    "performance": "⚡",
    "portability": "🧩",
    "style": "🎨",
    "information": "ℹ️",
}


def _rel_path(raw: str, root: Path) -> str:
    if not raw:
        return ""
    try:
        p = Path(raw)
        if p.is_absolute():
            return str(p.relative_to(root))
    except ValueError:
        pass
    return raw


def _escape_md(text: str) -> str:
    return text.replace("|", "\\|").replace("\n", " ").strip()


def parse_findings(xml_path: Path, root: Path) -> list[dict[str, str]]:
    tree = ET.parse(xml_path)
    findings: list[dict[str, str]] = []
    for err in tree.findall(".//error"):
        loc = err.find("location")
        file_path = _rel_path(loc.get("file", "") if loc is not None else "", root)
        line = loc.get("line", "") if loc is not None else ""
        findings.append(
            {
                "id": err.get("id", ""),
                "severity": err.get("severity", "unknown"),
                "msg": err.get("msg", ""),
                "file": file_path,
                "line": line,
            }
        )
    return findings


def build_markdown(findings: list[dict[str, str]], artifact_name: str) -> str:
    counts = Counter(f["severity"] for f in findings)
    total = len(findings)

    label = os.environ.get("CMAKE_PRESET", "").strip() or os.environ.get("BUILD_TARGET", "").strip()
    heading = f"## Cppcheck Static Analysis ({label})" if label else "## Cppcheck Static Analysis"
    lines: list[str] = [
        heading,
        "",
        f"Total findings: **{total}** (HTML report artifact: `{artifact_name}`)",
        "",
    ]

    if total > 0:
        lines.append("```mermaid")
        lines.append("pie showData")
        lines.append("    title Cppcheck Findings by Severity")
        for sev in SEVERITY_ORDER:
            if counts.get(sev, 0) > 0:
                lines.append(f'    "{sev}" : {counts[sev]}')
        for sev, count in sorted(counts.items()):
            if sev not in SEVERITY_ORDER and count > 0:
                lines.append(f'    "{sev}" : {count}')
        lines.append("```")
        lines.append("")

    lines.extend(
        [
            "| Severity | Count |",
            "| --- | ---: |",
        ]
    )
    for sev in SEVERITY_ORDER:
        icon = SEVERITY_ICON.get(sev, "•")
        lines.append(f"| {icon} `{sev}` | {counts.get(sev, 0)} |")
    for sev, count in sorted(counts.items()):
        if sev not in SEVERITY_ORDER:
            lines.append(f"| `{sev}` | {count} |")

    important = [f for f in findings if f["severity"] in ("error", "warning")]
    if important:
        lines.extend(
            [
                "",
                "### Errors & Warnings",
                "",
                "| Severity | Location | Rule | Message |",
                "| --- | --- | --- | --- |",
            ]
        )
        for f in important[:50]:
            icon = SEVERITY_ICON.get(f["severity"], "•")
            loc = f"{f['file']}:{f['line']}" if f["line"] else f["file"]
            lines.append(
                f"| {icon} `{f['severity']}` | `{_escape_md(loc)}` | `{_escape_md(f['id'])}` | {_escape_md(f['msg'])} |"
            )
        if len(important) > 50:
            lines.append("")
            lines.append(f"_Showing first 50 of {len(important)} errors/warnings; see `{artifact_name}` for full details._")

    other = [f for f in findings if f["severity"] not in ("error", "warning", "information")]
    if other:
        rule_counts = Counter((f["severity"], f["id"]) for f in other)
        lines.extend(
            [
                "",
                "<details>",
                f"<summary>Top style / performance / portability rules ({len(other)} findings)</summary>",
                "",
                "| Severity | Rule | Count |",
                "| --- | --- | ---: |",
            ]
        )
        for (sev, rule_id), count in rule_counts.most_common(25):
            icon = SEVERITY_ICON.get(sev, "•")
            lines.append(f"| {icon} `{sev}` | `{_escape_md(rule_id)}` | {count} |")
        lines.extend(["", "</details>"])

    lines.append("")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xml", required=True, type=Path, help="Path to cppcheck-result.xml")
    parser.add_argument("--root", default=Path.cwd(), type=Path, help="Repository root for relative paths")
    parser.add_argument("--artifact-name", default="foundation-trixie-cppcheck", help="Uploaded artifact name")
    parser.add_argument(
        "--github-summary",
        default=os.environ.get("GITHUB_STEP_SUMMARY", ""),
        help="Path to GitHub step summary file (defaults to $GITHUB_STEP_SUMMARY)",
    )
    args = parser.parse_args()

    if not args.xml.is_file():
        print(f"[ERROR] Cppcheck XML not found: {args.xml}", file=sys.stderr)
        return 1

    root = args.root.resolve()
    findings = parse_findings(args.xml, root)
    counts = Counter(f["severity"] for f in findings)

    summary_parts = [f"{sev}={counts.get(sev, 0)}" for sev in SEVERITY_ORDER if counts.get(sev, 0) > 0]
    print(f"Cppcheck summary (total={len(findings)}): " + (", ".join(summary_parts) if summary_parts else "clean"))

    artifact_name = os.environ.get("CI_ARTIFACT_NAME", "").strip() or args.artifact_name
    if args.github_summary:
        md = build_markdown(findings, artifact_name)
        summary_path = Path(args.github_summary)
        summary_path.parent.mkdir(parents=True, exist_ok=True)
        with summary_path.open("a", encoding="utf-8") as fh:
            fh.write(md)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
