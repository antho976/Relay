// A description read back from what `{:?}` prints of it, over the same tables as the walks of way.c.
#include <stdlib.h>
#include "recipe/recipe.h"

typedef struct { Mem *m; const char *p; unsigned deep; } Read;       // the text ends with a zero
static bool eat(Read *r, const char *word) { size_t n = strlen(word); if (strncmp(r->p, word, n) != 0) return false; r->p += n; return true; }
static size_t word_long(const char *p) { size_t n = 0; while ((p[n] >= '0' && p[n] <= '9') || (p[n] >= 'A' && p[n] <= 'Z') || (p[n] >= 'a' && p[n] <= 'z') || p[n] == '_') n++; return n; }
static size_t name_long(const char *name) { size_t n = strlen(name); return n && name[n - 1] == '_' ? n - 1 : n; }
static void *room(Read *r, size_t n, size_t size) { size_t cap = 0; return mem_grow(r->m, NULL, &cap, n ? n : 1, size ? size : 1); }
static char *part(void *of, size_t at) { return (char *)of + at; }

static bool a_text(Read *r, Text *out) {
    Bytes b = {0};
    if (!eat(r, "\"")) return false;
    while (*r->p && *r->p != '"') {
        char c = *r->p++;
        if (c == '\\') {
            char e = *r->p; uint32_t u = 0;
            if (!e) return false;
            r->p++;
            if (e == 'u') {
                if (!eat(r, "{")) return false;
                for (int i = 0; i < 6 && *r->p != '}'; i++) { char d = *r->p++; if (d >= '0' && d <= '9') u = u * 16 + (uint32_t)(d - '0'); else if (d >= 'a' && d <= 'f') u = u * 16 + (uint32_t)(d - 'a') + 10; else return false; }
                if (!eat(r, "}")) return false;
            } else u = e == 'n' ? '\n' : e == 'r' ? '\r' : e == 't' ? '\t' : e == '0' ? 0 : (uint8_t)e;
            char t[4]; size_t n = 0;
            if (u < 0x80) t[n++] = (char)u;
            else {
                int more = u < 0x800 ? 1 : u < 0x10000 ? 2 : 3;
                t[n++] = (char)((more == 1 ? 0xC0u : more == 2 ? 0xE0u : 0xF0u) | u >> (6 * more));
                while (more-- > 0) t[n++] = (char)(0x80u | (u >> (6 * more) & 0x3Fu));
            }
            bytes_put(r->m, &b, t, n);
        } else bytes_put(r->m, &b, &c, 1);
    }
    *out = (Text){b.n ? (const char *)b.p : "", b.n};
    return eat(r, "\"");
}
static bool a_real(Read *r, double *x, float *half) {
    if (*r->p == ' ' || *r->p == '+') return false;
    char *end; *x = strtod(r->p, &end);
    if (end == r->p) return false;
    if (half) *half = strtof(r->p, &end);
    r->p = end;
    return true;
}
static bool a_way(Read *r, const Way *w, void *out);
static bool parts(Read *r, const Way *w, void *out, bool named) {
    for (size_t i = 0; i < w->n; i++) {
        // What came later, and says nothing where it is empty, is not in what was written before.
        if (i && named && w->parts[i].how == ANY && !strncmp(r->p, " }", 2)) return true;
        if (named && w->parts[i].how == NEWER) {                // What was left out as it was written: there is nothing in it.
            size_t n = name_long(w->parts[i].name), after = i ? 2 : 0;
            if ((i && strncmp(r->p, ", ", 2) != 0) || strncmp(r->p + after, w->parts[i].name, n) != 0 || strncmp(r->p + after + n, ": ", 2) != 0) { memset(part(out, w->parts[i].at), 0, w->parts[i].of()->size); continue; }
        }
        if (i && !eat(r, ", ")) return false;
        if (named) { size_t n = name_long(w->parts[i].name); if (strncmp(r->p, w->parts[i].name, n) != 0) return false; r->p += n; if (!eat(r, ": ")) return false; }
        if (!a_way(r, w->parts[i].of(), part(out, w->parts[i].at))) return false;
    }
    return true;
}
static bool row(Read *r, const Way *in, size_t n, void *out) {
    if (!eat(r, "[")) return false;
    for (size_t i = 0; i < n; i++) if ((i && !eat(r, ", ")) || !a_way(r, in, part(out, i * in->size))) return false;
    return eat(r, "]");
}
static bool a_list(Read *r, const Way *w, void *out) {
    struct { char *p; size_t n, cap; } l = {0}; const Way *in = w->of(); bool map = w->is == WAY_MAP; const char *end = map ? "}" : "]";
    if (!eat(r, map ? "{" : "[")) return false;
    while (!eat(r, end)) {
        if (l.n && !eat(r, ", ")) return false;
        if (l.n == l.cap) l.p = mem_grow(r->m, l.p, &l.cap, l.n + 1, in->size);
        char *at = l.p + l.n * in->size;
        if (map ? !a_way(r, in->parts[0].of(), at + in->parts[0].at) || !eat(r, ": ") || !a_way(r, in->parts[1].of(), at + in->parts[1].at) : !a_way(r, in, at)) return false;
        l.n++;
    }
    memcpy(out, &l, sizeof l);
    return true;
}
static bool an_enum(Read *r, const Way *w, void *out) {
    size_t n = word_long(r->p); uint32_t i = 0;
    while (i < w->n && !(strlen(w->parts[i].name) == n && !memcmp(w->parts[i].name, r->p, n))) i++;
    if (i == w->n) return false;
    r->p += n;
    memcpy(out, &i, sizeof i);
    if (w->is == WAY_WORDS || !w->parts[i].of) return true;
    const Way *in = w->parts[i].of(); char *at = part(out, w->parts[i].at);
    if (in->is == WAY_FIELDS) return eat(r, " ") && a_way(r, in, at);
    if (in->is == WAY_SPREAD) return a_way(r, in, at);
    return eat(r, "(") && a_way(r, in, at) && eat(r, ")");
}
static bool one(Read *r, const Way *w, void *out) {
    double x; float half;
    switch (w->is) {
        case WAY_F64: if (!a_real(r, &x, NULL)) return false; memcpy(out, &x, sizeof x); return true;
        case WAY_F32: if (!a_real(r, &x, &half)) return false; memcpy(out, &half, sizeof half); return true;
        case WAY_UINT: case WAY_INT: {
            char *end; uint64_t u;
            if (*r->p != '-' && !(*r->p >= '0' && *r->p <= '9')) return false;
            if (*r->p == '-') { int64_t i = strtoll(r->p, &end, 10); u = (uint64_t)i; } else u = strtoull(r->p, &end, 10);
            r->p = end; memcpy(out, &u, w->size); return true;
        }
        case WAY_BOOL: { bool yes = eat(r, "true"); if (!yes && !eat(r, "false")) return false; memcpy(out, &yes, sizeof yes); return true; }
        case WAY_TEXT: { Text t; if (!a_text(r, &t)) return false; memcpy(out, &t, sizeof t); return true; }
        case WAY_XF: {
            Xf m;
            if (!eat(r, "Xf([")) return false;
            for (int i = 0; i < 3; i++) if ((i && !eat(r, ", ")) || !row(r, recipe_way_double(), 4, m.m[i])) return false;
            memcpy(out, &m, sizeof m);
            return eat(r, "])");
        }
        case WAY_STRUCT: return eat(r, w->name) && (!w->n || (eat(r, " { ") && parts(r, w, out, true) && eat(r, " }")));
        case WAY_FIELDS: return eat(r, "{ ") && parts(r, w, out, true) && eat(r, " }");
        case WAY_TUPLE: case WAY_SPREAD: case WAY_WRAP: return eat(r, w->name) && eat(r, "(") && parts(r, w, out, false) && eat(r, ")");
        case WAY_WORDS: case WAY_ENUM: return an_enum(r, w, out);
        case WAY_LIST: case WAY_MAP: return a_list(r, w, out);
        case WAY_ROW: return row(r, w->of(), w->n, out);
        case WAY_BOX: case WAY_MAY: {
            bool may = w->is == WAY_MAY; const Way *in = w->of(); void *p = NULL;
            if (may && eat(r, "None")) { memcpy(out, &p, sizeof p); return true; }
            if (may && !eat(r, "Some(")) return false;
            p = room(r, 1, in->size);
            memcpy(out, &p, sizeof p);
            return a_way(r, in, p) && (!may || eat(r, ")"));
        }
        case WAY_OPT: {
            bool is = !eat(r, "None");
            memcpy(out, &is, sizeof is);
            return !is || (eat(r, "Some(") && a_way(r, w->of(), part(out, w->v)) && eat(r, ")"));
        }
        case WAY_JSON_MAP: { Json none = {.kind = JSON_OBJECT}; memcpy(out, &none, sizeof none); return eat(r, "{}"); }      // one that says nothing
        case WAY_JSON: case WAY_LATER: case WAY_KEYED: case WAY_MADE: return false;
    }
    return false;
}
/// Two thousand within each other, which no description is.
static bool a_way(Read *r, const Way *w, void *out) { if (r->deep > 2000) return false; r->deep++; bool good = one(r, w, out); r->deep--; return good; }
bool recipe_read(Mem *m, const Way *w, Text from, void *out) {
    Read r = {.m = m}; char *t = room(&r, from.n + 1, 1);
    copy(t, from.p, from.n);
    r.p = t;
    memset(out, 0, w->size);
    return a_way(&r, w, out) && r.p == t + from.n;
}
