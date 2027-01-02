// A mesh as numpy writes it, `np.savez("raw.npz", v=V, f=F, c=C)`: a zip of arrays, each a line of text and its numbers. It becomes the .glb it would have
// been, so that whatever reads one reads this. Points as the recipe has them (metres, Z up); colours as a screen has them, by point.
#include "model/npz.h"
#include "file/flate.h"
#include "file/json.h"
#include "solid/in.h"
#include "other/miniz_ask.h"
#include <ctype.h>

enum { NPZ_MOST = 1 << 30 };        // bytes of one array
static uint32_t at16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t at32(const uint8_t *p) { return at16(p) | at16(p + 2) << 16; }
bool import_is_npz(const void *file, size_t n) { return n >= 4 && !memcmp(file, "PK\3\4", 4); }

typedef ImportArray Array;
typedef ImportArrays Arrays;
static const char *after_key(const char *head, const char *key) { const char *p = strstr(head, key); if (!p) return NULL; p += strlen(key); while (*p == ' ' || *p == ':') p++; return p; }
static Why array_of(Mem *m, const uint8_t *p, size_t n, Array *a) {
    if (n < 12 || memcmp(p, "\x93NUMPY", 6)) return "is no array of numpy's";
    const size_t from = p[6] == 1 ? 10 : 12, more = p[6] == 1 ? at16(p + 8) : at32(p + 8);
    if (more > n - from) return "is cut short";
    Bytes text = {0};
    bytes_put(m, &text, p + from, more);
    PUSH(m, text, 0);
    const char *head = (const char *)text.p, *descr = after_key(head, "'descr'"), *turned = after_key(head, "'fortran_order'"), *shape = after_key(head, "'shape'");
    if (!descr || !turned || !shape || descr[0] != '\'' || shape[0] != '(') return "has no head that can be read";
    if (descr[1] == '>' || !descr[1] || !descr[2] || !strchr("fiub", descr[2]) || !isdigit((unsigned char)descr[3]) || descr[4] != '\'') return "is not of plain numbers (float32, float64, int32, int64, uint8): .astype(np.float32) makes it so";
    a->kind = descr[2] == 'b' ? 'u' : descr[2];      // yes and no are 1 and 0
    a->size = (size_t)(descr[3] - '0');
    a->turned = !strncmp(turned, "True", 4);
    if (!(a->size == 1 || a->size == 2 || a->size == 4 || a->size == 8) || (a->kind == 'f' && a->size < 2)) return "is not of plain numbers (float32, float64, int32, int64, uint8): .astype(np.float32) makes it so";
    size_t dims[3] = {0, 1, 1}, many = 0;
    for (const char *s = shape + 1; *s && *s != ')';) {
        if (!isdigit((unsigned char)*s)) { s++; continue; }
        size_t x = 0;
        while (isdigit((unsigned char)*s)) { if (x > NPZ_MOST) return "is too large"; x = x * 10 + (size_t)(*s++ - '0'); }
        if (many == 3) return "has more than three dimensions";
        dims[many++] = x;
    }
    a->rows = many ? dims[0] : 1;          // a number by itself
    a->deep = many == 3 ? dims[1] : 1;
    a->each = many == 3 ? dims[2] : dims[1];
    // A picture of one number a pixel.
    if (many == 2 && a->each > 16) { a->deep = a->each; a->each = 1; }
    a->p = p + from + more;
    if (a->each > 16) return many == 3 && a->rows <= 4 ? "has its numbers first, (3, high, wide): np.moveaxis(a, 0, -1) puts them last, (high, wide, 3)" : "has more than 16 numbers a place";
    if (!a->deep || !a->each) return "is empty";
    if (a->rows > (n - from - more) / a->size / a->each / a->deep) return "is cut short";
    return NULL;
}
static const uint8_t *spot(const Array *a, size_t row, size_t col, size_t k) {
    if (row >= a->rows || col >= a->deep || k >= a->each) give_up("past an array's end");
    return a->p + (a->turned ? (k * a->deep + col) * a->rows + row : (row * a->deep + col) * a->each + k) * a->size;
}
/// A float of two bytes.
static double half_at(uint32_t u) {
    const int e = (int)(u >> 10 & 31);
    const double m = (double)(u & 1023), x = e == 31 ? (m > 0. ? (double)NAN : (double)INFINITY) : e ? ldexp(1. + m / 1024., e - 15) : ldexp(m, -24);
    return u >> 15 ? -x : x;
}
uint16_t import_half(float x) {
    const uint32_t sign = signbit(x) ? 0x8000u : 0u;
    x = fabsf(x);
    if (!isfinite(x)) return (uint16_t)(sign | (isnan(x) ? 0x7e00u : 0x7c00u));
    if (x >= 65520.f) return (uint16_t)(sign | 0x7c00u);
    int e = 0;
    (void)frexp((double)x, &e);
    // Under the smallest whole one all have the same step.
    const int at = e - 1 < -14 ? -14 : e - 1;
    const uint32_t m = (uint32_t)lrintf(ldexpf(x, 10 - at));
    return (uint16_t)(sign | (x >= 0x1p-14f ? ((uint32_t)(at + 15) << 10) + m - 1024u : m));
}
double import_at(const Array *a, size_t row, size_t col, size_t k) {
    const uint8_t *p = spot(a, row, col, k);
    if (a->kind == 'f' && a->size == 2) return half_at(at16(p));
    if (a->kind == 'f') { float f; double d; if (a->size == 4) { memcpy(&f, p, 4); return (double)f; } memcpy(&d, p, 8); return d; }
    uint64_t u = 0;
    memcpy(&u, p, a->size);
    if (a->kind == 'i' && a->size < 8 && u >> (a->size * 8 - 1)) return (double)((int64_t)u - ((int64_t)1 << a->size * 8));
    return a->kind == 'i' ? (double)(int64_t)u : (double)u;
}
static double real_at(const Array *a, size_t row, size_t k) { return import_at(a, row, 0, k); }
/// By its list at the end: what goes before each may be written before its size was known.
Why import_arrays(Mem *m, const void *file, size_t n, const char *const *need, size_t many_needed, Arrays *out) {
    const uint8_t *p = file;
    size_t end = n < 22 ? 0 : n - 22;
    while (end && at32(p + end) != 0x06054b50 && n - end < 65557) end--;
    if (n < 22 || at32(p + end) != 0x06054b50) return "is cut short: a zip's list of what is in it is missing";
    size_t at = at32(p + end + 16);
    const size_t many = at16(p + end + 10);
    for (size_t i = 0; i < many; i++) {
        if (at > n || n - at < 46 || at32(p + at) != 0x02014b50) return "has a list of what is in it that cannot be read";
        const uint8_t *e = p + at;
        const size_t how = at16(e + 10), packed = at32(e + 20), size = at32(e + 24), name = at16(e + 28), from = at32(e + 42);
        if (n - at - 46 < name) return "is cut short";
        at += 46 + name + at16(e + 30) + at16(e + 32);
        size_t is = name >= 4 && !memcmp(e + 46 + name - 4, ".npy", 4) ? name - 4 : name;
        Array a = {0};
        if (is >= sizeof a.name) is = sizeof a.name - 1;
        memcpy(a.name, e + 46, is);
        for (size_t k = 0; k < is; k++) a.name[k] = a.name[k] >= 32 && a.name[k] < 127 ? (char)tolower(a.name[k]) : '?';
        if (packed == UINT32_MAX || size > NPZ_MOST) return solid_why(m, "has an array %s of over 1 GB", a.name);
        if (from > n || n - from < 30 || at32(p + from) != 0x04034b50) return "is cut short";
        const size_t skip = 30 + at16(p + from + 26) + at16(p + from + 28);
        if (skip > n - from || packed > n - from - skip) return "is cut short";
        const uint8_t *b = p + from + skip;
        if (how == 8) {
            // Deflate makes at most 1032 bytes of one.
            if (size / 1040 > packed) return solid_why(m, "has an array %s that cannot be unpacked", a.name);
            Bytes to = {0};
            SIZED(m, to, size + 1);
            if (tinfl_decompress_mem_to_mem(to.p, size, b, packed, 0) != size) return solid_why(m, "has an array %s that cannot be unpacked", a.name);
            b = to.p;
        } else if (how || size != packed) return solid_why(m, "has an array %s packed in a way that is not read: np.savez or np.savez_compressed", a.name);
        const Why why = array_of(m, b, size, &a);
        // Something else beside them is nobody's trouble.
        if (!why) PUSH(m, *out, a);
        else for (size_t k = 0; k < many_needed; k++) if (!strcmp(a.name, need[k])) return solid_why(m, "has an array %s that %s", a.name, why);
    }
    return NULL;
}
// ---- written
static void in16(Mem *m, Bytes *b, size_t x) { PUSH(m, *b, (uint8_t)(x & 255)); PUSH(m, *b, (uint8_t)(x >> 8 & 255)); }
static void in32(Mem *m, Bytes *b, size_t x) { in16(m, b, x & 0xffff); in16(m, b, x >> 16); }
static void entry(Mem *m, Bytes *b, const char *name, uint32_t sum, size_t size) {
    // Version 2.0, as they are, no time.
    in16(m, b, 20); in16(m, b, 0); in16(m, b, 0); in16(m, b, 0); in16(m, b, 33); in32(m, b, sum); in32(m, b, size); in32(m, b, size);
    in16(m, b, strlen(name)); in16(m, b, 0);
}
Bytes import_npz_of(Mem *m, const ImportArray *of, size_t n) {
    Bytes out = {0}, list = {0};
    size_t all = 1024;
    for (size_t i = 0; i < n; i++) all += of[i].rows * of[i].deep * of[i].each * of[i].size + 512;
    if (all > (size_t)3 << 30) give_up("arrays of over 3 GB");
    (void)bytes_more(m, &out, all);
    out.n = 0;
    Crc sums;
    crc_open(&sums);
    for (size_t i = 0; i < n; i++) {
        const ImportArray *a = &of[i];
        const size_t size = a->rows * a->deep * a->each * a->size, from = out.n;
        const char *shape = a->deep > 1 && a->each > 1 ? solid_why(m, "%zu, %zu, %zu", a->rows, a->deep, a->each) : a->deep > 1 || a->each > 1 ? solid_why(m, "%zu, %zu", a->rows, a->deep > 1 ? a->deep : a->each) : solid_why(m, "%zu,", a->rows);
        const char *head = solid_why(m, "{'descr': '%s%c%zu', 'fortran_order': False, 'shape': (%s), }", a->size > 1 ? "<" : "|", a->kind, a->size, shape), *name = solid_why(m, "%s.npy", a->name);
        // The numbers begin at a multiple of 64.
        const size_t wide_ = (10 + strlen(head) + 1 + 63) / 64 * 64;
        Bytes top = {0};
        bytes_put(m, &top, "\x93NUMPY\x01\x00", 8);
        in16(m, &top, wide_ - 10);
        bytes_put(m, &top, head, strlen(head));
        while (top.n < wide_ - 1) PUSH(m, top, ' ');
        PUSH(m, top, '\n');
        const uint32_t sum = file_crc(&sums, file_crc(&sums, 0, top.p, top.n), a->p, size);
        in32(m, &out, 0x04034b50);
        entry(m, &out, name, sum, top.n + size);
        bytes_put(m, &out, name, strlen(name));
        bytes_put(m, &out, top.p, top.n);
        bytes_put(m, &out, a->p, size);
        in32(m, &list, 0x02014b50);
        in16(m, &list, 20);
        entry(m, &list, name, sum, top.n + size);
        in16(m, &list, 0); in16(m, &list, 0); in16(m, &list, 0); in32(m, &list, 0); in32(m, &list, from);
        bytes_put(m, &list, name, strlen(name));
    }
    const size_t from = out.n;
    bytes_put(m, &out, list.p, list.n);
    in32(m, &out, 0x06054b50); in32(m, &out, 0); in16(m, &out, n); in16(m, &out, n); in32(m, &out, list.n); in32(m, &out, from); in16(m, &out, 0);
    return out;
}
static const Array *called(const Arrays *l, const char *const *names, size_t n) {
    for (size_t k = 0; k < n; k++) for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, names[k])) return &l->p[i];
    return NULL;
}
static uint8_t eighth(double x) { return x >= 1. ? 255 : x > 0. ? (uint8_t)(x * 255. + .5) : 0; }
/// A light's share of a screen's.
static double light_of(double x) { return x <= .04045 ? x / 12.92 : pow((x + .055) / 1.055, 2.4); }
/// The normals an .npz cannot hold, as the door's own are: of the faces round a point those within 50 degrees of the corner's own. `is`: the point each new one is; `corners` count the new ones after.
static void split(Mem *m, const uint8_t *at, size_t points, uint32_t *corners, size_t n, Ids *is, Floats *ways) {
    Ids from = {0}, of = {0};
    Floats flat = {0};
    SIZED(m, from, points + 2);
    SIZED(m, of, n);
    SIZED(m, flat, n);
    FILL(from, 0);
    for (size_t c = 0; c < n; c++) AT(from, corners[c] + 2)++;
    for (size_t i = 2; i < from.n; i++) from.p[i] += from.p[i - 1];
    for (size_t c = 0; c < n; c++) of.p[AT(from, corners[c] + 1)++] = (uint32_t)c;
    for (size_t t = 0; t < n; t += 3) {
        float p[3][3], a[3], b[3];
        for (size_t k = 0; k < 3; k++) memcpy(p[k], at + corners[t + k] * (size_t)12, 12);
        for (int k = 0; k < 3; k++) { a[k] = p[1][k] - p[0][k]; b[k] = p[2][k] - p[0][k]; }
        for (size_t k = 0; k < 3; k++) flat.p[t + k] = a[(k + 1) % 3] * b[(k + 2) % 3] - a[(k + 2) % 3] * b[(k + 1) % 3];
    }
    for (size_t i = 0; i < points; i++) {
        const size_t first = is->n, a = from.p[i], b = from.p[i + 1];
        for (size_t c = a; c < b; c++) {
            if (c > a && b - a > 256) { corners[of.p[c]] = (uint32_t)first; continue; }
            const float *own = SPAN(flat, of.p[c] / 3 * 3, 3), l = sqrtf(own[0] * own[0] + own[1] * own[1] + own[2] * own[2]);
            float sum[3] = {0.f, 0.f, 0.f};
            // Round a point where thousands meet, one way for all.
            for (size_t e = a; e < b; e++) {
                const float *x = SPAN(flat, of.p[e] / 3 * 3, 3), q = sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
                if (b - a > 256 || own[0] * x[0] + own[1] * x[1] + own[2] * x[2] >= .6427876f * l * q) for (int k = 0; k < 3; k++) sum[k] += x[k];
            }
            const float s = sqrtf(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
            for (int k = 0; k < 3; k++) sum[k] = s > 0.f && isfinite(s) ? sum[k] / s : k == 1 ? 1.f : 0.f;
            size_t to = first;
            while (to < is->n && !(fabsf(ways->p[to * 3] - sum[0]) < 1e-4f && fabsf(ways->p[to * 3 + 1] - sum[1]) < 1e-4f && fabsf(ways->p[to * 3 + 2] - sum[2]) < 1e-4f)) to++;
            if (to == is->n) { PUSH(m, *is, (uint32_t)i); for (int k = 0; k < 3; k++) PUSH(m, *ways, sum[k]); }
            corners[of.p[c]] = (uint32_t)to;
        }
    }
}
/// `seen`: for looking at, with normals and the light's colours; else its points as they are, and a screen's.
static Why npz_glb(Mem *mem, const void *file, size_t n, bool seen, bool *colored, Bytes *glb) {
    static const char *const POINTS[] = {"v", "verts", "vertices", "points", "positions", "p"}, *const FACES[] = {"f", "faces", "tris", "triangles", "t"}, *const COLORS[] = {"c", "colors", "colours", "color", "rgb", "vc"};
    static const char ASKED[] = "np.savez(path, v=points, f=triangles, c=colors): v (n, 3) floats in metres, Z up; f (m, 3) whole numbers from 0; c, if any, (n, 3) by point, 0..1 or uint8, as a screen has them";
    Mem own;
    mem_open(&own);
    Arrays all = {0};
    static const char *const NEED[] = {"v", "f", "c"};
    Why bad = import_arrays(&own, file, n, NEED, 3, &all);
    const Array *v = called(&all, POINTS, sizeof POINTS / sizeof *POINTS), *f = called(&all, FACES, sizeof FACES / sizeof *FACES), *c = called(&all, COLORS, sizeof COLORS / sizeof *COLORS);
    for (size_t i = 0; i < all.n && !bad; i++) if (all.p[i].deep > 1 && (&all.p[i] == v || &all.p[i] == f || &all.p[i] == c)) {
        const Array *a = &all.p[i];
        if (a->each == 1 && (a->rows == 3 || a->rows == 4)) bad = solid_why(&own, "has %s lying down, (%zu, %zu): turn it, %s.T is (%zu, %zu)", a->name, a->rows, a->deep, a->name, a->deep, a->rows);
        else bad = solid_why(&own, "has an array %s that is no row of three numbers for each, but (%zu, %zu%s)", a->name, a->rows, a->deep, a->each > 1 ? ", .." : "");
    }
    if (bad) bad = solid_why(mem, "it %s", bad);
    else if (!v || !f) {
        const char *l = "";
        for (size_t i = 0; i < all.n && i < 8; i++) l = solid_why(&own, "%s%s%s", l, i ? ", " : "", all.p[i].name);
        bad = solid_why(mem, "it has no array for its %s, only %s: %s", !v && !f ? "points and its triangles" : v ? "triangles, f" : "points, v", *l ? l : "nothing", ASKED);
    } else if (v->rows == 3 && v->each > 3) bad = solid_why(mem, "it has v lying down, (3, %zu): turn it, v.T is (%zu, 3)", v->each, v->each);
    else if (!v->rows) bad = solid_why(mem, "it has no points at all, v is (0, %zu)", v->each);
    else if (v->each != 3) bad = solid_why(mem, "its points are (%zu, %zu): %s", v->rows, v->each, ASKED);
    else if ((f->each != 3 && f->each != 4) || !f->rows || f->kind == 'f') bad = solid_why(mem, "its faces are (%zu, %zu)%s: %s", f->rows, f->each, f->kind == 'f' ? " and no whole numbers" : "", ASKED);
    else if (c && (c->rows != v->rows || c->each < 3 || c->each > 4)) bad = solid_why(mem, "its colors are (%zu, %zu) for %zu points: %s", c->rows, c->each, v->rows, ASKED);
    else if (v->rows >= UINT32_MAX / 16 || f->rows >= UINT32_MAX / 32) bad = "it is too large";
    if (bad) { mem_close(&own); return bad; }
    Bytes data = {0};
    double lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
    uint8_t *to = bytes_more(&own, &data, v->rows * 12);
    for (size_t i = 0; i < v->rows && !bad; i++) {
        const float p[3] = {(float)real_at(v, i, 0), (float)real_at(v, i, 2), -(float)real_at(v, i, 1)};
        for (int k = 0; k < 3; k++) {
            if (!(fabsf(p[k]) < 1e9f)) {
                size_t more = 0;
                for (size_t q = i + 1; q < v->rows; q++) more += !(fabs(real_at(v, q, 0)) < 1e9 && fabs(real_at(v, q, 1)) < 1e9 && fabs(real_at(v, q, 2)) < 1e9);
                bad = solid_why(mem, "its point %zu is at (%g, %g, %g), which is no place%s", i, real_at(v, i, 0), real_at(v, i, 1), real_at(v, i, 2), more ? solid_why(&own, "; nor are %zu more", more) : "");
                break;
            }
            lo[k] = least(lo[k], (double)p[k]); hi[k] = most(hi[k], (double)p[k]);
        }
        memcpy(to + i * 12, p, 12);
    }
    if (!bad && !(hi[0] > lo[0] || hi[1] > lo[1] || hi[2] > lo[2])) bad = solid_why(mem, "its %zu points all lie in one place, (%g, %g, %g)", v->rows, lo[0], -hi[2], lo[1]);
    const size_t cut = f->each - 2, corners = f->rows * cut * 3, colors_at = data.n;
    if (c) {
        // Whole numbers go to 255; others to 1, or to 255 where any is over 1.
        double by = c->kind == 'f' ? 1. : 1. / 255.;
        for (size_t i = 0; i < c->rows && c->kind == 'f'; i++) for (size_t k = 0; k < 3; k++) if (real_at(c, i, k) > 1.5) by = 1. / 255.;
        to = bytes_more(&own, &data, c->rows * 4);
        for (size_t i = 0; i < c->rows; i++) { for (size_t k = 0; k < 3; k++) { const double x = real_at(c, i, k) * by; to[i * 4 + k] = eighth(seen ? light_of(x) : x); } to[i * 4 + 3] = 255; }
    }
    const size_t faces_at = data.n;
    to = bytes_more(&own, &data, corners * 4);
    for (size_t i = 0; i < f->rows && !bad; i++) {
        uint32_t q[4] = {0};
        for (size_t k = 0; k < f->each && !bad; k++) {
            const double x = real_at(f, i, k);
            if (!(x >= 0. && x < (double)v->rows)) {
                double least_ = INFINITY;
                for (size_t r = 0; r < f->rows; r++) for (size_t e = 0; e < f->each; e++) least_ = least(least_, real_at(f, r, e));
                bad = solid_why(mem, "its face %zu has the point %.0f, and there are points 0 to %zu%s", i, x, v->rows - 1, least_ == 1. && x == (double)v->rows ? ": it counts from 1; f - 1 is right" : "");
            } else q[k] = (uint32_t)x;
        }
        for (size_t t = 0; t < cut; t++) memcpy(to + (i * cut + t) * 12, (uint32_t[3]){q[0], q[t + 1], q[t + 2]}, 12);
    }
    if (bad) { mem_close(&own); return bad; }
    size_t points = v->rows, faces_from = faces_at, colors_from = colors_at, ways_from = 0;
    if (seen) {
        Ids is = {0}, turn = {0};
        Floats ways = {0};
        Bytes more = {0};
        SIZED(&own, turn, corners);
        copy(turn.p, data.p + faces_at, corners * 4);
        split(&own, data.p, v->rows, turn.p, corners, &is, &ways);
        for (size_t i = 0; i < is.n; i++) bytes_put(&own, &more, data.p + is.p[i] * (size_t)12, 12);
        colors_from = more.n;
        for (size_t i = 0; i < is.n && c; i++) bytes_put(&own, &more, data.p + colors_at + is.p[i] * (size_t)4, 4);
        faces_from = more.n;
        bytes_put(&own, &more, turn.p, corners * 4);
        ways_from = more.n;
        bytes_put(&own, &more, ways.p, ways.n * 4);
        points = is.n;
        data = more;
    }
    JsonOut j = json_out(&own, false);
#define KEY(k) json_key(&j, k)
#define WHOLE(k, x) do { KEY(k); json_whole(&j, x); } while (0)
#define SAID(k, x) do { KEY(k); json_say(&j, x); } while (0)
#define EACH(k, a) do { KEY(k); json_open(&j, '['); for (int i_ = 0; i_ < 3; i_++) json_real(&j, (a)[i_]); json_close(&j, ']'); } while (0)
    const size_t starts[4] = {0, faces_from, seen ? ways_from : colors_from, colors_from}, ends[4] = {colors_from, seen ? ways_from : data.n, seen ? data.n : faces_from, faces_from}, sets = 2 + (c != NULL) + seen;
    json_open(&j, '{');
    KEY("asset"); json_open(&j, '{'); SAID("version", "2.0"); json_close(&j, '}');
    WHOLE("scene", 0);
    KEY("scenes"); json_open(&j, '['); json_open(&j, '{'); KEY("nodes"); json_open(&j, '['); json_whole(&j, 0); json_close(&j, ']'); json_close(&j, '}'); json_close(&j, ']');
    KEY("nodes"); json_open(&j, '['); json_open(&j, '{'); WHOLE("mesh", 0); json_close(&j, '}'); json_close(&j, ']');
    KEY("materials"); json_open(&j, '['); json_open(&j, '{'); SAID("name", "Sculpt"); KEY("pbrMetallicRoughness"); json_open(&j, '{'); WHOLE("metallicFactor", 0); KEY("roughnessFactor"); json_real(&j, .7); json_close(&j, '}'); json_close(&j, '}'); json_close(&j, ']');
    KEY("meshes"); json_open(&j, '['); json_open(&j, '{'); SAID("name", "Sculpt"); KEY("primitives"); json_open(&j, '['); json_open(&j, '{');
    KEY("attributes"); json_open(&j, '{'); WHOLE("POSITION", 0); if (seen) WHOLE("NORMAL", 2); if (c) WHOLE("COLOR_0", seen ? 3 : 2); json_close(&j, '}');
    WHOLE("indices", 1); WHOLE("material", 0); json_close(&j, '}'); json_close(&j, ']'); json_close(&j, '}'); json_close(&j, ']');
    KEY("accessors"); json_open(&j, '[');
    json_open(&j, '{'); WHOLE("bufferView", 0); WHOLE("componentType", 5126); WHOLE("count", points); SAID("type", "VEC3"); EACH("min", lo); EACH("max", hi); json_close(&j, '}');
    json_open(&j, '{'); WHOLE("bufferView", 1); WHOLE("componentType", 5125); WHOLE("count", corners); SAID("type", "SCALAR"); json_close(&j, '}');
    if (seen) { json_open(&j, '{'); WHOLE("bufferView", 2); WHOLE("componentType", 5126); WHOLE("count", points); SAID("type", "VEC3"); json_close(&j, '}'); }
    if (c) { json_open(&j, '{'); WHOLE("bufferView", seen ? 3 : 2); WHOLE("componentType", 5121); KEY("normalized"); json_word(&j, "true"); WHOLE("count", points); SAID("type", "VEC4"); json_close(&j, '}'); }
    json_close(&j, ']');
    KEY("bufferViews"); json_open(&j, '[');
    for (size_t i = 0; i < sets; i++) { json_open(&j, '{'); WHOLE("buffer", 0); WHOLE("byteOffset", starts[i]); WHOLE("byteLength", ends[i] - starts[i]); json_close(&j, '}'); }
    json_close(&j, ']');
    KEY("buffers"); json_open(&j, '['); json_open(&j, '{'); WHOLE("byteLength", data.n); json_close(&j, '}'); json_close(&j, ']');
    json_close(&j, '}');
    while (j.to.n % 4) PUSH(&own, j.to, ' ');
    if (data.n > UINT32_MAX - j.to.n - 28) { mem_close(&own); return "it is too large"; }
    *glb = (Bytes){0};
    bytes_put(mem, glb, "glTF", 4);
    bytes_u32(mem, glb, 2);
    bytes_u32(mem, glb, (uint32_t)(28 + j.to.n + data.n));
    bytes_u32(mem, glb, (uint32_t)j.to.n);
    bytes_u32(mem, glb, 0x4E4F534A);
    bytes_put(mem, glb, j.to.p, j.to.n);
    bytes_u32(mem, glb, (uint32_t)data.n);
    bytes_u32(mem, glb, 0x004E4942);
    bytes_put(mem, glb, data.p, data.n);
    if (colored) *colored = c != NULL;
    mem_close(&own);
    return NULL;
}
Why import_npz(Mem *mem, const void *file, size_t n, bool *colored, Bytes *glb) { return npz_glb(mem, file, n, false, colored, glb); }
Why import_over(Mem *mem, Bytes *file) {
    Bytes glb = {0};
    const Why why = import_is_npz(file->p, file->n) ? npz_glb(mem, file->p, file->n, true, NULL, &glb) : NULL;
    if (glb.n && !why) *file = glb;
    return why;
}
