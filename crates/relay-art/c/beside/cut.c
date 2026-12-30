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
/// The ground as the rim of the picture has it, carried on over all of it: a bent plane for each of the three. What is `out` there and far from it is no ground, however large it is. False: the rim itself is not plain.
static bool carried(Mem *own, const V3s *lab, const Flags *out, size_t w, size_t h, V3s *ground) {
    enum { T = 6 };
    const size_t n = w * h, in = (w < h ? w : h) / 10 + 1;
    double c[3][T] = {{0.}};
    Floats off = {0};
    for (int turn = 0; turn < 3; turn++) {
        double a[T][T + 3] = {{0.}};
        size_t many = 0;
        for (size_t i = 0; i < n; i += 3) {
            const size_t x = i % w, y = i / w;
            if (!AT(*out, i) || (x >= in && y >= in && x + in < w && y + in < h) || (turn && unlike(lab->p[i], ground->p[i]) > (turn == 1 ? 0.08f : 0.05f))) continue;
            const double u = 2. * (double)x / (double)w - 1., v = 2. * (double)y / (double)h - 1., t[T] = {1., u, v, u * u, u * v, v * v};
            for (int r = 0; r < T; r++) { for (int k = 0; k < T; k++) a[r][k] += t[r] * t[k]; for (int k = 0; k < 3; k++) a[r][T + k] += t[r] * (double)lab->p[i].c[k]; }
            many++;
        }
        if (many < 200) return false;
        for (int r = 0; r < T; r++) a[r][r] += 1e-6 * (double)many;
        for (int r = 0; r < T; r++) {
            if (!(fabs(a[r][r]) > 1e-12)) return false;
            for (int q = 0; q < T; q++) if (q != r) { const double k = a[q][r] / a[r][r]; for (int j = r; j < T + 3; j++) a[q][j] -= k * a[r][j]; }
        }
        for (int k = 0; k < 3; k++) for (int r = 0; r < T; r++) c[k][r] = a[r][T + k] / a[r][r];
        for (size_t i = 0; i < n; i++) {
            const double u = 2. * (double)(i % w) / (double)w - 1., v = 2. * (double)(i / w) / (double)h - 1., t[T] = {1., u, v, u * u, u * v, v * v};
            for (int k = 0; k < 3; k++) { double s = 0.; for (int r = 0; r < T; r++) s += c[k][r] * t[r]; ground->p[i].c[k] = (float)s; }
            if (turn == 2 && i % 7 == 0 && out->p[i] && (i % w < in || i / w < in || i % w + in >= w || i / w + in >= h)) PUSH(own, off, unlike(lab->p[i], ground->p[i]));
        }
    }
    if (off.n < 50) return false;
    subject_sort(own, &off);
    return off.p[off.n * 3 / 4] < 0.035f;
}
/// The light of a colour, red, green and blue.
static V3 light_of(V3 c) {
    float l = c.c[0] + 0.3963377774f * c.c[1] + 0.2158037573f * c.c[2], m = c.c[0] - 0.1055613458f * c.c[1] - 0.0638541728f * c.c[2], s = c.c[0] - 0.0894841775f * c.c[1] - 1.2914855480f * c.c[2];
    l = l * l * l; m = m * m * m; s = s * s * s;
    return v3(4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s, -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s, -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s);
}
/// Whether the sky alone could make that of the ground: it leaves somewhat more of its blue than of its red, never several times as much, and of its green what lies between.
static bool of_the_sky(V3 is, V3 ground) {
    const V3 a = light_of(is), b = light_of(ground);
    const float r = mostf(a.c[0], 0.0005f) / mostf(b.c[0], 0.002f), g = mostf(a.c[1], 0.0005f) / mostf(b.c[1], 0.002f), u = mostf(a.c[2], 0.0005f) / mostf(b.c[2], 0.002f);
    return u < 2.3f * r && g < 1.55f * r && g > 0.93f * r && u > 0.95f * g;
}
/// Where the ground gets to from the border of the picture without stepping over an edge, `gap` pixels wide the least hole it goes through: what it does not get to hangs together by its outline, even
/// where its own colour happens to be the ground's.
static Flags reached(Mem *own, const Flags *on, const Floats *step, const Flags *shade, float plain, size_t w, size_t h, float gap, unsigned threads) {
    const size_t n = w * h;
    Flags wall = {0}, open = {0}, none = {0};
    Floats far = {0};
    Ids at = {0}, todo = {0};
    SIZED(own, wall, n); SIZED(own, open, n); SIZED(own, none, n); SIZED(own, todo, n);
    size_t many = 0;
    // The edge of a shadow holds nothing back.
    for (size_t i = 0; i < n; i++) wall.p[i] = shade->p[i] >= 2 && !on->p[i];
    subject_far(own, wall.p, w, h, threads, &far, &at);
    for (size_t i = 0; i < n; i++) wall.p[i] = on->p[i] || (step->p[i] > plain && far.p[i] > 3.5f);
    subject_far(own, wall.p, w, h, threads, &far, &at);
    FILL(open, 0);
#define GO(i_) do { const size_t q_ = (i_); if (!AT(open, q_) && AT(far, q_) > gap) { open.p[q_] = 1; AT(todo, many++) = (uint32_t)q_; } } while (0)
    for (size_t x = 0; x < w; x++) { GO(x); GO((h - 1) * w + x); }
    for (size_t y = 0; y < h; y++) { GO(y * w); GO(y * w + w - 1); }
    while (many) {
        const size_t i = AT(todo, --many), x = i % w, y = i / w;
        if (x) GO(i - 1);
        if (x + 1 < w) GO(i + 1);
        if (y) GO(i - w);
        if (y + 1 < h) GO(i + w);
    }
#undef GO
    // Back to the edge itself: a step is seen two pixels off already.
    subject_far(own, open.p, w, h, threads, &far, &at);
    for (size_t i = 0; i < n; i++) none.p[i] = far.p[i] > gap + 2.2f;
    return none;
}
Flags differ_cut(Mem *m, const PlateOf *p, CutOf *c, unsigned threads) {
    Flags doubt = {0};
    const size_t w = p->w, h = p->h, n = w * h;
    if (strcmp(c->how, "colour") && strcmp(c->how, "box and colour")) return doubt;
    if (w < 40 || h < 40 || c->mask.n != n) return doubt;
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
    const bool sure = carried(&own, &lab, &out, w, h, &ground);
    if (sure) for (size_t i = 0; i < n; i++) out.p[i] = out.p[i] && unlike(lab.p[i], ground.p[i]) < 0.075f;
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
        for (size_t i = 0; i < n; i++) out.p[i] = far.p[i] > (turn ? 0.3f : 1.f) * rim && many.p[i] > 0.f && unlike(lab.p[i], ground.p[i]) < 0.03f && (out.p[i] || !sure);
    }
    // How restless it is by itself: of a rich one nothing can be said.
    Floats rest = {0};
    for (size_t i = 0; i < n; i++) { off.p[i] = many.p[i] > 0.f ? unlike(lab.p[i], ground.p[i]) : 0.f; if (far.p[i] > rim && i % 7 == 0 && (out.p[i] || !sure)) PUSH(&own, rest, off.p[i]); }
    if (rest.n < 50) { mem_close(&own); return doubt; }
    subject_sort(&own, &rest);
    const float noise = rest.p[rest.n / 2], wild = rest.p[rest.n * 9 / 10];
    if (noise > 0.02f || wild > 0.08f) { mem_close(&own); return doubt; }
    const float least_ = mostf(0.018f, 4.f * noise);
    // How sharp the picture is at each pixel, over two pixels to each side.
    Floats step = {0};
    SIZED(&own, step, n);
    FILL(step, 0.f);
    for (size_t y = 2; y + 2 < h; y++) for (size_t x = 2; x + 2 < w; x++) {
        const size_t i = y * w + x;
        step.p[i] = mostf(unlike(lab.p[i - 2], lab.p[i + 2]), unlike(lab.p[i - 2 * w], lab.p[i + 2 * w]));
    }
    // An edge is a step that the ground by itself has nowhere.
    Floats own_ = {0};
    for (size_t i = 0; i < n; i++) if (far.p[i] > 2.f * rim && i % 5 == 0 && off.p[i] < least_) PUSH(&own, own_, step.p[i]);
    if (own_.n > 1) subject_sort(&own, &own_);
    const float plain = mostf(0.010f, own_.n ? 1.3f * own_.p[own_.n * 99 / 100] : 5.f * noise);
    // What is as the ground is, only darker: 1 in the shade, its hue the same; 2 out of the sun, where the sky's blue is left, 3 where that may be so; 0 neither.
    // `dim`: how much darker, as a power of e.
    Flags shade = {0};
    Floats dim = {0};
    SIZED(&own, dim, n);
    SIZED(&own, shade, n);
    for (size_t i = 0; i < n; i++) {
        const V3 a = lab.p[i], g = ground.p[i];
        const float k = a.c[0] / mostf(g.c[0], 0.05f), r_ = a.c[1] - g.c[1] * k, b = a.c[2] - g.c[2] * k, most_ = mostf(0.012f, 2.5f * noise);
        const bool darker = many.p[i] > 0.f && k < 1.f && k > 0.12f;
        shade.p[i] = !darker ? 0 : hypotf(r_, b) < most_ ? 1 : k < 0.9f && b < 0.f && b > -0.075f && r_ > -0.032f && r_ < mostf(most_, 0.016f) && of_the_sky(a, g) ? 2 : 0;
        // Of a warm ground the shade is only less warm: so is dark steel, and which of the two it is the whole piece says.
        if (shade.p[i] == 2 && a.c[2] > -0.03f) shade.p[i] = 3;
        dim.p[i] = darker ? logf(k) : 0.f;
    }
    Flags unsure = {0}, taken = {0};
    SIZED(&own, unsure, n);
    SIZED(&own, taken, n);
    FILL(unsure, 0);
    FILL(taken, 0);
    for (int step_ = 0; step_ < 3; step_++) {
        // First what is the ground in shadow goes, out of the sun and in the shade; then what is the subject's comes.
        const int turn = step_ == 2;
        Flags odd = {0}, on = {0}, none = {0};
        Ids of, thread = {0};
        CutLumps lumps;
        SIZED(&own, odd, n);
        SIZED(&own, on, n);
        copy(on.p, c->mask.p, n);
        if (turn) none = reached(&own, &on, &step, &shade, plain, w, h, 0.004f * side, threads);
        for (size_t i = 0; i < n; i++) {
            if (turn) { odd.p[i] = !on.p[i] && !taken.p[i] && (off.p[i] > least_ || none.p[i]) && shade.p[i] != 2; continue; }
            odd.p[i] = 0;
            if (!on.p[i] || !(many.p[i] > 0.f)) continue;
            odd.p[i] = step_ ? off.p[i] < 2.f * least_ || shade.p[i] == 1 : shade.p[i] >= 2;
        }
        subject_pieces(&own, odd.p, w, h, false, &of, &lumps);
        // Along the part of its rim where it meets the ground: is there a step?
        Reals sum = {0};
        Ids rim_ = {0};
        Ids dark = {0};
        SIZED(&own, dark, lumps.n * 4);
        FILL(dark, 0);
        // How even it is: a shadow takes as much of the light everywhere, a thing turns to it and away. And how near what is there already.
        Floats even = {0}, near = {0};
        Floats *by_lump = mem_grow(&own, NULL, &(size_t){0}, lumps.n + 1, sizeof *by_lump);
        memset(by_lump, 0, (lumps.n + 1) * sizeof *by_lump);
        SIZED(&own, even, lumps.n);
        SIZED(&own, near, lumps.n);
        FILL(near, FLT_MAX);
        for (size_t i = 0; i < n; i++) if (odd.p[i]) { const uint32_t l = of.p[i]; AT(dark, l * 4 + shade.p[i])++; if (shade.p[i] == 3) PUSH(&own, by_lump[l], dim.p[i]); near.p[l] = leastf(near.p[l], far.p[i]); }
        // How much of it lies about its middle darkness.
        Floats known = {0};
        SIZED(&own, known, lumps.n);
        for (size_t l = 0; l < lumps.n; l++) {
            Floats *v = &by_lump[l];
            known.p[l] = even.p[l] = 0.f;
            if (!v->n) continue;
            subject_sort(&own, v);
            even.p[l] = v->p[v->n / 2];
            size_t in = 0;
            for (size_t i = 0; i < v->n; i++) in += fabsf(v->p[i] - even.p[l]) < 0.12f;
            known.p[l] = (float)in / (float)v->n;
        }
        SIZED(&own, sum, lumps.n * 2);
        SIZED(&own, rim_, lumps.n);
        FILL(sum, 0.);
        FILL(rim_, 0);
        for (size_t y = 3; y + 3 < h; y++) for (size_t x = 3; x + 3 < w; x++) {
            const size_t i = y * w + x;
            if (!odd.p[i]) continue;
            const size_t to[4] = {i - 1, i + 1, i - w, i + w};
            bool edge = false;
            for (int k = 0; k < 4; k++) edge |= !odd.p[to[k]] && !on.p[to[k]] && !(turn && (taken.p[to[k]] || shade.p[to[k]] == 2) && step.p[to[k]] < 0.022f);
            if (!edge) continue;
            const uint32_t l = of.p[i];
            float s = 0.f;
            for (int k = 0; k < 4; k++) s = mostf(s, step.p[to[k]]);
            sum.p[l * 2] += s > 0.022f ? 1. : 0.;
            sum.p[l * 2 + 1] += s > plain ? 1. : 0.;
            rim_.p[l]++;
        }
        for (size_t i = 0; i < n; i++) {
            if (!odd.p[i]) continue;
            const uint32_t l = of.p[i];
            const CutLump *u = &AT(lumps, l);
            const float sharp = rim_.p[l] ? (float)(sum.p[l * 2] / (double)rim_.p[l]) : 0.f, some = rim_.p[l] ? (float)(sum.p[l * 2 + 1] / (double)rim_.p[l]) : 0.f;
            if (u->n < n / 20000 + 12 || rim_.p[l] < 9 || (turn && 2 * u->n < 3 * (size_t)rim_.p[l])) continue;
            const float all_ = (float)u->n, shaded = (float)dark.p[l * 4 + 1] / all_, maybe = (float)dark.p[l * 4 + 3] / all_;
            const float blue = (float)dark.p[l * 4 + 2] / all_ + (known.p[l] > 0.9f ? maybe : 0.f);
            // Of a shadow and something dark that lies in it only the shadow goes.
            if (!step_ && shade.p[i] == 3 && fabsf(dim.p[i] - even.p[l]) > 0.16f) continue;
            if (turn && near.p[l] > 0.04f * side) continue;
            if (turn ? (sharp > (shaded + blue > 0.6f ? 0.65f : 0.6f) || (some > 0.75f && shaded + blue < 0.4f)) && blue < 0.4f : sharp < (shaded > 0.9f ? 0.8f : 0.45f) || blue > 0.4f) { c->mask.p[i] = turn ? 1 : 0; unsure.p[i] |= !turn && maybe > 0.4f; taken.p[i] |= !step_; }
        }
        // With a shadow goes its edge, where it is neither quite the ground nor quite the shadow.
        if (!step_) {
            Flags gone = {0};
            Floats by = {0};
            Ids of_ = {0};
            SIZED(&own, gone, n);
            for (size_t i = 0; i < n; i++) gone.p[i] = on.p[i] && !c->mask.p[i];
            subject_far(&own, gone.p, w, h, threads, &by, &of_);
            for (size_t i = 0; i < n; i++) if (c->mask.p[i] && by.p[i] < 5.5f && dim.p[i] < 0.f && (shade.p[i] || off.p[i] < 0.7f * off.p[of_.p[i]])) { c->mask.p[i] = 0; unsure.p[i] = unsure.p[of_.p[i]]; taken.p[i] = 1; }
        }
        // What looks to be in the sky's light and goes over into the subject without an edge is its own shaded side.
        if (turn) {
            Flags sky = {0};
            Ids own_of, soft = {0}, hard = {0};
            CutLumps skies;
            SIZED(&own, sky, n);
            for (size_t i = 0; i < n; i++) sky.p[i] = shade.p[i] == 2 && !c->mask.p[i] && !taken.p[i];
            subject_pieces(&own, sky.p, w, h, false, &own_of, &skies);
            SIZED(&own, soft, skies.n);
            SIZED(&own, hard, skies.n);
            FILL(soft, 0);
            FILL(hard, 0);
            for (size_t y = 3; y + 3 < h; y++) for (size_t x = 3; x + 3 < w; x++) {
                const size_t i = y * w + x, to[4] = {i - 1, i + 1, i - w, i + w};
                for (int k = 0; sky.p[i] && k < 4; k++) if (!sky.p[to[k]] && !taken.p[to[k]] && (c->mask.p[to[k]] || off.p[to[k]] < least_)) AT(*((step.p[i] < 0.035f) == (c->mask.p[to[k]] != 0) ? &soft : &hard), own_of.p[i])++;
            }
            for (size_t i = 0; i < n; i++) if (sky.p[i] && AT(skies, own_of.p[i]).n > n / 20000 + 12 && soft.p[own_of.p[i]] > 2 * hard.p[own_of.p[i]]) c->mask.p[i] = 1;
        }
        // What came as a thread along a shadow's edge is none of it.
        if (turn) for (size_t y = 4; y + 4 < h; y++) for (size_t x = 4; x + 4 < w; x++) {
            const size_t i = y * w + x;
            if (!c->mask.p[i]) continue;
            size_t by = 3;
            for (size_t k = 0; k < 49 && by == 3; k++) { const size_t q = (y + k / 7 - 3) * w + x + k % 7 - 3; if (shade.p[q] == 2 && !c->mask.p[q]) by = 5; }
            if (by == 3 && on.p[i]) continue;
            bool full = false;
            for (size_t b = 0; b < by * by && !full; b++) {
                full = true;
                for (size_t k = 0; k < by * by && full; k++) full = c->mask.p[(y + b / by + k / by + 1 - by) * w + x + b % by + k % by + 1 - by] != 0;
            }
            if (!full) PUSH(&own, thread, (uint32_t)i);
        }
        for (size_t i = 0; turn && i < thread.n; i++) c->mask.p[thread.p[i]] = 0;
    }
    // A box that somebody drew holds all of it: the same bag beside it is another.
    subject_boxed(c);
    SIZED(m, doubt, n);
    for (size_t i = 0; i < n; i++) doubt.p[i] = unsure.p[i] && !c->mask.p[i];
    mem_close(&own);
    return doubt;
}
BesideCuts differ_things(Mem *m, const CutOf *c) {
    enum { THINGS = 8 };
    BesideCuts out = {0};
    CutLumps all = {0};
    Ids of = {0}, by = {0};
    if (c->mask.n != c->w * c->h || !c->mask.n) return out;
    Mem own;
    mem_open(&own);
    subject_pieces(&own, c->mask.p, c->w, c->h, true, &of, &all);
    for (size_t i = 0; i < all.n; i++) { size_t j = by.n; PUSH(&own, by, (uint32_t)i); for (; j && all.p[i].n > all.p[by.p[j - 1]].n; j--) by.p[j] = by.p[j - 1]; by.p[j] = (uint32_t)i; }
    size_t n = 0;
    while (n < by.n && 4 * all.p[by.p[n]].n > all.p[by.p[0]].n) n++;
    if (n < 2 || n > THINGS) { mem_close(&own); return out; }
    // Crumbs go with the one whose box they lie in or next to.
    Ids to = {0};
    SIZED(&own, to, all.n);
    for (size_t i = 0; i < all.n; i++) {
        float best = FLT_MAX;
        to.p[i] = 0;
        for (size_t k = 0; k < n; k++) {
            const CutLump *l = &all.p[by.p[k]];
            const float x = mostf(mostf((float)l->b[0] - all.p[i].mid[0], all.p[i].mid[0] - (float)l->b[2]), 0.f), y = mostf(mostf((float)l->b[1] - all.p[i].mid[1], all.p[i].mid[1] - (float)l->b[3]), 0.f), far = by.p[k] == i ? -1.f : hypotf(x, y);
            if (far < best) { best = far; to.p[i] = (uint32_t)k; }
        }
    }
    for (size_t k = 0; k < n; k++) {
        CutOf o = *c;
        o.mask = (Flags){0};
        SIZED(m, o.mask, c->mask.n);
        for (size_t i = 0; i < o.mask.n; i++) o.mask.p[i] = c->mask.p[i] && to.p[of.p[i]] == k;
        for (int r = 0; r < 4; r++) o.runs[r] = false;
        PUSH(m, out, o);
    }
    mem_close(&own);
    return out;
}

// ---- grown round a model that stands about right
typedef struct { const V3 *lab; const Floats *deep; size_t w, h; float side; float *says; } Told_;
/// Whose colours a pixel has, those within the model near by or those outside: 1 to -1, by the few of each that are most like it.
static void told_some(void *of, size_t from, size_t to) {
    enum { ACROSS = 13 };
    const Told_ *t = of;
    const float band = 0.07f * t->side, r = 0.11f * t->side;
    for (size_t i = from; i < to; i++) {
        t->says[i] = 0.f;
        const float d = AT(*t->deep, i);
        if (fabsf(d) > band) continue;
        const float x = (float)(i % t->w), y = (float)(i / t->w);
        float near[2][3] = {{9.f, 9.f, 9.f}, {9.f, 9.f, 9.f}};
        for (int v = 0; v < ACROSS; v++) for (int u = 0; u < ACROSS; u++) {
            const float qx = x + r * (2.f * (float)u / (float)(ACROSS - 1) - 1.f), qy = y + r * (2.f * (float)v / (float)(ACROSS - 1) - 1.f);
            if (!(qx >= 0.f && qy >= 0.f && qx < (float)t->w && qy < (float)t->h)) continue;
            const size_t q = place((double)qy) * t->w + place((double)qx);
            const float its = AT(*t->deep, q);
            // What lies at the outline itself is of neither for sure.
            if (fabsf(its) < 0.018f * t->side) continue;
            float *l = near[its > 0.f];
            const float far = unlike(t->lab[i], t->lab[q]);
            for (int k = 0; k < 3; k++) if (far < l[k]) { for (int z = 2; z > k; z--) l[z] = l[z - 1]; l[k] = far; break; }
        }
        // The third most like: one alone may be anything.
        const float in = near[0][2], out = near[1][2];
        if (in > 8.f || out > 8.f) continue;
        t->says[i] = withinf((out - in) / 0.035f, -1.f, 1.f) * withinf(fabsf(out - in) / (in + out + 0.01f) * 2.f, 0.f, 1.f);
    }
}
void differ_grow(Mem *m, const PlateOf *p, const Flags *mine, CutOf *c, unsigned threads) {
    enum { LONG = 420 };
    if (mine->n != p->w * p->h || !mine->n) return;
    Mem own;
    mem_open(&own);
    const float k = leastf((float)LONG / (float)(p->w > p->h ? p->w : p->h), 1.f);
    size_t to[2] = {place((double)roundf((float)p->w * k)), place((double)roundf((float)p->h * k))};
    for (int i = 0; i < 2; i++) if (to[i] < 8) to[i] = 8;
    const size_t w = to[0], h = to[1], n = w * h;
    Rgbas mask = {0};
    SIZED(&own, mask, mine->n);
    size_t many = 0, b[4] = {p->w, p->h, 0, 0};
    for (size_t i = 0; i < mask.n; i++) { const uint8_t x = mine->p[i] ? 255 : 0; mask.p[i] = (Rgba){{x, x, x, 255}}; if (x) { const size_t u = i % p->w, v = i / p->w; many++; if (u < b[0]) b[0] = u; if (v < b[1]) b[1] = v; if (u + 1 > b[2]) b[2] = u + 1; if (v + 1 > b[3]) b[3] = v + 1; } }
    if (many < 100) { mem_close(&own); return; }
    mask = snap_shrink(&own, p->w, p->h, mask.p, to, threads);
    const Rgbas px = snap_shrink(&own, p->w, p->h, p->px.p, to, threads);
    V3s lab = {0};
    Flags on = {0}, not = {0};
    Floats in = {0}, out = {0}, deep = {0}, says = {0}, lean = {0}, is = {0};
    Ids at = {0};
    V2s part = {0};
    SIZED(&own, lab, n); SIZED(&own, on, n); SIZED(&own, not, n); SIZED(&own, deep, n); SIZED(&own, says, n); SIZED(&own, lean, n); SIZED(&own, is, n); SIZED(&own, part, n);
    subject_labs(px.p, n, threads, lab.p);
    for (size_t i = 0; i < n; i++) { on.p[i] = AT(mask, i).c[0] >= 128; not.p[i] = !on.p[i]; }
    subject_far(&own, on.p, w, h, threads, &out, &at);
    subject_far(&own, not.p, w, h, threads, &in, &at);
    for (size_t i = 0; i < n; i++) deep.p[i] = on.p[i] ? -leastf(in.p[i], 1e6f) + 0.5f : leastf(out.p[i], 1e6f) - 0.5f;
    const float side = mostf((float)(b[2] - b[0]), (float)(b[3] - b[1])) * k;
    share(n, 1024, threads, told_some, &(Told_){lab.p, &deep, w, h, side, says.p});
    for (size_t i = 0; i < n; i++) {
        lean.p[i] = deep.p[i] > 0.07f * side ? -20.f : deep.p[i] < -0.07f * side ? 20.f : 1.1f * says.p[i] - withinf(deep.p[i] / (0.05f * side), -1.f, 1.f) * 0.35f;
        const bool x = i % w + 1 < w, y = i / w + 1 < h;
        const float a = x ? unlike(lab.p[i], lab.p[i + 1]) : 0.f, d = y ? unlike(lab.p[i], lab.p[i + w]) : 0.f;
        part.p[i] = (V2){{x ? 0.15f + 2.f * expf(-a / 0.02f) : 0.f, y ? 0.15f + 2.f * expf(-d / 0.02f) : 0.f}};
    }
    subject_cheapest(&own, &lean, &part, w, h, threads, &is);
    // At the picture's own size: between the small pixels, and the edge itself is put right place by place later (differ_mend).
    CutOf o = {.w = p->w, .h = p->h, .how = c->how, .sure = c->sure};
    SIZED(m, o.mask, mine->n);
    for (size_t i = 0; i < o.mask.n; i++) {
        const float x = withinf(((float)(i % p->w) + 0.5f) * (float)w / (float)p->w - 0.5f, 0.f, (float)w - 1.001f), y = withinf(((float)(i / p->w) + 0.5f) * (float)h / (float)p->h - 0.5f, 0.f, (float)h - 1.001f);
        const size_t x0 = place((double)x), y0 = place((double)y), x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
        const float fx = x - (float)x0, fy = y - (float)y0;
        o.mask.p[i] = (AT(is, y0 * w + x0) * (1.f - fx) + AT(is, y0 * w + x1) * fx) * (1.f - fy) + (AT(is, y1 * w + x0) * (1.f - fx) + AT(is, y1 * w + x1) * fx) * fy > 0.5f;
    }
    memcpy(o.runs, c->runs, sizeof o.runs);
    memcpy(o.box, c->box, sizeof o.box);
    subject_boxed(&o);
    *c = o;
    mem_close(&own);
}
