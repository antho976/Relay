// Meshes made elsewhere: what `gltf::import` (src/gltf.rs) and the .stl reader of relay-solid (src/file.rs) read. Files are not to be
// trusted: every place they name is held against what there is.
#include <stdlib.h>
#include "file/json.h"
#include "model/in.h"
#include "probe/pack.h"
#include "probe/probe.h"

static uint32_t u32_at(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static float f32_at(const uint8_t *p) { uint32_t b = u32_at(p); float x; memcpy(&x, &b, sizeof x); return x; }

// ---- .glb
/// `left`: how many numbers more are read of it. A small file may name one list of points in a thousand surfaces; one that names none twice
/// holds no more numbers than bytes.
typedef struct { Mem *mem; const uint8_t *bin; size_t n; const Json *views, *accessors; size_t *left; } Doc;
enum { SHARED = 1 << 27 };
typedef struct { Floats at; size_t each; } Read;
static const Json *in(const Json *j, const char *key) { return j ? json_get(j, key) : NULL; }
static const Json *nth(const Json *j, uint64_t i) { return j ? json_at(j, i) : NULL; }
static bool none(const Json *j) { return !j || j->kind == JSON_NULL; }
static bool number(const Json *j, uint64_t *out) { return j && json_u64(j, out); }
static uint64_t number_or(const Json *j, uint64_t other) { uint64_t x; return number(j, &x) ? x : other; }
static bool begins(Named n, const char *with) { size_t k = strlen(with); return n.n >= k && !memcmp(n.p, with, k); }
static Named text_of(const Json *j) { return j && j->kind == JSON_TEXT ? (Named){j->text, j->n} : (Named){"", 0}; }

static Why numbers(const Doc *d, const Json *which, Read *out) {
    uint64_t i, view, count;
    *out = (Read){0};
    if (!number(which, &i)) return "accessor";
    const Json *a = nth(d->accessors, i);
    if (!number(in(a, "bufferView"), &view)) return "view";
    const Json *v = nth(d->views, view), *type = in(a, "type"), *norm = in(a, "normalized");
    uint64_t off = number_or(in(v, "byteOffset"), 0), more = number_or(in(a, "byteOffset"), 0);
    if (!number(in(a, "count"), &count)) return "count";
    size_t n = !type ? 0 : json_is(type, "SCALAR") ? 1 : json_is(type, "VEC2") ? 2 : json_is(type, "VEC3") ? 3 : json_is(type, "VEC4") ? 4 : 0;
    if (!n) return "type";
    uint64_t kind = number_or(in(a, "componentType"), 0);
    size_t wide = kind == 5121 ? 1 : kind == 5123 ? 2 : kind == 5125 || kind == 5126 ? 4 : 0;
    if (!wide) return solid_why(d->mem, "component type %llu", (unsigned long long)kind);
    uint64_t stride = number_or(in(v, "byteStride"), n * wide);
    bool part = norm && norm->kind == JSON_TRUE;
    out->each = n;
    if (!count) return NULL;
    // The last of them ends in the file, so all do; and there are no more of them than bytes, whatever the step from one to the next.
    if (count > d->n || off > d->n || more > d->n || stride > d->n || n * wide > d->n) return "it points past its own end: broken, or cut short";
    if (off + more + (count - 1) * stride > d->n - n * wide) return "it points past its own end: broken, or cut short";
    if (count * n > *d->left) return "too many points";
    *d->left -= count * n;
    SIZED(d->mem, out->at, count * n);
    for (size_t e = 0; e < count; e++) for (size_t k = 0; k < n; k++) {
        const uint8_t *b = d->bin + off + more + e * stride + k * wide;
        AT(out->at, e * n + k) = kind == 5121 ? (float)b[0] / (part ? 255.f : 1.f) : kind == 5123 ? (float)(b[0] | b[1] << 8) / (part ? 65535.f : 1.f) : kind == 5125 ? (float)u32_at(b) : f32_at(b);
    }
    return NULL;
}
static V3 z_up(const Floats *f, size_t i) { return v3(AT(*f, i * 3), -AT(*f, i * 3 + 2), AT(*f, i * 3 + 1)); }
static uint8_t byte_of(float x) { x = x * 255.f + 0.5f; return x >= 255.f ? 255 : x > 0.f ? (uint8_t)x : 0; }

/// A mesh as it is put together of its surfaces.
typedef struct { V3s at, normal; Tris tris; V2s uv; Rgbas color; Ids mat; bool has_n, has_uv, has_c; } Whole;
static Why surface(const Doc *d, const Json *prim, const Json *materials, Names *mats, Whole *w) {
    const Json *at = in(prim, "attributes"), *is_n = in(at, "NORMAL"), *is_t = in(at, "TEXCOORD_0"), *is_c = in(at, "COLOR_0"), *is_i = in(prim, "indices");
    Read p, n = {0}, t = {0}, c = {0}, order = {0};
    Ids idx = {0};
    Why why = numbers(d, in(at, "POSITION"), &p);
    if (why) return why;
    size_t points = p.at.n / 3, first = w->at.n;
    if (none(is_i)) for (uint32_t i = 0; i < points; i++) PUSH(d->mem, idx, i);
    else {
        if ((why = numbers(d, is_i, &order))) return why;
        for (size_t i = 0; i < order.at.n; i++) { float x = AT(order.at, i); PUSH(d->mem, idx, x >= 4294967296.f ? UINT32_MAX : x > 0.f ? (uint32_t)x : 0); }
    }
    if (none(is_n)) w->has_n = false; else if ((why = numbers(d, is_n, &n))) return why;
    if (none(is_t)) w->has_uv = false; else if ((why = numbers(d, is_t, &t))) return why;
    if (none(is_c)) w->has_c = false; else if ((why = numbers(d, is_c, &c))) return why;
    uint64_t m;
    Named slot = number(in(prim, "material"), &m) ? text_of(in(nth(materials, m), "name")) : (Named){"", 0};
    size_t s = 0;
    while (s < mats->n && (AT(*mats, s).n != slot.n || memcmp(AT(*mats, s).p, slot.p, slot.n))) s++;
    if (s == mats->n) PUSH(d->mem, *mats, slot);
    if (points + first > UINT32_MAX || w->tris.n + idx.n / 3 > UINT32_MAX / 3) return "too many points";
    for (size_t i = 0; i < idx.n; i++) {
        size_t v = AT(idx, i);
        // The Rust ends its program here.
        if (v >= points || (!none(is_n) && v >= n.at.n / 3) || (!none(is_t) && v * 2 + 1 >= t.at.n) || (!none(is_c) && v >= c.at.n / c.each)) return "it points past its own end: broken, or cut short";
        if (!none(is_n)) PUSH(d->mem, w->normal, z_up(&n.at, v));
        if (!none(is_t)) PUSH(d->mem, w->uv, (V2){{AT(t.at, v * 2), 1.f - AT(t.at, v * 2 + 1)}});
        if (!none(is_c)) { Rgba x; for (size_t k = 0; k < 4; k++) x.c[k] = k < c.each ? byte_of(AT(c.at, v * c.each + k)) : 255; PUSH(d->mem, w->color, x); }
    }
    for (size_t i = 0; i < points; i++) PUSH(d->mem, w->at, z_up(&p.at, i));
    for (size_t f = 0; f < idx.n / 3; f++) {
        PUSH(d->mem, w->tris, (Tri){{(uint32_t)first + AT(idx, f * 3), (uint32_t)first + AT(idx, f * 3 + 1), (uint32_t)first + AT(idx, f * 3 + 2)}});
        PUSH(d->mem, w->mat, (uint32_t)s);
    }
    return NULL;
}
/// A file some other program wrote: all of its scene, each mesh where its node puts it. (One of this tool's own has its model as its first mesh, and behind it what
/// is only for a game: `import_glb` reads that by itself.)
static Why from_elsewhere(Mem *mem, const void *file, size_t n, Named name, Imported *out) {
    Mem step;
    mem_open(&step);
    Bytes b = {(uint8_t *)(uintptr_t)file, n, n};
    ProbeFile f;
    Why why = probe_plain(&step, &b, true);
    if (!why) why = probe_read(&step, b.p, b.n, &f);
    if (!why) {
        bool has_n = true, has_uv = true, has_c = true;
        Ids slot = {0}, mats = {0};
        SIZED(&step, slot, f.parts.n);
        for (size_t i = 0; i < f.parts.n; i++) {
            const ProbePart *p = &f.parts.p[i];
            const char *called = p->mat < f.mats.n ? f.mats.p[p->mat].name : "";
            has_n &= p->has_way; has_uv &= p->has_uv; has_c &= p->has_color;
            size_t s = 0;
            while (s < out->mats.n && (strlen(called) != out->mats.p[s].n || memcmp(called, out->mats.p[s].p, out->mats.p[s].n))) s++;
            if (s == out->mats.n) PUSH(&step, out->mats, ((Named){called, strlen(called)}));
            slot.p[i] = (uint32_t)s;
        }
        SIZED(&step, mats, f.tris.n);
        for (size_t t = 0; t < f.tris.n; t++) mats.p[t] = AT(slot, AT(f.part, t));
        Mesh all = mesh_of_tris(&step, f.at, f.tris);
        Data normal = {.kind = OF_V3, .v3 = {0}}, uv = {.kind = OF_V2, .v2 = {0}}, color = {.kind = OF_RGBA8, .rgba = {0}}, mat = {.kind = OF_U32, .u32 = mats};
        SIZED(&step, normal.v3, has_n ? f.tris.n * 3 : 0);
        SIZED(&step, uv.v2, has_uv ? f.tris.n * 3 : 0);
        SIZED(&step, color.rgba, has_c ? f.tris.n * 3 : 0);
        for (size_t t = 0; t < f.tris.n; t++) for (size_t k = 0; k < 3; k++) {
            const uint32_t v = f.tris.p[t].v[k];
            if (has_n) normal.v3.p[t * 3 + k] = AT(f.way, v);
            if (has_uv) { const V2 q = AT(f.uv, v); uv.v2.p[t * 3 + k] = (V2){{q.c[0], 1.f - q.c[1]}}; }
            if (has_c) color.rgba.p[t * 3 + k] = AT(f.color, v);
        }
        if (has_n) (void)mesh_set(&step, &all, "normal", BY_CORNER, &normal);
        if (has_uv) (void)mesh_set(&step, &all, "uv", BY_CORNER, &uv);
        if (has_c) (void)mesh_set(&step, &all, "color", BY_CORNER, &color);
        if (!mesh_set(&step, &all, "mat", BY_FACE, &mat)) give_up("a material for each face that is not");
        out->mesh = all;
        for (size_t i = 0; i < f.hulls.n; i++) PUSH(&step, out->collision, mesh_weld(&step, &f.hulls.p[i], 0.f, 1));
        for (size_t i = 0; i < f.mats.n; i++) if (f.mats.p[i].tex[PROBE_COLOR].image != PROBE_NONE) PUSH(&step, out->worn, ((Named){f.mats.p[i].name, strlen(f.mats.p[i].name)}));
        out->name = f.name ? (Named){f.name, strlen(f.name)} : name;
    }
    MEM_KEEP(mem, &step, MEM_ROOT(*out), MEM_ROOT(why));
    return why;
}
Why import_glb(Mem *mem, const void *file, size_t n, Named name, Imported *out) {
    const uint8_t *p = file;
    Json doc;
    JsonWrong wrong;
    *out = (Imported){.name = name};
    if (n < 20 || memcmp(p, "glTF", 4)) return "it is no .glb";
    size_t long_ = u32_at(p + 12);
    if (long_ > n - 20) return "it is cut short";
    if (!json_read(mem, p + 20, long_, &doc, &wrong)) return wrong.line ? solid_why(mem, "%s at line %zu column %zu", wrong.why, wrong.line, wrong.column) : solid_why(mem, "%s", wrong.why);
    const Json *by = in(in(&doc, "asset"), "generator"), *nodes = in(&doc, "nodes");
    if (nodes && nodes->kind == JSON_LIST && nodes->n && !begins(text_of(by), "relay-art")) return from_elsewhere(mem, file, n, name, out);
    size_t left = n + SHARED;
    Doc d = {.mem = mem, .left = &left, .views = in(&doc, "bufferViews"), .accessors = in(&doc, "accessors")};
    if (n - 20 - long_ >= 8) { d.bin = p + 20 + long_ + 8; d.n = n - 28 - long_; }
    const Json *meshes = in(&doc, "meshes"), *materials = in(&doc, "materials");
    if (!meshes || meshes->kind != JSON_LIST) return "no meshes";
    bool is = false, named = false;
    for (size_t i = 0; i < meshes->n; i++) {
        const Json *m = nth(meshes, i), *prims = in(m, "primitives");
        Named own = text_of(in(m, "name"));
        bool body = begins(own, "UCX_");
        if (!body && !named && own.n) { out->name = own; named = true; }
        if (!body && is) continue;
        Whole w = {.has_n = true, .has_uv = true, .has_c = true};
        if (!prims || prims->kind != JSON_LIST) return "no primitives";
        for (size_t k = 0; k < prims->n; k++) { Why why = surface(&d, nth(prims, k), materials, &out->mats, &w); if (why) return why; }
        Mesh whole_ = mesh_of_tris(mem, w.at, w.tris);
        if (body) { PUSH(mem, out->collision, mesh_weld(mem, &whole_, 0.f, 1)); continue; }
        Data normal = {.kind = OF_V3, .v3 = w.normal}, uv = {.kind = OF_V2, .v2 = w.uv}, color = {.kind = OF_RGBA8, .rgba = w.color}, mat = {.kind = OF_U32, .u32 = w.mat};
        // Those not of every surface, or not one for each corner, are left out.
        if (w.has_n) (void)mesh_set(mem, &whole_, "normal", BY_CORNER, &normal);
        if (w.has_uv) (void)mesh_set(mem, &whole_, "uv", BY_CORNER, &uv);
        if (w.has_c) (void)mesh_set(mem, &whole_, "color", BY_CORNER, &color);
        if (!mesh_set(mem, &whole_, "mat", BY_FACE, &mat)) give_up("a material for each face that is not");
        out->mesh = whole_;
        is = true;
    }
    if (!is) return "no mesh";
    for (size_t i = 0; materials && materials->kind == JSON_LIST && i < materials->n; i++) {
        const Json *m = nth(materials, i), *own = in(in(m, "extras"), "relay"), *called = in(m, "name");
        if (none(in(in(m, "pbrMetallicRoughness"), "baseColorTexture")) && !(own && own->kind == JSON_OBJECT)) continue;
        if (called && called->kind == JSON_TEXT) PUSH(mem, out->worn, text_of(called));
    }
    return NULL;
}

// ---- .stl
enum { MOST = 1000000, TOGETHER = 64 };
static const float CREASE = 0.82f;                               // faces that meet at less than this are one curved surface: the cosine
static const char TOO_MANY[] = "the file has more than 1000000 triangles; export it with fewer (Blender's Decimate, or a level of detail)";
static V3 y_up(float x, float y, float z) { return v3(x, z, -y); }
static V3 unit_up(V3 a) { float l = sqrtf(dot(a, a)); return l > 1e-20f ? mul(a, 1.f / l) : v3(0.f, 1.f, 0.f); }
static Facing packed(V3 a) { a = unit_up(a); Facing f; for (int k = 0; k < 3; k++) { float x = a.c[k] * 32767.f; f.c[k] = x >= 32767.f ? 32767 : x <= -32768.f ? -32768 : x == x ? (int16_t)x : 0; } return f; }
static Facings smoothed(Mem *mem, V3s at) {
    Mem own;
    mem_open(&own);
    size_t faces = at.n / 3;
    V3s flat = {0}, ways = {0};
    for (size_t f = 0; f < faces; f++) { V3 p = AT(at, f * 3), n = cross(sub(AT(at, f * 3 + 1), p), sub(AT(at, f * 3 + 2), p)); PUSH(&own, flat, n); PUSH(&own, ways, unit_up(n)); }
    // By the bits of the three numbers: the last first, as a stable sort leaves them in order.
    Keyeds order = {0}, spare = {0};
    for (uint32_t i = 0; i < at.n; i++) PUSH(&own, order, (Keyed){bits(AT(at, i).c[2]), i});
    sort_keyed(&own, &order, &spare, 1);
    for (size_t i = 0; i < order.n; i++) { V3 p = AT(at, AT(order, i).v); AT(order, i).key = two(bits(p.c[0]), bits(p.c[1])); }
    sort_keyed(&own, &order, &spare, 1);
    Facings out = {0};
    SIZED(mem, out, at.n);
    for (size_t i = 0, j; i < order.n; i = j) {
        V3 p = AT(at, AT(order, i).v);
        for (j = i; j < order.n && AT(order, j).key == AT(order, i).key && bits(AT(at, AT(order, j).v).c[2]) == bits(p.c[2]); j++) {}
        // A corner hundreds of faces share is a fan: the nearest few say enough.
        size_t end = lower_n(j, i + TOGETHER);
        for (size_t k = i; k < j; k++) {
            size_t f = AT(order, k).v / 3;
            V3 way = AT(ways, f), sum = AT(flat, f);
            for (size_t l = i; l < end; l++) { size_t g = AT(order, l).v / 3; if (dot(AT(ways, g), way) > CREASE) sum = add(sum, AT(flat, g)); }
            AT(out, AT(order, k).v) = packed(dot(sum, sum) > 0.f ? sum : way);
        }
    }
    mem_close(&own);
    return out;
}
static bool gap(uint8_t c) { return c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r'; }
/// How many bytes of space, as Unicode has it, a text begins with.
static size_t blank(const uint8_t *p, size_t n) {
    size_t i = 0;
    for (;;) {
        uint8_t a = i < n ? p[i] : 0, b = i + 1 < n ? p[i + 1] : 0, c = i + 2 < n ? p[i + 2] : 0;
        if (a == ' ' || (a >= 9 && a <= 13)) i++;
        else if (a == 0xC2 && (b == 0x85 || b == 0xA0)) i += 2;
        else if ((a == 0xE1 && b == 0x9A && c == 0x80) || (a == 0xE2 && b == 0x80 && ((c >= 0x80 && c <= 0x8A) || c == 0xA8 || c == 0xA9 || c == 0xAF)) || (a == 0xE2 && b == 0x81 && c == 0x9F) || (a == 0xE3 && b == 0x80 && c == 0x80)) i += 3;
        else return i;
    }
}
static bool same_word(const uint8_t *p, size_t n, const char *word) { if (n != strlen(word)) return false; for (size_t i = 0; i < n; i++) if ((p[i] | 32) != word[i]) return false; return true; }
/// A number as the Rust reads an f32: digits with a point and an exponent, or inf, infinity, nan.
static bool real_of(Mem *mem, const uint8_t *p, size_t n, float *out) {
    size_t i = 0, digits = 0;
    bool minus = n && p[0] == '-';
    if (n && (p[0] == '-' || p[0] == '+')) i++;
    if (same_word(p + i, n - i, "inf") || same_word(p + i, n - i, "infinity")) { *out = minus ? -INFINITY : INFINITY; return true; }
    if (same_word(p + i, n - i, "nan")) { *out = NAN; return true; }
#define DIGITS() while (i < n && p[i] >= '0' && p[i] <= '9') { i++; digits++; }
    DIGITS()
    if (i < n && p[i] == '.') { i++; DIGITS() }
    if (!digits) return false;
    if (i < n && (p[i] | 32) == 'e') { i++; digits = 0; if (i < n && (p[i] == '-' || p[i] == '+')) i++; DIGITS() if (!digits) return false; }
#undef DIGITS
    if (i != n) return false;
    Flags t = flags(mem, n + 1);
    copy(t.p, p, n);
    *out = strtof((const char *)t.p, NULL);         // glibc's rounds right, whatever the length
    return true;
}
Why import_stl(Mem *mem, const void *file, size_t n, V3s *at, Facings *facing) {
    const uint8_t *p = file;
    size_t count = n >= 84 ? u32_at(p + 80) : 0;
    at->n = 0;
    if (n >= 84 && n - 84 == count * 50) {
        if (count > MOST) return TOO_MANY;
        for (size_t f = 0; f < count; f++) for (size_t k = 0; k < 3; k++) { const uint8_t *q = p + 84 + f * 50 + 12 + k * 12; PUSH(mem, *at, y_up(f32_at(q), f32_at(q + 4), f32_at(q + 8))); }
    } else {
        size_t from = n && utf8_good(p, n) == n ? blank(p, n) : n;
        if (n - from < 5 || memcmp(p + from, "solid", 5)) return "the file is no .glb and no .stl";
        Mem word;
        mem_open(&word);
        float q[3];
        size_t left = 0;                             // numbers of a corner still to come
        Why why = NULL;
        for (size_t i = 0, j; !why; i = j) {
            while (i < n && gap(p[i])) i++;
            for (j = i; j < n && !gap(p[j]); j++) {}
            if (left) {
                if (i == n || !real_of(&word, p + i, j - i, &q[3 - left])) why = "the .stl has a corner that is no three numbers";
                else if (left--, !left) { PUSH(mem, *at, y_up(q[0], q[1], q[2])); if (at->n / 3 > MOST) why = TOO_MANY; }
            } else if (i == n) break;
            else if (j - i == 6 && !memcmp(p + i, "vertex", 6)) left = 3;
        }
        mem_close(&word);
        if (why) return why;
        at->n = at->n / 3 * 3;
    }
    for (size_t i = 0; i < at->n; i++) for (int k = 0; k < 3; k++) if (!isfinite(AT(*at, i).c[k])) return "the .stl has a corner that is no number";
    *facing = smoothed(mem, *at);
    return NULL;
}
