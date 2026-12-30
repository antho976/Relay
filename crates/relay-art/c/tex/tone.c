// The colour of a few places: src/tex/tone.rs, and `cover` and `colour` of src/tex/paint.rs, in C.
#include "tex/tone.h"

bool coat_cover(const Coat *l, Batch *b, const Scene *s, Floats out) {
    if (!l->mask) { row_fill(out, 1.f); return true; }
    field_run(l->mask, b, s, out);
    bool any = false;
    for (size_t i = 0; i < out.n; i++) { out.p[i] = fwithin(out.p[i], 0.f, 1.f); any |= out.p[i] > 1e-3f; }
    return any;
}

/// Paint over paint that is still wet: what is under it comes up into it, and they mix by what each swallows of the light and throws back (Kubelka and
/// Munk), so that yellow on blue is green, and not the grey that lies between the two lights.
V3 coat_wet(V3 under, V3 over, float mask, float wet) {
    const float much = mask * (1.f - .55f * wet);
    V3 o;
    for (int j = 0; j < 3; j++) {
        const float a = withinf(under.c[j], .002f, .998f), b = withinf(over.c[j], .002f, .998f), k = (1.f - a) * (1.f - a) / (2.f * a), q = k + ((1.f - b) * (1.f - b) / (2.f * b) - k) * much;
        const float mixed = 1.f + q - sqrtf(q * q + 2.f * q), plain = under.c[j] + (over.c[j] - under.c[j]) * mask;
        o.c[j] = plain + (mixed - plain) * leastf(wet * 2.f, 1.f) * leastf(mask * 4.f, 1.f);
    }
    return o;
}
void coat_colour(const Paint *p, Batch *b, const Scene *s, const Scans *scans, V3s out) {
    size_t n = b->p.n;
    V3 *o = SPAN(out, 0, n);
    if (p->is == PAINT_SCAN) {
        if (scans && scans->color && scans->color(scans->of, p->scan, b, s, out)) return;
        for (size_t i = 0; i < n; i++) o[i] = v3(0.2f, 0.2f, 0.2f);
        return;
    }
    if (p->is != PAINT_RAMP) { V3 c = narrow(p->one); for (size_t i = 0; i < n; i++) o[i] = c; return; }
    size_t had = batch_rows(b), last = p->colours.n - 1;
    Floats at = batch_row(b, 1);
    field_run(&p->field, b, s, at);
    for (size_t i = 0; i < n; i++) {
        float t = fwithin(AT(at, i), 0.f, 1.f) * (float)last;
        size_t k = place((double)t), most = last ? last - 1 : 0;
        if (k > most) k = most;
        V3 a = narrow(AT(p->colours, k)), c = narrow(AT(p->colours, k < last ? k + 1 : last));
        for (int j = 0; j < 3; j++) o[i].c[j] = a.c[j] + (c.c[j] - a.c[j]) * (t - (float)k);
    }
    batch_give(b, had);
}

const char *coat_wrong(const Coat *l, const Batch *b, const Scene *s) {
    if ((unsigned)l->color.is > PAINT_SCAN) return "a paint of no kind there is";
    const char *why = l->mask ? field_wrong(l->mask, b, s) : NULL;
    if (why || l->color.is != PAINT_RAMP) return why;
    if (!l->color.colours.n) return "a ramp of no colours";
    return field_wrong(&l->color.field, b, s);
}

/// What only rays and heights tell: not known here, and a shade at most.
static bool asks_round(const Field *f) {
    switch (f->is) { case F_AO: case F_EDGE: case F_CAVITY: case F_THIN: case F_PROUD: case F_BESIDE: case F_RAISED: case F_SUNK: return true; default: break; }
    for (size_t i = 0; i < f->of.n; i++) if (asks_round(&f->of.p[i])) return true;
    return false;
}

typedef struct { Coats mat; Scene scene; const Scans *scans; uint32_t part; V3s p, n, out; } Tone;
static void toned(void *of, size_t from, size_t to) {
    const Tone *t = of;
    size_t many = to - from;
    const V3 *p = SPAN(t->p, from, many), *n = SPAN(t->n, from, many);
    V3 *o = SPAN(t->out, from, many);
    Batch b;
    batch_open(&b);
    // As fine as a hair is: every pattern shows.
    b.px = 1e-4f;
    for (size_t i = 0; i < many; i++) {
        PUSH(&b.mem, b.p, p[i]);
        PUSH(&b.mem, b.n, n[i]);
        PUSH(&b.mem, b.flat, (V2){{p[i].c[0], p[i].c[2]}});
        PUSH(&b.mem, b.uv, (V2){{0.5f, 0.5f}});
        PUSH(&b.mem, b.part, t->part);
        PUSH(&b.mem, b.at, (uint32_t)i);
        o[i] = v3(0.21f, 0.21f, 0.21f);
    }
    for (size_t k = 0; k < t->mat.n; k++) {
        const Coat *l = &AT(t->mat, k);
        if (l->color.is == PAINT_NONE || (l->mask && asks_round(l->mask))) continue;
        size_t had = batch_rows(&b);
        Floats m = batch_row(&b, 1);
        V3s c = batch_places(&b, 1);
        if (coat_cover(l, &b, &t->scene, m)) {
            coat_colour(&l->color, &b, &t->scene, t->scans, c);
            if (l->wet > 0.) for (size_t i = 0; i < many; i++) o[i] = coat_wet(o[i], AT(c, i), AT(m, i), (float)l->wet);
            else for (size_t i = 0; i < many; i++) for (int j = 0; j < 3; j++) { float x = o[i].c[j], y = AT(c, i).c[j]; o[i].c[j] = x + ((l->multiply ? x * y : y) - x) * AT(m, i); }
        }
        batch_give(&b, had);
    }
    batch_close(&b);
}

const char *tone_at(Coats mat, Frames frames, const Above *above, const Scans *scans, uint32_t part, V3s p, V3s n, unsigned threads, V3s out) {
    if (p.n != n.n || p.n != out.n) return "places, ways they face and colours that are not as many";
    Tone t = {.mat = mat, .scene = {.frames = frames}, .scans = scans, .part = part, .p = p, .n = n, .out = out};
    if (above) t.scene.above = *above;
    // Asked once for all: a batch of one place as each will be, and nothing here is by the pixel.
    if (p.n) {
        Batch b;
        batch_open(&b);
        PUSH(&b.mem, b.p, p.p[0]);
        PUSH(&b.mem, b.n, n.p[0]);
        PUSH(&b.mem, b.flat, (V2){{0.f, 0.f}});
        PUSH(&b.mem, b.uv, (V2){{0.5f, 0.5f}});
        PUSH(&b.mem, b.part, part);
        PUSH(&b.mem, b.at, 0);
        const char *why = NULL;
        for (size_t k = 0; k < mat.n && !why; k++) why = coat_wrong(&mat.p[k], &b, &t.scene);
        batch_close(&b);
        if (why) return why;
    }
    share(p.n, 256, threads, toned, &t);
    return NULL;
}
