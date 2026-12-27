// The light in the air of a picture, worked out once before it is drawn. The C of src/render/volume.rs, second half.
#include "render/volume_in.h"

// ---- places
static V3 room_place(const AirRoom *r, size_t i) {
    size_t q[3] = {i % r->n[0], i / r->n[0] % r->n[1], i / (r->n[0] * r->n[1])};
    V3 p;
    for (int k = 0; k < 3; k++) p.c[k] = r->lo.c[k] + ((float)q[k] + 0.5f) / r->per.c[k];
    return p;
}
typedef struct { AirRoom *r; const Cell4 *old; size_t by, n; } Beside;
static void spread_some(void *of, size_t from, size_t to) {
    const Beside *b = of;
    const size_t *n = b->r->n, step[3] = {1, n[0], n[0] * n[1]};
    const Cell4 *old = b->old;
    for (size_t i = from; i < to; i++) {
        if (!(old[i].c[3] <= 0.f)) continue;
        float s[4] = {0.f};
        size_t q[3] = {i % n[0], i / n[0] % n[1], i / step[2]};
        for (int a = 0; a < 3; a++) {
            if (q[a] > 0 && old[i - step[a]].c[3] > 0.f) for (int k = 0; k < 4; k++) s[k] += old[i - step[a]].c[k];
            if (q[a] + 1 < n[a] && old[i + step[a]].c[3] > 0.f) for (int k = 0; k < 4; k++) s[k] += old[i + step[a]].c[k];
        }
        if (s[3] > 0.f) for (int k = 0; k < 4; k++) b->r->v.p[i].c[k] = s[k] / s[3];
    }
}
static void even_some(void *of, size_t from, size_t to) {
    const Beside *b = of;
    const Cell4 *old = b->old;
    for (size_t i = from; i < to; i++) {
        size_t q = i / b->by % b->n, lo = q > 0 ? i - b->by : i, hi = q + 1 < b->n ? i + b->by : i;
        for (int k = 0; k < 4; k++) b->r->v.p[i].c[k] = old[i].c[k] * 0.5f + (old[lo].c[k] + old[hi].c[k]) * 0.25f;
    }
}
/// Places where nothing hangs have no light (their fourth is 0): they take it from those beside them, or the edges of a cloud would be dark.
/// Then each with those beside it: what luck there was in it goes.
static void settled(AirRoom *r, unsigned threads) {
    Mem own;
    mem_open(&own);
    Cell4s old = {0};
    SIZED(&own, old, r->v.n);
    Beside b = {.r = r, .old = old.p};
    for (int i = 0; i < 2; i++) {
        copy(old.p, r->v.p, r->v.n * sizeof(Cell4));
        share(r->v.n, 4096, threads, spread_some, &b);
    }
    b.by = 1;
    for (int a = 0; a < 3; a++) {
        copy(old.p, r->v.p, r->v.n * sizeof(Cell4));
        b.n = r->n[a];
        share(r->v.n, 4096, threads, even_some, &b);
        b.by *= r->n[a];
    }
    mem_close(&own);
}

// ---- the light of the lamps at a place
/// How much light goes on from one way to another, the cosine between them given (Henyey and Greenstein), with a fifth of it all ways alike.
static float goes_on(float g, float cos) {
    float d = mostf(1.f + g * g - 2.f * g * cos, 1e-4f);
    return (0.8f * (1.f - g * g) / (d * sqrtf(d)) + 0.2f) / (4.f * PI_F);
}
/// The light of all lamps that gets to `p` in the air: with `to`, as much of it as goes on that way (`g` of it ahead); without, all of it over
/// all ways.
static V3 floating(const RenderScene *s, V3 p, const V3 *to, float g, uint32_t seed, uint32_t many) {
    Odds odds;
    light_odds(&s->lights, p, NULL, &odds);
    V3 sum = {{0.f, 0.f, 0.f}};
    const float all = 1.f / (4.f * PI_F);
    for (uint32_t i = 0; i < many; i++) {
        Sampler r = sampler(seed, 0x61697221, 7, i);
        if (scene_moves(s)) r = sampler_timed(r);
        V2 u = draw_two(&r);
        // Lamps are taken in turn, each as often as it is worth.
        float pick = ((float)i + draw_one(&r)) / (float)many;
        LampFound f;
        if (!trace_aim(s, p, &odds, leastf(pick, 0.999999f), u, r.when, &f)) continue;
        float far = f.aim.far == FLT_MAX ? FLT_MAX : f.aim.far * 0.9998f, k = to ? goes_on(g, -dot(f.aim.way, *to)) : all, share_ = 1.f;
        bool glass;
        V3 open = trace_open(s, p, f.aim.way, far, false, r.when, &glass);
        // What the world gives a path finds as well: each has its share.
        if (f.aim.deep > 0.f) {
            // Within a fire, what is next to a place would be all it got, now and then.
            float near = 0.3f * f.aim.deep;
            share_ = f.aim.far * f.aim.far / (f.aim.far * f.aim.far + near * near);
        } else if (!to && !f.aim.sole) share_ = f.aim.pdf * f.aim.pdf / (f.aim.pdf * f.aim.pdf + all * all);
        for (int c = 0; c < 3; c++) sum.c[c] += f.aim.glow.c[c] * open.c[c] * k * share_ / f.aim.pdf;
    }
    return mul(sum, 1.f / (float)many);
}
V3 volume_float(const void *scene, V3 p, V3 to, float g, uint32_t seed, uint32_t many) { return floating(scene, p, &to, g, seed, many); }

// ---- what each place sees all round it
typedef struct { V3 d; float far; V3 light; } Ray;
LIST(Ray, Rays);
/// Of a room: the lamps' light at each place, and `rays` ways out of it, for those places that have any (`has`).
typedef struct { Cell4s v; Rays rays; Flags has; } Solved;
typedef struct { const Air *a; const RenderScene *s; const Rules *rules; const AirRoom *room; const AirHung *h; Solved *out; uint32_t seed, id, many; size_t rays; } Solve;
static bool some_of(const Solve *w, V3 p) {
    if (!w->h) return haze_even(&w->a->haze, p) > 0.f;
    // A place of the coarse net is worth something when any of its smoke is near.
    V3 half, q;
    for (int k = 0; k < 3; k++) half.c[k] = 0.75f / w->room->per.c[k];
    for (int i = 0; i < 27; i++) {
        int at[3] = {i % 3, i / 3 % 3, i / 9};
        for (int k = 0; k < 3; k++) q.c[k] = p.c[k] + ((float)at[k] - 1.f) * half.c[k];
        if (hung_softly(w->h, q) > 1e-3f) return true;
    }
    return false;
}
static void solve_some(void *of, size_t from, size_t to) {
    const Solve *w = of;
    for (size_t i = from; i < to; i++) {
        V3 p = room_place(w->room, i);
        if (!some_of(w, p)) continue;
        uint32_t s = strewn(w->seed ^ strewn((uint32_t)i ^ w->id));
        V3 l = floating(w->s, p, NULL, 0.f, s, w->many);
        Odds odds;
        light_odds(&w->s->lights, p, NULL, &odds);
        size_t backs = 0;
        Ray *rays = SPAN(w->out->rays, i * w->rays, w->rays);
        for (size_t k = 0; k < w->rays; k++) {
            Sampler r = sampler(s, 11, 3, (uint32_t)k);
            if (scene_moves(w->s)) r = sampler_timed(r);
            Ray *y = &rays[k];
            bool front;
            y->d = sample_ball(draw_two(&r));
            y->far = trace_around(w->s, p, y->d, &odds, w->rules, &r, &y->light, &front);
            backs += !front;
        }
        // One within something solid is dark, and would darken the air beside it.
        if (backs * 4 > w->rays * 3) continue;
        AT(w->out->v, i) = (Cell4){{l.c[0], l.c[1], l.c[2], 1.f}};
        AT(w->out->has, i) = 1;
    }
}
typedef struct { const Air *a; const AirRoom *room; const Solved *of; Cell4s *to; size_t rays; } Gather;
static void gather_some(void *of, size_t from, size_t to) {
    const Gather *w = of;
    float k = 1.f / (float)w->rays;
    for (size_t i = from; i < to; i++) {
        Cell4 *out = &AT(*w->to, i);
        *out = (Cell4){{0.f, 0.f, 0.f, 0.f}};
        if (!AT(w->of->has, i)) continue;
        V3 p = room_place(w->room, i), sum = {{0.f, 0.f, 0.f}};
        const Ray *rays = SPAN(w->of->rays, i * w->rays, w->rays);
        for (size_t j = 0; j < w->rays; j++) {
            AirWay y = volume_along(w->a, p, rays[j].d, rays[j].far, AIR_SELF, NULL, 0.f, 1.f);
            for (int c = 0; c < 3; c++) sum.c[c] += y.light.c[c] + y.lets * rays[j].light.c[c];
        }
        *out = (Cell4){{sum.c[0] * k, sum.c[1] * k, sum.c[2] * k, 1.f}};
    }
}

// ---- what of the lamps goes on to the eye, finely
static V3 airnet_place(const AirNet *n, size_t i) {
    size_t w = n->n[0], h = n->n[1];
    float deep = n->near + (n->far - n->near) * (((float)(i / (w * h)) + 0.5f) / (float)n->n[2]), s[2], k = n->eye.flat ? 1.f : deep;
    eye_slope(&n->eye, ((float)(i % w) + 0.5f) / (float)w, ((float)(i / w % h) + 0.5f) / (float)h, s);
    return add(add(n->eye.at, mul(n->eye.back, -deep)), add(mul(n->eye.right, s[0] * k), mul(n->eye.up, s[1] * k)));
}
typedef struct { Air *a; const RenderScene *s; const Eye *eye; const AirHung *h; Cell4s *to; uint32_t seed, some, id; } ToEye;
static V3 to_eye(const Eye *e, V3 p) { return e->flat ? e->back : unit(sub(e->at, p)); }
static void airnet_some(void *of, size_t from, size_t to) {
    const ToEye *w = of;
    for (size_t i = from; i < to; i++) {
        V3 p = airnet_place(&w->a->net, i), way = to_eye(w->eye, p);
        if (haze_even(&w->a->haze, p) <= 0.f) continue;
        V3 l = floating(w->s, p, &way, w->a->haze.ahead, strewn(w->seed ^ strewn((uint32_t)i ^ 0x6579)), w->some);
        AT(*w->to, i) = (Cell4){{l.c[0], l.c[1], l.c[2], 1.f}};
    }
}
static bool smoke_near(const AirHung *h, V3 p, V3 half) {
    for (int c = 0; c < 8; c++) if (hung_softly(h, v3(p.c[0] + (c & 1 ? -half.c[0] : half.c[0]), p.c[1] + (c & 2 ? -half.c[1] : half.c[1]), p.c[2] + (c & 4 ? -half.c[2] : half.c[2]))) > 1e-4f) return true;
    return !(hung_softly(h, p) <= 1e-4f);
}
static void eye_some(void *of, size_t from, size_t to) {
    const ToEye *w = of;
    const AirHung *h = w->h;
    V3 half;
    for (int k = 0; k < 3; k++) half.c[k] = 0.6f / h->eye.per.c[k];
    for (size_t i = from; i < to; i++) {
        V3 p = room_place(&h->eye, i), way = to_eye(w->eye, p);
        if (!smoke_near(h, p, half)) continue;
        V3 l = floating(w->s, p, &way, h->puff.ahead, strewn(w->seed ^ strewn((uint32_t)i ^ 0x70756666 ^ w->id)), w->some);
        AT(*w->to, i) = (Cell4){{l.c[0], l.c[1], l.c[2], 1.f}};
    }
}
static float billow(const HazeLayer *l, const Stir *stir, V3 p) {
    if (l->uneven <= 0.f) return 1.f;
    float k = 4.f / l->billows;
    V3 q = v3(p.c[0] * k + (float)l->seed * 3.3f, p.c[1] * k, p.c[2] * k * 1.4f), a = stir_at(stir, q);
    // Folded over itself: drifts and not spots.
    V3 b = stir_at(stir, v3(q.c[0] * 1.9f + a.c[0] * 0.7f + 5.2f, q.c[1] * 1.9f + a.c[1] * 0.7f, q.c[2] * 1.9f + a.c[2] * 0.7f));
    V3 c = stir_at(stir, v3(q.c[0] * 4.3f + b.c[0] * 0.5f, q.c[1] * 4.3f + b.c[1] * 0.5f + 3.1f, q.c[2] * 4.3f));
    return mostf(1.f + l->uneven * (a.c[2] * 0.75f + b.c[0] * 0.55f + c.c[1] * 0.25f), 0.04f);
}
/// Goes down each column once for all rays that come by it.
static void sum_some(void *of, size_t from, size_t to) {
    Air *a = of;
    AirNet *n = &a->net;
    const Haze *h = &a->haze;
    size_t w = n->n[0], hi = n->n[1], d = n->n[2];
    float deep = (n->far - n->near) / (float)d;
    for (size_t c = from; c < to; c++) {
        float l[3] = {0.f}, left = 1.f, s[2];
        AT(n->sums, c) = (Cell4){{0.f, 0.f, 0.f, 1.f}};
        // A ray to the side goes further from one depth to the next.
        eye_slope(&n->eye, ((float)(c % w) + 0.5f) / (float)w, ((float)(c / w) + 0.5f) / (float)hi, s);
        float long_ = deep * (n->eye.flat ? 1.f : sqrtf(1.f + s[0] * s[0] + s[1] * s[1]));
        for (size_t z = 0; z < d; z++) {
            size_t i = c + w * hi * z;
            V3 p = airnet_place(n, i);
            float within = haze_within(h, p);
            if (within > 0.f) {
                const Cell4 *b = &AT(n->v, i);
                V3 r = room_at(&a->rest, p);
                float stops = 0.f, gives[3] = {0.f};
                for (size_t j = 0; j < h->layers.n; j++) {
                    const HazeLayer *y = &h->layers.p[j];
                    float t = within * layer_at(y, p) * billow(y, a->stir, p);
                    V3 color = layer_color(y, h, p);
                    stops += t;
                    for (int k = 0; k < 3; k++) gives[k] += t * color.c[k] * (b->c[k] + r.c[k]);
                }
                if (stops > 0.f) {
                    float go = expf(-stops * long_);
                    for (int k = 0; k < 3; k++) l[k] += left * gives[k] * (1.f - go) / stops;
                    left *= go;
                }
            }
            AT(n->sums, i + w * hi) = (Cell4){{l[0], l[1], l[2], left}};
        }
    }
}
static void airnet_lit(Air *a, const RenderScene *s, const Eye *eye, const uint32_t size[2], uint32_t seed, uint32_t some) {
    const Haze *h = &a->haze;
    // As deep as the ball of haze is, from the eye on.
    float mid = -dot(sub(h->mid, eye->at), eye->back), near = mostf(mid - h->reach, h->reach * 1e-3f), far = mid + h->reach;
    a->net.is = false;
    if (far <= near) return;
    float long_ = (float)(size[0] > size[1] ? size[0] : size[1]), across = mostf(150.f * a->fine, 24.f);
    Mem own;
    mem_open(&own);
    AirNet *n = &a->net;
    *n = (AirNet){.is = true, .eye = *eye, .n = {whole_of(ceilf((float)size[0] / long_ * across)), whole_of(ceilf((float)size[1] / long_ * across)), whole_of(mostf(64.f * a->fine, 16.f))}, .near = near, .far = far};
    for (int k = 0; k < 3; k++) if (n->n[k] < 4) n->n[k] = 4;
    size_t cols = n->n[0] * n->n[1];
    AirRoom room = {.n = {n->n[0], n->n[1], n->n[2]}};
    SIZED(&own, room.v, cols * n->n[2]);
    share(room.v.n, 256, a->threads, airnet_some, &(ToEye){.a = a, .s = s, .eye = eye, .to = &room.v, .seed = seed, .some = some});
    // What luck there was in single places goes; the edge of a beam is wider than that.
    settled(&room, a->threads);
    n->v = room.v;
    SIZED(a->mem, n->sums, cols * (n->n[2] + 1));
    share(cols, 16, a->threads, sum_some, a);
    n->v = (Cell4s){0};
    mem_close(&own);
}

// ---- all of it
LIST(Solved, Solveds);
LIST(Cell4s, Cell4Lists);
/// All the light there is more in `x` than in `y`.
static double more_in(const Cell4s *x, const Cell4s *y) {
    double sum = -0.;
    for (size_t i = 0; i < x->n; i++) { const float *p = x->p[i].c, *q = AT(*y, i).c; sum += (double)((p[0] - q[0]) + (p[1] - q[1]) + (p[2] - q[2])); }
    return sum;
}
static void cells_like(Mem *mem, Cell4s *to, const Cell4s *from) { SIZED(mem, *to, from->n); copy(to->p, from->p, from->n * sizeof(Cell4)); }
size_t volume_rounds(const Air *a) {
    enum { MOST = 28 };
    float deep = 0.f;
    if (a->hazy) deep = -logf(mostf(haze_lets(&a->haze, sub(a->haze.mid, v3(a->haze.reach, 0.f, 0.f)), v3(1.f, 0.f, 0.f), FLT_MAX), 1e-9f));
    for (size_t i = 0; i < a->hung.n; i++) { const Puff *p = &a->hung.p[i].puff; deep = mostf(deep, p->thick * p->cloud->step * p->size * 40.f); }
    return whole_of(leastf(3.f + 2.f * deep, (float)MOST));
}
void volume_light(Air *a, const RenderScene *s, const Eye *eye, const uint32_t size[2], const Rules *rules, uint32_t seed) {
    float fine = a->fine;
    // What the lamps give, all ways alike, and what each place sees all round it.
    uint32_t many = (uint32_t)whole_of(40.f * fine), some = (uint32_t)whole_of(10.f * fine);
    size_t rays = whole_of(48.f * fine), rooms = a->hung.n + 1;
    if (many < 12) many = 12;
    if (some < 4) some = 4;
    if (rays < 16) rays = 16;
    Mem own;
    mem_open(&own);
    // The haze's first, then each cloud's.
    Solveds all = {0};
    Cell4Lists was = {0}, before = {0}, next = {0};
    SIZED(&own, all, rooms);
    SIZED(&own, was, rooms);
    SIZED(&own, before, rooms);
    SIZED(&own, next, rooms);
#define HUNG(k) (&a->hung.p[(k) - 1])
#define LAMPS(k) ((k) ? &HUNG(k)->lamps : &a->lamps)
#define REST(k) ((k) ? &HUNG(k)->rest : &a->rest)
    for (size_t k = !a->hazy; k < rooms; k++) {
        const AirRoom *room = LAMPS(k);
        Solved *o = &AT(all, k);
        SIZED(&own, o->v, room->v.n);
        SIZED(&own, o->has, room->v.n);
        SIZED(&own, o->rays, room->v.n * rays);
        share(room->v.n, 16, a->threads, solve_some, &(Solve){a, s, rules, room, k ? HUNG(k) : NULL, o, seed, (uint32_t)k + 1, many, rays});
    }
    // Round and round: each place gets what the others threw on in the round before.
    size_t rounds = volume_rounds(a);
    for (size_t k = !a->hazy; k < rooms; k++) {
        AirRoom *room = LAMPS(k);
        copy(room->v.p, AT(all, k).v.p, room->v.n * sizeof(Cell4));
        settled(room, a->threads);
    }
    for (size_t i = 0; i < rounds; i++) {
        for (size_t k = !a->hazy; k < rooms; k++) {
            SIZED(&own, AT(next, k), REST(k)->v.n);
            share(REST(k)->v.n, 16, a->threads, gather_some, &(Gather){a, REST(k), &AT(all, k), &AT(next, k), rays});
        }
        for (size_t k = !a->hazy; k < rooms; k++) {
            Cell4s old = AT(before, k);
            AT(before, k) = AT(was, k);
            AT(was, k) = old;
            cells_like(&own, &AT(was, k), &REST(k)->v);
            copy(REST(k)->v.p, AT(next, k).p, REST(k)->v.n * sizeof(Cell4));
            settled(REST(k), a->threads);
        }
    }
    // Each round brings the same share of what the one before it did: so all that would still come is known.
    if (rounds > 1) for (size_t k = !a->hazy; k < rooms; k++) {
        const Cell4s *b = &AT(was, k);
        Cell4s *v = &REST(k)->v;
        float part = (float)within(more_in(v, b) / most(more_in(b, &AT(before, k)), 1e-9), 0., 0.9), on = part / (1.f - part);
        for (size_t i = 0; i < v->n; i++) for (int c = 0; c < 3; c++) v->p[i].c[c] += mostf(v->p[i].c[c] - b->p[i].c[c], 0.f) * on;
    }
#undef REST
#undef LAMPS
#undef HUNG
    if (a->hazy) airnet_lit(a, s, eye, size, seed, some);
    for (size_t k = 0; k < a->hung.n; k++) {
        AirHung *h = &a->hung.p[k];
        AirRoom room = h->eye;
        room.v = (Cell4s){0};
        SIZED(&own, room.v, h->eye.v.n);
        share(room.v.n, 256, a->threads, eye_some, &(ToEye){.a = a, .s = s, .eye = eye, .h = h, .to = &room.v, .seed = seed, .some = some, .id = (uint32_t)k});
        settled(&room, a->threads);
        copy(h->eye.v.p, room.v.p, room.v.n * sizeof(Cell4));
    }
    mem_close(&own);
    a->told.ready = true;
}
