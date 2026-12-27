// A TOML reader (toml.h), after toml_parser 1.1.7 and toml 1.2.3. What is wrong with how the file is put together is told before what is wrong with
// what stands in it, however early that is, and of each only the first.
#include "check/toml.h"
#include <stdlib.h>

/// Of a token: the sign itself, or these.
enum { END = 0, BLANK = ' ', LINE = '\n', NOTE = '#', PLAIN = 'a', LIT = '\'', BASIC = '"', LIT3 = 'L', BASIC3 = 'B', DEEPEST = 80 };
typedef struct { size_t a, b; char is; } Tok;
LIST(Tok, Toks);
typedef struct { Mem *m; Text in; Toks toks; size_t i, deep; TomlWrong hard, soft; } Read;
typedef struct { Text key; size_t a, b; } Key;
LIST(Key, Keys);

static Toml *new_one(Mem *m, Toml is) { size_t cap = 0; Toml *t = mem_grow(m, NULL, &cap, 1, sizeof *t); *t = is; return t; }
static void told(Mem *m, TomlWrong *w, size_t a, size_t b, const char *what, const char *wants) {
    if (!w->is) *w = (TomlWrong){true, a, b, wants ? tree_fmt(m, "%s, expected %s", what, wants) : what};
}
static void hard(Read *r, size_t a, size_t b, const char *what, const char *wants) { told(r->m, &r->hard, a, b, what, wants); }
static void soft(Read *r, size_t a, size_t b, const char *what, const char *wants) { told(r->m, &r->soft, a, b, what, wants); }

// ---- tokens
static char at(const Read *r, size_t i) { return i < r->in.n ? r->in.p[i] : 0; }
static bool three(const Read *r, size_t i, char c) { return i + 3 <= r->in.n && r->in.p[i] == c && r->in.p[i + 1] == c && r->in.p[i + 2] == c; }
static void cut(Read *r) {
    size_t i = tree_starts(r->in, "\xEF\xBB\xBF") ? 3 : 0, n = r->in.n;
    while (i < n) {
        size_t a = i;
        char c = r->in.p[i], is = c;
        if (strchr(".=,[]{}\n", c) && c) i++;
        else if (c == ' ' || c == '\t') { is = BLANK; while (i < n && (r->in.p[i] == ' ' || r->in.p[i] == '\t')) i++; }
        else if (c == '#') while (i < n && r->in.p[i] != '\r' && r->in.p[i] != '\n') i++;
        else if (c == '\r') { is = LINE; i += at(r, i + 1) == '\n' ? 2 : 1; }
        else if (c == '\'' || c == '"') {
            bool long_ = three(r, i, c);
            if (long_) is = c == '"' ? BASIC3 : LIT3;
            i += long_ ? 3 : 1;
            for (;; i++) {
                if (i >= n) { i = n; break; }
                if (c == '"' && r->in.p[i] == '\\') { if (at(r, i + 1) == '\\' || at(r, i + 1) == '"') i++; continue; }
                if (!long_ && r->in.p[i] == '\n') break;
                if (long_ ? three(r, i, c) : r->in.p[i] == c) { i += long_ ? 3 : 1; for (int k = 0; long_ && k < 2 && i < n && r->in.p[i] == c; k++) i++; break; }
            }
        } else { is = PLAIN; while (i < n && !(r->in.p[i] && strchr(".=,[]{} \t#\r\n", r->in.p[i]))) i++; }
        PUSH(r->m, r->toks, ((Tok){a, i, is}));
    }
    PUSH(r->m, r->toks, ((Tok){n, n, END}));
}
/// Past the last it is the end, again and again.
static Tok peek(const Read *r, size_t on) { return AT(r->toks, r->i + on < r->toks.n ? r->i + on : r->toks.n - 1); }
static Tok next(Read *r) { Tok t = peek(r, 0); if (r->i < r->toks.n) r->i++; return t; }
/// The end of the last that was read and is no space, comment or end of a line.
static size_t behind(const Read *r) { for (size_t i = r->i < r->toks.n ? r->i : r->toks.n; i--;) { char c = r->toks.p[i].is; if (c != BLANK && c != NOTE && c != LINE && c != END) return r->toks.p[i].b; } return 0; }

// ---- texts
static void put(Read *r, Bytes *o, const char *p, size_t n) { bytes_put(r->m, o, p, n); }
static void put_letter(Read *r, Bytes *o, uint32_t c) {
    char b[4];
    size_t n = 0;
    if (c < 0x80) b[n++] = (char)c;
    else if (c < 0x800) { b[n++] = (char)(0xC0 | c >> 6); b[n++] = (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { b[n++] = (char)(0xE0 | c >> 12); b[n++] = (char)(0x80 | (c >> 6 & 63)); b[n++] = (char)(0x80 | (c & 63)); }
    else { b[n++] = (char)(0xF0 | c >> 18); b[n++] = (char)(0x80 | (c >> 12 & 63)); b[n++] = (char)(0x80 | (c >> 6 & 63)); b[n++] = (char)(0x80 | (c & 63)); }
    put(r, o, b, n);
}
static bool shows(char c) { return c == '\t' || (unsigned char)c >= 0x80 || (c >= 0x20 && c <= 0x7E); }
static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
/// What follows a backslash, from `i` to before `end`; where it goes on.
static size_t escaped(Read *r, Bytes *o, size_t i, size_t end) {
    static const char ONE[] = "befnrt\\\"", IS[] = "\b\x1b\f\n\r\t\\\"";
    char c = i < end ? r->in.p[i] : 0;
    const char *k = c ? strchr(ONE, c) : NULL;
    if (k) { put(r, o, &IS[k - ONE], 1); return i + 1; }
    size_t n = c == 'x' ? 2 : c == 'u' ? 4 : c == 'U' ? 8 : 0;
    if (!n) { soft(r, i, i, "missing escaped value", "`b`, `e`, `f`, `n`, `r`, `\\`, `\"`, `x`, `u`, `U`"); return i; }
    uint32_t v = 0;
    size_t from = ++i;
    while (i < end && i - from < n && hex(r->in.p[i]) >= 0) v = v << 4 | (uint32_t)hex(r->in.p[i++]);
    if (i - from != n) soft(r, i, i, "too few unicode value digits", "unicode hexadecimal value");
    else if (v > 0x10FFFF || (v >= 0xD800 && v < 0xE000)) soft(r, from, from, "invalid value", "unicode hexadecimal value");
    else put_letter(r, o, v);
    return i;
}
static bool is_text(char c) { return c == LIT || c == BASIC || c == LIT3 || c == BASIC3; }
static Text text_of(Read *r, Tok t) {
    bool long_ = t.is == LIT3 || t.is == BASIC3, plain = t.is == LIT || t.is == LIT3;
    char q = plain ? '\'' : '"';
    const char *wrong = long_ ? plain ? "invalid multi-line literal string" : "invalid multi-line basic string" : plain ? "invalid literal string" : "invalid basic string", *shut = plain ? "`'`" : "`\"`";
    size_t mark = long_ ? 3 : 1, a = t.a, b = t.b;
    Bytes o = {0};
    if (long_ ? three(r, a, q) : a < b && r->in.p[a] == q) a += mark; else soft(r, t.a, t.a, wrong, shut);
    if (long_) { if (a < b && r->in.p[a] == '\n') a++; else if (a + 1 < b && r->in.p[a] == '\r' && r->in.p[a + 1] == '\n') a += 2; }
    if (b >= a + mark && (long_ ? three(r, b - 3, q) : r->in.p[b - 1] == q)) b -= mark; else soft(r, t.b, t.b, wrong, shut);
    for (size_t i = a; i < b;) {
        char c = r->in.p[i];
        if (!plain && c == '\\') {
            char d = i + 1 < b ? r->in.p[i + 1] : 0;
            if (!long_ || !(d == ' ' || d == '\t' || d == '\r' || d == '\n')) { i = escaped(r, &o, i + 1, b); continue; }
            // The end of the line, and all that is empty after it, is left out.
            for (i++; i < b && (r->in.p[i] == ' ' || r->in.p[i] == '\t'); i++) {}
            if (i < b && r->in.p[i] == '\n') i++;
            else if (i < b && r->in.p[i] == '\r') { if (++i < b && r->in.p[i] == '\n') i++; else soft(r, i, i, "carriage return must be followed by newline", "newline"); }
            else soft(r, i, i, wrong, "newline");
            for (; i < b && strchr(" \t\n\r", r->in.p[i]) && r->in.p[i]; i++) if (r->in.p[i] == '\r' && !(i + 1 < b && r->in.p[i + 1] == '\n')) soft(r, i + 1, i + 1, "carriage return must be followed by newline", "newline");
            continue;
        }
        if (long_ && c == '\r' && !(i + 1 < b && r->in.p[i + 1] == '\n')) soft(r, i + 1, i + 1, "carriage return must be followed by newline", "newline");
        else if (!shows(c) && !(long_ && (c == '\n' || c == '\r'))) {
            size_t e = i;
            if (!plain) while (e < b && !shows(r->in.p[e]) && !(long_ && (r->in.p[e] == '\n' || r->in.p[e] == '\r'))) e++;
            soft(r, i, e, wrong, plain ? long_ ? "non-single-quote characters" : "non-single-quote visible characters" : long_ ? "`\\`, characters" : "non-double-quote visible characters, `\\`");
        }
        put(r, &o, &c, 1);
        i++;
    }
    return (Text){(const char *)o.p, o.n};
}
static Key key_of(Read *r, Tok t) {
    Key k = {.a = t.a, .b = t.b};
    if (t.is == LIT3) soft(r, t.a, t.b, "keys cannot be multi-line literal strings", "basic string, literal string");
    if (t.is == BASIC3) soft(r, t.a, t.b, "keys cannot be multi-line basic strings", "basic string, literal string");
    if (is_text(t.is)) { k.key = text_of(r, t); return k; }
    k.key = (Text){r->in.p + t.a, t.b - t.a};
    if (t.a == t.b) soft(r, t.a, t.b, "unquoted keys cannot be empty", "letters, numbers, `-`, `_`");
    for (size_t i = t.a; i < t.b; i++) {
        size_t e = i;
        while (e < t.b && !((r->in.p[e] >= '0' && r->in.p[e] <= '9') || ((r->in.p[e] | 32) >= 'a' && (r->in.p[e] | 32) <= 'z') || r->in.p[e] == '-' || r->in.p[e] == '_')) e++;
        if (e > i) { soft(r, i, e, "invalid unquoted key", "letters, numbers, `-`, `_`"); break; }
    }
    return k;
}

// ---- numbers and the like
static bool digit(char c) { return c >= '0' && c <= '9'; }
static Toml *plain_text(Read *r, Toml *t) {
    Text s = t->text;
    if (tree_ends(s, "'''")) soft(r, t->a, t->a, "missing opening quote", "`'''`");
    else if (tree_ends(s, "\"\"\"")) soft(r, t->a, t->a, "missing opening quote", "multi-line basic string, `\"\"\"`");
    else if (tree_ends(s, "'")) soft(r, t->a, t->a, "missing opening quote", "`'`");
    else if (tree_ends(s, "\"")) soft(r, t->a, t->a, "missing opening quote", "`\"`");
    else soft(r, t->a, t->b, "string values must be quoted", "literal string");
    t->kind = TOML_TEXT;
    return t;
}
static size_t digits(Read *r, size_t i, size_t end, bool zero, const char *wrong) {
    size_t from = i, n = 0;
    for (; i < end && (digit(r->in.p[i]) || r->in.p[i] == '_'); i++) n += digit(r->in.p[i]);
    if (!n) soft(r, from, from, wrong, "digits");
    else if (n > 1 && r->in.p[from] == '0' && !zero) soft(r, from, from + 1, "unexpected leading zero", "nothing");
    return i;
}
static bool in_number(char c, bool real) { return digit(c) || (!real && hex(c) >= 0); }
/// Its digits from `i` on, without what parts them.
static void number(Read *r, Toml *t, size_t i, bool real, int base) {
    Bytes o = {0};
    for (size_t k = i; k < t->b; k++) {
        if (r->in.p[k] != '_') { put(r, &o, &r->in.p[k], 1); continue; }
        if (k == i || !in_number(r->in.p[k - 1] == '_' ? '0' : r->in.p[k - 1], real) || k + 1 >= t->b || !in_number(r->in.p[k + 1], real)) soft(r, k, k + 1, "`_` may only go between digits", "nothing");
    }
    bytes_put(r->m, &o, "", 1);
    const char *p = (const char *)o.p;
    t->kind = real ? TOML_REAL : TOML_WHOLE;
    if (real) { t->real = strtod(p, NULL); t->over = isinf(t->real) && !strstr(p, "inf"); return; }
    TomlLong v = 0;
    bool minus = *p == '-';
    if (*p == '-' || *p == '+') p++;
    t->over = !*p;
    for (; *p && !t->over; p++) { if (hex(*p) < 0 || hex(*p) >= base) t->over = true; else if (__builtin_mul_overflow(v, base, &v) || __builtin_add_overflow(v, hex(*p), &v)) t->over = true; }
    t->whole = minus ? -v : v;
}
static Toml *word(Read *r, Toml *t, size_t i, const char *is, TomlKind kind, const char *wrong) {
    Text s = {r->in.p + i, t->b - i};
    if (!tree_alike(s, tree_t(is))) { if (tree_find(t->text, " ") != SIZE_MAX) return plain_text(r, t); soft(r, i, t->b, wrong, tree_fmt(r->m, "`%s`", is)); }
    t->kind = kind;
    if (kind == TOML_BOOL) t->yes = *is == 't';
    else { t->real = *is == 'i' ? INFINITY : NAN; if (r->in.p[t->a] == '-') t->real = -t->real; }
    return t;
}
static Toml *scalar(Read *r, size_t a, size_t b) {
    Toml *t = new_one(r->m, (Toml){.a = a, .b = b, .text = {r->in.p + a, b - a}});
    size_t i = a;
    bool sign = false, spaced = tree_find(t->text, " ") != SIZE_MAX;
    if (a == b || (!digit(r->in.p[a]) && spaced)) return plain_text(r, t);
    if (r->in.p[i] == '+' || r->in.p[i] == '-') {
        sign = true;
        for (i++; i < b && (r->in.p[i] == '+' || r->in.p[i] == '-'); i++) soft(r, i, i + 1, "redundant numeric sign", "nothing");
        if (i == b) return plain_text(r, t);
    }
    char c = r->in.p[i];
    if (!sign && (c | 32) == 't') return word(r, t, i, "true", TOML_BOOL, "invalid boolean");
    if (!sign && (c | 32) == 'f') return word(r, t, i, "false", TOML_BOOL, "invalid boolean");
    if ((c | 32) == 'i') return word(r, t, i, "inf", TOML_REAL, "invalid float");
    if ((c | 32) == 'n') return word(r, t, i, "nan", TOML_REAL, "invalid float");
    if (!digit(c) && c != '_' && c != '.') return plain_text(r, t);
    char x = i + 1 < b ? (char)(r->in.p[i + 1] | 32) : 0;
    if (c == '0' && (x == 'x' || x == 'o' || x == 'b' || x == 'd')) {
        if (spaced) return plain_text(r, t);
        int base = x == 'x' ? 16 : x == 'o' ? 8 : x == 'b' ? 2 : 10;
        if (sign) soft(r, a, a + 1, "integers with a radix cannot be signed", "nothing");
        if (x == 'd') soft(r, a, a + 2, "redundant integer number prefix", "nothing");
        else if (r->in.p[i + 1] != x) soft(r, i, i + 2, "radix must be lowercase", tree_fmt(r->m, "`0%c`", x));
        i += 2;
        if (i < b && (r->in.p[i] == '+' || r->in.p[i] == '-')) soft(r, i, i + 1, "unexpected sign", "nothing");
        for (size_t k = i; k < b; k++) if (r->in.p[k] != '_' && (hex(r->in.p[k]) < 0 || hex(r->in.p[k]) >= base))
            soft(r, k, k, base == 16 ? "invalid hexadecimal number" : base == 8 ? "invalid octal number" : base == 2 ? "invalid binary number" : "invalid integer number", NULL);
        number(r, t, i, false, base);
        return t;
    }
    size_t e = i;
    while (e < b && digit(r->in.p[e])) e++;
    if (c != '.' && e < b) {
        bool real = false;
        if (r->in.p[e] == '-' || r->in.p[e] == ':') { t->kind = TOML_DATE; return t; }
        for (size_t k = e; k < b; k++) { if (r->in.p[k] == ' ') return plain_text(r, t); real |= r->in.p[k] == '.' || (r->in.p[k] | 32) == 'e'; }
        if (!real && r->in.p[e] != '_') return plain_text(r, t);
        c = real ? '.' : c;
    }
    if (c != '.') { if (r->in.p[i] == '0' && b - i > 1) soft(r, i, i + 1, "unexpected leading zero", "nothing"); number(r, t, a, false, 10); return t; }
    i = digits(r, i, b, false, "invalid mantissa");
    if (i < b && r->in.p[i] == '.') i = digits(r, i + 1, b, true, "invalid fraction");
    if (i < b && (r->in.p[i] | 32) == 'e') { i++; if (i < b && (r->in.p[i] == '+' || r->in.p[i] == '-')) i++; i = digits(r, i, b, true, "invalid exponent"); }
    if (i < b) soft(r, i, b, "invalid float", "nothing");
    number(r, t, a, true, 10);
    return t;
}

// ---- tables
static TomlPair *pair_of(Toml *t, Text key) { for (size_t i = 0; i < t->pairs.n; i++) if (tree_alike(t->pairs.p[i].key, key)) return &t->pairs.p[i]; return NULL; }
static void twice(Read *r, const Key *k) { soft(r, k->a, k->b, "duplicate key", NULL); }
static Toml *table(Read *r, size_t a, size_t b) { return new_one(r->m, (Toml){.kind = TOML_TABLE, .a = a, .b = b}); }
static Toml *down(Read *r, Toml *t, const Keys *path, bool dotted) {
    static const char *const KINDS[] = {"string", "integer", "float", "boolean", "datetime", "array", "table"};
    for (size_t i = 0; i + 1 < path->n; i++) {
        const Key *k = &path->p[i];
        TomlPair *p = pair_of(t, k->key);
        if (!p) {
            Toml *new = table(r, k->a, k->b);
            new->implied = true;
            new->dotted = dotted;
            PUSH(r->m, t->pairs, ((TomlPair){k->key, k->a, k->b, new}));
            t = new;
            continue;
        }
        t = p->is;
        if (t->kind == TOML_LIST && t->many && t->list.n) t = t->list.p[t->list.n - 1];
        if (t->kind != TOML_TABLE) { soft(r, k->a, k->b, tree_fmt(r->m, "cannot extend value of type %s with a dotted key", KINDS[t->kind]), NULL); return NULL; }
        if (dotted && !t->implied) { twice(r, k); return NULL; }
    }
    return t;
}
static void set(Read *r, Toml *t, const Key *k, Toml *is) { if (pair_of(t, k->key)) twice(r, k); else PUSH(r->m, t->pairs, ((TomlPair){k->key, k->a, k->b, is})); }

// ---- how it is put together
static Tok empty(Tok t) { return (Tok){t.a, t.a, PLAIN}; }
static void blank(Read *r) { while (peek(r, 0).is == BLANK) r->i++; }
static bool in_key(char c) { return c == PLAIN || is_text(c); }
/// The rest of a dotted key.
static void dots(Read *r, Keys *path) {
    for (blank(r); peek(r, 0).is == '.' && !r->hard.is;) {
        next(r);
        for (;;) {
            Tok t = next(r);
            if (t.is == BLANK) continue;
            if (t.is == '.') { PUSH(r->m, *path, key_of(r, empty(t))); continue; }
            if (!in_key(t.is)) { PUSH(r->m, *path, key_of(r, empty(t))); r->i--; return; }
            PUSH(r->m, *path, key_of(r, t));
            break;
        }
        blank(r);
    }
    if (path->n > DEEPEST) soft(r, 0, 0, "recursion limit", NULL);
}
static void note(Read *r, Tok t) {
    for (size_t i = t.a; i < t.b; i++) if (!shows(r->in.p[i])) { hard(r, i, i, "invalid comment character", "printable characters"); return; }
    Tok n = next(r);
    if (n.is != LINE && n.is != END) hard(r, n.a, n.a, "unexpected content between comment and newline", "newline");
    if (n.is == LINE) r->i--;
}
static void line(Read *r, Tok t) { if (t.b - t.a == 1 && r->in.p[t.a] == '\r') hard(r, t.b, t.b, "carriage return must be followed by newline", "newline"); }
/// Nothing more may stand on it.
static void rest(Read *r) {
    blank(r);
    Tok t = next(r);
    if (t.is == NOTE) { note(r, t); t = next(r); }
    if (r->hard.is || t.is == END) return;
    if (t.is == LINE) line(r, t); else hard(r, t.a, t.a, "unexpected key or value", "newline, `#`");
}
static Toml *value(Read *r, Tok t);
static Toml *text(Read *r, Tok t) {
    if (is_text(t.is)) { Text s = text_of(r, t); return new_one(r->m, (Toml){.kind = TOML_TEXT, .a = t.a, .b = t.b, .text = s}); }
    size_t b = t.b;
    for (;;) {
        Tok n = peek(r, 0);
        if (n.is == BLANK && peek(r, 1).is == PLAIN) { b = peek(r, 1).b; r->i += 2; }
        else if (n.is == '.' || n.is == PLAIN) { b = n.b; r->i++; }
        else break;
    }
    return scalar(r, t.a, b);
}
static Toml *array(Read *r, Tok open) {
    Toml *t = new_one(r->m, (Toml){.kind = TOML_LIST, .a = open.a, .b = open.b});
    bool comma = false;
    if (++r->deep > DEEPEST) hard(r, open.a, open.b, "cannot recurse further; max recursion depth met", NULL);
    while (!r->hard.is) {
        Tok k = next(r);
        if (k.is == NOTE) note(r, k);
        else if (k.is == LINE) line(r, k);
        else if (k.is == BLANK) {}
        else if (k.is == END) hard(r, behind(r), behind(r), "unclosed array", "`]`");
        else if (k.is == ']') { t->b = k.b; break; }
        else if (k.is == ',') { if (!comma) hard(r, k.a, k.b, "extra comma in array", "value"); comma = false; }
        else if (k.is == '=') hard(r, k.a, k.b, "unexpected `=` in array", "value, `]`");
        else if (comma) hard(r, k.a, k.a, "missing comma between array elements", "`,`");
        else { Toml *v = value(r, k); PUSH(r->m, t->list, v); comma = true; }
    }
    r->deep--;
    return t;
}
static void set_in(Read *r, Toml *t, Keys *path, Toml *v) {
    if (!path->n || !v) return;
    const Key *k = &path->p[path->n - 1];
    Toml *to = down(r, t, path, true);
    if (to) { if (to->dotted == (path->n == 1)) twice(r, k); else set(r, to, k, v); }
}
static Toml *braces(Read *r, Tok open) {
    enum { KEY, EQUALS, VALUE, COMMA } needs = KEY;
    static const char *const WANTS[] = {"key", "`=`", "value", "`,`"};
    Toml *t = table(r, open.a, open.b), *v = NULL;
    Keys path = {0};
    if (++r->deep > DEEPEST) hard(r, open.a, open.b, "cannot recurse further; max recursion depth met", NULL);
    while (!r->hard.is) {
        Tok k = next(r);
        const char *w = WANTS[needs];
        if (k.is == NOTE) note(r, k);
        else if (k.is == LINE) line(r, k);
        else if (k.is == BLANK) {}
        else if (k.is == END) hard(r, behind(r), behind(r), "unclosed inline table", "`}`");
        else if (k.is == ',') { if (needs != COMMA) hard(r, k.a, k.a, "extra comma in inline table", w); else { set_in(r, t, &path, v); path.n = 0; v = NULL; needs = KEY; } }
        else if (k.is == '=') {
            if (needs == KEY) PUSH(r->m, path, key_of(r, empty(k)));
            else if (needs != EQUALS) hard(r, k.a, k.a, "extra assignment between key-value pairs", w);
            needs = VALUE;
        } else if (k.is == '}') {
            if (needs == EQUALS || needs == VALUE) v = text(r, (Tok){k.a, k.a, LIT});
            set_in(r, t, &path, v);
            t->b = k.b;
            break;
        } else if (needs == VALUE) { v = value(r, k); needs = COMMA; }
        else if (k.is == ']') hard(r, k.a, k.a, "invalid inline table element", w);
        else if (needs == EQUALS) hard(r, k.a, k.a, "missing assignment between key-value pairs", w);
        else if (k.is == '[' || k.is == '{') hard(r, k.a, k.a, "missing key for inline table element", w);
        else if (needs == COMMA) hard(r, k.a, k.a, "missing comma between key-value pairs", w);
        else {
            path.n = 0;
            if (k.is == '.') { PUSH(r->m, path, key_of(r, empty(k))); r->i--; } else PUSH(r->m, path, key_of(r, k));
            dots(r, &path);
            needs = EQUALS;
        }
    }
    r->deep--;
    return t;
}
static Toml *value(Read *r, Tok t) {
    switch (t.is) {
        case '[': return array(r, t);
        case '{': return braces(r, t);
        case ']': hard(r, t.a, t.a, "missing array opening", "`[`"); break;
        case '}': hard(r, t.a, t.a, "missing inline table opening", "`{`"); break;
        case '=': hard(r, t.a, t.b, "extra `=`", "nothing"); break;
        case '.': case PLAIN: case LIT: case BASIC: case LIT3: case BASIC3: return text(r, t);
        default: r->i--; return scalar(r, t.a, t.a);
    }
    return table(r, t.a, t.a);
}
/// What a header of a table says, from after its first bracket.
typedef struct { Keys path; size_t a, b; bool many, is; } Head;
static Head head(Read *r, Tok open) {
    Head h = {.a = open.a, .b = open.b, .is = true};
    size_t from = open.b;
    if (peek(r, 0).is == '[') { h.many = true; from = next(r).b; }
    bool whole_key = true;
    for (;;) {
        Tok t = next(r);
        if (t.is == BLANK) continue;
        if (t.is == '.') { PUSH(r->m, h.path, key_of(r, empty(t))); continue; }
        if (!in_key(t.is)) { PUSH(r->m, h.path, key_of(r, empty(t))); r->i--; whole_key = false; break; }
        size_t n = h.path.n;
        PUSH(r->m, h.path, key_of(r, t));
        dots(r, &h.path);
        // A dot with nothing after it.
        whole_key = h.path.n == n + 1 || h.path.p[h.path.n - 1].a != h.path.p[h.path.n - 1].b;
        break;
    }
    blank(r);
    Tok t = peek(r, 0);
    const char *what = h.many ? "unclosed array table" : "unclosed table";
    if (t.is == ']') {
        r->i++;
        h.b = t.b;
        if (h.many && peek(r, 0).is != ']') hard(r, t.b, t.b, what, "`]`");
        else if (h.many) h.b = next(r).b;
        if (!r->hard.is) rest(r);
    } else if (whole_key) { size_t b = behind(r); hard(r, b > from ? b : from, b > from ? b : from, what, h.many ? "`]]`" : "`]`"); }
    else {
        // Its key is wrong, and the line is let go: what it is about lies in the text, not in how it is put together.
        while (peek(r, 0).is != LINE && peek(r, 0).is != END) r->i++;
        next(r);
    }
    return h;
}
static void close_table(Read *r, Toml **root, const Head *h, Toml *now) {
    if (!h->is) { *root = now; return; }
    const Key *k = &h->path.p[h->path.n - 1];
    Toml *to = down(r, *root, &h->path, false);
    if (!to) return;
    now->a = h->a;
    now->b = h->b;
    TomlPair *p = pair_of(to, k->key);
    if (!h->many) { if (p) twice(r, k); else set(r, to, k, now); return; }
    if (!p) { Toml *l = new_one(r->m, (Toml){.kind = TOML_LIST, .a = h->a, .b = h->b, .many = true}); set(r, to, k, l); p = pair_of(to, k->key); }
    if (p && p->is->kind == TOML_LIST && p->is->many) PUSH(r->m, p->is->list, now); else twice(r, k);
}
static Toml *open_table(Read *r, Toml *root, const Head *h) {
    Toml *now = table(r, h->a, h->b);
    if (h->many) return now;
    const Key *k = &h->path.p[h->path.n - 1];
    Toml *to = down(r, root, &h->path, false);
    TomlPair *p = to ? pair_of(to, k->key) : NULL;
    if (!p) return now;
    // Tables that stood under it before it was said are kept.
    if (p->is->kind == TOML_TABLE && p->is->implied && !p->is->dotted) now = p->is; else twice(r, k);
    size_t i = (size_t)(p - to->pairs.p);
    memmove(p, p + 1, (to->pairs.n - i - 1) * sizeof *p);
    to->pairs.n--;
    now->implied = now->dotted = false;
    return now;
}
static int by_key(const void *a, const void *b) {
    Text x = ((const TomlPair *)a)->key, y = ((const TomlPair *)b)->key;
    size_t n = x.n < y.n ? x.n : y.n;
    int c = n ? memcmp(x.p, y.p, n) : 0;
    return c ? c : (x.n > y.n) - (x.n < y.n);
}
static void sorted(Toml *t) {
    if (t->pairs.n) qsort(t->pairs.p, t->pairs.n, sizeof *t->pairs.p, by_key);
    for (size_t i = 0; i < t->pairs.n; i++) sorted(t->pairs.p[i].is);
    for (size_t i = 0; i < t->list.n; i++) sorted(t->list.p[i]);
}
Toml *toml_read(Mem *m, Text in, TomlWrong *wrong) {
    Read r = {.m = m, .in = in};
    cut(&r);
    Toml *root = table(&r, 0, 0), *now = table(&r, 0, 0);
    Head h = {0};
    // What a header is of is an implied table until it is said; the first is of none.
    now->implied = true;
    while (!r.hard.is) {
        Tok t = next(&r);
        if (t.is == END) break;
        if (t.is == BLANK) continue;
        if (t.is == LINE) { line(&r, t); continue; }
        if (t.is == NOTE) { note(&r, t); continue; }
        if (t.is == ']') { hard(&r, t.a, t.a, "missing table open", "`[`"); break; }
        if (t.is == ',' || t.is == '{' || t.is == '}') { hard(&r, t.a, t.a, "invalid key-value pair", "key"); break; }
        if (t.is == '[') {
            // The table before it is done with before this one's own words are looked at.
            close_table(&r, &root, &h, now);
            h = head(&r, t);
            if (!r.hard.is) now = open_table(&r, root, &h);
            continue;
        }
        Keys path = {0};
        if (t.is == '=') PUSH(m, path, key_of(&r, empty(t)));
        else {
            if (t.is == '.') { PUSH(m, path, key_of(&r, empty(t))); r.i--; } else PUSH(m, path, key_of(&r, t));
            dots(&r, &path);
            blank(&r);
            Tok e = next(&r);
            if (e.is != '=') { hard(&r, e.a, e.a, t.is == '.' ? "missing value for key" : "key with no value", "`=`"); break; }
        }
        blank(&r);
        Toml *v = value(&r, next(&r));
        if (r.hard.is) break;
        rest(&r);
        const Key *k = &path.p[path.n - 1];
        Toml *to = down(&r, now, &path, true);
        if (to) { if (path.n > 1 && !to->implied) twice(&r, k); else set(&r, to, k, v); }
    }
    if (!r.hard.is) close_table(&r, &root, &h, now);
    *wrong = r.hard.is ? r.hard : r.soft;
    if (!wrong->is) sorted(root);
    return root;
}

const char *toml_said(Mem *m, Text in, const TomlWrong *w) {
    size_t on = 0, over = w->a, from = 0, end, column = 0, at_ = 0, long_ = w->b - w->a;
    if (in.n) { at_ = w->a < in.n - 1 ? w->a : in.n - 1; over = w->a - at_; }
    for (size_t i = 0; i < at_; i++) if (in.p[i] == '\n') { on++; from = i + 1; }
    for (end = from; end < in.n && in.p[end] != '\n'; end++) {}
    if (in.n) { size_t n = 0; for (size_t i = from; i <= at_; i++) n += ((unsigned char)in.p[i] & 0xC0) != 0x80; column = n - 1; }
    // In the middle of a letter it is told in bytes.
    if (at_ + 1 < in.n && ((unsigned char)in.p[at_ + 1] & 0xC0) == 0x80 && ((unsigned char)in.p[at_] & 0x80)) column = at_ - from;
    column += over;
    size_t room = end - from > column ? end - from - column : 0;
    if (long_ > room) long_ = room;
    Bytes marks = {0};
    for (size_t i = 0; i <= column; i++) bytes_put(m, &marks, " ", 1);
    for (size_t i = 0; i < (long_ ? long_ : 1); i++) bytes_put(m, &marks, "^", 1);
    bytes_put(m, &marks, "", 1);
    const char *number_ = tree_fmt(m, "%zu", on + 1);
    int gutter = (int)strlen(number_) + 1;
    return tree_fmt(m, "TOML parse error at line %s, column %zu\n%*s|\n%s | %s\n%*s|%s\n%s\n", number_, column + 1, gutter, "", number_, tree_word_of(m, (Text){in.p + from, end - from}), gutter, "", (const char *)marks.p, w->message);
}
