// What a call asked at random may hold: no path that leads out of the folder made for it, and nothing large.
#pragma once
#include "fuzz/fuzz_text.h"
#include "fuzz/fuzz_work.h"
static bool tame(const Tree *t, int deep) {
    if (deep > 40) return false;
    if (t->kind == JSON_TEXT) { Text x = t->text; return !(x.n && x.p[0] == '/') && !(x.n > 1 && memmem(x.p, x.n, "..", 2)); }
    if (t->kind == JSON_LIST || t->kind == JSON_OBJECT) for (size_t i = 0; i < t->n; i++) if (!tame(t->p[i].is, deep + 1)) return false;
    return true;
}
static void smaller(Mem *m, Tree *t) {
    static const char *const MANY[] = {"size", "samples", "frames", "bounces", "fps", "turns", "secs", "wide", "high", "sheet", "video", "sizes", "count", "scale"};
    double x;
    for (size_t i = 0; i < sizeof MANY / sizeof *MANY; i++) {
        Tree *v = jot_there(t, MANY[i]);
        if (v && (v->kind == JSON_LIST || v->kind == JSON_OBJECT || (jot_f64(v, &x) && !(fabs(x) <= 64.)))) jot_set(m, t, MANY[i], jot_whole(m, i ? 2 : 48));
    }
}
/// A body looked at from every side takes seconds under the checkers: one of eight such asks is answered. To take a model in is a painted asset, a
/// minute of work, and so are the tiles of all ready materials: one of 64, or a run is spent on nothing else.
__attribute__((unused)) static bool seldom(const Tree *op, size_t n) { return op && ((n % 64 && (jot_is(op, "adopt") || jot_is(op, "grain"))) || (n % 8 && (jot_is(op, "convert") || jot_is(op, "rig") || jot_is(op, "film") || jot_is(op, "diff")))); }
