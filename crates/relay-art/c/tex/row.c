// Rows of numbers: the loops of src/tex/field.rs a compiler lays out side by side in the Rust, laid out so here by hand.
#include "tex/eight.h"
#include "tex/row.h"

/// Every number of a row made anew, eight at a time and then the rest: `with8` and `with1` say how, of `v`, the `i`th.
#define EACH(x, with8, with1) do { \
        float *x_ = (x).p; size_t n_ = (x).n, i = 0; \
        for (; i + LANES <= n_; i += LANES) { F8 v; load8(x_ + i, &v); v = (with8); store8(&v, x_ + i); } \
        for (; i < n_; i++) { float v = x_[i]; x_[i] = (with1); } } while (0)

void row_fill(Floats x, float k) {
    F8 v = ALL8(k);
    size_t i = 0;
    for (; i + LANES <= x.n; i += LANES) store8(&v, x.p + i);
    for (; i < x.n; i++) x.p[i] = k;
}
HOT F8 *at8(F8 *v, const float *p) { load8(p, v); return v; }
HOT void row_join_body(How how, Floats x, Floats b) {
    const float *y = SPAN(b, 0, x.n);
    F8 w;
    switch (how) {
        case ADD: EACH(x, v + *at8(&w, y + i), v + y[i]); break;
        case SUB: EACH(x, v - *at8(&w, y + i), v - y[i]); break;
        case MUL: EACH(x, v * *at8(&w, y + i), v * y[i]); break;
        case MIN: EACH(x, LEAST8(v, *at8(&w, y + i)), fleast(v, y[i])); break;
        case MAX: EACH(x, MOST8(v, *at8(&w, y + i)), fmost(v, y[i])); break;
    }
}
TWICE(row_join, (How how, Floats x, Floats b), (how, x, b))

HOT void row_even_body(Floats x, float mid, float by, bool round) {
    if (round) EACH(x, WITHIN8(mid + by * ABS8(v), 0.f, 1.f), fwithin(mid + by * fabsf(v), 0.f, 1.f));
    else EACH(x, WITHIN8(mid + by * v, 0.f, 1.f), fwithin(mid + by * v, 0.f, 1.f));
}
TWICE(row_even, (Floats x, float mid, float by, bool round), (x, mid, by, round))

HOT void row_fade_body(Floats x, float mean, float much) { EACH(x, mean + (v - mean) * much, mean + (v - mean) * much); }
TWICE(row_fade, (Floats x, float mean, float much), (x, mean, much))

HOT void row_step_body(Floats x, float a, float by) { EACH(x, ({ F8 t = WITHIN8((v - a) * by, 0.f, 1.f); t * t * (3.f - 2.f * t); }), ({ float t = fwithin((v - a) * by, 0.f, 1.f); t * t * (3.f - 2.f * t); })); }
TWICE(row_step, (Floats x, float a, float by), (x, a, by))

HOT void row_ball_body(V3s p, V3 at, V3 r, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i += LANES) {
        P8 q;
        eight(p.p, i, p.n, &q);
        F8 x = (q.c[0] - at.c[0]) / r.c[0], y = (q.c[1] - at.c[1]) / r.c[1], z = (q.c[2] - at.c[2]) / r.c[2], d = x * x + y * y + z * z;
        for (size_t l = 0; l < LANES && i + l < p.n; l++) o[i + l] = sqrtf(d[l]);
    }
}
TWICE(row_ball, (V3s p, V3 at, V3 r, Floats out), (p, at, r, out))
HOT void row_toward_body(V3s p, V3 from, V3 e, float n, Floats out) {
    float *o = SPAN(out, 0, p.n);
    for (size_t i = 0; i < p.n; i += LANES) {
        P8 q;
        eight(p.p, i, p.n, &q);
        F8 v = WITHIN8(((q.c[0] - from.c[0]) * e.c[0] + (q.c[1] - from.c[1]) * e.c[1] + (q.c[2] - from.c[2]) * e.c[2]) / n, 0.f, 1.f);
        put(&v, o, i, p.n);
    }
}
TWICE(row_toward, (V3s p, V3 from, V3 e, float l, Floats out), (p, from, e, l, out))
