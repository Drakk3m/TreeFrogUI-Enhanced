#!/usr/bin/env python3
"""Generate the original 8x8 NES type and sprites."""
import sys
from pathlib import Path

# Seven five-bit rows per glyph. Draw consistent vertical stems and
# continuous bars directly at the NES tile resolution.
glyphs = {
    "A": "ehhvhhh", "B": "uhhuhhu", "C": "ehggghe",
    "D": "shhhhhs", "E": "vgguggv", "F": "vgguggg",
    "G": "ehgnhhe", "H": "hhhvhhh", "I": "v44444v",
    "J": "7222iic", "K": "hikokih", "L": "ggggggv",
    "M": "hrrlhhh", "N": "hppljjh", "O": "ehhhhhe",
    "P": "uhhuggg", "Q": "ehhhlid", "R": "uhhukih",
    "S": "fgge11u", "T": "v444444", "U": "hhhhhhe", "V": "hhhaaa4",
    "W": "hhlllra", "X": "hha4ahh", "Y": "hha4444", "Z": "v1248gv",
    "0": "ehjlphe", "1": "4c4444e", "2": "eh1248v",
    "3": "uh16hhu", "4": "26aiv22", "5": "vggu11u", "6": "e8guhhe",
    "7": "v124888", "8": "ehhehhe", "9": "ehhf12e", "$": "4fge1u4",
}
tiles = bytearray(8192)
for char, rows in glyphs.items():
    assert len(rows) == 7
    for y, row in enumerate(rows):
        pattern = int(row, 32) << 2
        pattern |= pattern >> 1
        tiles[ord(char) * 16 + y] = pattern
        tiles[ord(char) * 16 + y + 8] = pattern

def tile(number, picture):
    for plane in range(2):
        for y, line in enumerate(picture.split()):
            assert len(line) == 8
            for x, value in enumerate(line):
                if int(value) & (1 << plane):
                    tiles[number * 16 + plane * 8 + y] |= 0x80 >> x

tile(1, """
00111000 01222100 01232100 00111000
01232100 01222210 01101100 01000100
""")
tile(2, """
00000000 00000003 00000033 20000330
22003300 02233000 00330000 03000000
""")
tile(3, """
00022000 00233200 02322320 02322320
02322320 02322320 00233200 00022000
""")
tile(4, """
01000010 01111110 12222221 12322321
12222221 12211221 01111110 11000011
""")
tile(5, """
00000000 02200220 23322332 23333332
02333320 00233200 00022000 00000000
""")
tile(6, """
22222200 21122200 21122000 22220000
20000000 20000000 20000000 20000000
""")
tile(0x81, """
33333333 22122212 22022202 12121212
11011110 11111111 10111011 11111111
""")
tile(0x82, """
33333333 32233223 22222222 01211210
00000000 00000000 00000000 00000000
""")
tile(0x83, """
00000000 00000000 00000000 00010000
00121000 00010000 00000000 00000000
""")
tile(0x84, """
01101110 01101110 00100110 01101110
01101110 01100110 01101110 00101100
""")
# Build the title plaque as a compact nametable tile map.
width, height = 128, 48
logo = [[0] * width for _ in range(height)]
for y in range(2, height - 2):
    for x in range(2, width - 2):
        if abs(x - width / 2) + abs(y - height / 2) > 82:
            continue
        logo[y][x] = 1 if x in (2, 3, 124, 125) or y in (2, 3, 44, 45) else 2
for text, top in (("TREASURE", 8), ("TRAIL", 27)):
    left = (width - (len(text) * 12 - 2)) // 2
    for index, char in enumerate(text):
        rows = glyphs[char]
        for y, row in enumerate(rows):
            for x in range(5):
                if int(row, 32) & (1 << (4 - x)):
                    for yy in range(2):
                        for xx in range(2):
                            logo[top + y * 2 + yy][left + index * 12 + x * 2 + xx] = 3
patterns, title_map = {}, bytearray()
for y in range(0, height, 8):
    for x in range(0, width, 8):
        pattern = " ".join("".join(map(str, row[x:x + 8])) for row in logo[y:y + 8])
        if pattern not in patterns:
            number = 0x90 + len(patterns)
            assert number <= 255
            tile(number, pattern)
            patterns[pattern] = number
        number = patterns[pattern]
        title_map.append(number)

tile(0x85, """
00000000 00000000 00000022 00002222
00222222 01112222 00000000 00000000
""")
tile(0x88, """
00000000 00000000 20000000 22222000
22222220 22221110 00000000 00000000
""")
tile(0x86, """
00001000 00012000 00122000 01222001
12222011 12222222 12022022 11011011
""")
tile(0x89, """
00100000 01210000 01221000 01222100
01222210 22222221 02202221 11011111
""")
Path(sys.argv[1]).write_bytes(tiles)
Path(sys.argv[2]).write_bytes(title_map)
