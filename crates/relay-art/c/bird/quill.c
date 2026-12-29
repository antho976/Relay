// One feather: thin, closed, its shaft raised, its two vanes hanging a little to either side.
#include "bird/work.h"

/// How wide it is so far along, of its whole width.
static float full(const Quill *q, float v) {
    const float from = q->flat ? .72f + .28f * ease(v / .4f) : .30f + .70f * ease(v / .30f), t = withinf((v - (1.f - .42f * (1.05f - .55f * q->blunt))) / (.42f * (1.05f - .55f * q->blunt)), 0.f, 1.f);
    return from * powf(mostf(1.f - powf(t, 1.f + 1.6f * q->blunt), 0.f), .42f + .55f * (1.f - q->blunt));
}
static void tri(Mem *m, Rind *s, uint32_t a, uint32_t b, uint32_t c) { PUSH(m, s->tris, (Tri){{a, b, c}}); }
void quill_put(Mem *m, const Quill *q, BirdPart *part, Floats *along) {
    Rind *to = &part->skin;
    Sixes *still = &part->still;
    const V3 none = v3(0.f, 0.f, 0.f);
    const uint32_t first = (uint32_t)to->at.n, w = q->under ? 5 : q->flat ? 3 : 4;
    const size_t last = q->rows - 1;
    for (size_t i = 0; i < q->rows; i++) {
        const float f = i < last ? full(q, q->v[i]) : 0.f, a = q->wide * q->lead * f, b = q->wide * (1.f - q->lead) * f, t = q->thick * (1.f - .6f * q->v[i]);
        const V3 at = q->at[i], side = q->side[i], up = q->up[i];
        const float hang = q->arch * q->wide * f * f;
        if (i == last) {
            PUSH(m, to->at, at);
            PUSH(m, *still, (Six){{0.f, 1.f, (float)q->zone + (q->rolled ? .25f : 0.f), q->own, q->long_, q->wide}});
            PUSH(m, *along, 1.f);
            PUSH(m, part->up, q->soft ? up : none);
            break;
        }
        const V3 p[5] = {add(at, add(mul(side, -a), mul(up, -hang * q->lead * 1.4f))), add(at, mul(up, t)), add(at, add(mul(side, b), mul(up, -hang))), add(at, add(mul(side, t * .8f), mul(up, -t))), add(at, add(mul(side, -t * .8f), mul(up, -t)))};
        // Across it: -1 to 1 on top, and on past the edges to 2 in the middle of its other side.
        const float u[5] = {-1.f, 0.f, 1.f, 1.92f, -1.92f};
        for (uint32_t k = 0; k < w; k++) {
            PUSH(m, to->at, w == 4 && k == 3 ? add(at, mul(up, -t)) : p[k]);
            PUSH(m, *still, (Six){{w == 4 && k == 3 ? 1.92f : u[k], q->v[i], (float)q->zone + (q->rolled ? .25f : 0.f), q->own, q->long_, q->wide}});
            PUSH(m, *along, q->v[i]);
            PUSH(m, part->up, q->soft && k < 3 ? up : none);
        }
    }
    const uint32_t n = (uint32_t)last;
    for (uint32_t i = 0; i + 1 < n; i++) for (uint32_t k = 0; k < w; k++) {
        const uint32_t a = first + i * w + k, b = first + i * w + (k + 1) % w, c = b + w, d = a + w;
        // Its two sides are cut the same way across, or where it bends one would come through the other.
        if (k < 2) tri(m, to, a, c, b), tri(m, to, a, d, c);
        else tri(m, to, a, d, b), tri(m, to, b, d, c);
    }
    const uint32_t e = first + (n - 1) * w, tip = first + n * w;
    for (uint32_t k = 0; k < w; k++) tri(m, to, e + k, tip, e + (k + 1) % w);
    for (uint32_t k = 1; k + 1 < w; k++) tri(m, to, first, first + k, first + k + 1);
}
