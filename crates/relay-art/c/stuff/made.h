// To write fields and coats of a recipe down in C as short as src/tex has them in Rust. For the .c files of this folder: each has a
// `Mem *m` where these are used. What is made is never changed again, so one field may be in several others. Only memory is asked for in
// here, and in which order does not show, so calls may stand in each other's arguments.
#pragma once
#include <math.h>
#include "recipe/recipe.h"

static inline void *made_copy(Mem *m, const void *of, size_t n, size_t size) {
    // As bytes, so that it is as long as it is: a list to be begun gets room for sixteen things.
    size_t cap = 0, bytes;
    if (__builtin_mul_overflow(n ? n : 1, size, &bytes)) give_up("a list longer than memory");
    void *p = mem_grow(m, NULL, &cap, bytes, 1);
    copy(p, of, n * size);
    return p;
}
static inline RField made_num(double x) { return (RField){.is = FIELD_NUM, .num = x}; }
static inline RField made_op(Mem *m, RFieldHow how, RField a, RField b) {
    RField two[2] = {a, b};
    return (RField){.is = FIELD_OP, .op = {.how = how, .of = {.p = made_copy(m, two, 2, sizeof(RField)), .n = 2, .cap = 2}}};
}
static inline RField *made_box(Mem *m, RField f) { return made_copy(m, &f, 1, sizeof f); }
#define PLUS(a, b) made_op(m, FIELD_HOW_ADD, a, b)
#define LESS(a, b) made_op(m, FIELD_HOW_SUB, a, b)
#define TIMES(a, b) made_op(m, FIELD_HOW_MUL, a, b)
#define BY(a, x) made_op(m, FIELD_HOW_MUL, a, made_num(x))
#define MOST(a, b) made_op(m, FIELD_HOW_MAX, a, b)
#define UPTO(a, x) made_op(m, FIELD_HOW_MIN, a, made_num(x))
#define TURNED(a) made_op(m, FIELD_HOW_SUB, made_num(1.), a)
#define STEPS(f, from, to) ((RField){.is = FIELD_STEP, .step = {made_box(m, f), from, to}})
#define POWER(f, x) ((RField){.is = FIELD_POW, .pow = {made_box(m, f), x}})
#define WAVES(f, x) ((RField){.is = FIELD_WAVE, .wave = {made_box(m, f), x}})
#define NUM(x) made_num(x)
#define MARKED(word) ((RField){.is = FIELD_MARK, .mark = T(word)})

static inline RPattern made_pattern(RPatternKind kind, double size) {
    return (RPattern){.kind = kind, .size = size, .stretch = {{1., 1., 1.}}, .octaves = 5, .rough = 0.5, .seed = 1, .share = 0.5, .laid = LIE_MODEL};
}
static inline RField made_noise(RPattern p) { return (RField){.is = FIELD_NOISE, .noise = p}; }

static inline RPaint *made_one(Mem *m, D3 c) { RPaint p = {.is = PAINT_ONE, .one = c}; return made_copy(m, &p, 1, sizeof p); }
static inline RPaint *made_ramp(Mem *m, RField f, const D3 *c, size_t n) {
    RPaint p = {.is = PAINT_RAMP, .ramp = {f, {.p = made_copy(m, c, n, sizeof(D3)), .n = n, .cap = n}}};
    return made_copy(m, &p, 1, sizeof p);
}
#define ONE(c) made_one(m, c)
#define RAMP(f, ...) ({ const D3 ramp_[] = {__VA_ARGS__}; made_ramp(m, f, ramp_, sizeof ramp_ / sizeof *ramp_); })
#define MAYBE(f) made_box(m, f)
#define COAT(...) PUSH(m, *out, (RLayer){__VA_ARGS__})

/// Linear light of a colour as it is written, and of one written `#rrggbb` or `#rgb`; false for anything else.
static inline double made_light(double x) { return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4); }
static inline bool made_hex_of(Text t, D3 *out) {
    if (t.n < 2 || t.n > 8 || t.p[0] != '#') return false;
    uint32_t n = 0;
    // The Rust's reader takes a plus before a number.
    for (size_t i = t.p[1] == '+' && t.n > 2 ? 2 : 1; i < t.n; i++) {
        char c = t.p[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return false;
        n = n << 4 | (uint32_t)d;
    }
    if (t.n == 7) *out = d3((double)(n >> 16) / 255., (double)(n >> 8 & 255) / 255., (double)(n & 255) / 255.);
    else if (t.n == 4) *out = d3((double)((n >> 8) * 17) / 255., (double)((n >> 4 & 15) * 17) / 255., (double)((n & 15) * 17) / 255.);
    else return false;
    for (int k = 0; k < 3; k++) out->c[k] = made_light(out->c[k]);
    return true;
}
/// A colour written in these files.
static inline D3 made_hex(const char *c) { D3 out; if (!made_hex_of(recipe_words(c), &out)) give_up("a colour of these files"); return out; }
static inline D3 made_to(D3 c, D3 d, double t) { return d3(c.c[0] + (d.c[0] - c.c[0]) * t, c.c[1] + (d.c[1] - c.c[1]) * t, c.c[2] + (d.c[2] - c.c[2]) * t); }
/// A fine tile by its name, for a coat's `grain` (c/stuff/grain.h).
int grain_number(const char *name);
static inline RU8RealOpt made_grain(const char *name, double scale) {
    int n = grain_number(name);
    return n < 0 ? (RU8RealOpt){0} : (RU8RealOpt){true, {(uint8_t)n, scale}};
}
static inline D3 made_dim(D3 c, double k) { return d3(c.c[0] * k, c.c[1] * k, c.c[2] * k); }
/// The same, and no lighter than white.
static inline D3 made_lit(D3 c, double k) { return d3(least(c.c[0] * k, 1.), least(c.c[1] * k, 1.), least(c.c[2] * k, 1.)); }
static inline double made_luma(D3 c) { return 0.2126 * c.c[0] + 0.7152 * c.c[1] + 0.0722 * c.c[2]; }
