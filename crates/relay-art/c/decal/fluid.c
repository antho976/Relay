// What was spilled, thrown or ran: blood, oil, paint, slime, mud; water that stands; what water left under a gutter.
#include "decal/in.h"

/// Of each: thin, thick, both when old, how it shines fresh and old, how thick it lies in metres, how much shows through where it is thin.
typedef struct { const char *kind, *thin, *thick, *old_thin, *old_thick; float rough, old, high, clear; } Fluid;
static const Fluid FLUIDS[] = {
    {"blood", "#7a0906", "#3d0403", "#4a1a10", "#1d0b07", .27f, .62f, .0012f, .22f},
    {"oil", "#2a2014", "#090807", "#2c2821", "#141210", .07f, .55f, .0006f, .45f},
    {"paint", "#b8b2a4", "#d8d2c4", "#a39d90", "#c4beb1", .22f, .58f, .0014f, .08f},
    {"slime", "#66771f", "#364a12", "#5d6430", "#38421a", .06f, .45f, .0035f, .45f},
    {"mud", "#6a5138", "#3a2a1b", "#84694c", "#5d4830", .38f, .93f, .0040f, .10f},
};
static const Fluid *fluid_of(const char *kind) { for (size_t i = 0; i < sizeof FLUIDS / sizeof *FLUIDS; i++) if (!strcmp(FLUIDS[i].kind, kind)) return &FLUIDS[i]; return FLUIDS; }

/// Lays a fluid where `off` is below 0: thick in the middle, drawn up at its rim, darker as it is deeper, and dried from its edge.
void decal_lay(Canvas *c, const char *kind, Field2 *cover, const Field2 *thin) {
    const Fluid *f = fluid_of(kind);
    const Field2 off = decal_edge(c, cover);
    const float age = (float)c->ask->age, w = c->wide;
    V3 a = lerp(decal_hex(f->thin), decal_hex(f->old_thin), age), b = lerp(decal_hex(f->thick), decal_hex(f->old_thick), age);
    if (c->ask->colored) {
        const V3 own = dye(c, "#000000");
        const bool dark = strcmp(f->kind, "paint") != 0;
        a = mul(own, dark ? 1.25f : .92f); b = mul(own, dark ? .42f : 1.f);
        a = lerp(a, mul(a, .7f), age); b = lerp(b, mul(b, .7f), age);
    }
    const float wet = wet_of(c, 1.f - age), rough = mixf(f->old, f->rough, withinf(wet, 0.f, 1.f)), full = mostf(w * .022f, c->px * 5.f);
    const bool cakes = !strcmp(f->kind, "mud");
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float there = cover->p[k], x = at_x(c, i), y = at_y(c, j);
        if (there <= 0.f) continue;
        const float in = mostf(-off.p[k], 0.f), cloud = flat_noise(x / (w * .19f) + 3.f, y / (w * .19f), c->seed + 11u) * .65f + flat_noise(x / (w * .07f), y / (w * .07f) + 7.f, c->seed + 13u) * .35f, fine = decal_fbm(x, y, w * .02f, 3, c->seed + 12u);
        float t = rise(0.f, full, in) * (.72f + .42f * cloud);
        if (thin) t *= 1.f - thin->p[k];
        // What dries draws to its rim and leaves it darkest there.
        const float rim = expf(-in / (full * .16f)) * (.30f + age * .65f);
        V3 col = lerp(a, b, withinf(t * 1.15f + rim, 0.f, 1.f));
        col = mul(col, .86f + .28f * fine);
        float r = rough + (cloud - .5f) * .10f + (fine - .5f) * .08f + age * .1f * (1.f - t), z = f->high * (.25f + .75f * t);
        // Its edge is as solid as its middle: only a film is seen through.
        float solid = 1.f - f->clear * (thin ? thin->p[k] : 0.f) - f->clear * .3f * (1.f - withinf(t * 6.f, 0.f, 1.f));
        if (age > .55f && f->high > .001f) {
            // Thick and long dry, it cracks into flakes that curl.
            const Cells2 q = decal_cells(x + (cloud - .5f) * w * .02f, y + (fine - .5f) * w * .02f, w * .022f, c->seed + 5u);
            const float gap = (1.f - rise(.02f, .10f, q.next - q.near)) * rise(.55f, .9f, age) * rise(.45f, .8f, t);
            z = z * (1.f - gap) + f->high * .35f * q.near * rise(.55f, .9f, age) * t;
            solid *= 1.f - .75f * gap;
            col = mul(col, 1.f - .3f * gap);
        }
        if (cakes) {
            const Cells2 q = decal_cells(x, y, w * .017f, c->seed + 8u);
            const float lump = rise(.55f, .1f, q.near) * q.own;
            z = f->high * t * (.5f + .8f * cloud + .5f * lump);
            col = mul(col, .8f + .45f * lump * fine + .15f * cloud);
            r = mixf(.95f, r, wet) + (fine - .5f) * .15f;
        }
        put_on(c, k, there * solid, col, withinf(r, .04f, 1.f));
        c->high.p[k] = z * rise(0.f, c->px * 3.f, in + c->px * .5f);
    }
}

/// Drops that flew out along a way: long where they are fast, in a line, less and less.
static void thrown(Canvas *c, Luck *l, Strokes *s, float x, float y, float way, float from, float to, float r) {
    const float dx = cosf(way), dy = sinf(way);
    float at = from;
    while (at < to) {
        const float size = r * (.35f + .65f * luck(l)) * (1.f - .6f * (at - from) / mostf(to - from, 1e-6f)), side = luck_to(l, -1.f, 1.f) * r * .8f, tail = size * luck_to(l, .3f, 3.2f);
        const float px = x + dx * at - dy * side, py = y + dy * at + dx * side;
        // The round end is ahead, its tail points back to where it came from.
        PUSH(c->m, *s, ((Stroke){px - dx * tail, py - dy * tail, px, py, size * .25f, size}));
        at += size * luck_to(l, 2.5f, 9.f) + tail;
    }
}
static void mist(Canvas *c, Luck *l, Strokes *s, float x, float y, float far, float r, int n) {
    for (int i = 0; i < n; i++) { const float a = luck_to(l, 0.f, TAU), d = far * sqrtf(luck_few(l)) * (.35f + .65f * luck(l)); PUSH(c->m, *s, dab(x + cosf(a) * d, y + sinf(a) * d, r * (.12f + .88f * luck_few(l)))); }
}
static void drops_of(Canvas *c, Luck *l, float x, float y, float size, Strokes *body, Strokes *loose) {
    const int lobes = 9 + (int)(luck(l) * 6.f), rays = 20 + (int)(luck(l) * 18.f);
    const float squash = luck_to(l, .6f, 1.f), tilt = luck_to(l, 0.f, TAU);
    PUSH(c->m, *body, dab(x, y, size * .28f));
    for (int i = 0; i < lobes; i++) { const float a = TAU * ((float)i + luck(l)) / (float)lobes, d = size * luck_to(l, .16f, .50f) * (1.f - (1.f - squash) * fabsf(sinf(a - tilt))); PUSH(c->m, *body, dab(x + cosf(a) * d, y + sinf(a) * d, size * luck_to(l, .05f, .20f))); }
    const float lean = luck_to(l, 0.f, TAU), much = luck_to(l, 0.f, .55f);
    for (int i = 0; i < rays; i++) {
        const float a = TAU * ((float)i + luck_to(l, -.45f, .45f)) / (float)rays, more = 1.f + much * cosf(a - lean), long_ = size * (.36f + 1.05f * luck_few(l)) * more, wide_ = size * (.014f + .055f * luck_few(l));
        const float ex = x + cosf(a) * long_, ey = y + sinf(a) * long_, knee = .45f + .2f * luck(l);
        PUSH(c->m, *body, ((Stroke){x + cosf(a) * size * .2f, y + sinf(a) * size * .2f, x + cosf(a) * long_ * knee, y + sinf(a) * long_ * knee, wide_ * 2.2f, wide_ * .6f}));
        PUSH(c->m, *body, ((Stroke){x + cosf(a) * long_ * knee, y + sinf(a) * long_ * knee, ex, ey, wide_ * .6f, wide_ * .28f}));
        if (luck(l) < .75f) PUSH(c->m, *body, dab(ex, ey, wide_ * luck_to(l, .7f, 1.25f)));
        if (luck(l) < .8f) thrown(c, l, loose, x, y, a + luck_to(l, -.03f, .03f), long_ + size * .05f, long_ + size * (.2f + .75f * luck(l)) * more, wide_ * luck_to(l, .5f, 1.5f));
    }
    for (int i = 0; i < 26; i++) { const float a = luck_to(l, 0.f, TAU), d = size * luck_to(l, .55f, 1.25f), q = size * (.006f + .045f * luck_few(l)), tail = q * luck_to(l, 0.f, 1.6f); PUSH(c->m, *loose, ((Stroke){x + cosf(a) * (d - tail), y + sinf(a) * (d - tail), x + cosf(a) * d, y + sinf(a) * d, q * .55f, q})); }
}
/// One that runs down from (x, y): it wavers, thins, stops and swells at its end.
void decal_run(Canvas *c, Luck *l, float x, float y, float long_, float wide_, Strokes *s, Strokes *ends) {
    const int n = 26;
    float px = x, py = y, r = wide_ * .62f;
    const float drift = luck_to(l, -.03f, .03f) * long_, own = luck_to(l, 0.f, 90.f);
    for (int i = 1; i <= n; i++) {
        const float t = (float)i / (float)n, nx = x + drift * t + (flat_noise(own, long_ * t * 5.5f / c->wide, l->seed) - .5f) * wide_ * 1.5f * rise(0.f, .25f, t), ny = y - long_ * t, nr = wide_ * (.22f + .20f * (1.f - t) * (1.f - t) + .14f * flat_noise(own + 9.f, long_ * t * 9.f / c->wide, l->seed));
        PUSH(c->m, *s, ((Stroke){px, py, nx, ny, r, nr}));
        px = nx; py = ny; r = nr;
    }
    PUSH(c->m, *ends, ((Stroke){px, py + wide_ * 1.6f, px, py - wide_ * .1f, wide_ * .28f, wide_ * luck_to(l, .50f, .68f)}));
}
Field2 decal_ragged(const Canvas *c, const Field2 *off, float rough, float grain) {
    Field2 o = decal_none(c, 0.f);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        if (off->p[k] > rough * 2.f + c->px) continue;
        const float x = at_x(c, i), y = at_y(c, j);
        o.p[k] = covers(c, off->p[k] + (decal_fbm(x, y, grain, 3, c->seed + 21u) - .5f) * rough);
    }
    return o;
}
static void over(Field2 *a, const Field2 *b) { for (size_t i = 0; i < a->n; i++) a->p[i] = mostf(a->p[i], b->p[i]); }

static void a_hand(Canvas *c, Luck *l, Strokes *s, float x, float y, float size, float turn_, bool left) {
    // A hand's height is 1 here: the ball of the thumb, the heel and the edge of the palm, then each finger by its pads, which do not touch.
    static const float PALM[][5] = {{-.13f, -.26f, -.10f, -.10f, .085f}, {.12f, -.27f, .14f, -.05f, .075f}, {-.10f, .02f, .13f, .04f, .062f}, {-.05f, -.08f, .08f, -.04f, .075f}, {-.05f, -.27f, .06f, -.28f, .045f}};
    static const float FINGER[5][5] = {{-.21f, -.10f, .62f, .30f, .046f}, {-.115f, .10f, .13f, .37f, .040f}, {-.015f, .115f, .02f, .42f, .041f}, {.08f, .10f, -.07f, .385f, .039f}, {.165f, .06f, -.22f, .29f, .034f}};
    const float cs = cosf(turn_), sn = sinf(turn_), m_ = left ? 1.f : -1.f;
#define HAND_AT(u, v, X, Y) const float X = x + ((u) * m_ * cs - (v) * sn) * size, Y = y + ((u) * m_ * sn + (v) * cs) * size
    for (size_t i = 0; i < sizeof PALM / sizeof *PALM; i++) { const float *p = PALM[i]; HAND_AT(p[0], p[1], ax, ay); HAND_AT(p[2], p[3], bx, by); PUSH(c->m, *s, ((Stroke){ax, ay, bx, by, p[4] * size, p[4] * size * .92f})); }
    for (int f = 0; f < 5; f++) {
        const float *p = FINGER[f], bend_ = p[2] + luck_to(l, -.07f, .07f), dx = -sinf(bend_), dy = cosf(bend_);
        static const float PADS[3][2] = {{.05f, .30f}, {.42f, .62f}, {.76f, .93f}};
        for (int k = f ? 0 : 1; k < 3; k++) {
            if (k < 2 && luck(l) < .12f) continue;
            const float a = PADS[k][0] * p[3], b = PADS[k][1] * p[3];
            HAND_AT(p[0] + dx * a, p[1] + dy * a, ax, ay); HAND_AT(p[0] + dx * b, p[1] + dy * b, bx, by);
            PUSH(c->m, *s, ((Stroke){ax, ay, bx, by, p[4] * size * (k == 2 ? 1.f : .9f), p[4] * size * (k == 2 ? .92f : .86f)}));
        }
    }
#undef HAND_AT
}
void decal_fluid(Canvas *c) {
    const float w = c->wide, tall = c->tall;
    Luck l = {c->seed, 0};
    Strokes body = {0}, loose = {0}, small = {0};
    if (like(c, "drip")) {
        // A splash above, and what ran out of it.
        const int n = 5 + (int)(luck(&l) * 5.f);
        const float top = tall * .36f;
        for (int i = 0; i < 16; i++) { const float x = luck_to(&l, -.34f, .34f) * w, q = w * (.018f + .07f * luck_few(&l) + .05f * luck(&l) * (1.f - fabsf(x) / (w * .34f))); PUSH(c->m, body, ((Stroke){x, top + luck_to(&l, -.03f, .05f) * tall, x + luck_to(&l, -.06f, .06f) * w, top + luck_to(&l, -.05f, .03f) * tall, q, q * luck_to(&l, .5f, 1.f)})); }
        mist(c, &l, &loose, 0.f, top, w * .42f, w * .016f, 90);
        for (int i = 0; i < n; i++) { const float x = w * (-.32f + .64f * ((float)i + luck_to(&l, .15f, .85f)) / (float)n); decal_run(c, &l, x, top - tall * .02f, tall * luck_to(&l, .18f, .76f), w * (.020f + .034f * luck_few(&l)), &small, &loose); }
    } else if (like(c, "pool")) {
        for (int i = 0; i < 22; i++) { const float a = luck_to(&l, 0.f, TAU), d = w * .30f * sqrtf(luck(&l)); PUSH(c->m, body, dab(cosf(a) * d * 1.1f, sinf(a) * d * .85f, w * luck_to(&l, .04f, .15f) * (1.25f - d / (w * .40f)))); }
        for (int i = 0; i < 7; i++) { const float a = luck_to(&l, 0.f, TAU), d = w * luck_to(&l, .34f, .46f); PUSH(c->m, loose, dab(cosf(a) * d, sinf(a) * d, w * luck_to(&l, .004f, .018f))); }
    } else if (like(c, "spray")) {
        // Flung off in an arc, as from a blade.
        const int arcs = 2 + (int)(luck(&l) * 2.f);
        for (int k = 0; k < arcs; k++) {
            const float x0 = -w * .45f, y0 = luck_to(&l, -.36f, -.05f) * tall, rise_ = luck_to(&l, .1f, .62f) * tall, bow = luck_to(&l, -.16f, .14f) * tall;
            const int n = 60 + (int)(luck(&l) * 50.f);
            for (int i = 0; i < n; i++) {
                const float t = ((float)i + luck(&l)) / (float)n, x = x0 + w * .92f * t, y = y0 + rise_ * t + bow * 4.f * t * (1.f - t) + luck_to(&l, -1.f, 1.f) * w * (.006f + .045f * t * luck(&l)), way = atan2f(rise_ + bow * 4.f * (1.f - 2.f * t), w * .92f);
                const float r = w * (.0022f + .013f * luck_few(&l)) * (1.2f - .5f * t), tail = r * luck_to(&l, .2f, 4.5f);
                PUSH(c->m, loose, ((Stroke){x - cosf(way) * tail, y - sinf(way) * tail, x, y, r * (tail > r * 2.f ? .12f : .7f), r}));
            }
        }
        for (int i = 0; i < 60; i++) PUSH(c->m, loose, dab(luck_to(&l, -.46f, .46f) * w, luck_to(&l, -.42f, .42f) * tall, w * (.001f + .004f * luck_few(&l))));
    } else if (like(c, "hand")) {
        a_hand(c, &l, &small, luck_to(&l, -.03f, .03f) * w, tall * .06f, mostf(w, tall) * .74f, luck_to(&l, -.35f, .35f), c->nth % 2 == 0);
    } else if (!like(c, "smear")) {
        const float size = w * luck_to(&l, .34f, .45f);
        drops_of(c, &l, luck_to(&l, -.05f, .05f) * w, luck_to(&l, -.05f, .05f) * w, size, &body, &loose);
        mist(c, &l, &loose, 0.f, 0.f, w * .47f, w * .011f, 170);
    }
    Field2 thin = {0}, cover;
    if (like(c, "smear")) {
        // Dragged from left to right: thick where it began, in streaks where it ran dry.
        cover = decal_none(c, 0.f);
        thin = decal_none(c, 0.f);
        const float bow = luck_to(&l, -.18f, .18f) * w;
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            const float x = at_x(c, i), t = (x / w + .47f) / .94f, y = at_y(c, j) - bow * (t * t - .33f), half = tall * (.30f + .06f * sinf(t * 7.f + (float)c->nth));
            if (t < 0.f || t > 1.f) continue;
            const float streak = decal_fbm(x * .035f, y, tall * .035f, 4, c->seed + 3u), broad = decal_fbm(x * .06f, y, tall * .22f, 3, c->seed + 4u), body_ = 1.f - fabsf(y) / half;
            const float dry = t * 1.15f + (1.f - rise(0.f, .5f, body_)) * .45f, there = rise(dry - .09f, dry + .03f, streak * .55f + broad * .62f + (1.f - t) * .35f) * rise(0.f, .02f, t - .10f * streak - .06f * broad) * rise(-.02f, .06f, body_ + (streak - .5f) * .3f);
            cover.p[k] = there;
            thin.p[k] = withinf(t * .8f + (1.f - streak) * .7f - .1f, 0.f, .85f);
        }
        for (int i = 0; i < 14; i++) { const float x = -w * luck_to(&l, .34f, .42f), y = luck_to(&l, -.24f, .24f) * tall - bow * .1f, q = tall * luck_to(&l, .03f, .10f); PUSH(c->m, body, ((Stroke){x, y, x + w * .30f * luck_few(&l), y, q, q * .3f})); }
        const Field2 off = decal_blend(c, &body, w * .02f), blob = decal_ragged(c, &off, w * .02f, w * .05f);
        for (size_t i = 0; i < cover.n; i++) { cover.p[i] = mostf(cover.p[i], blob.p[i]); thin.p[i] *= 1.f - blob.p[i]; }
    } else {
        const bool pool = like(c, "pool");
        Field2 off = decal_blend(c, &body, w * (pool ? .05f : .012f));
        cover = decal_ragged(c, &off, w * .02f, w * .05f);
        if (pool) for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            // It crept along the hollows of the floor.
            const size_t k = j * c->w + i;
            const float x = at_x(c, i), y = at_y(c, j), land = decal_fbm(x, y, w * .30f, 5, c->seed + 23u) - .5f;
            cover.p[k] = covers(c, off.p[k] + land * w * .26f + (decal_fbm(x, y, w * .05f, 3, c->seed + 24u) - .5f) * w * .012f);
        }
        off = decal_near(c, &loose, w * .05f, NULL);
        const Field2 more = decal_ragged(c, &off, w * .003f, w * .01f);
        over(&cover, &more);
        if (small.n) {
            off = decal_blend(c, &small, w * (like(c, "hand") ? .018f : .006f));
            Field2 third = decal_ragged(c, &off, w * (like(c, "hand") ? .02f : .006f), w * .03f);
            if (like(c, "hand")) {
                // Skin leaves its lines, and nothing where it did not touch.
                thin = decal_none(c, 0.f);
                for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
                    const size_t k = j * c->w + i;
                    if (third.p[k] <= 0.f) continue;
                    const float x = at_x(c, i), y = at_y(c, j), bald = decal_fbm(x, y, w * .11f, 5, c->seed + 31u), lines = .5f + .5f * sinf((x * .4f + y + .012f * w * decal_fbm(x, y, w * .08f, 2, c->seed + 32u) * 9.f) * TAU / (w * .011f)), in = rise(0.f, w * .02f, -off.p[k]);
                    third.p[k] *= rise(.20f, .36f, bald + .22f * (1.f - in)) * (.80f + .20f * rise(.15f, .6f, lines * .6f + bald * .6f));
                    thin.p[k] = withinf(.15f + .45f * in * lines + .7f * (.55f - bald), 0.f, .9f);
                }
                Strokes runs = {0}, ends = {0};
                for (int i = 0; i < 3; i++) if (luck(&l) < .6f) decal_run(c, &l, luck_to(&l, -.14f, .16f) * w, luck_to(&l, -.24f, -.12f) * tall, tall * luck_to(&l, .08f, .2f), w * .028f, &runs, &ends);
                for (size_t i = 0; i < ends.n; i++) PUSH(c->m, runs, ends.p[i]);
                off = decal_blend(c, &runs, w * .006f);
                const Field2 ran = decal_ragged(c, &off, w * .004f, w * .02f);
                if (runs.n) { over(&third, &ran); for (size_t i = 0; i < thin.n; i++) thin.p[i] *= 1.f - ran.p[i]; }
            }
            over(&cover, &third);
        }
    }
    decal_lay(c, c->ask->kind->name, &cover, thin.n ? &thin : NULL);
}

/// Water that stands in a hollow: level, dark under its shine, damp ground round it.
void decal_puddle(Canvas *c) {
    const float w = c->wide, tall = c->tall;
    const V3 deep = dye(c, "#1d1a16"), damp = mul(dye(c, "#1d1a16"), .8f);
    Field2 cover = decal_none(c, 0.f), level = decal_none(c, 0.f);
    const float cut = like(c, "many") ? .60f : .47f, size = like(c, "many") ? .28f : .62f;
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), r = hypotf(x / w, y / tall) * 2.f + (decal_fbm(x, y, w * .30f, 4, c->seed + 9u) - .5f) * .7f, land = decal_fbm(x, y, w * size, 6, c->seed + 1u);
        // What is higher than the water is dry; toward the rim all of it is.
        level.p[k] = land + (like(c, "many") ? .22f : .34f) * (1.f - r) - .45f * rise(.50f, 1.05f, r) - .8f * rise(.80f, .97f, hypotf(x / w, y / tall) * 2.f);
        cover.p[k] = withinf((level.p[k] - cut) / .012f, 0.f, 1.f);
    }
    const Field2 off = decal_edge(c, &cover);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), in = -off.p[k], fine = decal_fbm(x, y, w * .03f, 4, c->seed + 2u), r = hypotf(x / w, y / tall) * 2.f;
        // Damp: it goes up into the ground round it and stops at a ragged line.
        const float soak = w * (.035f + .05f * decal_fbm(x, y, w * .2f, 3, c->seed + 3u)), wet = (1.f - rise(soak * .55f, soak, -in + (fine - .5f) * soak * .5f)) * (1.f - rise(.9f, .99f, r));
        put_on(c, k, .50f * wet, damp, .42f);
        const float under = rise(0.f, w * .10f, in);
        // Silt shows through its shallow edge.
        put_on(c, k, cover.p[k] * (.62f + .26f * under), lerp(mul(damp, 1.5f), deep, under), .035f + .05f * (1.f - rise(0.f, w * .008f, in)));
        c->high.p[k] = cover.p[k] * .0004f * rise(0.f, w * .006f, in);
    }
}

/// What water that ran down a wall left, from the upper edge down: soot, rust, lime.
void decal_leak(Canvas *c) {
    const float w = c->wide, tall = c->tall, age = (float)c->ask->age;
    const bool rust = like(c, "rust"), lime = like(c, "lime"), green = like(c, "algae");
    const V3 a = dye(c, rust ? "#8a4a1e" : lime ? "#cfcabc" : green ? "#3f4a24" : "#2b2822"), b = c->ask->colored ? mul(a, .55f) : decal_hex(rust ? "#4a2410" : lime ? "#a39c8b" : green ? "#23290f" : "#171512");
    Luck l = {c->seed, 0};
    enum { MANY = 26 };
    float at[MANY], long_[MANY], wide_[MANY], much[MANY];
    for (int i = 0; i < MANY; i++) { at[i] = luck_to(&l, -.45f, .45f) * w; long_[i] = tall * (.28f + .72f * luck(&l) * (.5f + .5f * luck(&l))); wide_[i] = w * (.006f + .05f * luck_few(&l)); much[i] = luck_to(&l, .35f, 1.f); }
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), down = tall * .5f - y;
        const float wave = (decal_fbm(x * .5f, y * .12f, w * .09f, 3, c->seed + 2u) - .5f) * w * .05f, side = 1.f - rise(.30f, .49f, fabsf(x) / w + (decal_fbm(x * 4.f, y * .3f, w * .2f, 3, c->seed + 8u) - .5f) * .2f);
        float s = 0.f, core = 0.f;
        for (int n = 0; n < MANY; n++) {
            const float d = fabsf(x + wave - at[n]) / wide_[n], t = down / long_[n];
            if (t > 1.f || d > 3.f) continue;
            const float fall = (1.f - rise(.45f, 1.f, t)) * much[n];
            s += expf(-d * d * .9f) * fall;
            core = mostf(core, expf(-(d - 1.f) * (d - 1.f) * 9.f) * fall);
        }
        // Under the edge itself all of it is stained.
        const float band = expf(-down / (tall * .10f)) * .9f, streak = decal_fbm(x, y * .05f, w * .018f, 4, c->seed + 4u), grain = decal_fbm(x, y, w * .02f, 4, c->seed + 5u), patch = decal_fbm(x, y * .4f, w * .2f, 4, c->seed + 6u);
        float there = withinf((s * .62f + band) * (.45f + 1.35f * streak) * (.65f + 1.15f * patch), 0.f, 1.f) * side * (.80f + .30f * age) * rise(0.f, tall * .01f, down);
        there *= rise(.12f, .5f, there * .8f + grain * .5f);
        put_on(c, k, there * .92f, lerp(a, b, withinf(core * .8f + band * .5f + (streak - .5f) * .5f, 0.f, 1.f)), lime ? .78f : .86f);
        c->high.p[k] = (lime ? .0012f : rust ? .0003f : .0002f) * there * (.5f + grain);
    }
}
