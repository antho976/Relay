// What a garment hangs on: src/rig/dress.rs in C. It takes the weights of what is under it, a sleeve's of the arm's and the rest's of all but
// the arms, or a coat would follow the hands that hang beside it. Close to what is under it it keeps them, for two sheets with the same
// weights cannot go through each other; the further off it hangs the more they are evened out.
#include "dress/in.h"
#include "human/grow.h"

// How far off what is under it a cloth starts to hang by itself, and where it does so wholly.
#define NEAR 0.012f
#define FAR 0.09f
// As far along the cloth from an armhole, on the side of the body and on the arm, its points go less by what they lie on, and from a fork.
static const float HOLE[3] = {0.12f, 0.05f, 0.13f};
// So far from its armhole a sleeve has nothing of the side in it, nor the side of the sleeve; so far down its own leg the cloth at a fork goes by the other too.
#define APART 0.14f
#define FORK 0.26f
#define SNUG 0.12f                                           // the same of a suit in one piece, drawn tight on both legs
enum { TURNS = 16, POSES = 256 };                            // how often at most a garment's weights are tried in the poses a body takes; and room for those
#define TORN 0.015f                                          // a thread drawn out by more than this in a pose, metres on a grown body, is a tear
#define THREAD 0.014f                                        // how long a thread is, metres on a grown body, that all of these numbers of turns and rings go by
#define TRACE 0.02f                                          // less than this of a bone is what evening out left of it far from where it holds the cloth
#define CLEAR 0.004f                                         // two layers of cloth keep this far apart in every pose, unless they lay closer

static uint32_t top_of(Ids up, uint32_t v) { while (AT(up, v) != v) { up.p[v] = AT(up, up.p[v]); v = up.p[v]; } return v; }
typedef struct { float lo, hi; double sum; } Reach;
LIST(Reach, Reaches);
/// Of cloth round two legs, which of them each point goes round (1 or -1), below where the two part; 0 above.
static Floats legs(Mem *m, const IdsList *near, V3s pts, float mid) {
    // From the lowest up, joined to what it is sewn to, until a piece goes from the one leg to the other.
    Keyeds order = {0}, spare = {0};
    Ids up = {0}, mine = {0};
    Reaches has = {0};                                        // of each piece: how far it goes to either side, and the sum of its points
    Flags done = {0};
    SIZED(m, order, pts.n);
    SIZED(m, up, pts.n);
    SIZED(m, has, pts.n);
    ZEROES(m, done, pts.n);
    for (size_t i = 0; i < pts.n; i++) { float x = pts.p[i].c[0] - mid; order.p[i] = (Keyed){rank_key(pts.p[i].c[2]), (uint32_t)i}; up.p[i] = (uint32_t)i; has.p[i] = (Reach){x, x, (double)x}; }
    sort_keyed(m, &order, &spare, 1);
    for (size_t k = 0; k < order.n; k++) {
        uint32_t v = order.p[k].v;
        const Ids *l = &AT(*near, v);
        mine.n = 0;
        for (size_t i = 0; i < l->n; i++) if (AT(done, l->p[i])) PUSH(m, mine, top_of(up, l->p[i]));
        Reach all = AT(has, v);
        bool left = false, right = false;
        for (size_t i = 0; i < mine.n; i++) { Reach r = AT(has, mine.p[i]); all.lo = leastf(all.lo, r.lo); all.hi = mostf(all.hi, r.hi); left |= r.sum > 0.; right |= r.sum < 0.; }
        if (all.lo < -0.04f && all.hi > 0.04f && left && right) break;
        AT(done, v) = 1;
        for (size_t i = 0; i < mine.n; i++) {
            uint32_t r = top_of(up, mine.p[i]), t = top_of(up, v);
            if (r == t) continue;
            Reach a = AT(has, r), b = AT(has, t);
            AT(up, r) = t;
            AT(has, t) = (Reach){leastf(a.lo, b.lo), mostf(a.hi, b.hi), a.sum + b.sum};
        }
    }
    Floats o = {0};
    SIZED(m, o, pts.n);
    for (size_t v = 0; v < pts.n; v++) o.p[v] = !done.p[v] ? 0.f : AT(has, top_of(up, (uint32_t)v)).sum >= 0. ? 1.f : -1.f;
    return o;
}

typedef struct { const IdsList *near; V3s at; Floats far, next; float wide; } Along;
static void along_some(void *of, size_t from, size_t to) {
    Along *a = of;
    for (size_t v = from; v < to; v++) {
        float s = AT(a->far, v);
        const Ids *n = &AT(*a->near, v);
        for (size_t k = 0; k < n->n; k++) { float d = AT(a->far, n->p[k]); if (d < a->wide) s = leastf(s, d + len(sub(AT(a->at, v), AT(a->at, n->p[k])))); }
        AT(a->next, v) = s;
    }
}
/// How far along the cloth each point is from any of these, up to a little over `wide`.
static Floats along(Mem *m, V3s at, const IdsList *near, Flags from, float wide_, unsigned threads) {
    Along a = {.near = near, .at = at, .wide = wide_};
    SIZED(m, a.far, from.n);
    SIZED(m, a.next, from.n);
    for (size_t v = 0; v < from.n; v++) a.far.p[v] = from.p[v] ? 0.f : FLT_MAX;
    for (int k = 0; k < 90; k++) {
        share(from.n, 512, threads, along_some, &a);
        bool same = true;
        for (size_t v = 0; v < from.n && same; v++) same = a.next.p[v] == a.far.p[v];
        if (same) break;
        Floats x = a.far; a.far = a.next; a.next = x;
    }
    return a.far;
}

static float share_in(const Shares *w, uint16_t b) { for (size_t i = 0; i < w->n; i++) if (w->p[i].bone == b) return w->p[i].by; return 0.f; }
static float jump(const Shares *a, const Shares *b) {
    float s = mostf(shares_sum(a), 1e-9f), t = mostf(shares_sum(b), 1e-9f), o = -0.f;
    for (size_t i = 0; i < a->n; i++) o += mostf(a->p[i].by / s - share_in(b, a->p[i].bone) / t, 0.f);
    return o;
}
/// How far each point is from where what is under it goes over from one limb to the next at once, along the cloth, up to a little over `wide`.
static Floats from_hole(Mem *m, const DressSewn *sewn, const IdsList *near, const SharesList *own, float wide_, unsigned threads) {
    Flags from = {0};
    ZEROES(m, from, near->n);
    for (size_t v = 0; v < near->n; v++) {
        const Ids *l = &near->p[v];
        for (size_t k = 0; k < l->n && !from.p[v]; k++) from.p[v] = AT(sewn->arm, l->p[k]) != AT(sewn->arm, v) || jump(&AT(*own, v), &AT(*own, l->p[k])) > 0.4f;
    }
    return along(m, sewn->at, near, from, wide_, threads);
}

/// From leg to leg along the cloth: what hangs at a fork goes half by each, and less by the other the farther down its own it is.
static SharesList laid(Mem *m, const DressSewn *sewn, const IdsList *near, SharesList own, Floats far, float wide_) {
    // The fork's own points, each with the mean of those a hand's width round it on it; the rest go by the nearest of them.
    Ids on = {0}, from = {0};
    SIZED(m, from, far.n);
    FILL(from, NO_POINT);
    for (size_t v = 0; v < far.n; v++) if (far.p[v] == 0.f) { from.p[v] = (uint32_t)on.n; PUSH(m, on, (uint32_t)v); }
    if (!on.n) return own;
    SharesList mid = {0};
    ZEROES(m, mid, on.n);
    for (size_t k = 0; k < on.n; k++) {
        Shares *o = &mid.p[k];
        for (size_t i = 0; i < on.n; i++) {
            if (!(len(sub(AT(sewn->at, on.p[i]), AT(sewn->at, on.p[k]))) < 0.03f)) continue;
            const Shares *w = &AT(own, on.p[i]);
            float s = mostf(shares_sum(w), 1e-9f);
            for (size_t x = 0; x < w->n; x++) share_more(m, o, w->p[x].bone, w->p[x].by / s);
        }
        float s = mostf(shares_sum(o), 1e-9f);
        for (size_t x = 0; x < o->n; x++) o->p[x].by /= s;
    }
    Keyeds order = {0}, spare = {0};
    for (size_t v = 0; v < far.n; v++) if (far.p[v] < wide_) PUSH(m, order, (Keyed){rank_key(far.p[v]), (uint32_t)v});
    sort_keyed(m, &order, &spare, 1);
    for (size_t k = 0; k < order.n; k++) {
        uint32_t v = order.p[k].v, best = NO_POINT;
        if (AT(from, v) != NO_POINT) continue;
        const Ids *l = &AT(*near, v);
        float d = 0.f;
        for (size_t i = 0; i < l->n; i++) {
            uint32_t a = l->p[i];
            if (AT(from, a) == NO_POINT) continue;
            float e = AT(far, a) + len(sub(AT(sewn->at, a), AT(sewn->at, v)));
            if (best == NO_POINT || rank(e) < rank(d)) { best = a; d = e; }
        }
        if (best != NO_POINT) AT(from, v) = AT(from, best);
    }
    SharesList out = {0};
    ZEROES(m, out, own.n);
    for (size_t v = 0; v < own.n; v++) {
        const Shares *w = &own.p[v];
        if (AT(from, v) == NO_POINT || !(AT(far, v) < wide_)) { out.p[v] = SAME_OF(m, *w); continue; }
        float t = far.p[v] / wide_, s = mostf(shares_sum(w), 1e-9f);
        for (size_t i = 0; i < w->n; i++) PUSH(m, out.p[v], (Share){w->p[i].bone, w->p[i].by / s * t});
        const Shares *c = &AT(mid, from.p[v]);
        for (size_t i = 0; i < c->n; i++) share_more(m, &out.p[v], c->p[i].bone, c->p[i].by * (1.f - t));
    }
    return out;
}

typedef struct { V3 at; bool arm; float far; } LiesOn;
LIST(LiesOn, LiesOns);
typedef struct { const DressSewn *sewn; V3s normal; Flags hung; const Bvh *all, *trunk; LiesOns on; } Lying;
static void lie_some(void *of, size_t from, size_t to) {
    Lying *l = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(l->sewn->at, v), n = AT(l->normal, v);
        bool arm = AT(l->sewn->arm, v), hung = AT(l->hung, v);
        Hit h;
        Near x;
        // Straight in from the cloth is what it lies on: the shirt's sleeve under a jacket's side at the armpit, but not a hand that hangs
        // outside a coat. Where nothing is, the nearest there is; and where a fold looks down along the leg, what is in from it is a knee
        // far below, and what it lies on is beside it.
        if (bvh_ray(hung && !arm ? l->trunk : l->all, add(p, mul(n, 0.002f)), mul(n, -1.f), FAR, &h) && !bvh_nearest(l->all, p, (h.t - 0.012f) / 2.5f, &x)) {
            // An arm that hangs a hand's width off a coat's side is not what that side lies on.
            AT(l->on, v) = (LiesOn){add(p, mul(n, 0.002f - h.t)), arm || (!hung && h.t < NEAR * 2.f), h.t};
            continue;
        }
        AT(l->on, v) = (LiesOn){p, arm, bvh_nearest(arm ? l->all : l->trunk, p, FAR * 2.f, &x) ? x.d : FAR * 2.f};
    }
}
static bool starts(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
typedef struct { bool is, left; uint16_t to; } Mirror;
LIST(Mirror, Mirrors);
static bool of_leg(const char *n) { return starts(n, "thigh") || starts(n, "calf") || starts(n, "foot") || starts(n, "ball"); }
static bool on_left(const char *n) { return strstr(n, "_l") && !strstr(n, "_r"); }
/// `s` with the first `a` in it made `b`, both two letters.
static const char *other_side(Mem *m, const char *s, const char *a, const char *b) {
    const char *at = strstr(s, a);
    return at ? rig_words(m, "%.*s%s%s", (int)(at - s), s, b, at + 2) : s;
}
static float arm_share(const Hang *h, Flags arm) { float x = -0.f; for (int k = 0; k < HANGS; k++) if (AT(arm, h->c[k].bone)) x += h->c[k].by; return x; }
static Flags faces_by_arm(Mem *m, const Figure *f, Flags arm, bool of_it) {
    Flags o = {0};
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        float s = -0.f;
        for (uint32_t c = AT(f->mesh.from, t); c < AT(f->mesh.from, t + 1); c++) s += arm_share(&AT(f->skin, AT(f->mesh.corners, c)), arm);
        PUSH(m, o, of_it ? s > 1.5f : s < 1.5f);
    }
    return o;
}
static Bvh tree_on(Mem *m, const Figure *f, unsigned threads) { return tree_of(m, f->mesh.at, dress_tris(m, &f->mesh), threads); }
/// Whose shares a bone's are: a cuff goes with the forearm, not with the hand that bends out of it, nor with a thumb.
static Ats cuffed(Mem *m, Words names) {
    static const char *const HAND[6] = {"hand_", "thumb_", "index_", "middle_", "ring_", "pinky_"};
    Ats to = {0};
    for (size_t j = 0; j < names.n; j++) {
        const char *side = NULL, *name = names.p[j];
        for (int k = 0; k < 6 && !side; k++) if (starts(name, HAND[k])) { side = name + strlen(HAND[k]); const char *last = k ? strrchr(side, '_') : NULL; if (last) side = last + 1; }
        size_t is = NO_BONE;
        if (side) for (size_t i = 0; i < names.n && is == NO_BONE; i++) if (starts(names.p[i], "lowerarm_") && !strcmp(names.p[i] + 9, side)) is = i;
        PUSH(m, to, is == NO_BONE ? j : is);
    }
    return to;
}

/// Where the one leg's cloth meets the other's: not from thread to thread, but each a long way down its own. `forked`: how far each is from
/// there, 1 where it is all its own leg's.
static SharesList at_fork(Mem *m, const DressSewn *sewn, const Figure *f, Words names, const IdsList *near, SharesList own, Ids rim, Floats *forked, unsigned threads) {
    size_t n = sewn->at.n;
    V3s pts = sewn->at;
    float reach = (sewn->close && sewn->legs ? SNUG : FORK) * dress_size(m, f);
    Pose hips = rig_stands(m, f);
    // The inside of a wide leg may lie nearer the other: it goes with its own all the same.
    Mirrors mirror = {0};
    for (size_t j = 0; j < names.n; j++) {
        const char *name = names.p[j];
        Mirror o = {.left = on_left(name)};
        size_t i = of_leg(name) ? moved_find(names, o.left ? other_side(m, name, "_l", "_r") : other_side(m, name, "_r", "_l")) : NO_BONE;
        if (i != NO_BONE) { o.is = true; o.to = (uint16_t)i; }
        PUSH(m, mirror, o);
    }
    size_t l = moved_find(names, "thigh_l"), r = moved_find(names, "thigh_r");
    float mid = ((l == NO_BONE ? 0.f : AT(hips, l).t.c[0]) + (r == NO_BONE ? 0.f : AT(hips, r).t.c[0])) / 2.f;
    // By the leg it was sewn round and not by where it hangs: where thighs touch, the cloth of the one goes over the middle.
    Floats side = legs(m, near, pts, mid), of = {0};
    for (size_t v = 0; v < n; v++) {
        Shares w = AT(own, v), out = {0};
        float x = side.p[v] != 0.f ? side.p[v] * 0.03f : pts.p[v].c[0] - mid, on[2] = {-0.f, -0.f};
        for (size_t i = 0; i < w.n; i++) { Mirror b = AT(mirror, w.p[i].bone); if (b.is) on[b.left] += w.p[i].by; }
        float over = fabsf(x) < 0.004f ? 0.f : on[x < 0.f] > on[x > 0.f] ? 1.f : leastf((fabsf(x) - 0.004f) / 0.026f, 1.f);
        if (over <= 0.f || on[x < 0.f] <= 0.f) continue;
        for (size_t i = 0; i < w.n; i++) {
            Mirror b = AT(mirror, w.p[i].bone);
            float s = w.p[i].by;
            if (b.is && b.left != (x > 0.f)) {
                if (s * over > 0.f) share_more(m, &out, b.to, s * over);
                if (s * (1.f - over) > 0.f) share_more(m, &out, w.p[i].bone, s * (1.f - over));
            } else if (s > 0.f) share_more(m, &out, w.p[i].bone, s);
        }
        own.p[v] = out;
    }
    // How much more it is of the left leg than of the right.
    Flags from = {0};
    SIZED(m, of, n);
    ZEROES(m, from, n);
    for (size_t v = 0; v < n; v++) {
        const Shares *w = &own.p[v];
        float s = -0.f;
        for (size_t i = 0; i < w->n; i++) { Mirror b = AT(mirror, w->p[i].bone); s += b.is ? b.left ? w->p[i].by : -w->p[i].by : 0.f; }
        of.p[v] = s / mostf(shares_sum(w), 1e-9f);
    }
    float low = FLT_MAX, end = FLT_MAX;
    for (size_t v = 0; v < n; v++) {
        for (size_t k = 0; k < near->p[v].n && !from.p[v]; k++) { float a = of.p[v], b = AT(of, near->p[v].p[k]); from.p[v] = a * b < 0.f && fabsf(a - b) > 0.08f; }
        if (from.p[v]) low = leastf(low, pts.p[v].c[2]);
    }
    Floats far = along(m, pts, near, from, reach, threads);
    // On shorts there is less of a leg to do it in.
    for (size_t i = 0; i < rim.n; i++) if (AT(pts, rim.p[i]).c[2] < low) end = leastf(end, AT(far, rim.p[i]));
    reach = leastf(reach, mostf(end, reach * 0.25f) * 0.9f);
    own = laid(m, sewn, near, own, far, reach);
    SIZED(m, *forked, n);
    for (size_t v = 0; v < n; v++) forked->p[v] = leastf(far.p[v] / reach, 1.f);
    return own;
}

/// The weights of the sheet's own points. `limbs`: it may have an armhole or a fork, as what is sewn round one line of a body has not.
static SharesList sheet_of(Mem *m, const DressSewn *sewn, const Figure *under, const Figure *f, bool limbs, unsigned threads) {
    Words names = moved_plains(m, f);
    size_t n = sewn->at.n;
    V3s pts = sewn->at;
    Flags arm = cloth_arm_bones(m, f, names);
    Figure rest = dress_part(m, under, faces_by_arm(m, under, arm, false));
    if (!faces_of(&rest.mesh)) rest = *under;
    Ats to = cuffed(m, names);
    Mesh flat = mesh_of_tris(m, pts, sewn->tris);
    V3s normal = rig_smooth_normals(m, &flat);
    Bvh all = tree_on(m, under, threads), trunk = tree_on(m, &rest, threads);
    IdsList near = dress_round(m, sewn->tris, n);
    // A hand's width down from the armhole a sleeve lies on its arm alone, and the side on the trunk: where the two hang against each other
    // each would take some of what the other is on, and be drawn out from arm to side as the arm goes up.
    float apart = APART * dress_size(m, f);
    Flags hung = {0};
    ZEROES(m, hung, n);
    bool sleeved = false, bodied = false, has_limb = false;
    for (size_t v = 0; v < n; v++) { if (AT(sewn->arm, v)) sleeved = true; else bodied = true; }
    if (limbs && sleeved && bodied) {
        Flags from = {0};
        ZEROES(m, from, n);
        for (size_t v = 0; v < n; v++) for (size_t k = 0; k < near.p[v].n; k++) if (AT(sewn->arm, near.p[v].p[k]) != sewn->arm.p[v]) from.p[v] = 1;
        Floats d = along(m, pts, &near, from, apart, threads);
        for (size_t v = 0; v < n; v++) hung.p[v] = d.p[v] >= apart;
    }
    Figure limb = {0};
    for (size_t v = 0; v < n && !has_limb; v++) has_limb = hung.p[v] && sewn->arm.p[v];
    if (has_limb) { limb = dress_part(m, under, faces_by_arm(m, under, arm, true)); has_limb = faces_of(&limb.mesh) > 0; }
    Lying lies = {.sewn = sewn, .normal = normal, .hung = hung, .all = &all, .trunk = &trunk};
    SIZED(m, lies.on, n);
    share(n, 256, threads, lie_some, &lies);
    V3s at = {0};
    SIZED(m, at, n);
    for (size_t v = 0; v < n; v++) at.p[v] = lies.on.p[v].at;
    SharesList arms = grow_copied(m, at, under, to, (Flags){0}, threads), own = grow_copied(m, at, &rest, to, (Flags){0}, threads);
    if (has_limb) {
        Ids far = {0};
        V3s some = {0};
        for (size_t v = 0; v < n; v++) if (hung.p[v] && sewn->arm.p[v]) { PUSH(m, far, (uint32_t)v); PUSH(m, some, at.p[v]); }
        SharesList got = grow_copied(m, some, &limb, to, (Flags){0}, threads);
        for (size_t i = 0; i < far.n; i++) AT(arms, far.p[i]) = AT(got, i);
    }
    for (size_t v = 0; v < n; v++) if (lies.on.p[v].arm) AT(own, v) = AT(arms, v);
    // How far each point keeps to what is under it. Round an armhole and a fork less: there the cloth passes from the arm to the side, and
    // from leg to leg, over a hand's width, not from one thread to the next.
    bool two = !sleeved;
    float wide_ = two ? HOLE[2] : HOLE[0];
    Floats hole = {0}, forked = {0}, keep = {0};
    if (limbs) hole = from_hole(m, sewn, &near, &own, wide_, threads); else { SIZED(m, hole, n); FILL(hole, FLT_MAX); }
    // The hem of a short sleeve is a finger under the armpit, and goes with its arm all the same.
    Ids rim = dress_rim(m, sewn->tris);
    float hem = FLT_MAX;
    for (size_t i = 0; i < rim.n; i++) if (AT(sewn->arm, rim.p[i])) hem = leastf(hem, AT(hole, rim.p[i]));
    float sleeve = leastf(HOLE[1], mostf(hem * 0.5f, 0.012f));
    if ((two || sewn->legs) && limbs) own = at_fork(m, sewn, f, names, &near, own, rim, &forked, threads);
    SIZED(m, keep, n);
    for (size_t v = 0; v < n; v++) {
        float x = withinf((FAR - lies.on.p[v].far) / (FAR - NEAR), 0.f, 1.f), e = leastf(hole.p[v] / (sewn->arm.p[v] ? sleeve : wide_), v < forked.n ? forked.p[v] : 1.f);
        keep.p[v] = (0.6f * x * x * x) * e * e + 0.002f;
    }
    // Each time carries it on by one thread of the sheet, and so far takes that many squared.
    float step = -0.f;
    for (size_t t = 0; t < sewn->tris.n; t++) step += len(sub(AT(pts, sewn->tris.p[t].v[0]), AT(pts, sewn->tris.p[t].v[1])));
    step /= (float)(sewn->tris.n ? sewn->tris.n : 1);
    float far = wide_ * 0.8f / mostf(step, 1e-4f);
    size_t times = place((double)(far * far));
    return dress_held(m, &near, own, keep, !limbs || times < 80 ? 80 : times > 400 ? 400 : times, threads);
}

// ---- tried in the poses a body takes
/// A surface in a pose, to be asked which side of it a point is on. `edge`: which triangles are at its edge, past which there is no telling;
/// `normal`: each one's point normals, for a side that does not change over an edge.
typedef struct { Bvh tree; Flags edge; Tri3s normal; } Skin;
static Skin skin_in(Mem *m, const Figure *f, Tris tris, Xfs by, unsigned threads) {
    size_t n = f->mesh.at.n < f->skin.n ? f->mesh.at.n : f->skin.n;
    V3s at = {0}, up = {0};
    SIZED(m, at, n);
    ZEROES(m, up, n);
    for (size_t v = 0; v < n; v++) { Xf x = rig_blend(by, &f->skin.p[v]); at.p[v] = xf_point(&x, f->mesh.at.p[v]); }
    for (size_t t = 0; t < tris.n; t++) { Tri3 c = tri_at(at, tris.p[t]); V3 d = side_out(&c); for (int k = 0; k < 3; k++) up.p[tris.p[t].v[k]] = add(up.p[tris.p[t].v[k]], d); }
    for (size_t v = 0; v < n; v++) up.p[v] = unit(up.p[v]);
    Skin s = {.tree = tree_of(m, at, tris, threads)};
    SIZED(m, s.normal, tris.n);
    for (size_t t = 0; t < tris.n; t++) s.normal.p[t] = tri_at(up, tris.p[t]);
    return s;
}
/// How far outside of it a point is, below zero inside, and the way out.
static bool skin_off(const Skin *s, V3 p, float reach, float *far, V3 *out) {
    Near h;
    *far = reach;
    if (!bvh_nearest(&s->tree, p, reach, &h)) return false;
    if (h.tri < s->edge.n && s->edge.p[h.tri]) { *far = 0.f; return false; }
    const Tri3 *c = &AT(s->tree.tris, h.tri), *up = &AT(s->normal, h.tri);
    float all = mostf(len(side_out(c)), 1e-12f);
    V3 part = corner_parts(c, h.at), n = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) n = add(n, mul(up->p[k], part.c[k] / all));
    n = unit(n);
    *out = n;
    *far = dot(sub(p, h.at), n) < 0.f ? -h.d : h.d;
    return true;
}
typedef struct { const Figure *f; Tris tris; Ids layer; const Bvh *tree; Flags keep; } Seeing;
static void see_some(void *of, size_t from, size_t to) {
    Seeing *s = of;
    for (size_t t = from; t < to; t++) {
        Tri3 c = tri_at(s->f->mesh.at, AT(s->tris, t));
        V3 n = unit(side_out(&c)), p = add(mul(add(add(c.p[0], c.p[1]), c.p[2]), 1.f / 3.f), mul(n, 0.0008f));
        Hit h;
        AT(s->keep, t) = !bvh_ray(s->tree, p, n, 0.03f, &h) || AT(s->layer, h.tri) <= AT(s->layer, t);
    }
}
/// The faces of what is under a garment that lie on the outside: not a shirt's tail in the trousers over it, which may go where it likes.
Tris dress_seen(Mem *m, const Figure *f, unsigned threads) {
    Tris tris = dress_tris(m, &f->mesh), o = {0};
    Seeing s = {.f = f, .tris = tris, .layer = dress_layer(&f->mesh, "worn")};
    if (!s.layer.n) ZEROES(m, s.layer, tris.n);
    Bvh tree = tree_of(m, f->mesh.at, tris, threads);
    s.tree = &tree;
    SIZED(m, s.keep, tris.n);
    share(tris.n, 512, threads, see_some, &s);
    SIZED(m, o, tris.n);
    o.n = 0;
    for (size_t t = 0; t < tris.n; t++) if (s.keep.p[t]) o.p[o.n++] = tris.p[t];
    return o;
}
static V3 placed(Xfs by, const Shares *w, V3 p) {
    float s = shares_sum(w);
    V3 q = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < w->n; i++) q = add(q, mul(xf_point(&AT(by, w->p[i].bone), p), w->p[i].by / s));
    return q;
}
typedef struct { Xfs by; Skin wall, arm; } Tried;               // arm: its arms alone, which end at the shoulders
LIST(Tried, Trieds);
typedef struct { bool is; size_t n; Share c[WISH_MOST]; } Better;
LIST(Better, Betters);
/// Where a point was when a wall was asked how far it is, and how far that was at the least: until it has gone that way it need not be asked again.
typedef struct { V3 at; float clear; } Clear;
LIST(Clear, Clears);
static bool still_clear(const Clear *c, V3 at, float gap) { return c->clear > gap && len(sub(at, c->at)) < (c->clear - gap) * 0.999f; }
typedef struct {
    const DressSewn *sewn; const SharesList *w; Trieds poses; Floats gap; IdsList on; Edges lines;
    Flags far_leg;                                              // of each point, bone by bone
    size_t bones; Betters next; Clears clear; const Skin *rest; V3s at; size_t pose;
} Trying;
static void gap_some(void *of, size_t from, size_t to) { Trying *t = of; for (size_t v = from; v < to; v++) { float d; V3 n; AT(t->gap, v) = skin_off(t->rest, AT(t->sewn->at, v), 0.05f, &d, &n) ? withinf(d, 0.0005f, CLEAR) : CLEAR; } }
static void place_some(void *of, size_t from, size_t to) { Trying *t = of; for (size_t v = from; v < to; v++) AT(t->at, v) = placed(AT(t->poses, t->pose).by, &AT(*t->w, v), AT(t->sewn->at, v)); }
/// How much longer than at rest each thread of it gets in the poses, at the most.
static void drawn_out(Mem *m, Trying *t, const SharesList *w, unsigned threads, Floats *o) {
    ZEROES(m, *o, t->lines.n);
    t->w = w;
    SIZED(m, t->at, t->sewn->at.n);
    for (t->pose = 0; t->pose < t->poses.n; t->pose++) {
        share(t->at.n, 256, threads, place_some, t);
        for (size_t i = 0; i < o->n; i++) { Edge e = t->lines.p[i]; o->p[i] = mostf(o->p[i], len(sub(AT(t->at, e.v[0]), AT(t->at, e.v[1]))) - len(sub(AT(t->sewn->at, e.v[0]), AT(t->sewn->at, e.v[1])))); }
    }
}
static bool has_bone(const Shares *w, uint32_t b) { for (size_t i = 0; i < w->n; i++) if (w->p[i].bone == b) return true; return false; }
static bool has_id(const Ids *l, uint32_t b) { for (size_t i = 0; i < l->n; i++) if (l->p[i] == b) return true; return false; }
static void better_some(void *of, size_t from, size_t to) {
    Trying *t = of;
    Mem own;
    mem_open(&own);
    Shares some = {0};
    for (size_t v = from; v < to; v++) {
        Better *o = &AT(t->next, v);
        o->is = false;
        o->n = 0;
        const Shares *w = &AT(*t->w, v);
        V3 goal[POSES], p = AT(t->sewn->at, v);
        bool moved[POSES], any = false;
        float gap = AT(t->gap, v);
        // Where each pose would have it.
        for (size_t k = 0; k < t->poses.n; k++) {
            const Tried *q = &t->poses.p[k];
            V3 at = placed(q->by, w, p), n;
            float d;
            bool is = false;
            for (int wall = AT(t->sewn->arm, v) ? 0 : 1; wall < 2 && !is; wall++) {
                Clear *c = &AT(t->clear, (v * t->poses.n + k) * 2 + (size_t)wall);
                if (still_clear(c, at, gap)) continue;
                is = skin_off(wall ? &q->wall : &q->arm, at, wall ? 0.06f : 0.03f, &d, &n) && d < gap;
                *c = (Clear){at, d};
            }
            SPOT(goal, k) = is ? add(at, mul(n, gap - d)) : at;
            SPOT(moved, k) = is;
            any |= is;
        }
        if (!any) continue;
        // Its own bones and those of the cloth round it.
        const Ids *on = &AT(t->on, v);
        #define FAR_LEG(b) AT(t->far_leg, v * t->bones + (b))
        some.n = 0;
        for (size_t i = 0; i < w->n; i++) if (has_id(on, w->p[i].bone) && !FAR_LEG(w->p[i].bone)) PUSH(&own, some, w->p[i]);
        if (!some.n) for (size_t i = 0; i < w->n; i++) PUSH(&own, some, w->p[i]);
        for (size_t k = 0; k < on->n; k++) if (!has_bone(&some, on->p[k]) && !FAR_LEG(on->p[k])) PUSH(&own, some, (Share){(uint16_t)on->p[k], 1e-4f});
        Shares by = dress_most(some, WISH_MOST);
        Wish wish = wish_new(by.n);
        for (size_t k = 0; k < t->poses.n; k++) {
            V3 off[WISH_MOST];
            for (size_t i = 0; i < by.n; i++) SPOT(off, i) = sub(xf_point(&AT(t->poses.p[k].by, by.p[i].bone), p), goal[k]);
            dress_wish_place(&wish, off, by.n, moved[k] ? 6. : 1.);
        }
        double has[WISH_MOST] = {0}, got[WISH_MOST];
        for (size_t i = 0; i < by.n; i++) SPOT(has, i) = (double)by.p[i].by;
        dress_wish_best(&wish, has, 0.002, got);
        o->is = true;
        for (size_t i = 0; i < by.n; i++) if ((float)got[i] > 1e-3f) o->c[o->n++] = (Share){by.p[i].bone, (float)got[i]};
    }
    mem_close(&own);
}
/// The weights changed until the garment stays outside of what is under it, tried in the poses a body takes: where it went inside it is
/// given shares of the bones that take it out again.
typedef struct { uint32_t a, b; } Hinge;                         // two faces on one thread
LIST(Hinge, Hinges);
static V3 tri_way(V3 a, V3 b, V3 c) { return cross(sub(b, a), sub(c, a)); }
/// The points of what turns its wrong side out in one of these poses, or is shut on itself like a book, that lay open at rest: false if none does.
static bool turned_out(Mem *m, const DressSewn *sewn, const SharesList *w, Trieds poses, const Hinges *hinges, unsigned threads, Flags *bad) {
    Trying t = {.sewn = sewn, .w = w, .poses = poses};
    bool any = false;
    V3s way = {0};
    SIZED(m, t.at, sewn->at.n);
    SIZED(m, way, sewn->tris.n);
    for (t.pose = 0; t.pose < poses.n; t.pose++) {
        const Xfs by = AT(poses, t.pose).by;
        share(t.at.n, 256, threads, place_some, &t);
        for (size_t f = 0; f < way.n; f++) {
            const Tri q = AT(sewn->tris, f);
            way.p[f] = unit(tri_way(AT(t.at, q.v[0]), AT(t.at, q.v[1]), AT(t.at, q.v[2])));
            // Where it would look if it went whole with its first corner.
            const Shares *s = &AT(*w, q.v[0]);
            const V3 as = unit(tri_way(placed(by, s, AT(sewn->at, q.v[0])), placed(by, s, AT(sewn->at, q.v[1])), placed(by, s, AT(sewn->at, q.v[2]))));
            if (dot(way.p[f], as) < -0.2f) { for (int k = 0; k < 3; k++) AT(*bad, q.v[k]) = 1; any = true; }
        }
        for (size_t i = 0; i < hinges->n; i++) {
            const Hinge h = hinges->p[i];
            if (dot(AT(way, h.a), AT(way, h.b)) > -0.6f) continue;
            for (int k = 0; k < 3; k++) { AT(*bad, AT(sewn->tris, h.a).v[k]) = 1; AT(*bad, AT(sewn->tris, h.b).v[k]) = 1; }
            any = true;
        }
    }
    return any;
}
/// Over a hip the front of a shirt goes with the belly above and the thigh below, and as the thigh comes up the two shut on it. What does so is
/// evened out, no farther round than it takes, and lies there in a bow.
static SharesList bowed(Mem *m, const DressSewn *sewn, SharesList w, const Figure *f, Trieds poses, const IdsList *near, float fine2, unsigned threads) {
    const Poses high = rig_high_poses(m, f);
    if (!high.n) return w;
    // In all of them: what is good for a kick alone lay in a fold across the hem in a stride.
    poses = COPY_OF(m, poses);
    for (size_t k = 0; k < high.n; k++) { Tried p = {0}; rig_moves(m, f, AT(high, k), &p.by); PUSH(m, poses, p); }
    const size_t n = sewn->at.n;
    Hinges hinges = {0};
    const SideList e = cloth_sides_of(m, sewn->tris);
    V3s flat = {0};
    for (size_t f_ = 0; f_ < sewn->tris.n; f_++) { const Tri q = AT(sewn->tris, f_); PUSH(m, flat, unit(tri_way(AT(sewn->at, q.v[0]), AT(sewn->at, q.v[1]), AT(sewn->at, q.v[2])))); }
    for (size_t i = 0; i < e.ends.n; i++) {
        if (AT(e.from, i + 1) - AT(e.from, i) != 2) continue;
        const Hinge h = {AT(e.faces, AT(e.from, i)), AT(e.faces, AT(e.from, i) + 1)};
        if (dot(AT(flat, h.a), AT(flat, h.b)) > 0.2f) PUSH(m, hinges, h);
    }
    Flags warm = {0}, bad = {0}, next = {0};
    Floats keep = {0};
    ZEROES(m, warm, n);
    SIZED(m, bad, n);
    SIZED(m, next, n);
    SIZED(m, keep, n);
    for (int turn = 0; turn < 24; turn++) {
        FILL(bad, 0);
        if (!turned_out(m, sewn, &w, poses, &hinges, threads, &bad)) break;
        for (int k = 0; k < 2 + turn / 3; k++) {
            for (size_t v = 0; v < n; v++) { bool h = bad.p[v]; for (size_t i = 0; i < near->p[v].n && !h; i++) h = AT(bad, near->p[v].p[i]); next.p[v] = h; }
            const Flags x = bad; bad = next; next = x;
        }
        for (size_t v = 0; v < n; v++) { warm.p[v] |= bad.p[v]; keep.p[v] = warm.p[v] ? 0.03f / fine2 : 1e4f; }
        w = dress_held(m, near, w, keep, 8, threads);
    }
    return w;
}
static SharesList tried(Mem *m, const DressSewn *sewn, SharesList w, const Figure *under, const Figure *f, bool quick, unsigned threads) {
    size_t n = sewn->at.n;
    Tris body = dress_seen(m, under, threads), arms = {0};
    Figure bones = {.joints = f->joints, .skin = under->skin};
    // A sleeve is asked of its arm alone first: in an armpit the side is nearer, and what is deep in the arm is outside of that.
    Words names = moved_plains(m, f);
    Flags arm = cloth_arm_bones(m, f, names), of_arm = {0}, at_edge = {0}, edge = {0};
    for (size_t v = 0; v < under->skin.n; v++) PUSH(m, of_arm, arm_share(&under->skin.p[v], arm) > 0.6f);
    // Outside of one thigh's bone nothing goes by the other leg, however well a share of it would take a hem out of the hip: a shirt's end
    // stood a quarter of the way to where the other one goes.
    Pose g = rig_stands(m, f);
    size_t l = moved_find(names, "thigh_l"), r = moved_find(names, "thigh_r");
    Trying t = {.sewn = sewn, .bones = f->joints.n};
    ZEROES(m, t.far_leg, n * t.bones);
    if (l != NO_BONE && r != NO_BONE) {
        float a = AT(g, l).t.c[0], b = AT(g, r).t.c[0], mid = (a + b) / 2.f, half = fabsf(a - b) / 2.f;
        for (size_t j = 0; j < t.bones; j++) {
            float leg = !of_leg(names.p[j]) ? 0.f : on_left(names.p[j]) ? 1.f : -1.f;
            for (size_t v = 0; v < n; v++) AT(t.far_leg, v * t.bones + j) = leg * (sewn->at.p[v].c[0] - mid) < -half;
        }
    }
    bool sleeves = false;
    for (size_t v = 0; v < n; v++) sleeves |= AT(sewn->arm, v);
    if (sleeves) for (size_t i = 0; i < body.n; i++) if (AT(of_arm, body.p[i].v[0]) && AT(of_arm, body.p[i].v[1]) && AT(of_arm, body.p[i].v[2])) PUSH(m, arms, body.p[i]);
    ZEROES(m, at_edge, under->mesh.at.n);
    Edges hems = dress_hems(m, arms);
    for (size_t i = 0; i < hems.n; i++) { AT(at_edge, hems.p[i].v[0]) = 1; AT(at_edge, hems.p[i].v[1]) = 1; }
    for (size_t i = 0; i < arms.n; i++) PUSH(m, edge, AT(at_edge, arms.p[i].v[0]) || AT(at_edge, arms.p[i].v[1]) || AT(at_edge, arms.p[i].v[2]));
    Poses all = rig_poses(m, &bones, true);
    for (size_t k = 0; k < all.n; k += quick ? 3 : 1) {
        Tried p = {0};
        rig_moves(m, f, all.p[k], &p.by);
        p.wall = skin_in(m, under, body, p.by, threads);
        p.arm = skin_in(m, under, arms, p.by, threads);
        p.arm.edge = edge;
        PUSH(m, t.poses, p);
    }
    IdsList near = dress_round(m, sewn->tris, n);
    // As far off as it lies at rest, up to what keeps two layers apart.
    Xfs still = {0};
    rig_moves(m, f, rig_rest(m, f), &still);
    Skin rest = skin_in(m, under, body, still, threads);
    t.rest = &rest;
    SIZED(m, t.gap, n);
    share(n, 256, threads, gap_some, &t);
    Floats hot = {0}, hot2 = {0}, keep = {0}, was = {0}, now = {0};
    ZEROES(m, hot, n);
    SIZED(m, hot2, n);
    SIZED(m, keep, n);
    Ats back = dress_back(m, f);
    // What it takes is of the bones that hold this bit of it to start with, and not by a trace: turn by turn a knee's would come up into the
    // fork, from a thousandth to a half. A sleeve has no fork, and what is rolled up to the elbow needs the little it has of the forearm.
    bool sleeved = arms.n > 0;
    float trace = sleeved ? 0.f : TRACE;
    ZEROES(m, t.on, n);
    for (size_t v = 0; v < n; v++) {
        Ids *on = &t.on.p[v];
        for (size_t a = 0; a <= near.p[v].n; a++) {
            uint32_t i = a ? near.p[v].p[a - 1] : (uint32_t)v;
            const Ids *beside = &AT(near, i);
            for (size_t b = 0; b <= beside->n; b++) {
                const Shares *s = &AT(w, b ? beside->p[b - 1] : i);
                for (size_t k = 0; k < s->n; k++) if (s->p[k].by > trace && !has_id(on, s->p[k].bone)) PUSH(m, *on, s->p[k].bone);
            }
        }
        id_set(on);
    }
    for (size_t a = 0; a < n; a++) for (size_t k = 0; k < near.p[a].n; k++) if (a < near.p[a].p[k]) PUSH(m, t.lines, (Edge){{(uint32_t)a, near.p[a].p[k]}});
    // A thread is not asked more than how far it is drawn at first: where one trouser leg lies on the other it would take that one's bones,
    // and be a web between them.
    drawn_out(m, &t, &w, threads, &was);
    // What is evened out goes as far in a fine sheet as in a coarse one, in more turns, and a tear is as much longer for a short thread as for a long one.
    float long_ = 0.f;
    for (size_t i = 0; i < t.lines.n; i++) long_ += len(sub(AT(sewn->at, t.lines.p[i].v[0]), AT(sewn->at, t.lines.p[i].v[1]))) / (float)t.lines.n;
    const float fine = withinf(THREAD * dress_size(m, f) / mostf(long_, 1e-6f), 1.f, 2.f), fine2 = fine * fine, fades = 1.f - 0.3f / fine;
    const int rings = (int)(3.f * fine + 0.5f);
    SIZED(m, t.next, n);
    ZEROES(m, t.clear, n * t.poses.n * 2);
    for (int turn = 0; turn < (quick ? 2 : sleeved ? TURNS : 6); turn++) {
        for (size_t v = 0; v < n; v++) w.p[v] = dress_few(m, w.p[v], 4, back);
        t.w = &w;
        share(n, 64, threads, better_some, &t);
        bool any = false;
        for (size_t v = 0; v < n; v++) {
            const Better *b = &t.next.p[v];
            if (!b->is) continue;
            any = true;
            Shares s = {0};
            for (size_t i = 0; i < b->n; i++) PUSH(m, s, SPOT(b->c, i));
            w.p[v] = s;
            hot.p[v] = 1.f;
        }
        if (!any) break;
        // What changed is evened out into what is round it, and held to by the rest: less each time, or a sleeve's hem would come to rest
        // between what its arm asks and what the side beside it has.
        float hold = sleeved ? leastf(0.3f * raised_to(1.3f, (unsigned)turn), 4.f) : 0.3f;
        for (int k = 0; k < rings; k++) {
            for (size_t v = 0; v < n; v++) { float h = hot.p[v]; for (size_t i = 0; i < near.p[v].n; i++) h = mostf(h, AT(hot, near.p[v].p[i]) * fades); hot2.p[v] = h; }
            Floats x = hot; hot = hot2; hot2 = x;
        }
        for (size_t v = 0; v < n; v++) keep.p[v] = (hold + 3.f * (1.f - hot.p[v])) / fine2;
        w = dress_held(m, &near, w, keep, (size_t)(20.f * fine2 + 0.5f), threads);
    }
    // Two threads side by side may have found each its own way out, the one by the forearm and the other by the upper arm, and what is between
    // them tears as the elbow bends. That is evened out, no farther round than it takes, though it lies nearer the skin for it.
    float tear = TORN * dress_size(m, f) / fine;
    Flags warm = {0}, torn = {0}, next = {0};
    ZEROES(m, warm, n);
    SIZED(m, torn, n);
    SIZED(m, next, n);
    for (int turn = 0; turn < 16; turn++) {
        FILL(torn, 0);
        bool any = false;
        drawn_out(m, &t, &w, threads, &now);
        for (size_t i = 0; i < now.n; i++) if (now.p[i] > mostf(tear, AT(was, i) * 1.1f)) { Edge e = t.lines.p[i]; AT(torn, e.v[0]) = 1; AT(torn, e.v[1]) = 1; any = true; }
        if (!any) break;
        // Farther only where it still tears.
        for (int k = 0; k < 2 + turn / 4; k++) {
            for (size_t v = 0; v < n; v++) { bool h = torn.p[v]; for (size_t i = 0; i < near.p[v].n && !h; i++) h = AT(torn, near.p[v].p[i]); next.p[v] = h; }
            Flags x = torn; torn = next; next = x;
        }
        for (size_t v = 0; v < n; v++) { warm.p[v] |= torn.p[v]; keep.p[v] = warm.p[v] ? 0.1f / fine2 : 1e4f; }
        w = dress_held(m, &near, w, keep, 4, threads);
    }
    return bowed(m, sewn, w, f, t.poses, &near, fine2, threads);
}

/// The sheet with its folds drawn smooth: what is bunched up goes along with the cloth it stands on, or the two sides of a fold, which lie on each
/// other and far apart along the cloth, would each go by what is under them.
static V3s unfolded(Mem *m, const DressSewn *sewn) {
    V3s at = SAME_OF(m, sewn->at), was = SAME_OF(m, sewn->at);
    Flags is = {0};
    const IdsList near = dress_round(m, sewn->tris, at.n);
    const Ids rim = dress_rim(m, sewn->tris);
    ZEROES(m, is, at.n);
    for (size_t i = 0; i < sewn->loose.n; i++) AT(is, sewn->loose.p[i]) = 1;
    for (size_t i = 0; i < rim.n; i++) AT(is, rim.p[i]) = 0;
    for (int turn = 0; turn < 150; turn++) {
        for (size_t v = 0; v < at.n; v++) was.p[v] = at.p[v];
        for (size_t v = 0; v < at.n; v++) {
            const Ids *l = &AT(near, v);
            V3 sum = v3(0.f, 0.f, 0.f);
            if (!is.p[v] || !l->n) continue;
            for (size_t i = 0; i < l->n; i++) sum = add(sum, AT(was, l->p[i]));
            at.p[v] = mul(sum, 1.f / (float)l->n);
        }
    }
    return at;
}

DressHangs dress_weights(Mem *out, const Mesh *mesh, const DressSewn *sewn, const Figure *under, const Figure *of, bool quick, unsigned threads) {
    // It goes by the bones and how high it stands, and is given no more.
    Figure f = {.joints = of->joints, .pitch = of->pitch, .high = of->high};
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    SharesList sheet = {0}, on = {0};
    Mesh all = mesh_of_tris(m, sewn->at, sewn->tris);
    Hangs skin = {0};
    if (sewn->strap) sheet = sheet_of(m, sewn, under, &f, false, threads);
    else if (sewn->ride) {
        // Folds go along with the smooth sheet they stand on, and that hangs as a garment does.
        const ClothRide *r = sewn->ride;
        DressSewn few = {.at = r->at, .tris = r->tris, .held = r->held, .stuff = sewn->stuff, .fabric = sewn->fabric, .t = sewn->t};
        SIZED(m, few.arm, r->at.n);
        FILL(few.arm, r->arm);
        sheet = tried(m, &few, sheet_of(m, &few, under, &f, false, threads), under, &f, quick, threads);
        RideWith with = cloth_ride_with(m, r, threads);
        SharesList w = dress_ridden(m, &with, &sheet, threads);
        for (size_t i = 0; i < w.n; i++) w.p[i] = dress_most(w.p[i], 4);
        skin = dress_hangs(m, &w);
    } else if (sewn->loose.n) {
        DressSewn flat = *sewn;
        flat.at = unfolded(m, sewn);
        sheet = tried(m, &flat, sheet_of(m, &flat, under, &f, true, threads), under, &f, quick, threads);
    } else sheet = tried(m, sewn, sheet_of(m, sewn, under, &f, true, threads), under, &f, quick, threads);
    if (sewn->strap || !sewn->ride) skin = dress_hangs(m, &sheet);
    on = dress_sewn_on(m, mesh, &all, &skin, sewn->t, threads);
    DressHangs o = {0};
    SIZED(out, o.mesh, on.n);
    SIZED(out, o.sheet, sheet.n);
    for (size_t i = 0; i < on.n; i++) o.mesh.p[i] = SAME_OF(out, on.p[i]);
    for (size_t i = 0; i < sheet.n; i++) o.sheet.p[i] = SAME_OF(out, sheet.p[i]);
    mem_close(&own);
    return o;
}
