#!/usr/bin/env python3
"""Rewrite repo-relative Markdown links to Doxygen targets."""
import re
import sys
from pathlib import Path

DOC_PAGES = {
    "README.md": "README.md",
    "README.fr.md": "README.fr.md",
    "CLA.md": "CLA.md",
}

EXACT_REFS = {
    "src/driver/board/_EsploraBoard": "driver::board::EsploraBoard",
    "src/driver/chip/_MCP2221": "driver::chip::MCP2221",
    "src/driver/chip/_PCA9539": "driver::chip::PCA9539",
    "src/driver/chip/_PCA9633": "driver::chip::PCA9633",
    "src/driver/chip/_PCA9635": "driver::chip::PCA9635",
    "src/tools/statemachine_gen": "src/tools/statemachine_gen/main.cpp",
}

LINK_RE = re.compile(
    r"\[([^\]]+)\]\(((?:\./)?(?:src/[^)#\s]*|README(?:\.fr)?\.md|CLA\.md))\)"
)


def ns_to_html(ns: str) -> str:
    encoded = ns.replace("_", "__").replace("::", "_1_1")
    return f"namespace{encoded}.html"


def repl(match: re.Match[str]) -> str:
    label = match.group(1).replace("`", "").replace('"', '\\"')
    raw = match.group(2).removeprefix("./")
    if raw in DOC_PAGES:
        return f'@ref {DOC_PAGES[raw]} "{label}"'
    clean = raw.strip("/")
    if clean == "src":
        return f"[{label}](files.html)"
    if clean in EXACT_REFS:
        return f'@ref {EXACT_REFS[clean]} "{label}"'
    if "." in Path(clean).name:
        target = clean if clean.endswith(".md") else Path(clean).name
        return f'@ref {target} "{label}"'
    ns = clean.removeprefix("src/").replace("/", "::")
    return f"[{label}]({ns_to_html(ns)})"


text = Path(sys.argv[1]).read_text(encoding="utf-8")
sys.stdout.write(LINK_RE.sub(repl, text))
