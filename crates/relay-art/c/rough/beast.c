// A beast to begin from: made by c/beast without its hair, brought into its stance, its hanging ears and lips put on, and its places named.
#include <stdio.h>
#include "rough/herd.h"

static const char *const PARTS[] = {"head", NULL};
/// c/beast's own sliders that a form takes, what the usual is, and those that are only here.
static RoughSliders sliders(Mem *m, const char *kind) {
    const HerdKind *of = herd_of(kind);
    const BeastKind *k = beast_kind((Text){of->base, strlen(of->base)});
    RoughSliders o = {0};
    for (size_t i = 0; i < BEAST_BODY; i++) {
        const BodySlider *b = &beast_BODY[i];
        if (!strcmp(b->name, "wings") && !k->has_wing) continue;
        if (!strcmp(b->name, "horns") && !k->horns.n && strcmp(kind, "cow") != 0 && strcmp(kind, "goat") != 0) continue;
        float usual = !strcmp(b->name, "bulk") || !strcmp(b->name, "muscle") ? 0.5f : !strcmp(b->name, "age") ? 0.4f : 1.f;
        const struct { const char *name; float v; } own[] = {{"bulk", of->bulk}, {"muscle", of->muscle}, {"legs", of->legs}, {"neck", of->neck}, {"muzzle", of->muzzle}, {"horns", of->horns}};
        for (size_t j = 0; j < sizeof own / sizeof *own; j++) if (own[j].v > 0.f && !strcmp(own[j].name, b->name)) usual = own[j].v;
        PUSH(m, o, (RoughSlider){b->name, (float)b->least, (float)b->most, usual});
    }
    PUSH(m, o, (RoughSlider){"broad", 0.6f, 1.6f, 1.f});
    PUSH(m, o, (RoughSlider){"stop", 0.f, 1.f, of->stop > 0.f ? of->stop : 0.5f});
    PUSH(m, o, (RoughSlider){"tall", 0.6f, 1.6f, 1.f});
    PUSH(m, o, (RoughSlider){"stout", 0.f, 1.f, 0.f});
    if (k->skull.ear_size[0] > 0.f) { PUSH(m, o, (RoughSlider){"hang", 0.f, 1.f, of->hang}); PUSH(m, o, (RoughSlider){"low", 0.f, 1.f, 0.f}); }
    if (k->skull.fang > 0.05f) PUSH(m, o, (RoughSlider){"lips", 0.f, 1.f, of->lips});
    return o;
}
static RoughNames poses(Mem *m, const char *kind) {
    const BeastKind *k = beast_kind((Text){herd_of(kind)->base, strlen(herd_of(kind)->base)});
    RoughNames o = {0};
    PUSH(m, o, "stand");
    if (k->stands != STANDS_FOUR) return o;
    if (k->foot.is == FOOT_PAW || !strcmp(k->name, "boar")) PUSH(m, o, "sit");
    PUSH(m, o, "lie"); PUSH(m, o, "walk");
    return o;
}
static double wanted(const RoughAsk *a, const RoughSliders *all, const char *name) {
    float usual = 1.f;
    for (size_t i = 0; i < all->n; i++) if (!strcmp(AT(*all, i).name, name)) usual = AT(*all, i).usual;
    return (double)rough_set(a, name, usual);
}
typedef struct { const HerdKind *of; const BeastKind *kind; RBeastRecipe r; HerdHead head; BeastPlan p; BeastHead h; RoughPose b; float floor_; } Herded;
/// How low its lowest foot is.
static float footing(const RoughPose *b) {
    static const char *const FEET[] = {"ball_l", "ball_r", "foretoe_l", "foretoe_r"};
    float low = 1e9f;
    for (int i = 0; i < 4; i++) { size_t k = limber_bone(b, FEET[i]); if (k != NO_BONE) low = leastf(low, AT(b->at, k).c[2]); }
    return low;
}
static bool herded(Mem *m, const RoughAsk *a, Herded *o, const char **why) {
    RoughSliders all = sliders(m, a->kind);
    struct { BeastKind *p; size_t n, cap; } one = {0};
    *o = (Herded){.of = herd_of(a->kind)};
    PUSH(m, one, herd_kind(m, o->of, a, &o->head));
    o->kind = one.p;
    #define S(field_) .field_ = wanted(a, &all, #field_)
    o->r = (RBeastRecipe){.kind = {o->kind->name, strlen(o->kind->name)}, .height = 1., S(bulk), S(muscle), S(age), S(legs), S(neck), S(head), S(muzzle), S(ears), S(tail), S(claws), S(fur), S(horns), S(wings), .tris = 90000, .seed = 1, .solid = true};
    #undef S
    if (!strcmp(a->part, "head")) o->r.tris = 160000;
    o->p = beast_plan_as(m, o->kind, &o->r);
    o->h = beast_head(&o->p);
    o->b = limber_still(m, beast_plan_bones(m, &o->p));
    if (!herd_stand(&o->p, &o->b, a->pose)) { *why = rig_words(m, "a %s with these sliders does not %s: its legs are too short or too long for it", a->kind, a->pose); return false; }
    float stood = footing(&o->b);
    limber_turned(&o->b, &a->turns);
    if (a->free) o->floor_ = footing(&o->b) - stood;
    return true;
}

// ---- where things are
typedef struct { Mem *m; const Herded *k; RoughSpots *out; FleshField flesh; } Naming;
static V3 there(const Herded *k, const char *bone, V3 at) { size_t b = limber_bone(&k->b, bone); return b == NO_BONE ? at : limber_at(&k->b, b, at); }
static void spot(const Naming *n, const char *name, const char *bone, V3 at) { rough_spot_on(n->m, n->out, name, there(n->k, bone, at), &n->k->b, limber_bone(&n->k->b, bone)); }
/// On both sides, each with its own bone.
static void spots(const Naming *n, const char *name, const char *bone, V3 at) {
    char a[2][48];
    for (int i = 0; i < 2; i++) {
        snprintf(a[0], sizeof a[0], "%s_%c", name, i ? 'r' : 'l');
        snprintf(a[1], sizeof a[1], strchr(bone, '*') ? "%.*s%c" : "%.*s", (int)strcspn(bone, "*"), bone, i ? 'r' : 'l');
        rough_spot_on(n->m, n->out, rig_words(n->m, "%s", a[0]), there(n->k, a[1], i ? mirrored(at) : at), &n->k->b, limber_bone(&n->k->b, a[1]));
    }
}
/// From a place out that way until the skin is there; from outside it, back until it is.
static V3 out_to(const Naming *n, V3 at, V3 way) {
    const float STEP = 0.004f;
    bool in = flesh_at(&n->flesh, at) < 0.f;
    V3 p = at;
    for (int i = 0; i < 90; i++) {
        p = add(p, mul(way, in ? STEP : -STEP));
        if ((flesh_at(&n->flesh, p) < 0.f) != in) return p;
    }
    return at;
}
static float between(float a, float b, float t) { return a + (b - a) * t; }
typedef struct { float up, over, under, half; } Slice;
static Slice trunk_slice(const BeastPlan *p, float ahead) {
    size_t i = 0;
    while (i + 2 < p->trunk.n && AT(p->trunk, i + 1).c[0] < ahead) i++;
    const float *a = AT(p->trunk, i).c, *b = AT(p->trunk, i + 1).c;
    float t = withinf((ahead - a[0]) / mostf(b[0] - a[0], 1e-6f), 0.f, 1.f), o[4];
    for (int k = 0; k < 4; k++) o[k] = a[k + 1] + (b[k + 1] - a[k + 1]) * t;
    return (Slice){o[0], o[1], o[2], o[3]};
}
static const char *spine_of(const BeastPlan *p, float ahead) {
    const char *best = "pelvis";
    for (size_t i = 0; i < p->back.n; i++) if (!strncmp(AT(p->back, i).name, "spine", 5) && AT(p->back, i).at.c[0] <= ahead + 0.02f) best = AT(p->back, i).name;
    return best;
}
static void on_trunk(const Naming *n, const char *name, float ahead, float up, float out) {
    const BeastPlan *p = &n->k->p;
    Slice s = trunk_slice(p, ahead);
    V3 at = aside(ahead, s.up + (up > 0.f ? up * s.over : up * s.under), out * s.half);
    at = out_to(n, at, out > 0.f ? v3(1.f, 0.f, 0.f) : v3(0.f, 0.f, up > 0.f ? 1.f : -1.f));
    if (out > 0.f) spots(n, name, spine_of(p, ahead), at); else spot(n, name, spine_of(p, ahead), at);
}
/// Out from a joint of a leg to its skin.
static V3 beside(const Naming *n, V3 j, const Row5s *r, float at) {
    float best = 1e9f, out = 0.f;
    for (size_t i = 0; i < r->n; i++) if (fabsf(AT(*r, i).c[0] - at) < best) best = fabsf(AT(*r, i).c[0] - at), out = AT(*r, i).c[1];
    V3 p = joint(j);
    p.c[0] += out;
    return out_to(n, p, v3(1.f, 0.f, 0.f));
}
static V3 ear_from(const Herded *k) {
    const BeastHead *h = &k->h;
    const HerdHead *e = &k->head;
    // The lower they hang, the lower and farther back they are on.
    float low = (e->hang - 0.5f) * 2.f, t = e->ear.c[0] + 0.03f, u = e->ear.c[1] - 0.045f - 0.075f * low - 0.085f * e->low;
    return beast_head_p(h, beast_side(h, t, u) - 0.012f, t, u);
}
static float ear_long(const Herded *k) { return k->head.long_ * (0.95f + 0.55f * (k->head.hang - 0.5f) * 2.f) * k->h.long_ * k->h.ears; }
static void named(const Naming *n) {
    const Herded *k = n->k;
    const BeastPlan *p = &k->p;
    const BeastHead *h = &k->h;
    const BeastSkull *s = &h->of;
    float eye = s->eye.c[0], front = beast_front(h), corner = beast_corner(h), mid = (eye + s->nose[0]) * 0.5f + 0.03f;
    #define HEAD(name, x, t, u) spot(n, name, "head", beast_head_p(h, x, t, u))
    #define HEADS(name, x, t, u) spots(n, name, "head", beast_head_p(h, x, t, u))
    spots(n, "eye", "head", add(beast_eye(h), mul(beast_eye_axes(h).c[2], beast_ball(h))));
    HEAD("nose", 0.f, s->nose[0] + 0.035f, s->nose[1]);
    if (s->nostril[3] > 0.f) HEADS("nostril", s->nostril[2], s->nostril[0], s->nostril[1]);
    HEAD("muzzle", 0.f, mid, beast_outline(h, mid).top);
    HEADS("muzzle_side", beast_side(h, mid, 0.f), mid, 0.f);
    HEAD("stop", 0.f, eye + 0.06f, beast_outline(h, eye + 0.06f).top);
    HEAD("crown", 0.f, 0.14f, beast_outline(h, 0.14f).top);
    HEADS("cheek", beast_side(h, 0.30f, -0.08f), 0.30f, -0.08f);
    HEADS("lip", beast_side(h, corner, beast_lips_at(h, corner)), corner, beast_lips_at(h, corner));
    spot(n, "chin", "jaw", beast_head_p(h, 0.f, front - 0.09f, beast_outline(h, front - 0.09f).bottom));
    spot(n, "jaw", "jaw", beast_head_p(h, 0.f, 0.36f, beast_outline(h, 0.36f).bottom));
    if (k->head.eared) {
        bool own = k->head.hang < 0.5f;
        V3 root = own ? beast_ear_root(h) : ear_from(k);
        spots(n, "ear", own ? "ear_*" : "head", root);
        spots(n, "ear_tip", own ? "ear_*" : "head", own ? add(root, mul(beast_ear_axes(h).c[0], 0.98f * beast_ear_long(h))) : add(root, v3(0.03f * h->long_, -0.05f * h->long_, -ear_long(k))));
    }
    if (p->horns > 0.f && p->kind->horns.n) {
        const BeastHorn *x = &AT(p->kind->horns, 0);
        float l = x->long_ * h->long_ * p->horns;
        V3 at = beast_head_p(h, x->root.c[2], x->root.c[0], x->root.c[1]), way = unit(beast_head_way(h, x->way.c[0], x->way.c[1], x->way.c[2])), bend = beast_head_way(h, x->bend.c[0], x->bend.c[1], x->bend.c[2]);
        const char *on = beast_of_jaw(h, at) > 0.5f ? "jaw" : "head";
        if (x->root.c[2] > 1e-4f) { spots(n, "horn", on, at); spots(n, "horn_tip", on, add(at, add(mul(way, l), mul(bend, l)))); }
    }
    #undef HEAD
    #undef HEADS
    // ---- the neck, seen from the side
    V3 n0 = beast_back(p, "neck_01"), n1 = beast_back(p, "head"), along = unit(sub(n1, n0)), over = v3(0.f, along.c[2], -along.c[1]);
    if (over.c[2] < 0.f) over = mul(over, -1.f);
    const float *r = AT(p->neck, p->neck.n / 2).c;
    V3 half = beast_back(p, "neck_02");
    if (len(half) < 1e-6f) half = lerp(n0, n1, 0.5f);
    spot(n, "nape", "neck_02", out_to(n, add(half, mul(over, r[1])), over));
    spot(n, "throat", "neck_02", out_to(n, sub(half, mul(over, r[2])), mul(over, -1.f)));
    spots(n, "neck", "neck_02", out_to(n, add(half, v3(r[3], 0.f, 0.f)), v3(1.f, 0.f, 0.f)));
    // ---- the trunk
    float blade = p->fore[0].c[0], hip = p->hind[0].c[0], flank = between(hip, blade, 0.42f);
    if (plan_four(p)) on_trunk(n, "withers", blade, 1.f, 0.f);
    on_trunk(n, "back", (blade + hip) * 0.5f, 1.f, 0.f);
    on_trunk(n, "croup", hip, 1.f, 0.f);
    // Ahead and down from between the shoulders: a head carried low has its neck straight ahead.
    spot(n, "chest", spine_of(p, blade), out_to(n, aside(blade, plan_arms(p) ? p->fore[1].c[1] : trunk_slice(p, blade).up, 0.f), v3(0.f, -0.8f, -0.6f)));
    on_trunk(n, "breast", blade, -1.f, 0.f);
    on_trunk(n, "belly", flank, -1.f, 0.f);
    on_trunk(n, "ribs", between(hip, blade, 0.68f), 0.f, 1.f);
    on_trunk(n, "flank", flank, 0.f, 1.f);
    // ---- the legs
    bool four = plan_four(p), hoof = p->foot.is == FOOT_HOOF || p->foot.is == FOOT_CLOVEN;
    if (plan_arms(p)) {
        spots(n, "shoulder", four ? "foreleg_upper_*" : "upperarm_*", beside(n, p->fore[1], &p->fore_r, 0.f));
        spots(n, "elbow", four ? "foreleg_lower_*" : "lowerarm_*", beside(n, p->fore[2], &p->fore_r, 1.f));
        spots(n, four ? "wrist" : "hand", four ? "forefoot_*" : "hand_*", beside(n, p->fore[3], &p->fore_r, 2.f));
        if (four) spots(n, hoof ? "hoof" : "paw", "foretoe_*", joint(p->fore[5]));
    }
    spots(n, "hip", "thigh_*", beside(n, p->hind[0], &p->hind_r, 0.f));
    spots(n, "knee", "calf_*", beside(n, p->hind[1], &p->hind_r, 1.f));
    spots(n, "hock", "foot_*", beside(n, p->hind[2], &p->hind_r, 2.f));
    spots(n, hoof ? "hindhoof" : "hindpaw", "ball_*", joint(p->hind[4]));
    if (p->has_wing) {
        spots(n, "wing", "wing_01_*", joint(p->wing.root));
        spots(n, "wing_wrist", "wing_02_*", joint(p->wing.wrist));
        spots(n, "wing_tip", "wing_a2_*", joint(p->wing.tips[0]));
    }
    // ---- the tail
    if (p->tail.n > 1) {
        size_t e = p->tail.n - 1;
        char on[24];
        spot(n, "tail", "tail_01", aside(AT(p->tail, 0).c[0], AT(p->tail, 0).c[1] + AT(p->tail, 0).c[2], 0.f));
        snprintf(on, sizeof on, "tail_%02u", (unsigned)(p->brush.n ? e + 1 : e) % 100u);
        spot(n, "tail_tip", on, aside(AT(p->tail, e).c[0], AT(p->tail, e).c[1], 0.f));
    }
}

// ---- what is put on the head in clay
static void placed(const RoughPose *b, const char *bone, RoughSteps *s) {
    size_t k = limber_bone(b, bone);
    if (k == NO_BONE) return;
    knead_move(s, mul(AT(b->bones, k).at, -1.f)); knead_turn(s, AT(b->turn, k)); knead_move(s, AT(b->at, k));
}
static void joined(Mem *m, RoughSteps *to, const RoughSteps *s) { for (size_t i = 0; i < s->n; i++) PUSH(m, *to, AT(*s, i)); }
/// A leaf that falls from its root beside the head, folded where it leaves it.
static void ears_put(Mem *m, const Herded *k, RoughSteps *out) {
    if (!k->head.eared || k->head.hang < 0.5f) return;
    const BeastHead *h = &k->h;
    float l = h->long_, low = (k->head.hang - 0.5f) * 2.f, long_ = ear_long(k), wide = k->head.wide * l * sqrtf(h->ears) * (1.05f + 0.35f * low);
    V3 root = ear_from(k), at[12], in[2];
    // (toward the nose, down, out), of its width, its length, the head's length.
    static const float RIM[12][3] = {{0.80f, 0.00f, -0.010f}, {0.10f, -0.05f, 0.016f}, {-0.70f, 0.00f, -0.006f}, {-1.00f, 0.16f, 0.022f}, {-1.10f, 0.38f, 0.034f}, {-0.96f, 0.64f, 0.026f}, {-0.50f, 0.92f, 0.012f},
        {0.10f, 1.02f, 0.018f}, {0.62f, 0.90f, 0.036f}, {0.88f, 0.64f, 0.040f}, {0.92f, 0.36f, 0.034f}, {0.92f, 0.14f, 0.016f}};
    for (int i = 0; i < 12; i++) at[i] = add(root, v3(RIM[i][2] * l + (1.f - low) * 0.10f * l * RIM[i][1], -RIM[i][0] * wide, -RIM[i][1] * long_));
    in[0] = add(root, v3(0.066f * l, 0.10f * wide, -0.14f * long_)), in[1] = add(root, v3(0.084f * l, -0.10f * wide, -0.50f * long_));
    RoughSteps s = {0};
    knead_flap(m, &s, at, 12, in, 2, v3(1.f, 0.f, 0.f), 0.024f * l, 0.012f * l, true);
    // The gristle at its root, that holds the fold off the skull.
    V3 line[3] = {add(root, v3(-0.03f * l, 0.45f * wide, 0.015f * l)), add(root, v3(0.014f * l, 0.f, 0.004f * l)), add(root, v3(-0.01f * l, -0.55f * wide, -0.02f * l))};
    V3 by[3] = {v3(0.030f * l, 0.030f * l, 0.f), v3(0.036f * l, 0.036f * l, 0.f), v3(0.022f * l, 0.022f * l, 0.f)};
    knead_limb(m, &s, line, by, 3, v3(1.f, 0.f, 0.f), 0.05f * l, true);
    placed(&k->b, "head", &s);
    joined(m, out, &s);
}
/// What a leg folded under it presses together: flesh between thigh and shin, and between the forelegs under the chest.
static void fold_put(Mem *m, const Herded *k, const char *pose, RoughSteps *out) {
    bool sits = !strcmp(pose, "sit");
    if (!sits && strcmp(pose, "lie") != 0) return;
    const RoughPose *b = &k->b;
    float round_ = AT(k->p.hind_r, 0).c[1] * 0.95f;
    // Alike on both sides, as long as nobody turned one of them.
    static const char *const ON[2][3] = {{"thigh_l", "calf_l", "foot_l"}, {"thigh_r", "calf_r", "foot_r"}};
    V3 j[2][3];
    bool alike = true;
    for (int s = 0; s < 2; s++) for (int i = 0; i < 3; i++) j[s][i] = AT(b->at, limber_bone(b, ON[s][i]));
    for (int i = 0; i < 3; i++) alike = alike && len(sub(j[0][i], mirrored(j[1][i]))) < 1e-3f;
    for (int s = 0; s < (alike ? 1 : 2); s++) {
        V3 hip = j[s][0], knee = j[s][1], hock = j[s][2];
        V3 a = add(mul(hip, 0.45f), add(mul(knee, 0.30f), mul(hock, 0.25f))), to = add(mul(hip, 0.12f), add(mul(knee, 0.62f), mul(hock, 0.26f)));
        float deep = 0.5f * len(sub(hip, hock)) + 0.35f * round_;
        // None of it under the floor.
        a.c[2] = mostf(a.c[2], k->floor_ + 0.06f), to.c[2] = mostf(to.c[2], k->floor_ + 0.06f);
        deep = leastf(deep, leastf(a.c[2], to.c[2]) - k->floor_ - 0.01f);
        V3 at[2] = {a, to}, by[2] = {v3(round_, deep, 0.f), v3(round_ * 0.92f, deep * 0.98f, 0.f)}, along = unit(sub(to, a)), side = v3(1.f, 0.f, 0.f);
        knead_limb(m, out, at, by, 2, cross(side, along), 0.05f, alike);
    }
    if (sits) {
        // The keel of the chest, from between the points of the shoulders down to between the elbows.
        V3 top = AT(b->at, limber_bone(b, "foreleg_upper_l")), low = AT(b->at, limber_bone(b, "foreleg_lower_l"));
        const V3 top_r = AT(b->at, limber_bone(b, "foreleg_upper_r")), low_r = AT(b->at, limber_bone(b, "foreleg_lower_r"));
        const bool same = len(sub(top, mirrored(top_r))) < 1e-3f && len(sub(low, mirrored(low_r))) < 1e-3f;
        if (!same) top = lerp(top, top_r, 0.5f), low = lerp(low, low_r, 0.5f);
        const float mid[2] = {same ? 0.f : top.c[0], same ? 0.f : low.c[0]};
        float wide = k->p.fore[1].c[2];
        V3 keel[3] = {v3(mid[0], top.c[1] + 0.035f, top.c[2] + 0.02f), v3(mid[0] + (mid[1] - mid[0]) * 0.55f, lerp(top, low, 0.55f).c[1] - 0.005f, lerp(top, low, 0.55f).c[2] - 0.01f), v3(mid[1], low.c[1] + 0.02f, low.c[2] - 0.01f)};
        V3 thick[3] = {v3(wide * 0.75f, 0.075f, 0.f), v3(wide * 1.0f, 0.088f, 0.f), v3(wide * 1.05f, 0.082f, 0.f)};
        knead_limb(m, out, keel, thick, 3, v3(0.f, -1.f, 0.f), 0.06f, false);
    }
}
/// Lips that hang over the lower jaw, and the loose skin of the throat that goes with them.
static void lips_put(Mem *m, const Herded *k, RoughSteps *out) {
    float much = k->head.lips;
    if (!(much > 0.02f)) return;
    const BeastHead *h = &k->h;
    float l = h->long_, corner = beast_corner(h), front = beast_front(h);
    V3 at[6], by[6];
    for (int i = 0; i < 6; i++) {
        static const float FULL[6] = {0.35f, 0.75f, 1.f, 1.f, 0.85f, 0.50f}, DROP[6] = {0.6f, 1.f, 1.f, 0.85f, 0.6f, 0.25f};
        float t = corner - 0.03f + (front - 0.035f - corner + 0.03f) * (float)i / 5.f, u = beast_lips_at(h, t) + 0.030f - 0.062f * much * DROP[i], x = beast_outline(h, t).half;
        at[i] = beast_head_p(h, x * (0.90f - 0.10f * (i == 5)), t, u);
        by[i] = v3((0.026f + 0.010f * much) * FULL[i] * l, (0.034f + 0.052f * much) * FULL[i] * l, 0.f);
    }
    RoughSteps s = {0};
    // Its long side stands: `up` is the head's own.
    knead_limb(m, &s, at, by, 6, h->up, 0.035f * l, true);
    placed(&k->b, "head", &s);
    joined(m, out, &s);
    V3 a = beast_head_p(h, 0.f, 0.44f, beast_outline(h, 0.44f).bottom + 0.05f), n1 = beast_back(&k->p, "neck_02"), n0 = beast_back(&k->p, "neck_01");
    const float *r = AT(k->p.neck, k->p.neck.n / 2).c;
    V3 along = unit(sub(n1, n0)), under = v3(0.f, -fabsf(along.c[2]), along.c[1] < 0.f ? along.c[1] : -along.c[1]);
    V3 skin[4] = {there(k, "head", a), there(k, "head", beast_head_p(h, 0.f, 0.26f, beast_outline(h, 0.26f).bottom + 0.03f)), there(k, "neck_02", add(n1, mul(under, r[2] * 0.80f))), there(k, "neck_01", add(lerp(n0, n1, 0.35f), mul(under, r[2] * 0.95f)))};
    V3 fat[4] = {v3(0.012f, 0.012f + 0.010f * much, 0.f), v3(0.014f, 0.016f + 0.026f * much, 0.f), v3(0.014f, 0.016f + 0.026f * much, 0.f), v3(0.010f, 0.012f, 0.f)};
    knead_limb(m, out, skin, fat, 4, quat_turn(AT(k->b.turn, limber_bone(&k->b, "neck_02")), under), 0.05f, false);
}

/// A wing's sheet is thinner than the grain of a clay that large, and would come out in holes: as thick as holds, by how each point faces.
static void thickened(Mem *m, HumanGroup *g, float by) {
    V3s way = {0};
    SIZED(m, way, g->at.n);
    FILL(way, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < g->tris.n; t++) {
        const uint32_t *v = AT(g->tris, t).v;
        V3 n = cross(sub(AT(g->at, v[1]), AT(g->at, v[0])), sub(AT(g->at, v[2]), AT(g->at, v[0])));
        for (int i = 0; i < 3; i++) AT(way, v[i]) = add(AT(way, v[i]), n);
    }
    for (size_t i = 0; i < way.n; i++) if (len(AT(way, i)) > 1e-12f) AT(g->at, i) = add(AT(g->at, i), mul(unit(AT(way, i)), by));
}

static bool make(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *steps, RoughSpots *out, RoughPose *pose, const char **why) {
    Herded k;
    if (!herded(m, a, &k, why)) return false;
    bool head = !strcmp(a->part, "head");
    float high = a->height > 0.f ? a->height : k.of->height;
    // The jaw's own bone opens with it.
    if (a->jaw > 0.f) limber_turn(&k.b, limber_bone(&k.b, "jaw"), quat_mul(quat_axis(v3(1.f, 0.f, 0.f), 0.52f * a->jaw), AT(k.b.turn, limber_bone(&k.b, "head"))));
    V3s neck = trunk_neck(m, &k.p);
    V3 n0 = AT(neck, neck.n - 2), n1 = AT(neck, neck.n - 1);
    size_t on = limber_bone(&k.b, "neck_02") == NO_BONE ? limber_bone(&k.b, "neck_01") : limber_bone(&k.b, "neck_02");
    V3 cut = limber_at(&k.b, on, lerp(n0, n1, 0.05f)), way = quat_turn(AT(k.b.turn, on), unit(sub(n1, n0))), off = head ? mul(cut, -1.f) : v3(0.f, 0.f, 0.f);
    if (out) {
        Naming n = {.m = m, .k = &k, .out = out};
        if (!beast_flesh_as(m, &k.p, &k.r, threads, &n.flesh, why)) return false;
        named(&n);
        if (head) {
            // Only what is on it.
            RoughSpots all = *out;
            *out = (RoughSpots){0};
            for (size_t i = 0; i < all.n; i++) if (dot(sub(AT(all, i).at, cut), way) > 0.f) PUSH(m, *out, AT(all, i));
        }
        rough_moved(out, STILL, off, high);
    }
    if (pose) *pose = limber_laid(m, &k.b, STILL, off, high);
    if (!steps) return true;
    if (a->jaw > 0.f) { static const char OPEN[] = "jaw_open"; PUSH(m, k.r.shapes, ((Text){OPEN, sizeof OPEN - 1})); }
    Human body = {0};
    if (!beast_make_as(m, k.kind, &k.r, threads, &body, why)) return false;
    // Its bones and those of the stance are the same ones in the same order.
    RoughPose still = limber_still(m, k.b.bones);
    for (size_t b = 0; b < still.bones.n; b++) AT(still.turn, b) = AT(k.b.turn, b), AT(still.at, b) = AT(k.b.at, b);
    // What goes with the jaw is moved by its shape, so its bone is to stand as the head does.
    size_t jaw = limber_bone(&still, "jaw"), skull = limber_bone(&still, "head");
    if (jaw != NO_BONE && skull != NO_BONE) AT(still.turn, jaw) = AT(still.turn, skull), AT(still.at, jaw) = limber_at(&still, skull, AT(still.bones, jaw).at);
    for (size_t g = 0; g < body.parts.n; g++) {
        HumanGroup *x = &AT(body.parts, g);
        if (a->jaw > 0.f) for (size_t j = 0; j < x->moves.n; j++) for (size_t i = 0; i < x->at.n; i++) AT(x->at, i) = add(AT(x->at, i), mul(AT(AT(x->moves, j).by, i), a->jaw));
        limber_skin(&still, x, threads);
        if (strcmp(a->pose, "stand") != 0) for (size_t i = 0; i < x->at.n; i++) AT(x->at, i).c[2] = mostf(AT(x->at, i).c[2], k.floor_);
        if (x->tris.n && !strcmp(AT(x->mats, 0), "Membrane")) thickened(m, x, 0.0045f);
        knead_group(m, steps, x, a->jaw > 0.f, NULL);
    }
    fold_put(m, &k, a->pose, steps);
    lips_put(m, &k, steps);
    ears_put(m, &k, steps);
    if (head) knead_keep(m, steps, cut, way, 4.f);
    knead_move(steps, off);
    knead_size(steps, high);
    return true;
}
static RoughNames bones(Mem *m, const char *kind) {
    RoughAsk a = {.kind = kind, .part = "", .pose = "stand", .like = ""};
    Herded k;
    const char *why = NULL;
    RoughNames o = {0};
    if (herded(m, &a, &k, &why)) for (size_t i = 1; i < k.b.bones.n; i++) if (strcmp(AT(k.b.bones, i).name, "jaw") != 0) PUSH(m, o, AT(k.b.bones, i).name);
    return o;
}
const RoughWay rough_BEAST = {.sliders = sliders, .poses = poses, .parts = PARTS, .bones = bones, .make = make};
