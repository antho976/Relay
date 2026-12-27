# What c/world/test.c and c/room/test.c grow: of each kind and each word one, the shortest told. `DUMP=1 N=.. c/against.sh world|room ..`
# prints them; this keeps few of them. said.py <from> <to> <most characters>
import re, sys
best = {}
for line in open(sys.argv[1], errors='replace'):
    t = line.strip()[5:]
    if len(t) > int(sys.argv[3]) or 'e2' in t: continue
    words = re.findall(r'"([^"]*)"', t)
    first = re.search(r'what: (Water\(\w+|\w+)|^(\w+)', t).group(0)
    k = (first, words[0] if words else '', words[1] if len(words) > 1 and first in ('what: Kit', 'Piece') else '')
    level = re.search(r'level: (\d)', t)
    # The numbers say how much work it is: short ones first.
    size = sum(float(x) for x in re.findall(r'(?:size|high|wide): \[?([\d.]+)', t))
    if re.search(r'fine: \d{3}', t): continue             # seconds of it
    if k not in best or (size, t) < best[k]: best[k] = (size, t)
with open(sys.argv[2], 'w') as f:
    f.write('// Made by tests/c_world/said.py: shapes as the Rust prints them.\n')
    for k in sorted(best): f.write('"' + best[k][1].replace('\\', '\\\\').replace('"', '\\"') + '",\n')
print(len(best))
