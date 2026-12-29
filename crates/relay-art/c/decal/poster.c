// Posters: paper pasted on a wall, printed, creased, faded and torn. All that is on them is made up here.
#include "decal/in.h"

const char *decal_said(const Canvas *c, const char *const *usual, size_t n) { return c->ask->text.n ? AT(c->ask->text, c->nth % c->ask->text.n) : usual[(c->nth + c->ask->seed) % n]; }

typedef struct { Canvas *c; V3s ink; } Sheet2;
static void fill(Sheet2 *s, const Loops2 *of, V3 col) {
    Field2 a = decal_none(s->c, 0.f);
    decal_fill(s->c, of, &a);
    for (size_t i = 0; i < a.n; i++) if (a.p[i] > 0.f) s->ink.p[i] = lerp(s->ink.p[i], col, a.p[i]);
}
static void box(Canvas *c, Loops2 *l, float x0, float y0, float x1, float y1) { Loop2 q = {0}; PUSH(c->m, q, ((V2){{x0, y0}})); PUSH(c->m, q, ((V2){{x1, y0}})); PUSH(c->m, q, ((V2){{x1, y1}})); PUSH(c->m, q, ((V2){{x0, y1}})); PUSH(c->m, *l, q); }
static void rect2(Sheet2 *s, float x0, float y0, float x1, float y1, V3 col) { Loops2 l = {0}; box(s->c, &l, x0, y0, x1, y1); fill(s, &l, col); }
static void oval(Sheet2 *s, float x, float y, float rx, float ry, V3 col) {
    Loops2 l = {0}; Loop2 q = {0};
    for (int i = 0; i < 72; i++) { const float a = TAU * (float)i / 72.f; PUSH(s->c->m, q, ((V2){{x + cosf(a) * rx, y + sinf(a) * ry}})); }
    PUSH(s->c->m, l, q);
    fill(s, &l, col);
}
static void poly(Sheet2 *s, const float (*p)[2], size_t n, float x, float y, float by, V3 col) {
    Loops2 l = {0}; Loop2 q = {0};
    for (size_t i = 0; i < n; i++) PUSH(s->c->m, q, ((V2){{x + p[i][0] * by, y + p[i][1] * by}}));
    PUSH(s->c->m, l, q);
    fill(s, &l, col);
}
static void words2(Sheet2 *s, const char *t, size_t n, bool serif, float x, float y, float size, float most_, V3 col) { Loops2 l = {0}; decal_line_in(s->c, t, n, serif, x, y, size, most_, &l); fill(s, &l, col); }
/// As large as a line may be: as wide as `wide_`, no higher than `most_`. Gives how high it is.
static float fit(const Canvas *c, const char *t, size_t n, bool serif, float wide_, float most_) { const float at = decal_wide(c, t, n, serif, 1.f); return at > 0.f ? leastf(wide_ / at, most_) : most_; }
/// Small print nobody reads: words as short bars with the rise and fall of letters.
static void small_print(Sheet2 *s, float x0, float x1, float y, float size, int rows, V3 col, Luck *l) {
    Loops2 all = {0};
    for (int r = 0; r < rows; r++) {
        const float yy = y - (float)r * size * 1.9f, end = r == rows - 1 ? x0 + (x1 - x0) * luck_to(l, .35f, .8f) : x1;
        for (float x = x0; x < end;) {
            const int letters = 2 + (int)(luck(l) * 7.f);
            for (int k = 0; k < letters && x < end; k++) { const float w = size * luck_to(l, .38f, .62f), up = luck(l) < .25f ? 1.f : .68f, low = luck(l) < .1f ? -.25f : 0.f; box(s->c, &all, x, yy + low * size, x + w * .32f, yy + up * size); box(s->c, &all, x + w * .32f, yy + (luck(l) < .5f ? up * size - size * .16f : 0.f), x + w * .8f, yy + (luck(l) < .5f ? up * size : size * .15f)); x += w; }
            x += size * .5f;
        }
    }
    fill(s, &all, col);
}
/// The lines of a text, one after another; false: no more.
static bool next_line(const char **t, const char **line, size_t *n) { if (!**t) return false; *line = *t; while (**t && **t != '\n') (*t)++; *n = (size_t)(*t - *line); if (**t) (*t)++; return true; }

static const float HAT[][2] = {{-1.05f, .30f}, {-.98f, .40f}, {-.52f, .42f}, {-.46f, .92f}, {-.30f, 1.02f}, {-.04f, .95f}, {.26f, 1.03f}, {.44f, .92f}, {.52f, .42f}, {1.0f, .41f}, {1.06f, .31f}, {.5f, .22f}, {0.f, .18f}, {-.5f, .22f}};
static const float HEAD[][2] = {{-.44f, .30f}, {-.46f, 0.f}, {-.42f, -.26f}, {-.30f, -.52f}, {-.12f, -.68f}, {.08f, -.68f}, {.28f, -.54f}, {.41f, -.27f}, {.46f, 0.f}, {.44f, .30f}};
static const float COAT[][2] = {{-1.30f, -1.75f}, {-1.18f, -1.15f}, {-.80f, -.90f}, {-.34f, -.76f}, {-.24f, -.50f}, {.22f, -.50f}, {.34f, -.76f}, {.80f, -.92f}, {1.18f, -1.18f}, {1.30f, -1.75f}};

/// What kind of poster it is: its picture and where its words go.
static void wanted(Sheet2 *s, const char *t, Luck *l) {
    const float w = s->c->wide * .92f, h = s->c->tall * .94f;
    const V3 ink = decal_hex("#2a1a10"), mid = decal_hex("#8d6b45"), pale = decal_hex("#c9ab7c");
    const char *q; size_t n;
    float y = h * .5f - h * .055f;
    if (next_line(&t, &q, &n)) { const float z = fit(s->c, q, n, true, w * .86f, h * .13f); y -= z; words2(s, q, n, true, 0.f, y, z, w * .86f, ink); }
    y -= h * .018f;
    rect2(s, -w * .43f, y - h * .005f, w * .43f, y, ink);
    if (next_line(&t, &q, &n)) { const float z = fit(s->c, q, n, true, w * .70f, h * .046f); y -= h * .022f + z; words2(s, q, n, true, 0.f, y, z, w * .8f, ink); }
    // Whoever it is, from a plate cut in wood.
    const float half = w * .30f, top = y - h * .028f, low = top - half * 1.95f, my = (top + low) * .5f, by = half * .56f;
    rect2(s, -half - w * .012f, low - w * .012f, half + w * .012f, top + w * .012f, ink);
    rect2(s, -half, low, half, top, pale);
    for (int i = 0; i < 30; i++) { const float yy = low + (top - low) * ((float)i + .3f) / 30.f; rect2(s, -half, yy, half, yy + h * .0016f, lerp(pale, mid, .75f)); }
    const float face = luck_to(l, .92f, 1.06f);
    poly(s, COAT, sizeof COAT / sizeof *COAT, 0.f, my + by * .12f, by, ink);
    poly(s, HEAD, sizeof HEAD / sizeof *HEAD, 0.f, my + by * .12f, by * face, lerp(pale, decal_hex("#e2cfa6"), .8f));
    if (luck(l) < .65f) { static const float BEARD[][2] = {{-.44f, -.08f}, {-.40f, -.30f}, {-.30f, -.58f}, {-.10f, -.80f}, {.10f, -.80f}, {.30f, -.58f}, {.40f, -.30f}, {.44f, -.08f}, {.28f, -.22f}, {.14f, -.17f}, {0.f, -.21f}, {-.14f, -.17f}, {-.28f, -.22f}}; poly(s, BEARD, 13, 0.f, my + by * .12f, by * face, ink); rect2(s, -by * .13f, my - by * .23f, by * .13f, my - by * .205f, mid); }
    else rect2(s, -by * .16f, my - by * .27f, by * .16f, my - by * .235f, ink);
    for (int k = -1; k < 2; k += 2) { const float x = (float)k * by * .19f; oval(s, x, my + by * .16f, by * .085f, by * .045f, ink); rect2(s, x - by * .13f, my + by * .235f, x + by * .13f, my + by * .275f, ink); }
    static const float NOSE[][2] = {{-.02f, .12f}, {.09f, -.10f}, {-.03f, -.12f}};
    poly(s, NOSE, 3, 0.f, my + by * .12f, by, mid);
    poly(s, HAT, sizeof HAT / sizeof *HAT, 0.f, my + by * .10f, by * 1.02f, ink);
    rect2(s, -by * .51f, my + by * .50f, by * .51f, my + by * .58f, mid);
    y = low - h * .03f;
    while (next_line(&t, &q, &n)) { const float z = fit(s->c, q, n, true, w * .84f, h * .066f); y -= z; words2(s, q, n, true, 0.f, y, z, w * .84f, ink); y -= h * .018f; }
    if (y > -h * .40f) small_print(s, -w * .38f, w * .38f, y - h * .012f, h * .0095f, 2, ink, l);
}
static void notice(Sheet2 *s, const char *t, Luck *l) {
    const float w = s->c->wide * .92f, h = s->c->tall * .94f;
    const V3 ink = decal_hex("#1d1b1a"), red = decal_hex("#8f1d18");
    const char *q; size_t n;
    rect2(s, -w * .455f, -h * .465f, w * .455f, h * .465f, ink);
    rect2(s, -w * .445f, -h * .458f, w * .445f, h * .458f, s->ink.p[0]);
    rect2(s, -w * .432f, -h * .449f, w * .432f, h * .449f, ink);
    rect2(s, -w * .428f, -h * .446f, w * .428f, h * .446f, s->ink.p[0]);
    float y = h * .40f;
    if (next_line(&t, &q, &n)) { const float z = fit(s->c, q, n, true, w * .74f, h * .105f); y -= z; words2(s, q, n, true, 0.f, y, z, w * .74f, red); y -= h * .035f; }
    while (next_line(&t, &q, &n)) { const float z = fit(s->c, q, n, true, w * .74f, h * .036f); y -= z; words2(s, q, n, true, 0.f, y, z, w * .74f, ink); y -= h * .020f; }
    rect2(s, -w * .12f, y - h * .004f, w * .12f, y, ink);
    y -= h * .035f;
    const int rows = (int)((y + h * .30f) / (h * .021f));
    if (rows > 0) small_print(s, -w * .37f, w * .37f, y, h * .011f, rows > 14 ? 14 : rows, ink, l);
    // A seal, and a name under it.
    oval(s, w * .24f, -h * .355f, w * .085f, w * .085f, red);
    oval(s, w * .24f, -h * .355f, w * .070f, w * .070f, s->ink.p[0]);
    static const float STAR[][2] = {{0.f, 1.f}, {.225f, .309f}, {.951f, .309f}, {.363f, -.118f}, {.588f, -.809f}, {0.f, -.382f}, {-.588f, -.809f}, {-.363f, -.118f}, {-.951f, .309f}, {-.225f, .309f}};
    poly(s, STAR, 10, w * .24f, -h * .355f, w * .058f, red);
    rect2(s, -w * .36f, -h * .385f, -w * .02f, -h * .382f, ink);
    small_print(s, -w * .36f, -w * .05f, -h * .41f, h * .0095f, 1, ink, l);
}
static void rays(Sheet2 *s, float x, float y, float far, int n, float turn_, V3 col) {
    Loops2 l = {0};
    for (int i = 0; i < n; i++) { Loop2 q = {0}; const float a = TAU * (float)i / (float)n + turn_, b = a + TAU / (float)n * .5f; PUSH(s->c->m, q, ((V2){{x, y}})); PUSH(s->c->m, q, ((V2){{x + cosf(a) * far, y + sinf(a) * far}})); PUSH(s->c->m, q, ((V2){{x + cosf(b) * far, y + sinf(b) * far}})); PUSH(s->c->m, l, q); }
    fill(s, &l, col);
}
static void show2(Sheet2 *s, const char *t, Luck *l) {
    // A fair: a striped tent under a sunburst.
    static const char *const SETS[][4] = {{"#b3271e", "#e8c25a", "#f0e2c0", "#1f2d4a"}, {"#1f5a5c", "#e39b3b", "#efe3c6", "#3a1f2e"}, {"#5a2456", "#e8b23a", "#f1e4c8", "#1d2340"}};
    const char *const *p = SETS[(int)(luck(l) * 2.99f)];
    const V3 a = decal_hex(p[0]), b = decal_hex(p[1]), pale = decal_hex(p[2]), dark = decal_hex(p[3]);
    const float w = s->c->wide * .92f, h = s->c->tall * .94f;
    const char *q; size_t n;
    rect2(s, -w * .47f, -h * .48f, w * .47f, h * .48f, b);
    const float cy = -h * .06f;
    rays(s, 0.f, cy, w * 1.3f, 16, .1f, lerp(b, pale, .55f));
    // Off the sheet's own margin again.
    rect2(s, -w, h * .48f, w, h, s->ink.p[0]); rect2(s, -w, -h, w, -h * .48f, s->ink.p[0]); rect2(s, -w, -h, -w * .47f, h, s->ink.p[0]); rect2(s, w * .47f, -h, w, h, s->ink.p[0]);
    // The tent.
    const float tw = w * .37f, eave = cy - h * .055f, foot = cy - h * .20f, tip = cy + h * .125f;
    for (int i = 0; i < 8; i++) {
        const float u0 = -1.f + (float)i * .25f, u1 = u0 + .25f;
        const V3 col = i % 2 ? pale : a;
        Loops2 r = {0}; Loop2 o = {0};
        PUSH(s->c->m, o, ((V2){{0.f, tip}})); PUSH(s->c->m, o, ((V2){{u0 * tw * .45f, tip - (tip - eave) * .62f}})); PUSH(s->c->m, o, ((V2){{u0 * tw, eave}})); PUSH(s->c->m, o, ((V2){{(u0 + u1) * .5f * tw, eave - h * .018f}})); PUSH(s->c->m, o, ((V2){{u1 * tw, eave}})); PUSH(s->c->m, o, ((V2){{u1 * tw * .45f, tip - (tip - eave) * .62f}}));
        PUSH(s->c->m, r, o);
        rect2(s, u0 * tw * .94f, foot, u1 * tw * .94f, eave, mul(col, .8f));
        fill(s, &r, col);
    }
    static const float DOOR[][2] = {{0.f, 1.f}, {.42f, 0.f}, {-.42f, 0.f}};
    poly(s, DOOR, 3, 0.f, foot, h * .125f, dark);
    static const float FLAG[][2] = {{0.f, 0.f}, {.9f, .28f}, {0.f, .56f}};
    rect2(s, -w * .004f, tip, w * .004f, tip + h * .05f, dark);
    poly(s, FLAG, 3, 0.f, tip + h * .022f, h * .05f, a);
    rect2(s, -w * .47f, foot - h * .012f, w * .47f, foot, dark);
    float y = h * .45f;
    for (int i = 0; next_line(&t, &q, &n); i++) {
        if (i == 2) { y = foot - h * .035f; }
        const float z = fit(s->c, q, n, i % 2 == 0, w * .86f, i == 0 ? h * .125f : i == 1 ? h * .055f : h * .06f);
        y -= z;
        if (i < 2) words2(s, q, n, i % 2 == 0, w * .006f, y - w * .006f, z, w * .86f, pale);
        words2(s, q, n, i % 2 == 0, 0.f, y, z, w * .86f, i % 2 ? dark : a);
        y -= h * .026f;
    }
}
static void order(Sheet2 *s, const char *t, Luck *l) {
    // Few colours, one great shape, words in a bar.
    const bool two_ = luck(l) < .5f;
    const V3 a = decal_hex(two_ ? "#a81e19" : "#2a4a52"), dark = decal_hex("#1a1716"), pale = decal_hex("#e6d8b6"), gold = decal_hex("#d29a35");
    const float w = s->c->wide * .92f, h = s->c->tall * .94f;
    const V3 paper = s->ink.p[0];
    const char *q; size_t n;
    rect2(s, -w * .5f, -h * .5f, w * .5f, h * .5f, a);
    rays(s, -w * .12f, -h * .10f, h, 11, .22f, lerp(a, pale, .22f));
    oval(s, w * .10f, h * .20f, w * .25f, w * .25f, gold);
    // Works before the sun: halls with saw roofs, stacks, their smoke.
    const float ground = -h * .17f;
    static const float SAW[][2] = {{-1.f, 0.f}, {-1.f, .42f}, {-.72f, .62f}, {-.72f, .42f}, {-.44f, .62f}, {-.44f, .42f}, {-.16f, .62f}, {-.16f, 0.f}};
    for (int i = 0; i < 3; i++) {
        const float x = w * (-.02f + .15f * (float)i), top = ground + h * (.30f - .045f * (float)i), r = w * .026f;
        const float STACK[4][2] = {{x - r * 1.35f, ground}, {x - r, top}, {x + r, top}, {x + r * 1.35f, ground}};
        poly(s, STACK, 4, 0.f, 0.f, 1.f, dark);
        rect2(s, x - r * 1.2f, top - h * .022f, x + r * 1.2f, top - h * .010f, a);
        for (int k = 0; k < 6; k++) oval(s, x + w * .022f * (float)(k * k) * .35f + w * .01f, top + h * (.012f + .024f * (float)k), w * (.020f + .009f * (float)k), w * (.017f + .007f * (float)k), pale);
    }
    poly(s, SAW, 8, w * .22f, ground, w * .72f, dark);
    rect2(s, w * .10f, ground, w * .5f, ground + h * .085f, dark);
    for (int i = 0; i < 9; i++) rect2(s, -w * .46f + (float)i * w * .062f, ground + h * .02f, -w * .43f + (float)i * w * .062f, ground + h * .055f, gold);
    rect2(s, -w * .5f, -h * .5f, w * .5f, ground, dark);
    float y = ground - h * .03f;
    for (int i = 0; next_line(&t, &q, &n); i++) { const float z = fit(s->c, q, n, false, w * .86f, i ? h * .055f : h * .13f); y -= z; words2(s, q, n, false, 0.f, y, z, w * .86f, i ? gold : pale); y -= h * .025f; }
    (void)paper;
}
static void travel(Sheet2 *s, const char *t, Luck *l) {
    static const char *const SKY[][6] = {{"#e9b872", "#f3dfa8", "#c46a4a", "#8c4a4e", "#4e3a52", "#26283e"}, {"#8fbcc0", "#f2ecd0", "#6f9a93", "#3f716f", "#28504f", "#17302f"}};
    const char *const *p = SKY[(int)(luck(l) * 1.99f)];
    const float w = s->c->wide * .92f, h = s->c->tall * .94f;
    const V3 dark = decal_hex(p[5]), sun = decal_hex(p[1]);
    const char *q; size_t n;
    const float low = -h * .29f, x0 = -w * .455f, x1 = w * .455f, top = h * .465f;
    for (int i = 0; i < 7; i++) rect2(s, x0, low, x1, top - (top - low) * (float)i * .10f, lerp(decal_hex(p[0]), sun, (float)i / 7.f));
    oval(s, w * luck_to(l, -.2f, .2f), h * .13f, w * .12f, w * .12f, lerp(sun, decal_hex("#fffbe8"), .7f));
    for (int r = 0; r < 4; r++) {
        // Each ridge nearer, darker and lower, lit on one side.
        Loops2 o = {0}, lit = {0}; Loop2 e = {0};
        const float base = h * (.10f - .095f * (float)r), tall = h * (.17f - .025f * (float)r);
        PUSH(s->c->m, e, ((V2){{x0, low}}));
        float px = x0, py = base;
        for (int i = 0; i <= 26; i++) {
            const float u = (float)i / 26.f, x = x0 + (x1 - x0) * u, y = mostf(base + tall * (decal_fbm(u * 3.f + (float)r * 7.f, .5f, 1.f, 4, s->c->seed) - .35f), low);
            PUSH(s->c->m, e, ((V2){{x, y}}));
            if (i && y < py && r < 3) { Loop2 f = {0}; PUSH(s->c->m, f, ((V2){{px, py}})); PUSH(s->c->m, f, ((V2){{x, y}})); PUSH(s->c->m, f, ((V2){{x - w * .02f, mostf(y - h * .05f, low)}})); PUSH(s->c->m, lit, f); }
            px = x; py = y;
        }
        PUSH(s->c->m, e, ((V2){{x1, low}}));
        PUSH(s->c->m, o, e);
        fill(s, &o, decal_hex(p[2 + r]));
        fill(s, &lit, lerp(decal_hex(p[2 + r]), sun, .28f));
    }
    // Firs before it all.
    for (int i = 0; i < 9; i++) {
        const float x = x0 + (x1 - x0) * ((float)i + luck_to(l, .1f, .9f)) / 9.f, z = h * luck_to(l, .07f, .15f);
        for (int k = 0; k < 4; k++) { const float yy = low + z * (float)k * .22f, r = z * (.24f - .05f * (float)k); const float T3[3][2] = {{leastf(mostf(x - r, x0), x1), yy}, {x, yy + z * .36f}, {mostf(leastf(x + r, x1), x0), yy}}; poly(s, T3, 3, 0.f, 0.f, 1.f, dark); }
    }
    float y = low - h * .03f;
    for (int i = 0; next_line(&t, &q, &n); i++) { const float z = fit(s->c, q, n, i > 0, w * .86f, i ? h * .036f : h * .10f); y -= z; words2(s, q, n, i > 0, 0.f, y, z, w * .86f, i ? decal_hex(p[3]) : dark); y -= h * .022f; }
}
static void lost(Sheet2 *s, const char *t, Luck *l) {
    // Somebody's own, off a copier: a cat, and strips to tear off.
    const V3 ink = decal_hex("#161616"), gray = decal_hex("#8a8a88");
    const float w = s->c->wide * .92f, h = s->c->tall * .94f;
    const char *q; size_t n;
    float y = h * .455f;
    if (next_line(&t, &q, &n)) { const float z = fit(s->c, q, n, false, w * .84f, h * .13f); y -= z; words2(s, q, n, false, 0.f, y, z, w * .84f, ink); y -= h * .03f; }
    const float half = w * .33f, top = y, low = top - half * 1.45f, cy = low + half * .52f, r = half * .40f;
    rect2(s, -half, low, half, top, lerp(gray, decal_hex("#d8d8d4"), .55f));
    rect2(s, -half, low, half, low + half * .42f, gray);
    static const float EAR[][2] = {{-.95f, .25f}, {-.80f, 1.45f}, {-.15f, .85f}}, EAR2[][2] = {{.95f, .25f}, {.80f, 1.45f}, {.15f, .85f}};
    oval(s, half * .06f, low + half * .22f, half * .52f, half * .40f, ink);
    rect2(s, -half, low - h * .02f, half, low, s->ink.p[0]);
    oval(s, 0.f, cy + r * .25f, r, r * .86f, ink); poly(s, EAR, 3, 0.f, cy + r * .15f, r, ink); poly(s, EAR2, 3, 0.f, cy + r * .15f, r, ink);
    for (int k = -1; k < 2; k += 2) { oval(s, (float)k * r * .42f, cy + r * .34f, r * .19f, r * .16f, decal_hex("#e9e9e2")); oval(s, (float)k * r * .42f, cy + r * .34f, r * .055f, r * .15f, ink); for (int e = 0; e < 3; e++) { const float yy = cy - r * (.02f + .11f * (float)e); rect2(s, (float)k * r * .28f + (k < 0 ? -r * .8f : 0.f), yy, (float)k * r * .28f + (k < 0 ? 0.f : r * .8f), yy + r * .016f, decal_hex("#dcdcd6")); } }
    static const float NOSE[][2] = {{-.09f, .06f}, {.09f, .06f}, {0.f, -.05f}};
    poly(s, NOSE, 3, 0.f, cy + r * .08f, r, gray);
    y = low - h * .03f;
    while (next_line(&t, &q, &n)) { const float z = fit(s->c, q, n, false, w * .80f, h * .042f); y -= z; words2(s, q, n, false, 0.f, y, z, w * .80f, ink); y -= h * .018f; }
    for (int i = 1; i < 8; i++) { const float x = -w * .5f + w * (float)i / 8.f; rect2(s, x - w * .0015f, -h * .5f, x + w * .0015f, -h * .37f, gray); }
    for (int i = 0; i < 8; i++) small_print(s, -w * .5f + w * ((float)i + .2f) / 8.f, -w * .5f + w * ((float)i + .85f) / 8.f, -h * .415f, h * .011f, 3, ink, l);
}

void decal_poster(Canvas *c) {
    static const struct { const char *name; void (*draw)(Sheet2 *, const char *, Luck *); const char *paper, *says[3]; } LOOKS[] = {
        {"wanted", wanted, "#d9bd8c", {"WANTED\nDEAD OR ALIVE\nBLACK JOE HOLLIS\n$5,000 REWARD", "WANTED\nFOR ROBBING THE MAIL\nSILAS CROWE\n$800 REWARD", "WANTED\nALIVE ONLY\nTHE DEACON\n$2,000 IN GOLD"}},
        {"notice", notice, "#dcd2ba", {"NOTICE\nTHE BRIDGE IS CLOSED\nUNTIL FURTHER WORD\nTAKE THE FERRY", "CURFEW\nNO ONE OUT OF DOORS\nBETWEEN NINE AND SIX\nBY ORDER", "QUARANTINE\nDO NOT ENTER\nTHIS STREET IS SEALED"}},
        {"show", show2, "#e3d6b8", {"MIDWAY FAIR\nTHREE NIGHTS ONLY\nGATES OPEN AT SIX", "THE GRAND ORBO\nWALKS THE WIRE\nSATURDAY AT EIGHT", "MOON CIRCUS\nCOME ONE COME ALL\nCHILDREN HALF PRICE"}},
        {"order", order, "#ddcfae", {"WE BUILD\nEVERY HAND COUNTS", "KEEP WATCH\nTHE WALL IS ALL OF US", "MORE STEEL\nEVERY SHIFT A STEP"}},
        {"travel", travel, "#e8ddc4", {"PINE VALLEY\nBY NIGHT TRAIN", "THE HIGH LAKES\nCOME UP FOR AIR", "NORTH RIDGE\nWHERE THE ROAD ENDS"}},
        {"lost", lost, "#e6e4dc", {"LOST CAT\nANSWERS TO MORTIMER\nBITES", "LOST\nONE GREY CAT\nMISSED BADLY", "MISSING\nHAVE YOU SEEN HIM\nASK AT THE BAKERY"}},
    };
    enum { MANY = sizeof LOOKS / sizeof *LOOKS };
    size_t of = (c->nth + c->ask->seed - 1) % MANY;
    for (size_t i = 0; i < MANY; i++) if (like(c, LOOKS[i].name)) of = i;
    Luck l = {c->seed, 0};
    const float w = c->wide * .92f, h = c->tall * .94f, age = (float)c->ask->age;
    const V3 paper = dye(c, LOOKS[of].paper);
    Sheet2 s = {.c = c};
    SIZED(c->m, s.ink, c->w * c->h);
    FILL(s.ink, paper);
    const char *const *own = LOOKS[of].says;
    LOOKS[of].draw(&s, c->ask->text.n ? AT(c->ask->text, c->nth % c->ask->text.n) : own[(c->ask->like ? c->nth : c->nth / MANY) % 3], &l);
    // Where it is torn: from a corner or two, and at an edge.
    float tx[4], ty[4], tr[4];
    for (int i = 0; i < 4; i++) { const float u = luck_to(&l, -.5f, .5f), v = luck_to(&l, -.5f, .5f); const bool side = luck(&l) < .5f; tx[i] = (side ? (u < 0.f ? -.52f : .52f) : u) * w; ty[i] = (side ? v : v < 0.f ? -.52f : .52f) * h; tr[i] = luck(&l) < .25f + age * .75f ? w * luck_to(&l, .04f, .10f + .30f * age) : 0.f; }
    const float fold[3] = {luck_to(&l, -.03f, .03f) * w, luck_to(&l, -.02f, .02f) * h + h * .16f, luck_to(&l, -.02f, .02f) * h - h * .17f}, curl = luck(&l) < .5f ? -1.f : 1.f;
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), fine = decal_fbm(x, y, w * .010f, 3, c->seed + 1u), mid = decal_fbm(x, y, w * .07f, 4, c->seed + 2u), broad = decal_fbm(x, y, w * .45f, 5, c->seed + 3u);
        const float wave_ = (mid - .5f) * w * .008f + (fine - .5f) * w * .004f, edge = leastf(w * .5f - fabsf(x), h * .5f - fabsf(y)) + (wave_ - w * .001f) * (.3f + age);
        float torn = 1.f;
        for (int q = 0; q < 4; q++) if (tr[q] > 0.f) torn = leastf(torn, (hypotf(x - tx[q], (y - ty[q]) * .8f) - tr[q] * (.75f + .6f * mid)) / w + (fine - .5f) * .020f);
        const float in = leastf(edge / w, torn), a = withinf(in * w / c->px + .5f, 0.f, 1.f);
        if (a <= 0.f) continue;
        // The tear leaves a white lip of torn fibres.
        const float lip = torn < edge / w ? rise(.014f + .012f * mid, .004f, torn) : 0.f;
        float crease = 0.f, zf = 0.f;
        for (int q = 0; q < 3; q++) { const float d = (q ? y - fold[q] : x - fold[0]) + (mid - .5f) * w * .004f; crease = mostf(crease, rise(w * .006f, 0.f, fabsf(d)) * (.35f + .65f * mid)); zf += .0009f * expf(-fabsf(d) / (w * .02f)); }
        const float ridge = 1.f - fabsf(decal_fbm(x + mid * w * .05f, y, w * .20f, 4, c->seed + 4u) - .5f) * 2.f, wrinkle = powf(ridge, 7.f);
        // Ink goes where it is rubbed, and all of it in the sun.
        const float worn = withinf(rise(.60f - .22f * age, .80f - .10f * age, fine * .55f + mid * .30f + broad * .2f) * (.25f + age) + crease * (.35f + .6f * age) + wrinkle * age * .5f, 0.f, 1.f);
        V3 ink = lerp(s.ink.p[k], paper, withinf(.05f + age * .22f, 0.f, 1.f));
        ink = lerp(ink, mul(paper, 1.06f), worn * .85f);
        // Damp and dirt from its rim inward, rings where water stood.
        const float stain = rise(.10f, 0.f, edge / w - (broad - .5f) * .12f) * (.3f + .7f * age), ring = expf(-powf((broad - .62f) / .012f, 2.f)) * age * .5f;
        ink = lerp(ink, mul(ink, .52f), withinf(stain * .75f + ring + rise(.58f, .85f, broad) * age * .35f, 0.f, .8f));
        ink = mul(ink, .92f + .14f * fine - .10f * wrinkle);
        ink = lerp(ink, decal_hex("#eee6d4"), lip * .85f);
        const float corner = rise(.20f, 0.f, hypotf(x - curl * w * .5f, y + h * .5f) / w) * (.4f + age);
        put_on(c, k, a, ink, .82f - .12f * (1.f - age) + .1f * fine);
        c->high.p[k] = a * (.0006f + zf + .0016f * wrinkle * (.4f + age) + .0014f * (broad - .5f) + .012f * corner * corner * w - lip * .0003f + .00015f * fine);
    }
}
