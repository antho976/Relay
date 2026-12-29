// What lies on the ground and at a wall's foot: dirt, moss, fallen leaves.
#include "decal/in.h"

void decal_dirt(Canvas *c) {
    const float w = c->wide, tall = c->tall;
    const bool foot = like(c, "foot"), dust = like(c, "dust"), sand = like(c, "sand");
    const V3 a = dye(c, dust ? "#a39a89" : sand ? "#b79d72" : "#5a4a38"), b = mul(a, dust ? .82f : .5f);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), broad = decal_fbm(x, y, w * .42f, 6, c->seed + 1u), cloud = decal_fbm(x, y, w * .11f, 6, c->seed + 2u), grain = decal_fbm(x, y, w * .016f, 5, c->seed + 3u);
        // Stones are no balls: where each ends is pushed about.
        const float jx = (decal_fbm(x, y, w * .022f, 3, c->seed + 6u) - .5f) * w * .022f, jy = (decal_fbm(x, y, w * .022f, 3, c->seed + 7u) - .5f) * w * .022f;
        const Cells2 q = decal_cells(x + jx * .5f, y + jy * .5f, w * .011f, c->seed + 4u), big = decal_cells(x + jx, y + jy, w * .034f, c->seed + 5u);
        const float up = (y + tall * .5f) / tall, r = hypotf(x / w, foot ? 0.f : y / tall) * 2.f, edge = 1.f - rise(foot ? .60f + .3f * broad : .72f, .97f, r);
        float t;
        if (foot) {
            // Splashed up from the ground: thick below, in spots above.
            // Less of it towards its ends, so that one goes over into the next.
            const float line = (.18f + .46f * broad) * (1.f - powf(withinf(r, 0.f, 1.f), 1.6f)) - .10f * rise(.3f, 1.f, r) * (.3f + cloud);
            t = rise(line + .20f, line - .22f, up) * (.45f + .75f * cloud) + rise(.40f, .24f, q.near + up * .22f) * rise(.95f, .15f, up) * .55f * (q.own > .74f);
        } else t = rise(.36f, .80f, broad * .62f + cloud * .5f + .10f - .34f * rise(.25f, .95f, r)) * (.35f + .85f * cloud);
        t = withinf(t * edge * (.50f + 1.05f * grain), 0.f, 1.f);
        // Crumbs and small stones among it.
        const bool crumb = !dust && big.own > .74f && t > (foot ? .55f : .30f);
        const float size = .10f + (big.own - .74f) * .85f, lump = crumb ? rise(size, size * .45f, big.near) * (sand ? .5f : 1.f) : 0.f, speck = rise(.42f, .12f, q.near) * q.own;
        V3 col = mul(lerp(a, b, withinf(cloud * .9f + (speck - .4f) * .5f, 0.f, 1.f)), .75f + .5f * grain);
        put_on(c, k, t * (dust ? .72f : .93f), col, .95f);
        if (lump > 0.f) put_on(c, k, withinf(lump * 3.f, 0.f, 1.f), mul(lerp(a, decal_hex("#6e675e"), .25f + .5f * noise_unit(noise_hash((int32_t)(big.own * 4096.f), 3, 1, 9u))), .62f + .5f * grain), .9f);
        c->high.p[k] = dust ? .0001f * t : t * (.0008f + .0016f * speck + .001f * cloud) + lump * size * w * .018f * (.8f + .4f * grain);
    }
}

/// Cushions of moss: each grows round its own middle, pale at its tips and dark between.
void decal_moss(Canvas *c) {
    const float w = c->wide, tall = c->tall;
    const bool foot = like(c, "foot"), lichen = like(c, "lichen");
    const V3 tip = dye(c, lichen ? "#b9bd98" : "#8b9a3c"), low = c->ask->colored ? mul(tip, .22f) : decal_hex(lichen ? "#7d8468" : "#262e10"), dry = decal_hex("#8a7a3e");
    const float age = (float)c->ask->age;
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), up = (y + tall * .5f) / tall, r = hypotf(x / w, foot ? 0.f : y / tall) * 2.f;
        const float wx = x + (decal_fbm(x, y, w * .05f, 3, c->seed + 7u) - .5f) * w * .05f, wy = y + (decal_fbm(x, y, w * .05f, 3, c->seed + 8u) - .5f) * w * .05f;
        const float broad = decal_fbm(x, y, w * .36f, 5, c->seed + 1u), cloud = decal_fbm(x, y, w * .10f, 4, c->seed + 2u);
        const Cells2 big = decal_cells(wx, wy, w * .075f, c->seed + 3u), mid = decal_cells(wx, wy, w * .026f, c->seed + 4u), tuft = decal_cells(x, y, mostf(w * .0062f, c->px * 3.f), c->seed + 5u);
        float grow = broad * .8f + cloud * .45f - .30f * rise(.5f, 1.f, r) - .4f * rise(.85f, 1.f, r) - (foot ? .62f * up - .20f + .5f * rise(.6f, 1.f, up) + .30f * (1.f - rise(0.f, .5f, decal_fbm(x, 0.f, w * .28f, 3, c->seed + 9u))) : .12f * r);
        // A cushion is there whole or not at all, more of the small ones out at the rim.
        const float here = grow + .13f * (big.own - .5f) + .10f * (mid.own - .5f), dome = (1.f - rise(.05f, .75f, big.near)) * .6f + (1.f - rise(.05f, .8f, mid.near)) * .4f;
        if (lichen) {
            // Flat rosettes with a paler rim, one growing over the next.
            const Cells2 *of = mid.own > .45f && grow < .62f ? &mid : &big;
            const float size = .16f + .40f * noise_unit(noise_hash((int32_t)(of->own * 65536.f), 3, 2, c->seed)), q = of->near + (decal_fbm(x, y, w * .03f, 4, c->seed + 9u) - .5f) * .34f;
            const float disc = rise(size, size - .05f, q) * (grow + .22f * (of->own - .5f) > .36f), rim = expf(-powf((q - size + .07f) / .05f, 2.f)), pit = rise(.35f, .1f, tuft.near), worn = rise(.30f, .55f, decal_fbm(x, y, w * .05f, 4, c->seed + 10u) + .5f * rim);
            put_on(c, k, disc * (.35f + .6f * worn), mul(lerp(lerp(low, tip, .25f + .4f * cloud + .45f * rim), decal_hex("#a8762a"), of->own > .84f ? .75f : 0.f), .75f + .5f * pit), .93f);
            c->high.p[k] = disc * (.0006f + .0008f * rim + .0005f * pit);
            continue;
        }
        const float there = rise(.475f, .52f, here + dome * .10f + (tuft.own - .5f) * .09f);
        if (there <= 0.f) continue;
        const float thick = rise(.47f, .75f, here), point = rise(.62f, .08f, tuft.near), light = withinf(.12f + .42f * dome + .52f * point * (.5f + .5f * tuft.own) + .2f * (cloud - .5f), 0.f, 1.f);
        V3 col = lerp(low, tip, light * light * (1.3f - .3f * light));
        col = lerp(col, mul(dry, .5f + light), withinf(age * .55f * rise(.45f, .75f, decal_fbm(x, y, w * .14f, 3, c->seed + 6u)) + (tuft.own > .93f ? .35f : 0.f), 0.f, .8f));
        put_on(c, k, there, col, .96f);
        c->high.p[k] = there * (.0015f + .0105f * thick * dome * sqrtf(w) + .0016f * point);
    }
}

// ---- leaves
/// How wide each side of a leaf is at `t` of its length, of its length.
static float leaf_half(int kind, float t) {
    if (t <= 0.f || t >= 1.f) return 0.f;
    switch (kind) {
        case 0: return .30f * powf(sinf(3.14159265f * powf(t, .75f)), .85f);                                                         // beech
        case 1: { const float body = .24f * powf(sinf(3.14159265f * powf(t, 1.25f)), .7f); return body * (.62f + .38f * fabsf(sinf(t * 3.14159265f * 4.f + .4f))) + .02f; }     // oak: round lobes
        case 2: return .105f * powf(sinf(3.14159265f * powf(t, .85f)), .8f);                                                         // willow
        default: return .37f * powf(t, .42f) * powf(1.f - t, .72f) * 1.5f;                                                           // birch
    }
}
/// A maple's: five points round the stalk's end, each with a tooth or two. Below 0 inside, a share of its length.
static float maple(float u, float v) {
    const float x = u - .30f, r = hypotf(x, v), a = fabsf(atan2f(v, x));
    static const float TIP[4] = {0.f, .92f, 1.95f, 2.75f}, LONG[4] = {.68f, .60f, .40f, .20f};
    float out = .17f;
    for (int i = 0; i < 4; i++) { const float d = fabsf(a - TIP[i]), p = LONG[i] * mostf(1.f - d / .52f, 0.f), tooth = LONG[i] * .62f * mostf(1.f - fabsf(d - .27f) / .17f, 0.f); out = mostf(out, mostf(p, tooth)); }
    return r - out;
}
typedef struct { float x, y, turn, size, bow, roll, dry; int kind; V3 color, vein; } Leaf2;
static void one_leaf(Canvas *c, const Leaf2 *f, Field2 *top) {
    const float cs = cosf(f->turn), sn = sinf(f->turn), far = f->size * .85f;
    const Stroke whole = dab(f->x, f->y, far);
    const float x0 = whole.ax - far, x1 = whole.ax + far;
    for (size_t j = 0; j < c->h; j++) {
        const float y = at_y(c, j) - f->y;
        if (fabsf(y) > far) continue;
        for (size_t i = 0; i < c->w; i++) {
            const float ax = at_x(c, i);
            if (ax < x0 || ax > x1) continue;
            const float x = ax - f->x, u = (x * cs + y * sn) / f->size + .5f, v0 = (y * cs - x * sn) / f->size, v = v0 - f->bow * (u - .5f) * (u - .5f);
            float in, across;
            if (f->kind == 4) { in = -maple(u, v); across = withinf(fabsf(v) / .45f, 0.f, 1.f); }
            else {
                const float half = leaf_half(f->kind, u), saw = f->kind == 3 ? .012f * fabsf(sinf(u * 70.f)) : 0.f;
                in = half - saw - fabsf(v);
                if (u <= 0.f || u >= 1.f) in = -1.f;
                across = half > 0.f ? withinf(fabsf(v) / half, 0.f, 1.f) : 1.f;
            }
            // Its stalk.
            const float stalk = (u < .12f && u > -.22f) ? .011f - fabsf(v0 - f->bow * .25f) : -1.f;
            const float a = withinf(in * f->size / c->px + .5f, 0.f, 1.f), s = withinf(stalk * f->size / c->px + .5f, 0.f, 1.f);
            if (a <= 0.f && s <= 0.f) continue;
            const size_t k = j * c->w + i;
            float vein;
            if (f->kind == 4) {
                const float q = u - .30f, r = hypotf(q, v), an = fabsf(atan2f(v, q));
                static const float TIP[4] = {0.f, .92f, 1.95f, 2.75f};
                vein = 0.f;
                for (int n = 0; n < 4; n++) { const float d = fabsf(sinf(an - TIP[n])) * r; if (cosf(an - TIP[n]) > 0.f) vein = mostf(vein, 1.f - rise(.003f, .014f, d)); }
                const float side = fabsf(fmodf(r * 9.f + an * 2.f, 1.f) - .5f) * 2.f;
                vein = mostf(vein, .35f * rise(.86f, 1.f, side));
            } else {
                const float side = fabsf(fmodf(u * 9.f - fabsf(v) * 9.f + 4.f, 1.f) - .5f) * 2.f;
                vein = mostf(1.f - rise(.004f, .013f, fabsf(v)), .55f * rise(.80f, 1.f, side));
            }
            const float blot = decal_fbm(x, y, f->size * .22f, 4, c->seed + (uint32_t)(f->turn * 997.f)), fine = decal_fbm(x, y, f->size * .035f, 3, c->seed + 9u);
            // Rolled up at its sides, and dry from its rim.
            const float lift = f->roll * across * across, shade = .80f + .34f * lift - .22f * vein * (1.f - f->dry) + .22f * (fine - .5f);
            V3 col = lerp(f->color, mul(f->color, .38f), withinf(rise(.52f, .80f, blot) * f->dry + rise(.80f, 1.f, across) * f->dry * .6f, 0.f, .9f));
            col = mul(lerp(col, f->vein, vein * .42f), shade);
            const float base = top->p[k];
            if (a > 0.f) {
                put_on(c, k, a, col, .62f + .25f * f->dry);
                c->high.p[k] = mixf(c->high.p[k], base + .0008f + f->size * (.05f * lift + .012f * (1.f - vein) * (.5f + blot)), a);
                if (a > .5f) top->p[k] = base + .0012f;
            }
            if (s > 0.f) { put_on(c, k, s, mul(f->vein, .55f), .8f); c->high.p[k] = mixf(c->high.p[k], base + .0016f, s); }
        }
    }
}
/// The shade each leaf throws on what is under it, already in the picture: a decal lies too flat to get one.
void decal_leaves(Canvas *c) {
    static const char *const AUTUMN[] = {"#a8571c", "#c07a24", "#8a3a16", "#b89a35", "#7a4a26", "#9c2f14", "#6b4a2c"}, *const BROWN[] = {"#6d4c30", "#80603f", "#563a24", "#8f7350", "#614a36"}, *const GREEN[] = {"#5f7a2c", "#4a6a26", "#7f9438", "#6b8433", "#90963f"},
        *const PETAL[] = {"#e9c3cb", "#f0d9da", "#dda2b0", "#f3e6e2"};
    const float w = c->wide;
    const bool petals = like(c, "petals"), brown = like(c, "brown"), green = like(c, "green"), needles = like(c, "needles");
    Luck l = {c->seed, 0};
    Field2 top = decal_none(c, 0.f);
    if (needles) {
        // Pine: in pairs, thousands, each a line.
        Strokes s = {0};
        const int n = 1100;
        for (int i = 0; i < n; i++) {
            const float a = luck_to(&l, 0.f, TAU), d = w * .46f * sqrtf(luck(&l)) * (.5f + .5f * luck(&l)), x = cosf(a) * d, y = sinf(a) * d, t = luck_to(&l, 0.f, TAU), long_ = w * luck_to(&l, .045f, .075f);
            for (int k = 0; k < 2; k++) { const float b = t + (k ? .10f : 0.f); PUSH(c->m, s, ((Stroke){x, y, x + cosf(b) * long_, y + sinf(b) * long_, w * .0016f, w * .0009f})); }
        }
        Field2 along;
        const Field2 off = decal_near(c, &s, w * .01f, &along);
        for (size_t i = 0; i < off.n; i++) {
            const float a = covers(c, off.p[i]);
            if (a <= 0.f) continue;
            const float own = noise_unit(noise_hash((int32_t)along.p[i], 5, 0, c->seed)), t = along.p[i] - floorf(along.p[i]);
            put_on(c, i, a, mul(lerp(dye(c, "#7a4e25"), decal_hex("#a87b42"), own), .55f + .6f * own + .25f * t), .8f);
            c->high.p[i] = a * w * .0022f * (1.f + own);
        }
        return;
    }
    const int n = petals ? 46 : 21 + (int)(luck(&l) * 9.f), sort = (int)(luck(&l) * 5.f);
    for (int i = 0; i < n; i++) {
        const float a = luck_to(&l, 0.f, TAU), d = w * .40f * sqrtf(luck(&l)) * (.55f + .45f * luck(&l)), size = w * (petals ? luck_to(&l, .035f, .055f) : luck_to(&l, .11f, .19f));
        Leaf2 f = {.x = cosf(a) * d, .y = sinf(a) * d, .turn = luck_to(&l, 0.f, TAU), .size = size, .bow = luck_to(&l, -.5f, .5f), .roll = luck_to(&l, .15f, 1.f), .kind = luck(&l) < .72f ? sort : (int)(luck(&l) * 4.99f)};
        f.dry = petals ? .15f : green ? .12f : withinf(.35f + .5f * luck(&l) + (float)c->ask->age * .4f - .15f, 0.f, 1.f);
        const float pick_ = luck(&l), pale = luck_to(&l, .75f, 1.2f);
        const char *of = petals ? PETAL[(int)(pick_ * 3.99f)] : brown ? BROWN[(int)(pick_ * 4.99f)] : green ? GREEN[(int)(pick_ * 4.99f)] : AUTUMN[(int)(pick_ * 6.99f)];
        if (petals) { f.kind = 3; f.bow *= .3f; }
        f.color = mul(dye(c, of), c->ask->colored ? pale : .6f + .4f * pale);
        f.vein = lerp(f.color, decal_hex(petals ? "#c98a98" : "#d9c08a"), .45f);
        // Its shadow first, on those below.
        Stroke sh = dab(f.x + size * .03f, f.y - size * .04f, size * .30f);
        for (size_t j = 0; j < c->h; j++) for (size_t q = 0; q < c->w; q++) {
            const float dx = at_x(c, q) - sh.ax, dy = at_y(c, j) - sh.ay;
            if (fabsf(dx) > size * .6f || fabsf(dy) > size * .6f) continue;
            const size_t k = j * c->w + q;
            if (c->there.p[k] > 0.f) c->color.p[k] = mul(c->color.p[k], 1.f - .38f * expf(-(dx * dx + dy * dy) / (size * size * .09f)));
        }
        one_leaf(c, &f, &top);
    }
}
