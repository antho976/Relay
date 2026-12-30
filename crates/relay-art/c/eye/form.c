// What of a shape a stranger finds poor: flats with nothing on them, corners on what is meant to be round, edges cut to nothing.
#include "eye/in.h"

// ---- blank: a flat that goes on with no edge, no relief and no change of colour on it
enum { W = GLANCE_SIDE };
/// What lies in one plane with a pixel and hangs together with it, whatever its colour; `done` is what was taken before.
static void plane_of(Glance *e, const GlanceView *v, size_t from, Flags *done, Ids *out) {
    const V3 n = AT(v->way, from);
    out->n = 0;
    done->p[from] = 1;
    PUSH(e->m, *out, (uint32_t)from);
    for (size_t k = 0; k < out->n; k++) {
        const size_t p = out->p[k], x = p % W, y = p / W;
        const float wide_ = see_pixel(&v->cam, W, v->seen.z.p[p]);
        for (int w = 0; w < 4; w++) {
            if ((w == 0 && !x) || (w == 1 && x + 1 >= W) || (w == 2 && !y) || (w == 3 && y + 1 >= W)) continue;
            const size_t q = w == 0 ? p - 1 : w == 1 ? p + 1 : w == 2 ? p - W : p + W;
            if (AT(*done, q) || !v->stuff.p[q] || dot(n, v->way.p[q]) < 0.992f || fabsf(dot(sub(v->at.p[q], v->at.p[p]), v->flat.p[p])) > wide_ * 0.5f) continue;
            done->p[q] = 1;
            PUSH(e->m, *out, (uint32_t)q);
        }
    }
}
/// How much of a flat is within a shade of its middle colour, how far its light goes about that, and how much of it (`busy`) is a line, a grain, a mark or a relief.
static float calm_of(const Glance *e, const GlanceView *v, const Ids *l, float *tone, float *busy) {
    enum { TALLY = 100 };
    uint32_t tally[TALLY] = {0};
    size_t run = 0, calm = 0;
    int half = 0;
    double sum[3] = {0., 0., 0.}, two = 0., n = 0.;
    for (size_t i = 0; i < l->n; i++) tally[place(within((double)v->lab.p[l->p[i]].c[0] * (double)TALLY, 0., (double)TALLY - 1.))]++;
    while (half + 1 < TALLY && (run += tally[half]) * 2 < l->n) half++;
    const float light = ((float)half + 0.5f) / (float)TALLY;
    for (size_t i = 0; i < l->n; i++) if (fabsf(v->lab.p[l->p[i]].c[0] - light) < 0.03f) { for (int k = 0; k < 3; k++) sum[k] += (double)v->lab.p[l->p[i]].c[k]; n += 1.; }
    const V3 mid = v3((float)(sum[0] / most(n, 1.)), (float)(sum[1] / most(n, 1.)), (float)(sum[2] / most(n, 1.)));
    for (size_t i = 0; i < l->n; i++) { const V3 c = v->lab.p[l->p[i]]; calm += glance_far(c, mid) < 0.035f; two += (double)((c.c[0] - mid.c[0]) * (c.c[0] - mid.c[0])); }
    *tone = (float)sqrt(two / (double)or1(l->n));
    size_t marks = 0;
    for (size_t i = 0; i < l->n; i++) {
        const size_t p = l->p[i];
        bool is = v->relief.p[p] > 5.f;
        for (int k = 0; k < 2 && !is; k++) {
            const size_t q = k ? p + W : p + 1;
            if (k ? p / W + 1 >= W : p % W + 1 >= W) continue;
            is = v->stuff.p[q] && glance_far(v->at.p[p], v->at.p[q]) < see_pixel(&v->cam, W, v->seen.z.p[p]) * 3.f && (AT(e->piece, v->seen.tri.p[q]) != AT(e->piece, v->seen.tri.p[p]) || fabsf(v->lab.p[q].c[0] - v->lab.p[p].c[0]) > 0.018f);
        }
        marks += is;
    }
    *busy = (float)marks / (float)or1(l->n);
    return (float)calm / (float)or1(l->n);
}
static void blank(Glance *e) {
    Mem *m = e->m;
    float worst = 0.f, share_ = 0.f, tone = 0.f, far_ = 0.f;
    size_t of = 0, deep = SIZE_MAX;
    Ids l = {0};
    Flags done = {0}, off = {0};
    for (size_t i = 0; i < GLANCE_VIEWS; i++) {
        const GlanceView *v = &e->view[i];
        if (!v->n) continue;
        SIZED(m, done, v->at.n);
        FILL(done, 0);
        for (size_t s = 0; s < v->at.n; s++) {
            if (done.p[s] || !v->stuff.p[s]) continue;
            plane_of(e, v, s, &done, &l);
            const float own = (float)l.n / (float)v->n;
            float sd, busy;
            if (own < 0.1f || own < worst) continue;
            const float calm = calm_of(e, v, &l, &sd, &busy);
            if (calm < 0.9f || busy > 0.05f) continue;
            // How far into it one can go: a long thin one is a strip.
            Floats far = {0};
            Ids to = {0};
            size_t best = 0;
            SIZED(m, off, v->at.n);
            FILL(off, 1);
            for (size_t k = 0; k < l.n; k++) off.p[l.p[k]] = 0;
            subject_far(m, off.p, W, W, e->threads, &far, &to);
            for (size_t k = 0; k < far.n; k++) if (far.p[k] > far.p[best]) best = k;
            const float is = own * withinf(far.p[best] / (0.47f * (float)W) / 0.16f, 0.f, 1.f) * withinf((calm - 0.9f) / 0.06f, 0.f, 1.f) * withinf((0.05f - busy) / 0.03f, 0.f, 1.f);
            if (is > worst) { worst = is; share_ = own; tone = sd; far_ = far.p[best]; of = i; deep = best; }
        }
    }
    glance_number(e, GLANCE_BLANK, worst, 0.28f, "of what is seen from one side is one bare flat");
    if (deep == SIZE_MAX) return;
    const GlanceView *v = &e->view[of];
    const float wide_ = see_pixel(&v->cam, W, AT(v->seen.z, deep));
    glance_found(e, GLANCE_BLANK, worst / 0.28f, share_, glance_part(e, AT(v->seen.tri, deep)), TELL("a bare flat, some %s across, is %.0f %% of all that is seen from here: no edge, no relief, its light and dark %.1f %% apart", glance_long(m, 2.f * far_ * wide_), (double)(100.f * share_), (double)(tone * 200.f)),
        AT(v->at, deep), far_ * wide_, of);
}

// ---- what every edge is
typedef struct { float turn, high[2], long_; bool smooth, two, out; } Side;
/// How an edge of the whole lies: the turn between its faces, how high each stands on it, whether light goes over it smoothly, whether it stands out.
static Side side_of(const Glance *e, size_t i, uint32_t f[2]) {
    Side o = {0};
    if (!edge_twins(&e->edges, i, f)) return o;
    const uint32_t a = AT(e->edges.ends, i).v[0], b = e->edges.ends.p[i].v[1];
    const V3 p = AT(e->whole.at, a), q = AT(e->whole.at, b), n0 = glance_out(e->s, f[0]), n1 = glance_out(e->s, f[1]);
    o.long_ = glance_far(p, q);
    if (!(o.long_ > 1e-9f) || !(len(n0) > 1e-20f) || !(len(n1) > 1e-20f)) return o;
    o.two = true;
    o.turn = glance_turn(n0, n1);
    o.high[0] = len(n0) / o.long_;
    o.high[1] = len(n1) / o.long_;
    const V3 mid = mul(add(p, q), .5f);
    o.out = dot(sub(glance_middle(e->s, f[1]), mid), n0) < 0.f;
    o.smooth = true;
    for (int c = 0; c < 2; c++) {
        const uint32_t v = c ? b : a;
        V3 n[2] = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
        for (int k = 0; k < 2; k++) for (size_t j = 0; j < 3; j++) if (AT(e->whole.corners, (size_t)f[k] * 3 + j) == v && e->normal) n[k] = AT(*e->normal, (size_t)f[k] * 3 + j);
        o.smooth &= e->normal && glance_turn(n[0], n[1]) < mostf(3.f, o.turn * 0.2f);
    }
    return o;
}
static bool shows(const Glance *e, const uint32_t f[2]) { return (AT(e->px, f[0]) || AT(e->px, f[1])) && glance_judged(glance_stuff(e, f[0])); }

/// Whether light goes over an edge as over a curve, the picture of its relief counted in: it is meant to be round.
static bool lit_round(const Glance *e, size_t i, const uint32_t f[2], const Side *s) {
    const V3 p = AT(e->whole.at, AT(e->edges.ends, i).v[0]), q = AT(e->whole.at, e->edges.ends.p[i].v[1]), mid = mul(add(p, q), .5f);
    V3 way[2], lab, smooth;
    for (int k = 0; k < 2; k++) {
        const V3 n = unit(glance_out(e->s, f[k]));
        V3 in = unit(cross(n, sub(q, p)));
        if (dot(in, sub(glance_middle(e->s, f[k]), mid)) < 0.f) in = mul(in, -1.f);
        if (!glance_read(e, f[k], add(mid, mul(in, s->high[k] * 0.12f)), &lab, &smooth, &way[k])) return false;
    }
    return glance_turn(way[0], way[1]) < s->turn * 0.55f;
}
// ---- corners close by: a ring, a badge, a bung whose outline has so few sides that one counts them where one looks at it
/// Of a loose piece: the length of its edges that light goes round, that of those where it turns by so much that one sees a corner, and the most any of these is off a curve.
typedef struct { double all, hard, turn, off; float worst; uint32_t edge, tri; size_t n; } Few;
static void few_sides(Glance *e) {
    enum { LEAST = 6, FEW = 8 };
    Mem *m = e->m;
    struct { Few *p; size_t n, cap; } by = {0};
    SIZED(m, by, e->pieces.n);
    FILL(by, ((Few){0}));
    for (size_t i = 0; i < e->edges.ends.n; i++) {
        uint32_t f[2];
        const Side s = side_of(e, i, f);
        if (!s.two || s.turn < 4.f || s.turn > 75.f || !s.out || !shows(e, f)) continue;
        const float high = leastf(s.high[0], s.high[1]), other = mostf(s.high[0], s.high[1]), off = high / 2.f * tanf(to_radians(s.turn / 4.f));
        Few *q = &AT(by, AT(e->piece, f[0]));
        if (!lit_round(e, i, f, &s)) continue;
        q->all += (double)s.long_;
        if (s.turn < 24.f || high < other * .55f || off < e->size * 5e-4f) continue;
        q->n++;
        q->hard += (double)s.long_;
        q->turn += (double)(s.turn * s.long_);
        q->off += (double)(off * s.long_);
        if (off > q->worst) { q->worst = off; q->edge = (uint32_t)i; q->tri = AT(e->px, f[0]) ? f[0] : f[1]; }
    }
    size_t best = SIZE_MAX, many = 0;
    double worst = 0.;
    for (size_t i = 0; i < by.n; i++) {
        const Few *q = &by.p[i];
        if (q->n < LEAST || q->hard < .5 * q->all || q->turn > 50. * q->hard || e->pieces.p[i].px < 12) continue;
        const double is = q->off / q->hard / (double)e->size * 1e3 * least((double)e->pieces.p[i].px / 60., 1.);
        many++;
        if (is > worst) { worst = is; best = i; }
    }
    // A few are things cut so on purpose; and so are the corners of a chamfer, which turn by more.
    if (many < FEW) worst = 0.;
    glance_number(e, GLANCE_CORNERS, (float)worst * .36f, .36f, "thousandths of its size, times .36, that small round outlines are off at their corners");
    if (many < FEW) return;
    const Few *q = &by.p[best];
    const GlancePiece *g = &e->pieces.p[best];
    const Edge x = AT(e->edges.ends, q->edge);
    glance_found(e, GLANCE_CORNERS, 1.f + (float)worst * .3f, leastf((float)many / 40.f, .5f), glance_part(e, q->tri), TELL("%zu small round things have outlines with corners one can count close by, here %.0f degrees at an edge: give such a ring 16 sides or more", many, q->turn / q->hard),
        mul(add(AT(e->whole.at, x.v[0]), AT(e->whole.at, x.v[1])), .5f), withinf(glance_far(g->lo, g->hi) * .6f, e->size * .03f, e->size * .12f), glance_side(e, q->tri));
}
// ---- corners: on what light goes round smoothly, its outline is seen to have corners
typedef struct { float sum, turn, off, high; uint32_t edge, tri; size_t n; } Round;
LIST(Round, Rounds);
static void corners(Glance *e) {
    Mem *m = e->m;
    Rounds by = {0};
    Floats hard = {0}, even = {0};
    size_t faceted = 0, soft = 0;
    SIZED(m, by, e->pieces.n);
    FILL(by, ((Round){0}));
    SIZED(m, hard, e->pieces.n);
    FILL(hard, 0.f);
    SIZED(m, even, e->pieces.n);
    FILL(even, 0.f);
    for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < e->edges.ends.n; i++) {
        uint32_t f[2];
        const Side s = side_of(e, i, f);
        if (!s.two || s.turn < 1.f || !shows(e, f)) continue;
        const uint32_t p = AT(e->piece, f[0]);
        const float high = leastf(s.high[0], s.high[1]), other = mostf(s.high[0], s.high[1]);
        if (!pass) { if (s.turn > 12.f && s.turn < 46.f && high > e->size * 0.01f) { if (s.smooth) soft++; else faceted++; } }
        // Drawn flat, a row of like faces that goes round in more than eight is a round thing too; where all is drawn so, it is meant.
        const bool ring = !s.smooth && s.out && s.turn > 14.f && s.turn < 33.f && high > other * 0.93f;
        if (!pass) continue;
        // Of a round outline the sides are much alike; a narrow one between two wide is the bevel of a block.
        if (s.turn < 15.f || s.turn > 62.f || high < other * 0.42f) continue;
        if (!(lit_round(e, i, f, &s) || (ring && faceted < soft * 2))) continue;
        const float off = high / 2.f * tanf(to_radians(s.turn / 4.f));
        if (off < e->size * 0.0016f) continue;
        Round *r = &AT(by, p);
        const float w = s.long_;
        r->n++;
        r->sum += w;
        r->turn += s.turn * w;
        r->high += high * w;
        if (off * s.long_ > r->off) { r->off = off * s.long_; r->edge = (uint32_t)i; r->tri = AT(e->px, f[0]) ? f[0] : f[1]; }
    }
    size_t best = SIZE_MAX, many = 0;
    float worst = 0.f;
    for (size_t i = 0; i < by.n; i++) {
        const Round *r = &by.p[i];
        if (r->n < 4 || e->pieces.p[i].px * 400 < e->all) continue;
        const float turn = r->turn / r->sum, off = r->high / r->sum / 2.f * tanf(to_radians(turn / 4.f));
        const float is = off / e->size / 0.0036f * withinf(r->sum / e->size / 0.35f, 0.f, 1.f);
        many += is > 1.f;
        if (is > worst) { worst = is; best = i; }
    }
    glance_number(e, GLANCE_CORNERS, worst * 0.36f, 0.36f, "% of its size that a round outline is off at its corners");
    // Nothing from afar: then close by.
    if (worst < 1.f) few_sides(e);
    if (best == SIZE_MAX || worst < 1.f) return;
    const Round *r = &by.p[best];
    const float turn = r->turn / r->sum, off = r->high / r->sum / 2.f * tanf(to_radians(turn / 4.f));
    const Edge x = AT(e->edges.ends, r->edge);
    const GlancePiece *q = &e->pieces.p[best];
    glance_found(e, GLANCE_CORNERS, worst, (float)q->px / (float)or1(e->all), glance_part(e, r->tri), TELL("light goes round it smoothly, and its outline has corners: %.0f degrees at an edge, %s off a true curve%s", (double)turn, glance_long(m, off), many > 1 ? TELL("; so are %zu more", many - 1) : ""),
        mul(add(AT(e->whole.at, x.v[0]), AT(e->whole.at, x.v[1])), .5f), leastf(len(sub(q->hi, q->lo)) * 0.4f, e->size * 0.3f), glance_side(e, r->tri));
}

// ---- sharp: edges that stand out and have no width at all
/// Whether the picture of the relief rounds the edge that the shape does not.
static bool rounded(const Glance *e, uint32_t t, V3 at, float in) {
    V3 lab, smooth, way;
    const V3 n = unit(glance_out(e->s, t)), to = sub(glance_middle(e->s, t), at);
    (void)n;
    return glance_read(e, t, add(at, mul(unit(to), in)), &lab, &smooth, &way) && glance_turn(smooth, way) > 9.f;
}
static void sharp(Glance *e) {
    Mem *m = e->m;
    const float thin = e->size * 0.03f;
    double none = 0., some = 0., long_ = 0.;
    // How many edges there are for the eye: those that go on into each other are one, however many pieces a round rim is of.
    Ids up = {0}, last = {0};
    SIZED(m, up, e->edges.ends.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    SIZED(m, last, e->whole.at.n * 3);
    FILL(last, SEE_NONE);
    size_t n = 0, best = SIZE_MAX;
    float most_ = 0.f;
    uint32_t tri = 0;
    for (size_t i = 0; i < e->edges.ends.n; i++) {
        uint32_t f[2];
        const Side s = side_of(e, i, f);
        if (!s.two || !s.out || s.turn < 8.f || !shows(e, f)) continue;
        // A strip between two faces that takes the turn in two or more steps is what rounds an edge.
        const float small = leastf(s.high[0], s.high[1]);
        const bool narrow = s.turn < 60.f && small < thin && s.long_ > small * 2.f && mostf(s.high[0], s.high[1]) > small * 2.f;
        const double w = (double)(s.long_ * leastf(s.turn, 90.f) / 90.f);
        if (narrow) { some += w; continue; }
        if (s.smooth || s.turn < 45.f || s.turn > 130.f || small < e->size * 0.012f) continue;
        const Edge x = AT(e->edges.ends, i);
        const V3 at = mul(add(AT(e->whole.at, x.v[0]), AT(e->whole.at, x.v[1])), .5f);
        if (rounded(e, f[0], at, e->size * 0.001f) || rounded(e, f[1], at, e->size * 0.001f)) { some += w; continue; }
        none += w;
        long_ += (double)s.long_;
        n++;
        for (int c = 0; c < 2; c++) {
            const uint32_t v = x.v[c];
            const V3 to = unit(sub(AT(e->whole.at, x.v[1 - c]), AT(e->whole.at, v)));
            for (size_t k = 0; k < 3; k++) {
                uint32_t *l = &AT(last, (size_t)v * 3 + k);
                if (*l == SEE_NONE) { *l = (uint32_t)i; break; }
                const Edge y = AT(e->edges.ends, *l);
                const V3 on = unit(sub(AT(e->whole.at, y.v[0] == v ? y.v[1] : y.v[0]), AT(e->whole.at, v)));
                if (dot(to, on) > -0.75f) continue;
                uint32_t a = (uint32_t)i, b = *l;
                while (up.p[a] != a) a = up.p[a];
                while (up.p[b] != b) b = up.p[b];
                if (a != b) { up.p[a < b ? b : a] = a < b ? a : b; n--; }
            }
        }
        const float much = s.long_ * leastf((float)(AT(e->px, f[0]) + AT(e->px, f[1])) + 1.f, 400.f);
        if (much > most_) { most_ = much; best = i; tri = AT(e->px, f[0]) ? f[0] : f[1]; }
    }
    const float share_ = none + some > 0. ? (float)(none / (none + some)) : 0.f, long_by = (float)long_ / e->size, is = share_ * withinf(long_by / 5.f, 0.f, 1.f) * withinf((float)n / 12.f, 0.f, 1.f);
    glance_number(e, GLANCE_SHARP, is, 0.72f, "of the length of its outer edges has no width");
    if (best == SIZE_MAX) return;
    const Edge x = AT(e->edges.ends, best);
    glance_found(e, GLANCE_SHARP, is / 0.72f, share_ * 0.3f, glance_part(e, tri), TELL("every edge alike is cut to nothing: %.0f %% of %s of outer edges have no width, so none of them catches light", (double)(share_ * 100.f), glance_long(m, (float)long_)),
        mul(add(AT(e->whole.at, x.v[0]), AT(e->whole.at, x.v[1])), .5f), e->size * 0.1f, glance_side(e, tri));
}

void glance_form(Glance *e) { blank(e); corners(e); sharp(e); }
