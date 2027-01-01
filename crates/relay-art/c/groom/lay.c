// A coat's strips for a game, cut along the lie of the hair, where that is long. The C of src/groom/lay.rs. They do not have to cover the body:
// its layers do (pelt.c). Each is a few locks, no longer than the hair is there, that comes up out of the layers and ends in the air; where the
// hair is short beside its width it goes on through the next strand.
#include "groom/strip.h"
#include "base/sort.h"

#define LONG_ 6.f                                               /* so many times as long as wide where there is hair enough before it to go on through */
#define LEAST_ 5.f                                              /* and nowhere less than this */
enum { LOOKED = 60000 };                                         // hairs looked at to know what is covered
// Where a strand is gone into from the one before it, and left for the next.
#define IN_ 0.40f
#define OUT_ 0.82f

typedef struct { V3 at; uint32_t lock; } SeedAt;
LIST(SeedAt, SeedAts);
LIST(GroomFollows, Followed);
/// All that stays the same however wide the strips are.
typedef struct {
    const Groom *g;
    V3s lie; size_t n, all;
    Floats long_; V3s ground; float mean;
    GroomCells starts;
    SeedAts seeds; V3s at;                                       // at: the seeds' places by themselves
    Keyeds order; Ids first;
} Coat;
static V3 coat_spot(const Coat *c, uint32_t i, float u) {
    Along x = along_of(withinf(u, 0.f, 1.f), c->n);
    const V3 *l = SPAN(c->lie, i * c->n, c->n);
    return lerp(l[x.k], l[x.k + 1], x.t);
}
typedef struct { Mem *m; V3s line; Followed of; Floats gone; } Through;
typedef struct { V3 on; float far; } Got;
static Got go_on(const Coat *c, Through *t, uint32_t i, V3 off, float from, float to, bool fade, float gone) {
    for (int k = fade ? 1 : 0; k <= 4; k++) {
        float s = (float)k / 4.f, u = mix(from, to, s);
        V3 q = add(coat_spot(c, i, u), fade ? mul(off, 1.f - s) : off);
        if (t->line.n) gone += len(sub(q, AT(t->line, t->line.n - 1)));
        PUSH(t->m, t->line, q);
        PUSH(t->m, t->of, (GroomFollows){i, u});
    }
    return (Got){AT(t->line, t->line.n - 1), gone};
}
/// From one root on through strand after strand, for so long.
static void go_through(const Coat *c, Through *t, size_t seed, float want) {
    t->line.n = t->of.n = 0;
    uint32_t now = AT(c->seeds, seed).lock;
    V3 off = sub(AT(c->seeds, seed).at, coat_spot(c, now, 0.f));
    Got g = go_on(c, t, now, off, 0.f, OUT_, false, 0.f);
    for (int turn = 0; turn < 40; turn++) {
        if (g.far + (1.f - OUT_) * AT(c->long_, now) >= want) break;
        V3 way = unit(sub(coat_spot(c, now, OUT_), coat_spot(c, now, OUT_ - 0.2f)));
        float reach = 0.45f * AT(c->long_, now), best = reach;
        uint32_t next = UINT32_MAX;
        int32_t lo[3], hi[3];
        cell_key(v3(g.on.c[0] - reach, g.on.c[1] - reach, g.on.c[2] - reach), c->starts.cell, lo);
        cell_key(v3(g.on.c[0] + reach, g.on.c[1] + reach, g.on.c[2] + reach), c->starts.cell, hi);
        for (int64_t x = lo[0]; x <= hi[0]; x++) for (int64_t y = lo[1]; y <= hi[1]; y++) for (int64_t z = lo[2]; z <= hi[2]; z++) {
            uint32_t cell = map_get(&c->starts.at, (uint32_t)x, (uint32_t)y, (uint32_t)z);
            if (cell == UINT32_MAX) continue;
            const uint32_t *in = heap_at(&c->starts.in, cell);
            for (size_t k = 0, n = heap_n(&c->starts.in, cell); k < n; k++) {
                uint32_t i = in[k];
                if (i == now) continue;
                V3 from = coat_spot(c, i, IN_), d = sub(from, g.on), w = unit(sub(coat_spot(c, i, IN_ + 0.2f), from));
                // What lies to the side costs more than what lies ahead.
                float a = dot(d, way), far = sqrtf(dot(d, d) + 2.f * (dot(d, d) - a * a));
                if (dot(w, way) > 0.55f && dot(AT(c->ground, i), AT(c->ground, now)) > 0.3f && (far < best || (far == best && next != UINT32_MAX && i < next))) { best = far; next = i; }
            }
        }
        if (next == UINT32_MAX) break;
        off = sub(g.on, coat_spot(c, next, IN_));
        now = next;
        g = go_on(c, t, now, off, IN_, OUT_, true, g.far);
    }
    V3 end = sub(g.on, coat_spot(c, now, OUT_));
    go_on(c, t, now, end, OUT_, 1.f, len(end) > 0.f, g.far);
}
/// Those near a place, told one after another.
#define ABOUT(cells, p, r, i, body) do { \
        const GroomCells *c_ = (cells); V3 p_ = (p); float r_ = (r); int32_t lo_[3], hi_[3]; \
        cell_key(v3(p_.c[0] - r_, p_.c[1] - r_, p_.c[2] - r_), c_->cell, lo_); cell_key(v3(p_.c[0] + r_, p_.c[1] + r_, p_.c[2] + r_), c_->cell, hi_); \
        for (int64_t x_ = lo_[0]; x_ <= hi_[0]; x_++) for (int64_t y_ = lo_[1]; y_ <= hi_[1]; y_++) for (int64_t z_ = lo_[2]; z_ <= hi_[2]; z_++) { \
            uint32_t cell_ = map_get(&c_->at, (uint32_t)x_, (uint32_t)y_, (uint32_t)z_); \
            if (cell_ == UINT32_MAX) continue; \
            const uint32_t *in_ = heap_at(&c_->in, cell_); \
            for (size_t k_ = 0, m_ = heap_n(&c_->in, cell_); k_ < m_; k_++) { uint32_t i = in_[k_]; body } \
        } } while (0)
static void lay_out(Mem *m, const Coat *c, float wide_, float least_, GroomStrips *out, Ids *hairs, Ids *at) {
    const Groom *g = c->g;
    Mem own;
    mem_open(&own);
    GroomCells grid = groom_cells(&own, c->at.p, c->at.n, mostf(wide_, 1e-4f));
    Flags done = {0};
    SIZED(&own, done, c->seeds.n);
    Through t = {.m = &own};
    out->n = hairs->n = at->n = 0;
    for (size_t o = 0; o < c->order.n; o++) {
        uint32_t i = AT(c->order, o).v;
        if (AT(done, i)) continue;
        AT(done, i) = 1;
        // One lock here and one there: the layers under them are the coat.
        if (luck_of(g->seed, i, 122) < 0.35f) {
            V3 p = AT(c->at, i);
            ABOUT(&grid, p, wide_, k, { if (len(sub(AT(c->at, k), p)) < 0.7f * wide_) AT(done, k) = 1; });
            continue;
        }
        // Long hair has broader strips, or a mane would be of threads.
        float w = mostf(wide_, AT(c->long_, AT(c->seeds, i).lock) / 16.f);
        go_through(c, &t, i, LONG_ * w);
        const size_t n = t.line.n;
        // From strand to strand it goes to and fro: in so few pieces each of those turns would be a corner.
        groom_smooth(t.line.p, n, 16);
        SIZED(&own, t.gone, n);
        AT(t.gone, 0) = 0.f;
        for (size_t k = 1; k < n; k++) AT(t.gone, k) = AT(t.gone, k - 1) + len(sub(AT(t.line, k), AT(t.line, k - 1)));
        float all = AT(t.gone, n - 1), mine = luck_of(g->seed, i, 121);
        if (all < 1e-5f) continue;
        GroomStrip s = {.rows = 2};
        for (size_t j = 0, k = 0; j <= PIECES; j++) {
            float v = (float)j / (float)PIECES;
            while (k + 2 < n && AT(t.gone, k + 1) < v * all) k++;
            float u = withinf((v * all - AT(t.gone, k)) / mostf(AT(t.gone, k + 1) - AT(t.gone, k), 1e-9f), 0.f, 1.f);
            s.line[j] = lerp(AT(t.line, k), AT(t.line, k + 1), u);
            s.of[j] = AT(t.of, u < 0.5f ? k : k + 1);
        }
        // As it is bent in the end, which is shorter than the way through the strands.
        float half = 0.5f * leastf(w, groom_long(s.line, PIECES + 1) / least_);
        for (size_t j = 0; j <= PIECES; j++) {
            float v = (float)j / (float)PIECES;
            s.wide[j] = half * mix(0.72f, 1.f, ease(v / 0.2f)) * mix(1.f, 0.42f, ease((v - 0.55f) / 0.45f));
        }
        for (size_t j = 0; j <= PIECES; j++) {
            V3 way = way_of(s.line, j, PIECES + 1), up_ = AT(c->ground, s.of[j].lock), side = unit(cross(way, up_));
            // Not all flat: beside each other in one plane they would cut each other to and fro.
            float turn = 0.5f * (mine - 0.5f);
            s.side[j] = unit(add(mul(side, cosf(turn)), mul(cross(side, way), sinf(turn))));
            V3 up = cross(side, way);
            // Lit as the skin under it is.
            s.up[j] = unit(add(mul(dot(up, up_) < 0.f ? mul(up, -1.f) : up, 0.25f), mul(up_, 0.75f)));
        }
        // What lies under it has hair now, all but what is at its edges and under its last points.
        for (int j = 0; j < 12; j++) {
            float v = (float)j / 12.f * 0.80f * (float)PIECES;
            size_t a = place((double)v);
            float u = fract(v);
            V3 q = lerp(s.line[a], s.line[a + 1], u), way = unit(sub(s.line[a + 1], s.line[a])), up_ = AT(c->ground, s.of[a].lock);
            float reach = mostf(all * 0.80f / 12.f, 0.84f * half), here = s.wide[a] + (s.wide[a + 1] - s.wide[a]) * u;
            ABOUT(&grid, q, reach + 0.6f * leastf(c->mean, 2.f * reach), k, {
                V3 d = sub(AT(c->at, k), q);
                d = sub(d, mul(up_, dot(d, up_)));
                float along = dot(sub(AT(c->at, k), q), way);
                if (fabsf(along) < 0.6f * all * 0.80f / 12.f + 0.2f * here && len(sub(d, mul(way, along))) < 0.84f * here) AT(done, k) = 1;
            });
        }
        uint32_t locks[PIECES + 1];
        size_t many = 0;
        for (size_t j = 0; j <= PIECES; j++) if (!many || locks[many - 1] != s.of[j].lock) locks[many++] = s.of[j].lock;
        float each = -0.f;
        for (size_t j = 0; j < many; j++) each += AT(c->long_, locks[j]);
        each = each / (float)many;
        // Never one row alone, however long the hair: ends that lie all in one line make a blade of it.
        uint32_t rows = to_u32(roundf(all / (0.40f * each)));
        s.rows = rows < 2 ? 2 : rows > ROWS ? ROWS : rows;
        PUSH(m, *at, (uint32_t)hairs->n);
        for (size_t j = 0; j < many; j++) {
            uint32_t from = AT(c->first, locks[j]), to = AT(c->first, locks[j] + 1);
            for (uint32_t h = from; h < to && h < from + 24; h++) PUSH(m, *hairs, h);
        }
        // They come up out of the layers and lift off them toward the end.
        for (size_t j = 0; j <= PIECES; j++) { float v = (float)j / (float)PIECES; s.line[j] = add(s.line[j], mul(AT(c->ground, s.of[j].lock), g->cm * (0.30f * v * v - 0.45f * (1.f - v)))); }
        PUSH(m, *out, s);
    }
    PUSH(m, *at, (uint32_t)hairs->n);
    mem_close(&own);
}
/// The strips of a coat at rest, of no more than so many triangles.
GroomStrips groom_strips(Mem *m, const Groom *g, const GroomPosed *p, size_t tris, unsigned threads) {
    GroomStrips out = {0};
    if (!g->locks[1].n || !g->roots.n) return out;
    Mem own;
    mem_open(&own);
    Coat c = {.g = g, .lie = groom_lies(&own, g, p, threads), .n = p->n, .all = g->locks[1].n};
    const size_t n = p->n, all = c.all;
    V3s starts = {0};
    SIZED(&own, c.long_, all);
    SIZED(&own, c.ground, all);
    SIZED(&own, starts, all);
    float sum = -0.f;
    for (size_t i = 0; i < all; i++) {
        AT(c.long_, i) = groom_long(SPAN(c.lie, i * n, n), n);
        AT(c.ground, i) = unit(v4_way(&AT(p->ground, AT(g->locks[1], i).by[0] * n)));
        AT(starts, i) = coat_spot(&c, (uint32_t)i, IN_);
        sum += AT(c.long_, i);
    }
    c.mean = sum / (float)all;
    c.starts = groom_cells(&own, starts.p, all, mostf(0.5f * c.mean, 1e-4f));
    // Of those in locks: where most of a coat is loose wool, every so many of all of them would leave places nobody looks at.
    size_t still = 0, k = 0;
    for (size_t i = 0; i < g->roots.n; i++) still += !AT(g->roots, i).loose;
    size_t every = most_of((still + LOOKED - 1) / LOOKED, 1);
    for (size_t i = 0; i < g->roots.n; i++) {
        const GroomRoot *r = &AT(g->roots, i);
        if (r->loose) continue;
        if (k++ % every == 0) { PUSH(&own, c.seeds, (SeedAt){r->at, r->lock[1]}); PUSH(&own, c.at, r->at); }
    }
    for (uint32_t i = 0; i < c.seeds.n; i++) PUSH(&own, c.order, (Keyed){key_of(luck_of(g->seed, i, 120)), i});
    Keyeds spare = {0};
    sort_keyed(&own, &c.order, &spare, threads);
    SIZED(&own, c.first, all + 1);
    FILL(c.first, UINT32_MAX);
    for (size_t i = g->roots.n; i-- > 0;) AT(c.first, AT(g->roots, i).lock[1]) = (uint32_t)i;
    AT(c.first, all) = (uint32_t)g->roots.n;
    for (size_t i = all; i-- > 0;) if (AT(c.first, i) == UINT32_MAX) AT(c.first, i) = AT(c.first, i + 1);

    // As narrow as the triangles are enough for.
    size_t many = most_of(tris / (2 * PIECES), 8);
    float least_ = 0.35f * g->cm, wide_ = 0.7f * g->cm;
    Ids hairs = {0}, at = {0};
    lay_out(m, &c, wide_, LEAST_, &out, &hairs, &at);
    for (int t = 0; t < 6; t++) {
        if (out.n <= many && (out.n * 10 >= many * 8 || wide_ <= least_)) break;
        // What it needs goes with how wide they are and with how long: with both together.
        wide_ = mostf(wide_ * sqrtf((float)out.n / (0.92f * (float)many)), least_);
        lay_out(m, &c, wide_, LEAST_, &out, &hairs, &at);
    }
    // Too few for strips so slim: they are as many as was said all the same, and broader than they should be.
    float slim = LEAST_;
    for (int t = 0; t < 60; t++) {
        if (out.n <= many) break;
        wide_ *= 1.15f;
        // A little at first: often it is only a few too many.
        if (t > 5) slim *= 1.f - 0.04f * (float)(t - 5 < 5 ? t - 5 : 5);
        lay_out(m, &c, wide_, slim, &out, &hairs, &at);
    }
    for (size_t i = 0; i < out.n; i++) {
        GroomStrip *s = &AT(out, i);
        s->n_hairs = AT(at, i + 1) - AT(at, i);
        s->hairs = SPAN(hairs, AT(at, i), s->n_hairs);
        if (!g->tones.n || !s->n_hairs) continue;
        V3 tone = {{0.f, 0.f, 0.f}};
        for (size_t h = 0; h < s->n_hairs; h++) tone = add(tone, AT(g->tones, s->hairs[h]));
        s->tone = mul(tone, 1.f / (float)s->n_hairs);
    }
    mem_close(&own);
    return out;
}

// ---- its picture: its hairs' colours in `rows` of small locks, one behind the other. Drawn hair by hair, a copy of it 8 pixels wide would be
//      one flat blade: so each lock has a width and a shade of its own.
/// Locks beside each other in a row, and hairs seen in one: a strip is ten or twenty pixels wide where one looks at a beast, and more of them
/// than that would be one flat colour.
enum { LOCKS = 2, STREAKS = 9, STEPS = 12 };
typedef struct { const Groom *g; GroomSheet *to; const GroomStrip *s; float rough, bright, wide; } Drawing;
static uint32_t any_of(const Drawing *d, float x) { return d->s->hairs[least_of(of_many(x, d->s->n_hairs), d->s->n_hairs - 1)]; }
/// A piece of hair at a time, from its root down: where it is at a share of its length, how wide and how light.
typedef struct { float x[STEPS + 1], wide[STEPS + 1], light[STEPS + 1]; } Going;
static void draw_hair(Drawing *d, uint32_t hair, float from, float end, float id, const Going *g, float lean) {
    GroomTint tint = groom_tint(d->g, hair);
    V2 was = {{g->x[0], from}};
    for (int j = 1; j <= STEPS; j++) {
        float t = (float)j / (float)STEPS;
        V3 glow, color = groom_look_at(&d->g->look, &tint, t, &glow);
        V2 now = {{g->x[j], from + t * end}};
        d->bright += bright_of(color) * g->wide[j];
        d->wide += g->wide[j];
        GroomInk ink = {mul(groom_among(color), mix(1.f, g->light[j], 0.85f)), glow, g->light[j], id, d->rough, lean, 0.f};
        groom_sheet_line(d->to, was, now, mostf(g->wide[j], 0.55f), 1.f, &ink);
        was = now;
    }
}
GroomSheet groom_strip_sheet(Mem *m, const Groom *g, const GroomStrip *s, uint32_t seed, size_t wide_, size_t high, float rough) {
    GroomSheet out = groom_sheet_new(m, wide_, high);
    if (!s->n_hairs) return out;
    if (!s->rows) {
        // A hair by itself is all of its strip.
        const GroomTint tint = groom_tint(g, s->hairs[0]);
        for (int j = 0; j < STEPS; j++) {
            V3 glow, color = groom_look_at(&g->look, &tint, ((float)j + 0.5f) / (float)STEPS, &glow);
            const GroomInk ink = {color, glow, 1.f, 0.5f, rough, 0.f, 0.f};
            groom_sheet_line(&out, (V2){{(float)wide_ / 2.f, (float)high * (float)j / (float)STEPS}}, (V2){{(float)wide_ / 2.f, (float)high * (float)(j + 1) / (float)STEPS}}, (float)wide_, 1.f, &ink);
        }
        groom_sheet_fill(&out);
        return out;
    }
    const uint32_t rows = s->rows;
    const float w = (float)wide_, h = (float)high, room = w / (float)LOCKS, step = h / ((float)rows + 0.9f), long_ = 1.9f * step;
    Drawing d = {.g = g, .to = &out, .s = s, .rough = rough};
    Going go;
    // From the last row back to the first: each lies on the roots of the one after it.
    for (uint32_t row = rows; row-- > 0;) for (int turn = 0; turn < 2; turn++) {
        const bool deep = !turn;
        uint32_t order[LOCKS + 1], many = LOCKS + (deep ? 1 : 0);
#define LOCK(k, i) luck_of(seed, row * 64 + ((k) + (deep ? 32u : 0u)), i)
        for (uint32_t k = 0; k < many; k++) { uint32_t j = k; for (; j && rank(LOCK(order[j - 1], 1)) > rank(LOCK(k, 1)); j--) order[j] = order[j - 1]; order[j] = k; }
        for (uint32_t o = 0; o < many; o++) {
            const uint32_t k = order[o];
#define OWN(i) LOCK(k, i)
            float mid = room * (deep ? (float)k + 0.5f * (OWN(2) - 0.5f) : (float)k + 0.5f + (row % 2 == 1 ? 0.22f : -0.12f) + 0.8f * (OWN(2) - 0.5f));
            float from = row == 0 ? 0.f : mostf(((float)row + 0.9f * (OWN(8) - 0.6f)) * step, 0.f);
            float end = leastf(long_ * (deep ? mix(0.62f, 0.86f, OWN(3)) : mix(0.60f, 1.02f, OWN(3))), h - from);
            float half = room * mix(0.36f, 0.52f, OWN(4)), aside = room * 1.4f * (OWN(5) - 0.5f);
            float shade = deep ? 0.78f : mix(0.84f, 1.10f, OWN(6));
            // Of one colour for the most part, or all locks would be the same mixture of all of them.
            uint32_t main = any_of(&d, OWN(7));
            for (uint32_t turned_ = 0; turned_ < STREAKS; turned_++) {
                // Not from one side to the other, or each would lie on the one before.
                const uint32_t j = turned_ * 5 % STREAKS;
#define HAIR(i) luck_of(seed, 4096 + row * 512 + (k * 32 + j) + (deep ? 256u : 0u), i)
                float x = ((float)j + 0.5f) / (float)STREAKS * 2.f - 1.f;
                // The first come out of the skin one here and one there: no edge is seen where the long hair begins.
                float begin = from + (row == 0 ? 0.42f * step * HAIR(13) : 0.f);
                float h7 = HAIR(7), h15 = HAIR(15), h14 = HAIR(14), h8 = HAIR(8);
                for (int i = 0; i <= STEPS; i++) {
                    float t = (float)i / (float)STEPS;
                    // Side by side from the root on, a little closer toward the end, where each has a point of its own: a lock that runs
                    // together into one is a leaf from farther off.
                    float wide = mix(0.70f, 1.f, ease(t / 0.4f)) * (1.f - 0.40f * powf(t, 1.5f));
                    go.x[i] = mid + aside * t * t + half * (wide * x + 0.30f * (h7 - 0.5f) + 0.7f * (h15 - 0.5f) * t * t);
                    go.wide[i] = half / (float)STREAKS * mix(0.45f, 0.95f, h14) * mix(1.f, 0.12f, t * t);
                    go.light[i] = shade * mix(row == 0 ? 0.88f : 0.80f, 1.f, ease(t * 2.2f)) * (1.f - 0.30f * x * x) * mix(0.46f, 1.12f, h8);
                }
                draw_hair(&d, HAIR(12) < 0.4f ? any_of(&d, HAIR(9)) : main, begin, end * (1.f - 0.20f * x * x - 0.60f * HAIR(10)), HAIR(11), &go, x);
            }
        }
    }
    // And single ones that lie across the others.
#undef OWN
#define OWN(i) luck_of(seed, k + 9000, i)
    for (uint32_t k = 0; k < 3 * rows; k++) {
        float x = OWN(1) * w, to = (OWN(2) - 0.5f) * room, from = OWN(6) * ((float)rows - 0.6f) * step;
        for (int i = 0; i <= STEPS; i++) {
            float t = (float)i / (float)STEPS;
            go.x[i] = x + to * t * t;
            go.wide[i] = mix(0.75f, 0.5f, t);
            go.light[i] = mix(0.70f, 1.f, ease(t * 3.f));
        }
        draw_hair(&d, any_of(&d, OWN(3)), from, leastf(long_ * mix(0.7f, 1.f, OWN(4)), h - from), OWN(5), &go, 0.f);
    }
    // With all its shades it is as light as the hair it stands for, and as the short hair on the skin beside it.
    groom_sheet_lit(&out, d.bright / mostf(d.wide, 1e-6f));
    groom_sheet_fill(&out);
    return out;
}
