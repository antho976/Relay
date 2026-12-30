#include <float.h>
#include "act/act.h"

// It goes there open just wide enough, its palm first, closes on the thing's own surface, and then holds on to what stands there, carries it as
// the arm goes, puts it somewhere, or gives it to the other hand.

static float quick(float x) { x = clamp01f(x); return x * x * x * (x * (6.f * x - 15.f) + 10.f); }
/// How a hand goes to a thing: how much it is there, how far it still is off it, how open it is.
typedef struct { float by, off, open, shut; } GoesTo;
LIST(GoesTo, GoList);
static GoesTo way_at(double start, double t, double reach, double end, double leave) {
    if (t <= start) {
        float x = (float)((t - start + reach) / reach);
        // It is open widest at two thirds of the way, and shuts as it gets there.
        return (GoesTo){quick(x / 0.8f), 1.f - quick((x - 0.5f) / 0.44f), quick(x / 0.62f), quick((x - 0.76f) / 0.24f)};
    }
    if (t <= end) return (GoesTo){1.f, 0.f, 1.f, 1.f};
    // The fingers first, then the hand.
    float x = (float)((t - end) / leave);
    return (GoesTo){1.f - quick((x - 0.32f) / 0.68f), quick((x - 0.1f) / 0.45f), 1.f - quick((x - 0.5f) / 0.5f), 1.f - quick(x / 0.26f)};
}
/// The hand's bone where what is left of the reach still parts it from the thing, on its palm's side.
static Trs off_it(const Hand *h, const Trs *at, float far, float up) {
    V3 out = quat_turn(quat_mul(at->r, quat_inv(h->rest.r)), h->palm);
    return (Trs){add(sub(at->t, mul(out, far * 0.075f * h->k)), v3(0.f, 0.f, up * far * 0.10f * h->k)), at->r, at->s};
}
/// How high what is under a thing of the scene is.
static float below(const Stage *s, size_t thing, V3 low) {
    float o = -FLT_MAX, z;
    for (size_t k = 1; k <= s->things.n; k++) if (k != thing + 1 && stage_under(s, k, add(low, v3(0.f, 0.f, 0.03f)), &z) && z < low.c[2] + 0.03f) o = mostf(o, z);
    if (s->floored && s->floor < low.c[2] + 0.03f) o = mostf(o, s->floor);
    return o;
}
/// The height of what a thing stands on, when it does.
static bool rests(const Stage *s, size_t thing, V3 low, float *z) { *z = below(s, thing, low); return low.c[2] - *z < 0.03f; }
/// The first of the lowest points as `at` has them, in its own space.
static V3 lowest(V3s p, const Trs *at) {
    V3 o = v3(0.f, 0.f, 0.f);
    float low = 0.f;
    for (size_t i = 0; i < p.n; i++) { float z = trs_point(at, p.p[i]).c[2]; if (!i || rank(z) < rank(low)) { low = z; o = p.p[i]; } }
    return o;
}
static void keep(Mem *m, Clip *c, size_t side, Floats by) {
    Frees o = {0};
    for (size_t i = 0; i < c->free.n; i++) if (c->free.p[i].side != side) PUSH(m, o, c->free.p[i]);
    PUSH(m, o, (Free){side, by});
    c->free = o;
}
static Json list_of(Mem *m, const double *x, size_t n) {
    Jsons o = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, o, member_real(m, x[i]));
    return (Json){.kind = JSON_LIST, .n = o.n, .list = o.p};
}
/// How far each finger's skin is from what it holds, in millimetres; below zero in it.
static Json skin_off(Mem *m, const Hold *h) {
    JsonPairs o = {0};
    for (int d = 0; d < 5; d++) { const GripOff *g = &h->grip.off[d]; if (g->is) member_tell(m, &o, fingers_DIGITS[d], member_real(m, round((double)(g->deep > 0.f ? -g->deep : g->near) * 1e4) / 10.)); }
    return limb_object(o);
}
typedef struct { double t; Quat r; } TurnedAt;
LIST(TurnedAt, TurnedAts);
typedef struct { const Hand *hand; const Trs *held; GoList ways; float up; } Led;
static Trs led_at(const Led *l, Pose at, size_t i) {
    Trs to = grip_hand_at(l->hand, l->held, &AT(at, i));
    float off = AT(l->ways, i).off;
    // Below zero it is straight up: what is carried off is lifted first.
    if (off < 0.f) { to.t = add(to.t, v3(0.f, 0.f, -off * l->up * 0.09f * l->hand->k)); return to; }
    return off_it(l->hand, &to, off, l->up);
}
typedef struct { GoList ways; double fps, start, end, slow; } Nearing;
/// Its fingers, on the way there and back, go over what the thing stands on.
static float nearing(const void *of, size_t i) {
    const Nearing *q = of;
    double t = (double)i / q->fps;
    if (AT(q->ways, i).by <= 0.f) return 0.f;
    return t < q->start ? quick((float)((q->start - t) / (0.12 * q->slow))) : t > q->end ? quick((float)((t - q->end) / (0.14 * q->slow))) : 0.f;
}
static bool posed(Mem *mem, Mem *m, const Figure *f, Clip *c, const RGrab *g, const char *name, size_t side, Pose rest, double slow, double end, Floats free, const char **why) {
    Digits d;
    Hand h;
    const char *pose = member_text(m, g->pose.v);
    if (!fingers_ready(pose, &d)) {
        const char *all = "";
        for (size_t i = 0; i < 12; i++) all = rig_words(m, "%s%s%s", all, i ? ", " : "", fingers_READY[i]);
        *why = rig_words(m, "no hand pose named %s; there are %s", pose, all);
        return false;
    }
    if (!fingers_of(m, f, name, (Ids){0}, &h, why)) return false;
    double fps = (double)c->fps, whole_ = (double)clip_length(c), fade = most(g->reach.is ? g->reach.v : 0.18 * slow, 1e-3);
    for (size_t i = 0; i < c->frames.n; i++) {
        double t = (double)i / fps;
        // One that is there from the clip's start, or to its end, does not come or go there.
        float on = g->start <= 0. ? 1.f : quick((float)((t - g->start) / fade + 0.5));
        float by = leastf(on, end >= whole_ ? 1.f : quick((float)((end - t) / fade + 0.5))) * (float)g->much;
        if (by > 0.f) { fingers_onto(&h, f, rest, c->frames.p[i], &d, (float[5]){by, by, by, by, by}); free.p[i] = mostf(free.p[i], by); }
    }
    keep(mem, c, side, free);
    return true;
}
/// How far the wrist is bent at most while it holds on, in degrees, and how the hand would come to the thing for it to be bent least.
typedef struct { float most; Quat come; } WristBent;
/// The hand may come to a handle from any side: from the one its forearm comes from, on the whole of the time that it holds it.
static WristBent wrist_of(const Figure *f, const Clip *c, const Hand *hand, const Grip *got, const size_t limb[3], Pose at, GoList ways, const Quat *there) {
    WristBent o = {0.f, STILL};
    V3 w = got->shape.ways[0];
    float x = 0.f, y = 0.f;
    Quat of = STILL;
    for (size_t i = 0; i < c->frames.n; i++) {
        if (AT(ways, i).by < 0.999f || ways.p[i].off != 0.f) continue;
        Trs g = member_at(f, c->frames.p[i], limb[2]);
        Quat back = quat_inv(AT(at, i).r), r = quat_mul(back, quat_mul(g.r, quat_inv(hand->rest.r)));
        V3 arm = quat_turn(back, unit(sub(g.t, member_at(f, c->frames.p[i], limb[1]).t))), ahead = quat_turn(r, hand->ahead);
        float bent = to_degrees(acosf(withinf(dot(arm, ahead), -1.f, 1.f)));
        o.most = mostf(o.most, bent);
        // Told from the thing: how far round its handle the hand would have to go.
        V3 a = flat_on(ahead, w), b = flat_on(arm, w);
        x += dot(a, b);
        y += dot(cross(a, b), w);
        of = r;
    }
    float round_ = hypotf(x, y) < 1e-3f ? 0.f : withinf(to_degrees(atan2f(y, x)), -120.f, 120.f);
    o.come = quat_norm(quat_mul(*there, quat_mul(turn_by(w, round_), of)));
    return o;
}
/// The arm turned about the line from its shoulder to its hand, which stay where they are: the elbow goes out or in.
static void swung(const Figure *f, Pose q, const size_t limb[3], float by) {
    Trs a = member_at(f, q, limb[0]), h = member_at(f, q, limb[2]);
    member_turned(f, q, limb[0], quat_mul(quat_axis(unit(sub(h.t, a.t)), by), a.r), 1.f);
    member_turned(f, q, limb[2], h.r, 1.f);
}
/// The elbow out or in by as much as the wrist is then bent less, the same all the while.
static void eased(Mem *m, const Figure *f, Clip *c, const Hand *hand, const size_t limb[3], GoList ways) {
    size_t up = AT(f->joints, limb[0]).parent;
    float best = FLT_MAX, by = 0.f;
    if (up == NO_BONE) return;
    for (int k = 0; k < 13; k++) {
        float a = (float)((k + 1) / 2 * 10) * (k % 2 ? 1.f : -1.f), cost = 0.f;
        for (size_t i = 0; i < c->frames.n; i += 2) {
            if (AT(ways, i).by < 0.999f) continue;
            Pose q = member_copy(m, c->frames.p[i]);
            V3 from = member_at(f, q, limb[0]).t, out = unit(sub(from, member_at(f, q, up).t));
            float was = dot(sub(member_at(f, q, limb[1]).t, from), out);
            swung(f, q, limb, to_radians(a));
            Trs h = member_at(f, q, limb[2]);
            V3 mid = member_at(f, q, limb[1]).t, ahead = quat_turn(quat_mul(h.r, quat_inv(hand->rest.r)), hand->ahead);
            // Not into the body.
            float in = mostf(leastf(was, 0.f) - dot(sub(mid, from), out), 0.f) / hand->k;
            cost = mostf(cost, mostf(to_degrees(acosf(withinf(dot(unit(sub(h.t, mid)), ahead), -1.f, 1.f))), 45.f) + 0.6f * fabsf(a) + 1500.f * in);
        }
        if (cost < best - 0.5f) { best = cost; by = a; }
    }
    if (by != 0.f) for (size_t i = 0; i < c->frames.n; i++) if (AT(ways, i).by > 0.f) swung(f, c->frames.p[i], limb, to_radians(by) * ways.p[i].by);
}
static bool take(Mem *mem, Mem *m, const Figure *f, Clip *c, const RGrab *g, NearAsk near_, const Quat *come, bool other_way, WristBent *bent, const char **why) {
    const char *name = member_text(mem, g->hand), *what = member_text(mem, g->what);
    int side_ = fingers_side(name);
    if (side_ < 0) { *why = "grip() needs a hand: \"hand_l\" or \"hand_r\""; return false; }
    size_t side = (size_t)side_, n = c->frames.n;
    double fps = (double)c->fps, whole_ = (double)clip_length(c);
    Pose rest = rig_stands(m, f);
    double slow = sqrt(most((double)motion_scale(f, rest), 0.05));
    const char *call = g->pose.is ? "hand()" : "grip()";
    if (g->start > whole_ + 1e-6) { *why = rig_words(m, "%s `start` is %s s and the clip %.2f s long", call, member_num(m, g->start), whole_); return false; }
    double end = g->end.is ? g->end.v : DBL_MAX;
    if (end <= g->start) { *why = rig_words(m, "%s ends before it starts", call); return false; }
    Floats free = {0};
    SIZED(mem, free, n);
    FILL(free, 0.f);
    for (size_t k = 0; k < c->free.n; k++) if (c->free.p[k].side == side) { for (size_t i = 0; i < n && i < c->free.p[k].by.n; i++) free.p[i] = c->free.p[k].by.p[i]; break; }
    if (g->pose.is) return posed(mem, m, f, c, g, name, side, rest, slow, end, free, why);

    // ---- what it takes, and where that is
    const Stage *stage = stage_of(c);
    Words plain = moved_plains(m, f);
    size_t thing = NO_BONE, joint = rig_joint(f, what), j = member_find(plain, side ? "hand_r" : "hand_l");
    for (size_t k = 0; k < stage->things.n && thing == NO_BONE; k++) if (!strcmp(stage->things.p[k]->name, what)) thing = k;
    if (j == NO_BONE) { *why = rig_words(m, "grip(): the body has no %s", name); return false; }
    Mesh mesh;
    if (thing != NO_BONE) mesh = stage->things.p[thing]->mesh;
    else if (joint != NO_BONE) {
        if (rig_under(f, joint, j)) { *why = rig_words(m, "%s hangs on %s already: f.grip(\"%s\", \"%s\") has it hold it in every clip", what, name, name, what); return false; }
        if (!hold_hung(m, f, joint, &mesh)) { *why = rig_words(m, "grip(): nothing hangs on %s", what); return false; }
    } else {
        Words all = {0};
        for (size_t k = 0; k < stage->things.n; k++) PUSH(m, all, stage->things.p[k]->name);
        for (size_t k = 0; k < f->joints.n; k++) PUSH(m, all, f->joints.p[k].name);
        const char *is = near_.near ? near_.near(near_.of, what, all.p, all.n) : NULL;
        *why = rig_words(m, "grip(): no %s here%s%s%s: name what scene({\"cup\": solid}) puts there, or a bone of the figure that something hangs on", what, is ? "; did you mean " : "", is ? is : "", is ? "?" : "");
        return false;
    }
    Prop prop = {0};
    size_t slot = 0;
    while (slot < c->props.n && strcmp(c->props.p[slot].name, what)) slot++;
    if (slot < c->props.n) prop = c->props.p[slot];
    else {
        prop = (Prop){.name = what, .thing = thing};
        for (size_t i = 0; i < n; i++) {
            Trs at = TRS_HERE;
            if (thing == NO_BONE) { Trs is = member_at(f, c->frames.p[i], joint), here = trs_from(&at, &AT(rest, joint)); at = trs_then(&is, &here); }
            PUSH(mem, prop.at, at);
        }
        ADDED(mem, c->props, prop);
    }
    size_t first = place(round(g->start * fps));
    if (first > n - 1) first = n - 1;
    size_t limb[3];
    if (!member_of(f, j, limb)) { *why = "grip(): the hand has no arm"; return false; }
    size_t line_up = limb[0], mid = limb[1];
    size_t cap = 0;
    Hand *hand = mem_grow(mem, NULL, &cap, 1, sizeof *hand);
    if (!fingers_of(mem, f, name, (Ids){0}, hand, why)) return false;
    if (!fingers_has_fingers(hand)) { *why = rig_words(m, "%s has no fingers to close: skeleton(fingers=True), or human()", name); return false; }
    GripThing surface;
    if (!grip_thing(m, &mesh, &surface)) { *why = rig_words(m, "grip(): %s has no surface", what); return false; }

    // ---- how it is held: turned as the hand comes to it
    Trs here = TRS_HERE, there = AT(prop.at, first), back = trs_from(&here, &there);
    // Its middle is what is put where it is told to; the hand may take it elsewhere.
    V3 middle = g->at.is ? v3((float)g->at.v.c[0], (float)g->at.v.c[1], (float)g->at.v.c[2]) : grip_middle(&surface);
    V3 near = surface.has_handle && !g->at.is ? grip_place(&surface.handle, middle, hand->wide) : middle;
    bool small = false;
    float under;
    if (!g->at.is) {
        // On a table, a hand takes it so high that its little finger stays off that.
        V3 low = v3(0.f, 0.f, 0.f), at = trs_point(&there, near);
        float top = -FLT_MAX;
        for (size_t i = 0; i < mesh.at.n; i++) { V3 p = trs_point(&there, mesh.at.p[i]); if (!i || rank(p.c[2]) < rank(low.c[2])) low = p; top = mostf(top, p.c[2]); }
        bool on = thing != NO_BONE && rests(stage, thing, low, &under);
        small = on && top - low.c[2] < 0.092f * hand->k;
        if (on && at.c[2] - low.c[2] < 0.062f * hand->k && !small) near = trs_point(&back, v3(at.c[0], at.c[1], mostf(leastf(low.c[2] + 0.062f * hand->k, top - 0.01f * hand->k), at.c[2])));
    }
    V3 to_ = trs_point(&there, near);
    Pose p = member_copy(m, c->frames.p[first]);
    member_bend(f, p, limb, to_, NULL, 1.f, 0.f);
    Trs own = {to_, quat_mul(member_at(f, p, j).r, quat_inv(hand->rest.r)), v3(1.f, 1.f, 1.f)};
    // What is too low for a fist beside it is taken from above, the palm down and a little back.
    if (small) own.r = quat_norm(quat_mul(quat_between(quat_turn(own.r, hand->palm), unit(v3(0.f, 0.35f, -1.f))), own.r));
    if (come) own.r = *come;
    KeptOnes hands = {0};
    for (size_t i = 0; i < c->props.n; i++) for (size_t k = 0; k < c->props.p[i].led.n; k++) {
        const PropLed *l = &c->props.p[i].led.p[k];
        if (l->limb[0] == j) continue;
        Ats line = {0};
        for (int z = 0; z < 3; z++) PUSH(m, line, l->limb[z]);
        PUSH(m, hands, (KeptOne){line, l->by});
    }
    // Whoever has it already: it goes where they go until they let go.
    const Hold *last = NULL;
    float when = (float)((double)first / fps);
    for (size_t i = prop.by.n; i-- > 0 && !last;) { const PropHold *b = &prop.by.p[i]; if (b->by->hand->side != side && b->from <= when && when <= b->to) last = b->by; }
    if (!g->at.is && last) { V3 from = trs_point(&back, member_at(f, c->frames.p[first], line_up).t); near = hold_beside(&surface, last, hand, &from); }
    Trs now = trs_from(&here, &own);
    GripAsk ask = {.has_kind = g->kind.is, .at = near, .has_axis = g->axis.is, .roll = (float)g->roll, .flip = g->flip != other_way, .has_up = true, .up = quat_turn(quat_inv(there.r), ZWAY), .now = trs_then(&now, &there), .seat = true, .other = last};
    if (g->kind.is) ask.kind = (GripKind)g->kind.v;
    if (g->axis.is) ask.axis = v3((float)g->axis.v.c[0], (float)g->axis.v.c[1], (float)g->axis.v.c[2]);
    Grip got = grip_close(m, hand, &surface, &ask);
    if (other_way) {
        // A bar that lies has no upper end, and both of its ends are alike: the thumb may go toward either.
        const float *e = got.shape.ends;
        if (fabsf(e[1] - e[0]) > 0.25f * (e[0] + e[1]) || fabsf(quat_turn(there.r, got.shape.ways[0]).c[2]) > 0.35f || last) { *why = "not that way round"; return false; }
    }
    const char *kind = grip_KINDS[got.kind], *wrong = last ? NULL : grip_wrong(m, &got, hand->k);
    if (wrong) ADDED(mem, c->notes, rig_words(mem, "%s on %s (%s): %s; take it at a slimmer place with at=, or say how with kind=", name, what, kind, wrong));
    if (last) {
        // Given over, it was not let go of in the air.
        const char *said = rig_words(m, "lets go of %s", what);
        Words notes = {0};
        for (size_t i = 0; i < c->notes.n; i++) if (!strstr(c->notes.p[i], said)) PUSH(mem, notes, c->notes.p[i]);
        c->notes = notes;
    }

    // ---- where it goes, each frame
    double far = (double)len(sub(member_at(f, c->frames.p[first], j).t, grip_hand_at(hand, &got.held, &there).t));
    double reach = most(g->reach.is ? g->reach.v : least((0.26 + 0.5 * far / slow / slow) * slow, 1.2 * slow), 2. / fps), leave = most(g->leave.is ? g->leave.v : 0.45 * slow, 2. / fps);
    // Its stays in the order of their times, those of one time as they were told.
    RRealD3D3Opts to = {0};
    for (size_t i = 0; i < g->to.n; i++) {
        PUSH(m, to, g->to.p[i]);
        for (size_t k = i; k && rank64(to.p[k - 1].a) > rank64(to.p[k].a); k--) { RRealD3D3Opt x = to.p[k]; to.p[k] = to.p[k - 1]; to.p[k - 1] = x; }
    }
    bool carried = g->carry || to.n;
    size_t begin = n;
    for (size_t i = first; carried && i < n && begin == n; i++) {
        double t = (double)i / fps;
        bool theirs = false;
        for (size_t k = 0; k < prop.by.n; k++) theirs |= prop.by.p[k].by->hand->side != side && (double)prop.by.p[k].from <= t && t <= (double)prop.by.p[k].to;
        if (!theirs) begin = i;
    }
    Pose at = member_copy(mem, prop.at);
    size_t z = begin;                                                       // the last frame in which it has it
    for (size_t i = n; i-- > begin;) if ((double)i / fps <= end + 1e-6) { z = i; break; }
    if (to.n && begin < n) {
        // It is put where it is told to by its middle; it goes up a little on its way, as what is carried does.
        Keys keys = {0};
        TurnedAts turns = {0};
        double from = (double)begin / fps + 0.06 * slow;
        Quat as_is = at.p[begin].r;
        V3 start = trs_point(&at.p[begin], middle);
        PUSH(m, keys, (Key){from, EASE_SMOOTH, {start.c[0], start.c[1], start.c[2]}});
        PUSH(m, turns, (TurnedAt){from, as_is});
        for (size_t i = 0; i < to.n; i++) if (to.p[i].a > from) {
            const RRealD3D3Opt *k = &to.p[i];
            PUSH(m, keys, (Key){k->a, EASE_SMOOTH, {(float)k->b.c[0], (float)k->b.c[1], (float)k->b.c[2]}});
            PUSH(m, turns, (TurnedAt){k->a, k->c.is ? quat_euler(k->c.v) : as_is});
        }
        for (size_t i = begin; i < n; i++) {
            double t = (double)i / fps;
            if (!(t <= end + 1e-6)) continue;
            size_t k = 0;
            for (size_t q = turns.n; q-- > 0;) if (turns.p[q].t <= t) { k = q; break; }
            size_t next = k + 1 < turns.n ? k + 1 : turns.n - 1;
            float x = turns.p[next].t > turns.p[k].t ? (float)clamp01((t - turns.p[k].t) / (turns.p[next].t - turns.p[k].t)) : 0.f;
            Quat r = quat_slerp(turns.p[k].r, turns.p[next].r, quick(x));
            V3 q = limb_along3(keys, t, -1.), a = v3(keys.p[k].c[0], keys.p[k].c[1], keys.p[k].c[2]), b = v3(keys.p[next].c[0], keys.p[next].c[1], keys.p[next].c[2]);
            q.c[2] += leastf(len(sub(b, a)) * 0.10f, 0.06f * hand->k) * mostf(sinf(PIf * quick(x)), 0.f);
            at.p[i] = (Trs){sub(q, quat_turn(r, middle)), r, v3(1.f, 1.f, 1.f)};
        }
        for (size_t i = z + 1; i < n; i++) at.p[i] = at.p[z];
    }
    double lift = 0.5 * slow;
    GoList ways = {0};
    for (size_t i = 0; i < n; i++) {
        double t = (double)i / fps;
        GoesTo w = way_at(g->start, t, reach, end, leave);
        // Taken along, the arm is soon its own again; what it holds goes where it goes.
        if (g->carry && !to.n && i > begin) {
            float x = (float)((t - (double)begin / fps) / lift);
            w.by = 1.f - quick((x - 0.25f) / 0.75f);
            if (t <= end) w.off = -quick(x / 0.5f);
        }
        PUSH(m, ways, w);
    }
    // Over the edge of what it stands on.
    Led led = {hand, &got.held, ways, thing != NO_BONE && rests(stage, thing, trs_point(&there, lowest(mesh.at, &there)), &under) && under > 0.1f ? 1.f : 0.f};
    // What stays past the arm's own length the body goes to.
    float long_ = len(sub(AT(rest, mid).t, AT(rest, line_up).t)) + len(sub(AT(rest, j).t, rest.p[mid].t)), over = -FLT_MAX;
    Wanteds wants = {0};
    for (size_t i = 0; i < n; i++) {
        PUSH(m, wants, (Wanted){led_at(&led, at, i).t, ways.p[i].by});
        if (wants.p[i].by > 0.97f) over = mostf(over, len(sub(wants.p[i].at, member_at(f, c->frames.p[i], line_up).t)) - long_);
    }
    if (over > -0.03f * long_) {
        Want want = {.to = wants};
        Wants all = {0};
        HelpedBy did;
        PUSH(m, want.line, j);
        PUSH(m, want.line, mid);
        PUSH(m, want.line, line_up);
        PUSH(m, all, want);
        if (!entire_help(mem, f, c, all, hands, &did, why)) return false;
        for (size_t i = 0; i < n; i++) if (ways.p[i].by > 0.f) entire_lead(f, rest, c->frames.p[i], want.line, wants.p[i].at, NULL, ways.p[i].by, 0.f, did.far.p[0].p[i]);
    } else for (size_t i = 0; i < n; i++) if (ways.p[i].by > 0.f) member_bend(f, c->frames.p[i], limb, wants.p[i].at, NULL, ways.p[i].by, 0.f);
    float short_ = 0.f;
    double short_at = 0.;
    for (size_t i = 0; i < n; i++) {
        const GoesTo *w = &ways.p[i];
        double t = (double)i / fps;
        Pose q = c->frames.p[i];
        if (w->by > 0.f) {
            Trs goal = led_at(&led, at, i);
            // The hand turns to it a little before it is there.
            member_turned(f, q, j, goal.r, t < g->start ? quick(w->by * 1.25f) : w->by);
            float miss = len(sub(member_at(f, q, j).t, goal.t));
            if (w->by > 0.999f && miss > short_) { short_ = miss; short_at = t; }
        }
        if (w->open > 0.f) {
            Digits d = fingers_mix(&got.open, &got.digits, w->shut);
            fingers_onto(hand, f, rest, q, &d, (float[5]){w->open, w->open, w->open, w->open, w->open});
            free.p[i] = mostf(free.p[i], w->open);
        }
        // What is in the hand is just where the hand is.
        if (carried && i >= begin && t <= end + 1e-6) { Trs is = member_at(f, q, j); at.p[i] = grip_thing_at(hand, &got.held, &is); }
    }
    eased(m, f, c, hand, limb, ways);
    if (got.kind != GRIP_FLAT && !g->flip && g->roll == 0.) *bent = wrist_of(f, c, hand, &got, limb, at, ways, &there.r);
    Nearing nearing_ = {ways, fps, g->start, end, slow};
    clear_over(f, c, limb, thing, (OnAsk){&nearing_, nearing});
    if (carried && begin < n) {
        // Let go of, it stays.
        Trs stays = at.p[z];
        for (size_t i = z + 1; i < n; i++) at.p[i] = stays;
        if (joint != NO_BONE && thing == NO_BONE) for (size_t i = begin; i < n; i++) {
            Trs is = trs_then(&at.p[i], &rest.p[joint]);
            member_global(f, c->frames.p[i], joint, &is);
        }
        if (thing != NO_BONE && z + 1 < n) {
            V3 low = trs_point(&stays, lowest(mesh.at, &stays));
            float high = below(stage, thing, low);
            if (!(high > -1e30f)) high = roamed_stands(c);              // nothing under it but the ground
            bool later = false;
            for (size_t i = 0; i < prop.by.n; i++) later |= (double)prop.by.p[i].to > end;
            if (low.c[2] - high > 0.02f * hand->k && (to.n || g->carry) && !later)
                ADDED(mem, c->notes, rig_words(mem, "%s lets go of %s %.0f cm in the air at %.2f s: end a grip() where it stands, or have the other hand take it before", name, what, (double)((low.c[2] - high) * 100.f), end));
        }
    }
    if (short_ > 0.012f * hand->k) ADDED(mem, c->notes, rig_words(mem, "%s stops %.1f cm short of %s at %.2f s: stand nearer, or step there first", name, (double)(short_ * 100.f), what, short_at));
    if (thing != NO_BONE && carried) {
        bool is = false;
        for (size_t i = 0; i < stage->loose.n; i++) is |= stage->loose.p[i] == thing + 1;
        if (!is) { Stage s = stage_copy(mem, stage); PUSH(mem, s.loose, thing + 1); stage_give(mem, c, &s); }
    }
    cap = 0;
    Hold *hold = mem_grow(mem, NULL, &cap, 1, sizeof *hold);
    *hold = (Hold){.hand = hand, .digits = got.digits, .has_on = true, .grip = got, .joint = joint != NO_BONE && thing == NO_BONE ? joint : j, .follows = true, .name = what};
    double till = least(end, whole_);
    Prop *out = &c->props.p[slot];
    Floats by = {0};
    for (size_t i = 0; i < n; i++) PUSH(mem, by, ways.p[i].by);
    out->at = at;
    ADDED(mem, out->led, (PropLed){{j, mid, line_up}, by});
    ADDED(mem, out->by, (PropHold){hold, (float)g->start, (float)till});
    char *held_ = (char *)rig_words(mem, "hold_%s", what);
    for (char *s = held_; *s; s++) if (*s == ' ') *s = '_';
    ADDED(mem, c->events, (Event){held_, (float)g->start, (float)(till - g->start), f->joints.p[j].name});
    JsonPairs o = {0};
    member_tell(mem, &o, "grip", limb_said(what));
    member_tell(mem, &o, "hand", limb_said(name));
    member_tell(mem, &o, "how", limb_said(kind));
    member_tell(mem, &o, "from", member_real(mem, limb_near(g->start - reach, 100.)));
    member_tell(mem, &o, "has_it", member_real(mem, limb_near(g->start, 100.)));
    member_tell(mem, &o, "lets_go", g->end.is && g->end.v < whole_ ? member_real(mem, limb_near(end, 100.)) : (Json){.kind = JSON_NULL});
    member_tell(mem, &o, "skin_off_mm", skin_off(mem, hold));
    if (carried && thing != NO_BONE) {
        // For the game: the thing's own zero, from the hand's bone.
        Trs bone = {v3(0.f, 0.f, 0.f), rest.p[j].r, v3(1.f, 1.f, 1.f)}, held = {got.held.t, got.held.r, v3(1.f, 1.f, 1.f)}, from = trs_from(&here, &bone), is = trs_then(&from, &held);
        double a[3], q[4];
        for (int i = 0; i < 3; i++) a[i] = limb_near((double)is.t.c[i], 1e4);
        for (int i = 0; i < 4; i++) q[i] = limb_near((double)is.r.c[i], 1e4);
        JsonPairs b = {0};
        member_tell(mem, &b, "at", list_of(mem, a, 3));
        member_tell(mem, &b, "quat", list_of(mem, q, 4));
        member_tell(mem, &o, "on_the_bone", limb_object(b));
    }
    ADDED(mem, c->did, limb_object(o));
    keep(mem, c, side, free);
    return true;
}
/// The hand on it the one way round or the other. Come to as it hangs, it may be at right angles to its arm: once that is known, it comes the way its
/// arm does.
static bool taken_by(Mem *mem, Mem *m, const Figure *f, Clip *c, const RGrab *g, NearAsk near, bool other_way, WristBent *bent, const char **why) {
    Clip was = member_clip(m, c);
    if (!take(mem, m, f, c, g, near, NULL, other_way, bent, why)) return false;
    for (int n = 0; n < 3 && bent->most > 40.f; n++) {
        Clip again = member_clip(mem, &was);
        WristBent less = {0};
        const char *none;
        if (!take(mem, m, f, &again, g, near, &bent->come, other_way, &less, &none) || less.most > bent->most - 3.f) break;
        *c = again;
        *bent = less;
    }
    return true;
}
bool grab_take(Mem *mem, const Figure *f, Clip *c, const RGrab *g, NearAsk near, unsigned threads, const char **why) {
    Mem own;
    mem_open(&own);
    (void)threads;
    const char *said = "";
    Clip was = member_clip(&own, c);
    WristBent bent = {0};
    bool ok = taken_by(mem, &own, f, c, g, near, false, &bent, &said);
    if (ok && bent.most > 60.f) {
        Clip again = member_clip(mem, &was);
        WristBent less = {0};
        const char *none;
        if (taken_by(mem, &own, f, &again, g, near, true, &less, &none) && less.most < bent.most - 10.f) *c = again;
    }
    if (!ok) *why = rig_words(mem, "%s", said);
    mem_close(&own);
    return ok;
}
double grab_needs(const RGrab *const *all, size_t n) {
    double o = 0.5;
    for (size_t i = 0; i < n; i++) {
        const RGrab *g = all[i];
        double last = g->start;
        for (size_t k = 0; k < g->to.n; k++) last = most(last, g->to.p[k].a);
        o = most(o, g->end.is ? most(g->end.v, last) + (g->leave.is ? g->leave.v : 0.5) + 0.4 : last + 0.8);
    }
    return least(o, 600.);
}
GrabMoveds grab_moved(Mem *m, const Clip *c, float time) {
    GrabMoveds o = {0};
    for (size_t k = 0; k < c->props.n; k++) {
        const Prop *p = &c->props.p[k];
        if (p->thing == NO_BONE) continue;
        size_t n = p->at.n;
        float x = withinf(time * c->fps, 0.f, (float)(n ? n - 1 : 0));
        size_t i = place((double)floorf(x)), j = i + 1 < n ? i + 1 : n - 1;
        PUSH(m, o, (GrabMoved){p->thing, trs_mix(&AT(p->at, i), &AT(p->at, j), x - (float)i)});
    }
    return o;
}
