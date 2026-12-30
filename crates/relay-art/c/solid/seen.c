// What several files of this part need: words for what went wrong, numbers seen before, a mesh's normals and its parts put together.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "solid/in.h"

const char SOLID_LEFT[] = "nobody waits for it any more";

Why solid_why(Mem *mem, const char *how, ...) {
    va_list a;
    char *to = NULL;
    size_t cap = 0;
    va_start(a, how);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) return "something is wrong that cannot be written down";
    to = mem_grow(mem, to, &cap, (size_t)n + 1, 1);
    va_start(a, how);
    vsnprintf(to, (size_t)n + 1, how, a);
    va_end(a);
    return to;
}

/// The shortest digits that read back as the same number, found by trying: 17 always do, 9 for a float.
static const char *real_as(Mem *mem, double x, bool small) {
    if (x != x) return "NaN";
    if (isinf(x)) return x < 0. ? "-inf" : "inf";
    if (x == 0.) return signbit(x) ? "-0" : "0";
    char e[40];
    int digits = 1, most_ = small ? 9 : 17;
    for (; digits < most_; digits++) { snprintf(e, sizeof e, "%.*e", digits - 1, x); if (small ? (double)strtof(e, NULL) == x : strtod(e, NULL) == x) break; }
    snprintf(e, sizeof e, "%.*e", digits - 1, x);
    int power = (int)strtol(strchr(e, 'e') + 1, NULL, 10);
    char only[20];
    int n = 0;
    for (const char *c = e; *c != 'e'; c++) if (*c >= '0' && *c <= '9' && n < 19) only[n++] = *c;
    only[n] = 0;
    char to[400];
    size_t at = 0;
    if (x < 0.) SPOT(to, at++) = '-';
    if (power < 0) { SPOT(to, at++) = '0'; SPOT(to, at++) = '.'; }
    for (int z = -1; z > power; z--) SPOT(to, at++) = '0';
    for (int k = 0; k < n; k++) { if (k && k == power + 1) SPOT(to, at++) = '.'; SPOT(to, at++) = only[k]; }
    for (int z = n; z <= power; z++) SPOT(to, at++) = '0';
    SPOT(to, at) = 0;
    return solid_why(mem, "%s", to);
}
const char *solid_real(Mem *mem, double x) { return real_as(mem, x, false); }
const char *solid_real32(Mem *mem, float x) { return real_as(mem, (double)x, true); }

// ---- seen before
static size_t spot_of(uint64_t key, size_t cap) { return (size_t)stirred(key + 0x9E3779B97F4A7C15u) & (cap - 1); }
void seen_open(Seen *s, Mem *mem, size_t about) {
    *s = (Seen){.mem = mem, .cap = 16};
    while (s->cap / 2 < about) s->cap *= 2;
    size_t a = 0, b = 0;
    s->key = mem_grow(mem, NULL, &a, s->cap, sizeof *s->key);
    s->at = mem_grow(mem, NULL, &b, s->cap, sizeof *s->at);
    memset(s->at, 0xff, s->cap * sizeof *s->at);
}
/// Where a key is or would go. A free place has UINT32_MAX in `at`, so no key may be given that.
static size_t find(const Seen *s, uint64_t key) {
    size_t i = spot_of(key, s->cap);
    while (s->at[i] != UINT32_MAX && s->key[i] != key) i = (i + 1) & (s->cap - 1);
    return i;
}
uint32_t *solid_seen(Seen *s, uint64_t key) {
    size_t i = find(s, key);
    if (s->at[i] != UINT32_MAX) return &s->at[i];
    if (s->n + 1 > s->cap / 2) {
        Seen was = *s;
        seen_open(s, was.mem, was.cap);
        s->n = was.n;
        for (size_t k = 0; k < was.cap; k++) if (was.at[k] != UINT32_MAX) { size_t j = find(s, was.key[k]); s->key[j] = was.key[k]; s->at[j] = was.at[k]; }
        i = find(s, key);
    }
    s->n++;
    s->key[i] = key;
    return &s->at[i];
}
uint32_t solid_found(const Seen *s, uint64_t key) { return s->at[find(s, key)]; }

void words_open(Words *w, Mem *mem, size_t wide, size_t about) {
    *w = (Words){.mem = mem, .wide = wide};
    size_t cap = 16;
    while (cap / 2 < about) cap *= 2;
    SIZED(mem, w->slot, cap);
    FILL(w->slot, UINT32_MAX);
}
static size_t find_words(const Words *w, const uint32_t *key) {
    uint64_t h = 0;
    for (size_t k = 0; k < w->wide; k++) h = stirred((h ^ key[k]) + 0x9E3779B97F4A7C15u);
    size_t mask = w->slot.n - 1, i = (size_t)h & mask;
    while (w->slot.p[i] != UINT32_MAX && memcmp(w->words.p + w->slot.p[i] * w->wide, key, w->wide * sizeof *key)) i = (i + 1) & mask;
    return i;
}
uint32_t words_place(Words *w, const uint32_t *key) {
    size_t i = find_words(w, key);
    if (AT(w->slot, i) != UINT32_MAX) return AT(w->slot, i);
    if (w->n + 1 > w->slot.n / 2) {
        size_t cap = w->slot.n * 2;
        w->slot = (Ids){0};
        SIZED(w->mem, w->slot, cap);
        FILL(w->slot, UINT32_MAX);
        for (size_t k = 0; k < w->n; k++) { size_t j = find_words(w, w->words.p + k * w->wide); AT(w->slot, j) = (uint32_t)k; }
        i = find_words(w, key);
    }
    AT(w->slot, i) = (uint32_t)w->n;
    for (size_t k = 0; k < w->wide; k++) PUSH(w->mem, w->words, key[k]);
    return (uint32_t)w->n++;
}

// ---- meshes
void solid_layers(Mesh *m, bool (*stays)(const char *name)) {
    size_t n = 0;
    for (size_t l = 0; l < m->layers.n; l++) if (stays(AT(m->layers, l).name)) AT(m->layers, n++) = AT(m->layers, l);
    m->layers.n = n;
}

V3s solid_normals(Mem *mem, const Mesh *m) {
    V3s n = {0};
    SIZED(mem, n, m->at.n);
    FILL(n, v3(0.f, 0.f, 0.f));
    for (size_t f = 0; f < faces_of(m); f++) {
        V3 d = face_way(m, f);
        for (size_t c = AT(m->from, f); c < AT(m->from, f + 1); c++) { V3 *at = &AT(n, AT(m->corners, c)); *at = add(*at, d); }
    }
    for (size_t v = 0; v < n.n; v++) n.p[v] = unit(n.p[v]);
    return n;
}

Mesh solid_joined(Mem *mem, const Mesh *const *of, size_t n) {
    Mesh out = {0};
    for (size_t k = 0; k < n; k++) mesh_add(mem, &out, of[k]);
    return out;
}

Bvh solid_tree(Mem *mem, const Mesh *m, unsigned threads) {
    Mem own;
    mem_open(&own);
    Tri3s t = mesh_tri3s(&own, m->at, m->corners);
    Bvh b = bvh_new(mem, t, threads);
    mem_close(&own);
    return b;
}

static bool carried(const char *n) { return !strcmp(n, "uv") || !strcmp(n, "wear") || !strcmp(n, "inner") || !strcmp(n, "strip") || !strncmp(n, MARK, sizeof MARK - 1) || !strncmp(n, "face:", 5); }
Mesh solid_plain(Mem *mem, const Mesh *m, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mesh welded = mesh_weld(&own, m, 1e-6f, threads), t = mesh_triangulate(mem, &welded);
    size_t n = faces_of(&t);
    if (!v2s(&t, "uv")) { V2s z = {0}; SIZED(&own, z, n * 3); memset(z.p, 0, z.n * sizeof *z.p); set_v2(mem, &t, "uv", BY_CORNER, z); }
    if (!f32s(&t, "wear")) set_f32(mem, &t, "wear", BY_FACE, zeroes(&own, n));
    if (!f32s(&t, "inner")) set_f32(mem, &t, "inner", BY_FACE, zeroes(&own, n));
    solid_layers(&t, carried);
    mem_close(&own);
    return t;
}
