// The picture maker by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test true           a few whole pictures: on one thread and on eight the same, and a white room gives back the light it got
//   test scenes <n>     n made-up scenes, some with points that are no numbers, faces of no size and places far out, drawn small
//   test exr <n>        n .exr files spoilt at random: each refused, or read whole
//   test hdr <n>        the same of .hdr
//   test air <n>        n moods: haze, motes, halos, what is far behind, a grade
//   test sky <n>        n skies with weather, of every kind: made ready, all round, as an eye has them, and written as a file
//   test hair <n>       n lots of hair, strands and strips, some with points that are no numbers, in a picture
//   test cover <n>      n covers on things, laid from outside and along, in pictures
//   test rest <n>       n things put down, and what stands beside a body, and times told by several threads
//   test looks          what each was once wrong at to look at, measured: dust like lamps, haze that is none, a sun through a shut sky
//   test tight <n>    n pictures held in less room: every pixel as it was; and a scene that lets go of each mesh once it was taken in is the same scene
//   test blank <n>      n made-up scenes, their empty parts left out and traced after all: the same films
//   test tidy <n>       n made-up films cleaned pixel by pixel, eight at once and sixteen at once: the same bits
//   test race <n>       n threads at once, each with a picture of its own on two more
// run: true
// run: scenes 60
// run: exr 3000
// run: hdr 6000
// run: air 60
// run: sky 20
// run: hair 24
// run: cover 40
// run: rest 200
// run: fires 300
// run: looks
// run: tight 120
// run: blank 40
// run: tidy 24
// threads: cover 6
// threads: rest 20
// threads: hair 6
// threads: sky 10
// threads: race 3
// threads: scenes 6
// threads: tidy 6
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "render/aloft.h"
#include "render/beside.h"
#include "render/blank.h"
#include "render/cover.h"
#include "render/exr.h"
#include "render/far.h"
#include "render/flame.h"
#include "render/hair.h"
#include "render/rest.h"
#include "render/tidy.h"
#include "render/took.h"
#include "render/mood.h"
#include "render/pool.h"
#include "render/sky.h"
#include "render/volume_in.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static V3 some(uint32_t *s, float size) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = (real(s) - .5f) * size; return p; }
static V3 part(uint32_t *s) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = real(s); return p; }

/// All that came out, as one number: the same from both compilers and on any number of threads. A NaN is a NaN, whichever.
typedef struct { uint64_t h; } Sum;
static void take(Sum *s, uint64_t x) { s->h = (s->h ^ x) * 0x100000001B3u; s->h ^= s->h >> 29; }
static void take_f(Sum *s, float x) { uint32_t b = 1; if (x == x) memcpy(&b, &x, 4); take(s, b); }
static void take_v(Sum *s, V3 v) { for (int k = 0; k < 3; k++) take_f(s, v.c[k]); }

static SceneTables tables;
static Rgba pixels[64];
static Picture picture = {.wide = 8, .high = 8, .px = pixels};

static Mesh ball(Mem *m, uint32_t n, float r, bool open) {
    V3s at = {0};
    Tris t = {0};
    for (uint32_t y = 0; y <= n; y++) for (uint32_t x = 0; x < n; x++) {
        float a = (float)x / (float)n * TAU_F, b = (float)y / (float)n * PI_F;
        PUSH(m, at, v3(r * cosf(a) * sinf(b), r * sinf(a) * sinf(b), r * cosf(b)));
    }
    for (uint32_t y = open; y < n; y++) for (uint32_t x = 0; x < n; x++) {
        uint32_t a = y * n + x, b = y * n + (x + 1) % n;
        PUSH(m, t, ((Tri){{a, a + n, b}})); PUSH(m, t, ((Tri){{b, a + n, b + n}}));
    }
    return mesh_of_tris(m, at, t);
}
static Mesh slab(Mem *m, float r, float z) {
    V3s at = {0};
    Tris t = {0};
    PUSH(m, at, v3(-r, -r, z)); PUSH(m, at, v3(r, -r, z)); PUSH(m, at, v3(r, r, z)); PUSH(m, at, v3(-r, r, z));
    PUSH(m, t, ((Tri){{0, 1, 2}})); PUSH(m, t, ((Tri){{0, 2, 3}}));
    return mesh_of_tris(m, at, t);
}
static void dress(Mem *mem, Mesh *m, uint32_t mats, uint32_t *s) {
    Data uv = {.kind = OF_V2}, normal = {.kind = OF_V3}, colour = {.kind = OF_RGBA8}, mat = {.kind = OF_U32};
    memset(&uv.v2, 0, sizeof uv.v2); memset(&normal.v3, 0, sizeof normal.v3); memset(&colour.rgba, 0, sizeof colour.rgba); memset(&mat.u32, 0, sizeof mat.u32);
    for (size_t c = 0; c < m->corners.n; c++) {
        V3 p = AT(m->at, AT(m->corners, c));
        PUSH(mem, uv.v2, ((V2){{p.c[0] * 2.f, p.c[2]}})); PUSH(mem, normal.v3, unit(p));
        uint8_t red = (uint8_t)next(s), green = (uint8_t)next(s);
        PUSH(mem, colour.rgba, ((Rgba){{red, green, 200, (uint8_t)(c % 3 ? 255 : 90)}}));
    }
    for (size_t f = 0; f < faces_of(m); f++) PUSH(mem, mat.u32, (uint32_t)(f % mats));
    if (next(s) % 3) mesh_set(mem, m, "uv", BY_CORNER, &uv);
    if (next(s) % 3) mesh_set(mem, m, "normal", BY_CORNER, &normal);
    if (next(s) % 2) mesh_set(mem, m, "color", BY_CORNER, &colour);
    mesh_set(mem, m, "mat", BY_FACE, &mat);
}
static Material stuff(Mem *m, uint32_t kind, uint32_t *s) {
    Material a = material_plain();
    a.name = kind == 9 ? "flame" : "stuff"; a.color = part(s); a.rough = real(s);
    switch (kind % 10) {
        case 1: a.metal = 1.f; a.rough = 0.f; break;
        case 2: a.glass = 1.f; a.rough = 0.f; a.absorb = part(s); break;
        case 3: a.glass = 1.f; a.rough = .3f; material_ready(m, &a, 2); break;
        case 4: a.glass = 1.f; a.thin = true; break;
        case 5: a.emit = mul(part(s), 5.f); break;
        case 6: a.soft = .05f; break;
        case 7: a.holes = HOLES_BLEND; a.alpha = .5f; a.over = .5f; break;
        case 8: a.holes = HOLES_CUT; a.cut = .5f; a.color_map = material_laid(&picture, 3.f); a.normal_map = a.orm_map = a.color_map; a.bump = 1.f; break;
        case 9: a.emit = mul(part(s), 20.f); a.emit_map = material_laid(&picture, 1.f); break;
        default: a.coat = 1.f; a.sheen = part(s); break;
    }
    return a;
}

LIST(Mesh, Meshes);
/// A mesh that is let go of is written over, so whatever still looks at it draws another picture. Each goes once.
static bool lets_go;
static _Thread_local size_t went;
static void spoil(void *of, const Mesh *m) {
    (void)of;
    if (!m) return;
    went++;
    memset(m->at.p, 255, m->at.n * sizeof *m->at.p);
    memset(m->corners.p, 255, m->corners.n * sizeof *m->corners.p);
    for (size_t l = 0; l < m->layers.n; l++) memset(m->layers.p[l].data.u32.p, 255, data_len(&m->layers.p[l].data));
}
typedef struct { RenderScene scene; World world; Eye eye; Shot shot; V3 mid; } Set;
/// `odd`: with what no recipe makes. `s` says all of it.
static void set(Mem *m, Set *o, uint32_t *s, bool odd, unsigned threads) {
    Things things = {0}, later = {0};
    Lamps lights = {0};
    uint32_t n = 2 + next(s) % 4;
    bool moves = next(s) % 3 == 0;
    Meshes made = {0};
    SIZED(m, made, n);
    Mesh *all = made.p;
    for (uint32_t i = 0; i < n; i++) {
        // One number by luck a line: the order in which a call's own are worked out is each compiler's.
        uint32_t fine = 4 + next(s) % 9;
        float size_ = .2f + .4f * real(s);
        bool open = next(s) % 2;
        all[i] = i ? ball(m, fine, size_, open) : slab(m, 3.f, -.6f);
        Materials mats = {0};
        uint32_t many = 1 + next(s) % 3;
        for (uint32_t k = 0; k < many; k++) { uint32_t kind = i ? next(s) : 0; Material a = stuff(m, kind, s); PUSH(m, mats, a); }
        dress(m, &all[i], many, s);
        if (odd) for (int k = 0; k < 3; k++) {
            static const float bad[6] = {NAN, INFINITY, -INFINITY, 1e30f, -1e-38f, 0.f};
            size_t at = next(s) % all[i].at.n, axis = next(s) % 3;
            AT(all[i].at, at).c[axis] = bad[next(s) % 6];
        }
        Thing t = {.mesh = &all[i], .mats = mats, .seen = next(s) % 5 != 0, .subject = i > 0};
        V3 at = i ? some(s, 1.6f) : v3(0.f, 0.f, 0.f);
        for (int r = 0; r < 3; r++) { t.xf.m[r][r] = 1.; t.xf.m[r][3] = (double)at.c[r]; }
        if (i == 2) for (int k = 0; k < 5; k++) { Twin w = {.tint = {{255, 200, (uint8_t)(k * 50), 255}}}; V3 p = some(s, 2.f); for (int r = 0; r < 3; r++) { w.xf.m[r][r] = .4f; w.xf.m[r][3] = p.c[r]; } PUSH(m, t.many, w); }
        PUSH(m, things, t);
        if (i == 1) t.xf.m[0][3] += .2;
        PUSH(m, later, t);
    }
    float size[2] = {.5f, .8f};
    PUSH(m, lights, light_area(v3(1.f, -2.f, 2.f), v3(0.f, 0.f, 0.f), size, next(s) % 2, v3(60.f, 50.f, 40.f)));
    if (next(s) % 2) PUSH(m, lights, light_spot(v3(-2.f, -1.f, 2.f), v3(0.f, 0.f, 0.f), .05f, 40.f, .5f, v3(90.f, 90.f, 90.f)));
    if (next(s) % 2) PUSH(m, lights, light_sun(some(s, 1.f), 1.f, v3(1.f, 1.f, 1.f)));
    if (next(s) % 2) PUSH(m, lights, light_ball(some(s, 3.f), .1f, v3(9.f, 9.f, 9.f)));
    Lamps cast = scene_cast(m, &tables, things, 8);
    for (size_t i = 0; i < cast.n; i++) PUSH(m, lights, AT(cast, i));
    Sky sky = {.top = v3(.2f, .4f, .9f), .horizon = v3(.8f, .8f, .8f), .ground = v3(.1f, .1f, .1f), .fall = .5f};
    PUSH(m, sky.windows, ((Window){unit(some(s, 1.f)), 5.f, 20.f, v3(4.f, 4.f, 3.f)}));
    o->world = next(s) % 2 ? world_sky(m, &sky) : world_even(m, part(s));
    Moments moments = {0};
    PUSH(m, moments, things);
    if (moves) { PUSH(m, moments, things); PUSH(m, moments, later); }
    Catch floor = {next(s) % 2, -.7f, .3f};
    went = 0;
    o->scene = scene_over(m, &tables, moments, .001f, lights, &o->world, floor, threads, lets_go ? (SceneOver){spoil, NULL} : (SceneOver){0});
    if (went != (lets_go && !moves ? n : 0)) give_up("a mesh is let go of once, and none of what moves");
    View v = eye_view();
    v.turn = real(s) * 360.f; v.tilt = real(s) * 60.f; v.fstop = (MaybeF){next(s) % 2, 1.4f};
    V3 box[2] = {v3(-1.f, -1.f, -.6f), v3(1.f, 1.f, 1.f)};
    uint32_t px[2];
    for (int k = 0; k < 2; k++) px[k] = 8 + next(s) % 20;
    o->mid = v3(0.f, 0.f, .2f);
    o->eye = eye_fit(&v, px, box, 2, o->mid, 1.3f);
    eye_pixels(&o->eye, px[0], o->scene.pixel);
    uint32_t by[6];
    for (int k = 0; k < 6; k++) by[k] = next(s);
    o->shot = (Shot){.size = {px[0], px[1]}, .samples = 6 + by[0] % 20, .noise = .03f, .seed = by[1], .rules = {.depth = 1 + by[2] % 9, .caustics = by[3] % 3 == 0, .clamp = 6.f, .world = by[4] % 2, .behind = {{.4f, .4f, .4f}}}, .quick = by[5] % 3 == 1, .exposure = 1.f, .clean = by[5] % 4 != 0};
}
/// All that is made of a scene, as one number.
static uint64_t drawn(uint32_t seed, bool odd, unsigned threads) {
    Mem mem, *m = &mem;
    mem_open(m);
    uint32_t s = seed;
    Set o;
    set(m, &o, &s, odd, threads);
    Sum sum = {seed};
    if (seed % 2) pool_fill(m, &o.scene, &o.eye, &o.shot, o.mid, 1.3f, threads);
    Film f = shoot_bands(m, &o.scene, &o.eye, &o.shot, true, 8, NULL, threads);
    float long_ = (float)o.shot.size[0];
    shoot_bloom(&f, .1f, 1.f, long_, threads);
    meter_even(&f, .4f, 1.f, long_, threads);
    MeterLook look = meter_look(m, &f, 1.f, .7f);
    take_f(&sum, look.stops); take_f(&sum, look.hold);
    for (size_t i = 0; i < f.light.n; i++) { take_v(&sum, AT(f.light, i)); take_f(&sum, AT(f.clear, i)); take_v(&sum, AT(f.glow, i)); }
    Print p = print_of(m, &f, (Tone)(seed % 4), 1.f, NULL, .5f, threads);
    p = print_smaller(m, &p, 1 + p.size[0] / 2, 1 + p.size[1] / 3, threads);
    Bytes b = print_png(m, &p, seed % 3 == 0, seed % 5 == 0, threads);
    for (size_t i = 0; i < b.n; i++) take(&sum, AT(b, i));
    float span[2] = {.5f, 5.f};
    RenderRelief r = sprite_of(m, &o.scene, &o.eye, o.shot.size, 3, span, threads);
    for (size_t i = 0; i < r.depth.px.n; i++) for (int k = 0; k < 4; k++) { take_f(&sum, AT(r.depth.px, i).c[k]); take_f(&sum, AT(r.normal.px, i).c[k]); }
    mem_close(m);
    return sum.h;
}

/// A tile held in less room is read as it was, near and far off.
static void tight_tile(uint32_t seed, size_t side) {
    Mem mem, *m = &mem;
    mem_open(m);
    uint32_t s = seed;
    Picture p[3];
    for (int j = 0; j < 3; j++) {
        Rgbas px = {0};
        SIZED(m, px, side * side);
        for (size_t q = 0; q < side * side; q++) { const uint32_t x = next(&s), y = (uint32_t)(q / side); px.p[q] = (Rgba){{(uint8_t)(x % 9 + y / 5), (uint8_t)(x / 9 % 7 + y / 5), (uint8_t)(x / 63 % 5), (uint8_t)(q / 7)}}; }
        p[j] = (Picture){.wide = side, .high = side, .px = px.p};
    }
    const Tile *raw = laid_tile(m, &p[0], &p[1], &p[2], seed % 2, 3);
    Tile *is = laid_tile(m, &p[0], &p[1], &p[2], seed % 2, 3);
    laid_tight(m, is, 4);
    if (laid_bytes(is) * 3 > laid_bytes(raw) * 2) give_up("a tile held in less room takes as much");
    for (int i = 0; i < 20000; i++) {
        const V3 at = some(&s, 5.f);
        const float foot = exp2f(-14.f * real(&s));
        const TileAt a = laid_at(raw, at.c[0], at.c[1], foot), b = laid_at(is, at.c[0], at.c[1], foot);
        if (memcmp(&a, &b, sizeof a)) give_up("a tile held in less room is another one");
    }
    const GpuTile a = laid_tile_told(m, raw), b = laid_tile_told(m, is);
    for (size_t l = 0; l < a.levels; l++) if (memcmp(a.px[l], b.px[l], a.side[l] * a.side[l] * 8)) give_up("the card is told of another tile");
    mem_close(m);
}
/// Pictures of every kind there is: one colour, chance, a slope, grey, a few colours, chance in one channel; of odd sizes too.
static uint64_t tight(uint32_t many) {
    Sum sum = {3};
    size_t held = 0;
    for (uint32_t i = 0; i < many; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        uint32_t s = i * 7 + 1;
        const size_t wide = 1 + next(&s) % 300, high = i % 5 ? 1 + next(&s) % 300 : 70000 / wide;
        Rgbas px = {0};
        const uint32_t flat_ = next(&s);
        for (size_t y = 0; y < high; y++) for (size_t x = 0; x < wide; x++) {
            uint32_t v = flat_;
            switch (i % 6) {
                case 1: v = next(&s); v ^= next(&s) << 13; break;
                case 2: v = (uint32_t)(x + y * 3) & 255; v |= (255 - v) << 8 | (uint32_t)(x / 9) << 16; break;
                case 3: v = next(&s) & 255; v |= v << 8 | v << 16 | 255u << 24; break;
                case 4: v = (uint32_t)(x / 5 + y / 7) % 3 * 0x55000fu; break;
                case 5: v ^= next(&s) & 255u << (i / 6 % 4 * 8); break;
                default: break;
            }
            PUSH(m, px, ((Rgba){{(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}}));
        }
        const Picture raw = {.wide = wide, .high = high, .px = px.p};
        Picture is = raw;
        const bool less = picture_tight(m, &raw, 1 + i % 4, &is);
        take(&sum, less);
        if (less) {
            held++;
            if (is.px || picture_bytes(&is) >= picture_bytes(&raw)) give_up("a picture held in less room takes more");
            const Rgba *whole_ = picture_whole(m, &is);
            for (size_t y = 0; y < high; y++) for (size_t x = 0; x < wide; x++) {
                const Rgba a = px.p[y * wide + x], b = picture_dot(&is, x, y);
                if (memcmp(&a, &b, 4) || memcmp(&a, &whole_[y * wide + x], 4)) give_up("a pixel of a picture held in less room is another");
            }
        } else if (picture_whole(m, &is) != px.p || (i % 6 == 0 && wide * high >= 1 << 15)) give_up("one colour takes as much as many");
        mem_close(m);
    }
    if (many > 20 && held * 4 < many) give_up("hardly any is held in less room");
    tight_tile(1, 512);
    tight_tile(2, 777);
    for (uint32_t i = 0; i < 16; i++) {
        lets_go = false;
        const uint64_t stays = drawn(i, false, 2);
        lets_go = true;
        if (drawn(i, false, 2) != stays) give_up("a scene still looks at a mesh it let go of");
    }
    lets_go = false;
    return sum.h;
}
/// A white thing in a white world is not seen: no light is made and none is lost.
static void furnace(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    Mesh b = ball(m, 24, 1.f, false);
    Materials mats = {0};
    Material a = material_plain();
    a.color = v3(1.f, 1.f, 1.f); a.rough = 1.f; a.shine = 0.f;
    PUSH(m, mats, a);
    Things things = {0};
    Thing t = {.mesh = &b, .mats = mats, .seen = true, .subject = true};
    for (int r = 0; r < 3; r++) t.xf.m[r][r] = 1.;
    PUSH(m, things, t);
    Moments one = {0};
    PUSH(m, one, things);
    World w = world_even(m, v3(1.f, 1.f, 1.f));
    RenderScene s = scene_new(m, &tables, one, 0.f, (Lamps){0}, &w, (Catch){0}, 2);
    View v = eye_view();
    uint32_t px[2] = {16, 16};
    Eye eye = eye_fit(&v, px, b.at.p, b.at.n, v3(0.f, 0.f, 0.f), 1.f);
    Shot shot = {.size = {16, 16}, .samples = 64, .rules = {.depth = 64, .clamp = 1e6f, .world = true}, .exposure = 1.f};
    Film f = shoot_film(m, &s, &eye, &shot, NULL, 2);
    for (size_t i = 0; i < f.light.n; i++) if (!(fabsf(AT(f.light, i).c[1] - 1.f) < .05f)) give_up("a white thing is seen in a white world");
    mem_close(m);
}

/// One tile of 8192 by 8192, whose bytes would be gigabytes: refused by its head, before any of it is unpacked.
static void one_large_tile(void) {
    static const char head[] = "\x76\x2f\x31\x01\x02\x02\0\0" "channels\0chlist\0\x13\0\0\0" "Y\0\x01\0\0\0\0\0\0\0\x01\0\0\0\x01\0\0\0\0" "compression\0compression\0\x01\0\0\0\x03"
        "dataWindow\0box2i\0\x10\0\0\0\0\0\0\0\0\0\0\0\xff\x1f\0\0\xff\x1f\0\0" "tiles\0tiledesc\0\x09\0\0\0\0\x20\0\0\0\x20\0\0\0" "\0" "\0\0\0\0\0\0\0\0";
    Mem m;
    mem_open(&m);
    World out;
    Wrong w = {{0}};
    if (world_read(&m, head, sizeof head - 1, &out, &w) || !strstr(w.why, "in pieces of 8192 by 8192")) give_up(w.why[0] ? w.why : "a tile of 8192 by 8192 was read");
    mem_close(&m);
}
static uint64_t spoilt(uint32_t many, bool exr) {
    static const char *const names[9] = {"mips32", "none16", "piz16", "piz32", "pxr2432", "rle16", "tiled16", "zip16", "zips32"};
    Mem files, *m = &files;
    mem_open(m);
    if (exr) one_large_tile();
    Bytes whole_[9] = {0};
    Wrong w;
    uint32_t s = 9, n = exr ? 9 : 2, read = 0;
    for (uint32_t i = 0; i < n; i++) {
        char path[64];
        snprintf(path, sizeof path, "../tests/exr/%s.exr", names[i]);
        if (exr) { if (!file_load(m, path, 1 << 20, &whole_[i], &w)) give_up(w.why); continue; }
        // A .hdr sixteen across, the first as it is and the second by runs.
        static const char head[] = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 6 +X 16\n";
        bytes_put(m, &whole_[i], head, sizeof head - 1);
        for (int y = 0; y < 6; y++) {
            if (i) { const uint8_t row[4] = {2, 2, 0, 16}; bytes_put(m, &whole_[i], row, 4); for (int k = 0; k < 4; k++) { const uint8_t run[2] = {128 + 10, (uint8_t)(120 + k)}, lone[7] = {6, 1, 2, 3, 128, 129, 130}; bytes_put(m, &whole_[i], run, 2); bytes_put(m, &whole_[i], lone, 7); } }
            else for (int x = 0; x < 64; x++) { uint8_t b = (uint8_t)(next(&s) % 140); bytes_put(m, &whole_[i], &b, 1); }
        }
    }
    Sum sum = {1};
    for (uint32_t i = 0; i < many; i++) {
        Mem one, *o = &one;
        mem_open(o);
        const Bytes *of = &whole_[i % n];
        // In memory just as long as it is, so that a look past its end is seen.
        size_t len_ = i >= n && next(&s) % 3 == 0 ? next(&s) % of->n : of->n;
        uint8_t *b = malloc(len_ ? len_ : 1);
        if (!b) give_up("out of memory");
        copy(b, of->p, len_);
        if (i >= n && len_) for (uint32_t k = next(&s) % 5; k > 0; k--) { size_t in = next(&s) % 2 || len_ < 400 ? len_ : 400, at = next(&s) % in; b[at] = (uint8_t)next(&s); }
        World out;
        bool is = world_read(o, b, len_, &out, &w);
        if (i < n && !is) give_up(w.why);
        if (is) { read++; take_v(&sum, world_see(&out, unit(some(&s, 1.f)))); take(&sum, out.px.n); for (size_t k = 0; k < out.px.n; k++) take_v(&sum, AT(out.px, k)); } else for (const char *c = w.why; *c; c++) take(&sum, (uint8_t)*c);
        free(b);
        mem_close(o);
    }
    mem_close(m);
    printf("%u read, %u refused; ", read, many - read);
    return sum.h;
}

static bool sees(const void *of, const Hangs *h, Mote *out) { (void)of; *out = (Mote){.8f, h->to}; return h->which % 4 != 0; }
static uint64_t airs(uint32_t many) {
    Sum sum = {2};
    for (uint32_t i = 0; i < many; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        uint32_t s = i;
        static const char *const kinds[5] = {"embers", "sparks", "dust", "ash", "snow"}, *const behinds[4] = {"glow", "clouds", "cavern", "hall"}, *const halos[3] = {"ring", "double", "rays"};
        View v = eye_view();
        V3 box[2] = {v3(-1.f, -1.f, -1.f), v3(1.f, 1.f, 1.f)};
        uint32_t px[2] = {40, 30};
        Eye eye = eye_fit(&v, px, box, 2, v3(0.f, 0.f, 0.f), 1.5f);
        HazeAsk h = {.much = real(&s)};
        h.color = part(&s);
        Haze haze;
        if (!mood_thin(m, &h, i % 2 ? &h : NULL, v3(0.f, 0.f, 0.f), 1.f, -1.f, &eye, &haze)) give_up("no haze where some is asked for");
        take_f(&sum, haze.turned);
        Film f = {.size = {40, 30}};
        SIZED(m, f.light, 1200); SIZED(m, f.clear, 1200); SIZED(m, f.shade, 1200); SIZED(m, f.subject, 1200);
        for (size_t k = 0; k < 1200; k++) { f.light.p[k] = part(&s); f.clear.p[k] = f.subject.p[k] = real(&s); f.shade.p[k] = (V2){{.5f, 1.f}}; }
        float on[2] = {.5f, .4f}, whole_[2] = {40.f, 30.f}, all[4] = {0.f, 0.f, 1.f, 1.f};
        Behind b = {.mood = behinds[i % 4], .color = part(&s), .power = 1.f, .seed = i};
        mood_under(&b, &f, on, whole_, all, 1 + i % 3);
        MotesAsk q = {.kind = kinds[i % 5], .many = 300, .size = 2.f, .glow = 1.f, .blur = 1.f, .seed = i};
        if (i % 3 == 0) PUSH(m, q.fires, ((MoodFire){some(&s, 1.f), .5f}));
        take(&sum, mood_asks(m, &q, f.size, &eye, all, 1.5f, real(&s), 0.f).n);
        mood_over(&q, &f, sees, NULL, &eye, all, 1.5f, real(&s) * 9.f, i % 2 ? .04f : 0.f, 1 + i % 3);
        for (size_t k = 0; k < 1200; k++) take_v(&sum, f.light.p[k]);
        HaloAsk ring = {.width = 1.f, .color = part(&s), .power = 1.f, .style = halos[i % 3]};
        Material mat;
        Mesh halo = mood_halo(m, &ring, some(&s, 1.f), .3f, &mat);
        if (mesh_wrong(&halo)) give_up(mesh_wrong(&halo));
        for (size_t k = 0; k < halo.at.n; k++) take_v(&sum, halo.at.p[k]);
        Print p = print_of(m, &f, TONE_AGX, 1.f, &(V3){{.1f, .1f, .1f}}, 0.f, 2);
        Grade g = GRADE_OPEN;
        mood_finish(&p, &g, .5f, whole_, all, 2);
        for (size_t k = 0; k < p.px.n; k++) take_f(&sum, p.px.p[k].c[i % 4]);
        mem_close(m);
    }
    return sum.h;
}

static bool seen_plate(const void *of, V3 d, V3 *out) { return sky_plate_see(of, d, out); }
static uint64_t weathers(uint32_t many) {
    static const char *const kinds[10] = {"fair", "cumulus", "towering", "dawn", "dusk", "torn", "overcast", "storm", "clear", "night"};
    Mem all, *a = &all;
    mem_open(a);
    SkyGrain grain;
    sky_grain(a, 3, &grain);
    Sum sum = {3};
    for (uint32_t i = 0; i < many; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        uint32_t s = i + 5;
        SkyAsk q = {.kind = kinds[i % 10], .seed = i, .size = 1.f, .wind = 65.f, .power = 1.f, .hazy = real(&s) * 2.f};
        q.sun[0] = real(&s) * 360.f - 180.f; q.sun[1] = real(&s) * 100.f - 10.f; q.clouds = i % 3 ? real(&s) : 1.f; q.stars = real(&s); q.ranges = i % 2 ? real(&s) * 3.f : 0.f;
        Weather w;
        sky_weather(m, &q, &grain, 1 + i % 3, &w);
        View v = eye_view();
        v.tilt = -15.f; v.lens = 24.f;
        V3 box[2] = {v3(-1.f, -1.f, -1.f), v3(1.f, 1.f, 1.f)};
        uint32_t px[2] = {24, 16};
        Eye eye = eye_fit(&v, px, box, 2, v3(0.f, 0.f, 0.f), 1.5f);
        Plate p = sky_plate(m, &w, &eye, px, 2);
        for (size_t k = 0; k < p.px.n; k++) take_v(&sum, p.px.p[k]);
        for (int k = 0; k < 50; k++) { V3 c = {0}; if (sky_plate_see(&p, some(&s, 2.f), &c)) take_v(&sum, c); }
        take_v(&sum, sky_light(&w).glow);
        // A thing in its air, seen far off.
        static const char *const airs_[5] = {"clear", "soft", "misty", "valley", "sea"};
        AirAsk air = {0};
        if (!sky_air(airs_[i % 5], &air)) give_up("an air that is not there");
        Set o;
        uint32_t s2 = i;
        set(m, &o, &s2, i % 4 == 3, 2);
        Spray spray = {some(&s, 2.f), .5f + real(&s), real(&s)};
        float span[2] = {.5f, 40.f};
        FarAir far;
        far_new(m, &o.scene, &w, &air, &o.eye, o.shot.size, -1.f, span, .3f, &spray, i % 2, 1 + i % 4, &far);
        JsonOut told = json_out(m, false);
        w.ask.aired = i % 3 > 0; w.ask.air = air;
        aloft_told(&w, -1.f, (float[2]){.7f, .3f}, &told);
        Bytes round_ = {0};
        aloft_picture(m, &w, 16, 1 + i % 3, &round_);
        take(&sum, told.to.n + round_.n);
        SceneWide wide = {&far, far_along};
        ScenePlate plate = {&p, seen_plate};
        o.scene.wide = &wide; o.scene.plate = &plate; o.shot.rules.world = true;
        Film f = shoot_film(m, &o.scene, &o.eye, &o.shot, NULL, 2);
        for (size_t k = 0; k < f.light.n; k++) take_v(&sum, f.light.p[k]);
        World all_ = sky_world(m, &w, 16, 2);
        take_v(&sum, world_see(&all_, unit(some(&s, 1.f))));
        V3s round = sky_round(m, &w, 16, true, 2);
        round.p[next(&s) % round.n].c[1] = NAN; round.p[next(&s) % round.n].c[0] = INFINITY;
        Bytes b = sky_hdr(m, 16, 8, &round);
        for (size_t k = 0; k < b.n; k++) take(&sum, b.p[k]);
        mem_close(m);
    }
    mem_close(a);
    return sum.h;
}

static uint64_t hairs(uint32_t many) {
    Sum sum = {4};
    for (uint32_t i = 0; i < many; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        uint32_t s = i + 40;
        Tress t[2] = {0};
        size_t n = i % 6 == 5 ? 0 : 1 + i % 2;
        for (size_t k = 0; k < n; k++) {
            t[k].points = 2 + next(&s) % 14; t[k].look = HAIR_PLAIN; t[k].seed = i; t[k].thin = real(&s);
            t[k].look.gray = real(&s) * .3f; t[k].look.streak = (MaybeV3){i % 3 == 0, part(&s)}; t[k].look.streaks = .3f; t[k].look.glow = (MaybeV3){i % 7 == 0, part(&s)}; t[k].look.glows = 1.f; t[k].look.banded = i % 4 ? 0.f : .7f;
            for (uint32_t j = 0, all = i % 8 == 7 ? 1 : 60 + next(&s) % 900; j < all; j++) {
                V3 at = some(&s, .1f), way = some(&s, .02f);
                for (size_t q = 0; q < t[k].points; q++) PUSH(m, t[k].at, add(at, v3(way.c[0] * (float)q, way.c[1] * (float)q + .002f * sinf((float)q), -.004f * (float)q)));
                PUSH(m, t[k].wide, 2e-4f); PUSH(m, t[k].which, j); PUSH(m, t[k].lock, j / 9);
            }
            if (i % 5 == 1) { t[k].at.p[0].c[1] = NAN; t[k].at.p[t[k].at.n - 1].c[2] = INFINITY; t[k].at.p[t[k].at.n - 1].c[2] = 0.f; }
        }
        Mesh card = ball(m, 7, .05f, true);
        Materials mats = {0};
        for (int k = 0; k < 2; k++) { Material a = stuff(m, 8, &s); a.hair = k == 0; a.strips = (Strips){200.f, 1.f, 0.f, .2f, HAIR_NONE}; PUSH(m, mats, a); }
        dress(m, &card, 2, &s);
        Mesh combed = card;
        hair_combed(m, &card, mats.p, mats.n, &combed);
        Sheaf sheaf = {.mesh = &combed, .xf = xf_none(), .mats = mats};
        Hair h;
        if (!hair_new(m, &tables, t, n, &sheaf, i % 2 || !n, i % 9 == 8, 1 + i % 4, &h)) give_up("no hair where some is said");
        SceneHair hooks = hair_hooks(&h);
        Things things = {0};
        Thing one = {.mesh = &combed, .mats = mats, .xf = xf_none(), .seen = true, .subject = true};
        PUSH(m, things, one);
        Moments moments = {0};
        PUSH(m, moments, things);
        World w = world_even(m, v3(1.f, 1.f, 1.f));
        Lamps lights = {0};
        PUSH(m, lights, light_ball(v3(.3f, -.4f, .3f), .05f, v3(3.f, 3.f, 3.f)));
        RenderScene scene = scene_new(m, &tables, moments, 0.f, lights, &w, (Catch){0}, 2);
        scene.hair = &hooks;
        hair_name(&h, scene.mats.p, scene.mats.n);
        V3 box[2] = {v3(-.08f, -.08f, -.08f), v3(.08f, .08f, .08f)};
        uint32_t px[2] = {20, 20};
        View v = eye_view();
        Eye eye = eye_fit(&v, px, box, 2, v3(0.f, 0.f, 0.f), .14f);
        Shot shot = {.size = {20, 20}, .samples = 6, .seed = i, .rules = {.depth = 5, .clamp = 6.f, .world = true}, .exposure = 1.f, .clean = i % 2};
        Film f = shoot_develop(m, &scene, &eye, &shot, true, NULL, 1 + i % 3);
        for (size_t k = 0; k < f.light.n; k++) take_v(&sum, f.light.p[k]);
        mem_close(m);
    }
    return sum.h;
}

static uint64_t covers(uint32_t many) {
    Sum sum = {5};
    for (uint32_t i = 0; i < many; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        uint32_t s = i + 90;
        RCover of = {.along = i % 3 == 1, .bands = i % 2 ? .5 : 0., .band = 2., .streaks = i % 4 ? .6 : 0., .stain = {{.2, .1, .1}}, .uneven = .5, .wear = .5, .dirt = .5, .wet = {i % 5 == 0, 0.}, .rain = {i % 2 == 0, 1.}, .seed = i};
        size_t n = 1 + i % 4;
        const Tile *tiles[4];
        for (size_t k = 0; k < n; k++) {
            // One draw of luck at a time: in what order several in one list are made is the compiler's own.
            double low = (double)real(&s), high = (double)real(&s);
            RCoat c = {.metres = 1., .up = {{low, high}}, .height = {k == 2, {{1., -1.}}}, .share = k == 1 ? .5 : 1., .patch = 2., .ragged = .5, .low = .3, .bed = .5, .path = .5, .dry = k ? .5 : 0., .far = i % 2 ? .5 : 0., .mean = {{.3, .3, .3, .5}}};
            PUSH(m, of.coats, c);
            size_t side = 1 + next(&s) % 20;
            Picture p[3];
            for (int j = 0; j < 3; j++) {
                Rgbas px = {0};
                for (size_t q = 0; q < side * side; q++) { uint32_t x = next(&s); PUSH(m, px, ((Rgba){{(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16), 255}})); }
                p[j] = (Picture){.wide = side, .high = side, .px = px.p};
            }
            uint32_t x = next(&s);
            tiles[k] = laid_tile(m, &p[0], x % 4 ? &p[1] : NULL, x % 8 < 4 ? &p[2] : NULL, i % 5 == 4, 1 + i % 3);
        }
        const Cover *made = laid_cover(m, &of, tiles, n);
        Set o;
        set(m, &o, &s, i % 6 == 5, 2);
        for (size_t k = 0; k < o.scene.mats.n; k += 2) o.scene.mats.p[k].cover = made;
        Film f = shoot_film(m, &o.scene, &o.eye, &o.shot, NULL, 1 + i % 3);
        for (size_t k = 0; k < f.light.n; k++) take_v(&sum, f.light.p[k]);
        float dry[2];
        laid_dry(&of, some(&s, 9.f), dry);
        take(&sum, dry[0] > dry[1]);
        mem_close(m);
    }
    return sum.h;
}

/// Of a round thing, which is its own hull.
static bool own_hull(Mem *m, V3s at, V3s *corners, Tris *tris) {
    if (at.n < 8) return false;
    Mesh a = ball(m, 6, 1.f, false);
    V3s c = {0};
    SIZED(m, c, a.at.n);
    // Whatever the things are, corners from among theirs.
    for (size_t i = 0; i < c.n; i++) c.p[i] = AT(at, i % at.n);
    Tris t = {0};
    for (size_t i = 0; i + 2 < a.corners.n; i += 3) PUSH(m, t, ((Tri){{a.corners.p[i], a.corners.p[i + 1], a.corners.p[i + 2]}}));
    *corners = c;
    *tris = t;
    return true;
}
static void adds(void *of, size_t from, size_t to) {
    Took *t = of;
    Text names[2] = {{"one", 3}, {"another", 7}};
    for (size_t i = from; i < to; i++) { took_add(t, (Lap)(i % TOOK_LAPS), (double)i); took_met(t, (double[3]){1., (double)i, 2.}, names, 3); }
}
static uint64_t rests(uint32_t many) {
    Sum sum = {6};
    for (uint32_t i = 0; i < many; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        uint32_t s = i + 11;
        Mesh a = ball(m, i % 9 == 8 ? 1 : 3 + i % 6, .2f + real(&s), i % 3 == 0);
        if (i % 7 == 3) a.at.p[0].c[2] = NAN;
        V3 at = some(&s, 2.f), turned = some(&s, 180.f);
        Xf put = xf_at(wide(at), wide(turned)), down;
        RestSaid said = {{0}};
        float up = real(&s);
        if (lain_down(&a, &put, turned, own_hull, &down)) take_v(&sum, xf_point(&down, v3(1.f, 2.f, 3.f)));
        if (lain_wrong(&a, &put, turned, 1.f, i % 2 ? &up : NULL, own_hull, &said)) take(&sum, strlen(said.c));
        Mesh b = around_mesh(m, &a, 1 + i % 3);
        Box3 x = around_box(&b.at, &put), y = around_box(&a.at, &put);
        take(&sum, b.corners.n + around_same(&x, &y));
        Took t;
        took_open(&t, m);
        share(20, 1, 1 + i % 4, adds, &t);
        Text line;
        Spent things[4] = {{{"SM_A", 4}, 9.}, {{"", 0}, 9.}, {{"SM_B", 4}, 2.}, {{"SM_C", 4}, 50.}};
        if (took_said(m, &t, 100. * (double)real(&s), 20., things, i % 5, i % 2, &line)) take(&sum, line.n);
        took_close(&t);
        mem_close(m);
    }
    return sum.h;
}

/// Fires of few places, one of which may give more than all the rest: those have more parts than FLAME_PARTS.
static uint64_t fires(uint32_t n) {
    Sum sum = {0};
    size_t most = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t s = i * 977 + 5;
        Mem m = {0};
        size_t wide[3] = {1 + next(&s) % 12, 1 + next(&s) % 5, 1 + next(&s) % 7}, all = wide[0] * wide[1] * wide[2];
        V3s burns = {0};
        for (size_t k = 0; k < all; k++) PUSH(&m, burns, real(&s) < .3f ? v3(0, 0, 0) : part(&s));
        if (i % 2) AT(burns, i % 3 ? 0 : all - 1) = v3((float)all * 9.f, 1, 1);
        Flame *f = flame_new(&m, some(&s, 2.f), .1f, wide, burns);
        if (f) {
            if (f->parts > most) most = f->parts;
            // Each place that burns is in a part that can be aimed for, and all the chances of a point in it come to one.
            FlamePicks picks = flame_picks(f, some(&s, 9.f));
            double chances = 0.;
            for (size_t k = 0; k < all; k++) chances += (double)flame_chance(f, &picks, add(f->lo, mul(v3((float)(k % wide[0]) + .5f, (float)(k / wide[0] % wide[1]) + .5f, (float)(k / (wide[0] * wide[1])) + .5f), f->wide)));
            if (fabs(chances * pow((double)f->wide, 3.) - 1.) > 1e-3) give_up("the chances of a fire's places are not one together");
            take(&sum, f->parts);
            for (int k = 0; k < 20; k++) {
                V3 p = some(&s, 4.f);
                float u[2] = {real(&s), real(&s)};
                take_f(&sum, flame_worth(f, p, NULL));
                Aim aim;
                if (flame_aim(f, p, u, &aim)) { take_v(&sum, aim.way); take_f(&sum, aim.pdf); }
            }
            Ids words = flame_words(&m, f);
            for (size_t k = 0; k < words.n; k++) take(&sum, AT(words, k));
        }
        mem_close(&m);
    }
    if (n >= 100 && most != FLAME_PARTS) give_up("no fire of as many parts as there may be");
    return sum.h;
}

static void take_film(Sum *sum, const Film *f) {
    const V3s *three[6] = {&f->light, &f->color, &f->normal, &f->glow, &f->unsure, &f->air};
    const Floats *one[6] = {&f->spread, &f->clear, &f->subject, &f->doubt, &f->dull, &f->veil};
    for (int k = 0; k < 6; k++) { for (size_t i = 0; i < three[k]->n; i++) take_v(sum, AT(*three[k], i)); for (size_t i = 0; i < one[k]->n; i++) take_f(sum, AT(*one[k], i)); }
    for (size_t i = 0; i < f->shade.n; i++) for (int k = 0; k < 2; k++) take_f(sum, AT(f->shade, i).c[k]);
    for (size_t i = 0; i < f->hair.n; i++) for (int k = 0; k < 2; k++) take_f(sum, AT(f->hair, i).c[k]);
    take_f(sum, f->mean); take_f(sum, f->noise);
}
/// A picture whose empty parts have no rays of their own is the one whose every pixel has them.
static uint64_t blanks(uint32_t many) {
    Sum all = {6};
    size_t none = 0, crowds = 0;
    for (uint32_t i = 0; i < many; i++) {
        uint64_t is[2];
        for (int every = 0; every < 2; every++) {
            Mem mem, *m = &mem;
            mem_open(m);
            uint32_t s = 900 + i;
            Set o;
            set(m, &o, &s, i % 4 == 3, 2);
            // Farther off than it was put, and before no floor: there is something of nothing.
            o.scene.catch_ = (Catch){0};
            o.eye.lens = 0.f; o.eye.flat = i % 5 == 4;
            for (int k = 0; k < 2; k++) o.eye.half[k] *= 1.f + 3.f * real(&s);
            o.shot.size[0] = 33 + next(&s) % 40; o.shot.size[1] = 33 + next(&s) % 40;
            o.shot.samples = 18; o.shot.rules.world = false; o.shot.rules.every = every;
            if (!every) {
                const Blank b = blank_new(m, &o.scene, &o.eye, o.shot.size, &o.shot.rules);
                for (size_t k = 0; k < b.of.n; k++) none += b.of.p[k];
                crowds += b.of.n && o.scene.crowd.parts.n;
            }
            if (i % 2) pool_fill(m, &o.scene, &o.eye, &o.shot, o.mid, 1.3f, 2);
            const Film f = shoot_film(m, &o.scene, &o.eye, &o.shot, NULL, 2);
            Sum sum = {i};
            take_film(&sum, &f);
            is[every] = sum.h;
            mem_close(m);
        }
        if (is[0] != is[1]) give_up("a picture is another where its empty parts were left out");
        take(&all, is[0]);
    }
    if (many >= 40 && (none < 500 || !crowds)) give_up("hardly a picture had an empty part to leave out");
    return all.h;
}
/// A film cleaned pixel by pixel, and many pixels at once by what this processor has: the same to the last bit.
static uint64_t tidied(uint32_t many) {
    Sum sum = {7};
    TidyRows by[3] = {tidy_rows_plain};
    int ways = 1;
    #if defined(__x86_64__)
    enum { SOME_X = 1 << 16 };
    Floats x = {0}, y = {0};
    Mem kept;
    mem_open(&kept);
    SIZED(&kept, x, SOME_X); SIZED(&kept, y, SOME_X);
    // All there are from 0 down to minus infinity, a few thousand apart.
    for (uint32_t i = 0; i < SOME_X; i++) { const uint32_t b = 0x80000000u + (uint32_t)((uint64_t)0x7f800000u * i / (SOME_X - 1)); memcpy(&x.p[i], &b, 4); }
    if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma")) { by[ways++] = tidy_rows_wide; tidy_exp_wide(x.p, y.p, SOME_X); for (size_t i = 0; i < SOME_X; i++) if (!(fabsf(y.p[i] - expf(x.p[i])) <= 1e-7f)) give_up("eight powers of e are not what one is"); }
    if (tidy_rows() == tidy_rows_broad) { by[ways++] = tidy_rows_broad; tidy_exp_broad(x.p, y.p, SOME_X); for (size_t i = 0; i < SOME_X; i++) if (!(fabsf(y.p[i] - expf(x.p[i])) <= 1e-7f)) give_up("sixteen powers of e are not what one is"); }
    mem_close(&kept);
    // With a C library that rounds otherwise only the plain way is ever taken.
    if (tidy_rows() == tidy_rows_plain) ways = 1;
    #endif
    for (uint32_t i = 0; i < many; i++) {
        Mem mem, *m = &mem;
        mem_open(m);
        uint32_t s = 70 + i;
        const size_t w = 1 + next(&s) % 90, h = 1 + next(&s) % 50, n = w * h;
        const bool hairy = i % 3 == 1, floor = i % 2;
        Film f = {.size = {w, h}};
        SIZED(m, f.light, n); SIZED(m, f.spread, n); SIZED(m, f.clear, n); SIZED(m, f.shade, n); SIZED(m, f.doubt, n); SIZED(m, f.color, n); SIZED(m, f.normal, n); SIZED(m, f.dull, n); SIZED(m, f.hair, n); SIZED(m, f.unsure, n);
        for (size_t k = 0; k < n; k++) {
            const float at = (float)(k % w) * .11f, down = (float)(k / w) * .07f, luck = real(&s), round = sinf(at) * cosf(down);
            const uint32_t what = next(&s) % 40;
            if (floor) { f.shade.p[k] = (V2){{luck * 2.f, 2.f}}; f.doubt.p[k] = real(&s) * .2f; }
            if (round < -.4f) { f.clear.p[k] = 1.f; f.color.p[k] = v3(1.f, 1.f, 1.f); continue; }
            const float lit = (.5f + round) * (.6f + .8f * luck) * (what == 7 ? 60.f : 1.f);
            f.light.p[k] = v3(lit * .7f, lit * .6f, lit * .3f);
            f.spread.p[k] = .05f * lit * lit;
            f.clear.p[k] = round < -.2f ? real(&s) : 0.f;
            f.color.p[k] = round > .3f ? v3(.7f, .6f, .3f) : v3(.1f + .1f * real(&s), .3f, .5f);
            f.normal.p[k] = v3(round, .1f * real(&s), 1.f - fabsf(round));
            f.dull.p[k] = .2f + .6f * real(&s) * (what > 30);
            if (what % 4 == 1) f.unsure.p[k] = mul(part(&s), .01f);
            if (hairy && round > 0.f) f.hair.p[k] = (V2){{cosf(at) * (.2f + luck), sinf(at) * (.2f + luck)}};
        }
        uint64_t is[3] = {0};
        for (int k = 0; k < ways; k++) {
            V3s light = {0}; Floats clear = {0}; V2s shade = {0};
            tidy_film(m, &f, by[k], 1 + (unsigned)k + i % 3, &light, &clear, &shade);
            Sum one = {i};
            for (size_t j = 0; j < n; j++) { take_v(&one, light.p[j]); take_f(&one, clear.p[j]); take_f(&one, shade.p[j].c[0]); take_f(&one, shade.p[j].c[1]); }
            is[k] = one.h;
            if (is[k] != is[0]) give_up("many pixels cleaned at once are not what they are one by one");
        }
        take(&sum, is[0]);
        mem_close(m);
    }
    return sum.h;
}

static void *racer(void *of) { uint64_t *h = of; *h = drawn((uint32_t)*h, false, 3); return NULL; }

// ---- how it looks
static void held(Sum *sum, const char *what, float is, float least, float most) {
    take_f(sum, is);
    if (is >= least && is <= most) return;
    char why[160];
    snprintf(why, sizeof why, "%s: %.4f, not %.4f to %.4f", what, (double)is, (double)least, (double)most);
    give_up(why);
}
/// How far, for how bright it is, a cleaned outline is from the picture of it: a dull thing in full light before an orange one in the shade. Light is what is
/// seen over the colour, and of two things that are lit unlike it is another in red than in blue, by how much of each a pixel has. Blended with its
/// neighbours for being as bright as they are, it was a line of red dots.
static float by_outline(void) {
    const size_t side = 64;
    const float many = 24.f;
    Mem mem, *m = &mem;
    mem_open(m);
    const size_t n = side * side;
    const V3 of[2] = {v3(.05f, .06f, .09f), v3(.62f, .3f, .08f)};
    Film f = {.size = {side, side}};
    SIZED(m, f.light, n); SIZED(m, f.spread, n); SIZED(m, f.clear, n); SIZED(m, f.shade, n); SIZED(m, f.doubt, n); SIZED(m, f.color, n); SIZED(m, f.normal, n); SIZED(m, f.dull, n); SIZED(m, f.hair, n); SIZED(m, f.unsure, n);
    uint32_t s = 4;
    for (size_t i = 0; i < n; i++) {
        V3 sum = {{0}}, color = {{0}}, twice = {{0}};
        float all = 0.f, squares = 0.f;
        for (int k = 0; k < 24; k++) {
            const float x = (float)(i % side) + real(&s), y = (float)(i / side) + real(&s);
            const bool behind = x + y * .3f > 38.4f;
            const V3 c = of[behind];
            const float lit = (behind ? .1f : 2.f) * (.7f + .6f * real(&s)), by = lit * lum(c);
            sum = add(sum, mul(c, lit));
            color = add(color, c);
            for (int j = 0; j < 3; j++) twice.c[j] += c.c[j] * c.c[j];
            all += by; squares += by * by;
        }
        for (int j = 0; j < 3; j++) {
            f.color.p[i].c[j] = color.c[j] / many;
            f.light.p[i].c[j] = sum.c[j] / many;
            f.unsure.p[i].c[0] += mostf(twice.c[j] / many - f.color.p[i].c[j] * f.color.p[i].c[j], 0.f) / many;
        }
        f.spread.p[i] = mostf(squares / many - all * all / (many * many), 0.f) / many;
        f.normal.p[i] = v3(0.f, 0.f, 1.f);
        f.dull.p[i] = 1.f;
    }
    V3s light = {0}; Floats clear = {0}; V2s shade = {0};
    shoot_cleaned(m, &f, 2, &light, &clear, &shade);
    float off = 0.f, count = 0.f;
    for (size_t i = 0; i < n; i++) if (f.unsure.p[i].c[0] > 1e-6f) {
        const V3 seen = f.light.p[i], d = sub(AT(light, i), seen);
        off += mostf(mostf(fabsf(d.c[0]), fabsf(d.c[1])), fabsf(d.c[2])) / lum(seen);
        count += 1.f;
    }
    mem_close(m);
    return off / count;
}
/// How much grain is left, for how much there was, where the colour has steps and the picture none, as behind the wall of a glass: each step was a line of specks.
static float by_bent(void) {
    const size_t side = 96;
    Mem mem, *m = &mem;
    mem_open(m);
    const size_t n = side * side;
    Film f = {.size = {side, side}};
    SIZED(m, f.light, n); SIZED(m, f.spread, n); SIZED(m, f.clear, n); SIZED(m, f.shade, n); SIZED(m, f.doubt, n); SIZED(m, f.color, n); SIZED(m, f.normal, n); SIZED(m, f.dull, n); SIZED(m, f.hair, n); SIZED(m, f.unsure, n);
    uint32_t s = 9;
    for (size_t i = 0; i < n; i++) {
        // Bands of one to seven pixels, black and pale, with one that has some of both between them.
        const size_t at = i % side % 17;
        const float c = at < 7 ? .004f : at == 7 ? .3f * real(&s) : at < 13 ? .7f : at == 13 ? .02f : at < 16 ? .4f : .1f, lit = .5f + .1f * (real(&s) + real(&s) - 1.f);
        f.color.p[i] = v3(c, c, c);
        f.unsure.p[i].c[0] = at == 7 ? .002f : at < 7 ? 0.f : 1e-5f;
        f.light.p[i] = v3(lit, lit, lit);
        f.spread.p[i] = .01f / 6.f;
        f.normal.p[i] = v3(0.f, 0.f, 1.f);
    }
    V3s light = {0}; Floats clear = {0}; V2s shade = {0};
    shoot_cleaned(m, &f, 2, &light, &clear, &shade);
    float off = 0.f;
    for (size_t i = 0; i < n; i++) off += (AT(light, i).c[1] - .5f) * (AT(light, i).c[1] - .5f);
    mem_close(m);
    return sqrtf(off / (float)n / (.01f / 6.f));
}
/// How bright a ball of so many sides is under a thing that glows: that thing is not in its own light, from wherever on a coarse ball it is looked for.
static float by_glow(uint32_t fine) {
    Mem mem, *m = &mem;
    mem_open(m);
    Mesh all[2] = {ball(m, fine, 1.f, false), slab(m, .4f, 1.9f)};
    Data normal = {.kind = OF_V3};
    memset(&normal.v3, 0, sizeof normal.v3);
    for (size_t c = 0; c < all[0].corners.n; c++) PUSH(m, normal.v3, unit(AT(all[0].at, AT(all[0].corners, c))));
    mesh_set(m, &all[0], "normal", BY_CORNER, &normal);
    Things things = {0};
    for (int i = 0; i < 2; i++) {
        Materials mats = {0};
        Material a = material_plain();
        a.color = v3(.8f, .8f, .8f); a.rough = 1.f; a.shine = 0.f;
        if (i) a.emit = v3(20.f, 20.f, 20.f);
        PUSH(m, mats, a);
        Thing t = {.mesh = &all[i], .mats = mats, .seen = true, .subject = !i};
        for (int k = 0; k < 3; k++) t.xf.m[k][k] = 1.;
        PUSH(m, things, t);
    }
    Moments one = {0};
    PUSH(m, one, things);
    World w = world_even(m, v3(0.f, 0.f, 0.f));
    RenderScene s = scene_new(m, &tables, one, 0.f, scene_cast(m, &tables, things, 8), &w, (Catch){0}, 2);
    View v = eye_view();
    V3 box[2] = {v3(-.6f, -.6f, .1f), v3(.6f, .6f, .9f)};
    uint32_t px[2] = {32, 32};
    Eye eye = eye_fit(&v, px, box, 2, v3(0.f, 0.f, .5f), .8f);
    Shot shot = {.size = {32, 32}, .samples = 64, .rules = {.depth = 1, .clamp = 1e6f, .world = true}, .exposure = 1.f};
    Film f = shoot_film(m, &s, &eye, &shot, NULL, 2);
    float sum = 0.f;
    for (size_t i = 0; i < f.light.n; i++) sum += AT(f.light, i).c[1] / (float)f.light.n;
    mem_close(m);
    return sum;
}
/// What an eye gets through the middle of twelve cards of light behind one another, each `there` and bright `by`.
static float by_cards(float there, float by) {
    enum { CARDS = 12 };
    Mem mem, *m = &mem;
    mem_open(m);
    Mesh all[CARDS];
    Things things = {0};
    for (int i = 0; i < CARDS; i++) {
        all[i] = slab(m, 1.f, .01f * (float)i);
        Materials mats = {0};
        Material a = material_plain();
        a.color = v3(0.f, 0.f, 0.f); a.emit = v3(by, by, by); a.holes = HOLES_BLEND; a.alpha = there;
        PUSH(m, mats, a);
        Thing t = {.mesh = &all[i], .mats = mats, .seen = true, .subject = true};
        for (int k = 0; k < 3; k++) t.xf.m[k][k] = 1.;
        PUSH(m, things, t);
    }
    Moments one = {0};
    PUSH(m, one, things);
    World w = world_even(m, v3(0.f, 0.f, 0.f));
    RenderScene s = scene_new(m, &tables, one, 0.f, scene_cast(m, &tables, things, 8), &w, (Catch){0}, 2);
    View v = eye_view();
    v.tilt = 85.f;
    V3 box[2] = {v3(-.1f, -.1f, 0.f), v3(.1f, .1f, .12f)};
    uint32_t px[2] = {16, 16};
    Eye eye = eye_fit(&v, px, box, 2, v3(0.f, 0.f, .05f), .8f);
    Shot shot = {.size = {16, 16}, .samples = 256, .rules = {.depth = 1, .clamp = 1e6f, .world = true}, .exposure = 1.f};
    Film f = shoot_film(m, &s, &eye, &shot, NULL, 2);
    const float is = AT(f.light, 8 * 16 + 8).c[1];
    mem_close(m);
    return is;
}
static bool sees_all(const void *of, const Hangs *h, Mote *out) { (void)of; (void)h; *out = (Mote){1.f, v3(1.f, 1.f, 1.f)}; return true; }
static uint64_t looks(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    Sum sum = {4};
    View v = eye_view();
    V3 box[2] = {v3(-1.f, -1.f, -1.f), v3(1.f, 1.f, 1.f)};
    uint32_t px[2] = {320, 240};
    Eye eye = eye_fit(&v, px, box, 2, v3(0.f, 0.f, 0.f), 1.5f);
    // Dust in light that makes paper white is hardly lighter than paper where it is brightest, and next to nothing on the whole: no white dots on a face.
    size_t n = 320 * 240;
    Film f = {.size = {320, 240}};
    SIZED(m, f.light, n); SIZED(m, f.clear, n); SIZED(m, f.shade, n); SIZED(m, f.subject, n);
    MotesAsk q = {.kind = "dust", .many = 240, .size = 1.f, .glow = 1.f, .blur = 1.f, .seed = 1};
    float all[4] = {0.f, 0.f, 1.f, 1.f}, most = 0.f, whole_ = 0.f;
    mood_over(&q, &f, sees_all, NULL, &eye, all, 1.5f, 0.f, 0.f, 2);
    for (size_t i = 0; i < n; i++) { most = mostf(most, f.light.p[i].c[1]); whole_ += f.light.p[i].c[1] / (float)n; }
    held(&sum, "the brightest of dust", most, .1f, 3.f);
    held(&sum, "all of dust, of a white picture", whole_, 1e-5f, .005f);
    // Haze hides as much as was said of what an eye looks at that stands in a wood of forty metres, and hardly any of a thing it stands before.
    HazeAsk h = {.much = .5f};
    h.color = v3(.8f, .8f, .8f);
    Haze haze;
    if (!mood_thin(m, &h, NULL, v3(0.f, 0.f, 0.f), 40.f, -1.f, &eye, &haze)) give_up("no haze where some is asked for");
    held(&sum, "what haze lets through in a wood", haze_lets(&haze, eye.at, mul(eye.back, -1.f), eye.focus), .35f, .65f);
    if (!mood_thin(m, &h, NULL, v3(0.f, 0.f, 0.f), 1.5f, -1.f, &eye, &haze)) give_up("no haze where some is asked for");
    held(&sum, "what it lets through before a thing", haze_lets(&haze, eye.at, mul(eye.back, -1.f), eye.focus), .6f, 1.f);
    // One who stands before cliffs a little larger than the way to him is not dulled by what lies there: all of it came at once, from the eye on.
    h.much = .05f;
    if (!mood_thin(m, &h, NULL, v3(0.f, 0.f, 0.f), eye.focus * 1.5f, -1.f, &eye, &haze)) give_up("no haze where some is asked for");
    held(&sum, "what it lets through before one who stands by cliffs", haze_lets(&haze, eye.at, mul(eye.back, -1.f), eye.focus), .985f, 1.f);
    const float coarse = by_glow(9), fine = by_glow(48);
    held(&sum, "a round ball by a thing that glows", fine, .05f, 20.f);
    held(&sum, "a coarse ball by a thing that glows, of a round one", coarse / fine, .85f, 1.15f);
    // Light in the air is added up by how much of it there is: half as thick cards twice as bright are the same light, but for what each hides.
    held(&sum, "twelve cards of light", by_cards(.02f, 5.f), 1.f, 1.15f);
    held(&sum, "the same half as thick and twice as bright", by_cards(.01f, 10.f), 1.07f, 1.2f);
    held(&sum, "how far an outline is from its two colours", by_outline(), 0.f, .1f);
    held(&sum, "how much grain a colour with steps leaves", by_bent(), 0.f, .18f);
    // The sun is no dot of white in a sky that is shut, and is one in a clear one.
    SkyGrain grain;
    sky_grain(m, 3, &grain);
    static const char *const kinds[2] = {"clear", "overcast"};
    for (int i = 0; i < 2; i++) {
        SkyAsk a = {.kind = kinds[i], .size = 1.f, .wind = 65.f, .power = 1.f, .sun = {30.f, 40.f}, .clouds = 1.f};
        Weather w;
        sky_weather(m, &a, &grain, 2, &w);
        float lit = 0.f, on = 0.f;
        V3 at = sky_seen(&w, w.way, .001f, .5f, false, true), by = sky_seen(&w, w.way, .001f, .5f, false, false);
        lit = at.c[1]; on = by.c[1];
        held(&sum, kinds[i], lit / on, i ? .8f : 5.f, i ? 2.f : 1e6f);
    }
    // Glass within the same glass has no border: light goes straight on, all of it, however rough it is. Within another it is bent.
    for (int i = 0; i < 2; i++) {
        const Surface g = {.color = v3(1.f, 1.f, 1.f), .alpha = .03f, .coat_alpha = 1.f, .glass = 1.f, .ior = i ? 1.2f : 1.f};
        const V3 from = unit(v3(.6f, 0.f, .8f));
        Bounce b = {0};
        if (!surface_bounce(&g, &tables.shine, from, .5f, (V2){{.3f, .4f}}, .99f, NULL, &b)) give_up("glass within glass is black");
        held(&sum, "what goes on through glass within glass", dot(b.way, from), i ? -.9999f : -1.0001f, i ? 0.f : -.9999f);
        held(&sum, "how much of it", b.keep.c[1], .5f, 1.5f);
    }
    mem_close(m);
    return sum.h;
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "true";
    uint32_t n = argc > 2 ? (uint32_t)atoi(argv[2]) : 1;
    scene_tables(&tables);
    for (int i = 0; i < 64; i++) pixels[i] = (Rgba){{(uint8_t)(i * 4), 128, (uint8_t)(255 - i), (uint8_t)(i % 3 ? 255 : 60)}};
    Sum sum = {0};
    if (!strcmp(what, "true")) {
        furnace();
        for (uint32_t i = 0; i < 12; i++) { uint64_t a = drawn(i, false, 1); if (a != drawn(i, false, 8)) give_up("eight threads draw another picture than one"); take(&sum, a); }
    } else if (!strcmp(what, "scenes")) for (uint32_t i = 0; i < n; i++) take(&sum, drawn(100 + i, i % 2, 2 + i % 3));
    else if (!strcmp(what, "exr") || !strcmp(what, "hdr")) take(&sum, spoilt(n, what[0] == 'e'));
    else if (!strcmp(what, "air")) take(&sum, airs(n));
    else if (!strcmp(what, "sky")) take(&sum, weathers(n));
    else if (!strcmp(what, "hair")) take(&sum, hairs(n));
    else if (!strcmp(what, "cover")) take(&sum, covers(n));
    else if (!strcmp(what, "rest")) take(&sum, rests(n));
    else if (!strcmp(what, "fires")) take(&sum, fires(n));
    else if (!strcmp(what, "tight")) take(&sum, tight(n));
    else if (!strcmp(what, "looks")) take(&sum, looks());
    else if (!strcmp(what, "blank")) take(&sum, blanks(n));
    else if (!strcmp(what, "tidy")) take(&sum, tidied(n));
    else if (!strcmp(what, "race") && n <= 16) {
        pthread_t t[16];
        uint64_t h[16];
        for (uint32_t i = 0; i < n; i++) { h[i] = i; if (pthread_create(&t[i], NULL, racer, &h[i])) give_up("no thread to be had"); }
        for (uint32_t i = 0; i < n; i++) { pthread_join(t[i], NULL); take(&sum, h[i]); }
    } else return 1;
    printf("%s: %016llx\n", what, (unsigned long long)sum.h);
}
