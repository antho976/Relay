// The noise of tex/layers.h for sixteen places at once, for a processor that has room for them: the same numbers as eight at a time.
#define WIDE_LANES 16
#include "tex/layers.h"

#if defined(__x86_64__)
#define BROAD(name, params, args) __attribute__((target("avx512f,avx512vl,avx512dq,avx512bw"))) void name##_broad params { name##_body args; }
BROAD(noise_smooth_all, (V3s p, uint32_t seed, Wrap w, Floats out), (p, seed, w, out))
BROAD(noise_fbm, (V3s p, uint32_t octaves, uint32_t seed, Wrap w, Floats out), (p, octaves, seed, w, out))
BROAD(noise_places, (V3s p, Rich r, Wrap w, V3s out), (p, r, w, out))
BROAD(noise_rich, (V3s p, Rich r, Wrap w, Floats out), (p, r, w, out))
#endif
