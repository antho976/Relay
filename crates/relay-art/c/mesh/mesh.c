#include "mesh/mesh.h"

// ---- layers
/// The same words for each kind of layer, `L` the list of it.
#define EACH_KIND(d, DO) switch ((d)->kind) { \
    case OF_F32: { DO(f32); break; } case OF_V2: { DO(v2); break; } case OF_V3: { DO(v3); break; } \
    case OF_RGBA8: { DO(rgba); break; } case OF_U32: { DO(u32); break; } default: give_up("a layer of no known kind"); }

size_t data_len(const Data *d) {
    size_t n = 0;
#define DO(L) n = d->L.n
    EACH_KIND(d, DO)
#undef DO
    return n;
}

Data data_pick(Mem *mem, const Data *d, Ids which) {
    Data o = {.kind = d->kind};
    memset(&o.f32, 0, sizeof o.f32);
#define DO(L) SIZED(mem, o.L, which.n); for (size_t i = 0; i < which.n; i++) o.L.p[i] = AT(d->L, which.p[i])
    EACH_KIND(d, DO)
#undef DO
    return o;
}

static Data data_copy(Mem *mem, const Data *d) {
    Data o = {.kind = d->kind};
    memset(&o.f32, 0, sizeof o.f32);
#define DO(L) SIZED(mem, o.L, d->L.n); copy(o.L.p, d->L.p, d->L.n * sizeof *d->L.p)
    EACH_KIND(d, DO)
#undef DO
    return o;
}

/// The values of `more`, if it has some of the same kind, or `n` zeroes put behind those of `d`.
static void data_add(Mem *mem, Data *d, const Data *more, size_t n) {
    if (more && more->kind != d->kind) more = NULL;
#define DO(L) size_t was = d->L.n, by = more ? more->L.n : n; SIZED(mem, d->L, was + by); \
    if (by) { if (more) copy(d->L.p + was, more->L.p, by * sizeof *d->L.p); else for (size_t i = 0; i < by; i++) memset(&AT(d->L, was + i), 0, sizeof *d->L.p); }
    EACH_KIND(d, DO)
#undef DO
}

static size_t data_bytes(const Data *d) {
    size_t n = 0;
#define DO(L) n = d->L.n * sizeof *d->L.p
    EACH_KIND(d, DO)
#undef DO
    return n;
}

static const char *name_copy(Mem *mem, const char *name) {
    size_t cap = 0, n = strlen(name) + 1;
    char *o = mem_grow(mem, NULL, &cap, n, 1);
    memcpy(o, name, n);
    return o;
}

Layers layers_pick(Mem *mem, const Mesh *m, Ids points, Ids faces, Ids corners) {
    Layers o = {0};
    for (size_t l = 0; l < m->layers.n; l++) {
        const Layer *y = &AT(m->layers, l);
        Data d = data_pick(mem, &y->data, y->by == BY_POINT ? points : y->by == BY_FACE ? faces : corners);
        const char *name = name_copy(mem, y->name);
        PUSH(mem, o, (Layer){name, y->by, d});
    }
    return o;
}

Layers layers_pick_last(Mem *mem, Mem *its, const Mesh *m, Ids faces, Ids corners) {
    Layers o = {0};
    for (size_t l = 0; l < m->layers.n; l++) {
        const Layer *y = &AT(m->layers, l);
        // One list of the five, which begin alike: where it lies is where any of them would.
        const void *lies = y->data.u32.p;
        Data d = y->data;
        if (y->by == BY_POINT) mem_hand(mem, its, lies);
        else { d = data_pick(mem, &y->data, y->by == BY_FACE ? faces : corners); mem_drop(its, lies); }
        const char *name = name_copy(mem, y->name);
        PUSH(mem, o, (Layer){name, y->by, d});
    }
    return o;
}

// ---- the mesh
size_t mesh_len(const Mesh *m, uint32_t by) { return by == BY_POINT ? m->at.n : by == BY_FACE ? faces_of(m) : m->corners.n; }

const char *mesh_wrong(const Mesh *m) {
    if (m->at.n >= UINT32_MAX || m->corners.n >= UINT32_MAX / 2 || m->from.n >= UINT32_MAX) return "it is larger than its numbers can tell";
    if (!m->from.n && m->corners.n) return "it has corners and no faces";
    if (m->from.n) {
        if (AT(m->from, 0)) return "its first face does not begin at the first corner";
        for (size_t f = 1; f < m->from.n; f++) if (AT(m->from, f) < AT(m->from, f - 1)) return "a face ends before it begins";
        if (AT(m->from, m->from.n - 1) != m->corners.n) return "its faces do not end where its corners do";
    }
    for (size_t c = 0; c < m->corners.n; c++) if (AT(m->corners, c) >= m->at.n) return "a corner is at a point that is not there";
    for (size_t l = 0; l < m->layers.n; l++) {
        const Layer *y = &AT(m->layers, l);
        if (y->by > BY_CORNER || y->data.kind > OF_U32 || !y->name) return "a layer is of no known kind";
        if (data_len(&y->data) != mesh_len(m, y->by)) return "a layer has not one value for each";
    }
    return NULL;
}

bool mesh_as_named(const Mesh *m) {
    enum { ANY = 3 };
    static const struct { const char *name; uint32_t kind, by; } OURS[] = {
        {"mat", OF_U32, BY_FACE}, {"part", OF_U32, BY_FACE}, {"named", OF_U32, BY_FACE}, {"worn", OF_U32, BY_FACE}, {"swing", OF_U32, BY_FACE}, {"plate", OF_U32, BY_FACE}, {"leather", OF_U32, BY_FACE}, {"leaf", OF_U32, BY_FACE},
        {"uv", OF_V2, BY_CORNER}, {"uv_fine", OF_V2, BY_CORNER}, {"normal", OF_V3, ANY}, {"color", OF_RGBA8, ANY}, {"tangent", OF_V3, BY_CORNER}, {"tangent_w", OF_F32, BY_CORNER}, {"strip", OF_V3, BY_CORNER}, {"hue", OF_V3, BY_POINT},
        {"wear", OF_F32, BY_FACE}, {"rand", OF_F32, BY_FACE}, {"soft", OF_F32, BY_FACE}, {"sewn", OF_F32, BY_FACE}, {"inner", OF_F32, BY_FACE}, {"border", OF_F32, BY_POINT}};
    for (size_t l = 0; l < m->layers.n; l++) {
        const Layer *y = &AT(m->layers, l);
        if (!strncmp(y->name, "mark:", 5) && (y->data.kind != OF_F32 || y->by != BY_POINT)) return false;
        for (size_t i = 0; i < sizeof OURS / sizeof *OURS; i++) if (!strcmp(y->name, OURS[i].name) && (y->data.kind != OURS[i].kind || (OURS[i].by != ANY && y->by != OURS[i].by))) return false;
    }
    return true;
}
bool mesh_by_threes(const Mesh *m) {
    for (size_t f = 0; f + 1 < m->from.n; f++) if (m->from.p[f + 1] - m->from.p[f] != 3) return false;
    for (size_t l = 0; l < m->layers.n; l++) { const Layer *y = &AT(m->layers, l); if (y->by != BY_CORNER && (!strcmp(y->name, "normal") || !strcmp(y->name, "color"))) return false; }
    return true;
}

Mesh mesh_bare(Mem *mem, const Mesh *m, const char *but) {
    Mesh o = {.at = m->at, .from = m->from, .corners = m->corners};
    const Layer *l = but ? mesh_layer(m, but) : NULL;
    if (l) PUSH(mem, o.layers, *l);
    return o;
}
Mesh mesh_copy(Mem *mem, const Mesh *m) {
    Mesh o = mesh_of_faces(mem, m->at, m->from, m->corners);
    for (size_t l = 0; l < m->layers.n; l++) {
        const Layer *y = &AT(m->layers, l);
        const char *name = name_copy(mem, y->name);
        Data d = data_copy(mem, &y->data);
        PUSH(mem, o.layers, (Layer){name, y->by, d});
    }
    return o;
}

Mesh mesh_of_tris(Mem *mem, V3s at, Tris tris) {
    Mesh o = {0};
    if (tris.n >= UINT32_MAX / 6) give_up("more triangles than a mesh can hold");
    SIZED(mem, o.at, at.n);
    copy(o.at.p, at.p, at.n * sizeof *at.p);
    SIZED(mem, o.from, tris.n + 1);
    for (size_t f = 0; f <= tris.n; f++) o.from.p[f] = (uint32_t)f * 3;
    SIZED(mem, o.corners, tris.n * 3);
    for (size_t t = 0; t < tris.n; t++) for (size_t k = 0; k < 3; k++) AT(o.corners, t * 3 + k) = tris.p[t].v[k];
    return o;
}

Mesh mesh_of_faces(Mem *mem, V3s at, Ids from, Ids corners) {
    Mesh o = {0};
    SIZED(mem, o.at, at.n);
    copy(o.at.p, at.p, at.n * sizeof *at.p);
    SIZED(mem, o.from, from.n);
    copy(o.from.p, from.p, from.n * sizeof *from.p);
    SIZED(mem, o.corners, corners.n);
    copy(o.corners.p, corners.p, corners.n * sizeof *corners.p);
    return o;
}

Layer *mesh_layer(const Mesh *m, const char *name) {
    for (size_t l = 0; l < m->layers.n; l++) if (!strcmp(AT(m->layers, l).name, name)) return &AT(m->layers, l);
    return NULL;
}

bool mesh_set(Mem *mem, Mesh *m, const char *name, uint32_t by, const Data *data) {
    if (by > BY_CORNER || data->kind > OF_U32 || data_len(data) != mesh_len(m, by)) return false;
    const Data own = data_copy(mem, data);
    return mesh_give(mem, m, name, by, &own);
}
bool mesh_give(Mem *mem, Mesh *m, const char *name, uint32_t by, const Data *data) {
    if (by > BY_CORNER || data->kind > OF_U32 || data_len(data) != mesh_len(m, by)) return false;
    const Data own = *data;
    Layer *l = mesh_layer(m, name);
    if (l) { l->by = by; l->data = own; } else { const char *called = name_copy(mem, name); PUSH(mem, m->layers, (Layer){called, by, own}); }
    return true;
}

size_t mesh_tris(const Mesh *m) {
    size_t sum = 0;
    for (size_t f = 0; f < faces_of(m); f++) { size_t n = AT(m->from, f + 1) - AT(m->from, f); sum += n > 2 ? n - 2 : 0; }
    return sum;
}

void mesh_add(Mem *mem, Mesh *m, const Mesh *more) {
    // Added to itself its lists would move while they are read.
    Mesh twin;
    if (m == more) { twin = mesh_copy(mem, more); more = &twin; }
    size_t points = m->at.n, corners = m->corners.n;
    if (points + more->at.n >= UINT32_MAX || corners + more->corners.n >= UINT32_MAX / 2) give_up("two meshes larger together than a mesh can be");
    for (size_t l = 0; l < more->layers.n; l++) {
        const Layer *y = &AT(more->layers, l);
        if (mesh_layer(m, y->name)) continue;
        Data none = {.kind = y->data.kind};
        memset(&none.f32, 0, sizeof none.f32);
        data_add(mem, &none, NULL, mesh_len(m, y->by));
        const char *name = name_copy(mem, y->name);
        PUSH(mem, m->layers, (Layer){name, y->by, none});
    }
    for (size_t l = 0; l < m->layers.n; l++) {
        Layer *y = &AT(m->layers, l);
        const Layer *o = mesh_layer(more, y->name);
        data_add(mem, &y->data, o && o->by == y->by ? &o->data : NULL, mesh_len(more, y->by));
    }
    SIZED(mem, m->at, points + more->at.n);
    copy(m->at.p + points, more->at.p, more->at.n * sizeof *m->at.p);
    if (!m->from.n) PUSH(mem, m->from, 0);
    for (size_t f = 1; f < more->from.n; f++) PUSH(mem, m->from, more->from.p[f] + (uint32_t)corners);
    SIZED(mem, m->corners, corners + more->corners.n);
    for (size_t c = 0; c < more->corners.n; c++) AT(m->corners, corners + c) = more->corners.p[c] + (uint32_t)points;
}

void mesh_move(Mem *mem, Mesh *m, const Xf *by) {
    for (size_t v = 0; v < m->at.n; v++) m->at.p[v] = xf_point(by, m->at.p[v]);
    double n[3][3];
    xf_ways(by, n);
    for (size_t l = 0; l < m->layers.n; l++) {
        Layer *y = &AT(m->layers, l);
        if (y->data.kind != OF_V3 || strcmp(y->name, "normal")) continue;
        for (size_t i = 0; i < y->data.v3.n; i++) {
            V3 *x = &y->data.v3.p[i], o;
            D3 d = wide(*x);
            for (int r = 0; r < 3; r++) o.c[r] = (float)(n[r][0] * d.c[0] + n[r][1] * d.c[1] + n[r][2] * d.c[2]);
            *x = unit(o);
        }
    }
    if (xf_size(by) < 0.) mesh_flip(mem, m);
}

void mesh_flip(Mem *mem, Mesh *m) {
    Mem own;
    mem_open(&own);
    Ids order = {0};
    SIZED(&own, order, m->corners.n);
    order.n = 0;
    for (size_t f = 0; f < faces_of(m); f++) {
        uint32_t a = AT(m->from, f), b = AT(m->from, f + 1);
        // The first corner stays the first, the rest go the other way.
        if (a < b) PUSH(&own, order, a);
        for (uint32_t c = b; c > a + 1; c--) PUSH(&own, order, c - 1);
    }
    Ids was = {0};
    SIZED(&own, was, m->corners.n);
    copy(was.p, m->corners.p, was.n * sizeof *was.p);
    for (size_t c = 0; c < order.n; c++) AT(m->corners, c) = AT(was, order.p[c]);
    for (size_t l = 0; l < m->layers.n; l++) { Layer *y = &AT(m->layers, l); if (y->by == BY_CORNER) y->data = data_pick(mem, &y->data, order); }
    mem_close(&own);
}

V3 face_way(const Mesh *m, size_t f) {
    size_t from = AT(m->from, f), to = AT(m->from, f + 1);
    double n[3] = {0., 0., 0.};
    for (size_t c = from; c < to; c++) {
        D3 a = wide(AT(m->at, AT(m->corners, c))), b = wide(AT(m->at, AT(m->corners, c + 1 < to ? c + 1 : from)));
        n[0] += (a.c[1] - b.c[1]) * (a.c[2] + b.c[2]);
        n[1] += (a.c[2] - b.c[2]) * (a.c[0] + b.c[0]);
        n[2] += (a.c[0] - b.c[0]) * (a.c[1] + b.c[1]);
    }
    return v3((float)(n[0] * 0.5), (float)(n[1] * 0.5), (float)(n[2] * 0.5));
}

bool mesh_box(const Mesh *m, Box3 *out) {
    if (!m->at.n) return false;
    Box3 b = {m->at.p[0], m->at.p[0]};
    for (size_t v = 0; v < m->at.n; v++) { b.lo = lower(b.lo, m->at.p[v]); b.hi = upper(b.hi, m->at.p[v]); }
    *out = b;
    return true;
}

size_t mesh_bytes(const Mesh *m) {
    size_t sum = m->at.n * 12 + m->from.n * 4 + m->corners.n * 4;
    for (size_t l = 0; l < m->layers.n; l++) sum += data_bytes(&AT(m->layers, l).data);
    return sum;
}

Mesh mesh_keep(Mem *mem, const Mesh *m, Flags keep) {
    Mem own;
    mem_open(&own);
    Ids faces = {0}, used = {0}, points = {0}, corners = {0};
    Mesh o = {0};
    SIZED(&own, used, m->at.n);
    FILL(used, UINT32_MAX);
    PUSH(mem, o.from, 0);
    for (size_t f = 0; f < faces_of(m); f++) {
        if (!AT(keep, f)) continue;
        PUSH(&own, faces, (uint32_t)f);
        for (uint32_t c = AT(m->from, f); c < AT(m->from, f + 1); c++) {
            uint32_t v = AT(m->corners, c);
            if (AT(used, v) == UINT32_MAX) { AT(used, v) = (uint32_t)points.n; PUSH(&own, points, v); }
            PUSH(mem, o.corners, AT(used, v));
            PUSH(&own, corners, c);
        }
        PUSH(mem, o.from, (uint32_t)o.corners.n);
    }
    SIZED(mem, o.at, points.n);
    for (size_t v = 0; v < points.n; v++) o.at.p[v] = AT(m->at, points.p[v]);
    o.layers = layers_pick(mem, m, points, faces, corners);
    mem_close(&own);
    return o;
}
