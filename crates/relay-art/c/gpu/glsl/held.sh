#!/usr/bin/env bash
# held.sh [from] [to] [plain]: the new programs (glsl/spirv) held against the old ones (gpu/spirv): the made-up pictures of gpu/test.c by the seeds
# from .. to, each drawn by both, and every list a program leaves compared word for word (held.c, held.py). Without words: 0 24.
# EACH=<seconds> a picture may take, 120 if not said; AT_ONCE=<n> pictures at a time.
# On the graphics card; ANY=1 takes Mesa's lavapipe too, which draws by the processor: `apt install mesa-vulkan-drivers`.
# BUILD=1 only builds. OUT=<folder> keeps what both wrote. SAME=1 holds the old ones against themselves: what differs then is the card's own doing.
set -e
cd "$(dirname "$0")/../.."
t=${OUT:-$(mktemp -d)}; [ -n "$OUT" ] && mkdir -p "$t" || trap 'rm -rf "$t"' EXIT
from=${1:-0} to=${2:-24}
f="${CC:-clang} -std=gnu11 -O2 -w -ffp-contract=off -fno-math-errno -pthread -I. -isystem other/webp"
objs=$(ls */*.c | grep -vE '/(test|fuzz)|^art/|^gpu/(pipes|vk|card|shoot)\.c' | ./kept.sh $f)
more=$(other/build.sh clang++ -O2)
# A driver that draws by the processor makes a program ready when it first runs, for longer than the 20 s a card is waited for.
for i in vk card shoot; do sed 's/^#define STUCK .*/#define STUCK 900./' gpu/$i.c > "$t/$i.c"; done
for k in old new; do
    sed "$([ $k = new ] && [ -z "$SAME" ] && echo 's#^\#embed "spirv/#\#embed "gpu/glsl/spirv/#' || echo 's#^\#embed "spirv/#\#embed "gpu/spirv/#')" gpu/pipes.c > "$t/$k.pipes.c"
    $f --embed-dir=. "$t/$k.pipes.c" "$t"/{vk,card,shoot}.c gpu/glsl/held.c $objs $more -o "$t/$k" -lm -ldl
done
[ -n "$ANY" ] && export RELAY_ART_GPU=any
if [ -n "$BUILD" ]; then exit; fi
# A program for each picture and side: some of these numbers keep a card at it without end, and then that one is stopped and left out.
seq "$from" $((to - 1)) | xargs -P "${AT_ONCE:-1}" -I{} bash -c 'for k in old new; do timeout "$2" "$0/$k" "$1" $(($1 + 1)) "$0/$k.$1.bin" $3 2> "$0/$k.$1.said" > /dev/null & done; wait' "$t" {} "${EACH:-120}" $3
echo "programs that ran: $(grep -h "^ran " "$t"/new.*.said | sort -u | wc -l) of 27"
grep -h "^[0-9]*:" "$t"/old.*.said | sort -n
python3 -I gpu/glsl/held.py "$t" "$from" "$to"
