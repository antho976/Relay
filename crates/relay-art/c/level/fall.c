// What is let go of on a level, by c/physics, whose names and those of c/render do not go together: it is alone in this file.
#include "physics/physics.h"
#include "level/fall.h"

typedef struct { const FallThing *things; size_t n; PhAsset *made; Mem *m; } Shop;
static const char *word(Mem *m, Text t) { Bytes b = {0}; bytes_put(m, &b, t.p, t.n); bytes_put(m, &b, "", 1); return (const char *)b.p; }
static Words words(Mem *m, const RTexts *t) { Words w = {0}; for (size_t i = 0; i < t->n; i++) PUSH(m, w, word(m, t->p[i])); return w; }
static const PhAsset *built(void *of, const char *name) {
    Shop *s = of;
    for (size_t i = 0; i < s->n; i++) {
        const FallThing *t = &s->things[i];
        PhAsset *a = &s->made[i];
        if (!recipe_is(t->name, name)) continue;
        if (a->name) return a;
        Box3 box;
        if (!mesh_box(t->mesh, &box)) box = (Box3){0};
        *a = (PhAsset){.name = word(s->m, t->name), .mesh = t->mesh, .mats = words(s->m, t->mats), .lo = box.lo, .hi = box.hi, .level = t->level, .of = t};
        for (size_t k = 0; k < t->n; k++) PUSH(s->m, a->pieces, (PhPiece){t->pieces[k].mesh, words(s->m, t->pieces[k].mats), t->pieces[k].at});
        return a;
    }
    return NULL;
}
bool level_let_fall(Mem *m, RPlaceds stood, RFalls falls, const FallThing *things, size_t n, unsigned threads, RPlaceds *out, RTexts *said, RSpan *at, const char **why, const char **fix) {
    size_t cap = 0;
    Shop s = {things, n, mem_grow(m, NULL, &cap, n + 1, sizeof *s.made), m};
    const PhShop shop = {.of = &s, .built = built};
    PhLevel l; PhWrong w = {0};
    if (!phys_level(m, stood, falls, &shop, threads, &l, &w)) { *at = w.at; *why = w.why; *fix = w.fix; return false; }
    *out = l.placed;
    for (size_t i = 0; i < l.said.n; i++) { JsonOut o = json_out(m, false); json_put(&o, &l.said.p[i]); PUSH(m, *said, (Text){(const char *)o.to.p, o.to.n}); }
    return true;
}
Json level_weighed(Mem *m, const FallThing *t, const double *mass, const char *of, unsigned threads) {
    PhAsset made = {0};
    Shop s = {t, 1, &made, m};
    return phys_thing(m, built(&s, word(m, t->name)), &(PhMade){.has_mass = mass != NULL, .mass = mass ? *mass : 0., .of = of}, threads);
}
Json level_holds(Mem *m, RPlaceds placed, const FallThing *things, size_t n, double seconds, unsigned threads) {
    size_t cap = 0;
    Shop s = {things, n, mem_grow(m, NULL, &cap, n + 1, sizeof *s.made), m};
    const PhShop shop = {.of = &s, .built = built};
    return phys_holds(m, placed, &shop, seconds, threads);
}
