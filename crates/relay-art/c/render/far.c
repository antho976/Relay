// See far.h.
#include "render/far.h"
#include "render/in.h"

#define EACH(c) for (int c = 0; c < 3; c++)
#define LN2_F .693147180559945309417232121458f
static float part_of(float x) { return x - truncf(x); }
static float hg(float g, float cos) { float d = mostf(1.f + g * g - 2.f * g * cos, 1e-4f); return (1.f - g * g) / (4.f * PI_F * d * sqrtf(d)); }

/// How uneven mist is, and what it is made of.
typedef struct { AirAsk ask; float level, billows; const Stir *stir; const Spray *spray; size_t sprays; } Banks;
static V3 whirl(const Banks *b, float x, float y, float z) { return stir_at(b->stir, v3(x, y, z)); }

static float sprayed(const Banks *m, V3 p) {
    float sum = 0.f;
    for (size_t i = 0; i < m->sprays; i++) {
        const Spray *s = &m->spray[i];
        V3 d = sub(p, s->at);
        // Spray rises: higher than it goes down, and thinner there. A bank of mist as wide as a field lies on it.
        V3 e = v3(d.c[0], d.c[1], d.c[2] * (d.c[2] > 0.f ? .8f + 3.2f * ease(8.f, 60.f, s->r) : 1.6f));
        float q = dot(e, e) / (s->r * s->r);
        if (q >= 1.f) continue;
        float k = 3.4f / s->r;
        V3 a = whirl(m, p.c[0] * k, p.c[1] * k, p.c[2] * k * .8f), b = whirl(m, p.c[0] * k * 2.6f + a.c[0] * .5f, p.c[1] * k * 2.6f + 4.1f, p.c[2] * k * 2.2f);
        float t = mostf((1.f - q) * (1.f - q) + .42f * a.c[2] + .28f * b.c[0] - .12f, 0.f) * (1.f - q);
        sum += s->much * t * 1.6f / s->r;
    }
    return sum;
}
static float lying(const Banks *m, V3 p) {
    const AirAsk *k_ = &m->ask;
    if (k_->mist <= 0.f) return 0.f;
    float up = p.c[2] - m->level;
    if (up > k_->mist * 6.f) return 0.f;
    float k = 3.2f / m->billows;
    V3 q = v3(p.c[0] * k, p.c[1] * k, p.c[2] * k * 1.6f), a = stir_at(m->stir, q);
    V3 b = whirl(m, q.c[0] * 2.3f + a.c[0] * .6f + 5.2f, q.c[1] * 2.3f + a.c[1] * .6f, q.c[2] * 2.3f);
    V3 c = whirl(m, q.c[0] * 5.1f + b.c[0] * .5f, q.c[1] * 5.1f + b.c[1] * .5f + 3.1f, q.c[2] * 5.1f);
    float wave = a.c[2] * .6f + b.c[0] * .42f + c.c[1] * .2f;
    // Its top rises and falls; one that lies flat has a top like water, the other thins out upward.
    float top = k_->mist * (1.f + k_->uneven * wave * (.9f - .6f * k_->flat));
    float soft = expf(-mostf(up / mostf(top, .1f), 0.f) * LN2_F * 1.6f), edge = mostf(k_->mist * .22f, .5f), level = ease(edge, -edge, up - top);
    float thick = soft + (level - soft) * k_->flat;
    // Over it hang sheets of it, one above another, torn and thin: cold air lies in layers.
    static const float highs[3] = {1.8f, 3.1f, 4.6f};
    V3 l = whirl(m, q.c[0] * .55f + 9.3f, q.c[1] * .55f, 2.7f);
    float sheets = 0.f;
    EACH(j) {
        float t = (up / k_->mist - highs[j] - .45f * l.c[(j + 1) % 3] - .10f * b.c[j]) / (.10f + .03f * highs[j]);
        sheets += expf(-t * t) * ease(-.10f, .45f, l.c[j] + .30f * a.c[j]);
    }
    thick = thick + sheets * .8f * k_->uneven * (1.f - k_->flat);
    // It gathers in banks, and between two the ground lies open: a film of one thickness has no place and no size.
    V3 g = whirl(m, q.c[0] * .31f + 2.1f, q.c[1] * .31f + 7.7f, 1.3f);
    float bank = .10f + 1.75f * ease(-.30f, .42f, g.c[0] + .35f * a.c[1]);
    thick = thick * (1.f + k_->uneven * (1.f - k_->flat) * (bank - 1.f));
    // Two thirds are hidden in as far as one sees.
    return thick * mostf(1.f + k_->uneven * (1.f - k_->flat * .6f) * (b.c[1] * .8f + c.c[0] * .4f), .05f) / k_->thick;
}

/// How far off along the view a depth of the net is: even steps near by, then each so many times the last.
static float deep_of(const FarAir *f, float z) { float u = z / (float)f->n[2]; return f->near * (expf(u * f->grows) - 1.f) + f->near * u; }

/// Which way a column goes, how much farther it is along it than along the view, and how far aside it is for a flat eye.
static V3 down(const FarAir *f, size_t c, float *slant, V3 *aside) {
    const Eye *eye = &f->eye;
    float s[2];
    eye_slope(eye, ((float)(c % f->n[0]) + .5f) / (float)f->n[0], ((float)(c / f->n[0]) + .5f) / (float)f->n[1], s);
    *slant = eye->flat ? 1.f : sqrtf(1.f + s[0] * s[0] + s[1] * s[1]);
    *aside = add(mul(eye->right, s[0]), mul(eye->up, s[1]));
    return eye->flat ? mul(eye->back, -1.f) : unit(add(mul(eye->back, -1.f), *aside));
}
typedef struct { FarAir *f; const RenderScene *s; const Weather *w; const AirAsk *ask; Banks mist; float low; V3 tint; } Works;
/// How much of the sky each place sees: one look up a place, another way each time.
static float looks_up(const Works *k, V3 p, float cx, float cy, float z) {
    float a = TAU_F * part_of(cx * .381966f + cy * .2451223f + z * .618034f), h = .45f + .5f * part_of(cx * .5698403f + cy * .7548777f + z * .4142136f), r = sqrtf(1.f - h * h);
    return scene_clear(k->s, p, v3(cosf(a) * r, sinf(a) * r, h), FLT_MAX, 0.f) ? 1.f : 0.f;
}
static void columns(void *of, size_t from, size_t to) {
    Works *k = of;
    FarAir *f = k->f;
    const AirAsk *ask = k->ask;
    const Weather *w = k->w;
    const Eye *eye = &f->eye;
    // What light is like that has come through leaves; and by how much more clean air stops of blue than of red.
    static const float LEAF[3] = {.92f, 1.f, .55f}, BY[3] = {.78f, 1.f, 1.42f};
    size_t wide = f->n[0] * f->n[1];
    float clean = 1.f / ask->far;
    for (size_t c = from; c < to; c++) {
        // Which way the column goes, and how much farther it is along it than along the view.
        float cx = (float)(c % f->n[0]), cy = (float)(c / f->n[0]), slant;
        V3 aside, d = down(f, c, &slant, &aside), start = eye->flat ? add(eye->at, aside) : eye->at;
        V3 edge = sky_edge(w, d), blue = sky_open(w, unit(v3(d.c[0], d.c[1], .45f)));
        float cos = dot(d, w->way);
        // What comes into the shade of a hill has been thrown about before: it has no way it goes, and none of the glow round the sun. Else
        // mist throws most of what comes on ahead, and is seen by light from every side besides.
        float round = hg(0.f, cos), ahead = .55f * hg(.72f, cos) + .45f * round;
        V3 la = v3(0.f, 0.f, 0.f), lb = la, ta = v3(1.f, 1.f, 1.f);
        float tb = 1.f, lit = 1.f, open = 1.f;
        AT(f->all, c) = AT(f->mist, c) = (Cell4){{0.f, 0.f, 0.f, 1.f}};
        if (ask->rays > 0.f) { open = 0.f; for (int i = 0; i < 4; i++) open += looks_up(k, start, cx, cy, (float)i + .5f); open /= 4.f; }
        float t1 = deep_of(f, 0.f);
        for (size_t z = 0; z < f->n[2]; z++) {
            float t0 = t1;
            t1 = deep_of(f, (float)z + 1.f);
            float u = .15f + .7f * part_of(cx * .7548777f + cy * .5698403f + (float)z * .618034f), go = (t1 - t0) * slant;
            if (ask->rays > 0.f) {
                // Light is looked for anywhere in a step, or shafts would have steps; what hangs there is taken in its middle, or it would be
                // in dots. One look a place is rough: what was found before it counts too.
                V3 p = add(start, mul(d, (t0 + (t1 - t0) * u) * slant));
                float sun = w->way.c[2] <= 0.f ? 0.f : scene_clear(k->s, p, w->way, FLT_MAX, 0.f) ? 1.f : 0.f;
                lit = lit * .45f + sun * .55f;
                open = open * .75f + looks_up(k, p, cx, cy, (float)z) * .25f;
            }
            float sky = 1.f - ask->rays * (1.f - open), sun = 1.f - ask->rays * (1.f - lit), t = (t0 + t1) / 2.f * slant;
            V3 p = add(start, mul(d, t));
            // Clean air is thinner higher up, as slowly as hills are high.
            float c0 = clean * expf(-mostf(p.c[2] - k->low, 0.f) / 1400.f), m = lying(&k->mist, p) + sprayed(&k->mist, p), deep = 1.f - expf(-t * clean), gone_m = expf(-m * go);
            EACH(i) {
                // Near by it is blue, far off it is the sky's own edge. Under leaves mist has what comes through them and off the ground.
                float some = (blue.c[i] * (1.f - deep * lit) + edge.c[i] * deep * lit) * (.42f + .58f * sun) * (.25f + .75f * sky);
                float whole_ = (w->sun.c[i] * ((lit * ahead + (sun - lit) * round) * .92f + (1.f - sky) * .012f * LEAF[i]) + w->shade.c[i] * (.86f * sky + .17f * (1.f - sky) * LEAF[i])) * k->tint.c[i];
                float e = c0 * BY[i] + m, gone = 1.f - expf(-e * go);
                la.c[i] += ta.c[i] * gone * (some * c0 * BY[i] + whole_ * m) / mostf(e, 1e-12f);
                ta.c[i] *= 1.f - gone;
                gone = 1.f - gone_m;
                lb.c[i] += tb * gone * whole_;
            }
            tb *= gone_m;
            AT(f->all, c + wide * (z + 1)) = (Cell4){{la.c[0], la.c[1], la.c[2], cbrtf(ta.c[0] * ta.c[1] * ta.c[2])}};
            AT(f->mist, c + wide * (z + 1)) = (Cell4){{lb.c[0], lb.c[1], lb.c[2], tb}};
        }
    }
}

typedef struct { const Cell4s *old; Cell4s *to; size_t by, n; } Evens;
static void evens(void *of, size_t from, size_t to) {
    Evens *g = of;
    const Cell4 *v = SPAN(*g->old, 0, to);
    for (size_t i = from; i < to; i++) {
        size_t q = i / g->by % g->n;
        const Cell4 *a = q > 0 ? &v[i - g->by] : &v[i], *b = q + 1 < g->n ? &AT(*g->old, i + g->by) : &v[i];
        Cell4 o;
        for (int k = 0; k < 4; k++) o.c[k] = v[i].c[k] * .5f + (a->c[k] + b->c[k]) * .25f;
        AT(*g->to, i) = o;
    }
}
/// Each place of a net with those beside it at its depth: what luck there was in one column's looks goes.
static void evened(Cell4s *v, Cell4s *spare, size_t w, size_t h, unsigned threads) {
    for (int k = 0; k < 4; k++) share(v->n, 4096, threads, evens, &(Evens){k % 2 ? spare : v, k % 2 ? v : spare, k % 2 ? w : 1, k % 2 ? h : w});
}

static FarAir netted(const Eye *eye, const uint32_t size[2], const float span[2], float fine) {
    size_t across = place((double)withinf((float)(size[0] < 1920 ? size[0] : 1920) / 9.f * fine, 24.f, 214.f));
    FarAir f = {.eye = *eye, .n = {across, place((double)withinf(ceilf((float)across * (float)size[1] / (float)size[0]), 12.f, 214.f)), place((double)mostf(84.f * fine, 30.f))}};
    f.far = mostf(span[1], 10.f);
    f.near = withinf(span[0], f.far * 1e-3f, f.far * .2f);
    f.grows = logf(f.far / f.near);
    return f;
}
static Banks banks(Mem *m, const Weather *w, const AirAsk *ask, float low, const Spray *spray, size_t sprays) {
    return (Banks){*ask, ask->level.is ? ask->level.x : low, ask->billows.is ? ask->billows.x : mostf(ask->mist, 4.f) * 5.f, stir_new(m, w->ask.seed ^ 0x6d697374u), spray, sprays};
}
typedef struct { const FarAir *f; const Weather *w; V3 (*to)[2]; } Skies;
static void skies(void *of, size_t from, size_t to) {
    const Skies *k = of;
    for (size_t c = from; c < to; c++) {
        float slant;
        V3 aside, d = down(k->f, c, &slant, &aside);
        k->to[c][0] = sky_edge(k->w, d);
        k->to[c][1] = sky_open(k->w, unit(v3(d.c[0], d.c[1], .45f)));
    }
}
GpuFar *far_told(Mem *m, const Weather *w, const AirAsk *ask, const Eye *eye, const uint32_t size[2], float low, const float span[2], float fine, const Spray *spray, size_t sprays, unsigned threads) {
    size_t one = 0, many = 0, some = 0;
    GpuFar *o = mem_grow(m, NULL, &one, 1, sizeof *o);
    FarAir f = netted(eye, size, span, fine);
    Banks b = banks(m, w, ask, low, spray, sprays);
    if (sprays > UINT32_MAX) give_up("more spray than the card counts");
    *o = (GpuFar){.n = {f.n[0], f.n[1], f.n[2]}, .shafts = ask->rays > 0.f, .stir = b.stir->v, .stirs = STIR_ALL, .sprays = sprays};
    EACH(k) o->words[k] = (uint32_t)f.n[k];
    const float x[] = {f.near, f.far, 1.f / ask->far, low, ask->rays, ask->mist, b.level, ask->uneven, ask->flat, ask->thick, b.billows};
    memcpy(o->words + 4, x, sizeof x);
    o->words[19] = (uint32_t)sprays;
    V3 tint = ask->color.is ? ask->color.at : v3(1.f, 1.f, 1.f);
    memcpy(o->words + 16, w->way.c, 12);
    memcpy(o->words + 20, w->sun.c, 12);
    memcpy(o->words + 24, w->shade.c, 12);
    memcpy(o->words + 28, tint.c, 12);
    float (*at)[5] = mem_grow(m, NULL, &some, sprays, sizeof *at);
    for (size_t i = 0; i < sprays; i++) { const Spray *s = &spray[i]; memcpy(at[i], (const float[5]){s->at.c[0], s->at.c[1], s->at.c[2], s->r, s->much}, sizeof *at); }
    o->spray = (const float (*)[5])at;
    V3 (*to)[2] = mem_grow(m, NULL, &many, f.n[0] * f.n[1], sizeof *to);
    share(f.n[0] * f.n[1], 64, threads, skies, &(Skies){&f, w, to});
    o->skies = (const V3 (*)[2])to;
    return o;
}
void far_new(Mem *m, const RenderScene *s, const Weather *w, const AirAsk *ask, const Eye *eye, const uint32_t size[2], float low, const float span[2], float fine, const Spray *spray, size_t sprays, unsigned threads, FarAir *f) {
    *f = netted(eye, size, span, fine);
    Mem own;
    mem_open(&own);
    Works k = {.f = f, .s = s, .w = w, .ask = ask, .low = low, .tint = ask->color.is ? ask->color.at : v3(1.f, 1.f, 1.f)};
    k.mist = banks(&own, w, ask, low, spray, sprays);
    size_t wide = f->n[0] * f->n[1], all = wide * (f->n[2] + 1);
    SIZED(m, f->all, all);
    SIZED(m, f->mist, all);
    share(wide, 8, threads, columns, &k);
    if (ask->rays > 0.f) {
        Cell4s spare = {0};
        SIZED(&own, spare, all);
        evened(&f->all, &spare, f->n[0], f->n[1], threads);
        evened(&f->mist, &spare, f->n[0], f->n[1], threads);
    }
    mem_close(&own);
}

/// The way back, by halves: it only rises.
static float depth_at(const FarAir *f, float deep) {
    float a = 0.f, b = (float)f->n[2];
    for (int i = 0; i < 12; i++) { float m = (a + b) / 2.f; if (deep_of(f, m) < deep) a = m; else b = m; }
    return (a + b) / 2.f;
}
static Cell4 sum_at(const FarAir *f, const AirLook *l, V3 p, float z) {
    float at[2];
    eye_see(&f->eye, p, at);
    return f4_to(air_at(l, f4_at(v3(at[0] * (float)f->n[0], at[1] * (float)f->n[1], z + .5f))));
}
float far_along(const void *of, V3 o, V3 d, float far, V3 *light) {
    const FarAir *f = of;
    bool end = far >= f->far * 50.f;
    AirLook l = air_look(end ? f->mist : f->all, (size_t[3]){f->n[0], f->n[1], f->n[2] + 1});
    V3 p = add(o, mul(d, end ? f->far : far));
    Cell4 v = sum_at(f, &l, p, end ? (float)f->n[2] : depth_at(f, -dot(sub(p, f->eye.at), f->eye.back))), had = {{0.f, 0.f, 0.f, 1.f}};
    // One that has come through a leaf or a pane has had what is before that already.
    float from = -dot(sub(o, f->eye.at), f->eye.back);
    if (from > f->near * .5f) had = sum_at(f, &l, o, depth_at(f, from));
    float k = mostf(had.c[3], 1e-4f);
    EACH(i) light->c[i] = mostf((v.c[i] - had.c[i]) / k, 0.f);
    return withinf(v.c[3] / k, 0.f, 1.f);
}
