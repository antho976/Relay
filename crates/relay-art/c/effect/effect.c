#include <stdarg.h>
#include <stdio.h>
#include "effect/effect.h"
#include "file/json.h"
#include "file/png.h"

static bool is(Text t, const char *word) { return t.n == strlen(word) && !memcmp(t.p, word, t.n); }
EffectUsual effect_usual(Text kind) {
    EffectUsual u = {.fire = {{{1.f, 0.62f, 0.16f}}, {{1.f, 0.13f, 0.012f}}}, .fills = {0.28f, 1.01f, 0.05f}, .looped = true, .pace = 2.f};
#define FILLS(a, b, c) u.fills[0] = a, u.fills[1] = b, u.fills[2] = c
    if (is(kind, "incense")) u.color = v3(0.86f, 0.87f, 0.9f), u.thick = 1.f;
    else if (is(kind, "steam")) u.color = v3(0.95f, 0.95f, 0.95f), u.pace = 1.5f, u.thick = 0.8f;
    else if (is(kind, "chimney")) u.color = v3(0.34f, 0.33f, 0.33f), u.thick = 1.5f;
    else if (is(kind, "dust")) FILLS(0.62f, 0.46f, 0.1f), u.color = v3(0.62f, 0.52f, 0.4f), u.pace = 1.2f, u.looped = false, u.thick = 0.8f;
    else if (is(kind, "fire")) FILLS(0.22f, 1.0f, 0.09f), u.color = v3(0.09f, 0.08f, 0.08f), u.pace = 1.6f, u.thick = 0.7f, u.glow = 7.f;
    else if (is(kind, "torch")) FILLS(0.16f, 0.92f, 0.04f), u.color = v3(0.09f, 0.08f, 0.08f), u.pace = 1.6f, u.thick = 0.6f, u.glow = 6.f;
    else if (is(kind, "explosion") || is(kind, "blast")) {
        if (is(kind, "blast")) FILLS(0.48f, 1.0f, 0.068f); else FILLS(0.84f, 1.0f, 0.54f);
        u.fire[0] = v3(1.f, 0.55f, 0.2f), u.fire[1] = v3(0.95f, 0.2f, 0.025f);
        u.color = v3(0.17f, 0.15f, 0.14f), u.pace = 1.5f, u.looped = false, u.thick = 1.6f, u.glow = 2.f;
    } else if (is(kind, "magic")) {
        u.fire[0] = v3(0.35f, 0.75f, 1.f), u.fire[1] = v3(0.12f, 0.1f, 1.f);
        u.color = v3(0.1f, 0.1f, 0.16f), u.thick = 0.4f, u.glow = 4.f;
    } else u.color = v3(0.62f, 0.62f, 0.64f), u.thick = 1.2f;
#undef FILLS
    return u;
}
EffectAsk effect_plain(Text kind) {
    EffectUsual u = effect_usual(kind);
    return (EffectAsk){.kind = kind, .size = 2048, .frames = 64, .fps = 30.f, .looped = u.looped, .color = u.color, .fire = {u.fire[0], u.fire[1]}, .glow = u.glow, .thick = u.thick, .seed = 1, .pace = u.pace, .sixway = true, .vectors = true};
}
bool effect_plume(const EffectAsk *ask, size_t high, Plume *out) {
    Plume p;
    if (!plume_named(ask->kind, &p)) return false;
    // Places no finer than its pixels show, and points for those; a frame looks through all of it, so it takes fewer than smoke that
    // is walked round.
    size_t fine = (high + p.n[2] - 1) / p.n[2];
    fine = fine < 1 ? 1 : fine > p.fine ? p.fine : fine;
    p.points = p.points * (fine * fine) / (p.fine * p.fine) / 2;
    p.wind = v3(ask->wind * 0.35f, 0.f, 0.f);
    p.seed = ask->seed;
    p.fine = fine;
    *out = p;
    return true;
}

// ---- a frame
/// One pixel of a frame, times how much of it is there: what light from the right, the top, behind, the left, below and the front makes
/// of it; and its own light, by how hot it is: the hot colour's share and the cool one's.
typedef struct { float there, six[6], fire[2]; } Px;
LIST(Px, Pxs);
/// `way`: how far what is seen moves until the next frame, in widths and heights of a frame, and how much of it there is.
typedef struct { Pxs px; V3s way; } Frame;
LIST(Frame, Frames);
/// The part of the smoke's own space a frame shows: from left and bottom, how wide and high.
typedef struct { float lo[2], size[2]; } Window;

/// All that a kind is seen in, and the shape of its frames: one wide to so many high, or the other way.
static Window window(const EffectAsk *ask, size_t shape[2]) {
    EffectUsual u = effect_usual(ask->kind);
    // Wind leans it one way: the frame is as much wider, and its source as much to the other side.
    float lean = fabsf(ask->wind) * u.fills[1] * 0.45f, w = u.fills[0] * 2.f + lean, h = u.fills[1] + u.fills[2];
    shape[0] = !(h > w * 1.45f) && w > h * 1.45f ? 2 : 1;
    shape[1] = h > w * 1.45f ? 2 : 1;
    float k = (float)shape[0] / (float)shape[1], wide_ = mostf(w, h * k), high = mostf(h, w / k);
    return (Window){{-wide_ / 2.f + lean / 2.f * copysignf(1.f, ask->wind), -u.fills[2]}, {wide_, high}};
}
void effect_card(const EffectAsk *ask, float out[3]) {
    size_t shape[2];
    Window w = window(ask, shape);
    out[0] = w.size[0];
    out[1] = w.size[1];
    out[2] = -w.lo[1];
}

#define BORDER 0.09f             // the share of a frame, at its sides and its top, over which what is in it goes
static float gone(float t) { t = withinf(t / BORDER, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
/// Light that was thrown about gets further than light that was not: a few goes at it, each softer.
static float gets(float t) { return 0.55f * expf(-t) + 0.27f * expf(-t * 0.42f) + 0.18f * expf(-t * 0.15f); }

typedef struct {
    const Cloud *c;
    Window win;
    const size_t *size;
    float much;
    Floats own, sides[6];
    Pxs place, out;              // all a place gives, times how much is there, so that what lies between places is right at its edge too
} Look_;
static void owns(void *of, size_t from, size_t to) { Look_ *g = of; for (size_t i = from; i < to; i++) AT(g->own, i) = AT(g->c->thick, i) * g->much; }
/// How much stands between each place and each of the six sides: a row at a time, with a sum for each of its lines.
static void behind(void *of, size_t from, size_t to) {
    Look_ *g = of;
    size_t w = g->c->n[0], h = g->c->n[1], d = g->c->n[2], s = w * h;
    const float *own = SPAN(g->own, 0, s * d);
    for (size_t j = from; j < to; j++) {
        bool back = j < 3;
        int axis = (int)(j % 3 == 0 ? 0 : j % 3 == 1 ? 2 : 1);           // right, top, behind, and the three over against them
        float *o = SPAN(g->sides[j], 0, s * d);
        if (axis == 0) for (size_t r = 0; r < h * d; r++) {
            float sum = 0.f;
            for (size_t i = 0; i < w; i++) { size_t k = r * w + (back ? w - 1 - i : i); o[k] = sum + own[k] * 0.5f; sum += own[k]; }
        } else {
            size_t n = axis == 1 ? h : d, step = axis == 1 ? w : s, others = axis == 1 ? d : h, apart = axis == 1 ? s : w;
            float sum[FLOW_WIDE * 4];
            for (size_t r = 0; r < others; r++) {
                for (size_t x = 0; x < w; x++) SPOT(sum, x) = 0.f;
                for (size_t i = 0; i < n; i++) {
                    size_t k = r * apart + (back ? n - 1 - i : i) * step;
                    for (size_t x = 0; x < w; x++) { o[k + x] = sum[x] + own[k + x] * 0.5f; sum[x] += own[k + x]; }
                }
            }
        }
    }
}
static void placed(void *of, size_t from, size_t to) {
    Look_ *g = of;
    bool burns = g->c->heat.n > 0;
    for (size_t i = from; i < to; i++) {
        float d = AT(g->own, i);
        Px o = {0};
        if (!(d < 1e-5f)) {
            o.there = d;
            if (burns) {
                // Fire is thin: it gives by how much of it there is, and hides little.
                float h = AT(g->c->heat, i), hot = withinf((h - 0.45f) / 0.5f, 0.f, 1.f), warm = withinf((h - 0.10f) / 0.4f, 0.f, 1.f);
                o.fire[0] = d * hot * hot * 1.6f;
                o.fire[1] = d * warm * warm * (1.f - hot * 0.5f);
            }
            for (int s = 0; s < 6; s++) o.six[s] = d * gets(AT(g->sides[s], i));
        }
        AT(g->place, i) = o;
    }
}
static void seen(void *of, size_t from, size_t to) {
    Look_ *g = of;
    const Cloud *c = g->c;
    size_t w = c->n[0], slab = w * c->n[1], sx = g->size[0], sy = g->size[1];
    float scale[2] = {g->win.size[0] / (float)sx, g->win.size[1] / (float)sy};
    // A pixel that is as wide as a place or so is looked through once.
    size_t fine = scale[1] < c->step * 1.4f ? 1 : 2;
    for (size_t i = from; i < to; i++) {
        size_t x = i % sx, y = i / sx;
        Px out = {0};
        // It is gone before the sides and the top of its frame: what a side cuts is a straight edge in the game.
        float u = ((float)x + 0.5f) / (float)sx, v = ((float)y + 0.5f) / (float)sy, part = gone(leastf(u, 1.f - u)) * gone(v) / (float)(fine * fine);
        for (size_t k = 0; k < fine * fine; k++) {
            float f0 = ((float)(k % fine) + 0.5f) / (float)fine, f1 = ((float)(k / fine) + 0.5f) / (float)fine;
            float p0 = g->win.lo[0] + ((float)x + f0) * scale[0], p1 = g->win.lo[1] + ((float)sy - (float)y - f1) * scale[1];
            float q0 = (p0 - c->lo.c[0]) / c->step - 0.5f, q1 = (p1 - c->lo.c[2]) / c->step - 0.5f;
            if (!(q0 >= 0.f && q1 >= 0.f && q0 < (float)w - 1.f && q1 < (float)c->n[2] - 1.f)) continue;
            size_t a = (size_t)q0, b = (size_t)q1;
            float fx = q0 - (float)a, fz = q1 - (float)b, by[4] = {(1.f - fx) * (1.f - fz), fx * (1.f - fz), (1.f - fx) * fz, fx * fz}, left = 1.f;
            const Px *row = SPAN(g->place, a + slab * b, slab + w * (c->n[1] - 1) + 2);
            for (size_t j = 0; j < c->n[1]; j++) {
                const Px *near = row + w * j, *four[4] = {near, near + 1, near + slab, near + slab + 1};
                float d = four[0]->there * by[0] + four[1]->there * by[1] + four[2]->there * by[2] + four[3]->there * by[3];
                if (d < 1e-5f) continue;
#define READ(what) (four[0]->what * by[0] + four[1]->what * by[1] + four[2]->what * by[2] + four[3]->what * by[3])
                float go = expf(-d), some = left * (1.f - go) * part, share_ = some / d, give = left * 0.35f * part;
                out.there += some;
                for (int s = 0; s < 6; s++) out.six[s] += share_ * READ(six[s]);
                for (int s = 0; s < 2; s++) out.fire[s] += give * READ(fire[s]);
#undef READ
                left *= go;
                if (left < 1e-3f) break;
            }
        }
        AT(g->out, i) = out;
    }
}
/// Straight through the smoke from the front, light worked out on the smoke's own places.
static Pxs look(Mem *mem, const Cloud *c, const EffectAsk *ask, float on, Window win, const size_t size[2], unsigned threads) {
    Mem own;
    mem_open(&own);
    // How much of the light a place stops, when all of a source's width stops most of it.
    Look_ g = {.c = c, .win = win, .size = size, .much = ask->thick * on * 26.f * c->step};
    size_t all = c->thick.n;
    SIZED(&own, g.own, all);
    for (int s = 0; s < 6; s++) SIZED(&own, g.sides[s], all);
    SIZED(&own, g.place, all);
    SIZED(mem, g.out, size[0] * size[1]);
    share(all, 16384, threads, owns, &g);
    share(6, 1, threads, behind, &g);
    share(all, 4096, threads, placed, &g);
    share(g.out.n, 256, threads, seen, &g);
    mem_close(&own);
    return g.out;
}

// ---- how far the smoke at each pixel goes until the next frame
typedef struct { Window win; size_t w, h; float pace; V3s v, old, out; size_t r; float all; const size_t *size; } Ways;
static bool went(void *of, V3 p, V3 by, float much, size_t *i, int64_t v[3]) {
    const Ways *g = of;
    float q0 = (p.c[0] - g->win.lo[0]) / g->win.size[0] * (float)g->w, q1 = (1.f - (p.c[2] - g->win.lo[1]) / g->win.size[1]) * (float)g->h;
    if (!(q0 >= 0.f && q1 >= 0.f && q0 < (float)g->w && q1 < (float)g->h)) return false;
    float x = by.c[0] * g->pace / g->win.size[0], y = -by.c[2] * g->pace / g->win.size[1];
    *i = (size_t)q1 * g->w + (size_t)q0;
    v[0] = whole((double)(x * much * 65536.f));
    v[1] = whole((double)(y * much * 65536.f));
    v[2] = whole((double)(much * 256.f));
    return true;
}
/// Spread a little, and on past the edge, where a game looks up the frame before.
static void spread(void *of, size_t from, size_t to) {
    Ways *g = of;
    float keep = g->r > 1 ? 0.04f : 1.f;
    for (size_t i = from; i < to; i++) {
        size_t x = i % g->w, y = i / g->w;
        V3 s = {{0.f, 0.f, 0.f}};
        for (size_t k = 0; k < 9; k++) {
            size_t qx = x + k % 3 * g->r - g->r, qy = y + k / 3 * g->r - g->r;       // below 0 is past any size there is
            if (qx >= g->w || qy >= g->h) continue;
            float by = k == 4 ? 1.f : 0.5f * keep;
            for (int j = 0; j < 3; j++) s.c[j] += AT(g->old, qy * g->w + qx).c[j] * by;
        }
        AT(g->v, i) = s;
    }
}
static V3s ways(Mem *mem, const PlumeMoved *m, Window win, const size_t size[2], float pace) {
    // On half the pixels each way, then read between them: it is a smooth thing.
    Ways g = {.win = win, .w = size[0] / 2 ? size[0] / 2 : 1, .h = size[1] / 2 ? size[1] / 2 : 1, .pace = pace};
    Mem own;
    mem_open(&own);
    size_t all = g.w * g.h;
    Sum3s sums = plume_sums(&own, m, all, went, &g);
    SIZED(&own, g.v, all);
    SIZED(&own, g.old, all);
    for (size_t i = 0; i < all; i++) { Sum3 s = AT(sums, i); AT(g.v, i) = v3((float)s.c[0] / 65536.f, (float)s.c[1] / 65536.f, (float)s.c[2] / 256.f); }
    static const size_t far[4] = {1, 1, 2, 4};
    for (int k = 0; k < 4; k++) {
        V3s t = g.v;
        g.v = g.old;
        g.old = t;
        g.r = far[k];
        share(all, 2048, m->threads, spread, &g);
    }
    float most_ = 0.f;
    for (size_t i = 0; i < all; i++) most_ = mostf(most_, AT(g.v, i).c[2]);
    V3s out = {0};
    SIZED(mem, out, size[0] * size[1]);
    for (size_t i = 0; i < out.n; i++) {
        size_t y = i / size[0] / 2, x = i % size[0] / 2;
        V3 s = AT(g.v, (y < g.h ? y : g.h - 1) * g.w + (x < g.w ? x : g.w - 1));
        AT(out, i) = s.c[2] <= 1e-4f ? v3(0.f, 0.f, 0.f) : v3(s.c[0] / s.c[2], s.c[1] / s.c[2], s.c[2] / mostf(most_, 1e-6f));
    }
    mem_close(&own);
    return out;
}

/// A pixel as it looks by our own lamp: from above and the left, with some light all round.
typedef struct { float c[4]; } Shade;
static Shade shown(const Px *p, const EffectAsk *ask) {
    if (p->there < 1e-4f && p->fire[0] + p->fire[1] < 1e-4f) return (Shade){{ask->color.c[0] * 0.5f, ask->color.c[1] * 0.5f, ask->color.c[2] * 0.5f, 0.f}};
    float t = 1.f / mostf(p->there, 1e-3f), s[6], fire[3];
    for (int k = 0; k < 6; k++) s[k] = p->six[k] * t;
    float light = s[3] * 0.55f + s[1] * 0.75f + s[5] * 0.22f + s[0] * 0.12f + s[4] * 0.08f + s[2] * 0.12f;
    for (int k = 0; k < 3; k++) fire[k] = (p->fire[0] * ask->fire[0].c[k] + p->fire[1] * ask->fire[1].c[k]) * ask->glow;
    float glow = mostf(mostf(fire[0], fire[1]), fire[2]);
    // What gives light covers as much as it is bright.
    float there = withinf(mostf(p->there, 1.f - expf(-glow * 1.2f)), 0.f, 1.f);
    Shade out = {{0.f, 0.f, 0.f, there}};
    for (int k = 0; k < 3; k++) {
        float c = (ask->color.c[k] * light * p->there + fire[k]) / mostf(there, 1e-3f);
        // Very bright goes to white by way of yellow, and is not cut.
        out.c[k] = glow > 1e-3f ? 1.f - expf(-c * 1.15f) : c;
    }
    return out;
}
static float srgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * powf(c, 1.f / 2.4f) - 0.055f; }
static uint8_t byte(float x) { x = withinf(x, 0.f, 1.f) * 255.f + 0.5f; return x > 0.f ? (uint8_t)x : 0; }

// ---- the sheet
typedef struct {
    Mem *own;
    const EffectAsk *ask;
    unsigned threads;
    Window win;
    size_t n, cols, size[2], sheet[2], across, some, per[2], wide[2], film[2];
    Frames frames;
    int which;                   // of the pictures, the one that is made now
    float most, t;
    Pxs late;
    size_t at;
    Bytes px;
    EffectFrames one;
} Sheet;

static void taken(void *of, size_t i, const Cloud *c, const PlumeMoved *moved) {
    Sheet *g = of;
    // One that is over is gone by its last frame.
    float on = 1.f;
    if (!g->ask->looped && g->n >= 8) { float t = (1.f - (float)i / (float)(g->n - 1)) / 0.4f; if (t < 1.f) on = t * t * (3.f - 2.f * t); }
    Frame f = {.px = look(g->own, c, g->ask, on, g->win, g->size, g->threads)};
    if (g->ask->vectors) f.way = ways(g->own, moved, g->win, g->size, g->ask->pace);
    PUSH(g->own, g->frames, f);
}
enum { COLOR, LIT, UNLIT, MOVES, NORMAL };
static Shade dot_of(const Sheet *g, size_t k, size_t i) {
    const Frame *f = &AT(g->frames, k);
    const Px *p = &AT(f->px, i);
    float t = 1.f / mostf(p->there, 1e-3f);
    switch (g->which) {
        // Colours run on past the edge of what is there, or a game's filter would draw a dark rim round it.
        case COLOR: { Shade c = shown(p, g->ask); for (int j = 0; j < 3; j++) c.c[j] = srgb(leastf(c.c[j], 1.f)); return c; }
        case LIT: return (Shade){{p->six[0] * t, p->six[1] * t, p->six[2] * t, p->there}};
        case UNLIT: return (Shade){{p->six[3] * t, p->six[4] * t, p->six[5] * t, leastf(p->fire[0] + p->fire[1], 1.f)}};
        case MOVES: { V3 w = AT(f->way, i); return (Shade){{0.5f + w.c[0] / g->most * 0.5f, 0.5f + w.c[1] / g->most * 0.5f, 0.f, 1.f}}; }
        default: {
            // The way its light comes from most: what a flat shaded card can be lit by.
            float x = (p->six[0] - p->six[3]) * t * 1.6f, y = (p->six[1] - p->six[4]) * t * 1.6f, z = sqrtf(mostf(1.f - x * x - y * y, 0.05f)), l = sqrtf(x * x + y * y + z * z);
            return (Shade){{x / l * 0.5f + 0.5f, y / l * 0.5f + 0.5f, z / l * 0.5f + 0.5f, 1.f}};
        }
    }
}
static void filled(void *of, size_t from, size_t to) {
    const Sheet *g = of;
    for (size_t y = from; y < to; y++) {
        uint8_t *o = SPAN(g->px, y * g->sheet[0] * 4, g->sheet[0] * 4);
        for (size_t x = 0; x < g->sheet[0]; x++) {
            Shade c = dot_of(g, y / g->size[1] * g->cols + x / g->size[0], y % g->size[1] * g->size[0] + x % g->size[0]);
            for (int j = 0; j < 4; j++) o[x * 4 + (size_t)j] = byte(c.c[j]);
        }
    }
}
static void mixed(void *of, size_t from, size_t to) {
    Sheet *g = of;
    Px *a = SPAN(AT(g->frames, g->at).px, from, to - from);
    const Px *b = SPAN(g->late, from, to - from);
#define MIX(what) a[i].what = b[i].what + (a[i].what - b[i].what) * g->t
    for (size_t i = 0; i < to - from; i++) {
        MIX(there);
        for (int k = 0; k < 6; k++) MIX(six[k]);
        for (int k = 0; k < 2; k++) MIX(fire[k]);
    }
#undef MIX
}
static void filmed(void *of, size_t from, size_t to) {
    Sheet *g = of;
    size_t w = g->film[0], h = g->film[1];
    for (size_t k = from; k < to; k++) for (size_t i = 0; i < w * h; i++) {
        Shade c = shown(&AT(AT(g->frames, k).px, i / w * g->size[0] + i % w), g->ask);
        float back = 0.012f + 0.03f * (1.f - (float)(i / w) / (float)h);
        for (size_t j = 0; j < 3; j++) { float x = srgb(withinf(leastf(c.c[j], 1.f) * c.c[3] + back * (1.f - c.c[3]), 0.f, 1.f)) * 255.f + 0.5f; AT(AT(g->one, k), i * 3 + j) = x > 0.f ? x < 255.f ? (uint8_t)x : 255 : 0; }
    }
}
/// Eight of them on a dark and a light ground, to be looked at.
static void looked_at(void *of, size_t from, size_t to) {
    Sheet *g = of;
    for (size_t i = from; i < to; i++) {
        size_t x = i % g->wide[0], y = i / g->wide[0], pw = g->per[0], ph = g->per[1], k = y / ph * g->across + x / pw;
        k = (k < g->some ? k : g->some - 1) * g->n / g->some;
        size_t sx = x % pw * g->size[0] / pw, sy = y % ph * g->size[1] / ph, nx = g->size[0] / pw, ny = g->size[1] / ph;
        float c[4] = {0.f, 0.f, 0.f, 0.f};
        for (size_t j = 0; j < nx * ny; j++) {
            Shade q = shown(&AT(AT(g->frames, k).px, (sy + j / nx) * g->size[0] + sx + j % nx), g->ask);
            for (int a = 0; a < 3; a++) c[a] += leastf(q.c[a], 1.f) * q.c[3];
            c[3] += q.c[3];
        }
        float by = 1.f / (float)(nx * ny), back = 0.012f + 0.09f * (1.f - (float)y / (float)g->wide[1]);
        for (size_t a = 0; a < 3; a++) { float v = srgb(withinf(c[a] * by + back * (1.f - c[3] * by), 0.f, 1.f)) * 255.f + 0.5f; AT(g->px, i * 4 + a) = v > 0.f ? v < 255.f ? (uint8_t)v : 255 : 0; }
        AT(g->px, i * 4 + 3) = 255;
    }
}
static bool png(Mem *mem, Bytes px, const size_t size[2], Bytes *out, Wrong *w) {
    PngAsk ask = {.wide = (uint32_t)size[0], .high = (uint32_t)size[1], .kind = PNG_RGBA, .bits = 8, .how = PNG_SMALL};
    return png_write(mem, &ask, px.p, px.n, out, w);
}
static bool picture(Mem *mem, Sheet *g, int which, const char *end, EffectMade *out, Wrong *w) {
    g->which = which;
    SIZED(g->own, g->px, g->sheet[0] * g->sheet[1] * 4);
    share(g->sheet[1], 8, g->threads, filled, g);
    EffectPicture p = {.end = end};
    if (!png(mem, g->px, g->sheet, &p.png, w)) return false;
    PUSH(mem, out->pictures, p);
    return true;
}

static double rounded(float x, float by) { return round((double)x * (double)by) / (double)by; }
static size_t power(size_t n) { size_t p = 1; while (p < n) p *= 2; return p; }
static void said(JsonOut *o, const char *how, ...) __attribute__((format(printf, 2, 3)));
static void said(JsonOut *o, const char *how, ...) {
    char text[200];
    va_list a;
    va_start(a, how);
    vsnprintf(text, sizeof text, how, a);
    va_end(a);
    json_say(o, text);
}
static void two(JsonOut *o, const char *key, size_t a, size_t b) { json_key(o, key); json_open(o, '['); json_whole(o, a); json_whole(o, b); json_close(o, ']'); }
static void real(JsonOut *o, const char *key, double x) { json_key(o, key); json_real(o, x); }
static void word(JsonOut *o, const char *key, bool is_) { json_key(o, key); json_word(o, is_ ? "true" : "false"); }
/// What an engine needs to know of it, and what was found wrong with it.
static Text told(Mem *mem, const Sheet *g) {
    const EffectAsk *ask = g->ask;
    size_t n = g->n, w = g->size[0], h = g->size[1], rows = n / g->cols;
    float edge = 0.f, covers = 0.f, there = 0.f;
    // Where it starts to go: much of it there would be seen to end.
    size_t near = whole_of((float)w * BORDER * 1.2f);
    for (size_t k = 0; k < n; k++) {
        const Pxs *px = &AT(g->frames, k).px;
        for (size_t y = 0; y < h; y++) edge = mostf(mostf(edge, AT(*px, y * w + near).there), AT(*px, (y + 1) * w - 1 - near).there);
        for (size_t i = 0; i < px->n; i++) { covers += AT(*px, i).there; there = mostf(there, AT(*px, i).there); }
    }
    covers /= (float)(n * w * h);
    JsonOut o = json_out(mem, false);
    json_open(&o, '{');
    json_key(&o, "cols"), json_whole(&o, g->cols);
    json_key(&o, "rows"), json_whole(&o, rows);
    json_key(&o, "frames"), json_whole(&o, n);
    json_key(&o, "fps"), json_real32(&o, ask->fps);
    word(&o, "loop", ask->looped);
    two(&o, "size", g->sheet[0], g->sheet[1]);
    two(&o, "cell", w, h);
    real(&o, "seconds", rounded((float)n / ask->fps, 100.f));
    real(&o, "covers", rounded(covers * 100.f, 10.f));
    // Where a card's middle goes for the source to stand at a place.
    json_key(&o, "source");
    json_open(&o, '[');
    json_real(&o, rounded(-g->win.lo[0] / g->win.size[0], 1e3f));
    json_real(&o, rounded(1.f + g->win.lo[1] / g->win.size[1], 1e3f));
    json_close(&o, ']');
    json_key(&o, "findings");
    json_open(&o, '[');
    if (n != ask->frames) said(&o, "%zu frames, not %u: the sheet is full, %zu by %zu", n, ask->frames, g->cols, rows);
    if (edge > 0.75f) said(&o, "it goes out at the side of its frame (%.0f%% there): less wind, or another seed", (double)(edge * 100.f));
    if (there < 0.25f) said(&o, "it is hardly there (at most %.0f%%): thick=%.1f", (double)(there * 100.f), (double)(ask->thick * 2.5f));
    json_close(&o, ']');
    if (ask->vectors) real(&o, "motion_scale", rounded(g->most, 1e5f));
    json_key(&o, "unreal");
    json_open(&o, '{');
    two(&o, "SubImages", g->cols, rows);
    json_key(&o, "Lighting"), json_say(&o, ask->glow > 0.f ? "translucent; add the colour as emissive" : "translucent");
    json_key(&o, "sRGB");
    json_open(&o, '{');
    word(&o, "color", true);
    word(&o, "others", false);
    json_close(&o, '}');
    if (ask->vectors) real(&o, "MotionVectorScale", rounded(g->most, 1e5f));
    json_close(&o, '}');
    json_key(&o, "godot");
    json_open(&o, '{');
    json_key(&o, "particles_anim_h_frames"), json_whole(&o, g->cols);
    json_key(&o, "particles_anim_v_frames"), json_whole(&o, rows);
    word(&o, "particles_anim_loop", ask->looped);
    json_key(&o, "anim_speed"), json_whole(&o, 1);
    real(&o, "lifetime", rounded((float)n / ask->fps, 1e3f));
    json_close(&o, '}');
    json_close(&o, '}');
    return (Text){(const char *)o.to.p, o.to.n};
}

static bool drawn(Mem *mem, Sheet *g, EffectMade *out, Wrong *wrong_) {
    const EffectAsk *ask = g->ask;
    // A frame's shape goes by the kind; how large it is by how many the sheet holds. A sheet is full: rows and columns are powers of
    // two, as its sides are, so a frame is a whole number of pixels.
    size_t shape[2];
    g->win = window(ask, shape);
    size_t n = g->n = power(ask->frames), cols = ask->cols ? ask->cols : power(whole_of(ceilf(sqrtf((float)(n * shape[1]) / (float)shape[0]))));
    g->cols = cols = cols < n ? cols : n;
    size_t rows = n / cols, a = cols * shape[0], b = rows * shape[1], one = ask->size / (a > b ? a : b);
    g->size[0] = one * shape[0];
    g->size[1] = one * shape[1];
    if (g->size[0] < 16 || g->size[1] < 16) return file_wrong(wrong_, "%zu frames on a sheet of %u are %zu by %zu pixels each: fewer frames, or a larger size", n, ask->size, g->size[0], g->size[1]);
    g->sheet[0] = cols * g->size[0];
    g->sheet[1] = rows * g->size[1];
    Plume plume;
    if (!effect_plume(ask, g->size[1] > g->size[0] ? g->size[1] : g->size[0], &plume)) return file_wrong(wrong_, "no such effect");
    // One that goes round begins when it has settled, and its last frames give way to those before its first.
    size_t over = 0, first = ask->looped ? plume.full : ask->pace > 2.f ? 1 + whole_of(ask->pace * 0.5f) : 1;
    if (ask->looped) { over = n * 3 / 8; over = over < 1 ? 1 : over; }
    PlumeSteps steps = {0};
    for (size_t i = 0; i < n + over; i++) PUSH(g->own, steps, first + whole_of(roundf((float)i * ask->pace)));
    if (n > 1) for (size_t i = 1; i < steps.n; i++) if (AT(steps, i) == AT(steps, i - 1)) return file_wrong(wrong_, "effect `speed` is so low that frames repeat: 0.6 or more, or fewer frames");
    plume_blow(&plume, steps, (PlumeStands){0}, g->threads, taken, g);
    if (g->frames.n != n + over) return file_wrong(wrong_, "effect `speed` is no number that frames can go by");
    for (size_t i = 0; i < over; i++) {
        // Even in light all the way: the one goes as the other comes.
        Frame *f = &AT(g->frames, i), *late = &AT(g->frames, n + i);
        g->t = ((float)i + 1.f) / ((float)over + 1.f);
        g->at = i;
        g->late = late->px;
        share(f->px.n, 4096, g->threads, mixed, g);
        for (size_t j = 0; j < f->way.n; j++) for (int k = 0; k < 3; k++) AT(f->way, j).c[k] = AT(late->way, j).c[k] * (1.f - g->t) + AT(f->way, j).c[k] * g->t;
    }
    g->frames.n = n;
    g->most = 1e-5f;
    for (size_t k = 0; k < n; k++) for (size_t i = 0; i < AT(g->frames, k).way.n; i++) { V3 w = AT(AT(g->frames, k).way, i); if (w.c[2] > 0.02f) g->most = mostf(g->most, mostf(fabsf(w.c[0]), fabsf(w.c[1]))); }
    if (!picture(mem, g, COLOR, "", out, wrong_)) return false;
    if (ask->sixway && !(picture(mem, g, LIT, "_6P", out, wrong_) && picture(mem, g, UNLIT, "_6N", out, wrong_))) return false;
    if (ask->vectors && !picture(mem, g, MOVES, "_MV", out, wrong_)) return false;
    if (ask->normal && !picture(mem, g, NORMAL, "_N", out, wrong_)) return false;
    out->told = told(mem, g);
    // Over a dark ground a little lighter above, a loop three times round.
    if (ask->video) {
        for (int k = 0; k < 2; k++) out->film_size[k] = g->film[k] = g->size[k] / 2 * 2;
        for (size_t k = 0; k < n; k++) { Bytes f = {0}; SIZED(mem, f, g->film[0] * g->film[1] * 3); PUSH(g->own, g->one, f); }
        share(n, 1, g->threads, filmed, g);
        for (int go = 0; go < (ask->looped ? 3 : 1); go++) for (size_t k = 0; k < n; k++) PUSH(mem, out->film, AT(g->one, k));
    }
    size_t longer = g->size[0] > g->size[1] ? g->size[0] : g->size[1], per = longer < 192 ? longer : 192;
    g->some = n < 8 ? n : 8;
    g->across = g->some > 4 ? 4 : g->some;
    g->per[0] = per * g->size[0] / longer;
    g->per[1] = per * g->size[1] / longer;
    g->wide[0] = g->across * g->per[0];
    g->wide[1] = (g->some + g->across - 1) / g->across * g->per[1];
    SIZED(g->own, g->px, g->wide[0] * g->wide[1] * 4);
    share(g->wide[0] * g->wide[1], 1024, g->threads, looked_at, g);
    return png(mem, g->px, g->wide, &out->preview, wrong_);
}
bool effect_draw(Mem *mem, const EffectAsk *ask, unsigned threads, EffectMade *out, Wrong *w) {
    *out = (EffectMade){0};
    if (!ask->frames || ask->frames > 256 || ask->cols > 256 || (ask->cols & (ask->cols - 1)) || ask->size > 8192 || !(ask->pace * (float)ask->frames <= 4096.f)) return file_wrong(w, "an effect of more, or less, than there is room for");
    Mem own;
    mem_open(&own);
    Sheet g = {.own = &own, .ask = ask, .threads = threads};
    bool done = drawn(mem, &g, out, w);
    mem_close(&own);
    return done;
}

// ---- for a game's own shader
typedef struct { Mem *mem; const EffectAsk *ask; Window win; PlumeSteps steps; size_t cols, one; float goes; EffectOn on; void *of; unsigned threads; Bytes *out; } Numbers;
static void four(Bytes *to, size_t at, float a, float b, float c, float d) { uint8_t *o = SPAN(*to, at * 4, 4); o[0] = byte(a); o[1] = byte(b); o[2] = byte(c); o[3] = byte(d); }
static void counted(void *of, size_t i, const Cloud *cloud, const PlumeMoved *moved) {
    const Numbers *g = of;
    Mem own;
    mem_open(&own);
    size_t one = g->one, cols = g->cols, side = cols * one, half = one / 2, low = one / 4, all[2] = {one, one}, some[2] = {half, half};
    Pxs px = look(&own, cloud, g->ask, g->on(g->of, i), g->win, all, g->threads);
    for (size_t j = 0; j < px.n; j++) {
        Px p = AT(px, j);
        four(&g->out[0], (i / cols * one + j / one) * side + i % cols * one + j % one, p.there < 1e-3f ? 0.6f : p.six[5] / p.there, sqrtf(p.fire[0] * 2.f), sqrtf(p.fire[1] * 2.f), p.there);
    }
    static const int from[4] = {0, 1, 3, 2};
    for (size_t j = 0; j < half * half; j++) {
        size_t a = j / half * 2 * one + j % half * 2;
        const Px *q[4] = {&AT(px, a), &AT(px, a + 1), &AT(px, a + one), &AT(px, a + one + 1)};
        float there = q[0]->there + q[1]->there + q[2]->there + q[3]->there, v[4];
        for (int k = 0; k < 4; k++) v[k] = there < 1e-3f ? 0.5f : (q[0]->six[from[k]] + q[1]->six[from[k]] + q[2]->six[from[k]] + q[3]->six[from[k]]) / there;
        four(&g->out[1], (i / cols * half + j / half) * side / 2 + i % cols * half + j % half, v[0], v[1], v[2], v[3]);
    }
    V3s way = ways(&own, moved, g->win, some, i + 1 < g->steps.n ? (float)(AT(g->steps, i + 1) - AT(g->steps, i)) : 1.f);
    for (size_t j = 0; j < low * low; j++) {
        size_t x = j % low, y = j / low;
        // In its first moment a few points of it go far ahead of what is seen, and would draw it out into a ghost.
        V3 w = AT(way, y * 2 * half + x * 2);
        float slows = leastf(0.9f * g->goes / mostf(hypotf(w.c[0], w.c[1]), 1e-6f), 1.f), fire = 0.f, there = 0.f, w0 = w.c[0] * slows, w1 = w.c[1] * slows;
        for (size_t k = 0; k < 16; k++) { const Px *p = &AT(px, (y * 4 + k / 4) * one + x * 4 + k % 4); fire += (p->fire[0] + p->fire[1]) / 16.f; there += p->there / 16.f; }
        four(&g->out[2], (i / cols * low + y) * side / 4 + i % cols * low + x, 0.5f + 0.5f * w0 / g->goes, 0.5f - 0.5f * w1 / g->goes, sqrtf(fire * 2.f), there);
    }
    mem_close(&own);
}
bool effect_numbers(Mem *mem, const EffectAsk *ask, PlumeSteps steps, size_t cols, size_t one, float goes, EffectOn on, void *of, unsigned threads, Bytes out[3]) {
    size_t shape[2];
    Plume p;
    // A game shows it larger than it is: places finer than two of its pixels are not seen.
    if (!cols || !one || one % 4 || one > 4096 || cols > 4096 || !effect_plume(ask, (one * 2 + 2) / 3, &p)) return false;
    size_t all = cols * one * ((steps.n + cols - 1) / cols) * one * 4;
    for (int k = 0; k < 3; k++) { out[k] = (Bytes){0}; SIZED(mem, out[k], all >> (k * 2)); }
    Numbers g = {mem, ask, window(ask, shape), steps, cols, one, goes, on, of, threads, out};
    plume_blow(&p, steps, (PlumeStands){0}, threads, counted, &g);
    return true;
}
