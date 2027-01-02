// A maker's file as a cloth, and the same file again with its points elsewhere: all else in it, its order, its UVs, its pictures, stays byte for byte.
// Outside files: every place they name is held against what there is.
#include "drape/in.h"
#include "file/flate.h"
#include "file/json.h"
#include "model/npz.h"
#include "other/miniz_ask.h"
#include "probe/pack.h"
#include "probe/probe.h"
#include <ctype.h>

static uint32_t low2(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t low4(const uint8_t *p) { return low2(p) | low2(p + 2) << 16; }

// ------------------------------------------------------------------ .npz

static const char *const POINTS[] = {"v", "verts", "vertices", "points", "positions", "p"}, *const FACES[] = {"f", "faces", "tris", "triangles", "t"};
enum { CALLED = 6 };
static bool called_so(const char *name, const char *const *of, size_t n) { for (size_t i = 0; i < n; i++) if (!strcmp(name, of[i])) return true; return false; }
/// The array a reader takes for the points, or for the faces: by the order of the names, not of the file.
static const ImportArray *first_of(const ImportArrays *l, const char *const *of, size_t n) {
    for (size_t k = 0; k < n; k++) for (size_t i = 0; i < l->n; i++) if (!strcmp(AT(*l, i).name, of[k])) return &AT(*l, i);
    return NULL;
}
static const ImportArray *array_named(const ImportArrays *l, const char *name) { return first_of(l, &name, 1); }
static D3 placed(const DrapeFile *f, D3 p) { return dmul(f->y_up ? d3(p.c[0], -p.c[2], p.c[1]) : p, f->scale); }
static D3 unplaced(const DrapeFile *f, D3 p) { p = dmul(p, 1. / f->scale); return f->y_up ? d3(p.c[0], p.c[2], -p.c[1]) : p; }
static D3 row3(const ImportArray *a, size_t i) { return d3(import_at(a, i, 0, 0), import_at(a, i, 0, 1), import_at(a, i, 0, 2)); }
static Why read_npz(Mem *m, DrapeFile *f) {
    static const char *const NEED[] = {"v", "f"};
    ImportArrays all = {0};
    Why why = import_arrays(m, f->bytes.p, f->bytes.n, NEED, 2, &all);
    if (why) return drape_why(m, "it %s", why);
    const ImportArray *v = first_of(&all, POINTS, CALLED), *t = first_of(&all, FACES, CALLED - 1);
    if (!v || !t) return drape_why(m, "it has no %s: np.savez(path, v=points (n, 3), f=triangles (m, 3))", v ? "f" : "v");
    if (v->each != 3 || v->deep != 1 || !v->rows || v->kind != 'f') return drape_why(m, "its points %s are (%zu, %zu)%s: (n, 3) floats are wanted", v->name, v->rows, v->each, v->kind == 'f' ? "" : " whole numbers");
    if ((t->each != 3 && t->each != 4) || t->deep != 1 || !t->rows || t->kind == 'f') return drape_why(m, "its faces %s are (%zu, %zu)%s: (m, 3) whole numbers are wanted", t->name, t->rows, t->each, t->kind == 'f' ? " floats" : "");
    if (v->rows > DRAPE_MOST || t->rows > DRAPE_MOST * 2) return drape_why(m, "it has %zu points and %zu faces: %d points at the most", v->rows, t->rows, DRAPE_MOST);
    for (size_t i = 0; i < v->rows; i++) PUSH(m, f->at, placed(f, row3(v, i)));
    for (size_t i = 0; i < t->rows; i++) {
        uint32_t c[4] = {0};
        for (size_t k = 0; k < t->each; k++) {
            const double x = import_at(t, i, 0, k);
            if (!(x >= 0. && x < (double)v->rows)) return drape_why(m, "its face %zu has point %.0f, and there are %zu", i, x, v->rows);
            c[k] = (uint32_t)x;
        }
        PUSH(m, f->tris, (Tri){{c[0], c[1], c[2]}});
        // A face of three told as one of four has its last twice.
        if (t->each == 4 && c[3] != c[2] && c[3] != c[0]) PUSH(m, f->tris, (Tri){{c[0], c[2], c[3]}});
    }
    return NULL;
}

/// An array as np.save writes it.
static Bytes npy_of(Mem *m, const char *descr, const char *shape, const void *p, size_t n) {
    const char *head = drape_why(m, "{'descr': '%s', 'fortran_order': False, 'shape': (%s), }", descr, shape);
    const size_t long_ = strlen(head), all = (10 + long_ + 1 + 63) / 64 * 64;
    Bytes o = {0};
    bytes_put(m, &o, "\x93NUMPY\x01\x00", 8);
    PUSH(m, o, (uint8_t)((all - 10) & 255));
    PUSH(m, o, (uint8_t)((all - 10) >> 8));
    bytes_put(m, &o, head, long_);
    while (o.n < all - 1) PUSH(m, o, ' ');
    PUSH(m, o, '\n');
    bytes_put(m, &o, p, n);
    return o;
}
typedef struct { Mem *m; Bytes out, list; size_t n; } ZipOut;
static void two(Mem *m, Bytes *b, size_t x) { PUSH(m, *b, (uint8_t)(x & 255)); PUSH(m, *b, (uint8_t)(x >> 8 & 255)); }
static void four(Mem *m, Bytes *b, size_t x) { two(m, b, x & 0xffff); two(m, b, x >> 16 & 0xffff); }
/// `how` 0: as it is, 8: packed. All as it is told at its head.
static void zipped(ZipOut *z, const void *name, size_t name_n, size_t how, uint32_t sum, const void *p, size_t packed, size_t size) {
    const size_t from = z->out.n;
    four(z->m, &z->out, 0x04034b50);
    four(z->m, &z->list, 0x02014b50);
    two(z->m, &z->list, 20);
    for (int k = 0; k < 2; k++) {
        Bytes *b = k ? &z->list : &z->out;
        two(z->m, b, 20); two(z->m, b, 0); two(z->m, b, how); two(z->m, b, 0); two(z->m, b, 33); four(z->m, b, sum); four(z->m, b, packed); four(z->m, b, size); two(z->m, b, name_n); two(z->m, b, 0);
    }
    two(z->m, &z->list, 0); two(z->m, &z->list, 0); two(z->m, &z->list, 0); four(z->m, &z->list, 0); four(z->m, &z->list, from);
    bytes_put(z->m, &z->out, name, name_n);
    bytes_put(z->m, &z->list, name, name_n);
    bytes_put(z->m, &z->out, p, packed);
    z->n++;
}
static void put_array(ZipOut *z, const void *name, size_t name_n, Bytes b) {
    Crc sums;
    crc_open(&sums);
    zipped(z, name, name_n, 0, file_crc(&sums, 0, b.p, b.n), b.p, b.n, b.n);
}
static Why ended(ZipOut *z, Bytes *out) {
    Mem *m = z->m;
    const size_t list = z->out.n;
    if (list > (size_t)3 << 30 || z->n > 65535) return "it would be over 3 GB";
    bytes_put(m, &z->out, z->list.p, z->list.n);
    four(m, &z->out, 0x06054b50); four(m, &z->out, 0); two(m, &z->out, z->n); two(m, &z->out, z->n); four(m, &z->out, z->list.n); four(m, &z->out, list); two(m, &z->out, 0);
    *out = z->out;
    return NULL;
}
Why drape_listed(Mem *m, const char *const *names, const void *const *lists, const size_t *each, const char *kinds, size_t many, size_t rows, Bytes *out) {
    ZipOut z = {.m = m};
    for (size_t i = 0; i < many; i++) {
        const char *name = drape_why(m, "%s.npy", names[i]), *shape = each[i] > 1 ? drape_why(m, "%zu, %zu", rows, each[i]) : drape_why(m, "%zu,", rows);
        put_array(&z, name, strlen(name), npy_of(m, drape_why(m, "<%c4", kinds[i]), shape, lists[i], rows * each[i] * 4));
    }
    return ended(&z, out);
}
/// Where a point is on the old triangle it is of, as shares of its corners: one that is new is halfway between two, themselves perhaps new.
static void shares_of(const DrapeMore *more, size_t points, const Tri *old, uint32_t p, double by, double out[3]) {
    if (p >= points) { const Edge e = AT(more->between, p - points); shares_of(more, points, old, e.v[0], by / 2., out); shares_of(more, points, old, e.v[1], by / 2., out); return; }
    for (int k = 0; k < 3; k++) if (old->v[k] == p) { out[k] += by; return; }
}
/// An array by corner of each triangle, a picture's places say: each new corner has what the old triangle has where it lies.
static Bytes by_corner(Mem *m, const ImportArray *a, const DrapeMore *more, size_t points, Tris old) {
    Bytes to = {0};
    for (size_t t = 0; t < more->tris.n; t++) for (int c = 0; c < 3; c++) {
        double w[3] = {0., 0., 0.};
        const size_t of = AT(more->of, t);
        shares_of(more, points, &AT(old, of), AT(more->tris, t).v[c], 1., w);
        for (size_t k = 0; k < a->each; k++) { const float x = (float)(w[0] * import_at(a, of, 0, k) + w[1] * import_at(a, of, 1, k) + w[2] * import_at(a, of, 2, k)); bytes_put(m, &to, &x, 4); }
    }
    return npy_of(m, "<f4", drape_why(m, "%zu, 3, %zu", more->tris.n, a->each), to.p, to.n);
}
/// An array by point, or by triangle, as long as there are of them now: numbers between two are the middle, whole ones the first's.
static Bytes longer(Mem *m, const ImportArray *a, const DrapeMore *more, size_t points) {
    const bool by_point = a->rows == points;
    const size_t one = a->deep * a->each, rows = by_point ? points + more->between.n : more->of.n;
    const bool part = a->kind == 'f' && a->size >= 4;
    const char *shape = a->deep > 1 && a->each > 1 ? drape_why(m, "%zu, %zu, %zu", rows, a->deep, a->each) : one > 1 ? drape_why(m, "%zu, %zu", rows, one) : drape_why(m, "%zu,", rows);
    Bytes to = {0};
    SIZED(m, to, rows * one * a->size);
    uint8_t *w = to.p;
    for (size_t i = 0; i < rows; i++) for (size_t c = 0; c < a->deep; c++) for (size_t k = 0; k < a->each; k++, w += a->size) {
        if (by_point && i >= points) {
            // Of two rows that are written already, themselves perhaps new.
            const Edge e = AT(more->between, i - points);
            const size_t col = (c * a->each + k) * a->size;
            const uint8_t *p = to.p + e.v[0] * one * a->size + col, *q = to.p + e.v[1] * one * a->size + col;
            if (!part) memcpy(w, p, a->size);
            else if (a->size == 4) { float x, y; memcpy(&x, p, 4); memcpy(&y, q, 4); x = (x + y) / 2.f; memcpy(w, &x, 4); }
            else { double x, y; memcpy(&x, p, 8); memcpy(&y, q, 8); x = (x + y) / 2.; memcpy(w, &x, 8); }
            continue;
        }
        const size_t p = by_point ? i : AT(more->of, i);
        memcpy(w, a->p + (a->turned ? (k * a->deep + c) * a->rows + p : (p * a->deep + c) * a->each + k) * a->size, a->size);
    }
    return npy_of(m, drape_why(m, "%s%c%zu", a->size > 1 ? "<" : "|", a->kind, a->size), shape, to.p, to.n);
}
static Why written_npz(Mem *m, const DrapeFile *f, D3s at, const DrapeMore *more, Floats stretch, Bytes *out) {
    ZipOut z = {.m = m};
    ImportArrays all = {0};
    const uint8_t *p = f->bytes.p;
    const size_t n = f->bytes.n;
    Why why = import_arrays(m, p, n, NULL, 0, &all);
    if (why) return drape_why(m, "it %s", why);
    const ImportArray *v = first_of(&all, POINTS, CALLED), *t = first_of(&all, FACES, CALLED - 1);
    if (!v || !t) return "it has no points or no faces";
    const size_t points = v->rows, faces = t->rows;
    // Its list was read once already, so it is whole.
    size_t end = n - 22;
    while (end && low4(p + end) != 0x06054b50) end--;
    size_t place_ = low4(p + end + 16);
    const size_t many = low2(p + end + 10);
    bool done = false, cut = false;
    for (size_t i = 0; i < many; i++) {
        const uint8_t *e = p + place_;
        const size_t how = low2(e + 10), packed = low4(e + 20), size = low4(e + 24), name_n = low2(e + 28), from = low4(e + 42);
        place_ += 46 + name_n + low2(e + 30) + low2(e + 32);
        char name[32] = {0};
        size_t is = name_n >= 4 && !memcmp(e + 46 + name_n - 4, ".npy", 4) ? name_n - 4 : name_n;
        if (is >= sizeof name) is = sizeof name - 1;
        for (size_t k = 0; k < is; k++) { const uint8_t c = e[46 + k]; name[k] = c >= 32 && c < 127 ? (char)tolower(c) : '?'; }
        if (!strcmp(name, v->name) && !done) {
            done = true;
            const size_t each = v->size < 4 ? 4 : v->size;
            Bytes to = {0};
            SIZED(m, to, at.n * 3 * each);
            for (size_t k = 0; k < at.n; k++) {
                const D3 q = unplaced(f, AT(at, k));
                for (int c = 0; c < 3; c++) { const float x = (float)q.c[c]; memcpy(to.p + (k * 3 + (size_t)c) * each, each == 4 ? (const void *)&x : (const void *)&q.c[c], each); }
            }
            put_array(&z, e + 46, name_n, npy_of(m, each == 4 ? "<f4" : "<f8", drape_why(m, "%zu, 3", at.n), to.p, to.n));
            continue;
        }
        if (!strcmp(name, "stretch") || (more && (!strcmp(name, "from") || !strcmp(name, "share") || !strcmp(name, "side") || !strcmp(name, "of")))) continue;
        if (more && !strcmp(name, t->name) && !cut) {
            cut = true;
            Bytes to = {0};
            for (size_t k = 0; k < more->tris.n; k++) bytes_put(m, &to, AT(more->tris, k).v, 12);
            put_array(&z, e + 46, name_n, npy_of(m, "<u4", drape_why(m, "%zu, 3", more->tris.n), to.p, to.n));
            continue;
        }
        if (more) {
            const ImportArray *a = array_named(&all, name);
            // Lists of points, whatever their length.
            static const char *const NUMBERS[] = {"seams", "cords", "tight", "haul", "haul_to", "ties"};
            if (a && !called_so(name, NUMBERS, sizeof NUMBERS / sizeof *NUMBERS) && (a->rows == points || (a->rows == faces && faces == f->tris.n)) && a->rows > 1) {
                const bool corners = a->deep == 3 && a->kind == 'f' && a->rows == faces && a->rows != points;
                put_array(&z, e + 46, name_n, corners ? by_corner(m, a, more, points, f->tris) : longer(m, a, more, points));
                continue;
            }
        }
        const size_t skip = 30 + low2(p + from + 26) + low2(p + from + 28);
        zipped(&z, e + 46, name_n, how, low4(e + 16), p + from + skip, packed, size);
        if (z.out.n > (size_t)3 << 30) return "it would be over 3 GB";
    }
    if (more) {
        // Of a point between two that were themselves made: the three given ones that make most of it.
        Tris from = {0};
        D3s part = {0};
        for (size_t i = 0; i < points; i++) { PUSH(m, from, (Tri){{(uint32_t)i, (uint32_t)i, (uint32_t)i}}); PUSH(m, part, d3(1., 0., 0.)); }
        for (size_t i = 0; i < more->between.n; i++) {
            uint32_t v[6] = {0};
            double w[6] = {0};
            int k = 0;
            for (int s = 0; s < 2; s++) for (int c = 0; c < 3; c++) {
                const uint32_t of = AT(more->between, i).v[s], p_ = AT(from, of).v[c];
                const double x = AT(part, of).c[c] / 2.;
                int q = 0;
                if (!(x > 0.)) continue;
                while (q < k && v[q] != p_) q++;
                if (q == k) v[k++] = p_;
                w[q] += x;
            }
            for (int a = 1; a < k; a++) for (int b_ = a; b_ && w[b_] > w[b_ - 1]; b_--) { const double x = w[b_]; const uint32_t y = v[b_]; w[b_] = w[b_ - 1]; v[b_] = v[b_ - 1]; w[b_ - 1] = x; v[b_ - 1] = y; }
            const double sum = w[0] + w[1] + w[2];
            PUSH(m, from, (Tri){{v[0], k > 1 ? v[1] : v[0], k > 2 ? v[2] : v[0]}});
            PUSH(m, part, d3(w[0] / sum, w[1] / sum, w[2] / sum));
        }
        Floats share_ = {0}, side = {0};
        for (size_t i = 0; i < part.n; i++) { for (int c = 0; c < 3; c++) PUSH(m, share_, (float)AT(part, i).c[c]); PUSH(m, side, more->front && i >= more->front ? -1.f : 1.f); }
        put_array(&z, "from.npy", 8, npy_of(m, "<u4", drape_why(m, "%zu, 3", from.n), from.p, from.n * sizeof *from.p));
        put_array(&z, "share.npy", 9, npy_of(m, "<f4", drape_why(m, "%zu, 3", part.n), share_.p, share_.n * sizeof *share_.p));
        put_array(&z, "side.npy", 8, npy_of(m, "<f4", drape_why(m, "%zu,", side.n), side.p, side.n * sizeof *side.p));
        put_array(&z, "of.npy", 6, npy_of(m, "<u4", drape_why(m, "%zu,", more->of.n), more->of.p, more->of.n * sizeof *more->of.p));
    }
    if (stretch.n) put_array(&z, "stretch.npy", 11, npy_of(m, "<f4", drape_why(m, "%zu,", stretch.n), stretch.p, stretch.n * sizeof *stretch.p));
    return ended(&z, out);
}

// ------------------------------------------------------------------ .glb

/// Numbers of the file that are floats: `off` in its bytes.
typedef struct { uint64_t accessor; size_t off, step, n, each; } Span;
typedef struct { Span at, way, along, uv; bool has_way, has_along, has_uv; size_t first; D3 x, y, z, by; } Part;
LIST(Part, Parts);
struct DrapeGlb { Json doc; Parts parts; size_t json_n; };
static const Json *there(const Json *j) { return j && j->kind != JSON_NULL ? j : NULL; }
static const Json *under(const Json *j, const char *key) { return j ? there(json_get(j, key)) : NULL; }
static const Json *listed(const Json *j, uint64_t i) { return j ? there(json_at(j, i)) : NULL; }
static bool told_number(const Json *j, uint64_t *x) { return j && json_u64(j, x); }
static uint64_t told_or(const Json *j, uint64_t other) { uint64_t x; return told_number(j, &x) ? x : other; }
static Why span_of(Mem *m, const DrapeFile *f, const Json *doc, size_t bin, size_t bin_n, uint64_t which, size_t each, Span *o) {
    const Json *a = listed(under(doc, "accessors"), which), *type = under(a, "type");
    uint64_t view, kind, count, off = 0, more = 0, step = each * 4, buffer = 0;
    if (!a || !told_number(under(a, "bufferView"), &view) || under(a, "sparse")) return drape_why(m, "accessor %llu has no numbers of its own", (unsigned long long)which);
    const Json *v = listed(under(doc, "bufferViews"), view);
    if (!v || !told_number(under(a, "count"), &count) || !told_number(under(a, "componentType"), &kind) || !type) return drape_why(m, "accessor %llu cannot be read", (unsigned long long)which);
    (void)told_number(under(a, "byteOffset"), &more); (void)told_number(under(v, "byteOffset"), &off); (void)told_number(under(v, "byteStride"), &step); (void)told_number(under(v, "buffer"), &buffer);
    if (kind != 5126 || !json_is(type, each == 2 ? "VEC2" : each == 3 ? "VEC3" : "VEC4")) return drape_why(m, "accessor %llu is not of %zu floats", (unsigned long long)which, each);
    if (buffer || off > bin_n || more > bin_n || step > bin_n || count > bin_n || step < each * 4 || (count && off + more + (count - 1) * step + each * 4 > bin_n)) return drape_why(m, "accessor %llu goes past the end of the file", (unsigned long long)which);
    (void)f;
    *o = (Span){which, bin + off + more, step, count, each};
    return NULL;
}
static float real4(const DrapeFile *f, const Span *s, size_t i, size_t k) { float x; memcpy(&x, f->bytes.p + s->off + i * s->step + k * 4, 4); return x; }
static D3 real3(const DrapeFile *f, const Span *s, size_t i) { return d3((double)real4(f, s, i, 0), (double)real4(f, s, i, 1), (double)real4(f, s, i, 2)); }
static double told_real(const Json *j, uint64_t i, double or) { double x; const Json *a = listed(j, i); return a && json_f64(a, &x) ? x : or; }
static D3 through(const Part *p, D3 a) { return dadd(dadd(dmul(p->x, a.c[0]), dmul(p->y, a.c[1])), dmul(p->z, a.c[2])); }
static void node_stands(const Json *node, Part *o) {
    const Json *x = under(node, "matrix"), *t = under(node, "translation"), *r = under(node, "rotation"), *s = under(node, "scale");
    if (x) {
        D3 *c[4] = {&o->x, &o->y, &o->z, &o->by};
        for (uint64_t i = 0; i < 4; i++) for (uint64_t k = 0; k < 3; k++) c[i]->c[k] = told_real(x, i * 4 + k, i == k ? 1. : 0.);
        return;
    }
    double q[4];
    for (uint64_t k = 0; k < 4; k++) q[k] = told_real(r, k, k == 3 ? 1. : 0.);
    const double l = sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]), a = l > 1e-12 ? q[0] / l : 0., b = l > 1e-12 ? q[1] / l : 0., c = l > 1e-12 ? q[2] / l : 0., d = l > 1e-12 ? q[3] / l : 1.;
    o->x = dmul(d3(1. - 2. * (b * b + c * c), 2. * (a * b + c * d), 2. * (a * c - b * d)), told_real(s, 0, 1.));
    o->y = dmul(d3(2. * (a * b - c * d), 1. - 2. * (a * a + c * c), 2. * (b * c + a * d)), told_real(s, 1, 1.));
    o->z = dmul(d3(2. * (a * c + b * d), 2. * (b * c - a * d), 1. - 2. * (a * a + b * b)), told_real(s, 2, 1.));
    o->by = d3(told_real(t, 0, 0.), told_real(t, 1, 0.), told_real(t, 2, 0.));
}
enum { MOST_TRIS = DRAPE_MOST * 2 };
static const char TOO_MANY[] = "it has more than 8 million triangles";
static double turned_by(const Part *p) { return ddot(dcross(p->x, p->y), p->z); }
static Why read_glb(Mem *m, DrapeFile *f) {
    Why why = probe_plain(m, &f->bytes, false);
    if (why) return why;
    const uint8_t *b = f->bytes.p;
    const size_t n = f->bytes.n;
    if (n < 20 || memcmp(b, "glTF", 4)) return "it is no .glb";
    const size_t text = low4(b + 12);
    if (low4(b + 16) != 0x4E4F534A || text > n - 20) return "it is cut short";
    size_t bin = 0, bin_n = 0;
    if (n - 20 - text >= 8 && low4(b + 24 + text) == 0x004E4942) { bin = 28 + text; bin_n = low4(b + 20 + text); if (bin_n > n - bin) return "it is cut short"; }
    struct DrapeGlb *g = f->glb = ONE(m, struct DrapeGlb);
    JsonWrong wrong;
    if (!json_read(m, b + 20, text, &g->doc, &wrong)) return drape_why(m, "its JSON cannot be read: %s", wrong.why);
    g->json_n = text;
    const Json *doc = &g->doc, *nodes = under(doc, "nodes"), *meshes = under(doc, "meshes"), *accessors = under(doc, "accessors");
    const size_t many = nodes && nodes->kind == JSON_LIST ? nodes->n : 0, forms = meshes && meshes->kind == JSON_LIST ? meshes->n : 0;
    Ids parent = {0}, wears = {0}, begins = {0};
    SIZED(m, parent, many); FILL(parent, NOT_ONE);
    SIZED(m, wears, forms); FILL(wears, NOT_ONE);
    SIZED(m, begins, accessors && accessors->kind == JSON_LIST ? accessors->n : 0); FILL(begins, NOT_ONE);
    for (size_t i = 0; i < many; i++) {
        const Json *node = listed(nodes, i), *kids = under(node, "children");
        uint64_t k, mesh;
        for (size_t c = 0; kids && kids->kind == JSON_LIST && c < kids->n; c++) if (told_number(listed(kids, c), &k) && k < many) AT(parent, k) = (uint32_t)i;
        if (!told_number(under(node, "mesh"), &mesh) || mesh >= forms) continue;
        if (AT(wears, mesh) != NOT_ONE) return drape_why(m, "its mesh %llu stands in two places: give each a mesh of its own", (unsigned long long)mesh);
        AT(wears, mesh) = (uint32_t)i;
    }
    for (size_t i = 0; i < forms; i++) {
        if (AT(wears, i) == NOT_ONE) continue;
        Part stands = {.x = {{1., 0., 0.}}, .y = {{0., 1., 0.}}, .z = {{0., 0., 1.}}};
        // One that hangs on bones stands where they do.
        if (!under(listed(nodes, AT(wears, i)), "skin")) {
            size_t deep = 0;
            for (uint32_t k = AT(wears, i); k != NOT_ONE; k = AT(parent, k)) {
                if (deep++ > 256) return "its nodes go more than 256 deep";
                Part up = {0};
                node_stands(listed(nodes, k), &up);
                stands = (Part){.x = through(&up, stands.x), .y = through(&up, stands.y), .z = through(&up, stands.z), .by = dadd(through(&up, stands.by), up.by)};
            }
        }
        const double by = turned_by(&stands);
        if (!(fabs(by) > 1e-18) || !(fabs(by) < 1e18)) return drape_why(m, "its mesh %zu is flat where it stands: a node has a scale of 0", i);
        const Json *surfaces = under(listed(meshes, i), "primitives");
        for (size_t s = 0; surfaces && surfaces->kind == JSON_LIST && s < surfaces->n; s++) {
            const Json *prim = listed(surfaces, s), *has = under(prim, "attributes");
            uint64_t at, order, other;
            if (told_or(under(prim, "mode"), 4) != 4) continue;
            if (!told_number(under(has, "POSITION"), &at) || at >= begins.n) return drape_why(m, "surface %zu of mesh %zu has no points", s, i);
            if (AT(begins, at) == NOT_ONE) {
                Part p = stands;
                if ((why = span_of(m, f, doc, bin, bin_n, at, 3, &p.at))) return why;
                if (p.at.n > DRAPE_MOST || f->at.n + p.at.n > DRAPE_MOST) return drape_why(m, "it has more than %d points", DRAPE_MOST);
                p.first = f->at.n;
                AT(begins, at) = (uint32_t)p.first;
                if (told_number(under(has, "NORMAL"), &other)) { if ((why = span_of(m, f, doc, bin, bin_n, other, 3, &p.way))) return why; p.has_way = p.way.n == p.at.n; }
                if (told_number(under(has, "TANGENT"), &other)) { if ((why = span_of(m, f, doc, bin, bin_n, other, 4, &p.along))) return why; p.has_along = p.along.n == p.at.n; }
                if (p.has_along && told_number(under(has, "TEXCOORD_0"), &other)) { if ((why = span_of(m, f, doc, bin, bin_n, other, 2, &p.uv))) return why; p.has_uv = p.uv.n == p.at.n; }
                for (size_t k = 0; k < p.at.n; k++) PUSH(m, f->at, placed(f, dadd(through(&p, real3(f, &p.at, k)), p.by)));
                PUSH(m, g->parts, p);
            }
            const size_t first = AT(begins, at), points = told_or(under(listed(accessors, at), "count"), 0);
            Ids idx = {0};
            if (told_number(under(prim, "indices"), &order)) {
                const Json *a = listed(accessors, order);
                uint64_t view = 0, count = 0, kind = 0, off = 0, more = 0;
                const Json *v = told_number(under(a, "bufferView"), &view) ? listed(under(doc, "bufferViews"), view) : NULL;
                (void)told_number(under(a, "count"), &count); (void)told_number(under(a, "componentType"), &kind); (void)told_number(under(a, "byteOffset"), &more); (void)told_number(under(v, "byteOffset"), &off);
                const size_t wide_ = kind == 5121 ? 1 : kind == 5123 ? 2 : kind == 5125 ? 4 : 0;
                if (!v || !wide_ || under(a, "sparse") || told_or(under(v, "buffer"), 0) || count > bin_n || off > bin_n || more > bin_n || off + more + count * wide_ > bin_n) return drape_why(m, "the triangles of mesh %zu cannot be read", i);
                if (f->tris.n + count / 3 > MOST_TRIS) return TOO_MANY;
                const uint8_t *q = b + bin + off + more;
                for (size_t k = 0; k < count; k++) PUSH(m, idx, wide_ == 1 ? q[k] : wide_ == 2 ? low2(q + k * 2) : low4(q + k * 4));
            } else {
                // A small file may name the same points in thousands of surfaces.
                if (f->tris.n + points / 3 > MOST_TRIS) return TOO_MANY;
                for (size_t k = 0; k < points; k++) PUSH(m, idx, (uint32_t)k);
            }
            for (size_t k = 0; k + 2 < idx.n; k += 3) {
                Tri t;
                for (size_t c = 0; c < 3; c++) { if (AT(idx, k + c) >= points) return drape_why(m, "mesh %zu has a triangle with point %u, and there are %zu", i, AT(idx, k + c), points); t.v[c] = (uint32_t)first + AT(idx, k + c); }
                if (by < 0.) { const uint32_t x = t.v[1]; t.v[1] = t.v[2]; t.v[2] = x; }
                PUSH(m, f->tris, t);
            }
        }
    }
    return f->tris.n ? NULL : "it has no triangle";
}
static void put_real4(Bytes *b, const Span *s, size_t i, size_t k, double x) { const float y = (float)x; memcpy(b->p + s->off + i * s->step + k * 4, &y, 4); }
static Why written_glb(Mem *m, const DrapeFile *f, D3s at, Bytes *out) {
    const struct DrapeGlb *g = f->glb;
    Bytes b = COPY_OF(m, f->bytes);
    // Ways out over what was one before: a point is there once for each stretch of UVs.
    D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
    for (size_t i = 0; i < f->at.n; i++) { lo = dleast(lo, AT(f->at, i)); hi = dmost(hi, AT(f->at, i)); }
    Ids one = drape_one(m, f->at, dlen(dsub(hi, lo)) * 1e-6);
    const D3s had = drape_ways(m, f->at, f->tris);
    for (size_t p = 0; p < g->parts.n; p++) {
        const Part *q = &AT(g->parts, p);
        if (!q->has_way) continue;
        // A crease the maker made stays one.
        for (size_t i = 0; i < q->way.n; i++) { const uint32_t v = (uint32_t)(q->first + i), o = AT(one, v); if (o != v && ddot(AT(had, v), AT(had, o)) < 0.7) AT(one, v) = v; }
    }
    Tris joined = COPY_OF(m, f->tris);
    for (size_t t = 0; t < joined.n; t++) for (int k = 0; k < 3; k++) AT(joined, t).v[k] = AT(one, AT(joined, t).v[k]);
    const D3s ways = drape_ways(m, at, joined);
    LIST(double, Ends);
    Ends ends = {0};
    for (size_t p = 0; p < g->parts.n; p++) {
        const Part *q = &AT(g->parts, p);
        const double by = turned_by(q);
        const D3 a = dmul(dcross(q->y, q->z), 1. / by), c = dmul(dcross(q->z, q->x), 1. / by), d = dmul(dcross(q->x, q->y), 1. / by);
        double low[3] = {INFINITY, INFINITY, INFINITY}, high[3] = {-INFINITY, -INFINITY, -INFINITY};
        for (size_t i = 0; i < q->at.n; i++) {
            const D3 w = dsub(unplaced(f, AT(at, q->first + i)), q->by);
            const double o[3] = {ddot(a, w), ddot(c, w), ddot(d, w)};
            for (size_t k = 0; k < 3; k++) { put_real4(&b, &q->at, i, k, o[k]); low[k] = least(low[k], (double)(float)o[k]); high[k] = most(high[k], (double)(float)o[k]); }
        }
        for (int k = 0; k < 3; k++) PUSH(m, ends, low[k]);
        for (int k = 0; k < 3; k++) PUSH(m, ends, high[k]);
        if (!q->has_way) continue;
        const DrapeFile way_up = {.y_up = f->y_up, .scale = 1.};
        for (size_t i = 0; i < q->way.n; i++) {
            const D3 w = unplaced(&way_up, AT(ways, AT(one, q->first + i))), o = dunit(d3(ddot(q->x, w), ddot(q->y, w), ddot(q->z, w)));
            if (dlen(o) > 0.5) for (size_t k = 0; k < 3; k++) put_real4(&b, &q->way, i, k, o.c[k]);
        }
    }
    // The way along the picture, anew where the file tells it.
    D3s along = {0};
    for (size_t p = 0; p < g->parts.n; p++) {
        const Part *q = &AT(g->parts, p);
        if (!q->has_along || !q->has_uv || !q->has_way) continue;
        const Span now = q->at;
        DrapeFile o = {.bytes = b};
        ZEROED(m, along, q->at.n);
        for (size_t t = 0; t < f->tris.n; t++) {
            const Tri v = AT(f->tris, t);
            if (v.v[0] < q->first || v.v[0] >= q->first + q->at.n) continue;
            const size_t i = v.v[0] - q->first, j = v.v[1] - q->first, k = v.v[2] - q->first;
            const D3 e = dsub(real3(&o, &now, j), real3(&o, &now, i)), h = dsub(real3(&o, &now, k), real3(&o, &now, i));
            const double u1 = (double)(real4(&o, &q->uv, j, 0) - real4(&o, &q->uv, i, 0)), v1 = (double)(real4(&o, &q->uv, j, 1) - real4(&o, &q->uv, i, 1)), u2 = (double)(real4(&o, &q->uv, k, 0) - real4(&o, &q->uv, i, 0)), v2 = (double)(real4(&o, &q->uv, k, 1) - real4(&o, &q->uv, i, 1));
            const D3 s = dmul(dsub(dmul(e, v2), dmul(h, v1)), signum(u1 * v2 - u2 * v1));
            AT(along, i) = dadd(AT(along, i), s); AT(along, j) = dadd(AT(along, j), s); AT(along, k) = dadd(AT(along, k), s);
        }
        for (size_t i = 0; i < q->at.n; i++) {
            const D3 w = real3(&o, &q->way, i), s = dunit(dsub(AT(along, i), dmul(w, ddot(AT(along, i), w))));
            if (dlen(s) > 0.5) for (size_t k = 0; k < 3; k++) put_real4(&b, &q->along, i, k, s.c[k]);
        }
    }
    // ---- and how far they reach, which its JSON tells
    JsonOut j = json_out(m, false);
    json_open(&j, '{');
    for (size_t i = 0; i < g->doc.n; i++) {
        const JsonPair *pair = &g->doc.pairs[i];
        json_key_n(&j, pair->key, pair->len);
        if (pair->len != 9 || memcmp(pair->key, "accessors", 9) || pair->is.kind != JSON_LIST) { json_put(&j, &pair->is); continue; }
        Ids of = {0};
        SIZED(m, of, pair->is.n); FILL(of, NOT_ONE);
        for (size_t p = 0; p < g->parts.n; p++) AT(of, AT(g->parts, p).at.accessor) = (uint32_t)p;
        json_open(&j, '[');
        for (size_t a = 0; a < pair->is.n; a++) {
            const Json *is = &pair->is.list[a];
            if (AT(of, a) == NOT_ONE || is->kind != JSON_OBJECT) { json_put(&j, is); continue; }
            json_open(&j, '{');
            for (size_t k = 0; k < is->n; k++) if (!(is->pairs[k].len == 3 && (!memcmp(is->pairs[k].key, "min", 3) || !memcmp(is->pairs[k].key, "max", 3)))) { json_key_n(&j, is->pairs[k].key, is->pairs[k].len); json_put(&j, &is->pairs[k].is); }
            for (int e = 0; e < 2; e++) { json_key(&j, e ? "max" : "min"); json_open(&j, '['); for (int k = 0; k < 3; k++) json_real32(&j, (float)AT(ends, (size_t)AT(of, a) * 6 + (size_t)(e * 3 + k))); json_close(&j, ']'); }
            json_close(&j, '}');
        }
        json_close(&j, ']');
    }
    json_close(&j, '}');
    while (j.to.n % 4) PUSH(m, j.to, ' ');
    const size_t rest = 20 + g->json_n, all = 20 + j.to.n + (b.n - rest);
    if (all > UINT32_MAX) return "it would be over 4 GB";
    *out = (Bytes){0};
    bytes_put(m, out, "glTF", 4);
    bytes_u32(m, out, 2);
    bytes_u32(m, out, (uint32_t)all);
    bytes_u32(m, out, (uint32_t)j.to.n);
    bytes_u32(m, out, 0x4E4F534A);
    bytes_put(m, out, j.to.p, j.to.n);
    bytes_put(m, out, b.p + rest, b.n - rest);
    return NULL;
}

// ------------------------------------------------------------------ both

Why drape_read(Mem *m, const void *file, size_t n, bool y_up, double scale, DrapeFile *out) {
    if (!(scale > 1e-6 && scale < 1e6)) return "scale= is how many metres one of the file's units is: 0.01 for centimetres";
    *out = (DrapeFile){.npz = import_is_npz(file, n), .y_up = y_up, .bytes = {(uint8_t *)(uintptr_t)file, n, n}, .scale = scale};
    // A .glb has Y up whatever is said.
    if (!out->npz) out->y_up = true;
    return out->npz ? read_npz(m, out) : read_glb(m, out);
}
Why drape_written(Mem *m, const DrapeFile *f, D3s at, const DrapeMore *more, Floats stretch, Bytes *out) {
    if (at.n != f->at.n + (more ? more->between.n : 0)) return "it has another number of points";
    if (!f->npz && more) return "finer and thick add points, and a .glb keeps its own: give the mesh as an .npz";
    if (f->npz) return written_npz(m, f, at, more, stretch, out);
    const Why why = written_glb(m, f, at, out);
    if (why) return why;
    // A file may keep its points and its triangles in the same bytes: the new ones of one are then nonsense in the other.
    DrapeFile again;
    if (drape_read(m, out->p, out->n, false, f->scale, &again) || again.at.n != f->at.n || again.tris.n != f->tris.n || (f->tris.n && memcmp(again.tris.p, f->tris.p, f->tris.n * sizeof *f->tris.p)))
        return "its points lie in the same bytes as something else of it, and cannot be moved: write the file anew, or give the mesh as an .npz";
    return NULL;
}
static Why by_point(Mem *m, const ImportArrays *l, const char *name, size_t n, Reals *to, Reals *across) {
    const ImportArray *a = array_named(l, name);
    if (!a || to->n) return NULL;
    const size_t each = a->each * a->deep;
    if (across && each == 1 && a->rows == 2 && n != 2) { for (size_t i = 0; i < n; i++) { PUSH(m, *to, import_at(a, 0, 0, 0)); PUSH(m, *across, import_at(a, 1, 0, 0)); } return NULL; }      // (along, round) for all of it
    if (!((a->rows == n || a->rows == 1) && (each == 1 || (across && each == 2)))) return drape_why(m, "its array %s is (%zu, %zu): one number, or one for each of the %zu points%s", name, a->rows, each, n, across ? ", or two: along way and across it" : "");
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < each; k++) { const double x = import_at(a, a->rows == 1 ? 0 : i, a->deep > 1 ? k : 0, a->deep > 1 ? 0 : k); if (k) PUSH(m, *across, x); else PUSH(m, *to, x); }
    return NULL;
}
static Why three_each(Mem *m, const DrapeFile *f, const ImportArrays *l, const char *name, double scale, D3s *to) {
    const ImportArray *a = array_named(l, name);
    if (!a || to->n) return NULL;
    if (a->each != 3 || a->deep != 1 || a->rows != f->at.n) return drape_why(m, "its array %s is (%zu, %zu): three numbers for each of the %zu points", name, a->rows, a->each * a->deep, f->at.n);
    // `rest` and `way` of a .glb's cloth lie as its own arrays would: Z up, unless y_up is said for them.
    const DrapeFile as = {.y_up = f->npz && f->y_up, .scale = scale};
    for (size_t i = 0; i < a->rows; i++) PUSH(m, *to, placed(&as, row3(a, i)));
    return NULL;
}
/// `rest` as a pattern has it: two numbers or three, by point or by corner of each triangle.
static Why cut_as(Mem *m, const DrapeFile *f, const ImportArrays *l, DrapeCloth *to) {
    const ImportArray *a = array_named(l, "rest");
    if (!a || to->rest.n || to->cuts.n) return NULL;
    const bool corners = a->deep == 3 && a->rows == f->tris.n;
    if ((a->each != 3 && a->each != 2) || !(corners || (a->deep == 1 && a->rows == f->at.n)))
        return drape_why(m, "its array rest is (%zu, %zu, %zu): two or three numbers for each of the %zu points, or for each corner of the %zu triangles, (%zu, 3, 2)", a->rows, a->deep, a->each, f->at.n, f->tris.n, f->tris.n);
    for (size_t i = 0; i < a->rows; i++) for (size_t k = 0; k < a->deep; k++) {
        const D3 p = dmul(d3(import_at(a, i, k, 0), import_at(a, i, k, 1), a->each == 3 ? import_at(a, i, k, 2) : 0.), f->scale);
        if (corners) PUSH(m, to->cuts, p); else PUSH(m, to->rest, p);
    }
    return NULL;
}
static Why number_at(Mem *m, const ImportArray *a, size_t i, size_t k, size_t n, uint32_t *to) {
    const double x = import_at(a, i, 0, k);
    if (!(x >= 0. && x < (double)n) || x != floor(x)) return drape_why(m, "its array %s names point %g, and there are %zu, from 0", a->name, x, n);
    *to = (uint32_t)x;
    return NULL;
}
Why drape_arrays(Mem *m, const DrapeFile *f, const void *npz, size_t size, DrapeCloth *to) {
    static const char *const NEED[] = {"pin", "hold", "crease", "slack", "stiff", "weight", "press", "packed", "rest", "way", "seams", "cords", "tight", "haul", "haul_to", "ties"};
    ImportArrays all = {0};
    const size_t n = f->at.n;
    Why why = import_arrays(m, npz, size, NEED, sizeof NEED / sizeof *NEED, &all);
    if (why) return drape_why(m, "it %s", why);
    if ((why = by_point(m, &all, "slack", n, &to->slack[0], &to->slack[1])) || (why = by_point(m, &all, "stiff", n, &to->stiff, NULL)) || (why = by_point(m, &all, "weight", n, &to->weight, NULL))
        || (why = by_point(m, &all, "press", n, &to->press, NULL)) || (why = by_point(m, &all, "hold", n, &to->hold, NULL)) || (why = by_point(m, &all, "crease", n, &to->crease, NULL)) || (why = by_point(m, &all, "packed", n, &to->packed, NULL)) || (why = cut_as(m, f, &all, to)) || (why = three_each(m, f, &all, "way", 1., &to->way))) return why;
    const ImportArray *a = array_named(&all, "pin");
    if (a && a->rows && !to->pin.n) {
        if (a->each * a->deep != 1) return "its array pin is of points: a list of them, or yes and no for each";
        ZEROED(m, to->pin, n);
        for (size_t i = 0; i < a->rows; i++) {
            uint32_t v = (uint32_t)i;
            if (a->rows == n) { if (import_at(a, i, 0, 0) > 0.) AT(to->pin, i) = 1; continue; }
            if ((why = number_at(m, a, i, 0, n, &v))) return why;
            AT(to->pin, v) = 1;
        }
    }
    if ((a = array_named(&all, "seams"))) {
        if (a->each != 2 || a->deep != 1) return drape_why(m, "its array seams is (%zu, %zu): (k, 2), two points that are sewn together", a->rows, a->each * a->deep);
        for (size_t i = 0; i < a->rows; i++) { Edge e; if ((why = number_at(m, a, i, 0, n, &e.v[0])) || (why = number_at(m, a, i, 1, n, &e.v[1]))) return why; PUSH(m, to->seams, e); }
    }
    if ((a = array_named(&all, "cords"))) {
        const ImportArray *tight = array_named(&all, "tight");
        if (a->each != 1 || a->deep != 1) return "its array cords is one row of points, -1 between two cords; one that ends where it began is a ring";
        DrapeCord d = {.tight = 0.1};
        size_t number = 0;
        for (size_t i = 0; i <= a->rows; i++) {
            if (i < a->rows && import_at(a, i, 0, 0) >= 0.) { uint32_t v; if ((why = number_at(m, a, i, 0, n, &v))) return why; PUSH(m, d.v, v); continue; }
            if (!d.v.n) continue;
            if (d.v.n < 2) return drape_why(m, "its cord %zu has one point: two at the least", number);
            if (tight) { if (tight->rows != 1 && number >= tight->rows) return drape_why(m, "its array tight has %zu numbers: one, or one for each cord", tight->rows); d.tight = import_at(tight, tight->rows == 1 ? 0 : number, 0, 0); }
            if (d.v.n > 3 && AT(d.v, 0) == AT(d.v, d.v.n - 1)) { d.v.n--; d.closed = true; }
            PUSH(m, to->cords, d);
            d = (DrapeCord){.tight = 0.1};
            number++;
        }
    }
    if ((a = array_named(&all, "haul"))) {
        const ImportArray *at = array_named(&all, "haul_to");
        if (a->each * a->deep != 1 || !at || at->rows != a->rows || at->each != 3 || at->deep != 1) return "haul is a list of points, and haul_to (k, 3) where each of them is pulled to";
        const DrapeFile as = {.y_up = f->npz && f->y_up, .scale = f->scale};
        for (size_t i = 0; i < a->rows; i++) { DrapeHaul h; if ((why = number_at(m, a, i, 0, n, &h.p))) return why; h.to = placed(&as, row3(at, i)); PUSH(m, to->hauls, h); }
    }
    if ((a = array_named(&all, "ties"))) {
        if (a->each != 9 || a->deep != 1) return "its array ties is (k, 9): where, along what, how near it is drawn in, how wide the tie is, and how far off it takes hold";
        const DrapeFile as = {.y_up = f->npz && f->y_up, .scale = f->scale};
        for (size_t i = 0; i < a->rows; i++) PUSH(m, to->bands, ((DrapeBand){placed(&as, row3(a, i)), placed(&(DrapeFile){.y_up = as.y_up, .scale = 1.}, d3(import_at(a, i, 0, 3), import_at(a, i, 0, 4), import_at(a, i, 0, 5))), import_at(a, i, 0, 6) * f->scale, import_at(a, i, 0, 7) * f->scale, import_at(a, i, 0, 8) * f->scale}));
    }
    return NULL;
}
Why drape_body(Mem *m, const void *file, size_t n, const char *name, bool y_up, double scale, Mesh *out) {
    Bytes b = {(uint8_t *)(uintptr_t)file, n, n};
    Why why;
    if (!(scale > 1e-6 && scale < 1e6)) return "a scale is how many metres one unit is";
    const bool npz = import_is_npz(file, n);
    if (npz && (why = import_npz(m, file, n, NULL, &b))) return why;
    ProbeFile f = {0};
    if ((why = probe_plain(m, &b, true)) || (why = probe_read(m, b.p, b.n, &f))) return why;
    if (!f.tris.n) return drape_why(m, "%s has no triangle to lie on", name);
    *out = mesh_of_tris(m, f.at, f.tris);
    for (size_t i = 0; i < out->at.n; i++) {
        V3 p = AT(out->at, i);
        if (npz && y_up) p = v3(p.c[0], -p.c[2], p.c[1]);
        for (int k = 0; k < 3; k++) if (!(fabsf(p.c[k]) < 1e6f)) return drape_why(m, "its point %zu is nowhere", i);
        AT(out->at, i) = mul(p, (float)scale);
    }
    return NULL;
}
