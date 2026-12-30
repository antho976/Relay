// The language by itself, for the tools that find memory errors and threads that clash (check.sh).
//   test run <file> [names]   runs a recipe with a stand-in for all it calls, and prints what was called
//   test key <file>           the programs and answers that tests/c_star.rs wrote down (STAR_KEY=<file>): each must come to the same
//   test spoil <n>            n recipes spoilt at random: each runs, or is refused with a reason
//   test deep                 things within things, loops that never end, ranges and texts of any size: each is stopped with a reason
//   test led                  each call knows its own line, and the one outside every def that led there
//   test fill                 numbers and words written so wide and so fine into a text
//   test race <n>             n threads, each with recipes of its own
//   test speed <file> <n> [names]   the best of n runs
// run: spoil 4000
// run: deep
// run: led
// run: fill
// threads: race 4
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "star/in.h"

// ---- the stand-in: a thing that has every attribute, can be called and reckoned with, and writes down each time it is.
// tests/c_star.rs has the same.
typedef struct { Buf out; int64_t n; } Log;
static const HostType THING;
static Val thing(Star *s, const char *how, Text a, int64_t n) {
    Buf b = {.s = s};
    star_in_put(&b, a.p, a.n);
    if (how) { put_s(&b, how); if (n >= 0) put_int(&b, star_int(n), 10, false); }
    return star_host(s, &THING, str_make(s, buf_text(&b)));
}
static Text name_of(Val v) { return text_of(v.host->of); }
static Text show(Star *s, Val v) { Buf b = {.s = s}; put_c(&b, '<'); star_in_put(&b, name_of(v).p, name_of(v).n); put_c(&b, '>'); return buf_text(&b); }
static bool alike(Val a, Val b) { return b.kind == V_HOST && b.host->type == &THING && same_text(name_of(a), name_of(b)); }
static bool hash(Val v, uint64_t *h) { Text t = name_of(v); *h = 7; for (size_t i = 0; i < t.n; i++) *h = *h * 31 + (uint8_t)t.p[i]; return true; }
static Val attr(Star *s, Val self, Text name) { Buf b = {.s = s}; put_c(&b, '.'); star_in_put(&b, name.p, name.n); star_in_put(&b, "", 1); return thing(s, b.p, name_of(self), -1); }
static bool is_one(Text t, const char *const *of) { for (; *of; of++) if (same_text(t, (Text){*of, strlen(*of)})) return true; return false; }
static Val called(Star *s, Val self, const Val *a, size_t n, Val words) {
    static const char *const NUMS[] = {"random", "uniform", "gauss", "height", "width", "top", "long", NULL}, *const FLAT[] = {"rr", "rect", "arc", NULL}, *const POINTS[] = {"hang", "spline", "circle", "line", "spiral", "offset", "walk", "points", "bend", "helix", "along", "scatter", "flat", NULL};
    Log *l = star_of(s); Buf *b = &l->out; Text name = name_of(self), last = name;
    star_in_put(b, name.p, name.n); put_c(b, '(');
    for (size_t i = 0; i < n; i++) { if (i) put_s(b, ", "); put_val(b, a[i]); }
    for (size_t i = 0; i < words.dict->n; i++) { if (n + i) put_s(b, ", "); star_in_put(b, words.dict->p[i].key.text->p, words.dict->p[i].key.text->n); put_c(b, '='); put_val(b, words.dict->p[i].value); }
    put_s(b, ")\n");
    int64_t k = l->n++;
    for (size_t i = name.n; i > 0; i--) if (name.p[i - 1] == '.') { last = (Text){name.p + i, name.n - i}; break; }
    if (is_one(last, NUMS)) return star_num((double)(k % 8) / 8.);
    if (same_text(last, T("randint")) && n) return a[0];
    if (same_text(last, T("choice")) && n) { const Val *p; size_t m; return !star_items(s, a[0], &p, &m) ? WRONG : m ? p[(size_t)k % m] : star_none(); }
    if (same_text(last, T("body")) || same_text(last, T("paint"))) {
        Val d = star_dict(s);
        star_put(s, d, star_text(s, T("Skin")), star_int(1)); star_put(s, d, star_text(s, T("Suit")), star_int(2));
        return d;
    }
    if (is_one(last, POINTS) || is_one(last, FLAT)) {
        Val v = star_list(s, NULL, 0);
        for (int i = 0; i < 3; i++) list_push(s, v.list, star_tuple(s, (const Val[]){star_num(i), star_num(i * 0.5), star_num(0.)}, is_one(last, FLAT) ? 2 : 3));
        return v;
    }
    return thing(s, "#", last, k);
}
static Val reckon(Star *s, uint32_t op, Val a, Val b, bool turned) {
    static const char *const NAMES[] = {[OP_SUB] = "-", [OP_ADD] = "+", [OP_MUL] = "*", [OP_DIV] = "/", [OP_MINUS] = "-"};
    if (op != OP_MINUS && op != OP_ADD && op != OP_MUL && (turned || (op != OP_SUB && op != OP_DIV))) return UNSET;
    Log *l = star_of(s); Buf *o = &l->out;
    if (op == OP_MINUS) { put_s(o, "- "); put_val(o, a); }
    else { put_val(o, turned ? b : a); put_c(o, ' '); put_s(o, NAMES[op]); put_c(o, ' '); put_val(o, turned ? a : b); }
    put_c(o, '\n');
    return thing(s, "#", (Text){NAMES[op], 1}, l->n++);
}
static const HostType THING = {.name = "Thing", .attr = attr, .show = show, .same = alike, .hash = hash, .op = reckon, .call = called};

static Val print(Star *s, Val self, const Val *a, const Native *of) {
    (void)self; (void)of;
    Log *l = star_of(s);
    for (size_t i = 0; i < tuple_of(a[0])->n; i++) { if (i) put_c(&l->out, ' '); put_str(&l->out, tuple_of(a[0])->p[i]); }
    put_c(&l->out, '\n');
    return star_none();
}
static const Param REST[] = {{"args", P_REST}};
static const Native PRINT = {"print", print, PARAMS(REST), NULL, NULL};

/// A function that takes options as those of the tool do, and says what it read.
static Val opts(Star *s, Val self, const Val *a, const Native *of) {
    (void)self; (void)of;
    static const char *const NAMES[] = {"at", "r", "seg", "cap", "mat", "size", "long", "turn", "pts"};
    Log *l = star_of(s); Buf *o = &l->out; BOUND(b); const Val *p; size_t n = 0;
    double at[3] = {0}, r = .5, size[2] = {1., 1.}, more[2] = {1., 0.}; uint32_t seg = 12; bool cap = true; Text mat = T("Steel");
    if (!star_bind(s, &b, "opts", NAMES, 9, 1, a[0], a[1]) || !bound_nums(s, &b, "at", at, 3) || !bound_num(s, &b, "r", &r) || !bound_count(s, &b, "seg", 3, &seg) || !bound_bool(s, &b, "cap", &cap)
        || !bound_text(s, &b, "mat", &mat) || !bound_nums(s, &b, "size", size, 2) || !bound_num(s, &b, "long", &more[0]) || !bound_num(s, &b, "turn", &more[1])
        || (star_in_bound(&b, "pts").kind != V_UNSET && !star_a_list(s, star_in_bound(&b, "pts"), "opts() `pts`", &p, &n))) return WRONG;
    for (int i = 0; i < 3; i++) { put_short(o, at[i]); put_c(o, ' '); }
    put_short(o, r); put_c(o, ' '); put_int(o, star_int(seg), 10, false); put_s(o, cap ? " true " : " false "); star_in_put(o, mat.p, mat.n); put_c(o, ' ');
    put_short(o, size[0]); put_c(o, ' '); put_short(o, size[1]); put_c(o, ' '); put_short(o, more[0]); put_c(o, ' '); put_short(o, more[1]); put_c(o, ' ');
    put_int(o, star_int((int64_t)n), 10, false); put_c(o, '\n');
    return star_none();
}
static const Param BOTH[] = {{"args", P_REST}, {"kwargs", P_WORDS}};
static const Native OPTS = {"opts", opts, PARAMS(BOTH), NULL, NULL};

/// `names`: what the tool gives a recipe, a name a line; `solid.box` is in the space `solid`.
static Star *open(Mem *m, const StarRules *r, Text names) {
    Star *s = star_open(m, r); Val space = UNSET; Text of = {0};
    star_give(s, "print", star_native(s, &PRINT));
    star_give(s, "opts", star_native(s, &OPTS));
    star_math(s);
    for (size_t i = 0; i < names.n;) {
        size_t to = i, dot = 0;
        while (to < names.n && names.p[to] != '\n') { if (names.p[to] == '.') dot = to - i; to++; }
        Text name = {names.p + i, to - i};
        i = to + 1;
        if (!name.n) continue;
        Val v = star_host(s, &THING, str_make(s, name));
        if (!dot) { star_give(s, text_of(str_make(s, name)).p, v); continue; }
        Text in = {name.p, dot};
        if (!same_text(in, of)) { of = in; const char *p = str_make(s, in)->p; space = star_space(s, p); star_give(s, p, space); }
        star_give_in(s, space, str_make(s, (Text){name.p + dot + 1, name.n - dot - 1})->p, v);
    }
    return s;
}
static void put_place(Buf *b, const Star *s, uint32_t at) {
    int64_t line = 1, col = 1;
    for (uint32_t i = 0; i < at && i < s->text.n; i++) if (s->text.p[i] == '\n') { line++; col = 1; } else col += ((uint8_t)s->text.p[i] & 0xC0) != 0x80;
    put_int(b, star_int(line), 10, false); put_c(b, ':'); put_int(b, star_int(col), 10, false);
}
/// All that a recipe did: what it called and printed, and how it ended.
static Text answer(Star *s, Text recipe) {
    Log l = {.out = {.s = s}};
    star_keep(s, &l);
    bool ok = star_run(s, recipe.p, recipe.n);
    const StarWrong *w = star_wrong(s);
    if (ok) put_s(&l.out, "ok\n");
    else {
        put_s(&l.out, "wrong ");
        if (w->at) { put_place(&l.out, s, w->from); put_c(&l.out, '-'); put_place(&l.out, s, w->to); } else put_c(&l.out, '-');
        put_c(&l.out, ' '); star_in_put(&l.out, w->why.p, w->why.n); put_c(&l.out, '\n');
    }
    star_keep(s, NULL);
    return buf_text(&l.out);
}

// ---- files
static char *load(const char *path, size_t *n) {
    FILE *f = fopen(path, "rb"); size_t cap = 1 << 16; char *p = malloc(cap);
    if (!f || !p) { printf("no file %s\n", path); exit(1); }
    for (*n = 0;;) { size_t got = fread(p + *n, 1, cap - *n - 1, f); *n += got; if (!got) break; if (*n + 1 >= cap) { p = realloc(p, cap *= 2); if (!p) exit(1); } }
    fclose(f);
    p[*n] = 0;
    return p;
}
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static Text part(const char **p, size_t n) { Text t = {*p, n}; *p += n; return t; }
/// Whether two answers differ only in the name that is asked after: of several equally near the Rust takes what comes first in a table of its own.
static bool tied(Text a, Text b) {
    const char *with = "did you mean `"; size_t i = 0, w = strlen(with);
    while (i < a.n && i < b.n && a.p[i] == b.p[i]) i++;
    for (size_t k = i; k >= w; k--) if (a.p[k - 1] == '\n') return false; else if (!memcmp(a.p + k - w, with, w)) return k < w + 2 || a.p[k - w - 2] != ';';      // the tool's own words are the same each time
    return false;
}
/// NAMES <n>\n<names>, then for each program: <name> <bytes of it> <bytes of the answer> <calls> <steps>\n<program><answer>
static int key(const char *path, const char *only, size_t show_most) {
    size_t n, good = 0, bad = 0, ties = 0; char *all = load(path, &n), name[200]; const char *p = all, *end = all + n; size_t a, b, most;
    int took = 0;
    if (sscanf(p, "NAMES %zu\n%n", &a, &took) != 1) { printf("no key\n"); return 1; }
    p += took;
    Text names = part(&p, a);
    while (p < end && sscanf(p, "%199s %zu %zu %zu%n", name, &a, &b, &most, &took) == 4) {
        p += took + 1;
        Text recipe = part(&p, a), want = part(&p, b);
        if (only && !strstr(name, only)) continue;
        Mem m; mem_open(&m);
        StarRules r = star_rules();
        r.file = "recipe.star"; r.steps = most;
        Text got = answer(open(&m, &r, names), recipe);
        if (same_text(got, want)) good++;
        else if (tied(got, want)) ties++;
        else if (bad++ < show_most) {
            size_t i = 0;
            while (i < got.n && i < want.n && got.p[i] == want.p[i]) i++;
            while (i > 0 && got.p[i - 1] != '\n') i--;
            #define LINE(t) (int)(strcspn((t).p + i, "\n") < (t).n - i ? strcspn((t).p + i, "\n") : (t).n - i), (t).p + i
            printf("--- %s\n%.*s\n  rust: %.*s\n  c:    %.*s\n", name, (int)(recipe.n < 400 ? recipe.n : 400), recipe.p, LINE(want), LINE(got));
        }
        mem_close(&m);
    }
    printf("%zu the same, %zu but for which of the names equally near is asked after, %zu not\n", good, ties, bad);
    free(all);
    return bad != 0;
}

// ---- recipes that are spoilt
static const char *const SAMPLES[] = {
    "def post(a, x, h=0.4, *more, **words):\n    \"\"\"One post.\"\"\"\n    for i in range(3):\n        a.add(solid.box((x, i * 0.1, h), r=0.01), mat=\"Oak\", **words)\n    return [m + 1 for m in more]\n\na = Asset(\"SM_Fence\")\n"
    "for i, x in enumerate([0.1, 0.5, 0.9]):\n    if i % 2 == 0 and x > 0.2:\n        post(a, x, 0.3, 4, 5, seed=i)\n    elif not i:\n        continue\n    else:\n        print(\"%s of %d: {} {:}\" % (x, i), \"{0} {a}\".format(x, a=i))\na.done(lods=[0.5, 0.25])\n",
    "words = {\"a\": 1, \"b\": [2, (3, 4.5)], 7: None}\nwords[\"c\"] = {k: v for k, v in zip(\"abc\".elems(), range(10)) if v}\nwords[\"b\"][0] += 5\nn = 0\nfor k in sorted(words.keys(), key=lambda k: str(k), reverse=True):\n    n += len(str(words[k]))\n    print(k, repr(words[k])[::-1], \"x\" * n)\n"
    "big = 1 << 90\nprint(big // 7, big % 1000, -big, hash(\"abc\"), big * big, 7 / 2, -7 // 2, -7 % 3, 1e22, 1.5e-7, 0x1F ^ 3, ~5 | 8)\nprint(sorted([3, 1, 2]), max([1, 5, 2]), min(3, 1), all([]), any([0, 1]), \"a,b,c\".split(\",\"), \", \".join([\"x\", \"y\"]))\n",
    "def fib(n):\n    return n if n < 2 else fib(n - 1) + fib(n - 2)\ndef count():\n    seen = [0]\n    def one(by=1):\n        seen[0] += by\n        return seen[0]\n    return one\nc = count()\nx, (y, z) = 1, [2, 3]\n[c() for _ in range(5)]\nprint(fib(12), c(4), x, y, z, struct(a=1, b=\"q\").b, json.encode({\"k\": [1, 2.5, None, True]}), json.decode(\"[1, {\\\"a\\\": 2e3}]\"))\n"
    "s = \"Héllo wörld\"\nprint(s.upper(), s.title(), s[1:4], s[-3:], s.find(\"w\"), s.replace(\"l\", \"L\", 2), s.partition(\" \"), s.startswith((\"x\", \"H\")), \"%5s|%r|%x|%.3f\" % (\"a\", \"b\", 255, 1.5) if False else 0)\n",
};
static const char *const BITS[] = {"(", ")", "[", "]", "{", "}", ":", ",", "\n", "\n    ", "\t", "'", "\"", "\"\"\"", "\\", "def f(", "lambda ", "for ", " in ", "if ", "else", "return ", "*", "**", "//", "%", "<<", ">>", "-", "~", "not ", "0x", "1e999", "1e-400", "99999999999999999999999",
    ".", "..", "...", "=", "==", "+=", "None", "True", "self", "\xff", "\xc3", "é", "\xf0\x9f\x98\x80", "#", ";", "load(", "f\"{x}\"", "range(1 << 31)", "[0] * (1 << 40)", "\"%s\" % ", ".format(", "x", "a", "i", "0", "-1", "math.sqrt(", "sorted(", "dict(", "str(", "int(", "@", "$", "->", "|", "&", "\\N{", "\\u12", "|int", " = [x]\nx.append(x)\n"};
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t mix(uint64_t h, Text t) { for (size_t i = 0; i < t.n; i++) h = (h ^ (uint8_t)t.p[i]) * 1099511628211u; return h; }
static const Text NAMES = T("Asset\nsolid.box\nsolid.ball\nseed\n");
static StarRules tight(void) { StarRules r = star_rules(); r.steps = 20000; r.bytes = 8 << 20; r.seconds = 10.; return r; }
static uint64_t spoil(uint32_t from, uint32_t n, size_t *ok, size_t *told) {
    uint64_t h = 14695981039346656037u;
    for (uint32_t k = 0; k < n; k++) {
        uint32_t seed = (from + k) * 2654435761u; const char *base = SAMPLES[k % 3]; size_t len = strlen(base), cap = len + 400, m = len;
        char *t = malloc(cap);
        if (!t) exit(1);
        memcpy(t, base, len);
        for (uint32_t cuts = k < 3 ? 0 : 1 + next(&seed) % 3; cuts--;) {
            size_t at = next(&seed) % (m + 1); const char *bit = BITS[next(&seed) % (sizeof BITS / sizeof *BITS)]; size_t b = strlen(bit), gone;
            switch (next(&seed) % 4) {
                case 0: gone = next(&seed) % 12; if (gone > m - at) gone = m - at; memmove(t + at, t + at + gone, m - at - gone); m -= gone; break;
                case 1: if (at < m) t[at] = (char)next(&seed); break;
                default: if (m + b > cap) break; memmove(t + at + b, t + at, m - at); memcpy(t + at, bit, b); m += b;
            }
        }
        // To the byte, so that a step past its end is seen.
        char *own = malloc(m ? m : 1);
        if (!own) exit(1);
        memcpy(own, t, m);
        Mem mem; mem_open(&mem);
        StarRules r = tight();
        Star *s = open(&mem, &r, NAMES);
        Text a = answer(s, (Text){own, m});
        if (star_wrong(s)->wrong) ++*told; else ++*ok;
        if (star_wrong(s)->wrong && !star_wrong(s)->why.n) { printf("refused without a reason: %.*s\n", (int)m, t); exit(1); }
        h = mix(h, a);
        mem_close(&mem); free(own); free(t);
    }
    return h;
}

// ---- recipes that would go on for ever
typedef struct { const char *name, *before, *again, *after; size_t n; } Deep;
static const Deep DEEP[] = {
    {"brackets", "x = ", "(", "", 200000}, {"lists", "x = ", "[", "", 200000}, {"closed lists", "x = ", "[", "]", 100000}, {"dicts", "x = ", "{1:", "", 100000}, {"minus", "x = ", "-", "1", 200000}, {"not", "x = ", "not ", "1", 200000}, {"sum", "x = 1", " + 1", "", 200000},
    {"powers", "x = 1", " if 1 else 1", "", 100000}, {"lambdas", "x = ", "lambda: ", "1", 100000}, {"calls", "x = str", "(1)", "", 100000}, {"dots", "x = Asset", ".a", "", 200000}, {"places", "x = [1]", "[0]", "", 100000}, {"ands", "x = 1", " and 1", "", 200000},
    {"elifs", "if 0: pass\n", "elif 0: pass\n", "", 100000}, {"words", "x = \"", "a", "\"", 2000000}, {"digits", "x = 1", "0", "", 200000}, {"lines", "", "\n", "", 2000000}, {"fors", "x = [0 ", "for i in [1] ", "]", 50000}, {"commas", "x = (", "1,", ")", 300000}, {"targets", "", "(", "", 50000},
    {"blocks", "", "if 1:\n", "", 5000}, {"open text", "x = \"\"\"", "\n\"", "", 200000}, {"loops", "for i in range(100000):\n    x = [0]", "\n    x += x", "", 60}};
static const char *const ENDLESS[] = {
    "x = struct(**{str(300000 - i): 1 for i in range(130000)})\ndir(x)", "x = struct(**{str(90000 - i): 1 for i in range(60000)})\ny = struct(**{str(30001 + i): 1 for i in range(60000)})\n[x == y for i in range(9)]",
    "x = struct(**{str(300000 - i): 1 for i in range(130000)})\nsorted([x, x])",
    "x = int\nfor i in range(30000): x = list[list[list[list[list[list[list[list[x]]]]]]]]\ndef f(a: x): pass\nf(1)", "x = int\nfor i in range(100000): x = (x,)\ndef f(a: x): pass\nf(1)", "x = int\ny = int\nfor i in range(100000):\n  x = list[x]\n  y = list[y]\nx | y",
    "x = int\nfor i in range(100000): x = x | dict[x, x]",
    "def f(): return f()\nf()", "def f(n): return [f(n + 1)]\nf(0)", "f = lambda g: g(g)\nf(f)", "for a in range(1 << 30):\n  for b in range(1 << 30):\n    c = a", "[a for a in range(2000000000)]", "x = [a * b for a in range(100000) for b in range(100000)]",
    "x = \"a\" * (1 << 40)", "x = [1, 2] * (1 << 62)", "x = \"ab\"\nfor i in range(100): x += x", "x = [1]\nfor i in range(100): x += x", "x = 1 << 100000000000", "x = 1 << (1 << 70)", "x = 3\nfor i in range(100): x = x * x", "x = []\nfor i in range(100000): x = [x]\nprint(x)",
    "x = []\nfor i in range(100000): x = [x]\nprint(x == [x])", "x = []\nfor i in range(100000): x = (x,)\nhash(x)", "x = ()\nfor i in range(100000): x = (x,)\n{x: 1}", "x = []\nx.append(x)\nprint(x, str(x), x == x, len(repr(x)))", "x = {}\nx[1] = x\nprint(x)\njson.encode(x)", "x = [1]\ny = [x]\nx.append(y)\nprint(x == y)",
    "list(range(1 << 31 - 1))", "sorted(range(100000000))", "\"%s\" % ((\"a\" * 1000000,) * 100)", "\",\".join([\"abc\" * 100000] * 100000)", "\"a\".replace(\"\", \"b\" * 1000000).replace(\"b\", \"c\" * 1000000)", "\"{0}{0}{0}{0}\".format(\"a\" * 3000000)", "str(1 << 3000000)", "int(\"9\" * 3000000)", "print(-(1 << 63) // -1, -(1 << 63) % -1, abs(-(1 << 63)), -(-(1 << 63)))",
    "x = [1, 2, 3]\nfor i in x: x.append(i)", "x = {1: 2}\nfor i in x: x[i + 1] = 1", "def f(*a): return f(*a, *a)\nf(1)", "def f(*a): return f(1, *a)\nf(1)", "any([1 // 0])", "sorted([3, 1, 2], key=lambda x: sorted([1], key=lambda y: x // 0))", "map(lambda x: map(lambda y: y, range(100000000)), range(100))", "zip(*([range(1000000)] * 1000))",
    "max(range(1000000000))", "x = \"a\" * 100000\n[x.find(\"b\") for i in range(100000)]", "x = {i: i for i in range(100000000)}", "a = [[]] * 1000000\na == list(a)", "x = \"\\u00e9\" * 1000000\n[x[-1] for i in range(1000000)]", "partial(partial, partial)(partial)()", "x = [0]\nx[0] = x\nx[0][0][0] += [1]\nsorted([x, x])", "json.decode(\"[\" * 1000000)", "dir(1 << 80)", "\"x\".elems()[0]", "getattr([], \"append\")(getattr)",
    "[1].index([\"\\u00e9\"] * 100000)",                    // the reason repeats it
};
/// What there is no room for ends there, whatever time it may have.
static const char *const TOO_LONG[] = {"json.encode([((1, 1, 1) * 75808, 1e9, 1e-300)] * 100402)", "str([[1] * 100000] * 100000)", "\"%s\" % [[1] * 100000] * 100000", "repr({i: [1] * 100000 for i in range(100000)})"};
static size_t stopped, ran;
static double may_take = 1.;
static void one(const char *name, Text t, bool show) {
    Mem m; mem_open(&m);
    StarRules r = tight();
    r.steps = 300000; r.bytes = 64 << 20; r.seconds = may_take;
    char *own = malloc(t.n + 1);
    if (!own) exit(1);
    memcpy(own, t.p, t.n);
    Star *s = open(&m, &r, NAMES);
    clock_t from = clock();                             // the work, not the time: a busy PC may keep it waiting
    answer(s, (Text){own, t.n});
    const StarWrong *w = star_wrong(s);
    if (w->wrong) stopped++; else ran++;
    if (w->wrong && w->why.n > 17000) { printf("%s: a reason of %zu letters\n", name, w->why.n); exit(1); }
    if (show) printf("%s: %.*s\n", name, (int)(w->wrong ? w->why.n < 120 ? w->why.n : 120 : 2), w->wrong ? w->why.p : "ok");
    const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
    const char *slow = getenv("LONG");                  // check.sh's word for a slow machine: seconds a run may take, 300 on this PC
    const double most_ = 15. * (slow && atof(slow) > 300. ? atof(slow) / 300. : 1.);
    if (took > most_) { printf("%s took %.1f s\n", name, took); exit(1); }
    mem_close(&m); free(own);
}
static void deep(void) {
    for (size_t i = 0; i < sizeof DEEP / sizeof *DEEP; i++) for (size_t n = 10; ; n = n * 10 < DEEP[i].n ? n * 10 : DEEP[i].n) {
        const Deep *d = &DEEP[i]; size_t a = strlen(d->before), b = strlen(d->again), c = strlen(d->after); char *t = malloc(a + n * (b + c) + 2), *p = t;
        if (!t) exit(1);
        memcpy(p, d->before, a); p += a;
        for (size_t k = 0; k < n; k++) { memcpy(p, d->again, b); p += b; }
        for (size_t k = 0; k < (c && d->after[0] == ']' ? n : 1); k++) { memcpy(p, d->after, c); p += c; }
        *p++ = '\n';
        char name[80]; snprintf(name, sizeof name, "%s %zu", d->name, n);
        one(name, (Text){t, (size_t)(p - t)}, true);
        free(t);
        if (n >= d->n) break;
    }
    for (size_t i = 0; i < sizeof ENDLESS / sizeof *ENDLESS; i++) one(ENDLESS[i], (Text){ENDLESS[i], strlen(ENDLESS[i])}, true);
    may_take = 0.;
    for (size_t i = 0; i < sizeof TOO_LONG / sizeof *TOO_LONG; i++) one(TOO_LONG[i], (Text){TOO_LONG[i], strlen(TOO_LONG[i])}, true);
    printf("%zu ran, %zu were stopped\n", ran, stopped);
}

// ---- where a call was led from
static Val where_(Star *s, Val self, const Val *a, const Native *of) {
    (void)self; (void)a; (void)of;
    Log *l = star_of(s); uint32_t line, col;
    star_here(s, &line, &col);
    put_int(&l->out, star_int(line), 10, false); put_c(&l->out, ' '); put_int(&l->out, star_int(star_led(s)), 10, false); put_c(&l->out, '\n');
    return star_none();
}
static const Native WHERE = {"where", where_, PARAMS(REST), NULL, NULL};
/// The call's own line, and the one outside every def; none where no def runs, and none once a def has come back.
static int led(void) {
    static const char TEXT[] = "where()\ndef inner():\n    where()\ndef outer():\n    inner()\n    where()\ninner()\n[outer() for i in range(2)]\nwhere(inner())\n(lambda: where())()\nwhere()\n",
        WANT[] = "1 0\n3 7\n3 8\n6 8\n3 8\n6 8\n3 9\n9 0\n10 10\n11 0\nok\n";
    Mem m; mem_open(&m);
    Star *s = open(&m, NULL, (Text){0});
    star_give(s, "where", star_native(s, &WHERE));
    const Text o = answer(s, T(TEXT));
    const bool same = o.n == sizeof WANT - 1 && !memcmp(o.p, WANT, o.n);
    printf("%s\n", same ? "each call was led from where it was" : "");
    if (!same) printf("%.*s", (int)o.n, o.p);
    mem_close(&m);
    return !same;
}

// ---- a text filled in, by both ways of saying it
static int fill(void) {
    static const char *const OF[][2] = {
        {"\"Wall_%02d %03d|%5d|%-5d|%+d|%05d\" % (3, 12, 7, 7, 7, -42)", "Wall_03 012|    7|7    |+7|-0042"}, {"\"%.2f %.0f %8.3f|%-8.1f|%08.2f\" % (3.14159, 2.5, 1.5, 2.25, -3.14159)", "3.14 2    1.500|2.2     |-0003.14"},
        {"\"%.1e %.3g %4x|%5s|%-5s|%.2s\" % (12345.678, 0.00012345, 255, \"ab\", \"ab\", \"abcdef\")", "1.2e+04 0.000123   ff|   ab|ab   |ab"}, {"\"\u00e9%4s|%d%% %s %f\" % (\"\u00e9\", 50, 1.5, 1.5)", "\u00e9   \u00e9|50% 1.5 1.500000"},
        {"\"{:02d} {:>5} {:<5}| {:^7} {:.1f} {:+.2f}\".format(7, \"ab\", \"cd\", \"mid\", 2.25, 1.0)", "07    ab cd   |   mid   2.2 +1.00"}, {"\"{0:03d}-{n:*^9} {:}\".replace(\" {:}\", \"\").format(5, n=\"hi\")", "005-***hi****"},
        {"\"{:.0%} {:.3} {:06.2f} {:x} {!r} {}\".format(0.256, \"abcdef\", -1.5, 255, \"q\", 2.5)", "26% abc -01.50 ff \"q\" 2.5"}, {"\"{:=+7d}|{:,<4}\".format(12, 3)", "+    12|3,,,"},
        {"sum([1, 2.5], 3), sum([]), sum([2 for i in range(5)])", "6.5 0 10"}, {"sum(3)", "not supported on type `int`"}, {"sum([1, \"a\"])", "there is a string among them"}, {"sum([1], \"a\")", "Type of parameter `start`"}, {"\"%500d\" % 3", "at most 400 letters"}, {"\"{:.99f}\".format(3)", "at most 400 letters"}, {"\"{:q}\".format(1)", "Unknown format `q`"}, {"\"{:.f}\".format(1)", "no number after it"}, {"\"{:d}\".format(\"x\")", "for a whole number"},
        {"\"{:.2f}\".format(\"x\")", "for a number"}, {"\"%0\" % 3", "Incomplete format"}, {"\"%2q\" % 3", "Unsupported format character: 'q'"}, {"\"%999999999999999999999999d\" % 3", "at most 400"}, {"\"{:300}{:.60f}\".format(\"a\", 1e308) and \"ran\"", "ran"}};
    size_t bad = 0;
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        Mem m; mem_open(&m);
        Star *s = open(&m, NULL, (Text){0}); Buf b = {.s = s};
        put_s(&b, "print("); put_s(&b, OF[i][0]); put_s(&b, ")");
        const Text o = answer(s, buf_text(&b)), all = {o.p, o.n}; size_t at;
        if (!text_find(all, (Text){OF[i][1], strlen(OF[i][1])}, &at) || (i < 8 && (at || all.p[strlen(OF[i][1])] != '\n'))) { bad++; printf("%s: %.*s", OF[i][0], (int)o.n, o.p); }
        mem_close(&m);
    }
    if (!bad) printf("%zu texts filled in\n", sizeof OF / sizeof *OF);
    return bad != 0;
}

// ---- threads
static void *racer(void *at) { size_t ok = 0, told = 0; *(uint64_t *)at = spoil(0, 60, &ok, &told); return NULL; }
static int race(int n) {
    pthread_t t[16]; uint64_t h[16];
    if (n < 1 || n > 16) return 1;
    for (int i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racer, &h[i])) return 1;
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (h[i] != h[0]) { printf("two threads came to different ends\n"); return 1; }
    printf("%d threads came to the same end\n", n);
    return 0;
}

int main(int n, char **a) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char *what = n > 1 ? a[1] : "";
    if (!strcmp(what, "key") && n > 2) return key(a[2], n > 3 ? a[3] : NULL, n > 4 ? strtoul(a[4], NULL, 10) : 12);
    if (!strcmp(what, "spoil") && n > 2) {
        size_t ok = 0, told = 0; uint32_t many = (uint32_t)strtoul(a[2], NULL, 10);
        uint64_t h = spoil(n > 3 ? (uint32_t)strtoul(a[3], NULL, 10) : 0, many, &ok, &told);
        printf("%zu ran, %zu were refused, %016llx\n", ok, told, (unsigned long long)h);
        return 0;
    }
    if (!strcmp(what, "led")) return led();
    if (!strcmp(what, "fill")) return fill();
    if (!strcmp(what, "deep")) { deep(); return 0; }
    if (!strcmp(what, "race") && n > 2) return race(atoi(a[2]));
    if ((!strcmp(what, "run") || !strcmp(what, "speed")) && n > 2) {
        size_t len, m = 0; char *t = load(a[2], &len), *names = n > (what[0] == 'r' ? 3 : 4) ? load(a[what[0] == 'r' ? 3 : 4], &m) : NULL; double best = 1e9;
        for (int k = what[0] == 's' && n > 3 ? atoi(a[3]) : 1; k > 0; k--) {
            Mem mem; mem_open(&mem);
            double from = now();
            Star *s = open(&mem, NULL, (Text){names ? names : "", m});
            Text o = answer(s, (Text){t, len});
            double took = now() - from;
            if (took < best) best = took;
            if (k == 1 && what[0] == 'r') printf("%.*s", (int)o.n, o.p);
            if (k == 1 && what[0] == 's') printf("%.3f ms, %zu steps, %s\n", best * 1e3, star_steps(s), star_wrong(s)->wrong ? "refused" : "ran");
            mem_close(&mem);
        }
        free(t); free(names);
        return 0;
    }
    printf("test run|key|spoil|deep|race|speed\n");
    return 1;
}
