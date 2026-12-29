// What an effect takes to a game: small pictures of what it is made of, by the same hand that draws it in a render, for a material to move,
// bend and colour; and in numbers what it was asked for. Nothing here is a film of it, but of what burns, bursts or splashes: the game's own
// shader and particles make that, at any size and from every side. The C of src/fx/maps.rs.
#include <stdarg.h>
#include <stdio.h>
#include "file/png.h"
#include "fx/in.h"

Text stuff_bare(Text name);               // stuff/stuff.h, whose own headers have another `Spot` than a picture's

#define MADE_BY "fx 7"                    // as src/fx/mod.rs has it: raised when what an effect looks like changes
#define FULL 4.f                          // how bright a channel that holds light is where it is full: it is kept by its root, for what is faint
static uint8_t byte_of(float x) { return x > 0.f ? (uint8_t)(leastf(x, 1.f) * 255.f + 0.5f) : 0; }
static float light(float x) { return sqrtf(mostf(x, 0.f) / FULL); }
static float about(float x) { return 0.5f + x * 0.35f; }                  // something about nothing, -1.4 to 1.4
static void put4(uint8_t *to, float a, float b, float c, float d) { to[0] = byte_of(a); to[1] = byte_of(b); to[2] = byte_of(c); to[3] = byte_of(d); }

// ---- a flat picture that lines are drawn into
/// What the line being drawn has given a pixel, and which line that was: where two pieces of one meet it is no brighter.
typedef struct { uint32_t line; float k; Cell4 c; } Was;
LIST(Was, Wases);
typedef struct { size_t wide, high; Cell4s v; Wases was; uint32_t line; } Flat;
static Flat flat_new(Mem *mem, size_t w, size_t h) {
    Flat f = {.wide = w, .high = h};
    SIZED(mem, f.v, w * h);
    SIZED(mem, f.was, w * h);
    return f;
}
/// From a place to a place in pixels, so wide and so bright at each. `round`: what leaves it at one side comes in at the other.
static void flat_draw(Flat *f, const float p[2][2], const float r[2], const Cell4 c[2], bool round) {
    int32_t w = (int32_t)f->wide, h = (int32_t)f->high, lo[2], hi[2];
    float far = mostf(mostf(r[0], r[1]), 0.6f) * 2.6f, d[2] = {p[1][0] - p[0][0], p[1][1] - p[0][1]}, long_ = mostf(d[0] * d[0] + d[1] * d[1], 1e-9f);
    for (int k = 0; k < 2; k++) { lo[k] = to_i32(floorf(leastf(p[0][k], p[1][k]) - far)); hi[k] = to_i32(ceilf(mostf(p[0][k], p[1][k]) + far)); }
    if (lo[1] < 0) lo[1] = 0;
    if (hi[1] > h - 1) hi[1] = h - 1;
    if (!round) { if (lo[0] < 0) lo[0] = 0; if (hi[0] > w - 1) hi[0] = w - 1; }
    for (int32_t y = lo[1]; y <= hi[1]; y++) for (int32_t x = lo[0]; x <= hi[0]; x++) {
        float q[2] = {(float)x + 0.5f - p[0][0], (float)y + 0.5f - p[0][1]}, t = withinf((q[0] * d[0] + q[1] * d[1]) / long_, 0.f, 1.f);
        float off = sqrtf(p2(q[0] - d[0] * t) + p2(q[1] - d[1] * t)), thin = r[0] + (r[1] - r[0]) * t, wide_ = mostf(thin, 0.6f), k = expf(-p2(off / wide_)) * thin / wide_;
        if (k < 1e-3f) continue;
        int32_t at = x % w;
        if (at < 0) at += w;
        size_t i = (size_t)y * f->wide + (size_t)at;
        Was *had = &AT(f->was, i);
        if (had->line != f->line) *had = (Was){.line = f->line};
        if (k <= had->k) continue;
        Cell4 now, *v = &AT(f->v, i);
        for (int n = 0; n < 4; n++) { now.c[n] = k * (c[0].c[n] + (c[1].c[n] - c[0].c[n]) * t); v->c[n] += now.c[n] - had->c.c[n]; }
        *had = (Was){f->line, k, now};
    }
}
/// Lines of light in the world: where a place of theirs lies on it in pixels, and what of a colour goes on which channel.
typedef struct { float scale; void (*at)(V3 p, float scale, float out[2]); Cell4 (*onto)(V3 c, int which); int which; } Onto;
static void flat_lines(Flat *f, const FxLine *l, size_t n, const Onto *o) {
    V3 end = NOUGHT;
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        V3 a = l[i].at[0];
        if (!any || end.c[0] != a.c[0] || end.c[1] != a.c[1] || end.c[2] != a.c[2]) f->line++;
        any = true;
        end = l[i].at[1];
        float p[2][2], r[2];
        Cell4 c[2];
        for (int k = 0; k < 2; k++) { o->at(l[i].at[k], o->scale, p[k]); r[k] = l[i].r[k] * o->scale; c[k] = o->onto(l[i].c[k], o->which); }
        flat_draw(f, p, r, c, false);
    }
    f->line++;
}
static void flat_lay(const Flat *f, Bytes *onto, size_t stride, size_t x0, size_t y0) {
    for (size_t i = 0; i < f->v.n; i++) {
        const float *v = f->v.p[i].c;
        size_t at = ((y0 + i / f->wide) * stride + x0 + i % f->wide) * 4;
        put4(SPAN(*onto, at, 4), light(v[0]), light(v[1]), light(v[2]), light(v[3]));
    }
}

// ---- those that are the same for all
/// Colours that say of each how much is core, main and edge: any three then colour it as a render would be.
static const V3 pure[3] = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}};
static void purely(FxAsk *a) { for (int k = 0; k < 3; k++) a->ramp[k] = pure[k]; }
static Eye straight(void) { return (Eye){.at = v3(0.f, -4.f, 0.f), .right = v3(1.f, 0.f, 0.f), .up = v3(0.f, 0.f, 1.f), .back = v3(0.f, -1.f, 0.f), .half = {0.5f, 0.5f}, .flat = true, .focus = 4.f}; }
static FxNow now_at(const FxAsk *a, const Eye *e, const FxHere *here, float time, unsigned threads) {
    return (FxNow){.ask = a, .time = time, .here = here, .moments = 1, .eye = e, .across = 1024, .exposure = 1.f, .threads = threads};
}

/// A picture before it is a file.
typedef struct { const char *what; size_t wide, high; Bytes px; } Map;
static Map map_new(Mem *mem, const char *what, size_t w, size_t h) {
    Map m = {what, w, h, {0}};
    SIZED(mem, m.px, w * h * 4);
    return m;
}
/// A square folded round a ball (an octahedron laid flat), each place on it by `each`.
static Map folded(Mem *mem, const char *what, size_t n, FxEach each, const void *of, unsigned threads) {
    Mem own;
    mem_open(&own);
    const FxSkin *s = fx_skin(&own, n, each, of, threads);
    Map m = map_new(mem, what, n, n);
    for (size_t i = 0; i < s->v.n; i++) { const float *v = s->v.p[i].c; put4(SPAN(m.px, i * 4, 4), v[0], v[1], v[2], v[3]); }
    mem_close(&own);
    return m;
}
typedef struct { const FxNoise *slow, *fast; } Airs;
static Cell4 skin_one(const void *of, V3 q) {
    const Airs *w = of;
    Cell4 b = fx_boil(w->slow, w->fast, q, 3.f, 0.f, 1.f);
    return (Cell4){{about(b.c[0]), b.c[1], light(b.c[2]), mostf(b.c[3], 0.f)}};
}
/// The skin of a burning ball: how thick its fire is, the gaps in it, the threads on it, and how its tongues are parted.
static Map skin(Mem *mem, unsigned threads) {
    Mem own;
    mem_open(&own);
    Airs w = {fx_noise(&own, 7919, 0.f, 1.f), fx_noise(&own, 7919 ^ 0x5a5a, 0.f, 2.f)};
    Map m = folded(mem, "Skin", 1024, skin_one, &w, threads);
    mem_close(&own);
    return m;
}

/// An orb as it is asked for, by itself.
static FxAsk plain_orb(Mem *mem) {
    const JsonPair said[1] = {{"kind", 4, {.kind = JSON_TEXT, .n = 3, .text = "orb"}}};
    Json v = {.kind = JSON_OBJECT, .n = 1, .pairs = said};
    FxAsk a;
    if (!fx_read(star_open(mem, NULL), &v, T(""), &a)) give_up("an orb that is none by itself");
    purely(&a);
    return a;
}
enum { WISP = 256 };
// From just inside the ball to where the longest ends; brighter than in a render, where many lie over each other.
static void wisp_at(V3 p, float scale, float out[2]) { out[0] = (float)WISP / 2.f + p.c[0] * scale; out[1] = (float)WISP - (p.c[2] - 0.93f) * scale; }
static Cell4 thrice(V3 c, int which) { (void)which; return (Cell4){{c.c[0] * 3.f, c.c[1] * 3.f, c.c[2] * 3.f, 0.f}}; }
/// Eight wisps, each from the middle of its foot upward: core, main, edge, and how far along it a place is.
static Map wisps(Mem *mem, unsigned threads) {
    enum { SOME = 40 };
    (void)threads;
    Mem own;
    mem_open(&own);
    FxAsk a = plain_orb(&own);
    const FxNoise *noise = fx_noise(&own, 7919, 0.f, 1.f);
    // The eight that stand highest of so many.
    FxLines all[SOME] = {0};
    float high[SOME];
    int order[SOME];
    for (int i = 0; i < SOME; i++) {
        fx_wisp(&own, &a, (uint32_t)i, v3(0.f, 0.f, 1.f), NOUGHT, 1.f, 0.25f, noise, &all[i]);
        float sum = -0.f;
        for (size_t j = 0; j < all[i].n; j++) sum += all[i].p[j].at[1].c[2];
        high[i] = sum / (float)all[i].n;
        int j = i;
        for (; j && SPOT(high, order[j - 1]) < high[i]; j--) order[j] = order[j - 1];
        order[j] = i;
    }
    Map m = map_new(mem, "Wisps", 4 * WISP, 2 * WISP);
    for (size_t i = 0; i < 8; i++) {
        Flat f = flat_new(&own, WISP, WISP);
        const FxLines *l = &SPOT(all, order[i]);
        flat_lines(&f, l->p, l->n, &(Onto){(float)WISP / 1.7f, wisp_at, thrice, 0});
        flat_lay(&f, &m.px, m.wide, i % 4 * WISP, i / 4 * WISP);
    }
    for (size_t i = 0; i < m.wide * m.high; i++) AT(m.px, i * 4 + 3) = byte_of(1.f - (float)(i / m.wide % WISP) / (float)WISP);
    mem_close(&own);
    return m;
}

/// Threads that wind along it and meet themselves at its ends: two sheaves, the veils round them, and the strokes of a brush.
static Map strands(Mem *mem, unsigned threads) {
    enum { W = 1024, H = 256, FINE = 256 };
    (void)threads;
    Mem own;
    mem_open(&own);
    const FxNoise *noise = fx_noise(&own, 31, 0.f, 1.f);
    Flat f = flat_new(&own, W, H);
    // A thread through its places, `x` (0 to 1) along: how high it is there, -1 to 1, and how bright.
#define THREAD(channel, r_, Y, K) do { \
        f.line++; \
        float was_[2] = {0.f}, had_ = 0.f; \
        for (int i_ = 0; i_ <= FINE; i_++) { \
            float x = (float)i_ / (float)FINE, at_[2] = {x * (float)W, (0.5f + 0.5f * (Y)) * (float)H}, lit_ = (K); \
            if (i_) { \
                float p_[2][2] = {{was_[0], was_[1]}, {at_[0], at_[1]}}, w_[2] = {(r_), (r_)}; \
                Cell4 c_[2] = {0}; \
                c_[0].c[channel] = had_; \
                c_[1].c[channel] = lit_; \
                flat_draw(&f, p_, w_, c_, true); } \
            was_[0] = at_[0]; \
            was_[1] = at_[1]; \
            had_ = lit_; \
        } } while (0)
    for (uint32_t channel = 0; channel < 2; channel++) for (uint32_t i = 0; i < 26; i++) {
#define U(k) luck(77 + channel, i, k)
        float turns = i % 4 ? (1.f + floorf(U(0) * 2.99f)) * (i % 2 ? -1.f : 1.f) : 0.f, rho = 0.1f + 0.8f * U(1), side = U(2), apart = U(3) * 16.f;
        float pulses = 1.f + floorf(U(4) * 3.99f), r = 0.7f + 1.5f * U(5) * U(5), u6 = U(6), k7 = 0.35f + 0.65f * U(7);
        // Round a ring of the noise, so that its end is its beginning.
#define SWAY ({ Turn t_ = turn_of(TAU_F * x); 0.18f * fx_noise_at(noise, v3(t_.c * 0.8f, t_.s * 0.8f, apart)) + 0.05f * fx_noise_at(noise, v3(x * 16.f, apart, 6.f)); })
        THREAD(channel, r, withinf(rho * cosf(TAU_F * (turns * x + side)) + SWAY, -0.97f, 0.97f), (0.12f + 0.88f * step(0.2f, 1.f, sinf(TAU_F * (pulses * x + u6)))) * k7 * 1.6f);
#undef SWAY
#undef U
    }
    for (uint32_t i = 0; i < 9; i++) {
#define U(k) luck(79, i, k)
        float at = ((float)i + U(0)) / 4.5f - 1.f, apart = U(1) * 16.f, r = 7.f + 16.f * U(2), k3 = 0.35f + 0.65f * U(3);
        THREAD(2, r, ({ Turn t_ = turn_of(TAU_F * x); withinf(at * 0.7f + 0.25f * fx_noise_at(noise, v3(t_.c, t_.s, apart)), -0.8f, 0.8f); }),
            step(-0.3f, 0.7f, fx_noise_at(noise, v3(cosf(TAU_F * x) * 1.4f, sinf(TAU_F * x) * 1.4f, apart + 9.f))) * k3);
#undef U
    }
    for (uint32_t i = 0; i < 52; i++) {
#define U(k) luck(80, i, k)
        float pulses = 1.f + floorf(U(0) * 2.99f), r = (0.5f + 0.85f * U(1)) * (float)H / 104.f, y = ((float)i + 0.5f) / 26.f - 1.f, k2 = 0.12f + 0.88f * p3(U(2)), u3 = U(3);
        THREAD(3, r, y, k2 * (0.75f + 0.25f * sinf(TAU_F * (pulses * x + u3))) * 1.4f);
#undef U
    }
#undef THREAD
    Map m = map_new(mem, "Threads", W, H);
    flat_lay(&f, &m.px, W, 0, 0);
    mem_close(&own);
    return m;
}

/// Air, that meets itself on every side: two clouds, folds, and a finer grain.
enum { FLOW = 512 };
typedef struct { const FxNoise *a, *b; uint8_t *to; } Flowing;
static void flow_some(void *of, size_t from, size_t to) {
    const Flowing *w = of;
    for (size_t i = from; i < to; i++) {
        V3 p = v3((float)(i % FLOW) / (float)FLOW * 16.f, (float)(i / FLOW) / (float)FLOW * 16.f, 0.5f);
        put4(w->to + i * 4, about(fx_noise_cloudy(w->a, p, 4)), about(fx_noise_cloudy(w->b, p, 4)), fx_noise_veins(w->a, v3(p.c[0], p.c[1], 7.5f), 3), about(fx_noise_at(w->b, v3(p.c[0] * 4.f, p.c[1] * 4.f, 2.5f))));
    }
}
static Map flow(Mem *mem, unsigned threads) {
    Mem own;
    mem_open(&own);
    Map m = map_new(mem, "Flow", FLOW, FLOW);
    share((size_t)FLOW * FLOW, 4096, threads, flow_some, &(Flowing){fx_noise(&own, 5, 0.f, 1.f), fx_noise(&own, 6, 0.f, 1.f), m.px.p});
    mem_close(&own);
    return m;
}

/// Eight balls of folded smoke, two rows of four, as light finds them: how much gets to what is seen of each from above and from below, how
/// much of what is seen is a fold's dark side, and how much of it is there. The game sends up many of them, each turned over by chance, and
/// lights them by the sun and by the fire they come from.
enum { PUFF = 256, V = 96 };
#define PER (5.5f * 2.f / (float)V)
static float puff_q(size_t i) { return ((float)i + 0.5f) / (float)V * 2.f - 1.f; }
static float puff_thick(const FxNoise *noise, size_t i) {
    V3 p = v3(puff_q(i % V), puff_q(i / V % V), puff_q(i / V / V)), bent = fx_noise_push(noise, v3(p.c[0] * 1.3f + 3.f, p.c[1] * 1.3f, p.c[2] * 1.3f)), b;
    for (int k = 0; k < 3; k++) b.c[k] = p.c[k] + bent.c[k] * 0.22f;
    // Lobes on lobes: a ball pushed about by slow air, and eaten into by quick.
    float lobes = 1.f - fabsf(fx_noise_cloudy(noise, v3(b.c[0] * 2.6f, b.c[1] * 2.6f, b.c[2] * 2.6f + 9.f), 1)) * 1.7f;
    float fine = 1.f - fabsf(fx_noise_cloudy(noise, v3(b.c[0] * 6.1f, b.c[1] * 6.1f, b.c[2] * 6.1f + 5.f), 3)) * 1.8f;
    return step(0.f, 0.55f, 0.52f - len(b) + 0.24f * lobes + 0.17f * fine) * (withinf(1.f - len(p), 0.f, 0.12f) / 0.12f);
}
/// What light has come through on its way down, or up. `lets`: how much each place lets through.
static Floats puff_through(Mem *mem, const Floats *lets, bool up) {
    Floats out = {0};
    SIZED(mem, out, (size_t)V * V * V);
    FILL(out, 1.f);
    for (size_t j = 1; j < V; j++) {
        size_t z = up ? V - 1 - j : j, was = up ? V - j : j - 1;
        for (size_t y = 0; y < V; y++) for (size_t x = 0; x < V; x++) {
            // It spreads as it goes, or it draws lines down the smoke.
            static const int aside[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            float s = 0.f, n = 0.f;
            for (int e = 0; e < 5; e++) {
                size_t x1 = x + (size_t)aside[e][0], y1 = y + (size_t)aside[e][1];         // one less than nothing is more than all
                if (x1 >= V || y1 >= V) continue;
                size_t i = x1 + V * (y1 + V * was);
                s = s + AT(out, i) * AT(*lets, i);
                n = n + 1.f;
            }
            AT(out, x + V * (y + V * z)) = s / n;
        }
    }
    return out;
}
static float puff_at(const Floats *v, size_t x, size_t y, size_t z, float fx, float fz) {
#define P(a, b) AT(*v, (x + (a) < V - 1 ? x + (a) : V - 1) + V * (y + V * (z + (b) < V - 1 ? z + (b) : V - 1)))
    return (P(0, 0) * (1.f - fx) + P(1, 0) * fx) * (1.f - fz) + (P(0, 1) * (1.f - fx) + P(1, 1) * fx) * fz;
#undef P
}
static void puff_some(void *of, size_t from, size_t to) {
    Bytes *out = of;
    for (size_t k = from; k < to; k++) {
        Mem own;
        mem_open(&own);
        const FxNoise *noise = fx_noise(&own, 3301 + (uint32_t)k * 17, 0.f, 1.f);
        Floats thick = {0}, through = {0};
        SIZED(&own, thick, (size_t)V * V * V);
        SIZED(&own, through, thick.n);
        for (size_t i = 0; i < thick.n; i++) { thick.p[i] = puff_thick(noise, i); through.p[i] = expf(-thick.p[i] * PER); }
        Floats above = puff_through(&own, &through, true), below = puff_through(&own, &through, false);
        for (size_t i = 0; i < (size_t)PUFF * PUFF; i++) {
            float x = (float)(i % PUFF) / (float)PUFF * (float)V - 0.5f, z = (float)(PUFF - 1 - i / PUFF) / (float)PUFF * (float)V - 0.5f;
            size_t x0 = whole_of(withinf(x, 0.f, (float)V - 1.001f)), z0 = whole_of(withinf(z, 0.f, (float)V - 1.001f));
            float fx = withinf(x - (float)x0, 0.f, 1.f), fz = withinf(z - (float)z0, 0.f, 1.f), lets = 1.f, c[3] = {0.f};
            for (size_t y = 0; y < V; y++) {
                float d = puff_at(&thick, x0, y, z0, fx, fz);
                if (d <= 0.f) continue;
                float e = expf(-d * PER), much = lets * (1.f - e);
                c[0] = c[0] + much * puff_at(&above, x0, y, z0, fx, fz);
                c[1] = c[1] + much * puff_at(&below, x0, y, z0, fx, fz);
                c[2] = c[2] + much * (float)y / (float)V;
                lets *= e;
            }
            float a = 1.f - lets, by = 1.f / mostf(a, 1e-3f);
            put4(SPAN(*out, ((k / 4 * PUFF + i / PUFF) * 4 * PUFF + k % 4 * PUFF + i % PUFF) * 4, 4), sqrtf(c[0] * by), sqrtf(c[1] * by), step(0.15f, 0.6f, c[2] * by), a);
        }
        mem_close(&own);
    }
}
static Map puffs(Mem *mem, unsigned threads) {
    Map m = map_new(mem, "Puffs", 4 * PUFF, 2 * PUFF);
    share(8, 1, threads, puff_some, &m.px);
    return m;
}

// ---- an effect's own
/// The way it goes from its first place to its last, as far as the recipe says them in metres.
static void way(const FxAsk *a, Curve *out) {
    static const V3 falls[2] = {{{0.f, 0.f, 3.f}}, {{0.f, 0.f, 0.f}}}, off[2] = {{{0.f, 0.f, 0.f}}, {{0.f, -2.f, 0.f}}};
    Mem own;
    mem_open(&own);
    V3s said = {0};
    bool all = true;
#define SAID(s) do { all &= !(s).of; PUSH(&own, said, (s).at); } while (0)
    for (size_t i = 0; i < a->path.n; i++) SAID(AT(a->path, i));
    if (!a->path.n && a->has_at) SAID(a->at);
    if (!a->path.n && a->has_to) SAID(a->to);
#undef SAID
    // From a hand to another thing: how far is the game's to say.
    if (all && said.n > 1) fx_curve(said.p, said.n, a->bend * 0.25f, out);
    else fx_curve(a->kind == FX_LIGHTNING ? falls : off, 2, a->bend * 0.25f, out);
    mem_close(&own);
}
enum { BOLT_W = 1024, BOLT_H = 512 };
static void bolt_at(V3 p, float scale, float out[2]) { out[0] = p.c[0] * scale; out[1] = (float)BOLT_H / 2.f + p.c[2] * scale; }
static Cell4 edge_thrice(V3 c, int which) { (void)which; return (Cell4){{c.c[0], c.c[1], c.c[2] * 3.f, 0.f}}; }
typedef struct { const FxAsk *a; float along; Bytes *out; } Bolts;
static void bolts_some(void *of, size_t from, size_t to) {
    const Bolts *w = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        FxAsk ask = *w->a;
        purely(&ask);
        ask.seed += (uint32_t)i * 101;
        ask.source = ask.strike = false;
        ask.bend = ask.time = 0.f;
        V3 at[2] = {NOUGHT, v3(w->along, 0.f, 0.f)};
        Eye e = straight();
        FxHere here = {.at = {at, 2, 2}};
        FxNow now = now_at(&ask, &e, &here, 1e-4f, 1);
        FxGlow g = fx_lightning(&own, &now);
        Flat f = flat_new(&own, BOLT_W, BOLT_H);
        const FxLines *l = &AT(g.lines, 0);
        flat_lines(&f, l->p, l->n, &(Onto){(float)BOLT_W / w->along, bolt_at, edge_thrice, 0});
        flat_lay(&f, w->out, 2 * BOLT_W, i % 2 * BOLT_W, i / 2 * BOLT_H);
        mem_close(&own);
    }
}
/// Four bolts, two and two, each from its left end to its right: core, main and edge, that three times as bright as it is, for it is faint
/// and would have few of the picture's steps.
static Map bolts(Mem *mem, const FxAsk *a, unsigned threads) {
    Curve c;
    way(a, &c);
    Map m = map_new(mem, "Bolts", 2 * BOLT_W, 2 * BOLT_H);
    share(4, 1, threads, bolts_some, &(Bolts){a, mostf(c.along, a->size * 4.f), &m.px});
    return m;
}
enum { SIGNS = 1024 };
static void sign_at(V3 p, float scale, float out[2]) { out[0] = (float)SIGNS / 2.f + p.c[0] * scale; out[1] = (float)SIGNS / 2.f - p.c[1] * scale; }
static Cell4 all_on(V3 c, int which) { Cell4 o = {{0.f}}; o.c[which & 3] = c.c[0] + c.c[1] + c.c[2]; return o; }
/// What is written on a ring: the signs, the star, the hoops and the marks, a channel each, for they turn apart.
static Map signs(Mem *mem, const FxAsk *a, unsigned threads) {
    (void)threads;
    Mem own;
    mem_open(&own);
    FxAsk ask = *a;
    purely(&ask);
    ask.to_eye = false;
    ask.facing = v3(0.f, 0.f, 1.f);
    ask.size = 2.f;
    ask.time = 0.f;
    V3 nowhere = NOUGHT;
    Eye e = straight();
    FxHere here = {.at = {&nowhere, 1, 1}};
    FxNow now = now_at(&ask, &e, &here, 0.f, 1);
    size_t at[5];             // where the band begins, the hoops, the signs, the marks and the star
    FxLines l = fx_signs(&own, &now, 0, true, at);
    Flat f = flat_new(&own, SIGNS, SIGNS);
    static const int which[4] = {2, 0, 3, 1};
    for (int k = 0; k < 4; k++) {
        size_t many = at[k + 1] - at[k];
        flat_lines(&f, SPAN(l, at[k], many), many, &(Onto){(float)SIGNS / 2.12f, sign_at, all_on, which[k]});
    }
    Map m = map_new(mem, "Signs", SIGNS, SIGNS);
    flat_lay(&f, &m.px, SIGNS, 0, 0);
    mem_close(&own);
    return m;
}
typedef struct { const FxCells *c; const FxNoise *slow; uint32_t seed; } Walled;
static Cell4 cell_one(const void *of, V3 q) {
    const Walled *w = of;
    bool any = w->c->times > 0;
    uint32_t who = 0;
    float edge = any ? fx_cells_at(w->c, q, &who) : 1.f;
    return (Cell4){{edge * 2.f, (floorf(luck(w->seed, who, 0) * 16.f) + 0.5f) / 16.f, about(fx_noise_cloudy(w->slow, mul(q, 1.7f), 3)), any ? 1.f : 0.f}};
}
/// The cells of a shield: how far off its wall a place in one is, which of sixteen sorts it is (so far apart that a game's compressed picture
/// cannot mix them up), a cloud, and whether there are cells at all. So large that a wall is two or three pixels of it wide.
static Map cells(Mem *mem, const FxAsk *a, unsigned threads) {
    Mem own;
    mem_open(&own);
    Walled w = {fx_cells(&own, a->cells, threads), fx_noise(&own, a->seed * 7919u, 0.f, 1.f), a->seed};
    Map m = folded(mem, "Cells", 2048, cell_one, &w, threads);
    mem_close(&own);
    return m;
}
static Map shapes(Mem *mem, const FxAsk *a, unsigned threads) { (void)threads; return (Map){"Shapes", 1024, 1024, fx_flying_shapes(mem, a, 1024)}; }
static Map splash(Mem *mem, const FxAsk *a, unsigned threads) { return (Map){"Film", FX_WATER_SIDE * FX_WATER_WIDE, FX_WATER_SIDE * FX_WATER_WIDE, fx_water_film(mem, a, threads)}; }

// ---- films of fire
/// The most a flame's film holds of its core, main and edge colours and of how blue it is. There is far less of the last three than of the
/// first: with one measure for all, the edge had 60 of the 255 steps a picture has.
static const float film_full[4] = {5.f, 3.f, 0.6f, 0.8f};
static uint8_t film_byte(void *of, size_t k, float x) { (void)of; return byte_of(sqrtf(mostf(x, 0.f) / SPOT(film_full, k))); }
/// How long a flame's film is: as many pictures as it has, quick for one that is torn.
static float film_s(const FxAsk *a) { return (float)(FX_FLAME_SIDE * FX_FLAME_SIDE) / (a->like.churn > 0.f ? 30.f : 16.f); }
/// A flame that goes on and on, upright in still air: the game leans it.
static Map film(Mem *mem, const FxAsk *a, unsigned threads) {
    FxAsk ask = *a;
    purely(&ask);
    ask.wind = NOUGHT;
    ask.round = film_s(a);
    ask.speed = 1.f;
    ask.time = 0.f;
    Eye e = straight();
    return (Map){"Film", FX_FLAME_SIDE * FX_FLAME_WIDE, FX_FLAME_SIDE * FX_FLAME_WIDE, fx_flame_film(mem, &ask, &e, film_byte, NULL, threads)};
}

/// Of the film of a fire that is torn: pictures a side and how wide each is, and how wide each is of how it goes. Steps of the air from one
/// of its pictures to the next, and how far, in a picture's width and height, what is seen may have gone by then.
enum { SIDE = 8, BLAZE = 512, SMALL = 128, PACE = 3, FILMS = SIDE * SIDE, OVER = FILMS * 3 / 8 };
#define GOES 0.16f
/// How long that film is: as fast as a fire so large burns, and a little slower, for an eye that sees it on a screen.
static float blaze_s(const FxAsk *a) { return (float)(FILMS * PACE) / BURN_CLIMB * fx_climbs(a->size) * 1.3f; }
typedef struct { Mem *mem; size_t px; float w, h; unsigned threads; BurnSeens frames[FILMS]; const BurnSeen *now; BurnSeen *had; float t; Bytes film, way; } Blaze;
static void blaze_mixed(void *of, size_t from, size_t to) {
    const Blaze *w = of;
    float t = w->t;
    for (size_t i = from; i < to; i++) {
        BurnSeen *a = &w->had[i];
        const BurnSeen *b = &w->now[i];
        float x = a->c[3] * t, y = b->c[3] * (1.f - t);
        for (int k = 0; k < 2; k++) a->way[k] = x + y > 0.f ? (a->way[k] * x + b->way[k] * y) / (x + y) : 0.f;
        for (int k = 0; k < 4; k++) a->c[k] = a->c[k] * t + b->c[k] * (1.f - t);
    }
}
/// Its last pictures give way to those before its first, so that it goes round.
static void blaze_each(void *of, size_t i, BurnSeens seen) {
    Blaze *w = of;
    if (i < FILMS) {
        SIZED(w->mem, w->frames[i], seen.n);
        copy(w->frames[i].p, seen.p, seen.n * sizeof *seen.p);
        return;
    }
    BurnSeens *had = &SPOT(w->frames, i - FILMS);
    if (had->n != seen.n) give_up("a picture of a fire of another size");
    w->now = seen.p;
    w->had = had->p;
    w->t = (float)(i - FILMS + 1) / (float)(OVER + 1);
    share(seen.n, 16384, w->threads, blaze_mixed, w);
}
static void blaze_film(void *of, size_t from, size_t to) {
    Blaze *w = of;
    size_t px = w->px;
    for (size_t i = from; i < to; i++) {
        size_t x = i % (SIDE * px), y = i / (SIDE * px);
        const float *c = AT(SPOT(w->frames, y / px * SIDE + x / px), y % px * px + x % px).c;
        put4(SPAN(w->film, i * 4, 4), sqrtf(c[0] / film_full[0]), sqrtf(c[1] / film_full[1]), sqrtf(c[2] / film_full[2]), c[3]);
    }
}
/// How it goes is a smooth thing, and goes on a little past where there is any, where a game looks from the picture before. With it, as
/// smooth, how bright it is round there and how much of it there is: the light it has round it.
static void blaze_way(void *of, size_t from, size_t to) {
    Blaze *w = of;
    size_t px = w->px, k = px / SMALL;
    for (size_t i = from; i < to; i++) {
        size_t x = i % (SIDE * SMALL), y = i / (SIDE * SMALL);
        const BurnSeens *f = &SPOT(w->frames, y / SMALL * SIDE + x / SMALL);
        float sum[2] = {0.f}, all = 1e-6f, near[3] = {0.f};
        for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
            size_t x1 = x % SMALL + (size_t)dx, y1 = y % SMALL + (size_t)dy;               // less than nothing is more than all
            if (x1 >= SMALL || y1 >= SMALL) continue;
            const BurnSeen *s = &AT(*f, (y1 * k + k / 2) * px + x1 * k + k / 2);
            float round = expf(-0.35f * (float)(dx * dx + dy * dy)), much = (s->c[3] + 1e-4f) * round;
            for (int j = 0; j < 2; j++) sum[j] = sum[j] + s->way[j] * much;
            all += much;
            near[0] = near[0] + round * (s->c[0] / film_full[0] + s->c[1] / film_full[1]);
            near[1] = near[1] + round * s->c[3];
            near[2] = near[2] + round;
        }
#define GO(v, over) (0.5f + 0.5f * (v) / all * (float)PACE / (over) / GOES)
        put4(SPAN(w->way, i * 4, 4), GO(sum[0], w->w), GO(sum[1], w->h), sqrtf(near[0] / near[2]), near[1] / near[2]);
#undef GO
    }
}

// ---- what is made and what is kept
typedef struct { Mem *mem; const FxAsk *a; const FxKeep *keep; unsigned threads; FxPictures *out; } Make;
static Text words(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));
static Text words(Mem *mem, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) give_up("words that cannot be put together");
    Bytes to = {0};
    SIZED(mem, to, (size_t)n + 1);
    vsnprintf((char *)to.p, to.n, how, b);
    va_end(b);
    return (Text){(const char *)to.p, (size_t)n};
}
static Bytes png_of(Mem *mem, const Map *m) {
    Bytes out = {0};
    Wrong wrong;
    PngAsk ask = {.wide = (uint32_t)m->wide, .high = (uint32_t)m->high, .kind = PNG_RGBA, .bits = 8, .how = PNG_QUICK};
    if (!png_write(mem, &ask, m->px.p, m->px.n, &out, &wrong)) give_up("a picture in memory");
    return out;
}
static void put_png(const Make *w, const char *name, const char *what, Bytes png) { PUSH(w->mem, *w->out, (FxPicture){name, what, png}); }
/// The name of a picture that is this effect's own.
static const char *name_own(const Make *w, const char *what) { Text n = stuff_bare(w->a->name); return words(w->mem, "T_FX_%.*s_%s.png", (int)n.n, n.p, what).p; }
static bool kept(const Make *w, Text key, Bytes *png) { return w->keep && w->keep->had(w->keep->of, key, w->mem, png); }
static void keeps(const Make *w, Text key, Bytes png) { if (w->keep) w->keep->put(w->keep->of, key, png.p, png.n); }
static void own_map(const Make *w, Map (*make)(Mem *, const FxAsk *, unsigned)) {
    Mem own;
    mem_open(&own);
    Map m = make(&own, w->a, w->threads);
    put_png(w, name_own(w, m.what), m.what, png_of(w->mem, &m));
    mem_close(&own);
}
/// Those that are the same for all have the same name and bytes in every recipe.
static void of_all(const Make *w, const char *what, Map (*make)(Mem *, unsigned)) {
    Text key = words(w->mem, MADE_BY " %s", what);
    Bytes png = {0};
    if (!kept(w, key, &png)) {
        Mem own;
        mem_open(&own);
        Map m = make(&own, w->threads);
        png = png_of(w->mem, &m);
        mem_close(&own);
        keeps(w, key, png);
    }
    put_png(w, words(w->mem, "T_FX_%s.png", what).p, what, png);
}
static uint32_t bits(float x) { uint32_t u; memcpy(&u, &x, 4); return u; }
/// The film of a torn fire, by the air that carries it (fluid/burn.c): how much there is of its core's colour, its own and its edge's, by
/// `film_full`, and how much it hides; and how far what is seen goes until the next picture. It goes by its shape and not by its size, its
/// colours or how bright it is, so it is made once for all that differ in no more than those.
static void blaze(const Make *w, const FxAsk *a, size_t px, const char *const what[2]) {
    const FxLike *like = &a->like;
    float card[3];
    fx_flame_card(like, a->wide, card);
    // A torch's is of one tongue: thinner, or it is a ball.
    bool one = like->base < 0.2f;
    float base = like->base * a->wide;
    Burn b = {one ? base * 0.8f : base, one ? like->slim * 0.62f : like->slim, card[0] / 2.f, card[1] - card[2], card[2] + 0.04f, like->churn * sqrtf(a->wild), 77.f, one ? 46.f : 27.f, a->seed};
    const float is[] = {card[0], card[1], card[2], b.base, b.slim, b.side, b.high, b.low, b.churn, b.cells, b.burns};
    char said[9 * sizeof is / sizeof *is + 1] = "";
    for (size_t i = 0; i < sizeof is / sizeof *is; i++) snprintf(said + 9 * i, sizeof said - 9 * i, "%08x ", bits(is[i]));
    Text key[2];
    Bytes png[2] = {0};
    for (int k = 0; k < 2; k++) key[k] = words(w->mem, "burn 3 %s%u %zu %s", said, b.seed, px, k ? "Way" : "Film");
    if (!kept(w, key[0], &png[0]) || !kept(w, key[1], &png[1])) {
        Mem own;
        mem_open(&own);
        Blaze *z = one_of(&own, sizeof *z);
        z->mem = &own;
        z->px = px;
        z->w = card[0];
        z->h = card[1];
        z->threads = w->threads;
        PlumeSteps steps = {0};
        for (size_t i = 0; i < FILMS + OVER; i++) PUSH(&own, steps, 90 + i * PACE);
        const float lo[2] = {-card[0] / 2.f, -card[2]}, room[2] = {card[0], card[1]};
        const size_t size[2] = {px, px};
        burn_looks(&b, steps, lo, room, size, w->threads, blaze_each, z);
        Map m[2] = {map_new(&own, "Film", SIDE * px, SIDE * px), map_new(&own, "Way", SIDE * SMALL, SIDE * SMALL)};
        z->film = m[0].px;
        z->way = m[1].px;
        share(z->film.n / 4, 16384, w->threads, blaze_film, z);
        share(z->way.n / 4, 4096, w->threads, blaze_way, z);
        for (int k = 0; k < 2; k++) { png[k] = png_of(w->mem, &m[k]); keeps(w, key[k], png[k]); }
        mem_close(&own);
    }
    for (int k = 0; k < 2; k++) put_png(w, name_own(w, what[k]), what[k], png[k]);
}
static void blast(const Make *w) {
    static const char *const what[3] = {"Film", "Sides", "Way"};
    Text key[3];
    Bytes png[3] = {0};
    bool all = true;
    for (int k = 0; k < 3; k++) {
        key[k] = words(w->mem, MADE_BY " blast %u %08x %d %s", w->a->seed, bits(w->a->smoke), w->a->dust > 0.f, what[k]);
        all = all && kept(w, key[k], &png[k]);
    }
    if (!all) {
        Mem own;
        mem_open(&own);
        Bytes px[3] = {0};
        fx_blast_film(&own, w->a, w->threads, px);
        for (size_t k = 0; k < 3; k++) {
            size_t side = (size_t)FX_BLAST_SIDE * FX_BLAST_WIDE >> k;
            png[k] = png_of(w->mem, &(Map){what[k], side, side, px[k]});
            keeps(w, key[k], png[k]);
        }
        mem_close(&own);
    }
    for (int k = 0; k < 3; k++) put_png(w, name_own(w, what[k]), what[k], png[k]);
}
/// The pictures an effect needs.
static void maps(const Make *w) {
    const FxAsk *a = w->a;
    static const char *const whole[2] = {"Film", "Way"}, *const small[2] = {"Burns", "Drift"};
    switch ((FxKind)a->kind) {
    case FX_ORB: of_all(w, "Skin", skin); of_all(w, "Wisps", wisps); of_all(w, "Flow", flow); break;
    case FX_BEAM: case FX_STREAM: case FX_TRAIL: of_all(w, "Threads", strands); of_all(w, "Flow", flow); break;
    case FX_LIGHTNING: own_map(w, bolts); break;
    case FX_RING: own_map(w, signs); of_all(w, "Flow", flow); break;
    case FX_SHIELD: own_map(w, cells); of_all(w, "Flow", flow); break;
    case FX_AURA: of_all(w, "Wisps", wisps); of_all(w, "Flow", flow); break;
    case FX_FLAME:
        if (a->like.churn > 0.f) blaze(w, a, BLAZE, whole);
        else own_map(w, film);
        of_all(w, "Flow", flow);
        if (a->smoke > 0.f) of_all(w, "Puffs", puffs);
        break;
    case FX_LEAVES: case FX_PETALS: case FX_FEATHERS: case FX_ASH: own_map(w, shapes); break;
    case FX_SPLASH: own_map(w, splash); break;
    case FX_EXPLOSION:
        blast(w);
        of_all(w, "Flow", flow);
        of_all(w, "Puffs", puffs);
        // Small, and never looked at closely: at half as many pixels.
        if (a->dust > 0.f) { FxAsk e = fx_blast_embers(a); blaze(w, &e, BLAZE / 2, small); }
        break;
    case FX_WATER: of_all(w, "Flow", flow); break;
    // A round fleck needs no picture, and what is gone in a twentieth of a second is made of flecks.
    case FX_MUZZLE: case FX_SNOW: case FX_RAIN: case FX_DUST: case FX_KINDS: break;
    }
}

/// How a fire's light goes up and down through its film, by the picture that says how bright it is round each place: as waves that make that
/// up, how many of each go into the film, how strong it is and where it begins.
static void beats(JsonOut *o, const Bytes *seen) {
    enum { WAVES = 20, TOLD = 7 };
    Mem own;
    mem_open(&own);
    Png p;
    Wrong wrong;
    float much[FILMS] = {0.f}, all[WAVES][3], mean = -0.f;
    json_key(o, "beats");
    json_open(o, '[');
    if (png_read(&own, seen->p, seen->n, false, &p, &wrong) && p.wide == SIDE * SMALL && p.px.n == (size_t)SIDE * SMALL * SIDE * SMALL * 4) {
        for (size_t i = 0; i < p.px.n / 4; i++) SPOT(much, i / (SIDE * SMALL) / SMALL * SIDE + i % (SIDE * SMALL) / SMALL) += p2((float)p.px.p[i * 4 + 2] / 255.f);
        for (int i = 0; i < FILMS; i++) mean += much[i];
        mean = mostf(mean / (float)FILMS, 1e-6f);
        for (int k = 1; k <= WAVES; k++) {
            float s = 0.f, c = 0.f;
            for (int i = 0; i < FILMS; i++) { Turn t = turn_of(TAU_F * (float)(k * i) / (float)FILMS); s = s + much[i] * t.s; c = c + much[i] * t.c; }
            float w[3] = {(float)k, hypotf(s, c) * 2.f / (float)FILMS / mean, atan2f(s, c)};
            // The strongest first.
            int j = k - 1;
            for (; j && all[j - 1][1] < w[1]; j--) memcpy(all[j], all[j - 1], sizeof w);
            memcpy(all[j], w, sizeof w);
        }
        for (int i = 0; i < TOLD; i++) {
            json_open(o, '[');
            for (int k = 0; k < 3; k++) json_real32(o, roundf(all[i][k] * 1e3f) / 1e3f);
            json_close(o, ']');
        }
    }
    json_close(o, ']');
    mem_close(&own);
}

// ---- in numbers
/// What it lights what is near with, every way, at its brightest, and in its own colour. What an aura does is not told without a body: as a
/// figure's own does, about.
static V3 lights(const FxAsk *a, unsigned threads) {
    enum { PASTS = 29 };
    FxKind kind = (FxKind)a->kind;
    if (kind == FX_AURA) { V3 c = a->ramp[1]; float by = mostf(lum(c), 1e-3f); for (int k = 0; k < 3; k++) c.c[k] = c.c[k] * 0.5f / by; return c; }
    if (fx_faced(kind) || fx_flies(kind)) return NOUGHT;
    V3 at[9] = {0}, was[PASTS][2];
    size_t places = 1;
    V3s past[PASTS];
    if (kind == FX_BEAM || kind == FX_LIGHTNING || kind == FX_STREAM) {
        Curve c;
        way(a, &c);
        for (places = 0; places < 9; places++) at[places] = fx_curve_at(&c, (float)places / 8.f, NULL);
    } else if (kind == FX_TRAIL) {
        // A blade a metre long, swung a third of the way round.
        at[0] = v3(0.3f, 0.f, 0.f);
        at[1] = v3(1.3f, 0.f, 0.f);
        places = 2;
        for (int i = 0; i < PASTS; i++) {
            Turn t = turn_of((float)i / 28.f * 2.1f);
            for (int k = 0; k < 2; k++) was[i][k] = v3(at[k].c[0] * t.c, at[k].c[0] * t.s, 0.f);
            past[i] = (V3s){was[i], 2, 2};
        }
    }
    FxAsk ask = *a;
    ask.light = 1.f;
    ask.wind = NOUGHT;
    ask.bend = ask.time = ask.off = 0.f;
    Eye e = straight();
    FxHere here = {.at = {at, places, places}};
    if (kind == FX_TRAIL) { here.past = past; here.pasts = PASTS; }
    // An explosion by its flash, less what its own smoke keeps of that here: a game's lamp shines through smoke.
    float through = kind == FX_EXPLOSION ? 0.4f : 1.f, times[4] = {0.13f, 0.41f, 0.67f, 0.89f};
    int n = 4;
    if (kind == FX_LIGHTNING) { times[0] = 1e-3f; n = 1; }
    if (kind == FX_MUZZLE) { times[0] = 0.f; n = 1; }
    if (kind == FX_EXPLOSION) { times[0] = fx_blast_when(&ask, 0.04f) / ask.round; n = 1; }
    V3 sum = NOUGHT;
    for (int i = 0; i < n; i++) {
        Mem own;
        mem_open(&own);
        FxNow now = now_at(&ask, &e, &here, times[i] * ask.round, threads);
        FxGlow g = fx_made(&own, &now);
        sum = add(sum, fx_lights(&g));
        mem_close(&own);
    }
    for (int k = 0; k < 3; k++) sum.c[k] = sum.c[k] * through / (float)n;
    return sum;
}
static double five(float x) { return round((double)x * 1e5) / 1e5; }
static void put(JsonOut *o, const char *key, float x) { json_key(o, key); json_real(o, five(x)); }
static void put_list(JsonOut *o, const float *x, size_t n) { json_open(o, '['); for (size_t i = 0; i < n; i++) json_real(o, five(x[i])); json_close(o, ']'); }
static void put_v(JsonOut *o, const char *key, V3 v) { json_key(o, key); put_list(o, v.c, 3); }
static void put_is(JsonOut *o, const char *key, bool is) { json_key(o, key); json_word(o, is ? "true" : "false"); }
static void put_whole(JsonOut *o, const char *key, uint64_t x) { json_key(o, key); json_whole(o, x); }
static void put_film(JsonOut *o, float seconds) { json_key(o, "film"); json_open(o, '['); json_whole(o, FX_FLAME_SIDE); json_real(o, five(seconds)); json_close(o, ']'); }
static bool placed(bool has, const MoodSpot *s) { return has && !s->of; }
/// What it was asked for, for a game's own particles: metres, seconds and light, Z up.
static void facts(Mem *mem, JsonOut *o, const FxAsk *a, unsigned threads) {
    FxKind kind = (FxKind)a->kind;
    V3 casts = lights(a, threads), like = casts;
    float by = mostf(lum(casts), 1e-6f), card[3];
    for (int k = 0; k < 3; k++) like.c[k] = like.c[k] / by;
    json_key(o, "effect"); json_say_n(o, a->name.p, a->name.n);
    json_key(o, "kind"); json_say(o, SPOT(fx_kinds, a->kind));
    put(o, "size_m", a->size);
    put_v(o, "core", a->ramp[0]); put_v(o, "color", a->ramp[1]); put_v(o, "edge", a->ramp[2]);
    put(o, "glow", a->glow); put(o, "light", a->light); put(o, "lights_cd", lum(casts)); put_v(o, "lights_like", like);
    put(o, "speed", a->speed); put(o, "wild", a->wild); put(o, "sparks", a->sparks);
    put_whole(o, "seed", a->seed);
    // The names it goes by in the recipe: a socket or a bone of what carries it in the game.
    json_key(o, "on");
    json_open(o, '[');
    FxNames on = fx_names(mem, a);
    for (size_t i = 0; i < on.n; i++) json_say(o, on.p[i]);
    json_close(o, ']');
    switch (kind) {
    case FX_ORB:
        put(o, "wisps", a->wisps); put_whole(o, "rings", a->rings);
        if (placed(a->has_draws, &a->draws) && placed(a->has_at, &a->at)) put_v(o, "draws", sub(a->draws.at, a->at.at));
        break;
    case FX_BEAM: case FX_LIGHTNING: case FX_STREAM: case FX_WATER: {
        Curve c;
        way(a, &c);
        V3 from = fx_curve_at(&c, 0.f, NULL);
        // From its first place, evenly along.
        json_key(o, "way");
        json_open(o, '[');
        for (int i = 0; i <= 16; i++) { V3 p = sub(fx_curve_at(&c, (float)i / 16.f, NULL), from); put_list(o, p.c, 3); }
        json_close(o, ']');
        put(o, "long_m", c.along);
        put_is(o, "straight", !a->path.n && a->bend == 0.f);
        put(o, "bend", a->bend); put(o, "many", a->many); put(o, "twist", a->twist);
        put_is(o, "strike", a->strike); put_is(o, "source", a->source);
        if (kind == FX_LIGHTNING) put(o, "rate", a->rate);
        break; }
    case FX_RING:
        if (a->to_eye) { json_key(o, "facing"); json_say(o, "eye"); } else put_v(o, "facing", a->facing);
        put_whole(o, "rings", a->rings);
        break;
    case FX_TRAIL:
        put(o, "many", a->many); put(o, "seconds", a->seconds);
        if (placed(a->has_at, &a->at) && placed(a->has_to, &a->to)) put(o, "long_m", len(sub(a->at.at, a->to.at)));
        break;
    case FX_MUZZLE:
        if (a->to_eye) { json_key(o, "facing"); json_say(o, "eye"); } else put_v(o, "facing", a->facing);
        put(o, "many", a->many); put(o, "rate", a->rate); put(o, "lasts_s", leastf(0.05f, 0.6f / (a->rate * mostf(a->speed, 0.05f))));
        break;
    case FX_AURA: put(o, "wisps", a->wisps); put(o, "rise", a->rise); break;
    case FX_SHIELD: put_whole(o, "rings", a->rings); put(o, "cells", a->cells); break;
    case FX_FLAME: {
        const FxLike *l = &a->like;
        put(o, "wide", a->wide); put(o, "smoke", a->smoke); put(o, "base", l->base); put(o, "slim", l->slim);
        put(o, "churn", l->churn); put(o, "blue", l->blue); put(o, "flicker", l->flicker); put(o, "embers", l->embers);
        json_key(o, "like"); json_say(o, l->name);
        put_whole(o, "tongues", l->tongues);
        put_v(o, "wind", a->wind);
        put_is(o, "fiery", a->fiery);
        put_film(o, l->churn > 0.f ? blaze_s(a) : film_s(a));
        if (l->churn > 0.f) put(o, "goes", GOES);
        json_key(o, "film_full"); put_list(o, film_full, 4);
        fx_flame_card(l, a->wide, card);
        json_key(o, "card"); put_list(o, card, 3);
        put(o, "climbs_s", fx_climbs(a->size));
        // How far out its coals and its soot go, in its height, and how far under its place they lie; 0: it has none.
        put(o, "coals", a->coals > 0.f && fx_bed_heaped(l) ? fx_bed_round(l, a->wide) : 0.f);
        put(o, "sunk", l->sunk);
        break; }
    case FX_SPLASH: fx_put_water(o, a); break;
    case FX_EXPLOSION:
        fx_put_blast(o, a);
        if (a->dust > 0.f) {
            FxAsk e = fx_blast_embers(a);
            json_key(o, "fires");
            json_open(o, '{');
            put_film(o, blaze_s(&e));
            fx_flame_card(&e.like, e.wide, card);
            json_key(o, "card"); put_list(o, card, 3);
            put_v(o, "color", e.ramp[1]); put_v(o, "core", e.ramp[0]); put_v(o, "edge", e.ramp[2]);
            json_close(o, '}');
        }
        break;
    case FX_LEAVES: case FX_PETALS: case FX_FEATHERS: case FX_ASH: case FX_SNOW: case FX_RAIN: case FX_DUST:
        json_key(o, "flies"); fx_flying_told(o, a);
        if (a->has_at) put(o, "wide_m", a->wide);
        break;
    case FX_KINDS: break;
    }
    fx_put_said(o, a);
}

void fx_written(Mem *mem, const FxAsk *a, const FxKeep *keep, unsigned threads, JsonOut *o, FxPictures *out) {
    Make w = {mem, a, keep, threads, out};
    size_t from = out->n;
    json_open(o, '{');
    facts(mem, o, a, threads);
    maps(&w);
    if (out->n > from) {
        json_key(o, "pictures");
        json_open(o, '{');
        for (size_t i = from; i < out->n; i++) { const FxPicture *p = &AT(*out, i); json_key(o, p->what); json_say(o, p->name); }
        json_close(o, '}');
        if (a->kind == FX_FLAME) for (size_t i = from; i < out->n; i++) if (!strcmp(AT(*out, i).what, "Way")) beats(o, &AT(*out, i).png);
    }
    json_close(o, '}');
}
