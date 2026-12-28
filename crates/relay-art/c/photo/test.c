// The photograph beside the model by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test cameras <n>  n pictures of a made-up thing from known places: is the camera found, is nothing found wrong where nothing is, and is what is
//                     wrong found where it is
//   test calls <n>    n matches of a picture or several, asked and kept with odd things in them
// run: cameras 5
// run: calls 40
// threads: cameras 1
// threads: calls 6
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "file/png.h"
#include "photo/off.h"
#include "photo/photo.h"
#include "view/folder.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

/// A thing that is another from every side: a foot, a leaning neck, a head to the front and an ear on its left, 0.3 m high. `ear`: how long that is.
static void block(Mem *m, V3s *at, Tris *t, V3 lo, V3 hi, V3 lean) {
    static const uint32_t SIX[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    const uint32_t from = (uint32_t)at->n;
    for (int i = 0; i < 8; i++) PUSH(m, *at, add(v3(i & 1 ? hi.c[0] : lo.c[0], i & 2 ? hi.c[1] : lo.c[1], i & 4 ? hi.c[2] : lo.c[2]), i & 4 ? lean : v3(0.f, 0.f, 0.f)));
    for (int i = 0; i < 12; i++) PUSH(m, *t, ((Tri){{from + SIX[i][0], from + SIX[i][1], from + SIX[i][2]}}));
}
static BodyOf *body(Mem *m, const char *name, float ear) {
    static const char *const MATS[] = {"Clay"};
    V3s at = {0};
    Tris t = {0};
    V3s way = {0};
    Ids none = {0};
    block(m, &at, &t, v3(-.06f, -.05f, 0.f), v3(.07f, .06f, .03f), v3(0.f, 0.f, 0.f));
    block(m, &at, &t, v3(-.03f, -.02f, .03f), v3(.02f, .03f, .2f), v3(.01f, -.03f, 0.f));
    block(m, &at, &t, v3(-.03f, -.13f, .19f), v3(.04f, .02f, .24f), v3(0.f, .01f, 0.f));
    block(m, &at, &t, v3(.02f, -.01f, .23f), v3(.035f, .01f, .23f + ear), v3(.015f, 0.f, 0.f));
    for (size_t i = 0; i < t.n; i++) {
        const Tri x = t.p[i];
        const V3 n = unit(cross(sub(at.p[x.v[1]], at.p[x.v[0]]), sub(at.p[x.v[2]], at.p[x.v[0]])));
        for (int k = 0; k < 3; k++) PUSH(m, way, n);
        PUSH(m, none, 0u);
    }
    Mesh *a = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *a);
    BodyOf *b = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *b);
    *a = mesh_of_tris(m, at, t);
    mesh_set(m, a, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    mesh_set(m, a, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = none});
    mesh_set(m, a, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = none});
    *b = review_asset(m, name, a, MATS, 1, NULL, (Text){"", 0});
    Material x = material_plain();
    x.color = v3(.4f, .2f, .1f);
    x.rough = .6f;
    material_ready(m, &x, 1);
    PUSH(m, b->looks, x);
    return b;
}
static bool thing(const void *of, Mem *m, const char *rel, const char *name, BriefBody *out, Doc **bad) {
    (void)of;
    if (!name || strncmp(name, "SM_", 3)) { *bad = folder_fail(m, rel); return false; }
    *out = (BriefBody){body(m, name, name[3] == 'L' ? .1f : .07f), "0123456789abcdef"};
    return true;
}
static void gone(const char *path) {
    DIR *d = opendir(path);
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        char at[4096];
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || snprintf(at, sizeof at, "%s/%s", path, e->d_name) >= (int)sizeof at) continue;
        if (e->d_type == DT_DIR) gone(at); else unlink(at);
    }
    closedir(d);
    rmdir(path);
}
static Eye picture(Mem *m, const char *top, const char *name, float turn, float tilt, float roll, float lens, const size_t size[2]) {
    const BodyOf *b = body(m, "SM_K", .07f);
    View v = eye_view();
    v.turn = turn; v.tilt = tilt; v.roll = roll; v.lens = lens; v.fill = .8f;
    const SeeCam cam = see_around(m, b->mesh->at.p, b->mesh->at.n, &v, size);
    const SeePhoto p = see_photo(m, b, b->mesh, &cam, size, 2, SEE_LIGHT, 2);
    Rgbas px = {0};
    Bytes file;
    Wrong bad;
    const char *why;
    for (size_t i = 0; i < p.px.n; i++) {
        Rgba c = p.px.p[i];
        for (int k = 0; k < 3; k++) c.c[k] = (uint8_t)((c.c[k] * c.c[3] + 215 * (255 - c.c[3])) / 255);
        c.c[3] = 255;
        PUSH(m, px, c);
    }
    if (!png_write(m, &(PngAsk){.wide = (uint32_t)size[0], .high = (uint32_t)size[1], .kind = PNG_RGBA, .bits = 8}, px.p, px.n * 4, &file, &bad)) SAY("%s\n", bad.why);
    if (!folder_write(m, top, name, file.p, file.n, &why)) SAY("%s\n", why);
    return cam.eye;
}
static Doc *asked(Mem *m, const char *top, const char *ask, unsigned threads) {
    Json j;
    JsonWrong w;
    const MatchMaker k = {NULL, thing};
    if (!json_read(m, ask, strlen(ask), &j, &w)) return NULL;
    return photo_call(m, star_open(m, NULL), top, &j, &k, threads);
}
static uint64_t said(Mem *m, uint64_t h, const char *top, const Doc *d) {
    JsonOut o = json_out(m, false);
    stuff_doc_put(&o, d);
    return memmem(o.to.p, o.to.n, top, strlen(top)) ? h : hashed(h, o.to.p, o.to.n);
}
static const char *text(Mem *m, const Doc *d) { JsonOut o = json_out(m, false); stuff_doc_put(&o, d); return ask_say(m, "%.*s", (int)o.to.n, o.to.p); }
static int cameras(int n) {
    static const float FROM[][4] = {{35.f, 15.f, 0.f, 70.f}, {-70.f, 5.f, 2.f, 85.f}, {150.f, 25.f, -2.f, 50.f}, {0.f, 10.f, 0.f, 110.f}, {-140.f, -6.f, 0.f, 60.f}};
    char top[] = "/tmp/art-photo-XXXXXX";
    uint64_t h = 1;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const float *f = SPOT(FROM, (size_t)i % 5);
        const char *why;
        PhotoKept k;
        const Eye eye = picture(&m, top, "a.png", f[0], f[1], f[2], f[3], (size_t[2]){360, 420});
        const Doc *d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_K\",\"reference\":\"a.png\",\"camera\":\"new\"}", 2);
        if (!photo_named(&m, top, "a", &k, &why)) SAY("camera %d: %s, %s\n", i, why, text(&m, d));
        const float off = 57.29578f * acosf(withinf(dot(k.eye.back, eye.back), -1.f, 1.f));
        if (off > 4.f) SAY("camera %d is %.1f degrees off: %s\n", i, (double)off, text(&m, d));
        // The same model: nothing of it lies wrong by more than a pixel or two.
        if (stuff_doc_get(d, "outline")) SAY("camera %d: the outline of the model itself is told to be wrong: %s\n", i, text(&m, d));
        // One whose ear is too long, by the camera that is kept: that, and where.
        d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_L\",\"reference\":\"a.png\"}", 3);
        if (!strstr(text(&m, d), "too much") && !strstr(text(&m, d), "too high")) SAY("camera %d: a long ear is not told of: %s\n", i, text(&m, d));
        h = said(&m, h, top, d);
        if (i) { mem_close(&m); continue; }
        // By points alone, one of them read wrong.
        static const float AT[6][3] = {{-.06f, -.05f, 0.f}, {.07f, .06f, .03f}, {.07f, -.05f, .03f}, {-.03f, -.13f, .19f}, {.04f, -.12f, .24f}, {.035f, -.01f, .3f}};
        const char *list = "";
        for (int q = 0; q < 6; q++) {
            const V2 at = photo_at(&eye, v3(AT[q][0], AT[q][1], AT[q][2]), 360, 420);
            list = ask_say(&m, "%s%s{\"photo\":[%.1f,%.1f],\"model\":[%.3f,%.3f,%.3f]}", list, q ? "," : "", (double)(at.c[0] + (q == 4 ? 40.f : 0.f)), (double)at.c[1], (double)AT[q][0], (double)AT[q][1], (double)AT[q][2]);
        }
        d = asked(&m, top, ask_say(&m, "{\"path\":\"a.star\",\"asset\":\"SM_K\",\"reference\":\"a.png\",\"camera\":\"by points\",\"points\":[%s]}", list), 2);
        if (!photo_named(&m, top, "by points", &k, &why)) SAY("%s: %s\n", why, text(&m, d));
        if (57.29578f * acosf(withinf(dot(k.eye.back, eye.back), -1.f, 1.f)) > 5.f) SAY("by points it is off: %s\n", text(&m, d));
        if (!strstr(text(&m, d), "point 5 ")) SAY("a point read wrong is not told of: %s\n", text(&m, d));
        h = said(&m, h, top, d);
        // The same, as a picture is asked for with it.
        Json j;
        JsonWrong w;
        static const char ASK[] = "{\"path\":\"a.star\",\"camera\":\"photo:by points\"}", NONE[] = "{\"camera\":\"photo:nobody\"}";
        if (!json_read(&m, ASK, sizeof ASK - 1, &j, &w)) SAY("%s\n", w.why);
        const Json *q = photo_stood(&m, top, &j, &why);
        if (!q || json_get(json_get(q, "camera"), "from")->kind != JSON_LIST || json_get(q, "size")->kind != JSON_LIST) SAY("a camera by its name is none\n");
        if (!json_read(&m, NONE, sizeof NONE - 1, &j, &w) || photo_stood(&m, top, &j, &why) || !strstr(why, "by points")) SAY("a name that is none does not say which there are\n");
        mem_close(&m);
    }
    gone(top);
    printf("%d cameras found, %016llx\n", n, (unsigned long long)h);
    return 0;
}

/// Puts something odd in the place of a value or more of a text of JSON.
static void spoil(Mem *m, uint32_t *s, Bytes *b, int many) {
    static const char *const ODD[] = {"null", "-1", "0", "1e300", "\"x\"", "[]", "{}", "true", "[1,2,3]", "\"\"", "1e-30", "\"new\""};
    for (; many; many--) {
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
static int calls(int n) {
#define ONE "\"path\":\"a.star\",\"asset\":\"SM_K\""
    static const char *const ASKS[] = {"{" ONE ",\"reference\":\"a.png\",\"camera\":\"new\"}", "{" ONE ",\"reference\":[\"a.png\",{\"photo\":\"b.png\",\"camera\":\"side\",\"turn\":-60}]}", "{" ONE ",\"reference\":\"a.png\",\"near\":[1,[20,30]],\"across\":20}",
        "{" ONE ",\"reference\":\"b.png\",\"camera\":\"pts\",\"points\":[{\"photo\":[0.3,0.2],\"model\":[0,0,0.2],\"name\":\"head\"},{\"photo\":[0.5,0.9],\"model\":[0,0,0]},{\"photo\":[0.4,0.5],\"model\":[0.05,0,0.1]},{\"photo\":[0.7,0.6],\"model\":[0,0.1,0.1]}]}",
        "{" ONE ",\"reference\":{\"photo\":\"a.png\",\"box\":[0.1,0.1,0.9,0.95],\"lens\":60},\"inline\":true}", "{" ONE ",\"reference\":[],\"points\":3,\"mine\":\"b.png\"}"};
    char top[] = "/tmp/art-photo-XXXXXX";
    uint32_t s = 7;
    uint64_t h = 1;
    int good = 0;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const char *why;
        if (i % 12 == 0) { picture(&m, top, "a.png", 40.f * real(&s), 20.f, 0.f, 60.f, (size_t[2]){60, 70}); picture(&m, top, "b.png", -60.f, 5.f, 0.f, 60.f, (size_t[2]){80, 50}); }
        Bytes b = {0}, was;
        bytes_put(&m, &b, SPOT(ASKS, (size_t)i % 6), strlen(SPOT(ASKS, (size_t)i % 6)));
        spoil(&m, &s, &b, i / 6 % 3 ? (int)(next(&s) % 3) : 0);
        if (i % 3 == 2 && folder_read(&m, top, PHOTO_CAMERAS, &was, &why) && was.n) { spoil(&m, &s, &was, 2); if (!folder_write(&m, top, PHOTO_CAMERAS, was.p, was.n, &why)) SAY("%s\n", why); }
        const Doc *d = asked(&m, top, ask_say(&m, "%.*s", (int)b.n, b.p), 1 + (unsigned)i % 4);
        if (d) { good += !stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE); h = said(&m, h, top, d); }
        // What nobody can read lies there no longer.
        if (i % 6 == 5) unlink(ask_say(&m, "%s/%s", top, PHOTO_CAMERAS));
        mem_close(&m);
    }
    gone(top);
    if (good < n / 4) SAY("only %d of %d answered\n", good, n);
    printf("%d of %d answered, %016llx\n", good, n, (unsigned long long)h);
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    int n = atoi(argv[2]);
    return !strcmp(argv[1], "cameras") ? cameras(n) : !strcmp(argv[1], "calls") ? calls(n) : 2;
}
