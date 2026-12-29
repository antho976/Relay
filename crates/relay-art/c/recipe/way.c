// The three walks over the tables of ways.c: printing, JSON, being the same.
#include <stdio.h>
#include "recipe/recipe.h"

static uint64_t count_of(const Way *w, const void *of) { uint64_t x = 0; memcpy(&x, of, w->size); return x; }     // little ends first, as all we run on has them
static int64_t signed_whole(const Way *w, const void *of) { int64_t x = 0; memcpy(&x, of, w->size); unsigned up = (unsigned)(64 - 8 * w->size); return (int64_t)((uint64_t)x << up) >> up; }
static double real_of(const void *of) { double x; memcpy(&x, of, sizeof x); return x; }
static float real32_of(const void *of) { float x; memcpy(&x, of, sizeof x); return x; }
static bool bool_of(const void *of) { bool x; memcpy(&x, of, sizeof x); return x; }
static const void *pointed(const void *of) { const void *p; memcpy(&p, of, sizeof p); return p; }
static const char *inside(const void *of, size_t at) { return (const char *)of + at; }
/// MANY and MAP have the same shape whatever they are of.
typedef struct { const char *p; size_t n, cap; } Any;
static Any many(const void *of) { Any a; memcpy(&a, of, sizeof a); return a; }
static uint32_t kind_of(const Way *w, const void *of) { uint32_t is; memcpy(&is, of, sizeof is); if (is >= w->n) out_of_list(w->name, 0, is, w->n); return is; }
static void hexed(const void *key, char out[65]) { const uint8_t *k = key; for (int i = 0; i < 32; i++) { out[i * 2] = "0123456789abcdef"[k[i] >> 4]; out[i * 2 + 1] = "0123456789abcdef"[k[i] & 15]; } out[64] = 0; }
/// long_ is `long` to the Rust.
static size_t name_long(const char *name) { size_t n = strlen(name); return n && name[n - 1] == '_' ? n - 1 : n; }

// ---- as {:?} prints it
typedef struct { Mem *m; Bytes *to; bool whole; } Say;      // whole: for a key, see recipe_say_whole
static void say(Say *s, const char *t) { bytes_put(s->m, s->to, t, strlen(t)); }
static void say_n(Say *s, const char *t, size_t n) { bytes_put(s->m, s->to, t, n); }
static void say_uint(Say *s, uint64_t x) { char t[24]; size_t n = sizeof t; do t[--n] = (char)('0' + x % 10); while (x /= 10); say_n(s, t + n, sizeof t - n); }
/// From the digits serde writes to those {:?} has: the same digits, other places for the point and the exponent.
static void say_real(Say *s, double x, bool half) {
    if (x != x) { say(s, "NaN"); return; }
    if (x < 0. || (x == 0. && 1. / x < 0.)) { say(s, "-"); x = -x; }
    if (x == 0.) { say(s, "0.0"); return; }
    if (x > 1.7976931348623157e308) { say(s, "inf"); return; }
    char t[REAL_ROOM], d[REAL_ROOM]; size_t n = half ? real32_text((float)x, t) : real_text(x, t), many_ = 0; int64_t point = 0, power = 0; bool dot = false;
    for (size_t i = 0; i < n; i++) {
        if (t[i] == '.') { dot = true; continue; }
        if (t[i] == 'e') { bool less = t[i + 1] == '-'; for (i += 1 + (less || t[i + 1] == '+'); i < n; i++) power = power * 10 + (t[i] - '0'); if (less) power = -power; break; }
        if (!dot) point++;
        SPOT(d, many_++) = t[i];
    }
    size_t zeros = 0;
    while (zeros + 1 < many_ && d[zeros] == '0') zeros++;
    point += power - (int64_t)zeros;
    while (many_ > zeros + 1 && d[many_ - 1] == '0') many_--;
    // Halfway between two Rust's own printing takes the upper and serde the even.
    if (star_tie_below(x, (int64_t)many_ - (int64_t)zeros - point)) d[many_ - 1]++;
    const char *digits = d + zeros; int64_t k = (int64_t)(many_ - zeros);        // the number is 0.digits * 10^point
    if ((half ? (double)(float)x : x) >= 1e16 || x < 1e-4) {
        say_n(s, digits, 1);
        if (k > 1) { say(s, "."); say_n(s, digits + 1, (size_t)k - 1); }
        say(s, "e");
        if (point < 1) say(s, "-");
        say_uint(s, (uint64_t)(point < 1 ? 1 - point : point - 1));
        return;
    }
    if (point <= 0) { say(s, "0."); for (int64_t i = point; i < 0; i++) say(s, "0"); say_n(s, digits, (size_t)k); return; }
    say_n(s, digits, (size_t)(k < point ? k : point));
    for (int64_t i = k; i < point; i++) say(s, "0");
    say(s, ".");
    if (k > point) say_n(s, digits + point, (size_t)(k - point)); else say(s, "0");
}
static void say_text(Say *s, const char *p, size_t n) {
    say(s, "\"");
    for (size_t i = 0; i < n;) {
        size_t from = i; uint32_t c = (uint8_t)p[i++];
        if (c >= 0xC0) { int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; c &= 0x3Fu >> more; while (more-- && i < n) c = c << 6 | ((uint8_t)p[i++] & 0x3F); }
        if (c == 0) say(s, "\\0");
        else if (c == '\n') say(s, "\\n");
        else if (c == '\r') say(s, "\\r");
        else if (c == '\t') say(s, "\\t");
        else if (c == '"') say(s, "\\\"");
        else if (c == '\\') say(s, "\\\\");
        else if (star_escaped(c)) {
            say(s, "\\u{");
            int k = 1;
            while (k < 6 && c >> (4 * k)) k++;
            while (k-- > 0) say_n(s, &"0123456789abcdef"[c >> (4 * k) & 15], 1);
            say(s, "}");
        } else say_n(s, p + from, i - from);
    }
    say(s, "\"");
}
static void say_json_pairs(Say *s, const Json *j);
static void say_json(Say *s, const Json *j) {
    switch ((JsonKind)j->kind) {
        case JSON_NULL: say(s, "Null"); break;
        case JSON_FALSE: say(s, "Bool(false)"); break;
        case JSON_TRUE: say(s, "Bool(true)"); break;
        case JSON_NUMBER: say(s, "Number("); say_n(s, j->text, j->n); say(s, ")"); break;
        case JSON_TEXT: say(s, "String("); say_text(s, j->text, j->n); say(s, ")"); break;
        case JSON_LIST: say(s, "Array ["); for (size_t i = 0; i < j->n; i++) { if (i) say(s, ", "); say_json(s, &j->list[i]); } say(s, "]"); break;
        case JSON_OBJECT: say(s, "Object "); say_json_pairs(s, j); break;
    }
}
static void say_json_pairs(Say *s, const Json *j) {
    say(s, "{");
    for (size_t i = 0; i < j->n; i++) { if (i) say(s, ", "); say_text(s, j->pairs[i].key, j->pairs[i].len); say(s, ": "); say_json(s, &j->pairs[i].is); }
    say(s, "}");
}
static void walk(Say *s, const Way *w, const void *of) {
    if (s->whole && w == recipe_way_RSpan()) return;
    switch (w->is) {
        case WAY_F64: say_real(s, real_of(of), false); break;
        case WAY_F32: say_real(s, (double)real32_of(of), true); break;
        case WAY_UINT: say_uint(s, count_of(w, of)); break;
        case WAY_INT: { int64_t x = signed_whole(w, of); if (x < 0) say(s, "-"); say_uint(s, x < 0 ? -(uint64_t)x : (uint64_t)x); break; }
        case WAY_BOOL: say(s, bool_of(of) ? "true" : "false"); break;
        case WAY_TEXT: { Text t; memcpy(&t, of, sizeof t); say_text(s, t.p, t.n); break; }
        case WAY_JSON: say_json(s, of); break;
        case WAY_JSON_MAP: say_json_pairs(s, of); break;
        case WAY_XF: {
            Xf x; memcpy(&x, of, sizeof x); say(s, "Xf([");
            for (int i = 0; i < 3; i++) { say(s, i ? ", [" : "["); for (int k = 0; k < 4; k++) { if (k) say(s, ", "); say_real(s, x.m[i][k], false); } say(s, "]"); }
            say(s, "])"); break;
        }
        case WAY_STRUCT: case WAY_FIELDS:
            say(s, w->name);
            if (!w->n) break;
            say(s, w->is == WAY_STRUCT ? " { " : "{ ");
            for (size_t i = 0; i < w->n; i++) { if (w->parts[i].how == NEWER && recipe_nothing(w->parts[i].of(), inside(of, w->parts[i].at))) continue; if (i) say(s, ", "); say_n(s, w->parts[i].name, name_long(w->parts[i].name)); say(s, ": "); walk(s, w->parts[i].of(), inside(of, w->parts[i].at)); }
            say(s, " }"); break;
        case WAY_TUPLE: case WAY_SPREAD: case WAY_WRAP:
            say(s, w->name); say(s, "(");
            for (size_t i = 0; i < w->n; i++) { if (i) say(s, ", "); walk(s, w->parts[i].of(), inside(of, w->parts[i].at)); }
            say(s, ")"); break;
        case WAY_WORDS: say(s, w->parts[kind_of(w, of)].name); break;
        case WAY_ENUM: {
            const WayPart *v = &w->parts[kind_of(w, of)]; say(s, v->name);
            if (!v->of) break;
            const Way *in = v->of();
            if (in->is == WAY_FIELDS) say(s, " ");
            else if (in->is != WAY_SPREAD) { say(s, "("); walk(s, in, inside(of, v->at)); say(s, ")"); break; }
            walk(s, in, inside(of, v->at)); break;
        }
        case WAY_LIST: { Any a = many(of); const Way *in = w->of(); say(s, "["); for (size_t i = 0; i < a.n; i++) { if (i) say(s, ", "); walk(s, in, a.p + i * in->size); } say(s, "]"); break; }
        case WAY_ROW: { const Way *in = w->of(); say(s, "["); for (size_t i = 0; i < w->n; i++) { if (i) say(s, ", "); walk(s, in, inside(of, i * in->size)); } say(s, "]"); break; }
        case WAY_MAP: {
            Any a = many(of); const Way *in = w->of(); say(s, "{");
            for (size_t i = 0; i < a.n; i++) for (size_t k = 0; k < 2; k++) { if (i || k) say(s, k ? ": " : ", "); walk(s, in->parts[k].of(), a.p + i * in->size + in->parts[k].at); }
            say(s, "}"); break;
        }
        case WAY_BOX: walk(s, w->of(), pointed(of)); break;
        case WAY_MAY: if (!pointed(of)) say(s, "None"); else { say(s, "Some("); walk(s, w->of(), pointed(of)); say(s, ")"); } break;
        case WAY_OPT: if (!bool_of(of)) say(s, "None"); else { say(s, "Some("); walk(s, w->of(), inside(of, w->v)); say(s, ")"); } break;
        // All that was made from its key would be printed there; two are one when their keys are.
        case WAY_KEYED: { char hex[65]; hexed(of, hex); say(s, w->name); say(s, "("); say(s, hex); say(s, ")"); break; }
        // Told by its kind alone, the first part of what it is of.
        case WAY_MADE: { const Way *in = w->of(); const void *p = pointed(of); if (s->whole && p) { walk(s, in, p); break; } say(s, w->name); say(s, "("); if (p) { Text t; memcpy(&t, inside(p, in->parts[0].at), sizeof t); say_n(s, t.p, t.n); } else say(s, "?"); say(s, ")"); break; }
        case WAY_LATER: say(s, "?"); break;
    }
}
void recipe_say(Mem *m, Bytes *to, const Way *w, const void *of) { Say s = {m, to, false}; walk(&s, w, of); }
void recipe_say_whole(Mem *m, Bytes *to, const Way *w, const void *of) { Say s = {m, to, true}; walk(&s, w, of); }
Text recipe_debug(Mem *m, const Way *w, const void *of) { Bytes b = {0}; recipe_say(m, &b, w, of); return (Text){(const char *)b.p, b.n}; }

// ---- nothing in it
static bool json_nothing(const Json *j) { return j->kind == JSON_NULL || (j->kind >= JSON_TEXT && !j->n); }
bool recipe_nothing(const Way *w, const void *of) {
    switch (w->is) {
        case WAY_F64: return real_of(of) == 0.;
        case WAY_F32: return real32_of(of) == 0.f;
        case WAY_UINT: case WAY_INT: return count_of(w, of) == 0;
        case WAY_BOOL: return !bool_of(of);
        case WAY_TEXT: { Text t; memcpy(&t, of, sizeof t); return !t.n; }
        case WAY_JSON: case WAY_JSON_MAP: return json_nothing(of);
        case WAY_XF: return false;
        case WAY_STRUCT: case WAY_FIELDS: case WAY_TUPLE: case WAY_SPREAD: case WAY_WRAP:
            for (size_t i = 0; i < w->n; i++) if (!recipe_nothing(w->parts[i].of(), inside(of, w->parts[i].at))) return false;
            return true;
        case WAY_WORDS: case WAY_ENUM: return kind_of(w, of) == 0;
        case WAY_LIST: case WAY_MAP: return !many(of).n;
        case WAY_ROW: { const Way *in = w->of(); for (size_t i = 0; i < w->n; i++) if (!recipe_nothing(in, inside(of, i * in->size))) return false; return true; }
        case WAY_BOX: return recipe_nothing(w->of(), pointed(of));
        case WAY_MAY: return !pointed(of);
        case WAY_OPT: return !bool_of(of);
        case WAY_KEYED: case WAY_MADE: return false;
        case WAY_LATER: return true;
    }
    return false;
}
static bool is_one(const Way *w, const void *of) { return w->is == WAY_F64 ? real_of(of) == 1. : count_of(w, of) == 1; }

// ---- as serde writes it
static Text put_in(const char *name, uint32_t how, char to[64]) {
    size_t n = 0;
    for (const char *p = name; *p && n + 2 < 64; p++) {
        bool up = *p >= 'A' && *p <= 'Z';
        if (up && (how & SNAKE) && p != name) to[n++] = '_';
        to[n++] = up && (how & (LOWER | SNAKE)) ? (char)(*p + 32) : *p;
    }
    return (Text){to, n};
}
static void fields(JsonOut *o, const Way *w, const void *of) {
    for (size_t i = 0; i < w->n; i++) {
        const WayPart *p = &w->parts[i]; const Way *in = p->of(); const void *at = inside(of, p->at);
        if (p->how == OUT || ((p->how == ANY || p->how == NEWER) && recipe_nothing(in, at)) || (p->how == NOT_1 && is_one(in, at))) continue;
        json_key_n(o, p->name, name_long(p->name));
        recipe_json(o, in, at);
    }
}
static void listed(JsonOut *o, const Way *w, const void *of) { json_open(o, '['); for (size_t i = 0; i < w->n; i++) recipe_json(o, w->parts[i].of(), inside(of, w->parts[i].at)); json_close(o, ']'); }
static const Way *unboxed(const Way *w, const void **of) { while (w->is == WAY_BOX) { *of = pointed(*of); w = w->of(); } return w; }
static void one_of(JsonOut *o, const Way *w, const void *of) {
    const WayPart *v = &w->parts[kind_of(w, of)]; char t[64]; Text name = put_in(v->name, w->how, t); const void *at = inside(of, v->at);
    const Way *in = v->of ? unboxed(v->of(), &at) : NULL;
    if (w->how & UNTAGGED) { if (in) recipe_json(o, in, at); else json_word(o, "null"); return; }
    if (w->how & TAG_OP) {
        json_open(o, '{'); json_key(o, "op"); json_say_n(o, name.p, name.n);
        if (in && (in->is == WAY_FIELDS || in->is == WAY_STRUCT)) fields(o, in, at);
        else if (in && in->is == WAY_ENUM) {     // an enum in it has its own kind as a key beside "op"
            const WayPart *v2 = &in->parts[kind_of(in, at)]; char t2[64]; Text n2 = put_in(v2->name, in->how, t2);
            json_key_n(o, n2.p, n2.n);
            if (v2->of) recipe_json(o, v2->of(), inside(at, v2->at)); else json_word(o, "null");
        } else if (in) give_up("a kind under \"op\" that has no names in it");
        json_close(o, '}'); return;
    }
    if (!in) { json_say_n(o, name.p, name.n); return; }
    json_open(o, '{'); json_key_n(o, name.p, name.n); recipe_json(o, in, at); json_close(o, '}');
}
void recipe_json(JsonOut *o, const Way *w, const void *of) {
    switch (w->is) {
        case WAY_F64: json_real(o, real_of(of)); break;
        case WAY_F32: json_real32(o, real32_of(of)); break;
        case WAY_UINT: json_whole(o, count_of(w, of)); break;
        case WAY_INT: { char t[24]; int n = snprintf(t, sizeof t, "%lld", (long long)signed_whole(w, of)); json_raw(o, t, (size_t)n); break; }
        case WAY_BOOL: json_word(o, bool_of(of) ? "true" : "false"); break;
        case WAY_TEXT: { Text t; memcpy(&t, of, sizeof t); json_say_n(o, t.p ? t.p : "", t.n); break; }
        case WAY_JSON: case WAY_JSON_MAP: json_put(o, of); break;
        case WAY_XF: { Xf x; memcpy(&x, of, sizeof x); json_open(o, '['); for (int i = 0; i < 3; i++) { json_open(o, '['); for (int k = 0; k < 4; k++) json_real(o, x.m[i][k]); json_close(o, ']'); } json_close(o, ']'); break; }
        case WAY_STRUCT: case WAY_FIELDS: json_open(o, '{'); fields(o, w, of); json_close(o, '}'); break;
        case WAY_WRAP: if (w->n == 1) { recipe_json(o, w->parts[0].of(), inside(of, w->parts[0].at)); break; } listed(o, w, of); break;
        case WAY_TUPLE: case WAY_SPREAD: listed(o, w, of); break;
        case WAY_WORDS: { char t[64]; Text n = put_in(w->parts[kind_of(w, of)].name, w->how, t); json_say_n(o, n.p, n.n); break; }
        case WAY_ENUM: one_of(o, w, of); break;
        case WAY_LIST: { Any a = many(of); const Way *in = w->of(); json_open(o, '['); for (size_t i = 0; i < a.n; i++) recipe_json(o, in, a.p + i * in->size); json_close(o, ']'); break; }
        case WAY_ROW: { const Way *in = w->of(); json_open(o, '['); for (size_t i = 0; i < w->n; i++) recipe_json(o, in, inside(of, i * in->size)); json_close(o, ']'); break; }
        case WAY_MAP: {
            Any a = many(of); const Way *in = w->of(); json_open(o, '{');
            for (size_t i = 0; i < a.n; i++) {
                const char *at = a.p + i * in->size; const Way *key = in->parts[0].of();
                if (key->is == WAY_TEXT) { Text t; memcpy(&t, at + in->parts[0].at, sizeof t); json_key_n(o, t.p, t.n); }
                else { char t[24]; int n = snprintf(t, sizeof t, "%llu", (unsigned long long)count_of(key, at + in->parts[0].at)); json_key_n(o, t, (size_t)n); }
                recipe_json(o, in->parts[1].of(), at + in->parts[1].at);
            }
            json_close(o, '}'); break;
        }
        case WAY_BOX: recipe_json(o, w->of(), pointed(of)); break;
        case WAY_MAY: if (pointed(of)) recipe_json(o, w->of(), pointed(of)); else json_word(o, "null"); break;
        case WAY_OPT: if (bool_of(of)) recipe_json(o, w->of(), inside(of, w->v)); else json_word(o, "null"); break;
        case WAY_KEYED: { char hex[65]; hexed(of, hex); json_say_n(o, hex, 64); break; }
        case WAY_MADE: { const void *p = pointed(of); json_open(o, '{'); json_key(o, "of"); if (p) recipe_json(o, w->of(), p); else json_word(o, "null"); json_close(o, '}'); break; }
        case WAY_LATER: json_word(o, "null"); break;
    }
}

void recipe_json_unplaced(JsonOut *o, const Way *w, const void *of) {
    json_open(o, '{');
    for (size_t i = 0; i < w->n; i++) {
        const WayPart *p = &w->parts[i];
        if (!strcmp(p->name, "span")) continue;
        Way one = *w; one.n = 1; one.parts = p;
        if (strcmp(p->name, "high") != 0) { fields(o, &one, of); continue; }
        RParts a; memcpy(&a, inside(of, p->at), sizeof a);
        json_key(o, "high"); json_open(o, '[');
        for (size_t k = 0; k < a.n; k++) recipe_json_unplaced(o, recipe_way_RPart(), &a.p[k]);
        json_close(o, ']');
    }
    json_close(o, '}');
}

// ---- the same
static bool json_same(const Json *a, const Json *b) {
    if (a->kind != b->kind || a->n != b->n) return false;
    if (a->kind == JSON_NUMBER || a->kind == JSON_TEXT) return !a->n || !memcmp(a->text, b->text, a->n);
    if (a->kind == JSON_LIST) for (size_t i = 0; i < a->n; i++) if (!json_same(&a->list[i], &b->list[i])) return false;
    if (a->kind == JSON_OBJECT) for (size_t i = 0; i < a->n; i++) { const Json *x = json_get_n(b, a->pairs[i].key, a->pairs[i].len); if (!x || !json_same(&a->pairs[i].is, x)) return false; }
    return true;
}
bool recipe_same(const Way *w, const void *a, const void *b) {
    switch (w->is) {
        case WAY_F64: return real_of(a) == real_of(b);
        case WAY_F32: return real32_of(a) == real32_of(b);
        case WAY_UINT: case WAY_INT: case WAY_BOOL: return !memcmp(a, b, w->size);
        case WAY_TEXT: { Text x, y; memcpy(&x, a, sizeof x); memcpy(&y, b, sizeof y); return recipe_alike(x, y); }
        case WAY_JSON: case WAY_JSON_MAP: return json_same(a, b);
        case WAY_XF: for (size_t i = 0; i < 12; i++) if (real_of(inside(a, i * 8)) != real_of(inside(b, i * 8))) return false; return true;
        case WAY_STRUCT: case WAY_FIELDS: case WAY_TUPLE: case WAY_SPREAD: case WAY_WRAP:
            for (size_t i = 0; i < w->n; i++) if (!recipe_same(w->parts[i].of(), inside(a, w->parts[i].at), inside(b, w->parts[i].at))) return false;
            return true;
        case WAY_WORDS: return kind_of(w, a) == kind_of(w, b);
        case WAY_ENUM: { uint32_t k = kind_of(w, a); return k == kind_of(w, b) && (!w->parts[k].of || recipe_same(w->parts[k].of(), inside(a, w->parts[k].at), inside(b, w->parts[k].at))); }
        case WAY_LIST: case WAY_MAP: {
            Any x = many(a), y = many(b); const Way *in = w->of();
            if (x.n != y.n) return false;
            for (size_t i = 0; i < x.n; i++) if (!recipe_same(in, x.p + i * in->size, y.p + i * in->size)) return false;
            return true;
        }
        case WAY_ROW: { const Way *in = w->of(); for (size_t i = 0; i < w->n; i++) if (!recipe_same(in, inside(a, i * in->size), inside(b, i * in->size))) return false; return true; }
        case WAY_BOX: return pointed(a) == pointed(b) || recipe_same(w->of(), pointed(a), pointed(b));
        case WAY_MAY: { const void *x = pointed(a), *y = pointed(b); return x && y ? recipe_same(w->of(), x, y) : x == y; }
        case WAY_OPT: return bool_of(a) == bool_of(b) && (!bool_of(a) || recipe_same(w->of(), inside(a, w->v), inside(b, w->v)));
        case WAY_KEYED: return !memcmp(a, b, 32);
        case WAY_MADE: { const void *x = pointed(a), *y = pointed(b); return x == y || (x && y && recipe_same(w->of(), x, y)); }
        case WAY_LATER: return true;
    }
    return false;
}
