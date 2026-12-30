#!/usr/bin/env bash
# run.sh [parts ..]: are our exports whole in other people's programs, and are their files whole in ours? All parts when none is named, in this order:
#   exports    every kind of others/kinds exported for Unreal, Godot, the web and any program (30 minutes on 4 cores the first time; KINDS="a.star b.star" for fewer)
#   rules      all of them by rules.py: glTF 2.0 as it is written down, and what Microsoft writes down for its 3D home
#   foreign    a hut as Blender, three.js, assimp and slicers write it, made here, read by check, view, rig, convert and adopt
#   khronos    Khronos' own validator
#   blender    Blender reads them (its numbers against the file's), shows them (Cycles), and writes files of its own, which are read as `foreign` does
#   loaders    three.js' and Babylon's own loaders read them in Node, and three.js' exporters write files, which are read
#   web        three.js and Babylon draw them in a headless Chromium
#   assimp     assimp reads them and writes .obj, .ply, .stl, .gltf and .glb, which are read
# The first three need Python with numpy and nothing else. The others need what others made: `run.sh fetch` gets it from its official places (PyPI, npm, Ubuntu's own packages),
# about 900 MB, into WORK, and nowhere else is anything asked of the net. A part whose program is not there says so and counts as not run.
#   PROGRAM=<relay-art> (target/relay-art)   WORK=<folder> (target/others)   CHROME=<a Chromium, else playwright's>
# Pictures come to WORK/pictures/<program>/: to be looked at, for no number says that a thing looks right. Ends 1 where a part found something.
here=$(cd "$(dirname "$0")" && pwd); crate=$(cd "$here/../.." && pwd)
program=$(realpath "${PROGRAM:-$crate/target/relay-art}"); work=$(realpath -m "${WORK:-$crate/target/others}"); mkdir -p "$work"
out=$work/exports theirs=$work/theirs pictures=$work/pictures; [ -d "$work/npm/node_modules" ] && NODE_PATH=$work/npm/node_modules; export NODE_PATH; blender=$work/blender/bin/python bad= gone=
[ -n "$CHROME" ] || CHROME=$(ls -d "$work"/chromium/chromium*/chrome-linux*/{chrome,headless_shell} "$work"/chromium/chromium*/chrome-headless-shell-linux*/chrome-headless-shell 2>/dev/null | head -1); export CHROME
part() { echo "== $1"; shift; "$@" || { bad=1; echo "   FOUND SOMETHING"; }; }
no() { echo "== $1"; echo "   NOT RUN: $2 is not here (run.sh fetch)"; gone="$gone $1"; }

fetch() {
  # Versions that were looked at when this was written; a newer one is a new test.
  mkdir -p "$work/npm" && (cd "$work/npm" && [ -e package.json ] || (cd "$work/npm" && npm init -y > /dev/null)) || return 1
  (cd "$work/npm" && npm install --ignore-scripts --no-fund --no-audit gltf-validator@2.0.0-dev.3.10 three@0.188.0 @babylonjs/core@9.40.0 @babylonjs/loaders@9.40.0 playwright-core@1.66.1) || return 1
  # Python 3.13 is what Blender 5.3 has inside; PYTHON=<another> for another.
  "${PYTHON:-python3.13}" -m venv "$work/blender" && "$work/blender/bin/pip" install numpy bpy==5.3.1 || echo "no Blender: bpy is made for the Python that Blender has inside (PYTHON=)"
  mkdir -p "$work/apt" && (cd "$work/apt" && apt-get download assimp-utils 'libassimp5*' 'libdraco*' 'libminizip1*' 'libpugixml1*' && for d in *.deb; do dpkg -x "$d" .; done) || return 1
  # Last, for some machines allow none: then `web` is not run.
  PLAYWRIGHT_BROWSERS_PATH=$work/chromium node "$work/npm/node_modules/playwright-core/cli.js" install chromium-headless-shell || echo "no browser: three.js and Babylon draw nothing here"
}
exports() { mkdir -p "$out"; FOR="ue god web any" JOBS=${JOBS:-2} python3 "$crate/c/godot/outside/exports.py" "$program" "$out" ${KINDS:-$(cd "$here/kinds" && ls *.star)} | tee "$work/exports.log"; ! grep -q '^BAD' "$work/exports.log"; }
rules() { local at=(); for k in ue god web any; do for d in "$out"/*/$k; do [ -d "$d" ] && at+=("$d"); done; done; python3 "$here/rules.py" "${at[@]}" && python3 "$here/rules.py" --windows "$out"/*/any | grep -v '^note'; }
foreign() { rm -rf "$theirs/ours"; python3 "$here/foreign.py" write "$theirs/ours" && python3 "$here/foreign.py" read "$program" "$theirs/ours"; }
khronos() { node "$crate/c/godot/outside/validate.js" "$out" ue,god,web,any; }
# Only what is said whole can be looked at by a stranger: `any`, and `web`, whose packing a few do not know (bpy from PyPI unpacks neither meshopt nor KTX2).
blender() {
  local e=0; (cd "$out" && "$blender" "$crate/c/godot/outside/inblender.py" "$out" any "$work/blender.jsonl" $(ls)) || e=1
  "$blender" "$here/inblender.py" write "$theirs/blender" && python3 "$here/foreign.py" read "$program" "$theirs/blender" || e=1
  for f in "$theirs"/blender/moving/arm.glb "$theirs"/blender/moving/arm.fbx; do "$program" --local --root "$theirs/blender/moving" rig "$(basename "$f")" | grep -q '"bones":[23]' && "$program" --local --root "$theirs/blender/moving" convert "$(basename "$f")" "again_$(basename "${f%.*}").glb" | grep -q '"ok":true' || { echo "   $f is not read"; e=1; }; done
  # Ours through Blender and back: what bends, moves and speaks is what it was.
  local ours=(); for f in "$out"/{people,beasts,vehicles,crowd}/any/SK_*.glb; do case $f in *_LOD*) ;; *) [ -e "$f" ] && ours+=("$f");; esac; done
  if [ ${#ours[@]} -gt 0 ]; then
    rm -rf "$theirs/again"; mkdir -p "$theirs/again/ours" && cp "${ours[@]}" "$theirs/again/ours/" && "$blender" "$here/inblender.py" again "$theirs/again/theirs" "${ours[@]}" > "$work/blender.log" 2>&1 &&
      python3 "$here/foreign.py" again "$program" "$theirs/again/ours" "$theirs/again/theirs" || e=1
  fi
  for d in "$out"/*/any; do "$blender" "$here/inblender.py" look "$d" "$pictures/blender/$(basename "$(dirname "$d")")" > "$work/blender.log" 2>&1 || { tail -3 "$work/blender.log"; e=1; }; done; return $e; }
each_lib() { local e=0 l k d; for l in three babylon; do for k in any web; do for d in "$out"/*/$k; do [ ! -d "$d" ] || "$1" "$d" $l "$(basename "$(dirname "$d")")_$k" || e=1; done; done; done; return $e; }
read_one() { node "$here/loaders.mjs" read "$1" $2 | grep -v '^BJS'; return ${PIPESTATUS[0]}; }
loaders() { local e=0; each_lib read_one || e=1
  rm -rf "$theirs/three"; mkdir -p "$theirs/three"; cp "$theirs/ours/blender.glb" "$theirs/three/" && node "$here/loaders.mjs" write "$theirs/three" && python3 "$here/foreign.py" read "$program" "$theirs/three" || e=1; return $e; }
draw_one() { node "$here/web.mjs" look "$1" $2 "$pictures/$2/$3"; }
web() { each_lib draw_one; }
assimp_() { local a; a=$(ls "$work"/apt/usr/bin/assimp 2>/dev/null || type -P assimp); LD_LIBRARY_PATH=$(ls -d "$work"/apt/usr/lib/*-linux-gnu 2>/dev/null | head -1) "$a" "$@"; }
assimp() { local e=0 f x; for f in "$out"/*/any/*.glb; do case $f in *_LOD*) continue;; esac; x=$(assimp_ info "$f" 2>&1) || { echo "   $f: $(echo "$x" | tail -1)"; e=1; continue; }; echo "$x" | grep -qiE 'error|warn' && { echo "   $f: $(echo "$x" | grep -iE -m1 'error|warn')"; e=1; }; done
  rm -rf "$theirs/assimp"; mkdir -p "$theirs/assimp"; for x in obj:objnomtl glb:glb2 gltf:gltf2; do f=assimp_${x%%:*}.${x%%:*}; [ "${x%%:*}" = obj ] && f=assimp_bare.obj; assimp_ export "$theirs/ours/blender.glb" "$theirs/assimp/$f" -f"${x##*:}" > /dev/null || e=1; done
  # It writes a model as it stands in memory, y up: .ply and .stl are z up here, so they come from one that lies so.
  for x in ply stl plyb stlb; do assimp_ export "$theirs/ours/slicer_bare.stl" "$theirs/assimp/assimp_${x}_bare.${x:0:3}" -f$x > /dev/null || e=1; done; python3 "$here/foreign.py" read "$program" "$theirs/assimp" || e=1; return $e; }

[ "$1" = fetch ] && { fetch; exit; }
[ -x "$program" ] || { echo "no program: c/art/build.sh $program"; exit 2; }
for p in ${*:-exports rules foreign khronos blender loaders web assimp}; do case $p in
  exports|rules|foreign) part $p $p;;
  khronos) [ -d "$NODE_PATH/gltf-validator" ] && part $p $p || no $p "Khronos' validator";;
  blender) [ -x "$blender" ] && "$blender" -c 'import bpy' 2>/dev/null && part $p $p || no $p Blender;;
  loaders) [ -d "$NODE_PATH/three" ] && part $p $p || no $p "three.js";;
  web) [ -d "$NODE_PATH/three" ] && [ -x "$CHROME" ] && part $p $p || no $p "three.js, or a Chromium,";;
  assimp) { [ -x "$work/apt/usr/bin/assimp" ] || type -P assimp > /dev/null; } && part $p $p || no $p assimp;;
  *) echo "no such part: $p"; exit 2;; esac; done
[ -z "$gone" ] || echo "not run:$gone"
[ -z "$bad" ] && echo "others: nothing found${gone:+ in what was run}" || echo "others: SOMETHING FOUND"; [ -z "$bad" ]
