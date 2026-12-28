// src/rig/lap.rs in C.
#include <float.h>
#include "dress/dress.h"
#include "dress/lap.h"

#define NEAR 0.0015f                                          // how near the skin of a palm that rests is to what it rests on, metres on a grown body
#define CURLS 3.f                                             // how much of its way from straight to curled a finger of a grown body goes in a second at the most: its first joint turns by 58 degrees on all of it
enum { FINE = 14 };                                           // in how many steps a finger is looked at from straight to curled

static const float ALL_OF_IT[5] = {1.f, 1.f, 1.f, 1.f, 1.f};
static size_t div_up(size_t a, size_t b) { return a / b + (a % b > 0); }

void lap_flat(Mem *m, const Figure *f, Pose rest, Poses frames, const LapArm *arms, size_t many, const Floats much[2]) {
    Digits lies;
    if (!fingers_ready("flat", &lies)) return;
    for (size_t a = 0; a < many && a < 2; a++) {
        bool any = false;
        for (size_t i = 0; i < much[a].n; i++) any = any || !(much[a].p[i] <= 1e-3f);
        Hand h; const char *why;
        if (!any || !fingers_of(m, f, AT(f->joints, arms[a].c[2]).name, (Ids){0}, &h, &why) || !fingers_has_fingers(&h)) continue;
        for (size_t i = 0; i < frames.n && i < much[a].n; i++) {
            float x = much[a].p[i], by[5] = {x, x, x, x, x};
            if (x > 1e-3f) fingers_onto(&h, f, rest, frames.p[i], &lies, by);
        }
    }
}

/// How far a palm at a frame has to go the way it faces, and the skin under it.
typedef struct { size_t at; float by; Side side; Trs to; } Need;
typedef struct {
    Mem *m; const Figure *f; Poses frames; size_t wrist; const Hand *h;
    Tris faces; V3s palm; Ats looks, skins[5];
    float size; bool fell;
    Digits hangs; Need *need; float (*curl)[5];
} Work;
static bool off(const Work *w, const Side *side, V3 p, V3 down, float *out) { return w->fell ? side_over(side, p, down, 0.05f * w->size, 0.25f * w->size, out) : side_far(side, p, 0.25f * w->size, out); }
static void look_some(void *of, size_t from, size_t to) {
    const Work *w = of;
    Mem *m = w->m;
    for (size_t n = from; n < to; n++) {
        // Its plates where they are as it sits or kneels so: skirts of lames that swing, a poleyn that goes by half.
        size_t at = AT(w->looks, n);
        Clip c = {.fps = 30.f};
        PUSH(m, c.frames, member_copy(m, AT(w->frames, at)));
        harness_drive(m, w->f, &c, 1);
        V3s skin = rig_posed(m, w->f, c.frames.p[0], (Floats){0}, 1);
        Tri3s tris = {0};
        SIZED(m, tris, w->faces.n);
        for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) tris.p[i].p[k] = AT(skin, w->faces.p[i].v[k]);
        Need *o = &w->need[n];
        *o = (Need){.at = at, .side = side_new(m, tris)};
        Trs g = member_at(w->f, w->frames.p[at], w->wrist);
        o->to = (Trs){g.t, quat_mul(g.r, quat_inv(w->h->rest.r)), {{1.f, 1.f, 1.f}}};
        V3 down = quat_turn(o->to.r, w->h->palm);
        for (int t = 0; t < 4; t++) {
            bool is = false;
            float gap = 0.f, d;
            for (size_t i = 0; i < w->palm.n; i++) if (off(w, &o->side, trs_point(&o->to, w->palm.p[i]), down, &d) && (!is || rank(d) < rank(gap))) { is = true; gap = d; }
            if (!is) break;
            float by = withinf(gap - NEAR * w->size, -0.12f * w->size, 0.12f * w->size);
            o->by += by;
            o->to.t = add(o->to.t, mul(down, by));
            if (fabsf(by) < 3e-4f * w->size) break;
        }
    }
}
/// The hand with one finger `x` of the way from straight to curled.
static Digits bent(const Work *w, size_t k, float x) {
    Digits d = w->hangs;
    float *c = d.c[k];
    if (k == 0) { c[0] = 2.f + 26.f * x; c[1] = 2.f; c[2] = 8.f; c[3] = 6.f + 8.f * x; c[4] = 8.f + 10.f * x; }
    else { c[0] = -14.f + 58.f * x; c[1] = w->hangs.c[k][1] + 2.f; c[2] = 8.f + 34.f * x; c[3] = 4.f + 16.f * x; c[4] = 0.f; }
    fingers_held_in(&d);
    return d;
}
static bool clear(const Work *w, const Need *n, size_t k, float x) {
    Digits d = bent(w, k, x);
    HandMoves moves = fingers_moves(w->h, &d);
    V3 down = quat_turn(n->to.r, w->h->palm);
    float least_ = FLT_MAX, far;
    for (size_t i = 0; i < w->skins[k].n; i++) if (off(w, &n->side, trs_point(&n->to, fingers_point(w->h, w->skins[k].p[i], &moves)), down, &far)) least_ = leastf(least_, far);
    return least_ >= NEAR * w->size;
}
static void curl_some(void *of, size_t from, size_t to) {
    const Work *w = of;
    for (size_t n = from; n < to; n++) for (size_t k = 0; k < 5; k++) {
        float *o = &w->curl[n][k];
        *o = 0.f;
        if (!w->h->digits[k].is) continue;
        int s = 0;
        while (s <= FINE && clear(w, &w->need[n], k, (float)s / (float)FINE)) s++;
        if (s > FINE) { *o = 0.45f; continue; }
        if (!s) continue;
        float a = (float)(s - 1) / (float)FINE, z = (float)s / (float)FINE;
        for (int i = 0; i < 4; i++) { float mid = (a + z) / 2.f; if (clear(w, &w->need[n], k, mid)) a = mid; else z = mid; }
        *o = a;
    }
}
/// One at the edge of a thigh touches it at one look and nothing at the next: it begins to straighten before it has to, and is never in it.
static void straighten(const Work *w, size_t a, size_t b, float fps) {
    size_t x = w->need[a].at, y = w->need[b].at;
    float far = CURLS / (fps * sqrtf(w->size)) * (float)(x > y ? x - y : y - x);
    for (int k = 0; k < 5; k++) w->curl[a][k] = leastf(w->curl[a][k], w->curl[b][k] + far);
}
static void *room(Mem *m, size_t bytes) { size_t cap = 0; return mem_grow(m, NULL, &cap, 1, bytes); }
/// Every so many of a list, so that at most `most` are left.
static Ats some_of(Mem *m, Ats l, size_t most) { Ats o = {0}; size_t step = div_up(l.n, most); for (size_t i = 0; i < l.n; i += step ? step : 1) PUSH(m, o, l.p[i]); return o; }

void lap_on_thighs(Mem *m, const Figure *f, Pose rest, Poses frames, const LapArm *arms, size_t many, const Floats much_of[2], bool fell, float fps, unsigned threads) {
    Words names = moved_plains(m, f);
    size_t pelvis = moved_find(names, "pelvis"), spine = moved_find(names, "spine_01"), joints = f->joints.n;
    if (pelvis == NO_BONE || spine == NO_BONE) return;
    // All that is below the waist: thighs, and the coat or the skirt over them. What swings from the waist too, but nothing of an arm or of the
    // head.
    Flags low = {0}, hung = rig_added(m, f);
    SIZED(m, low, joints);
    for (size_t j = 0; j < joints; j++) {
        low.p[j] = j != pelvis && rig_under(f, j, pelvis) && !rig_under(f, j, spine);
        if (low.p[j] || !AT(hung, j)) continue;
        bool apart = false;
        for (size_t k = 0; k < joints && !apart; k++) apart = (starts_with(names.p[k], "clavicle") || starts_with(names.p[k], "neck")) && rig_under(f, j, k);
        low.p[j] = !apart;
    }
    Tris faces = {0}, all = dress_tris(m, &f->mesh);
    for (size_t i = 0; i < all.n; i++) {
        const uint32_t *v = all.p[i].v;
        bool is = true;
        for (int k = 0; k < 3 && is; k++) is = v[k] < f->skin.n && AT(low, f->skin.p[v[k]].c[0].bone);
        if (is) PUSH(m, faces, all.p[i]);
    }
    if (faces.n < 20) return;
    for (size_t a = 0; a < many && a < 2; a++) {
        const Floats *much = &much_of[a];
        const size_t *arm = arms[a].c;
        Ats on = {0};
        for (size_t i = 0; i < frames.n; i++) if (AT(*much, i) > 0.6f) PUSH(m, on, i);
        Hand h; const char *why;
        if (!on.n || !fingers_of(m, f, AT(f->joints, arm[2]).name, (Ids){0}, &h, &why)) continue;
        Work w = {.m = m, .f = f, .frames = frames, .wrist = arm[2], .h = &h, .faces = faces, .size = mostf(h.k, 0.05f), .fell = fell};
        w.looks = some_of(m, on, 12);
        if (w.looks.p[w.looks.n - 1] != on.p[on.n - 1]) PUSH(m, w.looks, on.p[on.n - 1]);
        if (!fingers_straight(&h)) { for (int k = 0; k < 5; k++) if (h.digits[k].is) copy(w.hangs.c[k], h.digits[k].rest, sizeof w.hangs.c[k]); }
        else if (!fingers_ready("relaxed", &w.hangs)) w.hangs = (Digits){0};
        // The palm's own skin: the roots of fingers are bent out of the way of it after.
        Ats own = {0};
        for (size_t i = 0; i < h.inside.n; i++) if (fingers_most(&AT(h.skin, h.inside.p[i])) == 0) PUSH(m, own, h.inside.p[i]);
        own = some_of(m, own, 80);
        for (size_t i = 0; i < own.n; i++) PUSH(m, w.palm, h.skin.p[own.p[i]].p);
        if (!w.palm.n) continue;
        size_t looks = w.looks.n;
        w.need = room(m, looks * sizeof *w.need);
        w.curl = room(m, looks * sizeof *w.curl);
        share(looks, 1, threads, look_some, &w);
        #define BEFORE(i) ({ size_t k_ = 0; while (k_ < looks && w.need[k_].at <= (i)) k_++; k_; })
        // Each finger from straight to curled, as far as the first that touches, at each of these: the lap turns under it as the trunk goes.
        if (fingers_has_fingers(&h)) {
            for (size_t k = 0; k < 5; k++) {
                Ats skin = {0};
                for (size_t i = 0; i < h.skin.n; i++) { size_t s = fingers_most(&h.skin.p[i]); if (s > k * 3 && s <= k * 3 + 3) PUSH(m, skin, i); }
                w.skins[k] = some_of(m, skin, 60);
            }
            share(looks, 1, threads, curl_some, &w);
            for (size_t i = 1; i < looks; i++) straighten(&w, i, i - 1, fps);
            for (size_t i = looks; i-- > 1;) straighten(&w, i - 1, i, fps);
            Digits *laid = room(m, looks * sizeof *laid);
            for (size_t i = 0; i < looks; i++) for (size_t k = 0; k < 5; k++) {
                Digits d = h.digits[k].is ? bent(&w, k, w.curl[i][k]) : w.hangs;
                copy(laid[i].c[k], d.c[k], sizeof d.c[k]);
            }
            for (size_t i = 0; i < frames.n && i < much->n; i++) {
                size_t k = BEFORE(i);
                Digits d = k == 0 ? laid[0] : laid[k - 1];
                if (k > 0 && k < looks) d = fingers_mix(&laid[k - 1], &laid[k], (float)(i - w.need[k - 1].at) / (float)(w.need[k].at - w.need[k - 1].at));
                d = fingers_mix(&w.hangs, &d, withinf(much->p[i], 0.f, 1.f));
                fingers_onto(&h, f, rest, frames.p[i], &d, ALL_OF_IT);
            }
        }
        for (size_t i = 0; i < frames.n; i++) {
            float x = much->p[i];
            if (!(x > 1e-3f)) continue;
            size_t k = BEFORE(i);
            float by = w.need[k ? k - 1 : 0].by;
            if (k > 0 && k < looks) by = by + (w.need[k].by - by) * (float)(i - w.need[k - 1].at) / (float)(w.need[k].at - w.need[k - 1].at);
            Trs g = member_at(f, frames.p[i], arm[2]);
            V3 down = quat_turn(quat_mul(g.r, quat_inv(h.rest.r)), h.palm);
            // A thigh past its reach is reached for softly: held straight until it is not, the elbow would snap. By as much as it is there: an arm
            // that hangs straight stays so.
            member_bend(f, frames.p[i], arm, add(g.t, mul(down, by * x)), NULL, 1.f, 0.06f * withinf(x, 0.f, 1.f));
            member_turned(f, frames.p[i], arm[2], g.r, 1.f);
        }
        #undef BEFORE
    }
}

void lap_calm(Mem *m, Poses frames, const LapArm *arms, size_t many, const Floats held[2], float most) {
    size_t n = frames.n;
    if (n < 2) return;
    LIST(Quat, Quats);
    Floats goes = {0}; Quats was = {0};
    SIZED(m, goes, n - 1); SIZED(m, was, n);
    for (size_t a = 0; a < many && a < 2; a++) for (int c = 0; c < 3; c++) {
        size_t j = arms[a].c[c];
        for (int r = 0; r < 60; r++) {
            bool still = true, went = false;
            for (size_t i = 0; i < n; i++) was.p[i] = AT(frames.p[i], j).r;
            for (size_t i = 1; i < n; i++) { goes.p[i - 1] = quat_degrees(quat_mul(quat_inv(was.p[i - 1]), was.p[i])); still = still && goes.p[i - 1] <= most; }
            if (still) break;
            for (size_t i = 1; i + 1 < n; i++) {
                if (AT(held[a], i) > 0.97f || mostf(goes.p[i - 1], goes.p[i]) <= most) continue;
                frames.p[i].p[j].r = quat_slerp(was.p[i], quat_slerp(was.p[i - 1], was.p[i + 1], 0.5f), 0.6f);
                went = true;
            }
            if (!went) break;
        }
    }
}

static bool laps(const Clip *c) {
    if (c->lap.n != c->frames.n) return false;
    for (size_t i = 0; i < c->lap.n; i++) if (c->lap.p[i].c[0] > 0.6f || c->lap.p[i].c[1] > 0.6f) return true;
    return false;
}
bool lap_lies(const Figure *f) {
    if (f->chains.n) for (size_t i = 0; i < f->clips.n; i++) if (laps(&f->clips.p[i])) return true;
    return false;
}
LapLaids lap_swung(Mem *m, const Figure *f, unsigned threads) {
    LapLaids o = {0};
    Words names = moved_plains(m, f);
    LapArm arms[2];
    static const char *const PARTS[2][3] = {{"upperarm_l", "lowerarm_l", "hand_l"}, {"upperarm_r", "lowerarm_r", "hand_r"}};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) if ((arms[s].c[k] = moved_find(names, PARTS[s][k])) == NO_BONE) return o;
    Pose rest = {0};
    rig_globals(m, &f->joints, rig_rest(m, f), &rest);
    for (size_t i = 0; i < f->clips.n; i++) {
        const Clip *c = &f->clips.p[i];
        if (!laps(c)) continue;
        Clip own = {.fps = c->fps, .frames = member_copies(m, c->frames)};
        Floats much[2] = {0};
        for (int k = 0; k < 2; k++) for (size_t t = 0; t < c->lap.n; t++) PUSH(m, much[k], c->lap.p[t].c[k]);
        lap_on_thighs(m, f, rest, own.frames, arms, 2, much, true, c->fps, threads);
        rig_drive(m, f, &own);
        sole_helpers(m, f, &own);
        PUSH(m, o, (LapLaid){i, own.frames});
    }
    return o;
}
void lap_onto(const LapLaids *of, Figure *f) { for (size_t i = 0; i < of->n; i++) AT(f->clips, of->p[i].clip).frames = of->p[i].frames; }
