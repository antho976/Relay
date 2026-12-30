// The colours of a coat of a maker's own numbers, put into the pictures of its strips and not into their points: not every viewer draws colours of points,
// and a mesh that goes on through a maker's own code is rid of them. As many hues as tell its colours apart, ten at most; where one goes over into the
// next, strips of both lie among each other.
#include "groom/strip.h"

enum { HUES = 10, TURNS = 10 };
#define SHADED 1.25f                                            /* so much lighter a coat's colour is in its picture than its maker's, where there is room */
#define ALIKE 0.02f                                              /* so near each other, as a screen has them, two colours are one */
typedef struct { float c[6]; } Tone;
LIST(Tone, Tones);
static Tone tone_of(V3 root, V3 tip) { Tone o; for (int k = 0; k < 3; k++) { o.c[k] = sqrtf(mostf(root.c[k], 0.f)); o.c[k + 3] = sqrtf(mostf(tip.c[k], 0.f)); } return o; }
static float len_of(const Tone *a, const Tone *b) { float s = 0.f; for (int k = 0; k < 6; k++) s += sq(a->c[k] - b->c[k]); return sqrtf(s); }
/// How far off, squared: one that is as light but of another colour is farther than it is lighter or darker.
static float apart(const Tone *a, const Tone *b) {
    float s = sq(len_of(a, b));
    for (int k = 0; k < 6; k += 3) { for (int j = k; j < k + 2; j++) s += 1.5f * sq(a->c[j] - a->c[j + 1] - b->c[j] + b->c[j + 1]); }
    return s;
}
static size_t nearest(const Tones *of, const Tone *t) {
    size_t at = 0;
    float best = FLT_MAX;
    for (size_t i = 0; i < of->n; i++) { const float d = apart(&AT(*of, i), t); if (d < best) { best = d; at = i; } }
    return at;
}
static V3 at_side(const GroomStrip *s, size_t j) { return mul(add(s->tones[j][0], s->tones[j][1]), 0.5f); }
static Tone of_strip(const GroomStrip *s) { return tone_of(at_side(s, 0), at_side(s, s->pieces)); }
GroomHues groom_hues(Mem *m, const GroomStrips *of) {
    GroomHues out = {0};
    Mem own;
    mem_open(&own);
    Tones all = {0}, mids = {0};
    Floats far = {0};
    for (size_t i = 0; i < of->n; i += most_of(of->n / 20000, 1)) PUSH(&own, all, of_strip(&AT(*of, i)));
    if (!all.n) { mem_close(&own); return out; }
    SIZED(&own, far, all.n);
    FILL(far, FLT_MAX);
    // The first is the one most like the mean; each next the one least like those before it, while any is unlike them all.
    Tone mean = {{0.f}};
    for (size_t i = 0; i < all.n; i++) for (int k = 0; k < 6; k++) mean.c[k] += AT(all, i).c[k] / (float)all.n;
    PUSH(&own, mids, AT(all, nearest(&all, &mean)));
    while (mids.n < HUES) {
        size_t worst = 0;
        for (size_t i = 0; i < all.n; i++) { AT(far, i) = leastf(AT(far, i), apart(&AT(all, i), &AT(mids, mids.n - 1))); if (AT(far, i) > AT(far, worst)) worst = i; }
        if (AT(far, worst) < 6.f * sq(2.f * ALIKE)) break;
        PUSH(&own, mids, AT(all, worst));
    }
    typedef struct { V3 at[HUE_STEPS + 1]; float n; } Sum;
    LIST(Sum, Sums);
    Sums sums = {0};
    for (int t = 0; t < TURNS; t++) {
        Tones to = {0};
        Floats many = {0};
        for (size_t i = 0; i < mids.n; i++) { PUSH(&own, to, ((Tone){{0.f}})); PUSH(&own, many, 0.f); }
        for (size_t i = 0; i < all.n; i++) { const size_t at = nearest(&mids, &AT(all, i)); AT(many, at) += 1.f; for (int k = 0; k < 6; k++) AT(to, at).c[k] += AT(all, i).c[k]; }
        for (size_t i = 0; i < mids.n; i++) if (AT(many, i) > 0.f) for (int k = 0; k < 6; k++) AT(mids, i).c[k] = AT(to, i).c[k] / AT(many, i);
    }
    // Of each, the colour all along it.
    for (size_t i = 0; i < mids.n; i++) PUSH(&own, sums, ((Sum){0}));
    for (size_t i = 0; i < of->n; i++) {
        const GroomStrip *s = &AT(*of, i);
        const Tone tone = of_strip(s);
        Sum *to = &AT(sums, nearest(&mids, &tone));
        to->n += 1.f;
        for (size_t j = 0; j <= HUE_STEPS; j++) {
            const Along x = along_of((float)j / (float)HUE_STEPS, s->pieces + 1);
            to->at[j] = add(to->at[j], lerp(at_side(s, x.k), at_side(s, x.k + 1), x.t));
        }
    }
    for (size_t i = 0; i < sums.n; i++) {
        const Sum *s = &AT(sums, i);
        if (!(s->n > 0.f)) continue;
        GroomHue o = {.share_ = s->n / (float)of->n};
        for (size_t j = 0; j <= HUE_STEPS; j++) o.at[j] = mul(s->at[j], 1.f / s->n);
        PUSH(m, out, o);
    }
    mem_close(&own);
    return out;
}
size_t groom_hue_of(const GroomHues *h, const GroomStrip *s, float luck) {
    const Tone t = of_strip(s);
    size_t at = 0, to = 0;
    float best = FLT_MAX, share_ = 0.f;
    Tone is = {{0.f}};
    for (size_t i = 0; i < h->n; i++) {
        const Tone o = tone_of(AT(*h, i).at[0], AT(*h, i).at[HUE_STEPS]);
        const float d = apart(&o, &t);
        if (d < best) { best = d; at = i; is = o; }
    }
    // The other is the one towards which it lies, and none where it lies towards none: a mean of two that is nobody's.
    best *= 0.5f;
    for (size_t i = 0; i < h->n; i++) {
        if (i == at) continue;
        const Tone o = tone_of(AT(*h, i).at[0], AT(*h, i).at[HUE_STEPS]);
        // Strips of two hues far apart lying among each other are spots, and no colour between them.
        if (apart(&is, &o) > 0.1f) continue;
        float on = 0.f;
        Tone mid;
        for (int k = 0; k < 6; k++) on += (t.c[k] - is.c[k]) * (o.c[k] - is.c[k]);
        on = withinf(on / mostf(sq(len_of(&o, &is)), 1e-9f), 0.f, 0.5f);
        for (int k = 0; k < 6; k++) mid.c[k] = mix(is.c[k], o.c[k], on);
        const float d = apart(&mid, &t);
        if (d < best) { best = d; to = i; share_ = on; }
    }
    return luck < share_ ? to : at;
}
float groom_hues_apart(const GroomHues *h, size_t a, size_t b) {
    const GroomHue *p = &AT(*h, a), *q = &AT(*h, b);
    const Tone x = tone_of(p->at[0], p->at[HUE_STEPS]), y = tone_of(q->at[0], q->at[HUE_STEPS]);
    return apart(&x, &y);
}
/// The same picture in such colours; `flat`: all of it in one.
GroomSheet groom_sheet_hued(Mem *m, const GroomSheet *s, const GroomHue *h, const V3 *flat) {
    GroomSheet out = groom_sheet_new(m, s->wide, s->high);
    out.long_ = s->long_;
    out.color.n = 0;
    copy(out.there.p, s->there.p, s->there.n * sizeof *s->there.p);
    copy(out.more.p, s->more.p, s->more.n * sizeof *s->more.p);
    for (size_t i = 0; i < s->glow.n; i++) PUSH(m, out.glow, AT(s->glow, i));
    for (size_t i = 0; i < s->color.n; i++) {
        const Along x = along_of(((float)(i / s->wide) + 0.5f) / (float)s->high, HUE_STEPS + 1);
        V3 c = flat ? *flat : lerp(h->at[x.k], h->at[x.k + 1], x.t);
        // Hairs shade each other: a coat of a colour is darker than a ball of it, and is to look as light as its maker said.
        c = mul(c, withinf(0.98f / mostf(mostf(mostf(c.c[0], c.c[1]), c.c[2]), 1e-3f), 1.f, SHADED));
        V3 o = AT(s->color, i);
        for (int k = 0; k < 3; k++) o.c[k] = withinf(o.c[k] * c.c[k], 0.f, 1.f);
        PUSH(m, out.color, o);
    }
    return out;
}
