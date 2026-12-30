// What a place on the surface has of the strokes that lie on it.
#include "brush/brush.h"
#include <float.h>
#include "paint/uv.h"

static float ease(float a, float b, float x) { const float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static float luck(int32_t i, int32_t k, uint32_t seed) { return noise_unit(noise_hash(i, k, 173, seed)); }
/// Smooth numbers, 0 to 1, over a stroke's own two ways: across it by its hairs, along it far slower.
static float streak(float x, float y, uint32_t seed) {
    const float fx = floorf(x), fy = floorf(y), tx = ease(0.f, 1.f, x - fx), ty = ease(0.f, 1.f, y - fy);
    const int32_t i = (int32_t)withinf(fx, -1e8f, 1e8f), k = (int32_t)withinf(fy, -1e8f, 1e8f);
    const float a = luck(i, k, seed), b = luck(i + 1, k, seed), c = luck(i, k + 1, seed), d = luck(i + 1, k + 1, seed);
    return a + (b - a) * tx + (c - a + (a - b - c + d) * tx) * ty;
}
/// How much of a stroke covers a place, how thick it lies there, and how far its hair strays in tone.
typedef struct { float much, thick, stray; } Lies;
/// `v`: across it, -1 to 1 at its rims; `over`: how far past its end or before its beginning, in halves of its width; `late`: how far past its middle, in the same.
static Lies lies(const BrushLaid *l, const BrushStroke *s, float v, float over, float late, float along, float half, float px) {
    enum { HAIRS = 20 };
    const float q = withinf(late * half / (s->long_ + half) + .5f, 0.f, 1.f), fine = withinf(half / mostf(px, 1e-9f), 0.f, 1e6f);
    // As many hairs as there are pixels for, two for each; where there are too few to tell apart, only what they come to on the whole.
    const float hairs = leastf((float)HAIRS, fine), shows = ease(2.f, 6.f, hairs), x = (v * .5f + .5f) * hairs;
    float h = .5f, slow = .5f;
    if (l->hair > 0.f || l->much > 0.f) {
        const float far = along / mostf(half, 1e-9f);
        h = .55f * streak(x, far * .35f, s->luck) + .45f * streak(x * 2.1f + 7.f, far * .9f, s->luck ^ 0x5bd1e995u);
        slow = streak(x * .35f + 3.f, far * .12f, s->luck ^ 0x2c1b3c6du);
        h = .5f + (h - .5f) * shows;
    }
    // Its hairs do not all begin and end at one place: a stiff brush leaves a ragged end, a spray a round one.
    const float rag = l->hair * (.55f + .55f * ease(-.6f, .6f, late)) * h, e = mostf(over, 0.f), r = sqrtf(v * v + e * e * (1.f - .4f * l->hair)) + (over > -1.5f ? rag * ease(-1.5f, .5f, over) : 0.f);
    const float rim = 1.f - ease(1.f - mostf(l->soft, 1.f / mostf(fine, 1.f)), 1.f + .5f / mostf(fine, 1.f), r * (1.f + l->hair * .16f * (slow - .5f)));
    if (rim <= 0.f) return (Lies){0};
    // Where paint runs out the hairs that carried least go bare first, then all but a few.
    const float dry = l->load < 1.f ? ease(l->load * .55f, l->load * 1.25f + .05f, q) : 0.f, bare = l->hair * (.10f + .28f * v * v * v * v) + dry * (.25f + .65f * mostf(l->hair, .3f));
    const float full = bare > 0.f ? ease(bare - .16f, bare + .16f, h * .72f + slow * .28f + .04f) : 1.f;
    const float thin = 1.f - dry * (1.f - l->hair) * .85f;
    // What runs begins as a wet place, not at a line.
    const float from = l->runs ? ease(-.2f, 3.f, along / mostf(half, 1e-9f)) : 1.f;
    Lies o = {.much = rim * full * thin * l->much * from, .stray = (h - .5f) * l->hair};
    const float side = fabsf(v), lip = ease(.62f, .86f, side) * (1.f - ease(.90f, 1.02f, side));
    o.thick = o.much * withinf((.42f + .22f * l->hair * (h - .5f) * 2.f + .45f * lip * (1.f - .5f * l->soft)) * (1.f - .6f * dry) + (s->ends && l->load >= 1.f ? .25f * ease(-1.f, .2f, over) * ease(-.2f, .6f, late) : 0.f), 0.f, 1.f);
    return o;
}

static size_t cube_on(const BrushLaid *l, float x, int k) { const size_t i = place((double)((x - l->lo.c[k]) / l->cell)); return i < l->many[k] ? i : l->many[k] - 1; }
void brush_has(const BrushLaid *l, const Batch *b, BrushHas *out) {
    enum { FEW = 16 };
    for (size_t i = 0; i < b->p.n; i++) out[i] = (BrushHas){0};
    if (!l->which.n) return;
    if (b->n.n != b->p.n) give_up("strokes asked for places without a way out of them");
    Mem own;
    mem_open(&own);
    Ids near = {0};
    size_t n = FEW;
    for (size_t from = 0; from < b->p.n; from += n) {
        // Neighbours are looked up together; where they lie far apart, as the corners of a mesh do, each by itself.
        n = b->p.n - from < FEW ? b->p.n - from : FEW;
        for (size_t i = 1; i < n; i++) if (!(len(sub(b->p.p[from + i], b->p.p[from])) < l->cell * 2.f)) n = i;
        const V3 *p = SPAN(b->p, from, n), *way = SPAN(b->n, from, n);
        V3 lo = p[0], hi = p[0];
        for (size_t i = 1; i < n; i++) { lo = lower(lo, p[i]); hi = upper(hi, p[i]); }
        size_t a[3], z[3];
        bool off = false;
        for (int k = 0; k < 3; k++) { off |= hi.c[k] < l->lo.c[k] || lo.c[k] > l->lo.c[k] + l->cell * (float)l->many[k]; a[k] = cube_on(l, lo.c[k], k); z[k] = cube_on(l, hi.c[k], k); }
        if (off) continue;
        near.n = 0;
        for (size_t c = a[2]; c <= z[2]; c++) for (size_t e = a[1]; e <= z[1]; e++) for (size_t d = a[0]; d <= z[0]; d++) {
            const size_t at = (c * l->many[1] + e) * l->many[0] + d;
            for (uint32_t i = AT(l->start, at), end = AT(l->start, at + 1); i < end; i++) {
                const uint32_t k = AT(l->which, i);
                const BrushKnot *u = &AT(l->knots, k), *v = &AT(l->knots, k + 1);
                const float r = mostf(u->half, v->half) * 1.6f + b->px;
                bool far = false;
                for (int j = 0; j < 3; j++) far |= mostf(u->p.c[j], v->p.c[j]) + r < lo.c[j] || leastf(u->p.c[j], v->p.c[j]) - r > hi.c[j];
                if (!far) PUSH(&own, near, k);
            }
        }
        // In the order they were laid, each piece once, though it is in several cubes.
        for (size_t i = 1; i < near.n; i++) { const uint32_t v = near.p[i]; size_t k = i; for (; k && near.p[k - 1] > v; k--) near.p[k] = near.p[k - 1]; near.p[k] = v; }
        size_t many = 0;
        for (size_t i = 0; i < near.n; i++) if (!many || near.p[many - 1] != near.p[i]) near.p[many++] = near.p[i];
        for (size_t i = 0; i < n && many; i++) {
            BrushHas *o = &out[from + i];
            float rest = 1.f, all = 0.f, each = 0.f, along = 0.f;
            int top = 0;
            // From the uppermost down, until nothing is seen through what lies over it.
            for (size_t e = many; e && rest > .004f;) {
                const uint32_t s = AT(l->whose, near.p[e - 1]);
                const BrushStroke *of = &AT(l->all, s);
                float best = FLT_MAX, t_ = 0.f;
                uint32_t on = NONE;
                for (; e && AT(l->whose, near.p[e - 1]) == s; e--) {
                    const BrushKnot *u = &l->knots.p[near.p[e - 1]], *v = u + 1;
                    const V3 g = sub(v->p, u->p), d = sub(p[i], u->p);
                    const float t = withinf(dot(d, g) / mostf(dot(g, g), 1e-20f), 0.f, 1.f), far = len(sub(d, mul(g, t)));
                    if (far < best && dot(way[i], lerp(u->n, v->n, t)) > .15f) { best = far; t_ = t; on = near.p[e - 1]; }
                }
                if (on == NONE) continue;
                const BrushKnot *u = &l->knots.p[on], *v = u + 1;
                const float half = u->half + (v->half - u->half) * t_, long_ = v->along - u->along;
                if (!(half > 0.f) || best > half * 1.6f + b->px) continue;
                const V3 g = sub(v->p, u->p), across = unit(cross(lerp(u->n, v->n, t_), g)), d = sub(p[i], lerp(u->p, v->p, t_));
                float side = dot(d, across), over = -(leastf(u->along + long_ * t_, of->long_ - u->along - long_ * t_)) / half;
                const bool first = on == of->from && t_ <= 0.f, last = on + 2 == of->from + of->n && t_ >= 1.f;
                float late = u->along + long_ * t_ - of->long_ * .5f;
                if ((first && of->begins) || (last && of->ends)) { const float past = fabsf(dot(d, unit(g))); over = past / half; late += last ? past : -past; }
                // Round a bend it is as far off as it is.
                else side = side < 0.f ? -best : best;
                const Lies h = lies(l, of, side / half, over, late / half, withinf(u->along + long_ * t_, 0.f, of->long_), half, b->px);
                if (h.much <= 0.f) continue;
                const float w = h.much * rest;
                if (top < BRUSH_TOP) { o->of[top] = s; o->stray[top] = h.stray; o->seen[top] = w; top++; } else o->seen[BRUSH_TOP - 1] += w;
                each += of->each * w; along += (of->long_ > 0.f ? withinf((u->along + long_ * t_) / of->long_, 0.f, 1.f) : 0.f) * w; all += w;
                o->thick += h.thick * rest;
                rest *= 1.f - h.much;
            }
            o->paint = all;
            if (all > 0.f) { o->each = each / all; o->along = along / all; }
        }
    }
    mem_close(&own);
}

V3 brush_tone(const D3s *c, float t) {
    if (!c->n) return v3(.5f, .5f, .5f);
    const float x = withinf(t, 0.f, 1.f) * (float)(c->n - 1);
    const size_t i = (size_t)x < c->n - 1 ? (size_t)x : c->n - 1, k = i + 1 < c->n ? i + 1 : i;
    return lerp(narrow(c->p[i]), narrow(c->p[k]), x - (float)i);
}
V3 brush_colour(const BrushLaid *l, const BrushHas *h, const D3s *colours, const D3s *at, double sharp) {
    V3 sum = v3(0.f, 0.f, 0.f);
    float all = 0.f;
    for (int k = 0; k < BRUSH_TOP && h->seen[k] > 0.f; k++) {
        const BrushStroke *s = &AT(l->all, h->of[k]);
        V3 c;
        if (at->n) {
            brush_between(at, colours->p->c, colours->n, 3, sharp, (V3s){(V3 *)(uintptr_t)&AT(l->knots, s->from + s->n / 2).p, 1, 1}, c.c);
            // No two dabs of one mixing are quite as light.
            c = mul(c, 1.f + l->uneven * (.5f * (s->each - .5f) + .3f * h->stray[k]));
        } else c = brush_tone(colours, s->tone + h->stray[k] * .22f * l->uneven);
        sum = add(sum, mul(c, h->seen[k]));
        all += h->seen[k];
    }
    return all > 0.f ? mul(sum, 1.f / all) : brush_tone(colours, .5f);
}
