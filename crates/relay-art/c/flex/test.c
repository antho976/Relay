// What clothes need for a body's clips, by itself for the checkers, on bodies of over/dressed.h:
//   test bodies <n>   n bodies with garments that lie and swing, sound and spoilt        test shared   the same from many threads at once
//   test hoard <s> <n>   n bodies from the sth on, each thing of them changed: never an old answer
//   test over         the other side of cloth whose faces turn over as it is settled
// run: bodies 8
// run: hoard 3 1
// run: over
// threads: shared
#include "flex/flex.h"
#include "over/dressed.h"

/// A dressed body in clips, and what swings on it.
static Figure moving(Trial *t, FollowSims *out) {
    Mem *m = t->m;
    Figure f = trial_dressed(t);
    const Layer *worn = mesh_layer(&f.mesh, "worn");
    // The coat swings, or nothing does.
    const bool moves = worn && any(t, 3) > 0;
    if (moves) {
        Data d = {.kind = OF_U32, .u32 = {0}};
        for (size_t i = 0; i < worn->data.u32.n; i++) PUSH(m, d.u32, worn->data.u32.p[i] == 2 && any(t, 2) ? 1 : 0);
        if (!mesh_set(m, &f.mesh, "swing", BY_FACE, &d)) give_up("no such layer");
    }
    for (size_t i = 0, n = 1 + any(t, 2); i < n; i++) {
        Clip c = trial_moved(t, &f, 1 + any(t, 5));
        const size_t leg = rig_joint(&f, any(t, 2) ? "thigh_l" : "calf_r");
        if (leg != NO_BONE) for (size_t k = 0; k < c.frames.n; k++) c.frames.p[k].p[leg].r = quat_mul(quat_axis(v3(1.f, 0.f, 0.f), (float)k * -.4f), c.frames.p[k].p[leg].r);
        PUSH(m, f.clips, c);
    }
    // A sheet as it was simulated: a few of the body's points and where they went.
    FollowSims sims = {0};
    if (moves && f.mesh.at.n > 40) {
        FollowSim s = {.is = true, .thick = .003f, .whole = f.mesh};
        for (uint32_t v = 0; v < 12; v++) PUSH(m, s.rest, f.mesh.at.p[v * 3]);
        for (uint32_t v = 0; v + 2 < 12; v++) PUSH(m, s.tris, (Tri){{v, v + 1, v + 2}});
        for (size_t v = 0; v < f.mesh.at.n; v++) { GoesBys by = {0}; PUSH(m, by, (GoesBy){(uint32_t)(v % 12), .7f}); PUSH(m, by, (GoesBy){(uint32_t)(v / 5 % 12), .3f}); PUSH(m, s.with, by); PUSH(m, s.new_, (float)(v % 4) / 3.f); }
        for (size_t c = 0; c < f.clips.n; c++) {
            FrameAts frames = {0};
            for (size_t i = 0; i < f.clips.p[c].frames.n; i++) { V3s x = {0}; for (size_t v = 0; v < s.rest.n; v++) PUSH(m, x, add(s.rest.p[v], v3((float)i * .01f, (float)both(t) * .01f, 0.f))); PUSH(m, frames, x); }
            PUSH(m, s.at, frames);
        }
        PUSH(m, sims, s);
    }
    *out = sims;
    return f;
}
/// What its clothes need, told to `t`; with what lies in `hoard`, if there is one.
static size_t needs(Trial *t, const Figure *f, FollowSims sims, unsigned threads, Hoard *hoard) {
    Mem *m = t->m;
    Ids gone = flex_never(m, f, f->clips, threads, hoard);
    for (size_t i = 0; i < gone.n; i++) { if (gone.p[i] >= faces_of(&f->mesh) || (i && gone.p[i] <= gone.p[i - 1])) give_up("no such face"); put(t, &gone.p[i], 4); }
    Morphs shapes;
    MendAmounts much;
    flex_shapes(m, f, sims, threads, hoard, &shapes, &much);
    for (size_t i = 0; i < shapes.n; i++) { words(t, shapes.p[i].name); for (size_t k = 0; k < shapes.p[i].moves.n; k++) for (int q = 0; q < 3; q++) num(t, shapes.p[i].moves.p[k].by.c[q]); }
    for (size_t c = 0; c < much.n; c++) for (size_t i = 0; i < much.p[c].n; i++) { if (much.p[c].p[i].n != shapes.n) give_up("a frame without an amount for each shape"); for (size_t k = 0; k < shapes.n; k++) num(t, much.p[c].p[i].p[k]); }
    return gone.n + shapes.n;
}
static uint64_t body(uint32_t seed, size_t *found, unsigned threads) {
    Mem m;
    mem_open(&m);
    Trial own = {.s = mixed(seed, 11), .bad = seed % 3 == 2, .m = &m, .sum = 14695981039346656037u};
    FollowSims sims;
    const Figure f = moving(&own, &sims);
    *found += needs(&own, &f, sims, threads, NULL);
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
/// What lies in a hoard is only ever what would be made: with one thing of a body changed and what the unchanged one left there, the same comes of
/// it as with nothing; and its keys are others.
static bool changed(Mem *m, Figure *f, FollowSims *sims, size_t i) {
#define OWN(l) (l) = COPIED(m, l)
#define COPIED(m, l) ({ __auto_type had_ = (l); __typeof__(had_) own_ = {0}; for (size_t j_ = 0; j_ < had_.n; j_++) PUSH(m, own_, had_.p[j_]); own_; })
    switch (i) {
    case 0: { OWN(f->clips); Clip *c = &f->clips.p[0]; OWN(c->frames); OWN(c->frames.p[0]); c->frames.p[0].p[1].r = quat_mul(quat_axis(v3(1.f, 0.f, 0.f), .3f), c->frames.p[0].p[1].r); break; }
    case 1: OWN(f->mesh.at); f->mesh.at.p[f->mesh.at.n - 1].c[0] += .01f; break;
    case 2: OWN(f->skin); f->skin.p[f->skin.n / 2] = rig_whole(f->skin.p[f->skin.n / 2].c[0].bone ? 0 : 1); break;
    case 3: OWN(f->joints); f->joints.p[1].rest.t.c[2] += .02f; break;
    case 4: case 5: {
        const Layer *l = mesh_layer(&f->mesh, i == 4 ? "worn" : "swing");
        if (!l) return true;
        Data d = {.kind = OF_U32, .u32 = COPIED(m, l->data.u32)};
        if (i == 4) d.u32.p[d.u32.n / 2] ^= 1; else for (size_t t = 0; t < d.u32.n; t++) d.u32.p[t] = 0;
        OWN(f->mesh.layers);
        if (!mesh_set(m, &f->mesh, i == 4 ? "worn" : "swing", BY_FACE, &d)) give_up("no such layer");
        break;
    }
    case 6: { OWN(f->mesh.corners); uint32_t *c = &f->mesh.corners.p[f->mesh.corners.n - 3]; const uint32_t was = c[1]; c[1] = c[2]; c[2] = was; break; }
    // A shape that a clip plays, then the same by another amount, then another shape by that amount.
    case 7: case 8: case 9: {
        Morph x = {.name = "own"};
        for (uint32_t v = 0; v < f->mesh.at.n; v += 2) PUSH(m, x.moves, (Move){v, v3(0.f, i == 9 ? .02f : .01f, 0.f)});
        OWN(f->morphs);
        PUSH(m, f->morphs, x);
        OWN(f->clips);
        for (size_t c = 0; c < f->clips.n; c++) { FloatsList all = {0}; for (size_t k = 0; k < f->clips.p[c].frames.n; k++) { Floats o = {0}; while (o.n + 1 < f->morphs.n) PUSH(m, o, 0.f); PUSH(m, o, i == 7 ? .5f : 1.f); PUSH(m, all, o); } f->clips.p[c].morphs = all; }
        break;
    }
    case 10: if (sims->n) { OWN(*sims); FollowSim *s = &sims->p[0]; OWN(s->at); OWN(s->at.p[0]); OWN(s->at.p[0].p[0]); s->at.p[0].p[0].p[3].c[0] += .02f; } break;
    default: return false;
    }
    return true;
}
static int hoarded(uint32_t from, uint32_t many) {
    size_t kept = 0, held = 0;
    for (uint32_t seed = from; seed < from + many; seed++) {
        Mem m;
        mem_open(&m);
        Trial t = {.s = mixed(seed, 11), .m = &m, .sum = 1};
        FollowSims sims;
        const Figure f = moving(&t, &sims);
        Hoard h;
        Bytes there = {0};
        t.sum = 1;
        needs(&t, &f, sims, 2, NULL);
        const uint64_t was = t.sum;
        // Filled, then with all there, then with all that the changed ones before left there too.
        for (int turn = 0; turn < 2; turn++) {
            hoard_open(&h, there);
            t.sum = 1;
            needs(&t, &f, sims, 2, &h);
            if (t.sum != was) { printf("body %u: another with a hoard, time %d\n", seed, turn); return 1; }
            if (turn && hoard_grew(&h)) { printf("body %u: what lies there is not found\n", seed); return 1; }
            if (!turn) { hoard_fill(&m, &there, &h); held += h.all.n; }
            hoard_close(&h);
        }
        hoard_open(&h, there);
        if (h.all.n) for (size_t i = 0;; i++) {
            Mem own;
            mem_open(&own);
            Figure g = f;
            FollowSims s = sims;
            t.m = &own;
            const bool is = changed(&own, &g, &s, i);
            if (is) {
                t.sum = 1;
                needs(&t, &g, s, 2, NULL);
                const uint64_t want = t.sum;
                t.sum = 1;
                const size_t before = h.all.n;
                needs(&t, &g, s, 2, &h);
                if (t.sum != want) { printf("body %u: change %zu is not seen\n", seed, i); return 1; }
                // How it swings is in none of it, nor is a layer that was not there.
                if (h.all.n == before && i != 10 && i != 5) { printf("body %u: nothing is another for change %zu\n", seed, i); return 1; }
                kept++;
            }
            mem_close(&own);
            t.m = &m;
            if (!is) break;
        }
        hoard_close(&h);
        mem_close(&m);
    }
    printf("%zu changes, %zu pieces\n", kept, held);
    return !kept || !held;
}
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "hoard")) return hoarded(argc > 2 ? (uint32_t)atoi(argv[2]) : 0, argc > 3 ? (uint32_t)atoi(argv[3]) : 1);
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
