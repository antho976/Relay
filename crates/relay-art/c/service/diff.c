// `diff`: what changed between two recipe files, asset by asset. src/service.rs, `ask_do_diff`.
#include "service/in.h"
#include <stdlib.h>

static int by_name(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }
static Tree *two(Mem *m, Tree *a, Tree *b) { Tree *l = jot_list(m); jot_push(m, l, a); jot_push(m, l, b); return l; }
static Tree *corner(Mem *m, V3 p) { return jot_reals32(m, p.c, 3); }
static Tree *much(Mem *m, double x) { return jot_real(m, ask_round2(x * 1e6) / 1e6); }
Tree *ask_do_diff(Ask *a) {
    Mem *m = a->m;
    const char *of[2] = {ask_said(a, a->req, "a"), ask_said(a, a->req, "b")};
    Made made[2];
    if (!of[0] || !of[1]) return WRONG(a, "diff needs a and b");
    for (int i = 0; i < 2; i++) if (!strcmp(of[i], "HEAD") || !strcmp(of[i], "snap")) return ask_do_not_yet(a, "snapshots (diff with HEAD or snap)");
    for (int i = 0; i < 2; i++) if (!ask_made(a, of[i], NULL, &made[i])) return NULL;
    Words names = {0};
    for (int i = 0; i < 2; i++) for (size_t k = 0; k < made[i].ones.n; k++) if (!ask_among(&names, made[i].ones.p[k].name)) PUSH(m, names, made[i].ones.p[k].name);
    if (names.n) qsort(names.p, names.n, sizeof *names.p, by_name);
    Tree *rows = jot_list(m), *v = jot_object(m);
    bool changed = false;
    for (size_t i = 0; i < names.n; i++) {
        const BuiltOne *x = ask_one(&made[0].ones, names.p[i]), *y = ask_one(&made[1].ones, names.p[i]);
        if (x && y && !memcmp(x->built->key, y->built->key, 32)) continue;
        Tree *r = jot_object(m);
        jot_set(m, r, "asset", jot_words(m, jot_t(names.p[i])));
        jot_set(m, r, "change", jot_words(m, jot_t(x && y ? "changed" : x ? "removed" : "added")));
        if (x && y) {
            const Report *s = &x->built->report, *t = &y->built->report;
            jot_set(m, r, "tris", two(m, jot_whole(m, (int64_t)s->tris), jot_whole(m, (int64_t)t->tris)));
            jot_set(m, r, "bbox_min", two(m, corner(m, s->lo), corner(m, t->lo)));
            jot_set(m, r, "bbox_max", two(m, corner(m, s->hi), corner(m, t->hi)));
            jot_set(m, r, "volume", two(m, much(m, s->volume), much(m, t->volume)));
            changed = true;
        }
        jot_push(m, rows, r);
    }
    if (changed && jot_yes(jot_get(a->req, "picture"))) return ask_do_not_yet(a, "pictures of a model (diff with picture=true)");
    jot_set(m, v, "a", jot_words(m, jot_t(of[0])));
    jot_set(m, v, "b", jot_words(m, jot_t(of[1])));
    jot_set(m, v, "changed", rows);
    return v;
}
