// src/rig/beast/mod.rs in C: a beast made whole. kinds.c has the kinds, build.c their sliders, trunk.c and head.c the flesh, mouth.c what is cut
// open, holds.c what each place hangs on, tufts.c its long hair.
#include "beast/work.h"

/// The share of the triangles that a long coat's locks have, and how much of them a mane and the hair of a tail may have.
#define FUR 0.45f
#define MANES 0.30f

/// Where its skin is cut into parts that are meshed more finely. Under `low` nothing is of the head; `fore` is 0 on two legs; hangs: a tail
/// that goes past the cut behind its legs is the trunk's, all of it.
/// ears: the flesh, for one whose ears hang back past the cut and are of the head all the same, else NULL. humped: its back may rise over that cut.
typedef struct { V3 neck, ahead; float low, fore, hind; bool hangs, humped; const FleshField *ears; } Cuts;
static float low_of(V3 j, V3 k) { return k.c[1] + (j.c[1] - k.c[1]) * 0.35f; }
/// The neck is cut that share of the way along its last bone, and what hangs before it lower than that share of its height is the breast's.
static Cuts cuts_new(Mem *m, const BeastPlan *p, float share_, float under) {
    V3s neck = trunk_neck(m, p);
    V3 a = AT(neck, neck.n - 2), b = AT(neck, neck.n - 1), at = lerp(a, b, share_);
    return (Cuts){.neck = at, .low = at.c[2] * under, .ahead = unit(sub(b, a)), .fore = plan_four(p) ? low_of(p->fore[3], p->fore[4]) : 0.f,
        .hind = plan_flat(p) ? p->hind[2].c[1] + 0.05f : low_of(p->hind[2], p->hind[3])};
}
/// How far a place is toward the head from the cut across the neck.
static float at_neck(const Cuts *c, V3 p) {
    if (p.c[2] < c->low) return -1.f;
    // A head carried bent hangs its chin back under the cut: what is well before the neck is of the head all the same.
    float on = mostf(dot(sub(p, c->neck), c->ahead), c->neck.c[1] - 0.17f - p.c[1]);
    // A hump behind it may stand higher than the cut.
    if (c->humped) on = leastf(on, c->neck.c[1] + 0.21f - p.c[1]);
    if (!c->ears) return on;
    float ear = flesh_from_part(c->ears, left_of(p), PART_BIT(PART_EAR));
    return ear < 0.03f ? mostf(on, flesh_from_part(c->ears, left_of(p), PART_BIT(PART_TRUNK) | PART_BIT(PART_HEAD) | PART_BIT(PART_ARM)) - ear - 0.012f) : on;
}
/// How far under the cut across a leg, before or behind.
static float at_foot(const Cuts *c, const FleshField *f, V3 p, bool fore) {
    if (c->hangs && !fore && p.c[2] < c->hind + 0.05f && flesh_from_part(f, p, PART_BIT(PART_TAIL)) < flesh_from_part(f, p, PART_BIT(PART_LEG))) return -1.f;
    if (c->fore <= 0.f) return fore ? -1.f : c->hind - p.c[2];
    return (p.c[1] < 0.f) == fore ? mostf(fore ? c->fore : c->hind, 0.f) - p.c[2] : -1.f;
}

/// A cut to be asked about: which, and what is taken off.
typedef struct { const Cuts *c; const FleshField *f; float off; } Cut;
static float cut_middle(const void *of, V3 p) { (void)of; return p.c[0]; }
static float cut_body(const void *of, V3 p) { const Cut *k = of; return -at_neck(k->c, p) - k->off; }
static float cut_head(const void *of, V3 p) { const Cut *k = of; return at_neck(k->c, p) - k->off; }
static float cut_neck(const void *of, V3 p) { const Cut *k = of; return at_neck(k->c, p); }
static float cut_legs(const void *of, V3 p) { const Cut *k = of; return -mostf(at_foot(k->c, k->f, p, true), at_foot(k->c, k->f, p, false)) - k->off; }
static float cut_fore(const void *of, V3 p) { const Cut *k = of; return at_foot(k->c, k->f, p, true) - k->off; }
static float cut_hind(const void *of, V3 p) { const Cut *k = of; return at_foot(k->c, k->f, p, false) - k->off; }

static RindRoom room_of(V3 lo, V3 hi, float cell) {
    return (RindRoom){.at = v3(-2.f * cell, lo.c[1], lo.c[2]), .axes = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}, .size = v3(hi.c[0] + 2.f * cell, hi.c[1] - lo.c[1], hi.c[2] - lo.c[2]), .cell = cell};
}
#define FOOT_CELL 0.0026f
static Rind foot_of(Mem *m, const FleshField *f, const Cuts *c, V3 j, V3 tip, float top, float back, float reach, bool fore, unsigned threads) {
    float nc = FOOT_CELL, long_ = mostf(tip.c[0] - j.c[0], 0.05f);
    V3 at = aside(j.c[0], 0.f, j.c[2]);
    RindRoom r = room_of(v3(0.f, at.c[1] - mostf(long_ * 1.9f, reach), -0.01f), v3(at.c[0] + mostf(0.13f, reach), at.c[1] + back + mostf(long_ * 1.3f, 0.75f * reach), top + 4.f * nc), nc);
    Mem step;
    mem_open(&step);
    Rind s = rind_of(&step, f, &r, threads);
    Cut k = {c, f, nc * 0.6f};
    rind_keep(&step, &s, (PlaceNumber){cut_middle, NULL}, nc * 0.3f, threads);
    rind_keep(&step, &s, (PlaceNumber){fore ? cut_fore : cut_hind, &k}, nc * 0.25f, threads);
    rind_largest(&step, &s, joint(j));
    MEM_KEEP(m, &step, MEM_ROOT(s));
    return s;
}
/// The head's, and as much more round the neck as a thick one needs.
static Rind crown_of(Mem *m, const FleshField *f, const Cuts *c, const BeastHead *h, Box3 round_, float hc, float more, unsigned threads) {
    RindRoom r = room_of(v3(0.f, round_.lo.c[1] - 2.f * hc, leastf(c->neck.c[2] - 0.30f - more, round_.lo.c[2])),
        v3(mostf(round_.hi.c[0], 0.f) + 3.f * hc + more, c->neck.c[1] + 0.30f + more, round_.hi.c[2] + 3.f * hc + more), hc);
    Mem step;
    mem_open(&step);
    Rind s = rind_of(&step, f, &r, threads);
    Cut k = {c, f, hc * 0.6f};
    rind_keep(&step, &s, (PlaceNumber){cut_middle, NULL}, hc * 0.3f, threads);
    rind_keep(&step, &s, (PlaceNumber){cut_head, &k}, hc * 0.25f, threads);
    rind_largest(&step, &s, beast_head_p(h, 0.f, 1.f, 0.f));
    MEM_KEEP(m, &step, MEM_ROOT(s));
    return s;
}
/// Each part of the left half in its own grid, sewn together. Without a share its neck is not cut: head and body in one grid, fine enough for the
/// head and slower for it. `low`: how high its feet are cut off beside the usual. NULL, or why not.
static const char *joined(Mem *m, const FleshField *f, const BeastPlan *p, const BeastHead *h, bool parted, float share_, float low, float size, unsigned threads, Cuts *out, Rind *skin) {
    float hc = 0.0062f * h->long_, cell = parted ? 0.0058f : withinf(hc * 1.25f, 0.0032f, 0.0045f), tail = FLT_MAX;
    Cuts c = cuts_new(m, p, parted ? share_ : 0.35f, 0.5f);
    c.fore *= low, c.hind *= low;
    Box3 all = flesh_bounds(f), round_ = flesh_round(f, PART_BIT(PART_HEAD) | PART_BIT(PART_EAR));
    const char *large = rind_roomy(m, all, cell);
    if (large || (parted && (large = rind_roomy(m, round_, hc)))) return large;
    if (h->of.ear_thin > 0.f) c.ears = f;
    c.humped = p->kind->gait != NULL;
    // A large head on short legs hangs lower than most.
    c.low = leastf(c.low, round_.lo.c[2] - 0.03f);
    c.hangs = flesh_round(f, PART_BIT(PART_TAIL)).lo.c[2] < c.hind;
    for (size_t i = 0; i < p->tail.n; i++) tail = leastf(tail, AT(p->tail, i).c[1] - 1.5f * AT(p->tail, i).c[2]);
    RindRoom r = room_of(v3(0.f, all.lo.c[1], leastf(c.fore > 0.f ? leastf(c.fore, c.hind) : c.hind, tail) - 4.f * cell), all.hi, cell);
    Mem step;
    mem_open(&step);
    Rind s = rind_of(&step, f, &r, threads);
    Cut whole_ = {&c, f, 0.f}, body = {&c, f, cell * 0.6f}, legs = {&c, f, cell * 0.5f};
    rind_keep(&step, &s, (PlaceNumber){cut_middle, NULL}, cell * 0.3f, threads);
    if (parted) rind_keep(&step, &s, (PlaceNumber){cut_body, &body}, cell * 0.25f, threads);
    rind_keep(&step, &s, (PlaceNumber){cut_legs, &legs}, cell * 0.25f, threads);
    rind_largest(&step, &s, beast_back(p, "spine_02"));
    MEM_KEEP(m, &step, MEM_ROOT(s));
    if (parted) {
        PlaceNumber cut = {cut_neck, &whole_};
        Rind top = crown_of(m, f, &c, h, round_, hc, 0.f, threads);
        if (rind_sew(m, &s, &top, cut, cell * 1.5f)) {
            top = crown_of(m, f, &c, h, round_, hc, 0.30f, threads);
            const char *why = rind_sew(m, &s, &top, cut, cell * 1.5f);
            if (why) return rig_words(m, "neck: %s", why);
        }
    }
    // A foot set out to the side, or a broad one, reaches further out than its joint.
    float reach = p->foot.is == FOOT_WEB ? 1.25f * len(sub(joint(p->hind[4]), joint(p->hind[3]))) : foot_new(p) || p->kind->cover == HIDE_PLATED ? 2.6f * p->foot.wide : 0.f;
    if (plan_four(p)) {
        Rind fore = foot_of(m, f, &c, p->fore[4], p->fore[5], c.fore, 0.f, reach, true, threads);
        const char *why = rind_sew(m, &s, &fore, (PlaceNumber){cut_fore, &whole_}, cell * 1.5f);
        if (why) return rig_words(m, "foreleg: %s", why);
    }
    Rind hind = foot_of(m, f, &c, p->hind[3], p->hind[4], c.hind, plan_flat(p) ? p->hind[3].c[0] - p->hind[2].c[0] : plan_four(p) ? 0.f : 0.10f, reach, false, threads);
    const char *why = rind_sew(m, &s, &hind, (PlaceNumber){cut_hind, &whole_}, cell * 1.5f);
    if (why) return rig_words(m, "hind leg: %s", why);
    // Whole but for the middle, where its other half goes on.
    Edges rims = rind_rims(m, &s);
    for (size_t i = 0; i < rims.n; i++) {
        V3 a = AT(s.at, AT(rims, i).v[0]), b = AT(s.at, AT(rims, i).v[1]);
        if (!(mostf(a.c[0], b.c[0]) > cell * 0.1f)) continue;
        V3 q = mul(a, 1.f / size);
        return rig_words(m, "its skin has a hole near (%.2f, %.2f, %.2f): two parts run into each other. Bring legs=, neck=, head= or bulk= nearer to the kind's usual", (double)q.c[0], (double)q.c[1], (double)q.c[2]);
    }
    *out = c, *skin = s;
    return NULL;
}

// ---- how long an edge of the skin is to be at a place
typedef struct { V3 at; float r, size; } Fine;
LIST(Fine, Fines);
typedef struct { const FleshField *f; Fines spots; float by; } Sizes;
static float sized(const void *of, V3 p) {
    const Sizes *z = of;
    V3 q = left_of(p);
    float s = 0.030f;
    for (size_t i = 0; i < z->spots.n; i++) { const Fine *x = &AT(z->spots, i); s = leastf(s, x->size + 0.20f * mostf(len(sub(q, x->at)) - x->r, 0.f)); }
    return leastf(s, 0.010f + 0.3f * mostf(flesh_from_part(z->f, q, PART_BIT(PART_OWN)), 0.f));
}
static float sized_by(const void *of, V3 p) { return sized(of, p) * ((const Sizes *)of)->by; }
static Fines fines_of(Mem *m, const BeastPlan *p, const BeastHead *h) {
    const BeastSkull *k = &h->of;
    Fines s = {0};
    float l = h->long_, corner = beast_corner(h);
    bool holes = k->nostril[3] > 0.f;
    PUSH(m, s, (Fine){beast_eye(h), beast_ball(h) * 1.15f, p->kind->gait ? leastf(0.0095f * l, 0.19f * beast_ball(h)) : 0.0095f * l});
    PUSH(m, s, (Fine){beast_head_p(h, 0.02f, k->nose[0], k->nose[1]), 0.05f * l, 0.014f * l});
    PUSH(m, s, (Fine){beast_head_p(h, k->nostril[2], k->nostril[0], k->nostril[1]), holes ? 2.2f * k->nostril[3] * l : 0.f, holes ? 0.0062f * l : 1.f});
    PUSH(m, s, (Fine){beast_head_p(h, 0.f, 0.45f, 0.f), 0.45f * l, 0.050f * l});
    for (int i = 0; i <= 8; i++) {
        // Along the lips.
        float t = corner + (beast_front(h) - corner) * (float)i / 8.f;
        PUSH(m, s, (Fine){beast_head_p(h, beast_outline(h, t).half * 0.92f, t, beast_lips_at(h, t)), 0.035f * l, 0.018f * l});
    }
    if (k->ear_size[0] > 0.f) for (int i = 0; i <= 4; i++) PUSH(m, s, (Fine){add(beast_ear_root(h), mul(beast_ear_axes(h).c[0], beast_ear_long(h) * ((float)i / 4.f))), k->ear_size[1] * l * 1.1f, 0.0165f * l});
    if (plan_arms(p) && !plan_four(p)) PUSH(m, s, (Fine){joint(p->fore[4]), 0.09f, 0.0085f});
    for (int i = plan_four(p) ? 0 : 1; i < 2; i++) {
        V3 j = i ? p->hind[3] : p->fore[4], tip = i ? p->hind[4] : p->fore[5];
        float size = p->foot.is == FOOT_HOOF ? 0.012f : p->foot.is == FOOT_CLOVEN ? 0.0072f : p->foot.is == FOOT_PAW ? leastf(p->foot.toe * 0.48f, 0.0088f) : 0.0088f;
        PUSH(m, s, (Fine){aside((j.c[0] + tip.c[0]) / 2.f, 0.02f, j.c[2]), plan_four(p) ? 0.05f : 0.09f, size});
    }
    for (int i = 0; i < 4; i++) PUSH(m, s, (Fine){joint(i < 2 ? p->fore[2 + i] : p->hind[i - 1]), 0.04f, 0.0155f});
    for (size_t i = 0; i < p->tail.n; i++) { V3 t = AT(p->tail, i); PUSH(m, s, (Fine){aside(t.c[0], t.c[1], 0.f), t.c[2], withinf(t.c[2] * 0.45f, 0.004f, 0.03f)}); }
    // A trunk is as fine as it is thin, and what stands up from the back is round at its top.
    const Snout nose = k->snout.n ? extra_snout(m, h) : (Snout){0};
    for (size_t i = 0; i < nose.at.n; i++) PUSH(m, s, (Fine){AT(nose.at, i), AT(nose.r, i) * 1.1f, withinf(AT(nose.r, i) * 0.42f, 0.006f, 0.026f)});
    // Where two stout legs meet under its tail each goes its own way.
    if (p->kind->gait && p->foot.is == FOOT_PAD) for (int i = 0; i < 3; i++) PUSH(m, s, (Fine){aside(p->hind[0].c[0] - 0.03f - 0.03f * (float)i, p->hind[1].c[1] + 0.06f * (float)i, 0.f), 0.06f, 0.020f});
    for (size_t i = 0; i < p->kind->lumps.n; i++) { const BeastLump *x = &AT(p->kind->lumps, i); if (x->at.c[1] + x->r.c[1] > 1.15f && x->at.c[2] < 0.01f) PUSH(m, s, (Fine){aside(x->at.c[0], x->at.c[1] + x->r.c[1], 0.f), 0.09f, 0.020f}); }
    return s;
}
/// What is inside a mouth stays inside: a large head on a thin neck has its throat wider than the flesh behind its jaw.
static void mouth_within(Mem *m, const FleshField *f, Rind *s, Flags wet) {
    Flags dry = {0};
    SIZED(m, dry, s->at.n);
    for (size_t t = 0; t < s->tris.n; t++) if (!AT(wet, t)) for (int e = 0; e < 3; e++) AT(dry, AT(s->tris, t).v[e]) = true;
    V3s lips = {0};
    for (size_t t = 0; t < s->tris.n; t++) if (AT(wet, t)) for (int e = 0; e < 3; e++) { const uint32_t v = AT(s->tris, t).v[e]; if (AT(dry, v)) PUSH(m, lips, AT(s->at, v)); }
    for (size_t i = 0; i < s->at.n; i++) for (int k = 0; !AT(dry, i) && k < 4; k++) {
        V3 *p = &AT(s->at, i);
        // The further from the lips the deeper.
        float near = 1.f;
        for (size_t j = 0; j < lips.n; j++) near = leastf(near, len(sub(*p, AT(lips, j))));
        const float at = flesh_at(f, *p), out = at + leastf(0.25f * near, 0.030f);
        if (!(out > 0.f) || (!k && at < -0.002f)) break;
        const float x = p->c[0];
        *p = sub(*p, mul(unit(flesh_slope(f, *p, 0.004f)), out));
        p->c[0] = x < 1e-6f ? 0.f : mostf(p->c[0], 0.f);
    }
    // Nor may what is between three such places cut through the skin.
    for (int round_ = 0; round_ < 8; round_++) for (size_t t = 0; t < s->tris.n; t++) {
        if (!AT(wet, t)) continue;
        const uint32_t *v = AT(s->tris, t).v;
        for (int e = 0; e < 4; e++) {
            const V3 q = e < 3 ? lerp(AT(s->at, v[e]), AT(s->at, v[(e + 1) % 3]), 0.5f) : mul(add(add(AT(s->at, v[0]), AT(s->at, v[1])), AT(s->at, v[2])), 1.f / 3.f);
            const float out = flesh_at(f, q) + 0.004f;
            if (!(out > 0.f)) continue;
            const V3 in = mul(unit(flesh_slope(f, q, 0.004f)), -out);
            for (int k = 0; k < 3; k++) if (!AT(dry, v[k])) { V3 *p = &AT(s->at, v[k]); const float x = p->c[0]; *p = add(*p, in); p->c[0] = x < 1e-6f ? 0.f : mostf(p->c[0], 0.f); }
        }
    }
}

// ---- making it
/// Words that name a part's material.
typedef struct { size_t piece; const char *mat; } Stuff;
LIST(Stuff, Stuffs);
typedef struct {
    Mem *m;
    unsigned threads;
    const RBeastRecipe *r;
    BeastPlan p;
    BeastHead h;
    FleshField f;
    Cuts c;
    Words names, shapes;
    Ids other;                      // of each bone the one it is on the other side
    BeastBones bones;
    float fine;
    uint16_t skull, jaw;
    Human out;
} Making;
static uint16_t id_of(const Making *k, const char *n) {
    for (size_t i = 0; i < k->names.n; i++) if (!strcmp(AT(k->names, i), n)) return (uint16_t)i;
    return 0;
}
static size_t some(const Making *k, float n, size_t least_) { size_t x = place((double)roundf(n * k->fine)); return x > least_ ? x : least_; }
static Shares part(Mem *m, const Making *k, float j) {
    Shares w = {0};
    PUSH(m, w, (Share){k->skull, 1.f - j});
    PUSH(m, w, (Share){k->jaw, j});
    return w;
}
/// The horn of a hoof parts from the hair along an edge that falls to its heel.
static float hoof_rim(const BeastPlan *p, V3 q) {
    V3 j = q.c[1] < 0.f ? plan_along(p->fore + 1, 5, 3.62f) : plan_along(p->hind, 5, 3.62f);
    return j.c[2] - q.c[2] - 0.32f * (q.c[1] - j.c[1]);
}
static float hoof_cut(const void *of, V3 q) { return q.c[2] < 0.12f ? hoof_rim(of, q) : -0.05f; }
static float neck_line(const void *of, V3 p) { const Cuts *c = of; return p.c[2] > c->low ? at_neck(c, p) : NAN; }

typedef struct { const Making *k; V3s at; Flags on; } Lying;
static void lay_some(void *of, size_t a, size_t to) {
    Lying *w = of;
    for (size_t i = a; i < to; i++) if (AT(w->on, i)) {
        V3 *p = &AT(w->at, i), q = flesh_onto(&w->k->f, *p, 0.0008f, 0.02f, 3);
        *p = v3(p->c[0] == 0.f ? 0.f : q.c[0], q.c[1], q.c[2]);
    }
}
typedef struct { const Making *k; V3s at, up; } Facing;
static void face_some(void *of, size_t a, size_t to) { Facing *w = of; for (size_t i = a; i < to; i++) AT(w->up, i) = unit(flesh_slope(&w->k->f, AT(w->at, i), 0.0008f)); }

/// What moves some places in the shapes of the face: how much each goes with the jaw, whether ears are among them, and on a lid's rim the
/// place it goes with. Below the neck nothing of the face moves.
typedef struct { const Making *k; V3s at; Floats goes; const MienMarks *marks; Ids of; const char *name; V3s out; } FaceMoving;
static void move_some(void *of, size_t a, size_t to) {
    FaceMoving *w = of;
    const Making *k = w->k;
    for (size_t v = a; v < to; v++) {
        V3 p = AT(w->at, v);
        if (!(at_neck(&k->c, p) > -0.02f)) p = v3(0.f, 1e3f, 0.f);
        float ear = ease((beast_up_ear(&k->h, p) + 0.08f) / 0.38f) * ease((0.046f - flesh_from_part(&k->f, left_of(p), PART_BIT(PART_EAR))) / 0.040f);
        const MienMark *mark = w->marks ? &AT(*w->marks, AT(w->of, v)) : NULL;
        AT(w->out, v) = beast_moved(&k->h, w->name, p, mark && mark->has_lid ? &mark->lid : NULL, AT(w->goes, v), ear);
    }
}
static HumanMoves moves_of(Making *k, V3s at, Floats goes, const MienMarks *marks, Ids of) {
    HumanMoves out = {0};
    for (size_t i = 0; i < k->shapes.n; i++) {
        FaceMoving w = {.k = k, .at = at, .goes = goes, .marks = marks, .of = of, .name = AT(k->shapes, i)};
        SIZED(k->m, w.out, at.n);
        share(at.n, 256, k->threads, move_some, &w);
        PUSH(k->m, out, (HumanMove){w.name, w.out});
    }
    return out;
}
/// How much a place on the head or beside it goes with the jaw.
static float jaw_at(const Making *k, V3 p) { float on = at_neck(&k->c, p); return on > 0.f ? beast_of_jaw(&k->h, p) * ease(on / 0.03f) : 0.f; }
typedef struct { const Making *k; V3s at; Floats out; } Jawing;
static void jaw_some(void *of, size_t a, size_t to) { Jawing *w = of; for (size_t i = a; i < to; i++) AT(w->out, i) = jaw_at(w->k, AT(w->at, i)); }
static Floats jaws_of(Making *k, V3s at) {
    Jawing w = {.k = k, .at = at};
    SIZED(k->m, w.out, at.n);
    share(at.n, 256, k->threads, jaw_some, &w);
    return w.out;
}

// ---- groups beside the skin
static Words mats_of(Mem *m, const char *mat, size_t n) {
    Words w = {0};
    SIZED(m, w, n);
    FILL(w, mat);
    return w;
}
static V3s nowhere(Mem *m, size_t n) {
    V3s o = {0};
    SIZED(m, o, n);
    FILL(o, v3(0.f, 0.f, 0.f));
    return o;
}
/// What hangs as the skin beside it does, or on bones told. `both`: with its mirror, whose left bones are right ones. `jaw`: how much it goes
/// with that.
static void put_group(Making *k, Rind s, const char *mat, bool both, SharesList hang, float jaw) {
    Mem *m = k->m;
    if (both) {
        size_t n = s.at.n;
        rind_mirror_apart(m, &s);
        for (size_t v = 0; v < n; v++) {
            Shares o = {0};
            for (size_t i = 0; i < AT(hang, v).n; i++) { Share x = AT(AT(hang, v), i); PUSH(m, o, (Share){(uint16_t)AT(k->other, x.bone), x.by}); }
            PUSH(m, hang, o);
        }
    }
    HumanMoves moves = {0};
    for (size_t i = 0; i < k->shapes.n; i++) {
        HumanMove one = {AT(k->shapes, i), nowhere(m, s.at.n)};
        if (jaw > 0.f && !strcmp(one.name, "jaw_open")) for (size_t v = 0; v < s.at.n; v++) AT(one.by, v) = beast_moved(&k->h, one.name, AT(s.at, v), NULL, jaw, 0.f);
        PUSH(m, moves, one);
    }
    PUSH(m, k->out.parts, (HumanGroup){.at = s.at, .tris = s.tris, .mats = mats_of(m, mat, s.tris.n), .hang = hang, .moves = moves, .up = nowhere(m, s.at.n)});
}
/// The same for a thing all of which hangs alike.
static void put_aside(Making *k, Rind s, const char *mat, bool both, Shares on, float jaw) {
    SharesList hang = {0};
    SIZED(k->m, hang, s.at.n);
    FILL(hang, on);
    put_group(k, s, mat, both, hang, jaw);
}
static Shares alone(Mem *m, uint16_t bone) { Shares w = {0}; PUSH(m, w, (Share){bone, 1.f}); return w; }

GlobeEye beast_globe(const BeastPlan *p, const BeastHead *h, float size) {
    GlobeEye e;
    (void)globe_beast(p->kind->name, size, &e);
    // Its lids close over what stands out a tenth of the ball.
    globe_fit(&e, beast_ball(h) * size, 0.f, 1.075f);
    return e;
}
GlobeStand beast_globe_at(const BeastHead *h, float size) { const Axes3 a = beast_eye_axes(h); return (GlobeStand){mul(beast_eye(h), size), {a.c[0], a.c[1], a.c[2]}}; }
/// Its eyes: the painted ball with a picture of its own, and the clear skin before it.
static void put_eyes(Making *k, float high, float fine) {
    const GlobeEye e = beast_globe(&k->p, &k->h, high);
    const GlobeStand at = beast_globe_at(&k->h, high);
    GlobeEye usual;
    const GlobeName skin = globe_clear_name(&e, globe_beast(k->p.kind->name, high, &usual));
    for (int clear = 0; clear < 2; clear++) {
        GlobeMesh g = (clear ? globe_clear : globe_ball)(k->m, &e, fine < 0.5f ? 16 : fine < 2.f ? 24 : 32);
        globe_put(&g, &at);
        for (size_t i = 0; i < g.at.n; i++) AT(g.at, i) = mul(AT(g.at, i), 1.f / high);
        put_aside(k, (Rind){g.at, g.tris}, clear ? rig_words(k->m, "%s", skin.c) : "Eye", true, alone(k->m, k->skull), 0.f);
        HumanGroup *x = &AT(k->out.parts, k->out.parts.n - 1);
        for (int both = 0; both < 2; both++) for (size_t i = 0; i < g.uv.n; i++) PUSH(k->m, x->uv, AT(g.uv, i));
    }
}
static void put_claws(Making *k, Claws claws) {
    const BeastPlan *p = &k->p;
    if (p->foot.is == FOOT_HOOF || p->foot.is == FOOT_CLOVEN || p->foot.is == FOOT_WEB || !(p->claws > 0.f)) return;
    // What draws its claws in shows no more than their points.
    bool furred = p->skull.ear_size[0] > 0.f;
    float claw = p->foot.claw, drawn = p->foot.toe * withinf(claw / 0.020f, 0.35f, 1.f);
    for (int i = 0; i < 2; i++) {
        bool fore = !i;
        Rind s = {0};
        SharesList hang = {0};
        for (size_t c = 0; c < claws.n; c++) {
            const Claw *x = &AT(claws, c);
            if (x->fore != fore) continue;
            V3 way = unit(x->way);
            const bool flat = foot_new(p);
            // One that digs has claws as thick as a finger.
            float long_ = claw * p->claws * x->long_ + (furred ? 0.32f * drawn : 0.f), toe = furred ? mostf(drawn, 0.52f * claw) : drawn;
            // Up and over, its point just off the floor.
            float fall = -mostf(way.c[2] + (x->at.c[2] - 0.004f) / long_, 0.05f);
            V3 bend = fore && !plan_four(p) ? v3(0.f, 0.45f, -0.25f) : v3(0.f, 0.f, x->long_ > 1.2f ? fall * 0.62f : fall);
            Rind one = flat ? extra_nail(k->m, x, p->foot.toe * x->thick, claw * p->claws * x->long_, p->foot.toe * 0.30f, some(k, 12.f, 8))
                : bits_spike(k->m, x->at, way, bend, long_, (Row2){{toe * 0.36f * x->thick, toe * 0.52f * x->thick}}, some(k, 7.f, 4), some(k, 10.f, 6));
            bits_join(k->m, &s, &one);
            // All of it goes with the skin its root is in: a toe behind the foot does not go with those before.
            V3s root = {0};
            PUSH(k->m, root, x->at);
            SharesList on = holds_hang(k->m, &k->f, p, &k->h, &k->bones, root, 1);
            while (hang.n < s.at.n) PUSH(k->m, hang, AT(on, 0));
        }
        if (s.at.n) put_group(k, s, "Claw", true, hang, 0.f);
    }
}
static void put_horns(Making *k) {
    const BeastPlan *p = &k->p;
    const BeastHead *h = &k->h;
    Mem *m = k->m;
    float l = h->long_;
    if (!(p->horns > 0.f)) return;
    // Those alike in where they stand together: in pairs or in the middle, on the skull or how much on the jaw.
    typedef struct { bool middle; float chin; Rind s; } Horned;
    LIST(Horned, Horneds);
    Horneds all = {0};
    for (size_t i = 0; i < p->kind->horns.n; i++) {
        const BeastHorn *x = &AT(p->kind->horns, i);
        float r = x->thick * l * sqrtf(p->horns), long_ = x->long_ * l * p->horns;
        V3 way = unit(beast_head_way(h, x->way.c[0], x->way.c[1], x->way.c[2])), bend = beast_head_way(h, x->bend.c[0], x->bend.c[1], x->bend.c[2]);
        // In the bone the head has for it.
        V3 at = sub(beast_head_p(h, x->root.c[2], x->root.c[0], x->root.c[1]), mul(way, 0.3f * r));
        bool middle = x->root.c[2] < 1e-4f;
        float chin = roundf(beast_of_jaw(h, at) * 10.f) / 10.f;
        size_t g = 0;
        while (g < all.n && !(AT(all, g).middle == middle && AT(all, g).chin == chin)) g++;
        if (g == all.n) PUSH(m, all, (Horned){middle, chin, {{0}, {0}}});
        Rind s = x->coil != 0.f ? extra_coil(m, h, x, at, long_, r, some(k, 34.f, 14), some(k, 14.f, 8)) : bits_spike(m, at, way, bend, long_, (Row2){{r, r}}, some(k, 12.f, 5), some(k, 10.f, 6));
        bits_join(m, &AT(all, g).s, &s);
        for (size_t j = 0; j < x->tines.n; j++) {
            const Tine *t = &AT(x->tines, j);
            // From inside the beam, so thick as it is there.
            V3 on = add(at, add(mul(way, long_ * t->at), mul(bend, long_ * t->at * t->at)));
            float thick = r * mostf(1.f - powf(t->at, 1.6f), 0.3f) * 0.72f;
            s = bits_spike(m, on, unit(beast_head_way(h, t->way.c[0], t->way.c[1], t->way.c[2])), beast_head_way(h, 0.f, 0.05f, 0.35f), long_ * t->long_, (Row2){{thick, thick}}, some(k, 6.f, 3), some(k, 8.f, 5));
            bits_join(m, &AT(all, g).s, &s);
        }
    }
    for (size_t i = 0; i < all.n; i++) put_aside(k, AT(all, i).s, "Horn", !AT(all, i).middle, part(m, k, AT(all, i).chin), AT(all, i).chin);
}
/// The tongue: its tip goes with the jaw, its root as the throat's skin under it does, or it would come down through that.
static void put_tongue(Making *k, Rind s) {
    const BeastHead *h = &k->h;
    Mem *m = k->m;
    Floats goes = {0};
    SharesList hang = {0};
    for (size_t v = 0; v < s.at.n; v++) {
        V3 p = AT(s.at, v), q = beast_of_place(h, p);
        float under = beast_of_jaw(h, beast_head_p(h, q.c[0], q.c[1], beast_outline(h, q.c[1]).bottom)), j = leastf(beast_of_jaw(h, p), 0.3f + 0.7f * under);
        PUSH(m, goes, j);
        PUSH(m, hang, part(m, k, j));
    }
    HumanMoves moves = moves_of(k, s.at, goes, NULL, (Ids){0});
    PUSH(m, k->out.parts, (HumanGroup){.at = s.at, .tris = s.tris, .mats = mats_of(m, "Mouth", s.tris.n), .hang = hang, .moves = moves, .up = nowhere(m, s.at.n)});
}
static void put_locks(Making *k, const BeastLocks *l, const char *mat) {
    if (!l->skin.at.n) return;
    // On the face it goes with the skin under it.
    HumanMoves moves = moves_of(k, l->skin.at, jaws_of(k, l->skin.at), NULL, (Ids){0});
    PUSH(k->m, k->out.parts, (HumanGroup){.at = l->skin.at, .tris = l->skin.tris, .mats = mats_of(k->m, mat, l->skin.tris.n), .hang = l->hang, .moves = moves, .up = l->up});
}
/// Each whisker goes with the lip it stands in.
static void put_whiskers(Making *k, Rind s, V3s roots) {
    Mem *m = k->m;
    size_t n = roots.n;
    if (!s.at.n) return;
    rind_mirror_apart(m, &s);
    for (size_t i = 0; i < n; i++) { V3 q = mirrored(AT(roots, i)); PUSH(m, roots, q); }
    HumanMoves moves = {0};
    for (size_t i = 0; i < k->shapes.n; i++) {
        HumanMove one = {.name = AT(k->shapes, i)};
        for (size_t v = 0; v < roots.n; v++) PUSH(m, one.by, beast_moved(&k->h, one.name, AT(roots, v), NULL, beast_of_jaw(&k->h, AT(roots, v)), 0.f));
        PUSH(m, moves, one);
    }
    SharesList hang = {0};
    for (size_t v = 0; v < roots.n; v++) PUSH(m, hang, part(m, k, beast_of_jaw(&k->h, AT(roots, v))));
    PUSH(m, k->out.parts, (HumanGroup){.at = s.at, .tris = s.tris, .mats = mats_of(m, "Whisker", s.tris.n), .hang = hang, .moves = moves, .up = nowhere(m, s.at.n)});
}
static void put_crest(Making *k) {
    const BeastPlan *p = &k->p;
    const BeastCrest *c = &p->kind->crest;
    Mem *m = k->m;
    if (!p->kind->has_crest || !(p->horns > 0.f)) return;
    OverLines on = trunk_top(m, p);
    Floats far = {0};
    float sum = 0.f;
    for (size_t i = 0; i < on.n; i++) { sum += len(sub(AT(on, i).at, AT(on, i ? i - 1 : 0).at)); PUSH(m, far, sum); }
    Rind s = {0};
    SharesList hang = {0};
    for (size_t i = 0; i < c->many; i++) {
        float t = (float)i / (float)(c->many - 1), x = (c->from + (c->to - c->from) * t) * sum, z = 0.f;
        size_t e = 0;
        while (e < far.n - 2 && !(x <= AT(far, e + 1))) e++;
        float u = withinf((x - AT(far, e)) / mostf(AT(far, e + 1) - AT(far, e), 1e-6f), 0.f, 1.f);
        V3 at = lerp(AT(on, e).at, AT(on, e + 1).at, u), over = unit(lerp(AT(on, e).over, AT(on, e + 1).over, u));
        // Out to the skin.
        while (z < 0.6f && flesh_at(&k->f, add(at, mul(over, z))) < 0.f) z += 0.004f;
        V3 root = add(at, mul(over, z - 0.012f)), back = unit(cross(v3(1.f, 0.f, 0.f), over));
        if (back.c[1] < 0.f && over.c[2] > 0.3f) back = mul(back, -1.f);
        // Highest over the neck and the withers, small at both ends.
        float high = c->high * p->horns * (0.30f + 0.70f * powf(mostf(sinf(t * PI_F), 0.f), 0.7f)) * (i % 2 ? 0.72f : 1.f);
        Rind one = bits_spike(m, root, unit(add(over, mul(back, 0.55f))), mul(back, 0.45f), high + 0.012f, (Row2){{high * 0.13f + 0.003f, high * 0.36f + 0.006f}}, 4, 6);
        // Each goes whole with the skin at its root.
        V3s here = {0};
        PUSH(m, here, root);
        SharesList one_ = holds_hang(m, &k->f, p, &k->h, &k->bones, here, 1);
        Shares w = AT(one_, 0);
        for (size_t v = 0; v < one.at.n; v++) PUSH(m, hang, w);
        bits_join(m, &s, &one);
    }
    put_group(k, s, "Horn", false, hang, 0.f);
}
/// Only what counts, and each bone once.
static SharesList gathered(Mem *m, SharesList of) {
    SharesList out = {0};
    for (size_t v = 0; v < of.n; v++) {
        Shares w = {0};
        for (size_t i = 0; i < AT(of, v).n; i++) {
            Share x = AT(AT(of, v), i);
            size_t j = 0;
            if (!(x.by > 1e-3f)) continue;
            while (j < w.n && AT(w, j).bone != x.bone) j++;
            if (j < w.n) AT(w, j).by += x.by;
            else PUSH(m, w, x);
        }
        PUSH(m, out, w);
    }
    return out;
}
static void put_shell(Making *k) {
    if (k->p.kind->cover != HIDE_SHELLED) return;
    put_aside(k, extra_shell(k->m, &k->p, k->fine), "Shell", false, alone(k->m, id_of(k, "spine_02")), 0.f);
}
static void put_wings(Making *k) {
    const BeastWing *w = &k->p.wing;
    Mem *m = k->m;
    if (!k->p.has_wing) return;
    uint16_t ids[WING_BONES];
    for (int i = 0; i < WING_BONES; i++) ids[i] = id_of(k, wing_LEFT[i]);
    V3s on = {0};
    for (int i = 0; i <= 6; i++) {
        // A little inside the flank, so that no gap opens as it breathes.
        V3 s = flesh_onto(&k->f, lerp(joint(w->root), joint(w->flank), (float)i / 6.f), 0.002f, 0.08f, 3);
        PUSH(m, on, sub(s, mul(unit(flesh_slope(&k->f, s, 0.002f)), 0.010f)));
    }
    SharesList held = holds_hang(m, &k->f, &k->p, &k->h, &k->bones, on, 1);
    WingSheet fingers = wing_fingers(m, w, ids, k->fine);
    put_group(k, fingers.skin, "Skin", true, gathered(m, fingers.hang), 0.f);
    WingSheet sheet = wing_sheet(m, w, on, held, ids, k->fine);
    put_group(k, sheet.skin, "Membrane", true, gathered(m, sheet.hang), 0.f);
    V3 at, way, bend;
    wing_claw(w, &at, &way, &bend);
    put_aside(k, bits_spike(m, at, way, bend, 0.085f * (float)k->r->wings, (Row2){{0.014f, 0.020f}}, 5, 8), "Claw", true, alone(m, ids[1]), 0.f);
}

typedef struct { const Making *k; const Rind *s; Flags wet; Stuffs stuff; Words mats; bool hoofed; } Naming;
static void name_some(void *of, size_t a, size_t to) {
    Naming *w = of;
    const Making *k = w->k;
    for (size_t t = a; t < to; t++) {
        V3 q = v3(0.f, 0.f, 0.f);
        for (int i = 0; i < 3; i++) q = add(q, AT(w->s->at, AT(w->s->tris, t).v[i]));
        q = mul(q, 1.f / 3.f);
        const char *mat = NULL;
        float near = 0.f;
        for (size_t i = 0; i < w->stuff.n; i++) {
            float d = fabsf(flesh_far(&AT(k->f.pieces, AT(w->stuff, i).piece), q));
            if (!mat || rank(d) < rank(near)) near = d, mat = AT(w->stuff, i).mat;
        }
        if (mat && !(near < 0.004f && near < fabsf(flesh_from_part(&k->f, q, PART_ALL & ~PART_BIT(PART_OWN))))) mat = NULL;
        AT(w->mats, t) = AT(w->wet, t % w->wet.n) ? "Mouth" : mat ? mat : w->hoofed && q.c[2] < 0.12f && hoof_rim(&k->p, q) > 0.f ? "Hoof" : at_neck(&k->c, q) > 0.f ? "Head" : "Skin";
    }
}
/// What was unfolded of the jaw's skin goes a little less than it did: the mouth's floor right over it goes no further, or it comes through.
static void floor_stays(const Making *k, V3s at, Flags wet, Floats goes, V3s by) {
    // Of a turtle that skin is its throat's, which hardly goes at all.
    const float l = k->h.long_, from = k->p.kind->cover == HIDE_SHELLED ? -1.f : 0.3f;
    for (size_t v = 0; v < at.n; v++) if (AT(wet, v) == 1 && AT(goes, v) > 0.5f) {
        float near = 0.055f * l;
        size_t on = SIZE_MAX;
        for (size_t w = 0; w < at.n; w++) if (AT(wet, w) == 2 && AT(goes, w) > from) { float d = len(sub(AT(at, w), AT(at, v))); if (d < near) near = d, on = w; }
        if (on == SIZE_MAX) continue;
        const float less = withinf(len(AT(by, on)) / mostf(len(AT(by, v)), 1e-6f), 0.f, 1.f);
        AT(by, v) = mul(AT(by, v), 1.f + (less - 1.f) * ease((0.055f - near / l) / 0.030f));
    }
}
/// The skin with all that is said of its points, once it is cut open: made whole with its mirror.
static void put_skin(Making *k, Rind s, const MienCut *cut, Stuffs stuff, bool hoofed) {
    Mem *m = k->m;
    const BeastPlan *p = &k->p;
    const BeastHead *h = &k->h;
    const MienMarks *marks = &cut->at;
    size_t n = marks->n;
    Facing face = {.k = k, .at = s.at};
    SIZED(m, face.up, s.at.n);
    share(s.at.n, 256, k->threads, face_some, &face);
    Ids of = rind_mirror(m, &s);
    for (size_t v = 0; v < n; v++) AT(of, v) = (uint32_t)v;
    SharesList hang = holds_hang(m, &k->f, p, h, &k->bones, s.at, k->threads);
    Floats by = {0};
    for (size_t v = 0; v < s.at.n; v++) {
        V3 q = AT(s.at, v);
        // On the head only the flesh an ear turns in: from the ear to the skull, and to a neck that begins right behind it, in no step.
        float x;
        if (at_neck(&k->c, q) > -0.02f) x = beast_ear_long(h) > 0.f ? 0.9f * ease(1.5f - len(sub(left_of(q), beast_ear_root(h))) / (0.42f * leastf(beast_ear_long(h), 0.40f * h->long_) + 0.02f)) : 0.f;
        else x = ease((q.c[2] - (q.c[1] > 0.f ? p->hind[2].c[1] : p->fore[3].c[1])) / 0.10f - 0.3f);
        PUSH(m, by, x);
    }
    holds_even(m, &hang, s.tris, by, k->threads);
    Floats goes = jaws_of(k, s.at);
    V3s up = {0};
    for (size_t v = 0; v < s.at.n; v++) {
        const MienMark *x = &AT(*marks, AT(of, v));
        V3 u = AT(face.up, AT(of, v));
        bool own = true;
        if (x->has_inside) AT(goes, v) = x->inside;
        else if (x->lip) {
            float on = 0.5f * ease((beast_of_place(h, AT(s.at, v)).c[1] - beast_corner(h)) / 0.14f);
            AT(goes, v) = x->lip > 0 ? 0.5f + on : 0.5f - on;
        } else if (x->has_lid) AT(goes, v) = 0.f;
        else own = false;
        if (own) AT(hang, v) = part(m, k, AT(goes, v));
        PUSH(m, up, own ? v3(0.f, 0.f, 0.f) : v >= n ? mirrored(u) : u);
    }
    Naming names = {.k = k, .s = &s, .wet = cut->wet, .stuff = stuff, .hoofed = hoofed};
    SIZED(m, names.mats, s.tris.n);
    share(s.tris.n, 256, k->threads, name_some, &names);
    HumanMoves moves = moves_of(k, s.at, goes, marks, of);
    Flags on = {0};
    for (size_t t = 0; t < s.tris.n; t++) PUSH(m, on, strcmp(AT(names.mats, t), "Mouth") != 0);
    for (size_t i = 0; i < moves.n; i++) if (!strcmp(AT(moves, i).name, "jaw_open")) {
        unfold_moves(s.at, s.tris, on.p, AT(moves, i).by);
        // 1: of the lining alone, 2: of the skin.
        Flags wet = {0};
        SIZED(m, wet, s.at.n);
        FILL(wet, 0);
        for (int skin = 0; skin < 2; skin++) for (size_t t = 0; t < s.tris.n; t++) if (AT(on, t) == skin) for (int e = 0; e < 3; e++) AT(wet, AT(s.tris, t).v[e]) = (uint8_t)(1 + skin);
        floor_stays(k, s.at, wet, goes, AT(moves, i).by);
    }
    PUSH(m, k->out.parts, (HumanGroup){.at = s.at, .tris = s.tris, .mats = names.mats, .hang = hang, .moves = moves, .up = up});
}

/// Whether each thing added to a body has its mirror among them, or is its own in the middle.
static bool alike(V3 a, V3 b) { return len(sub(mirrored(a), b)) < 1e-4f; }
static bool twinned(HumanMores more) {
    for (size_t i = 0; i < more.n; i++) {
        const HumanMore *x = &AT(more, i);
        bool has = false;
        for (size_t j = 0; j < more.n && !has; j++) {
            const HumanMore *y = &AT(more, j);
            has = x->r.c[0] == y->r.c[0] && x->r.c[1] == y->r.c[1] && x->r.c[2] == y->r.c[2] && x->is_bar == y->is_bar && (x->is_bar ? alike(x->bar[0], y->bar[0]) && alike(x->bar[1], y->bar[1]) : alike(x->at, y->at));
        }
        if (!has) return false;
    }
    return true;
}
/// The pieces its skin is the surface of, with what the recipe adds. NULL, or why not.
static const char *laid(Making *k, HumanMores more, Claws *claws, Stuffs *stuff) {
    Mem *m = k->m;
    const BeastPlan *p = &k->p;
    BodyMake b = {.m = m, .threads = k->threads, .part = part_of(PART_TRUNK)};
    float size = 1.f / (float)k->r->height;
    *claws = trunk_pieces(p, &k->h, &b);
    head_skull(&k->h, &b);
    trunk_coat(p, &k->h, &b);
    head_pieces(&k->h, p->kind->horns, p->horns, &b);
    for (size_t i = 0; i < more.n; i++) {
        const HumanMore *x = &AT(more, i);
        size_t bone = 0;
        while (bone < k->names.n && strcmp(AT(k->names, bone), x->bone) != 0) bone++;
        if (bone == k->names.n) PUSH(m, k->names, x->bone);
        Form f = x->is_bar ? (Form){.is = FORM_BAR, .a = mul(x->bar[0], size), .b = mul(x->bar[1], size), .ra = x->r.c[0] * size, .rb = x->r.c[1] * size}
            : (Form){.is = FORM_EGG, .a = mul(x->at, size), .b = mul(x->r, size), .turn = {x->turn[0], x->turn[1], x->turn[2]}};
        if (x->mat) PUSH(m, *stuff, (Stuff){b.pieces.n, x->mat});
        PUSH(m, b.pieces, flesh_new(as_form(f), x->hollow ? flesh_take(x->melt * size) : flesh_join(x->melt * size), (BodyPart){PART_OWN, (uint16_t)bone}));
    }
    if (!twinned(more)) return "what is added to a beast's body has to be on both sides (both=True), or in the middle at x = 0: the skin is made of one half and its mirror. Add one-sided things as solids, f.add(...)";
    // All it stands on is flat, coat and pads too.
    Form floor_ = {.is = FORM_EGG, .a = v3(0.f, 0.f, -0.5f), .b = v3(20.f, 20.f, 0.5f), .turn = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}};
    PUSH(m, b.pieces, flesh_new(as_form(floor_), flesh_take(0.004f), part_of(PART_TRUNK)));
    k->f = flesh_field(m, b.pieces, k->threads);
    return NULL;
}
/// Two points of the middle much nearer each other than an edge is to be make a sliver, that lies on its face as soon as anything bends: they become one.
static void middle_welded(Mem *m, Rind *s, PlaceNumber size) {
    Edges rims = rind_rims(m, s);
    Ids to = {0};
    SIZED(m, to, s->at.n);
    for (size_t i = 0; i < to.n; i++) AT(to, i) = (uint32_t)i;
    for (size_t i = 0; i < rims.n; i++) {
        const uint32_t a = AT(rims, i).v[0], b = AT(rims, i).v[1];
        const V3 p = AT(s->at, a), q = AT(s->at, b);
        // Each goes into one that stays, never one after another.
        if (p.c[0] > 1e-6f || q.c[0] > 1e-6f || AT(to, a) != a || AT(to, b) != b) continue;
        if (!(len(sub(p, q)) < 0.3f * number_at(size, p))) continue;
        AT(to, b) = a;
    }
    // One that another went into may have gone on itself.
    for (size_t i = 0; i < to.n; i++) while (AT(to, AT(to, i)) != AT(to, i)) AT(to, i) = AT(to, AT(to, i));
    size_t left = 0;
    for (size_t i = 0; i < s->tris.n; i++) {
        Tri t = AT(s->tris, i);
        for (int k = 0; k < 3; k++) t.v[k] = AT(to, t.v[k]);
        if (t.v[0] != t.v[1] && t.v[1] != t.v[2] && t.v[2] != t.v[0]) AT(s->tris, left++) = t;
    }
    s->tris.n = left;
    rind_compact(m, s);
}
/// What parts one material from another stays where it is.
static bool parts_there(const void *of, V3 a, V3 b) {
    const Making *k = of;
    const float na = neck_line(&k->c, a), nb = neck_line(&k->c, b);
    if (fabsf(na) < 1e-4f && fabsf(nb) < 1e-4f) return true;
    const bool hoofed = k->p.foot.is == FOOT_HOOF || k->p.foot.is == FOOT_CLOVEN;
    return hoofed && fabsf(hoof_cut(&k->p, a)) < 3e-3f && fabsf(hoof_cut(&k->p, b)) < 3e-3f;
}
/// How much of it lies on its face.
static float turned_on(const Rind *s, const FleshField *f) {
    float sum = 0.f;
    for (size_t i = 0; i < s->tris.n; i++) {
        const Tri t = AT(s->tris, i);
        const V3 a = AT(s->at, t.v[0]), b = AT(s->at, t.v[1]), c = AT(s->at, t.v[2]), out = cross(sub(b, a), sub(c, a));
        V3 up = {{0}};
        for (int k = 0; k < 3; k++) up = add(up, unit(flesh_slope(f, AT(s->at, t.v[k]), 0.002f)));
        if (dot(out, up) < 0.f) sum += len(out);
    }
    return sum;
}
/// What lies folded back turned over, unless that would draw the skin away from the middle, where its other half goes on.
static void unfolded(Making *k, Rind *s) {
    const float was = turned_on(s, &k->f);
    // A sliver or two are not to be seen.
    if (was < 1.2e-3f) return;
    Rind o = rind_copy(k->m, s);
    rind_unfold(&o, &k->f, 0.002f, (EdgeStays){parts_there, k}, k->threads);
    const Edges rims = rind_rims(k->m, &o);
    for (size_t i = 0; i < rims.n; i++) if (mostf(AT(o.at, AT(rims, i).v[0]).c[0], AT(o.at, AT(rims, i).v[1]).c[0]) > 1e-6f) return;
    if (turned_on(&o, &k->f) < 0.5f * was) *s = o;
}
/// Its left half's skin, of as many even triangles as were asked for less what the rest of it takes.
static void evened(Making *k, Rind *s, float want, bool hoofed) {
    Mem *m = k->m;
    Sizes z = {.f = &k->f, .spots = fines_of(m, &k->p, &k->h), .by = 1.f};
    z.by = sqrtf(rind_count(s, (PlaceNumber){sized, &z}) / want);
    Map3 none = {0};
    rind_even(m, s, &k->f, (PlaceNumber){sized_by, &z}, 9, &none, false, k->threads);
    if (k->p.kind->gait) middle_welded(m, s, (PlaceNumber){sized_by, &z});
    // What was moved to that line left the skin by a hair or more: back onto it, or a row of dents goes round the neck.
    Flags over = {0}, on = {0};
    rind_score(m, s, (PlaceNumber){neck_line, &k->c}, 0.35f * sized(&z, k->c.neck) * z.by, &over, &on, k->threads);
    Lying lie = {k, s->at, on};
    share(s->at.n, 256, k->threads, lay_some, &lie);
    over = (Flags){0}, on = (Flags){0};
    if (hoofed) rind_score(m, s, (PlaceNumber){hoof_cut, &k->p}, 0.003f, &over, &on, k->threads);
    if (k->p.kind->gait) unfolded(k, s);
    for (size_t i = 0; i < s->at.n; i++) { V3 *p = &AT(s->at, i); if (p->c[2] < 0.002f) p->c[2] = mostf(p->c[2], 0.f); }
}

/// bare: without hair that has a shape of its own.
static bool made(Mem *m, const RBeastRecipe *r, BeastPlan plan, bool bare, HumanMores more, unsigned threads, Human *out, const char **why) {
    Making k = {.m = m, .threads = threads, .r = r, .p = plan};
    const BeastPlan *p = &k.p;
    k.h = beast_head(p);
    const BeastHead *h = &k.h;
    SkelBones bones = beast_plan_bones(m, p);
    for (size_t i = 0; i < bones.n; i++) PUSH(m, k.names, AT(bones, i).name);
    for (size_t i = 0; i < r->shapes.n; i++) { Text t = AT(r->shapes, i); PUSH(m, k.shapes, rig_words(m, "%.*s", (int)t.n, t.n ? t.p : "")); }
    Claws claws = {0};
    Stuffs stuff = {0};
    if ((*why = laid(&k, more, &claws, &stuff))) return false;
    // Where a head hangs so that the rim of one part misses the other's, the neck is cut a little further on, and at last not at all.
    float size = 1.f / (float)r->height;
    Rind s = {0};
    *why = joined(m, &k.f, p, h, true, 0.35f, 1.f, size, threads, &k.c, &s);
    if (*why) *why = joined(m, &k.f, p, h, true, 0.55f, 1.f, size, threads, &k.c, &s);
    if (*why) *why = joined(m, &k.f, p, h, false, 0.f, 1.f, size, threads, &k.c, &s);
    // Nor do its legs where they are short and stout: the cut across them goes nearer the ground, or over what is in its way.
    static const float LOWS[4] = {0.72f, 1.30f, 0.50f, 1.60f};
    for (int i = 0; *why && p->kind->gait && i < 8; i++) *why = joined(m, &k.f, p, h, i < 4, i < 4 ? 0.35f : 0.f, LOWS[i % 4], size, threads, &k.c, &s);
    if (*why) { if (p->kind->gait && !strstr(*why, "legs=")) *why = rig_words(m, "%s: it is too stout for legs so short. Bring legs= or bulk= nearer to the kind's usual", *why); return false; }
    // Eyes, teeth, claws have their own triangles, whatever the skin is asked for. On a small one no lock is seen for itself.
    float tris = (float)r->tris, hard = 0.f, locks[2] = {0.f, 0.f};
    bool hairy = false, hoofed = p->foot.is == FOOT_HOOF || p->foot.is == FOOT_CLOVEN;
    for (size_t i = 0; i < p->coat.n; i++) hairy = hairy || AT(p->coat, i).thick > 0.011f;
    hairy = hairy && !r->strands && !bare && r->height > 0.25 && beast_haired(p->kind);
    if (!r->strands && !bare) tufts_of_mane(p, tris * MANES, locks);
    // Horns and wings are as fine as the rest is.
    float fine = withinf(sqrtf(tris / 36000.f), 0.45f, 1.5f);
    k.fine = fine;
    if (p->horns > 0.f) {
        hard = -0.f;
        for (size_t i = 0; i < p->kind->horns.n; i++) { const BeastHorn *x = &AT(p->kind->horns, i); hard += 280.f * fine * fine * (1.f + 0.4f * (float)x->tines.n) * (x->root.c[2] < 1e-4f ? 1.f : 2.f) * (x->coil != 0.f ? 3.f : 1.f); }
        hard = hard + (p->kind->has_crest ? (float)p->kind->crest.many * 60.f : 0.f);
    }
    hard = hard + (p->has_wing ? 7300.f * fine * fine : 0.f);
    if (p->kind->cover == HIDE_SHELLED) hard += 6000.f * fine * fine;
    float want = mostf(mostf(tris * (hairy ? 1.f - FUR : 1.f) - (p->foot.is == FOOT_PAW ? 3800.f : 2850.f) - locks[1] - hard, 0.3f * tris), 3000.f) / 2.f;
    const Rind plain = rind_copy(m, &s);
    evened(&k, &s, want, hoofed);
    MienCut cut = {.at = mouth_eyes(m, &s, h, threads)};
    Gums gums = {0};
    *why = mouth_open(m, &s, h, &cut, &gums, threads);
    // Of so few triangles that its lips are no line in them it gets a few more.
    for (int i = 1; *why && p->kind->gait && i < 5; i++) {
        s = rind_copy(m, &plain), gums = (Gums){0};
        evened(&k, &s, want * (1.f + 0.12f * (float)i), hoofed);
        cut = (MienCut){.at = mouth_eyes(m, &s, h, threads)};
        *why = mouth_open(m, &s, h, &cut, &gums, threads);
    }
    if (*why) return false;
    if (h->of.snout.n) mouth_within(m, &k.f, &s, cut.wet);
    // ---- what it hangs on, how it faces, and what moves it
    k.bones = holds_bones(m, p, k.names);
    k.skull = id_of(&k, "head"), k.jaw = id_of(&k, "jaw");
    for (size_t i = 0; i < k.names.n; i++) {
        // What hangs on a left bone on this side hangs on the right one on the other.
        const char *n = AT(k.names, i);
        size_t l = strlen(n), o = k.names.n;
        if (l >= 2 && !strcmp(n + l - 2, "_l")) for (o = 0; o < k.names.n; o++) if (strlen(AT(k.names, o)) == l && !strncmp(AT(k.names, o), n, l - 1) && AT(k.names, o)[l - 1] == 'r') break;
        PUSH(m, k.other, (uint32_t)(o < k.names.n ? o : i));
    }
    put_skin(&k, s, &cut, stuff, hoofed);
    // ---- what is not skin
    put_eyes(&k, (float)r->height, k.fine);
    Rind upper, lower, tongue;
    mouth_teeth(m, h, &gums, &upper, &lower, &tongue);
    put_aside(&k, upper, "Teeth", true, alone(m, k.skull), 0.f);
    put_aside(&k, lower, "Teeth", true, alone(m, k.jaw), 1.f);
    put_tongue(&k, tongue);
    V3s roots = {0};
    Rind whiskers = bits_whiskers(m, &k.f, h, r->seed, some(&k, 5.f, 3), &roots);
    put_claws(&k, claws);
    put_horns(&k);
    // ---- hair long enough to have a shape
    if (!r->strands && !bare) {
        BeastHide hide;
        if (!beast_hide(m, r, &hide, why)) return false;
        BeastLocks fur = {0};
        Rind all = {AT(k.out.parts, 0).at, AT(k.out.parts, 0).tris};
        if (hairy) fur = tufts_fur(m, &k.f, h, &hide, p, &k.bones, &all, tris * FUR, r->seed, threads);
        put_locks(&k, &fur, "Fur");
        BeastLocks mane = tufts_mane(m, &k.f, h, p, &k.bones, locks[0], r->seed);
        put_locks(&k, &mane, "Hair");
    }
    if (!bare) put_whiskers(&k, whiskers, roots);
    put_crest(&k);
    put_wings(&k);
    put_shell(&k);
    // ---- to its size
    float high = (float)r->height;
    for (size_t g = 0; g < k.out.parts.n; g++) {
        HumanGroup *x = &AT(k.out.parts, g);
        for (size_t i = 0; i < x->at.n; i++) AT(x->at, i) = mul(AT(x->at, i), high);
        for (size_t j = 0; j < x->moves.n; j++) { V3s by = AT(x->moves, j).by; for (size_t i = 0; i < by.n; i++) AT(by, i) = mul(AT(by, i), high); }
    }
    k.out.names = k.names;
    *out = k.out;
    return true;
}
bool beast_make(Mem *m, const RBeastRecipe *r, HumanMores more, unsigned threads, Human *out, const char **why) {
    BeastPlan p;
    return beast_plan(m, r, &p, why) && made(m, r, p, false, more, threads, out, why);
}
bool beast_make_as(Mem *m, const BeastKind *kind, const RBeastRecipe *r, unsigned threads, Human *out, const char **why) {
    return made(m, r, beast_plan_as(m, kind, r), true, (HumanMores){0}, threads, out, why);
}
bool beast_flesh_as(Mem *m, const BeastPlan *p, const RBeastRecipe *r, unsigned threads, FleshField *out, const char **why) {
    Making k = {.m = m, .threads = threads, .r = r, .p = *p, .h = beast_head(p)};
    Claws claws = {0};
    Stuffs stuff = {0};
    *why = laid(&k, (HumanMores){0}, &claws, &stuff);
    *out = k.f;
    return !*why;
}
