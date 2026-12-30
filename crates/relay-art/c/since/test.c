// What changed since the last version, by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test truths        changes that are known, each told with its number: a move, a turn, a stretch, a size, a colour, a part new or gone, a hole, fewer triangles
//   test versions <n>  n rounds of a made-up recipe in a folder of its own: kept, named, looked at from another, brought back to the byte, the old ones let go
//   test odd <n>       n calls asked with odd things in them, of made-up bodies some of whose points are no numbers, and with what was kept spoilt
// run: truths
// run: versions 30
// run: odd 160
// threads: truths
// threads: odd 24
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "file/png.h"
#include "since/in.h"

#undef SAY
#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

// ---- a small language of boxes: `asset NAME` begins a thing, `box NAME STUFF #rrggbb x y z wide deep high turn split` puts one in it
typedef struct { char name[24], mat[24]; unsigned color; float at[3], size[3], turn; int split; } Slab;
LIST(Slab, Slabs);
typedef struct { const char *name, *key; Slabs of; } Make;
LIST(Make, Makes);
static Makes read_text(Mem *m, const char *text, size_t n) {
    Makes o = {0};
    for (size_t i = 0; i < n;) {
        size_t e = i;
        while (e < n && text[e] != '\n') e++;
        const char *l = ask_say(m, "%.*s", (int)(e - i), text + i);
        char name[24];
        Slab b;
        if (sscanf(l, "asset %23s", name) == 1) PUSH(m, o, ((Make){.name = ask_say(m, "%s", name)}));
        else if (o.n && sscanf(l, "box %23s %23s #%x %f %f %f %f %f %f %f %d", b.name, b.mat, &b.color, &b.at[0], &b.at[1], &b.at[2], &b.size[0], &b.size[1], &b.size[2], &b.turn, &b.split) == 11) PUSH(m, o.p[o.n - 1].of, b);
        i = e + 1;
    }
    for (size_t i = 0; i < o.n; i++) { uint64_t h = 1; for (size_t k = 0; k < o.p[i].of.n; k++) { const Slab *b = &o.p[i].of.p[k]; h = hashed(hashed(h, b->name, strlen(b->name)), b->mat, strlen(b->mat)); h = hashed(h, &b->color, sizeof b->color); h = hashed(h, b->at, sizeof b->at); h = hashed(h, b->size, sizeof b->size); h = hashed(h, &b->turn, sizeof b->turn); h = hashed(h, &b->split, sizeof b->split); } o.p[i].key = ask_say(m, "%064llx", (unsigned long long)h); }
    return o;
}
/// A box with its sides split in squares; `split` below 0: one square of its front is left out.
static void box(Mem *m, const Slab *b, uint32_t part, V3s *at, Tris *tris, Ids *of) {
    const int n = abs(b->split) % 16 + 1;
    const float c = cosf(b->turn * 0.0174532925f), s = sinf(b->turn * 0.0174532925f);
    for (int f = 0; f < 6; f++) {
        const int k = f / 2, u = (k + 1) % 3, v = (k + 2) % 3;
        const uint32_t first = (uint32_t)at->n;
        for (int i = 0; i <= n; i++) for (int j = 0; j <= n; j++) {
            V3 p;
            p.c[k] = (f % 2 ? 0.5f : -0.5f) * b->size[k];
            p.c[u] = ((float)i / (float)n - 0.5f) * b->size[u];
            p.c[v] = ((float)j / (float)n - 0.5f) * b->size[v];
            PUSH(m, *at, v3(c * p.c[0] - s * p.c[1] + b->at[0], s * p.c[0] + c * p.c[1] + b->at[1], p.c[2] + b->at[2]));
        }
        for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) {
            if (b->split < 0 && f == 2 && i == n / 2 && j == n / 2) continue;
            const uint32_t a = first + (uint32_t)(i * (n + 1) + j), d = a + (uint32_t)n + 1;
            const Tri t[2] = {{{a, d, d + 1}}, {{a, d + 1, a + 1}}};
            for (int q = 0; q < 2; q++) { PUSH(m, *tris, f % 2 ? t[q] : ((Tri){{t[q].v[0], t[q].v[2], t[q].v[1]}})); PUSH(m, *of, part); }
        }
    }
}
static BodyOf body_of(Mem *m, const Make *t) {
    V3s at = {0};
    Tris tris = {0};
    Data part = {.kind = OF_U32};
    BodyNames mats = {0};
    Materials looks = {0};
    for (size_t i = 0; i < t->of.n; i++) {
        const Slab *b = &t->of.p[i];
        box(m, b, (uint32_t)i, &at, &tris, &part.u32);
        Material x = material_plain();
        x.name = b->mat;
        for (int k = 0; k < 3; k++) x.color.c[k] = material_to_linear((float)(b->color >> (16 - 8 * k) & 255) / 255.f);
        x.rough = 0.5f;
        PUSH(m, looks, x);
        PUSH(m, mats, b->mat);
    }
    Mesh *s = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *s);
    *s = mesh_of_tris(m, at, tris);
    if (tris.n && (!mesh_set(m, s, "part", BY_FACE, &part) || !mesh_set(m, s, "mat", BY_FACE, &part))) SAY("no layer\n");
    BodyOf o = review_asset(m, t->name, s, mats.p, mats.n, NULL, (Text){"", 0});
    for (size_t i = 0; i < o.parts.n && i < t->of.n; i++) o.parts.p[i].name = t->of.p[i].name;
    o.looks = looks;
    return o;
}
static bool things(void *of, Mem *m, const SinceAt *at, SinceThings *out, BodyNames *files, Doc **bad) {
    Bytes b;
    const char *why;
    (void)of;
    PUSH(m, *files, at->rel);
    PUSH(m, *files, "extra.txt");
    if (at->has) { b = (Bytes){0}; bytes_put(m, &b, at->text.p, at->text.n); } else if (!folder_read(m, at->root, at->rel, &b, &why)) { *bad = folder_fail(m, why); return false; }
    if (b.n > 3 && !memcmp(b.p, "BAD", 3)) { *bad = folder_fail(m, "it cannot be made"); return false; }
    const Makes l = read_text(m, (const char *)b.p, b.n);
    for (size_t i = 0; i < l.n; i++) PUSH(m, *out, ((SinceThing){.name = l.p[i].name, .key = l.p[i].key, .of = &l.p[i]}));
    return true;
}
static bool body(void *of, Mem *m, const SinceThing *t, BodyOf *out, Doc **bad) { (void)of; (void)bad; *out = body_of(m, t->of); return true; }
static const SinceMaker MAKER = {NULL, things, body};

// ---- truths
static const char *lines_of(Mem *m, const char *a, const char *b, SinceSight *sight) {
    const Makes x = read_text(m, a, strlen(a)), y = read_text(m, b, strlen(b));
    BodyOf *p = mem_grow(m, NULL, &(size_t){0}, 2, sizeof *p);
    p[0] = body_of(m, &AT(x, 0));
    p[1] = body_of(m, &AT(y, 0));
    const SinceTold t = since_told(m, &p[0], &p[1], 3);
    const char *o = ask_say(m, "%s\n", t.head);
    for (size_t i = 0; i < t.lines.n; i++) o = ask_say(m, "%s%s\n", o, since_line(m, &t.lines.p[i]));
    *sight = since_sight(m, &p[0], p[0].mesh, &p[1], p[1].mesh, 3);
    return o;
}
#define SEAT "box seat Oak #a08050 0 0 .4 .4 .3 .04 0 6\n"
#define LEGS "box leg Oak #a08050 .15 .1 .2 .04 .04 .4 0 2\nbox arm Iron #707880 -.15 .1 .2 .04 .04 .4 0 2\n"
#define FIRST "asset A\n" SEAT LEGS
/// What nobody sees of a thing: its recipe says it.
static void unseen(void) {
    static RDone done[2] = {{.collide = {.is = COLLIDE_HULL}}, {.collide = {.is = COLLIDE_CONVEX, .convex = 6}}};
    Mem m;
    RAssetRecipe a = {.done = &done[0]}, b = {.done = &done[1]};
    SinceTold t = {.head = ""};
    const char *is = "";
    mem_open(&m);
    const Makes l = read_text(&m, FIRST, sizeof FIRST - 1);
    const BodyOf x = body_of(&m, &l.p[0]);
    PUSH(&m, a.sockets, ((RSocket){.name = recipe_words("Lamp"), .at = {{0., 0., .1}}}));
    PUSH(&m, a.sockets, ((RSocket){.name = recipe_words("Hook")}));
    PUSH(&m, b.sockets, ((RSocket){.name = recipe_words("Lamp"), .at = {{0., 0., .2}}, .rot = {{0., 0., 90.}}}));
    PUSH(&m, b.sockets, ((RSocket){.name = recipe_words("Door"), .at = {{.1, 0., 0.}}}));
    PUSH(&m, done[1].lods, .5);
    since_asked(&m, &a, &b, x.mesh, &t);
    for (size_t i = 0; i < t.lines.n; i++) is = ask_say(&m, "%s%s\n", is, since_line(&m, &t.lines.p[i]));
    static const char WANT[] = "socket Lamp: moved 100.0 mm along +z; rot (0, 0, 0) to (0, 0, 90)\nnew: socket Door at [0.1000, 0.0000, 0.0000]\ngone: socket Hook\ncollision: 6 convex pieces, was one hull\nlods: 0.5, was none\n";
    if (!t.any || strcmp(is, WANT)) SAY("sockets and collision:\n%s", is);
    t = (SinceTold){.head = ""};
    since_asked(&m, &a, &a, x.mesh, &t);
    if (t.any || t.lines.n) SAY("nothing asked otherwise, and told of\n");
    done[1].lods = (Reals){0};
    mem_close(&m);
}
static int truths(void) {
    static const struct { const char *what, *a, *b, *must[4], *not_[2]; float seen; } ALL[] = {
        {"nothing", FIRST, FIRST, {0}, {"moved", "#"}, 0.f},
        {"a move", FIRST, "asset A\n" SEAT "box leg Oak #a08050 .15 .1 .23 .04 .04 .4 0 2\nbox arm Iron #707880 -.15 .1 .2 .04 .04 .4 0 2\n", {"leg: moved 30.0 mm along +z\n"}, {"surface", "arm"}, .01f},
        {"a move aslant", FIRST, "asset A\n" SEAT "box leg Oak #a08050 .12 .06 .2 .04 .04 .4 0 2\nbox arm Iron #707880 -.15 .1 .2 .04 .04 .4 0 2\n", {"leg: moved 50.0 mm, by [-30.0, -40.0, 0.0]"}, {"turned"}, .01f},
        {"two alike", FIRST, "asset A\n" SEAT "box leg Oak #a08050 .15 .12 .2 .04 .04 .4 0 2\nbox arm Iron #707880 -.15 .12 .2 .04 .04 .4 0 2\n", {"leg, arm: moved 20.0 mm along +y"}, {"turned"}, .01f},
        {"all of it", FIRST, "asset A\nbox seat Oak #a08050 0 0 .5 .4 .3 .04 0 6\nbox leg Oak #a08050 .15 .1 .3 .04 .04 .4 0 2\nbox arm Iron #707880 -.15 .1 .3 .04 .04 .4 0 2\n", {"all of it moved 100.0 mm along +z"}, {"seat"}, .1f},
        {"a turn", FIRST, "asset A\nbox seat Oak #a08050 0 0 .4 .4 .3 .04 25 6\n" LEGS, {"seat: turned 25 degrees about z"}, {"surface", "moved"}, .02f},
        {"a turn of other triangles", FIRST, "asset A\nbox seat Oak #a08050 0 0 .4 .4 .3 .04 12 9\n" LEGS, {"seat: turned 12 degrees about z", "triangles: seat 588 to 1200"}, {"surface"}, .01f},
        {"a stretch", FIRST, "asset A\nbox seat Oak #a08050 0 0 .4 .5 .3 .04 0 6\n" LEGS, {"seat: 400.0 to 500.0 mm wide\n", "400.0 to 500.0 mm wide"}, {"surface", "moved"}, .02f},
        {"a size", FIRST, "asset A\nbox seat Oak #a08050 0 0 .4 .6 .45 .06 0 6\n" LEGS, {"seat: 1.50 times as large"}, {"surface"}, .05f},
        {"a colour", FIRST, "asset A\nbox seat Oak #503010 0 0 .4 .4 .3 .04 0 6\n" LEGS, {"Oak of seat: darker", "#a08050 to #503010"}, {"moved", "arm"}, .1f},
        {"another stuff", FIRST, "asset A\nbox seat Pine #e0c090 0 0 .4 .4 .3 .04 0 6\n" LEGS, {"seat: Pine now, not Oak; lighter"}, {"new:", "gone:"}, .1f},
        {"a part gone", FIRST, "asset A\n" SEAT "box leg Oak #a08050 .15 .1 .2 .04 .04 .4 0 2\n", {"gone: arm (Iron, 40.0 x 40.0 x 400.0 mm)"}, {"new:"}, .01f},
        {"a part new", FIRST, FIRST "box knob Gold #ffcc20 0 0 .5 .06 .06 .06 0 1\n", {"new: knob (Gold, 60.0 x 60.0 x 60.0 mm) at [0.0000, 0.0000, 0.5000]"}, {"gone:"}, .005f},
        {"a hole", "asset A\n" SEAT, "asset A\nbox seat Oak #a08050 0 0 .4 .4 .3 .04 0 -6\n", {"a piece gone or an opening", "588"}, {"moved"}, .0f},
        {"names that moved on", "asset A\n" SEAT "box leg#1 Oak #a08050 .15 .1 .2 .04 .04 .4 0 2\nbox leg#2 Oak #a08050 -.15 .1 .2 .04 .04 .3 0 2\n",
            "asset A\n" SEAT "box leg#1 Oak #a08050 0 -.1 .2 .04 .04 .4 9 2\nbox leg#2 Oak #a08050 .15 .1 .2 .04 .04 .4 0 2\nbox leg#3 Oak #a08050 -.15 .1 .2 .04 .04 .3 0 2\n", {"new: leg#1"}, {"moved", "gone"}, .01f},
        {"more triangles alone", "asset A\n" SEAT, "asset A\nbox seat Oak #a08050 0 0 .4 .4 .3 .04 0 12\n", {"588 to 2028 triangles"}, {"surface", "fine form"}, 0.f},
    };
    size_t n = sizeof ALL / sizeof *ALL;
    for (size_t i = 0; i < n; i++) {
        Mem m;
        SinceSight s;
        mem_open(&m);
        const char *is = lines_of(&m, ALL[i].a, ALL[i].b, &s);
        for (int k = 0; k < 4 && ALL[i].must[k]; k++) if (!strstr(is, ALL[i].must[k])) SAY("%s: \"%s\" is not in\n%s", ALL[i].what, ALL[i].must[k], is);
        for (int k = 0; k < 2 && ALL[i].not_[k]; k++) if (strstr(is, ALL[i].not_[k])) SAY("%s: \"%s\" is in\n%s", ALL[i].what, ALL[i].not_[k], is);
        if (s.seen < ALL[i].seen || (ALL[i].seen <= 0.f && strcmp(ALL[i].what, "a hole") && s.seen > 0.f)) SAY("%s: %.4f of it is seen to be another\n", ALL[i].what, (double)s.seen);
        mem_close(&m);
    }
    // The place that is shown is where the change is: a knob on one corner.
    Mem m;
    SinceSight s;
    mem_open(&m);
    lines_of(&m, FIRST, FIRST "box knob Gold #ffcc20 -.18 -.13 .43 .02 .02 .02 0 1\n", &s);
    if (!s.is || len(sub(s.at, v3(-.18f, -.13f, .43f))) > .03f || s.whole) SAY("a knob is looked for at %.3f %.3f %.3f\n", (double)s.at.c[0], (double)s.at.c[1], (double)s.at.c[2]);
    mem_close(&m);
    unseen();
    printf("%zu changes told as they are\n", n + 2);
    return 0;
}

// ---- versions
static void gone(const char *path) {
    DIR *d = opendir(path);
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        char at[4096];
        struct stat s;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || snprintf(at, sizeof at, "%s/%s", path, e->d_name) >= (int)sizeof at) continue;
        if (!lstat(at, &s) && S_ISDIR(s.st_mode)) gone(at); else unlink(at);
    }
    closedir(d);
    rmdir(path);
}
static size_t files_in(const char *path) {
    size_t n = 0;
    DIR *d = opendir(path);
    if (!d) return 0;
    for (struct dirent *e; (e = readdir(d));) n += e->d_name[0] != '.';
    closedir(d);
    return n;
}
static Doc *asked(Mem *m, const char *top, const char *says) {
    Json j;
    JsonWrong w;
    if (!json_read(m, says, strlen(says), &j, &w)) SAY("%s is no JSON\n", says);
    return since_call(m, star_open(m, NULL), top, &j, &MAKER, 2);
}
static const char *said(Mem *m, const Doc *d) { const Bytes b = folder_text(m, d); return ask_say(m, "%.*s", (int)b.n, (const char *)b.p); }
static bool is_no(const Doc *d) { return stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE); }
static void put(Mem *m, const char *top, const char *rel, const char *text) { const char *why; if (!folder_write(m, top, rel, text, strlen(text), &why)) SAY("%s\n", why); }
static const char *got(Mem *m, const char *top, const char *rel) { Bytes b; const char *why; if (!folder_read(m, top, rel, &b, &why)) return "none"; return ask_say(m, "%.*s", (int)b.n, b.n ? (const char *)b.p : ""); }
static int versions(int n) {
    char top[] = "/tmp/art-since-XXXXXX";
    uint32_t s = 5;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const char *rel = "art/a.star", *text = ask_say(&m, "asset A\n" SEAT "box leg Oak #a08050 .15 .1 .2 .04 .04 .%d 0 2\n", 20 + i), *extra = ask_say(&m, "extra %d", i / 3);
        put(&m, top, rel, text);
        put(&m, top, "extra.txt", extra);
        Doc *d = asked(&m, top, i == 4 ? "{\"path\":\"art/a.star\",\"label\":\"good\"}" : "{\"path\":\"art/a.star\"}");
        const char *is = said(&m, d);
        if (is_no(d) || (i ? !strstr(is, "leg: ") || !strstr(is, "\"tokens\"") : !strstr(is, "\"first\":true"))) SAY("round %d: %s\n", i, is);
        // Asked once more without an edit it is the same change.
        if (i && i % 7 == 0 && strcmp(said(&m, stuff_doc_get(asked(&m, top, "{\"path\":\"art/a.star\"}"), "changed")), said(&m, stuff_doc_get(d, "changed")))) SAY("round %d: another answer the second time\n", i);
        if (i > 4 && i % 5 == 0) {
            d = asked(&m, top, "{\"path\":\"art/a.star\",\"back\":\"good\"}");
            const char *old = ask_say(&m, "asset A\n" SEAT "box leg Oak #a08050 .15 .1 .2 .04 .04 .24 0 2\n");
            if (is_no(d) || strcmp(got(&m, top, rel), old) || strcmp(got(&m, top, "extra.txt"), "extra 1")) SAY("round %d: not brought back: %s\n%s", i, said(&m, d), got(&m, top, rel));
            d = asked(&m, top, "{\"path\":\"art/a.star\",\"back\":\"before\"}");
            if (is_no(d) || strcmp(got(&m, top, rel), text) || strcmp(got(&m, top, "extra.txt"), extra)) SAY("round %d: that was not taken back: %s\n", i, said(&m, d));
        }
        SinceVersions l;
        const char *why;
        if (!since_versions(&m, top, rel, &l, &why)) SAY("%s\n", why);
        // Its folder has a list and what the list says, and no more; the picture lies beside it.
        if (l.n > 13 || files_in(ask_say(&m, "%s/%s", top, since_home(&m, rel))) != l.n + 1) SAY("round %d: %zu versions and %zu files\n", i, l.n, files_in(ask_say(&m, "%s/%s", top, since_home(&m, rel))));
        if (i > 4 && !since_named(&m, &l, "good")) SAY("round %d: a version with a name is gone\n", i);
        // One changed by hand is told, not taken for what it was.
        if (i == n - 1) {
            const SinceVersion *v = since_named(&m, &l, "good");
            put(&m, top, ask_say(&m, "%s/%llu/%s", since_home(&m, rel), (unsigned long long)v->id, rel), "asset B\n");
            d = asked(&m, top, "{\"path\":\"art/a.star\",\"back\":\"good\"}");
            if (!is_no(d) || !strstr(said(&m, d), "changed by hand") || strcmp(got(&m, top, rel), text)) SAY("changed by hand: %s\n", said(&m, d));
        }
        // What was only made is a version too, to look back on where none was looked at.
        put(&m, top, "b.star", ask_say(&m, "asset A\nbox x Oak #a08050 0 0 0 1 1 .%d 0 1\n", 10 + next(&s) % 80));
        BodyNames f = {0};
        PUSH(&m, f, "b.star");
        since_note(top, "b.star", &f);
        mem_close(&m);
    }
    Mem m;
    mem_open(&m);
    put(&m, top, "b.star", "asset A\nbox x Oak #a08050 0 0 0 1 2 1 0 1\n");
    const Doc *d = asked(&m, top, "{\"path\":\"b.star\",\"keep\":false}");
    if (!strstr(said(&m, d), "1000 to 2000 mm deep")) SAY("against what was only made: %s\n", said(&m, d));
    // A list that leads out of the folder leads nowhere.
    put(&m, top, ".relay-art/snap/c/snaps.json", "[{\"id\":1,\"label\":\"x\",\"files\":[[\"c.star\",\"00\",3,true],[\"../../out.txt\",\"00\",3,true]]}]");
    put(&m, top, "c.star", FIRST);
    if (!is_no(asked(&m, top, "{\"path\":\"c.star\",\"back\":\"x\"}"))) SAY("a path that leads out was followed\n");
    put(&m, top, ".relay-art/snap/c/snaps.json", "[{\"id\":1,\"label\":\"x\",\"files\":[[\"c.star\",\"00\",3,true],[\".Git/hooks/pre-commit\",\"00\",3,true]]}]");
    if (!strstr(said(&m, asked(&m, top, "{\"path\":\"c.star\",\"back\":\"x\"}")), "no version")) SAY("a file of git's own may be written\n");
    if (strcmp(got(&m, top, ".relay-art/snap/.gitignore"), "*\n")) SAY("git sees the versions\n");
    mem_close(&m);
    gone(top);
    printf("%d rounds kept and brought back\n", n);
    return 0;
}

// ---- odd things
static void spoil(Mem *m, uint32_t *s, Bytes *b, int many) {
    static const char *const ODD[] = {"null", "-1", "0", "1e300", "\"x\"", "[]", "{}", "true", "\"A\"", "[1,2,3]", "\"\\u00e9\"", "\"\"", "18446744073709551615", "\"../a.star\"", "\"/etc/passwd\"", "\"nan\"", "\"a.star\\u0000\""};
    for (; many && b->n; many--) {
        size_t from = next(s) % b->n, to = from;
        while (from && !strchr(":,[", b->p[from - 1])) from--;
        while (to < b->n && !strchr(",]}", b->p[to])) to++;
        const char *odd = SPOT(ODD, next(s) % (sizeof ODD / sizeof *ODD));
        Bytes c = {0};
        bytes_put(m, &c, b->p, from);
        bytes_put(m, &c, odd, strlen(odd));
        if (to < b->n) bytes_put(m, &c, b->p + to, b->n - to);
        *b = c;
    }
}
static int odd(int n) {
    static const char *const ASKS[] = {"{\"path\":\"a.star\",\"label\":\"one\"}", "{\"path\":\"a.star\",\"meant\":[\"A\",\"Z\"],\"against\":\"last\"}", "{\"path\":\"a.star\",\"against\":\"one\",\"keep\":false,\"asset\":\"A\"}",
        "{\"path\":\"a.star\",\"against\":3}", "{\"path\":\"a.star\",\"back\":\"one\"}", "{\"path\":\"a.star\",\"back\":2}", "{\"path\":\"a.star\",\"photo\":\"a.star\"}", "{\"path\":\"a.star\",\"against\":\"HEAD\"}", "{\"path\":\"a.star\",\"against\":\"b.star\"}"};
    static const char *const NUMBERS[] = {"nan", "inf", "0", "1e30", "-1e-30", "1e-9"};
    char top[] = "/tmp/art-since-XXXXXX";
    uint32_t s = 91;
    int good = 0;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const char *a = SPOT(ASKS, (size_t)i % (sizeof ASKS / sizeof *ASKS));
        Bytes b = {0};
        bytes_put(&m, &b, a, strlen(a));
        spoil(&m, &s, &b, i / 9 % 4 ? 0 : 1 + i % 2);
        for (int f = 0; f < 2; f++) if (next(&s) % 2) {
            const char *t = "";
            for (uint32_t q = next(&s) % 9 ? 1 + next(&s) % 3 : 0; q; q--) {
                t = ask_say(&m, "%sasset %c\n", t, 'A' + next(&s) % 4);
                for (uint32_t k = next(&s) % 5; k; k--) {
                    const char *v[7];
                    for (int c = 0; c < 7; c++) { const bool is = next(&s) % 40; const float x = real(&s) * 2.f - (c < 3 ? 1.f : 0.f); v[c] = is ? ask_say(&m, "%.3f", (double)x) : SPOT(NUMBERS, next(&s) % 6); }
                    const uint32_t name = next(&s) % 3, mat = next(&s) % 3, color = next(&s) & 0xffffff;
                    t = ask_say(&m, "%sbox p%u M%u #%06x %s %s %s %s %s %s %s %d\n", t, name, mat, color, v[0], v[1], v[2], v[3], v[4], v[5], v[6], (int)(next(&s) % 9) - 3);
                }
            }
            if (next(&s) % 20 == 0) t = "BAD";
            put(&m, top, f ? "b.star" : "a.star", t);
        }
        // What is kept may be anything too; once it is spoilt nothing would be answered any more, so it goes now and then.
        const char *kept = ".relay-art/snap/a/snaps.json", *why;
        Bytes was;
        if (i % 5 == 1) unlink(ask_say(&m, "%s/%s", top, kept));
        if (i % 5 == 4 && folder_read(&m, top, kept, &was, &why) && was.n) {
            if (i % 2) spoil(&m, &s, &was, 2); else for (int t = 0; t < 3; t++) { const size_t q = next(&s) % was.n; const uint32_t is = next(&s); was.p[q] = (uint8_t)is; }
            if (!folder_write(&m, top, kept, was.p, was.n, &why)) SAY("%s\n", why);
        }
        Json j;
        JsonWrong w;
        if (json_read(&m, b.p, b.n, &j, &w) && j.kind == JSON_OBJECT) {
            const Doc *d = since_call(&m, star_open(&m, NULL), top, &j, &MAKER, 3);
            good += !is_no(d);
            size_t lines = 0;
            const Doc *l = stuff_doc_get(d, "changed");
            for (size_t k = 0; l && k < l->of.n; k++) { const Doc *c = stuff_doc_get(l->of.p[k].is, "change"); lines += c ? c->of.n : 0; }
            if (lines > 10) SAY("%zu lines: %s\n", lines, said(&m, d));
        }
        mem_close(&m);
    }
    gone(top);
    printf("%d of %d answered\n", good, n);
    return 0;
}
int main(int argc, char **argv) {
    const int n = argc > 2 ? atoi(argv[2]) : 1;
    if (argc > 1 && !strcmp(argv[1], "truths")) return truths();
    if (argc > 1 && !strcmp(argv[1], "versions")) return versions(n);
    if (argc > 1 && !strcmp(argv[1], "odd")) return odd(n);
    return printf("test truths | versions <n> | odd <n>\n"), 1;
}
