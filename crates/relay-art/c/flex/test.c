// What clothes need for a body's clips, by itself for the checkers, on bodies of over/dressed.h:
//   test bodies <n>   n bodies with garments that lie and swing, sound and spoilt        test shared   the same from many threads at once
//   test over         the other side of cloth whose faces turn over as it is settled
//   test carried      a box hung over trousers changes nothing of how they lie, and a belt pushes them hardly further out
//   test held         a waistband stays by the body with a thigh raised under it
//   test arm          flesh of a raised arm comes through its sleeve: the cloth is settled as it lies then
// run: bodies 8
// run: over
// run: carried
// run: held
// run: arm
// threads: shared
#include "flex/in.h"
#define rank64 move_rank64                                   // cloth/in.h has one too
#include "over/dressed.h"
#undef rank64

static uint64_t body(uint32_t seed, size_t *found, unsigned threads) {
    Mem m;
    mem_open(&m);
    Trial own = {.s = mixed(seed, 11), .bad = seed % 3 == 2, .m = &m, .sum = 14695981039346656037u}, *t = &own;
    Figure f = trial_dressed(t);
    const Layer *worn = mesh_layer(&f.mesh, "worn");
    // The coat swings, or nothing does.
    const bool moves = worn && any(t, 3) > 0;
    if (moves) {
        Data d = {.kind = OF_U32, .u32 = {0}};
        for (size_t i = 0; i < worn->data.u32.n; i++) PUSH(&m, d.u32, worn->data.u32.p[i] == 2 && any(t, 2) ? 1 : 0);
        if (!mesh_set(&m, &f.mesh, "swing", BY_FACE, &d)) give_up("no such layer");
    }
    for (size_t i = 0, n = 1 + any(t, 2); i < n; i++) {
        Clip c = trial_moved(t, &f, 1 + any(t, 5));
        const size_t leg = rig_joint(&f, any(t, 2) ? "thigh_l" : "calf_r");
        if (leg != NO_BONE) for (size_t k = 0; k < c.frames.n; k++) c.frames.p[k].p[leg].r = quat_mul(quat_axis(v3(1.f, 0.f, 0.f), (float)k * -.4f), c.frames.p[k].p[leg].r);
        PUSH(&m, f.clips, c);
    }
    // A sheet as it was simulated: a few of the body's points and where they went.
    FollowSims sims = {0};
    if (moves && f.mesh.at.n > 40) {
        FollowSim s = {.is = true, .thick = .003f, .whole = f.mesh};
        for (uint32_t v = 0; v < 12; v++) PUSH(&m, s.rest, f.mesh.at.p[v * 3]);
        for (uint32_t v = 0; v + 2 < 12; v++) PUSH(&m, s.tris, (Tri){{v, v + 1, v + 2}});
        for (size_t v = 0; v < f.mesh.at.n; v++) { GoesBys by = {0}; PUSH(&m, by, (GoesBy){(uint32_t)(v % 12), .7f}); PUSH(&m, by, (GoesBy){(uint32_t)(v / 5 % 12), .3f}); PUSH(&m, s.with, by); PUSH(&m, s.new_, (float)(v % 4) / 3.f); }
        for (size_t c = 0; c < f.clips.n; c++) {
            FrameAts frames = {0};
            for (size_t i = 0; i < f.clips.p[c].frames.n; i++) { V3s x = {0}; for (size_t v = 0; v < s.rest.n; v++) PUSH(&m, x, add(s.rest.p[v], v3((float)i * .01f, (float)both(t) * .01f, 0.f))); PUSH(&m, frames, x); }
            PUSH(&m, s.at, frames);
        }
        PUSH(&m, sims, s);
    }
    Ids gone = flex_never(&m, &f, f.clips, threads);
    for (size_t i = 0; i < gone.n; i++) { if (gone.p[i] >= faces_of(&f.mesh) || (i && gone.p[i] <= gone.p[i - 1])) give_up("no such face"); put(t, &gone.p[i], 4); }
    Morphs shapes;
    MendAmounts much;
    flex_shapes(&m, &f, sims, threads, &shapes, &much);
    for (size_t i = 0; i < shapes.n; i++) { words(t, shapes.p[i].name); for (size_t k = 0; k < shapes.p[i].moves.n; k++) for (int q = 0; q < 3; q++) num(t, shapes.p[i].moves.p[k].by.c[q]); }
    for (size_t c = 0; c < much.n; c++) for (size_t i = 0; i < much.p[c].n; i++) { if (much.p[c].p[i].n != shapes.n) give_up("a frame without an amount for each shape"); for (size_t k = 0; k < shapes.n; k++) num(t, much.p[c].p[i].p[k]); }
    *found += gone.n + shapes.n;
    const uint64_t sum = own.sum;
    mem_close(&m);
    return sum;
}
typedef struct { uint64_t sum[6]; size_t found[6]; } Shared;
static void some(void *of, size_t from, size_t to) { Shared *s = of; for (size_t i = from; i < to; i++) s->sum[i] = body((uint32_t)i, &s->found[i], 1); }
/// A point 15 mm behind a face that goes 2 mm out, leans, or is turned over: it is never put through to the far side.
static int over(void) {
    const V3 up = v3(0.f, 0.f, 1.f), p = v3(0.f, 0.f, -.015f), was = v3(0.f, 0.f, 0.f), to = v3(0.f, 0.f, .002f);
    for (int i = 0; i < 3; i++) {
        const V3 out = quat_turn(quat_axis(v3(1.f, 0.f, 0.f), i == 0 ? 0.f : i == 1 ? .5f : 3.f), up);
        bool turned;
        const V3 is = flex_other_side(p, was, up, to, out, -.015f, &turned), want = i == 2 ? v3(0.f, 0.f, -.013f) : add(to, mul(out, -.015f));
        if (turned != (i == 2) || len(sub(is, want)) > 1e-6f) { printf("case %d: put at %g %g %g\n", i, (double)is.c[0], (double)is.c[1], (double)is.c[2]); return 1; }
    }
    printf("on its own side\n");
    return 0;
}
/// A trunk with the tops of its thighs and a tube of cloth on it from under the hips to the waist, by itself or with something hung over it.
enum { ROUND = 48, UP = 24, HIGHER = 16, HUNG_NONE = 0, HUNG_BOX, HUNG_BELT };
static V3 on_trunk(float a, float z, float out, float k) { return v3(cosf(a) * (.16f + out) * k, sinf(a) * (.12f + out) * k, z); }
static Figure trunk(Trial *t, int hung) {
    Mem *m = t->m;
    Figure f = trial_body(t, 0);
    const Pose g = rig_stands(m, &f);
    const size_t l = rig_joint(&f, "thigh_l"), r = rig_joint(&f, "thigh_r");
    if (l == NO_BONE || r == NO_BONE) give_up("no thighs");
    const uint16_t hips = (uint16_t)f.joints.p[l].parent;
    const float k_ = dress_size(m, &f), low = g.p[l].t.c[2] - .12f * k_, left = signf(g.p[l].t.c[0]);
    V3s at = {0};
    Tris tris = {0};
    Ids worn = {0}, part = {0};
    f.skin = (Hangs){0};
    f.morphs = (Morphs){0};
    for (uint32_t layer = 0; layer < 2; layer++) {
        const uint32_t from = (uint32_t)at.n;
        for (uint32_t z = 0; z <= (layer ? UP : UP + HIGHER); z++) for (uint32_t k = 0; k < ROUND; k++) {
            const float a = (float)k * 6.2831853f / (float)ROUND, h = (float)z / (float)UP;
            PUSH(m, at, on_trunk(a, low + .25f * k_ * h, layer ? .004f : 0.f, k_));
            // The flesh goes with the thigh, the cloth less: what is raised comes out through it.
            const float with = (.3f * ease01((1.5f - h) / .4f) + .7f * ease01((.9f - h) / .6f)) * fabsf(cosf(a)) * (layer ? .3f : 1.f);
            Share s[2] = {{(uint16_t)(cosf(a) * left > 0.f ? l : r), with}, {hips, 1.f - with}};
            PUSH(m, f.skin, rig_hang((Shares){s, 2, 2}));
            if (z) for (int q = 0; q < 2; q++) { const uint32_t i = from + z * ROUND + k, n = from + z * ROUND + (k + 1) % ROUND; PUSH(m, tris, q ? (Tri){{i - ROUND, n, i}} : (Tri){{i - ROUND, n - ROUND, n}}); PUSH(m, worn, layer * 2); PUSH(m, part, layer); }
        }
    }
    if (hung == HUNG_BOX) {
        const Mesh box = trial_box(m, on_trunk(-.9f, low + .13f * k_, .018f, k_), v3(.03f * k_, .01f * k_, .04f * k_));
        const Tris own = dress_tris(m, &box);
        for (size_t i = 0; i < own.n; i++) { PUSH(m, tris, ((Tri){{own.p[i].v[0] + (uint32_t)at.n, own.p[i].v[1] + (uint32_t)at.n, own.p[i].v[2] + (uint32_t)at.n}})); PUSH(m, worn, 0); PUSH(m, part, 2); }
        for (size_t v = 0; v < box.at.n; v++) { PUSH(m, at, box.at.p[v]); PUSH(m, f.skin, rig_whole(hips)); }
    }
    if (hung == HUNG_BELT) {
        const uint32_t from = (uint32_t)at.n;
        for (uint32_t z = 0; z < 2; z++) for (uint32_t k = 0; k < ROUND; k++) {
            PUSH(m, at, on_trunk((float)k * 6.2831853f / (float)ROUND, low + (.15f + .03f * (float)z) * k_, .008f, k_));
            PUSH(m, f.skin, rig_whole(hips));
            if (z) for (int q = 0; q < 2; q++) { const uint32_t i = from + ROUND + k, n = from + ROUND + (k + 1) % ROUND; PUSH(m, tris, q ? (Tri){{i - ROUND, n, i}} : (Tri){{i - ROUND, n - ROUND, n}}); PUSH(m, worn, 0); PUSH(m, part, 2); }
        }
    }
    f.mesh = mesh_of_tris(m, at, tris);
    const Data w = {.kind = OF_U32, .u32 = worn}, p = {.kind = OF_U32, .u32 = part};
    if (!mesh_set(m, &f.mesh, "worn", BY_FACE, &w) || !mesh_set(m, &f.mesh, "part", BY_FACE, &p)) give_up("no such layer");
    Clip c = {.name = "Kick", .fps = 30.f, .frames = member_still(m, &f, 7)};
    for (size_t k = 0; k < c.frames.n; k++) c.frames.p[k].p[l].r = quat_mul(quat_axis(v3(1.f, 0.f, 0.f), (float)k * -.26f), c.frames.p[k].p[l].r);
    f.clips = (Clips){0};
    PUSH(m, f.clips, c);
    return f;
}
/// The most one point goes otherwise with this hung over the cloth than without it, or only further `out` than that, metres of a grown body, by
/// the shapes of the joints alone.
static float further(Mem *m, float k, const Morphs *a, const Morphs *b, V3s at, bool out) {
    float most_ = 0.f;
    for (size_t i = 0; i < b->n; i++) {
        if (strtoul(b->p[i].name + strlen(MEND_NAME), NULL, 10) > 47) continue;
        V3s d = {0};
        ZEROES(m, d, at.n);
        for (size_t k = 0; k < b->p[i].moves.n; k++) d.p[b->p[i].moves.p[k].v] = b->p[i].moves.p[k].by;
        for (size_t j = 0; j < a->n; j++) if (!strcmp(a->p[j].name, b->p[i].name)) for (size_t k = 0; k < a->p[j].moves.n; k++) { V3 *x = &d.p[a->p[j].moves.p[k].v]; *x = sub(*x, a->p[j].moves.p[k].by); }
        for (size_t v = 0; v < at.n; v++) most_ = mostf(most_, out ? dot(d.p[v], unit(v3(at.p[v].c[0], at.p[v].c[1], 0.f))) : len(d.p[v]));
    }
    return most_ / k;
}
static int carried(void) {
    Mem m;
    mem_open(&m);
    Trial own = {.s = 11, .m = &m};
    Morphs is[3];
    MendAmounts much;
    V3s at = {0};
    float k = 1.f;
    for (int hung = 0; hung < 3; hung++) { own.s = 11; const Figure f = trunk(&own, hung); k = dress_size(&m, &f); if (!hung) at = f.mesh.at; flex_shapes(&m, &f, (FollowSims){0}, 1, &is[hung], &much); }
    const float box = further(&m, k, &is[0], &is[1], at, false), belt = further(&m, k, &is[0], &is[2], at, true);
    printf("%zu shapes; with a box over it %.1f mm otherwise, with a belt %.1f further out\n", is[0].n, (double)box * 1e3, (double)belt * 1e3);
    mem_close(&m);
    return is[0].n && box < 1e-4f && belt < .02f ? 0 : 1;
}
/// How far off the body its band stands in the worst frame, the mean of all round.
static int held(void) {
    Mem m;
    mem_open(&m);
    Trial own = {.s = 11, .m = &m};
    Figure f = trunk(&own, HUNG_NONE);
    Morphs shapes;
    MendAmounts much;
    flex_shapes(&m, &f, (FollowSims){0}, 1, &shapes, &much);
    f.morphs = shapes;
    const Tris tris = dress_tris(&m, &f.mesh);
    const Ids worn = dress_layer(&f.mesh, "worn");
    const size_t band = ROUND * (UP + HIGHER + 1) + ROUND * UP;
    float worst = 0.f;
    for (size_t i = 0; i < f.clips.p[0].frames.n; i++) {
        const V3s at = rig_posed(&m, &f, f.clips.p[0].frames.p[i], much.p[0].p[i], 1);
        Tri3s body = {0};
        for (size_t t = 0; t < tris.n; t++) if (!worn.p[t]) PUSH(&m, body, tri_at(at, tris.p[t]));
        const Bvh tree = bvh_new(&m, body, 1);
        float sum = 0.f;
        for (size_t k = 0; k < ROUND; k++) { Near q; sum += bvh_nearest(&tree, at.p[band + k], 1.f, &q) ? q.d : 1.f; }
        worst = mostf(worst, sum / (float)ROUND / dress_size(&m, &f));
    }
    printf("%zu shapes; its band is %.1f mm off, 4.0 at rest\n", shapes.n, (double)worst * 1e3);
    mem_close(&m);
    return shapes.n && worst < .006f ? 0 : 1;
}
/// An arm in a sleeve that does not go as far as it does, turned by so much a frame, with a plate on it or not: how many shapes it gets.
static size_t arm_turned(float by, bool plated) {
    Mem m;
    mem_open(&m);
    Trial own = {.s = 11, .m = &m};
    Figure f = trial_body(&own, 0);
    const Pose g = rig_stands(&m, &f);
    const size_t up = rig_joint(&f, "upperarm_l"), low = rig_joint(&f, "lowerarm_l");
    if (up == NO_BONE || low == NO_BONE) give_up("no arm");
    const float k_ = dress_size(&m, &f);
    const V3 along = unit(sub(g.p[low].t, g.p[up].t)), side = unit(cross(along, v3(0.f, 1.f, 0.f))), over_ = cross(side, along);
    V3s at = {0};
    Tris tris = {0};
    Ids worn = {0}, part = {0};
    f.skin = (Hangs){0};
    f.morphs = (Morphs){0};
    for (uint32_t layer = 0; layer < 2; layer++) {
        const uint32_t from = (uint32_t)at.n;
        for (uint32_t z = 0; z <= UP; z++) for (uint32_t k = 0; k < ROUND; k++) {
            const float a = (float)k * 6.2831853f / (float)ROUND, h = (float)z / (float)UP, r = (layer ? .054f : .05f) * k_;
            PUSH(&m, at, add(add(g.p[up].t, mul(along, .18f * h * k_)), add(mul(side, cosf(a) * r), mul(over_, sinf(a) * r))));
            const float with = ease01(h * 2.f) * (layer ? .8f : 1.f);
            Share s[2] = {{(uint16_t)up, with}, {(uint16_t)f.joints.p[up].parent, 1.f - with}};
            PUSH(&m, f.skin, rig_hang((Shares){s, 2, 2}));
            if (z) for (int q = 0; q < 2; q++) { const uint32_t i = from + z * ROUND + k, n = from + z * ROUND + (k + 1) % ROUND; PUSH(&m, tris, q ? (Tri){{i - ROUND, i, n}} : (Tri){{i - ROUND, n, n - ROUND}}); PUSH(&m, worn, layer * 2); PUSH(&m, part, layer); }
        }
    }
    f.mesh = mesh_of_tris(&m, at, tris);
    const Data w = {.kind = OF_U32, .u32 = worn}, p = {.kind = OF_U32, .u32 = part};
    if (!mesh_set(&m, &f.mesh, "worn", BY_FACE, &w) || !mesh_set(&m, &f.mesh, "part", BY_FACE, &p)) give_up("no such layer");
    Ids plate = {0};
    for (size_t t = 0; t < tris.n; t++) PUSH(&m, plate, plated && t < 4);
    const Data on = {.kind = OF_U32, .u32 = plate};
    if (!mesh_set(&m, &f.mesh, "plate", BY_FACE, &on)) give_up("no such layer");
    Clip c = {.name = "Raise", .fps = 30.f, .frames = member_still(&m, &f, 7)};
    for (size_t k = 0; k < c.frames.n; k++) c.frames.p[k].p[up].r = quat_mul(quat_axis(v3(0.f, 1.f, 0.f), (float)k * -signf(along.c[0]) * by), c.frames.p[k].p[up].r);
    f.clips = (Clips){0};
    PUSH(&m, f.clips, c);
    Morphs shapes;
    MendAmounts much;
    flex_shapes(&m, &f, (FollowSims){0}, 1, &shapes, &much);
    mem_close(&m);
    return shapes.n;                                         // (only what betters what one sees is one)
}
static int arm(void) {
    const size_t up = arm_turned(.25f, false), down = arm_turned(-.12f, false), under = arm_turned(.25f, true);
    printf("%zu shapes for a raised arm, %zu for one that hangs, %zu under a plate\n", up, down, under);
    return up && !down && !under ? 0 : 1;
}
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "carried")) return carried();
    if (argc > 1 && !strcmp(argv[1], "arm")) return arm();
    if (argc > 1 && !strcmp(argv[1], "held")) return held();
    if (argc > 1 && !strcmp(argv[1], "over")) return over();
    if (argc > 1 && !strcmp(argv[1], "shared")) {
        Shared a = {0};
        share(6, 1, 3, some, &a);
        for (uint32_t i = 0; i < 6; i++) { size_t w = 0; if (body(i, &w, 3) != a.sum[i]) { printf("%u is not the same from many threads\n", i); return 1; } }
        printf("6 the same\n");
        return 0;
    }
    uint64_t sum = 0;
    size_t found = 0, n = argc > 2 ? strtoul(argv[2], NULL, 10) : 10;
    for (uint32_t i = 0; i < n; i++) sum = sum * 31 + body(i, &found, 1);
    printf("%zu bodies, %zu faces and shapes, %016lx\n", n, found, sum);
    return found ? 0 : 1;
}
