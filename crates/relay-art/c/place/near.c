// What grows and lies on the ground before an eye by itself. A cover is a picture: seen from a man's height its turf is a sheet, whatever is
// painted on it. So where a place's land bears turf, short grass, leaves and stones are strewn close by, thick in some places and thin in
// others, fewer the farther off; `world.place(.., wild=0)` has none. src/place/near.rs.
#include "place/in.h"
#include "place/words.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

/// What its assets' names begin with.
static const char NAME[] = "SM_Near";
typedef struct { Star *s; Mem *m; RRecipe *r; } Near;
LIST(RPlaceItem, Items);
LIST(RPlaceRow, Rows);
typedef struct { RPlacePut put; Text mat; D3 size; } Step;
LIST(Step, Steps);
typedef struct { Text name, stone; } Ruined;
LIST(Ruined, Ruins);
#define COPY(m, list) ({ __typeof__((void)0, (list)) o_ = {0}; for (size_t i_ = 0; i_ < (list).n; i_++) PUSH(m, o_, (list).p[i_]); o_; })

// ---- words
static Text say(Near *n, const char *how, ...) __attribute__((format(printf, 2, 3)));
static Text say(Near *n, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    int long_ = vsnprintf(NULL, 0, how, a);
    va_end(a);
    char *p = star_room(n->s, (size_t)(long_ < 0 ? 0 : long_) + 1);
    if (long_ > 0) vsnprintf(p, (size_t)long_ + 1, how, b);
    va_end(b);
    return (Text){p, (size_t)(long_ < 0 ? 0 : long_)};
}
#define SAID(t) (int)(t).n, (t).p
/// A number in the fewest digits that read back as it.
static const char *num(Near *n, double x) {
    for (int k = 0; k < 340; k++) { Text t = say(n, "%.*f", k, x); if (strtod(t.p, NULL) == x) return t.p; }
    return "0";
}
/// The text with every `word` of it another.
static Text swap(Near *n, Text t, const char *word, Text with) {
    Bytes b = {0}; size_t w = strlen(word);
    for (;;) {
        const char *at = t.n ? memmem(t.p, t.n, word, w) : NULL;
        if (!at) break;
        bytes_put(n->m, &b, t.p, (size_t)(at - t.p));
        bytes_put(n->m, &b, with.p, with.n);
        t.n -= (size_t)(at - t.p) + w; t.p = at + w;
    }
    bytes_put(n->m, &b, t.p, t.n);
    return (Text){(const char *)b.p, b.n};
}
static Text bare(Text name) { while (place_starts(name, "SM_")) { name.p += 3; name.n -= 3; } return name; }

/// These words run as a recipe. False where it cannot be: the Rust goes on without it, but not where a help is left out (CALL_LATER).
static bool run(Near *n, Text words, RRecipe *out, Text *why) {
    CallStore said; CallWrong wrong = {0};
    StarRules rules = star_rules();
    rules.file = "near";
    if (call_eval(n->m, &rules, words.p, words.n, ((CallStore *)star_of(n->s))->help, &said, &wrong)) { *out = said.recipe; return true; }
    if (why) *why = wrong.message;
    if (wrong.message.n && memmem(wrong.message.p, wrong.message.n, CALL_LATER, strlen(CALL_LATER))) star_fail(n->s, "%t", wrong.message);
    return false;
}
/// The same for words that are a recipe always.
static bool ours(Near *n, Text words, RRecipe *out) { Text why = {0}; bool ok = run(n, words, out, &why); if (!ok) star_fail(n->s, "what a place has by itself could not be made: %t", why); return ok; }

// ---- what there is
static bool has(const RRecipe *r, Text name) { return place_asset(r, name) != NULL; }
static bool covered(const RRecipe *r, Text name) { for (size_t i = 0; i < r->covers.n; i++) if (recipe_alike(r->covers.p[i].name, name)) return true; return false; }
static bool in_texts(const RTexts *t, Text n) { for (size_t i = 0; i < t->n; i++) if (recipe_alike(t->p[i], n)) return true; return false; }
static bool in_shares(const RTextReals *t, Text n) { for (size_t i = 0; i < t->n; i++) if (recipe_alike(t->p[i].a, n)) return true; return false; }
RTexts stead_asks(Mem *m, const RPlace *p) {
    RTexts o = {0};
    PUSH(m, o, p->land);
    for (size_t i = 0; i < p->items.n; i++) {
        const RPlaceItem *t = &p->items.p[i];
        if (t->is == PLACE_ITEM_PUT) PUSH(m, o, t->put.mesh);
        else if (t->is == PLACE_ITEM_ROW) for (size_t k = 0; k < t->row.things.n; k++) PUSH(m, o, t->row.things.p[k]);
        else if (t->is == PLACE_ITEM_STREW) for (size_t k = 0; k < t->strew.things.n; k++) PUSH(m, o, t->strew.things.p[k].a);
        else if (t->is == PLACE_ITEM_TOWN) { const RTexts *all[4] = {&t->town.houses, &t->town.lamps, &t->town.trees, &t->town.signs}; for (int j = 0; j < 4; j++) for (size_t k = 0; k < all[j]->n; k++) PUSH(m, o, all[j]->p[k]); }
    }
    return o;
}
double stead_long(const RPlaceRow *r) {
    double o = -0.;
    for (size_t i = 0; i + 1 < r->line.n; i++) o += hypot(r->line.p[i + 1].c[0] - r->line.p[i].c[0], r->line.p[i + 1].c[1] - r->line.p[i].c[1]);
    return o;
}
static double apart(D2 a, D2 b) { return hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static bool houses(const RRecipe *r, const RPlaceRow *w) { for (size_t i = 0; i < w->things.n; i++) if (place_part(place_asset(r, w->things.p[i]), GROWN_KIND_HOUSE)) return true; return false; }
static D2 eye_at(const RPlace *p) { return p->eye ? p->eye->at : (D2){{0., 0.}}; }
static D2s puts_of(Near *n, const RPlace *p) { D2s o = {0}; for (size_t i = 0; i < p->items.n; i++) if (p->items.p[i].is == PLACE_ITEM_PUT) PUSH(n->m, o, p->items.p[i].put.at); return o; }
static bool any_within(const D2s *l, D2 q, double d) { for (size_t i = 0; i < l->n; i++) if (apart(l->p[i], q) < d) return true; return false; }
static bool of_kind(Text kind, const char *const *all, size_t many) { for (size_t i = 0; i < many; i++) if (recipe_is(kind, all[i])) return true; return false; }
/// The first tree of an asset that is higher than this.
static const RTree *tree_of(const RAssetRecipe *a, double over) {
    for (size_t i = 0; i < a->parts.n; i++) { const RGrownKind *k = place_kind(&a->parts.p[i], GROWN_KIND_TREE); if (k && k->tree.high > over) return &k->tree; }
    return NULL;
}
/// All of it told to be where `span` is, and added to the recipe.
static void lies(Near *n, RAssetRecipe a, RSpan span) {
    RParts parts = COPY(n->m, a.parts);
    for (size_t i = 0; i < parts.n; i++) parts.p[i].span = span;
    a.parts = parts;
    a.span = span;
    PUSH(n->m, n->r->assets, a);
}
static void add_all(Near *n, const RRecipe *own, RSpan span) { for (size_t i = 0; i < own->assets.n; i++) lies(n, own->assets.p[i], span); }
static void lay(Near *n, const char *name, const char *like, RSpan span) {
    const CallHelp *h = ((CallStore *)star_of(n->s))->help;
    if (h->cover) h->cover(n->s, recipe_words(name), recipe_words(like), span); else star_fail(n->s, "%s%s", CALL_LATER, "star_cover::plain");
}
static void put(Near *n, RPlacePut p) { PUSH(n->m, n->r->place->items, (RPlaceItem){.is = PLACE_ITEM_PUT, .put = p}); }
static RPlacePut plain_put(Text mesh, RPlaceHigh high, RSpan span) { return (RPlacePut){.mesh = mesh, .high = high, .kind = recipe_words(""), .props = {.kind = JSON_OBJECT}, .span = span}; }

// ---- a street
/// Where a long street turns: metres before it does, how long it must be, and by how many degrees.
static const double BEND[3] = {26., 60., 22.};
typedef struct { D2 a, way; double long_, round, wide; } Bend;
/// Where a place along the street comes to lie once it is bent, and by how much what stands there turns.
static D2 goes(const Bend *b, D2 q, double *turn) {
    double dx = q.c[0] - b->a.c[0], dy = q.c[1] - b->a.c[1], s = dx * b->way.c[0] + dy * b->way.c[1], l = dy * b->way.c[0] - dx * b->way.c[1];
    *turn = 0.;
    if (s <= BEND[0]) return q;
    double e = within((s - BEND[0]) / b->round, -1.4, 1.4), sn = sin(e), cs = cos(e);
    double to = BEND[0] + (b->round - l) * sn, off = b->round - (b->round - l) * cs;
    *turn = degrees(e);
    return (D2){{b->a.c[0] + b->way.c[0] * to - b->way.c[1] * off, b->a.c[1] + b->way.c[1] * to + b->way.c[0] * off}};
}
static bool beside(const Bend *b, D2 q) {
    double dx = q.c[0] - b->a.c[0], dy = q.c[1] - b->a.c[1];
    return fabs(dy * b->way.c[0] - dx * b->way.c[1]) < b->wide * 0.5 && dx * b->way.c[0] + dy * b->way.c[1] < b->long_ + 1.;
}
/// A street whose far end is seen from its near one is a corridor. A long one goes straight first, and then turns; whatever else lies along
/// it goes with it.
static void bends(Near *n) {
    RPlace *p = n->r->place;
    const RPlaceRow *w = NULL;
    for (size_t i = 0; i < p->items.n && !w; i++) {
        const RPlaceItem *t = &p->items.p[i];
        if (t->is == PLACE_ITEM_ROW && t->row.wide >= 4. && t->row.line.n == 2 && houses(n->r, &t->row) && stead_long(&t->row) >= BEND[1]) w = &t->row;
    }
    if (!w) return;
    double by = w->bend.is ? w->bend.v : BEND[2];
    if (by == 0.) return;
    D2 eye = eye_at(p), a = w->line.p[0], b = w->line.p[1];
    if (!(apart(a, eye) <= apart(b, eye))) { D2 c = a; a = b; b = c; }
    double long_ = apart(b, a);
    Bend to = {a, {{(b.c[0] - a.c[0]) / long_, (b.c[1] - a.c[1]) / long_}}, long_, (long_ - BEND[0]) / radians(by), w->wide};
    for (size_t i = 0; i < p->items.n; i++) {
        RPlaceItem *t = &p->items.p[i];
        double turn;
        if (t->is == PLACE_ITEM_PUT && beside(&to, t->put.at)) { t->put.at = goes(&to, t->put.at, &turn); t->put.rot.c[2] += turn; }
        if (t->is != PLACE_ITEM_ROW || t->row.line.n != 2 || !beside(&to, t->row.line.p[0]) || !beside(&to, t->row.line.p[1])) continue;
        D2 from = t->row.line.p[0], end = t->row.line.p[1];
        size_t many = place(most(ceil(apart(end, from) / 3.), 1.));
        D2s line = {0};
        for (size_t k = 0; k <= many; k++) {
            double u = (double)k / (double)many;
            D2 q = goes(&to, (D2){{from.c[0] + (end.c[0] - from.c[0]) * u, from.c[1] + (end.c[1] - from.c[1]) * u}}, &turn);
            PUSH(n->m, line, q);
        }
        t->row.line = line;
    }
}
static Text three(Near *n, double x) { return say(n, "%.3f", x); }
/// Every line begins where the row does, or so much farther on.
static D2s begun(Near *n, const D2s *of, double on) {
    D2s l = COPY(n->m, *of);
    while (on > 0.) {
        D2 a = l.p[0], b = l.p[1];
        double d = most(apart(b, a), 1e-9);
        if (on >= d && l.n > 2) { l.p++; l.n--; l.cap--; on -= d; continue; }
        double t = least(on / d, 0.5);
        l.p[0] = (D2){{a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t}};
        on = 0.;
    }
    return l;
}
/// The streets of a place are streets: whatever row of houses faces another over a width.
static void street(Near *n) {
    bends(n);
    RPlace *p = n->r->place;
    Rows rows = {0};
    for (size_t i = 0; i < p->items.n && rows.n < 4; i++) if (p->items.p[i].is == PLACE_ITEM_ROW && p->items.p[i].row.wide >= 4. && houses(n->r, &p->items.p[i].row)) PUSH(n->m, rows, p->items.p[i].row);
    D2 eye = eye_at(p);
    // Who set things out on the ground has furnished the street; signs and lamps over it have not.
    bool low = false;
    for (size_t i = 0; i < p->items.n; i++) { const RPlaceItem *t = &p->items.p[i]; low |= t->is == PLACE_ITEM_PUT && !(t->put.high.is == PLACE_HIGH_AT && t->put.high.at > 1.8); }
    D2s puts = puts_of(n, p);
    RAssetRecipes made = {0};
    Items items = {0};
    for (size_t k = 0; k < rows.n; k++) {
        const RPlaceRow *row = &rows.p[k];
        double walk = within(row->wide * 0.12, 0.45, 1.6);
        Text nth = say(n, "%zu", k + 1), t = swap(n, (Text){STREET, sizeof STREET - 1}, "NAME", nth);
        t = swap(n, t, "WALK", three(n, walk));
        t = swap(n, t, "WIDE", three(n, row->wide));
        t = swap(n, t, "INNER", three(n, row->wide - 2. * (walk + 0.18 + 0.33)));
        t = swap(n, t, "GOODS", three(n, row->wide - 1.9));
        RRecipe own;
        if (!ours(n, t, &own)) return;
        for (size_t i = 0; own.place && i < own.place->items.n; i++) {
            if (own.place->items.p[i].is != PLACE_ITEM_ROW) continue;
            RPlaceRow l = own.place->items.p[i].row;
            l.line = begun(n, &row->line, l.line.p[0].c[1]);
            l.span = row->span;
            // Ropes hang between two walls, and what stands by one is on the side that has it.
            if (i == 1 && !(row->sides.c[0] && row->sides.c[1])) continue;
            if (i != 1) l.sides = row->sides;
            if (i >= 2 && low) continue;
            PUSH(n->m, items, (RPlaceItem){.is = PLACE_ITEM_ROW, .row = l});
        }
        for (size_t i = 0; i < own.assets.n; i++) PUSH(n->m, made, own.assets.p[i]);
        // It ends at houses that stand across it, and not at the bare horizon, unless something was put there.
        size_t many = row->line.n;
        bool last = apart(row->line.p[many - 1], eye) >= apart(row->line.p[0], eye);
        D2 end = row->line.p[last ? many - 1 : 0], before = row->line.p[last ? many - 2 : 1];
        double l = most(apart(end, before), 1e-9), wx = (end.c[0] - before.c[0]) / l, wy = (end.c[1] - before.c[1]) / l;
        // A long one that bends has its gate there, and houses behind that.
        bool gate = many > 2 && stead_long(row) >= BEND[1];
        double on = row->wide * 0.9 + (gate ? 13. : 0.), side = row->wide / 2. + 9.;
        D2 mid = {{end.c[0] + wx * on, end.c[1] + wy * on}};
        if (any_within(&puts, mid, 22.)) continue;
        if (gate) {
            t = swap(n, swap(n, (Text){GATE, sizeof GATE - 1}, "NAME", nth), "LONG", three(n, row->wide + 5.));
            if (!ours(n, t, &own)) return;
            for (size_t i = 0; i < own.assets.n; i++) PUSH(n->m, made, own.assets.p[i]);
            RPlacePut q = plain_put(say(n, "SM_NearTownGate_%zu", k + 1), (RPlaceHigh){.is = PLACE_HIGH_ON, .on = {.sink = 0.05}}, row->span);
            q.at = (D2){{end.c[0] + wx * 1.5, end.c[1] + wy * 1.5}};
            q.rot = d3(0., 0., degrees(atan2(wy, wx)) - 90.);
            q.kind = recipe_words("Static");
            PUSH(n->m, items, (RPlaceItem){.is = PLACE_ITEM_PUT, .put = q});
        }
        RPlaceRow across = *row;
        across.line = (D2s){0};
        PUSH(n->m, across.line, (D2){{mid.c[0] - wy * side, mid.c[1] + wx * side}});
        PUSH(n->m, across.line, (D2){{mid.c[0] + wy * side, mid.c[1] - wx * side}});
        across.every = (RRealOpt){0}; across.gap = 0.; across.wide = 0.1; across.sides = (RBool2){{true, false}}; across.seed = row->seed + 17;
        PUSH(n->m, items, (RPlaceItem){.is = PLACE_ITEM_ROW, .row = across});
    }
    for (size_t i = 0; i < made.n; i++) {
        const RAssetRecipe *a = &made.p[i];
        bool used = false;
        for (size_t k = 0; k < items.n && !used; k++) used = items.p[k].is == PLACE_ITEM_ROW ? in_texts(&items.p[k].row.things, a->name) : recipe_alike(items.p[k].put.mesh, a->name);
        if (used && !recipe_is(a->name, "SM_NearGround") && !has(n->r, a->name)) lies(n, *a, a->span);
    }
    if (!items.n) return;
    if (!covered(n->r, recipe_words("NearKerb"))) lay(n, "NearKerb", "paving stone", rows.p[0].span);
    bool bins = false;
    for (size_t i = 0; i < n->r->assets.n; i++) bins |= place_starts(n->r->assets.p[i].name, "SM_NearBins");
    if (bins && !covered(n->r, recipe_words("NearZinc"))) lay(n, "NearZinc", "old zinc", rows.p[0].span);
    for (size_t i = 0; i < items.n; i++) PUSH(n->m, n->r->place->items, items.p[i]);
}

// ---- the land
static bool wet(const RLandMarks *m) { return m->streams.n || m->pools.n || m->lake.is; }
/// Metres from its water that a land's shore goes, by how wide its streams are.
static double shore(const RLandMarks *m) {
    double o = 0.;
    for (size_t i = 0; i < m->streams.n; i++) o = most(o, m->streams.p[i].width * 0.28);
    for (size_t i = 0; i < m->pools.n; i++) o = most(o, m->pools.p[i].r * 0.2);
    if (m->lake.is) o = most(o, 3.);
    return within(o, 0.5, 4.);
}
bool stead_stone(const RRecipe *r, Text name, double *high) {
    const RAssetRecipe *a = place_asset(r, name);
    if (!a || a->parts.n != 1) return false;
    const RGrownKind *k = place_kind(&a->parts.p[0], GROWN_KIND_ROCK);
    if (!k || recipe_is(k->rock.kind, "cliff") || recipe_is(k->rock.kind, "pebble")) return false;
    if (high) *high = k->rock.size.c[2];
    return true;
}
/// What lies round a small land whose hills go on: more of them, lower and coarse, with its trees, till the air has taken it all. Without it a
/// land ends as a table does, and bare sky stands under its trees.
static void round_about(Near *n) {
    const RPlace *p = n->r->place;
    if (!p->sky.is) return;
    RTexts asks = stead_asks(n->m, p);
    size_t many = 0; Text name = {0}, mat = {0}; const RLand *l = NULL;
    for (size_t i = 0; i < n->r->assets.n; i++) {
        const RAssetRecipe *a = &n->r->assets.p[i];
        if (!in_texts(&asks, a->name)) continue;
        for (size_t k = 0; k < a->parts.n; k++) { const RGrownKind *g = place_kind(&a->parts.p[k], GROWN_KIND_LAND); if (g) { many++; name = a->name; mat = a->parts.p[k].mat; l = &g->land; } }
    }
    if (many != 1 || !recipe_alike(name, p->land) || !recipe_is(l->kind, "hills") || l->size > 500. || l->marks.lake.is || l->plan.is || !covered(n->r, mat)) return;
    double wide = within(l->size * 6., 600., 1600.);
    RTextReals trees = {0};
    for (size_t i = 0; i < n->r->assets.n; i++) {
        const RAssetRecipe *a = &n->r->assets.p[i];
        bool strewn = false;
        for (size_t k = 0; k < p->items.n; k++) strewn |= p->items.p[k].is == PLACE_ITEM_STREW && !p->items.p[k].strew.on.n && in_shares(&p->items.p[k].strew.things, a->name);
        if (strewn && tree_of(a, 5.)) PUSH(n->m, trees, (RTextReal){a->name, 1.});
    }
    // It lies a little under the land's own rim, so that nowhere it comes through.
    Text words = say(n, "a = Asset(\"SM_NearHorizon\")\na.add(world.terrain(%s, %s, \"hills\", seed=%llu, res=257, tris=30000, pads=[(0, 0, %s, %s)]), \"%.*s\")\na.done(collide=\"none\")\n", num(n, wide), num(n, most(wide * 0.045, l->high * 1.5)),
        (unsigned long long)(l->seed + 31), num(n, l->size * 0.75), num(n, wide * 0.12), SAID(mat));
    RSpan span = p->span;
    RRecipe own;
    if (!run(n, words, &own, NULL)) return;
    add_all(n, &own, span);
    Text horizon = recipe_words("SM_NearHorizon");
    put(n, plain_put(horizon, (RPlaceHigh){.is = PLACE_HIGH_UNDER, .under = name}, span));
    if (!trees.n) return;
    RStrew t = {.things = trees, .per = 0.010, .slope = {{0., 40.}}, .far = {true, {{0., wide * 0.42}}}, .keep = {true, 6.}, .clump = 0.6, .patch = {true, 50.}, .scale = {{0.75, 1.2}}, .tint = 0.2, .sink = 0.3, .seed = 88, .span = span};
    PUSH(n->m, t.on, horizon);
    PUSH(n->m, t.off, (RTextReal){name, 14.});
    PUSH(n->m, n->r->place->items, (RPlaceItem){.is = PLACE_ITEM_STREW, .strew = t});
}

/// Whether water comes down over something there already, or a sheet of the recipe's own stands where these steps do: two of them came through
/// each other as white shards.
static bool runs(const RRecipe *r, Text mesh) {
    for (size_t i = 0; i < r->assets.n; i++) for (size_t k = 0; k < r->assets.p[i].parts.n; k++) { const RGrownKind *g = place_kind(&r->assets.p[i].parts.p[k], GROWN_KIND_WATER); if (g && g->water->is == GROWN_WATER_DOWN) return true; }
    for (size_t i = 0; i < r->place->items.n; i++) {
        const RPlaceItem *t = &r->place->items.p[i];
        if (t->is != PLACE_ITEM_PUT || t->put.high.is != PLACE_HIGH_SAME || !recipe_alike(t->put.high.same, mesh)) continue;
        for (size_t a = 0; a < r->assets.n; a++) if (recipe_alike(r->assets.p[a].name, t->put.mesh)) for (size_t k = 0; k < r->assets.p[a].parts.n; k++) {
            Text mat = r->assets.p[a].parts.p[k].mat;
            if (recipe_is(mat, "Falls")) return true;
            for (size_t w = 0; w < r->waters.n; w++) if (recipe_alike(r->waters.p[w].name, mat)) return true;
        }
    }
    return false;
}
/// Steps of stone by a bank do not hang over it: what they stand on goes down into the ground, and is seen only where the ground falls away.
static void footings(Near *n) {
    Steps steps = {0};
    for (size_t i = 0; i < n->r->place->items.n && steps.n < 4; i++) {
        const RPlaceItem *t = &n->r->place->items.p[i];
        if (t->is != PLACE_ITEM_PUT) continue;
        const RPlacePut *q = &t->put;
        if (q->high.is != PLACE_HIGH_ON || q->high.on.on.n || q->lean != 0. || q->rot.c[0] != 0. || q->rot.c[1] != 0.) continue;
        const RAssetRecipe *a = place_asset(n->r, q->mesh);
        for (size_t k = 0; a && k < a->parts.n; k++) {
            const RGrownKind *g = place_kind(&a->parts.p[k], GROWN_KIND_KIT);
            if (g && recipe_is(g->kit.what, "stairs") && recipe_is(g->kit.kind, "stone")) { PUSH(n->m, steps, (Step){*q, a->parts.p[k].mat, g->kit.size}); break; }
        }
    }
    for (size_t i = 0; i < steps.n; i++) {
        const RPlacePut *q = &steps.p[i].put; Text mat = steps.p[i].mat;
        double x = steps.p[i].size.c[0], y = steps.p[i].size.c[1], z = steps.p[i].size.c[2], deep = within(z * 1.2, 1.2, 4.);
        Text own_name = bare(q->mesh), name = say(n, "SM_NearFooting_%.*s", SAID(own_name));
        RRecipe own;
        if (!has(n->r, name)) {
            Text words = say(n, "a = Asset(\"%.*s\")\na.add(world.wall(\"rubble\", length=%s, height=%s, thick=%s, seed=7).solid(\"Stone\").move(at=(0.03, %s, %s)), \"%.*s\")\na.done(lods=\"auto\")\n", SAID(name),
                num(n, x - 0.06), num(n, deep), num(n, y - 0.06), num(n, y / 2.), num(n, 0.01 - deep), SAID(mat));
            if (!run(n, words, &own, NULL)) continue;
            add_all(n, &own, q->span);
        }
        RPlacePut same = *q;
        same.at = (D2){{0., 0.}}; same.rot = d3(0., 0., 0.); same.high = (RPlaceHigh){.is = PLACE_HIGH_SAME, .same = q->mesh};
        // A brook that comes by at their side comes down over that side of them, as it does over all that stands in its way.
        const RLand *land = place_land(n->r, n->r->place->land);
        bool any = false; double best = 0., from = 0., wide = 0., turn = radians(q->rot.c[2]), sn = sin(turn), cs = cos(turn);
        if (land && land->marks.streams.n && !runs(n->r, q->mesh)) for (size_t b = 0; b < land->marks.streams.n; b++) {
            const RStream *o = &land->marks.streams.p[b];
            for (size_t w = 0; w + 1 < o->at.n; w++) for (int k = 0; k <= 40; k++) {
                double t = (double)k / 40.;
                double dx = o->at.p[w].c[0] + (o->at.p[w + 1].c[0] - o->at.p[w].c[0]) * t - q->at.c[0], dy = o->at.p[w].c[1] + (o->at.p[w + 1].c[1] - o->at.p[w].c[1]) * t - q->at.c[1];
                double u = dx * cs + dy * sn, v = dy * cs - dx * sn, off = hypot(u - within(u, 0., x), v - within(v, 0., y));
                if (off < o->width * 1.2 && (!any || off < best)) { any = true; best = off; from = u; wide = o->width; }
            }
        }
        bool down = false;
        if (any) {
            double w = least(wide, x * 0.6), at = within(from, w / 2. + 0.04, x - w / 2. - 0.04);
            const RPart *kit = place_part(place_asset(n->r, q->mesh), GROWN_KIND_KIT);
            Text words = say(n, "a = Asset(\"SM_NearRun\")\na.add(world.water(world.stairs(\"stone\", height=%s, width=%s, run=%s, steps=%u), width=%s, at=%s, low=%s, seed=5))\na.done(collide=\"none\")\n", num(n, z), num(n, x), num(n, y),
                kit ? place_kind(kit, GROWN_KIND_KIT)->kit.n : 0, num(n, w), num(n, at), num(n, deep * 0.8));
            if ((down = run(n, words, &own, NULL))) add_all(n, &own, q->span);
        }
        same.mesh = name;
        put(n, same);
        same.mesh = recipe_words("SM_NearRun");
        if (down) put(n, same);
    }
}
/// A brook brings its own stones and calls them Stone, as a wall calls its blocks: in a place that has both they lay about like eggs of pale
/// masonry with a cap of moss. They are stones of the field there.
static void stones(Near *n) {
    RRecipe *r = n->r;
    Text stone = recipe_words("Stone"), pebble = recipe_words("NearPebble");
    if (!covered(r, stone)) return;
    bool built = false; const RSpan *first = NULL;
#define STONES(P) for (size_t a_ = 0; a_ < r->assets.n; a_++) for (size_t p_ = 0; p_ < r->assets.p[a_].parts.n; p_++) for (RPart *P = &r->assets.p[a_].parts.p[p_]; P; P = NULL) if (recipe_alike(P->mat, stone))
    STONES(p) {
        const RGrown *g = recipe_grown(&p->shape);
        if (!g) continue;
        if (g->what.is == GROWN_KIND_WATER) { if (!first) first = &p->span; } else built |= g->what.is != GROWN_KIND_ROCK;
    }
    if (!built || !first) return;
    RSpan span = *first;
    STONES(p) if (place_kind(p, GROWN_KIND_WATER)) p->mat = pebble;
    if (!covered(r, pebble)) lay(n, "NearPebble", "field stone", span);
}
static double turned(double a) { double r = fmod(a + 180., 360.); return (r < 0. ? r + 360. : r) - 180.; }
static double rise(double d, double a, double b) { double t = within((d - a) / (b - a), 0., 1.); return t * t * (3. - 2. * t); }
/// A valley ends where its land does, and an eye sees the edge of a table there: ridges close it, one behind another and lower than the sun, and
/// where its floor leads to stands a mountain to go to.
static void closes(Near *n) {
    const RPlace *p = n->r->place;
    if (!p->sky.is || !p->eye) return;
    const RAssetRecipe *a = place_asset(n->r, p->land);
    const RLand *l = NULL; Text mat = {0};
    for (size_t i = 0; a && i < a->parts.n && !l; i++) { const RGrownKind *g = place_kind(&a->parts.p[i], GROWN_KIND_LAND); if (g && recipe_is(g->land.kind, "valley") && g->land.size >= 300.) { l = &g->land; mat = a->parts.p[i].mat; } }
    if (!l || !covered(n->r, mat) || has(n->r, recipe_words("SM_NearHorizon"))) return;
    double ahead = call_eye_ahead(p->eye), sun[2];
    const Json *said = json_get(&p->sky.v, "sun");
    bool shines = said->kind == JSON_LIST && json_f64(json_at(said, 0), &sun[0]) && json_f64(json_at(said, 1), &sun[1]);
    // Along x its floor leads out, to the end that is looked at; the mountain stands a little aside of that, away from the sun.
    double on = sin(radians(ahead)) >= 0. ? 1. : -1., aside = shines && turned(sun[0]) * on > 0. ? 1. : -1., wide = l->size * 3.2;
    D2 peak = {{on * l->size * 0.80, aside * l->size * 0.13}};
    enum { N = 65 };
    Bytes rows = {0};
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        double x = ((double)i / (double)(N - 1) - 0.5) * wide, y = ((double)j / (double)(N - 1) - 0.5) * wide, d = most(fabs(x), fabs(y)) / (l->size / 2.);
        double ridge = 0.30 * rise(d, 1.08, 1.9) * (0.75 + 0.25 * sin(x * 0.0021 + y * 0.0037)), spread = l->size * 0.17;
        double top = exp(-((x - peak.c[0]) * (x - peak.c[0]) + (y - peak.c[1]) * (y - peak.c[1])) / (2. * (spread * spread))) * rise(d, 1.02, 1.25);
        // Where the sun stands low its light comes in.
        double to = degrees(atan2(x - p->eye->at.c[0], y - p->eye->at.c[1])), low = 1.;
        if (shines && sun[1] < 25.) low = 0.10 + 0.90 * within((fabs(turned(to - ahead - sun[0])) - 9.) / 16., 0., 1.);
        Text t = say(n, "%s%.4f%s", i ? "," : j ? ",[" : "[", within(most(ridge, top) * low, 0., 1.), i == N - 1 ? "]" : "");
        bytes_put(n->m, &rows, t.p, t.n);
    }
    Text words = say(n, "a = Asset(\"SM_NearHorizon\")\na.add(world.terrain(%s, %s, \"mountains\", seed=%llu, res=513, tris=90000, plan=[%.*s]), \"%.*s\")\na.done(collide=\"none\")\n", num(n, wide),
        num(n, within(l->high, l->size * 0.12, l->size * 0.40) * 1.25), (unsigned long long)(l->seed + 53), (int)rows.n, (const char *)rows.p, SAID(mat));
    Text land = p->land; RSpan span = p->span;
    RRecipe own;
    if (!run(n, words, &own, NULL)) return;
    add_all(n, &own, span);
    put(n, plain_put(recipe_words("SM_NearHorizon"), (RPlaceHigh){.is = PLACE_HIGH_UNDER, .under = land}, span));
}
/// What stands behind a broken gate: one more, smaller and farther gone, with its columns. A door into nothing asks nobody in.
static void beyond(Near *n) {
    RPlace *p = n->r->place;
    if (!p->sky.is || !p->eye) return;
    D2s puts = puts_of(n, p);
    size_t i = 0; const RAssetRecipe *a = NULL;
    for (; i < p->items.n && !a; i++) {
        if (p->items.p[i].is != PLACE_ITEM_PUT) continue;
        const RAssetRecipe *b = place_asset(n->r, p->items.p[i].put.mesh);
        const RPart *part = place_part(b, GROWN_KIND_RUIN);
        if (!part) continue;
        // A wall with a way through it.
        Text t = call_json_text(n->m, recipe_way_RShape(), &part->shape);
        if (memmem(t.p, t.n, "\"open\":[[", 9) || memmem(t.p, t.n, "\"arch\"", 6)) a = b;
    }
    if (!a) return;
    D2 at = p->items.p[i - 1].put.at; RSpan span = p->items.p[i - 1].put.span;
    double dx = at.c[0] - p->eye->at.c[0], dy = at.c[1] - p->eye->at.c[1], far = hypot(dx, dy);
    if (!(far >= 4. && far <= 60.)) return;
    D2 to = {{at.c[0] + dx / far * 21., at.c[1] + dy / far * 21.}};
    if (any_within(&puts, to, 9.)) return;
    const RLand *l = place_land(n->r, p->land);
    if (!l || fabs(to.c[0]) > l->size * 0.45 || fabs(to.c[1]) > l->size * 0.45) return;
    RRecipe own;
    if (!run(n, swap(n, (Text){BEYOND, sizeof BEYOND - 1}, "NAME", bare(a->name)), &own, NULL)) return;
    Text mesh = AT(own.assets, 0).name;
    add_all(n, &own, span);
    RTexts trees = {0};
    for (size_t k = 0; k < n->r->assets.n; k++) if (tree_of(&n->r->assets.p[k], 4.)) PUSH(n->m, trees, n->r->assets.p[k].name);
    RPlacePut q = plain_put(mesh, (RPlaceHigh){.is = PLACE_HIGH_ON, .on = {.sink = 0.15}}, span);
    q.at = to;
    q.rot = d3(0., 0., degrees(atan2(dy, dx)) - 90. + 9.);
    put(n, q);
    // Right behind the gate's own.
    for (size_t k = p->items.n - 1; k > i; k--) { RPlaceItem t = p->items.p[k]; p->items.p[k] = p->items.p[k - 1]; p->items.p[k - 1] = t; }
    // The wood stands open round it.
    for (size_t k = i + 1; k < p->items.n; k++) if (p->items.p[k].is == PLACE_ITEM_STREW) {
        RStrew *t = &p->items.p[k].strew;
        bool wood = false;
        for (size_t j = 0; j < t->things.n; j++) wood |= in_texts(&trees, t->things.p[j].a);
        if (!wood) continue;
        PUSH(n->m, t->off, (RTextReal){mesh, 3.5});
        PUSH(n->m, t->sight, mesh);
    }
}

// ---- all of it
typedef struct { RAssetRecipe *p; size_t n, cap; } Assets;
LIST(RStrew, Strews);
/// What strewn things these words are, and their assets; `alone`: they need nothing before them.
static size_t words_of(Near *n, Text t, bool alone, Assets *made, Strews *said) {
    RRecipe own; size_t from = said->n;
    if (!alone) t = say(n, "%s%.*s", ONE, SAID(t));
    if (!ours(n, t, &own)) return from;
    for (size_t i = 0; i < own.assets.n; i++) PUSH(n->m, *made, own.assets.p[i]);
    for (size_t i = 0; own.place && i < own.place->items.n; i++) if (own.place->items.p[i].is == PLACE_ITEM_STREW) PUSH(n->m, *said, own.place->items.p[i].strew);
    return from;
}
/// The same with lists of its own.
static RStrew again(Near *n, const RStrew *of) {
    RStrew t = *of;
    t.things = COPY(n->m, of->things); t.on = COPY(n->m, of->on); t.round = COPY(n->m, of->round); t.near = COPY(n->m, of->near); t.off = COPY(n->m, of->off); t.sight = COPY(n->m, of->sight);
    return t;
}
static RTextReals reach(Near *n, const RTexts *of, double d) { RTextReals o = {0}; for (size_t i = 0; i < of->n; i++) PUSH(n->m, o, (RTextReal){of->p[i], d}); return o; }
static RTextReals one_near(Near *n, Text of, double d) { RTextReals o = {0}; PUSH(n->m, o, (RTextReal){of, d}); return o; }
typedef struct { const char *name; double share; } Share;
static RTextReals shares(Near *n, const Share *of, size_t many) { RTextReals o = {0}; for (size_t i = 0; i < many; i++) PUSH(n->m, o, (RTextReal){recipe_words(of[i].name), of[i].share}); return o; }
static RStrew thicket(Near *n, const RStrew *alone, RTextReals near, double a, double b, double c, uint32_t seed) {
    RStrew t = again(n, alone);
    t.near = near;
    t.things = shares(n, (Share[]){{"SM_NearBush1", a}, {"SM_NearBush2", b}, {"SM_NearBush3", c}}, 3);
    t.per = 0.16; t.clump = 0.9; t.patch = (RRealOpt){true, 5.}; t.far = (RD2Opt){true, {{6., 110.}}}; t.seed = seed;
    return t;
}
static bool dry_enough(const RCover *c) { for (size_t i = 0; i < c->coats.n; i++) if (c->coats.p[i].dry >= 0.5) return true; return false; }
void stead_grow(Star *s) {
    CallStore *of = star_of(s);
    Near own_ = {s, of->m, &of->recipe}, *n = &own_;
    RRecipe *r = n->r;
    if (!r->place || r->place->wild <= 0. || !r->place->eye) return;
    void (*const FIRST[])(Near *) = {street, footings, stones, round_about, closes, beyond};
    for (size_t i = 0; i < COUNT(FIRST); i++) { FIRST[i](n); if (star_failed(s)) return; }
    const RPlace *p = r->place;
    const RSpan span = p->span;
    const RAssetRecipe *land = place_asset(r, p->land);
    const RLand *l = place_land(r, p->land);
    if (!l) return;
    const RLandMarks marks = l->marks;
    const RCover *cover = NULL;
    for (size_t i = 0; i < r->covers.n && !cover; i++) for (size_t k = 0; k < land->parts.n; k++) if (recipe_alike(land->parts.p[k].mat, r->covers.p[i].name)) cover = &r->covers.p[i];
    if (!cover) return;
    // Turf or the floor of a wood, not moss on a rock, and not paving.
    const bool wood = place_starts(AT(cover->coats, 0).tile, "T_Litter");
    if (!wood && (!dry_enough(cover) || cover->coats.p[0].dry <= 0.)) return;
    const Text turf = cover->name;
    const RTexts asks = stead_asks(n->m, p);
    // Trees that throw broad leaves.
    static const char *const BROAD[] = {"oak", "birch", "poplar", "willow", "giant"};
    RTextReals trees = {0}; RTexts woods = {0};
    Ruins ruins = {0};
    for (size_t i = 0; i < r->assets.n; i++) {
        const RAssetRecipe *a = &r->assets.p[i];
        bool there = in_texts(&asks, a->name), stands = false;
        for (size_t k = 0; there && k < a->parts.n; k++) { const RGrownKind *g = place_kind(&a->parts.p[k], GROWN_KIND_TREE); if (g && of_kind(g->tree.kind, BROAD, COUNT(BROAD))) { PUSH(n->m, trees, (RTextReal){a->name, least(g->tree.high * 0.35, 9.)}); break; } }
        if (there && tree_of(a, 4.)) PUSH(n->m, woods, a->name);
        // What is built of stone and broken, or carved, and stands on this land; its stone is its first part's.
        for (size_t k = 0; k < p->items.n; k++) stands |= p->items.p[k].is == PLACE_ITEM_PUT && recipe_alike(p->items.p[k].put.mesh, a->name);
        const RPart *ruin = stands && ruins.n < 4 && !place_starts(a->name, NAME) ? place_part(a, GROWN_KIND_RUIN) : NULL;
        if (ruin) PUSH(n->m, ruins, (Ruined){a->name, ruin->mat});
    }
    Assets made = {0}; Strews said = {0};
    words_of(n, wood ? (Text){WOOD, sizeof WOOD - 1} : (Text){WORDS, sizeof WORDS - 1}, false, &made, &said);
    if (star_failed(s)) return;
    // An eye that stands high has its nearest ground far off: what a man sees at his feet is there too, only farther out. Else it looks on a bare sheet.
    const double up = p->eye->up;
    if (up > 6. && !wood) for (size_t i = 0; i < said.n; i++) {
        RStrew *t = &said.p[i]; Text first = AT(t->things, 0).a;
        bool sward = place_starts(first, "SM_NearSward");
        if (!sward && !recipe_is(first, "SM_NearTussock") && !recipe_is(first, "SM_NearStone3") && !recipe_is(first, "SM_NearBush1")) continue;
        if (t->far.is) t->far.v.c[1] += up * (sward ? 7. : 5.);
        if (t->thin.is) t->thin.v += up * 0.6;
    }
    // Shrubs grow in thickets: along water, and at the edge of its trees; few stand alone.
    const RStrew *bush = NULL;
    for (size_t i = 0; i < said.n; i++) if (recipe_is(AT(said.p[i].things, 0).a, "SM_NearBush1")) bush = &said.p[i];
    if (bush) {
        const RStrew alone = again(n, bush);
        if (wet(&marks)) PUSH(n->m, said, thicket(n, &alone, one_near(n, recipe_words("water"), shore(&marks) * 3.), 1., 1., 2.5, 90));
        if (woods.n) {
            // Seen from a height, as far as that shows it.
            const double far = 1. + within(up / 20., 0., 3.);
            const RStrew low = thicket(n, &alone, reach(n, &woods, 3.5), 2., 3., 0.2, 91);
            RStrew t = again(n, &low);
            t.far.v.c[1] = low.far.v.c[1] * far;
            PUSH(n->m, said, t);
            // Their young stand about them, thickest where the wood ends: without them every tree is as old as the next.
            t = again(n, &low);
            t.near = reach(n, &woods, 13.); t.things = reach(n, &woods, 1.);
            t.per = 0.016; t.clump = 0.6; t.patch = (RRealOpt){true, 16.}; t.keep = (RRealOpt){true, 1.6}; t.scale = (D2){{0.10, 0.46}}; t.slope = (D2){{0., 38.}}; t.far = (RD2Opt){true, {{5., 170. * far}}}; t.thin = (RRealOpt){0}; t.seed = 136;
            PUSH(n->m, said, t);
            // Where trees have stood for long some have come down, and some died where they stand.
            for (size_t i = words_of(n, (Text){DOWN, sizeof DOWN - 1}, false, &made, &said); i < said.n; i++) { said.p[i].near = reach(n, &woods, 9.); said.p[i].far.v.c[1] *= far; }
        }
    }
    if (!wood && trees.n) { size_t i = words_of(n, (Text){FALLEN, sizeof FALLEN - 1}, false, &made, &said); if (i < said.n) said.p[i].near = COPY(n->m, trees); }
    for (size_t i = 0; i < ruins.n; i++) {
        // The crumbs reach farther than the blocks, and the moss lies in the corner itself.
        static const double REACH[] = {2.6, 3.4, 0.7};
        Text t = swap(n, swap(n, (Text){FOOT, sizeof FOOT - 1}, "NAME", bare(ruins.p[i].name)), "STONE", ruins.p[i].stone);
        size_t from = words_of(n, swap(n, t, "\"LAND\"", recipe_debug(n->m, recipe_way_Text(), &turf)), true, &made, &said);
        for (size_t k = 0; k < 3 && from + k < said.n; k++) said.p[from + k].near = one_near(n, ruins.p[i].name, REACH[k]);
    }
    const size_t dry = said.n;
    if (wet(&marks)) {
        static const double TIMES_[] = {1., 1.5, 2.2};
        size_t from = words_of(n, (Text){SHORE, sizeof SHORE - 1}, false, &made, &said);
        for (size_t k = 0; k < 3 && from + k < said.n; k++) said.p[from + k].near = one_near(n, recipe_words("water"), shore(&marks) * TIMES_[k]);
    }
    if (star_failed(s)) return;
    // At the foot of all stones there are, the recipe's and these.
    RTexts lie = {0};
    for (size_t i = 0; i < asks.n; i++) if (!recipe_alike(asks.p[i], p->land) && stead_stone(r, asks.p[i], NULL) && !(lie.n && recipe_alike(lie.p[lie.n - 1], asks.p[i]))) PUSH(n->m, lie, asks.p[i]);
    PUSH(n->m, lie, recipe_words("SM_NearStone3"));
    if (wet(&marks)) { PUSH(n->m, lie, recipe_words("SM_NearCobble")); PUSH(n->m, lie, recipe_words("SM_NearCobble2")); }
    // Of what grows here already: tufts, thick, and small stones that rolled there.
    const RStrew first = again(n, &AT(said, 0));
    size_t from = words_of(n, swap(n, (Text){FEET, sizeof FEET - 1}, "LAND", turf), false, &made, &said);
    if (star_failed(s)) return;
    AT(said, from).round = COPY(n->m, lie);
    const struct { RTextReals of; double per, lo, hi, far; uint32_t seed; double sink; } FOOT_[] = {
        {first.things, 5., 0.45, 1.05, 70., 85, 0.}, {shares(n, (Share[]){{"SM_NearStone1", 3.}, {"SM_NearStone2", 1.}}, 2), 1.6, 0.25, 0.9, 45., 86, 0.04},
        {wood ? shares(n, (Share[]){{"SM_NearFallen1", 1.}}, 1) : shares(n, (Share[]){{"SM_NearHerbs", 1.}, {"SM_NearFern", 0.5}}, 2), wood ? 1.4 : 0.5, wood ? 0.5 : 0.4, 0.9, 45., 87, 0.}};
    for (size_t i = 0; i < COUNT(FOOT_); i++) {
        RStrew t = again(n, &first);
        t.things = COPY(n->m, FOOT_[i].of); t.per = FOOT_[i].per; t.round = COPY(n->m, lie); t.scale = (D2){{FOOT_[i].lo, FOOT_[i].hi}}; t.far = (RD2Opt){true, {{0., FOOT_[i].far}}}; t.thin = (RRealOpt){true, FOOT_[i].far * 0.4};
        t.seed = FOOT_[i].seed; t.sink = FOOT_[i].sink; t.clump = 0.25; t.patch = (RRealOpt){true, 1.2}; t.n = (RU32Opt){0};
        PUSH(n->m, said, t);
    }
    RTexts used = {0};
    for (size_t i = 0; i < said.n; i++) {
        RStrew *t = &said.p[i];
        if (!t->n.is) t->per *= p->wild;
        t->span = span;
        if (marks.paths.n || marks.roads.n) PUSH(n->m, t->off, (RTextReal){recipe_words("path"), 0.2});
        // On the shore its own stones lie, and into the water; the turf stops short of it.
        if (wet(&marks) && i < dry) PUSH(n->m, t->off, (RTextReal){recipe_words("water"), shore(&marks) * (i == 0 ? 0.32 : 0.25)});
        for (size_t k = 0; k < t->things.n; k++) PUSH(n->m, used, t->things.p[k].a);
    }
    for (size_t i = 0; i < made.n; i++) if (in_texts(&used, made.p[i].name) && !has(r, made.p[i].name)) lies(n, made.p[i], span);
    static const char *const OF[][3] = {{"NearStone", "\"NearStone\"", "river rock"}, {"NearPebble", "\"NearPebble\"", "field stone"}, {"NearTwig", "\"NearTwig\"", "bark"}, {"NearDead", "\"NearDead\"", "dark bark"}};
    for (size_t i = 0; i < COUNT(OF); i++) {
        // Only what lies there is made of something: by a brook there is no dead wood.
        bool there = false;
        for (size_t k = 0; k < r->assets.n && !there; k++) if (place_starts(r->assets.p[k].name, NAME)) {
            Text t = call_json_text(n->m, recipe_way_RAssetRecipe(), &r->assets.p[k]);
            there = memmem(t.p, t.n, OF[i][1], strlen(OF[i][1])) != NULL;
        }
        if (there && !covered(r, recipe_words(OF[i][0]))) lay(n, OF[i][0], OF[i][2], span);
    }
    for (size_t i = 0; i < said.n; i++) PUSH(n->m, r->place->items, (RPlaceItem){.is = PLACE_ITEM_STREW, .strew = said.p[i]});
}
