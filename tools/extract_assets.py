#!/usr/bin/env python3
"""Extract missing US assets without replacing compatible project edits."""
from collections import defaultdict
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from detect_baseroms import get_rom_candidates

LOCAL_ASSETS = Path(".assets-local.txt")
ASSET_VERSION = 8

envmap_table = {
    "actors/mario/mario_metal.rgba16.png",
    "actors/mario_cap/mario_cap_metal.rgba16.png",
    "actors/star/star_surface.rgba16.png",
    "actors/water_bubble/water_bubble.rgba16.png",
    "actors/water_ring/water_ring.rgba16.png",
    "levels/castle_inside/29.rgba16.png",
    "levels/castle_inside/30.rgba16.png",
    "levels/hmc/7.rgba16.png",
    "levels/castle_inside/16.ia16.png",
    "levels/cotmc/2.rgba16.png",
}


def asset_needs_update(asset, version):
    if version <= 7 and asset in envmap_table:
        return True
    if version <= 6 and asset in (
        "actors/king_bobomb/king_bob-omb_eyes.rgba16.png",
        "actors/king_bobomb/king_bob-omb_hand.rgba16.png",
    ):
        return True
    if version <= 5 and asset == "textures/spooky/bbh_textures.00800.rgba16.png":
        return True
    if version <= 4 and asset in (
        "textures/mountain/ttm_textures.01800.rgba16.png",
        "textures/mountain/ttm_textures.05800.rgba16.png",
    ):
        return True
    if version <= 3 and asset == "textures/cave/hmc_textures.01800.rgba16.png":
        return True
    if version <= 2 and asset == "textures/inside/inside_castle_textures.09000.rgba16.png":
        return True
    if version <= 1 and asset.endswith(".m64"):
        return True
    if version <= 0 and asset.endswith(".aiff"):
        return True
    return False


def local_assets():
    # Without an extraction record, existing files can be version-controlled edits.
    try:
        with LOCAL_ASSETS.open() as source:
            source.readline()
            version = int(source.readline())
            return version, {line.strip() for line in source if line.strip()}
    except (FileNotFoundError, ValueError):
        return None, set()


def remove_assets(names):
    # Older extraction records include retired regional assets. A file since added
    # to source control must survive both automatic retirement and make distclean.
    if not names:
        return
    if Path(".git").exists():
        tracked = subprocess.check_output(["git", "ls-files", "-z"])
        names = names.difference(os.fsdecode(tracked).split("\0"))
    for name in sorted(names):
        path = Path(name)
        if (path.is_absolute() or ".." in path.parts or len(path.parts) < 2
                or path.parts[0] not in {"actors", "assets", "levels", "sound", "textures"}
                or path.suffix not in {".bin", ".m64", ".png", ".aiff"}
                or any(parent.is_symlink() for parent in path.parents)):
            raise ValueError(f"invalid extracted asset path {name!r}")
        try:
            path.unlink()
        except FileNotFoundError:
            continue
        print("deleting", name)
        try:
            os.removedirs(path.parent)
        except OSError:
            pass  # Other files still use the directory.


def extract_png(asset, dimensions, raw, output):
    if asset.startswith(("textures/skyboxes/", "levels/ending/cake")):
        image_type = "sky" if asset.startswith("textures/skyboxes/") else "cake"
        subprocess.run(["./tools/skyconv", "--type", image_type, "--combine", raw, output], check=True)
    else:
        width, height = dimensions
        image_format = asset.split(".")[-2]
        rotate = "true" if asset in envmap_table else "false"
        subprocess.run([
            "./tools/n64graphics", "-e", raw, "-g", output, "-f", image_format,
            "-w", str(width), "-h", str(height), "-r", rotate,
        ], check=True)


def extract(rom, asset_map, pending, temporary):
    make = "mingw32-make" if os.name == "nt" else "make"
    tools = ["n64graphics", "skyconv", "mio0", "aifc_decode"]
    if os.name == "nt":
        tools = [tool + ".exe" for tool in tools]
    subprocess.check_call([make, "-s", "-C", "tools/", *tools])

    # Decode each MIO0 block once. Sound samples are indexed by bank entry.
    groups = defaultdict(list)
    for asset in pending:
        *dimensions, size, locations = asset_map[asset]
        position = locations["us"]
        block = position[0] if len(position) > 1 else None
        groups[block].append((asset, position[-1], size, dimensions))

    raw = temporary / "pixels"
    for block, assets in sorted(groups.items(), key=lambda item: item[1][0][0]):
        if block == "@sound":
            command = [sys.executable, "tools/disassemble_sound.py", rom]
            for name in ("ctl", "tbl"):
                size, offsets = asset_map["@sound " + name + " us"]
                command.extend([str(offsets["us"][0]), str(size)])
            command.append("--only-samples")
            for asset, index, _, _ in assets:
                print("extracting", asset)
                command.append(f"{temporary / asset}:{index}")
            subprocess.run(command, check=True)
            continue

        if block is None:
            image = Path(rom).read_bytes()
        else:
            image = subprocess.run(
                ["./tools/mio0", "-d", "-o", str(block), rom, "-"],
                check=True, stdout=subprocess.PIPE,
            ).stdout
        for asset, offset, size, dimensions in assets:
            print("extracting", asset)
            data = image[offset:offset + size]
            if len(data) != size:
                raise ValueError(f"{asset}: expected {size} bytes, got {len(data)}")
            target = temporary / asset
            target.parent.mkdir(parents=True, exist_ok=True)
            if asset.endswith(".png"):
                raw.write_bytes(data)
                extract_png(asset, dimensions, raw, target)
            else:
                target.write_bytes(data)

    # A failed tool or missing sample must not look like a completed extraction
    # on the next build. Check every output before replacing any existing files.
    for asset in pending:
        output = temporary / asset
        if not output.is_file() or output.stat().st_size == 0:
            raise ValueError(f"{asset}: extractor produced no output")
    for asset in pending:
        Path(asset).parent.mkdir(parents=True, exist_ok=True)
        (temporary / asset).replace(asset)


def main():
    args = sys.argv[1:]
    if args in (["--help"], ["-h"]) or args not in ([], ["us"], ["--clean"]):
        print(f"Usage: {sys.argv[0]} [us | --clean]")
        print("Extract US assets from this folder or the HackerSM64 data directory.")
        sys.exit(0 if args in (["--help"], ["-h"]) else 1)

    asset_map = json.loads(Path("assets/manifest.json").read_text())
    assets = {name for name, data in asset_map.items() if not name.startswith("@") and "us" in data[-1]}
    version, previous = local_assets()
    if args == ["--clean"]:
        remove_assets(assets | previous)
        LOCAL_ASSETS.unlink(missing_ok=True)
        sys.exit(0)

    pending = sorted(asset for asset in assets if not Path(asset).is_file()
                     or (version is not None and asset_needs_update(asset, version)))
    if not pending and version == ASSET_VERSION:
        return

    # Stage outputs on the same filesystem as the project, including the file list.
    Path("build").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".extract-", dir="build") as directory:
        temporary = Path(directory)
        if pending:
            rom = get_rom_candidates().get("us")
            if not rom:
                sys.exit("No matching US ROM found. See docs/building.md for the required SHA-1.")
            extract(rom, asset_map, pending, temporary)
        remove_assets(previous - assets)
        record = temporary / LOCAL_ASSETS
        record.write_text("\n".join([
            "# This file tracks the assets currently extracted by tools/extract_assets.py.",
            str(ASSET_VERSION), *sorted(assets), "",
        ]))
        record.replace(LOCAL_ASSETS)


if __name__ == "__main__":
    main()
    from reconstruct_rom_arrays import reconstruct
    from reconstruct_audio import reconstruct as reconstruct_audio

    reconstruct()
    reconstruct_audio(Path.cwd())
