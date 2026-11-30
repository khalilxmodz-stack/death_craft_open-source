#!/usr/bin/env python3
"""Import a Minecraft-style texture archive into Death Craft's Android assets.

Usage:
    python3 tools/import_texture_pack.py /path/to/texture.zip

The source archive is deliberately not embedded in the public repository. This
script copies the pack's blocks/items/entity/gui folders and updates the game's
legacy atlas textures from known texture names.
"""
from __future__ import annotations

import json
import shutil
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ASSET_ROOT = ROOT / "app" / "src" / "main" / "assets" / "textures"
PACK_ROOT = ASSET_ROOT / "texture_pack"

# Existing atlas slots used by the renderer. Source paths are relative to the
# archive root, so both block and item art can be used by current game IDs.
ATLAS = {
    "grass_texture.png": "blocks/grass_top.png",
    "dirt_texture.png": "blocks/dirt.png",
    "stone_texture.png": "blocks/stone.png",
    "grass_tree_texture.png": "blocks/grass_side.tga",
    "water_texture.png": "blocks/water_still_grey.png",
    "tnt.png": "blocks/tnt_side.png",
    "sword.png": "items/iron_sword.png",
    "wood_tree_texture.png": "blocks/log_oak.png",
    "iron_texture.png": "items/iron_ingot.png",
    "iron_block_texture.png": "blocks/iron_block.png",
    "crafting_table_texture.png": "blocks/crafting_table_front.png",
    "stick_texture.png": "items/stick.png",
    "jump_button.png": "gui/controls/jump.png",
    "attack_button.png": "gui/controls/large_button.png",
    "place_button.png": "gui/controls/large_button_pressed.png",
    "planks_texture.png": "blocks/planks_oak.png",
}


def main() -> int:
    if len(sys.argv) != 2:
        print("Usage: python3 tools/import_texture_pack.py texture.zip", file=sys.stderr)
        return 2
    archive = Path(sys.argv[1]).expanduser()
    if not archive.is_file():
        print(f"Texture archive not found: {archive}", file=sys.stderr)
        return 2

    PACK_ROOT.mkdir(parents=True, exist_ok=True)
    imported: list[str] = []
    with zipfile.ZipFile(archive) as pack:
        members = [
            info for info in pack.infolist()
            if not info.is_dir()
            and info.filename.startswith(("blocks/", "items/", "entity/", "gui/"))
            and info.filename.lower().endswith((".png", ".tga"))
        ]
        for info in members:
            target = PACK_ROOT / info.filename
            target.parent.mkdir(parents=True, exist_ok=True)
            with pack.open(info) as source, target.open("wb") as output:
                shutil.copyfileobj(source, output)
            imported.append(info.filename)

        available = set(pack.namelist())
        missing = []
        for destination, source in ATLAS.items():
            if source not in available:
                missing.append(source)
                continue
            target = ASSET_ROOT / destination
            target.parent.mkdir(parents=True, exist_ok=True)
            data = pack.read(source)
            # Preserve original image bytes. stb_image detects PNG/TGA from data,
            # regardless of the destination extension used by the legacy atlas.
            target.write_bytes(data)

    manifest = {
        "source_archive": archive.name,
        "asset_count": len(imported),
        "folders": ["blocks", "items", "entity", "gui"],
        "atlas_mapping": ATLAS,
        "assets": sorted(imported),
    }
    (PACK_ROOT / "manifest.json").write_text(
        json.dumps(manifest, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    print(f"Imported {len(imported)} textures into {PACK_ROOT}")
    print(f"Updated {len(ATLAS) - len(missing)} legacy atlas slots")
    if missing:
        print("Missing archive textures:")
        for name in missing:
            print(f"  - {name}")
    print("Build the Android app again to package the imported assets.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
