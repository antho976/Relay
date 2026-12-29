// A ray: a disc whose sides are its wings, with three rows of bones a side for a wave to run along, a whip of a tail, and on a manta two lobes before its mouth.
#include "fish/work.h"

typedef struct { float s, le, te, up, low; } Rib;           // from the middle (0) to a wing's tip (1): where it begins and ends; how high and how deep it is there
static const Rib STING[] = {{0.f, 0.f, 0.830f, 0.074f, 0.046f}, {0.10f, 0.012f, 0.845f, 0.066f, 0.043f}, {0.22f, 0.050f, 0.850f, 0.046f, 0.034f}, {0.40f, 0.135f, 0.820f, 0.028f, 0.022f}, {0.60f, 0.250f, 0.755f, 0.017f, 0.014f},
    {0.80f, 0.375f, 0.675f, 0.0095f, 0.008f}, {0.93f, 0.470f, 0.610f, 0.0050f, 0.0045f}, {1.f, 0.530f, 0.565f, 0.0026f, 0.0024f}},
    DEVIL[] = {{0.f, 0.f, 0.455f, 0.060f, 0.050f}, {0.16f, 0.f, 0.462f, 0.054f, 0.045f}, {0.23f, 0.020f, 0.468f, 0.045f, 0.037f}, {0.40f, 0.100f, 0.415f, 0.029f, 0.024f}, {0.60f, 0.170f, 0.362f, 0.018f, 0.014f},
    {0.80f, 0.250f, 0.352f, 0.0090f, 0.0070f}, {0.95f, 0.345f, 0.396f, 0.0040f, 0.0034f}, {1.f, 0.395f, 0.408f, 0.0022f, 0.0022f}};
enum { ROWS = 3, OUT_ = 3 };
static const float STARTS[OUT_] = {0.17f, 0.42f, 0.69f}, SPREAD[ROWS] = {0.14f, 0.5f, 0.86f};
static const char *const ROW[ROWS] = {"front", "mid", "back"};
typedef struct { Fish *f; const Rib *rib; size_t n; bool devil; size_t wing[ROWS][OUT_], body, head; } Disc;

static Rib rib_at(const Disc *d, float s) {
    size_t i = 0; const Rib *p = d->rib;
    while (i + 2 < d->n && p[i + 1].s < s) i++;
    const size_t a = i ? i - 1 : i, z = i + 2 < d->n ? i + 2 : i + 1; const float w = p[i + 1].s - p[i].s, x = withinf((s - p[i].s) / w, 0.f, 1.f), x2 = x * x, x3 = x2 * x; Rib o = {.s = s};
#define ON(c) ({ const float da = a < i ? (p[i + 1].c - p[a].c) / (p[i + 1].s - p[a].s) * w : 0.f, db = (p[z].c - p[i].c) / (p[z].s - p[i].s) * w; p[i].c * (2.f * x3 - 3.f * x2 + 1.f) + da * (x3 - 2.f * x2 + x) + p[i + 1].c * (3.f * x2 - 2.f * x3) + db * (x3 - x2); })
    o.le = ON(le); o.te = ON(te); o.up = ON(up) * (float)d->f->r->bulk; o.low = ON(low) * (float)d->f->r->bulk;
#undef ON
    return o;
}
/// How deep it is on the way back: blunt before, thin behind; over the middle it is a body.
static float depth(float s, float c) { const float blunt = powf(withinf(4.f * c * (1.f - c), 0.f, 1.f), 0.5f), wing = 2.6f * sqrtf(c) * (1.f - c); return to(to(blunt, wing, 0.35f), wing, ease_(0.05f, 0.5f, s)); }
static Hang held(const Disc *d, float s, float c, bool right) {
    size_t bones[1 + ROWS * (OUT_ + 1)]; float by[1 + ROWS * (OUT_ + 1)], row[ROWS], before = 1.f; size_t n = 0; const float whole = c;
    // A wing's tip is narrow: there the three go as one.
    c = to(c, 0.5f, ease_(0.45f, 0.97f, s));
    // Between two rows by how near each is.
    for (int i = 0; i < ROWS; i++) {
        const float at = SPREAD[i];
        row[i] = c <= at ? (i ? withinf((c - SPREAD[i - 1]) / (at - SPREAD[i - 1]), 0.f, 1.f) : 1.f) : i + 1 < ROWS ? withinf((SPREAD[i + 1] - c) / (SPREAD[i + 1] - at), 0.f, 1.f) : 1.f;
    }
    for (int i = 0; i <= OUT_; i++) {
        const float after = i < OUT_ ? ease_(STARTS[i] - 0.115f, STARTS[i] + 0.115f, s) : 0.f, mine = mostf(before - after, 0.f);
        before = after;
        if (!i) { SPOT(bones, n) = d->body; SPOT(by, n++) = mine; continue; }
        for (int k = 0; k < ROWS; k++) { SPOT(bones, n) = d->wing[k][i - 1]; SPOT(by, n++) = mine * row[k]; }
    }
    Hang h = part_hung(bones, by, n);
    // The head nods by itself.
    const float y = whole * rib_at(d, s).te; const Hang on = rig_whole(d->head);
    h = part_mixed(&h, &on, 0.85f * ease_(0.24f, 0.08f, y) * ease_(0.26f, 0.12f, s));
    return right ? sea_mirrored(d->f, h) : h;
}
static float gape(const Disc *d, float s) { return d->devil && s < 0.185f ? 0.015f * sqrtf(1.f - s * s / (0.185f * 0.185f)) : 0.f; }
/// Slits under it: how near one that place is, 0 to 1.
static float slit(float x, float y, float ax, float ay, float bx, float by, float wide) {
    const float dx = bx - ax, dy = by - ay, t = withinf(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.f, 1.f), ex = x - ax - dx * t, ey = y - ay - dy * t, q = (ex * ex + ey * ey) / (wide * wide);
    return expf(-q);
}
static uint32_t disc_point(const Disc *d, float s, float c, bool top, bool right) {
    Fish *f = d->f; const Rib r = rib_at(d, s); const float x = s * 0.5f, y = to(r.le, r.te, c), p = depth(s, c), g = gape(d, s) * ease_(0.30f, 0.f, c); float z = top ? r.up * p + g : -r.low * p - g, lip = 0.f;
    if (top && !d->devil) {
        // A ridge along its back, and a row of thorns that shows as a line of knobs.
        z += 0.010f * expf(-x * x / 0.0004f) * ease_(0.12f, 0.30f, y) * ease_(0.86f, 0.70f, y) * (0.75f + 0.25f * cosf(y * 120.f));
    }
    if (!top) {
        // Five gills a side, and on one that eats from the floor a mouth there and a fold before it.
        const float out = d->devil ? 0.052f : 0.060f, from = d->devil ? 0.105f : 0.185f, apart = d->devil ? 0.024f : 0.026f;
        for (int i = 0; i < 5; i++) { const float y0 = from + apart * (float)i, k = 1.f - 0.10f * (float)i; lip = mostf(lip, slit(x, y, out * k, y0 + 0.008f, (out + (d->devil ? 0.052f : 0.022f)) * k, y0 - 0.004f, d->devil ? 0.0040f : 0.0034f)); }
        if (!d->devil) { const float m = slit(x, y, 0.f, 0.118f, 0.036f, 0.122f, 0.0050f), n = slit(x, y, 0.f, 0.090f, 0.026f, 0.086f, 0.0036f); lip = mostf(lip, m); z += 0.0045f * n; z -= 0.0040f * slit(x, y, 0.f, 0.130f, 0.036f, 0.133f, 0.0060f); }
        z += 0.0060f * lip;
    }
    // Round: 0 under its middle, 1 on its back, .5 at its edge.
    const float round_ = 0.5f + (top ? 0.5f : -0.5f) * mostf(withinf(p, 0.f, 1.f), 0.15f * (1.f - s)); Hang on = held(d, s, c, right);
    return part_point(f, FISH_SKIN, v3(right ? -x : x, y, z), (Told){{[SEA_ALONG] = y, [SEA_ROUND] = c > 0.f && c < 1.f ? round_ : 0.5f, [SEA_OUT] = s, [SEA_RAY] = c, [SEA_LIP] = lip}}, &on);
}
static float spaced(const Disc *d, size_t i, size_t n) { (void)d; const float t = (float)i / (float)n; return 0.88f * t + 0.12f * (1.f - (1.f - t) * (1.f - t)); }
static void skinned(const Disc *d) {
    // Columns lie close where gills and a mouth are, at its middle and before.
    Fish *f = d->f; const size_t span = part_many(f, d->devil ? 34.f : 32.f, 10), chord = part_many(f, d->devil ? 26.f : 40.f, 10), all = 2 * span + 1; Ids row[2][2] = {{{0}, {0}}, {{0}, {0}}}, front[2] = {{0}, {0}};
    for (size_t j = 0; j <= chord; j++) {
        const float t = (float)j / (float)chord, c = to(0.5f - 0.5f * cosf(t * FPI), t, 0.45f);
        for (int top = 0; top < 2; top++) {
            Ids now = {0};
            for (size_t i = 0; i < all; i++) {
                const size_t k = i < span ? span - i : i - span; const float s = spaced(d, k, span); const bool edge = !j || j == chord, mouth = !j && gape(d, s) > 0.f, tip = k == span;
                // Both its sides share its edge.
                if (top && ((edge && !mouth) || tip)) { PUSH(f->m, now, AT(row[0][1], i)); continue; }
                PUSH(f->m, now, disc_point(d, s, c, top != 0, i < span));
            }
            row[top][0] = row[top][1]; row[top][1] = now;
            if (!j) { front[top] = now; continue; }
            for (size_t i = 0; i + 1 < all; i++) {
                const uint32_t a = row[top][0].p[i], b = row[top][0].p[i + 1], q = now.p[i + 1], z = now.p[i];
                if (top) part_four(f, FISH_SKIN, a, b, q, z); else part_four(f, FISH_SKIN, a, z, q, b);
            }
        }
    }
    if (!d->devil) return;
    // Its mouth: in from both lips to a throat.
    const V3s *at = &f->b->part[FISH_SKIN].at; const Hangs *on = &f->b->part[FISH_SKIN].hang; Ids last[2] = {{0}, {0}}; const size_t deep = 4;
    for (size_t q = 0; q <= deep; q++) {
        const float x = (float)q / (float)deep; Ids now[2] = {{0}, {0}};
        for (int top = 0; top < 2; top++) for (size_t i = 0; i < all; i++) {
            const uint32_t v = front[top].p[i]; const float s = fabsf(X(AT(*at, v))) * 2.f;
            if (s > 0.20f) continue;
            const V3 p = at->p[v]; const Hang h = on->p[v];
            PUSH(f->m, now[top], part_point(f, FISH_MOUTH, v3(X(p) * (1.f - 0.25f * x), Y(p) + f->at + 0.12f * x, Z(p) * (1.f + 0.7f * sinf(x * FPI) - 0.6f * x)), (Told){{[SEA_OUT] = x, [SEA_ROUND] = top ? 1.f : 0.f, [SEA_RAY] = s * 5.f}}, &h));
        }
        for (int top = 0; q && top < 2; top++) for (size_t i = 0; i + 1 < now[top].n; i++) {
            if (top) part_four(f, FISH_MOUTH, last[top].p[i], now[top].p[i], now[top].p[i + 1], last[top].p[i + 1]); else part_four(f, FISH_MOUTH, last[top].p[i], last[top].p[i + 1], now[top].p[i + 1], now[top].p[i]);
        }
        if (q == deep) for (size_t i = 0; i + 1 < now[0].n; i++) part_four(f, FISH_MOUTH, now[1].p[i], now[0].p[i], now[0].p[i + 1], now[1].p[i + 1]);
        last[0] = now[0]; last[1] = now[1];
    }
}
static Told tail_is(const void *of, float along, float round_) { (void)of; return (Told){{[SEA_ALONG] = 1.f, [SEA_ROUND] = 0.35f + 0.65f * round_, [SEA_OUT] = along * 0.25f}}; }
static Told lobe_is(const void *of, float along, float round_) { (void)of; return (Told){{[SEA_ALONG] = 0.f, [SEA_ROUND] = 0.42f + 0.4f * round_, [SEA_OUT] = 0.2f + 0.3f * along}}; }

void sea_disc(Fish *f) {
    Disc d = {.f = f, .devil = !strcmp(f->k->name, "manta")}; Mem *m = f->m;
    d.rib = d.devil ? DEVIL : STING; d.n = d.devil ? COUNT(DEVIL) : COUNT(STING);
    f->at = d.devil ? 0.22f : 0.40f;
    const float end = d.rib[0].te - 0.03f, whip = (d.devil ? 0.52f : 0.98f) * (float)f->r->tail, z = d.devil ? 0.012f : 0.016f;
    part_bone(f, "root", NULL, v3(0.f, f->at, 0.f));
    d.body = part_bone(f, "spine_01", "root", v3(0.f, f->at, 0.f));
    d.head = part_bone(f, "head", "spine_01", v3(0.f, d.devil ? 0.13f : 0.22f, 0.f));
    for (int i = 0; i < f->k->spine; i++) part_bone(f, rig_words(m, "tail_%02d", i + 1), i ? rig_words(m, "tail_%02d", i) : "spine_01", v3(0.f, end + whip * (float)i / (float)f->k->spine, z));
    for (int k = 0; k < ROWS; k++) for (int side = 0; side < 2; side++) for (int i = 0; i < OUT_; i++) {
        const Rib r = rib_at(&d, STARTS[i]); const char e = side ? 'r' : 'l';
        const size_t is = part_bone(f, rig_words(m, "wing_%s_%02d_%c", ROW[k], i + 1, e), i ? rig_words(m, "wing_%s_%02d_%c", ROW[k], i, e) : "spine_01", v3((side ? -0.5f : 0.5f) * STARTS[i], to(r.le, r.te, SPREAD[k]), 0.f));
        if (!side) d.wing[k][i] = is;
    }
    if (d.devil) for (int side = 0; side < 2; side++) part_bone(f, side ? "lobe_r" : "lobe_l", "head", v3(side ? -0.098f : 0.098f, 0.014f, 0.f));
    skinned(&d);
    // ---- its tail
    size_t bones[20]; float starts[20]; const size_t n = place((double)f->k->spine); Knots l = {0};
    bones[0] = d.body; starts[0] = -1.f;
    for (size_t i = 0; i < n; i++) { SPOT(bones, i + 1) = part_named(f, rig_words(m, "tail_%02zu", i + 1)); SPOT(starts, i + 1) = end + whip * (float)i / (float)n; }
    const size_t many = part_many(f, d.devil ? 14.f : 22.f, 8);
    for (size_t i = 0; i <= many; i++) {
        const float t = (float)i / (float)many, y = end - 0.05f + (whip + 0.05f) * t;
        PUSH(m, l, ((Knot){v3(0.f, y, z - 0.004f * t), (d.devil ? 0.0085f : 0.0215f) * (powf(1.f - t, 1.3f) * 0.92f + 0.08f), part_chain(bones, starts, n + 1, y)}));
    }
    part_tube(f, FISH_SKIN, &l, part_many(f, 9.f, 5), v3(0.f, 0.f, 1.f), 0.82f, tail_is, NULL);
    if (!d.devil && !f->plain) {
        // The sting, a flat blade with teeth back along both its edges, that lies on the tail.
        const float y0 = end + whip * 0.30f, long_ = 0.115f; Leaves g = {0}; const size_t a = 12;
        for (size_t i = 0; i <= a; i++) for (size_t j = 0; j <= 2; j++) {
            const float t = (float)i / (float)a, w = 0.0052f * (1.f - powf(t, 3.f)) + (i % 2 && i + 1 < a ? 0.0014f : 0.f), s = (float)j - 1.f;
            const Hang on = part_chain(bones, starts, n + 1, y0);
            PUSH(m, g, ((Leaf){v3(w * s, y0 + long_ * t, z + 0.013f + 0.010f * t), 0.0016f * (1.f - fabsf(s) * 0.75f) * (1.f - 0.7f * t), {{[SEA_OUT] = t}}, on}));
        }
        part_shell(f, FISH_TEETH, &g, a, 2);
    }
    // ---- two small fins at the tail's root, and on a manta one on it
    for (int side = 0; side < 2; side++) {
        Leaves g = {0}; const size_t a = part_many(f, 7.f, 3), b = part_many(f, 7.f, 3); const float size = (d.devil ? 0.055f : 0.120f) * (float)f->r->fins, x0 = d.devil ? 0.020f : 0.034f; const Hang on = rig_whole(d.body);
        for (size_t i = 0; i <= a; i++) for (size_t j = 0; j <= b; j++) {
            const float u = (float)i / (float)a, s = (float)j / (float)b, w = 0.62f - s * 0.62f, round_ = 0.80f + 0.20f * sinf(s * FPI);
            const V3 p = v3((x0 + size * u * sinf(w) * round_ + 0.012f * (1.f - s)) * (side ? -1.f : 1.f), end - 0.055f + 0.02f * s + size * u * cosf(w) * round_, z - 0.010f);
            PUSH(m, g, ((Leaf){p, 0.0050f * (1.f - 0.75f * u) * (0.35f + 0.65f * sinf(s * FPI)), {{[SEA_ALONG] = 0.9f, [SEA_ROUND] = 0.55f, [SEA_OUT] = 0.5f * u, [SEA_RAY] = s}}, on}));
        }
        part_shell(f, FISH_SKIN, &g, a, b);
    }
    if (d.devil) {
        Leaves g = {0}; const size_t a = part_many(f, 5.f, 3), b = part_many(f, 7.f, 3); const Hang on = rig_whole(d.body);
        for (size_t i = 0; i <= a; i++) for (size_t j = 0; j <= b; j++) {
            const float u = (float)i / (float)a, s = (float)j / (float)b, high = 0.036f * (1.f - 0.75f * s) * (float)f->r->fins;
            PUSH(m, g, ((Leaf){v3(0.f, end - 0.045f + 0.045f * s + u * high * 0.75f, z + 0.002f + u * high), 0.0040f * (1.f - 0.7f * u) * (0.3f + 0.7f * sinf(s * FPI)), {{[SEA_ALONG] = 0.95f, [SEA_ROUND] = 0.9f, [SEA_OUT] = 0.3f * u, [SEA_RAY] = s}}, on}));
        }
        part_shell(f, FISH_SKIN, &g, a, b);
    }
    // ---- its eyes, and the lobes that bring a manta its food
    for (int side = 0; side < 2; side++) {
        const float e = side ? -1.f : 1.f, r = f->k->eye[2]; const Hang on = rig_whole(d.head);
        const V3 at = d.devil ? v3(e * 0.1145f, 0.036f, 0.004f) : v3(e * 0.058f, 0.172f, 0.066f), way = d.devil ? unit(v3(e, -0.35f, 0.10f)) : unit(v3(e * 0.92f, -0.25f, 0.42f));
        const float ball = r * 1.15f;
        part_eye(f, sub(at, mul(way, ball * 0.62f)), way, ball, 0.98f, &on);
        part_dome(f, at, way, r, d.devil ? mul(way, -2.2f - 2.4f * mostf(1.f - (float)f->r->bulk, 0.f)) : v3(e * -0.7f, 0.30f, -2.6f), &on, (Told){{[SEA_ALONG] = 0.15f, [SEA_ROUND] = d.devil ? 0.62f : 0.9f, [SEA_OUT] = 0.1f}});
        if (!d.devil) continue;
        Knots k = {0}; const Hang own = rig_whole(part_named(f, side ? "lobe_r" : "lobe_l")); const size_t steps = part_many(f, 9.f, 5); const float big = (float)f->r->head;
        for (size_t i = 0; i <= steps; i++) {
            const float t = (float)i / (float)steps, u = t * 1.05f; const Hang h = part_mixed(&on, &own, ease_(0.05f, 0.45f, t));
            PUSH(m, k, ((Knot){v3(e * (0.100f + 0.010f * sinf(u * 2.6f) - 0.020f * u * u), 0.042f - 0.118f * u * big, -0.004f - 0.020f * u * u), 0.0085f * leastf((float)f->r->bulk, 1.f) * (1.f - 0.55f * t * t) * sqrtf(mostf(1.f - powf(t, 6.f), 0.05f)), h}));
        }
        part_tube(f, FISH_SKIN, &k, part_many(f, 12.f, 6), v3(0.f, 0.f, 1.f), 2.6f, lobe_is, NULL);
    }
}
