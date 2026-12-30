// tex.own: pictures some program of the maker's own painted on a model's UVs (stuff/own.h).
#include "call/in.h"

static bool ends_so(Text path, const char *end) { const size_t n = strlen(end); return path.n >= n && !strncasecmp(path.p + path.n - n, end, n); }
/// Notes that the recipe reads it: a .npz, or a picture.
static bool reads(Star *s, Text path, const char *what, bool npz) {
    if (BAD) return false;
    if (!ends_so(path, npz ? ".npz" : ".png")) { star_fail(s, "%s is a %s, not %q", what, npz ? ".npz with `tri` and `uv` in it, as art_query's texels wrote them" : ".png", path); return false; }
    RTextSpans *f = &store(s)->recipe.files;
    for (size_t i = 0; i < f->n; i++) if (recipe_alike(f->p[i].a, path)) return true;
    ADD(*f, (RTextSpan){path, here(s)});
    return true;
}
static RField *painted_as(Star *s, const ROwnPaint *of, ROwnIs is) { return NEW(RField, (RField){.is = FIELD_OWN, .own = {*of, is}}); }
Val call_own(CALL_ARGS) {
    UNUSED_;
    static const char *const FILES[] = {"color", "rough", "metal", "height", "mask", "clear"};
    OPTIONS(b, "own", 1, "path", "color", "rough", "metal", "height", "mask", "deep", "what", "clear");
    ROwnPaint o = {.on = text(&b, "path", "")};
    bool file = false;
    if (!reads(s, o.on, "own() `path`", true)) return WRONG_;
    for (size_t i = 0; i < COUNT(FILES); i++) {
        const Text one = has(&b, FILES[i]) ? text(&b, FILES[i], "") : T("");
        if (one.n && !reads(s, one, call_what(&b, FILES[i]), false)) return WRONG_;
        file |= one.n > 0;
        if (i < OWN_IS_CLEAR || one.n) ADD(o.files, one);
    }
    if (!file) o.files.n = 0;
    o.deep = real(&b, "deep", .001);
    if (!BAD && !among(o.deep, 1e-6, .2)) STOP("own() `deep` is metres from black to white of a height= picture, .001; grey is level: not %g", o.deep);
    if (has(&b, "what")) {
        const Text what = text(&b, "what", "");
        for (size_t i = 1; i < COUNT(FILES); i++) if (recipe_is(what, FILES[i])) return BAD ? WRONG_ : call_new_field(s, *painted_as(s, &o, (ROwnIs)i));
        STOP("own() `what` is one of its pictures as a number for another layer's mask: \"mask\", \"rough\", \"metal\", \"height\" or \"clear\", not %q", what);
    }
    if (BAD) return WRONG_;
    // Of what it has no picture the layer has nothing: that is known when the files are read.
    RLayers l = {0};
    ADD(l, (RLayer){.color = NEW(RPaint, (RPaint){.is = PAINT_OWN, .own = o}), .rough = painted_as(s, &o, OWN_IS_ROUGH), .metal = painted_as(s, &o, OWN_IS_METAL), .height = painted_as(s, &o, OWN_IS_HEIGHT), .mask = painted_as(s, &o, OWN_IS_MASK), .clear = painted_as(s, &o, OWN_IS_CLEAR)});
    return call_new_layers(s, l);
}
