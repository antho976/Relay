// Questions of a model, by themselves, for the tools that find memory errors and threads that clash (check.sh).
//   test asked <recipe> <n>    n questions of what a recipe makes, at places of all kinds, no numbers among them
//   test met 1                 things that stand a known way in one another: how deep is said, the deepest first; and where three faces share an edge
// run: asked ../tests/whole/small.star 400
// run: met 1
// threads: asked ../tests/whole/small.star 60
#include "check/check.h"
#include "query/query.h"
#include <stdio.h>
#include <stdlib.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float any(uint32_t *s) {
    static const float ODD[] = {0.f, -0.f, 1e30f, -1e30f, 1e-30f, (float)INFINITY, (float)NAN, 0.5f};
    return next(s) % 12 ? (float)(next(s) % 4000) / 1000.f - 2.f : ODD[next(s) % 8];
}
static bool embeds(const void *of, const char *name) { (void)of; return strstr(name, "Rug") != NULL; }
static int met(void) {
    static const char R[] =
        "a = Asset(\"SM_Flag\")\na.add(solid.box((1, 1, .1)), \"Stone\")\na.done()\n"
        "b = Asset(\"SM_Foot\")\nb.add(solid.box((.2, .2, .4)), \"Oak\")\nb.done()\n"
        "c = Asset(\"SM_Two\")\nc.box((.2, .2, .2), at=(0, 0, .1), mat=\"Oak\", bev=0)\nc.add(solid.box((.2, .2, .2), at=(.2, .2, .1)), \"Oak\")\nc.done()\n";
    Mem m;
    MakeWrong wrong = {0};
    BuiltRecipe r;
    BuiltOnes ones = {0};
    QueryItems items = {0};
    mem_open(&m);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!built_read(t, &m, "met.star", R, sizeof R - 1, &r, &wrong) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &wrong)) SAY("%u: %s\n", wrong.line, wrong.message);
    // The flag's top lies at .05; one foot 4 mm in it, the other 30; a third only stands on it.
    static const double UP[] = {0.246, 0.22, 0.25};
    PUSH(&m, items, query_item(&m, "flag", AT(ones, 0).built, AT(ones, 0).recipe, &(Xf){{{1., 0., 0., 0.}, {0., 1., 0., 0.}, {0., 0., 1., 0.}}}, NULL, 2));
    for (int i = 0; i < 3; i++) {
        RPlaced p = {.mesh = jot_t("SM_Foot"), .kind = {"", 0}};
        p.at.c[0] = i * 0.3 - 0.33; p.at.c[1] = 0.013; p.at.c[2] = UP[i];
        PUSH(&m, items, query_placed(&m, &p, AT(ones, 1).built, AT(ones, 1).recipe, 2));
    }
    const char *said = jot_word_of(&m, jot_text(&m, query_layout(&m, &items, NULL, 0.002f, embeds, NULL), false));
    const char *far = strstr(said, "30 mm deep"), *near = strstr(said, " 4 mm deep");
    const CheckRules rules = check_usual();
    const CheckFindings two = check_asset(&m, AT(ones, 2).built, AT(ones, 2).recipe, &rules, 2).findings;
    bool where = false;
    for (size_t i = 0; i < two.n; i++) if (!strcmp(two.p[i].check, "non_manifold")) { where = two.p[i].has_at && two.p[i].at.line >= 8 && strstr(two.p[i].message, "the first at [0.1, 0.1, 0.1]"); if (!where) printf("%s\n", two.p[i].message); }
    if (!far || !near || far > near || strstr(said, "0 mm deep") != far + 1) printf("%s\n", said);
    const bool good = far && near && far < near && where;
    make_close(t);
    mem_close(&m);
    puts(good ? "how deep and where is said" : "NOT said");
    return !good;
}
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "met")) return met();
    if (argc != 4 || strcmp(argv[1], "asked")) return 2;
    Mem m;
    Bytes b = {0};
    Wrong w;
    MakeWrong wrong = {0};
    BuiltRecipe r;
    BuiltOnes ones = {0};
    QueryItems items = {0};
    uint32_t s = 31;
    size_t answers = 0, letters = 0;
    mem_open(&m);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!file_load(&m, argv[2], 1 << 20, &b, &w)) SAY("%s\n", w.why);
    PUSH(&m, b, 0);
    b.n--;
    if (!built_read(t, &m, "small.star", (const char *)b.p, b.n, &r, &wrong) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &wrong)) SAY("%u: %s\n", wrong.line, wrong.message);
    const Xf still = xf_none();
    for (size_t i = 0; i < ones.n; i++) {
        const BuiltOne *o = &AT(ones, i);
        RPlaced p = {.mesh = jot_t(o->name), .kind = {"", 0}};
        p.at.c[0] = (double)i * 0.15;
        PUSH(&m, items, query_placed(&m, &p, o->built, o->recipe, 2));
        PUSH(&m, items, query_item(&m, o->name, o->built, o->recipe, &still, NULL, 2));
    }
    // Every one with every other is too much for the slow ones.
    QueryItems few = {0};
    for (size_t i = 0; i < items.n; i += 2) if (faces_of(&AT(items, i).world) < 3000) PUSH(&m, few, AT(items, i));
    if (!few.n) SAY("nothing was made\n");
    for (int i = atoi(argv[3]); i > 0; i--) {
        Mem own;
        mem_open(&own);
        const QueryItem *a = &AT(items, next(&s) % items.n), *c = &AT(items, next(&s) % items.n);
        V3 p, d;
        for (int k = 0; k < 3; k++) { p.c[k] = any(&s); d.c[k] = any(&s); }
        float far = any(&s), z = any(&s);
        const Tree *all[] = {query_box(&own, a), query_clearance(&own, a, c, far), query_section(&own, a, z), query_ray(&own, &items, p, d, far), query_at(&own, &items, p, far), query_nearest(&own, &items, r.recipe, "where", p, i % 2 ? &far : NULL)};
        for (size_t k = 0; k < sizeof all / sizeof *all; k++) if (all[k]) { answers++; letters += jot_text(&own, all[k], false).n; }
        if (query_across(&items, p) < 0.f || !query_missed(&own, &items, r.recipe, NULL)) SAY("nothing is said of what was missed\n");
        if (i % 40 == 0) { V3 room[2] = {v3(-1.f, -1.f, 0.f), d}; letters += jot_text(&own, query_layout(&own, &few, i % 80 ? room : NULL, i % 120 ? 0.05f : 0.f, embeds, NULL), false).n; }
        mem_close(&own);
    }
    make_close(t);
    mem_close(&m);
    printf("%zu answers\n", answers);
    return letters ? 0 : 1;
}
