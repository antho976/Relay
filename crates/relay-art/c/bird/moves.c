// What a bird does. A pose is some fifty numbers (where its trunk is, where its feet and its head are, how far its wings are shut and raised);
// every act is those numbers over time, so that one act runs into the next without a seam, and the bones follow from them here, in one place.
#include "bird/work.h"

const BirdAct bird_ACTS[BIRD_ACTS] = {{"idle", {"stand", "look", NULL}, true, false, false}, {"walk", {"run", "strut", NULL}, true, true, false}, {"hop", {"jump", NULL}, true, true, false}, {"peck", {"eat", "feed", "drink"}, false, false, false},
    {"take_off", {"takeoff", "launch", NULL}, false, true, false}, {"flap", {"fly", "hover", NULL}, true, true, true}, {"glide", {"soar", "coast", NULL}, true, true, true}, {"land", {"alight", NULL}, false, true, false},
    {"perch", {"roost", "sit", "grip"}, true, false, false}, {"swim", {"float", "paddle", NULL}, true, true, false}, {"call", {"sing", "crow", "caw"}, false, false, false}, {"dead", {"die", "death", "fall"}, false, false, false}};

/// Lengths of the trunk and degrees. All of it is floats, and two are mixed one number with the other.
typedef struct { float x, y, z, lean, toes, curl, tuck, grips; } FootPose;    // the place under it beside where it stands; how far its shank leans on; how far its toes hang and shut; grips: they may go under what it stands on
typedef struct { float fold, draw, lift, sweep, twist, flex, spread; } WingPose;       // fold: shut on its flank; draw: drawn in where it is; flex: its hand bent up
typedef struct {
    float x, y, z, pitch, roll, yaw;                                    // the trunk: pitch is its front down, roll its left side down
    float head[3], look[3], stretch;                                    // where its head is beside where it stands, how it is turned (down, to its left, tilted), and how far its neck lies along the trunk
    float jaw, lid, crest, tail, fan, wag;
    WingPose wing[2];
    FootPose foot[2];
} BirdPose;
enum { NUMBERS = sizeof(BirdPose) / sizeof(float) };
static BirdPose between(const BirdPose *a, const BirdPose *b, float t) {
    float x[NUMBERS], y[NUMBERS];
    memcpy(x, a, sizeof x), memcpy(y, b, sizeof y);
    for (size_t i = 0; i < NUMBERS; i++) x[i] += (y[i] - x[i]) * t;
    BirdPose o;
    memcpy(&o, x, sizeof o);
    return o;
}

// ------------------------------------------------------------------ from a pose to its bones
typedef struct { const BirdPlan *p; const SkelBones *b; Ids up; Quats turn, own; V3s at, by; } Rigged;      // turn, at: in the model; own, by: beside its parent
enum { NO_BONE_UP = 0xffff };
static const V3 EAST = {{1.f, 0.f, 0.f}}, NORTH = {{0.f, 1.f, 0.f}}, UP = {{0.f, 0.f, 1.f}};
static Quat about(V3 axis, float degrees) { return quat_axis(axis, to_radians(degrees)); }
static Quat then(Quat outer, Quat inner) { return quat_norm(quat_mul(outer, inner)); }
/// The turn that brings the three axes onto these three, which are square to each other.
static Quat onto(V3 x, V3 y, V3 z) {
    const float a = x.c[0], b = y.c[1], c = z.c[2], t = a + b + c;
    Quat q;
    if (t > 0.f) { const float s = 2.f * sqrtf(t + 1.f); q = (Quat){{(y.c[2] - z.c[1]) / s, (z.c[0] - x.c[2]) / s, (x.c[1] - y.c[0]) / s, .25f * s}}; }
    else if (a > b && a > c) { const float s = 2.f * sqrtf(mostf(1.f + a - b - c, 1e-9f)); q = (Quat){{.25f * s, (y.c[0] + x.c[1]) / s, (z.c[0] + x.c[2]) / s, (y.c[2] - z.c[1]) / s}}; }
    else if (b > c) { const float s = 2.f * sqrtf(mostf(1.f + b - a - c, 1e-9f)); q = (Quat){{(y.c[0] + x.c[1]) / s, .25f * s, (z.c[1] + y.c[2]) / s, (z.c[0] - x.c[2]) / s}}; }
    else { const float s = 2.f * sqrtf(mostf(1.f + c - a - b, 1e-9f)); q = (Quat){{(z.c[0] + x.c[2]) / s, (z.c[1] + y.c[2]) / s, .25f * s, (x.c[1] - y.c[0]) / s}}; }
    return quat_norm(q);
}
/// Along `way`, and `side` as nearly beside it as can be.
static Quat along_beside(V3 way, V3 side) { const V3 x = unit(way), y = unit(sub(side, mul(x, dot(side, x)))); return onto(x, y, cross(x, y)); }
static Quat brought(V3 from, V3 side, V3 to, V3 side_to) { return then(along_beside(to, side_to), quat_inv(along_beside(from, side))); }
static V3 joint(const Rigged *g, size_t i) { return AT(*g->b, i).at; }
/// A bone's turn in the model is said, those before it being said already; `by`: how far it is off its place on them.
static void stand(Rigged *g, const char *name, Quat q, V3 by) {
    const size_t i = bird_id(g->b, name);
    const uint32_t up = AT(g->up, i);
    if (up == NO_BONE_UP) { AT(g->own, i) = q, AT(g->by, i) = by, AT(g->turn, i) = q, AT(g->at, i) = add(joint(g, i), by); return; }
    AT(g->own, i) = then(quat_inv(AT(g->turn, up)), q), AT(g->by, i) = by, AT(g->turn, i) = q;
    AT(g->at, i) = add(AT(g->at, up), quat_turn(AT(g->turn, up), add(sub(joint(g, i), joint(g, up)), by)));
}
static void with(Rigged *g, const char *name, Quat own) { const uint32_t up = AT(g->up, bird_id(g->b, name)); stand(g, name, then(up == NO_BONE_UP ? STILL : AT(g->turn, up), own), v3(0.f, 0.f, 0.f)); }
static Quat mirrored(Quat q) { return (Quat){{q.c[0], -q.c[1], -q.c[2], q.c[3]}}; }
typedef struct { V3 mid, off; Quat q; } Trunk;
static Trunk trunk_of(const BirdPlan *p, const BirdPose *is) {
    return (Trunk){.mid = bird_trunk(p, .42f, 0.f), .off = v3(is->x, is->y, is->z), .q = then(about(UP, is->yaw), then(about(NORTH, is->roll), about(EAST, is->pitch)))};
}
static V3 on_trunk(const Trunk *t, V3 at) { return add(add(t->mid, t->off), quat_turn(t->q, sub(at, t->mid))); }

static void legs(Rigged *g, const Trunk *t, const BirdPose *is) {
    const BirdPlan *p = g->p;
    const BirdKind *k = &p->k;
    char name[24];
    for (int s = 0; s < 2; s++) {
        const FootPose *f = &is->foot[s];
        const char *e = s ? "r" : "l";
        V3 r[4];
        for (int i = 0; i < 4; i++) r[i] = s ? other_side(p->leg[i]) : p->leg[i];
        const float femur = len(sub(r[1], r[0])), tibia = len(sub(r[2], r[1]));
        // On the ground where it is said to be; drawn up it goes with the trunk: the thigh as it was, the shin back along the belly.
        const V3 ground = add(r[3], v3(s ? -f->x : f->x, f->y, f->z)), up = add(r[1], quat_turn(about(EAST, 26.f - 16.f * ease((k->pitch - 46.f) / 6.f)), sub(r[2], r[1])));
        const Quat fore = then(about(UP, is->yaw * (1.f - f->tuck)), then(quat_slerp(STILL, t->q, f->tuck), about(EAST, (f->lean + 72.f * f->tuck) * (1.f - .62f * mostf(k->leg.boot, 0.f)))));
        const Quat flat = then(quat_slerp(about(UP, is->yaw), fore, f->tuck), about(EAST, f->toes));
        const V3 shank = quat_turn(fore, sub(r[2], r[3])), hip = on_trunk(t, r[0]);
        V3 want = lerp(add(ground, shank), on_trunk(t, up), f->tuck);
        if (f->grips < 1.f) {
            // What it stands on stops it: no toe goes further down than they lie on the ground, their claws too.
            float low = 0.f;
            const float long_leg = p->leg[0].c[2];
            for (int i = 0; i < 4; i++) {
                const ToeLine o = bird_toe(p, i);
                const float claw = p->claws * k->toe.claw;
                if (o.is) low = leastf(low, mostf((o.long_ + claw) * (quat_turn(flat, s ? other_side(o.way) : o.way).c[2] - .012f * 34.f * f->tuck), -o.long_ - claw));
            }
            want.c[2] += mostf(r[3].c[2] + .10f * long_leg * leastf(4.f * f->tuck, 1.f) - low - (want.c[2] - shank.c[2]), 0.f) * (1.f - f->grips);
        }
        const V3 toe = sub(want, shank);
        V3 d = sub(want, hip);
        const float far = withinf(len(d), fabsf(femur - tibia) * 1.02f + 1e-3f, (femur + tibia) * .998f);
        d = unit(d);
        const V3 ankle = add(hip, mul(d, far)), line = unit(sub(r[2], r[0])), bent = sub(sub(r[1], r[0]), mul(line, dot(sub(r[1], r[0]), line)));
        // The knee's way out goes round with the leg, so that there is none in which it turns over.
        const Quat round_ = then(quat_between(quat_turn(t->q, line), d), t->q);
        const V3 pole = quat_turn(round_, bent), out = unit(sub(pole, mul(d, dot(pole, d))));
        const float a = (femur * femur - tibia * tibia + far * far) / (2.f * far), high = sqrtf(mostf(femur * femur - a * a, 0.f));
        const V3 knee = add(hip, add(mul(d, a), mul(out, high))), side = unit(cross(line, bent)), side_to = unit(cross(d, out));
        snprintf(name, sizeof name, "thigh_%s", e); stand(g, name, brought(sub(r[1], r[0]), side, sub(knee, hip), side_to), v3(0.f, 0.f, 0.f));
        snprintf(name, sizeof name, "calf_%s", e); stand(g, name, brought(sub(r[2], r[1]), side, sub(ankle, knee), side_to), v3(0.f, 0.f, 0.f));
        snprintf(name, sizeof name, "foot_%s", e); stand(g, name, fore, v3(0.f, 0.f, 0.f));
        for (int i = 0; i < 4; i++) {
            const ToeLine o = bird_toe(p, i);
            if (!o.is) continue;
            const V3 way = s ? other_side(o.way) : o.way, down = unit(cross(way, v3(0.f, 0.f, -1.f)));
            const float hang = -o.way.c[1] * f->toes, room = (toe.c[2] - r[3].c[2]) / o.long_ + .02f;
            float shut = f->curl + 34.f * f->tuck;
            // What it stands on stops them: they shut no further than there is room under them.
            float lo = 0.f, hi = shut;
            for (int n = 0; n < 12; n++) { const float a = .5f * (lo + hi); if (.52f * sinf(to_radians(hang + .55f * a)) + (.48f + p->claws * k->toe.claw / o.long_) * sinf(to_radians(leastf(hang + 1.5f * a, 90.f))) > room) hi = a; else lo = a; }
            shut = mixed(hi, shut, f->grips);
            snprintf(name, sizeof name, "%s_%s", bird_TOES[i][0], e); stand(g, name, then(flat, about(down, shut * .55f)), v3(0.f, 0.f, 0.f));
            snprintf(name, sizeof name, "%s_%s", bird_TOES[i][1], e); with(g, name, about(down, shut * .95f));
        }
    }
}
/// From one way to another round their corner, never through it.
static V3 swung(V3 a, V3 b, float t) {
    const float la = len(a), lb = len(b);
    if (t <= 0.f || la < 1e-5f || lb < 1e-5f) return a;
    return mul(quat_turn(quat_slerp(STILL, quat_between(unit(a), unit(b)), t), unit(a)), la + (lb - la) * t);
}
static void neck(Rigged *g, const Trunk *t, const BirdPose *is) {
    const BirdPlan *p = g->p;
    const size_t n = p->necks;
    V3 j[BIRD_NECKS + 1];
    float l[BIRD_NECKS];
    float all = 0.f;
    for (size_t i = 0; i < n; i++) l[i] = len(sub(p->neck[i + 1], p->neck[i])), all += l[i];
    // What has next to no neck has its head on its trunk, whatever it is told.
    const V3 from = on_trunk(t, p->neck[0]), level = lerp(on_trunk(t, p->neck[n]), add(add(p->neck[n], t->off), v3(is->head[0], is->head[1], is->head[2])), ease((p->k.neck.long_ - .02f) / .10f));
    const V3 ahead = on_trunk(t, add(p->neck[0], add(mul(p->axis, .93f * all), mul(p->over, .14f * all))));
    V3 want = add(from, swung(sub(level, from), sub(ahead, from), is->stretch));
    // Neither longer than it is nor pushed together so far that it would buckle; it nears either end softly.
    const V3 line = unit(sub(p->neck[n], p->neck[0]));
    const float rest = len(sub(p->neck[n], p->neck[0])), least_ = .62f * rest, most_ = .985f * all, d = len(sub(want, from)), soft = .04f * all;
    // A short neck turns no further on its trunk than the skin over it gives.
    const V3 lies = quat_turn(t->q, line), asked = unit(sub(want, from));
    const float turns = acosf(withinf(dot(lies, asked), -1.f, 1.f)), most_turn = to_radians(22.f + 150.f * leastf(p->k.neck.long_ / .55f, 1.f));
    const V3 way = quat_turn(quat_slerp(STILL, quat_between(lies, asked), turns > .6f * most_turn ? (.6f + .4f * tanhf((turns / most_turn - .6f) / .4f)) * most_turn / turns : 1.f), lies);
    const float up_to = most_ - soft * logf(1.f + expf((most_ - d) / soft)), far = least_ + soft * .5f * logf(1.f + expf((up_to - least_) / (soft * .5f)));
    want = add(from, mul(way, far));
    // It keeps the bends it stands in, straighter the further its head is, and gives to one side the nearer that comes; the lengths of its bones say how much.
    const Quat q = then(quat_between(lies, way), t->q);
    V3 off[BIRD_NECKS + 1];
    float at[BIRD_NECKS + 1];
    V3 gives = mul(p->axis, .02f);
    for (size_t i = 0; i <= n; i++) { const V3 o = sub(p->neck[i], p->neck[0]); at[i] = dot(o, line) / rest, off[i] = sub(o, mul(line, dot(o, line))), gives = add(gives, off[i]); }
    gives = quat_turn(q, unit(sub(gives, mul(line, dot(gives, line)))));
    for (size_t i = 0; i <= n; i++) off[i] = quat_turn(q, off[i]), at[i] += ((float)i / (float)n - at[i]) * withinf((far - rest) / mostf(all - rest, 1e-4f), 0.f, 1.f);
    float lo = 0.f, hi = 4.f;
    for (int turn = 0; turn < 24; turn++) {
        const float much = .5f * (lo + hi);
        float sum = 0.f;
        for (size_t i = 0; i <= n; i++) { j[i] = add(add(from, mul(way, at[i] * far)), add(mul(off[i], leastf(much, 1.f)), mul(gives, (.10f * leastf(much, 1.f) + .5f * mostf(much - 1.f, 0.f)) * all * sinf((float)i / (float)n * .5f * TAU_F)))); if (i) sum += len(sub(j[i], j[i - 1])); }
        if (sum < all) lo = much; else hi = much;
    }
    // To and fro along it, so that every bone is as long as it is.
    for (int turn = 0; turn < 8; turn++) {
        j[n] = want;
        for (size_t i = n; i-- > 0;) j[i] = add(j[i + 1], mul(unit(sub(j[i], j[i + 1])), l[i]));
        j[0] = from;
        for (size_t i = 0; i < n; i++) j[i + 1] = add(j[i], mul(unit(sub(j[i + 1], j[i])), l[i]));
    }
    // Its side goes from the trunk's to the head's.
    const Quat face = then(about(UP, is->yaw + is->look[1]), then(about(NORTH, is->look[2]), about(EAST, is->look[0])));
    const V3 s0 = quat_turn(t->q, EAST), s1 = quat_turn(face, EAST);
    for (size_t i = 0; i < n; i++) {
        char name[16];
        snprintf(name, sizeof name, "neck_%02zu", i + 1);
        stand(g, name, brought(sub(p->neck[i + 1], p->neck[i]), EAST, sub(j[i + 1], j[i]), unit(lerp(s0, s1, ((float)i + .5f) / (float)n))), v3(0.f, 0.f, 0.f));
    }
    stand(g, "head", face, v3(0.f, 0.f, 0.f));
    with(g, "jaw", about(EAST, is->jaw));
    if (p->k.crest > 0.f) with(g, "crest", about(EAST, -is->crest));
    const V3 side = unit(cross(p->look, p->up));
    with(g, "lid_l", about(side, 172.f * is->lid));
    with(g, "lid_r", mirrored(about(side, 172.f * is->lid)));
}
/// Shut: how its three stretches and its feathers lie back along the flank.
static const float SHUT[3] = {104.f, -72.f, 82.f}, SHUT_FEATHERS[5] = {81.f, 86.f, 88.f, 91.f, 90.f};
static void wings(Rigged *g, const Trunk *t, const BirdPose *is) {
    const BirdPlan *p = g->p;
    // On the flank it stands on edge, its upper side out, and leans over the back; it follows how the trunk narrows to the tail.
    const V3 over = unit(add(v3(.90f, 0.f, 0.f), add(mul(p->over, .47f), mul(p->axis, -.10f)))), aft = add(mul(p->axis, -1.f), v3(-.05f, 0.f, 0.f)), back = unit(sub(aft, mul(over, dot(aft, over))));
    const Quat open = onto(p->wing.out, p->wing.back, p->wing.over), shut = onto(cross(back, over), back, over);
    WingBoneAt was[BIRD_WING], now[BIRD_WING];
    bird_wing_at(p, &p->wing, p->shoulder, bird_OPEN, bird_SPREAD, was);
    for (int s = 0; s < 2; s++) {
        const WingPose *w = &is->wing[s];
        // It opens up and out before its stretches unfold, and is drawn in before it comes down.
        const float fold = withinf(w->fold, 0.f, 1.f), in = 1.f - powf(1.f - fold, 2.4f) * (1.f - withinf(w->draw, 0.f, 1.f)), turned = powf(fold, 1.25f);
        // First up or down and round, all in the trunk; then its own twist about its length.
        const Quat q = then(then(about(NORTH, -w->lift), about(UP, -w->sweep)), then(quat_slerp(open, shut, turned), about(EAST, w->twist)));
        const WingFrame f = {quat_turn(q, EAST), quat_turn(q, NORTH), quat_turn(q, UP)};
        char name[24];
        snprintf(name, sizeof name, "clavicle_l");
        const V3 from = joint(g, bird_id(g->b, name)), arm = sub(p->shoulder, from);
        const Quat collar = quat_slerp((Quat){{0.f, 0.f, 0.f, 1.f}}, quat_between(unit(arm), unit(sub(bird_shut_at(p), from))), turned);
        const V3 shoulder = add(from, quat_turn(collar, arm));
        snprintf(name, sizeof name, "clavicle_%s", s ? "r" : "l");
        stand(g, name, then(t->q, s ? mirrored(collar) : collar), v3(0.f, 0.f, 0.f));
        float turn[3], feathers[5];
        for (int i = 0; i < 3; i++) turn[i] = bird_OPEN[i] + (SHUT[i] - bird_OPEN[i]) * in;
        for (int i = 0; i < 5; i++) feathers[i] = bird_SPREAD[i] + (SHUT_FEATHERS[i] - bird_SPREAD[i]) * in;
        feathers[0] -= w->spread * (1.f - in);
        bird_wing_at(p, &f, shoulder, turn, feathers, now);
        const Quat hand = about(f.back, -w->flex), tips = about(f.back, -1.55f * w->flex);
        for (int i = 0; i < BIRD_WING; i++) {
            const V3 a = bird_wing_way(&p->wing, was[i].turn), b = bird_wing_way(&f, now[i].turn);
            Quat r = then(onto(b, cross(f.over, b), f.over), quat_inv(onto(a, cross(p->wing.over, a), p->wing.over)));
            if (i >= BW_HAND && i <= BW_P4) r = then(hand, r);
            if (i >= BW_E1 && i <= BW_E4) r = then(tips, r);
            snprintf(name, sizeof name, "%s_%s", bird_WING[i], s ? "r" : "l");
            stand(g, name, then(t->q, s ? mirrored(r) : r), v3(0.f, 0.f, 0.f));
        }
    }
}
static void posed(Rigged *g, const BirdPose *is) {
    const BirdPlan *p = g->p;
    const Trunk t = trunk_of(p, is);
    for (size_t i = 0; i < g->b->n; i++) with(g, AT(*g->b, i).name, STILL);
    const size_t hips = bird_id(g->b, "pelvis");
    stand(g, "pelvis", t.q, sub(on_trunk(&t, joint(g, hips)), joint(g, hips)));
    with(g, "spine_01", STILL), with(g, "spine_02", STILL);
    legs(g, &t, is), neck(g, &t, is), wings(g, &t, is);
    const V3 over = unit(cross(p->tail_way, EAST));
    const V3 on = over.c[2] < 0.f ? mul(over, -1.f) : over;
    with(g, "tail_01", then(about(EAST, -is->tail), about(on, is->wag)));
    with(g, "tail_fan_l", about(on, -is->fan)), with(g, "tail_fan_r", about(on, is->fan));
    with(g, "tail_02", then(about(EAST, -.35f * is->tail), about(on, .5f * is->wag)));
}

// ------------------------------------------------------------------ the acts
/// `leg`: from the hip to the ground; `span`: of both wings; `u`: 0 to 1 through a round. Lengths of the trunk and seconds.
typedef struct { const BirdPlan *p; const BirdAsk *ask; float leg, span, g, much, speed, round, bob; bool web, heavy; } Doing;
/// Its head to a place in the model.
static void head_to(const BirdPlan *p, BirdPose *o, V3 at) { const V3 d = sub(at, add(p->neck[p->necks], v3(o->x, o->y, o->z))); for (int k = 0; k < 3; k++) o->head[k] = d.c[k]; }
/// Between two poses, its head going round the root of its neck from where it is in the one to where it is in the other.
static BirdPose blended(const BirdPlan *p, const BirdPose *a, const BirdPose *b, float t) {
    BirdPose o = between(a, b, t);
    V3 at[3], root[3];
    const BirdPose *is[3] = {a, b, &o};
    for (int i = 0; i < 3; i++) { const Trunk k = trunk_of(p, is[i]); root[i] = on_trunk(&k, p->neck[0]), at[i] = add(p->neck[p->necks], v3(is[i]->x + is[i]->head[0], is[i]->y + is[i]->head[1], is[i]->z + is[i]->head[2])); }
    head_to(p, &o, add(root[2], swung(sub(at[0], root[0]), sub(at[1], root[1]), t)));
    return o;
}
static float swing(float u) { return sinf(u * TAU_F); }
static float hill(float u, float from, float to) { return u <= from || u >= to ? 0.f : sq(sinf((u - from) / (to - from) * .5f * TAU_F)); }
static float step_(float u, float from, float to) { return ease((u - from) / (to - from)); }
/// Long claws are in the way of a foot that hangs: it hangs the less.
static float hangs(const BirdPlan *p) { return 1.f - .72f * withinf((p->claws * p->k.toe.claw - .045f) / .08f, 0.f, 1.f); }
/// A head on a short neck goes with its body.
static void nears(const Doing *c, BirdPose *o) { for (int k = 0; k < 3; k++) o->head[k] *= leastf(c->p->k.neck.long_ / .25f, 1.f); }
static BirdPose standing(const Doing *c) {
    BirdPose o = {.fan = -13.f};
    for (int s = 0; s < 2; s++) o.wing[s] = (WingPose){.fold = 1.f};
    if (c->p->k.tail.is == TAIL_ARCH) o.fan = 0.f;
    return o;
}
/// How much of a neck it has to turn its head on: an owl's goes with its body.
static float necked(const BirdPlan *p) { return ease((p->k.neck.long_ - .06f) / .20f); }
/// Quick turns of the head with rests between, as birds look about; back where it began.
static void looks(const Doing *c, BirdPose *o, float u) {
    static const float AT_[6] = {.09f, .27f, .44f, .60f, .78f, .93f}, TO[7][3] = {{0.f, 0.f, 0.f}, {34.f, -5.f, 4.f}, {12.f, 9.f, -9.f}, {-30.f, -3.f, 3.f}, {-44.f, 4.f, 10.f}, {-6.f, 11.f, -3.f}, {0.f, 0.f, 0.f}};
    const float quick = withinf(.13f / mostf(c->round, .5f), .008f, .06f), much = c->much * (.8f + .2f * necked(c->p));
    float v[3] = {0.f, 0.f, 0.f};
    for (int i = 0; i < 6; i++) for (int k = 0; k < 3; k++) v[k] += (TO[i + 1][k] - TO[i][k]) * step_(u, AT_[i] - quick * .5f, AT_[i] + quick * .5f);
    o->look[1] += much * v[0], o->look[0] += much * v[1], o->look[2] += much * v[2];
    o->head[0] += much * .0011f * v[0] * c->p->k.neck.long_, o->head[1] += much * -.0016f * fabsf(v[1]) * c->p->k.neck.long_;
    const float shut = withinf(.10f / mostf(c->round, .5f), .006f, .05f);
    o->lid = mostf(hill(u, .275f, .275f + 2.f * shut), hill(u, .795f, .795f + 2.f * shut));
}
static BirdPose idles(const Doing *c, float u) {
    BirdPose o = standing(c);
    const float breath = swing(2.f * u), sway = swing(u);
    o.z = c->much * .0045f * breath - .006f, o.pitch = c->much * -.55f * breath, o.x = c->much * .010f * sway, o.roll = c->much * .8f * sway;
    looks(c, &o, u);
    o.head[2] += .004f * breath;
    // It settles its wings and shakes its tail once.
    const float settle = hill(u, .50f, .60f) * c->much;
    for (int s = 0; s < 2; s++) o.wing[s].lift = 5.f * settle + .8f * breath * c->much;
    o.tail = c->much * (6.f * hill(u, .62f, .67f) + 4.f * hill(u, .67f, .72f)), o.wag = c->much * 7.f * hill(u, .50f, .56f) - c->much * 7.f * hill(u, .55f, .61f);
    return o;
}
static BirdPose walks(const Doing *c, float u) {
    BirdPose o = standing(c);
    const BirdKind *k = &c->p->k;
    // Faster is longer steps and shorter stands; past a run both feet are off the ground between them.
    const float fast = c->speed * c->speed / (c->g * c->leg), stride = c->speed * c->round, stands = withinf(.66f - .17f * sqrtf(fast), .28f, .66f), run = ease((fast - .35f) / .8f);
    float low = 0.f;
    for (int s = 0; s < 2; s++) {
        const float v = u + .5f * (float)s - floorf(u + .5f * (float)s);
        FootPose *f = &o.foot[s];
        const float reach = stride * stands;
        // It comes up from the end of its toes, which stay where they are until they leave.
        const float much = leastf(reach / (.7f * c->leg), 1.f), size_ = leastf(reach / (.5f * c->leg), 1.4f), toe = .97f * k->toe.long_, up = 27.f * much * hangs(c->p), t = v < stands ? v / stands : (v - stands) / (1.f - stands);
        if (v < stands) {
            // It stays where it was put while the bird goes on.
            const float off = ease((t - .70f) / .30f), a = to_radians(up * off);
            f->y = reach * (t - .5f) - toe * (1.f - cosf(a)), f->z = toe * sinf(a), f->toes = up * off, f->lean = 26.f * (t - .45f) * size_ + 20.f * off;
        } else {
            const float e = ease(t), a = to_radians(up * (1.f - ease(t / .45f)));
            f->y = reach * (.5f - e) - toe * (1.f - cosf(a)), f->z = toe * sinf(a) + (.17f + .16f * run) * c->leg * powf(sinf(.5f * TAU_F * powf(t, .85f)), 1.15f);
            f->lean = (26.f * .55f * size_ + 20.f) * (1.f - e) + 46.f * hill(t, 0.f, .86f) - 11.7f * size_ * e;
            f->toes = up * (1.f - ease(t / .45f)) + 24.f * hangs(c->p) * hill(t, .10f, .80f), f->curl = leastf(46.f, 5.5f / k->toe.long_) * hangs(c->p) * hill(t, .16f, .78f);
        }
        // Set down nearer the middle than it stands, the narrower the faster.
        f->x = -.30f * c->p->leg[3].c[0] * (c->web ? .1f : 1.f);
        low += .5f * reach;
    }
    const float beat = cosf(2.f * TAU_F * (u - .5f * stands)), side = swing(u - .5f * stands + .25f), waddle = c->web ? 1.f : .30f;
    o.z = -.050f * low - .018f * c->leg - (.028f + .05f * run) * c->leg * (run > .5f ? beat : -beat) * leastf(fast * 3.f + .3f, 1.f);
    o.x = side * .16f * c->p->leg[3].c[0] * waddle * 2.f, o.roll = -side * 7.f * waddle * c->much, o.yaw = side * (3.f + 5.f * waddle) * .5f * c->much, o.pitch = 3.f + 6.f * run + 1.4f * beat;
    // The head stays where it is while the body goes on under it, and goes on itself in one quick push: twice in a round.
    const float half = 2.f * u - floorf(2.f * u), hold = .62f, goes = .5f * stride, bob = c->bob * (1.f - run) * c->much, push = half < hold ? half / hold * .5f : .5f * (1.f - ease((half - hold) / (1.f - hold)));
    o.head[1] = bob * leastf(goes, .30f * k->neck.long_ + .12f) * (push - .25f) * 1.2f - .04f - .30f * run * k->neck.long_, o.head[2] = -o.z * .75f - .06f * run * k->neck.long_ + .012f * bob * (half < hold ? 0.f : hill(half, hold, 1.f));
    o.head[0] = -o.x * .7f, o.look[1] = -o.yaw, o.look[0] = -2.f * run;
    o.tail = 2.f * beat, o.wag = -side * 9.f * waddle * c->much, o.stretch = .25f * run * (k->neck.long_ < .5f);
    for (int s = 0; s < 2; s++) o.wing[s].lift = 1.4f * beat * leastf(fast, 1.f);
    nears(c, &o);
    return o;
}
static BirdPose hops(const Doing *c, float u) {
    BirdPose o = standing(c);
    const float hang = hangs(c->p), up = .30f, down = .74f, stay = 1.f - down + up, ground = c->speed * c->round * stay, high = (.17f + .13f * hang) * c->leg * c->much, air = withinf((u - up) / (down - up), 0.f, 1.f);
    // On the ground the feet stay and the body goes over them; in the air they swing on ahead.
    const float flies = 4.f * air * (1.f - air), on = u <= up ? (u + 1.f - down) / stay : u >= down ? (u - down) / stay : 0.f, y = air > 0.f && air < 1.f ? ground * (.5f - ease(air)) : ground * (on - .5f);
    const float crouch = .8f * hill(u, -.16f, .24f) + hill(u, .70f, 1.08f) + hill(u + 1.f, .70f, 1.08f), push = u < up ? ease((u - .16f) / (up - .16f)) : 1.f - ease(air / .4f);
    for (int s = 0; s < 2; s++) o.foot[s] = (FootPose){.x = -.12f * c->p->leg[3].c[0], .y = y, .z = high * powf(flies, .7f) + .30f * c->p->k.toe.long_ * push * hang, .toes = (28.f * push + 22.f * flies) * hang, .curl = 40.f * flies * hang, .lean = (22.f * push + 26.f * flies) * (.4f + .6f * hang) - 6.f * crouch * hang};
    o.z = 1.15f * high * powf(flies, .7f) + .05f * c->leg * push - .16f * leastf(c->leg, .8f) * crouch, o.pitch = 5.f * crouch - 7.f * push, o.tail = 9.f * flies - 5.f * crouch, o.fan = -13.f + 8.f * flies;
    o.head[2] = -.12f * o.z, o.head[1] = -.03f * flies;
    for (int s = 0; s < 2; s++) o.wing[s].lift = 4.f * flies * c->much;
    nears(c, &o);
    return o;
}
static float neck_long(const BirdPlan *p) { float l = 0.f; for (size_t i = 0; i < p->necks; i++) l += len(sub(p->neck[i + 1], p->neck[i])); return l; }
/// Its head carried along by its trunk, as far as it has no neck.
static void carried(const BirdPlan *p, BirdPose *o) {
    const Trunk t = trunk_of(p, o);
    const V3 at = add(p->neck[p->necks], v3(o->x + o->head[0], o->y + o->head[1], o->z + o->head[2]));
    head_to(p, o, lerp(on_trunk(&t, p->neck[p->necks]), at, necked(p)));
    o->stretch *= necked(p);
}
/// How far down its legs let it: past that its shins would lie on its feet.
static float sinks(const BirdPlan *p) { return p->leg[0].c[2] - p->leg[2].c[2] - .42f * p->k.leg.tibia; }
/// The end of its beak on the ground before it: it bends down as far as its neck does not reach.
static BirdPose pecking(const Doing *c) {
    const BirdPlan *p = c->p;
    BirdPose o = standing(c);
    const float l = neck_long(p), nod = 50.f + 15.f * (1.f - necked(p));
    const V3 beak = quat_turn(about(EAST, nod), sub(add(p->beak, add(mul(p->ahead, .97f * p->k.beak.long_), mul(p->up, -.35f * p->k.beak.hook * p->k.beak.high))), p->neck[p->necks]));
    const float drop = leastf((c->leg > 1.f ? .36f : .60f) * c->leg, sinks(p));
    for (int i = 0; i <= 45; i++) {
        o.pitch = 1.8f * (float)i, o.z = -drop * sqrtf((float)i / 45.f), o.y = (.25f * leastf(l, 1.f) - .10f) * (float)i / 45.f + .16f * mostf(l - .8f, 0.f);
        const Trunk t = trunk_of(p, &o);
        const V3 root = on_trunk(&t, p->neck[0]);
        V3 at = sub(v3(0.f, 0.f, .010f), v3(0.f, 0.f, beak.c[2]));
        at.c[1] = root.c[1] - .74f * l;
        head_to(p, &o, at);
        // An owl has its skin loose about its legs and no neck: it does not bend so far.
        if (len(sub(at, root)) < .95f * l || (p->k.head.disc > 0.f && i >= 26)) break;
    }
    o.look[0] = nod, o.tail = -.12f * o.pitch + p->raised * leastf(mostf(o.pitch, 0.f) / 20.f, 1.f);
    return o;
}
static BirdPose pecks(const Doing *c, float u) {
    const BirdPose up = standing(c), down = pecking(c);
    // Down, three taps, a look up between the second and the third, and up again.
    const float near = .16f + .10f * c->much, taps = near * (1.f - mostf(mostf(hill(u, .20f, .32f), hill(u, .34f, .46f)), hill(u, .60f, .72f))), raised = .34f * hill(u, .45f, .62f);
    const float t = step_(u, .04f, .24f) * (1.f - step_(u, .72f, .94f));
    BirdPose o = blended(c->p, &up, &down, withinf(t * (1.f - raised) - taps * step_(u, .12f, .24f) * (1.f - step_(u, .70f, .80f)), 0.f, 1.f));
    // A long neck swings down no lower than the ground.
    o.head[2] = mostf(o.head[2], down.head[2] + down.z - o.z);
    o.jaw = 13.f * mostf(mostf(hill(u, .25f, .33f), hill(u, .39f, .47f)), mostf(hill(u, .65f, .73f), .8f * hill(u, .84f, .92f)));
    o.lid = mostf(hill(u, .235f, .285f), hill(u, .90f, .97f)), o.look[1] = 16.f * hill(u, .46f, .60f) * c->much;
    return o;
}
/// `u`: 0 its wings are raised, to .56 they come down.
static BirdPose flaps(const Doing *c, float u) {
    BirdPose o = standing(c);
    const BirdKind *k = &c->p->k;
    const float down = .56f, a = u < down ? .5f * u / down : .5f + .5f * (u - down) / (1.f - down), beat = cosf(a * TAU_F), late = cosf((a - .10f) * TAU_F), rise = hill(u, down - .04f, 1.02f), press = hill(u, .02f, down + .06f);
    const float wide_ = (c->heavy ? 38.f : 50.f) * c->much;
    o.pitch = k->pitch - 9.f + 1.5f * beat, o.z = -.040f * c->much * beat, o.stretch = k->neck.bend > 1.2f ? .12f : k->neck.long_ > .4f ? 1.f : .60f, o.tail = c->p->raised + -3.f - 3.f * beat, o.fan = -8.f + 5.f * press;
    o.look[0] = .5f * (1.f - necked(c->p)) * o.pitch;
    for (int s = 0; s < 2; s++) {
        o.foot[s] = (FootPose){.tuck = 1.f, .grips = 1.f};
        o.wing[s] = (WingPose){.lift = 6.f + wide_ * beat, .draw = .40f * rise * leastf(c->much, 1.f), .sweep = -9.f * press + 5.f * rise, .twist = 10.f * press - 13.f * rise - (.55f * k->pitch - 4.f), .flex = (16.f * press - 22.f * rise) * c->much + 5.f * (late - beat), .spread = 7.f * press};
    }
    return o;
}
static BirdPose glides(const Doing *c, float u) {
    BirdPose o = flaps(c, 0.f);
    const BirdKind *k = &c->p->k;
    const float a = swing(u) * c->much, b = swing(2.f * u + .13f) * c->much;
    // Fingered wings lie flat with their ends bent up; pointed ones arch, the hand below the arm.
    const float arch = k->wing.point;
    o.pitch = k->pitch - 7.f + .8f * b, o.z = .014f * a, o.roll = 1.6f * a, o.tail = c->p->raised + -2.f + 1.5f * b, o.fan = 1.f + 3.f * a, o.wag = -2.5f * a;
    for (int s = 0; s < 2; s++) { const float m = s ? -1.f : 1.f; o.wing[s] = (WingPose){.lift = -1.f + 7.f * arch - 1.6f * a * m + b, .draw = .05f + .05f * arch, .sweep = -2.f, .twist = -1.5f * a * m - (.55f * k->pitch - 3.f), .flex = 9.f * (1.f - arch) - 13.f * arch + 2.5f * b, .spread = 7.f * (1.f - arch)}; }
    return o;
}
static void banked(const Doing *c, BirdPose *o) {
    const float b = (float)c->ask->bank;
    o->roll += b, o->look[2] += .35f * b, o->look[1] += .22f * b, o->wag += .20f * b;
    for (int s = 0; s < 2; s++) o->wing[s].lift += (s ? 1.f : -1.f) * -.06f * b;
}
/// How much higher it is where its feet swing under it: long toes on short legs reach the ground.
static float drops(const Doing *c) { return leastf(.9f * mostf(c->p->k.toe.long_ - .35f * c->leg, 0.f), .16f); }
/// Raised and open, before the first beat.
static BirdPose crouched(const Doing *c) {
    BirdPose o = standing(c);
    o.z = -leastf(leastf(.34f * c->leg, c->leg > 1.f ? .19f : .26f), .85f * sinks(c->p)), o.pitch = 9.f, o.y = .02f, o.head[2] = .10f * c->leg, o.head[1] = -.05f, o.tail = -4.f;
    return o;
}
/// `t` and `end` in seconds; `leaps`: when its feet leave the ground. The beats are such that it ends where flaps() begins.
static BirdPose takes_off(const Doing *c, float t, float end, float leaps) {
    const float r = c->round, slow = leaps, beats = (t - end) / r;
    const BirdPose stood = standing(c), low = crouched(c), fly = flaps(c, beats - floorf(beats));
    BirdPose o = blended(c->p, &stood, &low, step_(t, 0.f, .62f * slow));
    const float push = step_(t, .66f * slow, slow + .10f * r), away = step_(t, slow - .05f * r, slow + 1.1f * r), wings_ = step_(t, .30f * slow, .97f * slow);
    BirdPose tall = stood;
    tall.z = .16f * c->leg + drops(c), tall.pitch = -6.f;
    for (int s = 0; s < 2; s++) tall.foot[s] = (FootPose){.z = .34f * c->p->k.toe.long_ * hangs(c->p), .toes = 30.f * hangs(c->p), .lean = 24.f};
    o = blended(c->p, &o, &tall, push);
    o = blended(c->p, &o, &fly, away);
    for (int s = 0; s < 2; s++) {
        WingPose *w = &o.wing[s];
        const WingPose shut = stood.wing[s], beat = fly.wing[s];
        const float x[7] = {shut.fold, shut.draw, shut.lift, shut.sweep, shut.twist, shut.flex, shut.spread}, y[7] = {beat.fold, beat.draw, beat.lift * (1.f + .15f * (1.f - away)), beat.sweep, beat.twist, beat.flex, beat.spread};
        float z[7];
        for (int k = 0; k < 7; k++) z[k] = mixed(x[k], y[k], wings_);
        memcpy(w, z, sizeof *w);
    }
    o.fan = mixed(o.fan, 9.f, hill(t, .5f * slow, slow + 1.8f * r));
    return o;
}
static BirdPose lands(const Doing *c, float t, float end, float touch) {
    const float r = c->round, beats = t / r;
    const BirdPose stood = standing(c), low = crouched(c);
    BirdPose fly = flaps(c, beats - floorf(beats)), brake = fly;
    const BirdKind *k = &c->p->k;
    // It stands up on the air, its feet before it, its tail spread, and beats forward.
    brake.pitch = k->pitch - (k->pitch < 20.f ? 33.f : k->head.disc > 0.f ? 44.f : 52.f), brake.stretch = .25f, brake.tail = c->p->raised - 16.f, brake.fan = 12.f, brake.z = .05f * c->leg + drops(c), brake.look[0] = mixed(.55f * brake.pitch, 10.f, necked(c->p));
    for (int s = 0; s < 2; s++) brake.wing[s].sweep -= 16.f, brake.wing[s].lift = 27.f + .80f * (brake.wing[s].lift - 6.f), brake.wing[s].twist -= 14.f, brake.foot[s] = (FootPose){.y = -.10f, .z = .34f * c->leg, .lean = -14.f, .toes = -12.f};
    BirdPose o = blended(c->p, &fly, &brake, step_(t, .05f * touch, .80f * touch));
    const float down = step_(t, .70f * touch, touch), bend = step_(t, touch - .1f * r, touch + .30f * (end - touch)), up = step_(t, touch + .30f * (end - touch), end), shut = step_(t, touch + .02f * r, touch + .78f * (end - touch));
    WingPose had[2] = {o.wing[0], o.wing[1]};
    for (int s = 0; s < 2; s++) { FootPose *f = &o.foot[s]; const float left = 1.f - down; f->grips *= left, f->x *= left, f->y *= left, f->z *= left, f->lean *= left, f->toes *= left, f->tuck *= left; }
    o = blended(c->p, &o, &low, bend);
    o = blended(c->p, &o, &stood, up);
    for (int s = 0; s < 2; s++) { BirdPose a = o, b = stood; a.wing[s] = had[s]; a = between(&a, &b, shut); o.wing[s] = a.wing[s]; }
    return o;
}
static BirdPose perches(const Doing *c, float u) {
    BirdPose o = idles(c, u);
    const BirdKind *k = &c->p->k;
    // Its toes go round the branch.
    const float r = c->ask->branch > 0. ? .5f * (float)c->ask->branch / c->p->size : .42f * k->toe.long_, shut = leastf(to_degrees(.26f * k->toe.long_ / (r + .5f * k->toe.thick)) / .55f, 88.f);
    // The branch lies on the ground: its underside is at 0, and the bird stands so much higher.
    const float over = 2.f * r + .6f * k->toe.thick;
    // It sits up again, not as far as its tail had it lean on the ground, its head going along, and lets that hang.
    const float back = k->head.disc > 0.f ? 0.f : 4.f + .4f * c->p->leant;
    const Trunk sat = trunk_of(c->p, &(BirdPose){.pitch = -back});
    const V3 stood = c->p->neck[c->p->necks], up = sub(on_trunk(&sat, stood), stood);
    o.head[1] += up.c[1], o.head[2] += up.c[2], o.tail += c->p->raised;
    o.z += over - leastf(leastf(.24f * c->leg, .18f), .7f * sinks(c->p)), o.y += .06f, o.pitch -= back, o.head[2] -= .04f * c->leg;
    for (int s = 0; s < 2; s++) o.foot[s] = (FootPose){.x = -.10f * c->p->leg[3].c[0], .z = over, .curl = shut, .lean = 5.f, .grips = 1.f};
    o.tail += 3.f * swing(2.f * u + .2f) * c->much;
    return o;
}
static BirdPose swims(const Doing *c, float u) {
    BirdPose o = standing(c);
    // Its root is on the ground it could stand on, so high that its webs, hanging, clear it; the water is a third up its body.
    const float deep = mostf(c->p->k.toe.long_ - .24f * c->leg, 0.f), beat = swing(2.f * u + .1f);
    o.z = deep + .010f * beat, o.pitch = -1.f + 1.2f * beat, o.roll = 1.2f * swing(u) * c->much, o.head[1] = -.018f * beat, o.head[2] = -.6f * .010f * beat;
    for (int s = 0; s < 2; s++) {
        // Back with the webs open, forward with them shut.
        const float v = u + .5f * (float)s - floorf(u + .5f * (float)s), back = v < .62f ? ease(v / .62f) : 1.f - ease((v - .62f) / .38f), shut = v < .62f ? 0.f : hill(v, .62f, 1.f);
        o.foot[s] = (FootPose){.x = -.2f * c->p->leg[3].c[0], .y = (.62f * back - .16f) * c->leg * .8f, .z = deep + (.18f + .20f * shut) * c->leg, .lean = 12.f + 56.f * back, .toes = 24.f + 46.f * back, .curl = 58.f * shut, .grips = 1.f};
    }
    o.wag = 5.f * swing(u) * c->much;
    return o;
}
static BirdPose calls(const Doing *c, float u) {
    BirdPose o = standing(c);
    const bool cock = c->p->k.tail.is == TAIL_ARCH;
    const float up = step_(u, .05f, .24f) * (1.f - step_(u, .80f, .97f)), l = c->p->k.neck.long_, one = hill(u, .24f, .46f), two_ = hill(u, .50f, .74f), open = cock ? powf(hill(u, .18f, .84f), .35f) : mostf(one, two_);
    o.pitch = -7.f * up * c->much + 3.f * open, o.z = (.05f * up - .02f * open) * c->leg, o.head[1] = (-.30f * open + .04f * up) * leastf(l, .5f) - .03f * up, o.head[2] = up * c->much * (.10f + .16f * leastf(l, .6f)) * (cock ? 1.4f : 1.f), o.look[0] = -(cock ? 26.f : 10.f) * up * c->much + 6.f * open;
    o.jaw = 31.f * open * c->much, o.crest = 20.f * open, o.tail = -6.f * open, o.fan += 9.f * open, o.lid = .30f * open;
    for (int s = 0; s < 2; s++) o.wing[s].lift = 7.f * open * c->much, o.wing[s].fold = 1.f - .07f * open;
    return o;
}
static BirdPose dies(const Doing *c, float u) {
    const BirdPlan *p = c->p;
    const BirdKind *k = &p->k;
    const BirdPose stood = standing(c);
    // Hit; it drops, rolls over its side, and lies on its back with its wings fallen open and its feet shut.
    BirdPose hit = stood, side = stood, lies = stood;
    const float mid = bird_trunk(p, .42f, 0.f).c[2], l = neck_long(p);
    hit.pitch = k->neck.bend > 1.2f ? -3.f : -12.f, hit.z = c->leg > 1.f ? 0.f : -.10f * c->leg, hit.look[0] = k->neck.bend > 1.2f ? -8.f : -24.f, hit.head[1] = k->neck.bend > 1.2f ? 0.f : .10f, hit.jaw = 20.f, hit.fan = 6.f;
    side.pitch = .8f * k->pitch, side.roll = 78.f, side.z = 1.47f * k->wide - mid, side.x = .10f, side.look[2] = mixed(78.f, 60.f, necked(p)), side.look[0] = mixed(side.pitch, 8.f, necked(p)), side.stretch = .8f, side.jaw = 14.f, side.fan = 2.f;
    lies.pitch = k->pitch - 4.f, lies.roll = 171.f, lies.z = 1.14f * k->deep + .026f * ease((l - .5f) / .4f) - mid, lies.x = .34f * k->wide, lies.yaw = 9.f, lies.jaw = 9.f, lies.fan = -4.f, lies.lid = .86f, lies.tail = p->raised + 7.f;
    const float bends = necked(p);
    lies.look[2] = mixed(171.f, 118.f, bends), lies.look[1] = 22.f * bends, lies.look[0] = mixed(lies.pitch, 4.f, bends);
    const Trunk t = trunk_of(p, &lies);
    head_to(p, &lies, add(on_trunk(&t, p->neck[0]), v3(.34f * l, -.78f * l, 0.f)));
    // On the side of its skull, the end of its beak off the ground.
    const Quat face = then(about(UP, lies.yaw + lies.look[1]), then(about(NORTH, lies.look[2]), about(EAST, lies.look[0])));
    const float skull = quat_turn(face, sub(p->skull, p->neck[p->necks])).c[2], tip = quat_turn(face, sub(add(p->beak, mul(p->ahead, k->beak.long_)), p->neck[p->necks])).c[2];
    lies.head[2] += .040f * ease((l - .7f) / .4f) + mostf(.54f * mostf(k->head.wide, k->head.high) - skull, .2f * k->beak.high - tip) - (p->neck[p->necks].c[2] + lies.z + lies.head[2]);
    carried(p, &lies), carried(p, &side), carried(p, &hit);
    for (int s = 0; s < 2; s++) {
        hit.wing[s] = (WingPose){.fold = .55f, .lift = 26.f};
        side.wing[s] = s ? (WingPose){.fold = .35f, .lift = 30.f, .flex = 14.f} : (WingPose){.fold = 1.f, .lift = 2.f};
        lies.wing[s] = s ? (WingPose){.draw = .42f, .lift = 2.f, .sweep = 14.f, .twist = -.55f * k->pitch, .flex = -3.f} : (WingPose){.draw = .60f, .lift = 1.f, .sweep = 20.f, .twist = -.55f * k->pitch, .flex = -3.f};
        side.foot[s] = (FootPose){.tuck = 1.f - .16f * mostf(k->leg.boot, 0.f), .curl = 9.f, .lean = -6.f}, lies.foot[s] = (FootPose){.tuck = s ? .94f : 1.f, .curl = s ? 30.f : 44.f, .lean = s ? -34.f : -20.f, .toes = 20.f};
    }
    BirdPose o = blended(c->p, &stood, &hit, step_(u, 0.f, .16f));
    o = blended(c->p, &o, &side, step_(u, .20f, .49f));
    o = blended(c->p, &o, &lies, step_(u, .38f, .74f));
    // Its legs give way before it goes over, and the wing it rolls on opens only once it is off it.
    for (int s = 0; s < 2; s++) { BirdPose a = between(&stood, &hit, step_(u, 0.f, .16f)); a = between(&a, &side, step_(u, .05f, .24f)), a = between(&a, &lies, step_(u, .38f, .74f)), o.foot[s] = a.foot[s]; }
    { BirdPose a = between(&stood, &hit, step_(u, 0.f, .16f)); a = between(&a, &side, step_(u, .14f, .34f)), a = between(&a, &lies, step_(u, .60f, .80f)), o.wing[0] = a.wing[0]; }
    // It shakes once more as it comes to lie.
    const float last = hill(u, .72f, .86f) * c->much;
    o.z += .020f * last;
    for (int s = 0; s < 2; s++) o.wing[s].lift -= 7.f * last;
    return o;
}

/// Degrees about x, then y, then z that make a turn, as near those before it as can be.
static D3 angles(Quat q, const D3 *last) {
    const double x = (double)q.c[0], y = (double)q.c[1], z = (double)q.c[2], w = (double)q.c[3], s = within(2. * (w * y - z * x), -1., 1.);
    D3 r = fabs(s) > .999999 ? d3(0., asin(s), 2. * (s < 0. ? 1. : -1.) * atan2(x, w)) : d3(atan2(2. * (w * x + y * z), 1. - 2. * (x * x + y * y)), asin(s), atan2(2. * (w * z + x * y), 1. - 2. * (y * y + z * z)));
    for (int k = 0; k < 3; k++) { r.c[k] *= 57.29577951308232; if (last) r.c[k] += round((last->c[k] - r.c[k]) / 360.) * 360.; r.c[k] = round(r.c[k] * 1e4) / 1e4; }
    return r;
}
bool bird_moved(Mem *m, const RBirdRecipe *r, const BirdAct *act, const BirdAsk *ask, double fps, BirdMoved *out, const char **why) {
    BirdPlan p;
    if (!bird_plan(m, r, &p, why)) return false;
    const BirdKind *k = &p.k;
    const char *what = act->name;
#define IS(word) (!strcmp(what, word))
    if (IS("swim") && k->toe.is != TOES_WEB) { *why = rig_words(m, "%s %s does not swim; a duck, a goose, a swan and a gull do", strchr("eo", k->name[0]) ? "an" : "a", k->name); return false; }
    if (IS("perch") && (k->toe.is == TOES_RUN || k->toe.is == TOES_WEB)) { *why = rig_words(m, "a %s holds no branch with its feet; one that perches is a sparrow, pigeon, crow, parrot, hawk, eagle, owl, chicken or heron", k->name); return false; }
    if (k->toe.is == TOES_RUN && (IS("flap") || IS("glide") || IS("take_off") || IS("land"))) { *why = rig_words(m, "an ostrich does not fly: it runs, walk(speed=) to 15"); return false; }
    Doing c = {.p = &p, .ask = ask, .leg = p.leg[0].c[2], .span = 2.f * (k->wing.upper + k->wing.fore + k->wing.hand + .9f * k->wing.prim), .g = 9.81f / p.size, .much = (float)ask->much, .web = k->toe.is == TOES_WEB && k->beak.flat > .3f};
    c.heavy = c.span * p.size > 1.1f;
    c.bob = c.web || k->toe.is == TOES_RUN || k->head.disc > 0.f ? .35f : 1.f;
    // Its own pace, as its legs and wings are long: steps go with the root of the leg, beats are the slower the wider the wings.
    const float pace = sqrtf(c.g * c.leg), legs_m = c.leg * p.size, wings_m = c.span * p.size;
    float round_, beat = withinf(3.9f * powf(.95f / wings_m, .62f), 1.6f, leastf((float)fps / 6.f, 9.f));
    c.speed = ask->speed > 0. ? (float)ask->speed / p.size : IS("walk") ? (k->toe.is == TOES_YOKE ? .30f : .42f) * pace : IS("hop") ? (k->toe.is == TOES_YOKE ? .36f : .52f) * pace : IS("swim") ? .30f * sqrtf(c.g) : 1.f;
    const float slow = sqrtf(withinf(legs_m / .15f, .35f, 6.f));
    if (IS("walk")) { const float fast = c.speed * c.speed / (pace * pace); round_ = c.leg * 1.95f * powf(fast, .30f) / c.speed; }
    else if (IS("hop")) round_ = mostf(sqrtf(8.f * .30f * legs_m / 9.81f) / .40f, .40f);
    else if (IS("flap") || IS("take_off") || IS("land")) round_ = 1.f / beat;
    else round_ = IS("glide") ? 3.2f : IS("swim") ? 1.25f * sqrtf(slow) : IS("idle") ? 5.f : IS("perch") ? 6.f : IS("peck") ? 1.7f * sqrtf(mostf(slow, .6f)) : IS("call") ? (k->tail.is == TAIL_ARCH ? 2.2f : 1.3f) : 1.7f * sqrtf(slow);
    // Those that go through several beats have a time of their own; `seconds` stretches all of it.
    const float beats = IS("land") ? mostf(ceilf(.58f / round_), 3.f) : 3.f;
    float leaps = .34f * sqrtf(slow), touch = beats * round_, all = IS("take_off") ? leaps + 3.f * round_ : IS("land") ? touch + .62f * sqrtf(slow) : round_, rounds = 1.f;
    if (ask->seconds > 0.) {
        if (act->looped) rounds = mostf(roundf((float)ask->seconds / all), 1.f);
        const float by = (float)ask->seconds / (all * rounds);
        all = (float)ask->seconds, round_ *= by, leaps *= by, touch *= by;
    }
    // Whole frames, so that a round ends where it began.
    const size_t n = place(round((double)all * fps)) > 2 ? place(round((double)all * fps)) : 2;
    *out = (BirdMoved){.seconds = (double)n / fps, .looped = act->looped};
    const float fit = (float)out->seconds / all;
    c.round = round_ * fit, leaps *= fit, touch *= fit, all *= fit;
    const SkelBones bones = bird_plan_bones(m, &p);
    Rigged g = {.p = &p, .b = &bones};
    SIZED(m, g.up, bones.n); SIZED(m, g.turn, bones.n); SIZED(m, g.own, bones.n); SIZED(m, g.at, bones.n); SIZED(m, g.by, bones.n);
    BirdTracks tracks = {0};
    for (size_t i = 0; i < bones.n; i++) {
        const SkelBone b = AT(bones, i);
        AT(g.up, i) = b.on ? bird_id(&bones, b.on) : NO_BONE_UP;
        BirdTrack t = {.bone = b.name};
        SIZED(m, t.keys, n + 1);
        PUSH(m, tracks, t);
    }
    for (size_t i = 0; i <= n; i++) {
        const float t = (float)((double)i / fps), v = act->looped ? (float)i / (float)n * rounds : (float)i / (float)n, u = act->looped ? v - floorf(v) : v;
        BirdPose is = IS("idle") ? idles(&c, u) : IS("walk") ? walks(&c, u) : IS("hop") ? hops(&c, u) : IS("peck") ? pecks(&c, u) : IS("take_off") ? takes_off(&c, t, all, leaps) : IS("flap") ? flaps(&c, u) : IS("glide") ? glides(&c, u) : IS("land") ? lands(&c, t, all, touch)
            : IS("perch") ? perches(&c, u) : IS("swim") ? swims(&c, u) : IS("call") ? calls(&c, u) : dies(&c, u);
        if (act->flies) banked(&c, &is);
        posed(&g, &is);
        if (ask->travel) {
            // How far it has gone: evenly, or growing from standing and dying away to it.
            const float air = IS("take_off") ? mostf(t - leaps, 0.f) : IS("land") ? leastf(t, touch) : t, span_ = IS("take_off") ? all - leaps : touch;
            const float gone = IS("take_off") ? .5f * air * air / span_ : IS("land") ? air - .5f * air * air / span_ : air, v0 = IS("take_off") || IS("land") ? (ask->speed > 0. ? c.speed : 5.f / p.size) : c.speed;
            const size_t root = bird_id(&bones, "root");
            AT(g.by, root) = v3(0.f, -v0 * gone, IS("take_off") ? .55f * v0 * gone : IS("land") ? .55f * v0 * (gone - .5f * span_) : 0.f);
        }
        for (size_t b = 0; b < bones.n; b++) {
            BirdTrack *to = &AT(tracks, b);
            BirdKey key = {.t = (double)i / fps, .rot = angles(AT(g.own, b), i ? &AT(to->keys, i - 1).rot : NULL)};
            for (int q = 0; q < 3; q++) key.at.c[q] = round((double)(AT(g.by, b).c[q] * p.size) * 1e6) / 1e6, to->turns |= fabs(key.rot.c[q]) > 1e-3, to->goes |= fabs(key.at.c[q]) > 1e-6;
            AT(to->keys, i) = key;
        }
    }
    for (size_t b = 0; b < tracks.n; b++) if (AT(tracks, b).turns || AT(tracks, b).goes) PUSH(m, out->tracks, AT(tracks, b));
#define LASTS(NAME, AT_S, BONE, LONG) PUSH(m, out->cues, ((BirdCue){NAME, AT_S, BONE, LONG}))
#define CUE(NAME, AT_S, BONE) LASTS(NAME, AT_S, BONE, 0.)
    const double whole = out->seconds / (double)rounds;
    for (int i = 0; i < (int)rounds; i++) {
        const double from = whole * i;
        if (IS("walk")) for (int s = 0; s < 2; s++) CUE("footstep", from + whole * (s ? .5 : 0.), s ? "foot_r" : "foot_l");
        else if (IS("hop")) CUE("footstep", from + whole * .74, "foot_l");
        else if (IS("flap")) CUE("flap", from + whole * .06, "spine_02");
    }
    if (IS("peck")) { static const double AT_[3] = {.26, .40, .66}; for (int i = 0; i < 3; i++) CUE("peck", AT_[i] * out->seconds, "head"); }
    else if (IS("take_off")) { CUE("takeoff", (double)leaps, "foot_l"); for (int i = 0; i < 3; i++) CUE("flap", (double)(leaps + ((float)i + .06f) * c.round), "spine_02"); }
    else if (IS("land")) { LASTS("alighting", 0., "spine_02", (double)(touch + .78f * ((float)out->seconds - touch))); for (int i = 0; i < (int)beats; i++) CUE("flap", (double)(((float)i + .06f) * c.round), "spine_02"); CUE("land", (double)touch, "foot_l"); }
    else if (IS("call")) CUE("call", .24 * out->seconds, "jaw");
    else if (IS("dead")) { LASTS("falling", 0., "pelvis", out->seconds); CUE("fall", .46 * out->seconds, "pelvis"); }
#undef CUE
#undef LASTS
#undef IS
    return true;
}
