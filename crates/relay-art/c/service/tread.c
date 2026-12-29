// `query` {"walk": [x, y, z]}: where one gets to on foot in all that a recipe places, by what an engine collides with (cave/tread.c).
#include "cave/tread.h"
#include "service/body.h"

static double r2(float x) { return round((double)x * 100.) / 100.; }
static Tree *at_(Mem *m, V3 p) { Tree *l = jot_list(m); for (int k = 0; k < 3; k++) jot_push(m, l, jot_real(m, r2(p.c[k]))); return l; }
static bool number(const Tree *q, const char *key, float *out, float lo, float hi) { double x; const Tree *v = jot_get(q, key); if (jot_none(v)) return true; if (!jot_f64(v, &x) || !(x >= (double)lo && x <= (double)hi)) return false; *out = (float)x; return true; }
Tree *duty_walk(Duty *a, const char *rel, const Tree *q) {
    Mem *m = a->m; V3 from; Made made; const LevelAll *level; TreadBody b = {.wide = 0.6f, .high = 1.8f, .step = 0.45f, .slope = 45.f}; V3s to = {0}; TreadBlocks all = {0};
    if (!duty_place(jot_get(q, "walk"), &from)) return WRONG(a, "walk is the place one starts at, [x, y, z], on a floor or over it");
    if (!number(q, "wide", &b.wide, 0.1f, 5.f) || !number(q, "high", &b.high, 0.3f, 10.f) || !number(q, "step", &b.step, 0.02f, 2.f) || !number(q, "slope", &b.slope, 1.f, 80.f)) return WRONG(a, "a body is wide .1 to 5, high .3 to 10 and steps up step .02 to 2 metres, and goes up to slope 1 to 80 degrees");
    const Tree *list = jot_get(q, "to"); V3 one;
    if (list->kind == JSON_LIST && list->n && list->p[0].is->kind != JSON_LIST && duty_place(list, &one)) PUSH(m, to, one);
    else if (list->kind == JSON_LIST) for (size_t i = 0; i < list->n; i++) { if (!duty_place(list->p[i].is, &one)) return WRONG(a, "to is a place [x, y, z] or a list of them"); PUSH(m, to, one); }
    if (to.n > 64) return WRONG(a, "to has 64 places at most");
    if (!duty_made(a, rel, NULL, &made) || !duty_level(a, rel, &made, &level, NULL)) return NULL;
    // Doors are open to who walks, and nobody is stopped by water.
    for (size_t i = 0; i < level->placed.n; i++) {
        const RPlaced *p = &level->placed.p[i]; const BuiltOne *o = duty_one(&made.ones, jot_word_of(m, p->mesh)); const Xf at = xf_at(p->at, p->rot);
        if (!o || recipe_is(p->kind, "Moves") || recipe_is(p->kind, "Water")) continue;
        for (size_t k = 0; k < o->built->collision.n; k++) PUSH(m, all, (TreadBlock){&o->built->collision.p[k], at});
    }
    const TreadTold t = cavern_tread(m, all.p, all.n, &b, from, to.p, to.n);
    if (t.why) return WRONG(a, "walk: %s", t.why);
    Tree *o = jot_object(m), *w = jot_object(m), *falls = jot_list(m), *ways = jot_list(m);
    jot_set(m, w, "from", at_(m, t.from)); jot_set(m, w, "floor_m2", jot_real(m, r2(t.area)));
    jot_set(m, w, "low", jot_real(m, r2(leastf(t.high, 100.f)))); jot_set(m, w, "low_at", at_(m, t.low));
    if (t.step > 0.f) { jot_set(m, w, "step", jot_real(m, r2(t.step))); jot_set(m, w, "step_at", at_(m, t.stepped)); }
    jot_set(m, w, "far", jot_real(m, r2(t.far_long))); jot_set(m, w, "far_at", at_(m, t.far));
    for (size_t i = 0; i < t.falls.n; i++) { Tree *f = jot_object(m); jot_set(m, f, "at", at_(m, t.falls.p[i])); if (t.deep.p[i] > 0.f) jot_set(m, f, "deep", jot_real(m, r2(t.deep.p[i]))); else jot_set(m, f, "deep", jot_words(m, jot_t("no floor under it"))); jot_push(m, falls, f); }
    if (falls->n) jot_set(m, w, "falls", falls);
    bool ok = true;
    for (size_t i = 0; i < t.ways.n; i++) {
        const TreadWay *y = &t.ways.p[i]; Tree *f = jot_object(m);
        jot_set(m, f, "to", at_(m, y->to)); jot_set(m, f, "there", jot_bool(m, y->there)); ok &= y->there;
        if (y->there) { jot_set(m, f, "long", jot_real(m, r2(y->long_))); jot_set(m, f, "high", jot_real(m, r2(leastf(y->high, 100.f)))); jot_set(m, f, "high_at", at_(m, y->low)); jot_set(m, f, "wide", jot_real(m, r2(y->wide))); jot_set(m, f, "wide_at", at_(m, y->narrow)); }
        jot_push(m, ways, f);
    }
    if (ways->n) { jot_set(m, w, "ways", ways); jot_set(m, w, "ok", jot_bool(m, ok)); }
    jot_set(m, o, "walk", w);
    return o;
}
