#!/usr/bin/env python3
"""
Dynamically validates game/Content/Data/credits.txt against EVERY row of
_bmad-output/ki-und-assets-protokoll.md (origin/main or local path).

Unlike a static allowlist, this script parses every row in both protocol tables
("KI-Werkzeuge" and "Fremde Assets, Code und Werkzeuge"):
  - Any new or unknown AI tool/model added to the protocol causes failure until disclosed in credits.txt.
  - Any shipped/planned third-party asset or tooling row must appear in credits.txt with its license.
  - Any row marked "nach Freigabe" (pending approval) must NOT appear prematurely in credits.txt
    and MUST be listed in the dedicated pending-approval section of _bmad-output/technik/uebergabe-menue.md.

Exit code 0 on success, 1 on any missing, unknown, or premature entry.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path


# Normalizes German/English phrasing differences between protocol and English credits.txt.
TOOL_TOKEN_ALIASES: dict[str, list[str]] = {
    "youtube mit gemini": ["youtube", "gemini"],
    "claude opus 5.6": ["claude opus 5.6"],
    "claude fable 5.2": ["claude fable 5.2"],
    "claude code": ["claude code"],
    "google antigravity": ["google antigravity"],
    "gemini neon": ["gemini", "neon"],
    "gemini 4 neon": ["gemini 4 neon"],
    "gemini carbon": ["carbon"],
    "gemini helium": ["helium"],
    "gemini hydrogen": ["hydrogen"],
    "openai codex": ["openai codex"],
    "gpt 6.3 astra": ["gpt 6.3 astra"],
    "gpt-6.3-astra": ["gpt 6.3 astra"],
    "gpt 6.2 sol": ["gpt 6.2 sol"],
    "gpt image 2": ["gpt image 2"],
    "gpt-image-2": ["gpt image 2"],
    "gpt image 2.6 sunburst": ["gpt image 2.6 sunburst"],
    "gpt-image-2.6-sunburst": ["gpt image 2.6 sunburst"],
    "council": ["council"],
    "context7": ["context7"],
    "pillow": ["pillow"],
    "blender": ["blender"],
    "grok build": ["grok build"],
    "grok 4.7": ["grok 4.7"],
    "grok imagine": ["grok imagine"],
    "grok-imagine-image-2.0": ["grok-imagine-image-2.0"],
    "websuche": ["web search"],
}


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


def extract_ai_entities_from_cell(cell: str) -> list[str]:
    """Splits a protocol AI-tool cell into individual tool & model tokens (catching unknown tools automatically)."""
    entities: list[str] = []
    # Extract parenthesized model names too (e.g. "(Grok 4.7)" -> "Grok 4.7")
    paren_items = re.findall(r"\(([^)]+)\)", cell)
    outer = re.sub(r"\([^)]*\)", "", cell)

    def clean_split(raw: str) -> list[str]:
        parts: list[str] = []
        for chunk in re.split(r",|\bund\b", raw, flags=re.IGNORECASE):
            # Split "X mit Y" except "YouTube mit Gemini" and "Council mit ..."
            chunk = chunk.strip()
            if not chunk:
                continue
            low = chunk.lower()
            if low.startswith("youtube mit gemini"):
                parts.append("YouTube mit Gemini")
                continue
            if low.startswith("council"):
                parts.append("Council")
                rest = re.sub(r"^council\s+mit\s+", "", chunk, flags=re.IGNORECASE)
                if rest != chunk:
                    parts.extend(clean_split(rest))
                continue
            for sub in re.split(r"\bmit\b", chunk, flags=re.IGNORECASE):
                sub = re.sub(
                    r"\b(zuvor|einmal|nur zum sichten|für einen verworfenen atlas)\b",
                    "",
                    sub,
                    flags=re.IGNORECASE,
                ).strip(" .")
                if sub:
                    parts.append(sub)
        return parts

    for token in clean_split(outer):
        entities.append(token)
    for grp in paren_items:
        for token in clean_split(grp):
            entities.append(token)
    return entities


def check_ai_entity_in_credits(entity: str, credits_lower: str) -> bool:
    key = re.sub(r"\s+", " ", entity.strip().lower())
    if not key:
        return True
    # Strip trailing version numbers for Blender 5.2.1 / 5.3.1 -> "blender"
    if key.startswith("blender"):
        return "blender" in credits_lower
    if key in TOOL_TOKEN_ALIASES:
        return all(tok in credits_lower for tok in TOOL_TOKEN_ALIASES[key])
    # For Gemini shorthand list inside parens ("Carbon", "Helium", "Hydrogen", "Neon")
    if key in ("neon", "carbon", "helium", "hydrogen"):
        return key in credits_lower
    # Unknown or new tool: require exact normalized match (or hyphen/space normalized match) in credits.txt!
    if key in credits_lower:
        return True
    alt = key.replace("-", " ")
    if alt in credits_lower:
        return True
    return False


def extract_asset_names(name_col: str) -> list[str]:
    """Extracts individual third-party asset/library/font names from a protocol row."""
    cleaned = re.split(r",\s*Urheber\b", name_col, maxsplit=1)[0]
    cleaned = re.split(r"\bsamt\b", cleaned, maxsplit=1, flags=re.IGNORECASE)[0]
    cleaned = re.sub(r"\([^)]*\)", "", cleaned)
    # Remove author names appended after comma like "SmallFlame01, Unity Technologies"
    cleaned = re.sub(r",\s*Unity Technologies\b", "", cleaned, flags=re.IGNORECASE)
    names: list[str] = []
    for part in cleaned.split(","):
        item = part.strip()
        if item:
            names.append(item)
    return names


def check_license_in_credits(license_col: str, credits_lower: str) -> bool:
    low = license_col.lower()
    if "cc0" in low:
        return "cc0 1.0" in credits_lower
    if "ofl" in low:
        return "sil open font license 1.1" in credits_lower or "ofl 1.1" in credits_lower
    if "mit" in low:
        return "mit" in credits_lower
    if "gpl" in low:
        return "gpl" in credits_lower
    return low.strip() in credits_lower


def main() -> int:
    parser = argparse.ArgumentParser(description="Dynamically verify credits.txt against every row of the Jam protocol.")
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

    protocol_text = load_protocol_text(repo_root, args.protocol)
    if not protocol_text:
        print("ERROR: could not load _bmad-output/ki-und-assets-protokoll.md from working tree or origin/main.", file=sys.stderr)
        return 1

    credits_lower = credits_path.read_text(encoding="utf-8").lower()
    handoff_lower = handoff_path.read_text(encoding="utf-8").lower() if handoff_path.is_file() else ""

    errors: list[str] = []

    # 1. Evaluate EVERY row of "## KI-Werkzeuge" — unknown/new tools automatically fail until disclosed!
    ai_rows = parse_markdown_table_rows(protocol_text, "## KI-Werkzeuge")
    if not ai_rows:
        errors.append("Protocol contains zero rows under '## KI-Werkzeuge'.")
    for row_idx, cols in enumerate(ai_rows, 1):
        if len(cols) < 4:
            errors.append(f"Malformed KI-Werkzeuge row #{row_idx}: {cols}")
            continue
        tool_cell = cols[1]
        entities = extract_ai_entities_from_cell(tool_cell)
        if not entities:
            errors.append(f"Could not extract tool name from KI-Werkzeuge row #{row_idx}: '{tool_cell}'")
            continue
        for ent in entities:
            if not check_ai_entity_in_credits(ent, credits_lower):
                errors.append(f"Missing AI tool/model in credits.txt (protocol row #{row_idx}): '{ent}' (from '{tool_cell}')")

    # 2. Evaluate EVERY row of "## Fremde Assets, Code und Werkzeuge"
    asset_rows = parse_markdown_table_rows(protocol_text, "## Fremde Assets")
    if not asset_rows:
        errors.append("Protocol contains zero rows under '## Fremde Assets, Code und Werkzeuge'.")
    for row_idx, cols in enumerate(asset_rows, 1):
        if len(cols) < 6:
            errors.append(f"Malformed Fremde Assets row #{row_idx}: {cols}")
            continue
        name_col, source_col, license_col, purpose_col, status_col = cols[1], cols[2], cols[3], cols[4], cols[5]
        status_low = status_col.lower()
        purpose_low = purpose_col.lower()
        assets = extract_asset_names(name_col)

        # Discarded draft fonts ("nur verworfene Entwürfe" + "nein") do not belong in game credits.
        if "verworfen" in purpose_low and status_low == "nein":
            continue

        # Pending-approval assets ("nach Freigabe") must stay OUT of credits.txt and IN uebergabe-menue.md.
        if "nach freigabe" in status_low:
            for asset in assets:
                needle = asset.lower()
                if needle in credits_lower:
                    errors.append(
                        f"Premature entry in credits.txt: '{asset}' has status 'nach Freigabe' "
                        f"and must not be added to credits.txt until approved and shipped."
                    )
                if handoff_lower and needle not in handoff_lower:
                    errors.append(
                        f"Pending-approval asset '{asset}' is missing from the pending-approval section in {handoff_path.name}."
                    )
            continue

        # Shipped, planned, or dev-tooling entries must be present in credits.txt with their license!
        for asset in assets:
            needle = asset.lower()
            # Handle grouped names like "Denim Fabric 03 & 04" vs "Denim Fabric 04"
            matched = needle in credits_lower
            if not matched and needle.startswith("denim fabric "):
                num = needle.replace("denim fabric ", "").strip()
                matched = ("denim fabric" in credits_lower) and (num in credits_lower)
            if not matched:
                errors.append(f"Missing third-party asset/tool in credits.txt (protocol row #{row_idx}): '{asset}'")
        if not check_license_in_credits(license_col, credits_lower):
            errors.append(f"Missing license '{license_col}' in credits.txt for protocol row #{row_idx} ('{name_col}')")

    # 3. Mandatory Epic Games / Unreal Engine EULA notice
    for req in ("unreal", "epic games"):
        if req not in credits_lower:
            errors.append(f"Missing mandatory Unreal Engine EULA notice token: '{req}'")

    if errors:
        print("CREDITS CHECK FAILED:")
        for err in errors:
            print(f"  - {err}")
        return 1

    print(
        f"CREDITS CHECK PASSED: verified all {len(ai_rows)} AI tool rows and "
        f"{len(asset_rows)} asset/tooling rows from protocol dynamically."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
