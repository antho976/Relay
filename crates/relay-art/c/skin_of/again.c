// The same patch again and again: a picture that is laid many times over a surface and has something in it that catches the eye, or whose edges do not
// meet; and a patch that was put many times into a picture that is laid once.
#include "skin_of/in.h"

// ---- laid again and again
enum { LOW = 32, WAVES = 3, MID = 8 };
static void laid_often(Dyed *d) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    const Picture *p = a->maps[PROBE_COLOR];
    if (p->wide < 32 || p->high < 32) return;
    // How often it is there, across what hangs together in it, and how large it is.
    LIST(Box3, Reach);
    Reach box = {0};
    SIZED(m, box, a->charts ? a->charts : 1);
    FILL(box, ((Box3){v3(FLT_MAX, FLT_MAX, 0.f), v3(-FLT_MAX, -FLT_MAX, 0.f)}));
    double flat = 0.;
    for (size_t i = 0; i < a->n; i++) {
        Box3 *b = &AT(box, a->chart ? a->chart[i] : 0);
        for (int k = 0; k < 3; k++) for (int c = 0; c < 2; c++) { b->lo.c[c] = leastf(b->lo.c[c], a->uv[i][k].c[c]); b->hi.c[c] = mostf(b->hi.c[c], a->uv[i][k].c[c]); }
        const V2 *u = a->uv[i];
        flat += fabs((double)(u[1].c[0] - u[0].c[0]) * (double)(u[2].c[1] - u[0].c[1]) - (double)(u[1].c[1] - u[0].c[1]) * (double)(u[2].c[0] - u[0].c[0])) / 2.;
    }
    float times[2] = {0.f, 0.f};
    for (size_t i = 0; i < box.n; i++) for (int c = 0; c < 2; c++) times[c] = mostf(times[c], box.p[i].hi.c[c] - box.p[i].lo.c[c]);
    const double side = flat > 0. ? sqrt(a->area / flat) : 0.;
    // What of its light changes only once to three times across it: that is what one sees come again, and not its grain. In colours too.
    Reals low[3] = {{0}, {0}, {0}};
    for (int c = 0; c < 3; c++) { SIZED(m, low[c], LOW * LOW); FILL(low[c], 0.); }
    double all[3] = {0., 0., 0.};
    V3s lab = {0};
    SIZED(m, lab, p->wide * p->high);
    subject_labs(p->px, lab.n, d->threads, lab.p);
    // Eight by eight in each of its squares are enough for its mean.
    for (size_t y = 0; y < LOW * 8; y++) for (size_t x = 0; x < LOW * 8; x++) {
        const V3 c = lab.p[y * p->high / (LOW * 8) * p->wide + x * p->wide / (LOW * 8)];
        for (int k = 0; k < 3; k++) low[k].p[y / 8 * LOW + x / 8] += (double)c.c[k];
    }
    for (int k = 0; k < 3; k++) for (size_t i = 0; i < LOW * LOW; i++) { low[k].p[i] /= 64.; all[k] += low[k].p[i] / (LOW * LOW); }
    // Apart by how fine it is, and of the largest what lies along one side alone, and the two strongest waves: a stripe or a chequer is drawn, and so is what has more in it that is smaller.
    double power[2] = {0., 0.}, straight[2] = {0., 0.}, strong[2] = {0., 0.};
    double turn[LOW][2];
    for (int i = 0; i < LOW; i++) { const double t = 6.283185307179586 * (double)i / (double)LOW; turn[i][0] = cos(t); turn[i][1] = sin(t); }
    for (int v = -MID; v <= MID; v++) for (int u = 0; u <= MID; u++) {
        const int r = u * u + v * v;
        if ((!u && v <= 0) || r > MID * MID) continue;
        double here = 0.;
        for (int k = 0; k < 3; k++) {
            double re = 0., im = 0.;
            for (int y = 0; y < LOW; y++) for (int x = 0; x < LOW; x++) { const double *t = turn[(u * x + (v + LOW) * y) % LOW], z = low[k].p[y * LOW + x] - all[k]; re += z * t[0]; im += z * t[1]; }
            here += 2. * (re * re + im * im) / (double)(LOW * LOW) / (double)(LOW * LOW);
        }
        power[r > WAVES * WAVES] += here;
        if (r > WAVES * WAVES) continue;
        if (!u || !v) straight[!u] += here;
        if (here > strong[0]) { strong[1] = strong[0]; strong[0] = here; } else strong[1] = most(strong[1], here);
    }
    const double blotch = sqrt(power[0]);
    const bool drawn = power[1] > .6 * power[0] || most(straight[0], straight[1]) > .7 * power[0] || strong[0] + strong[1] > .85 * power[0];
    // Whether its left goes on in its right and its top in its bottom, beside how it goes on elsewhere: from one pixel to the next, and from a few before to
    // a few behind, so that a line drawn along its rim, as of a floor's joints, is none.
    #define PX(x, y) lab.p[((y) < p->high ? (y) : (y) - p->high) * p->wide + ((x) < p->wide ? (x) : (x) - p->wide)]
    const size_t wide_[2] = {p->wide, p->high};
    double torn[2];
    for (int k = 0; k < 2; k++) {
        const size_t n = wide_[k], other = wide_[1 - k];
        double is[2] = {0., 0.}, was[2] = {0., 0.};
        torn[k] = 0.;
        if (times[k] <= 1.05f) continue;
        // Beside the strongest line there is within it, or a floor's own joints and a chequer's sides would be told.
        for (size_t at = 0; at < n; at += at ? 1 : 12) {
            if (at + 12 > n) break;
            double one = 0., four = 0.;
            for (size_t t = 0; t < other; t += 1 + other / 128) {
                V3 before = v3(0.f, 0.f, 0.f), after = before;
                for (size_t i = 0; i < 4; i++) { before = add(before, k ? PX(t, at + n - 8 + i) : PX(at + n - 8 + i, t)); after = add(after, k ? PX(t, at + 4 + i) : PX(at + 4 + i, t)); }
                one += (double)len(sub(k ? PX(t, at) : PX(at, t), k ? PX(t, at + n - 1) : PX(at + n - 1, t)));
                four += (double)len(sub(before, after)) / 4.;
            }
            const double lines = (double)(1 + (other - 1) / (1 + other / 128));
            if (!at) { is[0] = one / lines; is[1] = four / lines; } else { was[0] = most(was[0], one / lines); was[1] = most(was[1], four / lines); }
        }
        torn[k] = is[0] > .03 && is[1] > .025 ? least(is[0] / most(was[0], .004), 1.4 * is[1] / most(was[1], .004)) : 0.;
    }
    #undef PX
    size_t grain = 0;
    for (size_t y = 1; y + 1 < p->high; y += 4) for (size_t x = 1; x + 1 < p->wide; x++) { const V3 *c = &lab.p[y * p->wide + x]; grain += fabsf(4.f * c->c[0] - c[-1].c[0] - c[1].c[0] - c[-(ptrdiff_t)p->wide].c[0] - c[p->wide].c[0]) > .008f; }
    const double grained = (double)grain / (double)(p->wide * ((p->high + 1) / 4));
    d->n->tile[0] = (double)mostf(times[0], times[1]);
    d->n->tile[1] = blotch;
    d->n->tile[2] = torn[0];
    d->n->tile[3] = torn[1];
    d->n->tile[4] = grained;
    const ProbeSpots none = {0};
    const Tri3s bare = {0};
    const bool lr = torn[0] > 1.5 && times[0] > 1.05f, tb = torn[1] > 1.5 && times[1] > 1.05f;
    if (lr || tb) dyed_tell(d, "tile_edge", SAY("%sits picture is laid again and again, and its %s not meet: a straight line every %s", a->of, lr && tb ? "edges do" : lr ? "left and right do" : "top and bottom do", probe_mm(m, side)), "make it go on over its edges: noise whose lattice wraps round, or both ends blended", none, NULL, bare);
    if (times[0] * times[1] >= 9.f && mostf(times[0], times[1]) >= 4.f && blotch > .03 && !drawn && grained > .4 && side > .02 * (double)a->s->big)
        dyed_tell(d, "repeats", SAY("%sits picture comes again every %s, %.0f by %.0f times, and has light and dark patches as large as a third of it (%.1f %% of the light): one sees the same patch in rows", a->of, probe_mm(m, side), (double)times[0], (double)times[1], blotch * 200.),
            "even its patches out, lay it larger, or lay a second, larger unevenness over all of the surface", none, NULL, bare);
}

// ---- put into one picture again and again: how like itself it is, moved. Of its finest grain only, held small, so that a drawn pattern says nothing
enum { MOST_WAVE = 1024 };
typedef struct { float re, im; } Wave;
LIST(Wave, Waves);
/// `turns`: half a circle in n / 2 steps.
static void wave(Wave *p, size_t n, size_t step, bool back, const Wave *turns) {
    for (size_t i = 1, j = 0; i < n; i++) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { const Wave t = p[i * step]; p[i * step] = p[j * step]; p[j * step] = t; } }
    for (size_t l = 2; l <= n; l <<= 1) {
        for (size_t k = 0; k < l / 2; k++) {
            const float c = turns[k * (n / l)].re, s = back ? turns[k * (n / l)].im : -turns[k * (n / l)].im;
            for (size_t i = k; i < n; i += l) {
                Wave *a = &p[i * step], *b = &p[(i + l / 2) * step];
                const Wave t = {b->re * c - b->im * s, b->re * s + b->im * c};
                *b = (Wave){a->re - t.re, a->im - t.im};
                *a = (Wave){a->re + t.re, a->im + t.im};
            }
        }
    }
}
typedef struct { Wave *p; size_t w, h; bool back, down; Waves turns[2]; } Turn;
static void spun(void *of, size_t from, size_t to) { const Turn *t = of; for (size_t i = from; i < to; i++) { if (t->down) wave(t->p + i, t->h, t->w, t->back, t->turns[1].p); else wave(t->p + i * t->w, t->w, 1, t->back, t->turns[0].p); } }
static void waves(Mem *m, Waves *l, size_t w, size_t h, bool back, unsigned threads) {
    Turn t = {.p = l->p, .w = w, .h = h, .back = back};
    for (int k = 0; k < 2; k++) {
        const size_t n = k ? h : w;
        SIZED(m, t.turns[k], n / 2);
        for (size_t i = 0; i < n / 2; i++) { const double a = 6.283185307179586 * (double)i / (double)n; t.turns[k].p[i] = (Wave){(float)cos(a), (float)sin(a)}; }
    }
    share(h, 16, threads, spun, &t);
    t.down = true;
    share(w, 16, threads, spun, &t);
}
static void copied(Dyed *d) {
    Mem *m = d->m;
    const DyedStuff *a = d->a;
    const Picture *p = a->maps[PROBE_COLOR];
    if (p->wide < 128 || p->high < 128 || !a->charts) return;
    const DyedGrid g = dyed_grid(d, p);
    const size_t w = g.w, h = g.h;
    size_t by = 1, W = 64, H = 64;
    while (w / by > MOST_WAVE / 2 || h / by > MOST_WAVE / 2) by++;
    while (W < 2 * (w / by)) W <<= 1;
    while (H < 2 * (h / by)) H <<= 1;
    const size_t sw = w / by, sh = h / by;
    if (sw < 64 || sh < 64) return;
    Floats l = {0}, soft = {0};
    Flags on = {0};
    SIZED(m, l, sw * sh);
    SIZED(m, soft, sw * sh);
    SIZED(m, on, sw * sh);
    for (size_t y = 0; y < sh; y++) for (size_t x = 0; x < sw; x++) {
        float sum = 0.f;
        bool all = true;
        // One pixel for `by` across: skipped and not averaged, for what matters is the finest of it.
        const size_t X = x * by, Y = y * by;
        all = g.own.p[Y * g.w + X] != PROBE_NONE;
        const Rgba c = dyed_px(p, &g, X, Y);
        sum = .2126f * (float)c.c[0] + .7152f * (float)c.c[1] + .0722f * (float)c.c[2];
        l.p[y * sw + x] = sum;
        on.p[y * sw + x] = all;
    }
    size_t grain = 0, used = 0;
    double power = 0.;
    for (size_t y = 0; y < sh; y++) for (size_t x = 0; x < sw; x++) {
        const size_t i = y * sw + x;
        soft.p[i] = 0.f;
        if (!on.p[i] || x < 2 || y < 2 || x + 2 >= sw || y + 2 >= sh) { on.p[i] = on.p[i] ? 2 : 0; continue; }
        float sum = 0.f;
        for (size_t v = y - 2; v <= y + 2; v++) for (size_t u = x - 2; u <= x + 2; u++) sum += l.p[v * sw + u];
        const float z = withinf(l.p[i] - sum / 25.f, -5.f, 5.f);
        soft.p[i] = z;
        used++;
        grain += fabsf(z) > .7f;
        power += (double)(z * z);
    }
    // Most of it must have a grain, or there is nothing to know it again by.
    if (used < 64 * 64 || grain * 5 < used * 2 || !(power > 0.)) return;
    Waves f = {0};
    SIZED(m, f, W * H);
    FILL(f, ((Wave){0.f, 0.f}));
    // The grain and where there is any, both at once: the one as the real numbers, the other as the imaginary.
    for (size_t y = 0; y < sh; y++) for (size_t x = 0; x < sw; x++) if (on.p[y * sw + x] == 1) f.p[y * W + x] = (Wave){soft.p[y * sw + x], 1.f};
    waves(m, &f, W, H, false, d->threads);
    Waves q = {0};
    SIZED(m, q, W * H);
    for (size_t y = 0; y < H; y++) for (size_t x = 0; x < W; x++) {
        const Wave s = f.p[y * W + x], t = f.p[((H - y) % H) * W + (W - x) % W];
        // Each by itself again: what of it is the grain's and what the mask's.
        const float ar = (s.re + t.re) / 2.f, ai = (s.im - t.im) / 2.f, br = (s.im + t.im) / 2.f, bi = (t.re - s.re) / 2.f;
        q.p[y * W + x] = (Wave){ar * ar + ai * ai, br * br + bi * bi};
    }
    waves(m, &q, W, H, true, d->threads);
    // Its own product with itself moved by so much, for each pixel that has both.
    const double whole_ = (double)used, each = power / whole_, many = (double)(W * H);
    double top = 0., spread = 0., lags = 0.;
    size_t mx = 0, my = 0, at_[2] = {0, 0};
    for (int turn = 0; turn < 2; turn++) for (size_t y = 0; y < H; y++) for (size_t x = 0; x < W; x++) {
        const size_t ax = x < W / 2 ? x : W - x, ay = y < H / 2 ? y : H - y;
        if (ax * ax + ay * ay < 20 * 20) continue;
        const double both = (double)q.p[y * W + x].im / many;
        if (both < .6 * whole_) continue;          // two and a half times at least
        const double is = (double)q.p[y * W + x].re / many / both / each;
        if (!turn) { top = most(top, is); spread += is * is; lags += 1.; }
        // Of all that are as good the nearest.
        else if (is > .95 * top && (!(mx | my) || ax * ax + ay * ay < mx * mx + my * my)) { mx = ax; my = ay; at_[0] = x; at_[1] = y; }
    }
    // A drawn pattern, a braid or a grille, is like itself nearly everywhere it is moved to; a patch of noise only just there.
    const double lone = lags > 0. ? top / most(sqrt(spread / lags), 1e-9) : 0.;
    d->n->again = top;
    d->n->lone = lone;
    // And there alone: the streaks of wood are like themselves all along, near that place as at it.
    double beside = 0.;
    for (int k = 0; k < 8; k++) {
        static const int BY[8][2] = {{5, 0}, {-5, 0}, {0, 5}, {0, -5}, {4, 4}, {-4, 4}, {4, -4}, {-4, -4}};
        const Wave *s_ = &q.p[(at_[1] + H + (size_t)(ptrdiff_t)BY[k][1]) % H * W + (at_[0] + W + (size_t)(ptrdiff_t)BY[k][0]) % W];
        const double both = (double)s_->im / many;
        if (both > .3 * whole_) beside = most(beside, (double)s_->re / many / both / each);
    }
    const double far_ = sqrt((double)(mx * mx + my * my)) * (double)by;
    // How large a pixel is there: of all its triangles.
    double wide_ = 0., n = 0.;
    ProbeSpots at = {0};
    Tri3s faces = {0};
    for (size_t i = 0; i < a->n; i++) {
        const Tri3 t = dyed_tri(d->f, a->tris[i]);
        const double x = dyed_area(&t);
        wide_ += x * dyed_metres(a, (uint32_t)i, g.w, g.h);
        n += x;
        PUSH(m, at, ((ProbeSpot){mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f), (float)x, 1, AT(d->f->part, a->tris[i]), NULL}));
        if (d->f->marked) PUSH(m, faces, t);
    }
    const double apart = n > 0. ? far_ * wide_ / n : 0.;
    d->n->again_px = far_;
    if (!(top > .3) || !(lone > 12.) || beside > .5 * top || !(n > .02 * a->s->area) || !(apart > .02 * (double)a->s->big)) return;
    const ProbeSpots seen = probe_grouped(m, &at, a->s->big * .08f);
    dyed_tell(d, "repeats", SAY("%sone patch of %.0f pixels was put into its picture again and again: its grain comes back every %s, %.0f %% the same. %s", a->of, far_, probe_mm(m, apart), top * 100., probe_where(m, d->f, &seen, 1, NULL)),
        "make the noise as large as the piece, not a tile of it", at, "m2", faces);
}
void dyed_again(Dyed *d) {
    // Strips of hair and leaves on cards show one drawing many times, and are meant to.
    if (d->a->mat->clear || d->a->mat->unlit || (d->a->mat->cut && d->a->mat->both)) return;
    if (d->a->tiles) laid_often(d); else copied(d);
}
