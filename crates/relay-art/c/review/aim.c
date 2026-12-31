// See aim.h.
#include "review/aim.h"

float aim_wrap(float d) { float r = fmodf(d + 180.f, 360.f); return (r < 0.f ? r + 360.f : r) - 180.f; }
static bool sound(V3 p) { return isfinite(p.c[0]) && isfinite(p.c[1]) && isfinite(p.c[2]); }

// ---- the model made light
typedef struct { int32_t k[3]; uint32_t at; } AimCell;       // at: UINT32_MAX for an empty one
LIST(AimCell, Cells);
static uint32_t cell_of(float x) { return (uint32_t)(int32_t)(x != x ? 0. : (double)x >= 2147483647. ? 2147483647. : (double)x <= -2147483648. ? -2147483648. : (double)x); }
/// Where a key is in the table, or the empty place it goes to. The table is never full.
static AimCell *look(Cells *t, const int32_t k[3]) {
    uint64_t h = ((uint64_t)(uint32_t)k[0] * 0x9e3779b97f4a7c15u ^ (uint64_t)(uint32_t)k[1] * 0xc2b2ae3d27d4eb4fu ^ (uint64_t)(uint32_t)k[2] * 0x165667b19e3779f9u);
    h ^= h >> 29;
    for (size_t i = h & (t->n - 1);; i = (i + 1) & (t->n - 1)) { AimCell *c = &t->p[i]; if (c->at == UINT32_MAX || !memcmp(c->k, k, sizeof c->k)) return c; }
}
static Cells table(Mem *m, size_t n) {
    Cells t = {0};
    size_t many = 16;
    while (many < n * 2) many *= 2;
    SIZED(m, t, many);
    FILL(t, ((AimCell){{0, 0, 0}, UINT32_MAX}));
    return t;
}
AimShape aim_shape(Mem *m, const BodyOf *b, const Mesh *s) {
    static const char *const ARMS[] = {"upperarm", "forearm", "hand"};
    AimShape o = {.reach = 1.f};
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < s->at.n; i++) if (sound(s->at.p[i])) { lo = lower(lo, s->at.p[i]); hi = upper(hi, s->at.p[i]); }
    if (!(lo.c[0] > hi.c[0])) { o.mid = mul(add(lo, hi), 0.5f); o.reach = mostf(len(sub(hi, lo)) / 2.f, 1e-6f); }
    // Points nearer than half a hundredth of it are one.
    float cell = o.reach * 0.012f;
    Mem own = {0};
    Flags arm = {0};
    SIZED(&own, arm, b->regions.n);
    for (size_t i = 0; i < arm.n; i++) { arm.p[i] = 0; for (int k = 0; k < 3; k++) arm.p[i] |= b->figure && !strncmp(b->regions.p[i], ARMS[k], strlen(ARMS[k])); }
    Cells seen = table(&own, s->at.n), used = table(&own, s->corners.n / 3);
    Ids of = {0};
    SIZED(&own, of, s->at.n);
    for (size_t i = 0; i < s->at.n; i++) {
        V3 q = sub(s->at.p[i], o.mid);
        int32_t k[3];
        for (int c = 0; c < 3; c++) k[c] = (int32_t)cell_of(roundf(q.c[c] / cell));
        AimCell *c = look(&seen, k);
        if (c->at == UINT32_MAX) { copy(c->k, k, sizeof k); c->at = (uint32_t)o.at.n; PUSH(m, o.at, s->at.p[i]); }
        of.p[i] = c->at;
    }
    for (size_t t = 0; t + 2 < s->corners.n; t += 3) {
        Tri x;
        int32_t k[3];
        for (size_t c = 0; c < 3; c++) { x.v[c] = AT(of, s->corners.p[t + c]); k[c] = (int32_t)x.v[c]; }
        if (x.v[0] == x.v[1] || x.v[1] == x.v[2] || x.v[0] == x.v[2] || !sound(o.at.p[x.v[0]]) || !sound(o.at.p[x.v[1]]) || !sound(o.at.p[x.v[2]])) continue;
        // Of those with the same corners the first.
        for (int a = 0; a < 2; a++) for (int c = 0; c < 2 - a; c++) if (k[c] > k[c + 1]) { int32_t q = k[c]; k[c] = k[c + 1]; k[c + 1] = q; }
        AimCell *c = look(&used, k);
        if (c->at != UINT32_MAX) continue;
        copy(c->k, k, sizeof k);
        c->at = 0;
        PUSH(m, o.tris, x);
        PUSH(m, o.loose, t / 3 < b->region.n && AT(arm, b->region.p[t / 3]));
    }
    mem_close(&own);
    return o;
}
Eye aim_eye(const AimCam *a, const AimShape *s, float wide) {
    View v = eye_view();
    V3 w[3];
    v.turn = a->turn;
    v.tilt = a->tilt;
    v.roll = a->roll;
    eye_ways(&v, v3(0.f, 0.f, 0.f), w);
    float off = s->reach / mostf(a->deep, 1e-3f), half = 0.5f / (a->size * off);
    // `size` pixels a metre at the middle, `off` metres away, the picture one high.
    return (Eye){.at = add(s->mid, add(mul(w[2], off), add(mul(w[0], a->at[0]), mul(w[1], a->at[1])))), .right = w[0], .up = w[1], .back = w[2], .half = {half * wide, half}, .focus = off};
}
float aim_lens(const AimCam *a, const AimShape *s, float wide) {
    float half = 0.5f / (a->size * s->reach / mostf(a->deep, 1e-3f));
    return 18.f / (half * mostf(wide, 1.f));
}

/// What one that tries cameras needs again and again.
typedef struct { Mem m; V2s pts; Flags out; } AimRoom;
/// The silhouette of a shape, on a small picture. Pixels are 1 where it is, 2 where only its arms are.
static void shadow(const AimShape *s, const Eye *e, size_t w, size_t h, AimRoom *r) {
    SIZED(&r->m, r->pts, s->at.n);
    const Eye eye = *e;
    const V3 *restrict at = s->at.p;
    V2 *restrict to = r->pts.p;
    for (size_t i = 0; i < r->pts.n; i++) {
        float c[2];
        const V3 p = at[i];
        eye_saw(&eye, p, c);
        // A place behind the camera is on no picture.
        const bool behind = dot(sub(p, eye.at), eye.back) >= -1e-6f;
        to[i].c[0] = behind ? NAN : c[0] * (float)w - 0.5f;
        to[i].c[1] = behind ? NAN : c[1] * (float)h - 0.5f;
    }
    SIZED(&r->m, r->out, w * h);
    FILL(r->out, 0);
    float mw = (float)w - 1.f, mh = (float)h - 1.f;
    for (size_t t = 0; t < s->tris.n; t++) {
        V2 p[3];
        for (int k = 0; k < 3; k++) p[k] = r->pts.p[s->tris.p[t].v[k]];
        float y0 = leastf(leastf(p[0].c[1], p[1].c[1]), p[2].c[1]), y1 = mostf(mostf(p[0].c[1], p[1].c[1]), p[2].c[1]);
        float x0 = leastf(leastf(p[0].c[0], p[1].c[0]), p[2].c[0]), x1 = mostf(mostf(p[0].c[0], p[1].c[0]), p[2].c[0]);
        if (!(y1 >= 0.f && y0 <= mh && x1 >= 0.f && x0 <= mw) || isnan(y0 + y1 + x0 + x1)) continue;
        const float tx = leastf(floorf(x1 + 0.25f), mw), ty = leastf(floorf(y1 + 0.25f), mh);
        if (tx < 0.f || ty < 0.f) continue;
        const size_t fx = (size_t)(int32_t)mostf(ceilf(x0 - 0.25f), 0.f), fy = (size_t)(int32_t)mostf(ceilf(y0 - 0.25f), 0.f), ex = (size_t)(int32_t)tx, ey = (size_t)(int32_t)ty;
        if (ex < fx || ey < fy) continue;
        // Most of a fine model lies where it is dark already.
        bool dark = ex - fx < 4 && ey - fy < 4;
        for (size_t y = fy; dark && y <= ey; y++) for (size_t x = fx; x <= ex; x++) dark &= r->out.p[y * w + x] == 1;
        if (dark) continue;
        // A hair wide, so that thin things do not fall between the pixels.
        float area = (p[1].c[0] - p[0].c[0]) * (p[2].c[1] - p[0].c[1]) - (p[1].c[1] - p[0].c[1]) * (p[2].c[0] - p[0].c[0]), sg = area < 0.f ? -1.f : 1.f, dx[3], dy[3], k[3];
        for (int j = 0; j < 3; j++) {
            V2 a = p[j], b = p[(j + 1) % 3];
            dx[j] = (b.c[0] - a.c[0]) * sg;
            dy[j] = (b.c[1] - a.c[1]) * sg;
            k[j] = -(dx[j] * -a.c[1] - dy[j] * -a.c[0]) - 0.25f * (fabsf(dx[j]) + fabsf(dy[j]));
        }
        for (size_t y = fy; y <= ey; y++) {
            uint8_t *row = SPAN(r->out, y * w, w);
            float py = (float)y;
            for (size_t x = fx; x <= ex; x++) {
                float px = (float)(int32_t)x;
                if (dx[0] * py - dy[0] * px >= k[0] && dx[1] * py - dy[1] * px >= k[1] && dx[2] * py - dy[2] * px >= k[2]) row[x] = !s->loose.p[t] ? 1 : row[x] ? row[x] : 2;
            }
        }
    }
}

/// The reference on a small picture: where its subject is, and how far everything else is from it, in shares of the picture's height.
typedef struct { size_t w, h; Flags mask; Floats off, deep; } Goal;
static Rgbas as_picture(Mem *m, const Flags *mask) {
    Rgbas px = {0};
    SIZED(m, px, mask->n);
    for (size_t i = 0; i < px.n; i++) px.p[i] = mask->p[i] ? (Rgba){{255, 255, 255, 255}} : (Rgba){{0, 0, 0, 255}};
    return px;
}
static size_t across(const CutOf *c, size_t h) { size_t w = place((double)roundf((float)c->w * (float)h / (float)c->h)); return w < 4 ? 4 : w; }
static Goal goal_of(Mem *m, const CutOf *c, size_t high, unsigned threads) {
    Goal g = {.h = high < c->h ? high : c->h};
    if (g.h < 8) g.h = 8;
    g.w = across(c, g.h);
    Rgbas px = as_picture(m, &c->mask), small = snap_shrink(m, c->w, c->h, px.p, (size_t[2]){g.w, g.h}, threads);
    Flags not = {0};
    Ids at;
    SIZED(m, g.mask, small.n);
    SIZED(m, not, small.n);
    for (size_t i = 0; i < small.n; i++) { g.mask.p[i] = small.p[i].c[0] >= 128; not.p[i] = !g.mask.p[i]; }
    subject_far(m, &AT(g.mask, 0), g.w, g.h, threads, &g.off, &at);
    subject_far(m, &AT(not, 0), g.w, g.h, threads, &g.deep, &at);
    float h = (float)g.h;
    for (size_t i = 0; i < g.off.n; i++) g.off.p[i] = leastf(g.off.p[i], h) / h;
    for (size_t i = 0; i < g.deep.n; i++) g.deep.p[i] = leastf(g.deep.p[i], h) / h;
    return g;
}
/// How badly a silhouette fits: the share not in both, and how far off what is wrong is. Arms that are held otherwise count little, unless
/// `strict`.
static float miss(const Goal *g, const Flags *s, bool strict) {
    float light = strict ? 1.f : 0.2f, both = 0.f, any = 0.f, away = 0.f, n = 0.f;
    for (size_t i = 0; i < s->n; i++) {
        float w = s->p[i] == 2 ? light : 1.f;
        bool mine = s->p[i], theirs = g->mask.p[i];
        if (mine && theirs) { both += 1.f; any += 1.f; }
        else if (mine) { any += w; n += w; away += w * leastf(g->off.p[i], 0.2f); }
        else if (theirs) { any += 1.f; n += 1.f; away += leastf(g->deep.p[i], 0.2f); }
    }
    return both == 0.f ? 2.f : 1.f - both / any + 3.f * away / mostf(n, 1.f);
}

typedef struct { const AimShape *shape; const AimPins *pins; AimHint hint; bool strict; } Try;
static float held(const AimPins *p) { float s = -0.f; for (size_t i = 0; i < p->n; i++) s += p->p[i].holds; return s; }
static float cost(const Try *t, const Goal *g, const AimCam *a, AimRoom *r) {
    if (a->size <= 0.f || !isfinite(a->size)) return 9.f;
    float wide = (float)g->w / (float)g->h;
    Eye e = aim_eye(a, t->shape, wide);
    shadow(t->shape, &e, g->w, g->h, r);
    float c = miss(g, &r->out, t->strict);
    // A head held straight and a common lens, all else equal.
    c += 0.0006f * fabsf(a->roll) + 0.012f * fabsf(logf(mostf(a->deep, 1e-3f) / 0.18f));
    // From far above or below only when it says so plainly.
    if (!t->hint.tilt.is) c += 0.003f * mostf(fabsf(a->tilt) - 20.f, 0.f);
    if (t->hint.turn.is) c += 0.01f * mostf(fabsf(aim_wrap(a->turn - t->hint.turn.x)) - 3.f, 0.f);
    if (t->hint.tilt.is) c += 0.01f * mostf(fabsf(a->tilt - t->hint.tilt.x) - 3.f, 0.f);
    if (t->pins->n) {
        // Where a pose differs a pin is far off however the camera stands: one counts only so much.
        float off = -0.f;
        for (size_t i = 0; i < t->pins->n; i++) {
            const AimPin *p = &t->pins->p[i];
            float q[2];
            eye_see(&e, p->at, q);
            float x = q[0] * wide - p->seen[0], y = q[1] - p->seen[1];
            off += leastf(sqrtf(x * x + y * y), 0.12f) * p->holds;
        }
        c += off / mostf(held(t->pins), 1e-3f) * 6.f;
    }
    return c;
}
typedef struct { float x[7], c; } Spot;
typedef AimFound Found;
typedef AimFounds Founds;
static AimCam put(const Try *t, const AimCam *from, const float x[7]) {
    float r = t->shape->reach;
    return (AimCam){x[0] * 40.f, withinf(x[1] * 40.f, -89.f, 89.f), withinf(x[2] * 40.f, -25.f, 25.f), t->hint.lens.is ? from->deep : withinf(x[3], 0.02f, 0.7f), expf(x[4]), {x[5] * r, x[6] * r}};
}
static float run(const Try *t, const Goal *g, const AimCam *from, Spot *s, AimRoom *r) { AimCam a = put(t, from, s->x); return s->c = cost(t, g, &a, r); }
static void in_order(Spot s[8]) { for (int i = 1; i < 8; i++) { Spot x = s[i]; int j = i; for (; j && rank(s[j - 1].c) > rank(x.c); j--) s[j] = s[j - 1]; s[j] = x; } }
static Spot toward(const float mid[7], const Spot *w, float t) { Spot o = {{0.f}, 0.f}; for (int k = 0; k < 7; k++) o.x[k] = mid[k] + (mid[k] - w->x[k]) * t; return o; }
/// Downhill from a camera: a simplex over its seven numbers (Nelder and Mead).
static Found refine(const Try *t, const Goal *g, AimCam from, int steps, float wide, AimRoom *r) {
    float reach = t->shape->reach;
    const float by[7] = {0.22f * wide, 0.2f * wide, 0.06f * wide, 0.08f * wide, 0.06f * wide, 0.05f * wide, 0.05f * wide};
    const Spot start = {{from.turn / 40.f, from.tilt / 40.f, from.roll / 40.f, from.deep, logf(from.size), from.at[0] / reach, from.at[1] / reach}, 0.f};
    Spot s[8];
    for (int i = 0; i < 8; i++) { s[i] = start; if (i) s[i].x[i - 1] += by[i - 1]; run(t, g, &from, &s[i], r); }
    for (int n = 0; n < steps; n++) {
        in_order(s);
        if (s[7].c - s[0].c < 2e-4f) break;
        float mid[7];
        for (int k = 0; k < 7; k++) { mid[k] = -0.f; for (int i = 0; i < 7; i++) mid[k] += s[i].x[k]; mid[k] /= 7.f; }
        const Spot worst = s[7];
        Spot a = toward(mid, &worst, 1.f);
        run(t, g, &from, &a, r);
        if (a.c < s[0].c) {
            Spot e = toward(mid, &worst, 2.f);
            run(t, g, &from, &e, r);
            s[7] = e.c < a.c ? e : a;
        } else if (a.c < s[6].c) s[7] = a;
        else {
            Spot c = toward(mid, &worst, a.c < s[7].c ? 0.5f : -0.5f);
            run(t, g, &from, &c, r);
            if (c.c < leastf(s[7].c, a.c)) s[7] = c;
            else for (int i = 1; i < 8; i++) { for (int k = 0; k < 7; k++) s[i].x[k] = s[0].x[k] + (s[i].x[k] - s[0].x[k]) * 0.5f; run(t, g, &from, &s[i], r); }
        }
    }
    in_order(s);
    return (Found){s[0].c, put(t, &from, s[0].x)};
}
/// Those that are alike stay in the order they came in. By cost, and, if asked, then by where it looks from.
static void sorted(Mem *m, Founds *f, bool ways) {
    Founds spare = {0};
    if (!f->n) return;
    SIZED(m, spare, f->n);
    for (size_t w = 1; w < f->n; w *= 2) {
        for (size_t a = 0; a < f->n; a += 2 * w) {
            size_t mid = a + w < f->n ? a + w : f->n, end = a + 2 * w < f->n ? a + 2 * w : f->n, i = a, j = mid;
            for (size_t k = a; k < end; k++) {
                bool second = i == mid;
                if (!second && j < end) {
                    const Found *x = &f->p[j], *y = &f->p[i];
                    second = rank(x->c) != rank(y->c) ? rank(x->c) < rank(y->c) : ways && (rank(x->a.turn) != rank(y->a.turn) ? rank(x->a.turn) < rank(y->a.turn) : rank(x->a.tilt) < rank(y->a.tilt));
                }
                spare.p[k] = second ? f->p[j++] : f->p[i++];
            }
        }
        Founds t = *f;
        *f = spare;
        spare = t;
    }
}

// ---- the first look: every way there is, moved and sized to the reference's box
enum { WAYS_ = 10 };                                        // cameras one way may give
typedef struct { const Try *t; const Goal *g; const CutOf *cut; float bounds[4], goal[2], wide; bool cropped; const AimCam *from; Found (*out)[WAYS_]; size_t *n; } First;
static void placed(const First *f, AimCam *a, float k, int hold) {     // hold: 0 by its middle, 1 its top, 2 its bottom
    const AimShape *s = f->t->shape;
    for (int i = 0; i < 2; i++) {
        Eye e = aim_eye(a, s, f->wide);
        float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
        for (size_t p = 0; p < s->at.n; p++) { float q[2]; eye_saw(&e, s->at.p[p], q); for (int c = 0; c < 2; c++) { lo[c] = leastf(lo[c], q[c]); hi[c] = mostf(hi[c], q[c]); } }
        float is[2] = {(hi[0] - lo[0]) * f->wide, hi[1] - lo[1]};
        if (!(is[0] > 0.f && is[1] > 0.f)) return;
        // By height and width both, whichever way arms are held.
        float by = sqrtf(powf(f->goal[1] / is[1], 1.6f) * powf(f->goal[0] / is[0], 0.4f)) * k;
        float cx = (f->bounds[0] + f->bounds[2]) / 2.f - f->wide / 2.f;
        float cy = (!hold ? (f->bounds[1] + f->bounds[3]) / 2.f : hold == 1 ? f->bounds[1] + is[1] * by / 2.f : f->bounds[3] - is[1] * by / 2.f) - 0.5f;
        float mx = ((lo[0] + hi[0]) / 2.f - 0.5f) * f->wide, my = (lo[1] + hi[1]) / 2.f - 0.5f, size = a->size * by;
        a->at[0] = a->at[0] + mx / a->size - cx / size;
        a->at[1] = a->at[1] - my / a->size + cy / size;
        a->size = size;
    }
}
/// Laid on the places the agent named, where there are enough of them: right at once, however much of the subject the picture shows and
/// whatever else it wears.
static bool laid(const First *f, AimCam *a) {
    const AimPins *pins = f->t->pins;
    if (!(held(pins) >= 2.5f)) return false;
    for (int i = 0; i < 2; i++) {
        Eye e = aim_eye(a, f->t->shape, f->wide);
        float all = held(pins), q[2] = {0.f, 0.f}, t[2] = {0.f, 0.f}, up = 0.f, down = 0.f;
        for (int turn = 0; turn < 2; turn++) for (size_t p = 0; p < pins->n; p++) {
            const AimPin *x = &pins->p[p];
            float on[2];
            eye_see(&e, x->at, on);
            on[0] *= f->wide;
            if (!turn) { for (int c = 0; c < 2; c++) { q[c] = q[c] + on[c] * x->holds / all; t[c] = t[c] + x->seen[c] * x->holds / all; } continue; }
            float d[2] = {on[0] - q[0], on[1] - q[1]}, s[2] = {x->seen[0] - t[0], x->seen[1] - t[1]};
            up += x->holds * (d[0] * s[0] + d[1] * s[1]);
            down += x->holds * (d[0] * d[0] + d[1] * d[1]);
        }
        if (!(up > 0.f && down > 0.f)) return false;
        float size = a->size * up / down;
        a->at[0] = a->at[0] + (q[0] - f->wide / 2.f) / a->size - (t[0] - f->wide / 2.f) / size;
        a->at[1] = a->at[1] - (q[1] - 0.5f) / a->size + (t[1] - 0.5f) / size;
        a->size = size;
    }
    return true;
}
static void first_some(void *of, size_t from, size_t to) {
    static const float LARGER[4] = {1.4f, 1.9f, 2.7f, 4.f};
    const First *f = of;
    AimRoom r = {0};
    for (size_t i = from; i < to; i++) {
        AimCam a = f->from[i], b = a;
        const bool *runs = f->cut->runs;
        size_t n = 0;
#define TRIED(x) do { if (n < WAYS_) { f->out[i][n] = (Found){cost(f->t, f->g, &(x), &r), x}; n++; } } while (0)
        bool is = laid(f, &b);
        placed(f, &a, 1.f, 0);
        TRIED(a);
        if (is) TRIED(b);
        if (f->cropped) for (int k = 0; k < 4; k++) for (int top = 1; top >= 0; top--) {
            if ((top && runs[1]) || (!top && runs[3] && !runs[1])) continue;
            AimCam c = a;
            placed(f, &c, sqrtf(LARGER[k]), top ? 1 : 2);
            TRIED(c);
        }
#undef TRIED
        f->n[i] = n;
    }
    mem_close(&r.m);
}

AimPlate aim_plate(Mem *m, const CutOf *cut, const Rgbas *px, unsigned threads) {
    AimPlate p = {.size = {across(cut, 112), 112}};
    Mem own;
    mem_open(&own);
    const Rgbas all = as_picture(&own, &cut->mask), mask = snap_shrink(&own, cut->w, cut->h, &AT(all, 0), p.size, threads), small = snap_shrink(&own, cut->w, cut->h, &AT(*px, 0), p.size, threads);
    SIZED(m, p.on, mask.n);
    SIZED(m, p.lab, mask.n);
    for (size_t i = 0; i < mask.n; i++) { p.on.p[i] = mask.p[i].c[0] >= 128; }
    subject_labs(&AT(small, 0), mask.n, threads, p.lab.p);
    mem_close(&own);
    return p;
}
/// How alike the insides are: light and colour as laid out over both, each made even first.
float aim_inner(const BodyOf *b, const Mesh *s, const AimShape *shape, const AimCam *a, const AimPlate *plate, unsigned threads) {
    Mem own = {0};
    const size_t *size = plate->size, w = size[0], h = size[1];
    SeeCam cam = {aim_eye(a, shape, (float)w / (float)h), {0.f, 0.f}};
    SeePhoto mine = see_lit(&own, b, s, &cam, size, (SeeLight){SEE_LIGHT.turn, SEE_LIGHT.tilt, 0.6f, false, false}, &plate->on, threads, NULL);
    Ids on = {0};
    Flags set = {0};
    V3s of[2] = {{0}, {0}};
    SIZED(&own, set, w * h);
    for (size_t i = 0; i < w * h; i++) { set.p[i] = AT(plate->on, i) && mine.px.p[i].c[3] >= 128; if (set.p[i]) PUSH(&own, on, (uint32_t)i); }
    if (on.n < 20) { mem_close(&own); return 0.f; }
    // Softened a little: a painting's detail is never where the model's is.
    for (int k = 0; k < 2; k++) {
        V3s lab = {0};
        SIZED(&own, lab, w * h);
        if (k) copy(lab.p, plate->lab.p, lab.n * sizeof *lab.p); else subject_labs(mine.px.p, lab.n, threads, lab.p);
        SIZED(&own, of[k], on.n);
        for (size_t i = 0; i < on.n; i++) {
            int64_t x = (int64_t)(on.p[i] % w), y = (int64_t)(on.p[i] / w);
            V3 s = {{0.f}};
            float n = 0.f;
            for (int64_t v = y - 2; v <= y + 2; v++) for (int64_t u = x - 2; u <= x + 2; u++) {
                if (u < 0 || v < 0 || u >= (int64_t)w || v >= (int64_t)h || !set.p[(size_t)v * w + (size_t)u]) continue;
                s = add(s, lab.p[(size_t)v * w + (size_t)u]);
                n += 1.f;
            }
            for (int c = 0; c < 3; c++) s.c[c] /= n;
            of[k].p[i] = s;
        }
    }
    float sum = 0.f, all = 0.f, n = (float)on.n;
    for (int k = 0; k < 3; k++) {
        float mean[2], dev[2], c = -0.f;
        for (int j = 0; j < 2; j++) {
            mean[j] = dev[j] = -0.f;
            for (size_t i = 0; i < on.n; i++) mean[j] += of[j].p[i].c[k];
            mean[j] /= n;
            for (size_t i = 0; i < on.n; i++) { float d = of[j].p[i].c[k] - mean[j]; dev[j] += d * d; }
            dev[j] = sqrtf(dev[j] / n);
        }
        float weight = (k ? 1.2f : 1.f) * mostf(sqrtf(dev[0] * dev[1]), 1e-4f);
        for (size_t i = 0; i < on.n; i++) c += (of[0].p[i].c[k] - mean[0]) * (of[1].p[i].c[k] - mean[1]);
        c = c / n / mostf(dev[0] * dev[1], 1e-6f);
        sum += withinf(c, -1.f, 1.f) * weight;
        all += weight;
    }
    mem_close(&own);
    return mostf(sum / mostf(all, 1e-6f), 0.f);
}

/// Several cameras looked at closer, each by itself.
typedef struct { const Try *t; const Goal *g; int steps; float wide; const Founds *from; Found *out; float *inner; const BodyOf *b; const Mesh *s; const AimPlate *plate; } Closer;
static void closer_some(void *of, size_t from, size_t to) {
    const Closer *c = of;
    AimRoom r = {0};
    for (size_t i = from; i < to; i++) {
        c->out[i] = refine(c->t, c->g, c->from->p[i].a, c->steps, c->wide, &r);
        if (c->inner) c->inner[i] = aim_inner(c->b, c->s, c->t->shape, &c->out[i].a, c->plate, 1);
    }
    mem_close(&r.m);
}
static float shared(const AimShape *s, const Goal *g, const AimCam *a, AimRoom *r) {
    Eye e = aim_eye(a, s, (float)g->w / (float)g->h);
    size_t both = 0, any = 0;
    shadow(s, &e, g->w, g->h, r);
    for (size_t i = 0; i < r->out.n; i++) { both += r->out.p[i] && g->mask.p[i]; any += r->out.p[i] || g->mask.p[i]; }
    return (float)both / (float)(any ? any : 1);
}
/// Whether it has the same outline from every side.
static bool round_(const AimShape *s, const Goal *g, const AimCam *a, AimRoom *r) {
    static const float BY[3] = {37.f, 90.f, 151.f};
    float wide = (float)g->w / (float)g->h;
    Eye e = aim_eye(a, s, wide);
    Flags own = {0};
    shadow(s, &e, g->w, g->h, r);
    SIZED(&r->m, own, r->out.n);
    copy(own.p, r->out.p, own.n);
    for (int k = 0; k < 3; k++) {
        AimCam b = *a;
        size_t i = 0, u = 0;
        b.turn = a->turn + BY[k];
        e = aim_eye(&b, s, wide);
        shadow(s, &e, g->w, g->h, r);
        for (size_t p = 0; p < own.n; p++) { i += own.p[p] && r->out.p[p]; u += own.p[p] || r->out.p[p]; }
        if (!((float)i > 0.985f * (float)u)) return false;
    }
    return true;
}
/// The first look: every way there is, on a small picture; the best of each direction, the best first, so that the few looked at closer are not all one.
static Founds first_look(Mem *m, const Try *t, const Goal *g, const CutOf *cut, unsigned threads) {
    static const float TILTS[5] = {-18.f, 0.f, 14.f, 32.f, 58.f}, STEPS3[3] = {-8.f, 0.f, 8.f};
    const AimHint hint = t->hint;
    size_t box[4], jobs = 0;
    const bool *runs = cut->runs;
    subject_bounds(cut, box);
    First f = {.t = t, .g = g, .cut = cut, .wide = (float)g->w / (float)g->h};
    for (int k = 0; k < 4; k++) f.bounds[k] = (float)box[k] / (float)cut->h;
    f.goal[0] = f.bounds[2] - f.bounds[0];
    f.goal[1] = f.bounds[3] - f.bounds[1];
    // Seen whole, or cut off by the picture: then larger than it shows, by its top or its bottom.
    f.cropped = runs[1] || runs[3] || (runs[0] && runs[2]);
    // How far off, by the lens and how large the subject is in the picture: put right below.
    float deeps[2] = {0.08f, 0.3f};
    if (hint.lens.is) deeps[0] = withinf(mostf(f.goal[1], f.goal[0]) * 18.f * 1.1f / hint.lens.x / mostf(f.wide, 1.f), 0.02f, 0.7f);
    AimCam from[24 * 5 * 2];
    for (int i = 0; i < (hint.turn.is ? 3 : 24); i++) for (int j = 0; j < (hint.tilt.is ? 3 : 5); j++) for (int k = 0; k < (hint.lens.is ? 1 : 2); k++)
        from[jobs++] = (AimCam){hint.turn.is ? hint.turn.x + STEPS3[i] : (float)i * 15.f, hint.tilt.is ? hint.tilt.x + (float)(j - 1) * 5.f : TILTS[j], 0.f, deeps[k], 0.2f / t->shape->reach, {0.f, 0.f}};
    Founds all = {0}, few = {0};
    size_t many[24 * 5 * 2] = {0};
    SIZED(m, all, jobs * WAYS_);
    f.from = from;
    f.out = (Found (*)[WAYS_])(void *)all.p;
    f.n = many;
    share(jobs, 1, threads, first_some, &f);
    Founds ways = {0};
    for (size_t i = 0; i < jobs; i++) for (size_t k = 0; k < many[i]; k++) PUSH(m, ways, f.out[i][k]);
    sorted(m, &ways, true);
    for (size_t i = 0; i < ways.n && few.n < 14; i++) {
        const AimCam *a = &ways.p[i].a;
        size_t k = 0;
        while (k < few.n && (fabsf(aim_wrap(few.p[k].a.turn - a->turn)) > 20.f || fabsf(few.p[k].a.tilt - a->tilt) > 15.f || fabsf(logf(few.p[k].a.size / a->size)) > 0.25f)) k++;
        if (k == few.n) PUSH(m, few, ways.p[i]);
    }
    return few;
}
AimFounds aim_ways(Mem *m, const AimShape *shape, const CutOf *cut, const AimPins *pins, AimHint hint, unsigned threads) {
    const Try t = {shape, pins, hint, false};
    const Goal g = goal_of(m, cut, 72, threads);
    return first_look(m, &t, &g, cut, threads);
}
Aimed aim_find(Mem *m, const BodyOf *b, const Mesh *s, const AimShape *shape, const CutOf *cut, const Rgbas *px, const AimPins *pins, AimHint hint, const AimCam *before, unsigned threads) {
    static const float STEPS3[3] = {-8.f, 0.f, 8.f}, DEEPS[4] = {0.06f, 0.12f, 0.2f, 0.32f};
    Try t = {shape, pins, hint, false};
    Goal g = goal_of(m, cut, 72, threads);
    Founds few = first_look(m, &t, &g, cut, threads), near = {0}, kept = {0}, last = {0}, along = {0}, ends = {0};
    SIZED(m, near, few.n);
    share(few.n, 1, threads, closer_some, &(Closer){.t = &t, .g = &g, .steps = 110, .wide = 1.f, .from = &few, .out = near.p});
    sorted(m, &near, false);
    if (before) PUSH(m, kept, ((Found){0.f, *before}));
    for (size_t i = 0, first = kept.n; i < near.n && kept.n - first < 6; i++) {
        size_t k = first;
        while (k < kept.n && (fabsf(aim_wrap(kept.p[k].a.turn - near.p[i].a.turn)) > 12.f || fabsf(kept.p[k].a.tilt - near.p[i].a.tilt) > 12.f)) k++;
        if (k == kept.n) PUSH(m, kept, near.p[i]);
    }
    Goal fine = goal_of(m, cut, 150, threads);
    const AimPlate plate = aim_plate(m, cut, px, threads);
    Floats in = {0};
    SIZED(m, last, kept.n);
    SIZED(m, in, kept.n);
    share(kept.n, 1, threads, closer_some, &(Closer){&t, &fine, 70, 0.35f, &kept, last.p, in.p, b, s, &plate});
    if (before) last.p[0].c -= 0.012f;
    // By how it fits and what is inside it.
    for (size_t i = 1; i < last.n; i++) {
        Found x = last.p[i];
        float y = in.p[i];
        size_t j = i;
        for (; j && rank(last.p[j - 1].c - 0.5f * in.p[j - 1]) > rank(x.c - 0.5f * y); j--) { last.p[j] = last.p[j - 1]; in.p[j] = in.p[j - 1]; }
        last.p[j] = x;
        in.p[j] = y;
    }
    Aimed out = {.inner = AT(in, 0)};
    AimCam a = AT(last, 0).a;
    for (size_t i = 1; i < last.n && !out.is; i++) if (fabsf(aim_wrap(last.p[i].a.turn - a.turn)) > 12.f || fabsf(last.p[i].a.tilt - a.tilt) > 12.f) {
        out.is = true;
        out.other = last.p[i].a;
        out.worse = last.p[i].c - 0.5f * in.p[i] - (last.p[0].c - 0.5f * in.p[0]);
    }
    // And once more, finer than a pixel of what is reported.
    Goal best = goal_of(m, cut, 260, threads);
    AimRoom r = {0};
    // Held as the reference is, its arms say where the camera is as well as the rest does.
    t.strict = shared(shape, &best, &a, &r) > 0.86f;
    // How steep it is looked at and from how near trade with each other while the outline hardly changes: one search ends anywhere along
    // that valley, as a grain of the picture has it. So from several places along it, and the best of them.
    for (int i = hint.lens.is ? 4 : 0; i < 5; i++) for (int k = 0; k < 3; k++) {
        AimCam x = a;
        x.deep = i < 4 ? DEEPS[i] : a.deep;
        x.tilt = withinf(a.tilt + STEPS3[k], -89.f, 89.f);
        PUSH(m, along, ((Found){0.f, x}));
    }
    SIZED(m, ends, along.n);
    share(along.n, 1, threads, closer_some, &(Closer){.t = &t, .g = &fine, .steps = 110, .wide = 0.35f, .from = &along, .out = ends.p});
    sorted(m, &ends, false);
    if (AT(ends, 0).c < cost(&t, &fine, &a, &r) - 0.002f) a = ends.p[0].a;
    a = refine(&t, &best, a, 90, 0.12f, &r).a;
    out.meets = shared(shape, &best, &a, &r);
    // Turned on a lathe it is the same from every side: then it is seen from the front.
    if (!hint.turn.is && !b->figure && round_(shape, &best, &a, &r)) {
        // The middle it is turned about need not be the one the camera is aimed by.
        AimCam to = a;
        to.turn = 0.f;
        if (shared(shape, &best, &to, &r) > out.meets - 0.01f) a = to;
        out.is = false;
    }
    mem_close(&r.m);
    a.turn = aim_wrap(a.turn);
    out.aim = a;
    return out;
}
