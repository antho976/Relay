// Of a set of pieces that snap together (c/kit): whether what should meet does, for `query`, and what an export's manifest says of the set, so that
// who builds the level knows its grid and where the next one goes.
#include "service/in.h"
#include "kit/kit.h"
#include "tree/tree.h"
#include <math.h>
#include <string.h>

enum { PIECES_SAID = 30 };                                  // so many faults are told one by one
static Tree *metres(Mem *m, const double *v, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, jot_real(m, round(v[i] * 1e4) / 1e4 + 0.)); return l; }
static Tree *said(Mem *m, const SnugFit *f, bool how) {
    Tree *o = jot_object(m), *all = jot_list(m);
    jot_set(m, o, "ok", jot_bool(m, !f->faults.n)); jot_set(m, o, "pairs", jot_whole(m, (int64_t)f->pairs)); jot_set(m, o, "looked_at", jot_whole(m, (int64_t)f->places)); jot_set(m, o, "worst_step_mm", jot_real(m, round(f->worst * 100.) / 100.));
    for (size_t i = 0; i < f->faults.n && i < PIECES_SAID; i++) {
        const SnugFault *x = &f->faults.p[i]; const char *b = x->b && *x->b ? x->b : "nothing";
        const char *what = !strcmp(x->wrong, "gap") ? "a gap one sees into" : !strcmp(x->wrong, "step") ? "one stands before the other" : !strcmp(x->wrong, "double") ? "two faces in one place, which flicker" : "an open end with nothing before it";
        jot_push(m, all, jot_say(m, "%s and %s%s%s%s: %s, %.1f mm, at (%.3f, %.3f, %.3f)", x->a, b, how ? " (" : "", how ? x->how : "", how ? ")" : "", what, x->mm, (double)x->at.c[0], (double)x->at.c[1], (double)x->at.c[2]));
    }
    if (f->faults.n > PIECES_SAID) jot_set(m, o, "more", jot_whole(m, (int64_t)(f->faults.n - PIECES_SAID)));
    if (all->n) jot_set(m, o, "wrong", all);
    return o;
}
/// Which of a set's pieces a mesh is: its own come after the last; SIZE_MAX for none of it.
static size_t which(const RSnapSet *k, Text mesh) {
    for (size_t i = 0; i < k->own.n; i++) if (recipe_alike(k->own.p[i].mesh, mesh)) return snug_many() + i;
    size_t head = 4 + k->name.n;                            // SM_Keep_
    if (mesh.n <= head || strncmp(mesh.p, "SM_", 3) || strncmp(mesh.p + 3, k->name.p, k->name.n) || mesh.p[head - 1] != '_') return SIZE_MAX;
    size_t i = snug_which((Text){mesh.p + head, mesh.n - head});
    return i < snug_many() ? i : SIZE_MAX;
}

/// {"kit": "Keep"}: each pair of the set that may stand side by side, laid and looked at; and what the recipe itself put down of it.
Tree *duty_pieces(Duty *a, const char *rel, const Tree *q) {
    Mem *m = a->m; Made made; Words own = {0}; Text t; SnugOfs of = {0}; SnugPuts puts = {0}; const RSnapSet *k = NULL;
    if (!duty_recipe(a, rel, &made)) return NULL;
    const RSnapSets *all = &made.r.recipe->kits;
    const char *listed = "";
    for (size_t i = 0; i < all->n; i++) listed = jot_fmt(m, "%s%s%s", listed, i ? ", " : "", jot_word_of(m, all->p[i].name));
    if (!all->n) return WRONG(a, "%s makes no set of pieces: k = world.pieces(\"Keep\", \"castle\")", rel);
    if (jot_word(jot_get(q, "kit"), &t)) { for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, t)) k = &all->p[i]; } else if (all->n == 1) k = &all->p[0];
    if (!k) return WRONG(a, "{\"kit\": ..} is the name of one of its sets: %s", listed);
    for (size_t i = 0; i < k->own.n; i++) PUSH(m, own, jot_word_of(m, k->own.p[i].mesh));
    if (own.n && !duty_make(a, rel, &own, &made)) return NULL;
    for (size_t i = 0; i < own.n; i++) {
        const BuiltOne *o = duty_one(&made.ones, own.p[i]);
        if (!o) return WRONG(a, "%s is of the set and was not made", own.p[i]);
        PUSH(m, of, ((SnugOf){jot_word_of(m, k->own.p[i].name), &o->built->mesh, snug_which(k->own.p[i].like)}));
    }
    SnugFit f = snug_fit(m, &k->snap, of, a->tool->threads);
    Tree *o = said(m, &f, true);
    jot_set(m, o, "kit", jot_words(m, k->name)); jot_set(m, o, "style", jot_words(m, k->snap.style));
    for (size_t i = 0; i < made.r.recipe->placed.n; i++) {
        const RPlaced *p = &made.r.recipe->placed.p[i]; size_t is = which(k, p->mesh);
        if (is != SIZE_MAX && p->rot.c[0] == 0. && p->rot.c[1] == 0.) PUSH(m, puts, ((SnugPut){is, p->at, p->rot.c[2]}));
    }
    if (puts.n) { f = snug_fit_placed(m, &k->snap, of, &puts, a->tool->threads); Tree *v = said(m, &f, false); jot_set(m, v, "pieces", jot_whole(m, (int64_t)puts.n)); jot_set(m, o, "placed", v); }
    return o;
}

/// What a manifest says of the recipe's sets: the grid, and of each piece what it is for and where others go, in the metres of the recipe.
Tree *duty_kits(Mem *m, const RRecipe *r) {
    Tree *all = jot_list(m);
    for (size_t i = 0; i < r->kits.n; i++) {
        const RSnapSet *k = &r->kits.p[i]; Tree *v = jot_object(m), *l = jot_list(m);
        for (size_t j = 0; j < r->assets.n; j++) {
            Text mesh = r->assets.p[j].name; size_t is = which(k, mesh), like = is != SIZE_MAX && is >= snug_many() ? snug_which(k->own.p[is - snug_many()].like) : is;
            if (like >= snug_many()) continue;
            Tree *p = jot_object(m), *s = jot_list(m); RSnap one = k->snap; one.what = jot_t(snug_piece(like)->name);
            SnugSockets o = snug_sockets(m, &one);
            for (size_t n = 0; n < o.n; n++) { Tree *x = jot_object(m); jot_set(m, x, "name", jot_words(m, jot_t(o.p[n].name))); jot_set(m, x, "at", metres(m, o.p[n].at.c, 3)); jot_set(m, x, "yaw", jot_real(m, o.p[n].yaw)); jot_push(m, s, x); }
            jot_set(m, p, "asset", jot_words(m, mesh)); jot_set(m, p, "piece", jot_words(m, is >= snug_many() ? k->own.p[is - snug_many()].name : jot_t(snug_piece(like)->name))); jot_set(m, p, "for", jot_words(m, jot_t(snug_piece(like)->so)));
            if (s->n) jot_set(m, p, "sockets", s);
            jot_push(m, l, p);
        }
        if (!l->n) continue;
        jot_set(m, v, "kit", jot_words(m, k->name)); jot_set(m, v, "style", jot_words(m, k->snap.style)); jot_set(m, v, "cell", jot_real(m, k->snap.size.c[0])); jot_set(m, v, "height", jot_real(m, k->snap.size.c[2])); jot_set(m, v, "thick", jot_real(m, k->snap.size.c[1]));
        jot_set(m, v, "pieces", l);
        jot_push(m, all, v);
    }
    return all;
}
