// Whole figures by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh). People and
// beasts take too long for all of those: tests/c_figure.rs makes them under one (CHECK=1).
// <recipes> is a file of them; file.star:2 is the third of it alone, for a run that would take too long with all.
//   test all <recipes>          each on one thread, on eight and again: the same to the last byte
//   test fuzz <recipes> <n>     n times one of their lines, spoilt at random: made, or refused with a reason
//   test files <recipes> <n>    a body written, in a .glb, and one in a .fbx, n times cut short or changed and read: a body, or a reason
//   test race <recipes> <n>     n threads that make them at once, each with a tool of its own
//   test held <recipes> <n>     each on four threads: never more than n megabytes of ours at once. Two thirds of what it took is free to grow; before a
//                               step let go of what it made on the way (mem_keep) each took several times as much. 251 as a rule; 271 once on a busy machine,
//                               where more of the four threads' steps fell together
//   test kept <recipes> <n>     each made, put on a shelf and taken from there again: the same. What lies there n times spoilt: refused, or read whole.
//                               Then the first of them with a word of it changed: never the old one, nor its paint
//   test parts <recipes> <n>    a figure of which only some clips are asked for, or none, with nothing kept, after all of it was put on a shelf, and before:
//                               the same each time, and all of it the same after. Its body by itself put there and taken from there: nothing of it is
//                               missing, and n times spoilt it is refused, or read whole. Then with a word of it changed.
//                               A third number is one of these alone: 0 after all of it and its body, 1 before, 2 a word of it changed
//   test drafts <recipes> <n>   one that stands for a quick look: with nothing kept as it is by itself; once all of it was made with what its clothes were
//                               given for its clips, the same whatever was made of it in between; and what lies there of that n times spoilt
//   test crowd <recipes> <n>    the pictures that a crowd shares lie on the shelf by themselves: each of the crowds the same off it as before, one never with
//                               what another has on; n times spoilt they are refused, or read whole
//   test mouth <recipes>        what goes out of a close face while it is painted goes in whole pieces
//   test far <recipes>          people of few triangles stay people from far off: their outline, where hands and teeth would keep all that is left
//   test haunted <recipes>      a lid on its box, strips round a head, a head without a face, boards nailed over a hole: what the files say of them
//   test speed <recipes> <n>    the least of n times, on one thread and on eight
// run: all ../tests/c_fig/light.star
// run: all ../tests/c_fig/bones.star
// run: fuzz ../tests/c_fig/light.star 300
// run: files ../tests/c_fig/light.star 3000
// run: held ../tests/c_fig/worn.star 300
// run: kept ../tests/c_fig/light.star 40
// run: kept ../tests/c_fig/kept.star 200
// run: kept ../tests/c_fig/taken.star 20
// run: kept ../tests/c_fig/moved.star 60
// run: parts ../tests/c_fig/light.star 40
// run: parts ../tests/c_fig/swung.star:0 10
// run: parts ../tests/c_fig/swung.star:1 10
// run: parts ../tests/c_fig/swung.star:2 10 0
// run: parts ../tests/c_fig/swung.star:2 10 1
// run: parts ../tests/c_fig/swung.star:2 10 2
// run: all ../tests/c_fig/rows.star:0
// run: all ../tests/c_fig/rows.star:1
// run: all ../tests/c_fig/rows.star:2
// run: all ../tests/c_fig/listed.star
// run: drafts ../tests/c_fig/drafts.star 6
// run: crowd ../tests/c_fig/crowd.star 300
// run: mouth ../tests/c_fig/light.star
// run: all ../tests/c_fig/tight.star
// run: haunted ../tests/c_fig/haunted.star
// run: far ../tests/c_fig/light.star
// run: all ../tests/c_fig/opened.star
// run: fuzz ../tests/c_fig/opened.star 100
// run: kept ../tests/c_fig/opened.star 40
// run: parts ../tests/c_fig/opened.star 20
// run: all ../tests/c_fig/rigged.star
// threads: all ../tests/c_fig/light.star
// threads: race ../tests/c_fig/light.star 3
// threads: all ../tests/c_fig/listed.star
// threads: race ../tests/c_fig/opened.star 2
#include "make/figure.h"
#include "fig/kept.h"
#include "fig/ask.h"
#include "file/json.h"
#include "mesh/bvh.h"
#include "model/model.h"
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
enum { MOST = 32, ROOM = 1 << 14 };
static char folder[] = "/tmp/art-fig-XXXXXX";
static const char *text[MOST];                                 // each recipe, NUL at its end
static size_t many;
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

/// All the files of a recipe as one number; `first`: the first of them is put there.
static uint64_t make(MakeTool *t, const char *of, size_t *files, size_t *bytes, bool must, Bytes *first, Mem *to) {
    Mem m; MakeFiles out; MakeNotes notes; MakeWrong wrong; uint64_t h = 14695981039346656037u;
    mem_open(&m);
    if (make_recipe(t, &m, &(MakeAsk){.file = "test.star", .text = of, .n = strlen(of), .root = folder}, &out, &notes, &wrong)) {
        for (size_t i = 0; i < out.n; i++) { h = hashed(hashed(h, out.p[i].name, strlen(out.p[i].name)), out.p[i].b.p, out.p[i].b.n); *bytes += out.p[i].b.n; }
        for (size_t i = 0; i < notes.n; i++) h = hashed(h, notes.p[i], strlen(notes.p[i]));
        *files += out.n;
        if (first && out.n) for (size_t i = 0; i < out.p[0].b.n; i++) PUSH(to, *first, out.p[0].b.p[i]);
    } else {
        if (must) SAY("%u:%u: %s\nof%s\n", wrong.line, wrong.col, wrong.message, of);
        if (!wrong.message || !*wrong.message || out.n) SAY("refused without a reason\n");
        if (getenv("SAID")) printf("  %s\n", wrong.message);
        h = hashed(1, wrong.message, strlen(wrong.message));
    }
    mem_close(&m);
    return h;
}
static uint64_t every(unsigned threads, size_t *files, size_t *bytes) {
    MakeTool *t = make_open(&(MakeSet){.threads = threads}); uint64_t h = 0;
    for (size_t i = 0; i < many; i++) h = h * 31 + make(t, text[i], files, bytes, true, NULL, NULL);
    make_close(t);
    return h;
}
static void *runs(void *of) { size_t files = 0, bytes = 0; *(uint64_t *)of = every(2, &files, &bytes); return NULL; }

static void put(const char *name, Bytes b) {
    char path[64];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(b.p, 1, b.n, f) != b.n || fclose(f)) SAY("%s cannot be written\n", path);
}
static Bytes got(Mem *m, const char *path) {
    Bytes b = {0}; int c; FILE *f = fopen(path, "rb");
    if (!f) SAY("no %s\n", path);
    while ((c = fgetc(f)) != EOF) PUSH(m, b, (uint8_t)c);
    fclose(f);
    return b;
}
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }

static void fuzz(size_t times) {
    static const char *const ODD[] = {"None", "-1", "0", "1e300", "nan", "\"x\"", "()", "[]", "f", "(0, 0, 0)", "\"head\"", "\"root\"", "99999", ".0001", "True"};
    uint32_t s = 11; size_t files = 0, bytes = 0, good = 0; char *room = malloc(ROOM); MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!room) exit(1);
    for (size_t i = 0; i < times; i++) {
        const char *of = text[next(&s) % many]; size_t n = strlen(of), from = next(&s) % n, end, was = files;
        // Where a value begins and where it ends, more often than not.
        for (int k = 0; k < 40 && !strchr("=(,", of[from]); k++) from = next(&s) % n;
        end = ++from > n ? (from = n) : from;
        while (end < n && !strchr(",)\n", of[end])) end++;
        if (snprintf(room, ROOM, "%.*s%s%s", (int)from, of, next(&s) % 5 ? ODD[next(&s) % (sizeof ODD / sizeof *ODD)] : "", of + end) >= ROOM) continue;
        make(t, room, &files, &bytes, false, NULL, NULL);
        good += files > was;
    }
    make_close(t);
    free(room);
    printf("%zu spoilt, %zu made all the same, %zu files\n", times, good, files);
}
static void files(const Bytes *of, size_t kinds, size_t times) {
    uint32_t s = 5; size_t good = 0, points = 0;
    for (size_t i = 0; i < times; i++) {
        const Bytes *b = &of[i % kinds]; Mem m; Bytes x = {0}; Mesh mesh; FigNotes mats = {0}; const char *why = NULL;
        mem_open(&m);
        SIZED(&m, x, b->n);
        memcpy(x.p, b->p, b->n);
        // Most of what matters stands in its words, which are at the beginning.
        for (uint32_t k = 0, n = 1 + next(&s) % 6; k < n; k++) x.p[next(&s) % (next(&s) % 4 ? (x.n < 6000 ? x.n : 6000) : x.n)] = next(&s) % 3 ? (uint8_t)("0123456789-.,[]{}\""[next(&s) % 18]) : (uint8_t)next(&s);
        if (next(&s) % 8 == 0) x.n = next(&s) % x.n;
        if (fig_mesh_in(&m, x.p, x.n, "spoilt", &mesh, &mats, &why)) { good++; points += mesh.at.n; } else if (!why || !*why) SAY("refused without a reason\n");
        mem_close(&m);
    }
    printf("%zu files spoilt, %zu read all the same, %zu points\n", times, good, points);
}
/// What an old house wants (tests/c_fig/haunted.star), as it stands in the files: a lid that lies on its box is not one with it, strips go round a head and
/// stay on its bone, a head without a face has nothing left of one, and every board has the stuff it was given.
typedef struct { char mat[40]; V3 lo, hi; size_t n, by[4], parted; } Worn;                // by: points that hang on this bone more than on others; parted: on more than one
static size_t worn_of(Mem *m, const char *of, Worn out[8]) {
    Bytes b = {0}; Json j; JsonWrong w; size_t files = 0, bytes = 0, n = 0;
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    make(t, of, &files, &bytes, true, &b, m);
    make_close(t);
    uint32_t words = 0;
    if (b.n > 28) memcpy(&words, b.p + 12, 4);
    if (!words || words > b.n - 28 || !json_read(m, b.p + 20, words, &j, &w)) SAY("no words in the .glb\n");
    const Json *prims = json_get(json_at(json_get(&j, "meshes"), 0), "primitives");
    for (size_t i = 0; i < prims->n && n < 8; i++) {
        static const char *const OF[4] = {"POSITION", "JOINTS_0", "WEIGHTS_0", "its corners"};
        const Json *p = json_at(prims, i), *name = json_get(json_at(json_get(&j, "materials"), json_u64_or(json_get(p, "material"), 1000)), "name"); const uint8_t *at[4] = {0}; size_t many_[4] = {0}, wide[4]; uint64_t kind[4] = {0};
        for (int k = 0; k < 4; k++) {
            const Json *a = json_at(json_get(&j, "accessors"), json_u64_or(k < 3 ? json_get(json_get(p, "attributes"), OF[k]) : json_get(p, "indices"), 100000)), *v = json_at(json_get(&j, "bufferViews"), json_u64_or(json_get(a, "bufferView"), 100000));
            kind[k] = json_u64_or(json_get(a, "componentType"), 0); many_[k] = json_u64_or(json_get(a, "count"), 0);
            wide[k] = (k == 0 ? 3u : k == 3 ? 1u : 4u) * (kind[k] == 5121 ? 1u : kind[k] == 5123 ? 2u : 4u);
            const uint64_t from = 28 + words + json_u64_or(json_get(v, "byteOffset"), 0) + json_u64_or(json_get(a, "byteOffset"), 0); wide[k] = json_u64_or(json_get(v, "byteStride"), wide[k]);
            if (many_[k] && from + many_[k] * wide[k] > b.n) SAY("%s goes past the end of the file\n", OF[k]);
            at[k] = b.p + from;
        }
        Worn *o = &out[n++]; *o = (Worn){.lo = v3(9.f, 9.f, 9.f), .hi = v3(-9.f, -9.f, -9.f)};
        Flags of_it = {0}; SIZED(m, of_it, many_[0]); FILL(of_it, 0);           // the pieces share one list of points
        for (size_t c = 0; c < many_[3]; c++) { uint32_t x = 0; memcpy(&x, at[3] + c * wide[3], wide[3]); AT(of_it, x) = 1; }
        snprintf(o->mat, sizeof o->mat, "%.*s", (int)name->n, name->n ? name->text : "");
        for (size_t v = 0; v < many_[0]; v++) {
            if (!of_it.p[v]) continue;
            V3 q; memcpy(&q, at[0] + v * wide[0], 12); o->n++; o->lo = lower(o->lo, q); o->hi = upper(o->hi, q);
            if (!many_[1] || !many_[2]) continue;
            uint32_t on = 0, held = 0; float most_ = 0.f;
            for (size_t c = 0; c < 4; c++) {
                const uint8_t *g = at[2] + v * wide[2], *h = at[1] + v * wide[1]; float x; uint16_t s, bone; uint32_t is;
                if (kind[2] == 5121) x = (float)g[c] / 255.f; else if (kind[2] == 5123) { memcpy(&s, g + 2 * c, 2); x = (float)s / 65535.f; } else memcpy(&x, g + 4 * c, 4);
                if (kind[1] == 5121) is = h[c]; else { memcpy(&bone, h + 2 * c, 2); is = bone; }
                held += x > 0.02f;
                if (x > most_) { most_ = x; on = is; }
            }
            o->by[on < 3 ? on : 3]++; o->parted += held > 1;
        }
        if (getenv("SAID")) printf("  %s: %zu points, %.3f %.3f %.3f to %.3f %.3f %.3f, %zu %zu %zu %zu, %zu\n", o->mat, o->n, (double)o->lo.c[0], (double)o->lo.c[1], (double)o->lo.c[2], (double)o->hi.c[0], (double)o->hi.c[1], (double)o->hi.c[2], o->by[0], o->by[1], o->by[2], o->by[3], o->parted);
    }
    return n;
}
static const Worn *named(const Worn *of, size_t n, const char *part) { for (size_t i = 0; i < n; i++) if (strstr(of[i].mat, part)) return &of[i]; return NULL; }
static void haunted(void) {
    Mem m; Worn w[8]; size_t n;
    mem_open(&m);
    n = worn_of(&m, text[0], w);
    if (n != 1 || w[0].by[0] < 8 || w[0].by[1] != w[0].by[0] || w[0].parted) SAY("a lid and its box are not two\n");
    n = worn_of(&m, text[1], w);
    const Worn *wrap = named(w, n, "Bandage"), *gauze = named(w, n, "Gauze");
    if (!wrap || !gauze || wrap->n < 400 || wrap->parted) SAY("no strips round a head, or they bend with more than its bone\n");
    n = worn_of(&m, text[2], w);
    if (!n || named(w, n, "Eye") || named(w, n, "Teeth") || named(w, n, "Brow") || named(w, n, "Lash")) SAY("something of a face is left\n");
    n = worn_of(&m, text[3], w);
    if (!named(w, n, "Old") || named(w, n, "Wood")) SAY("a board has not the stuff it was given\n");
    n = worn_of(&m, text[4], w);
    const Worn *shell = named(w, n, "Barnacle");
    if (!shell || shell->by[1] != shell->n || shell->parted) SAY("a barnacle on a whale's side hangs on more than the skin under it does\n");
    mem_close(&m);
    puts("a lid of its own, strips, no face, painted boards, a barnacle that goes with its whale");
}
// ---- what is kept
Bytes fig_write(Mem *m, const struct Figure *f, const FigMaps *maps, bool skinned);      // fig/fig.h, whose words do not go with c/make's
typedef struct { MakeNeeds needs; Mem m; CallStore said; } Run;
static void run(Run *k, MakeTool *t, const char *of) {
    CallWrong w = {0}; StarRules rules = star_rules(); RSpan at;
    mem_open(&k->m);
    make_needs(&k->needs, t, t->threads);
    if (!call_eval(&k->m, &rules, of, strlen(of), &t->help, &k->said, &w)) SAY("%u: %.*s\nof%s\n", w.at.line, (int)w.message.n, w.message.p, of);
    const Why no = make_files(t, &k->m, folder, &k->said.recipe.files, &k->needs.files, &at);
    if (no) SAY("%s\n", no);
    make_cloths(&k->needs, &k->said);
}
static void ran(Run *k) { make_needs_done(&k->needs); mem_close(&k->m); }
static FigAll entire(Run *k, size_t i, Bytes *is) {
    static const FigWant ALL; FigAll all; FigNotes unmade = {0}; MakeWrong wrong;
    if (!make_figure_all(&k->needs, &k->m, &k->said.recipe.figures.p[i], &ALL, &all, &unmade, &wrong)) SAY("%s\n", wrong.message);
    if (!fig_keep(&k->m, is, &all, &unmade)) SAY("a figure that cannot be kept\n");
    return all;
}
/// What is worn has its say in how large a figure is painted for a small picture.
static void own(void) {
    static const char OF[] = "f = Figure(\"SK_Own\")\nf.bone(\"root\")\nf.bone(\"head\", \"root\", (0, 0, .4))\nf.cap(\"root\", \"head\", .08, .07)\nf.grow(.03, tris=300)\n"
        "f.add(solid.box((.3, .3, .3)), \"Iron\", at=\"head\", bone=\"head\")\nf.texture({\"Skin\": tex.like(\"leather\"), \"Iron\": tex.like(\"iron\")}, size=2048, dense={\"Iron\": .3})\nf.done()\n";
    size_t side[2];
    for (int as = 0; as < 2; as++) {
        Run k; Bytes is = {0}; MakeTool *t = make_open(&(MakeSet){.threads = 2});
        run(&k, t, OF);
        RFigureRecipe *r = (RFigureRecipe *)(uintptr_t)&k.said.recipe.figures.p[0];
        RTexture small = *r->texture;
        small.shown = (typeof(small.shown)){true, 300};
        if (as) small.dense = (typeof(small.dense)){0};
        r->texture = &small;
        (void)entire(&k, 0, &is);
        side[as] = is.n;
        ran(&k);
        make_close(t);
    }
    if (getenv("SAID")) printf("  %zu %zu\n", side[0], side[1]);
    if (side[0] < side[1] * 2) SAY("dense= of what is worn is not asked for a small picture\n");
}
static size_t lying(bool gone) {
    char path[600]; size_t is = 0;
    snprintf(path, sizeof path, "%s/shelf", folder);
    DIR *d = opendir(path);
    for (struct dirent *e; d && (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;
        char kind[300];
        snprintf(kind, sizeof kind, "shelf/%.200s", e->d_name);
        snprintf(path, sizeof path, "%s/%s", folder, kind);
        DIR *in = opendir(path);
        for (struct dirent *x; in && (x = readdir(in));) if (x->d_name[0] != '.') { is += !strcmp(e->d_name, "figure"); if (gone) unlinkat(dirfd(in), x->d_name, 0); }
        if (in) closedir(in);
        if (gone) rmdir(path);
    }
    if (d) closedir(d);
    snprintf(path, sizeof path, "%s/shelf", folder);
    if (gone) rmdir(path);
    return is;
}
static uint64_t filed(MakeTool *t, const char *of) { size_t files = 0, bytes = 0; return make(t, of, &files, &bytes, true, NULL, NULL); }
static void kept(size_t times) {
    static const char *const OTHER[][2] = {{"long=.12", "long=.2"}, {"\"sun\"", "\"moon\""}, {"size=.12, on", "size=.2, on"}, {"\"blood\"", "\"mud\""}, {"size=2", "size=4"},
        {"(20, 0, 0)", "(30, 0, 0)"}, {"ball(.04", "ball(.06"}, {"seg=8), \"Gold\"", "seg=8), \"Steel\""}, {"link=.04", "link=.05"}, {"ball(.05", "ball(.07"}, {"lods=[.5]", "lods=[.3]"}, {"like(\"leather\")", "like(\"bark\")"}, {"tris=600", "tris=700"}};
    char path[64], *room = malloc(ROOM); size_t figures = 0, held = 0, good = 0, others = 0; uint32_t s = 3;
    if (!room) exit(1);
    snprintf(path, sizeof path, "%s/shelf", folder);
    MakeTool *bare = make_open(&(MakeSet){.threads = 2}), *t = make_open(&(MakeSet){.threads = 2, .shelf = path});
    t->shelf.worth = 0.;
    for (size_t i = 0; i < many; i++) {
        Run one, again; size_t before = lying(false);
        run(&one, t, text[i]);
        run(&again, t, text[i]);
        for (size_t f = 0; f < one.said.recipe.figures.n; f++) {
            Bytes is = {0}, same = {0}; const FigAll a = entire(&one, f, &is); const size_t had = lying(false); const FigAll b = entire(&again, f, &same);
            if (had != ++before || lying(false) != had) SAY("not on the shelf, or put there twice\n");
            if (memcmp(a.key, b.key, 32) || is.n != same.n || memcmp(is.p, same.p, is.n)) SAY("not the same from the shelf\nof%s\n", text[i]);
            if (!fig_kept_all(&a, &b)) SAY("something of it was not kept\nof%s\n", text[i]);
            figures++; held += is.n;
            for (size_t x = 0; x < times; x++) {
                Mem m; FigAll all; FigNotes notes = {0}; Bytes to = {0}, bad = {0};
                mem_open(&m);
                SIZED(&m, bad, is.n);
                memcpy(bad.p, is.p, is.n);
                for (uint32_t k = 0, n = 1 + next(&s) % 4; k < n; k++) bad.p[next(&s) % (next(&s) % 2 && bad.n > 4000 ? 4000 : bad.n)] = (uint8_t)(next(&s) % 3 ? next(&s) % 4 : next(&s));
                if (next(&s) % 8 == 0) bad.n = next(&s) % bad.n;
                if (fig_kept(&m, bad.p, bad.n, &all, &notes)) { good++; fig_keep(&m, &to, &all, &notes); (void)fig_write(&m, all.is, &all.maps, true); }
                mem_close(&m);
            }
        }
        ran(&again);
        ran(&one);
    }
    // One thing of it said otherwise: another key, and nothing on it of what was painted before.
    const char *of = text[many - 1];
    if (strstr(of, "SK_Kept")) {
        Run was; Bytes is = {0}; const uint64_t first = filed(bare, of);
        run(&was, t, of);
        const FigAll old = entire(&was, 0, &is);
        if (filed(t, of) != first) SAY("not the same with a shelf\n");
        for (size_t i = 0; i < sizeof OTHER / sizeof *OTHER; i++) {
            const char *a = OTHER[i][0], *b = OTHER[i][1], *at = strstr(of, a);
            if (!at || snprintf(room, ROOM, "%.*s%s%s", (int)(at - of), of, b, at + strlen(a)) >= ROOM) SAY("no %s in it\n", a);
            Run now_; Bytes x = {0};
            run(&now_, t, room);
            const FigAll is_ = entire(&now_, 0, &x);
            if (!memcmp(old.key, is_.key, 32)) SAY("%s for %s: the same key\n", b, a);
            ran(&now_);
            const uint64_t with = filed(t, room), without = filed(bare, room);
            if (with != without) SAY("%s for %s: something of the old one was taken from the shelf\n", b, a);
            if (without == first) SAY("%s for %s: no other figure, so no test\n", b, a);
            others++;
        }
        Run now_; Bytes x = {0};
        snprintf(room, ROOM, "\n# a line above%s", of);
        run(&now_, t, room);
        const FigAll is_ = entire(&now_, 0, &x);
        if (memcmp(old.key, is_.key, 32)) SAY("another key for a line above\n");
        x = (Bytes){0};
        ran(&now_);
        // The same words, and another model in the file they name.
        const char *at = strstr(text[0], "tris=300"); Mem m; Bytes had, other = {0}; size_t files = 0, bytes = 0;
        if (!at) SAY("no tris=300 in the first\n");
        mem_open(&m);
        snprintf(path, sizeof path, "%s/body.glb", folder);
        had = got(&m, path);
        snprintf(room, ROOM, "%.*stris=500%s", (int)(at - text[0]), text[0], at + 8);
        make(bare, room, &files, &bytes, true, &other, &m);
        put("body.glb", other);
        run(&now_, t, of);
        const FigAll read = entire(&now_, 0, &x);
        if (!memcmp(old.key, read.key, 32)) SAY("the same key for another file\n");
        ran(&now_);
        const uint64_t with = filed(t, of);
        if (with != filed(bare, of)) SAY("another file: something of the old one was taken from the shelf\n");
        if (with == first) SAY("another file: no other figure, so no test\n");
        put("body.glb", had);
        mem_close(&m);
        ran(&was);
    }
    make_close(t);
    make_close(bare);
    lying(true);
    free(room);
    printf("%zu figures kept, %zu bytes; %zu of %zu spoilt read all the same; %zu told otherwise\n", figures, held, good, figures * times, others);
}
static const char *own_word(Mem *m, Text t) { Bytes b = {0}; bytes_put(m, &b, t.p, t.n); PUSH(m, b, 0); return (const char *)b.p; }
/// Of figure `f` of a recipe so much as is asked for, as bytes with what was left out.
static Bytes wanted_of(MakeTool *t, Mem *m, const char *of, size_t f, const FigWant *want, bool both) {
    Run k; FigAll all; FigNotes unmade = {0}; MakeWrong wrong; Bytes is = {0}; struct Figure *own = NULL; FigMaps maps = {0}; FigNotes again = {0};
    run(&k, t, of);
    if (!make_figure_all(&k.needs, &k.m, &k.said.recipe.figures.p[f], want, &all, &unmade, &wrong)) SAY("%s\n", wrong.message);
    // What is said of its paint has how long that took: so its pictures as its files have them.
    FigAll bald = all;
    bald.maps = (FigMaps){0};
    bald.lent = NULL;
    if (!fig_keep(m, &is, &bald, &unmade)) SAY("a figure that cannot be kept\n");
    for (size_t i = 0; i < all.maps.n; i++) for (size_t j = 0; j < all.maps.p[i].beside.n; j++) bytes_put(m, &is, all.maps.p[i].beside.p[j].b.p, all.maps.p[i].beside.p[j].b.n);
    for (size_t i = 0; i < all.many; i++) { const Bytes x = fig_write(&k.m, fig_far(&all, i), all.lent ? &all.lent[i] : &(FigMaps){0}, true); bytes_put(m, &is, x.p, x.n); }
    const Bytes a = fig_write(&k.m, all.is, &all.maps, true);
    bytes_put(m, &is, a.p, a.n);
    if (!both) { ran(&k); return is; }
    // As pictures and films ask for it.
    own = fig_room(&k.m);
    if (!make_figure_of(&k.needs, &k.m, &k.said.recipe.figures.p[f], want, own, &maps, &again, &wrong)) SAY("%s\n", wrong.message);
    const Bytes b = fig_write(&k.m, own, &maps, true);
    if (a.n != b.n || memcmp(a.p, b.p, a.n) || again.n != unmade.n) SAY("two askers get two figures\nof%s\n", of);
    ran(&k);
    return is;
}
static bool alike(const Bytes *a, const Bytes *b) { return a->n == b->n && !memcmp(a->p, b->p, a->n); }
static size_t body_of(MakeTool *bare, MakeTool *t, const char *of, size_t f, size_t times, uint32_t *s) {
    Run k[3]; struct Figure *is[3]; Bytes b[3] = {{0}, {0}, {0}}; size_t good = 0;
    for (int i = 0; i < 3; i++) {
        const char *why = NULL;
        run(&k[i], i ? t : bare, of);
        is[i] = fig_room(&k[i].m);
        if (!make_figure_body(&k[i].needs, &k[i].m, &k[i].said.recipe.figures.p[f], is[i], &why)) SAY("%s\n", why);
        if (!fig_body_keep(&k[i].m, &b[i], is[i])) SAY("a body that cannot be kept\nof%s\n", of);
        if (!alike(&b[i], &b[0])) SAY("another body from the shelf\nof%s\n", of);
        if (!fig_body_kept_all(is[0], is[i])) SAY("something of a body was not kept\nof%s\n", of);
    }
    for (size_t x = 0; x < times; x++) {
        Mem m; Bytes bad = {0}, to = {0}; struct Figure *read;
        mem_open(&m);
        SIZED(&m, bad, b[0].n);
        memcpy(bad.p, b[0].p, b[0].n);
        for (uint32_t i = 0, n = 1 + next(s) % 4; i < n; i++) bad.p[next(s) % (next(s) % 2 && bad.n > 4000 ? 4000 : bad.n)] = (uint8_t)(next(s) % 3 ? next(s) % 4 : next(s));
        if (next(s) % 8 == 0) bad.n = next(s) % bad.n;
        read = fig_room(&m);
        if (fig_body_kept(&m, bad.p, bad.n, read)) { good++; fig_body_keep(&m, &to, read); }
        mem_close(&m);
    }
    for (int i = 0; i < 3; i++) ran(&k[i]);
    return good;
}
static Bytes looked_at(MakeTool *t, Mem *m, const char *of, const FigWant *want, bool quick);
/// What swings and is painted says in its colour's alpha how free it is: white all of it, and from held to free.
static void freed(MakeTool *t, Mem *m, const char *of) {
    const FigWant all = {0};
    const Bytes b = looked_at(t, m, of, &all, false);
    Json j; JsonWrong w; uint32_t words = 0, least_ = 255, most_ = 0; size_t meshes = 0;
    if (b.n < 28) SAY("no .glb\n");
    memcpy(&words, b.p + 12, 4);
    if (words > b.n - 28 || !json_read(m, b.p + 20, words, &j, &w)) SAY("no words in the .glb\n");
    const Json *prims = json_get(json_at(json_get(&j, "meshes"), 0), "primitives");
    for (size_t i = 0; i < prims->n; i++) {
        const Json *p = json_at(prims, i), *paint = json_at(json_get(&j, "materials"), json_u64_or(json_get(p, "material"), 1000));
        const Json *a = json_at(json_get(&j, "accessors"), json_u64_or(json_get(json_get(p, "attributes"), "COLOR_0"), 100000));
        if (!json_is(json_get(paint, "name"), "M_Swung")) continue;          // the skin and the linen are one picture
        if (!json_is(json_get(a, "type"), "VEC4") || json_u64_or(json_get(a, "componentType"), 0) != 5121) SAY("what swings does not say how free it is\n");
        const Json *v = json_at(json_get(&j, "bufferViews"), json_u64_or(json_get(a, "bufferView"), 100000));
        const uint64_t from = 28 + words + json_u64_or(json_get(v, "byteOffset"), 0), n = json_u64_or(json_get(a, "count"), 0);
        if (from > b.n || n > (b.n - from) / 4) SAY("colours past the end\n");
        for (uint64_t k = 0; k < n; k++) {
            const uint8_t *c = b.p + from + k * 4;
            if (c[0] != 255 || c[1] != 255 || c[2] != 255) SAY("what is painted is tinted too\n");
            if (c[3] < least_) least_ = c[3];
            if (c[3] > most_) most_ = c[3];
        }
        meshes++;
    }
    if (meshes != 1 || least_ > 0 || most_ < 250) SAY("%zu that swing, free from %u to %u of 255\n", meshes, least_, most_);
}
static void parts(size_t times, int only) {
    static const char *const OTHER[][2] = {{"(20, 0, 0)", "(30, 0, 0)"}, {"thick=.02", "thick=.6"}, {"tris=400)", "tris=500)"}, {"tris=600", "tris=700"}, {"ao=.2", "ao=.5"}, {"lods=[.5]", "lods=[.3]"}, {"like(\"leather\")", "like(\"bark\")"},
        {"size=64", "size=128"}, {"f.texture(", "#f.texture("}, {"\"fur\", on", "\"fur\", \"#803010\", on"}, {"\"Belt\"", "\"Band\""}, {"(.02, .02, .3)", "(.02, .02, .2)"}, {"time=.1", "time=.2"}, {".09, 0, .5)", ".12, 0, .5)"}};
    char path[64], *room = malloc(ROOM); size_t figures = 0, asked = 0, bodies = 0, good = 0, others = 0; uint32_t s = 5; Run k; Mem m;
    if (!room) exit(1);
    snprintf(path, sizeof path, "%s/shelf", folder);
    MakeTool *bare = make_open(&(MakeSet){.threads = 2}), *t = make_open(&(MakeSet){.threads = 2, .shelf = path});
    t->shelf.worth = 0.;
    for (size_t i = 0; i < many; i++) for (size_t f = 0, n = 1; f < n; f++) {
        Bytes is[MOST]; FigWant want[MOST] = {{0}, {.still = true}}; const char *names[MOST] = {"None such"}; size_t w = 2;
        mem_open(&m);
        run(&k, bare, text[i]);
        const RFigureRecipe *r = &k.said.recipe.figures.p[f];
        n = k.said.recipe.figures.n;
        want[w++] = (FigWant){.clips = names, .many = 1};
        for (size_t c = 0; c < r->clips.n && w + 2 < MOST; c++) { names[c + 1] = own_word(&m, r->clips.p[c].name); want[w++] = (FigWant){.clips = names + c + 1, .many = 1}; }
        for (size_t x = 0; x < w; x++) is[x] = wanted_of(bare, &m, text[i], f, &want[x], only < 1);
        if (only < 1 && strstr(text[i], "SK_Swung")) freed(bare, &m, text[i]);
        // All of it is there first, then each part of it; and the other way round.
        for (int turn = 0; turn < 2; turn++) {
            if (only >= 0 && turn != only) continue;
            for (size_t x = 0; x < w; x++) {
                const size_t which = turn ? w - 1 - x : x; Mem one; mem_open(&one); const Bytes now_ = wanted_of(t, &one, text[i], f, &want[which], true);
                if (!alike(&now_, &is[which])) SAY("not what it is with nothing kept: %s, %s\nof%s\n", turn ? "parts first" : "all first", want[which].still ? "none of its clips" : want[which].many ? want[which].clips[0] : "all of it", text[i]);
                asked++;
                mem_close(&one);
            }
            lying(true);
        }
        figures++;
        if (!r->sim && only < 1) { good += body_of(bare, t, text[i], f, times, &s); bodies++; }
        if (only == 0 || only == 1) { lying(true); ran(&k); mem_close(&m); continue; }
        // One thing said otherwise, with all of the old one there: its body, its hair and its clips are not the old ones where they are others.
        for (size_t x = 0; x < w; x += 3) { Mem one; mem_open(&one); wanted_of(t, &one, text[i], f, &want[x], false); mem_close(&one); }
        for (size_t o = 0; o < sizeof OTHER / sizeof *OTHER; o++) {
            const char *a = OTHER[o][0], *b = OTHER[o][1], *at = text[i], *end;
            // In what is said of this figure alone.
            for (size_t g = 0; at && g <= f; g++) at = strstr(at + (g > 0), "Figure(");
            end = at ? strstr(at + 1, "Figure(") : NULL;
            at = at ? strstr(at, a) : NULL;
            if (!at || (end && at > end)) continue;
            if (snprintf(room, ROOM, "%.*s%s%s", (int)(at - text[i]), text[i], b, at + strlen(a)) >= ROOM) SAY("too long\n");
            bool other = false;
            // All of it, and one clip.
            for (size_t x = 0; x < w; x += 3) {
                Mem one; mem_open(&one); const Bytes now_ = wanted_of(t, &one, room, f, &want[x], false), anew = wanted_of(bare, &one, room, f, &want[x], false);
                if (!alike(&now_, &anew)) SAY("%s for %s: something of the old one was taken from the shelf\nof%s\n", b, a, text[i]);
                other |= !alike(&anew, &is[x]);
                mem_close(&one);
            }
            if (!other) SAY("%s for %s: no other figure, so no test\nof%s\n", b, a, text[i]);
            others++;
            if (b[0] != '#') continue;
            // The other way round too: what is painted is made with more than what is not.
            lying(true);
            for (int turn = 0; turn < 2; turn++) {
                Mem one; mem_open(&one); const Bytes now_ = wanted_of(t, &one, turn ? text[i] : room, f, &want[0], false);
                if (turn && !alike(&now_, &is[0])) SAY("%s after %s: something of the old one was taken from the shelf\nof%s\n", a, b, text[i]);
                mem_close(&one);
            }
        }
        lying(true);
        ran(&k);
        mem_close(&m);
    }
    make_close(t);
    make_close(bare);
    free(room);
    printf("%zu figures, asked for %zu times; %zu of %zu spoilt bodies read all the same; %zu told otherwise\n", figures, asked, good, bodies * times, others);
}
/// Figure 0 of a recipe as its file is; `quick`: for a quick look.
static Bytes looked_at(MakeTool *t, Mem *m, const char *of, const FigWant *want, bool quick) {
    Run k; FigAll all; FigNotes unmade = {0}; MakeWrong wrong; Bytes is = {0};
    run(&k, t, of);
    RFigureRecipe r = k.said.recipe.figures.p[0];
    if (quick) r.draft = DRAFT_MAY;
    if (!make_figure_all(&k.needs, &k.m, &r, want, &all, &unmade, &wrong)) SAY("%s\n", wrong.message);
    const Bytes b = fig_all_glb(&k.m, &all);
    bytes_put(m, &is, b.p, b.n);
    ran(&k);
    return is;
}
/// Each file of a kind there: taken away, or with `s` some of its bytes changed and the sum at its end made right again; `was`: as the one there is was
/// at first, in `keep`. How many.
static size_t of_kind(const char *kind, Mem *keep, Bytes *was, uint32_t *s) {
    char path[600]; size_t is = 0;
    snprintf(path, sizeof path, "%s/shelf/%s", folder, kind);
    DIR *d = opendir(path);
    for (struct dirent *e; d && (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;
        is++;
        if (!s) { unlinkat(dirfd(d), e->d_name, 0); continue; }
        char file[1200]; Mem m; mem_open(&m);
        snprintf(file, sizeof file, "%s/%s", path, e->d_name);
        if (!was->n) *was = got(keep, file);
        Bytes b = {0}; bytes_put(&m, &b, was->p, was->n); size_t n = b.n - 32;
        for (uint32_t i = 0, k = 1 + next(s) % 4; i < k; i++) b.p[8 + next(s) % (next(s) % 2 && n > 408 ? 400 : n - 8)] = (uint8_t)(next(s) % 3 ? next(s) % 4 : next(s));
        if (next(s) % 8 == 0) n = 8 + next(s) % (n - 8);
        const ShelfKey sum = shelf_tag(b.p, n, file);
        b.n = n;
        bytes_put(&m, &b, sum.b, 32);
        FILE *f = fopen(file, "wb");
        if (!f || fwrite(b.p, 1, b.n, f) != b.n || fclose(f)) SAY("%s cannot be written\n", file);
        mem_close(&m);
    }
    if (d) closedir(d);
    return is;
}
static void drafts(size_t times) {
    char path[64]; uint32_t s = 9; size_t good = 0; Mem m;
    snprintf(path, sizeof path, "%s/shelf", folder);
    MakeTool *t = make_open(&(MakeSet){.threads = 2, .shelf = path});
    t->shelf.worth = 0.;
    for (size_t i = 0; i < many; i++) {
        const char *nod = "Nod"; const FigWant every_ = {0}, still = {.still = true}, one = {.clips = &nod, .many = 1};
        mem_open(&m);
        Bytes x = looked_at(t, &m, text[i], &still, true);
        const Bytes alone = looked_at(t, &m, text[i], &still, false);
        if (!alike(&x, &alone)) SAY("with nothing kept a draft is not what it is by itself\n");
        const Bytes whole = looked_at(t, &m, text[i], &every_, false);
        const Bytes given = looked_at(t, &m, text[i], &still, true), again = looked_at(t, &m, text[i], &still, true);
        if (alike(&given, &alone)) SAY("a draft is not given what was found for its clips\n");
        if (!alike(&given, &again)) SAY("two drafts\n");
        // What was made of it standing says nothing of its clothes.
        x = looked_at(t, &m, text[i], &still, false);
        if (!alike(&x, &alone)) SAY("one that stands was given something\n");
        x = looked_at(t, &m, text[i], &still, true);
        if (!alike(&x, &given)) SAY("another draft after one that stands was made\n");
        x = looked_at(t, &m, text[i], &every_, true);
        if (!alike(&x, &whole)) SAY("a draft of all of it is not all of it\n");
        // By one clip: that is the last then, and no draft from before it is taken.
        looked_at(t, &m, text[i], &one, false);
        of_kind("mended", NULL, NULL, NULL);
        x = looked_at(t, &m, text[i], &still, true);
        of_kind("figure", NULL, NULL, NULL);
        const Bytes anew = looked_at(t, &m, text[i], &still, true);
        if (!alike(&x, &anew)) SAY("a draft from before was taken\n");
        Bytes was = {0};
        for (size_t k = 0; k < times; k++) {
            Mem own; mem_open(&own);
            of_kind("figure", NULL, NULL, NULL);
            if (of_kind("mends", &m, &was, &s) != 1) SAY("what its clothes were given does not lie there once\n");
            x = looked_at(t, &own, text[i], &still, true);
            good += !alike(&x, &alone);
            mem_close(&own);
        }
        mem_close(&m);
        lying(true);
    }
    make_close(t);
    printf("%zu figures, %zu of %zu spoilt read all the same\n", many, good, many * times);
}
static void crowd(size_t times) {
    char path[64]; uint64_t is[MOST] = {0}; uint32_t s = 5;
    snprintf(path, sizeof path, "%s/shelf", folder);
    MakeTool *t = make_open(&(MakeSet){.threads = 3, .shelf = path});
    t->shelf.worth = 0.;
    for (size_t i = 1; i < many; i++) {
        is[i] = filed(t, text[i]);
        if (i > 1 && is[i] == is[i - 1]) SAY("another vest and the same files\n");
    }
    for (size_t i = 1; i < many; i++) if (filed(t, text[i]) != is[i]) SAY("another crowd off the shelf\nof%s\n", text[i]);
    if (of_kind("crowd", NULL, NULL, NULL) != many - 1) SAY("not each crowd lies there once\n");
    if (filed(t, text[1]) != is[1]) SAY("another crowd when its pictures are gone\n");
    // Its people from the shelf, its pictures too: what they are as bytes, spoilt.
    Run k; Bytes all = {0}, was = {0}; FigMaps read; size_t good = 0;
    run(&k, t, text[1]);
    const FigAll one = entire(&k, 0, &all);
    if (one.maps.n != 1 || !fig_maps_keep(&k.m, &was, &one.maps) || !fig_maps_kept(&k.m, was.p, was.n, &read) || read.n != one.maps.n) SAY("the pictures of a crowd cannot be kept\n");
    for (size_t x = 0; x < times; x++) {
        Mem m; Bytes bad = {0};
        mem_open(&m);
        bytes_put(&m, &bad, was.p, was.n);
        for (uint32_t i = 0, n = 1 + next(&s) % 4; i < n; i++) { const size_t in = next(&s) % 2 && bad.n > 400 ? 400 : bad.n, at = next(&s) % in; bad.p[at] = (uint8_t)(next(&s) % 3 ? next(&s) % 4 : next(&s)); }
        if (next(&s) % 8 == 0) bad.n = next(&s) % bad.n;
        if (fig_maps_kept(&m, bad.p, bad.n, &read)) { Bytes to = {0}; good++; fig_maps_keep(&m, &to, &read); }
        mem_close(&m);
    }
    ran(&k);
    make_close(t);
    lying(true);
    printf("%zu crowds kept; %zu of %zu spoilt read all the same\n", many - 1, good, times);
}
bool fig_mouth_goes(Mem *m, const Mesh *mesh, const Words *mats, Flags *is, V3 *lo, V3 *hi);     // fig/skin.h, for the same reason as fig_write
/// What goes out of a close face while it is painted. A lining of three rows that hangs on the skin at its first: when some of that went, triangles were
/// drawn out from the lips to the chest and showed at the throat. A tongue by itself, a tooth, and the wet corner of an eye high above.
static void mouth(void) {
    static const float AT_[][3] = {{0, 0, .5f}, {1, 0, .5f}, {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}, {0, 2, 0}, {1, 2, 0}, {0, 3, 0}, {1, 3, 0}, {0, 3, .5f}, {0, 4, 0}, {1, 4, 0}, {0, 4, .5f}, {0, 0, 5}, {1, 0, 5}, {0, 0, 6}};
    static const uint32_t OF[][4] = {{0, 1, 3, 0}, {0, 3, 2, 0}, {4, 5, 7, 1}, {4, 7, 6, 1}, {2, 3, 5, 1}, {2, 5, 4, 1}, {8, 9, 10, 1}, {11, 12, 13, 2}, {14, 15, 16, 1}};
    Mem m; V3s at = {0}; Tris tris = {0}; Ids mat = {0}; Words mats = {0}; Flags is; V3 lo, hi; Data d = {.kind = OF_U32};
    mem_open(&m);
    for (size_t i = 0; i < sizeof AT_ / sizeof *AT_; i++) PUSH(&m, at, v3(AT_[i][0], AT_[i][1], AT_[i][2]));
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) { PUSH(&m, tris, ((Tri){{OF[i][0], OF[i][1], OF[i][2]}})); PUSH(&m, mat, OF[i][3]); }
    PUSH(&m, mats, "Head"); PUSH(&m, mats, "Mouth"); PUSH(&m, mats, "Teeth");
    Mesh mesh = mesh_of_tris(&m, at, tris);
    d.u32 = mat;
    if (!mesh_set(&m, &mesh, "mat", BY_FACE, &d) || !fig_mouth_goes(&m, &mesh, &mats, &is, &lo, &hi)) SAY("a face with no teeth\n");
    for (size_t i = 0; i < is.n; i++) if (is.p[i] != (i >= 8 && i < 14)) SAY("point %zu %s\n", i, is.p[i] ? "goes with the teeth and should stay" : "stays, and is of tongue or teeth");
    printf("tongue and teeth go, the inside of the lips and the eyes stay\n");
    mem_close(&m);
}
/// Of the skin of a figure, how much stands farther from its far version than a fiftieth of its height.
static double off_by(Mem *m, const MakeFiles *out, const char *near_, const char *far_, size_t *tris) {
    Imported of[2] = {0}; const char *const name[2] = {near_, far_}; double all = 0., gone = 0.;
    for (int k = 0; k < 2; k++) {
        const MakeFile *is = NULL;
        for (size_t i = 0; i < out->n; i++) if (strstr(out->p[i].name, name[k])) is = &out->p[i];
        const char *why = is ? import_glb(m, is->b.p, is->b.n, (Named){0}, &of[k]) : "it is not there";
        if (why) SAY("%s: %s\n", name[k], why);
    }
    const Mesh *a = &of[0].mesh, *b = &of[1].mesh; Box3 box; Near n;
    if (!mesh_box(a, &box)) SAY("%s is of nothing\n", near_);
    const Bvh tree = bvh_new(m, mesh_tri3s(m, b->at, b->corners), 1);
    for (size_t i = 0; i + 2 < a->corners.n; i += 3) {
        const V3 p = AT(a->at, a->corners.p[i]), q = AT(a->at, a->corners.p[i + 1]), r = AT(a->at, a->corners.p[i + 2]); const double much = (double)len(cross(sub(q, p), sub(r, p)));
        all += much;
        if (!bvh_nearest(&tree, mul(add(add(p, q), r), 1.f / 3.f), (box.hi.c[2] - box.lo.c[2]) * .02f, &n)) gone += much;
    }
    *tris = b->corners.n / 3;
    return gone / all;
}
/// With a fifth of 4,000 triangles a man was a board with hands and a box for a head; in a skirt, with twice as many, too, once a hair of his brow was lost.
static void far_off(void) {
    static const char *const WHO[] = {"f.human(height=1.9, masc=.9, tris=4000)\n", "f.human(tris=8000)\nf.add(cloth.wear(\"skirt\", on=f, step=.03), \"Wool\", swing=False)\n"};
    for (int i = 0; i < 2; i++) {
        Mem m; MakeFiles out; MakeNotes notes; MakeWrong wrong; char of[300]; size_t tris; MakeTool *t = make_open(&(MakeSet){.threads = 2});
        mem_open(&m);
        snprintf(of, sizeof of, "f = Figure(\"SK_Far\")\n%sf.done(lods=[.5, .2])\n", WHO[i]);
        if (!make_recipe(t, &m, &(MakeAsk){.file = "test.star", .text = of, .n = strlen(of), .root = folder}, &out, &notes, &wrong)) SAY("%s\n", wrong.message);
        const double off = off_by(&m, &out, "SK_Far.glb", "SK_Far_LOD2.glb", &tris);
        printf("%zu triangles, %.1f %% of the skin is elsewhere\n", tris, off * 100.);
        if (off > .04) SAY("that is another shape\n");
        make_close(t); mem_close(&m);
    }
}
int main(int n, char **a) {
    if (n < 3 || !mkdtemp(folder)) return 1;
    Mem m; mem_open(&m);
    char *nth = strrchr(a[2], ':');
    if (nth) *nth++ = 0;
    Bytes all = got(&m, a[2]), kinds[2] = {{0}, {0}}; size_t times = n > 3 ? (size_t)atoi(a[3]) : 0, made = 0, bytes = 0;
    PUSH(&m, all, 0);
    char *p = strstr((char *)all.p, "\n# ---\n");
    for (; p && many < MOST; many++) { text[many] = p + 1; char *q = strstr(p + 1, "\n# ---\n"); if (q) *q = 0; p = q; }
    if (!many) SAY("no recipe\n");
    char path[512];
    snprintf(path, sizeof path, "%.*sbody.fbx", (int)(strrchr(a[2], '/') + 1 - a[2]), a[2]);
    kinds[1] = got(&m, path);
    put("body.fbx", kinds[1]);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    make(t, text[0], &made, &bytes, true, &kinds[0], &m);
    make_close(t);
    put("body.glb", kinds[0]);
    made = bytes = 0;
    if (nth) { const size_t i = (size_t)atoi(nth); if (i >= many) SAY("no recipe %zu\n", i); text[0] = text[i]; many = 1; }
    if (!strcmp(a[1], "mouth")) mouth();
    else if (!strcmp(a[1], "far")) far_off();
    else if (!strcmp(a[1], "all")) {
        own();
        uint64_t h = every(1, &made, &bytes); size_t f = 0, b = 0;
        if (every(8, &f, &b) != h || every(8, &f, &b) != h) SAY("not the same on eight threads\n");
        printf("%zu recipes, %zu files, %zu bytes, %016llx\n", many, made, bytes, (unsigned long long)h);
    } else if (!strcmp(a[1], "race")) {
        pthread_t on[16]; uint64_t h[16] = {0}; if (times > 16) times = 16;
        for (size_t i = 0; i < times; i++) if (pthread_create(&on[i], NULL, runs, &h[i])) return 1;
        for (size_t i = 0; i < times; i++) pthread_join(on[i], NULL);
        for (size_t i = 0; i < times; i++) if (h[i] != h[0]) SAY("not the same side by side\n");
        printf("%zu threads, %zu recipes each\n", times, many);
    } else if (!strcmp(a[1], "held")) {
        for (size_t i = 0, all_ = many; i < all_; i++) {
            text[0] = text[i]; many = 1;
            mem_most();
            every(4, &made, &bytes);
            const size_t held = mem_most() >> 20;
            if (getenv("SAID")) printf("%zu MB\n", held);
            if (held > times) SAY("%zu megabytes at once, and no more than %zu are needed\nof%s\n", held, times, text[0]);
        }
        printf("%zu files, %zu bytes, within %zu megabytes\n", made, bytes, times);
    } else if (!strcmp(a[1], "speed")) {
        for (unsigned k = 1; k <= 8; k += 7) { double best = 1e9; for (size_t i = 0; i < times; i++) { double from = now(); every(k, &made, &bytes); double d = now() - from; if (d < best) best = d; } printf("%u threads: %.1f ms\n", k, best * 1e3); }
    } else if (!strcmp(a[1], "kept")) kept(times);
    else if (!strcmp(a[1], "parts")) parts(times, n > 4 ? atoi(a[4]) : -1);
    else if (!strcmp(a[1], "drafts")) drafts(times);
    else if (!strcmp(a[1], "crowd")) crowd(times);
    else if (!strcmp(a[1], "haunted")) haunted();
    else if (!strcmp(a[1], "fuzz")) fuzz(times);
    else files(kinds, 2, times);
    snprintf(path, sizeof path, "%s/body.glb", folder); unlink(path);
    snprintf(path, sizeof path, "%s/body.fbx", folder); unlink(path);
    rmdir(folder);
    mem_close(&m);
    return 0;
}
