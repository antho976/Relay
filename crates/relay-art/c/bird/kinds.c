// What a bird is told to be: its kind, and how far each part of it is from that kind's usual; its measures and its bones follow from that.
#include "bird/work.h"

/// Numbers are lengths of the trunk, but for the height and what is in degrees.
const BirdKind bird_KINDS[BIRD_KINDS] = {
    {"sparrow", .115f, 32.f, .285f, .270f, {.14f, .250f, .150f, 62.f, .1f}, {.40f, .31f, .30f, .1f, 0.f}, {.040f, 74.f, .10f}, {.175f, .125f, .125f, .12f, .10f},
        {.24f, .40f, .30f, .0165f, {24.f, 46.f, 66.f}, 0.f}, {TOES_PERCH, .235f, .0135f, .060f}, {.27f, .33f, .27f, .86f, .64f, .15f, .35f, 9}, {.82f, .10f, -4.f, TAIL_FAN}, 0.f, 0.f},
    {"pigeon", .285f, 30.f, .290f, .265f, {.30f, .235f, .088f, 72.f, .4f}, {.275f, .205f, .165f, 0.f, 0.f}, {.031f, 82.f, .12f}, {.135f, .052f, .052f, .25f, .15f},
        {.24f, .40f, .20f, .0220f, {20.f, 46.f, 68.f}, 0.f}, {TOES_PERCH, .200f, .0165f, .045f}, {.28f, .35f, .34f, 1.10f, .64f, .15f, .75f, 11}, {.68f, .13f, -5.f, TAIL_FAN}, 0.f, 0.f},
    {"crow", .380f, 30.f, .255f, .238f, {.225f, .222f, .122f, 50.f, .25f}, {.375f, .255f, .225f, .25f, 0.f}, {.031f, 76.f, .10f}, {.290f, .118f, .088f, .20f, .10f},
        {.29f, .48f, .32f, .0270f, {26.f, 44.f, 66.f}, 0.f}, {TOES_PERCH, .265f, .0195f, .085f}, {.33f, .43f, .36f, 1.32f, .92f, .185f, .20f, 10}, {.92f, .135f, -5.f, TAIL_FAN}, 0.f, 0.f},
    {"gull", .420f, 14.f, .250f, .245f, {.36f, .212f, .100f, 58.f, .4f}, {.320f, .220f, .185f, .15f, 0.f}, {.029f, 74.f, .14f}, {.235f, .102f, .066f, .55f, .15f},
        {.24f, .42f, .27f, .0220f, {8.f, 34.f, 72.f}, 0.f}, {TOES_WEB, .215f, .0150f, .030f}, {.48f, .57f, .42f, 1.32f, .56f, .150f, .90f, 15}, {.56f, .125f, -3.f, TAIL_FAN}, 0.f, 0.f},
    {"parrot", .420f, 56.f, .265f, .258f, {.20f, .235f, .150f, 72.f, .1f}, {.400f, .345f, .285f, 0.f, 0.f}, {.030f, 72.f, .16f}, {.235f, .235f, .140f, 1.0f, .10f},
        {.24f, .36f, .13f, .0330f, {18.f, 40.f, 62.f}, 0.f}, {TOES_YOKE, .240f, .0240f, .075f}, {.32f, .40f, .36f, 1.18f, .74f, .155f, .65f, 11}, {1.75f, .115f, -4.f, TAIL_POINT}, 0.f, 0.f},
    {"hawk", .480f, 54.f, .272f, .258f, {.20f, .250f, .118f, 74.f, .2f}, {.320f, .225f, .210f, .85f, 0.f}, {.037f, 58.f, .12f}, {.130f, .105f, .078f, .95f, .05f},
        {.31f, .50f, .36f, .0270f, {16.f, 42.f, 64.f}, 0.f}, {TOES_PERCH, .225f, .0225f, .125f}, {.40f, .48f, .38f, 1.16f, .80f, .175f, .15f, 12}, {.96f, .135f, -5.f, TAIL_FAN}, 0.f, 0.f},
    {"eagle", .860f, 52.f, .282f, .275f, {.27f, .250f, .114f, 74.f, .2f}, {.310f, .205f, .190f, 1.00f, 0.f}, {.029f, 58.f, .12f}, {.168f, .125f, .082f, .95f, .05f},
        {.33f, .50f, .28f, .0400f, {16.f, 44.f, 66.f}, .10f}, {TOES_PERCH, .230f, .0290f, .135f}, {.50f, .59f, .42f, 1.38f, .94f, .190f, .05f, 14}, {.82f, .160f, -5.f, TAIL_FAN}, 0.f, 0.f},
    {"owl", .390f, 66.f, .300f, .305f, {.08f, .290f, .235f, 84.f, 0.f}, {.440f, .420f, .465f, .20f, 1.0f}, {.064f, 24.f, .06f}, {.110f, .105f, .070f, 1.00f, 0.f},
        {.26f, .40f, .26f, .0320f, {14.f, 40.f, 60.f}, 1.f}, {TOES_YOKE, .190f, .0250f, .100f}, {.42f, .50f, .36f, 1.16f, .92f, .200f, .10f, 12}, {.62f, .150f, -4.f, TAIL_FAN}, 0.f, 0.f},
    {"chicken", .460f, 14.f, .330f, .285f, {.52f, .235f, .074f, 72.f, .5f}, {.235f, .175f, .135f, 0.f, 0.f}, {.021f, 80.f, .12f}, {.115f, .070f, .062f, .35f, .10f},
        {.32f, .50f, .33f, .0310f, {8.f, 36.f, 66.f}, 0.f}, {TOES_PERCH, .275f, .0205f, .045f}, {.28f, .30f, .20f, .62f, .56f, .165f, .10f, 11}, {.66f, .120f, 46.f, TAIL_ARCH}, 0.f, 1.f},
    {"duck", .380f, 12.f, .270f, .285f, {.42f, .185f, .088f, 74.f, .5f}, {.310f, .215f, .175f, 0.f, 0.f}, {.026f, 80.f, .20f}, {.250f, .118f, .112f, .10f, 1.f},
        {.22f, .32f, .17f, .0270f, {6.f, 32.f, 70.f}, 0.f}, {TOES_WEB, .235f, .0165f, .030f}, {.33f, .32f, .28f, .84f, .44f, .115f, .85f, 12}, {.36f, .100f, 4.f, TAIL_FAN}, 0.f, 0.f},
    {"goose", .860f, 9.f, .265f, .270f, {.86f, .165f, .062f, 80.f, .7f}, {.235f, .150f, .118f, 0.f, 0.f}, {.018f, 80.f, .16f}, {.175f, .120f, .088f, .15f, .55f},
        {.24f, .36f, .22f, .0290f, {6.f, 32.f, 70.f}, 0.f}, {TOES_WEB, .225f, .0165f, .030f}, {.42f, .43f, .34f, .98f, .58f, .140f, .55f, 15}, {.34f, .115f, 1.f, TAIL_FAN}, 0.f, 0.f},
    {"swan", 1.350f, 9.f, .275f, .290f, {1.42f, .155f, .054f, 82.f, 1.f}, {.230f, .140f, .108f, 0.f, 0.f}, {.015f, 80.f, .16f}, {.190f, .104f, .082f, .15f, .65f},
        {.24f, .34f, .20f, .0320f, {6.f, 32.f, 70.f}, 0.f}, {TOES_WEB, .235f, .0175f, .025f}, {.50f, .48f, .36f, .88f, .56f, .140f, .30f, 18}, {.32f, .115f, 2.f, TAIL_FAN}, 0.f, 0.f},
    {"heron", .950f, 34.f, .215f, .200f, {1.10f, .168f, .048f, 70.f, 1.5f}, {.300f, .120f, .098f, .10f, 0.f}, {.017f, 72.f, .06f}, {.400f, .066f, .046f, .05f, 0.f},
        {.28f, .62f, .47f, .0180f, {8.f, 26.f, 70.f}, -.35f}, {TOES_PERCH, .285f, .0120f, .040f}, {.48f, .58f, .40f, .92f, .74f, .170f, .10f, 15}, {.42f, .125f, -4.f, TAIL_FAN}, .55f, 0.f},
    {"ostrich", 2.500f, 3.f, .330f, .310f, {1.02f, .115f, .040f, 84.f, .35f}, {.170f, .095f, .092f, 0.f, 0.f}, {.026f, 70.f, .16f}, {.110f, .042f, .062f, .05f, .8f},
        {.36f, .60f, .54f, .0480f, {5.f, 30.f, 62.f}, -1.f}, {TOES_RUN, .200f, .0420f, .050f}, {.40f, .16f, .10f, .50f, .46f, .150f, 0.f, 9}, {.42f, .130f, -18.f, TAIL_FAN}, 0.f, 0.f},
};
const BodySlider bird_BODY[BIRD_BODY] = {{"bulk", 0., 1.}, {"neck", .5, 1.6}, {"head", .6, 1.6}, {"beak", .4, 2.}, {"legs", .5, 1.7}, {"claws", 0., 2.5}, {"wings", .4, 1.6}, {"tail", .2, 2.2}, {"crest", 0., 2.},
    {"comb", 0., 2.}, {"puff", 0., 1.}, {"stoop", -30., 40.}};

const BirdKind *bird_kind(Text name) {
    for (size_t i = 0; i < BIRD_KINDS; i++) if (strlen(bird_KINDS[i].name) == name.n && !memcmp(name.p, bird_KINDS[i].name, name.n)) return &bird_KINDS[i];
    return NULL;
}
bool bird_of(const char *kind, RBirdRecipe *out) {
    const BirdKind *k = bird_kind((Text){kind, strlen(kind)});
    if (!k) return false;
    *out = (RBirdRecipe){.kind = {k->name, strlen(k->name)}, .height = (double)k->height, .bulk = .5, .neck = 1., .head = 1., .beak = 1., .legs = 1., .claws = 1., .wings = 1., .tail = 1., .crest = k->crest > 0.f ? 1. : 0.,
        .comb = k->comb > 0.f ? 1. : 0., .puff = .3, .tris = 30000, .seed = 1};
    out->height = round(out->height * 1000.) / 1000.;
    return true;
}
double *bird_slider(RBirdRecipe *r, const char *name) {
    double *all[BIRD_BODY] = {&r->bulk, &r->neck, &r->head, &r->beak, &r->legs, &r->claws, &r->wings, &r->tail, &r->crest, &r->comb, &r->puff, &r->stoop};
    for (size_t i = 0; i < BIRD_BODY; i++) if (!strcmp(bird_BODY[i].name, name)) return all[i];
    return NULL;
}

// ---- its measures
static V3 upright(float degrees, float back) { float a = to_radians(degrees); return v3(0.f, back * sinf(a), cosf(a)); }
V3 bird_trunk(const BirdPlan *p, float t, float over) { return add(p->from, add(mul(p->axis, t), mul(p->over, over))); }
V3 bird_neck(const BirdPlan *p, float t) {
    float x = withinf(t, 0.f, 1.f) * (float)p->necks;
    size_t i = place((double)x);
    if (i > p->necks - 1) i = p->necks - 1;
    // Round through its joints, not along straight lines from one to the next.
    V3 a = p->neck[i ? i - 1 : 0], b = p->neck[i], c = p->neck[i + 1], d = p->neck[i + 2 <= p->necks ? i + 2 : p->necks];
    float u = x - (float)i, u2 = u * u, u3 = u2 * u;
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = .5f * (2.f * b.c[k] + (c.c[k] - a.c[k]) * u + (2.f * a.c[k] - 5.f * b.c[k] + 4.f * c.c[k] - d.c[k]) * u2 + (3.f * b.c[k] - a.c[k] - 3.f * c.c[k] + d.c[k]) * u3);
    return o;
}
V3 bird_wing_way(const WingFrame *f, float degrees) { float a = to_radians(degrees); return add(mul(f->out, cosf(a)), mul(f->back, sinf(a))); }
bool bird_plan(Mem *m, const RBirdRecipe *r, BirdPlan *out, const char **why) {
    const BirdKind *kind = bird_kind(r->kind);
    if (!kind) { *why = rig_words(m, "there is no bird of that kind"); return false; }
    BirdPlan p = {.kind = kind, .k = *kind, .claws = (float)r->claws, .puff = (float)r->puff};
    BirdKind *k = &p.k;
    const float bulk = 1.f + .34f * ((float)r->bulk - .5f), head = (float)r->head, beak = (float)r->beak, legs = (float)r->legs, wings = (float)r->wings, tail = (float)r->tail;
    k->deep *= bulk, k->wide *= bulk;
    k->pitch = withinf(k->pitch - (float)r->stoop, -10.f, 80.f);
    k->neck.long_ *= (float)r->neck, k->neck.base *= sqrtf(bulk);
    k->head.long_ *= head, k->head.high *= head, k->head.wide *= head;
    k->eye.size *= sqrtf(head);
    k->beak.long_ *= head * beak, k->beak.high *= head * sqrtf(beak), k->beak.wide *= head * sqrtf(beak);
    k->leg.tibia *= sqrtf(legs), k->leg.tarsus *= legs;
    k->wing.upper *= wings, k->wing.fore *= wings, k->wing.hand *= wings, k->wing.prim *= wings, k->wing.sec *= wings, k->wing.vane *= sqrtf(wings);
    k->tail.long_ *= tail;
    k->crest = r->crest > 0. ? mostf(k->crest, .22f) * (float)r->crest : 0.f;
    p.comb = (float)r->comb;
    // ---- from the ground up: the toes, the tarsus leaning back, the shin forward, the thigh back again to the hip
    const float x = k->wide * (k->toe.is == TOES_RUN ? .46f : .50f), sole = k->toe.thick * 1.05f;
    p.leg[3] = v3(x, .40f * k->toe.long_, sole);
    p.leg[2] = add(p.leg[3], mul(upright(k->leg.lean[0], 1.f), k->leg.tarsus));
    p.leg[1] = add(p.leg[2], mul(upright(k->leg.lean[1], -1.f), k->leg.tibia));
    p.leg[0] = add(p.leg[1], mul(upright(k->leg.lean[2], 1.f), k->leg.femur));
    p.leg[1].c[0] = x * 1.06f, p.leg[0].c[0] = x * .92f;
    // Standing on the ground its tail clears it: it leans forward and lifts it. On a branch it sits up again (moves.c).
    for (int i = 0; i < 60; i++) {
        const float a = to_radians(k->pitch), b = to_radians(k->pitch - k->tail.up);
        if (p.leg[0].c[2] - .365f * sinf(a) + .30f * k->deep * cosf(a) - sinf(b) * k->tail.long_ > .05f) break;
        // An owl sits up all the same.
        const float lean = 1.f - .5f * leastf(k->head.disc, 1.f);
        if (k->pitch > 16.f) k->pitch -= lean, p.leant += lean;
        if (p.raised < 24.f) k->tail.up += .7f * lean, p.raised += .7f * lean;
    }
    // ---- the trunk on the hips
    const float a = to_radians(k->pitch);
    p.axis = v3(0.f, -cosf(a), sinf(a)), p.over = v3(0.f, sinf(a), cosf(a));
    p.from = add(sub(v3(0.f, p.leg[0].c[1], p.leg[0].c[2]), mul(p.axis, .40f)), mul(p.over, .20f * k->deep));
    // What stands steep holds its feet under its middle, and a long neck weighs before them.
    const float ahead = -bird_trunk(&p, .50f, 0.f).c[1], lead = withinf(ahead - .16f, -.10f, .25f) + (k->toe.is == TOES_RUN ? 0.f : .14f * mostf(k->neck.long_ - .2f, 0.f));
    for (int i = 0; i < 4; i++) p.leg[i].c[1] -= lead;
    p.leg[0].c[1] += lead * .6f, p.leg[1].c[1] += lead * .2f;
    // ---- neck and head
    const float rise = to_radians(k->neck.rise), bend = k->neck.bend, l = k->neck.long_;
    const V3 root = bird_trunk(&p, .84f, (.16f + .34f * ease((l - .5f) / .5f)) * k->deep), end = add(root, v3(0.f, -cosf(rise) * l, sinf(rise) * l));
    const V3 c1 = add(root, mul(p.axis, l * (.30f + .62f * bend))), c2 = add(end, v3(0.f, l * (.08f + .56f * bend), -l * (.34f + .10f * bend)));
    p.necks = (size_t)withinf(roundf(l / .17f), 2.f, (float)BIRD_NECKS);
    static const int FINE = 64;
    V3 fine[65];
    float far[65];
    for (int i = 0; i <= FINE; i++) {
        float t = (float)i / (float)FINE, u = 1.f - t;
        fine[i] = add(add(mul(root, u * u * u), mul(c1, 3.f * u * u * t)), add(mul(c2, 3.f * u * t * t), mul(end, t * t * t)));
        far[i] = i ? far[i - 1] + len(sub(fine[i], fine[i - 1])) : 0.f;
    }
    for (size_t j = 0; j <= p.necks; j++) {
        float want = far[FINE] * (float)j / (float)p.necks;
        int i = 0;
        while (i < FINE - 1 && far[i + 1] < want) i++;
        p.neck[j] = lerp(fine[i], fine[i + 1], withinf((want - far[i]) / mostf(far[i + 1] - far[i], 1e-9f), 0.f, 1.f));
    }
    p.ahead = v3(0.f, -1.f, 0.f), p.up = v3(0.f, 0.f, 1.f);
    p.skull = add(end, add(mul(p.ahead, .24f * k->head.long_), mul(p.up, .26f * k->head.high)));
    p.beak = add(p.skull, add(mul(p.ahead, .40f * k->head.long_ * (1.f + .12f * k->head.disc)), mul(p.up, -(.07f + .06f * k->head.disc) * k->head.high)));
    p.ball = k->eye.size;
    const float round_ = to_radians(k->eye.round);
    p.look = unit(v3(sinf(round_), -cosf(round_), .10f));
    // ---- the wings, out from the shoulders, half as steep as the trunk
    const float w = to_radians(k->pitch * .45f), lift = to_radians(5.f);
    const V3 back = v3(0.f, cosf(w), -sinf(w)), over = v3(0.f, sinf(w), cosf(w));
    p.wing = (WingFrame){.out = add(mul(v3(1.f, 0.f, 0.f), cosf(lift)), mul(over, sinf(lift))), .back = back, .over = add(mul(over, cosf(lift)), mul(v3(1.f, 0.f, 0.f), -sinf(lift)))};
    p.shoulder = add(bird_trunk(&p, .80f, .46f * k->deep), v3(.70f * k->wide, 0.f, 0.f));
    // ---- the tail
    const float up = to_radians(k->pitch - 180.f - k->tail.up);
    p.tail = bird_trunk(&p, .035f, .10f * k->deep);
    p.tail_way = v3(0.f, -cosf(up), sinf(up));
    p.size = (float)r->height / (p.skull.c[2] + .5f * k->head.high);
    *out = p;
    return true;
}

// ---- its bones
const char *const bird_WING[BIRD_WING] = {"wing_01", "wing_02", "wing_03", "primary_1", "primary_2", "primary_3", "primary_4", "primary_tip_1", "primary_tip_2", "primary_tip_3", "primary_tip_4", "secondary_1", "secondary_2", "secondary_3", "tertial"};
const float bird_OPEN[3] = {26.f, -22.f, 12.f}, bird_SPREAD[5] = {10.f, 74.f, 80.f, 95.f, 101.f};
V3 bird_shut_at(const BirdPlan *p) { return add(p->shoulder, add(v3(.31f * p->k.wide, 0.f, 0.f), add(mul(p->axis, .06f), mul(p->over, -.06f * p->k.deep)))); }
/// feathers: the outermost, the innermost of the hand, those at the wrist, the elbow and over the arm.
void bird_wing_at(const BirdPlan *p, const WingFrame *f, V3 shoulder, const float turn[3], const float feathers[5], WingBoneAt out[BIRD_WING]) {
    const BirdKind *k = &p->k;
    const V3 elbow = add(shoulder, mul(bird_wing_way(f, turn[0]), k->wing.upper)), wrist = add(elbow, mul(bird_wing_way(f, turn[1]), k->wing.fore)), tip = add(wrist, mul(bird_wing_way(f, turn[2]), k->wing.hand));
    out[BW_ARM] = (WingBoneAt){shoulder, turn[0]}, out[BW_FORE] = (WingBoneAt){elbow, turn[1]}, out[BW_HAND] = (WingBoneAt){wrist, turn[2]};
    for (int i = 0; i < 4; i++) {
        const float s = (float)i / 3.f, a = feathers[0] + (feathers[1] - feathers[0]) * s;
        const V3 at = lerp(tip, wrist, s);
        out[BW_P1 + i] = (WingBoneAt){at, a}, out[BW_E1 + i] = (WingBoneAt){add(at, mul(bird_wing_way(f, a), .52f * k->wing.prim * (1.f - .18f * s))), a};
    }
    for (int i = 0; i < 3; i++) out[BW_S1 + i] = (WingBoneAt){lerp(wrist, elbow, .5f * (float)i), feathers[2] + (feathers[3] - feathers[2]) * .5f * (float)i};
    out[BW_T] = (WingBoneAt){lerp(elbow, shoulder, .42f), feathers[4]};
}
static void two(Mem *m, SkelBones *out, const char *name, const char *up, bool sided, V3 at) {
    for (int s = 0; s < 2; s++) PUSH(m, *out, (SkelBone){rig_words(m, "%s_%s", name, s ? "r" : "l"), sided ? rig_words(m, "%s_%s", up, s ? "r" : "l") : up, s ? v3(-at.c[0], at.c[1], at.c[2]) : at});
}
ToeLine bird_toe(const BirdPlan *p, int which) {
    // Degrees out from straight ahead, how long, and how high it leaves the foot.
    static const float PERCH[4][2] = {{-34.f, .80f}, {2.f, 1.f}, {38.f, .84f}, {176.f, .66f}}, YOKE[4][2] = {{-12.f, .82f}, {16.f, 1.f}, {128.f, .84f}, {-158.f, .68f}}, WEB[4][2] = {{-30.f, .86f}, {3.f, 1.f}, {34.f, .94f}, {176.f, .26f}},
        RUN[4][2] = {{0.f, 0.f}, {-3.f, 1.f}, {26.f, .58f}, {0.f, 0.f}};
    const BirdKind *k = &p->k;
    const float (*t)[2] = k->toe.is == TOES_YOKE ? YOKE : k->toe.is == TOES_WEB ? WEB : k->toe.is == TOES_RUN ? RUN : PERCH;
    const float a = to_radians(t[which][0]), l = t[which][1] * k->toe.long_;
    const V3 way = v3(sinf(a), -cosf(a), 0.f);
    ToeLine o = {.is = l > 0.f, .way = way, .long_ = l, .root = add(p->leg[3], mul(way, k->toe.thick * .7f))};
    o.joint = add(p->leg[3], mul(way, l * .52f)), o.end = add(p->leg[3], mul(way, l));
    o.joint.c[2] = k->toe.thick * 1.02f, o.end.c[2] = k->toe.thick * .90f;
    return o;
}
const char *const bird_TOES[4][2] = {{"toe_in", "toe_in_tip"}, {"ball", "ball_tip"}, {"toe_out", "toe_out_tip"}, {"toe_back", "toe_back_tip"}};
SkelBones bird_plan_bones(Mem *m, const BirdPlan *p) {
    SkelBones o = {0};
    const BirdKind *k = &p->k;
    PUSH(m, o, (SkelBone){"root", NULL, v3(0.f, 0.f, 0.f)});
    PUSH(m, o, (SkelBone){"pelvis", "root", bird_trunk(p, .36f, 0.f)});
    PUSH(m, o, (SkelBone){"spine_01", "pelvis", bird_trunk(p, .54f, .05f * k->deep)});
    PUSH(m, o, (SkelBone){"spine_02", "spine_01", bird_trunk(p, .72f, .08f * k->deep)});
    const char *up = "spine_02";
    for (size_t i = 0; i < p->necks; i++) { const char *n = rig_words(m, "neck_%02zu", i + 1); PUSH(m, o, (SkelBone){n, up, p->neck[i]}); up = n; }
    PUSH(m, o, (SkelBone){"head", up, p->neck[p->necks]});
    PUSH(m, o, (SkelBone){"jaw", "head", add(p->beak, mul(p->ahead, -.10f * k->head.long_))});
    if (k->crest > 0.f) PUSH(m, o, (SkelBone){"crest", "head", add(p->skull, mul(p->up, .42f * k->head.high))});
    // Lids that come over the ball, each round its middle.
    const V3 eye = bird_eye(p);
    two(m, &o, "lid", "head", false, eye);
    two(m, &o, "thigh", "pelvis", false, p->leg[0]);
    two(m, &o, "calf", "thigh", true, p->leg[1]);
    two(m, &o, "foot", "calf", true, p->leg[2]);
    for (int i = 0; i < 4; i++) {
        const ToeLine t = bird_toe(p, i);
        if (!t.is) continue;
        two(m, &o, bird_TOES[i][0], "foot", true, t.root);
        two(m, &o, bird_TOES[i][1], bird_TOES[i][0], true, t.joint);
    }
    // A collar bone brings the shoulder out as the wing shuts; it stands as far from where that is open as from where it is shut.
    const V3 shut = bird_shut_at(p), across = sub(shut, p->shoulder), below = unit(sub(mul(p->over, -1.f), mul(across, -dot(p->over, across) / dot(across, across))));
    two(m, &o, "clavicle", "spine_02", false, add(lerp(p->shoulder, shut, .5f), mul(below, .62f * k->deep)));
    WingBoneAt w[BIRD_WING];
    bird_wing_at(p, &p->wing, p->shoulder, bird_OPEN, bird_SPREAD, w);
    for (int i = 0; i < BIRD_WING; i++) {
        const char *on = i == BW_ARM ? "clavicle" : i == BW_FORE || i == BW_T ? bird_WING[BW_ARM] : i == BW_HAND || (i >= BW_S1 && i <= BW_S3) ? bird_WING[BW_FORE] : i <= BW_P4 ? bird_WING[BW_HAND] : bird_WING[i - 4];
        two(m, &o, bird_WING[i], on, true, w[i].at);
    }
    PUSH(m, o, (SkelBone){"tail_01", "pelvis", p->tail});
    two(m, &o, "tail_fan", "tail_01", false, add(p->tail, v3(.12f * k->tail.wide, 0.f, 0.f)));
    // Past the middle of a long one, so that it follows.
    PUSH(m, o, (SkelBone){"tail_02", "tail_01", add(p->tail, mul(p->tail_way, .42f * k->tail.long_))});
    return o;
}
bool bird_bones(Mem *m, const RBirdRecipe *r, SkelBones *out, const char **why) {
    BirdPlan p;
    if (!bird_plan(m, r, &p, why)) return false;
    *out = bird_plan_bones(m, &p);
    for (size_t i = 0; i < out->n; i++) AT(*out, i).at = mul(AT(*out, i).at, p.size);
    return true;
}
uint16_t bird_id(const SkelBones *b, const char *name) { for (size_t i = 0; i < b->n; i++) if (!strcmp(AT(*b, i).name, name)) return (uint16_t)i; return 0; }
