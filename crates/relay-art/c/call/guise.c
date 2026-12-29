// `look("toon")`: another look than real, for all a recipe makes, and `[look]` of art.toml, for all a game's recipes make (c/look). What a call
// says of a body goes by it where nothing is said, so it stands before the first of them.
#include "call/figure.h"
#include "human/head.h"
#include "human/make.h"
#include "look/guise.h"
#include "folk/folk.h"
#include "stuff/stuff.h"

static RGuise *guise(Star *s) { return store(s)->recipe.look; }
static void colours(Star *s, Val v, D3s *out) {
    const Val *p; size_t n = 0;
    if (is_text(v) && said(v).n && said(v).p[0] != '#') {
        if (guise_palette(store(s)->m, said(v), out)) return;
        const char *near = star_nearest(s, said(v), guise_palettes, GUISE_PALETTES);
        if (near) star_fail(s, "look() has no palette %q; did you mean %q?", said(v), recipe_words(near));
        else star_fail(s, "look() has no palette %q: there are %t, or your own [\"#2e3b34\", \"#f6efd2\", ..]", said(v), call_listed(s, guise_palettes, GUISE_PALETTES));
        return;
    }
    if (!star_a_list(s, v, "look() `palette`", &p, &n)) return;
    if (n < 2 || n > 64) { star_fail(s, "look() `palette` is 2 to 64 colours, not %i", (int64_t)n); return; }
    for (size_t i = 0; i < n && !BAD; i++) ADD(*out, call_color(s, p[i], "look() `palette`"));
}
Val call_do_look(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "look", 1, "kind", "palette", "ink", "steps", "cell", "detail", "chunky", "size", "fps", "seed", "leave");
    RRecipe *r = &store(s)->recipe; RGuise o; const Text kind = text(&b, "kind", "");
    if (BAD) return WRONG_;
    if (r->look && r->look->span.line) STOP("look() was said already at %t:%i:%i: one for all a recipe makes", r->look->span.file, (int64_t)r->look->span.line, (int64_t)r->look->span.col);
    if (r->assets.n || r->figures.n || r->tiles.n || r->covers.n) STOP("look() comes before the first Asset(), Figure() or tex.tile(): bodies are shaped by it from the start");
    if (!guise_usual(kind, &o)) {
        const char *near = star_nearest(s, kind, guise_names, GUISE_KINDS);
        if (near) STOP("there is no look %q; did you mean %q?", kind, recipe_words(near));
        STOP("there is no look %q; there are %t", kind, call_listed(s, guise_names, GUISE_KINDS));
    }
    const GuiseIs is = guise_is(&o);
    if (has(&b, "palette")) colours(s, got(&b, "palette"), &o.palette);
    static const struct { const char *name; double lo, hi; const char *what; } NUMBERS[] = {{"ink", 0., .1, "how wide the line round things is, in metres: .007 is usual, 0 none"}, {"cell", .002, 2., "how large a cube or a lump of clay is, in metres: .05 is usual"},
        {"detail", .1, 20., "times the usual faces"}, {"chunky", 0., 1., "how far heads, hands and edges go from life, 0 to 1"}};
    double *const to[] = {&o.ink, &o.cell, &o.detail, &o.chunky};
    for (size_t i = 0; i < COUNT(NUMBERS); i++) {
        if (!has(&b, NUMBERS[i].name)) continue;
        const double v = real(&b, NUMBERS[i].name, 0.);
        if (!BAD && !among(v, NUMBERS[i].lo, NUMBERS[i].hi)) STOP("look() `%s` is %s, from %g to %g, not %g", NUMBERS[i].name, NUMBERS[i].what, NUMBERS[i].lo, NUMBERS[i].hi, v);
        *to[i] = v;
    }
    if (has(&b, "steps")) o.steps = count(&b, "steps", 3, 1);
    if (has(&b, "size")) o.size = count(&b, "size", 512, 16);
    o.fps = count(&b, "fps", o.fps, 0); o.seed = count(&b, "seed", 0, 0);
    if (!BAD && o.steps > 8) star_fail(s, "look() `steps` is in how many tones light falls, 1 to 8: 3 is usual");
    if (!BAD && o.size && (o.size > 4096 || (o.size & (o.size - 1)))) star_fail(s, "look() `size` is of its pictures, in pixels: 16, 32, 64 .. 4096, not %i", (int64_t)o.size);
    if (!BAD && has(&b, "size") && guise_swatched(is)) star_fail(s, "look() `size`: a %t thing has no picture of its own, all share one small one", kind);
    if (!BAD && has(&b, "cell") && is != GUISE_VOXEL && is != GUISE_CLAY) star_fail(s, "look() `cell` is of \"voxel\" and \"clay\", not of %q", kind);
    if (!BAD && has(&b, "steps") && is != GUISE_TOON) star_fail(s, "look() `steps` is of \"toon\", not of %q", kind);
    if (has(&b, "leave")) o.leave = call_names(&b, "leave");
    if (BAD) return WRONG_;
    o.span = here(s);
    r->look = NEW(RGuise, o);
    return star_none();
}

/// A body nothing is said of, in a look: a larger head, larger hands and feet, eyes that are read from far off.
void call_guise_human(Bound *b, RHumanRecipe *h) {
    Star *s = b->s;
    const RGuise *l = guise(s);
    if (!l || guise_is(l) == GUISE_REAL || !recipe_is(h->kind, "human")) return;
    const double c = l->chunky;
    double *const to[] = {&h->head, &h->hands, &h->feet, &h->neck};
    static const char *const NAMES[] = {"head", "hands", "feet", "neck"};
    static const double BY[] = {.62, .42, .40, -.12}, MOST[] = {2., .6, 2., 2.};     // larger, hands catch on the hips they hang beside
    for (size_t i = 0; i < COUNT(NAMES); i++) if (!has(b, NAMES[i])) *to[i] = within(*to[i] * (1. + BY[i] * least(c, MOST[i])), .5, 2.);
    if (has(b, "face")) return;
    static const struct { const char *name; double by; } FACE_[] = {{"eye_size", 1.35}, {"eye_open", .7}, {"nose_long", -.6}, {"nose_wide", -.3}, {"cheeks", .5}, {"chin_long", -.4}, {"brow", -.3}};
    Reals face = {0};
    for (size_t i = 0; i < h->face.n; i++) {
        double v = AT(h->face, i);
        for (size_t k = 0; k < COUNT(FACE_); k++) if (!strcmp(human_FACE[i], FACE_[k].name)) v = within(v + FACE_[k].by * c, -1.5, 1.5);
        ADD(face, v);
    }
    h->face = face;
}
/// Whether hair and fur are locks of mesh where nothing is said: single hairs are of what is real.
bool call_guise_locks(Star *s) { const RGuise *l = guise(s); return l && guise_is(l) != GUISE_REAL; }

static bool left_out(const RGuise *l, Text name) { for (size_t i = 0; i < l->leave.n; i++) if (recipe_alike(l->leave.p[i], name)) return true; return false; }
/// Each thing of a recipe is told the look it has, once all is said.
void call_guise_beast(Bound *b, RBeastRecipe *r) {
    const RGuise *l = guise(b->s);
    if (!l || guise_is(l) == GUISE_REAL) return;
    const double c = l->chunky;
    if (!has(b, "head")) r->head = within(r->head * (1. + .45 * c), .6, 1.6);
    if (!has(b, "ears")) r->ears = within(r->ears * (1. + .30 * c), .4, 2.);
    if (!has(b, "muzzle")) r->muzzle = within(r->muzzle * (1. - .22 * c), .6, 1.5);
    if (!has(b, "legs")) r->legs = within(r->legs * (1. - .14 * c), .6, 1.5);
}
void call_guised(Star *s) {
    RRecipe *r = &store(s)->recipe;
    RGuise *l = r->look;
    if (!l) return;
    if (guise_is(l) == GUISE_REAL) { r->look = NULL; return; }
    Flags used = {0};
    for (size_t i = 0; i < l->leave.n; i++) ADD(used, 0);
    #define LEFT(name) for (size_t k = 0; k < l->leave.n; k++) if (recipe_alike(l->leave.p[k], name)) used.p[k] = 1
    const GuiseIs is = guise_is(l);
    for (size_t i = 0; i < r->assets.n; i++) {
        RAssetRecipe *a = &r->assets.p[i];
        LEFT(a->name);
        if (left_out(l, a->name)) continue;
        a->look = l;
        // Few faces are for its form, not for rounded edges and dents.
        if (is == GUISE_LOWPOLY || is == GUISE_VOXEL || is == GUISE_RETRO || is == GUISE_PAPER) { RAssetRecipe light = *a; mats_lighter(store(s)->m, a, &light); a->parts = light.parts; }
    }
    // A crowd shares one picture, coloured by its points, which no look knows of yet: it stays as it is, and that is said, once for each.
    const FolkSaid *told = NULL;
    for (size_t i = 0; i < r->figures.n; i++) {
        RFigureRecipe *f = &r->figures.p[i]; const FolkPerson *one = NULL; const FolkSaid *crowd = folk_of(f, &one);
        LEFT(f->name);
        if (crowd) LEFT(crowd->name);
        if (!crowd && !left_out(l, f->name)) f->look = l;
        if (crowd && crowd != told && !left_out(l, f->name) && !left_out(l, crowd->name))
            ADD(r->warnings, (RWarning){f->span, recipe_words(call_say(s, "look() does not go over a crowd yet: folk.crowd(\"%.*s\") stays as it is; leave=[\"%.*s\"] in look() says that is meant",
                (int)crowd->name.n, crowd->name.p, (int)crowd->name.n, crowd->name.p)), {0}});
        if (crowd) told = crowd;
    }
    if (is == GUISE_PAINTED || is == GUISE_TOON || is == GUISE_RETRO) {
        for (size_t i = 0; i < r->tiles.n; i++) {
            const Text t = r->tiles.p[i].name;
            r->tiles.p[i].look = l;
            if (t.n > 2 && !memcmp(t.p, "T_", 2)) ADD(l->tiled, ((Text){t.p + 2, t.n - 2}));
        }
        for (size_t i = 0; i < r->covers.n; i++) { r->covers.p[i].look = l; ADD(l->tiled, r->covers.p[i].name); if (!r->covers.p[i].along) ADD(l->covers, r->covers.p[i].name); }
    }
    for (size_t i = 0; i < l->leave.n; i++) if (!used.p[i]) ADD(r->warnings, (RWarning){l->span, recipe_words(call_say(s, "look() leaves %.*s as it is, but this recipe makes no such thing", (int)l->leave.p[i].n, l->leave.p[i].p)), {0}});
}
