#include "render/surface.h"

static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
static inline V3 same(float x) { return v3(x, x, x); }

float surface_fresnel(float cos, float ior) {
    float c = leastf(fabsf(cos), 1.f), g2 = ior * ior - 1.f + c * c;
    if (g2 <= 0.f) return 1.f;
    float g = sqrtf(g2), a = (g - c) / (g + c), b = (c * (g + c) - 1.f) / (c * (g - c) + 1.f);
    return leastf(.5f * a * a * (1.f + b * b), 1.f);
}
static inline float five(float x) { x = withinf(1.f - x, 0.f, 1.f); float y = x * x; return y * y * x; }
/// How densely microfacets face `h`.
static inline float facets(V3 h, float a) {
    float q = (h.c[0] * h.c[0] + h.c[1] * h.c[1]) / (a * a) + h.c[2] * h.c[2];
    return 1.f / (PI_F * a * a * q * q);
}
/// Smith's lambda: how much of the way `v` the facets hide.
static inline float hidden(V3 v, float a) {
    float t2 = (v.c[0] * v.c[0] + v.c[1] * v.c[1]) / mostf(v.c[2] * v.c[2], 1e-12f);
    return (sqrtf(1.f + a * a * t2) - 1.f) * .5f;
}
/// A facet as it is seen from `v` (above the surface).
static V3 facet(V3 v, float a, V2 u) {
    V3 s = unit(v3(v.c[0] * a, v.c[1] * a, v.c[2]));
    float phi = u.c[0] * TAU_F, z = (1.f - u.c[1]) * (1.f + s.c[2]) - s.c[2], r = sqrtf(withinf(1.f - z * z, 0.f, 1.f));
    V3 h = add(v3(r * cosf(phi), r * sinf(phi), z), s);
    return unit(v3(h.c[0] * a, h.c[1] * a, mostf(h.c[2], 1e-7f)));
}
/// The chance of `facet` giving `h`.
static float facet_pdf(V3 v, V3 h, float a) { return facets(h, a) * mostf(dot(v, h), 0.f) / ((1.f + hidden(v, a)) * mostf(v.c[2], 1e-7f)); }

static inline V3 back(V3 v, V3 h) { float k = 2.f * dot(v, h); return v3(h.c[0] * k - v.c[0], h.c[1] * k - v.c[1], h.c[2] * k - v.c[2]); }
/// `v` bent through a border facing `h` (on the side of `v`); false where all of it is thrown back.
static bool bent(V3 v, V3 h, float ior, V3 *out) {
    float e = 1.f / ior, c = dot(v, h), k = 1.f - e * e * (1.f - c * c);
    if (k <= 0.f) return false;
    float s = e * c - sqrtf(k);
    *out = v3(h.c[0] * s - v.c[0] * e, h.c[1] * s - v.c[1] * e, h.c[2] * s - v.c[2] * e);
    return true;
}

// ---- what one bounce gives
static float grid(size_t i) { return ((float)i + .5f) / (float)SHINE_SIDE; }
static void seen_from(size_t i, V3 *v, float *a) {
    float cos = grid(i % SHINE_SIDE), rough = (float)(i / SHINE_SIDE) / (float)(SHINE_SIDE - 1);
    *v = v3(sqrtf(1.f - cos * cos), 0.f, cos); *a = mostf(rough * rough, MIRROR);
}
void surface_shine(Shine *out) {
    for (size_t i = 0; i < SHINE_SIDE * SHINE_SIDE; i++) {
        V3 v; float a, all = 0.f, far = 0.f;
        seen_from(i, &v, &a);
        for (uint32_t k = 0; k < 256; k++) {
            V3 h = facet(v, a, (V2){{(float)(bits_round(k) >> 8) / 16777216.f, ((float)k + .5f) / 256.f}}), l = back(v, h);
            if (l.c[2] > 0.f) {
                float g = (1.f + hidden(v, a)) / (1.f + hidden(v, a) + hidden(l, a));
                all += g; far += g * five(dot(v, h));
            }
        }
        out->t[i] = (V2){{(all - far) / 256.f, far / 256.f}};
    }
}
static float lets(V3 v, V3 l, float a, bool on) { return on ? (1.f + hidden(v, a)) / (1.f + hidden(v, a) + hidden(l, a)) : 0.f; }
static void glass_rows(void *of, size_t from, size_t to) {
    GlassTable *g = of;
    for (size_t i = from; i < to; i++) {
        V3 v; float a;
        seen_from(i, &v, &a);
        for (int w = 0; w < 2; w++) {
            float n = w ? 1.f / g->ior : g->ior, sum = -0.f;
            for (uint32_t k = 0; k < 512; k++) {
                V3 h = facet(v, a, (V2){{(float)(bits_round(k) >> 8) / 16777216.f, ((float)k + .5f) / 512.f}}), r = back(v, h), b;
                float f = surface_fresnel(dot(v, h), n), t = bent(v, h, n, &b) ? lets(v, b, a, b.c[2] < 0.f) : 0.f;
                sum += f * lets(v, r, a, r.c[2] > 0.f) + (1.f - f) * t;
            }
            g->t[i].c[w] = sum / 512.f;
        }
    }
}
void surface_glass(GlassTable *out, float ior, unsigned threads) { out->ior = ior; share(SHINE_SIDE * SHINE_SIDE, 16, threads, glass_rows, out); }

/// Read between the table's points.
static inline V2 look(const V2 *t, float cos, float rough) {
    // No less than 0 and under the last: cast as it is. A NaN has no place, and gets the first as the Rust's does.
    float x = withinf(cos * (float)SHINE_SIDE - .5f, 0.f, (float)SHINE_SIDE - 1.001f), y = withinf(rough * (float)(SHINE_SIDE - 1), 0.f, (float)SHINE_SIDE - 1.001f);
    size_t i = x == x ? (size_t)x : 0, j = y == y ? (size_t)y : 0;
    float fi = x - truncf(x), fj = y - truncf(y);
    const V2 *a = t + j * SHINE_SIDE + i, *b = a + SHINE_SIDE;
    V2 o;
    for (int k = 0; k < 2; k++) o.c[k] = mix(mix(a[0].c[k], a[1].c[k], fi), mix(b[0].c[k], b[1].c[k], fi), fj);
    return o;
}
static float keeps(const GlassTable *g, float cos, float rough, float ior) {
    V2 l = look(g->t, cos, rough);
    // Glass inside something else is between the two; the table is for one of them in air.
    return mostf((ior > 1.f) == (g->ior > 1.f) ? l.c[0] : l.c[1], .05f);
}

// ---- the surface
/// The shares of the light each layer deals with, seen from one side; `pick`, the chance of each being sampled: coat, metal, shine,
/// matte, glass.
typedef struct { float coat, metal, shine; V3 matte; float glass, pick[5]; } Shares;

Surface surface_matte(V3 color) { return (Surface){.color = color, .alpha = 1.f, .coat_alpha = 1.f, .ior = 1.5f}; }

static inline float more(float once, float f0) { return 1.f + f0 * (1.f - once) / mostf(once, .05f); }
/// What a shine of `f0` gives back of the light from `cos`, with what the facets throw at each other.
static float gives(const Shine *t, float cos, float alpha, float f0) {
    V2 l = look(t->t, cos, sqrtf(alpha));
    return (f0 * l.c[0] + l.c[1]) * more(l.c[0] + l.c[1], f0);
}

static Shares shares(const Surface *s, const Shine *t, float cos) {
    float coat = s->coat > 0.f ? s->coat * gives(t, cos, s->coat_alpha, .04f) : 0.f, under = 1.f - coat;
    float metal = under * s->metal, rest = under * (1.f - s->metal), glass = rest * s->glass, solid = rest * (1.f - s->glass);
    float shine = s->shine > 0.f ? gives(t, cos, s->alpha, s->shine) : 0.f;
    V3 matte = s->bare ? same(0.f) : mul(s->color, solid * (1.f - shine));
    // The nap takes the place of what is under it, so no light is made: more of it the more it is seen from the side.
    float nap = mostf(mostf(s->sheen.c[0], s->sheen.c[1]), s->sheen.c[2]);
    if (nap > 0.f && !s->bare) {
        float x = withinf(1.f - cos, 0.f, 1.f), k = nap * (.06f + .94f * (x * x * x));
        for (int i = 0; i < 3; i++) matte.c[i] = mix(matte.c[i], s->sheen.c[i] / nap * solid * (1.f - shine), k);
    }
    float w[5] = {coat, metal * mostf(lum(s->color), .05f), solid * shine, lum(matte), glass}, sum = 0.f, all = 0.f;
    for (int i = 0; i < 5; i++) sum += w[i];
    sum = mostf(sum, 1e-6f);
    // Each layer that is there is tried often enough not to be found by luck.
    for (int i = 0; i < 5; i++) { w[i] = w[i] > 0.f ? mostf(w[i] / sum, .1f) : 0.f; all += w[i]; }
    all = mostf(all, 1e-6f);
    Shares o = {s->coat, metal, s->shine > 0.f ? solid : 0.f, matte, glass, {0}};
    for (int i = 0; i < 5; i++) o.pick[i] = w[i] / all;
    return o;
}

void surface_halves(const Surface *f, const Shine *t, float cos, V3 *matte, float *rest) {
    Shares s = shares(f, t, mostf(cos, 1e-4f));
    float coat = s.coat > 0.f ? s.coat * gives(t, cos, f->coat_alpha, .04f) : 0.f, shine = s.shine > 0.f ? s.shine * gives(t, cos, f->alpha, f->shine) : 0.f;
    *matte = s.matte; *rest = coat + s.metal * lum(f->color) + shine + s.glass;
}

/// How a facet of the glass splits light: thrown back, let through. A thin pane has two sides, between which it goes to and fro.
float surface_split(const Surface *s, float cos) {
    if (!s->thin) return surface_fresnel(cos, s->ior);
    float f = surface_fresnel(cos, mostf(s->ior, 1.f / s->ior));
    return 2.f * f / (1.f + f);
}
/// What glass takes the colour of light by, at one of its borders: both together make its colour.
static V3 stain(const Surface *s) { return s->thin ? s->color : v3(sqrtf(s->color.c[0]), sqrtf(s->color.c[1]), sqrtf(s->color.c[2])); }

/// Glass within the same glass, a ring laid in a bottle's wall: there is no border to see, light goes straight on, however rough. Facets have no answer
/// there: any of them bends light by nothing.
static bool level(const Surface *s) { return !s->thin && fabsf(s->ior - 1.f) < 2e-3f; }
static V3 through(const Surface *s, const Shine *t, V3 v, V3 l, const GlassTable *glass, float *pdf) {
    float a = s->alpha, once = 1.f, p, g;
    if (s->thin) { V2 k = look(t->t, v.c[2], sqrtf(a)); once = k.c[0] + k.c[1]; }
    else if (glass) once = keeps(glass, v.c[2], sqrtf(a), s->ior);
    if (level(s)) { *pdf = 0.f; return same(0.f); }
    // A pane blurs what is behind it as it does what it mirrors.
    bool above = l.c[2] > 0.f;
    V3 m = s->thin && !above ? v3(l.c[0], l.c[1], -l.c[2]) : l, c;
    if (above || s->thin) {
        V3 h = unit(add(v, m));
        float d = facets(h, a), f = surface_split(s, dot(v, h));
        p = d / (4.f * v.c[2] * (1.f + hidden(v, a))) * (above ? f : 1.f - f);
        g = (1.f + hidden(v, a)) / (1.f + hidden(v, a) + hidden(m, a));
        c = above ? same(1.f) : stain(s);
    } else {
        // Bent: the facet that takes `v` to `l`.
        V3 h = v3(v.c[0] + l.c[0] * s->ior, v.c[1] + l.c[1] * s->ior, v.c[2] + l.c[2] * s->ior);
        if (h.c[2] < 0.f) h = mul(h, -1.f);
        h = unit(h);
        float cv = dot(v, h), cl = dot(l, h);
        if (cv <= 0.f || cl >= 0.f) { *pdf = 0.f; return same(0.f); }
        float f = surface_fresnel(cv, s->ior), q = cv + s->ior * cl, turn = s->ior * s->ior * -cl / mostf(q * q, 1e-9f);
        p = facet_pdf(v, h, a) * turn * (1.f - f);
        g = (1.f + hidden(v, a)) / (1.f + hidden(v, a) + hidden(l, a));
        c = stain(s);
    }
    *pdf = p;
    return v3(c.c[0] * p * g / once, c.c[1] * p * g / once, c.c[2] * p * g / once);
}

typedef struct { const Shine *t; V3 v, l, h, out; float pdf; } Answer;
static inline void lobe(Answer *o, float alpha, float pick, V3 f, V3 f0, float w) {
    if (pick <= 0.f || alpha < MIRROR) return;
    float d = facets(o->h, alpha), hv = hidden(o->v, alpha), hl = hidden(o->l, alpha);
    V2 n = look(o->t->t, o->v.c[2], sqrtf(alpha));
    float k = w * d / (4.f * o->v.c[2] * (1.f + hv + hl));
    for (int i = 0; i < 3; i++) o->out.c[i] += k * f.c[i] * more(n.c[0] + n.c[1], f0.c[i]);
    o->pdf += pick * d / (4.f * o->v.c[2] * (1.f + hv));
}
static V3 answer(const Surface *f, const Shine *t, const Shares *s, V3 v, V3 l, const GlassTable *glass, float *pdf) {
    Answer o = {.t = t, .v = v, .l = l};
    if (l.c[2] > 0.f) {
        o.h = unit(add(v, l));
        float far = five(withinf(dot(v, o.h), 0.f, 1.f)), k = f->shine;
        lobe(&o, f->coat_alpha, s->pick[0], same(.04f + (1.f - .04f) * far), same(.04f), s->coat);
        V3 c = f->color;
        lobe(&o, f->alpha, s->pick[1], v3(c.c[0] + (1.f - c.c[0]) * far, c.c[1] + (1.f - c.c[1]) * far, c.c[2] + (1.f - c.c[2]) * far), c, s->metal);
        lobe(&o, f->alpha, s->pick[2], same(k + (1.f - k) * far), same(k), s->shine);
        float cos = l.c[2] * .318309886183790671538f * (f->over > 0.f ? 1.f - f->over : 1.f);
        for (int i = 0; i < 3; i++) o.out.c[i] += s->matte.c[i] * cos;
        o.pdf += s->pick[3] * cos;
    }
    if (l.c[2] < 0.f && f->over > 0.f) {
        float cos = -l.c[2] * .318309886183790671538f * f->over;
        for (int i = 0; i < 3; i++) o.out.c[i] += s->matte.c[i] * cos;
        o.pdf += s->pick[3] * cos;
    }
    if (s->pick[4] > 0.f && f->alpha >= MIRROR) {
        float p;
        V3 g = through(f, t, v, l, glass, &p);
        for (int i = 0; i < 3; i++) o.out.c[i] += g.c[i] * s->glass;
        o.pdf += p * s->pick[4];
    }
    *pdf = o.pdf;
    return o.out;
}
V3 surface_answer(const Surface *f, const Shine *t, V3 v, V3 l, const GlassTable *glass, float *pdf) {
    *pdf = 0.f;
    if (v.c[2] <= 0.f || l.c[2] == 0.f) return same(0.f);
    Shares s = shares(f, t, v.c[2]);
    return answer(f, t, &s, v, l, glass, pdf);
}

static bool one_way(V3 way, V3 keep, float k, bool glass, Bounce *out) { *out = (Bounce){.way = way, .keep = mul(keep, k), .glass = glass}; return way.c[2] != 0.f; }

bool surface_bounce(const Surface *f, const Shine *t, V3 v, float pick, V2 u, float side, const GlassTable *glass, Bounce *out) {
    if (v.c[2] <= 0.f) return false;
    Shares s = shares(f, t, v.c[2]);
    int layer = 4;
    for (int i = 0; i < 5; i++) { if (pick < s.pick[i]) { layer = i; break; } pick -= s.pick[i]; }
    float part = s.pick[layer];
    if (part <= 0.f) return false;
    float alpha = layer == 0 ? f->coat_alpha : layer == 3 ? 1.f : f->alpha, w = layer == 0 ? s.coat : layer == 1 ? s.metal : layer == 2 ? s.shine : layer == 3 ? 1.f : s.glass;
    V3 up = v3(0.f, 0.f, 1.f), way;
    if (layer == 4 && level(f)) return one_way(mul(v, -1.f), stain(f), w / part, true, out);
    if (layer == 4 && alpha < MIRROR) {
        if (side < surface_split(f, v.c[2])) return one_way(back(v, up), same(1.f), w / part, true, out);
        if (f->thin) way = mul(v, -1.f); else if (!bent(v, up, f->ior, &way)) return false;
        return one_way(way, stain(f), w / part, true, out);
    }
    if (layer < 3 && alpha < MIRROR) {
        float k = five(v.c[2]);
        V3 c = layer == 0 ? same(.04f) : layer == 1 ? f->color : same(f->shine);
        for (int i = 0; i < 3; i++) c.c[i] = c.c[i] + (1.f - c.c[i]) * k;
        return one_way(back(v, up), c, w / part, false, out);
    }
    if (layer == 3) {
        way = sample_cosine(u);
        if (f->over > 0.f && side < f->over) way.c[2] = -way.c[2];
    } else {
        V3 h = facet(v, alpha, u);
        if (layer < 4 || side < surface_split(f, dot(v, h))) { way = back(v, h); if (way.c[2] <= 0.f) return false; }
        else if (f->thin) { way = back(v, h); if (way.c[2] <= 0.f) return false; way.c[2] = -way.c[2]; }
        else if (!bent(v, h, f->ior, &way) || !(way.c[2] < 0.f)) return false;
    }
    // Of a way along the surface nothing is answered, as `surface_answer` has it.
    float pdf = 0.f;
    V3 got = way.c[2] == 0.f ? same(0.f) : answer(f, t, &s, v, way, glass, &pdf);
    *out = (Bounce){way, mul(got, 1.f / pdf), pdf, alpha, layer == 4};
    return pdf > 0.f;
}

V3 surface_cone(float cos, V2 u) {
    V2 p = sample_disc(u);
    float x = p.c[0], y = p.c[1], r2 = x * x + y * y;
    // `1 - z` first: it is far below what 1 can be told apart from for the sun.
    float down = r2 * (1.f - cos), k = r2 > 0.f ? sqrtf(mostf(down * (2.f - down) / r2, 0.f)) : 0.f;
    return v3(x * k, y * k, 1.f - down);
}
