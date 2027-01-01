#include "render/in.h"
#include "render/material.h"

float material_to_linear(float c) { return c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); }
float material_to_srgb(float c) { return c <= .0031308f ? c * 12.92f : 1.055f * powf(c, 1.f / 2.4f) - .055f; }
void material_linear(Linear *out) { for (int i = 0; i < 256; i++) out->t[i] = material_to_linear((float)i / 255.f); }

MatLaid material_laid(const Picture *of, float scale) { return (MatLaid){of, {{scale, 0.f, 0.f}, {0.f, scale, 0.f}}, false}; }

/// Two neighbours on a side of `n` pixels that goes round, and how far between them.
typedef struct { size_t a, b; float f; } Between;
static inline Between between(float x, size_t n) {
    x = over_floor(x) * (float)n - .5f;
    float i = floorf(x);
    // From -1 to n; a NaN is at none, and gets the first as the Rust's does.
    int64_t at = i == i ? (int64_t)i : 0, many = (int64_t)n;
    return (Between){(size_t)(at < 0 ? at + many : at >= many ? at - many : at), (size_t)(at + 1 >= many ? at + 1 - many : at + 1), x - i};
}
/// Between the four nearest points, repeated past the edges. `v` counts up, as in recipes. `l`: colours, else plain numbers.
static inline void look(const Picture *p, float u, float v, const Linear *l, float out[4]) {
    Between x = between(u, p->wide), y = between(1.f - v, p->high);
    const Rgba q[4] = {picture_dot(p, x.a, y.a), picture_dot(p, x.b, y.a), picture_dot(p, x.a, y.b), picture_dot(p, x.b, y.b)};
    for (int k = 0; k < 4; k++) {
        float c[4];
        for (int i = 0; i < 4; i++) c[i] = l && k < 3 ? l->t[q[i].c[k]] : (float)q[i].c[k] / 255.f;
        out[k] = (c[0] * (1.f - x.f) + c[1] * x.f) * (1.f - y.f) + (c[2] * (1.f - x.f) + c[3] * x.f) * y.f;
    }
}
static inline void laid_at(const MatLaid *a, V2 uv, const Linear *l, float out[4]) {
    float u = uv.c[0], v = 1.f - uv.c[1];
    if (a->hard) {
        const float x = a->by[0][0] * u + a->by[0][1] * v + a->by[0][2], y = a->by[1][0] * u + a->by[1][1] * v + a->by[1][2];
        const size_t i = place((double)(over_floor(x) * (float)a->of->wide)), j = place((double)(over_floor(y) * (float)a->of->high));
        const Rgba q = picture_dot(a->of, i < a->of->wide ? i : a->of->wide - 1, j < a->of->high ? j : a->of->high - 1);
        for (int k = 0; k < 4; k++) out[k] = l && k < 3 ? l->t[q.c[k]] : (float)q.c[k] / 255.f;
        return;
    }
    look(a->of, a->by[0][0] * u + a->by[0][1] * v + a->by[0][2], 1.f - (a->by[1][0] * u + a->by[1][1] * v + a->by[1][2]), l, out);
}

V3 material_mean(const Linear *l, const Picture *p) {
    size_t n = p->wide * p->high, step;
    if (n < 1) n = 1;
    step = n / 4096 > 1 ? n / 4096 : 1;
    double s[3] = {0}, count = 0.;
    // Not each at the same place of its stretch: of a picture as wide as a power of two those are a few columns, and what is between
    // them is missed.
    for (size_t k = 0; k < n / step; k++) {
        const size_t i = k * step + k * 7919 % step;
        const Rgba c = picture_dot(p, i % p->wide, i / p->wide);
        for (int j = 0; j < 3; j++) s[j] += (double)l->t[c.c[j]];
        count += 1.;
    }
    return v3((float)(s[0] / count), (float)(s[1] / count), (float)(s[2] / count));
}

Material material_plain(void) {
    return (Material){.name = "", .color = v3(.6f, .6f, .6f), .alpha = 1.f, .rough = .5f, .coat_rough = .04f, .ior = 1.5f, .shine = 1.f, .dye = v3(1.f, 1.f, 1.f), .strips.kind = HAIR_NONE};
}
void material_ready(Mem *m, Material *a, unsigned threads) {
    if (!(a->glass > 0.f && a->rough > .03f && !a->thin)) return;
    LIST(GlassTable, Tables);
    Tables t = {0};
    SIZED(m, t, 1);
    surface_glass(t.p, mostf(a->ior, 1.001f), threads);
    a->table = t.p;
}
/// Glass with nothing it closes round is a pane, and a pane of green glass is green.
void material_as_pane(Material *a) { a->thin = true; a->table = NULL; a->color = each_mul(a->color, a->dye); }
/// Light coloured `c` after `depth` metres inside.
void material_tint_over(Material *a, V3 c, float depth) {
    for (int k = 0; k < 3; k++) a->absorb.c[k] = -logf(withinf(c.c[k], .001f, 1.f)) / mostf(depth, 1e-6f);
    a->dye = c;
}
/// Clear and flat: what is seen through it is where it is, so a light may be aimed for and found through it alike.
bool material_pane(const Material *a) { return a->thin && a->glass >= 1.f && a->rough * a->rough < MIRROR && a->coat <= 0.f && !a->orm_map.of && !a->normal_map.of && !a->clear_map.of; }
/// Its light on average, for how often it is aimed for.
V3 material_mean_emit(const Material *a, const Linear *l) {
    if (a->holes != HOLES_NONE && (a->emit.c[0] > 0.f || a->emit.c[1] > 0.f || a->emit.c[2] > 0.f)) {
        // Where it is not there it sends nothing: of so many places of its pictures, each in its own square.
        enum { SIDE = 64 };
        V3 sum = {{0.f, 0.f, 0.f}};
        for (size_t i = 0; i < SIDE * SIDE; i++) {
            const V2 uv = {{((float)(i % SIDE) + (float)(i * 7919 % 64 + 1) / 65.f) / (float)SIDE, ((float)(i / SIDE) + (float)(i * 104729 % 61 + 1) / 62.f) / (float)SIDE}};
            float c[4] = {1.f, 1.f, 1.f, 1.f};
            if (a->emit_map.of) laid_at(&a->emit_map, uv, l, c);
            sum = add(sum, mul(v3(c[0], c[1], c[2]), material_there(a, l, uv, 1.f)));
        }
        return each_mul(a->emit, mul(sum, 1.f / (float)(SIDE * SIDE)));
    }
    return a->emit_map.of ? each_mul(a->emit, material_mean(l, a->emit_map.of)) : a->emit;
}

V3 material_runs(const Material *a, V2 uv, V3 across, V3 down) {
    float c[4], x = 0.f;
    if (a->orm_map.of) { laid_at(&a->orm_map, uv, NULL, c); x = c[2] * 2.f - 1.f; }
    x = withinf(x, -1.f, 1.f);
    float y = sqrtf(1.f - x * x);
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = across.c[k] * x + down.c[k] * y;
    return o;
}

float material_there(const Material *a, const Linear *l, V2 uv, float vertex) {
    if (a->holes == HOLES_NONE) return 1.f;
    float c[4] = {0.f, 0.f, 0.f, 1.f};
    if (a->color_map.of) laid_at(&a->color_map, uv, l, c);
    float t = vertex * a->alpha * c[3];
    return a->holes == HOLES_BLEND ? t : t < a->cut ? 0.f : 1.f;
}

V3 material_tint(const Material *a, const Linear *l, V2 uv) {
    float c[4] = {1.f, 1.f, 1.f, 1.f};
    if (a->color_map.of) laid_at(&a->color_map, uv, l, c);
    return v3(a->color.c[0] * c[0], a->color.c[1] * c[1], a->color.c[2] * c[2]);
}
float material_clear(const Material *a, V2 uv) {
    if (!(a->glass > 0.f) || !a->clear_map.of) return a->glass;
    float c[4];
    laid_at(&a->clear_map, uv, NULL, c);
    return a->glass * c[0];
}

static inline float held(float x) { return withinf(x, 0.f, 1.f); }
void material_read(const Material *a, const Linear *l, V2 uv, V3 vertex, float ior, float least, float wide, Read *out) { material_read_on(a, l, uv, NULL, vertex, ior, least, wide, out); }
void material_read_on(const Material *a, const Linear *l, V2 uv, const GrainOn *on, V3 vertex, float ior, float least, float wide, Read *out) {
    V3 color = a->color, emit = a->emit, bump = v3(0.f, 0.f, 1.f);
    float c[4], rough = a->rough, metal = a->metal;
    if (a->color_map.of) { laid_at(&a->color_map, uv, l, c); for (int k = 0; k < 3; k++) color.c[k] *= c[k]; }
    if (a->other.is) for (int k = 0; k < 3; k++) color.c[k] *= 1.f + (a->other.at.c[k] / mostf(a->color.c[k], 1e-3f) - 1.f) * vertex.c[2];
    if (a->orm_map.of) { laid_at(&a->orm_map, uv, NULL, c); rough *= c[1]; metal *= c[2]; }
    if (a->tint) color = each_mul(color, vertex);
    else {
        if (a->wear.is) for (int k = 0; k < 3; k++) color.c[k] += (a->wear.at.c[k] - color.c[k]) * vertex.c[0];
        if (a->dirt.is) {
            float d = vertex.c[1];
            for (int k = 0; k < 3; k++) color.c[k] += (a->dirt.at.c[k] - color.c[k]) * d;
            rough += mostf(.9f - rough, 0.f) * d; metal *= 1.f - d;
        }
    }
    GrainAdds f;
    bool fine = a->grain.of && a->grain.at(a->grain.of, (V2){{uv.c[0] * a->grain.by, (1.f - uv.c[1]) * a->grain.by}}, on ? &on->at : NULL, wide, a->soft_on, &f);
    if (fine) {
        color = mul(color, f.tone); rough = mostf(rough + f.rough, .03f);
        // What is too fine to be seen still spreads the light: Toksvig, and Olano and Baker 2010.
        if (f.spread > 0.f) {
            rough = sqrtf(sqrtf(rough * rough * rough * rough + f.spread));
            // And what faces every way a little gives less light back than what is flat: by half of it where light comes from straight ahead, by none where it comes from
            // everywhere; between the two is what was measured (fine/test.c). A metal's light is all in its shine.
            color = mul(color, 1.f - .2f * f.spread * (1.f - withinf(metal, 0.f, 1.f)));
        }
        if (on) { const float x = f.lean[0], y = f.lean[1]; for (int k = 0; k < 2; k++) f.lean[k] = on->turn[k][0] * x + on->turn[k][1] * y; }
    }
    if (a->emit_map.of) { laid_at(&a->emit_map, uv, l, c); for (int k = 0; k < 3; k++) emit.c[k] *= c[k]; }
    if (a->normal_map.of) {
        laid_at(&a->normal_map, uv, NULL, c);
        bump = unit(v3((c[0] * 2.f - 1.f) * a->bump, (c[1] * 2.f - 1.f) * a->bump, mostf(c[2] * 2.f - 1.f, .05f)));
    }
    // Both slopes one after the other.
    if (fine) bump = unit(v3(bump.c[0] + f.lean[0], bump.c[1] + f.lean[1], bump.c[2] * sqrtf(mostf(1.f - f.lean[0] * f.lean[0] - f.lean[1] * f.lean[1], .05f))));
    float f0 = (a->ior - 1.f) / (a->ior + 1.f);
    f0 = f0 * f0;
    // Clear glass stays clear however the light got there: what is behind it is not guessed.
    if (a->glass > 0.f) least = 0.f;
    *out = (Read){
        .surface = {
            .color = v3(held(color.c[0]), held(color.c[1]), held(color.c[2])), .metal = held(metal), .alpha = mostf(held(rough * rough), least), .shine = leastf(f0 * a->shine, 1.f),
            .coat = a->coat, .coat_alpha = mostf(a->coat_rough * a->coat_rough, least), .glass = material_clear(a, uv), .ior = ior, .thin = a->thin, .over = a->over, .sheen = a->sheen,
        },
        .emit = emit, .bumped = fine || a->normal_map.of, .bump = bump,
        // All of it or none: light that goes next to no way under finds no way out, and a dark line would lie where two tiles meet.
        .soft = !a->soft_on || (fine && f.share > .5f) ? a->soft : 0.f,
    };
}

bool material_needs_uv(const Material *a) { return a->water || (a->cover && a->cover->follows) || a->color_map.of || a->orm_map.of || a->normal_map.of || a->emit_map.of || a->clear_map.of; }
