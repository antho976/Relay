// Marks by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh): the pictures of each
// kind, where marks come to lie, and what is refused. What an engine is handed: service/test.c.
//   test sheets        each kind in each of its sorts, drawn on one thread and on three: the same, something there and never all of it
//   test lies          recipes laid, each mark where its rule wants it: at a wall's foot, under a sill, on the floor and not the roof ..
//   test refused       what no mark can be made of or laid on, and the words that say so
//   test spoilt <n>    n recipes with one number or word changed: refused with a reason, or laid
//   test skins         a skin over a wide level comes in pieces, and none is lost
//   test race <n>      n threads that draw and lay at once with one tool
// run: sheets
// run: lies
// run: refused
// run: spoilt 60
// run: skins
// threads: race 3
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "ask/made.h"
#include "decal/kinds.h"
#include "decal/lie.h"
#include "file/png.h"
#include "level/made.h"
#include "make/make.h"

#define COUNT(a) (sizeof(a) / sizeof *(a))
#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }

// ---- the pictures
/// A sheet of each sort of a kind, all the pictures of them, and how much of each sheet is covered, summed up in `cover`.
static uint64_t drawn(MakeTool *t, const DecalKind *k, size_t *sorts, float *least_, float *most_) {
    Mem m;
    MakeFiles o;
    MakeNotes notes;
    MakeWrong no = {0};
    Wrong w;
    uint64_t h = 7;
    mem_open(&m);
    char text[1024] = "";
    for (*sorts = 0; *sorts < COUNT(k->like) && k->like[*sorts]; ++*sorts) {
        const size_t at = strlen(text);
        snprintf(text + at, sizeof text - at, "tex.decal('T_%zu', '%s', like='%s', n=2, size=256, age=.4%s)\n", *sorts, k->name, k->like[*sorts], strcmp(k->name, "own") ? "" : ", mat=tex.like('rust')");
    }
    if (!make_recipe(t, &m, &(MakeAsk){.file = "marks.star", .text = text, .n = strlen(text)}, &o, &notes, &no)) SAY("%s is not drawn: %s\n", k->name, no.message);
    if (o.n < 3 * *sorts) SAY("%zu pictures of %zu sorts of %s\n", o.n, *sorts, k->name);
    *least_ = 1.f; *most_ = 0.f;
    for (size_t i = 0; i < o.n; i++) {
        h = more(more(h, o.p[i].name, strlen(o.p[i].name)), o.p[i].b.p, o.p[i].b.n);
        if (!strstr(o.p[i].name, "_BC.png")) continue;
        Png px;
        if (!png_rgba(&m, o.p[i].b.p, o.p[i].b.n, &px, &w)) SAY("%s: %s\n", o.p[i].name, w.why);
        double all = 0.;
        const size_t n = (size_t)px.wide * px.high;
        for (size_t j = 0; j < n; j++) all += (double)px.px.p[j * 4 + 3];
        const float is = (float)(all / 255. / (double)n);
        *least_ = leastf(*least_, is); *most_ = mostf(*most_, is);
    }
    mem_close(&m);
    return h;
}
static void sheets(void) {
    MakeTool *one = make_open(&(MakeSet){.threads = 1}), *three = make_open(&(MakeSet){.threads = 3});
    size_t all = 0;
    for (size_t i = 0; i < decal_many; i++) {
        size_t n;
        float lo, hi;
        const uint64_t h = drawn(one, &decal_kinds[i], &n, &lo, &hi);
        if (!(lo > .002f) || !(hi < .97f)) SAY("%s covers %g to %g of its sheets\n", decal_kinds[i].name, (double)lo, (double)hi);
        if (drawn(three, &decal_kinds[i], &n, &lo, &hi) != h) SAY("%s is another on three threads\n", decal_kinds[i].name);
        all += n;
    }
    make_close(one);
    make_close(three);
    printf("%zu sorts of %zu kinds, the same on three threads\n", all, decal_many);
}

// ---- where they lie
typedef struct { bool laid; size_t lots, marks; uint64_t h; char why[240], said[400]; DecalLots got; } Came;
/// Everything of the recipe, in `m`; its marks as the level has them.
static Came laid(MakeTool *t, Mem *m, const char *text) {
    Came c = {.h = 7};
    AskWrong unread = {0};
    LevelWrong wrong = {0};
    LevelAll l = {0};
    const RRecipe *r;
    const AskMaker maker = ask_maker(t);
    if (!maker.recipe(maker.of, m, "walls.star", text, strlen(text), &r, &unread)) { snprintf(c.why, sizeof c.why, "%s", unread.message); return c; }
    LevelMade *b = level_made(m, t, NULL, r, &wrong);
    if (!b || !level_make(m, b, r, &l, &wrong)) { snprintf(c.why, sizeof c.why, "%.*s", (int)wrong.message.n, wrong.message.p); level_made_done(b); return c; }
    c.laid = true;
    c.got = l.marks;
    c.lots = l.marks.n;
    for (size_t i = 0; i < l.marks.n; i++) {
        const DecalLot *o = &l.marks.p[i];
        c.marks += o->laid.n;
        if (o->at.n % 3 || o->at.n != o->normal.n || o->at.n != o->uv.n) SAY("a skin with %zu places, %zu normals, %zu uvs\n", o->at.n, o->normal.n, o->uv.n);
        c.h = more(more(more(c.h, o->at.p, o->at.n * sizeof *o->at.p), o->normal.p, o->normal.n * sizeof *o->normal.p), o->uv.p, o->uv.n * sizeof *o->uv.p);
        for (size_t k = 0; k < o->laid.n; k++) {
            const DecalLaid *d = &o->laid.p[k];
            if (!(fabsf(dot(d->right, d->up)) < 1e-3f) || !(fabsf(dot(d->up, d->out)) < 1e-3f) || !(fabsf(len(d->out) - 1.f) < 1e-3f)) SAY("mark %zu lies askew\n", k);
            c.h = more(c.h, &d->at, sizeof d->at);
        }
    }
    level_made_done(b);
    return c;
}
// A room of 6 by 6 metres whose walls stand from z = 0, with a floor under it and a roof over it, and a shelf at 1.5 m that juts out of the wall at y = 3.
#define ROOM "g = Asset('SM_Ground')\ng.box((20, 20, .2), at=(0, 0, -.1), mat='Asphalt')\ng.done()\nw = Asset('SM_Wall')\nw.box((6, .3, 3), at=(0, 3.15, 1.5), mat='Plaster')\n" \
    "w.box((6, .3, .2), at=(0, 2.85, 1.5), mat='Oak')\nw.done()\no = Asset('SM_Roof')\no.box((6, 6, .2), at=(0, 0, 3.1), mat='Oak')\no.done()\nput(g, (0, 0, 0))\nput(w, (0, 0, 0))\nput(o, (0, 0, 0))\n"
static const V3 *first(const Came *c, size_t lot) { if (!c->laid || lot >= c->got.n || !c->got.p[lot].laid.n) SAY("no marks: %s\n", c->why); return &c->got.p[lot].laid.p[0].at; }
static bool about(float a, float b, float off) { return fabsf(a - b) <= off; }
#define WANT(yes, ...) do { if (!(yes)) SAY(__VA_ARGS__); } while (0)
/// Everything of it is over what it lies on by no more than this, on that side: no corner of a skin hangs in the air.
static float over(const DecalLot *l, int axis, float at) { float o = 0.f; for (size_t i = 0; i < l->at.n; i++) o = mostf(o, fabsf(l->at.p[i].c[axis] - at)); return o; }
static void lies(void) {
    MakeTool *t = make_open(&(MakeSet){.threads = 1}), *three = make_open(&(MakeSet){.threads = 3});
    static const char *const SAID[] = {
        ROOM "s = tex.decal('T_B', 'blood', n=2, size=256)\nput(s, at=(0, 3, 2.2))\nput(s, at=(0, 0, 1), way=(0, 1, 0))\nput(s, at=(1, 1))\n",
        ROOM "put(tex.decal('T_F', 'dirt', like='foot', n=2, size=256), n=5, where='foot')\n",
        ROOM "put(tex.decal('T_U', 'leak', n=2, size=256, wide=.4), n=3, where='under')\n",
        ROOM "put(tex.decal('T_C', 'dirt', n=2, size=256, wide=.5), n=12, where='ceiling')\n",
        ROOM "put(tex.decal('T_S', 'footprint', n=2, size=256), along=[(-4, -2), (4, -2)])\n",
        ROOM "put(tex.decal('T_L', 'line', like='dashed', n=1, size=256), along=[(-9, -5), (9, -5)])\n",
        ROOM "put(tex.decal('T_H', 'bullet', n=4, size=256), at=(1, 3, 2.3), n=20, round=.6)\n",
        ROOM "put(tex.decal('T_M', 'moss', n=2, size=256, wide=.4), n=30, near={w: .8}, off={o: 0.1}, on=g)\n",
        ROOM "put(tex.decal('T_O', 'own', mat=tex.like('rust'), n=2, size=256), at=(0, 3, 2.2), wide=.5, turn=90, pick=1)\n",
        ROOM "s = tex.decal('T_G', 'poster', like='wanted', n=2, size=256)\nput(s, at=(-1, 3, .8))\nput(tex.decal('T_H2', 'blood', n=1, size=128), at=(-1, 3, .8), wide=.2)\nput(s, at=(1, 3, .8))\n",
        // An iron strap with its edges taken off, and what is pointed at lies in the strap, or just below its edge.
        ROOM "k = Asset('SM_Strap'); k.box((2, .03, .08), at=(0, 0, 0), bev=.012, mat='Iron'); k.done()\nput(k, (0, 2.985, .7))\ns = tex.decal('T_W', 'writing', text='OUT', size=256, wide=.8)\nput(s, at=(0, 2.99, .7))\nput(s, at=(0, 2.95, .64))\n",
    };
    Mem m;
    mem_open(&m);
    Came c[COUNT(SAID)];
    size_t all = 0;
    for (size_t i = 0; i < COUNT(SAID); i++) {
        c[i] = laid(t, &m, SAID[i]);
        if (!c[i].laid) SAY("recipe %zu is refused: %s\n", i, c[i].why);
        if (laid(three, &m, SAID[i]).h != c[i].h) SAY("recipe %zu lies elsewhere on three threads\n", i);
        all += c[i].marks;
    }
    const DecalLot *l = &c[0].got.p[0];
    first(&c[0], 0);
    WANT(l->laid.n == 3, "of three marks %zu lie\n", l->laid.n);
    WANT(about(l->laid.p[0].at.c[1], 3.f, .01f) && l->laid.p[0].out.c[1] < -.99f, "at= on the wall lies at y %g\n", (double)l->laid.p[0].at.c[1]);
    WANT(about(l->laid.p[1].at.c[1], 3.f, .01f) && about(l->laid.p[1].at.c[2], 1.f, .01f), "way= goes through the wall to y %g\n", (double)l->laid.p[1].at.c[1]);
    WANT(about(l->laid.p[2].at.c[2], 0.f, .01f), "(x, y) under a roof lies at z %g, not on the floor\n", (double)l->laid.p[2].at.c[2]);
    l = &c[1].got.p[0];
    first(&c[1], 0);
    for (size_t i = 0; i < l->at.n; i++) WANT(l->at.p[i].c[2] < 1.4f, "dirt at the foot goes up to %g\n", (double)l->at.p[i].c[2]);
    for (size_t i = 0; i < l->laid.n; i++) { const DecalLaid *d = &l->laid.p[i]; WANT(about(d->at.c[2], d->tall * .5f, .06f), "dirt %g high has its middle at %g, not at the foot\n", (double)d->tall, (double)d->at.c[2]); }
    l = &c[2].got.p[0];
    first(&c[2], 0);
    for (size_t i = 0; i < l->laid.n; i++) { const DecalLaid *d = &l->laid.p[i]; const float top = d->at.c[2] + d->tall * .5f; WANT(about(top, 1.4f, .08f) || about(top, 3.f, .08f), "what runs down begins at %g, under nothing\n", (double)top); }
    l = &c[3].got.p[0];
    first(&c[3], 0);
    // Under the roof and under the shelf, never under the ground.
    for (size_t i = 0; i < l->laid.n; i++) WANT(l->laid.p[i].at.c[2] > 1.f && l->laid.p[i].out.c[2] < -.99f, "a ceiling at %g\n", (double)l->laid.p[i].at.c[2]);
    l = &c[4].got.p[0];
    first(&c[4], 0);
    WANT(l->laid.n >= 8 && l->laid.n <= 16, "%zu steps over 8 metres\n", l->laid.n);
    for (size_t i = 1; i < l->laid.n; i++) WANT((l->laid.p[i].at.c[1] + 2.f) * (l->laid.p[i - 1].at.c[1] + 2.f) < 0.f, "step %zu is of the same foot as the last\n", i);
    WANT(over(l, 2, 0.f) < .01f, "a step in the air\n");
    l = &c[5].got.p[0];
    first(&c[5], 0);
    // 3.6 metres of line, for its .18 of width, and half as much again of none.
    float gap = 0.f;
    for (size_t i = 1; i < l->laid.n; i++) gap = mostf(gap, l->laid.p[i].at.c[0] - l->laid.p[i - 1].at.c[0] - l->laid.p[i].tall);
    WANT(about(gap, 5.4f, .5f), "%g m between dashes\n", (double)gap);
    l = &c[6].got.p[0];
    first(&c[6], 0);
    WANT(l->laid.n == 20, "%zu of 20 holes\n", l->laid.n);
    for (size_t i = 0; i < 20; i++) WANT(len(sub(l->laid.p[i].at, v3(1.f, 3.f, 2.3f))) < .75f, "a hole %g m from the middle\n", (double)len(sub(l->laid.p[i].at, v3(1.f, 3.f, 2.3f))));
    l = &c[7].got.p[0];
    first(&c[7], 0);
    WANT(over(l, 2, 0.f) < .01f, "on=g and %g m off it\n", (double)over(l, 2, 0.f));
    for (size_t i = 0; i < l->laid.n; i++) WANT(l->laid.p[i].at.c[1] > 1.8f && l->laid.p[i].at.c[1] < 4.2f, "moss %g m along, away from the wall\n", (double)l->laid.p[i].at.c[1]);
    l = &c[8].got.p[0];
    first(&c[8], 0);
    WANT(l->laid.p[0].pick == 1 && about(l->laid.p[0].wide, .5f, 1e-4f) && fabsf(l->laid.p[0].up.c[0]) > .99f, "pick, wide and turn are not kept\n");
    l = &c[10].got.p[0];
    first(&c[10], 0);
    for (size_t i = 0; i < l->laid.n; i++) WANT(l->laid.p[i].out.c[1] < -.99f && l->laid.p[i].up.c[2] > .99f, "writing at a strap on a wall looks to (%g, %g, %g)\n", (double)l->laid.p[i].out.c[0], (double)l->laid.p[i].out.c[1], (double)l->laid.p[i].out.c[2]);
    // What is put later lies higher, a sheet at a time.
    WANT(c[9].lots == 2 && c[9].marks == 3, "%zu sheets, %zu marks\n", c[9].lots, c[9].marks);
    mem_close(&m);
    make_close(t);
    make_close(three);
    printf("%zu recipes, %zu marks, each where it is to lie\n", COUNT(SAID), all);
}

// ---- what is not to be had
static const char *const NOT[][2] = {
    {"tex.decal('T', 'blod')\n", "did you mean \"blood\""}, {"tex.decal('T', 'boot')\n", "like=\"boot\""}, {"tex.decal('T', 'blood', like='splatt')\n", "did you mean \"splat\""},
    {"tex.decal('T', 'blood', text='A')\n", "is for what has words"}, {"tex.decal('T', 'own')\n", "mat=tex.like"}, {"tex.decal('T', 'blood', mat=tex.like('rust'))\n", "kind \"own\""},
    {"tex.decal('T', 'blood', n=65)\n", "1 to 64"}, {"tex.decal('T', 'blood', wide=90)\n", ".01 to 40"}, {"tex.decal('T', 'blood', size=500)\n", "power of two"},
    {"tex.decal('T', 'crack', n=64, size=64)\n", "too small to be seen"}, {"tex.decal('T', 'blood')\ntex.decal('T', 'dirt')\n", "already a tile"},
    {ROOM "put(tex.decal('T', 'poster', size=256), at=(1, 1))\n", "goes on a wall"}, {ROOM "put(tex.decal('T', 'blood', size=256))\n", "says where"},
    {ROOM "put(tex.decal('T', 'blood', size=256), at=(0, 0, 1.5))\n", "nothing is within a metre"}, {ROOM "put(tex.decal('T', 'blood', size=256), at=(0, 0, 1), way=(0, 0, 0))\n", "no length"},
    {ROOM "put(tex.decal('T', 'blood', size=256), at=(0, -2, 1), way=(0, -1, 0))\n", "hits nothing"}, {ROOM "put(tex.decal('T', 'blood', size=256), at=(1, 1), pick=99)\n", "which of the sheet"},
    {ROOM "put(tex.decal('T', 'blood', size=256), n=3, near='SM_Tree')\n", "SM_Tree"}, {ROOM "put(tex.decal('T', 'blood', size=256), n=3, where='celing')\n", "ceiling"},
    {ROOM "put(tex.decal('T', 'blood', size=256), along=[(1, 1), (1, 1)])\n", "goes nowhere"}, {ROOM "put(tex.decal('T', 'blood', size=256), n=2, wide=60)\n", "found no place"},
    {ROOM "put(tex.decal('T', 'blood', size=256), along=[(0, 0), (9, 0)], every=.001)\n", "more than 4096"}, {"put(tex.decal('T', 'blood', size=256), at=(1, 1))\n", "T"},
};
static void refused(void) {
    MakeTool *t = make_open(&(MakeSet){.threads = 1});
    for (size_t i = 0; i < COUNT(NOT); i++) {
        Mem m;
        mem_open(&m);
        const Came c = laid(t, &m, NOT[i][0]);
        if (c.laid) SAY("%s\nis not refused\n", NOT[i][0]);
        if (!strstr(c.why, NOT[i][1])) SAY("%s\nis refused with other words than \"%s\": %s\n", NOT[i][0], NOT[i][1], c.why);
        mem_close(&m);
    }
    make_close(t);
    printf("%zu refused, each with its reason\n", COUNT(NOT));
}
static void spoilt(int n) {
    static const char *const SAID[] = {
        "s = tex.decal('T_B', 'blood', n=2, size=256, wide=.8, age=.3, seed=1)\nput(s, at=(1, 3, 2.2), turn=20, wide=.6, pick=1)\nput(s, at=(1, 1, 1), way=(0, 1, 0), n=6, round=.8)\n",
        "s = tex.decal('T_D', 'dirt', n=2, size=256)\nput(s, n=9, where='foot', near={w: 2}, off={o: .2}, seed=4)\nput(s, per_m2=.2, where='wall', wide=.5)\n",
        "s = tex.decal('T_F', 'footprint', n=2, size=256)\nput(s, along=[(1, 1), (2, -2), (-3, -2)], every=.6)\nput(tex.decal('T_L', 'line', n=1, size=64), along=[(3, 1, 0), (5, 1, 0)])\n",
    };
    static const char *const ODD[] = {"0", "-1", "7", "None", "''", "[]", ".01", "1e30", "-1e-30", "(1, 2)", "float('nan')", "float('inf')"};
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    uint32_t s = 5;
    int lay = 0;
    for (int i = 0; i < n; i++) {
        const char *text = SAID[i % 3];
        const size_t len_ = strlen(text);
        char now[4096];
        size_t at = 0, end;
        do at = next(&s) % len_; while (text[at] < '0' || text[at] > '9' || (at && ((text[at - 1] >= '0' && text[at - 1] <= '9') || text[at - 1] == '_' || text[at - 1] == '.' || text[at - 1] == 'm')));
        for (end = at; text[end] >= '0' && text[end] <= '9'; end++) {}
        snprintf(now, sizeof now, "%s%.*s%s%s", ROOM, (int)at, text, ODD[next(&s) % COUNT(ODD)], text + end);
        Mem m;
        mem_open(&m);
        const Came c = laid(t, &m, now);
        if (!c.laid && !c.why[0]) SAY("%s\nis refused with no reason\n", now);
        lay += c.laid;
        mem_close(&m);
    }
    make_close(t);
    printf("%d spoilt, %d laid\n", n, lay);
}

// ---- the skin
static void skins(void) {
    Mem m;
    mem_open(&m);
    uint32_t s = 3;
    for (int wide = 10; wide <= 1000; wide *= 10) {
        DecalLot l = {.sheet = recipe_words("T_X")};
        for (int i = 0; i < 500; i++) {
            const float x = (float)(next(&s) % 1000) * .001f * (float)wide, y = (float)(next(&s) % 1000) * .001f * (float)wide;
            for (int k = 0; k < 3; k++) { PUSH(&m, l.at, v3(x + (k == 1 ? .5f : 0.f), y + (k == 2 ? .5f : 0.f), 0.f)); PUSH(&m, l.normal, v3(0.f, 0.f, 1.f)); PUSH(&m, l.uv, ((V2){{(float)(k == 1), (float)(k == 2)}})); }
        }
        const DecalSkins o = decal_skins(&m, &l, 1., .002f);
        size_t tris = 0;
        for (size_t i = 0; i < o.n; i++) {
            Box3 b; if (!mesh_box(&o.p[i], &b)) SAY("a piece of nothing\n");
            tris += o.p[i].from.n - 1;
            if (o.n > 1 && (b.hi.c[0] - b.lo.c[0] > 40.f || b.hi.c[1] - b.lo.c[1] > 40.f)) SAY("a piece is %g m wide\n", (double)(b.hi.c[0] - b.lo.c[0]));
        }
        if (tris != 500 || (wide == 10) != (o.n == 1)) SAY("%d m wide: %zu pieces, %zu triangles of 500\n", wide, o.n, tris);
    }
    if (decal_skins(&m, &(DecalLot){.sheet = recipe_words("T_X")}, 1., 0.f).n) SAY("a skin of nothing\n");
    mem_close(&m);
    printf("500 triangles in one piece and in many, none lost\n");
}
static MakeTool *SHARED;
static void *racing(void *to) {
    uint64_t *h = to;
    size_t n;
    float lo, hi;
    for (int i = 0; i < 8; i++) h[i] = drawn(SHARED, &decal_kinds[i * 3], &n, &lo, &hi);
    Mem m;
    mem_open(&m);
    const Came c = laid(SHARED, &m, ROOM "put(tex.decal('T_F', 'dirt', like='foot', n=2, size=256), n=5, where='foot')\n");
    if (!c.laid) SAY("%s\n", c.why);
    h[8] = c.h;
    mem_close(&m);
    return NULL;
}
static void race(int n) {
    pthread_t t[8];
    uint64_t h[8][9];
    if (n > 8) n = 8;
    SHARED = make_open(&(MakeSet){.threads = 2});
    for (int i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racing, h[i])) SAY("no thread\n");
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (memcmp(h[i], h[0], sizeof h[0])) SAY("thread %d has another\n", i);
    make_close(SHARED);
    printf("%d threads the same\n", n);
}
int main(int argc, char **argv) {
    const char *how = argc > 1 ? argv[1] : "sheets";
    const int n = argc > 2 ? atoi(argv[2]) : 3;
    if (!strcmp(how, "sheets")) sheets();
    else if (!strcmp(how, "lies")) lies();
    else if (!strcmp(how, "refused")) refused();
    else if (!strcmp(how, "spoilt")) spoilt(n);
    else if (!strcmp(how, "skins")) skins();
    else if (!strcmp(how, "race")) race(n);
    else SAY("sheets, lies, refused, spoilt, skins or race\n");
    return 0;
}
