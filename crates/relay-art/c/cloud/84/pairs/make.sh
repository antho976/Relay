#!/usr/bin/env bash
# make.sh <program> <folder of its own> [name ..]: builds and exports each pair, a file of answers each
P=$(realpath $1); O=$2; shift 2; H=$PWD; cd pairs; mkdir -p ../$O; export RELAY_ART_GPU=0
[ $# = 0 ] && set -- $(ls -d */ | tr -d / | grep -v '^out')
A='[{"check":"*","of":"*","why":"a trial"}]'
export XDG_CACHE_HOME=$H/cache-$(md5sum "$P" | cut -c1-8)
one() { "$P" --local --root . --pretty build $1.star > ../$O/$1.build 2>&1; "$P" --local --root . export $1.star out-$O --any --accept "[{\"check\":\"uv_overlap\",\"of\":\"SM_${1^}\",\"why\":\"its halves share a picture\"}]" > ../$O/$1.export 2>&1; [ -e out-$O/SM_${1^}.glb ] && mv out-$O/SM_${1^}.glb ../$O/ || tail -c 400 ../$O/$1.export; }
for n; do while [ $(jobs -rp | wc -l) -ge 2 ]; do wait -n; done; one $n & done; wait
