#!/usr/bin/env python3
"""Exercise the C metadata reader against the pinned Studio 88.3.26 export."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile

repo = Path(__file__).resolve().parent.parent
fixtures = repo / "docs/contracts/achievements/v1/fixtures"
with tempfile.TemporaryDirectory(prefix="studio-ra-") as temp:
    root = Path(temp)
    with zipfile.ZipFile(fixtures / "RA-02.1-Studio-88.3.26-Sanitized-Export.zip") as export:
        export.extractall(root)
    with zipfile.ZipFile(fixtures / "reference-sd.zip") as reference:
        rom = reference.read(next(path for path in reference.namelist() if path.endswith(".nes")))
    association = root / "cubegm/enhanced/ra/rom_identity.json"
    locator, row = next(iter(json.loads(association.read_text()).items()))
    assert row["platform"] == "FC" and locator == "roms/nes/audit.nes"
    content = root / locator
    content.parent.mkdir(parents=True)
    assert len(rom) == row["size"]
    content.write_bytes(rom)
    os.utime(content, ns=(row["mtime_ns"], row["mtime_ns"]))
    driver = root / "read.c"
    driver.write_text(r'''
#include "ra_game.h"
#include <assert.h>
#include <stdio.h>
int main(int argc, char **argv) {
    assert(argc == 3);
    RaGame game;
    assert(ra_game_read(argv[1], argv[2], "nes", &game));
    assert(game.console_id == 7 && game.game_id == 42 && game.achievement_count == 6);
    assert(!ra_game_read(argv[1], argv[2], "snes", &game));
    puts("PASS Studio 88.3.26 original metadata-only export");
}
''')
    cmd = ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
           "-no-pie", "-I", str(repo), str(driver), str(repo / "ra_game.c"), "-o", str(root / "check")]
    subprocess.run(cmd, check=True)
    subprocess.run([str(root / "check"), str(root), str(content)], check=True)
