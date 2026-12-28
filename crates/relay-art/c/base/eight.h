// Eight numbers side by side, by the compilers' own vectors: said outright, since at a check or a branch a compiler gives the
// lanes up and works them out one by one. They are handed over by their address: how one goes by value depends on the processor.
#pragma once
#include <string.h>
#include "base/vec.h"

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

#if defined(__x86_64__)
/// And a third time, `name_broad`, which another file has for sixteen at a time (it says WIDE_LANES 16 before it includes this): tex/broad.c.
#define THRICE(name, params, args) \
    __attribute__((target("avx2"))) static void name##_wide params { name##_body args; } \
    void name##_plain params; void name##_plain params { name##_body args; } \
    void name##_broad params; \
    void name params { if (__builtin_cpu_supports("avx512dq") && __builtin_cpu_supports("avx512bw") && __builtin_cpu_supports("avx512vl")) name##_broad args; else if (__builtin_cpu_supports("avx2")) name##_wide args; else name##_plain args; }
#else
#define THRICE TWICE
#endif

#ifndef WIDE_LANES
#define WIDE_LANES 8
#endif
/// The names say eight; where WIDE_LANES is 16 there are as many of all.
enum { LANES = WIDE_LANES };
typedef float F8 __attribute__((vector_size(4 * WIDE_LANES)));
typedef int32_t I8 __attribute__((vector_size(4 * WIDE_LANES)));
typedef uint32_t U8 __attribute__((vector_size(4 * WIDE_LANES)));
#define ALL8(x) ((x) - (F8){0})
#define ALL8U(x) ((uint32_t)(x) | (U8){0})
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
