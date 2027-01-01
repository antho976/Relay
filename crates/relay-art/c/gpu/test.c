// The card's part by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test spoilt <n>     n made-up scenes with all there is to hang, shine and lie in one, half of them with numbers that are none, on a card
//                       that is not there (fake.h)
//   test fails <n>      each call that can go wrong goes wrong once, every n-th of them: no memory, a lost card, one that never answers.
//                       Always an answer in words, and nothing left behind
//   test words          no card, too old a driver, a call it does not have, too large a picture, a list too long, samples without end
//   test many <n>       n threads that ask for pictures at once, and the end of the program in the midst of it
//   test shares <n>     n programs that share the card: one has it at a time, one that is killed with it leaves it to the next, and what was lost
//                       twice, by whichever of them, is left alone by all
//   test card           two pictures by the graphics card of this machine, if it has one that follows rays: which it says on stderr
//   test checked <n> <i>  n made-up scenes from the i-th on, with all there is in one, by a driver that is all processor (Mesa's lavapipe), said
//                       with RELAY_ART_GPU=any RELAY_ART_GPU_CHECK=1: Vulkan's own checker is to find nothing. (gpu/checked.py: whole pictures)
// run: spoilt 60
// run: fails 7
// run: words
// run: shares 4
// run: card
// threads: many 4
// threads: spoilt 6
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "gpu/fake.h"
#if defined(__has_feature)
#if __has_feature(memory_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(address_sanitizer)
#define WATCHED 1
#endif
#endif

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static V3 some(uint32_t *s, float size) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = (real(s) - .5f) * size; return p; }
static V3 part(uint32_t *s) { return add(some(s, 1.f), v3(.5f, .5f, .5f)); }

// ------------------------------------------------------------------ made-up pictures
static SceneTables tables;
static Rgba pixels[64];
static Picture picture = {.wide = 8, .high = 8, .px = pixels};
static uint8_t points[8 * 85];                  // a tile of 8 a side and its smaller copies
static const size_t sides[4] = {8, 4, 2, 1};
static const uint8_t *const copies[4] = {points, points + 512, points + 640, points + 672};
static const Rgba *const fines[4] = {pixels, pixels, pixels, pixels};
static float numbers[4096];
static Material glass;
static const float *some_floats(void) { return numbers; }
/// A fire of one part in 3 x 3 x 3 places, as `flame_words` (render/flame.c) tells it: a real card counts by what stands in it.
enum { FIRE = 12 + 8 + 2 + 27 * 7 };
static uint32_t fire[FIRE];
static uint32_t nearest[16][3];                 // which of its five cells a shield's places lie nearest to
static void *mem_new(Mem *m, size_t bytes) { LIST(char, Chars_); Chars_ l = {0}; SIZED(m, l, bytes); memset(l.p, 0, bytes); return l.p; }
static bool open_cover(void *of, Mem *m, const Cover *c, GpuCover *o) {
    (void)of; (void)c;
    GpuCoat *k = mem_new(m, 2 * sizeof *k);
    for (int i = 0; i < 2; i++) k[i] = (GpuCoat){.tile = {4, sides, copies}, .high = i, .metres = 1. + i, .up = {.2, .9}, .height = {0., 1.}, .share = .5, .mean = {.1, .2, .3, .4}, .open = .5f};
    *o = (GpuCover){.seed = 3, .along = true, .is_wet = true, .wide = .1f, .wet = .4, .rain = 1., .coats = k, .n = 2};
    return true;
}
static bool open_water(void *of, Mem *m, const Water *w, GpuWater *o) { (void)of; (void)m; *o = (GpuWater){.falls = w->falls, .ripples = {4, sides, copies}, .white = {2, sides + 2, copies + 2}, .ripple = .1f, .metres = {1.f, 2.f}, .murk = {true, {{.1f, .2f, .3f}}}, .per = 2.f}; return true; }
static bool open_grain(void *of, const GrainAt *g, GpuGrain *o) { (void)of; (void)g; *o = (GpuGrain){.side = 8, .px = (const uint8_t (*)[4])(const void *)pixels, .metres = .5f, .strength = 1.f}; return true; }
static bool open_tile(void *of, uint32_t n, GpuFine *o) { (void)of; *o = (GpuFine){.size = {.1f, .2f}, .side = 8, .copies = 4, .px = fines}; return n < 60; }
static const GpuOpens opens = {NULL, open_cover, open_water, open_grain, open_tile};
static const Cover any_cover;
static const Water any_water, a_fall = {.falls = true};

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
static void dress(Mem *mem, Mesh *m, uint32_t mats, uint32_t *s) {
    Data uv = {.kind = OF_V2, .v2 = {0}}, normal = {.kind = OF_V3, .v3 = {0}}, colour = {.kind = OF_RGBA8, .rgba = {0}}, mat = {.kind = OF_U32, .u32 = {0}};
    for (size_t c = 0; c < m->corners.n; c++) {
        V3 p = AT(m->at, AT(m->corners, c));
        PUSH(mem, uv.v2, ((V2){{p.c[0] * 2.f, p.c[2]}})); PUSH(mem, normal.v3, unit(p)); PUSH(mem, colour.rgba, ((Rgba){{(uint8_t)c, 9, 200, (uint8_t)(c % 3 ? 255 : 90)}}));
    }
    for (size_t f = 0; f < faces_of(m); f++) PUSH(mem, mat.u32, next(s) % (mats + 1));
    if (next(s) % 3) mesh_set(mem, m, "uv", BY_CORNER, &uv);
    if (next(s) % 3) mesh_set(mem, m, "normal", BY_CORNER, &normal);
    if (next(s) % 2) mesh_set(mem, m, "color", BY_CORNER, &colour);
    if (next(s) % 4) mesh_set(mem, m, "mat", BY_FACE, &mat);
}
static Material stuff(uint32_t kind, uint32_t *s) {
    Material a = material_plain();
    a.color = part(s); a.rough = real(s);
    switch (kind % 14) {
        case 1: a.metal = 1.f; a.wear = a.dirt = (MaybeV3){true, {{.5f, .4f, .3f}}}; a.tint = true; break;
        case 2: a.glass = 1.f; a.absorb = part(s); break;
        case 3: a = glass; break;
        case 4: a.glass = 1.f; a.thin = true; break;
        case 5: a.emit = mul(part(s), 5.f); break;
        case 6: a.soft = .05f; a.other = (MaybeV3){true, part(s)}; break;
        case 7: a.holes = HOLES_BLEND; a.alpha = .5f; a.over = .5f; break;
        case 8: a.holes = HOLES_CUT; a.cut = .5f; a.color_map = material_laid(&picture, 3.f); a.normal_map = a.orm_map = a.color_map; a.bump = 1.f; break;
        case 9: a.emit = mul(part(s), 20.f); a.emit_map = material_laid(&picture, 1.f); break;
        case 10: a.cover = &any_cover; break;
        case 11: a.water = next(s) % 2 ? &any_water : &a_fall; a.glass = 1.f; break;
        case 12: a.grain.of = &picture; a.grain.by = .7f; break;
        case 13: a.hair = true; a.strips = (Strips){.dense = .5f, .shine = .4f, .kind = HAIR_NONE}; break;
        default: a.coat = 1.f; a.sheen = part(s); break;
    }
    return a;
}
typedef struct { GpuJob job; Eye eye; Shot shot; World world; GpuAir air; Haze haze; Puff puff[2]; Cloud cloud; GpuCloud clouds[2]; GpuHair hair; GpuHairKind kind; Strips strips; Plate plate; GpuFar far; GpuGlows glows; Hangs motes[5]; } Set;
LIST(Mesh, Meshes);
static GpuPlaces places(size_t a, size_t b, size_t c) { return (GpuPlaces){{a, b, c}, {{-1.f, -1.f, -1.f}}, {{2.f, 2.f, 2.f}}}; }
static void in_the_air(Mem *m, Set *o, uint32_t *s) {
    if (next(s) % 2) {
        HazeLayers l = {0};
        for (uint32_t i = 0, n = 1 + next(s) % 8; i < n; i++) PUSH(m, l, ((HazeLayer){.thick = .1f, .color = part(s), .far = {i % 2, part(s)}, .lies = i % 3 == 0, .low = {0.f, 1.f}, .uneven = .5f, .billows = 1.f, .seed = i}));
        o->haze = (Haze){.reach = 4.f, .ahead = .4f, .layers = l, .sharp = {{0.f, 1.f, 0.f}}, .turns = {{0.f, 1.f, 0.f}}, .turned = 3.f};
        o->air.haze = &o->haze;
        o->air.places = places(5, 4, 3);
    }
    o->air.stir = (const Cell4 *)(const void *)numbers;
    o->air.stirs = 64;
    o->air.fine = .1f + real(s) * .3f;
    o->air.rounds = 1 + next(s) % 5;
    o->air.clouds = o->clouds;
    o->air.n = next(s) % 3;
    o->cloud = (Cloud){.n = {8, 8, 8}, .step = .1f, .thick = {(float *)numbers, 512, 512}, .blocks = {(float *)numbers, 8, 8}, .wide = {2, 2, 2}, .heat = {(float *)numbers, 512, 512}};
    for (size_t i = 0; i < o->air.n; i++) {
        o->puff[i] = (Puff){.cloud = &o->cloud, .size = 1.f, .thick = 2.f, .color = part(s), .glow = 1.f};
        bool burns = next(s) % 2;
        o->clouds[i] = (GpuCloud){.puff = &o->puff[i], .soft = numbers, .soft_n = {4, 4, 4}, .step = .1f, .eye = places(6, 6, 6), .coarse = places(3, 3, 3), .light = burns ? 0 : SIZE_MAX, .flame = fire, .flames = FIRE};
    }
    if (o->air.haze || o->air.n) o->job.air = &o->air;
    if (next(s) % 3 == 0) {
        o->plate = (Plate){.n = {o->shot.size[0], o->shot.size[1]}};
        SIZED(m, o->plate.px, (size_t)o->shot.size[0] * o->shot.size[1]);
        for (size_t i = 0; i < o->plate.px.n; i++) o->plate.px.p[i] = part(s);
        o->job.plate = &o->plate;
        o->far = (GpuFar){.n = {6, 5, 4}, .shafts = next(s) % 2, .stir = o->air.stir, .stirs = 64, .spray = (const float (*)[5])(const void *)numbers, .sprays = next(s) % 3, .skies = (const V3 (*)[2])(const void *)numbers};
        if (next(s) % 2) o->job.far = &o->far;
    }
}
static void shining(Mem *m, Set *o, uint32_t *s) {
    size_t many = next(s) % 6, moments = next(s) % 2 ? 1 : 3;
    GpuLine *l = mem_new(m, (many * moments + 1) * sizeof *l);
    for (size_t i = 0; i < many * moments; i++) l[i] = (GpuLine){.at = {some(s, 1.f), some(s, 1.f)}, .r = {.01f, .02f}, .c = {part(s), part(s)}, .dot = i % 2, .hides = i % many == 1 ? .5f : 0.f};
    GpuNode *n = mem_new(m, sizeof *n);
    *n = (GpuNode){.lo = {{-1.f, -1.f, -1.f}}, .hi = {{1.f, 1.f, 1.f}}, .many = (uint32_t)many};
    uint32_t *order = mem_new(m, (many + 1) * 4);
    for (uint32_t i = 0; i < many; i++) order[i] = i;
    GpuBall *b = mem_new(m, 5 * sizeof *b);
    size_t balls = next(s) % 6;
    for (size_t i = 0; i < balls; i++) {
        b[i] = (GpuBall){.at = some(s, 1.f), .r = .2f, .reach = 1.5f, .kind = (GpuBallKind)i, .rims = 2, .skins = {{4, (const Cell4 *)(const void *)numbers, 16}, {8, (const Cell4 *)(const void *)numbers, 64}}, .noises = {{7, (const V3 *)(const void *)numbers, 256}}};
        if (i == GPU_SHIELD) { b[i].celled = true; b[i].side = 4; b[i].nears = 16; b[i].near = (const uint32_t (*)[3])nearest; b[i].cells = 5; b[i].cell = (const Cell4 *)(const void *)numbers; }
        if (i == GPU_FLAME) { b[i].fire.wide = .1f; for (int k = 0; k < 3; k++) b[i].fire.n[k] = 3; b[i].fire.v = (const V3 *)(const void *)numbers; b[i].fire.many = 27; b[i].goes = v3(.1f, 0.f, 0.f); }
    }
    GpuMist *f = mem_new(m, sizeof *f);
    *f = (GpuMist){.step = .1f, .n = {4, 4, 4}, .heat = numbers, .many = 64, .glow = 2.f};
    GpuCast *c = mem_new(m, sizeof *c);
    *c = (GpuCast){.light = 0, .flame = fire, .flames = FIRE, .wide = .1f, .n = {3, 3, 3}, .burns = (const V3 *)(const void *)numbers, .many = 27};
    GpuChar *h = mem_new(m, sizeof *h);
    *h = (GpuChar){.round = .3f, .high = 1.f, .block = .05f, .seed = 5, .by = 1.f};
    o->glows = (GpuGlows){.lines = l, .many = many, .moments = moments, .nodes = n, .n_nodes = many > 0, .order = order, .n_order = many, .balls = b, .n_balls = balls, .mists = f, .n_mists = next(s) % 2, .casts = c, .n_casts = next(s) % 2, .chars = h, .n_chars = next(s) % 2, .tiles = {1, 2, 3, 4}};
    o->job.glows = &o->glows;
}
static void combed(Mem *m, Set *o, uint32_t *s) {
    size_t n = next(s) % 4 ? 200 : 0;
    HairPart *p = mem_new(m, (n + 1) * sizeof *p);
    for (size_t i = 0; i < n; i++) p[i] = (HairPart){.a = some(s, 1.f), .b = some(s, 1.f), .r = .001f, .id = (uint32_t)(i / 10)};
    o->strips = (Strips){.dense = .5f, .shine = .4f, .kind = HAIR_NONE};
    o->kind = (GpuHairKind){.numbers = {.1f, .2f, .3f, 3.f}, .table = (const Cell4 *)(const void *)numbers, .many = 32};
    o->hair = (GpuHair){.parts = p, .n = n, .own = (const uint32_t (*)[4])(const void *)numbers, .strands = 20, .kinds = &o->kind, .n_kinds = 1, .named = &o->strips, .n_named = 1, .cell = .1f, .cells = {4, 4, 4}, .at = (const HairCell *)(const void *)numbers, .n_at = 64, .open = some_floats(), .n_open = 64};
    o->job.hair = &o->hair;
}
/// What is made up of any numbers at all (clouds, trees, hair, covers) can keep a real card at it without end, and then its driver stops it:
/// such a set is for the card that is not there. The real one gets what is `plain`: balls, lamps and a sky.
static bool plain;
/// `odd`: with what no recipe makes. `s` says all of it.
static void set(Mem *m, Set *o, uint32_t *s, bool odd) {
    *o = (Set){0};
    Things things[3] = {0};
    uint32_t n = 1 + next(s) % 4;
    bool moves = next(s) % 3 == 0;
    Meshes made = {0};
    SIZED(m, made, n);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t fine = 4 + next(s) % 9;
        float r = .2f + .4f * real(s);
        bool open = next(s) % 2;
        made.p[i] = ball(m, fine, r, open);
        Materials mats = {0};
        uint32_t many = next(s) % 4;
        for (uint32_t k = 0; k < many; k++) { uint32_t kind = next(s); Material a = stuff(plain ? kind % 3 : kind, s); PUSH(m, mats, a); }
        dress(m, &made.p[i], many, s);
        if (odd) for (int k = 0; k < 3; k++) {
            static const float bad[6] = {NAN, INFINITY, -INFINITY, 1e30f, -1e-38f, 0.f};
            size_t at = next(s) % made.p[i].at.n, axis = next(s) % 3;
            AT(made.p[i].at, at).c[axis] = bad[next(s) % 6];
        }
        Thing t = {.mesh = &made.p[i], .mats = mats, .seen = next(s) % 5 != 0, .subject = i > 0};
        V3 at = some(s, 1.6f);
        for (int k = 0; k < 3; k++) { t.xf.m[k][k] = odd && next(s) % 9 == 0 ? -1. : 1.; t.xf.m[k][3] = (double)at.c[k]; }
        if (i == 2) for (int k = 0; k < 5; k++) { Twin w = {.tint = {{255, 200, (uint8_t)(k * 50), 255}}}; V3 p = some(s, 2.f); for (int c = 0; c < 3; c++) { w.xf.m[c][c] = odd && k == 3 ? 0.f : .4f; w.xf.m[c][3] = p.c[c]; } PUSH(m, t.many, w); }
        for (int k = 0; k < 3; k++) { if (i == 1) t.xf.m[0][3] += .2; PUSH(m, things[k], t); }
    }
    for (int k = 0; k < (moves ? 3 : 1); k++) PUSH(m, o->job.moments, things[k]);
    Lamps lights = {0};
    float size[2] = {.5f, .8f};
    PUSH(m, lights, light_area(v3(1.f, -2.f, 2.f), v3(0.f, 0.f, 0.f), size, next(s) % 2, v3(60.f, 50.f, 40.f)));
    if (next(s) % 2) PUSH(m, lights, light_spot(v3(-2.f, -1.f, 2.f), v3(0.f, 0.f, 0.f), .05f, 40.f, .5f, v3(90.f, 90.f, 90.f)));
    if (next(s) % 2) PUSH(m, lights, light_sun(some(s, 1.f), 1.f, v3(1.f, 1.f, 1.f)));
    if (next(s) % 2) PUSH(m, lights, light_ball(some(s, 3.f), .1f, v3(9.f, 9.f, 9.f)));
    Sky sky = {.top = v3(.2f, .4f, .9f), .horizon = v3(.8f, .8f, .8f), .ground = v3(.1f, .1f, .1f), .fall = .5f};
    o->world = next(s) % 2 ? world_sky(m, &sky) : world_even(m, v3(.3f, .4f, .5f));
    View v = eye_view();
    v.turn = real(s) * 360.f; v.tilt = real(s) * 60.f; v.fstop = (MaybeF){next(s) % 2, 1.4f};
    V3 box[2] = {v3(-1.f, -1.f, -.6f), v3(1.f, 1.f, 1.f)};
    uint32_t px[2];
    for (int k = 0; k < 2; k++) px[k] = 8 + next(s) % 40;
    o->eye = eye_fit(&v, px, box, 2, v3(0.f, 0.f, .2f), 1.3f);
    o->shot = (Shot){.size = {px[0], px[1]}, .samples = 6 + next(s) % 20, .noise = .03f, .seed = 5, .rules = {.depth = 6, .clamp = 6.f, .world = true, .behind = {{.4f, .4f, .4f}}}, .exposure = 1.f, .clean = next(s) % 2};
    for (int i = 0; i < 5; i++) o->motes[i] = (Hangs){.at = some(s, 1.f), .far = 2.f, .from = o->eye.at, .way = o->eye.back, .which = (uint32_t)i, .lit = i % 2};
    GpuJob *j = &o->job;
    j->least = 1e-5f; j->tables = &tables; j->opens = &opens; j->lights = lights.p; j->n = lights.n; j->world = &o->world; j->catch_ = (Catch){next(s) % 2, -.7f, .3f}; j->eye = &o->eye; j->shot = &o->shot;
    j->pooled = next(s) % 2; j->reach = 1.5f; j->glow = next(s) % 2; j->motes = o->motes; j->n_motes = next(s) % 6; j->relief = next(s) % 2; j->span[0] = 1.f; j->span[1] = 4.f; j->pieces = next(s) % 2 ? 1. : .02; j->threads = 2;
    if (plain) return;
    in_the_air(m, o, s);
    if (next(s) % 2) shining(m, o, s);
    if (next(s) % 2) combed(m, o, s);
}
static uint64_t folded(uint64_t h, const void *p, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *)p)[i]) * 0x100000001B3u; return h; }
/// Whether it was drawn; what came of it goes into `sum`.
static bool draw(uint32_t seed, bool odd, uint64_t *sum, Wrong *w) {
    Mem mem;
    mem_open(&mem);
    Set o;
    uint32_t s = seed;
    set(&mem, &o, &s, odd);
    GpuDone done_;
    bool is = gpu_film(&mem, &o.job, &done_, w);
    if (is) {
        const Film *f = &done_.film;
        size_t px = f->size[0] * f->size[1];
        must(f->light.n == px && f->clear.n == px && f->shade.n == px && f->subject.n == px && f->glow.n == (o.job.glow ? px : 0) && done_.motes.n == o.job.n_motes && done_.relief.normal.px.n == (o.job.relief ? px : 0), "a whole picture");
        *sum = folded(*sum, f->light.p, px * sizeof(V3)); *sum = folded(*sum, f->clear.p, px * 4); *sum = folded(*sum, f->subject.p, px * 4);
        *sum = folded(*sum, &f->noise, 4); *sum = folded(*sum, &f->mean, 4); *sum = folded(*sum, &done_.notes.n, sizeof done_.notes.n);
        for (size_t i = 0; i < done_.notes.n; i++) *sum = folded(*sum, done_.notes.p[i], strlen(done_.notes.p[i]));
    } else { must(w->why[0], "why not"); *sum = folded(*sum, w->why, strlen(w->why)); }
    mem_close(&mem);
    return is;
}
static void ready(void) {
    static Mem own;
    mem_open(&own);
    scene_tables(&tables);
    uint32_t s = 1;
    for (int i = 0; i < 64; i++) for (int k = 0; k < 4; k++) pixels[i].c[k] = (uint8_t)next(&s);
    for (size_t i = 0; i < sizeof points; i++) points[i] = (uint8_t)next(&s);
    for (int i = 0; i < 4096; i++) numbers[i] = real(&s);
    const uint32_t counts[12] = {[4] = 3, 3, 3, [8] = 1, 20, 22};
    const float wide[2] = {.1f, .3f}, gives[2] = {.1f, 1.f};
    memcpy(fire, counts, sizeof counts);
    memcpy(&fire[3], &wide[0], 4); memcpy(&fire[7], &wide[1], 4); memcpy(&fire[11], &wide[0], 4);
    memcpy(&fire[15], gives, sizeof gives); fire[18] = 27;
    memcpy(&fire[20], &gives[1], 4);
    memcpy(&fire[22], numbers, 27 * 7 * 4);
    for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) nearest[i][k] = next(&s) % 5;
    glass = material_plain();
    glass.glass = 1.f; glass.rough = .3f;
    material_ready(&own, &glass, 2);
}

static void spoilt(uint32_t n) {
    uint64_t sum = 0;
    uint32_t well = 0;
    Wrong w;
    // With programs kept in a folder, and that folder's file spoilt now and then.
    char dir[] = "/tmp/gpu-test-XXXXXX", path[4096] = "", cmd[64];
    must(mkdtemp(dir) != NULL, "a folder");
    gpu_keep_in(dir);
    open_fake(NOTHING, -1, VK_SUCCESS);
    for (uint32_t i = 0; i < n; i++) {
        fake.want = i % 3 * 50;
        if (i % 10 == 9) { gpu_through(FAKE); nothing_left(); snprintf(cmd, sizeof cmd, "%s", dir); DIR *d = opendir(cmd); for (struct dirent *e; (e = readdir(d));) if (e->d_name[0] != '.') snprintf(path, sizeof path, "%s/%s", dir, e->d_name); closedir(d); must(path[0], "programs are kept"); FILE *f = fopen(path, i % 20 == 9 ? "w" : "r+"); must(f != NULL, "it opens"); fputs("spoilt", f); fclose(f); }
        well += draw(i * 7 + 1, i % 2, &sum, &w);
        if (getenv("SAY") && w.why[0]) fprintf(stderr, "%u: %s\n", i, w.why);
        w.why[0] = 0;
    }
    if (getenv("SAY")) fprintf(stderr, "%u programs run, %u trees grown\n", (unsigned)fake.steps_run, (unsigned)fake.builds);        // by how fast it went
    nothing_left();
    gpu_keep_in(NULL);
    remove(path); rmdir(dir);
    printf("%u of %u pictures drawn: %016llx\n", well, n, (unsigned long long)sum);
    must(well * 2 > n, "most are drawn");
}
static void fails(uint32_t every) {
    static const VkResult how[3] = {VK_ERROR_OUT_OF_DEVICE_MEMORY, VK_ERROR_DEVICE_LOST, VK_TIMEOUT};
    uint64_t sum = 0, which = 0;                 // which call it is hangs on how fast it goes, so what was said of it is not in the end's line
    uint32_t bad = 0, all = 0;
    for (uint32_t seed = 3; seed < 6; seed++) for (int k = 0; k < 3; k++) {
        Wrong w;
        open_fake(NOTHING, -1, VK_SUCCESS);
        fake.want = 50;
        must(draw(seed, false, &sum, &w), "it is drawn when nothing goes wrong");
        long calls = fake.calls;
        nothing_left();
        for (long at = (long)seed % every; at < calls; at += every) {
            open_fake(NOTHING, at, how[k]);
            w.why[0] = 0;
            bool is = draw(seed, false, &which, &w);
            all++;
            bad += !is;
            // The next picture is drawn by a card opened anew, or by the same one if no harm was done to it; the last says what was wrong.
            Wrong again;
            fake.fail_at = -1;
            if (!fake.stuck && !draw(seed, false, &which, &again) && !strstr(again.why, "graphics card")) must(false, again.why);
            nothing_left();
        }
    }
    if (getenv("SAY")) fprintf(stderr, "%u calls went wrong, %u pictures were for the processor then\n", all, bad);
    must(all > 50 && bad * 2 > all, "they do go wrong");
    printf("each call that can go wrong did, each in its turn, and all was let go of: %016llx\n", (unsigned long long)sum);
}
static bool never(void *of) { (void)of; return true; }
static void said(const char *what, const char *part_, bool is, const Wrong *w) { printf("%s: %s\n", what, is ? "drawn" : w->why); must(!is && strstr(w->why, part_), what); }
/// A tree over the last points and corners of a list: nothing past them is the card's to read.
static void last_point(void) {
    static const float at[9] = {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f};
    static const uint32_t corners[3] = {0, 1, 2};
    Vk v;
    Wrong w;
    open_fake(NOTHING, -1, VK_SUCCESS);
    must(vk_open(&v, true, f_GetInstanceProcAddr, &w), w.why);
    VkRoom p = vk_room(&v, sizeof at, VK_LISTS), c = vk_room(&v, sizeof corners, VK_LISTS);
    vk_write(&v, &p, 0, at, sizeof at);
    vk_write(&v, &c, 0, corners, sizeof corners);
    VkGrow g = {.parts = {{.at = p.at, .corners = c.at, .points = 3, .faces = 1, .solid = true}}, .n = 1};
    VkTree t = vk_tree(&v, g.parts, 1, 0);
    g.tree = &t;
    vk_grow(&v, &g, 1);
    must(vk_wait(&v, vk_send(&v), 1.) && fake.builds == 1, "a tree over three points");
    vk_fell(&v, &t); vk_let(&v, &p); vk_let(&v, &c);
    vk_close(&v);
}
static void crowd(void) {
    Mem m;
    Set o;
    GpuDone d;
    Wrong w;
    uint32_t s = 3;
    mem_open(&m);
    set(&m, &o, &s, false);
    Thing *t = &o.job.moments.p[o.job.moments.n / 2].p[0];
    t->mats.n = 0;
    Twin one_ = {0};
    for (int k = 0; k < 3; k++) one_.xf.m[k][k] = 1.f;
    for (int i = 0; i < 120000; i++) PUSH(&m, t->many, one_);
    open_fake(FEW_THINGS, -1, VK_SUCCESS);
    for (int k = 0; k < 4; k++) must(!gpu_film(&m, &o.job, &d, &w) && strstr(w.why, "a list of 9 MB is more than"), w.why);
    mem_close(&m);
}
static void words(void) {
    Wrong w;
    uint64_t sum = 0;
    char name[256];
    open_fake(NO_CARD, -1, VK_SUCCESS); said("no card", "there is no graphics card", draw(3, false, &sum, &w), &w); said("its name", "there is no graphics card", gpu_name(name, &w), &w);
    open_fake(OLD, -1, VK_SUCCESS); said("an old driver", "there is no graphics card", draw(3, false, &sum, &w), &w);
    open_fake(NO_CALL, -1, VK_SUCCESS); said("one call less", "vkCmdFillBuffer", draw(3, false, &sum, &w), &w);
    open_fake(SMALL_LISTS, -1, VK_SUCCESS); said("small lists", "MB", draw(3, false, &sum, &w), &w);
    open_fake(ENDLESS, -1, VK_SUCCESS); fake.want = 50; said("samples without end", "no end", draw(3, false, &sum, &w), &w);
    open_fake(TOO_MANY, -1, VK_SUCCESS); fake.want = 0; said("more than asked", "more samples came", draw(3, false, &sum, &w), &w);
    open_fake(SMALL_GROUPS, -1, VK_SUCCESS); said("small groups", "follows no rays", draw(3, false, &sum, &w), &w);
    // What is too large for its programs is no fault of the card: it is not taken for lost, however often.
    crowd();
    last_point();
    open_fake(NOTHING, -1, VK_SUCCESS);
    Mem mem, *m = &mem;
    mem_open(m);
    for (int k = 0; k < 8; k++) {
        Set o;
        uint32_t s = 3;
        set(m, &o, &s, false);
        GpuDone d;
        const char *part_ = "";
        GpuOpens none = {0};
        Stop stop = {never, NULL};
        Things *mid = &o.job.moments.p[o.job.moments.n / 2];
        Thing *t = &mid->p[0];
        Material a = stuff(10, &s);
        switch (k) {
            case 0: o.shot.size[0] = 0; part_ = "no size"; break;
            case 1: o.shot.size[0] = o.shot.size[1] = 60000; part_ = "more pixels"; break;
            case 2: o.shot.size[0] = o.shot.size[1] = 12000; o.job.most = 64 << 20; part_ = "needs more than"; break;
            case 3: o.job.opens = &none; PUSH(m, t->mats, a); part_ = "not told of"; break;
            case 4: o.job.stop = &stop; part_ = "nobody waits"; break;
            case 5: o.air.n = 9; o.air.haze = NULL; o.job.air = &o.air; part_ = "more than 8 clouds"; break;
            case 6: { Twin w2 = {0}; w2.xf.m[0][0] = -1.f; w2.xf.m[1][1] = w2.xf.m[2][2] = 1.f; PUSH(m, t->many, w2); part_ = "mirrored"; break; }
            default: o.job.most = 1 << 20; part_ = "MB"; break;
        }
        bool is = gpu_film(m, &o.job, &d, &w);
        said("a picture it cannot draw", part_, is, &w);
    }
    mem_close(m);
    nothing_left();
    printf("each in its words\n");
}
static void *one(void *of) {
    uint64_t sum = 0;
    Wrong w;
    uint32_t i = (uint32_t)(uintptr_t)of;
    for (uint32_t k = 0; k < 4; k++) if (!draw(i * 4 + k, false, &sum, &w)) must(strstr(w.why, "program ends") || strstr(w.why, "it ") || strstr(w.why, "its "), w.why);
    return NULL;
}
static void many(uint32_t n) {
    pthread_t t[16];
    open_fake(NOTHING, -1, VK_SUCCESS);
    fake.want = 50;
    if (n > 16) n = 16;
    for (uint32_t i = 0; i < n; i++) must(!pthread_create(&t[i], NULL, one, (void *)(uintptr_t)(i + 1)), "a thread");
    // Whether it is open is asked in the midst of it all, with no lock.
    uint32_t open_too = 0;
    for (int k = 0; k < 4000; k++) { open_too += gpu_open(); usleep(100); }
    must(open_too > 0, "it was open");
    const char *was = gpu_rest();
    must(!strcmp(was, "let go of") || !strcmp(was, "not in use") || !strcmp(was, "at rest"), was);
    for (uint32_t i = 0; i < n; i++) pthread_join(t[i], NULL);
    uint64_t sum = 0;
    Wrong w;
    must(!draw(1, false, &sum, &w) && strstr(w.why, "the program ends"), "none is drawn after the end");
    for (int k = 0; k < KINDS; k++) must(!fake.alive[k], "all of it let go of");
    printf("%u threads, and an end\n", n);
}
static void shares(uint32_t n) {
    const int file = memfd_create("shared", 0);
    _Atomic int *in = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    must(file >= 0 && in != MAP_FAILED, "a file");
    pid_t all[16];
    if (n > 16) n = 16;
    fflush(stdout);
    for (uint32_t i = 0; i < n; i++) if (!(all[i] = fork())) {
        open_fake(NOTHING, -1, VK_SUCCESS);
        gpu_shared(file);
        for (int k = 0; k < 30; k++) {
            Wrong w;
            GpuCard *c = gpu_hold(NULL, &w);
            must(c != NULL, "it has the card");
            if (in[0]++) _exit(7);
            usleep(500);
            // The first dies with it: nobody waits for ever.
            if (!i && k == 9) { in[0] = 0; in[1] = 1; _exit(9); }
            in[0]--;
            gpu_let(c);
        }
        _exit(0);
    }
    for (uint32_t i = 0; i < n; i++) { int is; must(waitpid(all[i], &is, 0) == all[i] && WIFEXITED(is) && WEXITSTATUS(is) == (i ? 0 : 9), "one at a time"); }
    must(in[1] == 1, "one died");
    for (int i = 0; i < 3; i++) {
        const pid_t p = fork();
        if (!p) {
            Wrong w = {{0}};
            open_fake(NOTHING, -1, VK_SUCCESS);
            gpu_shared(file);
            GpuCard *c = gpu_hold(NULL, &w);
            if (i == 2) _exit(!c && strstr(w.why, "lost twice") ? 0 : 1);
            if (!c) _exit(2);
            c->vk.bad = c->vk.lost = true;
            gpu_let(c);
            _exit(0);
        }
        int is;
        must(waitpid(p, &is, 0) == p && WIFEXITED(is) && !WEXITSTATUS(is), "lost twice, and left alone");
    }
    close(file);
    munmap((void *)in, 4096);
    printf("%u programs, one card: one at a time, one died with it, and lost twice it is left alone\n", n);
}
static void card(void) {
#ifdef WATCHED
    fprintf(stderr, "the driver is not built for this checker, so the real card is not asked here: c/against.sh gpu does, with CHECK=1 for memory\n");
#else
    // One at a time: the other compiler's test may be at it.
    int lock = open(__FILE__, O_RDONLY);
    if (lock >= 0) flock(lock, LOCK_EX);
    char name[256];
    Wrong w;
    uint64_t sum[2] = {0};
    if (!gpu_name(name, &w)) { fprintf(stderr, "NOT TESTED on a card: %s\n", w.why); if (lock >= 0) close(lock); printf("the card, if there is one: see what was said of it\n"); return; }
    fprintf(stderr, "on %s\n", name);
    plain = true;
    for (int k = 0; k < 2; k++) for (uint32_t i = 0; i < 2; i++) must(draw(40 + i, false, &sum[k], &w), w.why);
    must(sum[0] == sum[1], "the same picture is the same the second time");
    gpu_through(NULL);
    must(!vk_checked(), "Vulkan's checker finds nothing, at the card's end neither");
    fprintf(stderr, "2 pictures, twice: %016llx\n", (unsigned long long)sum[0]);
    if (lock >= 0) close(lock);
#endif
    printf("the card, if there is one: see what was said of it\n");
}
static void checked(uint32_t n, uint32_t from) {
    char name[256];
    Wrong w;
    uint64_t sum = 0;
    uint32_t well = 0;
    must(gpu_name(name, &w), w.why);
    for (uint32_t i = from; i < from + n; i++) {
        double at = shoot_now();
        w.why[0] = 0;
        bool is = draw(i * 7 + 1, false, &sum, &w);
        well += is;
        fprintf(stderr, "%u: %.1f s %s\n", i, shoot_now() - at, is ? "drawn" : w.why);
    }
    gpu_through(NULL);
    must(!vk_checked(), "Vulkan's checker finds nothing");
    printf("%u of %u drawn on %s: %016llx\n", well, n, name, (unsigned long long)sum);
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "spoilt";
    uint32_t n = argc > 2 ? (uint32_t)atoi(argv[2]) : 20;
    if (strcmp(what, "card") && strcmp(what, "checked")) unsetenv("RELAY_ART_GPU");       // the made-up card is used though the machine's own is to be left alone
    ready();
    if (!strcmp(what, "spoilt")) spoilt(n);
    else if (!strcmp(what, "fails")) fails(n ? n : 1);
    else if (!strcmp(what, "words")) words();
    else if (!strcmp(what, "many")) many(n);
    else if (!strcmp(what, "shares")) shares(n);
    else if (!strcmp(what, "card")) card();
    else if (!strcmp(what, "checked")) checked(n, argc > 3 ? (uint32_t)atoi(argv[3]) : 0);
    else return 2;
    return 0;
}
