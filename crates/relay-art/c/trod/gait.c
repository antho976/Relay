// What went over it: the steps of something on two legs or four, and wheels along a line.
#include "trod/in.h"

typedef struct { V2 at; float turn; bool left, hind; uint32_t nth; } Step;       // `turn`: which way it faces, radians from x
LIST(Step, Steps);
/// A line through its points, bent as a walk bends: close enough together to be straight between two.
typedef struct { V2s p; Floats run; float whole; } Way_;
static Way_ way_of(Mem *m, const D2s *l) {
    Way_ w = {0}; const size_t n = l->n;
    for (size_t i = 0; i + 1 < n; i++) {
        const D2 a = l->p[i ? i - 1 : 0], b = l->p[i], c = l->p[i + 1], d = l->p[i + 2 < n ? i + 2 : n - 1]; const double len_ = hypot(c.c[0] - b.c[0], c.c[1] - b.c[1]); const size_t cuts = n == 2 ? 1 : within_n(place(len_ / 0.04) + 1, 1, 400);
        for (size_t k = 0; k < cuts; k++) {
            const double t = (double)k / (double)cuts; float o[2];
            for (int e = 0; e < 2; e++) o[e] = (float)(0.5 * (2. * b.c[e] + (c.c[e] - a.c[e]) * t + (2. * a.c[e] - 5. * b.c[e] + 4. * c.c[e] - d.c[e]) * t * t + (3. * b.c[e] - a.c[e] - 3. * c.c[e] + d.c[e]) * t * t * t));
            if (w.p.n && hypotf(o[0] - AT(w.p, w.p.n - 1).c[0], o[1] - AT(w.p, w.p.n - 1).c[1]) < 1e-4f) continue;
            PUSH(m, w.p, uv2(o[0], o[1]));
        }
    }
    PUSH(m, w.p, uv2((float)l->p[n - 1].c[0], (float)l->p[n - 1].c[1]));
    for (size_t i = 0; i < w.p.n; i++) { if (i) w.whole += hypotf(w.p.p[i].c[0] - w.p.p[i - 1].c[0], w.p.p[i].c[1] - w.p.p[i - 1].c[1]); PUSH(m, w.run, w.whole); }
    return w;
}
static V2 way_at(const Way_ *w, float s) {
    size_t lo = 0, hi = w->p.n - 1;
    s = withinf(s, 0.f, w->whole);
    while (hi - lo > 1) { const size_t mid = (lo + hi) / 2; if (AT(w->run, mid) <= s) lo = mid; else hi = mid; }
    const float d = AT(w->run, hi) - AT(w->run, lo), t = d > 0.f ? (s - AT(w->run, lo)) / d : 0.f; const V2 a = AT(w->p, lo), b = AT(w->p, hi);
    return uv2(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t);
}

// ---- one foot
typedef struct { float dz, pitch, slide; } Phase;                    // lower by, how much higher a metre ahead, moved ahead by
typedef struct { const Bed *b; Zone z; const Sole *s; V2 at; float cs, sn, z0, slope[2], side; const Phase *of; size_t n; Floats out; } Foot;
static void foot_job(void *of, size_t from, size_t to) {
    const Foot *q = of; const float back = -q->s->size * 0.5f, front = q->s->size * 0.5f;
    for (size_t i = from; i < to; i++) {
        const float x = trod_bed_x(q->b, q->z.x0 + i % q->z.nx) - q->at.c[0], y = trod_bed_y(q->b, q->z.y0 + i / q->z.nx) - q->at.c[1], v = x * q->cs + y * q->sn, u = (x * q->sn - y * q->cs) * q->side, plane = q->z0 + x * q->slope[0] + y * q->slope[1]; float o = BIG;
        for (size_t k = 0; k < q->n; k++) {
            const Phase *p = &q->of[k]; const float a = v - p->slide, s = trod_sole_at(q->s, u, a);
            if (s < BIG) o = leastf(o, plane + s - p->dz + (p->pitch > 0.f ? (a - back) * p->pitch : (front - a) * -p->pitch));
        }
        AT(q->out, i) = o;
    }
}
static void step_on(Bed *b, const RTread *t, int kind, const Step *f, uint32_t seed) {
    Mem own; const Beast *of = &trod_beasts[kind]; const float size = of->size * (float)t->size * (f->hind ? of->hind : 1.f), much = (float)t->size * (float)t->deep; float far;
    mem_open(&own);
    const Sole s = trod_sole_of(&own, kind, f->hind, size, seed);
    const float deep = b->s.deep[0] * of->load * much * (0.78f + 0.5f * luck(seed, f->nth, 5)), cs = cosf(f->turn), sn = sinf(f->turn);
    far = hypotf(s.reach[0] > 0.f ? s.reach[0] : size * 0.5f, s.reach[1] > 0.f ? s.reach[1] : size * 0.5f) + b->s.drag[0] * deep;
    // The rim, and what slumps, need room beside it.
    const float room = far + withinf(deep * 3.5f, 0.05f, 0.4f);
    Foot q = {.b = b, .s = &s, .at = f->at, .cs = cs, .sn = sn, .side = f->left ? -1.f : 1.f, .z = trod_bed_zone(b, uv2(f->at.c[0] - room, f->at.c[1] - room), uv2(f->at.c[0] + room, f->at.c[1] + room))};
    if (q.z.nx) {
        // It stands on the ground as that lies there: as high as its middle, leaning as it leans.
        double n = 0., sum = 0., over = 0., xx = 0., yy = 0., xz = 0., yz = 0.;
        for (size_t y = 0; y < q.z.ny; y++) for (size_t x = 0; x < q.z.nx; x++) {
            const float dx = trod_bed_x(b, q.z.x0 + x) - f->at.c[0], dy = trod_bed_y(b, q.z.y0 + y) - f->at.c[1];
            if (dx * dx + dy * dy > size * size * 0.25f) continue;
            const size_t i = (q.z.y0 + y) * b->nx + q.z.x0 + x; const double h = (double)AT(b->base, i);
            n += 1.; sum += h; over += (double)(AT(b->h, i) - AT(b->base, i)); xx += (double)(dx * dx); yy += (double)(dy * dy); xz += (double)dx * h; yz += (double)dy * h;
        }
        if (n > 8.) {
            const float lean = 0.06f * (luck(seed, f->nth, 6) - 0.5f), hard = withinf(deep / 0.02f, 0.f, 1.f);
            q.slope[0] = (float)(xz / xx) + lean * hard * sn; q.slope[1] = (float)(yz / yy) - lean * hard * cs;
            q.z0 = (float)(sum / n + 0.7 * over / n) - deep;
            // Heel, flat, off over the toes; then out again, wiping the wall before it.
            const float wipe = b->s.drag[0] * deep, twolegs = of->legs == 2 ? 1.f : 0.45f, k = 0.75f + 0.5f * luck(seed, f->nth, 7), j = 0.75f + 0.5f * luck(seed, f->nth, 8);
            const Phase P_[5] = {{0.f, 0.f, 0.f}, {deep * 0.22f * twolegs * k, 0.13f, 0.f}, {deep * 0.30f * twolegs * j, -0.17f, 0.f}, {-deep * 0.45f, -0.10f, wipe * 0.6f}, {-deep * 0.75f, 0.10f, -wipe * 0.55f}};
            q.of = P_;
            q.n = wipe > 0.001f ? 5 : 3;
            SIZED(&own, q.out, q.z.nx * q.z.ny);
            share(q.out.n, 1024, b->threads, foot_job, &q);
            const float push = 0.45f + 0.3f * luck(seed, f->nth, 9);
            trod_bed_press(b, q.z, q.out, &(Pressed){.push = uv2(-cs * push, -sn * push)});
        }
    }
    mem_close(&own);
}
static void steps_along(Mem *m, Steps *out, const RTread *t, const Beast *of, const Way_ *w, uint32_t seed) {
    const float size = (float)t->size, step = t->stride > 0. ? (float)t->stride : of->step * size, wide = t->wide > 0. ? (float)t->wide : of->wide * size, turned = (float)(radians(t->out.is ? t->out.v : (double)of->out));
    const size_t n = within_n(place((double)(w->whole / step)) + 1, 1, 4000); const float first = (w->whole - (float)(n - 1) * step) * 0.5f;
    for (size_t i = 0; i < n; i++) {
        const uint32_t k = (uint32_t)i; const bool left = (k + (seed & 1)) % 2;
        for (int hind = 0; hind < (of->legs == 4 ? 2 : 1); hind++) {
            const uint32_t nth = 2 * k + (uint32_t)hind;
            float s = first + (float)i * step + step * 0.13f * (luck(seed, nth, 1) - 0.5f), aside = (wide * 0.5f) * (0.8f + 0.4f * luck(seed, nth, 2));
            // The hind foot comes down where the fore one was, a little ahead or behind, a little to its outside.
            if (hind) { const float own = of->size * size; s += own * (1.7f * luck(seed, nth, 4) - 0.35f); aside += own * 0.25f * (luck(seed, nth, 10) - 0.3f); }
            const V2 at = way_at(w, s), a = way_at(w, s - 0.12f), b = way_at(w, s + 0.12f); const float d = atan2f(b.c[1] - a.c[1], b.c[0] - a.c[0]), go = left ? 1.f : -1.f;
            PUSH(m, *out, (Step){uv2(at.c[0] - sinf(d) * aside * go, at.c[1] + cosf(d) * aside * go), d + go * (turned + (float)radians(7.) * (luck(seed, nth, 3) - 0.5f)), left, hind == 1, nth});
        }
    }
}

// ---- wheels
typedef struct { const Bed *b; Floats far, across, along; } Track;
static void wheel_on(Bed *b, const RTread *t, int kind, const Way_ *w, float aside, uint32_t seed) {
    const Wheel *of = &trod_rollers[kind]; const float half = of->wide * (float)t->size * 0.5f, deep = b->s.deep[0] * of->load * (float)t->deep * sqrtf((float)t->size), room = half + withinf(deep * 3.5f, 0.06f, 0.45f); V2 lo = uv2(BIG, BIG), hi = uv2(-BIG, -BIG); Mem own; V2s p = {0}; Floats run = {0};
    mem_open(&own);
    for (size_t i = 0; i < w->p.n; i++) {
        const float s = AT(w->run, i); const V2 at = AT(w->p, i), a = way_at(w, s - 0.06f), c = way_at(w, s + 0.06f); const float l = mostf(hypotf(c.c[0] - a.c[0], c.c[1] - a.c[1]), 1e-6f); const V2 o = uv2(at.c[0] - (c.c[1] - a.c[1]) / l * aside, at.c[1] + (c.c[0] - a.c[0]) / l * aside);
        PUSH(&own, run, p.n ? AT(run, run.n - 1) + hypotf(o.c[0] - AT(p, p.n - 1).c[0], o.c[1] - AT(p, p.n - 1).c[1]) : 0.f);
        PUSH(&own, p, o);
        for (int k = 0; k < 2; k++) { lo.c[k] = leastf(lo.c[k], o.c[k] - room); hi.c[k] = mostf(hi.c[k], o.c[k] + room); }
    }
    const Zone z = trod_bed_zone(b, lo, hi);
    if (z.nx) {
        const size_t n = z.nx * z.ny; Floats far = {0}, sole = {0};
        SIZED(&own, far, n); FILL(far, BIG); SIZED(&own, sole, n); FILL(sole, BIG);
        for (size_t i = 0; i + 1 < p.n; i++) {
            const V2 a = AT(p, i), e = AT(p, i + 1); const float ex = e.c[0] - a.c[0], ey = e.c[1] - a.c[1], l = ex * ex + ey * ey, side = sqrtf(l);
            const Zone q = trod_bed_zone(b, uv2(leastf(a.c[0], e.c[0]) - half * 1.6f, leastf(a.c[1], e.c[1]) - half * 1.6f), uv2(mostf(a.c[0], e.c[0]) + half * 1.6f, mostf(a.c[1], e.c[1]) + half * 1.6f));
            if (!(l > 0.f) || !q.nx) continue;
            for (size_t y = q.y0; y < q.y0 + q.ny; y++) for (size_t x = q.x0; x < q.x0 + q.nx; x++) {
                const float px = trod_bed_x(b, x) - a.c[0], py = trod_bed_y(b, y) - a.c[1], t_ = (px * ex + py * ey) / l;
                // Beyond an end of the line it goes on no farther.
                if ((i == 0 && t_ < 0.f) || (i + 2 == p.n && t_ > 1.f)) continue;
                const float u = withinf(t_, 0.f, 1.f), d = hypotf(px - ex * u, py - ey * u);
                if (d > half * 1.6f || x < z.x0 || y < z.y0 || x >= z.x0 + z.nx || y >= z.y0 + z.ny) continue;
                const size_t at = (y - z.y0) * z.nx + x - z.x0;
                if (d >= AT(far, at)) continue;
                far.p[at] = d;
                const float s = AT(run, i) + side * u, wob = 0.16f * half * noise_smooth(v3(s * 5.f, aside, 4.5f), seed + 9, (Wrap){0}), across = (px * ey - py * ex > 0.f ? d : -d) * 1.05f + wob, k = 0.8f * noise_smooth(v3(s * 6.f, aside, 6.5f), seed + 10, (Wrap){0}) + noise_smooth(v3(s * 1.7f, aside, 0.5f), seed + 7, (Wrap){0}), lean = 0.10f * noise_smooth(v3(s * 0.9f, aside, 2.5f), seed + 8, (Wrap){0});
                // It goes down less and more, and does not follow what is small.
                sole.p[at] = trod_tread_at(kind, half, across, s) - deep * (1.f + 0.45f * k) + across * lean + AT(b->base, y * b->nx + x) * 1.f;
            }
        }
        trod_bed_press(b, z, sole, &(Pressed){0});
    }
    mem_close(&own);
}

/// What cannot be walked or driven, whoever wrote the numbers.
static Why cannot(const RTread *t) {
    double far = 0.;
    if (!in_range(t->size, 0.1, 10.) || !in_range(t->deep, 0.05, 6.) || (t->stride != 0. && !in_range(t->stride, 0.02, 10.)) || !in_range(t->wide, 0., 20.) || (t->out.is && !in_range(t->out.v, -90., 90.))) return "what goes over soft ground is 0.1 to 10 times its size, 0.05 to 6 times as deep, its stride 10 m and its width 20 m at most";
    for (size_t i = 0; i < t->line.n; i++) {
        const D2 a = t->line.p[i], b = t->line.p[i ? i - 1 : 0];
        if (!in_range(a.c[0], -1000., 1000.) || !in_range(a.c[1], -1000., 1000.)) return "what goes over soft ground stays within 1000 m of its middle";
        far += hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]);
    }
    for (size_t i = 0; i < t->feet.n; i++) { const D3 a = t->feet.p[i]; if (!in_range(a.c[0], -1000., 1000.) || !in_range(a.c[1], -1000., 1000.) || !in_range(a.c[2], -36000., 36000.)) return "a step on soft ground is within 1000 m of its middle"; }
    return far > 4000. ? "what goes over soft ground goes 4000 m at most" : NULL;
}
Why trod_gait_over(Bed *b, const RTread *t, uint32_t seed) {
    int foot = -1, wheel = -1; Mem own;
    for (int i = 0; i < TROD_FEET; i++) if (IS(t->kind, trod_feet[i])) foot = i;
    for (int i = 0; i < TROD_WHEELS; i++) if (IS(t->kind, trod_wheels[i])) wheel = i;
    if (foot < 0 && wheel < 0) return "nothing of that name goes over soft ground";
    if (t->line.n < 2 && (wheel >= 0 || !t->feet.n)) return "what goes over soft ground needs a line of two points at least";
    const Why why = cannot(t);
    if (why) return why;
    mem_open(&own);
    if (wheel >= 0) {
        const Way_ w = way_of(&own, &t->line); const float apart = t->wide > 0. ? (float)t->wide : trod_rollers[wheel].apart * (float)t->size;
        if (apart > 0.f) { wheel_on(b, t, wheel, &w, apart * 0.5f, seed); wheel_on(b, t, wheel, &w, -apart * 0.5f, seed); } else wheel_on(b, t, wheel, &w, 0.f, seed);
    } else {
        Steps all = {0};
        if (t->line.n >= 2) { const Way_ w = way_of(&own, &t->line); steps_along(&own, &all, t, &trod_beasts[foot], &w, seed); }
        // Told one by one they are a left and a right in turn.
        for (size_t i = 0; i < t->feet.n; i++) { const D3 f = t->feet.p[i]; PUSH(&own, all, (Step){uv2((float)f.c[0], (float)f.c[1]), (float)radians(f.c[2]), i % 2 == 0, trod_beasts[foot].legs == 4 && i % 4 >= 2, (uint32_t)i}); }
        for (size_t i = 0; i < all.n; i++) step_on(b, t, foot, &all.p[i], seed);
    }
    mem_close(&own);
    return NULL;
}
