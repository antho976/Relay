// Whether what should meet does. Small buildings are laid that put each piece next to each it may stand beside (lay.c), and every edge a piece was cut open
// along is looked at from without: what goes on there must be its neighbour, no gap to see into, no step, and never two faces in one place.
#include "kit/in.h"
#include <stdlib.h>
#include "mesh/bvh.h"
#include "world/built.h"

/// An edge that only one triangle has, on a plane other pieces meet it at: its middle, how it goes, the way its face looks and the way out of the piece.
typedef struct { V3 at, face, out; float half; V3 way; } Rim;
LIST(Rim, Rims);
LIST(size_t, Tallies);
typedef struct { Bvh tree; Rims rims; Tri3s tris; Box3 box; const char *name; bool made; } Shape_;
typedef struct { size_t shape; float x, y, z, c, s; Box3 box; Ids near; } Stand;
LIST(Stand, Stands);
typedef struct { Mem *m; const RSnap *s; SnugOfs of; Shape_ *shapes; size_t n; Mem *each; unsigned threads; const uint8_t *only; } Lot;

static V3 to_world(const Stand *t, V3 p) { return v3(t->c * p.c[0] - t->s * p.c[1] + t->x, t->s * p.c[0] + t->c * p.c[1] + t->y, p.c[2] + t->z); }
static V3 way_world(const Stand *t, V3 p) { return v3(t->c * p.c[0] - t->s * p.c[1], t->s * p.c[0] + t->c * p.c[1], p.c[2]); }
static V3 to_local(const Stand *t, V3 p) { float x = p.c[0] - t->x, y = p.c[1] - t->y; return v3(t->c * x + t->s * y, t->c * y - t->s * x, p.c[2] - t->z); }
static V3 way_local(const Stand *t, V3 p) { return v3(t->c * p.c[0] + t->s * p.c[1], t->c * p.c[1] - t->s * p.c[0], p.c[2]); }

// ---- a piece: its triangles, and where it is open
typedef struct { int32_t a[3], b[3]; uint32_t tri; uint8_t from; } Hem;
LIST(Hem, Hems);
static int by_place(const void *x, const void *y) { return memcmp(x, y, sizeof(int32_t) * 6); }
static void rims_of(Mem *m, Mem *used, const RSnap *s, size_t like, const Mesh *o, Shape_ *to) {
    Hems all = {0}; double c = s->size.c[0], g = c > 0. ? s->rise / c : 0.; bool slope = snug_piece(like)->is == SNUG_GABLE, aslant = like == P_EAVE_IN_LEFT || like == P_EAVE_IN_RIGHT || like == P_EAVE_IN_BOTH;
    for (size_t t = 0; t < o->corners.n / 3; t++) for (int k = 0; k < 3; k++) {
        V3 p = AT(o->at, o->corners.p[t * 3 + (size_t)k]), q = AT(o->at, o->corners.p[t * 3 + (size_t)(k + 1) % 3]); Hem e = {.tri = (uint32_t)t, .from = (uint8_t)k}; int32_t u[3], v[3];
        for (int i = 0; i < 3; i++) { u[i] = (int32_t)lrintf(p.c[i] * 5e4f); v[i] = (int32_t)lrintf(q.c[i] * 5e4f); }
        bool first = memcmp(u, v, sizeof u) < 0;
        if (!memcmp(u, v, sizeof u)) continue;
        copy(e.a, first ? u : v, sizeof u); copy(e.b, first ? v : u, sizeof u);
        PUSH(used, all, e);
    }
    if (all.n > 1) qsort(all.p, all.n, sizeof *all.p, by_place);
    for (size_t i = 0; i < all.n;) {
        size_t j = i + 1;
        while (j < all.n && !by_place(&all.p[i], &all.p[j])) j++;
        const Hem e = all.p[i]; size_t many = j - i;
        i = j;
        if (many != 1) continue;
        V3 v[3];
        for (int k = 0; k < 3; k++) v[k] = AT(o->at, o->corners.p[e.tri * 3 + (uint32_t)k]);
        V3 p = v[e.from], q = v[(e.from + 1) % 3], n = cross(sub(v[1], v[0]), sub(v[2], v[0])), way = sub(q, p); float area = len(n), far = len(way);
        if (area < 1e-9f || far < 2e-3f) continue;
        n = mul(n, 1.f / area); way = mul(way, 1.f / far);
        // On a line of the grid, or on the slope a gable is cut to.
        bool on = false;
        for (int a = 0; a < 2 && !on; a++) { double x = (double)p.c[a] / c, y = (double)q.c[a] / c; on = fabs(x - round(x)) * c < 5e-5 && fabs(y - x) * c < 5e-5; }
        if (!on && slope) { double x0 = (double)p.c[2] - (double)p.c[0] * g, x1 = (double)q.c[2] - (double)q.c[0] * g, y0 = (double)p.c[2] + (double)p.c[0] * g - s->rise, y1 = (double)q.c[2] + (double)q.c[0] * g - s->rise; on = (fabs(x0) < 1e-4 && fabs(x1) < 1e-4) || (fabs(y0) < 1e-4 && fabs(y1) < 1e-4); }
        if (!on && aslant) { double x0 = (double)p.c[0] + (double)p.c[1], x1 = (double)q.c[0] + (double)q.c[1], y0 = c - (double)p.c[0] + (double)p.c[1], y1 = c - (double)q.c[0] + (double)q.c[1]; on = (fabs(x0) < 1e-4 && fabs(x1) < 1e-4) || (fabs(y0) < 1e-4 && fabs(y1) < 1e-4); }
        if (!on) continue;
        PUSH(m, to->rims, ((Rim){.at = mul(add(p, q), 0.5f), .face = n, .out = cross(way, n), .half = far / 2.f, .way = way}));
    }
}
static void shape_some(void *of, size_t from, size_t to) {
    Lot *l = of;
    for (size_t i = from; i < to; i++) {
        Shape_ *o = &l->shapes[i]; Mem *m = &l->each[i]; size_t like = i < P_MANY ? i : l->of.p[i - P_MANY].like; RSnap one = *l->s; Meshes all = {0};
        if ((l->only && !l->only[i]) || (i < P_MANY && !snug_has(l->s->style, i))) continue;
        o->name = i < P_MANY ? snug_piece(i)->name : l->of.p[i - P_MANY].name;
        // What it is grown from goes again: a set whole would hold 2 GB of it.
        Mem used; mem_open(&used);
        if (i < P_MANY) {
            one.what = recipe_words(o->name);
            for (uint8_t k = 0; k < 9; k++) { Mesh x; if (snug_grow(&used, &one, k, 0, &x)) break; PUSH(&used, all, x); }
        } else PUSH(&used, all, *l->of.p[i - P_MANY].mesh);
        size_t many = 0, n = 0;
        for (size_t k = 0; k < all.n; k++) many += all.p[k].corners.n / 3;
        SIZED(m, o->tris, many);
        for (size_t k = 0; k < all.n; k++) {
            const Mesh *x = &all.p[k];
            for (size_t t = 0; t + 2 < x->corners.n; t += 3) { Tri3 v; for (size_t c = 0; c < 3; c++) v.p[c] = AT(x->at, x->corners.p[t + c]); o->tris.p[n++] = v; }
            rims_of(m, &used, l->s, like, x, o);
        }
        mem_close(&used);
        if (!o->tris.n) continue;
        o->tree = bvh_new(m, o->tris, 1); o->box = bvh_box(&o->tree); o->made = true;
    }
}

// ---- what a ray meets first
typedef struct { float t; V3 n; bool back; size_t stand; } First;
static bool meets(const Lot *l, const Stands *all, const Ids *near, size_t own, V3 from, V3 way, float far, First *out) {
    bool any = false; out->t = far;
    for (size_t i = 0; i <= near->n; i++) {
        size_t k = i < near->n ? near->p[i] : own; const Stand *t = &all->p[k]; const Shape_ *s = &l->shapes[t->shape]; Hit h;
        if (!bvh_ray(&s->tree, to_local(t, from), way_local(t, way), out->t, &h)) continue;
        const Tri3 *v = &AT(s->tris, h.tri); V3 n = cross(sub(v->p[1], v->p[0]), sub(v->p[2], v->p[0])); float a = len(n);
        if (a < 1e-12f) continue;
        n = way_world(t, mul(n, 1.f / a)); any = true;
        *out = (First){h.t, n, dot(n, way) > 0.f, k};
    }
    return any;
}

/// What is seen that way: a face from behind is not drawn, so what is after it is.
static bool sees(const Lot *l, const Stands *all, const Ids *near, size_t own, V3 from, V3 way, float far, First *out) {
    float done = 0.f;
    for (int k = 0; k < 12 && done < far; k++) {
        if (!meets(l, all, near, own, add(from, mul(way, done)), way, far - done, out)) return false;
        out->t += done;
        if (!out->back) return true;
        done = out->t + 2e-5f;
    }
    return false;
}
/// Whether who stands there is out in the open, and not in the midst of a piece: on the way out of a thing as many faces are met from behind as from
/// before, and one more when one begins within. A face that is not drawn spoils that for some ways, so most of seven decide, for each piece by itself.
static bool open_(const Lot *l, const Stands *all, const Ids *near, size_t own, V3 eye, V3 face) {
    static const float A[7] = {0.03f, 0.9f, -0.9f, 0.05f, 0.07f, 0.5f, -0.5f}, B[7] = {0.04f, 0.1f, 0.06f, 0.9f, -0.9f, 0.4f, -0.4f}; Ids none = {0}; V3 a = unit(cross(face, fabsf(face.c[2]) < 0.8f ? v3(0.11f, 0.07f, 1.f) : v3(1.f, 0.13f, 0.f))), b = cross(face, a); First x;
    for (size_t i = 0; i <= near->n; i++) {
        size_t s = i < near->n ? near->p[i] : own; int in = 0; const Box3 *box = &all->p[s].box; bool out = false;
        for (int c = 0; c < 3; c++) out |= eye.c[c] < box->lo.c[c] || eye.c[c] > box->hi.c[c];
        for (int k = 0; k < 7 && !out; k++) {
            V3 d = unit(add(mul(face, k % 2 ? 0.6f : 1.f), add(mul(a, A[k]), mul(b, B[k])))); float done = 0.f; int deep = 0;
            for (int n = 0; n < 200 && meets(l, all, &none, s, add(eye, mul(d, done)), d, 60.f, &x); n++) { deep += x.back ? 1 : -1; done += x.t + 2e-5f; }
            in += deep > 0;
        }
        if (in > 2) return false;
    }
    int behind = 0;
    for (int k = 0; k < 7; k++) { V3 d = unit(add(mul(face, 0.5f), add(mul(a, A[k]), mul(b, B[k])))); behind += meets(l, all, near, own, eye, d, 60.f, &x) && x.back; }
    return behind < 3;
}

typedef struct { SnugFault f; size_t a, b, many; } Found;
LIST(Found, Founds);
/// Whether another is cut open along the same line there: the two are one edge then, also where that goes round a corner.
static bool joined(const Lot *l, const Stands *all, const Ids *near, V3 p, V3 way) {
    for (size_t i = 0; i < near->n; i++) {
        const Stand *t = &all->p[near->p[i]]; const Rims *r = &l->shapes[t->shape].rims; V3 q = to_local(t, p), d = way_local(t, way);
        for (size_t k = 0; k < r->n; k++) {
            V3 to = sub(q, r->p[k].at); float along = dot(to, r->p[k].way);
            if (fabsf(along) <= r->p[k].half + 1e-3f && fabsf(dot(d, r->p[k].way)) > 0.99f && len(sub(to, mul(r->p[k].way, along))) < 4e-4f) return true;
        }
    }
    return false;
}
/// Of one family: what goes on from the one in the other, so that they must be alike where they meet. Others only stand against each other.
static int family(const Lot *l, size_t shape) {
    static const int OF[] = {[SNUG_WALL] = 1, [SNUG_ROUND] = 1, [SNUG_POST] = 1, [SNUG_END] = 1, [SNUG_GABLE] = 1, [SNUG_FLOOR] = 2, [SNUG_STAIRS] = 3, [SNUG_TOP] = 4, [SNUG_ROOF] = 5, [SNUG_ALONE] = 6};
    if (shape == P_CORNER_IN || shape == P_BASE_IN) return 8;
    if (shape == P_RIDGE || shape == P_RIDGE_END) return 7;
    return OF[snug_piece(shape < P_MANY ? shape : l->of.p[shape - P_MANY].like)->is];
}
typedef struct { const Lot *l; const Stands *all; const char *how; Founds *found; float *worst; size_t *looked; float ground; } Look_;
static const float FROM_ = 0.22f, SIDE_ = 0.12f, OFF_ = 0.0004f, DEEP_ = 0.07f;            // DEEP_: a groove deeper than that is a gap
static void told(Look_ *q, size_t i, size_t a, size_t b, const char *wrong, double mm, V3 at) {
    const Lot *l = q->l; SnugFault f = {l->shapes[q->all->p[a].shape].name, b < q->all->n ? l->shapes[q->all->p[b].shape].name : "nothing", q->how, wrong, mm, at};
    // The worst of each two: a wall has a thousand places to look at.
    Founds *to = &q->found[i];
    for (size_t k = 0; k < to->n; k++) if (to->p[k].a == a && to->p[k].b == b && !strcmp(to->p[k].f.wrong, wrong)) { to->p[k].many++; if (mm > to->p[k].f.mm) to->p[k].f = f; return; }
    PUSH(&((Lot *)l)->each[i], *to, ((Found){f, a, b, 1}));
}
static void look_some(void *of, size_t from, size_t to) {
    Look_ *q = of; const Lot *l = q->l; const Stands *all = q->all;
    for (size_t i = from; i < to; i++) {
        const Stand *t = &all->p[i]; const Shape_ *s = &l->shapes[t->shape];
        for (size_t r = 0; r < s->rims.n; r++) {
            const Rim *e = &s->rims.p[r]; size_t many = upper_n(many_of(ceil((double)e->half * 2. / 0.06)), 1);
            V3 face = way_world(t, e->face), out = way_world(t, e->out);
            if (face.c[2] < -0.5f && t->z < q->ground + 0.01f && e->at.c[2] < 0.03f) continue;          // nobody looks up from under the ground
            for (size_t k = 0; k < many; k++) {
                // Seen from over the piece itself, a little aslant, so that who looks stands in the open: first its own rim, then just past it.
                float along = e->half * (2.f * ((float)k + 0.5f) / (float)many - 1.f); V3 p = to_world(t, add(e->at, mul(e->way, along)));
                V3 eye = add(p, sub(mul(face, FROM_), mul(out, SIDE_))), own = sub(p, mul(out, OFF_)), next = add(p, mul(out, OFF_)); First a, b;
                V3 d = sub(own, eye); float far = len(d);
                d = mul(d, 1.f / far);
                if (p.c[2] < q->ground + 0.004f) continue;                                                // it is in the ground
                if (!meets(l, all, &t->near, i, eye, d, far * 1.02f, &a) || a.stand != i || a.back || fabsf(a.t - far) > 5e-4f) continue;
                q->looked[i]++;
                d = sub(next, eye); far = len(d); d = mul(d, 1.f / far);
                bool hit = sees(l, all, &t->near, i, eye, d, far + 0.60f, &b);
                if (!hit || dot(sub(p, add(eye, mul(d, b.t))), face) > DEEP_) {
                    // How wide: on until something is there.
                    float wide = 0.f; First x = {0}; size_t whose = hit && b.stand != i ? b.stand : all->n;
                    if (joined(l, all, &t->near, p, way_world(t, e->way)) || !open_(l, all, &t->near, i, eye, face)) continue;
                    for (float w = OFF_; w < 0.4f; w = w * 1.3f + 0.0002f) { V3 g = sub(add(p, mul(out, w)), eye); float z = len(g); if (sees(l, all, &t->near, i, eye, mul(g, 1.f / z), z + 0.6f, &x) && dot(sub(p, add(eye, mul(g, x.t / z))), face) <= DEEP_) { if (x.stand != i) whose = x.stand; break; } wide = w; }
                    if (wide > (whose < all->n && family(l, all->p[whose].shape) == family(l, t->shape) ? 0.0016f : 0.0055f)) told(q, i, i, whose, wide > 0.25f ? "open" : "gap", (double)wide * 1000., p);
                } else if (b.stand != i && dot(b.n, face) > 0.9f && family(l, all->p[b.stand].shape) == family(l, t->shape)) {
                    float step = fabsf(dot(sub(add(eye, mul(d, b.t)), p), face));
                    if (step < 0.03f) { if (step > q->worst[i] && step < 0.0015f) q->worst[i] = step; if (step > 0.0015f && open_(l, all, &t->near, i, eye, face)) told(q, i, i, b.stand, "step", (double)step * 1000., p); }
                }
            }
        }
        // Two faces in one place, both to be seen.
        for (size_t f = 0; f < s->tris.n; f++) {
            const Tri3 *v = &s->tris.p[f]; V3 n = cross(sub(v->p[1], v->p[0]), sub(v->p[2], v->p[0])); float area = len(n);
            if (area < 2e-4f) continue;
            n = way_world(t, mul(n, 1.f / area));
            if (n.c[2] < -0.5f && t->z < q->ground + 0.01f && v->p[0].c[2] < 0.03f) continue;
            for (int k = 0; k < 4; k++) {
                float w[3] = {0.18f, 0.18f, 0.18f}; First x;
                if (k < 3) w[k] = 0.64f; else w[0] = w[1] = w[2] = 1.f / 3.f;
                V3 p = to_world(t, add(add(mul(v->p[0], w[0]), mul(v->p[1], w[1])), mul(v->p[2], w[2]))), at = add(p, mul(n, 1.5e-4f));
                bool two = false; size_t other = 0;
                for (size_t j = 0; j < t->near.n && !two; j++) {
                    Ids none = {0}; size_t o = t->near.p[j];
                    if (o < i) continue;
                    for (int c = 0; c < 3; c++) if (p.c[c] < all->p[o].box.lo.c[c] - 1e-3f || p.c[c] > all->p[o].box.hi.c[c] + 1e-3f) goto next_;
                    two = meets(l, all, &none, o, at, mul(n, -1.f), 3e-4f, &x) && !x.back && dot(x.n, n) > 0.99997f; other = o;
                    next_:;
                }
                if (two && !meets(l, all, &t->near, i, add(p, mul(n, 4e-4f)), n, 0.04f, &x) && open_(l, all, &t->near, i, add(p, mul(n, 0.02f)), n) && open_(l, all, &t->near, i, add(p, mul(n, 0.12f)), n)) { told(q, i, i, other, "double", sqrt((double)area / 2.) * 1000., p); break; }
            }
        }
    }
}

// ---- where each stands, and who is near
static void stands_of(Lot *l, const SnugPuts *puts, Stands *out) {
    for (size_t i = 0; i < puts->n; i++) {
        const SnugPut *p = &puts->p[i]; double a = radians(p->yaw); Stand t = {.shape = p->piece, .x = (float)p->at.c[0], .y = (float)p->at.c[1], .z = (float)p->at.c[2], .c = (float)round(cos(a) * 1e7) / 1e7f, .s = (float)round(sin(a) * 1e7) / 1e7f};
        if (p->piece >= l->n || !l->shapes[p->piece].made) continue;
        const Box3 *b = &l->shapes[p->piece].box; t.box = (Box3){{{9e9f, 9e9f, 9e9f}}, {{-9e9f, -9e9f, -9e9f}}};
        for (int k = 0; k < 8; k++) { V3 q = to_world(&t, v3(k & 1 ? b->hi.c[0] : b->lo.c[0], k & 2 ? b->hi.c[1] : b->lo.c[1], k & 4 ? b->hi.c[2] : b->lo.c[2])); for (int c = 0; c < 3; c++) { t.box.lo.c[c] = leastf(t.box.lo.c[c], q.c[c]); t.box.hi.c[c] = mostf(t.box.hi.c[c], q.c[c]); } }
        PUSH(l->m, *out, t);
    }
    for (size_t i = 0; i < out->n; i++) for (size_t j = 0; j < out->n; j++) {
        bool apart = i == j;
        for (int c = 0; c < 3; c++) apart |= out->p[i].box.lo.c[c] > out->p[j].box.hi.c[c] + 0.35f || out->p[j].box.lo.c[c] > out->p[i].box.hi.c[c] + 0.35f;
        if (!apart) PUSH(l->m, out->p[i].near, (uint32_t)j);
    }
}
static int by_name(const void *x, const void *y) { const SnugFault *a = x, *b = y; int c = strcmp(a->wrong, b->wrong); if (!c) c = strcmp(a->a, b->a); if (!c) c = strcmp(a->b, b->b); return c ? c : (a->mm < b->mm) - (a->mm > b->mm); }
/// Two pieces that touch: how many different pairs were tried.
static void counted(Mem *m, const Stands *all, Ids *pairs) {
    for (size_t i = 0; i < all->n; i++) for (size_t j = 0; j < all->p[i].near.n; j++) {
        const Stand *a = &all->p[i], *b = &all->p[all->p[i].near.p[j]]; bool apart = false; uint32_t id = (uint32_t)(a->shape < b->shape ? a->shape * 4096 + b->shape : b->shape * 4096 + a->shape);
        for (int c = 0; c < 3; c++) apart |= a->box.lo.c[c] > b->box.hi.c[c] + 1e-3f || b->box.lo.c[c] > a->box.hi.c[c] + 1e-3f;
        for (size_t k = 0; k < pairs->n && !apart; k++) apart = pairs->p[k] == id;
        if (!apart) PUSH(m, *pairs, id);
    }
}
static void looked_at(Lot *l, const SnugPuts *puts, const char *how, SnugFit *out, Ids *pairs) {
    Stands all = {0}; Mem *m = l->m;
    stands_of(l, puts, &all);
    Mem *was = l->each; Mem *each = NULL; LIST(Mem, Mems); Mems own = {0}; LIST(Founds, Lots); Lots found = {0}; Floats worst = {0}; Tallies looked = {0};
    SIZED(m, own, all.n); SIZED(m, found, all.n); SIZED(m, worst, all.n); SIZED(m, looked, all.n);
    for (size_t i = 0; i < all.n; i++) { mem_open(&own.p[i]); found.p[i] = (Founds){0}; worst.p[i] = 0.f; looked.p[i] = 0; }
    each = own.p; l->each = each;
    Look_ q = {l, &all, how, found.p, worst.p, looked.p, 9e9f};
    for (size_t i = 0; i < all.n; i++) q.ground = leastf(q.ground, all.p[i].z);
    share(all.n, 1, l->threads, look_some, &q);
    for (size_t i = 0; i < all.n; i++) {
        out->places += looked.p[i]; out->worst = most(out->worst, (double)worst.p[i] * 1000.);
        for (size_t k = 0; k < found.p[i].n; k++) if (found.p[i].p[k].many > 2 || !strcmp(found.p[i].p[k].f.wrong, "double")) PUSH(m, out->faults, found.p[i].p[k].f);      // one place alone is a corner looked past
        mem_close(&own.p[i]);
    }
    counted(m, &all, pairs);
    l->each = was;
}
static void once(SnugFit *o) {
    // One of a kind, the worst first.
    if (o->faults.n > 1) qsort(o->faults.p, o->faults.n, sizeof *o->faults.p, by_name);
    size_t n = 0;
    for (size_t i = 0; i < o->faults.n; i++) { const SnugFault *f = &o->faults.p[i]; if (n && !strcmp(f->a, o->faults.p[n - 1].a) && !strcmp(f->b, o->faults.p[n - 1].b) && !strcmp(f->wrong, o->faults.p[n - 1].wrong)) continue; o->faults.p[n++] = *f; }
    o->faults.n = n;
}
/// The pieces themselves; of `puts` only those that stand there.
static void opened(Lot *l, Mem *m, const RSnap *s, SnugOfs of, const SnugPuts *puts, unsigned threads) {
    *l = (Lot){.m = m, .s = s, .of = of, .n = P_MANY + of.n, .threads = threads};
    LIST(Shape_, Shapes_); Shapes_ all = {0}; LIST(Mem, Mems); Mems own = {0};
    SIZED(m, all, l->n); SIZED(m, own, l->n);
    for (size_t i = 0; i < l->n; i++) { all.p[i] = (Shape_){0}; mem_open(&own.p[i]); }
    l->shapes = all.p; l->each = own.p;
    Flags only = {0};
    if (puts) { SIZED(m, only, l->n); memset(only.p, 0, l->n * sizeof *only.p); for (size_t i = 0; i < puts->n; i++) if (puts->p[i].piece < l->n) only.p[puts->p[i].piece] = true; l->only = only.p; }
    share(l->n, 1, threads, shape_some, l);
}
static void shut(Lot *l) { for (size_t i = 0; i < l->n; i++) mem_close(&l->each[i]); }

SnugFit snug_fit_placed(Mem *m, const RSnap *s, SnugOfs of, const SnugPuts *puts, unsigned threads) {
    SnugFit o = {0}; Ids pairs = {0}; Lot l;
    opened(&l, m, s, of, puts, threads);
    looked_at(&l, puts, "as put", &o, &pairs);
    once(&o); shut(&l);
    o.pairs = pairs.n;
    return o;
}
SnugFit snug_fit(Mem *m, const RSnap *s, SnugOfs of, unsigned threads) {
    SnugFit o = {0}; Ids pairs = {0}, likes = {0}, walls = {0}, feet = {0}; Lot l;
    opened(&l, m, s, of, NULL, threads);
    for (size_t i = 0; i < of.n; i++) PUSH(m, likes, (uint32_t)of.p[i].like);
    bool foot = snug_has(s->style, P_BASE), roofs = s->rise > 0. && snug_has(s->style, P_EAVE), round_ = snug_has(s->style, P_ROUND);
    for (size_t i = 0; i < P_MANY + of.n; i++) {
        size_t like = i < P_MANY ? i : of.p[i - P_MANY].like;
        if (!snug_has(s->style, like) || snug_piece(like)->is != SNUG_WALL) continue;
        if (like >= P_BASE && like <= P_BASE_DOOR) PUSH(m, feet, (uint32_t)i); else PUSH(m, walls, (uint32_t)i);
    }
    // Each kind of wall right of each: a row as long as that takes, two storeys of it, and a third over that.
    for (int f = 0; f < 1 + foot; f++) {
        const Ids *of_ = f ? &feet : &walls; size_t n = of_->n, x = 0; SnugPlan p = {.storeys = f ? 1 : 2 + foot, .roof = roofs ? T("gable") : T("flat"), .seed = 3, .likes = likes}; Bytes row = {0};
        for (size_t a = 0; a < n; a++) for (size_t b = a; b < n; b++) for (int k = 0; k < 1 + (a != b); k++) {
            // a a b, then b a by turns: in time each beside each, both ways round.
            size_t one = k ? b : a, two = k ? a : b;
            for (int e = 0; e < 2; e++, x++) for (uint32_t z = foot && !f ? 1 : 0; z < p.storeys; z++) PUSH(m, p.marks, ((SnugMark){(int32_t)x, 0, 'n', z, of_->p[z % 2 ? e ? one : two : e ? two : one]}));
        }
        for (size_t i = 0; i < x; i++) PUSH(m, row, '#');
        for (size_t at = 0; at < x; at += 24) {
            // In pieces of two dozen, each with a wall's end at both sides.
            size_t many = lower_n(x - at, 24); SnugPlan part = p; SnugPuts puts = {0}; SnugMarks some = {0};
            for (size_t i = 0; i < p.marks.n; i++) if (p.marks.p[i].x >= (int32_t)at && p.marks.p[i].x < (int32_t)(at + many)) { SnugMark one = p.marks.p[i]; one.x -= (int32_t)at; PUSH(m, some, one); }
            part.marks = some; PUSH(m, part.rows, ((Text){(const char *)row.p, many}));
            if (!snug_lay(m, s, &part, &puts)) looked_at(&l, &puts, "side by side", &o, &pairs);
        }
    }
    // Each kind of wall at every corner there is, in and out.
    for (size_t i = 0; i < walls.n + feet.n; i++) {
        bool low = i >= walls.n; size_t is = low ? feet.p[i - walls.n] : walls.p[i]; SnugPlan p = {.storeys = low ? 1 : 1 + foot, .roof = roofs && !round_ ? T("hip") : T("flat"), .seed = 5, .likes = likes}; SnugPuts puts = {0};
        static const char *const ROUND[4] = {"##..", "##..", "###o", "####"}, *const PLAIN[4] = {"##..", "##..", "####", "####"};
        for (int y = 0; y < 4; y++) PUSH(m, p.rows, recipe_words(round_ ? ROUND[y] : PLAIN[y]));
        for (int32_t y = 0; y < 4; y++) for (int32_t x = 0; x < 4; x++) for (int k = 0; k < 4; k++) {
            #define ROOM_(a, b) ((a) >= 0 && (b) >= 0 && (a) < 4 && (b) < 4 && PLAIN[3 - (b)][a] == '#')
            if (!ROOM_(x, y) || ROOM_(x + (k == 1) - (k == 3), y + (k == 0) - (k == 2)) || (round_ && x == 3 && y == 1 && k < 2)) continue;
            PUSH(m, p.marks, ((SnugMark){x, y, "nesw"[k], low || !foot ? 0u : 1u, is}));
        }
        if (!snug_lay(m, s, &p, &puts)) looked_at(&l, &puts, "round a building", &o, &pairs);
    }
    // Storeys, stairs, and each roof there is.
    static const struct { const char *rows[6]; const char *roof; uint32_t storeys; bool round; } PLANS[] = {
        {{"##", "##"}, "gable", 2, false}, {{"###", "###", "###"}, "gable", 1, false}, {{"####", "####", "####", "####"}, "gable", 1, false}, {{"####", "####", "##..", "##.."}, "hip", 1, false}, {{"######", "######", "######", "######", "..##..", "..##.."}, "hip", 1, false},
        {{"####", "####", "#S##", "####"}, "hip", 3, false}, {{"####", "####", "#S##", "####"}, "flat", 2, true}, {{"oo", "oo"}, "cone", 2, true}, {{"o##", "###", "##o"}, "flat", 2, true}};
    for (size_t i = 0; i < sizeof PLANS / sizeof *PLANS; i++) {
        SnugPlan p = {.storeys = PLANS[i].storeys, .roof = recipe_words(PLANS[i].roof), .seed = 7 + i, .windows = 0.4, .likes = likes}; SnugPuts puts = {0};
        if ((PLANS[i].round && !round_) || (!PLANS[i].round && !roofs)) continue;
        for (size_t k = 0; k < 6 && PLANS[i].rows[k]; k++) PUSH(m, p.rows, recipe_words(PLANS[i].rows[k]));
        if (!snug_lay(m, s, &p, &puts)) looked_at(&l, &puts, PLANS[i].roof, &o, &pairs);
    }
    once(&o); shut(&l);
    o.pairs = pairs.n;
    return o;
}

// ---- what is seen from behind
typedef struct { const Lot *l; const Stands *all; const Ids *every; const SnugPlan *plan; const Rolls *d; First *found; uint8_t *met; } Eyes;
static void look_about(void *of, size_t from, size_t to) {
    const Eyes *e = of; const RSnap *s = e->l->s; double c = s->size.c[0], h = s->size.c[2], w = 0., deep = (double)e->plan->rows.n; size_t rows = e->plan->rows.n;
    for (size_t y = 0; y < rows; y++) w = most(w, (double)e->plan->rows.p[y].n);
    for (size_t i = from; i < to; i++) {
        Rolls d = rolls_new(e->d->at, i); double a = NEXT(d), b = NEXT(d), up = NEXT(d); D3 eye, at;
        if (i % 2) {
            // From within a room, any way.
            size_t x = many_of(floor(a * w)), y = many_of(floor(b * deep)); bool stairs = false; const Text *row = &e->plan->rows.p[rows - 1 - y];
            for (size_t q = 0; q < rows; q++) stairs |= x < e->plan->rows.p[q].n && e->plan->rows.p[q].p[x] == 'S';
            if (x >= row->n || row->p[x] == '.' || row->p[x] == ' ' || stairs) continue;
            double dx = FROM(d, 0.3, 0.7), dy = FROM(d, 0.3, 0.7), dz = FROM(d, 0.9, 2.1), wx = FROM(d, -0.5, 0.5), wy = FROM(d, -0.5, 0.5), wz = FROM(d, -0.5, 0.5);
            eye = d3(((double)x + dx) * c, ((double)y + dy) * c, floor(up * e->plan->storeys) * h + dz); at = dadd(eye, d3(wx, wy, wz));
        } else {
            double far = (w + deep) * c, dx = NEXT(d), dy = NEXT(d), dz = NEXT(d);
            eye = d3(w * c / 2. + far * cos(a * TAU64), deep * c / 2. + far * sin(a * TAU64), 1. + b * h * e->plan->storeys * 2.5); at = d3(dx * w * c, dy * deep * c, dz * h * (e->plan->storeys + 0.8));
        }
        e->met[i] = meets(e->l, e->all, e->every, 0, small(eye), unit(small(dsub(at, eye))), 1e3f, &e->found[i]);
    }
}
SnugSeen snug_seen(Mem *m, const RSnap *s, SnugOfs of, const SnugPlan *plan, size_t looks, unsigned threads) {
    SnugSeen o = {0}; SnugPuts puts = {0}; Lot l; Stands all = {0}; Ids every = {0}; Tallies by = {0}; LIST(First, Firsts); Firsts found = {0}; Flags met = {0}; Rolls d = rolls_new(s->seed, 0x5ee); size_t most_ = 0;
    if (snug_lay(m, s, plan, &puts) || !puts.n || !plan->rows.n) return o;
    opened(&l, m, s, of, &puts, threads); stands_of(&l, &puts, &all);
    for (size_t i = 1; i < all.n; i++) PUSH(m, every, (uint32_t)i);
    SIZED(m, by, l.n); SIZED(m, found, looks); SIZED(m, met, looks);
    for (size_t i = 0; i < l.n; i++) by.p[i] = 0;
    for (size_t i = 0; i < looks; i++) { met.p[i] = false; found.p[i] = (First){0}; }
    Eyes e = {&l, &all, &every, plan, &d, found.p, met.p};
    if (all.n) share(looks, 64, threads, look_about, &e);
    for (size_t i = 0; i < looks; i++) {
        if (!met.p[i]) continue;
        size_t is = all.p[found.p[i].stand].shape; o.met++;
        // A pane is one sheet, seen from both sides.
        if (!found.p[i].back || is == P_PANE || is == P_PANE2 || is == P_BASE_PANE) continue;
        o.behind++;
        if (++by.p[is] > most_) { most_ = by.p[is]; o.worst = l.shapes[is].name; }
    }
    shut(&l);
    return o;
}
