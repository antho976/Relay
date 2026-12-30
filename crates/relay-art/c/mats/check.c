// src/tex/check.rs in C: places that overlap or lie outside, too few or too many pixels, a colour that is all but black or white, rays that
// missed, and what the pictures take on the graphics card.
#include <stdarg.h>
#include <stdio.h>
#include "file/json.h"
#include "mats/check.h"
#include "mats/names.h"

/// Words put together, as long as they are.
__attribute__((format(printf, 2, 3))) static const char *words(Mem *m, const char *how, ...) {
    va_list a, again;
    va_start(a, how);
    va_copy(again, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    size_t cap = 0;
    char *to = mem_grow(m, NULL, &cap, n < 0 ? 1 : (size_t)n + 1, 1);
    if (n >= 0) vsnprintf(to, (size_t)n + 1, how, again);
    va_end(again);
    return to;
}
/// A number as `{}` prints it: the shortest digits that read back as it, with no exponent and no `.0`.
static const char *num(Mem *m, float x) {
    char t[REAL_ROOM], digits[REAL_ROOM];
    if (x != x) return "NaN";
    if (isinf(x)) return x < 0.f ? "-inf" : "inf";
    size_t n = real32_text(x, t), k = 0, i = 0;
    int point = 0, e = 0;
    bool after = false;
    for (; i < n && t[i] != 'e'; i++) {
        if (t[i] == '.') after = true;
        else if (t[i] != '-') { SPOT(digits, k) = t[i]; k++; if (!after) point++; }
    }
    if (i < n) for (int sign = t[i + 1] == '-' ? -1 : 1; ++i < n;) if (t[i] >= '0' && t[i] <= '9') e = e * 10 + (t[i] - '0') * sign;
    point += e;
    // Halfway between two of so few digits Rust's own printing takes the upper, and serde the even. A digit more tells it: a 5, and nothing after.
    if (k && k < 20 && x != 0.f) {
        char all[128], *d = all;
        snprintf(all, sizeof all, "%.60e", (double)fabsf(x));
        d[1] = d[0];                        // the digits in one row
        d++;
        bool half = !memcmp(d, digits, k) && d[k] == '5';
        for (char *z = d + k + 1; half && *z != 'e'; z++) half = *z == '0';
        for (size_t j = k; half && j-- > 0;) { if (digits[j] != '9') { digits[j]++; break; } digits[j] = '0'; if (!j) { digits[0] = '1'; point++; } }
    }
    while (k > 1 && digits[k - 1] == '0' && (int)k > point) k--;
    char out[128];
    size_t o = 0;
    if (t[0] == '-') out[o++] = '-';
    if (point <= 0) { out[o++] = '0'; if (k > 1 || digits[0] != '0') { out[o++] = '.'; for (int z = point; z < 0; z++) SPOT(out, o) = '0', o++; for (size_t j = 0; j < k; j++) SPOT(out, o) = digits[j], o++; } }
    else for (size_t j = 0; j < k || (int)j < point; j++) { if ((int)j == point) SPOT(out, o) = '.', o++; SPOT(out, o) = j < k ? digits[j] : '0'; o++; }
    SPOT(out, o) = 0;
    return words(m, "%s", out);
}
static void say(Mem *m, MatsFindings *to, const char *check, bool error, const char *message, const char *fix) { PUSH(m, *to, (MatsFinding){check, error, message, fix}); }

static const char *small(Mem *m, const char *name) {
    size_t cap = 0, n = strlen(name), o = 0;
    char *to = mem_grow(m, NULL, &cap, n + 1, 1);
    for (size_t i = 0; i < n; i++) {
        // The sign for kelvin is a k too.
        if (!strncmp(name + i, "\xe2\x84\xaa", 3)) { to[o++] = 'k'; i += 2; continue; }
        to[o++] = name[i] >= 'A' && name[i] <= 'Z' ? (char)(name[i] + 32) : name[i];
    }
    to[o] = 0;
    return to;
}
static bool holds(const char *low, const char *const *words_, size_t n) { for (size_t i = 0; i < n; i++) if (strstr(low, words_[i])) return true; return false; }
#define HOLDS(low, ...) ({ static const char *const w_[] = {__VA_ARGS__}; holds(low, w_, sizeof w_ / sizeof *w_); })
/// What a material with this name could be painted as: a line for texture(); NULL for nothing.
static const char *could_be(Mem *m, const char *name, MatsTold told) {
    const char *low = small(m, name), *like = NULL;
    for (int i = 0; i < MATS_NAMES; i++) if (strstr(low, mats_names[i]) && (!like || strlen(mats_names[i]) >= strlen(like))) like = mats_names[i];
    if (!like && HOLDS(low, "thread", "canvas", "linen", "wool", "cotton", "fabric", "sock", "lace")) like = "cloth";
    if (!like) return NULL;
    if (HOLDS(like, "gold", "brass", "bronze", "copper", "iron", "rust")) return words(m, "\"%s\": tex.like(\"%s\")", name, like);
    V3 c = told.color(told.of, name);
    int b[3];
    for (int k = 0; k < 3; k++) {
        float x = withinf(c.c[k], 0.f, 1.f);
        b[k] = (int)place((double)roundf((x <= 0.0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - 0.055f) * 255.f));
    }
    return words(m, "\"%s\": tex.like(\"%s\", color=\"#%02x%02x%02x\")", name, like, b[0], b[1], b[2]);
}
/// Light goes through it or comes from it: no picture is wanted on it.
static bool bare(Mem *m, const char *name) { return HOLDS(small(m, name), "glass", "crystal", "water", "lens", "flame", "fire", "glow", "ember", "neon", "bulb", "lamplight"); }

static void one(Mem *m, const Maps *x, const MatsRules *rules, bool tile, MatsTold told, MatsFindings *out) {
    const Said *s = &x->said;
    float side = (float)x->size, pixels = side * side * mostf(s->coverage, 0.001f), over = (float)s->overlaps;
    // A pixel here and there on a border is the rounding of an edge, or of a sliver thinner than one.
    if (over > mostf(pixels * 3e-4f, 16.f)) say(m, out, "uv_overlap", over > pixels * 0.01f, words(m, "%zu pixels (%.1f%% of what is used) lie under two faces: paint on one shows on both", s->overlaps, (double)(over / pixels * 100.f)), "uv=\"auto\" lays every face by itself; or see view overlay=uv, where they are red");
    if (s->outside > 0) say(m, out, "uv_outside", true, words(m, "%zu corners lie outside the picture (0 to 1)", s->outside), "uv=\"auto\", or a file whose UVs fit in one square");
    const char *left = NULL, *lines = NULL;
    for (size_t i = 0; i < s->unpainted.n; i++) {
        const char *n = s->unpainted.p[i];
        if (bare(m, n) || told.told(told.of, n)) continue;
        left = left ? words(m, "%s, %s", left, n) : n;
        const char *line = could_be(m, n, told);
        if (line) lines = lines ? words(m, "%s, %s", lines, line) : line;
    }
    if (left) say(m, out, "unpainted", false, words(m, "%s has no paint and stays a material of its own", left), lines ? words(m, "in texture(mats={..}): %s", lines) : "name it in texture(mats={...}) too, or say what it is with material(name, ..)");
    if (!tile && (s->px_per_m < rules->texels[0] || s->px_per_m > rules->texels[1])) {
        bool few = s->px_per_m < rules->texels[0];
        uint32_t next = few ? x->size * 2 : x->size / 2;
        say(m, out, "texels", false, words(m, "%s pixels a metre, class %s wants %s to %s", num(m, s->px_per_m), rules->name, num(m, rules->texels[0]), num(m, rules->texels[1])),
            few && next > 4096 ? "split the asset, or tex.tile() for what is this large" : words(m, few ? "texture(size=%u)" : "texture(size=%u) is enough", next));
    }
    if (x->size > rules->texture_max) say(m, out, "texture_size", true, words(m, "%ux%u, most is %u", x->size, x->size, rules->texture_max), "a smaller size= in texture()");
    if (x->over) return;                                                 // marks: soot is black, and chalk white
    if (s->dark > 0.9f || s->mean < 0.03f) say(m, out, "black", false, words(m, "the colour is nearly black (mean %s): no light will show it", num(m, s->mean)), "coal is about #2b2b2b; darker than that is rare");
    if (s->light > 0.9f || s->mean > 0.96f) say(m, out, "white", false, words(m, "the colour is nearly white (mean %s): it will glare", num(m, s->mean)), "fresh snow is about #f2f2f2");
    if (s->worst_stretch > 1.35f) say(m, out, "uv_stretch", false, words(m, "the picture is stretched by up to %s on some faces", num(m, s->worst_stretch)), "more pieces: a sharper edge, or another material, where it bends most");
    // What was looked at place by place says it better (paint/proof.c); the count alone is for a draft, which is not, and only where most of it is missing.
    bool found = false;
    for (const char *f = s->flaws, *end; f && (end = strchr(f, '\n')); f = end + 1) {
        const char *one = words(m, "%.*s", (int)(end - f), f), *what = strchr(one, '\t'), *fix = what ? strchr(what + 1, '\t') : NULL;
        if (!fix) continue;
        found |= !strncmp(one, "bake_miss", 9);
        say(m, out, words(m, "%.*s", (int)(what - one), one), false, words(m, "%.*s", (int)(fix - what - 1), what + 1), words(m, "%s", fix + 1));
    }
    if (s->has_high && s->missed > 0.5f && !found) say(m, out, "bake_miss", false, words(m, "%.1f%% of the pixels found nothing of the detailed model within %.4f m", (double)(s->missed * 100.f), (double)s->cage), "a larger cage= in texture(), or a light mesh nearer the detailed one");
}
MatsFindings mats_check(Mem *m, const Maps *maps, const MatsRules *rules, bool tile, MatsTold told) {
    MatsFindings out = {0};
    float mb = -0.f;
    for (size_t i = 0; i <= maps->others.n; i++) {
        const Maps *x = i ? &maps->others.p[i - 1] : maps;
        size_t from = out.n;
        one(m, x, rules, tile, told, &out);
        // Which of a model's sets it is about.
        if (maps->others.n) for (size_t k = from; k < out.n; k++) out.p[k].message = words(m, "%s: %s", x->material, out.p[k].message);
        mb += x->said.memory_mb;
    }
    // The card holds all of them at once.
    if (mb > rules->texture_mb) say(m, &out, "texture_memory", true, words(m, "%s MB on the graphics card%s, most is %s", num(m, roundf(mb * 10.f) / 10.f), maps->others.n ? words(m, " for its %zu sets", maps->others.n + 1) : "", num(m, rules->texture_mb)), "half the size= takes a quarter");
    return out;
}

// ---- a file from elsewhere
static bool number(const uint8_t *b, size_t n, size_t at, size_t many, uint32_t *out) {
    if (at > n || many > n - at) return false;
    *out = 0;
    for (size_t i = 0; i < many; i++) *out = *out << 8 | b[at + i];
    return true;
}
/// Width and height of a PNG or JPEG from its head.
static bool measure(const uint8_t *b, size_t n, uint32_t *wide, uint32_t *high) {
    if (n >= 4 && !memcmp(b, "\x89PNG", 4)) return number(b, n, 16, 4, wide) && number(b, n, 20, 4, high);
    if (n < 2 || b[0] != 0xff || b[1] != 0xd8) return false;
    for (size_t at = 2;;) {
        uint32_t kind, long_;
        if (!number(b, n, at + 1, 1, &kind)) return false;
        // The frame heads; C4, C8 and CC are something else.
        if (kind >= 0xc0 && kind <= 0xcf && kind != 0xc4 && kind != 0xc8 && kind != 0xcc) return number(b, n, at + 7, 2, wide) && number(b, n, at + 5, 2, high);
        if (!number(b, n, at + 2, 2, &long_)) return false;
        at += 2 + long_;
    }
}
MatsSizes mats_sizes(Mem *m, const uint8_t *glb, size_t n) {
    MatsSizes out = {0};
    if (n < 20) return out;
    size_t j = glb[12] | (size_t)glb[13] << 8 | (size_t)glb[14] << 16 | (size_t)glb[15] << 24;
    Json doc;
    JsonWrong why;
    if (j > n - 20 || !json_read(m, glb + 20, j, &doc, &why) || n - 20 - j < 8) return out;
    const uint8_t *bin = glb + 20 + j + 8;
    size_t long_ = n - 28 - j;
    const Json *images = json_get(&doc, "images");
    if (images->kind != JSON_LIST) return out;
    for (size_t i = 0; i < images->n; i++) {
        const Json *im = &images->list[i], *name = json_get(im, "name");
        uint64_t view, many;
        MatsSize s = {0};
        if (!json_u64(json_get(im, "bufferView"), &view)) continue;
        const Json *v = json_at(json_get(&doc, "bufferViews"), view);
        uint64_t at = json_u64_or(json_get(v, "byteOffset"), 0);
        if (!json_u64(json_get(v, "byteLength"), &many) || at > long_ || many > long_ - at || !measure(bin + at, many, &s.wide, &s.high)) continue;
        s.name = name->kind == JSON_TEXT ? words(m, "%.*s", (int)(name->n > 4000 ? 4000 : name->n), name->text) : words(m, "image %zu", i);
        PUSH(m, out, s);
    }
    return out;
}
MatsFindings mats_check_file(Mem *m, const uint8_t *glb, size_t n, const MatsRules *rules) {
    MatsSizes all = mats_sizes(m, glb, n);
    MatsFindings out = {0};
    float mb = -0.f;
    // One line for all that are wrong in the same way: a stuff has three or four pictures of one size. Of one no larger than a stamp, colours to pick from,
    // no smaller copies are wanted.
    enum { STAMP = 64 };
    for (int k = 0; k < 2; k++) {
        const char *t = NULL;
        size_t many = 0;
        for (size_t i = 0; i < all.n; i++) {
            const MatsSize s = all.p[i];
            const uint32_t side = s.wide > s.high ? s.wide : s.high;
            const bool large = side > rules->texture_max, odd = !s.wide || !s.high || s.wide & (s.wide - 1) || s.high & (s.high - 1);
            if (k ? large || !odd || (side && side <= STAMP) : !large) continue;
            if (++many > 4) continue;
            t = words(m, "%s%s%s is %ux%u", t ? t : "", t ? ", " : "", s.name, s.wide, s.high);
        }
        if (many > 4) t = words(m, "%s, and %zu more", t, many - 4);
        if (t && !k) say(m, &out, "texture_size", true, words(m, "%s, most is %u", t, rules->texture_max), "scale it down");
        if (t && k) say(m, &out, "texture_size", false, words(m, "%s, not a power of two: Unreal makes no smaller copies of it", t), "scale it to 1024, 2048 or 4096");
    }
    for (size_t i = 0; i < all.n; i++) mb += (float)all.p[i].wide * (float)all.p[i].high;
    mb = mb * 4.f / 3.f / 1048576.f;
    if (mb > rules->texture_mb) say(m, &out, "texture_memory", true, words(m, "%.1f MB of pictures on the graphics card, most is %s", (double)mb, num(m, rules->texture_mb)), "half the size takes a quarter");
    return out;
}
