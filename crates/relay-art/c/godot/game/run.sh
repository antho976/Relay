#!/usr/bin/env bash
# run.sh <godot> <exports> <work> [names ..]: each export for Godot under <exports>/<name>/god (exports.sh) put into one project as art/<name>, imported twice, then
#   play.gd  the small game, no window: walks, strikes, falls, drives, waves, swaps states, changes over to what stands far away; a line a check -> play.txt
#   shots.gd pictures of shots.json by the engine's own renderer, under Xvfb where there is no screen; shots.py holds them against the tool's own
# GODOT_DRAW="--rendering-method gl_compatibility" draws with OpenGL. SHOTS=0 leaves the pictures out. The programs of an export are read by Godot, so <work> is thrown away.
set -u
g=$(realpath "$1"); from=$(realpath "$2"); mkdir -p "$3"; to=$(realpath "$3"); shift 3; here=$(dirname "$(realpath "$0")")
[ $# = 0 ] && set -- $(ls "$from" | while read -r n; do [ -d "$from/$n/god" ] && echo "$n"; done)
p=$to/game; mkdir -p "$p/art" "$to/home" "$p/shots"
for n; do rm -rf "${p:?}/art/$n"; cp -r "$from/$n/god" "$p/art/$n"; done
cp "$here"/*.gd "$here/shots.json" "$p/"
cat > "$p/project.godot" <<'P'
config_version=5
[application]
config/name="relay-art"
[display]
window/size/viewport_width=640
window/size/viewport_height=480
[rendering]
textures/vram_compression/import_s3tc_bptc=true
anti_aliasing/quality/msaa_3d=2
lights_and_shadows/directional_shadow/size=4096
P
export HOME=$to/home XDG_DATA_HOME=$to/home/data XDG_CONFIG_HOME=$to/home/config XDG_CACHE_HOME=$to/home/cache
[ -z "${FASTPIC:-}" ] || sed -i "s,compress/mode=2,compress/mode=0,;s,compress/high_quality=true,compress/high_quality=false," "$p"/art/*/*.png.import 2>/dev/null
bad() { grep -E 'ERROR|WARNING|Parse Error' "$1" | sort | uniq -c | sort -rn | head -${2:-12}; }
s=$SECONDS; timeout 1500 "$g" --headless --path "$p" --import > "$to/import.log" 2>&1; echo "import: end $?, $((SECONDS - s)) s"; bad "$to/import.log"
timeout 900 "$g" --headless --path "$p" --import > "$to/again.log" 2>&1; echo "imported again: end $?"; bad "$to/again.log"
timeout 600 "$g" --headless --path "$p" --fixed-fps 60 -s play.gd > "$to/play.txt" 2>&1; echo "game: end $?"; grep -c '^ok ' "$to/play.txt"; grep -E '^BAD|^left' "$to/play.txt"; bad "$to/play.txt"
[ "${SHOTS:-1}" = 0 ] && exit
draw=(); [ -n "${DISPLAY:-}" ] || draw=(xvfb-run -a -s "-screen 0 1280x960x24")
# Each picture by an engine of its own, AT= at once: drawn by the processor, one in twenty hangs for good, so it is asked twice. A big place takes 4 GB.
export g p
one() {
  for _ in 1 2; do ONLY=$1 timeout -k 2 ${LONG:-180} "${@:2}" "$g" ${GODOT_DRAW:-} --audio-driver Dummy --path "$p" -s shots.gd > "$p/shots/$1.log" 2>&1 && return; done
  echo "no picture of $1"
}
export -f one
: > "$to/shots.log"; grep -o '"name": "[^"]*"' "$here/shots.json" | cut -d'"' -f4 | xargs -P${AT:-3} -I{} bash -c 'one "$@"' _ {} "${draw[@]}"
cat "$p"/shots/*.log > "$to/shots.log"; echo "pictures: $(ls "$p"/shots/*.png | wc -l)"; sed -i '/shader cache directory/d' "$to/shots.log"; bad "$to/shots.log"
