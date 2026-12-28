"""Run by gdb: what the debug information says of types, as JSON. OF=c: of every function and named type; OF=rust: of what ready.py left."""
import gdb, json, os, re
table, ids, roots = [], {}, {}
T = {getattr(gdb, k): k for k in dir(gdb) if k.startswith('TYPE_CODE_')}
def bare(t):
    while T.get(t.code) == 'TYPE_CODE_TYPEDEF' or t.unqualified().strip_typedefs() != t: t = t.strip_typedefs().unqualified()
    return t
def key(t, deep=3):
    # By what it is made of and points to, some steps down: files of C may each have a struct of one name, and lists of it.
    t = bare(t); c = t.code
    if c in (gdb.TYPE_CODE_PTR, gdb.TYPE_CODE_REF): return (c, key(t.target(), deep))
    if c == gdb.TYPE_CODE_ARRAY: return (c, t.range(), key(t.target(), deep))
    if c == gdb.TYPE_CODE_FUNC: return (c, key(t.target(), deep) if t.target() else None, tuple(key(f.type, deep) for f in t.fields()))
    f = tuple((x.name, getattr(x, 'bitpos', None), key(x.type, deep - 1) if deep and x.type else None) for x in t.fields()) if c in (gdb.TYPE_CODE_STRUCT, gdb.TYPE_CODE_UNION) else None
    return (c, str(t), t.sizeof, f)
def put(t, called=None):
    if t is None: return None
    if t.name and not called: called = t.name
    t = bare(t); k = key(t)
    if k in ids:
        if called and not table[ids[k]]['name']: table[ids[k]]['name'] = called
        return ids[k]
    i = ids[k] = len(table); o = {'name': called or t.name or t.tag, 'is': T[t.code][10:].lower(), 'size': 0 if t.code == gdb.TYPE_CODE_FUNC else t.sizeof}
    table.append(o); todo.append((o, t))
    return i
todo = []
def work():
    while todo:
        o, t = todo.pop(); c = o['is']
        if c in ('ptr', 'ref'): o['to'] = put(t.target())
        elif c == 'array':
            lo, hi = t.range(); o['n'] = max(hi - lo + 1, 0); o['to'] = put(t.target())
        elif c == 'func': o['args'] = [put(f.type) for f in t.fields()]; o['back'] = put(t.target())
        elif c in ('struct', 'union'):
            o['fields'] = []
            for f in t.fields():
                if not hasattr(f, 'bitpos'): continue
                if f.is_base_class or f.artificial: o['odd'] = True
                o['fields'].append([f.name, f.bitpos / 8, put(f.type), f.bitsize])
gdb.execute('set opaque-type-resolution off')    # a struct only named somewhere is not taken for any other of that name
gdb.execute('set language ' + ('c' if os.environ['OF'] == 'c' else 'rust'))
if os.environ['OF'] == 'c':
    for f in open(os.environ['NAMES']).read().split():
        s = gdb.lookup_global_symbol(f)
        if s is None or s.type.code != gdb.TYPE_CODE_FUNC: continue
        roots[f] = put(s.type)
    named = {}
    for n in open(os.environ['TYPES']).read().split():
        # Two files may each have one: all of them.
        for where in (gdb.SYMBOL_VAR_DOMAIN, gdb.SYMBOL_STRUCT_DOMAIN):
            for y in gdb.lookup_static_symbols(n, where):
                if y.is_variable or y.is_function or y.type is None: continue
                i = put(y.type, n)
                if i not in named.setdefault(n, []): named[n].append(i)
    work(); out = {'table': table, 'fns': roots, 'named': named}
else:
    for f in open(os.environ['NAMES']).read().splitlines():
        s = gdb.lookup_static_symbol(f) or gdb.lookup_global_symbol(f)
        if s is None: roots[f] = None; continue
        roots[f] = put(s.type)
    work(); out = {'table': table, 'statics': roots}
json.dump(out, open(os.environ['OUT'], 'w'))
