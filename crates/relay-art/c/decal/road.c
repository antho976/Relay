// Marks for whoever drives: paint on the road, lines that go on, the faces of signs.
#include "decal/in.h"

static void loop_of(Canvas *c, Loops2 *l, const float (*p)[2], size_t n, float x, float y, float bx, float by) { Loop2 q = {0}; for (size_t i = 0; i < n; i++) PUSH(c->m, q, ((V2){{x + p[i][0] * bx, y + p[i][1] * by}})); PUSH(c->m, *l, q); }
static void bar(Canvas *c, Loops2 *l, float x0, float y0, float x1, float y1) { const float P[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; loop_of(c, l, P, 4, 0.f, 0.f, 1.f, 1.f); }
static void disc2(Canvas *c, Loops2 *l, float x, float y, float r, int n, float turn_) { Loop2 q = {0}; for (int i = 0; i < n; i++) { const float a = turn_ + TAU * (float)i / (float)n; PUSH(c->m, q, ((V2){{x + cosf(a) * r, y + sinf(a) * r}})); } PUSH(c->m, *l, q); }

/// Thick paint with glass in it on asphalt: it wears from the stones' tops, cracks, and goes grey where wheels run.
static void road_paint(Canvas *c, const Field2 *a, bool runs) {
    const V3 col = dye(c, "#d8d5ca");
    const float w = c->wide, age = (float)c->ask->age, all = (float)c->h * c->px;
    const Field2 off = decal_edge(c, a);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        if (off.p[k] > .02f) continue;
        const float x = at_x(c, i), y = at_y(c, j);
#define PATTERN(size, oct, seed_) (runs ? decal_round(c, x, y, size, 1.f, oct, c->seed + seed_) : decal_fbm(x, y, size, oct, c->seed + seed_))
        const float stone = PATTERN(.012f, 3, 1u), mid = PATTERN(.09f, 5, 2u), broad = PATTERN(.55f, 4, 3u);
        const float ridge = fabsf(PATTERN(.24f, 5, 4u) - .5f), crack = rise(.012f, .004f, ridge) * rise(.35f, .65f, broad + age * .3f);
        const float edge = covers(c, off.p[k] + (stone - .5f) * .010f);
        const float gone = rise(.80f - .50f * age, .98f - .42f * age, stone * .55f + mid * .42f + broad * .20f);
        const float there = edge * (1.f - gone * .96f) * (1.f - .9f * crack);
        const float dirt = withinf(.10f + age * .45f * mid + .25f * rise(.55f, .85f, broad), 0.f, .75f);
        put_on(c, k, there, mul(lerp(col, decal_hex("#4d4a45"), dirt), .86f + .22f * stone), .62f + .2f * dirt);
        c->high.p[k] = there * (.0016f + .0008f * stone);
#undef PATTERN
    }
    (void)w; (void)all;
}
void decal_road(Canvas *c) {
    static const char *const TURNS[] = {"straight", "left", "right", "ahead or left", "ahead or right", "turn back"};
    const char *what = c->ask->text.n ? "text" : c->ask->like && strcmp(c->ask->like, "arrows") ? c->ask->like : TURNS[c->nth % 6];
    const float w = c->wide * .94f, h = c->tall * .96f;
    Loops2 l = {0};
    if (!strcmp(what, "text")) {
        const char *t = c->ask->text.n ? AT(c->ask->text, c->nth % c->ask->text.n) : "SLOW";
        // Drawn out along the road, to be read from a seat.
        decal_line_in(c, t, strlen(t), false, 0.f, -h * .46f, h * .92f, w * .96f, &l);
    } else if (!strcmp(what, "crossing")) {
        const int n = 5;
        for (int i = 0; i < n; i++) { const float x = w * (-.5f + ((float)i + .25f) / (float)n); bar(c, &l, x, -h * .5f, x + w * .5f / (float)n, h * .5f); }
    } else if (!strcmp(what, "give way")) {
        for (int i = 0; i < 4; i++) { static const float T3[][2] = {{-.42f, .5f}, {0.f, -.5f}, {.42f, .5f}}; loop_of(c, &l, T3, 3, w * (-.375f + .25f * (float)i), 0.f, w * .25f, h * .96f); }
    } else if (!strcmp(what, "bicycle")) {
        // Two wheels, a frame, a bar.
        Strokes s = {0};
        const float r = h * .20f, t = h * .024f, y = -h * .20f, x0 = -w * .27f, x1 = w * .27f;
        for (int k = 0; k < 2; k++) for (int i = 0; i < 40; i++) { const float a = TAU * (float)i / 40.f, b = TAU * (float)(i + 1) / 40.f, x = k ? x1 : x0; PUSH(c->m, s, ((Stroke){x + cosf(a) * r, y + sinf(a) * r, x + cosf(b) * r, y + sinf(b) * r, t, t})); }
        const float P[][4] = {{x0, y, -w * .10f, h * .17f}, {x0, y, 0.f, y}, {0.f, y, -w * .10f, h * .17f}, {0.f, y, w * .19f, h * .17f}, {-w * .10f, h * .17f, w * .19f, h * .17f}, {x1, y, w * .17f, h * .29f}, {w * .17f, h * .29f, w * .29f, h * .29f}, {-w * .10f, h * .17f, -w * .12f, h * .25f}, {-w * .17f, h * .25f, -w * .06f, h * .25f}};
        for (size_t i = 0; i < sizeof P / sizeof *P; i++) PUSH(c->m, s, ((Stroke){P[i][0], P[i][1], P[i][2], P[i][3], t, t}));
        const Field2 off = decal_near(c, &s, h * .05f, NULL);
        Field2 a = decal_none(c, 0.f);
        for (size_t i = 0; i < a.n; i++) a.p[i] = covers(c, off.p[i]);
        road_paint(c, &a, false);
        return;
    } else {
        const bool left = strstr(what, "left") != NULL, ahead = !strncmp(what, "ahead", 5) || !strcmp(what, "straight"), back = !strcmp(what, "turn back"), side = !strcmp(what, "left") || !strcmp(what, "right") || !strncmp(what, "ahead", 5);
        const float m_ = left ? -1.f : 1.f, t = w * .085f, x = side ? -m_ * w * .16f : back ? w * .22f : 0.f;
        static const float TIP[][2] = {{-1.f, 0.f}, {0.f, 1.f}, {1.f, 0.f}};
        if (ahead) { bar(c, &l, x - t, -h * .49f, x + t, h * .20f); loop_of(c, &l, TIP, 3, x, h * .18f, w * .235f, h * .31f); }
        if (side) {
            const float y = ahead ? -h * .08f : h * .16f, up = h * .075f, ex = m_ * w * .16f;
            if (!ahead) bar(c, &l, x - t, -h * .49f, x + t, y + up);
            // The arm and its head, longer along the road than across.
            const float A[4][2] = {{x, y - up}, {ex, y - up + h * .03f}, {ex, y + up + h * .03f}, {x, y + up}};
            loop_of(c, &l, A, 4, 0.f, 0.f, 1.f, 1.f);
            const float H[3][2] = {{ex, y - h * .115f}, {ex + m_ * w * .32f, y + h * .045f}, {ex, y + h * .195f}};
            loop_of(c, &l, H, 3, 0.f, 0.f, 1.f, 1.f);
        }
        if (back) {
            bar(c, &l, x - t, -h * .49f, x + t, h * .24f);
            Loop2 q = {0};
            for (int i = 0; i <= 24; i++) { const float a = 3.14159265f * (float)i / 24.f; PUSH(c->m, q, ((V2){{cosf(a) * (x + t), h * .24f + sinf(a) * h * .20f}})); }
            for (int i = 24; i >= 0; i--) { const float a = 3.14159265f * (float)i / 24.f; PUSH(c->m, q, ((V2){{cosf(a) * (x - t), h * .24f + sinf(a) * h * .11f}})); }
            PUSH(c->m, l, q);
            bar(c, &l, -x - t, h * .02f, -x + t, h * .24f);
            static const float DOWN[][2] = {{-1.f, 0.f}, {1.f, 0.f}, {0.f, -1.f}};
            loop_of(c, &l, DOWN, 3, -x, h * .03f, w * .235f, h * .30f);
        }
        // Each of its pieces goes round one way, or two of them would take each other out.
        for (size_t i = 0; i < l.n; i++) { Loop2 *q = &l.p[i]; float s = 0.f; for (size_t k = 0; k < q->n; k++) { const V2 a = q->p[k], b = q->p[(k + 1) % q->n]; s += a.c[0] * b.c[1] - b.c[0] * a.c[1]; } if (s < 0.f) for (size_t k = 0; k < q->n / 2; k++) { const V2 z = q->p[k]; q->p[k] = q->p[q->n - 1 - k]; q->p[q->n - 1 - k] = z; } }
    }
    Field2 a = decal_none(c, 0.f);
    decal_fill(c, &l, &a);
    road_paint(c, &a, false);
}
void decal_line(Canvas *c) {
    const float w = c->wide, all = (float)c->h * c->px;
    const bool hazard = like(c, "hazard");
    Loops2 l = {0};
    if (like(c, "double")) { bar(c, &l, -w * .40f, -all, -w * .14f, all); bar(c, &l, w * .14f, -all, w * .40f, all); }
    else if (like(c, "dashed")) bar(c, &l, -w * .40f, -all * .30f, w * .40f, all * .30f);
    else bar(c, &l, -w * .40f, -all, w * .40f, all);
    Field2 a = decal_none(c, 0.f);
    decal_fill(c, &l, &a);
    road_paint(c, &a, true);
    if (!hazard) return;
    const V3 yellow = c->ask->colored ? dye(c, "#d9a514") : decal_hex("#d9a514"), black = decal_hex("#1a1917");
    const float step_ = all / floorf(all / (w * 1.0f) + .5f);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float v = (at_y(c, j) + at_x(c, i)) / step_ + 8.f, f = fabsf(v - floorf(v) - .5f) * 2.f, on = withinf((f - .5f) * step_ * .5f / c->px + .5f, 0.f, 1.f), was = dot(c->color.p[k], v3(.33f, .33f, .33f)) / .62f;
        c->color.p[k] = mul(lerp(yellow, black, on), withinf(was, .35f, 1.15f));
    }
}

// ---- signs
static void ink2(Canvas *c, const Loops2 *l, V3 col, Field2 *there) { Field2 a = decal_none(c, 0.f); decal_fill(c, l, &a); for (size_t i = 0; i < a.n; i++) if (a.p[i] > 0.f) { c->color.p[i] = lerp(c->color.p[i], col, a.p[i]); if (there) there->p[i] = mostf(there->p[i], a.p[i]); } }
static void corners(Canvas *c, Loops2 *l, const float (*p)[2], size_t n, float by, float r) {
    // The corners of a sign are round.
    Loop2 q = {0};
    for (size_t i = 0; i < n; i++) {
        const float *a = p[(i + n - 1) % n], *b = p[i], *d = p[(i + 1) % n], la = hypotf(a[0] - b[0], a[1] - b[1]), ld = hypotf(d[0] - b[0], d[1] - b[1]);
        for (int k = 0; k <= 6; k++) { const float t = (float)k / 6.f, u = 1.f - t, x0 = b[0] + (a[0] - b[0]) / la * r, y0 = b[1] + (a[1] - b[1]) / la * r, x1 = b[0] + (d[0] - b[0]) / ld * r, y1 = b[1] + (d[1] - b[1]) / ld * r; PUSH(c->m, q, ((V2){{(u * u * x0 + 2.f * u * t * b[0] + t * t * x1) * by, (u * u * y0 + 2.f * u * t * b[1] + t * t * y1) * by}})); }
    }
    PUSH(c->m, *l, q);
}
void decal_sign(Canvas *c) {
    static const char *const ALL[] = {"stop", "yield", "no entry", "speed", "warning", "bend", "one way", "parking"};
    const char *what = ALL[c->nth % 8];
    for (size_t i = 0; i < 8; i++) if (like(c, ALL[i])) what = ALL[i];
    const float R = leastf(c->wide, c->tall) * .465f, age = (float)c->ask->age;
    const V3 red = decal_hex("#b3151b"), white = decal_hex("#e9e8e2"), black = decal_hex("#161616"), blue = decal_hex("#16479c"), yellow = decal_hex("#efb810");
    const char *t = c->ask->text.n ? AT(c->ask->text, c->nth % c->ask->text.n) : NULL;
    Field2 there = decal_none(c, 0.f);
#define SHAPE(col, first, ...) do { Loops2 l_ = {0}; __VA_ARGS__; ink2(c, &l_, col, first ? &there : NULL); } while (0)
    static const float TRI[][2] = {{-1.f, -.78f}, {1.f, -.78f}, {0.f, .954f}}, FLAT[][2] = {{-1.f, .78f}, {0.f, -.954f}, {1.f, .78f}}, SQUARE[][2] = {{-.9f, -.9f}, {.9f, -.9f}, {.9f, .9f}, {-.9f, .9f}}, DIAMOND[][2] = {{-1.f, 0.f}, {0.f, -1.f}, {1.f, 0.f}, {0.f, 1.f}};
#define WORD(col, y, size, most_) do { Loops2 l_ = {0}; decal_line_in(c, t, strlen(t), false, 0.f, (y) - (size) * .5f, size, most_, &l_); ink2(c, &l_, col, NULL); } while (0)
    if (!strcmp(what, "stop")) { if (!t) t = "STOP"; SHAPE(white, true, disc2(c, &l_, 0.f, 0.f, R, 8, TAU / 16.f)); SHAPE(red, false, disc2(c, &l_, 0.f, 0.f, R * .935f, 8, TAU / 16.f)); WORD(white, 0.f, R * .66f, R * 1.56f); }
    else if (!strcmp(what, "yield")) { SHAPE(red, true, corners(c, &l_, FLAT, 3, R, .20f)); SHAPE(white, false, corners(c, &l_, FLAT, 3, R * .66f, .12f)); if (t) WORD(black, R * .17f, R * .22f, R * .9f); }
    else if (!strcmp(what, "no entry")) { SHAPE(white, true, disc2(c, &l_, 0.f, 0.f, R, 96, 0.f)); SHAPE(red, false, disc2(c, &l_, 0.f, 0.f, R * .955f, 96, 0.f)); SHAPE(white, false, bar(c, &l_, -R * .68f, -R * .15f, R * .68f, R * .15f)); }
    else if (!strcmp(what, "speed")) { if (!t) t = "50"; SHAPE(red, true, disc2(c, &l_, 0.f, 0.f, R, 96, 0.f)); SHAPE(white, false, disc2(c, &l_, 0.f, 0.f, R * .77f, 96, 0.f)); WORD(black, 0.f, R * .74f, R * 1.22f); }
    else if (!strcmp(what, "warning")) { SHAPE(red, true, corners(c, &l_, TRI, 3, R, .20f)); SHAPE(white, false, corners(c, &l_, TRI, 3, R * .72f, .12f)); if (t) WORD(black, -R * .2f, R * .5f, R * .7f); else { static const float MARK2[][2] = {{-.085f, .36f}, {-.045f, -.18f}, {.045f, -.18f}, {.085f, .36f}}; SHAPE(black, false, loop_of(c, &l_, MARK2, 4, 0.f, R * .06f, R, R)); SHAPE(black, false, disc2(c, &l_, 0.f, -R * .32f, R * .085f, 32, 0.f)); } }
    else if (!strcmp(what, "bend")) {
        SHAPE(yellow, true, corners(c, &l_, DIAMOND, 4, R, .16f)); SHAPE(black, false, corners(c, &l_, DIAMOND, 4, R * .93f, .14f)); SHAPE(yellow, false, corners(c, &l_, DIAMOND, 4, R * .89f, .13f));
        static const float WAY[][2] = {{-.20f, -.48f}, {-.06f, -.48f}, {-.06f, -.02f}, {.20f, .16f}, {.20f, .30f}, {.34f, .30f}, {.13f, .58f}, {-.08f, .30f}, {.06f, .30f}, {.06f, .24f}, {-.20f, .06f}};
        SHAPE(black, false, loop_of(c, &l_, WAY, 11, 0.f, 0.f, R, R));
    } else if (!strcmp(what, "one way")) { SHAPE(blue, true, disc2(c, &l_, 0.f, 0.f, R, 96, 0.f)); static const float WAY[][2] = {{-.13f, -.62f}, {.13f, -.62f}, {.13f, .16f}, {.42f, .16f}, {0.f, .68f}, {-.42f, .16f}, {-.13f, .16f}}; SHAPE(white, false, loop_of(c, &l_, WAY, 7, 0.f, 0.f, R, R)); }
    else { if (!t) t = "P"; SHAPE(white, true, corners(c, &l_, SQUARE, 4, R, .16f)); SHAPE(blue, false, corners(c, &l_, SQUARE, 4, R * .94f, .14f)); WORD(white, 0.f, R * 1.1f, R * 1.4f); }
#undef SHAPE
#undef WORD
    // Enamelled sheet that has stood outside: chalky, scratched, rusting from its rim and its two bolts, streaked under them.
    const Field2 off = decal_edge(c, &there);
    const float bolt[2] = {R * .52f, -R * .50f};
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float a = there.p[k];
        if (a <= 0.f) continue;
        const float x = at_x(c, i), y = at_y(c, j), fine = decal_fbm(x, y, R * .035f, 4, c->seed + 1u), mid = decal_fbm(x, y, R * .30f, 5, c->seed + 2u), streak = decal_fbm(x, y * .07f, R * .05f, 4, c->seed + 3u), in = -off.p[k] / R;
        V3 col = c->color.p[k];
        float rough = .30f + .35f * age + .1f * fine, z = .0006f, rust = rise(.09f * age * (.4f + 1.4f * mid), 0.f, in) * rise(.30f, .55f, fine + mid * .3f);
        col = lerp(col, mul(lerp(col, white, .30f), .92f), age * .75f * (.5f + .5f * mid));
        for (int q = 0; q < 2; q++) {
            const float d = hypotf(x, y - bolt[q]) / R;
            rust = mostf(rust, rise(.085f + .10f * age * mid, .05f, d) * age * 1.4f * rise(.25f, .5f, fine + .2f));
            const float under = bolt[q] - y;
            if (under > 0.f) rust = mostf(rust, expf(-powf(x / R / .055f, 2.f)) * expf(-under / R / .55f) * streak * age * 1.3f);
            if (d < .046f) { const float up = sqrtf(mostf(1.f - d * d / (.046f * .046f), 0.f)); col = lerp(decal_hex("#8b8780"), decal_hex("#6b4a34"), age * fine); z = .0006f + R * .022f * up; rough = .5f; rust *= .5f; }
            col = mul(col, 1.f - .35f * expf(-mostf(d - .046f, 0.f) / .02f) * (d > .046f));
        }
        const float scratch = rise(.86f, .93f, decal_fbm(x * 1.f + y * .8f, (y - x * .5f) * .035f, R * .03f, 2, c->seed + 5u)) * rise(.52f, .7f, mid) * age;
        col = lerp(col, decal_hex("#a19c94"), scratch * .8f);
        rust = withinf(rust, 0.f, 1.f);
        col = lerp(col, mul(lerp(decal_hex("#6e3416"), decal_hex("#a35a24"), fine), .75f + .4f * mid), rust * .92f);
        col = lerp(col, decal_hex("#3b352c"), withinf(age * .55f * rise(.45f, .85f, streak * .7f + mid * .4f), 0.f, .45f));
        c->there.p[k] = a;
        c->color.p[k] = col;
        c->rough.p[k] = mixf(rough, .92f, rust);
        c->high.p[k] = z + .0006f * rust * fine - .0002f * scratch;
    }
}
