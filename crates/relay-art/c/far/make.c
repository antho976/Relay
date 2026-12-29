// An asset that stands for others, made: what they are is asked of c/ask by a maker that has this recipe's own needs at hand.
#include "make/in.h"
#include "ask/made.h"
#include "far/in.h"

typedef struct { AskMaker plain; MakeNeeds *needs; } Asked;
static bool asset(void *of, Mem *m, const char *root, const RRecipe *r, const RAssetRecipe *a, const char *name, uint32_t quick, Bytes *glb, Mesh *own, AskWrong *wrong) {
    (void)root; (void)r; (void)quick;
    MakeNeeds *needs = ((const Asked *)of)->needs;
    RAssetRecipe one = *a;
    RDone done = a->done ? *a->done : (RDone){0};
    RTexture painted;
    done.lods = (Reals){0};
    done.shatter = NULL;
    done.collide = (RCollide){.is = R_COLLIDE_NO};
    one.done = &done;
    if (own) *own = (Mesh){0};
    if (a->texture) { painted = *a->texture; painted.out = TEX_OUT_GLB; one.texture = &painted; }
    RStand stand;
    if (a->stand) { stand = *a->stand; stand.within = true; one.stand = &stand; }
    MakeFiles files = {0};
    RSpan at = {0};
    const Why why = make_asset(needs->tool, m, &one, needs, &files, &at);
    if (why) { *wrong = (AskWrong){at.line, at.col, why, NULL}; return false; }
    const char *file = make_say(m, "%s.glb", name);
    *glb = (Bytes){0};
    for (size_t i = 0; i < files.n; i++) if (!strcmp(files.p[i].name, file)) *glb = files.p[i].b;
    return true;
}
static bool tile(void *of, Mem *m, const RTile *t, uint32_t most_, AskTile *out) { const Asked *a = of; return a->plain.tile(a->plain.of, m, t, most_, out); }
static bool figure(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, const AskBody *ask, AskFigure *out, AskWrong *wrong) { const Asked *a = of; return a->plain.figure(a->plain.of, m, root, keep, r, ask, out, wrong); }

static void counted(const RAssetRecipe *a, const AfarThing *t, AfarFacts *f) {
    const uint32_t tris = (uint32_t)faces_of(&t->mesh);
    f->tris += tris;
    f->draws += (uint32_t)t->mats.n;
    // Its sparsest version: as c/make has them, about.
    double least_ = 1.;
    const RDone *d = a ? a->done : NULL;
    bool grown = a && a->parts.n;
    for (size_t i = 0; a && i < a->parts.n; i++) grown = grown && recipe_leafy(&a->parts.p[i].shape);
    if (d && d->lods.n == 1 && d->lods.p[0] == 0.) { double s[4]; const size_t n = order_chain(tris, s); least_ = grown ? .045 : n ? SPOT(s, n - 1) : 1.; }
    else if (d) for (size_t i = 0; i < d->lods.n; i++) least_ = least(least_, d->lods.p[i]);
    f->last += (uint32_t)((double)tris * least_);
}
static const char *many(Mem *m, uint32_t n) { return n >= 10000 ? make_say(m, "%u,%03u", n / 1000, n % 1000) : make_say(m, "%u", n); }

Why afar_stand(MakeNeeds *needs, Mem *m, const RAssetRecipe *a, Mesh *mesh, Words *mats, Maps *maps, RStuffs *worn) {
    const RStand *st = a->stand;
    if (!needs->said) return "what it stands for is not known here";
    const RRecipe *r = &needs->said->recipe;
    const unsigned threads = needs->by.threads;
    Mem own;
    mem_open(&own);
    const Asked asked = {ask_maker(needs->tool), needs};
    AskMaker maker = asked.plain;
    maker.of = (void *)(uintptr_t)&asked;
    maker.asset = asset; maker.tile = tile; maker.figure = figure;
    AfarKeep *keep = afar_things(&own, &maker, needs, r, threads);
    LIST(AfarThing *, All);
    All all = {0};
    AfarKinds kinds = {0};
    AfarPuts puts = {0};
    AfarFacts f = {.is = st->is, .views = st->views, .frames = st->frames, .all = st->all};
    Why why = NULL;
    for (size_t i = 0; i < st->of.n && !why; i++) {
        const RStandOf *of = &st->of.p[i];
        size_t k = 0;
        while (k < all.n && !recipe_is(of->name, all.p[k]->name)) k++;
        const RAssetRecipe *is = NULL;
        for (size_t j = 0; j < r->assets.n && !is; j++) if (recipe_alike(r->assets.p[j].name, of->name)) is = &r->assets.p[j];
        if (k == all.n) {
            AfarThing *t = NEW(&own, AfarThing, {0});
            if (!afar_thing(keep, make_word(&own, of->name), st->clip.is ? make_word(&own, st->clip.v) : NULL, t, &why)) break;
            PUSH(&own, all, t);
            PUSH(&own, kinds, ((AfarKind){t, st->is == RSTAND_CARDS, t->leafy > .3f}));
        }
        counted(is, all.p[k], &f);
        f.leafy = mostf(f.leafy, all.p[k]->leafy);
        const Xf size = xf_scale(d3(of->scale, of->scale, of->scale)), at = xf_at(of->at, of->rot);
        PUSH(&own, puts, ((AfarPut){all.p[k], xf_after(&at, &size)}));
    }
    const char *material = make_say(m, "M_%s", sheet_bare(make_word(m, a->name)));
    if (!why) switch (st->is) {
        case RSTAND_IMPOSTOR: why = afar_impostor(m, afar_tables(keep), st, all.p[0], material, threads, mesh, maps, &f); break;
        case RSTAND_TURNING: why = afar_turning(m, afar_tables(keep), st, all.p[0], material, threads, mesh, maps, &f); break;
        case RSTAND_CARDS: case RSTAND_WHOLE: why = afar_whole(m, afar_tables(keep), st, &kinds, &puts, material, threads, mesh, maps, &f); break;
    }
    if (!why) {
        afar_told(m, mesh, &f);
        PUSH(m, *mats, material);
        for (size_t i = 0; f.glow > 0.f && i < worn->n; i++) if (recipe_is(worn->p[i].name, material)) { worn->p[i].glow = (RD3Opt){true, {{1., 1., 1.}}}; worn->p[i].power = (RRealOpt){true, (double)f.glow}; }
        const char *near = st->is == RSTAND_WHOLE ? make_say(m, "%zu things", puts.n) : make_word(m, st->of.p[0].name);
        PUSH(m, maps->said.notes, make_say(m, "takes over from %s at %.0f m: %s triangles for %s%s, 1 draw for %u, %.1f MB of pictures; from there its outline is %.0f%% the same and its colour %.0f%%", near, (double)f.metres,
            many(m, st->is == RSTAND_IMPOSTOR || st->is == RSTAND_TURNING ? 2 : (uint32_t)faces_of(mesh)), many(m, f.tris), f.last < f.tris ? make_say(m, " (its sparsest LOD about %s)", many(m, f.last)) : "", f.draws, (double)maps->said.memory_mb, (double)f.outline * 100., (double)f.color * 100.));
    } else why = make_say(m, "%s", why);
    mem_close(&own);
    return why;
}
