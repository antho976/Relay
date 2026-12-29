// What a serpent's skin tells of itself at a place: which scale it is on and how high that stands there, belly, head, eye, sucker; and the marks
// drawn on it, which go by whole scales as an animal's do.
#include "serpent/work.h"

enum { BLOCK = 8 };
typedef struct { V3 mid; float r; } Stretch;
LIST(Stretch, Stretches);
typedef struct { SerpentMade made; Floats rows; Stretches near; SerpentCups cups; float back, columns; } Lore1;      // rows: how many rows of scales there are up to each place of the line; back: radians its back's scales reach round
LIST(Lore1, Lores1);
struct SerpentLore { Lores1 all; };

static float wide_at(const Lore1 *l, float far) { return l->back * serpent_thick(&l->made, far) * 2.f / l->columns; }     // of one scale, across
#define LONG_ 1.62f                                         // beside how wide it is, a row of scales to the next
const SerpentLore *serpent_lore(Mem *m, const RSerpents *of) {
    size_t cap = 0; SerpentLore *o = mem_grow(m, NULL, &cap, 1, sizeof *o); *o = (SerpentLore){{0}};
    for (size_t i = 0; i < of->n; i++) {
        if (!serpent_kind(of->p[i].kind)) continue;                     // a recipe read from a file may say anything
        Lore1 x = {.made = serpent_made(m, &of->p[i]), .back = PIf * .70f}; const SerpentKind *k = x.made.kind; const SerpentLine *line = &x.made.line;
        x.columns = (float)(k->columns ? k->columns : 24);
        float rows = 0.f;
        for (size_t j = 0; j < line->p.n; j++) { if (j) rows += (line->far.p[j] - line->far.p[j - 1]) / (wide_at(&x, line->far.p[j]) * LONG_); PUSH(m, x.rows, rows); }
        for (size_t j = 0; j + 1 < line->p.n; j += BLOCK) { const size_t to = j + BLOCK < line->p.n ? j + BLOCK : line->p.n - 1; Stretch b = {mul(add(line->p.p[j].at, line->p.p[to].at), .5f), 0.f}; for (size_t q = j; q <= to; q++) b.r = mostf(b.r, len(sub(line->p.p[q].at, b.mid))); PUSH(m, x.near, b); }
        x.cups = serpent_cups(m, &x.made);
        PUSH(m, o->all, x);
    }
    return o;
}
/// As serpent_nearest, but blocks of the line that are farther than the best are passed by.
static float nearest(const Lore1 *l, V3 p, float *off) {
    const SerpentLine *line = &l->made.line; float best = 3e38f, at = 0.f; size_t first = 0; float near = 3e38f;
    for (size_t b = 0; b < l->near.n; b++) { const float d = len(sub(p, l->near.p[b].mid)); if (d < near) { near = d; first = b; } }
    for (size_t k = 0; k <= l->near.n; k++) {
        const size_t b = k ? k - 1 : first;
        if (k && (b == first || len(sub(p, l->near.p[b].mid)) - l->near.p[b].r > best)) continue;
        for (size_t i = b * BLOCK; i < b * BLOCK + BLOCK && i + 1 < line->p.n; i++) {
            const V3 a = line->p.p[i].at, ab = sub(line->p.p[i + 1].at, a), ap = sub(p, a); const float t = withinf(dot(ap, ab) / mostf(dot(ab, ab), 1e-20f), 0.f, 1.f), d = len(sub(ap, mul(ab, t)));
            if (d < best) { best = d; at = line->far.p[i] + (line->far.p[i + 1] - line->far.p[i]) * t; }
        }
    }
    *off = best;
    return at;
}
static float rows_at(const Lore1 *l, float far) {
    const Floats *f = &l->made.line.far; size_t lo = 0, hi = f->n - 1;
    if (far <= 0.f) return 0.f;
    if (far >= f->p[hi]) return l->rows.p[hi];
    while (hi - lo > 1) { const size_t k = (lo + hi) / 2; if (f->p[k] <= far) lo = k; else hi = k; }
    return l->rows.p[lo] + (l->rows.p[hi] - l->rows.p[lo]) * (far - f->p[lo]) / mostf(f->p[hi] - f->p[lo], 1e-12f);
}
static float down(float x) { return floorf(x); }
static uint32_t many(float x) { return (uint32_t)(int32_t)x; }
/// A smooth noise of two numbers, 0 to 1.
static float cloud(float x, float y, uint32_t seed) {
    const float i = down(x), j = down(y), u = serpent_eased(x - i), v = serpent_eased(y - j);
#define AT_(a, b) hashed(many(i) + a, many(j) + b, seed)
    const float p = AT_(0u, 0u) + (AT_(1u, 0u) - AT_(0u, 0u)) * u, q = AT_(0u, 1u) + (AT_(1u, 1u) - AT_(0u, 1u)) * u;
#undef AT_
    return p + (q - p) * v;
}

typedef struct { float u, v; } Mid;
/// Pointed scales that lap to the tail, each other column half a scale on. Of those over a place the one nearest the head lies on top.
static void lattice(SerpentSeen *o, float u, float v, float px, float keel, uint32_t seed, Mid *mid) {
    float top = -3e38f, h = 0.f, seam = 1.f, du = 0.f; const float i0 = down(u);
    *mid = (Mid){u, v};
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 2; j++) {
        const float cu = i0 + (float)i + .5f, odd = fabsf(fmodf(i0 + (float)i, 2.f)) * .5f, cv = down(v - odd) + (float)j + odd, x = fabsf(u - cu), y = v - cv + .80f;
        if (y < 0.f || y > 1.75f || cv < top) continue;
        // Round at its free end, to a blunt point.
        const float half = y < .95f ? .62f * powf(1.f - powf(1.f - y / .95f, 2.1f), 1.f / 1.75f) : .62f;
        if (x > half) continue;
        const float e = leastf(half - x, y * .75f);
        top = cv; *mid = (Mid){cu, cv}; seam = e; du = u - cu;
        h = (1.f - .42f * withinf(y / 1.2f, 0.f, 1.f)) * serpent_step(-.02f, .13f, e);
    }
    const float fine_ = withinf(1.f - (px - .16f) / .30f, 0.f, 1.f), ridge = keel * expf(-du * du / .0085f) * serpent_step(-.86f, -.45f, v - top) * fine_;
    o->scale = .62f + (h - .62f) * fine_;
    o->keel = ridge;
    o->seam = serpent_step(.10f + px, .02f, seam) * fine_;
    o->each = hashed(many(mid->u * 2.f), many(mid->v * 2.f), seed);
}
// The plates on the crown of most harmless snakes and of cobras, half of them: where each lies in head lengths, how far from the middle line, and how much it gives way to others.
static const float PLATES[][3] = {{.985f, 0.f, 0.f}, {.935f, .034f, 0.f}, {.855f, .047f, .004f}, {.715f, 0.f, .012f}, {.680f, .118f, -.004f}, {.500f, .070f, .030f}, {.800f, .115f, 0.f}, {.52f, .185f, .004f}, {.38f, .135f, 0.f}, {.40f, .025f, -.01f}};
static void crown(SerpentSeen *o, float t, float x, float px, uint32_t seed) {
    float a = 3e38f, b = 3e38f; size_t is = 0; const float side = fabsf(x);
    for (size_t i = 0; i < COUNT_OF(PLATES); i++) {
        for (int s = 0; s < 2; s++) {
            if (s && PLATES[i][1] <= 0.f) continue;
            const float dy = (t - PLATES[i][0]) * (i == 3 ? .72f : i == 5 ? .60f : 1.f), dx = side - (s ? -PLATES[i][1] : PLATES[i][1]), d = sqrtf(dx * dx + dy * dy) - PLATES[i][2];
            if (d < a) { b = a; a = d; is = i * 2 + (size_t)s; } else if (d < b) b = d;
        }
    }
    const float e = (b - a) * .5f;
    o->scale = .35f + .65f * serpent_step(0.f, .012f, e); o->seam = serpent_step(.0055f + px, .001f, e); o->keel = 0.f; o->each = hashed((uint32_t)is, x < 0.f, seed);
}
/// Small scales in no order, of a size, wherever they lie: of so many a head's length.
static void granules(SerpentSeen *o, V3 q, float wide_, float px, uint32_t seed) {
    float a = 3e38f, b = 3e38f; uint32_t is = 0; const V3 p = mul(q, 1.f / wide_); const float i0 = down(p.c[0]), j0 = down(p.c[1]), k0 = down(p.c[2]);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
        const uint32_t x = many(i0 + (float)i), y = many(j0 + (float)j), z = many(k0 + (float)k), n = x * 73u + y * 179u + z * 283u;
        const V3 at = v3(i0 + (float)i + .5f + .55f * (hashed(n, 1u, seed) - .5f), j0 + (float)j + .5f + .55f * (hashed(n, 2u, seed) - .5f), k0 + (float)k + .5f + .55f * (hashed(n, 3u, seed) - .5f)); const float d = len(sub(p, at));
        if (d < a) { b = a; a = d; is = n; } else if (d < b) b = d;
    }
    const float e = (b - a) * .5f * wide_;
    o->seam = serpent_step(.0055f + px, .001f, e); o->scale = .35f + .65f * serpent_step(0.f, .014f, e); o->keel = 0.f; o->each = hashed(is, 4u, seed);
}
static void on_head(const Lore1 *l, SerpentSeen *o, V3 p, float px) {
    const SerpentMade *s = &l->made; const SerpentKind *k = s->kind; const SerpentFace *f = &o->face; const uint32_t seed = s->of->seed; const float fine = px / s->head;
    o->head = serpent_step(-.03f, .16f, f->t);
    // The eyes, and the ring of small scales each sits in.
    for (int i = 0; i < 2; i++) {
        const V3 d = sub(p, s->eye[i]); const float r = len(d) / s->ball; const V3 way = mul(d, 1.f / mostf(len(d), 1e-9f)); const float c = withinf(dot(way, s->looks[i]), -1.f, 1.f);
        o->eye = mostf(o->eye, serpent_step(1.62f, 1.12f, r));
        if (c < 0.f && r > 1.05f) continue;
        const V3 up = unit(sub(s->neck.up, mul(s->looks[i], dot(s->neck.up, s->looks[i])))), ahead = cross(up, s->looks[i]); const float x = dot(way, ahead) / .88f, z = dot(way, up) / .88f;
        if (r < 1.2f && c > 0.f) { o->iris = acosf(c) / 1.12f; const float w = k->slit ? .15f * sqrtf(mostf(1.f - z * z / .72f, 0.f)) : 0.f; o->pupil = k->slit ? serpent_step(w + .03f, w - .03f, fabsf(x)) * (z * z < .72f ? 1.f : 0.f) : serpent_step(.50f, .44f, sqrtf(x * x + z * z)); }
        // Eight or nine scales round it.
        if (r > 1.f && r < 1.5f) { const float a = (atan2f(dot(d, ahead), dot(d, up)) / (2.f * PIf) + 1.f) * 9.f, e = .5f - fabsf(a - down(a) - .5f); { o->seam = mostf(serpent_step(.09f, .02f, e), serpent_step(.06f, .01f, 1.5f - r)); o->scale = 1.f - o->seam * .5f; o->keel = 0.f; o->each = hashed(many(a) % 9u, (uint32_t)i + 31u, seed); } }
    }
    const float hole = serpent_NOSTRIL[1] * PIf / 2.f; const V3 at = snake_out(s, serpent_NOSTRIL[0], f->x < 0.f ? PIf - hole : hole, false); o->nostril = serpent_step(serpent_NOSTRIL[2] * 1.05f, serpent_NOSTRIL[2] * .55f, len(sub(p, at)) / s->head);
    if (o->eye > .35f) return;
    // Plates along both lips, taller than they are long; under the chin a groove.
    const float t = withinf((f->t - k->corner + .03f) / (1.03f - k->corner), 0.f, 1.f), high = f->z > 0.f ? .062f - .016f * t : .050f, z = fabsf(f->z), edge = f->t > k->corner - .03f ? 1.f : 0.f;
    if (f->t > k->corner) o->lip = expf(-z * z / (.010f * .010f));
    if (edge > 0.f && z < high && f->t < 1.02f) {
        const float n = f->z > 0.f ? 8.f : 9.f, a = t * n + (f->z > 0.f ? 0.f : .4f) + z * 1.5f, e = .5f - fabsf(a - down(a) - .5f), w = (1.03f - k->corner) / n, q = leastf(e * w, high - z);
        o->seam = serpent_step(.0045f + fine, .0008f, q); o->scale = .35f + .65f * serpent_step(0.f, .010f, q); o->keel = 0.f; o->each = hashed(many(a), f->z > 0.f, seed + (f->x < 0.f)); o->belly = f->z < 0.f ? 1.f : 0.f;
        return;
    }
    o->belly = mostf(o->belly, serpent_step(0.f, -.05f, f->z) * serpent_step(.02f, .40f, f->t));
    if (f->z < 0.f && f->t > k->corner + .10f) {
        const float groove = fabsf(f->x), w = .055f, a = f->t / w + (groove > .05f ? .5f : 0.f) + groove * 6.f, e = leastf((.5f - fabsf(a - down(a) - .5f)) * w, fabsf(fmodf(groove, .05f) - (groove > .025f ? .05f : 0.f)));
        o->seam = serpent_step(.0045f + fine, .0008f, e) * .8f; o->scale = .45f + .55f * serpent_step(0.f, .012f, e); o->keel = 0.f; o->each = hashed(many(a), many(f->x / .05f + 40.f), seed);
        return;
    }
    if (k->plated && f->t > .37f) crown(o, f->t, f->x, fine, seed);
    else if (!k->plated && f->t > .74f) granules(o, v3(f->x, f->t, f->z), k->fang > FOLDS ? .062f : .078f, fine, seed);
}
void serpent_see(const SerpentLore *lore, V3 p, float px, SerpentSeen *o) {
    *o = (SerpentSeen){.scale = 1.f, .each = .5f, .iris = 2.f};
    const Lore1 *l = NULL; float best = 3e38f, far = 0.f;
    for (size_t i = 0; i < lore->all.n; i++) { float off; const float at = nearest(&lore->all.p[i], p, &off), d = off / mostf(serpent_thick(&lore->all.p[i].made, at), 1e-9f); if (d < best) { best = d; far = at; l = &lore->all.p[i]; } }
    if (!l) return;
    const SerpentMade *s = &l->made; const SerpentKind *k = s->kind; const SerpentAt f = far > s->trunk && s->head > 0.f ? s->neck : serpent_on(&s->line, far); const V3 d = sub(p, f.at); const uint32_t seed = s->of->seed;
    o->on = s; o->far = far; o->t = far / s->trunk; o->r = serpent_thick(s, far); o->round = atan2f(dot(d, f.side), dot(d, f.up)); o->mid[0] = far; o->mid[1] = o->round;
    const float a = fabsf(o->round);
    if (k->form == SERPENT_SNAKE) {
        const float half = l->columns * .5f, v = rows_at(l, far), w = wide_at(l, far), small = px / w; Mid mid;
        o->face = serpent_face(s, p);
        o->belly = serpent_step(l->back - .02f, l->back + .05f, a);
        if (a < l->back || o->face.t > 0.f) {
            // An odd number of rows: one lies along the middle of its back.
            lattice(o, o->round / l->back * half + .5f + 200.f, v, small, k->keel, seed, &mid);
            o->mid[1] = (mid.u - 200.5f) / half * l->back; o->mid[0] = far + (mid.v - v) * w * LONG_;
        } else {
            // One wide plate to each row, lapping to the tail; behind the vent they are in pairs.
            const float y = v - down(v), under = far < s->trunk * .13f ? fabsf(a - PIf) * o->r / w : 1.f, e = leastf(y, 1.f - y);
            o->seam = mostf(serpent_step(.10f + small, .02f, e), serpent_step(.16f, .04f, under)); o->scale = (.45f + .55f * (1.f - y)) * serpent_step(0.f, .12f, y) * serpent_step(0.f, .12f, under); o->each = hashed(many(v), 77u, seed); o->mid[0] = far; o->keel = 0.f;
            const float fine = withinf(1.f - (small - .16f) / .30f, 0.f, 1.f);
            o->scale = .7f + (o->scale - .7f) * fine; o->seam *= fine;
        }
        if (o->face.t > -.05f) on_head(l, o, p, px);
        return;
    }
    o->belly = serpent_step(PIf * .60f, PIf * .78f, a);
    if (k->form == SERPENT_WORM) {
        // Rings, each a little swollen; the saddle has none.
        const float n = 130.f, v = o->t * n, y = v - down(v), saddle = serpent_step(.625f, .65f, o->t) * serpent_step(.775f, .75f, o->t), e = leastf(y, 1.f - y), fine = withinf(1.f - (px / (s->trunk / n) - .16f) / .30f, 0.f, 1.f);
        o->scale = 1.f - (1.f - serpent_eased(e / .30f)) * (1.f - .8f * saddle) * fine; o->seam = 1.f - o->scale; o->each = hashed(many(v), 5u, seed); o->head = saddle;
    } else if (k->form == SERPENT_MAW) {
        const float v = o->t * 24.f, y = v - down(v);
        // Fine creases go round it between the plates' edges, and rows of hard knobs along them.
        const float c = v * 6.f + (cloud(o->round * 3.f, v, seed) - .5f) * 1.6f, e = .5f - fabsf(c - down(c) - .5f);
        o->seam = mostf(serpent_step(.10f, .0f, y), .6f * serpent_step(.22f, .04f, e)); o->scale = 1.f - o->seam; o->each = hashed(many(v), 9u, seed); o->keel = serpent_step(.02f, .10f, y) * serpent_step(.36f, .16f, y); o->head = serpent_step(.97f, 1.f, o->t);
    } else if (k->form == SERPENT_TENTACLE) {
        float near = 3e38f;
        for (size_t i = 0; i < l->cups.n; i++) { const SerpentCup *c = &l->cups.p[i]; const float q = len(sub(p, c->at)) / c->r; if (q < near) near = q; }
        // 1 at a sucker's middle, .5 at its rim, 0 a little way off.
        o->sucker = withinf(1.f - near * .5f, 0.f, 1.f);
        const float c = rows_at(l, far) * 1.1f + (cloud(o->round * 2.5f, rows_at(l, far) * .7f, seed) - .5f) * 1.8f, e = .5f - fabsf(c - down(c) - .5f);
        o->seam = serpent_step(.20f, .02f, e); o->scale = 1.f - o->seam; o->each = cloud(o->round * 4.f, rows_at(l, far), seed + 3u);
    }
}

// ---- what is drawn on it
static float ring_(float x) { return fabsf(x - down(x) - .5f) * 2.f; }       // 1 between two marks, 0 in the middle of one
const char *const serpent_DRAWN[] = {"plain", "bands", "blotches", "diamonds", "zigzag", "stripes", "net", "speckle", NULL};
static float drawn_(const SerpentSeen *o, Text how) {
    const SerpentMade *s = o->on; const float d = s->thick * 2.f, x = o->mid[0] / d, a = o->mid[1], b = fabsf(a), tail = serpent_step(.16f, .11f, o->t); const uint32_t seed = s->of->seed;
#define IS(word) recipe_is(how, word)
    float v = -1.f; const float wild = cloud(x * 2.1f, a * 1.6f + 9.f, seed) - .5f;
    if (IS("bands")) v = .50f - ring_(x / 1.35f) + .22f * wild;
    else if (IS("blotches")) {
        const float side = ring_(x / 1.45f + .5f);
        v = mostf(1.f - 1.30f * ring_(x / 1.45f) - b * .62f + .55f * wild, .62f - .95f * side - fabsf(b - 1.62f) * 1.7f + .5f * wild);
    } else if (IS("diamonds")) { v = .92f - ring_(x / 1.55f) - b / 1.38f + .10f * wild; if (tail > 0.f) v = v + (.5f - ring_(x / .62f) - v) * tail; }
    else if (IS("zigzag")) { const float saw = ring_(x / 1.5f) * 2.f - 1.f; v = mostf(.34f - fabsf(a - .42f * saw) + .10f * wild, .30f - fabsf(b - 1.72f) * 1.5f - ring_(x / 1.5f) * .5f + .3f * wild); }
    else if (IS("stripes")) v = .19f - leastf(b, fabsf(b - 1.32f)) * (1.f + .25f * wild);
    else if (IS("net")) {
        // A python's: wide pale-edged patches on its back that run into one another, and others down its sides.
        const float w = cloud(x * .9f, a * .7f, seed + 5u) - .5f, q = ring_(x / 1.8f + .32f * w), h = ring_(x / 1.8f + .5f + .2f * w);
        v = mostf(1.02f - 1.02f * q - b * .72f + .55f * wild, .60f - .80f * h - fabsf(b - 1.55f) * 1.15f + .5f * wild);
    } else if (IS("speckle")) v = o->each > .80f ? .5f : -.5f;
    // On the head another: a bar from the eye to the corner of the jaw, and the crown darker behind.
    if (o->head > 0.f && s->kind->form == SERPENT_SNAKE && !IS("plain") && !IS("bands")) {
        const SerpentFace *f = &o->face; const float eye = s->kind->eye[0], corner = .16f, u = (eye - f->t) / (eye - corner), line = .118f - .070f * u;
        const float bar = u > -.55f && u < 1.1f ? .055f - fabsf(f->z - line) : -.2f, arrow = f->t < .60f && f->z > 0.f ? .040f - fabsf(fabsf(f->x) - .33f * (.60f - f->t)) : -.2f;
        v = v + (mostf(bar, arrow) * 5.f - v) * serpent_step(.02f, .10f, f->t);
    }
#undef IS
    return withinf(.5f + v * 1.6f, 0.f, 1.f);
}
float serpent_tell(const SerpentSeen *s, RSerpentIs is, Text drawn) {
    if (!s->on) return 0.f;
    switch (is) {
        case SERPENT_IS_SCALE: return s->scale;
        case SERPENT_IS_EACH: return s->each;
        case SERPENT_IS_KEEL: return s->keel;
        case SERPENT_IS_DRAWN: return drawn_(s, drawn);
        case SERPENT_IS_BELLY: return s->belly;
        case SERPENT_IS_ALONG: return withinf(s->far / s->on->line.long_, 0.f, 1.f);
        case SERPENT_IS_ROUND: return fabsf(s->round) / PIf;
        case SERPENT_IS_HEAD: return s->head;
        case SERPENT_IS_EYE: return s->eye;
        case SERPENT_IS_NOSTRIL: return s->nostril;
        case SERPENT_IS_LIP: return s->lip;
        case SERPENT_IS_SUCKER: return s->sucker;
        case SERPENT_IS_IRIS: return s->iris;
        case SERPENT_IS_PUPIL: return s->pupil;
        default: give_up("a serpent asked for what it has not");
    }
}
