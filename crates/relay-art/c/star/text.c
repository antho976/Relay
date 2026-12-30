// Text: what its letters are, its methods, and the two ways a text is filled in ("%s" % x and "{}".format(x)).
#define _GNU_SOURCE
#include "star/in.h"
#include "star/letters.h"

// ---- letters
uint32_t star_in_letter(const char **p, const char *end) {
    const uint8_t *q = (const uint8_t *)*p;
    uint32_t c = *q;
    size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    if (n > (size_t)(end - *p)) { *p = end; return 0xFFFD; }
    *p += n;
    if (n == 1) return c;
    if (n == 2) return (c & 31) << 6 | (q[1] & 63);
    if (n == 3) return (c & 15) << 12 | (uint32_t)(q[1] & 63) << 6 | (q[2] & 63);
    return (c & 7) << 18 | (uint32_t)(q[1] & 63) << 12 | (uint32_t)(q[2] & 63) << 6 | (q[3] & 63);
}
static uint32_t letter_back(const char *start, const char **end) {
    const char *p = *end - 1;
    while (p > start && ((uint8_t)*p & 0xC0) == 0x80) p--;
    const char *q = p;
    uint32_t c = star_in_letter(&q, *end);
    *end = p;
    return c;
}
bool good_text(const char *text, size_t n) {
    const uint8_t *p = (const uint8_t *)text;
    for (size_t i = 0; i < n;) {
        uint32_t c = p[i];
        if (c < 0x80) { i++; continue; }
        size_t k = c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        if (!k || k > n - i) return false;
        for (size_t j = 1; j < k; j++) if ((p[i + j] & 0xC0) != 0x80) return false;
        if ((c == 0xE0 && p[i + 1] < 0xA0) || (c == 0xED && p[i + 1] > 0x9F) || (c == 0xF0 && p[i + 1] < 0x90) || (c == 0xF4 && p[i + 1] > 0x8F)) return false;
        i += k;
    }
    return true;
}
static bool among(uint32_t c, const uint32_t (*runs)[2], size_t n) {
    size_t lo = 0, hi = n;
    while (lo < hi) { size_t m = (lo + hi) / 2; if (runs[m][1] < c) lo = m + 1; else hi = m; }
    return lo < n && runs[lo][0] <= c;
}
#define AMONG(c, runs) among(c, runs, sizeof(runs) / sizeof *(runs))
bool is_alpha(uint32_t c) { return c < 0x80 ? (c | 32) >= 'a' && (c | 32) <= 'z' : AMONG(c, ALPHA); }
bool is_numeric(uint32_t c) { return c < 0x80 ? c >= '0' && c <= '9' : AMONG(c, NUMERIC); }
bool is_space(uint32_t c) { return c < 0x80 ? c == ' ' || (c >= 9 && c <= 13) : AMONG(c, SPACE); }
static bool is_upper(uint32_t c) { return AMONG(c, UPPER); }
static bool is_lower(uint32_t c) { return AMONG(c, LOWER); }
static void put_case(Buf *b, uint32_t c, const Case *runs, size_t n, const uint32_t (*more)[4], size_t n_more) {
    size_t lo = 0, hi = n_more;
    while (lo < hi) { size_t m = (lo + hi) / 2; if (more[m][0] < c) lo = m + 1; else hi = m; }
    if (lo < n_more && more[lo][0] == c) { for (int k = 1; k < 4; k++) if (more[lo][k]) put_letter(b, more[lo][k]); return; }
    lo = 0; hi = n;
    while (lo < hi) { size_t m = (lo + hi) / 2; if (runs[m].to < c) lo = m + 1; else hi = m; }
    if (lo < n && runs[lo].from <= c && (c - runs[lo].from) % runs[lo].step == 0) c = (uint32_t)((int32_t)c + runs[lo].add);
    put_letter(b, c);
}
#define MANY(a) a, sizeof(a) / sizeof *(a)
static void put_upper(Buf *b, uint32_t c) { if (c < 0x80) put_c(b, (char)(c >= 'a' && c <= 'z' ? c - 32 : c)); else put_case(b, c, MANY(TO_UPPER), MANY(TO_UPPER_MORE)); }
static void put_lower(Buf *b, uint32_t c) { if (c < 0x80) put_c(b, (char)(c >= 'A' && c <= 'Z' ? c + 32 : c)); else put_case(b, c, MANY(TO_LOWER), MANY(TO_LOWER_MORE)); }

// ---- texts as things
Str *str_new(Star *s, size_t n) {
    if (n >= 1 << 12 && !star_in_afford(s, n, 1)) return s->empty;
    Str *t = star_in_room(s, sizeof *t + n);
    t->n = n;
    return t;
}
Str *str_make(Star *s, Text t) {
    if (!t.n) return s->empty;
    if (t.n == 1 && (uint8_t)t.p[0] < 128) return s->letters[(uint8_t)t.p[0]];
    Str *o = str_new(s, t.n);
    if (o->n) memcpy(o->p, t.p, t.n);
    return o;
}
uint32_t str_hash(Str *t) {
    if (t->hashed) return t->hash;
    uint64_t h = 0xCBF29CE484222325;
    size_t i = 0;
    for (; i + 8 <= t->n; i += 8) { uint64_t v; memcpy(&v, t->p + i, 8); h = (h ^ v) * 0x9E3779B97F4A7C15; h ^= h >> 32; }
    for (; i < t->n; i++) h = (h ^ (uint8_t)t->p[i]) * 0x100000001B3;
    h ^= h >> 29; h *= 0xBF58476D1CE4E5B9; h ^= h >> 32;
    t->hash = (uint32_t)h; t->hashed = true;
    return t->hash;
}
Str *str_word(Star *s, Text t) {
    Str *o = str_make(s, t);
    Pair *p = dict_text(&s->words, o);
    if (p) return p->key.text;
    dict_set(s, &s->words, val_of(V_TEXT, o), str_hash(o), star_none());
    return o;
}
size_t str_chars(Str *t) {
    if (!t->chars) for (size_t i = 0; i < t->n; i++) t->chars += ((uint8_t)t->p[i] & 0xC0) != 0x80;
    return t->chars;
}
Val star_text(Star *s, Text t) { return val_of(V_TEXT, str_make(s, t)); }
static Val done(const Buf *b) { return b->s->failed ? WRONG : star_text(b->s, buf_text(b)); }

static const char HEX[] = "0123456789abcdef";
static void put_hex(Buf *b, uint32_t c, int n) { while (n-- > 0) put_c(b, HEX[c >> (4 * n) & 15]); }
void put_repr(Buf *b, Text t) {
    put_c(b, '"');
    const char *p = t.p, *end = t.p + t.n;
    while (p < end) {
        // As much at once as needs no care.
        const char *q = p;
        while (q < end && (uint8_t)*q >= 0x20 && (uint8_t)*q < 0x7f && *q != '"' && *q != '\\') q++;
        star_in_put(b, p, (size_t)(q - p));
        if (q == end) break;
        p = q;
        uint32_t c = star_in_letter(&p, end);
        if (c == '\n') put_s(b, "\\n");
        else if (c == '\r') put_s(b, "\\r");
        else if (c == '\t') put_s(b, "\\t");
        else if (c == '\\') put_s(b, "\\\\");
        else if (c == '"') put_s(b, "\\\"");
        else if (c < 0x100) { put_s(b, "\\x"); put_hex(b, c, 2); }
        else if (is_alpha(c) || is_numeric(c)) put_letter(b, c);
        else if (c < 0x10000) { put_s(b, "\\u"); put_hex(b, c, 4); }
        else { put_s(b, "\\U"); put_hex(b, c, 8); }
    }
    put_c(b, '"');
}
bool star_escaped(uint32_t c) { return c < 0x20 || c == 0x7f || (c >= 0x80 && AMONG(c, ESCAPED)); }
static void put_debug_letter(Buf *b, uint32_t c, char quote) {
    if (c == 0) put_s(b, "\\0");
    else if (c == '\n') put_s(b, "\\n");
    else if (c == '\r') put_s(b, "\\r");
    else if (c == '\t') put_s(b, "\\t");
    else if (c == '\\' || c == (uint8_t)quote) { put_c(b, '\\'); put_c(b, (char)c); }
    else if (star_escaped(c)) {
        put_s(b, "\\u{");
        int n = 1;
        while (n < 6 && c >> (4 * n)) n++;
        put_hex(b, c, n);
        put_c(b, '}');
    } else put_letter(b, c);
}
void put_debug(Buf *b, Text t) {
    put_c(b, '"');
    for (const char *p = t.p, *end = t.p + t.n; p < end;) put_debug_letter(b, star_in_letter(&p, end), '"');
    put_c(b, '"');
}

// ---- a part of a text, counted in letters
bool text_find(Text in, Text what, size_t *at) {
    if (!what.n) { *at = 0; return true; }
    const char *p = in.n ? memmem(in.p, in.n, what.p, what.n) : NULL;
    if (p) *at = (size_t)(p - in.p);
    return p != NULL;
}
static bool find_last(Star *s, Text in, Text what, size_t *at) {
    if (what.n > in.n) return false;
    for (size_t i = in.n - what.n + 1; i-- > 0;) {
        if (!what.n || (in.p[i] == what.p[0] && memcmp(in.p + i, what.p, what.n) == 0)) { *at = i; return true; }
        if (in.p[i] == what.p[0] && !star_in_tock(s, 1 + what.n / 64)) return false;
    }
    return false;
}
static bool begins(Text t, Text w) { return t.n >= w.n && (!w.n || memcmp(t.p, w.p, w.n) == 0); }
static bool ends(Text t, Text w) { return t.n >= w.n && (!w.n || memcmp(t.p + t.n - w.n, w.p, w.n) == 0); }
/// Where the letter `n` begins; false: the text is shorter. `n` may be its length.
static bool jump(Str *t, size_t from, size_t n, size_t *at) {
    if (str_chars(t) == t->n) { *at = from + n; return n <= t->n - from; }
    size_t i = from;
    for (; n; n--) {
        if (i >= t->n) return false;
        i++;
        while (i < t->n && ((uint8_t)t->p[i] & 0xC0) == 0x80) i++;
    }
    *at = i;
    return true;
}
/// The part between two places as the methods and t[a:b] count them. False: there is none, which differs from an empty one.
static bool part(Str *t, bool has_from, int64_t from, bool has_to, int64_t to, Text *out, size_t *chars) {
    int64_t len = (int64_t)str_chars(t);
    if (has_from && has_to && (from >= 0) == (to >= 0) && from > to) return false;
    bool plain = (!has_from || from >= 0) && (!has_to || (to >= 0 && (!has_from || to >= from)));
    if (!has_from) from = 0;
    if (!has_to) to = len;
    if (plain) {
        if (from > len) return false;
        if (to > len) to = len;
    } else {
        if (from < 0) from += len;
        if (to < 0) to += len;
        from = from < 0 ? 0 : from > len ? len : from;
        to = to < 0 ? 0 : to > len ? len : to;
        if (from > to) return false;
    }
    size_t a = 0, b = 0;
    if (!jump(t, 0, (size_t)from, &a) || !jump(t, a, (size_t)(to - from), &b)) return false;
    *out = (Text){t->p + a, b - a}; *chars = (size_t)from;
    return true;
}
Val text_at(Star *s, Str *t, Val at) {
    int32_t i;
    if (!as_32(s, at, "Type of parameters mismatch, expected `int`, actual `%e`", &i)) return WRONG;
    int64_t len = (int64_t)str_chars(t), k = i < 0 ? i + len : i;
    size_t a = 0;
    if (k < 0 || k >= len || !jump(t, 0, (size_t)k, &a)) return star_fail(s, len ? "Index `%i` is out of bound: there are %i letters, 0 to %i" : "Index `%i` is out of bound: the text is empty", (int64_t)i, (int64_t)len, (int64_t)len - 1);
    const char *p = t->p + a;
    star_in_letter(&p, t->p + t->n);
    return star_text(s, (Text){t->p + a, (size_t)(p - t->p) - a});
}
Val text_slice(Star *s, Str *t, Val from, Val to, Val step) {
    if (given(step) && !(step.kind == V_INT && step.i == 1)) {
        // By steps: through a list of its letters.
        size_t n = str_chars(t);
        if (!star_in_afford(s, n, sizeof(Val)) || n > INT32_MAX) return WRONG;
        List l = {.p = star_in_room(s, n * sizeof(Val)), .n = n, .cap = n};
        const char *p = t->p, *end = t->p + t->n;
        for (size_t i = 0; i < n; i++) { const char *q = p; star_in_letter(&p, end); l.p[i] = star_text(s, (Text){q, (size_t)(p - q)}); }
        Val v = get_slice(s, val_of(V_LIST, &l), from, to, step);
        if (wrong(v)) return v;
        Buf b = {.s = s};
        for (size_t i = 0; i < v.list->n; i++) star_in_put(&b, v.list->p[i].text->p, v.list->p[i].text->n);
        return done(&b);
    }
    int32_t a = 0, z = 0;
    if (given(from) && !as_32(s, from, "Expected `int`, but got `%e`", &a)) return WRONG;
    if (given(to) && !as_32(s, to, "Expected `int`, but got `%e`", &z)) return WRONG;
    Text o; size_t at;
    return part(t, given(from), a, given(to), z, &o, &at) ? star_text(s, o) : val_of(V_TEXT, s->empty);
}

// ---- methods
#define FN(name) static Val name(Star *s, Val self, const Val *a, const Native *of)
#define UNUSED (void)s, (void)self, (void)a, (void)of
static Text self_text(Val self) { return text_of(self.text); }
static bool some(Val v) { return given(v) && v.kind != V_NONE; }
static bool part_of(Val self, const Val *a, Text *in, size_t *from) { return part(self.text, some(a[1]), a[1].i, some(a[2]), a[2].i, in, from); }
static int64_t chars_in(const char *p, size_t n) { int64_t c = 0; for (size_t i = 0; i < n; i++) c += ((uint8_t)p[i] & 0xC0) != 0x80; return c; }

FN(t_elems) { UNUSED; Chars *c = star_in_room(s, sizeof *c); c->of = self.text; c->chars = of->more != NULL; return val_of(V_CHARS, c); }
FN(t_capitalize) {
    UNUSED;
    Buf b = {.s = s}; Text t = self_text(self); const char *p = t.p, *end = t.p + t.n;
    if (p < end) put_upper(&b, star_in_letter(&p, end));
    while (p < end) put_lower(&b, star_in_letter(&p, end));
    return done(&b);
}
FN(t_title) {
    UNUSED;
    Buf b = {.s = s}; Text t = self_text(self); bool first = true;
    for (const char *p = t.p, *end = t.p + t.n; p < end;) {
        uint32_t c = star_in_letter(&p, end); bool al = is_alpha(c);
        if (al && first) put_upper(&b, c); else put_lower(&b, c);
        first = !al;
    }
    return done(&b);
}
FN(t_upper) { UNUSED; Buf b = {.s = s}; Text t = self_text(self); for (const char *p = t.p, *end = t.p + t.n; p < end;) put_upper(&b, star_in_letter(&p, end)); return done(&b); }
FN(t_lower) {
    UNUSED;
    Buf b = {.s = s}; Text t = self_text(self); const char *end = t.p + t.n;
    for (const char *p = t.p; p < end;) {
        const char *at = p;
        uint32_t c = star_in_letter(&p, end);
        if (c != 0x3A3) { put_lower(&b, c); continue; }
        // A sigma that ends a word has a form of its own.
        bool before = false, after = false;
        for (const char *q = at; q > t.p;) { uint32_t x = letter_back(t.p, &q); if (!AMONG(x, IGNORED)) { before = AMONG(x, CASED); break; } }
        for (const char *q = p; q < end;) { uint32_t x = star_in_letter(&q, end); if (!AMONG(x, IGNORED)) { after = AMONG(x, CASED); break; } }
        put_letter(&b, before && !after ? 0x3C2 : 0x3C3);
        if (!tick(s)) return WRONG;
    }
    return done(&b);
}
Text text_low(Star *s, Text t) { Val v = t_lower(s, val_of(V_TEXT, str_make(s, t)), NULL, NULL); return wrong(v) ? (Text){0} : text_of(v.text); }
FN(t_count) {
    UNUSED;
    Text in, w = text_of(a[0].text); size_t from, at; int64_t n = 0;
    if (!part_of(self, a, &in, &from)) return star_int(0);
    if (!w.n) return star_int((int32_t)(chars_in(in.p, in.n) + 1));
    while (text_find(in, w, &at)) { n++; in.p += at + w.n; in.n -= at + w.n; }
    return star_int((int32_t)n);
}
FN(t_begins) {
    UNUSED;
    Text in; size_t from; bool (*is)(Text, Text) = of->more ? begins : ends;
    if (!part_of(self, a, &in, &from)) return star_bool(false);
    if (a[0].kind == V_TEXT) return star_bool(is(in, text_of(a[0].text)));
    const Tuple *t = tuple_of(a[0]);
    for (size_t i = 0; i < t->n; i++) if (is(in, text_of(t->p[i].text))) return star_bool(true);
    return star_bool(false);
}
enum { FIRST = 1, LAST = 2, MUST = 4 };
static const int FIND = FIRST, RFIND = LAST, INDEX = FIRST | MUST, RINDEX = LAST | MUST;
FN(t_find) {
    UNUSED;
    Text in, w = text_of(a[0].text); size_t from, at; int how = *(const int *)of->more;
    if (part_of(self, a, &in, &from) && (how & LAST ? find_last(s, in, w, &at) : text_find(in, w, &at)))
        return star_int((int32_t)((int64_t)from + chars_in(in.p, at)));
    if (s->failed) return WRONG;
    return how & MUST ? star_fail(s, "Substring '%t' not found in '%t'", w, self_text(self)) : star_int(-1);
}
static bool is_alnum(uint32_t c) { return is_alpha(c) || is_numeric(c); }
typedef struct { bool (*is)(uint32_t); } Every;
static const Every ALNUM = {is_alnum}, LETTERS = {is_alpha}, DIGIT = {is_numeric}, SPACES = {is_space};
FN(t_every) {
    UNUSED;
    Text t = self_text(self);
    for (const char *p = t.p, *end = t.p + t.n; p < end;) if (!((const Every *)of->more)->is(star_in_letter(&p, end))) return star_bool(false);
    return star_bool(t.n != 0);
}
FN(t_case) {
    UNUSED;
    Text t = self_text(self); bool any = false, up = of->more != NULL;
    for (const char *p = t.p, *end = t.p + t.n; p < end;) {
        uint32_t c = star_in_letter(&p, end);
        if (up ? is_lower(c) : is_upper(c)) return star_bool(false);
        any |= up ? is_upper(c) : is_lower(c);
    }
    return star_bool(any);
}
FN(t_istitle) {
    UNUSED;
    Text t = self_text(self); bool any = false, first = true;
    for (const char *p = t.p, *end = t.p + t.n; p < end;) {
        uint32_t c = star_in_letter(&p, end);
        if (!is_alpha(c)) { first = true; continue; }
        if (first ? is_lower(c) : is_upper(c)) return star_bool(false);
        any = true; first = false;
    }
    return star_bool(any);
}
FN(t_join) {
    UNUSED;
    Buf b = {.s = s}; Walk w; Val v; size_t n = 0; Val only = UNSET;
    if (!star_in_walk(s, &w, a[0])) return WRONG;
    while (walk_next(s, &w, &v)) {
        if (v.kind != V_TEXT) { star_fail(s, "Type of parameter `to_join` doesn't match, expected `str`, actual `%e`", v); break; }
        if (n++) { if (n == 2) star_in_put(&b, only.text->p, only.text->n); star_in_put(&b, self.text->p, self.text->n); star_in_put(&b, v.text->p, v.text->n); }
        else only = v;
    }
    walk_end(&w);
    return s->failed ? WRONG : n == 1 ? only : done(&b);
}
static bool holds(Text t, uint32_t c) { for (const char *p = t.p, *end = t.p + t.n; p < end;) if (star_in_letter(&p, end) == c) return true; return false; }
FN(t_strip) {
    UNUSED;
    Text t = self_text(self); int how = *(const int *)of->more; const char *p = t.p, *end = t.p + t.n;
    bool of_these = given(a[0]); Text these = of_these ? text_of(a[0].text) : T("");
    if (how & FIRST) while (p < end) { const char *q = p; uint32_t c = star_in_letter(&q, end); if (!(of_these ? holds(these, c) : is_space(c)) || !star_in_tock(s, 1 + these.n / 16)) break; p = q; }
    if (how & LAST) while (p < end) { const char *q = end; uint32_t c = letter_back(p, &q); if (!(of_these ? holds(these, c) : is_space(c)) || !star_in_tock(s, 1 + these.n / 16)) break; end = q; }
    return s->failed ? WRONG : (size_t)(end - p) == t.n ? self : star_text(s, (Text){p, (size_t)(end - p)});
}
FN(t_partition) {
    UNUSED;
    Text t = self_text(self), w = text_of(a[0].text); size_t at; bool last = of->more != NULL; Val none = val_of(V_TEXT, s->empty);
    if (!w.n) return star_fail(s, "Empty separator cannot be used for partitioning");
    Val o[3] = {last ? none : self, none, last ? self : none};
    if (last ? find_last(s, t, w, &at) : text_find(t, w, &at)) {
        o[0] = star_text(s, (Text){t.p, at}); o[1] = a[0]; o[2] = star_text(s, (Text){t.p + at + w.n, t.n - at - w.n});
    }
    return s->failed ? WRONG : star_tuple(s, o, 3);
}
FN(t_replace) {
    UNUSED;
    Text t = self_text(self), old = text_of(a[0].text), new = text_of(a[1].text); size_t at; Buf b = {.s = s};
    int64_t left = given(a[2]) ? a[2].i : INT64_MAX;
    if (left < 0) return star_fail(s, "Replace final argument was negative '%i'", left);
    if (!old.n) {
        // Before every letter, and at the end.
        const char *p = t.p, *end = t.p + t.n;
        for (; left > 0; left--) {
            star_in_put(&b, new.p, new.n);
            if (p == end) break;
            const char *q = p;
            star_in_letter(&p, end);
            star_in_put(&b, q, (size_t)(p - q));
            if (s->failed) return WRONG;
        }
        star_in_put(&b, p, (size_t)(end - p));
        return done(&b);
    }
    if (left > 0 && !text_find(t, old, &at)) return self;
    for (; left > 0 && text_find(t, old, &at); left--) {
        star_in_put(&b, t.p, at); star_in_put(&b, new.p, new.n);
        t.p += at + old.n; t.n -= at + old.n;
        if (s->failed) return WRONG;
    }
    star_in_put(&b, t.p, t.n);
    return done(&b);
}
static void turn_round(List *l) { for (size_t i = 0, j = l->n; i + 1 < j; i++) { Val v = l->p[i]; l->p[i] = l->p[--j]; l->p[j] = v; } }
FN(t_split) {
    UNUSED;
    Text t = self_text(self); size_t at; bool last = of->more != NULL;
    int64_t most = some(a[1]) && a[1].i >= 0 ? a[1].i : INT64_MAX;              // cuts, not parts
    Val out = star_list(s, NULL, 0); List *l = out.list;
    if (!some(a[0])) {
        // Between spaces, however many. The part after the last cut stays as it is, its other end's spaces too.
        const char *p = t.p, *end = t.p + t.n;
        while (p < end) {
            const char *q = last ? end : p, *was = q;
            uint32_t c = last ? letter_back(p, &q) : star_in_letter(&q, end);
            if (is_space(c)) { if (last) end = q; else p = q; continue; }
            if (most-- == 0) q = last ? p : end;
            else for (; last ? q > p : q < end;) { was = q; if (is_space(last ? letter_back(p, &q) : star_in_letter(&q, end))) { q = was; break; } }
            if (!list_push(s, l, star_text(s, last ? (Text){q, (size_t)(end - q)} : (Text){p, (size_t)(q - p)}))) return WRONG;
            if (last) end = q; else p = q;
        }
        if (last) turn_round(l);
        return s->failed ? WRONG : out;
    }
    Text w = text_of(a[0].text);
    if (!w.n) {
        // Between all letters, and there is nothing before the first and after the last.
        const char *p = t.p, *end = t.p + t.n; bool edge = true;
        for (; most > 0; most--) {
            if (p == end && !edge) break;
            if (edge) { if (!list_push(s, l, val_of(V_TEXT, s->empty))) return WRONG; edge = false; if (p == end) { most--; break; } continue; }
            const char *q = last ? end : p;
            if (last) letter_back(p, &q); else star_in_letter(&q, end);
            if (!list_push(s, l, star_text(s, last ? (Text){q, (size_t)(end - q)} : (Text){p, (size_t)(q - p)}))) return WRONG;
            if (last) end = q; else p = q;
        }
        if (!list_push(s, l, star_text(s, (Text){p, (size_t)(end - p)}))) return WRONG;
        if (last) turn_round(l);
        return s->failed ? WRONG : out;
    }
    for (; most > 0 && (last ? find_last(s, t, w, &at) : text_find(t, w, &at)); most--) {
        Text o = last ? (Text){t.p + at + w.n, t.n - at - w.n} : (Text){t.p, at};
        if (!list_push(s, l, star_text(s, o))) return WRONG;
        if (last) t.n = at; else { t.p += at + w.n; t.n -= at + w.n; }
    }
    if (s->failed || !list_push(s, l, star_text(s, t))) return WRONG;
    if (last) turn_round(l);
    return s->failed ? WRONG : out;
}
FN(t_lines) {
    UNUSED;
    Text t = self_text(self); bool keep = given(a[0]) && a[0].b; Val out = star_list(s, NULL, 0);
    while (t.n) {
        size_t i = 0;
        while (i < t.n && t.p[i] != '\n' && t.p[i] != '\r') i++;
        size_t next = i == t.n ? i : i + 1 < t.n && t.p[i] == '\r' && t.p[i + 1] == '\n' ? i + 2 : i + 1;
        if (!list_push(s, out.list, star_text(s, (Text){t.p, keep ? next : i}))) return WRONG;
        t.p += next; t.n -= next;
    }
    return s->failed ? WRONG : out;
}
FN(t_remove) {
    UNUSED;
    Text t = self_text(self), w = text_of(a[0].text);
    if (!w.n) return self;
    if (of->more) return begins(t, w) ? star_text(s, (Text){t.p + w.n, t.n - w.n}) : self;
    return ends(t, w) ? star_text(s, (Text){t.p, t.n - w.n}) : self;
}

// ---- filled in
FN(t_format) {
    UNUSED;
    const Given *g = a[0].any; Dict *named = NULL; const Val *rest = NULL; size_t n_rest = 0, next = 0;
    if (given(g->star)) {
        if (!star_items(s, g->star, &rest, &n_rest)) return WRONG;
    }
    if (!given_words(s, g, &named)) return WRONG;
    size_t n = g->n + n_rest;
    bool by_place = false, by_order = false;
    Text all = self_text(self), t = all; Buf b = {.s = s};
    while (t.n) {
        size_t i = 0;
        while (i < t.n && t.p[i] != '{' && t.p[i] != '}') i++;
        star_in_put(&b, t.p, i);
        t.p += i; t.n -= i;
        if (!t.n) break;
        if (t.p[0] == '}') {
            if (t.n < 2 || t.p[1] != '}') return star_fail(s, "Standalone '}' in format string `%t`", all);
            put_c(&b, '}'); t.p += 2; t.n -= 2; continue;
        }
        if (t.n > 1 && t.p[1] == '{') { put_c(&b, '{'); t.p += 2; t.n -= 2; continue; }
        for (i = 1; i < t.n && t.p[i] != '}' && t.p[i] != '!' && t.p[i] != '{';) i++;
        Text name = {t.p + 1, i - 1}, as = {0}; bool repr = false;
        if (i == t.n || t.p[i] == '{') return star_fail(s, "Unmatched '{' in format string `%t`", all);
        if (t.p[i] == '!') {
            char c = i + 1 < t.n ? t.p[i + 1] : 0;
            if (c == '}') return star_fail(s, "Missing conversion character in format string `%t`", all);
            if (c != 'r' && c != 's') return star_fail(s, "Invalid conversion in format string `%t`", all);
            repr = c == 'r'; i += 2;
            if (i >= t.n || t.p[i] != '}') return star_fail(s, "Unmatched '{' in format string `%t`", all);
        }
        t.p += i + 1; t.n -= i + 1;
        const char *colon = memchr(name.p, ':', name.n);
        if (colon) { as = (Text){colon + 1, name.n - (size_t)(colon + 1 - name.p)}; name.n = (size_t)(colon - name.p); }
        Val v; bool digits = true; char odd = 0; uint64_t k = 0; bool big = false;
        for (i = 0; i < name.n; i++) {
            char c = name.p[i];
            if (c < '0' || c > '9') digits = false;
            else if (digits) { big |= __builtin_mul_overflow(k, 10, &k); big |= __builtin_add_overflow(k, (uint64_t)(c - '0'), &k); }
            if (!odd && (c == '.' || c == ',' || c == '[' || c == ']')) odd = c;
        }
        const char *mixed = "Cannot mix manual field specification and automatic field numbering in format string";
        if (!name.n) {
            if (by_place) return star_fail(s, "%s", mixed);
            by_order = true;
            if (next == n) return star_fail(s, "Not enough parameters in format string");
            v = next < g->n ? g->pos[next] : rest[next - g->n];
            next++;
        } else if (digits) {
            if (big) return star_fail(s, "Error parsing `%t` as a format string index: number too large to fit in target type", name);
            if (by_order) return star_fail(s, "%s", mixed);
            by_place = true;
            if (k >= n) return star_fail(s, "Index `%i` is out of bound", (int64_t)(int32_t)k);
            v = k < g->n ? g->pos[k] : rest[k - g->n];
        } else {
            if (odd) return star_fail(s, "Invalid character '%t' inside replacement field", ((Text){&odd, 1}));
            Pair *p = dict_text(named, str_make(s, name));
            if (!p) return star_fail(s, "Key `%t` was not found", name);
            v = p->value;
        }
        if (as.n && !fill_new(&b, v, as)) return WRONG;
        if (as.n) {} else if (repr) put_val(&b, v); else put_str(&b, v);
        if (s->failed) return WRONG;
    }
    return done(&b);
}
Val text_percent(Star *s, Str *how, Val with) {
    const Val *v = with.kind == V_TUPLE ? tuple_of(with)->p : &with; size_t n = with.kind == V_TUPLE ? tuple_of(with)->n : 1, at = 0;
    Text t = text_of(how); Buf b = {.s = s};
    while (t.n) {
        const char *q = memchr(t.p, '%', t.n);
        size_t i = q ? (size_t)(q - t.p) : t.n;
        star_in_put(&b, t.p, i);
        t.p += i; t.n -= i;
        if (!t.n) break;
        if (t.n == 1) return star_fail(s, "Incomplete format");
        char c = t.p[1];
        if (c == '%') { put_c(&b, '%'); t.p += 2; t.n -= 2; continue; }
        // How wide and how fine, if it is said: what is written next goes by itself first.
        FillHow how; size_t took; Buf own = {.s = s}, *to = &b;
        if (!fill_read(s, (Text){t.p + 1, t.n - 1}, true, &how, &took)) return WRONG;
        if (took) { t.p += took; t.n -= took; to = &own; if (t.n < 2) return star_fail(s, "Incomplete format"); c = t.p[1]; }
        if (!strchr("srdoxXeEfFgG", c) || !c) {
            Buf o = {.s = s}; const char *p = t.p + 1;
            put_debug_letter(&o, star_in_letter(&p, t.p + t.n), '\'');
            return star_fail(s, "Unsupported format character: '%t'", buf_text(&o));
        }
        t.p += 2; t.n -= 2;
        if (at == n) return star_fail(s, "Not enough arguments for format string");
        Val x = v[at++]; double d; int32_t w;
        switch (c) {
            case 's': if (x.kind == V_TEXT) put_str(to, x); else put_val(to, x); break;
            case 'r': put_val(to, x); break;
            case 'd':
                if (is_int(x)) put_int(to, x, 10, false);
                else if (x.kind == V_NUM && num_32(trunc(x.d), &w)) put_int(to, star_int(w), 10, false);
                else return star_fail(s, "Operation `format(%%d)` not supported on type `%y`", x);
                break;
            case 'o': case 'x': case 'X':
                if (!is_int(x)) return star_fail(s, "Operation `format(%%%t)` not supported on type `%y`", ((Text){&c, 1}), x);
                if (x.kind == V_INT ? x.i < 0 : x.big->minus) put_c(to, '-');
                put_int(to, x, c == 'o' ? 8 : 16, c == 'X');
                break;
            default:
                if (!num_of(x, &d)) return star_fail(s, "Type of parameters mismatch, expected `float | int`, actual `%e`", x);
                if (how.places >= 0) fill_real(to, d, c, how.places);
                else if (c == 'e' || c == 'E') put_sci(to, d, c, false);
                else if (c == 'f' || c == 'F') put_fixed(to, d);
                else put_num(to, d, c == 'G' ? 'E' : 'e');
        }
        if (s->failed) return WRONG;
        if (took) { const bool word = c == 's' || c == 'r'; if (word && !how.to) how.to = '>'; fill_put(&b, word && how.places >= 0 ? fill_letters(buf_text(&own), how.places) : buf_text(&own), &how, !word); }
    }
    return at < n ? star_fail(s, "Too many arguments for format string") : done(&b);
}

static const Param SPAN[] = {{"needle", P_TEXT | P_POS}, {"start", P_INT | P_NONE | P_OPT | P_POS}, {"end", P_INT | P_NONE | P_OPT | P_POS}},
    STARTS[] = {{"prefix", P_TEXT | P_TEXTS | P_POS}, {"start", P_INT | P_NONE | P_OPT | P_POS}, {"end", P_INT | P_NONE | P_OPT | P_POS}},
    ENDS[] = {{"suffix", P_TEXT | P_TEXTS | P_POS}, {"start", P_INT | P_NONE | P_OPT | P_POS}, {"end", P_INT | P_NONE | P_OPT | P_POS}},
    THESE[] = {{"chars", P_TEXT | P_OPT | P_POS}}, NEEDLE[] = {{"needle", P_TEXT | P_POS}}, PREFIX[] = {{"prefix", P_TEXT | P_POS}}, SUFFIX[] = {{"suffix", P_TEXT | P_POS}},
    REPLACE[] = {{"old", P_TEXT | P_POS}, {"new", P_TEXT | P_POS}, {"count", P_INT | P_OPT | P_POS}},
    SPLIT[] = {{"sep", P_TEXT | P_NONE | P_OPT | P_POS}, {"maxsplit", P_INT | P_NONE | P_OPT | P_POS}},
    LINES[] = {{"keepends", P_BOOL | P_OPT | P_POS}}, JOIN[] = {{"to_join", P_ANY | P_POS}};
static const int BOTH = FIRST | LAST, LEFT = FIRST, RIGHT = LAST;
#define YES &BOTH
const Native TEXT_METHODS[] = {
    {"capitalize", t_capitalize, NULL, 0, NULL, NULL}, {"codepoints", t_elems, NULL, 0, NULL, NULL}, {"count", t_count, PARAMS(SPAN), NULL, NULL}, {"elems", t_elems, NULL, 0, YES, NULL},
    {"endswith", t_begins, PARAMS(ENDS), NULL, NULL}, {"find", t_find, PARAMS(SPAN), &FIND, NULL}, {"format", t_format, NULL, 0, &star_in_RAW, NULL}, {"index", t_find, PARAMS(SPAN), &INDEX, NULL},
    {"isalnum", t_every, NULL, 0, &ALNUM, NULL}, {"isalpha", t_every, NULL, 0, &LETTERS, NULL}, {"isdigit", t_every, NULL, 0, &DIGIT, NULL}, {"islower", t_case, NULL, 0, NULL, NULL},
    {"isspace", t_every, NULL, 0, &SPACES, NULL}, {"istitle", t_istitle, NULL, 0, NULL, NULL}, {"isupper", t_case, NULL, 0, YES, NULL}, {"join", t_join, PARAMS(JOIN), NULL, NULL},
    {"lower", t_lower, NULL, 0, NULL, NULL}, {"lstrip", t_strip, PARAMS(THESE), &LEFT, NULL}, {"partition", t_partition, PARAMS(NEEDLE), NULL, NULL},
    {"removeprefix", t_remove, PARAMS(PREFIX), YES, NULL}, {"removesuffix", t_remove, PARAMS(SUFFIX), NULL, NULL}, {"replace", t_replace, PARAMS(REPLACE), NULL, NULL},
    {"rfind", t_find, PARAMS(SPAN), &RFIND, NULL}, {"rindex", t_find, PARAMS(SPAN), &RINDEX, NULL}, {"rpartition", t_partition, PARAMS(NEEDLE), YES, NULL}, {"rsplit", t_split, PARAMS(SPLIT), YES, NULL},
    {"rstrip", t_strip, PARAMS(THESE), &RIGHT, NULL}, {"split", t_split, PARAMS(SPLIT), NULL, NULL}, {"splitlines", t_lines, PARAMS(LINES), NULL, NULL}, {"startswith", t_begins, PARAMS(STARTS), YES, NULL},
    {"strip", t_strip, PARAMS(THESE), &BOTH, NULL}, {"title", t_title, NULL, 0, NULL, NULL}, {"upper", t_upper, NULL, 0, NULL, NULL} };
const size_t N_TEXT_METHODS = sizeof TEXT_METHODS / sizeof *TEXT_METHODS;

bool star_one_letter(Text t) {
    const char *p = t.p, *end = t.p + t.n; size_t n = 0, after = 0;
    while (p < end) { if (is_space(star_in_letter(&p, end))) { if (n) after++; } else { if (n && after) return false; n++; } }
    return n == 1;
}
bool star_plain_name(Text t, const char *also) {
    for (const char *p = t.p, *end = t.p + t.n; p < end;) { uint32_t c = star_in_letter(&p, end); if (!is_alnum(c) && !(c < 0x80 && c && strchr(also, (int)c))) return false; }
    return t.n > 0;
}
Text star_lower(Star *s, Text t) { return text_low(s, t); }
Text star_upper(Star *s, Text t) { Val v = t_upper(s, val_of(V_TEXT, str_make(s, t)), NULL, NULL); return wrong(v) ? (Text){0} : text_of(v.text); }
