// Its code, as a system header: it is not held to the warnings of our own.
#pragma GCC system_header
#define BLAKE3_NO_SSE41
#define BLAKE3_NO_AVX512
#include "other/blake3/blake3.c"
#include "other/blake3/blake3_portable.c"
#include "other/blake3/blake3_dispatch.c"
// Two names both files have for themselves.
#define compress_pre compress_pre_sse2
#define round_fn round_fn_sse2
#include "other/blake3/blake3_sse2.c"
