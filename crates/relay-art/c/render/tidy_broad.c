// The cleaning of a picture for a processor with AVX-512: tidy_many.h, sixteen pixels at a time.
#define WIDE_LANES 16
#if defined(__x86_64__)
#include <immintrin.h>
#include "render/tidy_exp.h"
#ifdef __clang__
// Older clangs (GitHub's) lose track in clang's checker of unset memory of what sixteen at a time look up in a table, and call numbers unset that `alike` has just set: it looks at the same
// steps in the other two, clang's other checkers at this file too.
#define UNWATCHED no_sanitize("memory"),
#else
// gcc's memory checker keeps what a function has on a stack of its own, at 32 bytes off where 64 at a time must lie, and falls over its own feet (14.2 does): clang's looks at this file, and gcc's
// at the same steps in the other two.
#define UNWATCHED no_sanitize_address,
#endif
#define TIDY_FOR __attribute__((UNWATCHED target("avx512f,avx512vl,avx512dq,avx512bw,avx2,fma")))

/// glibc's `expf`, eight at a time, of numbers that are 0 or less.
static inline __attribute__((always_inline)) TIDY_FOR __m256 half(__m256 x) {
    const __mmask8 is = _mm256_cmp_ps_mask(x, _mm256_set1_ps(TIDY_NONE), _CMP_NLT_UQ);
    const __m512d v = _mm512_cvtps_pd(_mm256_max_ps(x, _mm256_set1_ps(TIDY_NONE))), shift = _mm512_set1_pd(TIDY_SHIFT), by = _mm512_set1_pd(TIDY_PER);
    __m512d k = _mm512_fmadd_pd(by, v, shift);
    const __m512i at = _mm512_castpd_si512(k);
    k = _mm512_sub_pd(k, shift);
    const __m512d r = _mm512_fmsub_pd(by, v, k), r2 = _mm512_mul_pd(r, r);
    // The power's place in its table of 32, looked up in four registers.
    const __m512i low = _mm512_permutex2var_epi64(_mm512_loadu_si512(tidy_powers), at, _mm512_loadu_si512(tidy_powers + 8)), high = _mm512_permutex2var_epi64(_mm512_loadu_si512(tidy_powers + 16), at, _mm512_loadu_si512(tidy_powers + 24));
    const __m512i t = _mm512_add_epi64(_mm512_mask_blend_epi64(_mm512_test_epi64_mask(at, _mm512_set1_epi64(16)), low, high), _mm512_slli_epi64(at, 47));
    const __m512d a = _mm512_fmadd_pd(_mm512_set1_pd(TIDY_C0), r, _mm512_set1_pd(TIDY_C1)), b = _mm512_fmadd_pd(_mm512_set1_pd(TIDY_C2), r, _mm512_set1_pd(1.));
    return _mm256_maskz_mov_ps(is, _mm512_cvtpd_ps(_mm512_mul_pd(_mm512_fmadd_pd(a, r2, b), _mm512_castsi512_pd(t))));
}
#include "render/tidy_many.h"
TIDY void exps(F8 *x) {
    __m256 p[2];
    memcpy(p, x, sizeof p);
    p[0] = half(p[0]);
    p[1] = half(p[1]);
    memcpy(x, p, sizeof p);
}
#include "render/tidy_steps.h"
TIDY_ROWS(tidy_rows_broad)
TIDY_FOR void tidy_exp_broad(const float *from, float *to, size_t n) { for (size_t i = 0; i + LANES <= n; i += LANES) { F8 x; memcpy(&x, from + i, sizeof x); exps(&x); memcpy(to + i, &x, sizeof x); } }
#endif
