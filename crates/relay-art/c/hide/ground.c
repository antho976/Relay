// src/hide/ground.rs in C, and the few things of a head's `Face` that are asked for there (src/rig/human/head.rs).
#include "hide/hide.h"
#include "hide/in.h"

// ---- bones by name
/// `a`, `n` letters of it, with `end` after it, beside a name.
static int beside(const char *a, size_t n, const char *end, const char *name) {
    int c = strncmp(a, name, n);
    if (c) return c;
    return strcmp(end, name + n);
}
static const HideBone *find(const HideGround *g, const char *a, size_t n, const char *end) {
    size_t lo = 0, hi = g->bones.n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int c = beside(a, n, end, AT(g->bones, mid).name);
        if (!c) return &AT(g->bones, mid).b;
        if (c > 0) lo = mid + 1; else hi = mid;
    }
    return NULL;
}
const HideBone *hide_bone(const HideGround *g, const char *name) { return find(g, name, strlen(name), ""); }
const HideBone *hide_bone_of(const HideGround *g, const char *name, const char *end) { return find(g, name, strlen(name), end); }
static void keep(Mem *m, HideBones *all, HideBoneOf b) {
    size_t i = 0;
    while (i < all->n && strcmp(AT(*all, i).name, b.name) < 0) i++;
    if (i < all->n && !strcmp(AT(*all, i).name, b.name)) { AT(*all, i) = b; return; }
    PUSH(m, *all, b);
    for (size_t k = all->n - 1; k > i; k--) AT(*all, k) = AT(*all, k - 1);
    AT(*all, i) = b;
}

static Tri corners(const HideGround *g, uint32_t face) {
    const uint32_t *c = SPAN(g->mesh->corners, (size_t)face * 3, 3);
    return (Tri){{c[0], c[1], c[2]}};
}
static bool middle(V3 p) { return fabsf(p.c[0]) < 1e-3f; }

HideGround hide_ground(Mem *m, const Figure *f, const Mesh *mesh, Hangs hangs, const HideFace *face, Flags is, unsigned threads) {
    HideGround g = {.mesh = mesh, .hangs = hangs, .face = face};
    size_t n = faces_of(mesh);
    for (size_t i = 0; i < n; i++) if (!is.n || AT(is, i)) PUSH(m, g.faces, (uint32_t)i);
    Tri3s tris = {0};
    SIZED(m, tris, g.faces.n);
    SIZED(m, g.normals, mesh->at.n);
    SIZED(m, g.sums, g.faces.n);
    FILL(g.normals, v3(0.f, 0.f, 0.f));
    float sum = 0.f;
    for (size_t i = 0; i < g.faces.n; i++) {
        Tri t = corners(&g, AT(g.faces, i));
        Tri3 p = {{AT(mesh->at, t.v[0]), AT(mesh->at, t.v[1]), AT(mesh->at, t.v[2])}};
        AT(tris, i) = p;
        V3 up = cross(sub(p.p[1], p.p[0]), sub(p.p[2], p.p[0]));
        for (int k = 0; k < 3; k++) AT(g.normals, t.v[k]) = add(AT(g.normals, t.v[k]), up);
        sum += len(up) / 2.f;
        AT(g.sums, i) = sum;
    }
    for (size_t v = 0; v < g.normals.n; v++) AT(g.normals, v) = unit(AT(g.normals, v));
    Pose at = rig_stands(m, f);
    for (size_t i = 0; i < f->joints.n; i++) {
        // On to the farthest that hangs on it, in the middle of the body to the next in the middle; twists and helpers do not count.
        const Joint *j = &AT(f->joints, i);
        V3 here = AT(at, i).t, to = here;
        bool mids = false, any = false;
        for (int round = 0; round < 2; round++) for (size_t k = 0; k < f->joints.n; k++) {
            const Joint *c = &AT(f->joints, k);
            if (c->parent != i || strstr(c->name, "twist") || !strncmp(c->name, "ik_", 3) || strstr(c->name, "eye")) continue;
            V3 p = AT(at, k).t;
            if (!(len(sub(p, here)) > 1e-4f)) continue;
            if (!round) { mids = mids || (middle(here) && middle(p)); continue; }
            if (mids && !middle(p)) continue;
            if (!any || rank(len(sub(p, here))) >= rank(len(sub(to, here)))) to = p;
            any = true;
        }
        if (!any) to = j->parent != NO_BONE && !middle(here) ? add(here, mul(sub(here, AT(at, j->parent).t), 0.8f)) : add(here, v3(0.f, 0.f, 0.1f));
        keep(m, &g.bones, (HideBoneOf){j->name, {here, to, unit(sub(to, here))}});
        PUSH(m, g.names, j->name);
    }
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t v = 0; v < mesh->at.n; v++) { lo = leastf(lo, AT(mesh->at, v).c[2]); hi = mostf(hi, AT(mesh->at, v).c[2]); }
    const HideBone *thigh = hide_bone(&g, "thigh_l"), *foot = hide_bone(&g, "foot_l");
    g.s = withinf(thigh && foot ? mostf((thigh->at.c[2] - foot->at.c[2]) / 0.86f, (hi - lo) / 1.8f * 0.6f) : (hi - lo) / 1.8f, 0.02f, 20.f);
    g.tree = bvh_new(m, tris, threads);
    return g;
}

// ---- places
static V3 shares(const HideGround *g, uint32_t face, V3 p) {
    Tri t = corners(g, face);
    V3 a = AT(g->mesh->at, t.v[0]), b = AT(g->mesh->at, t.v[1]), c = AT(g->mesh->at, t.v[2]);
    V3 n = cross(sub(b, a), sub(c, a));
    float l = mostf(dot(n, n), 1e-24f);
    float u = dot(cross(sub(c, b), sub(p, b)), n) / l, v = dot(cross(sub(a, c), sub(p, c)), n) / l;
    return v3(withinf(u, 0.f, 1.f), withinf(v, 0.f, 1.f), withinf(1.f - u - v, 0.f, 1.f));
}
static HideFoot foot(const HideGround *g, uint32_t tri, V3 at) {
    uint32_t face = AT(g->faces, tri);
    V3 k = shares(g, face, at), up = v3(0.f, 0.f, 0.f);
    Tri c = corners(g, face);
    for (int i = 0; i < 3; i++) up = add(up, mul(AT(g->normals, c.v[i]), k.c[i]));
    return (HideFoot){at, unit(up), face};
}
typedef struct { const HideGround *g; const Ids *on; uint8_t *into; size_t size; void (*f)(void *of, const HideFoot *f, void *out); void *of; } Each;
static void each(void *of, size_t from, size_t to) {
    const Each *e = of;
    for (size_t v = from; v < to; v++) {
        uint32_t i = AT(*e->on, v);
        if (i == UINT32_MAX) continue;
        HideFoot f = foot(e->g, i, AT(e->g->mesh->at, v));
        e->f(e->of, &f, e->into + v * e->size);
    }
}
void hide_each(Mem *m, const HideGround *g, unsigned threads, void *into, size_t size, void (*f)(void *of, const HideFoot *f, void *out), void *of) {
    Ids face = {0};
    SIZED(m, face, g->mesh->at.n);
    FILL(face, UINT32_MAX);
    for (size_t i = 0; i < g->faces.n; i++) {
        Tri t = corners(g, AT(g->faces, i));
        for (int k = 0; k < 3; k++) if (AT(face, t.v[k]) == UINT32_MAX) AT(face, t.v[k]) = (uint32_t)i;
    }
    Each e = {g, &face, into, size, f, of};
    share(face.n, 256, threads, each, &e);
}
HideShare hide_between(const HideGround *g, const HideFoot *f) {
    Tri c = corners(g, f->face);
    V3 k = shares(g, f->face, f->at);
    return (HideShare){{c.v[0], c.v[1], c.v[2]}, {k.c[0], k.c[1], k.c[2]}};
}
bool hide_near(const HideGround *g, V3 p, float most, HideFoot *out) {
    Near n;
    if (!bvh_nearest(&g->tree, p, most, &n)) return false;
    *out = foot(g, n.tri, n.at);
    return true;
}
bool hide_out(const HideGround *g, V3 from, V3 way, float most, HideFoot *out) {
    V3 o = from;
    float left = most;
    // The first skin seen from within; what is seen from without on the way is another part of the body.
    for (int k = 0; k < 6; k++) {
        Hit h;
        if (!bvh_ray(&g->tree, o, way, left, &h)) return false;
        HideFoot f = foot(g, h.tri, add(o, mul(way, h.t)));
        if (dot(f.up, way) > 0.f) { *out = f; return true; }
        o = add(f.at, mul(way, 1e-4f));
        left -= h.t + 1e-4f;
    }
    return false;
}
bool hide_hole(const HideGround *g, V3 from, V3 way, HideFoot *out, float *rim) {
    V3 a = unit(cross(way, fabsf(way.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), b = cross(way, a);
    HideFoot edge[24];
    size_t n = 0;
    for (int k = 0; k < 24; k++) {
        float t = (float)k / 24.f * TAU_F;
        V3 side = add(mul(a, cosf(t)), mul(b, sinf(t)));
        for (int j = 1; j < 16; j++) {
            float u = (float)j * 0.1f;
            if (hide_out(g, from, add(mul(way, cosf(u)), mul(side, sinf(u))), 1.5f * g->s, &SPOT(edge, n))) { n++; break; }
        }
    }
    if (n < 14) return false;
    float k = 1.f / (float)n, wide = -0.f;
    V3 at = v3(0.f, 0.f, 0.f), up = way;
    for (size_t i = 0; i < n; i++) at = add(at, mul(edge[i].at, k));
    for (size_t i = 0; i < n; i++) { wide += len(sub(edge[i].at, at)); up = add(up, mul(edge[i].up, k)); }
    *out = (HideFoot){at, unit(up), edge[0].face};
    *rim = wide * k;
    return true;
}
bool hide_step(const HideGround *g, const HideFoot *f, V3 way, float by, HideFoot *out) {
    HideFoot to;
    if (!hide_near(g, on(f->at, flat(way, f->up), by), by * 0.9f + 1e-4f, &to) || !(dot(to.up, f->up) > 0.1f)) return false;
    *out = to;
    return true;
}
V3s hide_lay(Mem *m, const HideGround *g, V3s line, float most) {
    V3s out = {0};
    HideFoot f;
    for (size_t i = 0; i < line.n; i++) if (hide_near(g, AT(line, i), most, &f)) PUSH(m, out, f.at);
    return out;
}
HideFoot hide_any(const HideGround *g, uint32_t seed, uint32_t k) {
    float x = chance(seed, k * 3) * hide_area(g);
    size_t lo = 0, hi = g->sums.n;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(g->sums, mid) < x) lo = mid + 1; else hi = mid; }
    size_t i = lo < g->faces.n - 1 ? lo : g->faces.n - 1;
    float u = sqrtf(chance(seed, k * 3 + 1)), v = chance(seed, k * 3 + 2);
    Tri t = corners(g, AT(g->faces, i));
    V3 a = AT(g->mesh->at, t.v[0]), b = AT(g->mesh->at, t.v[1]), c = AT(g->mesh->at, t.v[2]);
    return foot(g, (uint32_t)i, add(mul(a, 1.f - u), add(mul(b, u * (1.f - v)), mul(c, u * v))));
}

// ---- what a place hangs on
void hide_hang(const HideGround *g, const HideFoot *f, HideHung *out) {
    out->n = 0;
    HideShare s = hide_between(g, f);
    for (int c = 0; c < 3; c++) {
        if (s.v[c] >= g->hangs.n) continue;
        const Hang *h = &g->hangs.p[s.v[c]];
        for (int i = 0; i < HANGS; i++) {
            if (!(h->c[i].by > 0.f)) continue;
            const char *n = AT(g->names, h->c[i].bone);
            float by = h->c[i].by * s.by[c];
            size_t k = 0;
            while (k < out->n && out->c[k].bone != n && strcmp(out->c[k].bone, n)) k++;
            if (k < out->n) out->c[k].by += by;
            else { SPOT(out->c, k) = (HideHang){n, by}; out->n++; }
        }
    }
}
void hide_held(Mem *m, const HideGround *g, const HideFoot *f, Shares *out) {
    out->n = 0;
    HideShare s = hide_between(g, f);
    for (int c = 0; c < 3; c++) {
        if (s.v[c] >= g->hangs.n) continue;
        const Hang *h = &g->hangs.p[s.v[c]];
        for (int i = 0; i < HANGS; i++) {
            if (!(h->c[i].by > 0.f)) continue;
            float by = h->c[i].by * s.by[c];
            size_t k = 0;
            while (k < out->n && AT(*out, k).bone != h->c[i].bone) k++;
            if (k < out->n) AT(*out, k).by += by;
            else PUSH(m, *out, (Share){h->c[i].bone, by});
        }
    }
}
float hide_of(const HideHung *h, const char *const *names, size_t n) {
    float sum = -0.f;
    for (size_t i = 0; i < h->n; i++) for (size_t k = 0; k < n; k++) if (!strncmp(h->c[i].bone, names[k], strlen(names[k]))) { sum += h->c[i].by; break; }
    return sum;
}
V3 hide_across(const HideGround *g, const HideFoot *f) {
    V3 sum = v3(0.f, 0.f, 0.f);
    HideHung hang;
    hide_hang(g, f, &hang);
    for (size_t i = 0; i < hang.n; i++) {
        const char *n = hang.c[i].bone, *twist = strstr(n, "_twist");
        size_t long_ = twist ? (size_t)(twist - n) : strlen(n);
        const HideBone *b = find(g, n, long_, "");
        if (!b) b = find(g, n, long_, f->at.c[0] < 0.f ? "_r" : "_l");
        if (!b) continue;
        // The head and the trunk stand up, whatever way their bones go on.
        V3 a = cross(fabsf(b->at.c[0]) < 1e-3f ? v3(0.f, 0.f, 1.f) : b->axis, f->up);
        if (dot(a, sum) < 0.f) a = mul(a, -1.f);
        sum = add(sum, mul(a, hang.c[i].by));
    }
    V3 d = flat(sum, f->up);
    return len(d) > 0.5f ? d : flat(fabsf(f->up.c[0]) < 0.9f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f), f->up);
}

// ---- a face
V3 hide_cm(const HideFace *f, V3 p) { return mul(sub(p, f->at), 1.f / f->cm); }
/// Heights over places in order, between them on a line and beyond them level (cast::read).
static float read(V2s l, float x) {
    if (!l.n) return 0.f;
    if (x <= AT(l, 0).c[0]) return AT(l, 0).c[1];
    size_t lo = 0, hi = l.n;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(l, mid).c[0] < x) lo = mid + 1; else hi = mid; }
    if (lo >= l.n) return AT(l, l.n - 1).c[1];
    V2 a = AT(l, lo ? lo - 1 : 0), b = AT(l, lo);
    return a.c[1] + (b.c[1] - a.c[1]) * (x - a.c[0]) / mostf(b.c[0] - a.c[0], 1e-9f);
}
float hide_lips_at(const HideFace *f, float x) {
    if (f->lines) return read(f->lines->line, fabsf(x));
    V3 mid = f->mouth[1], end = f->mouth[0];
    float t = leastf(fabsf(x) / mostf(end.c[0], 1e-6f), 1.6f);
    // Low in the middle, up beside it, down to the corner.
    float bow = 0.07f * mostf(1.f - sq(t * 2.6f - 0.9f), -0.6f) - 0.02f;
    return mid.c[2] + (end.c[2] - mid.c[2]) * t * t + bow * f->cm * mostf(1.f - t, 0.f);
}
void hide_lip_high(const HideFace *f, float x, float out[2]) {
    x = fabsf(x);
    if (f->lines) {
        float mid = read(f->lines->line, x);
        out[0] = mostf(read(f->lines->red[0], x) - mid, 0.f);
        out[1] = mostf(mid - read(f->lines->red[1], x), 0.f);
        return;
    }
    float t = leastf(x / mostf(f->mouth[0].c[0], 1e-6f), 1.f), round_ = mostf(1.f - t * t, 0.f);
    // Two peaks with a dip between them above, one full curve below.
    float bow = 1.f + 0.10f * expf(-sq((t - 0.24f) / 0.16f)) - 0.20f * expf(-sq(t / 0.11f));
    out[0] = f->lips[0] * powf(round_, 0.75f) * bow * f->cm;
    out[1] = f->lips[1] * powf(round_, 0.62f) * f->cm;
}
float hide_hairline(const HideFace *f, V3 p) {
    V3 l = hide_cm(f, v3(fabsf(p.c[0]), p.c[1], p.c[2]));
    // Round the head from the forehead: high in front, in at the temples, down before the ear, over it, and to the nape.
    static const float line[10][2] = {{0.f, 6.9f}, {0.35f, 7.0f}, {0.62f, 5.8f}, {0.85f, 3.8f}, {1.12f, 2.6f}, {1.30f, 0.2f}, {1.55f, 1.8f}, {1.95f, -0.6f}, {2.4f, -4.4f}, {3.2f, -5.6f}};
    float round_ = atan2f(l.c[0], 1.f - l.c[1]);
    int i = 0;
    while (i < 8 && !(round_ < line[i + 1][0])) i++;
    const float *a = line[i], *b = line[i + 1];
    float t = withinf((round_ - a[0]) / (b[0] - a[0]), 0.f, 1.f);
    return l.c[2] - (a[1] + (b[1] - a[1]) * t * t * (3.f - 2.f * t));
}

typedef struct { V3 sum; float deep; } Drawn;
static void put(Drawn *s, V3 d, float w, float strong) {
    if (dot(d, s->sum) < 0.f) d = mul(d, -1.f);
    s->sum = add(s->sum, mul(d, w));
    s->deep = mostf(s->deep, leastf(w, 1.f) * strong);
}
bool hide_on_face(const HideGround *g, V3 p, V3 up, V3 *way, float *deep) {
    const HideFace *f = g->face;
    if (!f) return false;
    float side = p.c[0] < 0.f ? -1.f : 1.f;
    V3 l = hide_cm(f, v3(fabsf(p.c[0]), p.c[1], p.c[2]));
    float chin = hide_cm(f, f->chin).c[2];
    if (l.c[2] < chin - 1.5f || l.c[1] > 1.5f || len(l) > 14.f) return false;
    V3 eye = hide_cm(f, f->eye), mouth = hide_cm(f, f->mouth[1]);
    float x = l.c[0], z = l.c[2];
    Drawn s = {0};
    // The brow lies in lines from side to side, the frown between the brows stands.
    float high = ease((z - 2.2f) / 1.2f);
    put(&s, v3(1.f, 0.f, -0.12f * x / 5.f), high * ease((6.5f - x) / 2.f), 0.9f);
    put(&s, v3(0.12f, 0.f, 1.f), ease((1.5f - x) / 0.8f) * ease((z - 0.6f) / 0.8f) * ease((3.4f - z) / 1.2f), 0.9f);
    // Out from the corner of the eye like a fan, and along the lower lid under it.
    float ex = x - eye.c[0], ez = z - eye.c[2], ox = ex - 1.f, far = hypotf(ox, ez);
    put(&s, v3(ox, 0.f, ez), ease((ex - 0.9f) / 0.6f) * ease((3.6f - far) / 1.6f) * 1.4f, 1.2f);
    put(&s, v3(1.f, 0.f, 0.35f * ex / 1.5f), ease((-0.55f - ez) / 0.4f) * ease((ez + 2.6f) / 1.f) * ease((2.4f - fabsf(ex)) / 0.8f), 0.9f);
    put(&s, v3(1.f, 0.f, 0.2f * ex), ease((ez - 0.6f) / 0.3f) * ease((1.9f - ez) / 0.5f) * ease((2.4f - fabsf(ex)) / 0.8f), 0.6f);
    // Out from the lips all round, and beyond that round the mouth, as the cheek is drawn up.
    float mz = z - mouth.c[2], half = f->mouth[0].c[0] / f->cm;
    float nx = x - withinf(x, -half * 0.8f, half * 0.8f), off = hypotf(nx, mz);
    put(&s, v3(nx * 0.8f, 0.f, mz), ease((off - 0.5f) / 0.3f) * ease((1.9f - off) / 0.7f) * 1.2f, 0.8f);
    float round_ = ease((hypotf(x, mz) - 2.6f) / 1.f) * ease((1.2f - z - 0.6f) / 1.2f);
    put(&s, v3(-mz + 1.6f, 0.f, x), round_, 0.7f);
    // The nose has none but over its root.
    float nose = ease((1.7f - x) / 0.5f) * ease((1.4f - z) / 0.6f) * ease((z - mouth.c[2] - 1.6f) / 0.6f);
    V3 d = flat(v3(s.sum.c[0] * side, s.sum.c[1], s.sum.c[2]), up);
    if (!(len(d) > 0.5f)) return false;
    *way = d;
    *deep = s.deep * (1.f - 0.85f * nose);
    return true;
}
