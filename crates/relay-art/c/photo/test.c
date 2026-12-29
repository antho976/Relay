// The photograph beside the model by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test cameras <n>  n pictures of a made-up thing from known places: is the camera found, is nothing found wrong where nothing is, and is what is
//                     wrong found where it is
//   test calls <n>    n matches of a picture or several, asked and kept with odd things in them
//   test sides <n>    a board that is as high and as wide from behind, with other lines there: seen from the front, from behind and aslant, its model right and a
//                     little wrong, by another light: never the wrong side; one with the same on both is taken for its front; one with nothing on it that
//                     tells is told as undecided, with nothing said of its outline and no camera kept, until the agent says which side it is
//   test gap <n>      a handle whose hole the cut has shut, beside a model without the handle: the hole is ground again, the handle is not
//   test inside <n>   the same outline with and without what lies within it: told by the number for the inside and not by the outline's, shown close up where that
//                     is; and what the numbers are made with says the same as the plain way of it
// run: cameras 5
// run: inside 2
// run: gap 1
// run: sides 3
// run: calls 40
// threads: cameras 1
// threads: sides 1
// threads: calls 6
// threads: inside 1
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "file/png.h"
#include "photo/inside.h"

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
/// A thing with a round top on a foot, whose left is like its right. `kind`: 'F' bars across its front and one upright behind, 'S' the same on both sides, 'N' plain, with
/// only its nose to tell the front by; `wide`: how wide its head is.
static BodyOf *board(Mem *m, const char *name, char kind, float wide) {
    static const char *const MATS[] = {"Clay", "Dark"};
    V3s at = {0}, way = {0};
    Tris t = {0};
    Ids mat = {0}, none = {0};
    const V3 o = v3(0.f, 0.f, 0.f);
    block(m, &at, &t, v3(-.08f, -.04f, 0.f), v3(.08f, .04f, .03f), o);
    block(m, &at, &t, v3(-.03f, -.03f, .03f), v3(.03f, .03f, .1f), o);
    block(m, &at, &t, v3(-wide, -.03f, .1f), v3(wide, .03f, .26f), o);
    block(m, &at, &t, v3(-.6f * wide, -.03f, .26f), v3(.6f * wide, .03f, .29f), o);
    const size_t plain = t.n;
    if (kind != 'N') for (int side = 0; side < (kind == 'S' ? 2 : 1); side++) for (int i = 0; i < 3; i++) {
        const float z = .13f + .04f * (float)i, y = side ? .0285f : -.0315f;
        block(m, &at, &t, v3(-.8f * wide, y, z), v3(-.1f * wide, y + .003f, z + .014f), o);
        block(m, &at, &t, v3(.1f * wide, y, z), v3(.8f * wide, y + .003f, z + .014f), o);
    }
    if (kind == 'F') { block(m, &at, &t, v3(-.012f, .0285f, .11f), v3(.012f, .0315f, .25f), o); block(m, &at, &t, v3(-.7f * wide, .0285f, .235f), v3(.7f * wide, .0315f, .245f), o); }
    for (size_t i = 0; i < t.n; i++) {
        const Tri x = t.p[i];
        const V3 n = unit(cross(sub(at.p[x.v[1]], at.p[x.v[0]]), sub(at.p[x.v[2]], at.p[x.v[0]])));
        for (int k = 0; k < 3; k++) PUSH(m, way, n);
        PUSH(m, mat, i >= plain);
        PUSH(m, none, 0u);
    }
    Mesh *a = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *a);
    BodyOf *b = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *b);
    *a = mesh_of_tris(m, at, t);
    mesh_set(m, a, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    mesh_set(m, a, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    mesh_set(m, a, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = none});
    *b = review_asset(m, name, a, MATS, 2, NULL, (Text){"", 0});
    for (int i = 0; i < 2; i++) {
        Material x = material_plain();
        x.color = i ? v3(.03f, .03f, .035f) : v3(.4f, .3f, .2f);
        x.rough = .6f;
        material_ready(m, &x, 1);
        PUSH(m, b->looks, x);
    }
    return b;
}
/// The photograph's pixels are the ground's and the thing's by what lies there; its cut has the hole in it, as cuts do that shut small ones.
static int gap(void) {
    enum { W = 200, H = 260 };
    Mem m;
    mem_open(&m);
    const BodyOf *b = body(&m, "SM_K", .07f);
    View v = eye_view();
    v.turn = 90.f; v.fill = .8f;
    const SeeCam cam = see_around(&m, b->mesh->at.p, b->mesh->at.n, &v, (size_t[2]){W, H});
    PlateOf p = {.w = W, .h = H, .by = 1.f};
    CutOf c = {.w = W, .h = H, .how = "colour"};
    Flags hole = {0}, bar = {0};
    // Behind the neck, clear of it and of the foot.
    const V2 lo = photo_at(&cam.eye, v3(0.f, .036f, .175f), W, H), hi = photo_at(&cam.eye, v3(0.f, .1f, .07f), W, H);
    const SeeSeen seen = see_seen(&m, b->mesh, &cam, (size_t[2]){W, H}, NULL, 1);
    const float wide = 7.f;
    for (size_t i = 0; i < W * H; i++) {
        const float x = (float)(i % W) + .5f, y = (float)(i / W) + .5f;
        const bool on = seen.tri.p[i] != SEE_NONE, in = !on && x > lo.c[0] - 8.f && x < hi.c[0] && y > lo.c[1] && y < hi.c[1], open = in && x < hi.c[0] - wide && y > lo.c[1] + wide && y < hi.c[1] - wide;
        const uint8_t g = (uint8_t)(200 + i / W % 5), d = (uint8_t)(70 + i % 7);
        PUSH(&m, p.px, ((on || in) && !open ? (Rgba){{d, (uint8_t)(d - 20), 40, 255}} : (Rgba){{g, g, g, 255}}));
        PUSH(&m, c.mask, on || in);
        PUSH(&m, hole, open);
        PUSH(&m, bar, in && !open);
    }
    SeeLight lit;
    const PhotoStage s = photo_stage(&m, b, b->mesh, &p, &c, &cam.eye, (float[4]){0.f, 0.f, W, H}, (size_t[2]){W, H}, true, &lit, false, 2);
    size_t holes = 0, shut = 0, bars = 0, lost = 0;
    for (size_t i = 0; i < W * H; i++) { holes += hole.p[i]; shut += hole.p[i] && s.g.want.on.p[i]; bars += bar.p[i]; lost += bar.p[i] && !s.g.want.on.p[i]; }
    if (holes < 200 || bars < 200) SAY("the test's own handle is none: %zu and %zu pixels\n", holes, bars);
    if (shut * 10 > holes || lost * 10 > bars) SAY("of a hole of %zu pixels %zu are still shut, of a handle of %zu %zu are gone\n", holes, shut, bars, lost);
    mem_close(&m);
    printf("a hole and its handle told apart\n");
    return 0;
}
static bool thing(const void *of, Mem *m, const char *rel, const char *name, BriefBody *out, Doc **bad) {
    (void)of;
    if (!name || strncmp(name, "SM_", 3)) { *bad = folder_fail(m, rel); return false; }
    // SM_BF: a board with its marks, SM_BFw: the same made a little wrong.
    *out = (BriefBody){name[3] == 'B' && name[4] ? board(m, name, name[4], name[5] ? .1f : .09f) : body(m, name, name[3] == 'L' ? .1f : .07f), "0123456789abcdef"};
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
static Eye picture_of(Mem *m, const BodyOf *b, SeeLight light, const char *top, const char *name, float turn, float tilt, float roll, float lens, const size_t size[2]) {
    View v = eye_view();
    v.turn = turn; v.tilt = tilt; v.roll = roll; v.lens = lens; v.fill = .8f;
    const SeeCam cam = see_around(m, b->mesh->at.p, b->mesh->at.n, &v, size);
    const SeePhoto p = see_photo(m, b, b->mesh, &cam, size, 2, light, 2);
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
static Eye picture(Mem *m, const char *top, const char *name, float turn, float tilt, float roll, float lens, const size_t size[2]) { return picture_of(m, body(m, "SM_K", .07f), SEE_LIGHT, top, name, turn, tilt, roll, lens, size); }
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

static int sides(int n) {
    static const float FROM[6][3] = {{3.f, 6.f, 85.f}, {177.f, 8.f, 70.f}, {28.f, 12.f, 60.f}, {-155.f, 10.f, 85.f}, {-20.f, 0.f, 100.f}, {160.f, 20.f, 50.f}};
    char top[] = "/tmp/art-photo-XXXXXX";
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const float *f = SPOT(FROM, (size_t)i % 6);
        const char *why;
        PhotoKept k;
        const Eye eye = picture_of(&m, board(&m, "SM_BF", 'F', .09f), (SeeLight){45.f, 25.f, 1.f, false}, top, "a.png", f[0], f[1], 0.f, f[2], (size_t[2]){300, 340});
        for (int wrong = 0; wrong < 2; wrong++) {
            const Doc *d = asked(&m, top, ask_say(&m, "{\"path\":\"a.star\",\"asset\":\"SM_BF%s\",\"reference\":\"a.png\",\"camera\":\"new\"}", wrong ? "w" : ""), 2);
            if (!photo_named(&m, top, "a", &k, &why)) SAY("side %d, %d: %s, %s\n", i, wrong, why, text(&m, d));
            const float off = 57.29578f * acosf(withinf(dot(k.eye.back, eye.back), -1.f, 1.f));
            if (off > (wrong ? 15.f : 6.f)) SAY("side %d, %d is %.1f degrees off: %s\n", i, wrong, (double)off, text(&m, d));
        }
        if (i) { mem_close(&m); continue; }
        // A camera of the other side that was kept is not believed.
        k.cam.aim.turn += 180.f; k.name = "a"; k.said = false;
        if (!photo_put(&m, top, &k, 340, &why)) SAY("%s\n", why);
        const Doc *d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_BF\",\"reference\":\"a.png\"}", 2);
        if (!photo_named(&m, top, "a", &k, &why) || dot(k.eye.back, eye.back) < .98f || !strstr(text(&m, d), "from its other side")) SAY("a kept camera of the wrong side is believed: %s\n", text(&m, d));
        // The same on both sides.
        picture_of(&m, board(&m, "SM_BS", 'S', .09f), SEE_LIGHT, top, "s.png", 180.f, 5.f, 0.f, 85.f, (size_t[2]){300, 340});
        d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_BS\",\"reference\":\"s.png\"}", 2);
        if (stuff_doc_get(d, "undecided") || !photo_named(&m, top, "s", &k, &why) || fabsf(k.cam.aim.turn) > 90.f) SAY("the same on both sides is not taken for its front: %s\n", text(&m, d));
        // Of a photograph with nothing within, against a model with bars on one side: either may be right.
        picture_of(&m, board(&m, "SM_BN", 'N', .09f), (SeeLight){0.f, 10.f, .2f, false}, top, "n.png", 0.f, 0.f, 0.f, 85.f, (size_t[2]){300, 340});
        d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_BFw\",\"reference\":[\"n.png\"]}", 2);
        if (!stuff_doc_get(d, "undecided") || stuff_doc_get(d, "outline") || stuff_doc_get(d, "photos") || photo_named(&m, top, "n", &k, &why)) SAY("nobody can tell, and it is not said so: %s\n", text(&m, d));
        d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_BFw\",\"reference\":[{\"path\":\"n.png\",\"turn\":\"back\"},{\"photo\":\"a.png\",\"turn\":0}]}", 2);
        if (stuff_doc_get(d, "undecided") || !photo_named(&m, top, "n", &k, &why) || fabsf(k.cam.aim.turn) < 150.f || !k.said) SAY("the side that is said is not taken: %s\n", text(&m, d));
        d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_BF\",\"reference\":[{\"path\":\"n.png\",\"side\":0}]}", 1);
        if (!strstr(text(&m, d), "turn (the side")) SAY("a wrong word does not say the right one: %s\n", text(&m, d));
        d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_BF\",\"reference\":[{\"path\":\"n.png\",\"turn\":\"behind\"}]}", 1);
        if (!strstr(text(&m, d), "180 the back")) SAY("a turn that is none is passed over: %s\n", text(&m, d));
        mem_close(&m);
    }
    gone(top);
    printf("%d sides told apart\n", n);
    return 0;
}

/// One number of an answer's score, or -1.
static double score(const Doc *d, const char *key) { double x; return stuff_doc_f64(stuff_doc_get(stuff_doc_get(d, "score"), key), &x) ? x : -1.; }
static void plain(uint32_t *s) {
    enum { W = 37, H = 29 };
    Mem m;
    mem_open(&m);
    Floats v = {0};
    Flags on = {0};
    Rgbas px = {0};
    for (size_t i = 0; i < W * H; i++) { PUSH(&m, v, real(s)); PUSH(&m, on, next(s) % 5 > 0); PUSH(&m, px, ((Rgba){{(uint8_t)next(s), (uint8_t)next(s), (uint8_t)next(s), 255}})); }
    const float soft = .5f + 5.f * real(s);
    const int r = (int)ceilf(soft * 2.5f);
    const Floats got = sides_blur(&m, &v, &on, W, H, soft, 3);
    float a[2][W * H], b[2][W * H];
    for (int i = 0; i < W * H; i++) { b[0][i] = AT(on, i) ? 1.f : 0.f; a[0][i] = AT(v, i) * b[0][i]; }
    for (int turn = 0; turn < 2; turn++) {
        for (int i = 0; i < W * H; i++) {
            float x = 0.f, y = 0.f;
            for (int j = -r; j <= r; j++) {
                const int u = i % W + (turn ? 0 : j), t = i / W + (turn ? j : 0);
                if (u < 0 || t < 0 || u >= W || t >= H) continue;
                const float k = expf(-(float)(j * j) / (2.f * soft * soft));
                x += a[turn][t * W + u] * k;
                y += b[turn][t * W + u] * k;
            }
            a[!turn][i] = x;
            b[!turn][i] = y;
            if (turn && memcmp(&AT(got, i), &(float){y > 1e-4f ? x / y : 0.f}, sizeof(float))) SAY("softened by %.2f, pixel %d is %.9g, not %.9g\n", (double)soft, i, (double)AT(got, i), (double)(x / y));
        }
        // The second goes from what the first left; a[1] is that already.
    }
    V3 lab[W * H];
    subject_labs(px.p, px.n, 2, lab);
    for (size_t i = 0; i < px.n; i++) { const V3 one = subject_lab(px.p[i]); if (memcmp(&one, &lab[i], sizeof one)) SAY("a colour by itself is another than among many\n"); }
    mem_close(&m);
}
static int inside(int n) {
    static const float FROM[2][3] = {{4.f, 6.f, 85.f}, {-24.f, 10.f, 70.f}};
    char top[] = "/tmp/art-photo-XXXXXX";
    uint32_t s = 3;
    for (int i = 0; i < 20; i++) plain(&s);
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const float *f = SPOT(FROM, (size_t)i % 2);
        const char *why;
        const Eye eye = picture_of(&m, board(&m, "SM_BF", 'F', .09f), SEE_LIGHT, top, "a.png", f[0], f[1], 0.f, f[2], (size_t[2]){600, 680});
        double in[2], out[2];
        for (int bare = 0; bare < 2; bare++) {
            const Doc *d = asked(&m, top, ask_say(&m, "{\"path\":\"a.star\",\"asset\":\"SM_B%s\",\"reference\":{\"path\":\"a.png\",\"turn\":%.0f},\"camera\":\"new\"}", bare ? "N" : "F", (double)f[0]), 2);
            const Doc *places = stuff_doc_get(d, "inside");
            Bytes png;
            in[bare] = score(d, "inside");
            out[bare] = score(d, "outline");
            float x = 0.f, y = 0.f;
            const char *a = text(&m, stuff_doc_at(places, 0));
            const char *at = strstr(a, "photo [");
            if (!at || sscanf(at, "photo [%f, %f]", &x, &y) != 2) SAY("inside %d, %d: no place is shown: %s\n", i, bare, text(&m, d));
            const V2 mid = photo_at(&eye, v3(0.f, -.03f, .18f), 600, 680);
            if (hypotf(x - mid.c[0], y - mid.c[1]) > 120.f) SAY("inside %d, %d: the first place is %.0f, %.0f, not about the bars at %.0f, %.0f\n", i, bare, (double)x, (double)y, (double)mid.c[0], (double)mid.c[1]);
            if (!folder_read(&m, top, ".relay-art/match/SM_BF.png", &png, &why) || png.n < 24 || (png.p[18] << 8 | png.p[19]) < 3 * PHOTO_FIRST || (png.p[22] << 8 | png.p[23]) < PHOTO_FIRST + 200) SAY("inside %d, %d: the picture has no close-ups\n", i, bare);
        }
        if (!(in[0] >= 60. && in[1] <= in[0] - 25.) || fabs(out[0] - out[1]) > 5. || out[1] < 85.) SAY("inside %d: %.0f with what lies within and %.0f without it, the outline %.0f and %.0f\n", i, in[0], in[1], out[0], out[1]);
        printf("inside %.0f and %.0f\n", in[0], in[1]);
        mem_close(&m);
    }
    gone(top);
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
    static const char *const ASKS[] = {"{" ONE ",\"reference\":\"a.png\",\"camera\":\"new\"}", "{" ONE ",\"reference\":[\"a.png\",{\"path\":\"b.png\",\"camera\":\"side\",\"turn\":-60}]}", "{" ONE ",\"reference\":\"a.png\",\"near\":[1,[20,30]],\"across\":20}",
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
    return !strcmp(argv[1], "gap") ? gap() : !strcmp(argv[1], "inside") ? inside(n) : !strcmp(argv[1], "sides") ? sides(n) : !strcmp(argv[1], "cameras") ? cameras(n) : !strcmp(argv[1], "calls") ? calls(n) : 2;
}
