// What broke the surface: cracks, bullets, fire, claws and blades.
#include "decal/in.h"

/// A crack that goes on from (x, y): it wavers, throws off smaller ones and ends in nothing.
static void go_on(Canvas *c, Luck *l, Strokes *s, float x, float y, float way, float long_, float r, int deep) {
    const float step_ = mostf(c->wide * .022f, c->px * 4.f);
    const int n = (int)mostf(long_ / step_, 2.f);
    float bend = 0.f, r0 = r;
    for (int i = 0; i < n; i++) {
        // It holds its way on the whole, and jumps aside at a grain.
        bend = bend * .72f + luck_to(l, -.34f, .34f);
        const float jump = luck(l) < .16f ? luck_to(l, -1.f, 1.f) : 0.f, a = way + bend + jump, t = (float)(i + 1) / (float)n, r1 = r * powf(1.f - t, .65f) * luck_to(l, .6f, 1.25f) + c->px * .12f, d = step_ * luck_to(l, .6f, 1.3f);
        const float nx = x + cosf(a) * d, ny = y + sinf(a) * d;
        PUSH(c->m, *s, ((Stroke){x, y, nx, ny, r0, r1}));
        if (deep && t < .9f && luck(l) < .115f) go_on(c, l, s, nx, ny, a + (luck(l) < .5f ? -1.f : 1.f) * luck_to(l, .45f, 1.15f), long_ * (1.f - t) * luck_to(l, .25f, .7f), r1 * .7f, deep - 1);
        x = nx; y = ny; r0 = r1;
        if (fabsf(x) > c->wide * .49f || fabsf(y) > c->tall * .49f) return;
    }
}
/// Paints a gap: dark in its depth, its lips broken off pale here and there, dust and shade beside it.
static void gap(Canvas *c, const Field2 *off, float r, float deep, V3 raw, V3 dark, float chips) {
    const float w = c->wide;
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float d0 = off->p[k];
        if (d0 > w * .09f) continue;
        const float x = at_x(c, i), y = at_y(c, j), fine = decal_fbm(x, y, w * .012f, 3, c->seed + 1u), d = d0 + (fine - .5f) * r * .9f, broad = decal_fbm(x, y, w * .10f, 4, c->seed + 2u);
        const float reach = chips * w * .075f * rise(.50f, .82f, broad), chip = reach > 0.f ? rise(reach, reach * .72f, d) : 0.f, in = covers(c, d);
        const float shade = expf(-mostf(d, 0.f) / (r * 2.2f + c->px)) * .38f, out = rise(1.f, .86f, hypotf(x / w, y / c->tall) * 2.f);
        put_on(c, k, shade * out, mul(dark, 1.6f), .95f);
        put_on(c, k, chip * out, mul(raw, .72f + .55f * fine), .96f);
        // The lip that light catches.
        put_on(c, k, in, lerp(mul(raw, .55f), dark, rise(0.f, r * .55f, -d)), .97f);
        const float gone = mostf(in * rise(-c->px, r * .8f, -d + c->px), 0.f);
        c->high.p[k] = -deep * gone - chip * out * w * .004f * (.6f + .8f * decal_fbm(x, y, w * .03f, 4, c->seed + 3u));
    }
}
void decal_crack(Canvas *c) {
    const float w = c->wide, tall = c->tall;
    const V3 raw = dye(c, "#a39c90"), dark = decal_hex("#0f0d0b");
    Luck l = {c->seed, 0};
    Strokes s = {0};
    const float r = mostf(w * .0052f, c->px * .9f);
    if (like(c, "ground")) {
        // Dry ground: it shrank into plates.
        const float size = w * luck_to(&l, .12f, .17f);
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            const float x = at_x(c, i), y = at_y(c, j), wx = x + (decal_fbm(x, y, size * .5f, 4, c->seed + 1u) - .5f) * size * .35f, wy = y + (decal_fbm(x, y, size * .5f, 4, c->seed + 2u) - .5f) * size * .35f, rr = hypotf(x / w, y / tall) * 2.f;
            const Cells2 q = decal_cells(wx, wy, size, c->seed + 3u), small = decal_cells(wx, wy, size * .36f, c->seed + 4u);
            const float grow = 1.f - rise(.45f, .95f, rr + (decal_fbm(x, y, w * .2f, 3, c->seed + 5u) - .5f) * .6f), wide_ = .105f * grow, fine = decal_fbm(x, y, w * .012f, 4, c->seed + 6u);
            const float a = rise(wide_, wide_ * .35f, q.next - q.near + (fine - .5f) * .05f) * (grow > 0.f), b = rise(.07f * grow, .02f * grow, small.next - small.near) * (small.own > .55f) * (grow > .25f), lip = rise(wide_ * 2.6f, wide_, q.next - q.near) * grow, in = mostf(a, b * .7f);
            put_on(c, k, lip * .45f, mul(raw, .85f + .4f * fine), .95f);
            put_on(c, k, in, lerp(mul(raw, .30f), dark, a * .85f), .97f);
            c->high.p[k] = -w * .016f * a - w * .005f * b + w * .004f * lip * (1.f - in);
        }
        return;
    }
    if (like(c, "star")) {
        const int n = 6 + (int)(luck(&l) * 4.f);
        for (int i = 0; i < n; i++) go_on(c, &l, &s, luck_to(&l, -.01f, .01f) * w, luck_to(&l, -.01f, .01f) * w, TAU * ((float)i + luck_to(&l, -.35f, .35f)) / (float)n, w * luck_to(&l, .26f, .5f), r * 1.25f, 2);
        const int rings = 9;
        for (int i = 0; i < rings; i++) { const float a = luck_to(&l, 0.f, TAU), d = w * luck_to(&l, .05f, .17f); go_on(c, &l, &s, cosf(a) * d, sinf(a) * d, a + TAU * .25f, w * luck_to(&l, .04f, .11f), r * .7f, 0); }
    } else {
        const float a = luck_to(&l, -.5f, .5f) + (c->nth % 2 ? TAU * .5f : 0.f) + TAU * .25f * (float)(tall > w * 1.2f), start = .46f;
        go_on(c, &l, &s, -cosf(a) * w * start, -sinf(a) * tall * start, a, mostf(w, tall) * 1.25f, r * 1.35f, 3);
    }
    const Field2 off = decal_near(c, &s, w * .1f, NULL);
    gap(c, &off, r, w * .010f, raw, dark, 1.f);
}

void decal_bullet(Canvas *c) {
    const float w = c->wide;
    Luck l = {c->seed, 0};
    const float ox = luck_to(&l, -.02f, .02f) * w, oy = luck_to(&l, -.02f, .02f) * w;
    if (like(c, "metal")) {
        const V3 steel = decal_hex("#8f8c87"), dark = decal_hex("#070707"), prime = dye(c, "#6f4a35");
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            const float x = at_x(c, i) - ox, y = at_y(c, j) - oy, a = atan2f(y, x), r = hypotf(x, y) / w, fine = decal_fbm(x, y, w * .03f, 4, c->seed + 1u), ragged = flat_noise(cosf(a) * 2.6f + 9.f, sinf(a) * 2.6f, c->seed + 2u) - .5f, teeth = flat_noise(cosf(a) * 7.f, sinf(a) * 7.f + 5.f, c->seed + 3u) - .5f;
            const float hole = .088f + .020f * ragged + .010f * teeth, lip = hole + .045f + .03f * teeth, flake = .165f + .17f * ragged + .10f * (fine - .5f) + .05f * teeth;
            const float px = c->px / w, soot = expf(-mostf(r - hole, 0.f) / .11f) * .5f * (.5f + fine);
            put_on(c, k, soot * rise(.5f, .36f, r), decal_hex("#191613"), .7f);
            const float bare = rise(flake + px, flake - px, r);
            put_on(c, k, bare, mul(lerp(steel, prime, rise(flake - .035f, flake - .015f, r)), .72f + .5f * fine), .36f + .2f * fine);
            if (bare > .5f && r < flake - .025f) c->metal.p[k] = 1.f;
            const float in = rise(hole + px, hole - px, r);
            put_on(c, k, in, dark, .95f);
            if (in > .5f) c->metal.p[k] = 0.f;
            // Punched in: the sheet bends down to the hole and its lip stands up.
            const float up = expf(-powf((r - lip) / .024f, 2.f)), bowl = -.055f * expf(-powf(r / .20f, 2.f));
            c->high.p[k] = w * (r < hole ? -.16f : bowl + .032f * up * (1.f + teeth * 1.6f));
        }
        return;
    }
    if (like(c, "wood")) {
        const V3 pale = dye(c, "#c89a62"), dark = decal_hex("#100b07");
        Strokes s = {0};
        for (int i = 0; i < 46; i++) {
            const float x = luck_to(&l, -.13f, .13f) * w, up = luck(&l) < .5f ? -1.f : 1.f, long_ = w * luck_to(&l, .08f, .40f) * (1.f - fabsf(x) / (w * .17f)), y = luck_to(&l, -.04f, .04f) * w;
            PUSH(c->m, s, ((Stroke){x, y, x + luck_to(&l, -.012f, .012f) * w, y + up * long_, w * luck_to(&l, .010f, .024f), w * .0012f}));
        }
        Field2 along;
        const Field2 off = decal_near(c, &s, w * .05f, &along);
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            const float x = at_x(c, i) - ox, y = at_y(c, j) - oy, fibre = decal_fbm(x, y * .06f, w * .018f, 4, c->seed + 1u), a = atan2f(y, x), hole = .070f + .030f * (flat_noise(cosf(a) * 3.f, sinf(a) * 3.f, c->seed) - .5f), r = hypotf(x * 1.15f, y * .8f) / w, px = c->px / w;
            const float there = covers(c, off.p[k] + (fibre - .5f) * w * .008f), own = noise_unit(noise_hash((int32_t)along.p[k], 3, 0, c->seed)), t = along.p[k] - floorf(along.p[k]);
            put_on(c, k, expf(-mostf(r - hole, 0.f) / .05f) * .55f, decal_hex("#1d140d"), .9f);
            put_on(c, k, there, mul(pale, (.42f + .75f * fibre) * (.7f + .5f * own) * (1.f - .35f * (1.f - t))), .88f);
            put_on(c, k, rise(hole + px * 2.f, hole - px, r), dark, .97f);
            c->high.p[k] = r < hole ? -w * .16f : there * w * (own > .55f ? .030f * own * t : -.030f * (1.f - t)) + (fibre - .5f) * there * w * .012f;
        }
        return;
    }
    if (like(c, "glass")) {
        Strokes s = {0};
        const int n = 15 + (int)(luck(&l) * 8.f);
        float way[24], far[24];
        for (int i = 0; i < n; i++) {
            const float a = way[i] = TAU * ((float)i + luck_to(&l, -.36f, .36f)) / (float)n, long_ = far[i] = w * (i % 2 ? luck_to(&l, .10f, .26f) : luck_to(&l, .28f, .49f));
            float x = ox + cosf(a) * w * .02f, y = oy + sinf(a) * w * .02f, b = a;
            for (int q = 1; q <= 9; q++) { b += luck_to(&l, -.055f, .055f); const float d = long_ / 9.f, nx = x + cosf(b) * d, ny = y + sinf(b) * d, t = (float)q / 9.f; PUSH(c->m, s, ((Stroke){x, y, nx, ny, w * .0030f * (1.f - t * .75f), w * .0028f * (1.f - t * .85f)})); x = nx; y = ny; }
        }
        for (int q = 0; q < 4; q++) for (int i = 0; i < n; i++) {
            const int o = (i + 1) % n;
            const float d = w * (.055f + .062f * (float)q) * luck_to(&l, .86f, 1.14f), e = d * luck_to(&l, .9f, 1.1f);
            if (luck(&l) < .16f + .17f * (float)q || far[i] < d || far[o] < e) continue;
            PUSH(c->m, s, ((Stroke){ox + cosf(way[i]) * d, oy + sinf(way[i]) * d, ox + cosf(way[o]) * e, oy + sinf(way[o]) * e, w * .0020f, w * .0020f}));
        }
        const Field2 off = decal_near(c, &s, w * .06f, NULL);
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            const float x = at_x(c, i) - ox, y = at_y(c, j) - oy, r = hypotf(x, y) / w, fine = decal_fbm(x, y, w * .02f, 4, c->seed + 1u), line_ = covers(c, off.p[k]), crush = rise(.095f + .05f * (fine - .5f), .035f, r), px = c->px / w;
            const Cells2 q = decal_cells(x, y, w * .014f, c->seed + 2u);
            const float a = atan2f(y, x), hole = .030f + .016f * (flat_noise(cosf(a) * 3.f, sinf(a) * 3.f, c->seed) - .5f);
            // Each piece throws the light a little otherwise.
            put_on(c, k, expf(-mostf(off.p[k], 0.f) / (w * .009f)) * .20f * rise(.5f, .1f, r), decal_hex("#dfe9ea"), .25f);
            put_on(c, k, crush * (.45f + .5f * q.own), mul(decal_hex("#e4eceb"), .55f + .6f * q.own), .35f);
            put_on(c, k, line_ * (.72f + .25f * fine), decal_hex("#eef4f3"), .22f);
            put_on(c, k, rise(hole + px, hole - px, r), decal_hex("#0a0c0c"), .9f);
            c->high.p[k] = line_ * w * -.004f + crush * w * .012f * (q.own - .5f) - (r < hole ? w * .05f : 0.f);
        }
        return;
    }
    // Stone, plaster, brick: a crater with broken faces, a shaft in its middle, hair cracks out of it.
    const bool brick = like(c, "brick"), plaster = like(c, "plaster");
    const V3 raw = dye(c, brick ? "#a0624a" : plaster ? "#d9d3c6" : "#b3ada2"), under = decal_hex(plaster ? "#8d8578" : brick ? "#5f3424" : "#7d776d"), powder = brick ? decal_hex("#c1a78f") : mul(raw, 1.05f);
    Strokes s = {0};
    const int n = 4 + (int)(luck(&l) * 4.f);
    for (int i = 0; i < n; i++) { const float a = luck_to(&l, 0.f, TAU); go_on(c, &l, &s, ox + cosf(a) * w * .16f, oy + sinf(a) * w * .16f, a, w * luck_to(&l, .10f, .27f), w * .0042f, 1); }
    const Field2 off = decal_near(c, &s, w * .04f, NULL);
    gap(c, &off, w * .004f, w * .006f, raw, decal_hex("#1a1714"), 0.f);
    const float lean = luck_to(&l, 0.f, TAU), size = luck_to(&l, .70f, 1.15f), nx = luck_to(&l, 0.f, 40.f), ny = luck_to(&l, 0.f, 40.f);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i) - ox, y = at_y(c, j) - oy, a = atan2f(y, x), r = hypotf(x, y) / w, fine = decal_fbm(x, y, w * .022f, 5, c->seed + 1u), px = c->px / w;
        // It broke off in flat faces: each cell a plane of its own.
        const Cells2 q = decal_cells(x + (fine - .5f) * w * .02f, y + (fine - .5f) * w * .02f, w * .085f, c->seed + 4u), z = decal_cells(x, y, w * .034f, c->seed + 5u);
        const float round_ = flat_noise(cosf(a) * .83f + nx, sinf(a) * .83f + ny, c->seed + 2u), spike = flat_noise(cosf(a) * 2.9f + ny, sinf(a) * 2.9f + nx, c->seed + 3u);
        const float rim = size * (.13f + .20f * round_ + .09f * spike + .045f * cosf(a - lean)) + (q.own - .5f) * .055f + (fine - .5f) * .012f, in = rise(rim + px, rim - px, r), t = withinf(r / rim, 0.f, 1.f), hole = .042f + .016f * (spike - .5f);
        const float plane = (q.dx * (q.own - .5f) + q.dy * (.5f - noise_unit(noise_hash((int32_t)(q.own * 9999.f), 1, 1, 3)))) * 1.6f, facet = plane * .5f + (z.own - .5f) * (brick ? .14f : .25f);
        const float dust = expf(-mostf(r - rim, 0.f) / .06f) * (brick ? .62f : .45f) * (.35f + .9f * decal_fbm(x, y, w * .09f, 4, c->seed + 6u));
        if (in < 1.f) put_on(c, k, dust * (1.f - in) * rise(.5f, .38f, r), powder, .97f);
        const float depth = powf(1.f - t, .62f);
        put_on(c, k, in, mul(lerp(raw, under, withinf(depth * .75f + facet * .5f, 0.f, 1.f)), (.70f + .55f * fine) * (1.f + facet * .75f) * (1.f - .50f * depth)), .97f);
        // Dust of it lies on the broken faces near the rim.
        if (brick) put_on(c, k, in * rise(.45f, 1.f, t) * (.25f + .5f * fine), powder, .97f);
        const float shaft = rise(hole + px * 2.f, hole - px * 2.f, r);
        put_on(c, k, shaft, decal_hex("#0d0b0a"), .97f);
        if (in > 0.f) c->high.p[k] = in * w * (-.012f - .17f * depth + facet * .075f + (fine - .5f) * .009f) - shaft * w * .10f;
    }
}

void decal_burn(Canvas *c) {
    const float w = c->wide, tall = c->tall, age = (float)c->ask->age;
    const bool wall = like(c, "wall"), embers = like(c, "embers");
    const V3 coal = dye(c, "#0c0a09"), singe = c->ask->colored ? mul(coal, 2.f) : decal_hex("#3c2616"), ash = decal_hex("#9a948a");
    if (embers) { SIZED(c->m, c->glow, c->w * c->h); FILL(c->glow, v3(0.f, 0.f, 0.f)); }
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), cloud = decal_fbm(x, y, w * .16f, 6, c->seed + 1u), grain = decal_fbm(x, y, w * .014f, 4, c->seed + 2u);
        float t, a = atan2f(y, x), r = hypotf(x / w, y / tall) * 2.f;
        if (wall) {
            // Fire stood below and its smoke went up: narrow at the foot, then wide and thin.
            const float up = (y + tall * .5f) / tall, lick = decal_fbm(x, y * .28f, w * .13f, 5, c->seed + 3u), half = .26f + .16f * up + .13f * (lick - .5f) * 2.f + .20f * (decal_fbm(x, y, w * .34f, 4, c->seed + 8u) - .5f), side = fabsf(x + (decal_fbm(0.f, y, w * .5f, 2, c->seed + 9u) - .5f) * w * .16f) / w;
            t = rise(half + .10f, half * .20f, side) * rise(.49f, .42f, fabsf(x) / w) * rise(1.02f, .30f, up + (lick - .5f) * .55f) * rise(0.f, .03f, up) * 1.15f;
            r = mostf(side * 2.2f, up * .9f);
        } else {
            // Blown outward: rays between which less was burnt.
            const float ray = flat_noise(cosf(a) * 5.f, sinf(a) * 5.f, c->seed + 3u) * .55f + flat_noise(cosf(a) * 13.f, sinf(a) * 13.f, c->seed + 4u) * .45f, reach = .46f + .50f * ray + .20f * (cloud - .5f);
            t = rise(reach, reach * .28f, r) * rise(1.f, .9f, r);
        }
        t = withinf(t * (.62f + .75f * cloud) - .10f * grain, 0.f, 1.f);
        const float core = rise(.55f, .95f, t), hot = rise(.52f, .16f, r), pale = hot * age * rise(.42f, .70f, cloud * .7f + grain * .4f);
        V3 col = lerp(singe, coal, rise(.12f, .55f, t));
        col = mul(lerp(col, ash, withinf(pale * .85f + (grain > .74f ? .22f * core : 0.f), 0.f, 1.f)), .72f + .55f * grain);
        put_on(c, k, withinf(t * 1.2f, 0.f, .97f), col, .95f);
        const Cells2 q = decal_cells(x, y, w * .045f, c->seed + 6u);
        const float crack = rise(.13f, .03f, q.next - q.near) * core;
        c->high.p[k] = -.0022f * crack * sqrtf(w) + .0008f * (grain - .5f) * t;
        if (embers) {
            const float g = crack * rise(.42f, .68f, decal_fbm(x, y, w * .12f, 3, c->seed + 7u));
            c->glow.p[k] = lerp(v3(0.f, 0.f, 0.f), lerp(decal_hex("#a01804"), decal_hex("#ff9a30"), g), g * mostf(.3f, 1.f - age));
        }
    }
}

void decal_scratch(Canvas *c) {
    const float w = c->wide, tall = c->tall;
    const V3 raw = dye(c, "#b7aa97"), dark = decal_hex("#1b1612");
    Luck l = {c->seed, 0};
    Strokes s = {0};
    const bool claws = like(c, "claws") || !c->ask->like, blade = like(c, "blade");
    const int n = claws ? 3 + (int)(luck(&l) * 2.f) : blade ? 1 : 26;
    const float lean = luck_to(&l, -.35f, .35f), bow = luck_to(&l, -.14f, .14f);
    for (int i = 0; i < n; i++) {
        const float off = claws ? ((float)i - (float)(n - 1) * .5f) * w * .19f : blade ? 0.f : luck_to(&l, -.4f, .4f) * w, top = claws ? tall * luck_to(&l, .34f, .47f) : blade ? tall * .46f : luck_to(&l, -.2f, .44f) * tall, end = claws ? -tall * luck_to(&l, .28f, .47f) : blade ? -tall * .46f : top - tall * luck_to(&l, .06f, .5f);
        const float thick = claws ? w * luck_to(&l, .020f, .032f) : blade ? w * .022f : w * (.0012f + .0040f * luck_few(&l)), way = claws || blade ? lean : lean + luck_to(&l, -.5f, .5f);
        const int steps = 22;
        float px = 0.f, py = 0.f, pr = 0.f;
        for (int q = 0; q <= steps; q++) {
            const float t = (float)q / (float)steps, y = top + (end - top) * t, x = off + way * y * .5f + bow * w * sinf(t * 3.14159f) * (blade ? .6f : 1.f) + (flat_noise(t * 7.f, (float)i * 3.f, c->seed) - .5f) * thick * (claws ? .9f : .4f);
            // Set in hard and drawn out.
            const float r = thick * powf(sinf(3.14159265f * powf(t * .97f + .015f, claws ? .55f : .8f)), .7f) * (claws ? luck_to(&l, .8f, 1.15f) : 1.f);
            if (q) PUSH(c->m, s, ((Stroke){px, py, x, y, pr, r}));
            px = x; py = y; pr = r;
        }
    }
    const Field2 off = decal_near(c, &s, w * .06f, NULL);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        if (off.p[k] > w * .058f) continue;
        const float x = at_x(c, i), y = at_y(c, j), fine = decal_fbm(x, y * .3f, w * .016f, 4, c->seed + 1u), r = claws || blade ? w * .024f : w * .003f, d = off.p[k] + (fine - .5f) * r * (claws ? 1.1f : .5f), in = covers(c, d), lip = rise(r * .95f, 0.f, d) * (claws || blade ? .85f : .35f) * rise(.30f, .60f, fine + .25f), depth = rise(0.f, r * .85f, -d);
        put_on(c, k, lip, mul(raw, .7f + .55f * fine), .93f);
        put_on(c, k, in, lerp(mul(raw, .62f + .3f * fine), dark, depth * .92f), .95f);
        c->high.p[k] = -in * depth * r * 1.1f + lip * (1.f - in) * r * .28f;
    }
}
