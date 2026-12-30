// See beside.h. The subject's outline put right before anything is measured by it: on a ground that is plain round about, what differs from it and has a sharp edge is the subject's
// (dark steel before a dark wall), and what is only the ground in shadow, with an edge that fades, is not.
#include "beside/in.h"

static float sq(float x) { return x * x; }
static float unlike(V3 a, V3 b) { return sqrtf(0.35f * sq(a.c[0] - b.c[0]) + sq(a.c[1] - b.c[1]) + sq(a.c[2] - b.c[2])); }
/// The means of what is `in` round about each pixel, `r` to each side; `many` of them.
static void round_about(Mem *own, const V3s *v, const Flags *in, size_t w, size_t h, size_t r, V3s *mean, Floats *many) {
    Reals sum = {0};
    SIZED(own, sum, (w + 1) * (h + 1) * 4);
    FILL(sum, 0.);
    for (size_t y = 0; y < h; y++) {
        double row[4] = {0.};
        for (size_t x = 0; x < w; x++) {
            const size_t i = y * w + x;
            if (AT(*in, i)) { for (int c = 0; c < 3; c++) row[c] += (double)AT(*v, i).c[c]; row[3] += 1.; }
            for (size_t c = 0; c < 4; c++) AT(sum, ((y + 1) * (w + 1) + x + 1) * 4 + c) = row[c] + AT(sum, (y * (w + 1) + x + 1) * 4 + c);
        }
    }
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t x0 = x > r ? x - r : 0, y0 = y > r ? y - r : 0, x1 = x + r + 1 < w ? x + r + 1 : w, y1 = y + r + 1 < h ? y + r + 1 : h;
        double s[4];
        for (size_t c = 0; c < 4; c++) s[c] = AT(sum, (y1 * (w + 1) + x1) * 4 + c) - AT(sum, (y0 * (w + 1) + x1) * 4 + c) - AT(sum, (y1 * (w + 1) + x0) * 4 + c) + AT(sum, (y0 * (w + 1) + x0) * 4 + c);
        AT(*many, y * w + x) = (float)s[3];
        if (s[3] > 0.5) for (int c = 0; c < 3; c++) AT(*mean, y * w + x).c[c] = (float)(s[c] / s[3]);
    }
}
void beside_cut(Mem *m, const PlateOf *p, CutOf *c, unsigned threads) {
    const size_t w = p->w, h = p->h, n = w * h;
    if (strcmp(c->how, "colour") && strcmp(c->how, "box and colour")) return;
    if (w < 40 || h < 40 || c->mask.n != n) return;
    Mem own;
    mem_open(&own);
    V3s lab = {0}, ground = {0};
    Floats far = {0}, many = {0}, off = {0};
    Ids at = {0};
    Flags out = {0};
    SIZED(&own, lab, n); SIZED(&own, ground, n); SIZED(&own, many, n); SIZED(&own, off, n); SIZED(&own, out, n);
    subject_labs(p->px.p, n, threads, lab.p);
    subject_far(&own, c->mask.p, w, h, threads, &far, &at);
    const float side = (float)(w > h ? w : h), rim = 0.02f * side;
    // The ground round about each place: twice, the second time without what is unlike it.
    for (size_t i = 0; i < n; i++) out.p[i] = far.p[i] > rim;
    const size_t r = place((double)(0.05f * side));
    FILL(ground, ((V3){{0.f, 0.f, 0.f}}));
    for (int turn = 0; turn < 3; turn++) {
        for (size_t wide_ = r << (turn ? 0 : 1); wide_ < w + h; wide_ *= 2) {
            V3s mean = {0};
            Floats k = {0};
            SIZED(&own, mean, n); SIZED(&own, k, n);
            round_about(&own, &lab, &out, w, h, wide_, &mean, &k);
            bool left = false;
            for (size_t i = 0; i < n; i++) if (wide_ == r << (turn ? 0 : 1) || !(many.p[i] > 0.f)) { const bool is = k.p[i] > 0.05f * sq(2.f * (float)wide_); many.p[i] = is ? 1.f : 0.f; if (is) ground.p[i] = mean.p[i]; else left = true; }
            LET_GO(&own, mean); LET_GO(&own, k);
            if (!left) break;
        }
        if (turn == 2) break;
        for (size_t i = 0; i < n; i++) out.p[i] = far.p[i] > (turn ? 0.3f : 1.f) * rim && many.p[i] > 0.f && unlike(lab.p[i], ground.p[i]) < 0.03f;
    }
    // How restless it is by itself: of a rich one nothing can be said.
    Floats rest = {0};
    for (size_t i = 0; i < n; i++) { off.p[i] = many.p[i] > 0.f ? unlike(lab.p[i], ground.p[i]) : 0.f; if (far.p[i] > rim && i % 7 == 0) PUSH(&own, rest, off.p[i]); }
    if (rest.n < 50) { mem_close(&own); return; }
    subject_sort(&own, &rest);
    const float noise = rest.p[rest.n / 2], wild = rest.p[rest.n * 9 / 10];
    if (noise > 0.02f || wild > 0.08f) { mem_close(&own); return; }
    const float least_ = mostf(0.018f, 4.f * noise);
    // How sharp the picture is at each pixel, over two pixels to each side.
    Floats step = {0};
    SIZED(&own, step, n);
    FILL(step, 0.f);
    for (size_t y = 2; y + 2 < h; y++) for (size_t x = 2; x + 2 < w; x++) {
        const size_t i = y * w + x;
        step.p[i] = mostf(unlike(lab.p[i - 2], lab.p[i + 2]), unlike(lab.p[i - 2 * w], lab.p[i + 2 * w]));
    }
    // What is as the ground is, only darker: 1 in the shade, its hue the same; 2 out of the sun, where the sky's blue is left; 0 neither.
    Flags shade = {0};
    SIZED(&own, shade, n);
    for (size_t i = 0; i < n; i++) {
        const V3 a = lab.p[i], g = ground.p[i];
        const float k = a.c[0] / mostf(g.c[0], 0.05f), r_ = a.c[1] - g.c[1] * k, b = a.c[2] - g.c[2] * k, most_ = mostf(0.012f, 2.5f * noise);
        const bool darker = many.p[i] > 0.f && k < 1.f && k > 0.3f;
        shade.p[i] = !darker ? 0 : hypotf(r_, b) < most_ ? 1 : k < 0.9f && a.c[2] < -0.03f && b < 0.f && b > -0.05f && fabsf(r_) < most_ ? 2 : 0;
    }
    for (int step_ = 0; step_ < 3; step_++) {
        // First what is the ground in shadow goes, out of the sun and in the shade; then what is the subject's comes.
        const int turn = step_ == 2;
        Flags odd = {0}, on = {0};
        Ids of;
        CutLumps lumps;
        SIZED(&own, odd, n);
        SIZED(&own, on, n);
        copy(on.p, c->mask.p, n);
        for (size_t i = 0; i < n; i++) {
            if (turn) { odd.p[i] = !on.p[i] && off.p[i] > least_ && shade.p[i] != 2 && far.p[i] < 0.35f * side; continue; }
            odd.p[i] = 0;
            if (!on.p[i] || !(many.p[i] > 0.f)) continue;
            odd.p[i] = step_ ? off.p[i] < least_ || shade.p[i] == 1 : shade.p[i] == 2;
        }
        subject_pieces(&own, odd.p, w, h, false, &of, &lumps);
        // Along the part of its rim where it meets the ground: is there a step?
        Reals sum = {0};
        Ids rim_ = {0};
        Ids dark = {0};
        SIZED(&own, dark, lumps.n * 3);
        FILL(dark, 0);
        for (size_t i = 0; i < n; i++) if (odd.p[i]) AT(dark, of.p[i] * 3 + shade.p[i])++;
        SIZED(&own, sum, lumps.n * 2);
        SIZED(&own, rim_, lumps.n);
        FILL(sum, 0.);
        FILL(rim_, 0);
        for (size_t y = 3; y + 3 < h; y++) for (size_t x = 3; x + 3 < w; x++) {
            const size_t i = y * w + x;
            if (!odd.p[i]) continue;
            const size_t to[4] = {i - 1, i + 1, i - w, i + w};
            bool edge = false;
            for (int k = 0; k < 4; k++) edge |= !odd.p[to[k]] && !on.p[to[k]];
            if (!edge) continue;
            const uint32_t l = of.p[i];
            float s = 0.f;
            for (int k = 0; k < 4; k++) s = mostf(s, step.p[to[k]]);
            sum.p[l * 2] += s > 0.022f ? 1. : 0.;
            sum.p[l * 2 + 1] += (double)s;
            rim_.p[l]++;
        }
        for (size_t i = 0; i < n; i++) {
            if (!odd.p[i]) continue;
            const uint32_t l = of.p[i];
            const CutLump *u = &AT(lumps, l);
            const float sharp = rim_.p[l] ? (float)(sum.p[l * 2] / (double)rim_.p[l]) : 0.f;
            if (u->n < n / 20000 + 12 || rim_.p[l] < 9) continue;
            const float all_ = (float)u->n, shaded = (float)dark.p[l * 3 + 1] / all_, blue = (float)dark.p[l * 3 + 2] / all_;
            if (turn ? sharp > (shaded + blue > 0.6f ? 0.8f : 0.6f) && blue < 0.4f : sharp < 0.45f || blue > 0.4f) c->mask.p[i] = turn ? 1 : 0;
        }
    }
    (void)m;
    mem_close(&own);
}
