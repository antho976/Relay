#!/usr/bin/env python3
# pack.py <folder of whole programs> <folder to write> <compiler's version>: what glslc made, laid out as gpu/pipes.c takes it (build.sh runs it).
#   - Each program begins at its own name, not `main`, and has no names of things in it: nobody reads them there, and they are a third of it.
#   - A picture without air, hair, .. has programs without them: `const bool AIRY` and its like (base.glsl), which are written as true or false in
#     the words. `<name>.spv` is the first of its kind, `others.bin` says for each other: which program, what it is with, what the one is with that it
#     differs from, how many words differ, then the place and the word of each. Layout and order are those of gpu/spirv, which the Rust made.
#   - from.txt: SHA-256 of each shader with all its parts, its place to begin, how many programs. It also names what the driver made of them in its cache.
import hashlib, pathlib, re, struct, sys

HERE = pathlib.Path(__file__).resolve().parent
AIR, GOING, HAIR, SKY, GLOWS = 1, 2, 4, 8, 16
# In the order of `Pipe` (gpu/in.h): the shader it is of, its name, and what of a picture tells for it (`gpu_alike`).
ALL = [('paths', 'paths', 31), ('paths', 'scouting', 31), ('paths', 'parted', 0), ('paths', 'joined', 0), ('paths', 'kept', 0), ('tiles', 'wanting', 0), ('tiles', 'telling', 0),
       *(('clean', n, 0) for n in ('resolve', 'settle', 'ready', 'over', 'spread', 'graven', 'apart_from', 'near', 'level', 'given')),
       ('before', 'mist_around', 31 - SKY), ('before', 'mist_on', 31 - SKY), ('before', 'mist_eye', 31 - SKY), ('before', 'mist_down', AIR), ('before', 'mist_even', 0),
       ('before', 'goes_boxes', 0), ('before', 'hair_boxes', 0), ('before', 'far_down', GOING), ('before', 'motes', 31 - SKY), ('before', 'relief', GOING | HAIR)]
ALWAYS = {'goes_boxes': GOING}
SOURCE, EXTENSION, NAME, MEMBER, STRING, LINE, ENTRY, SPEC_TRUE, SPEC_FALSE, DECORATE, PROCESSED = 3, 4, 5, 6, 7, 8, 15, 48, 49, 71, 330


def parts(of):
    """A shader with all its parts, as one text."""
    s = (HERE / f'{of}.comp').read_text()
    return re.sub(r'^#include "(.*)"\n', lambda m: (HERE / m[1]).read_text(), s, flags=re.M)


def whole(file, name):
    """Its words under its own name, and where each of its five constants stands: (place, id of its kind, id)."""
    w = list(struct.unpack(f'<{file.stat().st_size // 4}I', file.read_bytes()))
    out, places, ids, i = w[:5], {}, {}, 5
    while i < len(w):
        n, op = w[i] >> 16, w[i] & 0xffff
        a = w[i:i + n]
        if op == ENTRY:
            text = name.encode() + b'\0' * (4 - len(name) % 4)
            old = struct.pack(f'<{n - 3}I', *a[3:]).index(b'\0') // 4 + 1
            a = a[:3] + list(struct.unpack(f'<{len(text) // 4}I', text)) + a[3 + old:]
            a[0] = len(a) << 16 | op
        if op == DECORATE and a[2] == 1:
            ids[a[1]] = a[3]
        if op in (SPEC_TRUE, SPEC_FALSE):
            places[ids[a[2]]] = len(out)
        if op not in (SOURCE, EXTENSION, NAME, MEMBER, STRING, LINE, PROCESSED):
            out += a
        i += n
    return out, places


def main(made, to, version):
    made, to = pathlib.Path(made), pathlib.Path(to)
    others, told = [], [f'What these programs were made from: {version} (build.sh). SHA-256 of the shader with all its parts, its place to begin, how many programs.']
    sums = {of: hashlib.sha256(parts(of).encode()).hexdigest() for of in ('paths', 'before', 'tiles', 'clean')}
    for pipe, (of, name, tells) in enumerate(ALL):
        words, places = whole(made / f'{name}.spv', name)
        kinds = sorted({k & tells | ALWAYS.get(name, 0) for k in range(32)})
        said = lambda k, i: 3 << 16 | (SPEC_TRUE if k >> i & 1 else SPEC_FALSE)
        for i, at in places.items():
            words[at] = said(kinds[0], i)
        (to / f'{name}.spv').write_bytes(struct.pack(f'<{len(words)}I', *words))
        for k in kinds[1:]:
            differ = [(at, said(k, i)) for i, at in sorted(places.items()) if (k ^ kinds[0]) >> i & 1]
            others += [pipe, k, kinds[0], len(differ), *(x for d in differ for x in d)]
        told.append(f'{sums[of]} {name} {len(kinds)}')
    (to / 'others.bin').write_bytes(struct.pack(f'<{len(others)}I', *others))
    (to / 'from.txt').write_text('\n'.join(told) + '\n')


if __name__ == '__main__':
    main(*sys.argv[1:])
