// One number of triangles for a whole asset: each part gives up, one point after another, what shows least, and of all parts together the least is taken
// till the number is reached. What shows: how far an outline or a face moves, in metres, whatever the size of the part; how far the light on it turns,
// over how large a piece; how far its picture slides. Points that stay are points there were, with the normals, pictures and marks they had.
#include <float.h>
#include "solid/in.h"

enum { MOST_ROUND = 256 };                  // faces round a point; one with more stays
static const double LIGHT = .03, SLIDE = .02, SMALL = .2, AVG = .5;      // light turned by one radian over a metre is as an eighth of a metre; a picture slid as a fiftieth of the way
static const double LINE = 1.5;         // a corner in an outline is seen sooner than as large a flat on a face
static const float TIGHT = .3f;             // how much of the room to the next skin a point may move, so that two never cross
#define NONE UINT32_MAX

typedef struct { double a[6], b[3], c, w; } Quad;       // distances to planes, squared
typedef struct { V3 n, all; V2 uv; double light; float slid; } Wedge;        // what a point wears on one side of a seam, and what it answers for of points that went to it
typedef struct { float cost; uint32_t from, to, w[2][2]; uint8_t tris; bool tight; float off; V3 at, n[2]; } Gone;       // a point goes to another, its wedges with it, and the other to where both lie best
LIST(Quad, Quads);
LIST(Wedge, Wedges);
LIST(Gone, Gones);
typedef struct {
    Mem own;
    const SparePart *in;
    const Mesh *m;                          // triangles
    V3 mid;
    V3s pos;
    Ids at, wear, first, kind, rep, rim;    // of each corner its point and its wedge, and that before anything went; of each face what kind it is; of each wedge a corner; the points on open edges
    Ids head, tail, next;                   // the corners at each point, in a chain
    Flags dead, held;
    Quads face, line;
    Wedges w;
    Floats room, small, cost;
    Ids heap, spot, aim;                    // the points by what they cost; where each is; where it would go
    Flags stale;
    Gones gone;
    float scale;                            // of its picture: how much of it a metre has
} Spare;
LIST(Spare *, SpareRefs);

static void quad_add(Quad *q, D3 n, D3 p, double w) {
    const double d = -ddot(n, p);
    for (int k = 0; k < 3; k++) { q->a[k] += w * n.c[k] * n.c[k]; q->a[3 + k] += w * n.c[k] * n.c[(k + 1) % 3]; q->b[k] += w * n.c[k] * d; }
    q->c += w * d * d;
    q->w += w;
}
static void quad_join(Quad *q, const Quad *o) { for (int k = 0; k < 6; k++) q->a[k] += o->a[k]; for (int k = 0; k < 3; k++) q->b[k] += o->b[k]; q->c += o->c; q->w += o->w; }
static double quad_at(const Quad *q, D3 p) {
    if (!(q->w > 0.)) return 0.;
    double s = q->c;
    for (int k = 0; k < 3; k++) s += p.c[k] * (q->a[k] * p.c[k] + 2. * q->a[3 + k] * p.c[(k + 1) % 3] + 2. * q->b[k]);
    return s > 0. ? s / q->w : 0.;
}

// ---- what is round a point
typedef struct { uint32_t f, x, y, w, wx, wy; } Beside;         // a face, its other two points in its order, and what the three wear
typedef struct { uint32_t p, n, in[2], w[2], wp[2]; bool cut; } Friend;        // a point joined to it: by how many faces, which, what both ends wear there; whether something ends along that edge
typedef struct { size_t n, friends; Beside of[MOST_ROUND]; Friend to[MOST_ROUND + 2]; bool bad; size_t cuts; } Round;
static uint32_t corner_after(uint32_t c, uint32_t by) { return c / 3 * 3 + (c % 3 + by) % 3; }
static void befriend(Spare *s, Round *r, uint32_t p, uint32_t f, uint32_t w, uint32_t wp) {
    size_t i = 0;
    while (i < r->friends && r->to[i].p != p) i++;
    if (i == r->friends) {
        if (i >= MOST_ROUND + 2) { r->bad = true; return; }
        r->to[r->friends++] = (Friend){.p = p, .n = 1, .in = {f, NONE}, .w = {w, NONE}, .wp = {wp, NONE}};
        return;
    }
    Friend *o = &r->to[i];
    if (o->n >= 2) { r->bad = true; return; }
    o->in[1] = f; o->w[1] = w; o->wp[1] = wp; o->n = 2;
    o->cut = o->w[0] != w || o->wp[0] != wp || AT(s->kind, o->in[0]) != AT(s->kind, f);
}
static void round_of(Spare *s, uint32_t u, Round *r) {
    r->n = r->friends = r->cuts = 0;
    r->bad = false;
    uint32_t was = NONE;
    for (uint32_t c = AT(s->head, u), after; c != NONE; c = after) {
        after = AT(s->next, c);
        if (AT(s->dead, c / 3)) {           // out of the chain
            if (was == NONE) AT(s->head, u) = after; else AT(s->next, was) = after;
            if (after == NONE) AT(s->tail, u) = was;
            continue;
        }
        was = c;
        if (r->n == MOST_ROUND) { r->bad = true; return; }
        const uint32_t a = corner_after(c, 1), b = corner_after(c, 2);
        r->of[r->n++] = (Beside){c / 3, AT(s->at, a), AT(s->at, b), AT(s->wear, c), AT(s->wear, a), AT(s->wear, b)};
    }
    for (size_t i = 0; i < r->n && !r->bad; i++) { const Beside *o = &r->of[i]; befriend(s, r, o->x, o->f, o->w, o->wx); befriend(s, r, o->y, o->f, o->w, o->wy); }
    size_t open = 0;
    for (size_t i = 0; i < r->friends; i++) { if (r->to[i].n == 1) { open++; r->to[i].cut = true; } r->cuts += r->to[i].cut; }
    // One fan of faces, whole or open once: their number tells it, with the edges walked by the faces.
    if (!r->n || (open != 0 && open != 2) || (r->cuts != 0 && r->cuts != 2)) r->bad = true;
    if (!r->bad) {
        uint32_t at = 0;                    // begins at an open edge, if there is one
        for (size_t i = 0; i < r->friends && open; i++) if (r->to[i].n == 1) { at = (uint32_t)i; break; }
        uint32_t in = r->to[at].in[0];
        size_t walked = 0;
        for (uint32_t p = r->to[at].p; in != NONE && walked < r->n; walked++) {
            const Beside *o = NULL;
            for (size_t i = 0; i < r->n; i++) if (r->of[i].f == in) { o = &r->of[i]; break; }
            p = o->x == p ? o->y : o->x;
            size_t k = 0;
            while (r->to[k].p != p) k++;
            in = r->to[k].in[0] == in ? r->to[k].in[1] : r->to[k].in[0];
            if (in == r->to[at].in[0]) { walked++; break; }
        }
        r->bad = walked != r->n;
    }
}

// ---- what it costs that a point goes to one it is joined to
typedef struct { double all; float off; bool tight; uint32_t w[2][2]; double light[2]; float slid[2]; } Price;
static V3 at_of(const Spare *s, uint32_t p) { return s->pos.p[p]; }
static bool can(const Spare *s, const Round *r, uint32_t u, const Friend *v, double geo, double most_, Price *out) {
    const V3 pu = at_of(s, u), pv = at_of(s, v->p);
    // Joined to both: only the far corners of the faces between them.
    for (size_t i = 0; i < r->friends; i++) {
        const uint32_t p = r->to[i].p;
        if (p == v->p) continue;
        bool between = false;
        for (uint32_t k = 0; k < v->n; k++) for (size_t j = 0; j < r->n; j++) if (r->of[j].f == v->in[k]) between |= r->of[j].x == p || r->of[j].y == p;
        if (between) continue;
        for (uint32_t c = AT(s->head, p); c != NONE; c = AT(s->next, c)) if (!AT(s->dead, c / 3) && (AT(s->at, corner_after(c, 1)) == v->p || AT(s->at, corner_after(c, 2)) == v->p)) return false;
    }
    *out = (Price){.w = {{NONE, NONE}, {NONE, NONE}}, .off = (float)geo};
    size_t wedges = 0;
    for (uint32_t k = 0; k < v->n; k++) {
        size_t i = 0;
        while (i < wedges && out->w[i][0] != v->w[k]) i++;
        if (i == wedges) { out->w[i][0] = v->w[k]; out->w[i][1] = v->wp[k]; wedges++; }
        else if (out->w[i][1] != v->wp[k]) return false;
    }
    double area[2] = {0., 0.};
    float best[2] = {-FLT_MAX, -FLT_MAX}, by[2][3] = {{0}};
    const Beside *on[2] = {NULL, NULL};
    for (size_t j = 0; j < r->n; j++) {
        const Beside *o = &r->of[j];
        size_t i = o->w == out->w[0][0] ? 0 : 1;
        if (o->w != out->w[i][0]) return false;
        const V3 x = at_of(s, o->x), y = at_of(s, o->y), was = cross(sub(x, pu), sub(y, pu));
        const float old = len(was);
        area[i] += (double)old / 6.;
        if (o->x == v->p || o->y == v->p) continue;
        const V3 e = sub(x, pv), g = sub(y, pv), is = cross(e, g);
        const float l = len(is);
        if (!(l > 2.5e-10f) || dot(is, was) < .2f * l * old ) return false;
        // Its light is that of its corners: it lies much as they look, or no worse than what was there.
        const float faces_ = dot(is, add(add(AT(s->w, out->w[i][1]).n, AT(s->w, o->wx).n), AT(s->w, o->wy).n)), faced = dot(was, add(add(AT(s->w, o->w).n, AT(s->w, o->wx).n), AT(s->w, o->wy).n));
        if (faces_ < 1.8f * l && faces_ * old < faced * l * 1.0001f) return false;
        // No splinter where there was none: a needle's light and picture run along it.
        const float longest = mostf(mostf(dot(e, e), dot(g, g)), dot(sub(x, y), sub(x, y)));
        if (l < longest * .004f && l * mostf(dot(sub(x, pu), sub(x, pu)), dot(sub(y, pu), sub(y, pu))) < old * longest) return false;
        const V3 d = sub(pu, pv);
        const float k = 1.f / (l * l), b = dot(cross(d, g), is) * k, c = dot(cross(e, d), is) * k, a = 1.f - b - c, worst = leastf(a, leastf(b, c));
        if (worst > best[i]) { best[i] = worst; on[i] = o; by[i][0] = mostf(a, 0.f); by[i][1] = mostf(b, 0.f); by[i][2] = mostf(c, 0.f); }
    }
    double light = 0., slid = 0.;
    for (size_t i = 0; i < wedges; i++) {
        const Wedge *w = &AT(s->w, out->w[i][0]);
        double turn = 0., slide = 0.;
        if (on[i]) {
            const float k = 1.f / (by[i][0] + by[i][1] + by[i][2]);
            const Wedge *a = &AT(s->w, out->w[i][1]), *b = &AT(s->w, on[i]->wx), *c = &AT(s->w, on[i]->wy);
            const V3 n = unit(add(add(mul(a->n, by[i][0]), mul(b->n, by[i][1])), mul(c->n, by[i][2]))), d = sub(n, w->n);
            turn = (double)dot(d, d);
            float far = 0.f;
            for (int q = 0; q < 2; q++) { const float z = (a->uv.c[q] * by[i][0] + b->uv.c[q] * by[i][1] + c->uv.c[q] * by[i][2]) * k - w->uv.c[q]; far += z * z; }
            slide = s->scale > 0.f ? (double)(sqrtf(far) / s->scale) : 0.;
        }
        // What went before was measured against what was left then: many small turns the same way are one large one, so what they come to is added and not its square.
        const double both = sqrt(w->light) + sqrt(area[i] * turn);
        out->light[i] = both * both;
        out->slid[i] = w->slid + (float)slide;
        light += out->light[i];
        slid = most(slid, (double)out->slid[i]);
    }
    const double small = (double)AT(s->small, u) * (double)s->in->much;
    const V3 way = sub(pv, pu);
    out->all = (geo + LIGHT * light + SLIDE * slid * slid + (double)dot(way, way) * 1e-9) * small * small;
    const double room = (double)(TIGHT * AT(s->room, u));
    if (geo > room * room) { out->all = out->all * 256. + 1e-9; out->tight = true; }
    return out->all < most_;
}
typedef struct { double geo; size_t i; } Try;
/// Where it goes for least, if it may go at all.
static bool cheapest(Spare *s, uint32_t u, Round *r, Price *out, size_t *which) {
    if (AT(s->held, u)) return false;
    round_of(s, u, r);
    if (r->bad) return false;
    Try t[MOST_ROUND + 2] UNMADE;
    size_t n = 0;
    for (size_t i = 0; i < r->friends; i++) {
        const Friend *v = &r->to[i];
        if (r->cuts && !v->cut) continue;
        const D3 p = wide(sub(at_of(s, v->p), s->mid));
        Try one = {most(quad_at(&AT(s->face, u), p), LINE * quad_at(&AT(s->line, u), p)), i};
        size_t k = n++;
        for (; k && t[k - 1].geo > one.geo; k--) t[k] = t[k - 1];
        t[k] = one;
    }
    const double small = (double)AT(s->small, u) * (double)s->in->much;
    double best = DBL_MAX;
    bool any = false;
    for (size_t k = 0; k < n && t[k].geo * small * small < best; k++) {
        Price p;
        if (!can(s, r, u, &r->to[t[k].i], t[k].geo, best, &p)) continue;
        best = p.all; *out = p; *which = t[k].i; any = true;
    }
    return any;
}

// ---- the points in order
static bool before(const Spare *s, uint32_t a, uint32_t b) { const float x = AT(s->cost, a), y = AT(s->cost, b); return x < y || (x == y && a < b); }
static void sit(Spare *s, size_t i, uint32_t p) { AT(s->heap, i) = p; AT(s->spot, p) = (uint32_t)i; }
static void settle(Spare *s, uint32_t p) {
    size_t i = AT(s->spot, p);
    while (i && before(s, p, AT(s->heap, (i - 1) / 2))) { sit(s, i, AT(s->heap, (i - 1) / 2)); i = (i - 1) / 2; }
    for (;;) {
        size_t k = i * 2 + 1;
        if (k >= s->heap.n) break;
        if (k + 1 < s->heap.n && before(s, AT(s->heap, k + 1), AT(s->heap, k))) k++;
        if (!before(s, AT(s->heap, k), p)) break;
        sit(s, i, AT(s->heap, k));
        i = k;
    }
    sit(s, i, p);
}
static void leave(Spare *s, uint32_t p) {
    const size_t i = AT(s->spot, p), last = s->heap.n - 1;
    const uint32_t o = AT(s->heap, last);
    s->heap.n = last;
    if (i != last) { sit(s, i, o); settle(s, o); }
}

/// Where the planes of all that went to it want it: a round edge of few points then runs half outside the round it was, half inside, and not all inside. It goes no farther
/// than what it answers for is off, and turns none of its faces over.
static void rest_well(Spare *s, uint32_t v, float far) {
    if (AT(s->held, v) || !(far > 0.f)) return;
    const Quad *f = &AT(s->face, v), *l = &AT(s->line, v);
    const D3 p = wide(sub(at_of(s, v), s->mid));
    double a[6], b[3], big = 0.;                  // as Quad's
    for (int k = 0; k < 6; k++) a[k] = (f->w > 0. ? f->a[k] / f->w : 0.) + (l->w > 0. ? l->a[k] / l->w : 0.);
    for (int k = 0; k < 3; k++) { b[k] = (f->w > 0. ? f->b[k] / f->w : 0.) + (l->w > 0. ? l->b[k] / l->w : 0.); big += a[k]; }
    // How the sum falls from where it is, and a small pull to stay there: it does not slide along what is even.
    const double keep = big * .02;
    double g[3];
    for (int k = 0; k < 3; k++) g[k] = -(a[k] * p.c[k] + a[3 + k] * p.c[(k + 1) % 3] + a[3 + (k + 2) % 3] * p.c[(k + 2) % 3] + b[k]);
    const double x = a[0] + keep, y = a[1] + keep, z = a[2] + keep, xy = a[3], yz = a[4], zx = a[5];
    const double c0 = y * z - yz * yz, c1 = zx * yz - xy * z, c2 = xy * yz - y * zx, det = x * c0 + xy * c1 + zx * c2;
    if (!(det > 0.)) return;
    D3 to = {{(c0 * g[0] + c1 * g[1] + c2 * g[2]) / det, (c1 * g[0] + (x * z - zx * zx) * g[1] + (xy * zx - x * yz) * g[2]) / det, (c2 * g[0] + (xy * zx - x * yz) * g[1] + (x * y - xy * xy) * g[2]) / det}};
    const double l_ = dlen(to);
    if (!(l_ > 0.)) return;
    if (l_ > (double)far) to = dmul(to, (double)far / l_);
    const V3 was = at_of(s, v), is = add(was, v3((float)to.c[0], (float)to.c[1], (float)to.c[2]));
    for (uint32_t c = AT(s->head, v); c != NONE; c = AT(s->next, c)) {
        if (AT(s->dead, c / 3)) continue;
        const V3 q = at_of(s, AT(s->at, corner_after(c, 1))), w = at_of(s, AT(s->at, corner_after(c, 2))), o = cross(sub(q, was), sub(w, was)), n = cross(sub(q, is), sub(w, is));
        if (dot(o, n) < .8f * len(o) * len(n) || len(n) < .5f * len(o)) return;
    }
    AT(s->pos, v) = is;
}
static void collapse(Spare *s, uint32_t u, const Friend *v, const Price *p, float upto) {
    Gone g = {.cost = upto, .from = u, .to = v->p, .w = {{p->w[0][0], p->w[0][1]}, {p->w[1][0], p->w[1][1]}}, .tris = (uint8_t)v->n, .tight = p->tight, .off = p->off};
    for (uint32_t k = 0; k < v->n; k++) AT(s->dead, v->in[k]) = 1;
    for (uint32_t c = AT(s->head, u); c != NONE; c = AT(s->next, c)) {
        AT(s->at, c) = v->p;
        for (int i = 0; i < 2; i++) if (p->w[i][0] != NONE && AT(s->wear, c) == p->w[i][0]) { AT(s->wear, c) = p->w[i][1]; break; }
    }
    for (int i = 0; i < 2; i++) if (p->w[i][0] != NONE) {
        Wedge *w = &AT(s->w, p->w[i][1]);
        w->light += p->light[i];
        w->slid = mostf(w->slid, p->slid[i]);
        const V3 was = AT(s->w, p->w[i][0]).all, sum = add(w->all, was);
        w->all = sum;
        if (dot(sum, sum) > 0.f) w->n = unit(lerp(w->n, unit(sum), (float)AVG));
        g.n[i] = w->n;
    }
    AT(s->next, AT(s->tail, v->p)) = AT(s->head, u);
    AT(s->tail, v->p) = AT(s->tail, u);
    AT(s->head, u) = AT(s->tail, u) = NONE;
    quad_join(&AT(s->face, v->p), &AT(s->face, u));
    quad_join(&AT(s->line, v->p), &AT(s->line, u));
    AT(s->room, v->p) = leastf(AT(s->room, v->p), AT(s->room, u));
    rest_well(s, v->p, leastf(sqrtf(p->off), TIGHT * AT(s->room, v->p)));
    g.at = at_of(s, v->p);
    PUSH(&s->own, s->gone, g);
}
static void price(Spare *s, uint32_t u, Round *r) {
    Price p; size_t i;
    const bool any = cheapest(s, u, r, &p, &i);
    AT(s->cost, u) = any ? (float)p.all : FLT_MAX;
    AT(s->aim, u) = any ? r->to[i].p : NONE;
    AT(s->stale, u) = 0;
}
static void run(Spare *s) {
    const size_t n = s->m->at.n;
    Round here, by, *r = &here, *near = &by;
    for (uint32_t u = 0; u < n; u++) price(s, u, r);
    SIZED(&s->own, s->heap, n);
    SIZED(&s->own, s->spot, n);
    for (uint32_t u = 0; u < n; u++) sit(s, u, u);
    for (size_t i = n; i-- > 0;) settle(s, AT(s->heap, i));
    float upto = 0.f;
    while (s->heap.n) {
        const uint32_t u = AT(s->heap, 0);
        if (AT(s->cost, u) == FLT_MAX) break;
        Price p; size_t i;
        const bool any = cheapest(s, u, r, &p, &i);
        const float cost = any ? (float)p.all : FLT_MAX;
        // What went on round it since may have made it dearer: then its turn comes later.
        if (AT(s->stale, u) && cost > AT(s->cost, u)) { AT(s->cost, u) = cost; AT(s->stale, u) = 0; settle(s, u); continue; }
        if (!any) { AT(s->cost, u) = FLT_MAX; AT(s->stale, u) = 0; settle(s, u); continue; }
        upto = mostf(upto, cost);
        const Friend v = r->to[i];
        collapse(s, u, &v, &p, upto);
        leave(s, u);
        AT(s->stale, v.p) = 1;
        for (size_t k = 0; k < r->friends; k++) {
            const uint32_t q = r->to[k].p;
            AT(s->stale, q) = 1;
            // One that could go nowhere may now.
            if (AT(s->cost, q) == FLT_MAX && !AT(s->held, q)) { price(s, q, near); settle(s, q); }
        }
    }
}

// ---- made ready
static Ids kinds_of(Mem *mem, const Mesh *m, bool worn) {
    const size_t faces = faces_of(m);
    Words seen;
    Ids out = {0};
    enum { MOST = 16 };
    const Layer *by[MOST];
    size_t n = 0;
    for (size_t l = 0; l < m->layers.n && n < MOST; l++) {
        const Layer *y = &AT(m->layers, l);
        if (y->by != BY_FACE || (y->data.kind != OF_F32 && y->data.kind != OF_U32)) continue;
        if (worn || y->data.kind == OF_U32 || !strcmp(y->name, "soft") || !strcmp(y->name, "keen")) by[n++] = y;
    }
    words_open(&seen, mem, n + 1, 64);
    SIZED(mem, out, faces);
    for (size_t f = 0; f < faces; f++) {
        uint32_t key[MOST + 1] = {0};
        for (size_t k = 0; k < n; k++) key[k] = by[k]->data.kind == OF_U32 ? AT(by[k]->data.u32, f) : bits(AT(by[k]->data.f32, f) + 0.f);
        out.p[f] = words_place(&seen, key);
    }
    return out;
}
static uint32_t top(Ids *of, uint32_t i) { while (AT(*of, i) != i) { AT(*of, i) = AT(*of, AT(*of, i)); i = AT(*of, i); } return i; }
static void ready(void *of, size_t from, size_t to) {
    for (size_t j = from; j < to; j++) {
        Spare *s = AT(*(SpareRefs *)of, j);
        if (!s->m) continue;
        const Mesh *m = s->m;
        Mem *mem = &s->own;
        const size_t faces = faces_of(m), n = m->at.n;
        Box3 b;
        if (!mesh_box(m, &b)) continue;
        s->mid = lerp(b.lo, b.hi, .5f);
        SIZED(mem, s->pos, n);
        copy(s->pos.p, m->at.p, n * sizeof *s->pos.p);
        SIZED(mem, s->at, m->corners.n);
        copy(s->at.p, m->corners.p, m->corners.n * sizeof *s->at.p);
        SIZED(mem, s->head, n); FILL(s->head, NONE);
        SIZED(mem, s->tail, n); FILL(s->tail, NONE);
        SIZED(mem, s->next, m->corners.n); FILL(s->next, NONE);
        s->dead = flags(mem, faces); s->held = flags(mem, n); s->stale = flags(mem, n);
        for (uint32_t c = 0; c < m->corners.n; c++) {
            const uint32_t p = AT(s->at, c);
            if (AT(s->head, p) == NONE) AT(s->head, p) = c; else AT(s->next, AT(s->tail, p)) = c;
            AT(s->tail, p) = c;
        }
        const EdgeMap e = edges_of(mem, m, 1);
        s->kind = kinds_of(mem, m, true);
        size_t ends = 0;
        for (size_t i = 0; i < e.ends.n; i++) { uint32_t t[2]; if (edge_twins(&e, i, t)) ends += AT(s->kind, t[0]) != AT(s->kind, t[1]); }
        if (ends * 4 > e.ends.n) s->kind = kinds_of(mem, m, false);         // speckled: that is no edge
        // Its wedges.
        const V3s *way = v3s(m, "normal");
        const V2s *uv = s->in->loose_uv ? NULL : v2s(m, "uv");
        if (uv && uv->n != m->corners.n) uv = NULL;
        Words seen;
        words_open(&seen, mem, 7, n);
        SIZED(mem, s->wear, m->corners.n);
        double in_uv = 0., in_all = 0.;
        SIZED(mem, s->face, n); SIZED(mem, s->line, n);
        memset(s->face.p, 0, n * sizeof *s->face.p); memset(s->line.p, 0, n * sizeof *s->line.p);
        Ids piece = {0};
        SIZED(mem, piece, n);
        for (uint32_t p = 0; p < n; p++) piece.p[p] = p;
        for (size_t f = 0; f < faces; f++) {
            const V3 a = corner_at(m, f * 3), x = corner_at(m, f * 3 + 1), y = corner_at(m, f * 3 + 2), z = cross(sub(x, a), sub(y, a));
            const double large = (double)len(z) / 2.;
            for (size_t k = 0; k < 3; k++) {
                const size_t c = f * 3 + k;
                const V3 w = way && way->n == m->corners.n ? AT(*way, c) : unit(z);
                const V2 t = uv ? AT(*uv, c) : (V2){{0.f, 0.f}};
                const uint32_t i = words_place(&seen, (uint32_t[7]){AT(s->at, c), bits(w.c[0] + 0.f), bits(w.c[1] + 0.f), bits(w.c[2] + 0.f), bits(t.c[0] + 0.f), bits(t.c[1] + 0.f), AT(s->kind, f)});
                if (i == s->w.n) { PUSH(mem, s->w, ((Wedge){w, {{0.f, 0.f, 0.f}}, t, 0., 0.f})); PUSH(mem, s->rep, (uint32_t)c); }
                AT(s->wear, c) = i;
                AT(s->w, i).all = add(AT(s->w, i).all, mul(w, (float)large));
                if (k) { const uint32_t r0 = top(&piece, AT(s->at, f * 3)), r1 = top(&piece, AT(s->at, c)); AT(piece, r1 > r0 ? r1 : r0) = r1 > r0 ? r0 : r1; }
            }
            if (!(large > 0.)) continue;
            in_all += large;
            if (uv) { const V2 p = AT(*uv, f * 3), q = AT(*uv, f * 3 + 1), r = AT(*uv, f * 3 + 2); in_uv += fabs((double)((q.c[0] - p.c[0]) * (r.c[1] - p.c[1]) - (q.c[1] - p.c[1]) * (r.c[0] - p.c[0]))) / 2.; }
            const D3 d = wide(unit(z)), o = wide(sub(a, s->mid));
            for (size_t k = 0; k < 3; k++) quad_add(&AT(s->face, AT(s->at, f * 3 + k)), d, o, large);
        }
        SIZED(mem, s->first, m->corners.n);
        copy(s->first.p, s->wear.p, m->corners.n * sizeof *s->first.p);
        s->scale = in_all > 0. ? (float)sqrt(in_uv / in_all) : 0.f;
        // Where a face ends, a stuff, a picture or the light: that line is an outline of its own, and no even face beside it makes less of it.
        for (size_t i = 0; i < e.ends.n; i++) {
            const uint32_t c0 = AT(e.corners, AT(e.start, i)), many = AT(e.start, i + 1) - AT(e.start, i), p = AT(e.ends, i).v[0], q = AT(e.ends, i).v[1];
            const EdgeKind is = edge_kind(&e, m, i);
            if (is == EDGE_CROWDED || is == EDGE_FLIPPED || is == EDGE_NONE) { AT(s->held, p) = AT(s->held, q) = 1; continue; }
            bool line = is == EDGE_OPEN;
            if (!line && many == 2) {
                const uint32_t c1 = AT(e.corners, AT(e.start, i) + 1), d0 = corner_after(c0, 1), d1 = corner_after(c1, 1);
                line = AT(s->wear, c0) != AT(s->wear, d1) || AT(s->wear, d0) != AT(s->wear, c1);
            }
            if (is == EDGE_OPEN) { PUSH(mem, s->rim, p); PUSH(mem, s->rim, q); }
            if (!line) continue;
            const V3 a = AT(m->at, p), way_ = sub(AT(m->at, q), a);
            for (uint32_t k = 0; k < many; k++) {
                const V3 z = cross(way_, unit(face_way(m, AT(e.corners, AT(e.start, i) + k) / 3)));
                if (!(len(z) > 0.f)) continue;
                const D3 d = wide(unit(z)), o = wide(sub(a, s->mid));
                const double l = (double)dot(way_, way_);
                quad_add(&AT(s->line, p), d, o, l);
                quad_add(&AT(s->line, q), d, o, l);
            }
        }
        // How large the piece is that each point is of.
        Box3s boxes = {0};
        SIZED(mem, boxes, n);
        FILL(boxes, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
        for (uint32_t p = 0; p < n; p++) { Box3 *x = &AT(boxes, top(&piece, p)); x->lo = lower(x->lo, AT(m->at, p)); x->hi = upper(x->hi, AT(m->at, p)); }
        SIZED(mem, s->small, n); SIZED(mem, s->room, n); SIZED(mem, s->cost, n); SIZED(mem, s->aim, n);
        FILL(s->room, FLT_MAX);
        for (uint32_t p = 0; p < n; p++) { const Box3 *x = &AT(boxes, top(&piece, p)); s->small.p[p] = len(sub(x->hi, x->lo)); }
    }
}

// ---- how near the next skin is
typedef struct { const Wide *tree; const Tri3s *tris; Spare *s; V3s n; float far; } Rooms;
typedef struct { const Tri3s *tris; V3 p, d; bool in; } Asking;
static bool same_place(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
static bool stops(void *of, const Met *m) {
    const Asking *a = of;
    const Tri3 *t = &AT(*a->tris, m->tri);
    if (same_place(t->p[0], a->p) || same_place(t->p[1], a->p) || same_place(t->p[2], a->p)) return false;
    const float way = dot(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])), a->d);
    return a->in ? way > 0.f : way < 0.f;
}
static void room_some(void *of, size_t from, size_t to) {
    const Rooms *r = of;
    for (size_t p = from; p < to; p++) {
        const V3 at = AT(r->s->m->at, p), n = AT(r->n, p);
        if (AT(r->s->held, p) || !(dot(n, n) > .5f)) continue;
        float near = r->far;
        for (int k = 0; k < 2; k++) {
            Asking a = {r->tris, at, mul(n, k ? 1.f : -1.f), !k};
            Met m;
            if (wide_first(r->tree, 0, at, a.d, near, stops, &a, &m)) near = leastf(near, m.t);
        }
        AT(r->s->room, p) = near;
    }
}

// ---- what is left
typedef struct { const SpareRefs *all; const Ids *upto; Mem *mem; Mesh *out; } Left;
static uint32_t end_of(Ids *l, uint32_t i) { while (AT(*l, i) != i) { AT(*l, i) = AT(*l, AT(*l, i)); i = AT(*l, i); } return i; }
static void left_some(void *of, size_t from, size_t to) {
    Left *l = of;
    for (size_t j = from; j < to; j++) {
        Spare *s = AT(*l->all, j);
        if (!s->m || !AT(*l->upto, j)) continue;
        const Mesh *m = s->m;
        Mem *mem = &s->own;
        Ids point = {0}, wedge = {0}, faces = {0}, corner = {0}, worn = {0};
        Tris tris = {0};
        SIZED(mem, point, m->at.n); SIZED(mem, wedge, s->w.n);
        for (uint32_t i = 0; i < point.n; i++) point.p[i] = i;
        copy(s->pos.p, m->at.p, m->at.n * sizeof *s->pos.p);
        for (uint32_t i = 0; i < wedge.n; i++) wedge.p[i] = i;
        V3s ways = {0};
        SIZED(mem, ways, s->w.n);
        const V3s *had = v3s(m, "normal");
        for (uint32_t i = 0; i < ways.n; i++) ways.p[i] = had ? AT(*had, AT(s->rep, i)) : v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < AT(*l->upto, j); i++) {
            const Gone *g = &AT(s->gone, i);
            AT(point, g->from) = g->to;
            AT(s->pos, g->to) = g->at;
            for (int k = 0; k < 2; k++) if (g->w[k][0] != NONE) { AT(wedge, g->w[k][0]) = g->w[k][1]; AT(ways, g->w[k][1]) = g->n[k]; }
        }
        for (size_t f = 0; f < faces_of(m); f++) {
            Tri t;
            for (size_t k = 0; k < 3; k++) t.v[k] = end_of(&point, AT(m->corners, f * 3 + k));
            if (t.v[0] == t.v[1] || t.v[1] == t.v[2] || t.v[2] == t.v[0]) continue;
            PUSH(mem, tris, t);
            PUSH(mem, faces, (uint32_t)f);
            for (size_t k = 0; k < 3; k++) { const uint32_t w = end_of(&wedge, AT(s->first, f * 3 + k)); PUSH(mem, worn, w); PUSH(mem, corner, AT(s->rep, w)); }
        }
        Mesh all = mesh_of_tris(mem, s->pos, tris);
        for (size_t i = 0; i < m->layers.n; i++) {
            const Layer *y = &AT(m->layers, i);
            Data d = y->by == BY_POINT ? y->data : data_pick(mem, &y->data, y->by == BY_FACE ? faces : corner);
            if (y->by == BY_CORNER && y->data.kind == OF_V3 && !strcmp(y->name, "normal")) {
                // A light it cannot have where it now lies, and that of a point another part has too, is found anew.
                for (size_t c = 0; c < d.v3.n; c++) AT(d.v3, c) = AT(ways, AT(worn, c));
                for (size_t c = 0; c < d.v3.n; c++) if (AT(s->held, AT(all.corners, c)) || dot(AT(d.v3, c), unit(face_way(&all, c / 3))) < .15f) AT(d.v3, c) = v3(0.f, 0.f, 0.f);
                if (!mesh_set(mem, &all, SPARE_WAYS, BY_CORNER, &d)) give_up("a way for each corner that is not");
            } else if (!mesh_set(mem, &all, y->name, y->by, &d)) give_up("a layer that does not fit its mesh");
        }
        l->out[j] = mesh_compact(l->mem, &all);
    }
}
static void run_some(void *of, size_t from, size_t to) { for (size_t j = from; j < to; j++) if (AT(*(SpareRefs *)of, j)->m) run(AT(*(SpareRefs *)of, j)); }

size_t solid_spare(Mem *to, const SparePart *parts, size_t n, size_t most_, unsigned threads, Mesh *out, SpareTold *told) {
    Mem own, *mem = &own;
    mem_open(mem);
    SpareRefs all = {0};
    size_t have = 0;
    float whole_ = 0.f;
    Box3 box = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    *told = (SpareTold){0};
    for (size_t i = 0; i < n; i++) {
        size_t cap = 0;
        Spare *s = mem_grow(mem, NULL, &cap, 1, sizeof *s);
        mem_open(&s->own);
        s->in = &parts[i];
        have += mesh_tris(parts[i].mesh);
        s->m = parts[i].held || faces_of(parts[i].mesh) < 5 || parts[i].mesh->corners.n != faces_of(parts[i].mesh) * 3 ? NULL : parts[i].mesh;
        Box3 b;
        if (mesh_box(parts[i].mesh, &b)) { box.lo = lower(box.lo, b.lo); box.hi = upper(box.hi, b.hi); whole_ = len(sub(box.hi, box.lo)); }
        PUSH(mem, all, s);
        out[i] = (Mesh){0};
    }
    share(n, 1, threads, ready, &all);
    // Two parts that end in the same points close up there: those stay.
    Words spots;
    Ids whose = {0}, which = {0};
    words_open(&spots, mem, 3, 1024);
    for (uint32_t i = 0; i < n; i++) for (size_t k = 0; k < all.p[i]->rim.n; k++) {
        const uint32_t p = all.p[i]->rim.p[k];
        const V3 a = at_of(all.p[i], p);
        const uint32_t at = words_place(&spots, (uint32_t[3]){bits(a.c[0] + 0.f), bits(a.c[1] + 0.f), bits(a.c[2] + 0.f)});
        if (at == whose.n) { PUSH(mem, whose, i); PUSH(mem, which, p); }
        else if (AT(whose, at) != i) { AT(all.p[i]->held, p) = 1; AT(all.p[AT(whose, at)]->held, AT(which, at)) = 1; }
    }
    // What is there of all of it, for how near the next skin is.
    Tri3s tris = {0};
    for (size_t i = 0; i < n; i++) if (parts[i].mesh->corners.n == faces_of(parts[i].mesh) * 3) for (size_t f = 0; f < faces_of(parts[i].mesh); f++) PUSH(mem, tris, tri3_at(parts[i].mesh, f));
    if (tris.n) {
        const Wide tree = bvh_wide_over(mem, tris, threads);
        for (size_t i = 0; i < n; i++) {
            Spare *s = all.p[i];
            if (!s->m) continue;
            Rooms r = {&tree, &tris, s, solid_normals(&s->own, s->m), whole_ * .02f};
            share(s->m->at.n, 512, threads, room_some, &r);
            // A tenth of a millimetre on a man is no crossing anybody sees; and a small piece shows its form by less than a large one.
            for (size_t p = 0; p < s->room.n; p++) { s->room.p[p] = mostf(s->room.p[p], whole_ * 1.5e-4f); s->small.p[p] = withinf(powf(whole_ / mostf(s->small.p[p], 1e-6f), (float)SMALL), 1.f, 3.f); }
        }
    }
    share(n, 1, threads, run_some, &all);
    // Of all that may go, what costs least, till so many are left.
    Keyeds order = {0}, spare = {0};
    Ids upto = zeroes_u32(mem, n);
    for (uint32_t i = 0; i < n; i++) for (size_t k = 0; k < all.p[i]->gone.n; k++) PUSH(mem, order, (Keyed){(uint64_t)bits(all.p[i]->gone.p[k].cost), i});
    sort_keyed(mem, &order, &spare, threads);
    // The last of a part stays: with no face left it would be taken for one that nothing went of, and nobody asked for a thing without it.
    Ids left = zeroes_u32(mem, n);
    for (uint32_t i = 0; i < n; i++) left.p[i] = (uint32_t)mesh_tris(parts[i].mesh);
    for (size_t k = 0; k < order.n && have > most_; k++) {
        const uint32_t i = order.p[k].v;
        const Gone *g = &AT(all.p[i]->gone, AT(upto, i));
        if (AT(left, i) <= g->tris) { left.p[i] = 0; continue; }
        AT(left, i) -= g->tris;
        AT(upto, i)++;
        have -= g->tris;
        told->tight += g->tight;
        told->off = mostf(told->off, sqrtf(g->off));
    }
    Left l = {&all, &upto, to, out};
    share(n, 1, threads, left_some, &l);
    for (size_t i = 0; i < n; i++) mem_close(&all.p[i]->own);
    mem_close(mem);
    return have;
}
