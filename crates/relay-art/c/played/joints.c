// A clip against itself: a loop whose end does not meet its start, what jumps from one frame to the next, a joint that goes further than one can, all that
// moves setting out, going and stopping as one.
#include <float.h>
#include <stdlib.h>
#include "played/played.h"

static float turn_between(Quat a, Quat b) { return quat_degrees(quat_mul(quat_inv(a), b)); }
static const V3 *row(const Play *p, size_t i) { return SPAN(p->some, i * p->b->some.n, p->b->some.n); }
static size_t holder(const Play *p, size_t q) { return AT(p->b->own, AT(p->b->some, q)); }

// ---- a loop
/// The bone all others hang on that carries some of the skin, or the first.
static size_t trunk(const Play *p) {
    const Joints *js = &p->b->f->joints;
    size_t j = 0;
    for (size_t k = 0; k < js->n; k++) if (AT(p->b->weight, k) > 0.) { j = k; break; }
    return j;
}
static bool goes_round(const Play *p) {
    const char *name = p->c->name;
    if (p->walks) return true;
    if (SAYS(name, "start", "stop", "turn", "_to_", "end", "begin", "attack", "jump", "transition", "intro", "outro", "enter", "exit")) return false;
    return SAYS(name, "loop", "idle", "walk", "run", "cycle", "jog", "sprint", "breath", "swim", "fly", "hover", "crouch_f", "strafe");
}
static void loop(Play *p) {
    const PlayedBody *b = p->b;
    Mem *m = p->m;
    if (p->n < 4 || !b->some.n || !goes_round(p)) return;
    const float high = b->high;
    const V3 *a = row(p, 0), *z = row(p, p->n - 1), *a1 = row(p, 1), *z1 = row(p, p->n - 2);
    // One that goes on over the ground begins anew from where it is.
    const size_t top = trunk(p);
    const Trs t0 = AT(p->g.p[0], top), t1 = AT(p->g.p[p->n - 1], top);
    V3 by = sub(t0.t, t1.t);
    by.c[2] = 0.f;
    if (len(by) < 0.12f * high) by = v3(0.f, 0.f, 0.f);
    // What looks the same is the same: a wheel some spokes on, a track some links on.
    Tri3s was = {0};
    const V3s first = rig_posed(m, b->f, AT(p->c->frames, 0), (Floats){0}, b->threads);
    for (size_t t = 0; t + 2 < b->f->mesh.corners.n; t += 3) { const uint32_t *v = &b->f->mesh.corners.p[t]; PUSH(m, was, ((Tri3){{AT(first, v[0]), AT(first, v[1]), AT(first, v[2])}})); }
    float worst = 0.f;
    size_t bone = NO_BONE;
    Bvh tree;
    bool made = false;
    for (size_t q = 0; q < b->some.n; q++) {
        const V3 to = add(z[q], by);
        const float d = len(sub(to, a[q])), step = mostf(len(sub(a1[q], a[q])), len(sub(z[q], z1[q])));
        // The last frame may be the first again, or the one before it.
        if (!(d > 0.02f * high && d > 2.5f * step + 0.004f * high && d > worst)) continue;
        if (!made) { tree = bvh_on(m, was, b->threads); made = true; }
        Near near;
        if (bvh_nearest(&tree, to, 0.008f * high, &near)) continue;
        worst = d;
        bone = holder(p, q);
    }
    if (bone == NO_BONE) return;
    // The bone that is off by itself, not those it carries.
    size_t who = bone;
    float most_ = 0.f;
    for (size_t j = bone; j != NO_BONE; j = AT(b->f->joints, j).parent) { const float d = turn_between(AT(p->c->frames.p[0], j).r, AT(p->c->frames.p[p->n - 1], j).r); if (d > most_) { most_ = d; who = j; } }
    const PlayedFault l = {.from = played_s(p, p->n - 1), .to = 0.f, .at = played_s(p, p->n - 1), .far = worst / (0.02f * high), .bone = bone, .other = NO_BONE};
    played_tell(p, &l, "loop", l.far > 2.f, "end it on its first pose, or blend the last quarter second into it", "it jumps where it begins again: %s by %s%s", played_name(p, bone), played_far(p, worst),
        most_ > 3.f ? rig_words(m, " (%s is %.0f degrees off)", played_name(p, who), (double)most_) : "");
}

// ---- what jumps
/// What was thrown or shot off and is put back where it hangs for the next time, or is fetched from there: a missile, an arrow. The body does not do that.
static bool put_back(const Play *p, size_t j, size_t i) {
    const Figure *f = p->b->f;
    for (; j != NO_BONE; j = AT(f->joints, j).parent) {
        const V3 rest = AT(f->joints, j).rest.t, x = AT(p->c->frames.p[i], j).t, y = AT(p->c->frames.p[i + 1], j).t;
        const float high = p->b->high;
        if (AT(f->joints, j).parent != NO_BONE && len(sub(y, x)) > 0.4f * high && (len(sub(x, rest)) < 0.02f * high || len(sub(y, rest)) < 0.02f * high)) return true;
    }
    return false;
}
static void jumps(Play *p) {
    const PlayedBody *b = p->b;
    if (p->n < 6 || !b->some.n) return;
    const float high = b->high;
    float worst = 0.f;
    size_t at = 0, bone = NO_BONE, many = 0, held = 0;
    const bool round = goes_round(p);
    const int64_t last = (int64_t)p->n - 1;
    for (size_t i = 0; i + 1 < p->n; i++) {
        const V3 *x = row(p, i), *y = row(p, i + 1);
        float here = 0.f, all = 0.f;
        size_t who = NO_BONE;
        for (size_t q = 0; q < b->some.n; q++) {
            const float d = len(sub(y[q], x[q]));
            all = mostf(all, d);
            if (!(d > 0.045f * high && d > here)) continue;
            float beside = 0.f;
            // One frame that is wrong goes there and back: two jumps, with nothing gone by in the end.
            const bool back = i + 2 < p->n && len(sub(row(p, i + 2)[q], x[q])) < 0.35f * d;
            for (int k = -2; k <= (back ? 3 : 2); k++) {
                if (back && k == 1) continue;
                int64_t j = (int64_t)i + k;
                if (round) j = ((j % last) + last) % last;
                if (k && j >= 0 && j + 1 < (int64_t)p->n) beside = mostf(beside, len(sub(row(p, (size_t)j + 1)[q], row(p, (size_t)j)[q])));
            }
            // At an end of the clip half of what is beside it is not known: a kick may be cut there at its fastest.
            const bool edge = !round && (i < 2 || i + 4 > p->n);
            if (d > (edge ? 12.f : 4.f) * beside + (edge ? 0.06f : 0.01f) * high && !put_back(p, holder(p, q), i)) { here = d; who = holder(p, q); }
        }
        held += all < 1e-4f * high;
        if (who == NO_BONE) continue;
        many++;
        if (here > worst) { worst = here; at = i; bone = who; }
    }
    // A film that holds each pose for some frames goes on by jumps, and means to.
    if (bone == NO_BONE || (many > 2 && held * 3 > p->n) || many * 5 > p->n) return;
    size_t who = bone;
    float most_ = 0.f;
    for (size_t j = bone; j != NO_BONE; j = AT(b->f->joints, j).parent) { const float d = turn_between(AT(p->c->frames.p[at], j).r, AT(p->c->frames.p[at + 1], j).r); if (d > most_) { most_ = d; who = j; } }
    const PlayedFault l = {.from = played_s(p, at), .to = played_s(p, at + 1), .at = played_s(p, at + 1), .far = worst / (0.045f * high), .bone = bone, .other = most_ > 5.f ? who : NO_BONE};
    played_tell(p, &l, "jump", true, "blend over it, or look for a key in the wrong place, or a turn that was flipped", "%s jumps %s in one frame at %.2f s%s%s", played_name(p, bone), played_far(p, worst), (double)l.at,
        most_ > 5.f ? rig_words(p->m, " (%s turns %.0f degrees)", played_name(p, who), (double)most_) : "", many > 1 ? rig_words(p->m, "; %zu such jumps", many) : "");
}

// ---- how far a joint goes
static float bend(V3 a, V3 b, V3 c) { return to_degrees(acosf(withinf(dot(unit(sub(b, a)), unit(sub(c, b))), -1.f, 1.f))); }
static size_t under(const Play *p, size_t j, const char *plain) {
    for (size_t k = j + 1; k < p->b->plain.n; k++) if (!strcmp(p->b->plain.p[k], plain) && rig_under(p->b->f, k, j)) return k;
    return NO_BONE;
}
typedef struct { float far; size_t at, bone; } Most;
/// Knees and elbows of a person: which way they bend, and how far.
static void hinges(Play *p) {
    static const struct { const char *up, *mid, *end; bool knee; } LIMBS[4] = {{"thigh_l", "calf_l", "foot_l", true}, {"thigh_r", "calf_r", "foot_r", true}, {"upperarm_l", "lowerarm_l", "hand_l", false}, {"upperarm_r", "lowerarm_r", "hand_r", false}};
    const PlayedBody *b = p->b;
    Most back = {.bone = NO_BONE}, shut = {.bone = NO_BONE};
    bool knee = false;
    for (int i = 0; i < 4; i++) {
        const size_t up = moved_find(b->plain, LIMBS[i].up), mid = up == NO_BONE ? NO_BONE : under(p, up, LIMBS[i].mid), end = mid == NO_BONE ? NO_BONE : under(p, mid, LIMBS[i].end);
        if (end == NO_BONE) continue;
        // Ahead of a knee is where the toes point as it stands; of an elbow it is where it bends in most of the clip.
        V3 ahead = v3(0.f, -1.f, 0.f);
        const V3 r0 = AT(b->rest, up).t, r1 = AT(b->rest, mid).t, r2 = AT(b->rest, end).t;
        if (LIMBS[i].knee) {
            V3 sum = v3(0.f, 0.f, 0.f);
            size_t n = 0;
            for (size_t k = 0; k < b->feet.n; k++) if (rig_under(b->f, b->feet.p[k], end) || rig_under(b->f, end, b->feet.p[k])) for (size_t q = 0; q < b->soles.p[k].n; q++) { sum = add(sum, AT(b->f->mesh.at, b->soles.p[k].p[q])); n++; }
            if (!n) continue;
            V3 d = sub(mul(sum, 1.f / (float)n), r2);
            d.c[2] = 0.f;
            if (len(d) < 0.008f * b->high) continue;
            ahead = unit(d);
        } else {
            V3 sum = v3(0.f, 0.f, 0.f);
            for (size_t k = 0; k < p->n; k++) {
                const V3 a = AT(p->g.p[k], up).t, c = AT(p->g.p[k], end).t, x = AT(p->g.p[k], mid).t;
                const float d = bend(a, x, c);
                if (d > 20.f) sum = add(sum, mul(quat_turn(quat_inv(quat_mul(AT(p->g.p[k], up).r, quat_inv(AT(b->rest, up).r))), unit(sub(x, lerp(a, c, 0.5f)))), d));
            }
            if (len(sum) < 1e-6f) continue;
            ahead = unit(sum);
        }
        const float straight = bend(r0, r1, r2);
        for (size_t k = 0; k < p->n; k++) {
            const V3 a = AT(p->g.p[k], up).t, c = AT(p->g.p[k], end).t, x = AT(p->g.p[k], mid).t;
            const float d = bend(a, x, c);
            const float limit = LIMBS[i].knee ? 166.f : 168.f;
            if (d > limit && d > shut.far) shut = (Most){d, k, mid}, knee = LIMBS[i].knee;
            const V3 now = quat_turn(quat_mul(AT(p->g.p[k], up).r, quat_inv(AT(b->rest, up).r)), ahead), out = unit(sub(x, lerp(a, c, 0.5f)));
            if (d > 18.f + leastf(straight, 15.f) && dot(now, out) < -0.6f && d > back.far) back = (Most){d, k, mid};
        }
    }
    if (back.bone != NO_BONE) {
        const PlayedFault l = {.from = played_s(p, back.at), .to = played_s(p, back.at), .at = played_s(p, back.at), .far = back.far / 18.f, .bone = back.bone, .other = NO_BONE};
        played_tell(p, &l, "hinge", back.far > 30.f, "turn it the other way about its hinge, or the pole of its limb", "%s bends the wrong way by %.0f degrees at %.2f s", played_name(p, back.bone), (double)back.far, (double)l.at);
    }
    if (shut.bone != NO_BONE) {
        const PlayedFault l = {.from = played_s(p, shut.at), .to = played_s(p, shut.at), .at = played_s(p, shut.at), .far = 1.f + (shut.far - 166.f) / 10.f, .bone = shut.bone, .other = NO_BONE};
        played_tell(p, &l, "hinge", shut.far > 174.f, "open it, or move the end of the limb further out", "%s is folded by %.0f degrees at %.2f s; %s goes to about %d", played_name(p, shut.bone), (double)shut.far, (double)l.at, knee ? "a knee" : "an elbow", knee ? 145 : 150);
    }
}
/// Necks, wrists and ankles: how far each is turned from how it stands on what it hangs on.
static void turns(Play *p) {
    static const struct { const char *is, *on; float most_; const char *what; } JOINTS[6] = {
        {"head", "spine", 125.f, "a neck"}, {"hand_l", "lowerarm_l", 115.f, "a wrist"}, {"hand_r", "lowerarm_r", 115.f, "a wrist"}, {"foot_l", "calf_l", 112.f, "an ankle"}, {"foot_r", "calf_r", 112.f, "an ankle"}, {"spine", "pelvis", 150.f, "a back"}};
    const PlayedBody *b = p->b;
    for (int i = 0; i < 6; i++) {
        size_t j = NO_BONE;
        for (size_t k = 0; k < b->plain.n; k++) if (!strncmp(b->plain.p[k], JOINTS[i].is, strlen(JOINTS[i].is)) && (j == NO_BONE || i == 5)) j = k;
        if (j == NO_BONE) continue;
        size_t on = AT(b->f->joints, j).parent;
        while (on != NO_BONE && strncmp(AT(b->plain, on), JOINTS[i].on, strlen(JOINTS[i].on))) on = AT(b->f->joints, on).parent;
        if (on == NO_BONE) continue;
        const Quat stood = quat_mul(quat_inv(AT(b->rest, on).r), AT(b->rest, j).r);
        // A hand rolls with its forearm half a turn and more: of a wrist and an ankle it is only how far they bend.
        const bool rolls = i > 0 && i < 5;
        const V3 rod = unit(sub(AT(b->rest, j).t, AT(b->rest, on).t)), in_on = quat_turn(quat_inv(AT(b->rest, on).r), rod), in_j = quat_turn(quat_inv(AT(b->rest, j).r), rod);
        Most o = {.bone = NO_BONE};
        for (size_t k = 0; k < p->n; k++) { const float d = rolls ? to_degrees(acosf(withinf(dot(quat_turn(AT(p->g.p[k], on).r, in_on), quat_turn(AT(p->g.p[k], j).r, in_j)), -1.f, 1.f))) : turn_between(stood, quat_mul(quat_inv(AT(p->g.p[k], on).r), AT(p->g.p[k], j).r)); if (d > JOINTS[i].most_ && d > o.far) o = (Most){d, k, j}; }
        if (o.bone == NO_BONE) continue;
        const PlayedFault l = {.from = played_s(p, o.at), .to = played_s(p, o.at), .at = played_s(p, o.at), .far = 1.f + (o.far - JOINTS[i].most_) / 25.f, .bone = j, .other = NO_BONE};
        played_tell(p, &l, "limit", o.far > JOINTS[i].most_ + 20.f, "let what it hangs on turn with it, or turn it less", "%s is bent %.0f degrees from how it stands at %.2f s, further than %s goes", played_name(p, j), (double)o.far, (double)l.at, JOINTS[i].what);
    }
}

// ---- all at once
/// A living thing moved from pose to pose at one even speed: most of what turns sets out, changes and stops in the same frames, and nothing speeds up or slows.
static void stiff(Play *p) {
    const PlayedBody *b = p->b;
    Mem *m = p->m;
    const size_t n = p->n;
    if (b->feet.n < 2 || n < 12 || p->walks || p->c->looped || goes_round(p)) return;
    LIST(Floats, Speeds);
    Speeds all = {0};
    Floats top = {0};
    for (size_t j = 0; j < b->f->joints.n; j++) {
        Floats v = {0};
        float most_ = 0.f, sum = 0.f;
        for (size_t i = 0; i + 1 < n; i++) { const float d = turn_between(AT(p->c->frames.p[i], j).r, AT(p->c->frames.p[i + 1], j).r); PUSH(m, v, d); most_ = mostf(most_, d); sum += d; }
        if (sum > 12.f && most_ * p->fps > 15.f) { PUSH(m, all, v); PUSH(m, top, most_); }
    }
    if (all.n < 6) return;
    // Or they all stand still from one frame to the next, as if switched off, and stay so.
    size_t dead = 0, when = 0;
    for (size_t i = 3; i + 5 < n; i++) {
        size_t k = 0, go = 0;
        for (size_t j = 0; j < all.n; j++) {
            float after = 0.f, before = all.p[j].p[i];
            for (size_t q = i + 1; q + 1 < n; q++) after = mostf(after, all.p[j].p[q]);
            go += mostf(before, all.p[j].p[i - 1]) > 0.1f * top.p[j] || after > 0.1f * top.p[j];
            k += before > 0.3f * top.p[j] && after < 0.03f * top.p[j];
        }
        if (k >= 6 && k * 10 >= go * 8 && k > dead) { dead = k; when = i + 1; }
    }
    if (dead) {
        const PlayedFault l = {.from = played_s(p, when - 1), .to = played_s(p, when), .at = played_s(p, when), .far = 1.1f, .bone = NO_BONE, .other = NO_BONE};
        played_tell(p, &l, "stiff", false, "let the hips stop first, chest, head and hands 0.05 to 0.1 s after each other", "%zu joints in the midst of their way all stop dead at %.2f s", dead, (double)l.at);
        return;
    }
    // How many of them change their speed at once in each frame, and how many change it at all between those.
    size_t knots = 0, even = 0, moved = 0, first = 0, best = 0;
    Flags knot = {0};
    for (size_t i = 0; i + 2 < n; i++) {
        size_t k = 0, go = 0;
        for (size_t j = 0; j < all.n; j++) {
            const float a = all.p[j].p[i], z = all.p[j].p[i + 1], t = top.p[j];
            go += mostf(a, z) > 0.15f * t;
            k += fabsf(z - a) > 0.3f * t;
        }
        const bool is = k >= 5 && k * 10 >= go * 7;
        PUSH(m, knot, is);
        if (is) { knots++; if (k > best) { best = k; first = i + 1; } }
    }
    for (size_t i = 0; i + 2 < n; i++) {
        if (knot.p[i] || (i && knot.p[i - 1])) continue;
        for (size_t j = 0; j < all.n; j++) {
            const float a = all.p[j].p[i], z = all.p[j].p[i + 1], t = top.p[j];
            if (mostf(a, z) < 0.1f * t) continue;
            moved++;
            even += fabsf(z - a) < 0.02f * t;
        }
    }
    if (knots < 2 || moved < 20 || even * 10 < moved * 8) return;
    const PlayedFault l = {.from = 0.f, .to = played_s(p, n - 1), .at = played_s(p, first), .far = 1.2f, .bone = NO_BONE, .other = NO_BONE};
    played_tell(p, &l, "stiff", false, "ease into and out of each pose, the hips first, chest, head and hands 0.05 to 0.1 s after each other", "all %zu joints that move change in the same frames (%zu times, first at %.2f s) and go at one even speed between: it reads as a machine", all.n, knots, (double)l.at);
}

void played_joints(Play *p) {
    loop(p);
    jumps(p);
    if (p->b->person) { hinges(p); turns(p); }
    stiff(p);
}
