// The steps of the cleaning for WIDE_LANES pixels beside each other at once: clean.c has it for any processor, tidy_wide.c for one with AVX2 and FMA, tidy_broad.c for one with AVX-512. Each says
// before it includes this what its functions may use (TIDY_FOR) and how it works out `expf` (`exps`). Every sum is taken in the order one pixel's by itself is, so the bits are the same.
#include <float.h>
#include "base/eight.h"
#include "render/sample.h"
#include "render/tidy.h"

#define NOUGHT8 ((F8){0})
/// What a mask leaves of numbers: nothing where it is none.
#define LEFT(m, a) ((F8)((U8)(m) & (U8)(a)))
#define MINUS8(a) ((F8)((U8)(a) ^ 0x80000000u))
#define GET(list, x, y) ({ F8 g_; memcpy(&g_, tidy_at(s, list, x, y), sizeof g_); g_; })
#define PUT(list, x, y, a) do { const F8 p_ = (a); memcpy(tidy_at(s, list, x, y), &p_, sizeof p_); } while (0)
#define ROOTS(a) ({ F8 r_ = (a); float x_[LANES]; memcpy(x_, &r_, sizeof x_); for (int l_ = 0; l_ < LANES; l_++) x_[l_] = sqrtf(x_[l_]); memcpy(&r_, x_, sizeof r_); r_; })
#define ANY(m) ({ const U8 m_ = (U8)(m); uint32_t x_[LANES], any_ = 0; memcpy(x_, &m_, sizeof x_); for (int l_ = 0; l_ < LANES; l_++) any_ |= x_[l_]; any_ != 0; })
#define EXPS(a) ({ F8 e_ = (a); exps(&e_); e_; })
#define LUMS(a, b, c) ((a) * 0.2126f + (b) * 0.7152f + (c) * 0.0722f)
#define SQ(a) ({ const F8 q_ = (a); q_ * q_; })
#define TIDY static inline __attribute__((always_inline)) TIDY_FOR
