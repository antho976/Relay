#include <float.h>
#include "motion/move.h"

// Unless a clip says otherwise hands hang half open, and close to a loose fist in a run; and whatever they do, their fingers come after the wrist:
// they are carried, not driven, so each is pulled about by how the hand is thrown, the little finger the most and the latest.

/// How far each finger is thrown by the same, and how quick it is to come back, in turns a second: from the thumb.
static const float THROWN[5] = {0.35f, 0.8f, 1.f, 1.15f, 1.35f}, QUICK[5] = {5.2f, 4.4f, 4.0f, 3.7f, 3.4f};
#define FAR_ 17.f                                       // no finger is thrown further than this, in degrees at its knuckle

typedef struct { const Figure *f; Clip *c; Pose rest; const Hand *h; Mem *m; const Floats *let; } Loose;     // `let`: how much of each frame it is let go of what it held
typedef struct { size_t from, to; } Ours;

static bool has(Ats all, size_t j) { for (size_t i = 0; i < all.n; i++) if (all.p[i] == j) return true; return false; }
static float top_of(Floats v, size_t from, size_t to) { float o = 0.f; for (size_t i = from; i < to; i++) o = mostf(o, AT(v, i)); return o; }
static size_t held_at(int64_t i, size_t n, bool looped) {
    int64_t last = (int64_t)n - 1;
    if (looped) return last > 0 ? (size_t)remi(i, last) : 0;
    return (size_t)(i < 0 ? 0 : i > last ? last : i);
}
/// When bodies begin to fall, in frames; false if they do not.
static bool falls_at(const Clip *c, size_t *at) {
    if (!c->physics || !c->physics->has_from) return false;
    *at = place((double)roundf(c->physics->from[0] * c->fps));
    return true;
}
/// The lowest of some skin over a floor, each point with the bone that has most of it.
static float lowest(const Loose *l, Pose p, Ats joints, Ids skin) {
    Trs by[32];
    float low = FLT_MAX;
    size_t many = joints.n < 32 ? joints.n : 32;
    for (size_t k = 0; k < many; k++) { Trs g = member_at(l->f, p, joints.p[k]), in = trs_from(&TRS_HERE, &AT(l->rest, joints.p[k])); by[k] = trs_then(&g, &in); }
    for (size_t i = 0; i < skin.n; i++) {
        size_t v = skin.p[i], j = AT(l->f->skin, v).c[0].bone, k = 0;
        while (k < many && joints.p[k] != j) k++;
        if (k < many) low = leastf(low, trs_point(&by[k], AT(l->f->mesh.at, v)).c[2]);
    }
    return low;
}
/// What is in need eased in and out over `r` frames either side: the most near each, and that averaged: a sum, shared by `all`. `own`: until a
/// body falls it is all the clip's it falls out of; what eases in does so from there, and is whole by the first frame that needs it.
typedef struct { Floats sum, own; float all; } Eased;
static Eased eased_need(const Loose *l, Floats need, int64_t r) {
    size_t n = need.n, first = n, fell = 0;
    bool looped = l->c->looped, falls = falls_at(l->c, &fell) && fell > 0 && fell < n;
    Floats top = {0};
    Eased o = {0};
    for (size_t i = n; i-- > 0;) if (need.p[i] > 0.f) first = i;
    for (size_t i = 0; i < n; i++) { float x = 0.f; for (int64_t j = -r; j <= r; j++) x = mostf(x, AT(need, held_at((int64_t)i + j, n, looped))); PUSH(l->m, top, x); }
    for (size_t i = 0; i < n; i++) {
        float x = 0.f, all = 0.f;
        for (int64_t j = -r; j <= r; j++) { float w = (float)(r + 1 - (j < 0 ? -j : j)); x += AT(top, held_at((int64_t)i + j, n, looped)) * w; all += w; }
        PUSH(l->m, o.sum, x);
        PUSH(l->m, o.own, !falls || first == n || i >= first ? 1.f : i < fell ? 0.f : (float)(i + 1 - fell) / (float)(first + 1 - fell));
        o.all = all;
    }
    return o;
}
static void press_one(const Loose *l, const Digits *flat, const Digits *back, Pose p, int k, float x) {
    float by[5] = {0.f, 0.f, 0.f, 0.f, 0.f};
    by[k] = leastf(x, 1.f);
    fingers_onto(l->h, l->f, l->rest, p, flat, by);
    if (!(x > 1.f)) return;
    Digits d = fingers_mix(flat, back, x - 1.f);
    by[k] = 1.f;
    fingers_onto(l->h, l->f, l->rest, p, &d, by);
}
static int64_t frames_of(double x) { int64_t r = whole(round(x)); return r > 1 ? r : 1; }
/// Fingers that would go into the floor lie out flat on it, or bent back from it, each by as much as it needs, eased in and out.
static void press_down(const Loose *l) {
    const Stage *stage = stage_of(l->c);
    if (!stage->floored) return;
    Mem *m = l->m;
    const Hand *h = l->h;
    const Figure *f = l->f;
    float floor_ = stage->floor, fps = l->c->fps;
    Digits flat = {0}, back;
    fingers_ready("flat", &flat);
    back = flat;
    for (int k = 1; k < 5; k++) back.c[k][0] = -46.f;
    Poses frames = l->c->frames;
    size_t n = frames.n;
    Flags near = {0};
    bool any = false;
    for (size_t i = 0; i < n; i++) { bool is = member_at(f, frames.p[i], h->joint).t.c[2] < floor_ + 0.24f * h->k && (!l->let || AT(*l->let, i) > 0.9f); PUSH(m, near, is); any |= is; }
    if (!any) return;
    Ats all_joints = {0};
    Ids all_skin = {0};
    for (int k = 0; k < 5; k++) {
        const Finger *d = &h->digits[k];
        if (!d->is) continue;
        Ids skin = {0};
        for (size_t i = 0; i < d->joints.n; i++) if (!has(all_joints, d->joints.p[i])) PUSH(m, all_joints, d->joints.p[i]);
        for (size_t v = 0; v < f->skin.n; v++) if (has(d->joints, f->skin.p[v].c[0].bone)) PUSH(m, skin, (uint32_t)v);
        if (!skin.n) continue;
        Floats need = {0};
        Pose try = {0};
        for (size_t i = 0; i < n; i++) {
            float x = 0.f;
            if (near.p[i] && !(lowest(l, frames.p[i], d->joints, skin) - floor_ > -0.001f * h->k)) {
                // As little as takes it out, or as much as brings it furthest.
                x = 2.f;
                for (int q = 1; q <= 14; q++) {
                    float by = (float)q / 7.f;
                    SIZED(m, try, frames.p[i].n);
                    copy(try.p, frames.p[i].p, try.n * sizeof(Trs));
                    press_one(l, &flat, &back, try, k, by);
                    if (lowest(l, try, d->joints, skin) - floor_ > -0.001f * h->k) { x = by; break; }
                }
            }
            PUSH(m, need, x);
        }
        float far = top_of(need, 0, n);
        if (far == 0.f) continue;
        // One bent right back takes longer to it than one that is only flat.
        Eased e = eased_need(l, need, frames_of((double)(0.12f * mostf(far, 1.f) * fps)));
        for (size_t i = 0; i < n; i++) { float x = e.sum.p[i] / e.all * e.own.p[i]; if (x > 0.f) press_one(l, &flat, &back, frames.p[i], k, x); }
    }
    // What no bend takes out the arm does: the hand as much higher.
    size_t arm[3];
    if (!member_of(f, h->joint, arm)) return;
    for (size_t v = 0; v < f->skin.n; v++) if (has(all_joints, f->skin.p[v].c[0].bone)) PUSH(m, all_skin, (uint32_t)v);
    Floats deep = {0};
    bool some = false;
    for (size_t i = 0; i < n; i++) { float x = near.p[i] ? mostf(floor_ - 0.002f * h->k - lowest(l, frames.p[i], all_joints, all_skin), 0.f) : 0.f; PUSH(m, deep, x); some |= !(x < 0.004f * h->k); }
    if (!some) return;
    Eased e = eased_need(l, deep, frames_of((double)(0.12f * fps)));
    for (size_t i = 0; i < n; i++) {
        float x = e.sum.p[i] * e.own.p[i];
        if (x < 1e-5f) continue;
        Trs g = member_at(f, frames.p[i], h->joint);
        member_bend(f, frames.p[i], arm, add(g.t, v3(0.f, 0.f, x / e.all)), NULL, 1.f, 0.f);
        member_turned(f, frames.p[i], h->joint, g.r, 1.f);
    }
}

/// The fingers thrown by how the hand goes, each on a spring.
static void thrown(const Loose *l, Ours ours) {
    Mem *m = l->m;
    const Hand *h = l->h;
    const Figure *f = l->f;
    Poses frames = l->c->frames;
    size_t n = frames.n;
    bool looped = l->c->looped;
    float fps = l->c->fps;
    if (n < 4) return;
    // The middle of the fingers and the hand's own way, each frame.
    V3s at = {0}, gone = {0};
    Quats turned = {0};
    Floats bends = {0}, raw = {0}, push = {0}, out = {0};
    for (size_t i = 0; i < n; i++) {
        Trs g = member_at(f, frames.p[i], h->joint);
        Quat q = quat_mul(g.r, quat_inv(h->rest.r));
        PUSH(m, at, add(g.t, quat_turn(q, mul(h->ahead, h->long_ * 1.5f))));
        PUSH(m, turned, q);
    }
#define ROUND(i) held_at((i), looped ? n : n - 1, looped)
    for (size_t i = 0; i + 1 < n; i++) PUSH(m, gone, mul(sub(at.p[i + 1], at.p[i]), fps));
    // Bent about this at the knuckles, to the palm above zero.
    V3 flex = cross(h->ahead, h->palm);
    for (size_t i = 0; i + 1 < n; i++) {
        Quat r = quat_mul(turned.p[i + 1], quat_inv(turned.p[i]));
        float s = (r.c[3] < 0.f ? -2.f : 2.f) * fps;
        PUSH(m, bends, dot(v3(r.c[0] * s, r.c[1] * s, r.c[2] * s), quat_turn(turned.p[i], flex)));
    }
    for (size_t i = 0; i + 1 < n; i++) {
        V3 a = mul(sub(AT(gone, ROUND((int64_t)i)), AT(gone, ROUND((int64_t)i - 1))), fps);
        // What is left behind goes the other way; so do fingers of a hand that turns.
        PUSH(m, raw, -dot(a, quat_turn(turned.p[i], h->palm)) / mostf(h->k, 0.05f) * 0.42f - 2.6f * bends.p[i]);
    }
    for (size_t i = 0; i + 1 < n; i++) {
        float x = 0.25f * AT(raw, ROUND((int64_t)i - 1)) + 0.5f * AT(raw, ROUND((int64_t)i)) + 0.25f * AT(raw, ROUND((int64_t)i + 1));
        PUSH(m, push, FAR_ * tanhf(x / FAR_));
    }
    for (int k = 0; k < 5; k++) {
        const Finger *d = &h->digits[k];
        if (!d->is) continue;
        float w = QUICK[k] * TAUf / sqrtf(mostf(h->k, 0.05f)), x = 0.f, v = 0.f;
        SIZED(m, out, n);
        FILL(out, 0.f);
        // A loop runs on until it goes as it went.
        for (int round = 0; round < (looped ? 4 : 1); round++) {
            for (size_t i = 0; i < n; i++) {
                out.p[i] = x;
                float u = AT(push, ROUND((int64_t)i)), dt = 1.f / fps / 6.f;
                if (i + 1 < n) for (int s = 0; s < 6; s++) { v += (w * w * (u - x) - 0.9f * w * v) * dt; x += v * dt; }
            }
            out.p[n - 1] = x;
        }
        // A loop begins and one that is played once ends as the clip has it: what leads from the one to the other meets.
        if (looped) { float z = out.p[0]; out.p[n - 1] = z; for (size_t i = 0; i < n; i++) out.p[i] -= z; }
        else for (size_t i = 0; i < n; i++) { float u = leastf((float)(n - 1 - i) / fps / 0.25f, 1.f); out.p[i] *= u * u * (3.f - 2.f * u); }
        for (size_t i = 0; i < n; i++) {
            // What came from another clip has had this done to it, and stays as it is.
            float soft = 1.f;
            if (ours.to - ours.from != n) {
                soft = 0.f;
                if (i >= ours.from && i < ours.to) {
                    float a = ours.from == 0 ? 1.f : (float)(i - ours.from) / fps / 0.15f, b = ours.to == n ? 1.f : (float)(ours.to - 1 - i) / fps / 0.15f, u = leastf(leastf(a, b), 1.f);
                    soft = u * u * (3.f - 2.f * u);
                }
            }
            float by_ = out.p[i] * soft;
            if (by_ == 0.f) continue;
            for (size_t q = 0; q < d->joints.n; q++) {
                size_t j = d->joints.p[q], which = q < 2 ? q : 2;
                if (has((Ats){.p = d->joints.p, .n = q}, j)) continue;
                // How far it is bent already: a shut hand does not flap, a straight finger goes back but little.
                Quat own = AT(l->rest, j).r, r = quat_mul(own, quat_mul(quat_mul(quat_inv(AT(f->joints, j).rest.r), AT(frames.p[i], j).r), quat_inv(own)));
                float bent = 2.f * to_degrees(atan2f(dot(v3(r.c[0], r.c[1], r.c[2]), d->flex), r.c[3])) + d->rest[(size_t[3]){0, 2, 3}[which]];
                float by = by_ * THROWN[k] * (float[3]){1.f, 1.25f, 0.7f}[which];
                float room = by > 0.f ? withinf((70.f - bent) / 45.f, 0.06f, 1.f) : withinf((bent + 8.f) / 30.f, 0.10f, 1.f);
                member_give(l->rest, frames.p[i], j, turn_by(d->flex, by * room));
            }
        }
    }
#undef ROUND
}

void loose_lay(Mem *mem, const Figure *f, Clip *c, Pose rest, float fist, bool late) {
    (void)mem;
    static const float ALL[5] = {1.f, 1.f, 1.f, 1.f, 1.f};
    for (size_t side = 0; side < 2; side++) {
        bool busy = false;
        for (size_t i = 0; i < f->holds.n; i++) busy |= f->holds.p[i]->hand->side == side;
        // One that lets go for good, as of somebody who falls, comes down on its palm like any other.
        const Floats *let = NULL;
        for (size_t i = 0; busy && i < c->free.n; i++) { const Free *l = &c->free.p[i]; if (l->side == side && l->by.n == c->frames.n && l->by.n && l->by.p[l->by.n - 1] > 0.9f) let = &l->by; }
        if (busy && !let) continue;
        Mem own_, *m = &own_;
        mem_open(m);
        Hand h;
        const char *why;
        Pose local = rig_rest(m, f), was = {0};
        if (!fingers_of(m, f, side ? "hand_r" : "hand_l", (Ids){0}, &h, &why) || !fingers_has_fingers(&h)) { mem_close(m); continue; }
        Loose l = {f, c, rest, &h, m, let};
        if (let) { press_down(&l); mem_close(m); continue; }
        // Fingers the clip moves are its own.
        Ats own = {0};
        for (size_t j = 0; j < f->joints.n; j++) if (j != h.joint && rig_under(f, j, h.joint)) PUSH(m, own, j);
        size_t n = c->frames.n, head = n, tail = 0, from = 0;
        bool moved = false, told = false;
        for (size_t i = 0; i < n && !moved; i++) for (size_t k = 0; k < own.n; k++) {
            Quat a = AT(c->frames.p[i], own.p[k]).r, b = local.p[own.p[k]].r;
            for (int q = 0; q < 4; q++) moved |= fabsf(a.c[q] - b.c[q]) > 1e-4f;
        }
        for (size_t i = 0; i < c->free.n; i++) told |= c->free.p[i].side == side;
        // How much of a frame's fingers is what the clip it came from had, and the longest run of frames with none of it: taken from the clip it
        // starts from or ends in, and nobody's in between, there they are ours. A walk's own come by there for a frame or two.
        Floats theirs = {0};
        for (size_t i = 0; i < n; i++) {
            float far = 0.f;
            if (moved && !told) for (size_t k = 0; k < own.n; k++) far = mostf(far, quat_degrees(quat_mul(quat_inv(local.p[own.p[k]].r), c->frames.p[i].p[own.p[k]].r)));
            PUSH(m, theirs, far);
        }
        for (size_t i = 0; i <= n; i++) {
            if (i < n && !(theirs.p[i] >= 0.02f)) continue;
            if (i > from && (tail <= head || i - from > tail - head)) { head = from; tail = i; }
            from = i + 1;
        }
        bool part = moved && !told && tail > head + 2;
        if (!part) FILL(theirs, 0.f);
        if ((!moved && !told) || part) {
            // Bodies made with hands that hang already keep them so.
            Digits hangs, to = {0};
            bool straight = fingers_straight(&h);
            if (straight) hangs = fingers_resting(m, f);
            else for (int k = 0; k < 5; k++) for (int q = 0; q < 5; q++) hangs.c[k][q] = h.digits[k].is ? h.digits[k].rest[q] : 0.f;
            if (straight || fist != 0.f) {
                fingers_ready(fist < 0.f ? "flat" : "fist", &to);
                Digits d = fingers_mix(&hangs, &to, fist < 0.f ? -fist : fist);
                // A clip that goes on from another is that one's to its last frame, and its fingers go over into these; one that fades from it has
                // less and less of them.
                bool cut = part && head > 0 && head < n && top_of(theirs, head > 3 ? head - 3 : 0, head) > 0.4f * top_of(theirs, 0, head);
                bool own_end = part && tail < n && top_of(theirs, tail, tail + 3 < n ? tail + 3 : n) > 0.4f * top_of(theirs, tail, n);
                Pose kept[2] = {{0}, {0}};
                if (cut) kept[0] = member_copy(m, c->frames.p[head - 1]);
                if (own_end) kept[1] = member_copy(m, c->frames.p[tail]);
                float soft = 0.15f * c->fps;
                // Until a body falls it is all that clip's; from there they let go.
                size_t fell = 0;
                if (!falls_at(c, &fell) || fell >= head) fell = 0;
                for (size_t i = 0; i < n; i++) {
                    if ((cut && i < head) || (own_end && i >= tail) || i < fell) continue;
                    Pose p = c->frames.p[i];
                    float whole_ = i < head ? top_of(theirs, fell, head) : i >= tail ? top_of(theirs, tail, n) : theirs.p[i] < 0.02f ? 1.f : theirs.p[i];
                    SIZED(m, was, p.n);
                    copy(was.p, p.p, p.n * sizeof(Trs));
                    fingers_onto(&h, f, rest, p, &d, ALL);
                    float x = theirs.p[i] / mostf(whole_, 0.02f), far[2] = {(float)(i + 1) - (float)head, (float)tail - (float)i};
                    if (x > 1e-3f) for (size_t k = 0; k < own.n; k++) { Quat *r = &p.p[own.p[k]].r; *r = quat_slerp(*r, was.p[own.p[k]].r, leastf(x, 1.f)); }
                    for (int e = 0; e < 2; e++) {
                        if (!kept[e].n) continue;
                        float u = clamp01f(1.f - far[e] / soft);
                        if (u > 0.f) for (size_t k = 0; k < own.n; k++) { Quat *r = &p.p[own.p[k]].r; *r = quat_slerp(*r, kept[e].p[own.p[k]].r, u * u * (3.f - 2.f * u)); }
                    }
                }
            }
        }
        if (late && (!moved || told || part)) thrown(&l, part ? (Ours){head, tail} : (Ours){0, n});
        press_down(&l);
        mem_close(m);
    }
}
