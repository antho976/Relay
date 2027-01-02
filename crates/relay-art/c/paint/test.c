// The machinery of the textures by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test all          models with everything a coat can ask painted whole, again in other colours and heights, from the disk and over spoilt files,
//                     on one thread and on eight: the same to the last bit, and it prints a number of what came out
//   test pieces       how the pieces of a picture are cut and laid, and what is found of shores, edges, lines and what was left over
//   test fuzz <n> [from]  n models, layouts and coats spoilt at random: painted, or refused with a reason
//   test race <n>     n threads that paint with one store of what was found out, and one folder
// run: all
// run: pieces
// run: swapped
// run: corded 0 22
// run: corded 22 35
// run: corded 35 48
// run: corded 48 60
// run: fuzz 200
// run: fuzz 400 200
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include "file/png.h"
#include "paint/again.h"
#include "paint/apply.h"
#include "paint/curve.h"
#include "paint/rim.h"
#include "paint/shore.h"
#include "paint/shot.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
/// Three, one after another: in one call or list each compiler draws them in its own order.
static V3 real3(uint32_t *s) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = real(s); return o; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)

// ---- a model: balls and boxes, each a part of its own
static void quad(Mem *m, Tris *t, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { PUSH(m, *t, (Tri){{a, b, c}}); PUSH(m, *t, (Tri){{a, c, d}}); }
static Mesh model(Mem *m, uint32_t parts, uint32_t round_, float out) {
    V3s at = {0}, normal = {0};
    Tris tris = {0};
    Ids mat = {0}, part = {0}, leaf = {0}, close = {0};
    Floats seen = {0}, mark = {0};
    for (uint32_t p = 0; p < parts; p++) {
        uint32_t from = (uint32_t)at.n, rows = p % 2 ? 1 : round_, had = (uint32_t)tris.n;
        V3 mid = v3((float)p * 0.3f, 0.f, 0.f);
        if (p % 2) {
            for (int k = 0; k < 8; k++) PUSH(m, at, add(mid, v3(k & 1 ? 0.1f + out : -0.1f - out, k & 2 ? 0.08f + out : -0.08f - out, k & 4 ? 0.12f + out : -0.12f - out)));
            static const uint32_t SIDE[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
            for (int k = 0; k < 6; k++) quad(m, &tris, from + SIDE[k][0], from + SIDE[k][1], from + SIDE[k][2], from + SIDE[k][3]);
        } else {
            uint32_t round2 = rows * 2;
            for (uint32_t j = 0; j <= rows; j++) for (uint32_t i = 0; i < round2; i++) {
                float a = (float)i / (float)round2 * 6.2831853f, b = (float)j / (float)rows * 3.1415927f;
                PUSH(m, at, add(mid, mul(v3(sinf(b) * cosf(a), sinf(b) * sinf(a), -cosf(b)), 0.12f + out)));
            }
            for (uint32_t j = 0; j < rows; j++) for (uint32_t i = 0; i < round2; i++) {
                uint32_t a = from + j * round2 + i, b = from + j * round2 + (i + 1) % round2;
                quad(m, &tris, a, b, b + round2, a + round2);
            }
        }
        for (size_t f = had; f < tris.n; f++) { PUSH(m, mat, p % 3); PUSH(m, part, p); PUSH(m, leaf, p % 2); PUSH(m, close, p % 4); PUSH(m, seen, p % 5 == 4 ? 0.5f : 1.f); }
    }
    for (size_t i = 0; i < at.n; i++) PUSH(m, mark, fabsf(sinf(at.p[i].c[0] * 40.f)));
    Mesh mesh = mesh_of_tris(m, at, tris);
    for (size_t c = 0; c < mesh.corners.n; c++) PUSH(m, normal, unit(face_way(&mesh, c / 3)));
    Data d = {.kind = OF_U32, .u32 = mat};
    mesh_set(m, &mesh, "mat", BY_FACE, &d);
    d.u32 = part; mesh_set(m, &mesh, "part", BY_FACE, &d);
    d.u32 = leaf; mesh_set(m, &mesh, "leaf", BY_FACE, &d);
    d.u32 = close; mesh_set(m, &mesh, "close", BY_FACE, &d);
    d = (Data){.kind = OF_F32, .f32 = seen}; mesh_set(m, &mesh, "seen", BY_FACE, &d);
    d.f32 = mark; mesh_set(m, &mesh, "mark:use", BY_POINT, &d);
    d = (Data){.kind = OF_V3, .v3 = normal}; mesh_set(m, &mesh, "normal", BY_CORNER, &d);
    return mesh;
}

// ---- its paint
typedef struct { Mem *m; uint32_t r; bool bad; } Lot;
/// A number that may be none, nothing, or far too large.
static double num(Lot *l, double x) {
    if (!l->bad || next(&l->r) % 12) return x;
    static const double BAD[8] = {0., -1., 1e30, -1e30, NAN, INFINITY, 1e-30, 1e9};
    return BAD[next(&l->r) % 8];
}
static D3 place_(Lot *l) { double x = num(l, (double)real(&l->r) * 0.6 - 0.1), y = num(l, (double)real(&l->r) * 0.3 - 0.15), z = num(l, (double)real(&l->r) * 0.3 - 0.15); return d3(x, y, z); }
static const PaintWay *way(Lot *l) {
    PaintWay *w;
    size_t cap = 0;
    w = mem_grow(l->m, NULL, &cap, 1, sizeof *w);
    for (uint32_t s = 0, n = 1 + next(&l->r) % 2; s < n; s++) {
        Strand run = {0};
        D3 mid = place_(l);
        for (uint32_t i = 0, k = (l->bad ? 0 : 2) + next(&l->r) % 4; i < k; i++) { D3 p = place_(l); PUSH(l->m, run, (On){.out = next(&l->r) % 2, .at = next(&l->r) % 2 ? mid : p, .dir = dsub(p, mid)}); }
        PUSH(l->m, w->of, run);
    }
    return w;
}
/// What is found before the heights knows nothing of them.
static void still(void *of, Field *f) { (void)of; if (f->is == F_RAISED || f->is == F_SUNK) *f = field_num(0.4); }
static Field field(Lot *l, int deep) {
    static const double WIDE[4] = {0.002, 0.004, 0.01, 0.03};
    uint32_t k = next(&l->r);
    double wide = num(l, WIDE[next(&l->r) % 4]);
    if (deep > 0 && k % 3) {
        Field of = field(l, deep - 1);
        switch (next(&l->r) % 5) {
            case 0: { double a = num(l, 0.2), b = num(l, 0.7); return field_step(l->m, of, a, b); }
            case 1: return field_pow(l->m, of, num(l, 1.5));
            case 2: { D2s c = {0}; for (int i = 0; i < 3; i++) { double x = num(l, i * 0.5), y = num(l, (double)real(&l->r)); PUSH(l->m, c, (D2){{x, y}}); } return field_curve(l->m, of, c); }
            default: { How h = next(&l->r) % 5; return field_op(l->m, h, of, field(l, deep - 1)); }
        }
    }
    switch (next(&l->r) % 16) {
        case 0: return rim_field(l->m, wide, false);
        case 1: return rim_field(l->m, wide, true);
        case 2: case 3: return (Field){.is = F_LINE, .k = next(&l->r) % 3, .line = way(l)};
        case 4: { Field f = {.is = F_STITCH, .line = way(l), .stitch = {0.006, 0.003, 0.002, 0.004}}; f.b = num(l, 0.); f.stitch = (Stitch){num(l, 0.006), 0.003, 0.002, 0.004}; return f; }
        case 5: {
            size_t cap = 0;
            Stamp *s = mem_grow(l->m, NULL, &cap, 1, sizeof *s);
            *s = (Stamp){.at = place_(l), .up = d3(0., 0., num(l, 1.)), .dir = d3(0., num(l, -1.), 0.1), .has = next(&l->r) % 2, .size = {{num(l, 0.1), num(l, 0.07)}}, .ring = num(l, 0.), .soft = num(l, 0.001), .deep = num(l, 0.05)};
            return (Field){.is = F_STAMP, .stamp = s};
        }
        case 6: return (Field){.is = F_RAISED, .a = wide, .b = num(l, 0.0005)};
        case 7: return (Field){.is = F_SUNK, .a = wide, .b = num(l, 0.0005)};
        case 8: return (Field){.is = F_EDGE, .a = wide};
        case 9: return (Field){.is = F_THIN, .a = wide};
        case 10: { Field f = {.is = F_BESIDE, .a = wide}; PUSH(l->m, f.mats, next(&l->r) % 4); return f; }
        case 11: return field_mark("use");
        case 12: return field_num(num(l, (double)real(&l->r)));
        case 13: return (Field){.is = F_PROUD, .a = wide};
        case 14: if (deep >= 0) {
            // How far its edge is, and what ran down from it: found once for a picture, one in another too.
            static const char *const HOW[2] = {"margin", "runs"};
            const bool run = next(&l->r) % 2;
            Words said = {0};
            Field in = field(l, deep - 1);
            Bytes word = {0};
            field_each(&in, still, NULL);
            paint_field_words(l->m, &word, &in);
            uint64_t sum = hashed(14695981039346656037u, word.p, word.n);
            const double reach = num(l, 0.02), length = num(l, 0.1), w = num(l, 0.004), share_ = num(l, 0.6);
            paint_say(l->m, &said, "%s %llx %g %g %g %g", HOW[run], (unsigned long long)sum, reach, length, w, share_);
            size_t cap = 0;
            Field f;
            if (run) {
                RunsAsk *a = mem_grow(l->m, NULL, &cap, 1, sizeof *a);
                *a = (RunsAsk){.what = {WHAT_RUNS, said.p[0]}, .length = length, .wide = w, .share = share_, .seed = 3};
                f = paint_above(&a->what, 1);
            } else {
                MarginAsk *a = mem_grow(l->m, NULL, &cap, 1, sizeof *a);
                *a = (MarginAsk){{WHAT_MARGIN, said.p[0]}, reach};
                f = paint_above(&a->what, 1);
            }
            PUSH(l->m, f.of, in);
            return f;
        } else return field_num(0.);
        default: {
            uint32_t kind = next(&l->r) % P_KINDS;
            Pattern p = pattern_new(kind, num(l, 0.02));
            p.seed = next(&l->r) % 9;
            p.laid = next(&l->r) % (pattern_led(kind) ? 6 : 3);
            if (p.laid == LIE_WAY) p.way = d3(num(l, 0.3), num(l, 0.), num(l, 1.));
            p.stretch[0] = num(l, p.stretch[0]);
            return (Field){.is = F_NOISE, .noise = p};
        }
    }
}
static const Field *some(Lot *l, int deep, uint32_t of, uint32_t n) {
    Fields f = {0};
    if (next(&l->r) % of) return NULL;
    for (uint32_t i = 0; i < n; i++) { Field x = field(l, deep); PUSH(l->m, f, x); }
    return f.p;
}
static Paint paint_of(Lot *l) {
    double a = num(l, (double)real(&l->r)), b = num(l, (double)real(&l->r)), c = num(l, (double)real(&l->r));
    if (next(&l->r) % 2) return (Paint){.is = PAINT_ONE, .one = d3(a, b, c)};
    Paint p = {.is = PAINT_RAMP, .field = field(l, 1)};
    PUSH(l->m, p.colours, d3(a, b, c)); PUSH(l->m, p.colours, d3(c, a, b));
    return p;
}
static Coat coat(Lot *l) {
    Coat c = {.color = paint_of(l), .fill = num(l, 0.5)};
    c.rough = some(l, 1, 2, 1); c.metal = some(l, 0, 4, 1); c.mask = some(l, 2, 2, 1); c.alpha = some(l, 1, 6, 1); c.lean = some(l, 0, 6, 3);
    const Field *h = some(l, 1, 2, 1);
    if (h) { Fields f = {0}; PUSH(l->m, f, field_times(l->m, *h, 0.0015)); c.height = f.p; }
    if (next(&l->r) % 6 == 0) c.glow = paint_of(l);
    if (next(&l->r) % 4 == 0) c.level = num(l, 0.01);
    c.multiply = next(&l->r) % 4 == 0;
    if (next(&l->r) % 2) { c.grain = (uint8_t)(next(&l->r) % 30); c.grain_scale = num(l, 1.); }
    return c;
}
static Sheet sheet(Lot *l, uint32_t size) {
    static const char *const NAME[3] = {"Wood", "Iron", "Coat_laced_x"};
    Sheet t = {.size = size, .margin = 2 + next(&l->r) % 5, .grain = num(l, 1.), .out = next(&l->r) % 5, .green = next(&l->r) % 2, .lightmap = next(&l->r) % 4 == 0};
    for (int i = 0; i < 3; i++) { Mat m = {.name = NAME[i]}; for (uint32_t k = 0, n = 1 + next(&l->r) % 3; k < n; k++) { Coat c = coat(l); PUSH(l->m, m.coats, c); } PUSH(l->m, t.mats, m); }
    if (next(&l->r) % 2) { Coat c = coat(l); PUSH(l->m, t.over, c); }
    if (next(&l->r) % 3 == 0) { SheetSet s = {.name = "Head", .size = size / 2 > 0 ? size / 2 : 1, .margin = 2}; PUSH(l->m, s.mats, NAME[1]); PUSH(l->m, t.sets, s); }
    if (next(&l->r) % 4 == 0) PUSH(l->m, t.dense, (Dense){"Wood", num(l, 2.)});
    if (next(&l->r) % 4 == 0) t.cage = num(l, 0.02);
    return t;
}

// ---- what the parts above would answer: no more than that each is called
static FineMark one_of(const FineOf *all, size_t n) { return n ? (FineMark){{all[0].tile, all[n - 1].tile}, (uint8_t)(n * 40)} : (FineMark){{0, 0}, 0}; }
static bool fine_of(void *of, Mem *m, const FineAsk *ask, Bytes *png) { (void)of; size_t n = ask->ask->side / 2; if (n) *png = paint_png(m, (const uint8_t *)ask->marks.p, n * 3, n, PNG_GREY, false); return n > 0; }
static bool grain_of(const void *found, uint32_t face, V3 at, V3 n, Grain *out) { (void)found; (void)at; *out = (Grain){{{{0.f, 0.f, 1.f}}, {{1.f, 0.f, 0.f}}, n}, false}; return face % 2; }
static const Stuffs STUFFS = {.mark = one_of, .fine = fine_of, .grain = grain_of};

static uint64_t hash_maps(uint64_t h, const Maps *p) {
    h = hashed(h, p->material, strlen(p->material));
    for (size_t i = 0; i < p->files.n; i++) h = hashed(h + p->files.p[i].is, p->files.p[i].png.p, p->files.p[i].png.n);
    const Said *s = &p->said;
    float f[8] = {s->coverage, s->stretch, s->worst_stretch, s->px_per_m, s->mean, s->dark, s->light, s->memory_mb};
    size_t n[4] = {s->pieces, s->overlaps, s->outside, s->notes.n};
    h = hashed(hashed(h, f, sizeof f), n, sizeof n);
    for (size_t i = 0; i < s->notes.n; i++) h = hashed(h, s->notes.p[i], strlen(s->notes.p[i]));
    for (size_t i = 0; i < p->others.n; i++) h = hash_maps(h, &p->others.p[i]);
    return h;
}
static uint64_t hash_shot(uint64_t h, const char *why, const ShotPicture *p) {
    if (why) return hashed(h, why, strlen(why));
    for (size_t i = 0; i < p->panes.n; i++) h = hashed(hashed(h, p->panes.p[i].view, strlen(p->panes.p[i].view)), p->panes.p[i].area, 16);
    return hashed(h, p->rgba.p, p->rgba.n);
}
/// Pictures of it, seen and laid out; one of its materials is clear.
static uint64_t shown(Mem *m, const Mesh *mesh, Words mats, const Maps *maps, unsigned threads, uint32_t which) {
    ShotOf f = {.mesh = mesh, .mats = mats, .maps = maps};
    for (size_t i = 0; i < mats.n; i++) PUSH(m, f.stuffs, (ShotStuff){.is = i != 1, .color = {{0.5, 0.2, 0.1}}, .rough = 0.3, .glow = {{0., i ? 2. : 0., 0.}}, .power = 1., .glass = i ? 0. : 0.7, .sheer = i ? 0.4 : 0., .cut = 0.5});
    ShotPicture p;
    ShotEye eye = shot_eye();
    eye.zoom = (float)(which % 5);
    uint64_t h = 7;
    h = hash_shot(h, shot_lit(m, &f, which % 3 ? SHOT_TEXTURED : which / 3 % 3, which % 5, 64, eye, threads, &p), &p);
    h = hash_shot(h, shot_layout(m, &f, 60 + which % 90, threads, &p), &p);
    if (maps) for (uint32_t k = 0; k < 2; k++) h = hash_shot(h, shot_maps(m, maps, SHOT_MAPS + (which + k * 4) % (SHOT_KINDS - SHOT_MAPS), 70 + which % 90, threads, &p), &p);
    return h;
}
static uint64_t painted(const Mesh *low, const Mesh *high, uint32_t own, const Sheet *t, SheetKept *kept, unsigned threads, const char **why) {
    Mem m;
    mem_open(&m);
    Mesh mesh = mesh_copy(&m, low);
    Words mats = {0};
    PUSH(&m, mats, "Wood"); PUSH(&m, mats, "Iron"); PUSH(&m, mats, "Coat_laced_x");
    SheetHigh h = {.mesh = high, .names = mats, .own = own};
    SheetWith with = {&STUFFS, kept, NULL, threads, NULL};
    Maps out = {0};
    const char *no = sheet_apply(&m, "SM_Thing", &mesh, &mats, high ? &h : NULL, (SheetPaint){.t = t}, 0.05, &with, &out);
    uint64_t n = 14695981039346656037u;
    if (no) { if (why) *why = "refused"; n = hashed(n, no, strlen(no)); if (!why) SAY("refused: %s\n", no); }
    else {
        n = hash_maps(n, &out);
        for (size_t i = 0; i < mesh.layers.n; i++) { const Data *d = &mesh.layers.p[i].data; n = hashed(n, d->u32.p, data_len(d) * (d->kind == OF_V3 ? 12 : d->kind == OF_V2 ? 8 : 4)); }
        SheetFiles f = sheet_beside(&m, &out, false, NULL, threads);
        for (size_t i = 0; i < f.n; i++) n = hashed(n, f.p[i].b.p, f.p[i].b.n);
        uint64_t seen = shown(&m, &mesh, mats, &out, threads, (uint32_t)(n % 1000));
        n = hashed(n, &seen, 8);
    }
    mem_close(&m);
    return n;
}

// ---- the folder
static void each_file(const char *dir, void (*see)(const char *path, uint32_t *r), uint32_t *r) {
    DIR *d = opendir(dir);
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        char path[4096];
        struct stat s;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || snprintf(path, sizeof path, "%s/%s", dir, e->d_name) >= (int)sizeof path) continue;
        if (!lstat(path, &s) && S_ISDIR(s.st_mode)) each_file(path, see, r); else see(path, r);
    }
    closedir(d);
}
static void spoil(const char *path, uint32_t *r) {
    struct stat s;
    if (stat(path, &s)) return;
    if (next(r) % 2) { if (truncate(path, next(r) % (s.st_size + 1))) SAY("no cut\n"); return; }
    FILE *f = fopen(path, "r+b");
    if (!f) SAY("no file\n");
    fseek(f, (long)(next(r) % (s.st_size ? s.st_size : 1)), SEEK_SET);    // a round before may have cut it to nothing
    fputc((int)next(r) & 255, f);
    fclose(f);
}
static void gone(const char *path, uint32_t *r) { (void)r; if (unlink(path)) SAY("not gone\n"); }
static const char *folder(char to[64]) { strcpy(to, "/tmp/relay-art-paint-XXXXXX"); if (!mkdtemp(to)) SAY("no folder\n"); return to; }
static void folder_gone(const char *dir) {
    static const char *const KIND[7] = {"baked", "probes", "painted", "maps", "own", "size", "asset"};
    char path[128];
    each_file(dir, gone, NULL);
    for (int i = 0; i < 7; i++) { snprintf(path, sizeof path, "%s/%s", dir, KIND[i]); (void)!rmdir(path); }
    if (rmdir(dir)) SAY("the folder is not empty\n");
}

/// A line put on a thing hundreds of metres large: so far out a hair more is no more, and a ray met the same face for ever.
static void far_out(void) {
    static const uint8_t SIDE[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    Mem m;
    mem_open(&m);
    Tri3s tris = {0};
    for (int i = 0; i < 12; i++) { Tri3 t; for (int k = 0; k < 3; k++) { int c = SIDE[i][k]; t.p[k] = v3(c & 1 ? .3f : -1000.7f, c & 2 ? .7f : -1000.9f, c & 4 ? .1f : -1000.3f); } PUSH(&m, tris, t); }
    Bvh b = bvh_new(&m, tris, 1);
    uint32_t r = 3;
    alarm(60);
    for (int i = 0; i < 40; i++) {
        Strand of = {0};
        for (int k = 0; k < 2; k++) { On o = {.out = true}; for (int c = 0; c < 3; c++) { o.at.c[c] = (double)(next(&r) % 100) * 0.1 - 1000.; o.dir.c[c] = (double)(next(&r) % 100 + 50) * 0.01; } PUSH(&m, of, o); }
        PaintWay way = {0};
        PUSH(&m, way.of, of);
        if (!way_laid(&m, &way, &b, NULL).segs.n) SAY("no line on what is large\n");
    }
    alarm(0);
    mem_close(&m);
}

/// The edge a place is told of is the one that looking at every edge finds, and what finds it holds little more than the edges.
static void edges(void) {
    for (uint32_t i = 0; i < 12; i++) {
        Mem m, own;
        mem_open(&m); mem_open(&own);
        const Mesh of = model(&m, 1 + i % 6, 4 + 3 * i, 0.f);
        const double reach = 0.004 * (double)(1u << i % 4);
        const Rims *r = rim_new(&own, &of, reach, 1 + i % 3);
        const size_t many = r ? rim_count(r, false) + rim_count(r, true) : 0;
        if (mem_held(&own) > 65536 + many * 512) SAY("%u: %zu bytes for %zu edges\n", i, mem_held(&own), many);
        uint32_t s = i;
        for (int k = 0; r && k < 20000; k++) {
            const Tri3 t = {{AT(of.at, AT(of.corners, k * 3u % of.corners.n)), AT(of.at, AT(of.corners, (k * 3u + 1) % of.corners.n)), AT(of.at, AT(of.corners, (k * 3u + 2) % of.corners.n))}};
            const float a = real(&s), b = real(&s) * (1.f - a), far = (real(&s) - 0.5f) * (float)reach * 3.f;
            const V3 p = add(add(t.p[0], add(mul(sub(t.p[1], t.p[0]), a), mul(sub(t.p[2], t.p[0]), b))), mul(v3(real(&s) - 0.5f, real(&s) - 0.5f, real(&s) - 0.5f), far)), n = unit(v3(real(&s) - 0.5f, real(&s) - 0.5f, real(&s) - 0.5f));
            const RimNear found = rim_near(r, p, n), is = rim_near_plain(r, p, n);
            if (memcmp(&found, &is, sizeof is)) SAY("%u: another edge at %g %g %g than the nearest there is\n", i, (double)p.c[0], (double)p.c[1], (double)p.c[2]);
        }
        mem_close(&own); mem_close(&m);
    }
}
/// A long trough that bends by a quarter round of `r`, in strips of `turn` each, every other one `odd` times as wide.
static Mesh trough(Mem *m, float r, float turn, float odd) {
    V3s at = {0};
    Tris tris = {0};
    const float all = 1.5707963f;
    V3 p = {{-.2f, 0.f, 0.f}};
    float a = 0.f;
    PUSH(m, at, p); PUSH(m, at, add(p, v3(0.f, .5f, 0.f)));
    p.c[0] = 0.f;
    PUSH(m, at, p); PUSH(m, at, add(p, v3(0.f, .5f, 0.f)));
    for (int k = 0; a < all - turn * .5f; k++) {
        const float t = leastf(turn * (k % 2 ? 2.f * odd / (1.f + odd) : 2.f / (1.f + odd)), all - a);
        a += t;
        p = v3(r * sinf(a), 0.f, r * (1.f - cosf(a)));
        PUSH(m, at, p); PUSH(m, at, add(p, v3(0.f, .5f, 0.f)));
    }
    p.c[2] += .2f;
    PUSH(m, at, p); PUSH(m, at, add(p, v3(0.f, .5f, 0.f)));
    for (uint32_t i = 0; i + 3 < at.n; i += 2) quad(m, &tris, i, i + 2, i + 3, i + 1);
    return mesh_of_tris(m, at, tris);
}
/// A round counts by how round it is, whatever steps it is made of: none of them is left out for turning by a little less than another, nor one
/// drawn black for being narrow.
static void steps_alike(void) {
    static const float TURN[5] = {.09f, .118f, .124f, .2f, .3f}, ODD[3] = {1.f, 2.f, 3.f};
    const float reach = .02f;
    for (int wide = 0; wide < 2; wide++) for (int i = 0; i < 15; i++) {
        Mem m;
        mem_open(&m);
        const float r = wide ? .08f : .012f;
        const Mesh of = trough(&m, r, TURN[i % 5], ODD[i / 5]);
        const Rims *rims = rim_new(&m, &of, (double)reach, 2);
        for (int k = 2; k <= 8; k++) {
            const float a = (float)k * .157f;
            const V3 n = v3(-sinf(a), 0.f, cosf(a));
            const RimNear near = rim_near(rims, v3(r * sinf(a), .25f, r * (1.f - cosf(a))), n);
            const float much = rim_much((double)reach, true, &near);
            if (wide ? much > .35f : much < .6f) SAY("a round of %g in steps of %g, %g: %g at %d\n", (double)r, (double)TURN[i % 5], (double)ODD[i / 5], (double)much, k);
        }
        mem_close(&m);
    }
}
/// The smooth form of a ball of a few faces is nearer the ball than they are, and closed: two faces find the same place on the edge they share.
static void balls_round(void) {
    Mem m;
    mem_open(&m);
    Mesh of = model(&m, 1, 7, 0.f);
    V3s n = {0};
    for (size_t c = 0; c < of.corners.n; c++) PUSH(&m, n, unit(AT(of.at, AT(of.corners, c))));
    const Model it = {.mesh = &of, .normal = n.p};
    const Curved all = smoothed_new(&m, &it, .1f, 2);
    const Ids mate = rim_mates(&m, &of, 1);
    size_t looked = 0;
    for (uint32_t f = 0; f < faces_of(&of); f++) {
        const uint32_t patch = AT(all.of, f);
        if (patch == NONE) continue;
        V3 p[3];
        for (uint32_t k = 0; k < 3; k++) p[k] = AT(of.at, AT(of.corners, f * 3 + k));
        // At its poles there are faces of no width.
        if (len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) < 1e-6f) continue;
        V3 way = unit(add(add(p[0], p[1]), p[2]));
        const V3 mid = mul(add(add(p[0], p[1]), p[2]), 1.f / 3.f), on = smoothed_at(&AT(all.patches, patch), p, mid, &way);
        if (fabsf(len(on) - .12f) > .25f * (.12f - len(mid)) + 1e-4f) SAY("a ball of .12 is %g wide where its face is %g\n", (double)len(on), (double)len(mid));
        if (dot(way, unit(mid)) < .97f) SAY("the ball faces another way\n");
        for (uint32_t k = 0; k < 3; k++) {
            const uint32_t d = AT(mate, f * 3 + k), other = d == NONE ? NONE : AT(all.of, d / 3);
            if (other == NONE) continue;
            V3 q[3], w = way;
            for (uint32_t j = 0; j < 3; j++) q[j] = AT(of.at, AT(of.corners, d / 3 * 3 + j));
            const V3 e = mul(add(p[k], p[(k + 1) % 3]), .5f), a = smoothed_at(&AT(all.patches, patch), p, e, &w), b = smoothed_at(&AT(all.patches, other), q, e, &w);
            if (len(sub(a, b)) > 1.5e-3f) SAY("two faces are %g apart on their edge\n", (double)len(sub(a, b)));
            looked++;
        }
    }
    if (looked < 50) SAY("the ball has %zu bent edges\n", looked);
    mem_close(&m);
}
/// Many lines over a model, asked for lots of places near them and far off: eight lengths at a time say what each by itself says, and so does an
/// edge asked for a place with its neighbours.
static void lines(void) {
    for (uint32_t i = 0; i < 16; i++) {
        Mem m;
        mem_open(&m);
        const Mesh of = model(&m, 1 + i % 4, 5 + 2 * i, 0.f);
        const Bvh b = bvh_new(&m, mesh_tri3s(&m, of.at, of.corners), 1);
        const double reach = 0.004 * (double)(1u << i % 4);
        const Rims *rims = rim_new(&m, &of, reach, 1);
        uint32_t s = 100 + i;
        PaintWay way = {0};
        for (uint32_t k = 0; k < 1 + i % 5; k++) {
            Strand one = {0};
            for (uint32_t j = 0; j < 1 + i * 3 + k; j++) { const V3 r = real3(&s); On o = {.at = {{(double)(r.c[0] * 0.9f), (double)(r.c[1] * 0.3f), (double)(r.c[2] * 0.3f)}}}; PUSH(&m, one, o); }
            PUSH(&m, way.of, one);
        }
        const Laid l = way_laid(&m, &way, &b, NULL);
        for (int k = 0; k < 24; k++) {
            Batch lot;
            batch_open(&lot);
            const size_t n = 1 + next(&s) % 700;
            const float wide = k % 3 ? 0.02f : 1.f;
            const V3 mid = AT(of.at, next(&s) % of.at.n);
            for (size_t j = 0; j < n; j++) {
                PUSH(&lot.mem, lot.p, k % 7 && j % 5 ? add(mid, mul(sub(real3(&s), v3(.5f, .5f, .5f)), wide)) : AT(of.at, next(&s) % of.at.n));
                PUSH(&lot.mem, lot.n, unit(sub(real3(&s), v3(.5f, .5f, .5f))));
            }
            Offs found = {0}, is = {0};
            SIZED(&lot.mem, found, n); SIZED(&lot.mem, is, n);
            way_at(&l, &lot, found);
            way_at_plain(&l, &lot, is);
            for (size_t j = 0; j < n; j++) if (memcmp(&found.p[j], &is.p[j], sizeof *is.p)) SAY("%u: a line %g off at a place, %g by itself\n", i, (double)found.p[j].off, (double)is.p[j].off);
            LIST(RimNear, RimNears);
            RimNears near = {0};
            SIZED(&lot.mem, near, n);
            if (rims) rim_nears(rims, lot.p.p, lot.n.p, n, near.p);
            for (size_t j = k % 8; rims && j < n; j += 1 + j) { const RimNear one = rim_near_plain(rims, lot.p.p[j], lot.n.p[j]); if (memcmp(&near.p[j], &one, sizeof one)) SAY("%u: another edge among others than by itself\n", i); }
            batch_close(&lot);
        }
        mem_close(&m);
    }
}
/// What is left of a painting is the painting: its files and what is said of it, not what it was worked out with.
static void left_over(void) {
    Mem m, own;
    mem_open(&m); mem_open(&own);
    Lot l = {&m, 78, false};
    const Mesh low = model(&m, 3, 12, 0.f);
    Mesh mesh = mesh_copy(&own, &low);
    const Sheet t = sheet(&l, 1024);
    Words mats = {0};
    PUSH(&m, mats, "Wood"); PUSH(&m, mats, "Iron"); PUSH(&m, mats, "Coat_laced_x");
    Maps out = {0};
    const size_t had = mem_held(&own);
    if (sheet_apply(&own, "SM_Thing", &mesh, &mats, NULL, (SheetPaint){.t = &t}, 0.05, &(SheetWith){.stuffs = &STUFFS, .threads = 2}, &out)) SAY("refused\n");
    const size_t is = sheet_bytes(&out), held = mem_held(&own) - had;
    if (held > is + is / 4 + mesh_bytes(&mesh) + 65536) SAY("%zu bytes of pictures, and %zu are held\n", is, held);
    mem_close(&own); mem_close(&m);
}
/// A detailed model's trees go when they are told to and are the same when they are asked for again; what it lies in never holds them.
static void detailed(void) {
    enum { SIDE = 128, ASKS = 3 };
    Mem own, m;
    mem_open(&own); mem_open(&m);
    const Mesh low = model(&own, 4, 8, 0.f), fine = model(&own, 6, 40, 0.002f);
    Flags on = {0}; Floats dense = {0};
    for (size_t f = 0; f < faces_of(&low); f++) { PUSH(&own, on, 1); PUSH(&own, dense, 1.f); }
    const Layout l = uv_unwrap(&own, &low, on, (UvAsk){.size = SIDE, .margin = 2}, dense, 2);
    const Model of = bake_model(&own, &low, &l, bake_tangents(&own, &low, l.uv));
    size_t twice; float missed[2];
    const Ids faces = bake_raster(&own, &l, SIDE, 2, 2, &twice);
    Fields asks = {0};
    PUSH(&own, asks, ((Field){.is = F_AO, .a = 0.1})); PUSH(&own, asks, ((Field){.is = F_EDGE, .a = 0.02})); PUSH(&own, asks, ((Field){.is = F_THIN, .a = 0.02}));
    High *h = bake_high(&m, &fine, 4, &low, 0.f, 2);
    const Unders one = bake_under(&own, &of, h, faces, SIDE, true, 2, &missed[0]);
    const Probes a = bake_probes(&own, &of, h, asks, SIDE, 2);
    // Of the trees nothing; what stays is how far out its detail lies, by place.
    if (mem_held(&m) > 262144) SAY("a detailed model of %zu bytes holds %zu more\n", mesh_bytes(&fine), mem_held(&m));
    bake_high_bare(h);
    const Probes b = bake_probes(&own, &of, h, asks, SIDE, 1);
    bake_high_bare(h);
    const Unders two = bake_under(&own, &of, h, faces, SIDE, true, 1, &missed[1]);
    bake_high_bare(h); bake_high_bare(h);
    size_t hits = 0;
    for (size_t i = 0; i < one.n; i++) hits += one.p[i].face != UINT32_MAX;
    if (!hits || one.n != two.n || memcmp(one.p, two.p, one.n * sizeof *one.p) || memcmp(&missed[0], &missed[1], 4)) SAY("other rays meet it the second time\n");
    for (size_t k = 0; k < ASKS; k++) if (memcmp(AT(a, k).small.v.p, AT(b, k).small.v.p, a.p[k].small.v.n * 4)) SAY("the shape is felt otherwise the second time\n");
    // Who asks last has its trees go between the rays in and those out, and is told the same.
    const Probes last = bake_probes_last(&own, &of, h, asks, SIDE, 3);
    for (size_t k = 0; k < ASKS; k++) if (memcmp(AT(a, k).small.v.p, AT(last, k).small.v.p, a.p[k].small.v.n * 4)) SAY("who asks last feels it otherwise\n");
    if (mem_held(&m) > 262144) SAY("%zu bytes are held after the last\n", mem_held(&m));
    // The ways of its corners told beside it, a corner's own for some and a point's for others, are as good as a layer of them.
    Mesh whole_ = {0}, bare = {0}, sculpted = model(&own, 2, 30, 0.004f);
    HighWays ways = {0};
    Data turned = {.kind = OF_V3, .v3 = {0}};
    for (size_t v = 0; v < sculpted.at.n; v++) PUSH(&own, ways.point, unit(add(AT(sculpted.at, v), v3(.1f, .2f, .3f))));
    for (size_t c = 0; c < sculpted.corners.n; c++) PUSH(&own, turned.v3, AT(ways.point, AT(sculpted.corners, c)));
    if (!mesh_set(&own, &sculpted, "normal", BY_CORNER, &turned)) SAY("no ways\n");
    mesh_add(&own, &whole_, &fine);
    const Layer *n_ = mesh_layer(&fine, "normal");
    if (!n_) SAY("a model without ways\n");
    ways.corner = n_->data.v3;
    mesh_add(&own, &whole_, &sculpted);
    bare = mesh_copy(&own, &whole_);
    for (size_t i = 0; i < bare.layers.n; i++) if (!strcmp(bare.layers.p[i].name, "normal")) bare.layers.p[i].name = "none";
    High *with = bake_high(&m, &whole_, 4, &low, 0.f, 2), *told = bake_high(&m, &bare, 4, &low, 0.f, 2);
    bake_high_ways(told, ways);
    const Unders x = bake_under(&own, &of, with, faces, SIDE, true, 2, &missed[0]), y = bake_under(&own, &of, told, faces, SIDE, true, 2, &missed[1]);
    size_t both[2] = {0};
    for (size_t i = 0; i < x.n; i++) if (x.p[i].face != UINT32_MAX) both[x.p[i].face >= faces_of(&fine)]++;
    if (!both[0] || !both[1] || x.n != y.n || memcmp(x.p, y.p, x.n * sizeof *x.p)) SAY("ways told beside a model are others than its own: %zu, %zu\n", both[0], both[1]);
    bake_high_bare(with);
    bake_high_bare(told);
    mem_close(&m); mem_close(&own);
}
// ---- a light plate and the heavy one laid over it, as a maker's two files are (proof.c, and what bake.c does with those)
/// Boxes with a top of n by n, `rise` of which is how much higher it is somewhere; each way by itself, or (`soft`) as if it had no edges.
typedef struct { Mem *m; V3s at, way; V2s uv; Tris tris; Ids part, mat; } Slabs;
static void slab(Slabs *s, V3 lo, V3 hi, size_t n, float (*rise)(float, float), bool soft, uint32_t part, float gap) {
    static const int ACROSS[6][3] = {{0, 1, 1}, {1, 0, 0}, {1, 2, 1}, {2, 1, 0}, {2, 0, 1}, {0, 2, 0}};      // u, v, whether it is on the far side: top, bottom, +x -x +y -y
    for (int side = 0; side < 6; side++) {
        const int u = ACROSS[side][0], v = ACROSS[side][1], w = 3 - u - v;
        const size_t many = side ? 1 : n;
        const uint32_t from = (uint32_t)s->at.n;
        for (size_t j = 0; j <= many; j++) for (size_t i = 0; i <= many; i++) {
            const float a = (float)i / (float)many, b = (float)j / (float)many;
            V3 p;
            p.c[u] = (lo.c[u] + (hi.c[u] - lo.c[u]) * a); p.c[v] = (lo.c[v] + (hi.c[v] - lo.c[v]) * b); p.c[w] = ACROSS[side][2] ? hi.c[w] : lo.c[w];
            if (!side && rise) p.c[2] += rise(p.c[0], p.c[1]);
            PUSH(s->m, s->at, p);
        }
        for (size_t j = 0; j < many; j++) for (size_t i = 0; i < many; i++) {
            const uint32_t a = from + (uint32_t)(j * (many + 1) + i), c[4] = {a, a + 1, a + (uint32_t)many + 2, a + (uint32_t)many + 1};
            static const int CUT[6] = {0, 1, 2, 0, 2, 3};
            for (int t = 0; t < 2; t++) {
                Tri x;
                for (int k = 0; k < 3; k++) x.v[k] = c[CUT[t * 3 + k]];
                const V3 flat = unit(cross(sub(s->at.p[x.v[1]], s->at.p[x.v[0]]), sub(s->at.p[x.v[2]], s->at.p[x.v[0]])));
                for (int k = 0; k < 3; k++) {
                    const uint32_t q = x.v[k] - from;
                    const float fu = (float)(q % (many + 1)) / (float)many, fv = (float)(q / (many + 1)) / (float)many;
                    // The top has most of the picture, the others a strip each beside it, `gap` apart.
                    const V2 at = side ? (V2){{.66f + gap + fu * .3f, .02f + (float)(side - 1) * (.15f + gap) + fv * .15f}} : (V2){{.02f + fu * .64f, .02f + fv * .64f}};
                    const V3 mid = mul(add(lo, hi), .5f), off = sub(s->at.p[x.v[k]], mid);
                    PUSH(s->m, s->uv, at);
                    PUSH(s->m, s->way, soft ? unit(v3(off.c[0] / (hi.c[0] - lo.c[0]), off.c[1] / (hi.c[1] - lo.c[1]), off.c[2] / (hi.c[2] - lo.c[2]))) : flat);
                }
                PUSH(s->m, s->tris, x); PUSH(s->m, s->part, part); PUSH(s->m, s->mat, 0);
            }
        }
    }
}
static Mesh slabs(Slabs *s, bool places) {
    Mesh o = mesh_of_tris(s->m, s->at, s->tris);
    const Data way = {.kind = OF_V3, .v3 = s->way}, uv = {.kind = OF_V2, .v2 = s->uv}, part = {.kind = OF_U32, .u32 = s->part}, mat = {.kind = OF_U32, .u32 = s->mat};
    if (!mesh_set(s->m, &o, "normal", BY_CORNER, &way) || !mesh_set(s->m, &o, "part", BY_FACE, &part) || !mesh_set(s->m, &o, "mat", BY_FACE, &mat)) SAY("a slab without its layers\n");
    if (places && !mesh_set(s->m, &o, "uv", BY_CORNER, &uv)) SAY("a slab without its places\n");
    return places ? mesh_weld(s->m, &o, 1e-6f, 1) : o;
}
static float sunk(float x, float y) { return x * x + y * y < .0036f ? -.002f : 0.f; }                          // a round hollow, 2 mm deep: below the light plate all of it
static float deep_(float x, float y) { return .004f * sinf(x * 160.f) * sinf(y * 160.f) - .008f; }
static float waved(float x, float y) { return .001f * sinf(x * 160.f) * sinf(y * 160.f); }
static float raised(float x, float y) { return .004f + waved(x, y); }                                       // farther off than its cage= looks
static float bare_(float x, float y) { return waved(x, y); }                                                // the same without its underside
static float threads_(float x, float y) { (void)y; return .0002f * sinf(x * 6.2831853f / .002f); }              // 2 mm from one to the next
static size_t told_as(const BakeFlaws *l, const char *check) { size_t n = 0; for (size_t i = 0; i < l->n; i++) n += !strcmp(l->p[i].check, check); return n; }
static void laid_over(void) {
    enum { SIDE = 256 };
    static const struct { const char *what, *tells; float (*rise)(float, float); float ends, gap; bool soft; } TRY[] = {
        {"a hollow", NULL, sunk, .1f, .04f, false}, {"waves", NULL, waved, .1f, .04f, false}, {"a heavy one that ends too soon", "bake_miss", waved, .085f, .04f, false}, {"half a heavy one", "bake_miss", waved, .02f, .04f, false},
        {"threads finer than the pixels", "bake_fine", threads_, .1f, .04f, false}, {"a plate shaded round its edges", "bake_s", deep_, .1f, .04f, true}, {"the same with detail that lies on it", NULL, waved, .1f, .04f, true},
        {"pieces that touch", "bake_room", deep_, .1f, .005f, false}, {"pieces that touch and look alike there", NULL, sunk, .1f, .005f, false}, {"one that stands on what the heavy one lacks", NULL, bare_, .1f, .04f, false},
        {"a heavy one farther off than cage=", "bake_miss", raised, .1f, .04f, false}, {"the same with no cage=", NULL, raised, .1f, .04f, false}};
    for (size_t i = 0; i < sizeof TRY / sizeof *TRY; i++) {
        Mem m;
        mem_open(&m);
        Slabs a = {.m = &m}, b = {.m = &m};
        slab(&a, v3(-.1f, -.1f, 0.f), v3(.1f, .1f, .03f), 1, NULL, TRY[i].soft, 0, TRY[i].gap);
        const Mesh low = slabs(&a, true);
        for (size_t f = 0; f < a.tris.n; f++) { PUSH(&m, b.tris, a.tris.p[f]); PUSH(&m, b.part, 0); PUSH(&m, b.mat, 0); }
        for (size_t k = 0; k < a.at.n; k++) PUSH(&m, b.at, a.at.p[k]);
        for (size_t k = 0; k < a.way.n; k++) { PUSH(&m, b.way, a.way.p[k]); PUSH(&m, b.uv, a.uv.p[k]); }
        slab(&b, v3(-.1f, -.1f, 0.f), v3(TRY[i].ends, .1f, .03f), TRY[i].rise == threads_ ? 500 : 160, TRY[i].rise, false, 1, .04f);
        if (TRY[i].rise == bare_) {
            size_t kept = 0;
            for (size_t f = 0; f < b.tris.n; f++) {
                const Tri t = AT(b.tris, f);
                if (AT(b.part, f) == 1 && AT(b.at, t.v[0]).c[2] == 0.f && AT(b.at, t.v[1]).c[2] == 0.f && AT(b.at, t.v[2]).c[2] == 0.f) continue;
                AT(b.tris, kept) = t; AT(b.part, kept) = AT(b.part, f); AT(b.mat, kept) = AT(b.mat, f);
                for (size_t k = 0; k < 3; k++) { AT(b.way, kept * 3 + k) = AT(b.way, f * 3 + k); AT(b.uv, kept * 3 + k) = AT(b.uv, f * 3 + k); }
                kept++;
            }
            b.tris.n = b.part.n = b.mat.n = kept;
            b.way.n = b.uv.n = kept * 3;
        }
        const Mesh high = slabs(&b, false);
        Flags on = {0};
        for (size_t f = 0; f < faces_of(&low); f++) PUSH(&m, on, 1);
        Layout l;
        Wrong w = {0};
        if (!uv_kept(&m, &low, on, SIDE, 2, &l, &w)) SAY("%s: %s\n", TRY[i].what, w.why);
        const Model of = bake_model(&m, &low, &l, bake_tangents(&m, &low, l.uv));
        size_t twice;
        const Ids faces = bake_raster(&m, &l, SIDE, 0, 2, &twice);
        const bool near = TRY[i].rise == raised && TRY[i].tells;
        High *h = bake_high(&m, &high, 1, &low, near ? .002f : 0.f, 2);
        const char *const names[] = {"Plate"};
        const BakeProof p = {.model = &of, .high = h, .faces = faces, .side = SIDE, .names = names, .n = 1, .kept = true};
        const BakeFlaws one = bake_proved(&m, &p, 1), four = bake_proved(&m, &p, 4);
        if (one.n != four.n) SAY("%s: %zu lines on one thread, %zu on four\n", TRY[i].what, one.n, four.n);
        for (size_t k = 0; k < one.n; k++) if (strcmp(one.p[k].message, four.p[k].message)) SAY("%s: told otherwise on four threads: %s\n", TRY[i].what, four.p[k].message);
        size_t found = 0;
        bool reach = false;
        for (size_t k = 0; k < one.n; k++) {
            if (!TRY[i].tells || strncmp(one.p[k].check, TRY[i].tells, strlen(TRY[i].tells))) SAY("%s: a false alarm, %s: %s\n", TRY[i].what, one.p[k].check, one.p[k].message);
            if (!*one.p[k].message || !*one.p[k].fix) SAY("%s: a line without words\n", TRY[i].what);
            reach |= strstr(one.p[k].fix, "cage=0.00") != NULL;
            found++;
        }
        // So many as when each pixel was asked of all round it.
        for (size_t k = 0; k < one.n; k++) if (!strcmp(one.p[k].check, "bake_room") && !strstr(one.p[k].message, "along 246 pixels")) SAY("%s: not along 246 pixels: %s\n", TRY[i].what, one.p[k].message);
        if (near && !reach) SAY("%s: no cage= is named that reaches it\n", TRY[i].what);
        if (TRY[i].tells && !found) SAY("%s: nothing is told of it\n", TRY[i].what);
        // What lies under the light plate is in no shade of it.
        Fields asks = {0};
        PUSH(&m, asks, ((Field){.is = F_AO, .a = 0.1}));
        const Probes shade = bake_probes(&m, &of, h, asks, SIDE, 2);
        float missed;
        const Unders under = bake_under(&m, &of, h, faces, SIDE, true, 2, &missed);
        double sum = 0.;
        size_t many = 0, off = 0;
        for (size_t k = 0; k < faces.n; k++) {
            if (faces.p[k] == NONE || l.piece.p[faces.p[k]] != l.piece.p[0] || under.p[k].face == NONE) continue;
            const size_t small = shade.p[0].small.v.n == faces.n ? k : (k / SIDE / 2) * (SIDE / 2) + k % SIDE / 2;
            if (small < shade.p[0].small.v.n) { sum += (double)shade.p[0].small.v.p[small]; many++; }
            if (under.p[k].face < faces_of(&low)) off++;
        }
        if (!near && (!many || sum / (double)many < .8)) SAY("%s: a plate in the open is %.2f in light\n", TRY[i].what, many ? sum / (double)many : 0.);
        if (off && TRY[i].ends > .08f) SAY("%s: %zu pixels show the light plate itself\n", TRY[i].what, off);
        if ((missed > .02f) != (TRY[i].ends < .09f || TRY[i].rise == bare_ || TRY[i].rise == raised)) SAY("%s: %.1f %% found nothing\n", TRY[i].what, (double)missed * 100.);
        // The same with a picture of its own: as it was baked nothing is told of it, with green turned that is, and shifted it faces otherwise.
        if (TRY[i].rise == waved && !TRY[i].tells && !TRY[i].soft) for (int spoilt = 0; spoilt < 3; spoilt++) {
            LIST(Rgba, Dots);
            Dots dots = {0};
            SIZED(&m, dots, SIDE * SIDE);
            for (size_t k = 0; k < dots.n; k++) {
                const Under *u = &under.p[spoilt == 2 ? (k + 37 * SIDE + 11) % dots.n : k];
                const float x = u->n.c[0], y = u->n.c[1];
                dots.p[k] = (Rgba){{(uint8_t)(x * 127.5f + 127.5f), (uint8_t)((spoilt == 1 ? -y : y) * 127.5f + 127.5f), (uint8_t)(sqrtf(mostf(1.f - x * x - y * y, 0.f)) * 127.5f + 127.5f), 255}};
            }
            BakeProof q = p;
            q.picture = dots.p; q.bump = 1.f;
            const BakeFlaws is = bake_proved(&m, &q, 2);
            // Waves no steeper than nine degrees: shifted they are never 25 degrees off, and that is no fault worth a line.
            if (told_as(&is, "bake_green") != (spoilt == 1) || told_as(&is, "bake_off")) SAY("a normal picture, spoilt %d: %s\n", spoilt, is.n ? is.p[0].message : "nothing");
        }
        bake_high_bare(h);
        mem_close(&m);
    }
    // Two plates a finger's breadth apart, the rays starting farther out than that: each takes its own.
    Mem m;
    mem_open(&m);
    Slabs a = {.m = &m}, b;
    for (uint32_t k = 0; k < 2; k++) slab(&a, v3(-.1f, -.1f, (float)k * .036f), v3(.1f, .1f, .03f + (float)k * .036f), 1, NULL, false, 0, .04f);
    const Mesh two = slabs(&a, true);
    b = (Slabs){.m = &m};
    for (size_t f = 0; f < a.tris.n; f++) { PUSH(&m, b.tris, a.tris.p[f]); PUSH(&m, b.part, 0); PUSH(&m, b.mat, 0); }
    for (size_t k = 0; k < a.at.n; k++) PUSH(&m, b.at, a.at.p[k]);
    for (size_t k = 0; k < a.way.n; k++) { PUSH(&m, b.way, a.way.p[k]); PUSH(&m, b.uv, a.uv.p[k]); }
    for (uint32_t k = 0; k < 2; k++) slab(&b, v3(-.1f, -.1f, (float)k * .036f), v3(.1f, .1f, .03f + (float)k * .036f), 200, waved, false, 1, .04f);
    const Mesh high = slabs(&b, false);
    Flags on = {0};
    for (size_t f = 0; f < faces_of(&two); f++) PUSH(&m, on, 1);
    Layout l;
    Wrong w = {0};
    if (!uv_kept(&m, &two, on, 128, 2, &l, &w)) SAY("two plates: %s\n", w.why);
    const Model of = bake_model(&m, &two, &l, bake_tangents(&m, &two, l.uv));
    High *h = bake_high(&m, &high, 1, &two, .02f, 2);
    bake_high_grown(h, 2);
    size_t wrong = 0, asked = 0;
    for (uint32_t f = 0; f < faces_of(&two); f++) for (int k = 0; k < 40; k++) {
        const V2 *u = &l.uv.p[(size_t)f * 3];
        const float s = ((float)(k % 8) + .5f) / 16.f, t = ((float)(k / 8) + .5f) / 10.f;
        V3 out;
        Spot there;
        float up;
        const Spot is = bake_spot(&of, f, 128, (u[0].c[0] + (u[1].c[0] - u[0].c[0]) * s + (u[2].c[0] - u[0].c[0]) * t) * 128.f, (1.f - (u[0].c[1] + (u[1].c[1] - u[0].c[1]) * s + (u[2].c[1] - u[0].c[1]) * t)) * 128.f, true, &out);
        asked++;
        if (!bake_reached(h, &is, out, &there, &up, NULL) || fabsf(up) > .0015f || dot(there.n, unit(face_way(&two, f))) < .8f) wrong++;
    }
    if (wrong) SAY("two plates: %zu of %zu rays find the other one's surface\n", wrong, asked);
    bake_high_bare(h);
    mem_close(&m);
}
/// The edge of a round spot on a sheet is as far as it is, by the tree as by looking at every place of it, on one thread and on four; and what runs down does.
static void shores(void) {
    enum { SIDE = 96 };
    for (int tiled = 0; tiled < 2; tiled++) {
        Mem m;
        mem_open(&m);
        const float px = .001f, tile = px * (float)SIDE, r = tiled ? .02f : .03f;
        Ids faces = {0};
        ShorePic s = {.side = SIDE, .tiled = tiled, .tile = tile, .px = px, .threads = 1};
        for (size_t i = 0; i < SIDE * SIDE; i++) {
            const V3 p = v3(((float)(i % SIDE) + .5f) * px, ((float)(SIDE - 1 - i / SIDE) + .5f) * px, 0.f);
            float x = p.c[0] - (tiled ? .002f : tile / 2.f), y = p.c[1] - tile / 2.f;
            if (tiled && x > tile / 2.f) x -= tile;
            PUSH(&m, faces, i % 977 == 5 ? NONE : 0);
            PUSH(&m, s.p, p); PUSH(&m, s.n, v3(0.f, 0.f, 1.f)); PUSH(&m, s.v, .5f + (r - sqrtf(x * x + y * y)) * 20.f);
        }
        s.faces = faces.p;
        const Shores line = shore_line(&m, &s);
        const float reach = .015f;
        const Shorts one = shore_margin(&m, &s, &line, reach), plain = shore_margin_plain(&m, &s, &line, reach);
        s.threads = 4;
        const Shorts four = shore_margin(&m, &s, &line, reach);
        const Shores again = shore_line(&m, &s);
        if (!line.n || again.n != line.n || memcmp(again.p, line.p, line.n * sizeof *line.p) || memcmp(one.p, four.p, one.n * 2)) SAY("the edge of a spot is another on four threads\n");
        if (memcmp(one.p, plain.p, one.n * 2)) SAY("the edge is another than the nearest there is\n");
        for (size_t i = 0; i < one.n; i++) {
            const float is = withinf((s.v.p[i] - .5f) / 20.f, -reach, reach), got = (float)one.p[i] / 32767.f * reach;
            if (faces.p[i] != NONE && fabsf(is - got) > px * .8f) SAY("a place %g off the edge is said to be %g off it\n", (double)is, (double)got);
        }
        // On the sheet down is its foot; on a box it is the world's.
        const RunsAsk ask = {.length = .04, .wide = .004, .share = 1., .seed = 4};
        const RunSegs runs = shore_runs(&m, &s, &ask, &line, NULL);
        s.threads = 1;
        const RunSegs same = shore_runs(&m, &s, &ask, &line, NULL);
        if (runs.n < 20 || same.n != runs.n || memcmp(same.p, runs.p, runs.n * sizeof *runs.p)) SAY("%zu steps run down from a spot, %zu on one thread\n", runs.n, same.n);
        for (size_t i = 0; i < runs.n; i++) if (!(runs.p[i].b.c[1] < runs.p[i].a.c[1])) SAY("something runs up\n");
        const Shorts wet = shore_wet(&m, &s, &runs);
        s.threads = 4;
        const Shorts wet4 = shore_wet(&m, &s, &runs);
        if (memcmp(wet.p, wet4.p, wet.n * 2)) SAY("what is wet is another on four threads\n");
        double under = 0., over = 0.;
        for (size_t i = 0; i < wet.n; i++) if (s.v.p[i] < .5f) *(s.p.p[i].c[1] < tile / 2.f ? &under : &over) += wet.p[i];
        if (!(under > 0.) || over > under * .1) SAY("wet above %g, below %g\n", over, under);
        mem_close(&m);
    }
    Mem m;
    mem_open(&m);
    const Mesh of = model(&m, 2, 12, 0.f);
    const Bvh tree = bvh_new(&m, mesh_tri3s(&m, of.at, of.corners), 1);
    ShorePic s = {.px = .001f, .threads = 1};
    RunsAsk ask = {.length = .5, .wide = .004, .share = 1., .seed = 4};
    PUSH(&m, ask.at, ((On){.at = d3(.3, 0., 0.), .dir = d3(0., -1., .1), .out = true}));     // the box's side
    PUSH(&m, ask.at, ((On){.at = d3(0., -.5, .09)}));                                         // the ball
    const RunSegs runs = shore_runs(&m, &s, &ask, NULL, &tree);
    float low[2] = {1.f, 1.f};
    for (size_t i = 0; i < runs.n; i++) { const RunSeg *g = &runs.p[i]; low[g->run] = leastf(low[g->run], g->b.c[2]); if (g->b.c[2] > g->a.c[2]) SAY("something runs up a wall\n"); }
    if (!(low[0] < -.11f) || !(low[1] < -.05f)) SAY("it runs to %g on the box, %g on the ball\n", (double)low[0], (double)low[1]);
    mem_close(&m);
}
/// A ball with waves on it, `long_` times as high as wide, and a crack drawn into its shading where `cracked`.
static Mesh wavy(Mem *m, uint32_t rings, float long_, float waves, bool cracked) {
    V3s at = {0}, normal = {0};
    Tris t = {0};
    const uint32_t round_ = rings * 2;
    for (uint32_t i = 0; i <= rings; i++) for (uint32_t k = 0; k < round_; k++) {
        const float a = 3.14159265f * (float)i / (float)rings, b = 6.28318531f * (float)k / (float)round_, r = 1.f + waves * sinf(a * 5.f) * cosf(b * 4.f);
        PUSH(m, at, v3(r * sinf(a) * cosf(b), r * sinf(a) * sinf(b), r * cosf(a) * long_));
    }
    for (uint32_t i = 0; i < rings; i++) for (uint32_t k = 0; k < round_; k++) {
        const uint32_t a = i * round_ + k, b = i * round_ + (k + 1) % round_, c = a + round_, d = b + round_;
        if (i) PUSH(m, t, (Tri){{a, c, b}});
        if (i + 1 < rings) PUSH(m, t, (Tri){{b, c, d}});
    }
    const Mesh raw = mesh_of_tris(m, at, t);
    Mesh o = mesh_weld(m, &raw, 1e-6f, 1);
    for (size_t c = 0; c < o.corners.n; c++) {
        V3 n = unit(AT(o.at, o.corners.p[c]));
        // One face in the middle of nowhere has a shading of its own, and a line of edges breaks.
        if (cracked && (c / 3 == faces_of(&o) / 2 || (c / 3 > faces_of(&o) / 4 && c / 3 < faces_of(&o) / 4 + 12 && c / 3 % 2))) n = unit(face_way(&o, c / 3));
        PUSH(m, normal, n);
    }
    mesh_set(m, &o, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = normal});
    return o;
}
static const float DRUM[][2] = {{0.f, .013f}, {.2795f, .013f}, {.2845f, 0.f}, {.2885f, .003f}, {.2885f, .0155f}, {.2825f, .019f}, {.2825f, .1f}, {.2825f, .2f}, {.2825f, .2895f}, {.289f, .2965f}, {.2925f, .302f}, {.2925f, .308f}, {.289f, .3135f},
    {.2825f, .3205f}, {.2825f, .44f}, {.2825f, .5595f}, {.289f, .5665f}, {.2925f, .572f}, {.2925f, .578f}, {.289f, .5835f}, {.2825f, .5905f}, {.2825f, .7f}, {.2825f, .861f}, {.2885f, .8645f}, {.2885f, .877f}, {.2855f, .88f}, {.282f, .879f}, {.28f, .8622f},
    {.265f, .8612f}, {.256f, .8664f}, {0.f, .8664f}};
enum { DRUM_N = sizeof DRUM / sizeof *DRUM, DRUM_WALL = 5, DRUM_LID = 22 };
/// A steel drum turned from that line, two hoops in its wall: shaded round where the line turns little, broken where it turns much.
static Mesh drum(Mem *m, uint32_t round_) {
    V3s at = {0}, normal = {0};
    Tris t = {0};
    #define ROUND_(i, k) v3(DRUM[i][0] * cosf(6.28318531f * (float)(k) / (float)round_), DRUM[i][0] * sinf(6.28318531f * (float)(k) / (float)round_), DRUM[i][1])
    for (uint32_t i = 0; i < DRUM_N; i++) for (uint32_t k = 0; k < round_; k++) PUSH(m, at, ROUND_(i, k));
    for (uint32_t i = 0; i + 1 < DRUM_N; i++) for (uint32_t k = 0; k < round_; k++) {
        const uint32_t a = i * round_ + k, b = i * round_ + (k + 1) % round_;
        if (i) PUSH(m, t, (Tri){{a, b, a + round_}});
        if (i + 2 < DRUM_N) PUSH(m, t, (Tri){{b, b + round_, a + round_}});
    }
    const Mesh raw = mesh_of_tris(m, at, t);
    Mesh o = mesh_weld(m, &raw, 1e-6f, 1);
    // Each corner's own shading: of all the faces round its point that turn away from its own by less than 50 degrees.
    V3s ways = {0};
    for (size_t f = 0; f < faces_of(&o); f++) PUSH(m, ways, unit(face_way(&o, f)));
    for (size_t c = 0; c < o.corners.n; c++) {
        V3 sum = v3(0.f, 0.f, 0.f);
        for (size_t d = 0; d < o.corners.n; d++) if (o.corners.p[d] == o.corners.p[c] && dot(ways.p[d / 3], ways.p[c / 3]) > .64f) sum = add(sum, ways.p[d / 3]);
        PUSH(m, normal, unit(sum));
    }
    mesh_set(m, &o, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = normal});
    return o;
}
/// The wall of a drum and its narrow rims lie as straight strips, in few lengths, and its lid is a disc in one.
static void turned_body(void) {
    enum { SIDE = 1024, MOST = 64 };
    Mem m;
    mem_open(&m);
    const Mesh mesh = drum(&m, 56);
    Flags on = {0};
    Floats dense = {0};
    for (size_t f = 0; f < faces_of(&mesh); f++) { PUSH(&m, on, 1); PUSH(&m, dense, 1.f); }
    const Layout l = uv_unwrap(&m, &mesh, on, (UvAsk){.size = SIDE, .margin = 4}, dense, 2);
    uint32_t lid = NONE;
    struct { V2 lo, hi; float area; bool wall, flat; } of[MOST];
    if (l.said.pieces > 32) { SAY("a drum in %zu pieces\n", l.said.pieces); mem_close(&m); return; }
    for (size_t i = 0; i < l.said.pieces; i++) { of[i].lo = (V2){{1.f, 1.f}}; of[i].hi = (V2){{0.f, 0.f}}; of[i].area = 0.f; of[i].wall = of[i].flat = false; }
    for (size_t f = 0; f < faces_of(&mesh); f++) {
        const V3 a = AT(mesh.at, mesh.corners.p[f * 3]), b = AT(mesh.at, mesh.corners.p[f * 3 + 1]), c = AT(mesh.at, mesh.corners.p[f * 3 + 2]);
        const float low = leastf(a.c[2], leastf(b.c[2], c.c[2])), high = mostf(a.c[2], mostf(b.c[2], c.c[2]));
        const uint32_t p = l.piece.p[f];
        const V2 *u = &l.uv.p[f * 3];
        SPOT(of, p).wall |= low >= DRUM[DRUM_WALL][1] - 1e-5f && high <= DRUM[DRUM_LID][1] + 1e-5f;
        // The discs, and the hollow round the lid, which is no narrow band.
        of[p].flat |= hypotf(a.c[0], a.c[1]) < .27f || hypotf(b.c[0], b.c[1]) < .27f || hypotf(c.c[0], c.c[1]) < .27f;
        if (low > .8663f && high < .8665f) { if (lid == NONE) lid = p; if (p != lid) SAY("the lid of a drum is in more pieces than one\n"); }
        for (int k = 0; k < 3; k++) for (int x = 0; x < 2; x++) { of[p].lo.c[x] = leastf(of[p].lo.c[x], u[k].c[x]); of[p].hi.c[x] = mostf(of[p].hi.c[x], u[k].c[x]); }
        of[p].area += fabsf((u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[1].c[1] - u[0].c[1]) * (u[2].c[0] - u[0].c[0])) / 2.f;
    }
    size_t walls = 0;
    float wall = 1.f, rim = 1.f;
    for (size_t i = 0; i < l.said.pieces; i++) {
        const float x = of[i].area / ((of[i].hi.c[0] - of[i].lo.c[0]) * (of[i].hi.c[1] - of[i].lo.c[1]));
        walls += of[i].wall;
        if (of[i].wall) wall = leastf(wall, x); else if (!of[i].flat) rim = leastf(rim, x);
    }
    printf("a drum: %zu pieces, %zu of its wall, %.0f pixels a metre, its wall %.3f of a rectangle, its rims %.3f\n", l.said.pieces, walls, (double)l.said.density, (double)wall, (double)rim);
    if (wall < .97f || rim < .8f || walls > 6 || l.said.density < 570.f) SAY("a drum does not lie in straight strips\n");
    mem_close(&m);
}
/// Cords of 3 to 13 sides lie as strips, and spoilt ones lie somewhere in the picture, each time alike on one thread and on three.
static void corded(uint32_t from_, uint32_t to_) {
    enum { SIDE = 512, RINGS = 40 };
    for (uint32_t i = from_; i < to_; i++) {
        uint32_t r = 77 + i * 13;
        Mem m;
        mem_open(&m);
        Mesh o = {0};
        const uint32_t sides = 3 + i % 11, many = 6 + next(&r) % 6;
        const bool spoilt = i >= 22, closes = i % 4 == 3, loose = i % 5 == 4;
        for (uint32_t t = 0; t < many; t++) {
            const float thick = .004f + .004f * real(&r), turn = real(&r) * 2.f, far = .1f * (float)t;
            const uint32_t from = (uint32_t)o.at.n;
            for (uint32_t k = 0; k < RINGS; k++) for (uint32_t j = 0; j < sides; j++) {
                const float a = 6.28318531f * (float)j / (float)sides + turn * (float)k / (float)RINGS, x = (float)k / (float)RINGS, b = 6.28318531f * x, u = thick * cosf(a), w = thick * sinf(a);
                PUSH(&m, o.at, closes ? (V3){{(.15f + u) * cosf(b), (.15f + u) * sinf(b), far + w}} : (V3){{x * .8f, .05f * sinf(5.f * x + turn) + u, far + w}});
            }
            for (uint32_t k = 0; k < RINGS - (closes ? 0u : 1u); k++) for (uint32_t j = 0; j < sides; j++) {
                const uint32_t a = from + k * sides + j, b = from + k * sides + (j + 1) % sides, c = from + (k + 1) % RINGS * sides + j, d = from + (k + 1) % RINGS * sides + (j + 1) % sides, all[6] = {a, b, d, a, d, c};
                for (int e = 0; e < 6; e++) PUSH(&m, o.corners, all[e]);
            }
        }
        for (uint32_t k = spoilt ? 1 + next(&r) % 9 : 0; k > 0; k--) {
            const size_t c = next(&r) % o.corners.n, at = next(&r) % o.at.n;
            switch (next(&r) % 5) {
                case 0: AT(o.corners, c) = (uint32_t)at; break;
                case 1: AT(o.corners, c) = AT(o.corners, c / 3 * 3); break;
                case 2: AT(o.at, at) = AT(o.at, next(&r) % o.at.n); break;
                case 3: AT(o.at, at) = (V3){{1e6f * real(&r), 0.f, 0.f}}; break;
                default: for (size_t q = at; q < o.at.n && q < at + 30; q++) AT(o.at, q) = AT(o.at, at); break;
            }
        }
        if (loose) {
            V3s at = {0};
            for (size_t c = 0; c < o.corners.n; c++) { PUSH(&m, at, AT(o.at, AT(o.corners, c))); AT(o.corners, c) = (uint32_t)c; }
            o.at = at;
        }
        for (size_t c = 0; c <= o.corners.n; c += 3) PUSH(&m, o.from, (uint32_t)c);
        Flags on = {0};
        Floats dense = {0};
        for (size_t f = 0; f < faces_of(&o); f++) { PUSH(&m, on, !spoilt || next(&r) % 50 > 0); PUSH(&m, dense, 1.f); }
        const UvAsk ask = {.size = SIDE, .margin = 2, .tubes = true};
        const Layout l = uv_unwrap(&m, &o, on, ask, dense, 1), again = uv_unwrap(&m, &o, on, ask, dense, 3);
        if (l.uv.n != again.uv.n || memcmp(l.uv.p, again.uv.p, l.uv.n * sizeof(V2))) SAY("cords %u: laid otherwise on three threads\n", i);
        for (size_t c = 0; c < l.uv.n; c++) if (AT(on, c / 3)) for (int k = 0; k < 2; k++) if (!(AT(l.uv, c).c[k] >= -1e-4f && AT(l.uv, c).c[k] <= 1.0001f)) SAY("cords %u: a corner lies at %g\n", i, (double)AT(l.uv, c).c[k]);
        if (!spoilt && (l.said.coverage < .45f || l.said.overlaps || l.said.worst > 1.5f || l.said.pieces > many * 8))
            SAY("cords %u of %u sides: %zu pieces of %u, %.2f of the picture, %zu overlap, stretched %.2f\n", i, sides, l.said.pieces, many, (double)l.said.coverage, l.said.overlaps, (double)l.said.worst);
        mem_close(&m);
    }
}
/// Pieces are put by their true outline: a disc inside a ring, and another in that. `beat`: as large as that, or not at all.
static void put_inside(void) {
    enum { SIDE = 1024, AROUND = 64 };
    static const float RINGS[4][2] = {{.9f, 1.f}, {.7f, .8f}, {.5f, .6f}, {0.f, .4f}};
    Mem m;
    mem_open(&m);
    Shapes s = {0};
    for (int i = 0; i < 4; i++) {
        V2s at = {0};
        #define ON_(r, k) ((V2){{(r) * cosf(6.28318531f * (float)(k) / 64.f), (r) * sinf(6.28318531f * (float)(k) / 64.f)}})
        for (int k = 0; k < AROUND; k++) {
            PUSH(&m, at, ON_(RINGS[i][0], k)); PUSH(&m, at, ON_(RINGS[i][1], k)); PUSH(&m, at, ON_(RINGS[i][1], k + 1));
            PUSH(&m, at, ON_(RINGS[i][0], k)); PUSH(&m, at, ON_(RINGS[i][1], k + 1)); PUSH(&m, at, ON_(RINGS[i][0], k + 1));
        }
        #undef ON_
        PUSH(&m, s, uv_shape(&m, at, 1.f));
    }
    const PackedUp one = uv_packed(&m, s, SIDE, 4, 0.f, 1), more = uv_packed(&m, s, SIDE, 4, one.scale * .9f, 8), none = uv_packed(&m, s, SIDE, 4, one.scale * 1.1f, 8);
    printf("rings in one another: a metre is %.3f of the picture, %.3f where .9 of that is asked, %.3f where 1.1 is\n", (double)one.scale, (double)more.scale, (double)none.scale);
    if (one.scale < .47f || more.scale < one.scale * .985f || none.scale > 0.f) SAY("rings do not lie in one another\n");
    mem_close(&m);
}
/// A crowd of small pieces, and a room narrower than a 512th of the picture: cells half as wide lose less of it, and none lies in another or nearer than was asked.
static void put_crowd(void) {
    enum { SIDE = 4096, MANY = 2000 };
    static const uint32_t GAPS[3] = {16, 8, 4};
    static const float FULL[3] = {.59f, .74f, .82f};
    Mem m;
    mem_open(&m);
    Shapes s = {0};
    for (int i = 0; i < MANY; i++) {
        const float w = .5f + (float)(i % 7) * .15f, h = .5f + (float)(i % 11) * .1f;
        const V2 c[6] = {{{0.f, 0.f}}, {{w, 0.f}}, {{w, h}}, {{0.f, 0.f}}, {{w, h}}, {{0.f, h}}};
        V2s at = {0};
        for (int k = 0; k < 6; k++) PUSH(&m, at, c[k]);
        PUSH(&m, s, uv_shape(&m, at, i % 3 ? 1.f : .5f));
    }
    for (int g = 0; g < 3; g++) {
        const PackedUp o = uv_packed(&m, s, SIDE, GAPS[g], 0.f, 3);
        printf("%d small ones with %u pixels between: %.3f of the picture\n", MANY, GAPS[g], (double)o.fill);
        if (o.fill < SPOT(FULL, g)) SAY("a crowd fills %.3f\n", (double)o.fill);
        for (size_t i = 0; i < MANY; i++) for (size_t k = 0; k < i; k++) {
            V2 a = AT(o.puts, i).to, b = AT(o.puts, k).to, is = AT(s, i).size, as = AT(s, k).size;
            const V2 ta = AT(o.puts, i).turn, tb = AT(o.puts, k).turn;
            if (fabsf(ta.c[0]) < .5f) is = (V2){{is.c[1], is.c[0]}};
            if (fabsf(tb.c[0]) < .5f) as = (V2){{as.c[1], as.c[0]}};
            const float x = fabsf(a.c[0] - b.c[0]) - (is.c[0] + as.c[0]) * .5f * o.scale, y = fabsf(a.c[1] - b.c[1]) - (is.c[1] + as.c[1]) * .5f * o.scale;
            if (mostf(x, y) * (float)SIDE < (float)GAPS[g] - .1f) SAY("%zu and %zu are %.2f pixels apart, and %u were asked\n", i, k, (double)(mostf(x, y) * (float)SIDE), GAPS[g]);
        }
    }
    mem_close(&m);
}
/// Layouts by what they are for: nothing lies over anything, pieces are as far apart as was asked, the picture is well filled, the pieces are few, little
/// is stretched, and the same comes out on any number of threads.
static void laid_out(void) {
    enum { SIDE = 1024, GAP = 6 };
    static const struct { float long_, waves; bool cracked; size_t pieces; float fill; } HAS[] = {{1.f, 0.f, false, 9, .6f}, {1.f, .1f, false, 11, .6f}, {4.f, .05f, true, 20, .6f}, {.2f, 0.f, true, 22, .6f}};
    for (size_t is = 0; is < sizeof HAS / sizeof *HAS; is++) {
        Mem m;
        mem_open(&m);
        const Mesh mesh = wavy(&m, 40, HAS[is].long_, HAS[is].waves, HAS[is].cracked);
        Flags on = {0};
        Floats dense = {0};
        for (size_t f = 0; f < faces_of(&mesh); f++) { PUSH(&m, on, 1); PUSH(&m, dense, 1.f); }
        const UvAsk ask = {.size = SIDE, .margin = GAP};
        const Layout l = uv_unwrap(&m, &mesh, on, ask, dense, 1), other = uv_unwrap(&m, &mesh, on, ask, dense, 8);
        if (memcmp(l.uv.p, other.uv.p, l.uv.n * sizeof *l.uv.p) || memcmp(l.piece.p, other.piece.p, l.piece.n * 4)) SAY("layout %zu: another on eight threads\n", is);
        for (size_t c = 0; c < l.uv.n; c++) for (int k = 0; k < 2; k++) if (!(l.uv.p[c].c[k] >= 0.f && l.uv.p[c].c[k] <= 1.f)) SAY("layout %zu: a corner outside the picture\n", is);
        size_t twice = 0, near = 0;
        const Ids faces = bake_raster(&m, &l, SIDE, 0, 2, &twice);
        for (size_t y = 0; y < SIDE; y++) for (size_t x = 0; x < SIDE; x++) {
            const uint32_t f = AT(faces, y * SIDE + x);
            if (f == NONE) continue;
            for (size_t d = 1; d < GAP; d++) for (int way = 0; way < 2; way++) {
                const size_t i = way ? x + d : x, j = way ? y : y + d;
                if (i >= SIDE || j >= SIDE) continue;
                const uint32_t g = AT(faces, j * SIDE + i);
                near += g != NONE && l.piece.p[g] != l.piece.p[f];
            }
        }
        printf("layout %zu: %zu pieces, %.2f filled, stretch %.3f, worst %.2f, %zu twice, %zu too near\n", is, l.said.pieces, (double)l.said.coverage, (double)l.said.stretch, (double)l.said.worst, twice, near);
        if (twice > 8 || near) SAY("layout %zu: pieces over one another, or too near\n", is);
        if (l.said.pieces > HAS[is].pieces || l.said.coverage < HAS[is].fill || l.said.stretch > 1.061f) SAY("layout %zu: worse than it was\n", is);
        mem_close(&m);
    }
}
static void pieces(void) {
    shores();
    laid_out();
    turned_body();
    put_inside(); put_crowd();
    far_out();
    edges();
    steps_alike();
    balls_round();
    lines();
    left_over();
    detailed();
    laid_over();
    puts("each piece as it should be");
}
static void all(void) {
    uint64_t sum = 0;
    char dir[64];
    folder(dir);
    uint32_t r = 5;
    for (uint32_t i = 0; i < 12; i++) {
        Mem m;
        mem_open(&m);
        Lot l = {&m, 77 + i, false};
        Mesh low = model(&m, 2 + i % 4, 8 + i, 0.f), high = model(&m, 3 + i % 4, 24, 0.002f);
        const Mesh *over = i % 3 ? &high : NULL;
        Sheet t = sheet(&l, 64u << i % 3), u = t;
        t.rough = i % 5 == 4;
        // The same with other colours in one material.
        u = t;
        u.mats = (Mats){0};
        for (size_t k = 0; k < t.mats.n; k++) {
            Mat a = t.mats.p[k];
            Coats c = {0};
            for (size_t j = 0; j < a.coats.n; j++) { Coat x = a.coats.p[j]; if (k == i % 3 && x.color.is == PAINT_ONE) x.color.one = d3(0.3, 0.1, 0.6); PUSH(&m, c, x); }
            a.coats = c;
            PUSH(&m, u.mats, a);
        }
        uint64_t one = painted(&low, over, 2 + i % 4, &t, NULL, 1, NULL), two = painted(&low, over, 2 + i % 4, &u, NULL, 8, NULL);
        SheetKept *kept = sheet_kept_new(NULL);
        if (painted(&low, over, 2 + i % 4, &t, kept, 8, NULL) != one || painted(&low, over, 2 + i % 4, &u, kept, 1, NULL) != two || painted(&low, over, 2 + i % 4, &t, kept, 8, NULL) != one) SAY("%u: another picture from what was kept\n", i);
        sheet_kept_done(kept);
        Shelf shelf = {.dir = dir, .worth = 0., .cap = SHELF_CAP};
        for (int k = 0; k < 6; k++) {
            kept = sheet_kept_new(&shelf);
            if (painted(&low, over, 2 + i % 4, k % 2 ? &u : &t, kept, 1 + 7 * (k % 3 == 0), NULL) != (k % 2 ? two : one)) SAY("%u: another picture from the disk\n", i);
            sheet_kept_done(kept);
            if (k == 2) each_file(dir, spoil, &r);
            if (k == 4) { char maps[80]; snprintf(maps, sizeof maps, "%s/maps", dir); each_file(maps, gone, NULL); }
        }
        // A picture that repeats.
        TileAsk ask = {"Tile", 32u << i % 3, 0.5, t.mats.p[0].coats, GREEN_UNREAL, OUT_DDS};
        Maps a, b;
        SheetWith w1 = {&STUFFS, NULL, NULL, 1, NULL}, w8 = {&STUFFS, NULL, NULL, 8, NULL};
        if (!sheet_tile(&m, &ask, &w1, &a) || !sheet_tile(&m, &ask, &w8, &b) || hash_maps(1, &a) != hash_maps(1, &b)) SAY("%u: another tile on eight threads\n", i);
        sum = hashed(hashed(hashed(sum, &one, 8), &two, 8), &(uint64_t){hash_maps(1, &a)}, 8);
        mem_close(&m);
    }
    {
        // More fields that ask for rays than any recipe of ours: a coat each, all of another width.
        Mem m;
        mem_open(&m);
        Mesh low = model(&m, 2, 6, 0.f);
        Lot l = {&m, 5, false};
        Sheet t = sheet(&l, 64);
        for (int i = 0; i < 70; i++) { Fields f = {0}; PUSH(&m, f, ((Field){.is = F_EDGE, .a = 0.002 + i * 1e-4})); PUSH(&m, t.mats.p[0].coats, ((Coat){.color = {.is = PAINT_ONE, .one = d3(0.1, i / 70., 0.3)}, .mask = f.p})); }
        if (painted(&low, NULL, 0, &t, NULL, 1, NULL) != painted(&low, NULL, 0, &t, NULL, 8, NULL)) SAY("seventy edges: another picture on eight threads\n");
        mem_close(&m);
    }
    // A folder with somebody's own files in it: `--kept` takes any.
    static const char *const OWN[5] = {"holiday.jpg", "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef.glb", "maps/mine.png", "own/model.blend", "own/0123456789abcdef-short"};
    char path[200];
    snprintf(path, sizeof path, "%s/own", dir);
    mkdir(path, 0777);
    for (int i = 0; i < 5; i++) { Wrong w; snprintf(path, sizeof path, "%s/%s", dir, OWN[i]); if (!file_save(path, "mine", 4, &w)) SAY("%s\n", w.why); }
    uint64_t freed;
    {
        // A note of a few bytes is older than all else, and stays while there is anything else to take away.
        Mem m; mem_open(&m);
        Shelf shelf = {.dir = dir, .worth = 0., .cap = SHELF_CAP};
        const ShelfKey key = shelf_key("note", 4), large = shelf_key("large", 5); Bytes b = {0}, got;
        for (int i = 0; i < 9000; i++) bytes_put(&m, &b, "x", 1);
        shelf_put(&shelf, "size", &key, &(Bytes){(uint8_t *)"note", 4, 4});
        // Poured out in pieces it is the same as put there whole, and with nowhere to lie it is nothing.
        shelf_put(&shelf, "asset", &large, &b);
        Bytes is, few = {0}; ShelfPour to; Shelf none = {0};
        if (!shelf_get(&m, &shelf, "asset", &large, &is) || is.n != b.n) SAY("what was put on the shelf is not there\n");
        for (int i = 0; i < 2; i++) {
            shelf_pour_begin(&to, i ? &none : &shelf, "asset", &large);
            bytes_put(&m, &few, b.p, 8000);
            shelf_pour(&to, &few);
            if (few.n) SAY("what was poured is still there\n");
            shelf_pour_list(&to, b.p, 100, 4);
            shelf_pour_end(&to);
        }
        if (!shelf_get(&m, &shelf, "asset", &large, &got) || got.n != 8408 || memcmp(got.p, b.p, 8000) || memcmp(got.p + 8008, b.p, 400)) SAY("what was poured is another thing\n");
        shelf_put(&shelf, "asset", &large, &b);
        if (!shelf_trim(dir, 4096, &freed) || shelf_get(&m, &shelf, "asset", &large, &got) || !shelf_get(&m, &shelf, "size", &key, &got)) SAY("a note went before what is large\n");
        // What was made just now had to go: that is said, and once.
        if (!shelf_short(dir) || shelf_short(dir)) SAY("that there was too little room is not told once\n");
        shelf_went(dir, "0123456789abcdef-x", (int64_t)time(NULL));
        if (shelf_short(dir)) SAY("another program's went, and is told\n");
        mem_close(&m);
    }
    size_t n = shelf_trim(dir, 0, &freed);
    if (!n || !freed || shelf_trim(dir, 0, &freed)) SAY("the folder was not trimmed\n");
    for (int i = 0; i < 5; i++) { snprintf(path, sizeof path, "%s/%s", dir, OWN[i]); if (access(path, F_OK)) SAY("somebody's own %s was deleted\n", OWN[i]); }
    folder_gone(dir);
    printf("all the same: %016llx\n", (unsigned long long)sum);
}

static void fuzz(uint32_t from, uint32_t times) {
    uint32_t refused = 0;
    uint64_t sum = 0;
    for (uint32_t i = from; i < times; i++) {
        Mem m;
        mem_open(&m);
        Lot l = {&m, 1000 + i, true};
        Mesh low = model(&m, 1 + i % 4, 4 + i % 5, 0.f), high = model(&m, 1 + i % 5, 6, 0.004f);
        for (uint32_t k = next(&l.r) % 6; k > 0; k--) {
            Mesh *x = next(&l.r) % 2 ? &low : &high;
            size_t c = next(&l.r) % x->corners.n, p = next(&l.r) % x->at.n;
            switch (next(&l.r) % 6) {
                case 0: x->at.p[p] = (V3){{(float)num(&l, 0.), 1e20f, 0.f}}; break;
                case 1: x->at.p[p].c[next(&l.r) % 3] = NAN; break;
                case 2: x->corners.p[c] = x->corners.p[c / 3 * 3]; break;
                case 3: x->corners.p[c] = (uint32_t)p; break;
                case 4: FILL(x->at, ((V3){{1.f, 2.f, 3.f}})); break;
                default: { Layer *a = mesh_layer(x, next(&l.r) % 2 ? "mat" : "close"); uint32_t *at = &a->data.u32.p[next(&l.r) % a->data.u32.n]; *at = next(&l.r) % 2 ? 7 : UINT32_MAX; }
            }
        }
        if (next(&l.r) % 4 == 0) {
            V2s uv = {0};
            for (size_t c = 0; c < low.corners.n; c++) { float u = next(&l.r) % 200 ? real(&l.r) : NAN, v = real(&l.r), far = next(&l.r) % 100 ? 1.f : 1e10f; PUSH(&m, uv, (V2){{u, v * far}}); }
            mesh_set(&m, &low, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv});
        }
        Sheet t = sheet(&l, 1 + next(&l.r) % 70);
        t.keep = next(&l.r) % 4 == 0;
        t.rough = next(&l.r) % 6 == 0;
        t.margin = next(&l.r) % 40;
        if (next(&l.r) % 8 == 0) t.mats.n = next(&l.r) % 2;
        const char *why = NULL;
        SheetKept *kept = sheet_kept_new(NULL);
        uint32_t files = next(&l.r) % 4;
        uint64_t one = painted(&low, i % 2 ? &high : NULL, files, &t, kept, 1, &why);
        refused += why != NULL;
        if (painted(&low, i % 2 ? &high : NULL, 1, &t, kept, 2, &why) == 0) SAY("nothing\n");
        sheet_kept_done(kept);
        sum = hashed(sum, &one, 8);
        Words three = {0};
        PUSH(&m, three, "Wood"); PUSH(&m, three, "Iron");
        one = shown(&m, &low, three, NULL, 2, i);
        sum = hashed(sum, &one, 8);
        uint32_t tile = 1 + next(&l.r) % 40;
        TileAsk ask = {"Tile", tile, num(&l, 0.5), t.mats.n ? t.mats.p[0].coats : (Coats){0}, GREEN_UNREAL, OUT_PNG};
        Maps a;
        sheet_tile(&m, &ask, &(SheetWith){.stuffs = &STUFFS, .threads = 2}, &a);
        Sheet s;
        t.shown = next(&l.r) % 3000;
        t.quick = next(&l.r) % 100;
        Words names = {0};
        PUSH(&m, names, "Wood");
        s = sheet_sized(&t, &low);
        sheet_small(&m, &t, &s);
        sheet_enough(&m, &t, &low, names, &s);
        // A painting's bytes, whatever they say.
        Bytes junk = {0};
        for (uint32_t k = next(&l.r) % 300; k > 0; k--) { uint8_t b = next(&l.r) % 3 ? 0 : (uint8_t)next(&l.r); PUSH(&m, junk, b); }
        Ids faces = {0};
        for (int k = 0; k < 16; k++) PUSH(&m, faces, 0);
        if (junk.n > 32) { memset(junk.p, 0, 32); junk.p[0] = 4; }
        paint_done(again_unpack(&(ShelfRead){junk.p, junk.n}, faces, 1));
        mem_close(&m);
    }
    if (from >= times) SAY("none to spoil\n");
    printf("%u spoilt, %u refused: %016llx\n", times - from, refused, (unsigned long long)sum);
}

typedef struct { SheetKept *kept; uint32_t i; uint64_t got[3]; } Racer;
static void *racing(void *of) {
    Racer *w = of;
    for (uint32_t k = 0; k < 3; k++) {
        Mem m;
        mem_open(&m);
        Lot l = {&m, 90 + (k + w->i) % 3, false};
        Mesh low = model(&m, 3, 8, 0.f), high = model(&m, 3, 12, 0.002f);
        Sheet t = sheet(&l, 64);
        w->got[(k + w->i) % 3] = painted(&low, &high, 3, &t, w->kept, 2, NULL);
        mem_close(&m);
    }
    return NULL;
}
static void race(uint32_t n) {
    char dir[64];
    Shelf shelf = {.dir = folder(dir), .worth = 0., .cap = SHELF_CAP};
    SheetKept *kept = sheet_kept_new(&shelf);
    pthread_t t[16];
    Racer r[16];
    n = n > 16 ? 16 : n;
    for (uint32_t i = 0; i < n; i++) { r[i] = (Racer){kept, i, {0}}; if (pthread_create(&t[i], NULL, racing, &r[i])) SAY("no thread\n"); }
    for (uint32_t i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (uint32_t i = 1; i < n; i++) if (memcmp(r[i].got, r[0].got, sizeof r[0].got)) SAY("threads side by side painted other pictures\n");
    sheet_kept_done(kept);
    folder_gone(dir);
    printf("%u threads: the same\n", n);
}
/// Numbers on a lattice and what lies between them, -1 to 1.
static float waves(float x, float y, uint32_t seed) {
    const float u = floorf(x), v = floorf(y), s = x - u, t = y - v, a = s * s * (3.f - 2.f * s), b = t * t * (3.f - 2.f * t);
    float at[4];
    for (uint32_t i = 0; i < 4; i++) { uint32_t h = ((uint32_t)u + (i & 1)) * 73856093u ^ ((uint32_t)v + (i >> 1)) * 19349663u ^ seed * 83492791u; h ^= h >> 13; h *= 1540483477u; h ^= h >> 15; at[i] = (float)(h % 2001) / 1000.f - 1.f; }
    return (at[0] * (1.f - a) + at[1] * a) * (1.f - b) + (at[2] * (1.f - a) + at[3] * a) * b;
}
/// Patches cut hard at one grain read as camouflage; the same with soft borders, with larger things in it, or a pattern of squares, do not.
static bool camouflage(void) {
    enum { SIDE = 512 };
    static uint8_t color[SIDE * SIDE * 3], kinds[SIDE * SIDE];
    bool bad = false;
    for (int which = 0; which < 5; which++) {
        for (size_t y = 0; y < SIDE; y++) for (size_t x = 0; x < SIDE; x++) {
            const float fine_ = waves((float)x / 14.f, (float)y / 14.f, 3), broad = waves((float)x / 150.f, (float)y / 150.f, 8), hard = fine_ > 0.f ? 1.f : 0.f;
            const float is = which == 0 ? hard : which == 1 ? withinf(fine_ + .5f, 0.f, 1.f) : which == 2 ? .25f * hard + withinf(broad * 2.5f + .5f, 0.f, 1.f) * .75f : which == 3 ? (float)((x / 12 + y / 12) % 2) : hard * .1f;
            for (size_t k = 0; k < 3; k++) color[(y * SIDE + x) * 3 + k] = (uint8_t)(60.f + 90.f * is);
            kinds[y * SIDE + x] = y < SIDE - 40 ? 1 : 0;
        }
        const size_t one = paint_camouflaged(color, kinds, 1, SIDE, 1), eight = paint_camouflaged(color, kinds, 1, SIDE, 8);
        if (one != eight || (one > 0) != (which == 0) || paint_camouflaged(color, kinds, 0, SIDE, 2)) { printf("camouflage: picture %d is said to have patches of %zu\n", which, one); bad = true; }
    }
    return bad;
}
/// What lies on the shelf in another's place is as good as nothing, whole as it is.
static void swapped(void) {
    char dir[] = "/tmp/art-paint-XXXXXX", path[200], name[2][500] = {{0}};
    Mem m;
    Wrong w;
    Bytes b = {0}, got;
    const ShelfKey two[2] = {shelf_key("one", 3), shelf_key("other", 5)};
    if (!mkdtemp(dir)) SAY("no folder\n");
    mem_open(&m);
    Shelf shelf = {.dir = dir, .worth = 0., .cap = SHELF_CAP};
    for (int i = 0; i < 2; i++) shelf_put(&shelf, "swap", &two[i], &(Bytes){(uint8_t *)(i ? "other" : "one"), i ? 5 : 3, 5});
    for (int i = 0; i < 2; i++) if (!shelf_get(&m, &shelf, "swap", &two[i], &got) || got.n != (i ? 5 : 3)) SAY("what was put there is not there\n");
    snprintf(path, sizeof path, "%s/swap", dir);
    DIR *d = opendir(path);
    size_t n = 0;
    for (struct dirent *e; d && (e = readdir(d));) if (e->d_name[0] != '.' && n < 2) snprintf(name[n++], sizeof name[0], "%s/%s", path, e->d_name);
    if (d) closedir(d);
    if (n != 2 || !file_load(&m, name[0], 1000, &b, &w) || !file_save(name[1], b.p, b.n, &w)) SAY("nothing to change places\n");
    n = 0;
    for (int i = 0; i < 2; i++) n += shelf_get(&m, &shelf, "swap", &two[i], &got);
    if (n != 1) SAY("another's file was read\n");
    for (int i = 0; i < 2; i++) unlink(name[i]);
    rmdir(path);
    rmdir(dir);
    mem_close(&m);
    puts("another's file is not read");
}
/// Of what was baked with a detailed model a hit lies on a face that is not there, or the number of a piece that is none, in a file whose sum is right.
static void astray(const char *path, uint32_t *r) {
    Mem m;
    Wrong w;
    Bytes b = {0};
    mem_open(&m);
    if (!file_load(&m, path, (size_t)1 << 30, &b, &w)) SAY("%s\n", w.why);
    b.n -= 32;
    ShelfRead at = {b.p + 8, b.n - 8};
    void *p;
    size_t n;
    // Where each lies: uv, flat, piece, said, tangent, faces; then whether it has hits, two numbers, its flaws and the hits.
    uint8_t *piece = NULL;
    for (int i = 0; i < 5; i++) {
        const size_t size = i < 2 ? sizeof(V2) : i == 3 ? sizeof(V4) : 4;
        p = NULL;
        n = 0;
        if (!shelf_next(&m, &at, size, &p, &n)) SAY("baked: list %d does not read\n", i);
        if (i == 2) { piece = b.p + (b.n - at.n) - n * size; at.p += sizeof(UvSaid); at.n -= sizeof(UvSaid); }
    }
    at.p += 12; at.n -= 12;
    if (!shelf_next(&m, &at, 1, &p, &n) || !at.n || at.n % sizeof(Under)) SAY("baked: no hits at its end\n");
    const uint32_t far = *r % 2 ? 0x7FFFFFF0u : 4000000000u;
    uint8_t *hits = b.p + (b.n - at.n);
    if (*r < 2) { for (size_t i = 0; i < at.n; i += sizeof(Under)) memcpy(hits + i + offsetof(Under, face), &far, 4); }
    else memcpy(piece, &far, 4);
    const ShelfKey tag = shelf_tag(b.p, b.n, path);
    bytes_put(&m, &b, tag.b, sizeof tag.b);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(b.p, 1, b.n, f) != b.n || fclose(f)) SAY("no file\n");
    mem_close(&m);
}
/// Which file it is: another one once it is written again.
static void file_is(const char *path, uint32_t *r) { struct stat s; if (stat(path, &s)) SAY("no file\n"); *r = (uint32_t)s.st_ino; }
/// What is baked and lies there wrong, with a right sum, is as if it were not there: with its pictures there still, and without them.
static void strayed(void) {
    char dir[64], path[80];
    Mem m;
    folder(dir);
    mem_open(&m);
    Lot l = {&m, 91, false};
    const Mesh low = model(&m, 3, 12, 0.f), high = model(&m, 4, 24, 0.002f);
    Sheet t = sheet(&l, 64);
    // Of one colour each, so that nothing of it is asked for again where its pictures lie there.
    t.over = (Coats){0};
    for (size_t i = 0; i < t.mats.n; i++) { Coats c = {0}; PUSH(&m, c, ((Coat){.color = {.is = PAINT_ONE, .one = d3(0.1, 0.2 * (double)i, 0.3)}})); t.mats.p[i].coats = c; }
    Shelf shelf = {.dir = dir, .worth = 0., .cap = SHELF_CAP};
    const uint64_t one = painted(&low, &high, 3, &t, NULL, 2, NULL);
    uint32_t file = 0;
    for (uint32_t k = 0; k < 6; k++) {
        for (int again = 0; again < 2; again++) {
            SheetKept *kept = sheet_kept_new(&shelf);
            if (painted(&low, &high, 3, &t, kept, 2, NULL) != one) SAY("baked, wrong in way %u: another picture\n", k);
            sheet_kept_done(kept);
            uint32_t now = 0, way = k / 2;
            snprintf(path, sizeof path, "%s/baked", dir); each_file(path, file_is, &now);
            // The first time of each round what lies there is well, and is read.
            if (!again && k && now != file) SAY("baked and well, and baked again\n");
            if (again && now == file) SAY("baked, wrong in way %u, and not baked again\n", k);
            file = now;
            if (!again) each_file(path, astray, &way);
            snprintf(path, sizeof path, "%s/maps", dir); each_file(path, gone, NULL);
            if (k % 2) { snprintf(path, sizeof path, "%s/painted", dir); each_file(path, gone, NULL); }
        }
    }
    folder_gone(dir);
    mem_close(&m);
    puts("what is baked and wrong is baked again");
}
int main(int n, char **a) {
    if (n > 1 && !strcmp(a[1], "all")) { if (camouflage()) return 1; all(); }
    else if (n > 1 && !strcmp(a[1], "pieces")) pieces();
    else if (n > 2 && !strcmp(a[1], "fuzz")) fuzz(n > 3 ? (uint32_t)atoi(a[3]) : 0, (uint32_t)atoi(a[2]));
    else if (n > 3 && !strcmp(a[1], "corded")) corded((uint32_t)atoi(a[2]), (uint32_t)atoi(a[3]));
    else if (n > 2 && !strcmp(a[1], "race")) race((uint32_t)atoi(a[2]));
    else if (n > 1 && !strcmp(a[1], "swapped")) { swapped(); strayed(); }
    else SAY("all, pieces, fuzz <n> [from], race <n>, corded <from> <to> or swapped\n");
    return 0;
}
