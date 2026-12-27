#pragma GCC system_header
#define BLAKE3_NO_SSE41
#define BLAKE3_NO_AVX512
#include <immintrin.h>
#include <string.h>
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("avx2"))), apply_to = function)
#include "other/blake3/blake3_avx2.c"
#pragma clang attribute pop
#else
#pragma GCC push_options
#pragma GCC target("avx2")
#include "other/blake3/blake3_avx2.c"
#pragma GCC pop_options
#endif
