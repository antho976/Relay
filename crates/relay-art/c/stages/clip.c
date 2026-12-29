// See clip.h.
#include "physics/work.h"
#include "stages/clip.h"

static Trs at_of(const StagesBit *b, const StagesPose *p) {
    const D3 mid = dmul(dadd(wide(b->lo), wide(b->hi)), 0.5);
    Trs t = flop_trs(dadd(mid, p->x), (Dq){{p->q[0], p->q[1], p->q[2], p->q[3]}});
    // Never quite nothing: a bone of no size has no way back.
    const float size = (float)most(p->size, 0.001);
    t.s = v3(size, size, size);
    return t;
}
bool stages_figure(Mem *m, const char *name, const RStage *s, const PhAsset *whole, const PhShop *shop, unsigned threads, Figure *out, PhWrong *w) {
    Mem own;
    mem_open(&own);
    StagesSlots slots = {0};
    for (size_t i = 0; i < whole->mats.n; i++) PUSH(m, slots, whole->mats.p[i]);
    StagesOf of;
    StagesHow how;
    stages_said(m, s, whole->mesh, &slots, threads, &of, &how);
    StagesBits bits;
    StagesMoves moves;
    const StagesWhy why = stages_worked(&own, &of, &how, &bits, &moves);
    if (why) { mem_close(&own); *w = (PhWrong){.why = why}; return false; }
    PhAsset like = *whole;
    like.mats = (Words){0};
    for (size_t i = 0; i < slots.n; i++) PUSH(m, like.mats, slots.p[i]);
    const Trs here = {v3(0.f, 0.f, 0.f), STILL, v3(1.f, 1.f, 1.f)};
    const uint32_t steps = how.kind == STAGES_BUILD ? how.steps + 1 : how.steps;
    *out = (Figure){.name = name};
    PUSH(m, out->joints, (Joint){"root", NO_BONE, here});
    const Mesh stands = mesh_copy(m, &SPOT(bits.still, how.kind == STAGES_BUILD ? 0 : how.steps));
    if (faces_of(&stands)) {
        Hangs hangs = {0};
        SIZED(m, hangs, stands.at.n);
        FILL(hangs, rig_whole(0));
        phys_put_on(m, out, stands, &like, hangs, shop);
    }
    Ids of_bone = {0};
    for (uint32_t i = 0; i < bits.all.n; i++) {
        const StagesBit *b = &bits.all.p[i];
        if (b->when > steps || !faces_of(&b->mesh)) continue;
        const Trs rest = at_of(b, &(const StagesPose){{{0., 0., 0.}}, {0., 0., 0., 1.}, 1.});
        PUSH(m, out->joints, (Joint){rig_words(m, b->dust ? "Dust_%02u" : "Piece_%02u", i), 0, rest});
        Hangs hangs = {0};
        SIZED(m, hangs, b->mesh.at.n);
        FILL(hangs, rig_whole(out->joints.n - 1));
        phys_put_on(m, out, mesh_copy(m, &b->mesh), &like, hangs, shop);
        PUSH(&own, of_bone, i);
    }
    // The shapes metal has, one after another, each there only in its own time.
    size_t shapes = 0;
    for (uint32_t k = 0; k <= how.steps && how.kind == STAGES_DAMAGE; k++) {
        const Mesh *is = &SPOT(bits.metal, k);
        if (!faces_of(is)) break;
        PUSH(m, out->joints, (Joint){rig_words(m, "Shape_%u", k), 0, here});
        Hangs hangs = {0};
        SIZED(m, hangs, is->at.n);
        FILL(hangs, rig_whole(out->joints.n - 1));
        phys_put_on(m, out, mesh_copy(m, is), &like, hangs, shop);
        shapes++;
    }
    Stage *stage = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *stage);
    *stage = (Stage){.floored = true, .floor = bits.lo.c[2]};
    // Its pieces go where they fall, or are put: no foot is asked to stand in it, nor a skin to hold.
    PhSaid *said = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *said);
    struct Baked *baked = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *baked);
    *baked = (struct Baked){true, {0.f, 3.40282347e+38f}, said};
    for (uint32_t k = 1; k <= steps; k++) {
        const char *called = how.kind == STAGES_BUILD ? k == steps ? "Whole" : rig_words(m, "Built%u", k) : how.kind == STAGES_OPEN ? "Open" : stages_words[how.kind].words[k - 1];
        Clip clip = {.name = called, .fps = (float)moves.fps, .stage = stage, .physics = baked};
        for (size_t f = SPOT(moves.ends, k - 1); f <= SPOT(moves.ends, k); f++) {
            Pose p = {0};
            PUSH(m, p, here);
            for (size_t i = 0; i < of_bone.n; i++) PUSH(m, p, at_of(&bits.all.p[of_bone.p[i]], &AT(moves.poses, f * moves.bits + of_bone.p[i])));
            // Bent in the moment it is struck.
            for (size_t i = 0; i < shapes; i++) { Trs t = here; const uint32_t is = f > SPOT(moves.ends, k - 1) + 1 ? k : k - 1; if (i != is && !(is >= shapes && i + 1 == shapes)) t.s = v3(0.001f, 0.001f, 0.001f); PUSH(m, p, t); }
            PUSH(m, clip.frames, p);
        }
        PUSH(m, out->clips, clip);
    }
    mem_close(&own);
    return true;
}
