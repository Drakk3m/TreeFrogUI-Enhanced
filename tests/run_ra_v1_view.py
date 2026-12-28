#!/usr/bin/env python3
"""Read the Milestone B gameplay-produced snapshots with the FrogUI reader."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile

fixture, recorded = map(Path, sys.argv[1:3])
command = sys.argv[3:]
lab = "roms/FC/r36sx_achievement_lab.nes"
with ZipFile(fixture / "reference-sd.zip") as archive:
    baseline = {n: archive.read(n) for n in archive.namelist() if not n.endswith("/") and "/progress/" not in n}
with ZipFile(recorded) as archive:
    phases = {phase: {n.split("/", 1)[1]: archive.read(n) for n in archive.namelist()
                      if n.startswith(phase + "/") and n.endswith(".json")}
              for phase in ("initial", "partial", "full")}


def run(name, files, expected, count=6, metadata="badges", path=lab, diagnostic=None):
    with tempfile.TemporaryDirectory(prefix="frogui-ra-v1-") as temporary:
        root = Path(temporary)
        for name_path, data in files.items():
            target = root / name_path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        result = subprocess.run(command + [str(root), str(root / path), str(expected),
                                str(count), metadata], capture_output=True, text=True, check=True)
        if diagnostic is not None:
            assert f"diagnostic={diagnostic} ordinary=-1" in result.stdout
        print(f"PASS {name}\n{result.stdout}", end="")


for name, total in (("initial", 0), ("partial", 2), ("full", 6)):
    run(name, baseline | phases[name], total, diagnostic=total)
run("missing progress", baseline, -1, diagnostic=-1)
latest = max(phases["full"], key=lambda name: json.loads(phases["full"][name])["payload"]["generation"])
other = next(name for name in phases["full"] if name != latest)
run("one corrupt slot", baseline | {latest: phases["full"][latest], other: b"corrupt"}, 6, diagnostic=6)
run("both corrupt slots", baseline | {latest: b"corrupt", other: b"corrupt"}, -1, diagnostic=-1)
run("missing optional metadata and badges",
    {name: data for name, data in baseline.items() if "/metadata/" not in name and "/assets/" not in name}
    | phases["full"], 6, metadata="fallback", diagnostic=6)
for field in ("profile", "variant", "revision"):
    data = json.loads(phases["full"][latest])
    scope = data["payload"]["scope"]
    if field == "profile":
        scope["profile_id"] = "deadbeef-dead-4eef-8ead-deadbeefdead"
    elif field == "variant":
        scope["content"]["sha256"] = "1" * 64
    else:
        scope["set"]["revision"] += 1
    data["sha256"] = hashlib.sha256(json.dumps(data["payload"], sort_keys=True,
                                     separators=(",", ":")).encode()).hexdigest()
    run("wrong " + field, baseline | {latest: json.dumps(data).encode()}, -1, diagnostic=-1)
run("no external package", {lab: baseline[lab]}, -2, diagnostic=-1)

# Presentation uses the same validated definition even when evaluation cannot
# admit its memory reads, and does not require a selected player.
definition = next(name for name in baseline if "/definitions/v1/" in name)
unsupported = json.loads(baseline[definition])
unsupported["payload"]["achievements"][0]["condition"] = "0xH2000=1"
unsupported["sha256"] = hashlib.sha256(json.dumps(
    unsupported["payload"], sort_keys=True, separators=(",", ":")).encode()).hexdigest()
run("unsupported condition and no player still show metadata",
    {name: data for name, data in baseline.items() if "/players/v1/" not in name}
    | {definition: json.dumps(unsupported).encode()}, -1, diagnostic=-1)

# New content, IDs and namespaces enter the same reader without registry edits.
def synthetic_game(namespace, ordinal):
    def encode(value):
        return json.dumps(value, sort_keys=True, separators=(",", ":")).encode()

    game = f"a0bc271a-fdad-4cbb-8fc9-a812f694ca1{ordinal}"
    rom_path = f"roms/FC/unregistered-{ordinal}.nes"
    rom = baseline[lab] + bytes([ordinal])
    content = {"console_id": 7, "method": "raw-sha256-v1",
               "sha256": hashlib.sha256(rom).hexdigest()}
    key = hashlib.sha256(encode(content)).hexdigest()
    set_key = {"namespace": namespace, "set_id": "first-edition", "revision": 1}
    achievement = f"first-light-{ordinal}"
    identity = {"game_id": game, "platform": "fc", "content": content, "rom_path": rom_path}
    executable = {"set": set_key, "game_id": game, "content": content,
                  "authorization": {"mode": "original-local", "license": "Test fixture",
                                    "provenance": "Original synthetic test"},
                  "requires": {"provider": "nes-system-ram-v1", "features": ["byte"]},
                  "achievements": [{"id": achievement, "condition": "0xH2000=1"}]}
    metadata = {"set": set_key, "game_id": game, "source": "original-local", "metadata_only": True,
                "achievements": [{"id": achievement, "title": "First light",
                                  "description": "Find a light.", "points": 4,
                                  "badge_sha256": "1" * 64}]}
    base = "cubegm/enhanced/ra"
    files = {
        rom_path: rom,
        f"{base}/identities/v1/{game}/{key}.json":
            encode({"kind": "identity", "version": 1, "payload": identity}),
        f"{base}/definitions/v1/{namespace}/first-edition/1/{key}.json":
            encode({"kind": "definition", "version": 1, "payload": executable,
                    "sha256": hashlib.sha256(encode(executable)).hexdigest()}),
        f"{base}/metadata/v1/{game}/{namespace}/first-edition/1.json":
            encode({"kind": "metadata", "version": 1, "payload": metadata}),
    }
    return files, rom_path


local, local_rom = synthetic_game("local.unregistered-author", 1)
diagnostic, diagnostic_rom = synthetic_game("diagnostic.unregistered-provider", 2)
for name, rom in (("local author", local_rom), ("diagnostic author", diagnostic_rom)):
    run(f"unknown {name} with missing badge and no player",
        local | diagnostic, -1, count=1, metadata="missing-badge", path=rom, diagnostic=-1)

unrelated_definition = next(name for name in diagnostic if "/definitions/v1/" in name)
run("malformed neighboring definition cannot hide the selected game",
    local | diagnostic | {unrelated_definition: b"{broken"}, -1, count=1,
    metadata="missing-badge", path=local_rom, diagnostic=-1)
