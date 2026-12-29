#include <stdlib.h>
#include "human/make.h"
#include "human/lines.h"

LimbAxis muscle_axis(V3 a, V3 b, V3 c, V3 out) {
    LimbAxis x = {.a = a, .b = b, .c = c};
    for (int i = 0; i < 2; i++) {
        V3 d = unit(i ? sub(c, b) : sub(b, a)), o = unit(sub(out, mul(d, dot(out, d))));
        x.front[i] = cross(d, o);
        x.out[i] = o;
    }
    return x;
}
V3 muscle_at(const LimbAxis *x, float t) { return t < 1.f ? add(x->a, mul(sub(x->b, x->a), t)) : lerp(x->b, x->c, t - 1.f); }
V3 muscle_way(const LimbAxis *x, float t, float degrees) {
    // Turned over from one bone's way to the other's about the joint.
    float k = withinf((t - 0.9f) / 0.2f, 0.f, 1.f), r = to_radians(degrees), s = sinf(r), c = cosf(r);
    return unit(add(mul(lerp(x->front[0], x->front[1], k), c), mul(lerp(x->out[0], x->out[1], k), s)));
}
/// How far along the way out the skin is.
bool muscle_skin(const FleshField *f, V3 from, V3 way, float most_, float *out) {
    float far = 0.f, last = 0.f;
    while (far < most_) {
        float d = flesh_at(f, add(from, mul(way, far)));
        if (d >= 0.f) {
            // The field says too much inside, where what is raised on the skin is felt: a step can go past it.
            float a = last, b = far;
            for (int i = 0; i < 12; i++) { float m = (a + b) / 2.f; if (flesh_at(f, add(from, mul(way, m))) < 0.f) a = m; else b = m; }
            *out = b;
            return true;
        }
        last = far;
        far += mostf(-d * 0.6f, 0.0008f);
    }
    return false;
}

enum { N = 13 };
typedef struct { bool is; V3 at, way; float wide, high, deep; } Knot;
typedef struct { const FleshStrand *s; BodyPart part; } Laid;
LIST(Laid, LaidList);
typedef struct { const LimbAxis *ax; float size[2], s, y, top; } Place;
typedef struct { BodyMake *m; const FleshField *f; float s, soft; LaidList laid; } Laying;
static void put(Laying *w, const MuscleLine *line, float high, PartIs part, const Place *p, float most_) {
    if (fabsf(high) < 2e-4f) return;
    Knot knots[N] = {{0}};
    bool good[N];
    for (int i = 0; i < N; i++) {
        float row[4], size, deep;
        strand_curve(&line->at[0][0], line->n, 4, (float)i / (float)(N - 1), row);
        V3 from, way;
        if (p->ax) {
            from = muscle_at(p->ax, row[0]);
            way = muscle_way(p->ax, row[0], row[1]);
            size = p->size[row[0] > 1.f];
        } else {
            float r = to_radians(row[1]);
            from = v3(0.004f * p->s, p->y, p->top - row[0] * p->s);
            way = v3(sinf(r), -cosf(r), 0.f);
            size = p->s;
        }
        if (!muscle_skin(w->f, from, way, most_, &deep)) continue;
        // On the left half only: the other is its mirror.
        V3 at = add(from, mul(way, deep));
        if (at.c[0] > -0.002f * w->s) knots[i] = (Knot){true, at, way, row[2] * 0.00114f * size, high * withinf(row[3], 0.f, 1.15f), deep};
    }
    // One that found the skin of something else on its way out is left out: its neighbours say about how far that is.
    for (int i = 0; i < N; i++) {
        bool a = i && knots[i - 1].is, b = i + 1 < N && knots[i + 1].is;
        good[i] = knots[i].is && (a || b);
        if (!good[i]) continue;
        float say = a && b ? (knots[i - 1].deep + knots[i + 1].deep) / 2.f : a ? knots[i - 1].deep : knots[i + 1].deep;
        good[i] = fabsf(knots[i].deep - say) < 0.012f * w->s + 0.12f * say;
    }
    // Where some of it is missing it runs out before that, as it does at its own ends.
    StrandLine all = {0};
    for (int i = 0; i < N; i++) {
        if (!good[i]) continue;
        int gap = N;
        for (int j = 0; j < N; j++) if (!good[j] && abs(i - j) < gap) gap = abs(i - j);
        const Knot *k = &knots[i];
        PUSH(w->m->m, all, (StrandAt){k->at, k->way, k->wide, k->high * (gap == 1 ? 0.f : gap == 2 ? 0.65f : 1.f), k->deep});
    }
    if (all.n > 3) PUSH(w->m->m, w->laid, (Laid){strand_new(w->m->m, all, w->soft), part_of(part)});
}
void muscle_lay(BodyMake *m, const HumanRecipe *h, SkelBones b, const MuscleBuild *k) {
    if (m->joins) return;
    // The other side's limbs are not what a place on this one lies under.
    Fleshes some = {0};
    for (size_t i = 0; i < m->pieces.n; i++) {
        const Flesh *p = &AT(m->pieces, i);
        if (!((p->part.is == PART_ARM || p->part.is == PART_LEG) && flesh_left_out(p))) PUSH(m->m, some, *p);
    }
    FleshField f = flesh_field(m->m, some, m->threads);
    float s = k->s, bone_ = (1.f - 0.85f * k->heavy), young = (1.f - 0.45f * k->young), lean = (1.f + 0.6f * k->lean);
    Laying w = {m, &f, s, 1.5f + 0.5f * k->heavy + 0.4f * k->young, {0}};
#define MUSCLE(mm) ((mm) * 0.001f * s * k->cut)
#define BONE(mm) ((mm) * 0.001f * s * k->bone * bone_ * young * lean)
    if (human_has(h, "arms")) {
        LimbAxis ax = muscle_axis(body_bone(b, "upperarm_l"), body_bone(b, "lowerarm_l"), body_bone(b, "hand_l"), v3(HALF_ROOT, 0.f, HALF_ROOT));
        Place p = {.ax = &ax, .size = {len(sub(ax.b, ax.a)) / 0.28f * 0.4f + s * 0.6f, len(sub(ax.c, ax.b)) / 0.26f * 0.4f + s * 0.6f}};
        for (int i = 0; i < 17; i++) put(&w, &muscle_ARM[i], MUSCLE(muscle_ARM[i].high), PART_ARM, &p, 0.14f * s);
    }
    LimbAxis ax = muscle_axis(body_bone(b, "thigh_l"), body_bone(b, "calf_l"), body_bone(b, "foot_l"), v3(1.f, 0.f, 0.f));
    Place p = {.ax = &ax, .size = {len(sub(ax.b, ax.a)) / 0.42f * 0.3f + s * 0.7f, len(sub(ax.c, ax.b)) / 0.42f * 0.3f + s * 0.7f}};
    if (!human_lacks(h, "legs")) for (int i = 0; i < 27; i++) {
        // The knee's are bone.
        float high = muscle_LEG[i].high;
        high = i >= 9 && i < 16 ? BONE(high) : i == 26 ? high * 0.001f * s * (0.7f + 0.5f * k->heavy) : MUSCLE(high);
        put(&w, &muscle_LEG[i], high, PART_LEG, &p, 0.17f * s);
    }
    if (!human_lacks(h, "trunk")) {
        Place t = {.s = s, .y = body_bone(b, "spine_03").c[1], .top = body_bone(b, "neck_01").c[2]};
        for (int i = 0; i < 18; i++) put(&w, &TRUNK[i], MUSCLE(TRUNK[i].high) * (i < 3 ? mostf(1.f - k->breast * 0.8f, 0.f) : 1.f), PART_TRUNK, &t, 0.30f * s);
        // The furrow is there on anyone, deeper by what lies beside it.
        for (int i = 0; i < 7; i++) put(&w, &BONES[i], i == 5 ? BONES[i].high * 0.001f * s * (0.55f + 0.45f * k->cut) : BONE(BONES[i].high), PART_TRUNK, &t, 0.30f * s);
    }
    for (size_t i = 0; i < w.laid.n; i++) {
        m->part = AT(w.laid, i).part;
        body_put(m, as_strand(AT(w.laid, i).s), flesh_does(FLESH_RAISE, 1.f), true);
    }
}
