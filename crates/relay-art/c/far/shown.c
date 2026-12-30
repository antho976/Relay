// A picture of what stands far away, as an engine's shader would draw it there: for c/ask, whose rays know no shaders.
#include "far/see.h"
#include <float.h>
#include <stdlib.h>

/// One copy: the eye in its own space, its square, and where its pixels lie. `cells`: of its relief, each way.
typedef struct { Put34 put; bool is; V3 eye, mid, right, up, to; float half[2], foot, step; uint32_t moment, side, x, y, cells; } Copy;
LIST(Copy, Copies);
enum { MOST = 1024, WIDE = 8192 };

static V3 put_way(const Put34 *a, V3 p) { V3 o; for (int r = 0; r < 3; r++) o.c[r] = dot(v3(a->m[r][0], a->m[r][1], a->m[r][2]), p); return o; }
/// Back into the space of a copy that is moved, turned and evenly scaled. `size`: how large it is.
static V3 back_way(const Put34 *a, V3 p, float size) { V3 o; for (int c = 0; c < 3; c++) o.c[c] = (a->m[0][c] * p.c[0] + a->m[1][c] * p.c[1] + a->m[2][c] * p.c[2]) / (size * size); return o; }

typedef struct { const AfarSheet *sheet; const Copies *all; Rgba *color, *orm, *glow; float *out; V3 *n; uint32_t wide; float bright; } Work;
static uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + .5f); }
static void rows(void *of, size_t from, size_t to) {
    const Work *w = of;
    for (size_t i = from; i < to; i++) {
        const Copy *c = &AT(*w->all, i);
        if (!c->is) continue;
        AfarSheet s = *w->sheet;
        s.moment = c->moment;
        for (uint32_t y = 0; y < c->side; y++) for (uint32_t x = 0; x < c->side; x++) {
            const float u = ((float)x + .5f) / (float)c->side * 2.f - 1.f, v = 1.f - ((float)y + .5f) / (float)c->side * 2.f;
            AfarDot d;
            afar_see(&s, c->eye, add(c->mid, add(mul(c->right, u * c->half[0]), mul(c->up, v * c->half[1]))), c->foot, &d);
            const size_t at = (size_t)(c->y + y) * w->wide + c->x + x;
            const float lit = 1.f - .5f * (1.f - d.shade);       // half of its own shade falls in the light too, as in the engines
            Rgba col = {{0, 0, 0, byte(d.there)}}, orm = {{255, byte(d.rough), byte(d.metal), 255}}, glow = {{0, 0, 0, 255}};
            for (int k = 0; k < 3; k++) { col.c[k] = byte(material_to_srgb(withinf(d.color.c[k] * lit, 0.f, 1.f))); glow.c[k] = byte(material_to_srgb(withinf(d.glow.c[k], 0.f, 1.f))); }
            w->color[at] = col; w->orm[at] = orm; if (w->glow) w->glow[at] = glow;
            w->out[at] = d.there > .4f ? d.out : FLT_MAX;
            w->n[at] = d.n;
        }
    }
}
static int by_side(const void *a, const void *b) {
    const Copy *const *x = a, *const *y = b;
    return (*x)->side != (*y)->side ? ((*x)->side < (*y)->side ? 1 : -1) : *x < *y ? -1 : *x > *y;
}

bool afar_shown(Mem *m, const AfarFacts *f, const Material *sheet, const AfarEye *eye, unsigned threads, Mesh *mesh, Materials *mats) {
    if ((f->is != RSTAND_IMPOSTOR && f->is != RSTAND_TURNING) || !sheet->color_map.of || !sheet->normal_map.of || !sheet->orm_map.of || !(f->reach > 0.f) || f->views < 2) return false;
    const AfarSheet s = {.f = *f, .color = sheet->color_map.of, .normal = sheet->normal_map.of, .orm = sheet->orm_map.of, .glow = sheet->emit_map.of};
    const Put34 once = {{{1.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}}};
    const size_t n = eye->n ? eye->n : 1;
    Mem own;
    mem_open(&own);
    Copies all = {0};
    double pixels = 0.;
    for (size_t i = 0; i < n; i++) {
        Copy c = {.put = eye->n ? eye->puts[i] : once};
        const float size = (float)cbrt(fabs((double)dot(cross(v3(c.put.m[0][0], c.put.m[1][0], c.put.m[2][0]), v3(c.put.m[0][1], c.put.m[1][1], c.put.m[2][1])), v3(c.put.m[0][2], c.put.m[1][2], c.put.m[2][2]))));
        const V3 there = put_point(&c.put, f->mid);
        c.eye = eye->flat ? add(f->mid, mul(unit(back_way(&c.put, eye->back, size)), f->reach * 1000.f)) : back_way(&c.put, sub(eye->from, v3(c.put.m[0][3], c.put.m[1][3], c.put.m[2][3])), size);
        const V3 to = sub(c.eye, f->mid);
        const float far = len(to);
        // Nearer than its own edge it is no picture any more.
        c.is = size > 0.f && far > f->reach * 1.05f;
        if (f->is == RSTAND_TURNING) {
            const float turn = atan2f(to.c[0], -to.c[1]);
            c.right = v3(cosf(turn), sinf(turn), 0.f); c.up = v3(0.f, 0.f, 1.f); c.to = v3(sinf(turn), -cosf(turn), 0.f);
            c.half[0] = f->reach; c.half[1] = f->high;
            const float dice = sinf(c.put.m[0][3] * 12.9898f - c.put.m[1][3] * 78.233f) * 43758.5453f, begun = dice - floorf(dice), at = f->seconds > 0.f ? eye->time / f->seconds + begun : 0.f;
            c.moment = f->frames ? (uint32_t)floorf((at - floorf(at)) * (float)f->frames) % f->frames : 0;
        } else {
            c.to = unit(to);
            afar_ways(c.to, &c.right, &c.up);
            c.half[0] = c.half[1] = f->reach * leastf(far / sqrtf(mostf(far * far - f->reach * f->reach, 1e-12f)), 2.f);
        }
        c.mid = f->mid;
        c.foot = eye->pixel * (eye->flat ? 1.f : len(sub(there, eye->from))) / size;
        c.side = (uint32_t)withinf(ceilf(2.f * mostf(c.half[0], c.half[1]) / mostf(c.foot, 1e-9f)) + 2.f, 8.f, (float)MOST);
        pixels += (double)c.side * (double)c.side * (c.is ? 1. : 0.);
        PUSH(&own, all, c);
    }
    // So many that they would not fit are drawn coarser, which is seen in none of them.
    const float less = pixels > 6e7 ? (float)sqrt(6e7 / pixels) : 1.f;
    LIST(Copy *, Order);
    Order order = {0};
    SIZED(&own, order, n);
    for (size_t i = 0; i < n; i++) { AT(order, i) = &all.p[i]; all.p[i].side = (uint32_t)mostf((float)all.p[i].side * less, 8.f); }
    qsort(order.p, n, sizeof *order.p, by_side);
    uint32_t x = 0, y = 0, high = 0;
    for (size_t i = 0; i < n; i++) {
        Copy *c = order.p[i];
        if (!c->is) continue;
        if (x + c->side > WIDE) { x = 0; y += high; high = 0; }
        c->x = x; c->y = y;
        x += c->side;
        high = high > c->side ? high : c->side;
    }
    const uint32_t tall = y + high;
    if (!tall) { mem_close(&own); *mesh = (Mesh){0}; return false; }
    LIST(Rgba, Dots);
    Dots color = {0}, orm = {0}, glow = {0};
    Floats out = {0};
    V3s ways = {0};
    const size_t room = (size_t)WIDE * tall;
    SIZED(m, color, room); SIZED(m, orm, room);
    memset(color.p, 0, room * sizeof *color.p); memset(orm.p, 0, room * sizeof *orm.p);
    if (s.glow) { SIZED(m, glow, room); memset(glow.p, 0, room * sizeof *glow.p); }
    SIZED(&own, out, room); SIZED(&own, ways, room);
    Work w = {&s, &all, color.p, orm.p, glow.p, out.p, ways.p, WIDE, 1.f};
    share(n, 1, threads, rows, &w);

    V3s at = {0}, normal = {0};
    V2s uv = {0};
    Tris tris = {0};
    for (size_t i = 0; i < n; i++) {
        const Copy *c = &all.p[i];
        if (!c->is) continue;
        // A corner of the relief every third pixel; each as far out as what is there round it, on the whole.
        const uint32_t cells = (uint32_t)within((double)c->side / 3., 2., 200.);
        const float step = (float)c->side / (float)cells;
        const size_t first = at.n;
        Floats deep = {0};
        for (uint32_t gy = 0; gy <= cells; gy++) for (uint32_t gx = 0; gx <= cells; gx++) {
            const float px = (float)gx * step, py = (float)gy * step;
            float sum = 0.f, many = 0.f;
            V3 way = v3(0.f, 0.f, 0.f);
            const int r = (int)ceilf(step);
            for (int dy = -r; dy < r; dy++) for (int dx = -r; dx < r; dx++) {
                const int qx = (int)px + dx, qy = (int)py + dy;
                if (qx < 0 || qy < 0 || qx >= (int)c->side || qy >= (int)c->side) continue;
                const size_t q = (size_t)(c->y + (uint32_t)qy) * WIDE + c->x + (uint32_t)qx;
                if (AT(out, q) == FLT_MAX) continue;
                sum += AT(out, q); many += 1.f;
                way = add(way, AT(ways, q));
            }
            PUSH(&own, deep, many > 0.f ? sum / many : FLT_MAX);
            const V3 on = add(c->mid, add(mul(c->right, (px / (float)c->side * 2.f - 1.f) * c->half[0]), mul(c->up, (1.f - py / (float)c->side * 2.f) * c->half[1]))), dir = unit(sub(on, c->eye));
            const float slant = leastf(dot(dir, c->to), -.05f), more = many > 0.f ? sum / many : 0.f;
            const V3 p = add(c->eye, mul(dir, (dot(sub(c->mid, c->eye), c->to) + more) / slant));
            PUSH(m, at, put_point(&c->put, p));
            PUSH(&own, normal, unit(put_way(&c->put, many > 0.f && len(way) > 0.f ? unit(way) : c->to)));
        }
        for (uint32_t gy = 0; gy < cells; gy++) for (uint32_t gx = 0; gx < cells; gx++) {
            const uint32_t a = gy * (cells + 1) + gx, four[4] = {a, a + 1, a + cells + 2, a + cells + 1};
            bool any = false;
            for (int k = 0; k < 4; k++) any |= AT(deep, four[k]) != FLT_MAX;
            if (!any) continue;
            const uint32_t b = (uint32_t)first;
            PUSH(m, tris, ((Tri){{b + four[0], b + four[2], b + four[1]}}));
            PUSH(m, tris, ((Tri){{b + four[0], b + four[3], b + four[2]}}));
            for (int k = 0; k < 6; k++) {
                const uint32_t q = four[(int)"\0\2\1\0\3\2"[k]], qx = q % (cells + 1), qy = q / (cells + 1);
                PUSH(m, uv, ((V2){{((float)c->x + withinf((float)qx * step, .5f, (float)c->side - .5f)) / (float)WIDE, 1.f - ((float)c->y + withinf((float)qy * step, .5f, (float)c->side - .5f)) / (float)tall}}));
            }
        }
    }
    *mesh = mesh_of_tris(m, at, tris);
    V3s corner = {0};
    Ids none = {0};
    SIZED(m, corner, mesh->corners.n);
    for (size_t i = 0; i < corner.n; i++) corner.p[i] = AT(normal, AT(mesh->corners, i));
    SIZED(m, none, faces_of(mesh));
    FILL(none, 0);
    bool well = mesh_set(m, mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = uv});
    well = well && mesh_set(m, mesh, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = corner});
    well = well && mesh_set(m, mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = none});
    mem_close(&own);
    if (!well) return false;
    Material o = *sheet;
    LIST(Picture, Pictures);
    Pictures pics = {0};
    PUSH(m, pics, ((Picture){.wide = WIDE, .high = tall, .px = color.p}));
    PUSH(m, pics, ((Picture){.wide = WIDE, .high = tall, .px = orm.p}));
    if (s.glow) PUSH(m, pics, ((Picture){.wide = WIDE, .high = tall, .px = glow.p}));
    o.color_map = material_laid(&pics.p[0], 1.f);
    o.orm_map = material_laid(&pics.p[1], 1.f);
    o.normal_map = (MatLaid){0};
    o.emit_map = s.glow ? material_laid(&pics.p[2], 1.f) : (MatLaid){0};
    o.holes = HOLES_CUT;
    o.cut = .4f;
    o.shine *= 1.f - .8f * f->leafy;                       // what lies deep in a crown mirrors no sky
    *mats = (Materials){0};
    PUSH(m, *mats, o);
    return true;
}
