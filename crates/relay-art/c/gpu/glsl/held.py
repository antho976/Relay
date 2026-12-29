#!/usr/bin/env python3
# held.py <folder> <from> <to>: what held.c wrote of both (old.<seed>.bin, new.<seed>.bin): of each list how many of its words are the same, and how far the others are apart, as numbers.
import collections, sys
import numpy as np


def lists(path):
    b, i, seen = open(path, 'rb').read(), 0, collections.Counter()
    while i < len(b):
        seed, n = np.frombuffer(b, '<u4', 2, i)
        name = b[i + 8:i + 32].split(b'\0')[0].decode()
        seen[seed, name] += 1
        yield (int(seed), name, seen[seed, name]), np.frombuffer(b, '<u4', n, i + 32)
        i += 32 + 4 * int(n)


# Places in here are taken by whoever comes first, so two runs of the same program differ in it too (SAME=1 shows it); what the places are for does not.
BY_LUCK = {'list'}
old, new, left, no = {}, {}, [], []
for seed in range(int(sys.argv[2]), int(sys.argv[3])):
    two = []
    for k in 'old', 'new':
        try:
            two.append(dict(lists(f'{sys.argv[1]}/{k}.{seed}.bin')))
        except (OSError, ValueError):
            two.append({})
    drawn = [(seed, 'drawn', 1) in t for t in two]
    if not all(drawn):
        no += [seed] * (drawn[0] != drawn[1]); left += [seed] * (drawn[0] == drawn[1]); continue
    old.update(two[0]); new.update(two[1])
print(f'{sum(k[1] == "drawn" for k in old)} pictures by both; not done in time or not drawn, by neither: {left or "none"}; by one alone: {no or "none"}')
if old.keys() != new.keys():
    print('not the same lists:', sorted(old.keys() ^ new.keys())[:9])
all_ = collections.defaultdict(lambda: [0, 0, 0, 0, 0., 0., set()])
for k in old.keys() & new.keys():
    a, b, t = old[k], new[k], all_[k[1]]
    t[0] += 1
    if a.size != b.size:
        t[6].add(k[0]); print(f'{k}: {a.size} and {b.size} words'); continue
    t[1] += a.size
    d = a != b
    if not d.any():
        continue
    t[2] += 1; t[3] += int(d.sum()); t[6].add(k[0])
    x, y = a[d].view('<f4').astype(np.float64), b[d].view('<f4').astype(np.float64)
    with np.errstate(all='ignore'):
        apart = np.abs(x - y)
        t[4] = max(t[4], float(np.nanmax(np.where(np.isfinite(apart), apart, np.inf))))
        share = apart / np.maximum(np.maximum(np.abs(x), np.abs(y)), 1e-30)
        t[5] = max(t[5], float(np.nanquantile(np.where(np.isfinite(share), share, np.inf), .5)))
print(f'{"list":14} {"of":>4} {"words":>10} {"lists differ":>12} {"words differ":>12} {"most apart":>11} {"half within":>11}  seeds')
for name, (n, words, lists_, words_, apart, share, seeds) in sorted(all_.items()):
    print(f'{name:14} {n:4} {words:10} {lists_:12} {words_:12} {apart:11.3g} {share:11.3g}  {" ".join(map(str, sorted(seeds)[:12]))}{" (by who came first)" * (name in BY_LUCK)}')
