// Its code, as a system header: it is not held to the warnings of our own. Each .c of ours that takes it in names one part of it, which
// is built for the processors that part is for; which one runs is asked of the processor (blake3_dispatch.c).
#pragma GCC system_header
#include <immintrin.h>
#include <string.h>
#include <assert.h>
#include "other/blake3/blake3_impl.h"
#if defined BLAKE3_SSE41
#define BLAKE3_FOR "sse4.1"
#elif defined BLAKE3_AVX2
#define BLAKE3_FOR "avx2"
#elif defined BLAKE3_AVX512
#define BLAKE3_FOR "avx512f,avx512vl"
#endif
#ifdef BLAKE3_FOR
#ifdef __clang__
#pragma clang attribute push(__attribute__((target(BLAKE3_FOR))), apply_to = function)
#elif defined BLAKE3_SSE41
#pragma GCC target("sse4.1")
#elif defined BLAKE3_AVX2
#pragma GCC target("avx2")
#else
#pragma GCC target("avx512f,avx512vl")
#endif
#endif
#if defined BLAKE3_SSE41
#include "other/blake3/blake3_sse41.c"
#elif defined BLAKE3_AVX2
#include "other/blake3/blake3_avx2.c"
#elif defined BLAKE3_AVX512
#include "other/blake3/blake3_avx512.c"
#elif defined BLAKE3_SSE2
#include "other/blake3/blake3_sse2.c"
#else
#include "other/blake3/blake3.c"
#include "other/blake3/blake3_dispatch.c"
#include "other/blake3/blake3_portable.c"
#endif
#if defined BLAKE3_FOR && defined __clang__
#pragma clang attribute pop
#endif
