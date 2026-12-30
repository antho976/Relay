// See made.h. What c/make knows itself by has names that c/ask uses too, so this is all of c/ask that sees them.
#include "make/in.h"
#include "ask/made.h"
#include "level/made.h"
#include "make/figure.h"
#include "shown/draft.h"
#include "ask/viewed.h"
#include "groom/maps.h"
#include "view/folder.h"

static bool recipe(void *of, Mem *m, const char *rel, const char *text, size_t n, const RRecipe **out, AskWrong *wrong) {
    MakeTool *t = of;
    CallStore *said = NEW(m, CallStore, {0});
    CallWrong w = {0};
    StarRules rules = star_rules();
    rules.file = rel;
    *out = &said->recipe;
    if (call_eval(m, &rules, text, n, &t->help, said, &w)) return true;
    *wrong = (AskWrong){w.at.line, w.at.col, make_word(m, w.message), w.fix.is ? make_word(m, w.fix.v) : NULL};
    return false;
}
static uint32_t least_(uint32_t a, uint32_t b) { return a < b ? a : b; }
/// `Texture::small` of src/tex/mod.rs.
static void shrunk(Mem *m, RTexture *t, uint32_t most_) {
    RTexSets sets = {0};
    bool other = t->size > most_ || t->auto_;
    for (size_t i = 0; i < t->sets.n; i++) {
        RTexSet s = t->sets.p[i];
        s.size = least_(s.size, most_);
        s.margin = least_(s.margin, 4);
        other |= s.size != t->sets.p[i].size || s.margin != t->sets.p[i].margin;
        PUSH(m, sets, s);
    }
    if (!other) return;
    t->size = least_(t->size, most_);
    t->auto_ = false;
    t->margin = least_(t->margin, 4);
    t->sets = sets;
}
typedef struct { Mem *m; Mesh *to; } Keeping;
static void kept(void *of, const Mesh *finished, const RAssetRecipe *a) { const Keeping *k = of; (void)a; *k->to = mesh_copy(k->m, finished); }
static bool asset(void *of, Mem *m, const char *root, const RRecipe *r, const RAssetRecipe *a, const char *name, uint32_t quick, Bytes *glb, Mesh *own, AskWrong *wrong) {
    MakeTool *t = of;
    RAssetRecipe one = *a;
    RTexture painted;
    RDone done;
    bool whole = recipe_is(a->name, name);
    if (a->done) { done = *a->done; done.lods = (Reals){0}; if (whole) done.shatter = NULL; one.done = &done; }
    MakeNeeds needs;
    MakeFiles files = {0};
    RSpan at = {0};
    make_needs(&needs, t, t->threads);
    Why why = make_files(t, &needs.mem, root, &r->files, &needs.files, &at);
    if (!why) why = make_own(t, &needs.mem, root, r, &one, &needs.files, &at);
    if (why) { *wrong = (AskWrong){at.line, at.col, make_say(m, "%s", why), NULL}; make_needs_done(&needs); return false; }
    make_cloths(&needs, call_store_of(r));
    // Its pictures go in the file, whatever the game gets; and nothing is made that no picture is of.
    const RAssetRecipe owned = one;
    a = &owned;
    if (a->texture) {
        painted = *a->texture;
        painted.out = TEX_OUT_GLB;
        // What was made whole is painted over as large as it is: laid out again on small pictures it would be another one.
        if (quick && !make_sized(&t->shelf, a, &needs.files)) shrunk(m, &painted, quick);
        one.texture = &painted;
    }
    RStand stand;
    if (a->stand) { stand = *a->stand; stand.within = true; one.stand = &stand; }
    Keeping keep = {m, own};
    if (own) { *own = (Mesh){0}; t->seen = kept; t->seen_of = &keep; }
    // A piece that is looked at has nobody beside it whose pictures it could wear.
    t->alone = !whole;
    why = make_asset(t, m, &one, &needs, &files, &at);
    t->alone = false;
    t->seen = NULL;
    t->seen_of = NULL;
    if (!why && !quick) make_sized_put(&t->shelf, a, &needs.files);
    make_needs_done(&needs);
    if (why) { *wrong = (AskWrong){at.line, at.col, why, NULL}; return false; }
    const char *file = make_say(m, "%s.glb", name);
    for (size_t i = 0; i < files.n; i++) if (!strcmp(files.p[i].name, file)) { *glb = files.p[i].b; return true; }
    *glb = (Bytes){0};
    return true;
}
static bool painted(MakeTool *t, Mem *m, const RTile *x, uint32_t most_, Maps *maps) {
    if (!make_tile(t, m, m, x, make_word(m, x->name), most_, maps)) return false;
    make_guise_tile(m, x, t->threads, maps);
    return true;
}
static bool tile(void *of, Mem *m, const RTile *x, uint32_t most_, AskTile *out) {
    static const PicIs IS[4] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW};
    Maps maps;
    *out = (AskTile){0};
    if (!painted(of, m, x, most_, &maps)) return false;
    for (int k = 0; k < 4; k++) { const Bytes *b = sheet_pic(&maps, IS[k]); if (b) out->maps[k] = *b; }
    const Bytes *g = maps.grained ? sheet_pic(&maps, PIC_GRAIN) : NULL;
    if (g) { out->grain = *g; out->strength = maps.strength; }
    return true;
}
static bool wrongly(Mem *m, const LevelWrong *l, AskWrong *w) { *w = (AskWrong){l->at.line, l->at.col, make_word(m, l->message), l->fix.n ? make_word(m, l->fix) : NULL}; return false; }
static LevelMade *all_of(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, AskWrong *wrong) {
    LevelWrong w;
    if (!*keep && !(*keep = level_made(m, of, root, r, &w))) wrongly(m, &w, wrong);
    return *keep;
}
static bool level(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, LevelAll *out, AskWrong *wrong) {
    LevelWrong w;
    LevelMade *b = all_of(of, m, root, keep, r, wrong);
    if (!b || !level_make(m, b, r, out, &w)) return b && wrongly(m, &w, wrong);
    level_rest(b);
    return true;
}
static bool mesh(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, Text name, const Mesh **out, AskWrong *wrong) {
    LevelWrong w;
    LevelMade *b = all_of(of, m, root, keep, r, wrong);
    const LevelBuilt *is = b ? level_asset(b, name, &w) : NULL;
    *out = is ? &is->mesh : NULL;
    return b && (is || !w.message.n || wrongly(m, &w, wrong));
}
static void over(void *keep) { level_made_done(keep); }
static bool figure(void *of, Mem *m, const char *root, void **keep, const RRecipe *r, const AskBody *ask, AskFigure *out, AskWrong *wrong) {
    MakeNeeds *needs = *keep;
    const RFigureRecipe *is = NULL;
    MakeWrong w = {0};
    *out = (AskFigure){0};
    for (size_t i = 0; i < r->figures.n && !is; i++) if (recipe_is(r->figures.p[i].name, ask->name)) is = &r->figures.p[i];
    if (!is) { *wrong = (AskWrong){.message = make_say(m, "the recipe has no figure named %s", ask->name)}; return false; }
    if (!needs) {
        MakeTool *t = of;
        RSpan at = {0};
        *keep = needs = NEW(m, MakeNeeds, {0});
        make_needs(needs, t, t->threads);
        Why why = make_files(t, m, root, &r->files, &needs->files, &at);
        if (why) { *wrong = (AskWrong){at.line, at.col, why, NULL}; return false; }
        make_cloths(needs, call_store_of(r));
    }
    out->is = fig_room(m);
    if (is->texture) out->asked = is->texture->size;
    // For a quick look what was made whole is there to be taken: no coarser one is made then, which some cuts do not go into.
    if (ask->small && make_figure_lies(needs, m, is, &ask->want, out->is, &out->maps, &out->unmade)) return true;
    if (make_figure_of(needs, m, shown_told(m, is, ask->small, ask->shown, ask->small && make_figure_begun(needs, is), &out->draft), &ask->want, out->is, &out->maps, &out->unmade, &w)) return true;
    *wrong = (AskWrong){w.line, w.col, w.message, w.fix};
    return false;
}
static void dressed(void *keep) { make_needs_done(keep); }
static void all_made(void *of) { MakeTool *t = of; scan_rest(t->kit.scans); }
AskMaker ask_maker(MakeTool *t) { return (AskMaker){.of = t, .shelf = &t->tiles, .recipe = recipe, .asset = asset, .tile = tile, .level = level, .mesh = mesh, .over = over, .figure = figure, .dressed = dressed, .rest = all_made}; }

const char *ask_viewed(Mem *m, const Json *req, void **asked) {
    ViewAsk *a = NEW(m, ViewAsk, {0});
    *asked = a;
    const char *why = view_ask(req, a);
    a->mark = folder_mark(m, req, "overlay");
    return why;
}
Doc *ask_view_made(Mem *m, const char *root, MakeTool *t, const void *asked, const char *rel, Text text, const char *name) {
    BuiltRecipe run;
    BuiltOnes ones;
    MakeWrong w = {0};
#define NO folder_wrong(m, rel, w.line, w.col, w.message, w.fix)
    if (!built_read(t, m, rel, text.p, text.n, &run, &w)) return NO;
    const RRecipe *r = run.recipe;
    for (size_t i = 0; i < r->tiles.n; i++) {
        const RTile *x = &r->tiles.p[i];
        Maps maps;
        if (!recipe_is(x->name, name)) continue;
        if (!painted(t, m, x, 0, &maps)) return folder_fail(m, "it was stopped");
        return view_tile(m, root, t->threads, asked, name, x->metres, &maps);
    }
    for (size_t i = 0; i < r->figures.n; i++) {
        const FigWant still = {.still = true};
        MakeNeeds needs;
        FigAll all;
        FigNotes unmade = {0};
        RSpan at = {0};
        if (!recipe_is(r->figures.p[i].name, name)) continue;
        make_needs(&needs, t, t->threads);
        Why why = make_files(t, &needs.mem, root, &r->files, &needs.files, &at);
        if (why) w = (MakeWrong){at.line, at.col, why, NULL}; else make_cloths(&needs, &run.said);
        Doc *d = why || !make_figure_all(&needs, m, &r->figures.p[i], &still, &all, &unmade, &w) ? NO : ask_view_body(m, root, t->threads, asked, rel, name, &all, groom_maps_drawn(m, &all.maps), &unmade);
        make_needs_done(&needs);
        return d;
    }
    const BuiltHow plain = {0};
    if (!built_make(t, m, &run, root, &name, 1, &plain, &ones, &w)) return NO;
#undef NO
    return ones.n ? ask_view_built(m, root, t->threads, asked, name, ones.p[0].built) : folder_fail(m, make_say(m, "%s is not an asset of %s", name, rel));
}
