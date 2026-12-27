#!/usr/bin/env python3
"""open.py <file.rs ..>: makes everything in Rust sources public, in place: functions, types, constants, modules, methods and fields.
For the answer key alone (make.sh works on a copy): a test that holds the C against the Rust may then call whatever it needs, and the
Rust is built once for all parts and never again."""
import re, sys

WORD = re.compile(r'(?:(?:const|unsafe|async|extern\s+"C"|default)\s+)*(?:fn|struct|enum|union|type|trait|mod|static|const)\s+(?:mut\s+)?[A-Za-z_]')

def skip(s, i):
    """past a comment, string or char that starts at i, or i"""
    if s.startswith('//', i):
        j = s.find('\n', i); return len(s) if j < 0 else j
    if s.startswith('/*', i):
        d, i = 1, i + 2
        while d: 
            if s.startswith('/*', i): d += 1; i += 2
            elif s.startswith('*/', i): d -= 1; i += 2
            else: i += 1
        return i
    m = re.compile(r'b?r(#*)"|c?r(#*)"').match(s, i)
    if m and (i == 0 or not (s[i-1].isalnum() or s[i-1] == '_')):
        return s.index('"' + (m[1] or m[2] or ''), m.end()) + 1 + len(m[1] or m[2] or '')
    if s[i] == '"':
        i += 1
        while s[i] != '"': i += 2 if s[i] == '\\' else 1
        return i + 1
    if s[i] == "'":
        m = re.compile(r"'(?:\\u\{[^}]*\}|\\x..|\\.|[^\\'])'").match(s, i)
        return m.end() if m else i
    return i

def opened(s):
    out, stack, i, fresh, start = [], ['mod'], 0, True, 0
    while i < len(s):
        j = skip(s, i)
        if j != i: out.append(s[i:j]); i = j; continue
        c, k = s[i], stack[-1]
        if fresh and c == '#' and re.match(r'#!?\s*\[', s[i:i+4]):  # an attribute
            d, j = 0, i
            while True:
                q = skip(s, j)
                if q != j: j = q; continue
                d += (s[j] == '[') - (s[j] == ']'); j += 1
                if s[j-1] == ']' and d == 0: break
            out.append(s[i:j]); i = j; continue
        if fresh and not c.isspace():
            fresh, start = False, i
            if k in ('mod', 'impl', 'fields', 'tuple') and c not in '})':
                m = re.compile(r'pub\s*(\((?:crate|super|self|in [^)]*)\))?\s*').match(s, i)
                if m and (m[1] or s[i:i+4].rstrip() == 'pub'): out.append('pub '); i = m.end(); start = i; continue
                if k in ('fields', 'tuple') or WORD.match(s, i): out.append('pub ')
        if c in '{([':
            head = s[start:i]
            if c == '{' and k in ('mod', 'impl', 'other'):
                h = re.sub(r'//[^\n]*', '', head)
                if k == 'other': new = 'other'
                elif re.match(r'(unsafe\s+)?impl\b', h): new = 'other' if re.search(r'\bfor\b(?!\s*<)', h.split(' where ')[0]) else 'impl'
                elif re.match(r'(pub\s+)?mod\b', h): new = 'mod'
                elif re.match(r'(pub\s+)?(struct|union)\b', h): new = 'fields'
                else: new = 'other'
            elif c == '(' and k == 'mod' and re.match(r'(pub\s+)?struct\s+\w+\s*(<.*>)?\s*$', head, re.S): new = 'tuple'
            else: new = 'other'
            stack.append(new); fresh = new != 'other'
        elif c in '})]':
            stack.pop(); fresh = c == '}' and stack[-1] in ('mod', 'impl')
        elif c == ';' and k in ('mod', 'impl'): fresh = True
        elif c == ',' and k in ('fields', 'tuple') and not (s[start:i].count('<') > s[start:i].replace('->', '').count('>')): fresh = True
        out.append(c); i += 1
    return ''.join(out)

for f in sys.argv[1:]:
    s = open(f).read(); t = opened(s)
    if t != s: open(f, 'w').write(t)
