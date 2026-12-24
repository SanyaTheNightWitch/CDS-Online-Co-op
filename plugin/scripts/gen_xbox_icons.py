"""Redraws the Xbox button icons in src/generated/game_icons.bin in the look of today's Xbox controller: dark buttons
with a thin rim, letters in their colours, white marks. Run after gen_game_icons.py:  python scripts/gen_xbox_icons.py
Needs nothing but Python. Shapes: assets/input-prompts/Xbox Series/Double (Kenney "Input Prompts", CC0), 128 px,
halved to the 64 px of the .bin (order: gen_game_icons.py; the 20 Xbox icons follow the 20 PlayStation ones).
"""
import math
import os
import struct
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "assets", "input-prompts", "Xbox Series", "Double")
BIN = os.path.join(ROOT, "src", "generated", "game_icons.bin")
N, SIZE, FIRST = 128, 64, 20
FILES = ["button_y", "button_b", "button_a", "button_x", "lt", "rt", "lb", "rb", "button_view", "ls", "rs", "button_menu",
         "dpad_up", "dpad_right", "dpad_down", "dpad_left", "dpad_horizontal", "dpad_vertical", "stick_l", "stick_r"]
COLOUR = {"button_y": (255, 200, 40), "button_b": (255, 82, 70), "button_a": (120, 214, 75), "button_x": (64, 164, 255)}
WHITE, RIM, TOP, BOTTOM = (255, 255, 255), (196, 202, 210), (58, 64, 73), (20, 23, 28)


def read_png(path):
    d = open(path, "rb").read()
    pos, idat, plte, trns = 8, b"", b"", b""
    while pos < len(d):
        n, kind = struct.unpack(">I4s", d[pos:pos + 8])
        body = d[pos + 8:pos + 8 + n]
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, lace = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        elif kind == b"PLTE":
            plte = body
        elif kind == b"tRNS":
            trns = body
        pos += 12 + n
    assert lace == 0 and (w, h) == (N, N), path
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    raw, bpp, stride = zlib.decompress(idat), max(1, ch * depth // 8), (w * ch * depth + 7) // 8
    prev, out = bytearray(stride), []
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b, c = prev[i], prev[i - bpp] if i >= bpp else 0
            if f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                add = a if pa <= pb and pa <= pc else b if pb <= pc else c
            else:
                add = (0, a, b, (a + b) // 2)[f]
            line[i] = (line[i] + add) & 255
        prev = line
        for x in range(w):
            if ctype == 3:
                i = line[x * depth // 8] >> (8 - depth - x * depth % 8) & ((1 << depth) - 1)
                out.append((*plte[i * 3:i * 3 + 3], trns[i] if i < len(trns) else 255))
            else:
                assert depth == 8, path
                p = line[x * ch:x * ch + ch]
                out.append({1: lambda: (p[0],) * 3 + (255,), 2: lambda: (p[0],) * 3 + (p[1],),
                            3: lambda: (*p, 255), 4: lambda: tuple(p)}[ch]())
    return out


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def draw(name):
    px = read_png(os.path.join(SRC, f"xbox_{name}.png"))
    alpha = [p[3] / 255 for p in px]
    # Outside: what can be reached from the corner through (nearly) clear pixels; everything else is the button's shape,
    # the clear parts inside it (letters, marks) are the glyph.
    outside, todo = [False] * (N * N), [0]
    outside[0] = True
    while todo:
        i = todo.pop()
        x, y = i % N, i // N
        for j in ([i - 1] if x else []) + ([i + 1] if x < N - 1 else []) + ([i - N] if y else []) + ([i + N] if y < N - 1 else []):
            if not outside[j] and alpha[j] < 0.98:
                outside[j] = True
                todo.append(j)
    shape = [alpha[i] if outside[i] else 1.0 for i in range(N * N)]
    circle = {(round(r * math.cos(k * math.pi / 12)), round(r * math.sin(k * math.pi / 12))) for k in range(24) for r in (4.5,)}

    def inner(i):   # the shape without its rim
        x, y = i % N, i // N
        return min(shape[(y + b) * N + x + a] if 0 <= x + a < N and 0 <= y + b < N else 0.0 for a, b in circle)

    out = []
    for i in range(N * N):
        if shape[i] <= 0:
            out.append((0, 0, 0, 0))
            continue
        r, g, b, _ = px[i]
        c = mix(TOP, BOTTOM, min(1, max(0, (i // N - 14) / (N - 28))))
        rim = COLOUR.get(name, RIM)
        c = mix(mix(rim, (0, 0, 0), 0.12), c, inner(i))
        if name.startswith("dpad"):
            c = mix(c, WHITE, max(0, min(1, (r - g) / 170)) if alpha[i] > 0 else 0)   # the pushed way
        elif not outside[i]:
            c = mix(c, COLOUR.get(name, WHITE), 1 - alpha[i])
        out.append((*c, shape[i]))
    data = bytearray()
    for y in range(0, N, 2):
        for x in range(0, N, 2):
            four = [out[(y + b) * N + x + a] for a in (0, 1) for b in (0, 1)]
            a = sum(p[3] for p in four)
            rgb = [round(sum(p[k] * p[3] for p in four) / a) if a else 0 for k in range(3)]
            data += bytes((rgb[2], rgb[1], rgb[0], round(a / 4 * 255)))
    return data


if __name__ == "__main__":
    blob = bytearray(open(BIN, "rb").read())
    each = SIZE * SIZE * 4
    for n, name in enumerate(FILES):
        blob[(FIRST + n) * each:(FIRST + n + 1) * each] = draw(name)
    open(BIN, "wb").write(blob)
    print(f"{len(FILES)} Xbox icons redrawn in {BIN}")
