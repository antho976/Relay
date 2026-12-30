// A coat as a game draws it where it is short, and what lies under it where it is long: the skin's own surface so many times over itself, each
// layer farther out along the lie of the hair, with a picture of hairs that lets through more the farther out it is. The C of src/groom/pelt.rs.
// How long the hair is, which way it lies and what colour it has is read off the strands, so it is the coat the strands draw.
#include "groom/strip.h"
#include "base/sort.h"
#include "file/png.h"

enum { LAYERS = 12, TRIS = 96000, SIDE = 1024 };                 // layers on the model itself, triangles in all of them; pixels the picture has a side
#define HIGH_ 3.4f                                              /* farther out than this, in the coat's centimetres, there are strips: layers so far apart are seen as layers */
#define TIMES 15.f                                              /* how many times the picture's hairs go into it */
#define BARE_ 0.12                                              /* a sparser version with less than this of the triangles is painted skin alone */
#define MEAN 0.55f                                              /* how light the picture is as a whole: what is lighter than that has room to be so */

bool groom_is_coat(const Groom *g) { return g->varied && !strcmp(g->kind, "fur") && g->roots.n; }
/// Light goes from one hair to the next, and has more of that colour each time. A pale one gains by it; one that is strong already has its own.
V3 groom_among(V3 c) {
    const float most_ = mostf(mostf(mostf(1e-4f, c.c[0]), c.c[1]), c.c[2]), least_ = mostf(leastf(leastf(leastf(1.f, c.c[0]), c.c[1]), c.c[2]), 0.f);
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = c.c[k] * powf(mostf(c.c[k] / most_, 1e-3f), 0.9f * sq(least_ / most_));
    return o;
}

// ---- the skin a coat grows on, as few triangles as a layer has, each corner once
/// Fewer triangles cut through what is round: each corner goes out as far as the skin stands over the triangles at it, or that would come through
/// the coat as a bald patch.
typedef struct { V3 way; float far; } Over;
LIST(Over, Overs);
typedef struct { const Mesh *s; const Bvh *whole_; Overs out; } Above;
static void over_some(void *of, size_t from, size_t to) {
    static const float ON[7][3] = {{1.f, 1.f, 1.f}, {1.f, 1.f, 0.f}, {0.f, 1.f, 1.f}, {1.f, 0.f, 1.f}, {4.f, 1.f, 1.f}, {1.f, 4.f, 1.f}, {1.f, 1.f, 4.f}};
    const Above *q = of;
    for (size_t t = from; t < to; t++) {
        const uint32_t *v = SPAN(q->s->corners, t * 3, 3);
        const V3 a = AT(q->s->at, v[0]), b = AT(q->s->at, v[1]), c = AT(q->s->at, v[2]), n = cross(sub(b, a), sub(c, a)), up = unit(n);
        float far = 0.f;
        for (int k = 0; k < 7; k++) {
            const float *w = ON[k];
            const V3 p = mul(add(add(mul(a, w[0]), mul(b, w[1])), mul(c, w[2])), 1.f / (w[0] + w[1] + w[2]));
            Near on;
            if (bvh_nearest(q->whole_, p, 0.012f, &on)) far = mostf(far, dot(sub(on.at, p), up));
        }
        AT(q->out, t) = (Over){n, far};
    }
}
void groom_above(Mesh *s, const Bvh *whole_, unsigned threads) {
    Mem own;
    mem_open(&own);
    Above q = {.s = s, .whole_ = whole_};
    V3s up = {0};
    Floats by = {0};
    SIZED(&own, q.out, faces_of(s));
    SIZED(&own, up, s->at.n);
    SIZED(&own, by, s->at.n);
    for (int turn = 0; turn < 2; turn++) {
        share(q.out.n, 64, threads, over_some, &q);
        FILL(up, v3(0.f, 0.f, 0.f));
        FILL(by, 0.f);
        for (size_t t = 0; t < q.out.n; t++) for (size_t k = 0; k < 3; k++) {
            const uint32_t v = AT(s->corners, t * 3 + k);
            AT(up, v) = add(AT(up, v), AT(q.out, t).way);
            AT(by, v) = mostf(AT(by, v), AT(q.out, t).far);
        }
        for (size_t v = 0; v < s->at.n; v++) AT(s->at, v) = add(AT(s->at, v), mul(unit(AT(up, v)), AT(by, v)));
    }
    mem_close(&own);
}
/// The way out at each corner of it.
V3s groom_outward(Mem *m, const Mesh *s) {
    V3s up = {0};
    SIZED(m, up, s->at.n);
    FILL(up, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < faces_of(s); t++) {
        const uint32_t *v = SPAN(s->corners, t * 3, 3);
        const V3 a = AT(s->at, v[0]), n = cross(sub(AT(s->at, v[1]), a), sub(AT(s->at, v[2]), a));
        for (int k = 0; k < 3; k++) AT(up, v[k]) = add(AT(up, v[k]), n);
    }
    for (size_t v = 0; v < up.n; v++) AT(up, v) = unit(AT(up, v));
    // Where the skin of fewer triangles is folded onto itself its ways come to nothing: there the way of one of them.
    for (size_t t = 0; t < faces_of(s); t++) for (int k = 0; k < 3; k++) {
        V3 *is = &AT(up, AT(s->corners, t * 3 + (size_t)k));
        if (!(dot(*is, *is) > .25f)) *is = unit(face_way(s, t));
    }
    return up;
}
static const Ids *slots_of(const Figure *f) {
    const Layer *l = mesh_layer(&f->mesh, "named");
    if (!l || l->data.kind != OF_U32) l = mesh_layer(&f->mesh, "mat");
    return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL;
}
static bool skin_of(Mem *m, const Figure *f, size_t tris, const GroomCardsWith *with, Figure *out) {
    const Words *names = f->named.n ? &f->named : &f->mats;
    const Ids *slots = slots_of(f);
    if (!slots) return false;
    Mem own;
    mem_open(&own);
    Flags furry = {0}, keep = {0};
    bool any = false;
    SIZED(&own, furry, names->n);
    for (size_t i = 0; i < names->n; i++) { AT(furry, i) = !strcmp(AT(*names, i), "Skin") || !strcmp(AT(*names, i), "Head"); any |= AT(furry, i); }
    SIZED(&own, keep, faces_of(&f->mesh));
    for (size_t t = 0; t < keep.n; t++) { const uint32_t s = AT(*slots, t); AT(keep, t) = (!any && f->mats.n == 1) || (s < furry.n && AT(furry, s)); }
    *out = groom_faces(m, f, keep);
    mem_close(&own);
    // Where its own picture has seams is nothing to a layer.
    out->mesh.layers.n = 0;
    if (!faces_of(&out->mesh)) return false;
    if (faces_of(&out->mesh) <= tris) return true;
    mem_open(&own);
    const Bvh whole_ = bvh_new(&own, mesh_tri3s(&own, out->mesh.at, out->mesh.corners), with->threads);
    Figure few;
    if (!with->fewer) give_up("a coat's skin needs what makes a figure of fewer triangles");
    const bool good = with->fewer(with->of, m, out, tris, &few);
    if (good) { *out = few; groom_above(&out->mesh, &whole_, with->threads); }
    mem_close(&own);
    return good;
}

// ---- what a coat is at a corner of the skin
typedef struct { bool is; float much; V3 tone, way; float long_; V3 out[LAYERS + 1]; } Here;
LIST(Here, Heres);
typedef struct { const Groom *g; const GroomCells *boxes; V3s at, up; const Bvh *bare; Heres out; } Asking;
static bool here_at(const Asking *a, V3 p, V3 up, Here *o) {
    enum { MOST = 40, FEW = 14 };
    const Groom *g = a->g;
    const float wide_ = a->boxes->cell;
    GroomFound near[MOST];
    size_t n = 0;
    int32_t b[3];
    cell_key(p, wide_, b);
    for (int i = 0; i < 27; i++) {
        const uint32_t cell = map_get(&a->boxes->at, (uint32_t)(b[0] + i % 3 - 1), (uint32_t)(b[1] + i / 3 % 3 - 1), (uint32_t)(b[2] + i / 9 - 1));
        if (cell == UINT32_MAX) continue;
        const uint32_t *in = heap_at(&a->boxes->in, cell);
        for (size_t k = 0, m = heap_n(&a->boxes->in, cell); k < m; k++) {
            const GroomFound f = {len(sub(AT(g->roots, in[k]).at, p)), in[k]};
            if (!(f.d < wide_)) continue;
            size_t j = n;
            while (j && (rank(near[j - 1].d) > rank(f.d) || (rank(near[j - 1].d) == rank(f.d) && near[j - 1].i > f.i))) j--;
            if (j >= MOST) continue;
            if (n < MOST) n++;
            for (size_t q = n - 1; q > j; q--) near[q] = near[q - 1];
            near[j] = f;
        }
    }
    // Not through a thin ear or from one lip to the other: only hair that grows the way the skin there faces.
    size_t few = 0;
    for (size_t i = 0; i < n && few < FEW; i++) if (dot(v4_way(&AT(g->ground, AT(g->roots, near[i].i).by[0] * g->n)), up) > 0.2f) near[few++] = near[i];
    if (!few) return false;
    *o = (Here){.is = true, .much = 1.f - ease((near[0].d / g->cm - 0.16f) / 0.40f)};
    float all = 0.f;
    for (size_t i = 0; i < few; i++) {
        const GroomRoot *r = &AT(g->roots, near[i].i);
        const float w = 1.f / (near[i].d + 0.2f * g->cm);
        all += w;
        if (near[i].i < g->tones.n) o->tone = add(o->tone, mul(AT(g->tones, near[i].i), w));
        for (int k = 0; k <= LAYERS; k++) {
            const Along x = along_of((float)k / (float)LAYERS, g->n);
            for (int c = 0; c < 3; c++) { const V3 *l = SPAN(g->guides, r->by[c] * g->n, g->n); o->out[k] = add(o->out[k], mul(sub(lerp(l[x.k], l[x.k + 1], x.t), l[0]), w * r->w[c])); }
        }
    }
    for (int k = 0; k <= LAYERS; k++) o->out[k] = mul(o->out[k], 1.f / all);
    const V3 tip = o->out[LAYERS];
    o->long_ = len(tip);
    float high = 0.f;
    for (int k = 0; k <= LAYERS; k++) high = mostf(high, dot(o->out[k], up));
    // What lies along the skin does so in the picture as well: of the way to the tip a layer goes a part, and up it goes evenly.
    const float by = leastf(HIGH_ * g->cm / mostf(high, 1e-6f), 1.f), least_ = 0.08f * g->cm;
    // Strands lie over it: it is their wool, and as high as they are it would be all that is seen of them.
    high = high * mix(0.60f, 0.80f, ease((o->long_ / g->cm - 1.2f) / 3.f));
    o->way = unit(sub(tip, mul(up, dot(tip, up))));
    for (int k = 0; k <= LAYERS; k++) o->out[k] = add(mul(flat_on(o->out[k], up), 0.45f * by), mul(up, least_ * 0.5f + mostf(high * by, least_) * ((float)k / (float)LAYERS)));
    o->tone = g->tones.n ? mul(o->tone, 1.f / all) : g->look.color;
    return true;
}
static void ask_some(void *of, size_t from, size_t to) {
    const Asking *a = of;
    for (size_t i = from; i < to; i++) {
        Here *h = &AT(a->out, i);
        const V3 p = AT(a->at, i);
        Near n;
        *h = (Here){0};
        // Round an eye and a nose there is a rim no hair grows on, narrower than a layer's triangles.
        if (here_at(a, p, AT(a->up, i), h) && a->bare && bvh_nearest(a->bare, p, 0.9f * a->g->cm, &n)) h->much *= ease((len(sub(n.at, p)) / a->g->cm - 0.12f) / 0.34f);
    }
}

// ---- the skin cut in pieces laid flat, on each of which the hair of the picture lies as the coat does
/// at: whose corner each point of them is; uv: where on the picture.
typedef struct { Ids at; V2s uv; Tris tris; } Flat;
LIST(Flat, Flats);
typedef struct { V3 mid, up, way; float area; } Side;
LIST(Side, Sides);
typedef struct { float far; uint32_t t; } Next;
LIST(Next, Nexts);
static bool sooner(Next a, Next b) { return rank(a.far) != rank(b.far) ? rank(a.far) < rank(b.far) : a.t < b.t; }
static void heap_put(Mem *m, Nexts *h, Next x) {
    PUSH(m, *h, x);
    size_t i = h->n - 1;
    for (; i && sooner(x, AT(*h, (i - 1) / 2)); i = (i - 1) / 2) AT(*h, i) = AT(*h, (i - 1) / 2);
    AT(*h, i) = x;
}
static Next heap_take(Nexts *h) {
    const Next top = AT(*h, 0), x = AT(*h, h->n - 1);
    h->n--;
    size_t i = 0;
    while (2 * i + 1 < h->n) {
        size_t k = 2 * i + 1;
        if (k + 1 < h->n && sooner(AT(*h, k + 1), AT(*h, k))) k++;
        if (!sooner(AT(*h, k), x)) break;
        AT(*h, i) = AT(*h, k);
        i = k;
    }
    if (h->n) AT(*h, i) = x;
    return top;
}
typedef struct { uint32_t col; float by; } Entry;
LIST(Entry, Entries);
static double sum_of(const float *a, const float *b, size_t n) { double s = -0.; for (size_t i = 0; i < n; i++) s += (double)a[i] * (double)b[i]; return s; }
/// What times a table of few numbers gives those wanted, but for a number added to all: by steps each across all before it.
static void solved(Mem *m, const Entries *e, const Ids *from, const float *want, size_t n, float *x) {
    Floats room = {0};
    SIZED(m, room, n * 5);
    float *own = room.p, *r = own + n, *z = r + n, *p = z + n, *q = p + n;
    for (size_t i = 0; i < n; i++) {
        float d = 1.f;
        for (size_t k = AT(*from, i); k < AT(*from, i + 1); k++) if (AT(*e, k).col == i) { d = AT(*e, k).by; break; }
        own[i] = mostf(d, 1e-9f);
        x[i] = 0.f;
        r[i] = want[i];
        p[i] = z[i] = r[i] / own[i];
    }
    double was = sum_of(r, z, n);
    const double first = was;
    for (size_t t = 0; t < least_of(4 * n, 600); t++) {
        if (was <= 1e-10 * most(first, 1e-20)) break;
        for (size_t i = 0; i < n; i++) {
            float s = -0.f;
            const size_t many = AT(*from, i + 1) - AT(*from, i);
            const Entry *row = SPAN(*e, AT(*from, i), many);
            for (size_t k = 0; k < many; k++) s += p[row[k].col] * row[k].by;
            q[i] = s;
        }
        // Where next to nothing is wanted only the number added to all is left of p, which the table takes to nothing: along it there is no end, and then no number.
        const double much = sum_of(p, q, n);
        double all = 0.;
        for (size_t i = 0; i < n; i++) all += (double)p[i] * (double)p[i] * (double)own[i];
        if (!(much > 1e-7 * all)) break;
        const float by = (float)(was / most(much, 1e-30));
        for (size_t i = 0; i < n; i++) { x[i] += by * p[i]; r[i] -= by * q[i]; z[i] = r[i] / own[i]; }
        const double now = sum_of(r, z, n);
        const float on = (float)(now / was);
        for (size_t i = 0; i < n; i++) p[i] = z[i] + on * p[i];
        was = now;
    }
    float mid = -0.f;
    for (size_t i = 0; i < n; i++) mid += x[i];
    mid = mid / (float)most_of(n, 1);
    for (size_t i = 0; i < n; i++) x[i] -= mid;
}
typedef struct { Mem *m; const V3s *at; const Tris *tris; const Sides *each; const Floats *size; uint32_t seed; GroomHeaps in; Flats out; } Flattening;
static void flatten(void *of, size_t first, size_t last) {
    const Flattening *a = of;
    for (size_t p = first; p < last; p++) {
        Mem own;
        mem_open(&own);
        Flat o = {0};
        Map3 to = {0};
        const uint32_t *piece = heap_at(&a->in, p);
        const size_t faces = heap_n(&a->in, p);
        for (size_t i = 0; i < faces; i++) {
            Tri t;
            for (int k = 0; k < 3; k++) {
                const uint32_t v = AT(*a->tris, piece[i]).v[k];
                uint32_t mine = map_get(&to, v, 0, 0);
                if (mine == UINT32_MAX) { mine = (uint32_t)o.at.n; map_set(&own, &to, v, 0, 0, mine); PUSH(a->m, o.at, v); }
                t.v[k] = mine;
            }
            PUSH(a->m, o.tris, t);
        }
        // The shape whose slopes come nearest to those wanted: across the hair one way, along it the other.
        const size_t n = o.at.n;
        Floats want = {0}, uv = {0};
        SIZED(&own, want, n * 2);
        SIZED(&own, uv, n * 2);
        FILL(want, 0.f);
        Keyeds order = {0}, spare = {0};
        Floats by = {0};
        for (size_t f = 0; f < faces; f++) {
            const Side *s = &AT(*a->each, piece[f]);
            if (s->area < 1e-12f) continue;
            const uint32_t *t = AT(o.tris, f).v;
            V3 q[3], slope[3];
            float size = -0.f;
            for (int k = 0; k < 3; k++) { q[k] = AT(*a->at, AT(o.at, t[k])); size += AT(*a->size, AT(o.at, t[k])); }
            size = size / 3.f;
            for (int k = 0; k < 3; k++) slope[k] = mul(cross(s->up, sub(q[(k + 2) % 3], q[(k + 1) % 3])), 0.5f / s->area);
            const V3 side = cross(s->way, s->up);
            for (int i = 0; i < 3; i++) {
                AT(want, t[i]) += s->area * dot(slope[i], side) / size;
                AT(want, n + t[i]) += s->area * dot(slope[i], s->way) / size;
                for (int j = 0; j < 3; j++) { PUSH(&own, order, (Keyed){(uint64_t)t[i] << 32 | t[j], (uint32_t)by.n}); PUSH(&own, by, s->area * dot(slope[i], slope[j])); }
            }
        }
        sort_keyed(&own, &order, &spare, 1);
        Entries rows = {0};
        Ids from = {0};
        for (size_t i = 0, k = 0; i < n; i++) {
            PUSH(&own, from, (uint32_t)rows.n);
            while (k < order.n && AT(order, k).key >> 32 == i) {
                const uint64_t key = AT(order, k).key;
                float s = 0.f;
                for (; k < order.n && AT(order, k).key == key; k++) s += AT(by, AT(order, k).v);
                PUSH(&own, rows, (Entry){(uint32_t)key, s});
            }
        }
        PUSH(&own, from, (uint32_t)rows.n);
        for (size_t k = 0; k < 2; k++) solved(&own, &rows, &from, SPAN(want, k * n, n), n, SPAN(uv, k * n, n));
        // Each from a place of its own in the picture.
        const float at[2] = {luck_of(a->seed, (uint32_t)p, 141), luck_of(a->seed, (uint32_t)p, 142)};
        for (size_t i = 0; i < n; i++) PUSH(a->m, o.uv, (V2){{AT(uv, i) + at[0], AT(uv, n + i) + at[1]}});
        AT(a->out, p) = o;
        mem_close(&own);
    }
}
/// Laid flat piece by piece: down the picture along the hair, and as large as the hair there is long.
static Flat flat_of(Mem *m, const V3s *at, const Tris *tris, const V3s *way, const Floats *size, float cm, uint32_t seed, unsigned threads) {
    Mem own;
    mem_open(&own);
    Sides each = {0};
    Map3 edges = {0};
    Ids beside = {0};                                            // of the triangles at each edge, from corner to corner
    uint32_t many = 0;
    SIZED(&own, each, tris->n);
    for (size_t i = 0; i < tris->n; i++) {
        const uint32_t *t = AT(*tris, i).v;
        const V3 a = AT(*at, t[0]), b = AT(*at, t[1]), c = AT(*at, t[2]), n = cross(sub(b, a), sub(c, a)), up = unit(n);
        V3 w = {{0.f, 0.f, 0.f}};
        for (int k = 0; k < 3; k++) w = add(w, AT(*way, t[k]));
        AT(each, i) = (Side){mul(add(add(a, b), c), 1.f / 3.f), up, unit(sub(w, mul(up, dot(w, up)))), len(n) / 2.f};
        for (int k = 0; k < 3; k++) {
            const uint32_t x = t[k], y = t[(k + 1) % 3], lo = x < y ? x : y, hi = x < y ? y : x;
            uint32_t e = map_get(&edges, lo, hi, 0);
            if (e == UINT32_MAX) { e = many++; map_set(&own, &edges, lo, hi, 0, e); }
            PUSH(&own, beside, e);
        }
    }
    const GroomHeaps at_edge = groom_heaps(&own, beside, many);
    // Each piece grows from one place as far as the hair goes one way.
    Ids of = {0}, piece = {0}, pieces = {0};
    Keyeds order = {0}, spare = {0};
    SIZED(&own, of, tris->n);
    FILL(of, UINT32_MAX);
    for (uint32_t i = 0; i < tris->n; i++) PUSH(&own, order, (Keyed){key_of(luck_of(seed, i, 140)), i});
    sort_keyed(&own, &order, &spare, threads);
    Nexts next = {0};
    PUSH(&own, pieces, 0);
    for (size_t s = 0; s < order.n; s++) {
        if (AT(of, AT(order, s).v) != UINT32_MAX) continue;
        next.n = 0;
        heap_put(&own, &next, (Next){0.f, AT(order, s).v});
        while (next.n) {
            const Next x = heap_take(&next);
            if (AT(of, x.t) != UINT32_MAX) continue;
            AT(of, x.t) = (uint32_t)pieces.n - 1;
            PUSH(&own, piece, x.t);
            const Side *mine = &AT(each, x.t);
            for (int k = 0; k < 3; k++) {
                const uint32_t e = AT(beside, x.t * 3 + (uint32_t)k), *in = heap_at(&at_edge, e);
                for (size_t j = 0, n = heap_n(&at_edge, e); j < n; j++) {
                    const uint32_t o = in[j] / 3;
                    if (AT(of, o) != UINT32_MAX) continue;
                    const Side *other = &AT(each, o);
                    const float turn = 1.f - withinf(dot(mine->way, other->way), -1.f, 1.f), bend = 1.f - withinf(dot(mine->up, other->up), -1.f, 1.f);
                    const float far = x.far + len(sub(mine->mid, other->mid)) + cm * (60.f * turn + 8.f * bend);
                    if (far < 17.f * cm) heap_put(&own, &next, (Next){far, o});
                }
            }
        }
        PUSH(&own, pieces, (uint32_t)piece.n);
    }
    Flattening a = {.m = &own, .at = at, .tris = tris, .each = &each, .size = size, .seed = seed, .in = {pieces, piece}};
    SIZED(&own, a.out, pieces.n - 1);
    share(a.out.n, 4, threads, flatten, &a);
    Flat out = {0};
    for (size_t i = 0; i < a.out.n; i++) {
        const Flat *f = &AT(a.out, i);
        const uint32_t n = (uint32_t)out.at.n;
        for (size_t k = 0; k < f->at.n; k++) { PUSH(m, out.at, AT(f->at, k)); PUSH(m, out.uv, AT(f->uv, k)); }
        for (size_t k = 0; k < f->tris.n; k++) { const uint32_t *t = AT(f->tris, k).v; PUSH(m, out.tris, (Tri){{t[0] + n, t[1] + n, t[2] + n}}); }
    }
    mem_close(&own);
    return out;
}

// ---- the picture of the hair of every coat, the same on all four sides: how light each hair is, and how high it is there. Hairs run down it
//      from the root, a few to a point.
static GroomPics picture(Mem *m, uint32_t seed) {
    Mem own;
    mem_open(&own);
    const int32_t n = SIDE;
    const float side = (float)SIDE, long_ = side / TIMES;
    Floats high = {0}, light = {0};
    SIZED(&own, high, SIDE * SIDE);
    SIZED(&own, light, SIDE * SIDE);
    const int32_t cells = to_i32(TIMES * 1.6f);
    const float cell = side / (float)cells;
    for (uint32_t i = 0; i < 46000; i++) {
#define OWN(k) luck_of(seed, i, k)
        const float x = OWN(1) * side, y = OWN(2) * side;
        // The lock it is of: nearest of a few strewn about, over the picture's edges.
        float near = FLT_MAX, mid = 0.f;
        uint32_t lock = 0;
        const int32_t c[2] = {to_i32(x / cell), to_i32(y / cell)};
        for (int32_t d = 0; d < 9; d++) {
            const int32_t q[2] = {c[0] + d % 3 - 1, c[1] + d / 3 - 1};
            const uint32_t id = (uint32_t)(rest(q[0], cells) + rest(q[1], cells) * cells);
            const float at[2] = {((float)q[0] + luck_of(seed, id, 11)) * cell, ((float)q[1] + luck_of(seed, id, 12)) * cell}, far = hypotf(at[0] - x, 0.55f * (at[1] - y));
            if (far < near) { near = far; mid = at[0]; lock = id; }
        }
#define OF(k) luck_of(seed, lock, k)
        const float l = long_ * mix(0.75f, 1.6f, OWN(3)) * mix(0.8f, 1.2f, OF(13)), aside = 0.62f * (mid - x) + long_ * (0.16f * (OWN(4) - 0.5f) + 0.34f * (OF(14) - 0.5f));
        const float tall = mix(0.42f, 1.f, powf(OWN(5), 1.3f)) * mix(0.55f, 1.f, OF(15)), shade = mix(0.62f, 1.16f, OWN(6)) * mix(0.60f, 1.20f, OF(16)), half = mix(1.0f, 1.75f, OWN(7));
        for (int32_t s = 0; s <= to_i32(l); s++) {
            const float t = (float)s / l, px = x + aside * t * t, wide_ = half * (1.f - 0.85f * (t * t * t)) * mix(0.6f, 1.f, ease(t * 4.f));
            // It comes up out of the coat, and its tip is the highest of it.
            const float up = tall * mix(0.10f, 1.f, powf(t, 0.8f));
            const size_t row = (size_t)rest(to_i32(floorf(y + (float)s)), n) * SIDE;
            for (int32_t q = to_i32(floorf(px - wide_)); q <= to_i32(ceilf(px + wide_)); q++) {
                const float off = fabsf((float)q + 0.5f - px) / mostf(wide_, 0.3f);
                if (off > 1.15f) continue;
                const float h = up * (1.f - 0.30f * off * off);
                const size_t at = row + (size_t)rest(q, n);
                if (h > AT(high, at)) { AT(high, at) = h; AT(light, at) = shade * mix(0.62f, 1.06f, t) * (1.f - 0.28f * off * off); }
            }
        }
    }
    float mean = -0.f;
    for (size_t i = 0; i < light.n; i++) mean += AT(light, i);
    mean = mean / (float)light.n;
    Bytes color = {0}, orm = {0}, flat = {0};
    SIZED(&own, color, light.n * 4);
    SIZED(&own, orm, light.n * 3);
    for (size_t i = 0; i < light.n; i++) {
        uint8_t *c = color.p + i * 4, *o = orm.p + i * 3;
        c[0] = c[1] = c[2] = byte_of(seen_of(AT(light, i) / mean * MEAN));
        c[3] = byte_of(0.5f + 0.5f * AT(high, i));
        // Light deep in it, how rough, and no metal.
        o[0] = byte_of(mix(0.45f, 1.f, AT(high, i)));
        o[1] = byte_of(0.84f + 0.2f * (AT(light, i) / mean - 1.f));
        o[2] = 0;
    }
    for (int i = 0; i < 16; i++) { PUSH(&own, flat, 128); PUSH(&own, flat, 128); PUSH(&own, flat, 255); }
    GroomPics out = {0};
    SIZED(m, out, 3);
    for (uint32_t k = 0; k < 3; k++) { out.p[k] = (GroomPic){.is = k}; }
    groom_png(m, color.p, SIDE, PNG_RGBA, &out.p[0].png);
    groom_png(m, flat.p, 4, PNG_RGB, &out.p[1].png);
    groom_png(m, orm.p, SIDE, PNG_RGB, &out.p[2].png);
    mem_close(&own);
    return out;
}

// ---- the layers
static double ten_thousandth(float x) { return round((double)x * 1e4) / 1e4; }
static Json material_of(Mem *m, const char *mat, float top) {
    JsonOut o = json_out(m, false);
#define KEY(k) json_key(&o, k)
#define REAL(k, x) do { KEY(k); json_real(&o, x); } while (0)
#define OPEN(k) do { KEY(k); json_open(&o, '{'); } while (0)
    json_open(&o, '{');
    KEY("name");
    json_say(&o, mat);
    KEY("alphaMode");
    json_say(&o, "MASK");
    REAL("alphaCutoff", 0.5);
    KEY("doubleSided");
    json_word(&o, "false");
    OPEN("pbrMetallicRoughness");
    KEY("baseColorFactor");
    json_open(&o, '[');
    for (int k = 0; k < 3; k++) json_real(&o, ten_thousandth(top));
    json_real(&o, 1.);
    json_close(&o, ']');
    REAL("metallicFactor", 1.);
    REAL("roughnessFactor", 1.);
    json_close(&o, '}');
    // Rough all over: a smooth skin's shine on it would be a film of milk.
    OPEN("extensions");
    OPEN("KHR_materials_specular");
    REAL("specularFactor", 0.2);
    json_close(&o, '}');
    json_close(&o, '}');
    OPEN("extras");
    OPEN("relay");
    OPEN("fur");
    KEY("layers");
    json_whole(&o, LAYERS);
    for (int k = 0; k < 4; k++) json_close(&o, '}');
    Json out;
    JsonWrong w;
    if (!json_read(m, o.to.p, o.to.n, &out, &w)) give_up(w.why);
    return out;
}
static void layered(Mem *m, const Groom *g, const Figure *f, const Bvh *bare, double tris, double share_, const GroomCardsWith *with, float *top, GroomPiece *p) {
    if (share_ < BARE_) return;
    Mem own;
    mem_open(&own);
    // Half of what is left out is layers, half is triangles of each.
    const size_t layers = between(place(round((double)LAYERS * sqrt(share_ * tris / (double)TRIS))), 3, LAYERS);
    Figure s;
    if (!skin_of(&own, f, place(share_ * tris / (double)layers), with, &s)) { mem_close(&own); return; }
    const V3s at = s.mesh.at;
    V3s up = groom_outward(&own, &s.mesh), way = {0}, places = {0};
    SIZED(&own, places, g->roots.n);
    for (size_t i = 0; i < g->roots.n; i++) AT(places, i) = AT(g->roots, i).at;
    const GroomCells boxes = groom_cells(&own, places.p, places.n, 1.3f * g->cm);
    Asking a = {.g = g, .boxes = &boxes, .at = at, .up = up, .bare = bare};
    SIZED(&own, a.out, at.n);
    share(at.n, 32, with->threads, ask_some, &a);
    Tris some = {0};
    for (size_t t = 0; t < faces_of(&s.mesh); t++) {
        const uint32_t *v = SPAN(s.mesh.corners, t * 3, 3);
        bool any = false;
        for (int k = 0; k < 3; k++) any |= AT(a.out, v[k]).is && AT(a.out, v[k]).much > 0.f;
        if (any) PUSH(&own, some, (Tri){{v[0], v[1], v[2]}});
    }
    Floats size = {0};
    for (size_t v = 0; v < at.n; v++) {
        const Here *h = &AT(a.out, v);
        PUSH(&own, way, h->is ? h->way : v3(0.f, 1e-3f, 0.f));
        // As long as half of a hair is seen of it, the rest under the next.
        PUSH(&own, size, TIMES * withinf(h->is ? 0.45f * h->long_ : 0.6f * g->cm, 0.60f * g->cm, 1.5f * g->cm));
    }
    const Flat laid = flat_of(&own, &at, &some, &way, &size, g->cm, g->seed, with->threads);
    for (size_t k = 0; k < layers; k++) {
        const float t = ((float)k + 0.35f) / ((float)layers - 0.35f), x = t * (float)LAYERS, deep = mix(0.48f, 1.04f, powf(t, 0.8f)) / MEAN;
        const size_t j = least_of(place((double)x), LAYERS - 1);
        const uint32_t from = (uint32_t)p->at.n;
        for (size_t i = 0; i < laid.at.n; i++) {
            const uint32_t v = AT(laid.at, i);
            const Here *h = &AT(a.out, v);
            PUSH(m, p->at, add(AT(at, v), h->is ? lerp(h->out[j], h->out[j + 1], x - (float)j) : v3(0.f, 0.f, 0.f)));
            PUSH(m, p->up, AT(up, v));
            PUSH(m, p->side, unit(cross(AT(way, v), AT(up, v))));
            PUSH(m, p->uv, AT(laid.uv, i));
            PUSH(m, p->hang, AT(s.skin, v));
            // It ends where no hair grows: the layers get thinner one after the other from the outmost in.
            const float much = h->is ? h->much : 0.f, cut = 1.f - much * (1.f - t);
            const V3 c = mul(groom_among(h->is ? h->tone : g->look.color), deep);
            for (int q = 0; q < 3; q++) *top = mostf(*top, c.c[q]);
            PUSH(m, p->tone, (V4){{c.c[0], c.c[1], c.c[2], much <= 0.f ? 0.f : 0.5f / (0.5f + 0.5f * cut)}});
        }
        for (size_t i = 0; i < laid.tris.n; i++) { const uint32_t *v = AT(laid.tris, i).v; PUSH(m, p->tris, (Tri){{v[0] + from, v[1] + from, v[2] + from}}); }
    }
    const uint32_t many = (uint32_t)laid.at.n;
    const GroomHeaps spots = groom_heaps(&own, laid.at, at.n);
    for (size_t q = 0; q < s.morphs.n; q++) {
        const Morph *mine = &AT(s.morphs, q);
        size_t shape = 0;
        while (shape < f->morphs.n && strcmp(AT(f->morphs, shape).name, mine->name)) shape++;
        if (shape == f->morphs.n) shape = q;
        for (size_t i = 0; i < mine->moves.n; i++) {
            const Move *d = &AT(mine->moves, i);
            if (d->v >= at.n) continue;
            const uint32_t *in = heap_at(&spots, d->v);
            for (size_t j = 0, n = heap_n(&spots, d->v); j < n; j++) for (uint32_t k = 0; k < layers; k++) PUSH(m, p->stir, (GroomStirred){(uint32_t)shape, in[j] + k * many, d->by});
        }
    }
    mem_close(&own);
}
bool groom_pelt(Mem *m, const Groom *g, const Figure *f, const char *mat, Reals lods, const GroomCardsWith *with, GroomCards *out) {
    if (!groom_is_coat(g) || g->own.n) return false;
    const Words *names = f->named.n ? &f->named : &f->mats;
    const Ids *slots = slots_of(f);
    if (!slots) return false;
    const double tris = g->tris.is ? (double)g->tris.v * LAYERED : (double)TRIS;
    Mem own;
    mem_open(&own);
    Tri3s rims = {0};
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        const uint32_t s = AT(*slots, t);
        if (s >= names->n || (strcmp(AT(*names, s), "Eye") && strcmp(AT(*names, s), "Nose"))) continue;
        const uint32_t *v = SPAN(f->mesh.corners, AT(f->mesh.from, t), 3);
        PUSH(&own, rims, (Tri3){{AT(f->mesh.at, v[0]), AT(f->mesh.at, v[1]), AT(f->mesh.at, v[2])}});
    }
    Bvh bare = {0};
    if (rims.n) bare = bvh_new(&own, rims, with->threads);
    float top = 1e-3f;
    *out = (GroomCards){.mat = mat, .size = SIDE, .drawings = 1};
    for (size_t i = 0; i <= lods.n; i++) {
        GroomPiece p = {0};
        layered(m, g, f, rims.n ? &bare : NULL, tris, i ? AT(lods, i - 1) : 1., with, &top, &p);
        PUSH(m, out->lods, p);
    }
    mem_close(&own);
    if (!AT(out->lods, 0).tris.n) return false;
    top = leastf(top, 1.f);
    for (size_t i = 0; i < out->lods.n; i++) {
        V4s *tone = &AT(out->lods, i).tone;
        for (size_t k = 0; k < tone->n; k++) for (int c = 0; c < 3; c++) AT(*tone, k).c[c] = leastf(AT(*tone, k).c[c] / top, 1.f);
    }
    out->files = picture(m, 5);
    out->said = material_of(m, mat, top);
    return true;
}
