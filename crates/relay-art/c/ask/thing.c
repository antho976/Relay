// A thing out of its .glb as a picture has it: one mesh, its points once for each place and bone, what it is made of as the file says it. The
// C of `read` of src/rig/glb.rs and `Raw::figure` of src/rig/mod.rs for what does not move by itself; one with a skin, clips or shapes is a
// body, which is rig's, and is answered so.
#include "ask/thing.h"
#include "base/sort.h"
#include "file/json.h"
#include "shown/shown.h"

typedef struct { float c[4]; } Q;
typedef struct { V3 t; Q r; V3 s; } Trs;
LIST(size_t, Spots);
LIST(Trs, Poses);
LIST(Xf, Xfs);
static const Trs HERE = {{{0}}, {{0.f, 0.f, 0.f, 1.f}}, {{1.f, 1.f, 1.f}}};
static Q qmul(Q p, Q q) {
    const float *a = p.c, *b = q.c;
    return (Q){{a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]}};
}
static Q norm(Q q) {
    float l = 0.f;
    for (int k = 0; k < 4; k++) l += q.c[k] * q.c[k];
    l = sqrtf(l);
    if (!(l > 1e-12f)) return HERE.r;
    for (int k = 0; k < 4; k++) q.c[k] /= l;
    return q;
}
static V3 turn(Q q, V3 v) { V3 u = v3(q.c[0], q.c[1], q.c[2]), t = mul(cross(u, v), 2.f); return add(add(v, mul(t, q.c[3])), cross(u, t)); }
static V3 times(V3 a, V3 b) { return v3(a.c[0] * b.c[0], a.c[1] * b.c[1], a.c[2] * b.c[2]); }
static Trs then(const Trs *a, const Trs *in) { return (Trs){add(a->t, turn(a->r, times(a->s, in->t))), norm(qmul(a->r, in->r)), times(a->s, in->s)}; }
static V3 shared(V3 a, V3 b) { for (int k = 0; k < 3; k++) if (fabsf(b.c[k]) > 1e-9f) a.c[k] /= b.c[k]; return a; }
static Trs from(const Trs *a, const Trs *parent) {
    Q back = {{-parent->r.c[0], -parent->r.c[1], -parent->r.c[2], parent->r.c[3]}};
    return (Trs){shared(turn(back, sub(a->t, parent->t)), parent->s), norm(qmul(back, a->r)), shared(a->s, parent->s)};
}
static Xf xf_of(const Trs *a) {
    Xf o;
    for (int k = 0; k < 3; k++) {
        V3 c = turn(a->r, v3(k == 0 ? a->s.c[0] : 0.f, k == 1 ? a->s.c[1] : 0.f, k == 2 ? a->s.c[2] : 0.f));
        for (int r = 0; r < 3; r++) o.m[r][k] = (double)c.c[r];
        o.m[k][3] = (double)a->t.c[k];
    }
    return o;
}
/// A matrix's move, turn and size.
static Trs trs_of(const Xf *m) {
    double s[3], r[3][3], q[4];
    for (int c = 0; c < 3; c++) s[c] = sqrt(m->m[0][c] * m->m[0][c] + m->m[1][c] * m->m[1][c] + m->m[2][c] * m->m[2][c]);
    if (xf_size(m) < 0.) s[0] = -s[0];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[i][j] = m->m[i][j] / (fabs(s[j]) > 1e-12 ? s[j] : 1.);
    double tr = r[0][0] + r[1][1] + r[2][2];
    if (tr > 0.) {
        double k = sqrt(tr + 1.) * 2.;
        q[0] = (r[2][1] - r[1][2]) / k; q[1] = (r[0][2] - r[2][0]) / k; q[2] = (r[1][0] - r[0][1]) / k; q[3] = k / 4.;
    } else {
        int i = r[0][0] > r[1][1] && r[0][0] > r[2][2] ? 0 : r[1][1] > r[2][2] ? 1 : 2, j = (i + 1) % 3, l = (i + 2) % 3;
        double k = sqrt(most(1. + r[i][i] - r[j][j] - r[l][l], 1e-12)) * 2.;
        q[i] = k / 4.; q[j] = (r[j][i] + r[i][j]) / k; q[l] = (r[l][i] + r[i][l]) / k; q[3] = (r[l][j] - r[j][l]) / k;
    }
    return (Trs){v3((float)m->m[0][3], (float)m->m[1][3], (float)m->m[2][3]), norm((Q){{(float)q[0], (float)q[1], (float)q[2], (float)q[3]}}), v3((float)s[0], (float)s[1], (float)s[2])};
}
static V3 z_up(const float *p) { return v3(p[0], -p[2], p[1]); }
static uint32_t as_u32(float x) { return !(x > 0.f) ? 0 : x >= 4294967296.f ? UINT32_MAX : (uint32_t)x; }
static Xf ours(const Xf *a) {
    static const Xf UP = {{{1., 0., 0., 0.}, {0., 0., -1., 0.}, {0., 1., 0., 0.}}}, DOWN = {{{1., 0., 0., 0.}, {0., 0., 1., 0.}, {0., -1., 0., 0.}}};
    Xf o = xf_after(&UP, a);
    return xf_after(&o, &DOWN);
}

// ---- the file's numbers
/// `mem`: all of it lies there, and goes as soon as the model has it; NULL from then on.
typedef struct { size_t node; Mem *mem; V3s at; Ids corners, mat; V3s normal; V2s uv, uv2; Rgbas color; } Piece;
LIST(Piece, Pieces);
typedef struct { Mem *m, *own; const Json *doc; const uint8_t *bin; size_t n, whole, read, empty; const char *why; Pieces pieces; unsigned threads; } File;       // read: numbers, in all; empty: those that no byte of it holds
static bool no(File *f, const char *why) { if (!f->why) f->why = why; return false; }
static const Json *list_of(const File *f, const char *key) { return json_get(f->doc, key); }
static size_t many(const Json *l) { return l->kind == JSON_LIST ? l->n : 0; }
/// So many numbers more. Several surfaces may have the same ones, and a small file thousands that have the same thousands.
static bool again(File *f, size_t more) { f->read += more; return f->read <= 24000000 + 16 * f->whole || no(f, "it says the same numbers over and over: more than are read"); }
static bool view(File *f, uint64_t i, const uint8_t **p, size_t *n) {
    const Json *v = json_at(list_of(f, "bufferViews"), i);
    uint64_t of, off = json_u64_or(json_get(v, "byteOffset"), 0), long_;
    if (!json_u64(json_get(v, "buffer"), &of) || of || json_get(json_at(list_of(f, "buffers"), 0), "uri")->kind == JSON_TEXT) return no(f, "its numbers are in another file: export it as one .glb");
    if (!json_u64(json_get(v, "byteLength"), &long_)) return no(f, "a view with no length");
    if (off > f->n || long_ > f->n - off) return no(f, "cut short");
    *p = f->bin + off;
    *n = long_;
    return true;
}
static bool numbers(File *f, const uint8_t *b, size_t n, uint64_t kind, bool norm, uint64_t off, uint64_t stride, size_t count, size_t each, Floats *out) {
    size_t w = kind == 5120 || kind == 5121 ? 1 : kind == 5122 || kind == 5123 ? 2 : kind == 5125 || kind == 5126 ? 4 : 0;
    if (!w) return no(f, ask_say(f->m, "numbers of kind %llu", (unsigned long long)kind));
    if (!stride) stride = each * w;
    *out = (Floats){0};
    uint64_t last, end;
    if (count && (__builtin_mul_overflow((uint64_t)count - 1, stride, &last) || __builtin_add_overflow(last, off, &last) || __builtin_add_overflow(last, (uint64_t)(each * w), &end) || end > n)) return no(f, "cut short");
    SIZED(f->own, *out, count * each);
    // Nearly all there are: they lie there as they are wanted.
    if (kind == 5126 && stride == each * w) { if (count) memcpy(out->p, b + off, count * each * 4); return true; }
    for (size_t e = 0; e < count; e++) for (size_t k = 0; k < each; k++) {
        const uint8_t *p = b + off + e * stride + k * w;
        float x;
        if (kind == 5120) { x = (float)(int8_t)p[0]; if (norm) x = mostf(x / 127.f, -1.f); }
        else if (kind == 5121) x = (float)p[0] / (norm ? 255.f : 1.f);
        else if (kind == 5122) { int16_t v; memcpy(&v, p, 2); x = (float)v; if (norm) x = mostf(x / 32767.f, -1.f); }
        else if (kind == 5123) { uint16_t v; memcpy(&v, p, 2); x = (float)v / (norm ? 65535.f : 1.f); }
        else if (kind == 5125) { uint32_t v; memcpy(&v, p, 4); x = (float)v; }
        else memcpy(&x, p, 4);
        out->p[e * each + k] = x;
    }
    return true;
}
static bool accessor(File *f, const Json *i, const Json **a) {
    uint64_t at;
    if (!json_u64(i, &at)) return no(f, "no accessor");
    *a = json_at(list_of(f, "accessors"), at);
    return true;
}
static bool floats(File *f, const Json *i, Floats *out, size_t *each) {
    static const struct { const char *is; size_t n; } KINDS[] = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}, {"MAT4", 16}};
    const Json *a;
    size_t n = 0;
    if (!accessor(f, i, &a)) return false;
    for (size_t k = 0; k < 5; k++) if (json_is(json_get(a, "type"), KINDS[k].is)) n = KINDS[k].n;
    if (!n) return no(f, "an accessor of a kind not read");
    uint64_t count = json_u64_or(json_get(a, "count"), 0), kind = json_u64_or(json_get(a, "componentType"), 0), v;
    if (count > 50000000 / n) return no(f, "too many numbers");
    bool norm = json_get(a, "normalized")->kind == JSON_TRUE;
    const uint8_t *b;
    size_t long_;
    if (json_u64(json_get(a, "bufferView"), &v)) {
        if (!again(f, count * n) || !view(f, v, &b, &long_) || !numbers(f, b, long_, kind, norm, json_u64_or(json_get(a, "byteOffset"), 0), json_u64_or(json_get(json_at(list_of(f, "bufferViews"), v), "byteStride"), 0), count, n, out)) return false;
    } else {
        // Each of them is nothing, and a file of a few bytes may say it has millions.
        f->empty += count * n;
        if (f->empty > 1000000 + 64 * f->whole) return no(f, "it says it has more numbers than a file of its length could");
        *out = (Floats){0}; SIZED(f->own, *out, count * n); FILL(*out, 0.f);
    }
    const Json *s = json_get(a, "sparse");
    if (s->kind == JSON_OBJECT) {
        const Json *at = json_get(s, "indices"), *to = json_get(s, "values");
        uint64_t c = json_u64_or(json_get(s, "count"), 0), w;
        Floats where, what;
        if (c > 50000000 / n) return no(f, "too many numbers");
        if (!json_u64(json_get(at, "bufferView"), &w)) return no(f, "sparse");
        if (!view(f, w, &b, &long_) || !numbers(f, b, long_, json_u64_or(json_get(at, "componentType"), 0), norm, json_u64_or(json_get(at, "byteOffset"), 0), 0, c, 1, &where)) return false;
        if (!json_u64(json_get(to, "bufferView"), &w)) return no(f, "sparse");
        if (!view(f, w, &b, &long_) || !numbers(f, b, long_, kind, norm, json_u64_or(json_get(to, "byteOffset"), 0), 0, c, n, &what)) return false;
        for (size_t k = 0; k < c; k++) {
            size_t to_ = place((double)where.p[k]);
            if (to_ >= count) return no(f, "sparse out of range");
            for (size_t j = 0; j < n; j++) out->p[to_ * n + j] = what.p[k * n + j];
        }
    }
    *each = n;
    return true;
}
/// Whole numbers past 2^24 do not fit a float: these are read on their own.
static bool indices(File *f, const Json *i, Ids *out) {
    const Json *a;
    uint64_t kind, v;
    *out = (Ids){0};
    if (!accessor(f, i, &a)) return false;
    if (!json_u64(json_get(a, "componentType"), &kind) || kind != 5125) {
        Floats x;
        size_t each;
        if (!floats(f, i, &x, &each)) return false;
        SIZED(f->own, *out, x.n);
        for (size_t k = 0; k < x.n; k++) out->p[k] = as_u32(x.p[k]);
        return true;
    }
    if (!json_u64(json_get(a, "bufferView"), &v)) return no(f, "indices with no numbers");
    uint64_t off = json_u64_or(json_get(a, "byteOffset"), 0), count = json_u64_or(json_get(a, "count"), 0);
    const uint8_t *b;
    size_t n;
    if (!view(f, v, &b, &n)) return false;
    if (off > n || count > (n - off) / 4) return no(f, "cut short");
    if (!again(f, count)) return false;
    SIZED(f->own, *out, count);
    if (count) memcpy(out->p, b + off, count * 4);
    return true;
}
static void some(const Json *v, size_t n, float *to) {
    double x;
    if (v->kind == JSON_LIST && v->n == n) for (size_t k = 0; k < n; k++) to[k] = json_f64(json_at(v, k), &x) ? (float)x : 0.f;
}
static const char *word(File *f, const Json *t) { return ask_say(f->m, "%.*s", (int)t->n, t->text); }

// ---- one surface
/// Numbers of a surface, or none: an attribute it has not.
static bool may(File *f, const Json *at, const char *key, Floats *out, size_t *each) {
    *out = (Floats){0};
    *each = 0;
    const Json *i = json_get(at, key);
    return i->kind == JSON_NULL || floats(f, i, out, each);
}
/// How many corners' worth there is: one asked for past it is cut short, where the Rust stops.
static bool holds(File *f, const Floats *l, size_t each, size_t n) { return !each || l->n / each >= n || no(f, "cut short"); }
/// The corners of a surface's triangles, as many of them at once as there are threads.
enum { FEW = 4096 };
typedef struct { const Ids *idx; const Floats *nrm, *tex, *tex2, *col; size_t en, et, et2, ec; const double (*ways)[3]; bool mirrored; uint32_t mat; Piece *to; } Cornered;
static void cornered(void *of, size_t from, size_t to) {
    const Cornered *w = of;
    Piece *o = w->to;
    for (size_t t = from; t < to; t++) {
        o->mat.p[t] = w->mat;
        for (size_t c = 0; c < 3; c++) {
            const size_t at = t * 3 + c, i = w->idx->p[t * 3 + (w->mirrored && c ? 3 - c : c)], ec = w->ec;
            o->corners.p[at] = (uint32_t)i;
            if (w->en) {
                V3 n = z_up(w->nrm->p + i * 3), v;
                for (int r = 0; r < 3; r++) { double s = -0.; for (int k = 0; k < 3; k++) s += w->ways[r][k] * (double)n.c[k]; v.c[r] = (float)s; }
                o->normal.p[at] = unit(v);
            }
            if (w->et) o->uv.p[at] = (V2){{w->tex->p[i * 2], 1.f - w->tex->p[i * 2 + 1]}};
            if (w->et2) o->uv2.p[at] = (V2){{w->tex2->p[i * 2], 1.f - w->tex2->p[i * 2 + 1]}};
            if (ec) { Rgba p; for (size_t k = 0; k < 4; k++) { float x = k < ec ? withinf(w->col->p[i * ec + k], 0.f, 1.f) * 255.f + .5f : 255.f; p.c[k] = x > 0.f ? (uint8_t)x : 0; } o->color.p[at] = p; }
        }
    }
}
static bool surface_in(File *f, const Json *prim, const Xf *put, Mem *m, Piece *out) {
    const Json *at = json_get(prim, "attributes"), *made = json_get(json_at(list_of(f, "materials"), json_u64_or(json_get(prim, "material"), UINT64_MAX)), "extras");
    Piece o = *out;
    Floats pos, nrm, tex, tex2 = {0}, col;
    size_t each, en, et, et2 = 0, ec;
    uint64_t second;
    double ways[3][3];
    xf_ways(put, ways);
    if (!floats(f, json_get(at, "POSITION"), &pos, &each)) return false;
    SIZED(m, o.at, pos.n / 3);
    for (size_t i = 0; i < o.at.n; i++) o.at.p[i] = xf_point(put, z_up(pos.p + i * 3));
    if (pos.n % 3) return no(f, "cut short");
    Ids idx = {0};
    if (json_get(prim, "indices")->kind == JSON_NULL) for (size_t i = 0; i < o.at.n; i++) PUSH(f->own, idx, (uint32_t)i);
    else if (!indices(f, json_get(prim, "indices"), &idx)) return false;
    for (size_t i = 0; i < idx.n; i++) if (idx.p[i] >= o.at.n) return no(f, "a face of a point it has not");
    if (!may(f, at, "NORMAL", &nrm, &en) || !may(f, at, "TEXCOORD_0", &tex, &et) || !may(f, at, "COLOR_0", &col, &ec)) return false;
    // Where the fine tiles lie by a set of their own.
    if (json_u64(json_get(json_get(made, "relay_grain"), "texCoord"), &second) && second && second < 8) {
        if (!may(f, at, ask_say(f->m, "TEXCOORD_%u", (unsigned)second), &tex2, &et2)) return false;
        if (et2 != 2) et2 = 0;
    }
    if (!ec) {
        Floats a, b;
        size_t ea, eb;
        if (!may(f, at, "TEXCOORD_1", &a, &ea) || !may(f, at, "TEXCOORD_2", &b, &eb)) return false;
        if (ea == 2 && eb == 2 && json_get(json_get(made, "relay"), "marks")->kind == JSON_TRUE) {
            for (size_t i = 0; i + 1 < a.n && i + 1 < b.n; i += 2) { PUSH(f->own, col, a.p[i]); PUSH(f->own, col, a.p[i + 1]); PUSH(f->own, col, b.p[i]); PUSH(f->own, col, b.p[i + 1]); }
            ec = 4;
        }
    }
    if ((en && en < 3) || et == 1) return no(f, "cut short");
    // The Rust finds these by three and by two, whatever the file says goes together.
    if (idx.n > 2 && (!holds(f, &nrm, en ? 3 : 0, o.at.n) || !holds(f, &tex, et ? 2 : 0, o.at.n) || !holds(f, &tex2, et2, o.at.n) || !holds(f, &col, ec, o.at.n))) return false;
    // Every corner is one of its points, and each point has its numbers: that was asked above, once for all.
    const size_t tris = idx.n / 3;
    SIZED(m, o.mat, tris); SIZED(m, o.corners, tris * 3);
    if (en) SIZED(m, o.normal, tris * 3);
    if (et) SIZED(m, o.uv, tris * 3);
    if (et2) SIZED(m, o.uv2, tris * 3);
    if (ec) SIZED(m, o.color, tris * 3);
    share(tris, FEW, f->threads, cornered, &(Cornered){&idx, &nrm, &tex, &tex2, &col, en, et, et2, ec, (const double (*)[3])ways, xf_size(put) < 0., (uint32_t)json_u64_or(json_get(prim, "material"), 0), &o});
    *out = o;
    return true;
}
/// What is read on the way to it goes with it.
static bool surface(File *f, const Json *prim, size_t node, const Xf *put, Pieces *out) {
    Mem *was = f->own, led;
    size_t cap = 0;
    Piece o = {.node = node, .mem = mem_grow(was, NULL, &cap, 1, sizeof(Mem))};
    mem_open(o.mem);
    mem_open(&led);
    PUSH(was, *out, o);
    f->own = &led;
    const bool ok = surface_in(f, prim, put, o.mem, &o);
    f->own = was;
    mem_close(&led);
    AT(*out, out->n - 1) = o;
    return ok;
}
static void piece_over(Piece *p) { if (p->mem) mem_close(p->mem); *p = (Piece){.node = p->node}; }

// ---- its nodes
typedef struct { const char *name; size_t up; Xf world; bool joint; } Node;       // up: SIZE_MAX for none
LIST(Node, Nodes);
/// The file has its nodes in any order; here each comes after what it hangs on.
static bool nodes(File *f, Nodes *out, Spots *order) {
    const Json *l = list_of(f, "nodes");
    size_t n = many(l);
    Spots up = {0}, at = {0};
    Xfs world = {0};
    SIZED(f->own, up, n);
    SIZED(f->own, at, n);
    FILL(up, SIZE_MAX);
    for (size_t i = 0; i < n; i++) {
        const Json *c = json_get(json_at(l, i), "children");
        for (size_t k = 0; k < many(c); k++) { uint64_t x; if (json_u64(json_at(c, k), &x)) { if (x >= n) return no(f, "a node hangs a node it has not"); up.p[x] = i; } }
    }
    for (size_t i = 0; i < n; i++) if (up.p[i] == SIZE_MAX) PUSH(f->own, *order, i);
    for (size_t k = 0; k < order->n; k++) {
        const Json *c = json_get(json_at(l, order->p[k]), "children");
        for (size_t j = 0; j < many(c); j++) { uint64_t x; if (json_u64(json_at(c, j), &x)) PUSH(f->own, *order, x); }
        if (order->n > n) return no(f, "its nodes hang in a ring");
    }
    for (size_t k = 0; k < order->n; k++) at.p[order->p[k]] = k;
    // One that two hang comes twice, and may come before what it hangs on.
    for (size_t k = 0; k < order->n; k++) { size_t p = up.p[order->p[k]]; if (p != SIZE_MAX && at.p[p] >= k) return no(f, "its nodes hang in a ring"); }
    for (size_t k = 0; k < order->n; k++) {
        size_t i = order->p[k];
        const Json *x = json_at(l, i), *name = json_get(x, "name"), *whole_ = json_get(x, "matrix");
        Trs own = HERE;
        if (whole_->kind == JSON_LIST) {
            float v[16] = {0};
            Xf by;
            some(whole_, 16, v);
            for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) by.m[r][c] = (double)v[c * 4 + r];
            own = trs_of(&by);
        } else { some(json_get(x, "translation"), 3, own.t.c); some(json_get(x, "rotation"), 4, own.r.c); some(json_get(x, "scale"), 3, own.s.c); }
        Xf w = xf_of(&own);
        size_t p = up.p[i] == SIZE_MAX ? SIZE_MAX : at.p[up.p[i]];
        if (p != SIZE_MAX) w = xf_after(&AT(world, p), &w);
        PUSH(f->own, world, w);
        PUSH(f->own, *out, ((Node){name->kind == JSON_TEXT ? word(f, name) : ask_say(f->m, "node_%zu", i), p, ours(&w), false}));
    }
    return true;
}

// ---- what it says
static Doc *no_pictures(Mem *m, const Json *materials) {
    Doc *l = stuff_doc(m, materials);
    for (size_t i = 0; i < l->of.n; i++) {
        Doc *in[2] = {l->of.p[i].is, stuff_doc_get(l->of.p[i].is, "pbrMetallicRoughness")};
        for (int k = 0; k < 2; k++) {
            if (!stuff_doc_is(in[k], JSON_OBJECT)) continue;
            size_t kept = 0;
            for (size_t j = 0; j < in[k]->of.n; j++) { DocPart p = in[k]->of.p[j]; if (p.len < 7 || memcmp(p.key + p.len - 7, "Texture", 7)) in[k]->of.p[kept++] = p; }
            in[k]->of.n = kept;
        }
    }
    return l;
}
static bool looks(File *f, Look *look, Notes *notes) {
    const Json *l = list_of(f, "images");
    bool away = false;
    *look = (Look){.materials = list_of(f, "materials"), .textures = list_of(f, "textures")};
    for (size_t i = 0; i < many(l); i++) {
        uint64_t v;
        if (json_u64(json_get(json_at(l, i), "bufferView"), &v)) { LookImage o; if (!view(f, v, &o.p, &o.n)) return false; PUSH(f->m, look->images, o); }
        else if (json_is(json_get(json_get(f->doc, "asset"), "generator"), "relay-art")) away = true;
        else { const Json *at = json_get(json_at(l, i), "uri"); return no(f, ask_say(f->m, "its pictures are in other files, such as %.80s: export it as one .glb", at->kind == JSON_TEXT ? word(f, at) : "one with no name")); }
    }
    if (!away) return true;
    PUSH(f->m, *notes, "its pictures lie beside it and are not read: art_export for Unreal writes them into the .glb");
    JsonOut o = json_out(f->m, false);
    Json *bare = NULL;
    size_t cap = 0;
    JsonWrong w;
    bare = mem_grow(f->m, NULL, &cap, 1, sizeof *bare);
    stuff_doc_put(&o, no_pictures(f->own, look->materials));
    if (!json_read(f->m, o.to.p, o.to.n, bare, &w)) give_up("materials that were written and cannot be read");
    look->materials = bare;
    look->textures = NULL;
    look->images = (LookImages){0};
    return true;
}

// ---- all of it as one thing
typedef struct { Poses rest; Spots up; Ids holds; DrawNames names; Mesh mesh; } Still;
static bool still_joint(const void *of, Text name, uint32_t *which) {
    const Still *s = of;
    for (size_t i = 0; i < s->names.n; i++) if (strlen(s->names.p[i]) == name.n && !memcmp(s->names.p[i], name.p, name.n)) { *which = (uint32_t)i; return true; }
    return false;
}
static V3 still_bone(const void *of, DrawPose at, uint32_t which) { (void)at; return AT(((const Still *)of)->rest, which).t; }
static bool still_mount(const void *of, DrawPose at, Text name, uint32_t which, V3 *out, Mem *m, const char **why) {
    const Still *s = of;
    ShownBones all = {0};
    (void)at;
    for (size_t i = 0; i < s->rest.n; i++) { const Trs *b = &s->rest.p[i]; PUSH(m, all, ((ShownBone){AT(s->names, i), AT(s->up, i), b->t, {b->r.c[0], b->r.c[1], b->r.c[2], b->r.c[3]}, b->s})); }
    return shown_spot(m, &all, &s->mesh, name, which, out, why);
}
static uint32_t still_holds(const void *of, uint32_t point) { return AT(((const Still *)of)->holds, point); }
static void still_points(const void *of, Mem *m, DrawPose at, const uint32_t *some_, size_t n, V3 *out) { (void)m; (void)at; const Still *s = of; for (size_t i = 0; i < n; i++) out[i] = AT(s->mesh.at, some_[i]); }
static const DrawBody STILL = {.joint = still_joint, .bone = still_bone, .mount = still_mount, .holds = still_holds, .points = still_points};

void viewed_bare(DrawModel *a) { ((Still *)(uintptr_t)a->of)->mesh = (Mesh){0}; a->mesh = (Mesh){0}; }

/// Points are one where they lie in one place on one bone, down to the last bit.
static uint64_t mixed(const uint32_t c[4]) { uint64_t h = 0; for (int k = 0; k < 4; k++) { h = (h ^ c[k]) * 0x9e3779b97f4a7c15ull; h ^= h >> 29; } return h; }
static uint64_t worded(const char *s) { uint64_t h = 0xcbf29ce484222325u; for (; *s; s++) h = (h ^ (uint8_t)*s) * 0x100000001b3u; return h ^ h >> 29; }
/// A piece's triangles after those of the pieces before it, but for those two of whose corners are one point: how many there are up to each lot of FEW, then all lots at once.
enum { AHEAD = 16 };
typedef struct { const Piece *p; const Ids *of; size_t was; bool any_color, any_uv2; Ids before; Flags flat; Ids *corners, *mat; V3s *normal; V2s *uv, *uv2; Rgbas *color; } Facing;
static bool faced(const Facing *w, size_t t, Tri *v) {
    for (size_t k = 0; k < 3; k++) v->v[k] = AT(*w->of, w->p->corners.p[t * 3 + k]);
    return v->v[0] != v->v[1] && v->v[1] != v->v[2] && v->v[0] != v->v[2];
}
static void are_faces(void *of, size_t from, size_t to) {
    Facing *w = of;
    for (size_t k = from; k < to; k++) { uint32_t n = 0; Tri v; for (size_t t = k * FEW; t < w->p->mat.n && t < (k + 1) * FEW; t++) n += faced(w, t, &v); AT(w->before, k + 1) = n; }
}
static void faces_put(void *of, size_t from, size_t to) {
    Facing *w = of;
    const Piece *p = w->p;
    for (size_t k = from; k < to; k++) {
        size_t at = w->was + AT(w->before, k);
        bool flat = false;
        for (size_t t = k * FEW; t < p->mat.n && t < (k + 1) * FEW; t++) {
            Tri v;
            if (!faced(w, t, &v)) continue;
            for (size_t c = 0; c < 3; c++) AT(*w->corners, at * 3 + c) = v.v[c];
            AT(*w->mat, at) = p->mat.p[t];
            for (size_t c = t * 3, to_ = at * 3; c < t * 3 + 3; c++, to_++) {
                const V3 n = c < p->normal.n ? p->normal.p[c] : v3(0.f, 0.f, 0.f);
                flat |= !NOT_ALIKE(n);
                AT(*w->normal, to_) = n;
                AT(*w->uv, to_) = c < p->uv.n ? p->uv.p[c] : (V2){{0.f, 0.f}};
                if (w->any_uv2) AT(*w->uv2, to_) = c < p->uv2.n ? p->uv2.p[c] : (V2){{0.f, 0.f}};
                if (w->any_color) AT(*w->color, to_) = c < p->color.n ? p->color.p[c] : (Rgba){{255, 255, 255, 255}};
            }
            at++;
        }
        AT(w->flat, k) = flat;
    }
}
static bool one(File *f, const char *name, Nodes *all, Pieces *pieces, Look *look, DrawModel *out) {
    Mem *own = f->own;
    Spots order = {0}, place_ = {0};
    Still *s = NULL;
    size_t cap = 0, roots = 0;
    s = mem_grow(f->m, NULL, &cap, 1, sizeof *s);
    *s = (Still){0};
    for (size_t i = 0; i < pieces->n; i++) all->p[pieces->p[i].node].joint = true;
    // What stands between two that are one is one too.
    for (size_t i = 0; i < all->n; i++) {
        if (!all->p[i].joint) continue;
        size_t up = all->p[i].up;
        while (up != SIZE_MAX && !all->p[up].joint) up = all->p[up].up;
        if (up != SIZE_MAX) for (size_t k = all->p[i].up; k != up; k = all->p[k].up) all->p[k].joint = true;
    }
    // Those with fewer above them first; each comes after what it hangs on already.
    Spots deep = {0};
    Keyeds by = {0}, spare = {0};
    for (size_t i = 0; i < all->n; i++) {
        size_t up = all->p[i].up;
        PUSH(own, deep, up == SIZE_MAX ? 0 : AT(deep, up) + 1);
        if (all->p[i].joint) PUSH(own, by, ((Keyed){AT(deep, i), (uint32_t)i}));
    }
    sort_keyed(own, &by, &spare, 1);
    for (size_t i = 0; i < by.n; i++) PUSH(own, order, by.p[i].v);
    SIZED(own, place_, all->n);
    FILL(place_, SIZE_MAX);
    Poses rest = {0}, still = {0}, stood = {0};
    DrawNames used = {0};                                        // the names that are taken, a table at most half full
    size_t names = 16;
    while (names < order.n * 2) names *= 2;
    SIZED(own, used, names);
    FILL(used, NULL);
    Spots parent = {0};
    for (size_t k = 0; k < order.n; k++) {
        const Node *n = &all->p[order.p[k]];
        AT(place_, order.p[k]) = k;
        const char *said = n->name;
        for (size_t j = 1;; said = ask_say(own, "%s_%zu", n->name, ++j)) {
            size_t h = worded(said) & (names - 1);
            while (used.p[h] && strcmp(used.p[h], said)) h = (h + 1) & (names - 1);
            if (used.p[h]) continue;
            used.p[h] = said = j > 1 ? ask_say(f->m, "%s", said) : said;
            break;
        }
        PUSH(f->m, s->names, said);
        size_t up = n->up;
        while (up != SIZE_MAX && !all->p[up].joint) up = all->p[up].up;
        roots += up == SIZE_MAX;
        // A bone no skin holds keeps its place on the one above.
        size_t above = up == SIZE_MAX ? SIZE_MAX : AT(place_, up);
        Trs g = trs_of(&n->world);
        PUSH(own, still, g);
        if (above != SIZE_MAX) { Trs l = from(&g, &AT(still, above)); g = then(&AT(stood, above), &l); }
        PUSH(own, stood, g);
        // Sizes that were only units go: a bone at rest is of size 1.
        g.s = v3(1.f, 1.f, 1.f);
        PUSH(own, rest, g);
        PUSH(own, parent, above);
    }
    // A still thing in pieces is one thing.
    bool as_one = roots > 1 || !order.n;
    if (as_one) { s->names = (DrawNames){0}; PUSH(f->m, s->names, "root"); PUSH(f->m, s->rest, HERE); PUSH(f->m, s->up, SIZE_MAX); }
    else for (size_t k = 0; k < rest.n; k++) {
        // Through where it is from the one it hangs on, as a pose has it.
        size_t up = parent.p[k];
        Trs l = up == SIZE_MAX ? rest.p[k] : from(&rest.p[k], &rest.p[up]);
        PUSH(f->m, s->rest, up == SIZE_MAX ? l : then(&AT(s->rest, up), &l));
        PUSH(f->m, s->up, up);
    }
    Mesh mesh = {0};
    Data mat = {.kind = OF_U32}, uv = {.kind = OF_V2}, normal = {.kind = OF_V3}, color = {.kind = OF_RGBA8};
    mat.u32 = (Ids){0}; uv.v2 = (V2s){0}; normal.v3 = (V3s){0}; color.rgba = (Rgbas){0};
    Data uv2 = {.kind = OF_V2};
    uv2.v2 = (V2s){0};
    bool any_color = false, any_uv2 = false, flat = false;
    size_t faces = 0, points = 0;
    for (size_t i = 0; i < pieces->n; i++) { any_color |= pieces->p[i].color.n > 0; any_uv2 |= pieces->p[i].uv2.n > 0; faces += pieces->p[i].mat.n; points += pieces->p[i].at.n; }
    // Room for all at once, that none of them is copied from a shorter one on its way.
    if (faces >= UINT32_MAX / 6) give_up("more triangles than a mesh can hold");
    SIZED(f->m, mesh.at, points); SIZED(f->m, mesh.corners, faces * 3); SIZED(f->m, mat.u32, faces); SIZED(f->m, normal.v3, faces * 3); SIZED(f->m, uv.v2, faces * 3); SIZED(f->m, s->holds, points);
    if (any_color) SIZED(f->m, color.rgba, faces * 3);
    if (any_uv2) SIZED(f->m, uv2.v2, faces * 3);
    uv2.v2.n = 0;
    mesh.at.n = mesh.corners.n = mat.u32.n = normal.v3.n = uv.v2.n = color.rgba.n = s->holds.n = 0;
    for (size_t i = 0; i < pieces->n; i++) {
        Piece *p = &pieces->p[i];
        uint32_t held = 0;
        for (size_t up = p->node; !as_one && up != SIZE_MAX; up = all->p[up].up) if (AT(place_, up) != SIZE_MAX) { held = (uint32_t)(uint16_t)place_.p[up]; break; }
        Ids of = {0}, seen = {0};                                // `seen`: a table of which point of the mesh is where, UINT32_MAX for none
        size_t room = 16;
        while (room < p->at.n * 2) room *= 2;
        SIZED(p->mem, seen, room); SIZED(p->mem, of, p->at.n);
        FILL(seen, UINT32_MAX);
        for (size_t v = 0; v < p->at.n; v++) {
            // The table of a land is larger than what lies near a processor: a place is fetched while others are looked at.
            if (v + AHEAD < p->at.n) { uint32_t c[4] = {0, 0, 0, held}; memcpy(c, p->at.p[v + AHEAD].c, 12); __builtin_prefetch(&seen.p[mixed(c) & (room - 1)], 1); }
            uint32_t c[4] = {0, 0, 0, held};
            memcpy(c, p->at.p[v].c, 12);
            size_t h = mixed(c) & (room - 1);
            while (seen.p[h] != UINT32_MAX && memcmp(AT(mesh.at, seen.p[h]).c, c, 12)) h = (h + 1) & (room - 1);
            if (seen.p[h] == UINT32_MAX) { seen.p[h] = (uint32_t)mesh.at.n; PUSH(f->m, mesh.at, p->at.p[v]); PUSH(f->m, s->holds, held); }
            of.p[v] = seen.p[h];
        }
        const size_t lots = (p->mat.n + FEW - 1) / FEW, was = mat.u32.n;
        Facing w = {.p = p, .of = &of, .was = was, .any_color = any_color, .any_uv2 = any_uv2, .uv2 = &uv2.v2, .corners = &mesh.corners, .mat = &mat.u32, .normal = &normal.v3, .uv = &uv.v2, .color = &color.rgba};
        SIZED(p->mem, w.before, lots + 1); SIZED(p->mem, w.flat, lots);
        AT(w.before, 0) = 0;
        share(lots, 1, f->threads, are_faces, &w);
        for (size_t k = 0; k < lots; k++) AT(w.before, k + 1) += AT(w.before, k);
        const size_t now = was + AT(w.before, lots);
        SIZED(f->m, mesh.corners, now * 3); SIZED(f->m, mat.u32, now); SIZED(f->m, normal.v3, now * 3); SIZED(f->m, uv.v2, now * 3);
        if (any_color) SIZED(f->m, color.rgba, now * 3);
        if (any_uv2) SIZED(f->m, uv2.v2, now * 3);
        share(lots, 1, f->threads, faces_put, &w);
        for (size_t k = 0; k < lots; k++) flat |= AT(w.flat, k);
        piece_over(p);
    }
    SIZED(f->m, mesh.from, mesh.corners.n / 3 + 1);
    for (size_t t = 0; t < mesh.from.n; t++) mesh.from.p[t] = (uint32_t)t * 3;
    if (flat) {
        V3s round = {0};
        SIZED(own, round, mesh.at.n);
        FILL(round, v3(0.f, 0.f, 0.f));
        for (size_t t = 0; t < faces_of(&mesh); t++) { V3 d = face_way(&mesh, t); for (size_t c = t * 3; c < t * 3 + 3; c++) { V3 *n = &AT(round, mesh.corners.p[c]); *n = add(*n, d); } }
        for (size_t c = 0; c < normal.v3.n; c++) if (!NOT_ALIKE(normal.v3.p[c])) normal.v3.p[c] = unit(AT(round, mesh.corners.p[c]));
    }
    // Laid there as they are, and not copied in: they were made for it.
    PUSH(f->m, mesh.layers, ((Layer){"mat", BY_FACE, mat}));
    PUSH(f->m, mesh.layers, ((Layer){"uv", BY_CORNER, uv}));
    if (any_uv2) PUSH(f->m, mesh.layers, ((Layer){"uv_fine", BY_CORNER, uv2}));
    if (any_color) PUSH(f->m, mesh.layers, ((Layer){"color", BY_CORNER, color}));
    PUSH(f->m, mesh.layers, ((Layer){"normal", BY_CORNER, normal}));
    s->mesh = mesh;
    *out = (DrawModel){.name = name, .mesh = mesh, .joints = s->names, .thing = s->names.n < 3, .of = s, .body = &STILL};
    const Json *l = look->materials;
    for (size_t i = 0; i < many(l); i++) { const Json *n = json_get(json_at(l, i), "name"); PUSH(f->m, out->mats, n->kind == JSON_TEXT ? word(f, n) : "Material"); }
    if (!out->mats.n) PUSH(f->m, out->mats, "Default");
    return true;
}
static bool read_in(File *f, const char *name, DrawModel *out, Look *look, Notes *notes) {
    const Json *must = list_of(f, "extensionsRequired"), *l = list_of(f, "nodes"), *moves = list_of(f, "animations");
    for (size_t i = 0; i < many(must); i++) {
        const Json *x = json_at(must, i);
        const char *t = x->kind == JSON_TEXT ? word(f, x) : "";
        if (strstr(t, "draco") || strstr(t, "meshopt")) return no(f, ask_say(f->m, "it is packed with %s: export it without mesh compression", t));
    }
    Nodes all = {0};
    Spots order = {0};
    if (!nodes(f, &all, &order) || !looks(f, look, notes)) return false;
    if (many(list_of(f, "skins")) || many(moves)) return no(f, "it has bones or clips, so it is a body: shown_file reads it");
    for (size_t k = 0; k < order.n; k++) {
        uint64_t i;
        const Json *n = json_at(l, order.p[k]);
        if (!json_u64(json_get(n, "mesh"), &i)) continue;
        const Json *mesh = json_at(list_of(f, "meshes"), i), *said = json_get(mesh, "name"), *prims = json_get(mesh, "primitives");
        if (said->kind != JSON_TEXT) said = json_get(n, "name");
        if (said->kind == JSON_TEXT && said->n >= 4 && !memcmp(said->text, "UCX_", 4)) continue;
        for (size_t p = 0; p < many(prims); p++) {
            const Json *prim = json_at(prims, p), *mode = json_get(prim, "mode");
            uint64_t is;
            if (json_u64(mode, &is) && is != 4) { PUSH(f->m, *notes, "lines or strips in the file were left out"); continue; }
            if (many(json_get(prim, "targets"))) return no(f, "it has shapes a clip changes, so it is a body: shown_file reads it");
            if (!surface(f, prim, k, &all.p[k].world, &f->pieces)) return false;
        }
    }
    return one(f, name, &all, &f->pieces, look, out);
}
bool viewed_read(Mem *m, const void *file, size_t n, const char *name, DrawModel *out, Look *look, Notes *notes, const char **why) { return viewed_read_by(m, file, n, name, 1, out, look, notes, why); }
bool viewed_read_by(Mem *m, const void *file, size_t n, const char *name, unsigned threads, DrawModel *out, Look *look, Notes *notes, const char **why) {
    const uint8_t *b = file;
    Mem own;
    mem_open(&own);
    File f = {.m = m, .own = &own, .whole = n, .threads = threads};
    Json *doc = NULL;
    size_t cap = 0;
    JsonWrong w;
    uint32_t long_ = 0;
    if (n < 20 || memcmp(b, "glTF", 4)) no(&f, "not a .glb");
    else {
        memcpy(&long_, b + 12, 4);
        doc = mem_grow(m, NULL, &cap, 1, sizeof *doc);
        if (long_ > n - 20) no(&f, "cut short");
        else if (!json_read(m, b + 20, long_, doc, &w)) no(&f, ask_say(m, "%s at line %zu column %zu", w.why, w.line, w.column));
        else {
            f.doc = doc;
            if (n >= 28 + (size_t)long_) { f.bin = b + 28 + long_; f.n = n - 28 - long_; }
            read_in(&f, name, out, look, notes);
        }
    }
    for (size_t i = 0; i < f.pieces.n; i++) piece_over(&f.pieces.p[i]);
    mem_close(&own);
    *why = f.why;
    return !f.why;
}
/// Each face of `a` has the name that the face in its place has in `own`, `of` its number in `names`.
typedef struct { int64_t c[3]; uint32_t at; bool is; } Mid;
LIST(Mid, Mids);
static void mid(const Mesh *m, size_t t, int64_t c[3]) {
    for (int k = 0; k < 3; k++) { double s = 0.; for (size_t j = 0; j < 3; j++) s += (double)AT(m->at, AT(m->corners, t * 3 + j)).c[k]; c[k] = whole(round(s * 3e4)); }
}
static uint64_t by_mid(const int64_t c[3]) { uint64_t h = 0; for (int k = 0; k < 3; k++) { h = (h ^ (uint64_t)c[k]) * 0x9e3779b97f4a7c15ull; h ^= h >> 31; } return h; }
void viewed_named(Mem *m, DrawModel *a, const Mesh *own, Ids of, DrawNames names) {
    size_t n = faces_of(own), room = 16;
    if (own->corners.n != n * 3 || !names.n) return;
    Mem mine;
    mem_open(&mine);
    Mids all = {0};
    Data d = {.kind = OF_U32};
    d.u32 = (Ids){0};
    while (room < n * 2) room *= 2;
    SIZED(&mine, all, room);
    FILL(all, ((Mid){{0}, 0, false}));
    // Where two faces have one middle the later one's name is kept, as in the Rust.
    for (size_t t = 0; t < n && t < of.n; t++) {
        Mid x = {.at = of.p[t], .is = true};
        mid(own, t, x.c);
        size_t h = by_mid(x.c) & (room - 1);
        while (all.p[h].is && memcmp(all.p[h].c, x.c, sizeof x.c)) h = (h + 1) & (room - 1);
        all.p[h] = x;
    }
    for (size_t t = 0; t < faces_of(&a->mesh); t++) {
        int64_t c[3];
        mid(&a->mesh, t, c);
        size_t h = by_mid(c) & (room - 1);
        while (all.p[h].is && memcmp(all.p[h].c, c, sizeof c)) h = (h + 1) & (room - 1);
        PUSH(&mine, d.u32, all.p[h].is ? all.p[h].at : UINT32_MAX);
    }
    if (!mesh_set(m, &a->mesh, "named", BY_FACE, &d)) give_up("a name for each face that is not");
    a->named = names;
    mem_close(&mine);
}
