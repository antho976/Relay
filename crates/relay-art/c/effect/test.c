// Sheets of frames by themselves, small ones, and ones asked for that are none.
// run: sheets
// run: spoilt
// run: looks
// run: torn
// threads: sheets
#include <stdio.h>
#include "effect/effect.h"
#include "effect/keep.h"
#include <dirent.h>
#include <stdlib.h>
#include <unistd.h>

static uint64_t sum = 1469598103934665603u;
static size_t many, bad;
static void more(const void *p, size_t n) { const uint8_t *b = p; many += n; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static EffectAsk asked(const char *kind) {
    Text t = {kind, strlen(kind)};
    EffectUsual u = effect_usual(t);
    return (EffectAsk){.kind = t, .size = 128, .frames = 2, .fps = 30.f, .looped = false, .color = u.color, .fire = {u.fire[0], u.fire[1]}, .glow = u.glow, .thick = u.thick, .seed = 1, .pace = u.pace, .sixway = true, .vectors = true, .normal = true, .video = true};
}
static float on(void *of, size_t i) { return *(float *)of / (float)(i + 1); }
/// Whether it was drawn, or said why not.
static bool drawn(const EffectAsk *a) {
    Mem m;
    mem_open(&m);
    EffectMade out;
    Wrong w = {{0}};
    bool is = effect_draw(&m, a, 4, &out, &w);
    if (is) {
        for (size_t i = 0; i < out.pictures.n; i++) more(AT(out.pictures, i).png.p, AT(out.pictures, i).png.n);
        more(out.told.p, out.told.n);
        more(out.preview.p, out.preview.n);
        for (size_t i = 0; i < out.film.n; i++) more(AT(out.film, i).p, AT(out.film, i).n);
    } else { bad += !w.why[0]; more(w.why, strlen(w.why)); }
    mem_close(&m);
    return is;
}
static void held(const char *what, float is, float least, float most) {
    more(&is, sizeof is);
    if (is >= least && is <= most) return;
    printf("%s: %.4f, not %.4f to %.4f\n", what, (double)is, (double)least, (double)most);
    bad++;
}
static EffectAsk said(Mem *m, const char *text) {
    Json j;
    JsonWrong w;
    EffectAsk a = {0};
    Text to;
    if (!json_read(m, text, strlen(text), &j, &w) || !effect_read(star_open(m, NULL), &j, &a, &to)) bad++;
    return a;
}
/// How far to a side it is, from its middle, over so much of a cloud's height: the usual distance.
static float spread(const Cloud *c, float from, float to) {
    double all = 0., off = 0.;
    for (size_t k = 0; k < c->n[2]; k++) {
        float z = c->lo.c[2] + (float)k * c->step;
        if (z < from || z > to) continue;
        for (size_t j = 0; j < c->n[1]; j++) for (size_t i = 0; i < c->n[0]; i++) {
            float x = c->lo.c[0] + (float)i * c->step, y = c->lo.c[1] + (float)j * c->step, much = AT(c->thick, (k * c->n[1] + j) * c->n[0] + i);
            all += (double)much;
            off += (double)(much * hypotf(x, y));
        }
    }
    return all > 0. ? (float)(off / all) : 0.f;
}
/// How much it changes from one place to the next, for how much there is of it: lace changes everywhere.
static float torn(const Cloud *c) {
    double all = 0., change = 0.;
    for (size_t k = 0; k + 1 < c->n[2]; k++) for (size_t j = 0; j + 1 < c->n[1]; j++) for (size_t i = 0; i + 1 < c->n[0]; i++) {
        size_t at = (k * c->n[1] + j) * c->n[0] + i;
        float much = AT(c->thick, at);
        all += (double)much;
        change += (double)(fabsf(AT(c->thick, at + 1) - much) + fabsf(AT(c->thick, at + c->n[0]) - much));
    }
    return all > 0. ? (float)(change / all) : 0.f;
}
static void measured(void *of, size_t i, const Cloud *c, const PlumeMoved *moved) {
    (void)i;
    (void)moved;
    float *out = of;
    out[0] = spread(c, -1.f, .02f) / spread(c, .06f, .2f);
    out[1] = torn(c);
}
static bool has(Text t, const char *what) {
    size_t n = strlen(what);
    for (size_t i = 0; i + n <= t.n; i++) if (!memcmp(t.p + i, what, n)) return true;
    return false;
}
static void looks(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    // What goes off once is on its sheet whole, however few frames it has, and goes by as fast as it did.
    static const char *const once[2] = {"explosion", "dust"};
    for (int i = 0; i < 2; i++) {
        char text[100];
        EffectAsk of[2];
        for (int k = 0; k < 2; k++) {
            snprintf(text, sizeof text, "{\"kind\": \"%s\", \"out\": \"a.png\", \"frames\": %d}", once[i], k ? 16 : 64);
            of[k] = said(m, text);
        }
        held("steps of the air on a sheet of 16, of one of 64", of[1].pace * 16.f / (of[0].pace * 64.f), .99f, 1.01f);
        held("seconds of it, of the same", 16.f / of[1].fps / (64.f / of[0].fps), .99f, 1.01f);
        // And has all of it within its frames, asked for as it comes. An explosion's takes too long here.
        if (!i) continue;
        EffectAsk a = said(m, text);
        a.size = 128;
        EffectMade out;
        Wrong w = {{0}};
        if (!effect_draw(m, &a, 4, &out, &w)) { bad++; continue; }
        more(out.told.p, out.told.n);
        held(once[i], has(out.told, "goes out at the side") ? 1.f : 0.f, 0.f, 0.f);
    }
    held("a speed of its own that was said", said(m, "{\"kind\": \"dust\", \"out\": \"a.png\", \"frames\": 16, \"fps\": 24}").fps, 24.f, 24.f);
    held("what goes round is as it was", said(m, "{\"kind\": \"smoke\", \"out\": \"a.png\", \"frames\": 16}").fps, 30.f, 30.f);
    // A fire stands wide on its bed, and is no ball; smoke has billows, and is no lace.
    static const char *const kinds[2] = {"fire", "smoke"};
    for (int i = 0; i < 2; i++) {
        Plume p;
        if (!plume_named((Text){kinds[i], strlen(kinds[i])}, &p)) bad++;
        p.points /= 16;
        size_t step = 90;
        float is[2];
        plume_blow(&p, (PlumeSteps){&step, 1, 1}, (PlumeStands){0}, 4, measured, is);
        if (i) held("how torn smoke is", is[1], .3f, .565f);
        else held("a fire's foot, of what is over it", is[0], 1.2f, 2.f);
    }
    mem_close(m);
}
/// Smoke on the shelf that says of itself what it is not, its sum right all the same: as if none lay there.
static void spoilt_smoke(void) {
    char dir[] = "/tmp/relay-art-smoke-XXXXXX";
    if (!mkdtemp(dir)) { bad++; return; }
    Shelf shelf = {.dir = dir, .worth = 0., .cap = 1 << 20};
    static EffectKeep k;
    effect_keep_open(&k, &shelf, 1 << 20);
    const PlumeKeep keep = effect_keep(&k);
    for (int i = 0; i < 6; i++) {
        Mem m;
        mem_open(&m);
        Cloud c = {.n = {CLOUD_BLOCK + 2, 3, 3}, .lo = v3(0.f, 0.f, 0.f), .step = .1f}, out;
        for (size_t j = 0; j < c.n[0] * 9; j++) PUSH(&m, c.thick, 1.f);
        cloud_blocked(&m, &c);
        if (i == 1) { c.wide[1] = c.wide[0]; c.wide[0] = 1; }
        if (i == 2) c.wide[0] = 1, c.blocks.n = 1;
        if (i == 3) c.step = 0.f;
        if (i == 4) c.step = NAN;
        if (i == 5) c.lo.c[2] = INFINITY;
        uint8_t key[32] = {(uint8_t)i};
        keep.put_disk(keep.of, key, &c, 1e6);
        if (keep.had_disk(keep.of, key, &m, &out) != !i) { printf("smoke %d: %s\n", i, i ? "it comes back as if it were sound" : "it does not come back"); bad++; }
        mem_close(&m);
    }
    effect_keep_close(&k);
    DIR *d = opendir(dir);
    for (const struct dirent *e; d && (e = readdir(d));) { char at[512]; snprintf(at, sizeof at, "%s/%s", dir, e->d_name); if (e->d_name[0] != '.') unlink(at); }
    if (d) closedir(d);
    rmdir(dir);
}
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    if (!strcmp(argv[1], "sheets")) {
        const char *kinds[] = {"dust", "blast"};
        for (int i = 0; i < 2; i++) {
            EffectAsk a = asked(kinds[i]);
            a.wind = i ? 0.5f : 0.f;
            bad += !drawn(&a);
        }
        EffectAsk a = asked("dust");
        size_t steps[] = {1, 6};
        float all = 1.f;
        Mem m;
        mem_open(&m);
        Bytes out[3];
        bad += !effect_numbers(&m, &a, (PlumeSteps){steps, 2, 2}, 2, 16, 0.16f, on, &all, 4, out);
        for (int i = 0; i < 3; i++) more(out[i].p, out[i].n);
        mem_close(&m);
    } else if (!strcmp(argv[1], "looks")) {
        looks();
    } else if (!strcmp(argv[1], "torn")) {
        spoilt_smoke();
    } else {
        for (int i = 0; i < 12; i++) {
            EffectAsk a = asked(i == 0 ? "" : i == 1 ? "dus" : "dust");
            if (i == 2) a.frames = 0;
            if (i == 3) a.frames = 256;
            if (i == 4) a.frames = 1000000;
            if (i == 5) a.cols = 3;
            if (i == 6) a.pace = 0.f;
            if (i == 7) a.pace = NAN;
            if (i == 8) a.size = 0;
            if (i == 9) a.size = UINT32_MAX;
            if (i == 10) a.pace = -4.f;
            if (i == 11) a.cols = 512;
            bad += drawn(&a);
        }
        // Numbers that are none, in what can be drawn all the same.
        for (int i = 0; i < 2; i++) {
            EffectAsk a = asked("dust");
            a.frames = 1;
            a.color.c[1] = NAN;
            if (i == 0) a.wind = NAN, a.fps = 0.f; else a.thick = INFINITY, a.glow = 1e30f;
            drawn(&a);
        }
        Mem m;
        mem_open(&m);
        Bytes out[3];
        EffectAsk a = asked("dust");
        size_t steps[] = {1};
        bad += effect_numbers(&m, &a, (PlumeSteps){steps, 1, 1}, 0, 16, 0.f, on, NULL, 1, out) || effect_numbers(&m, &a, (PlumeSteps){steps, 1, 1}, 1, 18, 0.f, on, NULL, 1, out);
        mem_close(&m);
    }
    printf("%zu bytes, %zu bad, %016llx\n", many, bad, (unsigned long long)sum);
    return bad != 0;
}
