#!/usr/bin/env bash
# reach.sh [target ..]: which code do the fuzz targets reach, and which never? Plays what each has learnt (target/fuzz/<target>, what run.sh keeps from one
# night to the next), its seeds and tests/fuzz/<target> once more in a program that counts lines, and writes target/fuzz/reach/files.txt (each file: lines
# reached of all) and never.txt (each function that no target calls, in files that one does reach). All targets if none is named. AT_ONCE= as many side by side.
# WHOLE=<seconds>: the recipes the folder has, made by the program itself, count too (vary.py), all of them if there is time.
cd "$(dirname "$0")/.." || exit 1
base="-std=gnu11 -Wall -Wextra -Wconversion -Wno-sign-conversion -Werror -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
how="-O1 -g -fprofile-instr-generate -fcoverage-mapping"
to=$PWD/../target/fuzz; r=$to/reach; mkdir -p "$r/raw"
all=${*:-$(cd fuzz && ls fuzz_*.c | sed 's/^fuzz_//;s/\.c$//' | grep -v '^play$')}
objs=$(ls */*.c | grep -vE '/(test|fuzz)|^art/' | ./kept.sh clang $base $how) && cxx=$(other/build.sh clang++ $how) || { echo "it does not build"; exit 2; }
rm -f "$r/lib.a"; ar rcsT "$r/lib.a" $objs $cxx
one() { t=$1
  clang $base $how "fuzz/fuzz_$t.c" fuzz/fuzz_play.c "$r/lib.a" -Wl,--allow-multiple-definition -o "$r/$t.run" -lm || { echo "BAD  $t does not build"; return 1; }
  mkdir -p "$to/$t" "$to/seeds/$t" "../tests/fuzz/$t"; python3 fuzz/seeds.py "$t" "$to/seeds/$t" || return 1
  rm -f "$r/raw/$t".*; ulimit -s 65536 2>/dev/null
  # In pieces, so that one that stops costs only its own.
  find "$to/$t" "$to/seeds/$t" "../tests/fuzz/$t" -type f | sort > "$r/$t.list"
  LLVM_PROFILE_FILE="$r/raw/$t.%p.profraw" timeout "${LONG:-1500}" xargs -a "$r/$t.list" -n 100 "$r/$t.run" > "$r/$t.log" 2>&1
  echo "played $t: $(wc -l < "$r/$t.list") files, ended $?"; rm -f "$r/$t.run"; }
export -f one; export base how r to
printf '%s\n' $all | xargs -P"${AT_ONCE:-4}" -I{} bash -c 'one {}'
for t in $all; do ls "$r/raw/$t".*.profraw > /dev/null 2>&1 && llvm-profdata merge -sparse "$r/raw/$t".*.profraw -o "$r/$t.profdata" && rm -f "$r/raw/$t".*; done
clang $base $how -DART_PROGRAM art/main.c fuzz/test_reach.c $objs $cxx -Wl,--wrap=guard_send -o "$r/whole.run" -lm || exit 2
rm -f "$r/whole.profdata"
if [ -n "$WHOLE" ]; then
  python3 -I fuzz/vary.py "$r/whole.run" "$WHOLE" as=whole at="${AT_ONCE:-4}" wait=400 profile="$r/raw/whole.%4m.profraw"
  llvm-profdata merge -sparse "$r"/raw/whole.*.profraw -o "$r/whole.profdata" && rm -f "$r"/raw/whole.*
fi
llvm-profdata merge -sparse "$r"/*.profdata -o "$r/all.prof"
llvm-cov export -instr-profile "$r/all.prof" "$r/whole.run" -skip-expansions -num-threads=4 > "$r/all.json" || exit 2
python3 -I - "$r" "$PWD" <<'P'
import json, os, sys
r, here = sys.argv[1:3]
d = json.load(open(r + "/all.json"))["data"][0]
name = lambda p: os.path.relpath(p, here)
with open(r + "/files.txt", "w") as o:
    for f in sorted(d["files"], key=lambda f: -(f["summary"]["lines"]["count"] - f["summary"]["lines"]["covered"]) if f["summary"]["lines"]["covered"] else 0):
        l, k = f["summary"]["lines"], f["summary"]["functions"]
        o.write(f"{name(f['filename']):32} lines {l['covered']:5} of {l['count']:5} {l['percent']:5.1f} %  functions {k['covered']:4} of {k['count']:4}\n")
met = {f["filename"] for f in d["files"] if f["summary"]["lines"]["covered"]}
# What a header holds is there once for each file that takes it in: one copy that is called is enough.
of = {}
for f in d["functions"]:
    k = (name(f["filenames"][0]), f["regions"][0][0], f["name"].split(":")[-1])
    was = of.get(k, (0, 0))
    of[k] = (max(was[0], f["count"]), f["regions"][0][2] - f["regions"][0][0] + 1)
with open(r + "/never.txt", "w") as o:
    for k, (count, lines) in sorted(of.items()):
        if not count and os.path.join(here, k[0]) in met: o.write(f"{k[0]}:{k[1]} {k[2]} {lines}\n")
s = d["totals"]
print(f"reached: {s['lines']['covered']} of {s['lines']['count']} lines, {sum(1 for v in of.values() if v[0])} of {len(of)} functions; {len(met)} of {len(d['files'])} files; see {r}/files.txt, never.txt")
P
