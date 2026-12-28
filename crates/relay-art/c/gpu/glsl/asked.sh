#!/usr/bin/env bash
# asked.sh <program before> <program after>: the same small pictures of real things by the graphics card from both programs, held pixel against pixel:
# every kind of light, air, hair, glass, skin, water, effects, what moves, relief. What a recipe can ask, where held.sh has numbers nobody would.
# ANY=1 also takes a driver that draws by the processor. OUT=<folder> keeps the pictures. ONLY="air hair" some of them.
set -e
before=$(realpath "$1") after=$(realpath "$2") here=$(cd "$(dirname "$0")" && pwd)
t=${OUT:-$(mktemp -d)}; [ -n "$OUT" ] && mkdir -p "$t" || trap 'rm -rf "$t"' EXIT
t=$(cd "$t" && pwd); [ -n "$ANY" ] && export RELAY_ART_GPU=any || unset RELAY_ART_GPU
for k in before after; do mkdir -p "$t/$k"; cp "$here/asked.star" "$t/$k/a.star"; done
export XDG_CACHE_HOME=$t/cache
# name | what is asked
while IFS='|' read -r name ask; do
    [[ -z "$name" || -n "$ONLY" && " $ONLY " != *" $name "* ]] && continue
    for k in before after; do (
        cd "$t/$k"; "${!k}" --local --root . render a.star "{\"out\": \"$name.png\", \"bits\": 16, \"size\": 96, \"samples\": 12, \"seed\": 4, $ask}" > "$name.json" 2>&1 || true
        grep -q '"drawn_by": *"graphics card' "$name.json" || echo "$name, $k: not by the card: $(tail -c 300 "$name.json")" ) & done; wait
    [ -e "$t/before/$name.png" ] && python3 -I "$here/asked.py" "$name" "$t/before/$name.png" "$t/after/$name.png"
done <<'X'
glass|"of": ["SM_Ball", {"of": "SM_Block", "at": [0.35, 0.2, 0]}], "floor": "#b0a090"
clean|"of": ["SM_Ball", "SM_Block"], "light": "day", "floor": "shadow", "samples": 24, "background": "env"
skin|"of": "SK_One", "camera": {"on": "head"}, "light": "soft"
hair|"of": "SK_One", "camera": {"on": "head", "turn": 60, "near": 0.12}, "light": "hero"
strips|"of": {"of": "SK_One", "cards": true}, "camera": {"on": "head", "turn": 150}, "light": "sunset"
air|"of": ["SM_Block", "SM_Ball"], "haze": {"much": 0.4, "uneven": 0.6}, "rays": "window", "light": "night"
smoke|"of": "SM_Block", "smoke": {"from": "Wick", "kind": "fire", "size": 0.4}, "fog": 0.2
flame|"of": ["SM_Block", {"of": "SM_Ball", "at": [0.3, 0, 0]}], "effects": ["Fire"], "light": "none", "motes": "embers"
orb|"of": "SM_Block", "effects": ["Orb", {"kind": "lightning", "at": [-0.4, 0, 0.5], "to": [0.4, 0, 0.1]}], "light": "moon"
shield|"of": "SM_Block", "effects": [{"kind": "shield", "at": [0, 0, 0.2], "size": 0.5}, {"kind": "aura", "size": 0.1}], "haze": 0.2
moves|"of": [{"of": "SM_Block", "spin": [0, 0, 700]}, "SM_Ball"], "shutter": 1, "camera": {"fstop": 1.4}
leaves|"of": "SM_Bush", "light": "day", "camera": {"tilt": 25}
water|"of": "SM_Pool", "light": "sunset", "camera": {"tilt": 20}
wide|"of": "SM_Pool", "sky": "dusk", "camera": {"from": [0, -6, 1.6], "to": [0, 0, 0.6]}
X
