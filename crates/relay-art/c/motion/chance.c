#include "motion/move.h"

Chance chance_new(uint64_t seed) { return (Chance){(seed * 0x9E3779B97F4A7C15u) ^ 0x5851F42D4C957F2Du}; }
float chance_roll(Chance *d) {
    d->at += 0x9E3779B97F4A7C15u;
    uint64_t z = d->at;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
    return (float)((z ^ (z >> 31)) >> 40) / 16777216.f;
}

/// Waves that never repeat within a clip and come round at its end, none at its start.
Waves chance_waves(Chance *d, double long_, double slow, double fast) {
    Waves w;
    int32_t a = (int32_t)within(most(round(long_ / slow), 1.), 1., 2147483647.), z = (int32_t)within(most(round(long_ / fast), 2.), 2., 2147483647.);
    for (int i = 0; i < 4; i++) {
        float first = chance_roll(d), second = chance_roll(d), k = (float)a + (float)(z - a) * ((float)i + first * 0.7f) / 4.f;
        w.c[i][0] = mostf(roundf(k), 1.f);
        w.c[i][1] = second * TAUf;
        w.c[i][2] = 1.f / (1.f + 0.7f * (float)i);
    }
    return w;
}
float chance_wave(const Waves *w, float u) {
    float sum = -0.f;
    for (int i = 0; i < 4; i++) { const float *c = w->c[i]; sum += c[2] * (sinf(c[0] * u * TAUf + c[1]) - sinf(c[1])); }
    return sum * 0.5f;
}
