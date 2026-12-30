#include <math.h>
#include <stdlib.h>
#include <strings.h>
#include "base/sort.h"
#include "file/json.h"
#include "mesh/mesh.h"
#include "others/brought.h"

enum { MOST_CORNERS = 1 << 26, MOST_MATS = 65536, NONE_ = UINT32_MAX };
static bool ends(const char *p, const char *with) { const size_t n = strlen(p), k = strlen(with); return n >= k && !strcasecmp(p + n - k, with); }
bool brought_is(const char *path) { return ends(path, ".obj") || ends(path, ".ply") || ends(path, ".stl"); }

const char *brought_no(Mem *m, const char *path) {
    static const char *const NOT[] = {".blend", ".dae", ".usd", ".usda", ".usdc", ".usdz", ".3ds", ".3mf", ".max", ".ma", ".mb", ".c4d", ".abc", ".x3d", ".wrl", ".vox", ".step", ".stp", ".uasset"};
    for (size_t i = 0; i < sizeof NOT / sizeof *NOT; i++) if (ends(path, NOT[i])) return jot_fmt(m, "%s is not read: from the program that made it, export a .glb (or .gltf, .fbx, .obj, .ply, .stl)", NOT[i]);
    return NULL;
}

/// A material as a .mtl tells one. `map`: its pictures' places among the images, NONE_ for none.
enum { MAP_COLOR, MAP_ROUGH, MAP_BUMP, MAP_GLOW, MAPS };
typedef struct { Text name; double color[3], glow[3], rough, metal, there; Text file[MAPS]; double bump; bool told; } Stuff;
LIST(Stuff, Stuffs);
LIST(Text, Texts);
typedef struct {
    Mem *m;
    ProbeFrom from;
    V3s at, way;                     // as the file has them
    V2s uv;
    V3s tint;                        // of each point, light; as many as points, or none
    Ids start, corner, corner_uv, corner_way, face_mat, face_part;
    Stuffs mats;
    Texts parts, libs;               // libs: the .mtl that were read
    bool z_up;
    const char *why;
} Body;
#define NO(b, ...) ((b)->why = jot_fmt((b)->m, __VA_ARGS__), false)

// ---- text
typedef struct { const uint8_t *p, *end; size_t line; } Reader;
static bool gap(uint8_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v'; }
/// The next word on this line; none at its end. A backslash at the end of a line goes on with the next.
static Text word(Reader *r) {
    for (;;) {
        while (r->p < r->end && gap(*r->p)) r->p++;
        if (r->p < r->end && *r->p == '\\') {
            const uint8_t *q = r->p + 1;
            while (q < r->end && *q == '\r') q++;
            if (q < r->end && *q == '\n') { r->p = q + 1; r->line++; continue; }
        }
        break;
    }
    const uint8_t *from = r->p;
    while (r->p < r->end && !gap(*r->p) && *r->p != '\n') r->p++;
    return (Text){(const char *)from, (size_t)(r->p - from)};
}
/// All that is left of it.
static Text rest(Reader *r) {
    const uint8_t *from = r->p;
    while (r->p < r->end && *r->p != '\n') r->p++;
    return jot_trim((Text){(const char *)from, (size_t)(r->p - from)});
}
static bool next_line(Reader *r) { while (r->p < r->end && *r->p != '\n') r->p++; if (r->p == r->end) return false; r->p++; r->line++; return r->p < r->end; }
/// A number as any program prints one, and how much of the text it was; 0 for none.
static size_t number(const char *p, size_t n, double *out) {
    size_t i = 0, digits = 0;
    int down = 0;
    bool minus = false;
    double x = 0.;
    if (n && (p[0] == '-' || p[0] == '+')) minus = p[i++] == '-';
    uint64_t held = 0;
    for (bool point = false; i < n; i++) {
        if (p[i] == '.' && !point) { point = true; continue; }
        if (p[i] < '0' || p[i] > '9') break;
        digits++;
        if (held < UINT64_MAX / 10 - 1) { held = held * 10 + (uint64_t)(p[i] - '0'); down -= point; } else down += !point;
        if (down < -100000 || down > 100000) return 0;
    }
    if (!digits) return 0;
    if (i + 1 < n && (p[i] | 32) == 'e') {
        size_t k = i + 1;
        bool under = false;
        int e = 0;
        if (p[k] == '-' || p[k] == '+') under = p[k++] == '-';
        const size_t had = k;
        for (; k < n && p[k] >= '0' && p[k] <= '9'; k++) if (e < 100000) e = e * 10 + (p[k] - '0');
        if (k > had) { down += under ? -e : e; i = k; }
    }
    x = (double)held;
    if (down && held) x = down < -300 ? x * pow(10., -300.) * pow(10., down + 300) : down > 0 ? x * pow(10., down) : x / pow(10., -down);
    *out = minus ? -x : x;
    return i;
}
static bool real(Text t, double *out) { return t.n && number(t.p, t.n, out) == t.n && isfinite(*out) && fabs(*out) < 1e30; }
/// Of a place: nan and inf, as a scanner prints what it did not see, are NAN (`sound` takes that out).
static bool spot(Text t, double *out) {
    const size_t i = t.n && (*t.p == '-' || *t.p == '+');
    if (t.n - i >= 3 && (!strncasecmp(t.p + i, "nan", 3) || !strncasecmp(t.p + i, "inf", 3))) { *out = (double)NAN; return true; }
    return real(t, out);
}
static float light(double x) { x = !(x > 0.) ? 0. : x > 1. ? 1. : x; return (float)(x <= .04045 ? x / 12.92 : pow((x + .055) / 1.055, 2.4)); }

// ---- .mtl
static Stuff plain(Text name) { return (Stuff){.name = name, .color = {.8, .8, .8}, .rough = .5, .there = 1., .bump = 1.}; }
/// The picture a map names, behind what it says of how it lies. `-bm 0.5` is how strong a bump is.
static Text pictured(Reader *r, double *bump) {
    static const struct { const char *is; int takes; } HOW[] = {{"-bm", 1}, {"-o", 3}, {"-s", 3}, {"-t", 3}, {"-mm", 2}, {"-blendu", 1}, {"-blendv", 1}, {"-cc", 1}, {"-clamp", 1}, {"-imfchan", 1}, {"-texres", 1}, {"-boost", 1}, {"-type", 1}};
    for (;;) {
        Reader was = *r;
        const Text t = word(r);
        size_t k = 0;
        while (k < sizeof HOW / sizeof *HOW && !jot_alike(t, jot_t(HOW[k].is))) k++;
        if (!t.n || k == sizeof HOW / sizeof *HOW) { *r = was; return rest(r); }
        for (int i = 0; i < HOW[k].takes; i++) {
            Reader here = *r;
            double x;
            const Text v = word(r);
            // -o, -s and -t may have one, two or three.
            if (HOW[k].takes == 3 && !real(v, &x)) { *r = here; break; }
            if (!k && real(v, &x)) *bump = x;
        }
    }
}
static size_t stuff_of(Body *b, Text name) {
    for (size_t i = b->mats.n; i--;) if (jot_alike(b->mats.p[i].name, name)) return i;
    if (b->mats.n >= MOST_MATS) return 0;
    PUSH(b->m, b->mats, plain(name));
    return b->mats.n - 1;
}
static void three(Reader *r, double to[3]) {
    double x[3];
    size_t n = 0;
    for (; n < 3; n++) if (!real(word(r), &x[n])) break;
    if (n == 1) x[1] = x[2] = x[0]; else if (n != 3) return;
    for (int k = 0; k < 3; k++) to[k] = x[k] < 0. ? 0. : x[k];
}
static void one(Reader *r, double *to) { double x; if (real(word(r), &x)) *to = x < 0. ? 0. : x > 1. ? 1. : x; }
static void materials(Body *b, const Bytes *file) {
    Reader r = {file->p, file->p + file->n, 1};
    size_t at = SIZE_MAX;
    if (!file->n) return;
    do {
        const Text t = word(&r);
        if (jot_alike(t, jot_t("newmtl"))) { at = stuff_of(b, rest(&r)); b->mats.p[at].told = true; continue; }
        if (at == SIZE_MAX || !t.n) continue;
        Stuff *s = &AT(b->mats, at);
        double x;
#define IS(w) (t.n == sizeof w - 1 && !strncasecmp(t.p, w, t.n))
        if (IS("Kd")) three(&r, s->color);
        else if (IS("Ke")) three(&r, s->glow);
        // As Blender writes it and reads it again; one that says roughness itself (Pr) is taken at its word.
        else if (IS("Ns")) { if (real(word(&r), &x)) s->rough = 1. - sqrt((x < 0. ? 0. : x > 1000. ? 1000. : x) / 1000.); }
        else if (IS("Pr")) one(&r, &s->rough);
        else if (IS("Pm")) one(&r, &s->metal);
        else if (IS("d")) one(&r, &s->there);
        else if (IS("Tr")) { x = 1. - s->there; one(&r, &x); s->there = 1. - x; }
        else if (IS("map_Kd")) s->file[MAP_COLOR] = pictured(&r, &x);
        else if (IS("map_Pr")) s->file[MAP_ROUGH] = pictured(&r, &x);
        else if (IS("map_Bump") || IS("bump") || IS("norm") || IS("map_Kn")) s->file[MAP_BUMP] = pictured(&r, &s->bump);
        else if (IS("map_Ke")) s->file[MAP_GLOW] = pictured(&r, &x);
#undef IS
    } while (next_line(&r));
}
/// A file beside it by the name somebody gave it: with the other slash, or from the root of a machine that is not this one, it is looked for by its last word.
static bool besides(const Body *b, Text name, Bytes *out) {
    if (!b->from.read || !name.n || name.n > 4000) return false;
    char *is = (char *)(uintptr_t)jot_word_of(b->m, name);
    for (char *p = is; *p; p++) if (*p == '\\') *p = '/';
    const char *last = strrchr(is, '/');
    *out = (Bytes){0};
    if (*is != '/' && !strchr(is, ':') && !b->from.read(b->from.of, b->m, is, out)) return true;
    *out = (Bytes){0};
    return last && last[1] && !b->from.read(b->from.of, b->m, last + 1, out);
}

// ---- .obj
/// One number of a corner: counted from 1, or back from the last. False: it is none, or there is no such thing.
static bool counted(const char **p, const char *end, size_t many, uint32_t *out) {
    double x;
    const size_t n = number(*p, (size_t)(end - *p), &x);
    if (!n || x != trunc(x) || fabs(x) > 4e9) return false;
    *p += n;
    const double at = x < 0. ? (double)many + x : x - 1.;
    if (!(at >= 0. && at < (double)many)) return false;
    *out = (uint32_t)at;
    return true;
}
static bool obj(Body *b, const uint8_t *file, size_t n) {
    Mem *m = b->m;
    Reader r = {file, file + n, 1};
    uint32_t mat = NONE_, part = NONE_;
    Text called = {"", 0}, group = {"", 0};
    size_t tinted = 0;
    if (!n) return NO(b, "it is empty");
    do {
        const Text t = word(&r);
        if (!t.n || *t.p == '#') continue;
        if (jot_alike(t, jot_t("v"))) {
            double x[7];
            size_t k = 0;
            for (Text w; k < 7 && (w = word(&r)).n; k++) if (!spot(w, &x[k])) return NO(b, "line %zu: a point with a number that is none: %.*s", r.line, (int)(w.n < 40 ? w.n : 40), w.p);
            if (k < 3) return NO(b, "line %zu: a point of fewer than three numbers", r.line);
            PUSH(m, b->at, v3((float)x[0], (float)x[1], (float)x[2]));
            // Three more are its colour, as a screen has it.
            if (k >= 6) tinted++;
            PUSH(m, b->tint, k >= 6 ? v3(light(x[3]), light(x[4]), light(x[5])) : v3(1.f, 1.f, 1.f));
        } else if (jot_alike(t, jot_t("vt"))) {
            double u, v = 0.;
            if (!real(word(&r), &u)) return NO(b, "line %zu: a UV that is no number", r.line);
            (void)real(word(&r), &v);
            PUSH(m, b->uv, (V2){{(float)u, (float)v}});
        } else if (jot_alike(t, jot_t("vn"))) {
            double x[3];
            for (int k = 0; k < 3; k++) if (!real(word(&r), &x[k])) return NO(b, "line %zu: a normal that is no three numbers", r.line);
            PUSH(m, b->way, v3((float)x[0], (float)x[1], (float)x[2]));
        } else if (jot_alike(t, jot_t("f"))) {
            const size_t first = b->corner.n;
            for (Text w; (w = word(&r)).n;) {
                const char *p = w.p, *end = w.p + w.n;
                uint32_t at, uv = NONE_, way = NONE_;
                bool good = counted(&p, end, b->at.n, &at);
                if (good && p < end && *p == '/') { p++; if (p < end && *p != '/') good = counted(&p, end, b->uv.n, &uv); }
                if (good && p < end && *p == '/') { p++; if (p < end) good = counted(&p, end, b->way.n, &way); }
                if (!good || p != end) return NO(b, "line %zu: a face at a point, a UV or a normal there is not: %.*s", r.line, (int)(w.n < 40 ? w.n : 40), w.p);
                if (b->corner.n >= MOST_CORNERS) return NO(b, "it has more than %d corners", MOST_CORNERS);
                PUSH(m, b->corner, at);
                PUSH(m, b->corner_uv, uv);
                PUSH(m, b->corner_way, way);
            }
            if (b->corner.n - first < 3) { b->corner.n = b->corner_uv.n = b->corner_way.n = first; continue; }
            if (part == NONE_) { PUSH(m, b->parts, called.n ? called : group); part = (uint32_t)b->parts.n - 1; }
            PUSH(m, b->start, (uint32_t)first);
            PUSH(m, b->face_mat, mat);
            PUSH(m, b->face_part, part);
        } else if (jot_alike(t, jot_t("usemtl"))) mat = (uint32_t)stuff_of(b, rest(&r));
        // A file with objects has its groups within them; one with groups alone means them as its parts.
        else if (jot_alike(t, jot_t("o"))) { called = rest(&r); part = NONE_; }
        else if (jot_alike(t, jot_t("g"))) { group = rest(&r); if (!called.n) part = NONE_; }
        else if (jot_alike(t, jot_t("mtllib"))) {
            // Some write it again before each of a thousand objects.
            const Text name = rest(&r);
            Bytes lib;
            bool had = false;
            for (size_t i = 0; i < b->libs.n && !had; i++) had = jot_alike(b->libs.p[i], name);
            if (had) continue;
            PUSH(m, b->libs, name);
            if (besides(b, name, &lib)) materials(b, &lib);
        }
    } while (next_line(&r));
    if (!tinted) b->tint.n = 0;
    if (!b->start.n) return b->at.n ? NO(b, "it has %zu points and no face", b->at.n) : NO(b, "it has no face: is it a .obj?");
    return true;
}

// ---- .ply
typedef enum { I8, U8, I16, U16, I32, U32, F32, F64, KINDS } Num;
static const uint8_t WIDE[KINDS] = {1, 1, 2, 2, 4, 4, 4, 8};
typedef enum { P_X, P_Y, P_Z, P_NX, P_NY, P_NZ, P_U, P_V, P_R, P_G, P_B, P_FACE, P_UVS, P_OTHER } Means;
typedef struct { Num is, count; bool list; Means means; } Property;
LIST(Property, Properties);
typedef struct { bool points, faces; uint64_t many; Properties of; } Element;
LIST(Element, Elements);
typedef enum { AS_TEXT, AS_LITTLE, AS_BIG } Order;
static bool kind_of(Text t, Num *out) {
    static const char *const NAMES[KINDS][2] = {{"char", "int8"}, {"uchar", "uint8"}, {"short", "int16"}, {"ushort", "uint16"}, {"int", "int32"}, {"uint", "uint32"}, {"float", "float32"}, {"double", "float64"}};
    for (int k = 0; k < KINDS; k++) for (int i = 0; i < 2; i++) if (jot_alike(t, jot_t(NAMES[k][i]))) { *out = (Num)k; return true; }
    return false;
}
static Means means_of(Text t, bool list) {
    static const struct { const char *is; Means m; bool list; } W[] = {{"x", P_X, 0}, {"y", P_Y, 0}, {"z", P_Z, 0}, {"nx", P_NX, 0}, {"ny", P_NY, 0}, {"nz", P_NZ, 0}, {"s", P_U, 0}, {"t", P_V, 0}, {"u", P_U, 0}, {"v", P_V, 0},
        {"texture_u", P_U, 0}, {"texture_v", P_V, 0}, {"red", P_R, 0}, {"green", P_G, 0}, {"blue", P_B, 0}, {"r", P_R, 0}, {"g", P_G, 0}, {"b", P_B, 0}, {"diffuse_red", P_R, 0}, {"diffuse_green", P_G, 0}, {"diffuse_blue", P_B, 0},
        {"vertex_indices", P_FACE, 1}, {"vertex_index", P_FACE, 1}, {"texcoord", P_UVS, 1}};
    for (size_t i = 0; i < sizeof W / sizeof *W; i++) if (W[i].list == list && jot_alike(t, jot_t(W[i].is))) return W[i].m;
    return P_OTHER;
}
static bool value(Reader *r, Order order, Num is, double *out) {
    if (order == AS_TEXT) {
        Text t;
        while (!(t = word(r)).n) if (!next_line(r)) return false;
        // Points nobody saw and normals of nothing are written as nan by some.
        if (!real(t, out)) *out = (double)NAN;
        return true;
    }
    uint8_t b[8];
    const size_t n = WIDE[is];
    if ((size_t)(r->end - r->p) < n) return false;
    for (size_t i = 0; i < n; i++) b[order == AS_BIG ? n - 1 - i : i] = r->p[i];
    r->p += n;
    uint64_t w = 0;
    for (size_t i = 0; i < n; i++) w |= (uint64_t)b[i] << 8 * i;
    float f;
    switch (is) {
        case I8: *out = (double)(int8_t)(uint8_t)w; break;
        case I16: *out = (double)(int16_t)(uint16_t)w; break;
        case I32: *out = (double)(int32_t)(uint32_t)w; break;
        case F32: { const uint32_t x = (uint32_t)w; memcpy(&f, &x, 4); *out = (double)f; break; }
        case F64: memcpy(out, &w, 8); break;
        default: *out = (double)w;
    }
    if (!(fabs(*out) <= 1e30)) *out = (double)NAN;
    return true;
}
static bool ply(Body *b, const uint8_t *file, size_t n) {
    Mem *m = b->m;
    Reader r = {file, file + n, 1};
    Elements all = {0};
    Order order = AS_TEXT;
    Text picture = {"", 0};
    bool begun = false;
    if (!jot_alike(word(&r), jot_t("ply"))) return NO(b, "it does not begin as a .ply");
    while (!begun) {
        if (!next_line(&r)) return NO(b, "its head has no end");
        const Text t = word(&r);
        if (jot_alike(t, jot_t("end_header"))) begun = true;
        else if (jot_alike(t, jot_t("format"))) {
            const Text f = word(&r);
            if (jot_alike(f, jot_t("binary_little_endian"))) order = AS_LITTLE; else if (jot_alike(f, jot_t("binary_big_endian"))) order = AS_BIG; else if (!jot_alike(f, jot_t("ascii"))) return NO(b, "line %zu: a format there is not", r.line);
        } else if (jot_alike(t, jot_t("element"))) {
            const Text name = word(&r);
            double x;
            if (!real(word(&r), &x) || x < 0. || x > 4e9) return NO(b, "line %zu: an element of no count", r.line);
            if (all.n >= 64) return NO(b, "it has more kinds of things than are read");
            PUSH(m, all, ((Element){.points = jot_alike(name, jot_t("vertex")), .faces = jot_alike(name, jot_t("face")), .many = (uint64_t)x}));
        } else if (jot_alike(t, jot_t("property"))) {
            Property p = {0};
            Text k = word(&r);
            if (!all.n || AT(all, all.n - 1).of.n >= 1024) return NO(b, "line %zu: a property of nothing", r.line);
            if ((p.list = jot_alike(k, jot_t("list"))) && (!kind_of(word(&r), &p.count) || p.count >= F32)) return NO(b, "line %zu: a list whose count is no whole number", r.line);
            if (!kind_of(p.list ? word(&r) : k, &p.is)) return NO(b, "line %zu: a number of a kind there is not", r.line);
            p.means = means_of(word(&r), p.list);
            PUSH(m, AT(all, all.n - 1).of, p);
        } else if (jot_alike(t, jot_t("comment")) && jot_alike(word(&r), jot_t("TextureFile"))) picture = rest(&r);
    }
    // The numbers begin right behind the end of that line.
    while (r.p < r.end && *r.p != '\n') r.p++;
    if (r.p < r.end) { r.p++; r.line++; }
    bool tinted = false, laid = false, faced = false;
    size_t lists = 0;
    for (size_t e = 0; e < all.n; e++) lists += all.p[e].points;
    // What each point has is told by its place in one list.
    if (lists > 1) return NO(b, "it has %zu lists of points: export it as one", lists);
    for (size_t e = 0; e < all.n; e++) {
        const Element *l = &all.p[e];
        bool has[P_OTHER + 1] = {false}, whole[3] = {false};
        for (size_t i = 0; i < l->of.n; i++) { const Property *p = &l->of.p[i]; has[p->means] = true; if (p->means >= P_R && p->means <= P_B) whole[p->means - P_R] = p->is < F32; }
        if (l->points && !(has[P_X] && has[P_Y] && has[P_Z])) return NO(b, "its points have no x, y and z");
        if (!l->of.n) continue;
        if (l->points) { tinted = has[P_R] && has[P_G] && has[P_B]; laid = has[P_U] && has[P_V]; faced = has[P_NX] && has[P_NY] && has[P_NZ]; }
        for (uint64_t i = 0; i < l->many; i++) {
            double v[P_OTHER + 1] = {0.};
            const size_t first = b->corner.n;
            size_t uvs = 0;
            for (size_t k = 0; k < l->of.n; k++) {
                const Property *p = &l->of.p[k];
                double x;
                if (!p->list) { if (!value(&r, order, p->is, &x)) return NO(b, "it is cut short"); v[p->means] = x; continue; }
                double count;
                if (!value(&r, order, p->count, &count)) return NO(b, "it is cut short");
                if (!(count >= 0. && count <= 1e7)) return NO(b, "a list of %.0f numbers", count);
                for (size_t q = 0; q < (size_t)count; q++) {
                    if (!value(&r, order, p->is, &x)) return NO(b, "it is cut short");
                    if (!l->faces) continue;
                    if (p->means == P_FACE) {
                        if (!(x >= 0. && x < (double)b->at.n)) return NO(b, "face %llu is at a point there is not", (unsigned long long)i);
                        if (b->corner.n >= MOST_CORNERS) return NO(b, "it has more than %d corners", MOST_CORNERS);
                        PUSH(m, b->corner, (uint32_t)x);
                    } else if (p->means == P_UVS) { if (q % 2) AT(b->uv, b->uv.n - 1).c[1] = (float)x; else PUSH(m, b->uv, (V2){{(float)x, 0.f}}); uvs = q / 2 + 1; }
                }
            }
            if (l->points) {
                if (b->at.n >= MOST_CORNERS) return NO(b, "it has more than %d points", MOST_CORNERS);
                PUSH(m, b->at, v3((float)v[P_X], (float)v[P_Y], (float)v[P_Z]));
                if (faced) PUSH(m, b->way, v3((float)v[P_NX], (float)v[P_NY], (float)v[P_NZ]));
                if (tinted) PUSH(m, b->tint, v3(light(whole[0] ? v[P_R] / 255. : v[P_R]), light(whole[1] ? v[P_G] / 255. : v[P_G]), light(whole[2] ? v[P_B] / 255. : v[P_B])));
                if (laid) PUSH(m, b->uv, (V2){{(float)v[P_U], (float)v[P_V]}});
            }
            if (l->faces) {
                const size_t many = b->corner.n - first;
                if (many < 3) { b->corner.n = first; continue; }
                for (size_t q = 0; q < many; q++) {
                    const uint32_t at = AT(b->corner, first + q);
                    PUSH(m, b->corner_uv, uvs == many ? (uint32_t)(b->uv.n - many + q) : laid ? at : NONE_);
                    PUSH(m, b->corner_way, faced ? at : NONE_);
                }
                PUSH(m, b->start, (uint32_t)first);
                PUSH(m, b->face_mat, picture.n ? 0 : NONE_);
                PUSH(m, b->face_part, 0);
            }
        }
    }
    if (!b->start.n) return b->at.n ? NO(b, "it is a cloud of %zu points with no face between them: make a surface of it first (Poisson or a remesh, in Blender or MeshLab)", b->at.n) : NO(b, "it has no face");
    if (picture.n) { Stuff s = plain(picture); s.color[0] = s.color[1] = s.color[2] = 1.; s.file[MAP_COLOR] = picture; s.told = true; PUSH(m, b->mats, s); }
    PUSH(m, b->parts, ((Text){"", 0}));
    return true;
}

// ---- .stl
static bool stl(Body *b, const uint8_t *file, size_t n) {
    Mem *m = b->m;
    Ids table = {0};
    V3s at = {0};
    const size_t count = n >= 84 ? (size_t)file[80] | (size_t)file[81] << 8 | (size_t)file[82] << 16 | (size_t)file[83] << 24 : 0;
    if (count && count <= (n - 84) / 50) {
        if (count > MOST_CORNERS / 3) return NO(b, "it has more than %d triangles", MOST_CORNERS / 3);
        for (size_t f = 0; f < count; f++) for (size_t k = 0; k < 3; k++) { V3 p; memcpy(p.c, file + 84 + f * 50 + 12 + k * 12, 12); PUSH(m, at, p); }
    } else {
        Reader r = {file, file + n, 1};
        if (n < 5 || !jot_alike(word(&r), jot_t("solid"))) return NO(b, "it is no .stl: neither as many triangles as it says nor text that begins with solid");
        while (next_line(&r)) {
            if (!jot_alike(word(&r), jot_t("vertex"))) continue;
            double x[3];
            for (int k = 0; k < 3; k++) if (!spot(word(&r), &x[k])) return NO(b, "line %zu: a corner that is no three numbers", r.line);
            if (at.n >= MOST_CORNERS) return NO(b, "it has more than %d corners", MOST_CORNERS);
            PUSH(m, at, v3((float)x[0], (float)x[1], (float)x[2]));
        }
        at.n = at.n / 3 * 3;
    }
    if (!at.n) return NO(b, "it has no triangle");
    // Points that lie in one place are one, as the file cannot say.
    size_t room = 64;
    while (room < at.n * 2) room *= 2;
    SIZED(m, table, room);
    FILL(table, NONE_);
    for (size_t i = 0; i < at.n; i++) {
        V3 p = at.p[i];
        uint32_t w[3];
        for (int k = 0; k < 3; k++) { if (!(fabsf(p.c[k]) <= 1e30f)) p.c[k] = NAN; if (p.c[k] == 0.f) p.c[k] = 0.f; }
        memcpy(w, p.c, 12);
        size_t h = (size_t)((w[0] * 0x9E3779B97F4A7C15u ^ w[1] * 0xC2B2AE3D27D4EB4Fu ^ w[2] * 0x165667B19E3779F9u) >> 20) & (room - 1);
        while (AT(table, h) != NONE_ && memcmp(&AT(b->at, AT(table, h)), &p, 12)) h = (h + 1) & (room - 1);
        if (AT(table, h) == NONE_) { AT(table, h) = (uint32_t)b->at.n; PUSH(m, b->at, p); }
        PUSH(m, b->corner, AT(table, h));
        PUSH(m, b->corner_uv, NONE_);
        PUSH(m, b->corner_way, NONE_);
        if (i % 3 == 0) { PUSH(m, b->start, (uint32_t)i); PUSH(m, b->face_mat, NONE_); PUSH(m, b->face_part, 0); }
    }
    PUSH(m, b->parts, ((Text){"", 0}));
    return true;
}

// ---- as a .glb
/// A name as a .glb may say it: older programs write their letters one byte each (Latin 1), which is no UTF-8.
static Text called(Mem *m, Text name) {
    Bytes b = {0};
    if (utf8_good((const uint8_t *)name.p, name.n) == name.n) return name;
    for (size_t i = 0; i < name.n; i++) { const uint8_t c = (uint8_t)name.p[i]; if (c < 0x80) PUSH(m, b, c); else { PUSH(m, b, (uint8_t)(0xC0 | c >> 6)); PUSH(m, b, (uint8_t)(0x80 | (c & 0x3F))); } }
    return (Text){(const char *)b.p, b.n};
}
typedef struct { Text name; uint32_t at; } Seen;
LIST(Seen, Seens);
/// seen: each picture that was asked for, by its name, and which of the textures it is; NONE_ for one that is not there or is of no kind a .glb holds.
typedef struct { Mem *m; Bytes bin; Tree *views, *says, *images, *textures; Seens seen; } File;
#define SET(o, key, is) jot_set(f->m, o, key, is)
#define WHOLE(x) jot_whole(f->m, (int64_t)(x))
static size_t viewed(File *f, const void *p, size_t n, unsigned target) {
    while (f->bin.n % 4) PUSH(f->m, f->bin, 0);
    Tree *v = jot_object(f->m);
    SET(v, "buffer", WHOLE(0));
    SET(v, "byteOffset", WHOLE(f->bin.n));
    SET(v, "byteLength", WHOLE(n));
    if (target) SET(v, "target", WHOLE(target));
    bytes_put(f->m, &f->bin, p, n);
    jot_push(f->m, f->views, v);
    return f->views->n - 1;
}
static Tree *says(File *f, const void *p, size_t bytes, size_t many, unsigned kind, const char *type, unsigned target) {
    Tree *a = jot_object(f->m);
    SET(a, "bufferView", WHOLE(viewed(f, p, bytes, target)));
    SET(a, "componentType", WHOLE(kind));
    SET(a, "count", WHOLE(many));
    SET(a, "type", jot_words(f->m, jot_t(type)));
    jot_push(f->m, f->says, a);
    return a;
}
static Tree *texture(File *f, const Body *b, Text name) {
    Bytes p;
    if (!name.n) return NULL;
    // Each picture once, by its name.
    const Text is = called(f->m, name);
    for (size_t i = 0; i < f->seen.n; i++) if (jot_alike(f->seen.p[i].name, is)) {
        if (f->seen.p[i].at == NONE_) return NULL;
        Tree *t = jot_object(f->m);
        SET(t, "index", WHOLE(f->seen.p[i].at));
        return t;
    }
    PUSH(f->m, f->seen, ((Seen){is, NONE_}));
    if (!besides(b, name, &p) || p.n < 12) return NULL;
    const char *kind = !memcmp(p.p, "\x89PNG", 4) ? "image/png" : p.p[0] == 0xff && p.p[1] == 0xd8 ? "image/jpeg" : !memcmp(p.p + 8, "WEBP", 4) ? "image/webp" : NULL;
    if (!kind) return NULL;
    Tree *i = jot_object(f->m), *t = jot_object(f->m), *at = jot_object(f->m);
    SET(i, "name", jot_words(f->m, is));
    SET(i, "mimeType", jot_words(f->m, jot_t(kind)));
    SET(i, "bufferView", WHOLE(viewed(f, p.p, p.n, 0)));
    jot_push(f->m, f->images, i);
    SET(t, "source", WHOLE(f->images->n - 1));
    jot_push(f->m, f->textures, t);
    f->seen.p[f->seen.n - 1].at = (uint32_t)f->textures->n - 1;
    SET(at, "index", WHOLE(f->textures->n - 1));
    return at;
}
static Tree *material(File *f, const Body *b, const Stuff *s) {
    Tree *o = jot_object(f->m), *pbr = jot_object(f->m), *t;
    SET(o, "name", jot_words(f->m, called(f->m, s->name)));
    if (!s->told) return o;
    Tree *color = texture(f, b, s->file[MAP_COLOR]);
    const bool white = color || b->tint.n;                          // what its picture or its points say is its colour
    SET(pbr, "baseColorFactor", jot_reals32(f->m, (const float[]){white ? 1.f : (float)most(0., least(s->color[0], 1.)), white ? 1.f : (float)least(s->color[1], 1.), white ? 1.f : (float)least(s->color[2], 1.), (float)s->there}, 4));
    if (color) SET(pbr, "baseColorTexture", color);
    SET(pbr, "metallicFactor", jot_real(f->m, s->metal));
    // Of a grey picture its green is as good as its red.
    if (s->metal <= 0. && (t = texture(f, b, s->file[MAP_ROUGH]))) SET(pbr, "metallicRoughnessTexture", t); else SET(pbr, "roughnessFactor", jot_real(f->m, s->rough));
    SET(o, "pbrMetallicRoughness", pbr);
    if ((t = texture(f, b, s->file[MAP_BUMP]))) { if (s->bump != 1.) SET(t, "scale", jot_real(f->m, s->bump)); SET(o, "normalTexture", t); }
    const double strong = most(most(s->glow[0], s->glow[1]), s->glow[2]);
    if ((t = texture(f, b, s->file[MAP_GLOW]))) SET(o, "emissiveTexture", t);
    if (strong > 0. || t) {
        const double by = strong > 1. ? strong : 1.;
        SET(o, "emissiveFactor", strong > 0. ? jot_reals32(f->m, (const float[]){(float)(s->glow[0] / by), (float)(s->glow[1] / by), (float)(s->glow[2] / by)}, 3) : jot_reals32(f->m, (const float[]){1.f, 1.f, 1.f}, 3));
        if (strong > 1.) { Tree *x = jot_object(f->m), *e = jot_object(f->m); SET(e, "emissiveStrength", jot_real(f->m, strong)); SET(x, "KHR_materials_emissive_strength", e); SET(o, "extensions", x); }
    }
    if (s->there < 1.) SET(o, "alphaMode", jot_words(f->m, jot_t("BLEND")));
    SET(o, "doubleSided", jot_bool(f->m, true));
    return o;
}
/// A file that says no normals, as every .stl and many a .ply: each corner's own, of the faces round its point that lean less than 40 degrees from it, so that a
/// box has edges and a ball none. Round a point of very many faces each keeps its own.
static void shaded(Body *b, Mesh *t) {
    enum { MANY = 64 };
    const size_t faces = faces_of(t), corners = t->corners.n;
    for (size_t c = 0; c < b->corner_way.n; c++) if (b->corner_way.p[c] != NONE_) return;
    Mem own;
    mem_open(&own);
    Ids first = {0}, at = {0}, now = {0};
    V3s way = {0};
    SIZED(&own, first, t->at.n + 1);
    FILL(first, 0);
    SIZED(&own, at, corners);
    SIZED(&own, way, faces);
    SIZED(b->m, now, corners);
    SIZED(b->m, b->way, corners);
    for (size_t i = 0; i < faces; i++) way.p[i] = face_way(t, i);          // as long as twice its area
    for (size_t c = 0; c < corners; c++) AT(first, AT(t->corners, c) + (size_t)1)++;
    for (size_t p = 0; p < t->at.n; p++) first.p[p + 1] += first.p[p];
    for (size_t c = corners; c--;) at.p[--AT(first, AT(t->corners, c) + (size_t)1)] = (uint32_t)c;
    // Now a point's own begin where the one after it says.
    for (size_t c = 0; c < corners; c++) {
        const size_t p = AT(t->corners, c), from = AT(first, p + 1), to = p + 2 < first.n ? AT(first, p + 2) : corners;
        const V3 mine = way.p[c / 3];
        V3 sum = mine;
        if (to - from <= MANY) {
            sum = v3(0.f, 0.f, 0.f);
            for (size_t i = from; i < to; i++) { const V3 w = way.p[AT(at, i) / 3]; if (dot(w, mine) >= .766f * len(w) * len(mine)) sum = add(sum, w); }
        }
        b->way.p[c] = sum;
        now.p[c] = (uint32_t)c;
    }
    if (!mesh_set(b->m, t, "w", BY_CORNER, &(Data){.kind = OF_U32, .u32 = now})) give_up("a normal for each corner that is not");
    mem_close(&own);
}
typedef struct { uint32_t next; V3 at, way; V2 uv; uint16_t tint[4]; } Vert;
_Static_assert(sizeof(Vert) == 44, "no holes: compared as bytes");
LIST(Vert, Verts);
static V3 y_up(const Body *b, V3 p) { return b->z_up ? v3(p.c[0], p.c[2], -p.c[1]) : p; }
/// Faces `from` to `to` of `order`, all of one part and one material, as one surface.
static Tree *surface(File *f, const Body *b, const Mesh *t, const Keyeds *order, size_t from, size_t to, Ids *head) {
    const Ids *uv = &mesh_layer(t, "u")->data.u32, *way = &mesh_layer(t, "w")->data.u32, *mat = &mesh_layer(t, "m")->data.u32;
    Mem own;
    mem_open(&own);
    Verts vs = {0};
    Ids idx = {0};
    bool laid = true, faced = true;
    for (size_t i = from; i < to; i++) for (size_t k = 0; k < 3; k++) { const size_t c = (size_t)AT(*order, i).v * 3 + k; laid &= AT(*uv, c) != NONE_; faced &= AT(*way, c) != NONE_; }
    for (size_t i = from; i < to; i++) for (size_t k = 0; k < 3; k++) {
        const size_t c = (size_t)AT(*order, i).v * 3 + k;
        const uint32_t p = AT(t->corners, c);
        Vert v = {.at = y_up(b, AT(b->at, p))};
        if (faced) { const V3 w = y_up(b, AT(b->way, AT(*way, c))); const float l = len(w); if (l > 1e-20f && isfinite(l)) v.way = mul(w, 1.f / l); else v.way = v3(0.f, 1.f, 0.f); }
        if (laid) { const V2 q = AT(b->uv, AT(*uv, c)); v.uv = (V2){{q.c[0], 1.f - q.c[1]}}; }
        if (b->tint.n) { for (int q = 0; q < 3; q++) v.tint[q] = (uint16_t)(AT(b->tint, p).c[q] * 65535.f + .5f); v.tint[3] = 65535; }
        uint32_t at = AT(*head, p);
        while (at != NONE_) { v.next = AT(vs, at).next; if (!memcmp(&v, &AT(vs, at), sizeof v)) break; at = v.next; }
        if (at == NONE_) { at = (uint32_t)vs.n; v.next = AT(*head, p); AT(*head, p) = at; PUSH(&own, vs, v); }
        PUSH(&own, idx, at);
    }
    for (size_t i = from; i < to; i++) for (size_t k = 0; k < 3; k++) AT(*head, AT(t->corners, (size_t)AT(*order, i).v * 3 + k)) = NONE_;
    Tree *p = jot_object(f->m), *a = jot_object(f->m), *s;
    Floats d = {0};
    float lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
#define PUT(n_, type, target) says(f, d.p, d.n * sizeof *d.p, d.n / (n_), 5126, type, target)
    for (size_t i = 0; i < vs.n; i++) for (int k = 0; k < 3; k++) { const float x = vs.p[i].at.c[k]; PUSH(&own, d, x); lo[k] = leastf(lo[k], x); hi[k] = mostf(hi[k], x); }
    s = PUT(3, "VEC3", 34962);
    SET(s, "min", jot_reals32(f->m, lo, 3));
    SET(s, "max", jot_reals32(f->m, hi, 3));
    SET(a, "POSITION", WHOLE(f->says->n - 1));
    if (faced) { d.n = 0; for (size_t i = 0; i < vs.n; i++) for (int k = 0; k < 3; k++) PUSH(&own, d, vs.p[i].way.c[k]); PUT(3, "VEC3", 34962); SET(a, "NORMAL", WHOLE(f->says->n - 1)); }
    if (laid) { d.n = 0; for (size_t i = 0; i < vs.n; i++) for (int k = 0; k < 2; k++) PUSH(&own, d, vs.p[i].uv.c[k]); PUT(2, "VEC2", 34962); SET(a, "TEXCOORD_0", WHOLE(f->says->n - 1)); }
#undef PUT
    if (b->tint.n) {
        LIST(uint16_t, Shorts);
        Shorts c = {0};
        for (size_t i = 0; i < vs.n; i++) for (int k = 0; k < 4; k++) PUSH(&own, c, vs.p[i].tint[k]);
        s = says(f, c.p, c.n * sizeof *c.p, vs.n, 5123, "VEC4", 34962);
        SET(s, "normalized", jot_bool(f->m, true));
        SET(a, "COLOR_0", WHOLE(f->says->n - 1));
    }
    SET(p, "attributes", a);
    says(f, idx.p, idx.n * sizeof *idx.p, idx.n, 5125, "SCALAR", 34963);
    SET(p, "indices", WHOLE(f->says->n - 1));
    const uint32_t m = AT(*mat, AT(*order, from).v);
    if (m != NONE_) SET(p, "material", WHOLE(m));
    mem_close(&own);
    return p;
}
static const char *written(Mem *m, Body *b, Bytes *out) {
    Mem *own = b->m;
    PUSH(own, b->start, (uint32_t)b->corner.n);
    Mesh whole = mesh_of_faces(own, b->at, b->start, b->corner);
    const Data uv = {.kind = OF_U32, .u32 = b->corner_uv}, way = {.kind = OF_U32, .u32 = b->corner_way}, mat = {.kind = OF_U32, .u32 = b->face_mat}, part = {.kind = OF_U32, .u32 = b->face_part};
    if (!mesh_set(own, &whole, "u", BY_CORNER, &uv) || !mesh_set(own, &whole, "w", BY_CORNER, &way) || !mesh_set(own, &whole, "m", BY_FACE, &mat) || !mesh_set(own, &whole, "p", BY_FACE, &part)) give_up("a list that is not as long as its mesh");
    const char *wrong = mesh_wrong(&whole);
    if (wrong) return jot_fmt(m, "%s", wrong);
    Mesh t = mesh_triangulate(own, &whole);
    const size_t faces = faces_of(&t);
    if (!faces) return "it has no face that has an area";
    shaded(b, &t);
    Keyeds order = {0}, spare = {0};
    const Ids *of = &mesh_layer(&t, "p")->data.u32, *with = &mesh_layer(&t, "m")->data.u32;
    for (size_t i = 0; i < faces; i++) PUSH(own, order, ((Keyed){(uint64_t)AT(*of, i) << 32 | AT(*with, i), (uint32_t)i}));
    sort_keyed(own, &order, &spare, 1);
    Ids head = {0};
    SIZED(own, head, b->at.n);
    FILL(head, NONE_);
    File file = {.m = own, .views = jot_list(own), .says = jot_list(own), .images = jot_list(own), .textures = jot_list(own)}, *f = &file;
    Tree *doc = jot_object(own), *asset = jot_object(own), *nodes = jot_list(own), *meshes = jot_list(own), *mats = jot_list(own), *scenes = jot_list(own), *scene = jot_object(own), *roots = jot_list(own), *prims = NULL;
    for (size_t i = 0, to; i < faces; i = to) {
        const uint32_t at = AT(*of, AT(order, i).v);
        for (to = i; to < faces && AT(order, to).key == AT(order, i).key; to++) {}
        if (!i || at != AT(*of, AT(order, i - 1).v)) {
            Tree *n = jot_object(own), *x = jot_object(own);
            const Text name = AT(b->parts, at);
            if (name.n) { SET(n, "name", jot_words(own, called(own, name))); SET(x, "name", jot_words(own, called(own, name))); }
            prims = jot_list(own);
            SET(n, "mesh", WHOLE(meshes->n));
            SET(x, "primitives", prims);
            jot_push(own, meshes, x);
            jot_push(own, roots, WHOLE(nodes->n));
            jot_push(own, nodes, n);
        }
        jot_push(own, prims, surface(f, b, &t, &order, i, to, &head));
    }
    for (size_t i = 0; i < b->mats.n; i++) jot_push(own, mats, material(f, b, &b->mats.p[i]));
    SET(asset, "version", jot_words(own, jot_t("2.0")));
    SET(asset, "generator", jot_words(own, jot_t("brought, by relay-art")));
    SET(doc, "asset", asset);
    SET(doc, "scene", WHOLE(0));
    SET(scene, "nodes", roots);
    jot_push(own, scenes, scene);
    SET(doc, "scenes", scenes);
    SET(doc, "nodes", nodes);
    SET(doc, "meshes", meshes);
    if (mats->n) SET(doc, "materials", mats);
    if (f->images->n) { SET(doc, "textures", f->textures); SET(doc, "images", f->images); }
    SET(doc, "accessors", f->says);
    SET(doc, "bufferViews", f->views);
    while (f->bin.n % 4) PUSH(own, f->bin, 0);
    Tree *buffers = jot_list(own), *one_ = jot_object(own);
    SET(one_, "byteLength", WHOLE(f->bin.n));
    jot_push(own, buffers, one_);
    SET(doc, "buffers", buffers);
    return probe_bound(m, doc, &f->bin, out);
}
/// A scanner writes NaN for what it did not see: a face at such a point goes, and the rest is read.
static bool sound(Body *b) {
    static const float FAR = 1e9f;
    size_t kept = 0, to = 0;
    const size_t faces = b->start.n;
    for (size_t i = 0; i < b->at.n; i++) { V3 *p = &b->at.p[i]; for (int k = 0; k < 3; k++) if (!(fabsf(p->c[k]) <= FAR)) p->c[k] = NAN; }
    for (size_t i = 0; i < b->tint.n; i++) for (int k = 0; k < 3; k++) { float *x = &b->tint.p[i].c[k]; *x = *x > 0.f ? leastf(*x, 1.f) : 0.f; }
    for (size_t i = 0; i < b->uv.n; i++) for (int k = 0; k < 2; k++) if (!(fabsf(b->uv.p[i].c[k]) <= FAR)) b->uv.p[i].c[k] = 0.f;
    for (size_t f = 0; f < faces; f++) {
        const size_t from = b->start.p[f], end = f + 1 < faces ? b->start.p[f + 1] : b->corner.n;
        bool good = true;
        for (size_t c = from; c < end; c++) { const V3 p = AT(b->at, AT(b->corner, c)); good &= !isnan(p.c[0]) && !isnan(p.c[1]) && !isnan(p.c[2]); }
        if (!good) continue;
        b->start.p[kept] = (uint32_t)to;
        b->face_mat.p[kept] = b->face_mat.p[f];
        b->face_part.p[kept++] = b->face_part.p[f];
        for (size_t c = from; c < end; c++, to++) { b->corner.p[to] = b->corner.p[c]; b->corner_uv.p[to] = b->corner_uv.p[c]; b->corner_way.p[to] = b->corner_way.p[c]; }
    }
    b->start.n = b->face_mat.n = b->face_part.n = kept;
    b->corner.n = b->corner_uv.n = b->corner_way.n = to;
    for (size_t i = 0; i < b->at.n; i++) if (isnan(b->at.p[i].c[0]) || isnan(b->at.p[i].c[1]) || isnan(b->at.p[i].c[2])) b->at.p[i] = v3(0.f, 0.f, 0.f);
    return kept || NO(b, "all its faces are at points that are no numbers (NaN or infinite)");
}
const char *brought_glb(Mem *m, const char *path, const uint8_t *file, size_t n, ProbeFrom from, Bytes *out) {
    Mem own;
    mem_open(&own);
    Body b = {.m = &own, .from = from, .z_up = !ends(path, ".obj")};
    const bool good = ends(path, ".obj") ? obj(&b, file, n) : ends(path, ".ply") ? ply(&b, file, n) : stl(&b, file, n);
    const char *why = good && sound(&b) ? written(m, &b, out) : jot_fmt(m, "%s", b.why);
    mem_close(&own);
    return why;
}
