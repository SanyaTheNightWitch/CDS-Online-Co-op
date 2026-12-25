"""Build the Vehicle Spawner mod for Conflict: Desert Storm.

For each campaign mission it adds a hidden, empty pool of drivable vehicles to the mission's scene (taken from any
level of the game) and writes a Lua mission that runs the original mission with the spawner on top.

Uses PivotalModKit (editor/commands.py) and writes a DesertStormFix mod: no game files are shipped, the scene is a
.envpatch against the player's own copy and models from other levels are listed in a .uses file.

  python build_spawner.py --kit <PivotalModKit folder> --data <extracted archives> --game <game folder> [missions...]
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

# label shown in game, VEHICLE.TXT unit, preferred model (several units exist in more than one level)
POOL = [
    ("Humvee", "US_VEH_Hum_Vee", "HUMVEE"),
    ("Humvee TOW", "US_VEH_Hum_Vee_TOWMG", "HUMVEETOWMG"),
    ("Land Rover", "UK_VEH_SAS_LandRover_Milan_LMG_SAW", "SAS_LANDROVER_WITH_MILAN_SAW"),
    ("US Truck", "US_VEH_Truck", "US_TRUCK"),
    ("M2 Bradley", "US_VEH_M2A1_Bradley", "M2A1_BRADLEY"),
    ("M1 Abrams", "US_VEH_M1Abrams", "VHABRAMS_M1A1"),
    ("T-72", "IR_VEH_T-72_BattleTank", "T72M1"),
    ("T-62", "IR_VEH_T-62_BattleTank", "T62_IRAQTANK"),
    ("BMP-1", "BMP1", "BMP1"),
    ("BMP-2", "IR_VEH_BMP-2", "BMP2"),
    ("ZSU-23-4 (fixed gun)", "IR_VEH_ZSU_23_4_Aagun", "ZSU23"),
    ("Ural Truck", "IR_VEH_Iraqi_Truck1", "URAL375_CLOSED"),
]

# The sandbox (free camera + F5, spawner.lua): more vehicles, and soldiers of the level's own enemy to place and to seat in them.
EXTRA = ("T-72", "T-72", "T-62", "BMP-1", "BMP-2", "BMP-2")   # on top of the one of each in POOL
# label, weapon (None: what his kind carries), spare magazines, how many, how a revived one is armed again if his gun lies
# where he fell
SOLDIERS = [
    ("Rifleman", None, 0, 43, "main"),
    ("Machine gunner", "IR_WPN_PKGPMG", 10, 10, "main"),
    ("RPG gunner", "IR_WPN_RPG7V", 2, 8, "launcher"),
    ("Sniper", "IR_WPN_SVDDragunov", 10, 8, "main"),
]
# Boot camp has no enemy soldiers: they get this level's
LENDER = "MISSION5A"

ENGINES = ("Wheels", "Tracks")                            # engine sound banks of the vehicles above

# campaign order, boot camp first: level, base dll
MISSIONS = [
    ("TRAINING1", "Training1.dll"), ("TRAINING2", "Training2.dll"), ("TRAINING3", "Training3.dll"),
    ("MISSION1", "Mission1.dll"), ("MISSION2", "Mission2.dll"), ("MISSION3", "Mission3.dll"),
    ("MISSION4", "Mission4.dll"), ("MISSION5A", "Mission5a.dll"), ("MISSION5B", "Mission5B.dll"),
    ("MISSION6", "Mission6.dll"), ("MISSION7", "Mission7.dll"), ("MISSION8", "Mission8.dll"),
    ("MISSION9", "Mission9.dll"), ("MISSION10", "mission10.dll"), ("MISSION11A", "Mission11a.dll"),
    ("MISSION11B", "Mission11b.dll"), ("MISSION12A", "Mission12a.dll"), ("MISSION12B", "Mission12B.dll"),
]

MOD = "VehicleSpawner"
BOOT_CAMP = "VehicleSpawnerBootCamp"      # holds only a campaign.txt: boot camp as a menu entry of its own


def title(level):
    """MISSION5A -> Mission 5A, TRAINING1 -> Boot camp 1"""
    word = "TRAINING" if level.startswith("TRAINING") else "MISSION"
    return ("Boot camp " if word == "TRAINING" else "Mission ") + level[len(word):]


def write_campaigns(game):
    """The two entries in the game's CUSTOM CAMPAIGNS menu, in playing order, from the missions that are built."""
    built = [l for l, _ in MISSIONS if os.path.exists(os.path.join(game, "Mods", MOD, "vs_%s.lua" % l.lower()))]
    for mod, name, train in ((MOD, "Spawner Campaign", False), (BOOT_CAMP, "Spawner Boot Camp", True)):
        levels = [l for l in built if l.startswith("TRAINING") == train]
        if not levels:
            continue
        os.makedirs(os.path.join(game, "Mods", mod), exist_ok=True)
        with open(os.path.join(game, "Mods", mod, "campaign.txt"), "w", newline="\n") as f:
            f.write("name = %s\n" % name + "".join("mission = vs_%s.lua\n" % l.lower() for l in levels))


ANIM_WORDS = ("VEHICLE", "GUNNER", "DRIVER", "DISEMBARK", "TRUCK", "TANK")


def _archive_names(data, lvl):
    path = os.path.join(data, lvl.lower(), "_index.tsv")
    if not os.path.exists(path):
        return set()
    with open(path, encoding="latin-1") as f:
        return {l.rstrip("\r\n").split("\t")[-1].upper() for l in f if "\t" in l}


# Models only the exe names, so no data file leads to them: the shadow of rocket launchers, TOWs and tank guns (0x490EC2).
# Boot camp 1 and 3 have no such weapon of their own, and the load stopped at the missing model.
CODE_NAMED = {"ANTITANK_SHADOW.EVO"}


def add_vehicle_animations(data, level, uses):
    """Crew animations (.PRB; the game asks for them as .prs) that some vehicles need and only some levels ship,
    e.g. VEHICLEGUNNERAIM_TOW for the TOW Humvee: list the ones this level lacks in the mission's .uses."""
    here = _archive_names(data, level)
    every = set()
    for lvl in os.listdir(data):
        every |= {n for n in _archive_names(data, lvl) if n.endswith(".PRB") and any(w in n for w in ANIM_WORDS)}
    missing = sorted((every | CODE_NAMED) - here)
    with open(uses, encoding="latin-1") as f:
        have = f.read().upper()
    with open(uses, "a", encoding="latin-1", newline="\n") as f:
        f.write("# vehicle crew animations and weapon shadows (added by build_spawner.py)\n")
        for n in missing:
            if "FILE " + n not in have:
                f.write("file %s\n" % n)
    print("  + %d crew animations" % len(missing))


def _catalog(data, table):
    with open(os.path.join(data, "catalog", table), encoding="latin-1") as f:
        return [[c.strip() for c in l.split(",")] for l in f if l.strip()]


def plain_enemy(env):
    """The level's own plain enemy soldier, of its most common kind: no kit, no route, no area he is kept to."""
    found = [r for r in env.find("HLOI") if r.get("u_a") == 1 and str(r["unit"]).startswith("Iraqi_") and "Officer" not in r["unit"]
             and "kit_count" in r.fields and not r["kit_count"] and r["u_e"] == -1 and r["ai_bits"] == 0 and r["ai_f0"] == -1000]
    units = [r["unit"] for r in found]
    return max(found, key=lambda r: units.count(r["unit"])) if found else None


def add_soldiers(C, s, data, hide):
    """Hidden enemy soldiers for the sandbox, copies of the level's own plain ones: [(label, id, slot, weapon)]."""
    plain, borrowed = plain_enemy(s.env), False
    if not plain:
        with open(os.path.join(data, LENDER.lower(), LENDER + ".ENV"), "rb") as f:
            plain, borrowed = plain_enemy(type(s.env).read(f.read())), True
    # his kind's own rifle, to arm him again with
    rifle = next(r[1] for r in _catalog(data, "UNITWPNS.TXT") if r[0].upper() == plain["unit"].upper() and r[2] == "WEAPON")
    out, first = [], next(r.index for r in s.env.records if r.kind == "HLOX")
    new_id = max(o["script_id"] for o in s.env.find("HLOI")) + 1
    lines = list(range(first, first + sum(x[3] for x in SOLDIERS)))
    s.env.lines[first:first] = [plain.text] * len(lines)     # all at once: reading the scene again is slow
    s.inserted_lines = getattr(s, "inserted_lines", []) + lines
    s.env._parse()
    for label, weapon, spare, count, slot in SOLDIERS:
        for _ in range(count):
            rec = s.env.record_at(first + len(out) + 1)
            rec["script_id"] = new_id + len(out)
            rec["pos"] = (hide[0] + 200.0 * len(out), hide[1], hide[2] + 3000.0)
            if borrowed:                                  # a zone of this level, not of the one he is from
                rec["zone"] = C._nearest_zone(s, "HLOI", rec["pos"], skip=rec.index)
            rec["in_play"] = 0
            rec["stat"] = "VS_SOLDIER_%d" % (len(out) + 1)
            sid = rec["script_id"]
            if weapon:
                s.env.set_list(rec, "kit_count", [(weapon, 5, spare)])
            out.append((label, sid, slot, weapon or rifle))
    print("  %d soldiers like %s (%s)%s" % (len(out), plain["unit"], plain["model"], " from " + LENDER if borrowed else ""))
    return out


def gun_banks(data, guns):
    """Sound banks of hand weapons (WEAPS.TXT column 64), and what the soldiers shout."""
    rows = {r[0].upper(): r for r in _catalog(data, "WEAPS.TXT") if len(r) > 63}
    return [rows[g.upper()][63] for g in guns] + ["Iraqi_soldier"]


def add_gun_files(data, level, uses, guns):
    """Models, textures and animations of the soldiers' guns that this level lacks, into the mission's .uses."""
    from conflict_ds_tools import evo
    here = {f.upper() for d in (level.lower(), "chardata") for f in os.listdir(os.path.join(data, d))} | _archive_names(data, level)
    folders = [d for d in sorted(os.listdir(data)) if d.startswith(("mission", "training"))]

    def source(n):
        return next((p for p in (os.path.join(data, d, n) for d in folders) if os.path.exists(p)), None)
    want = set()
    for row in _catalog(data, "WEAPS.TXT"):
        if row[0].upper() not in {g.upper() for g in guns}:
            continue
        for c in {c.upper() for c in row[1:] if len(c) > 2 and c[0].isalpha()}:
            want |= {c + e for e in (".EVO", ".PRB") if source(c + e)}
    for n in [n for n in want if n.endswith(".EVO")]:
        for tex, _ in evo.resolve_textures(evo.load(source(n)), evo.AssetFinder(source(n)))[0].values():
            want |= {tex.upper() + e for e in (".DDS", ".TGA") if tex and source(tex.upper() + e)}
    with open(uses, encoding="latin-1") as f:
        have = set(f.read().upper().split("\n"))
    add = sorted(n for n in want - here if "FILE " + n not in have)
    with open(uses, "a", encoding="latin-1", newline="\n") as f:
        f.write("# the sandbox soldiers' guns (added by build_spawner.py)\n" + "".join("file %s\n" % n for n in add))
    print("  + %d gun files" % len(add))


def build(kit, data, game, level, dll, selftest=False, install=None):
    sys.path[:0] = [kit, os.path.join(kit, "editor")]
    import commands as C

    s = C.Session(data, game)
    s.call("open_level", {"level": level})
    lib = s.call("library", {"kind": "object"})
    # the hiding place: the first scene object's spot, far below the ground; the pool starts out of play anyway
    first = next(iter(s.env.find("HLOI")))
    hx, hz = first["pos"][0], first["pos"][2]
    if abs(hx - hz) < 6000:                               # spawner.lua tells x and z copies apart by value
        hz += 8000.0
    hide = (hx, -50000.0, hz)

    every_file = set()
    for lvl in os.listdir(data):
        every_file |= _archive_names(data, lvl)
    pool = []
    kinds = {p[0]: p for p in POOL}
    for label, unit, model in POOL + [kinds[k] for k in EXTRA]:
        cands = [e for e in lib if (e["unit"] or "").upper() == unit.upper()]
        pick = next((e for e in cands if e["model"].upper() == model), cands[0] if cands else None)
        if not pick:
            print("  no template for", unit)
            continue
        C._library(s)[pick["id"]]["crew"] = []           # empty: the player drives it
        spot = (hide[0] + 3000.0 * len(pool), hide[1], hide[2])   # each its own spot: nothing shared gets moved
        r = s.call("place", {"template": pick["id"], "pos": list(spot), "yaw": 0.0})
        rec = s.env.record_at(r["line"])
        rec = s.env.set_list(rec, "kit_count", [])        # no crew entries either
        rec["u_a"] = 0                                    # the squad's side, whoever's vehicle it was
        rec["u_e"] = -1                                   # no patrol route: it would drive off and fight the driver
        rec["in_play"] = 0                                # hidden until spawned
        if pick["model"].upper() + ".DYN" in every_file:       # has vehicle physics: make it drivable + enterable
            # 0x200000: the game's get-in search; 0x40: driven by physics (without a .DYN it hangs the load);
            # 0x20000: locked - the game then loads no engine sound for it either
            rec["flags"] = (int(rec["flags"]) | 0x200040) & ~0x20000
        rec["stat"] = "VS_" + "".join(c if c.isalnum() else "_" for c in label).upper() + ("_%d" % len(pool) if len(pool) >= len(POOL) else "")   # own name, not the source's
        print("    flags %#x" % int(rec["flags"]))
        pool.append((label, r["script_id"]))
        print("  %-12s id %d  (%s from %s)" % (label, r["script_id"], pick["model"], pick["level"]))

    soldiers = add_soldiers(C, s, data, hide)
    guns = sorted({g for _, _, _, g in soldiers})
    name = "VS_" + level
    setups = C._setups()
    if level not in setups:                               # boot camp: the kit has no map set-up for it. Only the script it
        C._setups = lambda: {**setups, level: {}}         # writes needs one, and ours takes that script's place
        os.makedirs(os.path.join(game, "Mods", MOD), exist_ok=True)
        with open(os.path.join(game, "Mods", MOD, name.lower() + ".lua"), "w") as f:
            f.write("--@base %s\n" % dll)
    # Which guns have no sound in this level is read from its sound cache. The kit skips that without a word when it finds
    # none (another output folder), and a gun without its bank can crash the game: read it from the install, or stop.
    install = install or game
    if not C._find_file(install, level + ".sch"):
        raise SystemExit("no %s.sch in %s (give the game folder with --install)" % (level, install))
    own_pack = C._pack_banks

    def pack_banks(session, folder, name):
        session.game_dir, kept = install, session.game_dir
        try:
            banks = own_pack(session, folder, name)
            # The kit looks at guns only. The engines are two banks, and a level has just the ones its own vehicles use
            # (no Wheels in Mission 2: silent Humvees and trucks).
            from conflict_ds_tools import sound
            have = C._level_banks(C._find_file(install, level + ".sch"))
            return banks + [b for b in list(ENGINES) + gun_banks(data, guns) if sound.bank_key(b) not in have and b not in banks]
        finally:
            session.game_dir = kept
    C._pack_banks = pack_banks
    try:
        out = s.call("save_mission", {"mod": MOD, "name": name, "campaign": "Spawner Campaign"})
    finally:
        C._pack_banks = own_pack
    folder = os.path.join(game, "Mods", MOD)
    add_vehicle_animations(data, level, os.path.join(folder, name + ".uses"))
    add_gun_files(data, level, os.path.join(folder, name + ".uses"), guns)
    from conflict_ds_tools import evo                     # fixes to the game's own models (bytes of ours only)
    import model_fixes
    model_fixes.write_all(evo, data, folder)
    lua = os.path.join(folder, name + ".lua")
    if os.path.exists(lua) and not os.path.exists(os.path.join(HERE, "kit_generated_example.lua")):
        with open(lua, encoding="utf-8") as f, open(os.path.join(HERE, "kit_generated_example.lua"), "w") as g:
            g.write(f.read())                             # what the editor writes, for reference
    with open(os.path.join(HERE, "spawner.lua"), encoding="utf-8") as f:
        body = f.read()
    if level.upper() == "MISSION1":                       # the helicopter that never went away
        with open(os.path.join(HERE, "mission1_helicopter.lua"), encoding="utf-8") as f:
            body += f.read()
    if level.upper() == "MISSION6":                       # the pilots who didn't come to the helicopter
        with open(os.path.join(HERE, "mission6_pilots.lua"), encoding="utf-8") as f:
            body += f.read()
    entries = ",\n".join('    {name = "%s", id = %d}' % p for p in pool[:len(POOL)])
    more = "EXTRA = {\n%s\n}\nSOLDIERS = {\n%s\n}\n" % (
        ",\n".join('    {name = "%s", id = %d}' % p for p in pool[len(POOL):]),
        ",\n".join('    {name = "%s", id = %d, slot = "%s", gun = "%s"}' % p for p in soldiers))
    header = ("--@archive %s\n--@base %s\n--@scene %s.ENV\n-- Vehicle Spawner: built by build_spawner.py, "
              "do not edit here (edit spawner.lua)\n\nPOOL = {\n%s\n}\nMISSIONS = {\n%s\n}\n%s\n" % (level.lower(), dll, name, entries,
              ",\n".join('    {"vs_%s.lua", "%s"}' % (l.lower(), title(l)) for l, _ in MISSIONS), more + ("SELFTEST = true\n" if selftest else "")))
    with open(lua, "w", encoding="utf-8", newline="\n") as f:
        f.write(header + body)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--kit", required=True)
    ap.add_argument("--data", required=True)
    ap.add_argument("--game", required=True)
    ap.add_argument("--install", help="the game's own folder, only read, when --game is another output folder")
    ap.add_argument("--selftest", action="store_true", help="spawn three vehicles at the start (testing)")
    ap.add_argument("--menu", action="store_true", help="only write the campaign menu entries for the missions already built")
    ap.add_argument("missions", nargs="*", help="levels (default: all campaign missions)")
    a = ap.parse_args()
    if a.menu:
        return write_campaigns(a.game)
    todo = [m for m in MISSIONS if not a.missions or m[0] in [x.upper() for x in a.missions]]
    for level, dll in todo:
        print(level)
        print("  ->", build(a.kit, a.data, a.game, level, dll, a.selftest, a.install))
    write_campaigns(a.game)


if __name__ == "__main__":
    main()
