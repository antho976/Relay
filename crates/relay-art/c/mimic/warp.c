// This head laid on the usual one, by its eyes, its lips and what stands out between and beside them.
#include "mimic/in.h"

V3 mimic_warped(const MimicWarp *w, V3 q) {
    V3 o = add(w->to, mul(sub(q, w->from), w->k));
    for (size_t i = 0; i < w->at.n; i++) o = add(o, mul(w->by.p[i], len(sub(q, w->at.p[i]))));
    return o;
}
/// Straight lines between the pairs and no more bend than those need: |r|, with nothing far off, on top of the size that fits them best.
static bool warp_of(Mem *m, V3s from, V3s to, MimicWarp *out) {
    const size_t n = from.n; MimicWarp w = {.k = 1.f};
    if (n < 4 || to.n != n) return false;
    for (size_t i = 0; i < n; i++) { w.from = add(w.from, mul(from.p[i], 1.f / (float)n)); w.to = add(w.to, mul(to.p[i], 1.f / (float)n)); }
    double ab = 0., aa = 0., far = 0.;
    for (size_t i = 0; i < n; i++) { const V3 a = sub(from.p[i], w.from), b = sub(to.p[i], w.to); ab += (double)dot(a, b); aa += (double)dot(a, a); }
    if (!(aa > 0.) || !(ab > 0.)) return false;
    w.k = (float)(ab / aa); far = sqrt(aa / (double)n);
    Reals a = {0}, b = {0}; const size_t k = n + 1;
    SIZED(m, a, k * k); SIZED(m, b, k * 3); FILL(a, 0.); FILL(b, 0.);
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) a.p[i * k + j] = (double)len(sub(from.p[i], from.p[j])) / far;
        // Not to the very point: two that nearly fall on each other and go apart would tear all that is round them.
        a.p[i * k + i] = -0.02; a.p[i * k + n] = a.p[n * k + i] = 1.;
        const V3 d = sub(to.p[i], add(w.to, mul(sub(from.p[i], w.from), w.k)));
        for (int c = 0; c < 3; c++) b.p[i * 3 + (size_t)c] = (double)d.c[c];
    }
    if (!mimic_solved(m, a.p, b.p, k, 3)) return false;
    for (size_t i = 0; i < n; i++) { PUSH(m, w.at, from.p[i]); PUSH(m, w.by, v3((float)(b.p[i * 3] / far), (float)(b.p[i * 3 + 1] / far), (float)(b.p[i * 3 + 2] / far))); }
    w.to = add(w.to, v3((float)b.p[n * 3], (float)b.p[n * 3 + 1], (float)b.p[n * 3 + 2]));
    *out = w;
    return true;
}

// ---- what stands out on a face, looked for alike on both
typedef struct { const Bvh *skin; float mid, eye, wide, corner, high; V3 eyes, lips; bool half; } Face;   // wide: half the mouth; corner: how far back its corners are; high: from the lips to the eyes
enum { MARKS = 17 };
typedef struct { V3 at[MARKS]; bool has[MARKS]; } Marks;
static bool ahead_of(const Face *f, float x, float z, V3 *out) {
    const float s = x < 0.f ? -1.f : 1.f; x = mostf(fabsf(x), 0.003f * f->high);         // beside the very middle, where one ray may go in between two faces
    const V3 o = v3(f->mid + (f->half ? x : s * x), f->eyes.c[1] - 8.f * f->high, z); Hit h;
    if (!bvh_ray(f->skin, o, v3(0.f, 1.f, 0.f), 16.f * f->high, &h)) return false;
    *out = v3(f->mid + s * x, o.c[1] + h.t, z);
    return true;
}
static bool beside_of(const Face *f, float side, float y, float z, V3 *out) {
    const float s = f->half ? 1.f : side; const V3 o = v3(f->mid + s * 8.f * f->high, y, z); Hit h;
    if (!bvh_ray(f->skin, o, v3(-s, 0.f, 0.f), 8.f * f->high, &h)) return false;
    *out = v3(f->mid + side * (8.f * f->high - h.t), y, z);
    return true;
}
/// Of a line up the face at `x`, the place farthest along `way`.
static bool farthest(const Face *f, float x, float low, float high, V3 way, V3 *out) {
    bool any = false; float best = 0.f; V3 p;
    for (int i = 0; i <= 48; i++) if (ahead_of(f, x, low + (high - low) * (float)i / 48.f, &p)) { const float d = dot(p, way); if (!any || d > best) { best = d; *out = p; any = true; } }
    return any;
}
static Marks marks_of(const Face *f) {
    Marks k = {0}; const float e = f->eyes.c[2], l = f->lips.c[2], h = f->high; const V3 out = v3(0.f, -1.f, 0.f), in = v3(0.f, 1.f, 0.f);
    #define MARK(i, ...) k.has[i] = __VA_ARGS__
    MARK(0, ahead_of(f, 0.f, e, &k.at[0]));
    MARK(1, farthest(f, 0.f, l + 0.14f * h, e - 0.1f * h, out, &k.at[1]));
    MARK(2, k.has[1] && farthest(f, 0.f, l + 0.06f * h, k.at[1].c[2], in, &k.at[2]));
    MARK(3, farthest(f, 0.f, l - 0.95f * h, l - 0.2f * h, v3(0.f, -0.7f, -0.7f), &k.at[3]));
    MARK(4, k.has[3] && farthest(f, 0.f, k.at[3].c[2], l - 0.05f * h, in, &k.at[4]));
    MARK(5, ahead_of(f, 0.f, e + 0.7f * h, &k.at[5]));
    for (int s = 0; s < 2; s++) {
        const float w = s ? -1.f : 1.f;
        MARK(6 + s, farthest(f, w * f->eye, e + 0.2f * h, e + 0.55f * h, v3(0.f, -0.94f, 0.34f), &k.at[6 + s]));
        MARK(8 + s, ahead_of(f, w * 1.1f * f->eye, e - 0.45f * h, &k.at[8 + s]));
        MARK(10 + s, ahead_of(f, w * 1.4f * f->wide, l + 0.02f * h, &k.at[10 + s]));
        MARK(12 + s, beside_of(f, w, f->eyes.c[1] + 0.6f * h, e - 0.25f * h, &k.at[12 + s]));
        MARK(14 + s, beside_of(f, w, f->corner + 0.35f * h, l - 0.3f * h, &k.at[14 + s]));
    }
    { Hit t; const V3 o = v3(f->mid + 0.003f * h, f->eyes.c[1] + 1.1f * h, e + 9.f * h); if (bvh_ray(f->skin, o, v3(0.f, 0.f, -1.f), 9.f * h, &t)) { k.has[16] = true; k.at[16] = v3(f->mid, o.c[1], o.c[2] - t.t); } }
    #undef MARK
    return k;
}
static V3 along(const Scan *s, Ids line, float t) {
    float all = 0.f, at = 0.f;
    for (size_t i = 1; i < line.n; i++) all += len(sub(AT(s->base.on, line.p[i]), AT(s->base.on, line.p[i - 1])));
    for (size_t i = 1; i < line.n; i++) { const V3 a = AT(s->base.on, line.p[i - 1]), b = AT(s->base.on, line.p[i]); const float l = len(sub(b, a)); if (at + l >= t * all) return lerp(a, b, (t * all - at) / mostf(l, 1e-9f)); at += l; }
    return AT(s->base.on, AT(line, line.n - 1));
}
bool mimic_fit(Mem *to, const MimicHead *h, const HeadLore *lore, MimicFit *out) {
    Mem own, *m = &own; const Scan *s = &lore->scan; const BustBase *b = &s->base; V3s a = {0}, c = {0}; Tri3s skin = {0}; const MimicMouth *k = &h->mouth; const CageNet *net = &AT(b->nets, 0);
    mem_open(m);
    #define PAIR(u, p) do { PUSH(m, a, u); PUSH(m, c, p); } while (0)
    for (size_t f = 0; f < cage_faces(net); f++) {
        size_t n; const uint32_t *v = cage_face(net, f, &n); bool in = false;
        for (size_t i = 0; i < n; i++) in |= (AT(s->is, v[i]) & 3) != 0;
        for (size_t i = 2; !in && i < n; i++) PUSH(m, skin, ((Tri3){{AT(b->on, v[0]), AT(b->on, v[i - 1]), AT(b->on, v[i])}}));
    }
    const Bvh usual = bvh_new(m, skin, h->threads);
    // ---- the lids, along their edges
    const V3 ball = v3(s->eye.n ? s->eye.p[0].c[0] : 3.2f, s->eye.n ? s->eye.p[0].c[1] : -7.2f, s->eye.n ? s->eye.p[0].c[2] : 0.f);
    for (int e = 0; e < 2; e++) {
        const MimicEye *x = &h->eye[e]; const float side = e ? -1.f : 1.f;
        if (!x->is || !x->lids) continue;
        for (int i = 0; i <= 5; i++) for (int u = 0; u < (i % 5 ? 2 : 1); u++) {
            const float t = (float)i / 5.f; V3 q = along(s, b->edge[u], t); float low, high; q.c[0] *= side;
            const float at = x->from + (x->to - x->from) * t; mimic_rims(x, at, &low, &high);
            PAIR(q, add(x->mid, mul(mimic_way(x, at, i % 5 ? (u ? low : high) : 0.5f * (low + high)), 1.04f * x->r)));
        }
        PAIR(v3(ball.c[0] * side, ball.c[1], ball.c[2]), x->mid);
    }
    // ---- the lips
    const V3 corner = along(s, b->line[0], 1.f), middle = mul(add(along(s, b->line[0], 0.f), along(s, b->line[1], 0.f)), 0.5f); float reach; V3 lips = mimic_none();
    for (int i = -4; i <= 4; i++) {
        const float t = fabsf((float)i) / 4.f, side = i < 0 ? -1.f : 1.f, w = 0.5f * (k->from + k->to) + 0.5f * (k->to - k->from) * (float)i / 4.f; V3 q = mul(add(along(s, b->line[0], t), along(s, b->line[1], t)), 0.5f);
        const float z = mimic_line(k, w, &reach); const V3 p = v3(k->axis.c[0] + reach * sinf(w), k->axis.c[1] - reach * cosf(w), z);
        q.c[0] *= side; if (!i) lips = p;
        PAIR(q, p);
    }
    // ---- what stands out
    float back = 0.f; (void)mimic_line(k, k->to, &back);
    const Face there = {.skin = &usual, .eye = ball.c[0], .wide = corner.c[0], .corner = corner.c[1], .high = ball.c[2] - middle.c[2], .eyes = ball, .lips = middle, .half = true},
        here = {.skin = &h->skin, .mid = h->mid, .eye = 0.5f * fabsf(h->eye[0].mid.c[0] - h->eye[1].mid.c[0]), .wide = k->wide, .corner = k->axis.c[1] - back * cosf(k->to), .high = h->high, .eyes = h->middle, .lips = lips};
    const Marks u = marks_of(&there), p = marks_of(&here);
    for (int i = 0; i < MARKS; i++) if (u.has[i] && p.has[i]) PAIR(u.at[i], i == 3 && h->chin.c[1] != FAR_OFF ? h->chin : p.at[i]);
    #undef PAIR
    const bool ok = warp_of(m, a, c, &out->here) && warp_of(m, c, a, &out->there);
    if (ok) for (int i = 0; i < 2; i++) { MimicWarp *w = i ? &out->there : &out->here; w->at = COPY_OF(to, w->at); w->by = COPY_OF(to, w->by); }
    mem_close(m);
    return ok;
}
