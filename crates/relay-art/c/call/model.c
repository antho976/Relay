// src/star_model.rs: solids by their making (screws, ropes, sections along a path), and `path.*`.
#include "call/in.h"

Text call_one_of(Bound *b, const char *name, const char *or, const char *const *all, size_t n) {
    Star *s = b->s; Text v = text(b, name, or);
    if (BAD) return v;
    for (size_t i = 0; i < n; i++) if (recipe_is(v, all[i])) return v;
    const char *near = star_nearest(s, v, all, n);
    if (near) star_fail(s, "%s has no %q; did you mean %q?", call_what(b, name), v, recipe_words(near)); else star_fail(s, "%s is one of %t, not %q", call_what(b, name), call_listed(s, all, n), v);
    return v;
}
int call_added(Star *s, Val self, const Val *a) { (void)s; (void)self; (void)a; return 0; }
