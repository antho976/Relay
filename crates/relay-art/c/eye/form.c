// What of a shape a stranger finds poor: flats with nothing on them, corners on what is meant to be round, edges cut to nothing.
#include "eye/in.h"

// ---- blank: a flat that goes on with no edge, no relief and no change of colour on it
typedef struct { uint32_t n, seed; V3 lab; float far, tone; size_t deep; } Flat;
static void blank(Glance *e) {
    Mem *m = e->m;
    enum { W = GLANCE_SIDE };
    Flat best = {0};
    size_t of = 0;
    float worst = 0.f;
    Ids stack = {0};
    for (size_t i = 0; i < GLANCE_VIEWS; i++) {
        const GlanceView *v = &e->view[i];
        Flags done = {0}, off = {0};
        if (!v->n) continue;
        SIZED(m, done, v->at.n);
        FILL(done, 0);
        SIZED(m, off, v->at.n);
        Flat most_ = {0};
        for (size_t s = 0; s < v->at.n; s++) {
            if (AT(done, s) || !AT(v->stuff, s)) continue;
            Flat f = {.seed = (uint32_t)s};
            const V3 n = AT(v->way, s);
            const float light = AT(v->lab, s).c[0];
            double sum[3] = {0., 0., 0.}, two = 0.;
            stack.n = 0;
            done.p[s] = 1;
            PUSH(m, stack, (uint32_t)s);
            while (stack.n) {
                const size_t p = stack.p[--stack.n], x = p % W, y = p / W;
                f.n++;
                for (int k = 0; k < 3; k++) sum[k] += (double)v->lab.p[p].c[k];
                two += (double)(v->lab.p[p].c[0] * v->lab.p[p].c[0]);
                const float wide_ = see_pixel(&v->cam, W, v->seen.z.p[p]);
                for (int w = 0; w < 4; w++) {
                    if ((w == 0 && !x) || (w == 1 && x + 1 >= W) || (w == 2 && !y) || (w == 3 && y + 1 >= W)) continue;
                    const size_t q = w == 0 ? p - 1 : w == 1 ? p + 1 : w == 2 ? p - W : p + W;
                    if (done.p[q] || !v->stuff.p[q]) continue;
                    // The same plane: as it looks, and as it lies.
                    if (dot(n, v->way.p[q]) < 0.9945f || fabsf(dot(sub(v->at.p[q], v->at.p[p]), v->flat.p[p])) > wide_ * 0.5f) continue;
                    if (fabsf(v->lab.p[q].c[0] - light) > 0.03f || glance_far(v->lab.p[q], v->lab.p[p]) > 0.03f) continue;
                    done.p[q] = 1;
                    PUSH(m, stack, (uint32_t)q);
                }
            }
            if (f.n > most_.n) {
                most_ = f;
                for (int k = 0; k < 3; k++) most_.lab.c[k] = (float)(sum[k] / (double)f.n);
                most_.tone = sqrtf(mostf((float)(two / (double)f.n) - most_.lab.c[0] * most_.lab.c[0], 0.f));
            }
        }
        const float share_ = (float)most_.n / (float)v->n;
        if (share_ < 0.08f) continue;
        // How far into it one can go: a long thin one is a strip.
        const V3 n = AT(v->way, most_.seed);
        const float light = AT(v->lab, most_.seed).c[0];
        FILL(done, 0);
        FILL(off, 1);
        stack.n = 0;
        PUSH(m, stack, most_.seed);
        done.p[most_.seed] = 1;
        while (stack.n) {
            const size_t p = stack.p[--stack.n], x = p % W, y = p / W;
            const float wide_ = see_pixel(&v->cam, W, v->seen.z.p[p]);
            off.p[p] = 0;
            for (int w = 0; w < 4; w++) {
                if ((w == 0 && !x) || (w == 1 && x + 1 >= W) || (w == 2 && !y) || (w == 3 && y + 1 >= W)) continue;
                const size_t q = w == 0 ? p - 1 : w == 1 ? p + 1 : w == 2 ? p - W : p + W;
                if (done.p[q] || !v->stuff.p[q] || dot(n, v->way.p[q]) < 0.9945f || fabsf(dot(sub(v->at.p[q], v->at.p[p]), v->flat.p[p])) > wide_ * 0.5f || fabsf(v->lab.p[q].c[0] - light) > 0.03f || glance_far(v->lab.p[q], v->lab.p[p]) > 0.03f) continue;
                done.p[q] = 1;
                PUSH(m, stack, (uint32_t)q);
            }
        }
        Floats far = {0};
        Ids to = {0};
        subject_far(m, off.p, W, W, e->threads, &far, &to);
        for (size_t k = 0; k < far.n; k++) if (far.p[k] > most_.far) { most_.far = far.p[k]; most_.deep = k; }
        const float deep = most_.far / (0.47f * (float)W), is = share_ * withinf(deep / 0.16f, 0.f, 1.f);
        if (is > worst) { worst = is; best = most_; of = i; }
    }
    glance_number(e, GLANCE_BLANK, worst, 0.24f, "of what is seen from one side is one bare flat");
    if (worst <= 0.f) return;
    const GlanceView *v = &e->view[of];
    const V3 at = AT(v->at, best.deep);
    const float wide_ = see_pixel(&v->cam, W, AT(v->seen.z, best.deep));
    const char *part = glance_part(e, AT(v->seen.tri, best.deep));
    glance_found(e, GLANCE_BLANK, worst / 0.24f, (float)best.n / (float)v->n, part, TELL("a bare flat, some %s across, is %.0f %% of all that is seen from here: no edge, no relief, its light and dark %.1f %% apart", glance_long(m, 2.f * best.far * wide_), (double)(100.f * (float)best.n / (float)v->n), (double)(best.tone * 200.f)),
        at, best.far * wide_, of);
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
        const bool ring = !s.smooth && s.out && s.turn > 14.f && s.turn < 41.f && high > other * 0.93f;
        if (!pass) continue;
        if (!(s.smooth || (ring && faceted < soft * 2)) || s.turn < 15.f || s.turn > 62.f) continue;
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
        if (!r->n || e->pieces.p[i].px * 400 < e->all) continue;
        const float turn = r->turn / r->sum, off = r->high / r->sum / 2.f * tanf(to_radians(turn / 4.f));
        const float is = off / e->size / 0.0028f * withinf(r->sum / e->size / 0.35f, 0.f, 1.f);
        many += is > 1.f;
        if (is > worst) { worst = is; best = i; }
    }
    glance_number(e, GLANCE_CORNERS, worst * 0.28f, 0.28f, "% of its size that a round outline is off at its corners");
    if (best == SIZE_MAX) return;
    const Round *r = &by.p[best];
    const float turn = r->turn / r->sum, off = r->high / r->sum / 2.f * tanf(to_radians(turn / 4.f));
    const Edge x = AT(e->edges.ends, r->edge);
    const GlancePiece *q = &e->pieces.p[best];
    glance_found(e, GLANCE_CORNERS, worst, (float)q->px / (float)or1(e->all), glance_part(e, r->tri), TELL("round, and its outline has corners: it turns by %.0f degrees at each edge, %.0f to a full round, and is %s off a true curve%s", (double)turn, (double)roundf(360.f / turn), glance_long(m, off), many > 1 ? TELL("; so are %zu more", many - 1) : ""),
        mul(add(AT(e->whole.at, x.v[0]), AT(e->whole.at, x.v[1])), .5f), leastf(len(sub(q->hi, q->lo)) * 0.4f, e->size * 0.3f), SIZE_MAX);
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
    size_t n = 0, best = SIZE_MAX;
    float most_ = 0.f;
    uint32_t tri = 0;
    for (size_t i = 0; i < e->edges.ends.n; i++) {
        uint32_t f[2];
        const Side s = side_of(e, i, f);
        if (!s.two || !s.out || s.turn < 8.f || !shows(e, f)) continue;
        const bool narrow = (s.high[0] < thin && s.long_ > s.high[0] * 2.f) || (s.high[1] < thin && s.long_ > s.high[1] * 2.f);
        const double w = (double)(s.long_ * leastf(s.turn, 90.f) / 90.f);
        if (narrow || s.smooth) { if (narrow) some += w; continue; }
        if (s.turn < 45.f || s.turn > 130.f || s.high[0] < thin || s.high[1] < thin) continue;
        const Edge x = AT(e->edges.ends, i);
        const V3 at = mul(add(AT(e->whole.at, x.v[0]), AT(e->whole.at, x.v[1])), .5f);
        if (rounded(e, f[0], at, e->size * 0.001f) || rounded(e, f[1], at, e->size * 0.001f)) { some += w; continue; }
        none += w;
        long_ += (double)s.long_;
        n++;
        const float much = s.long_ * leastf((float)(AT(e->px, f[0]) + AT(e->px, f[1])) + 1.f, 400.f);
        if (much > most_) { most_ = much; best = i; tri = AT(e->px, f[0]) ? f[0] : f[1]; }
    }
    const float share_ = none + some > 0. ? (float)(none / (none + some)) : 0.f, long_by = (float)long_ / e->size, is = share_ * withinf(long_by / 5.f, 0.f, 1.f) * withinf((float)n / 16.f, 0.f, 1.f);
    glance_number(e, GLANCE_SHARP, is, 0.75f, "of the length of its outer edges has no width");
    if (best == SIZE_MAX) return;
    const Edge x = AT(e->edges.ends, best);
    glance_found(e, GLANCE_SHARP, is / 0.75f, share_ * 0.3f, glance_part(e, tri), TELL("every edge alike is cut to nothing: %.0f %% of %s of outer edges have no width, so none of them catches light", (double)(share_ * 100.f), glance_long(m, (float)long_)),
        mul(add(AT(e->whole.at, x.v[0]), AT(e->whole.at, x.v[1])), .5f), e->size * 0.1f, SIZE_MAX);
}

void glance_form(Glance *e) { blank(e); corners(e); sharp(e); }
