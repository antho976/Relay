// See lie.h.
#include "render/lie.h"
#include "render/in.h"
#include "tex/noise.h"

static const Wrap LIE_FREE = {{0, 0, 0}};

#define EACH(k) for (int k = 0; k < 3; k++)

// ------------------------------------------------------------------ a tile
static inline uint8_t byte_of(float x) { return (uint8_t)place((double)roundf(withinf(x, 0.f, 1.f) * 255.f)); }
LieTile lie_tile(Mem *m, const Picture *color, const Picture *normal, const Picture *orm, bool holes) {
    size_t n = color->wide;
    if (!n || color->high != n) give_up("a tile that is not square");
    const Picture *more[2] = {normal, orm};
    for (int k = 0; k < 2; k++) if (more[k] && (more[k]->wide != n || more[k]->high != n)) more[k] = NULL;
    uint8_t roots[256];
    for (int i = 0; i < 256; i++) roots[i] = byte_of(sqrtf(material_to_linear((float)i / 255.f)));
    LieTile t = {0};
    LieLevel first = {.side = n};
    SIZED(m, first.px, n * n);
    for (size_t i = 0; i < n * n; i++) {
        const uint8_t *c = color->px[i].c, *u = more[0] ? more[0]->px[i].c : NULL, *o = more[1] ? more[1]->px[i].c : NULL;
        first.px.p[i] = (LiePoint){{roots[c[0]], roots[c[1]], roots[c[2]], u ? u[0] : 128, u ? u[1] : 128, o ? o[1] : 220, holes ? c[3] : o ? o[0] : 255, 0}};
    }
    PUSH(m, t.levels, first);
    while (n > 1) {
        LiePoints from = AT(t.levels, t.levels.n - 1).px;
        size_t half = (n + 1) / 2;
        LieLevel next = {.side = half};
        SIZED(m, next.px, half * half);
        for (size_t i = 0; i < half * half; i++) {
            size_t x = i % half * 2, y = i / half * 2;
            const uint8_t *of[4];
            for (size_t j = 0; j < 4; j++) of[j] = AT(from, (y + j / 2) % n * n + (x + j % 2) % n).c;
            LiePoint o;
            for (int k = 0; k < 8; k++) {
                // Light is added up as light.
                if (k < 3) { float s = 0.f; for (int j = 0; j < 4; j++) { float c = (float)of[j][k] / 255.f; s += c * c; } o.c[k] = byte_of(sqrtf(s / 4.f)); }
                else o.c[k] = (uint8_t)place((double)roundf((float)(of[0][k] + of[1][k] + of[2][k] + of[3][k]) / 4.f));
            }
            next.px.p[i] = o;
        }
        PUSH(m, t.levels, next);
        n = half;
    }
    return t;
}
typedef struct { size_t a, b; float f; } Pair;
static inline Pair pair_of(float x, size_t n) {
    x = over_floor(x) * (float)n - .5f;
    float i = floorf(x);
    int64_t k = i == i ? (int64_t)i : 0;
    return (Pair){round_at(k, (int64_t)n), round_at(k + 1, (int64_t)n), x - i};
}
void lie_at(const LieTile *t, float u, float v, float foot, float out[7]) {
    size_t level = place((double)(log2f(mostf(foot * (float)AT(t->levels, 0).side, 1.f)) + .35f));
    const LieLevel *l = &AT(t->levels, level < t->levels.n ? level : t->levels.n - 1);
    // Its first row is its top.
    Pair x = pair_of(u, l->side), y = pair_of(1.f - v, l->side);
    const uint8_t *a = AT(l->px, y.a * l->side + x.a).c, *b = AT(l->px, y.a * l->side + x.b).c, *c = AT(l->px, y.b * l->side + x.a).c, *d = AT(l->px, y.b * l->side + x.b).c;
    float wa = (1.f - x.f) * (1.f - y.f) / 255.f, wb = x.f * (1.f - y.f) / 255.f, wc = (1.f - x.f) * y.f / 255.f, wd = x.f * y.f / 255.f;
    for (int k = 0; k < 7; k++) out[k] = (float)a[k] * wa + (float)b[k] * wb + (float)c[k] * wc + (float)d[k] * wd;
    EACH(k) out[k] *= out[k];
    out[3] = out[3] * 2.f - 1.004f;
    out[4] = out[4] * 2.f - 1.004f;
}

// ------------------------------------------------------------------ what patterns it has
static inline float wave(V3 p, float wide, uint32_t seed, uint32_t k) { return noise_smooth(mul(p, 1.f / wide), seed + k, LIE_FREE); }
static inline V3 mixed(V3 a, V3 b, float t) { V3 o; EACH(k) o.c[k] = a.c[k] + (b.c[k] - a.c[k]) * t; return o; }
static void dryness(float age, float out[2]) { out[0] = ease(-.02f, .42f, age); out[1] = ease(.05f, .50f, -age); }
void lie_dry(const RCover *of, V3 p, float out[2]) {
    const RCoat *c = &AT(of->coats, 0);
    float wide = (float)c->metres;
    dryness(.45f * wave(p, wide * 47.f, of->seed, 4) + .40f * wave(p, wide * 17.f, of->seed, 3) + .28f * wave(p, wide * 4.1f, of->seed, 2) + .10f * wave(p, wide * .9f, of->seed, 1), out);
    for (int k = 0; k < 2; k++) out[k] *= (float)c->dry;
}
/// What grows, gone over to straw or to deep green.
static V3 aged(V3 c, float much, float age) {
    if (much <= 0.f) return c;
    float d[2];
    dryness(age, d);
    V3 straw = mixed(c, v3(c.c[1] * 1.42f, c.c[1] * 1.12f, c.c[1] * .42f), d[0] * much);
    return mixed(straw, v3(straw.c[0] * .42f, straw.c[1] * .66f, straw.c[2] * .62f), d[1] * much * .75f);
}
/// The rings that drops make on water that stands, one in some squares and nowhere near the middle of each, and the breath of air over
/// it: which way its face leans there.
static inline float of_square(const float at[2], uint32_t seed, float k, float z) { return noise_smooth(v3(at[0] * .731f + k, at[1] * .617f - k, z), seed + 73, LIE_FREE) * 19.7f; }
static V3 ringed(V3 p, uint32_t seed) {
    const float cell = .31f;
    float at[2] = {floorf(p.c[0] / cell), floorf(p.c[1] / cell)}, turn = of_square(at, seed, 0.f, .5f);
    // Each time another falls there, elsewhere.
    float age = over_floor(turn), z = .5f + .377f * floorf(turn);
    float d[2] = {p.c[0] - (at[0] + .22f + .56f * over_floor(of_square(at, seed, 3.1f, z))) * cell, p.c[1] - (at[1] + .22f + .56f * over_floor(of_square(at, seed, 7.7f, z))) * cell};
    float r = mostf(hypotf(d[0], d[1]), 1e-4f), off = (r - age * .055f) / .0075f;
    float high = over_floor(of_square(at, seed, 5.3f, z)) < .45f ? .30f * (1.f - age) * expf(-off * off * .5f) * sinf(off * 2.2f) : 0.f;
    float air[2];
    for (int k = 0; k < 2; k++) air[k] = .022f * noise_smooth(v3(p.c[0] / .19f + (k ? 9.7f : 0.f), p.c[1] / .13f, .4f), seed + 74, LIE_FREE);
    return v3(d[0] / r * high + air[0], d[1] / r * high + air[1], 0.f);
}

// ------------------------------------------------------------------ one of its tiles
/// How much larger the second reading of a tile is: it hides that the first repeats, and is what is seen from far; and the third, of
/// what a mountain's wall is made of.
#define LARGER 7.3f
#define LARGEST (LARGER * LARGER)
/// The least part of a tile the large reading of what grows tells apart.
#define SOFT (1.f / 64.f)
typedef struct { V3 color; float rough, open; V3 lean; } LieRead;

/// How light the large reading is there, of its whole: never its colour, or one red leaf reddens the ground for a pace.
static inline float light_of(const float c[7], const double mean[4]) { return withinf((c[0] + 2.f * c[1] + c[2]) / (float)most(mean[0] + 2. * mean[1] + mean[2], .04), .3f, 2.2f) - 1.f; }
/// From the three sides it is laid from: colour, roughness, openness, and what it adds to the way there.
static LieRead sides(const LieCover *of, size_t i, V3 p, V3 w, float foot) {
    const RCoat *coat = &AT(of->of->coats, i);
    // A blade of grass seven times as long is a stick: of what grows the large reading has the tufts alone.
    float k = 1.f / (float)coat->metres, least_ = coat->dry > 0. ? SOFT : 0.f, much = (float)coat->far;
    // The large reading's relief is for what is far off, where the small one has gone flat.
    float wide = ease(1.f / 700.f, 1.f / 90.f, foot * k);
    V3 tone = {{0.f, 0.f, 0.f}};
    LieRead o = {0};
    EACH(side) if (w.c[side] > 0.f) {
        int a = side ? 0 : 1, b = side == 2 ? 1 : 2;
        // How large it is read, how far along, how much its way counts and how much of it.
        float by[3][4] = {{1.f, (float)side * .31f, 1.f, 1.f}, {1.f / LARGER, (float)side * .17f + .5f, 1.f, .8f * wide}, {1.f / LARGEST, (float)side * .23f + .25f, much, .9f * wide}}, t[3][7];
        for (int j = 0; j < (much > 0.f ? 3 : 2); j++) {
            const float *q = by[j];
            lie_at(&of->tiles[i], p.c[a] * k * q[0] + q[1], p.c[b] * k * q[0] + q[1] * 1.7f, mostf(foot * k * q[0], q[0] < 1.f ? least_ : 0.f), t[j]);
            float g = w.c[side] * q[3];
            o.lean.c[a] += t[j][3] * g * q[2];
            o.lean.c[b] += t[j][4] * g * q[2];
        }
        // The large one lightens and darkens the small one.
        float bright = 1.f + (.18f + .37f * wide) * light_of(t[1], coat->mean.c);
        EACH(c) o.color.c[c] += w.c[side] * t[0][c] * bright;
        if (much > 0.f) EACH(c) tone.c[c] += w.c[side] * withinf(t[2][c] / mostf((float)coat->mean.c[c], .01f), .35f, 1.8f);
        o.rough += w.c[side] * t[0][5];
        o.open += w.c[side] * (t[0][6] + (t[1][6] - t[0][6]) * .45f * wide);
    }
    if (much > 0.f) EACH(c) o.color.c[c] = o.color.c[c] * (1.f + .6f * much * wide * (tone.c[c] - 1.f));
    return o;
}
/// The first tile along the mesh's own UVs; `ways`: where they go.
static LieRead along(const LieCover *of, V2 uv, const V3 ways[2], float foot) {
    const RCoat *coat = &AT(of->of->coats, 0);
    float k = 1.f / (float)coat->metres, u = uv.c[0], v = uv.c[1], near[7], far[7];
    lie_at(&of->tiles[0], u * k, v * k, foot * k, near);
    lie_at(&of->tiles[0], u * k / LARGER + .5f, v * k / LARGER + .3f, foot * k / LARGER, far);
    float by = 1.f + .4f * light_of(far, coat->mean.c);
    return (LieRead){v3(near[0] * by, near[1] * by, near[2] * by), near[5], near[6], add(mul(ways[0], near[3]), mul(ways[1], near[4]))};
}
static LieRead whole_of(const LieCover *of, size_t i) {
    const double *m = AT(of->of->coats, i).mean.c;
    return (LieRead){v3((float)m[0], (float)m[1], (float)m[2]), (float)m[3], AT(of->open, i), v3(0.f, 0.f, 0.f)};
}

// ------------------------------------------------------------------ all of it
LieCover lie_cover(Mem *m, const RCover *of, const LieTile *tiles, size_t n) {
    if (!of->coats.n || n != of->coats.n) give_up("a cover without a tile for each coat");
    LieCover c = {.of = of, .tiles = tiles, .wide = (float)AT(of->coats, 0).metres};
    for (size_t i = 0; i < n; i++) { const LieLevels *l = &tiles[i].levels; PUSH(m, c.open, (float)AT(AT(*l, l->n - 1).px, 0).c[6] / 255.f); }
    return c;
}
/// How deep a place lies: half where it is all closed, minus a half where nothing is over it.
static inline float deep_of(float open) { return .5f - withinf((open - .55f) / .45f, 0.f, 1.f); }
/// How much of a coat lies there. a, b, d: slow patterns, `up` how far it looks up.
static float share_of(const RCover *c, size_t i, V3 p, const float marks[5], float up, float a, float b) {
    const RCoat *k = &AT(c->coats, i);
    uint32_t seed = c->seed, own = (uint32_t)i;
    float ragged = (float)k->ragged, t = ease((float)least(k->up.c[0], k->up.c[1]), (float)most(k->up.c[0], k->up.c[1]), up + ragged * (.10f * a + .12f * b));
    if (k->up.c[0] > k->up.c[1]) t = 1.f - t;
    t = leastf(t + (float)k->low * ease(.25f, .85f, marks[1] + .2f * a), 1.f);
    if (k->height.is) {
        double lo = k->height.v.c[0], hi = k->height.v.c[1];
        float z = p.c[2] + ragged * (float)within(fabs(hi - lo), 1., 30.) * .4f * (a * .5f + b), s = ease((float)least(lo, hi), (float)most(lo, hi) + 1e-3f, z);
        t *= lo > hi ? 1.f - s : s;
    }
    if (k->share < 1.) {
        float wide = (float)k->patch;
        float q = wave(p, wide, seed, 31 + own) + .5f * noise_smooth(mul(p, 3.1f / wide), seed + 41 + own, LIE_FREE);
        // Its edge is as ragged as what grows: clumps by the hand, not one line drawn round it.
        q = q + .42f * noise_smooth(mul(p, 9.7f / wide), seed + 51 + own, LIE_FREE) + .30f * noise_smooth(mul(p, 29.f / wide), seed + 61 + own, LIE_FREE);
        float cut = (.5f - (float)k->share) * 1.3f;
        t *= ease(cut - .30f, cut + .30f, q);
    }
    // No gravel lies on a bank as steep as stones roll down: there the earth it was cut into shows.
    double of[2] = {k->bed * (double)ease(.60f, .80f, up + .08f * b), k->path};
    for (int j = 0; j < 2; j++) if (of[j] > 0. && marks[2 + j] > 0.f) t = mostf(t, (float)of[j] * ease(.30f, .62f, marks[2 + j] + .22f * a + .14f * b));
    return t;
}
void lie_there(const void *of_, V3 p, V3 n, const float marks[5], float foot, bool far, const V2 *uv, const V3 *ways, Lies *out) {
    const LieCover *of = of_;
    const RCover *c = of->of;
    uint32_t seed = c->seed;
    float wide = of->wide, a = wave(p, wide * .9f, seed, 1), b = wave(p, wide * 4.1f, seed, 2), d = wave(p, wide * 17.f, seed, 3);
    V3 w;
    EACH(k) { float x = n.c[k] * n.c[k]; w.c[k] = x * x; }
    float sum = w.c[0] + w.c[1] + w.c[2];
    EACH(k) { float x = w.c[k] / sum; w.c[k] = x < .04f ? 0.f : x; }
    sum = w.c[0] + w.c[1] + w.c[2];
    EACH(k) w.c[k] = w.c[k] / sum;
    LieRead r = uv && !far ? along(of, *uv, ways, foot) : far ? whole_of(of, 0) : sides(of, 0, p, w, foot);
    V3 color = r.color, lean = r.lean;
    float rough = r.rough, open = r.open;
    // Less of the sky's light gets down into a cleft than onto a ridge: without it bark in the shade is one flat brown.
    color = mul(color, .30f + .82f * open);
    // Where it is dry and where it is lush, in patches of ten metres and of a hundred.
    bool dries = false;
    for (size_t i = 0; i < c->coats.n; i++) dries = dries || c->coats.p[i].dry > 0.;
    float age = dries ? .45f * wave(p, wide * 47.f, seed, 4) + .40f * d + .28f * b + .10f * a : 0.f;
    color = aged(color, (float)AT(c->coats, 0).dry, age);
    // Beds, each its own shade, bent a little.
    if (c->bands > 0.) {
        float much = (float)c->bands, q = p.c[2] / (float)c->band + a * .10f + b * .45f;
        float l = noise_smooth(v3(.37f, .61f, q), seed + 11, LIE_FREE) * 1.3f + noise_smooth(v3(.13f, .7f, q * 3.1f), seed + 12, LIE_FREE) * .8f;
        float k = 1.f + much * withinf(l, -1.f, 1.f) * .75f, warm = much * noise_smooth(v3(.9f, .2f, q * .6f), seed + 13, LIE_FREE) * .35f;
        color = v3(color.c[0] * k * (1.f + warm), color.c[1] * k, color.c[2] * k * (1.f - warm));
    }
    // Each stone of a building is of its own shade.
    float own = marks[2] + marks[3] > 0.f ? 0.f : marks[4] - .5f, uneven = (float)c->uneven;
    color = mul(color, mostf(1.f + uneven * (.18f * a + .38f * b + .42f * d + .9f * own), .15f));
    // What water left: long marks down what is steep, in some places and not in others.
    float steep = c->streaks > 0. ? 1.f - ease(.30f, .70f, fabsf(n.c[2])) : 0.f;
    if (steep > 0.f) {
        float much = (float)c->streaks, by[3] = {wide * .55f, wide * .17f, wide * .35f}, l[3];
        EACH(k) l[k] = noise_smooth(v3(p.c[0] / by[k] + a * .25f, p.c[1] / by[k], p.c[2] / (by[k] * 16.f)), seed + 21 + (uint32_t)k, LIE_FREE);
        float some = ease(-.35f, .35f, b * .6f + d * .7f + .1f), dark = ease(.05f, .62f, l[0] + .6f * l[1]) * some * steep * much;
        V3 to;
        EACH(k) to.c[k] = color.c[k] * leastf((float)c->stain.c[k] * 2.6f, 1.f);
        color = mixed(color, to, dark * .85f);
        rough -= .15f * dark;
        float pale = ease(.30f, .75f, l[2]) * ease(0.f, .5f, d - b * .5f) * steep * much;
        EACH(k) to.c[k] = leastf(color.c[k] * 1.5f + .05f, .8f);
        color = mixed(color, to, pale * .45f);
    }
    V3 worn;
    EACH(k) worn.c[k] = leastf(color.c[k] * 1.55f + .02f, .85f);
    color = mixed(color, worn, marks[0] * (float)c->wear * .7f);
    // Dirt is brown, not a shadow.
    const float brown[3] = {.70f, .76f, .83f};
    EACH(k) color.c[k] = color.c[k] * (1.f - brown[k] * marks[1] * (float)c->dirt);
    // What lies over it. A little of how it is broken near by counts for how it faces.
    float up = n.c[2] * .6f + unit(add(n, mul(lean, .5f))).c[2] * .4f;
    for (size_t i = 1; i < c->coats.n; i++) {
        float t = share_of(c, i, p, marks, up, a, b);
        if (t <= .004f) continue;
        // It fills what lies deep first.
        if (!far) t = ease(.30f, .70f, t + deep_of(open) * .55f * (1.f - fabsf(2.f * t - 1.f)));
        if (t <= .004f) continue;
        LieRead o = far ? whole_of(of, i) : sides(of, i, p, w, foot);
        V3 over = aged(o.color, (float)c->coats.p[i].dry, age);
        over = mul(over, mostf(1.f + uneven * (.15f * a + .30f * b + .25f * d), .2f) * (.70f + .30f * o.open));
        color = mixed(color, over, t);
        rough += (o.rough - rough) * t;
        lean = mixed(lean, o.lean, t);
    }
    if (c->wet.is) {
        float z = (float)c->wet.v, k = 1.f - ease(z, z + 1.6f, p.c[2] + .8f * a);
        color = mul(color, 1.f - .5f * k);
        rough += (.28f - rough) * .8f * k;
    }
    if (marks[2] > 0.f) {
        float k = ease(.35f, .95f, marks[2] + .15f * a);
        color = mul(color, 1.f - .45f * k);
        rough += (.30f - rough) * .75f * k;
    }
    float least_ = .12f, rain = c->rain.is ? (float)c->rain.v : 0.f;
    if (rain > 0.f) {
        // What faces the sky is wet through, and a wall down which it runs nearly so; what is rough drinks and darkens.
        float k = leastf(rain * 1.6f, 1.f) * ease(-.55f, .45f, n.c[2] + .25f * a);
        color = mul(color, 1.f - .52f * k * withinf(rough, .2f, 1.f));
        rough += (.24f - rough) * .70f * k;
        // The film on it lies smoother than what it is on, and most where nothing runs off: light then lies in it as one long streak, and
        // not in crumbs.
        float level = ease(.90f, .985f, n.c[2]);
        lean = mul(lean, 1.f - (.38f + .16f * level) * k);
        if (level > 0.f) {
            // It stands in the joints first, then in the hollows, then wide.
            float pool = .80f * wave(p, 2.7f, seed, 71) + .35f * wave(p, .75f, seed, 72);
            float water = ease(0.f, .055f, pool + .62f * deep_of(open) + .5f * marks[1] + 1.5f * (rain - .93f)) * level;
            if (water > 0.f) {
                color = mul(color, 1.f - .45f * water);
                rough += (.035f - rough) * water;
                lean = mixed(lean, ringed(p, seed), water);
                least_ = .12f - .09f * water;
            }
        }
    }
    EACH(k) out->color.c[k] = withinf(color.c[k], .002f, .92f);
    out->rough = withinf(rough, least_, 1.f);
    out->ns = far ? n : unit(add(n, lean));
}
