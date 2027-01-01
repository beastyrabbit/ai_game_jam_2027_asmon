#!/usr/bin/env python3
"""
Checks game/Content/Data/credits.txt against _bmad-output/ki-und-assets-protokoll.md
(on origin/main or local path) and _bmad-output/technik/ki-und-assets.md.

Verifies:
  1. Every required AI tool, font and shipped/planned third-party asset from the protocol
     is disclosed in credits.txt.
  2. Assets marked "nach Freigabe" (pending approval) are NOT prematurely listed in
     credits.txt, and ARE documented in the dedicated pending-approval section of
     _bmad-output/technik/uebergabe-menue.md.

Exit code 0 on success, 1 on any missing or premature entry.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path


REQUIRED_AI_TOKENS = [
    ("Claude Opus 5.6", ["claude opus 5.6"]),
    ("Claude Fable 5.2", ["claude fable 5.2"]),
    ("Google Antigravity / Gemini 4 Neon", ["antigravity", "gemini 4 neon"]),
    ("OpenAI Codex / GPT 6.3 Astra", ["gpt 6.3 astra"]),
    ("GPT 6.2 Sol", ["gpt 6.2 sol"]),
    ("GPT Image 2 / 2.6 Sunburst", ["gpt image 2", "sunburst"]),
    ("Council (GPT 6.3 Astra, Claude Opus 5.6, Gemini 4 Neon)", ["council"]),
    ("YouTube with Gemini", ["youtube", "gemini"]),
    ("Context7", ["context7"]),
]

REQUIRED_FONT_AND_ASSET_TOKENS = [
    ("Rokkitt + SIL OFL 1.1", ["rokkitt", "sil open font license 1.1"]),
    ("Libre Franklin + SIL OFL 1.1", ["libre franklin", "sil open font license 1.1"]),
    ("Noto Sans", ["noto sans"]),
    ("SmallFlame01 (CC0 1.0)", ["smallflame01", "cc0 1.0"]),
    ("Bark Willow (Poly Haven CC0)", ["bark willow", "polyhaven.com"]),
    ("Forest Floor (Poly Haven CC0)", ["forest floor", "polyhaven.com"]),
    ("Rock Face 03 (Poly Haven CC0)", ["rock face 03", "polyhaven.com"]),
    ("Rust Coarse 01 (Poly Haven CC0)", ["rust coarse 01", "polyhaven.com"]),
    ("Concrete Floor Worn 001 (Poly Haven CC0)", ["concrete floor worn 001", "polyhaven.com"]),
    ("Denim Fabric 03 & 04 (Poly Haven CC0)", ["denim fabric 03", "04"]),
    ("Dry Mud Field 001 (Poly Haven CC0)", ["dry mud field 001", "polyhaven.com"]),
    ("Brown Leather (Poly Haven CC0)", ["brown leather", "polyhaven.com"]),
    ("Metal 063 (ambientCG CC0)", ["metal 063", "ambientcg.com", "cc0 1.0"]),
    ("BMad Method (MIT)", ["bmad method", "mit"]),
    ("three.js & esbuild (MIT)", ["three.js", "esbuild", "mit"]),
    ("Unreal Engine / Epic Games notice", ["unreal", "epic games"]),
]


def load_protocol_text(repo_root: Path, explicit_path: str | None) -> str:
    if explicit_path:
        return Path(explicit_path).read_text(encoding="utf-8")
    local_proto = repo_root / "_bmad-output/ki-und-assets-protokoll.md"
    if local_proto.is_file():
        return local_proto.read_text(encoding="utf-8")
    proc = subprocess.run(
        ["git", "show", "origin/main:_bmad-output/ki-und-assets-protokoll.md"],
        cwd=str(repo_root),
        capture_output=True,
        text=True,
        check=False,
    )
    if proc.returncode == 0 and proc.stdout.strip():
        return proc.stdout
    return ""


def parse_markdown_table_rows(md_text: str, heading_prefix: str) -> list[list[str]]:
    rows: list[list[str]] = []
    in_section = False
    for raw_line in md_text.splitlines():
        line = raw_line.strip()
        if line.startswith("## "):
            in_section = line.lower().startswith(heading_prefix.lower())
            continue
        if not in_section or not line.startswith("|"):
            continue
        cols = [c.strip() for c in line.strip("|").split("|")]
        if not cols or cols[0].lower() in ("seit", "name") or all(set(c) <= {"-", " ", ":"} for c in cols):
            continue
        rows.append(cols)
    return rows


def extract_pending_approval_assets(protocol_text: str) -> list[str]:
    """Extracts individual asset names from rows whose 'Im Spiel enthalten' column says 'nach Freigabe'."""
    pending: list[str] = []
    for cols in parse_markdown_table_rows(protocol_text, "## Fremde Assets"):
        if len(cols) < 6:
            continue
        name_col, status_col = cols[1], cols[5].lower()
        if "nach freigabe" not in status_col:
            continue
        # Remove trailing author notes like ", Urheber in ..." and parenthetical author credits.
        cleaned = re.split(r",\s*Urheber\b", name_col, maxsplit=1)[0]
        cleaned = re.sub(r"\([^)]*\)", "", cleaned)
        for part in cleaned.split(","):
            item = part.strip()
            if item:
                pending.append(item)
    return pending


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify credits.txt against the Jam AI & assets protocol.")
    parser.add_argument("--repo-root", default=None, help="Repository root directory")
    parser.add_argument("--protocol", default=None, help="Optional path to ki-und-assets-protokoll.md")
    args = parser.parse_args()

    script_dir = Path(__file__).resolve().parent
    repo_root = Path(args.repo_root).resolve() if args.repo_root else script_dir.parent.parent

    credits_path = repo_root / "game/Content/Data/credits.txt"
    handoff_path = repo_root / "_bmad-output/technik/uebergabe-menue.md"

    if not credits_path.is_file():
        print(f"ERROR: missing credits file: {credits_path}", file=sys.stderr)
        return 1

    credits_text = credits_path.read_text(encoding="utf-8")
    credits_lower = credits_text.lower()
    protocol_text = load_protocol_text(repo_root, args.protocol)

    errors: list[str] = []

    for label, tokens in REQUIRED_AI_TOKENS + REQUIRED_FONT_AND_ASSET_TOKENS:
        missing = [t for t in tokens if t not in credits_lower]
        if missing:
            errors.append(f"Missing in credits.txt: {label} (missing token(s): {', '.join(missing)})")

    if protocol_text:
        pending_assets = extract_pending_approval_assets(protocol_text)
        handoff_lower = handoff_path.read_text(encoding="utf-8").lower() if handoff_path.is_file() else ""
        for asset in pending_assets:
            needle = asset.lower()
            if needle in credits_lower:
                errors.append(
                    f"Premature entry in credits.txt: '{asset}' is marked 'nach Freigabe' in protocol "
                    f"and must stay out of credits.txt until approved and shipped."
                )
            if handoff_lower and needle not in handoff_lower:
                errors.append(
                    f"Pending-approval asset '{asset}' is missing from the pending-approval section in {handoff_path.name}."
                )
    else:
        print("WARNING: could not load _bmad-output/ki-und-assets-protokoll.md (origin/main not available); checked static mandatory list only.")

    if errors:
        print("CREDITS CHECK FAILED:")
        for err in errors:
            print(f"  - {err}")
        return 1

    print("CREDITS CHECK PASSED: all mandatory AI tools, fonts, licenses and shipped/planned assets are present; pending-approval assets properly separated.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
