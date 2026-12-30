// A .glb, all of it, as numbers of one kind: each node's triangles where they stand. Nothing in the file is trusted.
#include <stdio.h>
#include "probe/probe.h"

enum { MOST_TRIS = 8000000, MOST_COPIED = 2000000, MOST_NODES = 1000000, MOST_BYTES = 1 << 30 };
typedef struct { Mem *m; Json doc; const uint8_t *bin; size_t n; const char *why; const Json *accessors, *views, *nodes, *meshes; size_t left, bytes; } File;
#define NO(f, ...) ((f)->why = jot_fmt((f)->m, __VA_ARGS__), false)

static const Json *deep(const Json *j, const char *a, const char *b) { return json_get(json_get(j, a), b); }
static size_t many(const Json *j) { return j->kind == JSON_LIST ? j->n : 0; }
static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static const char *word(File *f, const Json *j) { return j->kind == JSON_TEXT && j->n ? jot_word_of(f->m, (Text){j->text, j->n}) : NULL; }
static double real(const Json *j, double other) { double x; return json_f64(j, &x) ? x : other; }

static bool view_of(File *f, uint64_t i, const uint8_t **p, size_t *n, size_t *stride) {
    const Json *v = json_at(f->views, i);
    uint64_t off = json_u64_or(json_get(v, "byteOffset"), 0), many_;
    if (v->kind != JSON_OBJECT || !json_u64(json_get(v, "byteLength"), &many_)) return NO(f, "it names a stretch of bytes that is not there");
    if (json_u64_or(json_get(v, "buffer"), 0) || json_get(json_at(json_get(&f->doc, "buffers"), 0), "uri")->kind == JSON_TEXT) return NO(f, "its numbers are in another file: export it as one .glb");
    if (off > f->n || many_ > f->n - off) return NO(f, "it is cut short");
    *p = f->bin + off;
    *n = many_;
    if (stride) *stride = json_u64_or(json_get(v, "byteStride"), 0);
    return true;
}
static float number(const uint8_t *b, uint64_t kind, bool norm) {
    uint16_t two;
    uint32_t four;
    float x;
    switch (kind) {
        case 5120: x = (float)(int8_t)b[0]; return norm ? mostf(x / 127.f, -1.f) : x;
        case 5121: return norm ? (float)b[0] / 255.f : (float)b[0];
        case 5122: memcpy(&two, b, 2); x = (float)(int16_t)two; return norm ? mostf(x / 32767.f, -1.f) : x;
        case 5123: memcpy(&two, b, 2); return norm ? (float)two / 65535.f : (float)two;
        case 5125: memcpy(&four, b, 4); return (float)four;
        default: memcpy(&x, b, 4); return x;
    }
}
static size_t size_of(uint64_t kind) { return kind == 5120 || kind == 5121 ? 1 : kind == 5122 || kind == 5123 ? 2 : kind == 5125 || kind == 5126 ? 4 : 0; }
/// Whole numbers, or others, `each` of them `count` times. Exactly one of the two lists is wanted.
static bool fetch(File *f, uint64_t view, uint64_t off, uint64_t kind, bool norm, size_t count, size_t each, bool tight, Floats *real_, Ids *whole_) {
    const uint8_t *p;
    size_t n, stride, wide_ = size_of(kind);
    if (!wide_) return NO(f, "it has numbers of a kind that there is not (%llu)", (unsigned long long)kind);
    if (!view_of(f, view, &p, &n, &stride)) return false;
    if (!stride || tight || count < 2) stride = wide_ * each;        // of one thing the step is never taken, whatever it says
    if (count && (off > n || wide_ * each > n - off || (count - 1) > (n - off - wide_ * each) / stride)) return NO(f, "it is cut short");
    if (whole_) SIZED(f->m, *whole_, count * each); else SIZED(f->m, *real_, count * each);
    p += off;
    for (size_t i = 0; i < count; i++, p += stride) for (size_t k = 0; k < each; k++) {
        const uint8_t *b = p + k * wide_;
        if (real_) { real_->p[i * each + k] = number(b, kind, norm); continue; }
        uint32_t x = b[0];
        if (wide_ >= 2) x |= (uint32_t)b[1] << 8;
        if (wide_ == 4) x |= (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
        whole_->p[i * each + k] = x;
    }
    return true;
}
/// An accessor of things of `each` numbers (more than it has are nothing, fewer are left out).
static bool numbers(File *f, const Json *which, size_t least_, size_t most_, size_t *each, Floats *real_, Ids *whole_) {
    static const struct { const char *is; size_t n; } KIND[] = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}, {"MAT4", 16}};
    uint64_t i, view;
    if (!json_u64(which, &i) || i >= many(f->accessors)) return NO(f, "it names numbers that are not there");
    const Json *a = json_at(f->accessors, i), *type = json_get(a, "type"), *few = json_get(a, "sparse");
    *each = 0;
    for (size_t k = 0; k < 5; k++) if (json_is(type, SPOT(KIND, k).is)) *each = SPOT(KIND, k).n;
    if (*each < least_ || *each > most_) return NO(f, "a point has numbers of the wrong count");
    const uint64_t count = json_u64_or(json_get(a, "count"), 0), kind = json_u64_or(json_get(a, "componentType"), 0);
    const bool norm = json_get(a, "normalized")->kind == JSON_TRUE;
    if (count > f->left / *each) return NO(f, "it has more numbers than are read (100 million)");
    f->left -= count * *each;
    if (json_u64(json_get(a, "bufferView"), &view)) { if (!fetch(f, view, json_u64_or(json_get(a, "byteOffset"), 0), kind, norm, count, *each, false, real_, whole_)) return false; }
    else if (whole_) { SIZED(f->m, *whole_, count * *each); FILL(*whole_, 0); }
    else { SIZED(f->m, *real_, count * *each); FILL(*real_, 0.f); }
    if (few->kind != JSON_OBJECT || !real_) return true;
    const uint64_t n = json_u64_or(json_get(few, "count"), 0);
    const Json *at = json_get(few, "indices"), *by = json_get(few, "values");
    Ids places_ = {0};
    Floats values = {0};
    if (n > count) return NO(f, "it changes more numbers than there are");
    if (!fetch(f, json_u64_or(json_get(at, "bufferView"), UINT64_MAX), json_u64_or(json_get(at, "byteOffset"), 0), json_u64_or(json_get(at, "componentType"), 0), false, n, 1, true, NULL, &places_)) return false;
    if (!fetch(f, json_u64_or(json_get(by, "bufferView"), UINT64_MAX), json_u64_or(json_get(by, "byteOffset"), 0), kind, norm, n, *each, true, &values, NULL)) return false;
    for (size_t k = 0; k < n; k++) {
        if (places_.p[k] >= count) return NO(f, "it changes a number that is not there");
        copy(SPAN(*real_, places_.p[k] * *each, *each), SPAN(values, k * *each, *each), *each * sizeof(float));
    }
    return true;
}

// ---- where things stand
static Xf xf_of(const float *c) { Xf o; for (int r = 0; r < 3; r++) for (int k = 0; k < 4; k++) o.m[r][k] = (double)c[k * 4 + r]; return o; }
static Xf node_xf(const Json *n) {
    const Json *l = json_get(n, "matrix"), *t = json_get(n, "translation"), *r = json_get(n, "rotation"), *s = json_get(n, "scale");
    if (many(l) == 16) { float c[16]; for (size_t k = 0; k < 16; k++) c[k] = (float)real(json_at(l, k), 0.); return xf_of(c); }
    double q[4] = {0., 0., 0., 1.}, by[3] = {0., 0., 0.}, z[3] = {1., 1., 1.};
    for (size_t k = 0; k < 4 && many(r) == 4; k++) q[k] = real(json_at(r, k), q[k]);
    for (size_t k = 0; k < 3; k++) { if (many(t) == 3) by[k] = real(json_at(t, k), 0.); if (many(s) == 3) z[k] = real(json_at(s, k), 1.); }
    const double x = q[0], y = q[1], w = q[3], c = q[2];
    return (Xf){{{(1. - 2. * (y * y + c * c)) * z[0], 2. * (x * y - c * w) * z[1], 2. * (x * c + y * w) * z[2], by[0]},
                 {2. * (x * y + c * w) * z[0], (1. - 2. * (x * x + c * c)) * z[1], 2. * (y * c - x * w) * z[2], by[1]},
                 {2. * (x * c - y * w) * z[0], 2. * (y * c + x * w) * z[1], (1. - 2. * (x * x + y * y)) * z[2], by[2]}}};
}
typedef struct { uint32_t node; Xf at; } Stood;
LIST(Stood, Stoods);
static bool stand(File *f, Stoods *out, Ids *where) {
    const size_t n = many(f->nodes);
    const Json *scenes = json_get(&f->doc, "scenes"), *top = json_get(json_at(scenes, json_u64_or(json_get(&f->doc, "scene"), 0)), "nodes");
    Flags under = {0};
    if (n > MOST_NODES) return NO(f, "it has more nodes than are read (a million)");
    SIZED(f->m, under, n);
    FILL(under, 0);
    SIZED(f->m, *where, n);
    FILL(*where, PROBE_NONE);
    for (size_t i = 0; i < n; i++) {
        const Json *kids = json_get(json_at(f->nodes, i), "children");
        for (size_t k = 0; k < many(kids); k++) { uint64_t c = json_u64_or(json_at(kids, k), UINT64_MAX); if (c >= n) return NO(f, "a node hangs a node it has not"); under.p[c] = 1; }
    }
    static const Xf HERE = {{{1., 0., 0., 0.}, {0., 1., 0., 0.}, {0., 0., 1., 0.}}};
    if (many(scenes)) for (size_t k = 0; k < many(top); k++) { uint64_t c = json_u64_or(json_at(top, k), UINT64_MAX); if (c >= n) return NO(f, "its scene names a node that is not there"); PUSH(f->m, *out, ((Stood){(uint32_t)c, HERE})); }
    else for (size_t i = 0; i < n; i++) if (!under.p[i]) PUSH(f->m, *out, ((Stood){(uint32_t)i, HERE}));
    for (size_t k = 0; k < out->n; k++) {
        Stood *s = &AT(*out, k);
        const Json *is = json_at(f->nodes, s->node), *kids = json_get(is, "children");
        const Xf own = node_xf(is), at = xf_after(&s->at, &own);
        s->at = at;
        if (AT(*where, s->node) != PROBE_NONE) return NO(f, "a node hangs in two places, or its nodes hang in a ring");
        AT(*where, s->node) = (uint32_t)k;
        for (size_t c = 0; c < many(kids); c++) PUSH(f->m, *out, ((Stood){(uint32_t)json_u64_or(json_at(kids, c), 0), at}));
    }
    return true;
}
/// Whether a node's name says that it is a version for far off, `Lid_LOD2`, and how much of the name comes before that.
static bool far_named(const char *name, size_t *stem) {
    const size_t n = strlen(name);
    size_t k = n;
    while (k && name[k - 1] >= '0' && name[k - 1] <= '9') k--;
    if (k == n || k < 5 || n - k > 2 || name[k] == '0' || (strncmp(name + k - 4, "_LOD", 4) && strncmp(name + k - 4, "_lod", 4))) return false;
    *stem = k - 4;
    return true;
}
/// What each bone of a skin does to the points that hang on it.
LIST(Xf, Xfs);
static bool skin_of(File *f, uint64_t which, const Stoods *all, const Ids *where, Xfs *out) {
    const Json *s = json_at(json_get(&f->doc, "skins"), which), *joints = json_get(s, "joints"), *back = json_get(s, "inverseBindMatrices");
    Floats b = {0};
    size_t each;
    if (!many(joints)) return NO(f, "a skin has no bones");
    // Each node that hangs on it has them anew: a small file could ask for more than there is memory.
    if (many(joints) > f->left / 24) return NO(f, "it has more numbers than are read (100 million)");
    f->left -= many(joints) * 24;
    if (back->kind == JSON_NUMBER && !numbers(f, back, 16, 16, &each, &b, NULL)) return false;
    for (size_t k = 0; k < many(joints); k++) {
        const uint64_t n = json_u64_or(json_at(joints, k), UINT64_MAX);
        if (n >= where->n || where->p[n] == PROBE_NONE) return NO(f, "a bone of a skin is not in the scene");
        Xf at = AT(*all, where->p[n]).at;
        if (b.n) { if ((k + 1) * 16 > b.n) return NO(f, "a skin has more bones than matrices"); const Xf first = xf_of(b.p + k * 16); at = xf_after(&at, &first); }
        PUSH(f->m, *out, at);
    }
    return true;
}

// ---- its surfaces
static V3 z_up(V3 p) { return v3(p.c[0], -p.c[2], p.c[1]); }
static V3 three(const Floats *l, size_t i) { const float *p = SPAN(*l, i * 3, 3); return v3(p[0], p[1], p[2]); }
static unsigned set_of(const ProbeMats *l, uint32_t mat) {
    if (mat < l->n) for (int k = 0; k < PROBE_KINDS; k++) if (l->p[mat].tex[k].image != PROBE_NONE) return l->p[mat].tex[k].set;
    return 0;
}
/// The numbers of its own at the points of one surface, from `base` on: only by these names, and nothing for the points before.
static bool marks(File *f, ProbeFile *o, const Json *is, const Xf *stood, size_t base, size_t n) {
    static const char *const NAMES[] = {"_LENGTH", "_DENSITY", "_CLUMP", "_CURL", "_STIFF", "_UNDER", "_WIDE", "_LIE", "_ROOT", "_TIP"};
    for (size_t k = 0; k < sizeof NAMES / sizeof *NAMES; k++) {
        const Json *which = json_get(is, NAMES[k]);
        Floats x = {0};
        size_t each, at = 0;
        if (which->kind != JSON_NUMBER) continue;
        if (!numbers(f, which, 1, 4, &each, &x, NULL)) return false;
        if (x.n != n * each) return NO(f, "a surface has another count of %s than of points", NAMES[k]);
        while (at < o->marks.n && strcmp(AT(o->marks, at).name, NAMES[k])) at++;
        if (at == o->marks.n) PUSH(f->m, o->marks, ((ProbeMark){.name = NAMES[k], .each = each}));
        ProbeMark *to = &AT(o->marks, at);
        if (to->each != each) return NO(f, "%s has another count of numbers on one surface than on the next", NAMES[k]);
        while (to->has.n < base) { PUSH(f->m, to->has, 0); for (size_t c = 0; c < each; c++) PUSH(f->m, to->of, 0.f); }
        SIZED(f->m, to->has, base + n);
        SIZED(f->m, to->of, (base + n) * each);
        for (size_t i = 0; i < n; i++) {
            float *p = SPAN(to->of, (base + i) * each, each);
            copy(p, SPAN(x, i * each, each), each * sizeof *p);
            AT(to->has, base + i) = 1;
            if (strcmp(NAMES[k], "_LIE") || each != 3) continue;
            V3 w = {{0.f, 0.f, 0.f}};
            for (int r = 0; r < 3; r++) for (size_t c = 0; c < 3; c++) w.c[r] += (float)stood->m[r][c] * p[c];
            w = z_up(w);
            copy(p, w.c, sizeof w.c);
        }
    }
    return true;
}
/// Surfaces may share one list of points, of which each uses its own: from `base` on only those stay that a triangle of this one has. How many.
static size_t used_only(Mem *m, ProbeFile *o, size_t base, Tris *tris) {
    const size_t n = o->at.n - base;
    size_t left = 0;
    Ids now = {0};
    SIZED(m, now, n);
    FILL(now, UINT32_MAX);
    for (size_t t = 0; t < tris->n; t++) for (int k = 0; k < 3; k++) AT(now, tris->p[t].v[k] - base) = 0;
    for (size_t i = 0; i < n; i++) if (now.p[i] != UINT32_MAX) now.p[i] = (uint32_t)left++;
    if (left == n || !left) return n;
    for (size_t i = 0; i < n; i++) {
        const uint32_t to = now.p[i];
        if (to == UINT32_MAX) continue;
        AT(o->at, base + to) = AT(o->at, base + i); AT(o->way, base + to) = AT(o->way, base + i); AT(o->uv, base + to) = AT(o->uv, base + i);
        AT(o->tan, base + to) = AT(o->tan, base + i); AT(o->color, base + to) = AT(o->color, base + i);
    }
    o->at.n = o->way.n = o->uv.n = o->tan.n = o->color.n = base + left;
    for (size_t k = 0; k < o->marks.n; k++) {
        ProbeMark *w = &o->marks.p[k];
        if (w->has.n != base + n) continue;
        for (size_t i = 0; i < n; i++) if (now.p[i] != UINT32_MAX) {
            AT(w->has, base + now.p[i]) = AT(w->has, base + i);
            for (size_t c = 0; c < w->each; c++) AT(w->of, (base + now.p[i]) * w->each + c) = AT(w->of, (base + i) * w->each + c);
        }
        w->has.n = base + left;
        w->of.n = (base + left) * w->each;
    }
    for (size_t t = 0; t < tris->n; t++) for (int k = 0; k < 3; k++) tris->p[t].v[k] = (uint32_t)base + AT(now, tris->p[t].v[k] - base);
    return left;
}
static bool surface(File *f, ProbeFile *o, const Json *p, const Xf *stood, const Xfs *skin, const char *name, bool hull) {
    Mem *m = f->m;
    const Json *is = json_get(p, "attributes"), *more = json_get(p, "extensions"), *which = json_get(p, "indices");
    const uint64_t mode = json_u64_or(json_get(p, "mode"), 4), mat = json_u64_or(json_get(p, "material"), UINT64_MAX);
    Floats at = {0}, way = {0}, uv = {0}, color = {0}, joints = {0}, weights = {0}, tan = {0};
    Ids corner = {0};
    size_t each, shades = 0, base = o->at.n;
    if (mode < 4 || mode > 6) { o->lines++; return true; }
    if (json_get(more, "KHR_draco_mesh_compression")->kind == JSON_OBJECT) return NO(f, "its shape is packed with Draco, which is not read: export it without mesh compression");
    if (json_get(is, "POSITION")->kind != JSON_NUMBER) return NO(f, "a surface has no points");
    if (!numbers(f, json_get(is, "POSITION"), 3, 3, &each, &at, NULL)) return false;
    const size_t n = at.n / 3;
    if (!hull) {
        char set[24];
        snprintf(set, sizeof set, "TEXCOORD_%u", set_of(&o->mats, mat < o->mats.n ? (uint32_t)mat : PROBE_NONE));
        const Json *w = json_get(is, "NORMAL"), *t = json_get(is, set), *g = json_get(is, "TANGENT"), *c = json_get(is, "COLOR_0");
        if (w->kind == JSON_NUMBER && !numbers(f, w, 3, 3, &each, &way, NULL)) return false;
        if (t->kind == JSON_NUMBER && !numbers(f, t, 2, 2, &each, &uv, NULL)) return false;
        if (g->kind == JSON_NUMBER && !numbers(f, g, 4, 4, &each, &tan, NULL)) return false;
        if (c->kind == JSON_NUMBER && !numbers(f, c, 3, 4, &shades, &color, NULL)) return false;
        if (tan.n != n * 4) tan.n = 0;
        if (color.n != n * shades) color.n = 0;
        if ((way.n && way.n != n * 3) || (uv.n && uv.n != n * 2)) return NO(f, "a surface has another count of normals or UVs than of points");
    }
    if (skin->n) {
        if (!numbers(f, json_get(is, "JOINTS_0"), 4, 4, &each, &joints, NULL) || !numbers(f, json_get(is, "WEIGHTS_0"), 4, 4, &each, &weights, NULL)) return false;
        if (joints.n != n * 4 || weights.n != n * 4) return NO(f, "a surface has another count of weights than of points");
    }
    if (which->kind == JSON_NUMBER) { if (!numbers(f, which, 1, 1, &each, NULL, &corner)) return false; }
    else { SIZED(m, corner, n); for (size_t i = 0; i < n; i++) corner.p[i] = (uint32_t)i; }
    for (size_t i = 0; i < corner.n; i++) if (corner.p[i] >= n) return NO(f, "a triangle has a corner at a point that is not there");
    // Where it stands. Its normals go by the matrix turned inside out, which a mirroring one does right as well.
    Tris tris = {0};
    const size_t count = mode == 4 ? corner.n / 3 : corner.n > 2 ? corner.n - 2 : 0;
    if (count > MOST_TRIS || o->tris.n + count > MOST_TRIS) return NO(f, "it has more triangles than are read (8 million)");
    // Each copy of a mesh costs what the first does, and nothing in the file.
    if (o->tris.n + count > MOST_COPIED && (o->tris.n + count) / 2 > f->bytes) return NO(f, "its copies come to more triangles than are read of so small a file (two million): join what is far off, or leave some out");
    double turn[3][3];
    xf_ways(stood, turn);
    const bool mirrored = !skin->n && xf_size(stood) < 0.;
    Mesh hull_ = {0};
    V3s *points = hull ? &hull_.at : &o->at;
    const size_t first = points->n;
    SIZED(m, *points, first + n);
    if (!hull && !marks(f, o, is, stood, base, n)) return false;
    if (!hull) { SIZED(m, o->way, base + n); SIZED(m, o->uv, base + n); SIZED(m, o->tan, base + n); SIZED(m, o->color, base + n); }
    size_t nan_way = 0, nan_uv = 0;
    for (size_t i = 0; i < n; i++) {
        V3 x = three(&at, i), w = way.n ? three(&way, i) : v3(0.f, 0.f, 0.f);
        if (!isfinite(x.c[0]) || !isfinite(x.c[1]) || !isfinite(x.c[2])) {
            size_t many = 0;
            for (size_t k = i; k < n; k++) { const V3 q = three(&at, k); many += !isfinite(q.c[0] + q.c[1] + q.c[2]); }
            return NO(f, "%s: %zu of its %zu points stand at no number (NaN or infinite), the first is point %zu: mostly a length of 0 that was divided by. Leave them out, or give them a place", name, many, n, i);
        }
        nan_way += !isfinite(w.c[0] + w.c[1] + w.c[2]);
        nan_uv += uv.n && !isfinite(uv.p[i * 2] + uv.p[i * 2 + 1]);
        V3 t = {{0.f, 0.f, 0.f}};
        if (skin->n) {
            double sum = 0., p_[3] = {0., 0., 0.}, w_[3] = {0., 0., 0.}, t_[3] = {0., 0., 0.};
            for (size_t k = 0; k < 4; k++) {
                const double much = (double)weights.p[i * 4 + k];
                const size_t j = place((double)joints.p[i * 4 + k]);
                if (!(much > 0.)) continue;
                if (j >= skin->n) return NO(f, "a point hangs on a bone that its skin has not");
                const Xf *b = &skin->p[j];
                for (int r = 0; r < 3; r++) {
                    p_[r] += much * (b->m[r][0] * (double)x.c[0] + b->m[r][1] * (double)x.c[1] + b->m[r][2] * (double)x.c[2] + b->m[r][3]);
                    w_[r] += much * (b->m[r][0] * (double)w.c[0] + b->m[r][1] * (double)w.c[1] + b->m[r][2] * (double)w.c[2]);
                    for (size_t c = 0; c < 3 && tan.n; c++) t_[r] += much * b->m[r][c] * (double)tan.p[i * 4 + c];
                }
                sum += much;
            }
            if (sum > 0.) { x = v3((float)(p_[0] / sum), (float)(p_[1] / sum), (float)(p_[2] / sum)); w = v3((float)w_[0], (float)w_[1], (float)w_[2]); t = v3((float)t_[0], (float)t_[1], (float)t_[2]); }
        } else {
            x = xf_point(stood, x);
            const V3 b = w;
            for (int r = 0; r < 3; r++) w.c[r] = (float)(turn[r][0] * (double)b.c[0] + turn[r][1] * (double)b.c[1] + turn[r][2] * (double)b.c[2]);
        }
        for (int k = 0; k < 3; k++) if (!(fabsf(x.c[k]) < 1e9f)) return NO(f, "%s: a point is nowhere near (a node's size or place is no sound number)", name);
        points->p[first + i] = z_up(x);
        if (hull) continue;
        w = unit(w);
        o->way.p[base + i] = isfinite(w.c[0] + w.c[1] + w.c[2]) ? z_up(w) : v3(0.f, 0.f, 0.f);
        if (tan.n) for (int r = 0; r < 3; r++) for (size_t k = 0; k < 3 && !skin->n; k++) t.c[r] += (float)stood->m[r][k] * tan.p[i * 4 + k];
        t = unit(t);
        o->tan.p[base + i] = isfinite(t.c[0] + t.c[1] + t.c[2]) ? z_up(mul(t, (tan.n && tan.p[i * 4 + 3] < 0.f) != (!skin->n && xf_size(stood) < 0.) ? 2.f : 1.f)) : v3(0.f, 0.f, 0.f);
        Rgba *shade = &o->color.p[base + i];
        for (size_t k = 0; k < 4; k++) { const float v = color.n && k < shades ? color.p[i * shades + k] : 1.f; shade->c[k] = v > 0.f ? v < 1.f ? (uint8_t)(v * 255.f + .5f) : 255 : 0; }
        o->uv.p[base + i] = uv.n ? (V2){{uv.p[i * 2], uv.p[i * 2 + 1]}} : (V2){{0.f, 0.f}};
    }
    for (size_t t = 0; t < count; t++) {
        uint32_t c[3];
        for (size_t k = 0; k < 3; k++) c[k] = AT(corner, mode == 4 ? t * 3 + k : mode == 6 ? (k ? t + k : 0) : t + k) + (uint32_t)first;
        if ((mode == 5 && t % 2) != mirrored) { const uint32_t was = c[1]; c[1] = c[2]; c[2] = was; }
        PUSH(m, tris, ((Tri){{c[0], c[1], c[2]}}));
    }
    if (hull) { hull_ = mesh_of_tris(m, hull_.at, tris); PUSH(m, o->hulls, hull_); return true; }
    const size_t from = o->tris.n;
    if (!count) return true;
    const size_t mine = used_only(m, o, base, &tris);
    for (size_t t = 0; t < count; t++) { PUSH(m, o->tris, tris.p[t]); PUSH(m, o->part, (uint32_t)o->parts.n); }
    PUSH(m, o->parts, ((ProbePart){name, mat < o->mats.n ? (uint32_t)mat : PROBE_NONE, from, o->tris.n, way.n > 0, uv.n > 0, json_get(is, "COLOR_0")->kind == JSON_NUMBER, tan.n > 0, mine, nan_way, nan_uv}));
    return true;
}

// ---- its materials and pictures
static void texture(File *f, ProbeFile *to, const Json *t, ProbeTex *o) {
    uint64_t which, image;
    *o = (ProbeTex){.image = PROBE_NONE, .size = {1., 1.}};
    if (!json_u64(json_get(t, "index"), &which)) return;
    const Json *x = json_at(json_get(&f->doc, "textures"), which), *more = json_get(x, "extensions"), *laid = deep(t, "extensions", "KHR_texture_transform");
    if (!json_u64(deep(more, "EXT_texture_webp", "source"), &image) && !json_u64(json_get(x, "source"), &image) && !json_u64(deep(more, "KHR_texture_basisu", "source"), &image)) image = UINT64_MAX;
    // One that names a picture the file has not is no material without one.
    if (image >= many(json_get(&f->doc, "images"))) { image = to->images.n; PUSH(f->m, to->images, ((ProbeImage){.why = "it names one that the file does not have"})); }
    o->image = (uint32_t)image;
    o->set = (unsigned)json_u64_or(json_get(laid, "texCoord"), json_u64_or(json_get(t, "texCoord"), 0)) % 1000u;
    for (size_t k = 0; k < 2; k++) { o->by[k] = real(json_at(json_get(laid, "offset"), k), 0.); o->size[k] = real(json_at(json_get(laid, "scale"), k), 1.); }
    o->turn = real(json_get(laid, "rotation"), 0.);
}
static void materials(File *f, ProbeFile *o) {
    const Json *l = json_get(&f->doc, "materials"), *pictures = json_get(&f->doc, "images");
    for (size_t i = 0; i < many(pictures); i++) {
        uint64_t v;
        ProbeImage x = {0};
        if (!json_u64(json_get(json_at(pictures, i), "bufferView"), &v)) {
            const Json *at = json_get(json_at(pictures, i), "uri");
            x.why = at->kind == JSON_TEXT && at->n < 200 && (at->n < 5 || memcmp(at->text, "data:", 5)) ? jot_fmt(f->m, "%.*s, which it names, is not beside it", (int)at->n, at->text) : "it is not in the file";
        }
        else if (!view_of(f, v, &x.p, &x.n, NULL)) { x = (ProbeImage){.why = f->why}; f->why = NULL; }
        PUSH(f->m, o->images, x);
    }
    for (size_t i = 0; i < many(l); i++) {
        const Json *j = json_at(l, i), *b = json_get(j, "pbrMetallicRoughness"), *c = json_get(b, "baseColorFactor"), *mode = json_get(j, "alphaMode"), *name = json_get(j, "name");
        ProbeMat x = {.name = name->kind == JSON_TEXT && name->n ? word(f, name) : jot_fmt(f->m, "material %zu", i), .metal = (float)real(json_get(b, "metallicFactor"), 1.), .rough = (float)real(json_get(b, "roughnessFactor"), 1.),
            .bump = (float)real(deep(j, "normalTexture", "scale"), 1.), .cut = json_is(mode, "MASK"), .both = json_get(j, "doubleSided")->kind == JSON_TRUE,
            .unlit = deep(j, "extensions", "KHR_materials_unlit")->kind != JSON_NULL, .plain_said = json_get(b, "metallicFactor")->kind != JSON_NULL || json_get(b, "roughnessFactor")->kind != JSON_NULL};
        static const char *const OVER[] = {"KHR_materials_clearcoat", "KHR_materials_sheen", "KHR_materials_iridescence", "KHR_materials_transmission", "KHR_materials_diffuse_transmission"};
        for (size_t k = 0; k < sizeof OVER / sizeof *OVER; k++) x.layered = x.layered || deep(j, "extensions", OVER[k])->kind != JSON_NULL;
        for (size_t k = 0; k < 4; k++) x.color[k] = (float)real(json_at(c, k), 1.);
        for (size_t k = 0; k < 3; k++) x.glows = x.glows || real(json_at(json_get(j, "emissiveFactor"), k), 0.) > .05;
        x.clear = json_is(mode, "BLEND") || real(json_get(deep(j, "extensions", "KHR_materials_transmission"), "transmissionFactor"), 0.) > .5;
        const Json *g = json_get(j, "emissiveFactor"), *more = json_get(j, "extensions");
        const float strong = (float)real(json_get(json_get(more, "KHR_materials_emissive_strength"), "emissiveStrength"), 1.);
        for (size_t k = 0; k < 3; k++) x.glow[k] = (float)real(json_at(g, k), 0.) * strong;
        x.blend = json_is(mode, "BLEND");
        x.bare_light = json_get(more, "KHR_materials_unlit")->kind == JSON_OBJECT;
        x.metal_said = json_get(b, "metallicFactor")->kind == JSON_NUMBER || json_get(b, "roughnessFactor")->kind == JSON_NUMBER || json_get(b, "metallicRoughnessTexture")->kind == JSON_OBJECT || json_get(more, "KHR_materials_pbrSpecularGlossiness")->kind == JSON_OBJECT;
        texture(f, o, json_get(b, "baseColorTexture"), &x.tex[PROBE_COLOR]);
        texture(f, o, json_get(b, "metallicRoughnessTexture"), &x.tex[PROBE_ROUGH]);
        texture(f, o, json_get(j, "normalTexture"), &x.tex[PROBE_NORMAL]);
        texture(f, o, json_get(j, "occlusionTexture"), &x.tex[PROBE_DARK]);
        texture(f, o, json_get(j, "emissiveTexture"), &x.tex[PROBE_GLOW]);
        PUSH(f->m, o->mats, x);
    }
}

// ---- what is seen from far off only
static bool far_mesh(File *f, ProbeFile *o, const Stoods *all, const Ids *where, uint64_t node, const Xf *at, uint32_t of) {
    const Json *is = json_at(f->nodes, node), *l;
    uint64_t which, skin;
    if (!json_u64(json_get(is, "mesh"), &which) || which >= many(f->meshes)) return true;
    l = json_get(json_at(f->meshes, which), "primitives");
    const char *name = word(f, json_get(is, "name"));
    Xfs bones = {0};
    if (json_u64(json_get(is, "skin"), &skin) && !skin_of(f, skin, all, where, &bones)) return false;
    // Its triangles alone, as a hull's: nobody looks at its pictures.
    ProbeFile its = {.mats = o->mats};
    for (size_t i = 0; i < many(l); i++) if (!surface(f, &its, json_at(l, i), at, &bones, "", true)) return false;
    for (size_t i = 0; i < its.hulls.n; i++) PUSH(f->m, o->fars, ((ProbeFar){name ? name : "a far version", of, its.hulls.p[i]}));
    return true;
}
/// Those a node names (MSFT_lod): they stand where it does, outside the scene.
static bool fars(File *f, ProbeFile *o, const Stoods *all, const Ids *where, size_t k) {
    const uint32_t node = all->p[k].node;
    const Json *ids = json_get(deep(json_at(f->nodes, node), "extensions", "MSFT_lod"), "ids");
    if (!many(ids)) return true;
    Xf above = xf_none();
    for (size_t i = 0; i < all->n; i++) {
        const Json *kids = json_get(json_at(f->nodes, all->p[i].node), "children");
        for (size_t c = 0; c < many(kids); c++) if (json_u64_or(json_at(kids, c), UINT64_MAX) == node) above = all->p[i].at;
    }
    for (size_t i = 0; i < many(ids) && i < 8; i++) {
        const uint64_t n = json_u64_or(json_at(ids, i), UINT64_MAX);
        if (n >= many(f->nodes) || AT(*where, n) != PROBE_NONE) continue;
        const Xf own = node_xf(json_at(f->nodes, n)), at = xf_after(&above, &own);
        if (!far_mesh(f, o, all, where, n, &at, node)) return false;
    }
    return true;
}
/// Whether a node of the scene is one by its name, `Lid_LOD1` beside `Lid` or `Lid_LOD0`: then it is put with those, and is none of the parts.
static bool far_beside(File *f, ProbeFile *o, const Stoods *all, const Ids *where, size_t k) {
    const char *name = word(f, json_get(json_at(f->nodes, all->p[k].node), "name"));
    size_t stem;
    if (!name || !far_named(name, &stem) || all->n > 20000) return false;
    for (size_t i = 0; i < all->n; i++) {
        const Json *node = json_at(f->nodes, all->p[i].node), *is = json_get(node, "name");
        if (is->kind != JSON_TEXT || is->n < stem || memcmp(is->text, name, stem) || json_get(node, "mesh")->kind != JSON_NUMBER) continue;
        if (is->n != stem && !(is->n == stem + 5 && is->text[stem + 4] == '0')) continue;
        const char *was = f->why;
        if (far_mesh(f, o, all, where, all->p[k].node, &all->p[k].at, all->p[i].node)) return true;
        f->why = was;
        return false;
    }
    return false;
}

static uint32_t u32_at(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static bool read(File *f, const uint8_t *b, size_t n, ProbeFile *o) {
    Mem *m = f->m;
    JsonWrong w;
    size_t text = 0;
    if (n < 20 || memcmp(b, "glTF", 4)) return NO(f, "it is no .glb");
    if (u32_at(b + 4) != 2) return NO(f, "it is glTF %u; 2 is read", u32_at(b + 4));
    f->bin = b;
    for (size_t at = 12; n - at >= 8;) {
        const uint32_t many_ = u32_at(b + at), kind = u32_at(b + at + 4);
        if (many_ > n - at - 8) return NO(f, "it is cut short");
        if (kind == 0x4E4F534A && !text) { text = many_; if (!json_read(m, b + at + 8, many_, &f->doc, &w)) {
                // Python writes it so unasked.
                static const char *const NONE[] = {"NaN", "Infinity"};
                for (size_t k = 0; k < 2; k++) for (size_t i = 0, l = strlen(NONE[k]); i + l < many_ && l; i++) if (!memcmp(b + at + 8 + i, NONE[k], l) && b[at + 7 + i] != '"') return NO(f, "its JSON has %s in it, which no reader takes for a number: often the min and max of points one of which is none. Mend those points", NONE[k]);
                return NO(f, "its JSON is broken: %s", w.why);
            } }
        if (kind == 0x004E4942 && !f->n) { f->bin = b + at + 8; f->n = many_; }
        const size_t on = 8 + (((size_t)many_ + 3) & ~(size_t)3);
        if (on > n - at) break;
        at += on;
    }
    if (!text) return NO(f, "it has no JSON in it");
    f->accessors = json_get(&f->doc, "accessors");
    f->views = json_get(&f->doc, "bufferViews");
    f->nodes = json_get(&f->doc, "nodes");
    f->meshes = json_get(&f->doc, "meshes");
    for (size_t i = 0; i < many(f->views); i++) if (json_get(json_get(json_at(f->views, i), "extensions"), "EXT_meshopt_compression")->kind == JSON_OBJECT) return NO(f, "its shape is packed with meshopt, which is not read: export it without mesh compression");
    const char *by = word(f, deep(&f->doc, "asset", "generator"));
    o->ours = by && begins(by, "relay-art");
    const Json *left = json_get(deep(&f->doc, "asset", "extras"), "relay_left");
    for (size_t i = 0; i < many(left); i++) { const char *t = word(f, json_at(left, i)); if (t) PUSH(m, o->left, t); }
    o->clips = many(json_get(&f->doc, "animations"));
    for (size_t i = 0; i < many(json_get(&f->doc, "skins")); i++) o->bones += many(json_get(json_at(json_get(&f->doc, "skins"), i), "joints"));
    materials(f, o);
    Stoods all = {0};
    Ids where = {0};
    if (!stand(f, &all, &where)) return false;
    o->nodes = all.n;
    for (size_t k = 0; k < all.n; k++) if (!fars(f, o, &all, &where, k)) return false;
    for (size_t k = 0; k < all.n; k++) {
        const char *is = word(f, json_get(json_at(f->nodes, all.p[k].node), "name"));
        PUSH(m, o->stands, ((ProbeNode){is ? is : jot_fmt(m, "node %u", all.p[k].node), PROBE_NONE, z_up(xf_point(&all.p[k].at, v3(0.f, 0.f, 0.f)))}));
    }
    for (size_t k = 0; k < all.n; k++) {
        const Json *kids = json_get(json_at(f->nodes, all.p[k].node), "children");
        for (size_t i = 0; i < many(kids); i++) AT(o->stands, AT(where, json_u64_or(json_at(kids, i), 0))).up = (uint32_t)k;
    }
    for (size_t k = 0; k < all.n; k++) {
        const Json *node = json_at(f->nodes, all.p[k].node);
        uint64_t which, skin;
        if (!json_u64(json_get(node, "mesh"), &which) || far_beside(f, o, &all, &where, k)) continue;
        const Json *mesh = json_at(f->meshes, which), *l = json_get(mesh, "primitives");
        if (which >= many(f->meshes)) return NO(f, "a node names a mesh that is not there");
        const char *name = word(f, json_get(node, "name"));
        if (!name) name = word(f, json_get(mesh, "name"));
        if (!name) name = jot_fmt(m, "node %u", all.p[k].node);
        const bool hull = begins(name, "UCX_") || begins(name, "UBX_") || begins(name, "USP_") || begins(name, "UCP_");
        if (!hull && !o->name) o->name = word(f, json_get(mesh, "name"));
        Xfs bones = {0};
        if (json_u64(json_get(node, "skin"), &skin) && !skin_of(f, skin, &all, &where, &bones)) return false;
        for (size_t i = 0; i < many(l); i++) {
            const uint64_t mat = json_u64_or(json_get(json_at(l, i), "material"), UINT64_MAX);
            if (!surface(f, o, json_at(l, i), &all.p[k].at, &bones, many(l) > 1 ? mat < o->mats.n ? jot_fmt(m, "%s/%s", name, o->mats.p[mat].name) : jot_fmt(m, "%s/%zu", name, i) : name, hull)) return false;
            while (o->node.n < o->parts.n) PUSH(m, o->node, (uint32_t)k);
        }
    }
    // Of one node each part goes by its stuff alone.
    size_t cut = 0;
    for (size_t i = 0; i < o->parts.n; i++) {
        const char *is = o->parts.p[i].name, *at = strrchr(is, '/');
        const size_t k = at ? (size_t)(at - is) + 1 : 0;
        if (!i) cut = k;
        if (k != cut || strncmp(is, o->parts.p[0].name, cut) || !is[cut]) { cut = 0; break; }
    }
    for (size_t i = 0; i < o->parts.n; i++) o->parts.p[i].name += cut;
    return o->tris.n ? true : NO(f, o->lines ? "it has only points and lines, no triangles" : "there is no mesh in its scene");
}
const char *probe_read(Mem *m, const uint8_t *file, size_t n, ProbeFile *out) {
    File f = {.m = m, .left = 100000000, .bytes = n};
    *out = (ProbeFile){0};
    if (n > MOST_BYTES) return "it is larger than 1 GB";
    return read(&f, file, n, out) ? NULL : f.why;
}
