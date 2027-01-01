// The older way to say what a thing is made of (KHR_materials_pbrSpecularGlossiness: many models of the shops have it alone): how much light it throws back
// unchanged, and how sharply. As colour, roughness and metal, by the sums Khronos gives for it.
#include <math.h>
#include "ask/look.h"
#include "file/png.h"
#include "probe/pack.h"

typedef struct { const uint8_t *p; size_t n; } Span;
static size_t many(const Tree *t) { return t && t->kind == JSON_LIST ? t->n : 0; }
static Tree *in(Tree *t, const char *key) { return t && t->kind == JSON_OBJECT ? jot_there(t, key) : NULL; }
static uint64_t whole_or(const Tree *t, uint64_t other) { uint64_t x; return t && jot_u64(t, &x) ? x : other; }
static double real_or(const Tree *t, double other) { double x; return t && jot_f64(t, &x) ? x : other; }
static float light(float x) { return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); }
static float seen(float x) { x = withinf(x, 0.f, 1.f); return x <= .0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - .055f; }
static float bright(const float c[3]) { return sqrtf(.299f * c[0] * c[0] + .587f * c[1] * c[1] + .114f * c[2] * c[2]); }
static void metalled(const float of[3], const float back[3], float color[3], float *metal) {
    static const float LEAST = .04f;
    const float left = 1.f - mostf(back[0], mostf(back[1], back[2])), s = bright(back), b = bright(of) * left / (1.f - LEAST) + s - 2.f * LEAST, c = LEAST - s;
    *metal = s < LEAST ? 0.f : withinf((-b + sqrtf(mostf(b * b - 4.f * LEAST * c, 0.f))) / (2.f * LEAST), 0.f, 1.f);
    for (int k = 0; k < 3; k++) {
        const float plain = of[k] * left / (1.f - LEAST) / mostf(1.f - *metal, 1e-6f), shiny = (back[k] - LEAST * (1.f - *metal)) / mostf(*metal, 1e-6f);
        color[k] = withinf(plain + (shiny - plain) * *metal * *metal, 0.f, 1.f);
    }
}
typedef struct { const Picture *of, *back; const float *bright; float color[4], shine[3], gloss; size_t wide, high; uint8_t *to, *orm; } Turn;
static void rows(void *of, size_t from, size_t to) {
    const Turn *t = of;
    static const Rgba FULL = {{255, 255, 255, 255}};
    Rgba was[2] = {{{0}}, {{0}}};
    uint8_t is[7] = {0};
    bool any = false;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < t->wide; x++) {
        const Picture *a = t->of, *b = t->back;
        const Rgba p = a ? a->px[y * a->high / t->high * a->wide + x * a->wide / t->wide] : FULL, q = b ? b->px[y * b->high / t->high * b->wide + x * b->wide / t->wide] : FULL;
        // What is beside a pixel is often the same.
        if (!any || memcmp(&p, &was[0], 4) || memcmp(&q, &was[1], 4)) {
            float of_[3], back[3], color[3], metal;
            for (int k = 0; k < 3; k++) { of_[k] = t->bright[p.c[k]] * t->color[k]; back[k] = t->bright[q.c[k]] * t->shine[k]; }
            metalled(of_, back, color, &metal);
            for (int k = 0; k < 3; k++) is[k] = (uint8_t)(seen(color[k]) * 255.f + .5f);
            is[3] = p.c[3];
            is[4] = 255;
            is[5] = (uint8_t)(withinf(1.f - (float)q.c[3] / 255.f * t->gloss, 0.f, 1.f) * 255.f + .5f);
            is[6] = (uint8_t)(metal * 255.f + .5f);
            was[0] = p; was[1] = q;
            any = true;
        }
        memcpy(t->to + (y * t->wide + x) * 4, is, 4);
        memcpy(t->orm + (y * t->wide + x) * 3, is + 4, 3);
    }
}
/// The picture a material names; false with none where it is none that can be read here: whoever shows it says so.
static bool picture(Mem *m, const Tree *doc, Span bin, const Tree *t, Picture *out) {
    const Tree *x = jot_at(jot_get(doc, "textures"), whole_or(jot_get(t, "index"), UINT64_MAX));
    uint64_t image;
    if (!jot_u64(jot_get(jot_get(jot_get(x, "extensions"), "EXT_texture_webp"), "source"), &image) && !jot_u64(jot_get(x, "source"), &image)) return false;
    const Tree *v = jot_at(jot_get(doc, "bufferViews"), whole_or(jot_get(jot_at(jot_get(doc, "images"), image), "bufferView"), UINT64_MAX));
    const uint64_t from = whole_or(jot_get(v, "byteOffset"), 0), n = whole_or(jot_get(v, "byteLength"), 0);
    const char *why;
    return n && from <= bin.n && n <= bin.n - from && look_picture(m, bin.p + from, n, out, &why);
}
static Tree *written(Mem *m, Tree *doc, Bytes *bin, const uint8_t *px, size_t wide_, size_t high, uint8_t kind, const Tree *like) {
    static const char *const KEYS[] = {"bufferViews", "images", "textures"};
    Tree *l[3], *v = jot_object(m), *im = jot_object(m), *t = jot_object(m), *o = jot_object(m);
    Bytes png = {0};
    Wrong w;
    if (!png_write(m, &(PngAsk){.wide = (uint32_t)wide_, .high = (uint32_t)high, .kind = kind, .bits = 8, .how = PNG_QUICK}, px, wide_ * high * (kind == PNG_RGBA ? 4 : 3), &png, &w)) return NULL;
    for (int k = 0; k < 3; k++) { l[k] = in(doc, KEYS[k]); if (!l[k] || l[k]->kind != JSON_LIST) { l[k] = jot_list(m); jot_set(m, doc, KEYS[k], l[k]); } }
    while (bin->n % 4) PUSH(m, *bin, 0);
    jot_set(m, v, "buffer", jot_whole(m, 0));
    jot_set(m, v, "byteOffset", jot_whole(m, (int64_t)bin->n));
    jot_set(m, v, "byteLength", jot_whole(m, (int64_t)png.n));
    bytes_put(m, bin, png.p, png.n);
    jot_set(m, im, "bufferView", jot_whole(m, (int64_t)l[0]->n));
    jot_set(m, im, "mimeType", jot_words(m, jot_t("image/png")));
    jot_set(m, t, "source", jot_whole(m, (int64_t)l[1]->n));
    // Where it lies on the surface is as it was.
    if (like->kind == JSON_OBJECT) o = jot_copy(m, like);
    jot_set(m, o, "index", jot_whole(m, (int64_t)l[2]->n));
    jot_push(m, l[0], v);
    jot_push(m, l[1], im);
    jot_push(m, l[2], t);
    return o;
}
const char *probe_gloss(Mem *m, Bytes *b) {
    static const char OLD[] = "KHR_materials_pbrSpecularGlossiness";
    JsonWrong w;
    if (b->n < 20 || memcmp(b->p, "glTF", 4)) return NULL;
    const size_t long_ = (size_t)b->p[12] | (size_t)b->p[13] << 8 | (size_t)b->p[14] << 16 | (size_t)b->p[15] << 24;
    if (long_ > b->n - 20 || !memmem(b->p + 20, long_, OLD, sizeof OLD - 1)) return NULL;
    Mem own;
    mem_open(&own);
    Tree *doc = jot_read(&own, (Text){(const char *)b->p + 20, long_}, &w), *all = in(doc, "materials");
    Bytes bin = {0};
    float ramp[256];
    bool any = false;
    const char *why = NULL;
    if (doc && doc->kind == JSON_OBJECT) probe_astray(&own, doc);
    if (b->n - 20 - long_ >= 8) bytes_put(&own, &bin, b->p + 28 + long_, b->n - 28 - long_);
    for (int i = 0; i < 256; i++) ramp[i] = light((float)i / 255.f);
    for (size_t i = 0; i < many(all); i++) {
        Tree *mat = all->p[i].is, *more = in(mat, "extensions"), *old = in(more, OLD), *is = in(mat, "pbrMetallicRoughness");
        // Where both are said, the newer is what all go by.
        if (!old || old->kind != JSON_OBJECT || (is && is->kind == JSON_OBJECT && is->n)) continue;
        const Tree *color = jot_get(old, "diffuseFactor"), *shine = jot_get(old, "specularFactor"), *a = jot_get(old, "diffuseTexture"), *s = jot_get(old, "specularGlossinessTexture");
        Mem work;
        mem_open(&work);
        Picture of = {0}, back = {0};
        Turn t = {.bright = ramp, .gloss = (float)real_or(jot_get(old, "glossinessFactor"), 1.)};
        for (size_t k = 0; k < 4; k++) t.color[k] = (float)real_or(jot_at(color, k), 1.);
        for (size_t k = 0; k < 3; k++) t.shine[k] = (float)real_or(jot_at(shine, k), 1.);
        // Two that lie differently on the surface cannot be made one: then only the colour is as it was.
        const bool has = picture(&work, doc, (Span){bin.p, bin.n}, a, &of), sharp = picture(&work, doc, (Span){bin.p, bin.n}, s, &back) && (!has || (jot_same(jot_get(a, "extensions"), jot_get(s, "extensions")) && whole_or(jot_get(a, "texCoord"), 0) == whole_or(jot_get(s, "texCoord"), 0)));
        Tree *now = jot_object(&own), *factor = jot_list(&own);
        float one[3] = {1.f, 1.f, 1.f}, metal = 1.f, rough = 1.f;
        if (has || sharp) {
            Bytes px = {0}, orm = {0};
            if (has) t.of = &of;
            if (sharp) t.back = &back;
            t.wide = has && (!sharp || of.wide >= back.wide) ? of.wide : back.wide;
            t.high = has && (!sharp || of.wide >= back.wide) ? of.high : back.high;
            // Of a picture alone what is not said by one is as if it threw nothing back, not all of it.
            if (!sharp && s->kind == JSON_OBJECT) { for (int k = 0; k < 3; k++) t.shine[k] = .04f; t.gloss = .3f; }
            t.to = bytes_more(&work, &px, t.wide * t.high * 4);
            t.orm = bytes_more(&work, &orm, t.wide * t.high * 3);
            share(t.high, 16, 8, rows, &t);
            Tree *x = written(&own, doc, &bin, t.to, t.wide, t.high, PNG_RGBA, has ? a : s), *y = written(&own, doc, &bin, t.orm, t.wide, t.high, PNG_RGB, has ? a : s);
            if (x) jot_set(&own, now, "baseColorTexture", x);
            if (y) jot_set(&own, now, "metallicRoughnessTexture", y);
        } else {
            metalled(t.color, t.shine, one, &metal);
            rough = withinf(1.f - t.gloss, 0.f, 1.f);
        }
        for (int k = 0; k < 4; k++) jot_push(&own, factor, jot_real(&own, (double)(k < 3 ? one[k] : t.color[3])));
        jot_set(&own, now, "baseColorFactor", factor);
        jot_set(&own, now, "metallicFactor", jot_real(&own, (double)metal));
        jot_set(&own, now, "roughnessFactor", jot_real(&own, (double)rough));
        jot_set(&own, mat, "pbrMetallicRoughness", now);
        jot_drop(more, OLD);
        any = true;
        mem_close(&work);
        if (bin.n > (size_t)1 << 30) { why = "it is larger than 1 GB"; break; }
    }
    if (any && !why) {
        Tree *one = in(doc, "buffers");
        if (!many(one) || one->p[0].is->kind != JSON_OBJECT) { one = jot_list(&own); jot_push(&own, one, jot_object(&own)); jot_set(&own, doc, "buffers", one); }
        jot_set(&own, one->p[0].is, "byteLength", jot_whole(&own, (int64_t)bin.n));
        Bytes out = {0};
        why = probe_bound(m, doc, &bin, &out);
        if (!why) *b = out;
    }
    mem_close(&own);
    return why;
}
