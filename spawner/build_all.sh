#!/bin/bash
# Builds the spawner for all 18 levels (6 at a time) and the Open Loadout mod into <out>/Mods; copy that to the game folder.
# usage: build_all.sh <PivotalModKit folder> <extracted archives> <game folder, only read> <out folder, new>
set -e
export H="$(cd "$(dirname "$0")" && pwd)" KIT="$1" DATA="$2" GAME="$3" OUT="$4" PYTHONDONTWRITEBYTECODE=1
A="$OUT/Mods/VehicleSpawner"; mkdir -p "$A" "$OUT/part"
L="TRAINING1 TRAINING2 TRAINING3 MISSION1 MISSION2 MISSION3 MISSION4 MISSION5A MISSION5B MISSION6 MISSION7 MISSION8 MISSION9
   MISSION10 MISSION11A MISSION11B MISSION12A MISSION12B"
echo $L | tr ' ' '\n' | xargs -P 6 -I{} sh -c 'mkdir -p "$OUT/part/{}"; python "$H/build_spawner.py" --kit "$KIT" --data "$DATA" \
  --install "$GAME" --game "$OUT/part/{}" {} > "$OUT/part/{}.log" 2>&1 || { echo "{} FAILED, see $OUT/part/{}.log"; exit 1; }'
for l in $L; do cp "$OUT/part/$l/Mods/VehicleSpawner/"* "$A/"; done
python "$H/build_spawner.py" --menu --kit "$KIT" --data "$DATA" --game "$OUT"
python "$H/build_loadout.py" --kit "$KIT" --data "$DATA" --game "$OUT" --dlls "$GAME"
