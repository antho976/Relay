// A wing: its arm, and over and under that the rows of its feathers. Each feather is stiff and hangs on the one or two bones of feathers it is
// nearest to, whose turns are never far apart, so that a wing may shut as far as a real one and no feather is bent or torn: they slide one over another.
#include "bird/work.h"

/// Where along the wing a feather is rooted: 0 to 3 over the hand from its end to the wrist, on to 4 at the wrist, 4 to 6 over the forearm to the elbow, to 7 over the arm.
typedef struct { V3 at; float turn, long_, lead; } Root;
typedef struct { Mem *m; const BirdPlan *p; WingBoneAt b[BIRD_WING]; uint16_t ids[BIRD_WING]; float step; } Laying;
/// How long the flight feathers are there.
static float longest(const BirdPlan *p, float q) {
    const BirdKind *k = &p->k;
    if (q <= 3.f) {
        // A sharp wing's first feather is its longest; of a round one it is the third or fourth, and the first is short.
        const float t = q / 3.f, best = .34f * (1.f - k->wing.point), d = t - best;
        const float round_ = 1.f - (d < 0.f ? 2.1f * d * d / mostf(best, .05f) * (1.f - k->wing.point) : 0.f) - (k->wing.sec < k->wing.prim ? (1.f - k->wing.sec / k->wing.prim) : 0.f) * .92f * (d > 0.f ? powf(d / (1.f - best), 1.15f) : 0.f);
        return k->wing.prim * round_;
    }
    const float t = withinf((q - 4.f) / 3.f, 0.f, 1.f);
    return k->wing.sec * (1.f + .04f * sinf(t * 4.f)) * (1.f - .30f * ease((t - .72f) / .28f));
}
static Root root_at(const Laying *l, float q) {
    const WingBoneAt *b = l->b;
    const BirdKind *k = &l->p->k;
    Root o;
    if (q <= 3.f) o.at = lerp(b[BW_P1].at, b[BW_P4].at, q / 3.f), o.turn = b[BW_P1].turn + (b[BW_P4].turn - b[BW_P1].turn) * powf(q / 3.f, .92f);
    else if (q <= 4.f) o.at = b[BW_P4].at, o.turn = b[BW_P4].turn + (b[BW_S1].turn - b[BW_P4].turn) * (q - 3.f);
    else if (q <= 6.f) o.at = lerp(b[BW_S1].at, b[BW_S3].at, (q - 4.f) / 2.f), o.turn = b[BW_S1].turn + (b[BW_S3].turn - b[BW_S1].turn) * (q - 4.f) / 2.f;
    else o.at = lerp(b[BW_S3].at, b[BW_ARM].at, .62f * (q - 6.f)), o.turn = b[BW_S3].turn + (b[BW_T].turn - b[BW_S3].turn) * (q - 6.f);
    o.long_ = longest(l->p, q);
    // How far it is from there to the wing's edge before it: over the hand a little, from the wrist on to the line from there to the shoulder.
    const WingFrame *f = &l->p->wing;
    const V3 back = bird_wing_way(f, o.turn), a = b[BW_HAND].at, d = sub(b[BW_ARM].at, a), e = sub(o.at, a);
    const float dx = dot(d, f->out), dy = dot(d, f->back), ex = dot(e, f->out), ey = dot(e, f->back), wx = dot(back, f->out), wy = dot(back, f->back), det = wx * dy - wy * dx;
    const float far = q > 3.5f && fabsf(det) > 1e-6f ? (ex * dy - ey * dx) / det : 0.f;
    o.lead = mostf(far, 0.f) + .16f * k->wing.hand * ease((q + 1.f) / 3.f) + .012f;
    return o;
}
/// The bones that hold what is rooted there: `end` how much of it goes with a feather's outer part.
static Shares held(Mem *m, const Laying *l, float q, float end) {
    Shares o = {0};
    int a, b;
    float t;
    if (q < 3.f) a = BW_P1 + (int)q, b = a + 1, t = q - floorf(q);
    else if (q < 4.f) a = q < 3.5f ? BW_P4 : BW_S1, b = a, t = 0.f;
    else if (q < 6.f) a = BW_S1 + (int)(q - 4.f), b = a + 1, t = q - floorf(q);
    else a = BW_S3, b = BW_T, t = ease(withinf(q - 6.f, 0.f, 1.f));
    for (int k = 0; k < 2; k++) {
        const int bone = k ? b : a;
        const float by = (k ? t : 1.f - t);
        if (by <= .004f || (k && b == a)) continue;
        const bool outer = bone >= BW_P1 && bone <= BW_P4;
        if (!outer || end < .996f) PUSH(m, o, (Share){l->ids[bone], by * (outer ? 1.f - end : 1.f)});
        if (outer && end > .004f) PUSH(m, o, (Share){l->ids[bone + 4], by * end});
    }
    return o;
}
/// How thick the arm in its small feathers is, over or under, so far back from the wing's edge.
static float swell(const Laying *l, const Root *r, float back, bool under) {
    const float c = r->lead + .34f * r->long_, x = withinf(back / c, 0.f, 1.f), most_ = .042f + .10f * r->lead;
    return (under ? -.55f : 1.f) * most_ * 2.6f * powf(mostf(x, 0.f), .5f) * powf(1.f - x, 1.4f) * withinf(l->p->k.wing.vane / .16f, .7f, 1.2f);
}
static void put(Laying *l, const Quill *q, float at, BirdPart *to, bool bends) {
    const size_t had = to->skin.at.n;
    Floats v = {0};
    quill_put(l->m, q, to, &v);
    Shares same = held(l->m, l, at, 0.f);
    for (size_t i = had; i < to->skin.at.n; i++) PUSH(l->m, to->hang, bends ? held(l->m, l, at, ease((AT(v, i - had) - .30f) / .55f)) : same);
}
static size_t rows_of(float *v, size_t n, float round_) {
    // Close together at the end, where it is round.
    for (size_t i = 0; i < n; i++) { const float t = (float)i / (float)(n - 1); v[i] = 1.f - powf(1.f - t, 1.f + .9f * round_); }
    return n;
}
void bird_wing(Mem *m, const BirdPlan *p, const SkelBones *bones, float fine, uint32_t seed, BirdPart *flight, BirdPart *arm) {
    const BirdKind *k = &p->k;
    const WingFrame *f = &p->wing;
    Laying l = {.m = m, .p = p, .step = .0021f};
    bird_wing_at(p, f, p->shoulder, bird_OPEN, bird_SPREAD, l.b);
    for (int i = 0; i < BIRD_WING; i++) { char name[24]; snprintf(name, sizeof name, "%s_l", bird_WING[i]); l.ids[i] = bird_id(bones, name); }
    // ---- the flight feathers, each a little over the one outside it
    const uint32_t many = k->wing.many, elbow = 3, all = BIRD_PRIMS + many + elbow;
    for (uint32_t i = 0; i < all; i++) {
        const float q = i < BIRD_PRIMS ? 3.f * (float)i / (float)(BIRD_PRIMS - 1) : i < BIRD_PRIMS + many ? 4.f + 2.f * ((float)(i - BIRD_PRIMS) + .35f) / (float)many : 6.f + .9f * ((float)(i - BIRD_PRIMS - many) + .6f) / (float)elbow;
        const Root r = root_at(&l, q);
        const bool prim = q <= 3.f;
        const float own = bird_luck(seed, i, 1), long_ = r.long_ * (1.f + .03f * (own - .5f)), t = q / 3.f, sharp = prim ? 1.f - t : 0.f;
        const V3 way = bird_wing_way(f, r.turn + 1.2f * (bird_luck(seed, i, 2) - .5f));
        Quill x = {.wide = k->wing.vane * (prim ? .74f + .30f * t : 1.10f), .lead = prim ? .25f + .13f * t : .40f, .thick = .0052f * (prim ? 1.f : .8f), .blunt = prim ? .52f - .30f * k->wing.point * sharp : .85f, .arch = .055f,
            .zone = prim ? ZONE_PRIM : ZONE_SECOND, .own = own, .long_ = long_, .under = true};
        x.rows = rows_of(x.v, (size_t)withinf(roundf(8.f * fine), 5.f, (float)QUILL_ROWS), x.blunt);
        const float lift = l.step * (float)i - .010f, tilt = .06f;
        for (size_t j = 0; j < x.rows; j++) {
            // Bent a little back in the wing's plane and down out of it, as a blade under its own weight.
            const float v = x.v[j], sweep = prim ? .035f + .05f * k->wing.point * sharp : .05f;
            const V3 back = bird_wing_way(f, r.turn + 90.f), on = add(mul(way, v * long_), add(mul(back, sweep * long_ * v * v), mul(f->over, lift - .035f * long_ * v * v)));
            x.at[j] = add(r.at, on);
            const V3 along = unit(add(way, add(mul(back, 2.f * sweep * v), mul(f->over, -.07f * v))));
            x.up[j] = unit(add(f->over, mul(back, tilt)));
            x.side[j] = unit(cross(x.up[j], along));
            x.up[j] = unit(cross(along, x.side[j]));
        }
        put(&l, &x, q, flight, prim);
    }
    // ---- the rows over their roots, the long ones first, each under the next one before it; and under the wing
    typedef struct { float from, share, wide, high; int many; BirdZone zone; bool under; } Row;
    static const Row ROWS[] = {{.10f, .46f, .74f, 0.f, 22, ZONE_COVERT, false}, {.40f, .29f, .60f, 1.f, 24, ZONE_COVERT, false}, {.62f, .20f, .50f, 2.f, 26, ZONE_LESSER, false}, {.80f, .155f, .44f, 3.f, 28, ZONE_LESSER, false}, {1.10f, .16f, .42f, 4.f, 30, ZONE_LESSER, false},
        {.10f, .44f, .74f, 0.f, 20, ZONE_UNDER, true}, {.42f, .28f, .60f, 1.f, 22, ZONE_UNDER, true}, {.70f, .19f, .50f, 2.f, 24, ZONE_UNDER, true}, {1.08f, .17f, .44f, 3.f, 26, ZONE_UNDER, true}};
    for (size_t r = 0; r < sizeof ROWS / sizeof *ROWS; r++) {
        const Row *w = &ROWS[r];
        const uint32_t n = (uint32_t)withinf(roundf((float)w->many * (.55f + .45f * fine)), 8.f, 40.f);
        for (uint32_t i = 0; i < n; i++) {
            const uint32_t id = 200u + (uint32_t)r * 64u + i;
            const float t = ((float)i + .3f + .3f * bird_luck(seed, id, 1)) / (float)n;
            // Over the hand, the wrist and the arm as long as each is, not as its bones are numbered.
            const float hand = k->wing.hand / (k->wing.hand + k->wing.fore + .6f * k->wing.upper), fore = k->wing.fore / (k->wing.hand + k->wing.fore + .6f * k->wing.upper);
            const float q = t < hand ? 3.f * t / hand : t < hand + fore ? 4.f + 2.f * (t - hand) / fore : 6.f + (t - hand - fore) / mostf(1.f - hand - fore, 1e-3f);
            const Root at = root_at(&l, q);
            // Those of the hand are shorter beside their feathers, or they would hide how these part.
            const float own = bird_luck(seed, id, 2), base = leastf(at.long_, k->wing.sec * 1.05f), long_ = base * w->share * (q < 3.f ? .80f + .06f * q : 1.f) * (.94f + .12f * own);
            const V3 way = bird_wing_way(f, at.turn + (q < 3.f ? 6.f : 0.f) + 5.f * (bird_luck(seed, id, 3) - .5f)), start = sub(at.at, mul(bird_wing_way(f, at.turn), at.lead * w->from));
            Quill x = {.wide = k->wing.vane * w->wide * (q < 3.f ? .62f + .10f * q : 1.f), .lead = .46f, .thick = .0030f, .blunt = .95f, .arch = .10f, .zone = w->zone, .own = own, .long_ = long_, .soft = true};
            x.rows = rows_of(x.v, (size_t)withinf(roundf(4.f * fine), 4.f, 6.f), .8f);
            const float s = w->under ? -1.f : 1.f, lift = s * (.010f + .0045f * w->high) + (w->under ? 0.f : l.step * 26.f * withinf(q / 7.f, 0.f, 1.f)) - .008f;
            V3 on[QUILL_ROWS];
            for (size_t j = 0; j < x.rows; j++) {
                const V3 flat = add(start, mul(way, x.v[j] * long_));
                const float back = at.lead * (1.f - w->from) + x.v[j] * long_;
                on[j] = add(flat, mul(f->over, lift + swell(&l, &at, back, w->under) + (w->from > .9f ? (w->under ? .5f : -.4f) * .03f * (1.f - x.v[j]) : 0.f)));
            }
            for (size_t j = 0; j < x.rows; j++) {
                const V3 along = unit(sub(on[j + 1 < x.rows ? j + 1 : j], on[j ? j - 1 : 0])), over = mul(f->over, s);
                x.at[j] = on[j], x.side[j] = unit(cross(over, along)), x.up[j] = unit(cross(along, x.side[j]));
            }
            put(&l, &x, q, arm, false);
        }
    }
    // ---- round the wing's edge before it, from under the arm over it, short and close: they shut what is between the rows above and below
    const uint32_t round_ = (uint32_t)withinf(roundf(30.f * (.55f + .45f * fine)), 14.f, 40.f);
    for (uint32_t i = 0; i < round_; i++) {
        const float t = ((float)i + .5f) / (float)round_, whole = k->wing.hand + k->wing.fore + .8f * k->wing.upper, hand = k->wing.hand / whole, fore = k->wing.fore / whole;
        const float q = t < hand ? 3.f * t / hand : t < hand + fore ? 4.f + 2.f * (t - hand) / fore : 6.f + 1.25f * (t - hand - fore) / mostf(1.f - hand - fore, 1e-3f), own = bird_luck(seed, 1000 + i, 1);
        const Root at = root_at(&l, leastf(q, 7.f));
        const V3 way = bird_wing_way(f, at.turn), start = add(sub(at.at, mul(way, at.lead * 1.f)), mul(f->out, q > 7.f ? -(q - 7.f) * .30f * k->wing.upper : 0.f));
        const float top = .014f + l.step * 26.f * withinf(q / 7.f, 0.f, 1.f), under = -.022f, mid = .5f * (top + under), r = .5f * (top - under), long_ = .16f * k->wing.sec * (.9f + .2f * own) * (.55f + .45f * ease(q / 1.4f));
        Quill x = {.wide = mostf(k->wing.vane * .42f, 2.9f * whole / (float)round_), .lead = .5f, .thick = .0030f, .blunt = .95f, .arch = .10f, .zone = ZONE_LESSER, .own = own, .long_ = long_ * 2.f, .rows = 7, .soft = true, .rolled = true};
        static const float V[7] = {.20f, .32f, .42f, .52f, .70f, .90f, 1.f}, TURN[4] = {-85.f, -35.f, 20.f, 75.f};
        for (size_t j = 0; j < 7; j++) {
            const float a = to_radians(j < 4 ? TURN[j] : 90.f), back = j < 4 ? 0.f : (V[j] - .52f) / .48f * long_;
            x.v[j] = V[j];
            x.at[j] = add(start, add(mul(way, back - .95f * r * cosf(a)), mul(f->over, mid + (r + .004f) * sinf(a) - .10f * back)));
            x.up[j] = add(mul(way, -cosf(a)), mul(f->over, sinf(a)));
        }
        for (size_t j = 0; j < 7; j++) { const V3 along = unit(sub(x.at[j < 6 ? j + 1 : 6], x.at[j ? j - 1 : 0])); x.side[j] = unit(cross(x.up[j], along)), x.up[j] = unit(cross(along, x.side[j])); }
        if (q > 6.55f) break;
        if (q > 3.2f) { put(&l, &x, leastf(q, 7.f), arm, false); continue; }
        // Those of the hand, which is before all else when the wing is shut, go with it and not with the feathers: these turn under them, and would open them like a comb.
        const size_t had = arm->skin.at.n;
        Floats v = {0};
        quill_put(m, &x, arm, &v);
        Shares on = {0};
        PUSH(m, on, (Share){l.ids[BW_HAND], 1.f});
        for (size_t j = had; j < arm->skin.at.n; j++) PUSH(m, arm->hang, on);
    }
    // ---- the thumb's three, on the hand itself
    for (uint32_t i = 0; i < 3; i++) {
        const float long_ = k->wing.sec * (.34f - .05f * (float)i);
        const V3 way = bird_wing_way(f, bird_OPEN[2] + 6.f + 7.f * (float)i), at = add(l.b[BW_HAND].at, add(mul(bird_wing_way(f, bird_OPEN[2]), .10f * k->wing.hand), mul(f->back, -.020f + .006f * (float)i)));
        Quill x = {.wide = k->wing.vane * .46f, .lead = .32f, .thick = .0030f, .blunt = .6f, .arch = .08f, .zone = ZONE_COVERT, .own = bird_luck(seed, 900 + i, 1), .long_ = long_};
        x.rows = rows_of(x.v, 5, .6f);
        for (size_t j = 0; j < x.rows; j++) {
            x.at[j] = add(at, add(mul(way, x.v[j] * long_), mul(f->over, .040f - .003f * (float)i - .012f * x.v[j])));
            x.side[j] = unit(cross(f->over, way)), x.up[j] = f->over;
        }
        const size_t had = arm->skin.at.n;
        Floats v = {0};
        quill_put(m, &x, arm, &v);
        Shares on = {0};
        PUSH(m, on, (Share){l.ids[BW_HAND], 1.f});
        for (size_t j = had; j < arm->skin.at.n; j++) PUSH(m, arm->hang, on);
    }
    // ---- what is under all of them: arm, forearm and hand, each stiff
    static const int ON[3] = {BW_ARM, BW_FORE, BW_HAND};
    const V3 ends[4] = {l.b[BW_ARM].at, l.b[BW_FORE].at, l.b[BW_HAND].at, l.b[BW_P1].at};
    static const float THICK[3][2] = {{.052f, .036f}, {.036f, .024f}, {.024f, .010f}};
    for (int i = 0; i < 3; i++) {
        TubeRings g = {0};
        for (int j = 0; j <= 4; j++) {
            // The arm starts within the shoulder, broad and flat, or one would look into the wing from before it.
            const float t = i ? (float)j / 4.f : -.22f + 1.22f * (float)j / 4.f, w = (THICK[i][0] + (THICK[i][1] - THICK[i][0]) * t) * (j == 0 || j == 4 ? .55f : 1.f), flat = i ? 1.f : 2.0f - 1.0f * mostf(t, 0.f);
            PUSH(m, g, (TubeRing){add(lerp(ends[i], ends[i + 1], t), mul(f->back, -.35f * w * (flat - 1.f))), w * flat, w * (.80f + .62f * (flat - 1.f)), w * (.66f + .30f * (flat - 1.f))});
        }
        const size_t had = arm->skin.at.n;
        bird_tube(m, &arm->skin, g, f->over, 7);
        Shares on = {0};
        PUSH(m, on, (Share){l.ids[ON[i]], 1.f});
        for (size_t j = had; j < arm->skin.at.n; j++) { PUSH(m, arm->hang, on); PUSH(m, arm->still, (Six){{.4f, .62f, (float)ZONE_LESSER, .5f, .1f, .05f}}); PUSH(m, arm->up, v3(0.f, 0.f, 0.f)); }
    }
}
