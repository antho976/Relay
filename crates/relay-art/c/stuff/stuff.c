#include <ctype.h>
#include "stuff/stuff.h"
#include "stuff/made.h"
#include "stuff/scans.h"
#include "stuff/kinds.h"

bool stuff_like(Text kind, RStuff *out) {
    for (size_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++) if (recipe_is(kind, KINDS[i].name)) {
        *out = KINDS[i].is;
        out->name = T("");
        out->span.file = T("");
        return true;
    }
    return false;
}
double stuff_nap(double x) { return 0.9 * pow(most(x, 0.), 0.65) + 0.02; }

static bool starts(Text t, const char *word) { size_t n = strlen(word); return t.n >= n && !memcmp(t.p, word, n); }
Text stuff_bare(Text name) {
    static const char *const before[] = {"SM_", "SK_", "S_", "M_"};
    for (int i = 0; i < 4; i++) if (starts(name, before[i])) { size_t n = strlen(before[i]); return (Text){name.p + n, name.n - n}; }
    return name;
}

/// A thing that glows and is called a flame is one.
static bool burns(const RStuff *s) {
    if (!s->glow.is && !s->power.is) return false;
    for (size_t i = 0; i + 5 <= s->name.n; i++) {
        size_t k = 0;
        while (k < 5 && tolower((unsigned char)s->name.p[i + k]) == "flame"[k]) k++;
        if (k == 5) return true;
    }
    return false;
}
/// Whether an engine needs it to be a material of its own: nothing a picture holds says this.
static bool apart(const RStuff *s) {
    return s->sheer > 0. || s->glass > 0. || (s->soft > 0. && !s->soft_on.is) || s->coat > 0. || s->sheen > 0. || s->cut.is || s->through > 0. || s->other.is || s->two_sided.is || s->live.is || s->swims;
}
bool stuff_two_sided(const RStuff *s) { return s->two_sided.is ? s->two_sided.v : s->sheer > 0. || s->cut.is || s->through > 0.; }
StuffPlain stuff_guess(const RStuff *s, const StuffHelp *h) {
    StuffGuess g = h->guess(h->of, s->name);
    bool clear = s->sheer > 0. || s->glass > 0. || s->soft > 0.;
    D3 c = s->color.is ? s->color.v : s->glass > 0. && g.glass <= 0.f ? d3(1., 1., 1.) : d3((double)g.color[0], (double)g.color[1], (double)g.color[2]);
    // Glass by its word alone, under a name nobody knows, is smooth: as rough as a stuff nobody knows it would be milk.
    const double rough = s->glass > 0. && g.glass <= 0.f ? .02 : (double)g.rough;
    return (StuffPlain){c, s->rough.is ? s->rough.v : rough, s->metal.is ? s->metal.v : clear ? 0. : (double)g.metal};
}

// ---- what most of it is
static double usual(const RField *f) {
    switch (f->is) {
        case FIELD_NUM: return f->num;
        case FIELD_SCAN: {
            if (f->scan.is_ != SCAN_IS_ROUGH) return 0.;
            char word[32] = "";
            if (f->scan.of.n < sizeof word) copy(word, f->scan.of.p, f->scan.of.n);
            return scan_rough(scan_number(word));
        }
        case FIELD_NOISE: return f->noise.kind == PATTERN_KIND_SPOTS || f->noise.kind == PATTERN_KIND_SCRATCHES ? 0. : 0.5;
        case FIELD_PART: case FIELD_TALL: case FIELD_WAVE: return 0.5;
        case FIELD_AO: return 1.;
        case FIELD_OWN: return f->own.is_ == OWN_IS_ROUGH ? .6 : f->own.is_ == OWN_IS_MASK || f->own.is_ == OWN_IS_CLEAR ? 1. : 0.;
        case FIELD_SCALES: return f->scales.is_ == SCALE_IS_RISE ? .6 : f->scales.is_ == SCALE_IS_EACH ? .5 : .16;
        case FIELD_ADOPT: return f->adopt.is_ == ADOPT_IS_ROUGH ? .6 : f->adopt.is_ == ADOPT_IS_OWN ? 1. : 0.;
        case FIELD_PRINT: return .9;
        case FIELD_GLOBE: return f->globe.is_ == GLOBE_IS_ROUGH ? .3 : 0.;
        case FIELD_STROKES: return f->strokes.is_ == STROKES_IS_PAINT ? .7 : .4;
        case FIELD_BETWEEN: { double sum = 0.; for (size_t i = 0; i < f->between.is_.n; i++) sum += f->between.is_.p[i]; return f->between.is_.n ? sum / (double)f->between.is_.n : 0.; }
        case FIELD_OP: {
            if (!f->op.of.n) return 0.;
            double a = usual(&AT(f->op.of, 0));
            for (size_t i = 1; i < f->op.of.n; i++) {
                double b = usual(&AT(f->op.of, i));
                switch (f->op.how) {
                    case FIELD_HOW_ADD: a += b; break;
                    case FIELD_HOW_SUB: a -= b; break;
                    case FIELD_HOW_MUL: a *= b; break;
                    case FIELD_HOW_MIN: a = least(a, b); break;
                    case FIELD_HOW_MAX: a = most(a, b); break;
                }
            }
            return a;
        }
        case FIELD_STEP: { double t = within((usual(f->step.of) - f->step.a) / (f->step.b - f->step.a), 0., 1.); return t * t * (3. - 2. * t); }
        case FIELD_POW: return pow(most(usual(f->pow.of), 0.), f->pow.by);
        case FIELD_MARGIN: return usual(f->margin.of) > .5 ? f->margin.reach : -f->margin.reach;
        default: return 0.;
    }
}
D3 stuff_scan_plain(const RPaintScan *s) {
    if (s->tint.to.is && s->tint.earth.is) { D3 a = s->tint.to.v, b = s->tint.earth.v; return d3(a.c[0] * 0.85 + b.c[0] * 0.15, a.c[1] * 0.85 + b.c[1] * 0.15, a.c[2] * 0.85 + b.c[2] * 0.15); }
    if (s->tint.to.is) return s->tint.to.v;
    char word[32] = "";
    if (s->of.n < sizeof word) copy(word, s->of.p, s->of.n);
    return scan_usual(scan_number(word));
}
D3 stuff_print_plain(const RPrint *p) { return p->inks.n ? p->inks.p[p->inks.n - 1] : d3(.55, .5, .4); }
D3 stuff_brush_plain(const RPaint *p) {
    const D3s *c = p->is == PAINT_BETWEEN ? &p->between.is_ : &p->strokes.colours;
    D3 sum = d3(0., 0., 0.);
    for (size_t i = 0; i < c->n; i++) sum = dadd(sum, c->p[i]);
    return c->n ? dmul(sum, 1. / (double)c->n) : d3(.5, .5, .5);
}
static double once(const RField *f) { return within(usual(f), 0., 1.); }
static double mixed(double a, double b, double much) { return a + (b - a) * much; }
bool stuff_plainly(Text name, const RMat *mat, RStuff *out) {
    RStuff s = {.name = name, .span.file = T("")};
    for (size_t i = 0; i < mat->layers.n; i++) {
        const RLayer *l = &AT(mat->layers, i);
        if (l->multiply || l->alpha) continue;
        double much = l->mask ? once(l->mask) : 1.;
        if (l->color) {
            D3 c;
            if (l->color->is == PAINT_ONE) c = l->color->one;
            else if (l->color->is == PAINT_SCAN) c = stuff_scan_plain(&l->color->scan);
            else if (l->color->is == PAINT_ADOPT || l->color->is == PAINT_OWN) c = d3(.5, .5, .5);           // its file is not read yet
            else if (l->color->is == PAINT_STROKES || l->color->is == PAINT_BETWEEN) c = stuff_brush_plain(l->color);
            else if (l->color->is == PAINT_PRINT) c = stuff_print_plain(&l->color->print);
            else if (l->color->is == PAINT_GLOBE) c = l->color->globe.color;
            else {
                const D3s *of = &l->color->ramp.b;
                if (!of->n) give_up("a ramp of no colours");
                double at = once(&l->color->ramp.a) * (double)(of->n - 1), k = at - trunc(at);
                size_t to = at != at ? 0 : (size_t)at;
                D3 a = AT(*of, to), b = AT(*of, to + 1 < of->n ? to + 1 : of->n - 1);
                c = made_to(a, b, k);
            }
            s.color = (RD3Opt){true, s.color.is ? d3(mixed(s.color.v.c[0], c.c[0], much), mixed(s.color.v.c[1], c.c[1], much), mixed(s.color.v.c[2], c.c[2], much)) : c};
        }
        if (l->rough) s.rough = (RRealOpt){true, s.rough.is ? mixed(s.rough.v, once(l->rough), much) : once(l->rough)};
        if (l->metal) s.metal = (RRealOpt){true, s.metal.is ? mixed(s.metal.v, once(l->metal), much) : once(l->metal)};
    }
    *out = s;
    return s.color.is;
}

// ---- which stuff is on what
static bool has(const RTexts *of, Text name) { for (size_t i = 0; i < of->n; i++) if (recipe_alike(AT(*of, i), name)) return true; return false; }
static bool in_a_set(const RTexture *t, Text mat) { for (size_t i = 0; i < t->sets.n; i++) if (has(&AT(t->sets, i).mats, mat)) return true; return false; }
static RTextMat *mat_of(const RTexture *t, Text name) { for (size_t i = 0; i < t->mats.n; i++) if (recipe_alike(AT(t->mats, i).a, name)) return &AT(t->mats, i); return NULL; }
static Text joined(Mem *m, const Text *of, size_t n) {
    Bytes b = {0};
    for (size_t i = 0; i < n; i++) bytes_put(m, &b, of[i].p, of[i].n);
    return (Text){(const char *)b.p, b.n};
}
#define JOIN(...) ({ const Text t_[] = {__VA_ARGS__}; joined(m, t_, sizeof t_ / sizeof *t_); })
RStuffs stuff_worn(Mem *m, Text model, const RTexture *t, const RStuffs *all) {
    RStuffs out = {0};
    for (size_t i = 0; i < all->n; i++) PUSH(m, out, AT(*all, i));
    if (!t || !all->n) return out;
    RTexts own = {0};
    for (size_t i = 0; i < t->mats.n; i++) if (!in_a_set(t, AT(t->mats, i).a)) PUSH(m, own, AT(t->mats, i).a);
    for (size_t k = 0; k <= t->sets.n; k++) {
        const RTexts *mats = k ? &AT(t->sets, k - 1).mats : &own;
        size_t many = 0;
        const RStuff *first = NULL, *skin = NULL;
        RRealOpt power = {0};
        for (size_t i = 0; i < all->n; i++) {
            const RStuff *s = &AT(*all, i);
            if (!has(mats, s->name)) continue;
            if (!many++) first = s;
            if (s->power.is || s->glow.is) { double p = s->power.is ? s->power.v : 1.; power = (RRealOpt){true, power.is ? most(power.v, p) : p}; }
            if (!skin && s->soft > 0. && s->soft_on.is) skin = s;
        }
        if (!many) continue;
        Text name = k ? JOIN(T("M_"), stuff_bare(model), T("_"), AT(t->sets, k - 1).name) : JOIN(T("M_"), stuff_bare(model));
        if (many == 1 && mats->n == 1) { RStuff s = *first; s.name = name; PUSH(m, out, s); continue; }
        if (!power.is && !skin) continue;
        RStuff s = {.name = name, .power = power, .span.file = T("")};
        if (skin) { s.color = skin->color; s.soft = skin->soft; s.soft_on = skin->soft_on; }
        PUSH(m, out, s);
    }
    return out;
}

/// A name as a file may have it.
static Text plain_name(Mem *m, Text of) {
    Text t = stuff_bare(of);
    Bytes b = {0};
    for (size_t i = 0; i < t.n; i++) {
        uint8_t c = (uint8_t)t.p[i];
        if ((c & 0xc0) == 0x80) continue;                    // of a letter that had its `_`
        PUSH(m, b, c < 128 && isalnum(c) ? c : '_');
    }
    return (Text){(const char *)b.p, b.n};
}
static void own_set(Mem *m, RTexture *t, Text mat, uint32_t size, uint32_t margin) {
    RTexSet set = {.name = plain_name(m, mat), .size = size, .margin = margin};
    PUSH(m, set.mats, mat);
    PUSH(m, t->sets, set);
}
/// Paints a flame nobody painted: nearly out and blue at its foot, dark round the wick, white hot above it and deep orange to its tip.
static void alight(Mem *m, RTexture *t, const RStuff *s) {
    D3 c = s->glow.is ? s->glow.v : s->color.is ? s->color.v : d3(1., 0.72, 0.42);
#define OF(r, g, b) d3(c.c[0] * (r), c.c[1] * (g), c.c[2] * (b))
    static const D2 up[] = {{{0., 0.}}, {{0.07, 0.17}}, {{0.17, 0.33}}, {{0.36, 0.5}}, {{0.62, 0.67}}, {{0.84, 0.83}}, {{1., 1.}}};
    RField f = {.is = FIELD_CURVE, .curve = {MAYBE(((RField){.is = FIELD_TALL})), {.p = made_copy(m, up, 7, sizeof *up), .n = 7, .cap = 7}}};
    RPaint *glow = RAMP(f, d3(0.003, 0.010, 0.060), d3(0.030, 0.022, 0.050), OF(0.34, 0.24, 0.16), OF(1., 1., 1.), OF(1., 0.86, 0.66), OF(0.66, 0.40, 0.18), OF(0.16, 0.05, 0.02));
    RTextMat mat = {.a = s->name};
    PUSH(m, mat.b.layers, (RLayer){.color = ONE(d3(0.02, 0.02, 0.02)), .rough = MAYBE(NUM(0.9)), .metal = MAYBE(NUM(0.)), .glow = glow});
    PUSH(m, t->mats, mat);
    own_set(m, t, s->name, 256, 2);
}
/// Makes room in how a model is painted for a material that is more than its pictures.
static bool fit(Mem *m, RTexture *t, const RStuff *s, RSpan *at, Text *why) {
    RTextMat *x = mat_of(t, s->name);
    if (!x) return true;
    if (s->glow.is) {
        bool lit = false;
        for (size_t i = 0; i < x->b.layers.n; i++) lit |= AT(x->b.layers, i).glow != NULL;
        if (!lit) PUSH(m, x->b.layers, (RLayer){.glow = ONE(s->glow.v)});
    }
    if (!apart(s)) return true;
    for (size_t i = 0; i < t->sets.n; i++) {
        const RTexSet *set = &AT(t->sets, i);
        if (!has(&set->mats, s->name)) continue;
        if (set->mats.n <= 1) return true;
        Text name = recipe_debug(m, recipe_way_Text(), &s->name), in = recipe_debug(m, recipe_way_Text(), &set->name);
        Text bare = stuff_bare(s->name), alone = recipe_debug(m, recipe_way_Text(), &bare);
        *at = s->span;
        *why = JOIN(T("material("), name, T(") is seen through, soft, coated or cut, so it needs a set to itself, and texture() has it in "), in, T(" with others: sets={..., "), alone, T(": ["), name, T("]}"));
        return false;
    }
    size_t free_ = 0;
    for (size_t i = 0; i < t->mats.n; i++) free_ += !in_a_set(t, AT(t->mats, i).a);
    if (free_ > 1) own_set(m, t, s->name, t->size / 2 > 256 ? t->size / 2 : 256, t->margin);
    return true;
}

/// Lists of its own: what an effect tears a thing into (`bursts=`) was copied from it with the same ones, and one that grew here was gone there.
static void own_lists(Mem *m, RTexture *t) {
    RTextMats mats = {0};
    RTexSets sets = {0};
    for (size_t i = 0; i < t->mats.n; i++) {
        RTextMat x = AT(t->mats, i);
        x.b.layers = (RLayers){0};
        for (size_t k = 0; k < AT(t->mats, i).b.layers.n; k++) PUSH(m, x.b.layers, AT(AT(t->mats, i).b.layers, k));
        PUSH(m, mats, x);
    }
    for (size_t i = 0; i < t->sets.n; i++) PUSH(m, sets, AT(t->sets, i));
    t->mats = mats;
    t->sets = sets;
}
/// Those whose names stand in the text of a thing as JSON has it.
static bool give(Mem *m, const JsonOut *text, RTexture *t, const RStuffs *all, bool *used, RStuffs *own, RSpan *at, Text *why) {
    *own = (RStuffs){0};
    for (size_t i = 0; i < all->n; i++) {
        JsonOut name = json_out(m, false);
        json_say_n(&name, AT(*all, i).name.p, AT(*all, i).name.n);
        if (!memmem(text->to.p, text->to.n, name.to.p, name.to.n)) continue;
        used[i] = true;
        PUSH(m, *own, AT(*all, i));
    }
    if (!t) return true;
    own_lists(m, t);
    // The nap of a painted cloth is of its paint's colour: grey, it lay on velvet as a film of dust.
    for (size_t i = 0; i < own->n; i++) {
        RStuff *s = &AT(*own, i);
        if (!(s->sheen > 0.) || s->color.is || s->sheen_color.is) continue;
        const RTextMat *x = mat_of(t, s->name);
        for (size_t k = 0; x && k < x->b.layers.n; k++) {
            const RPaint *c = AT(x->b.layers, k).color;
            if (!c) continue;
            D3 of = c->is == PAINT_ONE ? c->one : c->is == PAINT_RAMP ? AT(c->ramp.b, c->ramp.b.n / 2) : stuff_scan_plain(&c->scan);
            s->sheen_color = (RD3Opt){true, d3(stuff_nap(of.c[0]), stuff_nap(of.c[1]), stuff_nap(of.c[2]))};
            break;
        }
    }
    for (size_t i = 0; i < own->n; i++) if (burns(&AT(*own, i)) && !mat_of(t, AT(*own, i).name)) alight(m, t, &AT(*own, i));
    for (size_t i = 0; i < own->n; i++) if (!fit(m, t, &AT(*own, i), at, why)) return false;
    return true;
}
bool stuff_settle(Mem *m, RRecipe *r, const RStuffs *all, const StuffHelp *h, RSpan *at, Text *why) {
    size_t cap = 0;
    bool *used = mem_grow(m, NULL, &cap, all->n ? all->n : 1, sizeof *used);
    RTexts known = {0};
    for (size_t i = 0; i < r->assets.n; i++) {
        RAssetRecipe *a = &AT(r->assets, i);
        for (size_t k = 0; k < a->parts.n; k++) PUSH(m, known, AT(a->parts, k).mat);
        JsonOut text = json_out(m, false);
        recipe_json(&text, recipe_way_RAssetRecipe(), a);
        RStuffs own;
        if (!give(m, &text, a->texture, all, used, &own, at, why)) return false;
        a->stuffs = own;
    }
    for (size_t i = 0; i < r->figures.n; i++) {
        RFigureRecipe *f = &AT(r->figures, i);
        for (size_t k = 0; k < f->parts.n; k++) PUSH(m, known, AT(f->parts, k).part.mat);
        for (size_t k = 0; k < f->hung.n; k++) PUSH(m, known, AT(f->hung, k).mat);
        JsonOut text = json_out(m, false);
        recipe_json(&text, recipe_way_RFigureRecipe(), f);
        // What its chains are of is not in its text.
        JsonOut more = json_out(m, false);
        json_open(&more, '[');
        for (size_t k = 0; k < f->hung.n; k++) json_say_n(&more, AT(f->hung, k).mat.p, AT(f->hung, k).mat.n);
        json_close(&more, ']');
        bytes_put(m, &text.to, more.to.p, more.to.n);
        RStuffs own;
        if (!give(m, &text, f->texture, all, used, &own, at, why)) return false;
        f->stuffs = own;
        // A wing's skin is thin: light behind it shows in it, unless something else is said of it.
        bool said = false;
        for (size_t k = 0; k < f->stuffs.n; k++) said |= recipe_is(AT(f->stuffs, k).name, "Membrane");
        if (f->beast && h->winged(h->of, f->beast) && !said) {
            RStuff web;
            stuff_like(T("leaf"), &web);
            web.name = T("Membrane");
            web.rough = (RRealOpt){true, 0.55};
            RSpan there;
            Text not;
            // In a set with others, as told, it is as they are.
            if (!f->texture || fit(m, f->texture, &web, &there, &not)) PUSH(m, f->stuffs, web);
        }
        // A chain hangs apart and is not in the pictures: it is of the gold the rest of her gold is painted as.
        for (size_t k = 0; k < f->hung.n; k++) {
            Text mat = AT(f->hung, k).mat;
            bool there = false;
            for (size_t j = 0; j < f->stuffs.n; j++) there |= recipe_alike(AT(f->stuffs, j).name, mat);
            const RTextMat *x = there || !f->texture ? NULL : mat_of(f->texture, mat);
            RStuff plain;
            if (x && stuff_plainly(mat, &x->b, &plain)) PUSH(m, f->stuffs, plain);
        }
    }
    for (size_t i = 0; i < all->n; i++) if (!used[i]) {
        const RStuff *s = &AT(*all, i);
        size_t n = 0;
        const char *near = h->near(h->of, s->name, known.p, known.n, &n);
        Text name = recipe_debug(m, recipe_way_Text(), &s->name), other = {near, n};
        // As it was written: a cover's and water's are laid here by calls of their own.
        Text call = T("material(");
        for (size_t k = 0; k < r->covers.n; k++) if (recipe_alike(AT(r->covers, k).name, s->name)) call = T("tex.cover(");
        for (size_t k = 0; k < r->waters.n; k++) if (recipe_alike(AT(r->waters, k).name, s->name)) call = T("tex.water(");
        RWarning w = {.at = s->span, .message = JOIN(call, name, T(") is of nothing this recipe makes"))};
        w.fix = near ? JOIN(call, recipe_debug(m, recipe_way_Text(), &other), T(", ..)")) : T("give a part mat= that name, or leave it out");
        PUSH(m, r->warnings, w);
    }
    return true;
}
