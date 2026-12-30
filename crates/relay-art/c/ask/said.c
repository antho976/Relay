// What is measured of a picture, so that it need not be looked at to know if it came out: the C of `Said` of src/render/draw.rs.
#include "ask/draw.h"

/// Sets that are dark because they are to be.
static const char *const DARK[] = {"night", "hero", "forge", "moon", "crypt"};
static const char *const SIDES[4] = {"left", "top", "right", "bottom"};
static uint32_t less(uint32_t a, uint32_t b) { return a < b ? a : b; }
static uint32_t more(uint32_t a, uint32_t b) { return a > b ? a : b; }
double draw_round(float x, float by) { return round((double)x * (double)by) / (double)by; }

DrawSaid said_of(const Film *f, const Print *p, float exposure, size_t bytes, bool alone) {
    size_t w = f->size[0], h = f->size[1];
    DrawSaid s = {.samples = f->mean, .top = f->top, .noise = f->noise, .worst = f->worst, .worst_at = {f->worst_at[0], f->worst_at[1]}, .done = f->done, .late = f->late, .all = (float)(w * h), .bytes = bytes, .alone = alone};
    for (size_t i = 0; i < w * h; i++) {
        V3 l = AT(f->light, i);
        float strong = alone ? mostf(mostf(l.c[0], l.c[1]), l.c[2]) * exposure : 0.f, k = alone ? withinf((strong - .05f) * 4.f, 0.f, 1.f) : AT(f->subject, i);
        uint32_t x = (uint32_t)(i % w), y = (uint32_t)(i / w);
        bool on[4] = {x == 0, y == 0, x + 1 == w, y + 1 == h};
        V2 shade = AT(f->shade, i);
        if (shade.c[1] > 0.f && shade.c[0] < shade.c[1] * .75f) for (int e = 0; e < 4; e++) s.shade[e] |= on[e];
        if (k <= 0.f) continue;
        s.seen += k;
        if (k > (alone ? .9f : .5f)) {
            if (!s.placed) { s.placed = true; s.area[0] = s.area[2] = x; s.area[1] = s.area[3] = y; }
            s.area[0] = less(s.area[0], x);
            s.area[1] = less(s.area[1], y);
            s.area[2] = more(s.area[2], x);
            s.area[3] = more(s.area[3], y);
            for (int e = 0; e < 4; e++) s.cut[e] |= on[e];
        }
        RenderPixel q = AT(p->px, i);
        float c[3];
        for (int e = 0; e < 3; e++) c[e] = material_to_srgb(q.c[e] / mostf(q.c[3], 1e-4f));
        // White from light and not white of itself: what is over what a screen shows.
        // Of an effect, what is so much brighter than a screen that its colour goes pale.
        s.blown += strong > 3.f || (!alone && leastf(leastf(c[0], c[1]), c[2]) > .985f && l.c[1] * exposure > 1.3f) ? k : 0.f;
        s.dark += q.c[3] > .5f && mostf(mostf(c[0], c[1]), c[2]) < .035f ? k : 0.f;
        s.bright += leastf(c[0] * .2126f + c[1] * .7152f + c[2] * .0722f, 1.f) * k;
    }
    s.own = f->own * s.seen;
    return s;
}
/// Many pictures as one; the area is where any has something, in the picture's own pixels.
DrawSaid said_all(const DrawSaid *l, size_t many) {
    float n = (float)(many ? many : 1);
    DrawSaid s = {.done = true};
    for (size_t i = 0; i < many; i++) {
        const DrawSaid *x = &l[i];
        s.samples += x->samples / n;
        s.top = more(s.top, x->top);
        s.noise += x->noise * x->noise / n;
        if (x->worst > s.worst) { s.worst = x->worst; s.worst_at[0] = x->worst_at[0]; s.worst_at[1] = x->worst_at[1]; }
        s.done &= x->done;
        s.late |= x->late;
        s.seen += x->seen;
        s.all += x->all;
        s.blown += x->blown;
        s.dark += x->dark;
        s.bright += x->bright;
        s.own += x->own;
        for (int k = 0; k < 4 && x->placed; k++) s.area[k] = !s.placed ? x->area[k] : k < 2 ? less(s.area[k], x->area[k]) : more(s.area[k], x->area[k]);
        s.placed |= x->placed;
        for (int k = 0; k < 4; k++) { s.cut[k] |= x->cut[k]; s.shade[k] |= x->shade[k]; }
        s.bytes = s.bytes > x->bytes ? s.bytes : x->bytes;
        s.alone |= x->alone;
        s.effect |= x->effect;
    }
    s.noise = sqrtf(s.noise);
    return s;
}
static const char *sides(Mem *m, const bool on[4]) {
    const char *o = "";
    for (int k = 0; k < 4; k++) if (on[k]) o = *o ? ask_say(m, "%s and %s", o, SIDES[k]) : SIDES[k];
    return o;
}
/// A number as Rust writes it, with no `.0`.
static const char *plain(Mem *m, double x, bool single) {
    char t[REAL_ROOM + 1] = {0};
    size_t n = single ? real32_text((float)x, t) : real_text(x, t);
    if (n > 2 && !memcmp(t + n - 2, ".0", 2)) n -= 2;
    return ask_say(m, "%.*s", (int)n, t);
}
static double part(const DrawSaid *s, float x) { return draw_round(100.f * x / mostf(s->seen, 1e-6f), 10.f); }
Doc *said_told(Mem *m, const DrawSaid *s, const Ask *ask) {
    Doc *find = stuff_doc_list(m), *o = stuff_doc_object(m), *samples = stuff_doc_object(m), *worst = stuff_doc_object(m), *at = stuff_doc_list(m), *of = stuff_doc_object(m), *box = s->placed ? stuff_doc_list(m) : stuff_doc_none(m);
    float coverage = 100.f * s->seen / mostf(s->all, 1.f);
    double blown = part(s, s->blown), dark_ = part(s, s->dark);
    const char *cut = sides(m, s->cut), *shade = sides(m, s->shade);
    int cuts = s->cut[0] + s->cut[1] + s->cut[2] + s->cut[3];
    bool dark = false;
    for (size_t i = 0; i < sizeof DARK / sizeof *DARK; i++) dark |= !strcmp(ask->light.preset, DARK[i]);
#define FIND(...) stuff_doc_add(m, find, stuff_doc_text(m, ask_say(m, __VA_ARGS__)))
    if (s->seen <= 0.f) {
        const V3 *t = s->there;
        if (!s->effect && t) FIND("the subject is not in the picture: it lies from [%.3g, %.3g, %.3g] to [%.3g, %.3g, %.3g], z up and its front to -y; leave out camera from and to, and it is fitted", (double)t[0].c[0], (double)t[0].c[1], (double)t[0].c[2], (double)t[1].c[0], (double)t[1].c[1], (double)t[1].c[2]);
        else if (!s->effect) FIND("the subject is not in the picture: leave out camera from and to, and it is fitted");
    } else {
        // What is looked at closely is not all of the subject; and under a sky the ground goes on past the picture on
        // every side: that is a view, not a thing cut off.
        bool view = ask->camera.on_said || cuts > 2 || (s->cut[0] && s->cut[2]) || (s->cut[1] && s->cut[3]);
        if (cuts && !view && !(s->alone && blown > 25.)) FIND("the subject is cut by the %s of the picture: a smaller camera fill, or leave out from, to and across", cut);
        else if (coverage < 4.f && !s->effect) FIND("the subject is %.1f%% of the picture: a longer lens, a larger fill, or a size nearer its shape", (double)coverage);
        if (s->alone) {
            if (blown > 25.) FIND("too bright to read: %s%% of the effect is brighter than a screen, so its colour goes pale and its shape is lost: a lower glow on it", plain(m, blown, false));
        } else if (blown > 4.) FIND("%s%% of the subject is burnt out to white: exposure -0.5, or a lower light power", plain(m, blown, false));
        const float bright = s->bright / s->seen, own = s->own / s->seen;
        // A black thing in good light is no dark picture; by the graphics card nothing is known of how dark it is of itself.
        if (!s->alone && bright < .16f && dark_ <= 50. && !dark && own > 0.f) { if (bright < own * .7f) FIND("it is dark (brightness %.2f of 1, its own colours %.2f): exposure +0.7", (double)bright, (double)own); }
        else if (!s->alone && bright < .16f && dark_ <= 50. && !dark) FIND("it is dark (brightness %.2f of 1): exposure +0.7, unless it is made of dark things", (double)bright);
        if (!s->alone && dark_ > 50. && !dark) {
            // Black from edge to edge is the inside of it more often than the night.
            if (dark_ > 99. && coverage > 99.) FIND("all of the picture is black: the camera may stand inside the subject; leave out camera from and to, and it is fitted");
            else FIND("%s%% of the subject is black: exposure +0.7, or a light nearer the camera", plain(m, dark_, false));
        }
    }
    if (ask->floor.kind == FLOOR_SHADOW && *shade && ask->back == BACK_CLEAR)
        FIND("the shadow runs out of the picture at the %s: seen only where this is laid over something else, and then: a light from higher up, a smaller camera fill, or a floor of its own (floor={\"shadow\": 0.8, \"mat\": \"#3b2a1c\"})", shade);
    if (!s->done && s->noise > ask->noise * 1.5f)
        FIND("it is noisy still (%.3f where %s was asked, worst at pixel [%u, %u]): more %s", (double)s->noise, plain(m, (double)ask->noise, true), s->worst_at[0], s->worst_at[1], s->late ? "seconds" : "samples");
#undef FIND
    for (int k = 0; k < 2; k++) stuff_doc_add(m, at, stuff_doc_whole(m, s->worst_at[k]));
    for (int k = 0; k < 4 && s->placed; k++) stuff_doc_add(m, box, stuff_doc_whole(m, s->area[k]));
    stuff_doc_set(m, samples, "mean", stuff_doc_real(m, draw_round(s->samples, 1.f)));
    stuff_doc_set(m, samples, "most", stuff_doc_whole(m, s->top));
    stuff_doc_set(m, worst, "noise", stuff_doc_real(m, draw_round(s->worst, 1e4f)));
    stuff_doc_set(m, worst, "at", at);
    stuff_doc_set(m, of, "covers", stuff_doc_real(m, draw_round(coverage, 10.f)));
    stuff_doc_set(m, of, "box", box);
    stuff_doc_set(m, of, "brightness", stuff_doc_real(m, draw_round(s->bright / mostf(s->seen, 1e-6f), 100.f)));
    stuff_doc_set(m, of, "white", stuff_doc_real(m, blown));
    stuff_doc_set(m, of, "black", stuff_doc_real(m, dark_));
    stuff_doc_set(m, o, "samples", samples);
    stuff_doc_set(m, o, "noise", stuff_doc_real(m, draw_round(s->noise, 1e4f)));
    stuff_doc_set(m, o, "noise_worst", worst);
    stuff_doc_set(m, o, "stopped_by", stuff_doc_text(m, s->late ? "time" : s->done ? "clean" : "samples"));
    stuff_doc_set(m, o, "subject", of);
    stuff_doc_set(m, o, "findings", find);
    stuff_doc_set(m, o, "scene_mb", stuff_doc_real(m, draw_round((float)s->bytes / 1e6f, 10.f)));
    return o;
}
