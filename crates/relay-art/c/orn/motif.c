#include "orn/in.h"

const char *const ORN_BANDS[13] = {"line", "beads", "rope", "key", "wave", "vine", "knot", "leaves", "chevron", "lozenge", "arches", "runes", "dots"};
const char *const ORN_ROUNDS[8] = {"sun", "rose", "cross", "star", "lily", "eye", "moon", "knot"};
const char *const ORN_FILLS[9] = {"filigree", "vine", "scales", "lattice", "rays", "knot", "damask", "flutes", "plain"};

#define PTS(...) (const V2[]){__VA_ARGS__}, sizeof((const V2[]){__VA_ARGS__}) / sizeof(V2)
/// The last of a list of strokes goes over what is before it.
static void raise(Strokes *out) { AT(*out, out->n - 1).over = true; }

/// One repeat of a band, its lines put behind those of `o`: across from -1 (the edge's side) to 1, along from 0 to 1. Widths are
/// shares of half the band.
static void repeat(Mem *m, const char *kind, float half, size_t k, Dice *dice, Strokes *o) {
    V2 p[32];
    if (is(kind, "beads")) ink_dot(m, o, v2(0.5f, 0.f), 0.62f);
    else if (is(kind, "dots")) ink_dot(m, o, v2(0.5f, 0.f), 0.3f);
    else if (is(kind, "rope")) {
        Stroke s = {0};
        for (int i = 0; i <= 8; i++) {
            float t = (float)i / 8.f;
            dab(m, &s, v2(t * 1.6f - 0.3f, -sinf(ORN_PI * (t - 0.5f)) * 0.86f), 0.34f * (1.f - sq(((float)i - 4.f) / 4.f) * 0.45f));
        }
        ink_push(m, o, s);
    } else if (is(kind, "key")) {
        ink_even(m, o, PTS(v2(0.f, -0.75f), v2(0.f, 0.75f), v2(0.8f, 0.75f), v2(0.8f, -0.3f), v2(0.4f, -0.3f), v2(0.4f, 0.22f)), half);
        ink_even(m, o, PTS(v2(0.f, -0.75f), v2(1.f, -0.75f)), half);
    } else if (is(kind, "wave")) {
        // A stem that rises and curls over itself.
        for (int i = 0; i <= 26; i++) {
            float t = (float)i / 26.f, a = -ORN_PI * 0.5f + t * ORN_PI * 2.6f, r = 0.76f * (1.f - t * 0.8f);
            p[i] = v2(0.6f + cosf(a) * r * 0.27f, 0.02f + sinf(a) * r);
        }
        ink_taper(m, o, p, 27, half * 1.25f, half * 0.7f);
        for (int i = 0; i <= 10; i++) { float t = (float)i / 10.f; p[i] = v2(-0.18f + t * 0.78f, 0.5f - 1.24f * sinf(t * ORN_PI / 2.f)); }
        ink_even(m, o, p, 11, half * 1.1f);
        ink_dot(m, o, v2(0.6f, 0.04f), half * 1.7f);
        ink_leaf(m, o, v2(0.2f, -0.4f), v2(0.16f, 0.8f), 0.16f, 0.1f);
    } else if (is(kind, "vine")) {
        // Drawn by hand, no turn of it is the last one again: how far its curl winds and how wide, where its leaves sit, and now
        // and then a flower stands where a curl would.
        float up = k % 2 == 0 ? 1.f : -1.f, d[6];
        for (int i = 0; i < 6; i++) d[i] = dice_roll(dice);
        float swing = d[0], wind = d[1], wide = d[2], a = d[3], b = d[4], c = d[5];
        bool flower = k % 5 == 3 || a > 0.86f;
        for (int i = 0; i <= 10; i++) { float t = (float)i / 10.f; p[i] = v2(t, -sinf(t * ORN_PI) * (0.54f + 0.18f * swing) * up); }
        ink_even(m, o, p, 11, half);
        V2 mid = v2(0.52f + 0.08f * (b - 0.5f), 0.16f * up);
        if (flower) {
            ink_taper(m, o, PTS(v2(0.30f, -0.44f * up), v2(0.44f, -0.24f * up), mid), half, half * 0.8f);
            for (int i = 0; i < 5; i++) {
                float t = (float)i / 5.f + c * 0.2f, x = cosf(t * ORN_TAU), y = sinf(t * ORN_TAU), r = 0.60f + 0.1f * wide;
                ink_leaf(m, o, v2(mid.c[0] + x * 0.14f * 0.45f, mid.c[1] + y * 0.14f), v2(mid.c[0] + x * r * 0.45f, mid.c[1] + y * r), 0.22f, 0.03f);
            }
            ink_dot(m, o, mid, half * 1.9f);
        } else {
            float turns = 1.7f + 0.8f * wind, r0 = 0.50f + 0.15f * wide;
            for (int i = 0; i <= 22; i++) {
                float t = (float)i / 22.f, e = -ORN_PI * 0.5f - t * ORN_PI * turns, r = r0 * (1.f - t * 0.78f);
                p[i] = v2(mid.c[0] + cosf(e) * r * 0.26f, mid.c[1] + sinf(e) * r * up);
            }
            ink_taper(m, o, p, 23, half, half * 0.7f);
            ink_dot(m, o, mid, half * 1.5f);
        }
        ink_leaf(m, o, v2(0.05f, 0.f), v2(0.20f + 0.09f * a, (0.70f + 0.20f * c) * up), 0.22f + 0.06f * wide, 0.12f);
        if (b > 0.25f) ink_leaf(m, o, v2(0.95f, 0.f), v2(0.83f + 0.07f * swing, (0.62f + 0.24f * wind) * up), 0.17f + 0.06f * c, -0.12f);
        if (c > 0.45f) ink_leaf(m, o, v2(0.52f, -0.56f * up), v2(0.66f + 0.1f * a, -(0.80f + 0.1f * b) * up), 0.13f, 0.05f);
    } else if (is(kind, "leaves")) {
        ink_even(m, o, PTS(v2(0.f, 0.f), v2(1.f, 0.f)), half * 0.8f);
        ink_leaf(m, o, v2(0.05f, 0.05f), v2(0.95f, 0.86f), 0.3f, 0.14f);
        ink_leaf(m, o, v2(0.05f, -0.05f), v2(0.95f, -0.86f), 0.3f, -0.14f);
    } else if (is(kind, "chevron")) ink_even(m, o, PTS(v2(0.f, -0.8f), v2(0.5f, 0.8f), v2(1.f, -0.8f)), half * 1.2f);
    else if (is(kind, "lozenge")) {
        ink_even(m, o, PTS(v2(0.f, 0.f), v2(0.5f, 0.84f), v2(1.f, 0.f), v2(0.5f, -0.84f), v2(0.f, 0.f)), half);
        ink_dot(m, o, v2(0.5f, 0.f), half * 2.f);
    } else if (is(kind, "arches")) {
        for (int side = 0; side < 2; side++) {
            for (int i = 0; i <= 7; i++) {
                float t = (float)i / 7.f, x = 0.5f * sqrtf(mostf(1.f - sq(1.f - t), 0.f)) * 0.92f;
                p[i] = v2(side ? 1.f - x - 0.04f : x + 0.04f, -0.85f + 1.6f * t);
            }
            ink_even(m, o, p, 8, half);
        }
        ink_dot(m, o, v2(0.5f, -0.05f), half * 1.8f);
        ink_leaf(m, o, v2(0.5f, -0.8f), v2(0.5f, -0.25f), half * 1.5f, 0.f);
    } else if (is(kind, "runes")) {
        float stave = 0.3f + dice_roll(dice) * 0.1f;
        ink_even(m, o, PTS(v2(stave, -0.8f), v2(stave, 0.8f)), half);
        int many = dice_roll(dice) > 0.5f ? 3 : 2;
        for (int i = 0; i < many; i++) {
            float y = floorf(dice_roll(dice) * 5.f) * 0.3f - 0.6f;
            float d = dice_roll(dice) > 0.5f ? 0.45f : -0.45f;
            float x = dice_roll(dice) > 0.3f ? 0.78f : 0.05f;
            ink_even(m, o, PTS(v2(stave, y), v2(x, withinf(y + d, -0.8f, 0.8f))), half);
        }
    } else ink_even(m, o, PTS(v2(0.f, 0.f), v2(1.f, 0.f)), half);
}

/// How long a repeat is for its width.
static float aspect(const char *kind) {
    static const struct { const char *kind; float is; } all[] = {{"beads", 1.45f}, {"dots", 1.6f}, {"rope", 0.95f}, {"key", 2.5f}, {"wave", 2.3f}, {"vine", 2.2f},
        {"leaves", 1.6f}, {"chevron", 1.5f}, {"lozenge", 1.7f}, {"arches", 1.35f}, {"runes", 1.5f}, {"knot", 3.2f}};
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) if (is(kind, all[i].kind)) return all[i].is;
    return 1.f;
}

/// A line walked evenly, to lay a band along.
typedef struct { V2s at; bool shut; size_t fine; float r; } Laid;
static V2 step_of(const Laid *l, int64_t k) {
    int64_t n = (int64_t)l->at.n;
    if (l->shut) { k %= n; if (k < 0) k += n; } else k = k < 0 ? 0 : k > n - 1 ? n - 1 : k;
    return AT(l->at, k);
}
/// `s` along it, 0 to 1, and `t` across.
static V2 on(const Laid *l, float s, float t) {
    float x = s * (float)l->fine, i = floorf(x);
    int64_t k = whole((double)i);
    // The way across from a little farther off, so a corner bends it and does not break it.
    V2 d = unit2(sub2(step_of(l, k + 4), step_of(l, k - 3)));
    return add2(lerp2(step_of(l, k), step_of(l, k + 1), x - i), mul2(left2(d), t * l->r));
}

/// Three strands over and under each other.
static void plait(Mem *m, const Laid *l, float count, float half, float r, size_t fine, Strokes *out) {
    float w = mostf(r * 0.2f, half * 1.2f), step = 1.f / (count * 24.f);
    size_t n = least_n(at_f(1.f / step), fine * 4);
    Strokes over = {0};
    for (int k = 0; k < 3; k++) {
        // Over where it goes up through another, under where it goes down.
        float past = (float)k / 3.f;
        bool was = cosf(ORN_TAU * (0.f * count + past)) > 0.f;
        Stroke run = {0};
        for (size_t i = 0; i <= n; i++) {
            float s = (float)i / (float)n, a = ORN_TAU * (s * count + past);
            Dab d = {on(l, s, sinf(a) * (1.f - w / r)), w};
            PUSH(m, run.at, d);
            bool up = cosf(a) > 0.f;
            if (up == was && i != n) continue;
            run.over = was;
            ink_push(m, was ? &over : out, run);
            run = (Stroke){0};
            PUSH(m, run.at, d);
            was = up;
        }
    }
    for (size_t i = 0; i < over.n; i++) ink_push(m, out, over.p[i]);
}

void motif_band(Mem *mem, const char *kind, V2s line, bool shut, float wide, float half, uint32_t seed, Strokes *out) {
    float r = wide / 2.f, all = line2_long(line, shut);
    // Narrower than a quarter of the lines it is drawn with it is no band, and next to nothing wide it would be repeated without end.
    if (!line.n || all < wide || !(wide >= half * 0.25f)) return;
    size_t fine = within_n(at_f(ceilf(all / mostf(r * 0.12f, half * 0.8f))), 16, 60000);
    Mem own;
    mem_open(&own);
    Laid l = {line2_walk(&own, line, shut, fine), shut, fine, r};
    if (is(kind, "line")) {
        Stroke s = {0};
        SIZED(mem, s.at, fine + 1);
        for (size_t i = 0; i <= fine; i++) s.at.p[i] = (Dab){on(&l, (float)i / (float)fine, 0.f), half};
        ink_push(mem, out, s);
        mem_close(&own);
        return;
    }
    float count = mostf(roundf(all / (wide * aspect(kind))), 1.f);
    if (is(kind, "vine")) count = mostf(roundf(count / 2.f), 1.f) * 2.f;
    if (is(kind, "knot")) { plait(mem, &l, count, half, r, fine, out); mem_close(&own); return; }
    Dice dice = dice_new(seed);
    // It draws together and out again as it goes, a little, and comes out even at both ends.
    float sway = (is(kind, "vine") || is(kind, "leaves") || is(kind, "wave")) && count > 3.f ? 0.13f : 0.f, waves = mostf(roundf(count / 6.f), 1.f);
    Strokes one = {0};
    for (size_t k = 0, many = at_f(count); k < many; k++) {
        one.n = 0;
        repeat(&own, kind, half / r, k, &dice, &one);
        for (size_t s = 0; s < one.n; s++) {
            Dabs was = one.p[s].at;
            Stroke to = {.over = one.p[s].over};
            for (size_t i = 0; i < was.n; i++) {
                // Long lines go along the bend.
                Dab a = was.p[i], b = i + 1 < was.n ? was.p[i + 1] : a;
                size_t n = i + 1 < was.n ? at_f(mostf(ceilf(fabsf(b.p.c[0] - a.p.c[0]) * all / count / (r * 0.3f)), 1.f)) : 1;
                for (size_t j = 0; j < n; j++) {
                    float t = (float)j / (float)n;
                    Dab d = i + 1 < was.n ? (Dab){lerp2(a.p, b.p, t), a.r + (b.r - a.r) * t} : a;
                    float x = ((float)k + d.p.c[0]) / count;
                    x = x + sway * (1.f / waves) / ORN_TAU * sinf(x * waves * ORN_TAU);
                    dab(mem, &to, on(&l, x, d.p.c[1]), d.r * r);
                }
            }
            ink_push(mem, out, to);
        }
    }
    mem_close(&own);
}

// ---- medallions
typedef struct { V2 c; float r; } Disc;
static V2 at(const Disc *d, float a, float x) { return add2(d->c, mul2(way2(a), d->r * x)); }
static V2 off(const Disc *d, float x, float y) { return add2(d->c, v2(x * d->r, y * d->r)); }
static void ring(Mem *m, const Disc *d, float r, float w, float half, Strokes *out) {
    size_t n = at_f(sqrtf(r / half) * 14.f) + 24;
    Stroke s = {0};
    for (size_t i = 0; i <= n; i++) dab(m, &s, add2(d->c, mul2(way2((float)i / (float)n * ORN_TAU), r)), w);
    ink_push(m, out, s);
}

void motif_round(Mem *m, const char *kind, V2 c, float r, float half, Strokes *out) {
    const float up = ORN_PI / 2.f;
    Disc d = {c, r};
    V2 p[32];
    if (is(kind, "sun")) {
        ring(m, &d, r * 0.34f, half * 1.2f, half, out);
        ink_dot(m, out, c, r * 0.2f);
        for (int k = 0; k < 16; k++) {
            float a = up + (float)k / 16.f * ORN_TAU;
            if (k % 2 == 0) { ink_taper(m, out, PTS(at(&d, a, 0.42f), at(&d, a, 1.f)), r * 0.055f, half * 0.4f); continue; }
            for (int i = 0; i <= 14; i++) { float t = (float)i / 14.f; p[i] = at(&d, a + sinf(t * ORN_TAU * 1.1f) * 0.07f * (1.f - t * 0.5f), 0.42f + 0.46f * t); }
            ink_taper(m, out, p, 15, r * 0.045f, half * 0.4f);
        }
    } else if (is(kind, "rose")) {
        ring(m, &d, r * 0.16f, half, half, out);
        ink_dot(m, out, c, r * 0.09f);
        static const struct { int n; float a, from, to, w; } rows[3] = {{6, 0.f, 0.2f, 0.58f, 0.13f}, {6, 0.5f, 0.42f, 0.88f, 0.15f}, {12, 0.25f, 0.8f, 1.f, 0.045f}};
        for (int j = 0; j < 3; j++) for (int k = 0; k < rows[j].n; k++) {
            float a = up + ((float)k + rows[j].a) / (float)rows[j].n * ORN_TAU;
            ink_leaf(m, out, at(&d, a, rows[j].from), at(&d, a, rows[j].to), r * rows[j].w, 0.f);
        }
    } else if (is(kind, "cross")) {
        for (int k = 0; k < 4; k++) {
            float a = up + (float)k / 4.f * ORN_TAU, e = a + ORN_PI / 4.f;
            ink_taper(m, out, PTS(at(&d, a, 0.16f), at(&d, a, 0.8f)), r * 0.06f, r * 0.13f);
            ink_taper(m, out, PTS(at(&d, a - 0.2f, 0.86f), at(&d, a, 0.97f), at(&d, a + 0.2f, 0.86f)), half, half);
            ink_leaf(m, out, at(&d, e, 0.2f), at(&d, e, 0.62f), r * 0.07f, 0.f);
        }
        ring(m, &d, r * 0.52f, half, half, out);
        ink_dot(m, out, c, r * 0.12f);
    } else if (is(kind, "star")) {
        for (int j = 0; j < 2; j++) {
            for (int k = 0; k <= 4; k++) p[k] = at(&d, up + ((float)k * 2.f + (float)j) / 8.f * ORN_TAU, 0.96f);
            ink_even(m, out, p, 5, half * 1.3f);
            if (j) raise(out);
        }
        ring(m, &d, r * 0.4f, half, half, out);
        ink_dot(m, out, c, r * 0.14f);
        for (int k = 0; k < 8; k++) { float a = up + (float)k / 8.f * ORN_TAU; ink_leaf(m, out, at(&d, a, 0.44f), at(&d, a, 0.8f), r * 0.06f, 0.f); }
    } else if (is(kind, "lily")) {
        ink_leaf(m, out, off(&d, 0.f, -0.3f), off(&d, 0.f, 1.f), r * 0.24f, 0.f);
        for (float s = -1.f; s < 2.f; s += 2.f) {
            Stroke l = {0};
            for (int i = 0; i <= 18; i++) {
                float t = (float)i / 18.f, a = ORN_PI * (1.f - t * 1.55f);
                dab(m, &l, off(&d, s * (0.42f + cosf(a) * 0.34f * (1.f - t * 0.2f)), 0.12f + sinf(a) * 0.62f * (1.f - t * 0.35f)), r * 0.11f * (1.f - t * 0.62f));
            }
            ink_push(m, out, l);
            for (int i = 0; i <= 8; i++) { float t = (float)i / 8.f; p[i] = off(&d, s * (0.05f + 0.42f * t * t), -0.38f - 0.42f * t + 0.16f * t * t); }
            ink_taper(m, out, p, 9, r * 0.08f, half * 0.7f);
        }
        ink_even(m, out, PTS(off(&d, -0.36f, -0.3f), off(&d, 0.36f, -0.3f)), r * 0.06f);
        ink_leaf(m, out, off(&d, 0.f, -0.36f), off(&d, 0.f, -1.f), r * 0.1f, 0.f);
    } else if (is(kind, "eye")) {
        for (float s = 1.f; s > -2.f; s -= 2.f) {
            for (int i = 0; i <= 20; i++) { float t = (float)i / 10.f - 1.f; p[i] = add2(c, v2(t * r * 0.8f, s * (1.f - t * t) * r * 0.42f)); }
            ink_even(m, out, p, 21, half * 1.2f);
        }
        ring(m, &d, r * 0.24f, half * 1.2f, half, out);
        ink_dot(m, out, c, r * 0.12f);
        for (int k = 0; k < 9; k++) {
            float a = up + ((float)k - 4.f) * 0.27f;
            ink_taper(m, out, PTS(at(&d, a, 0.56f - fabsf((float)k - 4.f) * 0.012f), at(&d, a, 1.f)), r * 0.035f, half * 0.4f);
        }
        for (int k = 0; k < 5; k++) { float a = -up + ((float)k - 2.f) * 0.3f; ink_taper(m, out, PTS(at(&d, a, 0.54f), at(&d, a, 0.84f)), r * 0.03f, half * 0.4f); }
    } else if (is(kind, "moon")) {
        Stroke l = {0};
        for (int i = 0; i <= 24; i++) {
            float t = (float)i / 24.f, a = 0.75f + t * (ORN_TAU - 1.5f);
            dab(m, &l, add2(c, mul2(way2(a), r * 0.62f)), mostf(r * 0.2f * (1.f - sq(2.f * t - 1.f)), half * 0.4f));
        }
        ink_push(m, out, l);
        ring(m, &d, r * 0.95f, half, half, out);
        ink_dot(m, out, add2(c, v2(r * 0.32f, 0.f)), r * 0.1f);
    } else {
        // A ring of loops, each over the one before it.
        for (int k = 0; k < 8; k++) {
            float a = up + (float)k / 8.f * ORN_TAU;
            V2 q = at(&d, a, 0.58f);
            for (int i = 0; i <= 20; i++) p[i] = add2(q, mul2(way2(a + ORN_PI + (float)i / 20.f * ORN_TAU), r * 0.36f));
            ink_even(m, out, p, 21, half * 1.1f);
            raise(out);
        }
        ring(m, &d, r * 0.14f, half, half, out);
        ink_dot(m, out, c, half * 1.6f);
    }
}

// ---- over a whole panel; what is outside is taken away after
/// A stem of a damask's frame: how far out it is at `t` of its height.
static float frame(float t) {
    float k = powf(fabsf(cosf(t * ORN_PI)), 1.6f);
    return 0.5f - 0.48f * k * (t > 0.5f ? 1.f : 0.f) - 0.48f * k * (t <= 0.5f ? 1.f : 0.f);
}

void motif_over(Mem *m, const char *kind, const Panel *panel, float size, float half, V2 from, Strokes *out) {
    float mid = panel_mid(panel), low = panel->lo.c[1], w = panel->hi.c[0] - panel->lo.c[0], h = panel->hi.c[1] - low;
    // On a ring the repeats meet at its seam.
    float s = panel->ring ? w / mostf(roundf(w / size), 1.f) : size;
    V2 p[16];
    if (is(kind, "scales")) {
        int64_t nx = (int64_t)int_f(w / s / 2.f) + 2, ny = (int64_t)int_f(h / (s * 0.55f)) + 2;
        for (int64_t j = 0; j <= ny; j++) for (int64_t i = -nx; i <= nx; i++) {
            V2 c = v2(mid + ((float)i + 0.5f * (float)(j % 2)) * s, low + (float)j * s * 0.55f);
            for (int k = 0; k <= 12; k++) { float a = ORN_PI + (float)k / 12.f * ORN_PI; p[k] = add2(c, v2(cosf(a) * s * 0.5f, sinf(a) * s * 0.56f)); }
            ink_even(m, out, p, 13, half);
            ink_taper(m, out, PTS(add2(c, v2(0.f, -s * 0.42f)), add2(c, v2(0.f, -s * 0.12f))), half * 0.8f, half * 0.3f);
        }
    } else if (is(kind, "lattice")) {
        int64_t nx = (int64_t)int_f(w / s / 2.f) + 2, ny = (int64_t)int_f(h / s) + 2;
        for (int64_t j = 0; j <= ny; j++) for (int64_t i = -nx; i <= nx; i++) {
            V2 c = v2(mid + (float)i * s, low + (float)j * s);
            ink_even(m, out, PTS(add2(c, v2(-s / 2.f, 0.f)), add2(c, v2(0.f, s / 2.f)), add2(c, v2(s / 2.f, 0.f))), half);
            ink_even(m, out, PTS(add2(c, v2(-s / 2.f, 0.f)), add2(c, v2(0.f, -s / 2.f)), add2(c, v2(s / 2.f, 0.f))), half);
            for (int k = 0; k < 4; k++) ink_leaf(m, out, c, add2(c, mul2(way2(ORN_PI / 4.f * (float)(2 * k + 1)), s * 0.2f)), half * 1.5f, 0.f);
            ink_dot(m, out, add2(c, v2(s / 2.f, 0.f)), half * 2.f);
        }
    } else if (is(kind, "rays")) {
        float far = hypotf(w, h);
        size_t n = at_f(mostf(roundf(ORN_TAU * 0.3f * leastf(w, h) / size), 4.f) * 4.f);
        for (size_t k = 0; k < n; k++) {
            float a = ORN_PI / 2.f + (float)k / (float)n * ORN_TAU, l = k % 2 == 0 ? far : far * 0.4f;
            ink_taper(m, out, PTS(add2(from, mul2(way2(a), size * 0.5f)), add2(from, mul2(way2(a), l))), half * 0.6f, half * (k % 2 == 0 ? 2.4f : 0.5f));
        }
    } else if (is(kind, "knot")) {
        // Bands that cross at right angles, each over one and under the next.
        int64_t nx = (int64_t)int_f(w / s) + 2, ny = (int64_t)int_f(h / s) + 2;
        float t = mostf(s * 0.13f, half * 1.4f), q = s * 0.25f;
        for (int lift = 0; lift < 2; lift++) for (int64_t j = -ny; j <= ny; j++) for (int64_t i = -nx; i <= nx; i++) {
            if ((i + j) % 2 != 0) continue;
            V2 c = v2(mid + (float)i * s * 0.5f, (low + panel->hi.c[1]) / 2.f + (float)j * s * 0.5f);
            bool up = ((i + j) / 2 + j) % 2 == 0;
            // The one over goes up to the right where `up`, the one under it down.
            float y = up == (lift == 1) ? q : -q;
            ink_even(m, out, PTS(add2(c, v2(-q, -y)), add2(c, v2(q, y))), t);
            if (lift) raise(out);
        }
    } else if (is(kind, "damask")) {
        int64_t nx = (int64_t)int_f(w / s / 2.f) + 2, ny = (int64_t)int_f(h / (s * 0.75f)) + 2;
        for (int64_t j = 0; j <= ny; j++) for (int64_t i = -nx; i <= nx; i++) {
            V2 c = v2(mid + ((float)i + 0.5f * (float)(j % 2)) * s, low + (float)j * s * 0.75f);
            motif_round(m, "lily", add2(c, v2(0.f, s * 0.02f)), s * 0.27f, half, out);
            for (float x = -1.f; x < 2.f; x += 2.f) {
                // A frame of leaves round each, one stem for two.
                for (int k = 0; k <= 12; k++) { float t = (float)k / 12.f; p[k] = add2(c, v2(x * s * frame(t), s * (t - 0.5f) * 0.98f)); }
                ink_even(m, out, p, 13, half);
                ink_leaf(m, out, add2(c, v2(x * s * 0.42f, s * 0.2f)), add2(c, v2(x * s * 0.2f, s * 0.36f)), half * 2.6f, 0.15f * x);
                ink_leaf(m, out, add2(c, v2(x * s * 0.42f, -s * 0.2f)), add2(c, v2(x * s * 0.2f, -s * 0.36f)), half * 2.6f, -0.15f * x);
            }
        }
    } else if (is(kind, "flutes")) {
        int64_t n = (int64_t)int_f(w / s / 2.f) + 2;
        for (int64_t i = -n; i <= n; i++) { float x = mid + (float)i * s; ink_even(m, out, PTS(v2(x, low - s), v2(x, panel->hi.c[1] + s)), half); }
    }
}
