// A body as small cubes: its skin, and all that lies within. Two pieces of one skin that face each other over a gap, fingers side by side or lips,
// are not joined there, though their cubes touch. What floats free is tied to what is nearest to it.
#include <float.h>
#include <stdlib.h>
#include "bones/in.h"
#include "mesh/winding.h"
#include "rig/spots.h"

enum { ROUGH = 72, FINEST = 340, MANY = 220000, GRID = 12000000, SAMPLES = 60000000, SHELL_MIXED = 0xfffffffe };    // cubes along its longest side, at first and at most; solid ones, about; all; places looked at in all
const float bones_STEP[27] = {1.7320508f, 1.4142135f, 1.7320508f, 1.4142135f, 1.f, 1.4142135f, 1.7320508f, 1.4142135f, 1.7320508f, 1.4142135f, 1.f, 1.4142135f, 1.f, 0.f, 1.f, 1.4142135f, 1.f, 1.4142135f,
    1.7320508f, 1.4142135f, 1.7320508f, 1.4142135f, 1.f, 1.4142135f, 1.7320508f, 1.4142135f, 1.7320508f};

static size_t cube(const BonesSolid *s, const int32_t p[3]) { return ((size_t)p[2] * (size_t)s->n[1] + (size_t)p[1]) * (size_t)s->n[0] + (size_t)p[0]; }
static void where_of(const BonesSolid *s, size_t w, int32_t p[3]) { p[0] = (int32_t)(w % (size_t)s->n[0]); p[1] = (int32_t)(w / (size_t)s->n[0] % (size_t)s->n[1]); p[2] = (int32_t)(w / (size_t)s->n[0] / (size_t)s->n[1]); }
static V3 middle(const BonesSolid *s, size_t w) { int32_t p[3]; where_of(s, w, p); return add(s->lo, mul(v3((float)p[0] + 0.5f, (float)p[1] + 0.5f, (float)p[2] + 0.5f), s->cell)); }
static void cell_of(const BonesSolid *s, V3 p, int32_t q[3]) { for (int k = 0; k < 3; k++) q[k] = (int32_t)withinf((p.c[k] - s->lo.c[k]) / s->cell, 0.f, (float)(s->n[k] - 1)); }
uint32_t bones_next(const BonesSolid *s, uint32_t v, int k) {
    int32_t w[3];
    // (Where there is a link there is a cube: no need to ask whether that is still within the box.)
    if (!(AT(s->link, v) >> k & 1)) return NOWHERE;
    bones_way(k, w);
    return AT(s->of, (size_t)((int64_t)s->where.p[v] + ((int64_t)w[2] * s->n[1] + w[1]) * s->n[0] + w[0]));
}
uint32_t bones_cube(const BonesSolid *s, V3 p) {
    int32_t q[3]; uint32_t best = NOWHERE; float near = FAR_OFF;
    cell_of(s, p, q);
    if (AT(s->of, cube(s, q)) != NOWHERE) return AT(s->of, cube(s, q));
    for (int32_t r = 1; r <= 6 && best == NOWHERE; r++) for (int32_t z = q[2] - r; z <= q[2] + r; z++) for (int32_t y = q[1] - r; y <= q[1] + r; y++) for (int32_t x = q[0] - r; x <= q[0] + r; x++) {
        if (x < 0 || y < 0 || z < 0 || x >= s->n[0] || y >= s->n[1] || z >= s->n[2]) continue;
        const uint32_t v = AT(s->of, cube(s, (const int32_t[3]){x, y, z}));
        const float d = v == NOWHERE ? FAR_OFF : len(sub(AT(s->at, v), p));
        if (d < near) { near = d; best = v; }
    }
    return best;
}

// ---- nearest first
void bones_due(Mem *m, BonesDues *h, BonesDue x) {
    PUSH(m, *h, x);
    size_t i = h->n - 1;
    while (i && h->p[(i - 1) / 2].far > x.far) { h->p[i] = h->p[(i - 1) / 2]; i = (i - 1) / 2; }
    h->p[i] = x;
}
BonesDue bones_soonest(BonesDues *h) {
    const BonesDue o = AT(*h, 0), x = h->p[--h->n];
    size_t i = 0;
    for (;;) {
        size_t c = 2 * i + 1;
        if (c >= h->n) break;
        if (c + 1 < h->n && h->p[c + 1].far < h->p[c].far) c++;
        if (!(h->p[c].far < x.far)) break;
        h->p[i] = h->p[c];
        i = c;
    }
    if (h->n) h->p[i] = x;
    return o;
}
Floats bones_far(Mem *m, const BonesSolid *s, Ids from) {
    Floats o = {0}; BonesDues due = {0};
    SIZED(m, o, s->at.n); FILL(o, FAR_OFF);
    for (size_t i = 0; i < from.n; i++) { AT(o, from.p[i]) = 0.f; bones_due(m, &due, (BonesDue){0.f, from.p[i]}); }
    while (due.n) {
        const BonesDue x = bones_soonest(&due);
        if (x.far > AT(o, x.v)) continue;
        for (int k = 0; k < 27; k++) {
            const uint32_t to = k == 13 ? NOWHERE : bones_next(s, x.v, k);
            if (to == NOWHERE || !(x.far + bones_STEP[k] < AT(o, to))) continue;
            o.p[to] = x.far + bones_STEP[k];
            bones_due(m, &due, (BonesDue){o.p[to], to});
        }
    }
    return o;
}

// ---- shells
static uint32_t top_of(Ids *top, uint32_t v) { while (AT(*top, v) != v) { top->p[v] = AT(*top, top->p[v]); v = top->p[v]; } return v; }
Ids bones_shells(Mem *m, const Mesh *mesh, size_t *many) {
    SpotTable t = spots_new(m, mesh->at.n + 1); Ids spot = {0}, top = {0}, named = {0}, o = {0};
    SIZED(m, spot, mesh->at.n);
    for (size_t v = 0; v < spot.n; v++) spot.p[v] = spots_of(m, &t, mesh->at.p[v]);
    SIZED(m, top, t.at.n);
    for (size_t v = 0; v < top.n; v++) top.p[v] = (uint32_t)v;
    for (size_t f = 0; f < faces_of(mesh); f++) for (uint32_t c = AT(mesh->from, f) + 1; c < AT(mesh->from, f + 1); c++) {
        const uint32_t a = top_of(&top, AT(spot, AT(mesh->corners, c - 1))), b = top_of(&top, AT(spot, AT(mesh->corners, c)));
        if (a != b) top.p[a > b ? a : b] = a > b ? b : a;
    }
    SIZED(m, named, top.n); FILL(named, NOWHERE);
    *many = 0;
    for (size_t v = 0; v < spot.n; v++) { const uint32_t r = top_of(&top, spot.p[v]); if (AT(named, r) == NOWHERE) named.p[r] = (uint32_t)(*many)++; PUSH(m, o, named.p[r]); }
    return o;
}

// ---- cubes
typedef struct { V3s way, mid; Floats size, out; } Skin;       // which way the skin in a cube looks, how much of it there is, its middle, and how far along its way it lies
/// A triangle in rows, from its shortest side to the corner across; so many places in a row.
typedef struct { V3 a, d, e; float step; size_t rows; } Lines;
static Lines lines_of(const V3 p[3], float step) {
    int first = 0; float least_ = FLT_MAX;
    for (int k = 0; k < 3; k++) { const float l = len(sub(p[(k + 1) % 3], p[k])); if (l < least_) { least_ = l; first = k; } }
    return (Lines){p[first], p[(first + 1) % 3], p[(first + 2) % 3], step, (size_t)ceilf(least_ / step)};
}
static V3 row_of(const Lines *l, size_t r, size_t *n) { const V3 from = l->rows ? lerp(l->a, l->d, (float)r / (float)l->rows) : l->a; *n = (size_t)ceilf(len(sub(l->e, from)) / l->step); return from; }
static int by_cube(const void *a, const void *b) { const BonesOf *x = a, *y = b; return x->cube != y->cube ? (x->cube < y->cube ? -1 : 1) : x->shell < y->shell ? -1 : x->shell > y->shell; }
BonesOfs bones_of_shells(Mem *m, const BonesSolid *s, const Mesh *t, Ids shell) {
    BonesOfs o = {0}; size_t k = 0;
    for (size_t i = 0; i + 2 < t->corners.n; i += 3) {
        const uint32_t of = AT(shell, t->corners.p[i]); const V3 p[3] = {AT(t->at, t->corners.p[i]), AT(t->at, t->corners.p[i + 1]), AT(t->at, t->corners.p[i + 2])}; const Lines l = lines_of(p, s->cell * 0.7f); BonesOf last = {NOWHERE, 0};
        for (size_t r = 0; r <= l.rows; r++) {
            size_t n; const V3 from = row_of(&l, r, &n);
            for (size_t j = 0; j <= n; j++) {
                int32_t q[3]; cell_of(s, n ? lerp(from, l.e, (float)j / (float)n) : from, q);
                const uint32_t v = AT(s->of, cube(s, q));
                if (v != NOWHERE && v != last.cube) { last = (BonesOf){v, of}; PUSH(m, o, last); }
            }
        }
    }
    if (o.n) qsort(o.p, o.n, sizeof *o.p, by_cube);
    for (size_t i = 0; i < o.n; i++) if (!i || by_cube(&o.p[i], &o.p[i - 1])) o.p[k++] = o.p[i];
    o.n = k;
    return o;
}
/// The faces, row by row, into the cubes they pass; `shell` of a cube is the one there, or SHELL_MIXED.
static bool skinned(Mem *m, const Mesh *t, Ids shell, BonesSolid *s, Skin *skin, Ids *held) {
    size_t looks = 0;
    for (size_t i = 0; i + 2 < t->corners.n; i += 3) {
        V3 p[3];
        for (int k = 0; k < 3; k++) p[k] = AT(t->at, t->corners.p[i + (size_t)k]);
        const V3 way = cross(sub(p[1], p[0]), sub(p[2], p[0])); const uint32_t of = AT(shell, t->corners.p[i]); const Lines l = lines_of(p, s->cell * 0.5f); const float share_ = 1.f / (float)(l.rows + 1);
        for (size_t r = 0; r <= l.rows; r++) {
            size_t n; const V3 from = row_of(&l, r, &n);
            if ((looks += n + 1) > SAMPLES) return false;
            for (size_t k = 0; k <= n; k++) {
                const V3 at = n ? lerp(from, l.e, (float)k / (float)n) : from;
                int32_t q[3]; cell_of(s, at, q);
                const size_t w = cube(s, q); const float by = share_ / (float)(n + 1);
                if (AT(s->of, w) == NOWHERE) { s->of.p[w] = (uint32_t)s->where.n; PUSH(m, s->where, (uint32_t)w); PUSH(m, skin->way, v3(0.f, 0.f, 0.f)); PUSH(m, skin->size, 0.f); PUSH(m, skin->mid, v3(0.f, 0.f, 0.f)); PUSH(m, skin->out, 0.f); PUSH(m, *held, of); }
                const uint32_t v = s->of.p[w];
                skin->way.p[v] = add(AT(skin->way, v), mul(way, by)); skin->size.p[v] += len(way) * by;
                const V3 z = middle(s, w); skin->mid.p[v] = add(AT(skin->mid, v), mul(sub(at, z), len(way) * by)); skin->out.p[v] += dot(way, sub(at, z)) * by;
                if (AT(*held, v) != of) held->p[v] = SHELL_MIXED;
            }
        }
    }
    return true;
}
typedef struct { const BonesSolid *s; const Winding *w; Ids doubt; Flags in; } Asking;
static void asked(void *of, size_t from, size_t to) { Asking *a = of; for (size_t i = from; i < to; i++) a->in.p[i] = winding_inside(a->w, middle(a->s, AT(a->doubt, i))); }
/// What is not skin and cannot be reached from without is within. Of a skin with holes it is asked how often it goes round each place.
static void filled(Mem *m, const Mesh *mesh, BonesSolid *s, unsigned threads) {
    static const int SIDES[6] = {4, 10, 12, 14, 16, 22};
    Ids due = {0}; Flags out = {0}; Asking a = {.s = s};
    SIZED(m, out, s->of.n); FILL(out, 0);
    out.p[0] = 1; PUSH(m, due, 0);
    while (due.n) {
        const size_t w = due.p[--due.n]; int32_t p[3];
        where_of(s, w, p);
        for (int i = 0; i < 6; i++) {
            int32_t q[3]; bool in = true; bones_way(SIDES[i], q);
            for (int k = 0; k < 3; k++) { q[k] += p[k]; in &= q[k] >= 0 && q[k] < s->n[k]; }
            if (!in) continue;
            const size_t to = cube(s, q);
            if (AT(out, to) || s->of.p[to] != NOWHERE) continue;
            out.p[to] = 1; PUSH(m, due, (uint32_t)to);
        }
    }
    for (size_t w = 0; w < out.n; w++) if (!out.p[w] && s->of.p[w] == NOWHERE) { s->of.p[w] = (uint32_t)s->where.n; PUSH(m, s->where, (uint32_t)w); }
    const EdgeMap e = edges_of(m, mesh, threads); size_t open = 0;
    for (size_t i = 0; i < e.ends.n; i++) open += edge_kind(&e, mesh, i) == EDGE_OPEN;
    // A plain sheet has no inside: only where little of it is open.
    if (!open || (float)open > 0.2f * (float)e.ends.n) return;
    const Winding w = winding_of(m, mesh, threads);
    for (size_t i = 0; i < out.n; i++) if (out.p[i] && s->of.p[i] == NOWHERE) PUSH(m, a.doubt, (uint32_t)i);
    a.w = &w;
    SIZED(m, a.in, a.doubt.n);
    share(a.doubt.n, 2048, threads, asked, &a);
    for (size_t i = 0; i < a.doubt.n; i++) if (a.in.p[i]) { s->of.p[a.doubt.p[i]] = (uint32_t)s->where.n; PUSH(m, s->where, a.doubt.p[i]); }
}
/// A cube with two skins in it that look at each other holds air, not body: an arm by a hip. Two that look away from each other are a sheet.
static void parted(Mem *m, BonesSolid *s, Skin *skin) {
    size_t n = 0; const size_t skins = skin->way.n; Flags gone = {0};
    SIZED(m, gone, s->where.n); FILL(gone, 0);
    for (size_t v = 0; v < skins; v++) {
        const float size = skin->size.p[v];
        if (!(size > 0.f) || AT(s->shell, v) == SHELL_MIXED || len(skin->way.p[v]) > 0.6f * size) continue;
        // How far out along its own way the skin lies from the middle of all skin in the cube: before it, or behind.
        gone.p[v] = skin->out.p[v] - dot(skin->way.p[v], mul(skin->mid.p[v], 1.f / size)) < -0.08f * s->cell * size;
    }
    for (size_t v = 0; v < s->where.n; v++) {
        if (gone.p[v]) { s->of.p[s->where.p[v]] = NOWHERE; continue; }
        s->of.p[s->where.p[v]] = (uint32_t)n; s->where.p[n] = s->where.p[v];
        if (v < skins) { s->shell.p[n] = s->shell.p[v]; skin->way.p[n] = skin->way.p[v]; skin->size.p[n] = skin->size.p[v]; skin->way.n = n + 1; }
        n++;
    }
    s->where.n = n; s->shell.n = skin->size.n = skin->way.n;
}
/// How far each is from the nearest that is none of it, going 3, 4 and 5 for 1, 1.41 and 1.73.
static void deepened(Mem *m, BonesSolid *s) {
    static const int32_t LONG[4] = {0, 3, 4, 5}; LIST(int32_t, Wholes); Wholes d = {0};
    SIZED(m, d, s->of.n);
    for (size_t w = 0; w < d.n; w++) d.p[w] = s->of.p[w] == NOWHERE ? 0 : INT32_MAX / 2;
    for (int back = 0; back < 2; back++) for (size_t i = 0; i < d.n; i++) {
        const size_t w = back ? d.n - 1 - i : i; int32_t p[3];
        if (!d.p[w]) continue;
        where_of(s, w, p);
        for (int k = back ? 14 : 0; k < (back ? 27 : 13); k++) {
            int32_t q[3]; bool in = true; bones_way(k, q);
            const int32_t l = LONG[abs(q[0]) + abs(q[1]) + abs(q[2])];
            for (int a = 0; a < 3; a++) { q[a] += p[a]; in &= q[a] >= 0 && q[a] < s->n[a]; }
            const int32_t to = in ? AT(d, cube(s, q)) + l : l;
            if (to < d.p[w]) d.p[w] = to;
        }
    }
    SIZED(m, s->deep, s->where.n);
    for (size_t v = 0; v < s->where.n; v++) s->deep.p[v] = (float)AT(d, s->where.p[v]) / 3.f - 0.5f;
}
static void linked(Mem *m, BonesSolid *s, const Skin *skin) {
    SIZED(m, s->link, s->where.n);
    for (size_t v = 0; v < s->where.n; v++) {
        int32_t p[3]; uint32_t mask = 0;
        where_of(s, s->where.p[v], p);
        for (int k = 0; k < 27; k++) {
            int32_t w[3], q[3]; bool in = k != 13; bones_way(k, w);
            for (int a = 0; a < 3; a++) { q[a] = p[a] + w[a]; in &= q[a] >= 0 && q[a] < s->n[a]; }
            const uint32_t to = in ? AT(s->of, cube(s, q)) : NOWHERE;
            if (to == NOWHERE) continue;
            // Skin that looks at skin of the same shell: there is air between them.
            if (v < skin->way.n && to < skin->way.n && AT(s->shell, v) == AT(s->shell, to) && s->shell.p[v] < SHELL_MIXED) {
                const V3 a = skin->way.p[v], b = skin->way.p[to], d = unit(v3((float)w[0], (float)w[1], (float)w[2]));
                if (dot(a, d) > 0.45f * skin->size.p[v] && dot(b, d) < -0.45f * skin->size.p[to]) continue;
            }
            mask |= 1u << k;
        }
        s->link.p[v] = mask;
    }
}
/// Of what hangs together not at all, each piece is tied to the nearest other by a string of cubes.
typedef struct { uint32_t a, b; uint32_t long_; } Tie;
LIST(Tie, Ties);
static int sooner(const void *a, const void *b) { const Tie *x = a, *y = b; return x->long_ != y->long_ ? (x->long_ < y->long_ ? -1 : 1) : x->a != y->a ? (x->a < y->a ? -1 : 1) : x->b < y->b ? -1 : x->b > y->b; }
static void copy_ids(Mem *m, Ids *to, Ids from) { SIZED(m, *to, from.n); copy(to->p, from.p, from.n * sizeof *from.p); }
static void tied(Mem *m, BonesSolid *s) {
    Ids piece = {0}, due = {0}, next = {0}, from = {0}, top = {0}, far = {0}, near = {0}; Ties ties = {0};
    SIZED(m, piece, s->where.n); FILL(piece, NOWHERE);
    for (size_t v = 0; v < s->where.n; v++) {
        if (piece.p[v] != NOWHERE) continue;
        const uint32_t name = (uint32_t)top.n;
        PUSH(m, top, name); PUSH(m, due, (uint32_t)v); piece.p[v] = name;
        while (due.n) { const uint32_t x = due.p[--due.n]; for (int k = 0; k < 27; k++) { const uint32_t to = bones_next(s, x, k); if (to != NOWHERE && AT(piece, to) == NOWHERE) { piece.p[to] = name; PUSH(m, due, to); } } }
    }
    copy_ids(m, &s->piece, piece);
    if (top.n < 2) return;
    // All of them grow into the air at once; where two meet is the shortest way between them.
    SIZED(m, near, s->of.n); SIZED(m, from, s->of.n); SIZED(m, far, s->of.n);
    FILL(near, NOWHERE); FILL(from, NOWHERE); FILL(far, 0);
    for (size_t v = 0; v < s->where.n; v++) { AT(near, s->where.p[v]) = piece.p[v]; PUSH(m, due, s->where.p[v]); }
    for (uint32_t step = 1; due.n; step++) {
        next.n = 0;
        for (size_t i = 0; i < due.n; i++) {
            int32_t p[3]; const uint32_t w = due.p[i];
            where_of(s, w, p);
            for (int k = 0; k < 27; k++) {
                int32_t q[3]; bool in = k != 13; bones_way(k, q);
                for (int a = 0; a < 3; a++) { q[a] += p[a]; in &= q[a] >= 0 && q[a] < s->n[a]; }
                if (!in) continue;
                const uint32_t to = (uint32_t)cube(s, q);
                if (AT(near, to) == NOWHERE) { near.p[to] = near.p[w]; from.p[to] = w; far.p[to] = step; PUSH(m, next, to); }
                else if (near.p[to] != near.p[w]) PUSH(m, ties, ((Tie){w < to ? w : to, w < to ? to : w, far.p[to] + far.p[w]}));
            }
        }
        const Ids t = due; due = next; next = t;
    }
    if (ties.n) qsort(ties.p, ties.n, sizeof *ties.p, sooner);
    for (size_t i = 0; i < ties.n; i++) {
        const uint32_t a = top_of(&top, AT(near, ties.p[i].a)), b = top_of(&top, AT(near, ties.p[i].b));
        if (a == b) continue;
        // Of all places where they are as near as that, the one in the middle of them.
        V3 sum = v3(0.f, 0.f, 0.f); size_t same = 0, best = i; float off = FLT_MAX;
        for (int go = 0; go < 2; go++) for (size_t k = i; k < ties.n && ties.p[k].long_ <= ties.p[i].long_ + 1; k++) {
            const uint32_t x = top_of(&top, AT(near, ties.p[k].a)), y = top_of(&top, AT(near, ties.p[k].b)); const V3 p = middle(s, ties.p[k].a);
            if (!((x == a && y == b) || (x == b && y == a))) continue;
            if (!go) { sum = add(sum, p); same++; continue; }
            const float d = len(sub(p, mul(sum, 1.f / (float)same)));
            if (d < off - 1e-4f * s->cell) { off = d; best = k; }
        }
        { const Tie t = ties.p[i]; ties.p[i] = ties.p[best]; ties.p[best] = t; }
        top.p[a > b ? a : b] = a > b ? b : a;
        for (int e = 0; e < 2; e++) for (uint32_t w = e ? ties.p[i].b : ties.p[i].a; w != NOWHERE; w = from.p[w]) if (AT(s->of, w) == NOWHERE) { s->of.p[w] = (uint32_t)s->where.n; PUSH(m, s->where, w); PUSH(m, s->shell, SHELL_MIXED); PUSH(m, s->deep, 0.5f); PUSH(m, s->link, 0); }
        // Along the string itself all are joined, also where it goes over a gap.
        uint32_t way[2] = {ties.p[i].a, ties.p[i].b}; Ids line = {0};
        for (uint32_t w = way[0]; w != NOWHERE; w = from.p[w]) PUSH(m, line, w);
        for (size_t k = 0; k < line.n / 2; k++) { const uint32_t x = line.p[k]; line.p[k] = line.p[line.n - 1 - k]; line.p[line.n - 1 - k] = x; }
        for (uint32_t w = way[1]; w != NOWHERE; w = from.p[w]) PUSH(m, line, w);
        for (size_t k = 1; k < line.n; k++) {
            int32_t p[3], q[3]; int is = 0;
            where_of(s, line.p[k - 1], p); where_of(s, line.p[k], q);
            for (int x = 2; x >= 0; x--) is = is * 3 + (q[x] - p[x] + 1);
            AT(s->link, AT(s->of, line.p[k - 1])) |= 1u << is; AT(s->link, AT(s->of, line.p[k])) |= 1u << (26 - is);
        }
    }
}
bool bones_solid(Mem *m, const Mesh *mesh, uint32_t cubes, unsigned threads, BonesSolid *out, const char **why) {
    Box3 b; Mem own; BonesSolid s = {0}; const float most_ = cubes ? (float)cubes : (float)MANY, room_ = cubes ? 60.f * most_ : (float)GRID, rough = cubes ? 32.f : (float)ROUGH;
    if (mesh->at.n < 4 || !faces_of(mesh) || !mesh_box(mesh, &b)) { *why = "there is no shape to find bones in"; return false; }
    for (size_t v = 0; v < mesh->at.n; v++) for (int k = 0; k < 3; k++) if (!(fabsf(mesh->at.p[v].c[k]) < 1e6f)) { *why = "a point of the shape is nowhere"; return false; }
    for (int k = 0; k < 3; k++) if (!(fabsf(b.lo.c[k]) < 1e6f) || !(fabsf(b.hi.c[k]) < 1e6f)) { *why = "the shape is out of all measure"; return false; }
    const float size = mostf(mostf(b.hi.c[0] - b.lo.c[0], b.hi.c[1] - b.lo.c[1]), b.hi.c[2] - b.lo.c[2]);
    if (!(size > 1e-5f)) { *why = "the shape has no size"; return false; }
    mem_open(&own);
    const Mesh t = mesh_triangulate(&own, mesh); size_t many; const Ids shell = bones_shells(&own, &t, &many);
    bool ok = true;
    // As fine as so many cubes allow: a thin thing in more of them along it than a stout one, so that what nearly touches is told apart.
    int round = 0;
    for (float cell = size / rough;; round++) {
        Skin skin = {0};
        s = (BonesSolid){.cell = cell, .size = size, .low = b.lo.c[2]};
        size_t all = 1;
        // An empty cube all round; as many on one side as on the other, so that what is alike stays so.
        for (int k = 0; k < 3; k++) { s.n[k] = (int32_t)ceilf((b.hi.c[k] - b.lo.c[k]) / cell) + 2; s.lo.c[k] = (b.lo.c[k] + b.hi.c[k] - (float)s.n[k] * cell) * 0.5f; all *= (size_t)s.n[k]; }
        SIZED(&own, s.of, all); FILL(s.of, NOWHERE);
        if (!skinned(&own, &t, shell, &s, &skin, &s.shell)) { *why = "its faces are too large or too many"; ok = false; break; }
        filled(&own, &t, &s, threads);
        if (round < 2) {
            const float now = cell; float room = 1.f;
            for (int k = 0; k < 3; k++) room *= (b.hi.c[k] - b.lo.c[k]) / size;
            // What is all skin grows by its square, what is full by its cube: as full, then once more where that was too much.
            cell = mostf(mostf(now * cbrtf((float)s.where.n / most_), size / (float)FINEST), size * cbrtf(mostf(room, 1e-4f) / room_));
            if (!round || (float)s.where.n > 1.6f * most_) { if (fabsf(cell - now) > 0.02f * now) continue; }
            cell = now;
        }
        parted(&own, &s, &skin);
        while (s.shell.n < s.where.n) PUSH(&own, s.shell, SHELL_MIXED);
        deepened(&own, &s);
        linked(&own, &s, &skin);
        s.strings = s.where.n;
        tied(&own, &s);
        for (size_t v = 0; v < s.where.n; v++) PUSH(&own, s.at, middle(&s, s.where.p[v]));
        break;
    }
    *out = s;
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}
