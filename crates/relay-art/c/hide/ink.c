// src/hide/ink.rs in C, but for its coats (coats.c) and Sheet::at and Chart (marks.c): drawings on a skin by place. The skin about a place
// is laid flat from it, each point where its own steps over the skin take it, or unrolled round a limb; the drawing is laid on that.
#include "hide/work.h"
#include "base/sort.h"

enum { GRAIN = 1024 };

// ---- how far within its lines each place of a drawing is
typedef struct { D2 a, b; } Side;
LIST(Side, Sides);
typedef struct { Mem *m; const Sides *sides; D2 from; double step; HideSheet *to; } Rows;
typedef struct { double x; int32_t by; } Crossing;
LIST(Crossing, Crossings);
static uint64_t drank(double x) { uint64_t b; memcpy(&b, &x, 8); return b >> 63 ? ~b : b | (uint64_t)1 << 63; }
static void rows(void *of, size_t from, size_t to) {
    const Rows *a = of;
    const Sides *all = a->sides;
    size_t w = a->to->size[0];
    Mem own;
    mem_open(&own);
    Keyeds near = {0}, spare = {0}, order = {0};
    Crossings hits = {0};
    for (size_t row = from; row < to; row++) {
        double y = a->from.c[1] + (double)row * a->step;
        // Those near its own height first.
        near.n = 0; order.n = 0; hits.n = 0;
        for (size_t i = 0; i < all->n; i++) {
            Side e = AT(*all, i);
            double lo = least(e.a.c[1], e.b.c[1]), hi = most(e.a.c[1], e.b.c[1]);
            PUSH(&own, near, (Keyed){drank(most(most(lo - y, y - hi), 0.)), (uint32_t)i});
            if ((e.a.c[1] <= y) == (e.b.c[1] <= y)) continue;
            double x = e.a.c[0] + (e.b.c[0] - e.a.c[0]) * (y - e.a.c[1]) / (e.b.c[1] - e.a.c[1]);
            PUSH(&own, order, (Keyed){drank(x), (uint32_t)hits.n});
            PUSH(&own, hits, (Crossing){x, e.b.c[1] > e.a.c[1] ? 1 : -1});
        }
        sort_keyed(&own, &near, &spare, 1);
        sort_keyed(&own, &order, &spare, 1);
        float *out = SPAN(a->to->far, row * w, w);
        size_t passed = 0;
        int32_t wound = 0;
        for (size_t k = 0; k < w; k++) {
            double x = a->from.c[0] + (double)k * a->step, nearest = DBL_MAX;
            for (size_t i = 0; i < near.n; i++) {
                Side s = AT(*all, AT(near, i).v);
                double d = most(most(least(s.a.c[1], s.b.c[1]) - y, y - most(s.a.c[1], s.b.c[1])), 0.);
                if (d * d >= nearest) break;
                double ex = s.b.c[0] - s.a.c[0], ey = s.b.c[1] - s.a.c[1], vx = x - s.a.c[0], vy = y - s.a.c[1];
                double t = within((vx * ex + vy * ey) / most(ex * ex + ey * ey, 1e-18), 0., 1.);
                nearest = least(nearest, dsq(vx - ex * t) + dsq(vy - ey * t));
            }
            while (passed < order.n && AT(hits, AT(order, passed).v).x <= x) wound += AT(hits, AT(order, passed++).v).by;
            float d = (float)least(sqrt(nearest), 1.);
            out[k] = wound ? d : -d;
        }
    }
    mem_close(&own);
}
/// every: how wide one of a band is, 0 for what is no band.
static HideSheet sheet(Mem *m, HideLoops loops, double every, double pad, unsigned threads) {
    D2 b[2];
    hide_bounds(loops, b);
    for (int k = 0; k < 2; k++) { b[0].c[k] -= pad; b[1].c[k] += pad; }
    if (every > 0.) { b[0].c[0] = 0.; b[1].c[0] = every; }
    double w = b[1].c[0] - b[0].c[0], h = b[1].c[1] - b[0].c[1];
    double step = most(most(most(w, h) / 700., sqrt(w * h / 360000.)), 1e-6);
    HideSheet out = {.from = {(float)b[0].c[0], (float)b[0].c[1]}, .step = (float)step, .size = {place(ceil(w / step)) + 2, place(ceil(h / step)) + 2}};
    Sides sides = {0};
    for (size_t i = 0; i < loops.n; i++) for (size_t k = 0, n = AT(loops, i).n; k < n; k++) PUSH(m, sides, (Side){AT(AT(loops, i), k), AT(AT(loops, i), (k + 1) % n)});
    SIZED(m, out.far, out.size[0] * out.size[1]);
    Rows r = {m, &sides, b[0], step, &out};
    share(out.size[1], 8, threads, rows, &r);
    return out;
}
static HideLoops sized(Mem *m, HideLoops l, double x, double y, double off) {
    HideLoops out = {0};
    for (size_t i = 0; i < l.n; i++) { D2s one = {0}; for (size_t k = 0; k < AT(l, i).n; k++) { D2 p = AT(AT(l, i), k); PUSH(m, one, (D2){{(p.c[0] + off) * x, p.c[1] * y}}); } PUSH(m, out, one); }
    return out;
}

// ---- the skin laid flat
/// The points beside each point, in order and each once: those of `v` are from[v] to to[v].
typedef struct { Ids from, to, all; } Beside;
static Beside beside(Mem *m, const HideGround *g) {
    size_t n = g->mesh->at.n;
    Beside b = {0};
    SIZED(m, b.from, n + 1);
    FILL(b.from, 0);
    for (size_t i = 0; i < g->faces.n; i++) { const uint32_t *t = SPAN(g->mesh->corners, (size_t)AT(g->faces, i) * 3, 3); for (int k = 0; k < 3; k++) AT(b.from, t[k] + 1) += 2; }
    for (size_t v = 0; v < n; v++) AT(b.from, v + 1) += AT(b.from, v);
    SIZED(m, b.all, g->faces.n * 6);
    SIZED(m, b.to, n);
    for (size_t v = 0; v < n; v++) AT(b.to, v) = AT(b.from, v);
    // Put in where it belongs as it comes.
    for (size_t i = 0; i < g->faces.n; i++) {
        const uint32_t *t = SPAN(g->mesh->corners, (size_t)AT(g->faces, i) * 3, 3);
        for (int k = 0; k < 3; k++) for (int e = 1; e < 3; e++) {
            uint32_t v = t[k], q = t[(k + e) % 3], at = AT(b.from, v), end = AT(b.to, v);
            while (at < end && AT(b.all, at) < q) at++;
            if (at < end && AT(b.all, at) == q) continue;
            for (uint32_t j = end; j > at; j--) AT(b.all, j) = AT(b.all, j - 1);
            AT(b.all, at) = q;
            AT(b.to, v) = end + 1;
        }
    }
    return b;
}
static bool here(const Beside *b, size_t v) { return AT(b->to, v) > AT(b->from, v); }

/// The least of them on top.
LIST(uint64_t, Heap);
static void heap_put(Mem *m, Heap *h, uint64_t x) {
    PUSH(m, *h, x);
    size_t i = h->n - 1;
    while (i && AT(*h, (i - 1) / 2) > x) { AT(*h, i) = AT(*h, (i - 1) / 2); i = (i - 1) / 2; }
    AT(*h, i) = x;
}
static uint64_t heap_take(Heap *h) {
    uint64_t top = AT(*h, 0), x = AT(*h, h->n - 1);
    h->n--;
    size_t i = 0;
    while (i * 2 + 1 < h->n) {
        size_t c = i * 2 + 1;
        if (c + 1 < h->n && AT(*h, c + 1) < AT(*h, c)) c++;
        if (AT(*h, c) >= x) break;
        AT(*h, i) = AT(*h, c);
        i = c;
    }
    if (h->n) AT(*h, i) = x;
    return top;
}
static uint64_t key_of(float far, size_t v) { return (uint64_t)to_u32(far * 1e7f) << 32 | (uint32_t)v; }
/// A way in the plane of one place, brought to that of another.
static V3 brought(V3 x, V3 a, V3 b) { V3 s = add(a, b); return flat(sub(x, mul(s, dot(x, b) * 2.f / mostf(dot(s, s), 1e-9f))), b); }
static V2 stepped(V3 x, V3 n, V3 d) {
    V3 f = sub(d, mul(n, dot(d, n))), y = cross(n, x);
    float k = len(d) / mostf(len(f), 1e-9f);
    return (V2){{dot(f, x) * k, dot(f, y) * k}};
}
/// How far it is to `q` straight over a face of `v` and `q`, both past the drawing, by the edge of `v` it lies over: on a drum's side or a car's door
/// the ways along edges are far too long. FLT_MAX: none of its edges comes within `r`.
static float straight(const HideGround *g, const Beside *near, V2s uv, Flags done, size_t v, size_t q, float r) {
    const V3s *pos = &g->mesh->at;
    float best = FLT_MAX;
    for (size_t i = AT(near->from, v); i < AT(near->to, v); i++) {
        size_t w = AT(near->all, i);
        if (w == q || !AT(done, w) || !(hypotf(AT(uv, w).c[0], AT(uv, w).c[1]) > r)) continue;
        V2 a = AT(uv, v), b = AT(uv, w);
        float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], t = withinf(-(a.c[0] * x + a.c[1] * y) / mostf(x * x + y * y, 1e-12f), 0.f, 1.f), off = hypotf(a.c[0] + x * t, a.c[1] + y * t);
        if (off > r) continue;
        for (size_t k = AT(near->from, w); k < AT(near->to, w); k++) if (AT(near->all, k) == q) {
            V3 p = AT(*pos, v);
            best = leastf(best, off + len(sub(AT(*pos, q), add(p, mul(sub(AT(*pos, w), p), t)))));
        }
    }
    return best;
}
/// Each point where the steps over the skin from `foot` lead, averaged over those before it. None farther than `r`.
static V2s spread(Mem *m, const HideGround *g, const Beside *near, const HideFoot *foot, V3 right, float r) {
    static const V2 NONE = {{NAN, NAN}};
    const V3s *pos = &g->mesh->at, *n = &g->normals;
    V2s uv = {0};
    V3s way = {0};
    Floats far = {0};
    Flags done = {0};
    Heap heap = {0};
    SIZED(m, uv, pos->n); SIZED(m, way, pos->n); SIZED(m, far, pos->n); SIZED(m, done, pos->n);
    FILL(uv, NONE); FILL(way, v3(0.f, 0.f, 0.f)); FILL(far, FLT_MAX); FILL(done, 0);
    for (size_t k = 0; k < 3; k++) {
        uint32_t v = AT(g->mesh->corners, (size_t)foot->face * 3 + k);
        V3 d = sub(AT(*pos, v), foot->at);
        AT(uv, v) = stepped(right, foot->up, d);
        AT(way, v) = brought(right, foot->up, AT(*n, v));
        AT(far, v) = len(d);
        heap_put(m, &heap, key_of(AT(far, v), v));
    }
    while (heap.n) {
        size_t v = (uint32_t)heap_take(&heap);
        if (AT(done, v)) continue;
        // Out of all that came before it.
        V2 p = {{0.f, 0.f}};
        V3 x = v3(0.f, 0.f, 0.f);
        float all = 0.f;
        bool any = false;
        for (size_t i = AT(near->from, v); i < AT(near->to, v); i++) {
            size_t q = AT(near->all, i);
            if (!AT(done, q)) continue;
            any = true;
            V3 d = sub(AT(*pos, v), AT(*pos, q)), mid = unit(add(AT(*n, q), AT(*n, v)));
            float w = 1.f / mostf(len(d), 1e-6f);
            V2 s = stepped(brought(AT(way, q), AT(*n, q), mid), mid, d);
            for (int k = 0; k < 2; k++) p.c[k] = p.c[k] + (AT(uv, q).c[k] + s.c[k]) * w;
            x = add(x, mul(brought(AT(way, q), AT(*n, q), AT(*n, v)), w));
            all += w;
        }
        if (any) { AT(uv, v) = (V2){{p.c[0] / all, p.c[1] / all}}; AT(way, v) = flat(x, AT(*n, v)); }
        AT(done, v) = 1;
        // Round the far side of a limb the ways about it meet, and say nothing there.
        float own = hypotf(AT(uv, v).c[0], AT(uv, v).c[1]);
        bool meets = own < 0.6f * AT(far, v) - 0.004f;
        if (meets) { AT(uv, v) = NONE; AT(done, v) = 0; continue; }
        bool past = own > r || AT(far, v) > r * 1.2f;
        for (size_t i = AT(near->from, v); i < AT(near->to, v); i++) {
            size_t q = AT(near->all, i);
            if (AT(done, q) || (past && !(own > r))) continue;
            float d = past ? straight(g, near, uv, done, v, q, r) : AT(far, v) + len(sub(AT(*pos, q), AT(*pos, v)));
            if (!AT(done, q) && d < AT(far, q)) { AT(far, q) = d; heap_put(m, &heap, key_of(d, q)); }
        }
    }
    for (size_t v = 0; v < uv.n; v++) if (!AT(done, v)) AT(uv, v) = NONE;
    return uv;
}

// ---- where each point is on it, for a face and for a band
typedef struct { const HideGround *g; const Beside *near; const HideFace *f; bool both; float eye, low; V2 *uv; } Faced;
static void faced(void *of, size_t from, size_t to) {
    const Faced *a = of;
    // Round the head from a line through its middle: across a cheek as far as a hand goes over it.
    const float r = 7.6f;
    for (size_t v = from; v < to; v++) {
        a->uv[v] = (V2){{NAN, NAN}};
        if (!here(a->near, v)) continue;
        V3 p = hide_cm(a->f, AT(a->g->mesh->at, v));
        if (p.c[2] < a->low || fabsf(p.c[0]) > 13.f) continue;
        float u = atan2f(a->both ? fabsf(p.c[0]) : p.c[0], -(p.c[1] + 1.0f)) * r;
        a->uv[v] = (V2){{u * a->f->cm, (p.c[2] - a->eye) * a->f->cm}};
    }
}
typedef struct { const HideGround *g; const Beside *near; const Flags *own; V3 mid, axis, a, c; float height, size, zero, sign, r, off, turn; bool down, mirror; V2 *uv; } Rounded;
static float share_of(const HideGround *g, const Flags *own, size_t v) {
    float sum = -0.f;
    const Hang *h = &AT(g->hangs, v);
    for (int i = 0; i < HANGS; i++) if (AT(*own, h->c[i].bone)) sum += h->c[i].by;
    return sum;
}
static void rounded(void *of, size_t from, size_t to) {
    const Rounded *a = of;
    for (size_t v = from; v < to; v++) {
        a->uv[v] = (V2){{NAN, NAN}};
        if (!here(a->near, v) || v >= a->g->hangs.n || share_of(a->g, a->own, v) < 0.35f) continue;
        V3 d = sub(AT(a->g->mesh->at, v), a->mid);
        float y = dot(d, a->axis) - a->height;
        if (fabsf(y) > a->size * 0.5f + 0.05f * a->g->s) continue;
        // It rises as it goes round when it is turned.
        float t = (atan2f(dot(d, a->c), dot(d, a->a)) - a->zero) * a->sign;
        t = remf(t + PI_F, TAU_F) - PI_F;
        a->uv[v] = (V2){{(t * a->r + a->off) * (a->mirror ? -1.f : 1.f), (a->down ? -y : y) + withinf(a->turn, -2.f, 2.f) * a->r * sinf(t)}};
    }
}

// ---- the drawing and the limb it is on
static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static bool ends(const char *s, size_t n, const char *with) { size_t k = strlen(with); return n >= k && !memcmp(s + n - k, with, k); }
static const char *const MIDDLE[6] = {"spine", "pelvis", "neck", "head", "clavicle", "jaw"}, *const ARM[3] = {"upperarm", "lowerarm", "hand"}, *const LEG[3] = {"thigh", "calf", "foot"};
static bool begins_any(const char *s, const char *const *with, size_t n) { for (size_t i = 0; i < n; i++) if (begins(s, with[i])) return true; return false; }
static const char *cut(Mem *m, const char *s, size_t n) { return hide_plain(m, (Text){s, n}); }
static size_t untwisted(const char *s) { const char *t = strstr(s, "_twist"); return t ? (size_t)(t - s) : strlen(s); }
/// Its loops; false: `why`, or NULL there when it has none.
static bool drawn(Mem *m, const HidePen *pen, const RInkRecipe *h, HideArt *art, const char **why) {
    const char *no = "";
    *why = NULL;
    *art = (HideArt){0};
    if (h->what.is == INK_WHAT_NAMED) {
        const char *name = hide_plain(m, h->what.named);
        if (!h->round) return hide_flat(m, pen, name, art);
        if (hide_band(m, pen, name, art)) return true;
        if (!hide_flat(m, pen, name, art)) return false;
        *art = (HideArt){sized(m, art->loops, 1., 1., 0.56), 1.12};
        return true;
    }
    if (h->what.is == INK_WHAT_TEXT) {
        if (!hide_written(m, pen, hide_plain(m, h->what.text.text), hide_plain(m, h->what.text.font), art, &no)) { *why = rig_words(m, "ink(): %s", no); return false; }
        if (!h->round) *art = (HideArt){hide_whole(m, art->loops), 0.};
        return true;
    }
    HideLoops raw = {0}, l = {0};
    if (!pen->svg(pen->of, m, hide_plain(m, h->what.path), &raw, &no)) { *why = rig_words(m, "ink(): %s", no); return false; }
    if (!pen->regions(pen->of, m, raw, &l)) return false;
    l = hide_whole(m, l);
    art->loops = l;
    if (!h->round) return true;
    D2 b[2];
    hide_bounds(l, b);
    double w = b[1].c[0] - b[0].c[0], t = b[1].c[1] - b[0].c[1];
    art->every = w / t * 1.08;
    for (size_t i = 0; i < l.n; i++) for (size_t k = 0; k < AT(l, i).n; k++) { D2 *p = &AT(AT(l, i), k); *p = (D2){{(p->c[0] - b[0].c[0]) / t + w / t * 0.04, p->c[1] / t}}; }
    return true;
}

typedef struct { Mem *m; const HideOver *a; const HideGround *g; const RInkRecipe *h; const Beside *near; HideArt art; float soft; } Inks;
static float span_of(V3s ring, V3 from, V3 d) {
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t i = 0; i < ring.n; i++) { float x = dot(sub(AT(ring, i), from), d); lo = leastf(lo, x); hi = mostf(hi, x); }
    return (lo + hi) / 2.f;
}
/// How it lies about a place: right on it, up on it, and whether it is the other one's image.
typedef struct { HideFoot foot; V3 up, right; bool mirror; float turn; } Lies;
static bool round_limb(const Inks *k, const Lies *l, const HideBone *b, const char *bone, const char *base, bool middle, HideChart *out) {
    const HideGround *g = k->g;
    const Mesh *mesh = g->mesh;
    float s = g->s, size = k->h->size.is ? (float)k->h->size.v : (float)(0.05 * (double)s);
    V3 axis = middle ? v3(0.f, 0.f, 1.f) : b->axis;
    float height = dot(sub(l->foot.at, b->at), axis);
    // Whatever hangs on this limb and on no other.
    const char *side = middle ? "" : ends(bone, strlen(bone), "_r") ? "_r" : "_l";
    bool arm = begins_any(base, ARM, 3), leg = begins_any(base, LEG, 3);
    Flags own = {0};
    const Joints *joints = &k->a->f->joints;
    for (size_t i = 0; i < joints->n; i++) {
        const char *n = AT(*joints, i).name;
        const char *plain = cut(k->m, n, untwisted(n));
        bool of = middle ? begins_any(plain, MIDDLE, 6) : arm ? begins_any(plain, ARM, 3) : leg ? begins_any(plain, LEG, 3) : begins(plain, base);
        PUSH(k->m, own, of && ends(n, strlen(n), side) ? 1 : 0);
    }
    // The middle of the limb there, off the bone as that may be.
    V3s ring = {0};
    for (size_t v = 0; v < mesh->at.n; v++) {
        if (!here(k->near, v) || v >= g->hangs.n || !(share_of(g, &own, v) > 0.5f)) continue;
        if (fabsf(dot(sub(AT(mesh->at, v), b->at), axis) - height) < mostf(size, 0.03f * s)) PUSH(k->m, ring, AT(mesh->at, v));
    }
    if (ring.n < 8) return false;
    V3 c = unit(cross(axis, l->right)), a = unit(cross(c, axis)), mid = add(b->at, add(mul(a, span_of(ring, b->at, a)), mul(c, span_of(ring, b->at, c))));
    float r = -0.f;
    for (size_t i = 0; i < ring.n; i++) { V3 d = sub(AT(ring, i), mid); r += hypotf(dot(d, a), dot(d, c)); }
    r /= (float)ring.n;
    float round_ = TAU_F * r, every = (float)k->art.every * size, times_ = mostf(roundf(round_ / every), 1.f), by = round_ / (times_ * every);
    V3 d = sub(l->foot.at, mid);
    *out = (HideChart){.round = round_, .every = every * by, .soft = k->soft};
    SIZED(k->m, out->uv, mesh->at.n);
    Rounded w = {g, k->near, &own, mid, axis, a, c, height, size, atan2f(dot(d, c), dot(d, a)), dot(cross(axis, l->right), l->foot.up) > 0.f ? 1.f : -1.f, r, 0.5f * every * by, tanf(l->turn), dot(axis, l->up) < 0.f, l->mirror, out->uv.p};
    share(mesh->at.n, GRAIN, k->a->threads, rounded, &w);
    out->sheet = sheet(k->m, sized(k->m, k->art.loops, (double)(size * by), (double)size, 0.), (double)(every * by), 0.006, k->a->threads);
    return true;
}
static HideChart laid_flat(const Inks *k, const Lies *l) {
    const RInkRecipe *h = k->h;
    double size = h->size.is ? h->size.v : (h->what.is == INK_WHAT_TEXT ? 0.14 : 0.12) * (double)k->g->s, far = 0.;
    // Turned as a clock's hand, its own right goes down.
    V3 right = add(mul(l->right, cosf(l->turn)), mul(l->up, -sinf(l->turn)));
    D2 b[2];
    hide_bounds(k->art.loops, b);
    for (int i = 0; i < 4; i++) far = most(far, fabs(b[i / 2].c[i % 2]));
    HideChart out = {.soft = k->soft};
    out.uv = spread(k->m, k->g, k->near, &l->foot, right, (float)(far * 1.42 * size) + 0.02f * k->g->s);
    for (size_t v = 0; v < out.uv.n && l->mirror; v++) AT(out.uv, v).c[0] = -AT(out.uv, v).c[0];
    out.sheet = sheet(k->m, sized(k->m, k->art.loops, size, size, 0.), 0., 0.008, k->a->threads);
    return out;
}
/// What is wrong, NULL for nothing. `first`: the first place it is at.
static const char *at_place(const Inks *k, const HideFoot *foot, const HideFoot *first, bool other, HideMarks *out) {
    Mem *m = k->m;
    const HideGround *g = k->g;
    const RInkRecipe *h = k->h;
    // Up on a trunk is up; on a limb it is toward the body, as on one that hangs.
    HideHung hang;
    hide_hang(g, foot, &hang);
    size_t top = 0;
    for (size_t i = 1; i < hang.n; i++) if (rank(hang.c[i].by) >= rank(hang.c[top].by)) top = i;
    // Cloth that fell has not been hung on bones yet when it is painted: the bone is the one the place was told by.
    const char *held = hang.n ? hang.c[top].bone : hide_plain(m, h->at), *bone = cut(m, held, hang.n ? untwisted(held) : strcspn(held, ":@+! "));
    size_t n = strlen(bone);
    while (ends(bone, n, "_l")) n -= 2;
    while (ends(bone, n, "_r")) n -= 2;
    while (n && ((bone[n - 1] >= '0' && bone[n - 1] <= '9') || bone[n - 1] == '_')) n--;
    const char *base = cut(m, bone, n);
    bool middle = begins_any(base, MIDDLE, 6), both = h->both, text = h->what.is == INK_WHAT_TEXT;
    const HideBone *b = hide_bone(g, bone);
    if (!b) b = hide_bone_of(g, bone, "_l");
    // What has no limbs, a car, stands as it stands whatever way its doors' bones go.
    bool limbed = hide_bone(g, "thigh_l") || hide_bone(g, "upperarm_l");
    V3 up = flat(b && limbed && !middle ? mul(b->axis, -1.f) : v3(0.f, 0.f, 1.f), foot->up);
    if (!(len(up) > 0.2f)) up = flat(v3(0.f, -1.f, 0.f), foot->up);
    // The other side's is this one's image, but for what is read.
    Lies l = {*foot, up, cross(up, foot->up), other && both && !text && foot->at.c[0] * first->at.c[0] < 0.f, (float)dto_radians(h->turn) * (both && foot->at.c[0] < 0.f ? -1.f : 1.f)};
    HideChart chart;
    if (!h->round) chart = laid_flat(k, &l);
    else if (!b || !*base) return rig_words(m, "ink(round=True) goes round a limb, and %s is on none", rig_quoted(m, hide_plain(m, h->at)));
    else if (!round_limb(k, &l, b, bone, base, middle, &chart)) return rig_words(m, "ink(round=True) at %s finds no limb to go round", rig_quoted(m, hide_plain(m, h->at)));
    PUSH(m, out->charts, chart);
    return NULL;
}
static const char *inked(Mem *m, const HideOver *a, const HideGround *g, const RInkRecipe *h, HideMarks *out) {
    Beside near = beside(m, g);
    Inks k = {.m = m, .a = a, .g = g, .h = h, .near = &near, .soft = hide_says(h->kind, "tattoo") ? 0.00035f + 0.0016f * (float)h->worn : hide_says(h->kind, "paint") ? 0.0005f : 0.0008f};
    const char *name = h->what.is == INK_WHAT_NAMED ? hide_plain(m, h->what.named) : "", *why = NULL;
    bool on_face = false;
    for (int i = 0; i < HIDE_FACES; i++) on_face = on_face || !strcmp(hide_FACES[i], name);
    if (on_face) {
        const HideFace *f = g->face;
        if (!f) return rig_words(m, "ink(%s) is for a face, and this body has none", rig_quoted(m, name));
        HideLoops loops = {0};
        if (!hide_painted(m, a->pen, name, f, &loops)) loops.n = 0;
        double cm = (double)f->cm * (h->size.is ? h->size.v / (0.24 * (double)f->cm * 100.) : 1.);
        HideChart c = {.soft = k.soft};
        SIZED(m, c.uv, a->mesh->at.n);
        Faced w = {g, &near, f, h->both, hide_cm(f, f->eye).c[2], hide_cm(f, f->chin).c[2] - 9.f, c.uv.p};
        share(a->mesh->at.n, GRAIN, a->threads, faced, &w);
        c.sheet = sheet(m, sized(m, loops, cm, cm, 0.), 0., 0.012, a->threads);
        PUSH(m, out->charts, c);
        return NULL;
    }
    bool good = drawn(m, a->pen, h, &k.art, &why);
    if (why) return why;
    if (!good || !k.art.loops.n) return "ink(): there is nothing in this drawing to fill: an SVG path is filled, so close it round what is to be dark";
    HideFounds found = {0};
    HideFeet feet = {0};
    RTexts at = {0};
    PUSH(m, at, h->at);
    if (!hide_find(m, g, a->places, &at, true, h->both, NULL, a->threads, &found, &why)) return why;
    for (size_t i = 0; i < found.n; i++) if (AT(found, i).has) PUSH(m, feet, AT(found, i).mid);
    if (!feet.n) return rig_words(m, "ink(): there is no skin at %s", rig_quoted(m, hide_plain(m, h->at)));
    for (size_t i = 0; i < feet.n; i++) if ((why = at_place(&k, &AT(feet, i), &AT(feet, 0), i % 2 == 1, out))) return why;
    return NULL;
}
bool hide_inked(Mem *m, const HideOver *a, const RInkRecipe *h, const uint8_t key[32], HideMarks *out, RSpan *where, const char **why) {
    HideGround g = hide_ground(m, a->f, a->mesh, a->hangs, a->face, a->is, a->threads);
    *out = hide_none(key);
    if (!g.faces.n) return true;
    const char *no = inked(m, a, &g, h, out);
    if (!no) return true;
    *why = hide_named(m, no, "skin()", "ink()");
    *where = h->span;
    return false;
}
