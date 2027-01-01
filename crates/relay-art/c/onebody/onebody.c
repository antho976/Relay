// From parts to one skin: what each step needs of the one before, and what is told of each point. See onebody.h.
#include "onebody/in.h"

/// One of the numbers by point, at a place on a part.
static float by_place(const OneFrom *f, size_t which, uint32_t part, V3 p) {
    Near n;
    if (!bvh_nearest(&f->trees[part], p, FLT_MAX, &n)) return 0.f;
    const size_t t = AT(f->first, part) + n.tri, base = which * f->at.n;
    const Tri3 x = one_tri(f, t);
    const V3 s = onebody_shares(n.at, &x);
    float o = 0.f;
    for (int k = 0; k < 3; k++) o += s.c[k] * AT(f->ask->by, base + AT(f->tri, t).v[k]);
    return o;
}
/// How round (below 0: by its thickness) or how deep the joint of two parts is at a place.
static float said(const OneFrom *f, const Floats *all, const OneWhich *by, uint32_t a, uint32_t b, V3 p, float usual) {
    const size_t at = (size_t)a * f->ask->of.n + b;
    if (by->n && AT(*by, at) >= 0) return .5f * (by_place(f, (size_t)by->p[at], a, p) + by_place(f, (size_t)by->p[at], b, p));
    return all->n ? AT(*all, at) : usual;
}
typedef struct { const OneFrom *f; const OneWhole *w; OneBits bits; Bvh line; Ids of; Floats size; } Seams;      // of: which joint two parts have, or NONE
static uint32_t root(Ids *up, uint32_t x) { while (AT(*up, x) != x) { up->p[x] = AT(*up, up->p[x]); x = up->p[x]; } return x; }
static void seams_of(Mem *mem, const OneFrom *f, const OneWhole *w, unsigned threads, Seams *o, OneJoints *joints) {
    const size_t n = f->ask->of.n;
    const OneRound r = onebody_round(mem, w->at.n, &w->tri);
    typedef struct { uint32_t a, b, joint; } Piece;
    LIST(Piece, Pieces);
    Pieces all = {0};
    Floats faces = {0};
    *o = (Seams){.f = f, .w = w};
    SIZED(mem, o->of, n * n); FILL(o->of, NONE);
    for (uint32_t c = 0; c < w->tri.n * 3; c++) {
        const uint32_t t = AT(r.twin, c);
        if (t == NONE || t < c) continue;
        uint32_t a = AT(f->part, AT(w->from, c / 3)), b = AT(f->part, AT(w->from, t / 3));
        if (a == b) continue;
        if (a > b) { const uint32_t x = a; a = b; b = x; }
        uint32_t *j = &AT(o->of, (size_t)a * n + b);
        if (*j == NONE) { *j = AT(o->of, (size_t)b * n + a) = (uint32_t)joints->n; PUSH(mem, *joints, ((OneJoint){.of = {a, b}})); PUSH(mem, o->size, 0.f); PUSH(mem, faces, 0.f); }
        PUSH(mem, all, ((Piece){w->tri.p[c / 3].v[c % 3], w->tri.p[c / 3].v[(c + 1) % 3], *j}));
        for (int s = 0; s < 2; s++) { const Tri3 x = one_tri(f, w->from.p[(s ? t : c) / 3]); o->size.p[*j] += sqrtf(1.15f * len(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0])))); faces.p[*j] += 1.f; }
    }
    for (size_t j = 0; j < joints->n; j++) o->size.p[j] /= mostf(faces.p[j], 1.f);
    // Rings of each joint: how long each is and what it goes round. The points of two joints are told apart.
    Ids up = {0};
    Keyeds key = {0}, spare = {0};
    for (size_t i = 0; i < all.n; i++) for (int s = 0; s < 2; s++) PUSH(mem, key, (Keyed){(uint64_t)all.p[i].joint << 32 | (s ? all.p[i].b : all.p[i].a), (uint32_t)(i * 2 + (size_t)s)});
    sort_keyed(mem, &key, &spare, 1);
    Ids ends = {0};
    SIZED(mem, ends, all.n * 2);
    for (size_t i = 0; i < key.n; i++) { if (!i || key.p[i].key != key.p[i - 1].key) PUSH(mem, up, (uint32_t)up.n); AT(ends, key.p[i].v) = (uint32_t)up.n - 1; }
    for (size_t i = 0; i < all.n; i++) { const uint32_t a = root(&up, ends.p[i * 2]), b = root(&up, ends.p[i * 2 + 1]); up.p[a] = b; }
    V3s mid = {0}, area = {0};
    Floats round_ = {0};
    SIZED(mem, mid, up.n); FILL(mid, v3(0.f, 0.f, 0.f)); SIZED(mem, area, up.n); FILL(area, v3(0.f, 0.f, 0.f)); SIZED(mem, round_, up.n); FILL(round_, 0.f);
    for (size_t i = 0; i < all.n; i++) {
        const V3 a = AT(w->at, all.p[i].a), b = AT(w->at, all.p[i].b);
        const uint32_t x = root(&up, ends.p[i * 2]);
        const float l = len(sub(b, a));
        round_.p[x] += l; mid.p[x] = add(mid.p[x], mul(add(a, b), .5f * l));
    }
    for (size_t i = 0; i < up.n; i++) mid.p[i] = mul(mid.p[i], 1.f / mostf(round_.p[i], 1e-20f));
    for (size_t i = 0; i < all.n; i++) { const uint32_t x = root(&up, ends.p[i * 2]); area.p[x] = add(area.p[x], cross(sub(AT(w->at, all.p[i].a), mid.p[x]), sub(AT(w->at, all.p[i].b), mid.p[x]))); }
    Flags seen = {0};
    SIZED(mem, seen, up.n); FILL(seen, 0);
    for (size_t i = 0; i < all.n; i++) {
        const uint32_t x = root(&up, ends.p[i * 2]);
        OneJoint *j = &AT(*joints, all.p[i].joint);
        if (seen.p[x]) continue;
        seen.p[x] = 1;
        // Where three parts meet a joint is a piece of a line and goes round nothing: then by its length.
        const float thick = mostf(len(area.p[x]) / mostf(round_.p[x], 1e-20f), .055f * round_.p[x]);
        j->rings++;
        if (round_.p[x] > j->round_) { j->thick = thick; j->at = mid.p[x]; }
        j->round_ = mostf(j->round_, round_.p[x]);
    }
    // What each piece is to be.
    Floats sum = {0}, by = {0};
    SIZED(mem, sum, joints->n); FILL(sum, 0.f); SIZED(mem, by, joints->n); FILL(by, 0.f);
    Tri3s line = {0};
    for (size_t i = 0; i < all.n; i++) {
        const V3 a = AT(w->at, all.p[i].a), b = AT(w->at, all.p[i].b), m = lerp(a, b, .5f);
        const uint32_t j = all.p[i].joint;
        const OneJoint *q = &AT(*joints, j);
        float rad = said(f, &f->ask->r, &f->ask->r_by, q->of[0], q->of[1], m, -1.f);
        rad = rad >= 0.f ? leastf(rad, ONE_MOST * q->thick) : .5f * q->thick;
        const float fold = withinf(said(f, &f->ask->fold, &f->ask->fold_by, q->of[0], q->of[1], m, 0.f), 0.f, .8f * q->thick), l = len(sub(a, b));
        PUSH(mem, o->bits, ((OneBit){a, b, j, ONE_ROUND * rad, fold}));
        PUSH(mem, line, ((Tri3){{a, b, b}}));
        sum.p[j] += rad * l; by.p[j] += l;
    }
    for (size_t j = 0; j < joints->n; j++) joints->p[j].r = sum.p[j] / mostf(by.p[j], 1e-20f);
    o->line = bvh_new(mem, line, threads);
}
/// Points on the line of each joint, for ways along the skin.
static void seeds_of(Mem *mem, const Seams *s, const OneJoints *joints, const V3s *p, const Tris *t, const Ids *part, const OneRound *r, OneSeeds *out, Edges *lines, Ids *line_of) {
    const size_t n = s->f->ask->of.n;
    for (uint32_t c = 0; c < t->n * 3; c++) {
        const uint32_t w = AT(r->twin, c);
        if (w == NONE || w < c || AT(*part, c / 3) == AT(*part, w / 3)) continue;
        const uint32_t j = AT(s->of, (size_t)part->p[c / 3] * n + part->p[w / 3]);
        if (j == NONE) continue;
        const uint32_t v[2] = {t->p[c / 3].v[c % 3], t->p[c / 3].v[(c + 1) % 3]};
        for (int i = 0; i < 2; i++) {
            Near x;
            OneSeed o = {v[i], j, ONE_ROUND * AT(*joints, j).r, 0.f};
            if (bvh_nearest(&s->line, AT(*p, v[i]), FLT_MAX, &x) && AT(s->bits, x.tri).joint == j) { o.k = s->bits.p[x.tri].k; o.fold = s->bits.p[x.tri].fold; }
            PUSH(mem, *out, o);
        }
        if (lines) { PUSH(mem, *lines, ((Edge){{v[0], v[1]}})); PUSH(mem, *line_of, j); }
    }
}
/// How far along the skin a joint is felt: as `many` times it is round, and at least `least_` times as thick.
static Floats felt(Mem *mem, const Seams *s, const OneJoints *joints, float many, float least_) {
    Floats o = {0};
    SIZED(mem, o, joints->n);
    for (size_t j = 0; j < o.n; j++) o.p[j] = least_ * joints->p[j].thick;
    for (size_t i = 0; i < s->bits.n; i++) { const OneBit *b = &s->bits.p[i]; o.p[b->joint] = mostf(o.p[b->joint], mostf(many * b->k, 4.f * b->fold)); }
    return o;
}
typedef struct { const Seams *s; const Floats *far; const OneWhole *w; Flags near; } Picking;
static void pick_some(void *of, size_t from, size_t to) {
    Picking *w = of;
    for (size_t f = from; f < to; f++) {
        const Tri t = AT(w->w->tri, f);
        const V3 a = AT(w->w->at, t.v[0]), b = AT(w->w->at, t.v[1]), c = AT(w->w->at, t.v[2]);
        const V3 at[7] = {a, b, c, mul(add(add(a, b), c), 1.f / 3.f), lerp(a, b, .5f), lerp(b, c, .5f), lerp(c, a, .5f)};
        bool is = false;
        for (int i = 0; i < 7 && !is; i++) {
            Near n;
            if (!bvh_nearest(&w->s->line, at[i], FLT_MAX, &n)) break;
            const uint32_t j = AT(w->s->bits, n.tri).joint;
            is = n.d < mostf(AT(*w->far, j), 2.f * AT(w->s->size, j));
        }
        AT(w->near, f) = is;
    }
}
typedef struct { OneFrom *f; const V3s *p; const Tris *t; const Ids *label; V2s uv; OneRows *rows; } Laying;
static void uv_some(void *of, size_t from, size_t to) {
    Laying *w = of;
    for (size_t f = from; f < to; f++) {
        const uint32_t l = AT(*w->label, f), first = AT(w->f->label_first, l);
        for (size_t k = 0; k < 3; k++) {
            const V3 p = AT(*w->p, AT(*w->t, f).v[k]);
            Near n;
            if (!bvh_nearest(&w->f->label_trees[l], p, FLT_MAX, &n)) continue;
            const size_t t = AT(w->f->label_tris, first + n.tri);
            const Tri3 x = one_tri(w->f, t);
            const V3 s = onebody_shares(n.at, &x);
            V2 o = {{0.f, 0.f}};
            for (size_t c = 0; c < 3; c++) for (int d = 0; d < 2; d++) o.c[d] += s.c[c] * AT(w->f->uvs, t * 3 + c).c[d];
            AT(w->uv, f * 3 + k) = o;
        }
    }
}
static void row_some(void *of, size_t from, size_t to) {
    Laying *w = of;
    for (size_t i = from; i < to; i++) {
        OneRow *r = &AT(*w->rows, i);
        Near n;
        r->share = v3(1.f, 0.f, 0.f);
        r->tri = AT(w->f->first, r->part);
        if (!bvh_nearest(&w->f->trees[r->part], AT(*w->p, r->point), FLT_MAX, &n)) continue;
        r->tri += n.tri;
        const Tri3 x = one_tri(w->f, r->tri);
        r->share = onebody_shares(n.at, &x);
    }
}

static const char *wrong(Mem *mem, const OneAsk *ask) {
    const size_t n = ask->of.n;
    size_t points = 0;
    if (!n) return "one skin needs parts";
    for (size_t i = 0; i < n; i++) points += ask->of.p[i].mesh->at.n;
    if ((ask->r.n && ask->r.n != n * n) || (ask->fold.n && ask->fold.n != n * n) || (ask->r_by.n && ask->r_by.n != n * n) || (ask->fold_by.n && ask->fold_by.n != n * n)) return onebody_why(mem, "r and fold are said of each two parts: %zu times %zu numbers", n, n);
    const size_t lists = points ? ask->by.n / points : 0;
    if (points && ask->by.n != lists * points) return onebody_why(mem, "numbers by place are one for each of the %zu points of all parts", points);
    for (size_t i = 0; i < n * n; i++) {
        if ((ask->r_by.n && ask->r_by.p[i] >= (int32_t)lists) || (ask->fold_by.n && ask->fold_by.p[i] >= (int32_t)lists)) return "r or fold asks for a list of numbers that is not there";
        if ((ask->r.n && !(ask->r.p[i] < 1e6f)) || (ask->fold.n && !(ask->fold.p[i] < 1e6f))) return "r and fold are metres";
    }
    if (!(ask->detail >= .05f && ask->detail <= 2.f)) return onebody_why(mem, "detail is how long an edge is at a joint, of its r: .05 to 2, not %g", (double)ask->detail);
    return NULL;
}
/// How large the skin of a stretch is.
static double wide_of(const OneEven *e) {
    double all = 0.;
    for (size_t f = 0; f < e->t.n; f++) { const Tri t = e->t.p[f]; const V3 a = AT(e->p, t.v[0]); all += .5 * (double)len(cross(sub(AT(e->p, t.v[1]), a), sub(AT(e->p, t.v[2]), a))); }
    return all;
}
Why onebody_made(Mem *to, const OneAsk *ask, unsigned threads, OneSkin *out) {
    Mem own, *mem = &own;
    *out = (OneSkin){0};
    Why why = wrong(to, ask);
    if (why) return why;
    mem_open(mem);
    OneFrom f;
    OneWhole w;
    if ((why = onebody_from(mem, ask, threads, &f)) || (why = onebody_joined(mem, &f, threads, &w))) { why = onebody_why(to, "%s", why); mem_close(mem); return why; }
    Seams s;
    OneJoints joints = {0};
    seams_of(mem, &f, &w, threads, &s, &joints);
    // What lies near a joint is worked by itself: first the points it shares with the rest, which stay.
    Picking pick = {.s = &s, .w = &w};
    const Floats far = felt(mem, &s, &joints, 3.3f, 0.f);
    pick.far = &far;
    SIZED(mem, pick.near, w.tri.n);
    share(w.tri.n, 512, threads, pick_some, &pick);
    Flags of = {0};             // by point: 1 a triangle near by has it, 2 another has it
    Ids here = {0}, was = {0};
    SIZED(mem, of, w.at.n); FILL(of, 0); SIZED(mem, here, w.at.n); FILL(here, NONE);
    for (size_t t = 0; t < w.tri.n; t++) for (int k = 0; k < 3; k++) of.p[w.tri.p[t].v[k]] |= pick.near.p[t] ? 1 : 2;
    OneEven e = {.mem = mem, .from = &f, .threads = threads, .line = &s.line, .bits = &s.bits, .size = s.size, .detail = ask->detail};
    for (int side = 3; side > 0; side -= 2) for (size_t v = 0; v < w.at.n; v++) if (of.p[v] == side) { here.p[v] = (uint32_t)e.p.n; PUSH(mem, was, (uint32_t)v); PUSH(mem, e.p, w.at.p[v]); PUSH(mem, e.held, side == 3 ? 2 : 0); }
    size_t held = 0;
    while (held < e.held.n && e.held.p[held] == 2) held++;
    for (size_t t = 0; t < w.tri.n; t++) if (pick.near.p[t]) { Tri x; for (int k = 0; k < 3; k++) x.v[k] = AT(here, w.tri.p[t].v[k]); PUSH(mem, e.t, x); PUSH(mem, e.label, AT(f.label, w.from.p[t])); }
    Ids part = {0};
    if (e.t.n) {
        onebody_evened(&e);
        const double wide = wide_of(&e);
        for (int times = 0; times < 4; times++) {
            Mem step;
            mem_open(&step);
            part.n = 0;
            for (size_t t = 0; t < e.t.n; t++) PUSH(mem, part, AT(f.label_part, e.label.p[t]));
            const OneRound r = onebody_round(&step, e.p.n, &e.t);
            OneSeeds seeds = {0};
            OneReaches near = {0};
            seeds_of(&step, &s, &joints, &e.p, &e.t, &part, &r, &seeds, NULL, NULL);
            onebody_reach(&step, &e.p, &e.t, &r, &seeds, &far, &near);
            onebody_melted(&e, &joints, &near, times == 3);
            // Rounded, a skin is about as large as it was. One in folds is many times that, and each time round every fold of it would be cut finer, into millions of triangles.
            if (wide > 0. && wide_of(&e) > 4. * wide) {
                size_t j = 0;
                for (size_t i = 1; i < joints.n; i++) if (AT(joints, i).r > AT(joints, j).r) j = i;
                const OneJoint *x = &AT(joints, j);
                why = onebody_why(to, "the skin folds over itself where %s and %s meet: r=%.3g is too round for how these parts lie; a smaller r, and a smaller fold", ask->of.p[x->of[0]].name, ask->of.p[x->of[1]].name, (double)x->r);
                mem_close(&step);
                mem_close(mem);
                return why;
            }
            if (times < 3) onebody_again(&e);
            mem_close(&step);
        }
        onebody_unfolded(&e);
        onebody_turned(&e, .95f);
        onebody_unfolded(&e);
        part.n = 0;
        for (size_t t = 0; t < e.t.n; t++) PUSH(mem, part, AT(f.label_part, e.label.p[t]));
    }
    // Together again: what was far from every joint as it came, then the rest.
    V3s p = {0};
    Tris t = {0};
    Ids label = {0}, all = {0}, now = {0};
    SIZED(mem, now, w.at.n); FILL(now, NONE);
    for (size_t v = 0; v < w.at.n; v++) if (of.p[v] & 2) { now.p[v] = (uint32_t)p.n; PUSH(mem, p, w.at.p[v]); }
    for (size_t i = 0; i < w.tri.n; i++) if (!pick.near.p[i]) { Tri x; for (int k = 0; k < 3; k++) x.v[k] = AT(now, w.tri.p[i].v[k]); PUSH(mem, t, x); PUSH(mem, label, AT(f.label, w.from.p[i])); PUSH(mem, all, AT(f.part, w.from.p[i])); }
    out->own = t.n;
    const uint32_t base = (uint32_t)p.n;
    for (size_t i = held; i < e.p.n; i++) PUSH(mem, p, e.p.p[i]);
    for (size_t i = 0; i < e.t.n; i++) {
        Tri x;
        for (int k = 0; k < 3; k++) { const uint32_t v = e.t.p[i].v[k]; x.v[k] = v < held ? AT(now, AT(was, v)) : base + (v - (uint32_t)held); }
        PUSH(mem, t, x); PUSH(mem, label, e.label.p[i]); PUSH(mem, all, part.p[i]);
    }
    // What is told of it.
    const OneRound r = onebody_round(mem, p.n, &t);
    OneSeeds seeds = {0};
    OneReaches near = {0};
    Edges lines = {0};
    Ids line_of = {0};
    seeds_of(mem, &s, &joints, &p, &t, &all, &r, &seeds, &lines, &line_of);
    const Floats wide_ = felt(mem, &s, &joints, 1.4f, 1.8f);
    onebody_reach(mem, &p, &t, &r, &seeds, &wide_, &near);
    out->mesh = mesh_of_tris(to, p, t);
    Ids mat = {0};
    SIZED(to, mat, t.n);
    for (size_t i = 0; i < t.n; i++) { mat.p[i] = AT(f.label_mat, label.p[i]); PUSH(to, out->part, all.p[i]); }
    (void)mesh_give(to, &out->mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    // Each point on its own part, and on those that the joints near it lead to.
    Ids own_part = {0}, first = {0}, next = {0};
    SIZED(mem, own_part, p.n); FILL(own_part, NONE);
    for (size_t i = 0; i < t.n; i++) for (int k = 0; k < 3; k++) { uint32_t *x = &AT(own_part, t.p[i].v[k]); if (all.p[i] < *x) *x = all.p[i]; }
    SIZED(mem, first, p.n + 1); FILL(first, 0); SIZED(mem, next, near.n);
    for (size_t i = 0; i < near.n; i++) AT(first, near.p[i].point + 1)++;
    for (size_t i = 0; i < p.n; i++) first.p[i + 1] += first.p[i];
    { Ids at = {0}; SIZED(mem, at, p.n); FILL(at, 0); for (size_t i = 0; i < near.n; i++) { const uint32_t v = near.p[i].point; AT(next, first.p[v] + at.p[v]++) = (uint32_t)i; } }
    OneRows rows = {0};
    for (uint32_t v = 0; v < p.n; v++) {
        const size_t begins = rows.n;
        PUSH(mem, rows, ((OneRow){.point = v, .part = own_part.p[v] == NONE ? 0 : own_part.p[v]}));
        for (uint32_t i = first.p[v]; i < first.p[v + 1]; i++) {
            const OneReach *x = &AT(near, next.p[i]);
            PUSH(to, out->nears, ((OneNear){v, x->joint, x->far}));
            for (int k = 0; k < 2; k++) {
                const uint32_t q = AT(joints, x->joint).of[k];
                bool there = false;
                for (size_t j = begins; j < rows.n && !there; j++) there = rows.p[j].part == q;
                if (!there) PUSH(mem, rows, ((OneRow){.point = v, .part = q}));
            }
        }
    }
    Laying lay = {.f = &f, .p = &p, .t = &t, .label = &label, .rows = &rows};
    share(rows.n, 512, threads, row_some, &lay);
    for (size_t i = 0; i < rows.n; i++) PUSH(to, out->rows, rows.p[i]);
    if (f.uv) {
        // Of each stretch that is left a tree over its own triangles.
        Flags has = {0};
        SIZED(mem, has, f.label_part.n); FILL(has, 0);
        for (size_t i = 0; i < label.n; i++) AT(has, label.p[i]) = 1;
        for (size_t l = 0; l < has.n; l++) { if (!has.p[l]) continue; Tri3s x = {0}; for (uint32_t i = AT(f.label_first, l); i < AT(f.label_first, l + 1); i++) PUSH(mem, x, one_tri(&f, AT(f.label_tris, i))); f.label_trees[l] = bvh_on(mem, x, threads); }
        SIZED(to, lay.uv, t.n * 3);
        share(t.n, 512, threads, uv_some, &lay);
        (void)mesh_give(to, &out->mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = lay.uv});
    }
    for (size_t i = 0; i < joints.n; i++) PUSH(to, out->joints, joints.p[i]);
    for (size_t i = 0; i < w.ends.n; i++) PUSH(to, out->ends, w.ends.p[i]);
    for (size_t i = 0; i < lines.n; i++) { PUSH(to, out->seams, lines.p[i]); PUSH(to, out->seam_of, line_of.p[i]); }
    for (uint32_t i = 0; i < ask->of.n; i++) { bool any = ask->of.n == 1; for (size_t j = 0; j < joints.n && !any; j++) any = joints.p[j].of[0] == i || joints.p[j].of[1] == i; if (!any) PUSH(to, out->lone, i); }
    mem_close(mem);
    return NULL;
}
