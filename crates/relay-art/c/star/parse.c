// Reads the text of a recipe into a tree, as starlark_syntax 0.14 does (lexer.rs, syntax/parser_rd.rs), and tells what is wrong in its words.
#include <stdio.h>
#include "star/in.h"

// ---- words and signs
typedef enum { K_END, K_LINE, K_IN, K_OUT, K_NAME, K_INT, K_NUM, K_TEXT, K_BYTES, K_F, K_FTEXT, K_FOPEN, K_FCLOSE, K_FBANG, K_FEND,
    K_AND, K_BREAK, K_CONTINUE, K_DEF, K_ELIF, K_ELSE, K_FOR, K_IF, K_ISIN, K_LAMBDA, K_LOAD, K_NOT, K_OR, K_PASS, K_RETURN,
    K_COMMA, K_SEMI, K_COLON, K_ADD_IS, K_SUB_IS, K_MUL_IS, K_DIV_IS, K_FLOOR_IS, K_MOD_IS, K_AND_IS, K_OR_IS, K_XOR_IS, K_SHL_IS, K_SHR_IS,
    K_SAME, K_OTHER, K_LE, K_GE, K_POWER, K_ARROW, K_IS, K_LT, K_GT, K_MINUS, K_PLUS, K_STAR, K_PERCENT, K_SLASH, K_FLOOR, K_DOT, K_BAND, K_BOR, K_BXOR, K_SHL, K_SHR, K_TILDE, K_DOTS,
    K_OPEN, K_OPEN_LIST, K_OPEN_DICT, K_CLOSE, K_CLOSE_LIST, K_CLOSE_DICT } Tk;
static const char *const WORD[] = {[K_AND] = "and", [K_BREAK] = "break", [K_CONTINUE] = "continue", [K_DEF] = "def", [K_ELIF] = "elif", [K_ELSE] = "else", [K_FOR] = "for", [K_IF] = "if", [K_ISIN] = "in",
    [K_LAMBDA] = "lambda", [K_LOAD] = "load", [K_NOT] = "not", [K_OR] = "or", [K_PASS] = "pass", [K_RETURN] = "return"};
static const char *const SIGN[] = {[K_COMMA] = ",", [K_SEMI] = ";", [K_COLON] = ":", [K_ADD_IS] = "+=", [K_SUB_IS] = "-=", [K_MUL_IS] = "*=", [K_DIV_IS] = "/=", [K_FLOOR_IS] = "//=", [K_MOD_IS] = "%=",
    [K_AND_IS] = "&=", [K_OR_IS] = "|=", [K_XOR_IS] = "^=", [K_SHL_IS] = "<<=", [K_SHR_IS] = ">>=", [K_SAME] = "==", [K_OTHER] = "!=", [K_LE] = "<=", [K_GE] = ">=", [K_POWER] = "**", [K_ARROW] = "->", [K_IS] = "=",
    [K_LT] = "<", [K_GT] = ">", [K_MINUS] = "-", [K_PLUS] = "+", [K_STAR] = "*", [K_PERCENT] = "%", [K_SLASH] = "/", [K_FLOOR] = "//", [K_DOT] = ".", [K_BAND] = "&", [K_BOR] = "|", [K_BXOR] = "^",
    [K_SHL] = "<<", [K_SHR] = ">>", [K_TILDE] = "~", [K_DOTS] = "...", [K_OPEN] = "(", [K_OPEN_LIST] = "[", [K_OPEN_DICT] = "{", [K_CLOSE] = ")", [K_CLOSE_LIST] = "]", [K_CLOSE_DICT] = "}"};
static const char *const RESERVED[] = {"as", "assert", "async", "await", "class", "del", "except", "finally", "from", "global", "import", "is", "nonlocal", "raise", "try", "while", "with", "yield"};

typedef struct { uint8_t k; uint32_t from, to; Val v; } Tok;
typedef struct { char quote; bool three, raw; uint32_t braces, rounds, squares; } Filled;       // an f"..{..}" that is open; braces 0: in its text
typedef struct { size_t n, cap; int64_t *at; } Levels;
typedef struct {
    Star *s; const char *t; size_t n, from, at;                  // from: where the last sign began, at: what is read next
    int64_t signs; Levels levels; bool done;
    Tok wait[2]; uint32_t waits, ups; bool up;                   // what comes before more is read: ups dedents at `out`
    uint32_t out; bool tab;
    Filled *filled; size_t n_filled, cap_filled;
} Lex;

static bool lex_wrong(Lex *l, size_t from, size_t to, const char *what, Text with) { fail_at(l->s, (uint32_t)from, (uint32_t)to, "Parse error: %s%t%s", what, with, with.p ? "`" : ""); return false; }
static Filled *open_text(Lex *l) { return l->n_filled && l->filled[l->n_filled - 1].braces == 0 ? &l->filled[l->n_filled - 1] : NULL; }
static Filled *open_expr(Lex *l) { return l->n_filled && l->filled[l->n_filled - 1].braces > 0 ? &l->filled[l->n_filled - 1] : NULL; }
static bool f_top(Lex *l) { Filled *f = open_expr(l); return f && f->braces == 1 && !f->rounds && !f->squares; }
static int64_t level(const Lex *l) { return l->levels.n ? l->levels.at[l->levels.n - 1] : 0; }

/// How far the line that begins here stands in, and whether that opens or closes a block. False: told.
static bool stands_in(Lex *l) {
    size_t p = l->at, begin = p;
    int64_t spaces = 0, tabs = 0;
    for (;; p++) {
        if (p >= l->n) { l->at = l->n; return true; }
        char c = l->t[p];
        if (c == ' ') spaces++;
        else if (c == '\t') tabs++;
        else if (c == '\n') { l->at = p; return true; }
        else if (c == '#') {
            spaces = tabs = 0;
            while (p < l->n && l->t[p] != '\n') p++;
            if (p >= l->n) { l->at = l->n; return true; }
            begin = p + 1;
        } else if (c != '\r') break;
    }
    l->at = p;
    int64_t in = spaces + tabs * 8;
    if (tabs) return lex_wrong(l, l->from, l->from, "tabs are not allowed", (Text){0});
    if (in > level(l)) {
        if (l->levels.n >= l->s->rules.nest) return lex_wrong(l, l->from, l->at, "too many blocks within each other", (Text){0});
        if (l->levels.n == l->levels.cap) {
            size_t want = l->levels.cap ? l->levels.cap * 2 : 16;
            int64_t *q = star_in_room(l->s, want * 8);
            if (l->levels.n) memcpy(q, l->levels.at, l->levels.n * 8);
            l->levels.at = q; l->levels.cap = want;
        }
        l->levels.at[l->levels.n++] = in;
        l->up = true; l->wait[0] = (Tok){.k = K_IN, .from = (uint32_t)begin, .to = (uint32_t)p};
        return true;
    }
    while (in < level(l)) { l->levels.n--; l->ups++; l->out = (uint32_t)begin; }
    return in == level(l) || lex_wrong(l, l->from, l->at, "incorrect indentation", (Text){0});
}

/// One letter written as a number. False: it is none.
static bool escaped(const Lex *l, size_t *p, int least, int most, uint32_t base, uint32_t *c) {
    int n = 0;
    *c = 0;
    while (n < most) {
        const char *q = l->t + *p;
        if (*p >= l->n) { if (n >= least) break; return false; }
        uint32_t v = *q >= '0' && *q <= '9' ? (uint32_t)(*q - '0') : (*q | 32) >= 'a' && (*q | 32) <= 'f' ? (uint32_t)((*q | 32) - 'a') + 10 : 99;
        if (v >= base) { if (n >= least) break; star_in_letter(&q, l->t + l->n); *p = (size_t)(q - l->t); return false; }
        *c = *c * base + v; n++; ++*p;
    }
    return *c < 0x110000 && (*c < 0xD800 || *c > 0xDFFF);
}
static bool escape(const Lex *l, size_t *p, Buf *b, bool bytes) {
    if (*p >= l->n) return false;
    char c = l->t[*p]; uint32_t u;
    static const char FROM[] = "nrtabfv\"'\\", TO[] = "\n\r\t\a\b\f\v\"'\\";
    const char *q = c ? strchr(FROM, c) : NULL;
    if (q) { ++*p; put_c(b, TO[q - FROM]); return true; }
    if (c == '\n') { ++*p; return true; }
    if (c == '\r') {
        ++*p;
        if (*p >= l->n) return false;
        q = l->t + *p; u = star_in_letter(&q, l->t + l->n);
        *p = (size_t)(q - l->t);
        return u == '\n';
    }
    if (c == 'x' || c == 'u' || c == 'U') {
        int n = c == 'x' ? 2 : c == 'u' ? 4 : 8;
        ++*p;
        if (!escaped(l, p, n, n, 16, &u)) return false;
        if (bytes && c == 'x') put_c(b, (char)u); else put_letter(b, u);
        return true;
    }
    if (c >= '0' && c <= '7') {
        if (!escaped(l, p, 1, 3, 8, &u) || (bytes && u > 255)) return false;
        if (bytes) put_c(b, (char)u); else put_letter(b, u);
        return true;
    }
    put_c(b, '\\');
    q = l->t + *p; put_letter(b, star_in_letter(&q, l->t + l->n));
    *p = (size_t)(q - l->t);
    return true;
}
static bool lex_text(Lex *l, Tok *o, bool raw, bool bytes) {
    char quote = l->t[l->at - 1];
    bool three = l->n - l->at >= 2 && l->t[l->at] == quote && l->t[l->at + 1] == quote;
    size_t p = l->at + (three ? 2 : 0), begin = p, end = 0;
    int same_ = 0;
    // Most hold nothing that needs care: found first, and taken as they are.
    for (; p < l->n; p++) {
        char c = l->t[p];
        if (c == quote) { if (++same_ == (three ? 3 : 1)) { end = p + 1; break; } continue; }
        same_ = 0;
        if (c == '\\' || c == '\r' || (c == '\n' && !three)) break;
    }
    if (p >= l->n) return lex_wrong(l, l->from, l->n, open_expr(l) && !bytes ? "f-string expression is missing closing `}" : "unfinished string literal", open_expr(l) && !bytes ? T("") : (Text){0});
    Buf b = {.s = l->s};
    if (end) {
        size_t n = end - (three ? 3 : 1) - begin;
        *o = (Tok){.k = bytes ? K_BYTES : K_TEXT, .from = (uint32_t)l->from, .to = (uint32_t)end};
        o->v = star_text(l->s, (Text){l->t + begin, n});
        if (bytes) o->v.kind = V_BYTES;
        l->at = end;
        return !l->s->failed;
    }
    star_in_put(&b, l->t + begin, p - begin);
    size_t less = 0;
    while (p < l->n) {
        char c = l->t[p++];
        if (c == quote) {
            if (++same_ == (three ? 3 : 1)) {
                if (three) b.n = b.n >= 2 ? b.n - 2 : 0;
                *o = (Tok){.k = bytes ? K_BYTES : K_TEXT, .from = (uint32_t)l->from, .to = (uint32_t)p};
                o->v = star_text(l->s, buf_text(&b));
                if (bytes) o->v.kind = V_BYTES;
                l->at = p;
                return !l->s->failed;
            }
            put_c(&b, c);
            continue;
        }
        same_ = 0;
        if (c == '\n' && !three) { less = 1; break; }
        if (c == '\r') continue;
        if (c != '\\') { put_c(&b, c); continue; }
        if (raw) {
            if (p >= l->n) break;
            const char *q = l->t + p; uint32_t u = star_in_letter(&q, l->t + l->n);
            if (u != '\'' && u != '"') put_c(&b, '\\');
            put_letter(&b, u);
            p = (size_t)(q - l->t);
            continue;
        }
        size_t was = p;
        if (escape(l, &p, &b, bytes)) continue;
        if (p == was) return lex_wrong(l, was - 1, p, "missing string escape sequence, only saw `\\`", (Text){0});
        return lex_wrong(l, was - 1, p, "invalid string escape sequence `", (Text){l->t + was, p - was});
    }
    return lex_wrong(l, l->from, p - less, "unfinished string literal", (Text){0});
}
/// The text of an f"..", up to where a value stands in it or it ends.
static bool lex_filled(Lex *l, Tok *o) {
    Filled *f = open_text(l);
    if (!f) give_up("a text that goes on without one that is open");
    size_t p = l->at, begin = p; int same_ = 0;
    Buf b = {.s = l->s};
    uint8_t then; size_t mark;
    for (;;) {
        if (p >= l->n) return lex_wrong(l, begin, p, "unfinished string literal", (Text){0});
        char c = l->t[p++];
        if (c == '{' || c == '}') {
            if (p < l->n && l->t[p] == c) { p++; put_c(&b, c); same_ = 0; continue; }
            if (c == '}') return lex_wrong(l, p - 1, p, "invalid input `", T("}"));
            f->braces = 1; then = K_FOPEN; mark = p - 1; break;
        }
        if (c == f->quote) {
            if (++same_ == (f->three ? 3 : 1)) { if (f->three) b.n -= 2; l->n_filled--; then = K_FEND; mark = p - (f->three ? 3 : 1); break; }
            put_c(&b, c); continue;
        }
        if (c == '\\' && !f->raw) {
            same_ = 0;
            if (!escape(l, &p, &b, false)) return lex_wrong(l, p - 1, p, "invalid string escape sequence `", T("\\"));
        } else if (c == '\\') {
            same_ = 0;
            if (p >= l->n) { put_c(&b, '\\'); continue; }
            const char *q = l->t + p; uint32_t u = star_in_letter(&q, l->t + l->n);
            if (u != (uint8_t)f->quote) put_c(&b, '\\');
            put_letter(&b, u);
            p = (size_t)(q - l->t);
        } else if (c == '\n' && !f->three) return lex_wrong(l, begin, p, "unfinished string literal", (Text){0});
        else if (c == '\r') same_ = 0;
        else { same_ = 0; put_c(&b, c); }
    }
    l->at = p;
    Tok next = {.k = then, .from = (uint32_t)mark, .to = (uint32_t)p};
    if (!b.n) { *o = next; return true; }
    l->wait[0] = next; l->waits = 1;
    *o = (Tok){.k = K_FTEXT, .from = (uint32_t)begin, .to = (uint32_t)mark, .v = star_text(l->s, buf_text(&b))};
    return !l->s->failed;
}
static bool lex_number(Lex *l, Tok *o) {
    const char *t = l->t; size_t n = l->n, p = l->at, a = p;
    #define DIGIT(i) ((i) < n && t[i] >= '0' && t[i] <= '9')
    uint32_t base = 10;
    if (t[p] == '0' && p + 1 < n) {
        char c = (char)(t[p + 1] | 32);
        uint32_t k = c == 'x' ? 16 : c == 'o' ? 8 : c == 'b' ? 2 : 10;
        size_t q = p + 2;
        if (k != 10) while (q < n && ((t[q] >= '0' && t[q] < '0' + (int)(k > 10 ? 10 : k)) || (k == 16 && (t[q] | 32) >= 'a' && (t[q] | 32) <= 'f'))) q++;
        if (k != 10 && q > p + 2) { base = k; a = p + 2; p = q; }
    }
    if (base == 10) {
        bool point = false;
        while (DIGIT(p)) p++;
        if (p < n && t[p] == '.') { point = true; p++; while (DIGIT(p)) p++; }
        if (p < n && (t[p] == 'e' || t[p] == 'E')) {
            size_t q = p + 1;
            if (q < n && (t[q] == '+' || t[q] == '-')) q++;
            if (DIGIT(q)) { point = true; p = q; while (DIGIT(p)) p++; }
        }
        if (point) {
            double d = 0.;
            if (!read_num(l->s, (Text){t + a, p - a}, &d)) return false;
            l->at = p;
            *o = (Tok){.k = K_NUM, .from = (uint32_t)l->from, .to = (uint32_t)p, .v = star_num(d)};
            return true;
        }
    }
    #undef DIGIT
    l->at = p;
    if (base == 10 && p - a > 1 && t[a] == '0') return lex_wrong(l, l->from, p, "integer cannot have leading 0, got `", (Text){t + a, p - a});
    *o = (Tok){.k = K_INT, .from = (uint32_t)l->from, .to = (uint32_t)p, .v = num_read(l->s, (Text){t + a, p - a}, base)};
    return !wrong(o->v);
}
/// The next word or sign. False: told.
static bool lex(Lex *l, Tok *o) {
    if (!tick(l->s)) return false;
    if (l->up) { l->up = false; *o = l->wait[0]; return true; }
    if (l->waits) { l->waits = 0; *o = l->wait[0]; return true; }
    if (l->ups) { l->ups--; *o = (Tok){.k = K_OUT, .from = l->out, .to = l->out}; return true; }
    if (open_text(l)) return lex_filled(l, o);
    if (l->done) { *o = (Tok){.k = K_END}; return true; }
    const char *t = l->t; size_t n = l->n;
    if (f_top(l) && l->at < n && t[l->at] == '!' && !(l->at + 1 < n && t[l->at + 1] == '=')) {
        *o = (Tok){.k = K_FBANG, .from = (uint32_t)l->at, .to = (uint32_t)l->at + 1};
        l->from = l->at++;
        return true;
    }
    for (;;) {
        size_t p = l->at;
        while (p < n) {
            if (t[p] == ' ') p++;
            else if (t[p] == '\\' && p + 1 < n && t[p + 1] == '\n') p += 2;
            else if (t[p] == '\\' && p + 2 < n && t[p + 1] == '\r' && t[p + 2] == '\n') p += 3;
            else if (t[p] == '#') while (p < n && t[p] != '\n' && t[p] != '\r') p++;
            else break;
        }
        l->from = l->at = p;
        if (p >= n) {
            l->done = true;
            l->ups = (uint32_t)l->levels.n; l->out = (uint32_t)n; l->levels.n = 0;
            *o = (Tok){.k = K_LINE, .from = (uint32_t)n, .to = (uint32_t)n};
            return true;
        }
        char c = t[p];
        size_t line = c == '\n' ? 1 : c == '\r' && p + 1 < n && t[p + 1] == '\n' ? 2 : 0;
        if (line) {
            l->at = p + line;
            if (l->signs != 0 || open_expr(l)) continue;
            if (!stands_in(l)) return false;
            *o = (Tok){.k = K_LINE, .from = (uint32_t)p, .to = (uint32_t)(p + line)};
            return true;
        }
        break;
    }
    size_t p = l->at; char c = t[p];
    if (c == '\t') return lex_wrong(l, p, p, "tabs are not allowed", (Text){0});
    if ((c >= '0' && c <= '9') || (c == '.' && p + 1 < n && t[p + 1] >= '0' && t[p + 1] <= '9')) return lex_number(l, o);
    if (((c | 32) >= 'a' && (c | 32) <= 'z') || c == '_') {
        while (p < n && (((t[p] | 32) >= 'a' && (t[p] | 32) <= 'z') || t[p] == '_' || (t[p] >= '0' && t[p] <= '9'))) p++;
        Text w = {t + l->at, p - l->at};
        if (p < n && (t[p] == '"' || t[p] == '\'') && w.n <= 2) {
            bool raw = same_text(w, T("r")), f = same_text(w, T("f")), fr = same_text(w, T("fr")), b = same_text(w, T("b")), br = same_text(w, T("br")) || same_text(w, T("rb"));
            if (raw || b || br) { l->at = p + 1; return lex_text(l, o, raw || br, b || br); }
            if (f || fr) {
                l->at = p + 1;
                bool three = n - l->at >= 2 && t[l->at] == t[p] && t[l->at + 1] == t[p];
                if (three) l->at += 2;
                if (l->n_filled >= l->s->rules.nest) return lex_wrong(l, l->from, l->at, "too many f-strings within each other", (Text){0});
                if (l->n_filled == l->cap_filled) {
                    size_t want = l->cap_filled ? l->cap_filled * 2 : 4;
                    Filled *q = star_in_room(l->s, want * sizeof *q);
                    if (l->n_filled) memcpy(q, l->filled, l->n_filled * sizeof *q);
                    l->filled = q; l->cap_filled = want;
                }
                l->filled[l->n_filled++] = (Filled){.quote = t[p], .three = three, .raw = fr};
                *o = (Tok){.k = K_F, .from = (uint32_t)l->from, .to = (uint32_t)l->at};
                return true;
            }
        }
        l->at = p;
        *o = (Tok){.k = K_NAME, .from = (uint32_t)l->from, .to = (uint32_t)p};
        for (uint8_t k = K_AND; k <= K_RETURN; k++) if (same_text(w, (Text){WORD[k], strlen(WORD[k])})) { o->k = k; return true; }
        for (size_t k = 0; k < sizeof RESERVED / sizeof *RESERVED; k++) if (same_text(w, (Text){RESERVED[k], strlen(RESERVED[k])})) return lex_wrong(l, l->from, p, "cannot use reserved keyword `", w);
        o->v = val_of(V_TEXT, str_word(l->s, w));
        return !l->s->failed;
    }
    if (c == '"' || c == '\'') { l->at = p + 1; return lex_text(l, o, false, false); }
    uint8_t best = 0; size_t len = 0;
    for (uint8_t k = K_COMMA; k <= K_CLOSE_DICT; k++) {
        size_t m = strlen(SIGN[k]);
        if (m > len && m <= n - p && memcmp(SIGN[k], t + p, m) == 0) { best = k; len = m; }
    }
    if (!len) {
        const char *q = t + p;
        star_in_letter(&q, t + n);
        l->at = (size_t)(q - t);
        return lex_wrong(l, p, l->at, "invalid input `", (Text){t + p, l->at - p});
    }
    l->at = p + len;
    *o = (Tok){.k = best, .from = (uint32_t)p, .to = (uint32_t)(p + len)};
    Filled *f = open_expr(l);
    switch (best) {
        case K_OPEN: l->signs++; if (f) f->rounds++; break;
        case K_OPEN_LIST: l->signs++; if (f) f->squares++; break;
        case K_OPEN_DICT: l->signs++; if (f) f->braces++; break;
        case K_CLOSE: l->signs--; if (f && f->rounds) f->rounds--; break;
        case K_CLOSE_LIST: l->signs--; if (f && f->squares) f->squares--; break;
        case K_CLOSE_DICT:
            if (f_top(l)) { f->braces = 0; o->k = K_FCLOSE; break; }
            if (f) f->braces--;
            l->signs--; break;
        default: break;
    }
    return true;
}

// ---- the tree
typedef struct { Star *s; Lex lex; Tok now; bool lost; uint32_t end, nest; StarWrong *soft; } Read;     // lost: the lexer told a mistake

Node *node_new(Star *s, uint32_t kind, uint32_t from, uint32_t to) { Node *n = star_in_room(s, sizeof *n); n->kind = (uint8_t)kind; n->from = from; n->to = to; return n; }
void node_add(Star *s, Node *n, Node *kid) {
    if (!n->n || (n->n >= 4 && !(n->n & (n->n - 1)))) {
        Node **k = star_in_room(s, (n->n ? n->n * 2 : 4) * sizeof *k);
        if (n->n) memcpy(k, n->kids, n->n * sizeof *k);
        n->kids = k;
    }
    n->kids[n->n++] = kid;
}
static void step(Read *r) {
    if (r->now.k != K_END) r->end = r->now.to;
    if (r->lost) { r->now = (Tok){.k = K_END}; return; }
    if (!lex(&r->lex, &r->now)) { r->lost = true; r->now = (Tok){.k = K_END}; }
}
static uint32_t pos(const Read *r) { return r->now.k != K_END ? r->now.from : r->end; }
static bool eat(Read *r, uint8_t k) { if (r->now.k != k) return false; step(r); return true; }
static Node *node(Read *r, uint32_t kind, uint32_t from) { return node_new(r->s, kind, from, r->end); }
static Node *expected(Read *r, const char *what) {
    if (r->lost || r->s->failed) return NULL;                    // the lexer's own mistake is the one that counts
    const Tok *t = &r->now; Buf b = {.s = r->s};
    if (t->k == K_END) { fail_at(r->s, r->end, r->end, "Parse error: unexpected end of file, expected %s", what); return NULL; }
    if (t->k >= K_COMMA) { put_s(&b, "symbol '"); put_s(&b, SIGN[t->k]); put_s(&b, "'"); }
    else if (t->k >= K_AND) { put_s(&b, "keyword '"); put_s(&b, WORD[t->k]); put_s(&b, "'"); }
    else switch (t->k) {
        case K_LINE: put_s(&b, "new line"); break;
        case K_IN: put_s(&b, "new indentation block"); break;
        case K_OUT: put_s(&b, "end of indentation block"); break;
        case K_NAME: put_s(&b, "identifier '"); put_str(&b, t->v); put_s(&b, "'"); break;
        case K_INT: put_s(&b, "integer literal '"); put_val(&b, t->v); put_s(&b, "'"); break;
        case K_NUM: put_s(&b, "float literal '"); put_short(&b, t->v.d); put_s(&b, "'"); break;
        case K_TEXT: put_s(&b, "string literal "); put_debug(&b, text_of(t->v.text)); break;
        case K_BYTES: put_s(&b, "bytes literal ("); put_int(&b, star_int((int64_t)t->v.text->n), 10, false); put_s(&b, " bytes)"); break;
        case K_F: put_s(&b, "f-string start"); break;
        case K_FTEXT: put_s(&b, "f-string text "); put_debug(&b, text_of(t->v.text)); break;
        case K_FOPEN: put_s(&b, "f-string expression start '{'"); break;
        case K_FCLOSE: put_s(&b, "f-string expression end '}'"); break;
        case K_FBANG: put_s(&b, "f-string bang '!'"); break;
        default: put_s(&b, "f-string end"); break;
    }
    fail_at(r->s, t->from, t->to, "Parse error: unexpected %t, expected %s", buf_text(&b), what);
    return NULL;
}
static bool need(Read *r, uint8_t k) {
    if (eat(r, k)) return true;
    char what[24];
    if (k >= K_COMMA) snprintf(what, sizeof what, "symbol '%s'", SIGN[k]);
    else if (k >= K_AND) snprintf(what, sizeof what, "keyword '%s'", WORD[k]);
    expected(r, k >= K_AND ? what : k == K_LINE ? "new line" : k == K_IN ? "new indentation block" : k == K_FCLOSE ? "f-string expression end '}'" : "f-string end");
    return false;
}
/// A mistake of what was read: it counts even where the lexer has found one further on.
static Node *bad(Read *r, uint32_t from, uint32_t to, const char *why) { if (r->lost) r->s->failed = false; fail_at(r->s, from, to, "%s", why); return NULL; }
static void soft(StarWrong *w, const char *why, uint32_t from, uint32_t to) { if (!w->wrong) *w = (StarWrong){.wrong = true, .at = true, .from = from, .to = to, .why = {why, strlen(why)}}; }
static bool deeper(Read *r) {
    if (r->nest < r->s->rules.nest && !low(r->s)) { r->nest++; return true; }
    if (r->s->failed) r->s->failed = r->lost;
    bad(r, pos(r), pos(r), "Parse error: too many brackets or blocks within each other");
    return false;
}

static Node *test(Read *r); static Node *infix(Read *r, Node *lhs, int least); static Node *stmt(Read *r);
static Node *expr(Read *r, int least);

/// What may stand left of =.
static bool may_be_set(Read *r, const Node *n) {
    if (n->kind == N_TUPLE || n->kind == N_LIST) { for (uint32_t i = 0; i < n->n; i++) if (!may_be_set(r, n->kids[i])) return false; return true; }
    if (n->kind == N_NAME || n->kind == N_DOT || n->kind == N_INDEX) return true;
    bad(r, n->from, n->to, "left-hand-side of assignment must take the form `a`, `a.b` or `a[b]`");
    return false;
}
static bool type_path(Read *r, const Node *n) {
    if (n->kind == N_NAME) return true;
    if (n->kind != N_DOT) { bad(r, n->from, n->to, "Expecting path like `a.b.c`"); return false; }
    const Node *a = n->a;
    while (a->kind == N_DOT) a = a->a;
    if (a->kind != N_NAME) { bad(r, a->from, a->to, "Only dot expression of form `ident.ident` is allowed in type expression"); return false; }
    if (!same_text(text_of(n->name), T("type"))) return true;
    Text t = {r->lex.t + a->from, n->a->to - a->from};           // `a.b` as it stands, which holds no more than names and points
    if (r->lost) r->s->failed = false;
    fail_at(r->s, a->from, a->to, "`%t.type` is not allowed in type expression, use `%t` instead", t, t);
    return false;
}
static bool may_be_type(Read *r, const Node *n, bool lists) {
    const char *t = NULL;
    switch (n->kind) {
        case N_LIST:
            if (!lists && !n->n) { bad(r, n->from, n->to, "Empty list is not allowed in type expression"); return false; }
            if (!lists && n->n == 1) { t = "list of 1 element"; break; }
            // fall through
        case N_TUPLE: for (uint32_t i = 0; i < n->n; i++) if (!may_be_type(r, n->kids[i], n->kind == N_LIST && lists)) return false; return true;
        case N_NAME: case N_ELLIPSIS: return true;
        case N_DOT: return type_path(r, n);
        case N_INDEX: if (n->a->kind == N_NAME) return may_be_type(r, n->b, false); t = "array indirection where array is not an identifier"; break;
        case N_INDEX2: return type_path(r, n->a) && may_be_type(r, n->b, true) && may_be_type(r, n->c, true);
        case N_OP: if (n->op == OP_BOR) return may_be_type(r, n->a, false) && may_be_type(r, n->b, false); t = "bin op except `|`"; break;
        case N_CALL: t = "call"; break;
        case N_SLICE: t = "slice"; break;
        case N_LAMBDA: t = "lambda"; break;
        case N_CONST: t = n->val.kind == V_TEXT ? "string literal" : n->val.kind == V_NUM ? "float" : n->val.kind == V_BYTES ? "bytes literal" : "int"; break;
        case N_NOT: t = "not"; break;
        case N_MINUS: t = "minus"; break;
        case N_PLUS: t = "plus"; break;
        case N_BNOT: t = "bit not"; break;
        case N_IF: t = "if"; break;
        case N_DICT: t = "dict"; break;
        case N_LISTS: t = "list comprehension"; break;
        case N_DICTS: t = "dict comprehension"; break;
        default: t = "f-string"; break;
    }
    if (r->lost) r->s->failed = false;
    fail_at(r->s, n->from, n->to, "%s expression is not allowed in type expression", t);
    return false;
}
static Node *type(Read *r) { Node *n = test(r); return n && may_be_type(r, n, false) ? n : NULL; }
static Node *text(Read *r) {
    if (r->now.k != K_TEXT) return expected(r, "string literal");
    Node *n = node_new(r->s, N_CONST, r->now.from, r->now.to);
    n->val = r->now.v;
    step(r);
    return n;
}

static bool starts_expr(const Read *r) {
    switch (r->now.k) {
        case K_NAME: case K_INT: case K_NUM: case K_TEXT: case K_F: case K_OPEN: case K_OPEN_LIST: case K_OPEN_DICT: case K_PLUS: case K_MINUS: case K_TILDE: case K_NOT: case K_DOTS: return true;
        default: return false;
    }
}
static Node *unary(Read *r);
/// a, b, c without brackets; `vars`: between `for` and `in`.
static Node *more(Read *r, uint32_t from, Node *first, bool last_comma, bool vars) {
    if (!first || r->now.k != K_COMMA) return first;
    Node *n = node(r, N_TUPLE, from); bool comma = false;
    node_add(r->s, n, first);
    while (eat(r, K_COMMA)) {
        comma = true;
        if (!starts_expr(r) && (vars || r->now.k != K_LAMBDA)) break;
        Node *k;
        if (vars) { k = unary(r); if (k) k = infix(r, k, 7); } else k = test(r);
        if (!k) return NULL;
        node_add(r->s, n, k);
        comma = false;
    }
    n->to = r->end;
    return comma && !last_comma ? bad(r, from, r->end, "unparenthesized tuple with trailing comma") : n;
}
static Node *tests(Read *r, bool last_comma) { uint32_t l = pos(r); return more(r, l, test(r), last_comma, false); }
static Node *variables(Read *r) { uint32_t l = pos(r); Node *n = unary(r); if (n) n = infix(r, n, 7); return more(r, l, n, false, true); }

static Node *param(Read *r, bool typed) {
    uint32_t l = pos(r); uint8_t k = r->now.k;
    uint32_t kind = k == K_POWER ? N_KWARGS : k == K_STAR ? N_ARGS : k == K_SLASH ? N_SLASH : N_PARAM;
    if (kind != N_PARAM) step(r);
    if (kind == N_SLASH) return node(r, N_SLASH, l);
    if (kind == N_ARGS && r->now.k != K_NAME) return node(r, N_BARE_STAR, l);
    if (r->now.k != K_NAME) return expected(r, "identifier");
    Node *n = node(r, kind, l);
    n->name = r->now.v.text;
    step(r);
    if (typed && eat(r, K_COLON) && !(n->b = type(r))) return NULL;
    if (kind == N_PARAM && eat(r, K_IS) && !(n->a = test(r))) return NULL;
    n->to = r->end;
    return n;
}
static bool params(Read *r, Node *of, bool typed, uint8_t until) {
    if (r->now.k == until) return true;
    do {
        Node *p = param(r, typed);
        if (!p) return false;
        node_add(r->s, of, p);
    } while (eat(r, K_COMMA) && r->now.k != until);
    return true;
}
static void check_args(Read *r, const Node *call) {
    enum { PLACE, NAMED, STAR, WORDS } at = PLACE;
    Val seen = {0};
    for (uint32_t i = 0; i < call->n; i++) {
        const Node *a = call->kids[i];
        if (a->kind == N_POS) { if (at != PLACE) { soft(r->soft, "positional argument after non positional", a->from, a->to); return; } }
        else if (a->kind == N_NAMED) {
            if (at > NAMED) { soft(r->soft, "named argument after *args or **kwargs", a->from, a->to); return; }
            if (!seen.kind) seen = star_dict(r->s);
            if (dict_set(r->s, seen.dict, val_of(V_TEXT, a->name), str_hash(a->name), star_none())) { soft(r->soft, "repeated named argument", a->from, a->from + (uint32_t)a->name->n); return; }
            at = NAMED;
        } else if (a->kind == N_STAR) { if (at > NAMED) { soft(r->soft, "Args array after another args or kwargs", a->from, a->to); return; } at = STAR; }
        else { if (at == WORDS) { soft(r->soft, "Multiple kwargs dictionary in arguments", a->from, a->to); return; } at = WORDS; }
    }
}
static Node *primary(Read *r, Node *lhs); static Node *ternary(Read *r, Node *n);
static Node *argument(Read *r) {
    uint32_t l = pos(r); uint8_t k = r->now.k;
    Node *a = node(r, k == K_POWER ? N_WORDS : k == K_STAR ? N_STAR : N_POS, l);
    if (k == K_NAME) {
        Node *name = node_new(r->s, N_NAME, r->now.from, r->now.to);
        name->name = r->now.v.text;
        step(r);
        if (eat(r, K_IS)) { a->kind = N_NAMED; a->name = name->name; a->a = test(r); }
        else { a->a = primary(r, name); if (a->a) a->a = infix(r, a->a, 0); if (a->a) a->a = ternary(r, a->a); }
    } else { if (k == K_POWER || k == K_STAR) step(r); a->a = test(r); }
    a->to = r->end;
    return a->a ? a : NULL;
}
static Node *index_of(Read *r, Node *of) {
    Node *n = node(r, N_SLICE, of->from);
    n->a = of;
    if (r->now.k != K_COLON) {
        n->b = test(r);
        if (!n->b) return NULL;
        if (eat(r, K_COMMA)) { n->kind = N_INDEX2; if (!(n->c = test(r))) return NULL; }
        else if (r->now.k != K_COLON) n->kind = N_INDEX;
    }
    if (n->kind == N_SLICE) {
        step(r);
        if (r->now.k != K_CLOSE_LIST && r->now.k != K_COLON && !(n->c = test(r))) return NULL;
        if (eat(r, K_COLON) && r->now.k != K_CLOSE_LIST && !(n->d = test(r))) return NULL;
    }
    if (!need(r, K_CLOSE_LIST)) return NULL;
    n->to = r->end;
    return n;
}
static Node *primary(Read *r, Node *lhs) {
    while (lhs) {
        uint8_t k = r->now.k;
        if (k != K_DOT && k != K_OPEN && k != K_OPEN_LIST) return lhs;
        step(r);
        if (k == K_OPEN_LIST) { lhs = index_of(r, lhs); continue; }
        Node *n = node(r, k == K_DOT ? N_DOT : N_CALL, lhs->from);
        n->a = lhs;
        if (k == K_DOT) {
            if (r->now.k != K_NAME) return expected(r, "identifier");
            n->name = r->now.v.text;
            step(r);
        } else {
            if (r->now.k != K_CLOSE) do {
                Node *a = argument(r);
                if (!a) return NULL;
                node_add(r->s, n, a);
            } while (eat(r, K_COMMA) && r->now.k != K_CLOSE);
            if (!need(r, K_CLOSE)) return NULL;
            check_args(r, n);
        }
        n->to = r->end;
        lhs = n;
    }
    return NULL;
}
static bool clauses(Read *r, Node *n) {
    while (r->now.k == K_FOR || r->now.k == K_IF) {
        bool loop = r->now.k == K_FOR;
        Node *c = node(r, loop ? N_FOR_IN : N_WHERE, pos(r));
        step(r);
        if (loop) {
            if (!(c->a = variables(r)) || !need(r, K_ISIN) || !(c->b = expr(r, 0)) || !may_be_set(r, c->a)) return false;
        } else if (!(c->a = expr(r, 0))) return false;
        node_add(r->s, n, c);
    }
    return true;
}
static Node *list(Read *r) {
    uint32_t l = pos(r);
    step(r);
    Node *n = node(r, N_LIST, l);
    if (r->now.k != K_CLOSE_LIST) {
        Node *k = test(r);
        if (!k) return NULL;
        if (r->now.k == K_FOR) { n->kind = N_LISTS; n->a = k; if (!clauses(r, n)) return NULL; }
        else {
            node_add(r->s, n, k);
            while (eat(r, K_COMMA) && r->now.k != K_CLOSE_LIST) { k = test(r); if (!k) return NULL; node_add(r->s, n, k); }
        }
    }
    if (!need(r, K_CLOSE_LIST)) return NULL;
    n->to = r->end;
    return n;
}
static Node *dict(Read *r) {
    uint32_t l = pos(r);
    step(r);
    Node *n = node(r, N_DICT, l);
    if (r->now.k != K_CLOSE_DICT) do {
        Node *k = test(r);
        if (!k || !need(r, K_COLON)) return NULL;
        Node *v = test(r);
        if (!v) return NULL;
        if (!n->n && r->now.k == K_FOR) { n->kind = N_DICTS; n->a = k; n->b = v; if (!clauses(r, n)) return NULL; break; }
        node_add(r->s, n, k); node_add(r->s, n, v);
    } while (eat(r, K_COMMA) && r->now.k != K_CLOSE_DICT);
    if (!need(r, K_CLOSE_DICT)) return NULL;
    n->to = r->end;
    return n;
}
/// f"..": the tool's dialect has none, but what is wrong inside is told first.
static Node *filled(Read *r) {
    uint32_t l = pos(r); const char *kinds = "invalid f-string conversion specifier, expected 's' or 'r'";
    step(r);
    while (r->now.k == K_FTEXT || r->now.k == K_FOPEN) {
        bool open = r->now.k == K_FOPEN;
        step(r);
        if (!open) continue;
        if (!test(r)) return NULL;
        if (r->now.k == K_FBANG) {
            uint32_t b = pos(r);
            step(r);
            if (r->now.k != K_NAME) return bad(r, b, pos(r), kinds);
            Text w = text_of(r->now.v.text);
            step(r);
            if (!same_text(w, T("s")) && !same_text(w, T("r"))) return bad(r, b, r->end, kinds);
        }
        if (!need(r, K_FCLOSE)) return NULL;
    }
    if (!need(r, K_FEND)) return NULL;
    soft(r->soft, "Your Starlark dialect must enable f-strings to use them", l, r->end);
    return node(r, N_FSTRING, l);
}
static Node *atom(Read *r) {
    uint32_t l = pos(r); Node *n;
    switch (r->now.k) {
        case K_NAME: n = node_new(r->s, N_NAME, l, r->now.to); n->name = r->now.v.text; step(r); return n;
        case K_INT: case K_NUM: case K_TEXT: case K_BYTES: n = node_new(r->s, N_CONST, l, r->now.to); n->val = r->now.v; step(r); return n;
        case K_DOTS: n = node_new(r->s, N_ELLIPSIS, l, r->now.to); step(r); return n;
        case K_F: return filled(r);
        case K_OPEN:
            step(r);
            if (eat(r, K_CLOSE)) return node(r, N_TUPLE, l);
            n = tests(r, true);
            return n && need(r, K_CLOSE) ? n : NULL;
        case K_OPEN_LIST: return list(r);
        case K_OPEN_DICT: return dict(r);
        default: return expected(r, "expression");
    }
}
static Node *unary(Read *r) {
    uint8_t k = r->now.k;
    if (!deeper(r)) return NULL;
    Node *n;
    if (k == K_PLUS || k == K_MINUS || k == K_TILDE) {
        uint32_t l = pos(r);
        step(r);
        Node *a = unary(r);
        n = a ? node(r, k == K_PLUS ? N_PLUS : k == K_MINUS ? N_MINUS : N_BNOT, l) : NULL;
        if (n) n->a = a;
    } else n = primary(r, atom(r));
    r->nest--;
    return n;
}
static bool binds(uint8_t k, uint8_t *op, int *left) {
    static const struct { uint8_t k, op, left; } BY[] = {{K_OR, OP_OR, 1}, {K_AND, OP_AND, 3}, {K_SAME, OP_EQ, 5}, {K_OTHER, OP_NE, 5}, {K_LT, OP_LT, 5}, {K_GT, OP_GT, 5}, {K_LE, OP_LE, 5}, {K_GE, OP_GE, 5},
        {K_ISIN, OP_IN, 5}, {K_NOT, OP_NOT_IN, 5}, {K_BOR, OP_BOR, 7}, {K_BXOR, OP_BXOR, 9}, {K_BAND, OP_BAND, 11}, {K_SHL, OP_SHL, 13}, {K_SHR, OP_SHR, 13}, {K_PLUS, OP_ADD, 15}, {K_MINUS, OP_SUB, 15},
        {K_STAR, OP_MUL, 17}, {K_PERCENT, OP_MOD, 17}, {K_SLASH, OP_DIV, 17}, {K_FLOOR, OP_FLOOR, 17}};
    for (size_t i = 0; i < sizeof BY / sizeof *BY; i++) if (BY[i].k == k) { *op = BY[i].op; *left = BY[i].left; return true; }
    return false;
}
static Node *infix(Read *r, Node *lhs, int least) {
    uint8_t op, next; int left, any;
    while (lhs && binds(r->now.k, &op, &left) && left >= least) {
        step(r);
        if (op == OP_NOT_IN && !eat(r, K_ISIN)) return expected(r, "'in' after 'not'");
        Node *rhs = expr(r, left + 1);
        if (!rhs) return NULL;
        Node *n = node_new(r->s, N_OP, lhs->from, rhs->to);
        n->op = op; n->a = lhs; n->b = rhs;
        if (left == 5 && binds(r->now.k, &next, &any) && any == 5) return expected(r, "end of expression (comparisons do not chain: `0 < k and k < 5`, not `0 < k < 5`)");
        lhs = n;
    }
    return lhs;
}
static Node *expr(Read *r, int least) {
    if (r->now.k != K_NOT || least > 5) return infix(r, unary(r), least);
    uint32_t l = pos(r);
    if (!deeper(r)) return NULL;
    step(r);
    Node *a = expr(r, 5);
    r->nest--;
    if (!a) return NULL;
    Node *n = node(r, N_NOT, l);
    n->a = a;
    return infix(r, n, least);
}
static Node *ternary(Read *r, Node *n) {
    if (!n || r->now.k != K_IF) return n;
    step(r);
    Node *o = node(r, N_IF, n->from);
    o->b = n;
    if (!(o->a = expr(r, 0)) || !need(r, K_ELSE) || !(o->c = test(r))) return NULL;
    o->to = r->end;
    return o;
}
static Node *test(Read *r) {
    if (!deeper(r)) return NULL;
    Node *n;
    if (r->now.k == K_LAMBDA) {
        n = node(r, N_LAMBDA, pos(r));
        step(r);
        if (!params(r, n, false, K_COLON) || !need(r, K_COLON) || !(n->b = test(r))) n = NULL;
        else n->to = r->end;
    } else n = ternary(r, expr(r, 0));
    r->nest--;
    return n;
}

// ---- statements
static Node *block(Node *n, uint32_t to) { if (n->n == 1) return n->kids[0]; n->to = to; return n; }
static Node *load(Read *r) {
    uint32_t l = pos(r);
    step(r);
    Node *n = node(r, N_LOAD, l);
    if (!need(r, K_OPEN) || !(n->a = text(r))) return NULL;
    if (r->now.k != K_CLOSE && !need(r, K_COMMA)) return NULL;
    while (r->now.k != K_CLOSE) {
        Node *k;
        if (r->now.k == K_NAME) {
            k = node_new(r->s, N_NAME, r->now.from, r->now.to);
            k->name = r->now.v.text;
            step(r);
            if (!eat(r, K_IS)) return bad(r, k->from, k->to, "Parse error: expected string literal in load statement");
            if (!text(r)) return NULL;
        } else if (r->now.k == K_TEXT) { k = text(r); k->kind = N_NAME; k->name = str_word(r->s, text_of(k->val.text)); }
        else return expected(r, "string literal or identifier");
        node_add(r->s, n, k);
        if (!eat(r, K_COMMA)) break;
    }
    if (!need(r, K_CLOSE)) return NULL;
    if (!n->n) soft(r->soft, "`load` statement requires at least two arguments", n->a->from, n->a->to);
    n->to = r->end;
    return n;
}
static Node *small(Read *r) {
    uint32_t l = pos(r); uint8_t k = r->now.k; Node *n;
    if (k == K_LOAD) return load(r);
    if (k == K_BREAK || k == K_CONTINUE || k == K_PASS || k == K_RETURN) {
        step(r);
        n = node(r, k == K_BREAK ? N_BREAK : k == K_CONTINUE ? N_CONTINUE : k == K_PASS ? N_PASS : N_RETURN, l);
        if (k == K_RETURN && r->now.k != K_LINE && r->now.k != K_SEMI && r->now.k != K_END) { if (!(n->a = tests(r, false))) return NULL; n->to = r->end; }
        return n;
    }
    Node *first = test(r), *t = NULL;
    if (!first) return NULL;
    bool many = r->now.k == K_COMMA;
    Node *lhs = more(r, l, first, false, false);
    if (!lhs) return NULL;
    if (eat(r, K_COLON) && !(t = type(r))) return NULL;
    static const uint8_t OP[] = {[K_ADD_IS] = OP_ADD, [K_SUB_IS] = OP_SUB, [K_MUL_IS] = OP_MUL, [K_DIV_IS] = OP_DIV, [K_FLOOR_IS] = OP_FLOOR, [K_MOD_IS] = OP_MOD, [K_AND_IS] = OP_BAND, [K_OR_IS] = OP_BOR, [K_XOR_IS] = OP_BXOR,
        [K_SHL_IS] = OP_SHL, [K_SHR_IS] = OP_SHR};
    k = r->now.k;
    if (k != K_IS && !(k >= K_ADD_IS && k <= K_SHR_IS)) {
        if (many || t) return expected(r, "assignment operator");
        n = node(r, N_EXPR, l);
        n->a = lhs;
        return n;
    }
    step(r);
    Node *rhs = tests(r, false);
    if (!rhs) return NULL;
    n = node(r, k == K_IS ? N_ASSIGN : N_CHANGE, l);
    n->a = lhs; n->b = rhs; n->c = t;
    if (k != K_IS) {
        n->op = OP[k];
        if (lhs->kind == N_TUPLE || lhs->kind == N_LIST) return bad(r, lhs->from, lhs->to, "left-hand-side of modifying assignment cannot be a list or tuple");
    }
    if (!may_be_set(r, lhs)) return NULL;
    if (t && k != K_IS) return bad(r, t->from, t->to, "type annotations not allowed on augmented assignments");
    if (t && (lhs->kind == N_TUPLE || lhs->kind == N_LIST)) return bad(r, t->from, t->to, "type annotations not allowed on multiple assignments");
    return n;
}
static Node *simple(Read *r) {
    Node *n = node(r, N_BLOCK, pos(r));
    do {
        Node *k = small(r);
        if (!k) return NULL;
        node_add(r->s, n, k);
    } while (eat(r, K_SEMI) && r->now.k != K_LINE && r->now.k != K_END);
    return need(r, K_LINE) ? block(n, r->end) : NULL;
}
static Node *suite(Read *r) {
    if (r->now.k != K_LINE) return simple(r);
    while (eat(r, K_LINE)) {}
    if (!need(r, K_IN)) return NULL;
    while (eat(r, K_LINE)) {}
    Node *n = node(r, N_BLOCK, pos(r));
    do {
        Node *k = stmt(r);
        if (!k) return NULL;
        node_add(r->s, n, k);
        while (eat(r, K_LINE)) {}
    } while (r->now.k != K_OUT && r->now.k != K_END);
    uint32_t to = r->end;
    eat(r, K_OUT);
    return block(n, to);
}
static Node *branch(Read *r) {
    if (!deeper(r)) return NULL;
    Node *n = node(r, N_BRANCH, pos(r));
    step(r);
    if (!(n->a = test(r)) || !need(r, K_COLON) || !(n->b = suite(r))) return NULL;
    n->to = r->end;
    if (r->now.k == K_ELIF) { if (!(n->c = branch(r))) return NULL; n->to = n->c->to; }
    else if (eat(r, K_ELSE)) { if (!need(r, K_COLON) || !(n->c = suite(r))) return NULL; n->to = r->end; }
    r->nest--;
    return n;
}
static Node *stmt(Read *r) {
    uint8_t k = r->now.k;
    if (k == K_IF) return branch(r);
    if (k != K_DEF && k != K_FOR) return simple(r);
    if (!deeper(r)) return NULL;
    Node *n = node(r, k == K_DEF ? N_DEF : N_FOR, pos(r));
    step(r);
    if (k == K_FOR) {
        if (!(n->a = variables(r)) || !need(r, K_ISIN) || !(n->b = test(r)) || !need(r, K_COLON) || !(n->c = suite(r)) || !may_be_set(r, n->a)) return NULL;
    } else {
        if (r->now.k != K_NAME) return expected(r, "identifier");
        n->a = node_new(r->s, N_NAME, r->now.from, r->now.to);
        n->a->name = n->name = r->now.v.text;
        step(r);
        if (!need(r, K_OPEN) || !params(r, n, true, K_CLOSE) || !need(r, K_CLOSE)) return NULL;
        if (eat(r, K_ARROW) && !(n->c = type(r))) return NULL;
        if (!need(r, K_COLON) || !(n->b = suite(r))) return NULL;
    }
    n->to = r->end;
    r->nest--;
    return n;
}
Node *star_in_parse(Star *s, StarWrong *wrong_too) {
    Read r = {.s = s, .lex = {.s = s, .t = s->text.p, .n = s->text.n}, .soft = wrong_too};
    if (!good_text(s->text.p, s->text.n) || s->text.n >= UINT32_MAX) { fail_at(s, 0, 0, "Parse error: the text is not UTF-8, or too long"); return NULL; }
    if (!stands_in(&r.lex)) return NULL;
    step(&r);
    while (eat(&r, K_LINE)) {}
    Node *n = node(&r, N_BLOCK, pos(&r));
    while (r.now.k != K_END) {
        Node *k = stmt(&r);
        if (!k) return NULL;
        node_add(s, n, k);
        while (eat(&r, K_LINE)) {}
    }
    return s->failed ? NULL : block(n, r.end);
}
