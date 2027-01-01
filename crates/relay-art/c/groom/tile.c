// What is drawn for a strip of the hairs it is of, seen from out of it; and the roots of a head laid flat round the crown. Of src/groom/cards.rs.
#include "groom/strip.h"
#include "base/sort.h"

float groom_rough(const Groom *g) {
    // A coat over a whole body shines as strips all along a back would: rough enough for none to be a film of milk.
    return withinf((groom_is_coat(g) ? 0.84f : 0.62f) / powf(mostf(g->look.shine, 0.1f), 0.4f) * (1.f - 0.5f * g->look.wet), 0.15f, 0.95f);
}

enum { LIES = 40 };
enum { POINTS = 5 };                                             // small locks drawn on a strip of fur, each with a point of its own: one point to a strip is a feather
typedef struct { float mid[LIES + 1], half, out; } Tuft;
LIST(Tuft, Tufts);
typedef struct { const Groom *g; const GroomLock *l; const GroomStrands *s; Floats begins; float lies[LIES + 1][2]; } Tiling;
static const V3 *hair_of(const Tiling *t, size_t k) { return SPAN(t->s->at, k * t->s->n, t->s->n); }
static float v_of(const Tiling *t, size_t k, float u) { float b = AT(t->begins, k); return b + (1.f - b) * u / t->l->end; }
static float u_of(const Tiling *t, size_t k, float v) { float b = AT(t->begins, k); return (v - b) / (1.f - b) * t->l->end; }
/// Seen from out of its strip a lock is straight and as wide as the strip, whatever way both of them go: else what lies beside another strip than
/// its own would go to and fro on it.
static float across(const Tiling *t, size_t k, float u) {
    const GroomLock *l = t->l;
    const Along x = along_of(withinf(v_of(t, k, u), 0.f, 1.f), l->n);
    const V3 q = line_curve(hair_of(t, k), t->s->n, groom_whole(t->g, AT(t->s->which, k)), u);
    return dot(sub(q, lerp(l->line[x.k], l->line[x.k + 1], x.t)), lerp(l->side[x.k], l->side[x.k + 1], x.t)) / mix(l->wide[x.k], l->wide[x.k + 1], x.t);
}
/// How far out of its strip a hair is at a place, in the strip's half widths.
static float out_at(const Tiling *t, size_t k, float u) {
    const GroomLock *l = t->l;
    const size_t at = least_of(place((double)(withinf(v_of(t, k, u), 0.f, 1.f) * (float)(l->n - 1))), l->n - 1);
    return dot(sub(line_curve(hair_of(t, k), t->s->n, groom_whole(t->g, AT(t->s->which, k)), u), l->line[at]), l->up[at]) / l->wide[at];
}
static bool is_there(const Tiling *t, size_t k, float v) { float u = u_of(t, k, v); return u >= 0.f && u <= groom_end(t->g, AT(t->s->which, k)); }
static void lies_of(const Tiling *t, float v, float out[2]) {
    const float x = withinf(v, 0.f, 1.f) * (float)LIES;
    const size_t i = least_of(place((double)x), LIES - 1);
    const float s = ease(x - (float)i);
    for (int c = 0; c < 2; c++) out[c] = mix(t->lies[i][c], t->lies[i + 1][c], s);
}
/// Where a hair that grows so far across a strip of fur ends, as a share of the strip, and the middle of the lock it goes to.
static V2 pointed(uint32_t seed, uint32_t mid, float root) {
    const uint32_t k = (uint32_t)least_of(place((double)((root * 0.5f + 0.5f) * (float)POINTS)), POINTS - 1), i = mid * POINTS + k;
    return (V2){{0.58f + 0.42f * luck_of(seed, i, 96), ((float)k + 0.5f + 0.5f * (luck_of(seed, i, 97) - 0.5f)) / (float)POINTS * 2.f - 1.f + 0.25f * (luck_of(seed, i, 98) - 0.5f)}};
}
typedef struct { V2 a, b; float half, there; GroomInk ink; } Bit;
LIST(Bit, Bits);
static float share_of(float x, V2 span) { return withinf((x - span.c[0]) / mostf(span.c[1] - span.c[0], 1e-9f), 0.f, 1.f); }

GroomSheet groom_tile(Mem *m, const Groom *g, const GroomLock *l, const GroomStrands *s, size_t wide_, size_t high) {
    GroomSheet out = groom_sheet_new(m, wide_, high);
    Mem own;
    mem_open(&own);
    const float w = (float)wide_, h = (float)high, whole_ = groom_long(l->line, l->n);
    const size_t rows = l->n, many = s->which.n;
    const bool baked = groom_baked(g);
    Tiling t = {.g = g, .l = l, .s = s};
    // Where on the strip each hair begins; from there it goes on to the strip's end as the strip does.
    const size_t first = least_of(place((double)roundf(l->lead * (float)(rows - 1))), rows - 2);
    const V3 along = unit(sub(l->line[1], l->line[0]));
    SIZED(&own, t.begins, many);
    for (size_t k = 0; k < many; k++) AT(t.begins, k) = l->lead > 0.f ? withinf(l->lead + dot(sub(hair_of(&t, k)[0], l->line[first]), along) / whole_, 0.f, 0.5f) : 0.f;
    Keyeds depth = {0}, spare = {0};
    Floats out_of = {0};
    SIZED(&own, out_of, many);
    for (size_t k = 0; k < many; k++) {
        const float end = groom_end(g, AT(s->which, k));
        const V3 q = line_at(hair_of(&t, k), s->n, groom_whole(g, AT(s->which, k)), end * 0.5f);
        const size_t j = place((double)(leastf(v_of(&t, k, end * 0.5f), 1.f) * (float)(rows - 1)));
        if (j >= rows) give_up("a hair past the end of its strip");
        AT(out_of, k) = dot(sub(q, l->line[j]), l->up[j]);
        PUSH(&own, depth, (Keyed){key_of(AT(out_of, k)), (uint32_t)k});
    }
    sort_keyed(&own, &depth, &spare, 1);
    Floats on = {0};
    // Lashes lie on their strip as they stand: one with its few hairs spread out over it anew in each row would be a row of hooks.
    const bool lash = g->style.comb.is == COMB_LASH;
    float widest = 1.f;
    for (size_t k = 0; lash && k < many; k++) for (size_t r = 0; r <= LIES; r++) {
        const float v = (float)r / (float)LIES;
        if (is_there(&t, k, v)) widest = mostf(widest, leastf(fabsf(across(&t, k, u_of(&t, k, v))), 2.f));
    }
    for (size_t r = 0; r <= LIES; r++) {
        t.lies[r][0] = 0.f;
        t.lies[r][1] = widest;
        // The curls of one, and the way a coat lies, are its picture.
        if (baked || g->varied || l->of == OF_LOOSE || lash) continue;
        const float v = (float)r / (float)LIES;
        on.n = 0;
        for (size_t k = 0; k < many; k++) if (is_there(&t, k, v)) PUSH(&own, on, withinf(across(&t, k, u_of(&t, k, v)), -3.f, 3.f));
        if (on.n < 3) { if (r > 0) memcpy(t.lies[r], t.lies[r - 1], sizeof t.lies[r]); continue; }
        float mid = -0.f, far = -0.f;
        for (size_t i = 0; i < on.n; i++) mid += AT(on, i);
        mid = mid / (float)on.n;
        for (size_t i = 0; i < on.n; i++) far += sq(AT(on, i) - mid);
        t.lies[r][0] = mid;
        t.lies[r][1] = mostf(2.f * sqrtf(far / (float)on.n), 0.25f);
    }
    // A strip is no even sheet but tufts with gaps between them, each round and one before the other: that is what is seen of hair from a metre
    // away, where one hair is finer than a pixel.
    const bool fine = g->style.comb.is != COMB_BROW && g->style.comb.is != COMB_LASH && !g->varied, mass = l->of == OF_MASS && fine && !baked;
    // The tufts by their small lock's number, each with its hairs from the deepest out.
    Keyeds locks = {0};
    for (size_t i = 0; i < depth.n; i++) PUSH(&own, locks, (Keyed){AT(g->roots, AT(s->which, AT(depth, i).v)).lock[1], AT(depth, i).v});
    sort_keyed(&own, &locks, &spare, 1);
    Tufts made = {0};
    Ids of = {0};
    SIZED(&own, of, many);
    for (size_t from = 0, to; from < locks.n; from = to) {
        Tuft one = {0};
        for (to = from; to < locks.n && AT(locks, to).key == AT(locks, from).key; to++) AT(of, AT(locks, to).v) = (uint32_t)made.n;
        float far = 0.f, n = 0.f, deep = -0.f;
        for (size_t r = 0; r <= LIES; r++) {
            const float v = (float)r / (float)LIES;
            float ab[2];
            lies_of(&t, v, ab);
            on.n = 0;
            for (size_t i = from; i < to; i++) {
                const size_t k = AT(locks, i).v;
                if (!is_there(&t, k, v)) continue;
                const float x = (across(&t, k, u_of(&t, k, v)) - ab[0]) / ab[1];
                if (fabsf(x) < 2.f) PUSH(&own, on, x);
            }
            if (!on.n) { one.mid[r] = one.mid[most_of(r, 1) - 1]; continue; }
            float mid = -0.f;
            for (size_t i = 0; i < on.n; i++) mid += AT(on, i);
            one.mid[r] = mid / (float)on.n;
            for (size_t i = 0; i < on.n; i++) { far += sq(AT(on, i) - one.mid[r]); n += 1.f; }
        }
        one.half = mostf(2.f * sqrtf(far / mostf(n, 1.f)), 0.05f);
        for (size_t i = from; i < to; i++) deep += AT(out_of, AT(locks, i).v);
        one.out = deep / (float)(to - from);
        PUSH(&own, made, one);
    }
    Keyeds order = depth;
    if (mass) {
        order = (Keyeds){0};
        for (uint32_t k = 0; k < many; k++) PUSH(&own, order, (Keyed){key_of(mix(AT(made, AT(of, k)).out, AT(out_of, k), 0.3f)), k});
        sort_keyed(&own, &order, &spare, 1);
    }
    V2 all = {{FLT_MAX, -FLT_MAX}}, each = all;
    for (size_t k = 0; k < many; k++) all = (V2){{leastf(all.c[0], AT(out_of, k)), mostf(all.c[1], AT(out_of, k))}};
    for (size_t i = 0; i < made.n; i++) each = (V2){{leastf(each.c[0], AT(made, i).out), mostf(each.c[1], AT(made, i).out)}};
    const float mean = lock_mean(l), rough = groom_rough(g);
    out.long_ = whole_ / h / (2.f * mean / (0.94f * w));
    Bits parts = {0};
    Keyeds deepest = {0};
    for (size_t o = 0; o < order.n; o++) {
        const size_t k = AT(order, o).v;
        const uint32_t i = AT(s->which, k), lock = AT(g->roots, i).lock[1];
        const float end = groom_end(g, i);
        const GroomTint tint = groom_tint(g, i);
        const Tuft *tuft = &AT(made, AT(of, k));
        const bool tufted = mass && made.n > 2;
        const float deep_ = tufted ? 0.6f * share_of(tuft->out, each) + 0.4f * share_of(AT(out_of, k), all) : share_of(AT(out_of, k), all);
        // A hair is finer than the picture is: as wide as it can show, and there as much as it covers.
        const float real = (fine ? 0.85f : g->varied ? 1.9f : 0.9f) * (l->of == OF_UNDER ? 2.4f : 1.f) * AT(s->wide, k) / mean * w / 2.f, least_ = g->varied ? 1.1f : 0.6f;
        V2 mine = {{0.f, 0.f}};
        if (g->varied) mine = pointed(g->seed, l->mid, withinf(across(&t, k, 0.12f * end), -1.f, 1.f));
        const float half = mostf(real, least_), there = withinf(real / least_, g->varied ? 0.6f : 0.3f, 1.f);
        const float id = withinf(0.5f + 0.8f * (luck_of(g->seed, lock, 93) - 0.5f) + 0.6f * (luck_of(g->seed, i, 93) - 0.5f), 0.f, 1.f);
        const float l95 = mix(g->varied ? 0.72f : 0.7f, 1.f, luck_of(g->seed, i, 95)), l99 = mix(0.84f, 1.f, luck_of(g->seed, i, 99));
        const size_t steps = s->n * 4;
        bool has = false;
        V2 was = {{0.f, 0.f}};
        for (size_t j = 0; j <= steps; j++) {
            const float u = end * (float)j / (float)steps;
            float v = v_of(&t, k, u), ab[2], about = 0.f;
            if (v > 1.f) break;
            lies_of(&t, v, ab);
            float off = (across(&t, k, u) - ab[0]) / ab[1];
            if (tufted) {
                const float x = v * (float)LIES;
                const size_t r = least_of(place((double)x), LIES - 1);
                const float mid = mix(tuft->mid[r], tuft->mid[r + 1], x - (float)r);
                about = withinf((off - mid) / tuft->half, -1.5f, 1.5f);
                off = mix(off, mid, mix(0.15f, 0.5f, v));
            }
            if (g->varied) { off = mix(off, mine.c[1], 0.86f * ease(v * 1.05f)); v = v * mine.c[0] * l99; }
            const V2 now = {{(0.5f + 0.47f * off) * w, v * h}};
            if (has) {
                V3 glow, color = groom_look_at(&g->look, &tint, u, &glow);
                // A lash runs out into a point over most of its length.
                const float thin = lash ? 1.f - 0.85f * powf(u / end, 1.6f) : 1.f - 0.45f * ease((u / end - 0.75f) / 0.25f);
                // Deep in the lock, at the edge of its tuft and at its roots little light gets. Of a curl what comes to the front is lit, and what
                // goes round behind it is not. A coat is lit as its skin is.
                const float deep = baked ? ease(0.5f + 0.55f * out_at(&t, k, u)) : deep_;
                float light = g->varied ? mix(0.74f, 1.f, powf(deep, 0.7f)) * mix(0.80f, 1.f, ease(v * 6.f)) * l95
                    : mix(0.35f, 1.f, powf(deep, 0.7f)) * (1.f - 0.45f * leastf(about * about, 1.f)) * mix(0.62f, 1.f, ease((v - AT(t.begins, k)) * 6.f)) * l95;
                light = l->of == OF_MASS ? light : l->of == OF_UNDER ? light * 0.65f : mix(light, 1.f, 0.6f);
                // For who lights it as cloth; the hair before it on the way of the light makes most of that itself.
                const GroomInk ink = {mul(color, mix(1.f, light, baked ? 0.5f : 0.15f)), glow, light, id, rough, 0.35f * off + 0.35f * about, 0.f};
                if (baked) {
                    PUSH(&own, deepest, (Keyed){key_of(deep), (uint32_t)parts.n});
                    PUSH(&own, parts, (Bit){was, now, half * thin, there, ink});
                } else groom_sheet_line(&out, was, now, half * thin, there, &ink);
            }
            was = now;
            has = !(fabsf(off) > 1.03f);
        }
    }
    sort_keyed(&own, &deepest, &spare, 1);
    for (size_t i = 0; i < deepest.n; i++) { const Bit *b = &AT(parts, AT(deepest, i).v); groom_sheet_line(&out, b->a, b->b, b->half, b->there, &b->ink); }
    mem_close(&own);
    groom_sheet_fill(&out);
    return out;
}

// ---- the cap
/// By its angle from the top, a little behind.
V2 groom_flat_of(const GroomCap *c, V3 p) {
    V3 mid = c->mid, x = v3(1.f, 0.f, 0.f), back = v3(0.f, 1.f, 0.f), up = v3(0.f, 0.f, 1.f);
    float far = FLT_MAX;
    for (size_t i = 0; i + 2 < c->heads.n; i += 3) {
        const float off = len(sub(p, AT(c->heads, i)));
        if (off < far) { far = off; mid = AT(c->heads, i); x = AT(c->heads, i + 1); up = AT(c->heads, i + 2); back = cross(up, x); }
    }
    const V3 top = unit(add(mul(back, 0.42f), up)), y = cross(top, x), d = unit(sub(p, mid));
    const float a = acosf(withinf(dot(d, top), -1.f, 1.f)), u = dot(d, x), v = dot(d, y), l = mostf(hypotf(u, v), 1e-6f), r = leastf(a / 2.35f, 1.f) * 0.49f;
    return (V2){{0.5f + r * u / l, 0.5f + r * v / l}};
}
/// The roots of all of it, laid flat round the crown.
GroomSheet groom_capped(Mem *m, const Groom *g, const GroomCap *c, const GroomPosed *p, unsigned threads) {
    // Under long hair it is seen at the roots alone.
    const size_t side = g->style.long_ > 14.f ? 512 : 1024;
    const float q = (float)side, far = (g->style.long_ < 1.5f ? 9.f : 3.6f) * g->cm, full = g->style.long_ < 4.f ? 0.62f : 0.4f, rough = groom_rough(g) * 1.3f;
    GroomSheet out = groom_sheet_new(m, side, side);
    Mem own;
    mem_open(&own);
    const GroomStrands s = groom_strands(&own, g, p, most_of(g->roots.n / 60000, 1), threads);
#define FLAT(at) ({ V2 f_ = groom_flat_of(c, at); (V2){{f_.c[0] * q, f_.c[1] * q}}; })
    for (size_t k = 0; k < s.which.n; k++) {
        const uint32_t i = AT(s.which, k);
        const V3 *h = SPAN(s.at, k * s.n, s.n);
        const GroomTint tint = groom_tint(g, i);
        // A thin hair at the edge of the scalp hides next to nothing: drawn as the others are, a row of them is a painted band.
        const float fine = mix(0.12f, 1.f, ease((AT(g->roots, i).wide - 0.6f) / 0.35f));
        GroomInk ink = {.light = mix(0.5f, 0.85f, luck_of(g->seed, i, 94)), .id = luck_of(g->seed, i, 93), .rough = rough};
        float gone = 0.f;
        V2 was = FLAT(h[0]);
        for (size_t j = 1; j < s.n; j++) {
            gone += len(sub(h[j], h[j - 1]));
            const V2 now = FLAT(h[j]);
            V3 glow;
            ink.color = groom_look_at(&g->look, &tint, (float)j / (float)(s.n - 1) * 0.6f, &glow);
            groom_sheet_line(&out, was, now, 0.55f, full * fine * (1.f - 0.6f * ease(gone / far)), &ink);
            was = now;
            if (gone > far) break;
        }
    }
    mem_close(&own);
    // It ends where nothing grows any more, whatever hangs over that, or its own outline would be seen on the skin.
    for (size_t t = 0; t < c->tris.n; t++) {
        const uint32_t *v = AT(c->tris, t).v;
        const V2 at[3] = {FLAT(AT(c->at, v[0])), FLAT(AT(c->at, v[1])), FLAT(AT(c->at, v[2]))};
        const float much[3] = {ease(AT(c->much, v[0]) * 1.6f), ease(AT(c->much, v[1]) * 1.6f), ease(AT(c->much, v[2]) * 1.6f)};
        groom_sheet_thin(&out, at, much);
    }
    groom_sheet_fill(&out);
    return out;
}
