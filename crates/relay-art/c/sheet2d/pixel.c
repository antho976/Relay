// Pixel art out of a finer picture: few colours, whole pixels, and frames that do not crawl. See deck.h.
//
// What crawls in pixel art made from 3D is a pixel that lies between two colours of the palette: the least change of light from one frame to the next
// tips it over and back. So the palette is one for all of a set, what is dithered goes by a pattern that stands still, and a pixel changes its
// colour only when another is nearer by more than a little.
#include "render/material.h"
#include "sheet2d/deck.h"

DeckLab deck_lab(V3 c) {
    const float r = mostf(c.c[0], 0.f), g = mostf(c.c[1], 0.f), b = mostf(c.c[2], 0.f);
    const float l = cbrtf(.4122214708f * r + .5363325363f * g + .0514459929f * b), m = cbrtf(.2119034982f * r + .6806995451f * g + .1073969566f * b), s = cbrtf(.0883024619f * r + .2817188376f * g + .6299787005f * b);
    return (DeckLab){{.2104542553f * l + .7936177850f * m - .0040720468f * s, 1.9779984951f * l - 2.4285922050f * m + .4505937099f * s, .0259040371f * l + .7827717662f * m - .8086757660f * s}};
}
V3 deck_unlab(DeckLab c) {
    const float l = c.c[0] + .3963377774f * c.c[1] + .2158037573f * c.c[2], m = c.c[0] - .1055613458f * c.c[1] - .0638541728f * c.c[2], s = c.c[0] - .0894841775f * c.c[1] - 1.2914855480f * c.c[2];
    const float l3 = l * l * l, m3 = m * m * m, s3 = s * s * s;
    return v3(withinf(4.0767416621f * l3 - 3.3077115913f * m3 + .2309699292f * s3, 0.f, 1.f), withinf(-1.2684380046f * l3 + 2.6097574011f * m3 - .3413193965f * s3, 0.f, 1.f),
        withinf(-.0041960863f * l3 - .7034186147f * m3 + 1.7076147010f * s3, 0.f, 1.f));
}
static inline float apart(DeckLab a, DeckLab b) { const float x = a.c[0] - b.c[0], y = a.c[1] - b.c[1], z = a.c[2] - b.c[2]; return x * x + y * y + z * z; }

DeckCel deck_cel(Mem *m, const Print *p, size_t by) {
    DeckCel o = {.size = {p->size[0] / by, p->size[1] / by}};
    const size_t w = o.size[0], h = o.size[1];
    SIZED(m, o.there, w * h);
    SIZED(m, o.lab, w * h);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        float c[4] = {0.f};
        for (size_t j = 0; j < by; j++) for (size_t i = 0; i < by; i++) { const RenderPixel *q = &AT(p->px, (y * by + j) * p->size[0] + x * by + i); for (int k = 0; k < 4; k++) c[k] += q->c[k]; }
        const float a = c[3] / (float)(by * by), one = c[3] > 1e-6f ? 1.f / c[3] : 0.f;
        AT(o.there, y * w + x) = a;
        AT(o.lab, y * w + x) = deck_lab(v3(c[0] * one, c[1] * one, c[2] * one));
    }
    return o;
}

// ---- the palette
typedef struct { DeckLab c; float n; } Spot_;
LIST(Spot_, Spots);
typedef struct { size_t from, to; float bad; int way; } Bin;
/// How much is lost where all of a bin are one colour, and along what they differ most.
static void weighed(const Spots *s, Bin *b) {
    float all = 0.f, mid[3] = {0.f}, off[3] = {0.f};
    for (size_t i = b->from; i < b->to; i++) { const Spot_ *q = &AT(*s, i); all += q->n; for (int k = 0; k < 3; k++) mid[k] += q->c.c[k] * q->n; }
    for (int k = 0; k < 3; k++) mid[k] /= mostf(all, 1e-9f);
    for (size_t i = b->from; i < b->to; i++) { const Spot_ *q = &AT(*s, i); for (int k = 0; k < 3; k++) off[k] += (q->c.c[k] - mid[k]) * (q->c.c[k] - mid[k]) * q->n; }
    b->way = off[1] > off[0] && off[1] >= off[2] ? 1 : off[2] > off[0] ? 2 : 0;
    b->bad = b->to - b->from < 2 ? 0.f : off[0] + off[1] + off[2];
}
/// Along that, what is alike there by the other two: a heap sort, so no order is left to a library.
static bool less(const Spot_ *a, const Spot_ *b, int way) {
    for (int k = 0; k < 3; k++) { const float x = a->c.c[(way + k) % 3], y = b->c.c[(way + k) % 3]; if (x != y) return x < y; }
    return false;
}
static void ordered(Spots *s, const Bin *b) {
    Spot_ *p = SPAN(*s, b->from, b->to - b->from);
    const size_t n = b->to - b->from;
    for (size_t top = n / 2, end = n; end > 1;) {
        if (top) top--; else { end--; const Spot_ t = p[0]; p[0] = p[end]; p[end] = t; }
        for (size_t i = top;;) {
            size_t k = 2 * i + 1;
            if (k >= end) break;
            if (k + 1 < end && less(&p[k], &p[k + 1], b->way)) k++;
            if (!less(&p[i], &p[k], b->way)) break;
            const Spot_ t = p[i]; p[i] = p[k]; p[k] = t;
            i = k;
        }
    }
}
V3s deck_palette(Mem *m, const DeckCel *cels, size_t many, uint32_t n) {
    enum { SIDE = 24, L = 48 };
    Mem own;
    Spots sum = {0}, s = {0};
    LIST(Bin, Bins);
    Bins bins = {0};
    V3s out = {0};
    mem_open(&own);
    // As many bins as an eye tells colours apart; a colour's weight grows slower than how much there is of it, or a gem in a hilt would have none.
    SIZED(&own, sum, (size_t)L * SIDE * SIDE);
    FILL(sum, ((Spot_){0}));
    for (size_t i = 0; i < many; i++) for (size_t k = 0; k < cels[i].lab.n; k++) {
        if (AT(cels[i].there, k) < .5f) continue;
        const DeckLab c = cels[i].lab.p[k];
        const size_t a = place((double)withinf(c.c[0] * (float)L, 0.f, (float)(L - 1))), u = place((double)withinf((c.c[1] + .3f) / .6f * (float)SIDE, 0.f, (float)(SIDE - 1))), v = place((double)withinf((c.c[2] + .3f) / .6f * (float)SIDE, 0.f, (float)(SIDE - 1)));
        Spot_ *q = &AT(sum, (a * SIDE + u) * SIDE + v);
        for (int j = 0; j < 3; j++) q->c.c[j] += c.c[j];
        q->n += 1.f;
    }
    for (size_t i = 0; i < sum.n; i++) if (sum.p[i].n > 0.f) { Spot_ q = sum.p[i]; for (int j = 0; j < 3; j++) q.c.c[j] /= q.n; q.n = powf(q.n, .6f); PUSH(&own, s, q); }
    if (s.n) { Bin b = {0, s.n, 0.f, 0}; weighed(&s, &b); PUSH(&own, bins, b); }
    while (bins.n && bins.n < n) {
        size_t worst = 0;
        for (size_t i = 1; i < bins.n; i++) if (bins.p[i].bad > bins.p[worst].bad) worst = i;
        Bin b = bins.p[worst], c;
        if (b.bad <= 1e-7f) break;
        ordered(&s, &b);
        // Cut where the two halves lose least.
        double all[4] = {0.}, left[4] = {0.}, best = -1.;
        size_t cut = b.from + 1;
        for (size_t i = b.from; i < b.to; i++) { const Spot_ *q = &AT(s, i); for (int k = 0; k < 3; k++) all[k] += (double)(q->c.c[k] * q->n); all[3] += (double)q->n; }
        for (size_t i = b.from; i + 1 < b.to; i++) {
            const Spot_ *q = &AT(s, i);
            double won = 0.;
            for (int k = 0; k < 3; k++) left[k] += (double)(q->c.c[k] * q->n);
            left[3] += (double)q->n;
            for (int k = 0; k < 3; k++) won += left[k] * left[k] / left[3] + (all[k] - left[k]) * (all[k] - left[k]) / (all[3] - left[3]);
            if (won > best) { best = won; cut = i + 1; }
        }
        c = (Bin){cut, b.to, 0.f, 0};
        b.to = cut;
        weighed(&s, &b);
        weighed(&s, &c);
        bins.p[worst] = b;
        PUSH(&own, bins, c);
    }
    DeckLabs mid = {0};
    for (size_t i = 0; i < bins.n; i++) {
        float all = 0.f;
        DeckLab c = {{0.f}};
        for (size_t k = bins.p[i].from; k < bins.p[i].to; k++) { const Spot_ *q = &AT(s, k); all += q->n; for (int j = 0; j < 3; j++) c.c[j] += q->c.c[j] * q->n; }
        for (int j = 0; j < 3; j++) c.c[j] /= mostf(all, 1e-9f);
        PUSH(&own, mid, c);
    }
    // Each goes to the middle of those that are nearest to it, some times over.
    for (int round_ = 0; round_ < 12; round_++) {
        Spots to = {0};
        SIZED(&own, to, mid.n);
        FILL(to, ((Spot_){0}));
        for (size_t i = 0; i < s.n; i++) {
            size_t near = 0;
            for (size_t k = 1; k < mid.n; k++) if (apart(mid.p[k], s.p[i].c) < apart(mid.p[near], s.p[i].c)) near = k;
            for (int j = 0; j < 3; j++) AT(to, near).c.c[j] += s.p[i].c.c[j] * s.p[i].n;
            AT(to, near).n += s.p[i].n;
        }
        for (size_t k = 0; k < mid.n; k++) if (to.p[k].n > 0.f) for (int j = 0; j < 3; j++) mid.p[k].c[j] = to.p[k].c.c[j] / to.p[k].n;
    }
    // From dark to light, as one who opens it expects.
    for (size_t i = 1; i < mid.n; i++) for (size_t k = i; k && mid.p[k - 1].c[0] > mid.p[k].c[0]; k--) { const DeckLab t = mid.p[k]; mid.p[k] = mid.p[k - 1]; mid.p[k - 1] = t; }
    for (size_t i = 0; i < mid.n; i++) {
        // As a file holds it, so that all that is made of it is just that.
        V3 c = deck_unlab(mid.p[i]);
        for (int k = 0; k < 3; k++) c.c[k] = material_to_linear(roundf(material_to_srgb(c.c[k]) * 255.f) / 255.f);
        PUSH(m, out, c);
    }
    mem_close(&own);
    return out;
}

// ---- each pixel's colour
static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
Ids deck_colored(Mem *m, const DeckCel *c, const V3s *palette, const DeckPixel *how, const DeckCel *was, const Ids *before) {
    const size_t w = c->size[0], h = c->size[1];
    Ids out = {0};
    Mem own;
    DeckLabs pal = {0};
    mem_open(&own);
    for (size_t i = 0; i < palette->n; i++) PUSH(&own, pal, deck_lab(palette->p[i]));
    SIZED(m, out, w * h);
    const bool goes_on = was && before && was->size[0] == w && was->size[1] == h;
    const float slack = how->steady * .05f;                    // about what tells two neighbours of a palette of 24 apart, by half
    for (size_t i = 0; i < out.n; i++) {
        const uint32_t old = goes_on ? AT(*before, i) : 0;
        // Where the edge runs through a pixel it stays as it was, there or not.
        const float need = goes_on ? .5f + (old ? -.12f : .12f) * how->steady : .5f;
        out.p[i] = 0;
        if (AT(c->there, i) < need || !pal.n) continue;
        const DeckLab p = c->lab.p[i];
        size_t near = 0, next = 0;
        for (size_t k = 1; k < pal.n; k++) if (apart(pal.p[k], p) < apart(pal.p[near], p)) near = k;
        const float d = sqrtf(apart(pal.p[near], p));
        if (how->dither > 0.f && pal.n > 1) {
            // Between the nearest and the one across from it, by a pattern that stands still.
            float best = FLT_MAX;
            for (size_t k = 0; k < pal.n; k++) {
                if (k == near) continue;
                float on = 0.f, all = 0.f;
                for (int j = 0; j < 3; j++) { const float e = pal.p[k].c[j] - pal.p[near].c[j]; on += (p.c[j] - pal.p[near].c[j]) * e; all += e * e; }
                const float t = withinf(on / mostf(all, 1e-9f), 0.f, .5f);
                float off = 0.f;
                for (int j = 0; j < 3; j++) { const float e = p.c[j] - pal.p[near].c[j] - (pal.p[k].c[j] - pal.p[near].c[j]) * t; off += e * e; }
                if (off + all * .06f < best) { best = off + all * .06f; next = k; }
            }
            float on = 0.f, all = 0.f;
            for (int j = 0; j < 3; j++) { const float e = pal.p[next].c[j] - pal.p[near].c[j]; on += (p.c[j] - pal.p[near].c[j]) * e; all += e * e; }
            const float t = withinf(on / mostf(all, 1e-9f), 0.f, .5f), at = ((float)BAYER[(i / w % 4) * 4 + i % w % 4] + .5f) / 16.f;
            if (t * how->dither > at * .5f + (1.f - how->dither) * .25f) near = next;
        }
        if (old && old - 1 < pal.n && sqrtf(apart(pal.p[old - 1], p)) < d + slack) near = old - 1;
        out.p[i] = (uint32_t)near + 1;
    }
    // One alone among others that are all of one colour, and near it, is a speck of noise and no detail.
    Ids seen = {0};
    SIZED(&own, seen, out.n);
    copy(seen.p, out.p, out.n * sizeof *out.p);
    for (size_t y = 1; y + 1 < h && how->dither <= 0.f; y++) for (size_t x = 1; x + 1 < w; x++) {
        const size_t i = y * w + x, round_[8] = {i - w - 1, i - w, i - w + 1, i - 1, i + 1, i + w - 1, i + w, i + w + 1};
        const uint32_t is = seen.p[i];
        uint32_t most_ = 0;
        int same = 0, many = 0;
        for (int a = 0; a < 8 && is; a++) {
            int k = 0;
            same += AT(seen, round_[a]) == is;
            for (int b = 0; b < 8; b++) k += AT(seen, round_[b]) == AT(seen, round_[a]);
            if (k > many) { many = k; most_ = AT(seen, round_[a]); }
        }
        if (is && !same && most_ && many >= 5 && apart(AT(pal, most_ - 1), AT(pal, is - 1)) < .1f * .1f) out.p[i] = most_;
    }
    mem_close(&own);
    return out;
}
Print deck_colors(Mem *m, const DeckCel *c, const Ids *of, const V3s *palette) {
    Print p = print_empty(m, c->size[0], c->size[1]);
    for (size_t i = 0; i < of->n; i++) if (of->p[i]) { const V3 q = AT(*palette, of->p[i] - 1); AT(p.px, i) = (RenderPixel){{q.c[0], q.c[1], q.c[2], 1.f}}; }
    return p;
}
void deck_pixel_line(Ids *of, const size_t size[2], uint32_t color) {
    const size_t w = size[0], h = size[1];
    // What is set now is told from what was there by its highest bit, until all are done.
    const uint32_t NEW_ = 1u << 31;
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t i = y * w + x;
        if (AT(*of, i)) continue;
        bool by = false;
        if (x) by |= AT(*of, i - 1) && !(AT(*of, i - 1) & NEW_);
        if (x + 1 < w) by |= AT(*of, i + 1) && !(AT(*of, i + 1) & NEW_);
        if (y) by |= AT(*of, i - w) && !(AT(*of, i - w) & NEW_);
        if (y + 1 < h) by |= AT(*of, i + w) && !(AT(*of, i + w) & NEW_);
        if (by) of->p[i] = color | NEW_;
    }
    for (size_t i = 0; i < of->n; i++) of->p[i] &= ~NEW_;
}
float deck_crawl(const DeckCel *a, const Ids *of_a, const DeckCel *b, const Ids *of_b) {
    size_t all = 0, crawl = 0;
    for (size_t i = 0; i < of_a->n && i < of_b->n; i++) {
        if (!of_a->p[i] || !of_b->p[i] || apart(AT(a->lab, i), AT(b->lab, i)) > .03f * .03f) continue;
        all++;
        crawl += of_a->p[i] != of_b->p[i];
    }
    return all ? (float)crawl / (float)all : 0.f;
}
