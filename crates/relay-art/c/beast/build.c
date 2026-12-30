// src/rig/beast/build.rs in C: what a beast is told to be: its kind, and how far each part of it is from that kind's usual. kinds.c has the
// kinds; here the sliders change one, and its bones follow.
#include "beast/work.h"

const BodySlider beast_BODY[BEAST_BODY] = {{"bulk", 0., 1.}, {"muscle", 0., 1.}, {"age", 0., 1.}, {"legs", 0.6, 1.5}, {"neck", 0.6, 1.6}, {"head", 0.6, 1.6}, {"muzzle", 0.6, 1.5}, {"ears", 0.4, 2.},
    {"tail", 0.3, 2.}, {"claws", 0., 2.5}, {"fur", 0., 2.}, {"horns", 0., 2.5}, {"wings", 0., 2.}};

#define KIND(i) &beast_KINDS[i]
const BeastKind *const beast_EVERY[BEAST_ALL] = {KIND(0), KIND(1), KIND(2), KIND(3), KIND(4), KIND(5), KIND(6), KIND(7), KIND(8), KIND(9), KIND(10), KIND(11),
    &beast_COW, &beast_OX, &beast_SHEEP, &beast_RAM, &beast_GOAT, &beast_PIG,
    &beast_RABBIT, &beast_FOX, &beast_ELEPHANT, &beast_CAMEL, &beast_BACTRIAN, &beast_CROCODILE, &beast_TURTLE, &beast_FROG, &beast_APE};
const BeastKind *beast_kind(Text name) {
    for (size_t i = 0; i < BEAST_ALL; i++) {
        size_t n = strlen(beast_EVERY[i]->name);
        if (n == name.n && !memcmp(name.p, beast_EVERY[i]->name, n)) return beast_EVERY[i];
    }
    return NULL;
}
bool beast_has_mane(const RBeastRecipe *r) {
    const BeastKind *k = beast_kind(r->kind);
    return k && r->fur > 0. && (k->mane > 0.f || k->brush > 0.f || k->skull.beard > 0.f);
}
bool beast_furred(const RBeastRecipe *r) {
    const BeastKind *k = beast_kind(r->kind);
    return r->fur > 0. && !r->solid && k && beast_haired(k);
}
bool beast_winged(const RBeastRecipe *r) {
    const BeastKind *k = beast_kind(r->kind);
    return r->wings > 0. && k && k->has_wing;
}
bool beast_of(const char *kind, RBeastRecipe *out) {
    const BeastKind *k = beast_kind((Text){kind, strlen(kind)});
    if (!k) return false;
    *out = (RBeastRecipe){.kind = {k->name, strlen(k->name)}, .height = k->height, .bulk = 0.5, .muscle = 0.5, .age = 0.4, .legs = 1., .neck = 1., .head = 1., .muzzle = 1., .ears = 1., .tail = 1.,
        .claws = 1., .fur = 1., .horns = 1., .wings = 1., .tris = 36000, .seed = 1};
    return true;
}

// ---- the kind with the sliders on it
/// Where a place on one kind's side is on another's: carried by the joints it is near.
static V2 back_at(const BeastKind *k, const char *name) {
    for (size_t i = 0; i < k->back.n; i++) if (!strcmp(AT(k->back, i).name, name)) return (V2){{AT(k->back, i).at.c[0], AT(k->back, i).at.c[1]}};
    return (V2){{0.f, 0.f}};
}
enum { SIDE = 13 };
static void side_of(const BeastKind *k, V2 out[SIDE]) {
    static const char *const SPINE[6] = {"pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head"};
    for (int i = 0; i < 4; i++) out[i] = (V2){{k->fore[i].c[0], k->fore[i].c[1]}};
    for (int i = 0; i < 3; i++) out[4 + i] = (V2){{k->hind[i].c[0], k->hind[i].c[1]}};
    for (int i = 0; i < 6; i++) out[7 + i] = back_at(k, SPINE[i]);
}
static Row2 laid(const BeastKind *from, const BeastKind *to, Row2 p) {
    V2 a[SIDE], b[SIDE];
    side_of(from, a), side_of(to, b);
    float sum[2] = {0.f, 0.f}, all = 0.f;
    for (int k = 0; k < SIDE; k++) {
        float w = 1.f / powf(sq(p.c[0] - a[k].c[0]) + sq(p.c[1] - a[k].c[1]) + 1e-4f, 1.5f);
        for (int i = 0; i < 2; i++) sum[i] += w * (b[k].c[i] - a[k].c[i]);
        all += w;
    }
    return (Row2){{p.c[0] + sum[0] / all, p.c[1] + sum[1] / all}};
}
/// The legs from the elbow down get longer or shorter, all above goes up or down with them, and the whole is as high as it was.
typedef struct { float elbow, legs, size; } Legs;
static float upped(const Legs *l, float z) { return z < l->elbow ? z * l->legs : z + l->elbow * (l->legs - 1.f); }
static V2 two(const Legs *l, float f, float z) { return (V2){{f * l->size, upped(l, z) * l->size}}; }
static V3 three(const Legs *l, V3 p) { return v3(p.c[0] * l->size, upped(l, p.c[1]) * l->size, p.c[2] * l->size); }
static void put_straps(Mem *m, const Legs *l, const BeastKind *k, const BeastKind *of, PlanStraps *out) {
    for (size_t i = 0; i < of->straps.n; i++) {
        const BeastStrap *s = &AT(of->straps, i);
        PlanStrap o = {.wide = s->wide * l->size, .high = s->high * l->size};
        for (size_t j = 0; j < s->line.n; j++) {
            Row2 q = of == k ? AT(s->line, j) : laid(of, k, AT(s->line, j));
            PUSH(m, o.line, two(l, q.c[0], q.c[1]));
        }
        PUSH(m, *out, o);
    }
}
static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static Row5s limbs(Mem *m, Table5 of, float size, float round, float fat) {
    Row5s out = {0};
    for (size_t i = 0; i < of.n; i++) {
        const Row5 *t = &AT(of, i);
        // Flesh is on the upper leg: what is below the wrist and the hock is bone.
        float flesh = withinf((2.1f - t->c[0]) / 1.6f, 0.f, 1.f), k = size * (1.f + (round - 1.f) * 1.6f * flesh + 0.05f * fat);
        PUSH(m, out, (Row5){{t->c[0], t->c[1] * k, t->c[2] * k, t->c[3] * k, t->c[4] * k}});
    }
    return out;
}
BeastPlan beast_plan_as(Mem *m, const BeastKind *k, const RBeastRecipe *r) {
    float age = (float)r->age, old = withinf((age - 0.6f) / 0.4f, 0.f, 1.f), young = withinf((0.35f - age) / 0.35f, 0.f, 1.f);
    float fat = ((float)r->bulk - 0.5f) * 2.f, strong = (float)r->muscle, fur = (float)r->fur;
    Legs l = {.elbow = k->stands == STANDS_FOUR ? k->fore[2].c[1] : k->hind[1].c[1], .legs = (float)r->legs * (1.f + 0.10f * young)};
    // Then the whole is as high at the withers as it was asked to be.
    l.size = 1.f / (1.f + l.elbow * (l.legs - 1.f));
    float size = l.size;
    BeastPlan p = {.kind = k, .foot = k->foot, .strands = r->strands};
    V2 base = {{0.f, 0.f}};
    bool found = false;
    for (size_t i = 0; i < k->back.n; i++) {
        const BackAt *b = &AT(k->back, i);
        V2 at = two(&l, b->at.c[0], b->at.c[1]);
        PUSH(m, p.back, (BackAt){b->name, {{at.c[0], at.c[1]}}});
        if (!found && !strcmp(b->name, "neck_01")) base = at, found = true;
    }
    // A large head hangs clear of the chest only on a neck that is long enough.
    float neck = mostf((float)r->neck * (1.f - 0.12f * young), 0.5f * (float)r->head * (1.f + 0.14f * young));
    for (size_t i = 0; i < p.back.n; i++) {
        BackAt *b = &AT(p.back, i);
        if (!begins(b->name, "neck") && strcmp(b->name, "head") != 0) continue;
        for (int c = 0; c < 2; c++) b->at.c[c] = base.c[c] + (b->at.c[c] - base.c[c]) * neck;
    }
    V3 first = k->tail.n ? AT(k->tail, 0) : v3(0.f, 0.f, 0.f);
    float tail = (float)r->tail;
    for (size_t i = 0; i < k->tail.n; i++) {
        V3 t = AT(k->tail, i);
        V2 q = two(&l, first.c[0] + (t.c[0] - first.c[0]) * tail, first.c[1] + (t.c[1] - first.c[1]) * tail);
        PUSH(m, p.tail, v3(q.c[0], q.c[1], t.c[2] * size));
    }
    // A tail of hair falls from the dock's end to a little over the hocks, or to where it is asked to.
    float hair = leastf(fur, 1.6f) * size;
    if (p.tail.n && k->brush > 0.f && r->fur > 0.05) {
        V3 t = AT(p.tail, p.tail.n - 1);
        for (int i = 1; i <= 3; i++) PUSH(m, p.brush, aside(t.c[0] - 0.012f * (float)i, t.c[1] - leastf(k->brush * tail * hair, t.c[1] - 0.06f) * (float)i / 3.f, 0.f));
    }
    float lean = mostf(-fat, 0.f), heavy = mostf(fat, 0.f);
    for (size_t i = 0; i < k->trunk.n; i++) {
        const float *t = AT(k->trunk, i).c;
        V2 q = two(&l, t[0], t[1]);
        // A full belly hangs behind the ribs; a lean one is tucked up there.
        float belly = mostf(1.f - sq((t[0] + 0.10f) / 0.34f), 0.f);
        PUSH(m, p.trunk, (Row6){{q.c[0], q.c[1], t[2] * size * (1.f + 0.05f * fat), t[3] * size * (1.f + 0.08f * fat + belly * (0.22f * heavy - 0.13f * lean)),
            t[4] * size * (1.f + 0.17f * fat + 0.06f * belly * heavy), t[5]}});
    }
    float round = 1.f + 0.10f * fat + 0.06f * (strong - 0.5f);
    for (int i = 0; i < 6; i++) p.fore[i] = three(&l, k->fore[i]);
    for (int i = 0; i < 5; i++) p.hind[i] = three(&l, k->hind[i]);
    for (size_t i = 0; i < k->neck.n; i++) {
        const float *n = AT(k->neck, i).c;
        PUSH(m, p.neck, (Row4){{n[0], n[1] * size * round, n[2] * size * round, n[3] * size * (1.f + 0.16f * fat)}});
    }
    p.fore_r = limbs(m, k->fore_r, size, round, fat);
    p.hind_r = limbs(m, k->hind_r, size, round, fat);
    put_straps(m, &l, k, k, &p.straps);
    if (k->flesh) put_straps(m, &l, k, k->flesh, &p.straps);
    for (size_t i = 0; i < k->coat.n; i++) {
        const float *c = AT(k->coat, i).c;
        V2 q = two(&l, c[0], c[1]);
        PUSH(m, p.coat, (PlanCoat){aside(q.c[0], q.c[1], c[2] * size), c[3] * size, c[4] * size * fur});
    }
    for (size_t i = 0; i < k->lumps.n; i++) {
        BeastLump x = AT(k->lumps, i);
        float full = size * (1.f + x.lean * fat);
        x.at = three(&l, x.at), x.r = mul(x.r, full), x.melt *= size, x.raise *= full;
        PUSH(m, p.lumps, x);
    }
    p.has_wing = k->has_wing && r->wings > 0.;
    if (p.has_wing) {
        const BeastWing *w = &k->wing;
        BeastWing g = {.root = three(&l, w->root), .elbow = three(&l, w->elbow), .wrist = three(&l, w->wrist), .flank = three(&l, w->flank)};
        for (int i = 0; i < 4; i++) g.tips[i] = three(&l, w->tips[i]), g.thick[i] = w->thick[i] * size;
        p.wing = wing_times(&g, (float)r->wings);
    }
    p.mane = k->mane * hair, p.bushy = k->bushy * sqrtf(hair);
    p.horns = (float)r->horns, p.skull = k->skull;
    // A house cat's eyes are a third larger beside its head than a great cat's, round and open, and further ahead.
    if (!strcmp(k->name, "cat") && r->height < 0.5) p.skull.ball *= 1.34f, p.skull.lids = v3(0.93f, 0.76f, 0.66f), p.skull.looks.c[2] = 12.f, p.skull.eye.c[0] += 0.025f, p.skull.eye.c[2] = 0.62f;
    p.long_ = k->skull.long_ * size * (float)r->head * (1.f + 0.14f * young);
    p.muscle = (0.3f + 1.4f * strong) * (1.f - 0.45f * heavy) * (1.f - 0.6f * young) * (1.f - 0.25f * old);
    p.fat = fat, p.old = old, p.young = young;
    p.claws = (float)r->claws, p.fur = fur;
    p.ears = (float)r->ears * (1.f + 0.15f * young), p.muzzle = (float)r->muzzle * (1.f - 0.18f * young);
    return p;
}
bool beast_plan(Mem *m, const RBeastRecipe *r, BeastPlan *out, const char **why) {
    const BeastKind *k = beast_kind(r->kind);
    if (!k) { *why = rig_words(m, "there is no beast %s", rig_quoted(m, rig_words(m, "%.*s", (int)leastf((float)r->kind.n, 200.f), r->kind.p ? r->kind.p : ""))); return false; }
    *out = beast_plan_as(m, k, r);
    return true;
}

// ---- its bones
V3 beast_back(const BeastPlan *p, const char *bone) {
    for (size_t i = 0; i < p->back.n; i++) if (!strcmp(AT(p->back, i).name, bone)) return aside(AT(p->back, i).at.c[0], AT(p->back, i).at.c[1], 0.f);
    return v3(0.f, 0.f, 0.f);
}
static const char *sided(Mem *m, const char *name, const char *side) {
    const char *star = strchr(name, '*');
    return star ? rig_words(m, "%.*s%s%s", (int)(star - name), name, side, star + 1) : name;
}
static void pair(Mem *m, SkelBones *out, const char *name, const char *up, V3 p) {
    PUSH(m, *out, (SkelBone){sided(m, name, "l"), sided(m, up, "l"), v3(p.c[0] * 1.f, p.c[1], p.c[2])});
    PUSH(m, *out, (SkelBone){sided(m, name, "r"), sided(m, up, "r"), v3(p.c[0] * -1.f, p.c[1], p.c[2])});
}
SkelBones beast_plan_bones(Mem *m, const BeastPlan *p) {
    /// The bones of an arm of one on two legs, and of a foreleg, each on the one before it.
    static const char *const ARMS[5] = {"clavicle_*", "upperarm_*", "lowerarm_*", "hand_*", "middle_01_*"}, *const FORE[5] = {"scapula_*", "foreleg_upper_*", "foreleg_lower_*", "forefoot_*", "foretoe_*"};
    static const char *const HIND[4] = {"thigh_*", "calf_*", "foot_*", "ball_*"};
    SkelBones out = {0};
    PUSH(m, out, (SkelBone){"root", NULL, v3(0.f, 0.f, 0.f)});
    const char *last = "root", *spine = "pelvis";
    for (size_t i = 0; i < p->back.n; i++) {
        const BackAt *b = &AT(p->back, i);
        PUSH(m, out, (SkelBone){b->name, last, aside(b->at.c[0], b->at.c[1], 0.f)});
        last = b->name;
        if (begins(b->name, "spine")) spine = b->name;
    }
    BeastHead head = beast_head(p);
    PUSH(m, out, (SkelBone){"jaw", "head", beast_hinge(&head)});
    if (p->skull.ear_size[0] > 0.f) pair(m, &out, "ear_*", "head", beast_ear_root(&head));
    extra_snout_bones(m, &head, &out);
    // On two legs it has arms, by the names a person's go by, or wings alone.
    const char *const *before = p->kind->stands == STANDS_ARMS ? ARMS : FORE;
    if (plan_arms(p)) for (int i = 0; i < 5; i++) pair(m, &out, before[i], i ? before[i - 1] : spine, joint(p->fore[i]));
    for (int i = 0; i < 4; i++) pair(m, &out, HIND[i], i ? HIND[i - 1] : "pelvis", joint(p->hind[i]));
    if (p->has_wing) {
        WingBone w[WING_BONES];
        wing_bones(&p->wing, w);
        for (int i = 0; i < WING_BONES; i++) pair(m, &out, w[i].name, w[i].up[0] ? w[i].up : spine, w[i].at);
    }
    const char *up = "pelvis";
    for (size_t i = 0; i < p->tail.n; i++) {
        // The last is only where it ends, unless hair goes on from there.
        if (i + 1 == p->tail.n && i > 0 && !p->brush.n) break;
        const char *n = rig_words(m, "tail_%02zu", i + 1);
        V3 t = AT(p->tail, i);
        PUSH(m, out, (SkelBone){n, up, aside(t.c[0], t.c[1], 0.f)});
        up = n;
    }
    for (size_t i = 0; i + 1 < p->brush.n; i++) {
        const char *n = rig_words(m, "tail_%02zu", p->tail.n + i + 1);
        PUSH(m, out, (SkelBone){n, up, AT(p->brush, i)});
        up = n;
    }
    return out;
}
bool beast_bones(Mem *m, const RBeastRecipe *r, SkelBones *out, const char **why) {
    BeastPlan p;
    if (!beast_plan(m, r, &p, why)) return false;
    *out = beast_plan_bones(m, &p);
    for (size_t i = 0; i < out->n; i++) AT(*out, i).at = mul(AT(*out, i).at, (float)r->height);
    return true;
}

// ---- its coat
static float standing(float d, float r) { return ease(1.f - d / r); }
static float from(V3 a, V3 b) { return sqrtf(sq(fabsf(a.c[0]) - b.c[0]) + sq(a.c[1] - b.c[1]) + sq(a.c[2] - b.c[2])); }
static float longest(const BeastPlan *p) {
    float most = 0.f;
    for (size_t i = 0; i < p->skull.coat.n; i++) most = mostf(most, p->skull.coat.p[i].c[4]);
    return most;
}
float beast_coat_at(const BeastPlan *p, V3 at, V3 q) {
    // Before the ears the face is short haired, whatever the neck beside it has.
    float face = p->skull.ear_size[0] > 0.f ? standing(mostf(q.c[1] - 0.02f, 0.f), 0.42f) : 1.f;
    // The fleece goes on over the breast, however far the head hangs down before it.
    if (p->kind->cover == HIDE_WOOL) face = mostf(face, ease((-0.42f - q.c[2]) / 0.16f));
    // As the Rust's sum of none, which is -0.
    float sum = -0.f, over = -0.f;
    for (size_t i = 0; i < p->coat.n; i++) { const PlanCoat *c = &p->coat.p[i]; sum += cube(c->thick * standing(from(at, c->at), c->r)); }
    float body = cbrtf(sum) * face;
    for (size_t i = 0; i < p->skull.coat.n; i++) { const float *c = p->skull.coat.p[i].c; over += cube(c[4] * p->long_ * p->fur * standing(from(q, v3(c[2], c[0], c[1])), c[3])); }
    float head = cbrtf(over);
    // Behind a ruff the neck's own coat is shorter, so that the ruff ends in an edge of its own and does not run on into a cape.
    float most = longest(p), ruff = p->skull.fang > 0.05f ? standing(0.17f - most, 0.12f) * standing(most - 0.17f, 0.05f) : 0.f;
    ruff = ruff * 0.45f * standing(fabsf(q.c[1] + 0.21f), 0.16f) * standing(0.30f - fabsf(q.c[0]), 0.20f);
    return cbrt3(body, head) * (1.f - 0.52f * beast_parted(p, at)) * (1.f - ruff);
}
float beast_parted(const BeastPlan *p, V3 at) {
    if (!plan_four(p) || !p->coat.n || fabsf(at.c[0]) < 0.02f) return 0.f;
    V3 elbow = p->fore[2], blade = p->fore[0], stifle = p->hind[1], hip = p->hind[0];
    float folds[2][4][2] = {
        {{elbow.c[0] - 0.050f, elbow.c[1] - 0.01f}, {elbow.c[0] - 0.060f, elbow.c[1] + 0.10f}, {blade.c[0] - 0.105f, blade.c[1] - 0.20f}, {blade.c[0] - 0.110f, blade.c[1] - 0.09f}},
        {{stifle.c[0] + 0.060f, stifle.c[1] - 0.01f}, {stifle.c[0] + 0.080f, stifle.c[1] + 0.09f}, {hip.c[0] + 0.155f, hip.c[1] - 0.04f}, {hip.c[0] + 0.120f, hip.c[1] + 0.05f}}};
    float q[2] = {-at.c[1], at.c[2]}, most = 0.f, thick = 0.f;
    for (int k = 0; k < 2; k++) {
        float near = FLT_MAX, far = 0.f;
        for (int i = 0; i < 3; i++) {
            const float *a = folds[k][i], *b = folds[k][i + 1];
            float d[2] = {b[0] - a[0], b[1] - a[1]}, e[2] = {q[0] - a[0], q[1] - a[1]};
            float t = withinf((e[0] * d[0] + e[1] * d[1]) / mostf(d[0] * d[0] + d[1] * d[1], 1e-9f), 0.f, 1.f);
            float o = hypotf(e[0] - d[0] * t, e[1] - d[1] * t);
            if (o < near) near = o, far = ((float)i + t) / 3.f;
        }
        // It closes toward the back.
        most = mostf(most, ease(1.f - near / 0.040f) * ease((1.05f - far) / 0.5f));
    }
    for (size_t i = 0; i < p->coat.n; i++) thick = mostf(thick, p->coat.p[i].thick);
    return most * ease((fabsf(at.c[0]) - 0.02f) / 0.05f) * ease((thick - 0.012f) / 0.020f);
}
float beast_ruff(const BeastPlan *p, V3 q) {
    if (p->skull.ear_size[0] <= 0.f || p->skull.fang < 0.05f) return 0.f;
    return ease((longest(p) - 0.03f) / 0.05f) * ease((q.c[1] + 0.22f) / 0.16f) * ease((0.46f - q.c[1]) / 0.20f) * ease((fabsf(q.c[0]) - 0.10f) / 0.10f) * ease((0.16f - q.c[2]) / 0.16f);
}
float beast_stuffed(const BeastPlan *p, V3 at, V3 q) {
    float all = beast_coat_at(p, at, q), x = withinf((all - 0.008f) / 0.022f, 0.f, 1.f);
    if (p->kind->cover == HIDE_WOOL) return all * extra_wool(at);
    return p->strands ? all * (1.f - 0.62f * x * x * (3.f - 2.f * x)) : all;
}
V3 plan_along(const V3 *joints, size_t n, float t) {
    size_t i = place((double)mostf(t, 0.f));
    if (i > n - 2) i = n - 2;
    float x = t - (float)i;
    V3 p;
    for (int k = 0; k < 3; k++) p.c[k] = joints[i].c[k] + (joints[i + 1].c[k] - joints[i].c[k]) * x;
    return joint(p);
}
