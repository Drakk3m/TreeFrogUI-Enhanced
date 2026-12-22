#!/usr/bin/env python3
"""Build an isolated v1 fixture from the actual ROM and original badges."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
from zipfile import ZipFile
import zlib

HERE = Path(__file__).resolve().parent
CONTRACT = HERE.parents[1] / "docs/contracts/achievements/v1"
sys.path.insert(0, str(CONTRACT / "tools"))
from validate import SD_ROOT, digest  # noqa: E402

GAME = "6c62ffec-a74b-4c3a-99ca-918a46bca0f1"
PROFILE = "d39223e5-33a8-41d1-87e8-1d6093541831"
SET = {"namespace": "diagnostic.r36sx-platformer", "set_id": "nes-treasure-trail", "revision": 1}
FEATURES = ["byte", "delta", "hitcount", "measured", "reset-if"]
ROM_NAME = "r36sx_treasure_trail.nes"


def badge(index):
    """Small hand-drawn pictograms on colored enamel."""
    patterns = [
        ("..####..", ".######.", "###..###", "###.#.##", "###.#.##", "###..###", ".######.", "..####.."),
        (".####...", "######..", "##..####", "##.#####", ".###..##", "..##..##", "..######", "...####."),
        ("####....", "#..##...", "#...####", "#..##..#", "####...#", "#....#.#", "#......#", "########"),
        ("......##", ".....###", "....###.", "#..###..", ".####...", "..##....", ".####...", "##..##.."),
        ("..####..", ".######.", "########", "###..###", "###..###", ".######.", "..####..", "...##..."),
        ("...##...", "#..##..#", "########", ".######.", "..####..", "...##...", "...##...", ".######."),
    ]
    colors = [(255, 207, 76), (255, 157, 87), (92, 223, 205),
              (255, 99, 102), (124, 191, 255), (249, 184, 255)]
    art = patterns[index]
    rows = bytearray()
    for y in range(32):
        rows.append(0)
        for x in range(32):
            if (x - 15.5) ** 2 + (y - 15.5) ** 2 > 15 ** 2:
                rows.extend((0, 0, 0, 0))
            elif (x - 15.5) ** 2 + (y - 15.5) ** 2 > 13.5 ** 2:
                rows.extend((*colors[index], 255))
            elif 8 <= x < 24 and 8 <= y < 24 and art[(y - 8) // 2][(x - 8) // 2] == "#":
                rows.extend((*colors[index], 255))
            else:
                rows.extend((26, 30, 60, 255))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 32, 32, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--layout", choices=("treefrogui", "cubegm"), default="treefrogui")
    parser.add_argument("--bundled", action="store_true", help="omit test player and capability")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=False)
    lab = HERE.parent / "achievement-laboratory"
    original = (lab / "original.def").read_text().splitlines()
    rom = args.rom.read_bytes()
    sha = hashlib.sha256(rom).hexdigest()
    assert sha not in (original[3], (lab / "readable.def").read_text().splitlines()[3])
    conditions = original[4:]
    metadata = json.loads((lab / "metadata-example.json").read_text())["achievements"]
    assert len(conditions) == len(metadata) == 6 and sum(row["points"] for row in metadata) == 36
    content = {"console_id": 7, "method": "raw-sha256-v1", "sha256": sha}
    key = digest(content)
    path = ("roms/FC/" if args.layout == "treefrogui" else "FC/") + ROM_NAME

    def put(relative, data):
        target = args.out / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)

    def document(kind, relative, payload):
        obj = {"kind": kind, "version": 1, "payload": payload}
        if kind == "definition":
            obj["sha256"] = digest(payload)
        put(SD_ROOT / relative, (json.dumps(obj, indent=2) + "\n").encode())

    put(path, rom)
    document("identity", f"identities/v1/{GAME}/{key}.json",
             {"game_id": GAME, "platform": "fc", "content": content, "rom_path": path})
    document("definition", f"definitions/v1/{SET['namespace']}/{SET['set_id']}/1/{key}.json",
             {"set": SET, "game_id": GAME, "content": content,
              "authorization": {"mode": "original-local", "license": "Project-authored diagnostic fixture",
                                "provenance": "Original R36SX Treasure Trail fixture"},
              "requires": {"provider": "nes-system-ram-v1", "features": FEATURES},
              "achievements": [{"id": str(i + 1), "condition": cond} for i, cond in enumerate(conditions)]})
    rows = []
    for i, entry in enumerate(metadata):
        icon = badge(i)
        digest_hex = hashlib.sha256(icon).hexdigest()
        put(SD_ROOT / f"assets/v1/{digest_hex}.png", icon)
        rows.append({"id": str(i + 1), "title": entry["title"], "description": entry["description"],
                     "points": entry["points"], "badge_sha256": digest_hex})
    document("metadata", f"metadata/v1/{GAME}/{SET['namespace']}/{SET['set_id']}/1.json",
             {"set": SET, "game_id": GAME, "source": "original-local",
              "metadata_only": True, "achievements": rows})
    if not args.bundled:
        document("profile", f"players/v1/{PROFILE}.json", {"profile_id": PROFILE, "display_name": "Trail Test Player"})
        document("selection", "players/v1/selected.json", {"profile_id": PROFILE})
        with ZipFile(CONTRACT / "fixtures/reference-sd.zip") as reference:
            capability, = [name for name in reference.namelist() if "/capabilities/" in name]
            put(capability, reference.read(capability))
    manifest = "".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(args.out).as_posix()}\n"
                       for p in sorted(args.out.rglob("*")) if p.is_file())
    put("SHA256SUMS", manifest.encode())
    print(f"{sha}  {path}")


if __name__ == "__main__":
    main()
