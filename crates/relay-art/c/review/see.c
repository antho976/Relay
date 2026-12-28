// See see.h.
#include "review/see.h"
#include "file/png.h"
#include <float.h>

enum { BAND = 32, LAMP = 512 };          // rows drawn by one thread at a time; pixels a side of the main light's own view
static const Rgba GROUND = {{46, 48, 52, 255}};
static float sq(float x) { return x * x; }
static float cube(float x) { return x * (x * x); }
static float fifth(float x) { return x * ((x * x) * (x * x)); }
static float degrees(float x) { return x * 57.295779513082320876798154814105170332405472466564f; }

// ---- cameras
SeeCam see_crop(const SeeCam *c, const float b[4]) {
    float mx = b[0] + b[2] - 1.f, my = 1.f - b[1] - b[3], hx = mostf(b[2] - b[0], 1e-6f), hy = mostf(b[3] - b[1], 1e-6f);
    SeeCam o = {c->eye, {(c->off[0] + mx) / hx, (c->off[1] + my) / hy}};
    o.eye.half[0] = c->eye.half[0] * hx;
    o.eye.half[1] = c->eye.half[1] * hy;
    return o;
}
V2 see_at(const SeeCam *c, V3 p) {
    float q[2];
    eye_see(&c->eye, p, q);
    return (V2){{q[0] - c->off[0] / 2.f, q[1] + c->off[1] / 2.f}};
}
void see_ray(const SeeCam *c, float x, float y, V3 *o, V3 *d) {
    float at[2];
    const Eye *e = &c->eye;
    eye_slope(e, x + c->off[0] / 2.f, y - c->off[1] / 2.f, at);
    V3 across = add(mul(e->right, at[0]), mul(e->up, at[1]));
    *o = e->flat ? add(e->at, across) : e->at;
    *d = e->flat ? mul(e->back, -1.f) : unit(sub(across, e->back));
}
float see_far(const SeeCam *c, V3 p) { return -dot(sub(p, c->eye.at), c->eye.back); }
float see_pixel(const SeeCam *c, size_t w, float z) { return 2.f * c->eye.half[0] * (c->eye.flat ? 1.f : z) / (float)w; }
static bool is_finite(V3 p) { return isfinite(p.c[0]) && isfinite(p.c[1]) && isfinite(p.c[2]); }
SeeCam see_around(Mem *m, const V3 *points, size_t n, const View *v, const size_t size[2]) {
    V3s all = {0};
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), mid = {{0}};
    float reach = 1.f;
    for (size_t i = 0; i < n; i++) if (is_finite(points[i])) { PUSH(m, all, points[i]); lo = lower(lo, points[i]); hi = upper(hi, points[i]); }
    if (!(lo.c[0] > hi.c[0])) { mid = mul(add(lo, hi), 0.5f); reach = len(sub(hi, lo)) / 2.f; }
    return (SeeCam){eye_fit(v, (uint32_t[2]){(uint32_t)size[0], (uint32_t)size[1]}, all.p, all.n, mid, mostf(reach, 1e-3f)), {0.f, 0.f}};
}
SeeCam see_eye(Mem *m, const Mesh *s, float turn, float tilt, const size_t size[2], float fill) {
    View v = eye_view();
    v.turn = turn;
    v.tilt = tilt;
    v.fill = fill;
    v.lens = 100.f;
    return see_around(m, s->at.p, s->at.n, &v, size);
}

// ---- which triangle is at each pixel
/// The place on the picture, and how near: larger is nearer, and even across a triangle on the picture.
typedef struct { float x, y, near; } At;
/// `is`: 0 is not drawn, 1 whole, 2 cut where the camera stands.
typedef struct { At p[3]; uint32_t t; uint8_t is; } Tile3;
typedef struct { Tile3 *p; size_t n, cap; } Tiles3;
typedef struct { const Mesh *s; const SeeCam *cam; const SeeAsk *ask; size_t w, h; V3s at; Tiles3 made; Ids *bins; uint32_t *tri; float *depth; } Draw;
#define NEAR 1e-4f
static At put(const Draw *d, V3 c) {
    const Eye *e = &d->cam->eye;
    float z = e->flat ? 1.f : c.c[2];
    return (At){(c.c[0] / z / e->half[0] + 1.f - d->cam->off[0]) / 2.f * (float)d->w, (1.f - c.c[1] / z / e->half[1] + d->cam->off[1]) / 2.f * (float)d->h, e->flat ? -c.c[2] : 1.f / c.c[2]};
}
static void draw_points(void *of, size_t from, size_t to) {
    const Draw *d = of;
    const Eye *e = &d->cam->eye;
    for (size_t i = from; i < to; i++) { V3 q = sub(d->s->at.p[i], e->at); d->at.p[i] = v3(dot(q, e->right), dot(q, e->up), -dot(q, e->back)); }
}
static void corners_of(const Draw *d, size_t t, V3 c[3]) { for (size_t k = 0; k < 3; k++) c[k] = AT(d->at, d->s->corners.p[t * 3 + k]); }
static void draw_tris(void *of, size_t from, size_t to) {
    const Draw *d = of;
    for (size_t t = from; t < to; t++) {
        Tile3 *o = &d->made.p[t];
        V3 c[3];
        o->t = (uint32_t)t;
        o->is = 0;
        if (d->ask && d->ask->only && !d->ask->only(d->ask->of, (uint32_t)t)) continue;
        corners_of(d, t, c);
        if (!is_finite(c[0]) || !is_finite(c[1]) || !is_finite(c[2])) continue;
        int n = (c[0].c[2] > NEAR) + (c[1].c[2] > NEAR) + (c[2].c[2] > NEAR);
        o->is = n == 3 ? 1 : n ? 2 : 0;
        for (int k = 0; n == 3 && k < 3; k++) o->p[k] = put(d, c[k]);
    }
}
static void bin(Mem *m, Draw *d, size_t bands, size_t i) {
    const At *p = AT(d->made, i).p;
    float lo = FLT_MAX, hi = -FLT_MAX, x0 = FLT_MAX, x1 = -FLT_MAX;
    for (int k = 0; k < 3; k++) { lo = leastf(lo, p[k].y); hi = mostf(hi, p[k].y); x0 = leastf(x0, p[k].x); x1 = mostf(x1, p[k].x); }
    if (hi < 0.f || lo > (float)d->h || x1 < 0.f || x0 > (float)d->w) return;
    size_t a = place((double)mostf(lo, 0.f)) / BAND, b = place((double)mostf(leastf(hi, (float)d->h - 1.f), 0.f)) / BAND;
    for (size_t k = a; k <= b && k < bands; k++) PUSH(m, d->bins[k], (uint32_t)i);
}
/// One that the camera stands in, cut where it stands: one or two of them, put after all others and drawn in its own turn.
static void cut(Mem *m, Draw *d, size_t bands, size_t t) {
    V3 c[3], poly[4];
    size_t n = 0;
    corners_of(d, t, c);
    for (int k = 0; k < 3; k++) {
        V3 a = c[k], b = c[(k + 1) % 3];
        if (a.c[2] > NEAR) { SPOT(poly, n) = a; n++; }
        if ((a.c[2] > NEAR) != (b.c[2] > NEAR)) {
            float f = (NEAR - a.c[2]) / (b.c[2] - a.c[2]);
            SPOT(poly, n) = v3(a.c[0] + (b.c[0] - a.c[0]) * f, a.c[1] + (b.c[1] - a.c[1]) * f, NEAR * 1.001f);
            n++;
        }
    }
    for (size_t i = 1; i + 1 < n; i++) {
        PUSH(m, d->made, (Tile3){{put(d, poly[0]), put(d, SPOT(poly, i)), put(d, SPOT(poly, i + 1))}, (uint32_t)t, 1});
        bin(m, d, bands, d->made.n - 1);
    }
}
static void draw_bands(void *of, size_t from, size_t to) {
    const Draw *d = of;
    size_t w = d->w;
    for (size_t band = from; band < to; band++) {
        size_t top = band * BAND, rows = d->h - top < BAND ? d->h - top : BAND;
        for (size_t j = 0; j < d->bins[band].n; j++) {
            const Tile3 *q = &AT(d->made, d->bins[band].p[j]);
            At a = q->p[0], b = q->p[1], c = q->p[2];
            float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (area == 0.f || !isfinite(area)) continue;
            float x0 = leastf(leastf(a.x, b.x), c.x), x1 = mostf(mostf(a.x, b.x), c.x), y0 = leastf(leastf(a.y, b.y), c.y), y1 = mostf(mostf(a.y, b.y), c.y);
            float tx = leastf(floorf(x1 - 0.5f), (float)w - 1.f), ty = leastf(floorf(y1 - 0.5f), (float)(top + rows) - 1.f), by = 1.f / area;
            if (tx < 0.f || ty < 0.f) continue;
            size_t fx = place((double)mostf(ceilf(x0 - 0.5f), 0.f)), fy = place((double)mostf(ceilf(y0 - 0.5f), (float)top)), ex = place((double)tx), ey = place((double)ty);
            for (size_t y = fy; y <= ey; y++) for (size_t x = fx; x <= ex; x++) {
                float py = (float)y + 0.5f, px = (float)x + 0.5f;
                float u = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) * by, v = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) * by, r = 1.f - u - v;
                if (u < 0.f || v < 0.f || r < 0.f) continue;
                float near = u * a.near + v * b.near + r * c.near;
                size_t at = y * w + x;
                if (!(near > d->depth[at]) || (d->ask && d->ask->lets && !d->ask->lets(d->ask->of, q->t, v3(u, v, r), x, y))) continue;
                d->depth[at] = near;
                d->tri[at] = q->t;
            }
        }
    }
}
SeeSeen see_seen(Mem *m, const Mesh *s, const SeeCam *cam, const size_t size[2], const SeeAsk *ask, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t w = size[0], h = size[1], n = s->corners.n / 3, bands = (h + BAND - 1) / BAND;
    SeeSeen out = {.w = w, .h = h};
    struct { Ids *p; size_t n, cap; } bins = {0};
    SIZED(m, out.tri, w * h);
    SIZED(m, out.z, w * h);
    FILL(out.tri, SEE_NONE);
    FILL(out.z, -FLT_MAX);
    SIZED(&own, bins, bands);
    FILL(bins, (Ids){0});
    Draw d = {.s = s, .cam = cam, .ask = ask, .w = w, .h = h, .bins = bins.p, .tri = out.tri.p, .depth = out.z.p};
    SIZED(&own, d.at, s->at.n);
    share(s->at.n, 4096, threads, draw_points, &d);
    SIZED(&own, d.made, n);
    share(n, 1024, threads, draw_tris, &d);
    for (size_t t = 0; t < n; t++) if (d.made.p[t].is == 1) bin(&own, &d, bands, t); else if (d.made.p[t].is) cut(&own, &d, bands, t);
    if (w) share(bands, 1, threads, draw_bands, &d);
    for (size_t i = 0; i < out.z.n; i++) { float z = out.z.p[i]; out.z.p[i] = z == -FLT_MAX ? INFINITY : cam->eye.flat ? -z : 1.f / z; }
    mem_close(&own);
    return out;
}
V3 see_weights(V3 p, V3 a, V3 b, V3 c) {
    V3 e0 = sub(b, a), e1 = sub(c, a), e2 = sub(p, a);
    float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
    if (fabsf(den) < 1e-24f) return v3(1.f, 0.f, 0.f);
    float v = withinf((d11 * d20 - d01 * d21) / den, 0.f, 1.f), w = withinf((d00 * d21 - d01 * d20) / den, 0.f, 1.f - v);
    return v3(1.f - v - w, v, w);
}

// ---- the picture
static const float DITHER[16] = {0.03f, 0.53f, 0.16f, 0.66f, 0.78f, 0.28f, 0.91f, 0.41f, 0.22f, 0.72f, 0.09f, 0.59f, 0.97f, 0.47f, 0.84f, 0.34f};
static const Data *layer(const Mesh *s, const char *name, uint32_t kind) { const Layer *l = mesh_layer(s, name); return l && l->data.kind == kind ? &l->data : NULL; }
typedef struct {
    const BodyOf *b;
    const Mesh *s;
    const SeeCam *cam;
    const Ids *slot;
    const V2s *uv;
    const V3s *normal;
    const Rgbas *color;
    Linear line;
    const SeeSeen *g, *shade;
    const SeeCam *lamp;
    V3 key, rim;
    float reach, power;
    bool clean;
    V2 ring[12];
    size_t w, h, bw, bh, fine;
    float (*lit)[4];
    Rgba *out;
} Shot;
static const Material *mat_of(const Shot *s, size_t t) {
    size_t i = s->slot && t < s->slot->n ? s->slot->p[t] : 0;
    return i < s->b->looks.n ? &s->b->looks.p[i] : NULL;
}
static V2 uv_at(const Shot *s, size_t t, V3 c) {
    V2 o = {{0}};
    if (s->uv) for (int k = 0; k < 2; k++) o.c[k] = AT(*s->uv, t * 3).c[k] * c.c[0] + AT(*s->uv, t * 3 + 1).c[k] * c.c[1] + AT(*s->uv, t * 3 + 2).c[k] * c.c[2];
    return o;
}
static bool gone(const Material *m) { return m->holes != HOLES_NONE || m->glass > 0.f; }
static bool lets(const void *of, uint32_t t, V3 c, size_t x, size_t y) {
    const Shot *s = of;
    const Material *m = mat_of(s, t);
    if (!m || !gone(m)) return true;
    return material_there(m, &s->line, uv_at(s, t, c), 1.f) * (1.f - 0.65f * m->glass) > DITHER[y % 4 * 4 + x % 4];
}
/// Two large lamps, wider the rougher.
static float lamp_at(V3 d, float rough, V3 to, float wide_) { float k = 1.f + 60.f * cube(1.f - rough); return expf((dot(d, to) - 1.f) * k / wide_); }
/// The studio round a thing, as a mirror of a roughness sees it.
static float room(V3 d, float rough, V3 key, V3 rim, float power) {
    float soft = 0.12f + rough * 0.9f, up = withinf((d.c[2] + 0.12f) / soft, -1.f, 1.f) * 0.5f + 0.5f, base = 0.16f + (0.62f + 0.25f * mostf(d.c[2], 0.f)) * up;
    return base + power * (2.6f - 1.7f * rough) * lamp_at(d, rough, key, 5.f) + 1.1f * (1.f - 0.6f * rough) * lamp_at(d, rough, rim, 3.f);
}
static V3 mixed(const V3s *v, size_t k, V3 c) {
    V3 a = AT(*v, k), b = AT(*v, k + 1), d = AT(*v, k + 2), o;
    for (int j = 0; j < 3; j++) o.c[j] = a.c[j] * c.c[0] + b.c[j] * c.c[1] + d.c[j] * c.c[2];
    return o;
}
static V3 leaning(const Shot *s, size_t k, const Tri3 *q, V3 n, V3 bump) {
    V3 e1 = sub(q->p[1], q->p[0]), e2 = sub(q->p[2], q->p[0]);
    const float *a = AT(*s->uv, k).c, *b = AT(*s->uv, k + 1).c, *c = AT(*s->uv, k + 2).c;
    float d1[2] = {b[0] - a[0], b[1] - a[1]}, d2[2] = {c[0] - a[0], c[1] - a[1]}, det = d1[0] * d2[1] - d1[1] * d2[0];
    if (!(fabsf(det) > 1e-12f)) return n;
    V3 tan = mul(sub(mul(e1, d2[1]), mul(e2, d1[1])), 1.f / det);
    tan = unit(sub(tan, mul(n, dot(tan, n))));
    V3 bit = mul(cross(n, tan), copysignf(1.f, det));
    return unit(add(add(mul(tan, bump.c[0]), mul(bit, bump.c[1])), mul(n, bump.c[2])));
}
static float shadow(const Shot *s, V3 q, V3 n) {
    static const float J[4][2] = {{-0.7f, -0.7f}, {0.7f, -0.7f}, {-0.7f, 0.7f}, {0.7f, 0.7f}};
    V2 l = see_at(s->lamp, q);
    float zl = see_far(s->lamp, q), open = 0.f, off = s->reach * 0.004f;
    // A dot of the shadow is as deep as the surface leans under it.
    if (s->clean) { const float c = mostf(fabsf(dot(n, s->lamp->eye.back)), 0.12f); off += s->reach * 0.0045f * sqrtf(1.f - c * c) / c; }
    for (int i = 0; i < 4; i++) {
        int64_t x = whole((double)(l.c[0] * 512.f + J[i][0])), y = whole((double)(l.c[1] * 512.f + J[i][1]));
        bool hid = x >= 0 && x < LAMP && y >= 0 && y < LAMP && s->shade->z.p[y * LAMP + x] < zl - off;
        open += hid ? 0.f : 0.25f;
    }
    return open;
}
/// How much of what is just round a pixel stands nearer than it.
static float crease(const Shot *s, size_t i, V3 n) {
    const Eye *e = &s->cam->eye;
    size_t x = i % s->bw, y = i / s->bw;
    float z = s->g->z.p[i], near = mostf(see_pixel(s->cam, s->bw, z), 1e-9f), rad = withinf(s->reach * 0.03f / near, 2.f, (float)s->bh * 0.08f);
    // Clean, the same four ways in each pixel of the picture: no weave of its own.
    float turn = (s->clean ? (float)(y % 2 * 2 + x % 2) * 0.25f : DITHER[y % 4 * 4 + x % 4]) * 6.28318530717958647692528676655900577f, ts = sinf(turn), tc = cosf(turn), slope = rad * near, hid = 0.f;
    // Where the surface itself would be there, by how it faces.
    V3 nf = v3(dot(n, e->right), dot(n, e->up), mostf(dot(n, e->back), 0.15f));
    for (int k = 0; k < 12; k++) {
        float rx = s->ring[k].c[0], ry = s->ring[k].c[1], ox = (rx * tc - ry * ts) * rad, oy = (rx * ts + ry * tc) * rad, sx = (float)x + ox, sy = (float)y + oy;
        if (sx < 0.f || sy < 0.f || sx >= (float)s->bw || sy >= (float)s->bh) continue;
        float z2 = AT(s->g->z, (size_t)sy * s->bw + (size_t)sx);
        if (!isfinite(z2)) continue;
        float by = z + (ox * near * nf.c[0] - oy * near * nf.c[1]) / nf.c[2] - z2;
        if (by > slope * 0.06f) hid += mostf(1.f - leastf(by / (slope * 3.f), 1.f), 0.f);
    }
    return 1.f - leastf(hid / 12.f * 1.5f, 0.85f);
}
static void light_pixel(const Shot *s, size_t i, float out[4]) {
    const Eye *e = &s->cam->eye;
    size_t t = s->g->tri.p[i], x = i % s->bw, y = i / s->bw;
    out[0] = out[1] = out[2] = out[3] = 0.f;
    if (t == SEE_NONE) return;
    out[3] = 1.f;
    V3 o, d;
    see_ray(s->cam, ((float)x + 0.5f) / (float)s->bw, ((float)y + 0.5f) / (float)s->bh, &o, &d);
    V3 p = add(o, mul(d, e->flat ? s->g->z.p[i] : s->g->z.p[i] / mostf(-dot(d, e->back), 1e-6f)));
    Tri3 q = review_tri(s->s, t);
    V3 c = see_weights(p, q.p[0], q.p[1], q.p[2]), flat = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
    V3 n = s->normal ? unit(mixed(s->normal, t * 3, c)) : flat;
    if (dot(n, flat) < 0.f && dot(n, flat) < -0.2f) n = flat;
    V3 tint = v3(1.f, 0.f, 0.f);
    if (s->color) {
        const uint8_t *a = AT(*s->color, t * 3).c, *b = AT(*s->color, t * 3 + 1).c, *f = AT(*s->color, t * 3 + 2).c;
        for (int j = 0; j < 3; j++) tint.c[j] = ((float)a[j] * c.c[0] + (float)b[j] * c.c[1] + (float)f[j] * c.c[2]) / 255.f;
    }
    const Material *m = mat_of(s, t);
    if (!m) { out[0] = out[1] = out[2] = 0.5f; return; }
    // What a figure was given no paint for is neither worn nor dirty; a painted one's own layer says wear and dirt, which its pictures already show;
    // a file with no colour on its corners has none to lay over its pictures.
    if (m->tint && (s->b->painted || !s->color)) tint = v3(1.f, 1.f, 1.f);
    else if (!(m->tint || m->wear.is || m->dirt.is)) tint = v3(0.f, 0.f, 0.f);
    Read r;
    material_read(m, &s->line, uv_at(s, t, c), tint, m->ior, 0.02f, FLT_MAX, &r);
    if (r.bumped && s->uv) n = leaning(s, t * 3, &q, n, r.bump);
    V3 v = mul(d, -1.f);
    // The far side of a thin thing is lit as what is seen.
    bool behind = dot(flat, v) < 0.f;
    if (behind) n = mul(n, -1.f);
    float nv = mostf(dot(n, v), 0.02f), lit = shadow(s, add(p, mul(flat, s->reach * 0.002f * (behind ? -1.f : 1.f))), flat), dark = crease(s, i, n);
    const Surface *f = &r.surface;
    V3 key = s->key, rim = s->rim;
    float rough = sqrtf(f->alpha);
    float dif = dark * (0.34f + 0.30f * (n.c[2] * 0.5f + 0.5f)) + s->power * 0.85f * mostf(dot(n, key), 0.f) * lit + 0.22f * mostf(dot(n, rim), 0.f) * dark;
    V3 back = sub(mul(n, 2.f * dot(n, v)), v), half = unit(add(key, v));
    float env = room(back, rough, key, rim, s->power * (0.35f + 0.65f * lit)) * (0.35f + 0.65f * dark);
    float nh = mostf(dot(n, half), 0.f), nl = mostf(dot(n, key), 0.f), a2 = mostf(f->alpha * f->alpha, 1e-4f);
    float glint = leastf(a2 / (3.14159265358979323846264338327950288f * sq(nh * nh * (a2 - 1.f) + 1.f)) * 0.25f / mostf(mostf(nv, nl), 0.1f), 6.f) * nl * lit * s->power;
    float fr5 = fifth(1.f - nv);
    for (int j = 0; j < 3; j++) {
        float f0 = f->shine * (1.f - f->metal) + f->color.c[j] * f->metal, fr = f0 + mostf(mostf(1.f - rough, f0), 0.f) * fr5 - f0 * fr5;
        out[j] = f->color.c[j] * (1.f - f->metal) * dif + fr * (env * (1.f - 0.6f * rough * (1.f - f->metal)) + glint) + r.emit.c[j] + f->coat * (0.04f + 0.96f * fr5) * env * 0.6f;
    }
}
static void light_some(void *of, size_t from, size_t to) { const Shot *s = of; for (size_t i = from; i < to; i++) light_pixel(s, i, s->lit[i]); }
static void shown_some(void *of, size_t from, size_t to) {
    const Shot *s = of;
    float k = 1.f / (float)(s->fine * s->fine);
    for (size_t i = from; i < to; i++) {
        size_t x = i % s->w, y = i / s->w;
        float sum[4] = {0};
        for (size_t yy = y * s->fine; yy < (y + 1) * s->fine; yy++) for (size_t xx = x * s->fine; xx < (x + 1) * s->fine; xx++) {
            const float *p = s->lit[yy * s->bw + xx];
            // Each held to what a screen shows, so one spark is not a whole pixel.
            for (int j = 0; j < 3; j++) sum[j] += leastf(p[j] / (1.f + mostf(p[j] - 0.75f, 0.f) * 0.8f), 1.f) * p[3];
            sum[3] += p[3];
        }
        s->out[i] = (Rgba){{0}};
        if (sum[3] <= 0.f) continue;
        // The grey that every surface shines with is taken off again, as art_render's neutral tone does.
        float mean[3] = {sum[0] / sum[3], sum[1] / sum[3], sum[2] / sum[3]}, low = leastf(leastf(mean[0], mean[1]), mean[2]), off = low < 0.08f ? low - 6.25f * low * low : 0.04f;
        for (int j = 0; j < 3; j++) s->out[i].c[j] = (uint8_t)place((double)roundf(material_to_srgb(withinf(mean[j] - off, 0.f, 1.f)) * 255.f));
        s->out[i].c[3] = (uint8_t)place((double)roundf(sum[3] * k * 255.f));
    }
}
static V3 from_side(const Eye *e, float turn, float tilt) {
    float st = sinf(to_radians(turn)), ct = cosf(to_radians(turn)), sp = sinf(to_radians(tilt)), cp = cosf(to_radians(tilt));
    return unit(add(add(mul(e->right, st * cp), mul(e->back, ct * cp)), mul(e->up, sp)));
}
SeePhoto see_photo(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], size_t fine, SeeLight light, unsigned threads) {
    Mem own;
    mem_open(&own);
    fine = fine < 1 ? 1 : fine > 4 ? 4 : fine;
    SeePhoto out = {.w = size[0], .h = size[1]};
    Shot t = {.b = b, .s = s, .cam = cam, .w = size[0], .h = size[1], .bw = size[0] * fine, .bh = size[1] * fine, .fine = fine, .power = light.key, .clean = light.clean};
    const Data *l;
    if ((l = layer(s, "mat", OF_U32))) t.slot = &l->u32;
    if ((l = layer(s, "uv", OF_V2))) t.uv = &l->v2;
    if ((l = layer(s, "normal", OF_V3))) t.normal = &l->v3;
    if ((l = layer(s, "color", OF_RGBA8))) t.color = &l->rgba;
    material_linear(&t.line);
    bool asks = false;
    for (size_t i = 0; i < b->looks.n; i++) asks |= gone(&b->looks.p[i]);
    SeeSeen g = see_seen(&own, s, cam, (size_t[2]){t.bw, t.bh}, asks ? &(SeeAsk){&t, NULL, lets} : NULL, threads);
    // The main light's own view, for shadows.
    t.key = from_side(&cam->eye, light.turn, light.tilt);
    t.rim = from_side(&cam->eye, 150.f, 30.f);
    View v = eye_view();
    v.turn = degrees(atan2f(t.key.c[0], -t.key.c[1]));
    v.tilt = degrees(asinf(withinf(t.key.c[2], -1.f, 1.f)));
    v.flat = true;
    v.fill = 0.98f;
    size_t side[2] = {LAMP, LAMP};
    SeeCam lamp = see_around(&own, s->at.p, s->at.n, &v, side);
    SeeSeen shade = see_seen(&own, s, &lamp, side, NULL, threads);
    Box3 box;
    t.reach = mesh_box(s, &box) ? len(sub(box.hi, box.lo)) : 1.f;
    for (int i = 0; i < 12; i++) { float a = (float)i * 2.399963f, r = sqrtf(((float)i + 0.5f) / 12.f); t.ring[i] = (V2){{r * cosf(a), r * sinf(a)}}; }
    struct { float (*p)[4]; size_t n, cap; } lit = {0};
    SIZED(&own, lit, t.bw * t.bh);
    SIZED(m, out.px, t.w * t.h);
    t.g = &g;
    t.shade = &shade;
    t.lamp = &lamp;
    t.lit = lit.p;
    t.out = out.px.p;
    share(lit.n, 2048, threads, light_some, &t);
    share(out.px.n, 1024, threads, shown_some, &t);
    mem_close(&own);
    return out;
}
typedef struct { const Mesh *s; const SeeCam *cam; const SeeSeen *g; const V3s *normal; V3 *out; } Facing;
static void facing_some(void *of, size_t from, size_t to) {
    const Facing *f = of;
    const Eye *e = &f->cam->eye;
    for (size_t i = from; i < to; i++) {
        size_t t = f->g->tri.p[i];
        f->out[i] = (V3){{0}};
        if (t == SEE_NONE) continue;
        V3 o, d, n;
        Tri3 q = review_tri(f->s, t);
        see_ray(f->cam, ((float)(i % f->g->w) + 0.5f) / (float)f->g->w, ((float)(i / f->g->w) + 0.5f) / (float)f->g->h, &o, &d);
        V3 p = add(o, mul(d, e->flat ? f->g->z.p[i] : f->g->z.p[i] / mostf(-dot(d, e->back), 1e-6f)));
        if (f->normal) { V3 w = see_weights(p, q.p[0], q.p[1], q.p[2]); n = unit(add(add(mul(AT(*f->normal, t * 3), w.c[0]), mul(AT(*f->normal, t * 3 + 1), w.c[1])), mul(AT(*f->normal, t * 3 + 2), w.c[2]))); }
        else n = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
        f->out[i] = v3(dot(n, e->right), dot(n, e->up), dot(n, e->back));
    }
}
V3s see_facing(Mem *m, const Mesh *s, const SeeCam *cam, const SeeSeen *g, unsigned threads) {
    V3s out = {0};
    const Data *l = layer(s, "normal", OF_V3);
    SIZED(m, out, g->w * g->h);
    share(out.n, 2048, threads, facing_some, &(Facing){s, cam, g, l ? &l->v3 : NULL, out.p});
    return out;
}

// ---- on a sheet
/// Letters three wide and five high, row by row from the top.
static const uint16_t LETTER[128] = {
    ['0'] = 31599, ['1'] = 11415, ['2'] = 29671, ['3'] = 29391, ['4'] = 23497, ['5'] = 31183, ['6'] = 31215, ['7'] = 29330, ['8'] = 31727, ['9'] = 31695,
    ['A'] = 11245, ['B'] = 27566, ['C'] = 14627, ['D'] = 27502, ['E'] = 31143, ['F'] = 31140, ['G'] = 14699, ['H'] = 23533, ['I'] = 29847, ['J'] = 4714,
    ['K'] = 23469, ['L'] = 18727, ['M'] = 24557, ['N'] = 27501, ['O'] = 11114, ['P'] = 27556, ['Q'] = 11123, ['R'] = 27565, ['S'] = 14478, ['T'] = 29842,
    ['U'] = 23407, ['V'] = 23402, ['W'] = 23549, ['X'] = 23213, ['Y'] = 23186, ['Z'] = 29351, ['.'] = 2, [','] = 20, ['-'] = 448, ['+'] = 1488,
    [':'] = 1040, ['%'] = 21157, ['/'] = 4772, ['_'] = 7, ['#'] = 24445, ['('] = 5265, [')'] = 17556, ['='] = 3640, ['\''] = 9216
};
SeePaper see_paper(Mem *m, size_t w, size_t h) {
    SeePaper p = {.w = w, .h = h};
    SIZED(m, p.px, w * h);
    FILL(p.px, GROUND);
    return p;
}
void see_dot(SeePaper *p, int64_t x, int64_t y, Rgba c) {
    if (x < 0 || y < 0 || x >= (int64_t)p->w || y >= (int64_t)p->h) return;
    Rgba *d = &AT(p->px, (size_t)y * p->w + (size_t)x);
    uint32_t a = c.c[3];
    for (int k = 0; k < 3; k++) d->c[k] = (uint8_t)((c.c[k] * a + d->c[k] * (255 - a)) / 255);
    d->c[3] = 255;
}
void see_put(SeePaper *p, const SeePhoto *of, size_t x, size_t y) { for (size_t j = 0; j < of->h; j++) for (size_t i = 0; i < of->w; i++) see_dot(p, (int64_t)(x + i), (int64_t)(y + j), AT(of->px, j * of->w + i)); }
void see_fill(SeePaper *p, size_t x, size_t y, size_t w, size_t h, Rgba c) {
    for (size_t j = y; j < y + h && j < p->h; j++) for (size_t i = x; i < x + w && i < p->w; i++) see_dot(p, (int64_t)i, (int64_t)j, c);
}
void see_frame(SeePaper *p, int64_t x, int64_t y, int64_t w, int64_t h, Rgba c) {
    for (int64_t i = 0; i < w; i++) { see_dot(p, x + i, y, c); see_dot(p, x + i, y + h - 1, c); }
    for (int64_t j = 0; j < h; j++) { see_dot(p, x, y + j, c); see_dot(p, x + w - 1, y + j, c); }
}
int64_t see_say(SeePaper *p, const char *text, int64_t x, int64_t y, int64_t big, Rgba c) {
    int64_t n = 0, k = 0;
    for (const char *t = text; *t; t++) n += (*t & 0xc0) != 0x80;
    int64_t wide_ = n * 4 * big + big;
    for (int64_t j = 0; j < 7 * big; j++) for (int64_t i = 0; i < wide_; i++) see_dot(p, x + i, y + j, (Rgba){{18, 19, 22, 200}});
    for (const char *t = text; *t; t++) {
        uint8_t ch = (uint8_t)*t;
        if ((ch & 0xc0) == 0x80) continue;
        uint16_t bits = ch < 128 ? LETTER[ch >= 'a' && ch <= 'z' ? ch - 32 : ch] : 0;
        for (int64_t r = 0; r < 5; r++) for (int64_t q = 0; q < 3; q++) {
            if (!(bits >> (14 - (r * 3 + q)) & 1)) continue;
            for (int64_t j = 0; j < big; j++) for (int64_t i = 0; i < big; i++) see_dot(p, x + big + (k * 4 + q) * big + i, y + big + r * big + j, c);
        }
        k++;
    }
    return wide_;
}
static Bytes packed(Mem *m, size_t w, size_t h, uint8_t kind, const void *px, size_t n) {
    Bytes out = {0};
    Wrong why;
    if (!png_write(m, &(PngAsk){.wide = (uint32_t)w, .high = (uint32_t)h, .kind = kind, .bits = 8, .how = PNG_QUICK}, px, n, &out, &why)) give_up(why.why);
    return out;
}
Bytes see_png(Mem *m, const SeePaper *p) {
    Bytes rgb = {0};
    SIZED(m, rgb, p->px.n * 3);
    for (size_t i = 0; i < p->px.n; i++) memcpy(rgb.p + i * 3, p->px.p[i].c, 3);
    return packed(m, p->w, p->h, PNG_RGB, rgb.p, rgb.n);
}
Bytes see_clear(Mem *m, const SeePhoto *p) { return packed(m, p->w, p->h, PNG_RGBA, p->px.p, p->px.n * 4); }
