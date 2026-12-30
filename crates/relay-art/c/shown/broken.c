// What is wrong with the bodies of a picture, said beside it: `faults` and `broken` of src/render/calls.rs.
#define Hangs RigHangs
#define Lap RigLap
#define Lies RigLies
#define Balls RigBalls
#define Look ClothLook
#define to_radians rig_to_radians
#define to_degrees rig_to_degrees
#define each_mul rig_each_mul
#include "fig/fig.h"
#include "judge/judge.h"
#include "over/over.h"
#undef Hangs
#undef Lap
#undef Lies
#undef Balls
#undef Look
#undef to_radians
#undef to_degrees
#undef each_mul
#include "shown/near.h"
#include "shown/in.h"

Figure groom_in_strands(Mem *m, const Figure *f);            // groom/cards.h
static Figure unhaired(Mem *m, const Figure *f) { const Figure o = fig_unlined(m, f); return o.hairy.n ? groom_in_strands(m, &o) : o; }
Notes shown_broken(Mem *m, const DrawModel *a, int clip, float time, unsigned threads) {
    Notes o = {0};
    const ShownBody *of = shown_of(a);
    if (!of) return o;
    const Figure *f = of->f, bare = unhaired(m, f);
    const Words w = broken_posed(m, &bare, clip >= 0 ? &AT(f->clips, (size_t)clip) : NULL, time, threads);
    for (size_t i = 0; i < w.n; i++) PUSH(m, o, w.p[i]);
    return o;
}
Notes shown_faults(Mem *m, const Figure *f, const char *clip, unsigned threads) {
    Notes o = {0};
    const Clip *c = rig_clip(f, clip);
    if (!c) return o;
    const Figure bare = unhaired(m, f);
    RigFindings all = judge_clip(m, &bare, c, call_near(star_open(m, NULL)), threads).findings;
    broken_with(m, &all, broken_one(m, &bare, c, threads));
    for (size_t i = 0; i < all.n; i++) if (all.p[i].error) PUSH(m, o, rig_words(m, "%s %s: %s: %s: %s (build fails on it)", f->name, clip, all.p[i].check, all.p[i].message, all.p[i].fix));
    return o;
}
