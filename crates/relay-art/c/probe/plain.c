// A .glb said plainly: see pack.h. The six readers of this tool (check, view, a figure's, a recipe's, a review's, the one by `file/glb.h`) each know a part of what
// glTF allows. What only some of them know is written out here before any of them sees the file: so all of them see the same thing, and a kind of file
// that turns up next is mended in one place.
//
// What is new is put behind the file's own numbers; what nothing names any more stays where it was, unread.
#include <limits.h>
#include <math.h>
#include "base/vec.h"
#include "probe/pack.h"
#include "probe/unpack.h"

enum { MOST_NEW = 100000, MOST_BYTES = 1 << 30 };
typedef struct {
    Mem *m;
    Tree *doc, *accessors, *views, *nodes, *meshes;
    Mem *work;                  // gone after each step
    Bytes bin;                  // the file's own numbers, and behind them what is new
    bool mine;                  // `bin` is a copy, which can grow
    size_t own, most;           // how much of it is the file's; how large it may become
    bool changed, bare;
    const char *why;
    Flags known;                // of each accessor: it is numbers of the kind that is wanted already
    Flags seen;                 // of each node: it is in the scene, and seen
    Ids worn;                   // of each mesh: how many nodes show it
    Trees left;                 // what could not be said, for whoever asks
} Plain;
#define NO(f, ...) ((f)->why = jot_fmt((f)->m, __VA_ARGS__), false)

/// What a step worked with goes.
static void done(Plain *f) { mem_close(f->work); mem_open(f->work); }
static size_t many(const Tree *t) { return t && t->kind == JSON_LIST ? t->n : 0; }
static Tree *nth(const Tree *t, uint64_t i) { return i < many(t) ? t->p[i].is : NULL; }
static Tree *in(Tree *t, const char *key) { return t && t->kind == JSON_OBJECT ? jot_there(t, key) : NULL; }
static uint64_t whole_or(const Tree *t, uint64_t other) { uint64_t x; return t && jot_u64(t, &x) ? x : other; }
static double real_or(const Tree *t, double other) { double x; return t && jot_f64(t, &x) ? x : other; }
static Tree *more_of(Tree *t, const char *what) { return in(in(t, "extensions"), what); }
/// Without this extension; one that has no more of them has no word of them either.
static void without(Tree *t, const char *what) { Tree *x = in(t, "extensions"); if (!x || x->kind != JSON_OBJECT) return; jot_drop(x, what); if (!x->n) jot_drop(t, "extensions"); }
static const char *called(Plain *f, const Tree *t, const char *other) { Text w; return t && jot_word(jot_get(t, "name"), &w) && w.n ? jot_word_of(f->m, w) : other; }

// ---- numbers
/// Where what is new begins. The file's own bytes are copied when the first of it comes, not before.
static size_t behind(Plain *f) {
    if (!f->mine) { Bytes b = {0}; bytes_put(f->m, &b, f->bin.p, f->bin.n); f->bin = b; f->mine = true; }
    while (f->bin.n % 4) PUSH(f->m, f->bin, 0);
    f->changed = true;
    return f->bin.n;
}
static uint32_t added(Plain *f, const void *p, size_t n) {
    behind(f);
    Tree *v = jot_object(f->m);
    jot_set(f->m, v, "buffer", jot_whole(f->m, 0));
    jot_set(f->m, v, "byteOffset", jot_whole(f->m, (int64_t)f->bin.n));
    jot_set(f->m, v, "byteLength", jot_whole(f->m, (int64_t)n));
    bytes_put(f->m, &f->bin, p, n);
    jot_push(f->m, f->views, v);
    return (uint32_t)f->views->n - 1;
}
/// Room for `n` more numbers of four bytes: refused where a small file asks for more than there is.
static bool room(Plain *f, uint64_t n) { return (n <= (f->most - f->bin.n) / 4 && f->bin.n <= f->most) || NO(f, "written out it would be larger than 1 GB, or a thousand times what it is"); }
static size_t each_of(const Tree *a) {
    static const struct { const char *is; size_t n; } KIND[] = {{"SCALAR", 1}, {"VEC2", 2}, {"VEC3", 3}, {"VEC4", 4}, {"MAT4", 16}};
    for (size_t k = 0; k < 5; k++) if (jot_is(jot_get(a, "type"), SPOT(KIND, k).is)) return SPOT(KIND, k).n;
    return 0;
}
static size_t wide_of(uint64_t kind) { return kind == 5120 || kind == 5121 ? 1 : kind == 5122 || kind == 5123 ? 2 : kind == 5125 || kind == 5126 ? 4 : 0; }
/// Where the numbers of a view are; NULL: they are not all in the file.
static const uint8_t *held(const Plain *f, uint64_t view, uint64_t off, size_t each, size_t count, bool tight, size_t *stride) {
    const Tree *v = nth(f->views, view);
    if (!v) return NULL;
    const uint64_t from = whole_or(jot_get(v, "byteOffset"), 0), n = whole_or(jot_get(v, "byteLength"), 0), apart = whole_or(jot_get(v, "byteStride"), 0);
    if (whole_or(jot_get(v, "buffer"), 0) || from > f->bin.n || n > f->bin.n - from || off > n || apart > 4096) return NULL;
    *stride = tight || !apart ? each : apart;
    if (count && (each > n - off || (count - 1) > (n - off - each) / *stride)) return NULL;
    return f->bin.p + from + off;
}
static double number(const uint8_t *b, uint64_t kind, bool norm) {
    uint16_t two;
    uint32_t four;
    float x;
    switch (kind) {
        case 5120: return norm ? most((double)(int8_t)b[0] / 127., -1.) : (double)(int8_t)b[0];
        case 5121: return norm ? (double)b[0] / 255. : (double)b[0];
        case 5122: memcpy(&two, b, 2); return norm ? most((double)(int16_t)two / 32767., -1.) : (double)(int16_t)two;
        case 5123: memcpy(&two, b, 2); return norm ? (double)two / 65535. : (double)two;
        case 5125: memcpy(&four, b, 4); return (double)four;
        default: memcpy(&x, b, 4); return (double)x;
    }
}
/// All numbers of an accessor, those it changes (sparse) changed.
typedef struct { Reals of; size_t each, count; } Numbers;
static bool numbers(Plain *f, uint64_t which, Numbers *o) {
    const Tree *a = nth(f->accessors, which), *few = a ? jot_get(a, "sparse") : NULL;
    *o = (Numbers){0};
    if (!a) return NO(f, "it names numbers that are not there");
    const uint64_t count = whole_or(jot_get(a, "count"), 0), kind = whole_or(jot_get(a, "componentType"), 0);
    const size_t each = each_of(a), wide_ = wide_of(kind);
    const bool norm = jot_yes(jot_get(a, "normalized"));
    uint64_t view;
    size_t stride;
    if (!each) return NO(f, "a point has numbers of the wrong count");
    if (!wide_) return NO(f, "it has numbers of a kind that there is not (%llu)", (unsigned long long)kind);
    if (count > MOST_BYTES || !room(f, count * each)) return f->why ? false : NO(f, "it has more numbers than are read");
    *o = (Numbers){.each = each, .count = count};
    if (jot_u64(jot_get(a, "bufferView"), &view)) {
        const uint8_t *p = held(f, view, whole_or(jot_get(a, "byteOffset"), 0), each * wide_, count, false, &stride);
        if (!p) return NO(f, "it is cut short");
        SIZED(f->work, o->of, count * each);
        for (size_t i = 0; i < count; i++) for (size_t k = 0; k < each; k++) o->of.p[i * each + k] = number(p + i * stride + k * wide_, kind, norm);
    } else { SIZED(f->work, o->of, count * each); FILL(o->of, 0.); }
    if (!few || few->kind != JSON_OBJECT) return true;
    const Tree *at = jot_get(few, "indices"), *by = jot_get(few, "values");
    const uint64_t n = whole_or(jot_get(few, "count"), 0), how = whole_or(jot_get(at, "componentType"), 0);
    const size_t w = wide_of(how);
    size_t sa, sb;
    if (n > count) return NO(f, "it changes more numbers than there are");
    if (!w || how == 5126) return NO(f, "it has numbers of a kind that there is not (%llu)", (unsigned long long)how);
    const uint8_t *a_ = held(f, whole_or(jot_get(at, "bufferView"), UINT64_MAX), whole_or(jot_get(at, "byteOffset"), 0), w, n, true, &sa), *b_ = held(f, whole_or(jot_get(by, "bufferView"), UINT64_MAX), whole_or(jot_get(by, "byteOffset"), 0), each * wide_, n, true, &sb);
    if (!a_ || !b_) return NO(f, "it is cut short");
    for (size_t i = 0; i < n; i++) {
        const double x = number(a_ + i * sa, how, false);
        if (!(x >= 0. && x < (double)count)) return NO(f, "it changes a number that is not there");
        for (size_t k = 0; k < each; k++) AT(o->of, (size_t)x * each + k) = number(b_ + i * sb + k * wide_, kind, norm);
    }
    return true;
}
/// The accessor says these numbers from now on, as floats, or as whole ones of four bytes.
static bool said(Plain *f, Tree *a, const Numbers *n, bool whole_) {
    Bytes b = {0};
    double lo[16], hi[16];
    if (!room(f, n->of.n)) return false;
    for (size_t k = 0; k < 16; k++) { lo[k] = INFINITY; hi[k] = -INFINITY; }
    uint8_t *to = bytes_more(f->work, &b, n->of.n * 4);
    for (size_t i = 0; i < n->of.n; i++) {
        const float x = (float)n->of.p[i];
        const uint32_t y = !whole_ ? 0 : n->of.p[i] >= 4294967295. ? UINT32_MAX : n->of.p[i] > 0. ? (uint32_t)n->of.p[i] : 0;
        if (whole_) memcpy(to + i * 4, &y, 4); else memcpy(to + i * 4, &x, 4);
        lo[i % n->each] = least(lo[i % n->each], (double)x);
        hi[i % n->each] = most(hi[i % n->each], (double)x);
    }
    jot_set(f->m, a, "bufferView", jot_whole(f->m, added(f, b.p, b.n)));
    jot_set(f->m, a, "byteOffset", jot_whole(f->m, 0));
    jot_set(f->m, a, "componentType", jot_whole(f->m, whole_ ? 5125 : 5126));
    jot_drop(a, "normalized");
    jot_drop(a, "sparse");
    for (int s = 0; s < 2 && n->count; s++) {
        Tree *l = jot_list(f->m);
        if (jot_none(jot_get(a, s ? "max" : "min"))) continue;
        for (size_t k = 0; k < n->each; k++) jot_push(f->m, l, jot_real(f->m, s ? hi[k] : lo[k]));
        jot_set(f->m, a, s ? "max" : "min", l);
    }
    return true;
}
/// `real`: whole numbers are not wanted there, though they are allowed.
static bool plainly(Plain *f, uint64_t which, bool real) {
    Tree *a = nth(f->accessors, which);
    // One that is not there is told of by whoever looks for it.
    if (!a || a->kind != JSON_OBJECT || which >= f->known.n || f->known.p[which]) return true;
    const uint64_t kind = whole_or(jot_get(a, "componentType"), 0);
    const bool few = jot_get(a, "sparse")->kind == JSON_OBJECT;
    f->known.p[which] = 1;
    if (!few && (!real || kind == 5126)) return true;
    Numbers n;
    // Whole ones that are changed stay whole; what stands for 0 to 1 is a float then.
    const bool good = numbers(f, which, &n) && said(f, a, &n, !real && kind != 5126 && !jot_yes(jot_get(a, "normalized")));
    done(f);
    return good;
}
static uint64_t new_accessor(Plain *f, const char *type, const Numbers *n, bool whole_) {
    Tree *a = jot_object(f->m);
    jot_set(f->m, a, "type", jot_words(f->m, jot_t(type)));
    jot_set(f->m, a, "count", jot_whole(f->m, (int64_t)n->count));
    if (!strcmp(type, "VEC3")) { jot_set(f->m, a, "min", jot_list(f->m)); jot_set(f->m, a, "max", jot_list(f->m)); }
    if (!said(f, a, n, whole_)) return UINT64_MAX;
    jot_push(f->m, f->accessors, a);
    PUSH(f->m, f->known, 1);
    return f->accessors->n - 1;
}

// ---- what is packed
static bool unpacked(Plain *f) {
    static const char *const WAYS[] = {"EXT_meshopt_compression", "KHR_meshopt_compression"};
    for (size_t i = 0; i < many(f->views); i++) {
        Tree *v = f->views->p[i].is;
        for (int k = 0; k < 2; k++) {
            const Tree *x = more_of(v, SPOT(WAYS, k));
            if (!x) continue;
            const uint64_t from = whole_or(jot_get(x, "byteOffset"), 0), n = whole_or(jot_get(x, "byteLength"), 0), count = whole_or(jot_get(x, "count"), 0), each = whole_or(jot_get(x, "byteStride"), 0);
            Text mode = {"", 0}, filter = {"NONE", 4};
            jot_word(jot_get(x, "mode"), &mode);
            jot_word(jot_get(x, "filter"), &filter);
            if (whole_or(jot_get(x, "buffer"), 0) || from > f->own || n > f->own - from) return NO(f, "it is cut short");
            if (count > MOST_BYTES || each > 256 || !room(f, count * each / 4)) return f->why ? false : NO(f, "its packed numbers have a width they cannot have");
            Bytes b = {0};
            const char *why = probe_unpack(f->work, f->bin.p + from, n, jot_word_of(f->m, mode), jot_word_of(f->m, filter), count, each, &b);
            if (why) return NO(f, "its shape is packed with meshopt: %s", why);
            jot_set(f->m, v, "buffer", jot_whole(f->m, 0));
            jot_set(f->m, v, "byteOffset", jot_whole(f->m, (int64_t)behind(f)));
            jot_set(f->m, v, "byteLength", jot_whole(f->m, (int64_t)b.n));
            bytes_put(f->m, &f->bin, b.p, b.n);
            without(v, SPOT(WAYS, k));
            done(f);
        }
    }
    return true;
}

// ---- the scene
/// Which nodes are in it; one that is not, or is not seen, shows nothing.
static bool scene(Plain *f) {
    const Tree *scenes = jot_get(f->doc, "scenes"), *top = jot_get(jot_at(scenes, whole_or(jot_get(f->doc, "scene"), 0)), "nodes");
    const size_t n = many(f->nodes);
    Flags under = {0};
    Ids order = {0};
    Flags hidden = {0};
    SIZED(f->m, f->seen, n); FILL(f->seen, 0);
    SIZED(f->m, under, n); FILL(under, 0);
    SIZED(f->m, hidden, n); FILL(hidden, 0);
    SIZED(f->m, f->worn, many(f->meshes)); FILL(f->worn, 0);
    for (size_t i = 0; i < n; i++) { const Tree *kids = jot_get(f->nodes->p[i].is, "children"); for (size_t k = 0; k < many(kids); k++) { const uint64_t c = whole_or(kids->p[k].is, UINT64_MAX); if (c < n) under.p[c] = 1; } }
    if (many(scenes)) for (size_t k = 0; k < many(top); k++) { const uint64_t c = whole_or(top->p[k].is, UINT64_MAX); if (c < n) PUSH(f->m, order, (uint32_t)c); }
    if (!many(scenes)) for (size_t i = 0; i < n; i++) if (!under.p[i]) PUSH(f->m, order, (uint32_t)i);
    for (size_t k = 0; k < order.n; k++) {
        const uint32_t i = order.p[k];
        Tree *is = f->nodes->p[i].is;
        const Tree *kids = jot_get(is, "children"), *seen = more_of(is, "KHR_node_visibility");
        if (f->seen.p[i]) return NO(f, "a node hangs in two places, or its nodes hang in a ring");
        f->seen.p[i] = 1;
        if (seen && jot_no(jot_get(seen, "visible"))) hidden.p[i] = 1;
        for (size_t c = 0; c < many(kids); c++) { const uint64_t x = whole_or(kids->p[c].is, UINT64_MAX); if (x < n) { PUSH(f->m, order, (uint32_t)x); hidden.p[x] |= hidden.p[i]; } }
    }
    // A version for far off hangs in no scene, and is looked at all the same.
    Flags far = {0};
    SIZED(f->m, far, n); FILL(far, 0);
    for (size_t i = 0; i < n; i++) { const Tree *ids = more_of(f->nodes->p[i].is, "MSFT_lod"); if (ids) ids = jot_get(ids, "ids"); for (size_t k = 0; f->seen.p[i] && k < many(ids); k++) { const uint64_t x = whole_or(ids->p[k].is, UINT64_MAX); if (x < n) far.p[x] = 1; } }
    for (size_t i = 0; i < n; i++) {
        Tree *is = f->nodes->p[i].is;
        const uint64_t mesh = whole_or(jot_get(is, "mesh"), UINT64_MAX);
        if (mesh == UINT64_MAX) continue;
        if (far.p[i] && !f->seen.p[i]) { if (mesh < f->worn.n) f->worn.p[mesh]++; continue; }
        if (f->seen.p[i] && !hidden.p[i]) { if (mesh < f->worn.n) f->worn.p[mesh]++; continue; }
        jot_drop(is, "mesh");
        jot_drop(is, "skin");
        jot_drop(is, "weights");
        f->changed = true;
    }
    return true;
}
/// Copies that one node stands for (EXT_mesh_gpu_instancing) become nodes under it.
static bool copies(Plain *f) {
    static const char *const SAID[] = {"TRANSLATION", "ROTATION", "SCALE"}, *const KEY[] = {"translation", "rotation", "scale"};
    const size_t n = many(f->nodes);
    size_t left = MOST_NEW;
    for (size_t i = 0; i < n; i++) {
        Tree *is = f->nodes->p[i].is;
        const Tree *x = more_of(is, "EXT_mesh_gpu_instancing"), *at = x ? jot_get(x, "attributes") : NULL;
        if (!x) continue;
        const uint64_t mesh = whole_or(jot_get(is, "mesh"), UINT64_MAX);
        if (mesh < f->worn.n && at->kind == JSON_OBJECT) {
            Numbers l[3] = {0};
            size_t count = SIZE_MAX;
            uint64_t which;
            for (int k = 0; k < 3; k++) {
                if (!jot_u64(jot_get(at, SPOT(SAID, k)), &which)) continue;
                if (!numbers(f, which, &l[k])) return false;
                if (l[k].each != (k == 1 ? 4 : 3)) return NO(f, "a point has numbers of the wrong count");
                count = l[k].count < count ? l[k].count : count;
            }
            if (count != SIZE_MAX) {
                if (count > left) return NO(f, "it has more copies than are read (100,000)");
                left -= count;
                Tree *kids = jot_get(is, "children")->kind == JSON_LIST ? jot_there(is, "children") : jot_list(f->m);
                const Tree *name = jot_get(is, "name");
                for (size_t c = 0; c < count; c++) {
                    Tree *one = jot_object(f->m);
                    if (!jot_none(name)) jot_set(f->m, one, "name", jot_copy(f->m, name));
                    jot_set(f->m, one, "mesh", jot_whole(f->m, (int64_t)mesh));
                    for (int k = 0; k < 3; k++) {
                        if (!l[k].each) continue;
                        Tree *v = jot_list(f->m);
                        for (size_t j = 0; j < l[k].each; j++) jot_push(f->m, v, jot_real(f->m, AT(l[k].of, c * l[k].each + j)));
                        jot_set(f->m, one, SPOT(KEY, k), v);
                    }
                    jot_push(f->m, kids, jot_whole(f->m, (int64_t)f->nodes->n));
                    jot_push(f->m, f->nodes, one);
                    PUSH(f->m, f->seen, 1);
                }
                jot_set(f->m, is, "children", kids);
                jot_drop(is, "mesh");
                f->worn.p[mesh] += (uint32_t)count;
                f->worn.p[mesh]--;
            }
        }
        without(is, "EXT_mesh_gpu_instancing");
        f->changed = true;
        done(f);
    }
    return true;
}
/// A matrix that leans things over is no move, turn and size, which is what two of the readers make of each node. Any matrix is two of those, one in the other:
/// turned and sized, then turned.
static bool leans(const double a[3][3], double s[3], double u[3][3], double v[3][3]) {
    double g[3][3];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { g[i][j] = 0.; v[i][j] = i == j; for (int k = 0; k < 3; k++) g[i][j] += a[k][i] * a[k][j]; }
    const double big = most(g[0][0], most(g[1][1], g[2][2]));
    if (!(big > 0.) || !isfinite(big)) return false;
    bool any = false;
    for (int i = 0; i < 3; i++) for (int j = i + 1; j < 3; j++) any |= fabs(g[i][j]) > 1e-4 * sqrt(g[i][i] * g[j][j]);
    if (!any) return false;
    // Its columns are turned among themselves till each stands upright on the others.
    for (int round_ = 0; round_ < 40; round_++) for (int i = 0; i < 3; i++) for (int j = i + 1; j < 3; j++) {
        if (fabs(g[i][j]) <= 1e-15 * big) continue;
        const double by = (g[j][j] - g[i][i]) / (2. * g[i][j]), t = (by >= 0. ? 1. : -1.) / (fabs(by) + sqrt(by * by + 1.)), c = 1. / sqrt(t * t + 1.), z = t * c;
        for (int k = 0; k < 3; k++) { const double p = g[k][i], q = g[k][j]; g[k][i] = c * p - z * q; g[k][j] = z * p + c * q; }
        for (int k = 0; k < 3; k++) { const double p = g[i][k], q = g[j][k]; g[i][k] = c * p - z * q; g[j][k] = z * p + c * q; }
        for (int k = 0; k < 3; k++) { const double p = v[k][i], q = v[k][j]; v[k][i] = c * p - z * q; v[k][j] = z * p + c * q; }
    }
    double long_ = 0.;
    for (int k = 0; k < 3; k++) {
        double l = 0.;
        for (int r = 0; r < 3; r++) { u[r][k] = 0.; for (int j = 0; j < 3; j++) u[r][k] += a[r][j] * v[j][k]; l += u[r][k] * u[r][k]; }
        s[k] = sqrt(l);
        long_ = most(long_, s[k]);
    }
    for (int k = 0; k < 3; k++) if (!(s[k] > 1e-7 * long_)) return false;                 // pressed flat: there is no second way to turn it
    for (int k = 0; k < 3; k++) for (int r = 0; r < 3; r++) u[r][k] /= s[k];
    double turned = 0.;
    for (int k = 0; k < 3; k++) turned += u[0][k] * (u[1][(k + 1) % 3] * u[2][(k + 2) % 3] - u[1][(k + 2) % 3] * u[2][(k + 1) % 3]);
    if (turned < 0.) { s[0] = -s[0]; for (int r = 0; r < 3; r++) u[r][0] = -u[r][0]; }
    return true;
}
static void leaning(Plain *f) {
    const size_t n = many(f->nodes);
    const Tree *skins = jot_get(f->doc, "skins");
    Flags bone = {0};
    SIZED(f->work, bone, n);
    FILL(bone, 0);
    for (size_t s = 0; s < many(skins); s++) { const Tree *l = jot_get(skins->p[s].is, "joints"); for (size_t k = 0; k < many(l); k++) { const uint64_t x = whole_or(l->p[k].is, UINT64_MAX); if (x < n) bone.p[x] = 1; } }
    for (size_t i = 0; i < n; i++) {
        Tree *is = f->nodes->p[i].is;
        const Tree *l = jot_get(is, "matrix");
        double a[3][3], s[3], u[3][3], v[3][3];
        if (many(l) != 16 || bone.p[i]) continue;
        for (size_t r = 0; r < 3; r++) for (size_t c = 0; c < 3; c++) a[r][c] = real_or(l->p[c * 4 + r].is, 0.);
        if (!leans(a, s, u, v)) continue;
        Tree *outer = jot_list(f->m), *inner = jot_list(f->m), *one = jot_object(f->m), *kids = jot_list(f->m);
        for (size_t c = 0; c < 4; c++) for (size_t r = 0; r < 4; r++) {
            jot_push(f->m, outer, r < 3 && c < 3 ? jot_real(f->m, u[r][c] * s[c]) : jot_copy(f->m, l->p[c * 4 + r].is));
            jot_push(f->m, inner, jot_real(f->m, r < 3 && c < 3 ? v[c][r] : r == c));
        }
        // All that hung on it hangs on the inner one.
        static const char *const GO[] = {"name", "mesh", "skin", "weights", "children"};
        for (size_t k = 0; k < 5; k++) { Tree *x = jot_there(is, GO[k]); if (!x) continue; jot_set(f->m, one, GO[k], x); if (k) jot_drop(is, GO[k]); }
        jot_set(f->m, one, "matrix", inner);
        jot_set(f->m, is, "matrix", outer);
        jot_push(f->m, kids, jot_whole(f->m, (int64_t)f->nodes->n));
        jot_set(f->m, is, "children", kids);
        jot_push(f->m, f->nodes, one);
        PUSH(f->m, f->seen, f->seen.p[i]);
        f->changed = true;
    }
    done(f);
}

// ---- its surfaces
/// Strips and fans as triangles by themselves.
static bool apart(Plain *f, Tree *prim) {
    const uint64_t mode = whole_or(jot_get(prim, "mode"), 4);
    if (mode != 5 && mode != 6) return true;
    Numbers is = {0}, o = {.each = 1};
    uint64_t which;
    if (jot_u64(jot_get(prim, "indices"), &which)) { if (!numbers(f, which, &is)) return false; }
    else {
        const Tree *a = nth(f->accessors, whole_or(jot_get(jot_get(prim, "attributes"), "POSITION"), UINT64_MAX));
        const uint64_t n = a ? whole_or(jot_get(a, "count"), 0) : 0;
        if (n > MOST_BYTES || !room(f, n)) return f->why ? false : NO(f, "it has more numbers than are read");
        for (size_t i = 0; i < n; i++) PUSH(f->work, is.of, (double)i);
    }
    for (size_t i = 0; i + 2 < is.of.n; i++) {
        const double a = is.of.p[mode == 5 ? i : 0], b = is.of.p[i + 1], c = is.of.p[i + 2];
        // Strips are sewn together by triangles that are none.
        if (a == b || b == c || a == c) continue;
        const bool back = mode == 5 && i % 2;
        PUSH(f->work, o.of, a); PUSH(f->work, o.of, back ? c : b); PUSH(f->work, o.of, back ? b : c);
    }
    o.count = o.of.n;
    const uint64_t new = new_accessor(f, "SCALAR", &o, true);
    if (new == UINT64_MAX) return false;
    jot_set(f->m, prim, "indices", jot_whole(f->m, (int64_t)new));
    jot_set(f->m, prim, "mode", jot_whole(f->m, 4));
    return true;
}
/// Of each picture of a material, the set of UVs it lies on. The readers know one set: it becomes the first, and a picture on another is left out and told of.
static const char *const PICTURES[5][3] = {{"pbrMetallicRoughness", "baseColorTexture", "colour"}, {"pbrMetallicRoughness", "metallicRoughnessTexture", "roughness and metal"}, {NULL, "normalTexture", "normal"}, {NULL, "emissiveTexture", "glow"}, {NULL, "occlusionTexture", "occlusion"}};
static Tree *holder(Tree *mat, int k) { return SPOT(PICTURES, k)[0] ? in(mat, PICTURES[k][0]) : mat; }
static uint64_t set_of(Tree *t) { const Tree *x = more_of(t, "KHR_texture_transform"); return whole_or(x ? jot_get(x, "texCoord") : NULL, whole_or(jot_get(t, "texCoord"), 0)); }
static void sets(Plain *f, Ids *first) {
    Tree *all = in(f->doc, "materials");
    SIZED(f->m, *first, many(all));
    FILL(*first, 0);
    for (size_t i = 0; i < many(all); i++) {
        Tree *mat = all->p[i].is;
        int by = 0;
        // A tile that lies in metres for viewers that know no tiles (fine/put.c): its set is not the pictures' own.
        const bool tiled = jot_yes(jot_get(jot_get(jot_get(mat, "extras"), "relay_grain"), "plain"));
        while (by < 5 && !(in(holder(mat, by), PICTURES[by][1]) && whole_or(jot_get(in(holder(mat, by), PICTURES[by][1]), "index"), UINT64_MAX) != UINT64_MAX)) by++;
        if (by == 5) continue;
        const uint64_t main_ = set_of(in(holder(mat, by), PICTURES[by][1]));
        if (main_ > 1000) continue;
        first->p[i] = (uint32_t)main_;
        for (int k = by; k < 5; k++) {
            Tree *of = holder(mat, k), *t = in(of, PICTURES[k][1]), *x = more_of(t, "KHR_texture_transform");
            if (!t || t->kind != JSON_OBJECT || (k == 2 && tiled)) continue;
            if (set_of(t) != main_) {
                PUSH(f->m, f->left, jot_say(f->m, "%s: its %s picture lies on another set of UVs than its %s, and is left out", called(f, mat, "a material"), PICTURES[k][2], PICTURES[by][2]));
                jot_drop(of, PICTURES[k][1]);
                // What the picture would have made less is all there without it: all aglow, all of it metal.
                if (k == 3) jot_drop(of, "emissiveFactor");
                if (k == 1) jot_set(f->m, of, "metallicFactor", jot_whole(f->m, 0));
                f->changed = true;
            } else if (main_) {
                jot_drop(t, "texCoord");
                if (x) jot_drop(x, "texCoord");
                f->changed = true;
            }
        }
    }
}
/// Shapes that are on from the start are made part of what they change, and a clip that moves them says so much less. Of what hangs on bones they stay a
/// face's own: whoever moves it says how much of each there is.
static bool shapes(Plain *f, size_t node) {
    Tree *is = f->nodes->p[node].is;
    const uint64_t which = whole_or(jot_get(is, "mesh"), UINT64_MAX);
    Tree *mesh = nth(f->meshes, which);
    if (!mesh || mesh->kind != JSON_OBJECT || !jot_none(jot_get(is, "skin"))) return true;
    const Tree *on = jot_get(is, "weights");
    if (jot_none(on)) on = jot_get(mesh, "weights");
    bool any = false;
    for (size_t k = 0; k < many(on); k++) any |= real_or(on->p[k].is, 0.) != 0.;
    if (!any) return true;
    if (f->worn.p[which] > 1) {
        f->worn.p[which]--;
        mesh = jot_copy(f->m, mesh);
        jot_set(f->m, is, "mesh", jot_whole(f->m, (int64_t)f->meshes->n));
        jot_push(f->m, f->meshes, mesh);
        PUSH(f->m, f->worn, 1);
    }
    f->changed = true;
    const Tree *prims = jot_get(mesh, "primitives");
    for (size_t p = 0; p < many(prims); p++) {
        Tree *at = in(prims->p[p].is, "attributes");
        const Tree *targets = jot_get(prims->p[p].is, "targets");
        for (size_t a = 0; at && at->kind == JSON_OBJECT && a < at->n; a++) {
            Numbers n = {0};
            uint64_t from, by;
            if (!jot_u64(at->p[a].is, &from)) continue;
            for (size_t k = 0; k < many(on) && k < many(targets); k++) {
                const double much = real_or(on->p[k].is, 0.);
                Numbers d;
                if (much == 0. || !jot_u64(jot_get_text(targets->p[k].is, at->p[a].key), &by)) continue;
                if (!n.each && !numbers(f, from, &n)) return false;
                if (!numbers(f, by, &d)) return false;
                if (d.count != n.count || d.each > n.each) return NO(f, "a surface has another count of numbers in a shape than of points");
                for (size_t i = 0; i < n.count; i++) for (size_t j = 0; j < d.each; j++) n.of.p[i * n.each + j] += much * d.of.p[i * d.each + j];
            }
            if (!n.each) continue;
            static const char *const TYPE[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
            if (n.each > 4) return NO(f, "a point has numbers of the wrong count");
            const uint64_t new = new_accessor(f, TYPE[n.each], &n, false);
            if (new == UINT64_MAX) return false;
            at->p[a].is = jot_whole(f->m, (int64_t)new);
            done(f);
        }
    }
    const Tree *clips = jot_get(f->doc, "animations");
    for (size_t c = 0; c < many(clips); c++) {
        const Tree *channels = jot_get(clips->p[c].is, "channels");
        Tree *samplers = in(clips->p[c].is, "samplers");
        for (size_t k = 0; k < many(channels); k++) {
            const Tree *to = jot_get(channels->p[k].is, "target"), *was = nth(samplers, whole_or(jot_get(channels->p[k].is, "sampler"), UINT64_MAX));
            if (!was || !jot_is(jot_get(to, "path"), "weights") || whole_or(jot_get(to, "node"), UINT64_MAX) != node) continue;
            Numbers n;
            const bool curve = jot_is(jot_get(was, "interpolation"), "CUBICSPLINE");
            if (!numbers(f, whole_or(jot_get(was, "output"), UINT64_MAX), &n)) return false;
            // Of a curve each time has how it comes, what it is and how it goes.
            for (size_t i = 0; n.each == 1 && i < n.of.n; i++) if (!curve || i / many(on) % 3 == 1) n.of.p[i] -= real_or(on->p[i % many(on)].is, 0.);
            const uint64_t new = n.each == 1 ? new_accessor(f, "SCALAR", &n, false) : UINT64_MAX;
            if (new == UINT64_MAX) return f->why ? false : NO(f, "a point has numbers of the wrong count");
            Tree *one = jot_copy(f->m, was);
            jot_set(f->m, one, "output", jot_whole(f->m, (int64_t)new));
            jot_set(f->m, channels->p[k].is, "sampler", jot_whole(f->m, (int64_t)samplers->n));
            jot_push(f->m, samplers, one);
            done(f);
        }
    }
    jot_drop(is, "weights");
    jot_drop(mesh, "weights");
    return true;
}
static bool surfaces(Plain *f) {
    Ids first;
    first = (Ids){0};
    sets(f, &first);
    for (size_t i = 0; i < many(f->meshes); i++) {
        const Tree *prims = jot_get(f->meshes->p[i].is, "primitives");
        if (i >= f->worn.n || !f->worn.p[i]) continue;
        for (size_t k = 0; k < many(prims); k++) {
            Tree *p = prims->p[k].is, *at = in(p, "attributes");
            const Tree *targets = jot_get(p, "targets");
            uint64_t which;
            if (!at || at->kind != JSON_OBJECT) continue;
            for (size_t t = 0; t <= many(targets); t++) {
                const Tree *l = t ? targets->p[t - 1].is : at;
                for (size_t a = 0; l->kind == JSON_OBJECT && a < l->n; a++) {
                    const Text key = l->p[a].key;
                    const bool real = t || jot_starts(key, "POSITION") || jot_starts(key, "NORMAL") || jot_starts(key, "TANGENT") || jot_starts(key, "TEXCOORD_");
                    if (jot_u64(l->p[a].is, &which) && !plainly(f, which, real)) return false;
                }
            }
            if (jot_u64(jot_get(p, "indices"), &which) && !plainly(f, which, false)) return false;
            if (!apart(f, p)) return false;
            done(f);
            const uint64_t mat = whole_or(jot_get(p, "material"), UINT64_MAX);
            if (mat >= first.n || !first.p[mat]) continue;
            const char *own = jot_fmt(f->m, "TEXCOORD_%u", first.p[mat]);
            Tree *uv = jot_there(at, own), *zero = jot_there(at, "TEXCOORD_0");
            if (!uv) { if (zero) jot_drop(at, "TEXCOORD_0"); continue; }
            jot_set(f->m, at, "TEXCOORD_0", uv);
            if (zero) jot_set(f->m, at, own, zero); else jot_drop(at, own);
        }
    }
    for (size_t i = 0; i < many(f->nodes); i++) if (!shapes(f, i)) return false;
    const Tree *clips = jot_get(f->doc, "animations"), *skins = jot_get(f->doc, "skins");
    uint64_t which;
    for (size_t c = 0; c < many(clips); c++) {
        const Tree *l = jot_get(clips->p[c].is, "samplers");
        for (size_t k = 0; k < many(l); k++) for (int end = 0; end < 2; end++) if (jot_u64(jot_get(l->p[k].is, end ? "output" : "input"), &which) && !plainly(f, which, false)) return false;
    }
    for (size_t s = 0; s < many(skins); s++) if (jot_u64(jot_get(skins->p[s].is, "inverseBindMatrices"), &which) && !plainly(f, which, false)) return false;
    return true;
}

// ---- what cannot be read at all
static bool readable(Plain *f) {
    // What is asked for and changes no shape and no picture of those that are read.
    static const char *const FINE[] = {"KHR_mesh_quantization", "KHR_texture_transform", "KHR_materials_", "KHR_lights_", "KHR_node_", "KHR_xmp", "KHR_animation", "KHR_audio", "KHR_interactivity", "KHR_physics", "KHR_implicit_shapes", "KHR_collision",
        "EXT_texture_webp", "KHR_texture_basisu", "EXT_lights_", "EXT_mesh_gpu_instancing", "EXT_meshopt_compression", "KHR_meshopt_compression", "KHR_draco_mesh_compression", "MSFT_lod", "MSFT_packing_", "ADOBE_materials_", "FB_"};
    const Tree *must = jot_get(f->doc, "extensionsRequired");
    for (size_t i = 0; i < many(must); i++) {
        Text t;
        bool fine = !jot_word(must->p[i].is, &t);
        for (size_t k = 0; k < sizeof FINE / sizeof *FINE && !fine; k++) fine = jot_starts(t, FINE[k]);
        if (!fine) return NO(f, "it needs %.*s, which is not read", TREE_T(t));
    }
    for (size_t i = 0; i < many(f->meshes); i++) {
        const Tree *prims = jot_get(f->meshes->p[i].is, "primitives");
        for (size_t k = 0; k < many(prims); k++) {
            Tree *p = prims->p[k].is;
            uint64_t v;
            if (!more_of(p, "KHR_draco_mesh_compression")) continue;
            // Some files have both, for readers that do not know it.
            const Tree *a = nth(f->accessors, whole_or(jot_get(jot_get(p, "attributes"), "POSITION"), UINT64_MAX));
            if (!a || !jot_u64(jot_get(a, "bufferView"), &v)) return NO(f, "its shape is packed with Draco, which is not read: export it without mesh compression");
            without(p, "KHR_draco_mesh_compression");
            f->changed = true;
        }
    }
    Tree *all = in(f->doc, "materials");
    const Tree *textures = jot_get(f->doc, "textures"), *images = jot_get(f->doc, "images");
    for (size_t i = 0; i < many(all); i++) for (int k = 0; k < 5; k++) {
        Tree *t = in(holder(all->p[i].is, k), PICTURES[k][1]), *x = t ? nth(textures, whole_or(jot_get(t, "index"), UINT64_MAX)) : NULL;
        const Tree *webp = more_of(x, "EXT_texture_webp"), *basis = more_of(x, "KHR_texture_basisu");
        uint64_t image, view;
        size_t stride;
        if (!x) continue;
        const bool other = jot_u64(jot_get(x, "source"), &image) || (webp && jot_u64(jot_get(webp, "source"), &image));
        const Tree *im = other ? nth(images, image) : NULL;
        const uint8_t *p = im && jot_u64(jot_get(im, "bufferView"), &view) ? held(f, view, 0, 12, 1, true, &stride) : NULL;
        const char *kind = p && !memcmp(p, "DDS ", 4) ? "DDS" : p && !memcmp(p + 4, "ftypavif", 8) ? "AVIF" : NULL;
        if (!f->bare && kind) return NO(f, "its pictures are %s, which is not read: export it with PNG, JPEG or WebP", kind);
        if (basis && !other && jot_u64(jot_get(basis, "source"), &image)) jot_set(f->m, x, "source", jot_whole(f->m, (int64_t)image));
        if (basis) { without(x, "KHR_texture_basisu"); f->changed = true; }
    }
    return true;
}
static bool word_is(Text t, const char *w) { return t.n == strlen(w) && jot_starts(t, w); }
/// Colours at the points, on a surface whose material says nothing but its name or that has none, are its colours. In this tool's own files such a material is
/// one that is guessed by its name, and the points hold wear and dirt: so what others wrote says it is a stuff, neither metal nor shiny.
static void colored(Plain *f) {
    Tree *mats = in(f->doc, "materials");
    uint64_t none = UINT64_MAX;
    for (size_t i = 0; i < many(f->meshes); i++) {
        const Tree *prims = jot_get(f->meshes->p[i].is, "primitives");
        for (size_t k = 0; k < many(prims); k++) {
            Tree *p = prims->p[k].is;
            uint64_t which;
            if (!p || p->kind != JSON_OBJECT || !jot_u64(jot_get(jot_get(p, "attributes"), "COLOR_0"), &which)) continue;
            if (!jot_u64(jot_get(p, "material"), &which)) {
                if (none == UINT64_MAX) {
                    if (!mats || mats->kind != JSON_LIST) { mats = jot_list(f->m); jot_set(f->m, f->doc, "materials", mats); }
                    none = mats->n;
                    jot_push(f->m, mats, jot_object(f->m));
                }
                which = none;
                jot_set(f->m, p, "material", jot_whole(f->m, (int64_t)which));
            }
            Tree *mat = nth(mats, which);
            bool said = !mat || mat->kind != JSON_OBJECT;
            for (size_t j = 0; !said && j < mat->n; j++) said = !word_is(mat->p[j].key, "name") && !word_is(mat->p[j].key, "extras") && !word_is(mat->p[j].key, "doubleSided");
            if (said) continue;
            Tree *stuff = jot_object(f->m);
            jot_set(f->m, stuff, "metallicFactor", jot_whole(f->m, 0));
            jot_set(f->m, stuff, "roughnessFactor", jot_real(f->m, .8));
            jot_set(f->m, mat, "pbrMetallicRoughness", stuff);
            f->changed = true;
        }
    }
}
static void unnamed(Tree *doc, const char *list) {
    static const char *const GONE[] = {"KHR_mesh_quantization", "EXT_meshopt_compression", "KHR_meshopt_compression", "KHR_draco_mesh_compression", "EXT_mesh_gpu_instancing", "KHR_node_visibility", "KHR_texture_basisu"};
    Tree *l = in(doc, list);
    size_t kept = 0;
    if (!many(l)) return;
    for (size_t i = 0; i < l->n; i++) {
        bool gone = false;
        for (size_t k = 0; k < sizeof GONE / sizeof *GONE; k++) gone |= jot_is(l->p[i].is, GONE[k]);
        if (!gone) l->p[kept++] = l->p[i];
    }
    l->n = kept;
    if (!kept) jot_drop(doc, list);
}

// ---- numbers that name nothing (pack.h)
enum { NOWHERE = INT32_MAX };
/// `t`: a number, or some of them, in a list or by their names. None that names one of `many` is changed.
static void astray(Mem *m, Tree *t, size_t many_) {
    uint64_t x;
    if (!t) return;
    if (jot_u64(t, &x)) { if (x >= many_ && x < NOWHERE) *t = *jot_whole(m, NOWHERE); return; }
    if (t->kind == JSON_LIST || t->kind == JSON_OBJECT) for (size_t i = 0; i < t->n; i++) if (jot_u64(t->p[i].is, &x)) astray(m, t->p[i].is, many_);
}
/// The same of every number called `key`, however deep it stands.
static void astray_called(Mem *m, Tree *t, const char *key, size_t many_, int deep) {
    if (!t || deep > 8 || (t->kind != JSON_LIST && t->kind != JSON_OBJECT)) return;
    if (t->kind == JSON_OBJECT) astray(m, in(t, key), many_);
    for (size_t i = 0; i < t->n; i++) astray_called(m, t->p[i].is, key, many_, deep + 1);
}
void probe_astray(Mem *m, Tree *doc) {
    Tree *nodes = in(doc, "nodes"), *meshes = in(doc, "meshes"), *skins = in(doc, "skins"), *clips = in(doc, "animations"), *scenes = in(doc, "scenes");
    const size_t accessors = many(in(doc, "accessors")), views = many(in(doc, "bufferViews")), all = many(nodes);
    for (size_t i = 0; i < accessors; i++) {
        Tree *a = nth(in(doc, "accessors"), i), *s = in(a, "sparse");
        astray(m, in(a, "bufferView"), views);
        astray(m, in(in(s, "indices"), "bufferView"), views);
        astray(m, in(in(s, "values"), "bufferView"), views);
    }
    astray_called(m, in(doc, "images"), "bufferView", views, 0);
    for (size_t i = 0; i < many(meshes); i++) {
        Tree *l = in(nth(meshes, i), "primitives");
        for (size_t k = 0; k < many(l); k++) {
            Tree *p = nth(l, k), *to = in(p, "targets");
            astray(m, in(p, "attributes"), accessors);
            astray(m, in(p, "indices"), accessors);
            astray(m, in(p, "material"), many(in(doc, "materials")));
            for (size_t t = 0; t < many(to); t++) astray(m, nth(to, t), accessors);
        }
    }
    for (size_t i = 0; i < all; i++) {
        Tree *n = nth(nodes, i);
        astray(m, in(n, "children"), all);
        astray(m, in(n, "mesh"), many(meshes));
        astray(m, in(more_of(n, "MSFT_lod"), "ids"), all);
        astray(m, in(more_of(n, "EXT_mesh_gpu_instancing"), "attributes"), accessors);
    }
    for (size_t i = 0; i < many(scenes); i++) astray(m, in(nth(scenes, i), "nodes"), all);
    for (size_t i = 0; i < many(skins); i++) {
        Tree *s = nth(skins, i);
        astray(m, in(s, "joints"), all);
        astray(m, in(s, "skeleton"), all);
        astray(m, in(s, "inverseBindMatrices"), accessors);
    }
    for (size_t i = 0; i < many(clips); i++) {
        Tree *l = in(nth(clips, i), "channels"), *s = in(nth(clips, i), "samplers");
        for (size_t k = 0; k < many(l); k++) astray(m, in(in(nth(l, k), "target"), "node"), all);
        for (size_t k = 0; k < many(s); k++) { astray(m, in(nth(s, k), "input"), accessors); astray(m, in(nth(s, k), "output"), accessors); }
    }
    astray_called(m, in(doc, "textures"), "sampler", many(in(doc, "samplers")), 0);
    astray_called(m, in(doc, "textures"), "source", many(in(doc, "images")), 0);
    astray_called(m, in(doc, "materials"), "index", many(in(doc, "textures")), 0);
}
const char *probe_plain(Mem *m, Bytes *b, bool bare) {
    static const size_t ROOM = (size_t)64 << 20;
    Mem own, work;
    JsonWrong w;
    // What is no .glb, or a broken one, is refused by whoever reads it.
    if (b->n < 20 || memcmp(b->p, "glTF", 4) || b->n > MOST_BYTES) return NULL;
    const size_t long_ = (size_t)b->p[12] | (size_t)b->p[13] << 8 | (size_t)b->p[14] << 16 | (size_t)b->p[15] << 24;
    if (long_ > b->n - 20 || b->p[4] != 2) return NULL;
    mem_open(&own);
    mem_open(&work);
    Plain f = {.m = &own, .work = &work, .bare = bare, .doc = jot_read(&own, (Text){(const char *)b->p + 20, long_}, &w)};
    Text by;
    // This tool's own files are plain, and are held against what they were by the byte.
    if (!f.doc || f.doc->kind != JSON_OBJECT || (jot_word(jot_get(jot_get(f.doc, "asset"), "generator"), &by) && jot_starts(by, "relay-art"))) { mem_close(&work); mem_close(&own); return NULL; }
    if (b->n - 20 - long_ >= 8) {
        const uint8_t *p = b->p + 20 + long_;
        const size_t n = (size_t)p[0] | (size_t)p[1] << 8 | (size_t)p[2] << 16 | (size_t)p[3] << 24, there = b->n - 28 - long_;
        f.bin = (Bytes){b->p + 28 + long_, n < there ? n : there, n < there ? n : there};
    }
    f.own = f.bin.n;
    f.most = b->n > (MOST_BYTES - ROOM) / 64 ? MOST_BYTES : ROOM + b->n * 64;
    Tree **lists[] = {&f.accessors, &f.views, &f.nodes, &f.meshes};
    static const char *const KEYS[] = {"accessors", "bufferViews", "nodes", "meshes"};
    for (size_t k = 0; k < 4; k++) {
        *lists[k] = in(f.doc, KEYS[k]);
        if (!*lists[k] || (*lists[k])->kind != JSON_LIST) { *lists[k] = jot_list(&own); if (k < 2) jot_set(&own, f.doc, KEYS[k], *lists[k]); }
    }
    probe_astray(&own, f.doc);
    SIZED(&own, f.known, f.accessors->n);
    FILL(f.known, 0);
    const char *why = NULL;
    if (f.nodes->n > MOST_BYTES / 1024) why = "it has more nodes than are read (a million)";
    else if (!readable(&f) || !unpacked(&f) || !scene(&f) || !copies(&f) || !surfaces(&f)) why = jot_fmt(m, "%s", f.why);
    else {
        leaning(&f);
        if (!bare) colored(&f);
        if (f.changed) {
            if (f.left.n) {
                Tree *asset = in(f.doc, "asset"), *l = jot_list(&own), *more;
                for (size_t i = 0; i < f.left.n; i++) jot_push(&own, l, f.left.p[i]);
                if (!asset || asset->kind != JSON_OBJECT) { asset = jot_object(&own); jot_set(&own, f.doc, "asset", asset); }
                more = in(asset, "extras");
                if (!more || more->kind != JSON_OBJECT) { more = jot_object(&own); jot_set(&own, asset, "extras", more); }
                jot_set(&own, more, "relay_left", l);
            }
            unnamed(f.doc, "extensionsUsed");
            unnamed(f.doc, "extensionsRequired");
            Tree *buffers = in(f.doc, "buffers"), *one = nth(buffers, 0);
            if (!one || one->kind != JSON_OBJECT) { one = jot_object(&own); buffers = jot_list(&own); jot_push(&own, buffers, one); jot_set(&own, f.doc, "buffers", buffers); }
            jot_set(&own, one, "byteLength", jot_whole(&own, (int64_t)f.bin.n));
            Bytes out = {0};
            why = probe_bound(m, f.doc, &f.bin, &out);
            if (!why) *b = out;
        }
    }
    mem_close(&work);
    mem_close(&own);
    return why;
}
