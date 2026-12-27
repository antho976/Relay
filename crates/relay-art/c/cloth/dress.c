// What tells who wears a coat: epaulettes, a sash, a sword belt across the chest, lace down its front edges. Each is made of a stuff of its own
// and lies on the garment as that fell, drawn taut over what stands out furthest, as buttons and a belt do. src/cloth/trim/dress.rs in C.
#include "cloth/make.h"

static const float MOSTF = 3.40282347e38f;
static const V3 FRONT = {{0.f, -1.f, 0.f}};
static const int CUT[2][2][3] = {{{0, 1, 2}, {0, 2, 3}}, {{0, 2, 1}, {0, 3, 2}}};

/// The garment without its sleeves, for what goes round the trunk; or all of it, for what lies on a shoulder. `over`: what is sewn on it,
/// collar and lapels and pockets, which stand out further than its sheet.
typedef struct { const TrimSheet *s; Bvh tree, over; Ids of; bool has; } On;
static Why on_of(const TrimSheet *s, const RGarmentTrim *t, bool trunk, On *o) {
    Mem *m = s->m;
    const ClothPattern *p = s->l->pattern;
    Flags arm = {0};
    Tri3s own = {0}, at = {0};
    *o = (On){.s = s};
    ZEROED(m, arm, p->at.n);
    if (trunk) for (size_t i = 0; i < p->arms.n; i++) AT(arm, AT(p->arms, i)) = 1;
    // The sheet may be thinner than the cloth fell: which of its faces are a sleeve's is known by what lies there.
    for (size_t i = 0; i < p->tris.n; i++) { Tri v = AT(p->tris, i); PUSH(m, own, ((Tri3){{thin3(AT(p->at, v.v[0])), thin3(AT(p->at, v.v[1])), thin3(AT(p->at, v.v[2]))}})); }
    Bvh tree = bvh_new(m, own, s->l->threads);
    for (size_t i = 0; i < s->tris.n; i++) {
        const Tri3 *v = &AT(s->tree.tris, i);
        Near k;
        bool keep = !trunk || !bvh_nearest(&tree, mul(add(add(v->p[0], v->p[1]), v->p[2]), 1.f / 3.f), 0.05f, &k);
        if (!keep) { Tri c = AT(p->tris, k.tri); keep = !(AT(arm, c.v[0]) && AT(arm, c.v[1]) && AT(arm, c.v[2])); }
        if (keep) { PUSH(m, o->of, (uint32_t)i); PUSH(m, at, *v); }
    }
    o->tree = bvh_new(m, at, s->l->threads);
    if (!t) return NULL;
    // Cuffs are the arms'.
    RGarmentTrim sewn = *t;
    Mesh more;
    sewn.faced = false;
    sewn.outfit.n = 0;
    if (trunk) sewn.cuffs = 0.;
    PLACED(trim_add_all(m, &sewn, s->l, &more));
    if (!trim_any(&more)) return NULL;
    o->has = true;
    more = mesh_triangulate(m, &more);
    o->over = bvh_new(m, mesh_tri3s(m, more.at, more.corners), s->l->threads);
    return NULL;
}
/// The way out of it by a place, and how far that is off its outer side.
static bool look(const On *o, V3 p, V3 *n, float *d) {
    Near c;
    float half;
    if (!bvh_nearest(&o->tree, p, 0.2f, &c)) return false;
    Spot at = trim_place(o->s, AT(o->of, c.tri), c.at);
    *n = trim_out(o->s, &at, &half);
    *d = dot(sub(p, c.at), *n) - half;
    return true;
}
/// Never nearer to it than `off`.
static V3 clear(const On *o, V3 p, float off) { V3 n; float d; return look(o, p, &n, &d) && d < off ? add(p, mul(n, leastf(off - d, 0.03f))) : p; }
/// Nor to what is sewn on it, seen from `out`.
static V3 above(const On *o, V3 p, V3 out, float off) {
    static const float HIGH = 0.035f;
    Hit h;
    p = clear(o, p, off);
    return o->has && bvh_ray(&o->over, add(p, mul(out, HIGH)), mul(out, -1.f), HIGH + off, &h) ? add(p, mul(out, HIGH + off - h.t)) : p;
}

// ------------------------------------------------------------------ pieces side by side on their flat cloth

static void put(TrimMade *o, Mesh one, float wide_) { o->off += wide_ + 0.02f; cloth_joined(o->m, &o->mesh, &one); }
void trim_grid(TrimMade *o, const TrimLines *g, float t, V3 out) {
    Mem *m = o->m;
    size_t n = g->n, k = AT(*g, 0).n;
    #define G(i, j) AT(AT(*g, i), j)
    Floats down = {0}, across = {0};
    float run = 0.f;
    for (size_t i = 0; i < n; i++) { if (i) run += len(sub(G(i, k / 2), G(i - 1, k / 2))); PUSH(m, down, run); }
    run = 0.f;
    for (size_t j = 0; j < k; j++) { if (j) run += len(sub(G(n / 2, j), G(n / 2, j - 1))); PUSH(m, across, run); }
    V3 a = sub(G(n / 2, k - 1), G(n / 2, 0)), b = sub(G(n / 2 + 1 < n ? n / 2 + 1 : n - 1, k / 2), G(n / 2 - 1, k / 2));
    bool turn = dot(cross(b, a), out) < 0.f, whole_ = true;
    // What goes all round is one piece, with no edge where it ends.
    for (size_t j = 0; j < k; j++) whole_ &= len(sub(G(0, j), G(n - 1, j))) < 1e-6f;
    V3s at = {0};
    Tris tris = {0};
    V2s uv = {0};
    for (size_t i = 0; i < (whole_ ? n - 1 : n); i++) for (size_t j = 0; j < k; j++) PUSH(m, at, G(i, j));
    #undef G
    for (size_t i = 0; i + 1 < n; i++) for (size_t j = 0; j + 1 < k; j++) {
        const size_t q[4][2] = {{i, j}, {i + 1, j}, {i + 1, j + 1}, {i, j + 1}};
        for (int c = 0; c < 2; c++) {
            Tri v;
            for (int e = 0; e < 3; e++) {
                const size_t *x = q[CUT[turn][c][e]];
                v.v[e] = (uint32_t)((whole_ && x[0] == n - 1 ? 0 : x[0]) * k + x[1]);
                PUSH(m, uv, ((V2){{o->off + (turn ? -AT(across, x[1]) + AT(across, k - 1) : AT(across, x[1])), AT(down, x[0])}}));
            }
            PUSH(m, tris, v);
        }
    }
    Mesh sheet = mesh_of_tris(m, at, tris);
    cloth_uv(m, &sheet, uv);
    Mesh one = cloth_thick(m, &sheet, t, (Floats){0}, false, 0.f, o->threads);
    cloth_on_it(m, &one, 1);
    put(o, one, AT(across, k - 1));
}
/// A round cord through places, `r` thick at each.
static void tube(TrimMade *o, V3s l, const float *r, size_t sides) {
    Mem *m = o->m;
    size_t n = l.n;
    V3s at = {0};
    V3 d = unit(sub(AT(l, 1), AT(l, 0))), x = unit(cross(d, fabsf(d.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
    Floats far = {0};
    PUSH(m, far, 0.f);
    for (size_t i = 0; i < n; i++) {
        d = unit(sub(AT(l, i + 1 < n ? i + 1 : n - 1), AT(l, i ? i - 1 : 0)));
        x = unit(sub(x, mul(d, dot(x, d))));
        V3 y = cross(d, x);
        for (size_t k = 0; k < sides; k++) { float a = TAUF * (float)k / (float)sides; PUSH(m, at, add(AT(l, i), add(mul(x, cosf(a) * r[i]), mul(y, sinf(a) * r[i])))); }
        if (i) { float to = AT(far, i - 1) + len(sub(AT(l, i), AT(l, i - 1))); PUSH(m, far, to); }
    }
    float round = TAUF * r[n / 2];
    Tris tris = {0};
    V2s uv = {0};
    for (size_t i = 0; i + 1 < n; i++) for (size_t k = 0; k < sides; k++) {
        const size_t q[4][2] = {{i, k}, {i, k + 1}, {i + 1, k + 1}, {i + 1, k}};
        for (int c = 0; c < 2; c++) {
            Tri v;
            for (int e = 0; e < 3; e++) { const size_t *g = q[CUT[0][c][e]]; v.v[e] = (uint32_t)(g[0] * sides + g[1] % sides); PUSH(m, uv, ((V2){{o->off + round * (float)g[1] / (float)sides, AT(far, g[0])}})); }
            PUSH(m, tris, v);
        }
    }
    for (int end = 0; end < 2; end++) for (size_t k = 1; k + 1 < sides; k++) {
        size_t i = end ? n - 1 : 0;
        const size_t c[3] = {0, end ? k : k + 1, end ? k + 1 : k};
        PUSH(m, tris, ((Tri){{(uint32_t)(i * sides + c[0]), (uint32_t)(i * sides + c[1]), (uint32_t)(i * sides + c[2])}}));
        for (int e = 0; e < 3; e++) PUSH(m, uv, ((V2){{o->off + round * (float)c[e] / (float)sides, AT(far, i)}}));
    }
    Mesh one = mesh_of_tris(m, at, tris);
    cloth_uv(m, &one, uv);
    cloth_all_faces(m, &one, "wear", 0.f);
    cloth_all_faces(m, &one, "inner", 0.f);
    cloth_all_faces(m, &one, "soft", 1.f);
    cloth_all_faces(m, &one, SEWN, WHOLE);
    cloth_on_it(m, &one, 1);
    put(o, one, round);
}
static void even_tube(TrimMade *o, V3s l, float r, size_t sides) { float all[32]; for (size_t i = 0; i < l.n && i < 32; i++) all[i] = r; tube(o, l, all, sides); }

// ------------------------------------------------------------------ round the garment

enum { M = 84, ACROSS = 13 };
/// The places across a strip at each step round, from its front to the wearer's left, and the way out there.
typedef struct { size_t across; V3 at[M][ACROSS], out[M]; } Girth;
static V3 smooth3(V3 a, V3 b, V3 c) { return unit(add(add(a, mul(b, 2.f)), c)); }
static size_t past(size_t i) { return (i + 1) % M; }
static size_t back(size_t i) { return (i + M - 1) % M; }
/// A strip round the garment in a plane by `o` that looks along `way`, `w` wide and `off` from it.
static Why girth(const On *on, V3 o, V3 way, float w, float off, size_t across, Girth *g) {
    const TrimSheet *s = on->s;
    Mem *m = s->m;
    V3 x = unit(cross(v3(0.f, 1.f, 0.f), way));
    D2s pts = {0};
    for (size_t t = 0; t < on->of.n; t++) for (int i = 0; i < 3; i++) {
        const Tri3 *v = &AT(s->tree.tris, AT(on->of, t));
        V3 p = v->p[i], q = v->p[(i + 1) % 3];
        // All that its width goes over, so that both its edges lie clear.
        const float high[3] = {-w * 0.3f, 0.f, w * 0.3f};
        for (int h = 0; h < 3; h++) {
            float a = dot(sub(p, o), way) - high[h], b = dot(sub(q, o), way) - high[h];
            if ((a > 0.f) != (b > 0.f)) { V3 c = sub(lerp(p, q, a / (a - b)), o); PUSH(m, pts, d2((double)dot(c, x), (double)c.c[1])); }
        }
    }
    if (pts.n < 8) return "there is nothing of the garment there for a sash or a belt to go round";
    D2s l = cloth_hull(m, pts);
    size_t n = l.n, first = 0;
    double best = 0.;
    for (size_t i = 0; i < n; i++) {
        D2 a = AT(l, i), b = AT(l, (i + 1) % n);
        double y = (a.c[1] + b.c[1]) / 2. + fabs(a.c[0] + b.c[0]) * 0.2;
        if (!i || order64(y, best) < 0) { best = y; first = i; }
    }
    V3s round = {0};
    Floats far = {0};
    float run = 0.f;
    for (size_t k = 0; k <= n; k++) {
        D2 q = AT(l, (first + 1 + k) % n);
        PUSH(m, round, add(o, add(mul(x, (float)q.c[0]), v3(0.f, (float)q.c[1], 0.f))));
        if (k) run += len(sub(AT(round, k), AT(round, k - 1)));
        PUSH(m, far, run);
    }
    V3 at[M], was[M], along[M];
    for (size_t i = 0; i < M; i++) {
        float d = AT(far, n) * (float)i / (float)M;
        size_t k = 0;
        while (k < far.n && AT(far, k) <= d) k++;
        k = k < 1 ? 1 : k > n ? n : k;
        at[i] = lerp(AT(round, k - 1), AT(round, k), (d - AT(far, k - 1)) / mostf(AT(far, k) - AT(far, k - 1), 1e-9f));
    }
    for (int turn = 0; turn < 4; turn++) { memcpy(was, at, sizeof at); for (size_t i = 0; i < M; i++) at[i] = mul(add(add(was[back(i)], mul(was[i], 2.f)), was[past(i)]), 0.25f); }
    for (size_t i = 0; i < M; i++) along[i] = unit(sub(at[past(i)], at[back(i)]));
    // Out by the way it goes round, leaning as the cloth under it does.
    for (size_t i = 0; i < M; i++) { V3 e = unit(cross(along[i], way)), by = e, c; float d; if (look(on, at[i], &c, &d) && dot(c, e) > 0.3f) by = c; g->out[i] = unit(add(e, by)); }
    for (int turn = 0; turn < 8; turn++) { memcpy(was, g->out, sizeof was); for (size_t i = 0; i < M; i++) g->out[i] = smooth3(was[back(i)], was[i], was[past(i)]); }
    g->across = across;
    for (size_t i = 0; i < M; i++) { V3 up = unit(cross(g->out[i], along[i])); for (size_t k = 0; k < across; k++) g->at[i][k] = add(at[i], add(mul(up, w * ((float)k / (float)(across - 1) - 0.5f)), mul(g->out[i], off))); }
    V3 row[M][ACROSS];
    for (int turn = 0; turn < 5; turn++) {
        for (size_t i = 0; i < M; i++) for (size_t k = 0; k < across; k++) row[i][k] = above(on, g->at[i][k], g->out[i], off);
        for (size_t i = 0; i < M; i++) for (size_t k = 0; k < across; k++) g->at[i][k] = lerp(row[i][k], mul(add(row[past(i)][k], row[back(i)][k]), 0.5f), 0.5f);
    }
    // Out where it must be, and beside that as far as a strap bends: not a step.
    float lift[M][ACROSS] = {{0.f}}, low[M][ACROSS];
    for (size_t i = 0; i < M; i++) for (size_t k = 0; k < across; k++) lift[i][k] = len(sub(above(on, g->at[i][k], g->out[i], off), g->at[i][k]));
    for (int turn = 0; turn < 6; turn++) {
        memcpy(low, lift, sizeof low);
        for (size_t i = 0; i < M; i++) for (size_t k = 0; k < across; k++) lift[i][k] = mostf(mostf(mostf(low[i][k], (low[past(i)][k] + low[back(i)][k]) * 0.46f), low[i][k ? k - 1 : 0] * 0.9f), low[i][k + 1 < across ? k + 1 : across - 1] * 0.9f);
    }
    for (size_t i = 0; i < M; i++) for (size_t k = 0; k < across; k++) g->at[i][k] = add(g->at[i][k], mul(g->out[i], lift[i][k]));
    return NULL;
}
static TrimLines closed(Mem *m, const Girth *g) {
    TrimLines o = {0};
    for (size_t i = 0; i <= M; i++) { V3s row = {0}; for (size_t k = 0; k < g->across; k++) PUSH(m, row, g->at[i % M][k]); PUSH(m, o, row); }
    return o;
}
/// Where a shoulder belt goes: over the wearer's right shoulder to the left hip.
static Why slung(const TrimSheet *s, const TrimBones *b, V3 *mid, V3 *way) {
    float k;
    V3 neck, arm, hip;
    PLACED(trim_size(b, &k));
    PLACED(trim_bone(b, "neck_01", &neck));
    PLACED(trim_bone(b, "upperarm_r", &arm));
    PLACED(trim_bone(b, "pelvis", &hip));
    // Beside the neck, or further out or back where its neckline is wide.
    static const float BESIDE[3] = {0.60f, 0.72f, 0.84f}, BACK[4] = {0.f, 0.02f, -0.02f, 0.045f};
    for (int i = 0; i < 12; i++) {
        Spot h;
        V3 p = v3(neck.c[0] + (arm.c[0] - neck.c[0]) * BESIDE[i / 4], (neck.c[1] + arm.c[1]) / 2.f + BACK[i % 4] * k, neck.c[2] + 0.4f * mostf(k, 1.f));
        if (!trim_hit(s, p, v3(0.f, 0.f, -1.f), &h) || !(h.at.c[2] > arm.c[2] - 0.05f * k)) continue;
        V3 low = v3(hip.c[0] + 0.17f * k, h.at.c[1], hip.c[2] - 0.01f * k);
        *mid = lerp(h.at, low, 0.5f);
        *way = unit(cross(sub(low, h.at), v3(0.f, 1.f, 0.f)));
        return NULL;
    }
    return "there is no shoulder of the garment for a sword belt";
}

// ------------------------------------------------------------------ shoulders

typedef struct { V3 c, x, y, z; float k; } Pad;
/// A stiff thing: it goes out as a whole until all of it is clear.
static V3 stiff(const Pad *p, float a, float d, float up) { return add(p->c, add(add(mul(p->x, d * cosf(a)), mul(p->y, d * sinf(a) * 0.95f)), mul(p->z, up - d * d * 5.5f / p->k))); }
static bool down_on(const TrimSheet *s, V3 neck, V3 arm, float x, V3 *out) {
    float t = withinf((x - neck.c[0]) / (arm.c[0] - neck.c[0]), 0.f, 1.f);
    Spot h;
    if (!trim_hit(s, v3(x, neck.c[1] * (1.f - t) * 0.4f + arm.c[1] * (0.6f + 0.4f * t), neck.c[2] + 0.5f), v3(0.f, 0.f, -1.f), &h)) return false;
    *out = h.at;
    return true;
}
/// A strap of braid from the collar to the point of the shoulder, and on an epaulette a pad there with bullion round it.
static Why shoulder(const TrimBones *body, float side, bool full, bool over, const On *on, TrimMade *o) {
    enum { N = 12, R = 30, STRANDS = 35 };
    static const char NONE[] = "there is no shoulder of the garment for an epaulette";
    const TrimSheet *s = on->s;
    Mem *m = s->m;
    float k, d;
    V3 neck, arm, q, n;
    PLACED(trim_size(body, &k));
    PLACED(trim_bone(body, "neck_01", &neck));
    PLACED(trim_bone(body, side > 0.f ? "upperarm_l" : "upperarm_r", &arm));
    float lies = over && side < 0.f ? 0.0145f : 0.005f, a = neck.c[0] + (arm.c[0] - neck.c[0]) * 0.46f, b = arm.c[0] + side * (full ? 0.004f : 0.012f) * k, from = 0.f;
    // From where there is cloth beside the neck.
    int i0 = 0;
    for (; i0 < 30; i0++) { from = a + (b - a) * (float)i0 / 40.f; if (down_on(s, neck, arm, from, &q)) break; }
    if (i0 == 30) return NONE;
    a = from + side * 0.012f * k;
    V3 mid[N + 1], out[N + 1], was[N + 1];
    size_t many = 0;
    for (size_t i = 0; i <= N; i++) if (down_on(s, neck, arm, a + (b - a) * (float)i / (float)N, &q)) mid[many++] = q;
    if (many <= N) return cloth_why(m, "%s: cloth at %zu of %d places", NONE, many, N + 1);
    for (size_t i = 0; i <= N; i++) out[i] = look(on, mid[i], &n, &d) ? n : v3(0.f, 0.f, 1.f);
    for (int turn = 0; turn < 8; turn++) { memcpy(was, out, sizeof out); for (size_t i = 0; i <= N; i++) out[i] = smooth3(was[i ? i - 1 : 0], was[i], was[i < N ? i + 1 : N]); }
    for (size_t i = 0; i <= N; i++) mid[i] = add(mid[i], mul(out[i], lies));
    // Stiff: straight from one thing that stands out to the next.
    for (int turn = 0; turn < 30; turn++) {
        memcpy(was, mid, sizeof mid);
        for (size_t i = 1; i < N; i++) { float by = dot(sub(mul(add(was[i - 1], was[i + 1]), 0.5f), was[i]), out[i]); if (by > 0.f) mid[i] = add(was[i], mul(out[i], by * 0.8f)); }
    }
    #define ALONG(i) unit(sub(mid[(i) < N ? (i) + 1 : N], mid[(i) ? (i) - 1 : 0]))
    #define SIDEWAYS(i) unit(cross(out[i], ALONG(i)))
    float wide_ = (full ? 0.030f : 0.022f) * k;
    TrimLines board = {0};
    for (size_t i = 0; i <= N; i++) {
        // Rounded at the collar, where its button is.
        float e = mostf(1.f - (float)i / 2.f, 0.f), w = wide_ * (1.f - e * e * 0.6f);
        V3s row = {0};
        for (int j = 0; j < 7; j++) { float x = ((float)j / 3.f - 1.f) * w; PUSH(m, row, clear(on, add(mid[i], add(mul(SIDEWAYS(i), x), mul(out[i], -x * x * 4.f / k))), lies * 0.7f)); }
        PUSH(m, board, row);
    }
    trim_grid(o, &board, 0.0045f, out[N / 2]);
    if (!full) return NULL;
    Pad p = {mid[N], ALONG((size_t)N), SIDEWAYS((size_t)N), out[N], k};
    #undef ALONG
    #undef SIDEWAYS
    float r = 0.052f * k, up = 0.f;
    for (int i = 0; i < 48; i++) if (look(on, stiff(&p, TAUF * (float)i / 24.f, r * (i < 24 ? 1.f : 0.55f), 0.f), &n, &d)) up = mostf(up, lies - d);
    up = leastf(up, 0.02f);
    TrimLines pad = {0};
    for (int i = 0; i <= R; i++) {
        V3s row = {0};
        for (int j = 0; j < 6; j++) PUSH(m, row, add(stiff(&p, TAUF * (float)i / (float)R, r * (0.02f + 0.98f * (float)j / 5.f), up), mul(p.z, 0.004f)));
        PUSH(m, pad, row);
    }
    trim_grid(o, &pad, 0.004f, p.z);
    V3s round = {0};
    float thick[27];
    for (int i = 0; i <= 26; i++) {
        PUSH(m, round, add(stiff(&p, ((float)i / 26.f - 0.5f) * 4.3f, r * 0.94f, up), mul(p.z, 0.006f)));
        thick[i] = 0.0078f * k * (0.45f + 0.55f * sqrtf(mostf(sinf(PIF * (float)i / 26.f), 0.f)));
    }
    tube(o, round, thick, 8);
    for (int i = 0; i < STRANDS; i++) {
        float e = ((float)i / (float)(STRANDS - 1) - 0.5f) * 3.9f;
        V3 at = add(stiff(&p, e, r * 1.f, up), mul(p.z, 0.001f)), way = unit(sub(stiff(&p, e, r * 1.15f, up), at));
        V3s l = {0};
        float fine[5];
        for (int j = 0; j <= 4; j++) {
            fine[j] = (j ? 0.0031f : 0.0026f) * k;
            if (j) {
                way = unit(add(way, v3(0.f, 0.f, -0.32f)));
                at = clear(on, add(at, mul(way, 0.0125f * k)), 0.0045f);
                if (look(on, at, &n, &d) && d < 0.012f) way = unit(sub(way, mul(n, dot(way, n))));
            }
            PUSH(m, l, at);
        }
        tube(o, l, fine, 4);
    }
    return NULL;
}

// ------------------------------------------------------------------ a sash, braces

static float luck917(uint32_t a, uint32_t b) { return luck(a, b, 917); }
/// A broad strip of silk round the waist, bunched, knotted on the left side, its two ends hanging with a fringe.
static Why sash(float lies, const On *on, const TrimBones *body, float w, TrimMade *o) {
    Mem *m = on->s->m;
    float k;
    V3 hip, spine;
    PLACED(trim_size(body, &k));
    PLACED(trim_bone(body, "pelvis", &hip));
    float z = trim_bone(body, "spine_01", &spine) ? hip.c[2] + 0.08f * k : spine.c[2] + 0.015f * k;
    Girth *g = ONE(m, Girth);
    PLACED(girth(on, v3(hip.c[0], hip.c[1], z), unit(v3(0.f, -0.06f, 1.f)), w, lies, ACROSS, g));
    const size_t knot = M * 17 / 100;
    for (size_t i = 0; i < M; i++) {
        // Bunched where it is knotted, and from there its folds run round, each for itself.
        size_t to = (i + M - knot) % M, fro = (knot + M - i) % M;
        float d = (float)(to < fro ? to : fro) / (float)M, by = d / 0.10f, narrow_ = 1.f - 0.42f * expf(-(by * by)), a = TAUF * (float)i / (float)M;
        V3 mid = g->at[i][6];
        for (int j = 0; j < ACROSS; j++) {
            float v = (float)j / 12.f, fold = sinf(TAUF * (3.1f * v + 0.35f * sinf(a + luck917(1, 1) * 6.f) + 0.22f * sinf(2.f * a + 2.f))) * 0.5f + 0.5f, e = 2.f * v - 1.f, e2 = e * e;
            g->at[i][j] = add(add(mid, mul(sub(g->at[i][j], mid), narrow_)), mul(g->out[i], 0.0075f * k * fold * (1.f - e2 * (e2 * e2))));
        }
    }
    TrimLines all = closed(m, g);
    trim_grid(o, &all, 0.0014f, FRONT);
    V3 at = g->at[knot][6], out = g->out[knot], left = unit(cross(v3(0.f, 0.f, 1.f), out));
    for (int side = 0; side < 2; side++) {
        enum { ROWS = 16 };
        float e = side ? -1.f : 1.f, long_ = side ? 0.27f : 0.34f, half = 0.036f * k;
        V3 c = add(add(at, mul(left, e * 0.012f * k)), mul(out, 0.006f)), way = unit(v3(left.c[0] * e * 0.3f, left.c[1] * e * 0.3f, -1.f));
        TrimLines l = {0};
        for (int i = 0; i <= ROWS; i++) {
            float v = (float)i / (float)ROWS, wide_ = half * (0.32f + 0.68f * powf(leastf(v * 2.2f, 1.f), 0.7f));
            V3s row = {0};
            for (int j = 0; j < 9; j++) {
                float x = (float)j / 4.f - 1.f;
                V3 q = above(on, add(c, mul(left, x * wide_)), out, 0.005f);
                PUSH(m, row, add(q, mul(out, (0.004f + 0.008f * (0.35f + v * 0.65f) * (sinf(x * 5.2f + e + v * 0.9f) * 0.5f + 0.5f)) * k)));
            }
            PUSH(m, l, row);
            way = unit(v3(way.c[0] * 0.8f, way.c[1] * 0.8f, -1.f));
            c = clear(on, add(c, mul(way, long_ * k / (float)ROWS)), 0.004f);
        }
        trim_grid(o, &l, 0.0014f, out);
        V3s end = AT(l, ROWS);
        for (uint32_t j = 0; j < 17; j++) {
            size_t x = j / 2;
            V3 p = lerp(AT(end, x), AT(end, x + 1 < 8 ? x + 1 : 8), j % 2 ? 0.5f : 0.f);
            float sway = (luck917(j, 3) - 0.5f) * 0.010f;
            V3s thread = {0};
            PUSH(m, thread, add(p, v3(0.f, 0.f, 0.004f)));
            PUSH(m, thread, add(p, v3(left.c[0] * sway * 0.4f, left.c[1] * sway * 0.4f, -0.018f * k)));
            PUSH(m, thread, add(p, v3(left.c[0] * sway, left.c[1] * sway, -0.045f * k)));
            const float r[3] = {0.0020f * k, 0.0024f * k, 0.0030f * k};
            tube(o, thread, r, 4);
        }
    }
    // The knot: a turn of the silk over itself.
    TrimLines turn = {0};
    for (int i = 0; i <= 14; i++) {
        float a = ((float)i / 14.f - 0.5f) * PIF * 1.25f;
        V3s row = {0};
        for (int j = 0; j < 7; j++) {
            float x = (float)j / 3.f - 1.f;
            PUSH(m, row, add(at, add(add(mul(left, x * 0.024f * k * (0.75f + 0.25f * cosf(a))), v3(0.f, 0.f, sinf(a) * 0.036f * k)), mul(out, (0.004f + 0.024f * mostf(cosf(a), -0.2f) + 0.003f * sinf(x * 6.f + a)) * k))));
        }
        PUSH(m, turn, row);
    }
    trim_grid(o, &turn, 0.0014f, out);
    return NULL;
}
/// Two straps from the front of the waist over the shoulders, that cross behind.
static Why braces(const On *on, const TrimBones *body, float w, TrimMade *o) {
    enum { N = 64 };
    Mem *m = on->s->m;
    float k, d;
    V3 neck, arm, hip, n;
    PLACED(trim_size(body, &k));
    PLACED(trim_bone(body, "neck_01", &neck));
    PLACED(trim_bone(body, "upperarm_l", &arm));
    PLACED(trim_bone(body, "pelvis", &hip));
    float low = hip.c[2] + 0.075f * k, reach = fabsf(arm.c[0] - neck.c[0]) * 0.60f;
    for (int turn_ = 0; turn_ < 2; turn_++) {
        float side = turn_ ? -1.f : 1.f;
        // Its way from side to side is given, and it is drawn tight up and down.
        V3 l[N + 1], was[N + 1], out[N + 1], g[N + 1][5];
        for (size_t i = 0; i <= N; i++) {
            float t = (float)i / (float)N, a = PIF * t, v = (t - 0.5f) * 2.f, x;
            if (t < 0.5f) x = 0.085f * k + (reach - 0.085f * k) * powf(t * 2.f, 1.4f); else x = reach + (-0.055f * k - reach) * (v * v * (3.f - 2.f * v));
            float c = cosf(a);
            l[i] = v3(neck.c[0] + side * x, neck.c[1] - 0.24f * k * copysignf(1.f, c) * powf(fabsf(c), 0.3f), low + (neck.c[2] + 0.16f * k - low) * powf(mostf(sinf(a), 0.f), 0.45f));
        }
        for (int turn = 0; turn < 900; turn++) {
            memcpy(was, l, sizeof l);
            for (size_t i = 1; i < N; i++) {
                V3 mid = mul(add(was[i - 1], was[i + 1]), 0.5f);
                l[i] = clear(on, v3(was[i].c[0], was[i].c[1] + (mid.c[1] - was[i].c[1]) * 0.9f, was[i].c[2] + (mid.c[2] - was[i].c[2]) * 0.9f), 0.0045f);
                l[i].c[0] = was[i].c[0];
            }
            l[0].c[1] = l[1].c[1];
            l[N].c[1] = l[N - 1].c[1];
        }
        for (size_t i = 0; i <= N; i++) out[i] = look(on, l[i], &n, &d) ? n : FRONT;
        for (int turn = 0; turn < 24; turn++) { memcpy(was, out, sizeof out); for (size_t i = 0; i <= N; i++) out[i] = smooth3(was[i ? i - 1 : 0], was[i], was[i < N ? i + 1 : N]); }
        // Stiff across: it lies on the highest of what is under it, all its width alike, and comes down from there slowly.
        float up[N + 1], high[N + 1];
        for (size_t i = 0; i <= N; i++) {
            V3 a = unit(cross(out[i], unit(sub(l[i < N ? i + 1 : N], l[i ? i - 1 : 0]))));
            up[i] = 0.f;
            for (int j = 0; j < 5; j++) { g[i][j] = add(l[i], mul(a, w * ((float)j / 4.f - 0.5f))); up[i] = mostf(up[i], dot(sub(above(on, g[i][j], out[i], side < 0.f && i > N * 3 / 4 ? 0.0075f : 0.0035f), g[i][j]), out[i])); }
            up[i] = leastf(up[i], 0.03f);
        }
        for (size_t i = 0; i <= N; i++) { high[i] = 0.f; for (size_t j = i < 2 ? 0 : i - 2; j < i + 3 && j <= N; j++) high[i] = mostf(high[i], up[j]); }
        for (int turn = 0; turn < 3; turn++) { memcpy(up, high, sizeof up); for (size_t i = 0; i <= N; i++) high[i] = (up[i ? i - 1 : 0] + 2.f * up[i] + up[i < N ? i + 1 : N]) / 4.f; }
        TrimLines all = {0};
        for (size_t i = 0; i <= N; i++) { V3s row = {0}; for (int j = 0; j < 5; j++) PUSH(m, row, add(g[i][j], mul(out[i], high[i]))); PUSH(m, all, row); }
        trim_grid(o, &all, 0.0026f, out[N / 4]);
    }
    return NULL;
}

// ------------------------------------------------------------------ a lacing

typedef struct { V3 a, b, n; } Pair;
LIST(Pair, Pairs);
static bool eyelet(const TrimSheet *s, const TrimLines *edge, V3 neck, float k, float z, float side, Spot *out) {
    if (edge->n < 2) return trim_hit(s, v3(neck.c[0] + side * 0.024f * k, neck.c[1] - 1.f, z), v3(0.f, 1.f, 0.f), out);
    V3s l = AT(*edge, side > 0.f ? edge->n - 1 : 0);
    V3 p = AT(l, 0);
    for (size_t i = 1; i < l.n; i++) if (rank(fabsf(AT(l, i).c[2] - z)) < rank(fabsf(p.c[2] - z))) p = AT(l, i);
    return fabsf(p.c[2] - z) < 0.03f && trim_nearest(s, v3(p.c[0] + side * 0.012f * k, p.c[1] - 0.004f, z), out);
}
static bool outfitted(const RGarmentTrim *t, const char *what) { if (t) for (size_t i = 0; i < t->outfit.n; i++) if (recipe_is(AT(t->outfit, i).a, what)) return true; return false; }
static V3s bridge(Mem *m, V3 a, V3 b, V3 n, float up) { V3s o = {0}; for (int i = 0; i <= 6; i++) { float t = (float)i / 6.f; PUSH(m, o, add(lerp(a, b, t), mul(n, up * sinf(PIF * t)))); } return o; }
/// A lace drawn crosswise down the front, from eyelet to eyelet, tied below.
static Why lacing(const TrimSheet *s, const RGarmentTrim *t, const TrimBones *body, TrimMade *o) {
    Mem *m = s->m;
    float k;
    V3 neck, hip;
    PLACED(trim_size(body, &k));
    PLACED(trim_bone(body, "neck_01", &neck));
    PLACED(trim_bone(body, "pelvis", &hip));
    TrimLines edge = trim_edges(s);
    // A sash covers its lower end.
    float step = 0.030f * k, z = neck.c[2] - 0.02f * k, foot = hip.c[2] + (outfitted(t, "sash") ? 0.30f : 0.055f) * k;
    Pairs rows = {0};
    for (; z > foot; z -= step) {
        Spot a, b;
        if (!eyelet(s, &edge, neck, k, z, 1.f, &a) || !eyelet(s, &edge, neck, k, z, -1.f, &b)) continue;
        if (rows.n >= 2 && !(len(sub(AT(rows, rows.n - 1).a, a.at)) < step * 2.f)) continue;
        float h, g;
        V3 n = trim_out(s, &a, &h), e = trim_out(s, &b, &g);
        PUSH(m, rows, ((Pair){add(a.at, mul(n, h + 0.0022f)), add(b.at, mul(e, g + 0.0022f)), unit(add(n, e))}));
    }
    if (rows.n < 3) return "there is no front long enough for a lacing";
    float r = 0.0021f * k;
    for (size_t i = 0; i + 1 < rows.n; i++) {
        Pair a = AT(rows, i), b = AT(rows, i + 1);
        even_tube(o, bridge(m, a.a, b.b, a.n, 0.004f), r, 5);
        even_tube(o, bridge(m, a.b, b.a, a.n, 0.0075f), r, 5);
    }
    // An eyelet at each.
    for (size_t i = 0; i < rows.n; i++) for (int e = 0; e < 2; e++) {
        Pair a = AT(rows, i);
        V3 p = e ? a.b : a.a, x = unit(cross(v3(0.f, 0.f, 1.f), a.n)), y = cross(a.n, x);
        V3s c = {0};
        for (int j = 0; j <= 10; j++) { float q = TAUF * (float)j / 10.f; PUSH(m, c, add(p, add(add(mul(x, cosf(q) * 0.0046f * k), mul(y, sinf(q) * 0.0046f * k)), mul(a.n, -0.0012f)))); }
        even_tube(o, c, 0.0013f * k, 4);
    }
    // A bow at its lower end.
    Pair e = AT(rows, rows.n - 1);
    V3 c = add(lerp(e.a, e.b, 0.5f), mul(e.n, 0.006f)), x = unit(cross(v3(0.f, 0.f, 1.f), e.n));
    for (int i = 0; i < 2; i++) {
        float side = i ? -1.f : 1.f;
        V3s loop = {0}, end = {0};
        for (int j = 0; j <= 14; j++) { float q = TAUF * (float)j / 14.f, far = (1.f - cosf(q)) / 2.f; PUSH(m, loop, add(c, add(mul(x, side * 0.040f * k * far), v3(0.f, e.n.c[1] * 0.004f, (-0.026f * far + 0.010f * sinf(q)) * k)))); }
        even_tube(o, loop, r, 5);
        for (int j = 0; j <= 8; j++) {
            float q = (float)j / 8.f, d;
            V3 p = add(c, add(mul(x, side * (0.012f + 0.020f * q) * sqrtf(q) * k), v3(0.f, 0.f, -0.095f * q * k)));
            Spot h;
            if (trim_hit(s, v3(p.c[0], p.c[1] - 0.1f, p.c[2]), v3(0.f, 1.f, 0.f), &h)) { V3 n = trim_out(s, &h, &d); p = add(h.at, mul(n, d + 0.003f)); }
            PUSH(m, end, p);
        }
        even_tube(o, end, r, 5);
    }
    return NULL;
}

// ------------------------------------------------------------------ an underskirt, patches

/// The frilled edge of what is worn under a skirt, seen below its hem.
static Why underskirt(const TrimSheet *s, const TrimBones *body, TrimMade *o) {
    Mem *m = s->m;
    float k;
    V3 foot, mid = v3(0.f, 0.f, 0.f);
    PLACED(trim_size(body, &k));
    PLACED(trim_bone(body, "foot_l", &foot));
    TrimLines all = trim_lines(s, "hem");
    V3s l = {0};
    for (size_t i = 0; i < all.n; i++) if (AT(all, i).n >= l.n) l = AT(all, i);
    if (l.n <= 12) return "an underskirt shows under a hem, and this garment has none";
    for (size_t i = 0; i < l.n; i++) mid = add(mid, AT(l, i));
    mid = mul(mid, 1.f / (float)l.n);
    Floats far = {0};
    float run = 0.f;
    for (size_t i = 0; i < l.n; i++) { if (i) run += len(sub(AT(l, i), AT(l, i - 1))); PUSH(m, far, run); }
    size_t n = place((double)(run / 0.011f));
    n = n < 60 ? 60 : n > 260 ? 260 : n;
    // Not into the ground.
    float folds = roundf(run / (0.042f * k)), show = mostf(leastf(0.052f * k, mid.c[2] - (foot.c[2] - 0.085f * k)), 0.012f);
    TrimLines g = {0};
    for (size_t i = 0; i <= n; i++) {
        float d = run * (float)(i % n) / (float)n, a = TAUF * folds * (float)(i % n) / (float)n;
        size_t j = 0;
        while (j < far.n && AT(far, j) <= d) j++;
        j = j < 1 ? 1 : j > l.n - 1 ? l.n - 1 : j;
        V3 p = lerp(AT(l, j - 1), AT(l, j), (d - AT(far, j - 1)) / mostf(AT(far, j) - AT(far, j - 1), 1e-9f)), out = unit(v3(p.c[0] - mid.c[0], p.c[1] - mid.c[1], 0.f));
        V3s row = {0};
        for (int r = 0; r < 7; r++) {
            float v = (float)r / 6.f, down = -0.045f * k + (show + 0.045f * k) * v;
            PUSH(m, row, add(p, add(mul(out, -0.013f * k + 0.006f * k * v * v * sinf(a + 0.8f * sinf(a * 0.27f))), v3(0.f, 0.f, -down))));
        }
        PUSH(m, g, row);
    }
    V3 at = AT(AT(g, n / 2), 3);
    trim_grid(o, &g, 0.0012f, unit(v3(at.c[0] - mid.c[0], at.c[1] - mid.c[1], 0.f)));
    return NULL;
}
typedef struct { Spot at; V2 up; float w, h, high, edge; int side; } Mended;
/// Cut by eye: no side of it quite straight or square to the next.
static float mend_by(const Mended *b, int side, V2 u) {
    float d[2] = {u.c[0] - b->at.uv.c[0], u.c[1] - b->at.uv.c[1]}, q = d[0] * b->up.c[1] - d[1] * b->up.c[0], r = d[0] * b->up.c[0] + d[1] * b->up.c[1];
    return side == 0 ? b->w - q + r * 0.07f : side == 1 ? b->w + q + r * 0.04f : side == 2 ? b->h - r + q * 0.09f : b->h + r - q * 0.05f;
}
static float mend_side(const void *of, V3 at, V2 u) { const Mended *b = of; (void)at; return mend_by(b, b->side, u); }
static float mend_high(const void *of, V3 at, V2 u) { const Mended *b = of; (void)at; float in = MOSTF; for (int i = 0; i < 4; i++) in = leastf(in, mend_by(b, i, u)); return b->high * trim_rounded(in, b->edge); }
typedef struct { V3 p, way; float w, h, askew; } Hole;
/// Pieces of another cloth sewn over holes, where clothes wear through: a knee and a thigh, an elbow and a side, the lap of a skirt.
static Why patches(const TrimSheet *s, const TrimBones *b, TrimMade *o) {
    float k;
    PLACED(trim_size(b, &k));
    static const V3 AHEAD = {{0.f, 1.f, 0.f}};
    bool waist = false;
    for (size_t i = 0; i < s->l->pattern->lines.n; i++) waist |= named(AT(s->l->pattern->lines, i).name, "waist");
    Hole all[5];
    int many;
    if (waist) {
        V3 knee, hip, low;
        PLACED(trim_bone(b, "calf_r", &knee));
        PLACED(trim_bone(b, "thigh_l", &hip));
        PLACED(trim_bone(b, "calf_l", &low));
        many = 3;
        all[0] = (Hole){add(knee, v3(0.f, 0.f, 0.012f * k)), AHEAD, 0.098f, 0.112f, 0.10f};
        all[1] = (Hole){add(lerp(hip, low, 0.52f), v3(0.022f * k, 0.f, 0.f)), AHEAD, 0.070f, 0.082f, -0.22f};
        all[2] = (Hole){add(hip, v3(-0.03f * k, 0.f, -0.05f * k)), FRONT, 0.10f, 0.085f, 0.14f};
    } else {
        V3 elbow, side, hip;
        PLACED(trim_bone(b, "lowerarm_l", &elbow));
        PLACED(trim_bone(b, "upperarm_r", &side));
        PLACED(trim_bone(b, "pelvis", &hip));
        many = 5;
        all[0] = (Hole){add(elbow, v3(-0.01f * k, 0.f, 0.01f * k)), FRONT, 0.080f, 0.095f, 0.7f};
        all[1] = (Hole){v3(side.c[0] * 0.62f, 0.f, hip.c[2] + 0.16f * k), AHEAD, 0.078f, 0.070f, -0.16f};
        all[2] = (Hole){v3(side.c[0] * 0.5f, 0.f, hip.c[2] - 0.26f * k), AHEAD, 0.105f, 0.120f, 0.13f};
        all[3] = (Hole){v3(-side.c[0] * 0.5f, 0.f, hip.c[2] - 0.40f * k), AHEAD, 0.085f, 0.080f, -0.2f};
        all[4] = (Hole){v3(-side.c[0] * 0.55f, 0.f, side.c[2] - 0.13f * k), FRONT, 0.085f, 0.10f, 0.2f};
    }
    for (int i = 0; i < many; i++) {
        Hole h = all[i];
        Mended e = {.w = h.w * k / 2.f, .h = h.h * k / 2.f, .high = mostf(s->l->t, 0.0016f) * 0.7f, .edge = s->edge};
        if (!trim_hit(s, sub(h.p, mul(h.way, 0.6f)), h.way, &e.at)) continue;
        V2 u = trim_upright(s, &e.at);
        float q = sinf(h.askew), c = cosf(h.askew);
        e.up = (V2){{u.c[0] * c - u.c[1] * q, u.c[0] * q + u.c[1] * c}};
        TrimPatch one = trim_patch(s, trim_round(s, &e.at, hypotf(e.w, e.h) * 1.4f));
        for (e.side = 0; e.side < 4; e.side++) trim_cut(s->m, &one, mend_side, &e, 0.f, true);
        for (e.side = 0; e.side < 4; e.side++) trim_cut(s->m, &one, mend_side, &e, s->edge, false);
        trim_lift(&one, mend_high, &e);
        // Across a seam only half of it would be there.
        if (one.tris.n > 1) put(o, trim_mesh(s->m, &one, s->l->t), 0.f);
    }
    return trim_any(&o->mesh) ? NULL : "there is no place on this garment for patches";
}

// ------------------------------------------------------------------ all of them, by name

typedef struct { V3s line; float w, end, high; } Lace;
static float lace_in(const void *of, V3 at, V2 u) { const Lace *l = of; (void)u; return l->w - trim_from_line(l->line, at); }
static float lace_end(const void *of, V3 at, V2 u) { const Lace *l = of; (void)u; return l->end - at.c[2]; }
static float lace_high(const void *of, V3 at, V2 u) { const Lace *l = of; (void)at; (void)u; return l->high; }
static void laced(const TrimSheet *s, const char *name, float w, float end, TrimMade *o) {
    TrimLines all = trim_lines(s, name);
    for (size_t i = 0; i < all.n; i++) {
        Lace l = {AT(all, i), w, end, mostf(s->l->t, 0.0016f) * 0.7f};
        TrimPatch p = trim_patch(s, trim_by(s, l.line, w * 2.f));
        trim_cut(s->m, &p, lace_in, &l, 0.f, true);
        trim_cut(s->m, &p, lace_end, &l, 0.f, true);
        trim_lift(&p, lace_high, &l);
        // On the outer side alone: round the edge it would share points with the cloth.
        FILL(p.rim, 0);
        if (p.tris.n) put(o, trim_mesh(s->m, &p, s->l->t), 0.f);
    }
}
static Why plate(const TrimSheet *s, const RGarmentTrim *t, const TrimBones *body, float w, Mesh *out) {
    Mem *m = s->m;
    V3 at, way;
    On on;
    PLACED(slung(s, body, &at, &way));
    PLACED(on_of(s, t, true, &on));
    Girth *g = ONE(m, Girth);
    PLACED(girth(&on, at, way, w, 0.0035f, 5, g));
    // On the breast, where the belt passes the middle.
    size_t i = 0;
    float best = 0.f;
    bool any = false;
    for (size_t k = 0; k < M; k++) if (g->out[k].c[1] < 0.f) { float d = fabsf(g->at[k][2].c[2] - at.c[2] - 0.06f); if (!any || rank(d) < rank(best)) { best = d; i = k; any = true; } }
    V3 up = unit(sub(g->at[i][4], g->at[i][0])), along = unit(sub(g->at[past(i)][2], g->at[back(i)][2])), z = unit(cross(along, up));
    if (dot(z, g->out[i]) < 0.f) z = mul(z, -1.f);
    V3 x = cross(up, z);
    double r = (double)w * 0.62;
    const D2 prof[7] = {{{0., 0.}}, {{r, 0.}}, {{r, 0.0015}}, {{r * 0.93, 0.0026}}, {{r * 0.86, 0.0018}}, {{r * 0.6, 0.0030}}, {{0., 0.0042}}};
    D2s p = {0};
    Ids rim = {0};
    for (int k = 0; k < 7; k++) PUSH(m, p, prof[k]);
    PUSH(m, rim, 2);
    PUSH(m, rim, 3);
    Mesh disc;
    PLACED(cloth_lathe(m, p, 28, rim, s->l->threads, &disc));
    return trim_put(m, &disc, add(g->at[i][2], mul(z, 0.0045f)), mul(x, 1.25f), up, z, out);
}
Why trim_dress(const TrimSheet *s, Text what, float w, const RGarmentTrim *t, Mesh *out) {
    Mem *m = s->m;
    TrimBones body = {0};
    TrimMade o = {.m = m, .threads = s->l->threads};
    On on;
    PLACED(trim_bones(m, s->l, &body));
    if (recipe_is(what, "facing")) {
        if (!t) return "a facing goes on a garment with a collar, lapels or cuffs";
        RGarmentTrim own = {.collar = t->collar, .lapels = t->lapels, .cuffs = t->cuffs, .under = t->under};
        PLACED(trim_add_all(m, &own, s->l, out));
        return trim_any(out) ? NULL : "there is no collar, lapel or cuff on this garment for a facing";
    }
    if (recipe_is(what, "lace")) {
        // Down the two front edges from where the lapels end, and round the hem of what has none open.
        float end = MOSTF;
        if (t && t->lapels > 0.) {
            TrimLines e = trim_edges(s);
            if (e.n) { float lo = MOSTF, hi = -MOSTF; V3s l = AT(e, 0); for (size_t i = 0; i < l.n; i++) { lo = leastf(lo, AT(l, i).c[2]); hi = mostf(hi, AT(l, i).c[2]); } end = lapel_ends(lo, hi) - 0.004f; }
        }
        laced(s, s->l->wear->open.is ? "front" : "hem", w, end, &o);
        // A gown has it at the neck and the wrists too, narrower.
        if (recipe_is(s->l->wear->kind, "dress")) { laced(s, "neck", w * 0.55f, end, &o); laced(s, "cuff", w * 0.55f, end, &o); }
    } else if (recipe_is(what, "epaulettes") || recipe_is(what, "cords")) {
        PLACED(on_of(s, t, false, &on));
        for (int side = 0; side < 2; side++) PLACED(shoulder(&body, side ? -1.f : 1.f, recipe_is(what, "epaulettes"), outfitted(t, "baldric"), &on, &o));
    } else if (recipe_is(what, "baldric")) {
        V3 at, way;
        PLACED(slung(s, &body, &at, &way));
        PLACED(on_of(s, t, true, &on));
        Girth *g = ONE(m, Girth);
        PLACED(girth(&on, at, way, w, 0.0035f, 5, g));
        TrimLines all = closed(m, g);
        trim_grid(&o, &all, 0.003f, FRONT);
    } else if (recipe_is(what, "plate")) return plate(s, t, &body, w, out);
    else if (recipe_is(what, "sash")) { PLACED(on_of(s, t, true, &on)); PLACED(sash(outfitted(t, "baldric") ? 0.0175f : 0.0035f, &on, &body, w, &o)); }
    else if (recipe_is(what, "braces")) { PLACED(on_of(s, t, true, &on)); PLACED(braces(&on, &body, w, &o)); }
    else if (recipe_is(what, "lacing")) PLACED(lacing(s, t, &body, &o));
    else if (recipe_is(what, "underskirt")) PLACED(underskirt(s, &body, &o));
    else if (recipe_is(what, "patches")) PLACED(patches(s, &body, &o));
    else return cloth_why(m, "nothing called %s goes on a garment; there is facing, lace, epaulettes, cords, baldric, plate, sash, braces, lacing, underskirt, patches", rig_quoted(m, cloth_why(m, "%.*s", (int)what.n, what.p)));
    if (!trim_any(&o.mesh)) return cloth_why(m, "there is no place on this garment for %.*s", (int)what.n, what.p);
    *out = o.mesh;
    return NULL;
}
