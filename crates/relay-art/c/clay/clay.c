// From the steps of a clay to its pieces, strokes laid on what is there, and to its skin.
#include "clay/in.h"
#include "model/skin.h"
#include "tex/noise.h"

enum { PER_SPAN = 3, STROKES_MOST = 400000, ROUGH_ = 150, ROUGH_LOOK = 90 };
/// The forms so far in triangles, not fine: what strokes are strewn on and lines are cast at.
typedef struct { uint32_t forms, first; int marks; float h, size; Net net; V3s ways; Bvh tree; Wide wide; } Rough;
typedef struct { Mem *mem, *say; const Makers *by; ClayField f; float fine, h, narrow;               // `narrow`: half as wide as the narrowest stroke
    const char *names[CLAY_MARKS]; int marks; uint32_t forms; Rough rough; Net frozen; uint32_t frozen_at; Net cut; float cut_h; bool names_it; } Works;      // cut: of what is frozen, what the frames of a close look see, finer. names_it: a step asks for marks before the skin is made

static int marked(Works *w, const char *name) {
    if (!name) return -1;
    for (int i = 0; i < w->marks; i++) if (!strcmp(w->names[i], name)) return i;
    if (w->marks == CLAY_MARKS) return -1;
    w->names[w->marks] = name;
    return w->marks++;
}
static Box3 none_yet(void) { return (Box3){v3(1e30f, 1e30f, 1e30f), v3(-1e30f, -1e30f, -1e30f)}; }
static void over(Box3 *b, V3 p, float r) { V3 a = v3(r, r, r); b->lo = lower(b->lo, sub(p, a)); b->hi = upper(b->hi, add(p, a)); }
static void put_in(Works *w, ClayPiece q) {
    for (int k = 0; k < 3; k++) { q.box.lo.c[k] -= q.k; q.box.hi.c[k] += q.k; }
    PUSH(w->mem, w->f.pieces, q);
    if (q.is != PIECE_DAB) w->forms++;
}

// ---- forms
static void ball(Works *w, const ClayStep *s) {
    V3 r = AT(s->by, 0);
    float least_ = leastf(r.c[0], leastf(r.c[1], r.c[2]));
    ClayPiece q = {.is = PIECE_BALL, .how = s->how, .k = s->join < 0.f ? least_ * (s->how == CLAY_JOIN ? 0.6f : 0.15f) : s->join, .mark = marked(w, s->mark), .c = AT(s->at, 0), .r = r, .box = none_yet()};
    V3 far = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) { q.ways[k] = s->ways[k]; for (int c = 0; c < 3; c++) far.c[c] += r.c[k] * r.c[k] * s->ways[k].c[c] * s->ways[k].c[c]; }
    for (int c = 0; c < 3; c++) far.c[c] = sqrtf(far.c[c]);
    q.box = (Box3){sub(q.c, far), add(q.c, far)};
    put_in(w, q);
}
/// A smooth way from the second of four numbers to the third.
static float bent(float a, float b, float c, float d, float t) { return b + 0.5f * t * (c - a + t * (2.f * a - 5.f * b + 4.f * c - d + t * (3.f * (b - c) + d - a))); }
static float bent_way(float a, float b, float c, float d, float t) { return 0.5f * (c - a + t * (2.f * (2.f * a - 5.f * b + 4.f * c - d) + t * 3.f * (3.f * (b - c) + d - a))); }
typedef struct { V3 p, by, pp, pby; } Round;      // and which way both go, over one piece
LIST(Round, Rounds);
/// Rounds down a line through places, `each` between two; straight between two alone.
static Rounds rounds(Mem *mem, const V3s *at, const V3s *by, int each) {
    Rounds o = {0};
    size_t n = at->n;
    if (n < 3) each = 1;
    for (size_t i = 0; i + 1 < n; i++) for (int e = 0; e < each; e++) {
        const V3 *p[4] = {&at->p[i ? i - 1 : 0], &at->p[i], &at->p[i + 1], &at->p[i + 2 < n ? i + 2 : n - 1]}, *r[4] = {&by->p[i ? i - 1 : 0], &by->p[i], &by->p[i + 1], &by->p[i + 2 < n ? i + 2 : n - 1]};
        float t = (float)e / (float)each;
        Round x;
        for (int k = 0; k < 3; k++) { x.p.c[k] = bent(p[0]->c[k], p[1]->c[k], p[2]->c[k], p[3]->c[k], t); x.by.c[k] = bent(r[0]->c[k], r[1]->c[k], r[2]->c[k], r[3]->c[k], t); }
        for (int k = 0; k < 3; k++) { x.pp.c[k] = bent_way(p[0]->c[k], p[1]->c[k], p[2]->c[k], p[3]->c[k], t) / (float)each; x.pby.c[k] = bent_way(r[0]->c[k], r[1]->c[k], r[2]->c[k], r[3]->c[k], t) / (float)each; }
        for (int k = 0; k < 2; k++) x.by.c[k] = mostf(x.by.c[k], leastf(r[1]->c[k], r[2]->c[k]) * 0.7f);
        PUSH(mem, o, x);
    }
    Round end = {.p = at->p[n - 1], .by = by->p[n - 1]};
    for (int k = 0; k < 3 && n > 1; k++) { end.pp.c[k] = 0.5f * (at->p[n - 1].c[k] - at->p[n - 2].c[k]) / (float)each; end.pby.c[k] = 0.5f * (by->p[n - 1].c[k] - by->p[n - 2].c[k]) / (float)each; }
    PUSH(mem, o, end);
    // Straight between two: as fast at its ends as on its way.
    if (n == 2) { V3 d = sub(at->p[1], at->p[0]), e = sub(by->p[1], by->p[0]); for (size_t i = 0; i < 2; i++) { o.p[i].pp = d; o.p[i].pby = e; } }
    return o;
}
/// The segments between rounds, their flat side towards `to`; puts in the piece that has them.
static void bar(Works *w, const Rounds *l, V3 to, ClayPiece q) {
    q.is = PIECE_LIMB;
    q.box = none_yet();
    q.from = (uint32_t)w->f.segs.n;
    V3 was = v3(0.f, 0.f, 0.f), x = was, y = was;
    float run = 0.f;
    ClaySeg g = {0};
    for (size_t i = 0; i < l->n; i++) {
        const Round *r = &l->p[i];
        V3 on = i + 1 < l->n ? sub(l->p[i + 1].p, r->p) : sub(r->p, l->p[i - 1].p), t = unit(len(r->pp) > len(on) * 0.02f ? r->pp : on), up = sub(to, mul(t, dot(to, t)));
        // Where it goes straight at who looks, its flat side stays as it was.
        if (len(up) < 0.25f) { V3 left = sub(was, mul(t, dot(was, t))); up = len(left) > 1e-3f ? left : len(up) > 1e-3f ? up : cross(t, fabsf(t.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)); }
        up = unit(up);
        was = up;
        float a = turned_deg(r->by.c[2]), c = cosf(a), s = sinf(a);
        V3 side = cross(up, t);
        x = add(mul(side, c), mul(up, s));
        y = sub(mul(up, c), mul(side, s));
        float big = mostf(r->by.c[0], r->by.c[1]);
        if (i) {
            V3 e = sub(r->p, g.a);
            float long_ = len(e);
            g.b = r->p; g.x[1] = x; g.y[1] = y; g.rx[1] = r->by.c[0]; g.ry[1] = r->by.c[1];
            g.over = 1.f / mostf(long_ * long_, 1e-16f);
            g.run[1] = run + long_ / mostf(big * 2.f, 1e-6f);
            run = g.run[1];
            const Round *o = &l->p[i - 1];
            g.pa = o->pp; g.pb = r->pp;
            g.sx[0] = o->pby.c[0]; g.sx[1] = r->pby.c[0]; g.sy[0] = o->pby.c[1]; g.sy[1] = r->pby.c[1];
            g.off = 0.15f * (len(sub(g.pa, e)) + len(sub(g.pb, e)));
            PUSH(w->mem, w->f.segs, g);
        }
        g.a = r->p; g.x[0] = x; g.y[0] = y; g.rx[0] = r->by.c[0]; g.ry[0] = r->by.c[1]; g.run[0] = run;
        over(&q.box, r->p, big * 1.1f + q.deep + g.off);
    }
    q.to = (uint32_t)w->f.segs.n;
    put_in(w, q);
}
static void limb(Works *w, Mem *own, const ClayStep *s) {
    float r = 0.f, thin = 1e30f;
    for (size_t i = 0; i < s->by.n; i++) { float a = leastf(s->by.p[i].c[0], s->by.p[i].c[1]); r += a / (float)s->by.n; thin = leastf(thin, a); }
    Rounds l = rounds(own, &s->at, &s->by, PER_SPAN);
    bar(w, &l, s->ways[2], (ClayPiece){.how = s->how, .k = s->join < 0.f ? r * (s->how == CLAY_JOIN ? 0.6f : 0.15f) : s->join, .mark = marked(w, s->mark), .strands = s->strands, .deep = s->strands ? s->deep > 0.f ? s->deep : r * 0.12f : 0.f, .turn = (float)(s->seed % 97)});
}
/// `n` unknowns, `m` right sides: rows of n + m numbers. False where they do not say one answer.
static bool solved(double *a, size_t n, size_t m) {
    size_t wide_ = n + m;
    for (size_t i = 0; i < n; i++) {
        size_t best = i;
        for (size_t r = i + 1; r < n; r++) if (fabs(a[r * wide_ + i]) > fabs(a[best * wide_ + i])) best = r;
        if (!(fabs(a[best * wide_ + i]) > 1e-12)) return false;
        if (best != i) for (size_t c = i; c < wide_; c++) { double t = a[i * wide_ + c]; a[i * wide_ + c] = a[best * wide_ + c]; a[best * wide_ + c] = t; }
        for (size_t r = i + 1; r < n; r++) { double k = a[r * wide_ + i] / a[i * wide_ + i]; if (k != 0.) for (size_t c = i; c < wide_; c++) a[r * wide_ + c] -= k * a[i * wide_ + c]; }
    }
    for (size_t i = n; i-- > 0;) for (size_t c = n; c < wide_; c++) { double x = a[i * wide_ + c]; for (size_t k = i + 1; k < n; k++) x -= a[i * wide_ + k] * a[k * wide_ + c]; a[i * wide_ + c] = x / a[i * wide_ + i]; }
    return true;
}
static Why flap(Works *w, Mem *own, const ClayStep *s) {
    size_t cap = 0, n = s->at.n, all = n + s->more.n;
    ClayFlap *l = mem_grow(w->mem, NULL, &cap, 1, sizeof *l);
    ClayPiece q = {.is = PIECE_FLAP, .how = s->how, .k = s->join < 0.f ? s->thick * 0.8f : s->join, .mark = marked(w, s->mark), .c = AT(s->at, 0), .flap = l, .box = none_yet()};
    for (int k = 0; k < 3; k++) q.ways[k] = s->ways[k];
    l->thick = s->thick;
    l->round = s->more.n > 0;
    D3s line = {0};
    double size = 0.;
    Reals deep = {0}, a = {0};
    for (size_t i = 0; i < all; i++) {
        V3 d = sub(i < n ? s->at.p[i] : s->more.p[i - n], q.c);
        V2 f = {{dot(d, q.ways[0]), dot(d, q.ways[1])}};
        PUSH(w->mem, l->knots, f);
        PUSH(own, deep, (double)dot(d, q.ways[2]));
        if (i < n) PUSH(own, line, d3((double)f.c[0], (double)f.c[1], 0.));
        size = most(size, (double)len(d));
    }
    D3s smooth = curve_spline(own, line, true, 4);
    for (size_t i = 0; i < smooth.n; i++) PUSH(w->mem, l->line, (V2){{(float)smooth.p[i].c[0], (float)smooth.p[i].c[1]}});
    if (l->line.n < 3 || !(size > 0.)) return "a flap's outline has no inside";
    // Weights of distances and a plane that go through every depth; in shares of its size, so that the numbers are alike.
    size_t m = all + 3, row = m + 1;
    SIZED(own, a, m * row);
    FILL(a, 0.);
    for (size_t i = 0; i < all; i++) {
        for (size_t k = 0; k < all; k++) { double x = (double)(l->knots.p[i].c[0] - l->knots.p[k].c[0]) / size, y = (double)(l->knots.p[i].c[1] - l->knots.p[k].c[1]) / size; a.p[i * row + k] = l->round ? (x * x + y * y) * sqrt(x * x + y * y) + (i == k ? 1e-7 : 0.) : sqrt(x * x + y * y) + (i == k ? -1e-5 : 0.); }
        const double on[3] = {1., (double)l->knots.p[i].c[0] / size, (double)l->knots.p[i].c[1] / size};
        for (size_t k = 0; k < 3; k++) { a.p[i * row + all + k] = on[k]; a.p[(all + k) * row + i] = on[k]; }
        a.p[i * row + m] = deep.p[i] / size;
    }
    if (!solved(a.p, m, 1)) return "a flap's outline has no inside: its places lie on one line";
    for (size_t i = 0; i < all; i++) PUSH(w->mem, l->weight, (float)(l->round ? a.p[i * row + m] / (size * size) : a.p[i * row + m]));
    l->plane[0] = (float)(a.p[all * row + m] * size);
    for (size_t k = 1; k < 3; k++) l->plane[k] = (float)a.p[(all + k) * row + m];
    for (size_t i = 0; i < l->line.n; i++) {
        float x = l->line.p[i].c[0], y = l->line.p[i].c[1], z = l->plane[0] + l->plane[1] * x + l->plane[2] * y;
        for (size_t k = 0; k < all; k++) { float r = hypotf(x - l->knots.p[k].c[0], y - l->knots.p[k].c[1]); z += l->weight.p[k] * (l->round ? r * r * r : r); }
        over(&q.box, add(q.c, add(add(mul(q.ways[0], x), mul(q.ways[1], y)), mul(q.ways[2], z))), s->thick);
    }
    for (size_t i = 0; i < s->more.n; i++) over(&q.box, s->more.p[i], s->thick);
    // It may stand out past every place that was said.
    float past = len(sub(q.box.hi, q.box.lo)) * 0.08f;
    for (int k = 0; k < 3; k++) { q.box.lo.c[k] -= past; q.box.hi.c[k] += past; }
    put_in(w, q);
    return NULL;
}
static ClayPiece bodied(Works *w, const Net *n) {
    ClayPiece q = {.is = PIECE_BODY, .mark = -1};
    ClayBody *b = clay_body(w->mem, n->p, n->tris, w->by->threads);
    for (size_t i = 0; i < n->marks.n; i++) { int k = marked(w, n->marks.p[i].name); if (k >= 0) b->marks[k] = &n->marks.p[i].v; }
    q.body = b;
    q.box = (Box3){b->lo, b->hi};
    return q;
}
static Net *kept_net(Mem *mem, Net n) { size_t cap = 0; Net *o = mem_grow(mem, NULL, &cap, 1, sizeof *o); *o = n; return o; }

// ---- where strokes lie
static Why rough_of(Works *w, uint32_t first) {
    Rough *r = &w->rough;
    if (r->tree.nodes.n && r->forms == w->forms && r->first == first) return NULL;
    Box3 box = none_yet();
    for (size_t i = first; i < w->f.pieces.n; i++) { const ClayPiece *q = &w->f.pieces.p[i]; if (q->is <= PIECE_BODY && q->how == CLAY_JOIN) { box.lo = lower(box.lo, q->box.lo); box.hi = upper(box.hi, q->box.hi); } }
    if (!(box.hi.c[0] > box.lo.c[0])) return "nothing is there yet to work on: a ball, a limb, a flap or a body comes first";
    V3 d = sub(box.hi, box.lo);
    r->h = mostf(d.c[0], mostf(d.c[1], d.c[2]));
    r->size = r->h;
    r->h /= (float)(w->by->look != 0.f ? ROUGH_LOOK : ROUGH_);
    ClaySkin k;
    Why bad = clay_skin(w->mem, &w->f, first, box, r->h, w->names_it ? w->marks : 0, true, &k);
    if (bad) return bad;
    if (!k.tris.n) return "nothing is left of it";
    r->net = (Net){.p = k.p, .tris = k.tris};
    r->marks = w->names_it ? w->marks : 0;
    for (int i = 0; i < r->marks; i++) PUSH(w->mem, r->net.marks, (NetMark){w->names[i], k.marks[i]});
    Around a = net_round(w->mem, &r->net);
    r->ways = net_normals(w->mem, &r->net, &a, w->by->threads);
    Tri3s t = {0};
    SIZED(w->mem, t, k.tris.n);
    for (size_t i = 0; i < t.n; i++) for (int c = 0; c < 3; c++) t.p[i].p[c] = AT(k.p, k.tris.p[i].v[c]);
    r->tree = bvh_new(w->mem, t, w->by->threads);
    r->wide = bvh_wide(w->mem, &r->tree, w->by->threads);
    r->forms = w->forms;
    r->first = first;
    w->f.bins = (ClayBins){0};
    clay_binned(&w->f, box, r->h * 4.f);
    return NULL;
}
/// Drawn to the forms' skin from a place near it; which way that faces.
static V3 settled(const Works *w, Mem *own, ClayTolds *room, V3 *p, int times) {
    V3 n = v3(0.f, 0.f, 0.f);
    float h = w->rough.h;
    for (int i = 0; i < times; i++) {
        V3 g;
        float d = clay_at(&w->f, own, room, *p, w->rough.first, h * 3.5f, h * 0.1f, &g), l = len(g);
        if (!(l > 1e-3f) || !(fabsf(d) < 1e8f)) return n;
        n = mul(g, 1.f / l);
        *p = sub(*p, mul(n, withinf(d / mostf(l, 0.5f), -h * 2.f, h * 2.f)));
    }
    return n;
}
/// Laid on the forms: seen along the picture's depth, or the nearest there is. False: nothing is behind it; `far`: how far off that was.
static bool found(const Works *w, const ClayStep *s, float size, V3 *p, float *far) {
    Hit hit;
    Near near;
    *far = 0.f;
    if (s->cast) {
        const V3 to = s->near ? unit(sub(s->eye, *p)) : s->ways[2];
        V3 from = add(*p, mul(to, size * 2.f + fabsf(dot(sub(*p, bvh_box(&w->rough.tree).lo), to))));
        if (!wide_ray(&w->rough.wide, from, mul(to, -1.f), size * 8.f, &hit)) return false;
        *p = sub(from, mul(to, hit.t));
    } else if (bvh_nearest(&w->rough.tree, *p, 1e9f, &near)) { *p = near.at; *far = near.d; }
    return true;
}
static Why amiss(Works *w, const ClayStep *s, float far) {
    const V3 p = s->at.p[0];
    const char *which = s->n ? solid_why(w->say, " %u", s->n) : "";
    const char *what = s->is == CLAY_LINE ? "draw() line" : "swell()";
    Box3 b = bvh_box(&w->rough.tree);
    if (far > 0.f) return solid_why(w->say, "%s%s, from (%.3f, %.3f, %.3f) m, lies %.3f m off the form, which goes from (%.3f, %.3f, %.3f) to (%.3f, %.3f, %.3f)", what, which, (double)p.c[0], (double)p.c[1], (double)p.c[2], (double)far, (double)b.lo.c[0], (double)b.lo.c[1], (double)b.lo.c[2], (double)b.hi.c[0], (double)b.hi.c[1], (double)b.hi.c[2]);
    return solid_why(w->say, "%s%s, from (%.3f, %.3f, %.3f) m, meets nothing: seen that way the form is not behind it", what, which, (double)p.c[0], (double)p.c[1], (double)p.c[2]);
}
static Why line(Works *w, Mem *own, const ClayStep *s, uint32_t first) {
    Why bad = rough_of(w, first);
    if (bad) return bad;
    V3s flat = {0};
    for (size_t i = 0; i < s->at.n; i++) PUSH(own, flat, v3(1.f, 1.f, 0.f));
    Rounds l = rounds(own, &s->at, &flat, s->at.n < 3 ? 1 : PER_SPAN * 20);
    // Its pieces are short beside its width, and shorter where it bends: `far`, how long it is up to each place; `go`, with what it has turned.
    float size = len(sub(bvh_box(&w->rough.tree).hi, bvh_box(&w->rough.tree).lo)), thin = leastf(s->wide.lo, s->wide.hi);
    Floats far = {0}, go = {0};
    SIZED(own, far, l.n);
    SIZED(own, go, l.n);
    far.p[0] = go.p[0] = 0.f;
    for (size_t i = 1; i < l.n; i++) {
        V3 e = sub(l.p[i].p, l.p[i - 1].p), a = i > 1 ? sub(l.p[i - 1].p, l.p[i - 2].p) : e, b = i + 1 < l.n ? sub(l.p[i + 1].p, l.p[i].p) : e;
        float turn = acosf(withinf(dot(unit(a), unit(e)), -1.f, 1.f)) + acosf(withinf(dot(unit(e), unit(b)), -1.f, 1.f));
        far.p[i] = far.p[i - 1] + len(e);
        go.p[i] = go.p[i - 1] + len(e) + thin * 0.75f * turn;
    }
    float long_ = far.p[l.n - 1], all = go.p[l.n - 1];
    size_t n = l.n < 2 ? 1 : (size_t)withinf(ceilf(all / mostf(thin * 0.25f, size * 0.002f)), 2.f, 2000.f), at = 0;
    ClayPiece q = {.is = PIECE_DAB, .k = (w->f.raised + mostf(fabsf(s->high.lo), fabsf(s->high.hi))) * 2.f, .mark = marked(w, s->mark), .from = (uint32_t)w->f.segs.n, .box = none_yet()};
    ClayTolds room = {0};
    ClaySeg g = {0};
    bool have = false;
    for (size_t i = 0; i <= n; i++) {
        float want = (float)i / (float)n * all, t = (float)i / (float)n;
        while (at + 2 < l.n && go.p[at + 1] < want) at++;
        V3 p = l.p[at].p;
        if (l.n > 1) {
            float on = withinf((want - go.p[at]) / mostf(go.p[at + 1] - go.p[at], 1e-12f), 0.f, 1.f);
            p = lerp(p, l.p[at + 1].p, on);
            t = (far.p[at] + (far.p[at + 1] - far.p[at]) * on) / mostf(long_, 1e-12f);
        }
        float off;
        if (!found(w, s, size, &p, &off)) { have = false; continue; }
        if (off > size * 0.5f) return amiss(w, s, off);
        V3 up = settled(w, own, &room, &p, 4);
        // Its ends run out thin, and level: what falls off steeply there leaves a crescent.
        float in = s->taper > 0.f && l.n > 1 ? withinf(leastf(t, 1.f - t) / s->taper, 0.f, 1.f) : 1.f, by = sqrtf(in * (2.f - in));
        float wide_ = (s->wide.lo + (s->wide.hi - s->wide.lo) * t) * (0.4f + 0.6f * by), high = (s->high.lo + (s->high.hi - s->high.lo) * t) * in * in * (3.f - 2.f * in);
        // Two sides of a fold are not one line: where it jumps in depth it is broken off.
        if (have && len(sub(p, g.a)) > mostf(all / (float)n * 5.f, thin * 3.f)) have = false;
        g.b = p; g.x[1] = up; g.rx[1] = wide_; g.ry[1] = high;
        if (have || n == 1) { if (!have) { g.a = p; g.x[0] = up; g.rx[0] = wide_; g.ry[0] = high; } V3 e = sub(g.b, g.a); g.over = 1.f / mostf(dot(e, e), 1e-16f); PUSH(w->mem, w->f.segs, g); }
        over(&q.box, p, wide_ * 1.42f);
        w->f.raised = mostf(w->f.raised, fabsf(high));
        g.a = p; g.x[0] = up; g.rx[0] = wide_; g.ry[0] = high;
        have = true;
        if (n == 1) break;
    }
    // How both go over from one piece to the next; flat where it is broken off.
    q.to = (uint32_t)w->f.segs.n;
    for (uint32_t i = q.from; i < q.to; i++) {
        ClaySeg *o = &w->f.segs.p[i];
        const ClaySeg *p = i > q.from && len(sub(o[-1].b, o->a)) == 0.f ? o - 1 : NULL, *z = i + 1 < q.to && len(sub(o[1].a, o->b)) == 0.f ? o + 1 : NULL;
        const V3 e = unit(sub(o->b, o->a)), a = p ? add(e, unit(sub(p->b, p->a))) : e, b = z ? add(e, unit(sub(z->b, z->a))) : e;
        o->bent = true; o->end[0] = !p; o->end[1] = !z;
        o->pa = unit(sub(a, mul(o->x[0], dot(a, o->x[0])))); o->pb = unit(sub(b, mul(o->x[1], dot(b, o->x[1]))));
        o->sx[0] = p ? 0.5f * (o->rx[1] - p->rx[0]) : o->rx[1] - o->rx[0]; o->sx[1] = z ? 0.5f * (z->rx[1] - o->rx[0]) : o->rx[1] - o->rx[0];
        o->sy[0] = p ? 0.5f * (o->ry[1] - p->ry[0]) : 0.f; o->sy[1] = z ? 0.5f * (z->ry[1] - o->ry[0]) : 0.f;
    }
    if (q.to == q.from) return amiss(w, s, 0.f);
    put_in(w, q);
    return NULL;
}
typedef struct { V3 p, up, side; float in; } Laid1;
LIST(Laid1, Laids);
/// What a place gives another so far off, 1 at none.
static float gives(float d, float wide) { float k = mostf(1.f - d * d / (wide * wide), 0.f); return k * k * k; }
static Why swell(Works *w, Mem *own, const ClayStep *s, uint32_t first) {
    Why bad = rough_of(w, first);
    if (bad) return bad;
    const float wide = s->wide.lo, high = s->high.lo, size = len(sub(bvh_box(&w->rough.tree).hi, bvh_box(&w->rough.tree).lo));
    V3s flat = {0};
    for (size_t i = 0; i < s->at.n; i++) PUSH(own, flat, v3(1.f, 1.f, 0.f));
    const Rounds l = rounds(own, &s->at, &flat, s->at.n < 3 ? 1 : PER_SPAN * 20);
    float long_ = 0.f, go = 0.f;
    for (size_t i = 1; i < l.n; i++) long_ += len(sub(l.p[i].p, l.p[i - 1].p));
    const size_t n = long_ > 0.f ? (size_t)withinf(ceilf(long_ / mostf(wide * 0.2f, size * 0.002f)), 2.f, 2000.f) : 0;
    Laids o = {0};
    ClayTolds room = {0};
    for (size_t i = 0, at = 0; i <= n; i++) {
        Laid1 a = {.p = l.p[0].p, .in = 1.f};
        if (n) {
            const float t = (float)i / (float)n, want = t * long_;
            while (at + 2 < l.n && go + len(sub(l.p[at + 1].p, l.p[at].p)) < want) { go += len(sub(l.p[at + 1].p, l.p[at].p)); at++; }
            a.p = lerp(l.p[at].p, l.p[at + 1].p, withinf((want - go) / mostf(len(sub(l.p[at + 1].p, l.p[at].p)), 1e-12f), 0.f, 1.f));
            if (s->taper > 0.f) { a.in = withinf(leastf(t, 1.f - t) / s->taper, 0.f, 1.f); a.in *= 2.f - a.in; }
        }
        float off;
        if (!found(w, s, size, &a.p, &off)) continue;
        if (off > size * 0.5f) return amiss(w, s, off);
        a.up = settled(w, own, &room, &a.p, 4);
        PUSH(own, o, a);
    }
    // Over a crease between two forms it goes on evenly, not down one side and up the other.
    const float each = n ? long_ / (float)n : 0.f;
    for (int times = 0; times < 3; times++) {
        Laids was = {0};
        SIZED(own, was, o.n);
        copy(was.p, o.p, o.n * sizeof *o.p);
        for (size_t i = 1; i + 1 < o.n; i++) {
            const Laid1 *a = &was.p[i - 1], *b = &was.p[i], *c = &was.p[i + 1];
            if (len(sub(a->p, b->p)) > each * 3.f || len(sub(c->p, b->p)) > each * 3.f) continue;
            const V3 up = add(add(a->up, c->up), mul(b->up, 2.f));
            if (len(up) > 1e-3f) o.p[i].up = unit(up);
            if (times) continue;
            o.p[i].p = add(mul(b->p, 0.5f), mul(add(a->p, c->p), 0.25f));
            settled(w, own, &room, &o.p[i].p, 3);
        }
    }
    float most_ = 0.f, vote = 0.f;
    for (size_t i = 0; i < o.n; i++) {
        float sum = 0.f;
        for (size_t k = 0; k < o.n; k++) sum += o.p[k].in * gives(len(sub(o.p[i].p, o.p[k].p)), wide);
        most_ = mostf(most_, sum);
    }
    if (!(most_ > 1e-6f)) return amiss(w, s, 0.f);
    if (s->more.n) {
        V3 to = s->more.p[0];
        float off;
        found(w, s, size, &to, &off);
        for (size_t i = 0; i < o.n; i++) {
            const V3 on = sub(o.p[i + 1 < o.n ? i + 1 : i].p, o.p[i ? i - 1 : 0].p), d = sub(to, o.p[i].p), across = sub(d, mul(o.p[i].up, dot(d, o.p[i].up)));
            o.p[i].side = o.n > 1 ? cross(on, o.p[i].up) : across;
            if (len(o.p[i].side) > 0.f) o.p[i].side = unit(o.p[i].side);
            if (len(across) > 0.f) vote += dot(unit(across), o.p[i].side) / (float)o.n;
        }
        if (fabsf(vote) < 0.05f) return solid_why(w->say, "swell()%s%.0u: the place on its higher side, (%.3f, %.3f, %.3f) m, lies on the line itself: one well beside it", s->n ? " " : "", s->n, (double)to.c[0], (double)to.c[1], (double)to.c[2]);
    }
    ClayPiece q = {.is = PIECE_DAB, .soft = true, .step = s->more.n > 0, .r = v3(wide, 0.f, 0.f), .high = high, .k = (w->f.raised + fabsf(high)) * 2.f, .mark = marked(w, s->mark), .from = (uint32_t)w->f.segs.n, .box = none_yet()};
    for (size_t i = 0; i < o.n; i++) {
        const Laid1 *a = &o.p[i];
        const V3 side = vote < 0.f ? mul(a->side, -1.f) : a->side;
        PUSH(w->mem, w->f.segs, (ClaySeg){.a = a->p, .b = a->p, .x = {a->up, a->up}, .y = {side, side}, .rx = {wide, wide}, .ry = {a->in / most_, a->in / most_}});
        over(&q.box, a->p, wide);
    }
    q.to = (uint32_t)w->f.segs.n;
    w->f.raised = mostf(w->f.raised, fabsf(high));
    w->f.soft = true;
    put_in(w, q);
    return NULL;
}
enum { STEPS = 9 };
typedef struct { V3 p[STEPS], n[STEPS]; float wide, high; int many; } Stroke;
LIST(Stroke, Strokes);
typedef struct { const Works *w; const ClayStep *s; Reals sums; const Floats *where; V3 long_way; Strokes out; int spare[CLAY_MARKS], spares; } Strewn;
static V3 way_at(const Strewn *t, V3 p, V3 n, float turn) {
    const ClayStep *s = t->s;
    V3 way = s->at.n ? v3(0.f, 0.f, 0.f) : t->long_way;
    for (size_t i = 0; i < s->at.n; i++) { V3 d = sub(p, s->at.p[i]); way = add(way, mul(unit(s->by.p[i]), 1.f / (dot(d, d) + 1e-10f))); }
    way = unit(way);
    way = sub(way, mul(n, dot(way, n)));
    if (len(way) < 1e-3f) way = cross(n, fabsf(n.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f));
    way = unit(way);
    return add(mul(way, cosf(turn)), mul(cross(n, way), sinf(turn)));
}
/// How much of a stroke stands at a place, by how much of what it keeps off is there or `wide` round it: 1 all, 0 none.
static float spared(const Strewn *t, Mem *own, ClayTolds *room, V3 p, V3 n, float wide) {
    const Works *w = t->w;
    F8 d, marks[CLAY_MARKS];
    Clay8 at;
    const V3 x = unit(cross(n, fabsf(n.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(n, x);
    for (int e = 0; e < LANES; e++) {
        const float turn = TAU32 * (float)e / (float)(LANES - 1);
        const V3 q = e == LANES - 1 ? p : add(p, add(mul(x, cosf(turn) * wide), mul(y, sinf(turn) * wide)));
        for (int k = 0; k < 3; k++) at.c[k][e] = q.c[k];
    }
    clay_felt(&w->f, own, p, w->rough.h * 3.5f + wide, w->rough.first, true, room);
    clay_eight(&w->f, room->p, room->n, &at, &d, marks, w->marks);
    float most_ = 0.f;
    for (int i = 0; i < t->spares; i++) for (int e = 0; e < LANES; e++) most_ = mostf(most_, marks[t->spare[i]][e]);
    return withinf(1.f - most_ * 2.f, 0.f, 1.f);
}
static void strewing(void *of, size_t from, size_t to) {
    Strewn *t = of;
    const Works *w = t->w;
    const ClayStep *s = t->s;
    const Net *net = &w->rough.net;
    Mem own;
    mem_open(&own);
    ClayTolds room = {0};
    float scale = 1.f / mostf(s->length.hi * 5.f, w->rough.h * 6.f);
    for (size_t i = from; i < to; i++) {
        Stroke *o = &t->out.p[i];
        *o = (Stroke){0};
        Rolls r = rolls_new(s->seed, i);
        for (int go = 0; go < 12 && !o->many; go++) {
            size_t f = rolls_pick(&r, t->sums);
            float a = (float)rolls_next(&r), b = (float)rolls_next(&r), over_ = (float)rolls_next(&r), bare = (float)rolls_next(&r);
            if (a + b > 1.f) { a = 1.f - a; b = 1.f - b; }
            const uint32_t *v = AT(net->tris, f).v;
            const float c[3] = {1.f - a - b, a, b};
            V3 p = v3(0.f, 0.f, 0.f);
            float where = 0.f;
            for (int k = 0; k < 3; k++) { p = add(p, mul(AT(net->p, v[k]), c[k])); where += t->where ? AT(*t->where, v[k]) * c[k] : c[k]; }
            if (over_ > where) continue;
            if (s->boxed) { bool in = true; for (int k = 0; k < 3; k++) in &= p.c[k] >= s->within.lo.c[k] && p.c[k] <= s->within.hi.c[k]; if (!in) continue; }
            if (s->patchy > 0.f) { float x = noise_smooth(mul(p, scale), s->seed + 7u, (Wrap){0}) * 0.5f + 0.5f; if (bare < withinf((s->patchy - x) * 4.f + 0.5f, 0.f, 1.f)) continue; }
            float long_ = s->length.lo + (s->length.hi - s->length.lo) * (float)rolls_next(&r);
            o->wide = s->wide.lo + (s->wide.hi - s->wide.lo) * (float)rolls_next(&r);
            o->high = s->high.lo + (s->high.hi - s->high.lo) * (float)rolls_next(&r);
            float stray = (float)rolls_from(&r, -1., 1.), phase = (float)rolls_next(&r) * TAU32, turn = turned_deg(s->spread) * (0.6f * noise_smooth(mul(p, scale), s->seed + 3u, (Wrap){0}) + 0.4f * stray);
            int many = long_ > 0.f ? (int)withinf(ceilf(long_ / mostf(o->wide * 1.2f, 1e-9f)) + 1.f, 3.f, (float)STEPS) : 1;
            V3 n = settled(w, &own, &room, &p, 3);
            for (int k = 0; k < many; k++) {
                // It ends before what it keeps off, and does not come up again behind it.
                if (t->spares && !(spared(t, &own, &room, p, n, o->wide * 1.42f) > 0.5f)) { many = k > 1 ? k : 0; break; }
                o->p[k] = p;
                o->n[k] = n;
                if (k + 1 == many) break;
                V3 way = way_at(t, p, n, turn + turned_deg(s->curl) * sinf(phase + TAU32 * (float)k / (float)(many - 1)));
                p = add(p, mul(way, long_ / (float)(many - 1)));
                V3 m = settled(w, &own, &room, &p, 2);
                if (len(m) > 0.5f) n = m;
            }
            o->many = many;
        }
    }
    mem_close(&own);
}
/// For a look alone: how far apart its points are; 0 where it is made as it is.
static float looked(const Works *w) { return w->by->look != 0.f ? solid_look(w->by, w->rough.size) : 0.f; }
/// And what is lower than about this does not show there.
static float shown(const Works *w) { return w->by->close ? w->by->close->fine : looked(w); }
static Why strokes(Works *w, Mem *own, const ClayStep *s, uint32_t first) {
    Why bad = rough_of(w, first);
    if (bad) return bad;
    // Lower than what shows.
    if (s->is == CLAY_STROKES && mostf(fabsf(s->high.lo), fabsf(s->high.hi)) < 0.35f * shown(w)) return NULL;
    const Net *net = &w->rough.net;
    Strewn t = {.w = w, .s = s};
    Floats where = {0};
    if (s->where) {
        const struct Field *one = s->where;
        bad = w->by->sculpt->numbers(w->by->sculpt->of, own, net, w->rough.ways, &one, 1, w->rough.h, w->by->threads, &where);
        if (bad) return bad;
        for (size_t i = 0; i < where.n; i++) where.p[i] = withinf(where.p[i], 0.f, 1.f);
        t.where = &where;
    }
    for (uint32_t i = 0; i < s->spares && t.spares < CLAY_MARKS; i++) {
        int at = -1;
        for (int k = 0; k < w->rough.marks; k++) if (!strcmp(w->names[k], s->spare[i])) at = k;
        bool there = false;
        for (size_t k = first; at >= 0 && k < w->f.pieces.n; k++) { const ClayPiece *q = &w->f.pieces.p[k]; there |= q->is != PIECE_DAB && (q->mark == at || (q->is == PIECE_BODY && q->body->marks[at])); }
        if (!there) return solid_why(w->say, "spare=\"%s\": no form made before it shows that mark; ball(), limb(), flap(), add() and set() take mark=", s->spare[i]);
        t.spare[t.spares++] = at;
    }
    // Which way it is longest: strokes go so when nothing is said.
    V3 size = sub(bvh_box(&w->rough.tree).hi, bvh_box(&w->rough.tree).lo);
    int axis = size.c[2] >= size.c[0] && size.c[2] >= size.c[1] ? 2 : size.c[0] >= size.c[1] ? 0 : 1;
    t.long_way = v3(0.f, 0.f, 0.f);
    t.long_way.c[axis] = axis == 2 ? -1.f : 1.f;
    double all = 0., sum = 0.;
    for (size_t f = 0; f < net->tris.n; f++) {
        const uint32_t *v = net->tris.p[f].v;
        V3 a = AT(net->p, v[0]), b = AT(net->p, v[1]), c = AT(net->p, v[2]);
        double area = 0.5 * (double)len(cross(sub(b, a), sub(c, a))), part = area;
        if (s->boxed) { V3 lo = lower(a, lower(b, c)), hi = upper(a, upper(b, c)); for (int k = 0; k < 3; k++) if (hi.c[k] < s->within.lo.c[k] || lo.c[k] > s->within.hi.c[k]) part = 0.; }
        if (t.where) { float most_ = mostf(AT(where, v[0]), mostf(AT(where, v[1]), AT(where, v[2]))); sum += part * (double)((AT(where, v[0]) + AT(where, v[1]) + AT(where, v[2])) / 3.f); if (most_ <= 0.f) part = 0.; } else sum += part;
        all += part;
        PUSH(own, t.sums, all);
    }
    if (!(sum > 0.)) return "strokes find no skin to lie on: within= or where= leaves none";
    double one = (double)(s->wide.lo + s->wide.hi) * mostf((s->length.lo + s->length.hi) * 0.5f, s->wide.lo + s->wide.hi) * 0.7, n = s->n ? s->n : ceil(sum / most(one, 1e-12));
    if (n > (double)STROKES_MOST) return solid_why(w->say, "%.0f strokes would cover it, %d is the most: larger ones, or fewer by n=", n, (int)STROKES_MOST);
    SIZED(own, t.out, place(n));
    share(t.out.n, 64, w->by->threads, strewing, &t);
    int mark = marked(w, s->mark);
    float raised = w->f.raised;             // by those before
    for (size_t i = 0; i < t.out.n; i++) {
        const Stroke *o = &t.out.p[i];
        if (!o->many) continue;
        if (s->is == CLAY_LOCKS && o->many > 1) {
            Rounds l = {0};
            float up = 0.f, long_ = 0.f;
            for (int k = 1; k < o->many; k++) long_ += len(sub(o->p[k], o->p[k - 1]));
            for (int k = 0; k < o->many; k++) {
                float u = (float)k / (float)(o->many - 1), thick = 1.f - 0.8f * u * u * u;
                up = s->lift * long_ * u * u + o->high * 0.35f;
                PUSH(own, l, (Round){.p = add(o->p[k], mul(o->n[k], up)), .by = v3(o->wide * thick * (0.7f + 0.3f * sinf(PI32 * leastf(u * 1.4f, 1.f))), o->high * thick, 0.f)});
            }
            for (size_t k = 0; k < l.n; k++) { const Round *a = &l.p[k ? k - 1 : 0], *b = &l.p[k + 1 < l.n ? k + 1 : k]; float s = k && k + 1 < l.n ? 0.5f : 1.f; l.p[k].pp = mul(sub(b->p, a->p), s); l.p[k].pby = mul(sub(b->by, a->by), s); }
            bar(w, &l, o->n[0], (ClayPiece){.how = CLAY_JOIN, .k = s->join < 0.f ? o->high * 0.4f : s->join, .mark = mark, .strands = s->strands, .deep = s->strands ? s->deep > 0.f ? s->deep : o->high * 0.2f : 0.f, .turn = (float)(i % 97)});
            continue;
        }
        ClayPiece q = {.is = PIECE_DAB, .k = raised * 2.f, .mark = mark, .from = (uint32_t)w->f.segs.n, .box = none_yet()};
        float rx[STEPS], ry[STEPS];
        for (int k = 0; k < o->many; k++) {
            float u = o->many > 1 ? (float)k / (float)(o->many - 1) : 0.5f, by = sinf(PI32 * (0.08f + 0.84f * u));
            rx[k] = o->wide * (0.35f + 0.65f * by); ry[k] = o->high * by;
            over(&q.box, o->p[k], rx[k] * 1.42f);
        }
        for (int k = 0; k + 1 < o->many || !k; k++) {
            int e = o->many > 1 ? k + 1 : k;
            V3 d = sub(o->p[e], o->p[k]);
            PUSH(w->mem, w->f.segs, (ClaySeg){.a = o->p[k], .b = o->p[e], .x = {o->n[k], o->n[e]}, .rx = {rx[k], rx[e]}, .ry = {ry[k], ry[e]}, .over = 1.f / mostf(dot(d, d), 1e-16f)});
        }
        q.to = (uint32_t)w->f.segs.n;
        w->f.raised = mostf(w->f.raised, fabsf(o->high));
        put_in(w, q);
    }
    return NULL;
}

// ---- its skin
static float suits(Works *w) {
    if (looked(w) > 0.f) return mostf(w->fine, looked(w));
    if (w->fine > 0.f) return w->fine;
    // About a million triangles; more where strokes are finer than that shows, up to what pictures of it show.
    float size = sqrtf(net_area(&w->rough.net, w->by->threads));
    return mostf(leastf(size / 650.f, w->narrow / 1.8f), size / 1300.f);
}
/// `close`: what these frames see of it, as fine as that shows; NULL: all of it.
static Why skinned(Works *w, uint32_t first, const SolidClose *close, Net *out) {
    Why bad = rough_of(w, first);
    if (bad) return bad;
    if (!(w->h > 0.f) || looked(w) > 0.f) w->h = suits(w);
    const float h = close ? w->cut_h = mostf(w->fine, mostf(close->fine, w->rough.size / 8000.f)) : w->h;
    double area = (double)net_area(&w->rough.net, w->by->threads), many = area / ((double)w->h * (double)w->h);
    if (many > 1.2e7 && !close) return solid_why(w->say, "fine=%s makes %.0f million points; %.5f fits", solid_real32(w->say, w->h), many / 1e6, sqrt(area / 1.1e7));
    Box3 box = none_yet();
    for (size_t i = first; i < w->f.pieces.n; i++) { const ClayPiece *q = &w->f.pieces.p[i]; if ((q->is <= PIECE_BODY && q->how == CLAY_JOIN) || q->is == PIECE_DAB) { box.lo = lower(box.lo, q->box.lo); box.hi = upper(box.hi, q->box.hi); } }
    ClaySkin k;
    w->f.close = close;
    bad = clay_skin(w->mem, &w->f, first, box, h, w->marks, false, &k);
    w->f.close = NULL;
    if (bad) return bad;
    *out = (Net){.p = k.p, .tris = k.tris};
    for (int i = 0; i < w->marks; i++) PUSH(w->mem, out->marks, (NetMark){w->names[i], k.marks[i]});
    // Crumbs a cut leaves are nobody's work.
    net_drop_crumbs(w->mem, out, w->by->look != 0.f ? 6 : 64);
    return out->tris.n ? NULL : "nothing is left of it";
}

// ---- what only moves the skin
typedef struct { const Net *n; const Around *a; const ClayStep *s; V3s to; Floats weight; const double *by; } Moving_;
static void weighing(void *of, size_t from, size_t to) {
    Moving_ *w = of;
    for (size_t v = from; v < to; v++) {
        float best = 0.f;
        for (size_t i = 0; i < w->s->at.n; i++) { float d = len(sub(w->n->p.p[v], w->s->at.p[i])) / w->s->by.p[i].c[0], t = withinf(1.5f - 1.5f * d, 0.f, 1.f); best = mostf(best, t * t * (3.f - 2.f * t)); }
        w->weight.p[v] = best;
    }
}
static void evening(void *of, size_t from, size_t to) {
    Moving_ *w = of;
    for (size_t v = from; v < to; v++) {
        V3 p = w->n->p.p[v], mid = v3(0.f, 0.f, 0.f);
        w->to.p[v] = p;
        if (!(w->weight.p[v] > 0.f)) continue;
        uint32_t a = AT(w->a->start, v), z = AT(w->a->start, v + 1);
        if (a == z) continue;
        for (uint32_t i = a; i < z; i++) { uint32_t c = AT(w->a->corners, i); mid = add(mid, w->n->p.p[AT(w->n->tris, c / 3).v[(c + 1) % 3]]); }
        w->to.p[v] = lerp(p, mul(mid, 1.f / (float)(z - a)), 0.6f * w->weight.p[v]);
    }
}
static double near_of(const ClayStep *s, V3 a, V3 b) {
    double d = (double)len(sub(a, b)), r = (double)s->reach;
    if (!(r > 0.)) return -d;
    d = most(1. - d / r, 0.);
    return d * d * d * d * (4. * (double)len(sub(a, b)) / r + 1.);
}
static void pulling(void *of, size_t from, size_t to) {
    Moving_ *w = of;
    size_t n = w->s->at.n, row = n + 4;
    for (size_t v = from; v < to; v++) {
        V3 p = w->n->p.p[v];
        double d[3];
        for (size_t k = 0; k < 3; k++) d[k] = w->s->reach > 0.f ? 0. : w->by[n * row + n + 1 + k];
        for (size_t i = 0; i < n; i++) { double b = near_of(w->s, p, w->s->at.p[i]); for (size_t k = 0; k < 3; k++) d[k] += b * w->by[i * row + n + 1 + k]; }
        w->to.p[v] = add(p, v3((float)d[0], (float)d[1], (float)d[2]));
    }
}
/// Where a pull that is seen on a picture takes hold: the skin that lies foremost there, or beside the form the nearest of its outline. It goes as far as
/// was drawn, as deep as it was.
typedef struct { const Net *n; const ClayStep *s; float near; V3s at, by; } Taken;
static V3 mirrored(const ClayStep *s, V3 p) { return sub(p, mul(s->within.hi, 2.f * dot(sub(p, s->within.lo), s->within.hi))); }
static void taking(void *of, size_t from, size_t to) {      // `by` is asked for a pull alone
    Taken *t = of;
    const ClayStep *s = t->s;
    for (size_t i = from; i < to; i++) {
        const V3 at = s->at.p[i];
        const bool other_ = s->cast && s->boxed && i < s->more.n && s->more.p[i].c[0] > 1.f;
        V3 a = other_ ? mirrored(s, at) : at, best = at;
        if (s->cast && i < s->more.n && s->more.p[i].c[0] > 0.f) {
            float off = 1e30f, deep = -1e30f;
            for (size_t k = 0; k < t->n->p.n; k++) {
                V3 d = sub(other_ ? mirrored(s, t->n->p.p[k]) : t->n->p.p[k], a);
                // From a lens near by a place farther back is seen nearer the middle: held against where the line of sight is at that depth.
                if (s->near) { const V3 to = sub(a, s->eye); const float on = dot(to, s->ways[2]); if (fabsf(on) > 1e-9f) d = add(sub(d, mul(to, dot(d, s->ways[2]) / on)), mul(s->ways[2], dot(d, s->ways[2]))); }
                float x = dot(d, s->ways[0]), y = dot(d, s->ways[1]), z = dot(d, s->ways[2]), r = mostf(sqrtf(x * x + y * y), t->near);
                if (r < off || (r == off && z > deep)) { off = r; deep = z; best = t->n->p.p[k]; }
            }
        }
        t->at.p[i] = best;
        if (t->by.n) t->by.p[i] = add(best, sub(s->by.p[i], at));
    }
}
static Why moved(Works *w, Mem *own, const ClayStep *s, uint32_t first) {
    Net *n = &w->frozen;
    if (s->is == CLAY_SOFTEN && w->by->look != 0.f) {
        // Evened out over less than shows.
        const Why no = rough_of(w, first);
        float most_ = 0.f;
        for (size_t i = 0; i < s->by.n; i++) most_ = mostf(most_, s->by.p[i].c[1]);
        if (no || most_ < 2.5f * shown(w)) return no;
    }
    // Several such steps after one another are done on one skin.
    if (!(n->tris.n && w->frozen_at == w->f.pieces.n)) {
        Why bad = skinned(w, first, NULL, n);
        if (bad) return bad;
        w->cut = (Net){0};
        // None of it may be in the frames.
        if (w->by->close && skinned(w, first, w->by->close, &w->cut)) w->cut = (Net){0};
    }
    Moving_ m = {.n = n, .s = s};
    unsigned threads = w->by->threads;
    if (s->is == CLAY_SOFTEN) {
        float by = 0.f;
        for (size_t i = 0; i < s->by.n; i++) by = mostf(by, s->by.p[i].c[1]);
        Taken held = {.n = n, .s = s, .near = w->h * 1.5f};
        SIZED(own, held.at, s->at.n);
        share(s->at.n, 1, threads, taking, &held);
        ClayStep there = *s;
        there.at = held.at;
        m.s = &there;
        for (int go = 0; go < (w->cut.tris.n ? 2 : 1); go++) {
            const float h = go ? w->cut_h : w->h;
            if (go) { m.n = n = &w->cut; m.to = (V3s){0}; m.weight = (Floats){0}; }
            Around a = net_round(own, n);
            m.a = &a;
            SIZED(own, m.weight, n->p.n);
            share(n->p.n, 4096, threads, weighing, &m);
            int times = (int)withinf(ceilf(by * by / (h * h) * 1.7f), 1.f, 400.f);
            for (int t = 0; t < times; t++) {
                if (!t) SIZED(own, m.to, n->p.n);
                share(n->p.n, 4096, threads, evening, &m);
                copy(n->p.p, m.to.p, n->p.n * sizeof *n->p.p);
            }
        }
    } else {
        size_t many = s->at.n, row = many + 4;
        Reals a = {0};
        Taken held = {.n = n, .s = s, .near = w->h * 1.5f};
        SIZED(own, held.at, many);
        SIZED(own, held.by, many);
        share(many, 1, threads, taking, &held);
        // One and its image that take hold of one place on the middle are one.
        if (s->cast && s->boxed) {
            size_t left = 0;
            for (size_t i = 0; i < many; i++) {
                bool same = false;
                for (size_t k = 0; k < left && s->more.p[i].c[0] > 1.f; k++) same |= len(sub(held.at.p[i], held.at.p[k])) < w->h;
                if (!same) { held.at.p[left] = held.at.p[i]; held.by.p[left++] = held.by.p[i]; }
            }
            many = held.at.n = held.by.n = left;
            row = many + 4;
        }
        SIZED(own, a, (many + 1) * row);
        FILL(a, 0.);
        ClayStep there = *s;
        there.at = held.at;
        there.by = held.by;
        s = m.s = &there;
        for (size_t i = 0; i < many; i++) {
            for (size_t k = 0; k < many; k++) a.p[i * row + k] = near_of(s, s->at.p[i], s->at.p[k]);
            a.p[i * row + many] = a.p[many * row + i] = s->reach > 0.f ? 0. : 1.;
            for (size_t k = 0; k < 3; k++) a.p[i * row + many + 1 + k] = (double)(s->by.p[i].c[k] - s->at.p[i].c[k]);
        }
        if (s->reach > 0.f) a.p[many * row + many] = 1.;
        for (size_t i = 0; i < many; i++) for (size_t k = 0; k < i; k++) if (!(len(sub(s->at.p[i], s->at.p[k])) > w->h * 0.01f)) return solid_why(w->say, "pull: its pairs %zu and %zu take hold of the same place, (%.4f, %.4f, %.4f): one is enough; many such say that the form is not where the picture has it", k + 1, i + 1, (double)s->at.p[i].c[0], (double)s->at.p[i].c[1], (double)s->at.p[i].c[2]);
        if (!solved(a.p, many + 1, 3)) return "pull: its places say no one answer: some lie on one another";
        m.by = a.p;
        for (int go = 0; go < (w->cut.tris.n ? 2 : 1); go++) {
            if (go) { m.n = n = &w->cut; m.to = (V3s){0}; }
            SIZED(own, m.to, n->p.n);
            share(n->p.n, 4096, threads, pulling, &m);
            copy(n->p.p, m.to.p, n->p.n * sizeof *n->p.p);
        }
    }
    for (size_t i = first; i < w->f.pieces.n; i++) w->f.pieces.p[i].is = PIECE_GONE;
    w->frozen_at = (uint32_t)w->f.pieces.n;
    w->rough.forms = UINT32_MAX;
    return NULL;
}
/// What was frozen is a body again, for what comes after.
static void thawed(Works *w) {
    if (!w->frozen.tris.n || w->frozen_at != w->f.pieces.n) return;
    ClayPiece q = bodied(w, kept_net(w->mem, w->frozen));
    if (w->cut.tris.n) q.part = bodied(w, kept_net(w->mem, w->cut)).body;
    put_in(w, q);
    w->frozen = w->cut = (Net){0};
}
// ---- a part set on the skin
typedef struct { Xf on; float size; } Lying;
static Why lie(Works *w, Mem *own, const ClayStep *s, uint32_t first, Lying *out) {
    Why bad = rough_of(w, first);
    if (bad) return bad;
    const float size = len(sub(bvh_box(&w->rough.tree).hi, bvh_box(&w->rough.tree).lo));
    ClayTolds room = {0};
    V3 p = s->at.p[0], to = s->more.p[0];
    float off;
    if (!found(w, s, size, &p, &off) || off > size * 0.5f) return solid_why(w->say, "set(): its place, (%.3f, %.3f, %.3f) m, is not on what there is so far", (double)s->at.p[0].c[0], (double)s->at.p[0].c[1], (double)s->at.p[0].c[2]);
    if (s->strands) {
        // As deep as the skin there; what stands off it, as deep as its root.
        V3 on = to;
        if (!s->seed && found(w, s, size, &on, &off)) to = on;
        else { const V3 sees = s->near ? unit(sub(s->eye, to)) : s->ways[2]; to = add(to, mul(sees, dot(sub(p, to), s->ways[2]) / mostf(dot(sees, s->ways[2]), 0.1f))); }
    }
    V3 n = settled(w, own, &room, &p, 4);
    const float large = s->thick > 0.f ? s->thick : s->reach * len(sub(to, p));
    if (!(large > size * 1e-4f)) return "set(): `at` and `to` are the same place";
    for (int go = 0; go < 2; go++) {
        // The way the skin faces over all it will cover, not at one place of it.
        const V3 a = unit(cross(n, fabsf(n.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), b = cross(n, a);
        V3 sum = mul(n, 2.f);
        for (int i = 0; i < 12; i++) {
            const float t = TAU32 * (float)i / 12.f, r = s->spread * large * (i & 1 ? 1.f : 0.55f);
            V3 q = add(p, mul(add(mul(a, cosf(t)), mul(b, sinf(t))), r));
            Near near;
            if (!bvh_nearest(&w->rough.tree, q, large * 2.f, &near)) continue;
            q = near.at;
            sum = add(sum, settled(w, own, &room, &q, 2));
        }
        if (len(sum) > 1e-3f) n = unit(sum);
    }
    V3 x = sub(to, p), y = s->more.n > 1 ? sub(s->more.p[1], p) : s->by.p[0], z = n;
    if (!(len(x) > size * 1e-5f)) return "set(): `at` and `to` are the same place";
    if (s->seed) {
        x = unit(x);
        z = sub(n, mul(x, dot(n, x)));
        const V3 level = sub(y, mul(x, dot(y, x)));
        // Straight up from the skin that does not say which side is out, its front does; and where its front was said.
        if ((len(z) < 0.6f || s->more.n > 1) && len(level) > 1e-3f) { const V3 out_ = cross(x, unit(level)); z = dot(out_, z) < 0.f ? mul(out_, -1.f) : out_; }
        z = unit(z);
    } else {
        x = sub(x, mul(z, dot(x, z)));
        if (!(len(x) > size * 1e-5f)) return "set(): `to` lies straight over `at`: a place beside it says which way it looks";
        x = unit(x);
    }
    const V3 up = cross(z, x);
    y = dot(y, up) < 0.f ? mul(up, -1.f) : up;
    out->on = xf_none();
    for (int r = 0; r < 3; r++) { out->on.m[r][0] = (double)(x.c[r] * large); out->on.m[r][1] = (double)(y.c[r] * large); out->on.m[r][2] = (double)(z.c[r] * large); out->on.m[r][3] = (double)p.c[r]; }
    out->size = large;
    return NULL;
}
/// A step of it where it is to be.
static ClayStep lying(Works *w, const Lying *l, const ClayStep *s) {
    ClayStep o = *s;
    o.at = o.by = o.more = (V3s){0};
    for (size_t i = 0; i < s->at.n; i++) PUSH(w->mem, o.at, xf_point(&l->on, s->at.p[i]));
    for (size_t i = 0; i < s->more.n; i++) PUSH(w->mem, o.more, xf_point(&l->on, s->more.p[i]));
    for (size_t i = 0; i < s->by.n; i++) { const V3 r = s->by.p[i]; PUSH(w->mem, o.by, v3(r.c[0] * l->size, r.c[1] * l->size, s->is == CLAY_LIMB ? r.c[2] : r.c[2] * l->size)); }
    const V3 mid = xf_point(&l->on, v3(0.f, 0.f, 0.f));
    for (int k = 0; k < 3; k++) o.ways[k] = unit(sub(xf_point(&l->on, s->ways[k]), mid));
    if (o.join > 0.f) o.join *= l->size;
    o.thick *= l->size, o.fine *= l->size;
    o.wide.lo *= l->size, o.wide.hi *= l->size, o.high.lo *= l->size, o.high.hi *= l->size;
    if (s->body) { struct { Mesh *p; size_t n, cap; } one = {0}; PUSH(w->mem, one, mesh_copy(w->mem, s->body)); mesh_move(w->mem, one.p, &l->on); o.body = one.p; o.part = NULL; }   // its finer piece lies where it was asked for before
    return o;
}
/// What a set part is made of, from piece `first` on, is felt as far as the part runs into the rest, and so is what it runs into, or one of them would end in an edge there.
static void grown(Works *w, uint32_t first, float join) {
    Box3 all = {v3(1e30f, 1e30f, 1e30f), v3(-1e30f, -1e30f, -1e30f)};
    for (size_t k = first; k < w->f.pieces.n; k++) { const ClayPiece *q = &w->f.pieces.p[k]; if (q->how == CLAY_JOIN) for (int a = 0; a < 3; a++) all.lo.c[a] = leastf(all.lo.c[a], q->box.lo.c[a] - join), all.hi.c[a] = mostf(all.hi.c[a], q->box.hi.c[a] + join); }
    for (size_t k = 0; k < w->f.pieces.n; k++) {
        ClayPiece *q = &w->f.pieces.p[k];
        bool by = q->is != PIECE_OPEN && q->is != PIECE_CLOSE && q->is != PIECE_GONE && q->is != PIECE_DAB && q->more < join;
        for (int a = 0; a < 3; a++) by = by && (k >= first || (q->box.lo.c[a] <= all.hi.c[a] && q->box.hi.c[a] >= all.lo.c[a]));
        if (!by) continue;
        for (int a = 0; a < 3; a++) { q->box.lo.c[a] -= join - q->more; q->box.hi.c[a] += join - q->more; }
        q->more = join;
    }
}
/// Numbers a body can be made of: 100 km at most, and nothing without a size.
static bool fits(float x) { return x > -1e5f && x < 1e5f; }
static bool sized(float x) { return x > 1e-7f && x < 1e5f; }
static Why sane(const ClayStep *s) {
    bool ok = fits(s->join) && fits(s->reach) && fits(s->deep) && fits(s->patchy) && fits(s->spread) && fits(s->lift) && fits(s->curl) && s->taper >= 0.f && s->taper < 1e5f;
    for (size_t i = 0; i < s->at.n; i++) for (int k = 0; k < 3; k++) ok = ok && fits(s->at.p[i].c[k]);
    for (size_t i = 0; i < s->more.n; i++) for (int k = 0; k < 3; k++) ok = ok && fits(s->more.p[i].c[k]);
    for (size_t i = 0; i < s->by.n; i++) for (int k = 0; k < 3; k++) ok = ok && fits(s->by.p[i].c[k]);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) ok = ok && fits(s->ways[i].c[k]);
    switch (s->is) {
        case CLAY_BALL: ok = ok && s->at.n && s->by.n; for (int k = 0; k < 3; k++) ok = ok && sized(s->by.p[0].c[k]); break;
        case CLAY_LIMB: ok = ok && s->at.n > 1 && s->by.n == s->at.n; for (size_t i = 0; ok && i < s->by.n; i++) ok = sized(s->by.p[i].c[0]) && sized(s->by.p[i].c[1]); break;
        case CLAY_FLAP: ok = ok && s->at.n > 2 && sized(s->thick); break;
        case CLAY_BODY: ok = ok && s->body; break;
        case CLAY_LINE: ok = ok && s->at.n && sized(s->wide.lo) && sized(s->wide.hi) && fits(s->high.lo) && fits(s->high.hi); break;
        case CLAY_STROKES: case CLAY_LOCKS: ok = ok && s->by.n == s->at.n && sized(s->wide.lo) && sized(s->wide.hi) && fits(s->high.lo) && fits(s->high.hi) && s->length.lo >= 0.f && fits(s->length.hi) && s->length.hi >= 0.f && fits(s->length.lo) && (s->is == CLAY_STROKES || (sized(s->high.lo) && sized(s->high.hi))); break;
        case CLAY_SOFTEN: ok = ok && s->at.n && s->by.n == s->at.n; for (size_t i = 0; ok && i < s->by.n; i++) ok = sized(s->by.p[i].c[0]) && s->by.p[i].c[1] >= 0.f; break;
        case CLAY_PULL: ok = ok && s->at.n && s->by.n == s->at.n; break;
        case CLAY_SWELL: ok = ok && s->at.n && sized(s->wide.lo) && fits(s->high.lo); break;
        case CLAY_LAY: ok = ok && s->at.n && s->more.n && s->by.n && s->thick >= 0.f && fits(s->thick) && s->reach >= 0.f; break;
        default: break;
    }
    return ok ? NULL : "clay is made of sizes above a ten thousandth of a millimetre and below 100 km";
}
Why clay_made(Mem *mem, const Clay *c, const Makers *by, Mesh *out) {
    Mem work;
    mem_open(&work);
    Works w = {.mem = &work, .say = mem, .by = by, .fine = c->fine, .h = by->look != 0.f ? 0.f : c->fine, .narrow = 1e30f, .f = {.mem = &work, .threads = by->threads, .look = by->look != 0.f}};
    Ids firsts = {0};
    Why bad = c->fine == 0.f || sized(c->fine) ? NULL : "fine= is metres between points, above zero";
    uint32_t first = 0;
    Lying lies = {0};
    size_t until = 0;
    for (size_t i = 0; i < c->steps.n; i++) w.names_it |= c->steps.p[i].where || c->steps.p[i].spares;
    for (size_t i = 0; i < c->steps.n && !bad; i++) {
        const ClayStep there = i < until ? lying(&w, &lies, &c->steps.p[i]) : c->steps.p[i], *s = &there;
        Mem own;
        if ((bad = sane(s))) break;
        if (s->fine > 0.f) w.narrow = leastf(w.narrow, s->fine);
        if (s->is >= CLAY_LINE && s->is <= CLAY_LOCKS) w.narrow = leastf(w.narrow, leastf(s->wide.lo, s->wide.hi));
        if (s->is == CLAY_SWELL) w.narrow = leastf(w.narrow, s->wide.lo * 0.3f);
        if (by->go_on && !by->go_on(by->of)) { bad = SOLID_LEFT; break; }
        mem_open(&own);
        if (s->is != CLAY_SOFTEN && s->is != CLAY_PULL) thawed(&w);
        switch (s->is) {
            case CLAY_BALL: ball(&w, s); break;
            case CLAY_LIMB: limb(&w, &own, s); break;
            case CLAY_FLAP: bad = flap(&w, &own, s); break;
            case CLAY_BODY: {
                Net n = net_of(&work, s->body, by->threads);
                if (!n.tris.n) { bad = "a body melted into clay has no triangles"; break; }
                ClayPiece q = bodied(&w, kept_net(&work, n));
                if (!q.body->tree.tris.n) { bad = "a body melted into clay has no triangle with any width"; break; }
                if (s->part) { const Net part = net_of(&work, s->part, by->threads); if (part.tris.n) q.part = bodied(&w, kept_net(&work, part)).body; }
                V3 d = sub(q.box.hi, q.box.lo);
                q.how = s->how;
                q.k = s->join < 0.f ? leastf(d.c[0], leastf(d.c[1], d.c[2])) * (s->how == CLAY_JOIN ? 0.1f : 0.02f) : s->join;
                q.mark = marked(&w, s->mark);
                put_in(&w, q);
                break;
            }
            case CLAY_OPEN: put_in(&w, (ClayPiece){.is = PIECE_OPEN, .mark = -1}); PUSH(&work, firsts, first); first = (uint32_t)w.f.pieces.n; break;
            case CLAY_CLOSE:
                if (!firsts.n) break;
                if (s->spread > 0.f && s->join > 0.f) grown(&w, first, s->join);
                first = firsts.p[--firsts.n];
                put_in(&w, (ClayPiece){.is = PIECE_CLOSE, .how = s->how, .k = mostf(s->join, 0.f), .mark = marked(&w, s->mark)});
                break;
            case CLAY_LINE: bad = line(&w, &own, s, first); break;
            case CLAY_SWELL: bad = swell(&w, &own, s, first); break;
            case CLAY_LAY: bad = lie(&w, &own, s, first, &lies); until = i + 1 + s->n; break;
            case CLAY_STROKES: case CLAY_LOCKS: bad = strokes(&w, &own, s, first); break;
            default: bad = moved(&w, &own, s, first); break;
        }
        mem_close(&own);
    }
    if (!bad && !(w.frozen.tris.n && w.frozen_at == w.f.pieces.n)) { w.cut = (Net){0}; bad = skinned(&w, 0, by->close, &w.frozen); }
    if (!bad && w.cut.tris.n) w.frozen = w.cut;
    if (!bad) { Mesh m = net_mesh(&work, &w.frozen); *out = mesh_copy(mem, &m); }
    mem_close(&work);
    return bad;
}
