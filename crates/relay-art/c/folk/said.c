// What a recipe says of a crowd: `folk.piece()`, `folk.kind()` and `folk.crowd()`. The people are thrown here, by rules, and put into the recipe as
// figures of it; what they look like is made when one of them is asked for (make.c).
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "call/figure.h"
#include "folk/folk.h"
#include "other/blake3/blake3.h"

const char *const folk_READY[3] = {"village", "city", "army"};
static const char READY_TEXT[] = {
#embed "ready.star" suffix(, 0)
};
const FolkSaid *folk_of(const RFigureRecipe *r, const FolkPerson **one) {
    const FolkSaid *f = r->folk ? r->folk->of.made : NULL;
    if (f && one) *one = &AT(f->people, r->folk->index);
    return f;
}

// ---- where people come from: how light their skin is, words for their faces, and their hair
typedef struct { const char *name, *face, *tones[4], *hairs[7]; } Folk_;
static const Folk_ FROM[] = {
    {"european", "european", {"#dbb096", "#cf9f82", "#c08e6e", "#e2bba6"}, {"#2a1c13", "#3b281a", "#5a3d26", "#7a5636", "#a07a4c", "#8a4726", "#16110e"}},
    {"african", "african", {"#6f4a35", "#52341f", "#8a5d42", "#3f271a"}, {"#0f0c0a", "#15100d"}},
    {"asian", "east asian", {"#d2a583", "#c4946f", "#dbb394"}, {"#100d0c", "#1a1411", "#241912"}},
    {"indian", "south asian", {"#9a6c4b", "#7d5337", "#b28259"}, {"#100c0a", "#1a120d"}},
    {"arab", "middle eastern", {"#b98a66", "#a87854", "#c99c78"}, {"#14100d", "#231812", "#33231a"}}};
static const char *const FROMS[] = {"european", "african", "asian", "indian", "arab"};
static const char *const EYES[] = {"#4a3320", "#33241a", "#5a4a2c", "#5d6b4a", "#5f7686", "#6f8796"};
typedef struct { const char *name; FolkSpan masc, muscle, weight, age, height; const char *gaits[5]; } Usual;
static const Usual KINDS[] = {
    {"man", {.82, 1.}, {.32, .72}, {.22, .85}, {20., 55.}, {1.66, 1.90}, {"", "proud", "heavy", "cocky", "tired"}},
    {"woman", {0., .14}, {.3, .55}, {.2, .8}, {19., 52.}, {1.55, 1.76}, {"", "elegant", "happy", "proud", "tired"}},
    {"old man", {.8, 1.}, {.25, .5}, {.2, .9}, {62., 82.}, {1.60, 1.80}, {"old", "heavy", "tired"}},
    {"old woman", {0., .15}, {.25, .45}, {.25, .9}, {62., 82.}, {1.48, 1.66}, {"old", "tired"}},
    {"boy", {.45, .55}, {.35, .5}, {.3, .6}, {7., 13.}, {0., 0.}, {"happy", ""}},
    {"girl", {.2, .35}, {.35, .5}, {.3, .6}, {7., 13.}, {0., 0.}, {"happy", ""}},
    {"soldier", {.86, 1.}, {.5, .8}, {.28, .6}, {20., 42.}, {1.70, 1.90}, {"proud", "", "wary"}}};
static const char *const KIND_NAMES[] = {"man", "woman", "old man", "old woman", "boy", "girl", "soldier"};
static D3 hex(const char *h) { D3 o = {{0}}; if (!call_hex(recipe_words(h), &o)) give_up("a colour of a crowd's own that is none"); return o; }
static bool usual(Star *s, Text name, FolkKind *out) {
    for (size_t i = 0; i < COUNT(KINDS); i++) if (recipe_is(name, KINDS[i].name)) {
        const Usual *u = &KINDS[i];
        *out = (FolkKind){.name = name, .like = recipe_words(u->name), .share = 1., .masc = u->masc, .muscle = u->muscle, .weight = u->weight, .age = u->age, .height = u->height};
        for (size_t k = 0; k < COUNT(u->gaits) && u->gaits[k]; k++) ADD(out->gaits, recipe_words(u->gaits[k]));
        return true;
    }
    return false;
}

// ---- the things folk.piece() and folk.kind() give
static Text show_piece(Star *s, Val v) { return SAY("folk.piece(\"%.*s\")", TX(((const FolkPiece *)v.host->of)->name)); }
static Text show_kind(Star *s, Val v) { return SAY("folk.kind(\"%.*s\")", TX(((const FolkKind *)v.host->of)->name)); }
static const HostType PIECE = {.name = "piece", .show = show_piece}, KIND = {.name = "kind", .show = show_kind};

static D3s colors(Star *s, Val v, const char *what) {
    D3s o = {0}; const Val *p; size_t n = 0;
    if (is_text(v)) { const D3 c = call_color(s, v, what); ADD(o, c); return o; }
    if (star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) { const D3 c = call_color(s, p[i], what); ADD(o, c); }
    return o;
}
/// What `Figure` does, for a figure nobody sees: a call of the recipe dresses it.
static bool dressed(Star *s, Val dress, Val on, FolkPiece *o) {
    RFigureRecipes *all = &store(s)->recipe.figures; const size_t at = all->n; const Text name = SAY("SK_Folk_%.*s", TX(o->name));
    Val words = star_dict(s), hand; const Val *p; size_t n = 0;
    if (given(on)) {
        if (on.kind != V_DICT) { star_fail(s, "folk.piece() `on` is what human() takes, as {\"masc\": .1, \"age\": 70}"); return false; }
        if (star_items(s, on, &p, &n)) for (size_t i = 0; i < n; i++) star_put(s, words, p[i], star_get(s, on, p[i]));
    }
#define USUAL(key, is) if (!given(star_get(s, words, star_text(s, T(key))))) star_put(s, words, star_text(s, T(key)), is)
    USUAL("tris", star_int(8000));
    USUAL("brows", star_bool(false));
#undef USUAL
    BOUND(b);
    if (!star_bind(s, &b, "human", call_HUMAN, 20, 0, star_tuple(s, NULL, 0), words)) return false;
    RFigureRecipe f = {.name = name, .span = here(s)}; RHumanRecipe h = {0};
    call_human(&b, &h);
    if (BAD) return false;
    if (h.weight > 1. || !recipe_is(h.kind, "human")) { star_fail(s, "folk.piece() is made on a person as people usually are: kind \"human\", weight= up to 1"); return false; }
    call_human_bones(s, &h, f.span, &f.bones);
    f.human = NEW(RHumanRecipe, h);
    ADD(*all, f);
    hand = star_host(s, &call_FIGURE, NEW(Handle, (Handle){at, name}));
    const Val done = star_call(s, dress, &hand, 1);
    if (BAD || wrong(done)) return false;
    if (all->n != at + 1) { star_fail(s, "folk.piece() %q: its function dresses the figure it is given and starts none of its own", o->name); return false; }
    f = AT(*all, at);
    all->n = at;
    if (f.clips.n || f.base || f.beast || f.sim) { star_fail(s, "folk.piece() %q: a piece is clothes, shoes, hair or a skin on the body it is given: no clips, no body of another kind", o->name); return false; }
    static const RFinish FINISH = {.ao = .1, .sharp = 60.};
    if (!f.done) f.done = NEW(RFinish, FINISH);
    if (f.done->lods.n) { RFinish d = *f.done; d.lods = (Reals){0}; f.done = NEW(RFinish, d); }
    // Nothing on it swings by bones of its own: those of a crowd are the same for all.
    for (size_t i = 0; i < f.parts.n; i++) f.parts.p[i].swing = (typeof(f.parts.p[i].swing)){0};
    o->on = NEW(RFigureRecipe, f);
    return true;
}
CALL(do_piece) {
    UNUSED_;
    OPTIONS(b, "folk.piece", 2, "name", "dress", "colors", "share", "who", "on");
    FolkPiece o = {.name = text(&b, "name", ""), .share = real(&b, "share", 1.), .who = call_names(&b, "who"), .span = here(s)}; const Val dress = got(&b, "dress"), tints = got(&b, "colors"); const Val *p; size_t n = 0;
    if (BAD) return WRONG_;
    if (!o.name.n) STOP("folk.piece() `name` is empty");
    if (!(o.share > 0.) || !(o.share <= 1000.)) STOP("folk.piece() `share` should be above zero, is %g", o.share);
    if (dress.kind != V_DEF && dress.kind != V_NATIVE && dress.kind != V_BOUND && dress.kind != V_PARTIAL) STOP("folk.piece() `dress` is a function that dresses the figure it is given: lambda f: f.add(cloth.wear(\"shirt\", on=f), \"Linen\")");
    if (!dressed(s, dress, got(&b, "on"), &o)) return WRONG_;
    const RFigureRecipe *f = o.on; bool head = false;
    for (size_t i = 0; f->texture && i < f->texture->mats.n; i++) head |= recipe_is(f->texture->mats.p[i].a, "Head");
    o.is = head ? FOLK_SKIN : !f->texture && f->grooms.n ? FOLK_HAIR : FOLK_WEAR;
    if (o.is == FOLK_WEAR) {
        if (!f->texture) STOP("folk.piece() %q does not say what it is of: f.texture({\"Linen\": tex.like(\"linen\")}) in its function; what is named there is the piece, all else only lies under it", o.name);
        for (size_t i = 0; i < f->texture->mats.n; i++) ADD(o.mats, f->texture->mats.p[i].a);
    }
    if (given(tints)) {
        if (o.is == FOLK_SKIN) STOP("folk.piece() %q is a skin: how light it is on each goes by where they are from, folk.kind(skin=)", o.name);
        if (tints.kind == V_DICT) {
            if (star_items(s, tints, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
                const Text mat = said(p[i]); bool is = false;
                for (size_t k = 0; k < o.mats.n; k++) is |= recipe_alike(o.mats.p[k], mat);
                if (!is) STOP("folk.piece() %q has no material %q to colour", o.name, mat);
                const D3s of = colors(s, star_get(s, tints, p[i]), "folk.piece() `colors`");
                ADD(o.tints, (FolkTint){mat, of});
            }
        } else { const D3s of = colors(s, tints, "folk.piece() `colors`"); ADD(o.tints, (FolkTint){{0}, of}); }
        for (size_t i = 0; i < o.tints.n; i++) if (!o.tints.p[i].of.n) STOP("folk.piece() %q: a list of colours with none in it", o.name);
    }
    return BAD ? WRONG_ : star_host(s, &PIECE, NEW(FolkPiece, o));
}
static FolkSpan span(Bound *b, const char *n, FolkSpan or, double least_, double most_) {
    Star *s = b->s; const Val v = got(b, n);
    if (BAD || !given(v)) return or;
    const D2 x = call_pair(s, v, call_what(b, n));
    if (!BAD && (!among(x.c[0], least_, most_) || !among(x.c[1], x.c[0], most_))) star_fail(s, "%s is from %g to %g, the least first: (%g, %g)", call_what(b, n), least_, most_, or.lo, or.hi);
    return (FolkSpan){x.c[0], x.c[1]};
}
CALL(do_kind) {
    UNUSED_;
    OPTIONS(b, "folk.kind", 1, "name", "like", "share", "masc", "muscle", "weight", "age", "height", "face", "gait", "skin", "hair", "eyes");
    const Text name = text(&b, "name", ""), like = text(&b, "like", ""); FolkKind o = {0};
    if (BAD) return WRONG_;
    if (!name.n) STOP("folk.kind() `name` is empty");
    if (!usual(s, like.n ? like : name, &o)) { if (like.n) STOP("folk.kind() `like` is one of %t, not %q", call_listed(s, KIND_NAMES, COUNT(KIND_NAMES)), like); usual(s, recipe_words("man"), &o); }
    o.name = name;
    o.share = real(&b, "share", 1.);
    o.masc = span(&b, "masc", o.masc, 0., 1.); o.muscle = span(&b, "muscle", o.muscle, 0., 1.); o.weight = span(&b, "weight", o.weight, 0., 1.);
    o.age = span(&b, "age", o.age, 5., 95.); o.height = span(&b, "height", o.height, 0.8, 2.3);
    o.face = call_names(&b, "face");
    if (has(&b, "gait")) o.gaits = call_names(&b, "gait");
    if (has(&b, "skin")) o.skins = colors(s, got(&b, "skin"), "folk.kind() `skin`");
    if (has(&b, "hair")) o.hairs = colors(s, got(&b, "hair"), "folk.kind() `hair`");
    if (has(&b, "eyes")) o.eyes = colors(s, got(&b, "eyes"), "folk.kind() `eyes`");
    for (size_t i = 0; i < o.gaits.n && !BAD; i++) if (o.gaits.p[i].n) WORD(o.gaits.p[i], manner_STYLES, "folk.kind() `gait`");
    if (!BAD && !(o.share > 0.)) star_fail(s, "folk.kind() `share` should be above zero, is %g", o.share);
    return BAD ? WRONG_ : star_host(s, &KIND, NEW(FolkKind, o));
}

// ---- a crowd: what is said of it
static uint32_t piece_at(Star *s, FolkSaid *o, const FolkPiece *p) {
    for (size_t i = 0; i < o->pieces.n; i++) if (o->pieces.p[i].on == p->on && (p->on || recipe_alike(o->pieces.p[i].name, p->name))) return (uint32_t)i;
    for (size_t i = 0; i < o->pieces.n; i++) if (recipe_alike(o->pieces.p[i].name, p->name)) { star_fail(s, "folk.crowd() has two pieces named %q: `never` and `who` go by those names", p->name); break; }
    ADD(o->pieces, *p);
    return (uint32_t)o->pieces.n - 1;
}
static void slot(Star *s, FolkSaid *o, FolkSlot x) {
    for (size_t i = 0; i < o->slots.n; i++) if (recipe_alike(o->slots.p[i].name, x.name)) { o->slots.p[i] = x; return; }
    ADD(o->slots, x);
}
/// A ready set is a recipe by itself, in the same words as anybody's: run by itself, and what it said of its crowd taken over.
static const FolkSaid *ready(Star *s, Text set) {
    const Text head = SAY("SET, NAME, GAITS = \"%.*s\", \"\", []\n", TX(set)); const size_t n = head.n + sizeof READY_TEXT - 1; char *whole_ = star_room(s, n + 1); CallStore *in = star_room(s, sizeof *in); CallWrong wrong_;
    copy(whole_, head.p, head.n);
    copy(whole_ + head.n, READY_TEXT, sizeof READY_TEXT);
    StarRules rules = star_rules();
    rules.file = "folk/ready.star";
    if (!call_eval(store(s)->m, &rules, whole_, n, store(s)->help, in, &wrong_)) { star_fail(s, "folk.crowd() \"%t\": line %i: %t", set, (int64_t)wrong_.at.line, wrong_.message); return NULL; }
    const FolkSaid *f = in->recipe.figures.n ? folk_of(&in->recipe.figures.p[0], NULL) : NULL;
    if (!f) give_up("a ready crowd that is none");
    return f;
}
static void wear_of(Star *s, FolkSaid *o, const FolkSaid *from, bool skins) {
    for (size_t i = 0; i < from->slots.n; i++) {
        const FolkSlot *x = &from->slots.p[i]; FolkSlot new_ = {.name = x->name};
        if (recipe_is(x->name, "skin") != skins) continue;
        for (size_t k = 0; k < x->of.n; k++) { const uint32_t at = x->of.p[k] == UINT32_MAX ? UINT32_MAX : piece_at(s, o, &AT(from->pieces, x->of.p[k])); ADD(new_.of, at); ADD(new_.shares, x->shares.p[k]); }
        slot(s, o, new_);
    }
    for (size_t i = 0; !skins && i < from->never.n; i++) ADD(o->never, from->never.p[i]);
}
static bool set_named(Star *s, Text t) {
    for (size_t i = 0; i < COUNT(folk_READY); i++) if (recipe_is(t, folk_READY[i])) return true;
    star_fail(s, "folk.crowd() `wear` has the ready sets %t, not %q", call_listed(s, folk_READY, COUNT(folk_READY)), t);
    return false;
}
static void worn(Star *s, FolkSaid *o, Val v, const FolkSaid **set) {
    const Val *p, *q, *l; size_t n = 0, two = 0, many = 0; static const char HOW[] = "folk.crowd() `wear` is \"village\", or slots from the skin out: [(\"shirt\", [piece, piece, None]), (\"coat\", [..])]";
    if (is_text(v)) { if (set_named(s, said(v)) && (*set = ready(s, said(v)))) wear_of(s, o, *set, false); return; }
    if (!star_a_list(s, v, "folk.crowd() `wear`", &p, &n)) return;
    for (size_t i = 0; i < n && !BAD; i++) {
        if (is_text(p[i])) { worn(s, o, p[i], set); continue; }
        if (p[i].kind != V_TUPLE && p[i].kind != V_LIST) { star_fail(s, "%s", HOW); return; }
        if (!star_a_list(s, p[i], "folk.crowd() `wear`", &q, &two)) return;
        if (two != 2 || !is_text(q[0])) { star_fail(s, "%s", HOW); return; }
        FolkSlot x = {.name = said(q[0])};
        if (held(q[1], &PIECE)) { l = &q[1]; many = 1; } else if (!star_a_list(s, q[1], "folk.crowd() `wear`", &l, &many)) return;
        for (size_t k = 0; k < many && !BAD; k++) {
            const FolkPiece *is = held(l[k], &PIECE); double none = 0.;
            if (is) { const uint32_t at = piece_at(s, o, is); ADD(x.of, at); ADD(x.shares, is->share); }
            else if (is_text(l[k])) { const uint32_t at = piece_at(s, o, &(FolkPiece){.name = said(l[k]), .share = 1., .span = here(s)}); ADD(x.of, at); ADD(x.shares, 1.); }        // nothing, with a name to say of it what it does not go with
            else if (l[k].kind == V_NONE || (numeric(l[k]) && (none = num(s, l[k], "folk.crowd()")) > 0.)) { ADD(x.of, UINT32_MAX); ADD(x.shares, l[k].kind == V_NONE ? 1. : none); }
            else star_fail(s, "folk.crowd() slot %q: a folk.piece(), None for nothing, a number: how often nothing, or a name for a nothing that `never` can speak of", x.name);
        }
        if (!BAD && !x.of.n) star_fail(s, "folk.crowd() slot %q has nothing in it", x.name);
        slot(s, o, x);
    }
}
static void whose(Star *s, FolkSaid *o, Val v) {
    const Val *p; size_t n = 0; const bool words = v.kind == V_DICT;
    if (is_text(v)) { FolkKind k; if (!usual(s, said(v), &k)) { star_fail(s, "folk.crowd() `who` has no kind %q; ready are %t", said(v), call_listed(s, KIND_NAMES, COUNT(KIND_NAMES))); return; } ADD(o->kinds, k); return; }
    if (!(words ? star_items(s, v, &p, &n) : star_a_list(s, v, "folk.crowd() `who`", &p, &n))) return;
    for (size_t i = 0; i < n && !BAD; i++) {
        const FolkKind *is = held(p[i], &KIND); FolkKind k = {0};
        if (is) k = *is;
        else if (!is_text(p[i])) { star_fail(s, "folk.crowd() `who` is {\"man\": 5, \"woman\": 5, \"boy\": 1}, or a list of folk.kind()"); return; }
        else if (!usual(s, said(p[i]), &k)) { const char *near = star_nearest(s, said(p[i]), KIND_NAMES, COUNT(KIND_NAMES)); if (near) star_fail(s, "folk.crowd() `who` has no kind %q; did you mean \"%s\"?", said(p[i]), near); else star_fail(s, "folk.crowd() `who` has no kind %q; ready are %t; folk.kind() makes others", said(p[i]), call_listed(s, KIND_NAMES, COUNT(KIND_NAMES))); return; }
        if (words) k.share = num(s, star_get(s, v, p[i]), "folk.crowd() `who`");
        if (!BAD && !(k.share >= 0.)) star_fail(s, "folk.crowd() `who`: a share is a number, 0 or more");
        ADD(o->kinds, k);
    }
}
/// Whether every name in it is a piece, a slot or a kind there is.
static void known(Star *s, const FolkSaid *o, Text t, const char *what) {
    const char **all = star_room(s, (o->pieces.n + o->kinds.n + 1) * sizeof *all); size_t n = 0;
    for (size_t i = 0; i < o->pieces.n; i++) if (recipe_alike(o->pieces.p[i].name, t)) return; else all[n++] = call_ended(s, o->pieces.p[i].name);
    for (size_t i = 0; i < o->kinds.n; i++) if (recipe_alike(o->kinds.p[i].name, t) || recipe_alike(o->kinds.p[i].like, t)) return; else all[n++] = call_ended(s, o->kinds.p[i].name);
    const char *near = star_nearest(s, t, all, n);
    if (near) star_fail(s, "folk.crowd() %s: there is no piece or kind %q; did you mean \"%s\"?", what, t, near); else star_fail(s, "folk.crowd() %s: there is no piece or kind %q; there are %t", what, t, call_listed(s, all, n));
}
static void nevers(Star *s, FolkSaid *o, Val v) {
    const Val *p, *q; size_t n = 0, many = 0;
    if (!star_a_list(s, v, "folk.crowd() `never`", &p, &n)) return;
    for (size_t i = 0; i < n && !BAD; i++) {
        RTexts x = {0};
        if (is_text(p[i])) { star_fail(s, "folk.crowd() `never` is a list of things that no one wears together: [(\"crown\", \"apron\"), (\"beard\", \"woman\")]"); return; }
        if (!star_a_list(s, p[i], "folk.crowd() `never`", &q, &many)) return;
        for (size_t k = 0; k < many && !BAD; k++) { if (!is_text(q[k])) { star_fail(s, "folk.crowd() `never` goes by names"); return; } known(s, o, said(q[k]), "`never`"); ADD(x, said(q[k])); }
        if (!BAD && x.n < 2) star_fail(s, "folk.crowd() `never`: two names or more that do not go together");
        ADD(o->never, x);
    }
}

// ---- who is who
typedef struct { uint32_t is; } Dice;
static double roll(Dice *d) { d->is = d->is * 1664525u + 1013904223u; uint32_t x = d->is; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return (double)(x >> 8) / 16777216.; }
static size_t pick(Dice *d, size_t n) { const size_t k = place(roll(d) * (double)n); return k < n ? k : n - 1; }
/// A middling number likelier than one at either end.
static double from_(Dice *d, FolkSpan x) { const double a = roll(d), b = roll(d); return x.lo + (x.hi - x.lo) * (a + b) / 2.; }
/// A smith who is like a man is one: he wears what a man may.
static bool of_kind(const FolkSaid *o, uint32_t kind, Text t) { const FolkKind *k = &AT(o->kinds, kind); return recipe_alike(k->name, t) || recipe_alike(k->like, t); }
static bool wears(const FolkSaid *o, const FolkPiece *p, uint32_t kind) { for (size_t i = 0; i < p->who.n; i++) if (of_kind(o, kind, p->who.p[i])) return true; return !p->who.n; }
static bool named(const FolkSaid *o, const FolkPerson *x, uint32_t more, Text t) {
    if (of_kind(o, x->kind, t) || (more != UINT32_MAX && recipe_alike(AT(o->pieces, more).name, t))) return true;
    for (size_t i = 0; i < x->on.n; i++) if (recipe_alike(AT(o->pieces, x->on.p[i].piece).name, t)) return true;
    return false;
}
/// Whether something said never to go together would, with one more piece on.
static bool goes(const FolkSaid *o, const FolkPerson *x, uint32_t more) {
    for (size_t i = 0; i < o->never.n; i++) {
        const RTexts *l = &o->never.p[i]; size_t is = 0; bool own = false;
        for (size_t k = 0; k < l->n; k++) { is += named(o, x, more, l->p[k]); own |= recipe_alike(AT(o->pieces, more).name, l->p[k]); }
        if (own && is >= 2) return false;
    }
    return true;
}
typedef struct { uint32_t *worn, *tints; } Used;                // how often each piece, and each of its first sixteen colours, was dealt
static double far3(D3 a, D3 b) { double x = 0.; for (int k = 0; k < 3; k++) { const double d = cbrt(a.c[k]) - cbrt(b.c[k]); x += d * d; } return sqrt(x); }
/// How alike two look: what one sees at once, the same piece in much the same colour.
static double alike(const FolkPerson *a, const FolkPerson *b) {
    double o = a->kind == b->kind ? 0.5 : 0.; const double of = (double)(a->on.n > b->on.n ? a->on.n : b->on.n) + 1.;
    for (size_t i = 0; i < a->on.n; i++) for (size_t k = 0; k < b->on.n; k++) if (a->on.p[i].piece == b->on.p[k].piece) {
        const D3s *x = &a->on.p[i].tints, *y = &b->on.p[k].tints;
        o += x->n && y->n ? 0.4 + 0.6 * most(0., 1. - far3(x->p[0], y->p[0]) / 0.25) : 1.;
    }
    return o / of;
}
static FolkPerson thrown(Star *s, const FolkSaid *o, uint32_t kind, const Used *used, Dice *d) {
    FolkPerson x = {.kind = kind, .skin = UINT32_MAX};
    for (size_t i = 0; i < o->slots.n; i++) {
        const FolkSlot *l = &o->slots.p[i]; double best = HUGE_VAL; uint32_t is = UINT32_MAX;
        for (size_t k = 0; k < l->of.n; k++) {
            const uint32_t p = l->of.p[k]; const double luck = roll(d); const uint32_t had = p == UINT32_MAX ? used->worn[o->pieces.n + i] : used->worn[p];
            if (p != UINT32_MAX && (!wears(o, &AT(o->pieces, p), kind) || !goes(o, &x, p))) continue;
            // The one that was dealt least beside what its share is, with some luck in it: so all are worn, and as often as they should be.
            const double at = ((double)had + 1.6 * luck) / l->shares.p[k];
            if (at < best) { best = at; is = p; }
        }
        if (is == UINT32_MAX) continue;
        const FolkPiece *p = &AT(o->pieces, is); FolkOn on = {.piece = is};
        if (p->is == FOLK_SKIN) { x.skin = is; continue; }
        for (size_t t = 0; t < p->tints.n; t++) {
            const D3s *of = &p->tints.p[t].of; size_t best_ = 0; double low = HUGE_VAL;
            for (size_t c = 0; c < of->n; c++) { const double at = (double)used->tints[is * 16 + c % 16] + 1.4 * roll(d); if (at < low) { low = at; best_ = c; } }
            // Two pieces of cloth dyed the same are never quite the same.
            D3 c = AT(*of, best_); const double light = 1. + 0.24 * (roll(d) - 0.5), warm = 0.08 * (roll(d) - 0.5);
            c = d3(least(c.c[0] * light * (1. + warm), 1.), least(c.c[1] * light, 1.), least(c.c[2] * light * (1. - warm), 1.));
            ADD(on.tints, c);
        }
        ADD(x.on, on);
    }
    return x;
}
static void somebody(Star *s, const FolkSaid *o, FolkPerson *x, const RTexts *people, uint32_t seed, Dice *d) {
    const FolkKind *k = &AT(o->kinds, x->kind); const size_t from = pick(d, people->n), tone = roll(d) < 0.5 ? 0 : 1; const Folk_ *f = &FROM[0]; Val words = star_dict(s); size_t n = 0;
    for (size_t i = 0; i < COUNT(FROM); i++) if (recipe_is(people->p[from], FROM[i].name)) f = &FROM[i];
#define PUT(key, v) star_put(s, words, star_text(s, T(key)), v)
    const double masc = from_(d, k->masc), muscle = from_(d, k->muscle), weight = from_(d, k->weight), age = from_(d, k->age);
    PUT("masc", star_num(masc)); PUT("muscle", star_num(muscle)); PUT("weight", star_num(weight)); PUT("age", star_num(age)); PUT("seed", star_int(seed)); PUT("tris", star_int(8000)); PUT("brows", star_bool(false));
    // Tall ones have longer legs, and nobody's head grows as he does.
    if (k->height.hi > 0. && age >= 18.) { const double h = from_(d, k->height), legs = 1. + 0.05 * (roll(d) - 0.5); PUT("height", star_num(h)); PUT("legs", star_num(legs)); }
    const double wide_ = 1. + 0.12 * (roll(d) - 0.5), hips = 1. + 0.12 * (roll(d) - 0.5);
    PUT("shoulders", star_num(wide_)); PUT("hips", star_num(hips));
    const char *more = k->face.n ? call_ended(s, k->face.p[pick(d, k->face.n)]) : "";
    PUT("face", star_text(s, SAY("%s%s%s", f->face, *more ? ", " : "", more)));
#undef PUT
    BOUND(b);
    RHumanRecipe h = {0};
    if (!star_bind(s, &b, "human", call_HUMAN, 20, 0, star_tuple(s, NULL, 0), words)) return;
    call_human(&b, &h);
    if (BAD) return;
    if (!call_guise_left(s, o->name)) call_guise_human(&b, &h);
    h.bare_brow = h.bare_lid = false;
    h.age = age;                                                       // a word for a face may have said another
    x->who = NEW(RHumanRecipe, h);
    if (k->skins.n) x->tone = k->skins.p[pick(d, k->skins.n)];
    else { while (n < COUNT(f->tones) && f->tones[n]) n++; const D3 a = hex(f->tones[pick(d, n)]), c = hex(f->tones[tone < n ? tone : 0]); const double t = 0.35 * roll(d); for (int i = 0; i < 3; i++) x->tone.c[i] = a.c[i] + (c.c[i] - a.c[i]) * t; }
    for (n = 0; n < COUNT(f->hairs) && f->hairs[n];) n++;
    x->hair = k->hairs.n ? k->hairs.p[pick(d, k->hairs.n)] : hex(f->hairs[pick(d, n)]);
    const bool light = f == &FROM[0]; const size_t eye = pick(d, light ? COUNT(EYES) : 2);
    x->eyes = k->eyes.n ? k->eyes.p[pick(d, k->eyes.n)] : hex(EYES[eye]);
    x->grey = within((age - 34. - 14. * roll(d)) / 30., 0., 1.);
    x->gait = k->gaits.n ? k->gaits.p[pick(d, k->gaits.n)] : (Text){0};
    // Short legs step quicker.
    x->pace = within(sqrt(1.75 / most(h.height, 0.8)), 0.85, 1.35) * (0.94 + 0.12 * roll(d));
}
/// So many of each kind as their shares are, the most cut short made good first.
static Ids dealt(Star *s, const FolkSaid *o, uint32_t many, Dice *d) {
    Ids all = {0}; double sum = 0.; size_t given_ = 0; double *left = star_room(s, (o->kinds.n + 1) * sizeof *left); uint32_t *n = star_room(s, (o->kinds.n + 1) * sizeof *n);
    for (size_t i = 0; i < o->kinds.n; i++) sum += o->kinds.p[i].share;
    if (!(sum > 0.)) { star_fail(s, "folk.crowd() `who`: shares that add up to nothing"); return all; }
    for (size_t i = 0; i < o->kinds.n; i++) { const double x = o->kinds.p[i].share / sum * (double)many; n[i] = (uint32_t)place(x); left[i] = x - (double)n[i]; given_ += n[i]; }
    for (; given_ < many; given_++) { size_t best = 0; for (size_t i = 1; i < o->kinds.n; i++) if (left[i] > left[best]) best = i; n[best]++; left[best] -= 1.; }
    for (uint32_t i = 0; i < o->kinds.n; i++) for (uint32_t k = 0; k < n[i]; k++) ADD(all, i);
    for (size_t i = all.n; i > 1; i--) { const size_t k = pick(d, i); const uint32_t x = all.p[i - 1]; all.p[i - 1] = all.p[k]; all.p[k] = x; }
    return all;
}
static void peopled(Star *s, FolkSaid *o, uint32_t many, const RTexts *people) {
    Dice d = {o->seed * 7919u + 17u}; const Ids kinds = dealt(s, o, many, &d); Used used = {star_room(s, (o->pieces.n + o->slots.n + 1) * 4), star_room(s, (o->pieces.n * 16 + 16) * 4)};
    for (size_t i = 0; i < kinds.n && !BAD; i++) {
        FolkPerson best = {0}; double least_ = HUGE_VAL;
        for (int t = 0; t < 10; t++) {
            const FolkPerson x = thrown(s, o, kinds.p[i], &used, &d); double most_ = 0.;
            for (size_t k = 0; k < o->people.n; k++) { const double a = alike(&x, &o->people.p[k]); most_ += a * a * a * a * (i - k < 8 ? 1.5 : 1.); }
            if (most_ < least_) { least_ = most_; best = x; }
        }
        if (best.skin == UINT32_MAX) { star_fail(s, "folk.crowd(): no skin among its pieces is for the kind %q", AT(o->kinds, best.kind).name); return; }
        for (size_t k = 0, w = 0; k < o->slots.n; k++) {
            const FolkSlot *l = &o->slots.p[k]; bool any = false;
            for (; w < best.on.n && !any;) { bool in = false; for (size_t q = 0; q < l->of.n; q++) in |= l->of.p[q] == best.on.p[w].piece; if (!in) break; any = true; w++; }
            if (!any) used.worn[o->pieces.n + k]++;
        }
        for (size_t k = 0; k < best.on.n; k++) {
            const FolkOn *on = &best.on.p[k]; const FolkPiece *p = &o->pieces.p[on->piece];
            used.worn[on->piece]++;
            for (size_t t = 0; t < on->tints.n && t < 1; t++) { size_t near = 0; for (size_t c = 1; c < p->tints.p[t].of.n; c++) if (far3(p->tints.p[t].of.p[c], on->tints.p[t]) < far3(p->tints.p[t].of.p[near], on->tints.p[t])) near = c; used.tints[on->piece * 16 + near % 16]++; }
        }
        somebody(s, o, &best, people, (o->seed * 1000u + (uint32_t)i + 1u) % 4096u, &d);
        ADD(o->people, best);
    }
}
/// More to wear for each kind there is, of what somebody in the crowd wears: no piece is made for this alone.
static void spared(Star *s, FolkSaid *o) {
    enum { EACH = 4, TRIES = 200 };
    Dice d = {o->seed * 6151u + 29u}; const Used none = {star_room(s, (o->pieces.n + o->slots.n + 1) * 4), star_room(s, (o->pieces.n * 16 + 16) * 4)}; bool *made_ = star_room(s, o->pieces.n + 1);
    for (size_t i = 0; i < o->people.n; i++) for (size_t k = 0; k < o->people.p[i].on.n; k++) made_[o->people.p[i].on.p[k].piece] = true;
    for (uint32_t kind = 0; kind < o->kinds.n; kind++) {
        bool is = false;
        for (size_t i = 0; i < o->people.n; i++) is |= o->people.p[i].kind == kind;
        for (int t = 0, had = 0; is && t < TRIES && had < EACH && !BAD; t++) {
            const FolkPerson x = thrown(s, o, kind, &none, &d); bool all = true;
            for (size_t k = 0; k < x.on.n; k++) all &= made_[x.on.p[k].piece];
            if (all) { ADD(o->spare, x); had++; }
        }
    }
}
/// The figure that the clips of all of them are taken from (walk.c): it walks and stands in each gait there is among them.
static void moving(Star *s, FolkSaid *o) {
    RTexts gaits = {0}; const char *list = "";
    for (size_t i = 0; i < o->people.n; i++) { bool had = false; for (size_t k = 0; k < gaits.n; k++) had |= recipe_alike(gaits.p[k], o->people.p[i].gait); if (!had) ADD(gaits, o->people.p[i].gait); }
    for (size_t i = 0; i < gaits.n; i++) list = call_say(s, "%s%s\"%.*s\"", list, i ? ", " : "", TX(gaits.p[i]));
    const Text t = SAY("SET, NAME, GAITS = \"\", \"SK_%.*s_Mover\", [%s]\n", TX(o->name), list); const size_t n = t.n + sizeof READY_TEXT - 1; char *whole_ = star_room(s, n + 1); CallStore *in = star_room(s, sizeof *in); CallWrong wrong_; StarRules rules = star_rules();
    copy(whole_, t.p, t.n);
    copy(whole_ + t.n, READY_TEXT, sizeof READY_TEXT);
    rules.file = "folk/ready.star";
    if (!call_eval(store(s)->m, &rules, whole_, n, store(s)->help, in, &wrong_)) { star_fail(s, "folk.crowd() moves: line %i: %t", (int64_t)wrong_.at.line, wrong_.message); return; }
    if (in->recipe.figures.n != 1) give_up("a crowd's moves are one figure");
    o->mover = NEW(RFigureRecipe, in->recipe.figures.p[0]);
}
CALL(do_crowd) {
    UNUSED_;
    OPTIONS(b, "folk.crowd", 1, "name", "many", "wear", "who", "never", "people", "seed", "tris", "size", "moves");
    FolkSaid *o = star_room(s, sizeof *o); const FolkSaid *set = NULL; const RSpan at = here(s); const uint32_t many = count(&b, "many", 50, 1); const Val wear = got(&b, "wear"), who = got(&b, "who"), never = got(&b, "never"); RTexts people = call_names(&b, "people");
    o->name = text(&b, "name", ""); o->seed = (uint32_t)within(real(&b, "seed", 1.), 0., 4e6); o->tris = (uint32_t)within(real(&b, "tris", 10000.), 0., 1e6); o->size = (uint32_t)within(real(&b, "size", 4096.), 0., 1e6);
    const bool moves = flag(&b, "moves", true);
    if (BAD) return WRONG_;
    if (o->name.n > 3 && !memcmp(o->name.p, "SK_", 3)) o->name = (Text){o->name.p + 3, o->name.n - 3};
    if (!o->name.n || call_no_name(o->name)) STOP("a crowd's name is one of files: letters, digits and _ (%q)", o->name);
    if (many > 500) STOP("folk.crowd() `many` is 500 at most: a game stands a hundred out of fifty, and nobody finds the same one twice");
    if (o->size != 1024 && o->size != 2048 && o->size != 4096) STOP("folk.crowd() `size` is 1024, 2048 or 4096: the one sheet of pictures they share");
    if (o->tris < 2000 || o->tris > 60000) STOP("folk.crowd() `tris` is 2000 to 60000, for one of them seen near");
    if (given(wear)) worn(s, o, wear, &set); else worn(s, o, star_text(s, T("village")), &set);
    if (BAD) return WRONG_;
    bool skins = false;
    for (size_t i = 0; i < o->pieces.n; i++) skins |= o->pieces.p[i].is == FOLK_SKIN && o->pieces.p[i].on;
    // What a recipe leaves out is the village's; a ready set itself says all of it, or it would be asked for within itself without an end.
    if (!set && (!skins || !given(who))) { set = ready(s, recipe_words("village")); if (!set) return WRONG_; }
    if (!skins) wear_of(s, o, set, true);
    if (given(who)) whose(s, o, who); else for (size_t i = 0; i < set->kinds.n; i++) ADD(o->kinds, set->kinds.p[i]);
    if (BAD) return WRONG_;
    if (given(never)) nevers(s, o, never);
    for (size_t i = 0; i < people.n && !BAD; i++) call_word(s, people.p[i], FROMS, COUNT(FROMS), "folk.crowd() `people`");
    if (!people.n) for (size_t i = 0; i < (recipe_is(is_text(wear) ? said(wear) : (Text){0}, "city") ? COUNT(FROMS) : 1); i++) ADD(people, recipe_words(FROMS[i]));
    if (!BAD) peopled(s, o, many, &people);
    if (!BAD) spared(s, o);
    if (BAD) return WRONG_;
    RFolkAll all = {.made = o}; RFigureRecipes *figures = &store(s)->recipe.figures; Val *names = star_room(s, (many + 1) * sizeof *names);
    if (moves) moving(s, o);
    // Until all is settled each crowd is known by where it stands among them (folk_taken gives it its key).
    const uint64_t here_ = figures->n;
    memcpy(all.key, &here_, sizeof here_);
    for (uint32_t i = 0; i < many && !BAD; i++) {
        RFigureRecipe f = {.name = SAY("SK_%.*s_%0*u", TX(o->name), many > 99 ? 3 : 2, i + 1), .span = at, .folk = NEW(RFolkOne, ((RFolkOne){all, i}))}; const FolkPerson *x = &o->people.p[i];
        if (call_taken(s, f.name)) STOP("%q was already started", f.name);
        call_human_bones(s, x->who, at, &f.bones);
        f.human = NEW(RHumanRecipe, *x->who);
        names[i] = star_text(s, f.name);
        ADD(*figures, f);
    }
    return BAD ? WRONG_ : star_list(s, names, many);
}
const Native folk_CALLS[] = {TAKES("piece", do_piece), TAKES("kind", do_kind), TAKES("crowd", do_crowd)};
const size_t folk_N_CALLS = COUNT(folk_CALLS);

// ---- settled with all else
/// Each crowd of the recipe once.
#define EVERY_CROWD(one_, r) for (size_t i_ = 0; i_ < (r)->figures.n; i_++) for (FolkSaid *one_ = (r)->figures.p[i_].folk && !(r)->figures.p[i_].folk->index ? (FolkSaid *)(uintptr_t)(r)->figures.p[i_].folk->of.made : NULL; one_; one_ = NULL)
void folk_lent(Star *s) {
    RRecipe *r = &store(s)->recipe; RFigureRecipes more = {0};
    EVERY_CROWD(o, r) { for (size_t k = 0; k < o->pieces.n; k++) if (o->pieces.p[k].on) ADD(more, *o->pieces.p[k].on); if (o->mover) ADD(more, *o->mover); }
    for (size_t i = 0; i < more.n; i++) ADD(r->figures, more.p[i]);
}
void folk_taken(Star *s) {
    RRecipe *r = &store(s)->recipe; size_t many = 0; Mem own;
    EVERY_CROWD(o, r) { for (size_t k = 0; k < o->pieces.n; k++) many += o->pieces.p[k].on != NULL; many += o->mover != NULL; }
    if (!many) return;
    size_t at = r->figures.n - many, first = at;
    r->figures.n = first;
    mem_open(&own);
    for (size_t i = 0; i < first; i++) {
        RFolkOne *f = r->figures.p[i].folk ? (RFolkOne *)(uintptr_t)r->figures.p[i].folk : NULL;
        if (!f || f->index) continue;
        FolkSaid *o = (FolkSaid *)(uintptr_t)f->of.made; Bytes b = {0}; blake3_hasher h;
        for (size_t k = 0; k < o->pieces.n; k++) {
            if (!o->pieces.p[k].on) continue;
            const RFigureRecipe *was = &r->figures.p[at++]; FolkPiece *p = &o->pieces.p[k];
            p->on = NEW(RFigureRecipe, *was);
            // All of a crowd is on one sheet, its eyes too: what gave them a picture of their own (call/settle.c) is taken off again.
            if (was->texture) {
                RTexture *t = NEW(RTexture, *was->texture); t->sets = (RTexSets){0};
                for (size_t i = 0; i < was->texture->sets.n; i++) if (!was->texture->sets.p[i].keep) ADD(t->sets, was->texture->sets.p[i]);
                if (t->sets.n < was->texture->sets.n) ((RFigureRecipe *)(uintptr_t)p->on)->texture = t;
            }
            recipe_say_whole(&own, &b, recipe_way_RFigureRecipe(), p->on);
            recipe_say_whole(&own, &b, recipe_way_RTexts(), &p->mats);
        }
        if (o->mover) { o->mover = NEW(RFigureRecipe, r->figures.p[at]); at++; recipe_say_whole(&own, &b, recipe_way_RFigureRecipe(), o->mover); }
        for (size_t k = 0; k < o->people.n; k++) {
            const FolkPerson *x = &o->people.p[k];
            recipe_say_whole(&own, &b, recipe_way_RHumanRecipe(), x->who);
            bytes_put(&own, &b, &x->skin, sizeof x->skin); bytes_put(&own, &b, &x->tone, sizeof x->tone); bytes_put(&own, &b, &x->eyes, sizeof x->eyes); bytes_put(&own, &b, &x->hair, sizeof x->hair); bytes_put(&own, &b, &x->grey, sizeof x->grey); bytes_put(&own, &b, &x->pace, sizeof x->pace); bytes_put(&own, &b, x->gait.p, x->gait.n);
            for (size_t q = 0; q < x->on.n; q++) { bytes_put(&own, &b, &x->on.p[q].piece, 4); bytes_put(&own, &b, x->on.p[q].tints.p, x->on.p[q].tints.n * sizeof(D3)); }
        }
        for (size_t k = 0; k < o->spare.n; k++) {
            const FolkPerson *x = &o->spare.p[k];
            bytes_put(&own, &b, &x->kind, sizeof x->kind);
            for (size_t q = 0; q < x->on.n; q++) { bytes_put(&own, &b, &x->on.p[q].piece, 4); bytes_put(&own, &b, x->on.p[q].tints.p, x->on.p[q].tints.n * sizeof(D3)); }
        }
        const uint32_t more[2] = {o->tris, o->size};
        bytes_put(&own, &b, more, sizeof more); bytes_put(&own, &b, o->name.p, o->name.n);
        uint8_t key[32];
        blake3_hasher_init(&h); blake3_hasher_update(&h, b.p, b.n); blake3_hasher_finalize(&h, key, 32);
        for (size_t k = i; k < first; k++) if (r->figures.p[k].folk && r->figures.p[k].folk->of.made == o) memcpy(((RFolkOne *)(uintptr_t)r->figures.p[k].folk)->of.key, key, 32);
    }
    mem_close(&own);
}
