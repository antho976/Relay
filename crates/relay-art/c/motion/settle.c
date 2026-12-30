#include <stdlib.h>
#include <float.h>
#include "motion/move.h"
#include "tex/eight.h"

/// `a` of the way from hardly to wholly, on a scale of how hard it pulls.
static float tight(float a, float loose, float whole_) { return expf(logf(loose) + (logf(whole_) - logf(loose)) * clamp01f(a)); }
/// A turn as a vector.
static V3 vector(Quat q) {
    if (q.c[3] < 0.f) for (int k = 0; k < 4; k++) q.c[k] = -q.c[k];
    float s = sqrtf(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2]), k = s < 1e-6f ? 2.f : 2.f * atan2f(s, q.c[3]) / s;
    return v3(q.c[0] * k, q.c[1] * k, q.c[2] * k);
}
static Quat turned_by(V3 v) { float l = len(v); return l < 1e-7f ? STILL : quat_axis(v, l); }
/// How the turn `exp(v)` goes on as `v` grows by `d`: about what.
static V3 lead_of(V3 v, V3 d) {
    float l = len(v);
    if (l < 1e-4f) return add(d, mul(cross(v, d), 0.5f));
    float a = (1.f - cosf(l)) / (l * l), b = (l - sinf(l)) / (l * l * l);
    V3 c = cross(v, d);
    return add(d, add(mul(c, a), mul(cross(v, c), b)));
}

// ---- the joints of a body and what they give
typedef struct { Mem *m; Settling *o; Words names; } Laying;
static void may_turn(Laying *l, size_t j, const V3 *axes, size_t n, const float *eases, const float (*ends)[2]) {
    size_t up = AT(l->o->f->joints, j).parent;
    Quat back = quat_inv(up == NO_BONE ? STILL : AT(l->o->rest, up).r);
    SettleGive g = {.joint = j, .from = l->o->ease.n, .n = n};
    for (size_t k = 0; k < n; k++) {
        g.axes[k] = quat_turn(back, axes[k]);
        for (int q = 0; q < 2; q++) g.ends[k][q] = to_radians(ends[k][q]);
        PUSH(l->m, l->o->ease, to_radians(eases[k]));
        PUSH(l->m, l->o->finger, 0);
    }
    PUSH(l->m, l->o->gives, g);
}
static size_t sided(const Laying *l, const char *name, int side) {
    char w[24];
    size_t n = strlen(name);
    if (n + 3 > sizeof w) return NO_BONE;
    memcpy(w, name, n);
    memcpy(w + n, side ? "_r" : "_l", 3);
    return member_find(l->names, w);
}
static size_t child(const Laying *l, size_t of, const char *with) {
    const Figure *f = l->o->f;
    for (size_t k = 0; k < f->joints.n; k++) if (f->joints.p[k].parent == of && (!with || starts_with(AT(l->names, k), with))) return k;
    return NO_BONE;
}
static void hinged(V3 a, V3 d, V3 out[3]) {
    a = unit(a);
    d = unit(sub(d, mul(a, dot(a, d))));
    out[0] = a;
    out[1] = d;
    out[2] = cross(a, d);
}
static V3 toward(const Laying *l, size_t j, size_t k) { return unit(sub(AT(l->o->rest, k).t, AT(l->o->rest, j).t)); }
#define ENDS(...) (const float[3][2]){__VA_ARGS__}
#define EASES(...) (const float[3]){__VA_ARGS__}
static const V3 OWN[3] = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}};
static const float LOOSE[3][2] = {{-400.f, 400.f}, {-400.f, 400.f}, {-400.f, 400.f}};
static void arm_gives(Laying *l, int side) {
    Settling *o = l->o;
    const Figure *f = o->f;
    size_t blade = sided(l, "clavicle", side), a = sided(l, "upperarm", side), b = sided(l, "lowerarm", side), c = sided(l, "hand", side);
    if (blade != NO_BONE) may_turn(l, blade, OWN, 3, EASES(4.f, 5.f, 5.f), LOOSE);
    if (a == NO_BONE || b == NO_BONE || c == NO_BONE) return;
    may_turn(l, a, OWN, 3, EASES(18.f, 16.f, 16.f), LOOSE);
    V3 d = toward(l, b, c), axes[3], palm;
    hinged(cross(d, v3(0.f, -1.f, 0.f)), d, axes);
    may_turn(l, b, axes, 3, EASES(24.f, 8.f, 1.2f), ENDS({-3.f, 148.f}, {-85.f, 85.f}, {-8.f, 8.f}));
    bool has = rest_palm(l->m, f, o->rest, c, &palm);
    size_t middle = child(l, c, "middle");
    V3 ahead = middle == NO_BONE ? d : toward(l, c, middle);
    // Palm toward the forearm above zero, the back of the hand below.
    hinged(has ? cross(ahead, palm) : XWAY, ahead, axes);
    may_turn(l, c, axes, 3, EASES(22.f, 8.f, 9.f), ENDS({-78.f, 80.f}, {-40.f, 40.f}, {-25.f, 35.f}));
    SettleHand *hand = &SPOT(o->hands, o->many++);
    hand->bone = c;
    for (size_t j = 0; has && j < f->joints.n; j++) {
        static const char *const FINGERS[5] = {"thumb", "index", "middle", "ring", "pinky"};
        const char *name = AT(l->names, j);
        int is = -1;
        for (int k = 0; k < 5 && is < 0; k++) if (starts_with(name, FINGERS[k])) { const char *rest = name + strlen(FINGERS[k]); if (strlen(rest) == 5 && !strcmp(rest + 3, side ? "_r" : "_l")) is = k; }
        // Bones that stand for a muscle or half a joint go with those that are keyed.
        if (is < 0 || !rig_under(f, j, c)) continue;
        size_t next = child(l, j, NULL), up = f->joints.p[j].parent;
        V3 on = next != NO_BONE ? toward(l, j, next) : up == NO_BONE ? ahead : toward(l, up, j);
        bool first = strstr(name, "_01"), thumb = is == 0;
        // A thumb folds across the palm more than into it.
        V3 about = unit(cross(on, palm));
        may_turn(l, j, &about, 1, (const float[1]){thumb ? 12.f : 26.f}, (const float[1][2]){{first && !thumb ? -45.f : -14.f, thumb ? 50.f : 95.f}});
        o->finger.p[o->finger.n - 1] = 1;
        PUSH(l->m, hand->fingers, j);
    }
}
static void leg_gives(Laying *l, int side) {
    Settling *o = l->o;
    const Figure *f = o->f;
    size_t a = sided(l, "thigh", side), b = sided(l, "calf", side), c = sided(l, "foot", side);
    if (a == NO_BONE || b == NO_BONE || c == NO_BONE) return;
    may_turn(l, a, OWN, 3, EASES(15.f, 10.f, 9.f), ENDS({-138.f, 28.f}, {-48.f, 48.f}, {-50.f, 50.f}));
    // A leg that bends the other way, as a beast's does, bends that way here too.
    V3 axes[3];
    hinged(v3(member_knee_back((const size_t[3]){a, b, c}, o->rest) ? -1.f : 1.f, 0.f, 0.f), toward(l, b, c), axes);
    may_turn(l, b, axes, 3, EASES(22.f, 5.f, 0.8f), ENDS({-2.f, 158.f}, {-28.f, 28.f}, {-4.f, 4.f}));
    may_turn(l, c, OWN, 3, EASES(16.f, 8.f, 8.f), ENDS({-42.f - f->pitch, 68.f - f->pitch}, {-28.f, 28.f}, {-30.f, 30.f}));
    size_t ball = child(l, c, "ball");
    if (ball != NO_BONE) may_turn(l, ball, OWN, 1, EASES(11.f), ENDS({-68.f + f->pitch, 32.f + f->pitch}));
}
static size_t place_of(const Settling *o, size_t j) { for (size_t i = 0; i < o->gives.n; i++) if (o->gives.p[i].joint == j) return i; return NO_BONE; }
/// A place of the skin by its bits, with how far from the bone it is and at which end.
typedef struct { uint32_t at[3]; float d; bool end; } Spot;
LIST(Spot, Spots);
static int by_place(const void *a, const void *b) { return memcmp(((const Spot *)a)->at, ((const Spot *)b)->at, sizeof(uint32_t[3])); }
static int by_rank(const void *a, const void *b) { int32_t x = rank(*(const float *)a), y = rank(*(const float *)b); return (x > y) - (x < y); }
/// Thighs, shins and trunk, as thick as their skin is.
static void flesh_of(const Laying *l) {
    static const char *const LINES[6][2] = {{"thigh_l", "calf_l"}, {"thigh_r", "calf_r"}, {"calf_l", "foot_l"}, {"calf_r", "foot_r"}, {"pelvis", "spine_03"}, {"spine_03", "neck_01"}};
    Settling *o = l->o;
    const Figure *f = o->f;
    Mem own, *m = &own;
    mem_open(m);
    for (int q = 0; q < 6; q++) {
        size_t a = member_find(l->names, LINES[q][0]), b = member_find(l->names, LINES[q][1]);
        if (a == NO_BONE || b == NO_BONE) continue;
        Flags on = {0};
        for (size_t j = 0; j < f->joints.n; j++) {
            const char *name = AT(l->names, j);
            PUSH(m, on, (j == a || (rig_under(f, j, a) && !rig_under(f, j, b))) && !starts_with(name, "clavicle") && !strstr(name, "arm") && !(starts_with(name, "thigh") && q == 4));
        }
        // A place where pictures meet, or materials, is one place, however many points a file has there.
        Spots all = {0};
        Floats thick[2] = {{0}, {0}};
        for (size_t i = 0; i < f->skin.n && i < f->mesh.at.n; i++) {
            if (!AT(on, f->skin.p[i].c[0].bone)) continue;
            ToLine t = to_segment(f->mesh.at.p[i], AT(o->rest, a).t, AT(o->rest, b).t);
            if (!(t.along > 0.02f && t.along < 0.98f && t.far < 0.3f * o->size)) continue;
            Spot s = {.d = t.far, .end = t.along > 0.5f};
            memcpy(s.at, f->mesh.at.p[i].c, sizeof s.at);
            PUSH(m, all, s);
        }
        if (all.n) qsort(all.p, all.n, sizeof *all.p, by_place);
        for (size_t i = 0; i < all.n; i++) if (!i || by_place(&all.p[i], &all.p[i - 1])) PUSH(m, thick[all.p[i].end], all.p[i].d);
        if (thick[0].n < 8 || thick[1].n < 8) continue;
        Flesh *to = &SPOT(o->flesh, o->thick++);
        *to = (Flesh){.from = a, .to = b};
        for (int k = 0; k < 2; k++) { qsort(thick[k].p, thick[k].n, sizeof(float), by_rank); to->thick[k] = AT(thick[k], thick[k].n / 3); }
    }
    mem_close(m);
}
bool settle_new(Mem *m, const Figure *f, RestParts parts, Settling *out, const char **why) {
    Settling o = {.f = f, .rest = rig_stands(m, f)};
    Laying l = {m, &o, moved_plains(m, f)};
    size_t many = f->joints.n;
    o.pelvis = member_find(l.names, "pelvis");
    if (o.pelvis == NO_BONE) { *why = "a body with a pelvis is needed"; return false; }
    o.head = member_find(l.names, "head");
    o.size = motion_scale(o.f, o.rest);
    for (int k = 0; k < 3; k++) { PUSH(m, o.ease, 0.07f * o.size); PUSH(m, o.finger, 0); }
    may_turn(&l, o.pelvis, OWN, 3, EASES(12.f, 7.f, 8.f), LOOSE);
    Ats spine = {0};
    for (size_t j = 0; j < many; j++) { const char *n = l.names.p[j]; if (starts_with(n, "spine_") && strlen(n) == 8 && rig_under(f, j, o.pelvis)) PUSH(m, spine, j); }
    float k = sqrtf((float)(spine.n ? spine.n : 1));
    for (size_t i = 0; i < spine.n; i++) may_turn(&l, spine.p[i], OWN, 3, EASES(13.f / k, 6.f / k, 7.f / k), ENDS({-14.f, 24.f}, {-10.f, 10.f}, {-14.f, 14.f}));
    for (int i = 0; i < 2; i++) { size_t j = i ? o.head : member_find(l.names, "neck_01"); if (j != NO_BONE) may_turn(&l, j, OWN, 3, EASES(9.f, 5.f, 6.f), ENDS({-40.f, 45.f}, {-30.f, 30.f}, {-50.f, 50.f})); }
    for (int side = 0; side < 2; side++) { arm_gives(&l, side); leg_gives(&l, side); }
    o.n = o.ease.n;
    for (size_t j = 0; j < many; j++) {
        SettleLeds led = {0};
        for (size_t i = 0; i < f->driven.n; i++) {
            Follows d = rig_follows(&f->driven.p[i]);
            if (d.joint != j || !(d.by > 0.f)) continue;
            size_t g = place_of(&o, d.of);
            if (g != NO_BONE) PUSH(m, led, (SettleLed){g, d.by});
            break;
        }
        for (size_t i = 0; i < f->slides.n; i++) {
            const struct Slide *s = &f->slides.p[i];
            if (s->joint != j) continue;
            size_t g = place_of(&o, s->of[1]);
            if (g != NO_BONE) PUSH(m, led, (SettleLed){g, s->share});
            break;
        }
        for (size_t i = j; i != NO_BONE; i = AT(f->joints, i).parent) { size_t g = place_of(&o, i); if (g != NO_BONE) PUSH(m, led, (SettleLed){g, 1.f}); }
        PUSH(m, o.lead, led);
        PUSH(m, o.need, 0);
    }
    for (size_t p = 0; p < parts.n; p++) for (size_t i = 0; i < parts.p[p].skin.n; i++) for (int q = 0; q < HANGS; q++) { Share s = parts.p[p].skin.p[i].on.c[q]; if (s.by > 0.f) AT(o.need, s.bone) = 1; }
    for (size_t i = 0; i < o.gives.n; i++) AT(o.need, o.gives.p[i].joint) = 1;
    for (size_t i = 0; i < f->driven.n; i++) { Follows d = rig_follows(&f->driven.p[i]); if (AT(o.need, d.joint)) AT(o.need, d.of) = 1; }
    for (size_t i = 0; i < f->slides.n; i++) { const struct Slide *s = &f->slides.p[i]; if (AT(o.need, s->joint)) AT(o.need, s->of[0]) = AT(o.need, s->of[1]) = 1; }
    for (size_t j = many; j-- > 0;) if (o.need.p[j] && f->joints.p[j].parent != NO_BONE) AT(o.need, f->joints.p[j].parent) = 1;
    flesh_of(&l);
    for (size_t j = 0; j < many; j++) { Xf x = trs_xf(&o.rest.p[j]); PUSH(m, o.rest_moves, trs_invert(&x)); }
    *out = o;
    return true;
}

/// The pose `x` makes of `from`.
void settle_pose(const Settling *j, Pose from, const float *x, Pose out) {
    const Figure *f = j->f;
    copy(out.p, from.p, from.n * sizeof(Trs));
    for (size_t i = 0; i < j->gives.n; i++) {
        const SettleGive *g = &j->gives.p[i];
        V3 v = v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < g->n; k++) v = add(v, mul(g->axes[k], x[g->from + k]));
        AT(out, g->joint).r = quat_norm(quat_mul(turned_by(v), AT(from, g->joint).r));
    }
    AT(out, j->pelvis).t = add(AT(from, j->pelvis).t, quat_turn(quat_inv(member_above(f, from, j->pelvis)), v3(x[0], x[1], x[2])));
    for (size_t i = 0; i < f->driven.n; i++) {
        size_t of = rig_follows(&f->driven.p[i]).joint;
        if (of < out.n) out.p[of] = rig_driven(&f->driven.p[i], f, out);
    }
}
/// Puts a lame where its two bones have it (harness::Slide::put).
static void slid(const struct Slide *s, Pose g, Pose rest) {
    size_t a = s->of[0], b = s->of[1];
    Quat da = quat_norm(quat_mul(AT(g, a).r, quat_inv(AT(rest, a).r))), db = quat_norm(quat_mul(AT(g, b).r, quat_inv(AT(rest, b).r)));
    Quat r = quat_slerp(STILL, quat_norm(quat_mul(quat_inv(da), db)), s->share);
    AT(g, s->joint) = (Trs){AT(g, b).t, quat_norm(quat_mul(quat_mul(da, r), AT(rest, s->joint).r)), AT(g, a).s};
}
Xfs settle_moves(Mem *m, const Settling *j, Pose g) {
    const Figure *f = j->f;
    Xfs o = {0};
    if (f->slides.n && g.n == j->rest.n) { g = member_copy(m, g); for (size_t i = 0; i < f->slides.n; i++) slid(&f->slides.p[i], g, j->rest); }
    SIZED(m, o, g.n);
    for (size_t i = 0; i < g.n; i++) { Xf x = trs_xf(&g.p[i]); o.p[i] = xf_after(&x, &AT(j->rest_moves, i)); }
    return o;
}
V3 settle_flesh(const Settling *j, Pose g, V3s at, V3 by) {
    float most_ = 0.f;
    V3 out = v3(0.f, 0.f, 0.f);
    for (size_t q = 0; q < j->thick; q++) {
        const Flesh *l = &j->flesh[q];
        V3 a = AT(g, l->from).t, b = AT(g, l->to).t;
        for (size_t i = 0; i < at.n; i++) {
            V3 p = add(at.p[i], by);
            ToLine t = to_segment(p, a, b);
            float r = l->thick[0] + (l->thick[1] - l->thick[0]) * t.along;
            if (t.far >= r || r - t.far < most_) continue;
            V3 n = sub(p, add(a, mul(sub(b, a), t.along))), flat = v3(n.c[0], n.c[1], 0.f);
            if (len(flat) < 0.3f * mostf(t.far, 1e-5f)) continue;
            // Far enough along the ground to be as far from the middle as it is thick.
            most_ = r - t.far;
            out = mul(unit(flat), sqrtf(mostf(r * r - n.c[2] * n.c[2], 0.f)) - len(flat));
        }
    }
    return out;
}

// ---- least squares, only the lower half kept
typedef struct { size_t i; float by; } Cell;
LIST(Cell, Row);
typedef struct { size_t n; Reals a, b; } Normal;
typedef struct { size_t give; V3 arm; } Lever;
LIST(Lever, Levers);
/// What one search works with, used again from step to step.
typedef struct {
    Mem *m;
    const Settling *j; Pose from; RestParts parts; const Stage *stage; const SettleAsk *ask; const float *near; float hard;
    Pose pose, g; Xfs by; V3s axes, at; Row row; Levers arms;
    Quat head;                      // how the head was turned
    Normal sum;
    bool lead;                      // whether the sums are wanted, and not only the cost
    double cost;
} Search;
static void say(Search *s, float r) {
    s->cost += (double)r * (double)r;
    if (!s->lead) return;
    size_t n = s->sum.n;
    double *a = SPAN(s->sum.a, 0, n * n), *b = SPAN(s->sum.b, 0, n), by = (double)r;
    for (size_t i = 0; i < s->row.n; i++) {
        Cell c = s->row.p[i];
        if (c.i >= n) out_of_list(__FILE__, __LINE__, c.i, n);
        double x = (double)c.by, *line = a + c.i * n;
        b[c.i] -= x * by;
        for (size_t k = 0; k < s->row.n; k++) if (s->row.p[k].i <= c.i) line[s->row.p[k].i] += x * (double)s->row.p[k].by;
    }
}
static void say_one(Search *s, float r, size_t i, float by) { s->row.n = 0; PUSH(s->m, s->row, (Cell){i, by}); say(s, r); }
static void lever(Search *s, size_t give, V3 arm) {
    for (size_t i = 0; i < s->arms.n; i++) if (s->arms.p[i].give == give) { s->arms.p[i].arm = add(s->arms.p[i].arm, arm); return; }
    PUSH(s->m, s->arms, (Lever){give, arm});
}
/// How each number moves a point of the skin.
static void levers(Search *s, const Hang *h, V3 p) {
    s->arms.n = 0;
    for (int q = 0; q < HANGS && h->c[q].by > 0.f; q++) {
        V3 at = xf_point(&AT(s->by, h->c[q].bone), p);
        SettleLeds led = AT(s->j->lead, h->c[q].bone);
        for (size_t i = 0; i < led.n; i++) lever(s, led.p[i].give, mul(sub(at, AT(s->g, AT(s->j->gives, led.p[i].give).joint).t), h->c[q].by * led.p[i].by));
    }
}
/// And that along `n`.
static void along(Search *s, V3 n, float k) {
    s->row.n = 0;
    for (size_t i = 0; i < 3; i++) if (n.c[i] != 0.f) PUSH(s->m, s->row, (Cell){i, n.c[i] * k});
    for (size_t i = 0; i < s->arms.n; i++) {
        const SettleGive *g = &AT(s->j->gives, s->arms.p[i].give);
        V3 t = cross(s->arms.p[i].arm, n);
        const V3 *axes = SPAN(s->axes, s->arms.p[i].give * 3, 3);
        for (size_t e = 0; e < g->n; e++) PUSH(s->m, s->row, (Cell){g->from + e, dot(axes[e], t) * k});
    }
}
static Quat rest_turn(const Settling *j, size_t bone) { return quat_inv(trs_of(&AT(j->rest_moves, bone)).r); }
/// The turn of a bone, each part of it a number to be made small.
static void turn_kept(Search *s, size_t bone, V3 v, float w, bool part) {
    SettleLeds led = AT(s->j->lead, bone);
    for (int k = 0; k < 3; k++) {
        s->row.n = 0;
        for (size_t i = 0; i < led.n; i++) {
            const SettleGive *g = &AT(s->j->gives, led.p[i].give);
            for (size_t e = 0; e < g->n; e++) { float a = AT(s->axes, led.p[i].give * 3 + e).c[k] * led.p[i].by; PUSH(s->m, s->row, (Cell){g->from + e, part ? a / w : a * w}); }
        }
        say(s, part ? v.c[k] / w : v.c[k] * w);
    }
}
static const Much *much_of(const Muches *l, size_t of) { for (size_t i = 0; i < l->n; i++) if (l->p[i].of == of) return &l->p[i]; return NULL; }
/// What is asked of one part's skin.
static void part_kept(Search *s, size_t i) {
    const Settling *j = s->j;
    const SettleAsk *ask = s->ask;
    const RestPart *part = &AT(s->parts, i);
    const SettleRest *r = NULL;
    for (size_t k = 0; k < ask->rests.n && !r; k++) if (ask->rests.p[k].part == i) r = &ask->rests.p[k];
    SIZED(s->m, s->at, part->skin.n);
    for (size_t k = 0; k < part->skin.n; k++) { Xf x = rig_blend(s->by, &part->skin.p[k].on); s->at.p[k] = xf_point(&x, part->skin.p[k].at); }
    V3s at = s->at;
    if (ask->clear > 0.f) {
        const Much *lift = much_of(&ask->lift, i);
        float less = lift ? lift->by : r ? r->less : 0.f, w = 1.f / tight(ask->clear, 0.3f * j->size, (lift ? 0.012f : 0.0015f) * j->size);
        for (size_t k = 0; k < at.n; k++) {
            Off o;
            if (!stage_off(s->stage, at.p[k], mostf(less, 0.f), &o) || !(o.far < less)) continue;
            levers(s, &part->skin.p[k].on, part->skin.p[k].at);
            along(s, o.out, w);
            say(s, (o.far - less) * w);
        }
    }
    // A hand by a knee is beside it, not in it.
    const Much *beside = NULL;
    for (size_t k = 0; k < ask->beside.n && !beside; k++) if (ask->beside.p[k].of == i && ask->beside.p[k].by > 0.f) beside = &ask->beside.p[k];
    if (beside) {
        float w = 1.f / tight(beside->by, 0.3f * j->size, 0.02f * j->size);
        for (size_t q = 0; q < j->thick; q++) {
            const Flesh *l = &j->flesh[q];
            V3 p0 = AT(s->g, l->from).t, p1 = AT(s->g, l->to).t;
            for (size_t k = 0; k < at.n; k++) {
                ToLine t = to_segment(at.p[k], p0, p1);
                float thick = l->thick[0] + (l->thick[1] - l->thick[0]) * t.along;
                if (t.far >= thick || t.far < 1e-4f) continue;
                V3 c = add(p0, mul(sub(p1, p0), t.along)), n = mul(sub(at.p[k], c), 1.f / t.far);
                levers(s, &part->skin.p[k].on, part->skin.p[k].at);
                // Less how the leg itself goes there.
                SettleLeds led = AT(j->lead, l->from);
                for (size_t e = 0; e < led.n; e++) lever(s, led.p[e].give, mul(sub(c, AT(s->g, AT(j->gives, led.p[e].give).joint).t), -led.p[e].by));
                along(s, n, w);
                // Both go with the pelvis.
                for (size_t e = 0; e < s->row.n; e++) if (s->row.p[e].i < 3) s->row.p[e].by = 0.f;
                say(s, (t.far - thick) * w);
            }
        }
    }
    if (!r || !(r->by > 0.f)) return;
    float w = 1.f / tight(r->by, 0.5f * j->size, 0.0008f * j->size);
    size_t low = NO_BONE;
    Off o = {0};
    for (size_t k = 0; k < at.n && k < part->can; k++) { Off is; if (stage_from(s->stage, r->on, at.p[k], 0.6f * j->size, &is) && (low == NO_BONE || is.far < o.far)) { low = k; o = is; } }
    if (low == NO_BONE) return;
    levers(s, &part->skin.p[low].on, part->skin.p[low].at);
    along(s, o.out, w);
    say(s, (o.far - r->less - r->high) * w);
    // Where along it: only that, not how high.
    w = r->grip / tight(r->by, 0.5f * j->size, 0.0015f * j->size) / sqrtf((float)(r->many ? r->many : 1));
    V3 side = unit(cross(o.out, fabsf(o.out.c[2]) < 0.9f ? ZWAY : YWAY));
    for (size_t q = 0; q < r->many; q++) {
        size_t k = SPOT(r->pins, q).at;
        levers(s, &AT(part->skin, k).on, AT(part->skin, k).at);
        V3 d = sub(AT(at, k), r->pins[q].to), ways[2] = {side, cross(o.out, side)};
        for (int t = 0; t < 2; t++) { along(s, ways[t], w); say(s, dot(d, ways[t]) * w); }
    }
    if (!part->has_palm || !(r->flat > 0.f)) return;
    V3 now = quat_turn(quat_mul(AT(s->g, part->bone).r, quat_inv(rest_turn(j, part->bone))), part->palm), to = mul(o.out, -1.f), v = cross(now, to);
    w = r->flat / 0.12f;
    SettleLeds led = AT(j->lead, part->bone);
    for (int c = 0; c < 3; c++) {
        s->row.n = 0;
        for (size_t e = 0; e < led.n; e++) {
            const SettleGive *g = &AT(j->gives, led.p[e].give);
            for (size_t q = 0; q < g->n; q++) { V3 x = AT(s->axes, led.p[e].give * 3 + q); PUSH(s->m, s->row, (Cell){g->from + q, (now.c[c] * dot(x, to) - x.c[c] * dot(now, to)) * led.p[e].by * w}); }
        }
        say(s, v.c[c] * w);
    }
    // Each finger laid down on it, not only kept out of it.
    const SettleHand *hand = NULL;
    for (size_t k = 0; k < j->many && !hand; k++) if (j->hands[k].bone == part->bone) hand = &j->hands[k];
    if (!hand) return;
    w = r->flat / (0.009f * j->size);
    for (size_t q = 0; q < hand->fingers.n; q++) {
        size_t own = NO_BONE;
        Off is = {0}, one;
        for (size_t k = 0; k < at.n; k++) if (part->skin.p[k].on.c[0].bone == hand->fingers.p[q] && stage_from(s->stage, r->on, at.p[k], 0.08f * j->size, &one) && (own == NO_BONE || rank(one.far) < rank(is.far))) { own = k; is = one; }
        if (own == NO_BONE || !(is.far > r->high)) continue;
        levers(s, &part->skin.p[own].on, part->skin.p[own].at);
        along(s, is.out, w);
        say(s, (is.far - r->high) * w);
    }
}
/// Everything asked of the pose, each a number to be made small, and where it leads.
static double summed(Search *s, const float *x, bool lead) {
    const Settling *j = s->j;
    const Figure *f = j->f;
    s->cost = 0.;
    s->lead = lead;
    settle_pose(j, s->from, x, s->pose);
    copy(s->g.p, s->pose.p, s->pose.n * sizeof(Trs));
    for (size_t i = 0; i < f->joints.n; i++) { size_t up = f->joints.p[i].parent; if (AT(j->need, i) && up != NO_BONE) AT(s->g, i) = trs_then(&AT(s->g, up), &AT(s->pose, i)); }
    for (size_t i = 0; i < f->slides.n; i++) if (AT(j->need, f->slides.p[i].joint)) slid(&f->slides.p[i], s->g, j->rest);
    for (size_t i = 0; i < s->g.n; i++) if (AT(j->need, i)) { Xf a = trs_xf(&s->g.p[i]); AT(s->by, i) = xf_after(&a, &AT(j->rest_moves, i)); }
    // The axis of each number, as it turns things now.
    for (size_t i = 0; i < j->gives.n; i++) {
        const SettleGive *g = &j->gives.p[i];
        size_t above = f->joints.p[g->joint].parent;
        Quat up = above == NO_BONE ? STILL : AT(s->g, above).r;
        V3 now = v3(0.f, 0.f, 0.f), *axes = SPAN(s->axes, i * 3, 3);
        for (size_t k = 0; k < g->n; k++) now = add(now, mul(g->axes[k], x[g->from + k]));
        for (size_t k = 0; k < g->n; k++) axes[k] = quat_turn(up, lead_of(now, g->axes[k]));
    }
    // As little as may be, and as the frames round it.
    for (size_t i = 0; i < j->n; i++) {
        float e = AT(j->ease, i), rest = s->near ? 0.35f : 1.f, far = fabsf(x[i]) / e - 2.5f;
        say_one(s, x[i] / e * rest, i, rest / e);
        // Past what a body would do to get there it gives up getting there.
        if (far > 0.f) say_one(s, far * 6.f, i, signf(x[i]) * 6.f / e);
        if (s->near) say_one(s, (x[i] - s->near[i]) / e * s->hard, i, s->hard / e);
    }
    // Joints that do not go past their ends, nor further past them than they were.
    for (size_t i = 0; i < j->gives.n; i++) {
        const SettleGive *g = &j->gives.p[i];
        Quat back = quat_inv(f->joints.p[g->joint].rest.r);
        V3 now = vector(quat_mul(AT(s->pose, g->joint).r, back)), had = vector(quat_mul(AT(s->from, g->joint).r, back));
        for (size_t k = 0; k < g->n; k++) {
            float lo = g->ends[k][0], hi = g->ends[k][1];
            if (hi > 6.f) continue;
            float n = dot(now, g->axes[k]), h = dot(had, g->axes[k]), past;
            if (n > mostf(hi, h)) past = n - mostf(hi, h);
            else if (n < leastf(lo, h)) past = n - leastf(lo, h);
            else continue;
            say_one(s, past / 0.02f, g->from + k, 1.f / 0.02f);
        }
    }
    // The head as level as it was.
    if (j->head != NO_BONE) turn_kept(s, j->head, vector(quat_mul(AT(s->g, j->head).r, quat_inv(s->head))), 0.3f, true);
    for (size_t i = 0; i < s->ask->hold.n; i++) {
        const Kept *k = &s->ask->hold.p[i];
        float w = 1.f / tight(k->by, 0.5f * j->size, 0.003f * j->size);
        Hang own = rig_whole(k->bone);
        Xf at = trs_invert(&AT(j->rest_moves, k->bone));
        levers(s, &own, xf_point(&at, v3(0.f, 0.f, 0.f)));
        V3 d = sub(AT(s->g, k->bone).t, k->at);
        for (int q = 0; q < 3; q++) { V3 way = v3(0.f, 0.f, 0.f); way.c[q] = 1.f; along(s, way, w); say(s, d.c[q] * w); }
    }
    for (size_t i = 0; i < s->ask->hold.n; i++) {
        const Kept *k = &s->ask->hold.p[i];
        turn_kept(s, k->bone, vector(quat_mul(AT(s->g, k->bone).r, quat_inv(k->turn))), 1.f / tight(k->by, 3.f, 0.05f), false);
    }
    for (size_t i = 0; i < s->ask->near.n; i++) part_kept(s, s->ask->near.p[i]);
    return s->cost;
}
/// The lower half of `n` by `n` numbers, row under row in `u` as its columns, into its Cholesky factor the same way; `y` through that once. Of each
/// number the same is taken away in the same order as one by one, many beside each other.
static inline __attribute__((always_inline)) void settle_factored_body(double *restrict u, double *restrict y, size_t n) {
    for (size_t j = 0; j < n; j++) {
        double *restrict to = u + j * n;
        for (size_t k = 0; k < j; k++) { const double *of = u + k * n, by = of[j]; for (size_t i = j; i < n; i++) to[i] -= of[i] * by; }
        const double own = sqrt(most(to[j], 1e-12));
        to[j] = own;
        for (size_t i = j + 1; i < n; i++) to[i] /= own;
        const double at = y[j] / own;
        y[j] = at;
        for (size_t i = j + 1; i < n; i++) y[i] -= to[i] * at;
    }
}
TWICE(settle_factored, (double *restrict u, double *restrict y, size_t n), (u, y, n))
/// The step, by Cholesky; each number damped by how readily it is given.
static void solve(const Normal *s, double damp, const float *ease, const uint8_t *stuck, Reals *room, double *y) {
    size_t n = s->n;
    double *u = SPAN(*room, 0, n * n);
    const double *a = SPAN(s->a, 0, n * n);
    copy(y, SPAN(s->b, 0, n), n * sizeof *y);
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k <= i; k++) u[k * n + i] = a[i * n + k];
    for (size_t i = 0; i < n; i++) { double e = (double)ease[i]; u[i * n + i] += damp * a[i * n + i] + damp / (e * e); }
    for (size_t i = 0; stuck && i < n; i++) {
        if (!stuck[i]) continue;
        for (size_t k = 0; k < i; k++) u[k * n + i] = 0.;
        for (size_t k = i + 1; k < n; k++) u[i * n + k] = 0.;
        u[i * n + i] = 1.;
        y[i] = 0.;
    }
    settle_factored(u, y, n);
    for (size_t i = n; i-- > 0;) { for (size_t k = i + 1; k < n; k++) y[i] -= u[i * n + k] * y[k]; y[i] /= u[i * n + i]; }
}
/// The numbers that do what is asked of the pose `from`, starting at `x`. `near`: those of the frames round it, `hard` how much they count.
void settle_least(const Settling *j, Pose from, float *x, RestParts parts, const Stage *stage, const SettleAsk *ask, const float *near, float hard, int steps) {
    Mem own, *m = &own;
    mem_open(m);
    size_t n = j->n;
    Search s = {.m = m, .j = j, .from = from, .parts = parts, .stage = stage, .ask = ask, .near = near, .hard = hard, .sum.n = n};
    if (j->head != NO_BONE) s.head = member_at(j->f, from, j->head).r;
    SIZED(m, s.pose, from.n);
    SIZED(m, s.g, from.n);
    SIZED(m, s.by, from.n);
    FILL(s.by, xf_none());
    SIZED(m, s.axes, j->gives.n * 3);
    SIZED(m, s.sum.a, n * n);
    SIZED(m, s.sum.b, n);
    const float *ease = SPAN(j->ease, 0, n);
    double damp = 1e-3;
    // Never so far that a limb would come round to its place the other way, nor a knee or an elbow past where it ends.
    V2s ends = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, ends, (V2){{-ease[i] * 4.f, ease[i] * 4.f}});
    for (size_t i = 0; i < j->gives.n; i++) {
        const SettleGive *g = &j->gives.p[i];
        if (g->n != 3 || !(g->ends[2][1] < 0.15f)) continue;
        V3 had = vector(quat_mul(AT(from, g->joint).r, quat_inv(AT(j->f->joints, g->joint).rest.r)));
        for (size_t k = 0; k < 3; k++) {
            float h = dot(had, g->axes[k]), *e = AT(ends, g->from + k).c;
            e[0] = mostf(e[0], leastf(g->ends[k][0] - h - 0.1f, 0.f));
            e[1] = leastf(e[1], mostf(g->ends[k][1] - h + 0.1f, 0.f));
        }
    }
    for (size_t i = 0; i < n; i++) x[i] = withinf(x[i], ends.p[i].c[0], ends.p[i].c[1]);
    Reals room = {0}, step = {0};
    Floats y = {0};
    Flags stuck = {0};
    SIZED(m, room, n * n);
    SIZED(m, step, n);
    SIZED(m, y, n);
    SIZED(m, stuck, n);
    for (int turn = 0; turn < steps; turn++) {
        FILL(s.sum.a, 0.);
        FILL(s.sum.b, 0.);
        double cost = summed(&s, x, true), c = 0.;
        if (cost < 1e-5) break;
        bool better = false;
        for (int time = 0; time < 5 && !better; time++) {
            solve(&s.sum, damp, ease, NULL, &room, step.p);
            // A number at its end stays there, and the others do without it.
            bool any = false;
            for (size_t i = 0; i < n; i++) any |= stuck.p[i] = (step.p[i] < 0. && x[i] <= ends.p[i].c[0] + 1e-5f) || (step.p[i] > 0. && x[i] >= ends.p[i].c[1] - 1e-5f);
            if (any) solve(&s.sum, damp, ease, stuck.p, &room, step.p);
            for (size_t i = 0; i < n; i++) y.p[i] = withinf(x[i] + withinf((float)step.p[i], -ease[i] * 3.f, ease[i] * 3.f), ends.p[i].c[0], ends.p[i].c[1]);
            c = summed(&s, y.p, false);
            better = c < cost;
            damp = better ? most(damp * 0.2, 1e-7) : most(damp * 8., 1e-4);
        }
        if (!better) break;
        copy(x, y.p, n * sizeof *x);
        if (cost - c < 1e-4 * most(cost, 1e-4)) break;
    }
    mem_close(m);
}

float settle_looks(const RestPart *part, const Settling *j, Pose g, V3 out) {
    if (!part->has_palm) return 1.f;
    return withinf(-dot(quat_turn(quat_mul(AT(g, part->bone).r, quat_inv(rest_turn(j, part->bone))), part->palm), out), -1.f, 1.f);
}
float settle_flat(const RestPart *part, float looks) {
    if (part->kind != REST_HAND) return 0.f;
    // Within 50 degrees of flat it is a palm put down; past 75 it is a fist, or fingertips.
    float x = clamp01f((looks - 0.26f) / (0.64f - 0.26f));
    return x * x * (3.f - 2.f * x);
}
