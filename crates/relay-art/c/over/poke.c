// What comes through what as a dressed body moves: skin through a shirt, a shirt through the jacket over it. src/rig/poke.rs in C.
#include "over/in.h"

// Lengths are those of a person: a body has them by its own size (dress_size).
#define DEEP 0.06f                                           // further than this under a garment nothing is covered by it
#define THIN 0.002f                                          // what is through by less than this does not show: a thread's thickness
/// Less of it than this, square centimetres, nobody sees: of a garment through another, which has a colour of its own, and of skin, of which there
/// is some beside every edge.
static const float SEEN[2] = {0.8f, 1.6f};
enum { TIMES = 16 };                                         // poses of a clip that are looked at
#define BESIDE 0.035f                                        // what came through a plate this near its edge looks like what one sees beside it
#define NAMED (1u << 31)                                     // marks a material as one of the figure's `named`, not of `mats`

/// What a face is of: a part and its material.
typedef struct { uint32_t part, mat; } Which;
typedef struct { const Figure *f; Ids part, mats, named; } Naming;
static Naming naming(const Figure *f) { return (Naming){f, dress_layer(&f->mesh, "part"), dress_layer(&f->mesh, "mat"), f->named.n ? dress_layer(&f->mesh, "named") : (Ids){0}}; }
// A painted figure has one material for all: the body's own are kept beside it.
static Which which_of(const Naming *n, size_t t) { return (Which){n->part.n ? AT(n->part, t) : 0, n->named.n ? AT(n->named, t) | NAMED : AT(n->mats, t)}; }
static const char *name_of(const Naming *n, Which w) {
    if (w.part < n->f->parts.n && n->f->parts.p[w.part][0]) return n->f->parts.p[w.part];
    const Words *l = w.mat & NAMED ? &n->f->named : &n->f->mats;
    uint32_t i = w.mat & ~NAMED;
    return i < l->n ? l->p[i] : "";
}
static uint64_t which_key(Which w) { return (uint64_t)w.part << 32 | w.mat; }
/// A garment or a plate's part, and what came through it, in order.
typedef struct { uint32_t of; Which by; } Pair;
static int pair_cmp(const Pair *a, const Pair *b) { return a->of != b->of ? (a->of > b->of) - (a->of < b->of) : (which_key(a->by) > which_key(b->by)) - (which_key(a->by) < which_key(b->by)); }
static int by_pair(const void *a, const void *b) { return pair_cmp(a, b); }

static Poke poke_at(Mem *m, const Figure *f, const Clip *c, size_t i, uint32_t v) {
    V3 at = rig_there(m, f, AT(c->frames, i), v);
    for (int k = 0; k < 3; k++) at.c[k] = cm_round(at.c[k]);
    return (Poke){.time = cm_round((float)i / c->fps), .bone = AT(f->joints, AT(f->skin, v).c[0].bone).name, .at = at};
}
static float tenth(float x) { return roundf(x) / 10.f; }

// ---- faces that can go
typedef struct { const Tris *tris; const V3s *at; const Bvh *tree; const Tris *over; const Ids *which; const Ids *worn; const Ids *part, *whose; Ids left; Flags came, stays; float k; } Burying;
static void bury_some(void *of, size_t from, size_t to) {
    Burying *w = of;
    float k = w->k;
    for (size_t i = from; i < to; i++) {
        uint32_t t = AT(w->left, i);
        Tri3 f = tri_at(*w->at, AT(*w->tris, t));
        V3 n = unit(side_out(&f)), mid = middle3(&f);
        // By its corners too: a large one is often only partly out.
        V3 p[4] = {mid, mul(add(f.p[0], mid), 0.5f), mul(add(f.p[1], mid), 0.5f), mul(add(f.p[2], mid), 0.5f)};
        bool through = false, stays = true;
        for (int q = 0; stays && q < 4; q++) {
            Hit h;
            // What was put on after the cloth, a button on a coat, lies on it and not under it. The body is part 0.
            #define SAME(h) (AT(*w->which, h.tri) > AT(*w->worn, t) / 2 && (!w->part->n || AT(*w->whose, h.tri) > AT(*w->part, t)) && dot(n, unit(side_out(&AT(w->tree->tris, h.tri)))) > 0.f)
            if (bvh_ray(w->tree, add(p[q], mul(n, 1e-4f * k)), n, 0.15f * k, &h) && SAME(h)) continue;
            if (bvh_ray(w->tree, p[q], mul(n, -1.f), 0.05f * k, &h) && SAME(h)) through = true; else stays = false;
        }
        AT(w->stays, i) = stays;
        if (through) AT(w->came, i) = 1;
    }
}
Ids poke_buried(Mem *m, const Figure *f, const Clip *clips, size_t many, unsigned threads) {
    Ids none = {0}, worn = dress_layer(&f->mesh, "worn"), swing = dress_layer(&f->mesh, "swing"), part = dress_layer(&f->mesh, "part"), whose = {0};
    if (!worn.n || !swing.n) return none;
    Pose g = rig_stands(m, f);
    Words names = moved_plains(m, f);
    float hips = -0.f;
    size_t legs = 0;
    for (size_t j = 0; j < names.n; j++) if (begins(names.p[j], "thigh_")) { hips += AT(g, j).t.c[2]; legs++; }
    if (!legs) return none;
    float k = dress_size(m, f), low = hips / (float)legs - 0.1f * k, top = -FLT_MAX;
    Tris tris = dress_tris(m, &f->mesh), over = {0};
    Ids which = {0};
    uint32_t outer = 0;
    for (size_t t = 0; t < tris.n; t++) if (AT(swing, t) > 0 && AT(worn, t) > 0 && worn.p[t] % 2 == 0) {
        PUSH(m, which, worn.p[t] / 2);
        PUSH(m, whose, part.n ? AT(part, t) : 0);
        PUSH(m, over, tris.p[t]);
        // What is put on after it, a shawl over a dress, is not under it however near it lies.
        outer = high_of(outer, worn.p[t] / 2);
        for (int i = 0; i < 3; i++) top = mostf(top, AT(f->mesh.at, tris.p[t].v[i]).c[2]);
    }
    // A hand on a hip goes into a coat's side for a moment, and is not under it.
    Flags hand = {0};
    SIZED(m, hand, names.n);
    for (size_t j = 0; j < hand.n; j++) { size_t p = f->joints.p[j].parent; hand.p[j] = begins(names.p[j], "hand_") || (p != NO_BONE && AT(hand, p)); }
    Burying w = {.tris = &tris, .over = &over, .which = &which, .worn = &worn, .part = &part, .whose = &whose, .k = k};
    for (size_t t = 0; t < tris.n; t++) {
        if (swing.p[t] != 0 || worn.p[t] / 2 >= outer) continue;
        bool of_hand = false, in = true;
        for (int i = 0; i < 3; i++) {
            const Hang *h = &AT(f->skin, tris.p[t].v[i]);
            float s = -0.f, z = AT(f->mesh.at, tris.p[t].v[i]).c[2];
            for (int q = 0; q < HANGS; q++) if (AT(hand, h->c[q].bone)) s += h->c[q].by;
            of_hand |= s > 0.5f;
            in = in && low <= z && z < top;
        }
        if (!of_hand && in) PUSH(m, w.left, (uint32_t)t);
    }
    ZEROES(m, w.came, w.left.n);
    SIZED(m, w.stays, w.left.n);
    for (size_t c = 0; c < many; c++) {
        size_t step = every_of(clips[c].frames.n, TIMES);
        for (size_t i = 0; i < clips[c].frames.n; i += step) {
            if (!w.left.n) return none;
            Mem own;
            mem_open(&own);
            V3s at = rig_posed(&own, f, clips[c].frames.p[i], (Floats){0}, threads);
            Bvh tree = tree_of(&own, at, over, threads);
            w.at = &at;
            w.tree = &tree;
            share(w.left.n, 128, threads, bury_some, &w);
            size_t n = 0;
            for (size_t q = 0; q < w.left.n; q++) if (w.stays.p[q]) { w.left.p[n] = w.left.p[q]; w.came.p[n++] = w.came.p[q]; }
            w.left.n = w.came.n = w.stays.n = n;
            mem_close(&own);
        }
    }
    Ids o = {0};
    for (size_t q = 0; q < w.left.n; q++) if (w.came.p[q]) PUSH(m, o, w.left.p[q]);
    return o;
}

Ats poke_stops(Mem *m, size_t n) {
    size_t far = every_of(n, TIMES);
    Ats o = {0};
    for (size_t i = 0; i < n; i += far > 5 ? far / 2 : far) PUSH(m, o, i);
    return o;
}

PokeBare poke_begun(Mem *m, const Figure *f, const LookWorn *w) {
    PokeBare o = {.w = w, .worn = dress_layer(&f->mesh, "worn"), .swing = dress_layer(&f->mesh, "swing"), .k = dress_size(m, f)};
    // By garment, and whether it is skin that came through it.
    ZEROES(m, o.most_, w->swings.n * 2);
    SIZED(m, o.here, w->swings.n * 2);
    return o;
}
void poke_side(PokeBare *b, const LookSight *o) {
    FILL(b->here, 0.f);
    for (size_t i = 0; i < o->through.n; i++) AT(b->here, o->through.p[i].garment * 2 + (AT(b->worn, o->through.p[i].worst) == 0)) += o->through.p[i].area;
    for (size_t i = 0; i < b->here.n; i++) b->most_.p[i] = mostf(b->most_.p[i], b->here.p[i]);
}
float poke_much(const PokeBare *b) {
    const float k = b->k;
    float sum = -0.f;
    for (size_t i = 0; i < b->most_.n; i++) {
        // One that nothing came through is not among them.
        if (!(b->most_.p[i] * 1e4f >= SEEN[i % 2] * k * k) || b->most_.p[i] == 0.f) continue;
        const size_t first = seem_first(b->w, (uint32_t)(i / 2));
        if (b->swing.n && first != NO_BONE && AT(b->swing, first) > 0) continue;
        sum += b->most_.p[i];
    }
    return sum;
}
float poke_bare(Mem *m, const Figure *f, const LookWorn *w, const LookSide *sides, size_t many, V3s at) {
    if (!dress_layer(&f->mesh, "worn").n) return 0.f;
    PokeBare b = poke_begun(m, f, w);
    for (size_t s = 0; s < many; s++) {
        Mem own;
        mem_open(&own);
        LookSight o = seem_from(&own, w, at, &sides[s], false);
        poke_side(&b, &o);
        mem_close(&own);
    }
    return poke_much(&b);
}

// ---- armour
/// A point under a plate: three points of the mesh, a face's; how large it is, what it is of, the middle of the cloth over it at rest, and
/// the plate's face that is.
typedef struct { Tri v; float area; Which mat; V3 over; uint32_t plate; bool is, beside; } Covered;
LIST(Covered, Covereds);
typedef struct { V3 at, x, y, z; } Lying;
static Lying lies(const Tri3 *t) { V3 x = unit(sub(t->p[1], t->p[0])), z = unit(cross(x, sub(t->p[2], t->p[0]))); return (Lying){t->p[0], x, cross(z, x), z}; }
/// Which of what is through can be seen: not what lies between two thighs, in the pit of an arm or in a fold, with something near before it
/// whichever way one looks.
static void seen_of(const Covereds *under, Floats deep, V3s at, const Bvh *all, float k) {
    for (size_t i = 0; i < under->n; i++) {
        if (!(AT(deep, i) > 0.f)) continue;
        Tri3 t = tri_at(at, under->p[i].v);
        V3 n = unit(side_out(&t)), p = add(middle3(&t), mul(n, 2e-3f * k)), u = unit(cross(n, fabsf(n.c[0]) < 0.8f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f))), w = cross(n, u);
        int free_ = 0;
        for (int q = 0; q < 9; q++) {
            float a = (float)q * 0.785398163397448309615660845819875721f;
            V3 r = q < 8 ? unit(add(n, add(mul(u, cosf(a)), mul(w, sinf(a))))) : n;
            Hit h;
            free_ += !bvh_ray(all, p, r, 0.35f * k, &h);
        }
        if (free_ < 3) deep.p[i] = 0.f;
    }
}
typedef struct {
    Mem *m; const Figure *f; const Clip *c; const Naming *names; Ids plate, swing, own; Tris tris; V3s normal; Flags edge; const Bvh *tree, *hems; float k; size_t step;
    Covereds all, under; FloatsList deep;
} Stiff;
static void covered_some(void *of, size_t from, size_t to) {
    Stiff *w = of;
    V3s at = w->f->mesh.at;
    float k = w->k;
    for (size_t t = from; t < to; t++) {
        AT(w->all, t).is = false;
        if (AT(w->plate, t) > 0 || (w->swing.n && AT(w->swing, t) > 0)) continue;
        Tri v = AT(w->tris, t);
        Tri3 a = tri_at(at, v);
        V3 p = middle3(&a), out = unit(add(add(add(v3(0.f, 0.f, 0.f), AT(w->normal, v.v[0])), AT(w->normal, v.v[1])), AT(w->normal, v.v[2])));
        Hit h;
        Near q;
        if (!bvh_ray(w->tree, sub(p, mul(out, 0.001f * k)), out, DEEP * k, &h) || dot(out, side_out(&AT(w->tree->tris, h.tri))) <= 0.f) continue;
        V3 over = add(p, mul(out, h.t));
        w->all.p[t] = (Covered){v, len(side_out(&a)) / 2.f, which_of(w->names, t), over, AT(w->own, h.tri), true, bvh_nearest(w->hems, over, BESIDE * k, &q)};
    }
}
/// How far a place is out of the plate that covers it, both as that stood at rest.
static float past(const Stiff *w, V3 p, uint32_t over) {
    Near q;
    if (!bvh_nearest(w->tree, p, DEEP * w->k, &q)) return 0.f;
    uint32_t t = AT(w->own, q.tri);
    Tri v = AT(w->tris, t);
    // A thread is none thicker on a giant.
    if (q.d < THIN * leastf(w->k, 1.f) || AT(w->plate, t) != AT(w->plate, over) || AT(w->edge, v.v[0]) || AT(w->edge, v.v[1]) || AT(w->edge, v.v[2])) return 0.f;
    return dot(sub(p, q.at), side_out(&AT(w->tree->tris, q.tri))) <= 0.f ? 0.f : q.d;
}
/// What came through went out by an outer side on its way from where it lay at rest. Deep under a plate that stands off the inner side of its rim
/// may be the nearest, which looks to it: it is still under it.
static bool went_out(const Stiff *w, V3 from, V3 to) {
    V3 way = unit(sub(to, from));
    float far = len(sub(to, from)), gone = 0.f;
    while (gone < far) {
        Hit h;
        if (!bvh_ray(w->tree, add(from, mul(way, gone)), way, far - gone, &h)) return false;
        if (dot(way, side_out(&AT(w->tree->tris, h.tri))) > 0.f) return true;
        float next = gone + (h.t + 1e-5f);
        if (!(next > gone)) return false;                    // so far off that a step is lost in the number: the Rust would go on for ever
        gone = next;
    }
    return false;
}
static V3 mean3(V3s at, Tri v) { return mul(add(add(add(v3(0.f, 0.f, 0.f), AT(at, v.v[0])), AT(at, v.v[1])), AT(at, v.v[2])), 1.f / 3.f); }
static void deep_some(void *of, size_t from, size_t to) {
    Stiff *w = of;
    V3s at = w->f->mesh.at;
    for (size_t p_ = from; p_ < to; p_++) {
        Mem own;
        mem_open(&own);
        size_t i = p_ * w->step;
        V3s now = rig_posed(&own, w->f, AT(w->c->frames, i), morphs_at(w->c, i), 1);
        Floats d = {0};
        SIZED(w->m, d, w->under.n);
        bool any = false;
        for (size_t j = 0; j < d.n; j++) {
            const Covered *c = &w->under.p[j];
            // Where it is on the plate that covered it, as that stood at rest.
            Tri3 was = tri_at(at, AT(w->tris, c->plate)), is = tri_at(now, AT(w->tris, c->plate));
            Lying a = lies(&was), b = lies(&is);
            V3 q = sub(mean3(now, c->v), b.at), p = add(a.at, add(mul(a.x, dot(q, b.x)), add(mul(a.y, dot(q, b.y)), mul(a.z, dot(q, b.z)))));
            float x = past(w, p, c->plate);
            d.p[j] = x > 0.f && went_out(w, mean3(at, c->v), p) ? x : 0.f;
            any |= d.p[j] > 0.f;
        }
        if (any) { Bvh all = tree_of(&own, now, w->tris, 1); seen_of(&w->under, d, now, &all, w->k); }
        AT(w->deep, p_) = d;
        mem_close(&own);
    }
}
typedef struct { Pair of; float area, mm, edge; size_t j; } Here;
LIST(Here, Heres);
typedef struct { Pair of; Poke poke; } Worst;
LIST(Worst, Worsts);
/// What comes through armour. A plate does not bend: a point that was under one at rest is asked where it is to that plate now, against the
/// plate as it was made.
static Pokes stiff(Mem *m, const Figure *f, const Clip *c, unsigned threads) {
    Pokes o = {0};
    Naming names = naming(f);
    Stiff w = {.m = m, .f = f, .c = c, .names = &names, .plate = dress_layer(&f->mesh, "plate"), .swing = dress_layer(&f->mesh, "swing"), .k = dress_size(m, f)};
    bool any = false;
    for (size_t t = 0; t < w.plate.n; t++) any |= w.plate.p[t] > 0;
    if (!any || !names.mats.n) return o;
    w.tris = dress_tris(m, &f->mesh);
    Tris own = {0};
    for (size_t t = 0; t < w.tris.n; t++) if (AT(w.plate, t) > 0 && w.plate.p[t] != UINT32_MAX) { PUSH(m, w.own, (uint32_t)t); PUSH(m, own, w.tris.p[t]); }
    Bvh tree = tree_of(m, f->mesh.at, own, threads);
    // A face on the edge of its plate: what is past it came out from under it.
    ZEROES(m, w.edge, f->mesh.at.n);
    Edges rim = dress_hems(m, own);
    Tri3s lines = {0};
    for (size_t e = 0; e < rim.n; e++) {
        uint32_t a = rim.p[e].v[0], b = rim.p[e].v[1];
        AT(w.edge, a) = AT(w.edge, b) = 1;
        V3 p = f->mesh.at.p[low_of(a, b)], q = f->mesh.at.p[high_of(a, b)];
        PUSH(m, lines, (Tri3){{p, q, q}});
    }
    Bvh hems = bvh_new(m, lines, threads);
    w.tree = &tree;
    w.hems = &hems;
    w.normal = rig_smooth_normals(m, &f->mesh);
    ZEROES(m, w.all, w.tris.n);
    share(w.tris.n, 512, threads, covered_some, &w);
    for (size_t t = 0; t < w.all.n; t++) if (w.all.p[t].is) PUSH(m, w.under, w.all.p[t]);
    if (!w.under.n || !c->frames.n) return o;
    w.step = every_of(c->frames.n, TIMES);
    ZEROES(m, w.deep, looks_of(c->frames.n, w.step));
    share(w.deep.n, 1, threads, deep_some, &w);
    // One for each plate and what came through it: by the plate's part, and the part and the material of what came through.
    Worsts worst = {0};
    for (size_t p = 0; p < w.deep.n; p++) {
        Heres here = {0};
        for (size_t j = 0; j < w.under.n; j++) {
            float x = w.deep.p[p].p[j];
            if (!(x > 0.f)) continue;
            const Covered *u = &w.under.p[j];
            Pair is = {which_of(&names, u->plate).part, u->mat};
            size_t e = 0;
            while (e < here.n && pair_cmp(&here.p[e].of, &is)) e++;
            if (e == here.n) PUSH(m, here, (Here){.of = is});
            Here *h = &here.p[e];
            h->area += u->area;
            if (u->beside) h->edge += u->area;
            if (x > h->mm) { h->mm = x; h->j = j; }
        }
        for (size_t e = 0; e < here.n; e++) {
            const Here *h = &here.p[e];
            const Covered *u = &w.under.p[h->j];
            Poke one = poke_at(m, f, c, p * w.step, u->v.v[0]);
            one.garment = name_of(&names, which_of(&names, u->plate));
            one.through = name_of(&names, h->of.by);
            one.mm = tenth(h->mm * 1e4f);
            one.cm2 = tenth(h->area * 1e5f);
            one.edge = tenth(h->edge * 1e5f);
            size_t q = 0;
            while (q < worst.n && pair_cmp(&worst.p[q].of, &h->of)) q++;
            if (q == worst.n) PUSH(m, worst, (Worst){h->of, one});
            else if (one.cm2 > worst.p[q].poke.cm2) worst.p[q].poke = one;
        }
    }
    if (worst.n) qsort(worst.p, worst.n, sizeof *worst.p, by_pair);
    for (size_t i = 0; i < worst.n; i++) PUSH(m, o, worst.p[i].poke);
    return o;
}

// ---- what one sees of what came through, from the side one sees most of it
typedef struct { Pair of; float area, deep; uint32_t worst; } Seen1;
LIST(Seen1, Seens);
LIST(Seens, SeensList);
typedef struct { Mem *m; const Figure *f; const Clip *c; const LookWorn *w; const Naming *names; size_t step; SeensList seen; } Looking;
static Seen1 *seen_at(Mem *m, Seens *l, Pair of, uint32_t worst) {
    for (size_t i = 0; i < l->n; i++) if (!pair_cmp(&l->p[i].of, &of)) return &l->p[i];
    PUSH(m, *l, (Seen1){.of = of, .worst = worst});
    return &l->p[l->n - 1];
}
static void looked_some(void *of, size_t from, size_t to) {
    Looking *w = of;
    for (size_t p = from; p < to; p++) {
        Mem own;
        mem_open(&own);
        size_t i = p * w->step;
        V3s at = rig_posed(&own, w->f, AT(w->c->frames, i), morphs_at(w->c, i), 1);
        Seens most_ = {0};
        for (size_t s = 0; s < LOOK_SIDES; s++) {
            LookSide side = seem_side(s);
            LookSight o = seem_from(&own, w->w, at, &side, false);
            Seens here = {0};
            for (size_t k = 0; k < o.through.n; k++) {
                const LookPatch *q = &o.through.p[k];
                Seen1 *e = seen_at(&own, &here, (Pair){q->garment, which_of(w->names, q->worst)}, q->worst);
                e->area += q->area;
                if (q->deep > e->deep) { e->deep = q->deep; e->worst = q->worst; }
            }
            for (size_t k = 0; k < here.n; k++) { size_t n = most_.n; Seen1 *e = seen_at(w->m, &most_, here.p[k].of, 0); if (most_.n > n || here.p[k].area > e->area) *e = here.p[k]; }
        }
        AT(w->seen, p) = most_;
        mem_close(&own);
    }
}
Pokes poke_all(Mem *m, const Figure *f, const Clip *c, unsigned threads) {
    Pokes o = stiff(m, f, c, threads);
    LookWorn worn_;
    if (!seem_worn(m, f, &worn_, threads) || !c->frames.n) return o;
    Naming names = naming(f);
    Ids worn = dress_layer(&f->mesh, "worn");
    if (!names.mats.n) return o;
    Looking w = {.m = m, .f = f, .c = c, .w = &worn_, .names = &names, .step = every_of(c->frames.n, TIMES)};
    ZEROES(m, w.seen, looks_of(c->frames.n, w.step));
    share(w.seen.n, 1, threads, looked_some, &w);
    LIST(Pair, Pairs);
    Pairs pairs = {0};
    for (size_t p = 0; p < w.seen.n; p++) for (size_t i = 0; i < w.seen.p[p].n; i++) PUSH(m, pairs, w.seen.p[p].p[i].of);
    if (pairs.n) qsort(pairs.p, pairs.n, sizeof *pairs.p, by_pair);
    float k = dress_size(m, f);
    for (size_t p = 0; p < pairs.n; p++) {
        if (p && !pair_cmp(&pairs.p[p], &pairs.p[p - 1])) continue;
        const Seen1 *most_ = NULL, *deep = NULL;
        size_t i = 0;
        // The first of those alike.
        for (size_t q = 0; q < w.seen.n; q++) for (size_t e = 0; e < w.seen.p[q].n; e++) {
            const Seen1 *s = &w.seen.p[q].p[e];
            if (pair_cmp(&s->of, &pairs.p[p])) continue;
            if (!most_ || rank(s->area) > rank(most_->area)) { most_ = s; i = q * w.step; }
            if (!deep || rank(s->deep) > rank(deep->deep)) deep = s;
        }
        if (!most_ || !deep) continue;
        uint32_t t = deep->worst, v = AT(f->mesh.corners, AT(f->mesh.from, t));
        if (most_->area * 1e4f < SEEN[AT(worn, t) == 0] * k * k) continue;
        // What a hand holds is not under its glove, however the glove's fingers fold round it.
        size_t first = seem_first(&worn_, pairs.p[p].of);
        #define ON(t) moved_plain(m, AT(f->joints, AT(f->skin, AT(f->mesh.corners, AT(f->mesh.from, t))).c[0].bone).name)
        if (worn.p[t] == 0 && begins(ON(t), "grip") && first != NO_BONE) {
            static const char *const HAND[7] = {"hand", "thumb", "index", "middle", "ring", "pinky", "lowerarm"};
            const char *on = ON(first);
            bool of_hand = false;
            for (int q = 0; q < 7; q++) of_hand |= begins(on, HAND[q]);
            if (of_hand) continue;
        }
        Poke one = poke_at(m, f, c, i, v);
        one.garment = first == NO_BONE ? "" : name_of(&names, which_of(&names, first));
        one.through = name_of(&names, pairs.p[p].by);
        one.mm = tenth(deep->deep * 1e4f);
        one.cm2 = tenth(most_->area * 1e5f);
        PUSH(m, o, one);
    }
    // Those alike stay in the order they were in.
    for (size_t i = 1; i < o.n; i++) for (size_t j = i; j && rank(o.p[j - 1].cm2) < rank(o.p[j].cm2); j--) { Poke x = o.p[j]; o.p[j] = o.p[j - 1]; o.p[j - 1] = x; }
    return o;
}
