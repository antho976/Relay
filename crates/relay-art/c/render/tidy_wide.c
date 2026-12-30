// The cleaning of a picture for a processor with AVX2 and FMA: tidy_many.h, eight pixels at a time.
#if defined(__x86_64__)
#include <immintrin.h>
#include "render/tidy_exp.h"
#define TIDY_FOR __attribute__((target("avx2,fma")))

/// glibc's `expf`, four at a time, of numbers that are 0 or less.
static inline __attribute__((always_inline)) TIDY_FOR __m128 four(__m128 x) {
    const __m128 gone = _mm_cmplt_ps(x, _mm_set1_ps(TIDY_NONE));
    const __m256d v = _mm256_cvtps_pd(_mm_max_ps(x, _mm_set1_ps(TIDY_NONE))), shift = _mm256_set1_pd(TIDY_SHIFT), by = _mm256_set1_pd(TIDY_PER);
    __m256d k = _mm256_fmadd_pd(by, v, shift);
    const __m256i at = _mm256_castpd_si256(k);
    k = _mm256_sub_pd(k, shift);
    const __m256d r = _mm256_fmsub_pd(by, v, k), r2 = _mm256_mul_pd(r, r);
    const __m256i t = _mm256_add_epi64(_mm256_i64gather_epi64((const long long *)tidy_powers, _mm256_and_si256(at, _mm256_set1_epi64x(31)), 8), _mm256_slli_epi64(at, 47));
    const __m256d a = _mm256_fmadd_pd(_mm256_set1_pd(TIDY_C0), r, _mm256_set1_pd(TIDY_C1)), b = _mm256_fmadd_pd(_mm256_set1_pd(TIDY_C2), r, _mm256_set1_pd(1.));
    return _mm_andnot_ps(gone, _mm256_cvtpd_ps(_mm256_mul_pd(_mm256_fmadd_pd(a, r2, b), _mm256_castsi256_pd(t))));
}
#include "render/tidy_many.h"
TIDY void exps(F8 *x) {
    __m128 p[2];
    memcpy(p, x, sizeof p);
    p[0] = four(p[0]);
    p[1] = four(p[1]);
    memcpy(x, p, sizeof p);
}
#include "render/tidy_steps.h"
TIDY_ROWS(tidy_rows_wide)
TIDY_FOR void tidy_exp_wide(const float *from, float *to, size_t n) { for (size_t i = 0; i + LANES <= n; i += LANES) { F8 x; load8(from + i, &x); exps(&x); memcpy(to + i, &x, sizeof x); } }
#endif
