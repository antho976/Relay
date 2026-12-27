// A hand laid out straight, and the form of a glove on it. The C of `Laid` and `Form` of src/rig/glove.rs.
#include "glove/in.h"
#include <stdarg.h>
#include <stdio.h>

const char *glove_say(Mem *m, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    const int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) { va_end(b); return how; }
    size_t cap = 0;
    char *o = mem_grow(m, NULL, &cap, (size_t)n + 1, 1);
    vsnprintf(o, (size_t)n + 1, how, b);
    va_end(b);
    return o;
}

/// Fingers straight on from the palm and apart, so that nothing of one is near another.
static const Digits APART = {{{2.f, -8.f, 0.f, 0.f, 0.f}, {0.f, 11.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f, 0.f}, {0.f, 8.f, 0.f, 0.f, 0.f}, {0.f, 21.f, 0.f, 0.f, 0.f}}};
static const Digits TOGETHER = {{{0.f}}};

// ---- a finger
TubeNear glove_near(const Tube *t, V3 p) {
    TubeNear best = {FLT_MAX, 0.f, v3(0.f, 0.f, 0.f)};
    for (int i = 1; i < TUBE; i++) {
        const ToLine n = to_segment(p, t->at[i - 1], t->at[i]);
        const float d = n.far - (t->r[i - 1] + (t->r[i] - t->r[i - 1]) * n.along);
        if (d < best.d) best = (TubeNear){d, t->far[i - 1] + (t->far[i] - t->far[i - 1]) * n.along, lerp(t->at[i - 1], t->at[i], n.along)};
    }
    return best;
}
TubeSpot glove_place(const Tube *t, float s) {
    const size_t i = between(PARTED(TUBE, x, SPOT(t->far, x) < s), 1, TUBE - 1);
    const float u = withinf((s - SPOT(t->far, i - 1)) / mostf(SPOT(t->far, i) - SPOT(t->far, i - 1), 1e-9f), 0.f, 1.f);
    return (TubeSpot){lerp(SPOT(t->at, i - 1), SPOT(t->at, i), u), SPOT(t->r, i - 1) + (SPOT(t->r, i) - SPOT(t->r, i - 1)) * u, unit(sub(SPOT(t->at, i), SPOT(t->at, i - 1)))};
}
/// What was felt round a finger at one place: how far along that is, how thick it is there, its middle, and how thick where it is thickest.
typedef struct { float s, r, mid[2], most_; } Felt;
LIST(Felt, Felts);
static float felt_c(const Felt *f, int c) { return c == 0 ? f->r : f->mid[c - 1]; }
/// A straight line through what was felt: how much at 0, and how much more a metre on.
static V2 fit(Felts f, int c, float usual) {
    if (f.n < 2) return (V2){{f.n ? felt_c(&AT(f, 0), c) : usual, 0.f}};
    const float n = (float)f.n;
    float x = 0.f, y = 0.f, a = 0.f, b = 0.f;
    for (size_t i = 0; i < f.n; i++) { x = x + AT(f, i).s / n; y = y + felt_c(&AT(f, i), c) / n; }
    for (size_t i = 0; i < f.n; i++) { const float d = AT(f, i).s - x; a = a + d * (felt_c(&AT(f, i), c) - y); b = b + d * d; }
    const float m = b > 1e-12f ? a / b : 0.f;
    return (V2){{y - m * x, m}};
}
static int by_rank(const void *a, const void *b) { const int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return x < y ? -1 : x > y; }
typedef struct { Felts felt; float k, r0, r1; bool whole_; } Thick;
/// How thick a finger is a way along it: a straight taper, and a little of its own shape on it.
static float thick(const Thick *t, float s) {
    const float m = t->r0 + t->r1 * s;
    float a = 1e-3f, b = 1e-3f * m;
    for (size_t i = 0; i < t->felt.n; i++) { const Felt *q = &AT(t->felt, i); const float w = expf(-sq((q->s - s) / (0.011f * t->k))); a = a + w; b = b + w * (t->whole_ ? q->r : q->most_); }
    const float own = leastf(b / a, m * 1.25f);
    return t->whole_ ? m + (own - m) * 0.3f : mostf(m, own);
}
static Tube tube(const Laid *l, const Finger *finger, size_t d, Pose g, V3 wrist, bool whole_) {
    enum { MOST = 8 };
    const float k = l->k;
    const size_t n = finger->joints.n, first = d == 0 && n > 1;
    if (!n || n > MOST) give_up("a finger of so many bones");
    V3 b[MOST + 1];
    for (size_t i = 0; i < n; i++) { const size_t j = AT(finger->joints, i); SPOT(b, i) = xf_point(&AT(l->by, j), AT(g, j).t); }
    SPOT(b, n) = xf_point(&AT(l->by, AT(finger->joints, n - 1)), add(AT(finger->at, n), wrist));
    const V3 along = unit(sub(SPOT(b, n), SPOT(b, first)));
    const Xf *x0 = &AT(l->by, AT(finger->joints, 0));
    const V3 flex = sub(xf_point(x0, add(wrist, finger->flex)), xf_point(x0, wrist));
    Tube t = {.is = true, .back = mul(unit(cross(flex, along)), -1.f)};
    // Out of its back whichever way its bones say it bends.
    if (d > 0 && t.back.c[2] < 0.f) t.back = mul(t.back, -1.f);
    t.side = unit(cross(along, t.back));
    if (d > 0 && t.side.c[0] < 0.f) t.side = mul(t.side, -1.f);
    float far[MOST + 1] = {0.f};
    for (size_t i = 1; i <= n; i++) SPOT(far, i) = SPOT(far, i - 1) + len(sub(SPOT(b, i), SPOT(b, i - 1)));
    t.long_ = SPOT(far, n);
    const float guess = withinf(finger->thick, 0.005f * k, 0.014f * k);
    // Felt at some places along it, but not where it grows out of the palm.
    static const float AT_ROOT[3] = {0.62f, 0.74f, 0.86f}, AT_END[3] = {0.12f, 0.30f, 0.48f}, ELSE[3] = {0.2f, 0.5f, 0.8f};
    Felt found[3 * MOST];
    Felts felt = {found, 0, 3 * MOST};
    for (size_t i = first; i < n; i++) {
        const V3 p = SPOT(b, i), q = SPOT(b, i + 1), u = unit(sub(q, p)), x = unit(sub(t.side, mul(u, dot(t.side, u)))), z = unit(sub(t.back, mul(u, dot(t.back, u))));
        const float *at = i == 0 ? AT_ROOT : i + 1 == n ? AT_END : ELSE;
        for (int e = 0; e < 3; e++) {
            const V3 c = lerp(p, q, at[e]);
            float hits[2][24], r[24];
            size_t many = 0;
            for (int a = 0; a < 24; a++) {
                const float w = (float)a / 24.f * TAU_, s = sinf(w), o = cosf(w);
                Hit h;
                if (!bvh_ray(&l->tree, c, add(mul(x, s), mul(z, o)), guess * 2.1f, &h)) continue;
                SPOT(hits[0], many) = s * h.t;
                SPOT(hits[1], many) = o * h.t;
                many++;
            }
            if (many < 13) continue;
            Felt f = {.s = SPOT(far, i) + (SPOT(far, i + 1) - SPOT(far, i)) * at[e]};
            for (int c2 = 0; c2 < 2; c2++) { memcpy(r, hits[c2], many * sizeof *r); qsort(r, many, sizeof *r, by_rank); f.mid[c2] = (r[0] + SPOT(r, many - 1)) / 2.f; }
            for (size_t j = 0; j < many; j++) SPOT(r, j) = hypotf(SPOT(hits[0], j) - f.mid[0], SPOT(hits[1], j) - f.mid[1]);
            qsort(r, many, sizeof *r, by_rank);
            f.r = SPOT(r, many / 2);
            f.most_ = SPOT(r, many * 9 / 10);
            SPOT(found, felt.n) = f;
            felt.n++;
        }
    }
    const V2 r = fit(felt, 0, guess), x = fit(felt, 1, 0.f), z = fit(felt, 2, 0.f);
    float mean = -0.f;
    for (size_t i = 0; i < felt.n; i++) mean += AT(felt, i).r;
    mean = felt.n ? mean / (float)felt.n : guess;
    const Thick w = {felt, k, felt.n ? withinf(r.c[0], mean * 0.8f, mean * 1.45f) : guess, withinf(r.c[1], -0.12f, 0.f), whole_};
    const float end = thick(&w, t.long_) * 0.93f, to = mostf(t.long_ - end, t.long_ * 0.5f);
    for (int i = 0; i < TUBE; i++) {
        const float s = to * (float)i / (float)(TUBE - 1);
        const size_t j = between(PARTED(n + 1, y, SPOT(far, y) <= s), 1, n);
        const V3 c = lerp(SPOT(b, j - 1), SPOT(b, j), (s - SPOT(far, j - 1)) / mostf(SPOT(far, j) - SPOT(far, j - 1), 1e-9f));
        const float m = mostf(s, felt.n ? AT(felt, 0).s : 0.f);
        t.at[i] = add(c, add(mul(t.side, withinf(x.c[0] + x.c[1] * m, -0.4f * guess, 0.4f * guess)), mul(t.back, withinf(z.c[0] + z.c[1] * m, -0.6f * guess, 0.6f * guess))));
        t.r[i] = i == TUBE - 1 ? end : thick(&w, s);
        t.far[i] = s;
    }
    return t;
}

// ---- the palm and the arm
typedef struct { const Laid *l; float from, most_, wide; FittedLimb own; } Arm;
static bool ray(const Laid *l, V2 c, float y, float a, float far, float *out) {
    Hit h;
    if (!bvh_ray(&l->tree, v3(c.c[0], y, c.c[1]), v3(sinf(a), 0.f, cosf(a)), far, &h)) return false;
    *out = h.t;
    return true;
}
static float across(const Laid *l, V2 c, float y, float a, float w) { float p, q; return ray(l, c, y, a, w, &p) && ray(l, c, y, a + TAU_ / 2.f, w, &q) ? (p - q) / 2.f : 0.f; }
static V2 mid_at(const Laid *l, float y, float a, float b) {
    const float t = withinf((y - a) / (b - a), 0.f, 1.f) * (float)(FITTED_ROWS - 1);
    const size_t i = least_of(place((double)floorf(t)), FITTED_ROWS - 2);
    const V2 p = SPOT(l->mid, i), q = SPOT(l->mid, i + 1);
    const float u = t - (float)i;
    return (V2){{p.c[0] + (q.c[0] - p.c[0]) * u, p.c[1] + (q.c[1] - p.c[1]) * u}};
}
V2 glove_middle(const Laid *l, float y) { return mid_at(l, y, l->limb.from, l->limb.to); }
static bool felt_arm(const void *of, float y, float a, float *out) {
    const Arm *w = of;
    const float k = w->l->k;
    // In the palm no further to a side than its knuckles are.
    const float side = w->wide + 0.05f * k * (1.f - ease(y / (0.35f * w->most_)));
    float r;
    if (!ray(w->l, mid_at(w->l, y, w->from, w->most_), y, a, 0.09f * k, &r)) r = 0.09f * k;
    *out = leastf(r, side / mostf(fabsf(sinf(a)), 1e-3f));
    return *out < 0.085f * k;
}
static bool felt_more(const void *of, float y, float a, float *out) {
    const Arm *w = of;
    float r;
    *out = felt_arm(of, y, a, &r) ? withinf(r - fitted_limb_at(&w->own, y, a), 0.f, 0.004f * w->l->k) : 0.f;
    return true;
}
bool glove_laid(Mem *m, const Figure *f, Pose g, const Hand *hand, const Figure *body, bool mitt, bool whole_, unsigned threads, Laid *out, const char **why) {
    const float k = hand->k;
    const size_t joint = hand->joint, parent = AT(f->joints, joint).parent, n = f->joints.n;
    const V3 wrist = hand->rest.t, rows[3] = {hand->thumb, hand->ahead, mul(hand->palm, -1.f)};
    Laid *l = out;
    *l = (Laid){.k = k};
    Mem own;
    mem_open(&own);
    const HandMoves moves = fingers_moves(hand, mitt ? &TOGETHER : &APART);
    const Flags slot = fingers_slots(&own, f, joint, hand->digits);
    // The arm in line with the hand.
    const V3 elbow = parent == NO_BONE ? sub(wrist, mul(hand->ahead, 0.25f * k)) : AT(g, parent).t;
    const Trs arm = {v3(0.f, 0.f, 0.f), quat_between(unit(sub(wrist, elbow)), hand->ahead), v3(1.f, 1.f, 1.f)}, back = trs_at(mul(wrist, -1.f)), here = TRS_HERE;
    for (size_t j = 0; j < n; j++) {
        const uint8_t s = AT(slot, j);
        const Trs t = trs_then(s == 0 ? &here : s == 255 ? &arm : &SPOT(moves.c, s), &back);
        const Xf x = trs_xf(&t);
        Xf o = {0};
        for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) { double sum = -0.; for (int i = 0; i < 3; i++) sum += (double)rows[r].c[i] * x.m[i][c]; o.m[r][c] = sum; }
        PUSH(m, l->by, o);
    }
    // ---- its skin, that of the arm below the elbow with it
    Flags mine = {0};
    for (size_t j = 0; j < n; j++) PUSH(&own, mine, AT(slot, j) != 255 || (parent != NO_BONE && (j == parent || (AT(f->joints, j).parent == parent && !rig_under(f, joint, j)))));
    Ids to = {0};
    SIZED(&own, to, body->mesh.at.n);
    FILL(to, UINT32_MAX);
    V3s at = {0};
    Tris tris = {0};
    for (size_t t = 0; t + 2 < body->mesh.corners.n; t += 3) {
        const uint32_t *v = SPAN(body->mesh.corners, t, 3);
        bool on = true;
        for (int c = 0; on && c < 3; c++) {
            const Hang *h = &AT(body->skin, v[c]);
            float s = -0.f;
            for (int i = 0; i < HANGS; i++) s += AT(mine, h->c[i].bone) ? h->c[i].by : 0.f;
            on = s > 0.55f;
        }
        if (!on) continue;
        Tri q;
        for (int c = 0; c < 3; c++) {
            if (AT(to, v[c]) == UINT32_MAX) {
                const Hang *h = &AT(body->skin, v[c]);
                const Xf x = rig_blend(l->by, h);
                AT(to, v[c]) = (uint32_t)at.n;
                PUSH(m, at, xf_point(&x, AT(body->mesh.at, v[c])));
                PUSH(m, l->skin.skin, *h);
            }
            q.v[c] = AT(to, v[c]);
        }
        PUSH(&own, tris, q);
    }
    if (tris.n < 40) { *why = glove_say(m, "no skin is on %s", AT(f->joints, joint).name); mem_close(&own); return false; }
    float low = 0.f;
    for (size_t i = 0; i < at.n; i++) low = leastf(low, AT(at, i).c[1]);
    l->up = -low;
    l->skin.mesh = mesh_of_tris(m, at, tris);
    l->tree = bvh_new(m, mesh_tri3s(&own, l->skin.mesh.at, l->skin.mesh.corners), threads);
    for (size_t t = 0; t < tris.n; t++) {
        float much[6] = {0.f};
        for (int c = 0; c < 3; c++) {
            const Hang *h = &AT(l->skin.skin, AT(tris, t).v[c]);
            for (int i = 0; i < HANGS; i++) if (h->c[i].by > 0.f) { const uint8_t s = AT(slot, h->c[i].bone); SPOT(much, s != 255 && s > 0 ? (size_t)(s - 1) / 3 : 5) += h->c[i].by; }
        }
        size_t best = 0;
        for (size_t d = 1; d < 6; d++) if (rank(much[d]) >= rank(SPOT(much, best))) best = d;
        PUSH(m, l->whose, best < 5 ? (uint8_t)best : 255);
    }
    mem_close(&own);
    // ---- the fingers
    for (size_t d = 0; d < 5; d++) if (hand->digits[d].is) l->tubes[d] = tube(l, &hand->digits[d], d, g, wrist, whole_);
    // ---- the palm and the arm
    float z = -0.f, most_ = 0.f, edge = 0.f;
    for (size_t d = 1; d < 5; d++) {
        const Tube *t = &l->tubes[d];
        if (!t->is) continue;
        const V2 p = {{t->at[0].c[0], t->at[0].c[1]}};
        size_t i = l->rows;
        for (; i && rank(SPOT(l->row, i - 1).c[0]) > rank(p.c[0]); i--) SPOT(l->row, i) = SPOT(l->row, i - 1);
        SPOT(l->row, i) = p;
        l->rows++;
        z += t->at[0].c[2];
        most_ = mostf(most_, p.c[1]);
        edge = mostf(edge, t->r[0]);
    }
    if (!l->rows) { *why = glove_say(m, "%s has no fingers: skeleton(fingers=True), or human()", AT(f->joints, joint).name); return false; }
    const float e0 = l->row[0].c[0], e1 = SPOT(l->row, l->rows - 1).c[0], from = -leastf(l->up, 0.21f * k);
    z = z / (float)l->rows;
    // The middle of what is round it, evened along.
    for (int i = 0; i < FITTED_ROWS; i++) {
        const float y = from + (most_ - from) * (float)i / (float)(FITTED_ROWS - 1), t = ease(y / most_);
        V2 c = {{(e0 + e1) / 2.f * t, z * t}};
        // To the side only as far as the palm is wide: the thumb is none of it.
        for (int times = 0; times < 2; times++) c = (V2){{c.c[0] + (y < 0.12f * most_ ? across(l, c, y, TAU_ / 4.f, 0.07f * k) : 0.f), c.c[1] + across(l, c, y, 0.f, 0.05f * k)}};
        l->mid[i] = c;
    }
    for (int times = 0; times < 5; times++) {
        V2 was[FITTED_ROWS];
        memcpy(was, l->mid, sizeof was);
        for (int i = 1; i < FITTED_ROWS - 1; i++) for (int c = 0; c < 2; c++) l->mid[i].c[c] = (was[i - 1].c[c] + 2.f * was[i].c[c] + was[i + 1].c[c]) / 4.f;
    }
    Arm w = {.l = l, .from = from, .most_ = most_, .wide = (e1 - e0) / 2.f + edge * 0.96f};
    l->limb = fitted_limb(m, from, most_, 0.022f * k, 5, (FittedFeel){&w, felt_arm}, threads);
    // Evened out it cuts into what stands out, as the bone at a wrist does: so much further out there.
    for (int times = 0; times < 2; times++) {
        w.own = l->limb;
        const FittedLimb more = fitted_limb(m, from, most_, 0.f, 2, (FittedFeel){&w, felt_more}, threads);
        Floats r = {0};
        for (size_t i = 0; i < more.r.n; i++) PUSH(m, r, AT(l->limb.r, i) + AT(more.r, i) * 1.3f);
        l->limb.r = r;
    }
    Xf x = {0};
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) x.m[r][c] = (double)rows[r].c[c];
    l->flip = xf_size(&x) < 0.;
    return true;
}
float glove_knuckle(const Laid *l, float x) {
    const size_t i = PARTED(l->rows, q, SPOT(l->row, q).c[0] < x);
    if (i == 0) return l->row[0].c[1];
    if (i == l->rows) return SPOT(l->row, i - 1).c[1];
    const V2 a = SPOT(l->row, i - 1), b = SPOT(l->row, i);
    return a.c[1] + (b.c[1] - a.c[1]) * (x - a.c[0]) / mostf(b.c[0] - a.c[0], 1e-6f);
}
int glove_own(const Laid *l, V3 p) {
    Near n;
    if (!bvh_nearest(&l->tree, p, 0.05f * l->k, &n)) return -1;
    const uint8_t w = AT(l->whose, n.tri);
    return w == 255 ? -1 : w;
}
int glove_finger(const Laid *l, V3 p) {
    const int own = glove_own(l, p);
    if (own >= 0 || !l->tubes[0].is) return own;
    const TubeNear n = glove_near(&l->tubes[0], p);
    return n.d < 0.008f * l->k && n.along > l->tubes[0].long_ * 0.55f ? 0 : -1;
}
/// A thumb's first bone is in the palm: its share is of the rest.
float glove_stop(const Laid *l, size_t i, float share_) { return SPOT(l->tubes, i).is ? SPOT(l->tubes, i).long_ * (i == 0 ? 0.5f + 0.5f * share_ : share_) : 0.f; }
V3 glove_round(const Laid *l, float y, float a, float out) {
    const V2 c = glove_middle(l, y);
    const float r = fitted_limb_at(&l->limb, y, a) + out;
    return v3(c.c[0] + sinf(a) * r, y, c.c[1] + cosf(a) * r);
}
V3 glove_world(const Laid *l, V3 p, const Hang *h) { const Xf x = rig_blend(l->by, h), back = trs_invert(&x); return xf_point(&back, p); }
bool glove_twin(const Laid *l, const Laid *o) {
    const float near = 0.0016f * l->k;
    for (int d = 0; d < 5; d++) {
        const Tube *a = &l->tubes[d], *b = &o->tubes[d];
        if (a->is != b->is) return false;
        for (int i = 0; a->is && i < TUBE; i++) if (!(len(sub(a->at[i], b->at[i])) < near && fabsf(a->r[i] - b->r[i]) < near)) return false;
    }
    for (size_t i = 0; i < l->limb.r.n && i < o->limb.r.n; i++) if (!(fabsf(AT(l->limb.r, i) - AT(o->limb.r, i)) < near * 2.f)) return false;
    for (int i = 0; i < FITTED_ROWS; i++) if (!(hypotf(l->mid[i].c[0] - o->mid[i].c[0], l->mid[i].c[1] - o->mid[i].c[1]) < near * 1.5f)) return false;
    return true;
}

// ---- the form
float glove_palm(const Shape *f, V3 p, V3 *way) {
    const Laid *l = f->l;
    const Design *d = f->d;
    const float k = l->k;
    const V2 c = glove_middle(l, p.c[1]);
    const float x = p.c[0] - c.c[0], z = p.c[2] - c.c[1], far = hypotf(x, z);
    // Full over the knuckles, then round and down to where the fingers part.
    const float end = glove_knuckle(l, p.c[0]) - 0.004f * k;
    const float r = fitted_limb_at(&l->limb, p.c[1], atan2f(x, z)) * (1.f - (0.03f + 0.01f * sq(x / mostf(far, 1e-6f))) * ease((p.c[1] - end) / (0.034f * k) + 1.f)) + d->thick
        + d->flare * ease((-p.c[1] - 0.25f * d->cuff) / mostf(0.75f * d->cuff, 1e-3f)) * (d->end == GLOVE_HEM ? 1.f : 0.f);
    const float over = mostf(p.c[1] - end, 0.f) / (0.019f * k);
    *way = unit(v3(x / r, over, z / r));
    return over > 0.f ? (hypotf(far / r, over) - 1.f) * leastf(r, 0.02f * k) : far - r;
}
float glove_form(const Shape *f, V3 p) {
    const Laid *l = f->l;
    const float k = l->k, soft = (f->d->mitt ? 0.016f : 0.0045f) * k;
    float d = FLT_MAX;
    V3 out = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < 4 + f->many; i++) {
        const Tube *t = i < 4 ? &SPOT(l->tubes, i + 1) : &SPOT(f->more, i - 4);
        if (!t->is) continue;
        const TubeNear n = glove_near(t, p);
        d = least_(d, n.d - f->d->thick, soft);
        // Out of the fingers here: of each by how near it is, so that it does not turn at once between two.
        out = add(out, mul(unit(v3(p.c[0] - n.mid.c[0], 0.f, p.c[2] - n.mid.c[2])), expf(withinf(-n.d / (0.004f * k), -30.f, 30.f))));
    }
    // Rounded where they meet at an angle, as between two fingers; where a finger lies on along the palm's own side, that would only heap it up over the
    // knuckle.
    V3 way;
    const float palm = glove_palm(f, p, &way), turn = ease((0.95f - dot(way, unit(out))) / 0.8f);
    d = least_(d, palm, (f->d->mitt ? 0.026f : 0.014f) * k * (0.3f + 0.7f * turn));
    if (l->tubes[0].is) d = least_(d, glove_near(&l->tubes[0], p).d - f->d->thick, 0.016f * k);
    return d;
}
FittedSpot glove_onto(const Shape *f, V3 p) {
    V3 n = v3(0.f, 0.f, 1.f);
    const float k = f->l->k, e = 0.0006f * k;
    for (int t = 0; t < 4; t++) {
        V3 g;
        for (int i = 0; i < 3; i++) { V3 a = p, b = p; a.c[i] += e; b.c[i] -= e; g.c[i] = (glove_form(f, a) - glove_form(f, b)) / (2.f * e); }
        const float l = dot(g, g);
        if (l < 0.02f) break;
        p = sub(p, mul(g, withinf(glove_form(f, p) / l, -0.02f * k, 0.02f * k)));
        n = unit(g);
    }
    return (FittedSpot){p, n};
}
