// Sheets of frames by themselves, small ones, and ones asked for that are none.
// run: sheets
// run: spoilt
// threads: sheets
#include <stdio.h>
#include "effect/effect.h"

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
