// Effects by themselves, and what of the picture maker belongs to them (the air, covers, water), with no Rust round them, for the tools that
// find memory errors and threads that clash (check.sh).
//   test made <n>      each kind of effect, so many of each: made, lit, looked along, and what it costs
//   test asked <n>     asks in words, whole ones and ones spoilt at random: read, or refused with a reason
//   test game          what a game gets of the quick ones: pictures and numbers
//   test spoilt <n>    effects of numbers that are none, of no size, of no place
//   test air <n>       haze, smoke and fire in a scene: lit, then rays through it
//   test cover <n>     tiles, covers and water, some of numbers that are none
//   test far           what flies, so far off that no number of cubes says where
//   test keep          smoke that is kept: in memory with little room, and on the disk
//   test looks         what each was once wrong at to look at, measured: rain of rods, an explosion before it is one, a candle that lights nothing
// run: made 3
// run: asked 6000
// run: game
// run: spoilt 60
// run: air 3
// run: cover 40
// run: far
// run: keep
// run: looks
// threads: made 1
// threads: game
// threads: air 1
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "effect/effect.h"
#include "effect/keep.h"
#include "fx/fx.h"
#include "render/cover.h"
#include "render/volume.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static V3 some(uint32_t *s, float size) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = (real(s) - .5f) * size; return p; }
static V3 part(uint32_t *s) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = real(s); return p; }
/// One number by luck: now and then one that is none, or far too large.
static float odd(uint32_t *s, float x) {
    static const float bad[6] = {NAN, INFINITY, -INFINITY, 1e30f, -1.f, 0.f};
    uint32_t k = next(s) % 20;
    return k < 6 ? bad[k] : x;
}

// ---- all that came out, as one number: the same from both compilers and on any number of threads. A NaN is a NaN, whichever
static uint64_t sum = 0xcbf29ce484222325u;
static size_t many, bad;
static void take(uint64_t x) { sum = (sum ^ x) * 0x100000001B3u; sum ^= sum >> 29; many++; }
static void take_f(float x) { uint32_t b = 1; if (x == x) memcpy(&b, &x, 4); take(b); }
static void take_v(V3 v) { for (int k = 0; k < 3; k++) take_f(v.c[k]); }
static void take_bytes(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) take(b[i]); }

static bool ask_of(Mem *m, const char *text, FxAsk *out) {
    Json j;
    JsonWrong w;
    if (!json_read(m, text, strlen(text), &j, &w)) { bad++; return false; }
    Star *s = star_open(m, NULL);
    if (fx_read(s, &j, (Text){"It", 2}, out)) return true;
    const StarWrong *why = star_wrong(s);
    bad += !why->why.n;
    take_bytes(why->why.p, why->why.n);
    return false;
}
static float dim(void *of, float far) { return *(const float *)of * expf(-.2f * leastf(far, 1e5f)); }
static V3 lamp(void *of, V3 p) { (void)of; return v3(1.f, fabsf(p.c[1]), .5f); }
static void looked(Mem *m, const FxAsk *a, uint32_t *s, unsigned threads) {
    View v = eye_view();
    V3 round[2] = {v3(-1.f, -1.f, -1.f), v3(1.f, 1.f, 2.f)};
    Eye eye = eye_fit(&v, (const uint32_t[2]){160, 120}, round, 2, v3(0.f, 0.f, .5f), 1.5f);
    V3 at[2] = {v3(-.8f, .1f, 1.4f), v3(.7f, -.2f, .4f)}, past[2][5], body[40];
    for (int i = 0; i < 2; i++) { for (int k = 0; k < 5; k++) { V3 by = some(s, .4f); past[i][k] = add(at[k % 2], by); } }
    for (int i = 0; i < 40; i++) { V3 p = some(s, 1.f); body[i] = p; }
    // A trail has as many moments behind it as places.
    V3s before[5];
    for (int i = 0; i < 5; i++) before[i] = (V3s){past[i % 2], 2, 2};
    FxHere here = {.at = {at, 2, 2}, .past = a->kind == FX_TRAIL ? before : NULL, .pasts = a->kind == FX_TRAIL ? 5 : 0};
    if (a->has_at && a->at.at.c[0] > 1e9f) at[0] = a->at.at;
    if (a->kind != FX_BEAM && a->kind != FX_LIGHTNING && a->kind != FX_STREAM && a->kind != FX_TRAIL && a->kind != FX_WATER) here.at.n = 1;
    FxNow n = {.ask = a, .time = 2.f * real(s), .here = &here, .moments = 1, .body = {body, 40, 40}, .eye = &eye, .across = 160, .exposure = 1.f, .film = next(s) % 2, .threads = threads};
    FxGlow g = fx_made(m, &n);
    take_v(fx_lights(&g));
    for (size_t i = 0; i < g.lines.n; i++) take(AT(g.lines, i).n);
    FxFlames flames = {0};
    FxGlows *all = fx_glows(m, &g, 1, &eye, 160, 0, 8, threads, &flames);
    take(flames.n);
    fx_lit(all, lamp, NULL, threads);
    float half = .5f, odds[32] = {.3f, .2f};
    for (int i = 0; i < 400; i++) {
        V3 o = some(s, 5.f), d = unit(sub(add(some(s, 1.2f), v3(0.f, 0.f, 1.f)), o));
        float far = i % 3 ? FLT_MAX : 4.f * real(s), when = real(s), lets = 1.f;
        FxPin pin = {o, d};
        take_v(fx_along(all, o, d, far, when, i % 2 ? &pin : NULL, i % 5 ? NULL : dim, &half, &lets));
        take_f(lets);
        take_v(fx_share(all, o, d, far, odds, .3f, i % 5 ? NULL : dim, &half));
    }
    FxSolid solid;
    float off = 0.f, cost[2];
    if (fx_solid(m, &n, &off, 1, &solid)) take(AT(solid.meshes, 0).at.n);
    fx_cost(a, &cost[0], &cost[1]);
    take_f(cost[0]);
    take_f(cost[1]);
}
static void made(uint32_t n, unsigned threads) {
    for (uint32_t k = 0; k < FX_KINDS; k++) for (uint32_t i = 0; i < n; i++) {
        uint32_t s = k * 100 + i;
        char text[200];
        // An explosion is a film's work at every size: the small one only.
        snprintf(text, sizeof text, "{\"kind\": \"%s\", \"seed\": %u%s}", fx_kinds[k], i, i % 3 == 1 ? ", \"glow\": 2" : i % 3 == 2 ? ", \"speed\": 0.5" : "");
        Mem m;
        mem_open(&m);
        FxAsk a;
        if (ask_of(&m, text, &a)) looked(&m, &a, &s, threads); else bad++;
        mem_close(&m);
    }
}
static void asked(uint32_t n) {
    static const char *const keys[] = {"size", "color", "mood", "glow", "seed", "at", "to", "path", "like", "wide", "wind", "sparks", "facing", "rings", "on", "off", "zz"};
    static const char *const values[] = {"1", "0", "-3", "1e39", "\"fire\"", "\"blod\"", "[0, 0, 1]", "[[0, 0, 1], \"hand_r\"]", "[]", "{}", "null", "true", "\"\"", "\"wild\"", "\"torch\"", "[[0,0,0],[1,0,0],[1,1,1]]"};
    uint32_t s = 7;
    size_t good = 0;
    for (uint32_t i = 0; i < n; i++) {
        char text[400];
        uint32_t kind = next(&s) % FX_KINDS;
        int at = snprintf(text, sizeof text, "{\"kind\": \"%s\"", fx_kinds[kind]);
        for (uint32_t k = next(&s) % 4; k; k--) {
            uint32_t key = next(&s) % (sizeof keys / sizeof *keys), value = next(&s) % (sizeof values / sizeof *values);
            at += snprintf(text + at, sizeof text - (size_t)at, ", \"%s\": %s", keys[key], values[value]);
        }
        snprintf(text + at, sizeof text - (size_t)at, "}");
        Mem m;
        mem_open(&m);
        FxAsk a;
        good += ask_of(&m, text, &a);
        // The same words said of a sheet of frames.
        Json j;
        JsonWrong w;
        EffectAsk e;
        Text to;
        if (json_read(&m, text, strlen(text), &j, &w)) take(effect_read(star_open(&m, NULL), &j, &e, &to));
        mem_close(&m);
    }
    take(good);
    bad += !good || good == n;
}
static bool had(void *of, Text what, Mem *m, Bytes *out) { (void)m; (void)out; *(size_t *)of += what.n; return false; }
static void put(void *of, Text what, const void *p, size_t n) { (void)what; (void)p; *(size_t *)of += n; }
static void game(unsigned threads) {
    static const char *const quick[] = {"orb", "beam", "ring", "aura", "leaves", "rain", "splash"};
    for (size_t i = 0; i < sizeof quick / sizeof *quick; i++) {
        char text[80];
        size_t kept = 0;
        snprintf(text, sizeof text, "{\"kind\": \"%s\"}", quick[i]);
        Mem m;
        mem_open(&m);
        FxAsk a;
        if (!ask_of(&m, text, &a)) { bad++; mem_close(&m); continue; }
        JsonOut o = json_out(&m, false);
        FxPictures p = {0};
        FxKeep keep = {&kept, had, put};
        fx_written(&m, &a, &keep, threads, &o, &p);
        take_bytes(o.to.p, o.to.n);
        for (size_t k = 0; k < p.n; k++) take_bytes(p.p[k].png.p, p.p[k].png.n);
        mem_close(&m);
    }
}
static void spoilt(uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        uint32_t s = i * 31 + 5, k = i % FX_KINDS;
        // What is made of points of fluid is as slow with such numbers as with others: once each is enough.
        if ((k == FX_FLAME || k == FX_EXPLOSION) && i >= FX_KINDS) continue;
        char text[80];
        snprintf(text, sizeof text, "{\"kind\": \"%s\"}", fx_kinds[k]);
        Mem m;
        mem_open(&m);
        FxAsk a;
        if (ask_of(&m, text, &a)) {
            float *all[] = {&a.size, &a.wild, &a.off, &a.glow, &a.light, &a.speed, &a.round, &a.time, &a.sparks, &a.twist, &a.bend, &a.wide};
            for (size_t j = 0; j < sizeof all / sizeof *all; j++) *all[j] = odd(&s, *all[j]);
            // How many there are is held by who reads an ask.
            a.sparks = withinf(a.sparks, 0.f, 4.f);
            a.sparks = a.sparks == a.sparks ? a.sparks : 1.f;
            looked(&m, &a, &s, 2);
        }
        mem_close(&m);
    }
}
static void far_off(void) {
    static const char *const kinds[] = {"leaves", "petals", "feathers", "ash", "snow", "rain", "dust"};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        char text[120];
        snprintf(text, sizeof text, "{\"kind\": \"%s\", \"at\": [1e14, 1e14, 1e14], \"many\": 0.2, \"wide\": 0.5}", kinds[i]);
        Mem m;
        mem_open(&m);
        FxAsk a;
        uint32_t s = (uint32_t)i;
        if (ask_of(&m, text, &a)) looked(&m, &a, &s, 2); else bad++;
        mem_close(&m);
    }
}
static SceneTables tables;
static void air(uint32_t n, unsigned threads) {
    static const char *const kinds[] = {"smoke", "fire", "steam"};
    for (uint32_t i = 0; i < n; i++) {
        uint32_t s = i + 3;
        Mem m;
        mem_open(&m);
        Plume p;
        const char *kind = kinds[i % 3];
        if (!plume_named((Text){kind, strlen(kind)}, &p)) bad++;
        // As small as it goes: this is about the light in it.
        p.points = 20000;
        EffectKeep k;
        effect_keep_open(&k, NULL, EFFECT_KEEP_MOST);
        PlumeKeep keep = effect_keep(&k);
        size_t step = 12;
        Clouds c = plume_at(&m, &p, (PlumeSteps){&step, 1, 1}, (PlumeStands){0}, threads, &keep);
        V3s at = {0};
        Tris t = {0};
        PUSH(&m, at, v3(-2.f, -2.f, 0.f)); PUSH(&m, at, v3(2.f, -2.f, 0.f)); PUSH(&m, at, v3(2.f, 2.f, 0.f)); PUSH(&m, at, v3(-2.f, 2.f, 0.f));
        PUSH(&m, t, ((Tri){{0, 1, 2}})); PUSH(&m, t, ((Tri){{0, 2, 3}}));
        Mesh floor = mesh_of_tris(&m, at, t);
        Material mat = material_plain();
        Things things = {0};
        Thing thing = {.mesh = &floor, .mats = {&mat, 1, 1}, .seen = true};
        for (int r = 0; r < 3; r++) thing.xf.m[r][r] = 1.;
        PUSH(&m, things, thing);
        HazeLayer layers[2] = {{.thick = .3f, .color = v3(.8f, .8f, .9f), .uneven = .8f, .billows = .7f, .seed = 5}, {.thick = .5f, .color = v3(.9f, .8f, .7f), .far = {true, v3(.2f, .3f, .9f)}, .lies = true, .low = {.2f, .3f}, .billows = 1.f, .seed = 9}};
        Haze haze = {.mid = v3(0.f, 0.f, .5f), .reach = 2.5f, .ahead = .5f, .layers = {layers, 2, 2}, .turns = v3(0.f, 1.f, 0.f), .turned = 2.f};
        Puff puffs[2] = {{.cloud = &AT(c, 0), .at = v3(0.f, 0.f, .1f), .size = 1.f, .thick = 9.f, .color = v3(.6f, .6f, .6f), .ahead = .3f, .fire = {v3(1.f, .5f, .2f), v3(.9f, .2f, .02f)}, .glow = 5.f}};
        puffs[1] = puffs[0];
        puffs[1].at = v3(.5f, .2f, .1f);
        Air *a = volume_air(&m, i % 3 == 2 ? NULL : &haze, puffs, i % 3 == 0 ? 0 : 2, .15f, threads);
        Lamps lights = {0};
        PUSH(&m, lights, light_ball(v3(1.5f, -1.5f, 2.f), .1f, v3(40.f, 40.f, 30.f)));
        volume_lamps(a, &lights, 26);
        Sky sky = {.top = v3(.2f, .4f, .9f), .horizon = v3(.8f, .8f, .8f), .ground = v3(.1f, .1f, .1f), .fall = .5f};
        World world = world_sky(&m, &sky);
        Moments moments = {0};
        PUSH(&m, moments, things);
        RenderScene scene = scene_new(&m, &tables, moments, 0.f, lights, &world, (Catch){0}, threads);
        scene.air = volume_told(a);
        View v = eye_view();
        uint32_t size[2] = {24, 16};
        Eye eye = eye_fit(&v, size, at.p, at.n, v3(0.f, 0.f, .5f), 2.f);
        Rules rules = {.depth = 4, .caustics = true, .clamp = 6.f, .world = true};
        volume_light(a, &scene, &eye, size, &rules, i);
        take(volume_bytes(a));
        for (int j = 0; j < 500; j++) {
            V3 o = some(&s, 4.f), d = unit(some(&s, 1.f));
            Odds odds;
            light_odds(&scene.lights, o, NULL, &odds);
            if (i % 2 && j % 50 == 0) o.c[j / 50 % 3] = odd(&s, 1.f);
            float far = j % 3 ? FLT_MAX : 3.f * real(&s), u = real(&s);
            take_f(volume_lets(a, o, d, far));
            for (AirWho who = AIR_EYE; who <= AIR_SELF; who++) { AirWay w = volume_along(a, o, d, far, who, odds.of, .1f, u); take_f(w.lets); take_v(w.light); take_v(w.fire); }
        }
        effect_keep_close(&k);
        mem_close(&m);
    }
}
static void cover(uint32_t n) {
    uint32_t s = 11;
    for (uint32_t i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const Tile *tiles[4];
        for (int k = 0; k < 4; k++) {
            uint32_t side = 1 + next(&s) % 40;
            Rgbas px = {0};
            SIZED(&m, px, side * side);
            for (size_t j = 0; j < px.n; j++) for (int c = 0; c < 4; c++) px.p[j].c[c] = (uint8_t)next(&s);
            Picture p = {.wide = side, .high = side, .px = px.p}, less = {.wide = side > 1 ? side - 1 : 1, .high = side, .px = px.p};
            tiles[k] = laid_tile(&m, &p, k % 2 ? &p : NULL, k == 2 ? &less : &p, k == 3, 2);
            take(laid_bytes(tiles[k]));
        }
        RCoat coats[4];
        memset(coats, 0, sizeof coats);
        for (int k = 0; k < 4; k++) {
            RCoat *c = &coats[k];
            c->metres = (double)odd(&s, .5f); c->up.c[0] = (double)real(&s); c->up.c[1] = 1.; c->height.is = k == 2; c->height.v.c[1] = (double)odd(&s, 1.f);
            c->share = (double)real(&s); c->patch = (double)odd(&s, 3.f); c->ragged = .5; c->low = .3; c->bed = k == 1; c->path = k == 3; c->dry = (double)real(&s); c->far = k == 0;
            for (int j = 0; j < 4; j++) c->mean.c[j] = (double)real(&s);
        }
        RCover of;
        memset(&of, 0, sizeof of);
        of.coats = (RCoats){coats, 1 + i % 4, 4};
        of.along = i % 2; of.bands = .4; of.band = .3; of.streaks = i % 3 ? .5 : 0.; of.uneven = .5; of.wear = .4; of.dirt = .6; of.seed = i ? i : UINT32_MAX;
        of.wet.is = i % 3 == 0; of.rain.is = i % 2 == 0; of.rain.v = (double)real(&s) * 1.1;
        const Cover *c = laid_cover(&m, &of, tiles, of.coats.n);
        RWater w;
        memset(&w, 0, sizeof w);
        w.falls = i % 4 == 0; w.color = (D3){{.3, .5, .6}}; w.clear = 2.; w.murk = i % 2 ? .5 : 0.; w.ripple = 1.; w.foam = 1.; w.metres = (D2){{1.5, (double)odd(&s, 2.f)}};
        const Water *water = laid_water(&m, &w, tiles[1], tiles[2]);
        for (int j = 0; j < 200; j++) {
            V3 p = some(&s, 30.f), at = unit(some(&s, 1.f)), ways[2] = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f)}, marks_ = part(&s);
            V2 uv = {{p.c[0], p.c[1]}};
            float marks[5] = {marks_.c[0], marks_.c[1], j % 2 ? marks_.c[2] : 0.f, j % 4 ? 0.f : .5f, .7f}, foot = real(&s);
            if (j % 25 == 0) { p.c[j / 25 % 3] = odd(&s, 1.f); foot = odd(&s, .1f); uv.c[0] = p.c[0]; }
            if (j % 10 == 0) at = v3(0.f, 0.f, 1.f);
            Lies o;
            c->lies(c->of, p, at, marks, foot, j % 5 == 0, j % 3 ? NULL : &uv, j % 3 ? NULL : ways, &o);
            take_v(o.color); take_f(o.rough); take_v(o.ns);
            float dry[2];
            laid_dry(&of, p, dry);
            take_f(dry[0]); take_f(dry[1]);
            WaterTop top;
            water->top(water->of, uv, marks_, foot, &top);
            take_f(top.lean[0]); take_f(top.lean[1]); take_f(top.white); take_f(top.rough); take_v(top.color);
            take_f(water->there(water->of, uv, marks_, foot));
        }
        mem_close(&m);
    }
}
static void kept(void) {
    char dir[] = "/tmp/relay-art-keep-XXXXXX";
    if (!mkdtemp(dir)) { bad++; return; }
    Plume p;
    if (!plume_named((Text){"incense", 7}, &p)) bad++;
    p.points = 20000;
    for (int round = 0; round < 3; round++) {
        Shelf shelf = {.dir = dir, .worth = 0., .cap = SHELF_CAP};
        Mem m;
        mem_open(&m);
        EffectKeep k;
        // Room for all, for one or two of them, and for none.
        effect_keep_open(&k, &shelf, round == 0 ? EFFECT_KEEP_MOST : round == 1 ? (size_t)3 << 20 : 16);
        PlumeKeep keep = effect_keep(&k);
        for (size_t turn = 0; turn < 2; turn++) for (size_t i = 1; i < 5; i++) {
            size_t steps[] = {i * 4, i * 4 + 1};
            Clouds c = plume_at(&m, &p, (PlumeSteps){steps, 1 + (i == 4), 2}, (PlumeStands){0}, 2, &keep);
            for (size_t j = 0; j < c.n; j++) take_bytes(AT(c, j).thick.p, AT(c, j).thick.n * 4);
        }
        effect_keep_close(&k);
        mem_close(&m);
    }
    // Only what this made: its folder, one within, and the files in that.
    char sub[64];
    uint64_t freed;
    shelf_trim(dir, 0, &freed);
    snprintf(sub, sizeof sub, "%s/smoke", dir);
    rmdir(sub);
    rmdir(dir);
}

// ---- how it looks
static void held(const char *what, float is, float least, float most) {
    take_f(is);
    if (is >= least && is <= most) return;
    printf("%s: %.4f, not %.4f to %.4f\n", what, (double)is, (double)least, (double)most);
    bad++;
}
static float light_of(V3 c) { return .2126f * c.c[0] + .7152f * c.c[1] + .0722f * c.c[2]; }
/// One by itself, alone in the middle of its picture.
static FxNow alone(Mem *m, const char *text, FxAsk *a, Eye *eye, FxHere *here, V3 *at) {
    if (!ask_of(m, text, a)) bad++;
    View v = eye_view();
    V3 round[2] = {v3(-1.f, -1.f, -1.f), v3(1.f, 1.f, 2.f)};
    *eye = eye_fit(&v, (const uint32_t[2]){640, 480}, round, 2, v3(0.f, 0.f, .5f), 1.5f);
    *at = v3(0.f, 0.f, 0.f);
    *here = (FxHere){.at = {at, 1, 1}};
    return (FxNow){.ask = a, .time = 0.f, .here = here, .moments = 1, .eye = eye, .across = 640, .exposure = 1.f, .threads = 4};
}
static void looks(void) {
    Mem mem, *m = &mem;
    FxAsk a;
    Eye eye;
    FxHere here;
    V3 at;
    // Rain is thin streaks that go out upward, sharp where the subject is.
    mem_open(m);
    FxNow n = alone(m, "{\"kind\": \"rain\"}", &a, &eye, &here, &at);
    FxGlow g = fx_made(m, &n);
    float slim = 0.f, up = 0.f;
    const FxLines *drops = &AT(g.lines, 0);
    for (size_t i = 0; i < drops->n; i++) {
        const FxLine *l = &drops->p[i];
        slim += len(sub(l->at[1], l->at[0])) / (l->r[0] + l->r[1]) / (float)drops->n;
        up += light_of(l->c[1]) / light_of(l->c[0]) / (float)drops->n;
    }
    held("a streak of rain, so many times as long as wide", slim, 120.f, 400.f);
    held("its upper end, of its lower", up, 0.f, .5f);
    held("a lens for rain, in the picture's half", fx_lens(&a, &eye, 640) / eye.half[1], 0.f, .003f);
    mem_close(m);
    // An explosion is shown when it is one: some of it still burns, and there is smoke. What it blows off the ground is no star, and has no bright line round it.
    mem_open(m);
    n = alone(m, "{\"kind\": \"explosion\", \"size\": 3}", &a, &eye, &here, &at);
    held("an explosion's cloud, seconds after it went off", fx_blast_cloud(&a, at).time.x, .5f, .9f);
    g = fx_made(m, &n);
    size_t rings = 0;
    for (size_t b = 0; b < g.balls.n; b++) {
        const FxBall *ball = &AT(g.balls, b);
        if (!ball->smoke) continue;
        rings++;
        float edge = 0.f, body = 0.f, edges = 0.f, bodies = 0.f;
        for (int i = 0; i < 64; i++) for (int k = 0; k < 200; k++) {
            float turn = (float)i / 64.f * 6.2831853f, far = (float)k / 200.f * ball->reach, out[4] = {0};
            FxPass p = {.o = v3(cosf(turn) * far, sinf(turn) * far, 3.f), .d = v3(0.f, 0.f, -1.f), .near = 3.f, .off = far, .far = FLT_MAX};
            ball->paint(ball->of, &p, out);
            float light = light_of(v3(out[0], out[1], out[2]));
            if (out[3] > .02f && out[3] < .25f) { edge += light / out[3]; edges += 1.f; }
            if (out[3] > .6f) { body += light / out[3]; bodies += 1.f; }
        }
        held("the edge of its dust, of its middle", edge / mostf(edges, 1.f) / (body / mostf(bodies, 1.f)), 0.f, 1.15f);
    }
    bad += !rings;
    mem_close(m);
    // A splash stays in the picture that is made for its size.
    mem_open(m);
    n = alone(m, "{\"kind\": \"splash\", \"size\": 1}", &a, &eye, &here, &at);
    float top = 0.f;
    for (int i = 0; i < 12; i++) {
        FxSolid solid;
        float off = 0.f;
        n.time = (float)i / 12.f * a.round;
        if (!fx_solid(m, &n, &off, 1, &solid)) continue;
        const Mesh *w = &AT(solid.meshes, 0);
        for (size_t k = 0; k < w->at.n; k++) top = mostf(top, AT(w->at, k).c[2]);
    }
    held("the top of a splash, of its size", top, .4f, .95f);
    mem_close(m);
    // What stands a hand's breadth from a candle is lit by it.
    static const char *const small[2] = {"candle", "lantern"};
    for (int i = 0; i < 2; i++) {
        char text[80];
        snprintf(text, sizeof text, "{\"kind\": \"flame\", \"like\": \"%s\"}", small[i]);
        mem_open(m);
        n = alone(m, text, &a, &eye, &here, &at);
        g = fx_made(m, &n);
        held(small[i], light_of(fx_lights(&g)), .05f, 1.f);
        mem_close(m);
    }
}
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    uint32_t n = argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 1;
    scene_tables(&tables);
    const char *what = argv[1];
    if (!strcmp(what, "made")) {
        made(n, 1);
        uint64_t one = sum;
        sum = 0xcbf29ce484222325u;
        made(n, 6);
        bad += one != sum;
    } else if (!strcmp(what, "asked")) asked(n);
    else if (!strcmp(what, "game")) game(4);
    else if (!strcmp(what, "spoilt")) spoilt(n);
    else if (!strcmp(what, "air")) air(n, 4);
    else if (!strcmp(what, "cover")) cover(n);
    else if (!strcmp(what, "far")) far_off();
    else if (!strcmp(what, "keep")) kept();
    else if (!strcmp(what, "looks")) looks();
    else return 2;
    printf("%zu numbers, %zu bad, %016llx\n", many, bad, (unsigned long long)sum);
    return bad != 0;
}
