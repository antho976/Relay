// src/hide/veins.rs in C.
#include "hide/hide.h"
#include "hide/in.h"

/// One tree: where it begins, which way, and how long, wide and tall in metres. forks: how often it may still fork; before: how many strokes
/// there were before its tree began: those it runs into.
typedef struct { V3 way; float long_, wide, deep; uint32_t seed, forks; size_t before; } Tree;

static bool nearer(V3s line, size_t n, V3 at, float far) {
    for (size_t i = 0; i < n; i++) { V3 v = sub(AT(line, i), at); if (dot(v, v) < far) return true; }
    return false;
}
/// Up the limb, toward the body, if that is somewhat the way it goes already.
static V3 home(const HideGround *g, const HideFoot *f, V3 d) {
    HideHung hang;
    hide_hang(g, f, &hang);
    if (!hang.n) return d;
    size_t most_ = 0;
    for (size_t i = 1; i < hang.n; i++) if (rank(hang.c[i].by) >= rank(hang.c[most_].by)) most_ = i;
    const HideBone *b = hide_bone(g, hang.c[most_].bone);
    if (!b) return d;
    V3 up = flat(mul(b->axis, -1.f), f->up);
    return dot(up, d) > -0.2f ? up : mul(up, -1.f);
}
static void grow(Mem *m, const HideGround *g, const Tree *t, HideFoot from, HideStrokes *out) {
    float step = 0.0045f * g->s, turn = 0.f;
    HideFoot at = from;
    V3 d = flat(t->way, from.up);
    V3s line = {0};
    PUSH(m, line, at.at);
    uint32_t n = to_u32(t->long_ / step), wait = 5 + to_u32(chance(t->seed, 1) * 5.f);
    for (uint32_t k = 0; k < n; k++) {
        float own[4];
        for (uint32_t j = 0; j < 4; j++) own[j] = chance(t->seed, 16 + k * 4 + j) - 0.5f;
        // Toward where the limb goes, never straight.
        turn = turn * 0.55f + own[0] * 0.50f;
        V3 up = home(g, &at, d);
        d = unit(add(mul(add(mul(d, cosf(turn)), mul(cross(at.up, d), sinf(turn))), 0.74f), add(mul(up, 0.17f), mul(flat(t->way, at.up), 0.09f))));
        HideFoot next;
        if (!hide_step(g, &at, d, step, &next)) break;
        d = flat(d, next.up);
        at = next;
        PUSH(m, line, at.at);
        // Never round into itself.
        if (line.n > 9 && nearer(line, line.n - 9, at.at, sq(0.006f * g->s))) break;
        // Where it meets another it runs into it.
        if (k > 3) {
            bool met = false;
            for (size_t i = 0; i < t->before && !met; i++) { const HideStroke *s = &AT(*out, i); met = s->line == HIDE_LINE_VEIN && nearer(s->at, s->at.n, at.at, sq(0.0042f * g->s)); }
            if (met) break;
        }
        if (wait > 0) wait--;
        else if (t->forks > 0 && k + 4 < n) {
            wait = 6 + to_u32(chance(t->seed, 900 + k) * 9.f);
            float side = (own[1] > 0.f ? 1.f : -1.f) * (0.55f + 0.5f * (own[2] + 0.5f));
            V3 way = add(mul(d, cosf(side)), mul(cross(at.up, d), sinf(side)));
            Tree of = {way, t->long_ * (0.30f + 0.35f * (own[3] + 0.5f)), t->wide * 0.72f, t->deep * 0.72f, t->seed * 33 + k + 1, t->forks - 1, t->before};
            grow(m, g, &of, at, out);
        }
    }
    if (line.n < 4) return;
    HideStroke s = hide_stroke(m, HIDE_LINE_VEIN, hide_smooth(m, line, 2), t->wide, t->deep, t->seed);
    // It lies nearer the skin here than there, and goes under it for a while.
    float many = (float)(s.deep.n > 24 ? s.deep.n : 24);
    for (size_t k = 0; k < s.deep.n; k++) AT(s.deep, k) *= ease(0.62f + 0.75f * wave((float)k * 24.f / many / 4.5f + 7.f, t->seed ^ 0x2f));
    PUSH(m, *out, s);
}

void hide_veins(Mem *m, const HideGround *g, float much, uint32_t first, HideStrokes *out) {
    float mm = 1e-3f * g->s;
    HideFoot f;
    for (uint32_t k = 0; k < 2; k++) {
        const char *s = k ? "r" : "l";
        uint32_t seed = first * 61 + k * 7001;
        const HideBone *h = hide_bone_of(g, "hand_", s);
        V3 back;
        if (h && hide_back_of_hand(g, s, &back)) {
            static const char *const finger[4] = {"index_01_", "middle_01_", "ring_01_", "pinky_01_"};
            for (uint32_t i = 0; i < 3; i++) {
                const HideBone *a = hide_bone_of(g, finger[i], s), *b = hide_bone_of(g, finger[i + 1], s);
                if (!a || !b) continue;
                V3 from = mul(add(a->at, b->at), 0.5f);
                if (!hide_out(g, from, back, 0.05f * g->s, &f)) continue;
                Tree t = {sub(h->at, from), (0.13f + 0.10f * chance(seed, i)) * g->s, (1.7f + 0.5f * much) * mm, (0.10f + 0.95f * much) * mm, seed + i * 13, 2, out->n};
                grow(m, g, &t, f, out);
            }
            const HideBone *b = hide_bone_of(g, "lowerarm_", s);
            if (b) for (uint32_t i = 0; i < 3; i++) {
                static const float round_[3] = {10.f, 75.f, 160.f};
                V3 side = flat(v3(0.f, -1.f, 0.f), b->axis);
                float a = to_radians(round_[i] + 30.f * chance(seed, 40 + i));
                V3 way = add(mul(side, cosf(a)), mul(cross(b->axis, side), sinf(a)));
                if (!hide_out(g, lerp(b->at, b->to, 0.86f), way, 0.1f * g->s, &f)) continue;
                Tree t = {mul(b->axis, -1.f), 0.30f * g->s, (1.8f + 0.7f * much) * mm, (0.05f + 0.9f * much) * mm, seed + 100 + i * 17, 3, out->n};
                grow(m, g, &t, f, out);
            }
        }
        const HideBone *ball = hide_bone_of(g, "ball_", s), *foot = hide_bone_of(g, "foot_", s);
        if (ball && foot) for (uint32_t i = 0; i < 3; i++) {
            V3 from = add(ball->at, v3(((float)i - 1.f) * 0.02f * g->s, 0.01f, 0.f));
            if (!hide_out(g, from, v3(0.f, 0.f, 1.f), 0.12f * g->s, &f)) continue;
            Tree t = {sub(foot->at, ball->at), 0.16f * g->s, (1.5f + 0.5f * much) * mm, (0.06f + 0.72f * much) * mm, seed + 300 + i * 19, 2, out->n};
            grow(m, g, &t, f, out);
        }
        if (much > 0.45f) for (uint32_t i = 0; i < 3; i++) {
            static const struct { const char *bone; float t, deg; } at[3] = {{"calf_", 0.75f, 60.f}, {"calf_", 0.55f, 150.f}, {"upperarm_", 0.9f, 0.f}};
            const HideBone *b = hide_bone_of(g, at[i].bone, s);
            if (!b) continue;
            V3 front = flat(v3(0.f, -1.f, 0.f), b->axis);
            float a = to_radians(at[i].deg);
            if (!hide_out(g, lerp(b->at, b->to, at[i].t), add(mul(front, cosf(a)), mul(cross(b->axis, front), sinf(a))), 0.2f * g->s, &f)) continue;
            Tree t = {mul(b->axis, -1.f), 0.2f * g->s, 2.f * mm, 0.9f * (much - 0.3f) * mm, seed + 500 + i * 23, 3, out->n};
            grow(m, g, &t, f, out);
        }
    }
}

void hide_veins_at(Mem *m, const HideGround *g, const HideWhere *at, float much, const float *long_, const float *wide_, uint32_t first, HideStrokes *out) {
    float mm = 1e-3f * g->s;
    float far = long_ ? *long_ : at->word ? 0.22f * g->s : at->r * 1.3f, wide = wide_ ? *wide_ / 2.f : (1.3f + 0.7f * much) * mm;
    HideFeet from = {0};
    // Spread out, so that they branch over the place rather than tangle in it.
    for (uint32_t k = 0; k < 60000; k++) {
        if (from.n >= 40) break;
        HideFoot f;
        if (at->word) f = hide_any(g, first, k);
        else {
            V3 a = flat(fabsf(at->up.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f), at->up);
            float t = chance(first, k * 2) * TAU_F, o = sqrtf(chance(first, k * 2 + 1)) * at->r * 0.8f;
            if (!hide_near(g, add(at->at, add(mul(a, o * cosf(t)), mul(cross(at->up, a), o * sinf(t)))), at->r, &f)) continue;
        }
        HideHung hang;
        hide_hang(g, &f, &hang);
        bool no = hide_on(at, g, &f, &hang) < 0.5f;
        for (size_t i = 0; i < from.n && !no; i++) { V3 d = sub(AT(from, i).at, f.at); no = dot(d, d) < sq(0.45f * far); }
        if (no) { if (k > 6000 && from.n > 2) break; continue; }
        PUSH(m, from, f);
    }
    for (size_t i = 0; i < from.n; i++) {
        HideFoot f = AT(from, i);
        uint32_t seed = first * 17 + (uint32_t)i * 31;
        V3 a = hide_across(g, &f), up = cross(f.up, a);
        float turn = (chance(seed, 3) - 0.5f) * 0.8f;
        Tree t = {add(mul(up, cosf(turn)), mul(a, sinf(turn))), far * (0.7f + 0.6f * chance(seed, 4)), wide, (0.15f + 1.1f * much) * mm * leastf(wide / (1.6f * mm), 3.f), seed, 3, out->n};
        grow(m, g, &t, f, out);
    }
}
