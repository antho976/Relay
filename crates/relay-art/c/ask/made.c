// See made.h. What c/make knows itself by has names that c/ask uses too, so this is all of c/ask that sees them.
#include "make/in.h"
#include "ask/made.h"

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
static void small(Mem *m, RTexture *t, uint32_t most_) {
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
static bool asset(void *of, Mem *m, const RAssetRecipe *a, const char *name, uint32_t quick, Bytes *glb, AskWrong *wrong) {
    MakeTool *t = of;
    RAssetRecipe one = *a;
    RTexture painted;
    RDone done;
    bool whole = recipe_is(a->name, name);
    // Its pictures go in the file, whatever the game gets; and nothing is made that no picture is of.
    if (a->texture) {
        painted = *a->texture;
        painted.out = TEX_OUT_GLB;
        if (quick) small(m, &painted, quick);
        one.texture = &painted;
    }
    if (a->done) { done = *a->done; done.lods = (Reals){0}; if (whole) done.shatter = NULL; one.done = &done; }
    MakeNeeds needs;
    MakeFiles files = {0};
    RSpan at = {0};
    make_needs(&needs, t, t->threads);
    Why why = make_asset(t, m, &one, &needs, &files, &at);
    make_needs_done(&needs);
    if (why) { *wrong = (AskWrong){at.line, at.col, why, NULL}; return false; }
    const char *file = make_say(m, "%s.glb", name);
    for (size_t i = 0; i < files.n; i++) if (!strcmp(files.p[i].name, file)) { *glb = files.p[i].b; return true; }
    *glb = (Bytes){0};
    return true;
}
static bool tile(void *of, Mem *m, const RTile *x, uint32_t most_, AskTile *out) {
    MakeTool *t = of;
    TileAsk a = {.name = make_word(m, x->name), .size = most_ ? least_(x->size, most_) : x->size, .metres = x->metres, .coats = stuff_coats(m, &x->layers, &t->kit), .green = x->green == RGREEN_GODOT ? GREEN_GODOT : GREEN_UNREAL, .out = (OutTo)x->out};
    SheetWith with = {.stuffs = &t->stuffs, .kept = t->kept, .threads = t->threads};
    static const PicIs IS[4] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW};
    Maps maps;
    *out = (AskTile){0};
    if (!sheet_tile(m, &a, &with, &maps)) return false;
    for (int k = 0; k < 4; k++) { const Bytes *b = sheet_pic(&maps, IS[k]); if (b) out->maps[k] = *b; }
    const Bytes *g = maps.grained ? sheet_pic(&maps, PIC_GRAIN) : NULL;
    if (g) { out->grain = *g; out->strength = maps.strength; }
    return true;
}
AskMaker ask_maker(MakeTool *t) { return (AskMaker){.of = t, .shelf = &t->tiles, .recipe = recipe, .asset = asset, .tile = tile}; }
