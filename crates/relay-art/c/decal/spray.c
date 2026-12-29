// What somebody put on a wall or a floor by hand: sprayed names, letters written with a finger, circles with signs in them.
#include "decal/in.h"

/// Paint out of a can along strokes: dense in its middle, a mist of dots round it, too much of it here and there.
static void sprayed(Canvas *c, const Field2 *off, float r, V3 col, float much) {
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float d = off->p[k] / r;
        if (d > 2.6f) continue;
        const float grain = noise_unit(noise_hash((int32_t)i, (int32_t)j, 1, c->seed)), x = at_x(c, i), y = at_y(c, j), fine = decal_fbm(x, y, c->px * 5.f, 2, c->seed + 1u);
        const float body = rise(.30f, -.30f, d), mist = expf(-mostf(d + .2f, 0.f) * 2.1f) * .55f;
        const float a = withinf(body + mist * rise(1.02f - mist * 1.5f, 1.05f - mist, grain * .55f + fine * .5f), 0.f, 1.f) * much;
        put_on(c, k, a * .97f, mul(col, .93f + .12f * fine), .55f);
        c->high.p[k] = mostf(c->high.p[k], body * .0002f);
    }
}
static void ran(Canvas *c, Luck *l, const Strokes *from, float wide_, float long_, int n, V3 col) {
    Strokes s = {0}, ends = {0};
    for (int i = 0; i < n && from->n; i++) { const Stroke *q = &from->p[(size_t)(luck(l) * (float)from->n) % from->n]; decal_run(c, l, q->bx, q->by, long_ * luck_to(l, .3f, 1.f), wide_ * luck_to(l, .7f, 1.2f), &s, &ends); }
    for (size_t i = 0; i < ends.n; i++) PUSH(c->m, s, ends.p[i]);
    if (!s.n) return;
    const Field2 off = decal_blend(c, &s, wide_ * .15f);
    for (size_t i = 0; i < off.n; i++) { const float a = covers(c, off.p[i]); if (a > 0.f) { put_on(c, i, a, col, .4f); c->high.p[i] = mostf(c->high.p[i], a * .0006f); } }
}
static size_t letters_of(const char *t) { size_t n = 0; for (; *t; t++) n += ((uint8_t)*t & 0xc0) != 0x80; return n; }
void decal_graffiti(Canvas *c) {
    static const char *const NAMES[] = {"KOZE", "RUKO", "NOVAK", "ZEFIR", "MOTH", "ONYX", "GRIB", "SABLE"}, *const PAINT[][3] = {{"#e0457b", "#f2b63c", "#f3efe6"}, {"#2f9fb5", "#a7e06a", "#f3efe6"}, {"#7a4fc0", "#e77fc4", "#efe9f5"}, {"#e2622a", "#f6d44a", "#1b1b1b"}, {"#3a9a52", "#d9e85a", "#f5f3ea"}};
    const char *t = decal_said(c, NAMES, sizeof NAMES / sizeof *NAMES);
    Luck l = {c->seed, 0};
    const float w = c->wide, tall = c->tall;
    if (like(c, "tag")) {
        const V3 col = dye(c, luck(&l) < .5f ? "#141414" : "#a3201c");
        Strokes s = {0};
        Luck twice = l;
        const float size = 1.f, all = decal_by_hand(c, t, strlen(t), 0.f, 0.f, size, .07f, .55f, &twice, &s), by = leastf(w * .84f / all, tall * .58f);
        s = (Strokes){0};
        decal_by_hand(c, t, strlen(t), -all * by * .5f, -by * .42f, by, by * .10f, .55f, &l, &s);
        // A line under it, drawn in one go.
        float px = -all * by * .48f, py = -by * .66f;
        for (int i = 1; i <= 12; i++) { const float u = (float)i / 12.f, x = all * by * (-.48f + .96f * u), y = -by * (.66f - .16f * sinf(u * 3.4f)); PUSH(c->m, s, ((Stroke){px, py, x, y, by * .045f, by * (.05f - .035f * u)})); px = x; py = y; }
        const Field2 off = decal_near(c, &s, by * .25f, NULL);
        sprayed(c, &off, by * .055f, col, 1.f);
        ran(c, &l, &s, by * .034f, by * .55f, 4, col);
        return;
    }
    if (like(c, "stencil")) {
        const V3 col = dye(c, "#1a1a1a");
        Loops2 o = {0};
        const float at = decal_wide(c, t, strlen(t), false, 1.f), size = leastf(w * .80f / mostf(at, 1e-3f), tall * .50f);
        decal_line_in(c, t, strlen(t), false, 0.f, -size * .5f, size, w * .84f, &o);
        Field2 a = decal_none(c, 0.f);
        decal_fill(c, &o, &a);
        // The plate is held together by bridges.
        const float each = size * .34f;
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) if (fabsf(at_y(c, j)) < size * .035f) a.p[j * c->w + i] = 0.f;
        const Field2 off = decal_edge(c, &a);
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            const float x = at_x(c, i), y = at_y(c, j), cloud = decal_fbm(x, y, each, 4, c->seed + 1u), fine = decal_fbm(x, y, c->px * 5.f, 2, c->seed + 2u), d = off.p[k], in = covers(c, d + (fine - .5f) * c->px * 2.f), creep = expf(-mostf(d, 0.f) / (size * .018f)) * .55f * cloud, dots = rise(.78f, .95f, fine) * rise(size * .28f, 0.f, d) * .35f;
            put_on(c, k, mostf(in * (.72f + .5f * cloud), mostf(creep, dots)) * .96f, col, .6f);
        }
        return;
    }
    // Fat letters that push each other: fill, line, a light round them, and a block of shade to one side.
    const char *const *p = PAINT[(size_t)(luck(&l) * 4.99f)];
    const V3 one = dye(c, p[0]), two_ = c->ask->colored ? mul(one, 1.7f) : decal_hex(p[1]), halo = decal_hex(p[2]), line_ = decal_hex("#101014");
    const size_t n = letters_of(t), bytes = strlen(t);
    if (!n) return;
    const float pitch = w * .80f / (float)n, size = leastf(tall * .56f, pitch * 1.55f), fat = size * .085f;
    Field2 whole = decal_none(c, 1e3f);
    typedef struct { Field2 off; } Each;
    LIST(Each, Eachs);
    Eachs all = {0};
    size_t at = 0;
    for (size_t q = 0; q < n; q++) {
        size_t to = at + 1;
        while (to < bytes && ((uint8_t)t[to] & 0xc0) == 0x80) to++;
        Loops2 o = {0};
        const float x = -w * .40f + pitch * ((float)q + .5f), y = (q % 2 ? .05f : -.04f) * size + luck_to(&l, -.03f, .03f) * size, turn_ = luck_to(&l, -.16f, .16f), z = size * luck_to(&l, .94f, 1.14f), cs = cosf(turn_), sn = sinf(turn_);
        decal_line_in(c, t + at, to - at, false, 0.f, -z * .5f, z, pitch * 1.25f, &o);
        at = to;
        for (size_t a = 0; a < o.n; a++) for (size_t b = 0; b < o.p[a].n; b++) { V2 *v = &o.p[a].p[b]; const float vx = v->c[0] * 1.12f, vy = v->c[1]; *v = (V2){{x + vx * cs - vy * sn, y + vx * sn + vy * cs}}; }
        Field2 a = decal_none(c, 0.f);
        decal_fill(c, &o, &a);
        // Blown up like a balloon: grown, and its corners rounded off.
        Field2 off = decal_edge(c, &a);
        for (size_t k = 0; k < off.n; k++) off.p[k] = withinf(off.p[k], -size, size) - fat;
        decal_blur(c, &off, size * .055f);
        for (size_t k = 0; k < off.n; k++) whole.p[k] = leastf(whole.p[k], off.p[k]);
        PUSH(c->m, all, (Each){off});
    }
    const float edge = size * .042f, deep = size * .17f;
    enum { SIDE = 14 };
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), fine = decal_fbm(x, y, c->px * 6.f, 2, c->seed + 1u), cloud = decal_fbm(x, y, size * .5f, 4, c->seed + 2u);
        const float jig = (fine - .5f) * edge * .35f;
        // The light round it is a wide, soft pass of the can.
        float block = 1e3f;
        for (int q = 1; q <= SIDE; q++) {
            const float s = deep * (float)q / (float)SIDE;
            const int64_t a = (int64_t)i - (int64_t)(s / c->px), b = (int64_t)j - (int64_t)(s * .8f / c->px);
            if (a >= 0 && b >= 0) block = leastf(block, whole.p[(size_t)b * c->w + (size_t)a]);
        }
        const float out = leastf(whole.p[k], block) - edge;
        put_on(c, k, rise(edge * 2.6f, edge * .9f, out + jig * 2.f) * (.72f + .3f * cloud), halo, .6f);
        put_on(c, k, withinf(.5f - (out + jig) / (edge * .5f), 0.f, 1.f), lerp(line_, mul(one, .30f), rise(edge, edge * 2.f, whole.p[k])), .5f);
    }
    for (size_t q = 0; q < all.n; q++) {
        const Field2 *off = &all.p[q].off;
        const float mid = -w * .40f + pitch * ((float)q + .5f);
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            if (off->p[k] > edge * 2.f) continue;
            const float x = at_x(c, i), y = at_y(c, j), fine = decal_fbm(x, y, c->px * 6.f, 2, c->seed + 1u), cloud = decal_fbm(x, y, size * .22f, 4, c->seed + 3u), d = off->p[k] + (fine - .5f) * edge * .35f;
            put_on(c, k, withinf(.5f - (d - edge) / (edge * .5f), 0.f, 1.f), line_, .5f);
            const float in = withinf(.5f - d / (edge * .5f), 0.f, 1.f);
            if (in <= 0.f) continue;
            const float up = withinf((y + size * .55f) / (size * 1.1f) + (cloud - .5f) * .35f, 0.f, 1.f);
            V3 col = lerp(one, two_, rise(.25f, .85f, up));
            // Shade under each, a shine at its upper left.
            col = mul(col, 1.f - .45f * rise(-size * .10f, 0.f, d) * rise(.55f, .1f, up));
            put_on(c, k, in, mul(col, .92f + .14f * fine), .5f);
            const float gleam = expf(-powf((d + size * .085f) / (size * .020f), 2.f)) * rise(-.1f, .25f, (y - (x - mid) * .55f) / size - .14f);
            put_on(c, k, gleam * .92f, decal_hex("#fbfbf6"), .5f);
        }
    }
    for (size_t i = 0; i < c->high.n; i++) c->high.p[i] = c->there.p[i] * .0002f;
    Strokes low = {0};
    for (int i = 0; i < 40; i++) {
        const float x = luck_to(&l, -.38f, .38f) * w;
        const size_t col = (size_t)withinf(x / c->px + (float)c->w * .5f, 0.f, (float)c->w - 1.f);
        for (size_t j = c->h; j--;) if (whole.p[j * c->w + col] < edge) { PUSH(c->m, low, dab(x, at_y(c, j), 0.f)); break; }
    }
    ran(c, &l, &low, size * .022f, tall * .20f, 6, line_);
}

/// Chalk or charcoal: only the high places of what it is rubbed over take it.
static void rubbed(Canvas *c, const Field2 *off, float r, V3 col, bool dusty) {
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float d = off->p[k];
        if (d > r * 3.f) continue;
        const float x = at_x(c, i), y = at_y(c, j), grain = decal_fbm(x, y, mostf(r * .45f, c->px * 3.f), 3, c->seed + 1u), press_ = decal_fbm(x, y, r * 7.f, 3, c->seed + 2u);
        const float a = covers(c, d + (grain - .5f) * r * .9f) * rise(.28f, .55f, grain * .8f + press_ * .35f), dust = dusty ? expf(-mostf(d, 0.f) / (r * .9f)) * .14f * press_ : 0.f;
        put_on(c, k, mostf(a * .95f, dust), mul(col, .85f + .25f * grain), .97f);
        c->high.p[k] = a * .0002f;
    }
}
/// Lines drawn with blood, chalk, paint, charcoal, light or fire.
static void drawn(Canvas *c, Luck *l, Strokes *s, float r, float run_, const char *with) {
    if (!strcmp(with, "chalk") || !strcmp(with, "charcoal")) { const Field2 off = decal_near(c, s, r * 4.f, NULL); rubbed(c, &off, r, dye(c, with[4] == 'k' ? "#e9e6dc" : "#141211"), with[4] == 'k'); return; }
    if (!strcmp(with, "glow")) {
        const Field2 off = decal_near(c, s, r * 9.f, NULL);
        const V3 col = dye(c, "#4fc3ff");
        SIZED(c->m, c->glow, c->w * c->h); FILL(c->glow, v3(0.f, 0.f, 0.f));
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            const float d = off.p[k], pulse = .7f + .5f * decal_fbm(at_x(c, i), at_y(c, j), r * 14.f, 3, c->seed + 1u), in = covers(c, d), halo = expf(-mostf(d, 0.f) / (r * 2.2f)) * rise(r * 9.f, r * 5.f, d);
            const float all = mostf(in, halo * .75f) * pulse;
            put_on(c, k, withinf(all, 0.f, 1.f), mul(col, .35f), .6f);
            c->glow.p[k] = mul(lerp(col, v3(1.f, 1.f, 1.f), in * rise(0.f, r * .7f, -d) * .65f), all);
        }
        return;
    }
    if (!strcmp(with, "burnt")) {
        const Field2 off = decal_near(c, s, r * 6.f, NULL);
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            const float x = at_x(c, i), y = at_y(c, j), grain = decal_fbm(x, y, r * .8f, 4, c->seed + 1u), d = off.p[k] + (grain - .5f) * r;
            put_on(c, k, expf(-mostf(d, 0.f) / (r * 1.5f)) * .75f * rise(r * 6.f, r * 4.f, d) * (.5f + grain), decal_hex("#2b1a10"), .95f);
            const float in = covers(c, d);
            put_on(c, k, in, mul(decal_hex("#0b0908"), .7f + .9f * grain), .97f);
            c->high.p[k] = -in * r * .35f * rise(0.f, r * .6f, -d);
        }
        return;
    }
    // Wet: it runs together where strokes cross, and down where there is too much.
    Strokes loose = {0}, ends = {0};
    const size_t n = s->n;
    for (int i = 0; i < 9 && run_ > 0.f && n; i++) { const Stroke q = s->p[(size_t)(luck(l) * (float)n) % n]; decal_run(c, l, q.bx, q.by, run_ * luck_to(l, .15f, 1.f), r * luck_to(l, .42f, .80f), &loose, &ends); }
    for (size_t i = 0; i < loose.n; i++) PUSH(c->m, *s, loose.p[i]);
    for (size_t i = 0; i < ends.n; i++) PUSH(c->m, *s, ends.p[i]);
    const Field2 off = decal_blend(c, s, r * .22f);
    Field2 cover = decal_ragged(c, &off, r * .5f, r * 1.6f), thin = decal_none(c, 0.f);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        if (cover.p[k] <= 0.f) continue;
        const float x = at_x(c, i), y = at_y(c, j), dry = decal_fbm(x, y, r * 5.f, 4, c->seed + 5u), hair = decal_fbm(x, y, r * .5f, 2, c->seed + 6u);
        cover.p[k] *= mixf(1.f, rise(.22f, .42f, dry * .8f + hair * .3f), .8f);
        thin.p[k] = rise(.62f, .3f, dry) * .6f;
    }
    decal_lay(c, strcmp(with, "blood") ? "paint" : "blood", &cover, &thin);
}
void decal_writing(Canvas *c) {
    static const char *const SAYS[] = {"GET OUT", "HELP US", "NO EXIT", "IT SEES YOU", "TURN BACK", "RUN", "THEY LIE", "NOT ALONE"};
    const char *t = decal_said(c, SAYS, sizeof SAYS / sizeof *SAYS), *with = c->ask->like ? c->ask->like : "blood";
    Luck l = {c->seed, 0};
    // Its lines, as many as were asked for, each as large as there is room for.
    size_t lines = 1;
    for (const char *p = t; *p; p++) lines += *p == '\n';
    const float wild = !strcmp(with, "chalk") ? .55f : .95f, each = c->tall * .86f / (float)lines;
    float size = each * .72f;
    Luck twice = l;
    for (const char *p = t; *p;) {
        const char *e = p;
        while (*e && *e != '\n') e++;
        Strokes none_ = {0};
        const float w1 = decal_by_hand(c, p, (size_t)(e - p), 0.f, 0.f, 1.f, .10f, wild, &twice, &none_);
        if (w1 > 0.f) size = leastf(size, c->wide * .88f / w1);
        p = *e ? e + 1 : e;
    }
    const float r = size * (!strcmp(with, "chalk") || !strcmp(with, "charcoal") ? .040f : .058f);
    Strokes s = {0};
    size_t k = 0;
    for (const char *p = t; *p; k++) {
        const char *e = p;
        while (*e && *e != '\n') e++;
        Strokes none_ = {0};
        Luck as = l;
        const float w1 = decal_by_hand(c, p, (size_t)(e - p), 0.f, 0.f, size, r * 2.f, wild, &as, &none_), y = ((float)lines * .5f - (float)k - .5f) * size * 1.36f - size * .40f;
        decal_by_hand(c, p, (size_t)(e - p), -w1 * .5f, y, size, r * 2.f, wild, &l, &s);
        p = *e ? e + 1 : e;
    }
    drawn(c, &l, &s, r, c->tall * .42f, with);
}

void decal_sigil(Canvas *c) {
    const char *with = c->ask->like ? c->ask->like : "chalk";
    Luck l = {c->seed, 0};
    Strokes s = {0};
    const float R = c->wide * .455f, r = c->wide * (!strcmp(with, "glow") ? .0042f : .0065f), hand = !strcmp(with, "glow") ? .15f : 1.f;
#define RING(at) for (int i = 0; i < 96; i++) { const float a = TAU * (float)i / 96.f, b = TAU * (float)(i + 1) / 96.f, wa = 1.f + hand * .012f * (flat_noise(cosf(a) * 2.f, sinf(a) * 2.f, c->seed + (uint32_t)((at) * 1e4f)) - .5f), wb = 1.f + hand * .012f * (flat_noise(cosf(b) * 2.f, sinf(b) * 2.f, c->seed + (uint32_t)((at) * 1e4f)) - .5f); PUSH(c->m, s, ((Stroke){cosf(a) * (at) * wa, sinf(a) * (at) * wa, cosf(b) * (at) * wb, sinf(b) * (at) * wb, r, r})); }
#define LINE2(ax, ay, bx, by, t) PUSH(c->m, s, ((Stroke){ax, ay, bx, by, t, t}))
    RING(R) RING(R * .955f) RING(R * .76f)
    const int signs = 16 + (int)(luck(&l) * 9.f);
    for (int i = 0; i < signs; i++) {
        // A stave with arms: nobody's letters.
        const float a = TAU * (float)i / (float)signs, m_ = R * .858f, z = R * .062f, cs = cosf(a), sn = sinf(a);
#define SIGN(u0, v0, u1, v1) LINE2(cs * (m_ + (v0) * z) - sn * (u0) * z, sn * (m_ + (v0) * z) + cs * (u0) * z, cs * (m_ + (v1) * z) - sn * (u1) * z, sn * (m_ + (v1) * z) + cs * (u1) * z, r * .8f)
        const float x = luck_to(&l, -.4f, .1f);
        SIGN(x, -1.f, x, 1.f);
        const int arms = 1 + (int)(luck(&l) * 2.6f);
        for (int q = 0; q < arms; q++) { const float v = luck_to(&l, -.5f, 1.f), d = luck_to(&l, -.6f, .6f); SIGN(x, v, x + luck_to(&l, .5f, .9f), v + d); }
        if (luck(&l) < .25f) SIGN(.7f, -1.f, .7f, .8f);
    }
    const int points = (int)(luck(&l) * 3.99f) + 5, skip = points > 6 ? 3 : 2;
    const float turn_ = TAU * .25f;
    for (int i = 0; i < points; i++) {
        const float a = turn_ + TAU * (float)i / (float)points, b = turn_ + TAU * (float)(i + skip) / (float)points, q = R * .76f;
        LINE2(cosf(a) * q, sinf(a) * q, cosf(b) * q, sinf(b) * q, r);
        const float at = R * .60f, z = R * .055f, o = a + TAU * .5f / (float)points;
        for (int e = 0; e < 14; e++) { const float u = TAU * (float)e / 14.f, v = TAU * (float)(e + 1) / 14.f; LINE2(cosf(o) * at + cosf(u) * z, sinf(o) * at + sinf(u) * z, cosf(o) * at + cosf(v) * z, sinf(o) * at + sinf(v) * z, r * .8f); }
    }
    RING(R * .27f)
    if (luck(&l) < .5f) {
        // An eye.
        for (int k = -1; k < 2; k += 2) for (int e = 0; e < 12; e++) { const float u = -1.f + (float)e / 6.f, v = u + 1.f / 6.f; LINE2(u * R * .2f, (float)k * R * .10f * (1.f - u * u), v * R * .2f, (float)k * R * .10f * (1.f - v * v), r); }
        PUSH(c->m, s, dab(0.f, 0.f, R * .045f));
    } else for (int e = 0; e < 8; e++) { const float a = TAU * (float)e / 8.f, q = e % 2 ? R * .12f : R * .22f; LINE2(0.f, 0.f, cosf(a) * q, sinf(a) * q, r); }
#undef SIGN
#undef RING
#undef LINE2
    drawn(c, &l, &s, r, !strcmp(with, "blood") ? 0.f : 0.f, with);
}
