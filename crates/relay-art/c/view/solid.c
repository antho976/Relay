// See view.h. The picture itself is relay-solid's, which the v5 window draws a model with: every corner as the picture has it, the triangles by
// the bands of rows they are in, the nearest at each of four samples a pixel, and those lit.
#include "view/solid.h"

enum { BAND = 16, BY = 2, SIDE = 768, FLOOR = 96 };
#define NONE UINT32_MAX
#define AWAY 5.5f
#define SPREAD 1.5f
static const V3 LIGHT = {{.4155f, .7616f, .4974f}};

static int32_t int_(float x) { return x != x ? 0 : x >= 2147483648.f ? INT32_MAX : x <= -2147483648.f ? INT32_MIN : (int32_t)x; }
static int32_t less(int32_t a, int32_t b) { int64_t x = (int64_t)a - b; return x > INT32_MAX ? INT32_MAX : x < INT32_MIN ? INT32_MIN : (int32_t)x; }
/// The whole number at or over it, as far as there is one.
static int32_t up_to(float n) { const float c = ceilf(n); return c < 2147483648.f && c >= -2147483648.f ? (int32_t)c : int_(n); }
static int32_t down_to(float n) { int32_t w = int_(n); return (int32_t)((uint32_t)w - (uint32_t)((float)w > n)); }
static V3 way(V3 a) { float l = sqrtf(dot(a, a)); return l > 1e-20f ? mul(a, 1.f / l) : v3(0.f, 1.f, 0.f); }
static uint8_t byte_(float x) { return x > 0.f ? x >= 255.f ? 255 : (uint8_t)x : 0; }
static uint16_t short_(float x) { return x > 0.f ? x >= 65535.f ? 65535 : (uint16_t)x : 0; }

/// The samples whose middles a triangle covers, row by row: no sample on an edge two triangles share is given by both, nor by neither.
typedef struct { float top, foot, x, slope; } Side;
typedef struct { V3 a; float across, down; Side side[3]; size_t row, until, wide, start, end; int32_t first; float near; } Rows;
static Side side_of(V3 p, V3 q) {
    if (!(p.c[1] < q.c[1] || (p.c[1] == q.c[1] && p.c[0] <= q.c[0]))) { V3 o = p; p = q; q = o; }
    return (Side){p.c[1], q.c[1], p.c[0], (q.c[0] - p.c[0]) / (q.c[1] - p.c[1])};
}
static Rows rows_of(const V3 t[3], size_t wide, int32_t first, size_t count) {
    V3 a = t[0], b = t[1], c = t[2];
    float by = 1.f / ((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]));
    float nb = (b.c[2] - a.c[2]) * by, nc = (c.c[2] - a.c[2]) * by;
    float low = leastf(leastf(a.c[1], b.c[1]), c.c[1]), high = mostf(mostf(a.c[1], b.c[1]), c.c[1]);
    int32_t from = less(up_to(low - .5f), first), to = less(up_to(high - .5f), first);
    size_t until = to > 0 ? (size_t)to : 0;
    return (Rows){.a = a, .across = nb * (c.c[1] - a.c[1]) - nc * (b.c[1] - a.c[1]), .down = nc * (b.c[0] - a.c[0]) - nb * (c.c[0] - a.c[0]), .side = {side_of(a, b), side_of(b, c), side_of(c, a)},
        .row = from > 0 ? (size_t)from : 0, .until = until < count ? until : count, .wide = wide, .first = first};
}
/// The next of them: `row`, from `start` to `end`, `near` at the first of it and `across` more at each. The caller goes on to the next row.
static bool row_next(Rows *r) {
    for (; r->row < r->until; r->row++) {
        float y = (float)((int32_t)r->row + r->first) + .5f, left = 3.40282347e38f, right = -3.40282347e38f;
        for (int k = 0; k < 3; k++) {
            const Side *s = &r->side[k];
            if (!(s->top <= y && y < s->foot)) continue;
            float x = s->x + (y - s->top) * s->slope;
            left = leastf(left, x);
            right = mostf(right, x);
        }
        int32_t start = up_to(left - .5f), end = up_to(right - .5f);
        r->start = start > 0 ? (size_t)start : 0;
        r->end = end > 0 ? (size_t)end : 0;
        if (r->end > r->wide) r->end = r->wide;
        if (r->start >= r->end) continue;
        r->near = r->a.c[2] + (y - r->a.c[1]) * r->down + ((float)r->start + .5f - r->a.c[0]) * r->across;
        return true;
    }
    return false;
}

// ---- its shadows
enum { STRIPS = 8 };
/// `in`: which triangles reach into each strip of it, in their order.
typedef struct { const SolidMesh *of; const V3s *seen; float *floats; uint16_t *shorts; size_t side; Ids in[STRIPS]; } Lay;
static void lay_strip(void *of, size_t at, size_t end) {
    const Lay *l = of;
    const size_t high = (l->side + STRIPS - 1) / STRIPS;
    for (; at < end; at++) {
        const size_t first = at * high, count = l->side - first < high ? l->side - first : high;
        const Ids *in = &SPOT(l->in, at);
        for (size_t i = 0; i < in->n; i++) {
            const uint32_t *c = AT(l->of->tris, in->p[i]).v;
            const V3 t[3] = {AT(*l->seen, c[0]), AT(*l->seen, c[1]), AT(*l->seen, c[2])};
            for (Rows r = rows_of(t, l->side, (int32_t)first, count); row_next(&r); r.row++) for (size_t x = r.start; x < r.end; x++) {
                float near = r.near + (float)(x - r.start) * r.across;
                size_t to = (first + r.row) * l->side + x;
                if (l->floats) { l->floats[to] = mostf(l->floats[to], near); continue; }
                uint16_t n = short_(near);
                if (n > l->shorts[to]) l->shorts[to] = n;
            }
        }
    }
}
static void lay_all(Lay *l, unsigned threads) {
    Mem own;
    mem_open(&own);
    const size_t high = (l->side + STRIPS - 1) / STRIPS;
    for (size_t i = 0; i < l->of->tris.n; i++) {
        const uint32_t *c = l->of->tris.p[i].v;
        const float a = AT(*l->seen, c[0]).c[1], b = AT(*l->seen, c[1]).c[1], d = AT(*l->seen, c[2]).c[1], low = leastf(leastf(a, b), d), top = mostf(mostf(a, b), d);
        // Which one it begins in; what is no number, or before the first, is asked of all.
        size_t k = place((double)low) / high;
        for (; k < STRIPS && low < (float)((k + 1) * high < l->side ? (k + 1) * high : l->side); k++) if (top > (float)(k * high)) PUSH(&own, l->in[k], (uint32_t)i); else break;
    }
    share(STRIPS, 1, threads, lay_strip, l);
    mem_close(&own);
}
static V3 lit(const SolidShadows *s, V3 p) {
    V3 by = sub(p, s->middle);
    float x = dot(by, s->across) / s->reach * .5f + .5f, y = dot(by, s->up) / s->reach * .5f + .5f, z = dot(by, LIGHT) / s->reach * .5f + .5f;
    return v3(x * (float)SIDE, y * (float)SIDE, z * 65000.f);
}
static void dark(const uint8_t *map, size_t along, size_t across, float *lo, float *hi) {
    size_t first = FLOOR, last = FLOOR;
    for (size_t line = 0; line < FLOOR; line++) for (size_t i = 0; i < FLOOR; i++) if (map[line * along + i * across]) { if (first == FLOOR) first = line; last = line; break; }
    *lo = first == FLOOR ? 0.f : mostf((float)first - 1.f, 0.f);
    *hi = leastf(last == FLOOR ? 0.f : (float)last + 1.f, (float)(FLOOR - 1));
}
static void shadows(Mem *m, const SolidMesh *mesh, unsigned threads, SolidShadows *s) {
    V3s seen = {0};
    Floats soft = {0}, had = {0};
    s->across = way(cross(v3(0.f, 1.f, 0.f), LIGHT));
    s->up = cross(LIGHT, s->across);
    s->middle = mesh->middle;
    s->reach = mesh->reach * 1.02f;
    SIZED(m, seen, mesh->at.n);
    SIZED(m, s->near, (size_t)SIDE * SIDE);
    FILL(s->near, 0);
    for (size_t i = 0; i < mesh->at.n; i++) seen.p[i] = lit(s, mesh->at.p[i]);
    lay_all(&(Lay){.of = mesh, .seen = &seen, .shorts = s->near.p, .side = SIDE}, threads);
    // What stands over the floor, darker the nearer it is to it, blurred.
    float low = mesh->low.c[1], reach = mesh->reach * 1.02f * SPREAD;
    for (size_t i = 0; i < mesh->at.n; i++) {
        V3 p = mesh->at.p[i];
        seen.p[i] = v3(((p.c[0] - mesh->middle.c[0]) / reach * .5f + .5f) * (float)FLOOR, ((p.c[2] - mesh->middle.c[2]) / reach * .5f + .5f) * (float)FLOOR, (1.f - (p.c[1] - low) / (mesh->reach * .9f)) * 255.f);
    }
    SIZED(m, soft, (size_t)FLOOR * FLOOR);
    SIZED(m, had, (size_t)FLOOR * FLOOR);
    FILL(soft, 0.f);
    lay_all(&(Lay){.of = mesh, .seen = &seen, .floats = soft.p, .side = FLOOR}, threads);
    // Three passes of a box either way: near enough a soft round one.
    for (int pass = 0; pass < 6; pass++) {
        size_t step = pass % 2 ? FLOOR : 1, row = pass % 2 ? 1 : FLOOR;
        copy(had.p, soft.p, soft.n * sizeof *soft.p);
        for (size_t line = 0; line < FLOOR; line++) for (int i = 0; i < FLOOR; i++) {
            float sum = -0.f;
            for (int by = -3; by <= 3; by++) if (i + by >= 0 && i + by < FLOOR) sum += AT(had, line * row + (size_t)(i + by) * step);
            AT(soft, line * row + (size_t)i * step) = sum / 7.f;
        }
    }
    SIZED(m, s->floor, soft.n);
    for (size_t i = 0; i < soft.n; i++) s->floor.p[i] = byte_(soft.p[i]);
    dark(s->floor.p, 1, FLOOR, &s->dark[0], &s->dark[2]);
    dark(s->floor.p, FLOOR, 1, &s->dark[1], &s->dark[3]);
}
/// How much of the light reaches a point. `slope`: how far its face is turned from it.
static float light_at(const SolidShadows *s, V3 p, float slope) {
    V3 q = lit(s, p);
    float near = q.c[2] + 260.f + 700.f * (1.f - slope), x = q.c[0] - 1.f, y = q.c[1] - 1.f, light = 0.f;
    int32_t left = down_to(x), top = down_to(y);
    float fx = x - (float)left, fy = y - (float)top, wx[3] = {1.f - fx, 1.f, fx}, wy[3] = {1.f - fy, 1.f, fy};
    // Nine places, the outer ones by how far the point is towards them.
    for (uint32_t row = 0; row < 3; row++) for (uint32_t col = 0; col < 3; col++) {
        // A place before the map's first is, unsigned, past its last.
        uint32_t px = (uint32_t)left + col, py = (uint32_t)top + row;
        bool there = px >= SIDE || py >= SIDE || (float)AT(s->near, (size_t)py * SIDE + px) <= near;
        light += there ? wx[col] * wy[row] : 0.f;
    }
    return light / 4.f;
}
typedef struct { float start[2], step[2]; size_t from, until; } Crossed;
static bool across_floor(const SolidShadows *s, const float first[2], const float step[2], size_t count, Crossed *out) {
    float by = .5f * (float)FLOOR / (s->reach * SPREAD), from = 0.f, until = (float)count;
    for (int k = 0; k < 2; k++) {
        out->start[k] = (first[k] - s->middle.c[k * 2]) * by + .5f * (float)FLOOR - .5f;
        out->step[k] = step[k] * by;
    }
    for (int k = 0; k < 2; k++) {
        float low = (s->dark[k] - out->start[k]) / out->step[k], high = (s->dark[k + 2] - out->start[k]) / out->step[k];
        if (out->step[k] == 0.f) { if (out->start[k] <= s->dark[k] || out->start[k] >= s->dark[k + 2]) return false; }
        else { from = mostf(from, leastf(low, high)); until = leastf(until, mostf(low, high)); }
    }
    int32_t a = up_to(from), b = up_to(until);
    out->from = a < 0 ? SIZE_MAX : (size_t)a;
    out->until = b > 0 ? (size_t)b : 0;
    return out->from < out->until;
}
static float floor_at(const SolidShadows *s, const Crossed *r, size_t at) {
    float x = withinf(r->start[0] + r->step[0] * (float)at, 0.f, (float)(FLOOR - 1) - .01f), z = withinf(r->start[1] + r->step[1] * (float)at, 0.f, (float)(FLOOR - 1) - .01f);
    size_t left = place((double)x), top = place((double)z);
    float fx = x - (float)left, fz = z - (float)top;
    float a = (float)AT(s->floor, top * FLOOR + left), b = (float)AT(s->floor, top * FLOOR + left + 1), c = (float)AT(s->floor, (top + 1) * FLOOR + left), d = (float)AT(s->floor, (top + 1) * FLOOR + left + 1);
    return ((a * (1.f - fx) + b * fx) * (1.f - fz) + (c * (1.f - fx) + d * fx) * fz) / 255.f;
}

// ---- the mesh
void view_measure(SolidMesh *s) {
    V3 lo = v3(3.40282347e38f, 3.40282347e38f, 3.40282347e38f), hi = mul(lo, -1.f);
    for (size_t i = 0; i < s->at.n; i++) { lo = lower(lo, s->at.p[i]); hi = upper(hi, s->at.p[i]); }
    if (!s->at.n) lo = hi = v3(0.f, 0.f, 0.f);
    float far = 0.f, round_ = 0.f;
    s->low = lo;
    s->high = hi;
    s->middle = mul(add(lo, hi), .5f);
    for (size_t i = 0; i < s->at.n; i++) { V3 by = sub(s->at.p[i], s->middle); far = mostf(far, dot(by, by)); round_ = mostf(round_, hypotf(by.c[0], by.c[2])); }
    s->reach = mostf(sqrtf(far), 1e-6f);
    s->round = mostf(round_, s->reach * 1e-3f);
}
SolidWay view_pack(V3 n) {
    V3 u = way(n);
    SolidWay o;
    for (int k = 0; k < 3; k++) { float x = u.c[k] * 32767.f; o.c[k] = (int16_t)(x >= 32767.f ? 32767 : x <= -32768.f ? -32768 : x != x ? 0 : (int)x); }
    return o;
}

// ---- where it is seen from
typedef struct { V3 right, up, back, middle; float near, reach, scale, x, y; } Eye;
static V3 see(const Eye *e, V3 p) {
    V3 by = sub(p, e->middle);
    float x = dot(by, e->right), y = dot(by, e->up), z = dot(by, e->back), near = e->near > 0.f ? 1.f / (1.f - z * e->near) : 1.f;
    return v3(e->x + x * near * e->scale, e->y - y * near * e->scale, e->near > 0.f ? near : 1.f + z / e->reach * .5f);
}
/// A view alone in a picture `wide` by `high`: `panes` for one, and `Eye::new`. `area`: what of the picture it has, left, top, wide and high.
static Eye eye_of(const SolidMesh *s, SolidSight sight, float turn, float tilt, float wide, float high, float *across, float *up, float area[4]) {
    Eye e = {.right = v3(1.f, 0.f, 0.f), .up = v3(0.f, 1.f, 0.f), .back = v3(0.f, 0.f, 1.f), .middle = s->middle, .reach = s->reach, .scale = 1.f};
    *across = *up = area[0] = area[1] = 0.f;
    area[2] = wide;
    area[3] = high;
    if (sight == SOLID_DEPTH) {
        float a = turn * SOLID_RAD, b = withinf(tilt, -89.9f, 89.9f) * SOLID_RAD, st = sinf(a), ct = cosf(a), sp = sinf(b), cp = cosf(b);
        e.right = v3(ct, 0.f, -st);
        e.up = v3(-st * sp, cp, -ct * sp);
        e.back = v3(st * cp, sp, ct * cp);
        e.near = 1.f / (s->reach * AWAY);
        // It is fitted by the round it makes when turned, so turning it changes no size.
        float w = 1e-9f, top = 3.40282347e38f, foot = -3.40282347e38f;
        for (int i = 0; i < 24; i++) {
            float t = (float)i / 24.f * 6.28318530717958647692f, sn = sinf(t), cs = cosf(t);
            for (int k = 0; k < 2; k++) {
                V3 p = see(&e, v3(s->middle.c[0] + sn * s->round, k ? s->high.c[1] : s->low.c[1], s->middle.c[2] + cs * s->round));
                w = mostf(w, fabsf(p.c[0]));
                top = leastf(top, p.c[1]);
                foot = mostf(foot, p.c[1]);
            }
        }
        e.scale = leastf(wide * .45f / w, high * .9f / mostf(foot - top, 1e-9f));
        e.x = 0.f + wide / 2.f;
        e.y = 0.f + high / 2.f - (foot + top) / 2.f * e.scale;
        return e;
    }
    if (sight == SOLID_SIDE) { e.right = v3(0.f, 0.f, -1.f); e.back = v3(1.f, 0.f, 0.f); }
    if (sight == SOLID_TOP) { e.up = v3(0.f, 0.f, -1.f); e.back = v3(0.f, 1.f, 0.f); }
    e.middle = mul(add(s->low, s->high), .5f);
    float size[3], gap = leastf(wide, high) * .1f;
    for (int k = 0; k < 3; k++) size[k] = mostf(s->high.c[k] - s->low.c[k], s->reach * 1e-3f);
    *across = sight == SOLID_SIDE ? size[2] : size[0];
    *up = sight == SOLID_TOP ? size[2] : size[1];
    // Added to nothing, as the columns and rows of a sheet of one are.
    float col = mostf(0.f, *across), row = mostf(0.f, *up), cols = -0.f + col + 0.f + 0.f, rows = -0.f + row + 0.f + 0.f;
    float scale = mostf(leastf((wide - gap * 2.f * 1.f) / cols, (high - gap * 2.f * 1.f) / rows), 0.f);
    float x = (wide - cols * scale - gap * 2.f * 1.f) / 2.f, y = (high - rows * scale - gap * 2.f * 1.f) / 2.f, w = col * scale + gap * 2.f, h = row * scale + gap * 2.f;
    float left = x + (w - *across * scale) / 2.f, top = y + (h - *up * scale) / 2.f, dw = *across * scale, dh = *up * scale;
    area[0] = x;
    area[1] = y;
    area[2] = w;
    area[3] = h;
    e.scale = dw / mostf(*across, 1e-9f);
    e.x = left + dw / 2.f;
    e.y = top + dh / 2.f;
    return e;
}
static bool floor_row(const Eye *e, float x, float y, float level, float at[2], float step[2]) {
    x = (x - e->x) / e->scale;
    y = (e->y - y) / e->scale;
    float z = (level - e->middle.c[1] - e->up.c[1] * y) / (e->back.c[1] - e->up.c[1] * y * e->near), far = 1.f - z * e->near;
    if (!isfinite(z) || far <= .1f) return false;
    V3 p = add(add(mul(e->right, x * far), mul(e->up, y * far)), mul(e->back, z)), s = mul(e->right, far / e->scale);
    at[0] = p.c[0] + e->middle.c[0];
    at[1] = p.c[2] + e->middle.c[2];
    step[0] = s.c[0];
    step[1] = s.c[2];
    return true;
}

// ---- the picture
typedef struct { uint32_t from, to; } Span;
LIST(Span, Spans);
/// What a thread draws a band in. `spans`: the samples of each row anything was drawn on: the rest is not looked at.
typedef struct { Floats near; Ids face; Spans spans; } Drawn;
typedef struct {
    const SolidMesh *s;
    const SolidShadows *shadows;             // NULL in a flat view
    Eye eye;
    V3 flat, shine;
    float floor, linear[256];
    uint8_t screen[4097];
    V3s seen;
    Ids *found;                              // the triangles of each band, in the order of the mesh
    size_t left, top, wide, high, row;       // the part of the picture that is drawn, and how wide all of it is
    uint8_t *out;
} Look;
/// A triangle made ready to be lit, kept while the samples beside each other are its own.
typedef struct { uint32_t of; V3 corners[3], at[3], facing[3], color[3]; bool plain, turned; float by; } Face;

static void face_of(const Look *l, Face *f, uint32_t of) {
    if (f->of == of) return;
    const uint32_t *c = AT(l->s->tris, of).v;
    for (int k = 0; k < 3; k++) {
        SolidWay w = AT(l->s->facing, c[k]);
        Rgba is = AT(l->s->color, c[k]);
        f->corners[k] = AT(l->seen, c[k]);
        f->at[k] = AT(l->s->at, c[k]);
        for (int j = 0; j < 3; j++) { f->facing[k].c[j] = (float)w.c[j] / 32767.f; f->color[k].c[j] = l->linear[is.c[j]]; }
    }
    const Rgba *x = l->s->color.p;
    V3 a = f->corners[0], b = f->corners[1], d = f->corners[2];
    float area = (b.c[0] - a.c[0]) * (d.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (d.c[0] - a.c[0]);
    f->of = of;
    f->plain = !memcmp(&x[c[0]], &x[c[1]], 4) && !memcmp(&x[c[1]], &x[c[2]], 4);
    f->by = 1.f / area;
    f->turned = area > 0.f;
}
static V3 mixed(const V3 v[3], const float s[3]) {
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = v[0].c[k] * s[0] + v[1].c[k] * s[1] + v[2].c[k] * s[2];
    return o;
}
/// The colour of a triangle at a place, as light.
static V3 light_of(const Look *l, const Face *f, float x, float y) {
    V3 a = f->corners[0], b = f->corners[1], c = f->corners[2];
    float v = ((x - a.c[0]) * (c.c[1] - a.c[1]) - (y - a.c[1]) * (c.c[0] - a.c[0])) * f->by, w = ((b.c[0] - a.c[0]) * (y - a.c[1]) - (b.c[1] - a.c[1]) * (x - a.c[0])) * f->by;
    // At its edge a pixel's middle can be outside it: the nearest of it is what is seen.
    float s[3] = {mostf(1.f - v - w, 0.f), mostf(v, 0.f), mostf(w, 0.f)};
    if (l->eye.near > 0.f) { s[0] *= a.c[2]; s[1] *= b.c[2]; s[2] *= c.c[2]; }
    float all = 1.f / (s[0] + s[1] + s[2]);
    for (int k = 0; k < 3; k++) s[k] *= all;
    V3 facing = way(mixed(f->facing, s));
    if (f->turned) facing = mul(facing, -1.f);
    V3 color = f->plain ? f->color[0] : mixed(f->color, s);
    if (!l->shadows) return mul(color, .74f + .26f * mostf(dot(facing, l->flat), 0.f));
    float toward = dot(facing, LIGHT), key = toward > 0.f ? toward * light_at(l->shadows, mixed(f->at, s), toward) : 0.f;
    // The sky over it, the floor's light under it, a little from where the person stands.
    float light = .34f + .16f * facing.c[1] + .14f * mostf(dot(facing, l->eye.back), 0.f) + .62f * key;
    float shine = key > 0.f ? __builtin_powif(mostf(dot(facing, l->shine), 0.f), 32) * .1f * key : 0.f;
    for (int k = 0; k < 3; k++) color.c[k] = color.c[k] * light + shine;
    return color;
}
static V3 tri_way(const SolidMesh *s, uint32_t t) { const uint32_t *c = AT(s->tris, t).v; V3 a = AT(s->at, c[0]); return way(cross(sub(AT(s->at, c[1]), a), sub(AT(s->at, c[2]), a))); }
/// Whether a line is drawn between two samples of a flat view, on the first's side.
static bool line_at(const Look *l, const Drawn *d, size_t here, size_t there) {
    uint32_t a = AT(d->face, here), b = AT(d->face, there);
    const SolidMesh *s = l->s;
    if (a == b) return false;
    if (b == NONE || AT(s->piece, a) != AT(s->piece, b) || fabsf(AT(d->near, here) - AT(d->near, there)) > .015f) return true;
    if (!(fabsf(dot(tri_way(s, a), tri_way(s, b))) < .8f)) return false;
    // Two that meet at a corner lit as one are a curve cut coarsely, not an edge.
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        uint32_t p = AT(s->tris, a).v[i], q = AT(s->tris, b).v[j];
        V3 u = AT(s->at, p), v = AT(s->at, q);
        if (p == q || (!memcmp(&s->facing.p[p], &s->facing.p[q], sizeof *s->facing.p) && u.c[0] == v.c[0] && u.c[1] == v.c[1] && u.c[2] == v.c[2])) return false;
    }
    return true;
}
static void draw_row(const Look *l, const Drawn *d, size_t y, size_t line, uint8_t *out) {
    bool flat = !l->shadows, floored = false;
    size_t wide = l->wide * BY;
    Face face = {.of = NONE};
    Span a = AT(d->spans, line), b = AT(d->spans, line + 1);
    size_t from = (a.from < b.from ? a.from : b.from) / BY, until = ((size_t)(a.to > b.to ? a.to : b.to) + BY - 1) / BY, first = from, last = until;
    Crossed row = {0};
    float start[2], step[2];
    if (!flat && l->floor > 0.f && floor_row(&l->eye, .5f, (float)y + .5f, l->s->low.c[1], start, step)) floored = across_floor(l->shadows, start, step, l->wide, &row);
    if (floored) {
        first = from < until && from < row.from ? from : row.from;
        last = from < until && until > row.until ? until : row.until;
    }
    if (first >= last) return;
    for (size_t x = first; x < last && x < l->wide; x++) {
        size_t at = line * wide + x * BY, samples[4] = {at, at + 1, at + wide, at + wide + 1};
        uint32_t f[4];
        V3 sum = v3(0.f, 0.f, 0.f);
        float covered = 0.f, mx = ((float)x + .5f) * (float)BY, my = ((float)y + .5f) * (float)BY;
        for (int k = 0; k < 4; k++) f[k] = AT(d->face, samples[k]);
        bool whole_ = f[0] == f[1] && f[0] == f[2] && f[0] == f[3];
        if (whole_ && f[0] != NONE && !flat) {
            face_of(l, &face, f[0]);
            sum = light_of(l, &face, mx, my);
            covered = 1.f;
        } else if (!whole_ || f[0] != NONE) {
            uint32_t done[4] = {NONE, NONE, NONE, NONE};
            V3 lit_[4] = {{{0.f}}};
            for (int i = 0; i < 4; i++) {
                if (f[i] == NONE) continue;
                int had = 0;
                while (had < i && SPOT(done, had) != f[i]) had++;
                if (had == i) { face_of(l, &face, f[i]); lit_[i] = light_of(l, &face, mx, my); } else lit_[i] = SPOT(lit_, had);
                done[i] = f[i];
                float here = .25f;
                if (flat) {
                    size_t s = samples[i], column = s % wide;
                    bool lined = (column > 0 && line_at(l, d, s, s - 1)) || (column + 1 < wide && line_at(l, d, s, s + 1)) || line_at(l, d, s, s - wide) || line_at(l, d, s, s + wide);
                    here *= lined ? .16f : 1.f;
                }
                sum = add(sum, mul(lit_[i], here));
                covered += .25f;
            }
        }
        float alpha = covered;
        if (covered < 1.f && l->floor > 0.f && floored && x >= row.from && x < row.until) alpha += (1.f - covered) * floor_at(l->shadows, &row, x) * l->floor;
        if (alpha <= 0.f) continue;
        for (int k = 0; k < 3; k++) out[x * 4 + (size_t)k] = SPOT(l->screen, place((double)(withinf(sum.c[k] / alpha, 0.f, 1.f) * 4096.f)));
        out[x * 4 + 3] = byte_(alpha * 255.f + .5f);
    }
}
static void draw_band(const Look *l, size_t at) {
    Mem m;
    Drawn d = {0};
    bool flat = !l->shadows;
    size_t wide = l->wide * BY, count = (size_t)BAND * BY + (flat ? 2 : 0);
    int32_t first = (int32_t)(at * BAND * BY) - flat;
    mem_open(&m);
    SIZED(&m, d.near, count * wide);
    SIZED(&m, d.face, count * wide);
    SIZED(&m, d.spans, count);
    FILL(d.near, 0.f);
    FILL(d.face, NONE);
    FILL(d.spans, ((Span){NONE, 0}));
    for (size_t i = 0; i < l->found[at].n; i++) {
        uint32_t t = l->found[at].p[i];
        const uint32_t *c = AT(l->s->tris, t).v;
        V3 p[3] = {AT(l->seen, c[0]), AT(l->seen, c[1]), AT(l->seen, c[2])};
        for (Rows r = rows_of(p, wide, first, count); row_next(&r); r.row++) {
            Span *s = &AT(d.spans, r.row);
            float *near = SPAN(d.near, r.row * wide + r.start, r.end - r.start);
            uint32_t *face = SPAN(d.face, r.row * wide + r.start, r.end - r.start);
            if (r.start < s->from) s->from = (uint32_t)r.start;
            if (r.end > s->to) s->to = (uint32_t)r.end;
            for (size_t x = 0; x < r.end - r.start; x++) {
                float here = r.near + (float)(int32_t)x * r.across;
                if (here > near[x]) { near[x] = here; face[x] = t; }
            }
        }
    }
    for (size_t row = 0; row < BAND && at * BAND + row < l->high; row++) draw_row(l, &d, at * BAND + row, row * BY + flat, l->out + ((l->top + at * BAND + row) * l->row + l->left) * 4);
    mem_close(&m);
}
static void bands_of(void *of, size_t at, size_t end) { for (; at < end; at++) draw_band(of, at); }
/// Which triangles each band has. A flat view's bands reach one sample past their edges, for the lines between two.
static void find(Mem *m, const Look *l, size_t bands) {
    bool flat = !l->shadows;
    float over = flat ? 1.f : 0.f, wide = (float)(l->wide * BY), high = (float)(l->high * BY);
    for (size_t i = 0; i < l->s->tris.n; i++) {
        const uint32_t *t = l->s->tris.p[i].v;
        V3 a = AT(l->seen, t[0]), b = AT(l->seen, t[1]), c = AT(l->seen, t[2]);
        // A corner at or behind the eye is on no side of the picture: its triangle is left out, as a camera's near plane cuts it.
        if (!flat && !(a.c[2] >= 1e-3f && a.c[2] < 1e3f && b.c[2] >= 1e-3f && b.c[2] < 1e3f && c.c[2] >= 1e-3f && c.c[2] < 1e3f)) continue;
        float area = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]);
        if (area == 0.f || (area > 0.f && !AT(l->s->open, AT(l->s->piece, i)))) continue;
        float left = leastf(leastf(a.c[0], b.c[0]), c.c[0]), right = mostf(mostf(a.c[0], b.c[0]), c.c[0]), low = leastf(leastf(a.c[1], b.c[1]), c.c[1]), top = mostf(mostf(a.c[1], b.c[1]), c.c[1]);
        if (right < .5f || left > wide || top < .5f - over || low > high + over || up_to(low - .5f) >= up_to(top - .5f) || up_to(left - .5f) >= up_to(right - .5f)) continue;
        size_t from = place((double)mostf(low - over, 0.f)) / (BAND * BY), to = place((double)mostf(top + over, 0.f)) / (BAND * BY);
        if (from >= bands) from = bands - 1;
        if (to >= bands) to = bands - 1;
        for (size_t k = from; k <= to; k++) PUSH(m, l->found[k], (uint32_t)i);
    }
}
static void see_some(void *of, size_t i, size_t end) {
    const Look *l = of;
    for (; i < end; i++) {
        V3 p = see(&l->eye, l->s->at.p[i]);
        l->seen.p[i] = v3((p.c[0] - (float)l->left) * (float)BY, (p.c[1] - (float)l->top) * (float)BY, p.c[2]);
    }
}
static size_t cut(float at, uint32_t most) { return place((double)roundf(withinf(at, 0.f, (float)most))); }
void view_shadows(Mem *m, const SolidMesh *s, unsigned threads, SolidShadows *out) { shadows(m, s, threads, out); }
Bytes view_draw(Mem *m, const SolidMesh *s, const SolidShadows *shade, SolidSight sight, float turn, float tilt, uint32_t wide, uint32_t high, unsigned threads, float *across, float *up) {
    Bytes out = {0};
    SIZED(m, out, (size_t)wide * high * 4);
    FILL(out, 0);
    *across = *up = 0.f;
    if (!s->tris.n || !out.n) return out;
    Mem t;
    float area[4];
    mem_open(&t);
    size_t cap = 0;
    Look *l = mem_grow(&t, NULL, &cap, 1, sizeof *l);
    *l = (Look){.s = s, .shadows = sight == SOLID_DEPTH ? shade : NULL, .eye = eye_of(s, sight, turn, tilt, (float)wide, (float)high, across, up, area), .row = wide, .out = out.p};
    // Samples are counted from the corner of what the view has, not of the picture: where one falls on an edge goes by how that is rounded.
    const size_t part[4] = {cut(area[0], wide), cut(area[1], high), cut(area[0] + area[2], wide), cut(area[1] + area[3], high)};
    if (part[0] >= part[2] || part[1] >= part[3]) { mem_close(&t); return out; }
    l->left = part[0];
    l->top = part[1];
    l->wide = part[2] - part[0];
    l->high = part[3] - part[1];
    const size_t bands = (l->high + BAND - 1) / BAND;
    l->flat = way(add(add(mul(l->eye.right, -.4f), mul(l->eye.up, .6f)), mul(l->eye.back, .8f)));
    l->shine = way(add(LIGHT, l->eye.back));
    // The floor goes as it is seen from its edge, and is not there from below.
    l->floor = l->shadows ? withinf(l->eye.back.c[1] * 5.f, 0.f, 1.f) * .5f : 0.f;
    for (int i = 0; i < 256; i++) { float n = (float)i / 255.f; l->linear[i] = n <= .04045f ? n / 12.92f : powf((n + .055f) / 1.055f, 2.4f); }
    for (int i = 0; i < 4097; i++) { float n = (float)i / 4096.f; l->screen[i] = byte_((n <= .0031308f ? n * 12.92f : 1.055f * powf(n, 1.f / 2.4f) - .055f) * 255.f + .5f); }
    SIZED(&t, l->seen, s->at.n);
    share(s->at.n, 4096, threads, see_some, l);
    cap = 0;
    l->found = mem_grow(&t, NULL, &cap, bands, sizeof *l->found);
    find(&t, l, bands);
    share(bands, 1, threads, bands_of, l);
    mem_close(&t);
    return out;
}
