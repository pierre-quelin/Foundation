#!/usr/bin/env python3
"""Rewrite repo-relative Markdown links to Doxygen targets."""
import re
import shutil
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


def md_to_html(rel_md: str) -> str:
    stem = rel_md.removesuffix(".md")
    out = []
    for ch in stem:
        if ch == "_":
            out.append("__")
        elif ch == "/":
            out.append("_2")
        elif ch == ".":
            out.append("_8")
        elif "A" <= ch <= "Z":
            out.append("_" + ch.lower())
        else:
            out.append(ch)
    fallback = f"md_{''.join(out)}.html"
    html_dir = Path("doc/html")
    if html_dir.is_dir():
        if (html_dir / fallback).is_file():
            return fallback
        parent_token = Path(stem).parent.as_posix().lower()
        for candidate in sorted(html_dir.glob("md_*.html")):
            name = candidate.name
            is_fr = "_8fr" in name
            if is_fr != rel_md.endswith(".fr.md"):
                continue
            normalized = name.replace("_2", "/").replace("__", "_").replace("_", "").lower()
            if parent_token.replace("_", "").replace("/", "") in normalized:
                return name
    return fallback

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
        if clean.endswith(".md"):
            return f"[{label}]({md_to_html(clean)})"
        return f'@ref {Path(clean).name} "{label}"'
    ns = clean.removeprefix("src/").replace("/", "::")
    return f"[{label}]({ns_to_html(ns)})"


def rewrite_text(text: str) -> str:
    return LINK_RE.sub(repl, text)


def main(argv: list[str]) -> int:
    if len(argv) >= 2 and argv[1] == "--apply":
        for name in ("README.md", "README.fr.md"):
            p = Path(name)
            if p.is_file():
                bak = p.with_suffix(p.suffix + ".doxybak")
                shutil.copy2(p, bak)
                p.write_text(rewrite_text(p.read_text(encoding="utf-8")), encoding="utf-8")
        return 0
    if len(argv) >= 2 and argv[1] == "--restore":
        for name in ("README.md", "README.fr.md"):
            p = Path(name)
            bak = p.with_suffix(p.suffix + ".doxybak")
            if bak.is_file():
                shutil.move(str(bak), str(p))
        return 0
    sys.stdout.write(rewrite_text(Path(argv[1]).read_text(encoding="utf-8")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
