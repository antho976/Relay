// The flesh of a bird as shapes melted into each other, its skin, what of that each bone holds, and how feathers lie on it.
#include "bird/work.h"

static PathNode node(V3 at, float side, float over, float under, float square) { return (PathNode){at, {side, side, over, under}, square}; }
static void path(BodyMake *b, PathNodes n, V3 over, float e0, float e1, float melt, bool both) { body_put(b, as_path(path_new(b->m, n, over, (float[2]){e0, e1})), flesh_join(melt), both); }

/// One that turns through every way there is before and behind it, as a neck does: what is over it goes round with it.
static void bent(BodyMake *b, PathNodes n, float e0, float e1, float melt) {
    V3s over = {0};
    for (size_t i = 0; i < n.n; i++) { const V3 d = sub(AT(n, i + 1 < n.n ? i + 1 : i).at, AT(n, i ? i - 1 : 0).at); PUSH(b->m, over, unit(v3(0.f, d.c[2], -d.c[1]))); }
    body_put(b, as_path(path_laid(b->m, n, over, (float[2]){e0, e1})), flesh_join(melt), false);
}
/// Shares of the trunk's half depth over and under its line and of its half width, from the tail's root to the breast.
static const float TRUNK[9][4] = {{-.05f, .15f, .17f, .20f}, {.05f, .40f, .44f, .46f}, {.20f, .72f, .80f, .80f}, {.38f, .93f, 1.00f, .97f}, {.56f, 1.00f, 1.10f, 1.00f}, {.72f, .98f, 1.09f, .96f}, {.86f, .82f, .88f, .80f}, {.95f, .54f, .56f, .52f}, {1.01f, .24f, .24f, .24f}};
V3 bird_eye(const BirdPlan *p) {
    const BirdKind *k = &p->k;
    const V3 mid = add(p->skull, add(mul(p->up, k->eye.up * k->head.high), mul(p->ahead, .10f * k->head.long_)));
    // Where the way it looks leaves the skull, and so far in that a third of it stands out.
    const float r = 1.f / sqrtf(sq(p->look.c[0] / (.5f * k->head.wide)) + sq(p->look.c[1] / (.5f * k->head.long_)) + sq(p->look.c[2] / (.5f * k->head.high)));
    return add(mid, mul(p->look, r * (1.f - .10f * k->head.disc) - p->ball * .70f));
}
Fleshes bird_pieces(Mem *m, const BirdPlan *p) {
    const BirdKind *k = &p->k;
    BodyMake b = {.m = m, .threads = 1, .part = part_of(PART_TRUNK)};
    const float puff = 1.f + .10f * p->puff;
    PathNodes n = {0};
    for (int i = 0; i < 9; i++) PUSH(m, n, node(bird_trunk(p, TRUNK[i][0], 0.f), TRUNK[i][3] * k->wide * puff, TRUNK[i][1] * k->deep, TRUNK[i][2] * k->deep * puff, 2.1f));
    path(&b, n, p->over, .05f, .10f, .01f, false);
    // ---- the neck, from within the breast to within the skull, thicker where it leaves
    n = (PathNodes){0};
    // Out of the trunk in one line, not as a stalk put on it.
    PUSH(m, n, node(bird_trunk(p, .52f, 0.f), .80f * k->wide, .74f * k->deep, .78f * k->deep, 2.f));
    PUSH(m, n, node(bird_trunk(p, .68f, 0.f), .5f * (.86f * k->wide + k->neck.base), .5f * (.80f * k->deep + k->neck.base), .5f * (.88f * k->deep + k->neck.base), 2.f));
    for (int i = 0; i <= 12; i++) {
        const float t = (float)i / 12.f, r = k->neck.top + (k->neck.base - k->neck.top) * powf(1.f - t, 1.35f);
        if (!i) continue;
        PUSH(m, n, node(bird_neck(p, t), r, r, r, 2.f));
    }
    const float top = AT(n, n.n - 1).r[0];
    // An end must go down into what it ends in: two skins side by side swell where they melt, and stop swelling in a step.
    PUSH(m, n, node(lerp(p->neck[p->necks], p->skull, .60f), top * .62f, top * .62f, top * .62f, 2.f));
    PUSH(m, n, node(lerp(p->neck[p->necks], p->skull, 1.f), top * .22f, top * .22f, top * .22f, 2.f));
    b.part = part_of(PART_HEAD);
    bent(&b, n, .05f, .02f, .09f);
    // The throat, from under the beak down before the neck, so that feathers there fall in one line.
    n = (PathNodes){0};
    const float span = leastf(1.f, .34f / k->neck.long_);
    for (int i = 0; i <= 5; i++) {
        const float t = span * (float)i / 5.f, end = i == 5 ? .3f : i == 4 ? .78f : 1.f, r = k->neck.top + (k->neck.base - k->neck.top) * powf(t, 1.7f) * .6f;
        const V3 mid = bird_neck(p, i ? 1.f - .14f * span - .86f * t : 1.f), chin = add(p->skull, add(mul(p->ahead, .16f * k->head.long_), mul(p->up, -.12f * k->head.high)));
        const V3 on = sub(bird_neck(p, 1.f - .10f * span - .86f * t), bird_neck(p, 1.f - .18f * span - .84f * t)), front = unit(v3(0.f, -on.c[2], on.c[1]));
        PUSH(m, n, node(lerp(add(mid, mul(front, (.22f * r) * (1.f - t / span))), chin, i ? 0.f : 1.f), i ? r * .92f * end : .30f * k->head.wide, i ? r * .9f * end : .26f * k->head.high, i ? r * .9f * end : .26f * k->head.high, 2.f));
    }
    bent(&b, n, .04f, .02f, .06f);
    // ---- the head: a skull, the face running out to the beak, cheeks
    const float hl = k->head.long_, hh = k->head.high, hw = k->head.wide, disc = k->head.disc;
    const D3 level = {{0., 0., 0.}};
    body_egg(&b, p->skull, v3(.5f * hw, .5f * hl, .5f * hh), level, .06f * hh / .2f, false);
    const float far = len(sub(p->beak, p->skull));
    body_egg(&b, lerp(p->skull, p->beak, .52f), v3(leastf(.86f * k->beak.wide, .46f * hw), .64f * far, leastf(.92f * k->beak.high, .44f * hh)), level, .05f * hh / .2f, false);
    body_egg(&b, add(p->skull, v3(.24f * hw, -.10f * hl, -.16f * hh)), v3(.24f * hw, .30f * hl, .28f * hh), level, .05f, true);
    if (disc > 0.f) {
        // Two dishes side by side, a rim round them, and the ridge between down to the beak.
        const V3 face = add(p->skull, v3(.20f * hw, -.40f * hl, -.03f * hh));
        body_egg(&b, add(face, v3(0.f, .05f * hl, 0.f)), v3(.30f * hw, .14f * hl, .45f * hh), level, .035f, true);
        body_raise(&b, add(face, v3(.035f * hw, -.06f * hl, .02f * hh)), v3(.23f * hw, .30f * hl, .36f * hh), level, -.050f * disc, true);
        body_raise(&b, add(p->skull, v3(0.f, -.52f * hl, .10f * hh)), v3(.055f * hw, .25f * hl, .34f * hh), level, .030f * disc, false);
    }
    const V3 eye = bird_eye(p);
    // A brow that hangs over the eye, and the hollow the eye lies in.
    if (k->head.brow > 0.f) {
        const float w = k->head.brow;
        V3 line[3] = {add(eye, v3(-.10f * hw, -1.5f * p->ball, .95f * p->ball)), add(eye, v3(.30f * p->ball, -.2f * p->ball, (1.20f - .12f * w) * p->ball)), add(eye, v3(.05f * p->ball, 1.7f * p->ball, 1.0f * p->ball))};
        body_ridge(&b, line, 3, .75f * p->ball, .42f * p->ball * w, true);
    }
    // ---- the thighs in their feathers, down to the ankle or to the toes
    b.part = part_of(PART_LEG);
    const float boot = k->leg.boot, q = boot < 0.f ? .80f : 1.f;
    const V3 hip = p->leg[0], knee = p->leg[1], ankle = p->leg[2], foot = p->leg[3];
    n = (PathNodes){0};
    PUSH(m, n, node(lerp(hip, v3(.30f * hip.c[0], hip.c[1], bird_trunk(p, .42f, 0.f).c[2]), .8f), .08f * k->wide, .12f * k->deep, .12f * k->deep, 2.f));
    PUSH(m, n, node(hip, .34f * k->wide, .50f * k->deep * q, .50f * k->deep * q, 2.f));
    PUSH(m, n, node(lerp(hip, knee, .55f), .36f * k->wide, .50f * k->deep * q, .46f * k->deep * q, 2.f));
    PUSH(m, n, node(add(knee, v3(0.f, .03f, 0.f)), .31f * k->wide, .40f * k->deep * q, .42f * k->deep * q, 2.f));
    PUSH(m, n, node(lerp(knee, ankle, .42f), .22f * k->wide * q, .26f * k->deep * q, .30f * k->deep * q, 2.f));
    const float low = k->leg.thick * (boot >= 0.f ? 1.35f + .9f * boot : 1.02f), rag = .74f + .12f * boot;
    const float calf = boot > .5f ? .5f : boot > 0.f ? .25f : 0.f;
    PUSH(m, n, node(lerp(knee, ankle, boot < 0.f ? .72f : rag), mixed(low * 1.25f, .22f * k->wide, calf), mixed(low * 1.30f, .26f * k->deep, calf), mixed(low * 1.45f, .30f * k->deep, calf), 2.f));
    if (boot > 0.f) {
        PUSH(m, n, node(lerp(ankle, lerp(knee, foot, .6f), .40f), low * 1.3f, low * 1.35f, low * 1.4f, 2.f));
        const float end = k->leg.thick * (boot > .95f ? 1.05f : .66f);
        PUSH(m, n, node(lerp(ankle, foot, .5f * boot), low * 1.02f, low * 1.04f, low * 1.1f, 2.f));
        PUSH(m, n, node(lerp(ankle, foot, .97f * boot), end, end, end, 2.f));
    } else PUSH(m, n, node(lerp(knee, ankle, .97f), k->leg.thick * .9f, k->leg.thick * .9f, k->leg.thick * .9f, 2.f));
    path(&b, n, v3(0.f, -1.f, 0.f), .02f, .008f, .085f, true);
    return b.pieces;
}
FleshField bird_field(Mem *m, const BirdPlan *p, unsigned threads) { return flesh_field(m, bird_pieces(m, p), threads); }

// ---- its skin, of even triangles, finer at the head and down the legs
typedef struct { const BirdPlan *p; float by; } Sizes;
static float sized(const void *of, V3 at) {
    const Sizes *z = of;
    const BirdPlan *p = z->p;
    const float head = len(sub(at, p->skull)) / (.5f * p->k.head.long_), neck = p->k.neck.top;
    float s = leastf(.060f, leastf(.075f * p->k.head.long_ + .02f * mostf(head - 1.f, 0.f), .5f * neck + .12f * mostf(p->neck[0].c[2] - at.c[2] + .05f, 0.f)));
    const V3 left = v3(fabsf(at.c[0]), at.c[1], at.c[2]);
    s = leastf(s, .42f * p->ball + .22f * mostf(len(sub(left, bird_eye(p))) - 1.3f * p->ball, 0.f));
    const float shin = p->k.leg.thick * .75f;
    if (at.c[2] < p->leg[1].c[2]) s = leastf(s, shin + .10f * mostf(at.c[2] - p->leg[2].c[2] - .3f * p->k.leg.tibia, 0.f));
    return s * z->by;
}
static float middle(const void *of, V3 p) { (void)of; return p.c[0]; }
Rind bird_skin(Mem *m, const BirdPlan *p, const FleshField *f, float tris, unsigned threads) {
    const Box3 all = flesh_bounds(f);
    const float cell = withinf(leastf(p->k.leg.thick * .55f, p->k.neck.top * .22f), .0075f, .013f);
    const RindRoom r = {.at = v3(-2.f * cell, all.lo.c[1] - cell, all.lo.c[2] - cell), .axes = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)},
        .size = v3(all.hi.c[0] + 4.f * cell, all.hi.c[1] - all.lo.c[1] + 2.f * cell, all.hi.c[2] - all.lo.c[2] + 2.f * cell), .cell = cell};
    Mem step;
    mem_open(&step);
    Rind s = rind_of(&step, f, &r, threads);
    rind_keep(&step, &s, (PlaceNumber){middle, NULL}, cell * .3f, threads);
    rind_largest(&step, &s, bird_trunk(p, .5f, 0.f));
    Sizes z = {p, 1.f};
    z.by = sqrtf(rind_count(&s, (PlaceNumber){sized, &z}) / (tris * .5f));
    const Map3 none = {0};
    rind_even(&step, &s, f, (PlaceNumber){sized, &z}, 8, &none, false, threads);
    rind_mirror(&step, &s);
    MEM_KEEP(m, &step, MEM_ROOT(s));
    return s;
}

// ---- which bones hold a place
/// How far along a line of joints a place is, by joints, soft where two stretches are as near.
static float along(const V3 *line, size_t n, V3 at, float *off) {
    float near = FLT_MAX, sum = 0.f, all = 0.f, o[BIRD_NECKS + 6], t[BIRD_NECKS + 6];
    for (size_t i = 0; i + 1 < n; i++) {
        const V3 d = sub(line[i + 1], line[i]);
        float x = dot(sub(at, line[i]), d) / mostf(dot(d, d), 1e-9f);
        if (i) x = mostf(x, 0.f);
        if (i + 2 < n) x = leastf(x, 1.f);
        t[i] = (float)i + x, o[i] = len(sub(at, add(line[i], mul(d, x)))), near = leastf(near, o[i]);
    }
    for (size_t i = 0; i + 1 < n; i++) { const float w = expf(-(o[i] - near) / .035f); sum += w * t[i], all += w; }
    if (off) *off = near;
    return sum / all;
}
static void part_of_chain(Mem *m, const uint16_t *ids, size_t n, float s, const float *wide, float by, Shares *out) {
    // Each joint lets go over `wide` of the bones beside it.
    float had = 0.f;
    for (size_t i = n; i-- > 0;) {
        const float on = i ? ease(.5f + (s - (float)i) / wide[i]) : 1.f, w = on - had;
        if (on > had) { if (w * by > .004f) PUSH(m, *out, (Share){ids[i], w * by}); had = on; }
    }
}
/// What of a place is the leg's: all of it down the shin, none over the hip.
static float legs(const BirdPlan *p, V3 at, float *s) {
    const V3 q = v3(fabsf(at.c[0]), at.c[1], at.c[2]);
    float off, back;
    *s = along(p->leg, 4, q, &off);
    V3 line[2] = {bird_trunk(p, 0.f, 0.f), bird_trunk(p, 1.f, 0.f)};
    along(line, 2, at, &back);
    const float r = p->k.deep;
    // Past the knee all of it is the shin's, however near the belly or the other leg.
    const float apart = mostf(p->leg[0].c[0], .40f * p->k.wide), trunk = ease((back - .98f * r) / (.62f * r)) * ease(q.c[0] / (.91f * apart)), shin = ease((*s - 1.10f) / .50f) * ease((.70f * r - off) / (.34f * r)) * ease((q.c[0] / apart - .11f) / .59f);
    return ease((*s - .42f) / .75f) * ease((.95f * r - off) / (.45f * r)) * (trunk + (1.f - trunk) * shin);
}
Shares bird_hold(Mem *m, const BirdPlan *p, const SkelBones *b, V3 at) {
    Shares out = {0};
    float s;
    const float leg = legs(p, at, &s);
    if (leg > 0.f) {
        const bool left = at.c[0] > 0.f;
        const uint16_t ids[3] = {bird_id(b, left ? "thigh_l" : "thigh_r"), bird_id(b, left ? "calf_l" : "calf_r"), bird_id(b, left ? "foot_l" : "foot_r")};
        // Feathers that end at the ankle hang from the shin over it; only a boot down to the toes bends there.
        part_of_chain(m, ids, p->k.leg.boot > .5f ? 3 : 2, s, (const float[3]){.55f, .30f, .75f}, leg, &out);
    }
    if (leg < 1.f) {
        V3 line[BIRD_NECKS + 5];
        uint16_t ids[BIRD_NECKS + 5];
        size_t n = 0;
        const float r = .05f * p->k.deep;
        line[n] = bird_trunk(p, .36f, 0.f), ids[n++] = bird_id(b, "pelvis");
        line[n] = bird_trunk(p, .54f, r), ids[n++] = bird_id(b, "spine_01");
        line[n] = bird_trunk(p, .72f, r), ids[n++] = bird_id(b, "spine_02");
        for (size_t i = 0; i < p->necks; i++) { char name[16]; snprintf(name, sizeof name, "neck_%02zu", i + 1); line[n] = p->neck[i], ids[n++] = bird_id(b, name); }
        line[n] = p->neck[p->necks], ids[n++] = bird_id(b, "head");
        line[n] = p->beak;
        // A thick short neck bends over as much of itself as it is thick, not over its short bones.
        float wide[BIRD_NECKS + 5];
        for (size_t i = 0; i < n; i++) wide[i] = i ? mostf(1.1f, (i + 1 < n ? 1.7f : 1.1f + .5f * p->k.head.disc) * p->k.neck.base / (len(sub(line[i + 1], line[i - 1])))) : 1.1f;
        part_of_chain(m, ids, n, along(line, n + 1, at, NULL), wide, 1.f - leg, &out);
    }
    return out;
}

// ---- how its feathers lie
BirdLie bird_lie(const BirdPlan *p, V3 at, V3 n) {
    const BirdKind *k = &p->k;
    float s, off;
    const float leg = legs(p, at, &s);
    V3 line[BIRD_NECKS + 4];
    size_t many = 0;
    line[many++] = bird_trunk(p, -.05f, 0.f), line[many++] = bird_trunk(p, .45f, 0.f);
    for (size_t i = 0; i <= p->necks; i++) line[many++] = p->neck[i];
    const float t = along(line, many, at, &off), neck = t - 2.f, end = (float)p->necks;      // neck: joints on from its root
    const V3 way = sub(line[(size_t)withinf(t, 0.f, (float)(many - 2))], line[(size_t)withinf(t, 0.f, (float)(many - 2)) + 1]);
    const V3 from = sub(at, p->skull);
    const float ahead = dot(from, p->ahead) / (.5f * k->head.long_), high = dot(from, p->up) / (.5f * k->head.high), head = ease((neck - end + .55f) / .5f);
    V3 to = unit(way);
    // On the head away from the beak, down the cheeks and the nape.
    if (head > 0.f) to = unit(lerp(to, unit(add(sub(at, p->beak), v3(0.f, 0.f, -.12f * k->head.high))), head));
    if (leg > 0.f) to = unit(lerp(to, v3(0.f, .25f, -1.f), leg));
    to = sub(to, mul(n, dot(to, n)));
    to = len(to) > 1e-3f ? unit(to) : unit(cross(n, v3(1.f, 0.f, 0.f)));
    BirdLie o = {.way = to, .neck = neck / end};
    // Which way it faces: the back or the belly; on the neck the nape or the throat.
    const float up = dot(n, p->over), nape = n.c[1];
    if (k->leg.boot < 0.f && leg > .5f && s > (k->leg.boot < -.9f ? .62f : 1.6f)) o.zone = ZONE_BARE;
    else if (leg > .5f) o.zone = ZONE_THIGH;
    else if (head > .5f && k->head.disc > 0.f) o.zone = ahead < .30f ? (high > -.45f ? ZONE_CROWN : ZONE_NAPE) : high < -.86f ? ZONE_THROAT : ZONE_FACE;
    else if (head > .5f) o.zone = high > .18f - .12f * ahead ? ZONE_CROWN : high < -.42f && ahead > -.7f ? ZONE_THROAT : ZONE_FACE;
    else if (neck > -.35f) o.zone = nape + .35f * up > .10f ? (neck > .10f ? ZONE_NAPE : ZONE_BACK) : neck > .35f * end ? ZONE_THROAT : ZONE_BREAST;
    else if (up > .12f) o.zone = t < .42f ? ZONE_RUMP : ZONE_BACK;
    else o.zone = t < 1.30f ? ZONE_BELLY : ZONE_BREAST;
    const float body = .105f + .045f * ease(1.4f - t), small = .30f * k->head.long_ * (.45f + .30f * ease(-ahead));
    o.long_ = body + (leastf(small, body) - body) * ease((neck + .4f) / (.55f * end + .4f));
    // No longer than it can lie on what is thin.
    if (neck > 0.f) o.long_ = leastf(o.long_, 1.1f * (k->neck.top + (k->neck.base - k->neck.top) * powf(mostf(1.f - neck / end, 0.f), 1.35f)));
    if (leg > 0.f) o.long_ += (.090f - .045f * ease((s - 1.f) / .8f) - o.long_) * leg;
    o.long_ *= 1.f + .35f * p->puff;
    if (o.zone == ZONE_BARE) o.long_ = .035f;
    return o;
}
