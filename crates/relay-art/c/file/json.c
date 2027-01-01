#include "file/json.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { DEEP = 128, FEW = 16, NUMBER_ROOM = 64 };
static const Json NONE = {0};

LIST(Json, Jsons);
LIST(JsonPair, Pairs);
typedef struct {
    Mem *m;
    const uint8_t *p;
    size_t n, at;
    unsigned left;        // how much deeper it may go
    Room room;
    Jsons things;         // of the lists being read, one after another
    Pairs pairs;          // and of the objects
    Bytes plain;          // a text with escapes, as it is without them
    JsonWrong *w;
} Read;

// ---- what is wrong, and where

static bool wrong_at(Read *r, const char *why, size_t at) {
    size_t line = 1, from = 0;
    for (const uint8_t *q; (q = memchr(r->p + from, '\n', at - from)); from = (size_t)(q - r->p) + 1) line++;
    r->w->line = line;
    r->w->column = at - from;
    if (why != r->w->why) snprintf(r->w->why, sizeof r->w->why, "%s", why);
    return false;
}
/// Of the byte just taken, and of the one that is next.
static bool wrong_here(Read *r, const char *why) { return wrong_at(r, why, r->at); }
static bool wrong_next(Read *r, const char *why) { return wrong_at(r, why, r->at < r->n ? r->at + 1 : r->n); }

static const char CUT_LIST[] = "EOF while parsing a list", CUT_OBJECT[] = "EOF while parsing an object", CUT_TEXT[] = "EOF while parsing a string",
    CUT_VALUE[] = "EOF while parsing a value", BAD_NUMBER[] = "invalid number", LONE[] = "lone leading surrogate in hex escape", ESCAPE[] = "invalid escape",
    ENDS_HEX[] = "unexpected end of hex escape", COMMA[] = "trailing comma", MORE[] = "trailing characters", NO_KEY[] = "key must be a string";

// ---- texts

size_t utf8_good(const uint8_t *p, size_t n) {
    size_t i = 0;
    while (i < n) {
        uint64_t eight;
        while (n - i >= 8 && (memcpy(&eight, p + i, 8), !(eight & 0x8080808080808080u))) i += 8;
        if (i == n) break;
        uint8_t a = p[i];
        if (a < 0x80) { i++; continue; }
        size_t more = a >= 0xC2 && a <= 0xDF ? 1 : (a & 0xF0) == 0xE0 ? 2 : a >= 0xF0 && a <= 0xF4 ? 3 : 0;
        if (!more || n - i <= more) {
            // Cut short or not: this is where it stops being good.
            return i;
        }
        uint8_t low = a == 0xE0 ? 0xA0 : a == 0xF0 ? 0x90 : 0x80, high = a == 0xED ? 0x9F : a == 0xF4 ? 0x8F : 0xBF;
        if (p[i + 1] < low || p[i + 1] > high) return i;
        for (size_t k = 2; k <= more; k++) if ((p[i + k] & 0xC0) != 0x80) return i;
        i += more + 1;
    }
    return n;
}

/// To the next quote, backslash or control character, or the end.
static void to_special(Read *r) {
    const uint64_t ones = 0x0101010101010101u, high = ones << 7;
    size_t i = r->at;
    while (r->n - i >= 8) {
        uint64_t x;
        memcpy(&x, r->p + i, 8);
        uint64_t q = x ^ ones * '"', b = x ^ ones * '\\';
        uint64_t hit = (((x - ones * 0x20) & ~x) | ((q - ones) & ~q) | ((b - ones) & ~b)) & high;
        if (hit) { r->at = i + (size_t)__builtin_ctzll(hit) / 8; return; }
        i += 8;
    }
    while (i < r->n && r->p[i] >= 0x20 && r->p[i] != '"' && r->p[i] != '\\') i++;
    r->at = i;
}

static bool hex4(Read *r, uint32_t *out) {
    if (r->n - r->at < 4) { r->at = r->n; return wrong_here(r, CUT_TEXT); }
    uint32_t x = 0;
    bool good = true;
    for (int i = 0; i < 4; i++) {
        uint8_t c = r->p[r->at++], low = c | 0x20;
        uint32_t d = c >= '0' && c <= '9' ? c - '0' : low >= 'a' && low <= 'f' ? low - 'a' + 10 : 99;
        good &= d < 16;
        x = x << 4 | (d & 15);
    }
    *out = x;
    return good || wrong_here(r, ESCAPE);
}

static void put_rune(Read *r, uint32_t c) {
    uint8_t b[4];
    size_t n;
    if (c < 0x80) { b[0] = (uint8_t)c; n = 1; }
    else if (c < 0x800) { b[0] = (uint8_t)(0xC0 | c >> 6); n = 2; }
    else if (c < 0x10000) { b[0] = (uint8_t)(0xE0 | c >> 12); n = 3; }
    else { b[0] = (uint8_t)(0xF0 | c >> 18); n = 4; }
    for (size_t i = n; i-- > 1; c >>= 6) b[i] = (uint8_t)(0x80 | (c & 0x3F));
    bytes_put(r->m, &r->plain, b, n);
}

/// After a backslash.
static bool escape(Read *r) {
    if (r->at == r->n) return wrong_here(r, CUT_TEXT);
    uint8_t c = r->p[r->at++];
    switch (c) {
        case '"': case '\\': case '/': break;
        case 'b': c = 8; break;
        case 'f': c = 12; break;
        case 'n': c = 10; break;
        case 'r': c = 13; break;
        case 't': c = 9; break;
        case 'u': {
            uint32_t a, b;
            if (!hex4(r, &a)) return false;
            if (a >= 0xDC00 && a <= 0xDFFF) return wrong_here(r, LONE);
            if (a < 0xD800 || a > 0xDBFF) { put_rune(r, a); return true; }
            for (int i = 0; i < 2; i++) {
                if (r->at == r->n) return wrong_here(r, CUT_TEXT);
                if (r->p[r->at++] != "\\u"[i]) return wrong_here(r, ENDS_HEX);
            }
            if (!hex4(r, &b)) return false;
            if (b < 0xDC00 || b > 0xDFFF) return wrong_here(r, LONE);
            put_rune(r, ((a - 0xD800) << 10 | (b - 0xDC00)) + 0x10000);
            return true;
        }
        default: return wrong_here(r, ESCAPE);
    }
    PUSH(r->m, r->plain, c);
    return true;
}

/// After its first quote, to past its last.
static bool text(Read *r, const char **out, size_t *len) {
    size_t from = r->at;
    bool same = true;
    r->plain.n = 0;
    for (;;) {
        to_special(r);
        if (r->at == r->n) return wrong_here(r, CUT_TEXT);
        uint8_t c = r->p[r->at++];
        if (c != '"' && c != '\\') return wrong_here(r, "control character (\\u0000-\\u001F) found while parsing a string");
        size_t run = r->at - 1 - from;
        if (c == '"' && same) { *out = (const char *)r->p + from; *len = run; break; }
        bytes_put(r->m, &r->plain, r->p + from, run);
        if (c == '"') {
            char *keep = file_room(r->m, &r->room, r->plain.n);
            if (r->plain.n) memcpy(keep, r->plain.p, r->plain.n);
            *out = keep;
            *len = r->plain.n;
            break;
        }
        if (!escape(r)) return false;
        same = false;
        from = r->at;
    }
    size_t good = utf8_good((const uint8_t *)*out, *len);
    if (good == *len) return true;
    wrong_here(r, "invalid unicode code point");
    size_t back = *len - good;
    r->w->column = r->w->column > back ? r->w->column - back : 0;
    return false;
}

// ---- numbers: checked, and kept as they are said

static uint8_t next(const Read *r) { return r->at < r->n ? r->p[r->at] : 0; }
static bool is_digit(uint8_t c) { return c >= '0' && c <= '9'; }

/// After its minus, if it has one, which is at `from`.
static bool number(Read *r, size_t from, Json *out) {
    if (r->at == r->n) return wrong_here(r, CUT_VALUE);
    uint8_t c = r->p[r->at++];
    if (c == '0') { if (is_digit(next(r))) return wrong_next(r, BAD_NUMBER); }
    else if (is_digit(c)) while (is_digit(next(r))) r->at++;
    else return wrong_here(r, BAD_NUMBER);
    if (next(r) == '.') {
        r->at++;
        if (!is_digit(next(r))) return wrong_next(r, r->at < r->n ? BAD_NUMBER : CUT_VALUE);
        while (is_digit(next(r))) r->at++;
    }
    out->kind = JSON_NUMBER;
    size_t e = r->at;
    if ((next(r) | 0x20) != 'e') {
        out->text = (const char *)r->p + from;
        out->n = r->at - from;
        return true;
    }
    r->at++;
    char sign = '+';
    if (next(r) == '+' || next(r) == '-') sign = (char)r->p[r->at++];
    size_t power = r->at;
    if (r->at == r->n) return wrong_here(r, CUT_VALUE);
    if (!is_digit(r->p[r->at++])) return wrong_here(r, BAD_NUMBER);
    while (is_digit(next(r))) r->at++;
    // An exponent is kept with a small e and its sign.
    size_t head = e - from, tail = r->at - power;
    char *keep = file_room(r->m, &r->room, head + 2 + tail);
    memcpy(keep, r->p + from, head);
    keep[head] = 'e';
    keep[head + 1] = sign;
    memcpy(keep + head + 2, r->p + power, tail);
    out->text = keep;
    out->n = head + 2 + tail;
    return true;
}

// ---- objects

static uint64_t hash(const char *key, size_t len) {
    uint64_t h = len * 0x9E3779B97F4A7C15u;
    for (size_t i = 0; i < len; i += 8) {
        uint64_t x = 0;
        memcpy(&x, key + i, len - i < 8 ? len - i : 8);
        h = (h ^ x) * 0xD6E8FEB86659FD93u;
        h ^= h >> 32;
    }
    return h;
}
static bool same_key(const JsonPair *p, const char *key, size_t len) { return p->len == len && !memcmp(p->key, key, len); }

/// The place of a key in a table of places (each one more than it is, 0 for none), or the free one where it would be.
static uint32_t *seek(uint32_t *table, unsigned log, const JsonPair *pairs, const char *key, size_t len) {
    size_t mask = ((size_t)1 << log) - 1, i = hash(key, len) & mask;
    while (table[i] && !same_key(&pairs[table[i] - 1], key, len)) i = (i + 1) & mask;
    return &table[i];
}

/// The pairs from `from` on as an object. A key said twice stays where it was first, and is what it was said to be last.
static void object(Read *r, size_t from, Json *out) {
    JsonPair *said = r->pairs.p + from;
    size_t n = r->pairs.n - from, kept = 0;
    r->pairs.n = from;
    out->kind = JSON_OBJECT;
    if (!n) return;
    if (n >= UINT32_MAX / 4) give_up("an object of a thousand million keys");
    JsonPair *pairs;
    if (n <= FEW) {
        pairs = file_room(r->m, &r->room, n * sizeof *pairs);
        for (size_t i = 0; i < n; i++) {
            size_t k = 0;
            while (k < kept && !same_key(&pairs[k], said[i].key, said[i].len)) k++;
            if (k < kept) pairs[k].is = said[i].is; else pairs[kept++] = said[i];
        }
    } else {
        unsigned log = 6;
        while ((size_t)1 << log < 2 * n) log++;
        size_t table = sizeof(uint32_t) << log;
        uint32_t *places = file_room(r->m, &r->room, table + n * sizeof *pairs);
        pairs = (JsonPair *)(void *)((uint8_t *)places + table);
        for (size_t i = 0; i < n; i++) {
            uint32_t *at = seek(places, log, pairs, said[i].key, said[i].len);
            if (*at) pairs[*at - 1].is = said[i].is; else { pairs[kept] = said[i]; *at = (uint32_t)++kept; }
        }
        out->log = (uint8_t)log;
    }
    out->pairs = pairs;
    out->n = kept;
}

const Json *json_at(const Json *j, uint64_t i) { return j->kind == JSON_LIST && i < j->n ? &j->list[i] : &NONE; }
const Json *json_get_n(const Json *j, const char *key, size_t len) {
    if (j->kind != JSON_OBJECT || !j->n) return &NONE;
    if (j->log) {
        uint32_t *table = (uint32_t *)(void *)((uint8_t *)(uintptr_t)j->pairs - (sizeof(uint32_t) << j->log)), at = *seek(table, j->log, j->pairs, key, len);
        return at ? &j->pairs[at - 1].is : &NONE;
    }
    for (size_t i = 0; i < j->n; i++) if (same_key(&j->pairs[i], key, len)) return &j->pairs[i].is;
    return &NONE;
}

// ---- reading

static int to_word(Read *r) {   // the next byte that is no blank, or -1
    while (r->at < r->n) {
        uint8_t c = r->p[r->at];
        if (c != ' ' && c != '\n' && c != '\t' && c != '\r') return c;
        r->at++;
    }
    return -1;
}
static bool rest_of(Read *r, const char *word) {
    for (; *word; word++) {
        if (r->at == r->n) return wrong_here(r, CUT_VALUE);
        if (r->p[r->at++] != (uint8_t)*word) return wrong_here(r, "expected ident");
    }
    return true;
}
static bool value(Read *r, Json *out);

/// serde_json carries its numbers through other formats as an object with this one key, and takes such an object from a text
/// too: `{"$serde_json::private::Number": "1.50"}` is the number 1.50.
static const char TOKEN[] = "$serde_json::private::Number";
static bool said_number(Read *r, Json *out) {
    int c = to_word(r);
    if (c < 0) return wrong_next(r, CUT_OBJECT);
    if (c != ':') return wrong_next(r, "expected `:`");
    r->at++;
    c = to_word(r);
    if (c < 0) return wrong_next(r, CUT_VALUE);
    const char *is = NULL;
    char whole[80];
    Json v = {0};
    switch (c) {
        case '"': break;
        case 'n': case 't': case 'f': if (!value(r, &v)) return false; is = c == 'n' ? "null" : c == 't' ? "boolean `true`" : "boolean `false`"; break;
        case '[': is = "sequence"; break;
        case '{': is = "map"; break;
        default:
            if (c != '-' && !is_digit((uint8_t)c)) return wrong_next(r, "expected value");
            if (!value(r, &v)) return false;
            is = "number";
            // One that fits 64 bits is said.
            char t[24] = {0};
            if (v.n < sizeof t) {
                memcpy(t, v.text, v.n);
                char *end;
                bool plain = !memchr(t, '.', v.n) && !memchr(t, 'e', v.n) && strcmp(t, "-0");
                int minus = t[0] == '-';
                unsigned long long x = plain ? strtoull(t + minus, &end, 10) : 0;
                static const char *const MOST[2] = {"18446744073709551615", "9223372036854775808"};
                const char *most = MOST[minus];
                size_t digits = v.n - (size_t)minus, had = strlen(most);
                if (plain && (digits < had || (digits == had && strcmp(t + minus, most) <= 0))) { snprintf(whole, sizeof whole, "integer `%s%llu`", minus ? "-" : "", x); is = whole; }
            }
    }
    if (is) {
        char why[sizeof r->w->why];
        snprintf(why, sizeof why, "invalid type: %s, expected string containing a number", is);
        return wrong_here(r, why);
    }
    r->at++;
    const char *t;
    size_t n;
    if (!text(r, &t, &n)) return false;
    // The text is read as a text of its own: the places are of it.
    Read in = {.m = r->m, .p = (const uint8_t *)t, .n = n, .room = r->room, .w = r->w};
    bool good = true;
    if (!n) good = wrong_next(&in, CUT_VALUE);
    else if (t[0] != '-' && !is_digit((uint8_t)t[0])) good = wrong_next(&in, BAD_NUMBER);
    else {
        in.at = t[0] == '-';
        good = number(&in, 0, out);
        if (in.at < in.n) good = wrong_next(&in, BAD_NUMBER);
    }
    r->room = in.room;
    if (!good) return false;
    c = to_word(r);
    if (c == '}') { r->at++; return true; }
    return wrong_next(r, c < 0 ? CUT_OBJECT : c == ',' ? COMMA : MORE);
}

static bool list(Read *r, Json *out) {
    size_t from = r->things.n;
    for (bool first = true;; first = false) {
        int c = to_word(r);
        if (c < 0) return wrong_next(r, CUT_LIST);
        if (c == ']') break;
        if (!first) {
            if (c != ',') return wrong_next(r, "expected `,` or `]`");
            r->at++;
            c = to_word(r);
            if (c < 0) return wrong_next(r, CUT_VALUE);
            if (c == ']') return wrong_next(r, COMMA);
        }
        Json one = {0};
        if (!value(r, &one)) return false;
        PUSH(r->m, r->things, one);
    }
    r->at++;
    out->kind = JSON_LIST;
    out->n = r->things.n - from;
    if (out->n) {
        Json *keep = file_room(r->m, &r->room, out->n * sizeof *keep);
        memcpy(keep, r->things.p + from, out->n * sizeof *keep);
        out->list = keep;
    }
    r->things.n = from;
    return true;
}

static bool pairs(Read *r, Json *out) {
    size_t from = r->pairs.n;
    for (bool first = true;; first = false) {
        int c = to_word(r);
        if (c < 0) return wrong_next(r, CUT_OBJECT);
        if (c == '}') break;
        if (first) { if (c != '"') return wrong_next(r, NO_KEY); }
        else {
            if (c != ',') return wrong_next(r, "expected `,` or `}`");
            r->at++;
            c = to_word(r);
            if (c < 0) return wrong_next(r, CUT_VALUE);
            if (c != '"') return wrong_next(r, c == '}' ? COMMA : NO_KEY);
        }
        r->at++;
        JsonPair p = {0};
        if (!text(r, &p.key, &p.len)) return false;
        if (first && same_key(&p, TOKEN, sizeof TOKEN - 1)) return said_number(r, out);
        c = to_word(r);
        if (c < 0) return wrong_next(r, CUT_OBJECT);
        if (c != ':') return wrong_next(r, "expected `:`");
        r->at++;
        if (!value(r, &p.is)) return false;
        PUSH(r->m, r->pairs, p);
    }
    r->at++;
    object(r, from, out);
    return true;
}

static bool value(Read *r, Json *out) {
    int c = to_word(r);
    if (c < 0) return wrong_next(r, CUT_VALUE);
    if (is_digit((uint8_t)c)) return number(r, r->at, out);
    switch (c) {
        case 'n': r->at++; out->kind = JSON_NULL; return rest_of(r, "ull");
        case 't': r->at++; out->kind = JSON_TRUE; return rest_of(r, "rue");
        case 'f': r->at++; out->kind = JSON_FALSE; return rest_of(r, "alse");
        case '-': r->at++; return number(r, r->at - 1, out);
        case '"': r->at++; out->kind = JSON_TEXT; return text(r, &out->text, &out->n);
        case '[': case '{': {
            if (r->left == 1) return wrong_next(r, "recursion limit exceeded");
            r->left--;
            r->at++;
            bool good = c == '[' ? list(r, out) : pairs(r, out);
            r->left++;
            return good;
        }
        default: return wrong_next(r, "expected value");
    }
}

bool json_read(Mem *m, const void *of, size_t n, Json *out, JsonWrong *w) {
    static const uint8_t nothing[1];
    Read r = {.m = m, .p = n ? of : nothing, .n = n, .left = DEEP, .w = w};
    *out = NONE;
    *w = (JsonWrong){0};
    if (value(&r, out) && (to_word(&r) < 0 || wrong_next(&r, MORE))) return true;
    *out = NONE;
    return false;
}

bool json_u64(const Json *j, uint64_t *out) {
    if (j->kind != JSON_NUMBER || !j->n) return false;
    uint64_t x = 0;
    for (size_t i = 0; i < j->n; i++) {
        if (!is_digit((uint8_t)j->text[i])) return false;
        if (__builtin_mul_overflow(x, 10, &x) || __builtin_add_overflow(x, (uint64_t)(j->text[i] - '0'), &x)) return false;
    }
    *out = x;
    return true;
}

bool json_f64(const Json *j, double *out) {
    if (j->kind != JSON_NUMBER) return false;
    // Few digits and a small power of ten: both are held whole, so one division or multiplication rounds once, and right.
    static const double TEN[] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
    size_t i = 0, after = 0;
    uint64_t x = 0;
    bool minus = j->n && j->text[0] == '-', point = false, easy = j->n < 19;
    for (i = minus; easy && i < j->n; i++) {
        char c = j->text[i];
        if (c == '.') { point = true; continue; }
        if (!is_digit((uint8_t)c)) { easy = false; break; }
        x = x * 10 + (uint64_t)(c - '0');
        after += point;
    }
    if (easy && x <= (uint64_t)1 << 53 && after <= 22) {
        double d = (double)x / TEN[after];
        *out = minus ? -d : d;
        return true;
    }
    // strtod rounds right (glibc), whatever the length; it wants a zero at the end.
    char few[NUMBER_ROOM], *t = few;
    Mem m;
    bool many = j->n >= sizeof few;
    if (many) { mem_open(&m); size_t cap = 0; t = mem_grow(&m, NULL, &cap, j->n + 1, 1); }
    memcpy(t, j->text, j->n);
    t[j->n] = 0;
    double d = strtod(t, NULL);
    if (many) mem_close(&m);
    if (!isfinite(d)) return false;
    *out = d;
    return true;
}

// ---- writing

static void line(JsonOut *o) {
    uint8_t *p = bytes_more(o->m, &o->to, 1 + (size_t)o->deep * 2);
    p[0] = '\n';
    memset(p + 1, ' ', (size_t)o->deep * 2);
}
/// What goes before the next thing.
static void before(JsonOut *o) {
    if (o->keyed) { o->keyed = false; return; }
    if (!o->deep) return;
    if (!o->first) PUSH(o->m, o->to, ',');
    if (o->pretty) line(o);
    o->first = false;
}
void json_open(JsonOut *o, char bracket) { before(o); PUSH(o->m, o->to, (uint8_t)bracket); o->deep++; o->first = true; }
void json_close(JsonOut *o, char bracket) {
    if (!o->deep) give_up("a bracket closed that was not opened");
    o->deep--;
    if (o->pretty && !o->first) line(o);
    PUSH(o->m, o->to, (uint8_t)bracket);
    o->first = false;
}

static void letters(JsonOut *o, const char *text, size_t n) {
    size_t from = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t c = (uint8_t)text[i];
        if (__builtin_expect(c >= 0x20 && c != '"' && c != '\\', 1)) continue;
        bytes_put(o->m, &o->to, text + from, i - from);
        from = i + 1;
        char e[7];
        const char *is = c == '"' ? "\\\"" : c == '\\' ? "\\\\" : c == 8 ? "\\b" : c == 12 ? "\\f" : c == 10 ? "\\n" : c == 13 ? "\\r" : c == 9 ? "\\t" : NULL;
        if (!is) { snprintf(e, sizeof e, "\\u%04x", c); is = e; }
        bytes_put(o->m, &o->to, is, strlen(is));
    }
    bytes_put(o->m, &o->to, text + from, n - from);
}
/// What is written can always be read, whatever is quoted in it: of a damaged file, or cut off in the midst of a letter. A byte that is no UTF-8 is the sign for that.
static void quoted(JsonOut *o, const char *text, size_t n) {
    // Six bytes for one at most.
    if (n > SIZE_MAX / 16) give_up("a text longer than memory");
    PUSH(o->m, o->to, '"');
    for (size_t good; letters(o, text, good = utf8_good((const uint8_t *)text, n)), good < n; text += good + 1, n -= good + 1) bytes_put(o->m, &o->to, "\xEF\xBF\xBD", 3);
    PUSH(o->m, o->to, '"');
}
void json_say_n(JsonOut *o, const char *text, size_t n) { before(o); quoted(o, text, n); }
void json_key_n(JsonOut *o, const char *key, size_t n) {
    before(o);
    quoted(o, key, n);
    PUSH(o->m, o->to, ':');
    if (o->pretty) PUSH(o->m, o->to, ' ');
    o->keyed = true;
}
void json_raw(JsonOut *o, const void *text, size_t n) { before(o); bytes_put(o->m, &o->to, text, n); }
void json_word(JsonOut *o, const char *word) { json_raw(o, word, strlen(word)); }
void json_whole(JsonOut *o, uint64_t x) {
    char t[20];
    size_t n = 0;
    do t[19 - n++] = (char)('0' + x % 10); while (x /= 10);
    json_raw(o, t + 20 - n, n);
}
void json_real(JsonOut *o, double x) {
    char t[REAL_ROOM];
    if (isfinite(x)) json_raw(o, t, real_text(x, t)); else json_word(o, "null");
}
void json_real32(JsonOut *o, float x) {
    char t[REAL_ROOM];
    if (isfinite(x)) json_raw(o, t, real32_text(x, t)); else json_word(o, "null");
}
void json_put(JsonOut *o, const Json *j) {
    switch (j->kind) {
        case JSON_FALSE: json_word(o, "false"); break;
        case JSON_TRUE: json_word(o, "true"); break;
        case JSON_NUMBER: json_raw(o, j->text, j->n); break;
        case JSON_TEXT: json_say_n(o, j->text, j->n); break;
        case JSON_LIST:
            json_open(o, '[');
            for (size_t i = 0; i < j->n; i++) json_put(o, &j->list[i]);
            json_close(o, ']');
            break;
        case JSON_OBJECT:
            json_open(o, '{');
            for (size_t i = 0; i < j->n; i++) { json_key_n(o, j->pairs[i].key, j->pairs[i].len); json_put(o, &j->pairs[i].is); }
            json_close(o, '}');
            break;
        default: json_word(o, "null");
    }
}
