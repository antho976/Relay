// Eight numbers side by side, by the compilers' own vectors: said outright, since at a check or a branch a compiler gives the
// lanes up and works them out one by one. They are handed over by their address: how one goes by value depends on the processor.
#pragma once
#include <string.h>
#include "tex/vec.h"

#define HOT static inline __attribute__((always_inline))
/// `name` twice, for a processor that works eight at a time and for one that does not, and picked when it is called.
#if defined(__x86_64__)
#define TWICE(name, params, args) \
    __attribute__((target("avx2"))) static void name##_wide params { name##_body args; } \
    void name##_plain params; void name##_plain params { name##_body args; } \
    void name params { if (__builtin_cpu_supports("avx2")) name##_wide args; else name##_plain args; }
#else
#define TWICE(name, params, args) void name##_plain params; void name##_plain params { name##_body args; } void name params { name##_body args; }
#endif

enum { LANES = 8 };
typedef float F8 __attribute__((vector_size(32)));
typedef int32_t I8 __attribute__((vector_size(32)));
typedef uint32_t U8 __attribute__((vector_size(32)));
#define ALL8(x) ((F8){(x), (x), (x), (x), (x), (x), (x), (x)})
#define ALL8U(x) ((U8){(x), (x), (x), (x), (x), (x), (x), (x)})
/// `a` where `m` is all ones, `b` where it is none.
#define PICK(m, a, b) ((F8)(((U8)(m) & (U8)(a)) | (~(U8)(m) & (U8)(b))))
#define ABS8(a) ((F8)((U8)(a) & 0x7fffffffu))
HOT void load8(const float *from, F8 *to) { memcpy(to, from, sizeof *to); }
HOT void store8(const F8 *from, float *to) { memcpy(to, from, sizeof *from); }
/// Rust's clamp, min and max of eights: what is no number stays one in a clamp, and loses in the others.
#define WITHIN8(x, lo, hi) ({ F8 w_ = (x); PICK(w_ < (lo), ALL8(lo), PICK(w_ > (hi), ALL8(hi), w_)); })
#define MOST8(a, b) ({ F8 p_ = (a), q_ = (b); PICK((p_ > q_) | (q_ != q_), p_, q_); })
#define LEAST8(a, b) ({ F8 p_ = (a), q_ = (b); PICK((p_ < q_) | (q_ != q_), p_, q_); })

typedef struct { F8 c[3]; } P8;        // eight places
/// Eight places from `from` on; past the end they are nowhere, and nobody asks what is found there.
HOT void eight(const V3 *p, size_t from, size_t n, P8 *out) {
    if (n - from >= LANES) {
        p += from;
        for (int k = 0; k < 3; k++) out->c[k] = (F8){p[0].c[k], p[1].c[k], p[2].c[k], p[3].c[k], p[4].c[k], p[5].c[k], p[6].c[k], p[7].c[k]};
        return;
    }
    *out = (P8){0};
    for (size_t l = 0; l < n - from; l++) for (int k = 0; k < 3; k++) out->c[k][l] = p[from + l].c[k];
}
HOT void put(const F8 *v, float *out, size_t from, size_t n) {
    if (n - from >= LANES) { memcpy(out + from, v, sizeof *v); return; }
    for (size_t l = 0; l < n - from; l++) out[from + l] = (*v)[l];
}
