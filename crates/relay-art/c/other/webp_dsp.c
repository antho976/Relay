// libwebp's sums over pixels, in plain C and for processors with SSE2: the same numbers from both.
// A compiler whose own default is a newer processor (Ubuntu's gcc) would have libwebp ask for its files for SSE4.1 and AVX2, which are not here.
#undef __SSE4_1__
#undef __AVX2__
#define WEBP_USE_THREAD
#include "src/dsp/cpu.c"
#include "src/dsp/alpha_processing.c"
#include "src/dsp/alpha_processing_sse2.c"
#include "src/dsp/dec.c"
#include "src/dsp/dec_clip_tables.c"
#include "src/dsp/dec_sse2.c"
#include "src/dsp/filters.c"
#include "src/dsp/filters_sse2.c"
#include "src/dsp/lossless.c"
#include "src/dsp/lossless_sse2.c"
#include "src/dsp/rescaler.c"
#include "src/dsp/rescaler_sse2.c"
#include "src/dsp/yuv.c"
#include "src/dsp/yuv_sse2.c"
#include "src/dsp/upsampling.c"
#include "src/dsp/upsampling_sse2.c"
