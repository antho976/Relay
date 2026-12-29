// A flame: of a candle, a lantern, a torch, a campfire, a brazier. It has no surface: a ray goes through it and gathers what each place
// burns, so that it is brightest where most of it is looked through and fades to nothing at its edge. A small one hangs still and is worked
// out: a clear blue foot, a dark place over the wick, the bright body, and a tip that dims. A large one is tongues, bent and torn by air
// that rises through them, kept in boxes. The C of src/fx/flame.rs.
//
// What burns at some height left the wick a little earlier: its axis goes by where the wick was then, so a flame that is carried trails
// behind and one in wind leans.
#include "fx/in.h"

// The light of a small one is all there is in its picture, and its own body is a few pixels: it lights by far more than it is drawn, as in a photograph the
// table by a candle is seen and the flame is far past white.
const FxLike fx_likes[FX_LIKES] = {
    {.name = "candle", .size = 0.035f, .base = 0.f, .slim = 0.145f, .tongues = 1, .churn = 0.f, .blue = 0.4f, .flicker = 0.05f, .embers = 0.f, .sunk = 0.17f, .casts = 500.f, .gives = 2.1f},
    {.name = "lantern", .size = 0.045f, .base = 0.f, .slim = 0.2f, .tongues = 1, .churn = 0.f, .blue = 0.4f, .flicker = 0.04f, .embers = 0.f, .sunk = 0.15f, .casts = 200.f, .gives = 2.1f},
    {.name = "torch", .size = 0.56f, .base = 0.13f, .slim = 0.125f, .tongues = 12, .churn = 1.f, .blue = 0.1f, .flicker = 0.16f, .embers = 0.35f, .sunk = 0.24f, .casts = 14.f, .gives = 2.2f},
    {.name = "campfire", .size = 0.75f, .base = 0.3f, .slim = 0.088f, .tongues = 19, .churn = 1.f, .blue = 0.05f, .flicker = 0.14f, .embers = 1.f, .sunk = 0.05f, .casts = 42.f, .gives = 1.8f},
    {.name = "brazier", .size = 0.5f, .base = 0.42f, .slim = 0.13f, .tongues = 26, .churn = 1.f, .blue = 0.05f, .flicker = 0.12f, .embers = 0.7f, .sunk = 0.1f, .casts = 34.f, .gives = 1.8f},
};
/// Its blue foot, whatever the flame's own colours are of: only fire has one.
#define BLUE v3(0.05f, 0.2f, 1.f)
const V3 fx_torn[3] = {{{1.f, 0.62f, 0.16f}}, {{1.f, 0.3f, 0.03f}}, {{0.8f, 0.06f, 0.008f}}};

float fx_climbs(float size) { return size / (1.2f * sqrtf(9.8f * size)); }
static inline V3 axis_at(const Axis *a, float v) {
    float x = withinf(v * 16.f, 0.f, 31.999f);
    size_t i = whole_of(x);
    V3 p = SPOT(a->at, i), q = SPOT(a->at, i + 1);
    return add(p, mul(sub(q, p), x - (float)i));
}
static Axis axis_of(Mem *mem, const FxNow *n, size_t k) {
    const FxAsk *a = n->ask;
    const FxHere *here = &n->here[k];
    bool torn = a->like.churn > 0.f;
    float h = a->size;
    const FxNoise *sway = fx_noise(mem, a->seed ^ 0x51, fx_phase(n), times_of(n, torn ? 0.9f : 0.5f));
    // A still one leans and straightens by itself, now and then; one that is torn does so all the time.
    float much = a->wild * (torn ? 0.16f : 0.05f);
    Axis out;
    for (int i = 0; i < 33; i++) {
        float v = (float)i / 16.f, ago = fx_climbs(h) * powf(v, 0.7f);
        V3 gone = NOUGHT;
        if (here->pasts > 1) {
            float x = leastf(ago / a->seconds * (float)(here->pasts - 1), (float)here->pasts - 1.001f);
            size_t j = whole_of(x);
            if (j + 1 >= here->pasts) out_of_list(__FILE__, __LINE__, j + 1, here->pasts);
            V3 p = AT(here->past[j], 0), q = AT(here->past[j + 1], 0);
            gone = sub(add(p, mul(sub(q, p), x - (float)j)), AT(here->at, 0));
        }
        V3 away = add(gone, mul(a->wind, ago)), w = mul(fx_noise_push(sway, v3(v * 0.9f + 3.3f, 0.5f, 0.5f)), much * powf(v, 1.6f));
        // What is blown along a flame no more than flattens it.
        out.at[i] = v3(away.c[0] / h + w.c[0], away.c[1] / h + w.c[1], mostf(away.c[2] / h, -0.6f * v));
    }
    return out;
}

/// How wide a still one is at a height, its widest a third up: x^.5 (1-x)^1, 1 where it is most.
static inline float drop(float u) {
    u = withinf(u, 0.f, 1.f);
    return sqrtf(leastf(u + 0.012f, 1.f)) * (1.f - u) * 2.598f;
}
/// And a tongue: gathered at its foot, broad above it, drawn out to its tip.
static inline float tongue(float u) { return (0.2f + 0.8f * step(-0.08f, 0.3f, u)) * powf(1.f - withinf(u, 0.f, 1.f), 0.85f); }

// ---- boxes
FxBoxes *fx_boxes(Mem *mem, V3 lo, V3 hi, float wide_) {
    FxBoxes *b = one_of(mem, sizeof *b);
    b->lo = lo;
    b->wide = wide_;
    for (int k = 0; k < 3; k++) b->n[k] = whole_of(ceilf((hi.c[k] - lo.c[k]) / wide_)) + 1;
    double all = (double)b->n[0] * (double)b->n[1] * (double)b->n[2];
    if (all > 1e9) give_up("boxes of a fire without end");
    SIZED(mem, b->v, b->n[0] * b->n[1] * b->n[2]);
    return b;
}
V3 fx_boxes_hi(const FxBoxes *b) { return v3(b->lo.c[0] + b->wide * (float)b->n[0], b->lo.c[1] + b->wide * (float)b->n[1], b->lo.c[2] + b->wide * (float)b->n[2]); }
/// Between the eight round a place.
static inline V3 boxes_at(const FxBoxes *b, V3 p) {
    float q[3], f[3];
    size_t i[3];
    for (int k = 0; k < 3; k++) {
        q[k] = (p.c[k] - b->lo.c[k]) / b->wide - 0.5f;
        if (!(q[k] >= 0.f && q[k] < (float)b->n[k] - 1.f)) return v3(-1.f, 1.f, 0.f);
        i[k] = whole_of(q[k]);
        f[k] = q[k] - (float)i[k];
    }
    size_t row = b->n[0], face = b->n[0] * b->n[1], a = i[0] + row * (i[1] + b->n[1] * i[2]);
    if (a + face + row + 1 >= b->v.n) out_of_list(__FILE__, __LINE__, a + face + row + 1, b->v.n);
    const V3 *v = b->v.p + a, *w = v + face;
    return lerp(lerp(lerp(v[0], v[1], f[0]), lerp(v[row], v[row + 1], f[0]), f[1]), lerp(lerp(w[0], w[1], f[0]), lerp(w[row], w[row + 1], f[0]), f[1]), f[2]);
}
/// The middle of box `i` of layer `k`.
static inline V3 box_mid(const FxBoxes *b, size_t i, size_t k) {
    return v3(b->lo.c[0] + ((float)(i % b->n[0]) + 0.5f) * b->wide, b->lo.c[1] + ((float)(i / b->n[0]) + 0.5f) * b->wide, b->lo.c[2] + ((float)k + 0.5f) * b->wide);
}

/// Air that rises: two sizes of eddies in it, each a whole number of times round its noise in a loop.
typedef struct { const FxNoise *big, *fine; float up[2]; } Air;
static const float eddies[2] = {3.4f, 10.f};     // how many there are to its height
#define DRAWN 0.45f                              // they are drawn out upward
static Air air_of(Mem *mem, const FxNow *n, uint32_t seed) {
    const FxAsk *a = n->ask;
    Air o;
    for (int k = 0; k < 2; k++) {
        float cells = a->round * a->speed / fx_climbs(a->size) * eddies[k] * DRAWN;
        o.up[k] = mostf(roundf(cells / (float)FX_WRAP), 1.f) * (float)FX_WRAP * fx_phase(n);
    }
    o.big = fx_noise(mem, a->seed ^ seed, fx_phase(n), times_of(n, 0.8f));
    o.fine = fx_noise(mem, a->seed ^ seed ^ 0x3f3f, fx_phase(n), times_of(n, 1.6f));
    return o;
}
/// Where what is at a place would be if the air were still, a number of its own, and the threads that are drawn out in it.
static inline V3 air_still(const Air *w, V3 q, float much, float *own, float *thread) {
    float f = eddies[0], g = eddies[1];
    V3 a = fx_noise_push(w->big, v3(q.c[0] * f, q.c[1] * f, q.c[2] * f * DRAWN - w->up[0]));
    V3 p = v3(q.c[0] * g + a.c[0] * 0.8f, q.c[1] * g + a.c[1] * 0.8f, q.c[2] * g * DRAWN - w->up[1]), b = fx_noise_push(w->fine, p);
    V3 u = v3(p.c[0] * 1.5f + b.c[0] * 0.5f, p.c[1] * 1.5f + b.c[1] * 0.5f, p.c[2] * 0.8f);
    // Finer ones on them, as far as they show.
    V3 v = v3(u.c[0] * 2.3f + b.c[2] * 0.7f + 3.1f, u.c[1] * 2.3f + b.c[0] * 0.7f, u.c[2] * 1.7f);
    float t = mostf(1.f - p2(fx_noise_at(w->big, u) * 1.7f + fx_noise_at(w->big, v) * 0.55f), 0.f);
    *own = b.c[1] + a.c[2];
    *thread = t * t;
    return v3(q.c[0] + much * (a.c[0] * 0.3f + b.c[0] * 0.12f), q.c[1] + much * (a.c[1] * 0.3f + b.c[1] * 0.12f), q.c[2] + much * (a.c[2] * 0.16f + b.c[2] * 0.05f));
}

// ---- a torn one
typedef struct { float at[2], r, h, from; } Tongue;    // `from`: how high it begins: a foot that is one flat ring is no fire's
LIST(Tongue, Tongues);
typedef struct { const FxAsk *a; const Axis *axis; Air air; Tongues some; bool bare; float far; FxBoxes *to; float *was; size_t by; } Tear;
static V3 deep_at(const Tear *w, V3 p) {
    const FxLike *like = &w->a->like;
    // As high as it is along its axis, which may lie down in the wind.
    float up = p.c[2];
    for (int i = 0; i < 3; i++) up = p.c[2] - axis_at(w->axis, up).c[2];
    V3 off = axis_at(w->axis, up), q = v3(p.c[0] - off.c[0], p.c[1] - off.c[1], up);
    // No air brings any of it so far aside.
    if (hypotf(q.c[0], q.c[1]) > w->far) return v3(-1.f, 1.f, 0.f);
    // The air has hardly got hold of it at its foot.
    float own, thread;
    q = air_still(&w->air, q, like->churn * sqrtf(w->a->wild) * (0.1f + 0.95f * powf(withinf(up - like->sunk * 1.2f, 0.f, 1.3f), 0.8f)), &own, &thread);
    float d0 = -1.f, u0 = 1.f, all = 1.f - 0.5f * powf(withinf(q.c[2], 0.f, 1.f), 0.8f);
    for (size_t i = 0; i < w->some.n; i++) {
        const Tongue *s = &w->some.p[i];
        // With nothing under it, it is gathered to a round foot.
        float from = w->bare ? 0.12f * p2(hypotf(s->at[0], s->at[1]) / mostf(like->base, 1e-3f)) : s->from;
        float u = (q.c[2] - from) / s->h;
        if (!(u >= -0.1f && u < 1.f)) continue;
        float drawn = w->bare ? 0.2f + 0.8f * step(0.f, 0.36f, q.c[2]) : 0.4f + 0.6f * step(0.f, 0.2f, q.c[2] - s->from);
        float r = s->r * tongue(u) * sqrtf(drawn), near = w->bare ? all * drawn : all;
        float d = 1.f - hypotf(q.c[0] - s->at[0] * near, q.c[1] - s->at[1] * near) / mostf(r, 1e-4f);
        // Where two meet they are one.
        float b = withinf(0.5f + 0.5f * (d - d0) / 0.07f, 0.f, 1.f);
        d0 = d0 + (d - d0) * b + 0.07f * b * (1.f - b);
        u0 = u0 + (u - u0) * b;
    }
    // Eaten into from its sides, the more the higher: what is left between are licks that come away.
    float high = step(0.2f, 0.95f, u0);
    d0 -= (mostf(0.5f + own, 0.f) * (0.12f + 0.46f * high) + (0.8f - thread) * (0.15f + 0.51f * high)) * like->churn;
    return v3(d0, u0, thread);
}
static void tear_some(void *of, size_t from, size_t to) {
    const Tear *w = of;
    size_t layer = w->to->n[0] * w->to->n[1];
    for (size_t k = from; k < to; k++) {
        V3 *out = SPAN(w->to->v, k * layer, layer);
        for (size_t i = 0; i < layer; i++) out[i] = deep_at(w, box_mid(w->to, i, k));
    }
}
static void keep_some(void *of, size_t from, size_t to) { const Tear *w = of; for (size_t i = from; i < to; i++) w->was[i] = w->to->v.p[i].c[0]; }
static void soften_some(void *of, size_t from, size_t to) {
    const Tear *w = of;
    size_t by = w->by, all = w->to->v.n;
    for (size_t i = from; i < to; i++) if (i >= by && i + by < all) w->to->v.p[i].c[0] = 0.5f * w->was[i] + 0.25f * (w->was[i - by] + w->was[i + by]);
}
static FxBoxes *tear(Mem *mem, Tear *w, V3 lo, V3 hi, float wide_, unsigned threads) {
    FxBoxes *b = w->to = fx_boxes(mem, lo, hi, wide_);
    share(b->n[2], 1, threads, tear_some, w);
    // Its thinnest sheets are no thinner than a box, or they would show the boxes.
    Mem own;
    mem_open(&own);
    size_t cap = 0, by[3] = {1, b->n[0], b->n[0] * b->n[1]};
    w->was = mem_grow(&own, NULL, &cap, b->v.n, sizeof(float));
    for (int k = 0; k < 3; k++) {
        w->by = by[k];
        share(b->v.n, 1 << 15, threads, keep_some, w);
        share(b->v.n, 1 << 15, threads, soften_some, w);
    }
    mem_close(&own);
    return b;
}
static float room(V3 lo, V3 hi) { return (hi.c[0] - lo.c[0]) * (hi.c[1] - lo.c[1]) * (hi.c[2] - lo.c[2]); }
/// A torn one, in boxes no larger than show in the picture.
static FxBoxes *torn(Mem *mem, const FxNow *n, const Axis *axis, float tall) {
    const FxAsk *a = n->ask;
    const FxLike *like = &a->like;
    float phase = fx_phase(n), many = (float)like->tongues * mostf(a->wide, 0.4f);
    Mem own;
    mem_open(&own);
    Tear w = {.a = a, .axis = axis, .bare = mid_of(n)->bare};
    uint32_t all = to_u32(roundf(many));
    if (!all) all = 1;
    for (uint32_t i = 0; i < all; i++) {
#define U(k) luck(a->seed ^ 0x666c, i, k)
        float far = sqrtf(((float)i + 0.35f) / many);
        Turn t = turn_of((float)i * 2.399963f + 0.5f * U(0));
        // Each leaps up and sinks back in its own time, those in the middle highest.
        float beat = times_of(n, 0.9f + 1.1f * U(1)), leap = sinf(TAU_F * (phase * beat + U(2)));
        float h = (1.f - 0.45f * far * far) * (0.4f + 0.75f * U(3)) * (1.f + 0.35f * leap * leastf(a->wild, 1.5f));
        PUSH(&own, w.some, (Tongue){{t.c * far * like->base * a->wide, t.s * far * like->base * a->wide}, like->slim * sqrtf(a->wide) * (0.75f + 0.5f * U(4)), h, like->sunk * 0.3f + (like->sunk > 0.2f ? 0.14f : 0.05f) * U(5)});
#undef U
    }
    // All of them stand round one body of fire, which hides what burns in it.
    if (!w.bare) PUSH(&own, w.some, (Tongue){{0.f, 0.f}, like->sunk > 0.2f ? (like->base + like->slim * 1.1f) * a->wide : (like->base + like->slim) * 0.8f * a->wide, 0.66f, like->sunk * 0.6f});
    w.air = air_of(&own, n, 0x1177);
    float out = w.far = (like->base + like->slim) * a->wide + 0.2f;
    V3 lo = v3(-out, -out, -0.05f), hi = v3(out, out, tall);
    size_t up = whole_of(tall * 16.f);
    for (size_t i = 0; i <= (up < 32 ? up : 32); i++) for (int k = 0; k < 3; k++) {
        float on = k < 2 ? out * (1.f - 0.45f * leastf((float)i / 16.f, 1.f)) : 0.f;
        lo.c[k] = leastf(lo.c[k], axis->at[i].c[k] - on);
        hi.c[k] = mostf(hi.c[k], axis->at[i].c[k] + on);
    }
    // Where any of it is, first: the boxes are for that and not for the air round it.
    const FxBoxes *first = tear(&own, &w, lo, hi, cbrtf(room(lo, hi) / 6e4f), n->threads);
    V3 from = FAR_UP, to = FAR_DOWN;
    for (size_t i = 0; i < first->v.n; i++) {
        if (!(first->v.p[i].c[0] > -0.35f)) continue;
        size_t q[3] = {i % first->n[0], i / first->n[0] % first->n[1], i / (first->n[0] * first->n[1])};
        for (int k = 0; k < 3; k++) {
            from.c[k] = leastf(from.c[k], first->lo.c[k] + ((float)q[k] - 1.f) * first->wide);
            to.c[k] = mostf(to.c[k], first->lo.c[k] + ((float)q[k] + 2.f) * first->wide);
        }
    }
    if (from.c[0] < to.c[0]) { lo = upper(lo, from); hi = lower(hi, to); }
    float px = pixel_at(n, add(AT(mid_of(n)->at, 0), v3(0.f, 0.f, a->size * 0.5f))) / a->size;
    // No finer than that shows; a film's cells are small.
    FxBoxes *b = tear(mem, &w, lo, hi, mostf(withinf(px * 1.6f, 1.f / 240.f, 1.f / 40.f), cbrtf(room(lo, hi) / 5e6f)), n->threads);
    mem_close(&own);
    return b;
}

// ---- what a place of it gives
/// How much of a sheet lies in a stretch of a ray that goes from deep `from` to deep `d`.
static inline float over(float from, float d, float mid, float at, float w) {
    float a = (from - at) / w, b = (d - at) / w;
    return fabsf(b - a) < 0.05f ? expf(-p2((mid - at) / w)) : 0.886227f * (erf_of(b) - erf_of(a)) / (b - a);
}
/// What a stretch of a torn one looks like, and how much of it there is to a metre: soot that glows and hides what is behind it, so that
/// one tongue is seen before another and all of them together are no brighter than one. `from`: how deep the stretch begins; it ends at
/// `deep`. A sheet thinner than the stretch is found by how much of it lies between the two.
static inline float soot(const V3 ramp[3], float from, V3 deep, V3 *c) {
    float d = deep.c[0], u = deep.c[1], thread = deep.c[2];
    *c = NOUGHT;
    if (mostf(d, from) <= -0.05f) return 0.f;
    float mid = 0.5f * (d + from);
    // It burns where the wood's gas meets the air: a skin of fire, folded, with threads of it close within.
    float sheet = over(from, d, mid, 0.1f, 0.06f), inner = over(from, d, mid, 0.27f, 0.11f), full = step(0.f, 0.3f, mid), heart = step(0.22f, 0.55f, mid);
    float close = thread * thread, low = 1.f - step(0.2f, 0.95f, u), foot = step(-0.04f, 0.2f, u);
    // Low down in its middle there is so much of it that nothing is seen through; its licks are thin.
    float much = (5.f * sheet * (0.45f + 0.55f * close) + 9.f * inner * close + full * (0.3f + 6.f * close * close) + 80.f * heart * low) * (0.3f + 0.7f * low) * foot;
    // Deep red where it is thin and goes out, orange in its body, white only in its heart near the fuel.
    float hot = 0.03f + (0.4f + 0.6f * foot) * (0.16f * full + 0.42f * close * full + 0.2f * heart) * (0.35f + 0.65f * low) + 0.42f * heart * low * foot * (0.35f + 0.65f * close);
    float a = step(0.05f, 0.4f, hot), b = step(0.5f, 1.12f, hot);
    for (int k = 0; k < 3; k++) {
        float x = 0.75f * ramp[2].c[k] + (2.1f * ramp[1].c[k] - 0.75f * ramp[2].c[k]) * a;
        c->c[k] = x + (6.f * ramp[0].c[k] - x) * b;
    }
    return much;
}
/// What a place of a still one gives, how much, and how much it hides.
static inline float burns(const V3 ramp[3], V3 blue, float much_blue, float d, float u, V3 *out) {
    *out = NOUGHT;
    if (d <= -0.6f) return 0.f;
    float up = 1.f - step(0.42f, 1.f, u), foot = 1.f - step(0.02f, 0.4f, u), s = mostf(1.f - d, 0.f), in = mostf(1.f - s * s, 0.f);
    // Soot begins to glow higher in the middle than at the edge: over the wick it is dark.
    float lit = step(0.1f, 0.46f, u + 0.26f * s * s - 0.02f), k = in * sqrtf(in) * lit * (0.16f + 0.84f * up);
    V3 c = heat(ramp, 0.3f + 0.62f * sqrtf(in) * (0.12f + 0.88f * up));
    // Round it the air is faintly lit.
    float veil = expf(-p2(leastf(d, 0.f) / 0.22f)) * (1.f - step(0.7f, 1.f, u)) * step(-0.05f, 0.12f, u) * 0.05f;
    float edge = expf(-p2((d - 0.1f) / 0.13f)) * foot * step(-0.04f, 0.03f, u) + 0.35f * step(0.f, 0.5f, d) * (1.f - step(0.03f, 0.2f, u));
    for (int i = 0; i < 3; i++) out->c[i] = c.c[i] * k * 1.25f + (ramp[2].c[i] * veil + blue.c[i] * edge * much_blue * 0.85f);
    return 0.55f * k + 0.12f * in * foot;
}
/// How blue a place of a torn one is: only its rim, at its foot.
static inline float blue_at(float d, float u) { return expf(-p2((d - 0.1f) / 0.13f)) * (1.f - step(0.02f, 0.4f, u)) * step(-0.04f, 0.03f, u) * 0.85f; }

/// Its axis and, of a torn one, its boxes.
typedef struct { Axis axis; const FxBoxes *boxes; } Shape;
static Shape shape_of(Mem *mem, const FxNow *n) {
    Shape s = {.axis = axis_of(mem, n, n->moments / 2)};
    if (n->ask->like.churn > 0.f) s.boxes = torn(mem, n, &s.axis, 1.35f);
    return s;
}
/// Where most of its light comes from.
static V3s lights(Mem *mem, const Shape *s, V3 foot, float h) {
    V3s out = {0};
    const FxBoxes *b = s->boxes;
    if (!b) {
        for (int i = 0; i < 24; i++) { float v = 0.25f + 0.5f * (float)i / 23.f; PUSH(mem, out, add(foot, mul(add(axis_at(&s->axis, v), v3(0.f, 0.f, v)), h))); }
        return out;
    }
#define HOT(i) (b->v.p[i].c[0] > 0.25f && b->v.p[i].c[1] < 0.8f)
    size_t hot = 0, at = 0;
    for (size_t i = 0; i < b->v.n; i++) hot += HOT(i);
    size_t by = hot / 400 ? hot / 400 : 1;
    for (size_t i = 0; i < b->v.n; i++) if (HOT(i) && at++ % by == 0) PUSH(mem, out, add(foot, mul(box_mid(b, i % (b->n[0] * b->n[1]), i / (b->n[0] * b->n[1])), h)));
#undef HOT
    return out;
}

/// What a fire is painted by: the box of it, its middle and how far round that it goes, in its height from its foot; how much a metre of it
/// gives, or of a torn one hides; how wide it is, or of a torn one how bright just now.
typedef struct { V3 ramp[3], lo, hi, mid, blue; float round, much, r, much_blue; Axis axis; const FxBoxes *boxes; } Burner;
static void paint(const void *of, const FxPass *p, float to[4]) {
    const Burner *f = of;
    V3 o = add(mul(p->o, f->round), f->mid), out = NOUGHT;
    float t[2] = {0.f, p->far * f->round}, r = f->r, much = f->much, lets = 1.f, was = -1.f;
    through_box(f->lo, f->hi, o, p->d, 1e-9f, t);
    memset(to, 0, 4 * sizeof *to);
    if (t[1] <= t[0]) return;
    const FxBoxes *held = f->boxes;
    float steps = ceilf(held ? withinf((t[1] - t[0]) / (held->wide * 0.6f), 8.f, 220.f) : withinf((t[1] - t[0]) / (r * 0.05f), 8.f, 90.f)), go = (t[1] - t[0]) / steps;
    for (size_t i = 0, all = whole_of(steps); i < all; i++) {
        float at = t[0] + ((float)i + 0.5f) * go;
        V3 q = add(o, mul(p->d, at)), c;
        if (held) {
            V3 deep = boxes_at(held, q);
            // Soft against what it touches.
            float soft = step(0.f, 0.05f, p->far * f->round - at), by = soot(f->ramp, was, deep, &c);
            was = deep.c[0];
            float kept = expf(-by * much * go * soft), b = blue_at(deep.c[0], deep.c[1]) * f->much_blue * go * soft * lets;
            for (int j = 0; j < 3; j++) out.c[j] += c.c[j] * r * lets * (1.f - kept) + f->blue.c[j] * b;
            lets *= kept;
            if (lets < 0.01f) break;
            continue;
        }
        if (q.c[2] < 0.f) continue;
        float up = q.c[2] - axis_at(&f->axis, q.c[2]).c[2];
        V3 mid = axis_at(&f->axis, up);
        if (up > 1.f) continue;
        float d = 1.f - hypotf(q.c[0] - mid.c[0], q.c[1] - mid.c[1]) / mostf(r * drop(up), r * 0.02f), soft = step(0.f, 0.05f, p->far * f->round - at);
        float hides = burns(f->ramp, f->blue, f->much_blue, d, up, &c), k = go * much * lets * soft;
        put_on(&out, c, k);
        lets *= expf(-hides * go * much * 0.4f);
        if (lets < 0.02f) break;
    }
    memcpy(to, out.c, sizeof out);
    to[3] = 1.f - lets;
}
static float beat(const FxNow *n, float k, float s) { return sinf(TAU_F * (fx_phase(n) * times_of(n, k) + s)); }
/// What of it burns, its foot blue as `blue`, and where its foot is.
static FxBall burning(Mem *mem, const FxNow *n, const Shape *s, const V3 ramp[3], V3 blue, V3 *at_foot) {
    const FxAsk *a = n->ask;
    const FxLike *like = &a->like;
    const FxBoxes *b = s->boxes;
    float h = a->size, r = like->slim * a->wide;
    V3 foot = *at_foot = sub(AT(mid_of(n)->at, 0), v3(0.f, 0.f, h * (mid_of(n)->bare ? 0.05f : like->sunk)));
    // All of it, in its own height from its foot.
    Burner *f = one_of(mem, sizeof *f);
    memcpy(f->ramp, ramp, sizeof f->ramp);
    f->axis = s->axis;
    f->boxes = b;
    f->blue = blue;
    if (b) { f->lo = b->lo; f->hi = fx_boxes_hi(b); }
    else {
        f->lo = v3(-r * 1.6f, -r * 1.6f, -0.06f);
        f->hi = v3(r * 1.6f, r * 1.6f, 1.02f);
        for (int i = 0; i <= 16; i++) for (int k = 0; k < 3; k++) {
            float q = s->axis.at[i].c[k], on = k < 2 ? r * 1.6f : 0.f;
            f->lo.c[k] = leastf(f->lo.c[k], q - on);
            f->hi.c[k] = mostf(f->hi.c[k], q + on);
        }
    }
    f->mid = mul(add(f->lo, f->hi), 0.5f);
    f->round = len(sub(f->hi, f->mid));
    // It is never quite as bright as a moment ago, all together.
    float now = 1.f + like->flicker * a->wild * (0.5f * beat(n, 2.3f, 0.1f) + 0.35f * beat(n, 5.1f, 0.4f) + 0.3f * beat(n, 8.3f, 0.7f) * beat(n, 0.7f, 0.2f));
    // As bright, the thicker it is: a metre of it gives as much less.
    float gain = now * like->gives / (b ? like->slim + like->base * 0.7f : like->slim) / a->wide;
    // What is torn hides as it shines, and is as bright however thick; only its foot is seen through.
    f->much = b ? sqrtf(withinf(0.3f / mostf(like->base, 0.05f), 1.f, 2.5f)) / sqrtf(a->wide) : gain;
    f->r = b ? now : r;
    f->much_blue = b ? like->blue * gain : like->blue;
    return (FxBall){.at = add(foot, mul(f->mid, h)), .speed = fx_speed(n, 0), .r = f->round * h, .reach = 1.f, .glows = lights(mem, s, foot, h), .paint = paint, .of = f, .by = 1.f};
}

// ---- smoke
#define HIGH 4.f                 // how high its smoke goes, in its height
typedef struct { V3 lo, hi, mid, dark, warm; float round, much; const FxBoxes *boxes; } Veil;
static void paint_veil(const void *of, const FxPass *p, float to[4]) {
    const Veil *f = of;
    V3 o = add(mul(p->o, f->round), f->mid), out = NOUGHT;
    float t[2] = {0.f, p->far * f->round}, lets = 1.f;
    through_box(f->lo, f->hi, o, p->d, 1e-9f, t);
    memset(to, 0, 4 * sizeof *to);
    if (t[1] <= t[0]) return;
    float steps = ceilf(withinf((t[1] - t[0]) / f->boxes->wide, 4.f, 90.f)), go = (t[1] - t[0]) / steps;
    for (size_t i = 0, all = whole_of(steps); i < all; i++) {
        V3 b = boxes_at(f->boxes, add(o, mul(p->d, t[0] + ((float)i + 0.5f) * go)));
        float thick = b.c[0], z = b.c[1];
        if (thick <= 1e-3f) continue;
        float kept = expf(-thick * f->much * go);
        // Lit from below by what it comes from.
        float near = 0.5f / (1.f + p2(mostf(z - 0.7f, 0.f)) * 3.f);
        for (int j = 0; j < 3; j++) out.c[j] += (f->dark.c[j] + f->warm.c[j] * near) * lets * (1.f - kept);
        lets *= kept;
    }
    memcpy(to, out.c, sizeof out);
    to[3] = 1.f - lets;
}
FxBall fx_veiled(Mem *mem, V3 foot, float h, V3 speed, V3 dark, V3 warm, float much, const FxBoxes *boxes) {
    Veil *f = one_of(mem, sizeof *f);
    *f = (Veil){.lo = boxes->lo, .hi = fx_boxes_hi(boxes), .dark = dark, .warm = warm, .much = much, .boxes = boxes};
    f->mid = mul(add(f->lo, f->hi), 0.5f);
    f->round = len(sub(f->hi, f->mid));
    return (FxBall){.at = add(foot, mul(f->mid, h)), .speed = speed, .r = f->round * h, .reach = 1.f, .paint = paint_veil, .of = f, .by = 1.f, .smoke = true};
}
typedef struct { const FxAsk *a; const Axis *axis; Air air; bool still; FxBoxes *to; } Smoke;
/// It goes on as its tip went.
static V3 lean(const Axis *axis, float z) {
    float v = leastf(z, 2.f);
    return add(axis_at(axis, v), mul(sub(axis->at[32], axis->at[24]), (z - v) * 2.f));
}
static void smoke_some(void *of, size_t from, size_t to) {
    const Smoke *w = of;
    const FxAsk *a = w->a;
    const FxLike *like = &a->like;
    bool still = w->still;
    size_t layer = w->to->n[0] * w->to->n[1];
    for (size_t k = from; k < to; k++) {
        float z = w->to->lo.c[2] + ((float)k + 0.5f) * w->to->wide;
        V3 off = lean(w->axis, z), *out = SPAN(w->to->v, k * layer, layer);
        // A thread is straight to begin with.
        float gone = step(still ? 1.5f : 0.7f, HIGH * 0.9f, z), r = still ? 0.05f + 0.2f * gone : (like->slim + like->base * 0.5f) * (0.5f + 1.4f * gone);
        float on = step(0.65f, still ? 1.3f : 2.f, z) * (1.f - step(0.4f, 1.f, (z - 1.f) / (HIGH - 1.f)));
        for (size_t i = 0; i < layer; i++) {
            V3 m = box_mid(w->to, i, k), p = v3(m.c[0] - off.c[0], m.c[1] - off.c[1], z);
            float own, thread;
            V3 q = air_still(&w->air, p, sqrtf(a->wild) * (still ? 1.1f * gone : 0.7f + 0.5f * gone), &own, &thread);
            float s = hypotf(q.c[0], q.c[1]) / r, thick = expf(-s * s) * on * (0.35f + 0.65f * step(-0.5f, 0.7f, own));
            out[i] = v3(thick / (1.f + (still ? 3.f : 1.2f) * gone), z, 0.f);
        }
    }
}
/// Smoke off its tip: a thread that the air soon folds, or billows off a large one. It hides what is behind it.
static FxBall smoke(Mem *mem, const FxNow *n, const Axis *axis, V3 foot) {
    const FxAsk *a = n->ask;
    const FxLike *like = &a->like;
    Smoke w = {.a = a, .axis = axis, .air = air_of(mem, n, 0x2299), .still = like->churn == 0.f};
    float out = w.still ? 0.75f : 0.85f + like->base;
    V3 lo = v3(-out, -out, 0.6f), hi = v3(out, out, HIGH);
    for (int i = 0; i <= 8; i++) {
        V3 q = lean(axis, HIGH * (float)i / 8.f);
        for (int k = 0; k < 2; k++) { lo.c[k] = leastf(lo.c[k], q.c[k] - out * 0.7f); hi.c[k] = mostf(hi.c[k], q.c[k] + out * 0.7f); }
    }
    w.to = fx_boxes(mem, lo, hi, cbrtf(room(lo, hi) / 1.6e6f));
    share(w.to->n[2], 1, n->threads, smoke_some, &w);
    return fx_veiled(mem, foot, a->size, fx_speed(n, 0), v3(0.11f, 0.11f, 0.11f), a->ramp[1], a->smoke * (w.still ? 9.f : 5.f / (like->slim + like->base)), w.to);
}

// ---- what it throws up: bits that glow, sway and go out
typedef struct { const FxAsk *a; const FxNoise *air; Turn t; float from, high, w3, w4; } Ember;
static V3 ember_at(const Ember *e, float age) {
    const FxAsk *a = e->a;
    float z = 0.15f + e->high * (1.f - powf(1.f - age, 1.6f)), s = e->t.s, c = e->t.c;
    V3 g = fx_noise_push(e->air, v3(s * 3.f + e->w3 * 9.f, c * 3.f + z * 1.3f, z * 0.9f + e->w4 * 9.f));
    float in = e->from * (1.f - 0.6f * step(0.f, 0.8f, z)), ago = fx_climbs(a->size) * leastf(z, 1.5f);
    return v3(c * in + g.c[0] * 0.42f * z + a->wind.c[0] * ago / a->size, s * in + g.c[1] * 0.42f * z + a->wind.c[1] * ago / a->size, z);
}
static void embers(Mem *mem, const FxNow *n, size_t k, const FxNoise *air, FxLines *out) {
    const FxAsk *a = n->ask;
    const FxLike *like = &a->like;
    float h = a->size, off = fx_off(n, k);
    uint32_t seed = a->seed ^ 0x656d;
    V3 foot = AT(n->here[k].at, 0);
    for (uint32_t i = 0, all = to_u32(roundf(80.f * like->embers * a->sparks)); i < all; i++) {
#define U(k) luck(seed, i, k)
#define W(k) luck(seed ^ 0x77, own, k)
        // So many times in a loop; each time another way.
        float lives = times_of(n, 0.35f + 0.5f * U(0)), life = fx_phase(n) * lives + U(1), age = part_of(life) + off / a->round * lives;
        uint32_t own = i * 64 + which_of(life, lives);
        if (!in_one(age)) { DOT(foot, foot, h * 1e-3f, NOUGHT, NOUGHT); continue; }
        Ember e = {.a = a, .air = air, .t = turn_of(TAU_F * W(0)), .from = (like->base + like->slim * 0.6f) * a->wide * sqrtf(W(1)), .high = 1.1f + 2.2f * W(2) * W(2), .w3 = W(3), .w4 = W(4)};
        V3 p = ember_at(&e, age), gone = sub(ember_at(&e, mostf(age - 0.006f * (1.f + 2.f * U(5)), 0.f)), p), q = add(p, mul(gone, leastf(0.035f / mostf(len(gone), 1e-6f), 1.f)));
        float big = powf(h, 0.35f) * 0.0011f * (0.5f + 1.1f * p2(W(6))), lit = step(0.f, 0.05f, age) * powf(1.f - age, 0.8f) * (0.55f + 0.45f * sinf(TAU_F * (age * 9.f * W(7) + W(8))));
        V3 c = mul(heat(a->ramp, 0.45f + 0.5f * (1.f - age) * W(9)), 3.4f * lit);
        FxLine l = line_of(add(foot, mul(p, h)), add(foot, mul(q, h)), big, big * 0.7f, c, mul(c, 0.3f));
        l.dot = len(sub(p, q)) < 0.004f;
        PUSH(mem, *out, l);
#undef U
#undef W
    }
}

FxGlow fx_flame(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    bool is_torn = a->like.churn > 0.f;
    // Its colours as they have to be to look right on what it is shown on.
    static const V3 film[3] = {{{1.f, 0.4f, 0.025f}}, {{1.f, 0.14f, 0.f}}, {{0.8f, 0.012f, 0.f}}};
    const V3 *ramp = n->film && a->fiery && is_torn ? film : a->ramp;
    Shape shape = shape_of(mem, n);
    V3 foot;
    FxBall ball = burning(mem, n, &shape, ramp, a->fiery ? BLUE : mul(a->ramp[2], 1.3f), &foot), bed;
    // What it lights it lights as if it were many times as bright as it is shown, a screen has no more; a still one whiter, and one of wood
    // deeper in colour, for what is blue at its foot is seen and lights nothing. Logs in it are not lit so, and are seen dark before it.
    FxGlow g = {.white = !a->fiery ? 0.1f : is_torn ? -0.1f : 0.3f, .soft = a->size * 0.28f};
    // What is farther off is painted first.
    if (fx_bed(mem, n, foot, ramp, &bed)) PUSH(mem, g.balls, bed);
    PUSH(mem, g.balls, ball);
    FxChar c;
    if (fx_bed_chars(n, foot, ramp, &c)) PUSH(mem, g.chars, c);
    if (a->smoke > 0.f) PUSH(mem, g.balls, smoke(mem, n, &shape.axis, foot));
    const FxNoise *air = fx_noise(mem, a->seed ^ 0x656d, 0.f, 1.f);
    for (size_t k = 0; k < n->moments; k++) {
        FxLines lines = {0};
        embers(mem, n, k, air, &lines);
        PUSH(mem, g.lines, lines);
    }
    return g;
}

// ---- pictures of it for a game, one after another till it is as it was
void fx_flame_card(const FxLike *like, float wide_, float out[3]) {
    bool is_torn = like->churn > 0.f;
    out[0] = is_torn ? 2.f * ((like->base + like->slim) * wide_ + 0.16f) : like->slim * wide_ * 3.4f;
    out[1] = is_torn ? 1.38f : 1.12f;
    out[2] = like->sunk + 0.03f;
}
typedef struct { const FxAsk *a; const FxBall *ball, *blue; V3 foot; const float *card; FxLight light; void *of; uint8_t *to; } FilmOf;
static void see(const FilmOf *w, const FxBall *b, V3 at, float out[4]) {
    V3 o = mul(sub(add(w->foot, mul(at, w->a->size)), b->at), 1.f / b->r);
    float off = hypotf(o.c[0], o.c[2]);
    memset(out, 0, 4 * sizeof *out);
    if (off < 1.f) b->paint(b->of, &(FxPass){.o = o, .d = v3(0.f, 1.f, 0.f), .near = -o.c[1], .off = off, .far = FLT_MAX}, out);
}
static void film_some(void *of, size_t from, size_t to) {
    const FilmOf *w = of;
    enum { PX = FX_FLAME_WIDE };
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < PX; x++) {
        V3 at = v3((((float)x + 0.5f) / (float)PX - 0.5f) * w->card[0], -9.f, (1.f - ((float)y + 0.5f) / (float)PX) * w->card[1] - (w->card[2] - w->a->like.sunk));
        float c[4], b[4];
        see(w, w->ball, at, c);
        see(w, w->blue, at, b);
        uint8_t *p = w->to + (y * FX_FLAME_SIDE * PX + x) * 4;
        for (size_t k = 0; k < 4; k++) p[k] = w->light(w->of, k, k < 3 ? c[k] : b[0]);
    }
}
Bytes fx_flame_film(Mem *mem, const FxAsk *ask, const Eye *eye, FxLight light, void *of, unsigned threads) {
    enum { SIDE = FX_FLAME_SIDE, PX = FX_FLAME_WIDE };
    Bytes out = {0};
    SIZED(mem, out, (size_t)SIDE * PX * SIDE * PX * 4);
    float card[3];
    fx_flame_card(&ask->like, ask->wide, card);
    Eye e = *eye;
    e.half[0] = e.half[1] = card[0] * ask->size / 2.f;
    static const V3 dark[3];
    V3 nowhere = NOUGHT;
    FxHere here = {.at = {&nowhere, 1, 1}};
    for (size_t i = 0; i < SIDE * SIDE; i++) {
        Mem own;
        mem_open(&own);
        FxNow now = {.ask = ask, .time = ask->round * (float)i / (float)(SIDE * SIDE), .here = &here, .moments = 1, .eye = &e, .across = PX / 2, .exposure = 1.f, .threads = threads};
        Shape shape = shape_of(&own, &now);
        FilmOf w = {.a = ask, .card = card, .light = light, .of = of, .to = &AT(out, (i / SIDE * PX * SIDE * PX + i % SIDE * PX) * 4)};
        FxBall ball = burning(&own, &now, &shape, ask->ramp, NOUGHT, &w.foot), blue = burning(&own, &now, &shape, dark, v3(1.f, 0.f, 0.f), &w.foot);
        w.ball = &ball;
        w.blue = &blue;
        share(PX, 4, threads, film_some, &w);
        mem_close(&own);
    }
    return out;
}

static void boxed(const FxBoxes *b, GpuBall *out) {
    if (!b) return;
    out->fire.wide = b->wide;
    memcpy(out->fire.n, b->n, sizeof b->n);
    out->fire.v = b->v.p; out->fire.many = b->v.n;
}
bool fx_flame_told(const FxBall *b, GpuBall *out) {
    if (b->paint == paint) {
        const Burner *f = b->of;
        out->kind = GPU_FLAME;
        memcpy(out->ramp, f->ramp, sizeof f->ramp);
        out->fire.lo = f->lo; out->fire.hi = f->hi; out->fire.mid = f->mid; out->fire.blue = f->blue;
        out->fire.round = f->round; out->fire.much = f->much; out->fire.r = f->r; out->fire.much_blue = f->much_blue;
        memcpy(out->fire.axis, f->axis.at, sizeof f->axis.at);
        boxed(f->boxes, out);
        return true;
    }
    if (b->paint != paint_veil) return false;
    const Veil *f = b->of;
    out->kind = GPU_SMOKE;
    out->ramp[0] = f->dark; out->ramp[1] = f->warm;
    out->fire.lo = f->lo; out->fire.hi = f->hi; out->fire.mid = f->mid;
    out->fire.round = f->round; out->fire.much = f->much;
    boxed(f->boxes, out);
    return true;
}
