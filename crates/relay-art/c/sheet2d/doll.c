// A paper doll's layers: what a figure of a recipe has on, one by one, and which of them lies on which. The pictures are moves.c's, which
// draws the same figure in the same pose with all but one left off (`without` of c/ask), so that they fit to the pixel. See set.h.
#include "sheet2d/in.h"

typedef struct { const char *name; DeckNames of; } Layer_;
LIST(Layer_, Layers_);

static bool text_is(Text t, const char *w) { return t.n == strlen(w) && !memcmp(t.p, w, t.n); }
/// What a body is of itself.
static bool of_body(const RFigureRecipe *f, Text mat) {
    static const char *const BODY[] = {"Skin", "Head", "Hoof", "Mouth", "Eye", "Eyes", "Teeth", "Tongue", "Hair", "Brows", "Lashes", "Beard", "Nails"};
    for (size_t i = 0; i < sizeof BODY / sizeof *BODY; i++) if (text_is(mat, SPOT(BODY, i))) return true;
    return f->eyes.is && f->eyes.v.n == mat.n && !memcmp(f->eyes.v.p, mat.p, mat.n);
}
/// `name` is told of what is called `of`; the two sides of a pair are one.
static void worn(Mem *m, Layers_ *all, const char *name, const char *of) {
    size_t i = 0, n = strlen(name);
    if (n > 2 && name[n - 2] == '_' && (name[n - 1] == 'l' || name[n - 1] == 'r')) name = ask_say(m, "%.*s", (int)(n - 2), name);
    while (i < all->n && strcmp(all->p[i].name, name)) i++;
    if (i == all->n) PUSH(m, *all, ((Layer_){.name = name}));
    for (size_t k = 0; k < all->p[i].of.n; k++) if (!strcmp(all->p[i].of.p[k], of)) return;
    PUSH(m, all->p[i].of, of);
}
/// Armour has a plate for each finger: it is put on by the piece, as a game has slots for it.
static const char *slot(const char *plate) {
    static const char *const OF[][2] = {{"gorget", "Torso"}, {"breastplate", "Torso"}, {"backplate", "Torso"}, {"plackart", "Torso"}, {"faulds", "Torso"}, {"belt", "Torso"}, {"tasset", "Torso"}, {"rerebrace", "Arms"}, {"vambrace", "Arms"},
        {"couter", "Arms"}, {"pauldron", "Arms"}, {"gauntlet", "Hands"}, {"fingers", "Hands"}, {"cuisse", "Legs"}, {"greave", "Legs"}, {"poleyn", "Legs"}, {"sabaton", "Feet"}, {"helm", "Helm"}, {"mask", "Helm"}, {"visor", "Helm"}, {"bevor", "Helm"}};
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) if (!strncmp(plate, SPOT(OF, i)[0], strlen(SPOT(OF, i)[0]))) return SPOT(OF, i)[1];
    return plate;
}
static const char *said(Mem *m, Text t) { return ask_say(m, "%.*s", (int)t.n, t.p); }
/// What it has on by its recipe, in the order it was put on.
static Layers_ all_on(Mem *m, const RFigureRecipe *f) {
    Layers_ o = {0};
    for (size_t i = 0; i < f->shoes.n; i++) for (int k = 0; k < 2; k++) worn(m, &o, said(m, f->shoes.p[i].mat), ask_say(m, "%s_%c", said(m, f->shoes.p[i].kind), k ? 'r' : 'l'));
    for (size_t i = 0; i < f->gloves.n; i++) for (int k = 0; k < 2; k++) worn(m, &o, said(m, f->gloves.p[i].mat), ask_say(m, "%s_%c", said(m, f->gloves.p[i].kind), k ? 'r' : 'l'));
    for (size_t i = 0; i < f->clothes.n; i++) if (!of_body(f, f->clothes.p[i].mat)) worn(m, &o, said(m, f->clothes.p[i].mat), said(m, f->clothes.p[i].mat));
    for (size_t i = 0; i < f->parts.n; i++) if (!of_body(f, f->parts.p[i].part.mat)) worn(m, &o, said(m, f->parts.p[i].part.mat), said(m, f->parts.p[i].part.mat));
    for (size_t i = 0; i < f->plates.n; i++) { const char *is = said(m, f->plates.p[i].name); worn(m, &o, f->plates.p[i].helm.is ? "Helm" : slot(is), is); }
    for (size_t i = 0; i < f->panels.n; i++) worn(m, &o, said(m, f->panels.p[i].name), said(m, f->panels.p[i].name));
    return o;
}
/// What was asked for, each by a name of what it has on: one that is a layer is all there is of that.
static bool chosen(DeckJob *j, const Layers_ *has, const char *figure, const Json *said_, Layers_ *out) {
    Mem *m = j->m;
    for (size_t i = 0; i < said_->n; i++) {
        const bool plain = said_->kind == JSON_LIST;
        const Json *of = plain ? &said_->list[i] : &said_->pairs[i].is;
        Layer_ l = {.name = plain ? ask_say(m, "%.*s", (int)of->n, of->text) : ask_say(m, "%.*s", (int)said_->pairs[i].len, said_->pairs[i].key)};
        for (size_t k = 0; k < (of->kind == JSON_LIST ? of->n : 1); k++) {
            const Json *one = of->kind == JSON_LIST ? &of->list[k] : of;
            const char *name = ask_say(m, "%.*s", (int)one->n, one->text);
            size_t q = 0;
            while (q < has->n && strcmp(has->p[q].name, name)) q++;
            if (q < has->n) { for (size_t z = 0; z < has->p[q].of.n; z++) PUSH(m, l.of, has->p[q].of.p[z]); continue; }
            // One piece of what is put on together, on one side or both.
            bool any = false;
            const size_t len = strlen(name);
            for (q = 0; q < has->n; q++) for (size_t z = 0; z < has->p[q].of.n; z++) { const char *is = has->p[q].of.p[z]; if (!strncmp(is, name, len) && (!is[len] || !strcmp(is + len, "_l") || !strcmp(is + len, "_r"))) { PUSH(m, l.of, is); any = true; } }
            if (any) continue;
            const char *all = NULL;
            for (size_t z = 0; z < has->n; z++) all = all ? ask_say(m, "%s, %s", all, has->p[z].name) : has->p[z].name;
            return deck_set_failed(j, ask_say(m, "set `layers`: %s has nothing on that is called %s; it has %s", figure, name, all ? all : "nothing"));
        }
        PUSH(m, *out, l);
    }
    return true;
}
DeckThings deck_set_worn(DeckJob *j, const DeckThings *figures) {
    Mem *m = j->m;
    DeckThings out = {0};
    DeckNames names = {0};
    for (size_t i = 0; i < figures->n; i++) {
        const DeckThing *t = &figures->p[i];
        const Json *of = t->is->kind == JSON_OBJECT ? json_get(t->is, "of") : t->is, *figure = json_get(t->is, "figure");
        const bool other = of->kind == JSON_TEXT && of->n > 5 && !memcmp(of->text + of->n - 5, ".star", 5);
        const Json *name = other ? figure : of;
        const RRecipe *r = deck_set_recipe(j, other ? ask_say(m, "%.*s", (int)of->n, of->text) : j->rel);
        const RFigureRecipe *f = NULL;
        for (size_t k = 0; r && name->kind == JSON_TEXT && k < r->figures.n; k++) if (r->figures.p[k].name.n == name->n && !memcmp(r->figures.p[k].name.p, name->text, name->n)) f = &r->figures.p[k];
        if (!f) { deck_set_failed(j, ask_say(m, "a doll is a figure of a recipe and what it has on, and %s is none: of=\"SK_Hero\"", t->name)); return (DeckThings){0}; }
        const Layers_ has = all_on(m, f);
        Layers_ is = {0};
        if (!j->a->layers) is = has; else if (!chosen(j, &has, t->name, j->a->layers, &is)) return (DeckThings){0};
        if (!is.n) { deck_set_failed(j, ask_say(m, "%s has nothing on: a doll's layers are what is put on it with f.add(cloth.wear(..)), f.shoes(..), f.armor(..)", t->name)); return (DeckThings){0}; }
        if (is.n > 24) { deck_set_failed(j, ask_say(m, "%s would have %zu layers: say `layers`, up to 24, several things in one as {\"Armour\": [\"%s\", \"%s\"]}", t->name, is.n, is.p[0].name, is.p[1].name)); return (DeckThings){0}; }
        // The body is what is left with every layer off; what is no layer stays on it.
        for (size_t k = 0; k < is.n + 2; k++) {
            DeckThing one = *t;
            Doc *d = deck_set_thing(m, t), *off = stuff_doc_list(m);
            for (size_t q = 0; q < is.n && k != 1; q++) if (k < 2 || q != k - 2) for (size_t z = 0; z < is.p[q].of.n; z++) stuff_doc_add(m, off, stuff_doc_text(m, is.p[q].of.p[z]));
            stuff_doc_set(m, d, "without", off);
            one.is = deck_set_written(m, d);
            one.part = k == 0 ? DOLL_BODY : k == 1 ? DOLL_ALL : DOLL_LAYER;
            one.name = k == 0 ? "Body" : k == 1 ? ask_say(m, "%s_all", t->name) : is.p[k - 2].name;
            // The same of a second figure is another piece for the same place.
            bool had = false;
            for (size_t q = 0; q < names.n; q++) had |= !strcmp(names.p[q], one.name);
            if (had) one.name = ask_say(m, "%s_%s", t->name, one.name);
            PUSH(m, names, one.name);
            PUSH(m, out, one);
        }
    }
    return out;
}

// ---- which lies on which
DollOrder deck_doll_order(Mem *m, const DeckThings *all) {
    DollOrder o = {0};
    for (size_t i = 0; i < all->n; i++) if (all->p[i].part == DOLL_LAYER) PUSH(m, o.names, all->p[i].name);
    SIZED(m, o.over, o.names.n * o.names.n);
    FILL(o.over, 0.f);
    return o;
}
/// That one is there and not seen tells of who lies on whom.
static bool hidden(uint8_t is) { return is == 1 || is == 3; }
void deck_doll_counts(DollOrder *o, const DollSeens *on, size_t from) {
    const size_t n = o->names.n;
    for (size_t i = 0; i < on->p[0].n; i++) for (size_t a = 0; a < on->n; a++) {
        if (AT(on->p[a], i) != 2) continue;
        o->seen++;
        for (size_t b = 0; b < on->n; b++) AT(o->over, (from + a) * n + from + b) += hidden(AT(on->p[b], i)) ? 1.f : 0.f;
    }
}
Flags deck_doll_inside(Mem *m, const DollSeens *on, size_t x) {
    const DollSeen *own = &AT(*on, x);
    Flags out = {0};
    SIZED(m, out, own->n);
    FILL(out, false);
    for (size_t y = 0; y < on->n; y++) {
        const DollSeen *other = &on->p[y];
        float over = 0.f, under = 0.f;
        for (size_t i = 0; y != x && i < own->n; i++) over += own->p[i] == 2 && hidden(AT(*other, i)) ? 1.f : 0.f, under += AT(*other, i) == 2 && hidden(own->p[i]) ? 1.f : 0.f;
        for (size_t i = 0; over > under && i < own->n; i++) out.p[i] |= own->p[i] == 3 && other->p[i] == 2;
    }
    return out;
}
void deck_doll_ordered(DeckJob *j, const DollOrder *o) {
    Mem *m = j->m;
    const size_t n = o->names.n;
    Ids order = {0};
    // Each in its turn is the one that lies on fewest of those that are left.
    Flags put = {0};
    SIZED(m, put, n);
    FILL(put, false);
    for (size_t k = 0; k < n; k++) {
        size_t best = n;
        float least_ = FLT_MAX;
        for (size_t a = 0; a < n; a++) {
            if (put.p[a]) continue;
            float over = 0.f;
            for (size_t b = 0; b < n; b++) if (b != a && !put.p[b]) over += mostf(AT(o->over, a * n + b) - AT(o->over, b * n + a), 0.f);
            if (over < least_) least_ = over, best = a;
        }
        PUSH(m, order, (uint32_t)best);
        AT(put, best) = true;
    }
    // And any one goes to where fewest pixels are wrong, as long as that makes them fewer.
    for (bool better = true; better;) {
        better = false;
        for (size_t from = 0; from < n && !better; from++) for (size_t to = 0; to < n && !better; to++) {
            const size_t a = order.p[from];
            float less = 0.f;
            for (size_t k = from + 1; k <= to; k++) less += AT(o->over, order.p[k] * n + a) - AT(o->over, a * n + order.p[k]);
            for (size_t k = to; k < from; k++) less += AT(o->over, a * n + order.p[k]) - AT(o->over, order.p[k] * n + a);
            // Going up it is laid over those between, of which each is then hidden where it is seen now; down, the other way round.
            if (less >= -.5f) continue;
            for (size_t k = from; k < to; k++) order.p[k] = order.p[k + 1];
            for (size_t k = from; k > to; k--) order.p[k] = order.p[k - 1];
            order.p[to] = (uint32_t)a;
            better = true;
        }
    }
    DeckClips clips = {0};
    Doc *l = stuff_doc_list(m);
    stuff_doc_add(m, l, stuff_doc_text(m, "Body"));
    for (size_t k = 0; k <= n; k++) {
        const char *name = k ? o->names.p[order.p[k - 1]] : "Body";
        const size_t len = strlen(name);
        if (k) stuff_doc_add(m, l, stuff_doc_text(m, name));
        for (size_t i = 0; i < j->told.clips.n; i++) { const char *c = j->told.clips.p[i].name; if (!strncmp(c, name, len) && (!c[len] || c[len] == '-')) PUSH(m, clips, j->told.clips.p[i]); }
    }
    j->told.clips = clips;
    if (!j->told.more) j->told.more = stuff_doc_object(m);
    stuff_doc_set(m, j->told.more, "layers", l);
    // Two that are each before the other somewhere are right in no order.
    for (size_t a = 0; a < n; a++) for (size_t b = 0; b < a; b++) {
        size_t at = 0;
        while (order.p[at] != a && order.p[at] != b) at++;
        const size_t under = order.p[at], top = under == a ? b : a;
        const float wrong = AT(o->over, under * n + top), share_ = wrong / mostf((float)o->seen, 1.f);
        if (share_ > .01f) deck_set_note(j, &j->findings, ask_say(m, "%s lies on %s, but %s is before it in %.0f %% of what is seen of all layers, where the doll will look wrong: put both in one layer, layers={\"Outfit\": [\"%s\", \"%s\"]}", o->names.p[top], o->names.p[under], o->names.p[under], 100. * (double)share_, o->names.p[under], o->names.p[top]));
    }
}
