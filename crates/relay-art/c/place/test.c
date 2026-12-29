// Places by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh): recipes of places
// (said.h) are run, settled with what grows there by itself, worked out with meshes of its own, and written for an engine.
//   test all           each of them, on one thread and on three
//   test spoilt <n>    n of them with some of their numbers and words changed: refused with a reason, or laid
//   test lid           the hills round a small valley do not lie over its floor
//   test race <n>      n threads at once, with one memory of what was raised
// run: all
// run: spoilt 60
// run: lid
// threads: race 3
#include <stdio.h>
#include <stdlib.h>
#include "place/out.h"
#include "make/make.h"

static const char *const SAID[] = {
#include "place/said.h"
};
enum { MANY = sizeof SAID / sizeof *SAID };
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static void box(Mem *m, float wide_, float high, Mesh *out) {
    static const uint32_t FACES[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    V3s at = {0}; Tris t = {0};
    for (int i = 0; i < 8; i++) PUSH(m, at, v3(i & 1 ? wide_ : -wide_, i & 2 ? wide_ : -wide_, i & 4 ? high : 0.f));
    for (int f = 0; f < 12; f++) PUSH(m, t, (Tri){{FACES[f][0], FACES[f][1], FACES[f][2]}});
    *out = mesh_of_tris(m, at, t);
}
static Why thinned(void *of, Mem *m, const RShape *s, size_t most_, Mesh *out) { (void)of; (void)s; (void)most_; box(m, 1.f, 1.f, out); return NULL; }
typedef struct { Text name; Mesh mesh; RTexts mats; Box3 box; } Made;
typedef struct { Made p[64]; size_t n; } Mades;
static bool built(void *of, Text name, PlaceBuilt *out) {
    const Mades *a = of;
    for (size_t i = 0; i < a->n; i++) if (recipe_alike(a->p[i].name, name)) { *out = (PlaceBuilt){&a->p[i].mesh, a->p[i].mats, a->p[i].box.lo, a->p[i].box.hi}; return true; }
    return false;
}
typedef struct { uint64_t h; bool laid; size_t twins, files; float lid; } Came;
/// How much of the first thing, the land, lies under the hills round it, of 1: those are flat there, as high as they are in their middle.
static float lidded(const Mades *a, const PlaceLaid *out) {
    const Mesh *far_ = NULL, *land = &a->p[0].mesh; float high = 0.f, mid = 0.f, best = FLT_MAX;
    for (size_t i = 0; i < a->n; i++) if (recipe_alike(a->p[i].name, recipe_words("SM_NearHorizon"))) far_ = &a->p[i].mesh;
    if (!far_) return -1.f;
    for (size_t i = 0; i < out->placed.n; i++) if (recipe_alike(out->placed.p[i].mesh, recipe_words("SM_NearHorizon"))) high = (float)out->placed.p[i].at.c[2];
    for (size_t i = 0; i < far_->at.n; i++) { V3 q = far_->at.p[i]; float d = hypotf(q.c[0], q.c[1]); if (d < best) { best = d; mid = q.c[2]; } }
    size_t under = 0;
    for (size_t i = 0; i < land->at.n; i++) under += land->at.p[i].c[2] < high + mid;
    return (float)under / (float)land->at.n;
}
static Came lain(Mem *m, const CallHelp *help, const char *text, unsigned threads, WorldKept *kept) {
    Came c = {.h = 7}; CallStore said; CallWrong wrong = {0}; StarRules rules = star_rules();
    rules.file = "place.star";
    if (!call_eval(m, &rules, text, strlen(text), help, &said, &wrong) || !call_settle(&said, &wrong)) { c.h = more(c.h, wrong.message.p, wrong.message.n); return c; }
    const RRecipe *r = &said.recipe;
    if (!r->place) { return c; }
    static const SkyAsk SKY = {.kind = "dusk", .sun = {30.f, 6.f}, .clouds = 0.4f, .size = 1.f, .seed = 3, .power = 1.f, .aired = true, .air = {.far = 900.f, .mist = 4.f, .thick = 60.f}};
    Mades mades = {0}; WorldNeeds world = {NULL, threads, kept, thinned}; PlaceShines shine = {0};
    for (size_t i = 0; i < r->assets.n && mades.n < 64; i++) {
        const RAssetRecipe *a = &r->assets.p[i]; Made *o = &mades.p[mades.n++];
        const RGrown *g = a->parts.n ? recipe_grown(&a->parts.p[0].shape) : NULL; Mesh raw = {0};
        o->name = a->name;
        // The rest is grown by c/world's test: here a box will do.
        bool here = g && (g->what.is == GROWN_KIND_LAND || g->what.is == GROWN_KIND_PLANT || g->what.is == GROWN_KIND_WATER);
        if (!here || wild_grow(m, g, &world, &raw) || !raw.at.n) box(m, 0.4f, 0.7f, &raw);
        o->mesh = mesh_triangulate(m, &raw);
        if (a->parts.n) PUSH(m, o->mats, a->parts.p[0].mat);
        Data slot = {.kind = OF_U32, .u32 = {0}};
        SIZED(m, slot.u32, faces_of(&o->mesh));
        FILL(slot.u32, 0u);
        mesh_set(m, &o->mesh, "mat", BY_FACE, &slot);
        if (!mesh_box(&o->mesh, &o->box)) o->box = (Box3){0};
        PlaceGlows glows = {0};
        PUSH(m, glows, (PlaceGlow){v3(i % 3 ? 0.f : 20.f, 3.f, 1.f), false});
        if (o->mesh.at.n < 4000) PUSH(m, shine, (PlaceShine){a->name, stead_lamps(m, &o->mesh, &glows, threads)});
    }
    PlaceNeeds needs = {&mades, built, &SKY, &world, threads}; PlaceLaid out; PlaceWrong bad; Mem laid;
    mem_open(&laid);
    const bool lies = stead_lay(&laid, r, &needs, &out, &bad);
    // What is left of the laying is where everything stands: not the trees of all that stands there, ten times as large as it.
    size_t rows = 0;
    for (size_t i = 0; lies && i < out.strewn.n; i++) rows += out.strewn.p[i].twins.cap * sizeof *out.strewn.p[i].twins.p;
    if (mem_held(&laid) > rows + (1 << 20)) { printf("%s\n%zu bytes are held, %zu of them copies\n", text, mem_held(&laid), rows); give_up("a place that is laid holds what it was laid with"); }
    if (!lies) c.h = more(c.h, bad.message.p, bad.message.n);
    else {
        // The sky is held elsewhere: here a place is written without one.
        PlaceFiles files; JsonOut o = json_out(m, false);
        stead_written(m, recipe_words("Test"), r->place, &out, NULL, NULL, 0.f, &shine, NULL, threads, &files, &o);
        c.laid = true; c.files = files.n;
        c.h = more(c.h, o.to.p, o.to.n);
        for (size_t i = 0; i < files.n; i++) c.h = more(c.h, files.p[i].data.p, files.p[i].data.n);
        for (size_t i = 0; i < out.said.n; i++) c.h = more(c.h, out.said.p[i].p, out.said.p[i].n);
        for (size_t i = 0; i < out.placed.n; i++) c.h = more(more(c.h, &out.placed.p[i].at, sizeof(D3)), &out.placed.p[i].rot, sizeof(D3));
        c.lid = lidded(&mades, &out);
        for (size_t i = 0; i < out.strewn.n; i++) c.twins += out.strewn.p[i].twins.n;
    }
    mem_close(&laid);
    return c;
}
/// What lies on stones and boughs by itself takes a picture of each stuff: c/make's test has that.
static void bare(Star *s, Text name, Text like, RSpan span) { (void)s; (void)name; (void)like; (void)span; }
/// With a tool of its own, as one recipe at a time is all a tool does; it keeps the stuffs it has read.
static Came lie(MakeTool *tool, const char *text, unsigned threads, WorldKept *kept) {
    CallHelp *help = make_helped(tool); Mem m; mem_open(&m);
    stead_help(help); help->cover = bare;
    Came c = lain(&m, help, text, threads, kept);
    mem_close(&m);
    return c;
}
static void all(void) {
    Came sum = {.h = 1}; size_t laid = 0; WorldKept kept; MakeTool *one = make_open(&(MakeSet){.threads = 1}), *three = make_open(&(MakeSet){.threads = 3});
    wild_keep(&kept);
    for (int i = 0; i < MANY; i++) {
        if (getenv("TELL")) fprintf(stderr, "%d\n", i);
        Came a = lie(one, SAID[i], 1, NULL), b = lie(three, SAID[i], 3, &kept);
        if (a.h != b.h) { printf("%s\n", SAID[i]); give_up("one thread and three do not make the same"); }
        sum.h = more(sum.h, &a.h, 8); sum.twins += a.twins; sum.files += a.files; laid += a.laid;
    }
    wild_forget(&kept); make_close(one); make_close(three);
    printf("%d places, %zu laid, %zu copies, %zu files: %016llx\n", MANY, laid, sum.twins, sum.files, (unsigned long long)sum.h);
}
/// recipes/brook.star was drawn black for it: the hills lay 7.6 m over the stream, and only from 8 m on were they put lower.
static void lid(void) {
    MakeTool *tool = make_open(&(MakeSet){.threads = 3}); char t[600];
    for (int high = 25; high <= 55; high += 30) {
        snprintf(t, sizeof t, "tex.cover(\"Land\", \"valley\")\nland = Asset(\"SM_Land\")\nland.add(world.terrain(300, %d, \"valley\", seed=4, res=129), \"Land\")\nland.done()\n"
            "p = world.place(land, eye=(9, -8), look=(-1, 30), up=1.7)\np.sky(\"fair\", sun=(60, 40))\n", high);
        Came a = lie(tool, t, 3, NULL);
        if (getenv("TELL")) fprintf(stderr, "%d m high: %.4f of it under the hills round it\n", high, (double)a.lid);
        if (!a.laid || a.lid < 0.f) give_up("a valley with nothing round it");
        if (a.lid > 0.01f && !getenv("TELL")) give_up("the hills round a valley lie over its floor");
    }
    make_close(tool);
    printf("lid: 2 valleys, open to the sky\n");
}
static void spoilt(int n) {
    uint64_t h = 1; size_t laid = 0; static char t[8192]; MakeTool *tool = make_open(&(MakeSet){.threads = 1});
    for (int i = 0; i < n; i++) {
        uint32_t s = (uint32_t)i * 2654435761u + 5;
        const char *of = SAID[next(&s) % MANY], *from = strstr(of, "p = world.place"); size_t len_ = strlen(of), head = from ? (size_t)(from - of) : 0;
        if (len_ >= sizeof t) continue;
        memcpy(t, of, len_ + 1);
        // What is said of the place, not of its land: that is c/world/test.c's.
        for (uint32_t k = 1 + next(&s) % 5; k; k--) for (int tries = 0; tries < 50; tries++) {
            size_t at = head + 1 + next(&s) % (len_ - head - 1);
            if (t[at] >= '0' && t[at] <= '9') { t[at] = (char)('0' + next(&s) % 10); break; }
            if ((t[at] == ',' || t[at] == '=' || t[at] == ')') && next(&s) % 12 == 0) { t[at] = " -,"[next(&s) % 3]; break; }
        }
        if (getenv("TELL")) fprintf(stderr, "%d %s\n", i, t);
        Came a = lie(tool, t, 1, NULL);
        h = more(h, &a.h, 8); laid += a.laid;
    }
    make_close(tool);
    printf("%d spoilt, %zu laid: %016llx\n", n, laid, (unsigned long long)h);
}
typedef struct { WorldKept *kept; uint64_t h; } Racer;
static void *run(void *of) { Racer *r = of; MakeTool *tool = make_open(&(MakeSet){.threads = 3}); for (int i = 0; i < MANY; i += 3) { Came a = lie(tool, SAID[i], 3, r->kept); r->h = more(r->h, &a.h, 8); } make_close(tool); return NULL; }
static void race(int n) {
    WorldKept kept; pthread_t t[16]; Racer r[16];
    if (n > 16) n = 16;
    wild_keep(&kept);
    for (int i = 0; i < n; i++) { r[i] = (Racer){&kept, 1}; if (pthread_create(&t[i], NULL, run, &r[i])) give_up("no thread"); }
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (r[i].h != r[0].h) give_up("two threads did not make the same");
    wild_forget(&kept);
    printf("%d threads alike: %016llx\n", n, (unsigned long long)r[0].h);
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "all"; int n = argc > 2 ? atoi(argv[2]) : 100;
    if (!strcmp(what, "all")) all(); else if (!strcmp(what, "lid")) lid(); else if (!strcmp(what, "spoilt")) spoilt(n); else race(n);
    return 0;
}
