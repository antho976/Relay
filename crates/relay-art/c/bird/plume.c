// A feather as paint sees it: its shaft, its barbs, where they part, its edge, and the marks of its kind.
#include "bird/plume.h"
#include "bird/work.h"
#include "beast/beast.h"

/// Where on a feather a place is: across it 0 at the shaft to 1 at its edge, along it, which of its sort it is, and its measures in trunk lengths.
typedef struct { float across, along, own, long_, half; int zone; bool below, drawn, downy, ring; float high; } OnQuill;
static float soft(float x, float from, float wide) { return ease((x - from) / mostf(wide, 1e-6f)); }
/// Dark marks, by the letter a coat has for its sort. `px`: how wide a pixel is there.
///   b bars   B broad bars   s a spot   k a streak   t a band before the end   c a dark rim   h the outer half   i a dark middle   o a pale ring round the foot of the neck, that sort only above it   . none
static float marked(char is, const OnQuill *q, float px) {
    const float off = q->across * q->half, tip = (1.f - q->along) * q->long_, rim = leastf((1.f - q->across) * q->half, .55f * tip), blur = 1.2f * px;
    const bool flight = q->zone >= ZONE_SECOND && q->zone <= ZONE_TAIL;
    switch (is) {
        case 'b': case 'B': {
            const float each = (flight ? .115f : leastf(.060f, .42f * q->long_)) * (is == 'B' ? 1.9f : 1.f), at = (q->along * q->long_ + .30f * off + .10f * each * q->own) / each;
            const float wave = fabsf(at - floorf(at) - .5f) * each;
            return (1.f - soft(wave, .21f * each, .05f * each + blur)) * ease(q->along / .15f);
        }
        case 's': return 1.f - soft(hypotf(off / (.46f * q->half), (q->along - .72f) * q->long_ / (.60f * q->half)), .72f, .35f + blur / q->half);
        case 'k': return (1.f - soft(off, .30f * q->half * sqrtf(mostf(q->along, 0.f)) * (1.15f - q->along), .10f * q->half + blur)) * ease(q->along / .2f);
        case 't': return (1.f - soft(tip, .085f, .02f + blur)) * soft(tip, .012f, .010f + blur);
        case 'c': return 1.f - soft(rim, .14f * q->half, .16f * q->half + blur);
        case 'h': return soft(q->along, .42f + .10f * q->own + .10f * q->across, .10f);
        case 'i': return soft(rim, .22f * q->half, .22f * q->half + blur) * ease((q->along - .1f) / .3f);
        default: return 0.f;
    }
}
static void drawn(const OnQuill *q, Text marks, float px, float size, PlumeSaid *out) {
    const int z = q->zone;
    const char is = marks.n == 3 * BIRD_ZONES ? marks.p[z] : '.';
    const float edge = marks.n == 3 * BIRD_ZONES ? (float)(marks.p[BIRD_ZONES + z] - '0') / 9.f : 0.f, shine = marks.n == 3 * BIRD_ZONES ? (float)(marks.p[2 * BIRD_ZONES + z] - '0') / 9.f : 0.f;
    const float off = q->across * q->half, tip = (1.f - q->along) * q->long_, rim = leastf((1.f - q->across) * q->half, .55f * tip);
    // Barbs leave the shaft toward the tip. Here and there they have come apart, from the edge in.
    static const float BARB = .0080f, PART = .062f;
    const float s = q->along * q->long_ - .85f * off, seen = 1.f - soft(px, .30f * BARB, .40f * BARB), barb = .5f + .5f * cosf(s / BARB * TAU_F), cell = floorf(s / PART + 7.f * q->own);
    const float which = bird_luck((uint32_t)(q->own * 65535.f), (uint32_t)(int32_t)(cell + 64.f), q->across < 0.f), at = fabsf(s / PART + 7.f * q->own - cell - .3f - .4f * which) * PART;
    const float gap = which > .80f && !q->drawn ? (1.f - soft(at, .0006f + .3f * px, .0022f + px)) * ease((q->across - .25f - which * .3f) / .4f) * ease(q->along / .25f) : 0.f;
    float light = .80f + .20f * ease(q->along / .45f);
    light *= 1.f + .20f * (q->own - .5f);
    light *= 1.f - .13f * (1.f - barb) * seen;
    light *= 1.f - .42f * gap;
    // Under the next one's edge, and its own thin rim.
    light *= 1.f - .22f * ease((q->across - .80f) / .2f);
    if (q->below) light *= .86f;
    if (q->drawn) light *= .76f + .24f * ease((q->high - .22f) / .5f);
    // On the body a feather's outer part is loose: its barbs do not hold together and lie nearly along it, as hair does.
    const float hair = off * (1.f - .30f * q->along) / .0052f + 9.f * q->own, on = hair - floorf(hair), wisp = bird_luck((uint32_t)(q->own * 65535.f), (uint32_t)(int32_t)(floorf(hair) + 64.f), 9), fluff = q->downy ? ease(q->along / .5f) * (1.f - soft(px, .0020f, .0024f)) : 0.f;
    light *= 1.f - fluff * (.30f * wisp + .22f * sq(2.f * on - 1.f));
    const float thick = mostf(.0036f * (1.f - .75f * q->along) * leastf(q->long_ / .4f, 1.f) + .0008f, .3f * px), shaft = (1.f - soft(off, .6f * thick, thick + .5f * px)) * ease((1.f - q->along) / .1f);
    out->v[PLUME_IS_TONE] = (float)z / (float)(BIRD_ZONES - 1);
    out->v[PLUME_IS_SHADE] = withinf(light, 0.f, 1.f);
    out->v[PLUME_IS_MARK] = withinf(marked(is, q, px), 0.f, 1.f);
    out->v[PLUME_IS_EDGE] = q->ring ? 1.f : edge * (1.f - soft(rim, .05f * q->half, .13f * q->half + px));
    out->v[PLUME_IS_SHAFT] = shaft * (q->downy ? .22f : 1.f);
    out->v[PLUME_IS_HIGH] = size * ((q->downy ? .035f : .09f) * q->half * (1.f - q->across * q->across) + .0016f * shaft + .0006f * barb * seen - .0012f * gap + (q->drawn ? .0055f * q->high : 0.f) + .0008f * fluff * wisp);
    out->v[PLUME_IS_ROUGH] = withinf(.74f - .16f * shaft - .06f * barb * seen + .10f * gap - .22f * shine, 0.f, 1.f);
    out->v[PLUME_IS_SHEEN] = shine * (.45f + .55f * ease((.95f - q->across) / .5f)) * (.70f + .30f * q->own);
}

typedef struct { BirdPlan plan; Strewn s; } PlumesLaid;
enum { TALL = 16 };
static StrewnLike like(const void *of, V3 at, V3 n) {
    const PlumesLaid *l = of;
    const BirdLie b = bird_lie(&l->plan, mul(at, 1.f / l->plan.size), n);
    return (StrewnLike){.56f * b.long_ * l->plan.size, b.way};
}
const void *bird_plumes(Mem *m, const RBird *of, V3s at, Tris tris, unsigned threads) {
    size_t cap = 0;
    PlumesLaid *l = mem_grow(m, NULL, &cap, 1, sizeof *l);
    const char *why;
    *l = (PlumesLaid){0};
    if (!of->of || !bird_plan(m, of->of, &l->plan, &why)) return NULL;
    l->s = strewn_over(m, at, tris, (Flags){0}, (StrewnAsk){like, l}, (float)TALL / 10.f, of->of->seed, threads);
    strewn_as_locks(m, &l->s, (float)TALL / 10.f, threads);
    return l;
}
void bird_plume(const RBird *of, Text marks, const void *laid, V3s p, V3s n, const float (*still)[6], float px, PlumeSaid *out) {
    const PlumesLaid *l = laid;
    for (size_t i = 0; i < p.n; i++) out[i] = (PlumeSaid){{0.f, 1.f, 0.f, 0.f, 0.f, 0.f, .7f, 0.f}};
    if (l) {
        const float size = l->plan.size, fine = px / size;
        for (size_t i = 0; i < p.n; i++) {
            const V3 up = AT(n, i), at = AT(p, i);
            // Its end is ragged: hair by hair a little longer or shorter.
            const BirdLie lies = bird_lie(&l->plan, mul(at, 1.f / size), up);
            const float line = dot(at, cross(up, lies.way)) / (.0050f * size), whole = floorf(line), t = line - whole;
            const float a = bird_luck(77, (uint32_t)(int32_t)(whole + 4096.f), 0), b = bird_luck(77, (uint32_t)(int32_t)(whole + 4097.f), 0);
            const Row5 r = strewn_lock(&l->s, add(at, mul(lies.way, (a + (b - a) * ease((t - .3f) / .4f) - .5f) * .34f * lies.long_ * size)), up, (float)TALL / 10.f);
            OnQuill q = {.across = fabsf(r.c[1]), .along = r.c[2], .own = r.c[3], .drawn = true, .downy = true, .high = r.c[0]};
            const float wide = r.c[4] > 0.f ? r.c[4] / size : .03f, tall = wide * (float)TALL / 10.f;
            // Its colour is that of where it is rooted, so that where two colours meet they do so feather by feather.
            const V3 mid = mul(at, 1.f / size), root = sub(mid, mul(lies.way, (r.c[2] - .12f) * tall));
            q.long_ = tall, q.half = .78f * wide, q.zone = (int)bird_lie(&l->plan, root, up).zone;
            if (marks.n == 3 * BIRD_ZONES && marks.p[q.zone] == 'o') {
                const float neck = bird_lie(&l->plan, root, up).neck;
                if (neck < .37f) q.zone = ZONE_BREAST; else q.ring = neck < .47f;
            }
            drawn(&q, marks, fine, size, &out[i]);
        }
        return;
    }
    if (!still || !of->of) return;
    Mem own;
    mem_open(&own);
    BirdPlan plan;
    const char *why;
    if (bird_plan(&own, of->of, &plan, &why)) for (size_t i = 0; i < p.n; i++) {
        const float *v = still[i];
        if (v[2] < -.5f) continue;
        const float across = fabsf(v[0]), kind = floorf(v[2] + .01f);
        const bool rolled = v[2] - kind > .1f;
        OnQuill q = {.across = withinf(across > 1.f ? 2.f - across : across, 0.f, 1.f), .along = withinf(v[1], 0.f, 1.f), .own = withinf(v[3], 0.f, 1.f), .long_ = v[4], .half = mostf(.5f * v[5], 1e-3f), .zone = (int)withinf(kind, 0.f, (float)(BIRD_ZONES - 1)), .below = across > 1.f};
        q.downy = q.zone < ZONE_LESSER;
        if (rolled) { const float t = q.along * 5.f + 5.f * q.own; q.own = bird_luck((uint32_t)(q.own * 65535.f), (uint32_t)floorf(t), 3), q.along = t - floorf(t), q.long_ *= .2f, q.half *= .8f; }
        drawn(&q, rolled ? (Text){0} : marks, px / plan.size, plan.size, &out[i]);
    }
    mem_close(&own);
}

bool bird_looks(Mem *m, const RBirdRecipe *r, const BirdLooks *k, RTextMats *out, const char **why) {
    BirdPlan p;
    if (!bird_plan(m, r, &p, why)) return false;
    const BirdBare b = {.size = (double)p.size, .beak = wide(mul(p.beak, p.size)), .tip = wide(mul(add(p.beak, mul(p.ahead, p.k.beak.long_)), p.size)), .eye = wide(mul(add(bird_eye(&p), mul(p.look, p.ball)), p.size)),
        .ball = (double)(p.ball * p.size), .leg = (double)(p.k.leg.thick * p.size), .claws = p.claws > 0.f, .comb = p.comb > 0.f};
    bird_coat(m, r, &b, k, out);
    return true;
}
