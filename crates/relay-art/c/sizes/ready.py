"""ready.py <tests> <to> <part>: tests/c_<part>.rs and its modules as they are, but with a line behind each `extern "C"` block and each
#[repr(C)] struct that leaves its types, whole, in the debug information. Says every such struct a `// c: <Name>` stands beside."""
import re, sys, pathlib
tests, to, part = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]), sys.argv[3]
seen, n = {}, 0

def split(s):
    """At the commas that lie in no bracket."""
    out, deep, was = [], 0, ''
    for i, c in enumerate(s):
        if c in '([{<': deep += 1
        elif c in ')]}' or c == '>' and s[i - 1] != '-': deep -= 1
        if c == ',' and deep == 0: out.append(was); was = ''
        else: was += c
    return [x.strip() for x in out + [was] if x.strip()]
def close(s, i):
    """Where what opens at i is shut."""
    deep = 0
    for k in range(i, len(s)):
        if s[k] in '([{': deep += 1
        elif s[k] in ')]}':
            deep -= 1
            if deep == 0: return k
    raise SystemExit('not shut: ' + s[i:i + 80])
def blank(s):
    """Without comments and strings, each place kept."""
    return re.sub(r'//[^\n]*|/\*.*?\*/|r#".*?"#|"(?:\\.|[^"\\])*"|\'(?:\\.[^\']*|[^\'\\])\'', lambda m: '"C"' if m[0] == '"C"' else re.sub(r'[^\n]', ' ', m[0]), s, flags=re.S)
def lives(t): return re.sub(r"&\s*(?!')", "&'static ", re.sub(r"'\w+", "'static", t))

def ready(p):
    global n
    p = p.resolve()
    if p in seen or tests not in p.parents: return
    seen[p] = 1
    src = p.read_text(); s = blank(src); add = []
    for m in re.finditer(r'extern "C" \{', s):
        end = close(s, m.end() - 1); lines = []
        for f in re.finditer(r'\bfn (\w+)(<[^>(]*>)?\(', s[m.end():end]):
            a = m.end() + f.end() - 1; b = close(s, a); c = b + re.match(r'(?:[^;\[]|\[[^\[\]]*(?:\[[^\]]*\][^\[\]]*)*\])*', s[b:]).end()
            if '...' in s[a:b]: continue
            args = [x.split(':', 1)[1] for x in split(s[a + 1:b])]
            n += 1
            lines.append(f'#[used] static SIZES_{n}_{f[1]}: unsafe extern "C" fn({lives(", ".join(args))}) {lives(s[b + 1:c])} = {f[1]};')
        add.append((end + 1, ' '.join(lines)))
    for m in re.finditer(r'#\[repr\((C(?:, align\(\d+\))?)\)\]\s*((?:#\[[^\]]*\]\s*)*)(?:pub(?:\([^)]*\))? )?(struct|union) (\w+)(<[^>]*>)?', s):
        k = m.end()
        while s[k] not in '({;': k += 1
        end = k if s[k] == ';' else close(s, k)
        if s[k] == '(': end = s.index(';', end)
        if m[5] and not re.fullmatch(r"<\s*'\w+\s*(,\s*'\w+\s*)*>", m[5]):          # List<T>: held only where it is used
            print(f'-\t{m[4]}\t{p.relative_to(tests)}:{s.count(chr(10), 0, m.start()) + 1}\t'); continue
        n += 1; t = m[4] + (re.sub(r"'\w+", "'static", m[5]) if m[5] else '')
        said = re.search(r'// c: (\w+(?:\.\w+)*(?:, its head|, and more)?)', src[m.start():src.find('\n', end) if src.find('\n', end) > 0 else len(src)])
        at = f'{p.relative_to(tests)}:{s.count(chr(10), 0, m.start()) + 1}'
        print(f'{n}\t{m[4]}\t{at}\t{said[1] if said else ""}')
        add.append((end + 1, f'#[used] static SIZES_{n}_of_{m[4]}: fn(*const {t}) = {{ fn it(_: *const {t}) {{}} it }};'))
    # A test falls away where none is built, with the structs in it: they become plain functions.
    for m in re.finditer(r'#\[(test|ignore|should_panic)[^\]]*\]', s): src = src[:m.start()] + ' ' * len(m[0]) + src[m.end():]
    for at, l in sorted(add, reverse=True): src = src[:at] + ' ' + l + ' ' + src[at:]
    q = to / 'tests' / p.relative_to(tests); q.parent.mkdir(parents=True, exist_ok=True); q.write_text(src)
    # Its modules: said by a path, or beside it. One in the midst of another module's braces has its path from there; none of ours are.
    for m in re.finditer(r'(?:#\[path = "([^"]*)"\]\s*(?:#\[[^\]]*\]\s*)*)?(?:pub(?:\([^)]*\))? )?mod (\w+);', p.read_text()):
        for c in [p.parent / m[1]] if m[1] else [p.parent / (m[2] + '.rs'), p.parent / p.stem / (m[2] + '.rs'), p.parent / m[2] / 'mod.rs']:
            if c.exists(): ready(c)
ready(tests / f'c_{part}.rs')
