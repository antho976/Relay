// The file is a tree (groom/abc.c says how): each place in it is outside input, so none is gone to before it is known to lie in the file.
#include "hairs/hairs.h"

#define DATA_BIT (1ull << 63)
typedef struct { const uint8_t *p; size_t n; bool bad; } Tree;
typedef struct { const uint8_t *p; size_t n; } Part;
static uint64_t word(const Tree *t, size_t at) { uint64_t x; copy(&x, t->p + at, 8); return x; }
/// The `i`-th of what a group holds, `at` its place.
static uint64_t in(Tree *t, uint64_t at, size_t i) {
    if (t->bad || at & DATA_BIT || at < 16 || at > t->n - 8) { t->bad = true; return 0; }
    const uint64_t many = word(t, at);
    if (many > (t->n - 8 - at) / 8 || i >= many) { t->bad = true; return 0; }
    return word(t, at + 8 + i * 8);
}
/// The numbers of a property, `each` bytes of them together: its first sample, behind the digest.
static Part numbers(Tree *t, uint64_t property, size_t each) {
    const uint64_t of = in(t, property, 0), at = of & ~DATA_BIT;
    if (t->bad || !(of & DATA_BIT) || at < 16 || at > t->n - 8) { t->bad = true; return (Part){0}; }
    const uint64_t n = word(t, at);
    if (n < 16 || n > t->n - 8 - at || (n - 16) % each) { t->bad = true; return (Part){0}; }
    return (Part){t->p + at + 24, (n - 16) / each};
}
bool hairs_read(Mem *m, const uint8_t *p, size_t n, HairsLines *out, const char **why) {
    Tree t = {p, n, false};
    *out = (HairsLines){0};
    *why = "it is no file of hairs as this tool writes them";
    if (n < 32 || memcmp(p, "Ogawa", 5)) return false;
    const uint64_t top = in(&t, word(&t, 8), 2), hair = in(&t, top, 1), own = in(&t, hair, 0), shape = in(&t, own, 0), more = in(&t, shape, 5);
    const Part at = numbers(&t, in(&t, shape, 1), 12), counts = numbers(&t, in(&t, shape, 2), 4), wide_ = numbers(&t, in(&t, shape, 4), 4);
    const Part group = numbers(&t, in(&t, more, 0), 4), color = numbers(&t, in(&t, more, 1), 12), guide = numbers(&t, in(&t, more, 2), 4);
    if (t.bad || wide_.n != at.n || color.n != at.n || group.n != counts.n || guide.n != counts.n) return false;
    size_t from = 0;
    Ids first = {0};
    for (size_t i = 0; i < counts.n; i++) {
        uint32_t many, of, guides;
        copy(&many, counts.p + i * 4, 4);
        copy(&of, group.p + i * 4, 4);
        copy(&guides, guide.p + i * 4, 4);
        if (many < 2 || many > 1000 || many > at.n - from || of >= 1000) return false;
        if (!guides) { PUSH(m, out->counts, many); PUSH(m, out->group, of); PUSH(m, first, (uint32_t)from); }
        from += many;
        if (from > UINT32_MAX) return false;
    }
    if (from != at.n) return false;
    size_t all = 0;
    for (size_t i = 0; i < out->counts.n; i++) all += out->counts.p[i];
    SIZED(m, out->at, all);
    SIZED(m, out->color, all);
    SIZED(m, out->wide, all);
    size_t to = 0;
    for (size_t i = 0; i < out->counts.n; i++) {
        const size_t k = first.p[i], many = out->counts.p[i];
        copy(SPAN(out->at, to, many), at.p + k * 12, many * 12);
        copy(SPAN(out->color, to, many), color.p + k * 12, many * 12);
        copy(SPAN(out->wide, to, many), wide_.p + k * 4, many * 4);
        to += many;
    }
    for (size_t i = 0; i < all; i++) {
        V3 *q = &out->at.p[i], *c = &out->color.p[i];
        float *w = &out->wide.p[i];
        bool is = *w >= 0.f && *w < 100.f;
        for (int k = 0; k < 3; k++) is &= fabsf(q->c[k]) < 1e6f && c->c[k] >= 0.f && c->c[k] < 1e4f;
        if (!is) { *why = "a point of its hairs is no number, or nowhere near"; return false; }
        // An engine's centimetres and axes.
        *q = v3(q->c[0] / 100.f, -q->c[1] / 100.f, q->c[2] / 100.f);
        *w /= 100.f;
    }
    return true;
}
