// The pictures a thing has, done over in another hand. Painted: fine grain becomes strokes, the light it would stand in is laid into its colour,
// edges are picked out and hollows go cool and dark. Toon: a few flat colours, and a line where it folds. A picture that repeats goes the same way.
#include "look/in.h"
#include "paint/bake.h"
#include "tex/noise.h"
void guise_onto_tangents(Mem *m, Mesh *io, V4s *out);

#define FLAT ((Wrap){{0, 0, 0}})

// ---- strokes: each pixel has the mean of the calmest of the four squares it is a corner of (Kuwahara), so grain goes and edges stay
typedef struct { const Labs *in; Labs *out; int64_t side; int r; bool wraps; } Calming;
enum { BANDS = 32 };
static void calm_band(void *of, size_t from, size_t to) {
    const Calming *q = of;
    const int64_t n = q->side, r = q->r;
    Mem own;
    mem_open(&own);
    typedef struct { double l, a, b, ll; } Sum;
    LIST(Sum, Sums);
    Sums sums = {0};
    const int64_t wide = n + 2 * r + 1;
    for (size_t band = from; band < to; band++) {
        const int64_t y0 = (int64_t)band * BANDS, y1 = y0 + BANDS < n ? y0 + BANDS : n, high = y1 - y0 + 2 * r + 1;
        SIZED(&own, sums, (size_t)(wide * high));
        for (int64_t x = 0; x < wide; x++) sums.p[x] = (Sum){0., 0., 0., 0.};
        for (int64_t j = 1; j < high; j++) {
            Sum row = {0., 0., 0., 0.};
            int64_t y = y0 - r + j - 1;
            y = q->wraps ? ((y % n) + n) % n : y < 0 ? 0 : y >= n ? n - 1 : y;
            sums.p[j * wide] = row;
            for (int64_t i = 1; i < wide; i++) {
                int64_t x = i - 1 - r;
                x = q->wraps ? ((x % n) + n) % n : x < 0 ? 0 : x >= n ? n - 1 : x;
                const Lab c = AT(*q->in, y * n + x);
                row.l += (double)c.l; row.a += (double)c.a; row.b += (double)c.b; row.ll += (double)c.l * (double)c.l;
                const Sum up = sums.p[(j - 1) * wide + i];
                sums.p[j * wide + i] = (Sum){row.l + up.l, row.a + up.a, row.b + up.b, row.ll + up.ll};
            }
        }
        for (int64_t y = y0; y < y1; y++) for (int64_t x = 0; x < n; x++) {
            const double many = (double)((r + 1) * (r + 1));
            double l = 0., a = 0., b = 0., all = 0.;
            for (int k = 0; k < 4; k++) {
                const int64_t i0 = x + (k & 1 ? r : 0), j0 = y - y0 + (k & 2 ? r : 0), i1 = i0 + r + 1, j1 = j0 + r + 1;
                const Sum p = sums.p[j1 * wide + i1], s = sums.p[j0 * wide + i1], t = sums.p[j1 * wide + i0], u = sums.p[j0 * wide + i0];
                const double ml = (p.l - s.l - t.l + u.l) / many, v = most((p.ll - s.ll - t.ll + u.ll) / many - ml * ml, 0.);
                // The calmest counts most, not alone: else the squares show.
                const double w = 1. / (1e-7 + v * v * 1e3 + v * 1e-3);
                l += ml * w; a += (p.a - s.a - t.a + u.a) / many * w; b += (p.b - s.b - t.b + u.b) / many * w; all += w;
            }
            AT(*q->out, y * n + x) = (Lab){(float)(l / all), (float)(a / all), (float)(b / all)};
        }
    }
    mem_close(&own);
}
static Labs calmed(Mem *m, const Labs *in, size_t side, int r, bool wraps, unsigned threads) {
    Labs out = {0};
    SIZED(m, out, in->n);
    if (r < 1) { copy(out.p, in->p, in->n * sizeof *in->p); return out; }
    Calming q = {in, &out, (int64_t)side, r, wraps};
    share((side + BANDS - 1) / BANDS, 1, threads, calm_band, &q);
    return out;
}

typedef struct {
    GuiseIs is; const Hues *h;
    size_t side; const Labs *calm, *wide;
    const Mips *color, *normal, *orm, *glow; size_t lc, ln, lo, lg;       // which copy of each is as large as what is painted
    const Model *model; const Ids *faces; const Small *dark, *edge, *deep; const Flags *crease;      // NULL: a picture that repeats
    float metres, large, low, high, ink; bool body, leaf;
    double across;
    uint8_t *c, *n, *o, *g; unsigned channels;
} Redoing;
static const uint8_t *at_mip(const Mips *p, size_t level, size_t side, size_t x, size_t y) {
    const Mip *k = &SPOT(p->c, level < p->n ? level : p->n - 1);
    const size_t i = x * k->side / side, j = y * k->side / side;
    return k->px + (j * k->side + i) * 4;
}
static uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + .5f); }
static float from_line(V3 p, V3 a, V3 b) { const V3 d = sub(b, a); const float t = withinf(dot(sub(p, a), d) / mostf(dot(d, d), 1e-20f), 0.f, 1.f); return len(sub(p, add(a, mul(d, t)))); }
/// Foliage in life is nearly black; painted it is the green one thinks of.
static Lab foliage(Lab c) { return (Lab){c.l * .80f + .25f, c.a * 1.5f, c.b * 1.5f + .012f}; }
static void over_rows(void *of, size_t from, size_t to) {
    const Redoing *q = of;
    static const float DITHER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    const V3 light = unit(v3(-.25f, -.45f, .86f));
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < q->side; x++) {
        const size_t at = y * q->side + x;
        const uint8_t *src = at_mip(q->color, q->lc, q->side, x, y);
        const uint8_t *orm = q->orm->n ? at_mip(q->orm, q->lo, q->side, x, y) : NULL, *nm = q->normal->n ? at_mip(q->normal, q->ln, q->side, x, y) : NULL;
        const uint32_t f = q->faces ? AT(*q->faces, at) : 0;
        Lab lab = AT(*q->calm, at);
        const Lab wide = AT(*q->wide, at);
        const float u = ((float)x + .5f) / (float)q->side, v = ((float)y + .5f) / (float)q->side;
        const float shade = orm ? (float)orm[0] / 255.f : 1.f;
        float rough = orm ? (float)orm[1] / 255.f : .8f, metal = orm ? (float)orm[2] / 255.f : 0.f;
        const V3 t = nm ? unit(v3((float)nm[0] / 127.5f - 1.f, (float)nm[1] / 127.5f - 1.f, (float)nm[2] / 127.5f - 1.f)) : v3(0.f, 0.f, 1.f);
        V3 p = v3(u * (float)q->across, v * (float)q->across, 0.f), n = t, plain = v3(0.f, 0.f, 1.f);
        float dark = 0.f, edge = 0.f, deep = 0.f, up = .5f, line = HUGE_VALF;
        if (q->model && f != UINT32_MAX) {
            const Spot s = bake_spot(q->model, f, q->side, (float)x + .5f, (float)y + .5f, true, NULL);
            V3 fr[3];
            bake_frame(q->model, f, q->side, (float)x + .5f, (float)y + .5f, fr);
            p = s.p; plain = s.n;
            n = !nm ? plain : unit(add(add(mul(fr[0], t.c[0]), mul(fr[1], t.c[1])), mul(fr[2], t.c[2])));
            // A little of it lies on everything that has a neighbour: only what is more than that is shade.
            dark = withinf((1.f - small_at(q->dark, u, v) - .45f) / .55f, 0.f, 1.f); edge = small_at(q->edge, u, v); deep = small_at(q->deep, u, v);
            // What sees nothing but the inside of its own thing is never seen, or it is a sheet that lies the wrong way round: then it is the outside.
            if (small_at(q->dark, u, v) < .06f) { dark = deep = 0.f; n = plain = mul(plain, -1.f); }
            deep = withinf((deep - .35f) / .65f, 0.f, 1.f);
            // A leaf's shade is its crown's, not that of the leaf beside it.
            if (q->leaf) { dark = edge = deep = 0.f; n = plain; }
            up = (p.c[2] - q->low) / mostf(q->high - q->low, 1e-4f);
            if (q->is == GUISE_TOON) {
                const Mesh *mesh = q->model->mesh;
                for (size_t k = 0; k < 3; k++) if (AT(*q->crease, (size_t)f * 3 + k)) line = leastf(line, from_line(p, AT(mesh->at, AT(mesh->corners, (size_t)f * 3 + k)), AT(mesh->at, AT(mesh->corners, (size_t)f * 3 + (k + 1) % 3))));
            }
        } else if (q->is == GUISE_PAINTED) {
            // Of a picture that repeats: how its own heights bend.
            const uint8_t *e = nm ? at_mip(q->normal, q->ln, q->side, (x + 1) % q->side, y) : NULL, *w = nm ? at_mip(q->normal, q->ln, q->side, (x + q->side - 1) % q->side, y) : NULL;
            const uint8_t *s = nm ? at_mip(q->normal, q->ln, q->side, x, (y + 1) % q->side) : NULL, *b = nm ? at_mip(q->normal, q->ln, q->side, x, (y + q->side - 1) % q->side) : NULL;
            if (nm) { const float bend = (float)(e[0] - w[0]) / 255.f + (float)(b[1] - s[1]) / 255.f; edge = withinf(bend * 1.6f, 0.f, 1.f) * .7f; deep = withinf(-bend * 1.6f, 0.f, 1.f); }
        }
        const float s = q->large;
        if (q->is == GUISE_RETRO) {
            lab.a *= 1.12f; lab.b *= 1.12f;
            lab.l *= .75f + .25f * shade;
        } else if (q->is == GUISE_TOON) {
            // One colour a stuff, with a breath of what it had.
            lab = (Lab){wide.l + (lab.l - wide.l) * (q->body ? .75f : .42f), wide.a + (lab.a - wide.a) * .8f, wide.b + (lab.b - wide.b) * .8f};
            lab = guise_hue_drawn(q->h, lab, .8f);
            lab.a *= 1.26f; lab.b *= 1.26f;
            if (metal > .5f) lab.l = lab.l * .9f + .05f + .10f * smoothstep((n.c[2] + .1f) * 3.f);
            lab.l = withinf(lab.l * 1.03f, 0.f, .97f);
            // Shade is laid flat too: there, or not.
            const float in = smoothstep(((q->body ? .45f : .38f) - (1.f - mostf(dark, .8f * deep))) * 7.f);
            lab.l *= 1.f - .22f * in; lab.b -= .012f * in;
            if (line < HUGE_VALF) { const float w = q->ink * .5f, on = 1.f - smoothstep((line / mostf(w, q->metres) - .75f) / .5f); lab.l *= 1.f - .78f * on; lab.a *= 1.f - .6f * on; lab.b *= 1.f - .6f * on; }
            rough = .9f; metal = 0.f;
        } else {
            const float grain = q->body ? .35f : 1.f;
            // Laid on with a brush: long soft strokes, one a little lighter, the next a little warmer.
            const V3 a = fabsf(plain.c[2]) > .7f ? v3(1.f, 0.f, 0.f) : v3(0.f, 0.f, 1.f), b = unit(cross(plain, a)), w = cross(b, plain);
            const float bend = 2.f * noise_smooth(mul(p, 1.f / (s * .22f)), 61, FLAT);
            const V3 k = v3((dot(p, b) + .25f * s * .06f * bend) / (s * .013f), dot(p, w) / (s * .075f) + bend, dot(p, plain) / (s * .03f));
            const float stroke = noise_smooth(k, 62, FLAT) - .5f, broad = noise_smooth(mul(k, .36f), 63, FLAT) - .5f;
            lab = guise_hue_drawn(q->h, lab, .7f);
            if (q->leaf) lab = foliage(lab);
            const float strong = q->leaf ? 1.f : 1.24f;
            lab.a *= strong; lab.b *= strong;
            lab.l += grain * (.050f * stroke + .055f * broad);
            lab.a += grain * .008f * broad; lab.b += grain * .014f * broad;
            // The light it is painted in: from above and a little from before, and what the relief makes of it.
            const float flat = q->leaf ? 0.f : dot(plain, light), lit = q->leaf ? 0.f : dot(n, light);
            lab.l *= 1.f + (q->body ? .10f : .16f) * flat + .42f * withinf(lit - flat, -.6f, .6f);
            if (q->model) { lab.l *= .90f + .13f * withinf(up, 0.f, 1.f); lab.b += .010f * (up - .5f); }
            // Shade is a colour, not less light: cool and rich.
            const float in = 1.f - (1.f - .65f * dark) * (1.f - .40f * (1.f - shade)) * (1.f - .35f * deep);
            lab.l *= 1.f - .46f * in; lab.a = lab.a * (1.f + .06f * in) + .003f * in; lab.b = lab.b * (1.f - .10f * in) - .014f * in;
            // And edges are picked out by hand, so not everywhere as much.
            const float ragged = .55f + .9f * noise_smooth(mul(p, 1.f / (s * .035f)), 64, FLAT), on = smoothstep((edge * ragged - .28f) * 2.6f) * (q->body ? .25f : 1.f);
            lab.l += on * (metal > .5f ? .24f : .15f); lab.b += .012f * on;
            if (metal > .5f) {
                // Metal has its shine painted on: dark, a band of sky, dark again.
                const float sky = smoothstep((n.c[2] - .05f) * 2.2f), foot = smoothstep((-n.c[2] - .35f) * 2.f);
                lab.l = lab.l * (.72f + .42f * sky + .16f * foot) + .05f * sky; lab.b -= .012f * sky;
            }
            // Nothing in a painting is as dark as life: its depths still have a colour.
            lab.l = withinf(.06f + 1.02f * lab.l, .08f, .97f);
            rough = rough + (.80f - rough) * (metal > .5f ? .55f : .70f); metal *= .35f;
        }
        const V3 c = guise_hue_light(lab);
        uint8_t *to_ = q->c + at * q->channels;
        for (int k = 0; k < 3; k++) {
            float z = guise_hue_srgb(SPOT(c.c, k));
            if (q->is == GUISE_RETRO) z = floorf(z * 31.f + (SPOT(DITHER, (y % 4) * 4 + x % 4) + .5f) / 16.f) / 31.f;
            to_[k] = byte(z);
        }
        if (q->channels == 4) to_[3] = q->is == GUISE_RETRO || q->is == GUISE_TOON ? (src[3] >= 110 ? 255 : 0) : src[3];
        if (q->n) { const float keep = .42f; const V3 w = unit(v3(t.c[0] * keep, t.c[1] * keep, t.c[2])); for (int k = 0; k < 3; k++) q->n[at * 3 + (size_t)k] = byte(SPOT(w.c, k) * .5f + .5f); }
        q->o[at * 3] = q->is == GUISE_PAINTED ? byte(.45f + .55f * shade) : q->is == GUISE_TOON ? 255 : orm ? orm[0] : 255; q->o[at * 3 + 1] = byte(rough); q->o[at * 3 + 2] = byte(metal);
        if (q->g) { const uint8_t *g = at_mip(q->glow, q->lg, q->side, x, y); for (int k = 0; k < 3; k++) q->g[at * 3 + (size_t)k] = g[k]; }
    }
}
static size_t level_for(const Mips *p, size_t side) { size_t k = 0; while (k + 1 < p->n && p->c[k].side > side) k++; return k; }
static Mips mips_one(const Slot *s, GuisePic is) { return s->pic[is]; }
/// One set of pictures; `model` and what goes with it only where they lie on a thing.
static void painted_set(Mem *m, const Slot *set, GuiseSheet *io, size_t side, Redoing q, bool holes, bool wraps, unsigned threads) {
    Mem own;
    mem_open(&own);
    const Mips c = mips_one(set, GUISE_COLOR), n = mips_one(set, GUISE_NORMAL), o = mips_one(set, GUISE_ORM), g = mips_one(set, GUISE_GLOW);
    q.color = &c; q.normal = &n; q.orm = &o; q.glow = &g;
    q.side = side;
    q.lc = level_for(&c, side); q.ln = level_for(&n, side); q.lo = level_for(&o, side); q.lg = level_for(&g, side);
    Labs lab = {0};
    SIZED(&own, lab, side * side);
    for (size_t y = 0; y < side; y++) for (size_t x = 0; x < side; x++) { const uint8_t *p = at_mip(&c, q.lc, side, x, y); lab.p[y * side + x] = guise_hue_lab(v3(guise_hue_linear((float)p[0] / 255.f), guise_hue_linear((float)p[1] / 255.f), guise_hue_linear((float)p[2] / 255.f))); }
    const float r = q.large * (q.is == GUISE_TOON ? .010f : .0065f) / mostf(q.metres, 1e-7f);
    const int at_most = (int)side / 90 + 1;
    int px = q.is == GUISE_RETRO ? 0 : (int)withinf(r, 1.f, (float)at_most);
    if (q.body && px > (int)side / 400 + 1) px = (int)side / 400 + 1;
    const Labs calm = calmed(&own, &lab, side, px, wraps, threads);
    const Labs wide = q.is == GUISE_TOON ? calmed(&own, &calm, side, px * 3 + 2, wraps, threads) : calm;
    q.calm = &calm; q.wide = &wide;
    q.channels = holes ? 4 : 3;
    Bytes out[4] = {{0}, {0}, {0}, {0}};
    SIZED(&own, out[0], side * side * q.channels);
    if (n.n && q.is == GUISE_PAINTED) SIZED(&own, out[1], side * side * 3);
    SIZED(&own, out[2], side * side * 3);
    if (g.n) SIZED(&own, out[3], side * side * 3);
    q.c = out[0].p; q.n = out[1].p; q.o = out[2].p; q.g = out[3].p;
    share(side, 8, threads, over_rows, &q);
    io->size = (uint32_t)side;
    io->pic[GUISE_COLOR] = guise_tone_png(m, out[0].p, side, q.channels, true);
    io->pic[GUISE_NORMAL] = out[1].n ? guise_tone_png(m, out[1].p, side, 3, false) : (Bytes){0};
    io->pic[GUISE_ORM] = guise_tone_png(m, out[2].p, side, 3, false);
    io->pic[GUISE_GLOW] = out[3].n ? guise_tone_png(m, out[3].p, side, 3, true) : (Bytes){0};
    mem_close(&own);
}
static bool holed(const Mips *p) { if (!p->n) return false; const Mip *k = &p->c[0]; for (size_t i = 0; i < k->side * k->side; i++) if (k->px[i * 4 + 3] < 250) return true; return false; }
static size_t wanted(const RGuise *look, GuiseIs is, size_t had) {
    size_t to = look->size ? look->size : is == GUISE_RETRO ? 128 : had / 2 > 512 ? had / 2 : 512;
    return to < had ? to : had;
}

static bool own_color(const Mesh *m, uint32_t f) { const Layer *t = mesh_layer(m, "tint"); return t && t->data.kind == OF_V3 && len(AT(t->data.v3, f)) > 0.f; }
// ---- what has no picture: most of a house, a bough, a rock is of one stuff a part. Here it is given one, to be painted like the others
typedef struct { const Mesh *mesh; const Skin *s; const Model *model; const Ids *faces; const Layer *tint; size_t side; uint8_t *c, *o; } Plain;
static void plain_rows(void *of, size_t from, size_t to) {
    const Plain *q = of;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < q->side; x++) {
        const size_t at = y * q->side + x;
        const uint32_t f = AT(*q->faces, at);
        uint8_t *c = q->c + at * 4, *o = q->o + at * 4;
        c[0] = c[1] = c[2] = 128; c[3] = 255;
        o[0] = 255; o[1] = 200; o[2] = 0; o[3] = 255;
        if (f == UINT32_MAX) continue;
        const Spot spot = bake_spot(q->model, f, q->side, (float)x + .5f, (float)y + .5f, true, NULL);
        const Tri3 t = guise_tone_tri(q->mesh, f);
        Tone tone = {.rough = .8f, .shade = 1.f};
        const V3 own = q->tint ? AT(q->tint->data.v3, f) : v3(0.f, 0.f, 0.f);
        if (len(own) > 0.f) tone.color = own; else tone = guise_tone_at(q->s, f, guise_tone_share(spot.p, &t), 0.f);
        for (int k = 0; k < 3; k++) c[k] = byte(guise_hue_srgb(SPOT(tone.color.c, k)));
        o[0] = byte(tone.shade); o[1] = byte(tone.rough); o[2] = byte(tone.metal);
    }
}
static void painted_plain(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, Redoing q, float large, unsigned threads);
/// Whether the picture that repeats over all of that material is what is painted, not the thing.
static bool tiled(const RGuise *l, const char *mat) { for (size_t i = 0; mat && i < l->tiled.n; i++) if (recipe_is(l->tiled.p[i], mat)) return true; return false; }

void guise_paint_over(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads) {
    const GuiseIs is = guise_is(look);
    Mesh *mesh = &out->mesh;
    const size_t n = faces_of(mesh);
    Box3 box;
    if (!mesh_box(mesh, &box)) return;
    const float large = withinf(len(sub(box.hi, box.lo)), .1f, 1e4f), hand = withinf(large, .25f, 2.2f);
    for (size_t i = 0; i < g->sheets.n; i++) {
        GuiseSheet o = g->sheets.p[i];
        const Slot *set = NULL;
        Mem own;
        mem_open(&own);
        Flags on = {0};
        SIZED(&own, on, n);
        FILL(on, 0);
        size_t any = 0;
        for (uint32_t f = 0; f < n; f++) { const uint32_t k = guise_tone_slot(s, f); if (k < g->mats.n && !strcmp(g->mats.p[k], o.material) && !own_color(mesh, f)) { on.p[f] = 1; set = &s->slots.p[k]; any++; } }
        Layout l;
        Wrong w;
        if (!any || !set->pic[GUISE_COLOR].n) { PUSH(m, out->sheets, o); mem_close(&own); continue; }
        const size_t side = wanted(look, is, set->pic[GUISE_COLOR].c[0].side);
        const Layer *uv = mesh_layer(mesh, "uv");
        Redoing q = {.is = is, .h = h, .large = hand, .low = box.lo.c[2], .high = box.hi.c[2], .ink = mostf((float)look->ink, .002f), .body = g->hangs.n > 0, .metres = hand / (float)side, .across = (double)hand};
        const bool holes = holed(&set->pic[GUISE_COLOR]);
        if (!uv || !uv_kept(&own, mesh, on, (uint32_t)side, threads, &l, &w)) { painted_set(m, set, &o, side, q, holes, true, threads); PUSH(m, out->sheets, o); mem_close(&own); continue; }
        const V4s tangent = bake_tangents(&own, mesh, uv->data.v2);
        const Model model = bake_model(&own, mesh, &l, tangent);
        size_t twice;
        const Ids faces = bake_raster(&own, &l, side, 6, threads, &twice);
        Fields want = {0};
        PUSH(&own, want, ((Field){.is = F_AO, .a = (double)hand * .20}));
        PUSH(&own, want, ((Field){.is = F_EDGE, .a = (double)hand * .012}));
        PUSH(&own, want, ((Field){.is = F_CAVITY, .a = (double)hand * .022}));
        const Probes seen = bake_probes(&own, &model, NULL, want, side > 1024 ? 1024 : side, threads);
        Flags crease = {0};
        SIZED(&own, crease, n * 3);
        FILL(crease, 0);
        if (is == GUISE_TOON) {
            Mesh bare = mesh_of_tris(&own, mesh->at, (Tris){0});
            bare.from = mesh->from; bare.corners = mesh->corners;
            bare = mesh_weld(&own, &bare, 1e-6f, 1);
            if (faces_of(&bare) == n) {
                const EdgeMap e = edges_of(&own, &bare, threads);
                for (size_t k = 0; k < e.ends.n; k++) {
                    uint32_t two[2];
                    // A sheet's rim has a line, and a sharp fold; a round one has none: that is the outline's.
                    const bool pair = edge_twins(&e, k, two);
                    if (pair && dot(unit(face_way(mesh, two[0])), unit(face_way(mesh, two[1]))) > (g->hangs.n ? .30f : .72f)) continue;
                    if (g->hangs.n && (!pair || guise_tone_fine(g, AT(mesh->corners, AT(e.corners, AT(e.start, k)))) > .3f)) continue;
                    for (uint32_t c = AT(e.start, k); c < AT(e.start, k + 1); c++) AT(crease, AT(e.corners, c)) = 1;
                }
            }
        }
        q.model = &model; q.faces = &faces; q.dark = &seen.p[0].small; q.edge = &seen.p[1].small; q.deep = &seen.p[2].small; q.crease = &crease;
        q.leaf = set->is == SLOT_LEAF;
        q.metres = 1.f / mostf(l.said.density, 1e-6f);
        painted_set(m, set, &o, side, q, holes, false, threads);
        PUSH(m, out->sheets, o);
        mem_close(&own);
    }
    if (is == GUISE_PAINTED) for (size_t i = 0; i < s->slots.n && i < g->mats.n; i++) {
        // Leaves whose picture the engine has by their kind alone: only their colour is ours.
        const Slot *x = &s->slots.p[i];
        if (x->is != SLOT_LEAF || x->pictured) continue;
        size_t k = 0;
        while (k < out->worn.n && !recipe_is(out->worn.p[k].name, g->mats.p[i])) k++;
        if (k == out->worn.n) PUSH(m, out->worn, ((RStuff){.name = recipe_words(g->mats.p[i])}));
        RStuff *w = &out->worn.p[k];
        const V3 c = guise_hue_light(foliage(guise_hue_drawn(h, guise_hue_lab(x->plain.color), .7f)));
        w->color = (RD3Opt){true, {{(double)c.c[0], (double)c.c[1], (double)c.c[2]}}};
        if (w->other.is) { const V3 o = guise_hue_light(foliage(guise_hue_drawn(h, guise_hue_lab(v3((float)w->other.v.c[0], (float)w->other.v.c[1], (float)w->other.v.c[2])), .7f))); w->other.v = (D3){{(double)o.c[0], (double)o.c[1], (double)o.c[2]}}; }
    }
    const Redoing q = {.is = is, .h = h, .large = hand, .low = box.lo.c[2], .high = box.hi.c[2], .ink = mostf((float)look->ink, .002f), .body = g->hangs.n > 0, .across = (double)hand};
    painted_plain(m, look, g, s, h, out, q, large, threads);
}
static void painted_plain(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, Redoing q, float large, unsigned threads) {
    (void)h;
    Mesh *mesh = &out->mesh;
    const size_t n = faces_of(mesh);
    const Layer *mats = mesh_layer(mesh, "mat");
    Mem own;
    mem_open(&own);
    Flags on = {0};
    SIZED(&own, on, n);
    size_t any = 0;
    double area = 0.;
    for (uint32_t f = 0; f < n; f++) {
        const uint32_t k = mats ? AT(mats->data.u32, f) : 0;
        const Slot *x = k < s->slots.n ? &s->slots.p[k] : NULL;
        // What is seen through, glows or is water keeps its stuff: that is more than a colour.
        on.p[f] = own_color(mesh, f) || (x && !tiled(look, k < g->mats.n ? g->mats.p[k] : NULL) && x->is == SLOT_SOLID && !x->pictured && !x->inked && !(x->stuff && x->stuff->cut.is) && len(x->plain.glow) < .05f);
        any += on.p[f];
        if (on.p[f]) area += (double)len(face_way(mesh, f)) * .5;
    }
    if (!any) { mem_close(&own); return; }
    // About a hundred pixels a metre: strokes are broad.
    size_t side = look->size;
    if (!side) { side = 256; while (side < 2048 && (double)(side * side) * .55 < area * (large > 3.f ? 110. * 110. : 260. * 260.)) side *= 2; }
    const Layout l = uv_unwrap(&own, mesh, on, (UvAsk){.size = (uint32_t)side, .margin = 3}, (Floats){0}, threads);
    Data uv = {.kind = OF_V2}, mat = {.kind = OF_U32};
    uv.v2 = (V2s){0}; mat.u32 = (Ids){0};
    const Layer *had = mesh_layer(mesh, "uv");
    SIZED(m, uv.v2, n * 3);
    SIZED(m, mat.u32, n);
    const char *name = guise_say(m, "M_%s_Painted", !strncmp(g->name, "SM_", 3) || !strncmp(g->name, "SK_", 3) ? g->name + 3 : g->name);
    for (size_t f = 0; f < n; f++) {
        mat.u32.p[f] = on.p[f] ? (uint32_t)out->mats.n : mats ? AT(mats->data.u32, f) : 0;
        for (size_t k = 0; k < 3; k++) uv.v2.p[f * 3 + k] = on.p[f] ? AT(l.uv, f * 3 + k) : had && had->data.kind == OF_V2 ? AT(had->data.v2, f * 3 + k) : (V2){{.5f, .5f}};
    }
    // Baked while the faces still are of what they were.
    const V4s way = bake_tangents(&own, mesh, uv.v2);
    const Model model = bake_model(&own, mesh, &l, way);
    size_t twice;
    const Ids faces = bake_raster(&own, &l, (uint32_t)side, 3, threads, &twice);
    Bytes c = {0}, o = {0};
    SIZED(&own, c, side * side * 4);
    SIZED(&own, o, side * side * 4);
    const Layer *tint = mesh_layer(mesh, "tint");
    Plain p = {mesh, s, &model, &faces, tint, side, c.p, o.p};
    share(side, 8, threads, plain_rows, &p);
    Slot set = {.pictured = true};
    set.pic[GUISE_COLOR] = (Mips){.c = {{side, c.p}}, .n = 1};
    set.pic[GUISE_ORM] = (Mips){.c = {{side, o.p}}, .n = 1};
    Fields want = {0};
    PUSH(&own, want, ((Field){.is = F_AO, .a = (double)q.large * .20}));
    PUSH(&own, want, ((Field){.is = F_EDGE, .a = (double)q.large * .012}));
    PUSH(&own, want, ((Field){.is = F_CAVITY, .a = (double)q.large * .022}));
    const Probes seen = bake_probes(&own, &model, NULL, want, side > 1024 ? 1024 : (uint32_t)side, threads);
    Flags crease = {0};
    SIZED(&own, crease, n * 3);
    FILL(crease, 0);
    q.model = &model; q.faces = &faces; q.dark = &seen.p[0].small; q.edge = &seen.p[1].small; q.deep = &seen.p[2].small; q.crease = &crease;
    q.metres = 1.f / mostf(l.said.density, 1e-6f);
    GuiseSheet sheet = {.material = name};
    painted_set(m, &set, &sheet, side, q, false, false, threads);
    if (!mesh_set(m, mesh, "uv", BY_CORNER, &uv) || !mesh_set(m, mesh, "mat", BY_FACE, &mat)) give_up("a place in a new picture");
    PUSH(m, out->mats, name);
    PUSH(m, out->sheets, sheet);
    guise_onto_tangents(m, mesh, NULL);
    // Its marks are in the picture now.
    size_t left = 0;
    for (size_t i = 0; i < mesh->layers.n; i++) if (strcmp(mesh->layers.p[i].name, "tint") && strcmp(mesh->layers.p[i].name, "bit")) mesh->layers.p[left++] = mesh->layers.p[i];
    mesh->layers.n = left;
    mem_close(&own);
}

const char *guise_tile(Mem *m, const RGuise *look, GuiseSheet *io, double metres, unsigned threads) {
    const GuiseIs is = guise_is(look);
    if (is != GUISE_PAINTED && is != GUISE_TOON && is != GUISE_RETRO) return NULL;
    Mem own;
    mem_open(&own);
    Guised g = {.name = "tile"};
    PUSH(&own, g.mats, io->material);
    PUSH(&own, g.sheets, *io);
    V2s none = {0};
    SIZED(&own, none, 0);
    if (!mesh_set(&own, &g.mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = none})) give_up("a picture alone");
    const Skin s = guise_tone_skin(&own, &g, NULL, false, 1);
    const Slot *set = &AT(s.slots, 0);
    if (!set->pic[GUISE_COLOR].n) { mem_close(&own); return "its picture cannot be read"; }
    const Hues h = guise_hue_all(look);
    size_t side = wanted(look, is, set->pic[GUISE_COLOR].c[0].side);
    if (is == GUISE_RETRO && !look->size) side = side > 64 ? 64 : side;
    const Redoing q = {.is = is, .h = &h, .large = (float)within(metres, .25, 2.2), .metres = (float)(metres / (double)side), .across = metres, .ink = .004f};
    painted_set(m, set, io, side, q, holed(&set->pic[GUISE_COLOR]), true, threads);
    mem_close(&own);
    return NULL;
}

// ---- a crowd's one sheet
bool guise_crowd_formed(GuiseIs is) { return guise_swatched(is) || is == GUISE_PAPER || is == GUISE_RETRO; }
D3 guise_crowd_color(const RGuise *look, D3 c) {
    const GuiseIs is = guise_is(look);
    if (is == GUISE_REAL || guise_crowd_formed(is)) return c;
    const Hues h = guise_hue_all(look);
    Lab x = guise_hue_drawn(&h, guise_hue_lab(v3((float)c.c[0], (float)c.c[1], (float)c.c[2])), is == GUISE_TOON ? .8f : is == GUISE_PAINTED ? .7f : 1.f);
    // What over_rows and guise_onto_pictures do to a colour, and what light falls on it is none of this.
    const float strong = is == GUISE_TOON ? 1.26f : is == GUISE_PAINTED ? 1.24f : is == GUISE_CLAY ? 1.3f : 1.12f;
    x.a *= strong; x.b *= strong;
    x.l = is == GUISE_TOON ? x.l * 1.03f : is == GUISE_PAINTED ? .06f + 1.02f * x.l : is == GUISE_CLAY ? .86f * x.l + .16f : x.l;
    x.l = withinf(x.l, .08f, .97f);
    const V3 o = guise_hue_light(x);
    return d3((double)o.c[0], (double)o.c[1], (double)o.c[2]);
}
const char *guise_crowd_sheet(Mem *m, const RGuise *look, const GuiseSheet *from, const char *material, double across, unsigned threads, GuiseSheet *out) {
    const GuiseIs is = guise_is(look);
    const Hues h = guise_hue_all(look);
    if (guise_swatched(is)) { *out = guise_hue_sheet(m, &h, "M_Palette"); return NULL; }
    if (is == GUISE_PAPER) { *out = guise_onto_card(m, "M_Card"); return NULL; }
    if (is == GUISE_RETRO) { *out = guise_onto_pixel(m, "M_Pixels"); return NULL; }
    Mem own;
    mem_open(&own);
    Guised g = {.name = "crowd"};
    PUSH(&own, g.mats, from->material);
    PUSH(&own, g.sheets, *from);
    V2s none = {0};
    SIZED(&own, none, 0);
    if (!mesh_set(&own, &g.mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = none})) give_up("a picture alone");
    const Skin s = guise_tone_skin(&own, &g, NULL, false, 1);
    const Slot *set = &AT(s.slots, 0);
    if (!set->pic[GUISE_COLOR].n) { mem_close(&own); return "its sheet cannot be read"; }
    const size_t side = wanted(look, is, set->pic[GUISE_COLOR].c[0].side);
    *out = (GuiseSheet){.material = material, .tint = true};
    // No palette: that is for the colours, and those are in the points.
    RGuise bare = *look;
    bare.palette = (D3s){0};
    const Hues plain = guise_hue_all(&bare);
    const Redoing q = {.is = is, .h = &plain, .large = 1.8f, .metres = (float)(across / (double)side), .across = across, .ink = .004f, .body = true};
    if (is == GUISE_CLAY) guise_onto_kneaded(m, set, across, (uint32_t)side, threads, out); else painted_set(m, set, out, side, q, false, false, threads);
    mem_close(&own);
    return NULL;
}
