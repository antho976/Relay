// The light on clay, the look form is judged by. How a sculptor lights it: one lamp from the side and above, low enough over what one looks at that this is a middle grey, so that what
// turns to the lamp gets lighter and what turns away darker, by as much either way; a faint one from above on the other side, so that the dark side has form too; hardly any light from all around, for
// that is what makes clay flat; and the hollows dark, from a hair's width to a tenth of the picture. The lamp is set anew for each picture, or a side that looks away from it would lie
// in the dark. No shadow falls from one part on another: its edge would be read as an edge of the form.
#include "review/see.h"

enum { SLICES = SEE_SLICES, STEPS = SEE_STEPS };
#define HALF_PI 1.57079632679489661923f
static V3 seen_as(const Eye *e, V3 v) { return v3(dot(v, e->right), dot(v, e->up), dot(v, e->back)); }
/// Which way most of what is seen looks, by the camera's right, up and back.
static V3 mostly(const Mesh *s, const Eye *e, const SeeSeen *g) {
    enum { EVERY = 5 };
    V3 sum = v3(0.f, 0.f, 0.f);
    size_t many = 0;
    for (size_t y = EVERY / 2; y < g->h; y += EVERY) for (size_t x = EVERY / 2; x < g->w; x += EVERY) {
        const size_t t = g->tri.p[y * g->w + x];
        if (t == SEE_NONE) continue;
        const Tri3 q = review_tri(s, t);
        const V3 n = seen_as(e, unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]))));
        sum = add(sum, n.c[2] < 0.f ? mul(n, -1.f) : n);
        many++;
    }
    // Where it looks every way it looks at the camera.
    return many ? unit(add(mul(sum, 1.f / (float)many), v3(0.f, 0.f, .15f))) : v3(0.f, 0.f, 1.f);
}
SeeClay see_clay_of(const Mesh *s, const SeeCam *cam, const SeeSeen *g, SeeLight light) {
    const Eye *e = &cam->eye;
    const float turn = to_radians(light.turn), tilt = to_radians(light.tilt);
    const V3 lamp = v3(sinf(turn) * cosf(tilt), sinf(tilt), cosf(turn) * cosf(tilt)), to = mostly(s, e, g);
    // As far from upright over what is seen as it is asked to stand from the camera, on the side of the picture it is asked to stand on. Lower than this and a round thing is half black, half white.
    const float up = mostf(lamp.c[2], .3f), side = sqrtf(1.f - leastf(up * up, 1.f));
    V3 over = v3(lamp.c[0], lamp.c[1], 0.f);
    over = unit(sub(over, mul(to, dot(over, to))));
    // Straight opposite, the faint one would take away where the first leaves off, and a stripe of the thing would have no form.
    V3 beside_ = cross(to, over);
    if (beside_.c[1] < 0.f) beside_ = mul(beside_, -1.f);
    SeeClay o = {.cam = cam, .g = g, .key = add(mul(to, up), mul(over, side)), .fill = unit(add(mul(to, .1f), sub(beside_, mul(over, .45f)))), .wrap = .3f * up, .row = {e->right, e->up, e->back}};
    o.half = unit(add(o.key, v3(0.f, 0.f, 1.f)));
    o.gain = 1.f / (up + o.wrap);
    // Two ways across in each of the four looks of a pixel: eight in all, and no weave of its own.
    o.wide = mostf((float)(g->w < g->h ? g->w : g->h) * .1f, 6.f);
    for (size_t k = 0; k < 4 * SLICES; k++) {
        const float a = 2.f * HALF_PI * ((float)k + .5f) / (float)(4 * SLICES);
        o.way[k] = (V2){{cosf(a), sinf(a)}};
        for (size_t nth = 0; nth < 4; nth++) for (size_t i = 0; i < 2 * STEPS; i++) {
            const float s = i < STEPS ? -1.f : 1.f, part = ((float)(i % STEPS) + ((float)nth + .5f) * .25f) / (float)STEPS, far = mostf(part * part * o.wide, 1.f + (float)(i % STEPS));
            const float x = roundf(s * o.way[k].c[0] * far), y = roundf(s * o.way[k].c[1] * far);
            o.step[k][nth][i / STEPS][i % STEPS] = (SeeStep){(int32_t)x, (int32_t)y, x * x + y * y};
        }
    }
    return o;
}
/// A look that fell between two triangles sees what is round it, or it would be a pore.
void see_clay_whole(SeeSeen *g) {
    const size_t w = g->w;
    for (size_t y = 1; y + 1 < g->h; y++) for (size_t x = 1; x + 1 < w; x++) {
        const size_t i = y * w + x;
        if (g->tri.p[i] != SEE_NONE || g->tri.p[i - 1] == SEE_NONE || g->tri.p[i + 1] == SEE_NONE || g->tri.p[i - w] == SEE_NONE || g->tri.p[i + w] == SEE_NONE) continue;
        g->tri.p[i] = g->tri.p[i - 1];
        g->z.p[i] = g->z.p[i - 1];
    }
}
/// The angle of a cosine, to a ten thousandth: this is asked of every pixel sixteen times.
static float angle_of(float c) {
    const float x = leastf(fabsf(c), 1.f), a = sqrtf(1.f - x) * (1.5707288f + x * (-.2121144f + x * (.0742610f - .0187293f * x)));
    return c < 0.f ? 2.f * HALF_PI - a : a;
}
/// How open the sky is over a pixel, 0 to 1: how high what is round it stands on both sides of it, along lines through it (Jimenez and others, 2016, "Practical realtime strategies for
/// accurate indirect occlusion"). A plane, however it leans, is open.
static float open_(const SeeClay *c, size_t x, size_t y, V3 n) {
    static const int FIRST[4] = {0, 2, 3, 1};
    const SeeSeen *g = c->g;
    const float *z = g->z.p, z0 = z[y * g->w + x], near = mostf(see_pixel(c->cam, g->w, z0), 1e-9f), square = near * near, each = 2.f / (c->wide * near);
    const size_t nth = y % 2 * 2 + x % 2;
    float sum = 0.f;
    for (size_t k = 0; k < SLICES; k++) {
        const size_t line = (size_t)FIRST[nth] + 4 * k;
        const V2 way = c->way[line];
        // The surface's way up within this slice, and its lean there.
        const float along = n.c[0] * way.c[0] - n.c[1] * way.c[1], tall = sqrtf(along * along + n.c[2] * n.c[2]), sine = along / tall, cosine = n.c[2] / tall;
        float arc = 0.f;
        for (int side = 0; side < 2; side++) {
            const float s = side ? 1.f : -1.f, low = -s * sine;
            const SeeStep *step = c->step[line][nth][side];
            float high = low;
            for (size_t i = 0; i < STEPS; i++) {
                const int64_t sx = (int64_t)x + step[i].x, sy = (int64_t)y + step[i].y;
                if (sx < 0 || sy < 0 || sx >= (int64_t)g->w || sy >= (int64_t)g->h) break;
                const float up = z0 - z[(size_t)sy * g->w + (size_t)sx];
                if (!isfinite(up)) continue;
                const float flat = step[i].far * square, is = up / sqrtf(flat + up * up);
                if (is <= high) continue;
                high = mostf(high, low + (is - low) * withinf(2.f - each * sqrtf(flat + .03f * up * up), 0.f, 1.f));
            }
            // The light between the surface's way up and what stands highest on this side.
            const float h = s * angle_of(high), twice = 2.f * high * high - 1.f, across = 2.f * s * high * sqrtf(mostf(1.f - high * high, 0.f));
            arc += .25f * (cosine - (twice * cosine + across * sine) + 2.f * h * sine);
        }
        sum += tall * arc;
    }
    return withinf(sum / (float)SLICES, 0.f, 1.f);
}
float see_clay(const SeeClay *c, size_t i, V3 way) {
    const V3 n = v3(dot(way, c->row[0]), dot(way, c->row[1]), mostf(dot(way, c->row[2]), .02f));
    const float open = open_(c, i % c->g->w, i / c->g->w, n), hollow = open * open * open;
    const float shine = mostf(dot(n, c->half), 0.f), four = shine * shine * shine * shine;
    // It goes into the dark without an edge.
    const float to = dot(n, c->key) + c->wrap;
    float lit = .135f * (to + sqrtf(to * to + .05f)) * c->gain * (.1f + .9f * hollow);
    // Light beyond a middle one is held back more and more: nothing is white.
    if (lit > .36f) lit = .36f + .28f * (1.f - expf((.36f - lit) / .28f));
    return lit + (.02f + .12f * mostf(dot(n, c->fill), 0.f)) * hollow + .17f * four * four * four * four * four * four * four * hollow;
}
