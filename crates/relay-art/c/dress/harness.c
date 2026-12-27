// src/rig/harness.rs in C, but for `stiffen`, which is in fewer.c.
#include <float.h>
#include "dress/dress.h"
#include "dress/harness.h"

static const float GIVES = 0.012f;                // how much a lame gives at most over what bulges under it, metres
static const float GAP = 0.002f;                  // how near it lies to what is under it, metres
enum { GIVE = 4 };                                // how far a lame gives on its straps at most, in steps of 2.5 mm: further would draw them out
static const float STANDS = 0.35f;                // how far a lame may turn out from the one above it before that rises too
static const float OVER_LEG = 0.45f;              // how much further than the leg under it a plate that hangs is turned at most, radians
static const float IN_VAIN = 0.15f;               // how much of that it leaves alone where it would not be clear of the leg even so
static const float OVER_BOTH = 0.20f;             // the same of what lies across both thighs, a fauld: it stands off them already
static const float ASIDE = 0.22f;                 // how far one that covers a single thigh swings on its two straps to the side that goes to
static const float LEAP = 12.f;                   // further than this from one frame to the next a lame leaps, degrees
static const float IN = 0.0009f;                  // nearer than this it would show through
static const float PUSHED = 0.10f;                // how far a lame is pushed round by the one under it, radians
static const float WING = 0.14f;                  // further past what its leg asks of it than this a hanging plate stands up like a wing
static const float BENT = 0.0005f;                // a plate whose own edges are drawn out by more than this is bent, metres

static float angle_of(V3 from, V3 to, V3 a) { return atan2f(dot(cross(from, to), a), dot(from, to)); }
static Quat turned_from(const Trs *now, const Trs *was) { return quat_norm(quat_mul(now->r, quat_inv(was->r))); }
static Trs from_rest(const Trs *was, const Trs *now) { Trs h = TRS_HERE, back = trs_from(&h, now); return trs_then(was, &back); }
static size_t main_bone(const Shares *w) {
    const Share *best = NULL;
    for (size_t i = 0; i < w->n; i++) if (!best || rank(w->p[i].by) > rank(best->by) || (rank(w->p[i].by) == rank(best->by) && w->p[i].bone < best->bone)) best = &w->p[i];
    return best ? best->bone : 0;
}
static size_t child_of(const Figure *f, Words plains, size_t j, const char *a, const char *b) {
    for (size_t c = 0; c < f->joints.n; c++) if (f->joints.p[c].parent == j && (starts_with(plains.p[c], a) || (b && starts_with(plains.p[c], b)))) return c;
    return NO_BONE;
}
static bool is_thigh(const char *plain) { return !strcmp(plain, "thigh_l") || !strcmp(plain, "thigh_r"); }

// ---- lames that go with two bones
void harness_put(const struct Slide *s, Pose g, Pose rest) {
    size_t a = s->of[0], b = s->of[1];
    Quat da = turned_from(&AT(g, a), &AT(rest, a)), db = turned_from(&AT(g, b), &AT(rest, b));
    Quat r = quat_slerp(STILL, quat_norm(quat_mul(quat_inv(da), db)), s->share);
    AT(g, s->joint) = (Trs){g.p[b].t, quat_norm(quat_mul(quat_mul(da, r), AT(rest, s->joint).r)), g.p[a].s};
}
/// Moved out as far as what is under it has come up: a shoe's cap over the toes is fuller as they bend.
static void lift(const struct Slide *s, Pose g, Pose rest) {
    if (!s->more || !s->more->soft.n) return;
    const Softs *soft = &s->more->soft;
    Trs back = from_rest(&AT(rest, s->joint), &AT(g, s->joint));
    float up = -FLT_MAX;
    V3 way = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < soft->n; i++) {
        const Soft *o = &soft->p[i];
        V3 now = v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < o->on.n; k++) { size_t j = o->on.p[k].bone; Trs t = from_rest(&AT(g, j), &AT(rest, j)); now = add(now, mul(trs_point(&t, o->at), o->on.p[k].by)); }
        up = mostf(up, dot(sub(trs_point(&back, now), o->at), o->out) - o->room);
        way = add(way, o->out);
    }
    up += 0.0015f;
    if (up <= 0.f) return;
    Quat own = turned_from(&g.p[s->joint], &rest.p[s->joint]);
    g.p[s->joint].t = add(g.p[s->joint].t, mul(quat_turn(own, unit(way)), leastf(up, GIVES)));
}

// ---- plates that hang
bool harness_gives(const struct Hung *h, size_t joint) { for (size_t i = 0; i < h->leaves.n; i++) if (h->leaves.p[i].joint == joint) return true; return false; }
Flags harness_lames(Mem *m, const Figure *f) {
    Flags out = {0};
    SIZED(m, out, f->joints.n);
    FILL(out, 0);
    for (size_t i = 0; i < f->slides.n; i++) if (f->slides.p[i].joint < out.n) out.p[f->slides.p[i].joint] = 1;
    for (size_t h = 0; h < f->hung.n; h++) for (size_t i = 0; i < f->hung.p[h].leaves.n; i++) { size_t j = f->hung.p[h].leaves.p[i].joint; if (j < out.n) out.p[j] = 1; }
    return out;
}
/// How far a bone (it, or the one it hangs from) has turned out from the hips about this one's hinge, radians.
static float leaf_turned(const Leaf *l, const Trs *now, const Trs *was, const Trs *hips, const Trs *rest, const Trs *own) {
    V3 a = quat_turn(own->r, l->axis), low = quat_turn(own->r, l->low);
    Quat q = quat_mul(quat_inv(turned_from(hips, rest)), turned_from(now, was));
    return angle_of(flat_on(low, a), flat_on(quat_turn(quat_norm(q), low), a), a);
}
/// The side of the body it is on, 0 where it lies across the middle.
static float side_of(const struct Hung *h, Pose rest) {
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t k = 0; k < h->leaves.n; k++) {
        const Leaf *l = &h->leaves.p[k];
        for (size_t i = 0; i < l->inner.n; i++) { float x = trs_point(&AT(rest, l->joint), l->inner.p[i]).c[0]; lo = leastf(lo, x); hi = mostf(hi, x); }
    }
    return lo > -0.02f ? 1.f : hi < 0.02f ? -1.f : 0.f;
}
typedef struct { size_t c[2]; } Thigh;
LIST(Thigh, Thighs);
/// The thighs it lies on, each with its shin.
static Thighs legs_of(Mem *m, const struct Hung *h, const Figure *f, Words plains, Pose rest) {
    Thighs o = {0};
    float side = side_of(h, rest);
    for (size_t j = 0; j < f->joints.n; j++) {
        if (!is_thigh(plains.p[j]) || !(AT(rest, j).t.c[0] * side >= -1e-3f)) continue;
        size_t c = child_of(f, plains, j, "calf", NULL);
        if (c != NO_BONE) PUSH(m, o, (Thigh){{j, c}});
    }
    return o;
}
/// How far its lames may be turned out from the hips at most, all together, with the legs where they are: radians.
static float lifted_by(const struct Hung *h, Pose g, Pose rest, size_t hips, Thighs legs) {
    if (!h->leaves.n || h->over || !legs.n) return FLT_MAX;
    const Leaf *l = &h->leaves.p[0];
    V3 a = quat_turn(AT(rest, l->joint).r, l->axis);
    Quat back = quat_inv(turned_from(&AT(g, hips), &AT(rest, hips)));
    float flex = 0.f;
    for (size_t i = 0; i < legs.n; i++) {
        size_t t = legs.p[i].c[0], c = legs.p[i].c[1];
        V3 was = flat_on(unit(sub(AT(rest, c).t, AT(rest, t).t)), a), now = flat_on(quat_turn(back, unit(sub(AT(g, c).t, AT(g, t).t))), a);
        // One that points along the hinge has no turn about it.
        flex = mostf(flex, leastf(len(was), len(now)) < 0.2f ? 0.f : angle_of(was, now, a));
    }
    return flex + (legs.n > 1 ? OVER_BOTH : OVER_LEG);
}

// ---- their bones
static struct SlideMore *more_of(Mem *m) { size_t one = 0; return mem_grow(m, NULL, &one, 1, sizeof(struct SlideMore)); }
static const char *title_of(Mem *m, const char *name, size_t l, bool many) {
    if (!many) return rig_words(m, "%s_plate", name);
    size_t n = strlen(name);
    bool sided = n > 1 && name[n - 2] == '_' && (name[n - 1] == 'l' || name[n - 1] == 'r');
    return rig_words(m, "%.*s_%02zu%s", (int)(sided ? n - 2 : n), name, l + 1, sided ? name + n - 2 : "");
}
static bool above_it(const Figure *f, size_t a, size_t b) { for (size_t p; (p = AT(f->joints, b).parent) != NO_BONE; b = p) if (p == a) return true; return false; }
typedef struct { bool is; size_t of[2]; float share; } Asked;
LIST(Asked, Askeds);
static V3 middle_of(const LameFrame *f) { V3 s = v3(0.f, 0.f, 0.f); for (size_t i = 0; i < f->rows.n; i++) s = add(s, f->rows.p[i].c[0]); return mul(s, 1.f / (float)(f->rows.n ? f->rows.n : 1)); }
static inline Shares one_share(Mem *m, size_t bone) { Shares o = {0}; PUSH(m, o, (Share){(uint16_t)bone, 1.f}); return o; }
static inline bool same_place(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
static SharesList hangs_so(Mem *m, Figure *f, const char *name, SharesList lames, LameFrames frames, size_t base, Pose g) {
    const size_t first = f->joints.n, many = lames.n;
    struct Hung h = {.base = base};
    SharesList out = {0};
    for (size_t l = 0; l < frames.n; l++) {
        // One that goes far round turns on the rivets at its sides; one that covers a thigh on its straps.
        const LameFrame *fr = &frames.p[l];
        float wide = len(sub(fr->sides[0], fr->sides[1]));
        V3 mid = mul(add(fr->sides[0], fr->sides[1]), 0.5f);
        float round = len(sub(mul(add(fr->top[0], fr->top[1]), 0.5f), mid));
        const V3 *by = round > wide * 0.3f && wide > 0.2f ? fr->sides : fr->top;
        V3 at = mul(add(by[0], by[1]), 0.5f), about = unit(sub(by[1], by[0])), c = v3(0.f, 0.f, 0.f);
        // Its lower edge goes outward as it turns: away from the middle of the body.
        for (size_t i = 0; i < fr->inner.n; i++) c = add(c, fr->inner.p[i]);
        V3 d = sub(mul(c, 1.f / (float)fr->inner.n), AT(g, main_bone(&AT(lames, 0))).t), out_ = unit(v3(d.c[0], d.c[1], 0.f));
        if (dot(cross(about, sub(fr->low, at)), out_) < 0.f) about = mul(about, -1.f);
        size_t up = l ? first + l - 1 : base;
        Trs here = trs_at(at), above = up < g.n ? g.p[up] : member_at(f, rig_rest(m, f), up);
        PUSH(m, f->joints, (Joint){title_of(m, name, l, true), up, trs_from(&here, &above)});
        V3 low = sub(fr->low, at), lap = v3(0.f, 0.f, 0.f);
        if (l) { V3 down = unit(low); lap = mul(down, mostf(dot(sub(frames.p[l - 1].low, at), down), 0.f)); }
        bool sided = same_place(by[0], fr->sides[0]) && same_place(by[1], fr->sides[1]);
        Leaf leaf = {.joint = first + l, .axis = about, .low = low, .lap = lap, .most = to_radians(sided ? 24.f : !l ? 100.f : 55.f)};
        for (size_t i = 0; i < fr->inner.n; i++) PUSH(m, leaf.inner, sub(fr->inner.p[i], at));
        PUSH(m, h.leaves, leaf);
    }
    // Which lies under which, and a point behind both to look from.
    for (size_t l = 1; l < many; l++) if (AT(frames, l - 1).over.n) PUSH(m, h.laps, (LeafLap){{.up = first + l - 1, .low = first + l, .over = frames.p[l - 1].over, .pts = AT(frames, l).under, .give = {1.f, 0.f}}, middle_of(&frames.p[l])});
    PUSH(m, f->hung, h);
    for (size_t l = 0; l < many; l++) PUSH(m, out, one_share(m, first + l));
    return out;
}
SharesList harness_add_to(Mem *m, Figure *f, const char *name, SharesList lames, LameFrames frames, bool hang, size_t on) {
    Pose g = rig_stands(m, f);
    const size_t many = lames.n;
    if (hang) return hangs_so(m, f, name, lames, frames, on != NO_BONE ? on : main_bone(&AT(lames, 0)), g);
    SharesList out = {0};
    if (!strcmp(name, "visor")) {
        // It turns on its pivots, by no clip but one that says so.
        size_t up = main_bone(&AT(lames, 0));
        Trs at = trs_at(mul(add(AT(frames, 0).sides[0], frames.p[0].sides[1]), 0.5f));
        PUSH(m, out, one_share(m, f->joints.n));
        PUSH(m, f->joints, (Joint){name, up, trs_from(&at, &AT(g, up))});
        return out;
    }
    Words plains = moved_plains(m, f);
    Askeds asked = {0};
    for (size_t l = 0; l < many; l++) {
        const Shares *w = &lames.p[l];
        Asked q = {0};
        const Share *a = NULL, *b = NULL;                       // the most and the next
        for (size_t i = 0; i < w->n; i++) {
            const Share *x = &w->p[i];
#define MORE(x, y) (!(y) || rank((x)->by) > rank((y)->by) || (rank((x)->by) == rank((y)->by) && (x)->bone < (y)->bone))
            if (MORE(x, a)) { b = a; a = x; } else if (MORE(x, b)) b = x;
#undef MORE
        }
        if (b) {
            float share = b->by / (a->by + b->by);
            if (!(share < 0.02f)) {
                if (above_it(f, a->bone, b->bone)) q = (Asked){true, {a->bone, b->bone}, share};
                else if (above_it(f, b->bone, a->bone)) q = (Asked){true, {b->bone, a->bone}, 1.f - share};
            }
        }
        PUSH(m, asked, q);
    }
    // The last goes all the way with its bone, and gives under the one before it as the others do.
    if (many > 1 && asked.p[many - 2].is && !asked.p[many - 1].is && main_bone(&lames.p[many - 1]) == asked.p[many - 2].of[1]) { asked.p[many - 1] = asked.p[many - 2]; asked.p[many - 1].share = 1.f; }
#define IS_BALL(j) starts_with(AT(plains, j), "ball_")
    const bool foot = many && asked.p[many - 1].is && AT(frames, many - 1).skin.n && IS_BALL(asked.p[many - 1].of[1]);
    // Over a foot the first gives too: what the toes push up goes up all the row of them, for the shoe under it does not go down.
    if (foot && !asked.p[0].is) { asked.p[0] = asked.p[many - 1]; asked.p[0].share = 0.f; }
    const size_t start = f->slides.n;
    struct SlideMore *head = NULL;
    for (size_t l = 0; l < many; l++) {
        Asked *q = &asked.p[l];
        if (!q->is) { PUSH(m, out, one_share(m, main_bone(&lames.p[l]))); continue; }
        struct SlideMore *more = more_of(m);
        *more = (struct SlideMore){0};
        if (l < frames.n && frames.p[l].skin.n && IS_BALL(q->of[1])) {
            // A foot bends in one place, not all along it: each lame turns by what the foot or the shoe under it does, and gives over what
            // comes up there.
            const LameFrame *fr = &frames.p[l];
            float sum = -0.f;
            for (size_t i = 0; i < fr->skin.n; i++) {
                const Shares *w = &fr->skin.p[i];
                float toes = 0.f, sole = 0.f;
                for (size_t k = 0; k < w->n; k++) { size_t j = w->p[k].bone; if (j == q->of[1] || above_it(f, q->of[1], j)) toes += w->p[k].by; else if (j == q->of[0]) sole += w->p[k].by; }
                sum += toes / mostf(toes + sole, 1e-6f);
            }
            q->share = sum / (float)fr->skin.n;
            // Out is away from the line it stands round.
            for (size_t i = 0; i < fr->inner.n && i < fr->skin.n; i++) {
                V3 p = fr->inner.p[i], mid = fr->low;
                float best = 0.f;
                for (size_t k = 0; k < fr->rows.n; k++) { float d = len(sub(fr->rows.p[k].c[0], p)); if (!k || rank(d) < rank(best)) { best = d; mid = fr->rows.p[k].c[0]; } }
                V3 way = unit(sub(p, mid));
                PUSH(m, more->soft, (Soft){sub(p, mul(way, fr->off)), way, fr->off, fr->skin.p[i]});
            }
        }
        // About the joint the two share.
        Trs at = trs_at(AT(g, q->of[1]).t);
        size_t own = f->joints.n;
        PUSH(m, f->joints, (Joint){title_of(m, name, l, many > 1), q->of[0], trs_from(&at, &AT(g, q->of[0]))});
        PUSH(m, f->slides, (struct Slide){own, {q->of[0], q->of[1]}, q->share, more});
        if (f->slides.n == start + 1) head = more;
        PUSH(m, out, one_share(m, own));
    }
#undef IS_BALL
    const bool held = many && !asked.p[many - 1].is;
    for (size_t l = 1; l < many && head; l++) {
        const bool before = asked.p[l - 1].is, own = asked.p[l].is;
        if (!(before || own) || !AT(frames, l - 1).over.n) continue;
        Lap lap = {.up = out.p[l - 1].p[0].bone, .low = out.p[l].p[0].bone, .over = frames.p[l - 1].over, .pts = AT(frames, l).under, .give = {0.25f, 0.75f}};
        if (!own || foot) { lap.give[0] = 1.f; lap.give[1] = 0.f; }
        else if (!before) { lap.give[0] = 0.f; lap.give[1] = 1.f; }
        else if (held || l > 1) lap.give[0] = lap.give[1] = 0.5f;
        PUSH(m, head->laps, lap);
    }
    return out;
}
void harness_over_edge(Mem *m, Figure *f, size_t joint, const LameFrame *frame, size_t low, Tri3s outer) {
    // With those of its own plate, where it has some: what the one takes the other is to know of.
    size_t own = NO_BONE;
    for (size_t i = 0; i < f->slides.n && own == NO_BONE; i++) if (f->slides.p[i].joint == joint) own = i;
    if (own == NO_BONE) return;
    for (size_t i = 0; i < f->slides.n; i++) {
        const struct SlideMore *o = f->slides.p[i].more;
        bool is = false;
        for (size_t k = 0; o && k < o->laps.n; k++) is |= o->laps.p[k].low == joint || o->laps.p[k].up == joint;
        if (is) { own = i; break; }
    }
    V3 from = middle_of(frame);
    V3s mids = {0};
    for (size_t i = 0; i < outer.n; i++) PUSH(m, mids, mul(add(add(outer.p[i].p[0], outer.p[i].p[1]), outer.p[i].p[2]), 1.f / 3.f));
    V3s pts = slip_beneath(m, frame->over, from, mids);
    if (pts.n <= 3) return;
    const struct SlideMore *was = f->slides.p[own].more;
    struct SlideMore *more = more_of(m);
    *more = (struct SlideMore){0};
    if (was) { more->soft = was->soft; for (size_t k = 0; k < was->laps.n; k++) PUSH(m, more->laps, was->laps.p[k]); }
    PUSH(m, more->laps, (Lap){.up = joint, .low = low, .over = frame->over, .pts = pts, .give = {1.f, 0.f}, .has_from = true, .from = from});
    f->slides.p[own].more = more;
}
struct Hung harness_plumb(Mem *m, Joints joints, size_t joint, size_t up, V3 at, V3 side, V3s pts) {
    Pose rest = {0}, g = {0};
    for (size_t j = 0; j < joints.n; j++) PUSH(m, rest, joints.p[j].rest);
    rig_globals(m, &joints, rest, &g);
    Trs here = trs_at(at);
    AT(joints, joint).rest = trs_from(&here, &AT(g, up));
    // What of it is nearest the body, all down it, in three widths: a pouch lies on its two corners as often as on its middle.
    enum { BINS = 24, WIDE = 3 };
    V3 y = cross(ZWAY, side), inner[BINS * WIDE];
    bool is[BINS * WIDE] = {0};
    float lo = 0.f, hi = -0.05f, from = FLT_MAX, to = -FLT_MAX;
    for (size_t i = 0; i < pts.n; i++) { V3 p = sub(pts.p[i], at); lo = leastf(lo, p.c[2]); hi = mostf(hi, p.c[2]); from = leastf(from, dot(p, side)); to = mostf(to, dot(p, side)); }
    for (size_t i = 0; i < pts.n; i++) {
        V3 p = sub(pts.p[i], at);
        if (!(p.c[2] < -0.03f)) continue;
        size_t k = place((double)((p.c[2] - lo) / mostf(hi - lo, 1e-6f) * (float)BINS)), x = place((double)((dot(p, side) - from) / mostf(to - from, 1e-6f) * (float)WIDE));
        size_t w = (k < BINS - 1 ? k : BINS - 1) * WIDE + (x < WIDE - 1 ? x : WIDE - 1);
        if (!is[w] || dot(p, y) > dot(inner[w], y)) { is[w] = true; inner[w] = p; }
    }
    Leaf leaf = {.joint = joint, .axis = mul(side, -1.f), .low = v3(0.f, 0.f, leastf(lo, -0.1f)), .most = 1.2f};
    for (size_t w = 0; w < BINS * WIDE; w++) if (is[w]) PUSH(m, leaf.inner, inner[w]);
    struct Hung h = {.base = up, .over = true};
    PUSH(m, h.leaves, leaf);
    return h;
}

// ---- what they keep clear of
typedef struct { V3 c[2]; } Bone;
/// What a point is outside of, less than 0 when it is in it: the sides of a thigh and what is worn on it. round: the bones it lies round.
typedef struct { size_t joint; Bvh tree; Bone round[2]; int rounds; } LegWall;
LIST(LegWall, LegWalls);
LIST(Tri3s, TrisOf);
/// How far a point is outside of it, less than 0 in it. A plate is an open shell, so its own faces do not say: in is what has some of it
/// further out from the bone. Over the edge of a plate, however near the leg, nothing is.
static bool wall_far(const LegWall *w, V3 q, float *out) {
    Near n;
    if (!bvh_nearest(&w->tree, q, 0.12f, &n)) return false;
    V3 way = v3(0.f, 0.f, 0.f);
    float best = 0.f;
    for (int i = 0; i < w->rounds; i++) {
        V3 a = w->round[i].c[0], e = sub(w->round[i].c[1], a);
        V3 to = sub(q, add(a, mul(e, withinf(dot(sub(q, a), e) / mostf(dot(e, e), 1e-12f), 0.f, 1.f))));
        if (!i || rank(len(to)) < rank(best)) { best = len(to); way = to; }
    }
    *out = -n.d;
    if (!w->rounds || !(best > 1e-4f)) return true;
    V3 o = unit(way);
    Hit h;
    if (!bvh_ray(&w->tree, add(q, mul(o, 0.06f)), mul(o, -1.f), 0.06f, &h)) *out = n.d;
    return true;
}
static const Ids *layer(const Mesh *m, const char *name) { return member_layer(m, name); }
/// The legs, a bone at a time: what goes with each as if it were stiff. A plate over the knee has a bone of its own, and rises as that bends.
static LegWalls walls_of(Mem *m, const Figure *f, Words plains, Pose rest, unsigned threads) {
    const size_t n = f->joints.n;
    Flags own = {0};
    SIZED(m, own, n);
    FILL(own, 0);
    for (size_t h = 0; h < f->hung.n; h++) for (size_t i = 0; i < f->hung.p[h].leaves.n; i++) AT(own, f->hung.p[h].leaves.p[i].joint) = 1;
    // A helper goes for the bone it helps.
    Ats leg = {0};
    for (size_t j = 0; j < n; j++) {
        size_t at = own.p[j] ? NO_BONE : j, slid = NO_BONE, is = NO_BONE;
        for (; at != NO_BONE; at = f->joints.p[at].parent) {
            for (size_t i = 0; i < f->slides.n && slid == NO_BONE; i++) if (f->slides.p[i].joint == at) slid = at;
            const char *p = plains.p[at];
            if (is_thigh(p) || !strcmp(p, "calf_l") || !strcmp(p, "calf_r")) { is = slid != NO_BONE ? slid : at; break; }
            if (starts_with(p, "foot")) break;
        }
        PUSH(m, leg, is);
    }
    const Ids *plate = layer(&f->mesh, "plate"), *swing = layer(&f->mesh, "swing"), *worn = layer(&f->mesh, "worn");
    TrisOf by = {0};
    SIZED(m, by, n);
    FILL(by, (Tri3s){0});
    Tris tris = dress_tris(m, &f->mesh);
    for (size_t t = 0; t < tris.n; t++) {
        if ((plate && AT(*plate, t) == UINT32_MAX) || (swing && AT(*swing, t) > 0) || (worn && AT(*worn, t) % 2 == 1)) continue;
        // Skin of the seat and the groin that goes with the trunk as much as with the leg does not swing out as that does.
        const uint32_t *v = tris.p[t].v;
        size_t j = AT(leg, AT(f->skin, v[0]).c[0].bone);
        if (j == NO_BONE) continue;
        bool less = false;
        for (int k = 0; k < 3 && !less; k++) { const Hang *h = &AT(f->skin, v[k]); float s = -0.f; for (int q = 0; q < HANGS; q++) s += AT(leg, h->c[q].bone) != NO_BONE ? h->c[q].by : 0.f; less = s < 0.8f; }
        if (less) continue;
        PUSH(m, by.p[j], (Tri3){{AT(f->mesh.at, v[0]), AT(f->mesh.at, v[1]), AT(f->mesh.at, v[2])}});
    }
    LegWalls o = {0};
    for (size_t j = 0; j < n; j++) {
        if (!by.p[j].n) continue;
        LegWall w = {.joint = j, .tree = bvh_new(m, by.p[j], threads), .rounds = 1};
        size_t of[2] = {j, j};
        for (size_t i = 0; i < f->slides.n; i++) if (f->slides.p[i].joint == j) { of[0] = f->slides.p[i].of[0]; of[1] = f->slides.p[i].of[1]; w.rounds = 2; break; }
        for (int k = 0; k < w.rounds; k++) { size_t next = child_of(f, plains, of[k], "calf", "foot"); w.round[k] = (Bone){{AT(rest, of[k]).t, AT(rest, next == NO_BONE ? of[k] : next).t}}; }
        PUSH(m, o, w);
    }
    return o;
}
/// The lames of one that hangs, for what hangs over it: a pouch lies on a tasset, and goes with it.
static void walls_over(Mem *m, const Figure *f, Words plains, Pose rest, const struct Hung *h, unsigned threads, LegWalls *o) {
    const Ids *plate = layer(&f->mesh, "plate");
    if (!plate) return;
    Tris all = dress_tris(m, &f->mesh);
    for (size_t k = 0; k < h->leaves.n; k++) {
        size_t joint = h->leaves.p[k].joint;
        Tri3s tris = {0};
        for (size_t t = 0; t < all.n; t++) { const uint32_t *v = all.p[t].v; if (AT(*plate, t) != UINT32_MAX && AT(f->skin, v[0]).c[0].bone == joint) PUSH(m, tris, (Tri3){{AT(f->mesh.at, v[0]), AT(f->mesh.at, v[1]), AT(f->mesh.at, v[2])}}); }
        // Round the thigh on its side.
        LegWall w = {.joint = joint};
        float best = 0.f;
        for (size_t j = 0; j < f->joints.n; j++) {
            if (!is_thigh(plains.p[j])) continue;
            size_t c = child_of(f, plains, j, "calf", NULL);
            if (c == NO_BONE) continue;
            float d = len(sub(AT(rest, j).t, AT(rest, joint).t));
            if (!w.rounds || rank(d) < rank(best)) { best = d; w.rounds = 1; w.round[0] = (Bone){{rest.p[j].t, AT(rest, c).t}}; }
        }
        if (!w.rounds || !tris.n) continue;
        w.tree = bvh_new(m, tris, threads);
        PUSH(m, *o, w);
    }
}

// ---- where they are in a clip
/// A lame that finds another place to give to from one frame to the next goes there over some: it has weight.
static void calm(Mem *m, Clip *c, size_t j) {
    const int64_t n = (int64_t)c->frames.n;
    if (n < 5) return;
#define NEXT_TO(i, d) (size_t)(c->looped ? remi((i) + (d), n - 1) : (i) + (d) < 0 ? 0 : (i) + (d) > n - 1 ? n - 1 : (i) + (d))
    Pose was = {0};
    Flags leaps = {0};
    for (size_t i = 0; i < c->frames.n; i++) PUSH(m, was, AT(c->frames.p[i], j));
    for (int64_t i = 0; i < n; i++) PUSH(m, leaps, quat_degrees(quat_mul(quat_inv(was.p[NEXT_TO(i, 0)].r), was.p[NEXT_TO(i, 1)].r)) > LEAP);
    static const float BY[7] = {1.f, 6.f, 15.f, 20.f, 15.f, 6.f, 1.f};
    for (int64_t i = 0; i < n; i++) {
        bool any = false;
        for (int64_t d = -4; d <= 3; d++) any |= leaps.p[NEXT_TO(i, d)];
        if (!any) continue;
        V3 t = v3(0.f, 0.f, 0.f);
        Quat r = {0};
        for (int64_t d = -3; d <= 3; d++) {
            const Trs *x = &was.p[NEXT_TO(i, d)];
            float w = BY[d + 3] / 64.f * (quat_dot(x->r, was.p[i].r) < 0.f ? -1.f : 1.f);
            t = add(t, mul(x->t, fabsf(w)));
            for (int k = 0; k < 4; k++) r.c[k] += x->r.c[k] * w;
        }
        c->frames.p[i].p[j] = (Trs){t, quat_norm(r), was.p[i].s};
    }
#undef NEXT_TO
}
LIST(LapUnders, LapUndersList);
typedef struct { const Figure *f; Clip *c; Pose rest; LapUndersList laps; } Sliding;
static void sliding(void *of, size_t from, size_t to) {
    Sliding *o = of;
    const Slides *s = &o->f->slides;
    Mem own;
    mem_open(&own);
    Pose g = {0};
    for (size_t n = from; n < to; n++) {
        Pose p = o->c->frames.p[n];
        rig_globals(&own, &o->f->joints, p, &g);
        for (size_t i = 0; i < s->n; i++) harness_put(&s->p[i], g, o->rest);
        for (size_t i = 0; i < s->n; i++) lift(&s->p[i], g, o->rest);
        for (size_t i = 0; i < o->laps.n; i++) if (o->laps.p[i].n) slip_settle(o->laps.p[i], g, o->rest);
        for (size_t i = 0; i < s->n; i++) { size_t j = s->p[i].joint; Trs t = trs_from(&AT(g, j), &AT(g, s->p[i].of[0])); t.s = o->f->joints.p[j].rest.s; AT(p, j) = t; }
    }
    mem_close(&own);
}
typedef struct { float angle, off, by; } Want;
LIST(Want, Wants);
typedef struct {
    const Figure *f; const struct Hung *h; const Leaf *leaf; size_t k;
    Pose rest; LegWalls walls; Flags mine; Poses all, back; Floats lifted; Quats aside; size_t hips; float side;
    Pose above; Trs own; float gap, least; const float *raised; bool three; Wants want; Clip *c; size_t n;
} Hanging;
static Trs stands_from(const Hanging *o, size_t i) { Trs g = trs_then(&o->above.p[i], &o->own); if (!o->k) g.r = quat_norm(quat_mul(g.r, o->aside.p[i])); return g; }
/// Swung in it turns on its straps, at its upper edge; swung out on the edge of the one above that lies on it, so that what is tucked in under
/// that goes further in, not out through it.
static Trs stands_at(const Hanging *o, size_t i, float angle, float off) {
    Trs g = stands_from(o, i);
    Quat by = quat_axis(o->leaf->axis, angle);
    V3 out = quat_turn(g.r, unit(cross(o->leaf->axis, o->leaf->low))), on = v3(0.f, 0.f, 0.f);
    if (angle > 0.f) on = quat_turn(g.r, sub(o->leaf->lap, quat_turn(by, o->leaf->lap)));
    return (Trs){add(add(g.t, on), mul(out, off)), quat_norm(quat_mul(g.r, by)), g.s};
}
/// How far all of its inner side is outside of what counts; `back`: the way of each back to rest, or NULL.
static float clear_at(const Hanging *o, const Trs *at, const Trs *back) {
    float best = FLT_MAX;
    for (size_t p = 0; p < o->leaf->inner.n; p++) {
        V3 q = trs_point(at, o->leaf->inner.p[p]);
        for (size_t w = 0; w < o->walls.n; w++) { float d; if (o->mine.p[w] && wall_far(&o->walls.p[w], back ? trs_point(&back[w], q) : q, &d)) best = leastf(best, d); }
    }
    return best;
}
static float clear_so(const Hanging *o, size_t i, float angle, float off) { Trs t = stands_at(o, i, angle, off); return clear_at(o, &t, o->back.p[i].p); }
static Want wanted(const Hanging *o, size_t i) {
    const Leaf *l = o->leaf;
    const Trs *r = &AT(o->rest, l->joint);
    // Down, as it hung when it was made, however the body leans; it keeps the slope it had at rest from straight down.
    Trs g = stands_from(o, i);
    V3 ax = quat_turn(g.r, l->axis), now = quat_turn(g.r, l->low), plumb = v3(0.f, 0.f, -1.f), low = quat_turn(r->r, l->low), a_ = quat_turn(r->r, l->axis);
    float slope = angle_of(flat_on(plumb, a_), flat_on(low, a_), a_);
    V3 down = flat_on(plumb, ax);
    float by = len(down) < 0.2f ? 0.f : angle_of(flat_on(now, ax), down, ax) + slope;
    size_t on = AT(o->f->joints, l->joint).parent;
    float up = leaf_turned(l, &o->above.p[i], &AT(o->rest, on == NO_BONE ? o->h->base : on), &AT(o->all.p[i], o->hips), &AT(o->rest, o->hips), r);
    // Where the one it hangs from is lifted further than its own leg, by the other one, it falls back onto that.
    float most_ = leastf(l->most, mostf(o->lifted.p[i] - up, o->least));
    by = mostf(withinf(by, o->least, l->most * 0.5f), leastf(o->raised[i], most_));
    if (clear_so(o, i, by, 0.f) >= o->gap) return (Want){by, 0.f, by};
    // Lames that go round both thighs lie close under one another: further off one would go out through the one above. The least it can do:
    // turn, or give a little on its straps where a corner would need it to swing far out.
    static const float OFFS[4] = {0.f, 0.003f, 0.006f, 0.010f};
    const float step = to_radians(3.f);
    bool has = false;
    float cost = 0.f;
    Want best = {0.f, 0.f, by};
    for (int k = 0; k < (o->three ? 3 : 4); k++) {
        const float off = OFFS[k], dear = off * 22.f;
        float a = by;
        while (a < most_ && (!has || a - by + dear < cost) && clear_so(o, i, a, off) < o->gap) a += step;
        if (a >= most_ || (has && a - by + dear >= cost)) continue;
        if (a > by) {
            float lo = a - step, hi = a;
            for (int q = 0; q < 5; q++) { float mid = (lo + hi) / 2.f; if (clear_so(o, i, mid, off) < o->gap) lo = mid; else hi = mid; }
            a = hi;
        }
        if (!has || a - by + dear < cost) { has = true; cost = a - by + dear; best.angle = a; best.off = off; }
    }
    if (has) return best;
    // As far as it turns is not enough (its sides only slide along what they are near): the least turn that gives about as much as any. Closer
    // than it likes is no matter; only when it would go in do its straps give.
    most_ = leastf(most_, mostf(o->lifted.p[i] - IN_VAIN - up, by));
    float at[9], much[9], top = -FLT_MAX;
    for (int q = 0; q <= 8; q++) { at[q] = by + mostf(most_ - by, 0.f) * (float)q / 8.f; much[q] = clear_so(o, i, at[q], 0.f); top = mostf(top, much[q]); }
    best.angle = by;
    for (int q = 0; q <= 8; q++) if (much[q] >= leastf(top, IN) - 0.0006f) { best.angle = at[q]; break; }
    const float in = leastf(IN, o->gap), still = clear_so(o, i, best.angle, 0.f);
    if (still >= in) return best;
    for (int q = 1; q <= GIVE; q++) { best.off = (float)q * 0.0025f; if (clear_so(o, i, best.angle, best.off) >= in) return best; }
    if (!(clear_so(o, i, best.angle, (float)GIVE * 0.0025f) > still + 0.002f)) best.off = 0.f;
    return best;
}
static void wanting(void *of, size_t from, size_t to) { Hanging *o = of; for (size_t i = from; i < to; i++) o->want.p[i] = wanted(o, i); }
static void placed(void *of, size_t from, size_t to) {
    Hanging *o = of;
    Mem own;
    mem_open(&own);
    Pose rest = o->rest;
    for (size_t i = from; i < to; i++) {
        Pose g = {0};
        rig_globals(&own, &o->f->joints, o->c->frames.p[i], &g);
        copy(o->all.p[i].p, g.p, g.n * sizeof *g.p);
        for (size_t w = 0; w < o->walls.n; w++) { size_t j = o->walls.p[w].joint; o->back.p[i].p[w] = from_rest(&AT(rest, j), &AT(g, j)); }
    }
    mem_close(&own);
}
/// It has weight: it neither leaps up nor drops at once, and is never lower than it may be.
static Floats even(Mem *m, Floats v, bool round, int64_t r) {
    const int64_t n = (int64_t)v.n;
#define ROUND(list, i) (list).p[round ? remi(i, n - 1) : (i) < 0 ? 0 : (i) > n - 1 ? n - 1 : (i)]
    Floats wide_ = {0}, one = {0}, out = {0};
    for (int64_t i = 0; i < n; i++) { float x = -FLT_MAX; for (int64_t d = -r; d <= r; d++) x = mostf(x, ROUND(v, i + d)); PUSH(m, wide_, x); }
    for (int64_t i = 0; i < n; i++) { float s = -0.f; for (int64_t d = -r; d <= r; d++) s += ROUND(wide_, i + d); PUSH(m, one, s / (float)(2 * r + 1)); }
    for (int64_t i = 0; i < n; i++) { float s = -0.f; for (int64_t d = -1; d <= 1; d++) s += ROUND(one, i + d); PUSH(m, out, mostf(s / 3.f, v.p[i])); }
#undef ROUND
    return out;
}
static void raise_to(FloatsList raised, FloatsList turned, size_t k, size_t i, float to, bool *more) {
    raised.p[k].p[i] -= to - turned.p[k - 1].p[i];
    raised.p[k - 1].p[i] = mostf(raised.p[k - 1].p[i], to);
    *more = true;
}
static void hanging(const Figure *f, Clip *c, const struct Hung *h, Words plains, Pose rest, LegWalls walls, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    const size_t n = c->frames.n, leaves = h->leaves.n;
    Hanging o = {.f = f, .h = h, .rest = rest, .walls = walls, .c = c, .n = n, .side = side_of(h, rest)};
    // Where each bone is, and the way from there back to rest, a frame.
    SIZED(m, o.all, n);
    SIZED(m, o.back, n);
    FILL(o.all, (Pose){0});
    FILL(o.back, (Pose){0});
    for (size_t i = 0; i < n; i++) { SIZED(m, o.all.p[i], f->joints.n); SIZED(m, o.back.p[i], walls.n); }
    share(n, 4, threads, placed, &o);
    // What hangs before one leg goes out of the way of that one. The other goes past beside it: no turn would help against that.
    for (size_t w = 0; w < walls.n; w++) PUSH(m, o.mine, AT(rest, walls.p[w].joint).t.c[0] * o.side >= -1e-3f);
    // How far the leg under it is turned against the hips. A plate lies on a thigh turned about as far as that is: one that goes further to be
    // rid of the last corner stands up like a wing. Told about its own hinge: a leg that goes back lifts nothing off the front, and what lies
    // across both goes with the higher one.
    o.hips = moved_find(plains, "pelvis");
    if (o.hips == NO_BONE) o.hips = h->base;
    Thighs legs = legs_of(m, h, f, plains, rest);
    for (size_t i = 0; i < n; i++) PUSH(m, o.lifted, lifted_by(h, o.all.p[i], rest, o.hips, legs));
    // One before a single thigh goes to the side with it: turned out alone it would have to stand off far to be clear of a leg set apart.
    for (size_t i = 0; i < n; i++) {
        Quat q = STILL;
        if (legs.n == 1 && !h->over && leaves) {
            size_t a = legs.p[0].c[0], b = legs.p[0].c[1];
            const Pose g = o.all.p[i];
            V3 way = unit(cross(h->leaves.p[0].axis, h->leaves.p[0].low));
            V3 was = sub(rest.p[b].t, rest.p[a].t), now = quat_turn(quat_inv(turned_from(&AT(g, o.hips), &AT(rest, o.hips))), sub(g.p[b].t, g.p[a].t));
            q = quat_axis(way, withinf(angle_of(flat_on(was, way), flat_on(now, way), way), -ASIDE, ASIDE));
        }
        PUSH(m, o.aside, q);
    }
    const bool round = c->looped && n > 4;
    int64_t r = (int64_t)roundf(c->fps * 0.07f);
    if (r < 1) r = 1;
    // Where the lowest lame has to go over the lip of a knee's plate those above it rise with it: it does not stand up alone.
    FloatsList raised = {0}, began = {0};
    for (size_t k = 0; k < leaves; k++) { Floats x = {0}; SIZED(m, x, n); FILL(x, -FLT_MAX); PUSH(m, raised, x); }
    LapUnders laps = {0};
    for (size_t i = 0; i < h->laps.n; i++) { LapUnder u; if (slip_new(m, &h->laps.p[i].lap, h->laps.p[i].at, &u)) PUSH(m, laps, u); }
    SIZED(m, o.want, n);
    bool onto = false;
    for (size_t i = 0; i < f->hung.n; i++) onto |= harness_gives(&f->hung.p[i], h->base);
    for (int pass = 0; pass < 5; pass++) {
        o.above = (Pose){0};
        for (size_t i = 0; i < n; i++) PUSH(m, o.above, AT(o.all.p[i], h->base));
        FloatsList turned = {0};
        Poses stood = {0};
        for (size_t k = 0; k < leaves; k++) {
            const Leaf *l = o.leaf = &h->leaves.p[k];
            o.k = k;
            o.own = AT(f->joints, l->joint).rest;
            // What it cannot help at rest is no reason to lift it.
            o.gap = leastf(GAP, clear_at(&o, &AT(rest, l->joint), NULL) - 0.0005f);
            // One whose straps are on another that hangs falls back as far as that is lifted.
            o.least = k ? -0.2f : onto ? -1.7f : -0.1f;
            o.raised = raised.p[k].p;
            o.three = false;
            for (size_t i = 0; i < h->laps.n; i++) o.three |= o.side == 0.f && h->laps.p[i].lap.low == l->joint;
            share(n, 1, threads, wanting, &o);
            Floats angles = {0}, offs = {0};
            for (size_t i = 0; i < n; i++) { PUSH(m, angles, o.want.p[i].angle); PUSH(m, offs, o.want.p[i].off); }
            angles = even(m, angles, round, r);
            offs = even(m, offs, round, r);
            Pose now = {0};
            for (size_t i = 0; i < n; i++) PUSH(m, now, stands_at(&o, i, angles.p[i], offs.p[i]));
            o.above = now;
            for (size_t i = 0; i < n; i++) {
                Trs from = k ? member_at(f, c->frames.p[i], h->leaves.p[k - 1].joint) : AT(o.all.p[i], h->base), to = trs_from(&now.p[i], &from);
                to.s = o.own.s;
                AT(c->frames.p[i], l->joint) = to;
            }
            PUSH(m, turned, angles);
            PUSH(m, stood, now);
        }
        bool more = false;
        if (!pass) began = turned;
        // Which lies through the one above pushes that one round on its straps, and hangs from it as before.
        for (size_t u = 0; u < laps.n; u++) {
            size_t k = 0;
            const Lap *lap = laps.p[u].lap;
            while (k < leaves && h->leaves.p[k].joint != lap->low) k++;
            if (k == leaves) continue;
            const Leaf *up = &AT(h->leaves, k - 1);
            for (size_t i = 0; i < n; i++) {
                float by = slip_lacks(&laps.p[u], &stood.p[k].p[i], &stood.p[k - 1].p[i], &AT(rest, lap->low), &AT(rest, lap->up)), was = turned.p[k - 1].p[i];
                float to = leastf(leastf(was + by / mostf(len(up->low), 0.03f), up->most * 0.7f), began.p[k - 1].p[i] + PUSHED);
                if (by > 1e-3f && to > was) raise_to(raised, turned, k, i, to, &more);
            }
        }
        // From the last up, each hanging from the one it raises: what that rises it need not turn itself, or the angles of all of them add up.
        for (size_t k = leaves; k-- > 1;) for (size_t i = 0; i < n; i++) {
            float past = turned.p[k].p[i] - STANDS, was = turned.p[k - 1].p[i], to = leastf(was + past * 0.5f, h->leaves.p[k - 1].most * 0.7f);
            if (past > 0.02f && to > was) raise_to(raised, turned, k, i, to, &more);
        }
        if (!more) break;
    }
    mem_close(&own);
}
void harness_drive(Mem *m, const Figure *f, Clip *c, unsigned threads) {
    if (!f->slides.n && !f->hung.n) return;
    // A clip made before they were: at rest first.
    for (size_t i = 0; i < c->frames.n; i++) for (size_t j = c->frames.p[i].n; j < f->joints.n; j++) PUSH(m, c->frames.p[i], f->joints.p[j].rest);
    Mem own;
    mem_open(&own);
    Pose rest = rig_stands(&own, f);
    if (f->slides.n) {
        Sliding o = {.f = f, .c = c, .rest = rest};
        for (size_t s = 0; s < f->slides.n; s++) {
            const struct Slide *l = &f->slides.p[s];
            LapUnders laps = {0};
            for (size_t i = 0; l->more && i < l->more->laps.n; i++) { LapUnder u; if (slip_new(&own, &l->more->laps.p[i], AT(rest, l->of[1]).t, &u)) PUSH(&own, laps, u); }
            PUSH(&own, o.laps, laps);
        }
        share(c->frames.n, 2, threads, sliding, &o);
        for (size_t s = 0; s < f->slides.n; s++) {
            size_t j = f->slides.p[s].joint;
            bool is = false;
            for (size_t k = 0; k < f->slides.n; k++) { const struct SlideMore *x = f->slides.p[k].more; for (size_t i = 0; x && i < x->laps.n; i++) is |= x->laps.p[i].low == j || x->laps.p[i].up == j; }
            if (is) calm(&own, c, j);
        }
    }
    if (f->hung.n && c->frames.n) {
        Words plains = moved_plains(&own, f);
        LegWalls walls = walls_of(&own, f, plains, rest, threads), under = {0};
        for (size_t i = 0; i < f->hung.n; i++) {
            const struct Hung *h = &f->hung.p[i];
            if (h->over) { for (size_t w = 0; w < under.n; w++) PUSH(&own, walls, under.p[w]); under.n = 0; }
            hanging(f, c, h, plains, rest, walls, threads);
            if (!h->over) walls_over(&own, f, plains, rest, h, threads, &under);
        }
    }
    mem_close(&own);
}

// ---- what no smith's work does
typedef struct { size_t t; uint32_t v[3]; } LooseFace;
LIST(LooseFace, LooseFaces);
typedef struct { float by; size_t t, i; bool is; } BentAt;
typedef struct { const Figure *f; Poses frames; Pose rest; LooseFaces loose; BentAt *out; } Bending;
static size_t one_bone(const Hang *h) { for (int k = 0; k < HANGS; k++) if (h->c[k].by > 0.999f) return h->c[k].bone; return NO_BONE; }
static V3 put_so(const Bending *o, Pose to, uint32_t v) {
    V3 p = AT(o->f->mesh.at, v), s = v3(0.f, 0.f, 0.f);
    const Hang *h = &AT(o->f->skin, v);
    for (int k = 0; k < HANGS; k++) if (h->c[k].by > 0.f) s = add(s, mul(trs_point(&AT(to, h->c[k].bone), p), h->c[k].by));
    return s;
}
static void bending(void *of, size_t from, size_t to_) {
    Bending *o = of;
    Mem own;
    mem_open(&own);
    Pose to = {0};
    for (size_t i = from; i < to_; i++) {
        to.n = 0;
        BentAt best = {.i = i};
        for (size_t j = 0; j < o->frames.p[i].n && j < o->rest.n; j++) PUSH(&own, to, from_rest(&o->frames.p[i].p[j], &o->rest.p[j]));
        for (size_t t = 0; t < o->loose.n; t++) for (int e = 0; e < 3; e++) {
            uint32_t a = o->loose.p[t].v[e], b = o->loose.p[t].v[(e + 1) % 3];
            float by = fabsf(len(sub(put_so(o, to, a), put_so(o, to, b))) - len(sub(o->f->mesh.at.p[a], o->f->mesh.at.p[b])));
            if (!best.is || rank(by) >= rank(best.by)) { best.is = true; best.by = by; best.t = o->loose.p[t].t; }
        }
        o->out[i] = best;
    }
    mem_close(&own);
}
RigFindings harness_strays(Mem *m, const Figure *f, const Clip *c, Poses frames, Pose rest, unsigned threads) {
    RigFindings out = {0};
    const int64_t n = (int64_t)frames.n;
    Mem own;
    mem_open(&own);
    Words plains = moved_plains(&own, f);
    const size_t hips = moved_find(plains, "pelvis");
    if (hips == NO_BONE || !n) goto done;
#define WHEN(i) (double)((float)(i) / c->fps)
    // What it is lifted by a moment before or after lifts it now: it has weight.
    const int64_t r = (int64_t)roundf(c->fps * 0.14f) + 1;
    bool wing = false;
    float worst = 0.f;
    size_t which = 0, when = 0;
    for (size_t k = 0; k < f->hung.n; k++) {
        const struct Hung *h = &f->hung.p[k];
        if (h->over) continue;
        Thighs legs = legs_of(&own, h, f, plains, rest);
        if (!legs.n) continue;
        Floats may = {0};
        for (size_t i = 0; i < frames.n; i++) {
            // Straight down in the world, however the hips lean.
            Pose g = frames.p[i];
            float lean = 0.f;
            if (h->leaves.n) {
                const Leaf *l = &h->leaves.p[0];
                V3 a = quat_turn(AT(rest, l->joint).r, l->axis), plumb = v3(0.f, 0.f, -1.f), d = quat_turn(quat_inv(turned_from(&AT(g, hips), &AT(rest, hips))), plumb);
                lean = angle_of(flat_on(plumb, a), flat_on(d, a), a);
            }
            PUSH(&own, may, mostf(lifted_by(h, g, rest, hips, legs), lean));
        }
        for (size_t q = 0; q < h->leaves.n; q++) for (int64_t i = 0; i < n; i++) {
            const Leaf *l = &h->leaves.p[q];
            Pose g = frames.p[i];
            float most_ = -FLT_MAX;
            for (int64_t d = -r; d <= r; d++) most_ = mostf(most_, may.p[c->looped && n > 4 ? remi(i + d, n - 1) : i + d < 0 ? 0 : i + d > n - 1 ? n - 1 : i + d]);
            float past = leaf_turned(l, &AT(g, l->joint), &AT(rest, l->joint), &AT(g, hips), &AT(rest, hips), &rest.p[l->joint]) - most_;
            if (past > WING && (!wing || past > worst)) { wing = true; worst = past; which = l->joint; when = (size_t)i; }
        }
    }
    if (wing) {
        const char *name = AT(f->joints, which).name;
        RigFinding o = {.check = "plate", .error = true, .message = rig_words(m, "%s stands up %.0f degrees further than the leg under it lifts it, at %.2f s", name, (double)to_degrees(worst), WHEN(when)),
                        .fix = "more room under it: out= of that plate, or without= what it catches on"};
        PUSH(m, o.of, name);
        PUSH(m, out, o);
    }
    const Ids *plate = layer(&f->mesh, "plate"), *part = layer(&f->mesh, "part"), *soft = layer(&f->mesh, "leather");
    if (!plate || !part || f->skin.n != f->mesh.at.n) goto done;
    // What hangs all on one bone cannot bend.
    Bending o = {.f = f, .frames = frames, .rest = rest};
    Tris tris = dress_tris(&own, &f->mesh);
    for (size_t t = 0; t < tris.n; t++) {
        if (!AT(*plate, t) || (soft && AT(*soft, t))) continue;
        const uint32_t *v = tris.p[t].v;
        size_t a = one_bone(&AT(f->skin, v[0])), b = one_bone(&AT(f->skin, v[1])), d = one_bone(&AT(f->skin, v[2]));
        if (a == NO_BONE || a != b || a != d) PUSH(&own, o.loose, (LooseFace){t, {v[0], v[1], v[2]}});
    }
    if (!o.loose.n) goto done;
    LIST(BentAt, BentAts);
    BentAts all = {0};
    SIZED(&own, all, frames.n);
    o.out = all.p;
    share(frames.n, 1, threads, bending, &o);
    BentAt best = all.p[0];
    for (size_t i = 1; i < all.n; i++) if (rank(all.p[i].by) >= rank(best.by)) best = all.p[i];
    if (best.by > BENT) {
        size_t of = AT(*part, best.t);
        const char *name = of < f->parts.n ? f->parts.p[of] : "";
        V3 v = AT(f->mesh.at, tris.p[best.t].v[0]);
        RigFinding x = {.check = "plate", .error = true, .message = rig_words(m, "%s bends by %.1f mm at [%.2f, %.2f, %.2f], at %.2f s: a plate is stiff", name, (double)(best.by * 1000.f), (double)v.c[0], (double)v.c[1], (double)v.c[2], WHEN(best.i)),
                        .fix = "hang all of one plate on one bone, and give a long one lames="};
        PUSH(m, x.of, name);
        PUSH(m, out, x);
    }
#undef WHEN
done:
    mem_close(&own);
    return out;
}
