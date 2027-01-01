// See skein.h.
#include "groom/skein.h"
#include "groom/in.h"
#include "groom/strip.h"

enum { LOOKS = 4, TURNS = 5, LEAST = 4 };                        // at so many places of a hair it is looked at; a strip of fewer hairs than LEAST is a waste of triangles
typedef struct { V3 at[LOOKS]; float n; } Mid;
LIST(Mid, Mids);
typedef struct { const GroomHairs *h; const GroomHeaps *in; const Ids *first; Ids *to; uint32_t seed; } Work;

static V3 look(const GroomHairs *h, uint32_t i, int q) { return AT(h->at, (size_t)i * h->n + (h->n - 1) * (size_t)q / (LOOKS - 1)); }
static void part_some(void *of, size_t from, size_t to) {
    const Work *w = of;
    static const float MUCH[LOOKS] = {1.f, 1.f, 1.f, 0.6f};    // where they lie side by side in their midst is what is seen
    for (size_t l = from; l < to; l++) {
        const size_t a = AT(w->in->start, l), n = AT(w->in->start, l + 1) - a, k = AT(*w->first, l + 1) - AT(*w->first, l);
        if (!n) continue;
        Mem own;
        mem_open(&own);
        Mids mid = {0}, sum = {0};
        for (size_t c = 0; c < k; c++) {
            const uint32_t i = AT(w->in->of, a + (2 * c + 1) * n / (2 * k));
            Mid x = {.n = 1.f};
            for (int q = 0; q < LOOKS; q++) SPOT(x.at, q) = look(w->h, i, q);
            PUSH(&own, mid, x);
        }
        SIZED(&own, sum, k);
        for (int turn = 0; turn < TURNS; turn++) {
            for (size_t c = 0; c < k; c++) AT(sum, c) = (Mid){0};
            for (size_t j = 0; j < n; j++) {
                const uint32_t i = AT(w->in->of, a + j);
                float best = FLT_MAX;
                size_t is = 0;
                for (size_t c = 0; c < k; c++) {
                    float d = 0.f;
                    for (int q = 0; q < LOOKS; q++) { const V3 o = sub(look(w->h, i, q), AT(mid, c).at[q]); d += SPOT(MUCH, q) * dot(o, o); }
                    // At last some go to the next one, so that strips lie over each other and none has an edge.
                    if (turn + 1 == TURNS) d *= 1.f + 1.5f * luck_of(w->seed, i, 60 + (uint32_t)(c % 32));
                    if (d < best) { best = d; is = c; }
                }
                Mid *s = &AT(sum, is);
                for (int q = 0; q < LOOKS; q++) SPOT(s->at, q) = add(SPOT(s->at, q), look(w->h, i, q));
                s->n += 1.f;
                AT(*w->to, i) = AT(*w->first, l) + (uint32_t)is;
            }
            for (size_t c = 0; c < k; c++) if (AT(sum, c).n > 0.f) for (int q = 0; q < LOOKS; q++) SPOT(AT(mid, c).at, q) = mul(SPOT(AT(sum, c).at, q), 1.f / AT(sum, c).n);
        }
        mem_close(&own);
    }
}
size_t groom_skeins(Mem *m, const GroomHairs *h, const Floats *share_, size_t many, uint32_t seed, unsigned threads, Ids *to) {
    const size_t n = h->wide.n;
    SIZED(m, *to, n);
    FILL(*to, UINT32_MAX);
    size_t locks = 0;
    for (size_t i = 0; i < h->lock.n; i++) if (AT(h->lock, i) != UINT32_MAX) locks = most_of(locks, (size_t)AT(h->lock, i) + 1);
    if (!locks) return 0;
    const GroomHeaps in = groom_heaps(m, h->lock, locks);
    double all = 0., sum = 0.;
    for (size_t k = 0; k < in.of.n; k++) all += (double)AT(*share_, AT(in.of, k));
    Ids first = {0};
    size_t strips = 0;
    PUSH(m, first, 0);
    for (size_t l = 0; l < locks; l++) {
        const size_t a = AT(in.start, l), b = AT(in.start, l + 1), was = place(sum + 0.5);
        for (size_t k = a; k < b; k++) sum += (double)AT(*share_, AT(in.of, k)) / all * (double)many;
        if (b > a) strips += between(place(sum + 0.5) - was, 1, most_of((b - a) / LEAST, 1));
        PUSH(m, first, (uint32_t)strips);
    }
    share(locks, 4, threads, part_some, &(Work){h, &in, &first, to, seed});
    return strips;
}
void groom_rounder(V3 *line, size_t n, float most_) {
    enum { TRIES = 60 };
    if (n < 3) return;
    float was = 0.f, now = 0.f;
    for (size_t k = 1; k < n; k++) was += len(sub(line[k], line[k - 1]));
    for (int turn = 0; turn < TRIES; turn++) {
        float worst = 0.f;
        V3 before = line[0];
        for (size_t k = 1; k + 1 < n; k++) {
            const V3 a = sub(line[k], before), b = sub(line[k + 1], line[k]), here = line[k];
            const float l = len(a) * len(b), bend = l > 1e-14f ? acosf(withinf(dot(a, b) / l, -1.f, 1.f)) : 0.f;
            worst = mostf(worst, bend);
            if (bend > most_) line[k] = add(mul(here, 0.5f), mul(add(before, line[k + 1]), 0.25f));
            before = here;
        }
        if (worst <= most_) break;
    }
    for (size_t k = 1; k < n; k++) now += len(sub(line[k], line[k - 1]));
    const float by = now > 1e-9f ? leastf(was / now, 1.25f) : 1.f;
    for (size_t k = 1; k < n; k++) line[k] = add(line[0], mul(sub(line[k], line[0]), by));
}
