// Hands that meet. A clip goes from body to body by how each bone turns, so with arms, shoulders or a girth of another length two hands on one
// sword part, and a hand on a hip goes into it. Where the first body's hands were near one another, or near its own head, chest, hips or thighs, they
// are put as near on the second, by how large it is there; further off they are free, as they came.
#include <stdlib.h>
#include "motion/move.h"
#include "retarget/in.h"

/// Where a palm is, as its hand has it.
static V3 palm_of(Mem *m, const Figure *f, Pose rest, size_t hand, char side) {
    static const char *const ON[] = {"middle_01", "index_01", "ring_01"};
    const size_t up = AT(f->joints, hand).parent; const Trs *h = &AT(rest, hand); V3 to = {{0.f, 0.f, 0.f}};
    for (size_t k = 0; k < 3; k++) { const size_t j = rig_joint(f, rig_words(m, "%s_%c", ON[k], side)); if (j != NO_BONE) { to = mul(sub(AT(rest, j).t, h->t), 0.85f); break; } }
    // No fingers: on the way the forearm goes, a third of its length.
    if (len(to) < 1e-5f && up != NO_BONE) to = mul(sub(h->t, AT(rest, up).t), 0.3f);
    return quat_turn(quat_inv(h->r), to);
}
static size_t next_of(const Figure *f, size_t bone) {
    // Up the back, down a leg; a head has none that says how it goes on.
    for (size_t j = bone + 1; j < f->joints.n; j++) if (f->joints.p[j].parent == bone && !strstr(f->joints.p[j].name, "twist") && (!strncmp(f->joints.p[j].name, "spine", 5) || !strncmp(f->joints.p[j].name, "neck", 4) || !strncmp(f->joints.p[j].name, "head", 4) || !strncmp(f->joints.p[j].name, "calf", 4))) return j;
    return NO_BONE;
}
#define ALONG 5
#define AROUND 12
#define SECTOR 30.f
/// A bone of the body in its own frame: the line on it, what is ahead of that and beside it, and how far the skin is off it that way.
typedef struct { V3 line, ahead, side; float skin[ALONG][AROUND]; } Girth;
static float girth_at(const Girth *g, float along, float round) {
    const float a = withinf(along, 0.f, 1.f) * (ALONG - 1), r = round / SECTOR + (float)(2 * AROUND); const size_t i = (size_t)leastf(a, (float)ALONG - 1.001f), k = (size_t)r; const float x = a - (float)i, y = r - (float)k;
    const float *p = g->skin[i], *q = g->skin[i + 1]; const size_t u = k % AROUND, v = (k + 1) % AROUND;
    return (p[u] * (1.f - y) + p[v] * y) * (1.f - x) + (q[u] * (1.f - y) + q[v] * y) * x;
}
/// `bone` stands at `at`, `end` is where its line goes, as it has it; false where there is no skin to go by.
static bool girth(const Figure *f, const Trs *at, V3 end, size_t bone, Girth *g) {
    const V3 fore = quat_turn(quat_inv(at->r), v3(0.f, -1.f, 0.f)); const float l2 = mostf(dot(end, end), 1e-9f);
    *g = (Girth){.line = end, .ahead = unit(sub(fore, mul(end, dot(fore, end) / l2)))};
    g->side = unit(cross(g->ahead, end));
    size_t n = 0;
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        const __typeof__(*f->skin.p) *c = &f->skin.p[v]; float by = 0.f;
        for (size_t k = 0; k < 4; k++) if (c->c[k].bone == bone) by += c->c[k].by;
        if (by < 0.3f) continue;
        const V3 o = quat_turn(quat_inv(at->r), sub(f->mesh.at.p[v], at->t)); const float along = dot(o, end) / l2; const V3 out = sub(o, mul(end, along));
        if (along < -0.25f || along > 1.25f) continue;
        const float r = to_degrees(atan2f(dot(out, g->side), dot(out, g->ahead))) / SECTOR + (float)AROUND + 0.5f; float *x = &g->skin[(size_t)(withinf(along, 0.f, 1.f) * (ALONG - 1) + 0.5f)][(size_t)r % AROUND];
        *x = mostf(*x, len(out)); n++;
    }
    if (n < 24) return false;
    // A place with no point of its own has its neighbours' skin.
    for (int again = 0; again < ALONG + AROUND; again++) {
        const Girth was = *g;
        for (size_t i = 0; i < ALONG; i++) for (size_t k = 0; k < AROUND; k++) if (was.skin[i][k] <= 0.f) {
            float sum = 0.f, many = 0.f; const float near[4] = {was.skin[i][(k + 1) % AROUND], was.skin[i][(k + AROUND - 1) % AROUND], i ? was.skin[i - 1][k] : 0.f, i + 1 < ALONG ? was.skin[i + 1][k] : 0.f};
            for (size_t q = 0; q < 4; q++) if (near[q] > 0.f) { sum += near[q]; many += 1.f; }
            if (many > 0.f) g->skin[i][k] = sum / many;
        }
    }
    return true;
}
/// How thick a hand is about its middle, 0 for one with no skin.
static float stout(const Figure *f, Pose rest, size_t hand, V3 palm) {
    const Trs *h = &AT(rest, hand); const V3 a = h->t, b = trs_point(h, mul(palm, 1.2f)); float sum = 0.f, many = 0.f;
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) if (f->skin.p[v].c[0].bone == hand) { sum += to_segment(f->mesh.at.p[v], a, b).far; many += 1.f; }
    return many > 0.f ? sum / many : 0.f;
}
/// A bone of the trunk, the head or a thigh in both, and how thick it is.
typedef struct { size_t bone[2]; Girth is[2]; } Anchor;
enum { TOUCHES = 4 };                   // a hand's wrist, palm, and the tips of its long fingers
typedef struct { size_t limb[3], was[3]; V3 palm, was_palm; size_t tip[2][2]; } Arm;
typedef struct { Arm arm[2]; Anchor on[8]; size_t n; float reach, was_reach, more; } Pairing;            // more: how much thicker its hand is than the first one's, made as large

static bool paired(Mem *m, const Figure *from, const Figure *to, Pose rs, Pose rt, Pairing *out) {
    static const char *const ARM[3] = {"upperarm", "lowerarm", "hand"}, *const BODY[] = {"head", "spine_05", "spine_03", "spine_01", "pelvis", "thigh_l", "thigh_r"};
    *out = (Pairing){.n = 0};
    for (int s = 0; s < 2; s++) {
        Arm *a = &out->arm[s]; const char side = s ? 'r' : 'l'; size_t *was = a->was;
        for (int k = 0; k < 3; k++) { const char *is = rig_words(m, "%s_%c", ARM[k], side); if ((a->limb[k] = rig_joint(to, is)) == NO_BONE || (was[k] = rig_joint(from, is)) == NO_BONE) return false; }
        out->reach += (len(sub(AT(rt, a->limb[1]).t, AT(rt, a->limb[0]).t)) + len(sub(AT(rt, a->limb[2]).t, AT(rt, a->limb[1]).t))) * 0.5f;
        out->was_reach += (len(sub(AT(rs, was[1]).t, AT(rs, was[0]).t)) + len(sub(AT(rs, was[2]).t, AT(rs, was[1]).t))) * 0.5f;
        a->palm = palm_of(m, to, rt, a->limb[2], side);
        a->was_palm = palm_of(m, from, rs, was[2], side);
        for (int k = 0; k < 2; k++) { const char *is = rig_words(m, "%s_03_%c", k ? "index" : "middle", side); a->tip[k][0] = rig_joint(from, is); a->tip[k][1] = rig_joint(to, is); }
    }
    if (!(out->reach > 1e-4f) || !(out->was_reach > 1e-4f)) return false;
    const float thick = stout(to, rt, out->arm[0].limb[2], out->arm[0].palm), was_ = stout(from, rs, out->arm[0].was[2], out->arm[0].was_palm);
    out->more = thick > 0.f ? mostf(thick - (was_ > 0.f ? was_ : 0.047f * out->was_reach) * out->reach / out->was_reach, 0.f) : 0.f;
    for (size_t i = 0; i < sizeof BODY / sizeof *BODY; i++) {
        const size_t a = rig_joint(from, BODY[i]), b = rig_joint(to, BODY[i]);
        if (a == NO_BONE || b == NO_BONE) continue;
        // A back of three has fewer places than one of five: each of its bones once.
        bool had = false;
        for (size_t q = 0; q < out->n; q++) had |= out->on[q].bone[0] == a || out->on[q].bone[1] == b;
        if (had) continue;
        Anchor o = {.bone = {a, b}};
        bool skin[2];
        for (int w = 0; w < 2; w++) {
            const Figure *f = w ? to : from; const Pose r = w ? rt : rs; const Trs *at = &AT(r, o.bone[w]); const size_t on = next_of(f, o.bone[w]); const float size = (w ? out->reach : out->was_reach) / 0.55f;
            const V3 end = on == NO_BONE ? add(at->t, v3(0.f, 0.f, 0.16f * size)) : AT(r, on).t;
            skin[w] = girth(f, at, quat_turn(quat_inv(at->r), sub(end, at->t)), o.bone[w], &o.is[w]);
        }
        // Clips that came without a body are taken for those of one as stout as this.
        const float usual = (i == 0 ? 0.09f : i < 5 ? 0.13f : 0.075f) / 0.55f;
        for (int w = 0; w < 2; w++) if (!skin[w]) for (size_t x = 0; x < ALONG; x++) for (size_t y = 0; y < AROUND; y++)
            o.is[w].skin[x][y] = skin[!w] ? o.is[!w].skin[x][y] * (w ? out->reach / out->was_reach : out->was_reach / out->reach) : usual * (w ? out->reach : out->was_reach);
        out->on[out->n++] = o;
    }
    return true;
}
static float fades(float x, float full, float none) { return 1.f - soft01f(clamp01f((x - full) / (none - full))); }
static void moved_by(const Figure *f, Pose p, const Arm *a, V3 by) {
    if (len(by) < 0.0015f) return;
    member_bend(f, p, a->limb, add(member_at(f, p, a->limb[2]).t, by), NULL, 1.f, 0.f);
}
/// How deep a point is in a bone's skin, and the way out.
static float deep(const Girth *g, const Trs *at, V3 p, V3 *out) {
    const V3 o = quat_turn(quat_inv(at->r), sub(p, at->t)); const float along = dot(o, g->line) / mostf(dot(g->line, g->line), 1e-9f); const V3 off = sub(o, mul(g->line, along)); const float far = len(off);
    if (along < -0.1f || along > 1.1f || far < 1e-5f) return -1.f;
    *out = quat_turn(at->r, mul(off, 1.f / far));
    return girth_at(g, along, to_degrees(atan2f(dot(off, g->side), dot(off, g->ahead)))) - far;
}
/// A hand that is further into the body than it was in the first one's comes out as far as that.
static void let_out(const Figure *to, Pose p, const Pairing *w, const Arm *a, Pose g) {
    const float k = w->reach / w->was_reach;
    for (int again = 0; again < 3; again++) {
        V3 by = {{0.f, 0.f, 0.f}}; float most_ = 0.004f * w->reach;
        for (int q = 0; q < TOUCHES; q++) {
            if (q > 1 && (a->tip[q - 2][0] == NO_BONE || a->tip[q - 2][1] == NO_BONE)) continue;
            const Trs h = member_at(to, p, q > 1 ? a->tip[q - 2][1] : a->limb[2]), *f = &AT(g, q > 1 ? a->tip[q - 2][0] : a->was[2]);
            const V3 now = q == 1 ? trs_point(&h, a->palm) : h.t, was = q == 1 ? trs_point(f, a->was_palm) : f->t;
            for (size_t i = 0; i < w->n; i++) {
                V3 way, no; const Trs t = member_at(to, p, w->on[i].bone[1]);
                const float in = deep(&w->on[i].is[1], &t, now, &way), had = mostf(deep(&w->on[i].is[0], &AT(g, w->on[i].bone[0]), was, &no), -0.03f * w->was_reach);
                if (in - had * k + w->more > most_) { most_ = in - had * k + w->more; by = mul(way, most_); }
            }
        }
        if (len(by) < 1e-5f) return;
        moved_by(to, p, a, by);
    }
}
void retarget_hands(const Figure *from, const Clip *was, const Figure *to, Clip *c, RetargetHands *said) {
    Mem own; Pairing w; Pose p = {0}, g = {0};
    *said = (RetargetHands){0};
    if (!was->frames.n || !c->frames.n) return;
    mem_open(&own);
    const Pose rs = rig_stands(&own, from), rt = rig_stands(&own, to);
    const bool can = paired(&own, from, to, rs, rt, &w); const float k_ = can ? w.reach / w.was_reach : 1.f;
    if (can) for (size_t i = 0; i < c->frames.n; i++) {
        Pose *o = &c->frames.p[i]; V3 a[2]; bool near = false;
        clip_at(&own, was, (float)i / c->fps, &p);
        rig_globals(&own, &from->joints, p, &g);
        for (int s = 0; s < 2; s++) a[s] = trs_point(&AT(g, w.arm[s].was[2]), w.arm[s].was_palm);
        for (int s = 0; s < 2; s++) {
            // Hanging down or stretched out it is near nothing by intent.
            const V3 top = AT(g, w.arm[s].was[0]).t; const float bent_ = fades(len(sub(AT(g, w.arm[s].was[2]).t, top)) / (2.f * w.was_reach), 0.82f, 0.92f);
            if (!(bent_ > 0.f)) continue;
            V3 by = {{0.f, 0.f, 0.f}}; float sum = 0.f, most_ = 0.f;
            const Trs h = member_at(to, *o, w.arm[s].limb[2]); const V3 at = trs_point(&h, w.arm[s].palm);
            for (size_t k = 0; k < w.n; k++) {
                const Anchor *x = &w.on[k]; const Trs *f = &AT(g, x->bone[0]), t = member_at(to, *o, x->bone[1]);
                const Girth *q0 = &x->is[0], *q1 = &x->is[1]; const V3 off = quat_turn(quat_inv(f->r), sub(a[s], f->t)); const float along = withinf(dot(off, q0->line) / mostf(dot(q0->line, q0->line), 1e-9f), 0.f, 1.f);
                const V3 out = sub(off, mul(q0->line, along)); const float far = len(out); if (far < 1e-5f) continue;
                const float ahead = dot(out, q0->ahead), side = dot(out, q0->side), up = dot(out, unit(q0->line)), round = to_degrees(atan2f(side, ahead));
                const float air = far - girth_at(q0, along, round), much = fades(air, 0.10f * w.was_reach, 0.30f * w.was_reach) * bent_;
                if (!(much > 0.f)) continue;
                // As far off the skin there, at the same share of the bone and on the same side of it.
                const float now = mostf(girth_at(q1, along, round) + mostf(air, 0.045f * w.was_reach) * k_ + w.more * much, 0.f) / far;
                const V3 goal = trs_point(&t, add(mul(q1->line, along), mul(add(add(mul(q1->ahead, ahead), mul(q1->side, side)), mul(unit(q1->line), up)), now)));
                const float q = much / mostf(air * air / (w.was_reach * w.was_reach), 0.001f);
                by = add(by, mul(sub(goal, at), q));
                sum += q; most_ = mostf(most_, much);
            }
            if (sum > 0.f) { moved_by(to, *o, &w.arm[s], mul(by, most_ / sum)); near = true; }
        }
        for (int s = 0; s < 2; s++) let_out(to, *o, &w, &w.arm[s], g);
        // On one another last: what both hold is one thing.
        const V3 want = mul(sub(a[1], a[0]), w.reach / w.was_reach); const float x = fades(len(sub(a[1], a[0])), 0.60f * w.was_reach, 1.05f * w.was_reach);
        if (x > 0.f) {
            // Twice: what one arm is too short for the other hand comes for.
            for (int turn = 0; turn < 2; turn++) {
                V3 b[2];
                for (int s = 0; s < 2; s++) { const Trs h = member_at(to, *o, w.arm[s].limb[2]); b[s] = trs_point(&h, w.arm[s].palm); }
                const V3 off = mul(sub(want, sub(b[1], b[0])), 0.5f * x);
                moved_by(to, *o, &w.arm[0], mul(off, -1.f));
                moved_by(to, *o, &w.arm[1], off);
            }
            V3 b[2];
            for (int s = 0; s < 2; s++) { const Trs h = member_at(to, *o, w.arm[s].limb[2]); b[s] = trs_point(&h, w.arm[s].palm); }
            const float left = len(sub(want, sub(b[1], b[0])));
            if (x > 0.99f && left > said->left) { said->left = left; said->at = (float)i / c->fps; }
            said->together += x > 0.5f;
        }
        said->near += near;
    }
    mem_close(&own);
}

const char *retarget_lost(Mem *m, const Figure *from, const Clip *c, const Figure *to) {
    const char *all = NULL; size_t n = 0;
    for (size_t j = 0; j < from->joints.n; j++) {
        const char *is = from->joints.p[j].name; float most_ = 0.f;
        // The bones of a back and a neck are shared out among those there are, and helpers are the other's own business.
        if (rig_joint(to, is) != NO_BONE || !strncmp(is, "spine_", 6) || !strncmp(is, "neck_", 5) || !strcmp(is, "root") || LIMB_HAS(is, "twist", "roll", "ik", "_end", "half", "_own")) continue;
        for (size_t i = 0; i < c->frames.n; i++) if (j < c->frames.p[i].n) most_ = mostf(most_, quat_degrees(quat_mul(quat_inv(c->frames.p[0].p[j].r), c->frames.p[i].p[j].r)));
        if (most_ < 5.f) continue;
        n++;
        if (n <= 6) all = all ? rig_words(m, "%s, %s", all, is) : is;
    }
    return n ? rig_words(m, "it turns %s%s, and %s has no such bone%s: that is not to be seen here", all, n > 6 ? rig_words(m, " and %zu more", n - 6) : "", to->name, n > 1 ? "s" : "") : NULL;
}
