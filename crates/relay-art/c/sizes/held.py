"""held.py <part> <c.json> <rust.json> <structs>: each type a test hands the C beside the C's own."""
import json, re, sys
part, c, r = sys.argv[1], json.load(open(sys.argv[2])), json.load(open(sys.argv[3]))
C, R = c['table'], r['table']
met, bad, said, done, pairs = set(), [], set(), set(), 0

def leaves(T, i, at=0, out=None, path=''):
    """What a type is made of, laid flat: (place, size, sort, type, path)."""
    if out is None: out = []
    t = T[i]; k = t['is']
    if T is R and path and room(i): out.append((at, t['size'], 'room', i, path)); return out
    if k == 'struct' or k == 'union':
        if T is R and re.match(r'core::option::Option<', t['name'] or '') and t['size'] == 8: out.append((at, 8, 'ptr', within(i), path)); return out
        if k == 'union' or any(f[3] for f in t.get('fields', [])): out.append((at, t['size'], 'room', i, path)); return out
        if T is R and '::' in (t['name'] or '') and t.get('fields') and any(f[0] is None or f[0].startswith('<') for f in t['fields']): out.append((at, t['size'], 'room', i, path)); return out
        for f in t.get('fields', []): leaves(T, f[2], at + f[1], out, f'{path}.{f[0]}')
    elif k == 'array':
        e = T[t['to']]
        if e['size'] == 1 or t['n'] > 64: out.append((at, t['size'], 'room', i, path)); return out
        for n in range(t['n']): leaves(T, t['to'], at + n * e['size'], out, f'{path}[{n}]')
    elif k in ('ptr', 'ref', 'func'): out.append((at, 8, 'ptr', i, path))
    elif T is R and path.endswith('._pad'): pass
    elif k == 'flt': out.append((at, t['size'], 'float', i, path))
    elif t['size']: out.append((at, t['size'], 'int', i, path))
    return out
def within(i):
    """The pointer in an Option of one."""
    todo, was = [i], set()
    while todo:
        k = todo.pop()
        if k is None or k in was: continue
        was.add(k); t = R[k]
        if t['is'] in ('ptr', 'ref'): return k
        todo += [f[2] for f in t.get('fields', [])]
    return i
def room(i):
    """Only a place of so many bytes or words, for something the test looks not into."""
    t = R[i]
    while t['is'] == 'struct' and len(t.get('fields', [])) == 1: t = R[t['fields'][0][2]]
    return t['is'] == 'array' and R[t['to']]['is'] in ('int', 'char', 'bool') or t['is'] == 'struct' and not t.get('fields')
def called(T, i):
    t = T[i]
    if t['is'] == 'ptr' and t.get('to') is not None: return called(T, t['to']) + '*'
    return (t['name'] or t['is']).split('::')[-1] if '<' not in (t['name'] or '') else re.sub(r'\w+::', '', t['name'])
def wrong(where, why):
    if (where, why) not in said: said.add((where, why)); bad.append(f'{where}: {why}')
def meet(i):
    """Held, and with it every struct that lies in it itself."""
    t = R[i]
    if t['is'] == 'array': return meet(t['to'])
    if t['is'] == 'struct' and t['name'] not in met:
        met.add(t['name'])
        for f in t.get('fields', []): meet(f[2])
    if t['is'] == 'union': met.add(t['name'])
def some(i, ks, where, value, name):
    """Beside whichever of the C's structs of that name it is like: two files may each have one."""
    global bad, said
    ks = [k for k in ks if C[k].get('fields')]; keep = bad, said; tried = []
    for k in ks:
        bad, said = [], set(); pair(i, k, where, value); tried.append((len(bad), bad, k))
        if not bad: break
    bad, said = keep
    if tried:
        for b in min(tried, key=lambda t: t[0])[1]: wrong(*b.split(': ', 1))
def pair(i, k, where, value):
    """The Rust's i beside the C's k. `value`: handed over itself, so a size too much is one mistake as much as one too little."""
    global pairs
    if i is None or k is None: return
    a, b = R[i], C[k]
    if (i, k, value) in done: return
    done.add((i, k, value))
    if not value:
        # A pointer to who knows what: bytes, or nothing.
        if a['is'] in ('void', 'func') and b['is'] == a['is'] == 'func': return call(i, k, where)
        if a['size'] == 0: met.add(a['name'])
        if a['size'] <= 1 or b['is'] == 'void' or b['size'] <= 1 and not room(i): return
        if b['is'] == 'struct' and not b.get('fields'): return some(i, c['named'].get(b['name'], []), where, False, b['name'])
    ca, cb = called(R, i), called(C, k)
    meet(i)
    pairs += 1
    if room(i) and (a['size'] == b['size'] or not value and a['size'] > b['size']): return
    la, lb = leaves(R, i), leaves(C, k)
    # Only where one is pointed to, and not one of a list: the C's own seen by its head, or a test's with more behind it or room to spare.
    free = not value and not where.endswith('.p') and (heads.get(a['name']) == (a['size'] < b['size'] and 'its head' or 'and more') or a['size'] > b['size'] and la and la[-1][2] == 'room' and la[-1][0] < b['size'])
    if a['size'] != b['size'] and not free and not (not value and 'struct' not in (a['is'], b['is'])):
        # A pointer to the first of many numbers may be told as one to the number.
        if value or a['is'] == b['is'] == 'struct' or not (la and lb and la[0][1:3] == lb[0][1:3]): wrong(where, f'{ca} has {a["size"]} bytes, {cb} in C {b["size"]}')
    while la and lb:
        x, y = la[0], lb[0]
        # A place of so many words stands for whatever of the C's lies in it, whole.
        if 'room' in (x[2], y[2]):
            big, small = (x, lb) if x[2] == 'room' else (y, la)
            (la if x[2] == 'room' else lb).pop(0); end = big[0] + big[1]
            while small and small[0][0] < end and small[0][0] >= big[0]:
                if small[0][0] + small[0][1] > end and end < min(a['size'], b['size']): return wrong(where, f'{ca}{x[4]} at {x[0]:g} of {x[1]} bytes ends in the midst of {cb}{small[0][4]}' if big is x else f'{ca}{small[0][4]} ends beyond {cb}{y[4]}')
                small.pop(0)
            continue
        la.pop(0); lb.pop(0)
        if x[0] != y[0] or x[1] != y[1]: wrong(where, f'{ca}{x[4]} at {x[0]:g} of {x[1]} bytes, {cb}{y[4]} in C at {y[0]:g} of {y[1]}'); break
        if x[2] != y[2] and 'float' in (x[2], y[2]): wrong(where, f'{ca}{x[4]} is of {x[2]}, {cb}{y[4]} in C of {y[2]}'); break
        if x[2] == y[2] == 'ptr':
            p, q = R[x[3]], C[y[3]]
            if p['is'] in ('ptr', 'ref') and q['is'] == 'ptr': pair(p['to'], q['to'], f'{ca}{x[4]}', False)
def nothing(T, i): return i is None or T[i]['is'] == 'void' or T[i]['size'] == 0 and T[i]['is'] != 'func'
def call(i, k, where):
    a, b = R[i], C[k]
    # Told as `fn it()`, only to have its place.
    if not a['args'] and b['args'] and nothing(R, a['back']): return
    # A struct given back is written where a hidden first pointer says: some tests hand that over themselves.
    if len(a['args']) == len(b['args']) + 1 and R[a['args'][0]]['is'] == 'ptr' and b['back'] is not None and C[b['back']]['size'] > 16:
        pair(R[a['args'][0]]['to'], b['back'], f'{where}, back', False); a = dict(a, args=a['args'][1:], back=None); b = dict(b, back=None)
    if len(a['args']) != len(b['args']): return wrong(where, f'{len(a["args"])} things handed over, in C {len(b["args"])}')
    for n, (x, y) in enumerate(zip(a['args'], b['args'])): pair(x, y, f'{where}, {n + 1}.', True)
    x, y = a['back'], b['back']
    if nothing(R, x) and nothing(C, y): return
    if nothing(C, y) or nothing(R, x):
        if nothing(C, y): wrong(where, f'gives {called(R, x)} back, in C nothing')
        return
    # One too large is a place with room to spare, if the C writes it through a pointer.
    pair(x, y, f'{where}, back', not (room(x) and C[y]['size'] > 16))

def flat(T, i): return [x[:3] for x in leaves(T, i)]
def hint(i, name):
    f = flat(R, i); w = name[1:] if re.match('C[A-Z]', name) else name
    a = [n for n, ks in c['named'].items() if w.lower() in n.lower() or n.lower() in w.lower() for k in ks if C[k]['size'] == R[i]['size'] and flat(C, k) == f]
    b = [f'{n} is other' for n in c['named'] if not a and w.lower() == n.lower()[-len(w):]]
    return f' ({", ".join(sorted(set(a or b))[:6])}?)' if a or b else ''
def lies(own):
    """The C's types of that name; `Op.halves`: what lies in one, which may have no name itself."""
    name, *into = own.split('.'); ks = c['named'].get(name, [])
    for w in into:
        now = []
        for k in ks:
            todo = [k]
            while todo:
                for f in C[todo.pop()].get('fields', []):
                    if f[0] == w: now.append(f[2])
                    elif not f[0]: todo.append(f[2])
        ks = now
    return ks
lines = [l.rstrip('\n').split('\t') for l in open(sys.argv[4])]
many, calls, mine, heads, called_ = 0, 0, {}, {}, []
for name, i in r['statics'].items():
    n, what = re.search(r'SIZES_(\d+)_(\w+)$', name).groups()
    if i is None: wrong(what, 'not found in the debug information'); continue
    while R[i]['is'] in ('ptr', 'ref'): i = R[i]['to']
    if what.startswith('of_'): mine[n] = R[R[i]['args'][0]]['to']
    elif what in c['fns']: called_.append((what, i))            # others are the library's, or a test's own
for n, name, at, own in lines:
    if ', ' in own and n in mine: heads[R[mine[n]]['name']] = own.split(', ')[1]
for what, i in called_: calls += 1; call(i, c['fns'][what], what)
for n, name, at, own in lines:
    if n == '-':
        if not any(re.search(rf'\b{name}<', x or '') for x in met): wrong(at, f'{name}<..>: handed to no function here, so not held')
        continue
    if n not in mine: wrong(at, f'{name} not found in the debug information'); continue
    many += 1
    if not own: continue
    own, *part_of = own.split(', '); ks = lies(own)
    if ks: some(mine[n], ks, at, not part_of, own)
    else: wrong(at, f'no {own} in the C')
for n, name, at, own in lines:
    if n in mine and R[mine[n]]['name'] not in met: wrong(at, f'{name}: whose copy? No function here is called with it: say `// c: <the name in C>` on its line{hint(mine[n], name)}')
if lines and not calls: wrong(part, 'calls no function of the C')
for b in bad: print(f'BAD  {part}: {b}')
print(f'{"BAD " if bad else "ok  "} sizes of {part}: {many} structs, {calls} functions, {pairs} pairs of types' + (f', {len(bad)} not alike' if bad else ''))
sys.exit(bool(bad))
