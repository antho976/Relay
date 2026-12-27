#include "render/eye.h"

View eye_view(void) { return (View){.turn = 30.f, .tilt = 15.f, .lens = 85.f, .fill = .86f}; }

bool eye_goes(const View *v, V3 middle, EyeGoes *out) {
    *out = (EyeGoes){v->to.is ? v->to.at : middle, to_radians(v->spin), {to_radians(v->pan[0]), to_radians(v->pan[1])}, v->speed};
    V3 s = v->speed;
    return out->spin != 0.f || out->pan[0] != 0.f || out->pan[1] != 0.f || s.c[0] != 0.f || s.c[1] != 0.f || s.c[2] != 0.f;
}

void eye_ways(const View *v, V3 middle, V3 out[3]) {
    V3 back, off = sub(v->from.at, v->to.is ? v->to.at : middle);
    float turn = to_radians(v->turn), st = sinf(turn), ct = cosf(turn);
    if (v->from.is && len(off) > 1e-9f) back = unit(off);
    else { float tilt = to_radians(withinf(v->tilt, -90.f, 90.f)), sp = sinf(tilt), cp = cosf(tilt); back = v3(st * cp, -ct * cp, sp); }
    V3 side = cross(v3(0.f, 0.f, 1.f), back);
    // Straight down or up, the picture's top is away from the front.
    V3 right = len(side) > 1e-4f ? unit(side) : v3(ct, st, 0.f), up = cross(back, right);
    float roll = to_radians(v->roll), s = sinf(roll), c = cosf(roll);
    out[0] = add(mul(right, c), mul(up, s)); out[1] = add(mul(up, c), mul(right, -s)); out[2] = back;
}

static V3 put(const V3 w[3], V3 q) { return add(add(mul(w[0], q.c[0]), mul(w[1], q.c[1])), mul(w[2], q.c[2])); }

Eye eye_fit(const View *v, const uint32_t size[2], const V3 *points, size_t n, V3 middle, float reach) {
    V3 w[3];
    eye_ways(v, middle, w);
    V3 right = w[0], up = w[1], back = w[2];
    float across = (float)(size[0] > size[1] ? size[0] : size[1]), part[2], half[2];
    for (int k = 0; k < 2; k++) { part[k] = (float)size[k] / across; half[k] = part[k] * 18.f / v->lens; }
    // What each side of the picture has to hold, as a camera at the origin would see it.
    float fill = withinf(v->fill, .05f, 1.f), far[4] = {-FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
    V3 low = v3(FLT_MAX, FLT_MAX, FLT_MAX), high = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < n; i++) {
        V3 p = points[i], q = v3(dot(p, right), dot(p, up), dot(p, back));
        for (int k = 0; k < 2; k++) {
            float t = half[k] * fill;
            far[k * 2] = mostf(far[k * 2], q.c[k] + t * q.c[2]);
            far[k * 2 + 1] = mostf(far[k * 2 + 1], t * q.c[2] - q.c[k]);
        }
        low = lower(low, q); high = upper(high, q);
    }
    if (low.c[0] > high.c[0]) {
        low = v3(-1.f, -1.f, -1.f); high = v3(1.f, 1.f, 1.f);
        for (int k = 0; k < 4; k++) far[k] = 1.f + half[k / 2] * fill;
    }
    float near = v->focus.is ? dot(v->focus.at, back) : v->from.is && v->to.is ? dot(v->to.at, back) : (high.c[2] + low.c[2]) / 2.f + (high.c[2] - low.c[2]) * .2f;
    if (v->flat) {
        float span[2] = {high.c[0] - low.c[0], high.c[1] - low.c[1]};
        float a = v->across.is ? v->across.x : mostf(mostf(span[0] / part[0], span[1] / part[1]), 1e-6f) / fill;
        float mid[2] = {(high.c[0] + low.c[0]) / 2.f, (high.c[1] + low.c[1]) / 2.f};
        if (v->to.is || v->from.is) { V3 t = v->to.is ? v->to.at : v->from.at; mid[0] = dot(t, right); mid[1] = dot(t, up); }
        float z = high.c[2] + mostf(reach, 1e-3f);
        return (Eye){.at = put(w, v3(mid[0], mid[1], z)), .right = right, .up = up, .back = back, .half = {part[0] * a / 2.f, part[1] * a / 2.f}, .flat = true, .focus = z - near};
    }
    V3 at;
    if (v->from.is) at = v->from.at;
    else {
        float z = -FLT_MAX, mid[2];
        for (int k = 0; k < 2; k++) { z = mostf(z, (far[k * 2] + far[k * 2 + 1]) / (2.f * half[k] * fill)); mid[k] = (far[k * 2] - far[k * 2 + 1]) / 2.f; }
        z = mostf(z, high.c[2] + reach * .02f);
        // Looked at on purpose: it is in the middle, and the camera only as far as it was.
        at = v->to.is ? add(v->to.at, mul(back, z - dot(v->to.at, back))) : put(w, v3(mid[0], mid[1], z));
    }
    return (Eye){.at = at, .right = right, .up = up, .back = back, .half = {half[0], half[1]}, .lens = v->fstop.is ? v->lens / 1000.f / (2.f * mostf(v->fstop.x, .1f)) : 0.f, .focus = mostf(dot(at, back) - near, 1e-4f)};
}

Eye eye_over(Eye e, float floor, float least) {
    float foot = e.at.c[2] - fabsf(e.right.c[2]) * e.half[0] - fabsf(e.up.c[2]) * e.half[1];
    if (e.flat && e.back.c[2] > 1e-3f && foot < floor + least) {
        float more = (floor + least - foot) / e.back.c[2];
        e.at = add(e.at, mul(e.back, more));
        e.focus += more;
    }
    return e;
}

static V3 about(V3 v, V3 a, float r) {
    if (r == 0.f) return v;
    float s = sinf(r / 2.f), c = cosf(r / 2.f);
    V3 u = mul(unit(a), s), t = mul(cross(u, v), 2.f);
    return add(add(v, mul(t, c)), cross(u, t));
}
Eye eye_gone(const Eye *e, const EyeGoes *g, float by) {
    Eye o = *e;
    V3 z = v3(0.f, 0.f, 1.f), *ways[3] = {&o.right, &o.up, &o.back};
    float spin = g->spin * by;
    for (int k = 0; k < 3; k++) *ways[k] = about(about(about(*ways[k], e->right, g->pan[1] * by), e->up, -g->pan[0] * by), z, spin);
    o.at = add(add(g->about, about(sub(e->at, g->about), z, spin)), mul(g->shift, by));
    o.goes = false; o.go = (EyeGoes){0};
    return o;
}

static void ray(const Eye *e, float x, float y, Sampler *r, V3 *o, V3 *d) {
    float s[2];
    eye_slope(e, x, y, s);
    V3 across = add(mul(e->right, s[0]), mul(e->up, s[1]));
    if (e->flat) { *o = add(e->at, across); *d = mul(e->back, -1.f); return; }
    V3 way = sub(across, e->back);
    if (e->lens <= 0.f) { *o = e->at; *d = unit(way); return; }
    V2 p = sample_disc(r ? draw_two(r) : (V2){{0.f, 0.f}});
    *o = add(e->at, add(mul(e->right, p.c[0] * e->lens), mul(e->up, p.c[1] * e->lens)));
    *d = unit(sub(add(e->at, mul(way, e->focus)), *o));
}
void eye_ray(const Eye *e, float x, float y, float when, Sampler *r, V3 *o, V3 *d) {
    if (!e->goes) { ray(e, x, y, r, o, d); return; }
    Eye g = eye_gone(e, &e->go, when - .5f);
    ray(&g, x, y, r, o, d);
}

/// Which way in the picture (across and down) something goes that a ray `d` meets, twice as far round, so that it is the same for both
/// ways along it; as long as `way` is.
void eye_along(const Eye *e, V3 way, V3 d, float out[2]) {
    float x = dot(way, e->right), y = dot(way, e->up), z = dot(way, e->back);
    if (e->flat) y = -y;
    else { float a = dot(d, e->right), b = dot(d, e->up), c = dot(d, e->back), px = a * z - x * c; y = y * c - b * z; x = px; }
    float all = x * x + y * y;
    if (all <= 1e-20f) { out[0] = out[1] = 0.f; return; }
    float k = len(way) / all;
    out[0] = (x * x - y * y) * k; out[1] = 2.f * x * y * k;
}

Eye eye_part(const Eye *e, const float p[4]) {
    Eye o = *e;
    eye_slope(e, (p[0] + p[2]) / 2.f, (p[1] + p[3]) / 2.f, o.off);
    o.half[0] = e->half[0] * (p[2] - p[0]); o.half[1] = e->half[1] * (p[3] - p[1]);
    return o;
}
void eye_pixels(const Eye *e, uint32_t across, float out[2]) {
    float one = 2.f * e->half[0] / (float)across;
    out[0] = e->flat ? one : 0.f; out[1] = e->flat ? 0.f : one;
}
float eye_pixel(const Eye *e, V3 p, uint32_t across) { return 2.f * e->half[0] / (float)across * (e->flat ? 1.f : mostf(-dot(sub(p, e->at), e->back), 1e-6f)); }
void eye_see(const Eye *e, V3 p, float out[2]) {
    V3 q = sub(p, e->at);
    float z = e->flat ? 1.f : mostf(-dot(q, e->back), 1e-9f);
    out[0] = ((dot(q, e->right) / z - e->off[0]) / e->half[0] + 1.f) / 2.f;
    out[1] = (1.f - (dot(q, e->up) / z - e->off[1]) / e->half[1]) / 2.f;
}
