// src/tex/mats.rs in C: which material a name is, and what is said to all of them.
#include "mats/ready.h"
#include "stuff/nature.h"

const char *const mats_names[MATS_NAMES] = {
    "stone", "limestone", "sandstone", "granite", "marble", "slate", "concrete", "plaster", "brick", "wood", "steel", "iron", "brass", "bronze", "copper", "gold", "mail", "paint", "leather", "cloth", "webbing", "silk", "satin",
    "clay", "ceramic", "porcelain", "lacquer", "wax", "bone", "plastic", "rubber", "skin", "hair", "rust", "earth",
    "bark", "leaf", "grass", "moss", "snow", "crystal", "rope", "land", "cord",
    "flesh", "fang", "horn", "eyeball",
    "crag", "turf", "scree", "sand", "mud", "snowfield", "masonry", "dripstone", "litter", "cobbles",
    "paper", "glass", "bread", "lava", "blood", "cork", "asphalt",
    "latex", "vinyl", "neoprene", "spandex", "wetcloth",
};
const char *const mats_weaves[MATS_WEAVES] = {"plain", "twill", "denim", "knit", "wool", "canvas", "cotton", "felt", "velvet"};
const char *const mats_marks[MATS_MARKS] = {"broken", "edge", "low", "run", "use", "beaten", "held", "ground", "bend", "sweat", "struck", "taut", "pull"};
const MatsKinds mats_kinds[MATS_KINDS] = {
    {"steel", {"polished", "plate", "brushed", "black", "blued", "browned", "parkerized"}}, {"bark", {"oak", "birch", "pine", "palm", "dead"}},
    {"leaf", {"summer", "spring", "autumn", "dry", "needle", "willow"}}, {"land", {"temperate", "alpine", "desert", "coast", "volcanic"}},
    {"stone", {"limestone", "sandstone", "granite", "marble", "slate", "concrete"}}, {"wood", {"oak", "pine", "walnut", "ash", "mahogany", "weathered"}},
    {"latex", {"polished", "satin", "powdered"}}, {"vinyl", {"gloss", "matt"}}, {"neoprene", {"jersey", "smooth"}},
};

MatsLook mats_usual(void) { return (MatsLook){.wear = 0.4, .dirt = 0.4, .age = 0.4, .scale = 1., .seed = 1, .weave = T("plain"), .under = T("steel")}; }

Text mats_kind_of(const MatsLook *l, const char *name, const char *usual) {
    if (l->kind.is) for (size_t i = 0; i < MATS_KINDS; i++) if (!strcmp(SPOT(mats_kinds, i).name, name))
        for (size_t k = 0; k < 8 && mats_kinds[i].kinds[k]; k++) if (recipe_is(l->kind.v, mats_kinds[i].kinds[k])) return l->kind.v;
    return recipe_words(usual);
}

/// How much water a stuff takes in: 0 for metal and glaze, 1 for earth.
static double soaks(Text name) {
    static const struct { const char *name; double much; } OF_[] = {
        {"steel", 0.}, {"iron", 0.}, {"brass", 0.}, {"bronze", 0.}, {"copper", 0.}, {"gold", 0.}, {"mail", 0.}, {"porcelain", 0.}, {"ceramic", 0.}, {"lacquer", 0.}, {"plastic", 0.}, {"crystal", 0.}, {"wax", 0.}, {"latex", 0.}, {"vinyl", 0.}, {"wetcloth", 0.},
        {"paint", 0.25}, {"rubber", 0.25}, {"leaf", 0.25}, {"skin", 0.25}, {"hair", 0.25}, {"marble", 0.25},
        {"leather", 0.7}, {"granite", 0.7}, {"slate", 0.7}, {"bone", 0.7}, {"rust", 0.7}, {"crag", 0.7}, {"cobbles", 0.7}, {"turf", 0.25},
    };
    for (size_t i = 0; i < sizeof OF_ / sizeof *OF_; i++) if (recipe_is(name, OF_[i].name)) return OF_[i].much;
    return 1.;
}

static const MatsStuff *found(const MatsStuff *of, Text name) { for (; of->name; of++) if (recipe_is(name, of->name)) return of; return NULL; }

bool mats_made(Mem *m, Text name, const MatsLook *l, RLayers *out) {
    // A tree's name is its wood.
    static const char *const TREE[5] = {"oak", "pine", "walnut", "ash", "mahogany"};
    for (int i = 0; i < 5; i++) if (recipe_is(name, TREE[i])) { l = LOOK(k_->kind = (RTextOpt){true, recipe_words(TREE[i])};); name = T("wood"); break; }
    if (nature_layers(m, name, &(NatureLook){l->color, l->rough, l->age, l->scale, l->seed}, out)) {
        // Snow that is wet is no longer that.
        if (l->damp > 0. && !recipe_is(name, "snowfield")) join(m, out, mats_wet(m, l, soaks(name)));
        return true;
    }
    const MatsStuff *s = found(mats_of_more, name);
    if (s) {
        RLayers v = s->of(m, l, name);
        bool glass = recipe_is(name, "glass");
        if (glass || recipe_is(name, "lava")) AT(v, 0).like = (RTextOpt){true, recipe_words(s->name)};
        join(m, out, v);
        if (l->damp > 0. && !glass) join(m, out, mats_wet(m, l, 0.8));
        return true;
    }
    if (recipe_is(name, "stone")) { join(m, out, found(mats_of_stone, mats_kind_of(l, "stone", "limestone"))->of(m, l, name)); return true; }
    if (recipe_is(name, "flesh") || recipe_is(name, "fang") || recipe_is(name, "horn") || recipe_is(name, "eyeball")) mats_grown(m, name, l, out);
    else {
        const MatsStuff *const all[] = {mats_of_stone, mats_of_metal, mats_of_cloth, mats_of_wood, mats_of_wild, mats_of_fired, mats_of_film};
        for (size_t i = 0; i < sizeof all / sizeof *all && !s; i++) s = found(all[i], name);
        if (!s) return false;
        RLayers v = s->of(m, l, name);
        if (!v.n) return false;                                  // paint over what is no material
        join(m, out, v);
    }
    if (l->damp > 0.) join(m, out, mats_wet(m, l, soaks(name)));
    return true;
}

void mats_years(Mem *m, const MatsLook *l, RLayers *out) {
    join(m, out, aged(m, l, OWN("#8b8780"), OR(l->moss, 0.)));
    if (l->damp > 0.) join(m, out, mats_wet(m, l, 0.8));
}

void mats_burnt(Mem *m, uint32_t seed, RLayers *out) {
    MatsLook look = mats_usual();
    const MatsLook *l = &look;
    look.seed = seed;
    RField soot = SUM({CLOUD(0.16, 0.6, 0.5, 901), 0.7}, {CLOUD(0.018, 0.7, 0.2, 902), 0.4});
    PUSH(m, *out, coat(m, made_hex("#17120f"), 0.9, 0.2, STEPS(soot, 0.30, 0.42)));
    PUSH(m, *out, coat(m, made_hex("#4a2413"), 0.95, 0.1, BY(STEPS(CLOUD(0.07, 0.65, 0.4, 903), 0.60, 0.74), 0.7)));
    PUSH(m, *out, BUT(coat(m, made_hex("#060505"), 0.96, 0., BY(STEPS(soot, 0.42, 0.66), 0.95)), x_.height = MAYBE(BY(CLOUD(0.02, 0.7, 0.3, 904), 6e-4));));
    PUSH(m, *out, coat(m, made_hex("#8d8780"), 0.98, 0., BY(STEPS(CLOUD(0.04, 0.7, 0.3, 905), 0.72, 0.85), 0.25)));
}

/// Metal thread woven into a braid: over all of a thing, or a line of it sewn on a little in from each of its edges.
void mats_lace(Mem *m, D3 c, bool all, RLayers *out) {
#define off(k) SEWN(k, SEWN_IS_OFF)
#define line(k) TIMES(STEPS(off(k), 0.0032, 0.0044), STEPS(off(k), 0.0138, 0.0126))
    RField mask = all ? NUM(1.) : MOST(line(SEWN_KIND_HEM), line(SEWN_KIND_EDGE));
    // Threads side by side, slanting over one another.
    RField rib = made_noise(PATTERN(made_pattern(PATTERN_KIND_WEAVE, 0.0021), p_.seed = 41;));
    RField worn = made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.02), p_.seed = 42;));
    RField dull = made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.006), p_.seed = 43;));
    ADD(*out, .color = RAMP(PLUS(BY(rib, 0.7), BY(dull, 0.3)), shade(c, 0.34, 0.), shade(c, 0.8, 0.), shade(c, 1.12, 0.05)),
        .rough = MAYBE(PLUS(BY(dull, 0.2), NUM(0.34))), .metal = MAYBE(NUM(0.85)), .height = MAYBE(PLUS(BY(rib, 3.5e-4), NUM(4e-4))),
        .mask = MAYBE(mask));
    // Tarnished here and there, and the silk under it showing.
    ADD(*out, .color = ONE(shade(c, 0.42, 0.2)), .rough = MAYBE(NUM(0.7)), .metal = MAYBE(NUM(0.4)), .mask = MAYBE(TIMES(BY(STEPS(worn, 0.52, 0.80),
        0.6), mask)));
}
#undef off
#undef line

// ---- src/tex/sewn.rs: `coats`
static RField thread(RSewnKind k, double by, double length, double gap, double wide) {
    return (RField){.is = FIELD_SEWN, .sewn = {k, {.is = SEWN_IS_THREAD, .thread = {by, length, gap, wide}}}};
}

RLayers mats_sewn(Mem *m, const MatsSewn *w, D3 dark) {
    RLayers v = {0};
#define OFF(k) SEWN(k, SEWN_IS_OFF)
    // Its turnings lie under a seam on both sides, twice as thick where they are stitched down; a hem is the cloth twice.
    ADD(v, .height = MAYBE(BY(STEPS(OFF(SEWN_KIND_SEAM), 0.0085, 0.006), w->thick * 0.35)));
    ADD(v, .height = MAYBE(BY(STEPS(SEWN(SEWN_KIND_HEM, SEWN_IS_IN), -0.0008, 0.0006), w->thick * 0.8)));
    ADD(v, .height = MAYBE(BY(STEPS(OFF(SEWN_KIND_SEAM), 0.0022, 0.0002), -w->thick * 1.1)));
    static const RSewnKind ALL[3] = {SEWN_KIND_SEAM, SEWN_KIND_HEM, SEWN_KIND_EDGE};
    for (int i = 0; i < 3; i++) {
        RField folds = {.is = FIELD_SEWN, .sewn = {ALL[i], {.is = SEWN_IS_PUCKER, .pucker = {w->size, w->size * 1.5}}}};
        ADD(v, .height = MAYBE(BY(PLUS(folds, NUM(-0.5)), w->pucker * 2. * (ALL[i] == SEWN_KIND_EDGE ? 0.5 : 1.))));
    }
    // Each row of thread, in the line it is drawn into.
    struct { RSewnKind k; double by; } rows[6];
    int n = 0;
    for (; n < w->n && n < 2; n++) { rows[n].k = SEWN_KIND_SEAM; rows[n].by = w->seams[n]; }
    rows[n].k = SEWN_KIND_HEM; rows[n++].by = 0.;
    rows[n].k = SEWN_KIND_EDGE; rows[n++].by = 0.;
    if (w->second > 0.) { rows[n].k = SEWN_KIND_HEM; rows[n++].by = -w->second; rows[n].k = SEWN_KIND_EDGE; rows[n++].by = w->second; }
    for (int i = 0; i < n; i++) {
        RSewnKind k = rows[i].k;
        double by = rows[i].by;
        ADD(v, .height = MAYBE(BY(thread(k, by, 9., 0., 0.0036), -w->thick * 0.45)));
        ADD(v, .color = ONE(d3(0.45, 0.44, 0.43)), .mask = MAYBE(BY(thread(k, by, w->length, w->gap, w->wide * 2.2), 0.6)), .multiply = true);
        ADD(v, .color = ONE(w->thread), .rough = MAYBE(NUM(0.6)), .height = MAYBE(NUM(w->wide * 0.55)), .mask = MAYBE(STEPS(thread(k, by, w->length, w->gap, w->wide), 0., 0.45)));
    }
    // Dark in the groove, and rubbed on the ridge beside it and along an edge.
    ADD(v, .color = ONE(dark), .mask = MAYBE(BY(STEPS(OFF(SEWN_KIND_SEAM), 0.0013, 0.0002), 0.75)), .multiply = true);
    if (w->paled > 0.) {
        RField edge = MOST(MOST(STEPS(OFF(SEWN_KIND_HEM), 0.0035, 0.0004), STEPS(OFF(SEWN_KIND_EDGE), 0.003, 0.0004)),
            BY(TIMES(STEPS(OFF(SEWN_KIND_SEAM), 0.0052, 0.003), STEPS(OFF(SEWN_KIND_SEAM), 0.0012, 0.0024)), 0.8));
        RField torn = made_noise(PATTERN(made_pattern(PATTERN_KIND_FBM, 0.012), p_.octaves = 0; p_.rough = 0.7;));
        ADD(v, .color = ONE(w->pale), .mask = MAYBE(BY(TIMES(edge, STEPS(torn, 0.35, 0.68)), w->paled)));
    }
    return v;
}
