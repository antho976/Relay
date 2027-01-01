// What went wrong in the making, where one sees it: faces that look away, a surface that ends, a bit that hangs in the air, a picture drawn out, and lines finer than
// the picture's own pixels. A measure of all of a file finds these by the hundred in places nobody looks at; here only what is seen counts.
#include "probe/probe.h"
#include "eye/in.h"
enum { W = GLANCE_SIDE };

// ---- open: one looks at the back of a face that is seen from its front alone, so a game shows nothing there
/// What hangs together with a pixel, of those that are `on`; they are taken.
static void patch_of(Mem *m, Flags *on, size_t from, Ids *out) {
    out->n = 0;
    AT(*on, from) = 0;
    PUSH(m, *out, (uint32_t)from);
    for (size_t k = 0; k < out->n; k++) {
        const size_t p = out->p[k], x = p % W, y = p / W;
        const size_t to[4] = {x ? p - 1 : p, x + 1 < W ? p + 1 : p, y ? p - W : p, y + 1 < W ? p + W : p};
        for (int w = 0; w < 4; w++) if (AT(*on, to[w])) { on->p[to[w]] = 0; PUSH(m, *out, (uint32_t)to[w]); }
    }
}
static V3 ray_of(const GlanceView *v, size_t i) {
    V3 o, d;
    see_ray(&v->cam, ((float)(i % W) + 0.5f) / (float)W, ((float)(i / W) + 0.5f) / (float)W, &o, &d);
    return d;
}
/// Whether a piece has no edge that only one triangle has.
static bool sealed(const Glance *e, uint32_t piece) {
    for (size_t i = 0; i < e->edges.ends.n; i++) if (edge_kind(&e->edges, &e->whole, i) == EDGE_OPEN && AT(e->piece, AT(e->edges.corner_face, AT(e->edges.corners, AT(e->edges.start, i)))) == piece) return false;
    return true;
}
/// The closed pieces that have their faces inward, all of it, the largest first: their corners go round so that what each holds is less than nothing, and it is no inner wall of another.
/// A maker who hears of one turns one, and hears of the next.
typedef struct { uint32_t piece; float size; } Turned;
LIST(Turned, Turneds);
static int by_wide(const void *a, const void *b) { const float x = ((const Turned *)a)->size, y = ((const Turned *)b)->size; return (x < y) - (x > y); }
static Turneds turned_whole(const Glance *e) {
    enum { MOST = 200 };
    Mem *m = e->m;
    Turneds o = {0};
    Reals holds = {0};
    Flags shut = {0};
    SIZED(m, holds, e->pieces.n);
    SIZED(m, shut, e->pieces.n);
    FILL(holds, 0.);
    FILL(shut, 1);
    for (size_t i = 0; i < e->edges.ends.n; i++) if (edge_kind(&e->edges, &e->whole, i) == EDGE_OPEN) AT(shut, AT(e->piece, AT(e->edges.corner_face, AT(e->edges.corners, AT(e->edges.start, i))))) = 0;
    for (size_t t = 0; t < e->piece.n; t++) { const uint32_t p = e->piece.p[t]; const V3 by = AT(e->pieces, p).mid; const Tri3 x = review_tri(e->s, t); AT(holds, p) += (double)dot(sub(x.p[0], by), cross(sub(x.p[1], by), sub(x.p[2], by))); }
    for (uint32_t i = 0; i < e->pieces.n && o.n < MOST; i++) {
        const size_t slot = e->slot && e->pieces.p[i].first < e->slot->n ? e->slot->p[e->pieces.p[i].first] : 0;
        if (shut.p[i] && holds.p[i] < -6e-5 * (double)e->size * e->pieces.p[i].area && !(slot < e->b->more.n && e->b->more.p[slot].both) && !mesh_shut_in(e->s, e->piece, i)) PUSH(m, o, ((Turned){i, len(sub(e->pieces.p[i].hi, e->pieces.p[i].lo))}));
    }
    if (o.n) qsort(o.p, o.n, sizeof *o.p, by_wide);
    return o;
}
static V3 tidy(V3 p) { for (int k = 0; k < 3; k++) p.c[k] = roundf(p.c[k] * 1e4f) / 1e4f + 0.f; return p; }
/// It and the others: how many there are, and where the next ones lie.
static const char *turned_said(const Glance *e, const Turneds *l, uint32_t piece) {
    Mem *m = e->m;
    static const char FIX[] = "corners go round the wrong way, and a game shows its far side in place of its near one; turn its faces over, f[:, ::-1], or m.outward()";
    const char *wide_ = glance_long(m, len(sub(AT(e->pieces, piece).hi, e->pieces.p[piece].lo))), *where = "";
    if (l->n < 2) return TELL("a closed piece of it, %s across, is inside out: its %s", wide_, FIX);
    size_t said = 0;
    for (size_t i = 0; i < l->n && said < 3; i++) { const GlancePiece *p = &AT(e->pieces, l->p[i].piece); if (l->p[i].piece != piece) { const V3 at = tidy(p->mid); where = TELL("%s%s(%.3g, %.3g, %.3g)", where, said ? ", " : "", (double)at.c[0], (double)at.c[1], (double)at.c[2]); said++; } }
    return TELL("%zu closed pieces are inside out, this one %s across%s %s: of each its %s", l->n, wide_, said < l->n - 1 ? ", the next" : said > 1 ? ", the others" : ", the other", where, FIX);
}
static void open_(Glance *e) {
    enum { LEAST = 14 };
    Mem *m = e->m;
    Flags on = {0};
    Ids l = {0};
    float worst = 0.f, wide_ = 0.f;
    size_t of = 0, at = SIZE_MAX, away = 0;
    // Only a file says which of its stuffs are seen from both sides.
    if (!e->b->more.n) return;
    for (size_t w = 0; w < GLANCE_VIEWS; w++) {
        const GlanceView *v = &e->view[w];
        if (!v->n) continue;
        SIZED(m, on, v->at.n);
        FILL(on, 0);
        for (size_t i = 0; i < v->at.n; i++) {
            const uint32_t t = v->seen.tri.p[i];
            if (t == SEE_NONE || !v->stuff.p[i]) continue;
            const size_t slot = e->slot && t < e->slot->n ? e->slot->p[t] : 0;
            on.p[i] = !(slot < e->b->more.n && e->b->more.p[slot].both) && dot(unit(glance_out(e->s, t)), ray_of(v, i)) > 0.08f;
        }
        for (size_t s = 0; s < on.n; s++) {
            if (!on.p[s]) continue;
            patch_of(m, &on, s, &l);
            // A line of pixels is where two faces meet.
            size_t deep = 0, turned = 0, best = s, most_ = 0;
            for (size_t k = 0; k < l.n; k++) {
                const size_t p = l.p[k], x = p % W;
                size_t near = 0;
                for (int q = -2; q <= 2; q++) near += x + 2 < W && x >= 2 && dot(unit(glance_out(e->s, v->seen.tri.p[(size_t)((int64_t)p + q)] == SEE_NONE ? v->seen.tri.p[p] : v->seen.tri.p[(size_t)((int64_t)p + q)])), ray_of(v, p)) > 0.f;
                deep += near == 5;
                if (near > most_) { most_ = near; best = p; }
                const uint32_t t = v->seen.tri.p[p];
                if (e->normal) { const V3 n = add(add(AT(*e->normal, (size_t)t * 3), AT(*e->normal, (size_t)t * 3 + 1)), AT(*e->normal, (size_t)t * 3 + 2)); turned += dot(n, ray_of(v, p)) < 0.f; }
            }
            if (l.n < LEAST || deep * 3 < l.n) continue;
            const float is = (float)l.n / (float)v->n;
            if (is > worst) { worst = is; of = w; at = best; away = turned * 2 > l.n; wide_ = sqrtf((float)l.n) * see_pixel(&v->cam, W, v->seen.z.p[best]); }
        }
    }
    glance_number(e, GLANCE_OPEN, worst, 0.0015f, "of what is seen from one side is the back of a face");
    if (at == SIZE_MAX) return;
    const GlanceView *v = &e->view[of];
    const uint32_t piece = AT(e->piece, AT(v->seen.tri, at));
    const bool whole_ = !away && sealed(e, piece);
    const Turneds turned = whole_ ? turned_whole(e) : (Turneds){0};
    bool is = false;
    for (size_t i = 0; i < turned.n; i++) is |= turned.p[i].piece == piece;
    glance_found(e, GLANCE_OPEN, worst / 0.0015f, worst * 4.f, glance_part(e, AT(v->seen.tri, at)), away ? TELL("some %s of it is turned inside out: its corners go round the wrong way, and a game shows nothing there; turn those faces over", glance_long(m, wide_))
        : is ? turned_said(e, &turned, piece)
        : whole_ ? TELL("some %s of its inside is seen from outside, and a game shows nothing there: it has no gap, its skin goes through itself; pull those two skins apart, or make it one closed skin anew", glance_long(m, wide_))
        : TELL("through a gap of some %s one sees the inside of its surface, and a game shows nothing there: close it, or make the material doubleSided", glance_long(m, wide_)), AT(v->at, at), wide_, of);
}

// ---- in the air: a bit that touches nothing
typedef struct { int64_t c[3]; uint32_t piece; } Crumb;
LIST(Crumb, Crumbs);
static int by_cell(const void *x, const void *y) {
    const Crumb *a = x, *b = y;
    for (int k = 0; k < 3; k++) if (a->c[k] != b->c[k]) return (a->c[k] > b->c[k]) - (a->c[k] < b->c[k]);
    return (a->piece > b->piece) - (a->piece < b->piece);
}
static uint32_t top_of(Ids up, uint32_t v) { while (AT(up, v) != v) { up.p[v] = AT(up, up.p[v]); v = up.p[v]; } return v; }
static bool among(const Crumbs *l, const int64_t c[3], size_t *from) {
    size_t lo = 0, hi = l->n;
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        const Crumb *q = &l->p[mid];
        int is = 0;
        for (int k = 0; k < 3 && !is; k++) is = (q->c[k] > c[k]) - (q->c[k] < c[k]);
        if (is < 0) lo = mid + 1; else hi = mid;
    }
    *from = lo;
    return lo < l->n && !memcmp(l->p[lo].c, c, sizeof l->p[lo].c);
}
static void loose(Glance *e) {
    enum { FINE = 160, MANY = 12, CRUMBS = 3000000 };
    Mem *m = e->m;
    const float cell = e->size / (float)FINE;
    Crumbs l = {0};
    Ids up = {0};
    if (e->pieces.n < 2) return;
    for (size_t t = 0; t < e->piece.n && l.n < CRUMBS; t++) {
        const Tri3 q = review_tri(e->s, t);
        const float far = mostf(mostf(glance_far(q.p[0], q.p[1]), glance_far(q.p[1], q.p[2])), glance_far(q.p[2], q.p[0]));
        if (!isfinite(far)) continue;
        const size_t n = 1 + place(least((double)(far / (cell * .7f)), 400.));
        for (size_t i = 0; i <= n; i++) for (size_t j = 0; i + j <= n; j++) {
            const float u = (float)i / (float)n, v = (float)j / (float)n;
            const V3 p = add(add(mul(q.p[0], 1.f - u - v), mul(q.p[1], u)), mul(q.p[2], v));
            Crumb o = {.piece = e->piece.p[t]};
            for (int k = 0; k < 3; k++) o.c[k] = whole((double)floorf(p.c[k] / cell));
            if (l.n && !memcmp(&l.p[l.n - 1], &o, sizeof o)) continue;
            PUSH(m, l, o);
        }
    }
    if (!l.n || l.n >= CRUMBS) return;
    qsort(l.p, l.n, sizeof *l.p, by_cell);
    size_t n = 0;
    for (size_t i = 0; i < l.n; i++) if (!i || by_cell(&l.p[i], &l.p[n - 1])) l.p[n++] = l.p[i];
    l.n = n;
    SIZED(m, up, e->pieces.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    for (size_t i = 0; i < l.n; i++) for (int k = 13; k < 27; k++) {
        // Each cell and those beside it on one side; the others ask it.
        const int64_t c[3] = {l.p[i].c[0] + k / 9 - 1, l.p[i].c[1] + k / 3 % 3 - 1, l.p[i].c[2] + k % 3 - 1};
        size_t j;
        if (!among(&l, c, &j)) continue;
        for (; j < l.n && !memcmp(l.p[j].c, c, sizeof c); j++) { const uint32_t a = top_of(up, l.p[i].piece), b = top_of(up, l.p[j].piece); if (a != b) up.p[a < b ? b : a] = a < b ? a : b; }
    }
    // The bodies there are, by how much of them is seen; the largest is what it is, and those near its size are others beside it.
    typedef struct { uint32_t px, first; float low; double area; } Heap;
    struct { Heap *p; size_t n, cap; } heaps = {0};
    SIZED(m, heaps, e->pieces.n);
    FILL(heaps, ((Heap){0, SEE_NONE, FLT_MAX, 0.}));
    double most_ = 0.;
    size_t many = 0;
    float ground = FLT_MAX;
    for (size_t i = 0; i < e->pieces.n; i++) {
        const GlancePiece *q = &e->pieces.p[i];
        Heap *h = &heaps.p[top_of(up, (uint32_t)i)];
        h->px += q->px;
        h->area += q->area;
        h->low = leastf(h->low, q->lo.c[2]);
        ground = leastf(ground, q->lo.c[2]);
        if (h->first == SEE_NONE || q->px > e->pieces.p[h->first].px) h->first = (uint32_t)i;
        most_ = most(most_, h->area);
    }
    // Those that hang, the ones seen most first; what is hardly seen, stands on the ground or is as large as the thing itself does not.
    enum { TOLD = 4 };
    size_t odd[TOLD] = {0}, hang = 0;
    for (size_t i = 0; i < heaps.n; i++) {
        const Heap *h = &AT(heaps, i);
        if (h->first == SEE_NONE) continue;
        many++;
        const Material *a = glance_stuff(e, AT(e->pieces, h->first).first);
        if (h->px < 40 || h->area > most_ * .08 || h->low < ground + .02f * e->size || !glance_judged(a)) continue;
        size_t at = hang < TOLD ? hang : TOLD, last = at < TOLD ? at : TOLD - 1;
        hang++;
        while (at && h->px > AT(heaps, SPOT(odd, at - 1)).px) at--;
        if (at == TOLD) continue;
        for (; last > at; last--) SPOT(odd, last) = SPOT(odd, last - 1);
        SPOT(odd, at) = i;
    }
    glance_number(e, GLANCE_LOOSE, hang ? (float)many - 1.f : 0.f, 1.f, "bodies touch nothing else");
    // Many of them are meant: sparks, leaves, stones on their way.
    if (!hang || many > MANY) return;
    float gap = 0.f;
    V3 from = v3(0.f, 0.f, 0.f);
    const GlancePiece *q = NULL;
    const char *others = "";
    size_t is_ = 0, also = 0;
    for (size_t k = 0; k < TOLD && k < hang; k++) {
        const size_t of = SPOT(odd, k);
        const GlancePiece *x = &AT(e->pieces, AT(heaps, of).first);
        Tri3s rest = {0};
        V3s at = {0};
        for (size_t t = 0; t < e->piece.n; t++) { const Tri3 y = review_tri(e->s, t); if (top_of(up, AT(e->piece, t)) != of) PUSH(m, rest, y); else if (at.n < 3000) PUSH(m, at, y.p[0]); }
        const Bvh tree = bvh_new(m, rest, e->threads);
        float d = FLT_MAX;
        V3 by = x->mid;
        for (size_t i = 0; i < at.n; i++) { Near is; if (bvh_nearest(&tree, AT(at, i), d, &is) && is.d < d) { d = is.d; by = AT(at, i); } }
        if (!(d < FLT_MAX) || d < e->size * .006f) continue;
        if (!q) { q = x; gap = d; from = by; is_ = of; continue; }
        others = TELL("%s%s %s [%.3f,%.3f,%.3f]", others, also++ ? "," : "; so do", glance_part(e, x->first), (double)by.c[0], (double)by.c[1], (double)by.c[2]);
    }
    if (!q) return;
    glance_found(e, GLANCE_LOOSE, 1.f + 40.f * gap / e->size, leastf((float)AT(heaps, is_).px / (float)or1(e->all) * 20.f, 1.f), glance_part(e, q->first),
        TELL("a bit of %s hangs in the air: %s from the nearest thing%s%s; let %s go into what holds it", glance_long(m, glance_far(q->lo, q->hi)), glance_long(m, gap), others, hang > TOLD ? TELL(" and %zu more", hang - TOLD) : "", also ? "each" : "it"),
        from, mostf(glance_far(q->lo, q->hi), gap * 3.f), glance_side(e, q->first));
}

// ---- its pictures, at their own pixels
/// Which picture a material shows most by, and how that lies on a triangle: pixels of it a metre, and how much longer one way than the other.
static const MatLaid *laid_of(const Material *a, int k) { return !a ? NULL : k ? a->normal_map.of ? &a->normal_map : NULL : a->color_map.of ? &a->color_map : NULL; }
static V2 pixel_of(const MatLaid *l, V2 uv) {
    const float u = uv.c[0], v = 1.f - uv.c[1];
    return (V2){{(l->by[0][0] * u + l->by[0][1] * v + l->by[0][2]) * (float)l->of->wide, (l->by[1][0] * u + l->by[1][1] * v + l->by[1][2]) * (float)l->of->high}};
}
static bool lies(const Glance *e, const MatLaid *l, uint32_t t, float *texel, float *longer) {
    const Tri3 q = review_tri(e->s, t);
    const V2 x = pixel_of(l, AT(*e->uv, (size_t)t * 3)), y = pixel_of(l, AT(*e->uv, (size_t)t * 3 + 1)), z = pixel_of(l, AT(*e->uv, (size_t)t * 3 + 2));
    const V3 a = sub(q.p[1], q.p[0]), b = sub(q.p[2], q.p[0]);
    const float u1 = y.c[0] - x.c[0], v1 = y.c[1] - x.c[1], u2 = z.c[0] - x.c[0], v2 = z.c[1] - x.c[1], det = u1 * v2 - u2 * v1, area = len(cross(a, b));
    if (!(fabsf(det) > 1e-6f) || !(area > 1e-20f)) return false;
    const V3 du = mul(sub(mul(a, v2), mul(b, v1)), 1.f / det), dv = mul(sub(mul(b, u1), mul(a, u2)), 1.f / det);
    const float p = dot(du, du), g = dot(dv, dv), o = dot(du, dv), mid = (p + g) / 2.f, off = sqrtf(mostf((p - g) * (p - g) / 4.f + o * o, 0.f));
    *texel = sqrtf(area / fabsf(det));
    *longer = sqrtf((mid + off) / mostf(mid - off, 1e-30f));
    return isfinite(*texel) && isfinite(*longer) && *texel > 0.f;
}
static V2 uv_at(const Glance *e, uint32_t t, V3 p) {
    const Tri3 q = review_tri(e->s, t);
    const V3 c = see_weights(p, q.p[0], q.p[1], q.p[2]);
    V2 uv = {{0.f, 0.f}};
    for (int j = 0; j < 2; j++) for (size_t k = 0; k < 3; k++) uv.c[j] += AT(*e->uv, (size_t)t * 3 + k).c[j] * c.c[k];
    return uv;
}
/// How light it is, or, of a relief, which way it leans, at a pixel of it; it goes on over its sides.
static float value(const MatLaid *l, int64_t x, int64_t y, int k) {
    const int64_t w = (int64_t)l->of->wide, h = (int64_t)l->of->high;
    const Rgba c = l->of->px[(size_t)((y % h + h) % h) * l->of->wide + (size_t)((x % w + w) % w)];
    return k == 0 ? .3f * (float)c.c[0] + .59f * (float)c.c[1] + .11f * (float)c.c[2] : (float)c.c[k - 1];
}
/// Lines that come again every two or three pixels, round one of them: how far they are apart, or 0. Grain, noise and what a JPEG leaves are as unlike two pixels on as one on; such
/// lines are alike again, and only they. `strong`: how much they differ, of 255.
static float lined(const MatLaid *l, V2 at, int normal, float *strong) {
    enum { ROUND = 10, LAGS = 6 };
    float best = 0.f;
    const int64_t x0 = whole((double)floorf(at.c[0])), y0 = whole((double)floorf(at.c[1]));
    for (int way = 0; way < 2; way++) for (int k = normal ? 1 + way : 0; k <= (normal ? 1 + way : 0); k++) {
        float v[2 * ROUND + 1][2 * ROUND + 1 + LAGS], d[LAGS + 1] = {0.f};
        for (int j = 0; j <= 2 * ROUND; j++) for (int i = 0; i <= 2 * ROUND + LAGS; i++) v[j][i] = way ? value(l, x0 + j - ROUND, y0 + i - ROUND, k) : value(l, x0 + i - ROUND, y0 + j - ROUND, k);
        for (int lag = 1; lag <= LAGS; lag++) { for (int j = 0; j <= 2 * ROUND; j++) for (int i = 0; i <= 2 * ROUND; i++) d[lag] += fabsf(v[j][i + lag] - v[j][i]); d[lag] /= (float)((2 * ROUND + 1) * (2 * ROUND + 1)); }
        float is = 0.f;
        if (d[2] < .5f * d[1]) is = 2.f;
        else if (d[3] < .5f * d[1] && d[3] < .5f * d[2]) is = 3.f;
        else if (d[5] < .5f * d[1] && d[2] < d[1] * .9f && d[5] < .6f * d[2]) is = 2.5f;
        if (is > 0.f && d[1] > *strong) { best = is; *strong = d[1]; }
    }
    return best;
}
static void fine(Glance *e) {
    enum { STEP = 5 };
    typedef struct { uint32_t all, thin; double apart, texel; size_t v, at; float strong; } Stuffed;
    Mem *m = e->m;
    struct { Stuffed *p; size_t n, cap; } l = {0};
    if (!e->uv) return;
    SIZED(m, l, e->b->looks.n);
    FILL(l, ((Stuffed){0}));
    for (size_t w = 0; w < GLANCE_VIEWS; w++) for (size_t i = 0; i < e->view[w].at.n; i++) {
        const GlanceView *v = &e->view[w];
        if (i % W % STEP || i / W % STEP || !v->stuff.p[i]) continue;
        const uint32_t t = v->seen.tri.p[i];
        const size_t slot = e->slot && t < e->slot->n ? e->slot->p[t] : 0;
        if (slot >= l.n) continue;
        Stuffed *s = &l.p[slot];
        s->all++;
        float most_ = 0.f, apart = 0.f, size = 0.f;
        for (int k = 0; k < 2; k++) {
            const MatLaid *a = laid_of(&e->b->looks.p[slot], k);
            float texel, longer, strong = 0.f;
            // A small tile that goes over a thing many times is seen from near by, and there a pixel of it is nothing.
            if (!a || a->of->wide < 64 || a->of->high < 64 || !lies(e, a, t, &texel, &longer) || texel < e->size * 1e-4f) continue;
            const V2 at = pixel_of(a, uv_at(e, t, v->at.p[i]));
            if (!(fabsf(at.c[0]) < 1e7f && fabsf(at.c[1]) < 1e7f)) continue;
            const float is = lined(a, at, k, &strong);
            if (is > 0.f && strong > (k ? 14.f : 9.f) && strong > most_) { most_ = strong; apart = is; size = texel; }
        }
        if (!(apart > 0.f)) continue;
        s->thin++;
        s->apart += (double)apart;
        s->texel += (double)size;
        if (most_ > s->strong) { s->strong = most_; s->v = w; s->at = i; }
    }
    float worst = 0.f;
    size_t of = SIZE_MAX, seen = 0;
    for (size_t i = 0; i < l.n; i++) seen += l.p[i].all;
    for (size_t i = 0; i < l.n; i++) { const Stuffed *s = &l.p[i]; const float is = (float)s->thin / (float)or1(s->all); if (s->thin >= 12 && is > .25f && (float)s->thin > .004f * (float)seen && is > worst) { worst = is; of = i; } }
    glance_number(e, GLANCE_FINE, worst, .25f, "of a stuff has lines two or three pixels of its picture apart");
    if (of == SIZE_MAX) return;
    const Stuffed *s = &l.p[of];
    const GlanceView *v = &e->view[s->v];
    const float texel = (float)(s->texel / (double)s->thin), apart = (float)(s->apart / (double)s->thin);
    glance_found(e, GLANCE_FINE, worst / .25f, (float)s->thin / (float)or1(seen), glance_part(e, AT(v->seen.tri, s->at)), TELL("lines %s apart on pixels of %s: too fine for its picture, they smear near by and flicker from afar; draw them 5 pixels apart or more (%s), or give it more of the picture",
        glance_long(m, texel * apart), glance_long(m, texel), glance_long(m, texel * 5.f)), AT(v->at, s->at), texel * 60.f, s->v);
}
static void drawn_out(Glance *e) {
    Mem *m = e->m;
    Flags on = {0};
    Ids l = {0};
    float worst = 0.f, wide_ = 0.f, much = 0.f;
    size_t of = 0, at = SIZE_MAX;
    if (!e->uv) return;
    for (size_t w = 0; w < GLANCE_VIEWS; w++) {
        const GlanceView *v = &e->view[w];
        if (!v->n) continue;
        SIZED(m, on, v->at.n);
        for (size_t i = 0; i < v->at.n; i++) {
            const uint32_t t = v->seen.tri.p[i];
            float texel, longer;
            const MatLaid *a = v->stuff.p[i] ? laid_of(glance_stuff(e, t), 0) : NULL;
            on.p[i] = a && lies(e, a, t, &texel, &longer) && longer > 5.f;
        }
        for (size_t s = 0; s < on.n; s++) {
            if (!on.p[s]) continue;
            patch_of(m, &on, s, &l);
            const float is = (float)l.n / (float)v->n;
            // Where a round end closes in its middle every picture is drawn together: a small place.
            if (is <= worst || l.n < 60) continue;
            // One colour drawn out is one colour.
            double sum = 0., two = 0.;
            for (size_t k = 0; k < l.n; k++) { const double x = (double)v->lab.p[l.p[k]].c[0]; sum += x; two += x * x; }
            sum /= (double)l.n;
            if (sqrt(most(two / (double)l.n - sum * sum, 0.)) < .02) continue;
            float texel = 0.f, longer = 0.f;
            const size_t mid = l.p[l.n / 2];
            lies(e, laid_of(glance_stuff(e, v->seen.tri.p[mid]), 0), v->seen.tri.p[mid], &texel, &longer);
            worst = is; of = w; at = mid; much = longer; wide_ = sqrtf((float)l.n) * see_pixel(&v->cam, W, v->seen.z.p[mid]);
        }
    }
    glance_number(e, GLANCE_DRAWN, worst, .025f, "of what is seen from one side has its picture drawn out");
    if (at == SIZE_MAX) return;
    const GlanceView *v = &e->view[of];
    glance_found(e, GLANCE_DRAWN, worst / .025f, worst * 2.f, glance_part(e, AT(v->seen.tri, at)), TELL("its picture is drawn out to %.0f times its length over some %s: it smears there; lay its UVs out again", (double)leastf(much, 99.f), glance_long(m, wide_)), AT(v->at, at), wide_, of);
}
// ---- feet: one that hangs over what the others stand on, or goes under it
static void feet(Glance *e) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < e->pieces.n; i++) { lo = lower(lo, e->pieces.p[i].lo); hi = upper(hi, e->pieces.p[i].hi); }
    if (!e->pieces.n) return;
    const ProbeFeet o = probe_feet(e->m, &e->whole, lo, hi, &e->tree);
    if (!o.at.n) return;
    const ProbeSpot *x = &o.at.p[0];
    for (size_t i = 1; i < o.at.n; i++) if (o.at.p[i].much > x->much) x = &o.at.p[i];
    const char *off = glance_long(e->m, x->much);
    glance_number(e, GLANCE_FEET, 1.f, 1.f, "a foot is not where the others stand");
    glance_found(e, GLANCE_FEET, 1.f + 20.f * x->much / e->size, .3f, glance_part(e, x->part), o.level ? TELL("one foot goes %s under the floor the other %zu stand on; bring it up to them", off, o.level)
        : TELL("%zu %s not reach the ground the others stand on: %s over it; bring %s down", o.at.n, o.at.n == 1 ? "foot does" : "feet do", off, o.at.n == 1 ? "it" : "them"), x->at, .1f * e->size, glance_side(e, x->part));
}
void glance_made(Glance *e) {
    open_(e);
    loose(e);
    feet(e);
    fine(e);
    drawn_out(e);
}
