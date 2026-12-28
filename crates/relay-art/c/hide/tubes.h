// For the test.c of c/hide and c/graft alone: a body of tubes round its bones, with a skin round each, and a face that is about where one is.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include "hide/hide.h"

static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void num(float x) { uint32_t b; if (x != x) x = 0.f; copy(&b, &x, 4); put(&b, 4); }          // a NaN has a sign that two compilers may not agree on
static void place3(V3 v) { for (int k = 0; k < 3; k++) num(v.c[k]); }
static uint32_t dice = 7;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static double part(void) { return (double)die(10000) / 10000.; }
/// Numbers from 0 to 1 thrown before they are used: which of two in one statement is thrown first is each compiler's own.
static double R[64];
static void throw_all(void) { for (int i = 0; i < 64; i++) R[i] = part(); }
#define PART (R[__COUNTER__ % 64])
#define PICK(n) ((uint32_t)(PART * (double)(n)))
static Text said(const char *s) { return (Text){s, strlen(s)}; }
/// None far off nor near to nothing: fine lines go by how much skin there is, and are held by more boxes than there is memory, here and in the Rust.
static float spoilt(bool bad, float x) { return bad && !die(400) ? NAN : x; }
static const char *nearest(void *of, const char *name, const char *const *names, size_t n) { (void)of; (void)name; return n ? names[0] : NULL; }
static bool looks(void *of, Mem *m, const char *s, D3 *from, D3 *way, const char **why) {
    const V3s *at = of;                        // of the body as it was made
    if (!die(12)) { *why = rig_words(m, "no such place as %s", rig_quoted(m, s)); return false; }
    // Out of the middle of a ring through one of its points.
    size_t v = die((uint32_t)at->n), from_ = v / 14 * 14;
    V3 mid = {{0.f, 0.f, 0.f}};
    for (size_t i = 0; i < 14; i++) mid = add(mid, mul(AT(*at, from_ + i), 1.f / 14.f));
    V3 out = sub(AT(*at, v), mid);
    *from = d3((double)mid.c[0], (double)mid.c[1], (double)mid.c[2]);
    *way = d3((double)out.c[0], (double)out.c[1], (double)out.c[2]);
    return true;
}
__attribute__((unused)) static bool pen_regions(void *of, Mem *m, HideLoops loops, HideLoops *out) { (void)of; (void)m; *out = loops; return loops.n > 0; }
__attribute__((unused)) static bool pen_drawn(void *of, Mem *m, const char *s, HideLoops *out, const char **why) {
    (void)of;
    if (!*s) { *why = "nothing is drawn"; return false; }
    *out = (HideLoops){0};
    for (int k = 0; k < 2; k++) {
        D2s l = {0};
        for (int i = 0; i < 9; i++) { double a = i * .698, r = k ? .2 : .5 + .1 * (i % 2); PUSH(m, l, ((D2){{.5 + r * cos(k ? -a : a), .5 + r * sin(k ? -a : a)}})); }
        PUSH(m, *out, l);
    }
    return true;
}
__attribute__((unused)) static bool pen_text(void *of, Mem *m, const char *s, const char *font, HideLoops *out, const char **why) { (void)font; return pen_drawn(of, m, s, out, why); }

static HideFace face(V3 at) {
    HideFace f = {.at = at, .cm = .01f, .eye = {{3.2f, 2.f, 9.f}}, .ball = 1.2f, .lid = .3f, .open = {1.4f, .5f, .4f}, .tilt = .1f, .mouth = {{{0.f, -5.f, 10.f}}, {{2.6f, -5.f, 9.f}}}, .lips = {.8f, .9f},
        .nose = {{0.f, -1.f, 12.f}}, .nose_wide = 1.8f, .cheek = {{4.5f, -1.5f, 7.5f}}, .ear = {{7.5f, 0.f, 0.f}}, .ear_size = 6.f, .chin = {{0.f, -9.f, 9.f}}, .hinge = {{5.f, -3.f, 1.f}}, .jaw = 6.f, .iris = .6f};
    return f;
}
/// Finer and thicker than bones ask for: a ring of 14 points each 3 cm or so; only some of its bones, for a whole skin has some millions of marks. `bad`: some of its places are none; `hangs`: some of what they hang by.
static Figure tubes(Mem *m, bool bad, bool hangs) {
    Build b = {1. + part() * .1, 1., 1., 1., 1., 1., 1., true, 0};
    SkelBones bones;
    Figure f = {.name = "body", .lift = .13f};
    const char *why;
    if (!skel_template(m, "human", &b, (NearAsk){NULL, nearest}, &bones, &why) && !skel_template(m, skel_KINDS[0], &b, (NearAsk){NULL, nearest}, &bones, &why)) give_up(why);
    if (!skel_hang(m, bones, (NearAsk){NULL, nearest}, &f.joints, &why)) give_up(why);
    Pose g = rig_stands(m, &f);
    V3s at = {0};
    Tris tris = {0};
    Data slot = {.kind = OF_U32}, normal = {.kind = OF_V3};
    for (size_t j = 1; j < f.joints.n; j++) {
        size_t up = AT(f.joints, j).parent;
        const char *name = AT(f.joints, j).name;
        if (up == NO_BONE || !(strstr(name, "spine") || strstr(name, "head") || strstr(name, "neck") || strstr(name, "index") || strstr(name, "hand_l") || strstr(name, "foot_l") || strstr(name, "calf_l"))) continue;
        V3 a = AT(g, up).t, e = AT(g, j).t, way = unit(sub(e, a)), side = unit(cross(way, fabsf(way.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), over = cross(way, side);
        float far = len(sub(e, a)), thick = leastf(.05f, .006f + far * .2f);
        uint32_t from = (uint32_t)at.n, rings = 2 + (uint32_t)(far / .03f);
        if (!(far > 1e-4f)) continue;
        for (uint32_t r = 0; r < rings; r++) for (uint32_t k = 0; k < 14; k++) {
            float t = (float)r / (float)(rings - 1), w = (float)k * .4487990f;
            V3 p = add(lerp(a, e, t), mul(add(mul(side, cosf(w)), mul(over, sinf(w))), thick));
            for (int q = 0; q < 3; q++) p.c[q] = spoilt(bad, p.c[q]);
            PUSH(m, at, p);
            Share h[2] = {{(uint16_t)up, 1.f - t * .5f}, {(uint16_t)j, t * .5f}};
            for (int q = 0; q < 2; q++) h[q].by = spoilt(hangs, h[q].by);
            PUSH(m, f.skin, rig_hang((Shares){h, 2, 2}));
            if (r) for (int q = 0; q < 2; q++) {
                uint32_t i = from + r * 14 + k, o = from + r * 14 + (k + 1) % 14;
                PUSH(m, tris, q ? (Tri){{i - 14, o, i}} : (Tri){{i - 14, o - 14, o}});
                PUSH(m, slot.u32, 0);
            }
        }
    }
    f.mesh = mesh_of_tris(m, at, tris);
    mesh_set(m, &f.mesh, "slot", BY_FACE, &slot);
    V3s n = rig_smooth_normals(m, &f.mesh);
    for (size_t c = 0; c < f.mesh.corners.n; c++) PUSH(m, normal.v3, AT(n, AT(f.mesh.corners, c)));
    mesh_set(m, &f.mesh, "normal", BY_CORNER, &normal);
    PUSH(m, f.parts, "");
    PUSH(m, f.mats, "Skin");
    return f;
}
static V3 head_of(Mem *m, const Figure *f) { Pose g = rig_stands(m, f); size_t j = rig_joint(f, "head"); return j == NO_BONE ? v3(0.f, 0.f, 1.6f) : add(AT(g, j).t, v3(0.f, 0.f, .08f)); }
