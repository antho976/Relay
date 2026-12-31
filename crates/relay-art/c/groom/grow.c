// One groom made on a figure as it stands: roots spread, guides combed, strands told which they go by. The C of src/groom/make.rs, and of the
// two of src/groom/mod.rs that ask a figure's face shapes and its file.
#include "base/sort.h"
#include "groom/in.h"
#include "human/head.h"
#include "stuff/face.h"

typedef struct { bool is; uint32_t v; } MayId;
LIST(MayId, MayIds);
/// All that growing one groom goes by.
typedef struct {
    const RGroomRecipe *r;
    const char *kind;
    RStyle s;
    const GroomCoat *coat;          // NULL: it is no beast's
    const GroomOwn *own;            // NULL: no maker's own numbers
    Figure skin_of;                 // the skin those are of
    Floats grown;                   // how much grows at each of its points
    GroomHead head;
    const Figure *bare, *f;
    float cm;
    bool scalp, lash, brow, beard, rows, ropes, faced;
    const Layer *slots, *mat;       // what each face of the figure and of its bare body is of
    uint32_t on;                    // the material it grows on, where one was said
    Flags may;                      // of each material of the bare body, whether it may grow there
    V3s first;                      // where each drawn line begins
    float reach;
    GroomSkin skin;
    double area, full;
    GroomSeeds seeds;               // where the guides grow
    V3s at;
    Ids groups;
    GroomNear near;
    const GroomCombing *combing;
    size_t jaw;                     // the lower jaw of a beast, or NO_BONE
    const Groom *g;
    unsigned threads;
} Growing;

static double sqd(double x) { return x * x; }
static size_t fewest(size_t a, size_t b) { return least_of(a, b); }
/// How far off its row's middle a place is, 0 to 1 at the edge of the next: skin shows there.
static float between_rows(V3 l) { float x = row_round(l) / ROW_; return fabsf(x - roundf(x)) * 2.f; }

// ---- where it grows
static bool may_grow(const void *of, size_t t) {
    const Growing *a = of;
    if (a->own) return true;
    if (!a->coat && a->r->on.is) return a->slots && t < a->slots->data.u32.n && AT(a->slots->data.u32, t) == a->on;
    if (!a->mat || t >= a->mat->data.u32.n) return !a->coat;
    uint32_t k = AT(a->mat->data.u32, t);
    return k < a->may.n ? AT(a->may, k) : !a->coat;
}
static float much_grows(const void *of, V3 p) {
    const Growing *a = of;
    const RGroomRecipe *r = a->r;
    const RStyle *s = &a->s;
    const GroomHead *head = &a->head;
    if (a->coat) return groom_coat_about(a->coat, p);
    if (r->on.is) return 1.f;
    float much;
    if (a->scalp) much = !r->lines.n || head->has_face ? groom_head_scalp(head, p) : 1.f;
    else if (a->lash) much = 0.f;
    else if (a->brow) much = groom_head_by_brows(head, p) ? 1.f : 0.f;
    else much = groom_head_grows(head, a->kind, p);
    V3 l = head_l(head, p);
    // Closer along a parting and behind the hairline, where one looks into it.
    if (s->comb.is == COMB_PART && !r->lines.n && much > 0.f) {
        float open = ease((1.9f - fabsf(l.c[0] - groom_parted(s, l))) / 0.8f) * ease((6.f - l.c[1]) / 2.f) * ease((l.c[2] - 5.f) / 2.f);
        much *= mix(0.7f, 1.f, mostf(open, ease((2.6f - groom_head_above(head, p)) / 1.f) * ease((-2.f - l.c[1]) / 2.f)));
    }
    // A crest, no more than a hand wide.
    if (s->comb.is == COMB_UP) much *= 1.f - ease((fabsf(l.c[0]) - 1.7f) / 0.7f);
    if (a->rows) much *= 1.f - ease((between_rows(l) - 0.62f) / 0.2f);
    if (r->places.n) {
        float top = 0.f;
        for (size_t i = 0; i < r->places.n; i++) top = mostf(top, groom_head_place(head, AT(r->places, i), p));
        much *= top;
    }
    if (a->first.n) {
        float d = FLT_MAX;
        for (size_t i = 0; i < a->first.n; i++) d = leastf(d, len(sub(AT(a->first, i), p)));
        much *= ease((a->reach - d) / (0.3f * a->reach));
    }
    return much;
}

// ---- lashes
/// Where lashes grow: along the rims of both lids of both eyes. `much` under .75 is a lower lid's, `on` how far out it is.
enum { LASH_ROW = 45, LASH_ROWS = 4 };         // places along each rim, and rims of one head
static bool lashes(Mem *m, const Growing *a, GroomSeeds *out, const char **why) {
    enum { N = LASH_ROW - 1 };
    if (!a->head.has_face) { *why = "lashes grow on the lids human() makes; elsewhere draw them: lines=[[..]]"; return false; }
    const RHumanFace *f = &a->head.face;
    Mem own;
    mem_open(&own);
    Bvh near = {0};
    bool has = false;
    for (uint32_t k = 0; k <= (a->head.moved ? a->head.moved->n : 0); k++) {
        // Of a body that was taken apart there are as many eyes as heads, each where its head went.
        const GroomWas w = a->head.moved ? a->head.moved->by(a->head.moved->of, k) : (GroomWas){0};
        const size_t first = out->n;
        bool gone = false;
        for (int e = 0; e < LASH_ROWS; e++) {
            const float side = e < 2 ? 1.f : -1.f, much = e & 1 ? 0.5f : 1.f;
            const int low = e & 1;
            // By the lid itself, however the face was pulled about.
            V3s rim = groom_head_rim(&own, &a->head, k, side, low);
            if (rim.n > 8) {
                V3 line[N + 1], even[N + 1];
                Floats sum = {0};
                groom_even(&own, &sum, rim.p, rim.n, line, N + 1);
                groom_even(&own, &sum, line + 2, N - 2, even, N + 1);
                for (int i = 0; i <= N; i++) PUSH(m, *out, ((GroomSeed){even[i], {{0.f, -1.f, 0.f}}, much, 0, {(float)i / (float)N, 0.f, 0.f}}));
                continue;
            }
            if (!has) { near = bvh_new(&own, mesh_tri3s(&own, a->bare->mesh.at, a->bare->mesh.corners), a->threads); has = true; }
            const float s = sinf(f->tilt), c = cosf(f->tilt);
            for (int i = 0; i <= N; i++) {
                float t = -0.80f + 1.76f * (float)i / (float)N, x = t * f->open.c[2] * 0.985f, y = facial_rims(f, x).c[low];
                float z = sqrtf(mostf(1.f - x * x - y * y, 0.01f));
                V3 q = add(f->eye, mul(v3(x * c - y * s, -z, y * c + x * s), f->lid)), p = now_at(&w, add(v3(q.c[0] * side, q.c[1], q.c[2]), a->head.lift));
                Near h;
                if (bvh_nearest(&near, p, 0.6f * f->cm, &h)) p = h.at;
                else gone |= a->head.moved != NULL;
                PUSH(m, *out, ((GroomSeed){p, {{0.f, -1.f, 0.f}}, much, 0, {(t + 0.8f) / 1.76f, 0.f, 0.f}}));
            }
        }
        if (gone) out->n = first;
    }
    mem_close(&own);
    if (!out->n) *why = "there are no eyes on it for lashes to grow by";
    return out->n;
}
/// How a lash turns as its lid goes so far: a lid rolls over the eye, about a line through both its corners' depths.
static V3 rolled(const Growing *g, size_t i, V3 go) {
    const V3s *at = &g->at; const size_t row = LASH_ROW; const float cm = g->cm; const GroomWas w = groom_was(&g->head, AT(*at, i));
    V3 a = AT(*at, i / row * row), b = AT(*at, i / row * row + row - 1), along = unit(sub(b, a));
    V3 out = sub(AT(*at, i), add(mul(add(a, b), 0.5f), now_way(&w, v3(0.f, 0.6f * cm, 0.f))));
    out = sub(out, mul(along, dot(out, along)));
    return mul(along, withinf(dot(cross(out, go), along) / mostf(dot(out, out), 1e-9f), -1.f, 1.f));
}
/// Places between those along a rim: most on the upper lid.
static void fan(Mem *m, const GroomSeeds *seeds, size_t many, uint32_t seed, GroomSeeds *out) {
    const size_t row = LASH_ROW, heads = seeds->n / (row * LASH_ROWS);
    SIZED(m, *out, many);
    for (size_t at = 0; at < many; at++) {
        uint32_t i = (uint32_t)at;
        size_t r = 2 * (size_t)(luck_of(seed, i, 2) < 0.5f) + (luck_of(seed, i, 1) > 0.80f);
        if (heads > 1) r += LASH_ROWS * fewest(place((double)(luck_of(seed, i, 5) * (float)heads)), heads - 1);
        float x = luck_of(seed, i, 3) * (float)(row - 1);
        size_t k = fewest(place((double)x), row - 2);
        const GroomSeed *a = &AT(*seeds, r * row + k), *b = &AT(*seeds, r * row + k + 1);
        float t = x - (float)k, wide_ = 0.35e-3f * chance(seed, i, 4);
        GroomSeed s = *a;
        s.at = add(lerp(a->at, b->at, t), v3(0.f, wide_ * 0.3f, wide_ * 0.5f));
        s.on[0] = a->on[0] + (b->on[0] - a->on[0]) * t;
        s.on[1] = s.on[2] = 0.f;
        s.much = 1.f;
        AT(*out, at) = s;
    }
}

// ---- roots
typedef struct { const Growing *a; const GroomSeeds *all; uint32_t salt; uint8_t *is; } Sieve;
static void sieve_some(void *of, size_t from, size_t to) {
    const Sieve *a = of;
    const uint32_t seed = a->a->r->seed;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(*a->all, i).at;
        a->is[i] = a->a->coat ? groom_coat_stands(a->a->coat, p, luck_of(seed ^ a->salt, (uint32_t)i, 91)) : luck_of(seed, (uint32_t)i, 91) < groom_head_grows(&a->a->head, a->a->kind, p);
    }
}
static void strewn(Mem *m, const Growing *a, size_t many, uint32_t salt, GroomSeeds *out) {
    const uint32_t seed = a->r->seed + salt;
    if (a->own || (!a->coat && !a->brow)) { groom_skin_scatter(m, &a->skin, many, seed, a->threads, out); return; }
    Mem own;
    mem_open(&own);
    GroomSeeds all = {0};
    Flags is = {0};
    Ids left = {0};
    groom_skin_scatter(&own, &a->skin, a->coat ? many * 9 / 4 : many * 24, seed, a->threads, &all);
    SIZED(&own, is, all.n);
    share(all.n, 256, a->threads, sieve_some, &(Sieve){a, &all, salt, is.p});
    for (size_t i = 0; i < all.n; i++) if (AT(is, i)) PUSH(&own, left, (uint32_t)i);
    // Evenly fewer: they come in the order of the faces they stand on.
    size_t few = fewest(many, left.n);
    SIZED(m, *out, few);
    for (size_t i = 0; i < few; i++) AT(*out, i) = AT(all, AT(left, i * left.n / few));
    mem_close(&own);
}
/// Hair of the lower jaw goes by the lower jaw's, however close the lips lie.
static MayId below(const Growing *a, const GroomSeed *s) {
    if (a->jaw == NO_BONE) return (MayId){0};
    Hang h = groom_skin_hang(&a->skin, s);
    bool is = false;
    for (int k = 0; k < HANGS; k++) is |= h.c[k].bone == a->jaw && h.c[k].by > 0.5f;
    return (MayId){true, is};
}
static bool of_group(const void *of, uint32_t i, uint32_t g) { return AT(((const Growing *)of)->groups, i) == g; }
static bool of_like_group(const void *of, uint32_t i, uint32_t g) { return AT(((const Growing *)of)->groups, i) % 10 == g % 10; }
/// Of a maker's own skin, which may be as thin as an ear: only what grows on the side it faces itself.
typedef struct { const Growing *a; V3 up; } Facing;
static bool of_facing(const void *of, uint32_t i, uint32_t with) { (void)with; const Facing *f = of; return dot(AT(f->a->seeds, i).up, f->up) > 0.2f; }
static GroomRoot led(const Growing *a, V3 p, MayId group, const V3 *up) {
    GroomFound few[5];
    size_t n = a->own && up ? groom_near_few(&a->near, p, 4, of_facing, &(Facing){a, *up}, 0, few) : group.is ? groom_near_few(&a->near, p, 4, of_group, a, group.v, few) : 0;
    if (!n) n = groom_near_few(&a->near, p, 4, NULL, NULL, 0, few);
    // By how near, down to nothing where another takes its place.
    float far = mostf(n == 4 ? few[3].d : n ? few[n - 1].d * 1.3f : 1.f, 1e-6f), w[3] = {0.f, 0.f, 0.f}, sum = -0.f;
    GroomRoot o = {.at = p, .long_ = 1.f, .wide = 1.f};
    size_t top = fewest(n, 3);
    for (size_t k = 0; k < top; k++) { w[k] = sq(mostf(1.f - few[k].d / far, 0.01f)); sum += w[k]; }
    for (size_t k = 0; k < 3; k++) {
        if (k < n) { o.by[k] = (uint16_t)few[k].i; o.w[k] = w[k] / sum; }
        else o.by[k] = o.by[0];
    }
    return o;
}
/// A strand goes by the guides on its own side; which that is, the nearest one says where the place itself does not.
static MayId side_of(const Growing *a, V3 p) {
    GroomFound one[5];
    // Of a lash the lid it stands on says it.
    if (a->lash) return groom_near_few(&a->near, p, 1, NULL, NULL, 0, one) ? (MayId){true, AT(a->groups, one[0].i)} : (MayId){0};
    if (!a->scalp && a->s.comb.is != COMB_BROW) return (MayId){0};
    uint32_t g = groom_group(a->combing, head_l(&a->head, p));
    return groom_near_few(&a->near, p, 1, a->rows ? of_group : of_like_group, a, g, one) ? (MayId){true, AT(a->groups, one[0].i)} : (MayId){0};
}
typedef struct { const Growing *a; const GroomSeeds *from; GroomRoot *out; } Centring;
static void centre_some(void *of, size_t from, size_t to) {
    const Centring *c = of;
    for (size_t i = from; i < to; i++) {
        const GroomSeed *x = &AT(*c->from, i);
        MayId g = below(c->a, x);
        c->out[i] = led(c->a, x->at, g.is ? g : side_of(c->a, x->at), &x->up);
    }
}
static void centres(Mem *m, const Growing *a, size_t many, uint32_t salt, GroomRoots *out) {
    Mem own;
    mem_open(&own);
    GroomSeeds seeds = {0};
    if (a->lash) fan(&own, &a->seeds, many, salt, &seeds);
    else strewn(&own, a, many, salt, &seeds);
    SIZED(m, *out, seeds.n);
    share(seeds.n, 64, a->threads, centre_some, &(Centring){a, &seeds, out->p});
    mem_close(&own);
}
/// The lock each place is of: nearest, of its own side, and a large one takes from those round it.
typedef struct { const Growing *a; const GroomRoots *to; const V3s *at; const MayIds *side; GroomNear near; float wobble; uint32_t salt; bool bulky; const V3s *up; uint32_t *out; } Locking;
static bool of_side(const void *of, uint32_t i, uint32_t g) { const Locking *l = of; return AT(l->a->groups, AT(*l->to, i).by[0]) == g; }
typedef struct { const Locking *l; V3 up; } LockFacing;
static bool of_facing_lock(const void *of, uint32_t i, uint32_t with) { (void)with; const LockFacing *f = of; return dot(AT(f->l->a->seeds, AT(*f->l->to, i).by[0]).up, f->up) > 0.2f; }
static void lock_some(void *of, size_t from, size_t to) {
    const Locking *l = of;
    const uint32_t seed = l->a->r->seed;
    const float cm = l->a->cm;
    for (size_t i = from; i < to; i++) {
        // Locks are not of straight-sided plots.
        V3 p = AT(*l->at, i), q = add(p, mul(groom_drift(mul(p, 1.f / (0.9f * cm)), seed + 31), 0.25f * l->wobble));
        MayId g = AT(*l->side, i);
        GroomFound few[5];
        const LockFacing facing = {l, l->up ? AT(*l->up, i) : v3(0.f, 0.f, 0.f)};
        size_t n = l->up ? groom_near_few(&l->near, q, 5, of_facing_lock, &facing, 0, few) : groom_near_few(&l->near, q, 5, g.is ? of_side : NULL, l, g.v, few);
        uint32_t best = 0;
        int32_t least_ = 0;
        for (size_t k = 0; k < n; k++) {
            // Nor of one size.
            float bulk = l->bulky ? 0.62f + 1.05f * sq(luck_of(seed, few[k].i, l->salt)) : 1.f;
            int32_t own = rank(few[k].d / bulk);
            if (!k || own < least_) { least_ = own; best = few[k].i; }
        }
        if (!n && groom_near_few(&l->near, q, 1, NULL, NULL, 0, few)) best = few[0].i;
        l->out[i] = best;
    }
}
static void nearest_lock(Mem *m, const Growing *a, const GroomRoots *to, const V3s *at, const MayIds *side, const V3s *up, Ids *out) {
    Mem own;
    mem_open(&own);
    float cell = (float)sqrt(a->area / (double)most_of(to->n, 1));
    Locking l = {a, to, at, side, near_new(mostf(cell, 1e-5f) * 1.2f), cell, 92 + (uint32_t)(to->n % 7), a->scalp || a->beard || a->own, up, NULL};
    for (size_t i = 0; i < to->n; i++) groom_near_put(&own, &l.near, AT(*to, i).at, (uint32_t)i);
    SIZED(m, *out, at->n);
    l.out = out->p;
    share(at->n, 256, a->threads, lock_some, &l);
    mem_close(&own);
}
typedef struct { const Growing *a; const GroomSeeds *own; const MayIds *sides; const Ids *of_small; const GroomRoots *little; const Floats *lens; const V3s *guides; GroomRoot *out; MayId *side; } Rooting;
static void side_some(void *of, size_t from, size_t to) {
    const Rooting *b = of;
    const Growing *a = b->a;
    for (size_t i = from; i < to; i++) {
        const GroomSeed *x = &AT(*b->own, i);
        MayId g = below(a, x);
        if (!g.is) {
            g = side_of(a, x->at);
            // Of what grows where one hangs in the face, less than half goes with it.
            if (g.is && g.v >= GROOM_WISP && !a->rows && luck_of(a->r->seed, (uint32_t)i, 66) > 0.45f) g.v %= GROOM_WISP;
        }
        b->side[i] = g;
    }
}
/// Of a maker's own: short fine wool, long hairs over it, and a few that go beyond.
static GroomRoot root_own(const Growing *a, const GroomSeed *x, GroomRoot o, uint32_t i) {
    const uint32_t seed = a->r->seed;
    const Tri t = AT(a->skin.tris, x->tri);
    const float usual = 2.f * a->s.wide * 1e-6f, wide_ = groom_own_at(&a->own->wide, &t, x->on, usual), kind = luck_of(seed, i, 70);
    o.under = kind < groom_own_at(&a->own->under, &t, x->on, 0.5f);
    o.loose = !o.under && luck_of(seed, i, 60) < groom_own_at(&a->own->fly, &t, x->on, a->s.fly);
    o.long_ = o.under ? 0.34f + 0.30f * luck_of(seed, i, 71) : o.loose ? 1.02f + 0.22f * luck_of(seed, i, 62) : 1.f - 0.32f * powf(luck_of(seed, i, 61), 1.6f);
    // No two are as thick: wool is some half of a long hair, and of those a few are the coarse ones that lead a coat.
    o.wide = wide_ / usual * (o.under ? 0.45f + 0.30f * luck_of(seed, i, 63) : 0.66f + 0.40f * luck_of(seed, i, 63) + 0.55f * powf(luck_of(seed, i, 73), 6.f));
    // What waves by a maker's own length has its loose hairs as fine as they are few, or each is a wire over the rest.
    if (o.loose && a->own->wave.n) { o.wide *= 0.62f; o.long_ = 0.70f + 0.42f * luck_of(seed, i, 62); }
    return o;
}
static void root_some(void *of, size_t from, size_t to) {
    const Rooting *b = of;
    const Growing *a = b->a;
    const RStyle *s = &a->s;
    const uint32_t seed = a->r->seed;
    const float cm = a->cm;
    const bool ropes = a->ropes, scalp = a->scalp, furry = a->coat && !a->coat->long_;
    // Cut at one line; with layers asked for its ends are at many.
    const bool blunt = s->cut < 50.f && s->layers < 0.2f;
    const bool drawn = scalp && (s->comb.is == COMB_KNOT || s->comb.is == COMB_BACK || a->rows || (!blunt && s->long_ > 12.f && !ropes));
    // Long hair that is cut has its guides end at the cut: `trim` layers it from there, and shortened here too a cut at the neck is one at the chin.
    const bool hewn = s->cut < 50.f && scalp && s->long_ > 12.f && !ropes;
    for (size_t at = from; at < to; at++) {
        const GroomSeed *x = &AT(*b->own, at);
        const uint32_t i = (uint32_t)at;
        const MayId g = AT(*b->sides, at);
        GroomRoot o;
        if (ropes && s->plait == 0.f) {
            // All of a rope goes by one guide.
            GroomFound one[5];
            uint32_t by = groom_near_few(&a->near, x->at, 1, NULL, NULL, 0, one) ? one[0].i : 0;
            uint16_t k = (uint16_t)by;
            o = (GroomRoot){.at = x->at, .by = {k, k, k}, .w = {1.f, 0.f, 0.f}, .lock = {by, by}};
        } else o = led(a, x->at, g, &x->up);
        if (!ropes) { uint32_t small = AT(*b->of_small, at); o.lock[0] = AT(*b->little, small).lock[0]; o.lock[1] = small; }
        if (a->own) { b->out[at] = root_own(a, x, o, i); continue; }
        // Beside the face few are, or they are a net over the cheek.
        float face = scalp && s->long_ > 12.f ? ease((head_l(&a->head, x->at).c[1] + 5.f) / 5.f) : 1.f;
        o.loose = luck_of(seed, i, 60) < s->fly * mix(0.2f, 1.f, face);
        // A lock is about as long as its hairs, and they thin out toward its point.
        float lock = ropes ? luck_of(seed, i, 61) : luck_of(seed, o.lock[1], 64);
        o.long_ = hewn ? 1.f : 1.f - s->layers * (0.55f * powf(lock, 1.4f) + 0.45f * powf(luck_of(seed, i, 61), 1.6f));
        if (!blunt && !ropes && !hewn) {
            o.long_ *= 1.f - 0.42f * s->spike * powf(luck_of(seed, i, 65), 1.3f);
            // Hairs of one long lock end one after another, or it is a brush that was chopped off.
            if (scalp && s->long_ > 12.f) o.long_ *= 1.f - 0.46f * powf(luck_of(seed, i, 72), 1.7f);
        }
        if (o.loose && !blunt) o.long_ *= 0.55f + 0.45f * luck_of(seed, i, 62);
        // Where a coat is long it is two: dense wool, each hair for itself and half as high, and the long hairs in tufts over it.
        if (furry && b->lens->n && luck_of(seed, i, 70) < 0.55f * ease((AT(*b->lens, o.by[0]) / cm - 2.4f) / 2.6f)) { o.long_ = o.long_ * (0.48f + 0.24f * luck_of(seed, i, 71)); o.loose = true; }
        // What is no longer than a lock is wide stands hair by hair: gathered, a cropped nape is spots of hair on bare skin.
        if (!a->coat && b->lens->n && !a->brow && !a->lash && luck_of(seed, i, 75) < ease((3.f - AT(*b->lens, o.by[0]) * o.long_ / cm) / 1.8f)) o.loose = true;
        // Under a beard stands another, short and close, or skin shines between its locks.
        if (a->beard && luck_of(seed, i, 73) < 0.34f) { o.long_ = o.long_ * (0.22f + 0.22f * luck_of(seed, i, 74)); o.loose = true; }
        // One that hangs in the face by itself ends in a few hairs, not in a brush.
        if (g.is && g.v >= GROOM_WISP && !a->rows) {
            o.long_ *= 1.f - 0.6f * luck_of(seed, i, 67);
            if (luck_of(seed, i, 70) < 0.7f) { o.long_ = (1.f + 2.f * luck_of(seed, i, 69)) / mostf(s->long_, 8.f); o.loose = true; }
        }
        // Thinner at the edge of where it grows, and of what is long some there is too short to go with the rest.
        float inner = furry ? 1.f : ease(x->much * 1.45f);
        o.wide = mostf(1.f + 0.22f * chance(seed, i, 63), 0.4f) * (0.55f + 0.45f * inner);
        // Where many stand close they are fine.
        if (a->coat) o.wide /= sqrtf(groom_coat_close(a->coat, x->at));
        if (drawn && luck_of(seed, i, 68) < 0.6f * (1.f - inner)) {
            o.long_ = (0.5f + (s->comb.is == COMB_PART ? 1.1f : 2.4f) * luck_of(seed, i, 69)) / mostf(s->long_, 8.f);
            o.loose = true;
            o.wide *= 0.75f;
        }
        // What grows before an ear, under its top, is too short to be drawn back over it: else it goes through its hollow.
        if (a->head.has_ears && (s->comb.is == COMB_KNOT || s->comb.is == COMB_BACK) && !a->r->float_) {
            V3 l = head_l(&a->head, x->at), lo = a->head.ears.lo, hi = a->head.ears.hi;
            if (l.c[2] < hi.c[2] + 0.3f && fabsf(l.c[0]) > lo.c[0] - 1.5f && l.c[1] >= lo.c[1] - 2.2f && l.c[1] < mix(lo.c[1], hi.c[1], 0.85f)) {
                // And no longer than there is room before it: what grows at its very top is down.
                float room = leastf(0.4f + 0.9f * luck_of(seed, i, 69), mostf(lo.c[1] - l.c[1] + 0.5f, 0.2f));
                float guide = groom_long(SPAN(*b->guides, o.by[0] * s->points, s->points), s->points) / cm;
                o.long_ = room / mostf(guide, 8.f);
                o.loose = true;
            }
        }
        b->out[at] = o;
    }
}

// ---- guides
typedef struct { const Growing *a; const GroomCombing *c; const V3s *lines; size_t n_lines; GroomGuide *g; GroomRoom *rooms; } Guiding;
enum { GUIDES = 8 };
/// Strands made of lines the recipe drew: the seeds near one go as it does, those between two as both.
static void drawn_guide(const Guiding *b, const GroomSeed *s, GroomPaper *on, GroomGuide *g) {
    const float reach = b->a->reach;
    Floats *w = &on->sum;
    SIZED(on->m, *w, b->n_lines);
    float sum = -0.f;
    for (size_t l = 0; l < b->n_lines; l++) { AT(*w, l) = sq(mostf(1.f - len(sub(AT(*b->lines, l * g->n), s->at)) / (1.3f * reach), 0.f)); sum += AT(*w, l); }
    if (sum <= 0.f) return;
    for (size_t k = 0; k < g->n; k++) {
        V3 at = {{0.f, 0.f, 0.f}};
        for (size_t l = 0; l < b->n_lines; l++) at = add(at, mul(add(s->at, sub(AT(*b->lines, l * g->n + k), AT(*b->lines, l * g->n))), AT(*w, l) / sum));
        g->at[k] = at;
    }
    g->group = 0;
    g->tie = g->row = 0.f;
    groom_stand(b->c, g, &on->room);
}
static void guide_some(void *of, size_t from, size_t to) {
    const Guiding *b = of;
    Mem own;
    mem_open(&own);
    GroomPaper on = {.m = &own, .room = ROOM_NONE};
    for (size_t i = from; i < to; i++) {
        const GroomSeed *s = &AT(b->a->seeds, i);
        GroomGuide *g = &b->g[i];
        if (b->a->own) groom_own_guide(b->a->own, b->c, s, AT(b->a->skin.tris, s->tri), (uint32_t)i, &on, g);
        else if (b->a->coat) groom_coat_guide(b->a->coat, b->c, s, (uint32_t)i, &on, g);
        else groom_guide(b->c, s, (uint32_t)i, &on, g);
        if (b->n_lines) drawn_guide(b, s, &on, g);
    }
    b->rooms[from / GUIDES] = on.room;
    mem_close(&own);
}

// ---- what it hangs on
/// The bones long hair goes by, from the head down, each with where it is.
static GroomBones bones_of(Mem *m, const Figure *f, const GroomHead *head, size_t j) {
    GroomBones out = {0};
    Pose g = rig_stands(m, f);
    if (j == NO_BONE) for (j = 0; j < f->joints.n && strcmp(moved_plain(m, AT(f->joints, j).name), "head");) j++;
    if (j == f->joints.n) return out;
    PUSH(m, out, ((GroomBone){(uint16_t)j, AT(g, j).t}));
    for (size_t p; (p = AT(f->joints, j).parent) != NO_BONE; j = p) {
        const char *name = moved_plain(m, AT(f->joints, p).name);
        if (out.n == 4 || AT(g, p).t.c[2] < head_p(head, v3(0.f, 0.f, -48.f)).c[2] || !strcmp(name, "pelvis") || !strcmp(name, "root")) break;
        PUSH(m, out, ((GroomBone){(uint16_t)p, AT(g, p).t}));
    }
    return out;
}
/// The same of each head of a body that has more than one, by how it went: there the bone most of its hair stands on, of those a head begins with.
LIST(GroomBones, GroomBonesList);
static GroomBonesList bones_all(Mem *m, const Growing *a) {
    GroomBonesList out = {0};
    const GroomMoved *moved = a->head.moved; const Figure *f = a->f;
    const Bvh near = moved ? bvh_new(m, mesh_tri3s(m, a->bare->mesh.at, a->bare->mesh.corners), a->threads) : (Bvh){0};
    for (uint32_t k = 0; k <= (moved ? moved->n : 0); k++) {
        size_t best = NO_BONE;
        if (moved && a->bare->skin.n) {
            Floats held = {0};
            SIZED(m, held, f->joints.n);
            FILL(held, 0.f);
            for (size_t i = 0; i < a->seeds.n; i++) {
                const GroomSeed *s = &AT(a->seeds, i);
                Near h;
                if (moved->which(moved->of, s->at) != k) continue;
                if (!bvh_nearest(&near, s->at, FLT_MAX, &h)) continue;
                const Hang *w = &AT(a->bare->skin, AT(a->bare->mesh.corners, h.tri * 3));
                for (int c = 0; c < HANGS; c++) if (w->c[c].by > 0.f && w->c[c].bone < held.n) AT(held, w->c[c].bone) += w->c[c].by;
            }
            float most_ = 0.f;
            for (size_t j = 0; j < held.n; j++) if (AT(held, j) > most_ && !strncmp(moved_plain(m, AT(f->joints, j).name), "head", 4)) { most_ = AT(held, j); best = j; }
        }
        PUSH(m, out, bones_of(m, f, &a->head, best));
    }
    return out;
}
/// What a place of long hair hangs on: the head, and further down more and more what is below it.
static Hang hung(V3 p, const GroomBones *bones) {
    Share w[4];
    if (bones->n < 4) { w[0] = (Share){AT(*bones, 0).bone, 1.f}; return rig_hang_on((Shares){w, 1, 1}, 4); }
    V3 at[4];
    float by[4];
    for (size_t k = 0; k < 4; k++) at[k] = AT(*bones, k).at;
    tress_hang(p, at, by);
    for (size_t k = 0; k < 4; k++) w[k] = (Share){AT(*bones, k).bone, by[k]};
    return rig_hang_on((Shares){w, 4, 4}, 4);
}
typedef struct { const Growing *a; const GroomBonesList *bones; Groom *g; } Hanging;
static void hang_some(void *of, size_t from, size_t to) {
    const Hanging *b = of;
    const Growing *a = b->a;
    const size_t n = b->g->n;
    for (size_t i = from; i < to; i++) {
        const GroomSeed *seed = &AT(a->seeds, i);
        const GroomMoved *moved = a->head.moved; const GroomBones *bones = &AT(*b->bones, moved ? moved->which(moved->of, seed->at) : 0);
        Share w = bones->n ? (Share){AT(*bones, 0).bone, 1.f} : (Share){0};
        Hang own = a->lash ? rig_hang_on((Shares){&w, bones->n ? 1 : 0, 1}, 4) : groom_skin_hang(&a->skin, seed);
        const V3 *at = SPAN(b->g->guides, i * n, n);
        Hang *to_ = SPAN(b->g->hang, i * n, n);
        for (size_t k = 0; k < n; k++) to_[k] = a->coat ? groom_coat_hang(a->coat, at[k], seed->at, &own) : a->scalp && bones->n ? hung(at[k], bones) : own;
    }
}

// ---- the face shapes it goes along with
typedef struct { const Bvh *near; const Figure *f; const V3 *at; bool *is; Tri *tri; V3 *w; } Shifting;
static void shift_some(void *of, size_t from, size_t to) {
    const Shifting *s = of;
    for (size_t i = from; i < to; i++) {
        Near h;
        if (!(s->is[i] = bvh_nearest(s->near, s->at[i], FLT_MAX, &h))) continue;
        const uint32_t *t = SPAN(s->f->mesh.corners, h.tri * 3, 3);
        V3 p[3];
        for (int k = 0; k < 3; k++) p[k] = AT(s->f->mesh.at, t[k]);
        V3 n = cross(sub(p[1], p[0]), sub(p[2], p[0]));
        float all = mostf(dot(n, n), 1e-24f);
        float u = withinf(dot(cross(sub(p[1], h.at), sub(p[2], h.at)), n) / all, 0.f, 1.f), v = withinf(dot(cross(sub(p[2], h.at), sub(p[0], h.at)), n) / all, 0.f, 1.f);
        s->tri[i] = (Tri){{t[0], t[1], t[2]}};
        s->w[i] = v3(u, v, mostf(1.f - u - v, 0.f));
    }
}
LIST(bool, Bools);
V3sList groom_shifts(Mem *m, const Figure *f, V3s at, unsigned threads) {
    V3sList out = {0};
    if (!f->morphs.n || !at.n) return out;
    Mem own;
    mem_open(&own);
    Bvh near = bvh_new(&own, mesh_tri3s(&own, f->mesh.at, f->mesh.corners), threads);
    Bools is = {0};
    Tris tri = {0};
    V3s w = {0}, far = {0};
    SIZED(&own, is, at.n);
    SIZED(&own, tri, at.n);
    SIZED(&own, w, at.n);
    SIZED(&own, far, f->mesh.at.n);
    share(at.n, 32, threads, shift_some, &(Shifting){&near, f, at.p, is.p, tri.p, w.p});
    for (size_t k = 0; k < f->morphs.n; k++) {
        const MoveList *moves = &AT(f->morphs, k).moves;
        V3s go = {0};
        FILL(far, v3(0.f, 0.f, 0.f));
        for (size_t i = 0; i < moves->n; i++) { const Move *x = &AT(*moves, i); if (x->v < far.n) AT(far, x->v) = x->by; }
        SIZED(m, go, at.n);
        for (size_t i = 0; i < at.n; i++) {
            V3 a = {{0.f, 0.f, 0.f}};
            if (AT(is, i)) for (int c = 0; c < 3; c++) a = add(a, mul(AT(far, AT(tri, i).v[c]), AT(w, i).c[c]));
            AT(go, i) = a;
        }
        PUSH(m, out, go);
    }
    mem_close(&own);
    return out;
}
static bool goes(V3 d) { return d.c[0] != 0.f || d.c[1] != 0.f || d.c[2] != 0.f; }
static void stir_add(Mem *m, const Growing *a, Groom *g, size_t shape, const V3s *go) {
    bool any = false;
    for (size_t i = 0; i < go->n && !any; i++) any = goes(AT(*go, i));
    if (!any) return;
    GroomShape s = {(uint32_t)shape, {0}};
    SIZED(m, s.by, go->n);
    for (size_t i = 0; i < go->n; i++) AT(s.by, i) = (GroomStir){AT(*go, i), a->lash && !a->coat ? rolled(a, i, AT(*go, i)) : v3(0.f, 0.f, 0.f)};
    PUSH(m, g->stir, s);
}
typedef struct { const V3s *at, *near; const Ids *own; uint32_t *on; } Beside;
static void beside_some(void *of, size_t from, size_t to) {
    const Beside *b = of;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(*b->at, i);
        float best = FLT_MAX;
        uint32_t on = 0;
        for (size_t k = 0; k < b->near->n; k++) { V3 q = sub(p, b->near->p[k]); float d = dot(q, q); if (d < best) { best = d; on = AT(*b->own, k); } }
        b->on[i] = on;
    }
}
static void stirred(Mem *m, const Growing *a, Groom *g, GroomRoom *room) {
    const Figure *f = a->f;
    Mem own;
    mem_open(&own);
    if (a->coat) {
        V3sList go = groom_shifts(&own, f, a->at, a->threads);
        for (size_t k = 0; k < go.n; k++) stir_add(m, a, g, k, &AT(go, k));
    } else if (!a->scalp && !a->r->on.is && f->morphs.n) {
        float low = head_p(&a->head, v3(0.f, 0.f, -14.f)).c[2];
        V3s near = {0}, far = {0}, go = {0};
        Ids nears = {0}, on = {0};
        for (size_t i = 0; i < f->mesh.at.n; i++) if (AT(f->mesh.at, i).c[2] > low) { PUSH(&own, near, AT(f->mesh.at, i)); PUSH(&own, nears, (uint32_t)i); }
        SIZED(&own, on, a->at.n);
        share(a->at.n, 8, a->threads, beside_some, &(Beside){&a->at, &near, &nears, on.p});
        for (size_t i = 0; i < a->at.n; i++) {
            V3 p = AT(a->at, i);
            float d = len(sub(p, AT(f->mesh.at, AT(on, i))));
            room_add(room, add(p, v3(-d, -d, -d)));
            room_add(room, add(p, v3(d, d, d)));
        }
        SIZED(&own, far, f->mesh.at.n);
        SIZED(&own, go, a->at.n);
        for (size_t k = 0; k < f->morphs.n; k++) {
            const MoveList *moves = &AT(f->morphs, k).moves;
            FILL(far, v3(0.f, 0.f, 0.f));
            for (size_t i = 0; i < moves->n; i++) { const Move *x = &AT(*moves, i); if (x->v < far.n) AT(far, x->v) = x->by; }
            for (size_t i = 0; i < go.n; i++) AT(go, i) = AT(far, AT(on, i));
            stir_add(m, a, g, k, &go);
        }
    }
    mem_close(&own);
}

// ---- cut
typedef struct { Groom *g; float z, rough, layered; } Trimming;
static void trim_one(void *of, uint32_t i, const V3 *p, size_t n) {
    const Trimming *t = of;
    GroomRoot *r = &AT(t->g->roots, i);
    const uint32_t seed = t->g->seed;
    float z = t->z + t->rough * chance(seed, i, 50) + t->layered * (0.6f * powf(luck_of(seed, r->lock[1], 51), 2.4f) + 0.4f * powf(luck_of(seed, i, 52), 2.4f));
    for (size_t k = 3; k < n; k++) {
        if (!(p[k].c[2] < z && p[k - 1].c[2] >= z)) continue;
        r->long_ *= ((float)k - withinf((z - p[k].c[2]) / mostf(p[k - 1].c[2] - p[k].c[2], 1e-6f), 0.f, 1.f)) / (float)(n - 1);
        return;
    }
}
/// Cut off at a height, each strand a little off it: how long each is says so from then on. `layered`: how far over it the highest of its locks
/// end; most end by it.
static void trim(Groom *g, float z, float rough, float layered, unsigned threads) {
    Mem own;
    mem_open(&own);
    GroomPosed p = groom_posed(&own, g, (Xfs){0}, (Floats){0}, groom_points(g), threads);
    groom_each(g, &p, threads, trim_one, &(Trimming){g, z, rough, layered});
    mem_close(&own);
}
typedef struct { Groom *g; const GroomLand *land; uint8_t *cut; } Hatted;
static void hat_one(void *of, uint32_t i, const V3 *p, size_t n) {
    const Hatted *h = of;
    h->cut[i] = 0;
    for (size_t k = 1; k < n; k++) {
        if (!groom_land_through(h->land, p[k - 1], p[k])) continue;
        GroomRoot *r = &AT(h->g->roots, i);
        r->long_ = mostf(leastf(r->long_, 1.f) * (((float)k - 1.f) / (float)(n - 1)) * 0.8f, 0.01f);
        h->cut[i] = 1;
        return;
    }
}
/// What would come out through a hat ends in it: it is pressed under there, and no one sees what becomes of it.
static void under_hat(Groom *g, const GroomLand *land, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t points = groom_points(g);
    Flags cut = {0};
    SIZED(&own, cut, g->roots.n);
    GroomPosed p = groom_posed(&own, g, (Xfs){0}, (Floats){0}, points, threads);
    // A shorter one waves otherwise and may come through elsewhere: it is looked at again.
    for (int t = 0; t < 5; t++) {
        groom_each(g, &p, threads, hat_one, &(Hatted){g, land, cut.p});
        bool any = false;
        for (size_t i = 0; i < cut.n && !any; i++) any = AT(cut, i);
        if (!any) break;
    }
    mem_close(&own);
}

// ---- all of it
/// The body, the head and where on them it grows. false: it cannot, and why.
static bool where_grows(Mem *m, Mem *own, Growing *a, const GroomWith *with, const HumanRecipe *human, GroomCoat *coat, const char **why) {
    const RGroomRecipe *r = a->r;
    const Figure *f = a->f, *bare = a->bare;
    if (with->own) {
        a->own = with->own;
        a->s = groom_own_style(a->own, r->style, r->strands.is ? r->strands.v : 0, &a->cm);
        if (!groom_own_stands(own, a->own, f, a->threads, &a->skin_of, why)) { *why = rig_words(m, "%s", *why); return false; }
        a->head = groom_head_none(v3(0.f, 0.f, 0.f), a->cm);
        SIZED(own, a->grown, a->own->at.n);
        for (size_t v = 0; v < a->grown.n; v++) AT(a->grown, v) = groom_own_much(a->own, v, a->s.long_ * a->cm);
        a->skin = groom_skin_new(own, &a->skin_of, &(GroomGrows){.of = a, .may = may_grow, .at = &a->grown}, a->threads);
        a->area = a->full = skin_area(&a->skin);
        if (a->area <= 0.) { *why = "nothing grows: `density` is 0 wherever `length` is not, or its triangles have no area"; return false; }
        return true;
    }
    int is = groom_coat_of(own, r, with->hide, f, coat, why);
    if (is < 0) { *why = rig_words(m, "%s", *why); return false; }        // out of what goes with this call
    if (is) a->coat = coat;
    const Words *names = f->named.n ? &f->named : &f->mats;
    a->slots = mesh_layer(&f->mesh, "named");
    if (!a->slots || a->slots->data.kind != OF_U32) a->slots = mesh_layer(&f->mesh, "mat");
    if (a->slots && a->slots->data.kind != OF_U32) a->slots = NULL;
    a->mat = mesh_layer(&bare->mesh, "mat");
    if (a->mat && a->mat->data.kind != OF_U32) a->mat = NULL;
    const bool none = human && !human_has(human, "head");
    if (none && !a->coat && !r->on.is && !r->lines.n) { *why = rig_words(m, "%s grows on a head, and this body is made without one", a->kind); return false; }
    if (a->coat) a->head = groom_head_none(v3(0.f, 0.f, 0.f), coat_cm(a->coat));
    else if (none || !groom_head_of(own, f, bare, human, with, &a->head, why)) {
        if (!r->on.is && !r->lines.n) { if (!none) *why = rig_words(m, "%s", *why); return false; }
        Box3 b;
        if (!mesh_box(&f->mesh, &b)) b = (Box3){{{0.f, 0.f, 0.f}}, {{1.f, 1.f, 1.f}}};
        a->head = groom_head_none(v3((b.lo.c[0] + b.hi.c[0]) / 2.f, (b.lo.c[1] + b.hi.c[1]) / 2.f, b.hi.c[2]), withinf((b.hi.c[2] - b.lo.c[2]) / 170.f, 1e-3f, 0.05f));
    }
    a->cm = a->head.size;
    a->s = groom_styled(r, a->cm);
    if (a->coat) a->s = groom_coat_style(a->coat, a->s);
    const RStyle *s = &a->s;
    a->scalp = groom_scalp(s);
    a->lash = s->comb.is == COMB_LASH;
    a->rows = s->comb.is == COMB_ROWS;
    a->beard = !strcmp(a->kind, "beard");
    a->ropes = s->rope > 0.f && s->comb.is != COMB_KNOT;
    a->reach = (float)r->reach;
    for (size_t i = 0; i < r->lines.n; i++) PUSH(own, a->first, AT(AT(r->lines, i), 0));
    // A brow is narrower than the faces under it are wide, and none of their corners may lie in it: they are taken from all round it, and what
    // grows is asked at each root.
    a->brow = s->comb.is == COMB_BROW && a->head.has_face && !r->on.is && !r->lines.n && !a->coat;
    const Figure *from = bare;
    if (!a->coat && r->on.is) {
        size_t k = 0;
        while (k < names->n && !recipe_is(r->on.v, AT(*names, k))) k++;
        if (k == names->n) {
            const char *all = "";
            for (size_t i = 0; i < names->n; i++) all = i ? rig_words(own, "%s, %s", all, AT(*names, i)) : AT(*names, 0);
            *why = rig_words(m, "on=%s: it has no such material; it has %s", rig_quoted(own, rig_words(own, "%.*s", (int)r->on.v.n, r->on.v.p)), all);
            return false;
        }
        a->on = (uint32_t)k;
        from = f;
    } else {
        for (size_t i = 0; i < bare->mats.n; i++) {
            const char *mat = AT(bare->mats, i);
            bool may = a->coat ? !strcmp(mat, "Skin") || !strcmp(mat, "Head") : !groom_hairy(mat);
            PUSH(own, a->may, may);
        }
        if (!a->coat && !a->scalp && !a->lash && !a->head.has_face && !r->lines.n) { *why = rig_words(m, "%s grows on the face human() makes; elsewhere draw it: lines=[[..]]", a->kind); return false; }
    }
    GroomGrows how = {a, may_grow, much_grows, NULL};
    a->skin = groom_skin_new(own, from, &how, a->threads);
    double grows = skin_area(&a->skin);
    if (grows <= 0. && !a->lash) { *why = rig_words(m, "no %s grows there: %s", a->kind, r->places.n ? "where= leaves none of the head" : "nothing of its skin is where it would"); return false; }
    a->full = a->scalp ? 0.062 * sqd((double)a->cm / 0.01) : grows / (double)a->head.many;
    // Lashes stand in four lines, not on a piece of skin: about so much is round them.
    a->area = a->lash ? 1.5 * sqd((double)a->cm) : grows;
    return true;
}
/// Its guides' places, and what the guides are: into the groom's own lists.
static bool guided(Mem *m, Mem *own, Growing *a, Groom *g, GroomLand *land, GroomCombing *combing, GroomRoom *room, const char **why) {
    const RGroomRecipe *r = a->r;
    const RStyle *s = &a->s;
    const size_t n = g->n;
    GroomSeeds seeds = {0};
    if (a->lash) { if (!lashes(own, a, &seeds, why)) return false; }
    else seeds = groom_skin_spread(own, &a->skin, s->apart * a->cm, r->seed + 1);
    if (a->brow) {
        GroomSeeds on = {0};
        for (size_t i = 0; i < seeds.n; i++) if (groom_head_grows(&a->head, a->kind, AT(seeds, i).at) > 0.f) PUSH(own, on, AT(seeds, i));
        if (on.n > 8) seeds = on;
    }
    if (!a->lash && seeds.n > 60000) { *why = rig_words(m, "%zu guides: this is too large a skin for fur so short; on= a smaller part of it, or long= more", seeds.n); return false; }
    if (a->rows) {
        Keyeds keys = {0}, spare = {0};
        GroomSeeds sorted = {0};
        for (size_t i = 0; i < seeds.n; i++) PUSH(own, keys, ((Keyed){(uint32_t)rank(head_l(&a->head, AT(seeds, i).at).c[1]) ^ 0x80000000u, (uint32_t)i}));
        sort_keyed(own, &keys, &spare, 1);
        SIZED(own, sorted, seeds.n);
        for (size_t i = 0; i < seeds.n; i++) AT(sorted, i) = AT(seeds, AT(keys, i).v);
        seeds = sorted;
    }
    a->seeds = seeds;
    V3s on = {0}, out = {0};
    if (a->scalp) for (size_t i = 0; i < seeds.n; i += most_of(seeds.n / 300, 1)) { PUSH(own, on, AT(seeds, i).at); PUSH(own, out, AT(seeds, i).up); }
    *land = groom_land_new(own, a->f, a->bare, on, out, a->cm, room, a->threads);
    *combing = groom_combing_new(own, r, s, &a->head, land, room);
    a->combing = combing;
    SIZED(m, g->guides, seeds.n * n);
    SIZED(m, g->ground, seeds.n * n);
    SIZED(m, g->roof, seeds.n * n);
    GroomGuides guides = {0};
    SIZED(own, guides, seeds.n);
    for (size_t i = 0; i < seeds.n; i++) AT(guides, i) = (GroomGuide){.at = SPAN(g->guides, i * n, n), .ground = SPAN(g->ground, i * n, n), .roof = SPAN(g->roof, i * n, n), .n = n};
    V3s lines = {0};
    Floats sum = {0};
    SIZED(own, lines, r->lines.n * n);
    for (size_t l = 0; l < r->lines.n; l++) groom_even(own, &sum, AT(r->lines, l).p, AT(r->lines, l).n, SPAN(lines, l * n, n), n);
    struct { GroomRoom *p; size_t n, cap; } rooms = {0};
    SIZED(own, rooms, seeds.n / GUIDES + 1);
    FILL(rooms, ROOM_NONE);
    share(seeds.n, GUIDES, a->threads, guide_some, &(Guiding){a, combing, &lines, r->lines.n, guides.p, rooms.p});
    for (size_t i = 0; i < rooms.n; i++) room_join(room, &AT(rooms, i));
    // Which each is of, and how long.
    SIZED(m, g->tie, seeds.n);
    SIZED(m, g->side, seeds.n);
    SIZED(own, a->at, seeds.n);
    a->near = near_new(s->apart * a->cm * 1.6f);
    for (size_t i = 0; i < seeds.n; i++) {
        const GroomGuide *x = &AT(guides, i);
        MayId k = below(a, &AT(seeds, i));
        AT(g->tie, i) = v3(x->tie, x->row, groom_long(x->at, n));
        AT(g->side, i) = k.is ? k.v : x->group;
        AT(a->at, i) = AT(seeds, i).at;
        groom_near_put(own, &a->near, AT(a->at, i), (uint32_t)i);
    }
    a->groups = g->side;
    if (a->own) {
        SIZED(m, g->own, seeds.n);
        for (size_t i = 0; i < seeds.n; i++) {
            const GroomSeed *x = &AT(seeds, i);
            const Tri t = AT(a->skin.tris, x->tri);
            AT(g->own, i) = v3(groom_own_at(&a->own->clump, &t, x->on, 0.5f), groom_own_at(&a->own->curl, &t, x->on, 0.f), groom_own_at(&a->own->stiff, &t, x->on, 0.5f));
            if (a->own->wave.n) PUSH(m, g->waves, groom_own_at(&a->own->wave, &t, x->on, 0.03f));
        }
    }
    if (!seeds.n) { *why = rig_words(m, "no room for %s there", a->kind); return false; }
    return true;
}
/// Long hair of a maker's own falls into parts: middles no nearer each other than their parts are wide, and each hair is of the one nearest to it.
static void parted(Mem *m, const Growing *a, const GroomSeeds *seeds, const Keyeds *order, Groom *g) {
    const size_t n = g->roots.n;
    const uint32_t seed = a->r->seed;
    Mem own;
    mem_open(&own);
    Floats wide_ = {0};
    Keyeds luck = {0}, spare = {0};
    double sum = 0.;
    SIZED(&own, wide_, n);
    for (size_t i = 0; i < n; i++) {
        const GroomSeed *x = &AT(*seeds, AT(*order, i).v);
        const Tri t = AT(a->skin.tris, x->tri);
        AT(wide_, i) = groom_own_lock(a->own, &t, x->on);
        // Narrower than a few hairs they are none.
        if (AT(wide_, i) < 1e-3f) continue;
        sum += (double)AT(wide_, i);
        PUSH(&own, luck, (Keyed){place((double)(luck_of(seed, (uint32_t)i, 130) * 16777216.f)), (uint32_t)i});
    }
    if (luck.n) {
        sort_keyed(&own, &luck, &spare, a->threads);
        GroomNear near = near_new((float)(sum / (double)luck.n));
        for (size_t k = 0; k < luck.n; k++) {
            const uint32_t i = AT(luck, k).v;
            const V3 at = AT(g->roots, i).at;
            if (groom_near_any(&near, at, 0.75f * AT(wide_, i))) continue;
            GroomRoot x = AT(g->roots, i);
            x.wide = AT(wide_, i);
            x.long_ = 1.f;
            groom_near_put(&own, &near, at, (uint32_t)g->parts.n);
            PUSH(m, g->parts, x);
        }
        for (size_t k = 0; k < luck.n; k++) {
            GroomRoot *r = &AT(g->roots, AT(luck, k).v);
            GroomFound few[3];
            float best = FLT_MAX;
            // Some take more of what lies between them than others.
            for (size_t j = 0, some = groom_near_few(&near, r->at, 3, NULL, NULL, 0, few); j < some; j++) {
                const float far = len(sub(AT(g->parts, few[j].i).at, r->at)) * (0.75f + 0.5f * luck_of(seed, few[j].i, 131));
                if (far < best) { best = far; r->part = few[j].i + 1; }
            }
            if (best > 1.5f * AT(wide_, AT(luck, k).v)) r->part = 0;
        }
    }
    mem_close(&own);
}
/// The strands' roots, and the locks they are of.
static void rooted(Mem *m, const Growing *a, Groom *g, size_t many) {
    const RStyle *s = &a->s;
    Mem own;
    mem_open(&own);
    GroomSeeds seeds = {0};
    if (a->lash) fan(&own, &a->seeds, many, a->r->seed, &seeds);
    else strewn(&own, a, many, 2, &seeds);
    GroomRoots *big = &g->locks[0], *little = &g->locks[1];
    if (!a->ropes) {
        double share_ = a->scalp ? least(a->area / a->full, 1.3) : 1.;
        size_t large = s->locks.c[0] ? most_of(place((double)(float)s->locks.c[0] * share_), 1) : between(place(a->area / sqd((double)(s->long_ * 0.45f * a->cm))), 4, 60000);
        centres(m, a, large, 3, big);
        centres(m, a, fewest(large * most_of(s->locks.c[1], 1), 150000), 4, little);
        if (!a->lash && !a->rows) for (size_t i = 0; i < a->at.n; i++) {
            uint32_t side = AT(a->groups, i);
            if (side < GROOM_WISP) continue;
            GroomRoot x = led(a, AT(a->at, i), (MayId){true, side}, NULL);
            PUSH(m, *big, x);
            PUSH(m, *little, x);
        }
        for (size_t i = 0; i < big->n; i++) AT(*big, i).lock[0] = AT(*big, i).lock[1] = (uint32_t)i;
    }
    V3s at = {0}, up = {0};
    MayIds side = {0};
    Ids of_big = {0}, of_small = {0};
    if (!a->ropes) {
        SIZED(&own, at, little->n);
        SIZED(&own, side, little->n);
        for (size_t i = 0; i < little->n; i++) { AT(at, i) = AT(*little, i).at; AT(side, i) = (MayId){true, AT(a->groups, AT(*little, i).by[0])}; }
        if (a->own) for (size_t i = 0; i < little->n; i++) PUSH(&own, up, AT(a->seeds, AT(*little, i).by[0]).up);
        nearest_lock(&own, a, big, &at, &side, a->own ? &up : NULL, &of_big);
        for (size_t i = 0; i < little->n; i++) { AT(*little, i).lock[0] = AT(of_big, i); AT(*little, i).lock[1] = (uint32_t)i; }
    }
    SIZED(&own, side, seeds.n);
    GroomRoots roots = {0};
    SIZED(&own, roots, seeds.n);
    Floats lens = {0};
    if (!a->ropes) for (size_t i = 0; i < g->tie.n; i++) PUSH(&own, lens, AT(g->tie, i).c[2]);
    Rooting b = {a, &seeds, &side, &of_small, little, &lens, &g->guides, roots.p, side.p};
    share(seeds.n, 256, a->threads, side_some, &b);
    if (!a->ropes) {
        SIZED(&own, at, seeds.n);
        for (size_t i = 0; i < seeds.n; i++) AT(at, i) = AT(seeds, i).at;
        up.n = 0;
        if (a->own) for (size_t i = 0; i < seeds.n; i++) PUSH(&own, up, AT(seeds, i).up);
        nearest_lock(&own, a, little, &at, &side, a->own ? &up : NULL, &of_small);
    }
    share(seeds.n, 256, a->threads, root_some, &b);
    // In the order of its locks, so that what is near is near in memory too.
    Keyeds order = {0}, spare = {0};
    SIZED(&own, order, roots.n);
    for (size_t i = 0; i < roots.n; i++) AT(order, i) = (Keyed){(uint64_t)AT(roots, i).lock[0] << 32 | AT(roots, i).lock[1], (uint32_t)i};
    sort_keyed(&own, &order, &spare, a->threads);
    SIZED(m, g->roots, roots.n);
    for (size_t i = 0; i < roots.n; i++) AT(g->roots, i) = AT(roots, AT(order, i).v);
    if (a->own) for (int end = 0; end < 2; end++) {
        const V3s *of = end ? &a->own->tip : &a->own->root;
        V3s to = {0};
        if (!of->n) continue;
        SIZED(m, to, roots.n);
        for (size_t i = 0; i < roots.n; i++) { const GroomSeed *x = &AT(seeds, AT(order, i).v); const Tri t = AT(a->skin.tris, x->tri); AT(to, i) = groom_own_way(of, &t, x->on); }
        if (end) g->tips = to; else groom_painted(g, to);
    }
    if (a->own) parted(m, a, &seeds, &order, g);
    mem_close(&own);
}
/// The share of each guide's length from which on it hangs free of the head.
static void freed(Mem *m, const Growing *a, Groom *g) {
    const RStyle *s = &a->s;
    const size_t n = g->n;
    SIZED(m, g->free, a->at.n);
    FILL(g->free, 1.f);
    if (!g->swings) return;
    const float far = sq(1.16f + 0.07f * s->high);
    for (size_t i = 0; i < a->at.n; i++) {
        const V3 *at = SPAN(g->guides, i * n, n);
        size_t k = n;
        while (k--) {
            V3 l = head_l(&a->head, at[k]);
            if (l.c[2] > -3.5f && sq(l.c[0] / 7.4f) + sq(l.c[1] / 9.7f) + sq(l.c[2] / 11.8f) < far) break;
        }
        if (k > n) k = 0;
        float tie = AT(g->tie, i).c[0];
        AT(g->free, i) = leastf(mostf((float)k / (float)(n - 1), tie < 1.f ? tie : 0.f), 1.f);
    }
}
/// Lines that are the hairs themselves: each goes by itself, just as it was drawn.
static bool lined(Mem *m, Mem *own, const RGroomRecipe *r, const Figure *f, const GroomWith *with, Groom **out, const char **why) {
    const GroomOwn *o = with->own;
    const size_t n = o->points, many = o->lines.n / n;
    Figure stands;
    if (many > 60000) { *why = rig_words(m, "%zu `lines`: 60000 at most in a recipe; m.strands(lines=) of Python takes a million", many); return false; }
    if (!groom_own_stands(own, o, f, with->threads, &stands, why)) { *why = rig_words(m, "%s", *why); return false; }
    struct { Groom *p; size_t n, cap; } one = {0};
    PUSH(m, one, ((Groom){.kind = rig_words(m, "%.*s", (int)r->kind.n, r->kind.p), .mat = rig_words(m, "%.*s", (int)r->mat.n, r->mat.p), .style = r->style, .look = r->look, .seed = r->seed, .n = n, .tris = r->tris}));
    Groom *g = one.p;
    double sum = 0.;
    for (size_t i = 0; i < many; i++) sum += (double)groom_long(SPAN(o->lines, i * n, n), n);
    if (!(sum > 0.)) { *why = "its lines have no length"; return false; }
    RStyle *s = &g->style;
    // Two of its centimetres long: each is by itself, and nothing makes it stray.
    g->lone = true;
    g->cm = (float)(sum / (double)many) / 2.f;
    s->comb = (RComb){.is = COMB_DOWN};
    s->long_ = 2.f; s->points = (uint32_t)n; s->wide = 1.f; s->cut = 99.f; s->strands = (uint32_t)many;
    s->wave = s->curl = s->clump = (V2){{0.f, 5.f}};
    s->clump.c[1] = 0.f;
    s->loose = s->frizz = s->stray = s->fly = s->layers = s->spike = 0.f;
    SIZED(m, g->guides, o->lines.n);
    copy(g->guides.p, o->lines.p, o->lines.n * sizeof *o->lines.p);
    SIZED(m, g->ground, o->lines.n);
    SIZED(m, g->roof, o->lines.n);
    SIZED(m, g->hang, o->lines.n);
    FILL(g->roof, FLT_MAX);
    for (size_t i = 0; i < many; i++) {
        const V3 *at = SPAN(o->lines, i * n, n), along = unit(sub(at[1], at[0])), up = unit(cross(along, fabsf(along.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
        for (size_t k = 0; k < n; k++) { AT(g->ground, i * n + k) = (V4){{up.c[0], up.c[1], up.c[2], 1.f}}; AT(g->hang, i * n + k) = AT(stands.skin, i); }
        const uint16_t by = (uint16_t)i;
        const GroomRoot x = {.at = at[0], .by = {by, by, by}, .w = {1.f, 0.f, 0.f}, .lock = {(uint32_t)i, (uint32_t)i}, .long_ = 1.f, .wide = o->wide.n ? AT(o->wide, i) * 0.5e6f : 40.f};
        PUSH(m, g->roots, x);
        PUSH(m, g->locks[0], x);
        PUSH(m, g->locks[1], x);
        PUSH(m, g->tie, v3(1.f, 0.f, groom_long(at, n)));
        PUSH(m, g->side, 0);
        PUSH(m, g->free, 1.f);
    }
    if (o->root.n) { V3s to = {0}; SIZED(m, to, many); copy(to.p, o->root.p, many * sizeof *to.p); groom_painted(g, to); }
    if (o->tip.n) { SIZED(m, g->tips, many); copy(g->tips.p, o->tip.p, many * sizeof *o->tip.p); }
    *out = g;
    return true;
}
bool groom_grow(Mem *m, const RGroomRecipe *r, const Figure *f, const Figure *bare, const HumanRecipe *human, const GroomWith *with, Groom **out, const char **why) {
    Mem own;
    mem_open(&own);
    *why = NULL;
    Growing a = {.r = r, .kind = rig_words(m, "%.*s", (int)r->kind.n, r->kind.p), .f = f, .bare = bare, .jaw = NO_BONE, .threads = with->threads};
    GroomCoat coat;
    GroomLand land;
    GroomCombing combing;
    GroomRoom room = ROOM_NONE;
    if (with->own && with->own->locks) { *why = "it has `locks`: a maker's own mesh takes them, m.strands(\"fur\", locks=..) of relay_art.py, and no groom() of a recipe"; mem_close(&own); return false; }
    if (with->own && with->own->points) { const bool good = lined(m, &own, r, f, with, out, why); mem_close(&own); return good; }
    bool good = where_grows(m, &own, &a, with, human, &coat, why);
    const RStyle *s = &a.s;
    double many = 0.;
    if (good) {
        if (s->strands && a.lash) many = (double)s->strands;
        else if (a.own) many = (double)s->strands * (double)a.head.many;
        else if (s->strands) many = (double)s->strands * least(a.area / a.full, 1.3 * (double)a.head.many) * (s->comb.is == COMB_BROW ? (0.30 + 0.46 * (double)a.head.brows) * (double)a.head.full : 1.);
        else many = a.area * 1e4 * 95. / ((double)s->wide / 40.);
        if (many > (double)(a.own ? GROOM_OWN_MOST : GROOM_MOST)) {
            // What to say in place of what was said. Of a coat, thick= makes half as many of a quarter: the rest is in how wide each is. And under
            // a tenth they grow no wider, so that its strands are as many as at that.
            RGroomRecipe u;
            const bool known = groom_usual(m, a.kind, &u), coated = !s->strands;
            const double said = !known ? 1. : coated ? (double)sq(u.style.wide / s->wide) : (double)s->strands / (double)(u.style.strands ? u.style.strands : 1), less = (double)GROOM_MOST / many * 0.95;
            const double thick = said * (coated ? less * less : less);
            if (coated && thick < 0.09) *why = rig_words(m, "%.0f strands is more than a figure is given (%d), and it is too large to have it all over: thick=.1 and on= a part of %.1f m2 at most", many, GROOM_MOST, (double)GROOM_MOST / (many / a.area * sqrt(0.1 / said)) * 0.95);
            else *why = rig_words(m, "%.0f strands is more than a figure is given (%d): thick=%.2f, or on= a smaller part of it", many, GROOM_MOST, thick);
            good = false;
        }
    }
    if (good && a.coat) for (size_t j = 0; j < f->joints.n && a.jaw == NO_BONE; j++) if (!strcmp(moved_plain(&own, AT(f->joints, j).name), "jaw")) a.jaw = j;
    struct { Groom *p; size_t n, cap; } one = {0};
    PUSH(m, one, ((Groom){.kind = a.kind, .mat = rig_words(m, "%.*s", (int)r->mat.n, r->mat.p), .style = a.s, .look = r->look, .seed = r->seed, .cm = a.cm, .n = a.s.points, .tris = r->tris,
        .wind = v3((float)r->wind.c[0], (float)r->wind.c[1], (float)r->wind.c[2]), .float_ = r->float_, .varied = a.coat || a.own}));
    Groom *g = one.p;
    if (good && !guided(m, &own, &a, g, &land, &combing, &room, why)) good = false;
    if (good) {
        rooted(m, &a, g, place(many));
        const GroomBonesList bones = bones_all(&own, &a);
        SIZED(m, g->hang, g->guides.n);
        share(a.at.n, 32, a.threads, hang_some, &(Hanging){&a, &bones, g});
        stirred(m, &a, g, &room);
        if (r->swing && a.scalp && !r->on.is && AT(bones, 0).n && s->lift < 0.9f && s->comb.is != COMB_UP && !(s->comb.is == COMB_KNOT && s->comb.knot == KNOT_BUN)) { g->swings = true; g->swing = *r->swing; }
        freed(m, &a, g);
        if ((a.scalp && !r->on.is) || a.own) g->cap = groom_skin_cap(m, &a.skin, &a.head);
        if (!room.lies) {
            float more = (GROOM_FAR + 0.5f) * a.cm;
            g->has_room = true;
            for (int k = 0; k < 3; k++) { g->room.lo.c[k] = room.lo.c[k] - more; g->room.hi.c[k] = room.hi.c[k] + more; }
        }
        if (s->cut < 50.f) trim(g, head_p(&a.head, v3(0.f, 0.f, s->cut)).c[2], 0.10f * a.cm, s->layers < 0.2f ? 0.f : 18.f * s->layers * a.cm, a.threads);
        if (land.has_hat) under_hat(g, &land, a.threads);
        *out = g;
    }
    mem_close(&own);
    return good;
}

/// Where `name` stands among those of a file, by `of`.
static uint32_t stands_at(const Figure *f, const char *name, bool shape) {
    size_t n = shape ? f->morphs.n : f->joints.n;
    for (size_t i = 0; i < n; i++) if (!strcmp(shape ? AT(f->morphs, i).name : AT(f->joints, i).name, name)) return (uint32_t)i;
    return UINT32_MAX;
}
Grooms groom_kept(Mem *m, const Figure *f, const Figure *was, Grooms grooms) {
    Mem own;
    mem_open(&own);
    Ids bone = {0}, shape = {0};
    bool same = true;
    for (size_t i = 0; i < was->joints.n; i++) { uint32_t k = stands_at(f, AT(was->joints, i).name, false); same &= k == i; PUSH(&own, bone, k); }
    for (size_t i = 0; i < was->morphs.n; i++) { uint32_t k = stands_at(f, AT(was->morphs, i).name, true); same &= k == i; PUSH(&own, shape, k); }
    Grooms out = {0};
    for (size_t i = 0; i < grooms.n && !same; i++) {
        struct { Groom *p; size_t n, cap; } one = {0};
        PUSH(m, one, *AT(grooms, i));
        Groom *g = one.p;
        const Groom *old = AT(grooms, i);
        g->hang = (Hangs){0};
        SIZED(m, g->hang, old->hang.n);
        for (size_t k = 0; k < old->hang.n; k++) {
            Hang h = AT(old->hang, k);
            for (int c = 0; c < HANGS; c++) if (h.c[c].by > 0.f) { uint32_t to = AT(bone, h.c[c].bone); h.c[c].bone = to == UINT32_MAX ? 0 : (uint16_t)to; }
            AT(g->hang, k) = h;
        }
        g->stir = (GroomShapes){0};
        for (size_t k = 0; k < old->stir.n; k++) {
            GroomShape s = AT(old->stir, k);
            s.shape = AT(shape, s.shape);
            if (s.shape != UINT32_MAX) PUSH(m, g->stir, s);
        }
        PUSH(m, out, g);
    }
    mem_close(&own);
    return same ? grooms : out;
}
