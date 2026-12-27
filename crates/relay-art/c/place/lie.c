// What stands in a place, looked for by rays; copies by the squares they are in; turns.
#include "place/lie.h"

double stead_scale(const Xf *x) { double o = -0.; for (int r = 0; r < 3; r++) o += x->m[r][0] * x->m[r][0]; return sqrt(o); }
/// What it was turned and scaled by, taken back.
static V3 back(const Xf *x, V3 d) {
    double k = stead_scale(x), k2 = k * k; V3 o;
    for (int c = 0; c < 3; c++) { double s = -0.; for (int r = 0; r < 3; r++) s += x->m[r][c] * (double)d.c[r]; o.c[c] = (float)(s / k2); }
    return o;
}
static bool all(void *of, const Met *m) { (void)of; (void)m; return true; }
bool stead_first(const Stood *s, V3 o, V3 d, float far, Met *out) {
    V3 at;
    for (int k = 0; k < 3; k++) at.c[k] = (float)((double)o.c[k] - s->xf.m[k][3]);
    return wide_first(&s->own->tree, 0, back(&s->xf, at), back(&s->xf, d), far, all, NULL, out);
}
Tri3 stead_tri(const Stood *s, size_t i) { Tri3 t = AT(s->own->tris, i); for (int k = 0; k < 3; k++) t.p[k] = xf_point(&s->xf, t.p[k]); return t; }
bool stead_top(const Stood *s, double x, double y, float *z, V3 *way) {
    Met h;
    if (!stead_first(s, v3((float)x, (float)y, 20000.f), v3(0.f, 0.f, -1.f), 40000.f, &h)) return false;
    Tri3 t = stead_tri(s, h.tri);
    V3 p = add(t.p[0], add(mul(sub(t.p[1], t.p[0]), h.u), mul(sub(t.p[2], t.p[0]), h.v)));
    *z = p.c[2];
    if (way) { V3 n = unit(side_of(&t)); *way = n.c[2] < 0.f ? mul(n, -1.f) : n; }
    return true;
}
/// So many ways all round.
enum { WAYS = 14 };
static V3 way_of(int i) {
    float z = 1.f - ((float)i + 0.5f) / (float)WAYS * 2.f, a = (float)i * 2.399963f, r = sqrtf(1.f - z * z);
    return v3(r * cosf(a), r * sinf(a), z);
}
bool stead_inside(const Stood *s, V3 p) {
    int n = 0; Met h;
    for (int i = 0; i < WAYS; i++) { V3 d = way_of(i); if (stead_first(s, p, d, 2000.f, &h)) { Tri3 t = stead_tri(s, h.tri); n += dot(side_of(&t), d) > 0.f; } }
    return n >= 12;
}
bool stead_near(const Stood *s, V3 p, float d) { Met h; for (int i = 0; i < WAYS; i++) if (stead_first(s, add(p, v3(0.f, 0.f, 0.05f)), way_of(i), d, &h)) return true; return false; }

static size_t cell_of(const Squares *n, Cell c) { return noise_hash(c.c[0], c.c[1], c.c[2], 0x31) & (n->heads.n - 1); }
void stead_net_put(Mem *m, Squares *n, Cell at) {
    if (n->at.n >= n->heads.n) {
        size_t many = n->heads.n ? n->heads.n * 2 : 64;
        n->heads = (Ids){0};
        SIZED(m, n->heads, many);
        FILL(n->heads, UINT32_MAX);
        for (size_t i = 0; i < n->at.n; i++) { size_t h = cell_of(n, n->at.p[i]); n->next.p[i] = n->heads.p[h]; n->heads.p[h] = (uint32_t)i; }
    }
    size_t h = cell_of(n, at);
    PUSH(m, n->next, n->heads.p[h]);
    n->heads.p[h] = (uint32_t)n->at.n;
    PUSH(m, n->at, at);
}
static uint32_t same_cell(const Squares *n, uint32_t i, Cell at) { while (i != UINT32_MAX && memcmp(&n->at.p[i], &at, sizeof at)) i = n->next.p[i]; return i; }
uint32_t stead_net_first(const Squares *n, Cell at) { return n->heads.n ? same_cell(n, n->heads.p[cell_of(n, at)], at) : UINT32_MAX; }
uint32_t stead_net_next(const Squares *n, uint32_t i) { return same_cell(n, n->next.p[i], n->at.p[i]); }
bool stead_many_near(const Many *m, V3 p, float d) {
    int32_t x = int32_of(floorf(p.c[0] / m->cell)), y = int32_of(floorf(p.c[1] / m->cell));
    for (int k = 0; k < 9; k++) {
        Cell c = {{(int32_t)((uint32_t)x + (uint32_t)(k % 3 - 1)), (int32_t)((uint32_t)y + (uint32_t)(k / 3 - 1)), 0}};
        for (uint32_t i = stead_net_first(&m->net, c); i != UINT32_MAX; i = stead_net_next(&m->net, i)) {
            Stood one = {{0}, m->own, m->xfs.p[i]};
            if (len(sub(p, m->balls.p[i].at)) < m->balls.p[i].r + d && stead_near(&one, p, d)) return true;
        }
    }
    return false;
}
bool stead_wets(const Waters *w, bool water, V3 p, double *out) {
    if (!w->is) return false;
    float half = w->step * (float)(w->n - 1) / 2.f; size_t at[2];
    for (int k = 0; k < 2; k++) {
        float x = (p.c[k] - w->at[k] + half) / w->step;
        if (!(x > -1.f && x < (float)w->n)) return false;
        at[k] = place((double)mostf(roundf(x), 0.f));
        if (at[k] > w->n - 1) at[k] = w->n - 1;
    }
    const Floats *of = water ? &w->water : &w->path;
    float d = AT(*of, at[1] * w->n + at[0]);
    *out = (double)d;
    return d < 1e8f;
}

Turned stead_turn_to(V3 n, float t) {
    V3 to = unit(add(mul(v3(0.f, 0.f, 1.f), 1.f - t), mul(n, t))), axis = cross(v3(0.f, 0.f, 1.f), to);
    float s = len(axis), c = to.c[2];
    if (s < 1e-6f) return (Turned){{v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}};
    V3 a = mul(axis, 1.f / s); float x = a.c[0], y = a.c[1], z = a.c[2], k = 1.f - c;
    return (Turned){{v3(c + x * x * k, x * y * k - z * s, x * z * k + y * s), v3(y * x * k + z * s, c + y * y * k, y * z * k - x * s), v3(z * x * k - y * s, z * y * k + x * s, c + z * z * k)}};
}
Turned stead_turn_both(Turned a, Turned b) {
    Turned o;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) { float s = -0.f; for (int k = 0; k < 3; k++) s += a.r[r].c[k] * b.r[k].c[c]; o.r[r].c[c] = s; }
    return o;
}
Put34 stead_turn_put(Turned r, V3 at, float scale) {
    Put34 o;
    for (int i = 0; i < 3; i++) { for (int c = 0; c < 3; c++) o.m[i][c] = r.r[i].c[c] * scale; o.m[i][3] = at.c[i]; }
    return o;
}
static uint8_t byte_of(float x) { float v = roundf(withinf(x, 0.f, 1.f) * 255.f); return v > 0.f ? (uint8_t)v : 0; }
Rgba stead_tint(const RCover *turf, V3 p, float light, float warm) {
    // Grass is straw where the turf under it is.
    if (turf) { float d[2]; laid_dry(turf, p, d); light *= 1.f - 0.26f * d[0] - 0.34f * d[1]; warm += 0.34f * d[0] - 0.22f * d[1]; }
    return (Rgba){{byte_of(light * (1.f + warm)), byte_of(light), byte_of(light * (1.f - warm)), 255}};
}
bool stead_sees(const RPlaceEye *e, double x, double y, double *far) {
    LookWays w = look_ways(e);
    double dx = x - e->at.c[0], dy = y - e->at.c[1], ahead = dx * w.f.c[0] + dy * w.f.c[1], side = fabs(dx * w.r.c[0] + dy * w.r.c[1]);
    *far = hypot(dx, dy);
    return ahead > -1. && side <= most(ahead, 0.) * (18. / e->lens) * 1.12 + 1.5;
}
RPlaceEyes stead_eyes(const RPlace *p) { return p->seen.n ? p->seen : p->eye ? (RPlaceEyes){p->eye, 1, 0} : (RPlaceEyes){0}; }
