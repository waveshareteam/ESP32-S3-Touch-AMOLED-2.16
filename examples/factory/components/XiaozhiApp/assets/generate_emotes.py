#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Waveshare
# SPDX-License-Identifier: Apache-2.0
"""Build a self-contained pixel kitten for ESP Emote Gen Player at 25 fps.

Run with Python 3.9+ and no extra dependencies. All artwork is drawn below.
The EAF table can share a picture between ticks, so blinks, holds and
breathing have independent timings without duplicating their pixel data.
"""
import argparse
from itertools import groupby
import json
from pathlib import Path
from struct import pack

# Each source pixel is a 4 x 4 square on the 160 x 160 canvas.
SIDE, BLOCK = 160, 32
COLORS = [
    0x000000, 0x282041, 0xF68933, 0xFFB340, 0xFFDA74, 0xFFE5B1,
    0xFFFAE1, 0xD95A30, 0xFF8486, 0xF94D73, 0x91FFF2, 0x2BB8D2,
    0xFFFFFF, 0xA53156, 0x69DEFF,
]
(BG, INK, AMBER, GOLD, SUN, MILK, WHITE, STRIPE, PINK, ROSE, AQUA,
 TEAL, LIGHT, SHADOW, SKY) = range(len(COLORS))
# An all-zero BGRA entry is transparent in EAF. The off-screen RGB565
# display clears to zero, so none of the visible ink may use pure black.
assert all(c & 0xf8fcf8 for c in COLORS[1:])
PALETTE = b"".join(pack("<I", 0 if i == BG else 0xff000000 | c)
                   for i, c in enumerate(COLORS)).ljust(1024, b"\0")
DURATION = {"idle": 75, "listening": 50, "thinking": 50, "speaking": 40,
            "happy": 50, "sad": 50, "angry": 40, "surprised": 40, "sleepy": 75}


def draw(mode, t):
    """Time is in 40 ms ticks. Draw the silhouette, then the expression."""
    image = [bytearray(40) for _ in range(40)]
    n = DURATION[mode]
    bob = int(n // 4 <= t < n * 3 // 4)
    if mode == "happy":
        bob = -int(4 <= t % 25 < 14) * 2
    elif mode == "speaking":
        bob = -int(3 <= t % 10 < 7)
    elif mode == "surprised":
        bob = -int(5 <= t < 25)
    elif mode == "angry":
        bob = int(8 <= t < 32)
    blink = mode in ("idle", "listening", "speaking", "sad") and 18 <= t <= 21
    glance = (1 if t < n // 2 else -1) if mode == "thinking" else 0

    def box(x, y, w, h, ink):
        y += bob
        assert 0 <= x <= 40 - w and 0 <= y <= 40 - h
        for row in image[y:y+h]:
            row[x:x+w] = bytes((ink,)) * w

    def span(y, left, color):
        box(left, y, 40 - left * 2, 1, color)

    def stamp(x, y, tile, color):
        for j, row in enumerate(tile):
            for i, c in enumerate(row):
                if c == '#':
                    box(x+i, y+j, 1, 1, color)

    # The inner ears rise independently when listening.
    for right in (False, True):
        lift = 0
        if mode == "listening":
            lift = -2 if (t + 25*right) % 50 < 14 else 0
        elif mode == "idle":
            lift = -int(right and 35 <= t < 41)
        elif mode in ("sleepy", "sad"):
            lift = 2
        elif mode == "thinking":
            lift = -int(right == (glance == 1))

        def ear(y, lo, hi, color):
            box(39-hi if right else lo, y+lift, hi-lo+1, 1, color)

        for j, hi in enumerate((9, 10, 11, 12, 13, 14, 15, 16, 17, 17, 17, 17)):
            lo = 7 if j == 0 else 6 if j < 4 else 5
            ear(4+j, lo, hi, SUN)
            if j >= 1:
                ear(4+j, lo+1, hi-1, GOLD)
            if j >= 3:
                ear(4+j, 8, hi-2, SHADOW if j == 3 else PINK)
            if j >= 6:
                ear(4+j, 9, hi-3, ROSE)

    # Main coat, warm bottom shading, striped tabby forehead.
    for y, inset in enumerate((15, 12, 10, 8, 6, 5, 4, 4, 3, 3, 3, 3,
                               2, 2, 3, 2, 3, 4, 5, 7, 10, 13, 16), 9):
        span(y, inset, AMBER if y > 21 else GOLD)
        if y < 13:
            span(y, inset, SUN)
        if 11 <= y < 25:
            span(y, inset+1, GOLD)
    for x, y, h in ((14,10,3), (18,9,5), (23,10,3)):
        box(x, y, 3 if x != 18 else 4, h, AMBER)
        box(x+1, y+1, 1 if x != 18 else 2, h, STRIPE)
    for x in (3,33):
        box(x, 19, 4, 1, STRIPE)
        box(x, 21, 4, 1, STRIPE)
    # White muzzle and whiskers.
    for y, inset in enumerate((18,16,14,12,10,8,6,7,10,13,16), 21):
        span(y, inset, WHITE if y < 29 else MILK)
    for x in (7,28):
        box(x, 23, 5, 2, PINK)
        box(x+1, 23, 2, 1, MILK)
    for x in (1,34):
        box(x, 24, 5, 1, INK)
    for x in (2,34):
        box(x, 26, 4, 1, INK)
    # Rounded, reflective eyes and eyelids.
    for right in (False, True):
        x = 24 if right else 10
        y = 17 - int(mode == "thinking") + int(mode == "sad")
        if blink or mode in ("sleepy", "happy"):
            if mode == "happy":
                stamp(x, y+1, (".####.", "######", "##..##"), INK)
            else:
                stamp(x, y+2, ("#....#", "######", ".####."), INK)
        else:
            if mode == "surprised":
                y -= 1
                box(x-1, y+1, 8, 6, LIGHT)
                box(x, y, 6, 8, LIGHT)
            x += glance
            box(x+1, y, 4, 6, INK)
            box(x, y+1, 6, 4, INK)
            box(x+1, y+4, 4, 2, TEAL)
            box(x+2, y+5, 2, 1, AQUA)
            box(x+1, y+1, 2, 2, LIGHT)
            box(x+4, y+3, 1, 1, LIGHT)
            if mode in ("angry", "sad"):
                for j in range(3):
                    rise = right == (mode == "angry")
                    box(x+j*2, y-2+(2-j if rise else j), 2, 2, INK)
        if mode == "sad" and right:
            drop = t // 7
            if drop < 6:
                stamp(x+2, y+5+drop, (".#.", "###", ".#."), SKY)

    # Nose and mouth. The open mouth is drawn with a separate tongue.
    box(18, 22, 4, 1, SHADOW)
    box(19, 23, 2, 1, SHADOW)
    if mode in ("speaking", "happy", "surprised"):
        h = (1, 2, 4, 3, 2, 1, 4, 5, 4, 2)[(t//2) % 10] if mode == "speaking" else 4
        w = 4 if mode == "surprised" else 6
        box(20-w//2, 24, w, h, INK)
        box(21-w//2, 24+h, w-2, 1, INK)
        if h >= 3:
            box(21-w//2, 23+h, w-2, 1, ROSE)
            box(21-w//2, 24+h, w-2, 1, PINK)
    elif mode in ("angry", "sad"):
        stamp(17, 25, (".####.", "#....#"), INK)
    elif mode in ("thinking", "listening"):
        box(19+glance, 25, 2, 2, INK)
    else:
        stamp(16, 24, ("#..##..#", ".##..##."), INK)

    # A tiny teal collar and two front paws.
    for y, left in enumerate((12, 10, 9, 8, 8, 9), 30):
        span(y, left, AMBER)
        span(y, left+3, WHITE)
    box(12, 30, 16, 3, TEAL)
    box(13, 30, 14, 1, AQUA)
    box(18, 31, 4, 4, STRIPE)
    box(19, 31, 2, 3, SUN)
    box(18, 32, 4, 1, GOLD)
    for x in (7,25):
        box(x+1, 31, 6, 5, MILK)
        box(x, 32, 8, 3, WHITE)
        box(x+2, 31, 4, 2, WHITE)
        for toe in (2,5):
            box(x+toe, 34, 1, 2, AMBER)

    # Nonverbal accents keep the corners free for the voice ring.
    if mode == "happy":
        stamp(17, 4 - (t//9)%3-bob, (".##.##.", "#######", ".#####.", "..###..", "...#..."), ROSE)
    if mode == "thinking":
        for i in range(1 + t//13):
            box(13+4*i, 4, 2, 2, AQUA if i == t//13 else SKY)
    if mode == "sleepy":
        bubble = t // 18
        box(23 + bubble, 23-bubble, 1+bubble, 1+bubble, SKY)
        box(23 + bubble, 23-bubble, 1, 1, LIGHT)
    if mode == "surprised":
        for x in (1, 34):
            stamp(x, 13-int(t < 20), ("..#..", "..#..", "#####", "..#..", "..#.."), AQUA)
    if mode == "angry":
        stamp(18, 3+int(t>20), (".#..#.", "##..##", "......", "##..##", ".#..#."), ROSE)
    return b''.join(b''.join(bytes((v,))*4 for v in row)*4 for row in image)


def rle(block):
    out = bytearray([0])  # EAF encoding type 0
    for index, values in groupby(block):
        count = len(list(values))
        while count:
            n = min(count, 255)
            out.extend((n, index))
            count -= n
    return bytes(out)


def frame(pixels):
    blocks = [rle(pixels[i:i+SIDE*BLOCK]) for i in range(0, len(pixels), SIDE*BLOCK)]
    header = pack("<2s6xBB4H", b"_S", 1, 8, SIDE, SIDE, len(blocks), BLOCK)
    return b"ZZ" + header + b"".join(pack("<I", len(b)) for b in blocks) + PALETTE + b"".join(blocks)


def clip(mode, count):
    table, data = bytearray(), bytearray()
    seen = {}
    for tick in range(count):
        pixels = draw(mode, tick)
        if pixels not in seen:
            f = frame(pixels)
            seen[pixels] = len(f), len(data)
            data += f
        table += pack("<II", *seen[pixels])
    payload = table + data
    return pack("<4sIII", b"\x89EAF", count, sum(payload), len(payload)) + payload


def build(out):
    out.mkdir(parents=True, exist_ok=True)
    index = [{"name": name, "file": name+".eaf", "x": 0, "y": 0, "loop": []} for name in DURATION]
    files = {"index.json": json.dumps(index, indent=2).encode("ascii")}
    (out/"index.json").write_bytes(files["index.json"])
    for name, count in DURATION.items():
        files[name+".eaf"] = clip(name, count)
    table, data = bytearray(), bytearray()
    for name, contents in files.items():
        table += pack("<20sIIHH", name.encode("ascii"), len(contents), len(data), 0, 0)
        data += b"ZZ" + contents
    payload = table + data
    header = pack("<4s5I8x", b"MMAP", 0x10000, 20, len(files), sum(payload) & 0xffff, len(payload))
    (out/"emote_assets.bin").write_bytes(header + payload)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, nargs="?", default=Path(__file__).parent)
    build(parser.parse_args().output)
