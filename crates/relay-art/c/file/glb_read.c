#include "file/glb.h"
#include "file/png.h"
#include <math.h>
#include <stdio.h>

enum { MAX_FACES = 1000000, MAX_CORNERS = 3 * MAX_FACES, SIDE = 1024, NESTED = 64, MAX_CLIPS = 64, MAX_KEYS = 40000000, MAX_PARTS = 1000000, MAX_BONES = UINT16_MAX, MAX_PIECES = UINT16_MAX / 2 };
static const uint64_t MAX_READ = 1000000000;
static const float FAR_UV = 1e6f;
static const Rgba PLAIN = {{0xC9, 0xCD, 0xD3, 255}};
static const V3 ZERO = {{0}};
static const Place3 HERE = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}, {{0.f, 0.f, 0.f}}};

// ---- numbers

static V3 add(V3 a, V3 b) { return (V3){{a.v[0] + b.v[0], a.v[1] + b.v[1], a.v[2] + b.v[2]}}; }
static V3 sub(V3 a, V3 b) { return (V3){{a.v[0] - b.v[0], a.v[1] - b.v[1], a.v[2] - b.v[2]}}; }
static V3 mul(V3 a, float by) { return (V3){{a.v[0] * by, a.v[1] * by, a.v[2] * by}}; }
static float dot(V3 a, V3 b) { return a.v[0] * b.v[0] + a.v[1] * b.v[1] + a.v[2] * b.v[2]; }
static V3 cross(V3 a, V3 b) { return (V3){{a.v[1] * b.v[2] - a.v[2] * b.v[1], a.v[2] * b.v[0] - a.v[0] * b.v[2], a.v[0] * b.v[1] - a.v[1] * b.v[0]}}; }
static V3 to(const Place3 *p, V3 v) { return add(add(mul(p->x, v.v[0]), mul(p->y, v.v[1])), mul(p->z, v.v[2])); }
static V3 point(const Place3 *p, V3 v) { return add(to(p, v), p->by); }
/// `a` done to what `b` did.
static Place3 after(const Place3 *a, const Place3 *b) { return (Place3){to(a, b->x), to(a, b->y), to(a, b->z), point(a, b->by)}; }
/// What the directions of its faces are turned by; and whether they are turned inside out.
static Place3 facing(const Place3 *p, bool *out) {
    *out = dot(p->x, cross(p->y, p->z)) < 0.f;
    float by = *out ? -1.f : 1.f;
    return (Place3){mul(cross(p->y, p->z), by), mul(cross(p->z, p->x), by), mul(cross(p->x, p->y), by), ZERO};
}
static bool finite3(V3 a) { return isfinite(a.v[0]) && isfinite(a.v[1]) && isfinite(a.v[2]); }

/// A number as a whole one, the nearest there is: C says nothing of a cast that does not fit.
static int16_t to_i16(float x) { return x != x ? 0 : x <= -32768.f ? INT16_MIN : x >= 32767.f ? INT16_MAX : (int16_t)x; }
static uint32_t to_u32(float x) { return !(x > 0.f) ? 0 : x >= 4294967296.f ? UINT32_MAX : (uint32_t)x; }
static uint16_t to_u16(float x) { return !(x > 0.f) ? 0 : x >= 65535.f ? UINT16_MAX : (uint16_t)x; }

static Way way(V3 a) {
    float l = sqrtf(dot(a, a));
    V3 u = l > 1e-20f ? mul(a, 1.f / l) : (V3){{0.f, 1.f, 0.f}};
    return (Way){{to_i16(u.v[0] * 32767.f), to_i16(u.v[1] * 32767.f), to_i16(u.v[2] * 32767.f)}};
}
static V3 of_way(Way a) { return (V3){{a.v[0], a.v[1], a.v[2]}}; }

static uint8_t to_srgb(float n) {
    n = n < 0.f ? 0.f : n > 1.f ? 1.f : n;
    float x = (n <= 0.0031308f ? n * 12.92f : 1.055f * powf(n, 1.f / 2.4f) - 0.055f) * 255.f + 0.5f;
    return x > 0.f ? x < 255.f ? (uint8_t)x : 255 : 0;
}

// ---- what is said in the JSON

/// A picture's bytes, and what came of them.
typedef struct { const uint8_t *p; size_t n; uint32_t known; } Shown;
LIST(Shown, Showns);
typedef struct {
    Mem *m;
    Room room;
    Glb *out;
    const uint8_t *bin;
    size_t n_bin;
    Decode decode;
    bool bare;
    uint32_t *picture;       // of each image: its texture and 1, 0 if not read yet, or NONE16 and 1
    Showns shown;            // those looked at, each once however many images say it
    size_t n_nodes, n_images, parts;
    bool *walked;            // of each node: a node is in one place of the tree
    uint64_t read;           // numbers, in all
    // What the mesh being read hangs on: a node's bone, and a skin.
    uint32_t bone;
    bool skinned;
    uint64_t skin;
    Wrong *w;
} In;

static bool some(const Json *j, float *to, size_t n) {
    if (j->kind != JSON_LIST || j->n < n) return false;
    float all[16];
    for (size_t i = 0; i < n; i++) { double d; if (!json_f64(&j->list[i], &d)) return false; all[i] = (float)d; }
    memcpy(to, all, n * sizeof *to);
    return true;
}
static V3 three(const Json *j, float other) { V3 a = {{other, other, other}}; some(j, a.v, 3); return a; }
static void turn_of(const Json *node, float q[4]) { q[0] = q[1] = q[2] = 0.f; q[3] = 1.f; some(json_get(node, "rotation"), q, 4); }
static Place3 of_16(const float *m) { return (Place3){{{m[0], m[1], m[2]}}, {{m[4], m[5], m[6]}}, {{m[8], m[9], m[10]}}, {{m[12], m[13], m[14]}}}; }

/// Moved, turned and scaled.
static Place3 stand(V3 by, const float q[4], V3 size) {
    float x = q[0], y = q[1], z = q[2], w = q[3], sx = size.v[0], sy = size.v[1], sz = size.v[2];
    return (Place3){
        {{(1.f - 2.f * (y * y + z * z)) * sx, 2.f * (x * y + z * w) * sx, 2.f * (x * z - y * w) * sx}},
        {{2.f * (x * y - z * w) * sy, (1.f - 2.f * (x * x + z * z)) * sy, 2.f * (y * z + x * w) * sy}},
        {{2.f * (x * z + y * w) * sz, 2.f * (y * z - x * w) * sz, (1.f - 2.f * (x * x + y * y)) * sz}},
        by};
}
static Place3 local(const Json *node) {
    float m[16], q[4];
    if (some(json_get(node, "matrix"), m, 16)) return of_16(m);
    turn_of(node, q);
    return stand(three(json_get(node, "translation"), 0.f), q, three(json_get(node, "scale"), 1.f));
}

static bool too_many(size_t faces, Wrong *w) {
    return faces <= MAX_FACES || file_wrong(w, "the file has more than %d triangles; export it with fewer (Blender's Decimate, or a level of detail)", MAX_FACES);
}

/// A name as Rust's `{:?}` says one, for all that can be typed.
static const char *said(In *in, Name name) {
    Bytes b = {0};
    // 200 bytes at most, and no half letter: it goes into an answer.
    const size_t n = name.n > 200 ? utf8_good((const uint8_t *)name.p, 200) : name.n;
    PUSH(in->m, b, '"');
    for (size_t i = 0; i < n; i++) {
        uint8_t c = (uint8_t)name.p[i];
        const char *is = c == '"' ? "\\\"" : c == '\\' ? "\\\\" : c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : c == 0 ? "\\0" : NULL;
        char hex[8];
        if (!is && (c < 32 || c == 127)) { snprintf(hex, sizeof hex, "\\u{%x}", c); is = hex; }
        if (is) bytes_put(in->m, &b, is, strlen(is)); else PUSH(in->m, b, c);
    }
    PUSH(in->m, b, '"');
    PUSH(in->m, b, 0);
    return (const char *)b.p;
}
/// Its name, or what it is and its number.
static Name name_of(In *in, const Json *thing, const char *what, size_t at) {
    const Json *j = json_get(thing, "name");
    char t[40];
    int n = snprintf(t, sizeof t, "%s %zu", what, at + 1);
    bool has = j->kind == JSON_TEXT;
    Name out = {NULL, has ? j->n : (size_t)n};
    char *keep = file_room(in->m, &in->room, out.n + 1);
    if (out.n) memcpy(keep, has ? j->text : t, out.n);
    out.p = keep;
    return out;
}

/// A view's bytes, and how far apart what it holds stands.
typedef struct { const uint8_t *p; size_t n; uint64_t apart; } View;
static bool view(const In *in, const Json *at, View *out) {
    uint64_t i, n;
    if (!json_u64(at, &i)) return false;
    const Json *v = json_at(json_get(&in->out->json, "bufferViews"), i);
    uint64_t from = json_u64_or(json_get(v, "byteOffset"), 0);
    // Any but the first buffer is in another file.
    if (json_u64_or(json_get(v, "buffer"), 0) || !json_u64(json_get(v, "byteLength"), &n) || from > in->n_bin || n > in->n_bin - from) return false;
    *out = (View){in->bin + from, n, json_u64_or(json_get(v, "byteStride"), 0)};
    return true;
}

/// An accessor's numbers in a row; `is` false when nothing names one. `each`: how many one of its things is, 0 for as many as it
/// says. They live in `m`.
typedef struct { float *p; size_t n; bool is; } Numbers;
static size_t wide_of(uint64_t kind) { return kind == 5120 || kind == 5121 ? 1 : kind == 5122 || kind == 5123 ? 2 : kind == 5125 || kind == 5126 ? 4 : 0; }
static float number(const uint8_t *q, uint64_t kind, float by) {
    int16_t s;
    uint16_t u;
    uint32_t x;
    float f;
    switch (kind) {
        case 5120: return (float)(int8_t)*q / by;
        case 5121: return (float)*q / by;
        case 5122: memcpy(&s, q, 2); return (float)s / by;
        case 5123: memcpy(&u, q, 2); return (float)u / by;
        case 5125: memcpy(&x, q, 4); return (float)x;
        default: memcpy(&f, q, 4); return f;
    }
}
/// Those an accessor says otherwise than its view, or than nothing (sparse).
static bool changed(In *in, const Json *few, uint64_t kind, float by, size_t count, size_t has, float *to) {
    const Json *at = json_get(few, "indices"), *is = json_get(few, "values");
    const uint64_t n = json_u64_or(json_get(few, "count"), 0), how = json_u64_or(json_get(at, "componentType"), 0), a = json_u64_or(json_get(at, "byteOffset"), 0), b = json_u64_or(json_get(is, "byteOffset"), 0);
    const size_t w = wide_of(how), wide = wide_of(kind);
    View where, what;
    if (!w || how == 5126 || n > count) return file_wrong(in->w, "the .glb changes corners in a way it should not");
    if (!view(in, json_get(at, "bufferView"), &where) || !view(in, json_get(is, "bufferView"), &what) || a > where.n || n > (where.n - a) / w || b > what.n || n > (what.n - b) / (wide * has)) return file_wrong(in->w, "the .glb is cut short");
    for (size_t i = 0; i < n; i++) {
        const uint8_t *q = where.p + a + i * w;
        size_t k = q[0];
        if (w > 1) k |= (size_t)q[1] << 8;
        if (w > 2) k |= (size_t)q[2] << 16 | (size_t)q[3] << 24;
        if (k >= count) return file_wrong(in->w, "the .glb changes corners it does not have");
        for (size_t j = 0; j < has; j++) to[k * has + j] = number(what.p + b + (i * has + j) * wide, kind, by);
    }
    return true;
}
static bool numbers(In *in, Mem *m, const Json *at, size_t each, Numbers *out) {
    *out = (Numbers){0};
    uint64_t a;
    if (!json_u64(at, &a)) return true;
    const Json *j = json_at(json_get(&in->out->json, "accessors"), a), *type = json_get(j, "type"), *held = json_get(j, "bufferView");
    size_t has = json_is(type, "SCALAR") ? 1 : json_is(type, "VEC2") ? 2 : json_is(type, "VEC3") ? 3 : json_is(type, "VEC4") ? 4 : json_is(type, "MAT4") ? 16 : 0;
    uint64_t count = json_u64_or(json_get(j, "count"), 0), kind = json_u64_or(json_get(j, "componentType"), 0), v;
    if (!has || (each && each != has)) return file_wrong(in->w, "the .glb says its corners in a way it should not");
    if (count > MAX_CORNERS) return too_many(count, in->w);
    size_t n = count * has;
    if (n > MAX_CORNERS * 4) return file_wrong(in->w, "the .glb holds more numbers in one place than are read");
    in->read += n;
    if (in->read > MAX_READ) return file_wrong(in->w, "the .glb says the same numbers over and over: more than are read");
    LIST(float, List);
    List l = {0};
    out->is = true;
    out->n = n;
    const Json *few = json_get(j, "sparse");
    size_t wide = wide_of(kind);
    bool whole = json_get(j, "normalized")->kind == JSON_TRUE;
    const float by = !whole ? 1.f : kind == 5120 ? 127.f : kind == 5121 ? 255.f : kind == 5122 ? 32767.f : kind == 5123 ? 65535.f : 1.f;
    if (!json_u64(held, &v)) {
        SIZED(m, l, n);
        out->p = l.p;
        if (few->kind != JSON_OBJECT) return true;
        if (n) memset(l.p, 0, n * sizeof *l.p);
        return wide ? changed(in, few, kind, by, count, has, l.p) : file_wrong(in->w, "the .glb has numbers of an unknown kind");
    }
    if (!wide) return file_wrong(in->w, "the .glb has numbers of an unknown kind");
    View b;
    uint64_t skip = json_u64_or(json_get(j, "byteOffset"), 0), last;
    if (!view(in, held, &b) || skip > b.n) return file_wrong(in->w, "the .glb is cut short");
    uint64_t apart = b.apart ? b.apart : wide * has;
    const uint8_t *p = b.p + skip;
    if (count && (__builtin_mul_overflow(count - 1, apart, &last) || __builtin_add_overflow(last, wide * has, &last) || last > b.n - skip)) return file_wrong(in->w, "the .glb is cut short");
    SIZED(m, l, n);
    float *o = l.p;
    out->p = o;
    if (kind == 5126 && apart == 4 * has) { if (n) memcpy(o, p, n * 4); }
    else for (size_t i = 0; i < count; i++) for (size_t k = 0; k < has; k++) *o++ = number(p + i * apart + k * wide, kind, by);
    return few->kind != JSON_OBJECT || changed(in, few, kind, by, count, has, out->p);
}

// ---- pictures

static bool halves(Mem *m, uint32_t wide, uint32_t high, const Bytes *rgba, Texture *out) {
    size_t w = wide, h = high;
    if (!w || !h || rgba->n / 4 / w < h) return false;
    const Rgba *from = (const Rgba *)(const void *)rgba->p;
    *out = (Texture){0};
    bool kept = false;
    for (;;) {
        // The first is let go once it is wider than a model is ever looked at.
        if (w <= SIDE && h <= SIDE) {
            if (!kept) { Rgbas own = {0}; SIZED(m, own, w * h); memcpy(own.p, from, w * h * sizeof *from); from = own.p; kept = true; }
            out->level[out->n++] = (Level){w, h, from};
        }
        if (w == 1 && h == 1) return true;
        size_t nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
        Rgbas half = {0};
        SIZED(m, half, nw * nh);
        for (size_t y = 0; y < nh; y++) {
            const Rgba *up = from + 2 * y * w, *low = from + (2 * y + 1 < h ? 2 * y + 1 : h - 1) * w;
            for (size_t x = 0; x < nw; x++) {
                size_t a = 2 * x, b = a + 1 < w ? a + 1 : w - 1;
                for (int k = 0; k < 4; k++) half.p[y * nw + x].v[k] = (uint8_t)((up[a].v[k] + up[b].v[k] + low[a].v[k] + low[b].v[k]) / 4);
            }
        }
        from = half.p;
        w = nw;
        h = nh;
    }
}

/// The texture of the file, read the first time it is asked for: its number, or NONE16.
static uint32_t texture(In *in, uint64_t at) {
    const Json *t = json_at(json_get(&in->out->json, "textures"), at);
    uint64_t image;
    if (!json_u64(json_get(t, "source"), &image) && !json_u64(json_get(json_get(json_get(t, "extensions"), "EXT_texture_webp"), "source"), &image)) return NONE16;
    if (image >= in->n_images) return NONE16;
    uint32_t *known = &in->picture[image];
    if (*known) return *known - 1;
    *known = NONE16 + 1;
    View v;
    if (!view(in, json_get(json_at(json_get(&in->out->json, "images"), image), "bufferView"), &v)) return NONE16;
    for (size_t i = 0; i < in->shown.n; i++) { const Shown *s = &in->shown.p[i]; if (s->p == v.p && s->n == v.n) { *known = s->known; return *known - 1; } }
    Mem own;
    mem_open(&own);
    uint32_t wide = 0, high = 0;
    Bytes px = {0};
    Texture made;
    if (in->out->textures.n < NONE16 && in->decode.read && in->decode.read(in->decode.of, &own, v.p, v.n, &wide, &high, &px) && halves(in->m, wide, high, &px, &made)) {
        *known = (uint32_t)in->out->textures.n + 1;
        PUSH(in->m, in->out->textures, made);
    }
    mem_close(&own);
    PUSH(in->m, in->shown, ((Shown){v.p, v.n, *known}));
    return *known - 1;
}

static bool png(void *of, Mem *m, const uint8_t *p, size_t n, uint32_t *wide, uint32_t *high, Bytes *rgba) {
    (void)of;
    Png out;
    Wrong w;
    if (!png_rgba(m, p, n, &out, &w)) return false;
    *wide = out.wide;
    *high = out.high;
    *rgba = out.px;
    return true;
}
const Decode DECODE_PNG = {png, NULL};

// ---- surfaces

/// What the surface just read hangs on: the joints of its skin, or the node it is in.
static bool hang(In *in, Mem *own, const Json *with, const Numbers *points, const Way *ways) {
    Rig *r = &in->out->rig;
    size_t count = points->n / 3, sets = 0;
    typedef struct { uint16_t joint; float much; } Pull;
    typedef struct { Pull of[8]; } Eight;
    LIST(Eight, Pulls);
    Pulls pulls = {0};
    for (; in->skinned && sets < 2; sets++) {
        Numbers j, much;
        if (!numbers(in, own, json_get(with, sets ? "JOINTS_1" : "JOINTS_0"), 4, &j) || !numbers(in, own, json_get(with, sets ? "WEIGHTS_1" : "WEIGHTS_0"), 4, &much)) return false;
        if (!j.is || !much.is) break;
        if (j.n != count * 4 || much.n != count * 4) return file_wrong(in->w, "the .glb's skin does not say what moves each corner");
        SIZED(own, pulls, count);
        for (size_t i = 0; i < count; i++) for (size_t k = 0; k < 4; k++) pulls.p[i].of[sets * 4 + k] = (Pull){to_u16(j.p[i * 4 + k]), much.p[i * 4 + k] > 0.f ? much.p[i * 4 + k] : 0.f};
    }
    size_t from = r->at.n;
    SIZED(in->m, r->at, from + count);
    SIZED(in->m, r->facing, from + count);
    if (count) { memcpy(r->at.p + from, points->p, count * sizeof(V3)); memcpy(r->facing.p + from, ways, count * sizeof(Way)); }
    Run run = {.of = (uint16_t)in->bone, .end = r->at.n};
    if (sets && count) {
        run = (Run){.skinned = true, .of = (uint16_t)in->skin, .first = r->joints.n, .end = r->at.n};
        for (size_t i = 0; i < count; i++) {
            Pull *p = pulls.p[i].of;
            // The four that pull it most, in the order they are said where they are equal; what little the others do is theirs.
            for (int a = 1; a < 8; a++) {
                Pull one = p[a];
                int b = a;
                for (; b && p[b - 1].much < one.much; b--) p[b] = p[b - 1];
                p[b] = one;
            }
            float all = p[0].much + p[1].much + p[2].much + p[3].much;
            Joints j;
            Weights w = {{1.f, 0.f, 0.f, 0.f}};
            for (int k = 0; k < 4; k++) { j.v[k] = p[k].joint; if (all > 0.f) w.v[k] = p[k].much / all; }
            PUSH(in->m, r->joints, j);
            PUSH(in->m, r->weights, w);
        }
    }
    PUSH(in->m, r->runs, run);
    return true;
}

static bool part_in(In *in, Mem *own, const Json *part, uint64_t mode, Name name, size_t mesh, size_t surface, const Place3 *place) {
    Glb *out = in->out;
    const Json *with = json_get(part, "attributes"), *json = &out->json;
    uint64_t at_say, held;
    uint64_t corners = json_u64(json_get(with, "POSITION"), &at_say) ? json_u64_or(json_get(json_at(json_get(json, "accessors"), at_say), "count"), 0) : 0;
    if (corners > MAX_CORNERS || out->at.n + corners > MAX_CORNERS) return file_wrong(in->w, "the file has more than %d corners; export it with fewer (Blender's Decimate, or a level of detail)", MAX_CORNERS);
    Numbers points, order, given, uv = {0}, shades;
    if (!numbers(in, own, json_get(with, "POSITION"), 3, &points)) return false;
    if (!points.is) return true;
    if (!numbers(in, own, json_get(part, "indices"), 1, &order)) return false;
    size_t count = points.n / 3, n = order.is ? order.n : count;
    LIST(uint32_t, Order);
    Order o = {0};
    SIZED(own, o, n);
    bool good = true;
    for (size_t i = 0; i < n; i++) { o.p[i] = order.is ? to_u32(order.p[i]) : (uint32_t)i; good &= o.p[i] < count; }
    for (size_t i = 0; i < points.n; i++) good &= isfinite(points.p[i]) != 0;
    if (!good) return file_wrong(in->w, "the .glb's mesh %s points at corners it does not have", said(in, name));

    size_t from = out->at.n, first = out->faces.n, many = mode == 4 ? n / 3 : n > 2 ? n - 2 : 0;
    if (!too_many(first + many, in->w)) return false;
    // The faces, for now of this surface's own corners.
    SIZED(in->m, out->faces, first + many);
    Face3 *faces = out->faces.p + first;
    const uint32_t *i = o.p;
    if (mode == 4 && many) memcpy(faces, i, many * sizeof *faces);
    else if (mode == 5) for (size_t k = 0; k < many; k++) faces[k] = k % 2 ? (Face3){{i[k + 1], i[k], i[k + 2]}} : (Face3){{i[k], i[k + 1], i[k + 2]}};
    else if (mode == 6) for (size_t k = 0; k < many; k++) faces[k] = (Face3){{i[0], i[k + 1], i[k + 2]}};
    bool inside_out;
    Place3 turn = facing(place, &inside_out);
    SIZED(in->m, out->at, from + count);
    V3 *at = out->at.p + from;
    const V3 *own_at = (const V3 *)(const void *)points.p;
    for (size_t k = 0; k < count; k++) { at[k] = point(place, own_at[k]); good &= finite3(at[k]); }
    // Its nodes may move it past what 32 bits hold: such a corner has no place in any picture.
    if (!good) return file_wrong(in->w, "the .glb's nodes put its mesh %s further off than a number holds", said(in, name));
    if (inside_out) for (size_t k = 0; k < many; k++) { uint32_t two = faces[k].v[1]; faces[k].v[1] = faces[k].v[2]; faces[k].v[2] = two; }

    if (!numbers(in, own, json_get(with, "NORMAL"), 3, &given)) return false;
    if (given.n != points.n) given.is = false;
    const V3 *normal = (const V3 *)(const void *)given.p;
    SIZED(in->m, out->facing, from + count);
    Way *ways = out->facing.p + from;
    if (given.is) for (size_t k = 0; k < count; k++) ways[k] = way(point(&turn, normal[k]));
    else {
        V3s sum = {0};
        SIZED(own, sum, count);
        for (size_t f = 0; f < many; f++) {
            const uint32_t *v = faces[f].v;
            V3 flat = cross(sub(at[v[1]], at[v[0]]), sub(at[v[2]], at[v[0]]));
            for (int k = 0; k < 3; k++) sum.p[v[k]] = add(sum.p[v[k]], flat);
        }
        for (size_t k = 0; k < count; k++) ways[k] = way(sum.p[k]);
    }
    if (out->rig.is) {
        // As the file has them; with none said, turned back from what they are in place.
        Ways mine = {0};
        SIZED(own, mine, count);
        for (size_t k = 0; k < count; k++) {
            if (given.is) { mine.p[k] = way(normal[k]); continue; }
            V3 v = of_way(ways[k]);
            mine.p[k] = way((V3){{dot(place->x, v), dot(place->y, v), dot(place->z, v)}});
        }
        if (!hang(in, own, with, &points, mine.p)) return false;
    }

    static const Json none = {0};
    const Json *material = json_u64(json_get(part, "material"), &held) ? json_at(json_get(json, "materials"), held) : &none;
    // Older exports say a surface's colour and picture under this name.
    const Json *gloss = json_get(json_get(material, "extensions"), "KHR_materials_pbrSpecularGlossiness"), *look = json_get(material, "pbrMetallicRoughness");
    float base[4] = {1.f, 1.f, 1.f, 1.f};
    if (!some(json_get(look, "baseColorFactor"), base, 4)) some(json_get(gloss, "diffuseFactor"), base, 4);
    const Json *picture = json_get(look, "baseColorTexture");
    if (picture->kind != JSON_OBJECT) picture = json_get(gloss, "diffuseTexture");
    uint32_t tex = json_u64(json_get(picture, "index"), &held) && !in->bare ? texture(in, held) : NONE16;
    const Json *moved = json_get(json_get(picture, "extensions"), "KHR_texture_transform");
    uint64_t set = json_u64_or(json_get(moved, "texCoord"), json_u64_or(json_get(picture, "texCoord"), 0));
    char key[40];
    snprintf(key, sizeof key, "TEXCOORD_%llu", (unsigned long long)set);
    if (tex != NONE16 && !numbers(in, own, json_get(with, key), 2, &uv)) return false;
    if (!uv.is || uv.n != count * 2) { uv.is = false; tex = NONE16; }
    if (!numbers(in, own, json_get(with, "COLOR_0"), 0, &shades)) return false;
    if (shades.n != count * 3 && shades.n != count * 4) shades.is = false;
    size_t wide = shades.is && count ? shades.n / count : 0;

    SIZED(in->m, out->color, from + count);
    Rgba *color = out->color.p + from, flat = {{to_srgb(base[0]), to_srgb(base[1]), to_srgb(base[2]), 255}};
    if (material->kind == JSON_NULL) flat = PLAIN;
    for (size_t k = 0; k < count; k++) {
        const float *c = shades.p + k * wide;
        color[k] = shades.is ? (Rgba){{to_srgb(base[0] * c[0]), to_srgb(base[1] * c[1]), to_srgb(base[2] * c[2]), 255}} : flat;
    }
    if (uv.is) {
        float scale[2] = {1.f, 1.f}, by[2] = {0.f, 0.f};
        some(json_get(moved, "scale"), scale, 2);
        some(json_get(moved, "offset"), by, 2);
        size_t had = out->uv.n;
        SIZED(in->m, out->uv, from + count);
        if (from > had) memset(out->uv.p + had, 0, (from - had) * sizeof(Uv));
        for (size_t k = 0; k < count; k++) {
            float u = uv.p[k * 2] * scale[0] + by[0], v = uv.p[k * 2 + 1] * scale[1] + by[1];
            // Past a million repeats a coordinate is no place on the picture: it is read as none.
            out->uv.p[from + k] = fabsf(u) <= FAR_UV && fabsf(v) <= FAR_UV ? (Uv){{u, v}} : (Uv){{0.f, 0.f}};
        }
    }
    for (size_t f = 0; f < many; f++) for (int k = 0; k < 3; k++) faces[f].v[k] += (uint32_t)from;
    if (out->pieces.n < MAX_PIECES) PUSH(in->m, out->pieces, (GlbPiece){name, json_get(material, "doubleSided")->kind == JSON_TRUE, tex, out->faces.n, mesh, surface, from});
    else AT(out->pieces, out->pieces.n - 1).until = out->faces.n;
    return true;
}

static bool mesh(In *in, uint64_t at, const Place3 *place) {
    const Json *j = json_at(json_get(&in->out->json, "meshes"), at), *parts = json_get(j, "primitives");
    if (parts->kind != JSON_LIST) return true;
    Name name = name_of(in, j, "mesh", at);
    for (size_t i = 0; i < parts->n; i++) {
        const Json *part = &parts->list[i];
        uint64_t mode = json_u64_or(json_get(part, "mode"), 4);
        if (++in->parts > MAX_PARTS) return file_wrong(in->w, "the file has more than %d surfaces", MAX_PARTS);
        if (mode < 4 || mode > 6) continue;
        // What a surface is read by goes as soon as it is read.
        Mem own;
        mem_open(&own);
        bool good = part_in(in, &own, part, mode, name, at, i, place);
        mem_close(&own);
        if (!good) return false;
    }
    return true;
}

// ---- the tree, the skins and the clips

static bool node(In *in, uint64_t at, const Place3 *within, uint32_t parent, unsigned deep) {
    Glb *out = in->out;
    const Json *j = json_at(json_get(&out->json, "nodes"), at);
    Rig *r = &out->rig;
    if (j->kind == JSON_NULL || deep > (r->is ? NESTED * 4 : NESTED)) return true;
    // Reached again, a node is a loop or a child of two: followed, either is without end.
    if (in->walked[at]) return file_wrong(in->w, "the .glb has a node that hangs on itself, or on two others");
    in->walked[at] = true;
    Place3 own = local(j), place = after(within, &own);
    uint32_t here = NONE16;
    uint64_t of;
    if (r->is) {
        if (r->bones.n >= MAX_BONES) return file_wrong(in->w, "the .glb has more bones than it can");
        here = (uint32_t)r->bones.n;
        Bone b = {.parent = parent, .by = three(json_get(j, "translation"), 0.f), .size = three(json_get(j, "scale"), 1.f), .is_fixed = json_get(j, "matrix")->kind == JSON_LIST, .fixed = own};
        turn_of(j, b.turn);
        PUSH(in->m, r->bones, b);
        out->bone_of[at] = here;
        in->bone = here;
        in->skinned = json_u64(json_get(j, "skin"), &in->skin);
        if (in->skinned && in->skin >= UINT16_MAX) return file_wrong(in->w, "the .glb's mesh hangs on a skin it does not have");
    }
    if (json_u64(json_get(j, "mesh"), &of) && !mesh(in, of, &place)) return false;
    const Json *children = json_get(j, "children");
    if (children->kind == JSON_LIST) for (size_t i = 0; i < children->n; i++) if (json_u64(&children->list[i], &of) && !node(in, of, &place, here, deep + 1)) return false;
    return true;
}

static bool skins(In *in) {
    Rig *r = &in->out->rig;
    const Json *all = json_get(&in->out->json, "skins");
    size_t n = all->kind == JSON_LIST ? all->n : 0;
    // The highest joint the corners of each skin ask for, and 1.
    LIST(uint32_t, Asked);
    Asked asked = {0};
    SIZED(in->m, asked, n);
    size_t start = 0, lost = 0;
    for (size_t i = 0; i < r->runs.n; i++) {
        Run run = r->runs.p[i];
        size_t many = run.end - start;
        start = run.end;
        if (!run.skinned) continue;
        if (run.of >= n) { lost++; continue; }
        uint32_t *a = &AT(asked, run.of);
        for (size_t c = 0; c < many; c++) for (int k = 0; k < 4; k++) { uint32_t j = AT(r->joints, run.first + c).v[k] + 1u; if (j > *a) *a = j; }
    }
    for (size_t s = 0; s < n; s++) {
        const Json *list = json_get(&all->list[s], "joints");
        Skin k = {0};
        size_t cap = 0;
        uint64_t of;
        if (list->kind == JSON_LIST) for (size_t i = 0; i < list->n; i++) {
            if (!json_u64(&list->list[i], &of)) continue;
            if (of >= in->n_nodes || in->out->bone_of[of] == NONE16) return file_wrong(in->w, "the .glb's skin hangs on a bone its scene does not have");
            if (k.n == cap) k.joint = mem_grow(in->m, k.joint, &cap, k.n + 1, sizeof *k.joint);
            k.joint[k.n++] = (uint16_t)in->out->bone_of[of];
        }
        cap = 0;
        k.inverse = mem_grow(in->m, NULL, &cap, k.n, sizeof *k.inverse);
        Mem own;
        mem_open(&own);
        Numbers m;
        bool good = numbers(in, &own, json_get(&all->list[s], "inverseBindMatrices"), 16, &m);
        if (good && m.is && m.n != k.n * 16) good = file_wrong(in->w, "the .glb's skin does not say where each of its bones was");
        for (size_t i = 0; good && i < k.n; i++) k.inverse[i] = m.is ? of_16(m.p + i * 16) : HERE;
        mem_close(&own);
        if (!good) return false;
        if (AT(asked, s) > k.n) return file_wrong(in->w, "the .glb's skin hangs on a bone it does not have");
        PUSH(in->m, r->skins, k);
    }
    return !lost || file_wrong(in->w, "the .glb's mesh hangs on a skin it does not have");
}

static bool clips(In *in) {
    Rig *r = &in->out->rig;
    const Json *all = json_get(&in->out->json, "animations");
    size_t keys = 0;
    for (size_t c = 0; all->kind == JSON_LIST && c < all->n && c < MAX_CLIPS; c++) {
        const Json *j = &all->list[c], *channels = json_get(j, "channels");
        Clip clip = {.name = name_of(in, j, "clip", c)};
        for (size_t i = 0; channels->kind == JSON_LIST && i < channels->n; i++) {
            const Json *channel = &channels->list[i], *target = json_get(channel, "target"), *path = json_get(target, "path");
            Track t = {0};
            uint64_t of;
            if (json_is(path, "translation")) t.moves = MOVES_BY;
            else if (json_is(path, "rotation")) t.moves = MOVES_TURN;
            else if (json_is(path, "scale")) t.moves = MOVES_SIZE;
            else continue;
            if (!json_u64(json_get(target, "node"), &of) || of >= in->n_nodes || in->out->bone_of[of] == NONE16) continue;
            t.bone = (uint16_t)in->out->bone_of[of];
            const Json *how = json_at(json_get(j, "samplers"), json_u64_or(json_get(channel, "sampler"), 0)), *go = json_get(how, "interpolation");
            t.between = json_is(go, "STEP") ? GO_STEP : json_is(go, "CUBICSPLINE") ? GO_CURVE : GO_LINE;
            size_t wide = t.moves == MOVES_TURN ? 4 : 3, each = t.between == GO_CURVE ? wide * 3 : wide;
            Numbers times, values;
            if (!numbers(in, in->m, json_get(how, "input"), 1, &times) || !numbers(in, in->m, json_get(how, "output"), wide, &values)) return false;
            if (!times.is || !values.is) continue;
            bool good = times.n && values.n == times.n * each;
            for (size_t k = 0; good && k < times.n; k++) good = isfinite(times.p[k]) && (!k || times.p[k] >= times.p[k - 1]);
            for (size_t k = 0; good && k < values.n; k++) good = isfinite(values.p[k]);
            if (!good) return file_wrong(in->w, "the .glb's clip %s does not say where its bones are at each time", said(in, clip.name));
            keys += values.n;
            if (keys > MAX_KEYS) return file_wrong(in->w, "the .glb's clips are longer than is read; export fewer, or fewer frames a second");
            float end = times.p[times.n - 1];
            if (end > clip.length) clip.length = end;
            t.times = (Floats){times.p, times.n, times.n};
            t.values = (Floats){values.p, values.n, values.n};
            PUSH(in->m, clip.tracks, t);
        }
        if (clip.tracks.n) PUSH(in->m, r->clips, clip);
    }
    return true;
}

typedef struct { const Rig *r; const Place3 *bones; const Place3 *const *skins; V3 *at; Way *facing; } Posing;
static void pose(void *of, size_t from, size_t until) {
    const Posing *p = of;
    const Rig *r = p->r;
    size_t start = 0;
    for (size_t n = 0; n < r->runs.n && start < until; start = r->runs.p[n++].end) {
        Run run = r->runs.p[n];
        size_t i = start > from ? start : from, end = run.end < until ? run.end : until;
        bool out;
        Place3 by = {0}, faces = {0};
        if (!run.skinned) { by = p->bones[run.of]; faces = facing(&by, &out); }
        for (; i < end; i++) {
            if (run.skinned) {
                const Joints *j = &r->joints.p[run.first + i - start];
                const Weights *w = &r->weights.p[run.first + i - start];
                by = (Place3){0};
                for (int k = 0; k < 4; k++) if (w->v[k] > 0.f) {
                    const Place3 *b = &p->skins[run.of][j->v[k]];
                    by = (Place3){add(by.x, mul(b->x, w->v[k])), add(by.y, mul(b->y, w->v[k])), add(by.z, mul(b->z, w->v[k])), add(by.by, mul(b->by, w->v[k]))};
                }
                faces = facing(&by, &out);
            }
            p->at[i] = point(&by, r->at.p[i]);
            p->facing[i] = way(point(&faces, of_way(r->facing.p[i])));
        }
    }
}

/// Puts the corners where the bones have them with no clip.
static void at_rest(In *in, Mem *own) {
    const Rig *r = &in->out->rig;
    Places bones = {0};
    SIZED(own, bones, r->bones.n);
    for (size_t i = 0; i < bones.n; i++) {
        const Bone *b = &r->bones.p[i];
        Place3 here = b->is_fixed ? b->fixed : stand(b->by, b->turn, b->size);
        bones.p[i] = b->parent == NONE16 ? here : after(&AT(bones, b->parent), &here);
    }
    // A figure that walks off is kept where it stands: what its first bone went across the floor is taken back. At rest that is
    // nothing, but where the bone is no number away.
    size_t cap = 0;
    uint32_t *seen = mem_grow(own, NULL, &cap, NONE16 + 1, sizeof *seen);   // of each bone: the last skin it was in, and 1
    V3 went = ZERO;
    bool found = false;
    for (size_t s = 0; s < r->skins.n && !found; s++) {
        const Skin *k = &r->skins.p[s];
        for (size_t i = 0; i < k->n; i++) seen[k->joint[i]] = (uint32_t)s + 1;
        for (size_t i = 0; i < k->n && !found; i++) {
            uint32_t up = AT(r->bones, k->joint[i]).parent;
            if (up != NONE16 && seen[up] == s + 1) continue;
            found = true;
            V3 by = AT(bones, k->joint[i]).by;
            went = sub(by, by);
            went.v[1] = 0.f;
        }
    }
    if (found) for (size_t i = 0; i < bones.n; i++) bones.p[i].by = sub(bones.p[i].by, went);
    LIST(const Place3 *, Skinned);
    Skinned skins = {0};
    SIZED(own, skins, r->skins.n);
    for (size_t s = 0; s < r->skins.n; s++) {
        const Skin *k = &r->skins.p[s];
        Places p = {0};
        SIZED(own, p, k->n);
        for (size_t i = 0; i < k->n; i++) p.p[i] = after(&AT(bones, k->joint[i]), &k->inverse[i]);
        skins.p[s] = p.p;
    }
    Posing p = {r, bones.p, skins.p, in->out->at.p, in->out->facing.p};
    share(r->at.n, 8192, 8, pose, &p);
}

// ---- the file

static bool word(const uint8_t *p, size_t n, size_t at, uint32_t *out) {
    if (n < 4 || at > n - 4) return false;
    memcpy(out, p + at, 4);
    return true;
}

static bool read_in(In *in, const uint8_t *p, size_t n) {
    Glb *out = in->out;
    uint32_t x, kind;
    if (n < 4 || memcmp(p, "glTF", 4)) return file_wrong(in->w, "the file is no .glb");
    if (!word(p, n, 4, &x) || x != 2) return file_wrong(in->w, "the .glb is not of version 2");
    bool said_all = false;
    for (size_t at = 12; word(p, n, at, &x) && word(p, n, at + 4, &kind); at += 8 + (size_t)x) {
        const uint8_t *held = p + at + 8;
        if (x > n - at - 8) return file_wrong(in->w, "the .glb is cut short");
        if (kind == 0x4E4F534A) {
            JsonWrong why;
            if (!json_read(in->m, held, x, &out->json, &why)) return file_wrong(in->w, "the .glb cannot be read: %s at line %zu column %zu", why.why, why.line, why.column);
            said_all = true;
        } else if (kind == 0x004E4942) { in->bin = held; in->n_bin = x; }
    }
    if (!said_all) return file_wrong(in->w, "the .glb is cut short");
    const Json *json = &out->json, *needs = json_get(json, "extensionsRequired"), *moves = json_get(json, "animations"), *hung = json_get(json, "skins");
    for (size_t i = 0; needs->kind == JSON_LIST && i < needs->n; i++) {
        static const char *const PACKED[3] = {"KHR_draco_mesh_compression", "EXT_meshopt_compression", "KHR_meshopt_compression"};
        for (int k = 0; k < 3; k++) if (json_is(&needs->list[i], PACKED[k])) return file_wrong(in->w, "the .glb's meshes are packed (%s); export it without mesh compression", PACKED[k]);
    }
    out->rig.is = (moves->kind == JSON_LIST && moves->n) || (in->bare && hung->kind == JSON_LIST && hung->n);

    const Json *nodes = json_get(json, "nodes"), *images = json_get(json, "images");
    in->n_nodes = nodes->kind == JSON_LIST ? nodes->n : 0;
    in->n_images = images->kind == JSON_LIST ? images->n : 0;
    size_t cap = 0;
    in->walked = mem_grow(in->m, NULL, &cap, in->n_nodes, sizeof *in->walked);
    cap = 0;
    in->picture = mem_grow(in->m, NULL, &cap, in->n_images, sizeof *in->picture);
    cap = 0;
    out->bone_of = mem_grow(in->m, NULL, &cap, in->n_nodes, sizeof *out->bone_of);
    for (size_t i = 0; i < in->n_nodes; i++) out->bone_of[i] = NONE16;

    const Json *roots = json_get(json_at(json_get(json, "scenes"), json_u64_or(json_get(json, "scene"), 0)), "nodes"), *meshes = json_get(json, "meshes");
    uint64_t of;
    bool any = false;
    for (size_t i = 0; roots->kind == JSON_LIST && i < roots->n; i++) {
        if (!json_u64(&roots->list[i], &of)) continue;
        any = true;
        if (!node(in, of, &HERE, NONE16, 0)) return false;
    }
    // No scene said: every mesh where it was made.
    for (size_t i = 0; !any && meshes->kind == JSON_LIST && i < meshes->n; i++) if (!mesh(in, i, &HERE)) return false;
    Rig *r = &out->rig;
    if (r->is) {
        if (!skins(in) || !clips(in)) return false;
        r->is = (in->bare || r->clips.n) && r->at.n == out->at.n;
        // A skin is where its bones are, whatever node it is in.
        if (r->is && r->skins.n) {
            // Without a scene there is no bone, and what hangs on none has no place.
            if (r->at.n && !r->bones.n) return file_wrong(in->w, "the .glb's mesh hangs on a bone it does not have");
            Mem own;
            mem_open(&own);
            at_rest(in, &own);
            mem_close(&own);
        }
        if (!r->is) *r = (Rig){0};
    }
    size_t had = out->uv.n;
    if (had) {
        SIZED(in->m, out->uv, out->at.n);
        memset(out->uv.p + had, 0, (out->at.n - had) * sizeof(Uv));
    }
    // One read bare may be of clips alone.
    return out->faces.n || in->bare || file_wrong(in->w, "the file has no triangles");
}

bool glb_read(Mem *m, const void *file, size_t n, bool bare, Decode decode, Glb *out, Wrong *w) {
    *out = (Glb){0};
    In in = {.m = m, .out = out, .decode = decode, .bare = bare, .w = w};
    if (read_in(&in, file, n)) return true;
    *out = (Glb){0};
    return false;
}
