// Scales: rows of round plates one over the next like tiles, a row between two, their free edge to the tail.
#include "fish/work.h"
#include "fish/scales.h"

static uint32_t mixed(uint32_t a, uint32_t b) { uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu; h ^= h >> 15; h *= 0xC2B2AE35u; return h ^ h >> 13; }
FishScale fish_scale(float along, float round_, float wide) {
    // Rows half a scale apart. The one farthest to the front that has the place lies on top.
    const float R = 0.74f, row = along * 2.f; FishScale o = {.rise = 0.f, .each = 0.5f};
    for (int k = -3; k <= 1; k++) {
        const float i = floorf(row) + (float)k, odd = remf(i, 2.f) * 0.5f, j = floorf(round_ - odd + 0.5f), da = along - (i * 0.5f + 0.5f), db = (round_ - odd - j) * 1.12f, d = sqrtf(da * da + db * db);
        if (d > R) continue;
        const float in = 1.f - d / R, back = withinf((da + R) / (2.f * R), 0.f, 1.f);
        o.edge = da > 0.f ? 1.f - ease_(0.f, 0.20f, in) : 0.f;
        o.rise = (0.25f + 0.75f * back) * ease_(0.f, 0.12f, in);
        o.each = (float)(mixed((uint32_t)(int32_t)i, (uint32_t)(int32_t)j) & 0xFFFFu) / 65535.f;
        break;
    }
    // What a pixel cannot show is its mean.
    const float gone = ease_(0.22f, 0.70f, wide);
    o.rise = to(o.rise, 0.6f, gone); o.edge = to(o.edge, 0.16f, gone); o.each = to(o.each, 0.5f, gone);
    return o;
}
