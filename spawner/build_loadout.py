"""Build the Open Loadout mod: every hand weapon of the game on the briefing's SQUAD tab, in every mission.

A .weapon file with only a game weapon's id makes DesertStormFix offer it. Its model, textures and animations must be
loadable in the mission, so the ones some missions lack are listed in a .uses file: DesertStormFix takes them from the
player's own install. No game files are shipped.

  python build_loadout.py --kit <PivotalModKit folder> --data <extracted archives> --game <game folder>
"""
import argparse
import hashlib
import os
import re
import sys

MOD = "OpenLoadout"
KINDS = {"PISTOL", "ANTI TANK", "GRENADE", "SMOKE GRENADE", "ASSAULT RIFLE", "MACHINE GUN", "SHOTGUN", "SNIPER RIFLE",
         "SUB-MACHINE GUN", "GRENADE LAUNCH/RIFLE",
         "C4 CHARGE"}                                             # C4 and the mines: the special slots
MOUNTED = {"US_WPN_M2HB", "IR_WPN_TRIPOD_NSV", "IR_WPN_NSV",      # hand weapon names, but fixed or vehicle guns
           "US_WPN_MP_C4", "US_WPN_MineAntiTank_Small"}           # second copies of the C4 and the anti-tank mine
ANIM_WORDS = ("LAW", "SMG", "SHOTGUN", "PISTOL", "C4", "DETONAT", "MINE")


def weapons(data):
    """Weaps.txt rows of what a soldier can carry (an inventory picture, no vehicle gun)."""
    with open(os.path.join(data, "catalog", "WEAPS.TXT"), encoding="latin-1") as f:
        rows = [l.rstrip("\r\n").split(",") for l in f]
    return [r for r in rows if len(r) > 63 and r[0][:7] in ("US_WPN_", "IR_WPN_") and r[4] != "-1" and r[5] in KINDS
            and r[0] not in MOUNTED]


def main():
    ap = argparse.ArgumentParser()
    for n in ("kit", "data", "game", "dlls"):
        ap.add_argument("--" + n, required=n != "dlls")
    a = ap.parse_args()
    sys.path.insert(0, a.kit)
    from conflict_ds_tools import evo
    levels = sorted(l for l in os.listdir(a.data) if re.match(r"(mission|training)\d", l))
    files = {l: {f.upper() for f in os.listdir(os.path.join(a.data, l))} for l in levels}
    folders = levels + sorted(l for l in os.listdir(a.data) if l.startswith("mp_"))
    shared = {f.upper() for f in os.listdir(os.path.join(a.data, "chardata"))}
    rows = weapons(a.data)
    for r in [r for r in rows if not any(os.path.exists(os.path.join(a.data, l, r[1].upper() + ".EVO")) for l in os.listdir(a.data))]:
        print("  left out: %s - no mission has its model" % r[0])
        rows.remove(r)

    def everywhere(name):
        return name in shared or all(name in files[l] for l in levels)

    def source(name):
        return next((os.path.join(a.data, l, name) for l in folders if os.path.exists(os.path.join(a.data, l, name))), None)

    want, real = set(), {}                                # real: name of an extracted file without one -> the name the model uses
    for r in rows:
        model = r[1].upper() + ".EVO"
        for name in {c.upper() for c in r[1:] if len(c) > 2 and c[0].isalpha()}:
            for n in (name + ".EVO", name + ".PRB"):
                if source(n):
                    want.add(n)
    want |= {n for n in ("DETONATOR01_C4.EVO",) if source(n)}  # in the hand once C4 lies: no Weaps.txt row of its own
    for n in [n for n in want if n.endswith(".EVO")]:
        path = source(n)
        finder = evo.AssetFinder(path)
        for tex, _ in evo.resolve_textures(evo.load(path), finder)[0].values():
            found = finder.find(tex, (".dds", ".tga")) if tex else None
            if found:
                disk = os.path.basename(found).upper()
                want.add(disk)
                if disk[0] == "_":
                    real[disk] = tex.upper() + os.path.splitext(disk)[1]
    for dll in os.listdir(a.dlls or a.game):              # poses with these weapons that some missions register but don't ship
        if re.fullmatch(r"(?i)(mission|training)\d+[ab]?\.dll", dll):
            level = dll[:-4].lower()
            with open(os.path.join(a.dlls or a.game, dll), "rb") as f:
                for m in re.findall(rb"([A-Za-z0-9_]{5,})\.(?i:prs)\0", f.read()):
                    n = m.decode().upper() + ".PRB"
                    if any(w in n for w in ANIM_WORDS) and n not in files[level] | shared and source(n):
                        want.add(n)
    need = sorted(n for n in want if not (all(n in files[l] for l in levels)))
    for n in list(need):                                  # one copy serves every mission: leave out what differs between them
        kinds = {hashlib.md5(open(os.path.join(a.data, l, n), "rb").read()).hexdigest() for l in folders
                 if os.path.exists(os.path.join(a.data, l, n))}
        if len(kinds) > 1:
            print("  left out: %d different versions of %s" % (len(kinds), n))
            need.remove(n)
    folder = os.path.join(a.game, "Mods", MOD)
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, MOD + ".uses"), "w", newline="\n") as f:
        f.write("# Weapon models, textures and animations that some missions lack, from the player's own install\n"
                "# (written by build_loadout.py; nothing of the game is shipped with the mod)\n" + "".join("file %s\n" % n for n in sorted(real.get(n, n) for n in need)))
    for r in rows:
        with open(os.path.join(folder, r[0] + ".weapon"), "w", newline="\n") as f:
            f.write("id = %s        # the game's own weapon, offered in every mission\n" % r[0])
    print("%d weapons, %d files from the player's install" % (len(rows), len(need)))


if __name__ == "__main__":
    main()
