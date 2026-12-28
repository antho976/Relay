// What clothes need for a body's clips, by itself for the checkers, on bodies of over/dressed.h:
//   test bodies <n>   n bodies with garments that lie and swing, sound and spoilt        test shared   the same from many threads at once
//   test over         the other side of cloth whose faces turn over as it is settled
// run: bodies 8
// run: over
// threads: shared
#include "flex/flex.h"
#include "over/dressed.h"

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
int main(int argc, char **argv) {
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
