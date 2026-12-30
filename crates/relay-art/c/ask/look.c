// See look.h.
#include "ask/look.h"
#define P_KINDS FIELD_KINDS
#include "render/fine.h"
#undef P_KINDS
double stuff_nap(double x);          // stuff/stuff.h, which has words that paint/sheet.h has too
#include "small/small.h"
#include "other/blake3/blake3.h"
#include "src/webp/decode.h"
#include <stdio.h>

/// As wide or high as a still WebP can be: 14 bits.
enum { WEBP_MOST = 16383 };
#define COUNT_(list) (sizeof(list) / sizeof *(list))
typedef struct { const char *of; uint32_t color; float metal, rough; } Word;
/// Words a material's name may hold, the first that fits deciding: colour, metal, roughness.
static const Word WORDS[] = {
    {"rosegold", 0xe8b09a, 1.f, 0.22f}, {"gold", 0xffc65a, 1.f, 0.22f}, {"brass", 0xe6c26e, 1.f, 0.28f}, {"copper", 0xf2a582, 1.f, 0.28f}, {"bronze", 0xb98a5a, 1.f, 0.35f},
    {"chrome", 0xe2e4e6, 1.f, 0.05f}, {"mirror", 0xf4f4f4, 1.f, 0.02f}, {"silver", 0xf7f4ec, 1.f, 0.2f}, {"titan", 0xa8a29a, 1.f, 0.35f}, {"alumin", 0xe6e8e9, 1.f, 0.3f},
    {"blacksteel", 0x2a2c30, 1.f, 0.38f}, {"gunmetal", 0x3a3d42, 1.f, 0.35f}, {"darksteel", 0x3a3d42, 1.f, 0.38f}, {"steel", 0xc4c6c8, 1.f, 0.3f}, {"iron", 0x8f8e8c, 1.f, 0.45f},
    {"metal", 0xb4b6b8, 1.f, 0.35f}, {"rust", 0x7a4026, 0.2f, 0.85f}, {"latex", 0x0f0f11, 0.f, 0.13f}, {"vinyl", 0x141417, 0.f, 0.1f}, {"neoprene", 0x17181b, 0.f, 0.8f}, {"spandex", 0x22305a, 0.f, 0.44f}, {"rubber", 0x1b1b1d, 0.f, 0.75f}, {"tire", 0x1b1b1d, 0.f, 0.8f}, {"leather", 0x5b3a26, 0.f, 0.5f},
    {"fabric", 0x8a8478, 0.f, 0.9f}, {"cloth", 0x8a8478, 0.f, 0.9f}, {"shingle", 0x6b5644, 0.f, 0.85f}, {"room", 0x4a3a2c, 0.f, 0.9f}, {"soil", 0x5a4431, 0.f, 0.95f},
    {"carved", 0x969084, 0.f, 0.8f}, {"inlay", 0x3a3c40, 0.f, 0.5f}, {"thatch", 0xa08a55, 0.f, 0.95f}, {"straw", 0xb99a55, 0.f, 0.9f}, {"plank", 0x7d5836, 0.f, 0.6f},
    {"curtain", 0x8a6644, 0.f, 0.9f}, {"linen", 0xb9ab8c, 0.f, 0.9f}, {"cotton", 0xcdc5b4, 0.f, 0.9f}, {"wool", 0x6b6255, 0.f, 0.95f}, {"felt", 0x5d594f, 0.f, 0.95f},
    {"canvas", 0xa3967a, 0.f, 0.9f}, {"thread", 0xcbb98f, 0.f, 0.85f}, {"walnut", 0x5a3b24, 0.f, 0.45f}, {"oak", 0xa87c4e, 0.f, 0.5f}, {"wood", 0x8d6238, 0.f, 0.5f},
    {"bark", 0x5a4632, 0.f, 0.9f}, {"leaf", 0x4f7a35, 0.f, 0.55f}, {"leaves", 0x4f7a35, 0.f, 0.55f}, {"grass", 0x5a8a3a, 0.f, 0.8f}, {"marble", 0xeae6e0, 0.f, 0.15f},
    {"concrete", 0x9a978f, 0.f, 0.85f}, {"brick", 0x9a4f38, 0.f, 0.85f}, {"stone", 0x8c877e, 0.f, 0.8f}, {"rock", 0x77736c, 0.f, 0.85f}, {"sand", 0xd6c08e, 0.f, 0.95f},
    {"dirt", 0x6b4f36, 0.f, 0.95f}, {"snow", 0xf2f5fa, 0.f, 0.8f}, {"mortar", 0xa59d90, 0.f, 0.95f}, {"slate", 0x4a5058, 0.f, 0.6f}, {"shingle", 0x6a4c35, 0.f, 0.8f},
    {"clay", 0xb0603c, 0.f, 0.75f}, {"terracotta", 0xb0603c, 0.f, 0.75f}, {"beam", 0x5d4128, 0.f, 0.7f}, {"mushroomcap", 0x9c4a2c, 0.f, 0.45f}, {"mushroom", 0xdccfb4, 0.f, 0.8f},
    {"cork", 0xb98d5f, 0.f, 0.9f}, {"rope", 0xa98a5a, 0.f, 0.9f}, {"moss", 0x5c6f33, 0.f, 0.95f}, {"ceramic", 0xf0ede6, 0.f, 0.12f}, {"porcelain", 0xf4f2ee, 0.f, 0.1f},
    {"tile", 0xe6e4de, 0.f, 0.2f}, {"plaster", 0xe8e4dc, 0.f, 0.9f}, {"paper", 0xefebe2, 0.f, 0.9f}, {"skin", 0xd9a184, 0.f, 0.45f}, {"bone", 0xe6dcc4, 0.f, 0.5f},
    {"plastic", 0xd8d8d8, 0.f, 0.35f}, {"paint", 0xdcdcda, 0.f, 0.35f}, {"lacquer", 0x1a1a1e, 0.f, 0.12f},
};
static const struct { const char *of; uint32_t color; } COLORS[] = {
    {"white", 0xf0f0ee}, {"black", 0x141416}, {"grey", 0x808284}, {"gray", 0x808284}, {"red", 0xc8242c}, {"orange", 0xf07a1e}, {"yellow", 0xf5c518}, {"green", 0x3f9a4a},
    {"teal", 0x1f9a94}, {"cyan", 0x28c4dc}, {"blue", 0x2a5fd0}, {"purple", 0x7a45c8}, {"violet", 0x7a45c8}, {"pink", 0xf26aa8}, {"brown", 0x6e4a2e}, {"cream", 0xf1e6cc},
    {"beige", 0xd8c8a8},
};

static void is_hex(uint32_t c, V3 *out) { for (int k = 0; k < 3; k++) out->c[k] = material_to_linear((float)(c >> (16 - 8 * k) & 255) / 255.f); }

// ---- pictures
static bool picture_in(Mem *m, const void *file, size_t n, Picture *out, const char **why) {
    const uint8_t *p = file;
    *out = (Picture){0};
    if (n >= 2 && p[0] == 0xff && p[1] == 0xd8) return look_jpeg(m, p, n, out, why);
    if (n >= 12 && !memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WEBP", 4)) {
        WebPBitstreamFeatures is;
        Rgbas px = {0};
        if (WebPGetFeatures(p, n, &is) != VP8_STATUS_OK || is.width <= 0 || is.height <= 0) { *why = "a broken WebP: it cannot be read"; return false; }
        // A size is told before the picture it is of has been seen: of a moving one, which is not read, and of one that ends there. 30 bytes asked for 15 GB.
        if (is.has_animation) { *why = "a WebP that moves: only a still one is read"; return false; }
        if (!is.format || is.width > WEBP_MOST || is.height > WEBP_MOST) { *why = "a broken WebP: it is not whole"; return false; }
        SIZED(m, px, (size_t)is.width * (size_t)is.height);
        if (!WebPDecodeRGBAInto(p, n, &px.p->c[0], px.n * sizeof *px.p, is.width * 4)) { *why = "a broken WebP: it is not whole"; return false; }
        *out = (Picture){.wide = (size_t)is.width, .high = (size_t)is.height, .px = px.p};
        return true;
    }
    // What a small file's pictures are packed as (c/small).
    if (n >= 8 && !memcmp(p, "\xabKTX 20\xbb", 8)) {
        SlimPic x;
        SlimTold told;
        if ((*why = slim_unktx(m, p, n, 0, &x, &told))) { *why = ask_say(m, "a KTX2 that cannot be read: %s", *why); return false; }
        *out = (Picture){.wide = x.wide, .high = x.high, .px = (const Rgba *)x.px.p};
        return true;
    }
    if (n < 4 || memcmp(p, "\x89PNG", 4)) { *why = "a picture that is no PNG, JPEG or WebP"; return false; }
    Png png;
    Wrong w = {{0}};
    if (!png_rgba(m, p, n, &png, &w)) { *why = ask_say(m, "a broken PNG: %s", w.why); return false; }
    *out = (Picture){.wide = png.wide, .high = png.high, .px = (const Rgba *)png.px.p};
    return true;
}
/// Only the picture stays, and not what it was unpacked with.
bool look_picture(Mem *m, const void *file, size_t n, Picture *out, const char **why) {
    Mem own;
    mem_open(&own);
    const bool ok = picture_in(&own, file, n, out, why);
    if (ok) MEM_KEEP(m, &own, MEM_ROOT(*out)); else MEM_KEEP(m, &own, MEM_ROOT(*why));
    return ok;
}
bool look_held(Mem *m, const void *file, size_t n, unsigned threads, Picture *out, const char **why) {
    Mem own;
    mem_open(&own);
    Picture raw;
    const bool ok = look_picture(&own, file, n, &raw, why);
    if (!ok) MEM_KEEP(m, &own, MEM_ROOT(*why));
    else if (picture_tight(m, &raw, threads, out)) mem_close(&own);
    else { *out = raw; MEM_KEEP(m, &own, MEM_ROOT(raw)); }
    return ok;
}
/// Darker where the red of another as large is, by so much of it.
static Picture deeper(Mem *m, const Picture *a, const Picture *by, float much) {
    float own[256];
    Rgbas px = {0};
    size_t n = a->wide * a->high;
    for (int r = 0; r < 256; r++) own[r] = powf(1.f - much + much * (float)r / 255.f, 1.f / 2.2f);
    SIZED(m, px, n);
    Mem own_;
    mem_open(&own_);
    copy(px.p, picture_whole(&own_, a), n * sizeof *px.p);
    if (by->wide * by->high == n) for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) px.p[i].c[k] = (uint8_t)roundf((float)px.p[i].c[k] * own[picture_dot(by, i % by->wide, i / by->wide).c[0]]);
    mem_close(&own_);
    return (Picture){.wide = a->wide, .high = a->high, .px = px.p};
}

// ---- by a name alone
/// In small letters, without what stands between its words. Two letters of other scripts have a small one of ours.
static const char *low(Mem *m, const char *s) {
    size_t cap = 0, n = strlen(s), k = 0;
    char *o = mem_grow(m, NULL, &cap, n + 1, 1);
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (!strncmp(s + i, "\xe2\x84\xaa", 3)) { o[k++] = 'k'; i += 2; continue; }
        if (!strncmp(s + i, "\xc4\xb0", 2)) { o[k++] = 'i'; continue; }          // what is over the i stays a letter of its own
        if (c != '_' && c != '-' && c != ' ') o[k++] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    o[k] = 0;
    return o;
}
bool look_knows(Mem *m, const char *name) {
    static const char *const GLASS[] = {"glass", "crystal", "water", "lens"};
    const char *of = low(m, name);
    for (size_t i = 0; i < COUNT_(GLASS); i++) if (strstr(of, GLASS[i])) return true;
    for (size_t i = 0; i < COUNT_(COLORS); i++) if (strstr(of, COLORS[i].of)) return true;
    for (size_t i = 0; i < COUNT_(WORDS); i++) if (strstr(of, WORDS[i].of)) return true;
    return false;
}
LookMat look_by_name(Mem *m, const char *name) {
    const char *of = low(m, name);
    LookMat o = {.mat = material_plain(), .guessed = true};
    Material *a = &o.mat;
    V3 shade = {{0}};
    bool shaded = false;
    a->name = name;
    for (size_t i = 0; i < COUNT_(COLORS) && !shaded; i++) if (strstr(of, COLORS[i].of)) { is_hex(COLORS[i].color, &shade); shaded = true; }
    if (strstr(of, "glass") || strstr(of, "crystal") || strstr(of, "water") || strstr(of, "lens")) {
        a->glass = 1.f;
        a->rough = strstr(of, "frost") ? .3f : 0.f;
        a->color = shaded ? shade : v3(1.f, 1.f, 1.f);
        a->ior = strstr(of, "water") ? 1.33f : 1.5f;
        return o;
    }
    for (size_t i = 0; i < COUNT_(WORDS); i++) {
        const Word *w = &WORDS[i];
        if (!strstr(of, w->of)) continue;
        is_hex(w->color, &a->color);
        a->metal = w->metal;
        a->rough = w->rough;
        // Painted, cast, dyed: the colour in the name over the stuff's own.
        if (shaded && strcmp(w->of, "blacksteel") && strcmp(w->of, "rosegold")) a->color = shade;
        a->soft = !strcmp(w->of, "skin") ? .0026f : 0.f;
        return o;
    }
    if (shaded) a->color = shade;
    return o;
}
bool look_named(const char *word, V3 *out) {
    for (size_t i = 0; i < COUNT_(COLORS); i++) {
        const char *a = word, *b = COLORS[i].of;
        while (*a && *b && (*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) == *b) { a++; b++; }
        if (!*a && !*b) { is_hex(COLORS[i].color, out); return true; }
    }
    return false;
}
void look_hex(V3 c, char out[8]) {
    unsigned b[3];
    for (int k = 0; k < 3; k++) { float x = withinf(c.c[k], 0.f, 1.f); b[k] = (unsigned)place((double)roundf((x <= .0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - .055f) * 255.f)); }
    snprintf(out, 8, "#%02x%02x%02x", b[0] & 255, b[1] & 255, b[2] & 255);
}

// ---- a file's
void look_kit(LookKit *k, Mem *m, void *shelf, unsigned threads) { size_t cap = 0; *k = (LookKit){.m = m, .shelf = shelf, .threads = threads}; k->seen = mem_grow(m, NULL, &cap, 1, sizeof *k->seen); *k->seen = (struct LookSeens){0}; fx_tiles(k->coats); }
bool look_grain(const LookKit *k, const void *png, size_t n, float metres, float strength, GrainAt *out) { return look_grain_own(k, png, n, metres, strength, NULL, out); }
bool look_grain_own(const LookKit *k, const void *png, size_t n, float metres, float strength, const LookOwn *mine, GrainAt *out) {
    if (!k->shelf) return false;                              // who only reads what a model is (adopt/read.c) has nowhere to lay a tile out
    size_t cap = 0;
    struct { GrainLaid laid; FineGrain fine; } *own = mem_grow(k->m, NULL, &cap, 1, sizeof *own);
    if (!grain_laid(k->m, k->shelf, png, n, metres, strength, k->threads, &own->laid)) return false;
    if (mine) {
        own->laid.second = mine->second; own->laid.rests = mine->rests;
        for (int i = 0; i < GRAIN_OWNS; i++) if (mine->png[i] && mine->size[i][0] > 1e-4f && mine->size[i][1] > 1e-4f && mine->size[i][0] < 100.f && mine->size[i][1] < 100.f) {
            GrainDrawn d;
            if (grain_read(k->m, mine->png[i], mine->n[i], mine->size[i], &d)) grain_owned(&own->laid, i, d);
        }
    }
    own->fine = (FineGrain){&own->laid, k->coats[3]};
    *out = fine_grain(&own->fine, 1.f);
    return true;
}
static float num(const Json *v, float or) { double x; return json_f64(v, &x) ? (float)x : or; }
static V3 three(const Json *v, V3 or) {
    if (v->kind != JSON_LIST || v->n < 3) return or;
    for (uint64_t k = 0; k < 3; k++) or.c[k] = num(json_at(v, k), 0.f);
    return or;
}
typedef struct { const Picture *is; } Unpacked;
LIST(Unpacked, Unpackeds);
typedef struct { const LookKit *k; const Look *look; Unpackeds had; Notes *notes; } Reading;
/// Fifty of a crowd wear one picture, each with a file of his own: it is unpacked once. NULL, and a note: it is none.
static const Picture *unpacked(Reading *r, const char *name, const LookImage *file) {
    LookSeen new_ = {0}; blake3_hasher h; struct LookSeens *seen = r->k->seen; size_t cap = 0; const char *why;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, file->p, file->n);
    blake3_hasher_finalize(&h, new_.key, sizeof new_.key);
    for (size_t i = 0; i < seen->n; i++) if (!memcmp(seen->p[i].key, new_.key, sizeof new_.key)) return seen->p[i].is;
    Picture *p = mem_grow(r->k->m, NULL, &cap, 1, sizeof *p);
    if (!look_held(r->k->m, file->p, file->n, r->k->threads, p, &why)) { PUSH(r->k->m, *r->notes, ask_say(r->k->m, "%s: %s; drawn without it", name, why)); return NULL; }
    new_.is = p;
    PUSH(r->k->m, *seen, new_);
    return p;
}
/// Which picture of the file a texture is; false: none.
static bool source_of(const Reading *r, const Json *t, uint64_t *at) {
    uint64_t i;
    if (!json_u64(json_get(t, "index"), &i)) return false;
    const Json *tex = json_at(r->look->textures, i);
    return (json_u64(json_get(tex, "source"), at) || json_u64(json_get(json_get(json_get(tex, "extensions"), "EXT_texture_webp"), "source"), at)) && *at < r->had.n;
}
LIST(uint64_t, Wheres);
typedef struct { const Reading *r; Wheres at; struct Ahead { LookSeen as; Picture is; bool ok; } *of; } Ahead;
static void ahead_some(void *of, size_t from, size_t to) {
    const Ahead *w = of;
    for (size_t i = from; i < to; i++) {
        const LookImage *file = &AT(w->r->look->images, AT(w->at, i));
        const char *why;
        w->of[i].ok = look_picture(w->r->k->m, file->p, file->n, &w->of[i].is, &why);
    }
}
/// The pictures a file's materials wear, side by side before they are asked for one after another: unpacking them was half of a close look. What will not be read is told of where it is worn.
static void ahead(Reading *r, size_t n) {
    static const char *const WORN[4] = {"baseColorTexture", "metallicRoughnessTexture", "normalTexture", "emissiveTexture"};
    Ahead w = {.r = r};
    Mem *m = r->k->m;
    uint64_t at;
    size_t cap = 0;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 4; k++) {
        const Json *of = json_at(r->look->materials, i);
        if (!source_of(r, json_get(k < 2 ? json_get(of, "pbrMetallicRoughness") : of, WORN[k]), &at)) continue;
        bool had = false;
        for (size_t j = 0; j < w.at.n; j++) had |= w.at.p[j] == at;
        if (!had) PUSH(m, w.at, at);
    }
    if (w.at.n < 2 || r->k->threads < 2) return;
    w.of = mem_grow(m, NULL, &cap, w.at.n, sizeof *w.of);
    size_t kept = 0;
    for (size_t i = 0; i < w.at.n; i++) {
        LookSeen as = {0};
        blake3_hasher h;
        const LookImage *file = &AT(r->look->images, w.at.p[i]);
        blake3_hasher_init(&h);
        blake3_hasher_update(&h, file->p, file->n);
        blake3_hasher_finalize(&h, as.key, sizeof as.key);
        bool had = false;
        for (size_t j = 0; j < r->k->seen->n; j++) had |= !memcmp(r->k->seen->p[j].key, as.key, sizeof as.key);
        for (size_t j = 0; j < kept; j++) had |= !memcmp(w.of[j].as.key, as.key, sizeof as.key);
        if (had) continue;
        w.of[kept] = (struct Ahead){.as = as};
        w.at.p[kept++] = w.at.p[i];
    }
    share(kept, 1, r->k->threads, ahead_some, &w);
    for (size_t i = 0; i < kept; i++) if (w.of[i].ok) { w.of[i].as.is = &w.of[i].is; PUSH(m, *r->k->seen, w.of[i].as); }
}
static MatLaid laid(Reading *r, const char *name, const Json *t) {
    uint64_t at;
    if (!source_of(r, t, &at)) return (MatLaid){0};
    if (!r->had.p[at].is && !(r->had.p[at].is = unpacked(r, name, &AT(r->look->images, at)))) return (MatLaid){0};
    const Json *x = json_get(json_get(t, "extensions"), "KHR_texture_transform"), *by = json_get(x, "scale"), *to = json_get(x, "offset");
    float turn = num(json_get(x, "rotation"), 0.f), s = sinf(turn), c = cosf(turn);
    float wide_ = num(json_at(by, 0), 1.f), high = num(json_at(by, 1), 1.f);
    return (MatLaid){r->had.p[at].is, {{c * wide_, s * high, num(json_at(to, 0), 0.f)}, {-s * wide_, c * high, num(json_at(to, 1), 0.f)}}, false};
}
/// What the light here does not go by, and a look asks for by itself.
static void beside(Reading *r, const char *name, const Json *m, LookMat *o) {
    const Json *t = json_get(m, "occlusionTexture");
    uint64_t i, at;
    o->both = json_get(m, "doubleSided")->kind == JSON_TRUE;
    if (!json_u64(json_get(t, "index"), &i)) return;
    const Json *tex = json_at(r->look->textures, i);
    if ((!json_u64(json_get(tex, "source"), &at) && !json_u64(json_get(json_get(json_get(tex, "extensions"), "EXT_texture_webp"), "source"), &at)) || at >= r->had.n) return;
    if (r->had.p[at].is) o->ao = laid(r, name, t); else o->ao_file = AT(r->look->images, at);
}
static bool only_a_name(const Json *m) {
    if (m->kind != JSON_OBJECT) return true;
    for (size_t i = 0; i < m->n; i++) {
        const JsonPair *p = &m->pairs[i];
        if (!(p->len == 4 && !memcmp(p->key, "name", 4)) && !(p->len == 6 && !memcmp(p->key, "extras", 6)) && !(p->len == 11 && !memcmp(p->key, "doubleSided", 11))) return false;
    }
    return true;
}
static void with_grain(Reading *r, const Json *g, Material *o) {
    uint64_t of, at;
    if (!json_u64(json_get(g, "library"), &of) || of > GRAIN_LIBRARY) return;
    if (!json_u64(json_get(g, "texture"), &of) || !json_u64(json_get(json_at(r->look->textures, of), "source"), &at) || at >= r->look->images.n) return;
    LookOwn own = {.second = json_u64(json_get(g, "texCoord"), &of) && of, .rests = json_get(g, "rests")->kind == JSON_TRUE};
    const Json *mine = json_get(g, "own");
    for (size_t k = 0; k < GRAIN_OWNS && mine->kind == JSON_LIST && k < mine->n; k++) {
        const Json *t = json_at(mine, k), *mm = json_get(t, "metres");
        uint64_t is;
        if (!json_u64(json_get(t, "texture"), &of) || !json_u64(json_get(json_at(r->look->textures, of), "source"), &is) || is >= r->look->images.n) continue;
        own.png[k] = r->look->images.p[is].p; own.n[k] = r->look->images.p[is].n;
        for (int i = 0; i < 2; i++) own.size[k][i] = num(json_at(mm, (size_t)i), .02f);
    }
    look_grain_own(r->k, r->look->images.p[at].p, r->look->images.p[at].n, num(json_get(g, "metres"), 0.f), num(json_get(g, "strength"), 1.f), &own, &o->grain);
}
static void with_life(const Json *l, Live *o) {
    if (l->kind != JSON_OBJECT) return;
    const Json *how = json_get(l, "how"), *steps = json_get(l, "steps");
    if (how->kind != JSON_TEXT) return;
    *o = (Live){.how = live_how(how->text, how->n), .every = num(json_get(l, "every"), 1.f), .late = num(json_get(l, "late"), 0.f)};
    while (o->n < LIVE_MOST && json_at(steps, o->n)->kind == JSON_LIST) { const Json *s = json_at(steps, o->n); o->at[o->n] = num(json_at(s, 0), 0.f); o->much[o->n] = num(json_at(s, 1), 1.f); o->n++; }
}
static V3 no_more_than(V3 c, float most_) { for (int k = 0; k < 3; k++) c.c[k] = withinf(c.c[k], 0.f, most_); return c; }
static Material of_file(Reading *r, const char *name, const Json *m) {
    static const V3 ONE = {{1.f, 1.f, 1.f}}, DARK = {{0}};
    const Json *p = json_get(m, "pbrMetallicRoughness"), *x = json_get(m, "extensions"), *said = json_get(json_get(m, "extras"), "relay"), *base = json_get(p, "baseColorFactor"), *mode = json_get(m, "alphaMode");
    bool pelt = json_get(said, "fur")->kind == JSON_OBJECT, tinted = json_get(said, "tint")->kind == JSON_TRUE;
    double d;
    uint64_t on;
    Material o = material_plain();
    o.name = name;
    // What a recipe says a material is, is its colour: the vertices of a body hold wear and dirt.
    o.tint = said->kind != JSON_OBJECT || pelt || tinted;
    o.dyed = tinted;
    o.color = three(base, ONE);
    o.alpha = num(json_at(base, 3), 1.f);
    o.color_map = laid(r, name, json_get(p, "baseColorTexture"));
    o.metal = num(json_get(p, "metallicFactor"), 1.f);
    o.rough = num(json_get(p, "roughnessFactor"), 1.f);
    o.orm_map = laid(r, name, json_get(p, "metallicRoughnessTexture"));
    // Where a tile stands in for the material's own relief, for viewers that know no tiles, the own is kept beside it.
    const Json *grain = json_get(json_get(m, "extras"), "relay_grain"), *relief = json_get(json_get(grain, "plain")->kind == JSON_TRUE ? grain : m, json_get(grain, "plain")->kind == JSON_TRUE ? "normal" : "normalTexture");
    o.normal_map = laid(r, name, relief);
    if (o.normal_map.of) o.bump = num(json_get(relief, "scale"), 1.f);
    with_grain(r, grain, &o);
    float strong = num(json_get(json_get(x, "KHR_materials_emissive_strength"), "emissiveStrength"), 1.f);
    o.emit = mul(three(json_get(m, "emissiveFactor"), DARK), strong);
    o.emit_map = laid(r, name, json_get(m, "emissiveTexture"));
    with_life(json_get(said, "live"), &o.live);
    if (json_is(mode, "MASK")) { o.holes = HOLES_CUT; o.cut = num(json_get(m, "alphaCutoff"), .5f); }
    if (json_is(mode, "BLEND")) o.holes = HOLES_BLEND;
    o.coat = num(json_get(json_get(x, "KHR_materials_clearcoat"), "clearcoatFactor"), 0.f);
    o.coat_rough = num(json_get(json_get(x, "KHR_materials_clearcoat"), "clearcoatRoughnessFactor"), 0.f);
    o.glass = num(json_get(json_get(x, "KHR_materials_transmission"), "transmissionFactor"), 0.f);
    o.clear_map = laid(r, name, json_get(json_get(x, "KHR_materials_transmission"), "transmissionTexture"));
    o.ior = mostf(num(json_get(json_get(x, "KHR_materials_ior"), "ior"), 1.5f), 1.f);
    o.shine = num(json_get(json_get(x, "KHR_materials_specular"), "specularFactor"), 1.f);
    const Json *v = json_get(x, "KHR_materials_volume");
    o.lens = o.glass > 0.f && strcasestr(name, "cornea");
    o.thin = !o.lens && num(json_get(v, "thicknessFactor"), 0.f) <= 0.f;
    if (o.lens) o.back = no_more_than(three(json_get(said, "back"), DARK), 1.f);
    if (json_f64(json_get(v, "attenuationDistance"), &d)) material_tint_over(&o, three(json_get(v, "attenuationColor"), ONE), (float)d);
    o.over = withinf(num(json_get(json_get(x, "KHR_materials_diffuse_transmission"), "diffuseTransmissionFactor"), 0.f), 0.f, 1.f);
    o.sheen = three(json_get(json_get(x, "KHR_materials_sheen"), "sheenColorFactor"), DARK);
    for (int k = 0; k < 3; k++) o.sheen.c[k] = withinf(o.sheen.c[k], 0.f, 1.f);
    o.soft = mostf(num(json_get(said, "soft"), 0.f), 0.f);
    o.soft_on = json_u64(json_get(said, "soft_on"), &on) ? (uint8_t)(on < 63 ? on : 63) : 0;
    // Skin has a down too fine to be drawn as hair: its outline is lighter against the dark. Only our pictures know it: written into the
    // file, a game's import would take the skin for cloth.
    if (o.soft_on > 0 && !NOT_ALIKE(o.sheen) && fabsf(o.soft - .0025f) < 1e-5f) o.sheen = v3(.13f, .115f, .10f);
    const Json *h = json_get(said, "hair");
    // A coat whose strips have its colour in their points is its own hairs from the skin up, and lit as hairs are.
    if (json_get(h, "coat")->kind == JSON_TRUE && !tinted) {
        // Among the short hair of the skin's own picture, and lit as that is: darker where it lies deep, and light comes through it.
        if (o.color_map.of && o.orm_map.of) {
            size_t cap = 0;
            Picture *own = mem_grow(r->k->m, NULL, &cap, 1, sizeof *own);
            *own = deeper(r->k->m, o.color_map.of, o.orm_map.of, .6f);
            o.color_map.of = own;
        }
        o.over = .25f;
    } else if (h->kind == JSON_OBJECT) {
        o.over = .25f;
        o.hair = true;
        o.strips = (Strips){withinf(num(json_get(h, "dense"), 1.5f), 0.f, 50.f), num(json_get(h, "shine"), 1.f), num(json_get(h, "wet"), 0.f), num(json_get(h, "thin"), 0.f), HAIR_NONE};
        // It has no edge to cut at: of finer hairs than a pixel so much is there as they cover.
        o.holes = HOLES_BLEND;
        o.cut = 0.f;
    }
    o.layered = pelt;
    if (json_u64(json_get(said, "bands"), &on)) o.bands = (uint8_t)(on < 16 ? on : 16);
    o.ink = json_get(said, "ink")->kind == JSON_TRUE;
    if (json_get(said, "crisp")->kind == JSON_TRUE) o.color_map.hard = o.orm_map.hard = o.normal_map.hard = o.emit_map.hard = o.clear_map.hard = true;
    if (json_get(said, "other")->kind == JSON_LIST) o.other = (MaybeV3){true, three(json_get(said, "other"), ONE)};
    return o;
}
LookMats look_of(const LookKit *k, const Look *look, const char *const *names, size_t n, Notes *notes) {
    static const Json NOTHING = {.kind = JSON_NULL};
    Look l = *look;
    LookMats out = {0};
    if (!l.materials) l.materials = &NOTHING;
    if (!l.textures) l.textures = &NOTHING;
    Reading r = {.k = k, .look = &l, .notes = notes};
    SIZED(k->m, r.had, l.images.n);
    FILL(r.had, ((Unpacked){NULL}));
    bool skin = false;
    for (size_t i = 0; i < n; i++) skin |= !strcmp(names[i], "Skin");
    ahead(&r, n);
    for (size_t i = 0; i < n; i++) {
        const Json *m = json_at(l.materials, i);
        LookMat o = {.guessed = only_a_name(m)};
        // A figure's head is of the skin its body is of: drawn as another stuff, a line would run round its neck.
        if (o.guessed) o = look_by_name(k->m, skin && !strcmp(names[i], "Head") ? "Skin" : names[i]);
        else { o.mat = of_file(&r, names[i], m); beside(&r, names[i], m, &o); }
        o.mat.name = names[i];
        o.mat.burns = (uint8_t)fx_of_name((Text){names[i], strlen(names[i])});
        PUSH(k->m, out, o);
    }
    return out;
}

// ---- what an ask says, over it
static void set(float *t, MaybeF v) { if (v.is) *t = v.x; }
/// `p` may be held tight, and has no pixels of its own then.
static float usual_of(const Picture *p, int k) { double sum = 0.; for (size_t i = 0; i < p->wide * p->high; i++) sum += picture_dot(p, i % p->wide, i / p->wide).c[k]; return (float)(sum / (double)(p->wide * p->high) / 255.); }
static float brightest(V3 c) { return mostf(mostf(c.c[0], c.c[1]), c.c[2]); }
bool look_onto(Mem *m, const MatAsk *ask, const LookMat *was, const LookFrom *from, LookMat *out, const char **why) {
    static const V3 ONE = {{1.f, 1.f, 1.f}};
    LookMat of = *was;
    Material *o = &of.mat;
    if (ask->like) { of = look_by_name(m, ask->like); o->name = was->mat.name; }
    bool anew = ask->color.is || ask->like;
    if (anew && !ask->maps[0]) o->color_map = (MatLaid){0};
    if (anew || ask->tile || ask->maps[0]) o->cover = NULL;
    of.guessed = of.guessed && !(anew || ask->glass.is || ask->emit.is || ask->maps[0] || ask->tile);
    if (ask->color.is) o->color = ask->color.at;
    // Said anew, a surface is what is said: a picture of roughness no longer has its say.
    if ((ask->rough.is || ask->metal.is) && o->orm_map.of) {
        // Of the two what was not said stays as the picture had it on the whole: a file's own number is 1 where a picture says it, and leather was metal.
        if (!ask->rough.is) o->rough *= usual_of(o->orm_map.of, 1);
        if (!ask->metal.is) o->metal = o->metal * usual_of(o->orm_map.of, 2) >= .5f ? 1.f : 0.f;
        o->orm_map = (MatLaid){0};
    }
    if (ask->glass.is) o->clear_map = (MatLaid){0};
    if (ask->glass.is && ask->glass.x > 0.f && !ask->like && was->mat.glass <= 0.f) {
        o->metal = o->rough = 0.f;
        if (!ask->color.is) o->color = ONE;
    }
    set(&o->rough, ask->rough);
    set(&o->metal, ask->metal);
    set(&o->coat, ask->coat);
    set(&o->coat_rough, ask->coat_rough);
    set(&o->glass, ask->glass);
    set(&o->ior, ask->ior);
    set(&o->soft, ask->soft);
    set(&o->shine, ask->shine);
    if (ask->thin.is) { o->thin = ask->thin.on; o->lens = o->lens && !o->thin; }
    o->lens = o->lens && o->glass > 0.f;
    if (ask->depth.is && ask->depth.x > 0.f) {
        // The colour is then what is left past that much of it, and the surface itself is clear.
        material_tint_over(o, ask->color.is ? ask->color.at : o->color, ask->depth.x);
        o->color = ONE;
        o->thin = false;
    }
    if (ask->emit.is) o->emit = ask->emit.at;
    if (ask->power.is) o->emit = mul(ask->emit.is || brightest(o->emit) > 0.f ? o->emit : o->color, ask->power.x);
    if (ask->alpha.is) {
        o->alpha = ask->alpha.x;
        if (o->alpha < 1.f && o->holes == HOLES_NONE) o->holes = HOLES_BLEND;
    }
    if (ask->sheer.is) {
        bool some = ask->sheer.x > 0.f;
        o->alpha = some ? 1.f - ask->sheer.x : 1.f;
        o->over = some ? .45f : 0.f;                    // THROUGH of stuff/dress.c
        o->holes = some ? HOLES_BLEND : HOLES_NONE;
        o->cut = 0.f;
    }
    if (ask->sheen.is) for (int k = 0; k < 3; k++) o->sheen.c[k] = (float)stuff_nap((double)o->color.c[k]) * ask->sheen.x;
    if (ask->wear.is) o->wear = ask->wear;
    if (ask->dirt.is) o->dirt = ask->dirt;
    float scale = ask->uvscale.is ? ask->uvscale.x : 1.f, lit = ask->power.is ? ask->power.x : 1.f;
    if (ask->tile) {
        // What is said goes over it: a colour or a roughness of one's own, on its bumps.
        LookTile t = {0};
        if (!from->tile(from->of, ask->tile, &t, why)) return false;
        float by = scale / mostf(t.metres, 1e-6f);
        if (!anew) { o->color_map = material_laid(t.maps[0], by); o->color = ONE; }
        o->normal_map = material_laid(t.maps[1], by);
        o->bump = t.maps[1] ? 1.f : 0.f;
        o->grain = t.grain;
        if (t.grain.of) o->grain.by = by;
        if (!ask->rough.is && !ask->metal.is && !ask->like) { o->orm_map = material_laid(t.maps[2], by); o->rough = o->metal = 1.f; }
        if (t.maps[3]) {
            o->emit_map = material_laid(t.maps[3], by);
            if (!ask->emit.is) o->emit = v3(lit, lit, lit);
        }
    }
    for (int k = 0; k < 4; k++) {
        if (!ask->maps[k]) continue;
        const Picture *p;
        if (!from->picture(from->of, ask->maps[k], &p, why)) return false;
        MatLaid l = material_laid(p, scale);
        if (k == 0) { o->color_map = l; if (!ask->color.is) o->color = ONE; }
        if (k == 1) { o->normal_map = l; o->bump = 1.f; }
        if (k == 2) { o->orm_map = l; o->rough = ask->rough.is ? ask->rough.x : 1.f; o->metal = ask->metal.is ? ask->metal.x : 1.f; }
        if (k == 3) { o->emit_map = l; if (!ask->emit.is) o->emit = v3(lit, lit, lit); }
    }
    *out = of;
    return true;
}
