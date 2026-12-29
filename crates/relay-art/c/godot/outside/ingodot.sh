#!/usr/bin/env bash
# ingodot.sh <folder> <projects> <godot> <recipes ..>: a project of each export for Godot of exports.py's folder, imported, imported again, loaded, and told of by
# dump.gd; compare.py then holds that against the files. FASTPIC=1 leaves pictures unpacked, which else takes most of the time.
top=$(realpath "$1"); to=$(realpath "$2"); g=$3; shift 3; here=$(dirname "$(realpath "$0")")
for n; do
  [ -d "$top/$n/god" ] || continue
  p=$to/$n; rm -rf "$p"; mkdir -p "$p/home/.config/godot" "$p/home/.local/share/godot" "$p/home/.cache/godot"; cp -r "$top/$n/god" "$p/art"; echo 'config_version=5
[application]
config/name="x"' > "$p/project.godot"; cp "$here/dump.gd" "$p/dump.gd"
  [ -z "$FASTPIC" ] || sed -i "s,compress/mode=2,compress/mode=0,;s,compress/high_quality=true,compress/high_quality=false," "$p"/art/*.png.import 2>/dev/null
  HOME=$p/home timeout 900 "$g" --headless --path "$p" --import > "$p/import.log" 2>&1; a=$?
  HOME=$p/home timeout 900 "$g" --headless --path "$p" --import > "$p/again.log" 2>&1; b=$?
  HOME=$p/home DUMP=$p/dump.jsonl timeout 900 "$g" --headless --path "$p" -s dump.gd > "$p/dump.log" 2>&1; c=$?
  echo "$n import $a again $b load $c: $(grep -cE 'ERROR|WARNING' "$p/import.log") $(grep -cE 'ERROR|WARNING' "$p/again.log") $(grep -cE 'ERROR|WARNING' "$p/dump.log")"
done
