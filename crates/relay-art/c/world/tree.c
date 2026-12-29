// Trees and bushes. A broad one grows as a real one fills its room: places in its crown still without light pull the nearest twig toward
// them until none is left; what a limb carries says how thick it is. Firs grow in whorls, palms from one head. The C of
// src/world/tree.rs.
#include "world/tree.h"

typedef enum { BLADE_OVAL, BLADE_LOBED, BLADE_NARROW, BLADE_TUFT, BLADE_NONE } LeafIs;
typedef enum { CROWN_ROUND, CROWN_UMBRELLA, CROWN_CONE, CROWN_LAYERS, CROWN_SPREAD } CrownIs;
/// How a broad tree of a kind grows; lengths as shares of its height.
typedef struct {
    double clear, leader;                   // bare up to here, and its trunk runs on whole up to there
    double belly, full;                     // where its crown is widest, and how square its shoulders are
    double thick, pipe;                     // how thick its foot is, how much of that is kept up through each fork
    double rises, tall, gnarl;              // `tall`: grown squat and drawn up by so much, so its limbs climb
    size_t points, stems;
    LeafIs leaf;
    double size, count;                     // a leaf's length in metres, how many
    size_t each;                            // how many a shoot, and how long a shoot is
    double shoot, hangs;
    CrownIs crown;
    double twist, roots;                    // turns its trunk winds through, how far its roots run
    size_t clumps;                          // how many clumps its leaves stand in; 0: spread through its crown
} Habit;

#define KIND_IS(word) (!strcmp(kind, word))
static Habit kind_of(const char *kind) {
    Habit h = {.clear = 0.20, .leader = 0.36, .belly = 0.40, .full = 0.5, .thick = 0.040, .pipe = 2.15, .rises = 0.10, .tall = 1., .gnarl = 0.34, .points = 2300, .stems = 1, .leaf = BLADE_LOBED, .size = 0.23, .count = 66000., .each = 12, .shoot = 0.05, .hangs = 0.15, .crown = CROWN_ROUND, .clumps = 46};
    if (KIND_IS("birch")) { h.leader = 0.93; h.belly = 0.30; h.full = 0.62; h.thick = 0.015; h.pipe = 2.1; h.rises = 0.25; h.tall = 1.5; h.gnarl = 0.16; h.points = 2400; h.leaf = BLADE_OVAL; h.size = 0.105; h.count = 52000.; h.each = 14; h.shoot = 0.085; h.hangs = 2.6; h.clumps = 120; }
    else if (KIND_IS("maple")) { h.clear = 0.17; h.leader = 0.5; h.belly = 0.38; h.full = 0.45; h.thick = 0.030; h.rises = 0.22; h.tall = 1.25; h.gnarl = 0.18; h.size = 0.24; h.count = 60000.; h.clumps = 54; }
    else if (KIND_IS("poplar")) { h.clear = 0.07; h.leader = 0.95; h.belly = 0.35; h.thick = 0.016; h.rises = 0.3; h.tall = 2.9; h.gnarl = 0.10; h.points = 1900; h.leaf = BLADE_OVAL; h.size = 0.155; h.count = 46000.; h.each = 11; h.shoot = 0.032; h.hangs = -0.25; h.clumps = 64; }
    else if (KIND_IS("willow")) { h.clear = 0.18; h.leader = 0.4; h.belly = 0.55; h.full = 0.45; h.thick = 0.045; h.rises = 0.25; h.gnarl = 0.24; h.points = 900; h.leaf = BLADE_NARROW; h.size = 0.19; h.count = 30000.; h.each = 30; h.shoot = 0.42; h.hangs = 7.; h.clumps = 0; }
    else if (KIND_IS("pine")) { h.clear = 0.46; h.leader = 0.88; h.belly = 0.55; h.full = 0.42; h.thick = 0.020; h.rises = 0.12; h.tall = 0.8; h.gnarl = 0.36; h.points = 900; h.leaf = BLADE_TUFT; h.size = 0.27; h.count = 6200.; h.each = 3; h.shoot = 0.024; h.hangs = -0.3; h.clumps = 22; }
    else if (KIND_IS("dead")) { h.clear = 0.22; h.leader = 0.6; h.thick = 0.034; h.rises = 0.16; h.tall = 1.2; h.gnarl = 0.55; h.points = 900; h.leaf = BLADE_NONE; h.count = 0.; h.clumps = 0; }
    else if (KIND_IS("bush")) { h.clear = 0.02; h.leader = 0.12; h.full = 0.45; h.thick = 0.014; h.pipe = 2.3; h.rises = 0.3; h.tall = 1.3; h.gnarl = 0.3; h.points = 600; h.stems = 6; h.leaf = BLADE_OVAL; h.size = 0.054; h.count = 12000.; h.each = 11; h.shoot = 0.19; h.hangs = 0.5; h.clumps = 11; }
    // A twisted trunk that forks low, and one flat dome of needles on top of all its limbs.
    else if (KIND_IS("umbrella")) { h.clear = 0.72; h.leader = 0.30; h.belly = 0.10; h.thick = 0.036; h.pipe = 2.2; h.rises = 0.05; h.gnarl = 0.8; h.points = 2600; h.leaf = BLADE_TUFT; h.size = 0.185; h.count = 26000.; h.each = 7; h.shoot = 0.062; h.hangs = -0.5; h.crown = CROWN_UMBRELLA; h.twist = 1.2; h.roots = 0.22; }
    else if (KIND_IS("cloud")) { h.clear = 0.22; h.leader = 0.80; h.thick = 0.030; h.rises = 0.02; h.gnarl = 0.8; h.points = 1300; h.leaf = BLADE_TUFT; h.size = 0.17; h.count = 13000.; h.each = 7; h.shoot = 0.055; h.hangs = -0.5; h.crown = CROWN_LAYERS; h.twist = 0.7; h.roots = 0.12; }
    // Bare forks over half the sky.
    else if (KIND_IS("giant")) { h.clear = 0.52; h.thick = 0.052; h.pipe = 1.95; h.rises = 0.03; h.gnarl = 0.62; h.points = 2600; h.leaf = BLADE_NONE; h.count = 0.; h.crown = CROWN_SPREAD; h.twist = 1.1; h.roots = 0.30; }
    return h;
}
static const char *const KINDS[] = {"oak", "birch", "maple", "poplar", "willow", "pine", "spruce", "palm", "dead", "bush", "umbrella", "cloud", "giant"};
static const char *known(Text kind) { for (size_t i = 0; i < COUNT(KINDS); i++) if (IS(kind, KINDS[i])) return KINDS[i]; return "oak"; }

/// How one tree grows: as its kind, but for what was said of it.
static Habit habit_of(const RTree *s) {
    Habit h = kind_of(known(s->kind)), green = kind_of("oak"); const ROwn *o = &s->own;
    if (o->crown.is) {
        Text c = o->crown.v; const char *like = IS(c, "umbrella") ? "umbrella" : IS(c, "layers") ? "cloud" : IS(c, "spread") ? "giant" : IS(c, "column") ? "poplar" : IS(c, "weeping") ? "willow" : "oak"; Habit k = kind_of(like);
        h.clear = k.clear; h.leader = k.leader; h.belly = k.belly; h.full = k.full; h.rises = k.rises; h.tall = k.tall; h.crown = k.crown;
        if (IS(c, "cone")) { h.clear = 0.12; h.leader = 0.96; h.belly = 0.05; h.full = 1.; h.rises = 0.05; h.crown = CROWN_CONE; }
        if (IS(c, "weeping")) { h.shoot = k.shoot; h.hangs = k.hangs; }
    }
    if (o->leaf.is) {
        Text l = o->leaf.v;
        if (IS(l, "needles")) { Habit k = kind_of(h.crown == CROWN_UMBRELLA ? "umbrella" : "cloud"); h.leaf = BLADE_TUFT; h.size = k.size; h.count = k.count; h.each = k.each; h.shoot = k.shoot; h.hangs = k.hangs; }
        else if (IS(l, "narrow")) { h.leaf = BLADE_NARROW; h.size = 0.17; h.count = 17000.; h.each = 12; }
        else if (IS(l, "maple")) { h.leaf = BLADE_LOBED; h.size = 0.19; h.count = green.count; h.each = green.each; }
        else if (IS(l, "none")) h.leaf = BLADE_NONE;
        else { h.leaf = BLADE_OVAL; h.size = green.size; h.count = green.count; h.each = green.each; }
        if (h.leaf != BLADE_TUFT && h.shoot < 0.03) h.shoot = 0.045;
    }
    if (o->clear.is) { h.clear = o->clear.v; if (h.crown == CROWN_UMBRELLA || h.crown == CROWN_SPREAD) h.leader = o->clear.v * 0.45; }
    if (o->twist.is) h.twist = o->twist.v;
    if (o->roots.is) h.roots = o->roots.v;
    h.gnarl *= o->gnarl.is ? o->gnarl.v : 1.;
    h.thick *= o->thick.is ? o->thick.v : 1.;
    return h;
}

/// Places joined each to the one it grew from, which always comes before it; tips each one carries; where its leaves stand together,
/// how far each reaches and a number of its own.
typedef struct { D3 at; double r, own; } Clump;
LIST(Clump, Clumps);
typedef struct { D3s p; Ids from; Reals carries; Clumps clumps; } Wood;
static size_t wood_put(Mem *m, Wood *w, D3 p, size_t from) { PUSH(m, w->p, p); PUSH(m, w->from, (uint32_t)from); return w->p.n - 1; }

static double crown_at(const Habit *h, double t) {
    if (!(t >= 0. && t <= 1.)) return 0.;
    if (h->crown == CROWN_CONE) return pow(1. - t, 0.9) * least(t / 0.06, 1.);
    double x = t < h->belly ? (h->belly - t) / h->belly : (t - h->belly) / (1. - h->belly);
    return pow(most(1. - x * x, 0.), h->full);
}
typedef struct { const RTree *s; const Habit *h; double high, wide_, base; uint32_t seed; } Crowned;
static D3 leans(const Crowned *r, double z) { double t = pow(most(z / r->high, 0.), 1.6); return d3(r->s->lean.c[0] * t, r->s->lean.c[1] * t, 0.); }
static double wild(const Crowned *r, double x, double y, double z, uint32_t k) { return noise3(x, y, z, r->seed ^ k); }
/// How far out in the crown a place is, 1 at its skin, which bulges where a limb has done well.
static double out_in(const Crowned *q, D3 p) {
    double t = (p.c[2] - q->base) / (q->high - q->base); D3 c = leans(q, p.c[2]);
    double x = p.c[0] - c.c[0], y = p.c[1] - c.c[1], a = atan2(y, x), r = q->wide_ * crown_at(q->h, t) * (1. + 0.42 * wild(q, cos(a) * 1.3, sin(a) * 1.3, t * 2.6, 3));
    return r <= 1e-6 ? 9. : hypot(x, y) / r;
}
typedef struct { double r; uint32_t i; } Nearest;
LIST(Nearest, Nearests);

/// How far out in a flat crown a roll lies. The Rust asks `pow` for the root too (its compiler does not know which of the two it is), and
/// that is another number than `sqrt` once in a thousand: the half is hidden from the compiler here, which would make it `sqrt`.
double grove_out(double roll, bool spread) { volatile double by = spread ? 0.75 : 0.5; return pow(roll, by); }

static Wood wood_of(Mem *m, const RTree *s, const Habit *h) {
    Rolls d = rolls_new(s->seed, 0x7EE);
    double high = s->high / h->tall, wide_ = s->wide / 2., step = most(high, wide_ * 1.2) * 0.027, base = h->clear * high;
    Crowned q = {s, h, high, wide_, base, (uint32_t)s->seed}; D3s pull = {0}; Wood w = {0};
    // Flat clouds of leaves, each out to a side of its own, smaller the higher; the last on its top.
    struct { D3 at; double r; } pads[8]; size_t many = 0;
    if (h->crown == CROWN_LAYERS) {
        many = 6 + (size_t)(s->seed % 3);
        for (size_t i = 0; i < many; i++) {
            double t = (double)i / (double)(many - 1), a = (double)i * 2.4 + FROM(d, -0.5, 0.5), out = wide_ * (0.72 - 0.66 * t) * FROM(d, 0.85, 1.1), z = base + (high * 0.95 - base) * pow(t, 0.9); D3 c = leans(&q, z);
            pads[i].at = d3(cos(a) * out + c.c[0], sin(a) * out + c.c[1], z);
            pads[i].r = wide_ * (0.44 - 0.12 * t) * FROM(d, 0.85, 1.15);
        }
    }
    // What a broad crown is made of: clumps of leaves near its skin, none too close to another, so light falls in between them.
    if (h->crown == CROWN_ROUND && h->clumps > 0) {
        double r = wide_ * sqrt(3.0 / (double)h->clumps);
        for (size_t turn = 0; turn < h->clumps * 120 && w.clumps.n < h->clumps; turn++) {
            double x = FROM(d, -1.3, 1.3) * wide_, y = FROM(d, -1.3, 1.3) * wide_, z = FROM(d, base, high); D3 c = leans(&q, z);
            double own = NEXT(d), much = NEXT(d); D3 p = d3(x + c.c[0], y + c.c[1], z);
            double out = out_in(&q, p), own_r = r * (0.66 + 0.80 * much * much);
            // None over its top. Its skin first, then what room is left inside it.
            if (p.c[2] + own_r * 0.62 > high) continue;
            if (out > 1. - own_r * 0.45 / wide_ || out < (turn < h->clumps * 70 ? 0.62 : 0.25)) continue;
            bool free_ = true;
            for (size_t i = 0; i < w.clumps.n && free_; i++) { const Clump *o = &w.clumps.p[i]; free_ = dlen(d3(p.c[0] - o->at.c[0], p.c[1] - o->at.c[1], (p.c[2] - o->at.c[2]) * 1.35)) > (own_r + o->r) * 0.72; }
            if (free_) PUSH(m, w.clumps, ((Clump){p, own_r, own}));
        }
        // Each a low dome: most of its places lie on top of it, some round its rim, none under it.
        double all = -0.;
        for (size_t i = 0; i < w.clumps.n; i++) all += w.clumps.p[i].r * w.clumps.p[i].r;
        for (size_t i = 0; i < w.clumps.n; i++) {
            Clump c = w.clumps.p[i]; size_t n = many_of(ceil((double)h->points * c.r * c.r / most(all, 1e-9)));
            for (size_t j = 0; j < n; j++) {
                double a = FROM(d, 0., TAU64), z = FROM(d, -0.22, 1.), flat = sqrt(most(1. - z * z, 0.)), by = c.r * FROM(d, 0.62, 1.);
                D3 p = d3(c.at.c[0] + cos(a) * flat * by, c.at.c[1] + sin(a) * flat * by, c.at.c[2] + z * by * 0.66);
                if (p.c[2] > base * 0.8) PUSH(m, pull, p);
            }
        }
    }
    size_t points = w.clumps.n ? 0 : h->points;
    for (size_t i = 0; i < points * 40 && pull.n < points; i++) {
        if (h->crown == CROWN_UMBRELLA || h->crown == CROWN_SPREAD) {
            // Nearly all of them right under the dome's skin: what carries it is bare below.
            bool spread = h->crown == CROWN_SPREAD; double a = FROM(d, 0., TAU64), r = NEXT(d);
            r = grove_out(r, spread);
            double bulge = 1. + 0.22 * wild(&q, cos(a) * 1.2, sin(a) * 1.2, 0.3, 3), top = sqrt(most(1. - r * r, 0.)) * (high - base) * least(0.82 + 0.18 * wild(&q, cos(a) * r * 2.2, sin(a) * r * 2.2, 0.7, 4), 1.);
            double z = base + top * (spread ? 1. - 0.85 * square(NEXT(d)) : 1. - 0.45 * square(NEXT(d))); D3 c = leans(&q, z);
            PUSH(m, pull, d3(cos(a) * r * wide_ * bulge + c.c[0], sin(a) * r * wide_ * bulge + c.c[1], z));
            continue;
        }
        if (h->crown == CROWN_LAYERS) {
            size_t which = many_of(NEXT(d) * (double)many) % many; D3 c = SPOT(pads, which).at; double r = pads[which].r, a = FROM(d, 0., TAU64), u = sqrt(NEXT(d)), up = sqrt(NEXT(d));
            PUSH(m, pull, d3(c.c[0] + cos(a) * u * r, c.c[1] + sin(a) * u * r, c.c[2] + r * 0.30 * (1. - u * u) * up));
            continue;
        }
        double x = FROM(d, -1.5, 1.5) * wide_, y = FROM(d, -1.5, 1.5) * wide_, z = FROM(d, base, high); D3 c = leans(&q, z), p = d3(x + c.c[0], y + c.c[1], z); double r = out_in(&q, p);
        // More of them near the light.
        if (r < 1. && NEXT(d) < 0.25 + 0.75 * r * r) PUSH(m, pull, p);
    }
    for (size_t i = 0; i < h->stems; i++) {
        // Up through the bare part, wandering. With no bare part at all a flat crown has a trunk of one step still, or its places are 0 / 0.
        double a = TAU64 * (double)i / (double)h->stems + FROM(d, -0.4, 0.4), out = h->stems > 1 ? wide_ * 0.10 : 0., top = h->leader > 0. ? high * h->leader : step; D3 foot = d3(cos(a) * out, sin(a) * out, 0.), up = h->stems > 1 ? dway(d3(cos(a) * 0.6, sin(a) * 0.6, 1.)) : d3(0., 0., 1.);
        size_t at = wood_put(m, &w, foot, w.p.n), n = many_of(most(ceil(top / step), 2.));
        for (size_t j = 1; j <= n; j++) {
            double z = top * (double)j / (double)n, sway = h->gnarl * high * 0.05 * pow(z / top, 0.8) * (h->twist > 0. ? 1.9 : 1.), x = z / high * 3.1 + (double)i * 7.3; D3 c = leans(&q, z * up.c[2]);
            at = wood_put(m, &w, d3(foot.c[0] + up.c[0] * z + c.c[0] + sway * wild(&q, x, 0.5, 0., 11) * 1.6, foot.c[1] + up.c[1] * z + c.c[1] + sway * wild(&q, x, 0.5, 0., 12) * 1.6, up.c[2] * z), at);
        }
    }
    // A flat crown is carried by a few great limbs that leave the trunk low and sweep up under it.
    if (h->crown == CROWN_UMBRELLA || h->crown == CROWN_SPREAD) {
        size_t top = w.p.n - 1, n = 4 + (size_t)(s->seed % 3); double turn = FROM(d, 0., TAU64);
        for (size_t i = 0; i < n; i++) {
            double a = turn + TAU64 * (double)i / (double)n + FROM(d, -0.35, 0.35), out = wide_ * FROM(d, 0.34, 0.62), up = base + (high - base) * FROM(d, 0.0, 0.25); D3 c = leans(&q, up);
            size_t from = top - lower_n(i % 3, top ? top - 1 : 0); D3 p0 = AT(w.p, from), p2 = d3(cos(a) * out + c.c[0], sin(a) * out + c.c[1], up);
            // First up beside the others, then out.
            D3 p1 = d3(p0.c[0] + (p2.c[0] - p0.c[0]) * 0.22, p0.c[1] + (p2.c[1] - p0.c[1]) * 0.22, p0.c[2] + (p2.c[2] - p0.c[2]) * 0.72);
            size_t steps = many_of(most(ceil(dlen(dsub(p2, p0)) * 1.1 / step), 3.)), at = from;
            for (size_t j = 1; j <= steps; j++) {
                double t = (double)j / (double)steps, x = t * 2.6 + (double)i * 5.1, sway = h->gnarl * high * 0.055 * sqrt(t * (1. - t) * 4.);
                D3 p = dadd(dadd(dmul(p0, square(1. - t)), dmul(p1, 2. * t * (1. - t))), dmul(p2, t * t));
                at = wood_put(m, &w, d3(p.c[0] + sway * wild(&q, x, 0.3, 0.9, 14), p.c[1] + sway * wild(&q, x, 0.3, 0.9, 15), p.c[2] + sway * 0.6 * wild(&q, x, 0.3, 0.9, 16)), at);
            }
        }
    }
    size_t trunk = w.p.n;
    // Each place that wants light, with the nearest wood there is.
    Nearests near = {0};
    for (size_t i = 0; i < pull.n; i++) {
        Nearest e = {1e9, 0};
        for (size_t j = 0; j < w.p.n; j++) { double r = dlen(dsub(pull.p[i], w.p.p[j])); if (!j || before64(r, e.r)) e = (Nearest){r, (uint32_t)j}; }
        PUSH(m, near, e);
    }
    double reach = step * 9., close = step * 1.9;
    // What was born of each: the last, and before each the one before.
    Ids born = {0}, elder = {0}; D3s to = {0}; Flags pulled = {0};
    for (size_t turn = 0; turn < 260; turn++) {
        size_t first = w.p.n; bool any = false;
        SIZED(m, to, first); SIZED(m, pulled, first);
        FILL(to, d3(0., 0., 0.)); FILL(pulled, false);
        while (born.n < first) { PUSH(m, born, UINT32_MAX); PUSH(m, elder, UINT32_MAX); }
        for (size_t i = 0; i < pull.n; i++) {
            Nearest e = near.p[i];
            if (!(e.r < (turn < 12 ? reach * 2.5 : reach))) continue;
            AT(to, e.i) = dadd(AT(to, e.i), dway(dsub(pull.p[i], AT(w.p, e.i))));
            pulled.p[e.i] = any = true;
        }
        if (!any || first > 14000) break;
        for (size_t i = 0; i < first; i++) {
            if (!pulled.p[i]) continue;
            D3 p = w.p.p[i], own = dway(dsub(p, AT(w.p, w.from.p[i]))), z = dmul(p, 1.4 / step / 6.), by = d3(wild(&q, z.c[0], z.c[1], z.c[2], 21), wild(&q, z.c[0], z.c[1], z.c[2], 22), wild(&q, z.c[0], z.c[1], z.c[2], 23));
            D3 dir = dway(dadd(dadd(dway(to.p[i]), dmul(own, 0.45)), dadd(d3(0., 0., h->rises * 0.35), dmul(by, h->gnarl * 1.5)))), new = dadd(p, dmul(dir, step));
            // Never twice the same way.
            bool twice = false;
            for (uint32_t j = born.p[i]; j != UINT32_MAX && !twice; j = AT(elder, j)) twice = dlen(dsub(AT(w.p, j), new)) < step * 0.45;
            if (twice) continue;
            wood_put(m, &w, new, i);
            PUSH(m, elder, born.p[i]);
            PUSH(m, born, UINT32_MAX);
            born.p[i] = (uint32_t)w.p.n - 1;
        }
        if (w.p.n == first) break;
        size_t kept = 0;
        for (size_t i = 0; i < pull.n; i++) {
            Nearest e = near.p[i]; D3 p = pull.p[i];
            for (size_t j = first; j < w.p.n; j++) { double r = dlen(dsub(p, w.p.p[j])); if (r < e.r) e = (Nearest){r, (uint32_t)j}; }
            if (e.r > close) { pull.p[kept] = p; near.p[kept++] = e; }
        }
        pull.n = near.n = kept;
        if (!kept) break;
    }
    // Wood eases into its curves. The young of each, in their order: `next` one after the other.
    size_t all = w.p.n; Ids kids = {0}, next = {0}, last = {0}; D3s old = {0};
    SIZED(m, kids, all); SIZED(m, next, all); SIZED(m, last, all); SIZED(m, old, all);
    FILL(kids, UINT32_MAX); FILL(next, UINT32_MAX); FILL(last, UINT32_MAX);
    for (size_t i = 0; i < all; i++) { uint32_t f = w.from.p[i]; if (f == i) continue; if (AT(kids, f) == UINT32_MAX) kids.p[f] = (uint32_t)i; else AT(next, last.p[f]) = (uint32_t)i; last.p[f] = (uint32_t)i; }
    for (int turn = 0; turn < 3; turn++) {
        copy(old.p, w.p.p, all * sizeof *old.p);
        for (size_t i = trunk; i < all; i++) {
            if (kids.p[i] == UINT32_MAX) continue;
            D3 a = AT(old, w.from.p[i]), b = d3(0., 0., 0.); size_t n = 0;
            for (uint32_t k = kids.p[i]; k != UINT32_MAX; k = next.p[k], n++) b = dadd(b, AT(old, k));
            b = dmul(b, 1. / (double)n);
            w.p.p[i] = dadd(dmul(old.p[i], 0.5), dmul(dadd(a, b), 0.25));
        }
    }
    // It is as high as it was asked, leaves and all: how far growth gets is luck.
    double over = h->leaf == BLADE_NONE ? 0. : h->size * least(pow(s->high / 9., 0.45), 1.4) * 0.6 + s->high * least(h->shoot, 0.08) * 0.4, top = step;
    for (size_t i = 0; i < all; i++) top = most(top, w.p.p[i].c[2]);
    double tall = within(most(s->high - over, s->high * 0.7) / top, h->tall * 0.7, h->tall * 1.45);
    for (size_t i = 0; i < all; i++) w.p.p[i].c[2] *= tall;
    for (size_t i = 0; i < w.clumps.n; i++) w.clumps.p[i].at.c[2] *= tall;
    SIZED(m, w.carries, all);
    FILL(w.carries, 0.);
    for (size_t i = all; i-- > 0;) { if (kids.p[i] == UINT32_MAX) w.carries.p[i] = 1.; uint32_t f = w.from.p[i]; if (f != i) AT(w.carries, f) += w.carries.p[i]; }
    return w;
}

/// A limb: places along it with how thick it is at each.
typedef struct { D3s p; Reals r; bool trunk; } Limb;
LIST(Limb, Limbs);
/// A stem is also thinner the higher it is, not only past each fork: one that is bare half its way up was a pipe. Most of all one that runs on up to its top.
static double limb_r(const RTree *s, const Habit *h, const Wood *w, double all, size_t i) {
    double up = within(AT(w->p, i).c[2] / s->high, 0., 1.);
    return most(s->high * h->thick * (1. - 0.60 * h->leader * up) * pow(AT(w->carries, i) / all, 1. / h->pipe), s->high * 0.0007);
}
static Limbs limbs_of(Mem *m, const RTree *s, const Habit *h, const Wood *w) {
    double all = 1.; Ids heir = {0}; Limbs out = {0}; size_t n = w->p.n;
    for (size_t i = 0; i < n; i++) if (w->from.p[i] == i) all = most(all, w->carries.p[i]);
    SIZED(m, heir, n);
    FILL(heir, UINT32_MAX);
    for (size_t i = 0; i < n; i++) { uint32_t f = w->from.p[i]; if (f != i && (AT(heir, f) == UINT32_MAX || AT(w->carries, heir.p[f]) < w->carries.p[i])) heir.p[f] = (uint32_t)i; }
    for (size_t i = 0; i < n; i++) {
        uint32_t f = w->from.p[i];
        if (f != i && AT(heir, f) == i) continue;
        Limb l = {.trunk = f == i};
        // It starts in the middle of what it grew from.
        if (f != i) { PUSH(m, l.p, AT(w->p, f)); PUSH(m, l.r, least(limb_r(s, h, w, all, i) * 1.25, limb_r(s, h, w, all, f) * 0.9)); }
        for (size_t at = i;; at = heir.p[at]) { PUSH(m, l.p, AT(w->p, at)); PUSH(m, l.r, limb_r(s, h, w, all, at)); if (AT(heir, at) == UINT32_MAX) break; }
        // Tapered between forks and at its end.
        size_t many = l.r.n;
        for (int t = 0; t < 2; t++) for (size_t k = 1; k + 1 < many; k++) l.r.p[k] = (l.r.p[k - 1] + 2. * l.r.p[k] + l.r.p[k + 1]) / 4.;
        if (many > 1) l.r.p[many - 1] *= 0.4;
        PUSH(m, out, l);
    }
    return out;
}

/// Roots that run out over the ground, dip into it and come up again, each forking on its way.
typedef struct { Mem *m; const RTree *s; const Habit *h; Rolls d; Limbs out; } Rooting;
static Limb root_grown(Rooting *q, D3 from, double a, double long_, double thick, bool first) {
    int steps = 22; D3 p = from; Limb l = {.trunk = first}; double w1 = FROM(q->d, 0., TAU64), w2 = FROM(q->d, 0., TAU64);
    for (int j = 0; j <= steps; j++) {
        double t = (double)j / steps;
        // Thick where it leaves the trunk and soon thin; knobbed, as what has grown round stones is.
        double knob = 1. + 0.30 * noise3(t * 11., w1 * 3., 0.5, (uint32_t)q->s->seed ^ 0x4007), r = thick * (0.58 * raised(1. - t, 5) + 0.42 * pow(1. - t, 0.8)) * knob + thick * 0.05;
        PUSH(q->m, l.p, p);
        PUSH(q->m, l.r, r);
        a += (0.24 * sin(t * 9. + w1) + 0.14 * sin(t * 23. + w2)) * least(q->h->gnarl, 1.2);
        p = dadd(p, d3(cos(a) * long_ / steps, sin(a) * long_ / steps, 0.));
        // Half out of the ground, now more and now less; its end goes in. And always a little down: on a slope a level one would stand
        // out into the air.
        p.c[2] = most(from.c[2] * square(most(1. - t * 3.6, 0.)), 0.) + r * (0.15 + 0.75 * sin(t * 13. + w2)) - thick * 1.6 * raised(t, 3) - long_ * 0.17 * pow(t, 1.5);
    }
    PUSH(q->m, q->out, l);
    return l;
}
static Limbs roots_of(Mem *m, const RTree *s, const Habit *h) {
    Rooting q = {.m = m, .s = s, .h = h, .d = rolls_new(s->seed, 0x4007)};
    if (h->roots <= 0.) return q.out;
    double foot = s->high * h->thick, turn = FROM(q.d, 0., TAU64), reach = s->high * h->roots / (1. + 1.6 * h->roots); size_t n = 7 + (size_t)(s->seed % 3);
    // Asked for more they run farther, but never as far as the tree is high.
    static const struct { size_t at; double side; } FORKS[] = {{4, 1.}, {7, -1.}, {11, 1.}};
    for (size_t i = 0; i < n; i++) {
        double a = turn + TAU64 * (double)i / (double)n + FROM(q.d, -0.3, 0.3), long_ = reach * FROM(q.d, 0.6, 1.25), thick = foot * FROM(q.d, 0.26, 0.42), up = foot * FROM(q.d, 0.35, 0.8);
        Limb main_ = root_grown(&q, d3(cos(a) * foot * 0.55, sin(a) * foot * 0.55, up), a, long_, thick, true);
        for (size_t f = 0; f < COUNT(FORKS); f++) {
            if (NEXT(q.d) < 0.25) continue;
            double to = a + FORKS[f].side * FROM(q.d, 0.45, 0.9), l = long_ * FROM(q.d, 0.35, 0.6);
            root_grown(&q, AT(main_.p, FORKS[f].at), to, l, AT(main_.r, FORKS[f].at) * 0.8, false);
        }
    }
    return q.out;
}

/// How much wind moves a place of the wood: nothing at the foot, all of it at a twig's end.
static float swayed(const RTree *s, D3 p, double r, double foot) { return (float)(pow(within(p.c[2] / s->high, 0., 1.), 1.3) * (1. - sqrt(least(r / foot, 1.)) * 0.9)); }
/// How deep the clefts in the bark of a kind are.
static double cleft(Text k) { return IS(k, "oak") || IS(k, "willow") || IS(k, "dead") ? 1. : IS(k, "poplar") || IS(k, "pine") ? 0.8 : IS(k, "maple") ? 0.45 : 0.; }

/// Old bark at a place round a stem and along it, 1 and more on its ribs, down to 0 in the clefts: long ribs that part and meet again.
double grove_ribs(double x, double y, double along, double r, uint32_t seed) {
    double wide_ = 0.085 + 0.05 * least(r, 1.), tall = 0.62; float q[3] = {(float)(x / wide_), (float)(y / wide_), (float)(along / tall)};
    static const float K[3] = {1.f, 2.1f, 0.6f}; double n[3];
    for (uint32_t i = 0; i < 3; i++) n[i] = (double)noise_smooth(v3(q[0] * K[i], q[1] * K[i], q[2] * K[i]), seed ^ (21 + i), (Wrap){0});
    double rib = 1. - square(1. - least(fabs(n[0]) * 4.2, 1.)) * 0.75 - square(1. - least(fabs(n[1]) * 3.4, 1.)) * 0.30;
    return rib - 0.8 + 0.5 * n[2];
}

static double eased(double a, double b, double x) { double t = within((x - a) / (b - a), 0., 1.); return t * t * (3. - 2. * t); }
/// The split down a trunk at `t` of the way along it: which way it looks and half how wide it is, as angles.
typedef struct { double mid, half; } Gape;
static double gape_wild(const RTree *s, size_t li, double x, float k) { return (double)noise_smooth(v3((float)x, k + (float)li * 3.1f, 0.3f), (uint32_t)s->seed ^ 0x6A9, (Wrap){0}); }
static Gape gape_at(const RTree *s, size_t li, bool trunk, double t) {
    double wide_ = s->own.heart.is ? s->own.heart.v : 0.;
    // It opens over the roots and closes before the forks; in a bough it starts at the fork.
    double there = trunk ? eased(0.02, 0.10, t) * (1. - eased(0.66, 0.92, t)) : 1. - eased(0.15, 0.55, t);
    double half = (0.07 + 0.30 * wide_) * there * within(1. + 0.8 * gape_wild(s, li, t * 11., 0.5f) + 0.5 * gape_wild(s, li, t * 29., 7.5f), 0.25, 1.7);
    return (Gape){-TAU64 / 4. + 1.3 * gape_wild(s, li, t * 2.6, 3.5f) + 0.35 * gape_wild(s, li, t * 9., 5.5f), half};
}
/// How deep the split is there, 0 to 1 of its depth.
static double deep_at(double a, Gape g) {
    if (g.half < 0.004) return 0.;
    double x = fabs(rest64(a - g.mid + TAU64 / 2., TAU64) - TAU64 / 2.) / g.half;
    return pow(most(1. - x * x, 0.), 0.4) * least(g.half / 0.05, 1.);
}
#define SPLIT 0.40                          // how deep it goes, as a share of how thick the trunk is there

/// How a stem is as thick as it is on each side.
typedef struct { const RTree *s; const Limb *l; size_t li; double foot, flare, twist, split; bool wound; Reals splay; } Stem;
static double strand(double a, double n, double turn) { return pow(0.5 + 0.5 * cos((a + turn) * n), 0.7); }
static double far_out(const Stem *q, const Frame *f, double r, double a) {
    const RTree *s = q->s;
    if (q->wound) {
        double far = f->at.c[2] / s->high * q->twist * TAU64 * 1.6 + (double)q->li;
        r *= 0.70 + 0.40 * strand(a, 3., far) + 0.18 * strand(a, 5., far * 1.35 + 0.8);
    }
    if (q->l->trunk) {
        double z = most((f->at.c[2] - AT(q->l->p, 0).c[2]) / q->foot, -0.3), lobe = 0.;
        // Its roots run out from its foot.
        if (!q->splay.n) lobe = pow(0.5 + 0.5 * cos(a * 5. + (double)s->seed * 0.7 + 0.8 * sin(a * 2.)), 1.6);
        else for (size_t i = 0; i < q->splay.n; i++) { double off = rest64(a - q->splay.p[i] + PI64, TAU64) - PI64; lobe = most(lobe, exp(-square(off / 0.34))); }
        r *= 1. + q->flare * (exp(-z * 0.9) * (0.15 + 1.5 * lobe) + exp(-z * 0.28) * 0.22 * (0.4 + lobe)) + 0.09 * (double)noise_smooth(v3((float)(cos(a) * 1.6), (float)(sin(a) * 1.6), (float)z * 0.35f), (uint32_t)s->seed ^ 5, (Wrap){0});
    }
    if (q->split > 0.) r += q->split * grove_ribs(cos(a) * r, sin(a) * r, f->run, r, (uint32_t)s->seed) * least(r / 0.2, 1.);
    return r;
}
static V3 out_at(const Frame *f, double r, double a) { return small(dadd(f->at, dadd(dmul(f->x, cos(a) * r), dmul(f->y, sin(a) * r)))); }

/// The wood as a skin, in fewer sides and shorter of twigs the farther it is seen from; `heart`: what is in its split.
static void bark(Mem *m, const RTree *s, Limbs limbs, double foot, double flare, Reals splay, double twist, uint8_t level, bool heart, Skin *k) {
    size_t lv = lower_n(level, 3); double least_ = foot * (double[]){0., 0.09, 0.22, 0.6}[lv], fold = (double[]){1., 0.6, 0.4, 0.3}[lv], coarse = s->tris.is && s->tris.v < 200000 ? 1.35 : 1.; bool hearted = s->own.heart.is;
    k->soft = true;
    for (size_t li = 0; li < limbs.n; li++) {
        const Limb *l = &limbs.p[li];
        if (AT(l->r, 0) < least_ && !l->trunk) continue;
        // Only as many places as its bends need.
        D3s p = {0}; Reals r = {0};
        PUSH(m, p, AT(l->p, 0)); PUSH(m, r, l->r.p[0]);
        for (size_t i = 1, from = 0; i + 1 < l->p.n; i++) {
            const D3 *at = l->p.p; double span = dlen(dsub(at[i + 1], at[from])), bend = 1. - ddot(dway(dsub(at[i], at[from])), dway(dsub(at[i + 1], at[i])));
            if (bend > 0.012 * (1. + (double)level * 2.) || span > s->high * 0.12 || ((l->trunk || (twist > 0. && AT(l->r, i) > foot * 0.22)) && level == 0)) { PUSH(m, p, at[i]); PUSH(m, r, AT(l->r, i)); from = i; }
            if (AT(l->r, i) < least_) break;
        }
        if (l->p.n > 1) { PUSH(m, p, LAST(l->p)); PUSH(m, r, LAST(l->r)); }
        if (l->trunk) {
            // More places near its foot, and the foot itself in the ground.
            D3s q = {0}; Reals t = {0}; D3 way = dsub(AT(p, 1), p.p[0]), first = dway(way); double near = dlen(way); static const double UP[] = {0.22, 0.5, 0.9, 1.5, 2.4, 3.8};
            PUSH(m, q, dadd(p.p[0], dmul(first, -0.8 * foot))); PUSH(m, t, r.p[0]);
            PUSH(m, q, p.p[0]); PUSH(m, t, r.p[0]);
            for (size_t i = 0; i < COUNT(UP); i++) if (UP[i] * foot < near * 0.9) { PUSH(m, q, dadd(p.p[0], dmul(first, UP[i] * foot))); PUSH(m, t, r.p[0]); }
            for (size_t i = 1; i < p.n; i++) { PUSH(m, q, p.p[i]); PUSH(m, t, r.p[i]); }
            p = q; r = t;
        }
        if (twist > 0. && level == 0 && r.p[0] > foot * 0.30) {
            // What winds is seen to only with places enough along it: one more between each two, on the curve they make.
            for (int turn = 0; turn < 2; turn++) {
                size_t n = p.n; D3s q = {0}; Reals t = {0};
                for (size_t i = 0; i < n; i++) {
                    PUSH(m, q, p.p[i]); PUSH(m, t, r.p[i]);
                    if (i + 1 == n) break;
                    PUSH(m, q, dsub(dmul(dadd(p.p[i], p.p[i + 1]), 0.5625), dmul(dadd(p.p[i ? i - 1 : 0], p.p[lower_n(i + 2, n - 1)]), 0.0625)));
                    PUSH(m, t, (r.p[i] + r.p[i + 1]) / 2.);
                }
                p = q; r = t;
            }
        }
        // A thick stem near the ground is seen from an arm's length: its bark is ribs with deep clefts between them.
        double split = level > 0 || r.p[0] < 0.17 || p.p[0].c[2] > 5. || twist > 0. ? 0. : cleft(s->kind) * (0.012 + 0.036 * least(r.p[0], 1.));
        if (split > 0.) {
            D3s q = {0}; Reals t = {0};
            PUSH(m, q, p.p[0]); PUSH(m, t, r.p[0]);
            for (size_t i = 1; i < p.n; i++) {
                double far = dlen(dsub(p.p[i], p.p[i - 1])), step = least((0.075 + 0.035 * most(p.p[i].c[2] - 2.5, 0.)) * coarse, 1.5); size_t n = many_of(within(ceil(far / step), 1., 400.));
                for (size_t j = 1; j <= n; j++) { double f = (double)j / (double)n; PUSH(m, q, dadd(dmul(p.p[i - 1], 1. - f), dmul(p.p[i], f))); PUSH(m, t, r.p[i - 1] + (r.p[i] - r.p[i - 1]) * f); }
            }
            p = q; r = t;
        }
        Frames line = curve_frames(m, p, false, NULL);
        if (line.n != p.n || p.n < 2) continue;
        // Round the stem ways are measured from the side its first ring has.
        Stem q = {.s = s, .l = l, .li = li, .foot = foot, .flare = flare, .twist = twist, .split = split};
        for (size_t i = 0; i < splay.n; i++) { D3 w = d3(cos(splay.p[i]), sin(splay.p[i]), 0.); PUSH(m, q.splay, atan2(ddot(w, line.p[0].y), ddot(w, line.p[0].x))); }
        size_t seg = within_n(many_of(round((4. + (l->trunk ? 24. : 12.) * sqrt(r.p[0] / foot)) * fold)), 3, 28);
        // What winds round itself is made of strands, and shows them.
        q.wound = twist > 0. && level < 2 && r.p[0] > foot * 0.30;
        if (hearted && level < 2 && (l->trunk || r.p[0] > foot * 0.3)) seg = upper_n(seg, level == 0 ? 84 : 44);
        else if (q.wound && level == 0) seg = upper_n(seg, 30);
        else if (split > 0.) seg = within_n(many_of(round(TAU64 * r.p[0] / 0.030 / coarse)), seg, 220);
        Floats vs = {0}, us = {0}; double around = TAU64 * r.p[0], whole_ = most(LAST(line).run, 1e-9); size_t first = k->p.n;
        for (size_t j = 0; j <= seg; j++) PUSH(m, vs, j ? (float)(around * (double)j / (double)seg) : 0.f);
        for (size_t i = 0; i < line.n; i++) PUSH(m, us, (float)line.p[i].run + (float)(li % 23) * 0.37f);
        bool holds = hearted && (l->trunk || (s->own.heart.v > 0.35 && r.p[0] > foot * 0.3));
        if (heart) {
            // What is in the split: it fills the bottom of it, smooth, and goes with it.
            if (!holds) continue;
            uint32_t was[9]; float v0 = 0.f; bool had = false;
            for (size_t i = 0; i < line.n; i++) {
                const Frame *f = &line.p[i]; Gape g = gape_at(s, li, l->trunk, f->run / whole_); uint32_t row[9]; float v = (float)(f->run / foot);
                if (g.half < 0.012) { had = false; continue; }
                for (int j = 0; j < 9; j++) { double a = g.mid + g.half * 0.94 * (j / 4. - 1.), by = far_out(&q, f, r.p[i], a); row[j] = skin_blown(m, k, out_at(f, by * (1. - SPLIT * 0.74 * deep_at(a, g)), a), swayed(s, f->at, by, foot)); }
                if (had) for (int j = 0; j < 8; j++) { float x = (float)j / 8.f, y = (float)(j + 1) / 8.f; skin_quad(m, k, (uint32_t[]){was[j], was[j + 1], row[j + 1], row[j]}, (V2[]){uv2(x, v0), uv2(y, v0), uv2(y, v), uv2(x, v)}); }
                memcpy(was, row, sizeof was);
                v0 = v; had = true;
            }
            continue;
        }
        V3Rows rings = {0};
        for (size_t i = 0; i < line.n; i++) {
            const Frame *f = &line.p[i]; V3s ring = v3s_of(m, seg); Gape g = holds ? gape_at(s, li, l->trunk, f->run / whole_) : (Gape){0., 0.};
            for (size_t j = 0; j < seg; j++) { double a = TAU64 * (double)j / (double)seg, by = far_out(&q, f, r.p[i], a); ring.p[j] = out_at(f, holds ? by * (1. - SPLIT * deep_at(a, g)) : by, a); }
            PUSH(m, rings, ring);
        }
        skin_rings(m, k, rings.p, rings.n, us, vs, false);
        floats_to(m, &k->wind, first, 0.f);
        for (size_t i = 0; i < line.n; i++) floats_to(m, &k->wind, k->wind.n + seg, swayed(s, line.p[i].at, r.p[i], foot));
    }
}

void grove_tri(Mem *m, Leaves *l, const uint32_t v[3], const V2 uv[3], float own) { skin_tri(m, &l->k, v, uv); PUSH(m, l->own, own); }
/// One place on a leaf: t along, x across, z out of it.
typedef struct { uint32_t id; V2 uv; } Spot;
typedef struct { Mem *m; Leaves *l; const Laid *on; D3 side, up; double long_, wide_, fold, bend, lean; } Blade;
static Spot leaf_at(const Blade *b, double t, double x, double z) {
    const Laid *o = b->on;
    D3 p = dadd(o->at, dadd(dmul(o->dir, b->long_ * t), dadd(dmul(b->side, b->wide_ * x), dmul(b->up, b->long_ * (z * b->fold + b->lean * x * t - b->bend * t * t)))));
    uint32_t i = skin_blown(b->m, &b->l->k, small(p), o->wind.c[0] + (o->wind.c[1] - o->wind.c[0]) * (float)t);
    // Lit some of its own way, most of the crown's.
    PUSH(b->m, b->l->ways, small(dway(dadd(dmul(o->lit, 0.75), dadd(dmul(b->up, 0.55), dmul(b->side, x * 0.5))))));
    return (Spot){i, uv2((float)t, 0.5f + (float)x)};
}
static void leaf_tri(const Blade *b, Spot x, Spot y, Spot z, bool turned) {
    if (turned) { Spot was = y; y = z; z = was; }
    grove_tri(b->m, b->l, (uint32_t[]){x.id, y.id, z.id}, (V2[]){x.uv, y.uv, z.uv}, b->on->own);
}
/// One leaf: `size` long and wide, folded along its middle and bent down.
void grove_leaf(Mem *m, Leaves *l, const Laid *on, D2 size, double bend, bool lobes, bool plain) {
    // Each is folded and bent as much as it is, some nearly flat and some like a boat, and one side of it higher.
    double much = fract((double)on->own * 13.7); Blade w = {.m = m, .l = l, .on = on, .long_ = size.c[0], .wide_ = size.c[1], .fold = 0.5 + 1.7 * much, .bend = bend * (0.55 + 1.1 * much), .lean = 0.16 * (fract((double)on->own * 31.3) - 0.5)};
    w.side = dway(dcross(on->dir, on->up));
    w.up = dway(dcross(w.side, on->dir));
    Spot b = leaf_at(&w, 0., 0., 0.), e = leaf_at(&w, 1., 0., 0.02);
    if (plain) {
        Spot r = leaf_at(&w, 0.45, 0.5, 0.10), q = leaf_at(&w, 0.45, -0.5, 0.10);
        leaf_tri(&w, b, r, e, false);
        leaf_tri(&w, b, e, q, false);
    } else if (lobes) {
        // Three lobes a side drawn as two teeth.
        Spot mid = leaf_at(&w, 0.5, 0., 0.);
        for (int i = 0; i < 2; i++) {
            double s = i ? -1. : 1.; Spot a = leaf_at(&w, 0.30, 0.42 * s, 0.07), c = leaf_at(&w, 0.52, 0.22 * s, 0.04), d = leaf_at(&w, 0.72, 0.50 * s, 0.09);
            leaf_tri(&w, b, a, mid, i); leaf_tri(&w, a, c, mid, i); leaf_tri(&w, mid, c, d, i); leaf_tri(&w, mid, d, e, i);
        }
    } else for (int i = 0; i < 2; i++) {
        // An egg's outline, drawn out to its tip, folded along its middle.
        double s = i ? -1. : 1.; Spot a = leaf_at(&w, 0.16, 0.34 * s, 0.05), c = leaf_at(&w, 0.44, 0.50 * s, 0.08), d = leaf_at(&w, 0.76, 0.27 * s, 0.05);
        leaf_tri(&w, b, a, c, i); leaf_tri(&w, b, c, e, i); leaf_tri(&w, c, d, e, i);
    }
}

/// A strip with a picture of a shoot, a bough or a tuft on it, cut out by its needles: `size` long and wide, hanging `droop` of its
/// length at its end and its two sides `fold` of their width.
void grove_spray(Mem *m, Leaves *l, const Laid *on, D2 size, double droop, double fold, size_t segs, LeafTile tile, bool flip) {
    D3 side = dway(dcross(on->dir, on->up)), up = dway(dcross(side, on->dir)); double long_ = size.c[0], w = size.c[1]; Spot last[3], now[3];
    for (size_t i = 0; i <= segs; i++) {
        double t = (double)i / (double)segs; D3 mid = dadd(on->at, dadd(dmul(on->dir, long_ * t), d3(0., 0., -droop * long_ * t * t)));
        for (int j = 0; j < 3; j++) {
            double x = j - 1.; D3 p = dadd(mid, dadd(dmul(side, w / 2. * x * (1. - 0.12 * fold)), dmul(up, -fold * w / 2. * fabs(x))));
            // Lit as a part of the whole crown, a little by how it lies itself.
            PUSH(m, l->ways, small(dway(dadd(dmul(on->lit, 0.85), dadd(dmul(up, 0.45), dmul(side, x * 0.45))))));
            now[j].id = skin_blown(m, &l->k, small(p), on->wind.c[0] + (on->wind.c[1] - on->wind.c[0]) * leastf((float)t + 0.3f * fabsf((float)x), 1.f));
            now[j].uv = leaf_on(tile, t, flip ? -x : x);
        }
        if (i) for (int j = 0; j < 2; j++) {
            grove_tri(m, l, (uint32_t[]){last[j].id, now[j].id, now[j + 1].id}, (V2[]){last[j].uv, now[j].uv, now[j + 1].uv}, on->own);
            grove_tri(m, l, (uint32_t[]){last[j].id, now[j + 1].id, last[j + 1].id}, (V2[]){last[j].uv, now[j + 1].uv, last[j + 1].uv}, on->own);
        }
        memcpy(last, now, sizeof last);
    }
}
/// Long needles at a twig's end: a few strips through one line, each with a picture of all of them.
static void tuft(Mem *m, Leaves *l, Laid on, double size, size_t strips, double turn) {
    D3 any = frame_upright(on.dir);
    for (size_t i = 0; i < strips; i++) {
        on.up = frame_turned(any, on.dir, turn + PI64 * (double)i / (double)strips);
        grove_spray(m, l, &on, d2(size, size), 0.04, 0.22, 1, leaf_tufts[(many_of(fabs(turn * 7.3)) + i) % 4], i % 2 == 1);
    }
}
/// Two-sided, each leaf a number of its own for the wind and the colour.
Mesh grove_leaves_mesh(Mem *m, Leaves *l) {
    Skin *k = &l->k; Mesh o = mesh_of_tris(m, k->p, k->tris); Floats softs = {0};
    floats_to(m, &softs, k->tris.n, 1.f);
    floats_to(m, &k->wind, k->p.n, 0.f);
    set_v2(m, &o, "uv", BY_CORNER, k->uv);
    set_f32(m, &o, "wear", BY_FACE, k->wear);
    set_f32(m, &o, "soft", BY_FACE, softs);
    set_f32(m, &o, "phase", BY_FACE, l->own);
    set_v3(m, &o, "normal", BY_POINT, l->ways);
    set_f32(m, &o, WIND_LAYER, BY_POINT, k->wind);
    return o;
}

/// How many of the leaves are left from afar, and how much larger each is.
static const double FEWER[4][2] = {{1., 1.}, {0.42, 1.42}, {0.15, 2.2}, {0.045, 3.9}};
typedef struct { size_t i; double end; Clump mine; bool has; } Bough;
LIST(Bough, Boughs);
typedef struct { double c[6]; } Six;
LIST(Six, Sixes);
/// `share`, `larger`: how many of them are made and how much larger each is; `simple`: each is as plain as can be.
static Leaves leaves_of(Mem *m, const RTree *s, const Habit *h, const Wood *w, uint8_t level, double share, double larger, bool simple) {
    Rolls d = rolls_new(s->seed, 0x1EAF); Leaves out = {0}; size_t lv = lower_n(level, 3); bool full = level == 0 && !simple, bush = IS(s->kind, "bush"), broad = w->clumps.n;
    if (h->leaf == BLADE_NONE) return out;
    share = FEWER[lv][0] * share;
    larger = FEWER[lv][1] * larger;
    // Twigs' ends first, then the thin wood behind them; the clump each stands in. One far from all of them stays bare, and one sees between them.
    Boughs spots = {0};
    for (size_t i = 0; i < w->p.n; i++) {
        D3 p = w->p.p[i]; double c = AT(w->carries, i); Bough b = {.i = i};
        if (w->from.p[i] == i || p.c[2] < s->high * h->clear * 0.9) continue;
        double near = 0.;
        for (size_t j = 0; j < w->clumps.n; j++) { Clump o = w->clumps.p[j]; D3 e = dsub(p, o.at); double r = dlen(d3(e.c[0], e.c[1], e.c[2] / sqrt(most(h->tall, 1.)))) / o.r; if (!j || before64(r, near)) { near = r; b.mine = o; } }
        b.has = broad && near < 1.45;
        if (broad && !b.has) continue;
        if (c <= 1.) { b.end = 1.; PUSH(m, spots, b); }
        if (c <= 4. || (c <= 9. && i % 2 == 0)) { b.end = 0.; PUSH(m, spots, b); }
    }
    if (!spots.n) return out;
    double base = s->high * h->clear, scale, more; const double top = 3.2;
    // A tall tree has more leaves, not leaves like plates; past what a model should hold they grow to fill it all the same.
    if (broad && s->high > 9.) { scale = pow(s->high / 9., 0.22); more = pow(s->high / 14., 1.55); }
    else { scale = pow(s->high / (bush ? 1.4 : 9.), 0.45); more = broad && !bush ? 0.5 * pow(s->high / 9., 1.1) : 1.; }
    if (more > top) { scale = scale * sqrt(more / top); more = top; }
    size_t shoots = many_of(most(h->count * more * s->leaves / (double)h->each, 1.)), n = h->each, seg = h->hangs > 2. ? 8 : 4;
    // Needles of a flat crown lie in pads: shoots go out level all round a twig's end and turn up, and the wood under them is bare.
    bool pads = h->leaf == BLADE_TUFT && (h->crown == CROWN_UMBRELLA || h->crown == CROWN_LAYERS); Sixes bits = {0};
    for (size_t q = 0; q < shoots; q++) {
        // Every spot in turn, so that none is bare while another is full; the same ones from afar, less of them.
        const Bough *b = &spots.p[q * 7919 % spots.n]; D3 p = w->p.p[b->i], own = dway(dsub(p, AT(w->p, w->from.p[b->i]))); double end = b->end;
        // A flat crown is lit as one dome, from its middle far below.
        D3 axis = h->crown == CROWN_UMBRELLA ? d3(s->lean.c[0], s->lean.c[1], base - s->wide * 0.35) : h->crown == CROWN_LAYERS ? d3(p.c[0] * 0.7, p.c[1] * 0.7, p.c[2] - s->wide * 0.16) : d3(s->lean.c[0] * 0.5, s->lean.c[1] * 0.5, base + (p.c[2] - base) * 0.55), out_way = dway(dsub(p, axis));
        // One of a clump is lit as a part of its dome, which is a part of the crown.
        if (b->has) out_way = dway(dadd(dmul(dway(dsub(p, d3(b->mine.at.c[0], b->mine.at.c[1], b->mine.at.c[2] - b->mine.r * 0.45))), 0.8), dmul(out_way, 0.45)));
        double ax = FROM(d, -1., 1.), ay = FROM(d, -1., 1.), az = FROM(d, -0.7, 1.); D3 any = dway(d3(ax, ay, az));
        D3 dir = dway(dadd(dadd(dmul(own, 0.5 + end), dmul(out_way, 0.45)), dadd(dmul(any, 1.15 - end * 0.7), d3(0., 0., 0.12))));
        if (pads) dir = dway(dadd(dadd(dmul(d3(any.c[0], any.c[1], 0.), 1.3), dmul(own, 0.35)), d3(0., 0., 0.10 + 0.25 * most(any.c[2], 0.))));
        double shoot = s->high * h->shoot * FROM(d, 0.6, 1.15); D3 at = dadd(p, dmul(any, s->high * 0.004)), spine[9], ways[9]; bool keep = NEXT(d) < share; float phase = (float)NEXT(d);
        if (b->has) phase = (float)b->mine.own * 0.55f + phase * 0.45f;
        float sway = 0.35f + 0.4f * (float)within(p.c[2] / s->high, 0., 1.);
        // Down the shoot, which hangs as it goes.
        spine[0] = at; ways[0] = dir;
        for (size_t j = 1; j <= seg; j++) { at = dadd(at, dmul(dir, shoot / (double)seg)); spine[j] = at; dir = dway(dadd(dir, d3(0., 0., -h->hangs * 0.5 / (double)seg * (1.2 + most(dir.c[2], -0.9))))); ways[j] = dir; }
        // None through the ground.
        if (at.c[2] < s->high * 0.03 && h->hangs > 2.) continue;
        SIZED(m, bits, n);
        for (size_t j = 0; j < n; j++) for (int c = 0; c < 6; c++) bits.p[j].c[c] = NEXT(d);
        if (!keep) continue;
        if (level == 0 && (h->leaf != BLADE_TUFT || pads)) {
            double r = s->high * 0.0006 + 0.0015; Bar f[2]; size_t was = out.k.tris.n; V3 lit = small(out_way); Floats us = {(float[]){0.5f, 0.54f}, 2, 0};
            for (int j = 0; j < 2; j++) { D3 way = ways[j ? seg : 0], y = frame_upright(way); f[j] = (Bar){spine[j ? seg : 0], dcross(way, y), y}; }
            curve_bar(m, &out.k, f, (double[]){r * 1.6, r * 0.6}, 2, 3, us, 0.49f, false, false);
            floats_to(m, &out.k.wind, out.k.p.n, sway);
            while (out.ways.n < out.k.p.n) PUSH(m, out.ways, lit);
            floats_to(m, &out.own, out.own.n + (out.k.tris.n - was), phase);
        }
        for (size_t j = 0; j < n; j++) {
            const double *z = bits.p[j].c; double t = least(((double)j + 0.7) / (double)n, 1.) * (double)seg; size_t k = lower_n(many_of(t), seg - 1);
            D3 from = dbetween(spine[k], spine[k + 1], t - (double)k), along = ways[k]; double a = (double)j * 2.399963 + z[0] * 0.9 + (double)phase * TAU64;
            D3 round_ = frame_turned(frame_upright(along), along, a); double open = j + 1 == n ? 0.1 : 0.75 + 0.5 * z[1]; D3 lie = dway(dadd(dmul(along, cos(open)), dmul(round_, sin(open))));
            // It turns its face up to the light and out of the crown.
            D3 up = dway(dadd(dadd(d3(0., 0., 1.), dmul(out_way, 0.55)), dmul(d3(z[2] - 0.5, z[3] - 0.5, z[4] - 0.5), 1.3)));
            if (fabs(ddot(up, lie)) > 0.95) up = frame_upright(lie);
            double l = h->size * scale * larger * (0.72 + 0.5 * z[5]);
            if (from.c[2] + least(lie.c[2], 0.) * l < s->high * 0.004) continue;
            Laid on = {.at = from, .dir = lie, .up = up, .lit = out_way, .wind = uv2(sway, leastf(sway + 0.35f, 1.f)), .own = fwithin(phase * 0.6f + (float)z[5] * 0.4f, 0.f, 1.f)};
            if (h->leaf == BLADE_TUFT) { on.dir = dway(dadd(lie, d3(0., 0., 0.5))); tuft(m, &out, on, l * 1.12, full ? 3 : 2, a); continue; }
            // A sprig of them, cut out of a picture, folded and hanging as it does.
            int row = h->leaf == BLADE_LOBED ? 1 : h->leaf == BLADE_NARROW ? 2 : 0; double droop = row == 2 ? 0.05 : 0.10, size = l * (row == 2 ? 1.25 : 1.65);
            if (row == 2) on.dir = dway(dadd(lie, d3(0., 0., -0.6)));
            grove_spray(m, &out, &on, d2(size, size * 0.96), droop + 0.22 * z[1], 0.10 + 0.42 * z[4], full ? 2 : 1, leaf_sprigs[row][lower_n(many_of(z[3] * 3.), 2)], z[2] < 0.5);
        }
    }
    return out;
}

#define BENDS 6
static double luck_of(double phase, double k) { return fract((phase * 97.3 + k) * 0.618034); }
static D3 fir_sway(const RTree *s, double z) {
    double t = most(z / s->high, 0.), by = pow(t, 1.6);
    return d3(s->lean.c[0] * by + 0.006 * s->high * sin(t * 7. + (double)s->seed) * t, s->lean.c[1] * by + 0.006 * s->high * sin(t * 5. + 1.) * t, z);
}
static Limb limb_new(Mem *m, const D3 *p, const double *r, size_t n) { Limb l = {0}; for (size_t i = 0; i < n; i++) { PUSH(m, l.p, p[i]); PUSH(m, l.r, r[i]); } return l; }
/// A place on a bare twig of the shoot that was: how far out, how far aside.
static D3 twig_at(D3 at, D3 dir, D3 along, double l, double f, double b) { return dadd(at, dadd(dmul(dir, l * f), dadd(dmul(along, l * b), d3(0., 0., -0.22 * l * f * f)))); }
/// A fir: a straight stem and whorls of boughs, each a flat spray of shoots that hangs and turns up at its end.
static void fir(Mem *m, const RTree *s, uint8_t level, uint8_t part, Skin *k_, Leaves *out) {
    // Where its boughs are, the same from any distance, and how each is made. No two grew up alike: one broad and one narrow, one bare for
    // a man's height or three, one thin to the side its neighbour stood on.
    Rolls d = rolls_new(s->seed, 0xF1), e = rolls_new(s->seed, 0xF2), h = rolls_new(s->seed, 0xF3);
    double high = s->high, wide_ = s->wide / 2. * FROM(h, 0.86, 1.16), clear = 0.045 + 0.13 * square(NEXT(h)), shy = FROM(h, 0., TAU64), by = FROM(h, 0.05, 0.38), rough = FROM(h, 0.06, 0.20), foot = high * 0.017, larger = level == 1 ? 1.35 : 1., share = level == 1 ? 0.80 : 1.;
    Limbs all = {0}; Limb stem = {.trunk = true};
    for (int i = 0; i <= 24; i++) { PUSH(m, stem.p, fir_sway(s, high * i / 24.)); PUSH(m, stem.r, foot * pow(1. - i / 24., 0.85) + high * 0.0006); }
    PUSH(m, all, stem);
    double z = high * clear; const D3 UP = d3(0., 0., 1.);
    for (size_t whorl = 0; z < high * 0.985; whorl++) {
        double t = z / high, turn = FROM(d, 0., TAU64), grown = 1. + rough * FROM(h, -1., 1.); size_t k = t > 0.9 ? 4 : 6 + whorl % 2;
        for (size_t i = 0; i < k; i++) {
            double a = turn + TAU64 * (double)i / (double)k + FROM(d, -0.25, 0.25);
            double l = wide_ * (pow(1. - t, 0.82) * (0.45 + 0.55 * within((t - clear) * 7. + 0.3, 0., 1.)) + 0.02) * FROM(d, 0.78, 1.12) * (t < 0.92 ? grown * (1. - by * square(0.5 + 0.5 * cos(a - shy))) : 1.);
            // Up at the top, level at the middle, hanging at the foot.
            double rise = -0.38 + 1.05 * pow(t, 1.4) + FROM(d, -0.08, 0.08); bool keep = NEXT(d) < share || t > 0.93; double phase = NEXT(d); D3 out_way = d3(cos(a), sin(a), 0.), side = d3(-sin(a), cos(a), 0.), at0 = fir_sway(s, z + FROM(d, -0.01, 0.01) * high), p[BENDS + 1];
            for (int j = 0; j <= BENDS; j++) { double u = (double)j / BENDS; p[j] = dadd(at0, dadd(dmul(out_way, l * u), d3(0., 0., l * (rise * u - 0.30 * u * (1. - t) * (1. - 0.75 * u * u) + 0.10 * u * u * u)))); }
            if (!keep) continue;
            double r = foot * 0.17 * most(l / wide_, 0.12), rs[BENDS + 1];
            for (int j = 0; j <= BENDS; j++) rs[j] = r * (1. - 0.85 * j / BENDS);
            if (level < 2) PUSH(m, all, limb_new(m, p, rs, BENDS + 1));
            D3 up = dway(dadd(UP, dmul(out_way, 0.25))), lit = dway(dadd(dmul(out_way, 0.75), d3(0., 0., 0.75)));
            // What makes it dark within: under the shoots hang the older ones, one picture to a bough. Near by that is a sheet as long as a man,
            // seen from its edge as a grey streak: there each shoot has twigs of its own that hang.
            if (part == 1 && t < 0.93 && level > 0) {
                D3 from = dbetween(p[0], p[1], 0.35), to = dsub(p[BENDS], p[0]); double v = dlen(to) * (level > 1 ? 0.86 : 0.74);
                Laid on = {.at = dadd(from, d3(0., 0., -0.030 * l)), .dir = dway(dadd(to, d3(0., 0., -(0.16 + 0.16 * luck_of(phase, 7.)) * l))), .up = dway(dadd(up, dmul(side, 1.5 * (luck_of(phase, 8.) - 0.5)))), .lit = dway(dadd(dmul(out_way, 0.25), d3(0., 0., 0.5))), .wind = uv2(0.2f, 0.45f), .own = (float)(phase * 0.4)};
                grove_spray(m, out, &on, d2(v, v * LEAF_BOUGH * 1.15), 0.22 * (1. - t), 0.75, level < 2 ? 2 : 1, leaf_boughs[(i + 1) % 2], luck_of(phase, 9.) < 0.5);
            }
            if (level > 1) {
                if (part == 0) continue;
                // From afar a bough is one picture of a bough, or two through each other.
                D3 to = dsub(p[BENDS], p[0]); double w = l * LEAF_BOUGH * (level == 2 ? 1.30 : 1.65);
                Laid on = {.at = p[0], .dir = dway(to), .up = dway(dadd(up, dmul(side, 0.8 * (luck_of(phase, 3.) - 0.5)))), .lit = lit, .wind = uv2(0.25f + 0.25f * (float)t, 0.6f + 0.25f * (float)t), .own = (float)phase};
                grove_spray(m, out, &on, d2(dlen(to) * 1.06, w), 0.10 * (1. - t), 0.55, level == 2 ? 2 : 1, leaf_boughs[i % 2], luck_of(phase, 5.) < 0.5);
                continue;
            }
            // Round the stem itself short twigs stand from the bough's own foot, over and under it: it is seen through them here and there and not from top to bottom.
            if (part == 1 && t > 0.10 && t < 0.97 && luck_of(phase, 11.) < 0.45 + 0.55 * t) {
                double near = high * 0.030 * (1.2 - 0.6 * t) * (0.8 + 0.5 * luck_of(phase, 12.));
                for (int q = 0; q < 2; q++) {
                    // They go out from it and lie as shoots do: turned to it they were a slatted board beside it.
                    double sd = q ? -1. : 1., n = q ? 14. : 13.;
                    Laid on = {.at = at0, .dir = dway(dadd(dadd(dmul(out_way, 1.1), dmul(side, 1.1 * sd * luck_of(phase, n))), d3(0., 0., sd * 0.40 - 0.10))), .up = dway(dadd(UP, dmul(side, 0.7 * (luck_of(phase, n + 3.) - 0.5)))), .lit = lit, .wind = uv2(0.05f, 0.2f), .own = (float)phase};
                    grove_spray(m, out, &on, d2(near * 1.2, near * 0.48), 0.18, 0.45, 1, leaf_shoots[many_of(luck_of(phase, n + 5.) * 3.) % 3], q);
                }
            }
            // Shoots both sides of it, longest a third of the way out, and one at its end. Deep in the crown, where no light comes, they are
            // bare twigs, more of them the lower the bough.
            double gap = high * 0.0125 * larger, dark = 0.30 * square(1. - t) * least(l / wide_, 1.); size_t c = upper_n(many_of(l / gap), 2);
            for (size_t j = 0; j <= c; j++) {
                double u = least(0.06 + 0.94 * (double)j / (double)c, 1.), x = u * BENDS; size_t q = lower_n(many_of(x), BENDS - 1); D3 at = dbetween(p[q], p[q + 1], x - (double)q), along = dway(dsub(p[q + 1], p[q]));
                for (int two = 0; two < 2; two++) {
                    if (j == c && two) continue;
                    double sd = two ? -1. : 1., reach = (j == c ? gap * 3.0 : least(l * 0.40 * pow(1. - u, 0.7) * (0.55 + 0.45 * least(u * 5., 1.)) + gap * 1.7, high * 0.10)) * FROM(e, 0.8, 1.15), roll = FROM(e, -1., 1.), hang = FROM(e, 0., 1.), bare = NEXT(e), own = NEXT(e);
                    double swept = j == c ? 0.10 : 0.62 + 0.35 * hang, falls = (0.10 + 0.34 * hang) * (1. - 0.75 * t); D3 way = j == c ? along : dway(dadd(dadd(dmul(along, swept), dmul(side, sd)), d3(0., 0., -falls))); float wind = 0.25f + 0.5f * (float)(t * 0.5 + u * 0.5);
                    if (u < dark || bare < 0.06 * (1. - t)) {
                        // What is left of one: a crooked thin twig that forks once.
                        if (level == 0 && j != c && bare < 0.75) {
                            double n = reach * (0.35 + 0.5 * hang), w = high * 0.00035 + 0.0012;
#define TWIG(f, b) twig_at(at, way, along, n, f, b)
                            PUSH(m, all, limb_new(m, (D3[]){at, TWIG(0.35, 0.05), TWIG(0.7, -0.02), TWIG(1., 0.08)}, (double[]){w * 1.5, w * 1.2, w * 0.8, w * 0.4}, 4));
                            PUSH(m, all, limb_new(m, (D3[]){TWIG(0.35, 0.05), TWIG(0.55, 0.20), TWIG(0.72, 0.42)}, (double[]){w, w * 0.7, w * 0.35}, 3));
                        }
                        continue;
                    }
                    if (part == 0) continue;
                    // It rolls about its own length: seen from the side some of them show their face.
                    D3 face = dway(dadd(up, dmul(dcross(way, up), 0.62 * roll)));
                    // A long shoot is several, each growing out of the one before it; no picture is stretched.
                    size_t bits = level == 0 ? within_n(many_of(round(reach / (gap * 2.3))), 1, 4) : 1; double v = reach / (double)bits;
                    for (size_t b = 0; b < bits; b++) {
                        double f = (double)b / (double)bits; D3 from = dadd(at, dadd(dmul(way, reach * f), d3(0., 0., -falls * 0.5 * reach * f * f))), dir = dway(dadd(way, d3(0., 0., -falls * 0.9 * f))); size_t w = (many_of(own * 64.) + b) % 4;
                        // The old ones deep inside, those with young ends outside.
                        static const int DEEP[4] = {0, 2, 3, 2}, YOUNG[4] = {0, 1, 2, 1};
                        Laid on = {.at = from, .dir = dir, .up = face, .lit = lit, .wind = uv2(wind, leastf(wind + 0.25f, 1.f)), .own = (float)(0.55 * phase + 0.45 * own)};
                        grove_spray(m, out, &on, d2(v * 1.32, most(v * 1.32 * LEAF_SHOOT * 1.12, gap * 0.9)), 0.10 + 0.14 * hang * (1. - t), 0.30 + 0.35 * own, 1, leaf_shoots[(u + 0.3 * own < 0.45 ? DEEP : YOUNG)[w]], roll < 0.);
                        // The twigs that hang from it, older and darker, a hand or two long: no two from one height.
                        if (level == 0 && t < 0.93 && (b + many_of(own * 8.)) % 2 == 0) {
                            double sg = many_of(own * 16.) % 2 == 0 ? 1. : -1., o = fract((own * 32. + (double)b) * 0.618), n = least(v * 1.15, gap * 2.6) * (0.75 + 0.45 * o);
                            Laid low = {.at = dadd(from, dmul(dir, v * 0.35)), .dir = dway(dadd(dadd(dmul(dir, 0.55 + 0.4 * o), dmul(dcross(dir, face), sg * (0.25 + 0.5 * fabs(roll)))), d3(0., 0., -(0.55 + 0.75 * o)))), .up = dway(dadd(face, dmul(out_way, 0.8))), .lit = dway(dadd(lit, d3(0., 0., -0.6))), .wind = uv2(wind * 0.8f, leastf(wind + 0.2f, 1.f)), .own = (float)(0.45 * phase)};
                            grove_spray(m, out, &low, d2(n, n * LEAF_SHOOT * 1.1), 0.12, 0.55, 1, leaf_shoots[DEEP[many_of(o * 4.) % 4]], sg < 0.);
                        }
                    }
                }
            }
        }
        z += high * (0.040 - 0.018 * t) * FROM(d, 0.85, 1.15) * (level > 2 ? 1.35 : 1.);
    }
    // Its leader: one upright shoot with needles all round it.
    if (part == 1) for (int i = 0; i < 2; i++) {
        double l = high * 0.055; Laid on = {.at = fir_sway(s, high * 0.945), .dir = UP, .up = frame_turned(d3(1., 0., 0.), UP, PI64 / 2. * i), .lit = UP, .wind = uv2(0.6f, 0.7f), .own = 0.9f};
        grove_spray(m, out, &on, d2(l, l * LEAF_SHOOT), 0., 0.25, 1, leaf_shoots[1], i == 1);
    }
    if (part == 0) bark(m, s, all, foot, 0.55, (Reals){0}, 0., level, false, k_);
}

typedef struct { double bow, top, a; } Palm;
static D3 palm_at(const RTree *s, const Palm *q, double t) { double b = q->bow * t * t; return d3(cos(q->a) * b + s->lean.c[0] * t * t, sin(q->a) * b + s->lean.c[1] * t * t, q->top * t); }
/// A palm: one stem, ringed where its old leaves were, and a head of fronds.
static void palm(Mem *m, const RTree *s, uint8_t level, uint8_t part, Skin *k, Leaves *out) {
    Rolls d = rolls_new(s->seed, 0xFA1); double foot = s->high * 0.024; Palm q = {.a = FROM(d, 0., TAU64)};
    q.bow = s->high * FROM(d, 0.05, 0.16);
    q.top = s->high * 0.80;
    if (part == 0) {
        Limb stem = {.trunk = true}; Limbs all = {0};
        // It stands on a swollen foot with no roots to be seen. Each leaf that fell has left a ring: out where it sat, and in again up to the next.
        const int rings = level ? 20 : (int)within(q.top / 0.14, 24., 90.);
        for (int i = 0; i <= rings; i++) for (int k = 0; k < (i < rings ? 2 : 1); k++) {
            const double t = (i + 0.24 * k) / rings, scar = k ? 0.045 : -0.035;
            PUSH(m, stem.p, palm_at(s, &q, t));
            PUSH(m, stem.r, foot * (0.60 + 0.16 * square(1. - t) + 0.48 * exp(-t * 15.) + scar + (t > 0.94 ? 0.22 : 0.)));
        }
        PUSH(m, all, stem);
        bark(m, s, all, foot, 0., (Reals){0}, 0., level, false, k);
        return;
    }
    D3 head = palm_at(s, &q, 1.); size_t count = within_n(many_of(26. * s->leaves), 3, 80);
    for (size_t i = 0; i < count; i++) {
        // The young ones stand; the old ones hang.
        double t = (double)i / (double)count, a = (double)i * 2.399963 + FROM(d, -0.12, 0.12), rise = 1.25 - 1.75 * t + FROM(d, -0.1, 0.1), l = s->wide / 2. * FROM(d, 0.92, 1.1) * (1.05 - 0.25 * (1. - t)), phase = NEXT(d);
        grove_frond(m, out, head, a, rise, l, 0.85 + 0.35 * t, (size_t[]){28, 16, 9, 6}[lower_n(level, 3)], 0.30, phase, 0);
    }
}

#define STEPS 14
static float frond_wind(double t) { return 0.3f + 0.6f * (float)t; }
/// A rib that rises and falls over, with narrow leaves down both its sides.
void grove_frond(Mem *m, Leaves *out, D3 from, double a, double rise, double l, double falls, size_t n, double reach, double phase, size_t lace) {
    // None hangs straight out: each turns a little aside on its way, and its own leaves are not all alike.
    double turn = luck_of(phase, 1.) - 0.5, e = rise, r = l * 0.0085; D3 sides[STEPS + 1], p[STEPS + 1], ways[STEPS + 1]; Bar f[STEPS / 2 + 1]; double rs[STEPS / 2 + 1]; Floats us = {0}; size_t many = STEPS / 2 + 1, was = out->k.tris.n;
    p[0] = from;
    for (int i = 0; i <= STEPS; i++) {
        double t = (double)i / STEPS, b = a + turn * 0.9 * t * t;
        sides[i] = d3(-sin(b), cos(b), 0.);
        if (i == STEPS) break;
        ways[i] = d3(cos(b) * cos(e), sin(b) * cos(e), sin(e));
        p[i + 1] = dadd(p[i], dmul(ways[i], l / STEPS));
        e -= falls * 2. / STEPS * (0.4 + 1.1 * i / STEPS);
    }
    ways[STEPS] = ways[STEPS - 1];
    for (size_t i = 0; i < many; i++) { D3 x = sides[i * 2], y = dway(dcross(ways[i * 2], x)); f[i] = (Bar){p[i * 2], dmul(x, -1.), dmul(y, -1.)}; rs[i] = r * (1.05 - (double)i / (double)many); PUSH(m, us, 0.5f + 0.001f * (float)i); }
    curve_bar(m, &out->k, f, rs, many, 3, us, 0.49f, false, false);
    for (size_t i = 0; i < many; i++) { double t = (double)i / (double)(many - 1); V3 way = small(dway(dadd(d3(0., 0., 1.), dmul(ways[i * 2], 0.3)))); for (int c = 0; c < 3; c++) { PUSH(m, out->k.wind, frond_wind(t)); PUSH(m, out->ways, way); } }
    floats_to(m, &out->own, out->own.n + (out->k.tris.n - was), (float)phase);
    for (size_t i = 0; i < n; i++) {
        double t = 0.14 + 0.86 * ((double)i + 0.5) / (double)n, x = t * STEPS; size_t k = lower_n(many_of(x), STEPS - 1); D3 at = dbetween(p[k], p[k + 1], x - (double)k), along = ways[k], side = sides[k], up = dway(dcross(along, side));
        if (up.c[2] < 0.) up = dmul(up, -1.);
        // Longest a third of the way out.
        double long_ = l * reach * (0.35 + 0.65 * sin(PI64 * pow(t, 0.75))) * (1. - 0.35 * t), w = (l * 0.86 / (double)n) * 1.05;
        for (int q = 0; q < 2; q++) {
            double sd = q ? -1. : 1., u = luck_of(phase, (double)i * 2. + sd + 5.) - 0.5, v = luck_of(phase, (double)i * 3.7 + sd * 2. + 9.) - 0.5, far = long_ * (1. + 0.34 * u);
            Laid on = {.at = at, .dir = dway(dadd(dadd(dmul(along, 0.55 + 0.5 * t + 0.25 * v), dmul(side, sd)), dmul(up, 0.20 + 0.45 * u))), .up = up, .lit = dway(dadd(dadd(dmul(up, 1.), dmul(side, sd * 0.35)), d3(0., 0., 0.4))), .wind = uv2(frond_wind(t), leastf(frond_wind(t) + 0.1f, 1.f)), .own = (float)(phase * 0.8 + 0.2 * (v + 0.5))};
            // A fern's are leaves of leaves near by; a palm's are blades.
            if (lace) foliage_pinna(m, out, &on, d2(far * 1.06, w * 0.64), upper_n(many_of(round((double)lace * (0.35 + 0.65 * far / (l * reach)))), 3), u + 0.5);
            else grove_leaf(m, out, &on, d2(far, w), 0.38, false, true);
        }
    }
}

/// Its wood (0) or its leaves (1), or what is in its split (2).
Mesh grove_mesh(Mem *m, const RTree *s, uint8_t part, uint8_t level, Why *why) {
    Skin k = {0}; Leaves l = {0};
    if (IS(s->kind, "spruce")) fir(m, s, level, part, &k, &l);
    else if (IS(s->kind, "palm")) palm(m, s, level, part, &k, &l);
    else {
        Habit h = habit_of(s); Wood w = wood_of(m, s, &h); Limbs under = roots_of(m, s, &h); Reals splay = {0}; double foot = s->high * h.thick, flare = IS(s->kind, "bush") ? 0. : 0.6;
        // Those that come out of the trunk itself: its foot runs out into each.
        for (size_t i = 0; i < under.n; i++) if (under.p[i].trunk) PUSH(m, splay, atan2(under.p[i].p.p[0].c[1], under.p[i].p.p[0].c[0]));
        // Asked for in few triangles, a third or so are its wood's.
        size_t top = s->tris.is ? many_of((double)s->tris.v * (double[]){1., 0.45, 0.18, 0.06}[lower_n(level, 3)]) : SIZE_MAX, of_wood = !s->tris.is || h.leaf == BLADE_NONE ? top : top * 2 / 5, room = s->tris.is ? top * 3 / 5 : SIZE_MAX;
        if (part == 2) bark(m, s, limbs_of(m, s, &h, &w), foot, flare, splay, h.twist, level, true, &k);
        else if (part == 0) {
            Limbs all = limbs_of(m, s, &h, &w);
            for (size_t i = 0; i < under.n; i++) { Limb r = under.p[i]; r.trunk = false; PUSH(m, all, r); }
            for (unsigned at = level; at <= (level > 3 ? level : 3u); at++) { k = (Skin){0}; bark(m, s, all, foot, flare, splay, h.twist, (uint8_t)at, false, &k); if (k.tris.n <= of_wood) break; }
        } else {
            l = leaves_of(m, s, &h, &w, level, 1., 1., false);
            if (l.k.tris.n > room && room > 0) {
                // Plain ones first, and of these as many as there is room for, each so much larger that they hide as much.
                double share = 1.;
                l = leaves_of(m, s, &h, &w, level, 1., 1., true);
                for (int i = 0; i < 4 && l.k.tris.n > room; i++) { share *= (double)room / (double)l.k.tris.n * 0.98; l = leaves_of(m, s, &h, &w, level, share, pow(share, -0.45), true); }
            }
        }
    }
    Mesh o = part != 1 ? skin_mesh(m, &k) : grove_leaves_mesh(m, &l);
    if (!faces_of(&o)) *why = wild_why(m, "the %.*s came to nothing; give it another seed", WHY_TEXT(s->kind));
    return o;
}
