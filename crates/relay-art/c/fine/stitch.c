// Lines of stitches as threads of their own: each comes up out of the cloth, lies on it and goes down again, so that it is as sharp from near as from far, in any
// viewer. Sixteen triangles each and one small picture of twisted thread for all. See fine.h.
#include "fine/fine.h"
#include <float.h>

enum { RINGS = 5, ROUND = 3 };
/// The way out of the surface at the nearest place on it.
static bool on_it(const Bvh *b, const V3s *ways, V3 p, V3 *at, V3 *out) {
    Near n;
    if (!b || !bvh_nearest(b, p, .05f, &n)) return false;
    *at = n.at; *out = AT(*ways, n.tri);
    return dot(*out, *out) > .5f;
}
void weft_threads(Mem *m, const FineSeam *s, const Bvh *on, V3s ways, FineThreads *out) {
    const double pitch = s->length + s->gap;
    // The whole line, step by step along it: the first stitch begins where it does, and what is left over at the end is shared out.
    double all = 0.;
    for (size_t i = 0; i + 1 < s->line.n; i++) all += (double)len(sub(s->line.p[i + 1], s->line.p[i]));
    const size_t n = place((all + s->gap) / pitch + .5);
    if (!n || !(all > 0.)) return;
    const double step = n > 1 ? (all - s->length) / (double)(n - 1) : 0.;
    size_t leg = 0;
    double past = 0.;
    const float r = (float)s->wide / 2.f;
    static const double WHERE[RINGS] = {0., .14, .5, .86, 1.};
    static const float HIGH[RINGS] = {-1.9f, .55f, .8f, .55f, -1.9f};       // of its middle over the cloth, in half threads
    for (size_t k = 0; k < n; k++) {
        const size_t from = out->at.n;
        V3 mid[RINGS], up[RINGS];
        for (int i = 0; i < RINGS; i++) {
            double t = step * (double)k + s->length * WHERE[i];
            // A stitch reaches back no further than the leg it began on or the few before it.
            while (leg && t < past) { leg--; past -= (double)len(sub(AT(s->line, leg + 1), AT(s->line, leg))); }
            double l = (double)len(sub(AT(s->line, leg + 1), AT(s->line, leg)));
            while (t > past + l && leg + 2 < s->line.n) { past += l; leg++; l = (double)len(sub(AT(s->line, leg + 1), AT(s->line, leg))); }
            const V3 p = lerp(AT(s->line, leg), AT(s->line, leg + 1), l > 0. ? (float)within((t - past) / l, 0., 1.) : 0.f);
            mid[i] = p; up[i] = v3(0.f, 0.f, 1.f);
            if (!on_it(on, &ways, p, &mid[i], &up[i]) || s->loose) mid[i] = p;
        }
        const float bow = (float)(out->n % 7) / 7.f - .43f;               // no two lie quite alike
        for (int i = 0; i < RINGS; i++) {
            const V3 along = unit(sub(mid[i + 1 < RINGS ? i + 1 : i], mid[i ? i - 1 : i])), side = unit(cross(up[2], along)), top = unit(cross(along, side));
            const V3 at = add(add(mid[i], mul(up[i], HIGH[i] * r)), mul(side, bow * r * .35f * (i == 2 ? 1.f : -.3f)));
            for (int j = 0; j < ROUND; j++) {
                const float a = (float)(j - 1) * 1.45f;
                const V3 w = add(mul(side, sinf(a)), mul(top, cosf(a)));
                PUSH(m, out->at, add(at, mul(w, r)));
                PUSH(m, out->way, unit(w));
                PUSH(m, out->uv, ((V2){{(float)(s->length * WHERE[i] / (s->wide * 2.)) + bow, (float)j / (float)(ROUND - 1) * .5f}}));
            }
        }
        for (uint32_t i = 0; i + 1 < RINGS; i++) for (uint32_t j = 0; j + 1 < ROUND; j++) {
            const uint32_t a = (uint32_t)from + i * ROUND + j, b = a + 1, c = a + ROUND, d = c + 1;
            const uint32_t q[6] = {a, c, b, b, c, d};
            for (int e = 0; e < 6; e++) PUSH(m, out->corners, q[e]);
        }
        out->n++;
    }
}
/// Three plies turned about each other, two threads long and once round.
bool weft_thread_png(Mem *m, Bytes *color, Bytes *normal, Wrong *w) {
    enum { WIDE = 128, HIGH_ = 64 };
    Floats h = {0};
    Bytes c = {0}, n = {0};
    SIZED(m, h, WIDE * HIGH_); SIZED(m, c, WIDE * HIGH_ * 3); SIZED(m, n, WIDE * HIGH_ * 3);
    for (int y = 0; y < HIGH_; y++) for (int x = 0; x < WIDE; x++) {
        const float u = (float)x / (float)WIDE, v = (float)y / (float)HIGH_, t = (u * 3.f + v * 3.f), q = (t - floorf(t)) * 2.f - 1.f, f = (u * 9.f - v * 14.f + .5f * noise_smooth(v3(u * 6.f, v * 6.f, .5f), 7u, (Wrap){{6, 6, 0}}));
        h.p[y * WIDE + x] = sqrtf(mostf(1.f - q * q * .96f, 0.f)) + .06f * sinf(f * 6.2831853f);
        const uint8_t tone = (uint8_t)withinf(255.f * (.45f + .55f * h.p[y * WIDE + x]), 0.f, 255.f);
        for (int k = 0; k < 3; k++) c.p[(y * WIDE + x) * 3 + k] = tone;
    }
    for (int y = 0; y < HIGH_; y++) for (int x = 0; x < WIDE; x++) {
#define H(i, j) h.p[((y + (j) + HIGH_) % HIGH_) * WIDE + (x + (i) + WIDE) % WIDE]
        const V3 o = unit(v3((H(-1, 0) - H(1, 0)) * 1.6f, (H(0, 1) - H(0, -1)) * 1.6f, 1.f));
#undef H
        for (int k = 0; k < 3; k++) n.p[(y * WIDE + x) * 3 + k] = (uint8_t)withinf(o.c[k] * 127.5f + 128.f, 0.f, 255.f);
    }
    PngAsk ask = {.wide = WIDE, .high = HIGH_, .kind = PNG_RGB, .bits = 8, .how = PNG_SMALL};
    return png_write(m, &ask, n.p, n.n, normal, w) && (ask.srgb = true, png_write(m, &ask, c.p, c.n, color, w));
}
