// See beside.h. The colours by part. A photograph's light is not the model's: what it does to all parts alike is taken out, and only what one part has apart from the others is told of it.
#include "beside/in.h"

static float light_of(uint8_t x) { const float v = (float)x / 255.f; return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f); }
static uint8_t shown_of(float v) { return (uint8_t)place((double)(255.f * withinf(material_to_srgb(withinf(v, 0.f, 1.f)), 0.f, 1.f) + 0.5f)); }
static Rgba colour_of(V3 c) { return (Rgba){{shown_of(c.c[0]), shown_of(c.c[1]), shown_of(c.c[2]), 255}}; }
static float middle_of(Mem *m, Floats *v) { subject_sort(m, v); return v->p[v->n / 2]; }
static float bright(V3 c) { return 0.2126f * c.c[0] + 0.7152f * c.c[1] + 0.0722f * c.c[2]; }

/// What is known of a part on all photographs: how much more of each colour it has there than here, as a power of e, and how it looks here. `much`: how many pixels tell it.
typedef struct { V3 more, mine; float much; bool is, metal, laid; V3 paint; } Painted_;
enum { FACES = 5 };
/// Where a place looks, by the camera: up, down, left, right or at it.
static size_t face_of(V3 n) { return n.c[2] > 0.8f ? 4 : fabsf(n.c[1]) > fabsf(n.c[0]) ? n.c[1] > 0.f ? 0 : 1 : n.c[0] < 0.f ? 2 : 3; }
static V3 powered(V3 c) { return v3(expf(c.c[0]), expf(c.c[1]), expf(c.c[2])); }
static V3 times(V3 a, V3 b) { return v3(a.c[0] * b.c[0], a.c[1] * b.c[1], a.c[2] * b.c[2]); }

/// How a colour differs from another, in a word or two: `d` mine less theirs. Empty: about alike.
static const char *worded(Mem *m, V3 d, bool light) {
    const char *hue = "", *dark = !light || fabsf(d.c[0]) < 0.05f ? "" : d.c[0] > 0.f ? "lighter" : "darker";
    const float a = fabsf(d.c[1]), b = fabsf(d.c[2]);
    if (hypotf(a, b) > 0.02f) hue = a > 2.f * b ? (d.c[1] > 0.f ? "redder" : "greener") : b > 2.f * a ? (d.c[2] > 0.f ? "yellower" : "bluer")
        : d.c[1] > 0.f ? (d.c[2] > 0.f ? "more orange" : "more purple") : d.c[2] > 0.f ? "yellower and greener" : "bluer and greener";
    return *hue && *dark ? ask_say(m, strstr(hue, " and ") ? "%s, %s" : "%s and %s", dark, hue) : *hue ? hue : dark;
}

static const Material *paint_of(const BodyOf *b, uint32_t part) {
    if (part >= b->parts.n || !b->parts.p[part].mat) return NULL;
    for (size_t i = 0; i < b->looks.n; i++) if (b->looks.p[i].name && !strcmp(b->looks.p[i].name, b->parts.p[part].mat)) return &b->looks.p[i];
    return NULL;
}
bool differ_clear(const BodyOf *b, uint32_t part) { const Material *k = paint_of(b, part); return k && (k->glass > 0.3f || k->water); }
bool differ_patterned(const BodyOf *b, uint32_t tri) {
    const Material *look = tri < b->part.n ? paint_of(b, b->part.p[tri]) : NULL;
    return b->painted || !look || look->color_map.of || look->grain.of || look->cover;
}
BesidePaint differ_paint(Mem *m, const BodyOf *b, const Mesh *mesh, const BesideLit *shots, size_t n) {
    enum { IN = 4, FEW = 80 };
    BesidePaint out = {0};
    Mem own;
    mem_open(&own);
    const size_t parts = b->parts.n;
    Painted_ *t = mem_grow(&own, NULL, &(size_t){0}, parts + 1, sizeof *t);
    memset(t, 0, (parts + 1) * sizeof *t);
    bool grey = false, moved = false;
    // How much lighter each part is there than here, by which way it looks: light falls otherwise on what looks up than on what looks at the camera, so only the same are held side by side.
    Floats *lit = mem_grow(&own, NULL, &(size_t){0}, parts * FACES + 1, sizeof *lit);
    memset(lit, 0, (parts * FACES + 1) * sizeof *lit);
    for (size_t q = 0; q < n; q++) {
        const ApartGround *g = &shots[q].stage->g;
        const SeeSeen *seen = &shots[q].stage->rim.seen;
        const size_t w = g->w, h = g->h, by = 1 + w * h / 400000;
        grey |= shots[q].grey;
        moved |= shots[q].then != NULL;
        const V3s face = see_facing(&own, mesh, &shots[q].stage->cam, seen, g->threads);
        Floats *of = mem_grow(&own, NULL, &(size_t){0}, parts * 6 + 1, sizeof *of);
        memset(of, 0, (parts * 6 + 1) * sizeof *of);
#define PART(i) (AT(seen->tri, i) == SEE_NONE || !AT(g->want.on, i) ? UINT32_MAX : AT(b->part, AT(seen->tri, i)))
        for (size_t y = IN; y + IN < h; y += by) for (size_t x = IN; x + IN < w; x += by) {
            const size_t i = y * w + x;
            const uint32_t p = PART(i);
            // Of glass a photograph shows what is behind it, and the light.
            if (p >= parts || differ_clear(b, p) || PART(i - IN) != p || PART(i + IN) != p || PART(i - IN * w) != p || PART(i + IN * w) != p) continue;
            if (shots[q].then) { const uint32_t to = AT(shots[q].then->tri, i); if (to == SEE_NONE || AT(b->part, to) != p) continue; }
            const Rgba a = AT(g->want.px, i), c = AT(g->mine.px, i);
            // Where either is burnt out or black nothing is left of its colour.
            bool ends = false;
            for (int k = 0; k < 3; k++) ends |= a.c[k] > 251 || c.c[k] > 251 || a.c[k] < 4 || c.c[k] < 4;
            if (ends) continue;
            for (int k = 0; k < 3; k++) { const float mine = light_of(c.c[k]); PUSH(&own, of[p * 6 + (size_t)k], logf(light_of(a.c[k]) / mine)); PUSH(&own, of[p * 6 + 3 + (size_t)k], mine); }
            if (!q) PUSH(&own, lit[p * FACES + face_of(AT(face, i))], logf(bright(v3(light_of(a.c[0]), light_of(a.c[1]), light_of(a.c[2]))) / bright(v3(light_of(c.c[0]), light_of(c.c[1]), light_of(c.c[2])))));
        }
#undef PART
        for (size_t p = 0; p < parts; p++) {
            Painted_ *o = &t[p];
            const float much = (float)of[p * 6].n;
            if (of[p * 6].n < FEW || much <= o->much) continue;
            o->is = true;
            o->much = much;
            for (size_t k = 0; k < 3; k++) { o->more.c[k] = middle_of(&own, &of[p * 6 + k]); o->mine.c[k] = middle_of(&own, &of[p * 6 + 3 + k]); }
        }
    }
    // ---- the light: what most of it has in common, never far from white
    size_t many = 0;
    for (size_t p = 0; p < parts; p++) {
        if (!t[p].is) continue;
        const Material *look = paint_of(b, (uint32_t)p);
        if (look) { t[p].metal = look->metal > 0.5f; t[p].laid = b->painted || look->color_map.of || look->cover; t[p].paint = look->color; }
        many++;
    }
    V3 light = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3 && many; k++) {
        // Of two parts the larger is right; of more what the middle one has.
        float best = FLT_MAX;
        for (size_t p = 0; p < parts; p++) if (t[p].is) { float off = 0.f; for (size_t q = 0; q < parts; q++) if (t[q].is) off += powf(t[q].much, 0.2f) * (t[q].metal ? 0.3f : 1.f) * fabsf(t[q].more.c[k] - t[p].more.c[k]); if (off < best) { best = off; light.c[k] = t[p].more.c[k]; } }
    }
    const float mean = (light.c[0] + light.c[1] + light.c[2]) / 3.f;
    V3 tint = v3(light.c[0] - mean, light.c[1] - mean, light.c[2] - mean);
    for (int k = 0; k < 3; k++) light.c[k] = mean + withinf(tint.c[k], -0.22f, 0.22f);
    // ---- what a part has apart from that
    typedef struct { float off; size_t p; V3 d, there; } Odd;
    struct { Odd *p; size_t n, cap; } odd = {0};
    for (size_t p = 0; p < parts; p++) for (size_t f = 0; f < FACES; f++) { Floats *l = &lit[p * FACES + f]; if (l->n >= FEW) { l->p[0] = middle_of(&own, l); l->n = 1; } else l->n = 0; }
    for (size_t p = 0; p < parts; p++) {
        if (!t[p].is) continue;
        // How much lighter it is there than here beside the others: of what the others say the least that half of them agree on.
        Floats beside_ = {0};
        for (size_t q = 0; q < parts; q++) {
            if (q == p || !t[q].is || t[q].metal) continue;
            Floats by = {0};
            for (size_t f = 0; f < FACES; f++) if (lit[p * FACES + f].n && lit[q * FACES + f].n) PUSH(&own, by, lit[p * FACES + f].p[0] - lit[q * FACES + f].p[0]);
            if (by.n) PUSH(&own, beside_, middle_of(&own, &by));
        }
        float dark_ = 0.f;
        if (beside_.n) {
            subject_sort(&own, &beside_);
            const float lo = beside_.p[(beside_.n - 1) / 2], hi = beside_.p[beside_.n / 2];
            dark_ = lo * hi < 0.f ? 0.f : fabsf(lo) < fabsf(hi) ? lo : hi;
            // Of two the larger one is right.
            if (many == 2) for (size_t q = 0; q < parts; q++) if (q != p && t[q].is && t[q].much < t[p].much) dark_ = 0.f;
        }
        V3 more = sub(t[p].more, light);
        const float whole_ = bright(times(t[p].mine, powered(more))) / mostf(bright(t[p].mine), 1e-6f);
        for (int k = 0; k < 3; k++) more.c[k] += dark_ - logf(mostf(whole_, 1e-6f));
        const V3 there = times(t[p].mine, powered(more));
        const V3 d = sub(subject_lab(colour_of(t[p].mine)), subject_lab(colour_of(there)));
        const float hue = grey ? 0.f : hypotf(d.c[1], d.c[2]), dark = t[p].metal ? 0.f : fabsf(d.c[0]);
        // Light alone may be a shadow: it has to be off by more. While parts lie wrong only what is plain is told: their shadows lie wrong too, and it is asked again anyway once they are mended.
        const bool told = hue > (t[p].metal || moved ? 0.08f : 0.033f) || (dark > 0.17f && !moved);
        const float off = hypotf(hue, 0.4f * dark);
        if (!told) continue;
        size_t j = odd.n;
        PUSH(&own, odd, ((Odd){off, p, d, more}));
        for (; j && odd.p[j].off > odd.p[j - 1].off; j--) { const Odd x = odd.p[j]; odd.p[j] = odd.p[j - 1]; odd.p[j - 1] = x; }
    }
    for (size_t i = 0; i < odd.n && i < 4; i++) {
        const Painted_ *o = &t[odd.p[i].p];
        const char *name = b->parts.p[odd.p[i].p].name, *word = worded(&own, odd.p[i].d, many > 1 && !o->metal);
        if (!*word) continue;
        const V3 paint = times(o->paint, powered(odd.p[i].there));
        const Rgba was = colour_of(o->paint), is = colour_of(paint);
        // What its material has to be is told where that is one colour and not a picture.
        PUSH(m, out.off, bright(o->paint) > 0.f && !o->laid && !o->metal
            ? ask_say(m, "%s is %s than there: it is #%02x%02x%02x, the photo's would be about #%02x%02x%02x", name, word, was.c[0], was.c[1], was.c[2], is.c[0], is.c[1], is.c[2])
            : ask_say(m, "%s is %s than there", name, word));
    }
    if (out.off.n && many == 2) out.guess = "of two parts one is taken to have the right colour, the larger one: the light of a photograph is not known";
    if (out.off.n && many == 1) out.guess = "its colour or the photograph's light: with one part on it nobody can tell";
    mem_close(&own);
    return out;
}
