// How far a model is from its photograph, by itself with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test right <n>   n pictures of a made-up jug from other sides, its model right: nothing of its form or its colours is told, and its camera is where it was
//   test wrong <n>   the same with one part of the model made another by a known amount: that part, that way and about so much is told, and first
//   test two 1       two photographs of a jug at once
//   test ground <n>  pictures of a thing on a ground that is lit unevenly, with its shadow on it: the shadow is off the cut, the thing is not
//   test odd <n>     models no maker made (flat, of one triangle, thousandfold, of points that are none) before pictures of noise: an answer, whatever it is
// run: right 2
// run: wrong 3
// run: two 1
// run: ground 6
// run: odd 24
// run: cuts 24
// threads: wrong 1
// threads: ground 2
// threads: odd 6
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "beside/beside.h"
#include "file/png.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

/// The jug: a body, a lid on it, a foot under it and a handle to its right, each of its own stuff. `odd`: another model altogether, that many kinds.
typedef struct { float high, wide, lid, handle, thick, foot; int odd; } Jug;
static const Jug RIGHT = {.20f, .07f, .055f, .11f, .010f, .03f, 0};
enum { ROUND = 20, BOWED = 14 };
static void lathed(Mem *m, V3s *at, Tris *t, Ids *mat, uint32_t of, const float (*ring)[2], size_t n) {
    const uint32_t from = (uint32_t)at->n;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < ROUND; k++) { const float a = 6.2831853f * (float)k / (float)ROUND; PUSH(m, *at, v3(ring[i][0] * cosf(a), ring[i][0] * sinf(a), ring[i][1])); }
    for (uint32_t i = 0; i + 1 < n; i++) for (uint32_t k = 0; k < ROUND; k++) {
        const uint32_t a = from + i * ROUND + k, b = from + i * ROUND + (k + 1) % ROUND;
        PUSH(m, *t, ((Tri){{a, b, b + ROUND}}));
        PUSH(m, *t, ((Tri){{a, b + ROUND, a + ROUND}}));
        PUSH(m, *mat, of);
        PUSH(m, *mat, of);
    }
}
static void bowed(Mem *m, V3s *at, Tris *t, Ids *mat, uint32_t of, const Jug *j) {
    const uint32_t from = (uint32_t)at->n;
    for (int i = 0; i <= BOWED; i++) {
        const float a = 3.1415927f * (float)i / (float)BOWED, c = cosf(a), s = sinf(a);
        const V3 mid = v3(.95f * j->wide + .055f * s, 0.f, .11f - .5f * j->handle * c), out = v3(s, 0.f, -c);
        for (int k = 0; k < 8; k++) { const float b = .78539816f * (float)k; PUSH(m, *at, add(mid, add(mul(out, j->thick * cosf(b)), v3(0.f, j->thick * sinf(b), 0.f)))); }
    }
    for (uint32_t i = 0; i < BOWED; i++) for (uint32_t k = 0; k < 8; k++) {
        const uint32_t a = from + i * 8 + k, b = from + i * 8 + (k + 1) % 8;
        PUSH(m, *t, ((Tri){{a, b, b + 8}}));
        PUSH(m, *t, ((Tri){{a, b + 8, a + 8}}));
        PUSH(m, *mat, of);
        PUSH(m, *mat, of);
    }
}
static BodyOf *jug(Mem *m, const char *name, const Jug *j) {
    static const char *const MATS[] = {"Clay", "Lid", "Handle", "Foot"};
    static const float COLOR[4][3] = {{.30f, .12f, .06f}, {.08f, .16f, .30f}, {.35f, .28f, .10f}, {.05f, .05f, .05f}};
    V3s at = {0}, way = {0};
    Tris t = {0};
    Ids mat = {0}, none = {0};
    uint32_t s = (uint32_t)j->odd * 77u + 5u;
    if (j->odd) {
        const int kind = j->odd % 6;
        const size_t n = kind == 1 ? 3 : 24;
        const float side = kind == 2 ? 4000.f : kind == 3 ? 1e-5f : .3f;
        for (size_t i = 0; i < n; i++) {
            const float x = real(&s), y = real(&s), z = real(&s);
            PUSH(m, at, v3(side * x, kind == 4 ? 0.f : side * y, kind == 5 && i % 7 == 3 ? NAN : side * z));
        }
        for (size_t i = 0; i + 3 <= n; i += 3) {
            PUSH(m, t, ((Tri){{(uint32_t)i, (uint32_t)i + 1, (uint32_t)i + 2}}));
            PUSH(m, mat, (uint32_t)(i / 3 % 4));
        }
    } else {
        const float w = j->wide, h = j->high, body[][2] = {{0.f, 0.f}, {.8f * w, 0.f}, {w, .35f * h}, {.92f * w, .7f * h}, {.62f * w, h}, {0.f, h}};
        const float lid[][2] = {{0.f, h}, {j->lid, h}, {j->lid, h + .012f}, {.4f * j->lid, h + .022f}, {.012f, h + .024f}, {.012f, h + .045f}, {0.f, h + .045f}};
        const float foot[][2] = {{0.f, -j->foot}, {1.05f * w, -j->foot}, {.8f * w, 0.f}, {0.f, 0.f}};
        lathed(m, &at, &t, &mat, 0, body, sizeof body / sizeof *body);
        lathed(m, &at, &t, &mat, 1, lid, sizeof lid / sizeof *lid);
        bowed(m, &at, &t, &mat, 2, j);
        lathed(m, &at, &t, &mat, 3, foot, sizeof foot / sizeof *foot);
    }
    for (size_t i = 0; i < t.n; i++) {
        const Tri x = t.p[i];
        const V3 n = cross(sub(at.p[x.v[1]], at.p[x.v[0]]), sub(at.p[x.v[2]], at.p[x.v[0]]));
        for (int k = 0; k < 3; k++) PUSH(m, way, len(n) > 0.f ? unit(n) : v3(0.f, 0.f, 1.f));
        PUSH(m, none, 0u);
    }
    Mesh *a = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *a);
    BodyOf *b = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *b);
    *a = mesh_of_tris(m, at, t);
    mesh_set(m, a, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    mesh_set(m, a, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    mesh_set(m, a, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    *b = review_asset(m, name, a, MATS, 4, NULL, (Text){"", 0});
    for (int i = 0; i < 4; i++) {
        Material x = material_plain();
        x.color = v3(COLOR[i][0], COLOR[i][1], COLOR[i][2]);
        x.rough = .7f;
        material_ready(m, &x, 1);
        PUSH(m, b->looks, x);
    }
    return b;
}
static bool thing(const void *of, Mem *m, const char *rel, const char *name, BriefBody *out, Doc **bad) {
    if (!name || strncmp(name, "SM_", 3)) { *bad = folder_fail(m, rel); return false; }
    *out = (BriefBody){jug(m, name, of), "0123456789abcdef"};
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
static void kept(Mem *m, const char *top, const char *name, const Rgbas *px, const size_t size[2]) {
    Bytes file;
    Wrong bad;
    const char *why;
    if (!png_write(m, &(PngAsk){.wide = (uint32_t)size[0], .high = (uint32_t)size[1], .kind = PNG_RGBA, .bits = 8}, px->p, px->n * 4, &file, &bad)) SAY("%s\n", bad.why);
    if (!folder_write(m, top, name, file.p, file.n, &why)) SAY("%s\n", why);
}
static Eye picture(Mem *m, const char *top, const char *name, float turn, float tilt, float lens, const size_t size[2]) {
    View v = eye_view();
    v.turn = turn; v.tilt = tilt; v.lens = lens; v.fill = .8f;
    const BodyOf *b = jug(m, "SM_J", &RIGHT);
    const SeeCam cam = see_around(m, b->mesh->at.p, b->mesh->at.n, &v, size);
    const SeePhoto p = see_photo(m, b, b->mesh, &cam, size, 2, SEE_LIGHT, 2);
    Rgbas px = {0};
    for (size_t i = 0; i < p.px.n; i++) {
        Rgba c = p.px.p[i];
        for (int k = 0; k < 3; k++) c.c[k] = (uint8_t)((c.c[k] * c.c[3] + 215 * (255 - c.c[3])) / 255);
        c.c[3] = 255;
        PUSH(m, px, c);
    }
    kept(m, top, name, &px, size);
    return cam.eye;
}
static Doc *asked(Mem *m, const char *top, const char *ask, const Jug *j, unsigned threads) {
    Json q;
    JsonWrong w;
    const MatchMaker k = {j, thing};
    if (!json_read(m, ask, strlen(ask), &q, &w)) SAY("%s: %s\n", w.why, ask);
    return photo_call(m, star_open(m, NULL), top, &q, &k, threads);
}
static const char *text(Mem *m, const Doc *d) { JsonOut o = json_out(m, false); stuff_doc_put(&o, d); return ask_say(m, "%.*s", (int)o.to.n, o.to.p); }
static uint64_t said(Mem *m, uint64_t h, const char *top, const Doc *d) { const char *t = text(m, d); return strstr(t, top) ? h : hashed(h, t, strlen(t)); }
/// The first thing it says is wrong with the form, or nothing.
static const char *first(Mem *m, const Doc *d) { const Doc *l = stuff_doc_get(d, "differs"); return l ? text(m, l) : ""; }

static const float FROM[][3] = {{-25.f, 12.f, 70.f}, {30.f, 20.f, 50.f}, {-15.f, 6.f, 90.f}};
static int right(int n) {
    char top[] = "/tmp/art-beside-XXXXXX";
    uint64_t h = 1;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const float *f = SPOT(FROM, (size_t)i % 3);
        const Eye eye = picture(&m, top, "a.png", f[0], f[1], f[2], (size_t[2]){300, 340});
        PhotoKept k;
        const char *why;
        const Doc *d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_J\",\"reference\":\"a.png\",\"camera\":\"new\"}", &RIGHT, 2);
        if (stuff_doc_get(d, "differs") || stuff_doc_get(d, "guess") || stuff_doc_get(d, "outline") || stuff_doc_get(d, "undecided")) SAY("jug %d is right, and yet: %s\n", i, text(&m, d));
        if (!photo_named(&m, top, "a", &k, &why)) SAY("jug %d: %s, %s\n", i, why, text(&m, d));
        const float off = 57.29578f * acosf(withinf(dot(k.eye.back, eye.back), -1.f, 1.f));
        if (off > 3.f) SAY("the camera of jug %d is %.1f degrees off: %s\n", i, (double)off, text(&m, d));
        h = said(&m, h, top, d);
        mem_close(&m);
    }
    gone(top);
    printf("%d right ones, nothing told, %016llx\n", n, (unsigned long long)h);
    return 0;
}
typedef struct { Jug is; const char *part, *word; int by; } Spoilt;
static int spoilt(int n) {
    // The part, the word for the way it is off, and by how much in hundredths (0: it is told otherwise).
    static const Spoilt ALL[] = {
        {{.20f, .07f, .055f, .11f, .014f, .03f, 0}, "Handle", "thick", 40}, {{.20f, .07f, .066f, .11f, .010f, .03f, 0}, "Lid", "wide", 20},
        {{.20f, .07f, .045f, .11f, .010f, .03f, 0}, "Lid", "narrow", 18}, {{.20f, .07f, .055f, .11f, .010f, .05f, 0}, "Foot", "tall", 65},
        {{.20f, .07f, .055f, .126f, .010f, .03f, 0}, "Handle", "", 0}, {{.23f, .07f, .055f, .11f, .010f, .03f, 0}, "", "", 0}};
    char top[] = "/tmp/art-beside-XXXXXX";
    uint64_t h = 1;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const Spoilt *w = &SPOT(ALL, (size_t)i % 6);
        const float *f = SPOT(FROM, (size_t)i % 2);
        picture(&m, top, "a.png", f[0], f[1], f[2], (size_t[2]){300, 340});
        const Doc *d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_J\",\"reference\":\"a.png\",\"camera\":\"new\"}", &w->is, 2);
        const char *t = first(&m, d);
        const char *pct = strchr(t, '%');
        while (pct && pct > t && pct[-1] >= '0' && pct[-1] <= '9') pct--;
        if (!*t || !strstr(t, w->part) || !strstr(t, w->word)) SAY("%d: not told that %s is too %s: %s\n", i, w->part, w->word, text(&m, d));
        if (w->by && (!pct || abs(atoi(pct) - w->by) > 8)) SAY("%d: %s is off by %d%%, told is: %s\n", i, w->part, w->by, t);
        h = said(&m, h, top, d);
        mem_close(&m);
    }
    gone(top);
    printf("%d wrong ones found, %016llx\n", n, (unsigned long long)h);
    return 0;
}
static int two(void) {
    char top[] = "/tmp/art-beside-XXXXXX";
    Mem m;
    mem_open(&m);
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    static const char ASK[] = "{\"path\":\"a.star\",\"asset\":\"SM_J\",\"reference\":[{\"path\":\"a.png\",\"camera\":\"a\"},{\"path\":\"b.png\",\"camera\":\"b\"}]}";
    picture(&m, top, "a.png", FROM[0][0], FROM[0][1], FROM[0][2], (size_t[2]){300, 340});
    picture(&m, top, "b.png", FROM[1][0], FROM[1][1], FROM[1][2], (size_t[2]){320, 300});
    const Doc *d = asked(&m, top, ASK, &RIGHT, 2);
    if (stuff_doc_get(d, "differs") || stuff_doc_get(d, "outline")) SAY("a right jug on two photographs, and yet: %s\n", text(&m, d));
    uint64_t h = said(&m, 1, top, d);
    Jug is = RIGHT;
    is.lid *= 1.2f;
    d = asked(&m, top, ASK, &is, 2);
    if (!strstr(first(&m, d), "Lid") || !strstr(first(&m, d), "wide")) SAY("a lid too wide on two photographs is not told: %s\n", text(&m, d));
    h = said(&m, h, top, d);
    mem_close(&m);
    gone(top);
    printf("by two photographs, %016llx\n", (unsigned long long)h);
    return 0;
}
/// A slab and its shadow on a ground that gets darker to one side: by the plain cut both are the subject.
static int ground(int n) {
    enum { W = 220, H = 180 };
    static const float GROUND[3][3] = {{120.f, 105.f, 90.f}, {90.f, 100.f, 125.f}, {110.f, 112.f, 110.f}}, SKY[3][3] = {{.52f, .56f, .66f}, {.55f, .60f, .68f}, {.50f, .55f, .66f}};
    uint32_t s = 3;
    uint64_t h = 1;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const float *g = SPOT(GROUND, (size_t)i % 3), *sky = SPOT(SKY, (size_t)i % 3), dark = .05f + .15f * real(&s);
        PlateOf p = {.w = W, .h = H, .by = 1.f};
        CutOf c = {.w = W, .h = H, .how = "colour"};
        size_t in = 0, shade = 0, lost = 0, left = 0;
        for (size_t k = 0; k < W * H; k++) {
            const int x = (int)(k % W), y = (int)(k / W);
            const bool on = x > 70 && x < 130 && y > 40 && y < 140, under = !on && x >= 130 && x < 180 && y > 100 + (x - 130) / 3 && y < 138;
            const float lit = (1.f - dark * (float)x / (float)W), turn = 1.f - .3f * (float)(x - 70) / 60.f;
            const float noise = 2.f * real(&s) - 1.f;
            Rgba q = {{0, 0, 0, 255}};
            for (int j = 0; j < 3; j++) q.c[j] = (uint8_t)withinf(on ? (j == 0 ? 190.f : j == 1 ? 60.f : 45.f) * turn + noise : g[j] * lit * (under ? sky[j] : 1.f) + noise, 0.f, 255.f);
            PUSH(&m, p.px, q);
            PUSH(&m, c.mask, on || under);
        }
        const Flags doubt = differ_cut(&m, &p, &c, 1 + (unsigned)i % 3);
        for (size_t k = 0; k < W * H; k++) {
            const int x = (int)(k % W), y = (int)(k / W);
            const bool on = x > 70 && x < 130 && y > 40 && y < 140, under = !on && x >= 130 && x < 180 && y > 100 + (x - 130) / 3 && y < 138;
            in += on; shade += under; lost += on && !c.mask.p[k]; left += under && c.mask.p[k];
        }
        if (lost * 50 > in || left * 8 > shade) SAY("ground %d: of the thing %zu of %zu pixels are gone, of its shadow %zu of %zu are left\n", i, lost, in, left, shade);
        if (doubt.n && doubt.n != c.mask.n) SAY("its doubts are of another size\n");
        h = hashed(h, c.mask.p, c.mask.n * sizeof *c.mask.p);
        mem_close(&m);
    }
    printf("%d shadows taken off, %016llx\n", n, (unsigned long long)h);
    return 0;
}
static int odd(int n) {
    char top[] = "/tmp/art-beside-XXXXXX";
    uint32_t s = 11;
    uint64_t h = 1;
    int good = 0;
    if (!mkdtemp(top)) SAY("no folder to be had\n");
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const size_t w = 41 + next(&s) % 60, high = 41 + next(&s) % 60, x0 = next(&s) % 30, y0 = next(&s) % 30;
        const uint32_t loud = 1 + next(&s) % 60;
        Rgbas px = {0};
        for (size_t k = 0; k < w * high; k++) {
            const bool on = k % w > x0 && k % w < w - x0 && k / w > y0 && k / w < high - y0;
            const uint8_t v = (uint8_t)((on ? 40 : 160) + next(&s) % loud);
            PUSH(&m, px, ((Rgba){{v, (uint8_t)(on ? v / 2 : v), v, 255}}));
        }
        kept(&m, top, "a.png", &px, (size_t[2]){w, high});
        Jug is = RIGHT;
        is.odd = i % 7 ? i + 1 : 0;
        const Doc *d = asked(&m, top, "{\"path\":\"a.star\",\"asset\":\"SM_J\",\"reference\":\"a.png\",\"camera\":\"new\"}", &is, 1 + (unsigned)i % 3);
        good += !stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE);
        h = said(&m, h, top, d);
        mem_close(&m);
    }
    gone(top);
    printf("%d of %d answered, %016llx\n", good, n, (unsigned long long)h);
    return 0;
}
/// Several things in one picture are told apart, and a thing on a ground that half of it looks like is found round a model that stands a little beside it.
static int cuts(int n) {
    uint32_t s = 5;
    float worst = 1.f;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const size_t w = 200 + next(&s) % 80, h = 120 + next(&s) % 60, many = 1 + next(&s) % 4;
        CutOf c = {.w = w, .h = h, .how = "colour", .sure = 0.4f};
        SIZED(&m, c.mask, w * h);
        for (size_t k = 0; k < w * h; k++) {
            const size_t of = k % w * many / w, mid = (2 * of + 1) * w / (2 * many);
            const float x = (float)(k % w) - (float)mid, y = (float)(k / w) - 0.5f * (float)h, r = 0.4f * (float)w / (float)many;
            c.mask.p[k] = x * x / (r * r) + y * y / (0.16f * (float)(h * h)) < 1.f;
        }
        const BesideCuts all = differ_things(&m, &c);
        if (all.n != (many > 1 ? many : 0)) SAY("%zu things told as %zu\n", many, all.n);
        for (size_t k = 0; k < w * h && all.n; k++) { int in = 0; for (size_t q = 0; q < all.n; q++) in += AT(all.p[q].mask, k); if (in != (int)c.mask.p[k]) SAY("a pixel of %d things\n", in); }
        // A ball, its left half as dark as the wall.
        PlateOf p = {.w = w, .h = h, .by = 1.f};
        Flags mine = {0};
        SIZED(&m, p.px, w * h); SIZED(&m, mine, w * h);
        const float r = 0.35f * (float)h, cx = 0.5f * (float)w, cy = 0.5f * (float)h, off = (float)(next(&s) % 5);
        size_t both = 0, either = 0;
        for (size_t k = 0; k < w * h; k++) {
            const float x = (float)(k % w), y = (float)(k / w);
            const bool on = hypotf(x - cx, y - cy) < r;
            const uint8_t v = (uint8_t)(20 + next(&s) % 6);
            p.px.p[k] = on && x > cx ? (Rgba){{(uint8_t)(150 + v), 90, 40, 255}} : (Rgba){{v, v, v, 255}};
            mine.p[k] = hypotf(x - cx - off, y - cy) < r;
        }
        differ_grow(&m, &p, &mine, &c, 1 + (unsigned)i % 3);
        for (size_t k = 0; k < w * h; k++) { const bool on = hypotf((float)(k % w) - cx, (float)(k / w) - cy) < r; both += on && c.mask.p[k]; either += on || c.mask.p[k]; }
        worst = leastf(worst, (float)both / (float)either);
        mem_close(&m);
    }
    if (worst < 0.9f) SAY("a thing found by %.2f only\n", (double)worst);
    printf("%d pictures cut\n", n);
    return 0;
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "right";
    const int n = argc > 2 ? atoi(argv[2]) : 1;
    if (!strcmp(what, "wrong")) return spoilt(n);
    if (!strcmp(what, "two")) return two();
    if (!strcmp(what, "ground")) return ground(n);
    if (!strcmp(what, "cuts")) return cuts(n);
    if (!strcmp(what, "odd")) return odd(n);
    return right(n);
}
