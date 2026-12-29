#!/usr/bin/env bash
# build.sh [check]: the card's programs (glsl/spirv/) out of these shaders, by glslc (package shaderc or glslc) and pack.py. Nobody needs it who builds
# the tool: what it makes is kept in git. After a shader is changed it is run once, and both are committed.
#   check   writes nothing: are the kept programs those of these shaders? By their hashes; and word for word too where glslc is the one that made them.
# The tool runs gpu/spirv, which the Rust made, until gpu/pipes.c says `#embed "glsl/spirv/..` for `#embed "spirv/..`: layout, names and kinds are the same.
# `ALL` in pack.py and `gpu_alike` in pipes.c say the same thing, and held.sh looks whether they do.
# Without optimising (-O): the driver does that, and spirv-opt would order sums anew. AT_ONCE=<n>: that many at a time, else one a core.
set -e; export PYTHONDONTWRITEBYTECODE=1
cd "$(dirname "$0")"
of=$(python3 -c 'import pack; print(*(" ".join(a[:2]) for a in pack.ALL), sep="\n")')
# Some packages tell the three numbers without their names.
version=$(command -v glslc > /dev/null && glslc --version | awk 'BEGIN { split("shaderc spirv-tools glslang", of) } /^(shaderc|spirv-tools|glslang) / { print $1, $2; n = 9 } /^[0-9][^ ]*$/ && n < 3 { print of[++n], $1 }' | paste -sd, | sed 's/,/, /g') || true
if [ "$1" = check ]; then
    while read -r sum name _; do
        want=$(python3 -c 'import hashlib, pack, sys; print(hashlib.sha256(pack.parts(sys.argv[1]).encode()).hexdigest())' "$(awk -v n="$name" '$2 == n { print $1 }' <<< "$of")")
        [ "$sum" = "$want" ] || { echo "glsl: $name.spv is not of these shaders: c/gpu/glsl/build.sh"; exit 1; }
    done < <(tail -n +2 spirv/from.txt)
    [ "$(tail -n +2 spirv/from.txt | wc -l)" = "$(wc -l <<< "$of")" ] || { echo "glsl: not all programs are there: c/gpu/glsl/build.sh"; exit 1; }
    head -1 spirv/from.txt | grep -qF "from: $version (build.sh)" && [ -n "$version" ] || { echo "glsl: each program is of these shaders, by their hashes (made by another glslc than the one here, if there is one)"; exit 0; }
elif [ -z "$version" ]; then echo "glsl: no glslc here (package shaderc or glslc)"; exit 1; fi
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
mkdir "$t/made" "$t/to"
xargs -P "${AT_ONCE:-$(nproc)}" -L1 bash -c 'glslc --target-env=vulkan1.3 -fshader-stage=compute -Werror "-DIS_${2^^}" "$1.comp" -o "$0/$2.spv"' "$t/made" <<< "$of" || { echo "glsl: a shader does not build"; exit 1; }
python3 pack.py "$t/made" "$t/to" "$version"
if [ "$1" = check ]; then diff -rq "$t/to" spirv || { echo "glsl: the programs are not what the shaders make: c/gpu/glsl/build.sh"; exit 1; }
else rm -rf spirv; mv "$t/to" spirv; fi
echo "glsl: $(wc -l <<< "$of") files, $(cat spirv/* | wc -c) bytes, $(awk 'NR > 1 { n += $3 } END { print n }' spirv/from.txt) programs"
