// Which tile lies where, the second set of UVs, and what the file says of both. See fine.h.
#include "base/sort.h"
#include "fine/open.h"
#include <float.h>

enum { NO_LAY = UINT32_MAX, NO_PIECE = UINT32_MAX };

// ---- what hangs together
static uint32_t root(Ids *of, uint32_t i) { while (AT(*of, i) != i) { of->p[i] = AT(*of, of->p[i]); i = of->p[i]; } return i; }
static void as_one(Ids *of, uint32_t a, uint32_t b) { a = root(of, a); b = root(of, b); if (a < b) of->p[b] = a; else of->p[a] = b; }
/// The first point that says the same: `n` words each, all one after another.
static Ids alike(Mem *m, const int32_t *w, size_t count, size_t n) {
    Ids table = {0}, o = {0};
    size_t room = 16;
    if (!w) return o;
    while (room < count * 2) room *= 2;
    SIZED(m, table, room); SIZED(m, o, count);
    FILL(table, UINT32_MAX);
    for (size_t i = 0; i < count; i++) {
        uint64_t h = 0;
        for (size_t k = 0; k < n; k++) { h = (h ^ (uint32_t)w[i * n + k]) * 0x9e3779b97f4a7c15ull; h ^= h >> 29; }
        size_t at = h & (room - 1);
        while (table.p[at] != UINT32_MAX && memcmp(w + (size_t)table.p[at] * n, w + i * n, n * 4)) at = (at + 1) & (room - 1);
        if (table.p[at] == UINT32_MAX) table.p[at] = (uint32_t)i;
        o.p[i] = table.p[at];
    }
    LET_GO(m, table);
    return o;
}
LIST(int32_t, Whole32);
static int32_t near_(float x, float by) { return (int32_t)withinf(roundf(x * by), -2e9f, 2e9f); }

/// All its triangles, one surface after another.
typedef struct { uint32_t part, tri, lay, piece, flat; } Face1;
LIST(Face1, Face1s);
typedef struct { FinePiece is; FineFlat flat; Ids of; uint32_t part, lay; bool set; double area; } Laying;     // of: which point of its part each is
LIST(Laying, Layings);
LIST(V2s, Seconds2);
typedef struct { FineFile f; const FineWish *a; unsigned threads; Face1s faces; Tri3s tris; Bvh tree; V3s ways; Layings lie; Seconds2 at; FineTold *told; } Putting;

static bool named(const FinePart *p, const char *mat, const char *on) { return !on || !strcmp(on, mat) || !strcmp(on, p->node) || !strcmp(on, p->mesh_name); }
static const char *mat_name(FineFile *f, uint32_t i) { const Tree *l = jot_get(f->doc, "materials"); return i < weft_many(l) ? weft_called(f, l->p[i].is, jot_fmt(f->m, "material %u", i)) : "no material"; }
static const char *mat_names(FineFile *f) {
    const char *all = "";
    const Tree *l = jot_get(f->doc, "materials");
    for (size_t i = 0; i < weft_many(l) && i < 24; i++) all = jot_fmt(f->m, "%s%s%s", all, i ? ", " : "", mat_name(f, (uint32_t)i));
    return all;
}
static void gather(Putting *w) {
    Mem *m = w->f.m;
    for (size_t p = 0; p < w->f.parts.n; p++) {
        const FinePart *o = &w->f.parts.p[p];
        for (size_t t = 0; t < o->tris.n; t++) {
            Tri3 q;
            for (int k = 0; k < 3; k++) q.p[k] = AT(o->at, o->tris.p[t].v[k]);
            PUSH(m, w->faces, ((Face1){(uint32_t)p, (uint32_t)t, NO_LAY, 0, NO_PIECE}));
            PUSH(m, w->tris, q);
            PUSH(m, w->ways, unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]))));
        }
    }
    w->tree = bvh_new(m, w->tris, w->threads);
}
/// Which piece each triangle is of, by where its points lie.
static void pieces(Putting *w) {
    Mem *m = w->f.m;
    Whole32 at = {0};
    for (size_t t = 0; t < w->tris.n; t++) for (int k = 0; k < 9; k++) PUSH(m, at, near_(w->tris.p[t].p[k / 3].c[k % 3], 2e5f));
    const Ids first = alike(m, at.p, w->tris.n * 3, 3);
    Ids of = {0};
    SIZED(m, of, first.n);
    for (size_t i = 0; i < of.n; i++) of.p[i] = (uint32_t)i;
    for (size_t i = 0; i < of.n; i++) as_one(&of, first.p[i], (uint32_t)(i / 3 * 3));
    for (size_t i = 0; i < of.n; i++) as_one(&of, first.p[i], (uint32_t)i);
    for (size_t t = 0; t < w->faces.n; t++) w->faces.p[t].piece = root(&of, (uint32_t)t * 3);
}
static bool chosen(Putting *w) {
    FineFile *f = &w->f;
    bool pieced = false;
    for (size_t i = 0; i < w->a->lays.n; i++) {
        const FineLay *l = &w->a->lays.p[i];
        Ids only = {0};
        if (l->at.n && !pieced) { pieces(w); pieced = true; }
        for (size_t k = 0; k < l->at.n; k++) {
            Near n;
            if (!bvh_nearest(&w->tree, l->at.p[k], FLT_MAX, &n)) return weft_no(f, "lay %zu: nothing is near its place %zu", i + 1, k + 1);
            const float far = len(sub(n.at, l->at.p[k]));
            if (far > .05f) return weft_no(f, "lay %zu: its place %zu, (%.3f, %.3f, %.3f), is %.0f mm off the model: places are metres, z up, the front to -y", i + 1, k + 1, (double)l->at.p[k].c[0], (double)l->at.p[k].c[1], (double)l->at.p[k].c[2], (double)far * 1e3);
            PUSH(f->m, only, AT(w->faces, n.tri).piece);
        }
        size_t got = 0, met = 0;
        for (size_t t = 0; t < w->faces.n; t++) {
            Face1 *q = &w->faces.p[t];
            const FinePart *p = &AT(f->parts, q->part);
            if (!named(p, mat_name(f, p->mat), l->on)) continue;
            met++;
            if (!l->on && !strncmp(mat_name(f, p->mat), "Stitches", 8)) continue; // threads sewn before are no cloth
            bool in = !only.n;
            for (size_t k = 0; k < only.n && !in; k++) in = only.p[k] == q->piece;
            const V3 mid = mul(add(add(w->tris.p[t].p[0], w->tris.p[t].p[1]), w->tris.p[t].p[2]), 1.f / 3.f);
            for (int k = 0; k < 3 && l->boxed; k++) in &= mid.c[k] >= l->box.lo.c[k] && mid.c[k] <= l->box.hi.c[k];
            if (in) { q->lay = (uint32_t)i; got++; }
        }
        if (!met) return weft_no(f, "lay %zu: nothing here is called %s; its materials are %s", i + 1, l->on ? l->on : "so", mat_names(f));
        if (!got) return weft_no(f, "lay %zu: nothing of %s lies %s", i + 1, l->on ? l->on : "it", l->boxed ? "in that box (metres, z up, the front to -y)" : "there");
    }
    return true;
}

// ---- laid flat
/// The pieces its own UVs are in, each that wears a tile.
static void cut(Putting *w) {
    Mem *m = w->f.m;
    size_t face = 0;
    for (size_t p = 0; p < w->f.parts.n; p++) {
        const FinePart *o = &w->f.parts.p[p];
        const size_t from = face;
        face += o->tris.n;
        bool any = false;
        for (size_t t = from; t < face && !any; t++) any = w->faces.p[t].lay != NO_LAY;
        if (!any) continue;
        Whole32 at = {0};
        for (size_t v = 0; v < o->at.n; v++) { for (int k = 0; k < 3; k++) PUSH(m, at, near_(o->at.p[v].c[k], 2e5f)); for (int k = 0; k < 2; k++) PUSH(m, at, near_(o->uv.p[v].c[k], 1e5f)); }
        Ids of = alike(m, at.p, o->at.n, 5), which = {0}, here = {0};
        for (size_t t = 0; t < o->tris.n; t++) { as_one(&of, o->tris.p[t].v[0], o->tris.p[t].v[1]); as_one(&of, o->tris.p[t].v[0], o->tris.p[t].v[2]); }
        SIZED(m, which, o->at.n); SIZED(m, here, o->at.n);
        FILL(which, NO_PIECE); FILL(here, UINT32_MAX);
        const size_t first = w->lie.n;
        // What a piece wears is what most of it does.
        LIST(Reals, RealLists);
        RealLists much = {0};
        for (size_t t = 0; t < o->tris.n; t++) {
            Face1 *q = &AT(w->faces, from + t);
            const uint32_t r = root(&of, o->tris.p[t].v[0]);
            if (which.p[r] == NO_PIECE) {
                which.p[r] = (uint32_t)w->lie.n;
                PUSH(m, w->lie, ((Laying){.part = (uint32_t)p}));
                Reals none = {0};
                SIZED(m, none, w->a->lays.n + 1);
                FILL(none, 0.);
                PUSH(m, much, none);
            }
            q->flat = which.p[r];
            Laying *l = &AT(w->lie, q->flat);
            Tri to;
            for (int k = 0; k < 3; k++) {
                const uint32_t v = o->tris.p[t].v[k];
                if (here.p[v] == UINT32_MAX) { here.p[v] = (uint32_t)l->is.at.n; PUSH(m, l->is.at, o->at.p[v]); PUSH(m, l->is.uv, ((V2){{o->uv.p[v].c[0], 1.f - o->uv.p[v].c[1]}})); PUSH(m, l->of, v); }
                to.v[k] = here.p[v];
            }
            PUSH(m, l->is.tris, to);
            const Tri3 *c = &w->tris.p[from + t];
            AT(AT(much, q->flat - first), q->lay == NO_LAY ? w->a->lays.n : q->lay) += (double)len(cross(sub(c->p[1], c->p[0]), sub(c->p[2], c->p[0])));
        }
        for (size_t i = first; i < w->lie.n; i++) {
            size_t best = SIZE_MAX;
            for (size_t k = 0; k < w->a->lays.n; k++) if (much.p[i - first].p[k] > 0. && (best == SIZE_MAX || much.p[i - first].p[k] > much.p[i - first].p[best])) best = k;
            w->lie.p[i].lay = best == SIZE_MAX ? NO_LAY : (uint32_t)best;
        }
    }
}
/// One laid flat has points that are one on the cloth and two in the file, where its ways to face part: they are joined for the time.
static void flats(void *of, size_t from, size_t to) {
    Putting *w = of;
    for (size_t i = from; i < to; i++) {
        Laying *l = &AT(w->lie, i);
        if (l->lay == NO_LAY) continue;
        const FineLay *ask = &AT(w->a->lays, l->lay);
        Mem own;
        mem_open(&own);
        Whole32 at = {0};
        for (size_t v = 0; v < l->is.at.n; v++) { for (int k = 0; k < 3; k++) PUSH(&own, at, near_(l->is.at.p[v].c[k], 2e5f)); for (int k = 0; k < 2; k++) PUSH(&own, at, near_(l->is.uv.p[v].c[k], 1e5f)); }
        const Ids first = alike(&own, at.p, l->is.at.n, 5);
        Ids to_ = {0};
        FinePiece p = {0};
        SIZED(&own, to_, first.n);
        for (size_t v = 0; v < first.n; v++) if (first.p[v] == v) { to_.p[v] = (uint32_t)p.at.n; PUSH(&own, p.at, l->is.at.p[v]); PUSH(&own, p.uv, l->is.uv.p[v]); }
        for (size_t t = 0; t < l->is.tris.n; t++) { Tri q; for (int k = 0; k < 3; k++) q.v[k] = AT(to_, first.p[AT(l->is.tris, t).v[k]]); PUSH(&own, p.tris, q); }
        const FineFlat flat = weft_flat(&own, &p, ask->along, ask->along == FINE_WAY ? ask->way : v3(0.f, 0.f, 1.f), ask->turn);
        l->flat = flat;
        l->flat.at = (V2s){0};
        SIZED(w->f.m, l->flat.at, first.n);
        for (size_t v = 0; v < first.n; v++) l->flat.at.p[v] = AT(flat.at, to_.p[first.p[v]]);
        l->area = flat.area;
        mem_close(&own);
    }
}
/// Where two pieces meet on the body: an edge of each, and where its middle is on both.
typedef struct { uint32_t a, b; V2 at[2]; float long_; } Meets;
LIST(Meets, Meetings);
typedef struct { uint32_t lo, hi, face; uint8_t side; } Rim;
LIST(Rim, Rims);
static V2 on_flat(const Laying *l, uint32_t tri, int a, int b) { const V2 p = AT(l->flat.at, AT(l->is.tris, tri).v[a]), q = AT(l->flat.at, AT(l->is.tris, tri).v[b]); return (V2){{(p.c[0] + q.c[0]) / 2.f, (p.c[1] + q.c[1]) / 2.f}}; }
/// Pieces that go on into each other are set on to each other, the largest first, so that a thread goes on over the seam: turned to it by no more than a little, and moved.
static void joined(Putting *w) {
    Mem *m = w->f.m;
    Whole32 at = {0};
    Ids in = {0}, count = {0};                       // of each triangle its place in its piece
    SIZED(m, in, w->faces.n); SIZED(m, count, w->lie.n);
    FILL(count, 0);
    for (size_t t = 0; t < w->faces.n; t++) {
        const uint32_t p = w->faces.p[t].flat;
        in.p[t] = p == NO_PIECE ? 0 : AT(count, p)++;
        for (int k = 0; k < 9; k++) PUSH(m, at, near_(w->tris.p[t].p[k / 3].c[k % 3], 2e5f));
    }
    const Ids first = alike(m, at.p, w->tris.n * 3, 3);
    Keyeds keys = {0}, spare = {0};
    for (size_t t = 0; t < w->faces.n; t++) if (w->faces.p[t].flat != NO_PIECE && AT(w->lie, w->faces.p[t].flat).lay != NO_LAY) for (size_t k = 0; k < 3; k++) {
        const uint32_t a = first.p[t * 3 + k], b = first.p[t * 3 + (k + 1) % 3];
        if (a != b) PUSH(m, keys, ((Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), (uint32_t)(t * 3 + k)}));
    }
    sort_keyed(m, &keys, &spare, w->threads);
    Meetings all = {0};
    for (size_t i = 0; i + 1 < keys.n; i++) if (keys.p[i].key == keys.p[i + 1].key) {
        const uint32_t s = keys.p[i].v / 3, t = keys.p[i + 1].v / 3, a = w->faces.p[s].flat, b = w->faces.p[t].flat;
        const int ka = (int)(keys.p[i].v % 3), kb = (int)(keys.p[i + 1].v % 3);
        if (a == b || w->lie.p[a].lay != w->lie.p[b].lay || dot(w->ways.p[s], w->ways.p[t]) < .5f) continue;
        const Meets q = {a, b, {on_flat(&w->lie.p[a], in.p[s], ka, (ka + 1) % 3), on_flat(&w->lie.p[b], in.p[t], kb, (kb + 1) % 3)}, len(sub(w->tris.p[s].p[ka], w->tris.p[s].p[(ka + 1) % 3]))};
        PUSH(m, all, q);
        PUSH(m, all, ((Meets){q.b, q.a, {q.at[1], q.at[0]}, q.long_}));
    }
    keys.n = 0; spare = (Keyeds){0};
    for (size_t i = 0; i < all.n; i++) PUSH(m, keys, ((Keyed){(uint64_t)all.p[i].a << 32 | all.p[i].b, (uint32_t)i}));
    sort_keyed(m, &keys, &spare, w->threads);
    Ids from = {0};
    SIZED(m, from, w->lie.n + 1);
    FILL(from, (uint32_t)keys.n);
    for (size_t i = keys.n; i--;) from.p[keys.p[i].key >> 32] = (uint32_t)i;
    for (size_t i = w->lie.n; i--;) if (from.p[i] == keys.n) from.p[i] = from.p[i + 1];
    // What has the longest seam with what lies already is next.
    Reals pull = {0};
    Ids by = {0};
    SIZED(m, pull, w->lie.n); SIZED(m, by, w->lie.n);
    FILL(pull, 0.); FILL(by, NO_PIECE);
    if (w->lie.n > 20000) return;
    for (size_t step = 0; step < w->lie.n; step++) {
        size_t best = SIZE_MAX;
        for (size_t i = 0; i < w->lie.n; i++) if (!w->lie.p[i].set && w->lie.p[i].lay != NO_LAY && (best == SIZE_MAX || pull.p[i] > pull.p[best] || (pull.p[i] >= pull.p[best] && w->lie.p[i].area > w->lie.p[best].area))) best = i;
        if (best == SIZE_MAX) break;
        Laying *l = &w->lie.p[best];
        l->set = true;
        if (by.p[best] != NO_PIECE && !l->flat.none) {
            // The turn and the move that bring its side of the seam onto the other.
            double mid[2][2] = {{0.}}, sum = 0., s = 0., c = 0.;
            const Laying *on = &AT(w->lie, by.p[best]);
            for (int pass = 0; pass < 2; pass++) for (size_t i = from.p[best]; i < from.p[best + 1]; i++) {
                const Meets *q = &AT(all, keys.p[i].v);
                if (q->b != by.p[best]) continue;
                const double e = (double)q->long_;
                if (!pass) { sum += e; for (int k = 0; k < 2; k++) for (int j = 0; j < 2; j++) mid[k][j] += e * (double)q->at[k].c[j]; continue; }
                const double ax = (double)q->at[0].c[0] - mid[0][0] / sum, ay = (double)q->at[0].c[1] - mid[0][1] / sum, bx = (double)q->at[1].c[0] - mid[1][0] / sum, by_ = (double)q->at[1].c[1] - mid[1][1] / sum;
                c += e * (ax * bx + ay * by_); s += e * (ax * by_ - ay * bx);
            }
            const double h = hypot(s, c);
            const bool turns = h > 0. && c > .94 * h && !on->flat.strip == !l->flat.strip;
            s = turns ? s / h : 0.; c = turns ? c / h : 1.;
            for (int j = 0; j < 2; j++) for (int k = 0; k < 2; k++) mid[k][j] /= sum;
            for (size_t v = 0; v < l->flat.at.n; v++) {
                const double x = (double)l->flat.at.p[v].c[0] - mid[0][0], y = (double)l->flat.at.p[v].c[1] - mid[0][1];
                l->flat.at.p[v] = (V2){{(float)(x * c - y * s + mid[1][0]), (float)(x * s + y * c + mid[1][1])}};
            }
            // Its side of every other seam went with it.
            for (size_t i = from.p[best]; i < from.p[best + 1]; i++) {
                Meets *q = &AT(all, keys.p[i].v);
                const double x = (double)q->at[0].c[0] - mid[0][0], y = (double)q->at[0].c[1] - mid[0][1];
                q->at[0] = (V2){{(float)(x * c - y * s + mid[1][0]), (float)(x * s + y * c + mid[1][1])}};
                AT(all, keys.p[i].v ^ 1u).at[1] = q->at[0];
            }
        }
        for (size_t i = from.p[best]; i < from.p[best + 1];) {
            const uint32_t b = AT(all, keys.p[i].v).b;
            double e = 0.;
            for (; i < from.p[best + 1] && AT(all, keys.p[i].v).b == b; i++) e += (double)AT(all, keys.p[i].v).long_;
            if (!w->lie.p[b].set && e > pull.p[b]) { pull.p[b] = e; by.p[b] = (uint32_t)best; }
        }
    }
}

// ---- the small picture
typedef struct { uint8_t tile, over, much; uint32_t lay; bool is; } Mark;
LIST(Mark, Marks);
/// `white`: how much of a mask is there, its red.
static float white(const Png *p, float u, float v) {
    const size_t x = place((double)((u - floorf(u)) * (float)p->wide)), y = place((double)((v - floorf(v)) * (float)p->high));
    return (float)AT(p->px, ((y < p->high ? y : p->high - 1) * p->wide + (x < p->wide ? x : p->wide - 1)) * 4) / 255.f;
}
LIST(Png, Pngs);
static bool picture(Putting *w, uint32_t mat, const Ids *tiles, const Pngs *masks, float most_, Bytes *out, size_t *twice) {
    Mem own;
    Wrong bad;
    size_t side = 512;
    mem_open(&own);
    for (size_t i = 0; i < w->a->lays.n; i++) if (masks->p[i].wide) side = 1024;
    Marks px = {0};
    SIZED(&own, px, side * side);
    FILL(px, ((Mark){0}));
    // Later lays go over earlier ones; the rims of all are laid last, where nothing is.
    for (size_t i = 0; i < w->a->lays.n; i++) for (size_t t = 0; t < w->faces.n; t++) {
        const Face1 *q = &w->faces.p[t];
        const FinePart *p = &AT(w->f.parts, q->part);
        if (q->lay != i || p->mat != mat) continue;
        const FineLay *l = &w->a->lays.p[i];
        const float share_ = withinf((float)l->strong / most_, 0.f, 1.f);
        double c[3][2], lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
        for (int k = 0; k < 3; k++) for (int j = 0; j < 2; j++) { c[k][j] = (double)AT(p->uv, AT(p->tris, q->tri).v[k]).c[j] * (double)side - .5; lo[j] = least(lo[j], c[k][j]); hi[j] = most(hi[j], c[k][j]); }
        const double det = (c[1][0] - c[0][0]) * (c[2][1] - c[0][1]) - (c[2][0] - c[0][0]) * (c[1][1] - c[0][1]);
        if (!(fabs(det) > 1e-12) || !(hi[0] - lo[0] < 4. * (double)side) || !(hi[1] - lo[1] < 4. * (double)side)) continue;
        for (int64_t y = whole(floor(lo[1])); y <= whole(ceil(hi[1])); y++) for (int64_t x = whole(floor(lo[0])); x <= whole(ceil(hi[0])); x++) {
            // Half a pixel more on every side, so that what is read between two of them is there.
            bool in = true;
            for (int k = 0; k < 3 && in; k++) {
                const double *a = c[k], *b = c[(k + 1) % 3], e = ((b[0] - a[0]) * ((double)y - a[1]) - (b[1] - a[1]) * ((double)x - a[0])) * (det < 0. ? -1. : 1.);
                in = e >= -.75 * hypot(b[0] - a[0], b[1] - a[1]);
            }
            if (!in) continue;
            Mark *to = &AT(px, (size_t)((y % (int64_t)side + (int64_t)side) % (int64_t)side) * side + (size_t)((x % (int64_t)side + (int64_t)side) % (int64_t)side));
            const float much = share_ * (masks->p[i].wide ? white(&masks->p[i], ((float)x + .5f) / (float)side, ((float)y + .5f) / (float)side) : 1.f);
            const uint8_t tile = (uint8_t)AT(*tiles, i);
            if (to->is && to->lay != q->lay && !masks->p[i].wide) ++*twice;
            if (much >= .998f) *to = (Mark){tile, 0, 255, q->lay, true};
            else if (much > .002f) *to = (Mark){to->is && to->much >= 128 ? to->tile : 0, tile, (uint8_t)withinf(255.f - 254.f * much, 1.f, 255.f), q->lay, true};
        }
    }
    for (int ring = 0; ring < 6; ring++) {
        Marks was = {0};
        SIZED(&own, was, px.n);
        copy(was.p, px.p, px.n * sizeof *px.p);
        for (size_t i = 0; i < px.n; i++) if (!was.p[i].is) {
            const size_t x = i % side, y = i / side, beside[4] = {y * side + (x + 1) % side, y * side + (x + side - 1) % side, (y + 1) % side * side + x, (y + side - 1) % side * side + x};
            for (int k = 0; k < 4; k++) if (was.p[beside[k]].is) { px.p[i] = was.p[beside[k]]; break; }
        }
        LET_GO(&own, was);
    }
    Bytes b = {0};
    SIZED(&own, b, px.n * 4);
    for (size_t i = 0; i < px.n; i++) {
        const Mark *q = &px.p[i];
        b.p[i * 4] = q->is ? (uint8_t)(q->tile | 2u << 6) : 0;       // step 8: as large as it is said to be
        b.p[i * 4 + 1] = q->is ? q->over : 0;
        b.p[i * 4 + 2] = 0;
        b.p[i * 4 + 3] = q->is ? q->much : 255;
    }
    const bool ok = png_write(w->f.m, &(PngAsk){.wide = (uint32_t)side, .high = (uint32_t)side, .kind = PNG_RGBA, .bits = 8, .how = PNG_SMALL}, b.p, b.n, out, &bad);
    mem_close(&own);
    return ok || weft_no(&w->f, "%s", bad.why);
}

// ---- the maker's own tile
typedef struct { float c[4]; } Mean4;
LIST(Mean4, Mean4s);
/// A picture as PLOT x PLOT, each pixel the mean of what it covers.
static bool shrunk(Mem *m, const FinePng *f, Mean4s *out, Wrong *w) {
    Png p;
    Mem own;
    if (!f->n) return true;
    mem_open(&own);
    if (!png_rgba(&own, f->p, f->n, &p, w)) { mem_close(&own); return false; }
    SIZED(m, *out, PLOT_ALL);
    for (size_t y = 0; y < PLOT; y++) for (size_t x = 0; x < PLOT; x++) {
        const size_t a = x * p.wide / PLOT, b = y * p.high / PLOT;
        size_t a1 = (x + 1) * p.wide / PLOT, b1 = (y + 1) * p.high / PLOT, n = 0;
        if (a1 <= a) a1 = a + 1;
        if (b1 <= b) b1 = b + 1;
        double sum[4] = {0.};
        for (size_t j = b; j < b1; j++) for (size_t i = a; i < a1; i++, n++) for (size_t k = 0; k < 4; k++) sum[k] += (double)AT(p.px, (j * p.wide + i) * 4 + k);
        for (int k = 0; k < 4; k++) out->p[y * PLOT + x].c[k] = (float)(sum[k] / (double)n / 255.);
    }
    mem_close(&own);
    return true;
}
static uint8_t byte_(double x) { return (uint8_t)within(x + 128.5, 0., 255.); }
static bool own_tile(Putting *w, const FineOwn *o, Bytes *out) {
    Mean4s n = {0}, c = {0}, r = {0};
    Rgbas px = {0};
    Wrong bad;
    Mem *m = w->f.m;
    if (!shrunk(m, &o->normal, &n, &bad) || !shrunk(m, &o->color, &c, &bad) || !shrunk(m, &o->rough, &r, &bad)) return weft_no(&w->f, "a picture of its own tile: %s", bad.why);
    double mid[4] = {0.};
#define GREY(v) (.2126 * (double)(v).c[0] + .7152 * (double)(v).c[1] + .0722 * (double)(v).c[2])
    for (size_t i = 0; i < PLOT_ALL; i++) { if (n.n) for (int k = 0; k < 2; k++) mid[k] += (double)n.p[i].c[k]; if (c.n) mid[2] += pow(GREY(c.p[i]), 2.2); if (r.n) mid[3] += GREY(r.p[i]); }
    for (int k = 0; k < 4; k++) mid[k] /= (double)PLOT_ALL;
    SIZED(m, px, PLOT_ALL);
    for (size_t i = 0; i < PLOT_ALL; i++) px.p[i] = (Rgba){{
        n.n ? byte_(((double)n.p[i].c[0] - mid[0]) * 254.) : 128, n.n ? byte_(((double)n.p[i].c[1] - mid[1]) * 254.) : 128,
        c.n ? byte_((pow(GREY(c.p[i]), 2.2) / most(mid[2], 1e-4) - 1.) * 128.) : 128, r.n ? byte_((GREY(r.p[i]) - mid[3]) * 256.) : 128}};
#undef GREY
    return png_write(m, &(PngAsk){.wide = PLOT, .high = PLOT, .kind = PNG_RGBA, .bits = 8, .how = PNG_SMALL}, px.p, px.n * 4, out, &bad) || weft_no(&w->f, "%s", bad.why);
}
/// A tile as a normal picture, for a viewer that knows nothing else.
static bool normal_of(Putting *w, const GrainDrawn *d, Bytes *out) {
    Bytes b = {0};
    Wrong bad;
    for (size_t i = 0; i < PLOT_ALL; i++) {
        const Rgba q = d->copies[0][i];
        const float x = ((float)q.c[0] - 128.f) / 127.f, y = ((float)q.c[1] - 128.f) / 127.f;
        const uint8_t o[3] = {q.c[0], q.c[1], byte_((double)(sqrtf(mostf(1.f - x * x - y * y, .05f)) * 127.f))};
        bytes_put(w->f.m, &b, o, 3);
    }
    return png_write(w->f.m, &(PngAsk){.wide = PLOT, .high = PLOT, .kind = PNG_RGB, .bits = 8, .how = PNG_SMALL}, b.p, b.n, out, &bad) || weft_no(&w->f, "%s", bad.why);
}

// ---- what the file says
static Tree *whole_t(Putting *w, size_t x) { return jot_whole(w->f.m, (int64_t)x); }
static Tree *real_t(Putting *w, double x, double by) { return jot_real(w->f.m, round(x * by) / by); }
static void known(Putting *w, const char *extension) {
    Tree *l = weft_list(&w->f, "extensionsUsed");
    for (size_t i = 0; i < l->n; i++) if (jot_is(l->p[i].is, extension)) return;
    jot_push(w->f.m, l, jot_words(w->f.m, jot_t(extension)));
}
/// What of a surface wears one tile and what does not go apart, each a draw of its own; `normals`: the texture of each lay's tile, made when it is first asked for.
static bool plainly(Putting *w, uint32_t mat, size_t set, const Ids *tiles, Ids *normals, GrainShelf *shelf, const Bytes *owns) {
    FineFile *f = &w->f;
    Mem *m = f->m;
    size_t face = 0;
    const size_t parts = f->parts.n;
    Ids made = {0};     // the material of each lay, one for all that wear it
    SIZED(m, made, w->a->lays.n);
    FILL(made, UINT32_MAX);
    for (size_t p = 0; p < parts; p++) {
        FinePart *o = &f->parts.p[p];
        const size_t from = face;
        face += o->tris.n;
        if (o->mat != mat) continue;
        Tree *prims = jot_there(AT(*weft_list(f, "meshes"), o->mesh).is, "primitives");
        Tree *const as_was = jot_copy(m, o->is);
        bool first = true;
        for (size_t i = 0; i <= w->a->lays.n; i++) {
            const uint32_t lay = i ? (uint32_t)i - 1 : NO_LAY;
            Ids idx = {0};
            for (size_t t = 0; t < o->tris.n; t++) if (w->faces.p[from + t].lay == lay) for (int k = 0; k < 3; k++) PUSH(m, idx, o->tris.p[t].v[k]);
            if (!idx.n) continue;
            Tree *to = first ? o->is : jot_copy(m, as_was);
            if (!first) { jot_push(m, prims, to); w->told->draws++; }
            first = false;
            if (idx.n != o->tris.n * 3) jot_set(m, to, "indices", whole_t(w, weft_whole(f, idx.p, idx.n)));
            if (lay == NO_LAY || AT(w->a->lays, lay).mask.n) continue;
            // Its tangents are the first set's.
            Tree *attributes = jot_there(to, "attributes");
            if (attributes) jot_drop(attributes, "TANGENT");
            if (AT(made, lay) != UINT32_MAX) { jot_set(m, to, "material", whole_t(w, made.p[lay])); continue; }
            Tree *mats = weft_list(f, "materials"), *own = jot_copy(m, AT(*mats, mat).is), *was = jot_there(own, "normalTexture");
            const FineLay *l = &w->a->lays.p[lay];
            GrainDrawn mine;
            const GrainDrawn *d = NULL;
            if (!l->own) d = grain_drawn(shelf, tiles->p[lay]);
            else if (grain_read(m, owns[tiles->p[lay] - GRAIN_OWN].p, owns[tiles->p[lay] - GRAIN_OWN].n, l->own->size, &mine)) d = &mine;
            if (!d) return weft_no(f, "its tile cannot be read");
            if (AT(*normals, lay) == UINT32_MAX) {
                Bytes png = {0};
                if (!normal_of(w, d, &png)) return false;
                normals->p[lay] = (uint32_t)weft_picture(f, &png, jot_fmt(m, "T_Fine_%s_Normal", l->own ? "own" : l->tile), false);
                for (size_t k = 0; k < w->a->lays.n; k++) if (tiles->p[k] == tiles->p[lay]) normals->p[k] = normals->p[lay];
            }
            Tree *n = jot_object(m), *x = jot_object(m), *t = jot_object(m), *by = jot_list(m), *g = weft_in(f, weft_in(f, own, "extras"), "relay_grain");
            jot_set(m, g, "plain", jot_bool(m, true));
            if (was) jot_set(m, g, "normal", was);
            jot_set(m, n, "index", whole_t(w, normals->p[lay]));
            jot_set(m, n, "texCoord", whole_t(w, set));
            jot_set(m, n, "scale", real_t(w, l->strong, 1e3));
            for (int k = 0; k < 2; k++) jot_push(m, by, jot_real(m, 1. / ((double)d->size[k] * l->size)));
            jot_set(m, t, "scale", by);
            jot_set(m, x, "KHR_texture_transform", t);
            jot_set(m, n, "extensions", x);
            jot_set(m, own, "normalTexture", n);
            jot_set(m, own, "name", jot_say(m, "%s_%s", mat_name(f, mat), l->own ? "own" : l->tile));
            known(w, "KHR_texture_transform");
            jot_push(m, mats, own);
            made.p[lay] = (uint32_t)(mats->n - 1);
            jot_set(m, to, "material", whole_t(w, made.p[lay]));
        }
    }
    return true;
}
/// The first set that is free for all that wear a material, or the one its fine tiles had before.
static size_t free_set(Putting *w, uint32_t mat) {
    size_t set = 1;
    uint64_t had;
    if (jot_u64(jot_get(jot_get(jot_get(AT(*weft_list(&w->f, "materials"), mat).is, "extras"), "relay_grain"), "texCoord"), &had) && had && had < 8) return had;
    for (size_t p = 0; p < w->f.parts.n; p++) if (w->f.parts.p[p].mat == mat) while (set < 8 && !jot_none(jot_get(jot_get(w->f.parts.p[p].is, "attributes"), jot_fmt(w->f.m, "TEXCOORD_%zu", set)))) set++;
    return set;
}
static bool says(Putting *w, GrainShelf *shelf) {
    FineFile *f = &w->f;
    Mem *m = f->m;
    const FineLays *lays = &w->a->lays;
    Tree *mats = weft_list(f, "materials");
    const size_t many = mats->n;
    Pngs masks = {0};
    Ids tiles = {0}, normals = {0};
    size_t twice = 0;
    for (size_t i = 0; i < lays->n; i++) {
        Png p = {0};
        Wrong bad;
        if (lays->p[i].mask.n && !png_rgba(m, lays->p[i].mask.p, lays->p[i].mask.n, &p, &bad)) return weft_no(f, "lay %zu: its mask: %s", i + 1, bad.why);
        PUSH(m, masks, p);
        PUSH(m, normals, UINT32_MAX);
        PUSH(m, tiles, 0);
    }
    for (uint32_t mat = 0; mat < many; mat++) {
        const FineOwn *owns[GRAIN_OWNS] = {NULL};
        Bytes own_png[GRAIN_OWNS] = {{0}};
        float strong = 0.f, size = 0.f;
        bool any = false;
        Flags on = {0};
        SIZED(m, on, lays->n);
        FILL(on, 0);
        for (size_t t = 0; t < w->faces.n; t++) if (w->faces.p[t].lay != NO_LAY && AT(f->parts, w->faces.p[t].part).mat == mat) AT(on, w->faces.p[t].lay) = 1;
        for (size_t i = 0; i < lays->n; i++) if (on.p[i]) {
            const FineLay *l = &lays->p[i];
            any = true;
            if (size > 0.f && fabsf(size - (float)l->size) > 1e-4f) return weft_no(f, "%s has tiles of two sizes (%g and %g): a material has one; give one of them a material of its own", mat_name(f, mat), (double)size, l->size);
            size = (float)l->size;
            strong = mostf(strong, (float)l->strong);
            if (!l->own) { tiles.p[i] = (uint32_t)grain_number(l->tile); continue; }
            size_t k = 0;
            while (k < GRAIN_OWNS && owns[k] && owns[k] != l->own) k++;
            if (k == GRAIN_OWNS) return weft_no(f, "%s has more than two tiles of its own", mat_name(f, mat));
            if (!owns[k] && !own_tile(w, l->own, &own_png[k])) return false;
            owns[k] = l->own;
            tiles.p[i] = (uint32_t)(GRAIN_OWN + k);
        }
        if (!any) continue;
        Bytes png = {0};
        if (!picture(w, mat, &tiles, &masks, strong, &png, &twice)) return false;
        const size_t set = free_set(w, mat), at = weft_picture(f, &png, jot_fmt(m, "T_%s_Grain", mat_name(f, mat)), true);
        if (set > 7) return weft_no(f, "%s has eight sets of UVs already", mat_name(f, mat));
        Tree *extras = weft_in(f, mats->p[mat].is, "extras"), *g = jot_object(m);
        Tree *old = jot_there(extras, "relay_grain");
        if (old) {
            PUSH(m, w->told->said, jot_fmt(m, "%s had fine tiles before: these are in their place", mat_name(f, mat)));
            // For plain viewers its tile stood where its own relief had been: that comes back first.
            if (jot_yes(jot_get(old, "plain"))) {
                Tree *relief = jot_there(old, "normal");
                if (relief) jot_set(m, mats->p[mat].is, "normalTexture", relief); else jot_drop(mats->p[mat].is, "normalTexture");
            }
        }
        jot_set(m, g, "metres", jot_real(m, 1. / (double)size));
        jot_set(m, g, "strength", real_t(w, (double)strong, 1e3));
        jot_set(m, g, "library", whole_t(w, GRAIN_LIBRARY));
        jot_set(m, g, "texture", whole_t(w, at));
        jot_set(m, g, "texCoord", whole_t(w, set));
        jot_set(m, g, "rests", jot_bool(m, true));
        if (owns[0]) {
            Tree *l = jot_list(m);
            for (int k = 0; k < GRAIN_OWNS && owns[k]; k++) {
                Tree *o = jot_object(m);
                jot_set(m, o, "texture", whole_t(w, weft_picture(f, &own_png[k], jot_fmt(m, "T_%s_Tile%d", mat_name(f, mat), k + 1), false)));
                jot_set(m, o, "metres", jot_reals32(m, owns[k]->size, 2));
                jot_push(m, l, o);
            }
            jot_set(m, g, "own", l);
        }
        jot_set(m, extras, "relay_grain", g);
        for (size_t p = 0; p < f->parts.n; p++) {
            const FinePart *o = &f->parts.p[p];
            Tree *to = jot_there(o->is, "attributes");
            if (o->mat != mat || !to) continue;
            const char *key = jot_fmt(m, "TEXCOORD_%zu", set);
            for (size_t k = 0; k < set; k++) { const char *low = jot_fmt(m, "TEXCOORD_%zu", k); if (jot_none(jot_get(to, low))) jot_set(m, to, low, k ? jot_copy(m, jot_get(to, "TEXCOORD_0")) : whole_t(w, weft_floats(f, o->uv.p->c, o->uv.n, 2, false))); }
            jot_set(m, to, key, whole_t(w, weft_floats(f, AT(w->at, p).p->c, AT(w->at, p).n, 2, false)));
        }
        if (w->a->plain) {
            const bool folds = !jot_none(jot_get(AT(*mats, mat).is, "normalTexture"));
            if (!plainly(w, mat, set, &tiles, &normals, shelf, own_png)) return false;
            for (size_t i = 0; i < lays->n; i++) if (on.p[i] && lays->p[i].mask.n) PUSH(m, w->told->said, jot_fmt(m, "lay %zu: plain viewers do not show it: it lies by a mask", i + 1));
            if (folds) PUSH(m, w->told->said, jot_fmt(m, "%s: plain viewers have room for one relief, so there the tile stands in for its own normal picture (folds, seams in it); our pictures and Unreal show both", mat_name(f, mat)));
        }
    }
    if (twice > 400) PUSH(m, w->told->said, jot_fmt(m, "parts with different tiles share one place of their UVs (%zu pixels): there the later tile lies on both", twice));
    return true;
}
static bool seams(Putting *w) {
    FineFile *f = &w->f;
    Mem *m = f->m;
    Bytes color = {0}, normal = {0};
    Wrong bad;
    if (!w->a->seams.n) return true;
    if (!weft_thread_png(m, &color, &normal, &bad)) return weft_no(f, "%s", bad.why);
    const size_t c = weft_picture(f, &color, "T_Stitch", false), n = weft_picture(f, &normal, "T_Stitch_Normal", false);
    Tree *mesh = jot_object(m), *prims = jot_list(m), *node = jot_object(m), *nodes = weft_list(f, "nodes"), *meshes = weft_list(f, "meshes"), *mats = weft_list(f, "materials");
    uint64_t which = 0;
    for (size_t i = 0; i < w->a->seams.n; i++) {
        // Those of one colour are one draw.
        FineThreads all = {0};
        bool before = false;
        for (size_t k = 0; k < w->a->seams.n; k++) if (!memcmp(w->a->seams.p[k].color, w->a->seams.p[i].color, sizeof w->a->seams.p[i].color)) { before |= k < i; if (!before) weft_threads(m, &w->a->seams.p[k], &w->tree, w->ways, &all); }
        if (before) continue;
        if (!all.n) return weft_no(f, "stitch %zu: its line is shorter than one stitch", i + 1);
        for (size_t v = 0; v < all.at.n; v++) for (int k = 0; k < 2; k++) { V3 *p = k ? &all.way.p[v] : &all.at.p[v]; *p = v3(p->c[0], p->c[2], -p->c[1]); }
        Tree *mat = jot_object(m), *pbr = jot_object(m), *t = jot_object(m), *q = jot_object(m), *at = jot_object(m), *prim = jot_object(m), *rgba = jot_list(m);
        for (int k = 0; k < 3; k++) jot_push(m, rgba, jot_real(m, round((double)w->a->seams.p[i].color[k] * 1e4) / 1e4));
        jot_push(m, rgba, jot_whole(m, 1));
        jot_set(m, t, "index", whole_t(w, c)); jot_set(m, q, "index", whole_t(w, n));
        jot_set(m, pbr, "baseColorFactor", rgba); jot_set(m, pbr, "baseColorTexture", t);
        jot_set(m, pbr, "metallicFactor", jot_whole(m, 0)); jot_set(m, pbr, "roughnessFactor", jot_real(m, .7));
        jot_set(m, mat, "name", jot_say(m, i ? "Stitches_%zu" : "Stitches", i + 1));
        jot_set(m, mat, "pbrMetallicRoughness", pbr); jot_set(m, mat, "normalTexture", q);
        jot_push(m, mats, mat);
        jot_set(m, at, "POSITION", whole_t(w, weft_floats(f, all.at.p->c, all.at.n, 3, true)));
        jot_set(m, at, "NORMAL", whole_t(w, weft_floats(f, all.way.p->c, all.way.n, 3, false)));
        jot_set(m, at, "TEXCOORD_0", whole_t(w, weft_floats(f, all.uv.p->c, all.uv.n, 2, false)));
        jot_set(m, prim, "attributes", at);
        jot_set(m, prim, "indices", whole_t(w, weft_whole(f, all.corners.p, all.corners.n)));
        jot_set(m, prim, "material", whole_t(w, mats->n - 1));
        jot_push(m, prims, prim);
        w->told->stitches += all.n; w->told->tris += all.corners.n / 3; w->told->draws++;
    }
    jot_set(m, mesh, "name", jot_words(m, jot_t("Stitches")));
    jot_set(m, mesh, "primitives", prims);
    jot_push(m, meshes, mesh);
    jot_set(m, node, "name", jot_words(m, jot_t("Stitches")));
    jot_set(m, node, "mesh", whole_t(w, meshes->n - 1));
    jot_push(m, nodes, node);
    jot_u64(jot_get(f->doc, "scene"), &which);
    Tree *scenes = weft_list(f, "scenes");
    if (which >= scenes->n) return scenes->n == 0 || weft_no(f, "its scene is not in it");
    if (scenes->p[which].is->kind != JSON_OBJECT) return weft_no(f, "its scene is no scene");
    Tree *in = scenes->p[which].is, *roots = jot_there(in, "nodes");
    if (!roots || roots->kind != JSON_LIST) { roots = jot_list(m); jot_set(m, in, "nodes", roots); }
    jot_push(m, roots, whole_t(w, nodes->n - 1));
    return true;
}
/// What has no material gets one, all of it the same, for a tile is said in a material.
static void clothed(Putting *w) {
    FineFile *f = &w->f;
    uint32_t made = UINT32_MAX;
    for (size_t p = 0; p < f->parts.n; p++) {
        FinePart *o = &f->parts.p[p];
        if (o->mat != UINT32_MAX) continue;
        if (made == UINT32_MAX) {
            Tree *mats = weft_list(f, "materials"), *mat = jot_object(f->m);
            jot_set(f->m, mat, "name", jot_words(f->m, jot_t("Bare")));
            jot_push(f->m, mats, mat);
            made = (uint32_t)(mats->n - 1);
        }
        o->mat = made;
        jot_set(f->m, o->is, "material", whole_t(w, made));
    }
}
const char *probe_bound(Mem *m, const Tree *doc, const Bytes *bin, Bytes *out);       // probe/pack.h
const char *weft_put(Mem *m, const uint8_t *glb, size_t n, const FineWish *a, unsigned threads, Bytes *out, FineTold *told) {
    Mem own;
    mem_open(&own);
    Putting w = {.a = a, .threads = threads, .told = told};
    GrainShelf shelf;
    grain_open(&shelf);
    *told = (FineTold){0};
    const char *why = NULL;
    FineTold got = {0};
    w.told = &got;
    bool ok = weft_open(&own, glb, n, &w.f);
    if (ok) {
        gather(&w);
        ok = chosen(&w);
    }
    if (ok && a->lays.n) {
        clothed(&w);
        cut(&w);
        share(w.lie.n, 1, threads, flats, &w);
        joined(&w);
        for (size_t p = 0; p < w.f.parts.n; p++) { V2s at = {0}; SIZED(&own, at, w.f.parts.p[p].at.n); FILL(at, ((V2){{0.f, 0.f}})); PUSH(&own, w.at, at); }
        for (size_t i = 0; i < a->lays.n; i++) PUSH(m, told->laid, ((FineLaid){.tile = a->lays.p[i].own ? "its own" : a->lays.p[i].tile}));
        double none = 0.;
        const char *whose = "";
        for (size_t i = 0; i < w.lie.n; i++) {
            const Laying *l = &w.lie.p[i];
            if (l->lay == NO_LAY) continue;
            FineLaid *o = &AT(told->laid, l->lay);
            o->pieces++; o->area += l->area; o->off += l->area * l->flat.off;
            if (l->flat.none) { none += l->area; whose = mat_name(&w.f, AT(w.f.parts, l->part).mat); }
            // The file has v down.
            for (size_t v = 0; v < l->of.n; v++) AT(AT(w.at, l->part), l->of.p[v]) = (V2){{l->flat.at.p[v].c[0], -l->flat.at.p[v].c[1]}};
        }
        double all = 0.;
        for (size_t i = 0; i < told->laid.n; i++) { FineLaid *o = &told->laid.p[i]; all += o->area; o->off = o->area > 0. ? o->off / o->area : 0.; }
        if (none > .02 * all) ok = weft_no(&w.f, "%.0f%% of %s has UVs without a size (a point or a line): no tile can be laid there; lay out its UVs first", none / all * 100., whose);
    }
    ok = ok && says(&w, &shelf) && seams(&w);
    if (ok) {
        Tree *buffers = weft_list(&w.f, "buffers");
        if (!buffers->n) jot_push(&own, buffers, jot_object(&own));
        jot_set(&own, buffers->p[0].is, "byteLength", jot_whole(&own, (int64_t)w.f.bin.n));
        why = probe_bound(m, w.f.doc, &w.f.bin, out);
        told->bytes = out->n > n ? out->n - n : 0;
        told->stitches = got.stitches; told->tris = got.tris; told->draws = got.draws;
        for (size_t i = 0; i < got.said.n; i++) PUSH(m, told->said, jot_fmt(m, "%s", got.said.p[i]));
    } else why = jot_fmt(m, "%s", w.f.why ? w.f.why : "it cannot be done");
    grain_close(&shelf);
    mem_close(&own);
    return why;
}
