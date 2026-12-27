#include "act/act.h"

static float far_(V2 v) { return hypotf(v.c[0], v.c[1]); }
bool weigh_carried(Mem *mem, const Figure *f, const Clip *own, Pose rest, float w, double slow, V2s over, size_t lead, Floats may, unsigned threads) {
    Mem own_;
    mem_open(&own_);
    Mem *m = &own_;
    (void)mem;
    size_t n = over.n, long_ = place((double)ceilf(0.2f * (float)slow * own->fps));
    Leants off = sense_leans(m, f, own, rest, threads);
    V2s need = {0}, most_ = {0};
    SIZED(m, need, n);
    FILL(need, ((V2){{0.f, 0.f}}));
    // Past it for a moment it is on its way to the next thing that holds it, as anyone is.
    for (size_t i = 0; i < n;) {
        size_t to = i;
        while (to < n && AT(off, to).is && AT(off, to).far > 0.045f * w) to++;
        if (to - i >= long_)
            for (size_t k = i; k < to; k++) { const Leant *o = &AT(off, k); if (o->is) { float far = o->far - 0.025f * w; AT(need, k) = (V2){{-o->way[0] * far, -o->way[1] * far}}; } }
        i = to > i + 1 ? to : i + 1;
    }
    bool any = false;
    for (size_t i = 0; i < n; i++) if (far_(need.p[i]) != 0.f) any = true;
    if (any) {
        int64_t r = (int64_t)lead / 2 + 1, last = (int64_t)n - 1;
        SIZED(m, most_, n);
        for (int64_t i = 0; i <= last; i++) {
            V2 a = {{0.f, 0.f}};
            for (int64_t k = -r; k <= r; k++) { int64_t j = i + k < 0 ? 0 : i + k > last ? last : i + k; V2 b = AT(need, j); if (far_(b) > far_(a)) a = b; }
            most_.p[i] = a;
        }
        for (int64_t i = 0; i <= last; i++) {
            float sum[2] = {0.f, 0.f}, all = 0.f;
            for (int64_t k = -r; k <= r; k++) {
                int64_t j = i + k < 0 ? 0 : i + k > last ? last : i + k;
                float by = (float)(r + 1 - (k < 0 ? -k : k));
                all += by;
                for (int a = 0; a < 2; a++) sum[a] += AT(most_, j).c[a] * by;
            }
            for (int a = 0; a < 2; a++) AT(over, i).c[a] += sum[a] / all * AT(may, i);
        }
    }
    mem_close(m);
    return any;
}
