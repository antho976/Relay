// From light to the range of a screen, and to files: the end of src/render/shoot.rs, and src/render/relief.rs.
#include "render/material.h"
#include "render/shoot.h"

static V3 by_rows(const float m[3][3], V3 c) { V3 o; for (int r = 0; r < 3; r++) o.c[r] = m[r][0] * c.c[0] + m[r][1] * c.c[1] + m[r][2] * c.c[2]; return o; }
static V3 cut(V3 c) { return v3(withinf(c.c[0], 0.f, 1.f), withinf(c.c[1], 0.f, 1.f), withinf(c.c[2], 0.f, 1.f)); }
V3 print_tone(Tone tone, V3 c) {
    switch (tone) {
    // Khronos PBR Neutral: colours as they are given, only what is over white eased in. Its own toe takes nearly all of what the least of
    // a colour's three has off all of them, once that is under .08: a grey cloth in half light came out navy. Ours takes at most .4 of it.
    case TONE_NEUTRAL: {
        float low = leastf(leastf(c.c[0], c.c[1]), c.c[2]), t = withinf(low / .2f, 0.f, 1.f), off = .04f * t * (2.f - t), from = .8f - .04f;
        for (int k = 0; k < 3; k++) c.c[k] = c.c[k] - off;
        float top = mostf(mostf(c.c[0], c.c[1]), c.c[2]);
        if (top < from) return v3(mostf(c.c[0], 0.f), mostf(c.c[1], 0.f), mostf(c.c[2], 0.f));
        float d = 1.f - from, now = 1.f - d * d / (top + d - from), g = 1.f - 1.f / (.15f * (top - now) + 1.f);
        for (int k = 0; k < 3; k++) { float x = c.c[k] * now / top; c.c[k] = x + (now - x) * g; }
        return c;
    }
    // AgX: as film, bright colours go to white, shadows soft.
    case TONE_AGX: {
        static const float in[3][3] = {{.842479f, .0784336f, .0792237f}, {.0423303f, .878469f, .0791661f}, {.0423757f, .0784336f, .879143f}};
        static const float out[3][3] = {{1.19688f, -.0980209f, -.0990297f}, {-.0528969f, 1.1519f, -.0989612f}, {-.0529716f, -.0980435f, 1.15107f}};
        c = by_rows(in, c);
        for (int k = 0; k < 3; k++) {
            float x = withinf((log2f(mostf(c.c[k], 1e-10f)) + 12.47393f) / 16.5f, 0.f, 1.f), x2 = x * x, x4 = x * x * x * x;
            c.c[k] = 15.5f * x4 * x2 - 40.14f * x4 * x + 31.96f * x4 - 6.868f * x2 * x + .4298f * x2 + .1191f * x - .00232f;
        }
        c = by_rows(out, c);
        for (int k = 0; k < 3; k++) c.c[k] = powf(withinf(c.c[k], 0.f, 1.f), 2.2f);
        return c;
    }
    // ACES as games have it: more contrast.
    case TONE_ACES: {
        static const float in[3][3] = {{.59719f, .35458f, .04823f}, {.076f, .90834f, .01566f}, {.0284f, .13383f, .83777f}};
        static const float out[3][3] = {{1.60475f, -.53108f, -.07367f}, {-.10208f, 1.10813f, -.00605f}, {-.00327f, -.07276f, 1.07602f}};
        c = by_rows(in, c);
        for (int k = 0; k < 3; k++) { float x = c.c[k]; c.c[k] = (x * (x + .0245786f) - .000090537f) / (x * (.983729f * x + .432951f) + .238081f); }
        return cut(by_rows(out, c));
    }
    case TONE_PLAIN: break;
    }
    return cut(c);
}

typedef struct { const Film *f; Tone tone; float exposure, shadow; const V3 *on; Print *out; } Prints;
/// A soft shadow has no end; it is faded out before the picture's, which would cut it.
static float fade(size_t x, size_t n) { return smooth3(leastf(((float)(x < n - 1 - x ? x : n - 1 - x) + .5f) / ((float)n * .09f), 1.f)); }
static void prints(void *of, size_t from, size_t to) {
    const Prints *a = of;
    const Film *f = a->f;
    size_t w = f->size[0], h = f->size[1];
    for (size_t i = from; i < to; i++) {
        V3 l = mul(AT(f->light, i), a->exposure);
        float s = AT(f->shade, i).c[0], u = f->shade.p[i].c[1], dark = 0.f, clear = withinf(AT(f->clear, i), 0.f, 1.f);
        if (u > 0.f) dark = withinf(1.f - s / u, 0.f, 1.f) * a->shadow * fade(i % w, w) * fade(i / w, h);
        float there = withinf(1.f - clear + clear * dark, 0.f, 1.f);
        // Light with nothing behind it (a glint on clear glass, a halo) brings its own cover.
        there = mostf(there, leastf(mostf(mostf(l.c[0], l.c[1]), l.c[2]), 1.f));
        RenderPixel *o = &AT(a->out->px, i);
        const V3 *b = a->on;
        if (there < 1e-4f) { *o = b ? (RenderPixel){{b->c[0], b->c[1], b->c[2], 1.f}} : (RenderPixel){{0.f}}; continue; }
        V3 c = mul(print_tone(a->tone, mul(l, 1.f / there)), there);
        *o = b ? (RenderPixel){{c.c[0] + b->c[0] * (1.f - there), c.c[1] + b->c[1] * (1.f - there), c.c[2] + b->c[2] * (1.f - there), 1.f}} : (RenderPixel){{c.c[0], c.c[1], c.c[2], there}};
    }
}
Print print_empty(Mem *m, size_t wide_, size_t high) { Print p = {.size = {wide_, high}}; SIZED(m, p.px, wide_ * high); FILL(p.px, ((RenderPixel){{0.f}})); return p; }
Print print_of(Mem *m, const Film *f, Tone tone, float exposure, const V3 *on, float shadow, unsigned threads) {
    Print p = {.size = {f->size[0], f->size[1]}};
    if (f->light.n != p.size[0] * p.size[1]) give_up("a film without its light");
    SIZED(m, p.px, f->light.n);
    share(f->light.n, 4096, threads, prints, &(Prints){f, tone, exposure, shadow, on, &p});
    return p;
}
/// What gives light and nothing else, its own colour, for a game to add on top.
Print print_glow(Mem *m, const Film *f) {
    Print p = {.size = {f->size[0], f->size[1]}};
    size_t n = f->glow.n < f->light.n ? f->glow.n : f->light.n;
    SIZED(m, p.px, n);
    for (size_t i = 0; i < n; i++) { V3 g = f->glow.p[i]; p.px.p[i] = (RenderPixel){{g.c[0], g.c[1], g.c[2], leastf(mostf(mostf(g.c[0], g.c[1]), g.c[2]), 1.f)}}; }
    return p;
}

/// How much of point `k` of `of` goes into point `i` of `n`.
typedef struct { size_t from, to; float a, b; } Part;
static Part part_of(size_t i, size_t n, size_t of) {
    float a = (float)i * (float)of / (float)n, b = (float)(i + 1) * (float)of / (float)n;
    size_t to = place((double)ceilf(b));
    return (Part){place((double)a), to < of ? to : of, a, b};
}
static inline float part_at_(const Part *p, size_t k) { return mostf(leastf(p->b, (float)k + 1.f) - mostf(p->a, (float)k), 0.f); }
typedef struct { const Print *p; Print *out; } Smaller;
static void smaller(void *of, size_t from, size_t to) {
    const Smaller *a = of;
    size_t w = a->p->size[0], wide_ = a->out->size[0];
    for (size_t y = from; y < to; y++) {
        Part rows = part_of(y, a->out->size[1], a->p->size[1]);
        for (size_t x = 0; x < wide_; x++) {
            Part cols = part_of(x, wide_, w);
            float s[4] = {0.f}, all = 0.f;
            for (size_t ry = rows.from; ry < rows.to; ry++) for (size_t rx = cols.from; rx < cols.to; rx++) {
                float k = part_at_(&cols, rx) * part_at_(&rows, ry);
                for (int i = 0; i < 4; i++) s[i] += AT(a->p->px, ry * w + rx).c[i] * k;
                all += k;
            }
            for (int i = 0; i < 4; i++) AT(a->out->px, y * wide_ + x).c[i] = s[i] / mostf(all, 1e-9f);
        }
    }
}
Print print_smaller(Mem *m, const Print *p, size_t wide_, size_t high, unsigned threads) {
    Print o = {.size = {wide_, high}};
    SIZED(m, o.px, wide_ * high);
    share(high, 1, threads, smaller, &(Smaller){p, &o});
    return o;
}
void print_put(Print *to, const Print *p, size_t x, size_t y) {
    size_t w = p->size[0];
    for (size_t r = 0; w && r < p->size[1]; r++) copy(SPAN(to->px, (y + r) * to->size[0] + x, w), SPAN(p->px, r * w, w), w * sizeof(RenderPixel));
}

/// Half a step of even unevenness, so a slow change of shade shows no bands. 16 bits with the high byte first; without how much is there
/// where nothing is clear.
typedef struct { const Print *p; Bytes *out; bool deep, solid; } Values;
static inline float part_(float x) { return x - truncf(x); }
static void values(void *of, size_t from, size_t to) {
    const Values *v = of;
    size_t w = v->p->size[0], many = v->solid ? 3 : 4, step = v->deep ? 2 : 1;
    float top = v->deep ? 65535.f : 255.f;
    for (size_t i = from; i < to; i++) {
        const RenderPixel *p = &AT(v->p->px, i);
        uint8_t *q = SPAN(*v->out, i * many * step, many * step);
        float a = withinf(p->c[3], 0.f, 1.f), o[4] = {0.f};
        if (a > 0.f) {
            float x = (float)(i % w), y = (float)(i / w), t = part_(52.982918f * part_(.06711056f * x + .00583715f * y)) - .5f;
            for (int k = 0; k < 3; k++) o[k] = withinf(material_to_srgb(withinf(p->c[k] / a, 0.f, 1.f)) * top + (a > .999f || a < .001f ? t : t * .5f) + .5f, 0.f, top);
            o[3] = a * top + .5f;
        } else if (a != a) { o[3] = 0.f; for (int k = 0; k < 3; k++) o[k] = 0.f; }
        for (size_t k = 0; k < many; k++) { unsigned x = o[k] > 0.f ? (unsigned)o[k] : 0; if (v->deep) { q[k * 2] = (uint8_t)(x >> 8); q[k * 2 + 1] = (uint8_t)x; } else q[k] = (uint8_t)x; }
    }
}
Bytes print_rgba8(Mem *m, const Print *p, unsigned threads) {
    Bytes b = {0};
    SIZED(m, b, p->px.n * 4);
    share(p->px.n, 4096, threads, values, &(Values){p, &b, false, false});
    return b;
}
static Bytes file_of(Mem *m, const uint32_t size[2], PngKind kind, bool deep, bool soon, bool srgb, const Bytes *px) {
    Bytes out = {0};
    Wrong w;
    PngAsk ask = {.wide = size[0], .high = size[1], .kind = (uint8_t)kind, .bits = deep ? 16 : 8, .how = soon ? PNG_QUICK : PNG_SMALL, .srgb = srgb};
    if (!png_write(m, &ask, px->p, px->n, &out, &w)) give_up(w.why);
    return out;
}
Bytes print_png(Mem *m, const Print *p, bool deep, bool soon, unsigned threads) {
    // With nothing clear in it, no fourth channel to load.
    bool solid = true;
    for (size_t i = 0; i < p->px.n; i++) solid &= p->px.p[i].c[3] >= 1.f;
    Bytes b = {0};
    SIZED(m, b, p->px.n * (solid ? 3 : 4) * (deep ? 2 : 1));
    share(p->px.n, 4096, threads, values, &(Values){p, &b, deep, solid});
    return file_of(m, (uint32_t[2]){(uint32_t)p->size[0], (uint32_t)p->size[1]}, solid ? PNG_RGB : PNG_RGBA, deep, soon, true, &b);
}

// ------------------------------------------------------------------ what its shape was
/// Rays a pixel.
#define RAYS 16
typedef struct { const RenderScene *s; const Eye *eye; uint32_t seed; float from, deep; RenderRelief *out; } Reliefs;
static void reliefs(void *of, size_t from, size_t to) {
    const Reliefs *a = of;
    const Eye *e = a->eye;
    size_t w = a->out->normal.size[0], h = a->out->normal.size[1];
    bool moves = scene_moves(a->s) || e->goes;
    for (size_t i = from; i < to; i++) {
        size_t x = i % w, y = i / w;
        V3 n = {{0.f, 0.f, 0.f}}, o, d, way;
        float near = 0.f, on = 0.f, far;
        for (uint32_t k = 0; k < RAYS; k++) {
            Sampler r = sampler((uint32_t)x, (uint32_t)y, a->seed, k);
            if (moves) r = sampler_timed(r);
            V2 u = draw_two(&r);
            eye_ray(e, ((float)x + .5f + shoot_tent(u.c[0])) / (float)w, ((float)y + .5f + shoot_tent(u.c[1])) / (float)h, r.when, &r, &o, &d);
            if (!trace_front(a->s, o, d, &r, &way, &far)) continue;
            float off = dot(sub(e->at, add(o, mul(d, far))), e->back);
            n = add(n, v3(dot(way, e->right), dot(way, e->up), dot(way, e->back)));
            near += 1.f - withinf((off - a->from) / a->deep, 0.f, 1.f);
            on += 1.f;
        }
        RenderPixel *p = &AT(a->out->normal.px, i), *q = &AT(a->out->depth.px, i);
        if (on == 0.f) { *p = *q = (RenderPixel){{0.f}}; continue; }
        float there = on / (float)RAYS, dn = near / (float)RAYS;
        n = dot(n, n) > 1e-12f ? unit(n) : v3(0.f, 0.f, 1.f);
        // As a picture holds it, 0 to 1, times how much of it there is.
        for (int k = 0; k < 3; k++) p->c[k] = (n.c[k] * .5f + .5f) * there;
        p->c[3] = (1.f * .5f + .5f) * there;
        *q = (RenderPixel){{dn, dn, dn, p->c[3]}};
    }
}
RenderRelief sprite_of(Mem *m, const RenderScene *s, const Eye *eye, const uint32_t size[2], uint32_t seed, const float span[2], unsigned threads) {
    RenderRelief r = {print_empty(m, size[0], size[1]), print_empty(m, size[0], size[1])};
    share(r.normal.px.n, 256, threads, reliefs, &(Reliefs){s, eye, seed, span[0], mostf(span[1] - span[0], 1e-9f), &r});
    return r;
}
RenderRelief sprite_smaller(Mem *m, const RenderRelief *r, size_t wide_, size_t high, unsigned threads) { return (RenderRelief){print_smaller(m, &r->normal, wide_, high, threads), print_smaller(m, &r->depth, wide_, high, threads)}; }
/// Numbers from 0 to 1 as a picture that says nothing of light: they are not to be taken for a colour.
static void number(Mem *m, Bytes *b, float x, bool deep) {
    unsigned v = (unsigned)(mostf(withinf(x, 0.f, 1.f), 0.f) * (deep ? 65535.f : 255.f) + .5f);
    if (deep) PUSH(m, *b, (uint8_t)(v >> 8));
    PUSH(m, *b, (uint8_t)v);
}
void sprite_files(Mem *m, const RenderRelief *r, bool bits16, bool down, Bytes out[2]) {
    Bytes a = {0}, b = {0};
    for (size_t i = 0; i < r->normal.px.n; i++) {
        const float *p = r->normal.px.p[i].c;
        float o[4] = {.5f, .5f, 1.f, 0.f};
        if (!(p[3] < 1e-4f)) {
            // The mean of some ways is shorter than they are.
            V3 n = unit(v3(p[0] / p[3] * 2.f - 1.f, p[1] / p[3] * 2.f - 1.f, p[2] / p[3] * 2.f - 1.f));
            for (int k = 0; k < 3; k++) o[k] = n.c[k] * .5f + .5f;
            if (down) o[1] = 1.f - o[1];
            o[3] = p[3];
        }
        for (int k = 0; k < 4; k++) number(m, &a, o[k], bits16);
    }
    for (size_t i = 0; i < r->depth.px.n; i++) {
        const float *p = r->depth.px.p[i].c;
        bool none = p[3] < 1e-4f;
        number(m, &b, none ? 0.f : p[0] / p[3], bits16); number(m, &b, none ? 0.f : p[3], bits16);
    }
    out[0] = file_of(m, (uint32_t[2]){(uint32_t)r->normal.size[0], (uint32_t)r->normal.size[1]}, PNG_RGBA, bits16, false, false, &a);
    out[1] = file_of(m, (uint32_t[2]){(uint32_t)r->depth.size[0], (uint32_t)r->depth.size[1]}, PNG_GREY_ALPHA, bits16, false, false, &b);
}
