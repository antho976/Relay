// Pieces that are alike: of a pair that lie as each other's mirror image all over the model, one that is off, turned or larger; of four at the corners, one that
// is not there. A model with no such order in it (leaves, stones, a thing with one handle) hears nothing.
#include "check/spoilt.h"
#include <math.h>

#define F(...) jot_fmt(m, __VA_ARGS__)
/// A piece as a thing with a weight: its area, its middle, and how it is spread about that (xx yy zz xy xz yz, m2 a unit of area).
typedef struct { uint32_t piece; double area; D3 mid; double by[6]; double big; size_t tris; } Bulk;
LIST(Bulk, Bulks);
static const int ROW[6][2] = {{0, 0}, {1, 1}, {2, 2}, {0, 1}, {0, 2}, {1, 2}};

static Bulks bulks(const CheckSpoilt *w, Mem *m) {
    const Mesh *s = &w->s->mesh;
    Bulks l = {0};
    SIZED(m, l, w->s->pieces.n);
    for (size_t i = 0; i < l.n; i++) l.p[i] = (Bulk){.piece = (uint32_t)i, .tris = AT(w->s->pieces, i).tris, .big = (double)len(sub(w->s->pieces.p[i].hi, w->s->pieces.p[i].lo))};
    for (int pass = 0; pass < 2; pass++) {
        for (size_t t = 0; t < w->way.n; t++) {
            Bulk *b = &AT(l, AT(w->s->piece, t));
            D3 p[3];
            for (size_t k = 0; k < 3; k++) p[k] = wide(AT(s->at, AT(s->corners, t * 3 + k)));
            const double a = dlen(dcross(dsub(p[1], p[0]), dsub(p[2], p[0]))) / 2.;
            if (!pass) { b->area += a; b->mid = dadd(b->mid, dmul(dadd(dadd(p[0], p[1]), p[2]), a / 3.)); continue; }
            D3 sum = d3(0., 0., 0.);
            for (int k = 0; k < 3; k++) { p[k] = dsub(p[k], b->mid); sum = dadd(sum, p[k]); }
            for (int q = 0; q < 6; q++) {
                const int i = ROW[q][0], j = ROW[q][1];
                double x = sum.c[i] * sum.c[j];
                for (int k = 0; k < 3; k++) x += p[k].c[i] * p[k].c[j];
                b->by[q] += a / 12. * x;
            }
        }
        for (size_t i = 0; i < l.n; i++) {
            Bulk *b = &l.p[i];
            if (!(b->area > 0.)) continue;
            if (!pass) b->mid = dmul(b->mid, 1. / b->area); else for (int q = 0; q < 6; q++) b->by[q] /= b->area;
        }
    }
    return l;
}
/// How the same bulk is spread, seen in a mirror across an axis.
static void mirrored(const Bulk *b, int axis, double out[6]) { for (int q = 0; q < 6; q++) out[q] = b->by[q] * ((ROW[q][0] == axis) != (ROW[q][1] == axis) ? -1. : 1.); }
static double spread(const double a[6]) { return a[0] + a[1] + a[2]; }
static double apart(const double a[6], const double b[6], double size) { double x = 0.; for (int q = 0; q < 6; q++) { const double d = a[q] - b[q] * size; x += d * d * (q > 2 ? 2. : 1.); } return sqrt(x); }
/// Of two of one make: how large the other is to the one, 0 where they are not of one make. What stays under any turn: its area and the three sums of its spread.
static double like(const Bulk *a, const Bulk *b) {
    if (!(a->area > 0.) || !(b->area > 0.)) return 0.;
    const double k = b->area / a->area;
    // Two sides of one make may be cut in other triangles, so the shape has to say it more closely there.
    const bool same = a->tris == b->tris;
    const double give = same || fabs(k - 1.) < .02 ? .01 : .003;
    if (!same && (a->tris > b->tris * 5 / 4 || b->tris > a->tris * 5 / 4) && fabs(k - 1.) > .02) return 0.;
    double x[2][3];
    for (int i = 0; i < 2; i++) {
        const double *c = (i ? b : a)->by, z = i ? 1. / k : 1.;
        const double xx = c[0] * z, yy = c[1] * z, zz = c[2] * z, xy = c[3] * z, xz = c[4] * z, yz = c[5] * z;
        x[i][0] = xx + yy + zz;
        x[i][1] = xx * yy + yy * zz + zz * xx - xy * xy - xz * xz - yz * yz;
        x[i][2] = xx * (yy * zz - yz * yz) - xy * (xy * zz - yz * xz) + xz * (xy * yz - yy * xz);
    }
    const double s = x[0][0];
    if (!(s > 0.) || fabs(x[1][0] - s) > give * s || fabs(x[1][1] - x[0][1]) > give * s * s || fabs(x[1][2] - x[0][2]) > give * s * s * s) return 0.;
    return sqrt(k);
}
static D3 across(D3 p, int axis, double at) { p.c[axis] = 2. * at - p.c[axis]; return p; }

typedef struct { int axis; double at; double fits, off; } Glass;      // a mirror: across which way, where; the share of the surface that is the same in it
typedef struct { uint32_t a, b; int axis; double far, turned, size; D3 by; } Odd;
LIST(Odd, OddOnes);
enum { MOST = 1500, RING = 64 };
/// Of each piece: the one that lies where it would be in the mirror (itself, where it goes through its middle), or none.
static double fit(const Bulks *l, int axis, double at, double near, Ids *to) {
    double fits = 0., all = 0.;
    for (size_t i = 0; i < l->n; i++) {
        const Bulk *a = &l->p[i];
        const D3 want = across(a->mid, axis, at);
        double by[6];
        mirrored(a, axis, by);
        AT(*to, i) = PROBE_NONE;
        all += a->area;
        for (size_t k = 0; k < l->n && to->p[i] == PROBE_NONE; k++) {
            const Bulk *b = &l->p[k];
            if (fabs(b->area / a->area - 1.) > .02 || dlen(dsub(b->mid, want)) > near || apart(b->by, by, 1.) > .02 * spread(by)) continue;
            to->p[i] = (uint32_t)k;
        }
        if (to->p[i] != PROBE_NONE) fits += a->area;
    }
    return all > 0. ? fits / all : 0.;
}
static const char *part_name(const CheckSpoilt *w, uint32_t piece) { const char *n = AT(w->f->parts, AT(w->s->pieces, piece).part).name; return w->f->parts.n > 1 && *n ? n : NULL; }
static const char *place_of(const CheckSpoilt *w, const Bulk *b) {
    Mem *m = w->m;
    const char *n = part_name(w, b->piece), *at = probe_at(m, v3((float)b->mid.c[0], (float)b->mid.c[1], (float)b->mid.c[2]));
    return n ? F("%s at %s", n, at) : at;
}
static ProbeSpots spot(const CheckSpoilt *w, const Bulk *b, double much, const char *also) {
    ProbeSpots l = {0};
    PUSH(w->m, l, ((ProbeSpot){v3((float)b->mid.c[0], (float)b->mid.c[1], (float)b->mid.c[2]), (float)much, 1, AT(w->s->pieces, b->piece).part, also}));
    return l;
}
static void marked(const CheckSpoilt *w, ProbeMarks *to, uint32_t piece) { for (size_t t = 0; w->f->marked && t < w->way.n; t++) if (AT(w->s->piece, t) == piece) check_face(w, to, (uint32_t)t); }

/// Whether two pieces come as near each other as that, by their boxes.
static bool meet(const CheckSpoilt *w, uint32_t a, uint32_t b, double near) {
    const ProbePiece *x = &AT(w->s->pieces, a), *y = &AT(w->s->pieces, b);
    for (int k = 0; k < 3; k++) if ((double)(x->lo.c[k] - y->hi.c[k]) > near || (double)(y->lo.c[k] - x->hi.c[k]) > near) return false;
    return true;
}

void check_twins(CheckSpoilt *w) {
    Mem *m = w->m, own;
    const size_t n = w->s->pieces.n;
    if (n < 3 || n > MOST || w->f->bones) return;
    mem_open(&own);
    const Bulks l = bulks(w, &own);
    const double big = (double)w->s->big, near = .003 * big;
    // Where a mirror may stand: in the model's own middle, on the axis, in the middle of its largest piece.
    size_t largest = 0;
    for (size_t i = 1; i < n; i++) if (l.p[i].area > l.p[largest].area) largest = i;
    Glass best[2] = {{.fits = 0.}, {.fits = 0.}};
    Ids to[2] = {{0}, {0}}, tried = {0};
    SIZED(&own, tried, n);
    for (int axis = 0; axis < 2; axis++) {
        SIZED(&own, to[axis], n);
        const double at[3] = {l.p[largest].mid.c[axis], 0., ((double)w->s->lo.c[axis] + (double)w->s->hi.c[axis]) / 2.};
        for (int k = 0; k < 3; k++) {
            const double fits = fit(&l, axis, at[k], near, &tried);
            if (fits > best[axis].fits) { best[axis] = (Glass){axis, at[k], fits, 0.}; copy(to[axis].p, tried.p, n * sizeof *tried.p); }
        }
    }
    OddOnes odd = {0};
    bool posed = false;
    for (int g = 0; g < 2; g++) {
        const Glass *x = &best[g];
        // Of what does not fit no more than a few pieces: a model whose order is another says nothing.
        size_t out = 0;
        for (size_t i = 0; i < n; i++) out += AT(to[g], i) == PROBE_NONE;
        if (x->fits < .4 || out > 4 + n / 10 || !out) continue;
        for (size_t i = 0; i < n; i++) for (size_t k = i + 1; k < n && AT(to[g], i) == PROBE_NONE; k++) {
            const Bulk *a = &l.p[i], *b = &l.p[k];
            if (AT(to[g], k) != PROBE_NONE) continue;
            const double size = like(a, b);
            if (!(size > .5 && size < 2.)) continue;
            const D3 want = across(a->mid, x->axis, x->at), by = dsub(b->mid, want);
            double turned[6];
            mirrored(a, x->axis, turned);
            const double far = dlen(by), off = apart(b->by, turned, size * size) / (spread(turned) * size * size);
            // They stand on either side, and about where the other's image is: so near that nobody put them so, or so far off that they are no pair.
            if ((a->mid.c[x->axis] - x->at) * (b->mid.c[x->axis] - x->at) >= 0. || far > .6 * most(a->big, b->big) || far > .12 * big) continue;
            const bool larger = fabs(size - 1.) > .03, askew = off > .06 && !larger;
            if (!larger && !askew && far < .006 * big) continue;
            // Seen at all: small screws of two makes are nobody's fault.
            if (most(a->big, b->big) < .03 * big) continue;
            // What was put askew by a slip was turned where it stands. What is turned and has gone along swings from where it hangs: a leg that is lifted, a door
            // that is open. That is a pose, and a model in a pose has no order to be out of.
            if (askew && far > .04 * most(a->big, b->big)) { posed = true; continue; }
            // Others of the same make that have no image either: it is another order they stand in, such as a ring.
            size_t alike = 0;
            for (size_t q = 0; q < n && alike < 2; q++) alike += q != i && q != k && AT(to[g], q) == PROBE_NONE && fabs(like(a, &l.p[q]) - 1.) < .01;
            if (alike > 1) continue;
            PUSH(&own, odd, ((Odd){(uint32_t)i, (uint32_t)k, x->axis, far, askew ? off : 0., larger ? size : 1., by}));
        }
        // One that stands in the mirror itself, such as an axle with its wheels, beside another of its make that is well.
        for (size_t i = 0; i < n; i++) for (size_t k = 0; k < n && AT(to[g], i) == PROBE_NONE; k++) {
            const Bulk *a = &l.p[k], *b = &l.p[i];
            if (AT(to[g], k) != k || b->big < .05 * big || fabs(b->mid.c[x->axis] - x->at) > .02 * big) continue;
            // One within the other: the layers of a flame, a cup and its lining.
            if (dlen(dsub(a->mid, b->mid)) < .3 * most(a->big, b->big)) continue;
            const double size = like(a, b), off = size > .5 && size < 2. ? apart(b->by, a->by, size * size) / (spread(a->by) * size * size) : 0.;
            const bool larger = size > 0. && fabs(size - 1.) > .03, askew = off > .06 && !larger;
            if (!(size > .5 && size < 2.) || (!larger && !askew)) continue;
            PUSH(&own, odd, ((Odd){(uint32_t)k, (uint32_t)i, -1, 0., askew ? off : 0., larger ? size : 1., d3(0., 0., 0.)}));
            break;
        }
    }
    // Nor is one out of order whose neighbour is too, another way than it: a paw is lifted, and the leg over it is bent for it.
    size_t stay = 0;
    Flags bent = {0};
    SIZED(&own, bent, odd.n);
    FILL(bent, 0);
    for (size_t i = 0; i < odd.n; i++) for (size_t k = 0; k < odd.n; k++) {
        const Odd *o = &odd.p[i], *q = &odd.p[k];
        if (i == k || o->axis < 0 || q->axis != o->axis || dlen(dsub(q->by, o->by)) < .01 * big) continue;
        bent.p[i] |= meet(w, o->a, q->a, .01 * big) || meet(w, o->a, q->b, .01 * big) || meet(w, o->b, q->a, .01 * big) || meet(w, o->b, q->b, .01 * big);
    }
    // Also where that leg was drawn anew for it, shorter or bent, and is no likeness of the other any more: of one make still, by its triangles, and about in its place.
    for (size_t i = 0; i < odd.n; i++) for (uint32_t q = 0; q < n && !bent.p[i]; q++) {
        const Odd *o = &odd.p[i];
        if (o->axis < 0 || q == o->a || q == o->b || AT(to[o->axis], q) != PROBE_NONE || !meet(w, q, o->a, .01 * big)) continue;
        for (uint32_t k = 0; k < n && !bent.p[i]; k++) {
            if (k == q || k == o->a || k == o->b || AT(to[o->axis], k) != PROBE_NONE || l.p[k].tris != l.p[q].tris || !meet(w, k, o->b, .01 * big)) continue;
            const D3 by = dsub(l.p[k].mid, across(l.p[q].mid, o->axis, best[o->axis].at));
            bent.p[i] = dlen(by) < .3 * most(l.p[q].big, l.p[k].big) && dlen(dsub(by, o->by)) > .01 * big;
        }
    }
    for (size_t i = 0; i < odd.n; i++) { if (!posed && !bent.p[i]) odd.p[stay++] = odd.p[i]; else posed = true; }
    odd.n = stay;
    // One that is off in both mirrors is the one that is wrong.
    for (size_t i = 0; i < odd.n && i < 3; i++) {
        const Odd *o = &odd.p[i];
        bool before = false;
        for (size_t k = 0; k < i; k++) before = before || odd.p[k].a == o->a || odd.p[k].b == o->b || odd.p[k].a == o->b || odd.p[k].b == o->a;
        if (before) continue;
        uint32_t bad = o->b, good = o->a;
        for (size_t k = 0; k < odd.n; k++) if (k != i && o->axis >= 0 && (odd.p[k].a == o->a || odd.p[k].b == o->a)) { bad = o->a; good = o->b; }
        const Bulk *x = &AT(l, bad), *y = &AT(l, good);
        const double size = bad == o->a ? 1. / o->size : o->size;
        const D3 by = bad == o->a ? across(dmul(o->by, -1.), o->axis, 0.) : o->by;
        const char *how = o->size != 1. ? F("is %.3g times as large", size) : o->turned > 0. ? "is turned another way" : NULL;
        if (o->far > .006 * big) {
            const char *way = "";
            static const char *const WAY[3][2] = {{"to its left (-X)", "to its right (+X)"}, {"forward (-Y)", "back (+Y)"}, {"lower", "higher"}};
            int k = 0;
            for (int q = 1; q < 3; q++) if (fabs(by.c[q]) > fabs(by.c[k])) k = q;
            way = WAY[k][by.c[k] > 0.];
            how = how ? F("%s and sits %s %s", how, probe_mm(m, fabs(by.c[k])), way) : F("sits %s %s", probe_mm(m, fabs(by.c[k])), way);
        }
        check_told(w, "odd_one", o->axis < 0 ? F("of two of one make the one, %s, %s; the other: %s", place_of(w, x), how, place_of(w, y)) : F("of a pair that mirror each other across %s, the one, %s, %s; the other: %s", o->axis ? "Y" : "X", place_of(w, x), how, place_of(w, y)), o->axis < 0 ? "place it as the other, unless it is meant" : "place it as the other's mirror image, unless it is meant", spot(w, x, o->far, NULL), "m off");
        marked(w, &AT(*w->out, w->out->n - 1).marks, bad);
    }
    // Four at the corners, and one of them gone.
    if (!odd.n && !posed && best[0].fits > .5 && best[1].fits > .5) for (size_t i = 0; i < n; i++) {
        const uint32_t a = AT(to[0], i), b = AT(to[1], i);
        if (a == PROBE_NONE || b == PROBE_NONE || a == i || b == i || l.p[i].big < .03 * big) continue;
        if (AT(to[1], a) != PROBE_NONE || AT(to[0], b) != PROBE_NONE) continue;
        Bulk none = l.p[i];
        none.mid = across(across(none.mid, 0, best[0].at), 1, best[1].at);
        // It may be there, moved or bent: whatever has no image itself and is about there is it.
        bool there = false;
        for (size_t q = 0; q < n && !there; q++) there = AT(to[0], q) == PROBE_NONE && AT(to[1], q) == PROBE_NONE && dlen(dsub(l.p[q].mid, none.mid)) < .6 * most(l.p[q].big, none.big) && like(&l.p[i], &l.p[q]) > .5 && like(&l.p[i], &l.p[q]) < 2.;
        if (there) break;
        check_told(w, "odd_one", F("three alike stand at three corners, such as %s, and there is none at the fourth, %s", place_of(w, &l.p[i]), probe_at(m, v3((float)none.mid.c[0], (float)none.mid.c[1], (float)none.mid.c[2]))), "put the fourth there, unless it is meant to be gone", spot(w, &none, 0., NULL), "m off");
        break;
    }
    // Alike in a ring about the middle, each as far from the next, and one of them gone.
    const double cx = best[0].fits > 0. ? best[0].at : l.p[largest].mid.c[0], cy = best[1].fits > 0. ? best[1].at : l.p[largest].mid.c[1];
    for (size_t i = 0; i < n && !odd.n && !posed; i++) {
        const Bulk *a = &l.p[i];
        const double r = hypot(a->mid.c[0] - cx, a->mid.c[1] - cy), from = atan2(a->mid.c[1] - cy, a->mid.c[0] - cx), wide_ = hypot((double)(AT(w->s->pieces, a->piece).hi.c[0] - AT(w->s->pieces, a->piece).lo.c[0]), (double)(AT(w->s->pieces, a->piece).hi.c[1] - AT(w->s->pieces, a->piece).lo.c[1]));
        // Walls of a box that is open at one side are no such ring: what stands in it is narrower than its way from the middle.
        if (a->big < .1 * big || r < .05 * big || wide_ > 1.2 * r) continue;
        double turn[RING] = {0.};
        size_t in = 1;
        bool first = true;
        for (size_t k = 0; k < n && first; k++) {
            const Bulk *b = &l.p[k];
            const double size = k == i ? 0. : like(a, b);
            if (!(fabs(size - 1.) < .01) || fabs(b->mid.c[2] - a->mid.c[2]) > near || fabs(hypot(b->mid.c[0] - cx, b->mid.c[1] - cy) - r) > near) continue;
            first = k > i && in < RING;
            if (!first) break;
            double at = atan2(b->mid.c[1] - cy, b->mid.c[0] - cx) - from;
            if (at < 0.) at += 6.283185307;
            size_t q = in++;
            for (; q && turn[q - 1] > at; q--) turn[q] = turn[q - 1];
            turn[q] = at;
        }
        if (!first || in < 3) continue;
        const double step = 6.283185307 / (double)(in + 1);
        size_t gap = in;
        bool even = true;
        for (size_t k = 0; k < in && even; k++) {
            const double by = (k + 1 < in ? turn[k + 1] : 6.283185307) - turn[k];
            if (fabs(by - step) < .03) continue;
            even = gap == in && fabs(by - 2. * step) < .03;
            gap = k;
        }
        if (!even || gap == in) continue;
        Bulk none = *a;
        none.mid = d3(cx + r * cos(from + turn[gap] + step), cy + r * sin(from + turn[gap] + step), a->mid.c[2]);
        check_told(w, "odd_one", F("%zu alike stand in a ring, such as %s, each %.0f degrees from the next, and there is none at %s", in, place_of(w, a), step * 57.29578, probe_at(m, v3((float)none.mid.c[0], (float)none.mid.c[1], (float)none.mid.c[2]))), "put one there too, unless it is meant to be gone", spot(w, &none, 0., NULL), "m off");
        break;
    }
    mem_close(&own);
}
