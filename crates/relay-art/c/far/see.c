// What the shaders of both engines draw (src/godot/relay_art_far.gdshader, relay_art_turn.gdshader; unreal_py/art_far.py), in C, for the tool's own pictures
// and for how like the thing itself it is. The arithmetic is theirs, line for line: a change to one is a change to all.
#include "far/see.h"

static float signed_(float x) { return x < 0.f ? -1.f : 1.f; }
/// Where among the pictures a way falls, 0 to views - 1 each way.
static V2 place_of(const AfarFacts *f, V3 v) {
    if (!f->all) v.c[2] = mostf(v.c[2], 0.f);
    const float sum = mostf(fabsf(v.c[0]) + fabsf(v.c[1]) + fabsf(v.c[2]), 1e-12f);
    float x = v.c[0] / sum, y = v.c[1] / sum;
    if (f->all && v.c[2] < 0.f) { const float a = (1.f - fabsf(y)) * signed_(x), b = (1.f - fabsf(x)) * signed_(y); x = a; y = b; }
    const float ex = f->all ? x : x + y, ey = f->all ? y : x - y, n = (float)(f->views - 1);
    return (V2){{withinf(ex * .5f + .5f, 0.f, 1.f) * n, withinf(ey * .5f + .5f, 0.f, 1.f) * n}};
}
/// A picture at a place, 0 to 1 with v down, as an engine filters it over `wide` of the whole.
static void at(const Picture *p, bool light, float u, float v, float wide, float out[4]) {
    out[0] = out[1] = out[2] = out[3] = 0.f;
    if (!p) return;
    const float px = wide * (float)p->wide;
    const uint32_t n = px > 1.25f ? (uint32_t)leastf(ceilf(px), 6.f) : 1;
    float sum[4] = {0.f};
    for (uint32_t i = 0; i < n * n; i++) {
        const float x = (u + wide * (((float)(i % n) + .5f) / (float)n - .5f)) * (float)p->wide - .5f, y = (v + wide * (((float)(i / n) + .5f) / (float)n - .5f)) * (float)p->high - .5f, x0 = floorf(x), y0 = floorf(y), fx = x - x0, fy = y - y0;
        for (int k = 0; k < 4; k++) {
            const float cx = withinf(x0 + (float)(k & 1), 0.f, (float)(p->wide - 1)), cy = withinf(y0 + (float)(k >> 1), 0.f, (float)(p->high - 1)), w = (k & 1 ? fx : 1.f - fx) * (k >> 1 ? fy : 1.f - fy);
            const Rgba c = p->px[place((double)cy) * p->wide + place((double)cx)];
            for (int q = 0; q < 4; q++) { const float s = (float)c.c[q] / 255.f; sum[q] += w * (light && q < 3 ? material_to_linear(s) : s); }
        }
    }
    for (int q = 0; q < 4; q++) out[q] = sum[q] / (float)(n * n);
}
typedef struct { V3 color, n, glow, at; float a, most, sure, orm[4]; } Sum;      // at: where the picture that is surest finds it, from the middle
static void look(const AfarSheet *s, V2 where, float much, V3 eye, V3 dir, V3 out, float wide, Sum *to) {
    const AfarFacts *f = &s->f;
    const V3 way = afar_way(f->views, f->all, (uint32_t)where.c[0], (uint32_t)where.c[1]);
    V3 right, up, p = f->mid;
    afar_ways(way, &right, &up);
    const float slant = leastf(dot(dir, way), -.05f), cell = f->cell.c[0], over = wide * cell;
    float high = 0.f, u = .5f, v = .5f, c[4], t[4], orm[4], g[4];
    for (int i = 0; i < 3; i++) {
        p = sub(add(eye, mul(dir, (dot(sub(f->mid, eye), way) + high) / slant)), f->mid);
        u = .5f + .5f * dot(p, right) / f->reach; v = .5f - .5f * dot(p, up) / f->reach;
        if (i < 2) { at(s->orm, false, (where.c[0] + withinf(u, .002f, .998f)) * cell, (where.c[1] + withinf(v, .002f, .998f)) * cell, over, orm); high = (orm[3] * 2.f - 1.f) * f->reach; }
    }
    if (!(u >= 0.f && u <= 1.f && v >= 0.f && v <= 1.f)) return;
    const float x = (where.c[0] + u) * cell, y = (where.c[1] + v) * cell;
    at(s->color, true, x, y, over, c);
    at(s->normal, false, x, y, over, t);
    at(s->orm, false, x, y, over, orm);
    at(s->glow, true, x, y, over, g);
    // Where its own depth is not the one it was looked up by, the ray went past an edge: that picture knows less of what is there.
    const float more = (orm[3] * 2.f - 1.f) * f->reach - high, side = dot(dir, way), off = more * sqrtf(mostf(1.f - side * side, 0.f)) / (f->reach * .016f);
    const float seen = c[3] / (1.f + off * off);
    // How far out it lies on the way to the eye, not on this picture's own.
    const V3 there = add(p, mul(way, more));
    orm[3] = dot(there, out);
    const float w = much * seen, nx = t[0] * 2.f - 1.f, ny = t[1] * 2.f - 1.f, nz = sqrtf(mostf(1.f - nx * nx - ny * ny, 0.f));
    to->a += w;
    if (w > to->most) { to->most = w; to->at = there; to->sure = 1.f / (1.f + off * off); }
    to->color = add(to->color, mul(v3(c[0], c[1], c[2]), w));
    to->glow = add(to->glow, mul(v3(g[0], g[1], g[2]), w));
    to->n = add(to->n, mul(add(add(mul(right, nx), mul(up, ny)), mul(way, nz)), w));
    for (int k = 0; k < 4; k++) to->orm[k] += orm[k] * w;
}
/// How much of it a picture has at a place of the thing.
static float has(const AfarSheet *s, V2 where, V3 p, float wide) {
    const AfarFacts *f = &s->f;
    V3 right, up;
    afar_ways(afar_way(f->views, f->all, (uint32_t)where.c[0], (uint32_t)where.c[1]), &right, &up);
    const float u = .5f + .5f * dot(p, right) / f->reach, v = .5f - .5f * dot(p, up) / f->reach, cell = f->cell.c[0];
    float c[4];
    at(s->color, true, (where.c[0] + withinf(u, .002f, .998f)) * cell, (where.c[1] + withinf(v, .002f, .998f)) * cell, wide * cell, c);
    return c[3];
}
static void turned_to(const AfarSheet *s, V3 eye, V3 on, float foot, AfarDot *out) {
    const AfarFacts *f = &s->f;
    const V3 to = sub(eye, f->mid);
    const float turn = atan2f(to.c[0], -to.c[1]), tilt = to_radians(f->tilt);
    const V3 right = v3(cosf(turn), sinf(turn), 0.f), flat = v3(sinf(turn), -cosf(turn), 0.f), dir = unit(sub(on, eye));
    const float slant = dot(dir, flat);
    if (slant > -.02f) return;
    const V3 p = sub(add(eye, mul(dir, dot(sub(f->mid, eye), flat) / slant)), f->mid);
    const float u = .5f + .5f * dot(p, right) / f->reach, v = .5f - .5f * p.c[2] / f->high;
    if (!(u >= 0.f && u <= 1.f && v >= 0.f && v <= 1.f)) return;
    const uint32_t side = (uint32_t)floorf(turn / TAU_F * (float)f->views + .5f + (float)f->views) % f->views, k = s->moment % (f->frames ? f->frames : 1) * f->views + side, wide = f->wide ? f->wide : 1;
    const float x = ((float)(k % wide) + u) * f->cell.c[0], y = ((float)(k / wide) + v) * f->cell.c[1], over = foot / (2.f * f->reach) * f->cell.c[0];
    float c[4], t[4], orm[4], g[4];
    at(s->color, true, x, y, over, c);
    at(s->normal, false, x, y, over, t);
    at(s->orm, false, x, y, over, orm);
    at(s->glow, true, x, y, over, g);
    const V3 way = v3(flat.c[0] * cosf(tilt), flat.c[1] * cosf(tilt), sinf(tilt)), up = cross(way, right);
    const float nx = t[0] * 2.f - 1.f, ny = t[1] * 2.f - 1.f, nz = sqrtf(mostf(1.f - nx * nx - ny * ny, 0.f));
    *out = (AfarDot){.there = c[3], .color = v3(c[0], c[1], c[2]), .glow = v3(g[0], g[1], g[2]), .n = unit(add(add(mul(right, nx), mul(up, ny)), mul(way, nz))), .shade = orm[0], .rough = orm[1], .metal = orm[2]};
}
void afar_see(const AfarSheet *s, V3 eye, V3 on, float foot, AfarDot *out) {
    const AfarFacts *f = &s->f;
    *out = (AfarDot){0};
    if (f->is == RSTAND_TURNING) { turned_to(s, eye, on, foot, out); return; }
    const V3 dir = unit(sub(on, eye)), to = unit(sub(eye, f->mid));
    const V2 where = place_of(f, to), first = {{leastf(floorf(where.c[0]), (float)(f->views - 2)), leastf(floorf(where.c[1]), (float)(f->views - 2))}}, in = {{where.c[0] - first.c[0], where.c[1] - first.c[1]}};
    float much[3] = {leastf(1.f - in.c[0], 1.f - in.c[1]), fabsf(in.c[0] - in.c[1]), leastf(in.c[0], in.c[1])}, all = 0.f;
    for (int k = 0; k < 3; k++) { much[k] *= much[k]; all += much[k]; }
    const float wide = foot / (2.f * f->reach);
    const V2 pick[3] = {first, {{first.c[0] + (in.c[0] > in.c[1] ? 1.f : 0.f), first.c[1] + (in.c[0] > in.c[1] ? 0.f : 1.f)}}, {{first.c[0] + 1.f, first.c[1] + 1.f}}};
    Sum sum = {0};
    for (int k = 0; k < 3; k++) if (much[k] > 0.f) look(s, pick[k], much[k] / all, eye, dir, to, wide, &sum);
    // What is there is there from all sides: where one picture has nothing at that place, the others only seemed to meet something.
    float there = 0.f;
    for (int k = 0; k < 3 && sum.most > .004f; k++) if (much[k] > 0.f) there += much[k] / all * has(s, pick[k], sum.at, wide);
    const float a = 1.f / mostf(sum.a, 1e-4f);
    *out = (AfarDot){.there = there * leastf(3.f * sum.sure, 1.f), .color = mul(sum.color, a), .glow = mul(sum.glow, a), .n = unit(sum.n), .shade = sum.orm[0] * a, .rough = sum.orm[1] * a, .metal = sum.orm[2] * a, .out = sum.orm[3] * a};
}
