// What went over it: footprints, printed with what was on the sole or pressed into soft ground, and tyres.
#include "decal/in.h"

/// A sole's outer and inner side by its length, 0 the heel's end, of its length.
static const float OUTER[13] = {0.f, .080f, .112f, .120f, .114f, .106f, .108f, .124f, .143f, .150f, .138f, .096f, 0.f}, INNER[13] = {0.f, .080f, .110f, .112f, .092f, .068f, .066f, .090f, .124f, .142f, .136f, .098f, 0.f};
static float side_of(const float *l, float t) {
    if (t <= 0.f || t >= 1.f) return 0.f;
    const float x = t * 12.f, f = x - floorf(x);
    const size_t i = (size_t)x;
    // Round at its ends, not pointed.
    if (i == 0) return l[1] * sqrtf(1.f - (1.f - f) * (1.f - f));
    if (i == 11) return l[11] * sqrtf(1.f - f * f);
    return l[i] + (l[i + 1] - l[i]) * f * f * (3.f - 2.f * f);
}
/// How far inside the edge of a sole a place is, `u` outward and `t` along, of its length.
static float in_sole(float u, float t) { return mostf(-1.f, leastf(u >= 0.f ? side_of(OUTER, t) - u : side_of(INNER, t) + u, leastf(t, 1.f - t) * 1.6f)); }
/// How high its pattern stands there, 0 to 1.
static float tread(const Canvas *c, float u, float t, float in) {
    const bool heel = t < .27f;
    if (t > .27f && t < .335f) return 0.f;                                       // the arch does not touch
    if (like(c, "shoe")) {
        const float wave_ = fabsf(fmodf(t * 26.f + .55f * sinf(u * 62.f) + 9.f, 1.f) - .5f) * 2.f, rim = rise(.010f, .013f, in) * rise(.021f, .017f, in);
        const float ring = fabsf(hypotf(u, (t - (heel ? .14f : .72f)) * .8f) - (heel ? .045f : .065f)), swirl = rise(.006f, .004f, ring);
        return mostf(rise(.012f, .009f, in), mostf(rim * 0.f + rise(.38f, .55f, wave_) * rise(.022f, .026f, in), swirl));
    }
    // A boot's blocks: a row down each side, bars between them.
    const float step_ = heel ? .062f : .070f, k = t / step_, f = fabsf(k - floorf(k) - .5f) * 2.f;
    const float edge = rise(.86f, .70f, f) * rise(.046f, .042f, in);
    const float v = (t + fabsf(u) * .55f) / (step_ * 1.06f), g = fabsf(v - floorf(v) - .5f) * 2.f, mid = rise(.70f, .55f, g) * rise(.050f, .056f, in);
    return mostf(edge, mid);
}
static void press(Canvas *c, const Field2 *foot, const Field2 *deep, bool pressed) {
    const V3 col = dye(c, pressed ? "#5a4733" : "#6e5f4b");
    const float w = c->tall, age = (float)c->ask->age;
    if (!pressed) {
        for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
            const size_t k = j * c->w + i;
            if (mostf(foot->p[k], deep->p[k]) <= 0.f) continue;
            // It came off the sole in patches, more where the weight was.
            const float x = at_x(c, i), y = at_y(c, j), bald = decal_fbm(x, y, w * .16f, 5, c->seed + 1u), grain = decal_fbm(x, y, w * .012f, 3, c->seed + 2u);
            // Between the treads a film of it, so that a print still is one from across a street.
            const float hold = rise(.20f + age * .30f, .44f + age * .30f, bald * .8f + grain * .28f) * (.70f + .3f * grain), there = mostf(foot->p[k], deep->p[k] * (.30f + .35f * bald)) * hold;
            put_on(c, k, there * .95f, mul(col, .65f + .6f * grain + .15f * bald), wet_of(c, .88f));
            c->high.p[k] = there * w * .0022f * (.4f + grain);
        }
        return;
    }
    // Pressed in: sharp walls, crumbs along them, what was pushed out stands round it.
    Field2 all = decal_none(c, 0.f);
    for (size_t i = 0; i < all.n; i++) all.p[i] = mostf(foot->p[i], deep->p[i]);
    const Field2 off = decal_edge(c, &all);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), d = off.p[k], grain = decal_fbm(x, y, w * .014f, 4, c->seed + 2u), cloud = decal_fbm(x, y, w * .09f, 4, c->seed + 3u), reach = w * (.022f + .045f * cloud);
        const Cells2 q = decal_cells(x, y, w * .020f, c->seed + 4u);
        const float rim = d > 0.f ? rise(reach, 0.f, d) * rise(0.f, w * .006f, d) : 0.f, crumb = d > -w * .004f && q.own > .55f ? rise(.40f, .08f, q.near) * rise(reach * 1.5f, 0.f, d) : 0.f;
        const float there = mostf(all.p[k], mostf(rise(reach * 1.3f, reach * .2f, d) * .85f, crumb));
        if (there <= 0.f) continue;
        const float in = all.p[k], down = in * (.45f + .55f * foot->p[k]);
        put_on(c, k, there, mul(col, (.62f + .7f * grain) * (1.f - .42f * down) * (1.f + .25f * crumb + .2f * rim)), mixf(.96f, .42f, in * wet_of(c, .15f)));
        c->high.p[k] = -w * .030f * down + w * .009f * rim * (.5f + cloud) + w * .008f * crumb + w * .003f * (grain - .5f);
    }
}
void decal_steps(Canvas *c) {
    const bool right = c->nth % 2, pressed = !strcmp(c->ask->kind->name, "imprint");
    const float len_ = c->tall * (pressed ? .82f : .94f);          // room for what is pushed out round it
    Luck l = {c->seed, 0};
    Field2 foot = decal_none(c, 0.f), deep = decal_none(c, 0.f);
    if (like(c, "bare") || like(c, "paw") || like(c, "hoof")) {
        Strokes s = {0};
        const float m_ = right ? 1.f : -1.f;
        // Along x is outward from the body, of the length of it.
#define PAD(x_, y_, a, b, r0, r1) PUSH(c->m, s, ((Stroke){(x_) * m_ * len_, ((y_) - .5f) * len_, (a) * m_ * len_, ((b) - .5f) * len_, (r0) * len_, (r1) * len_}))
        if (like(c, "bare")) {
            PAD(0.f, .105f, .004f, .17f, .092f, .080f);
            PAD(.055f, .24f, .070f, .45f, .036f, .046f);
            PAD(.060f, .60f, -.045f, .66f, .070f, .085f);
            PAD(.02f, .66f, .075f, .60f, .070f, .058f);
            PAD(-.090f, .885f, -.088f, .915f, .046f, .046f); PAD(-.020f, .905f, -.018f, .925f, .029f, .028f); PAD(.036f, .880f, .038f, .896f, .026f, .025f); PAD(.082f, .840f, .084f, .853f, .024f, .023f); PAD(.120f, .788f, .121f, .798f, .022f, .021f);
        } else if (like(c, "paw")) {
            PAD(-.10f, .28f, 0.f, .38f, .135f, .13f); PAD(.10f, .28f, 0.f, .38f, .135f, .13f);
            PAD(-.30f, .50f, -.32f, .57f, .095f, .080f); PAD(.30f, .50f, .32f, .57f, .095f, .080f); PAD(-.125f, .68f, -.13f, .76f, .100f, .080f); PAD(.125f, .68f, .13f, .76f, .100f, .080f);
            PAD(-.355f, .705f, -.365f, .74f, .020f, .008f); PAD(.355f, .705f, .365f, .74f, .020f, .008f); PAD(-.135f, .905f, -.138f, .945f, .021f, .008f); PAD(.135f, .905f, .138f, .945f, .021f, .008f);
        } else {
            for (int k = 0; k < 14; k++) { const float a = -.35f + (float)k / 14.f * (3.84159f), b = -.35f + (float)(k + 1) / 14.f * (3.84159f); PAD(cosf(a) * .36f, .46f + sinf(a) * .42f, cosf(b) * .36f, .46f + sinf(b) * .42f, .062f, .062f); }
            PAD(-.10f, .20f, 0.f, .52f, .055f, .022f); PAD(.10f, .20f, 0.f, .52f, .055f, .022f);
        }
#undef PAD
        const bool paw = like(c, "paw");
        const Field2 off = paw ? decal_blend(c, &s, len_ * .014f) : decal_blend(c, &s, len_ * .012f);
        for (size_t i = 0; i < foot.n; i++) { foot.p[i] = covers(c, off.p[i]); deep.p[i] = foot.p[i]; }
    } else for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        // Two by two each way, for its blocks have sharp edges.
        float s = 0.f, d = 0.f;
        for (int q = 0; q < 4; q++) {
            const float u = (at_x(c, i) + ((float)(q & 1) - .5f) * .5f * c->px) / len_ * (right ? 1.f : -1.f), t = (at_y(c, j) + ((float)(q >> 1) - .5f) * .5f * c->px) / len_ + .5f, bow = u - .012f * sinf(t * 3.f), in = in_sole(bow, t);
            if (in <= 0.f) continue;
            d += .25f * (t > .27f && t < .335f ? .55f : 1.f);
            s += .25f * tread(c, bow, t, in);
        }
        foot.p[j * c->w + i] = s;
        deep.p[j * c->w + i] = d;
    }
    (void)l;
    press(c, &foot, &deep, pressed);
}

/// A pattern that meets itself end to end: near its upper end it goes over into what is below its lower one.
float decal_round(const Canvas *c, float x, float y, float size, float stretch, int octaves, uint32_t seed) {
    const float all = (float)c->h * c->px, s = rise(all * .20f, all * .5f, y), a = decal_fbm(x, y * stretch, size, octaves, seed);
    return s <= 0.f ? a : mixf(a, decal_fbm(x, (y - all) * stretch, size, octaves, seed), s);
}
void decal_tyre(Canvas *c) {
    const bool skid = like(c, "skid"), pressed = like(c, "mud");
    const float w = c->wide * .92f, all = (float)c->h * c->px;
    // As many blocks as fit its length.
    const float step_ = all / floorf(all / (w * .19f) + .5f);
    Field2 foot = decal_none(c, 0.f), deep = decal_none(c, 0.f);
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), u = x / w * 2.f, au = fabsf(u);
        if (au > 1.05f) continue;
        if (skid) {
            // Rubber laid down by a wheel that stood still: darker at its shoulders, in fine lines.
            const float line_ = decal_fbm(x, (float)c->nth * .1f, w * .022f, 3, c->seed + 1u), broad = decal_round(c, x, y, w * .5f, .3f, 5, c->seed + 2u), grain = decal_round(c, x, y, w * .035f, 1.f, 4, c->seed + 3u), rib = .5f + .5f * sinf(u * 13.f);
            const float side = rise(1.f, .93f, au), heavy = .42f + .40f * rise(.35f, .85f, au) + .10f * rib;
            const float there = side * withinf(heavy * (.45f + .8f * line_) * (.45f + .85f * broad) * 1.25f, 0.f, 1.f) * rise(.16f, .52f, grain + .30f * broad);
            put_on(c, k, there * (1.f - .45f * (float)c->ask->age), mul(dye(c, "#15130f"), .8f + .6f * grain), .72f + .16f * grain);
            continue;
        }
        const float shift = u > 0.f ? .5f : 0.f, v = (y + au * w * .20f) / step_ + shift, f = fabsf(v - floorf(v) - .5f) * 2.f, groove = fabsf(au - .42f), cut = c->px / w * 3.f;
        float block = rise(.80f, .80f - c->px / step_ * 5.f, f) * rise(.040f, .040f + cut, groove) * rise(.018f, .018f + cut, au) * rise(1.f, 1.f - cut, au);
        const float v2 = (y - au * w * .3f) / step_ * 2.f + shift, sipe = fabsf(v2 - floorf(v2) - .5f) * 2.f;
        block *= au < .42f ? 1.f : rise(.96f, .90f, sipe);
        foot.p[k] = block;
        deep.p[k] = rise(1.f, 1.f - cut, au);
    }
    if (skid) return;
    const V3 col = dye(c, pressed ? "#5a4733" : "#857055");
    for (size_t j = 0; j < c->h; j++) for (size_t i = 0; i < c->w; i++) {
        const size_t k = j * c->w + i;
        const float x = at_x(c, i), y = at_y(c, j), u = fabsf(x) / w * 2.f, grain = decal_round(c, x, y, w * .03f, 1.f, 4, c->seed + 5u), cloud = decal_round(c, x, y, w * .3f, 1.f, 5, c->seed + 6u);
        if (!pressed) {
            const float there = foot.p[k] * rise(.26f, .58f, cloud * .75f + grain * .35f) * (.6f + .4f * grain);
            put_on(c, k, there * .92f, mul(col, .65f + .65f * grain), .9f);
            c->high.p[k] = there * .0006f;
            continue;
        }
        const float bank = rise(1.f, 1.03f, u) * rise(1.13f + .10f * cloud, 1.04f, u), there = mostf(deep.p[k], bank);
        if (there <= 0.f) continue;
        put_on(c, k, there, mul(col, (.6f + .7f * grain) * (1.f - .35f * deep.p[k] * (.4f + .6f * foot.p[k]) + .15f * bank)), mixf(.95f, .35f, deep.p[k] * wet_of(c, .3f)));
        c->high.p[k] = -w * .055f * deep.p[k] * (.35f + .65f * foot.p[k]) + w * .035f * bank * (.5f + cloud) + w * .010f * (grain - .5f);
    }
}
