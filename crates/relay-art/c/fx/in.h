// What the files of this part share among themselves: numbers of luck, soft steps, a way through places, strokes, and each kind.
#pragma once
#include "fx/fx.h"
#include "render/sample.h"
#include "tex/vec.h"

#define NOUGHT ((V3){{0.f, 0.f, 0.f}})
#define FAR_UP v3(FLT_MAX, FLT_MAX, FLT_MAX)          // where a box begins that nothing is in yet, and
#define FAR_DOWN v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)     // where it ends

/// Whole powers, as the Rust's `powi` comes to: the squares first, then what of them is wanted.
static inline float p2(float x) { return x * x; }
static inline float p3(float x) { return x * (x * x); }
static inline float p4(float x) { float y = x * x; return y * y; }
static inline float p5(float x) { float y = x * x; return x * (y * y); }
static inline float p6(float x) { float y = x * x; return y * (y * y); }
static inline float power(float x, int n) { float r = 1.f; for (;; x *= x) { if (n & 1) r *= x; n /= 2; if (!n) return r; } }
static inline float part_of(float x) { return x - truncf(x); }           // the Rust's fract
static inline float signum(float x) { return x != x ? x : copysignf(1.f, x); }
typedef struct { float s, c; } Turn;
static inline Turn turn_of(float a) { return (Turn){sinf(a), cosf(a)}; }
/// 0 below `a`, 1 above `b`, smooth between.
static inline float step(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
/// The `k`th number of thing `i`, 0 to just under 1.
static inline float luck(uint32_t seed, uint32_t i, uint32_t k) { return (float)(strewn(seed ^ strewn(i * 0x9e3779b9u ^ strewn(k + 0x51ed270bu))) >> 8) / 16777216.f; }
/// A way, any as likely as any other.
static inline V3 way_of(uint32_t seed, uint32_t i, uint32_t k) {
    float z = 1.f - 2.f * luck(seed, i, k), r = sqrtf(mostf(1.f - z * z, 0.f));
    Turn t = turn_of(TAU_F * luck(seed, i, k + 1));
    return v3(r * t.c, r * t.s, z);
}
/// One way square to `n`; the other is `cross(n, u)`.
static inline V3 beside(V3 n) { return unit(cross(fabsf(n.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f), n)); }
/// The seed of what happens the `t`th time of `rate` in a loop.
static inline uint32_t which_of(float t, float rate) { uint32_t r = to_u32(rate); if (!r) give_up("something that never happens"); return to_u32(floorf(t)) % r; }
static inline bool in_one(float x) { return x >= 0.f && x < 1.f; }
static inline void *one_of(Mem *mem, size_t bytes) { size_t cap = 0; return mem_grow(mem, NULL, &cap, 1, bytes); }     // zeroes

// ---- noise.c
FxNoise *fx_noise(Mem *mem, uint32_t seed, float phase, float turns);     // as it is at a part (0 to 1) of its loop, in which its slopes turn so often
float fx_noise_at(const FxNoise *n, V3 p);                                // smooth, about -1 to 1 and 0 on the whole
V3 fx_noise_push(const FxNoise *n, V3 p);                                 // three of them at once: a way to be pushed
float fx_noise_cloudy(const FxNoise *n, V3 p, int times);                 // finer and finer on top of each other, each half as strong
float fx_noise_veins(const FxNoise *n, V3 p, int times);                  // lines where it goes through nothing: 1 on them
/// Cells round points strewn about: how far to the nearest, and how much farther to the next, so that this is 0 on the walls between two.
void fx_noise_cells(const FxNoise *n, V3 p, float out[2]);
typedef Cell4 (*FxEach)(const void *of, V3 d);
FxSkin *fx_skin(Mem *mem, size_t n, FxEach each, const void *of, unsigned threads);            // so many places a side
FxSkin *fx_skin_for(Mem *mem, float wide_, FxEach each, const void *of, unsigned threads);     // a ball so many pixels from its middle to its edge shows no steps
V3 fx_skin_way(size_t n, size_t i);                                       // the way out of place `i` of a square `n` a side
/// Between which four places of that square a way out is, and how far on between them.
static inline void skin_place(size_t n, V3 d, size_t at[2], float on[2]) {
    float k = 1.f / mostf(fabsf(d.c[0]) + fabsf(d.c[1]) + fabsf(d.c[2]), 1e-12f), x = d.c[0] * k, y = d.c[1] * k;
    if (!(d.c[2] >= 0.f)) { float z = (1.f - fabsf(y)) * copysignf(1.f, x); y = (1.f - fabsf(x)) * copysignf(1.f, y); x = z; }
    float m = (float)(n - 1), t[2] = {x, y};
    for (int j = 0; j < 2; j++) {
        float q = withinf((t[j] + 1.f) * 0.5f * m, 0.f, m - 1e-3f);
        at[j] = whole_of(q);
        on[j] = part_of(q);
    }
}
static inline Cell4 skin_at(const FxSkin *s, V3 d) {
    size_t at[2];
    float on[2];
    skin_place(s->n, d, at, on);
    size_t i = at[0] + s->n * at[1];
    if (i + s->n + 1 >= s->v.n) out_of_list(__FILE__, __LINE__, i + s->n + 1, s->v.n);
    const Cell4 *a = s->v.p + i, *b = a + s->n;
    F4 f = f4_all(on[0]);
    return f4_to(f4_mix(f4_mix(f4_of(a), f4_of(a + 1), f), f4_mix(f4_of(b), f4_of(b + 1), f), f4_all(on[1])));
}

// ---- curve.c: a smooth way through places, with two ways across it that do not twist
enum { CURVE = 160 };
typedef struct { V3 at[CURVE + 1], ways[CURVE + 1][3]; float along; } Curve;
void fx_curve(const V3 *places, size_t n, float bend, Curve *out);        // bend: how far its middle hangs down, in parts of its length
V3 fx_curve_at(const Curve *c, float s, V3 ways[3]);                      // 0 to 1 along; `ways`, there, may be NULL
V3 fx_curve_beside(const Curve *c, float s, float x, float y);            // `x` and `y` across from a place on it
static inline float ends(float s, float a, float b) { return step(0.f, a, s) * step(0.f, b, 1.f - s); }      // 0 at both ends, 1 from `a` on to `b` before the end

// ---- made.c: of the picture that is made
float fx_phase(const FxNow *n);                                           // how far through its loop it is, 0 to 1
/// A whole number of times something that is to happen `rate` times a second does so in a loop.
static inline float times_of(const FxNow *n, float rate) { return mostf(roundf(rate * n->ask->speed * n->ask->round), 1.f); }
float fx_off(const FxNow *n, size_t k);                                   // seconds from the picture's middle to its `k`th moment
V3 fx_speed(const FxNow *n, size_t i);                                    // how fast its `i`th place goes
V3 fx_to_eye(const FxNow *n, V3 p);
static inline const FxHere *mid_of(const FxNow *n) { if (!n->moments) give_up("an effect that is nowhere"); return &n->here[n->moments / 2]; }
static inline float pixel_at(const FxNow *n, V3 p) { return eye_pixel(n->eye, p, n->across); }

/// For a game: numbers to four places, as a `key` of what is being written.
void fx_put_rounded(JsonOut *o, const char *key, float x);
void fx_put_all_rounded(JsonOut *o, const char *key, const float *x, size_t n);

void fx_put_blast(JsonOut *o, const FxAsk *a);                            // `fx_blast_told` without its brackets, and
void fx_put_water(JsonOut *o, const FxAsk *a);                            // `fx_water_told`
void fx_put_said(JsonOut *o, const FxAsk *a);                             // look.c, `said`: what it costs, and what is wrong

// ---- lines
static inline FxLine line_of(V3 a, V3 b, float r0, float r1, V3 c0, V3 c1) { return (FxLine){{a, b}, {r0, r1}, {c0, c1}, false, 0.f}; }
static inline FxLine dot_of(V3 a, V3 b, float r, V3 c0, V3 c1) { return (FxLine){{a, b}, {r, r}, {c0, c1}, true, 0.f}; }
#define LINE(...) PUSH(mem, *out, line_of(__VA_ARGS__))
#define DOT(...) PUSH(mem, *out, dot_of(__VA_ARGS__))
/// A line through `many` + 1 places: what comes after says of each, `s` (0 to 1) along, where it is, how bright and how wide (`is.p`, `is.c`,
/// `is.r`).
#define STRAND(many, ...) do { \
    size_t n_ = (many); \
    struct { V3 p, c; float r; } was_ = {0}, is = {0}; \
    for (size_t i_ = 0; i_ <= n_; i_++) { \
        float s = (float)i_ / (float)n_; \
        __VA_ARGS__ \
        if (i_) LINE(was_.p, is.p, was_.r, is.r, was_.c, is.c); \
        was_ = is; \
    } } while (0)
static inline void spark(Mem *mem, FxLines *out, V3 p, V3 tail, float r, V3 c) { DOT(p, add(p, tail), r, c, mul(c, 0.35f)); }
/// Something that never shows, for one that has no part in this picture: each moment has as many lines as the next.
static inline void nothing(Mem *mem, FxLines *out, V3 p) { DOT(p, p, 1e-3f, NOUGHT, NOUGHT); }

// ---- balls
static inline V3 pass_at(const FxPass *p, float t) { return add(p->o, mul(p->d, t)); }
/// Where it goes in and out of a ball `r` as large.
static inline bool pass_through(const FxPass *p, float r, float out[2]) {
    float h = r * r - p->off * p->off;
    if (!(h > 0.f)) return false;
    h = sqrtf(h);
    out[0] = p->near - h;
    out[1] = p->near + h;
    return true;
}
/// How much of something at `t` is before what is solid, `soft` the depth it fades over.
static inline float pass_shows(const FxPass *p, float t, float soft) { return t <= 0.f ? 0.f : step(0.f, soft, p->far - t); }
static inline void put_on(V3 *out, V3 c, float k) { for (int i = 0; i < 3; i++) out->c[i] += c.c[i] * k; }

/// What heat looks like: the outer colour, dark, then the middle one as full as a screen has it at 0.5, then the core's, brighter than a
/// screen from 0.8 on.
static inline V3 heat(const V3 ramp[3], float h) {
    h = withinf(h, 0.f, 2.5f);
    float a = step(0.05f, 0.5f, h), b = step(0.55f, 1.05f, h), low = h * 0.9f, full = 0.35f + h * 1.35f, hot = 3.2f * h * h, up = leastf(h * 2.f, 1.f);
    V3 o;
    for (int k = 0; k < 3; k++) {
        float c = ramp[2].c[k] * low + (ramp[1].c[k] * full - ramp[2].c[k] * low) * a * up;
        o.c[k] = c + (ramp[0].c[k] * hot - c) * b;
    }
    return o;
}
/// The error function (Abramowitz and Stegun 7.1.27).
static inline float erf_of(float x) {
    float a = leastf(fabsf(x), 4.f), d = 1.f + a * (0.278393f + a * (0.230389f + a * (0.000972f + a * 0.078108f)));
    d = d * d;
    return copysignf(1.f - 1.f / (d * d), x);
}
/// A ray on its way through a box: from where to where of what it had, no way of it slower than `least_`.
static inline void through_box(V3 lo, V3 hi, V3 o, V3 d, float least_, float t[2]) {
    for (int k = 0; k < 3; k++) {
        float per = 1.f / (fabsf(d.c[k]) < least_ ? copysignf(least_, d.c[k]) : d.c[k]), x = (lo.c[k] - o.c[k]) * per, y = (hi.c[k] - o.c[k]) * per;
        t[0] = mostf(t[0], leastf(x, y));
        t[1] = leastf(t[1], mostf(x, y));
    }
}

// ---- ring.c: the cells of a ball
enum { NEAR = 320 };             // so many places a side that no three cells meet between four of them that none of the four knows
typedef struct { uint32_t v[3]; } Near3;
LIST(Near3, Near3s);
typedef struct { uint32_t times; float wide; V3s points; Near3s near; } FxCells;      // near: the nearest three of each place of a square folded round it
FxCells *fx_cells(Mem *mem, float many, unsigned threads);
float fx_cells_at(const FxCells *c, V3 q, uint32_t *who);                 // how far off the wall between two is, in the size of a cell, and which it is

// ---- flame.c: fire and smoke in boxes
typedef struct { V3 at[33]; } Axis;                                       // how far aside of the wick it is, sixteen places to its height
/// FxBoxes with how deep in what burns each is (1 in its middle, 0 at its edge, less outside), how far up it, and how much of a thread of fire
/// there is; in its own height, from its foot.
typedef struct { V3 lo; float wide; size_t n[3]; V3s v; } FxBoxes;
FxBoxes *fx_boxes(Mem *mem, V3 lo, V3 hi, float wide);                      // none of them filled
V3 fx_boxes_hi(const FxBoxes *b);
extern const V3 fx_torn[3];                                               // the colours of a fire that is torn: it is no white anywhere, but yellow, and red where it goes out
/// Smoke or dust that lies in boxes, in heights of `h` from its foot: how thick it is at a place, and how high over a fire, which says how
/// much of the light of a fire gets to it: `lit` is what it shows without and what with that. `much`: what a height of it hides.
FxBall fx_veiled(Mem *mem, V3 foot, float h, V3 speed, V3 dark, V3 warm, float much, const FxBoxes *boxes);

// ---- bed.c: what a fire of wood lies on
bool fx_bed(Mem *mem, const FxNow *n, V3 foot, const V3 ramp[3], FxBall *out);
bool fx_bed_heaped(const FxLike *l);                                      // whether coals are heaped under it
float fx_bed_round(const FxLike *l, float wide_);                         // how far out all of it goes, in the fire's height
bool fx_bed_chars(const FxNow *n, V3 foot, const V3 ramp[3], FxChar *out);

// ---- the kinds
FxGlow fx_flame(Mem *mem, const FxNow *n);
FxGlow fx_blast(Mem *mem, const FxNow *n);
FxGlow fx_muzzle(Mem *mem, const FxNow *n);
FxMoments fx_flecks(Mem *mem, const FxNow *n);
FxMoments fx_spray(Mem *mem, const FxNow *n);
bool fx_flying_solid(Mem *mem, const FxNow *n, const float *offs, size_t many, FxSolid *out);
bool fx_water_solid(Mem *mem, const FxNow *n, const float *offs, size_t many, FxSolid *out);
FxGlow fx_orb(Mem *mem, const FxNow *n);
FxGlow fx_beam(Mem *mem, const FxNow *n);
FxGlow fx_lightning(Mem *mem, const FxNow *n);
FxGlow fx_stream(Mem *mem, const FxNow *n);
FxGlow fx_ring(Mem *mem, const FxNow *n);
FxGlow fx_trail(Mem *mem, const FxNow *n);
FxGlow fx_shield(Mem *mem, const FxNow *n);
FxGlow fx_aura(Mem *mem, const FxNow *n);
Cell4 fx_boil(const FxNoise *slow, const FxNoise *fast, V3 w, float shift, float rise, float wild);
void fx_wisp(Mem *mem, const FxAsk *a, uint32_t i, V3 from, V3 mid, float r, float along, const FxNoise *noise, FxLines *out);
/// A ring as it is at one moment, and how many of its lines come before each of its parts. `still`: with no light running round it.
FxLines fx_signs(Mem *mem, const FxNow *n, size_t k, bool still, size_t parts[5]);
void fx_bolt(Mem *mem, V3 a, V3 b, float rough, uint32_t seed, uint32_t times, V3s *out);
void fx_bolt_drawn(Mem *mem, FxLines *out, const V3 *p, size_t many, float w, float lit, float part, const V3 ramp[3], float fades, uint32_t seed);

// ---- what the graphics card is told of a ball (glow.c, fx_told); false: it is painted by another file
bool fx_orb_told(const FxBall *b, GpuBall *out);
bool fx_ring_told(Mem *mem, const FxBall *b, GpuBall *out);
bool fx_bed_told(const FxBall *b, GpuBall *out);
bool fx_flame_told(const FxBall *b, GpuBall *out);
