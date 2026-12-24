"""Small fixes to the game's own models, shipped as .binpatch files: only our bytes, never the game's.

Abrams (VHABRAMS_M1A1): four panels of the hull top are missing, so there is a hole behind and left of the turret. The
game's camo Abrams has them. Every corner is already a vertex of the plain model, so the fix only adds the missing
triangles (vertex numbers), to its strip (what the game draws) and its triangle list alike. The plugin applies it to the player's own copy (mods.cpp).

Handling (.DYN, text): the T-72 and T-62 get the Abrams' player speed, weight and balance, the BMPs the Bradley's.
Speed for the computer's drivers stays as it was.

.binpatch: "base <file>", "size <bytes>", "crc <crc32 hex>", then "@ <offset> <bytes deleted> <hex inserted or ->".
"""
import os
import struct
import zlib

# corners of the four panels, object space, cm
_A, _B, _C, _D = (31.4, 146.9, 111.9), (-133.5, 146.9, -20.6), (-93.3, 146.9, -136.9), (104.2, 146.5, -131.5)
_E, _F, _G = (103.1, 146.9, 96.0), (31.4, 165.3, 219.0), (115.1, 165.4, 178.9)
PANELS = [(_A, _B, _C), (_A, _C, _D), (_F, _E, _G), (_A, _E, _F)]


def abrams(kit_evo, base):
    """[(offset, deleted, inserted bytes)] for the plain Abrams' BODY."""
    r = kit_evo.Reader(base)
    node = kit_evo.read_node(r)
    assert node.name == "BODY"
    start = base.index(b"VBUF", base.index(b"VBUF") + 4)     # the second batch: VHAbrams01, the hull
    ver, ext, _fl, _mat, _tex, strip, nv, ns, nl = struct.unpack_from("<9I", base, start + 4)
    assert (ver, ext, nv, len(node.meshes)) == (ver, 0, 422, 2) and ver >= 2
    mesh = node.meshes[1]
    assert len(mesh.positions) == nv

    def vertex(p, side):
        hit = [i for i, q in enumerate(mesh.positions)
               if max(abs(a - b) for a, b in zip(p, q)) < 0.1 and mesh.normals[i][1] * side > 0.9]
        assert hit, p
        return hit[0]

    def rises(t):                                            # winding of (v1 - v0) x (v2 - v0): up or down
        a, b, c = t
        return (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2])

    # which winding do the model's own top faces have?
    votes = 0
    for t in mesh.triangles:
        ny = sum(mesh.normals[i][1] for i in t) / 3
        if abs(ny) > 0.8:
            votes += 1 if rises([mesh.positions[i] for i in t]) * ny > 0 else -1
    assert abs(votes) > 20
    new = []
    for t in PANELS:
        for side in (1, -1):                                 # both sides, as the game's own panels
            order = t if rises(t) * side * votes > 0 else (t[0], t[2], t[1])
            new += [vertex(p, side) for p in order]
    end = start + 4 + 40 + nv * 36 + (ns * 2 if strip else 0) + nl * 2
    assert base[end:end + 4] == b"VSTP"
    # the strip: joined on with repeated vertices; a triangle must start on an even place to keep its winding
    first = start + 4 + 40 + nv * 36
    last = struct.unpack_from("<H", base, first + ns * 2 - 2)[0]
    more = []
    for i in range(0, len(new), 3):
        more += [last, new[i]] + ([new[i]] if (ns + len(more) + 2) % 2 else []) + new[i:i + 3]
        last = new[i + 2]
    vbpl = base.index(b"VBPL", end)                          # one entry per strip triangle, all 0
    assert struct.unpack_from("<I", base, vbpl + 4)[0] == ns - 2
    return [(start + 4 + 28, 8, struct.pack("<2I", ns + len(more), nl + len(new))),
            (first + ns * 2, 0, struct.pack("<%dH" % len(more), *more)),
            (end, 0, struct.pack("<%dH" % len(new), *new)),
            (vbpl + 4, 4, struct.pack("<I", ns - 2 + len(more))),
            (vbpl + 8 + 4 * (ns - 2), 0, b"\0" * (4 * len(more)))]


# player's speed, weight, box the weight is spread over (cm), balance point (cm) - FUN_00512ed0
HANDLING = {"T72M1": (5.5, 120, (200, 100, 500), (0, 85, 0)), "T62_IRAQTANK": (5.5, 120, (200, 100, 500), (0, 85, 0)),
            "BMP1": (6, 90, (503.2, 350, 600), (0, 100, 0)), "BMP2": (6, 90, (503.2, 350, 600), (0, 100, 0))}


def handling(base, speed, weight, box, balance):
    """version type / speed [player's speed, version 2 on; else twice the first] / wheel, weight / box, balance, ..."""
    import re
    t = [(m.start(), m.end(), m.group()) for m in re.finditer(rb"\S+", base[:400])]
    num = lambda v: b"%f" % v  # noqa: E731
    out, i = [], 3
    if t[0][2] == b"1":
        out += [(t[0][0], 1, b"2"), (t[2][1], 0, b" " + num(speed))]
    else:
        out.append((t[3][0], t[3][1] - t[3][0], num(speed)))
        i = 4
    for k, v in enumerate((weight, *box, *balance)):
        a, b, _ = t[i + 1 + k]
        out.append((a, b - a, num(v)))
    return out


def apply(base, hunks):
    out, at = b"", 0
    for off, cut, ins in hunks:
        out += base[at:off] + ins
        at = off + cut
    return out + base[at:]


def write(base, name, folder, hunks):
    text = "base %s\nsize %d\ncrc %08x\n" % (name, len(base), zlib.crc32(base))
    text += "".join("@ %d %d %s\n" % (o, d, i.hex() or "-") for o, d, i in hunks)
    with open(os.path.join(folder, name.rsplit(".", 1)[0] + ".binpatch"), "w", newline="\n") as f:
        f.write(text)
    return apply(base, hunks)


def hide(base):
    """Draws nothing of a one-piece model, but keeps it solid (collision is stored apart): every strip corner = vertex 0."""
    start = base.index(b"VBUF")
    nv, ns = struct.unpack_from("<2I", base, start + 4 + 24)
    return [(start + 4 + 40 + nv * 36, ns * 2, b"\0" * (ns * 2))]


def write_all(evo, data, folder):
    """All fixes from the extracted archives in `data` into the mod folder."""
    def game_file(name):
        for d in sorted(os.listdir(data)):
            p = os.path.join(data, d, name)
            if os.path.exists(p):
                with open(p, "rb") as f:
                    return f.read()
        raise FileNotFoundError(name)

    base = game_file("VHABRAMS_M1A1.EVO")
    out = {"VHABRAMS_M1A1.EVO": write(base, "VHABRAMS_M1A1.EVO", folder, abrams(evo, base))}
    base = game_file("BH_BODGEPLATE.EVO")                    # bare blue plate in the air at Mission 1's landing zone
    out["BH_BODGEPLATE.EVO"] = write(base, "BH_BODGEPLATE.EVO", folder, hide(base))
    for model, values in HANDLING.items():
        name = model + ".DYN"
        base = game_file(name)
        out[name] = write(base, name, folder, handling(base, *values))
    return out
