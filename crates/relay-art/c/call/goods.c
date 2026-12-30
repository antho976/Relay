// Goods: `room.goods("loaf")` is one thing of a long list by name, for an asset or for room.build(), and `room.stock()` fills a shelf, a table or a crate with
// dozens of them. How each looks is written in recipes of the tool's own (goods/*.star), which run beside the one that asks.
#include "call/in.h"
#include "goods/book.h"

typedef struct { Text kind, state; CallParts parts; Xf *at; RTextMats mats; RStuffs stuffs; D3 size; Val words; } Goods;
static const HostType GOODS;
#define KEY(v, word) star_get(s, v, star_text(s, T(word)))

static StarBook *book(Star *s) {
    CallStore *of = store(s);
    if (!of->goods && !BAD) { const Text t = goods_book(); of->goods = star_book(s, "goods", t.p, t.n); }
    return of->goods;
}
static Val in_book(Star *s, const char *list, Text name) { return BAD || !book(s) ? (Val){0} : star_get(s, star_book_has(book(s), list), star_text(s, name)); }
/// The keys of one of the book's lists.
static size_t keys_of(Star *s, const char *list, const char **to) {
    const Val *p; size_t n = 0;
    if (BAD || !book(s) || !star_items(s, star_book_has(book(s), list), &p, &n)) return 0;
    for (size_t i = 0; to && i < n; i++) to[i] = call_say(s, "%.*s", (int)said(p[i]).n, said(p[i]).p);
    return n;
}
static Text low(Star *s, Text t) { char *p = star_room(s, t.n + 1); for (size_t i = 0; i < t.n; i++) p[i] = t.p[i] >= 'A' && t.p[i] <= 'Z' ? (char)(t.p[i] + 32) : t.p[i] == '_' ? ' ' : t.p[i]; return (Text){p, t.n}; }
/// The kinds of a family, or what families there are.
static Text family(Star *s, Text of) {
    const Val *p; size_t n = 0; const char *o = "", *last = "";
    if (!star_items(s, star_book_has(book(s), "KINDS"), &p, &n)) return T("");
    for (size_t i = 0; i < n; i++) {
        const Text is = said(KEY(star_get(s, star_book_has(book(s), "KINDS"), p[i]), "family"));
        if (of.n ? !recipe_alike(is, of) : recipe_is(is, last)) continue;
        last = call_say(s, "%.*s", (int)is.n, is.p);
        const Text word = of.n ? said(p[i]) : is;
        o = call_say(s, "%s%s%.*s", o, *o ? ", " : "", (int)word.n, word.p);
    }
    return recipe_words(o);
}
/// The name in the list that is meant. Nothing: told; `sets` also takes what `room.stock` calls a set.
static Text meant(Star *s, Text name, bool sets) {
    const Text is = low(s, name);
    if (BAD || !book(s)) return T("");
    if ((sets && given(in_book(s, "SETS", is))) || given(in_book(s, "KINDS", is))) return is;
    const Val other = in_book(s, "ALIAS", is);
    if (given(other)) return said(other);
    // "loaves", "apples": of many.
    for (size_t cut = 1; cut < 3 && is.n > cut + 1; cut++) if (is.p[is.n - 1] == 's' && given(in_book(s, "KINDS", (Text){is.p, is.n - cut}))) return (Text){is.p, is.n - cut};
    const Text of = family(s, is);
    if (of.n) { star_fail(s, "%q is a family of goods, one of: %t", name, of); return T(""); }
    const size_t a = keys_of(s, "KINDS", NULL), b = keys_of(s, "ALIAS", NULL), c = sets ? keys_of(s, "SETS", NULL) : 0; const char **all = star_room(s, (a + b + c + 1) * sizeof *all);
    keys_of(s, "KINDS", all); keys_of(s, "ALIAS", all + a); if (sets) keys_of(s, "SETS", all + a + b);
    const char *near = star_nearest(s, is, all, a + b + c);
    if (near) star_fail(s, "there are no goods called %q; did you mean %q?", name, recipe_words(near));
    else if (sets) star_fail(s, "there are no goods called %q; there are the sets %t, and one kind after another: a family's name lists its own (%t)", name, call_listed(s, all + a + b, c), family(s, T("")));
    else star_fail(s, "there are no goods called %q; a family's name lists its own: %t", name, family(s, T("")));
    return T("");
}
/// Four letters that say what a paint is, so that goods of the same paint share it in one asset and others never do.
static Text marked(Star *s, Text name, const Way *w, const void *of) {
    JsonOut o = json_out(store(s)->m, false);
    recipe_json(&o, w, of);
    uint64_t h = call_seed((Text){(const char *)o.to.p, o.to.n}); char way[5] = {0};
    h ^= h >> 29;
    for (int i = 0; i < 4; i++, h /= 31) way[i] = "0123456789abcdefghjkmnpqrstuvwx"[h % 31];
    return recipe_words(call_say(s, "%.*s_%s", (int)name.n, name.p, way));
}
static Val is_none(Val v) { return given(v) ? v : star_none(); }

/// One of a kind, as its recipe makes it.
static Val made(Star *s, Text kind, Text state, uint32_t seed, Val color, Val label, double scale) {
    const Val asked[] = {star_text(s, kind), star_text(s, state), star_int(seed), is_none(color), is_none(label)}, *p, *q; size_t n = 0, k = 0;
    const Val g = BAD || !book(s) ? WRONG_ : star_book_call(s, book(s), "good_", asked, COUNT(asked));
    if (BAD || !star_a_list(s, KEY(g, "parts"), "goods", &p, &n)) return WRONG_;
    const Val paint = KEY(g, "paint"), stuff = KEY(g, "stuff"), wide = in_book(s, "SIZES", kind); Goods o = {.kind = kind, .state = state}; RTexts from = {0}, to = {0}; const Xf large = xf_scale(d3(scale, scale, scale));
    o.at = star_room(s, (n + 1) * sizeof *o.at);
    for (size_t i = 0; i < n && !BAD; i++) {
        if (!star_a_list(s, p[i], "a part of goods", &q, &k) || k != 4) return WRONG_;
        const Text mat = said(q[1]); size_t at = 0; const Xf xf = xf_at(vec3(s, q[2], "goods"), vec3(s, q[3], "goods"));
        while (at < from.n && !recipe_alike(from.p[at], mat)) at++;
        if (at == from.n) {
            const Val coats = star_get(s, paint, q[1]), is = star_get(s, stuff, q[1]); Text called = mat;
            if (given(coats)) { const RLayers l = call_layers(s, coats, "goods"); called = marked(s, mat, recipe_way_RLayers(), &l); ADD(o.mats, ((RTextMat){called, {l}})); }
            else if (given(is)) {
                const Val words[2] = {star_tuple(s, &q[1], 1), is}; RStuff one = {0};
                if (!call_stuff(s, words, &one)) return WRONG_;
                called = marked(s, mat, recipe_way_RStuff(), &one); one.name = called; ADD(o.stuffs, one);
            } else STOP("goods: nothing paints %q of %q", mat, kind);
            ADD(from, mat); ADD(to, called);
        }
        o.at[i] = xf_after(&large, &xf);
        ADD(o.parts, (CallPart){to.p[at], call_shape(s, q[0], "a part of goods")});
    }
    if (given(wide)) { double v[5]; if (star_a_vec(s, wide, "goods", v, 5)) o.size = d3(v[0] * scale, v[1] * scale, v[2] * scale); }
    // What it was asked with, for room.stock to put more of it.
    o.words = star_dict(s);
    star_put(s, o.words, star_text(s, T("kind")), asked[0]); star_put(s, o.words, star_text(s, T("state")), asked[1]); star_put(s, o.words, star_text(s, T("seed")), asked[2]); star_put(s, o.words, star_text(s, T("color")), asked[3]);
    star_put(s, o.words, star_text(s, T("label")), asked[4]); star_put(s, o.words, star_text(s, T("fixed")), star_bool(true));
    return BAD ? WRONG_ : star_host(s, &GOODS, NEW(Goods, o));
}
static bool state_there(Star *s, Text kind, Text state, bool tell) {
    const Val *p; size_t n = 0;
    if (!star_a_list(s, KEY(in_book(s, "KINDS", kind), "states"), "goods", &p, &n)) return false;
    const char **all = star_room(s, (n + 1) * sizeof *all);
    for (size_t i = 0; i < n; i++) { if (recipe_alike(said(p[i]), state)) return true; all[i] = call_say(s, "%.*s", (int)said(p[i]).n, said(p[i]).p); }
    if (tell) star_fail(s, "room.goods() `state`: a %t is %t, not %q", kind, call_listed(s, all, n), state);
    return false;
}
Val call_ware(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "room.goods", 1, "kind", "state", "seed", "label", "color", "scale");
    const Text kind = meant(s, text(&b, "kind", ""), false); Text state = low(s, text(&b, "state", "new")); const Val label = got(&b, "label"), color = got(&b, "color"), *p; const uint32_t seed = call_seeded(&b); const double scale = real(&b, "scale", 1.); size_t n = 0;
    if (BAD) return WRONG_;
    if (!among(scale, .05, 20.)) STOP("%s is how many times as large as it usually is, .05 to 20, not %g", call_what(&b, "scale"), scale);
    if (has(&b, "color")) call_color(s, color, call_what(&b, "color"));
    if (BAD) return WRONG_;                 // the books are asked next, and one who failed gets nothing out of them
    if (has(&b, "color") && !is_text(color)) STOP("%s is as \"#b8322a\"", call_what(&b, "color"));
    if (has(&b, "label") && !is_text(label)) { if (!star_a_list(s, label, call_what(&b, "label"), &p, &n)) return WRONG_; for (size_t i = 0; i < n; i++) if (!is_text(p[i])) STOP("%s is what is printed on it: a word or a list of them, not %v", call_what(&b, "label"), p[i]); }
    const Val as = in_book(s, "SAID", state);
    if (given(as) && !state_there(s, kind, state, false)) state = said(as);
    if (!state_there(s, kind, state, true)) return WRONG_;
    return made(s, kind, state, seed, color, label, scale);
}
static Text show_goods(Star *s, Val v) { const Goods *g = v.host->of; return recipe_words(call_say(s, "room.goods(%.*s, %.*s)", (int)g->kind.n, g->kind.p, (int)g->state.n, g->state.p)); }
static Val attr_goods(Star *s, Val v, Text name) {
    const Goods *g = v.host->of; const D3 *z = &g->size;
    return recipe_is(name, "size") ? star_tuple(s, (const Val[]){star_num(z->c[0]), star_num(z->c[1]), star_num(z->c[2])}, 3) : recipe_is(name, "kind") ? star_text(s, g->kind) : (Val){0};
}
CALL(goods_paint) { UNUSED_; const Goods *g = self.host->of; const Val o = star_dict(s); for (size_t i = 0; i < g->mats.n; i++) star_put(s, o, star_text(s, g->mats.p[i].a), call_mat(s, g->mats.p[i].b.layers)); return BAD ? WRONG_ : o; }
CALL(goods_mats) {
    UNUSED_;
    const Goods *g = self.host->of; Val *v = star_room(s, (g->mats.n + g->stuffs.n + 1) * sizeof *v); size_t n = 0;
    for (size_t i = 0; i < g->mats.n; i++) v[n++] = star_text(s, g->mats.p[i].a);
    for (size_t i = 0; i < g->stuffs.n; i++) v[n++] = star_text(s, g->stuffs.p[i].name);
    return star_list(s, v, n);
}
static const Native ON_GOODS[] = {{"paint", goods_paint, NULL, 0, NULL, NULL}, {"mats", goods_mats, NULL, 0, NULL, NULL}};
static const HostType GOODS = {.name = "goods", .methods = ON_GOODS, .n = COUNT(ON_GOODS), .attr = attr_goods, .show = show_goods};

/// `a.add(goods, at=, rot=)`: each part of it in its paint, which `a.texture(goods.paint())` puts on. 0: it is none.
int call_goods_added(Star *s, Val self, Val first, const Val *a) {
    static const char *const N[] = {"shape", "at", "rot", "m", "wear_all"};
    const Goods *g = held(first, &GOODS); RStuffs *all = &store(s)->stuffs;
    if (!g) return 0;
    BOUND(b);
    if (!star_bind(s, &b, "add", N, COUNT(N), 1, a[0], a[1])) return -1;
    const Xf xf = call_place(&b);
    for (size_t i = 0; i < g->parts.n; i++) { const CallPart *p = &g->parts.p[i]; if (!call_add_part(s, self, &b, p->shape, p->name, xf_after(&xf, &g->at[i]), recipe_uv(&p->shape))) return -1; }
    for (size_t i = 0; i < g->stuffs.n; i++) {
        RStuff one = g->stuffs.p[i]; bool there = false;
        for (size_t k = 0; k < all->n; k++) there |= recipe_alike(all->p[k].name, one.name);
        one.span = here(s);
        if (!there) ADD(*all, one);
    }
    return BAD ? -1 : 1;
}
static bool prints(const Goods *g) { for (size_t i = 0; i < g->mats.n; i++) { const RLayers *l = &g->mats.p[i].b.layers; for (size_t k = 0; k < l->n; k++) if (l->p[k].color && l->p[k].color->is == PAINT_PRINT) return true; } return false; }
/// Its asset: a picture as fine as it is large, one that is read twice so; a hull round it, or several round what something goes into.
static bool built(Star *s, Text name, Val v, uint32_t size, bool lods, uint32_t hulls, CallSet *to) {
    const Goods *g = held(v, &GOODS); const double l = most(most(g->size.c[0], g->size.c[1]), g->size.c[2]);
    if (!size) { size = l < .06 ? 256 : l < .32 ? 512 : 1024; if (prints(g) && size < 1024) size *= 2; }
    const bool open = given(in_book(s, "HOLDS", g->kind)) && l > .12;
    if (!hulls) hulls = open ? 8 : 1;
    const Val asked[] = {star_text(s, name), v, star_int(size), star_bool(lods), star_text(s, hulls > 1 ? T("convex") : T("hull")), star_int(hulls)};
    star_book_call(s, book(s), "asset_", asked, COUNT(asked));
    if (BAD) return false;
    RAssetRecipes *all = &store(s)->recipe.assets;
    if (all->n) AT(*all, all->n - 1).itself = true;
    ADD(*to, (CallStood){.mesh = name, .xf = xf_none(), .kind = "Static", .props = {.kind = JSON_OBJECT}});
    return true;
}
static uint32_t pixels(Bound *b) {
    Star *s = b->s; const uint32_t n = has(b, "size") ? count(b, "size", 0, 1) : 0;
    if (!BAD && n && n != 256 && n != 512 && n != 1024 && n != 2048 && n != 4096) star_fail(s, "%s is the side of its pictures, 256, 512, 1024, 2048 or 4096, not %i", call_what(b, "size"), (int64_t)n);
    return n;
}
bool call_goods_built(Bound *b, Text name, Val v, CallSet *to) {
    Star *s = b->s;
    if (!held(v, &GOODS)) return false;
    const uint32_t size = pixels(b); const bool lods = flag(b, "lods", true); const uint32_t hulls = has(b, "hulls") ? count(b, "hulls", 1, 1) : 0;
    flag(b, "parts", true);
    if (!BAD) built(s, name, v, size, lods, hulls > 32 ? 32 : hulls, to);
    return true;
}

// ---- many of them
/// "round loaf" in the name of an asset is RoundLoaf.
static Text cap(Star *s, Text t) { char *p = star_room(s, t.n + 1); size_t n = 0; bool up = true; for (size_t i = 0; i < t.n; i++) { const char c = t.p[i]; if (c == ' ') { up = true; continue; } p[n++] = up && c >= 'a' && c <= 'z' ? (char)(c - 32) : c; up = false; } return (Text){p, n}; }
Val call_stock(CALL_ARGS) {
    UNUSED_;
    static const char *const HOW[] = {"rows", "loose", "heap"};
    OPTIONS(b, "room.stock", 3, "name", "on", "of", "at", "full", "how", "state", "seed", "size", "lods");
    const Text name = call_built_name(&b), asked_ = low(s, text(&b, "state", "new")), as = said(in_book(s, "SAID", asked_)), state = as.n ? as : asked_, how = has(&b, "how") ? call_one_of(&b, "how", "rows", HOW, 3) : T(""); const Val on = got(&b, "on"), of_ = got(&b, "of"), *p = &of_; size_t n = 1; const uint32_t seed = call_seeded(&b), size = pixels(&b);
    const double full = call_share(&b, "full", .9); const bool lods = flag(&b, "lods", true); GoodsTops tops = {0}; CallSet all = {0}; Text holds = T("");
    if (BAD) return WRONG_;
    if (on.kind == V_TEXT || held(on, &GOODS)) {
        const Goods *g = held(on, &GOODS);
        holds = g ? g->kind : meant(s, said(on), false);
        if (BAD) return WRONG_;
        if (!given(in_book(s, "HOLDS", holds))) { const size_t k = keys_of(s, "HOLDS", NULL); const char **in = star_room(s, (k + 1) * sizeof *in); keys_of(s, "HOLDS", in); STOP("%s: nothing goes into a %t; it is a piece of furniture such as room.shelf(), a place as large as (1.2, .4), or one of %t", call_what(&b, "on"), holds, call_listed(s, in, k)); }
        const Val v = g ? on : made(s, holds, T("new"), seed, (Val){0}, (Val){0}, 1.);
        if (BAD || !built(s, name, v, size, lods, 0, &all)) return WRONG_;
    } else if (!call_piece_bare(s, name, on, size ? size : 2048, &tops, &all)) {
        double w[3] = {0., 0., 0.};
        if (!call_tried(s, on, w, 3)) { const D2 two = vec2(s, on, "room.stock() `on`, a piece of furniture such as room.shelf(), a word such as \"crate\", or a place (width, depth),"); w[0] = two.c[0]; w[1] = two.c[1]; }
        if (BAD) return WRONG_;
        if (!among(w[0], .1, 20.) || !among(w[1], .1, 20.)) STOP("%s: a place is (width, depth) in metres, .1 to 20, not (%g, %g)", call_what(&b, "on"), w[0], w[1]);
        ADD(tops, ((GoodsTop){{{-w[0] / 2., -w[1] / 2.}}, {{w[0] / 2., w[1] / 2.}}, w[2], 9.}));
    }
    if (BAD) return WRONG_;
    // Nobody reaches the top of a bookcase when it has boards.
    Val *where = star_room(s, (tops.n + 1) * sizeof *where); size_t many = 0; bool low_ = false;
    for (size_t i = 0; i < tops.n; i++) low_ |= tops.p[i].z < 1.85;
    for (size_t i = 0; i < tops.n; i++) { const GoodsTop *t = &tops.p[i]; if (t->z > 1.85 && t->high > 8. && low_) continue; where[many++] = star_tuple(s, (const Val[]){star_num(t->lo.c[0]), star_num(t->lo.c[1]), star_num(t->hi.c[0]), star_num(t->hi.c[1]), star_num(t->z), star_num(t->high)}, 6); }
    if (!holds.n && !many) STOP("%s has nowhere flat to put anything on", call_what(&b, "on"));
    if (of_.kind == V_LIST || of_.kind == V_TUPLE) star_a_list(s, of_, call_what(&b, "of"), &p, &n);
    Val *what = star_room(s, (n + 1) * sizeof *what);
    for (size_t i = 0; i < n && !BAD; i++) {
        const Goods *g = held(p[i], &GOODS);
        if (g) what[i] = g->words; else if (is_text(p[i])) what[i] = star_text(s, meant(s, said(p[i]), true));
        else STOP("%s is the name of a set or of goods, such as \"grocer\" or \"loaf\", room.goods() itself, or a list of them, not %v", call_what(&b, "of"), p[i]);
    }
    if (!n) STOP("%s is empty", call_what(&b, "of"));
    if (BAD) return WRONG_;
    const Val asked[] = {holds.n ? star_none() : star_list(s, where, many), holds.n ? star_text(s, holds) : star_none(), star_list(s, what, n), how.n ? star_text(s, how) : star_none(), star_num(full), star_int(seed), star_text(s, state), star_int(size)}, *each, *pair, *at; size_t kinds = 0, k = 0, here_ = 0;
    const Val laid = star_book_call(s, book(s), "stock_", asked, COUNT(asked));
    if (BAD || !star_a_list(s, laid, "room.stock()", &each, &kinds)) return WRONG_;
    for (size_t i = 0; i < kinds && !BAD; i++) {
        if (!star_a_list(s, each[i], "room.stock()", &pair, &k) || k != 2 || !star_a_list(s, pair[1], "room.stock()", &at, &here_)) return WRONG_;
        const Text kind = said(KEY(pair[0], "kind")), cap_ = cap(s, kind); CallSet one = {0}; size_t nth = 1;
        const Val v = made(s, kind, said(KEY(pair[0], "state")), (uint32_t)KEY(pair[0], "seed").i, KEY(pair[0], "color"), KEY(pair[0], "label"), 1.);
        for (size_t q = 0; q < i; q++) nth += recipe_alike(said(KEY(star_a_list(s, each[q], "", &p, &k) ? p[0] : pair[0], "kind")), kind);
        if (BAD || !built(s, recipe_words(call_say(s, "%.*s_%.*s%zu", (int)name.n, name.p, (int)cap_.n, cap_.p, nth)), v, size, lods, 0, &one)) return WRONG_;
        for (size_t q = 0; q < here_; q++) { double x[6]; if (!star_a_vec(s, at[q], "room.stock()", x, 6)) return WRONG_; one.p[0].xf = xf_at(d3(x[0], x[1], x[2]), d3(x[3], x[4], x[5])); ADD(all, one.p[0]); }
    }
    return BAD ? WRONG_ : call_built(&b, a, 3, all);
}
