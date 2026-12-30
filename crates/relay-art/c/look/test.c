// The C by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test said 1       the names there are, colours to what an eye sees and back, palettes, the one picture of swatches
//   test made <n>     things of n lucks in every look, whole and far away, on one thread and on several: the same to the last bit, whole, and each
//                     with what its look promises: cubes on their net, few triangles, one material, a line round it turned outside in
//   test body <n>     a limb of three bones in every look: each point still hangs on what it hung on, and its face still moves
//   test flat 1       ground, a box and a sleeve: whole and level in every look, with backs where one sees them and no inside where nobody does
//   test odd <n>      things that are nothing, flat, one triangle, as large as a hill or as small as a grain, and options at both their ends
//   test race <n>     n threads that each give a look at once
// run: said 1
// run: made 2
// run: body 1
// run: flat 1
// run: odd 4
// threads: race 3
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "look/in.h"
#include "file/png.h"

#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); exit(1); } while (0)
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
static float luck(uint32_t *s, float a, float b) { *s = *s * 1664525u + 1013904223u; return a + (b - a) * (float)(*s >> 8) / 16777216.f; }

// ---- things to be given a look
typedef struct { Mem *m; Guised g; V3s at; Tris tris; Ids mat, part; V2s uv; } Heap;
static void face(Heap *h, uint32_t a, uint32_t b, uint32_t c, uint32_t mat, uint32_t part) {
    static const V2 UV[3] = {{{.1f, .1f}}, {{.9f, .1f}}, {{.5f, .9f}}};
    PUSH(h->m, h->tris, ((Tri){{a, b, c}}));
    PUSH(h->m, h->mat, mat);
    PUSH(h->m, h->part, part);
    for (int k = 0; k < 3; k++) PUSH(h->m, h->uv, UV[k]);
}
static void block(Heap *h, V3 lo, V3 hi, uint32_t mat, uint32_t part) {
    static const uint32_t F[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    const uint32_t a = (uint32_t)h->at.n;
    for (int i = 0; i < 8; i++) PUSH(h->m, h->at, v3(i & 1 ? hi.c[0] : lo.c[0], i & 2 ? hi.c[1] : lo.c[1], i & 4 ? hi.c[2] : lo.c[2]));
    for (int i = 0; i < 12; i++) face(h, a + SPOT(F, i)[0], a + SPOT(F, i)[1], a + SPOT(F, i)[2], mat, part);
}
/// A round thing about an axis that stands: of `rows` rings of `round` points, its width by `wide` of how high a ring is, 0 to 1.
static void spun(Heap *h, V3 foot, float high, float (*wide)(float), float by, uint32_t rows, uint32_t round_, uint32_t mat, uint32_t part) {
    const uint32_t a = (uint32_t)h->at.n;
    PUSH(h->m, h->at, foot);
    for (uint32_t j = 0; j < rows; j++) for (uint32_t i = 0; i < round_; i++) {
        const float t = ((float)j + .5f) / (float)rows, w = wide(t) * by, turn = 6.2831853f * (float)i / (float)round_;
        PUSH(h->m, h->at, add(foot, v3(w * cosf(turn), w * sinf(turn), t * high)));
    }
    const uint32_t top = (uint32_t)h->at.n;
    PUSH(h->m, h->at, add(foot, v3(0.f, 0.f, high)));
    for (uint32_t i = 0; i < round_; i++) {
        const uint32_t k = (i + 1) % round_;
        face(h, a, a + 1 + k, a + 1 + i, mat, part);
        for (uint32_t j = 0; j + 1 < rows; j++) { const uint32_t p = a + 1 + j * round_; face(h, p + i, p + k, p + round_ + i, mat, part); face(h, p + k, p + round_ + k, p + round_ + i, mat, part); }
        face(h, a + 1 + (rows - 1) * round_ + i, a + 1 + (rows - 1) * round_ + k, top, mat, part);
    }
}
static float belly(float t) { return .8f + .5f * t * (1.f - t); }
static float ball(float t) { return sqrtf(mostf(t * (1.f - t), 0.f)) * 2.f; }
static void done(Heap *h, const char *name, const char *const *mats, size_t n) {
    h->g.name = name;
    h->g.mesh = mesh_of_tris(h->m, h->at, h->tris);
    for (size_t i = 0; i < n; i++) PUSH(h->m, h->g.mats, mats[i]);
    guise_onto_normals(h->m, &h->g.mesh, 40.f);
    if (!mesh_set(h->m, &h->g.mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = h->mat}) || !mesh_set(h->m, &h->g.mesh, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = h->part}) || !mesh_set(h->m, &h->g.mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = h->uv})) SAY("no thing");
}
static const char *const MATS[] = {"Oak", "Iron", "Glass", "Leaf"};
/// A cask, a chest, a pane, a bush, by luck; painted or not.
static Guised thing(Mem *m, uint32_t seed) {
    Heap h = {.m = m};
    uint32_t s = seed * 7919u + 3u;
    // One number by luck a line: the order in which a call's own are worked out is each compiler's.
    const float high = luck(&s, .6f, 1.f), by = luck(&s, .25f, .4f), long_ = luck(&s, 1.2f, 1.6f), tall = luck(&s, .3f, .6f);
    spun(&h, v3(0.f, 0.f, 0.f), high, belly, by, 14, 28, 0, 0);
    spun(&h, v3(0.f, 0.f, .25f), .05f, belly, .42f, 2, 28, 1, 1);
    block(&h, v3(.8f, -.3f, 0.f), v3(long_, .3f, tall), 0, 2);
    if (seed & 1) block(&h, v3(.8f, .5f, 0.f), v3(1.4f, .52f, .6f), 2, 3);
    if (seed & 2) for (int i = 0; i < 160; i++) {
        const float x = luck(&s, -1.4f, -.6f), y = luck(&s, -.4f, .4f), z = luck(&s, .6f, 1.4f); const V3 p = v3(x, y, z);
        const uint32_t a = (uint32_t)h.at.n;
        PUSH(m, h.at, p); PUSH(m, h.at, add(p, v3(luck(&s, .03f, .08f), 0.f, .02f))); PUSH(m, h.at, add(p, v3(0.f, luck(&s, .03f, .08f), .06f)));
        face(&h, a, a + 1, a + 2, 3, 4);
    }
    done(&h, "SM_Thing", MATS, 4);
    RStuff glass = {.name = recipe_words("Glass"), .glass = .9, .sheer = .8}, leaf = {.name = recipe_words("Leaf")};
    leaf.leaf.is = true; leaf.leaf.v = LEAFAGE_BROAD;
    PUSH(m, h.g.worn, glass);
    PUSH(m, h.g.worn, leaf);
    if (seed % 3 == 0) {
        Bytes px = {0}, orm = {0};
        for (int i = 0; i < 64 * 64; i++) { const bool x = (i / 8 + i / 512) & 1; PUSH(m, px, x ? 180 : 120); PUSH(m, px, x ? 120 : 80); PUSH(m, px, 60); PUSH(m, orm, 220); PUSH(m, orm, 180); PUSH(m, orm, 0); }
        GuiseSheet sheet = {.material = "Oak", .size = 64};
        sheet.pic[GUISE_COLOR] = guise_tone_png(m, px.p, 64, 3, true);
        sheet.pic[GUISE_ORM] = guise_tone_png(m, orm.p, 64, 3, false);
        PUSH(m, h.g.sheets, sheet);
    }
    return h.g;
}
static void tint(const void *of, const RStuffs *worn, const char *mat, V3 *color, float *rough, float *metal, V3 *glow) {
    (void)of; (void)worn; (void)glow;
    *color = !strcmp(mat, "Iron") ? v3(.1f, .1f, .12f) : !strcmp(mat, "Leaf") ? v3(.08f, .2f, .03f) : v3(.35f, .2f, .08f);
    *rough = .6f; *metal = !strcmp(mat, "Iron") ? 1.f : 0.f;
}
static const GuiseHelp HELP = {NULL, tint};

// ---- whether what came is whole
static const Data *layer(const Guised *g, const char *name, uint32_t kind, uint32_t by) {
    const Layer *l = mesh_layer(&g->mesh, name);
    return l && l->data.kind == kind && l->by == by && data_len(&l->data) == mesh_len(&g->mesh, by) ? &l->data : NULL;
}
static void sound(const Guised *g, const char *said) {
    const size_t n = faces_of(&g->mesh);
    if (!n) SAY("%s: nothing is left", said);
    if (g->mesh.corners.n != n * 3) SAY("%s: it is not all of triangles", said);
    for (size_t i = 0; i < g->mesh.at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(g->mesh.at.p[i].c[k])) SAY("%s: point %zu is nowhere", said, i);
    for (size_t i = 0; i < g->mesh.corners.n; i++) if (g->mesh.corners.p[i] >= g->mesh.at.n) SAY("%s: a corner of no point", said);
    const Data *way = layer(g, "normal", OF_V3, BY_CORNER), *uv = layer(g, "uv", OF_V2, BY_CORNER), *mat = layer(g, "mat", OF_U32, BY_FACE);
    if (!way || !uv || !mat) SAY("%s: it has no %s", said, !way ? "normals" : !uv ? "place in a picture" : "materials");
    for (size_t i = 0; i < way->v3.n; i++) if (fabsf(len(way->v3.p[i]) - 1.f) > .02f) SAY("%s: a normal of length %.3f", said, (double)len(way->v3.p[i]));
    for (size_t i = 0; i < uv->v2.n; i++) if (!isfinite(uv->v2.p[i].c[0]) || !isfinite(uv->v2.p[i].c[1])) SAY("%s: a corner lies nowhere in the picture", said);
    for (size_t i = 0; i < mat->u32.n; i++) if (mat->u32.p[i] >= g->mats.n) SAY("%s: a face of no material", said);
    if (g->hangs.n && g->hangs.n != g->mesh.at.n) SAY("%s: %zu points hang and there are %zu", said, g->hangs.n, g->mesh.at.n);
    for (size_t i = 0; i < g->sheets.n; i++) {
        const GuiseSheet *s = &g->sheets.p[i];
        Mem own; Png p = {0}; Wrong w;
        mem_open(&own);
        if (!s->pic[GUISE_COLOR].n) SAY("%s: %s has no colours", said, s->material);
        for (int k = 0; k < GUISE_PICS; k++) if (s->pic[k].n && (!png_rgba(&own, s->pic[k].p, s->pic[k].n, &p, &w) || p.wide != s->size || p.high != s->size)) SAY("%s: a picture of %s is none", said, s->material);
        mem_close(&own);
    }
}
static uint64_t of_all(const Guised *g) {
    uint64_t h = 14695981039346656037u;
    h = hashed(h, g->mesh.at.p, g->mesh.at.n * sizeof *g->mesh.at.p);
    h = hashed(h, g->mesh.corners.p, g->mesh.corners.n * sizeof *g->mesh.corners.p);
    const Data *uv = layer(g, "uv", OF_V2, BY_CORNER);
    if (uv) h = hashed(h, uv->v2.p, uv->v2.n * sizeof *uv->v2.p);
    for (size_t i = 0; i < g->sheets.n; i++) for (int k = 0; k < GUISE_PICS; k++) h = hashed(h, g->sheets.p[i].pic[k].p, g->sheets.p[i].pic[k].n);
    for (size_t i = 0; i < g->mats.n; i++) h = hashed(h, g->mats.p[i], strlen(g->mats.p[i]));
    return h;
}
static RGuise look_of(int k) { RGuise l; if (!guise_usual(recipe_words(guise_names[k]), &l)) SAY("there is no %s", guise_names[k]); if (l.size == 0 && k != GUISE_VOXEL) l.size = 128; return l; }
static size_t made(uint32_t n, unsigned threads) {
    size_t all = 0;
    for (uint32_t seed = 0; seed < n; seed++) for (int k = 1; k < GUISE_KINDS; k++) for (int far = 0; far < 2; far++) {
        Mem m;
        mem_open(&m);
        const RGuise look = look_of(k);
        const Guised from = thing(&m, seed + 1);
        char said[80];
        snprintf(said, sizeof said, "%s, luck %u%s", guise_names[k], seed + 1, far ? ", far off" : "");
        if (far && !guise_swatched((GuiseIs)k)) { mem_close(&m); continue; }
        Guised a, b;
        const char *why = guise_onto(&m, &look, &from, far ? .3f : 1.f, &HELP, 1, &a);
        if (why) SAY("%s: %s", said, why);
        sound(&a, said);
        if ((why = guise_onto(&m, &look, &from, far ? .3f : 1.f, &HELP, threads, &b))) SAY("%s: %s", said, why);
        if (of_all(&a) != of_all(&b)) SAY("%s: %u threads make another thing than one", said, threads);
        const size_t tris = faces_of(&a.mesh);
        if (guise_swatched((GuiseIs)k)) {
            const Data *mat = layer(&a, "mat", OF_U32, BY_FACE);
            if (a.sheets.n != 1 || strcmp(a.sheets.p[0].material, "M_Palette")) SAY("%s: its colours lie not in the one picture", said);
            for (size_t f = 0; f < tris; f++) if (strcmp(AT(a.mats, mat->u32.p[f]), "M_Palette") && strcmp(AT(a.mats, mat->u32.p[f]), "Glass")) SAY("%s: a face of %s", said, a.mats.p[mat->u32.p[f]]);
        }
        if (k == GUISE_LOWPOLY && !far && tris * 5 > faces_of(&from.mesh) * 4) SAY("%s: %zu triangles of %zu are not few", said, tris, faces_of(&from.mesh));
        if (k == GUISE_VOXEL) {
            const float cell = (float)look.cell * (far ? 2.f : 1.f);
            for (size_t i = 0; i < a.mesh.at.n; i++) for (int c = 0; c < 3; c++) { const float x = a.mesh.at.p[i].c[c] / cell; if (fabsf(x - roundf(x)) > 1e-3f) SAY("%s: a corner at %.4f is on no net of %.2f", said, (double)a.mesh.at.p[i].c[c], (double)cell); }
        }
        guise_dressed(&m, &look, &a);
        guise_inked(&m, &look, &a, threads);
        sound(&a, said);
        const size_t with = faces_of(&a.mesh) - tris;
        if ((k == GUISE_TOON) != (with > 0)) SAY("%s: %zu triangles of a line", said, with);
        if (k == GUISE_TOON) {
            // The line is a shell that faces inward: its room is less than nothing.
            const Data *mat = layer(&a, "mat", OF_U32, BY_FACE);
            double room = 0.;
            for (uint32_t f = 0; f < faces_of(&a.mesh); f++) if (!strcmp(AT(a.mats, mat->u32.p[f]), "M_Ink")) { const Tri3 t = guise_tone_tri(&a.mesh, f); room += (double)dot(t.p[0], cross(t.p[1], t.p[2])) / 6.; }
            if (!(room < 0.)) SAY("%s: its line holds %.4f, and is to be turned outside in", said, room);
            bool bands = false, ink = false;
            for (size_t i = 0; i < a.worn.n; i++) { bands |= a.worn.p[i].bands > 0; ink |= a.worn.p[i].ink; }
            if (!bands || !ink) SAY("%s: no engine is told of its %s", said, bands ? "line" : "steps of light");
        }
        all += faces_of(&a.mesh);
        mem_close(&m);
    }
    return all;
}

// ---- a body
static Guised limb(Mem *m) {
    Heap h = {.m = m};
    spun(&h, v3(0.f, 0.f, 0.f), 1.5f, belly, .16f, 40, 24, 0, 0);
    spun(&h, v3(0.f, 0.f, 1.5f), .3f, ball, .15f, 16, 24, 0, 0);
    spun(&h, v3(-.06f, -.13f, 1.63f), .05f, ball, .025f, 8, 12, 1, 1);
    spun(&h, v3(.06f, -.13f, 1.63f), .05f, ball, .025f, 8, 12, 1, 1);
    done(&h, "SK_Limb", MATS, 4);
    Guised g = h.g;
    static const float FROM_[3] = {0.f, .75f, 1.5f};
    for (uint32_t i = 0; i < 3; i++) { PUSH(m, g.joints, v3(0.f, 0.f, FROM_[i])); PUSH(m, g.parents, i ? i - 1 : UINT32_MAX); PUSH(m, g.stiff, 1); PUSH(m, g.fine, i == 2); }
    GuiseMoves wink = {0};
    for (uint32_t i = 0; i < g.mesh.at.n; i++) {
        const float z = g.mesh.at.p[i].c[2];
        GuiseHang x = {0};
        x.c[0].bone = z < .75f ? 0 : z < 1.5f ? 1 : 2; x.c[0].by = 1.f;
        PUSH(m, g.hangs, x);
        if (z > 1.6f) PUSH(m, wink, ((GuiseMove){i, {{0.f, -.02f, 0.f}}}));
    }
    PUSH(m, g.morphs, wink);
    return g;
}
/// An arm of one of a crowd, thinner than the cubes he is made of from afar and aslant to the net, is there from shoulder to hand.
static void thin_arm(void) {
    static const float WIDE[] = {.020f, .027f, .035f}; Mem m;
    for (int k = 0; k < 12; k++) {
        mem_open(&m);
        Heap h = {.m = &m}; const float slant = .5f + .07f * (float)k; const V3 from = v3(.16f + .013f * (float)k, .02f * (float)(k % 5), 1.4f), way = v3(sinf(slant), 0.f, -cosf(slant));
        block(&h, v3(-.16f, -.1f, 0.f), v3(.16f, .1f, 1.5f), 0, 0);
        const uint32_t first = (uint32_t)h.at.n;
        spun(&h, v3(0.f, 0.f, 0.f), .55f, belly, SPOT(WIDE, k % 3), 12, 12, 0, 1);
        for (size_t i = first; i < h.at.n; i++) { const V3 p = h.at.p[i]; h.at.p[i] = add(from, add(mul(way, p.c[2]), add(mul(v3(cosf(slant), 0.f, sinf(slant)), p.c[0]), v3(0.f, p.c[1], 0.f)))); }
        done(&h, "SK_Arm", MATS, 1);
        Guised g = h.g, o;
        for (uint32_t i = 0; i < 2; i++) { PUSH(&m, g.joints, i ? from : v3(0.f, 0.f, 0.f)); PUSH(&m, g.parents, i ? 0 : UINT32_MAX); PUSH(&m, g.stiff, 1); PUSH(&m, g.fine, 0); }
        for (uint32_t i = 0; i < g.mesh.at.n; i++) { GuiseHang x = {0}; x.c[0].bone = i >= first; x.c[0].by = 1.f; PUSH(&m, g.hangs, x); }
        PUSH(&m, g.sheets, ((GuiseSheet){.material = MATS[0], .size = 64, .tint = true}));
        const RGuise l = look_of(GUISE_VOXEL); const char *why = guise_onto(&m, &l, &g, .05f, &HELP, 2, &o);
        if (why) SAY("an arm from afar: %s", why);
        Tri3s t = {0};
        for (uint32_t f = 0; f < faces_of(&o.mesh); f++) PUSH(&m, t, guise_tone_tri(&o.mesh, f));
        const Bvh tree = bvh_new(&m, t, 1);
        for (int i = 1; i < 10; i++) { Near n; if (!bvh_nearest(&tree, add(from, mul(way, .05f * (float)i)), .075f, &n)) SAY("an arm of %.0f mm from afar ends %d cm from its shoulder", (double)(SPOT(WIDE, k % 3) * 2600.f), 5 * i); }
        mem_close(&m);
    }
}
static size_t body(uint32_t n) {
    size_t all = 0;
    thin_arm();
    (void)n;
    for (int k = 1; k < GUISE_KINDS; k++) {
        Mem m;
        mem_open(&m);
        const RGuise look = look_of(k);
        const Guised from = limb(&m);
        Guised a;
        const char *why = guise_onto(&m, &look, &from, 1.f, &HELP, 4, &a);
        if (why) SAY("a body, %s: %s", guise_names[k], why);
        sound(&a, guise_names[k]);
        if (a.hangs.n != a.mesh.at.n) SAY("a body, %s: it hangs on nothing", guise_names[k]);
        size_t off = 0;
        for (size_t i = 0; i < a.hangs.n; i++) {
            float sum = 0.f, mid = 0.f;
            for (int c = 0; c < GUISE_HANGS; c++) { if (a.hangs.p[i].c[c].bone > 2) SAY("a body, %s: a bone that is not there", guise_names[k]); sum += a.hangs.p[i].c[c].by; mid += a.hangs.p[i].c[c].by * (float)a.hangs.p[i].c[c].bone; }
            if (fabsf(sum - 1.f) > .01f) SAY("a body, %s: point %zu hangs by %.3f", guise_names[k], i, (double)sum);
            const float z = a.mesh.at.p[i].c[2], want = z < .75f ? 0.f : z < 1.5f ? 1.f : 2.f;
            off += fabsf(mid - want) > .5f && fabsf(z - .75f) > .08f && fabsf(z - 1.5f) > .08f;
        }
        if (off) SAY("a body, %s: %zu points hang on another bone than what they came from", guise_names[k], off);
        if (k == GUISE_VOXEL) {
            // Two eyes, as dark as nothing else of it, are told apart in cubes.
            const Hues h = guise_hue_all(&look);
            const V2 dark = guise_hue_place(guise_hue_nearest(&h, (Lab){.20f, .008f, .012f}), FINISH_GLOSS);
            const Data *uv = layer(&a, "uv", OF_V2, BY_CORNER);
            bool side[2] = {false, false};
            for (size_t c = 0; c < uv->v2.n; c++) if (uv->v2.p[c].c[0] == dark.c[0] && uv->v2.p[c].c[1] == dark.c[1]) side[AT(a.mesh.at, a.mesh.corners.p[c]).c[0] > 0.f] = true;
            if (!side[0] || !side[1]) SAY("a body in cubes has no eyes");
        } else if (a.morphs.n != 1 || !a.morphs.p[0].n) SAY("a body, %s: its face moves no more", guise_names[k]);
        all += faces_of(&a.mesh);
        mem_close(&m);
    }
    return all;
}

// ---- odd ones
static size_t odd(uint32_t n) {
    size_t kept = 0;
    for (uint32_t seed = 0; seed < n; seed++) for (int what = 0; what < 6; what++) for (int k = 1; k < GUISE_KINDS; k++) {
        Mem m;
        mem_open(&m);
        uint32_t s = seed * 31u + (uint32_t)(what * 7 + k);
        Heap h = {.m = &m};
        if (what == 1) { PUSH(&m, h.at, v3(0.f, 0.f, 0.f)); PUSH(&m, h.at, v3(1.f, 0.f, 0.f)); PUSH(&m, h.at, v3(0.f, 0.f, 1.f)); face(&h, 0, 1, 2, 0, 0); }
        if (what == 2) block(&h, v3(0.f, 0.f, 0.f), v3(1.f, 1.f, 0.f), 0, 0);
        if (what == 3) block(&h, v3(-40.f, -30.f, 0.f), v3(40.f, 30.f, luck(&s, 1.f, 20.f)), 0, 0);
        if (what == 4) block(&h, v3(0.f, 0.f, 0.f), v3(.0004f, .0003f, luck(&s, .0001f, .001f)), 0, 0);
        if (what == 5) { PUSH(&m, h.at, v3(.5f, .5f, .5f)); face(&h, 0, 0, 0, 0, 0); face(&h, 0, 0, 0, 1, 0); }
        done(&h, "SM_Odd", MATS, seed & 1 ? 4 : 1);
        if (!(seed & 1)) for (size_t f = 0; f < h.mat.n; f++) AT(h.mat, f) = 0;
        RGuise look = look_of(k);
        look.detail = seed & 2 ? 20. : .1;
        if (look.cell > 0.) look.cell = seed & 2 ? .5 : .02;
        look.size = seed & 2 ? 16 : 64;
        look.steps = seed & 2 ? 8 : 2;
        Guised a;
        const char *why = guise_onto(&m, &look, &h.g, seed & 1 ? 1.f : .02f, &HELP, 2, &a);
        if (what == 0 && !why) SAY("%s: a thing of nothing was made", guise_names[k]);
        if (!why) { guise_dressed(&m, &look, &a); guise_inked(&m, &look, &a, 2); for (size_t i = 0; i < a.mesh.at.n; i++) for (int c = 0; c < 3; c++) if (!isfinite(a.mesh.at.p[i].c[c])) SAY("%s, odd %d: a point that is nowhere", guise_names[k], what); kept++; }
        else if (strlen(why) < 12) SAY("%s: `%s` is no reason", guise_names[k], why);
        mem_close(&m);
    }
    return kept;
}

// ---- words and colours
static void said(void) {
    Mem m;
    mem_open(&m);
    RGuise l;
    if (guise_usual(recipe_words("nosuch"), &l) || guise_is(NULL) != GUISE_REAL) SAY("a look that is none");
    for (int k = 0; k < GUISE_KINDS; k++) if (guise_is(&(RGuise){.kind = recipe_words(guise_names[k])}) != (GuiseIs)k) SAY("%s is another", guise_names[k]);
    D3s p;
    if (guise_palette(&m, recipe_words("nosuch"), &p)) SAY("a palette that is none");
    for (int k = 0; k < GUISE_PALETTES; k++) if (!guise_palette(&m, recipe_words(guise_palettes[k]), &p) || p.n != 16) SAY("%s is no palette of sixteen", guise_palettes[k]);
    for (int r = 0; r <= 8; r++) for (int g = 0; g <= 8; g++) for (int b = 0; b <= 8; b++) {
        const V3 c = v3((float)r / 8.f, (float)g / 8.f, (float)b / 8.f), to = guise_hue_light(guise_hue_lab(c));
        if (len(sub(c, to)) > 3e-3f) SAY("the colour %d %d %d comes back as another, %.4f off", r, g, b, (double)len(sub(c, to)));
    }
    // Every colour of the tool's own and of a palette has a place in the picture of swatches, and that place its colour.
    for (int own = 0; own < 2; own++) {
        l = look_of(GUISE_LOWPOLY);
        if (own) l.palette = p;
        const Hues h = guise_hue_all(&l);
        const GuiseSheet s = guise_hue_sheet(&m, &h, "M_Palette");
        Png px = {0}; Wrong w;
        if (!png_rgba(&m, s.pic[GUISE_COLOR].p, s.pic[GUISE_COLOR].n, &px, &w)) SAY("%s", w.why);
        for (size_t i = 0; i < h.n; i++) {
            if (guise_hue_far(SPOT(h.c, guise_hue_nearest(&h, SPOT(h.c, i))), SPOT(h.c, i)) > 1e-9f) SAY("colour %zu is not the nearest to itself", i);
            for (int f = 0; f < 4; f++) {
                const V2 at = guise_hue_place(i, (Finish_)f);
                const size_t x = (size_t)(at.c[0] * (float)s.size), y = (size_t)((1.f - at.c[1]) * (float)s.size);
                const V3 c = guise_hue_light(SPOT(h.c, i));
                for (size_t k = 0; k < 3; k++) if (fabsf((float)AT(px.px, (y * s.size + x) * 4 + k) - guise_hue_srgb(SPOT(c.c, k)) * 255.f) > 1.f) SAY("swatch %zu has another colour in the picture", i);
            }
        }
    }
    float mean, dark, light;
    Bytes px = {0};
    for (int i = 0; i < 16 * 16 * 3; i++) PUSH(&m, px, i < 8 * 16 * 3 ? 0 : 255);
    const Bytes png = guise_tone_png(&m, px.p, 16, 3, true);
    guise_light(&png, &mean, &dark, &light);
    if (fabsf(mean - .5f) > .01f || dark != .5f || light != .5f) SAY("half black and half white is %.2f, %.2f, %.2f", (double)mean, (double)dark, (double)light);
    // A tile keeps its size, and is redone only where the look paints.
    for (int k = 1; k < GUISE_KINDS; k++) {
        GuiseSheet s = {.material = "Oak", .size = 16};
        s.pic[GUISE_COLOR] = png;
        l = look_of(k);
        const char *why = guise_tile(&m, &l, &s, 1., 2);
        if (why || !s.pic[GUISE_COLOR].n) SAY("a tile, %s: %s", guise_names[k], why ? why : "no colours");
    }
    mem_close(&m);
}
// ---- what is flat
/// A cube whose top lies on the middle of a cell; ground, which has no back. Each stays whole, and each side of the cube is of one colour.
static void flat(void) {
    Mem m;
    mem_open(&m);
    Heap h = {.m = &m};
    block(&h, v3(-1.5f, -1.5f, -.1f), v3(1.5f, 1.5f, 2.925f), 0, 0);
    done(&h, "SM_Block", MATS, 1);
    Guised o;
    RGuise l = look_of(GUISE_VOXEL);
    const char *why = guise_onto(&m, &l, &h.g, 1.f, &HELP, 2, &o);
    if (why) SAY("a block of cubes: %s", why);
    double room = 0.;
    float up = 0.f;
    for (uint32_t f = 0; f < faces_of(&o.mesh); f++) { const Tri3 t = guise_tone_tri(&o.mesh, f); const V3 w = face_way(&o.mesh, f); room += (double)dot(t.p[0], cross(t.p[1], t.p[2])) / 6.; if (w.c[2] > 0.f) up = mostf(up, t.p[0].c[2]); }
    if (fabs(room / (9. * (double)(up + .1f)) - 1.) > .002) SAY("a block of cubes has holes: %.3f of %.3f", room, 9. * (double)(up + .1f));
    l = look_of(GUISE_LOWPOLY);
    if ((why = guise_onto(&m, &l, &h.g, 1.f, &HELP, 2, &o))) SAY("a block: %s", why);
    const Data *uv = layer(&o, "uv", OF_V2, BY_CORNER);
    for (uint32_t a = 0; a < faces_of(&o.mesh); a++) for (uint32_t b = 0; b < a; b++) if (dot(unit(face_way(&o.mesh, a)), unit(face_way(&o.mesh, b))) > .999f && memcmp(&AT(uv->v2, (size_t)a * 3), &AT(uv->v2, (size_t)b * 3), sizeof(V2))) SAY("one side of a block is of two colours");
    Heap g = {.m = &m};
    enum { N = 60 };
    for (uint32_t y = 0; y <= N; y++) for (uint32_t x = 0; x <= N; x++) PUSH(&m, g.at, v3((float)x - 30.f, (float)y - 30.f, .137f + withinf(hypotf((float)x - 30.f, (float)y - 30.f) * .1f - 1.2f, 0.f, 1.f) * 2.f * sinf((float)x * .2f) * cosf((float)y * .17f)));
    for (uint32_t y = 0; y < N; y++) for (uint32_t x = 0; x < N; x++) { const uint32_t a = y * (N + 1) + x; face(&g, a, a + 1, a + N + 2, 0, 0); face(&g, a, a + N + 2, a + N + 1, 0, 0); }
    done(&g, "SM_Ground", MATS, 1);
    for (int k = 1; k < GUISE_KINDS; k++) {
        l = look_of(k);
        if ((why = guise_onto(&m, &l, &g.g, 1.f, &HELP, 2, &o))) SAY("ground, %s: %s", guise_names[k], why);
        double seen = 0.;
        for (uint32_t f = 0; f < faces_of(&o.mesh); f++) seen += (double)mostf(face_way(&o.mesh, f).c[2], 0.f);
        // Its middle is level, and what stands there stands on it.
        Tri3s t = {0};
        for (uint32_t f = 0; f < faces_of(&o.mesh); f++) PUSH(&m, t, guise_tone_tri(&o.mesh, f));
        const Bvh tree = bvh_new(&m, t, 1);
        for (int i = 0; i < 49; i++) {
            Hit hit;
            const V3 p = v3((float)(i % 7) * 2.3f - 6.93f, (float)(i / 7) * 2.3f - 6.87f, 9.f);
            if (!bvh_ray(&tree, p, v3(0.f, 0.f, -1.f), 20.f, &hit)) SAY("ground has a hole, %s", guise_names[k]);
            if (fabsf(9.f - hit.t - .137f) > .035f) SAY("level ground at 0.137 is at %.3f, %s, near %.1f %.1f", (double)(9.f - hit.t), guise_names[k], (double)p.c[0], (double)p.c[1]);
        }
        const size_t had = faces_of(&o.mesh);
        guise_inked(&m, &l, &o, 2);
        if (faces_of(&o.mesh) != had) SAY("ground has a line round it, %s", guise_names[k]);
        if (seen < 3420. || seen > 3800.) SAY("ground of 3600 square metres is %.0f, %s", seen, guise_names[k]);
    }
    mem_close(&m);
}
/// A cube whose lid is lifted off its rim in the second pose: what is seen of the inside there has a back, once, and what is never seen has none.
static void folded_box(void) {
    Mem m;
    mem_open(&m);
    Heap h = {.m = &m};
    block(&h, v3(0.f, 0.f, 0.f), v3(.2f, .2f, .2f), 0, 0);
    done(&h, "SK_Box", MATS, 1);
    Guised *g = &h.g;
    for (size_t i = 0; i < g->mesh.at.n; i++) PUSH(&m, g->hangs, ((GuiseHang){.c = {{0, 1.f}}}));
    const RGuise l = look_of(GUISE_LOWPOLY);
    V3s at[2] = {g->mesh.at, {0}};
    guise_turned(&m, &l, g, at, 1, 1);
    if (faces_of(&g->mesh) != 12) SAY("a shut box has %zu faces, and none of them is seen from behind", faces_of(&g->mesh));
    // One corner of its top goes far down: its lid and two sides turn over.
    for (size_t i = 0; i < g->mesh.at.n; i++) { V3 p = g->mesh.at.p[i]; if (p.c[0] > .1f && p.c[1] > .1f && p.c[2] > .1f) p = v3(.2f, .2f, -.5f); PUSH(&m, at[1], p); }
    guise_turned(&m, &l, g, at, 2, 2);
    const size_t n = faces_of(&g->mesh);
    if (n <= 12 || g->hangs.n != g->mesh.at.n) SAY("a box that turns over has %zu faces and %zu of its %zu points hang", n, g->hangs.n, g->mesh.at.n);
    for (uint32_t f = 12; f < n; f++) {
        bool of = false;
        for (uint32_t b = 0; b < 12; b++) { const Tri3 x = guise_tone_tri(&g->mesh, f), y = guise_tone_tri(&g->mesh, b); of |= len(sub(add(x.p[0], add(x.p[1], x.p[2])), add(y.p[0], add(y.p[1], y.p[2])))) < 1e-3f && dot(unit(face_way(&g->mesh, f)), unit(face_way(&g->mesh, b))) < -.999f; }
        if (!of) SAY("face %u is the back of none", f);
    }
    mem_close(&m);
}
/// An arm in a sleeve of cloth with an inside of its own, as fine as clothes are: made with few faces the inside never comes to lie outside, and the
/// arm draws back from it. At a cuff, where one sees in, the inside stays.
static void sleeved(void) {
    enum { ROUND = 40, ROWS = 24 };
    Mem m;
    mem_open(&m);
    Heap h = {.m = &m};
    spun(&h, v3(0.f, 0.f, -.1f), 1.2f, belly, .09f, 30, 24, 0, 0);
    const uint32_t a = (uint32_t)h.at.n;
    for (uint32_t side = 0; side < 2; side++) for (uint32_t j = 0; j <= ROWS; j++) for (uint32_t i = 0; i < ROUND; i++) {
        const float turn = 6.2831853f * (float)i / (float)(int)ROUND, t = (float)j / (float)(int)ROWS, w = (side ? .1010f : .1032f) + .004f * sinf(9.f * t + 3.f * turn);
        PUSH(&m, h.at, v3(w * cosf(turn), w * sinf(turn), t));
    }
    for (uint32_t side = 0; side < 2; side++) for (uint32_t j = 0; j < ROWS; j++) for (uint32_t i = 0; i < ROUND; i++) {
        const uint32_t p = a + side * (ROWS + 1) * ROUND + j * ROUND, k = (i + 1) % ROUND;
        face(&h, p + i, side ? p + ROUND + i : p + k, side ? p + k : p + ROUND + i, 1, 1);
        face(&h, p + k, side ? p + ROUND + i : p + ROUND + k, side ? p + ROUND + k : p + ROUND + i, 1, 1);
    }
    for (uint32_t end = 0; end < 2; end++) for (uint32_t i = 0; i < ROUND; i++) {
        const uint32_t p = a + end * ROWS * ROUND, q = p + (ROWS + 1) * ROUND, k = (i + 1) % ROUND;
        face(&h, p + i, end ? p + k : q + i, end ? q + i : p + k, 1, 1);
        face(&h, p + k, end ? q + k : q + i, end ? q + i : q + k, 1, 1);
    }
    done(&h, "SK_Sleeve", MATS, 4);
    Guised g = h.g;
    for (uint32_t i = 0; i < 3; i++) { PUSH(&m, g.joints, v3(0.f, 0.f, .5f * (float)i)); PUSH(&m, g.parents, i ? i - 1 : UINT32_MAX); }
    for (size_t i = 0; i < g.mesh.at.n; i++) PUSH(&m, g.hangs, ((GuiseHang){.c = {{g.mesh.at.p[i].c[2] < .33f ? 0 : g.mesh.at.p[i].c[2] < .66f ? 1 : 2, 1.f}}}));
    Skin s = guise_tone_skin(&m, &g, &HELP, true, 2);
    Mesh low;
    if (guise_form_low(&m, &s, 300.f, .01f, 0.f, 2, &low) || !faces_of(&low)) SAY("nothing is left of a sleeve");
    const Layer *kin = mesh_layer(&low, "kin");
    if (!kin) SAY("a sleeve and its arm are told apart no more");
    size_t in = 0, cuff = 0;
    for (uint32_t f = 0; f < faces_of(&low); f++) {
        const Tri3 t = guise_tone_tri(&low, f);
        const V3 p = mul(add(t.p[0], add(t.p[1], t.p[2])), 1.f / 3.f), w = unit(face_way(&low, f));
        if (AT(kin->data.u32, f) != 2 || w.c[0] * p.c[0] + w.c[1] * p.c[1] > -.03f) continue;
        if (p.c[2] > .3f && p.c[2] < .7f) in++; else cuff++;
    }
    if (in || !cuff) SAY("a sleeve keeps %zu faces of its inside where nobody sees them, and %zu at its cuffs", in, cuff);
    Floats deep;
    guise_form_covered(&m, &s, &low, 2, &deep);
    size_t back_ = 0;
    for (size_t f = 0; f < faces_of(&low); f++) for (size_t k = 0; k < 3; k++) {
        const uint32_t v = AT(low.corners, f * 3 + k);
        const float z = AT(low.at, v).c[2];
        if (AT(kin->data.u32, f) == 2 ? AT(deep, v) > 0.f : z < -.02f && AT(deep, v) > 0.f) SAY("what nothing lies over draws back");
        back_ += AT(kin->data.u32, f) == 1 && z > .3f && z < .7f && AT(deep, v) > .005f;
    }
    if (!back_) SAY("an arm does not draw back from its sleeve");
    mem_close(&m);
}
static void *racing(void *of) { *(size_t *)of = made(1, 2); return NULL; }
int main(int argc, char **argv) {
    const uint32_t n = argc == 3 ? (uint32_t)atoi(argv[2]) : 0;
    if (!n || n > 1000) return 2;
    if (!strcmp(argv[1], "said")) { said(); puts("every look, palette and swatch is what it is called"); }
    else if (!strcmp(argv[1], "made")) printf("%zu triangles\n", made(n, 4));
    else if (!strcmp(argv[1], "body")) printf("%zu triangles\n", body(n));
    else if (!strcmp(argv[1], "odd")) printf("%zu odd ones have a look\n", odd(n));
    else if (!strcmp(argv[1], "flat")) { flat(); folded_box(); sleeved(); puts("ground and flat sides are whole in every look"); }
    else if (!strcmp(argv[1], "race") && n <= 16) {
        pthread_t t[16]; size_t is[16];
        for (uint32_t i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racing, &is[i])) return 2;
        for (uint32_t i = 0; i < n; i++) pthread_join(t[i], NULL);
        for (uint32_t i = 1; i < n; i++) if (is[i] != is[0]) SAY("two threads made two things");
        printf("%u at once made the same\n", n);
    } else return 2;
    return 0;
}
