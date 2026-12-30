// Skeletons, skins and clips by themselves, with no Rust round them, for the checkers:
//   test all <threads>   bodies of every kind with a skin round their bones and clips made up: everything asked of them, in one number
//   test bad <n>         n of them spoilt: numbers that are none, bones and points that hang on nothing much, clips of one frame, parts of none
// run: all 1
// run: bad 60
// threads: all 8
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "rig/motion.h"
#include "rig/mount.h"
#include "fig/taut.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static float both(uint32_t *s) { return real(s) * 2.f - 1.f; }
static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void num(float x) { uint32_t b; if (x != x) x = 0.f; memcpy(&b, &x, 4); put(&b, 4); }          // a NaN has a sign that two compilers may not agree on
static void place3(V3 v) { for (int k = 0; k < 3; k++) num(v.c[k]); }
static void points(V3s v) { for (size_t i = 0; i < v.n; i++) place3(v.p[i]); }
static void pose(Pose p) { for (size_t i = 0; i < p.n; i++) { place3(p.p[i].t); for (int k = 0; k < 4; k++) num(p.p[i].r.c[k]); place3(p.p[i].s); } }
static void clip(const Clip *c) { for (size_t i = 0; i < c->frames.n; i++) pose(c->frames.p[i]); }
static float num_of(uint32_t *s, bool bad, float x) { static const float BAD[8] = {0.f, -1.f, 1e30f, -1e30f, NAN, INFINITY, -INFINITY, 1e-30f}; return bad && next(s) % 40 == 0 ? BAD[next(s) % 8] : x; }

static const char *nearest(void *of, const char *name, const char *const *names, size_t n) { (void)of; (void)name; return n ? names[0] : NULL; }
static bool looks(void *of, Mem *m, const char *s, D3 *from, D3 *way, const char **why) {
    uint32_t *r = of;
    if (next(r) % 9 == 0) { *why = rig_words(m, "no such place as %s", rig_quoted(m, s)); return false; }
    *from = d3(0., 0., (double)real(r) * 2.);
    for (int k = 0; k < 3; k++) way->c[k] = (double)both(r) * (k == 2 ? .3 : 1.);
    return true;
}

/// A tube round each bone, its points hung on it and the one before.
static Figure body(Mem *m, uint32_t *s, bool bad) {
    Build b = {1. + (double)real(s), 1., 1., 1., 1., 1., 1., false, 0};
    b.legs = .8 + (double)real(s) * .4;
    b.fingers = next(s) % 2;
    b.tail = next(s) % 4;
    SkelBones bones;
    Figure f = {.name = "body", .lift = .13f};
    const char *why;
    if (!skel_template(m, skel_KINDS[next(s) % 4], &b, (NearAsk){NULL, nearest}, &bones, &why)) give_up(why);
    if (bad && next(s) % 8 == 0) bones.p[next(s) % bones.n].on = "nothing";
    if (!skel_hang(m, bones, (NearAsk){NULL, nearest}, &f.joints, &why)) { put(why, strlen(why)); bones.n = 1; bones.p[0] = (SkelBone){"root", NULL, v3(0.f, 0.f, 0.f)}; skel_hang(m, bones, (NearAsk){0}, &f.joints, &why); }
    Pose g = rig_stands(m, &f);
    V3s at = {0};
    Tris tris = {0};
    Data part = {.kind = OF_U32}, plate = {.kind = OF_U32}, worn = {.kind = OF_U32}, normal = {.kind = OF_V3};
    for (size_t j = 1; j < f.joints.n; j++) {
        size_t up = f.joints.p[j].parent;
        if (up == NO_BONE) continue;
        V3 a = g.p[up].t, e = g.p[j].t;
        uint32_t from = (uint32_t)at.n;
        for (int r = 0; r < 4; r++) for (int k = 0; k < 6; k++) {
            float t = (float)r / 3.f, w = (float)k * 1.0472f;
            V3 p = add(lerp(a, e, t), v3(cosf(w) * .04f, sinf(w) * .04f, sinf(w) * .01f));
            for (int q = 0; q < 3; q++) p.c[q] = num_of(s, bad, p.c[q]);
            PUSH(m, at, p);
            Share h[3] = {{(uint16_t)up, 1.f - t * .5f}, {(uint16_t)j, t * .5f}, {0}};
            h[2].bone = (uint16_t)(next(s) % f.joints.n);
            h[2].by = real(s) * .1f;
            for (int q = 0; q < 3; q++) h[q].by = num_of(s, bad, h[q].by);
            PUSH(m, f.skin, rig_hang((Shares){h, 3, 3}));
            if (r) for (int q = 0; q < 2; q++) {
                uint32_t i = from + (uint32_t)(r * 6 + k), o = from + (uint32_t)(r * 6 + (k + 1) % 6);
                PUSH(m, tris, q ? (Tri){{i - 6, o, i}} : (Tri){{i - 6, o - 6, o}});
                PUSH(m, part.u32, j % 7 == 0 ? (uint32_t)(j / 7 % 3) : 0);
                PUSH(m, plate.u32, j % 7 == 0);
                PUSH(m, worn.u32, j % 5 == 0);
            }
        }
    }
    f.mesh = mesh_of_tris(m, at, tris);
    if (at.n) {
        mesh_set(m, &f.mesh, "part", BY_FACE, &part);
        mesh_set(m, &f.mesh, "plate", BY_FACE, &plate);
        mesh_set(m, &f.mesh, "worn", BY_FACE, &worn);
        V3s n = rig_smooth_normals(m, &f.mesh);
        for (size_t c = 0; c < f.mesh.corners.n; c++) PUSH(m, normal.v3, n.p[f.mesh.corners.p[c]]);
        mesh_set(m, &f.mesh, "normal", BY_CORNER, &normal);
        Morph o = {.name = "swell"};
        for (size_t i = 0; i < at.n; i += 3) PUSH(m, o.moves, (Move){(uint32_t)i, v3(.01f, num_of(s, bad, .02f), 0.f)});
        PUSH(m, f.morphs, o);
    }
    PUSH(m, f.parts, "");
    PUSH(m, f.parts, "buckle");
    if (!bad || next(s) % 2) PUSH(m, f.parts, "strap");
    PUSH(m, f.mats, "skin");
    for (int c = 0; c < 2; c++) {
        Clip k = {.name = c ? "walk" : "stand", .fps = num_of(s, bad, 30.f), .looped = c, .things = c};
        size_t n = bad && next(s) % 4 == 0 ? 1 : 12;
        for (size_t i = 0; i < n; i++) {
            Pose p = rig_rest(m, &f);
            for (size_t j = 0; j < p.n; j++) p.p[j].r = quat_norm(quat_mul(quat_axis(v3(1.f, 0.f, 0.f), num_of(s, bad, sinf((float)(i + j)) * .2f)), p.p[j].r));
            PUSH(m, k.frames, p);
            Floats w = {0};
            PUSH(m, w, real(s));
            PUSH(m, k.morphs, w);
        }
        if (c) k.roam.goes = v3(0.f, -1.f, .2f);
        PUSH(m, k.tossed, (V2){{.1f, .2f}});
        PUSH(m, k.events, (Event){"push", .1f, -1.f, NULL});
        PUSH(m, f.clips, k);
    }
    return f;
}

static void ask(uint32_t *s, bool bad, unsigned threads) {
    Mem m;
    mem_open(&m);
    Figure f = body(&m, s, bad), other = body(&m, s, false);
    const char *why = "";
    Pose rest = rig_stands(&m, &f);
    float one[2] = {.7f, .2f};
    for (size_t c = 0; c < f.clips.n; c++) {
        Clip *k = &f.clips.p[c], o;
        Pose p = {0};
        float near = clip_near(&m, k, .2f, both(s) * 2.f, &p);
        num(near);
        pose(p);
        if (clip_travelled(&m, k, &o)) clip(&o);
        points(rig_posed(&m, &f, k->frames.p[0], (Floats){one, 2, 2}, threads));
        Mesh w = rig_posed_mesh(&m, &f, k->frames.p[k->frames.n - 1], (Floats){one, 1, 1}, threads);
        const Layer *l = mesh_layer(&w, "normal");
        if (l) points(l->data.v3);
        place3(motion_going(&m, &f, k, NULL));
        V3 way;
        Stands st = motion_stands(&m, &f, k, c, NULL, &way);
        put(&st.n, sizeof st.n);
        if (moved_onto(&m, &f, k, &other, 24.f, (Pair2s){0}, &o, &why)) clip(&o); else put(why, strlen(why));
        moved_standing(&m, &f, k, &other, 24.f, 9, (Pair2s){0}, &way);
        Footings foot = moved_footing(&m, &f, k, &other, (Pair2s){0});
        for (size_t i = 0; i < foot.n; i++) points(foot.p[i].to);
        size_t n = clip_tossed(k, 4) + 2u * clip_leans(k, 3) + 4u * clip_round(k) + (size_t)clip_borne(k, 1);
        put(&n, sizeof n);
    }
    RestParts rp = rest_parts(&m, &f);
    for (size_t i = 0; i < rp.n; i++) for (size_t k = 0; k < rp.p[i].skin.n; k++) place3(rp.p[i].skin.p[k].at);
    Poses bends = rig_poses(&m, &f, true);
    for (size_t i = 0; i < bends.n; i++) pose(bends.p[i]);
    Mesh w = mesh_copy(&m, &f.mesh);
    rig_seen(&m, &f, &w, threads);
    rig_close(&m, &f, &w, NULL);
    const Layer *l = mesh_layer(&w, "seen");
    if (l) for (size_t i = 0; i < l->data.f32.n; i++) num(l->data.f32.p[i]);
    RigFindings loose = pieces_floating(&m, &f, threads);
    RigFinding much;
    for (size_t i = 0; i < loose.n; i++) put(loose.p[i].of.p[0], strlen(loose.p[i].of.p[0]));
    if (pieces_budget(&m, &f, "prop", 10, &much)) put(much.message, strlen(much.message));
    Ats feet = motion_feet(&m, &f);
    for (size_t i = 0; i < feet.n; i++) { FootSkin k = motion_skin(&m, &f, feet.p[i], rest, 20); points(motion_skin_at(&m, &k, &f, rest)); }
    if (f.mesh.at.n) {
        Bvh on = bvh_new(&m, mesh_tri3s(&m, f.mesh.at, f.mesh.corners), threads);
        PlaceAsk bones = {s, looks};
        for (int i = 0; i < 12; i++) {
            OnSkin at;
            float half[2];
            if (!mount_point(&m, &bones, &on, i % 2 ? "spine_01:.5@20" : "head:1.4@0", NULL, &at, &why)) { put(why, strlen(why)); continue; }
            Mesh bit = mesh_copy(&m, &other.mesh);
            mount_half(&bit, i % 2, half);
            Ground g = mount_ground(&m, &on, at, half, i % 2, .001f), h = mount_plumb(at, .01f);
            mount_lay(&m, &g, &bit);
            points(bit.at);
            size_t tri;
            float deep;
            mount_at_belt(&m, &h, (Tri3s){on.tris.p, 60, 0}, .001f);
            mount_clear(&m, &h, &on, (V3s){other.mesh.at.p, 200, 0}, (Tri3s){on.tris.p, 60, 0}, &tri, &deep);
            place3(mount_seat(&h));
        }
    }
    Twist twist = {.count = 1 + next(s) % 3};
    twist.bend = next(s) % 2;
    twist.fingers = next(s) % 2;
    if (rig_add_helpers(&m, &f, twist, .13f, threads, &why)) {
        for (size_t i = 0; i < f.skin.n; i++) for (int k = 0; k < HANGS; k++) num(f.skin.p[i].c[k].by);
        for (size_t i = 0; i < f.clips.n; i++) clip(&f.clips.p[i]);
    } else put(why, strlen(why));
    mem_close(&m);
}

/// Two boxes, one in the other, kilometres out, where a hair more is no more: the ray that tells it met the same face for ever.
static void far_out(void) {
    static const uint8_t SIDE[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    uint32_t s = 7;
    for (int i = 0; i < 2000; i++) {
        Mem m;
        mem_open(&m);
        Mesh o = {0};
        Ids part = {0};
        PUSH(&m, o.from, 0);
        for (uint32_t b = 0; b < 2; b++) {
            float half = b ? 1.f : 3.f;
            for (int c = 0; c < 8; c++) {
                float x = both(&s) * .3f, y = both(&s) * .3f, z = both(&s) * .3f;                   // by turns: among a call's arguments two compilers take them in another order
                PUSH(&m, o.at, v3((c & 1 ? half : -half) + x + 3000.f, (c & 2 ? half : -half) + y - 5000.f, (c & 4 ? half : -half) + z + 9000.f));
            }
            for (int f = 0; f < 12; f++) { for (int k = 0; k < 3; k++) PUSH(&m, o.corners, b * 8 + SIDE[f][k]); PUSH(&m, o.from, (uint32_t)o.corners.n); PUSH(&m, part, b); }
        }
        Pieces p = pieces_new(&m, &o, part, 2);
        // The small one lies in the large one, however far out both are.
        float gap = pieces_gap(&m, &p, 0, 1, 0.f, 1);
        if (gap != 0.f) { printf("a box in a box, number %d, is %g m off it\n", i, (double)gap); exit(1); }
        num(gap);
        mem_close(&m);
    }
}
/// A body of a hundred and twenty short legs, a half bone in each: a point may hang on more than a person has joints.
static void many_legs(void) {
    enum { LEGS = 120 };
    Mem m;
    mem_open(&m);
    Figure f = {.name = "SK_Legs"};
    Twist twist = {.count = 1, .bend = true};
    Tris tris = {0};
    PUSH(&m, f.joints, ((Joint){"root", NO_BONE, {v3(0.f, 0.f, 1.f), STILL, v3(1.f, 1.f, 1.f)}}));
    for (uint32_t i = 0; i < LEGS; i++) {
        const float x = (float)i * .05f;
        PUSH(&m, f.joints, ((Joint){rig_words(&m, "leg_%u_01", i + 1), 0, {v3(x, 0.f, -.2f), STILL, v3(1.f, 1.f, 1.f)}}));
        PUSH(&m, twist.at, i + 1);
        for (int k = 0; k < 3; k++) { PUSH(&m, f.mesh.at, v3(x + (k == 1 ? .02f : 0.f), k == 2 ? .02f : 0.f, .8f)); PUSH(&m, f.skin, ((Hang){{{0, .5f}, {(uint16_t)(i + 1), .5f}}})); }
        PUSH(&m, tris, ((Tri){{i * 3, i * 3 + 1, i * 3 + 2}}));
    }
    f.mesh = mesh_of_tris(&m, f.mesh.at, tris);
    const char *why = "";
    if (!rig_add_helpers(&m, &f, twist, .13f, 2, &why)) { printf("many legs: %s\n", why); exit(1); }
    if (f.joints.n != 1 + 2 * LEGS) { printf("%zu bones of %d legs\n", f.joints.n, LEGS); exit(1); }
    // Each point goes with its own leg's half, the last leg's as the first's.
    for (size_t i = 0; i < f.skin.n; i++) {
        float half = 0.f;
        for (int k = 0; k < HANGS; k++) if (f.skin.p[i].c[k].bone == LEGS + 1 + i / 3) half += f.skin.p[i].c[k].by;
        if (!(half > .9f)) { printf("point %zu hangs %g on its half\n", i, (double)half); exit(1); }
    }
    mem_close(&m);
}
/// A pike of steel and wood beside a body floats as one thing, and only that far from the body.
static void pike(void) {
    static const uint8_t SIDE[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    static const float AT_[3][2][3] = {{{-.2f, -.2f, 0.f}, {.2f, .2f, 2.f}}, {{.5f, -.02f, 0.f}, {.54f, .02f, 1.8f}}, {{.48f, -.04f, 1.8f}, {.56f, .04f, 2.f}}};
    Mem m;
    mem_open(&m);
    Figure f = {.name = "SK_Pike"};
    Data part = {.kind = OF_U32};
    static const char *const PARTS[3] = {"", "Wood", "Steel"};
    PUSH(&m, f.mesh.from, 0);
    for (uint32_t b = 0; b < 3; b++) {
        PUSH(&m, f.parts, PARTS[b]);
        for (int c = 0; c < 8; c++) PUSH(&m, f.mesh.at, v3(AT_[b][c & 1][0], AT_[b][c >> 1 & 1][1], AT_[b][c >> 2][2]));
        for (int t = 0; t < 12; t++) { for (int k = 0; k < 3; k++) PUSH(&m, f.mesh.corners, b * 8 + SIDE[t][k]); PUSH(&m, f.mesh.from, (uint32_t)f.mesh.corners.n); PUSH(&m, part.u32, b); }
    }
    if (!mesh_set(&m, &f.mesh, "part", BY_FACE, &part)) exit(1);
    const RigFindings o = pieces_floating(&m, &f, 1);
    if (o.n != 1 || !strstr(o.p[0].message, "Wood (with Steel) floats 28 cm")) { printf("a pike beside a body: %zu findings, %s\n", o.n, o.n ? o.p[0].message : ""); exit(1); }
    mem_close(&m);
}
/// Feet that point the same way say where a body looks. Four of which two point ahead and two behind, or six and more, say nothing.
static void looking(void) {
    static const struct { int feet; float toes[8]; bool says; } ALL[] = {{2, {-1, -1}, true}, {4, {-1, -1, -1, -1}, true}, {4, {-.5f, -.5f, 1, 1}, false}, {6, {-1, -1, .9f, .9f, 1, 1}, false}, {8, {1, 1, 1, 1, 1, 1, 1, 1}, false}};
    for (size_t k = 0; k < sizeof ALL / sizeof *ALL; k++) {
        Mem m; mem_open(&m);
        Figure f = {.name = "SK_Feet"}; const Quat still = {{0.f, 0.f, 0.f, 1.f}}; const V3 whole = v3(1.f, 1.f, 1.f);
        PUSH(&m, f.joints, ((Joint){"root", NO_BONE, {v3(0.f, 0.f, 0.f), still, whole}}));
        for (int i = 0; i < ALL[k].feet; i++) {
            PUSH(&m, f.joints, ((Joint){rig_words(&m, "foot_%d_%c", i / 2 + 1, i % 2 ? 'r' : 'l'), 0, {v3(i % 2 ? -.3f : .3f, (float)i * .1f, .1f), still, whole}}));
            PUSH(&m, f.joints, ((Joint){rig_words(&m, "ball_%d_%c", i / 2 + 1, i % 2 ? 'r' : 'l'), f.joints.n - 1, {v3(i % 2 ? -.02f : .02f, ALL[k].toes[i] * .1f, -.1f), still, whole}}));
        }
        V2 way = {{0.f, 0.f}}; bool says = moved_ahead(&m, &f, &way);
        if (says != ALL[k].says || (says && !(way.c[1] < -.9f))) { printf("%d feet: %s, %.2f %.2f\n", ALL[k].feet, says ? "it looks" : "nothing", (double)way.c[0], (double)way.c[1]); exit(1); }
        mem_close(&m);
    }
}
/// Where what is worn close is pulled, and which way: a body of bones alone, its arms held out and down.
static void taut(void) {
    static const struct { const char *name; size_t on; float at[3]; } BONES[] = {{"root", NO_BONE, {0, 0, 0}}, {"pelvis", 0, {0, 0, 1}}, {"neck_01", 1, {0, 0, 1.5f}}, {"head", 2, {0, 0, 1.6f}},
        {"upperarm_l", 2, {.17f, 0, 1.42f}}, {"lowerarm_l", 4, {.37f, 0, 1.22f}}, {"hand_l", 5, {.55f, 0, 1.04f}}, {"thigh_l", 1, {.1f, 0, .93f}}, {"calf_l", 7, {.1f, 0, .5f}}, {"foot_l", 8, {.1f, 0, .09f}},
        {"upperarm_r", 2, {-.17f, 0, 1.42f}}, {"lowerarm_r", 10, {-.37f, 0, 1.22f}}, {"hand_r", 11, {-.55f, 0, 1.04f}}, {"thigh_r", 1, {-.1f, 0, .93f}}, {"calf_r", 13, {-.1f, 0, .5f}}, {"foot_r", 14, {-.1f, 0, .09f}}};
    enum { N = sizeof BONES / sizeof *BONES };
    Mem m; mem_open(&m);
    Figure f = {0};
    for (size_t i = 0; i < N; i++) {
        V3 at = v3(BONES[i].at[0], BONES[i].at[1], BONES[i].at[2]);
        if (BONES[i].on != NO_BONE) { const float *p = SPOT(BONES, BONES[i].on).at; at = sub(at, v3(p[0], p[1], p[2])); }
        PUSH(&m, f.joints, ((Joint){BONES[i].name, BONES[i].on, {at, STILL, {{1.f, 1.f, 1.f}}}}));
    }
    // Inside an elbow, there 2 cm on along the arm, and its point; behind a knee, and before it; the head; half down a shin; before the groin, low and high.
    static const float ASK[][3] = {{.37f, -.045f, 1.22f}, {.3841421f, -.045f, 1.2058579f}, {.37f, .06f, 1.22f}, {-.1f, .055f, .5f}, {-.1f, -.07f, .5f}, {0, 0, 1.7f}, {-.1f, 0, .25f}, {.1f, -.05f, .86f}, {.1f, -.05f, .92f}};
    V3s at = {0}; Tris one = {0};
    for (size_t i = 0; i < sizeof ASK / sizeof *ASK; i++) PUSH(&m, at, v3(ASK[i][0], ASK[i][1], ASK[i][2]));
    PUSH(&m, one, ((Tri){{0, 1, 2}}));
    Mesh mesh = mesh_of_tris(&m, at, one);
    taut_marks(&m, &f, &mesh);
    const Floats much = mesh_layer(&mesh, "mark:taut")->data.f32, pull = mesh_layer(&mesh, "mark:pull")->data.f32;
#define NOT(is, what) do { if (is) { printf("taut: %s\n", what); for (size_t i_ = 0; i_ < much.n; i_++) printf("  %zu: %.3f, %.3f\n", i_, (double)much.p[i_], (double)pull.p[i_]); exit(1); } } while (0)
    NOT(AT(much, 0) < 0.8f || AT(much, 3) < 0.8f, "not inside an elbow, or behind a knee");
    NOT(AT(much, 2) > 0.1f || AT(much, 4) > 0.1f || AT(much, 5) > 0.f || AT(much, 6) > 0.f, "at the point of an elbow, before a knee, or where nothing bends");
    NOT(fabsf(AT(pull, 1) - AT(pull, 0) - 0.02f / 0.44f) > 1e-3f, "the lines inside an elbow do not lie across the arm");
    NOT(AT(much, 7) < 0.1f || AT(pull, 8) <= AT(pull, 7), "no fan of lines from the groin");
#undef NOT
    // One without such bones is pulled nowhere.
    Figure worm = {0};
    PUSH(&m, worm.joints, f.joints.p[0]);
    Mesh bare = mesh_of_tris(&m, at, one);
    taut_marks(&m, &worm, &bare);
    for (size_t i = 0; i < at.n; i++) if (AT(mesh_layer(&bare, "mark:taut")->data.f32, i) != 0.f) { puts("taut: a worm has no knees"); exit(1); }
    // Skin that comes through what lies on it goes back under it; what lies on it stays, and what is far from it.
    V3s two = {0}; Tris both = {0}; Ids mat = {0}; Flags sheet = {0}; V3s was; Data d = {.kind = OF_U32};
    for (int i = 0; i < 6; i++) PUSH(&m, two, v3((float)(i % 3 == 1), (float)(i % 3 == 2), i < 3 ? 0.f : 0.0005f));
    PUSH(&m, two, v3(5.f, 0.f, 0.f)); PUSH(&m, two, v3(6.f, 0.f, 0.f)); PUSH(&m, two, v3(5.f, 1.f, 0.f));
    for (uint32_t i = 0; i < 9; i += 3) { PUSH(&m, both, ((Tri){{i, i + 1, i + 2}})); PUSH(&m, mat, i == 0); }
    PUSH(&m, sheet, 0); PUSH(&m, sheet, 1);
    Mesh skin = mesh_of_tris(&m, two, both);
    d.u32 = mat;
    if (!mesh_set(&m, &skin, "mat", BY_FACE, &d)) exit(1);
    const Bvh over = taut_sheet(&m, &skin, &sheet, 2);
    if (!taut_sunk(&m, &skin, &over, &sheet, &was) || was.n != 9) { puts("taut: nothing sunk"); exit(1); }
    for (size_t i = 0; i < 9; i++) if ((i >= 3 && i < 6) != (AT(skin.at, i).c[2] < -0.003f)) { printf("taut: point %zu lies at %.4f\n", i, (double)skin.at.p[i].c[2]); exit(1); }
    mem_close(&m);
}
/// A place on a back that lies level, as a recipe's own are read: 0 looks ahead, along it, and 180 behind.
static bool on_level(void *of, Mem *m, const char *s, D3 *from, D3 *way, const char **why) {
    (void)of; (void)m; (void)why;
    const char *part = strchr(s, ':'), *turn = strchr(s, '@');
    const double at = part ? atof(part + 1) : 0.5, a = (turn ? atof(turn + 1) : 0.) * 0.017453292519943295;
    *from = d3(0., 0.5 - at, 1.);
    *way = d3(sin(a), -cos(a), 0.);
    return true;
}
/// Round a back that lies level one looks from under it, 0, by its side, 90, to its top, 180, where the way itself meets nothing.
static void level_back(void) {
    static const uint8_t SIDE[8][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};      // a box with no ends
    static const struct { const char *at; float is[3]; } ALL[] = {{"back:.5@180", {0.f, 0.f, 1.2f}}, {"back:.5@0", {0.f, 0.f, .8f}}, {"back:.5@90", {.3f, 0.f, 1.f}}, {"back:.2@180", {0.f, .3f, 1.2f}}};
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Ids of = {0};
    for (int c = 0; c < 8; c++) PUSH(&m, at, v3(c & 1 ? .3f : -.3f, c & 2 ? 9.f : -9.f, c & 4 ? 1.2f : .8f));
    for (int t = 0; t < 8; t++) for (int k = 0; k < 3; k++) PUSH(&m, of, SIDE[t][k]);
    const Bvh on = bvh_new(&m, mesh_tri3s(&m, at, of), 1);
    const PlaceAsk bones = {NULL, on_level};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        OnSkin o = {0}; const char *why = "";
        const bool is = mount_point(&m, &bones, &on, ALL[i].at, NULL, &o, &why);
        if (!is || len(sub(o.at, v3(ALL[i].is[0], ALL[i].is[1], ALL[i].is[2]))) > .01f) { printf("%s of a level back: %s (%.2f %.2f %.2f)\n", ALL[i].at, why, (double)o.at.c[0], (double)o.at.c[1], (double)o.at.c[2]); exit(1); }
    }
    mem_close(&m);
}
/// A flag over a body makes it no taller, and what it hangs on is no bone of the body's; what swings and what has no head are measured whole.
static void flagged(void) {
    static const struct { const char *name; size_t row; } NAMES[] = {{"flag_03", 4}, {"arm_2_1", 5}, {"spine_04", 0}, {"tail_11", 0}, {"neck_01", 0}, {"head", 0}, {"_1", 0}, {"7", 0}, {"", 0}, {"hand_l", 0}};
    for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++) if (rig_row_named(NAMES[i].name) != NAMES[i].row) { printf("%s is of a row of %zu letters\n", NAMES[i].name, rig_row_named(NAMES[i].name)); exit(1); }
    float big[4];
    for (int k = 0; k < 4; k++) {               // bare; with a flag; with a flag that swings; a flag on what has no head
        Mem m;
        mem_open(&m);
        Figure f = {.name = "SK_Flag"};
        const Quat still = {{0.f, 0.f, 0.f, 1.f}}; const V3 whole = v3(1.f, 1.f, 1.f);
        static const char *const NAME[5] = {"root", "pelvis", "thigh_l", "foot_l", "head"};
        static const float HIGH[5] = {0.f, 1.f, .95f, .1f, 1.6f};
        for (size_t j = 0; j < 5; j++) PUSH(&m, f.joints, ((Joint){k == 3 && j == 4 ? "top" : NAME[j], j ? 0 : NO_BONE, {v3(0.f, 0.f, HIGH[j]), still, whole}}));
        ChainOf row = {0};
        for (int j = 1; k && j < 6; j++) { const char *name = rig_words(&m, "flag_%02d", j); PUSH(&m, f.joints, ((Joint){name, 0, {v3(.1f * (float)j, 0.f, 3.f), still, whole}})); PUSH(&m, row.bones, name); }
        if (k == 2) PUSH(&m, f.chains, row);
        Pose rest = {0};
        rig_globals(&m, &f.joints, rig_rest(&m, &f), &rest);
        big[k] = motion_scale(&f, rest);
        mem_close(&m);
    }
    if (big[1] != big[0] || !(big[2] > big[0] * 1.5f) || !(big[3] > big[0] * 1.5f)) { printf("a body is %.2f, with a flag %.2f, one that swings %.2f, without a head %.2f\n", (double)big[0], (double)big[1], (double)big[2], (double)big[3]); exit(1); }
}
int main(int n, char **a) {
    taut();
    alarm(60);
    far_out();
    level_back();
    flagged();
    pike();
    many_legs();
    looking();
    alarm(0);
    uint32_t s = 11;
    if (n < 3) return 1;
    bool bad = !strcmp(a[1], "bad");
    int times = bad ? atoi(a[2]) : 8;
    for (int i = 0; i < times; i++) ask(&s, bad, bad ? 2 : (unsigned)atoi(a[2]));
    printf("%d bodies: %016llx\n", times, (unsigned long long)sum);
    return 0;
}
