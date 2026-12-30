#include <float.h>
#include <stdlib.h>
#include "ask/look.h"
#include "small/model.h"

enum { MOST_CORNERS = 12000000, MOST_NODES = 65535, MOST_MATS = 4096, DEEP = 256 };
typedef struct { Mem *m; Tree *doc; const uint8_t *bin; size_t bin_n; const Tree *nodes, *meshes, *accessors, *views, *skins; const char *why; SlimModel *out; size_t held; bool skin; } Taken;       // skin: a stuff of it is one
#define NO(r, ...) ((r)->why = jot_fmt((r)->m, __VA_ARGS__), false)

static size_t many(const Tree *l) { return l->kind == JSON_LIST ? l->n : 0; }
static const Tree *nth(const Tree *l, uint64_t i) { return jot_at(l, i < SIZE_MAX ? (size_t)i : SIZE_MAX); }
static uint64_t whole_or(const Tree *t, uint64_t other) { uint64_t x; return jot_u64(t, &x) ? x : other; }
static float num(const Tree *t, float other) { double x; return jot_f64(t, &x) && fabs(x) < 3e38 ? (float)x : other; }
static const char *name_of(Mem *m, const Tree *of, const char *other) { Text t; return jot_word(jot_get(of, "name"), &t) && t.n ? jot_word_of(m, t) : other; }

// ---- numbers of a file
static const uint8_t *view_of(Taken *r, uint64_t which, size_t *n, size_t *stride) {
    const Tree *v = nth(r->views, which);
    const uint64_t from = whole_or(jot_get(v, "byteOffset"), 0), long_ = whole_or(jot_get(v, "byteLength"), 0);
    if (v->kind != JSON_OBJECT || whole_or(jot_get(v, "buffer"), 0) || from > r->bin_n || long_ > r->bin_n - from) return NULL;
    *n = (size_t)long_;
    *stride = (size_t)whole_or(jot_get(v, "byteStride"), 0);
    return r->bin + from;
}
/// `each` numbers a row, whatever the file has them as; those there are fewer of are `other`.
static bool numbers(Taken *r, const Tree *which, size_t each, float other, size_t *count, Floats *out) {
    static const char *const TYPE[5] = {"SCALAR", "VEC2", "VEC3", "VEC4", "MAT4"};
    static const size_t WIDE[5] = {1, 2, 3, 4, 16};
    uint64_t at;
    *count = 0;
    if (!jot_u64(which, &at)) return true;
    const Tree *a = nth(r->accessors, at);
    const uint64_t kind = whole_or(jot_get(a, "componentType"), 0), n = whole_or(jot_get(a, "count"), 0), from = whole_or(jot_get(a, "byteOffset"), 0);
    const size_t size = kind == 5120 || kind == 5121 ? 1 : kind == 5122 || kind == 5123 ? 2 : kind == 5125 || kind == 5126 ? 4 : 0;
    const bool shares = jot_yes(jot_get(a, "normalized"));
    size_t wide_ = 0, long_ = 0, stride = 0;
    for (int i = 0; i < 5; i++) if (jot_is(jot_get(a, "type"), TYPE[i])) wide_ = WIDE[i];
    if (!size || !wide_ || n > MOST_CORNERS || (r->held += (size_t)n * each) > (size_t)16 * MOST_CORNERS) return NO(r, "numbers of it are of no kind there is, or too many");
    SIZED(r->m, *out, (size_t)n * each);
    FILL(*out, other);
    *count = (size_t)n;
    if (jot_none(jot_get(a, "bufferView"))) { for (size_t i = 0; i < out->n; i++) out->p[i] = 0.f; return true; }
    const uint8_t *p = view_of(r, whole_or(jot_get(a, "bufferView"), UINT64_MAX), &long_, &stride);
    if (!stride) stride = size * wide_;
    if (!p || (n && (from > long_ || size * wide_ > long_ - from || (n - 1) > (long_ - from - size * wide_) / stride))) return NO(r, "numbers of it lie outside of it");
    p += from;
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < wide_ && k < each; k++) {
        const uint8_t *q = p + i * stride + k * size;
        float x;
        switch (kind) {
            case 5120: x = (float)(int8_t)q[0]; if (shares) x = mostf(x / 127.f, -1.f); break;
            case 5121: x = (float)q[0]; if (shares) x /= 255.f; break;
            case 5122: x = (float)(int16_t)(q[0] | q[1] << 8); if (shares) x = mostf(x / 32767.f, -1.f); break;
            case 5123: x = (float)(q[0] | q[1] << 8); if (shares) x /= 65535.f; break;
            case 5125: x = (float)slim_u32(q); break;
            default: memcpy(&x, q, 4); if (!isfinite(x)) x = 0.f;
        }
        out->p[i * each + k] = x;
    }
    return true;
}
static bool corners_of(Taken *r, const Tree *which, size_t points, Ids *out) {
    uint64_t at;
    if (!jot_u64(which, &at)) { SIZED(r->m, *out, points / 3 * 3); for (size_t i = 0; i < out->n; i++) out->p[i] = (uint32_t)i; return true; }
    const Tree *a = nth(r->accessors, at);
    const uint64_t kind = whole_or(jot_get(a, "componentType"), 0), n = whole_or(jot_get(a, "count"), 0), from = whole_or(jot_get(a, "byteOffset"), 0);
    const size_t size = kind == 5121 ? 1 : kind == 5123 ? 2 : kind == 5125 ? 4 : 0;
    size_t long_ = 0, stride = 0;
    const uint8_t *p = view_of(r, whole_or(jot_get(a, "bufferView"), UINT64_MAX), &long_, &stride);
    if (!size || !p || n > MOST_CORNERS || from > long_ || n > (long_ - from) / size) return NO(r, "corners of it lie outside of it");
    SIZED(r->m, *out, (size_t)n / 3 * 3);
    for (size_t i = 0; i < out->n; i++) {
        const uint8_t *q = p + from + i * size;
        out->p[i] = size == 1 ? q[0] : size == 2 ? (uint32_t)(q[0] | q[1] << 8) : slim_u32(q);
        if (out->p[i] >= points) return NO(r, "a corner of it is at a point there is not");
    }
    return true;
}

// ---- what it is made of
static SlimLaid laid(Taken *r, const Tree *t) {
    SlimLaid o = {.by = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}}};
    const Tree *x = nth(jot_get(r->doc, "textures"), whole_or(jot_get(t, "index"), UINT64_MAX));
    static const char *const ELSE[2] = {"EXT_texture_webp", "KHR_texture_basisu"};
    uint64_t image = UINT64_MAX;
    size_t stride;
    for (int k = 0; k < 2; k++) if (image == UINT64_MAX) image = whole_or(jot_get(jot_get(jot_get(x, "extensions"), ELSE[k]), "source"), UINT64_MAX);
    if (image == UINT64_MAX) image = whole_or(jot_get(x, "source"), UINT64_MAX);
    const Tree *im = nth(jot_get(r->doc, "images"), image);
    if (im->kind != JSON_OBJECT || jot_none(jot_get(im, "bufferView"))) return o;
    o.p = view_of(r, whole_or(jot_get(im, "bufferView"), UINT64_MAX), &o.n, &stride);
    const Tree *w = jot_get(jot_get(t, "extensions"), "KHR_texture_transform"), *by = jot_get(w, "scale"), *to = jot_get(w, "offset");
    const float turn = num(jot_get(w, "rotation"), 0.f), s = sinf(turn), c = cosf(turn), wide_ = num(jot_at(by, 0), 1.f), high = num(jot_at(by, 1), 1.f);
    const float is[2][3] = {{c * wide_, s * high, num(jot_at(to, 0), 0.f)}, {-s * wide_, c * high, num(jot_at(to, 1), 0.f)}};
    memcpy(o.by, is, sizeof is);
    return o;
}
/// A name and nothing more: what it says is what it is made of.
static bool only_a_name(const Tree *t) {
    static const char *const FINE[3] = {"name", "extras", "doubleSided"};
    for (size_t i = 0; t->kind == JSON_OBJECT && i < t->n; i++) { bool fine = false; for (int k = 0; k < 3; k++) fine |= jot_alike(t->p[i].key, jot_t(FINE[k])); if (!fine) return false; }
    return true;
}
static SlimMat mat_of(Taken *r, const Tree *t, const char *name) {
    const Tree *p = jot_get(t, "pbrMetallicRoughness"), *x = jot_get(t, "extensions"), *base = jot_get(p, "baseColorFactor"), *glow = jot_get(t, "emissiveFactor"), *mode = jot_get(t, "alphaMode");
    SlimMat o = {.name = name_of(r->m, t, name), .both = jot_yes(jot_get(t, "doubleSided"))};
    float glass = num(jot_get(jot_get(x, "KHR_materials_transmission"), "transmissionFactor"), 0.f);
    if (only_a_name(t)) {
        // As a picture of it has it (look.c): a head beside a skin is of that skin.
        const Material a = look_by_name(r->m, r->skin && !strcmp(o.name, "Head") ? "Skin" : o.name).mat;
        for (int k = 0; k < 3; k++) o.color[k] = withinf(a.color.c[k], 0.f, 1.f);
        o.color[3] = 1.f; o.metal = a.metal; o.rough = a.rough;
        glass = a.glass;
    } else {
        for (int k = 0; k < 4; k++) o.color[k] = withinf(num(jot_at(base, (size_t)k), 1.f), 0.f, 1.f);
        o.metal = withinf(num(jot_get(p, "metallicFactor"), 1.f), 0.f, 1.f);
        o.rough = withinf(num(jot_get(p, "roughnessFactor"), 1.f), 0.f, 1.f);
        const float strong = num(jot_get(jot_get(x, "KHR_materials_emissive_strength"), "emissiveStrength"), 1.f);
        for (int k = 0; k < 3; k++) o.glow[k] = withinf(num(jot_at(glow, (size_t)k), 0.f) * strong, 0.f, 100.f);
        o.map[SLIM_BASE] = laid(r, jot_get(p, "baseColorTexture"));
        o.map[SLIM_ORM] = laid(r, jot_get(p, "metallicRoughnessTexture"));
        o.map[SLIM_WAYS] = laid(r, jot_get(t, "normalTexture"));
        o.map[SLIM_SHADE] = laid(r, jot_get(t, "occlusionTexture"));
        o.map[SLIM_GLOW] = laid(r, jot_get(t, "emissiveTexture"));
        const Tree *g = jot_get(jot_get(t, "extras"), "relay_grain");
        if (g->kind == JSON_OBJECT) { Tree *at = jot_object(r->m); jot_set(r->m, at, "index", jot_copy(r->m, jot_get(g, "texture"))); o.grain = laid(r, at); o.grain_metres = num(jot_get(g, "metres"), 0.f); o.grain_strong = num(jot_get(g, "strength"), 1.f); }
    }
    o.bump = num(jot_get(jot_get(t, "normalTexture"), "scale"), 1.f);
    o.shade = withinf(num(jot_get(jot_get(t, "occlusionTexture"), "strength"), 1.f), 0.f, 1.f);
    o.holes = jot_is(mode, "MASK");
    o.cut = withinf(num(jot_get(t, "alphaCutoff"), .5f), 0.f, 1.f);
    // A crowd's clothes: one light picture, and the colour in the points.
    o.dyed = jot_yes(jot_get(jot_get(jot_get(t, "extras"), "relay"), "tint"));
    o.clear = jot_is(mode, "BLEND");
    // On one sheet with the skin a strip of hair is a plain leaf: how much darker it is where it lies deep has to be in its colour.
    if (jot_get(jot_get(jot_get(t, "extras"), "relay"), "hair")->kind == JSON_OBJECT) for (int k = 0; k < 3; k++) o.color[k] *= 0.65f;
    // What light goes through costs a phone a picture of all that lies behind it: it is laid over that instead, as thin as it is clear.
    if (glass > 0.f && !o.holes) { o.clear = true; o.color[3] *= 1.f - .78f * withinf(glass, 0.f, 1.f); }
    return o;
}

// ---- where things stand
static Xf after(const Xf *a, const Xf *first) { return xf_after(a, first); }
Xf slim_placed(const float by[3], const float q[4], const float size[3]) {
    const double x = (double)q[0], y = (double)q[1], z = (double)q[2], w = (double)q[3], n = x * x + y * y + z * z + w * w, s = n > 0. ? 2. / n : 0.;
    const double t[3][3] = {{1. - s * (y * y + z * z), s * (x * y - z * w), s * (x * z + y * w)}, {s * (x * y + z * w), 1. - s * (x * x + z * z), s * (y * z - x * w)}, {s * (x * z - y * w), s * (y * z + x * w), 1. - s * (x * x + y * y)}};
    Xf o;
    for (int i = 0; i < 3; i++) { for (int k = 0; k < 3; k++) o.m[i][k] = t[i][k] * (double)size[k]; o.m[i][3] = (double)by[i]; }
    return o;
}
/// A matrix as a move, a turn and a size; what leans in it is lost (probe_plain has put that right).
static void parted(const Xf *of, float by[3], float q[4], float size[3]) {
    double c[3][3];
    for (int k = 0; k < 3; k++) {
        double l = 0.;
        for (int i = 0; i < 3; i++) { c[i][k] = of->m[i][k]; l += c[i][k] * c[i][k]; }
        l = sqrt(l);
        if (k == 0 && xf_size(of) < 0.) l = -l;
        size[k] = (float)l;
        for (int i = 0; i < 3; i++) c[i][k] = l != 0. ? c[i][k] / l : i == k ? 1. : 0.;
        by[k] = (float)of->m[k][3];
    }
    const double tr = c[0][0] + c[1][1] + c[2][2];
    double x, y, z, w;
    if (tr > 0.) { const double s = sqrt(tr + 1.) * 2.; w = s / 4.; x = (c[2][1] - c[1][2]) / s; y = (c[0][2] - c[2][0]) / s; z = (c[1][0] - c[0][1]) / s; }
    else if (c[0][0] > c[1][1] && c[0][0] > c[2][2]) { const double s = sqrt(most(1. + c[0][0] - c[1][1] - c[2][2], 1e-20)) * 2.; w = (c[2][1] - c[1][2]) / s; x = s / 4.; y = (c[0][1] + c[1][0]) / s; z = (c[0][2] + c[2][0]) / s; }
    else if (c[1][1] > c[2][2]) { const double s = sqrt(most(1. + c[1][1] - c[0][0] - c[2][2], 1e-20)) * 2.; w = (c[0][2] - c[2][0]) / s; x = (c[0][1] + c[1][0]) / s; y = s / 4.; z = (c[1][2] + c[2][1]) / s; }
    else { const double s = sqrt(most(1. + c[2][2] - c[0][0] - c[1][1], 1e-20)) * 2.; w = (c[1][0] - c[0][1]) / s; x = (c[0][2] + c[2][0]) / s; y = (c[1][2] + c[2][1]) / s; z = s / 4.; }
    q[0] = (float)x; q[1] = (float)y; q[2] = (float)z; q[3] = (float)w;
}
static void stood(const Tree *n, SlimBone *o) {
    const Tree *t = jot_get(n, "translation"), *q = jot_get(n, "rotation"), *s = jot_get(n, "scale"), *all = jot_get(n, "matrix");
    if (many(all) == 16) {
        Xf x;
        for (size_t i = 0; i < 3; i++) for (size_t k = 0; k < 4; k++) x.m[i][k] = (double)num(jot_at(all, k * 4 + i), i == k ? 1.f : 0.f);
        parted(&x, o->by, o->turn, o->size);
        return;
    }
    for (size_t k = 0; k < 3; k++) { o->by[k] = num(jot_at(t, k), 0.f); o->size[k] = num(jot_at(s, k), 1.f); }
    for (size_t k = 0; k < 4; k++) o->turn[k] = num(jot_at(q, k), k == 3 ? 1.f : 0.f);
}

/// A thing for a game to bump into, by its name, as Unreal and Godot tell it.
static bool is_hull(const char *name) {
    static const char *const FRONT[4] = {"UCX_", "UBX_", "USP_", "UCP_"}, *const END[3] = {"-col", "-colonly", "-convcolonly"};
    for (int i = 0; i < 4; i++) if (!strncmp(name, FRONT[i], 4)) return true;
    for (int i = 0; i < 3; i++) if (jot_ends(jot_t(name), END[i])) return true;
    return false;
}

typedef struct { uint32_t node, bone; Xf at; size_t deep; } Visit;
LIST(Visit, Visits);
/// A joint of its own for each bone and what brings its points there. Where a bone has one already that does something else, a bone that lies on it.
static uint16_t joint_on(Taken *r, uint32_t bone, const Xf *inverse) {
    SlimModel *o = r->out;
    for (size_t i = 0; i < o->joints.n; i++) {
        const SlimJoint *j = &o->joints.p[i];
        double off = 0.;
        if (j->bone != bone && AT(o->bones, j->bone).parent != bone) continue;
        if (j->bone != bone && strcmp(o->bones.p[j->bone].name, "")) continue;
        for (int a = 0; a < 3; a++) for (int b = 0; b < 4; b++) off = most(off, fabs(j->inverse.m[a][b] - inverse->m[a][b]));
        if (off < 1e-5) return (uint16_t)i;
    }
    bool had = false;
    for (size_t i = 0; i < o->joints.n; i++) had |= o->joints.p[i].bone == bone;
    if (had) { PUSH(r->m, o->bones, (SlimBone){.name = "", .parent = bone, .turn = {0.f, 0.f, 0.f, 1.f}, .size = {1.f, 1.f, 1.f}}); bone = (uint32_t)o->bones.n - 1; }
    PUSH(r->m, o->joints, (SlimJoint){bone, *inverse});
    return (uint16_t)(o->joints.n - 1);
}
static bool surface(Taken *r, const Tree *p, const Xf *at, const Ids *joints, uint16_t rigid, const uint32_t *morphs) {
    Mem *m = r->m;
    SlimModel *o = r->out;
    const Tree *a = jot_get(p, "attributes"), *targets = jot_get(p, "targets");
    Floats place_ = {0}, way = {0}, tan = {0}, uv = {0}, color = {0}, joint = {0}, weight = {0};
    size_t n, k;
    Ids corners = {0};
    if (!numbers(r, jot_get(a, "POSITION"), 3, 0.f, &n, &place_) || !corners_of(r, jot_get(p, "indices"), n, &corners)) return false;
    if (o->points.n + n > MOST_CORNERS || o->corners.n + corners.n > MOST_CORNERS) return NO(r, "it has too many points");
#define SAME(name, each, other, to) (numbers(r, jot_get(a, name), each, other, &k, &to) && ((!k || k == n) || NO(r, "a surface of it has fewer numbers than points")))
    if (!SAME("NORMAL", 3, 0.f, way) || !SAME("TANGENT", 4, 1.f, tan) || !SAME("TEXCOORD_0", 2, 0.f, uv) || !SAME("COLOR_0", 4, 1.f, color) || !SAME("JOINTS_0", 4, 0.f, joint) || !SAME("WEIGHTS_0", 4, 0.f, weight)) return false;
    double ways[3][3];
    xf_ways(at, ways);
    const float flip = xf_size(at) < 0. ? -1.f : 1.f;
    const uint32_t mat = (uint32_t)whole_or(jot_get(p, "material"), many(jot_get(r->doc, "materials"))), first = (uint32_t)o->points.n;
    o->ways |= way.n > 0; o->tans |= tan.n > 0; o->colors |= color.n > 0;
    for (size_t i = 0; i < n; i++) {
        SlimPoint q = {.at = xf_point(at, v3(place_.p[i * 3], place_.p[i * 3 + 1], place_.p[i * 3 + 2])), .hand = 1.f, .color = {255, 255, 255, 255}, .mat = mat < o->mats.n ? mat : (uint32_t)o->mats.n - 1};
#define TURNED(l) unit(v3((float)(ways[0][0] * (double)(l)[0] + ways[0][1] * (double)(l)[1] + ways[0][2] * (double)(l)[2]), (float)(ways[1][0] * (double)(l)[0] + ways[1][1] * (double)(l)[1] + ways[1][2] * (double)(l)[2]), (float)(ways[2][0] * (double)(l)[0] + ways[2][1] * (double)(l)[1] + ways[2][2] * (double)(l)[2])))
        if (way.n) q.way = TURNED(way.p + i * 3);
        if (tan.n) { q.tan = TURNED(tan.p + i * 4); q.hand = tan.p[i * 4 + 3] < 0.f ? -flip : flip; }
        if (uv.n) q.uv = (V2){{uv.p[i * 2] + 0.f, uv.p[i * 2 + 1] + 0.f}};
        if (color.n) for (int c = 0; c < 4; c++) q.color[c] = (uint8_t)(withinf(color.p[i * 4 + (size_t)c], 0.f, 1.f) * 255.f + .5f);
        if (joints && joint.n && weight.n) {
            float all = 0.f;
            for (int c = 0; c < 4; c++) all += mostf(weight.p[i * 4 + (size_t)c], 0.f);
            for (int c = 0; c < 4; c++) {
                const float w = mostf(weight.p[i * 4 + (size_t)c], 0.f), j = joint.p[i * 4 + (size_t)c];
                if (!(w > 0.f)) continue;
                if (!(j >= 0.f && j < (float)joints->n)) return NO(r, "a point of it hangs on a bone there is not");
                q.joint[c] = (uint16_t)AT(*joints, (size_t)j);
                q.weight[c] = w / all;
            }
            if (!(all > 0.f)) q.weight[0] = 1.f;
        } else if (o->bones.n) { q.joint[0] = rigid; q.weight[0] = 1.f; }
        PUSH(m, o->points, q);
    }
    for (size_t i = 0; i < many(targets); i++) {
        Floats by = {0};
        if (!numbers(r, jot_get(targets->p[i].is, "POSITION"), 3, 0.f, &k, &by)) return false;
        if (k && k != n) return NO(r, "a shape of it has fewer numbers than points");
        SlimMorph *s = &AT(o->morphs, morphs[i]);
        for (size_t v = 0; v < k; v++) {
            const float *b = by.p + v * 3;
            if (fabsf(b[0]) + fabsf(b[1]) + fabsf(b[2]) < 1e-7f) continue;
            const V3 to = v3((float)(at->m[0][0] * (double)b[0] + at->m[0][1] * (double)b[1] + at->m[0][2] * (double)b[2]), (float)(at->m[1][0] * (double)b[0] + at->m[1][1] * (double)b[1] + at->m[1][2] * (double)b[2]), (float)(at->m[2][0] * (double)b[0] + at->m[2][1] * (double)b[1] + at->m[2][2] * (double)b[2]));
            PUSH(m, s->at, first + (uint32_t)v);
            PUSH(m, s->by, to);
            uint32_t x[4] = {morphs[i]};
            memcpy(x + 1, &to, sizeof to);
            for (int c = 0; c < 4; c++) AT(o->points, first + v).moves = (o->points.p[first + v].moves ^ x[c]) * 0x01000193u + 1u;
        }
    }
    for (size_t f = 0; f + 2 < corners.n; f += 3) {
        const uint32_t *c = corners.p + f;
        if (c[0] == c[1] || c[1] == c[2] || c[0] == c[2]) continue;
        PUSH(m, o->corners, first + c[0]);
        PUSH(m, o->corners, first + c[flip < 0.f ? 2 : 1]);
        PUSH(m, o->corners, first + c[flip < 0.f ? 1 : 2]);
    }
    return true;
}
static bool hull(Taken *r, const char *name, const Tree *mesh, const Xf *at) {
    const Tree *prims = jot_get(mesh, "primitives");
    SlimHull h = {.name = name};
    for (size_t i = 0; i < many(prims); i++) {
        Floats p = {0};
        Ids c = {0};
        size_t n;
        if (whole_or(jot_get(prims->p[i].is, "mode"), 4) != 4) continue;
        if (!numbers(r, jot_get(jot_get(prims->p[i].is, "attributes"), "POSITION"), 3, 0.f, &n, &p) || !corners_of(r, jot_get(prims->p[i].is, "indices"), n, &c)) return false;
        const uint32_t first = (uint32_t)h.at.n;
        for (size_t v = 0; v < n; v++) PUSH(r->m, h.at, xf_point(at, v3(p.p[v * 3], p.p[v * 3 + 1], p.p[v * 3 + 2])));
        for (size_t v = 0; v < c.n; v++) PUSH(r->m, h.corners, first + c.p[v]);
    }
    if (h.corners.n) PUSH(r->m, r->out->hulls, h);
    return true;
}

// ---- clips
static int by_time(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
/// A mesh has one row of numbers for all its shapes. Where what were several meshes each told of their own, theirs are put together, at every moment any of them had.
static bool one_face(Taken *r, SlimClip *c, const Ids *shape_at) {
    Mem *m = r->m;
    const SlimMorphs *all = &r->out->morphs;
    const SlimTrack *only = NULL;
    size_t many_ = 0, rest = 0;
    bool plain = true;
    for (size_t k = 0; k < c->tracks.n; k++) if (c->tracks.p[k].what == 3) { only = &c->tracks.p[k]; many_++; }
    if (!many_) return true;
    for (size_t k = 0; k < only->each; k++) plain &= AT(*shape_at, only->of + k) == k;
    if (many_ == 1 && plain && only->each == all->n) { for (size_t k = 0; k < c->tracks.n; k++) if (c->tracks.p[k].what == 3) c->tracks.p[k].of = 0; return true; }
    SlimTrack o = {.what = 3, .each = all->n, .steps = true};
    Floats times = {0}, one = {0};
    SlimTracks kept = {0};
    for (size_t k = 0; k < c->tracks.n; k++) {
        const SlimTrack *t = &c->tracks.p[k];
        if (t->what != 3) { PUSH(m, kept, *t); continue; }
        o.steps &= t->steps;
        for (size_t i = 0; i < t->times.n; i++) PUSH(m, times, t->times.p[i]);
        if (t->each > rest) rest = t->each;
    }
    qsort(times.p, times.n, sizeof *times.p, by_time);
    for (size_t i = 0; i < times.n; i++) if (!i || times.p[i] > o.times.p[o.times.n - 1]) PUSH(m, o.times, times.p[i]);
    if (o.times.n * all->n > (size_t)4 * MOST_CORNERS) return NO(r, "its shapes of a face have too many moments");
    SIZED(m, one, rest);
    for (size_t i = 0; i < o.times.n; i++) {
        const size_t row = o.values.n;
        for (size_t k = 0; k < all->n; k++) PUSH(m, o.values, all->p[k].is);
        for (size_t k = 0; k < c->tracks.n; k++) if (c->tracks.p[k].what == 3) {
            const SlimTrack *t = &c->tracks.p[k];
            slim_at(t, o.times.p[i], one.p);
            for (size_t e = 0; e < t->each; e++) AT(o.values, row + AT(*shape_at, t->of + e)) = one.p[e];
        }
    }
    PUSH(m, kept, o);
    c->tracks = kept;
    return true;
}
/// `shapes_of`: where each node's shapes begin in `shape_at`, which says what each of them is among those of the whole.
static bool clips(Taken *r, const Ids *bone_of, const Ids *shapes_of, const Ids *shape_at) {
    Mem *m = r->m;
    const Tree *all = jot_get(r->doc, "animations");
    static const char *const PATH[4] = {"translation", "rotation", "scale", "weights"};
    for (size_t i = 0; i < many(all) && i < 256; i++) {
        const Tree *of = all->p[i].is, *channels = jot_get(of, "channels"), *samplers = jot_get(of, "samplers");
        SlimClip c = {.name = name_of(m, of, jot_fmt(m, "Clip%zu", i)), .from = FLT_MAX, .to = -FLT_MAX};
        for (size_t k = 0; k < many(channels); k++) {
            const Tree *target = jot_get(channels->p[k].is, "target"), *s = nth(samplers, whole_or(jot_get(channels->p[k].is, "sampler"), UINT64_MAX));
            const uint64_t node = whole_or(jot_get(target, "node"), UINT64_MAX);
            SlimTrack t = {.what = -1, .steps = jot_is(jot_get(s, "interpolation"), "STEP"), .curve = jot_is(jot_get(s, "interpolation"), "CUBICSPLINE")};
            for (int q = 0; q < 4; q++) if (jot_is(jot_get(target, "path"), PATH[q])) t.what = q;
            if (t.what < 0 || node >= bone_of->n) continue;
            size_t times, values;
            Floats is = {0}, one = {0};
            if (!numbers(r, jot_get(s, "input"), 1, 0.f, &times, &is)) return false;
            if (!times) continue;
            for (size_t q = 1; q < times; q++) if (is.p[q] < is.p[q - 1]) return NO(r, "the times of a clip go back");
            if (is.p[0] < -1e6f || is.p[times - 1] > 1e6f) return NO(r, "a clip of it lasts for days");
            t.each = t.what == 1 ? 4 : 3;
            t.of = bone_of->p[node];
            if (t.what == 3) {
                t.of = shapes_of->p[node];
                const uint64_t mesh = whole_or(jot_get(nth(r->nodes, node), "mesh"), UINT64_MAX);
                t.each = many(jot_get(jot_at(jot_get(nth(r->meshes, mesh), "primitives"), 0), "targets"));
            }
            if (t.of == UINT32_MAX || !t.each) continue;
            if (!numbers(r, jot_get(s, "output"), t.what == 3 ? 1 : t.each, 0.f, &values, &one)) return false;
            if (one.n != times * t.each * (t.curve ? 3 : 1)) return NO(r, "a clip has not as many numbers as moments");
            t.times = is;
            t.values = one;
            c.from = leastf(c.from, is.p[0]);
            c.to = mostf(c.to, is.p[times - 1]);
            PUSH(m, c.tracks, t);
        }
        if (!one_face(r, &c, shape_at)) return false;
        if (c.tracks.n) PUSH(m, r->out->clips, c);
    }
    return true;
}

static bool layered(const Taken *r, const Tree *p) {
    const Tree *mat = nth(jot_get(r->doc, "materials"), whole_or(jot_get(p, "material"), UINT64_MAX));
    return jot_get(jot_get(jot_get(mat, "extras"), "relay"), "fur")->kind == JSON_OBJECT;
}
static bool read_all(Taken *r, const char *name) {
    Mem *m = r->m;
    SlimModel *o = r->out;
    const Tree *anims = jot_get(r->doc, "animations"), *mats = jot_get(r->doc, "materials"), *scenes = jot_get(r->doc, "scenes");
    const size_t nodes = many(r->nodes);
    Text by;
    if (nodes > MOST_NODES) return NO(r, "it has more than %d nodes", MOST_NODES);
    if (many(mats) > MOST_MATS) return NO(r, "it has more than %d materials", MOST_MATS);
    o->ours = jot_word(jot_get(jot_get(r->doc, "asset"), "generator"), &by) && jot_starts(by, "relay-art");
    for (size_t i = 0; i < many(mats); i++) r->skin |= jot_is(jot_get(mats->p[i].is, "name"), "Skin");
    for (size_t i = 0; i < many(mats); i++) PUSH(m, o->mats, mat_of(r, mats->p[i].is, jot_fmt(m, "Stuff%zu", i)));
    PUSH(m, o->mats, ((SlimMat){.name = "Plain", .color = {.8f, .8f, .8f, 1.f}, .rough = .7f, .bump = 1.f, .shade = 1.f}));
    // Something that moves hangs on bones, all of it, so that it is one thing to draw.
    bool moves = false;
    for (size_t i = 0; i < nodes; i++) moves |= !jot_none(jot_get(r->nodes->p[i].is, "skin")) && !jot_none(jot_get(r->nodes->p[i].is, "mesh"));
    moves |= many(anims) > 0;
    Ids bone_of = {0}, shapes_of = {0}, shape_at = {0};
    SIZED(m, bone_of, nodes); FILL(bone_of, UINT32_MAX);
    SIZED(m, shapes_of, nodes); FILL(shapes_of, UINT32_MAX);
    Visits open = {0}, order = {0};
    const Tree *roots = jot_get(nth(scenes, whole_or(jot_get(r->doc, "scene"), 0)), "nodes");
    const Xf none = xf_none();
    for (size_t i = many(roots); i--;) PUSH(m, open, ((Visit){(uint32_t)leastf((float)whole_or(roots->p[i].is, MOST_NODES + 1), (float)(MOST_NODES + 1)), UINT32_MAX, none, 0}));
    Flags seen = {0};
    SIZED(m, seen, nodes); FILL(seen, 0);
    while (open.n) {
        Visit v = open.p[--open.n];
        if (v.node >= nodes || seen.p[v.node]) return NO(r, "its nodes are no tree");
        if (v.deep > DEEP) return NO(r, "its nodes are more than %d deep", DEEP);
        seen.p[v.node] = 1;
        const Tree *n = r->nodes->p[v.node].is, *under = jot_get(n, "children");
        SlimBone b = {.name = name_of(m, n, jot_fmt(m, "Node%u", v.node)), .parent = v.bone};
        stood(n, &b);
        const Xf own = slim_placed(b.by, b.turn, b.size);
        v.at = after(&v.at, &own);
        // What only holds a mesh and nothing moves needs no bone.
        const bool holds = !jot_none(jot_get(n, "mesh")), bare = holds && !many(under) && (is_hull(b.name) || !jot_none(jot_get(n, "skin")));
        if (moves && !bare) { PUSH(m, o->bones, b); v.bone = bone_of.p[v.node] = (uint32_t)o->bones.n - 1; }
        PUSH(m, order, v);
        for (size_t i = many(under); i--;) PUSH(m, open, ((Visit){(uint32_t)leastf((float)whole_or(under->p[i].is, MOST_NODES + 1), (float)(MOST_NODES + 1)), v.bone, v.at, v.deep + 1}));
    }
    for (size_t i = 0; i < order.n; i++) {
        const Visit *v = &order.p[i];
        const Tree *n = r->nodes->p[v->node].is, *mesh;
        uint64_t which;
        const char *called = name_of(m, n, name);
        if (!jot_u64(jot_get(n, "mesh"), &which) || (mesh = nth(r->meshes, which))->kind != JSON_OBJECT) continue;
        if (is_hull(called)) { if (!hull(r, called, mesh, &v->at)) return false; continue; }
        const Tree *prims = jot_get(mesh, "primitives"), *skin = nth(r->skins, whole_or(jot_get(n, "skin"), UINT64_MAX)), *names = jot_get(jot_get(mesh, "extras"), "targetNames"), *on = jot_get(n, "weights");
        size_t shapes = 0;
        if (jot_none(on)) on = jot_get(mesh, "weights");
        for (size_t k = 0; k < many(prims); k++) { const size_t q = many(jot_get(prims->p[k].is, "targets")); if (q > shapes) shapes = q; }
        if (shapes + o->morphs.n > 1024) return NO(r, "it has more than 1024 shapes");
        const size_t first = shape_at.n;
        shapes_of.p[v->node] = (uint32_t)first;
        // A smile of the head and one of the teeth are one smile of the whole.
        for (size_t k = 0; k < shapes; k++) {
            Text t;
            const char *called_ = jot_word(jot_at(names, k), &t) ? jot_word_of(m, t) : jot_fmt(m, "Shape%zu", first + k);
            size_t is = 0;
            while (is < o->morphs.n && strcmp(o->morphs.p[is].name, called_)) is++;
            for (size_t q = 0; q < k; q++) if (shape_at.p[first + q] == is) is = o->morphs.n;           // two of one mesh stay two
            if (is == o->morphs.n) PUSH(m, o->morphs, ((SlimMorph){.name = called_, .is = num(jot_at(on, k), 0.f)}));
            PUSH(m, shape_at, (uint32_t)is);
        }
        Ids joints = {0};
        const Tree *hung = jot_get(skin, "joints");
        uint16_t rigid = 0;
        const bool skinned = skin->kind == JSON_OBJECT && many(hung);
        if (skinned) {
            Floats inverse = {0};
            size_t count;
            if (!numbers(r, jot_get(skin, "inverseBindMatrices"), 16, 0.f, &count, &inverse)) return false;
            if (count && count < many(hung)) return NO(r, "a skin of it has fewer matrices than bones");
            for (size_t k = 0; k < many(hung); k++) {
                const uint64_t node = whole_or(hung->p[k].is, UINT64_MAX);
                Xf x = none;
                if (node >= nodes || bone_of.p[node] == UINT32_MAX) return NO(r, "a skin of it hangs on a node that is not in its scene");
                for (size_t a = 0; count && a < 3; a++) for (size_t b = 0; b < 4; b++) x.m[a][b] = (double)inverse.p[k * 16 + b * 4 + a];
                if (o->joints.n >= 65535) return NO(r, "it has too many bones");
                PUSH(m, joints, joint_on(r, bone_of.p[node], &x));
            }
        } else if (moves) {
            if (bone_of.p[v->node] == UINT32_MAX) return NO(r, "a mesh of it names a skin that is none");
            rigid = joint_on(r, bone_of.p[v->node], &none);
        }
        // A coat's dozen layers, thinned as this is, cut through each other: the skin under them is painted with it, and the strips over it stay.
        for (size_t k = 0; k < many(prims); k++) if (whole_or(jot_get(prims->p[k].is, "mode"), 4) == 4 && !(o->ours && layered(r, prims->p[k].is)) && !surface(r, prims->p[k].is, moves ? &none : &v->at, skinned ? &joints : NULL, rigid, shape_at.p + first)) return false;
    }
    if (!o->corners.n) return NO(r, "it has no triangles");
    if (moves && !clips(r, &bone_of, &shapes_of, &shape_at)) return false;
    return true;
}

LIST(uint32_t, Table);
static uint64_t mixed(uint64_t x) { x ^= x >> 31; x *= 0x7fb5d329728ea185u; x ^= x >> 27; x *= 0x81dadef4bc2dd44du; return x ^ x >> 33; }
void slim_met(Mem *m, SlimPoints *points, Ids *corners, SlimMorphs *morphs) {
    Mem own;
    mem_open(&own);
    size_t size = 16;
    while (size < points->n * 2) size *= 2;
    Table slot = {0}, to = {0};
    SIZED(&own, slot, size); FILL(slot, UINT32_MAX);
    SIZED(&own, to, points->n); FILL(to, UINT32_MAX);
    SlimPoints out = {0};
    for (size_t c = 0; c < corners->n; c++) {
        const uint32_t v = corners->p[c];
        if (AT(to, v) == UINT32_MAX) {
            const SlimPoint *p = &AT(*points, v);
            uint32_t w[sizeof *p / 4];
            uint64_t h = 0;
            memcpy(w, p, sizeof w);
            for (size_t i = 0; i < sizeof w / sizeof *w; i++) h = mixed(h + w[i] + i);
            size_t at = (size_t)h & (size - 1);
            while (AT(slot, at) != UINT32_MAX && memcmp(&AT(out, slot.p[at]), p, sizeof *p)) at = (at + 1) & (size - 1);
            if (slot.p[at] == UINT32_MAX) { slot.p[at] = (uint32_t)out.n; PUSH(m, out, *p); }
            to.p[v] = slot.p[at];
        }
        corners->p[c] = to.p[v];
    }
    Flags told = {0};
    SIZED(&own, told, out.n);
    for (size_t i = 0; i < morphs->n; i++) {
        SlimMorph *s = &morphs->p[i];
        Ids at = {0};
        V3s by = {0};
        FILL(told, 0);
        for (size_t k = 0; k < s->at.n; k++) { const uint32_t v = AT(to, s->at.p[k]); if (v == UINT32_MAX || AT(told, v)) continue; told.p[v] = 1; PUSH(m, at, v); PUSH(m, by, AT(s->by, k)); }
        s->at = at;
        s->by = by;
    }
    *points = out;
    mem_close(&own);
}

const char *slim_model(Mem *m, const char *name, const uint8_t *file, size_t n, SlimModel *out) {
    JsonWrong w;
    if (n < 20 || memcmp(file, "glTF", 4) || slim_u32(file + 4) != 2 || slim_u32(file + 16) != 0x4E4F534A) return "it is no .glb";
    const size_t text = slim_u32(file + 12);
    if (text > n - 20) return "it is cut short";
    Taken r = {.m = m, .out = out};
    *out = (SlimModel){.name = name};
    if (!(r.doc = jot_read(m, (Text){(const char *)file + 20, text}, &w)) || r.doc->kind != JSON_OBJECT) return "its JSON cannot be read";
    if (text + 28 <= n) { r.bin = file + 28 + text; r.bin_n = slim_u32(file + 20 + text); if (r.bin_n > n - 28 - text) return "it is cut short"; }
    r.nodes = jot_get(r.doc, "nodes"); r.meshes = jot_get(r.doc, "meshes"); r.accessors = jot_get(r.doc, "accessors"); r.views = jot_get(r.doc, "bufferViews"); r.skins = jot_get(r.doc, "skins");
    if (!read_all(&r, name)) return r.why;
    slim_met(m, &out->points, &out->corners, &out->morphs);
    return NULL;
}
