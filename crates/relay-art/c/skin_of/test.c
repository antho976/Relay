// What skin_of/ tells of a maker's own pictures, with no file and no program round it (check.sh): a jar in four pieces with sound pictures, of which nothing
// is told, and the same with one fault each, which has to be told and nothing else; stuffs asked for by name; and names that mean one.
//   test planted <threads>
//   test real
// run: planted 1
// run: real
// threads: planted 4
#include <stdio.h>
#include <stdlib.h>
#include "skin_of/in.h"

typedef struct { V2 p[3]; } Tri2_;
LIST(Tri2_, Uvs);

static unsigned bad;
static int argc_;
static void hold(bool is, const char *what) { if (!is) { bad++; printf("BAD  %s\n", what); } }
static uint32_t dice_(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

enum { AROUND = 64, UP = 48, PIECES = 4, W = 512 };
static const float RIM = .02f;
/// A jar that bulges and has ribs, 1 m high; each quarter of it a piece of its own in a column of the picture. `often`: its picture laid so many times.
static ProbeFile jar(Mem *m, float often) {
    ProbeFile f = {.name = "jar"};
    for (int q = 0; q < PIECES; q++) for (int y = 0; y <= UP; y++) for (int x = 0; x <= AROUND / PIECES; x++) {
        const float s = (float)x / (float)(AROUND / PIECES), t = (float)y / (float)UP, a = 6.2831853f * ((float)q + s) / (float)PIECES, r = .25f + .1f * sinf(3.f * t) + .03f * sinf(40.f * t);
        PUSH(m, f.at, v3(r * cosf(a), r * sinf(a), t));
        const float u = ((float)q + RIM * 4.f + s * (1.f - RIM * 8.f)) / (float)PIECES, v = RIM + (1.f - t) * (1.f - 2.f * RIM);
        PUSH(m, f.uv, ((V2){{often > 1.f ? u * often : u, often > 1.f ? v * often : v}}));
        PUSH(m, f.color, ((Rgba){{255, 255, 255, 255}}));
        PUSH(m, f.way, v3(0.f, 0.f, 0.f));
        PUSH(m, f.tan, v3(0.f, 0.f, 0.f));
    }
    const uint32_t wide_ = AROUND / PIECES + 1;
    for (uint32_t q = 0; q < PIECES; q++) for (uint32_t y = 0; y < UP; y++) for (uint32_t x = 0; x + 1 < wide_; x++) {
        const uint32_t o = q * wide_ * (UP + 1) + y * wide_ + x;
        PUSH(m, f.tris, ((Tri){{o, o + 1, o + wide_}}));
        PUSH(m, f.tris, ((Tri){{o + 1, o + wide_ + 1, o + wide_}}));
        PUSH(m, f.part, 0);
        PUSH(m, f.part, 0);
    }
    PUSH(m, f.parts, ((ProbePart){.name = "jar", .mat = 0, .from = 0, .to = f.tris.n, .has_uv = true}));
    PUSH(m, f.mats, ((ProbeMat){.name = "clay", .color = {1.f, 1.f, 1.f, 1.f}, .metal = 0.f, .rough = 1.f, .plain_said = true}));
    return f;
}
/// Soft noise of cells `size` pixels wide, -1 to 1, going on over the picture's edges.
static void noise(float *to, size_t size, float much, uint32_t seed) {
    const size_t n = W / size;
    float *cell = calloc(n * n, sizeof *cell);
    if (!cell) exit(2);
    for (size_t i = 0; i < n * n; i++) cell[i] = (float)(dice_(&seed) % 2001) / 1000.f - 1.f;
    for (size_t y = 0; y < W; y++) for (size_t x = 0; x < W; x++) {
        const size_t i = x / size, j = y / size;
        const float a = (float)(x % size) / (float)size, b = (float)(y % size) / (float)size;
        #define CELL(p, q) cell[((q) % n) * n + (p) % n]
        to[y * W + x] += much * ((CELL(i, j) * (1.f - a) + CELL(i + 1, j) * a) * (1.f - b) + (CELL(i, j + 1) * (1.f - a) + CELL(i + 1, j + 1) * a) * b);
        #undef CELL
    }
    free(cell);
}
static uint8_t byte(float x) { return (uint8_t)place((double)withinf(x, 0.f, 255.f) + .5); }
typedef struct { Rgbas px[PROBE_KINDS]; Picture is[PROBE_KINDS]; const Picture *maps[PROBE_KINDS]; } Looks;
static void looks(Mem *m, Looks *l) {
    float *a = calloc(W * W, sizeof *a), *h = calloc(W * W, sizeof *h);
    if (!a || !h) exit(2);
    noise(a, 64, .05f, 3); noise(a, 16, .06f, 4); noise(a, 4, .1f, 5); noise(a, 1, .12f, 6);
    noise(h, 32, 2.f, 7); noise(h, 8, 1.f, 8); noise(h, 4, .4f, 9);
    for (int k = 0; k < 3; k++) SIZED(m, l->px[k], W * W);
    for (size_t i = 0; i < W * W; i++) {
        const size_t x = i % W, y = i / W;
        const float s = 1.f + a[i], dx = h[y * W + (x + 1) % W] - h[i], dy = h[(y + 1) % W * W + x] - h[i];
        const V3 n = unit(v3(-dx, dy, 1.f));
        l->px[PROBE_COLOR].p[i] = (Rgba){{byte(150.f * s), byte(110.f * s), byte(80.f * s), 255}};
        l->px[PROBE_ROUGH].p[i] = (Rgba){{255, byte(170.f + 200.f * a[i]), 0, 255}};
        l->px[PROBE_NORMAL].p[i] = (Rgba){{byte(n.c[0] * 127.5f + 127.5f), byte(n.c[1] * 127.5f + 127.5f), byte(n.c[2] * 127.5f + 127.5f), 255}};
    }
    for (int k = 0; k < 3; k++) { l->is[k] = (Picture){.wide = W, .high = W, .px = l->px[k].p}; l->maps[k] = &l->is[k]; }
    free(a);
    free(h);
}
static float lit(float c) { return c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); }
static float screen(float light) { return material_to_srgb(withinf(light, 0.f, 1.f)) * 255.f; }

/// One fault each, by its name; what it is told as; how near of where it is, 0 where it has no place.
static const struct { const char *name, *check; float at[3], near; } FAULTS[] = {
    {"sound", NULL, {0.f, 0.f, 0.f}, 0.f}, {"black", "color_dark", {0.f, 0.f, .5f}, .5f}, {"white", "color_bright", {0.f, 0.f, .5f}, .5f}, {"white below", "color_bright", {0.f, 0.f, .1f}, .45f}, {"a dark slot", NULL, {0.f, 0.f, 0.f}, 0.f},
    {"grey metal", "metal_dark", {0.f, 0.f, .5f}, .5f}, {"unsaid", "metal_unsaid", {0.f, 0.f, 0.f}, 0.f}, {"grey picture", "metal_copy", {0.f, 0.f, 0.f}, 0.f}, {"gold", "metal_named", {0.f, 0.f, 0.f}, 0.f}, {"gold paint", NULL, {0.f, 0.f, 0.f}, 0.f}, {"painted iron", NULL, {0.f, 0.f, 0.f}, 0.f}, {"bare iron", "metal_named", {0.f, 0.f, 0.f}, 0.f}, {"cut away", "cut_empty", {0.f, 0.f, 0.f}, 0.f}, {"cut in part", NULL, {0.f, 0.f, 0.f}, 0.f},
    {"colour there", "normal_not", {0.f, 0.f, 0.f}, 0.f}, {"height", "normal_not", {0.f, 0.f, 0.f}, 0.f}, {"grey", "normal_not", {0.f, 0.f, 0.f}, 0.f}, {"brightened", "normal_not", {0.f, 0.f, 0.f}, 0.f}, {"darkened", "normal_not", {0.f, 0.f, 0.f}, 0.f},
    {"of the model", "normal_not", {0.f, 0.f, 0.f}, 0.f}, {"green down", "normal_green", {0.f, 0.f, 0.f}, 0.f}, {"green down above", "normal_mixed", {0.f, 0.f, .8f}, .5f},
    {"black beyond", "uv_bleed", {.3f, 0.f, .5f}, .5f}, {"blurred", "blurred", {-.2f, .2f, .5f}, .4f}, {"patches", "repeats", {0.f, 0.f, .5f}, .6f}, {"streaks", "streaks", {0.f, 0.f, 0.f}, 0.f}, {"streaks wide", NULL, {0.f, 0.f, 0.f}, 0.f}, {"streaks woven", NULL, {0.f, 0.f, 0.f}, 0.f}, {"light", "light_painted", {0.f, 0.f, 0.f}, 0.f}, {"pale belly", NULL, {0.f, 0.f, 0.f}, 0.f}, {"dust above", NULL, {0.f, 0.f, 0.f}, 0.f},
    {"fine weave", NULL, {0.f, 0.f, 0.f}, 0.f}, {"fine weave, green down", "normal_green", {0.f, 0.f, 0.f}, 0.f},
    {"laid often", NULL, {0.f, 0.f, 0.f}, 0.f}, {"laid often, a blotch", "repeats", {0.f, 0.f, 0.f}, 0.f}, {"laid often, a chequer", NULL, {0.f, 0.f, 0.f}, 0.f}, {"laid often, torn", "tile_edge", {0.f, 0.f, 0.f}, 0.f},
};
static void plant(Mem *m, const char *is, Looks *l, ProbeFile *f) {
    #define IS(x) !strcmp(is, x)
    ProbeMat *mat = &f->mats.p[0];
    Rgba *c = l->px[PROBE_COLOR].p, *r = l->px[PROBE_ROUGH].p, *n = l->px[PROBE_NORMAL].p;
    uint32_t seed = 77;
    static const float GOLD[3] = {1.55f, 1.9f, 1.8f}, IRON[3] = {1.22f, 1.65f, 2.2f};
    if (IS("grey metal")) { mat->metal = 1.f; for (size_t i = 0; i < W * W; i++) { r[i].c[2] = 255; for (int k = 0; k < 3; k++) c[i].c[k] = (uint8_t)(c[i].c[k] / 4); } }
    if (IS("unsaid")) { mat->plain_said = false; mat->metal = 1.f; l->maps[PROBE_ROUGH] = NULL; }
    if (IS("grey picture")) { mat->metal = 1.f; for (size_t i = 0; i < W * W; i++) r[i].c[0] = r[i].c[2] = r[i].c[1]; }
    // As bright and as yellow as it is: what is brown is painted, whatever it is called.
    if (IS("gold")) { mat->name = "Gold_01"; for (size_t i = 0; i < W * W; i++) for (int k = 0; k < 3; k++) c[i].c[k] = byte((float)c[i].c[k] * SPOT(GOLD, k)); }
    if (IS("painted iron")) mat->name = "Iron";
    if (IS("bare iron")) { mat->name = "Iron"; for (size_t i = 0; i < W * W; i++) for (int k = 0; k < 3; k++) c[i].c[k] = byte((float)c[i].c[k] * SPOT(IRON, k)); }
    if (IS("cut away") || IS("cut in part")) { mat->cut = true; for (size_t i = 0; i < W * W; i++) if (IS("cut away") || i % W % 64 > 20) c[i].c[3] = 0; }
    if (IS("gold paint")) mat->name = "GoldPaint";
    // A weave of 3.2 pixels to the thread one way and 4.7 the other, on soft folds, in a picture twice as large as is looked at: every second pixel of it turns about in the one way alone.
    if (!strncmp(is, "fine weave", 10)) {
        enum { LARGE = W * 8 };
        SIZED(m, l->px[PROBE_NORMAL], (size_t)LARGE * LARGE);
        for (size_t i = 0; i < (size_t)LARGE * LARGE; i++) {
            const float x = (float)(i % LARGE) * 1.9635f, y = (float)(i / LARGE) * 1.3368f;
            const V3 w = unit(v3(-.3f * cosf(x) * sinf(y) - .15f * cosf(x * .05f) * sinf(y * .08f), .2f * sinf(x) * cosf(y) + .15f * sinf(x * .05f) * cosf(y * .08f), 1.f));
            l->px[PROBE_NORMAL].p[i] = (Rgba){{byte(w.c[0] * 127.5f + 127.5f), byte((IS("fine weave") ? w.c[1] : -w.c[1]) * 127.5f + 127.5f), byte(w.c[2] * 127.5f + 127.5f), 255}};
        }
        l->is[PROBE_NORMAL] = (Picture){.wide = LARGE, .high = LARGE, .px = l->px[PROBE_NORMAL].p};
        return;
    }
    if (IS("colour there")) l->maps[PROBE_NORMAL] = l->maps[PROBE_COLOR];
    // A patch of noise of 64 pixels, its own size put beside itself all over.
    static float patch[64][64];
    if (IS("patches") || !strncmp(is, "streaks", 7)) for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) patch[y][x] = (float)(dice_(&seed) % 2001) / 1000.f - 1.f;
    for (size_t i = 0; i < W * W; i++) {
        const size_t x = i % W, y = i / W, q = x * PIECES / W;
        const float s = ((float)(x * PIECES % W) / (float)W - RIM * 4.f) / (1.f - RIM * 8.f), v = ((float)y / (float)W - RIM) / (1.f - 2.f * RIM), a = 6.2831853f * ((float)q + s) / (float)PIECES;
        const bool in = s >= 0.f && s <= 1.f && v >= 0.f && v <= 1.f;
        const float old = (float)n[i].c[1];
        #define ALL(what) for (int k = 0; k < 3; k++) { const float o = (float)c[i].c[k]; c[i].c[k] = byte(what); }
        if (IS("black")) ALL(o * .04f)
        if (IS("white") || (IS("white below") && v > .4f)) ALL(248.f + o * .04f)
        if (IS("a dark slot") && y % 64 < 6) ALL(o * 0.f)
        if (IS("height")) n[i].c[0] = n[i].c[1] = n[i].c[2] = c[i].c[1];
        if (IS("grey")) n[i].c[0] = n[i].c[1] = n[i].c[2] = 128;
        if (IS("brightened")) for (int k = 0; k < 3; k++) n[i].c[k] = byte(screen((float)n[i].c[k] / 255.f));
        if (IS("darkened")) for (int k = 0; k < 3; k++) n[i].c[k] = byte(lit((float)n[i].c[k] / 255.f) * 255.f);
        if (IS("of the model")) { n[i].c[0] = byte(cosf(a) * 127.5f + 127.5f); n[i].c[1] = 128; n[i].c[2] = byte(sinf(a) * 127.5f + 127.5f); }
        if (IS("green down") || (IS("green down above") && v < .5f)) n[i].c[1] = byte(255.f - old);
        if (IS("black beyond") && !in) ALL(o * 0.f)
        if (IS("patches")) ALL(o * (1.f + .4f * patch[y % 64][x % 64]))
        // The jar's own slope there, lit from one side as a renderer does it.
        const V3 way = unit(v3(cosf(a), sinf(a), -(.3f * cosf(3.f * (1.f - v)) + 1.2f * cosf(40.f * (1.f - v)))));
        // Wood: long and thin, on a few lines darker.
        if (IS("streaks")) ALL(o * (1.f + .5f * patch[x % 64][x / 64] + .1f * patch[(x * 7 + y / 90) % 64][y / 90 % 64]))
        // As long and thin, four pixels across; and threads, each as the one after the next.
        if (IS("streaks wide")) { const float t = (float)(x % 4) / 4.f; ALL(o * (1.f + .5f * (patch[x / 4 % 64][x / 256] * (1.f - t) + patch[(x / 4 + 1) % 64][(x + 4) / 256] * t))) }
        if (IS("streaks woven")) ALL(o * (x % 2 ? 1.3f : .7f))
        if (IS("light")) ALL(screen(lit(o / 255.f) * (.2f + .8f * mostf(dot(way, v3(.62f, .48f, .62f)), 0.f))))
        if (IS("pale belly")) ALL(screen(lit(o / 255.f) * (.2f + .8f * mostf(dot(way, v3(0.f, -.45f, -.89f)), 0.f))))
        // Dust that lies on top is no light: another hue, and what is below is as it was.
        if (IS("dust above") && v < .2f) c[i] = (Rgba){{byte(200.f), byte(196.f), byte(188.f), 255}};
        if (IS("laid often, a blotch")) { const float X = (float)x - 200.f, Y = (float)y - 300.f; ALL(o * (1.f + .7f * expf(-(X * X + Y * Y) / 9000.f))) }
        if (IS("laid often, a chequer")) ALL((x / 128 + y / 128) % 2 ? o : o * .5f)
        if (IS("laid often, torn")) ALL(o * (.8f + .5f * (float)x / (float)W))
        #undef ALL
    }
    if (IS("blurred")) {
        // The second piece, from its own eight times as small.
        static float low[W / 8][W / 8][3];
        memset(low, 0, sizeof low);
        for (size_t i = 0; i < W * W; i++) for (int k = 0; k < 3; k++) low[i / W / 8][i % W / 8][k] += (float)c[i].c[k] / 64.f;
        for (size_t y = 0; y < W; y++) for (size_t x = W / 4; x < W / 2; x++) for (int k = 0; k < 3; k++) {
            const float X = withinf(((float)x + .5f) / 8.f - .5f, 0.f, (float)(W / 8) - 1.01f), Y = withinf(((float)y + .5f) / 8.f - .5f, 0.f, (float)(W / 8) - 1.01f), s = X - floorf(X), t = Y - floorf(Y);
            const size_t i = place((double)X), j = place((double)Y);
            c[y * W + x].c[k] = byte((low[j][i][k] * (1.f - s) + low[j][i + 1][k] * s) * (1.f - t) + (low[j + 1][i][k] * (1.f - s) + low[j + 1][i + 1][k] * s) * t);
        }
    }
    #undef IS
}
static void planted(unsigned threads) {
    for (size_t k = 0; k < sizeof FAULTS / sizeof *FAULTS; k++) {
        const char *is = FAULTS[k].name, *want = FAULTS[k].check, *others = "";
        const bool often = !strncmp(is, "laid", 4);
        Mem own, *m = &own;
        mem_open(m);
        ProbeFile f = jar(m, often ? 8.f : 1.f);
        ProbeFinds shape = {0}, l = {0}, l2 = {0};
        const ProbeForm s = probe_form(m, &f, threads, &shape);
        static Looks look;
        look = (Looks){0};
        looks(m, &look);
        plant(m, is, &look, &f);
        Ids tris = {0}, chart = {0};
        Uvs uv = {0};
        double area = 0.;
        for (size_t i = 0; i < f.tris.n; i++) {
            Tri2_ x;
            for (int c = 0; c < 3; c++) x.p[c] = AT(f.uv, f.tris.p[i].v[c]);
            PUSH(m, tris, (uint32_t)i);
            PUSH(m, chart, (uint32_t)(i / (f.tris.n / PIECES)));
            PUSH(m, uv, x);
            const Tri3 t = dyed_tri(&f, (uint32_t)i);
            area += dyed_area(&t);
        }
        static const uint8_t MIRRORED[PIECES] = {0};
        DyedStuff a = {.f = &f, .s = &s, .mat = &f.mats.p[0], .maps = look.maps, .tris = tris.p, .chart = chart.p, .uv = (const V2 (*)[3])(const void *)uv.p, .n = tris.n, .charts = PIECES, .mirrored = MIRRORED, .tiles = often, .area = area, .of = ""};
        DyedWhole all = {.m = m};
        DyedNumbers n = {0};
        dyed_look(m, &a, threads, &all, &n, &l);
        dyed_light(m, &s, &all, &n, &l);
        hold(!all.spots.n, "what was gathered for the light is not let go");
        const ProbeFind *found = NULL;
        if (argc_ > 3) printf("    light %.2f no %.2f of %.0f x %.2f; soft %.3f of %.2f; tile %.1f blotch %.3f grain %.2f\n", n.lit, n.lit_no, n.lit_of, n.lit_by, n.soft, n.soft_of, n.tile[0], n.tile[1], n.tile[4]);
        for (size_t i = 0; i < l.n; i++) { if (want && !strcmp(l.p[i].check, want)) found = &l.p[i]; else others = SAY("%s %s", others, l.p[i].check); }
        printf("%s: %s%s%s\n", is, found ? found->message : "nothing", *others ? "; and" : "", others);
        if (want) hold(found, SAY("%s: no %s", is, want));
        hold(!*others, SAY("%s: told of besides:%s", is, others));
        if (!found) { mem_close(m); continue; }
        hold(*found->message && *found->fix, SAY("%s: without words", is));
        if (FAULTS[k].near > 0.f) {
            float d = 1e9f;
            const V3 at = v3(FAULTS[k].at[0], FAULTS[k].at[1], FAULTS[k].at[2]);
            for (size_t i = 0; i < found->at.n; i++) d = leastf(d, len(sub(found->at.p[i].at, at)));
            hold(d <= FAULTS[k].near, SAY("%s: told of %.2g m from where it is", is, (double)d));
        }
        // Its faces only for who asks, and all else the same.
        hold(!found->marks.faces.n, SAY("%s: faces nobody asked for", is));
        f.marked = true;
        dyed_look(m, &a, threads, NULL, NULL, &l2);
        for (size_t i = 0; i < l2.n; i++) if (!strcmp(l2.p[i].check, want)) { hold(!strcmp(l2.p[i].message, found->message), SAY("%s: with its faces told otherwise", is)); hold(l2.p[i].marks.faces.n || !found->at.n, SAY("%s: which faces is not known", is)); }
        mem_close(m);
    }
}
static void real(void) {
    Mem own, *m = &own;
    mem_open(m);
    static const struct { const char *said, *has; } ASKED[] = {{" oak", "0.13 to 0.42 mm"}, {" Oak, BRASS", "brass: metal 1"}, {" steel", "iron: metal 1"}, {" a gold ring", "gold: metal 1"}, {" bricks unobtainium", "unobtainium: not among them"}, {"", "There are aluminium"}, {" tyre rubber", "Read in: pb "}};
    for (size_t i = 0; i < sizeof ASKED / sizeof *ASKED; i++) { const char *t = dyed_real(m, jot_t(ASKED[i].said)); hold(t && strstr(t, ASKED[i].has), SAY("real%s: %s", ASKED[i].said, t ? t : "nothing")); }
    hold(!dyed_real(m, jot_t(" unobtainium")), "a stuff nobody has is told of");
    // Every one by its first name, once, with a source that is told below it; and all that is written between brackets is one.
    size_t many = 0;
    const char *all = dyed_real(m, jot_t(""));
    for (const char *p = strstr(all, "are ") + 4; *p && *p != '.'; many++) {
        const size_t n = strcspn(p, ",.");
        const char *t = dyed_real(m, (Text){p, n});
        hold(t && !strncmp(t, p, n) && strchr(t, '[') && strstr(t, "Read in: "), SAY("%.*s has no source", (int)n, p));
        for (const char *b = t ? strchr(t, '[') : NULL; b; b = strchr(b + 1, '[')) for (const char *q = b + 1; *q && *q != ']'; q += strcspn(q, " ]"), q += *q == ' ') { char is[4] = {q[0], q[1], ' ', 0}; hold(strstr(strstr(t, "Read in: "), is), SAY("%.*s: [%.2s] is nowhere", (int)n, p, q)); }
        p += n;
        while (*p == ',' || *p == ' ') p++;
    }
    hold(many >= 30, "fewer than thirty stuffs");
    static const struct { const char *name, *is; } NAMED[] = {{"M_Oak_01", "oak"}, {"WoodOak", NULL}, {"goldLeaf", NULL}, {"Gold", "gold"}, {"old_brick.003", "brick"}, {"Band Plastic Gold", NULL}, {"material 3", NULL}, {"BrassAndCopper", NULL}, {"", NULL}, {"golden", NULL}, {"steel_02", "iron"}, {"GlassWindow", "glass"}};
    for (size_t i = 0; i < sizeof NAMED / sizeof *NAMED; i++) { const DyedReal *r = dyed_named(NAMED[i].name); hold(NAMED[i].is ? r && !strncmp(r->names, NAMED[i].is, strlen(NAMED[i].is)) : !r, SAY("`%s` is taken for %s", NAMED[i].name, r ? r->names : "nothing")); }
    printf("%zu stuffs by name\n", many);
    mem_close(m);
}
int main(int argc, char **argv) {
    argc_ = argc;
    if (argc > 2 && !strcmp(argv[1], "planted")) planted((unsigned)atoi(argv[2]));
    else if (argc > 1 && !strcmp(argv[1], "real")) real();
    else return 2;
    if (bad) return printf("%u wrong\n", bad), 1;
    puts("as it should be");
    return 0;
}
