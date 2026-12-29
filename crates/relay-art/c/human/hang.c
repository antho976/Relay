// Which bones hold each point of a body made here. The body's own shape says it, not nearness: a point is so far past each joint on the way
// to it, and each joint lets go over a width that suits it, so a knee bends over the length of a knee and the seat stays with the hips. The C
// of src/rig/human/hang.rs.
#include "human/make.h"
#include <stdio.h>

/// A joint letting go: how far past the plane at `at` that faces `way`, over `wide` metres.
typedef struct { V3 at, way; float wide; } Gate;
static float past(const Gate *g, V3 p) { return ease_mid(dot(sub(p, g->at), g->way) / g->wide); }
typedef struct { uint16_t clavicle, arm[3], leg[4], fingers[5][3]; } Limbs;
enum { SPINE = 5, TRUNK_IDS = 9 };
typedef struct {
    Mem *m;
    const FleshField *f;
    V3s points;
    SharesList out;
    HandHolds holds;
    float s;
    V3 arm, thigh;
    Gate spine[SPINE], neck, neck2, head, shoulder, bend, hand, hip, kneel, step, toes;
    Limbs sides[2];
    uint16_t trunk[TRUNK_IDS];
    Flags skull;                // which of the points are the head's alone, over any neck; none if nothing says so
    Ids own;                    // the bones of what the recipe added, each once, in order
    bool fat;
    float ends;                 // how far down a body without legs goes; far below anything for one that has them
} Hanging;

static uint16_t id_of(Words names, const char *n) { for (size_t i = 0; i < names.n; i++) if (!strcmp(AT(names, i), n)) return (uint16_t)i; return 0; }
static uint16_t of_side(Words names, const char *n, char side) { char b[40]; snprintf(b, sizeof b, "%.24s_%c", n, side); return id_of(names, b); }
static void give(Mem *m, Shares *out, uint16_t b, float w) {
    if (!(w > 1e-4f)) return;
    for (size_t i = 0; i < out->n; i++) if (AT(*out, i).bone == b) { AT(*out, i).by += w; return; }
    PUSH(m, *out, ((Share){b, w}));
}
#define LIMB_PARTS (PART_BIT(PART_ARM) | PART_BIT(PART_FINGER))
static Shares held_by(const Hanging *g, V3 p, bool skull) {
    const FleshField *f = g->f;
    float s = g->s, left = 1.f;
    Shares out = {0};
#define GIVE(b, w) give(g->m, &out, b, w)
    // What the recipe added goes with its own bone where it is all there is.
    if (g->own.n) {
        // The legs of a body that has none are cut away from it, and still there to be asked for.
        float all = mostf(flesh_from_part(f, p, PART_ALL & ~PART_BIT(PART_OWN)), g->ends - p.c[2]);
        // Along a tail that takes the place of legs one bone hands over to the next; what is added to a whole body goes with the first of them.
        const bool tail = g->ends > -1e8f;
        float near = 1.f, sum = 0.f;
        #define BESIDE(i) expf((near - flesh_from_own(f, p, (uint16_t)AT(g->own, i))) / (0.03f * s))
        if (tail) {
            for (size_t i = 0; i < g->own.n; i++) near = leastf(near, flesh_from_own(f, p, (uint16_t)AT(g->own, i)));
            for (size_t i = 0; i < g->own.n; i++) { const float x = BESIDE(i); if (x > 0.02f) sum += x; }
            all = ease_mid((all - near) / (0.02f * s) - 0.3f);
            for (size_t i = 0; i < g->own.n; i++) { const float x = BESIDE(i); if (x > 0.02f) GIVE((uint16_t)AT(g->own, i), all * x / sum); }
            left -= all;
        }
        #undef BESIDE
        else for (size_t i = 0; i < g->own.n; i++) {
            float w = ease_mid((all - flesh_from_own(f, p, (uint16_t)AT(g->own, i))) / (0.02f * s) - 0.3f) * left;
            GIVE((uint16_t)AT(g->own, i), w);
            left -= w;
        }
    }
    const Limbs *side = &g->sides[p.c[0] < 0.f];
    // Looked at as if on the left; what hangs goes with where it hangs from.
    V3 at = v3(fabsf(p.c[0]), p.c[1], p.c[2]), q = lerp(at, flesh_from_where(f, at), 0.7f);
    q.c[0] = fabsf(q.c[0]);
    // A modelled skin says for itself what of it is the arm's; beside the neck none is, whose collar bone does not go along here. What flesh
    // is laid on it says nothing: there it goes by what is nearer.
    // A head as wide as its shoulders has its ears over the arms: nearest to those, and still none of theirs.
    float of_arm;
    if (skull) of_arm = 0.f;
    else if (g->holds.skin && !g->fat) of_arm = leastf(flesh_stand_whose(g->holds.skin, at).c[5], 1.f) * ease_mid((q.c[0] / g->arm.c[0] - 0.57f) / 0.38f);
    else {
        float limb = flesh_from_part(f, q, LIMB_PARTS), body = flesh_from_part(f, q, PART_BIT(PART_TRUNK) | PART_BIT(PART_FLESH) | PART_BIT(PART_LEG) | PART_BIT(PART_HEAD));
        of_arm = past(&g->shoulder, q) * ease_mid((body - limb) / (0.035f * s) + 0.12f);
    }
    if (of_arm > 0.f) {
        float e = past(&g->bend, q), h = past(&g->hand, q), a = left * of_arm, palm = a * e * h;
        GIVE(side->arm[0], a * (1.f - e));
        GIVE(side->arm[1], a * e * (1.f - h));
        if (palm > 0.f) {
            float all = palm;
            FingerShares w = hand_held(&g->holds, q);
            for (int d = 0; d < 5; d++) for (int k = 0; k < 3; k++) { GIVE(side->fingers[d][k], all * w.c[d][k]); palm -= all * w.c[d][k]; }
            GIVE(side->arm[2], mostf(palm, 0.f));
        }
        left *= 1.f - of_arm;
    }
    float low = past(&g->hip, q), over = flesh_from_part(f, at, PART_BIT(PART_FLESH)), lap = g->thigh.c[2];
    // A belly over the lap is the trunk's, and rides on the thighs a little.
    if (over < 0.2f * s) low = low * (0.12f + 0.88f * ease_mid((over - flesh_from_part(f, at, PART_BIT(PART_LEG))) / (0.10f * s)));
    if (low > 0.f) {
        float kn = past(&g->kneel, q), an = past(&g->step, q), to = past(&g->toes, q), wide_;
        // Between the legs both hold it; over the belly and the seat they share it widely, or one leg going forward would crease the middle.
        if (g->fat) wide_ = 0.003f + mostf(q.c[2] - lap + 0.07f * s, 0.f) * 1.6f;
        // Well under the crotch a leg is all its own, however near the other is.
        else { float up = q.c[2] - lap + 0.09f * s; wide_ = (0.05f + mostf(up, 0.f) * 1.6f) * mostf(ease_mid(1.6f + up / (0.16f * s)), 0.06f); }
        float mine = ease_mid((g->fat ? at.c[0] : q.c[0]) / (wide_ * s));
        for (int i = 0; i < 2; i++) {
            const Limbs *x = i ? &g->sides[p.c[0] >= 0.f] : side;
            float a = left * low * (i ? 1.f - mine : mine);
            GIVE(x->leg[0], a * (1.f - kn));
            GIVE(x->leg[1], a * kn * (1.f - an));
            GIVE(x->leg[2], a * kn * an * (1.f - to));
            GIVE(x->leg[3], a * kn * an * to);
        }
        left *= 1.f - low;
    }
    // The shoulder's top goes with the collar bone. A modelled one's hood muscle stands higher: were it the neck's too, it would hang on five
    // bones, and one is always lost.
    float slope = skull ? 0.f : g->holds.skin ? 1.9f : 0.9f;
    float nape = past(&g->neck, v3(q.c[0], q.c[1], q.c[2] - mostf(q.c[0] - 0.045f * s, 0.f) * slope));
    float cl = 0.8f * ease_mid((q.c[0] - 0.095f * s) / (0.12f * s)) * ease_mid((q.c[2] - (g->arm.c[2] - 0.075f * s)) / (0.13f * s)) * (1.f - nape);
    GIVE(side->clavicle, left * cl);
    left *= 1.f - cl;
    // Up the back: what is past each joint, less what is past the next.
    float up[TRUNK_IDS + 1] = {1.f};
    for (int i = 0; i < SPINE; i++) up[i + 1] = past(&g->spine[i], q);
    up[6] = nape;
    up[7] = past(&g->neck2, q) * nape;
    up[8] = past(&g->head, q) * (g->holds.skin ? nape : 1.f);
    for (int i = TRUNK_IDS - 1; i-- > 0;) up[i] = mostf(up[i], up[i + 1]);
    for (int i = 0; i < TRUNK_IDS; i++) GIVE(g->trunk[i], left * (up[i] - up[i + 1]));
#undef GIVE
    return out;
}
static void hang_some(void *of, size_t a, size_t to) { Hanging *g = of; for (size_t i = a; i < to; i++) AT(g->out, i) = held_by(g, AT(g->points, i), i < g->skull.n && AT(g->skull, i)); }
/// Weights by bone, each a place in `names`. skull: which points are the head's alone, by their number; empty: none is known to be.
SharesList hang_new(Mem *m, const FleshField *f, const HumanRecipe *h, SkelBones b, Words names, V3s points, Flags skull, unsigned threads) {
    static const char *const LINE[TRUNK_IDS] = {"pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"};
    static const char *const ARM[3] = {"upperarm", "lowerarm", "hand"}, *const LEG[4] = {"thigh", "calf", "foot", "ball"};
    float s = body_scale(b);
    Hanging g = {.m = m, .f = f, .points = points, .skull = skull, .s = s, .holds = hand_holds(h, b, f)};
#define J(n) body_bone(b, n)
#define GATE(at, way, wide) (Gate){at, unit(way), (wide) * s}
#define ALONG(a, b) unit(sub(b, a))
    for (int i = 0; i < SPINE; i++) g.spine[i] = GATE(J(LINE[i + 1]), v3(0.f, 0.f, 1.f), len(sub(J(LINE[i + 1]), J(LINE[i]))) / s * 1.15f);
    V3 neck = J("neck_01"), head = J("head"), rise = sub(head, neck);
    float nl = len(rise);
    // A short neck still has its head as far forward: bent by where that is, it would take the chest along.
    rise.c[1] = mostf(rise.c[1], -0.45f * fabsf(rise.c[2]));
    g.neck = GATE(add(neck, v3(0.f, 0.f, 0.004f * s)), rise, 0.055f);
    g.neck2 = GATE(J("neck_02"), rise, nl / s * 0.75f);
    g.head = GATE(add(head, v3(0.f, 0.004f * s, 0.018f * s)), v3(0.f, -0.62f, 0.80f), 0.055f);
    V3 arm = J("upperarm_l"), elbow = J("lowerarm_l"), wrist = J("hand_l"), thigh = J("thigh_l"), knee = J("calf_l"), ankle = J("foot_l"), ball = J("ball_l");
    g.arm = arm;
    g.thigh = thigh;
    g.ends = human_lacks(h, "legs") ? thigh.c[2] - 0.055f * s : -1e9f;
    g.shoulder = GATE(add(arm, mul(v3(0.4f, 0.f, 0.25f), 0.004f * s)), v3(0.90f, 0.f, -0.42f), 0.095f);
    // Over as much as an arm is thick and half as much again: over less, a bent one is a step.
    g.bend = GATE(elbow, add(ALONG(arm, elbow), ALONG(elbow, wrist)), 0.125f);
    g.hand = GATE(wrist, add(ALONG(elbow, wrist), ALONG(wrist, J("middle_01_l"))), 0.066f * sqrtf((float)h->hands));
    g.hip = GATE(add(thigh, v3(0.f, 0.f, -0.012f * s)), v3(0.52f, -0.06f, -0.85f), 0.135f);
    g.kneel = GATE(knee, add(ALONG(thigh, knee), ALONG(knee, ankle)), 0.100f);
    g.step = GATE(add(ankle, v3(0.f, 0.f, 0.004f * s)), v3(0.f, -0.45f, -0.89f), 0.080f);
    g.toes = GATE(add(ball, v3(0.f, 0.002f * s, 0.f)), v3(0.40f, -1.f, -0.1f), 0.038f);
#undef J
#undef GATE
#undef ALONG
    for (int d = 0; d < 2; d++) {
        Limbs *x = &g.sides[d];
        char side = d ? 'r' : 'l', n[32];
        x->clavicle = of_side(names, "clavicle", side);
        for (int i = 0; i < 3; i++) x->arm[i] = of_side(names, ARM[i], side);
        for (int i = 0; i < 4; i++) x->leg[i] = of_side(names, LEG[i], side);
        for (int i = 0; i < 5; i++) for (int k = 0; k < 3; k++) { snprintf(n, sizeof n, "%s_0%d", hand_NAMES[i], k + 1); x->fingers[i][k] = of_side(names, n, side); }
    }
    for (int i = 0; i < TRUNK_IDS; i++) g.trunk[i] = id_of(names, LINE[i]);
    // Heavy thighs lie against each other, with a slit between.
    for (size_t i = 0; i < f->pieces.n; i++) g.fat |= AT(f->pieces, i).part.is == PART_FLESH;
    for (uint32_t k = 0; k < names.n; k++) for (size_t i = 0; i < f->pieces.n; i++) if (AT(f->pieces, i).part.is == PART_OWN && AT(f->pieces, i).part.n == k) { PUSH(m, g.own, k); break; }
    SIZED(m, g.out, points.n);
    share(points.n, 64, threads, hang_some, &g);
    return g.out;
}

const char *const hang_HAND[6] = {"hand_", "thumb_", "index_", "middle_", "ring_", "pinky_"};
typedef struct { Mem *m; SharesList hang, next; Ids mine, from, near; Floats share; } Among;
static void mix_some(void *of, size_t a, size_t to) {
    Among *g = of;
    for (size_t i = a; i < to; i++) {
        Shares had = AT(g->hang, AT(g->mine, i)), out = {0};
        for (size_t k = 0; k < had.n; k++) PUSH(g->m, out, ((Share){AT(had, k).bone, AT(had, k).by * 0.5f}));
        for (uint32_t e = AT(g->from, i); e < AT(g->from, i + 1); e++) {
            Shares by = AT(g->hang, AT(g->near, e));
            float much = AT(g->share, e);
            for (size_t k = 0; k < by.n; k++) {
                Share x = {AT(by, k).bone, AT(by, k).by * much};
                size_t j = 0;
                while (j < out.n && AT(out, j).bone != x.bone) j++;
                if (j < out.n) AT(out, j).by += x.by; else PUSH(g->m, out, x);
            }
        }
        AT(g->next, i) = out;
    }
}
/// `at`: the nearer a neighbour the more it counts; an empty list, all alike. Else the two ends of an edge much shorter than those round it
/// take after far points on either side, and part.
static void among(Mem *m, SharesList hang, Tris tris, Ids mine, int rounds, V3s at, unsigned threads) {
    if (!rounds || !mine.n) return;
    Mem own[3];
    for (int i = 0; i < 3; i++) mem_open(&own[i]);
    Mem *w = &own[2];
    Among g = {.hang = hang, .mine = mine};
    Ids place_ = {0}, all = {0}, begin = {0}, fill = {0};
    SIZED(w, place_, hang.n);
    FILL(place_, UINT32_MAX);
    for (uint32_t i = 0; i < mine.n; i++) AT(place_, AT(mine, i)) = i;
    SIZED(w, begin, mine.n + 1);
    FILL(begin, 0);
#define SIDES(do_) for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) for (int z = 0; z < 2; z++) { \
        uint32_t a = AT(tris, t).v[z ? (k + 1) % 3 : k], b = AT(tris, t).v[z ? k : (k + 1) % 3], i = AT(place_, a); if (i != UINT32_MAX) { do_; } }
    SIDES((void)b; AT(begin, i + 1)++)
    for (size_t i = 0; i < mine.n; i++) AT(begin, i + 1) += AT(begin, i);
    SIZED(w, all, AT(begin, mine.n));
    SIZED(w, fill, mine.n);
    copy(fill.p, begin.p, mine.n * sizeof *fill.p);
    SIDES(AT(all, AT(fill, i)++) = b)
#undef SIDES
    PUSH(w, g.from, 0);
    for (size_t i = 0; i < mine.n; i++) {
        uint32_t a = AT(begin, i), z = AT(begin, i + 1);
        for (uint32_t e = a + 1; e < z; e++) { uint32_t x = AT(all, e), k = e; while (k > a && AT(all, k - 1) > x) { AT(all, k) = AT(all, k - 1); k--; } AT(all, k) = x; }
        float sum = -0.f;
        size_t first = g.near.n;
        for (uint32_t e = a; e < z; e++) if (e == a || AT(all, e) != AT(all, e - 1)) {
            float x = at.n ? 1.f / mostf(len(sub(AT(at, AT(mine, i)), AT(at, AT(all, e)))), 1e-5f) : 1.f;
            PUSH(w, g.near, AT(all, e));
            PUSH(w, g.share, x);
            sum += x;
        }
        for (size_t e = first; e < g.share.n; e++) AT(g.share, e) = AT(g.share, e) * 0.5f / sum;
        PUSH(w, g.from, (uint32_t)g.near.n);
    }
    SIZED(w, g.next, mine.n);
    for (int t = 0; t < rounds; t++) {
        // What the round before last was read off is not needed any more; the last is the caller's.
        Mem *room = &own[t % 2];
        mem_close(room);
        mem_open(room);
        g.m = t == rounds - 1 ? m : room;
        share(mine.n, 128, threads, mix_some, &g);
        for (size_t i = 0; i < mine.n; i++) AT(hang, AT(mine, i)) = AT(g.next, i);
    }
    for (int i = 0; i < 3; i++) mem_close(&own[i]);
}
/// What holds the skin of some bones, evened out over it from point to point, which no gap between two fingers lets through: so a web stretches
/// between them and is not torn, nor a heavy body's armpit.
void hang_even(Mem *m, SharesList hang, Tris tris, Words names, const char *const *bones, size_t many, int rounds, unsigned threads) {
    Mem own;
    mem_open(&own);
    Flags of = {0};
    Ids mine = {0};
    for (size_t i = 0; i < names.n; i++) { bool x = false; for (size_t k = 0; k < many; k++) x |= !strncmp(AT(names, i), bones[k], strlen(bones[k])); PUSH(&own, of, x); }
    for (uint32_t v = 0; v < hang.n; v++) {
        Shares w = AT(hang, v);
        float sum = -0.f;
        for (size_t k = 0; k < w.n; k++) if (AT(of, AT(w, k).bone)) sum += AT(w, k).by;
        if (sum > 0.03f) PUSH(&own, mine, v);
    }
    among(m, hang, tris, mine, rounds, (V3s){0}, threads);
    mem_close(&own);
}
/// The same round some places, how far round each and how wide it runs over in metres: in an armpit and a groin what is of the limb and what
/// is of the trunk lie side by side, and one face between them would take all of a swing.
void hang_run_over(Mem *m, SharesList hang, V3s at, Tris tris, const HangRound *round, size_t n, unsigned threads) {
    for (size_t i = 0; i < n; i++) {
        const HangRound *c = &round[i];
        Mem own;
        mem_open(&own);
        Ids mine = {0};
        float sum = 0.f, many = 0.f;
        for (uint32_t v = 0; v < at.n; v++) if (len(sub(AT(at, v), c->at)) < c->r) PUSH(&own, mine, v);
        for (size_t t = 0; t < tris.n; t++) { V3 a = AT(at, AT(tris, t).v[0]); if (len(sub(a, c->at)) < c->r) { sum += len(sub(a, AT(at, AT(tris, t).v[1]))); many += 1.f; } }
        // Each round it runs on by half an edge; of a body made to be baked nothing is moved.
        float x = c->wide * many / mostf(sum, 1e-6f);
        among(m, hang, tris, mine, (int)place((double)leastf(roundf(4.f * (x * x)), 48.f)), at, threads);
        mem_close(&own);
    }
}
