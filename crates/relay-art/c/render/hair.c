// See hair.h: what one hair does to light, and the rays that meet it.
#include <emmintrin.h>
#include "render/hair.h"
#include "render/in.h"

#define EACH(c) for (int c = 0; c < 3; c++)
#define LN2_F .693147180559945309417232121458f
#define ease hair_ease
#define mix hair_mix
#define IOR 1.55f
/// How much of a colour's strength one hair has of what a head of them is to have.
#define STAIN .84f
#define GLANCE .675f
/// A head's hair shines in two bands: white off the outside of its hairs, nearer the root, and in its own colour from round their inside,
/// nearer the tip. So a hair is as smooth as this, and its scales stand off it by so many degrees.
#define ROUGH .175f
#define SCALES 3.f
/// Light that has been through others, held to what each hair met by itself comes to: how far round a hair goes what went straight through
/// one, radians; how much of a hair's tilt each adds; how much is lost the longer the way; and how much of what goes from hair to hair
/// comes back to where it came from.
#define ROUND 1.3f
#define LEAN .65f
#define LOST .045f
#define BACK .9f
enum { DARKS = 40, SLANTS = 12 };
_Static_assert(DARKS * SLANTS == HAIR_SPREADS, "as many as are told of");

/// A whole power as the Rust's `powi` comes by it.
static inline float power(float x, int n) { float o = 1.f; for (;; x *= x) { if (n & 1) o *= x; n >>= 1; if (!n) return o; } }
static inline float asin_in(float x) { return asinf(withinf(x, -1.f, 1.f)); }

// ------------------------------------------------------------------ its colour
static uint32_t stirred(uint32_t seed, uint32_t i, uint32_t k) {
    uint32_t h = seed * 0x9e3779b1u ^ i * 0x85ebca77u ^ k * 0xc2b2ae3du;
    h = (h ^ h >> 15) * 0x2c1b3c6du;
    h = (h ^ h >> 12) * 0x297a2d39u;
    return h ^ h >> 15;
}
static float luck_at(uint32_t seed, uint32_t i, uint32_t k) { return (float)stirred(seed, i, k) / 4294967296.f; }
/// The same round 0, most often near it.
static float chance(uint32_t seed, uint32_t i, uint32_t k) { return luck_at(seed, i, k) + luck_at(seed, i, k + 101) + luck_at(seed, i, k + 211) - 1.5f; }
HairTint hair_tint(const HairLook *l, uint32_t seed, uint32_t strand, uint32_t lock) {
    float v = l->vary * (.75f * chance(seed, strand, 80) + .75f * chance(seed, lock, 81));
    HairTint t = {.streak = l->streak.is && luck_at(seed, lock, 82) < l->streaks, .bright = expf(v)};
    if (luck_at(seed, strand, 83) < l->gray) t.gray = roundf(mix(.25f + .6f * luck_at(seed, strand, 84), 1.f, l->gray * l->gray) * 255.f) / 255.f;
    return t;
}
static V3 blend(V3 a, V3 b, float t) { return v3(mix(a.c[0], b.c[0], t), mix(a.c[1], b.c[1], t), mix(a.c[2], b.c[2], t)); }
static float lum_of(V3 c) { return .2126f * c.c[0] + .7152f * c.c[1] + .0722f * c.c[2]; }
V3 hair_color(const HairLook *l, const HairTint *own, float u, V3 *glow) {
    V3 c = own->own.is ? own->own.at : l->color;
    if (l->banded > 0.f) {
        // Pale where it leaves the skin, dark in its outer third: of its own colour, whichever that is.
        float k = mix(1.f, mix(1.28f, 1.f, ease((u - .10f) / .40f)) * mix(1.f, .62f, ease((u - .58f) / .30f)), l->banded), y = lum_of(c);
        c = blend(mul(c, k), v3(1.1f * y * k, y * k, .88f * y * k), .35f * l->banded * (1.f - ease(u / .4f)));
    }
    if (l->root.is) c = blend(l->root.at, c, ease((u - .04f) / .42f));
    if (l->tip.is) c = blend(c, l->tip.at, ease((u - .30f) / .62f));
    if (own->tip.is) c = blend(c, own->tip.at, ease((u - .15f) / .75f));
    if (l->streak.is && own->streak) c = blend(c, l->streak.at, .25f + .75f * ease(u / .3f));
    if (own->gray > 0.f) c = blend(c, v3(.52f, .50f, .46f), own->gray);
    // Water fills the gaps light would come back through.
    float k = own->bright * (1.f - .55f * l->wet);
    *glow = l->glow.is ? mul(l->glow.at, l->glows * (own->streak || !l->streak.is ? ease((u - .15f) / .85f) : .12f * ease((u - .5f) / .5f))) : v3(0.f, 0.f, 0.f);
    EACH(i) c.c[i] = withinf(c.c[i] * k, .003f, .95f);
    return c;
}

// ------------------------------------------------------------------ one hair
/// Schlick would be too light at the edge of so thin a thing: the whole of Fresnel.
static float fresnel(float c) {
    c = withinf(c, 0.f, 1.f);
    float s2 = (1.f - c * c) / (IOR * IOR), t = sqrtf(mostf(1.f - s2, 0.f)), a = (IOR * c - t) / (IOR * c + t), b = (c - IOR * t) / (c + IOR * t);
    return (a * a + b * b) / 2.f;
}
/// The first Bessel function's logarithm, whole.
static float log_i0(float x) {
    if (x > 12.f) return x + .5f * (-logf(TAU_F) + logf(1.f / x) + 1.f / (8.f * x));
    float sum = 0.f, x2i = 1.f, fact = 1.f, four = 1.f;
    for (int i = 0; i < 10; i++) { if (i > 1) fact *= (float)i; sum += x2i / (four * fact * fact); x2i *= x * x; four *= 4.f; }
    return logf(sum);
}
static Stray stray_of(float v) { Stray s = {.v = v, .in = 1.f / v}; if (v <= .1f) s.log = logf(1.f / (2.f * v)); else s.sinh = sinhf(1.f / v) * 2.f * v; return s; }
/// How much light goes from one slant to another along a hair that strays so.
static float along(float cos_i, float cos_o, float sin_i, float sin_o, const Stray *s) {
    float a = cos_i * cos_o / s->v, b = sin_i * sin_o / s->v;
    return s->v <= .1f ? expf(log_i0(a) - b - s->in + LN2_F + s->log) : expf(-b) * expf(log_i0(a)) / s->sinh;
}
static float whole_to(float x, float s) { return 1.f / (1.f + expf(-x / s)); }
/// How much light goes round a hair by an angle from where it would.
static float about(const Lobes *l, float x) { float e = expf(-fabsf(x) / l->s); return e / (l->s * (1.f + e) * (1.f + e)) / l->all; }
static float in_turn(float x) { while (x > PI_F) x -= TAU_F; while (x < -PI_F) x += TAU_F; return x; }
/// How far round a ray comes out that was turned back `p` times in it.
static float round_by(int p, float into, float within) { return 2.f * (float)p * within - 2.f * into + (float)p * PI_F; }

static Lobes lobes_of(float rough, float uneven) {
    float v = .726f * rough + .812f * rough * rough + 3.7f * power(rough, 20), v0 = v * v;
    Lobes l = {.v = {stray_of(v0), stray_of(.25f * v0), stray_of(4.f * v0), stray_of(4.f * v0)}, .glance = 1.f, .round = 1.f};
    l.s = mostf(sqrtf(PI_F / 8.f) * (.265f * uneven + 1.194f * uneven * uneven + 5.372f * power(uneven, 22)), .01f);
    // The scales on a hair stand off it, toward the tip.
    l.tilt[0][0] = sinf(to_radians(SCALES)); l.tilt[0][1] = cosf(to_radians(SCALES));
    for (int i = 1; i < 3; i++) { float a = l.tilt[i - 1][0], b = l.tilt[i - 1][1]; l.tilt[i][0] = 2.f * b * a; l.tilt[i][1] = b * b - a * a; }
    l.low = whole_to(-PI_F, l.s);
    l.all = whole_to(PI_F, l.s) - l.low;
    return l;
}
/// Of the light a hair met at `h` gives: how much by its outside, through it, and back round its inside, and the rest.
typedef struct { V3 of[4]; float into, within; } Shares;
static Shares shares(const Lobes *l, float cos_o, float sin_o, float h, V3 dark) {
    float cos_g = sqrtf(mostf(1.f - h * h, 0.f)), sin_t = sin_o / IOR, cos_t = sqrtf(mostf(1.f - sin_t * sin_t, 0.f));
    float e = sqrtf(mostf(IOR * IOR - sin_o * sin_o, 0.f)) / mostf(cos_o, 1e-4f), sin_gt = withinf(h / e, -1.f, 1.f), cos_gt = sqrtf(mostf(1.f - sin_gt * sin_gt, 0.f));
    float f = fresnel(cos_o * cos_g), off = f * l->glance;
    Shares s = {.of = {v3(off, off, off)}, .into = asin_in(h), .within = asinf(sin_gt)};
    EACH(k) {
        float go = expf(-dark.c[k] * 2.f * cos_gt / mostf(cos_t, 1e-4f)), a1 = (1.f - off) * (1.f - f) * go, a2 = a1 * go * f;
        s.of[1].c[k] = a1;
        s.of[2].c[k] = a2;
        s.of[3].c[k] = a2 * f * go / mostf(1.f - go * f, 1e-4f);
    }
    return s;
}
/// The slant light comes out at for each part, by its scales.
static void slanted(const Lobes *l, int p, float sin_o, float cos_o, float *s, float *c) {
    const float (*t)[2] = l->tilt;
    switch (p) {
        case 0: *s = sin_o * t[1][1] - cos_o * t[1][0]; *c = fabsf(cos_o * t[1][1] + sin_o * t[1][0]); break;
        case 1: *s = sin_o * t[0][1] + cos_o * t[0][0]; *c = fabsf(cos_o * t[0][1] - sin_o * t[0][0]); break;
        case 2: *s = sin_o * t[2][1] + cos_o * t[2][0]; *c = fabsf(cos_o * t[2][1] - sin_o * t[2][0]); break;
        default: *s = sin_o; *c = fabsf(cos_o);
    }
}
/// How much of the light from `i` a hair sends to `o`, both seen from it with its own way first; its slant is in it. `more`: how much
/// further than its own it strays, for light that has been through others.
static V3 sends(const Lobes *l, V3 o, V3 i, float h, V3 dark, float more) {
    float sin_o = withinf(o.c[0], -1.f, 1.f), sin_i = withinf(i.c[0], -1.f, 1.f), cos_o = sqrtf(1.f - sin_o * sin_o), cos_i = sqrtf(1.f - sin_i * sin_i);
    float phi = atan2f(i.c[2], i.c[1]) - atan2f(o.c[2], o.c[1]);
    Shares ap = shares(l, cos_o, sin_o, h, dark);
    V3 out = {0};
    for (int p = 0; p < 4; p++) {
        float s, c;
        slanted(l, p, sin_o, cos_o, &s, &c);
        Stray v = more == 0.f ? l->v[p] : stray_of(l->v[p].v + more);
        float m = along(cos_i, c, sin_i, s, &v), n = p < 3 ? about(l, in_turn(phi - round_by(p, ap.into, ap.within))) : 1.f / TAU_F;
        EACH(k) out.c[k] += m * ap.of[p].c[k] * n;
    }
    return out;
}
/// A way light goes on from it, and what of it does, for the chance it had.
static V3 goes_on(const Lobes *l, V3 o, float h, V3 dark, float pick, V3 u, V3 *keep) {
    float sin_o = withinf(o.c[0], -1.f, 1.f), cos_o = sqrtf(1.f - sin_o * sin_o), w[4], sum = 0.f, s, c;
    Shares ap = shares(l, cos_o, sin_o, h, dark);
    for (int k = 0; k < 4; k++) { w[k] = lum(ap.of[k]); sum += w[k]; }
    sum = mostf(sum, 1e-9f);
    float x = pick * sum;
    int p = 3;
    for (int k = 0; k < 4; k++) { if (x < w[k]) { p = k; break; } x -= w[k]; }
    slanted(l, p, sin_o, cos_o, &s, &c);
    float v = l->v[p].v, u0 = mostf(u.c[0], 1e-5f), cos_t = 1.f + v * logf(u0 + (1.f - u0) * expf(-2.f / v)), sin_t = sqrtf(mostf(1.f - cos_t * cos_t, 0.f));
    float sin_i = withinf(-cos_t * s + sin_t * cosf(TAU_F * u.c[1]) * c, -1.f, 1.f), cos_i = sqrtf(1.f - sin_i * sin_i), dphi;
    if (p < 3) dphi = round_by(p, ap.into, ap.within) + withinf(-l->s * logf(1.f / withinf(u.c[2] * l->all + l->low, 1e-6f, 1.f - 1e-6f) - 1.f), -PI_F, PI_F);
    else dphi = TAU_F * u.c[2];
    float phi = atan2f(o.c[2], o.c[1]) + dphi, pdf = 0.f;
    // All its parts could have sent it there.
    V3 f = {0};
    for (int q = 0; q < 4; q++) {
        slanted(l, q, sin_o, cos_o, &s, &c);
        float m = along(cos_i, c, sin_i, s, &l->v[q]), n = q < 3 ? about(l, in_turn(dphi - round_by(q, ap.into, ap.within))) : 1.f / TAU_F;
        EACH(k) f.c[k] += m * n * ap.of[q].c[k];
        pdf += m * n * w[q] / sum;
    }
    *keep = v3(0.f, 0.f, 0.f);
    if (pdf > 1e-9f) EACH(k) keep->c[k] = f.c[k] / pdf;
    return v3(sin_i, cos_i * cosf(phi), cos_i * sinf(phi));
}
/// How a hair so dark, met at so much of a slant, spreads light: the mean over all of its width.
static Spread spread_of(const Lobes *l, float dark, float sin_o) {
    float cos_o = sqrtf(1.f - sin_o * sin_o);
    Spread o = {0};
    for (int i = 0; i < 32; i++) {
        Shares ap = shares(l, cos_o, sin_o, ((float)i + .5f) / 32.f * 2.f - 1.f, v3(dark, dark, dark));
        for (int p = 0; p < 4; p++) {
            // What comes out within a quarter turn of where it was seen from goes back.
            float near = .5f, a = ap.of[p].c[0];
            if (p < 3) {
                float mid = in_turn(round_by(p, ap.into, ap.within));
                near = 0.f;
                for (int t = -1; t < 2; t++) near += (whole_to(withinf(PI_F / 2.f - mid + (float)t * TAU_F, -PI_F, PI_F), l->s) - whole_to(withinf(-PI_F / 2.f - mid + (float)t * TAU_F, -PI_F, PI_F), l->s)) / l->all;
                near = withinf(near, 0.f, 1.f);
            }
            float b = a * near / 32.f, f = a * (1.f - near) / 32.f;
            o.on += f;
            o.back += b;
            if (p != 1) { o.far += f; o.far_wide += f * l->v[p].v; }
        }
    }
    o.far_wide /= mostf(o.far, 1e-6f);
    o.far /= mostf(o.on, 1e-6f);
    return o;
}
static void spreads(void *of, size_t from, size_t to) {
    HairKind *k = of;
    for (size_t i = from; i < to; i++) {
        float x = (float)(i % DARKS) / (float)DARKS;
        k->table[i] = spread_of(&k->lobes, 3.f * x * x / (1.f - x), sinf((float)(i / DARKS) / (float)(SLANTS - 1) * 1.45f));
    }
}
/// How dark a hair is within for a mass of such hair to be seen in a colour (Chiang 2016) is reckoned by this. A head's hair is no mass:
/// light comes through it and shines on it, and a colour picked from a picture has that in it. So dark hair is darker. Hair with few
/// others behind it, a brow or a beard, has to be as dark by itself.
static float darkens(float b, float thin) { return (5.969f - .215f * b + 2.532f * b * b - 10.73f * power(b, 3) + 5.574f * power(b, 4) + .245f * power(b, 5)) / sqrtf(mix(1.f, 2.8f, thin)); }
/// Where little light gets, it has been through more hairs and is stained by each: so that hair is of its colour in the mean, and not
/// mustard in its shade, one hair has a little less of it.
static V3 darkness(V3 c, float by) {
    float l = mostf(lum(c), 1e-6f), less = .6f + .4f * l;
    EACH(k) { float x = logf(withinf(powf(mostf(c.c[k], 0.f) / l, STAIN) * l * less, .002f, .985f)) / by; c.c[k] = x * x; }
    return c;
}
HairKind hair_kind(Mem *m, const HairLook *l, float thin, unsigned threads) {
    float shine = mostf(l->shine, .05f), rough = withinf(ROUGH / powf(shine, .6f) * (1.f - .45f * l->wet), .08f, .7f), uneven = withinf(.32f * (1.f - .45f * l->wet), .12f, .6f);
    HairKind k = {.look = *l, .thin = thin, .lobes = lobes_of(rough, uneven), .darkens = darkens(uneven, thin)};
    k.lobes.round = uneven;
    // As much as all of it, and light brown hair is grey wherever it is lit.
    k.lobes.glance = withinf(mix(GLANCE * l->shine, 1.f, l->wet), 0.f, 1.f);
    struct { Spread *p; size_t n, cap; } table = {0};
    SIZED(m, table, DARKS * SLANTS);
    k.table = table.p;
    share(table.n, 8, threads, spreads, &k);
    return k;
}
static Spread spread_at(const HairKind *k, float dark, float sin) {
    // The one that goes with 3 x x / (1 - x).
    float x = (sqrtf(dark * dark + 12.f * dark) - dark) / 6.f * (float)DARKS, y = asinf(leastf(fabsf(sin), 1.f)) / 1.45f * (float)(SLANTS - 1);
    size_t i = place((double)x), j = place((double)y);
    if (i > DARKS - 2) i = DARKS - 2;
    if (j > SLANTS - 2) j = SLANTS - 2;
    float u = leastf(x - (float)i, 1.f), v = leastf(y - (float)j, 1.f);
    const Spread *a = &k->table[j * DARKS + i], *b = a + DARKS;
    #define ONE(f) mix(mix(a[0].f, a[1].f, u), mix(b[0].f, b[1].f, u), v)
    return (Spread){ONE(on), ONE(back), ONE(far), ONE(far_wide)};
    #undef ONE
}
/// What each hair leaves of the light on its way to what lies under it. Half as strongly stained as it goes on in hair, or a scalp under
/// brown hair would glow like a coal.
V3 hair_under(const HairKind *k, V3 color) {
    V3 dark = darkness(color, k->darkens), on;
    EACH(c) on.c[c] = spread_at(k, dark.c[c], .2f).on;
    float l = lum(on);
    EACH(c) on.c[c] = .92f * mix(on.c[c], l, .5f);
    return on;
}

// ------------------------------------------------------------------ how many there are on a way
static inline size_t cell_of(float x, size_t n) { return !(x > 0.f) ? 0 : x >= (float)n ? n - 1 : (size_t)(int32_t)x; }
static float openness(const HairGrid *g, V3 p) {
    size_t c[3];
    EACH(k) c[k] = cell_of((p.c[k] - g->lo.c[k]) / g->cell, g->n[k]);
    return AT(g->open, (c[2] * g->n[1] + c[1]) * g->n[0] + c[0]);
}
static inline float part_of(float x) { return x - truncf(x); }
/// How many hairs a ray goes through, up to a distance; `luck` where in the first cell it is looked.
static float through(const HairGrid *g, V3 o, V3 d, float far, float luck) {
    float a = 0.f, b = far;
    EACH(k) {
        float i = 1.f / d.c[k], x = (g->lo.c[k] - o.c[k]) * i, y = (g->lo.c[k] + (float)g->n[k] * g->cell - o.c[k]) * i;
        a = mostf(a, leastf(x, y));
        b = leastf(b, mostf(x, y));
    }
    if (!(a < b)) return 0.f;
    float step = g->cell, t = a + step * luck, sum = 0.f, per = 1.f / g->cell;
    // Looked at a little aside, another way each time, so that its cells do not show.
    o = v3(o.c[0] + (part_of(luck * 17.31f) - .5f) * step, o.c[1] + (part_of(luck * 43.73f) - .5f) * step, o.c[2] + (part_of(luck * 97.13f) - .5f) * step);
    const HairCell *at = SPAN(g->at, 0, g->n[0] * g->n[1] * g->n[2]);
    while (t < b) {
        size_t c[3];
        EACH(k) c[k] = cell_of((o.c[k] + d.c[k] * t - g->lo.c[k]) * per, g->n[k]);
        const HairCell *e = &at[(c[2] * g->n[1] + c[1]) * g->n[0] + c[0]];
        if (e->shade > 0.f) {
            float s = d.c[0] * e->way[0] + d.c[1] * e->way[1] + d.c[2] * e->way[2];
            sum += e->shade * sqrtf(mostf(1.f - s * s, 0.f));
            // Past this nothing is left of the light.
            if (sum * step > 40.f) break;
            t += step;
        } else t += step * mostf(e->way[0], 1.f);
    }
    return sum * step;
}
float hair_many(const void *of, V3 o, V3 d, float far, float luck, float own) { const Hair *h = of; return mostf(through(&h->grid, o, d, far, luck) - own / h->grid.cell, 0.f); }

// ------------------------------------------------------------------ the strands a ray meets
/// Given each strand met: lane `l` of a pack, how far off, how far along the part and to which side; says how far to look on.
typedef float (*Meets)(void *of, const HairPack *p, int l, float t, float s, float h);
static inline __m128 lane(const float x[4]) { return _mm_load_ps(x); }
/// All between two distances, nearest or not, until `more` says no.
static inline __attribute__((always_inline)) void walk(const Hair *h, V3 o, V3 d, float least_, float far, Meets more, void *of) {
    float inv[3];
    EACH(k) inv[k] = 1.f / (fabsf(d.c[k]) < 1e-12f ? copysignf(1e-12f, d.c[k]) : d.c[k]);
    // Two ways across the ray: a strand is met where it passes it by less than its width.
    V3 u = unit(cross(d, fabsf(d.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), v = cross(d, u);
    __m128 none = _mm_setzero_ps(), one = _mm_set1_ps(1.f), first = _mm_set1_ps(least_), from[3], by[3];
    EACH(k) { from[k] = _mm_set1_ps(o.c[k]); by[k] = _mm_set1_ps(inv[k]); }
    struct { uint32_t at; float near; } stack[96];
    stack[0].at = 0; stack[0].near = 0.f;
    size_t n = 1;
    while (n > 0) {
        n--;
        uint32_t at = stack[n].at;
        if (stack[n].near > far) continue;
        if (at & HAIR_LEAF) {
            const HairPack *p = &AT(h->packs, at & ~HAIR_LEAF);
            __m128 pa[3], pb[3];
            EACH(k) { pa[k] = lane(p->a[k]) - from[k]; pb[k] = lane(p->b[k]) - from[k]; }
            #define ON(e, w) (e[0] * _mm_set1_ps(w.c[0]) + e[1] * _mm_set1_ps(w.c[1]) + e[2] * _mm_set1_ps(w.c[2]))
            __m128 ax = ON(pa, u), ay = ON(pa, v), az = ON(pa, d), ex = ON(pb, u) - ax, ey = ON(pb, v) - ay, bz = ON(pb, d), r = lane(p->r);
            #undef ON
            __m128 s = _mm_xor_ps(ax * ex + ay * ey, _mm_set1_ps(-0.f)) / (ex * ex + ey * ey + _mm_set1_ps(1e-20f));
            s = _mm_min_ps(_mm_max_ps(s, none), one);
            __m128 x = ax + ex * s, y = ay + ey * s, dist = x * x + y * y, z = az + (bz - az) * s;
            int hit = _mm_movemask_ps(_mm_and_ps(_mm_cmplt_ps(dist, r * r), _mm_and_ps(_mm_cmpgt_ps(z, first), _mm_cmplt_ps(z, _mm_set1_ps(far)))));
            if (!hit) continue;
            float zs[4], ss[4], ds[4], side[4];
            _mm_storeu_ps(zs, z); _mm_storeu_ps(ss, s); _mm_storeu_ps(ds, dist); _mm_storeu_ps(side, ax * ey - ay * ex);
            for (int l = 0; l < 4; l++) if (hit >> l & 1 && zs[l] < far && p->id[l] != HAIR_NONE) {
                far = more(of, p, l, zs[l], ss[l], sqrtf(ds[l]) / p->r[l] * (side[l] == side[l] ? copysignf(1.f, side[l]) : side[l]));
                if (far <= least_) return;
            }
            continue;
        }
        const HairNode *e = &AT(h->nodes, at);
        __m128 a = first, b = _mm_set1_ps(far);
        EACH(k) {
            bool back = signbit(d.c[k]);
            a = _mm_max_ps((lane(back ? e->hi[k] : e->lo[k]) - from[k]) * by[k], a);
            b = _mm_min_ps((lane(back ? e->lo[k] : e->hi[k]) - from[k]) * by[k], b);
        }
        int in = _mm_movemask_ps(_mm_cmple_ps(a, b));
        float as[4];
        _mm_storeu_ps(as, a);
        size_t start = n;
        for (int l = 0; l < 4; l++) if (in >> l & 1 && e->to[l] != HAIR_NONE) { SPOT(stack, n).at = e->to[l]; stack[n].near = as[l]; n++; }
        // The nearest last, so that it is looked at first.
        for (size_t i = start + 1; i < n; i++) for (size_t j = i; j > start && stack[j - 1].near < stack[j].near; j--) { __auto_type t = stack[j]; stack[j] = stack[j - 1]; stack[j - 1] = t; }
    }
}
typedef struct { const HairPack *p; int l; float t, s, h; } Nearest;
static float nearer(void *of, const HairPack *p, int l, float t, float s, float h) { *(Nearest *)of = (Nearest){p, l, t, s, h}; return t; }
static float along_of(uint32_t id) { return (float)(id & ((1u << HAIR_ALONG) - 1)) / 4095.f; }
bool hair_first(const void *of, V3 o, V3 d, float near, float far, HairMet *out) {
    Nearest b = {0};
    walk(of, o, d, near, far, nearer, &b);
    if (!b.p) return false;
    const HairPack *p = b.p;
    *out = (HairMet){b.t, p->id[b.l] >> HAIR_ALONG, along_of(p->id[b.l]) + b.s * p->span[b.l], withinf(b.h, -.999f, .999f), unit(lerp(scene_unpacked(p->ways[0][b.l]), scene_unpacked(p->ways[1][b.l]), b.s)), p->r[b.l]};
    return true;
}
typedef struct { const Hair *h; V3 left; float far; uint32_t last; } Left;
static float shades(void *of, const HairPack *p, int l, float t, float s, float side) {
    (void)t; (void)s; (void)side;
    Left *a = of;
    uint32_t id = p->id[l] >> HAIR_ALONG;
    // Two parts of one strand where they join are one.
    if (id != a->last) {
        a->last = id;
        if (a->h->exact) a->left = v3(0.f, 0.f, 0.f);
        else {
            const HairOwn *own = &AT(a->h->own, id);
            const HairKind *kind = &AT(a->h->kinds, own->groom);
            V3 glow, on = hair_under(kind, hair_color(&kind->look, &own->tint, along_of(p->id[l]), &glow));
            EACH(k) a->left.c[k] *= on.c[k];
        }
    }
    if (mostf(mostf(a->left.c[0], a->left.c[1]), a->left.c[2]) < 4e-3f) { a->left = v3(0.f, 0.f, 0.f); return -1.f; }
    return a->far;
}
/// What is left of light that goes to a place that is no hair: each strand on its way keeps some and stains it.
V3 hair_shade(const void *of, V3 o, V3 d, float far) {
    const Hair *h = of;
    Left a = {h, v3(1.f, 1.f, 1.f), far, HAIR_NONE};
    // Strips are in the way themselves.
    if (!h->packs.n) return a.left;
    // Where no one strand's shadow shows any more, how many there are is enough; and most ways meet none.
    if (!h->exact) {
        float n = through(&h->grid, o, d, far, .5f);
        if (n <= 0.f) return a.left;
        if (n > 7.f) { EACH(k) a.left.c[k] = expf(-n * (1.f - h->under.c[k])); return a.left; }
    }
    walk(h, o, d, 1e-5f, far, shades, &a);
    return a.left;
}

// ------------------------------------------------------------------ a strand where a ray met it
/// `axes`: its own way, a side of it toward the eye, and the other; `v`: the way to where it is seen from, by them.
typedef struct { const HairKind *kind; V3 dark, axes[3], v; float h, open; } Strand;
_Static_assert(sizeof(Strand) <= sizeof((HairStrand){0}.own), "a strand has no room in what the scene keeps of it");
static inline const Strand *own_of(const HairStrand *s) { return (const Strand *)(const void *)s->own; }
void hair_met(const void *of, const HairMet *m, const HairShown *on, V3 at, V3 d, HairStrand *out) {
    const Hair *h = of;
    Strand *s = (Strand *)(void *)out->own;
    if (on) {
        s->kind = &AT(h->kinds, on->kind);
        EACH(k) out->color.c[k] = withinf(on->color.c[k], .003f, .95f);
        out->glow = on->glow;
    } else {
        const HairOwn *own = &AT(h->own, m->strand);
        s->kind = &AT(h->kinds, own->groom);
        out->color = hair_color(&s->kind->look, &own->tint, m->along, &out->glow);
    }
    V3 o = mul(d, -1.f), side = unit(sub(o, mul(m->way, dot(o, m->way))));
    if (len(side) < .5f) side = unit(cross(m->way, v3(.31f, .7f, .64f)));
    s->axes[0] = m->way; s->axes[1] = out->facing = side; s->axes[2] = cross(m->way, side);
    EACH(k) s->v.c[k] = dot(o, s->axes[k]);
    s->dark = darkness(out->color, s->kind->darkens);
    s->h = m->h;
    s->open = openness(&h->grid, at);
}
/// A mean over how many were met, less what met none.
static float met_of(float x) { return x < 1e-3f ? 1.f : x / (1.f - expf(-x)); }
/// What of the light from a way it sends to the eye, `n` other hairs before it on that way; `u` for what is left to luck.
V3 hair_answer(const void *of, const HairStrand *strand, V3 way, float n, float u) {
    const Strand *a = own_of(strand);
    const Lobes *l = &a->kind->lobes;
    V3 i, out = {0};
    EACH(k) i.c[k] = dot(way, a->axes[k]);
    if (((const Hair *)of)->exact) return sends(l, a->v, i, a->h, a->dark, 0.f);
    // So much of it comes straight, met by no other.
    float clear = expf(-n);
    if (clear > 1e-3f) out = mul(sends(l, a->v, i, a->h, a->dark, 0.f), clear);
    // Each hair on its way sent on a part of the rest, a little aslant, from all over the half it came from.
    float into = asin_in(i.c[0]), slant = sinf((into - asin_in(a->v.c[0])) / 2.f);
    Spread s[3];
    V3 scattered;
    EACH(k) {
        s[k] = spread_at(a->kind, a->dark.c[k], slant);
        scattered.c[k] = mostf(expf(-n * (1.f - s[k].on) - LOST * n * n / (n + 6.f)) - clear, 0.f);
    }
    if (mostf(mostf(scattered.c[0], scattered.c[1]), scattered.c[2]) > 1e-4f) {
        // One at the least, of what comes here at all. Through each it goes nearly straight on, along and round it; one that threw it off
        // its outside or round its inside sent it anywhere. Luck says whether there was such a one, and how it lies.
        float many = met_of(n * s[1].on), thrown = many * s[1].far, some = 1.f - expf(-thrown), through_ = many * l->v[1].v, wide_ = through_, round;
        if (u < some) { wide_ = through_ + met_of(thrown) * s[1].far_wide; round = PI_F; u = u / some; } else { round = leastf(PI_F, ROUND * sqrtf(many)); u = (u - some) / (1.f - some); }
        float turn = (u - .5f) * round, sin = sinf(turn), cos = cosf(turn);
        // Each it went through turned it a little toward the tip, all of them the same way.
        float lean = into + many * l->tilt[0][0] * LEAN, less = mostf(cosf(lean), 0.f) / sqrtf(mostf(1.f - i.c[0] * i.c[0], 1e-6f));
        V3 f = sends(l, a->v, v3(sinf(lean), (i.c[1] * cos - i.c[2] * sin) * less, (i.c[1] * sin + i.c[2] * cos) * less), a->h, a->dark, leastf(wide_, 2.f));
        EACH(k) out.c[k] += scattered.c[k] * f.c[k] * 1.1f;
    }
    // And what goes from hair to hair until it finds the way out, by then from everywhere: as in any dense stuff, its numbers fitted to what
    // each hair met by itself comes to.
    float cos_i = sqrtf(mostf(1.f - i.c[0] * i.c[0], 0.f));
    float back = 1.f + BACK * (i.c[1] * a->v.c[1] + i.c[2] * a->v.c[2]) / mostf(cos_i * sqrtf(mostf(1.f - a->v.c[0] * a->v.c[0], 0.f)), 1e-4f);
    EACH(k) {
        float all = leastf(s[k].on + s[k].back, .995f), less = sqrtf(2.f * (1.f - all)), deep = leastf(less * n, 30.f);
        float there = 1.f / (coshf(deep) + .155f * n * (deep > 1e-3f ? sinhf(deep) / deep : 1.f)), again = 1.f / (1.f - all * (1.f - a->open)) - 1.f;
        out.c[k] += there * power(all, 3) * again * back * .34f * cos_i / (PI_F * PI_F);
    }
    return out;
}
void hair_bounce(const void *of, const HairStrand *strand, float pick, V3 u, V3 *way, V3 *keep) {
    (void)of;
    const Strand *a = own_of(strand);
    V3 i = goes_on(&a->kind->lobes, a->v, a->h, a->dark, pick, u, keep);
    *way = add(add(mul(a->axes[0], i.c[0]), mul(a->axes[1], i.c[1])), mul(a->axes[2], i.c[2]));
}
/// What each hair on a way leaves of the light, as a power.
V3 hair_leaves(const void *of, const HairStrand *strand) {
    (void)of;
    const Strand *a = own_of(strand);
    V3 o;
    EACH(k) o.c[k] = spread_at(a->kind, a->dark.c[k], .2f).on - 1.f;
    return o;
}
SceneHair hair_hooks(const Hair *h) { return (SceneHair){h, h->exact, hair_first, hair_met, hair_many, hair_shade, hair_answer, hair_bounce, hair_leaves}; }
