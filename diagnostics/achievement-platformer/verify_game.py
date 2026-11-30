#!/usr/bin/env python3
"""Run native FCEUmm and sample NES CPU RAM once per emulated frame."""
import argparse
from ctypes import (CDLL, CFUNCTYPE, POINTER, Structure, c_bool, c_char_p, c_int16,
                    c_size_t, c_uint, c_uint8, c_void_p, cast, pointer, string_at)
from pathlib import Path
import struct
import zlib

A, B, START, UP, DOWN, LEFT, RIGHT = 8, 0, 3, 4, 5, 6, 7


class Game(Structure):
    _fields_ = [("path", c_char_p), ("data", c_void_p), ("size", c_size_t),
                ("meta", c_char_p)]


class Console:
    def __init__(self, core, evaluator, rom):
        self.core = CDLL(str(core.resolve()))
        self.eval = CDLL(str(evaluator.resolve()))
        self.buttons = set()
        self.previous = None
        self.frame = 0
        self.unlocks = {}
        self.memory = []
        self.inputs = bytearray()
        self.pixels = None
        self.pixel_format = 0

        @CFUNCTYPE(c_bool, c_uint, c_void_p)
        def environment(command, value):
            if command == 10:
                self.pixel_format = cast(value, POINTER(c_uint))[0]
                return self.pixel_format in (0, 2)
            return command == 36

        @CFUNCTYPE(None, c_void_p, c_uint, c_uint, c_size_t)
        def video(data, width, height, pitch):
            if data and width and height and pitch >= width * 2:
                self.pixels = (width, height, pitch, string_at(data, height * pitch))

        @CFUNCTYPE(None, c_int16, c_int16)
        def audio(left, right):
            pass

        @CFUNCTYPE(c_size_t, c_void_p, c_size_t)
        def batch(data, frames):
            return frames

        @CFUNCTYPE(None)
        def poll():
            pass

        @CFUNCTYPE(c_int16, c_uint, c_uint, c_uint, c_uint)
        def input_state(port, device, index, button):
            return int(port == 0 and device == 1 and index == 0 and button in self.buttons)

        self.callbacks = (environment, video, audio, batch, poll, input_state)
        names = ("environment", "video_refresh", "audio_sample", "audio_sample_batch",
                 "input_poll", "input_state")
        for name, callback in zip(names, self.callbacks):
            getattr(self.core, "retro_set_" + name)(callback)
        self.core.retro_get_memory_data.restype = POINTER(c_uint8)
        self.core.retro_get_memory_size.restype = c_size_t
        self.core.retro_load_game.restype = c_bool
        self.core.retro_init()
        assert self.core.retro_load_game(pointer(Game(str(rom.resolve()).encode(), None, 0, None)))
        assert self.core.retro_get_memory_size(2) == 2048
        self.ram = self.core.retro_get_memory_data(2)
        self.eval.evaluator_tick.argtypes = [POINTER(c_uint8)]
        self.eval.evaluator_tick.restype = c_uint
        self.eval.evaluator_init()
        source = Path(__file__).resolve().parent.parent / "achievement-laboratory" / "original.def"
        for num, condition in enumerate(source.read_text().splitlines()[4:], 1):
            assert self.eval.evaluator_add(num, c_char_p(condition.encode())) == 0

    def step(self, frames=1, *buttons):
        self.buttons = set(buttons)
        for _ in range(frames):
            self.inputs.extend(struct.pack("<H", sum(1 << key for key in self.buttons)))
            self.core.retro_run()
            self.frame += 1
            ram = bytes(self.ram[:2048])
            self.memory.append(ram[16:25])
            current = (ram[16], ram[17], ram[18], ram[19], ram[20], ram[24])
            if current != self.previous:
                print(self.frame, "coins level health kills kill-pulse damage-pulse:", *current)
                self.previous = current
            mask = self.eval.evaluator_tick(self.ram)
            for i in range(6):
                if mask & (1 << i) and i + 1 not in self.unlocks:
                    self.unlocks[i + 1] = self.frame
                    print(f"rcheevos unlock {i + 1} at frame {self.frame}")
        return self.previous

    def screenshot(self, path):
        width, height, pitch, data = self.pixels
        rows = bytearray()
        for y in range(height):
            rows.append(0)
            for x in range(width):
                p, = struct.unpack_from("<H", data, y * pitch + x * 2)
                if self.pixel_format == 2:
                    rows.extend((255 * (p >> 11) // 31, 255 * ((p >> 5) & 63) // 63, 255 * (p & 31) // 31))
                else:
                    rows.extend((255 * ((p >> 10) & 31) // 31, 255 * ((p >> 5) & 31) // 31, 255 * (p & 31) // 31))
        def chunk(kind, payload):
            return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))
        path.write_bytes(b"\x89PNG\r\n\x1a\n"
                         + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                         + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))

    def close(self):
        self.eval.evaluator_close()
        self.core.retro_unload_game()
        self.core.retro_deinit()


def complete_trail(console, output):
    """Drive only controller input. Coordinates are observed, never written."""
    def press(button):
        console.step(1, button)
        console.step(1)

    def approach(x):
        if console.ram[32] == x:
            return
        direction = RIGHT if console.ram[32] < x else LEFT
        for _ in range(130):
            if (console.ram[32] >= x if direction == RIGHT else console.ram[32] <= x):
                return
            console.step(1, direction)
        raise AssertionError(f"player did not reach {x}")

    def defeat(enemy):
        approach(enemy - 16)
        previous = console.ram[19]
        press(B)
        assert console.ram[19] == previous + 1, (enemy, console.ram[32], console.ram[33])
        console.step(12)

    assert console.previous == (0, 1, 100, 0, 0, 0)
    press(START)
    console.step(6)
    assert console.ram[34] == 1 and console.ram[32] == 16
    press(A)
    assert console.ram[33] < 200, console.ram[33]
    console.step(33)
    assert console.ram[33] == 200
    press(START)
    console.step(14, RIGHT)
    assert console.ram[32] == 16 and console.previous == (0, 1, 100, 0, 0, 0)
    press(START)
    console.screenshot(output / "lantern-grove.png")
    def band(tile):
        return [console.ram[addr + 3] for addr in range(512, 768, 4)
                if console.ram[addr + 1] == tile]

    x = console.ram[32]
    far, near = band(0x85), band(0x86)
    assert len(far) == len(near) == 6
    approach(64)
    console.step(2)
    moved = console.ram[32]
    assert band(0x85) == [(pos - (moved // 4 - x // 4)) % 256 for pos in far]
    assert band(0x86) == [(pos - (moved // 2 - x // 2)) % 256 for pos in near]
    console.screenshot(output / "parallax.png")
    print("PASS far and near scenery move at distinct rates while the playfield stays fixed")
    defeat(83)
    defeat(145)
    assert 5 not in console.unlocks
    approach(198)
    assert console.ram[18] == 80
    approach(189)
    # Briefly face east without touching the enemy.
    console.step(1, RIGHT)
    press(B)
    assert console.ram[19] == 3 and 5 not in console.unlocks
    approach(216)
    assert console.ram[18] == 100 and console.ram[24] == 0
    approach(230)
    console.step(12, RIGHT)
    assert console.ram[17] == 2 and 3 in console.unlocks
    console.step(6)
    console.screenshot(output / "glass-catacombs.png")
    defeat(70)
    assert 5 not in console.unlocks
    defeat(125)
    assert {4, 5} <= console.unlocks.keys()
    defeat(208)
    approach(230)
    console.step(12, RIGHT)
    assert console.ram[17] == 3
    console.step(6)
    console.screenshot(output / "moonlit-keep.png")
    defeat(92)
    approach(98)
    assert console.ram[16] >= 20 and 6 in console.unlocks
    defeat(151)
    defeat(211)
    approach(230)
    console.step(12, RIGHT)
    assert console.ram[34] == 2
    console.step(4)
    console.screenshot(output / "complete.png")
    assert set(console.unlocks) == set(range(1, 7)), console.unlocks
    samples = [row for row in console.memory if row[1] in (1, 2, 3)]
    kills = damages = 0
    entered = [1]
    for before, after in zip(samples, samples[1:]):
        if before[1] != after[1]:
            entered.append(after[1])
        assert after[0] >= before[0] and after[3] >= before[3]
        if after[4]:
            assert after[4] == 1 and not before[4] and after[3] == before[3] + 1
            kills += 1
        else:
            assert after[3] == before[3]
        if after[8]:
            assert after[8] == 1 and not before[8] and after[2] < before[2]
            damages += 1
        else:
            assert after[2] >= before[2]
    assert entered == [1, 2, 3] and kills >= 5 and damages >= 1
    print(f"PASS trail complete: levels={entered}, {kills} individual deaths, {damages} damage pulses")


def check_game_over(console, output):
    console.step(1, START)
    console.step(7)
    # Walk into the first sentinel and remain within its collision rectangle.
    while console.ram[32] < 78:
        console.step(1, RIGHT)
    console.step(4 * 65 + 14)
    assert console.ram[34] == 3 and console.ram[18] == 0
    trace = console.memory
    pulses = [frame for frame, ram in enumerate(trace) if ram[8] == 1]
    assert len(pulses) == 5
    for frame, health in zip(pulses, (80, 60, 40, 20, 0)):
        assert trace[frame][2] == health and not trace[frame + 1][8]
        assert not trace[frame][4]
    console.screenshot(output / "trail-lost.png")
    console.step(1, START)
    console.step(7)
    assert console.previous == (0, 1, 100, 0, 0, 0)
    print("PASS fatal contact has one-frame damage and restart has no artificial events")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("core", "evaluator", "rom", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--steps", type=Path)
    parser.add_argument("--complete", action="store_true")
    parser.add_argument("--damage-test", action="store_true")
    args = parser.parse_args()
    header = args.rom.read_bytes()[:16]
    assert header[:4] == b"NES\x1a" and header[6] >> 4 == header[7] >> 4 == 0
    assert header[4] in (1, 2) and header[5] <= 1
    args.output.mkdir(parents=True, exist_ok=True)
    console = Console(args.core, args.evaluator, args.rom)
    try:
        console.step(45)
        console.screenshot(args.output / "title.png")
        if args.steps:
            keys = {name: value for name, value in globals().items() if name in
                    {"A", "B", "START", "UP", "DOWN", "LEFT", "RIGHT"}}
            for line in args.steps.read_text().splitlines():
                tokens = line.split("#", 1)[0].split()
                if not tokens:
                    continue
                if tokens[0] == "capture":
                    console.screenshot(args.output / (tokens[1] + ".png"))
                else:
                    console.step(int(tokens[0]), *(keys[token] for token in tokens[1:]))
            assert set(console.unlocks) == set(range(1, 7)), console.unlocks
        if args.complete:
            complete_trail(console, args.output)
        if args.damage_test:
            check_game_over(console, args.output)
        (args.output / "ram-abi.bin").write_bytes(b"".join(console.memory))
        (args.output / "joypad.bin").write_bytes(console.inputs)
    finally:
        console.close()


if __name__ == "__main__":
    main()
