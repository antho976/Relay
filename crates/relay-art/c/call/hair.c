// src/star_groom.rs in C.
#include "call/hair.h"
#include "beast/beast.h"
#include "groom/groom.h"
#include "tex/vec.h"
#include <math.h>

const char *const call_GROOM[41] = {
    "kind", "color", "tip", "root", "streaks", "gray", "glow", "wet", "shine", "vary", "length", "thick", "high", "part", "back", "wave", "curl", "clump", "frizz", "layers", "cut", "fringe", "wisps", "stand", "knot", "tied", "under",
    "where", "on", "lines", "reach", "way", "wind", "float", "swing", "bones", "mat", "seed", "tris", "skin", "strands"};
const char *const call_HAIR[40] = {
    "style", "color", "mat", "long", "thick", "beard", "seed", "tris", "solid", "tip", "root", "streaks", "gray", "glow", "wet", "shine", "vary", "length", "high", "part", "back", "wave", "curl", "clump", "frizz", "layers", "cut", "fringe", "wisps", "stand",
    "knot", "tied", "under", "where", "lines", "reach", "wind", "float", "swing", "bones"};
/// The heights a cut may be asked for by, in the head's centimetres.
static const char *const CUTS[6] = {"ear", "jaw", "chin", "neck", "shoulder", "chest"};
static const float CUT_AT[6] = {-2.5f, -7.2f, -9.6f, -13.5f, -20.f, -33.f};

static const char *ended(Star *s, Text t) { char *o = star_room(s, t.n + 1); copy(o, t.p, t.n); return o; }
static bool in(Text t, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (recipe_is(t, all[i])) return true; return false; }
static V3 thin(D3 c) { return v3((float)c.c[0], (float)c.c[1], (float)c.c[2]); }
static bool sharp(Text t) { for (size_t k; (k = groom_blank(t.p, t.n)); t.n -= k) t.p += k; return t.n && t.p[0] == '#'; }
/// `; did you mean "x"?`, or nothing.
static const char *meant(Star *s, Text t, const char *const *all, size_t n) { const char *near = star_nearest(s, t, all, n); return near ? call_say(s, "; did you mean \"%s\"?", near) : ""; }

// ---- colours
D3 call_tone(Star *s, Val v, const char *what) {
    D3 o = {0};
    if (BAD) return o;
    if (!is_text(v) || sharp(said(v))) return call_color(s, v, what);
    const char *why = NULL, *hex = groom_color(store(s)->m, ended(s, said(v)), &why);
    if (!hex) star_fail(s, "%s is %s; not %q", what, why, said(v));
    else if (!call_hex(recipe_words(hex), &o)) star_fail(s, "%s: %s is no colour", what, hex);
    return o;
}
static V3 color(Star *s, Val v, const char *what) { return thin(call_tone(s, v, what)); }
/// Whether it begins with a capital letter, of any script.
static bool capital(Star *s, Text t) {
    size_t n = t.n > 0;
    while (n && n < t.n && ((unsigned char)t.p[n] & 0xC0) == 0x80) n++;
    const Text c = {t.p, n};
    return n && recipe_alike(star_upper(s, c), c) && !recipe_alike(star_lower(s, c), c);
}
void call_hair_named(Bound *b) {
    Star *s = b->s;
    if (BAD || has(b, "mat") || !has(b, "color") || !is_text(got(b, "color"))) return;
    const Text t = said(got(b, "color"));
    const char *why = NULL;
    if ((t.n && t.p[0] == '#') || groom_color(store(s)->m, ended(s, t), &why)) return;
    bool hair = t.n == 4;
    for (size_t i = 0; hair && i < 4; i++) hair = (t.p[i] | 32) == "hair"[i];
    if (!hair && !capital(s, t)) return;
    size_t from = 0, to = 0;
    for (size_t i = 0; i < b->n; i++) { if (!strcmp(b->names[i], "color")) from = i; if (!strcmp(b->names[i], "mat")) to = i; }
    const Val v = SPOT(b->v, from);
    SPOT(b->v, from) = SPOT(b->v, to);
    SPOT(b->v, to) = v;
}
RD3Opt call_hair_said(Bound *b) { return has(b, "color") ? (RD3Opt){true, call_tone(b->s, got(b, "color"), "hair() `color`")} : (RD3Opt){0}; }
/// grayed: how many of it are white is said.
static void hued(Star *s, RLook *look, Val v, const char *what, bool grayed) {
    look->color = color(s, v, what);
    look->said = true;
    const char *dark;
    float white;
    D3 c = {0};
    if (BAD || grayed || !is_text(v) || !groom_mixed(ended(s, said(v)), &dark, &white)) return;
    call_hex(recipe_words(dark), &c);
    look->color = thin(c);
    look->gray = white;
}
/// A colour alone, or with a number beside it. usual: that number, as it is written.
static RV3Real32Opt with(Bound *b, const char *n, float usual, const char *written, double hi) {
    Star *s = b->s;
    if (!has(b, n)) return (RV3Real32Opt){0};
    const Val v = got(b, n);
    const char *what = call_what(b, n);
    if (is_text(v)) return (RV3Real32Opt){true, {color(s, v, what), usual}};
    const Val *p = NULL;
    size_t many = 0;
    if (BAD || !star_a_list(s, v, what, &p, &many)) return (RV3Real32Opt){0};
    if (many != 2) { star_fail(s, "%s is a colour, or a colour and a number from 0 to %g: (\"#8ff0ff\", %s), not `%v`", what, hi, written, v); return (RV3Real32Opt){0}; }
    const double x = num(s, p[1], what);
    if (!BAD && !among(x, 0., hi)) star_fail(s, "%s: its number is from 0 to %g, not %g", what, hi, x);
    return (RV3Real32Opt){true, {color(s, p[0], what), (float)x}};
}

// ---- numbers
typedef struct { bool is; float v; } Maybe;
static Maybe within_(Bound *b, const char *n, double lo, double hi, const char *of) {
    Star *s = b->s;
    if (!has(b, n)) return (Maybe){0};
    const double v = num(s, got(b, n), call_what(b, n));
    if (!BAD && !among(v, lo, hi)) star_fail(s, "%s is %s, %g to %g, not %g", call_what(b, n), of, lo, hi, v);
    return (Maybe){!BAD, (float)v};
}
static Maybe share_(Bound *b, const char *n) {
    Star *s = b->s;
    if (!has(b, n)) return (Maybe){0};
    const double v = num(s, got(b, n), call_what(b, n));
    if (!BAD && !among(v, 0., 1.)) star_fail(s, "%s is from 0 to 1, not %g", call_what(b, n), v);
    return (Maybe){!BAD, (float)v};
}
static float or_(Maybe x, float usual) { return x.is ? x.v : usual; }
static RRealOpt wide_(Maybe x) { return (RRealOpt){x.is, x.is ? (double)x.v : 0.}; }
static bool is_flag(Val v) { return v.kind == V_BOOL; }

RGroomRecipe call_groom(Bound *b, RSpan span, const char *known, bool furred) {
    Star *s = b->s;
    RGroomRecipe r = {.span = span};
    const char *kind = known ? known : ended(s, text(b, "kind", has(b, "lines") ? "long" : has(b, "skin") ? "fur" : ""));
    RStyle y = {0};
    if (BAD) return r;
    if (!groom_style_of(kind, &y)) {
        const char *all[30], *near;
        for (size_t i = 0; i < 30; i++) all[i] = i < 22 ? groom_HAIR[i] : groom_OTHER[i - 22];
        near = star_nearest(s, recipe_words(kind), all, 30);
        if (near) star_fail(s, "groom() has no kind %q; did you mean %q?", recipe_words(kind), recipe_words(near));
        else star_fail(s, "groom() has no kind %q; on a head there are %t; and %t", recipe_words(kind), call_listed(s, groom_HAIR, 22), call_listed(s, groom_OTHER, 8));
        return r;
    }
    if (!known && has(b, "skin")) {
        static const char *const IN_IT[] = {"length", "thick", "high", "part", "back", "wave", "curl", "clump", "frizz", "layers", "cut", "fringe", "wisps", "stand", "knot", "tied", "under", "where", "on", "lines", "reach", "way", "swing", "bones"};
        r.skin = (RTextOpt){true, text(b, "skin", "")};
        if (strcmp(kind, "fur")) star_fail(s, "groom(skin=) is of kind \"fur\", whatever hair it is: how it goes is in the file, not %s", kind);
        for (size_t i = 0; i < COUNT(IN_IT); i++) if (!BAD && has(b, IN_IT[i])) star_fail(s, "groom() `%s` does not go with skin=: length, density, lie, clump, curl, stiff, under, wide, root and tip are numbers at the file's points; beside it go strands, color, tip, root, vary, shine, seed, tris, mat", IN_IT[i]);
        if (BAD || !call_reads(s, r.skin.v)) return r;
        const RRealOpt many = call_maybe(b, "strands");
        if (many.is && !among(many.v, 100., (double)GROOM_OWN_MOST)) star_fail(s, "groom() `strands` is how many hairs in all, 100 to 1,000,000, not %g", many.v);
        else if (many.is) r.strands = (RU32Opt){true, call_whole(many.v, 100., (double)GROOM_OWN_MOST)};
    } else if (!known && has(b, "strands")) star_fail(s, "groom() `strands` goes with skin=, hair by your own numbers; elsewhere thick= says how much there is");
    if (BAD) return r;
#define SAID(x, n) const Maybe x = share_(b, n); if (x.is)
    const Val cut = got(b, "cut");
    r.metres.c[0] = wide_(within_(b, "length", 0.0005, 20., "how long its longest hair is, metres"));
    r.metres.c[1] = wide_(within_(b, "high", 0., 2., "how far it stands off the head, metres"));
    r.metres.c[2] = wide_(within_(b, "knot", -1., 1., "how much higher than usual it is tied, metres"));
    if (given(cut) && !is_flag(cut) && !is_text(cut)) r.metres.c[3] = wide_(within_(b, "cut", 0., 5., "metres below the middle of the head"));
    const Maybe thick = within_(b, "thick", 0.02, 4., "times the usual");
    if (thick.is) {
        const float t = thick.v;
        y.strands = to_u32((float)y.strands * t);
        y.high *= sqrtf(withinf(t, 0.4f, 1.6f));
        if (y.strands == 0) y.wide /= mostf(sqrtf(t), 0.3f);
    }
    const Maybe part = within_(b, "part", -1., 1., "where the parting is, -1 its right ear to 1 its left");
    if (part.is) {
        y.part = part.v * 5.5f;
        if (y.comb.is == COMB_CROWN || y.comb.is == COMB_BACK) y.comb = (RComb){.is = COMB_PART};
    }
    SAID(back, "back") y.back = back.v * 1.4f;
    SAID(wave, "wave") y.wave = (V2){{1.5f * wave.v, y.wave.c[0] > 0.f ? leastf(y.wave.c[1], 12.f) : 8.f}};
    SAID(curl, "curl") {
        const float c = curl.v;
        y.curl = c > 0.f ? (V2){{1.35f - 1.07f * c, 4.6f - 3.6f * c}} : (V2){{0.f, 3.f}};
        if (c > 0.f) {
            y.untidy = mostf(y.untidy, 0.8f);
            // The closer it curls the more it carries itself: it stands round the head and does not hang from it.
            if (y.comb.is == COMB_CROWN && y.lift < 0.9f) {
                const float t = withinf((c - 0.4f) / 0.6f, 0.f, 1.f);
                y.stiff = y.stiff * (1.f + 0.7f * t);
                y.high = y.high * (1.f + 0.35f * t);
                y.lift = y.lift + mostf(0.88f - y.lift, 0.f) * t;
            }
        }
    }
    SAID(clump, "clump") y.clump = (V2){{clump.v * 0.95f, (0.3f + 0.7f * clump.v) * leastf(clump.v, 0.2f) * 5.f}};
    SAID(frizz, "frizz") { y.frizz = 0.28f * frizz.v; y.fly = 0.16f * frizz.v; y.stray = mostf(y.stray, 0.5f + frizz.v); }
    // Out of a close curl a hair strays less than the curl is wide, or there is none to be seen.
    if (y.curl.c[0] > 0.f) y.frizz = leastf(y.frizz, 0.22f * y.curl.c[0]);
    SAID(layers, "layers") y.layers = layers.v * 0.8f;
    SAID(wisps, "wisps") y.wisps = wisps.v * 0.4f;
    SAID(stand, "stand") y.stand = stand.v;
    SAID(under, "under") y.under = under.v;
    SAID(tied, "tied") y.tied = tied.v;
    if ((has(b, "knot") || has(b, "tied")) && y.comb.is != COMB_KNOT) {
        // Ropes too may be tied up behind.
        if (y.rope <= 0.f) star_fail(s, "groom() `knot` and `tied` are of hair that is tied: ponytail, pigtails, bun, braid, braids, dreads, not %s", kind);
        y.comb = (RComb){.is = COMB_KNOT, .knot = KNOT_TAIL};
    }
    if (is_flag(cut) && !cut.b) y.cut = 99.f;
    else if (is_text(cut)) {
        size_t i = 0;
        while (i < 6 && !recipe_is(said(cut), CUTS[i])) i++;
        if (i < 6) y.cut = CUT_AT[i];
        else if (!BAD) star_fail(s, "groom() `cut` is where it is cut off straight: %t, or metres below the middle of the head, not %q%s", call_listed(s, CUTS, 6), said(cut), meant(s, said(cut), CUTS, 6));
    }
    const Val fringe = got(b, "fringe");
    if (is_flag(fringe)) { if (fringe.b) y.fringe = 6.2f; }
    else if (given(fringe)) y.fringe = or_(share_(b, "fringe"), 0.f) * 7.5f;
    const bool wet_kind = !strcmp(kind, "wet");
    RLook look = groom_LOOK;
    look.wet = or_(share_(b, "wet"), wet_kind ? 0.85f : 0.f);
    look.gray = or_(share_(b, "gray"), 0.f);
    look.shine = or_(within_(b, "shine", 0., 3., "times the usual"), 1.f);
    look.vary = or_(share_(b, "vary"), 0.25f);
    if (look.wet > 0.f && !wet_kind) {
        // Water draws strands together and takes the air out of them.
        const float w = look.wet;
        for (int i = 0; i < 2; i++) { const float c = y.clump.c[i]; y.clump.c[i] = c + (0.92f - c) * w * (c < 0.92f ? 1.f : 0.f); }
        y.from *= 1.f - 0.8f * w;
        y.high = y.high * (1.f - 0.65f * w);
        y.frizz = y.frizz * (1.f - 0.8f * w);
        y.fly = y.fly * (1.f - 0.6f * w);
        y.cling = mostf(y.cling, 0.9f * w);
        y.wave.c[0] *= 1.f - 0.5f * w;
    }
    if (has(b, "color")) hued(s, &look, got(b, "color"), "groom() `color`", has(b, "gray"));
    if (has(b, "tip")) look.tip = (RV3Opt){true, color(s, got(b, "tip"), "groom() `tip`")};
    if (has(b, "root")) look.root = (RV3Opt){true, color(s, got(b, "root"), "groom() `root`")};
    look.streak = with(b, "streaks", 0.2f, "0.2", 1.);
    look.glow = with(b, "glow", 1.f, "1", 50.);
    if (BAD) return r;
    const Val *p = NULL;
    size_t many = 0;
    if (has(b, "where")) {
        const Val v = got(b, "where");
        if (is_text(v)) ADD(r.places, said(v));
        else if (star_a_list(s, v, "groom() `where`", &p, &many)) for (size_t i = 0; i < many && !BAD; i++) {
            if (is_text(p[i])) ADD(r.places, said(p[i]));
            else star_fail(s, "groom() `where` is names of parts of the head, not `%v`", p[i]);
        }
    }
    for (size_t i = 0; i < r.places.n && !BAD; i++) if (!in(AT(r.places, i), groom_PLACES, 7))
        star_fail(s, "groom() `where` has no part %q of the head%s; there are %t", AT(r.places, i), meant(s, AT(r.places, i), groom_PLACES, 7), call_listed(s, groom_PLACES, 7));
    if (has(b, "lines") && !BAD && star_a_list(s, got(b, "lines"), "groom() `lines`", &p, &many)) {
        bool good = many > 0;
        for (size_t i = 0; i < many && !BAD; i++) {
            const D3s l = call_points3(s, p[i], "groom() `lines`: each");
            V3s line = {0};
            for (size_t k = 0; k < l.n; k++) ADD(line, thin(AT(l, k)));
            good = good && l.n >= 2;
            ADD(r.lines, line);
        }
        if (!BAD && !good) star_fail(s, "groom() `lines` is a list of lines, each of two points and more from the root on: [[(0, -.1, 1.7), (.05, -.12, 1.5)]]");
    }
    if (!known) r.on = maybe_text(b, "on");
    if (!BAD && y.strands == 0 && !r.on.is && !r.skin.is && !furred) star_fail(s, "groom(\"fur\") needs on= the material it grows on: on=\"Collar\"");
    r.reach = (double)or_(within_(b, "reach", 0.001, 1., "how far round a drawn line hair goes by it, metres"), 0.025f);
    r.wind = three(b, "wind", (D3){0});
    if (!BAD && sqrt(r.wind.c[0] * r.wind.c[0] + r.wind.c[1] * r.wind.c[1] + r.wind.c[2] * r.wind.c[2]) > 60.) star_fail(s, "groom() `wind` is metres a second, (3, 0, 0) a breeze and 15 a gale: %t is more than any", show(s, recipe_way_D3(), &r.wind));
    const Val swing = got(b, "swing");
    const double amount = is_flag(swing) ? (swing.b ? 1. : 0.) : given(swing) ? (double)or_(within_(b, "swing", 0., 2., "True or how much it swings in clips"), 1.f) : 1.;
    const uint32_t bones = count(b, "bones", 0, 0);
    if (amount > 0.) r.swing = NEW(RSwing, (RSwing){.amount = amount, .bones = bones < 64 ? bones : 64});
    if (!known) r.way = three(b, "way", (D3){0});
#define IS(k) !strcmp(kind, k)
    r.mat = text(b, "mat", in(recipe_words(kind), groom_OTHER, 8) ? (IS("brows") ? "Brows" : IS("lashes") ? "Lashes" : IS("fur") ? "Fur" : IS("mane") ? "Mane" : "Beard") : "Hair");
    r.kind = recipe_words(kind);
    r.style = y;
    r.look = look;
    r.float_ = flag(b, "float", false);
    r.seed = count(b, "seed", 1, 0);
    const Maybe tris = within_(b, "tris", 50., 200000., "triangles of its strips in a game");
    if (tris.is) r.tris = (RU32Opt){true, to_u32(tris.v)};
    return r;
}

RGroomRecipes call_hair(Bound *b, RSpan span) {
    Star *s = b->s;
    RGroomRecipes out = {0};
    const Text style = text(b, "style", "");
    if (BAD) return out;
    const char *all[23];
    for (size_t i = 0; i < 23; i++) all[i] = i < 22 ? groom_HAIR[i] : "bald";
    if (!in(style, all, 23)) {
        const char *near = star_nearest(s, style, all, 23);
        if (near) star_fail(s, "hair() has no style %q; did you mean %q?", style, recipe_words(near));
        else star_fail(s, "hair() has no style %q; there are %t", style, call_listed(s, all, 23));
        return out;
    }
    const double long_ = real(b, "long", 1.);
    if (!BAD && !among(long_, 0.2, 3.)) star_fail(s, "hair() `long` is times the usual, .2 to 3, not %g; length= is in metres", long_);
    if (BAD) return out;
    if (!recipe_is(style, "bald")) {
        RGroomRecipe g = call_groom(b, span, ended(s, style), false);
        if (BAD) return out;
        g.style.long_ *= (float)long_;
        // A blunt cut ends lower by as much, counted from the brow.
        if (g.style.cut < 50.f) g.style.cut = 2.f + (g.style.cut - 2.f) * (float)long_;
        ADD(out, g);
    }
    const float beard = (float)within(real(b, "beard", 0.), 0., 1.);
    if (beard > 0.f) {
        RGroomRecipe g;
        groom_usual(store(s)->m, "beard", &g);
        g.mat = text(b, "mat", "Hair");
        g.seed = count(b, "seed", 1, 0);
        g.span = span;
        g.style.long_ = 0.4f + 4.2f * powf(beard, 1.3f);
        g.style.strands = to_u32((float)g.style.strands * (0.45f + 0.55f * beard));
        if (has(b, "color")) hued(s, &g.look, got(b, "color"), "hair() `color`", has(b, "gray"));
        // It is one man's: as grey, as bright and as wet as what is on his head.
        if (out.n) { const RLook *h = &AT(out, 0).look; g.look.gray = h->gray; g.look.shine = h->shine; g.look.vary = h->vary; g.look.wet = h->wet; }
        ADD(out, g);
    }
    for (size_t i = 0; i < out.n; i++) AT(out, i).hair = true;
    return out;
}

void call_coat(Star *s, RFigureRecipe *f, const RGroomRecipe *own) {
    if (!f->beast) return;
    const RGroomRecipe g = *own;                                 // which may be one of those that go
    f->beast->strands = true;
    const bool fur = recipe_is(g.kind, "fur"), mane = recipe_is(g.kind, "mane");
    bool has_mane = false;
    size_t n = 0;
    for (size_t i = 0; i < f->grooms.n; i++) {
        const RGroomRecipe x = AT(f->grooms, i);
        const bool one = recipe_is(x.kind, "mane");
        if ((x.usual && (recipe_alike(x.kind, g.kind) || fur)) || (mane && one)) continue;
        has_mane |= one;
        AT(f->grooms, n) = x;
        n++;
    }
    f->grooms.n = n;
    if (fur && !has_mane && beast_has_mane(f->beast)) {
        RGroomRecipe m = g;
        m.mat = T("Mane");
        m.kind = T("mane");
        for (int i = 0; i < 4; i++) m.metres.c[i] = (RRealOpt){0};
        ADD(f->grooms, m);
    }
    ADD(f->grooms, g);
}
void call_coat_usual(Star *s, RFigureRecipe *f) {
    if (!f->beast || f->beast->strands || !beast_furred(f->beast)) return;
    RGroomRecipe g;
    groom_usual(store(s)->m, "fur", &g);
    g.look = groom_LOOK;
    g.usual = true;
    call_coat(s, f, &g);
}
