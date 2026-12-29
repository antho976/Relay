// What stands on shelves, by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test drawn          every design there is, large and small, new and old, said nothing, a word and too many: each dot is a colour, and a number of
//                       them all, which has to be the same for every compiler; a name that is none draws nothing
//   test spoilt <n>     n asks with words, sizes and inks at random: drawn, or refused
//   test tops <n>       where goods can stand: on a shelf's boards as they were built, on planks with seams between, not under a lid or through a wall;
//                       and n heaps of triangles, some of them with no numbers
//   test sizes <n>      each n-th kind is made and is as large as goods/sizes.star says, which is what a shelf is laid by; it stands on the ground
//   test laid           shelves, tables and crates filled each way: nothing in another, nothing past an edge, and much of it
//   test race <n>       n threads that ask one store for the same drawings
// run: drawn
// run: spoilt 120
// run: tops 150
// run: sizes 13
// run: laid
// threads: race 4
#include "make/in.h"
#include "goods/book.h"
#include "goods/litho.h"
#include "goods/tops.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#define HOW_MANY(a) (sizeof(a) / sizeof *(a))

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return (double)next(s) / 16777216.; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static LithoWord word(const char *s) { return (LithoWord){s, strlen(s)}; }
static LithoFont FONTS[2];

// ---- the drawings
static uint64_t looked(uint64_t h, const LithoPic *p) {
    for (const LithoPic *q = p; q; q = q->less) {
        if (!q->w || !q->h || q->px.n != q->w * q->h) give_up("a drawing that is not as large as it says");
        for (size_t i = 0; i < q->px.n; i++) {
            const LithoDot d = AT(q->px, i); int32_t whole[4];
            for (int k = 0; k < 4; k++) { if (!(d.c[k] >= -.001f && d.c[k] <= 1.001f)) { printf("dot %zu of %zu by %zu, %d: %g\n", i, q->w, q->h, k, (double)d.c[k]); give_up("a dot that is no colour"); } whole[k] = (int32_t)lrintf(d.c[k] * 1000.f); }
            if (q == p) h = more(h, whole, sizeof whole);
        }
        if (q->less && (q->less->w > q->w || q->less->h > q->h)) give_up("the lesser one is larger");
    }
    return h;
}
static void drawn(void) {
    static const D2 SIZES[] = {{{.06, .09}}, {{.23, .1}}, {{.002, .3}}};
    uint64_t h = 1; size_t n = 0; const char *name;
    for (size_t i = 0; (name = litho_name(i)); i++) {
        if (!litho_is(word(name))) give_up("a design that does not know its own name");
        for (int k = 0; k < 3; k++) {
            Mem m; mem_open(&m); LithoAsk a = {.kind = word(name), .size = SIZES[k], .seed = (uint32_t)k + 3, .age = k * .5, .fold = k ? .6 : 0., .fonts = FONTS};
            for (int w = 0; w < k * 6; w++) PUSH(&m, a.words, word(w ? "ripe and in syrup" : "PEACHES"));
            if (k == 2) PUSH(&m, a.inks, d3(.7, .2, .1));
            const LithoPic *p = litho_made(&m, &a, .0012);
            if (!p) { printf("%s\n", name); give_up("a design that is not drawn"); }
            h = looked(h, p); n++;
            const LithoDot in = litho_at(p, .5f, .5f, .01f), out = litho_at(p, 1.4f, .5f, .01f);
            for (int q = 0; q < 4; q++) if (!(in.c[q] >= 0.f)) give_up("read as nothing");
            if (out.c[3] > 0.f) give_up("printed past its own edge");
            mem_close(&m);
        }
    }
    Mem m; mem_open(&m);
    if (litho_is(word("cann")) || litho_made(&m, &(LithoAsk){.kind = word("cann"), .size = {{.1, .1}}, .fonts = FONTS}, 0.)) give_up("a design nobody drew");
    mem_close(&m);
    printf("%zu drawings of %zu designs: %016llx\n", n, n / 3, (unsigned long long)h);
}
static void spoilt(int n) {
    static const char LETTERS[] = "AZaz09 -\xc3\xa9\xe2\x82\xac\xff\x01%\"\\";
    size_t kinds = 0, done = 0; uint32_t s = 11; while (litho_name(kinds)) kinds++;
    for (int i = 0; i < n; i++) {
        Mem m; mem_open(&m); static char say[8][200]; LithoAsk a = {.kind = word(litho_name(next(&s) % kinds)), .seed = next(&s), .age = real(&s) * 3. - 1., .fold = real(&s) * 2. - .5, .fonts = FONTS};
        const size_t words = next(&s) % 9, inks = next(&s) % 5;
        for (size_t k = 0; k < words; k++) { const size_t len = next(&s) % (next(&s) % 5 ? 12 : 200); for (size_t c = 0; c < len; c++) say[k][c] = LETTERS[next(&s) % (sizeof LETTERS - 1)]; PUSH(&m, a.words, ((LithoWord){say[k], len})); }
        for (size_t k = 0; k < inks; k++) { D3 c; for (int q = 0; q < 3; q++) c.c[q] = real(&s); PUSH(&m, a.inks, c); }
        for (int q = 0; q < 2; q++) a.size.c[q] = exp(real(&s) * 9. - 7.);
        if (getenv("TELL")) printf("%d %s %g %g age %g fold %g\n", i, a.kind.p, a.size.c[0], a.size.c[1], a.age, a.fold);
        const LithoPic *p = litho_made(&m, &a, a.size.c[1] * (.004 + real(&s) * .02));
        if (p) { looked(1, p); done++; }
        mem_close(&m);
    }
    printf("%zu of %d drawn\n", done, n);
}

// ---- where goods can stand
static void box(Mem *m, Tri3s *to, double x0, double y0, double z0, double x1, double y1, double z1) {
    static const int FACES[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    for (int f = 0; f < 12; f++) { Tri3 t; for (int k = 0; k < 3; k++) { const int c = FACES[f][k]; t.p[k] = v3((float)(c & 1 ? x1 : x0), (float)(c & 2 ? y1 : y0), (float)(c & 4 ? z1 : z0)); } PUSH(m, *to, t); }
}
static bool top_at(const GoodsTops *t, double z, double wide_, double deep, double high) {
    for (size_t i = 0; i < t->n; i++) {
        const GoodsTop *p = &t->p[i];
        if (fabs(p->z - z) < .003 && fabs(p->hi.c[0] - p->lo.c[0] - wide_) < .05 && fabs(p->hi.c[1] - p->lo.c[1] - deep) < .05 && (high > 8. ? p->high > 8. : fabs(p->high - high) < .03)) return true;
    }
    return false;
}
static void tops(int n) {
    Mem m; mem_open(&m); Tri3s shelf = {0}, planks = {0}, walled = {0}; GoodsTops t = {0};
    // Two sides, four boards.
    box(&m, &shelf, -.52, 0., 0., -.5, .3, 1.8); box(&m, &shelf, .5, 0., 0., .52, .3, 1.8);
    for (int i = 0; i < 4; i++) box(&m, &shelf, -.5, 0., .1 + i * .4, .5, .3, .12 + i * .4);
    goods_tops(&m, &shelf, &t);
    for (int i = 0; i < 4; i++) if (!top_at(&t, .12 + i * .4, 1., .3, i < 3 ? .38 : 9.)) give_up("a board of a shelf is not found");
    for (size_t i = 0; i < t.n; i++) if (t.p[i].z < .11) give_up("under the lowest board nothing can stand");
    // A table of five planks with 6 mm between them is one top, as high as its highest plank.
    for (int i = 0; i < 5; i++) box(&m, &planks, -.8, -.4 + i * .16, .7, .8, -.246 + i * .16, i == 2 ? .7415 : .74);
    t = (GoodsTops){0}; goods_tops(&m, &planks, &t);
    if (t.n < 1 || !top_at(&t, .7415, 1.6, .8, 9.)) give_up("planks with seams are not one top");
    // What stands up in the middle parts it.
    box(&m, &walled, -.5, -.3, .4, .5, .3, .42); box(&m, &walled, -.01, -.3, .42, .01, .3, .7);
    t = (GoodsTops){0}; goods_tops(&m, &walled, &t);
    for (size_t i = 0; i < t.n; i++) if (t.p[i].lo.c[0] < -.03 && t.p[i].hi.c[0] > .03 && t.p[i].z < .5) give_up("goods would stand through a wall");
    if (!top_at(&t, .42, .49, .6, 9.)) give_up("beside a wall is no room");
    mem_close(&m);
    uint32_t s = 5; size_t many = 0;
    static const float ODD[] = {0.f, -0.f, 1e-30f, 1e30f, -1e30f, INFINITY, NAN};
    for (int i = 0; i < n; i++) {
        mem_open(&m); Tri3s all = {0}; t = (GoodsTops){0};
        const size_t k = next(&s) % 40; const double large = exp(real(&s) * 12. - 8.); const bool odd = next(&s) % 3 == 0;
        for (size_t q = 0; q < k; q++) {
            Tri3 a; const bool lies = next(&s) % 2; const double z = real(&s) * large;
            for (int c = 0; c < 3; c++) for (int x = 0; x < 3; x++) a.p[c].c[x] = odd && next(&s) % 12 == 0 ? ODD[next(&s) % HOW_MANY(ODD)] : (float)(x == 2 && lies ? z : (real(&s) - .5) * large);
            PUSH(&m, all, a);
        }
        goods_tops(&m, &all, &t);
        for (size_t q = 0; q < t.n; q++) {
            const GoodsTop *p = &t.p[q];
            if (!(p->hi.c[0] > p->lo.c[0] && p->hi.c[1] > p->lo.c[1] && p->high > 0. && isfinite(p->z))) { printf("heap %d of %zu: %g to %g, %g to %g, at %g, free %g\n", i, all.n, p->lo.c[0], p->hi.c[0], p->lo.c[1], p->hi.c[1], p->z, p->high); give_up("a place that is none"); }
            if (q && p->z < t.p[q - 1].z - 1e-6) give_up("not the lowest first");
        }
        many += t.n; mem_close(&m);
    }
    printf("a shelf, a table and a wall; %zu places on %d heaps\n", many, n);
}

// ---- the goods themselves, as a recipe has them
typedef struct { Text name; double at[5]; } Sized;
LIST(Sized, Sizeds);
/// The table as goods/sizes.star has it.
static Sizeds table(Mem *m) {
    const Text all = goods_book(); Sizeds out = {0}; const char *end = all.p + all.n, *p = memmem(all.p, all.n, "\nSIZES = {", 10);
    if (!p) give_up("the book has no table of sizes");
    for (p += 10; p < end && *p != '}';) {
        if (*p != '"') { p++; continue; }
        const char *to = memchr(p + 1, '"', (size_t)(end - p - 1)); Sized o = {.name = {p + 1, (size_t)(to - p - 1)}}; char *q = (char *)(uintptr_t)strchr(to, '(');
        for (int k = 0; k < 5; k++) o.at[k] = strtod(q + 1, &q);
        PUSH(m, out, o); p = q + 1;
    }
    return out;
}
static CallStore *run(Mem *m, const CallHelp *help, const char *text) {
    size_t cap = 0; CallStore *said = mem_grow(m, NULL, &cap, 1, sizeof *said); CallWrong wrong = {0}; StarRules rules = star_rules(); rules.file = "goods.star";
    if (!call_eval(m, &rules, text, strlen(text), help, said, &wrong)) { printf("%.*s\n%.*s\n", (int)wrong.message.n, wrong.message.p, (int)wrong.fix.v.n, wrong.fix.v.p); give_up("a recipe of goods is refused"); }
    return said;
}
/// Its corners, from the shapes themselves.
static void corners(MakeNeeds *by, const RAssetRecipe *a, D3 *lo, D3 *hi) {
    *lo = d3(9e9, 9e9, 9e9); *hi = d3(-9e9, -9e9, -9e9);
    for (size_t i = 0; i < a->parts.n; i++) {
        Mem m; mem_open(&m); Mesh mesh = {0}; Box3 b; const Shape shape = make_shape(&m, &a->parts.p[i].shape, &by->kit); Why why = shape_mesh(&m, &shape, &by->by, &mesh);
        if (why) { printf("%.*s: %s\n", (int)a->name.n, a->name.p, why); give_up("a part of goods is refused"); }
        for (size_t q = 0; q < mesh.at.n; q++) mesh.at.p[q] = xf_point(&a->parts.p[i].xf, mesh.at.p[q]);
        if (mesh_box(&mesh, &b)) for (int k = 0; k < 3; k++) { lo->c[k] = least(lo->c[k], (double)b.lo.c[k]); hi->c[k] = most(hi->c[k], (double)b.hi.c[k]); }
        mem_close(&m);
    }
}
static void sizes(size_t every) {
    MakeTool *tool = make_open(&(MakeSet){.threads = 1}); const CallHelp *help = make_helped(tool); Mem all; mem_open(&all); const Sizeds t = table(&all); size_t n = 0, off = 0;
    if (t.n < 200) give_up("a table of sizes with little in it");
    for (size_t i = every / 2; i < t.n; i += every) {
        const Sized *o = &t.p[i]; Mem m; mem_open(&m); char text[300]; MakeNeeds needs; D3 lo, hi; bool bad = false;
        snprintf(text, sizeof text, "a = Asset(\"SM_A\")\na.add(room.goods(\"%.*s\", seed=%zu))\na.done()\n", (int)o->name.n, o->name.p, i % 4 + 1);
        const CallStore *said = run(&m, help, text);
        make_needs(&needs, tool, 1); corners(&needs, &said->recipe.assets.p[0], &lo, &hi); make_needs_done(&needs);
        // Not larger than what is kept free for it, and not much smaller: a ball is a small one by another seed.
        for (int k = 0; k < 3; k++) { const double is = hi.c[k] - lo.c[k], told_ = o->at[k]; bad |= is > told_ * 1.03 + .003 || is < told_ * .2; }
        bad |= fabs(lo.c[2]) > .0045;
        if (bad) { printf("%.*s: %.3f %.3f %.3f from %.3f, the table says %.3f %.3f %.3f\n", (int)o->name.n, o->name.p, hi.c[0] - lo.c[0], hi.c[1] - lo.c[1], hi.c[2] - lo.c[2], lo.c[2], o->at[0], o->at[1], o->at[2]); off++; }
        n++; mem_close(&m);
    }
    mem_close(&all); make_close(tool);
    if (off) give_up("goods that are not as large as goods/sizes.star says");
    printf("%zu of %zu kinds are as large as the table says\n", n, t.n);
}

// ---- many of them laid
typedef struct { double x, y, c, s, w, d, z0, z1; bool flat; } Lain;
LIST(Lain, Lains);
/// How far two go into each other, seen from above, by the four ways their sides look; 0 or less: not at all.
static double into(const Lain *a, const Lain *b) {
    const double dx = b->x - a->x, dy = b->y - a->y, ways[4][2] = {{a->c, a->s}, {-a->s, a->c}, {b->c, b->s}, {-b->s, b->c}}; double by = 9.;
    for (int i = 0; i < 4; i++) {
        const double u = ways[i][0], v = ways[i][1];
        by = least(by, a->w * fabs(u * a->c + v * a->s) + a->d * fabs(v * a->c - u * a->s) + b->w * fabs(u * b->c + v * b->s) + b->d * fabs(v * b->c - u * b->s) - fabs(dx * u + dy * v));
    }
    return by;
}
static void laid(void) {
    static const struct { const char *of, *how; double w, d; size_t least; } ON[] = {
    {"grocer", "rows", .9, .4, 8}, {"tavern", "loose", 1.2, .7, 6}, {"workshop", "loose", .8, .5, 3}, {"bar", "rows", .6, .3, 4}, {"soda", "rows", .4, .3, 12}, {"apple", "heap", .5, .4, 6}};
    MakeTool *tool = make_open(&(MakeSet){.threads = 1}); const CallHelp *help = make_helped(tool); size_t many = 0, kinds = 0;
    for (size_t i = 0; i < HOW_MANY(ON); i++) {
        Mem m; mem_open(&m); char text[300]; MakeNeeds needs; Lains all = {0};
        snprintf(text, sizeof text, "room.stock(\"A\", (%g, %g, .5), \"%s\", at=(0, 0, 0), how=\"%s\", seed=%zu)\n", ON[i].w, ON[i].d, ON[i].of, ON[i].how, i);
        const CallStore *said = run(&m, help, text); const RRecipe *r = &said->recipe; D3s lo = {0}, hi = {0};
        make_needs(&needs, tool, 1);
        for (size_t k = 0; k < r->assets.n; k++) { D3 a, b; corners(&needs, &r->assets.p[k], &a, &b); PUSH(&m, lo, a); PUSH(&m, hi, b); }
        make_needs_done(&needs);
        for (size_t k = 0; k < r->placed.n; k++) {
            const RPlaced *p = &r->placed.p[k]; size_t is = 0;
            while (is < r->assets.n && !recipe_alike(r->assets.p[is].name, p->mesh)) is++;
            if (is == r->assets.n) give_up("something is put there that is not made");
            const D3 a = lo.p[is], b = hi.p[is]; const double t = p->rot.c[2] * M_PI / 180., c = cos(t), s = sin(t), x = (a.c[0] + b.c[0]) / 2., y = (a.c[1] + b.c[1]) / 2.;
            const Lain o = {p->at.c[0] + x * c - y * s, p->at.c[1] + x * s + y * c, c, s, (b.c[0] - a.c[0]) / 2., (b.c[1] - a.c[1]) / 2., p->at.c[2] + a.c[2], p->at.c[2] + b.c[2], fabs(p->rot.c[0]) + fabs(p->rot.c[1]) < .5};
            if (p->at.c[2] < .5 - .02) give_up("goods below what they stand on");
            if (o.flat) for (int q = 0; q < 4; q++) {
                const double u = q & 1 ? o.w : -o.w, v = q & 2 ? o.d : -o.d;
                if (fabs(o.x + u * c - v * s) > ON[i].w / 2. + .025 || fabs(o.y + u * s + v * c) > ON[i].d / 2. + .025) { printf("%s, %s: %.*s\n", ON[i].of, ON[i].how, (int)p->mesh.n, p->mesh.p); give_up("goods stand past the edge"); }
            }
            PUSH(&m, all, o);
        }
        for (size_t a = 0; a < all.n; a++) for (size_t b = 0; b < a; b++) {
            const Lain *p = &all.p[a], *q = &all.p[b];
            if (p->flat && q->flat && least(p->z1, q->z1) - most(p->z0, q->z0) > .006 && into(p, q) > .008) {
                const Text n = r->placed.p[a].mesh, o = r->placed.p[b].mesh;
                printf("%s, %s: %.*s and %.*s, %.3f\n", ON[i].of, ON[i].how, (int)n.n, n.p, (int)o.n, o.p, into(p, q)); give_up("goods stand in one another");
            }
        }
        if (all.n < ON[i].least) { printf("%s, %s: %zu\n", ON[i].of, ON[i].how, all.n); give_up("little was put there"); }
        many += all.n; kinds += r->assets.n; mem_close(&m);
    }
    make_close(tool);
    printf("%zu places filled with %zu things of %zu kinds\n", HOW_MANY(ON), many, kinds);
}

typedef struct { Lithos *all; uint64_t h; } Asks;
static void *ask(void *of) {
    Asks *a = of; const char *name; a->h = 1;
    for (size_t i = 0; (name = litho_name(i)); i++) {
        const LithoPic *p = litho_find(a->all, &(LithoAsk){.kind = word(name), .size = {{.06, .08}}, .seed = 2}, name, .002);
        if (!p) give_up("a design that is not drawn");
        a->h = more(a->h, p->px.p, p->px.n * sizeof *p->px.p);
    }
    return NULL;
}
static void race(size_t n) {
    Mem m; mem_open(&m); Lithos *all = litho_open(&m, &FONTS[0], &FONTS[1]); pthread_t t[16]; Asks a[16];
    if (n > 16) n = 16;
    for (size_t i = 0; i < n; i++) { a[i] = (Asks){all, 0}; if (pthread_create(&t[i], NULL, ask, &a[i])) give_up("no thread"); }
    for (size_t i = 0; i < n; i++) { pthread_join(t[i], NULL); if (a[i].h != a[0].h) give_up("two threads were given different drawings"); }
    litho_close(all); mem_close(&m);
    printf("%zu threads, one store\n", n);
}
int main(int n, char **a) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char *what = n > 1 ? a[1] : ""; const int k = n > 2 ? atoi(a[2]) : 1;
    FONTS[0] = (LithoFont){make_fonts.serif.p, make_fonts.serif.n}; FONTS[1] = (LithoFont){make_fonts.sans.p, make_fonts.sans.n};
    if (!strcmp(what, "drawn")) drawn(); else if (!strcmp(what, "spoilt")) spoilt(k); else if (!strcmp(what, "tops")) tops(k); else if (!strcmp(what, "sizes")) sizes((size_t)(k > 0 ? k : 1));
    else if (!strcmp(what, "laid")) laid(); else if (!strcmp(what, "race")) race((size_t)k); else { printf("test drawn | spoilt <n> | tops <n> | sizes <n> | laid | race <n>\n"); return 1; }
    return 0;
}
