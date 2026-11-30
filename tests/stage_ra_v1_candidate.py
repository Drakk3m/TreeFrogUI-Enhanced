#!/usr/bin/env python3
"""Stage the isolated overlay and separate second identity."""
import hashlib
import json
from pathlib import Path
import sys
from zipfile import ZIP_DEFLATED, ZipFile

root, frog, pico, diagnostic, pico_source, destination = (Path(item).resolve() for item in sys.argv[1:])
fixture = root / "docs/contracts/achievements/v1/fixtures"
target = destination / "candidate"
target.mkdir(parents=True, exist_ok=False)
original = "roms/FC/r36sx_achievement_lab.nes"
installed = "roms/nes/r36sx_achievement_lab.nes"


def record(path, data):
    out = target / path
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)


with ZipFile(fixture / "reference-sd.zip") as archive:
    for name in archive.namelist():
        if name.endswith("/") or "/progress/" in name:
            continue
        data = archive.read(name)
        if "/identities/" in name:
            document = json.loads(data)
            assert document["payload"]["rom_path"] == original
            document["payload"]["rom_path"] = installed
            data = (json.dumps(document, ensure_ascii=False, indent=2) + "\n").encode()
        record("sd-overlay/" + (name.replace("roms/FC/", "roms/nes/", 1) if name.startswith("roms/FC/") else name), data)

for path, source in (
    ("sd-overlay/cubegm/cores/frogui_libretro.so", frog),
    ("sd-overlay/cubegm/picoarch", pico),
    ("diagnostic/ra-seal-diag", diagnostic),
):
    record(path, source.read_bytes())

for name in ("harfbuzz", "sheenbidi"):
    record(f"licenses/{name}.LICENSE", (frog.parent / f"frogui_libretro.{name}.LICENSE").read_bytes())
record("licenses/utf8proc.LICENSE.md", (pico_source / "third-party/utf8proc/LICENSE.md").read_bytes())

cases = json.loads((fixture / "cases.json").read_text())
second = next(case for case in cases if case["name"] == "second-game-uncompiled")
for path, source in second["replace"].items():
    record("optional-second-identity/sd-overlay/" + path, (fixture / source).read_bytes())
record("core-override-line.txt", (
    "/mnt/sdcard/" + installed + "|/mnt/sdcard/cubegm/cores/fceumm_libretro.so\n"
).encode())
record("INSTALL.md", (root / "docs/RA-POC-01.3-TEST-CARD.md").read_bytes())
manifest = "".join(
    f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.relative_to(target).as_posix()}\n"
    for path in sorted(target.rglob("*")) if path.is_file()
)
record("SHA256SUMS", manifest.encode())
assert not any("/progress/" in path.as_posix() for path in target.rglob("*.json"))
with ZipFile(destination / "RA-POC-01.3-Integrated-Test-Card.zip", "w", ZIP_DEFLATED) as archive:
    for path in sorted(target.rglob("*")):
        if path.is_file():
            archive.write(path, path.relative_to(target))
    assert not archive.testzip()
