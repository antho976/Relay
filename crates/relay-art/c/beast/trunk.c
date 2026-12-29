// src/rig/beast/body.rs in C: a beast's body as shapes melted into each other: trunk, neck and tail along their curves, legs through their
// joints, feet, and over them the muscles and bones that show under a short coat.
#include "beast/work.h"

#define UP v3(0.f, 0.f, 1.f)
#define AHEAD v3(0.f, -1.f, 0.f)
#define LEVEL ((D3){{0., 0., 0.}})

static void laid(BodyMake *b, PathNodes nodes, V3 over, float e0, float e1, float melt, bool both) { body_put(b, as_path(path_new(b->m, nodes, over, (float[2]){e0, e1})), flesh_join(melt), both); }
static PathNode node(V3 at, float r0, float r1, float r2, float r3, float square) { return (PathNode){at, {r0, r1, r2, r3}, square}; }
static PathNode round_node(V3 at, float r) { return node(at, r, r, r, r, 2.f); }

V3s trunk_neck(Mem *m, const BeastPlan *p) {
    V3s out = {0};
    for (size_t i = 0; i < p->back.n; i++) {
        const BackAt *b = &AT(p->back, i);
        if (!strncmp(b->name, "neck", 4) || !strcmp(b->name, "head")) PUSH(m, out, aside(b->at.c[0], b->at.c[1], 0.f));
    }
    if (out.n < 2) give_up("a beast with no neck");
    return out;
}
/// The middle of the neck at a share of the way from its first joint to the head.
static V3 neck_at(V3s line, float t) {
    float x = t * (float)(line.n - 1);
    size_t i = place((double)x);
    if (i > line.n - 2) i = line.n - 2;
    return lerp(AT(line, i), AT(line, i + 1), x - (float)i);
}

/// The skin raised along a line of the side view, thickest in its middle, with a furrow at its edges.
typedef struct { V2s line; Floats far; float whole, wide, high; } Raised;
static float strap_at(const void *of, V3 p) {
    const Raised *s = of;
    if (p.c[0] <= 0.f) return 0.f;
    float q[2] = {-p.c[1], p.c[2]}, near = FLT_MAX, along = 0.f;
    for (size_t i = 0; i + 1 < s->line.n; i++) {
        const float *a = AT(s->line, i).c, *b = AT(s->line, i + 1).c;
        float d[2] = {b[0] - a[0], b[1] - a[1]}, e[2] = {q[0] - a[0], q[1] - a[1]};
        float t = withinf((e[0] * d[0] + e[1] * d[1]) / mostf(d[0] * d[0] + d[1] * d[1], 1e-9f), 0.f, 1.f);
        float o = sqrtf(sq(e[0] - d[0] * t) + sq(e[1] - d[1] * t));
        if (o < near) near = o, along = (AT(s->far, i) + (AT(s->far, i + 1) - AT(s->far, i)) * t) / s->whole;
    }
    float r = near / s->wide;
    if (r > 1.6f) return 0.f;
    // A belly between two tendons.
    float belly = powf(mostf(along * (1.f - along) * 4.f, 0.f), 0.6f) * 0.85f + 0.15f;
    float bump = r < 1.f ? (1.f - r * r) * (1.f - r * r) : 0.f, furrow = expf(-sq((r - 1.05f) / 0.28f));
    return s->high * belly * (bump - 0.30f * furrow) * ease(p.c[0] / 0.05f);
}
static void strap(BodyMake *b, V2s line, float wide, float high) {
    Mem *m = b->m;
    struct { Raised *p; size_t n, cap; } one = {0};
    PUSH(m, one, (Raised){.line = line, .wide = wide, .high = high});
    Raised *s = one.p;
    PUSH(m, s->far, 0.f);
    for (size_t i = 0; i + 1 < line.n; i++) {
        V2 u = AT(line, i), w = AT(line, i + 1);
        PUSH(m, s->far, AT(s->far, i) + sqrtf(sq(w.c[0] - u.c[0]) + sq(w.c[1] - u.c[1])));
    }
    s->whole = AT(s->far, s->far.n - 1);
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    for (size_t i = 0; i < line.n; i++) for (int k = 0; k < 2; k++) {
        float x = AT(line, i).c[k];
        lo[k] = leastf(lo[k], x - wide * 1.6f), hi[k] = mostf(hi[k], x + wide * 1.6f);
    }
    Form f = {.is = FORM_EGG, .a = aside((lo[0] + hi[0]) / 2.f, (lo[1] + hi[1]) / 2.f, 0.2f), .b = v3(0.2f, (hi[0] - lo[0]) / 2.f, (hi[1] - lo[1]) / 2.f), .turn = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), UP}};
    body_put(b, as_form(f), (FleshWhat){.is = FLESH_PRESS, .press = strap_at, .of = s}, true);
}

/// A leg down to its elbow or stifle, and from there on: apart, so that the hollow of the bend is where the two meet.
static void leg(BodyMake *b, const V3 *joints, size_t n, Row5s rings, float first, float melt) {
    PathNodes up = {0}, low = {0};
    for (size_t i = 0; i < rings.n; i++) {
        const float *r = AT(rings, i).c;
        PathNode k = node(plan_along(joints, n, r[0]), r[1], r[2], r[3], r[4], 2.f);
        if (r[0] <= 1.f) PUSH(b->m, up, k);
        if (r[0] >= 1.f) PUSH(b->m, low, k);
    }
    const float *r = AT(up, up.n - 1).r;
    laid(b, up, AHEAD, first, leastf(r[2], r[3]) * 0.7f, melt, true);
    laid(b, low, AHEAD, leastf(r[2], r[3]) * 0.8f, 0.015f, melt, true);
}

/// How far apart its toes are, in widths of the paw, so far along from their knuckles (0) to their ends (1).
float trunk_apart(float at, bool furred) { at = withinf(at, 0.f, 1.f); return furred ? 0.45f + 0.04f * at : 0.44f + 0.19f * at; }

/// Toes in a fan before the knuckle, their pads and the large pad behind them. `claws`: where each claw starts. `furred`: hair and skin hold
/// the toes together, and only their ends stand apart; else they are fingers.
static void paw(BodyMake *b, V3 knuckle, V3 tip, float wide, float toe, bool fore, bool furred, Claws *claws) {
    float long_ = mostf(knuckle.c[1] - tip.c[1], 0.01f), kz = knuckle.c[2];
    float ahead = furred ? -0.24f : -0.22f, half = furred ? 0.44f : 0.46f, melt0 = furred ? 0.42f : 0.40f, melt1 = furred ? 0.13f : 0.22f;
    body_egg(b, add(knuckle, v3(0.f, ahead * long_, -kz * 0.28f)), v3(wide * (furred ? 0.74f : 0.84f), long_ * half, kz * (furred ? 0.70f : 0.64f)), LEVEL, toe * (furred ? 0.6f : 0.8f), true);
    static const float TOES[4] = {-1.5f, -0.5f, 0.5f, 1.5f};
    for (int k = 0; k < 4; k++) {
        float x = TOES[k];
        bool inner = fabsf(x) < 1.f;
        float far = inner ? 1.f : furred ? 0.77f : 0.76f, r = toe * (inner ? 1.f : 0.94f);
        V3 from = add(knuckle, v3(x * wide * trunk_apart(0.f, furred), -0.05f * long_, -0.12f * kz));
        V3 to = v3(knuckle.c[0] + (tip.c[0] - knuckle.c[0]) + x * wide * trunk_apart(1.f, furred), knuckle.c[1] - long_ * far, r * 1.02f);
        // Up over the toe's middle joint, then down to its end.
        V3 bend = v3((from.c[0] + to.c[0]) / 2.f, from.c[1] + (to.c[1] - from.c[1]) * (furred ? 0.56f : 0.52f), r * 1.02f + (kz - r) * (furred ? 0.72f : 0.74f));
        body_bar(b, from, bend, r * 0.92f, r * 0.98f, toe * melt0, true);
        body_bar(b, bend, to, r * 0.98f, r * (furred ? 1.04f : 1.02f), toe * melt1, true);
        // Its pad.
        body_egg(b, v3(to.c[0], to.c[1] + r * 0.35f, r * 0.42f), v3(r * 0.80f, r * 1.25f, r * 0.42f), LEVEL, toe * 0.15f, true);
        // The claw comes out of a sheath on the toe's end, over its pad, and its root lies well inside.
        if (furred) body_bar(b, add(to, v3(0.f, -r * 0.10f, r * 0.48f)), add(to, v3(x * r * 0.05f, -r * 1.02f, r * 0.34f)), r * 0.50f, r * 0.38f, toe * 0.16f, true);
        V3 root = furred ? v3(x * r * 0.05f, -r * 0.30f, r * 0.40f) : v3(0.f, -r * 0.72f, r * 0.10f);
        PUSH(b->m, *claws, (Claw){.at = add(to, root), .way = v3(x * 0.05f, -1.f, furred ? 0.02f : 0.12f), .long_ = fore ? 1.f : 0.8f, .thick = furred ? 0.82f : 1.f, .fore = fore});
    }
    body_egg(b, v3(knuckle.c[0], knuckle.c[1] - long_ * 0.26f, toe * 0.45f), v3(wide * 0.62f, long_ * 0.27f, toe * 0.46f), LEVEL, toe * 0.2f, true);
}

/// Three toes spread on the ground, thick at their joints; the inner one's claw is held up off it, and a small one goes back.
static void talon(BodyMake *b, V3 knuckle, V3 tip, float wide, float toe, Claws *claws) {
    float long_ = mostf(knuckle.c[1] - tip.c[1], 0.01f), kz = knuckle.c[2];
    body_egg(b, add(knuckle, v3(0.f, -0.06f * long_, -kz * 0.25f)), v3(wide * 0.62f, long_ * 0.26f, kz * 0.66f), LEVEL, toe, true);
    static const float TOES[3][3] = {{-0.62f, 0.72f, 0.94f}, {0.06f, 1.06f, 1.f}, {0.66f, 0.86f, 0.92f}};
    for (int k = 0; k < 3; k++) {
        float x = TOES[k][0], far = TOES[k][1], r = toe * TOES[k][2], up = x < -0.5f ? 1.35f : 0.f;
        V3 from = add(knuckle, v3(x * wide * 0.45f, -0.04f * long_, -0.18f * kz));
        V3 to = v3(knuckle.c[0] + (tip.c[0] - knuckle.c[0]) + x * wide * 1.25f, knuckle.c[1] - long_ * far, r * (1.02f + up));
        V3 bend = v3((from.c[0] + to.c[0]) / 2.f, from.c[1] + (to.c[1] - from.c[1]) * 0.50f, r * 1.10f + (kz - r) * 0.42f + r * up * 0.7f);
        body_bar(b, from, bend, r * 1.04f, r * 0.96f, toe * 0.6f, true);
        body_bar(b, bend, to, r * 0.96f, r * 0.90f, toe * 0.35f, true);
        // A pad under each of its joints.
        static const float PADS[3] = {0.12f, 0.55f, 0.96f};
        if (up == 0.f) for (int i = 0; i < 3; i++) { V3 q = lerp(bend, to, PADS[i]); body_egg(b, v3(q.c[0], q.c[1], r * 0.52f), v3(r * 0.92f, r * 1.15f, r * 0.52f), LEVEL, toe * 0.25f, true); }
        V3 way = unit(sub(to, bend));
        PUSH(b->m, *claws, (Claw){.at = add(to, v3(way.c[0] * r * 0.5f, way.c[1] * r * 0.5f, r * 0.15f)), .way = v3(way.c[0], way.c[1], up > 0.f ? 0.55f : 0.10f), .long_ = up > 0.f ? 1.7f : 1.f, .thick = up > 0.f ? 1.5f : 1.15f});
    }
    V3 back = add(knuckle, v3(-wide * 0.34f, long_ * 0.30f, -0.35f * kz)), end = v3(back.c[0] - wide * 0.10f, back.c[1] + long_ * 0.16f, toe * 0.9f);
    body_bar(b, add(knuckle, v3(-wide * 0.2f, 0.05f * long_, 0.10f * kz)), end, toe * 0.62f, toe * 0.55f, toe * 0.5f, true);
    PUSH(b->m, *claws, (Claw){.at = end, .way = v3(-0.25f, 0.9f, -0.05f), .long_ = 0.6f, .thick = 0.8f});
}

/// Three fingers that hang, spread, each with its claw.
static void fingers(BodyMake *b, V3 wrist, V3 knuckle, V3 tip, float wide, Claws *claws) {
    V3 along = sub(tip, knuckle);
    body_egg(b, lerp(wrist, knuckle, 0.75f), v3(wide * 0.55f, wide * 0.62f, wide * 0.55f), LEVEL, wide * 0.4f, true);
    static const float EACH[3][2] = {{-0.8f, 0.78f}, {0.f, 1.05f}, {0.8f, 0.92f}};
    for (int k = 0; k < 3; k++) {
        float x = EACH[k][0], far = EACH[k][1], r = wide * 0.27f;
        V3 from = add(knuckle, v3(x * wide * 0.42f, 0.f, 0.f));
        V3 bend = add(from, v3(x * wide * 0.30f, along.c[1] * 0.62f * far, along.c[2] * 0.30f * far)), to = add(from, v3(x * wide * 0.34f, along.c[1] * 0.92f * far, along.c[2] * far));
        body_bar(b, from, bend, r * 1.05f, r, r * 0.7f, true);
        body_bar(b, bend, to, r, r * 0.88f, r * 0.4f, true);
        PUSH(b->m, *claws, (Claw){.at = to, .way = unit(sub(to, bend)), .long_ = 0.72f, .thick = 0.9f, .fore = true});
    }
}

/// The wall of a hoof, wider at the floor, its sole flat.
static void hoof(BodyMake *b, V3 top, V3 tip, float wide) {
    PathNodes n = {0};
    PUSH(b->m, n, node(top, wide * 0.72f, wide * 0.72f, wide * 0.78f, wide * 0.78f, 2.2f));
    PUSH(b->m, n, node(lerp(top, v3(top.c[0], lerp(top, tip, 0.45f).c[1], 0.f), 0.55f), wide * 0.86f, wide * 0.86f, wide * 0.98f, wide * 0.98f, 2.2f));
    PUSH(b->m, n, node(v3(top.c[0], lerp(top, tip, 0.62f).c[1], 0.f), wide * 1.0f, wide * 1.0f, wide * 1.20f, wide * 1.20f, 2.2f));
    laid(b, n, AHEAD, wide * 0.3f, 0.002f, wide * 0.10f, true);
}

/// The ring of a leg nearest to its second joint, half as thick across.
static float ring_at_2(Row5s rings, float none) {
    if (!rings.n) return none;
    size_t k = 0;
    for (size_t i = 1; i < rings.n; i++) if (rank(fabsf(AT(rings, i).c[0] - 2.f)) < rank(fabsf(AT(rings, k).c[0] - 2.f))) k = i;
    return (AT(rings, k).c[1] + AT(rings, k).c[2]) / 2.f;
}
static V3 under(const PathNode *n, V3 over) { return add(n->at, mul(over, -0.45f * n->r[3])); }

static void neck(const BeastPlan *p, const BeastHead *h, BodyMake *b) {
    Mem *m = b->m;
    V3s line = trunk_neck(m, p);
    PathNodes nodes = {0};
    for (size_t i = 0; i < p->neck.n; i++) { const float *n = AT(p->neck, i).c; PUSH(m, nodes, node(neck_at(line, n[0]), n[3], n[3], n[1], n[2], 2.f)); }
    size_t n = nodes.n;
    PathNode before = AT(nodes, n - 2), last = AT(nodes, n - 1), second = AT(nodes, 1);
    // It ends inside the skull, thinner than that: one that stopped where the head begins would be a collar behind the ears.
    if (p->skull.fang > 0.01f && p->skull.ear_size[0] > 0.f) {
        V3 way = unit(add(unit(sub(last.at, before.at)), h->ahead));
        PUSH(m, nodes, node(add(last.at, mul(way, 0.17f * h->long_)), last.r[0] * 0.62f, last.r[1] * 0.62f, last.r[2] * 0.62f, last.r[3] * 0.62f, 2.f));
    }
    laid(b, nodes, v3(0.f, 0.6f, 1.f), 0.12f, 0.05f, 0.09f, false);
    // The throat, from under the jaw to the neck's front.
    V3 along = unit(sub(AT(line, line.n - 1), AT(line, line.n - 2))), over = unit(v3(0.f, -along.c[2], along.c[1]));
    if (over.c[2] < 0.f) over = mul(over, -1.f);
    HeadLine o = beast_outline(h, 0.17f);
    body_bar(b, beast_head_p(h, 0.f, 0.17f, o.bottom * 0.52f), under(&before, over), leastf(o.half * 0.62f, -o.bottom * 0.62f) * h->long_, before.r[3] * 0.60f, 0.05f, false);
    // The two long muscles from the skull to the breast bone, which fill the angle between throat and chest.
    if (p->trunk.n > 3 && plan_four(p)) {
        const float *t = AT(p->trunk, p->trunk.n - 3).c;
        V3 end = aside(t[0], t[1] - 0.45f * t[3], t[4] * 0.42f), a = under(&second, over);
        body_bar(b, add(a, v3(t[4] * 0.36f, 0.f, 0.f)), end, second.r[0] * 0.44f, t[3] * 0.33f, 0.09f, true);
    }
}

static void feet(const BeastPlan *p, BodyMake *b, V3 hock, Claws *claws) {
    V3 knuckle = joint(p->fore[4]), tip = joint(p->fore[5]), knuckle2 = joint(p->hind[3]), tip2 = joint(p->hind[4]);
    bool furred = p->skull.ear_size[0] > 0.f;
    float wide = p->foot.wide, toe = p->foot.toe;
    switch (p->foot.is) {
        case FOOT_PAW: {
            if (plan_flat(p)) {
                // The heel behind and the sole to the toes, on the floor.
                b->part = part_of(PART_LEG);
                float x = hock.c[0], back = hock.c[1];
                const float SOLE[4][5] = {{x, back + 0.050f, 0.030f, wide * 0.46f, 0.040f}, {x, back, 0.034f, wide * 0.52f, 0.060f},
                    {(x + knuckle2.c[0]) / 2.f, (back + knuckle2.c[1]) / 2.f, 0.030f, wide * 0.66f, 0.050f}, {knuckle2.c[0], knuckle2.c[1], 0.026f, wide * 0.82f, 0.034f}};
                PathNodes n = {0};
                for (int i = 0; i < 4; i++) PUSH(b->m, n, node(v3(SOLE[i][0], SOLE[i][1], SOLE[i][2]), SOLE[i][3], SOLE[i][3], SOLE[i][4], SOLE[i][2] + 0.001f, 2.4f));
                laid(b, n, UP, 0.022f, 0.03f, 0.035f, true);
            }
            b->part = part_of(PART_ARM);
            paw(b, knuckle, tip, wide, toe, true, furred, claws);
            // The dew claw and the pad behind the wrist.
            V3 wrist = joint(p->fore[3]);
            if (furred) {
                // The wrist's small bone behind it and the ends of the forearm's two beside it; the sinew that goes down from there, and the
                // one down the front.
                float r = ring_at_2(p->fore_r, 0.025f);
                body_egg(b, add(wrist, v3(0.f, 0.98f * r, 0.10f * r)), v3(0.46f * r, 0.50f * r, 0.62f * r), LEVEL, 0.5f * r, true);
                for (int i = 0; i < 2; i++) body_egg(b, add(wrist, v3((i ? 0.90f : -0.86f) * r, 0.05f * r, 0.42f * r)), v3(0.34f * r, 0.50f * r, 0.60f * r), LEVEL, 0.5f * r, true);
                body_bar(b, add(wrist, v3(0.f, 0.92f * r, -0.30f * r)), add(knuckle, v3(0.f, 0.70f * r, 0.40f * r)), 0.32f * r, 0.36f * r, 0.35f * r, true);
                body_bar(b, add(wrist, v3(0.f, -0.88f * r, -0.60f * r)), add(knuckle, v3(0.f, -0.62f * r, 0.70f * r)), 0.24f * r, 0.26f * r, 0.40f * r, true);
            }
            body_egg(b, add(wrist, v3(0.004f, AT(p->fore_r, p->fore_r.n - 3).c[4] * 0.92f, -wide * 0.40f)), v3(toe * 0.6f, toe * 0.5f, toe * 0.7f), LEVEL, toe * 0.6f, true);
            b->part = part_of(PART_LEG);
            paw(b, knuckle2, tip2, wide * 0.94f, toe * 0.96f, false, furred, claws);
            break;
        }
        case FOOT_TALON:
            b->part = part_of(PART_ARM);
            if (plan_arms(p)) fingers(b, joint(p->fore[3]), knuckle, tip, wide * 0.92f, claws);
            b->part = part_of(PART_LEG);
            talon(b, knuckle2, tip2, wide, toe, claws);
            break;
        case FOOT_HOOF:
            b->part = part_of(PART_ARM);
            hoof(b, plan_along(p->fore + 1, 5, 3.62f), tip, wide);
            b->part = part_of(PART_LEG);
            hoof(b, plan_along(p->hind, 5, 3.62f), tip2, wide * 0.95f);
            break;
        case FOOT_CLOVEN:
            // Two claws with a cleft between, and the two small ones behind that seldom touch.
            for (int k = 0; k < 2; k++) {
                b->part = part_of(k ? PART_LEG : PART_ARM);
                const V3 *joints = k ? p->hind : p->fore + 1;
                V3 top = plan_along(joints, 5, 3.62f), end = k ? tip2 : tip, back = plan_along(joints, 5, 3.12f);
                float w = wide * (k ? 0.95f : 1.f);
                for (int i = -1; i < 2; i += 2) { float x = (float)i; hoof(b, add(top, v3(x * w * 0.46f, 0.f, 0.f)), add(end, v3(x * w * 0.58f, -0.10f * w, 0.f)), w * 0.56f); }
                for (int i = -1; i < 2; i += 2) body_egg(b, add(back, v3((float)i * w * 0.50f, w * 0.95f, -w * 0.25f)), v3(w * 0.28f, w * 0.30f, w * 0.48f), LEVEL, w * 0.25f, true);
            }
            break;
        default: break;
    }
}

/// Everything but the head. Gives the claws of the left side.
Claws trunk_pieces(const BeastPlan *p, const BeastHead *h, BodyMake *b) {
    Mem *m = b->m;
    Claws claws = {0};
    b->part = part_of(PART_TRUNK);
    PathNodes nodes = {0};
    for (size_t i = 0; i < p->trunk.n; i++) { const float *t = AT(p->trunk, i).c; PUSH(m, nodes, node(aside(t[0], t[1], 0.f), t[4], t[4], t[2], t[3], t[5])); }
    laid(b, nodes, UP, 0.035f, 0.03f, 0.01f, false);
    neck(p, h, b);
    // ---- legs
    b->part = part_of(PART_ARM);
    if (plan_arms(p)) leg(b, p->fore + 1, 5, p->fore_r, 0.05f, p->kind->melt > 0.f ? p->kind->melt : plan_four(p) ? 0.045f : 0.028f);
    b->part = part_of(PART_LEG);
    leg(b, p->hind, 5, p->hind_r, 0.08f, p->kind->melt > 0.f ? p->kind->melt : 0.055f);
    // The point of the hock and the tendon to it, the point of the elbow, the knee's small bone.
    V3 stifle = joint(p->hind[1]), hock = joint(p->hind[2]);
    float r = ring_at_2(p->hind_r, 0.03f), shin = len(sub(stifle, hock));
    V3 heel = add(hock, plan_flat(p) ? v3(0.f, 0.045f, -0.02f) : v3(0.f, 0.115f * shin, 0.055f * shin));
    body_bar(b, add(hock, v3(0.f, 0.02f * shin, -0.12f * shin)), heel, r * 0.80f, r * 0.66f, r * 0.9f, true);
    // The thin web between the tendon and the shin, then the tendon.
    V3 calf = add(lerp(stifle, hock, 0.45f), v3(0.f, 0.085f * shin, 0.f));
    body_bar(b, add(lerp(stifle, hock, 0.92f), v3(0.f, 0.045f * shin, 0.f)), lerp(lerp(stifle, hock, 0.55f), calf, 0.5f), r * 0.42f, r * 0.7f, r * 1.1f, true);
    body_bar(b, heel, calf, r * 0.44f, r * 0.66f, r * 1.1f, true);
    body_raise(b, add(stifle, v3(0.f, -0.03f, 0.01f)), v3(0.05f, 0.035f, 0.04f), LEVEL, 0.006f * leastf(p->muscle, 1.2f), true);
    b->part = part_of(PART_ARM);
    V3 elbow = joint(p->fore[2]);
    if (plan_four(p)) body_bar(b, add(elbow, v3(0.f, 0.012f, -0.01f)), add(elbow, v3(0.f, 0.050f, 0.028f)), 0.024f, 0.021f, 0.03f, true);
    if (foot_new(p)) extra_feet(p, b, hock, &claws);
    else feet(p, b, hock, &claws);
    // ---- tail
    if (p->tail.n > 2) {
        b->part = part_of(PART_TAIL);
        nodes = (PathNodes){0};
        for (size_t i = 0; i < p->tail.n; i++) { V3 t = AT(p->tail, i); PUSH(m, nodes, round_node(aside(t.c[0], t.c[1], 0.f), t.c[2])); }
        if (p->kind->tail_flat > 0.f) for (size_t i = 0; i < nodes.n; i++) for (int c = 0; c < 2; c++) AT(nodes, i).r[c] *= p->kind->tail_flat;
        laid(b, nodes, v3(0.f, 0.7f, 1.f), 0.03f, 0.02f, 0.04f, false);
    }
    // ---- a wing's arm, and the flesh that carries it on the back and before the shoulder
    if (p->has_wing) {
        b->part = part_of(PART_WING);
        V3 w[3];
        wing_arm(&p->wing, w);
        float a = p->wing.thick[0], e = p->wing.thick[1], c = p->wing.thick[2];
        nodes = (PathNodes){0};
        PUSH(m, nodes, round_node(w[0], a));
        PUSH(m, nodes, round_node(lerp(w[0], w[1], 0.45f), a * 0.98f));
        PUSH(m, nodes, round_node(w[1], e));
        PUSH(m, nodes, round_node(lerp(w[1], w[2], 0.3f), e * 1.12f));
        PUSH(m, nodes, round_node(w[2], c));
        laid(b, nodes, AHEAD, a * 0.8f, c * 0.9f, a * 0.9f, true);
        b->part = part_of(PART_TRUNK);
        body_bar(b, add(w[0], v3(-0.02f, -0.08f, -0.05f)), add(w[0], v3(-0.03f, 0.13f, -0.05f)), a * 0.85f, a * 0.75f, a * 1.4f, true);
    }
    // ---- what shows through
    b->part = part_of(PART_TRUNK);
    extra_lumps(p, b);
    for (size_t i = 0; i < p->straps.n; i++) { const PlanStrap *s = &AT(p->straps, i); strap(b, s->line, s->wide, s->high * p->muscle * p->kind->shows); }
    if (p->old > 0.f || p->fat < 0.f) {
        // Ribs, and hips' points: on the lean and the old.
        float k = (0.0028f * p->old + 0.0038f * mostf(-p->fat, 0.f)) * (1.f - p->young);
        for (int i = 0; i < 6; i++) {
            float f = 0.17f - 0.052f * (float)i;
            V2s line = {0};
            PUSH(m, line, (V2){{f + 0.05f, 0.90f}});
            PUSH(m, line, (V2){{f + 0.01f, 0.78f}});
            PUSH(m, line, (V2){{f + 0.035f, 0.64f}});
            strap(b, line, 0.017f, k);
        }
    }
    return claws;
}

OverLines trunk_top(Mem *m, const BeastPlan *p) {
    V3s neck = trunk_neck(m, p), on = {0};
    for (size_t i = neck.n; i-- > 0;) PUSH(m, on, AT(neck, i));
    float front = AT(on, on.n - 1).c[1];
    for (size_t i = p->trunk.n; i-- > 0;) {
        const float *t = AT(p->trunk, i).c;
        V3 q = aside(t[0], t[1] + t[2] * 0.3f, 0.f);
        if (q.c[1] > front + 0.08f) PUSH(m, on, q);
    }
    float end = AT(on, on.n - 1).c[1];
    for (size_t i = 0; i < p->tail.n; i++) {
        V3 q = aside(AT(p->tail, i).c[0], AT(p->tail, i).c[1], 0.f);
        if (q.c[1] > end + 0.04f) PUSH(m, on, q);
    }
    OverLines out = {0};
    for (size_t i = 0; i < on.n; i++) {
        V3 d = sub(AT(on, i + 1 < on.n ? i + 1 : i), AT(on, i ? i - 1 : 0));
        PUSH(m, out, (OverLine){AT(on, i), unit(v3(0.f, -d.c[2], d.c[1]))});
    }
    return out;
}

// ---- the coat's thickness over all there is so far
typedef struct { BeastPlan p; BeastHead h; } Coated;
static float coat_of(const void *of, V3 q) { const Coated *c = of; return beast_stuffed(&c->p, q, beast_of_place(&c->h, q)); }
void trunk_coat(const BeastPlan *p, const BeastHead *h, BodyMake *b) {
    if (p->fur <= 0.f || !p->coat.n) return;
    struct { Coated *p; size_t n, cap; } one = {0};
    PUSH(b->m, one, (Coated){*p, *h});
    b->part = part_of(PART_TRUNK);
    Form f = {.is = FORM_EGG, .a = v3(0.f, 0.f, 0.7f), .b = v3(2.f, 4.f, 2.f), .turn = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), UP}};
    body_put(b, as_form(f), (FleshWhat){.is = FLESH_PRESS, .press = coat_of, .of = one.p}, false);
}
