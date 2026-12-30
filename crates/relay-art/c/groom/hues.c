// The colours of a coat of a maker's own numbers, put into the pictures of its strips and not into their points: not every viewer draws colours of points,
// and a mesh that goes on through a maker's own code is rid of them. As many hues as tell its colours apart, eight at most; where one goes over into the
// next, strips of both lie among each other.
#include "groom/strip.h"

enum { HUES = 8, TURNS = 10 };
#define SHADED 1.25f                                            /* so much lighter a coat's colour is in its picture than its maker's, where there is room */
#define ALIKE 0.02f                                              /* so near each other, as a screen has them, two colours are one */
typedef struct { float c[6]; } Tone;
LIST(Tone, Tones);
static Tone tone_of(V3 root, V3 tip) { Tone o; for (int k = 0; k < 3; k++) { o.c[k] = sqrtf(mostf(root.c[k], 0.f)); o.c[k + 3] = sqrtf(mostf(tip.c[k], 0.f)); } return o; }
static float apart(const Tone *a, const Tone *b) { float s = 0.f; for (int k = 0; k < 6; k++) s += sq(a->c[k] - b->c[k]); return s; }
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
    size_t at[2] = {0, 0};
    float far[2] = {FLT_MAX, FLT_MAX};
    Tone of[2] = {0};
    for (size_t i = 0; i < h->n; i++) {
        const Tone o = tone_of(AT(*h, i).at[0], AT(*h, i).at[HUE_STEPS]);
        const float d = apart(&o, &t);
        if (d < far[0]) { far[1] = far[0]; at[1] = at[0]; of[1] = of[0]; far[0] = d; at[0] = i; of[0] = o; } else if (d < far[1]) { far[1] = d; at[1] = i; of[1] = o; }
    }
    if (h->n < 2) return at[0];
    float on = 0.f;
    for (int k = 0; k < 6; k++) on += (t.c[k] - of[0].c[k]) * (of[1].c[k] - of[0].c[k]);
    return at[luck < withinf(on / mostf(apart(&of[0], &of[1]), 1e-9f), 0.f, 0.5f)];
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
