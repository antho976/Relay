// Views and films by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test shapes <n>   n made-up meshes, some with points that are no numbers and faces of no size, in every view and colouring: with one
//                     thread and with four the same; as a file, read again smaller, and two beside each other
//   test films <n>    n films of a few small frames: one that moves, side by side, on a colour
//   test paths <n>    n paths, straight and crooked: what is written is read again, and nothing outside the folder is reached
// run: shapes 60
// run: films 120
// run: paths 4000
// run: lit 90
// threads: shapes 8
// threads: films 20
// threads: lit 6
#include <dirent.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "view/film.h"
#include "view/folder.h"
#include "file/png.h"
#include "paint/paint.h"
#include "view/lit.h"
#include "view/view.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
/// Three one after the other: the arguments of a call are worked out in an order that each compiler chooses.
static V3 three(uint32_t *s) { V3 v; for (int k = 0; k < 3; k++) v.c[k] = real(s); return v; }
static Rgba dyed(uint32_t *s) { Rgba c = {{0, 0, 0, 255}}; for (int k = 0; k < 3; k++) c.c[k] = (uint8_t)next(s); return c; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

static Mesh shape(Mem *m, uint32_t *s, size_t n) {
    V3s at = {0}, way = {0};
    Tris t = {0};
    Ids mat = {0}, part = {0};
    Rgbas color = {0};
    float size = powf(10.f, real(s) * 6.f - 3.f);
    for (size_t i = 0; i < n + 3; i++) { V3 q = three(s); PUSH(m, at, v3((q.c[0] - .5f) * size, (q.c[1] - .5f) * size, q.c[2] * size)); }
    if (next(s) % 4 == 0) { size_t i = next(s) % at.n, k = next(s) % 3; at.p[i].c[k] = next(s) % 2 ? NAN : INFINITY; }
    for (size_t i = 0; i < n; i++) {
        Tri x;
        for (int k = 0; k < 3; k++) x.v[k] = next(s) % (uint32_t)at.n;
        PUSH(m, t, x);
        PUSH(m, mat, next(s) % 4);
        PUSH(m, part, next(s) % 5);
        for (int k = 0; k < 3; k++) { PUSH(m, way, unit(sub(three(s), v3(.5f, .5f, .5f)))); PUSH(m, color, dyed(s)); }
    }
    Mesh out = mesh_of_tris(m, at, t);
    if (next(s) % 5) mesh_set(m, &out, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    if (next(s) % 2) mesh_set(m, &out, "color", BY_CORNER, &(Data){.kind = OF_RGBA8, .rgba = color});
    if (next(s) % 5) mesh_set(m, &out, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    if (next(s) % 5) mesh_set(m, &out, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = part});
    return out;
}
static int shapes(int n) {
    static const char *const MATS[] = {"Gold", "Oak", "Glass"};
    uint32_t s = 9;
    uint64_t h = 1;
    int none = 0;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Mesh a = shape(&m, &s, i % 9 ? 1 + next(&s) % 200 : 0);
        ViewOverlay o = (ViewOverlay)(next(&s) % VIEW_OVERLAYS);
        ViewOf v = (ViewOf)(next(&s) % VIEW_VIEWS);
        size_t mats = next(&s) % 4;
        float turn = real(&s) * 720.f - 360.f, tilt = real(&s) * 200.f - 100.f;
        ViewSheet x, y, both;
        bool is = view_picture(&m, &a, MATS, mats, o, v, 96, turn, tilt, 1, &x), too = view_picture(&m, &a, MATS, mats, o, v, 96, turn, tilt, 4, &y);
        if (is != too) SAY("drawn on one thread and not on four\n");
        if (!is) { none++; mem_close(&m); continue; }
        if (x.rgba.n != y.rgba.n || memcmp(x.rgba.p, y.rgba.p, x.rgba.n)) SAY("four threads draw another\n");
        h = hashed(h, x.rgba.p, x.rgba.n);
        Bytes png = view_png(&m, &x, 3), small;
        uint32_t size[2];
        if (view_fit(&m, png.p, png.n, 1 + next(&s) % 120, 2, &small, size)) h = hashed(h, small.p, small.n);
        for (uint32_t t = 1 + next(&s) % 3; t; t--) AT(png, next(&s) % png.n) = (uint8_t)next(&s);
        size_t some = next(&s) % 2 ? png.n : next(&s) % png.n;
        view_fit(&m, png.p, some, 40, 2, &small, size);
        Mesh b = shape(&m, &s, 40);
        if (view_picture(&m, &b, MATS, 3, o, v, 64 + next(&s) % 60, turn, tilt, 2, &y)) { float d = view_compare(&m, &x, &y, &both); h = hashed(h, &d, 4); h = hashed(h, both.rgba.p, both.rgba.n); }
        mem_close(&m);
    }
    printf("%d shapes, %d of them nothing to draw, %016llx\n", n, none, (unsigned long long)h);
    return 0;
}
// ---- the lit pictures
/// A picture of blocks of one colour, some of them black, white or at the ends of what a map can say, with some of its pixels anything at all.
static Bytes blocks(Mem *m, uint32_t *s, size_t n, bool holes) {
    const size_t by = holes ? 4 : 3, side = 1 + next(s) % 20;
    Bytes px = {0};
    Rgba c[16];
    for (int i = 0; i < 16; i++) { c[i] = dyed(s); c[i].c[3] = (uint8_t)next(s); if (next(s) % 3 == 0) for (int k = 0; k < 4; k++) c[i].c[k] = next(s) % 2 ? 255 : 0; }
    for (size_t y = 0; y < n; y++) for (size_t x = 0; x < n; x++) for (size_t k = 0; k < by; k++) PUSH(m, px, next(s) % 9 ? SPOT(SPOT(c, (y / side * 5 + x / side) % 16).c, k) : (uint8_t)next(s));
    return paint_png(m, px.p, n, n, holes ? PNG_RGBA : PNG_RGB, false);
}
static Maps set_of(Mem *m, uint32_t *s, const char *name) {
    Maps o = {.size = 1u << (3 + next(s) % 5), .material = name, .green = next(s) % 2};
    const bool holes = next(s) % 3 == 0;
    for (int k = 0; k < PIC_GRAIN; k++) if (next(s) % 6) { Bytes png = blocks(m, s, o.size, k == PIC_COLOR && holes); PUSH(m, o.files, (Pic){(PicIs)k, png}); }
    return o;
}
static bool as_said(const char *a, const char *b) { return a == b || (a && b && !strcmp(a, b)); }
static bool same(const ShotPicture *a, const ShotPicture *b) {
    if (a->wide != b->wide || a->high != b->high || a->rgba.n != b->rgba.n || (a->rgba.n && memcmp(a->rgba.p, b->rgba.p, a->rgba.n)) || a->panes.n != b->panes.n) return false;
    for (size_t i = 0; i < a->panes.n; i++) if (strcmp(AT(a->panes, i).view, AT(b->panes, i).view) || AT(a->panes, i).flat != AT(b->panes, i).flat || memcmp(&AT(a->panes, i).across, &AT(b->panes, i).across, 8) || memcmp(AT(a->panes, i).area, AT(b->panes, i).area, 16)) return false;
    return true;
}
/// What `view_lit` and `view_maps` draw is what the plain ones of paint/shot.c do, to the byte, on one thread and on four.
static int lit(int n) {
    static const char *const NAMES[4] = {"Wood", "Iron", "Glass", "Bare"};
    uint32_t s = 5;
    uint64_t h = 1;
    int none = 0;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Mesh a = shape(&m, &s, i % 30 == 29 ? 0 : 1 + next(&s) % 120);
        const size_t corners = a.corners.n;
        if (next(&s) % 6) {
            const float wide = next(&s) % 2 ? 1.f : 6.f;   // the pictures large in the picture, or far smaller than its pixels
            V2s uv = {0};
            for (size_t k = 0; k < corners; k++) { const float x = real(&s) * wide - 0.3f, y = real(&s) * wide - 0.3f; PUSH(&m, uv, ((V2){{x, y}})); }
            mesh_set(&m, &a, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv});
        }
        if (next(&s) % 4) {
            V3s along = {0};
            Floats side = {0};
            for (size_t k = 0; k < corners; k++) { PUSH(&m, along, unit(sub(three(&s), v3(.5f, .5f, .5f)))); PUSH(&m, side, next(&s) % 2 ? 1.f : -1.f); }
            mesh_set(&m, &a, "tangent", BY_CORNER, &(Data){.kind = OF_V3, .v3 = along});
            if (next(&s) % 4) mesh_set(&m, &a, "tangent_w", BY_CORNER, &(Data){.kind = OF_F32, .f32 = side});
        }
        ShotOf f = {.mesh = &a};
        for (uint32_t k = 0, many = next(&s) % 5; k < many; k++) PUSH(&m, f.mats, SPOT(NAMES, k));
        Maps maps = set_of(&m, &s, "Wood");
        if (next(&s) % 2) { Maps other = set_of(&m, &s, "Iron"); PUSH(&m, maps.others, other); }
        if (next(&s) % 5) f.maps = &maps;
        for (size_t k = 0; next(&s) % 3 && k < f.mats.n; k++) {
            ShotStuff x = {.is = next(&s) % 5 != 0, .rough = next(&s) % 4 ? (double)real(&s) : 1., .metal = next(&s) % 2 ? 1. : (double)real(&s), .power = (double)real(&s) * 3., .cut = 0.5};
            for (int c = 0; c < 3; c++) { x.color.c[c] = (double)real(&s); x.glow.c[c] = next(&s) % 3 ? 0. : (double)real(&s); }
            if (next(&s) % 4 == 0) x.glass = (double)real(&s);
            if (next(&s) % 4 == 0) x.sheer = (double)real(&s);
            PUSH(&m, f.stuffs, x);
        }
        const ShotShow show = (ShotShow)(next(&s) % 2 ? SHOT_TEXTURED : next(&s) % 3);
        const ShotViews views = (ShotViews)(i % 5);
        ShotEye eye = shot_eye();
        eye.turn = real(&s) * 360.f;
        eye.tilt = real(&s) * 180.f - 90.f;
        eye.zoom = next(&s) % 3 ? 1.f : 1.f + real(&s) * 9.f;
        const uint32_t size = 64 + next(&s) % 60;
        ShotPicture x, y;
        const char *why = shot_lit(&m, &f, show, views, size, eye, 4, &x);
        for (unsigned t = 1; t <= 4; t += 3) {
            const char *too = view_lit(&m, &f, show, views, size, eye, t, &y);
            if (!as_said(why, too)) SAY("lit %d: one says %s, the other %s\n", i, why ? why : "nothing", too ? too : "nothing");
            if (!why && !same(&x, &y)) SAY("lit %d on %u threads: another picture\n", i, t);
        }
        if (why) none++; else h = hashed(h, x.rgba.p, x.rgba.n);
        const ShotShow flat = (ShotShow)(SHOT_MAPS + next(&s) % (SHOT_KINDS - SHOT_MAPS));
        const uint32_t wide = 64 + next(&s) % 200;
        why = shot_maps(&m, &maps, flat, wide, 4, &x);
        for (unsigned t = 1; t <= 4; t += 3) {
            const char *too = view_maps(&m, &maps, flat, wide, t, &y);
            if (!as_said(why, too)) SAY("maps %d: one says %s, the other %s\n", i, why ? why : "nothing", too ? too : "nothing");
            if (!why && !same(&x, &y)) SAY("maps %d on %u threads: another picture\n", i, t);
        }
        if (!why) h = hashed(h, x.rgba.p, x.rgba.n);
        mem_close(&m);
    }
    printf("%d lit, %d of them nothing to draw, %016llx\n", n, none, (unsigned long long)h);
    return 0;
}
static int films(int n) {
    uint32_t s = 21;
    uint64_t h = 1;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        size_t many = 1 + next(&s) % 6, w = 1 + next(&s) % 40, t = 1 + next(&s) % 30, size[2];
        LIST(const uint8_t *, Frames);
        Frames f = {0};
        for (size_t k = 0; k < many; k++) {
            Bytes b = {0};
            SIZED(&m, b, w * t * 4);
            for (size_t j = 0; j < b.n; j++) b.p[j] = (uint8_t)(next(&s) % 3 ? j : next(&s));
            PUSH(&m, f, film_flat(&m, b.p, w * t, (uint8_t[3]){9, 99, 200}, 1 + (unsigned)k % 3).p);
        }
        FilmOf of = {f.p, f.n, {w, t}, (float)(1 + next(&s) % 60)};
        Bytes a = film_moving(&m, &of, 1), b = film_moving(&m, &of, 4);
        if (a.n != b.n || memcmp(a.p, b.p, a.n)) SAY("four threads write another film\n");
        FilmMade made = film_encode(&m, &of, next(&s) % 2, NULL, 2);
        size_t across = 1 + next(&s) % 9, wide = 1 + next(&s) % 100;
        Bytes strip = film_strip(&m, &of, across, wide, size);
        Bytes png = film_png(&m, strip.p, size);
        h = hashed(hashed(hashed(h, a.p, a.n), made.bytes.p, made.bytes.n), png.p, png.n);
        mem_close(&m);
    }
    printf("%d films, %016llx\n", n, (unsigned long long)h);
    return 0;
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
/// Two asks that differ in what is drawn go by names of their own, and of those only so many are kept.
static void marks_(void) {
    static const char *const SAID[] = {"{\"op\":\"view\",\"path\":\"a.star\",\"size\":64}", "{\"size\":64,\"fresh\":true,\"root\":\"/\"}", "{\"size\":65}", "{\"fresh\":true}"};
    char top[] = "/tmp/art-view-XXXXXX", at[4][32];
    const char *why;
    Mem m;
    mem_open(&m);
    for (int i = 0; i < 4; i++) {
        Json j;
        JsonWrong w;
        if (!json_read(&m, (const uint8_t *)SAID[i], strlen(SAID[i]), &j, &w)) SAY("no JSON\n");
        snprintf(at[i], sizeof at[i], "%s", folder_mark(&m, &j, NULL));
    }
    if (strcmp(at[0], at[1]) || !strcmp(at[0], at[2]) || strlen(at[0]) != 5 || *at[3]) SAY("marks: '%s' '%s' '%s' '%s'\n", at[0], at[1], at[2], at[3]);
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < 40; i++) {
        char rel[64];
        snprintf(rel, sizeof rel, "v/SM_A.lit-%c%c%c%c.png", 'a' + i / 8, 'a' + i % 8, 'x', 'y');
        if (!folder_write(&m, top, rel, "x", 1, &why)) SAY("not written: %s\n", why);
        if (!i && !folder_write(&m, top, "v/SM_A.lit.png", "x", 1, &why)) SAY("not written: %s\n", why);
        folder_few(&m, top, "v", "SM_A.lit");
        usleep(6000);                       // a file's time goes by steps of a few thousandths
        Bytes b;
        if (!folder_read(&m, top, rel, &b, &why) || !folder_read(&m, top, "v/SM_A.lit.png", &b, &why)) SAY("what was just drawn is gone: %s\n", rel);
    }
    size_t left = 0;
    for (int i = 0; i < 40; i++) { char rel[64]; Bytes b; snprintf(rel, sizeof rel, "v/SM_A.lit-%c%c%c%c.png", 'a' + i / 8, 'a' + i % 8, 'x', 'y'); left += folder_read(&m, top, rel, &b, &why); }
    if (left != 24) SAY("%zu marked pictures are kept, not 24\n", left);
    gone(top);
    mem_close(&m);
}
static int paths(int n) {
    static const char *const BITS[] = {"a", "b.png", "..", ".", "", "c d", "\xc3\xa9", "out", "x.glb", "~", "a.b.c"};
    char top[] = "/tmp/art-view-XXXXXX", root[64], at[64];
    uint32_t s = 33;
    int good = 0, bad = 0;
    uint64_t h = 1;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    snprintf(root, sizeof root, "%s/in", top);
    snprintf(at, sizeof at, "%s/in/out", top);
    // `out` leads out of the folder.
    if (mkdir(root, 0700) || symlink("..", at)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        char rel[128] = "";
        size_t k = next(&s) % 5;
        for (size_t j = 0; j <= k; j++) { strcat(rel, SPOT(BITS, next(&s) % 11)); if (j < k) strcat(rel, "/"); }
        const char *why = NULL, *real_;
        Bytes b;
        bool in = folder_inside(&m, root, rel, &real_, &why);
        if (folder_write(&m, root, rel, rel, strlen(rel), &why)) {
            if (!in) SAY("written outside: %s\n", rel);
            if (!folder_read(&m, root, rel, &b, &why) || b.n != strlen(rel) || memcmp(b.p, rel, b.n)) SAY("not what was written: %s\n", rel);
            good++;
        } else { if (!why || !*why) SAY("refused without a reason\n"); bad++; }
        const char *beside = folder_beside(&m, rel, "x");
        h = hashed(h, beside, strlen(beside));
        h += folder_figure(rel);
        mem_close(&m);
    }
    struct stat st;
    snprintf(at, sizeof at, "%s/a", top);
    if (!stat(at, &st)) SAY("something came out of the folder\n");
    snprintf(at, sizeof at, "%s/in/out", top);
    unlink(at);
    gone(top);
    printf("%d written, %d refused, %016llx\n", good, bad, (unsigned long long)h);
    return 0;
}
typedef struct { const char *root; _Atomic int *in; bool good; } Holder;
static void *holds(void *of) {
    Holder *h = of;
    h->good = true;
    for (int i = 0; i < 40; i++) {
        Mem m;
        mem_open(&m);
        int held;
        const char *why;
        if (!folder_hold(&m, h->root, "kept/one.json", &held, &why)) h->good = false;
        else { h->good &= atomic_fetch_add(h->in, 1) == 0; usleep(200); atomic_fetch_sub(h->in, 1); folder_let(held); }
        mem_close(&m);
    }
    return NULL;
}
/// What is kept for the next call: one that is not there is none, one that cannot be read is told of, and one call at a time is at it.
static void kept(void) {
    char top[] = "/tmp/art-view-XXXXXX";
    Mem m;
    mem_open(&m);
    Json j;
    bool is;
    const char *why = NULL;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    if (!folder_json(&m, top, "k/a.json", true, &j, &is, &why) || is) SAY("a file that is not there is none\n");
    if (!folder_write(&m, top, "k/a.json", "[1]", 3, &why) || !folder_json(&m, top, "k/a.json", true, &j, &is, &why) || !is || j.n != 1) SAY("a list is read\n");
    if (folder_json(&m, top, "k/a.json", false, &j, &is, &why) || !strstr(why, "nothing is written over it")) SAY("a list taken for an object\n");
    if (!folder_write(&m, top, "k/a.json", "[1, ", 4, &why) || folder_json(&m, top, "k/a.json", true, &j, &is, &why)) SAY("half a file is taken for none\n");
    if (folder_json(&m, top, "k", true, &j, &is, &why)) SAY("a folder is taken for no file\n");
    if (!folder_ours(&m, top, "k/b.json", "image", &why)) SAY("what is not there may be written\n");
    if (folder_ours(&m, top, "k/a.json", "image", &why)) SAY("half a file is taken for the tool's own\n");
    if (!folder_write(&m, top, "k/b.json", "{\"level\": 3}", 12, &why) || folder_ours(&m, top, "k/b.json", "image", &why)) SAY("somebody's own file is taken for the tool's\n");
    if (!folder_write(&m, top, "k/b.json", "{\"image\": \"b.png\"}", 18, &why) || !folder_ours(&m, top, "k/b.json", "image", &why)) SAY("the tool's own file is not known again\n");
    _Atomic int in = 0;
    Holder h[4];
    pthread_t t[4];
    for (int i = 0; i < 4; i++) { h[i] = (Holder){top, &in, false}; if (pthread_create(&t[i], NULL, holds, &h[i])) SAY("no thread\n"); }
    for (int i = 0; i < 4; i++) { pthread_join(t[i], NULL); if (!h[i].good) SAY("two held one folder at once\n"); }
    gone(top);
    mem_close(&m);
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    if (!strcmp(argv[1], "paths")) { kept(); marks_(); }
    int n = atoi(argv[2]);
    return !strcmp(argv[1], "shapes") ? shapes(n) : !strcmp(argv[1], "lit") ? lit(n) : !strcmp(argv[1], "films") ? films(n) : !strcmp(argv[1], "paths") ? paths(n) : 2;
}
