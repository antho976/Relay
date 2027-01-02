// The cloth solver. The Rust it was before, src/cloth/solve.rs, tells why each thing is done so.
#include <stdlib.h>
#include <string.h>
#include "cloth/cloth.h"

static const double NEAR = 0.0012;   // how far a point near a wall moves before it asks again
static const float FAR = 0.25f;      // past this nothing is looked for

/// What a point knows of a wall.
typedef struct { D3 at; double good; D3 q, n; float far; bool plane; } Near;
typedef struct { double deep; D3 way; bool is, firm; } Hit;
static double rubs(const ClothRules *r, bool firm) { return firm && r->grip > 0. ? r->grip : r->friction; }
typedef struct { Hit at[3]; uint32_t tie; } Hits;
LIST(Near, Nears);
LIST(Hits, AllHits);
LIST(Tie, Ties);
LIST(Tether, Tethers);

typedef struct {
    const ClothRules *r;
    D3s x, was;
    Reals w;
    Nears near, mid;
    AllHits hits; Ids struck;      // `struck`: how many of each piece's ties touch
    Ties ties;
    size_t step;
} Fall;

static bool touch(const ClothRules *r, size_t wall, D3 p, Near *near, double gap, double *deep, D3 *way) {
    D3 m = dsub(p, near->at);
    // By a plane it may go up and down: only along the wall does it come to where the wall is another.
    const double up = near->plane ? ddot(m, near->n) : 0.;
    if (ddot(m, m) - up * up > near->good * near->good || fabs(up) > 4. * NEAR || near->good < 0.) {
        float far = FAR;
        if (!(near->good < 0.)) { far = near->far + (float)dlen(m) * 1.001f + 1e-5f; if (!(far < FAR)) far = FAR; }
        double d;
        D3 q, n;
        if (!r->look(r->of, wall, &p, far, &d, &q, &n)) *near = (Near){.at = p, .good = (double)FAR - gap - NEAR, .far = FAR};
        else if (d > gap + 2. * NEAR) *near = (Near){.at = p, .good = d - gap - NEAR, .far = (float)d};
        else *near = (Near){.at = p, .good = NEAR, .plane = true, .q = q, .n = n, .far = (float)fabs(d)};
    }
    if (!near->plane) return false;
    *deep = gap - ddot(dsub(p, near->q), near->n);
    *way = near->n;
    return *deep > 0.;
}

static void push(D3 *p, D3 before, double deep, D3 n, double share, double friction) {
    *p = dadd(*p, dmul(n, deep * share));
    // What rubs holds back as much of the slide as the push is hard.
    D3 d = dsub(*p, before), slide = dsub(d, dmul(n, ddot(d, n)));
    double l = dlen(slide);
    if (l > 1e-12) *p = dsub(*p, dmul(slide, least(friction * deep / l, 1.) * share));
}

enum { MANY_TIES = 4096, MANY_POINTS = 2048 };
static const double SHARES[3] = {0.5, 0.25, 0.75};

/// Halfway along each tie, half of them a step; and at its quarters where it goes over a sharp edge. Those that touch go to the head of this piece's own part.
static void ties_on_walls(void *of, size_t from, size_t to) {
    Fall *f = of;
    size_t k = f->r->walls;
    uint32_t n = 0;
    for (size_t i = from; i < to; i++) {
        if (i % 2 != f->step % 2) continue;
        Hits one = {.tie = (uint32_t)i}, *out = &one;
        const uint32_t *v = AT(f->ties, i).v;
        for (size_t j = 0; j < k; j++) {
            const Near *a = &AT(f->near, v[0] * k + j), *b = &AT(f->near, v[1] * k + j);
            const D3 p = AT(f->x, v[0]), q = AT(f->x, v[1]);
            const double same = a->plane && b->plane ? ddot(a->n, b->n) : -1.;
            // With both ends a gap off a wall that hardly turns between them the middle is off it too; and so it is with both further off than half of it is long.
            if (same > 0.93) continue;
            if (!a->plane && !b->plane && a->good >= 0. && b->good >= 0.) {
                const double l = dlen(dsub(p, q)) * 0.5 + f->r->least;
                if ((double)a->far - dlen(dsub(p, a->at)) > l || (double)b->far - dlen(dsub(q, b->at)) > l) continue;
            }
            const int many = same > -1. && same < 0.8 ? 3 : 1;
            for (int s = 0; s < many; s++) {
                D3 m = dadd(dmul(p, 1. - SHARES[s]), dmul(q, SHARES[s])), way;
                double deep;
                if (touch(f->r, j, m, &AT(f->mid, (i * k + j) * 3 + (size_t)s), f->r->least, &deep, &way) && (!out->at[s].is || deep > out->at[s].deep)) out->at[s] = (Hit){deep, way, true, j >= f->r->firm};
            }
        }
        if (one.at[0].is || one.at[1].is || one.at[2].is) AT(f->hits, from + n++) = one;
    }
    AT(f->struck, from / MANY_TIES) = n;
}
static void points_on_walls(void *of, size_t from, size_t to) {
    Fall *f = of;
    size_t k = f->r->walls;
    for (size_t i = from; i < to; i++) if (AT(f->w, i) > 0.) for (size_t j = 0; j < k; j++) {
        double deep;
        D3 way;
        if (touch(f->r, j, AT(f->x, i), &AT(f->near, i * k + j), f->r->gap, &deep, &way)) push(&AT(f->x, i), AT(f->was, i), deep, way, 1., rubs(f->r, j >= f->r->firm));
    }
}

static double volume(D3s x, Tris tris) {
    double s = 0.;
    for (size_t t = 0; t < tris.n; t++) { Tri f = AT(tris, t); s += ddot(AT(x, f.v[0]), dcross(AT(x, f.v[1]), AT(x, f.v[2]))); }
    return s / 6.;
}

static int by_size(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

/// Whether it is a cloth at all: every place in every list is one there is, and every number a number.
static bool sound(const ClothBody *b, const ClothRules *r) {
    if (!b->n || b->n > UINT32_MAX / 8 || b->n_tris > UINT32_MAX / 8 || b->n_ties > UINT32_MAX / 8 || r->walls > 4096) return false;
    if ((r->walls && !r->look) || !(r->rate > 0.) || !(r->rate < 1e6) || !(r->time < 1e4) || !(r->from >= 0.) || !isfinite(r->gap) || !isfinite(r->apart)) return false;
    size_t n = b->n;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) if (!isfinite(b->at[i].c[k])) return false;
    for (size_t i = 0; i < b->n_tris; i++) for (int k = 0; k < 3; k++) if (b->tris[i].v[k] >= n) return false;
    for (size_t i = 0; i < b->n_ties; i++) if (b->ties[i].v[0] >= n || b->ties[i].v[1] >= n) return false;
    for (size_t i = 0; i < b->n_bends; i++) for (int k = 0; k < 4; k++) if (b->bends[i].v[k] >= n) return false;
    if (b->n_hold && b->n_hold != n) return false;
    for (size_t i = 0; i < b->n_hold; i++) { if (!(b->hold[i] >= 0.)) return false; for (int k = 0; k < 3; k++) if (!isfinite(b->home[i].c[k])) return false; }
    if (b->n_set && b->n_set != n) return false;
    for (size_t i = 0; i < b->n_set; i++) { if (!isfinite(b->set[i])) return false; for (int k = 0; k < 3; k++) if (!isfinite(b->laid[i].c[k])) return false; }
    if (b->patches && !b->n_hold) return false;
    for (size_t i = 0; i < b->n_led; i++) { if (b->led[i].p >= n) return false; for (int k = 0; k < 3; k++) if (!isfinite(b->led[i].to.c[k])) return false; }
    for (size_t i = 0; i < b->n_bound; i++) { const ClothBound *q = &b->bound[i]; if (q->p >= n || !(q->from >= 0.) || !(q->to >= 0.)) return false; for (int k = 0; k < 3; k++) if (!isfinite(q->at.c[k]) || !isfinite(q->way.c[k])) return false; }
    if (b->n_post > UINT32_MAX / 8 || b->n_post_tris > UINT32_MAX / 8) return false;
    for (size_t i = 0; i < b->n_post; i++) for (int k = 0; k < 3; k++) if (!isfinite(b->post[i].c[k])) return false;
    for (size_t i = 0; i < b->n_post_tris; i++) for (int k = 0; k < 3; k++) if (b->post_tris[i].v[k] >= b->n_post) return false;
    if (b->patches) for (size_t i = 0; i < n; i++) { if (!(b->keep[i] >= 0.)) return false; for (int k = 0; k < 3; k++) if (b->of[i].v[k] >= b->patches || !isfinite(b->of[i].w[k])) return false; }
    for (size_t i = 0; i < b->n_seams; i++) if (b->seams[i].v[0] >= n || b->seams[i].v[1] >= n) return false;
    for (size_t i = 0; i < b->n_tethers; i++) if (b->tethers[i].p >= n || b->tethers[i].held >= n) return false;
    return true;
}

// What was handed in, as a list that knows its length: never grown, so never taken for the call's own memory.
#define GIVEN(T, ptr, count) ((T){.p = (void *)(ptr), .n = (count), .cap = (count)})

// ---- what is near each other on the cloth laid near each other in memory: a third of the time went on waiting for it
typedef struct { uint64_t by; uint32_t i; } Sorted;
LIST(Sorted, SortedList);
static int by_place(const void *a, const void *b) { const Sorted *x = a, *y = b; return x->by != y->by ? (x->by > y->by) - (x->by < y->by) : (x->i > y->i) - (x->i < y->i); }
static uint64_t spread(uint64_t x) {
    x &= 0x1fffff;
    x = (x | x << 32) & 0x1f00000000ffff; x = (x | x << 16) & 0x1f0000ff0000ff; x = (x | x << 8) & 0x100f00f00f00f00f;
    x = (x | x << 4) & 0x10c30c30c30c30c3;
    return (x | x << 2) & 0x1249249249249249;
}
/// `own` in the order of `keys`: things of `size` bytes, whose first `points` numbers are points and are told by their new ones.
static void *resorted(Mem *m, const void *own, size_t n, size_t size, size_t points, Ids to) {
    LIST(unsigned char, Bytes);
    Bytes o = {0};
    if (!n) return NULL;
    Mem scratch;
    mem_open(&scratch);
    SortedList keys = {0};
    SIZED(&scratch, keys, n);
    for (size_t i = 0; i < n; i++) {
        const uint32_t *v = (const uint32_t *)((const unsigned char *)own + i * size);
        uint32_t least_ = UINT32_MAX;
        for (size_t k = 0; k < points; k++) if (AT(to, v[k]) < least_) least_ = AT(to, v[k]);
        AT(keys, i) = (Sorted){least_, (uint32_t)i};
    }
    qsort(keys.p, n, sizeof *keys.p, by_place);
    SIZED(m, o, n * size);
    for (size_t i = 0; i < n; i++) {
        unsigned char *at = &AT(o, i * size);
        memcpy(at, (const unsigned char *)own + AT(keys, i).i * size, size);
        for (size_t k = 0; k < points; k++) ((uint32_t *)at)[k] = AT(to, ((uint32_t *)at)[k]);
    }
    mem_close(&scratch);
    return o.p;
}
/// The cloth with its points in the order they lie in space; `was`: which one each was.
static ClothBody sorted(Mem *m, const ClothBody *b, Ids *was) {
    Ids to = {0};
    SortedList keys = {0};
    D3 lo = b->at[0];
    for (size_t i = 0; i < b->n; i++) for (int k = 0; k < 3; k++) lo.c[k] = least(lo.c[k], b->at[i].c[k]);
    SIZED(m, keys, b->n);
    SIZED(m, to, b->n);
    SIZED(m, *was, b->n);
    const double cell = b->step > 1e-4 ? b->step : 1e-4;
    for (size_t i = 0; i < b->n; i++) {
        uint64_t by = 0;
        for (int k = 0; k < 3; k++) by |= spread((uint64_t)within((b->at[i].c[k] - lo.c[k]) / cell, 0., 2097151.)) << k;
        AT(keys, i) = (Sorted){by, (uint32_t)i};
    }
    qsort(keys.p, b->n, sizeof *keys.p, by_place);
    ClothBody o = *b;
    D3s at = {0}, pull = {0}, home = {0}, laid = {0};
    Reals mass = {0}, press = {0}, hold = {0}, keep = {0}, set = {0};
    LIST(ClothShare, ClothShares);
    ClothShares of = {0};
    Flags held = {0};
    SIZED(m, at, b->n + b->n_post);                                   // what stands still comes after the cloth
    for (size_t i = 0; i < b->n_post; i++) AT(at, b->n + i) = b->post[i];
    if (b->n_press) SIZED(m, press, b->n);
    if (b->n_set) { SIZED(m, set, b->n); SIZED(m, laid, b->n); }
    if (b->n_hold) { SIZED(m, hold, b->n); SIZED(m, home, b->n); }
    if (b->patches) { SIZED(m, of, b->n); SIZED(m, keep, b->n); }
    SIZED(m, mass, b->n);
    SIZED(m, held, b->n);
    if (b->n_pull) SIZED(m, pull, b->n);
    for (size_t i = 0; i < b->n; i++) {
        const uint32_t v = AT(keys, i).i;
        AT(*was, i) = v;
        AT(to, v) = (uint32_t)i;
        AT(at, i) = b->at[v]; AT(mass, i) = b->mass[v]; AT(held, i) = b->held[v];
        if (b->n_pull) AT(pull, i) = v < b->n_pull ? b->pull[v] : d3(0., 0., -1.);
        if (b->n_press) AT(press, i) = v < b->n_press ? b->press[v] : 0.;
        if (b->n_set) { AT(set, i) = b->set[v]; AT(laid, i) = b->laid[v]; }
        if (b->n_hold) { AT(hold, i) = b->hold[v]; AT(home, i) = b->home[v]; }
        if (b->patches) { AT(of, i) = b->of[v]; AT(keep, i) = b->keep[v]; }
    }
    o.at = at.p; o.mass = mass.p; o.held = held.p; o.pull = pull.p; o.n_pull = pull.n; o.press = press.p; o.n_press = press.n; o.set = set.p; o.laid = laid.p; o.n_set = set.n; o.hold = hold.p; o.home = home.p; o.n_hold = hold.n; o.of = of.p; o.keep = keep.p;
    o.tris = resorted(m, b->tris, b->n_tris, sizeof(Tri), 3, to);
    o.ties = resorted(m, b->ties, b->n_ties, sizeof(Tie), 2, to);
    o.bends = resorted(m, b->bends, b->n_bends, sizeof(Bend), 4, to);
    o.seams = resorted(m, b->seams, b->n_seams, sizeof(Edge), 2, to);
    o.tethers = resorted(m, b->tethers, b->n_tethers, sizeof(Tether), 2, to);
    LIST(ClothLed, Leds);
    Leds led = {0};
    for (size_t i = 0; i < b->n_led; i++) PUSH(m, led, ((ClothLed){AT(to, b->led[i].p), b->led[i].to}));
    o.led = led.p;
    LIST(ClothBound, Bounds);
    Bounds bound = {0};
    for (size_t i = 0; i < b->n_bound; i++) { PUSH(m, bound, b->bound[i]); AT(bound, i).p = AT(to, b->bound[i].p); }
    o.bound = bound.p;
    return o;
}

enum { TORN_FOR = 8 };                // thirtieths of a second
static size_t most_of(size_t a, size_t b) { return a > b ? a : b; }
/// What is led, a step nearer to its place at time `t`, and out of what it meets on the way. It goes in only as deep as its place lies. Whether all of it is there.
/// `own`: the cloth itself lay in its way the last time it was stopped.
typedef struct { double gap; bool there, own; } Led;
LIST(Led, LedList);
static bool led_on(Fall *f, const ClothBody *b, const Apart *own, LedList how, size_t step, double t, double dt, double fastest) {
    bool all = true;
    const size_t k = f->r->walls;
    const double T = most(f->r->led, dt), a = within(t / T, 0., 1.), c = within((t + dt) / T, 0., 1.), was = 1. - a * a * (3. - 2. * a), is = 1. - c * c * (3. - 2. * c);
    for (size_t i = 0; i < b->n_led; i++) {
        Led *l = &AT(how, i);
        D3 *p = &AT(f->x, b->led[i].p);
        const D3 to = b->led[i].to, d = dsub(to, *p);
        const double far = dlen(d), by = least(was > 1e-9 ? far * (1. - is / was) : far, fastest * 0.9 * dt);
        if (l->there) continue;
        if (far <= by + 1e-9) { *p = to; l->there = true; continue; }
        all = false;
        if (own && step) l->own = apart_held(own, b->led[i].p);
        *p = dadd(*p, dmul(d, by / far));
        for (size_t j = 0; j < k; j++) {
            double deep;
            D3 way;
            if (touch(f->r, j, *p, &AT(f->near, b->led[i].p * k + j), l->gap, &deep, &way)) *p = dadd(*p, dmul(way, least(deep, fastest * dt)));
        }
    }
    return all;
}

/// What is in a tie is drawn in as that closes: before the cloth is held off itself and off what it lies on, so that it closes no further than there is room.
static void bound_in(D3s x, Reals w, const ClothBody *b, const ClothRules *r, double t, double dt, double fastest) {
    const double a = r->bound > 0. ? within((t + dt) / r->bound, 0., 1.) : 1., shut = a * a * (3. - 2. * a);
    for (size_t i = 0; i < b->n_bound; i++) {
        const ClothBound *q = &b->bound[i];
        if (!(AT(w, q->p) > 0.)) continue;
        D3 *p = &AT(x, q->p);
        const D3 d = dsub(*p, q->at), off = dsub(d, dmul(q->way, ddot(d, q->way)));
        const double l = dlen(off), to = most(q->from, q->to) * (1. - shut) + q->to * shut;
        if (l > to) *p = dsub(*p, dmul(off, least(l - to, fastest * 0.5 * dt) / l));
    }
}

ClothFell cloth_fall(const ClothBody *given, const ClothRules *r) {
    ClothFell out = {0};
    if (!sound(given, r)) { out.what = NOT_CLOTH; return out; }
    Mem mem;
    mem_open(&mem);
    Ids own_ = {0};
    const ClothBody near_ = sorted(&mem, given, &own_), *b = &near_;
    size_t n = b->n, k = r->walls;
    // What it touches is asked a thousand times a second, and of one that only settles half as often; its threads want more, and are eight times cheaper.
    const size_t turns = (size_t)within(floor(r->rate / (r->from > 0. ? 500. : 1000.) + 0.5), 1., 8.);
    const double rate = r->rate / (double)turns, dt = 1. / rate;
    Tris tris = GIVEN(Tris, b->tris, b->n_tris);
    Ties ties = GIVEN(Ties, b->ties, b->n_ties);
    Edges seams = GIVEN(Edges, b->seams, b->n_seams);
    Tethers tethers = GIVEN(Tethers, b->tethers, b->n_tethers);
    D3s x = GIVEN(D3s, b->at, n), pull = GIVEN(D3s, b->pull, b->n_pull), v = {0}, was = {0}, marked = {0}, g = {0};
    Reals w = {0}, speeds = {0};
    // The cloth and behind it what stands still, as they keep off each other.
    const size_t np = n + b->n_post;
    D3s xs = GIVEN(D3s, b->at, np), wass = {0};
    SIZED(&mem, w, np);
    for (size_t i = n; i < np; i++) AT(w, i) = 0.;
    for (size_t i = 0; i < n; i++) AT(w, i) = b->held[i] ? 0. : 1. / b->mass[i];
    SIZED(&mem, v, n);
    SIZED(&mem, wass, np);
    for (size_t i = n; i < np; i++) AT(wass, i) = AT(xs, i);
    was = GIVEN(D3s, wass.p, n);
    SIZED(&mem, marked, n);
    SIZED(&mem, speeds, n);
    memcpy(marked.p, x.p, n * sizeof(D3));
    D3s gone = {0};
    Reals parts = {0};
    if (b->patches) {
        SIZED(&mem, parts, b->patches);
        FILL(parts, 0.);
        SIZED(&mem, gone, b->patches);
        for (size_t i = 0; i < n; i++) for (int j = 0; j < 3; j++) AT(parts, b->of[i].v[j]) += b->keep[i] * b->of[i].w[j];
    }
    ClothPull *held = cloth_pull_new(&mem, b, w, pull, r->gravity, dt / (double)turns, turns, r->threads);
    Fall f = {.r = r, .x = x, .was = was, .w = w, .ties = ties};
    SIZED(&mem, f.near, n * k);
    SIZED(&mem, f.mid, ties.n * k * 3);
    FILL(f.near, ((Near){.good = -1., .far = FAR}));
    FILL(f.mid, ((Near){.good = -1., .far = FAR}));
    if (k) { SIZED(&mem, f.hits, ties.n); SIZED(&mem, f.struck, (ties.n + MANY_TIES - 1) / MANY_TIES); }
    Tris faces = tris;
    if (b->n_post_tris) {
        faces = (Tris){0};
        SIZED(&mem, faces, b->n_tris + b->n_post_tris);
        for (size_t i = 0; i < b->n_tris; i++) AT(faces, i) = b->tris[i];
        for (size_t i = 0; i < b->n_post_tris; i++) for (int j = 0; j < 3; j++) AT(faces, b->n_tris + i).v[j] = b->post_tris[i].v[j] + (uint32_t)n;
    }
    Apart *own = r->apart > 0. ? apart_new(&mem, np, faces, seams, r->apart, b->step, r->threads) : NULL;
    if (own && b->n_post_tris) apart_posts(own, b->n_tris, r->gap, rubs(r, true));
    double fastest = 0.45 * least(r->gap, r->apart > 0. ? r->apart : r->gap) / dt;
    LedList how = {0};
    for (size_t i = 0; i < b->n_led; i++) {
        double in = r->gap, d;
        D3 q, out_;
        for (size_t j = 0; j < k; j++) if (r->look(r->of, j, &b->led[i].to, FAR, &d, &q, &out_)) in = least(in, d);
        PUSH(&mem, how, ((Led){.gap = in * (in > 0. ? 0.98 : 1.02)}));
    }
    bool there = !b->n_led;
    int long_ = 0;
    double longest = 0.;
    size_t per = place(ceil(rate / 30.)), steps = place(ceil((r->time - r->from) * rate));
    size_t still = r->from > 0. ? place(0.02 * rate) : 0;
    double air_from = b->blown ? volume(x, tris) : 0.;
    const size_t rubbed = turns >= 3 ? 1 : 3 / turns;
    const double rub = r->rub > 0. ? r->rub : 1.;
    int calm = 0;
    for (size_t step = 0; step < steps; step++) {
        if (!r->go_on(r->of)) { out.what = STOPPED; break; }
        double t = r->from + (double)step * dt;
        double late = within(r->from > 0. ? (t - r->from) / 0.4 : (t / r->time - 0.5) / 0.4, 0., 1.);
        double slow = exp(-(r->air + 7. * late) * dt / (double)turns);
        // ---- on its way
        if ((r->wind.c[0] != 0. || r->wind.c[1] != 0. || r->wind.c[2] != 0.) && step % 4 == 0) {
            double gust = least(t, 1.) * (1. + 0.35 * sin(t * 2.3) + 0.2 * sin(t * 5.1 + 1.));
            for (size_t i = 0; i < tris.n; i++) {
                Tri q = AT(tris, i);
                D3 area2 = dcross(dsub(AT(x, q.v[1]), AT(x, q.v[0])), dsub(AT(x, q.v[2]), AT(x, q.v[0])));
                double l = dlen(area2);
                if (l < 1e-14) continue;
                D3 up = dmul(area2, 1. / l);
                D3 blow = dsub(dmul(r->wind, gust), dmul(dadd(dadd(AT(v, q.v[0]), AT(v, q.v[1])), AT(v, q.v[2])), 1. / 3.));
                double at = ddot(blow, up);
                D3 by = dmul(up, 0.6 * 1.2 * at * fabs(at) * l * 0.5 / 3. * dt * 4.);
                for (int j = 0; j < 3; j++) AT(v, q.v[j]) = dadd(AT(v, q.v[j]), dmul(by, AT(w, q.v[j])));
            }
        }
        // ---- pushed from within, or from without where it is below zero
        if (b->n_press) {
            const double by = dt / 6. * (r->from > 0. ? 1. : least(t / 0.3, 1.));
            for (size_t i = 0; i < tris.n; i++) {
                const Tri q = AT(tris, i);
                const D3 area2 = dcross(dsub(AT(x, q.v[1]), AT(x, q.v[0])), dsub(AT(x, q.v[2]), AT(x, q.v[0])));
                for (int j = 0; j < 3; j++) AT(v, q.v[j]) = dadd(AT(v, q.v[j]), dmul(area2, by * b->press[q.v[j]] * AT(w, q.v[j])));
            }
        }
        // ---- each patch of it drawn back to where it was laid, as a whole
        if (b->patches) {
            FILL(gone, d3(0., 0., 0.));
            for (size_t i = 0; i < n; i++) { const D3 d = dmul(dsub(AT(x, i), b->home[i]), b->keep[i]); for (int j = 0; j < 3; j++) { D3 *q = &AT(gone, b->of[i].v[j]); *q = dadd(*q, dmul(d, b->of[i].w[j])); } }
            for (size_t i = 0; i < b->patches; i++) AT(gone, i) = dmul(AT(gone, i), 1. / most(AT(parts, i), 1e-30));
            for (size_t i = 0; i < n; i++) {
                D3 d = d3(0., 0., 0.);
                for (int j = 0; j < 3; j++) d = dadd(d, dmul(AT(gone, b->of[i].v[j]), b->of[i].w[j]));
                AT(v, i) = dsub(AT(v, i), dmul(d, least(b->keep[i] * AT(w, i) * dt, 0.25 / dt)));
            }
        }
        // ---- lengths and bends
        memcpy(was.p, x.p, n * sizeof(D3));
        if (!there) there = led_on(&f, b, own, how, step, t - r->from, dt, fastest);
        cloth_pulled(held, x, v, slow, fastest);
        for (size_t i = 0; i < tethers.n; i++) {
            Tether q = AT(tethers, i);
            D3 d = dsub(AT(x, q.p), AT(x, q.held));
            double l = dlen(d);
            if (l > q.far) AT(x, q.p) = dadd(AT(x, q.held), dmul(d, q.far / l));
        }
        // ---- seams drawn together over the first half second
        for (size_t i = 0; i < seams.n; i++) {
            Edge s = AT(seams, i);
            double sum = AT(w, s.v[0]) + AT(w, s.v[1]);
            D3 d = dsub(AT(x, s.v[0]), AT(x, s.v[1]));
            double l = dlen(d);
            if (sum == 0. || l < 1e-9) continue;
            double by = least(l, 1.5 * dt) / l / sum;
            AT(x, s.v[0]) = dsub(AT(x, s.v[0]), dmul(d, by * AT(w, s.v[0])));
            AT(x, s.v[1]) = dadd(AT(x, s.v[1]), dmul(d, by * AT(w, s.v[1])));
        }
        if (b->n_bound) bound_in(x, w, b, r, t - r->from, dt, fastest);
        // ---- air
        if (b->blown) {
            double c = volume(x, tris) - (air_from + (b->air - air_from) * least(t / 0.4, 1.)), s = 0.;
            SIZED(&mem, g, n);
            FILL(g, d3(0., 0., 0.));
            for (size_t i = 0; i < tris.n; i++) {
                Tri q = AT(tris, i);
                for (int j = 0; j < 3; j++) AT(g, q.v[j]) = dadd(AT(g, q.v[j]), dmul(dcross(AT(x, q.v[(j + 1) % 3]), AT(x, q.v[(j + 2) % 3])), 1. / 6.));
            }
            for (size_t i = 0; i < n; i++) s += ddot(AT(g, i), AT(g, i)) * AT(w, i);
            double by = most(-0.1 * c / most(s, 1e-30), 0.);
            for (size_t i = 0; i < n; i++) AT(x, i) = dadd(AT(x, i), dmul(AT(g, i), by * AT(w, i)));
        }
        // ---- the cloth on itself
        if (own) {
            if (!apart_start(own, wass)) { out.what = BURST; out.t = t; break; }
            apart_push(own, wass, xs, w, 0.3);
        }
        // ---- on what it lies on, last, so nothing pushes it back in
        if (k) {
            f.step = step;
            share(ties.n, MANY_TIES, r->threads, ties_on_walls, &f);
            for (size_t piece = 0; piece < f.struck.n; piece++) for (size_t j = 0; j < AT(f.struck, piece); j++) for (int s = 0; s < 3; s++) {
                const Hits *one = &AT(f.hits, piece * MANY_TIES + j);
                const Hit *h = &one->at[s];
                if (!h->is) continue;
                for (int e = 0; e < 2; e++) {
                    uint32_t p = AT(ties, one->tie).v[e];
                    double part = e ? SHARES[s] : 1. - SHARES[s];
                    if (AT(w, p) > 0.) push(&AT(x, p), AT(was, p), h->deep, h->way, 0.35 * part / (part * part + (1. - part) * (1. - part)), rubs(r, h->firm));
                }
            }
            share(n, MANY_POINTS, r->threads, points_on_walls, &f);
        }
        if (r->floored) for (size_t i = 0; i < n; i++) {
            double deep = r->floor + r->gap - AT(x, i).c[2];
            if (deep > 0. && AT(w, i) > 0.) push(&AT(x, i), AT(was, i), deep, d3(0., 0., 1.), 1., r->friction);
        }
        // ---- and no further than until it touches itself
        if (own) apart_stop(own, wass, xs);
        // ---- how fast that was
        for (size_t i = 0; i < n; i++) AT(v, i) = step < still ? d3(0., 0., 0.) : dmul(dsub(AT(x, i), AT(was, i)), 1. / dt);
        // Small shivers die out: ends of a thread come to move alike.
        if (step % rubbed == 0) for (size_t i = 0; i < ties.n; i++) {
            const uint32_t *q = AT(ties, i).v;
            double wa = AT(w, q[0]), wc = AT(w, q[1]), s = wa + wc;
            if (!(s > 0.)) continue;
            D3 *a = &AT(v, q[0]), *c = &AT(v, q[1]), d = dmul(dsub(*a, *c), rub * (0.04 + 0.1 * late) / s);
            *a = dsub(*a, dmul(d, wa));
            *c = dadd(*c, dmul(d, wc));
        }
        // ---- thirty times a second: is it whole, is it still
        if ((step + 1) % per) continue;
        double over = (double)per * dt, sum = 0.;
        bool whole = true;
        for (size_t i = 0; i < n; i++) { double s = dlen(dsub(AT(x, i), AT(marked, i))) / over; AT(speeds, i) = s; whole &= isfinite(s) != 0; }
        memcpy(marked.p, x.p, n * sizeof(D3));
        if (r->every && (step + 1) % (per * r->every) == 0) {
            for (size_t i = 0; i < n; i++) given->at[AT(own_, i)] = AT(x, i);
            r->mark(r->of, given->at, n);
        }
        if (!whole) { out.what = BURST; out.t = t; break; }
        double by = -1.;
        uint32_t torn = 0;
        size_t many = 0;
        const double limit = r->torn > 0. ? r->torn : 4.;
        for (size_t i = 0; i < ties.n; i++) {
            const Tie *q = &AT(ties, i);
            if (b->held[q->v[0]] && b->held[q->v[1]]) continue;
            double s = dlen(dsub(AT(x, q->v[0]), AT(x, q->v[1]))) / most(q->rest, b->step * 0.4);
            if (s >= by) { by = s; torn = q->v[0]; }
            many += s > limit;
        }
        // As it is laid, and where a finer one takes it up, a thread may be long for a moment: it is torn when it stays so and does not draw in.
        // A few threads beside one pin, or over a pole's end, are told of when it lies; more of them, or one drawn out as far as no stuff goes, and it gives way.
        if (by > limit && !seams.n && (by > limit * 3. || many > most_of(12, n / 1000))) {
            out.t = t; out.by = by; out.where = AT(x, torn); out.point = AT(own_, torn);
            long_ += by > longest * 0.98 || !long_;
            longest = by;
            if (long_ >= TORN_FOR) { out.what = TORN; break; }
        } else long_ = 0;
        qsort(speeds.p, n, sizeof(double), by_size);
        for (size_t i = 0; i < n; i++) sum += AT(speeds, i);
        out.seconds = t + dt; out.steps = step + 1;
        out.speed[0] = sum / (double)n; out.speed[1] = AT(speeds, (n - 1) * 99 / 100);
        calm = out.speed[0] < 0.004 * r->easy && out.speed[1] < 0.015 * r->easy ? calm + 1 : 0;
        if (calm >= (r->easy > 1. ? 3 : 6) && t > 0.7 + most(r->led, r->bound) && there) break;
    }
    if (long_ && out.what == FELL) out.what = TORN;
    for (size_t i = 0; i < n; i++) given->at[AT(own_, i)] = AT(x, i);
    for (size_t i = 0; i < b->n_led && !there; i++) { const double d = dlen(dsub(b->led[i].to, AT(x, b->led[i].p))); if (!AT(how, i).there && d > out.away) { out.away = d; out.late = AT(own_, b->led[i].p); out.own = AT(how, i).own; } }
    mem_close(&mem);
    return out;
}
