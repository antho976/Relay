#!/usr/bin/env bash
# measure.sh <folder> [name ..]: measure.py over them, three at a time
O=$1; shift; [ $# = 0 ] && set -- $(ls -d pairs/*/ | xargs -n1 basename | grep -v '^out'); mkdir -p $O/m
for n; do while [ $(jobs -rp | wc -l) -ge 3 ]; do wait -n; done; OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 python3 "$(dirname "$0")"/measure.py pairs $O sheets-$O $n > $O/m/$n & done; wait; cat $(for n; do echo $O/m/$n; done)
grep -h off $O/m/* | awk '{a+=$3;b+=$5;c+=$8;d+=$12;e+=$14;n++} END {printf "all %d  off %.2f  >10 %.1f %%  >30 %.2f %%  | shade %.2f  >10 %.2f %%\n",n,a/n,b/n,c/n,d/n,e/n}'
