// Pieces of a model that are one shape put there many times (the keys of a typewriter, the links of a chain): a few of them are laid out and
// painted, and the others show the pixels of those. Found by their triangles alone, so it is the same whether they are parts of their own or copies in one.
#include "paint/uv.h"
#include "base/sort.h"
#include "paint/alike.h"

static uint32_t top(Ids *up, uint32_t i) { while (AT(*up, i) != i) { up->p[i] = AT(*up, up->p[i]); i = up->p[i]; } return i; }
/// A corner as it is seen from a triangle: along its first side, out of it, and square to both.
typedef struct { V3 at, x, y, z; bool is; } Seen;
static Seen seen_from(const Mesh *m, size_t f) {
    const V3 a = AT(m->at, AT(m->corners, f * 3)), b = AT(m->at, AT(m->corners, f * 3 + 1)), c = AT(m->at, AT(m->corners, f * 3 + 2)), n = cross(sub(b, a), sub(c, a));
    Seen s = {.at = a, .is = len(n) > 0.f && len(sub(b, a)) > 0.f};
    if (!s.is) return s;
    s.x = unit(sub(b, a)); s.z = unit(n); s.y = cross(s.z, s.x);
    return s;
}
static V3 as_seen(const Seen *s, V3 p) { const V3 d = sub(p, s->at); return v3(dot(d, s->x), dot(d, s->y), dot(d, s->z)); }
static V3 corner_at(const Mesh *m, size_t c) { return AT(m->at, AT(m->corners, c)); }
/// Whether two pieces of `n` triangles are one shape, turned and moved: each corner of `b` lies where one of `a` does, seen from triangle `by` of both. Which
/// one of `a` is put in `to`. A flat square is cut along the one or the other way across by the last digit of how it is turned: its corner is then
/// one of the triangle beside, in the same plane.
static bool same_piece(const Mesh *m, const uint32_t *a, const uint32_t *b, size_t n, size_t by, float wide_, uint32_t *to) {
    const Seen p = seen_from(m, a[by]), q = seen_from(m, b[by]);
    if (!p.is || !q.is) return false;
    const float off = wide_ * 1e-3f + 1e-6f;
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < 3; k++) {
        const V3 at = as_seen(&q, corner_at(m, b[i] * (size_t)3 + k));
        uint32_t is = NONE;
        for (size_t t = 0; t < 7 && is == NONE; t++) {
            // Its own corner first, then the others of its triangle's two neighbours in the list.
            const size_t f = !t ? i : t < 4 ? i + 1 : i - 1, c = !t ? k : (t - 1) % 3;
            if (f >= n || (t && !(dot(unit(face_way(m, a[f])), unit(face_way(m, a[i]))) > .9999f))) continue;
            if (len(sub(as_seen(&p, corner_at(m, a[f] * (size_t)3 + c)), at)) <= off) is = (uint32_t)(a[f] * 3 + c);
        }
        if (is == NONE) return false;
        to[i * 3 + k] = is;
    }
    return true;
}

enum { LOOKS = 8 };
/// `large`: its largest triangles, to see it from; `of`: the first of its shape; `open`: how far out and up it lies.
typedef struct { uint32_t from, n, large[LOOKS], of; float area, wide, open; } Lump;
LIST(Lump, Lumps);
size_t paint_alike(Mem *m, const Mesh *mesh, Flags on, Ids slot, Flags wanted, unsigned threads, Ids *like) {
    const size_t faces = faces_of(mesh);
    size_t shared = 0;
    Mem own;
    *like = (Ids){0};
    SIZED(m, *like, faces * 3);
    FILL(*like, NONE);
    mem_open(&own);
    Flags asked = {0};
    SIZED(&own, asked, faces);
    for (size_t f = 0; f < faces; f++) asked.p[f] = AT(on, f) && AT(slot, f) < wanted.n && wanted.p[slot.p[f]];
    const Layer *part = mesh_layer(mesh, "part");
    const uint32_t *of = part && part->by == BY_FACE && part->data.kind == OF_U32 && part->data.u32.n == faces ? part->data.u32.p : NULL;
    // What hangs together: of one part and one material, over every edge.
    const Ids twin = uv_twins(&own, mesh, asked, threads);
    Ids up = {0};
    SIZED(&own, up, faces);
    for (uint32_t f = 0; f < faces; f++) up.p[f] = f;
    for (uint32_t c = 0; c < twin.n; c++) {
        const uint32_t f = c / 3, g = twin.p[c] == NONE ? NONE : twin.p[c] / 3;
        if (g == NONE || !asked.p[f] || !AT(asked, g) || slot.p[f] != AT(slot, g) || (of && of[f] != of[g])) continue;
        uint32_t a = top(&up, f), b = top(&up, g);
        // The first face of a piece stands for it.
        if (a > b) { const uint32_t x = a; a = b; b = x; }
        up.p[b] = a;
    }
    Keyeds by = {0}, spare = {0};
    for (uint32_t f = 0; f < faces; f++) if (asked.p[f]) PUSH(&own, by, ((Keyed){top(&up, f), f}));
    sort_keyed(&own, &by, &spare, 1);
    Ids all = {0};
    Lumps lumps = {0};
    Box3 box = {0};
    mesh_box(mesh, &box);
    const V3 middle = mul(add(box.lo, box.hi), .5f);
    for (size_t i = 0; i < by.n; i++) {
        if (!i || by.p[i].key != by.p[i - 1].key) PUSH(&own, lumps, (Lump){.from = (uint32_t)i});
        PUSH(&own, all, by.p[i].v);
        Lump *l = &AT(lumps, lumps.n - 1);
        const uint32_t f = by.p[i].v;
        const float area = len(face_way(mesh, f));
        // The largest so far, in turn: the last of the list goes.
        uint32_t in = l->n;
        for (size_t k = 0; k < LOOKS && k < l->n; k++) if (len(face_way(mesh, AT(all, l->from + in))) > len(face_way(mesh, AT(all, l->from + l->large[k])))) { const uint32_t x = l->large[k]; l->large[k] = in; in = x; }
        if (l->n < LOOKS) l->large[l->n] = in;
        l->area += area;
        for (size_t k = 0; k < 3; k++) l->wide = mostf(l->wide, len(sub(AT(mesh->at, AT(mesh->corners, f * 3 + k)), AT(mesh->at, AT(mesh->corners, AT(all, l->from) * 3)))));
        const V3 out = sub(AT(mesh->at, AT(mesh->corners, f * 3)), middle);
        l->open = mostf(l->open, len(out) + out.c[2]);
        l->n++;
    }
    Ids to = {0};
    SIZED(&own, to, by.n * 3 + 3);
    // Each against the first of each shape found so far, those of as many faces only.
    Ids first = {0}, next = {0}, last = {0};
    for (uint32_t i = 0; i < lumps.n; i++) {
        const Lump *l = &lumps.p[i];
        PUSH(&own, next, NONE);
        while (last.n <= l->n) { PUSH(&own, last, NONE); PUSH(&own, first, NONE); }
        uint32_t k = first.p[l->n];
        for (; k != NONE; k = AT(next, k)) {
            const Lump *o = &AT(lumps, k);
            if (AT(slot, AT(all, l->from)) != AT(slot, AT(all, o->from)) || fabsf(l->area - o->area) > o->area * 1e-2f || fabsf(l->wide - o->wide) > o->wide * 1e-2f + 1e-6f) continue;
            bool same = false;
            for (size_t t = 0; t < LOOKS && t < l->n && !same; t++) same = same_piece(mesh, &all.p[o->from], &all.p[l->from], l->n, o->large[t], o->wide, to.p);
            if (same) break;
        }
        lumps.p[i].of = k == NONE ? i : k;
        if (k != NONE) continue;
        if (last.p[l->n] == NONE) first.p[l->n] = i; else AT(next, last.p[l->n]) = i;
        last.p[l->n] = i;
    }
    // Of each shape those are painted that lie the most open, for the dirt of the one at the bottom would be on all: one of every four, four at the most.
    Ids chain = {0}, group = {0};
    SIZED(&own, chain, lumps.n);
    FILL(chain, NONE);
    for (uint32_t i = (uint32_t)lumps.n; i--;) { const uint32_t o = lumps.p[i].of; if (o != i) { chain.p[i] = AT(chain, o); chain.p[o] = i; } }
    for (uint32_t i = 0; i < lumps.n; i++) {
        if (lumps.p[i].of != i || chain.p[i] == NONE) continue;
        group.n = 0;
        for (uint32_t k = i; k != NONE; k = AT(chain, k)) PUSH(&own, group, k);
        const size_t shown = group.n / 4 > 4 ? 4 : group.n / 4 ? group.n / 4 : 1;
        for (size_t a = 0; a < shown; a++) {
            size_t best = a;
            for (size_t k = a + 1; k < group.n; k++) if (AT(lumps, group.p[k]).open > AT(lumps, group.p[best]).open) best = k;
            const uint32_t x = group.p[a];
            group.p[a] = AT(group, best);
            group.p[best] = x;
        }
        for (size_t k = shown; k < group.n; k++) {
            const Lump *l = &AT(lumps, group.p[k]), *o = &AT(lumps, AT(group, k % shown));
            bool same = false;
            for (size_t t = 0; t < LOOKS && t < l->n && !same; t++) same = same_piece(mesh, &all.p[o->from], &all.p[l->from], l->n, o->large[t], o->wide, to.p);
            if (!same) continue;                            // like the first, and by a hair not like this one: it keeps its own
            for (size_t f = 0; f < l->n; f++) for (size_t c = 0; c < 3; c++) AT(*like, AT(all, l->from + f) * (size_t)3 + c) = to.p[f * 3 + c];
            shared++;
        }
    }
    mem_close(&own);
    return shared;
}
