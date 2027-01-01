#include <float.h>
#include "keys/keys.h"

// A gait for however many legs a body has. Where it goes is a line on the ground (straight, round, through points); each foot is put down where its
// home will be in the middle of its stay, and stays there; the body is carried over them, its weight over those that stand. When each foot comes
// down follows from how long each is down, as in animals: with more than half of the time on the ground a wave runs along each side, which is a
// lizard's walk on four and an ant's three and three on six; one leg, or none, hops.

#define FALL 9.81
typedef struct { V3 at; double yaw, from, to, mid, rise; } Stay_;    // one foot down at a place: from when to when; rise: how high it goes after it
LIST(Stay_, Stays_);
typedef struct { size_t row; double lands; V3 home, toe; float long_, high; bool stiff; Stays_ stays; } Leg_;      // toe: from the joint its bones above bring to its place to its end; long_: of those bones
LIST(Leg_, Legs_);
typedef struct { double far; V2 at; double yaw; } OnLine;
LIST(OnLine, Lines);
typedef struct {
    const RWalk *w; const Figure *f; KeysBody b; Mem *m;
    Legs_ legs;
    double cycle, stand, speed, lift, bob, sway, high, whole, ramp, air;      // ramp: how long it takes to be at its speed; air: how high it flies
    bool hop, bare, moves, starts, stops, looped, flat;                       // bare: it has no legs and hops on its own end; moves: over the ground
    Lines line;                 // a path's points, close together
    double curve, aside;        // radians a metre; the way it goes, from the way it faces
    size_t beats;
    Land land;
} Gait;

static bool one_of(const char *w, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (!strcmp(w, all[i])) return true; return false; }
#define ONE_OF(name, ...) one_of((name), (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))

// ---- where it is
static double gone_by(const Gait *g, double t) {
    const double r = g->ramp, v = g->speed;
    if (g->starts && t < 0.) t = 0.;
    if (g->stops && t > g->whole) t = g->whole;
    double far = v * t;
    if (g->starts) far -= v * (t < r ? t - r * (t / r) * (t / r) * (t / r) * (1. - 0.5 * t / r) : r * 0.5);
    if (g->stops && t > g->whole - r) { const double x = 1. - (g->whole - t) / r; far -= v * r * (x * x * x * (1. - 0.5 * x)); }
    return far;
}
static double pace_at(const Gait *g, double t) { const double e = 0.01 * g->cycle; return g->speed > 0. ? clamp01((gone_by(g, t + e) - gone_by(g, t - e)) / (2. * e * g->speed)) : 1.; }
static OnLine on_line(const Gait *g, double t) {
    const double s = gone_by(g, t);
    OnLine o = {.far = s};
    if (g->line.n > 1) {
        size_t a = 0, b = g->line.n - 1;
        while (b - a > 1) { const size_t mid = (a + b) / 2; if (g->line.p[mid].far <= s) a = mid; else b = mid; }
        const OnLine *p = &g->line.p[a], *q = &g->line.p[b];
        const double x = clamp01((s - p->far) / most(q->far - p->far, 1e-9));
        for (int k = 0; k < 2; k++) o.at.c[k] = (float)((double)p->at.c[k] + (double)(q->at.c[k] - p->at.c[k]) * x);
        o.yaw = p->yaw + (q->yaw - p->yaw) * x;
        return o;
    }
    const double k = g->curve, a = g->aside;
    double ahead = s, left = 0.;
    if (fabs(k) > 1e-9) { ahead = sin(k * s) / k; left = (1. - cos(k * s)) / k; }
    o.at = (V2){{(float)(left * cos(a) + ahead * sin(a)), (float)(left * sin(a) - ahead * cos(a))}};
    o.yaw = k * s;
    return o;
}
static V3 round_z(double yaw, V3 p) { const float c = (float)cos(yaw), s = (float)sin(yaw); return v3(p.c[0] * c - p.c[1] * s, p.c[0] * s + p.c[1] * c, p.c[2]); }
static float ground_at(const Gait *g, float x, float y, float near) {
    if (g->land.scene) { float z; return ground_high(&g->land, x, y, near + 0.8f * (float)g->high, &z) ? z : near; }
    if (g->flat) return 0.f;
    // A slope is a plane through where it began.
    const V3 n = quat_turn(g->land.tilt, ZWAY);
    return -(n.c[0] * x + n.c[1] * y) / n.c[2];
}
static V3 home_at(const Gait *g, const Leg_ *l, double t, double *yaw) {
    const OnLine o = on_line(g, t);
    const V3 h = round_z(o.yaw, l->home);
    *yaw = o.yaw;
    return v3(o.at.c[0] + h.c[0], o.at.c[1] + h.c[1], 0.f);
}

// ---- which foot when
static double wrap(double x) { x = fmod(x, 1.); return x < 0. ? x + 1. : x; }
/// Left and right in pairs from behind to ahead: which legs stand across from each other. False: they stand round it, as a star's do.
static bool in_pairs(const Gait *g, Ats *left, Ats *right) {
    Mem *m = g->m;
    float wide = 0.f;
    for (size_t i = 0; i < g->legs.n; i++) wide = mostf(wide, hypotf(g->legs.p[i].home.c[0], g->legs.p[i].home.c[1]));
    for (size_t i = 0; i < g->legs.n; i++) PUSH(m, *(g->legs.p[i].home.c[0] >= 0.f ? left : right), i);
    if (left->n != right->n) return false;
    for (int side = 0; side < 2; side++) { Ats *a = side ? right : left; for (size_t i = 1; i < a->n; i++) for (size_t k = i; k && g->legs.p[a->p[k]].home.c[1] > g->legs.p[a->p[k - 1]].home.c[1]; k--) { const size_t x = a->p[k]; a->p[k] = a->p[k - 1]; a->p[k - 1] = x; } }
    for (size_t i = 0; i < left->n; i++) {
        const V3 a = g->legs.p[left->p[i]].home, b = g->legs.p[right->p[i]].home;
        if (hypotf(a.c[0] + b.c[0], a.c[1] - b.c[1]) > 0.4f * wide || a.c[0] < 0.04f * wide) return false;
    }
    return true;
}
static void steps_of(Gait *g, const char *how) {
    const size_t n = g->legs.n;
    Ats left = {0}, right = {0};
    if (g->hop) { for (size_t i = 0; i < n; i++) g->legs.p[i].lands = 0.; return; }
    if (n == 2) { g->legs.p[0].lands = 0.; g->legs.p[1].lands = 0.5; if (g->legs.p[0].home.c[0] < g->legs.p[1].home.c[0]) { g->legs.p[0].lands = 0.5; g->legs.p[1].lands = 0.; } return; }
    if (n > 3 && in_pairs(g, &left, &right)) {
        // A foot leaves as the one behind it comes down.
        const double after = !strcmp(how, "trot") ? 0.5 : !strcmp(how, "pace") ? 0. : 1. - g->stand;
        for (size_t i = 0; i < left.n; i++) { g->legs.p[left.p[i]].lands = wrap((double)i * after); g->legs.p[right.p[i]].lands = wrap((double)i * after + 0.5); }
        return;
    }
    // Round it, each as far as may be from the one before.
    Ats round = {0};
    for (size_t i = 0; i < n; i++) PUSH(g->m, round, i);
    #define ANGLE(i) atan2f(g->legs.p[i].home.c[1], g->legs.p[i].home.c[0])
    for (size_t i = 1; i < n; i++) for (size_t k = i; k && ANGLE(round.p[k]) < ANGLE(round.p[k - 1]); k--) { const size_t x = round.p[k]; round.p[k] = round.p[k - 1]; round.p[k - 1] = x; }
    #undef ANGLE
    size_t by = n / 2;
    for (; by > 1; by--) { size_t a = by, b = n; while (b) { const size_t r = a % b; a = b; b = r; } if (a == 1) break; }
    for (size_t i = 0; i < n; i++) g->legs.p[round.p[i]].lands = (double)(i * (by ? by : 1) % n) / (double)n;
}
static bool all_stiff(const Gait *g) { bool all = g->legs.n > 0; for (size_t i = 0; i < g->legs.n; i++) all &= g->legs.p[i].stiff; return all; }
/// How far a foot can go to and fro under a body let down a little, so that its leg is never out.
static double can_go(const Gait *g, const Leg_ *l) {
    const KeysRow *r = &g->b.rows.p[l->row];
    const float down = l->high + l->toe.c[2] - 0.08f * (float)g->high;
    if (l->stiff) return 0.5 * (double)l->long_;
    const V3 way = v3((float)sin(g->aside), (float)-cos(g->aside), 0.f), out = v3(l->home.c[0] - l->toe.c[0] - r->root.c[0], l->home.c[1] - l->toe.c[1] - r->root.c[1], 0.f);
    double far = 0.;
    for (int i = 1; i <= 60; i++) {
        const double d = (double)l->long_ * 0.03 * (double)i;
        bool ok = true;
        for (int k = -1; k <= 1; k += 2) { const V3 q = add(out, mul(way, (float)(d / 2. * k))); const float is = sqrtf(dot(q, q) + down * down); ok &= is < 0.965f * l->long_; }
        if (!ok) break;
        far = d;
    }
    return most(far, 0.06 * (double)l->long_);
}
static bool line_of(Gait *g, D2s path, const char **why) {
    V2s p = {0};
    PUSH(g->m, p, (V2){{0.f, 0.f}});
    for (size_t i = 0; i < path.n; i++) {
        const V2 q = {{(float)path.p[i].c[0], (float)path.p[i].c[1]}}, was = p.p[p.n - 1];
        if (hypotf(q.c[0] - was.c[0], q.c[1] - was.c[1]) > 1e-3f) PUSH(g->m, p, q);
    }
    if (p.n < 2) { *why = "walk() `path` goes nowhere: its points are where it stands"; return false; }
    double far = 0., yaw = 0.;
    enum { EACH = 24 };
    for (size_t i = 0; i + 1 < p.n; i++) {
        V2 t[2];
        const float l = hypotf(p.p[i + 1].c[0] - p.p[i].c[0], p.p[i + 1].c[1] - p.p[i].c[1]);
        for (size_t e = 0; e < 2; e++) {
            const size_t k = i + e;
            // It sets out as it faces, and goes through each point as the two beside it lie.
            V2 d = k == 0 ? (V2){{0.f, -1.f}} : k + 1 < p.n ? (V2){{p.p[k + 1].c[0] - p.p[k - 1].c[0], p.p[k + 1].c[1] - p.p[k - 1].c[1]}} : (V2){{p.p[k].c[0] - p.p[k - 1].c[0], p.p[k].c[1] - p.p[k - 1].c[1]}};
            const float h = hypotf(d.c[0], d.c[1]);
            t[e] = h > 1e-6f ? (V2){{d.c[0] / h * l, d.c[1] / h * l}} : (V2){{0.f, 0.f}};
        }
        for (int s = i ? 1 : 0; s <= EACH; s++) {
            const float x = (float)s / (float)EACH, x2 = x * x, x3 = x2 * x;
            OnLine o = {0};
            float v[2];
            for (int k = 0; k < 2; k++) {
                const float a = p.p[i].c[k], b = p.p[i + 1].c[k];
                o.at.c[k] = (2.f * x3 - 3.f * x2 + 1.f) * a + (x3 - 2.f * x2 + x) * t[0].c[k] + (3.f * x2 - 2.f * x3) * b + (x3 - x2) * t[1].c[k];
                v[k] = (6.f * x2 - 6.f * x) * a + (3.f * x2 - 4.f * x + 1.f) * t[0].c[k] + (6.f * x - 6.f * x2) * b + (3.f * x2 - 2.f * x) * t[1].c[k];
            }
            if (g->line.n) { const V2 was = g->line.p[g->line.n - 1].at; far += (double)hypotf(o.at.c[0] - was.c[0], o.at.c[1] - was.c[1]); }
            if (hypotf(v[0], v[1]) > 1e-6f) { double now = atan2((double)v[0], (double)-v[1]); while (now - yaw > PId) now -= TAUd; while (now - yaw < -PId) now += TAUd; yaw = now; }
            o.far = far;
            o.yaw = yaw;
            PUSH(g->m, g->line, o);
        }
    }
    return true;
}
/// Which of a walk's numbers is none, or endless, in words; NULL where each is a number. A recipe has none such (star/host.c), another caller may: of
/// one of them no foot would ever come down.
static const char *no_number(Mem *m, const RWalk *w) {
    const struct { const char *name; double is; } all[] = {{"speed", w->speed}, {"narrow", w->narrow}, {"crouch", w->crouch}, {"turn", w->turn}, {"way", w->way}, {"slope", w->slope.c[0]}, {"slope", w->slope.c[1]}};
    const struct { const char *name; RRealOpt is; } may[] = {{"stand", w->stand}, {"lift", w->lift}, {"bob", w->bob}, {"sway", w->sway}, {"twist", w->twist}, {"swing", w->swing}, {"lean", w->lean}};
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) if (!isfinite(all[i].is)) return rig_words(m, "walk() `%s` is no number, or has no end", all[i].name);
    for (size_t i = 0; i < sizeof may / sizeof *may; i++) if (may[i].is.is && !isfinite(may[i].is.v)) return rig_words(m, "walk() `%s` is no number, or has no end", may[i].name);
    for (size_t i = 0; i < w->path.n; i++) if (!isfinite(w->path.p[i].c[0]) || !isfinite(w->path.p[i].c[1])) return rig_words(m, "walk() `path`: point %zu is no number, or has no end", i + 1);
    for (size_t i = 0; i < w->legs.n; i++) if (!isfinite(w->legs.p[i].b)) return rig_words(m, "walk() `legs`: when %s lands is no number, or has no end", member_text(m, w->legs.p[i].a));
    return NULL;
}
/// All that does not hang on how long the clip is.
static bool gait_of(Mem *m, const Figure *f, const RWalk *w, NearAsk near, Gait *g, const char **why) {
    (void)near;
    *g = (Gait){.w = w, .f = f, .m = m, .b = keys_body(m, f), .speed = w->speed, .aside = dto_radians(w->way), .starts = w->start.is, .stops = w->stop.is};
    const KeysBody *b = &g->b;
    const char *no = no_number(m, w);
    if (no) { *why = no; return false; }
    // As call/clip.c has it, for who comes by another way.
    if (w->stand.is && !(w->stand.v >= 0.1 && w->stand.v <= 0.95)) { *why = "walk() `stand` is the share of the cycle a foot is down, 0.1 to 0.95"; return false; }
    if (w->lift.is && !(w->lift.v >= 0. && w->lift.v <= 0.6)) { *why = rig_words(m, "walk() `lift` is how many metres a foot rises, .05 in a walk and .2 in a run, not %g", w->lift.v); return false; }
    if (f->joints.n < 2) { *why = "walk() found no foot_l; name the feet with legs={\"foot\": when}"; return false; }
    const char *how = w->gait.is ? member_text(m, w->gait.v) : "";
    if (*how && !ONE_OF(how, "walk", "trot", "pace", "crawl", "hop", "leap", "amble")) { *why = rig_words(m, "walk(gait=\"%s\") is for a beast's four legs; on any legs: walk, trot (half and half), pace (side by side), crawl (one by one), hop (all at once), or legs= says when each foot comes down", how); return false; }
    if (w->style.is || w->stance.is || w->load.is) { *why = "walk() `style`, `stance` and `kg` are for a body with a pelvis, two feet and arms; this one takes speed, cycles, gait, legs, stand, lift, bob, sway, lean, crouch, turn, path, way, slope, over"; return false; }
    #define LEG(r_, when) do { const KeysRow *row_ = &b->rows.p[r_]; Leg_ l_ = {.row = (r_), .lands = (when), .home = v3(row_->tip.c[0], row_->tip.c[1], 0.f), .high = row_->root.c[2] - row_->tip.c[2]}; PUSH(m, g->legs, l_); } while (0)
    for (size_t i = 0; i < w->legs.n; i++) {
        KeysRows rows;
        if (!keys_find(m, b, member_text(m, w->legs.p[i].a), &rows, why)) return false;
        for (size_t k = 0; k < rows.n; k++) {
            size_t r = 0;
            while (r < b->rows.n && (b->rows.p[r].trunk || b->rows.p[r].bones.p[0] != rows.p[k].bones.p[0])) r++;
            if (r == b->rows.n) { *why = rig_words(m, "walk() `legs`: %s is no leg", rows.p[k].name); return false; }
            LEG(r, wrap(w->legs.p[i].b));
        }
    }
    if (!w->legs.n) for (size_t i = 0; i < b->legs.n; i++) LEG(b->legs.p[i], 0.);
    #undef LEG
    const size_t n = g->legs.n;
    if (n > 64) { *why = rig_words(m, "walk() found %zu legs; it goes on 64 at most: say which with legs=", n); return false; }
    g->bare = !n;
    double high = 0., longest = 0.;
    for (size_t i = 0; i < n; i++) {
        Leg_ *l = &g->legs.p[i];
        const KeysRow *r = &b->rows.p[l->row];
        const size_t many = r->foot && r->foot < r->bones.n ? r->foot : r->bones.n;
        V3 was = r->root;
        for (size_t k = 1; k <= many; k++) { const V3 at = k < r->bones.n ? AT(b->rest, r->bones.p[k]).t : r->tip; l->long_ += len(sub(at, was)); was = at; }
        // What of it is foot is turned as it stands, and only what is above that reaches.
        if (many < r->bones.n) l->toe = sub(r->tip, was);
        l->stiff = many < 2;
        high += (double)l->high / (double)n;
        longest = most(longest, (double)l->long_);
        if (!(l->long_ > 1e-4f)) { *why = rig_words(m, "walk(): %s has no length", r->name); return false; }
    }
    // Legs that do not bend cannot be drawn up: a body rocks from those of one side onto those of the other, or hops where it has no sides.
    Ats left = {0}, right = {0};
    const bool stiff = all_stiff(g), sides = stiff && n % 2 == 0 && in_pairs(g, &left, &right);
    if (stiff && !*how && !w->legs.n) { how = sides ? "pace" : "hop"; if (sides && !w->stand.is) g->stand = 0.52; }
    g->hop = n < 2 || ONE_OF(how, "hop", "leap");
    g->high = n ? most(high, 0.35 * longest) : 0.6 * (double)b->size;
    g->high = most(g->high, 1e-3);
    if (n && w->narrow != 0.75) for (size_t i = 0; i < n; i++) g->legs.p[i].home.c[0] *= (float)(w->narrow / 0.75);
    const double fast = w->speed * w->speed / (FALL * g->high);
    double can = 1e9;
    for (size_t i = 0; i < n; i++) can = least(can, can_go(g, &g->legs.p[i]));
    if (g->hop) {
        g->stand = w->stand.is ? w->stand.v : 0.42;
        double up = w->lift.is ? w->lift.v : least(0.18 * g->high * (1. + 0.6 * least(sqrt(fast), 1.5)), 0.5 * g->high);
        if (up < 0.002 * g->high) up = 0.002 * g->high;
        g->cycle = sqrt(8. * up / FALL) / (1. - g->stand);
        if (n && w->speed * g->cycle * g->stand > can) g->cycle = can / (w->speed * g->stand);
    } else {
        if (g->stand <= 0.) g->stand = w->stand.is ? w->stand.v : !strcmp(how, "crawl") ? most(1. - 1. / (double)n, 0.75) : !strcmp(how, "trot") ? 0.52 : within(0.80 - 0.30 * pow(fast, 0.35), n == 2 ? 0.36 : n == 3 ? 0.6 : 0.42, 0.80);
        double stay = 2.3 * g->high * pow(fast, 0.3) * g->stand;
        // Many legs behind each other: none steps on the next one's foot.
        for (size_t i = 0; n > 4 && i < n; i++) for (size_t k = 0; k < i; k++) {
            const V3 a = g->legs.p[i].home, c = g->legs.p[k].home;
            if ((a.c[0] >= 0.f) == (c.c[0] >= 0.f)) can = least(can, most(0.85 * (double)hypotf(a.c[0] - c.c[0], a.c[1] - c.c[1]), 0.3 * longest));
        }
        stay = least(stay, can);
        g->cycle = stay / (g->stand * w->speed);
    }
    steps_of(g, how);
    if (w->legs.n) for (size_t i = 0, q = 0; i < w->legs.n; i++) { KeysRows rows; if (!keys_find(m, b, member_text(m, w->legs.p[i].a), &rows, why)) return false; for (size_t k = 0; k < rows.n; k++) AT(g->legs, q++).lands = wrap(w->legs.p[i].b); }
    g->land = ground_slope(w->slope);
    g->flat = ground_flat(&g->land);
    return !w->path.n || line_of(g, w->path, why);
}
static double slow_of(const Gait *g) { return (double)(g->starts + g->stops); }
bool keys_takes(Mem *mem, const Figure *f, const RWalk *w, NearAsk near, double *seconds, const char **why) {
    Mem own;
    Gait g;
    const char *said = "";
    mem_open(&own);
    const bool ok = gait_of(&own, f, w, near, &g, &said);
    if (!ok) *why = rig_words(mem, "%s", said);
    else if (g.line.n) { const double all = g.line.p[g.line.n - 1].far / w->speed + 0.3 * g.cycle * slow_of(&g); *seconds = most(round(all / g.cycle), 1. + slow_of(&g)) * g.cycle; }
    else *seconds = (double)w->cycles * g.cycle;
    mem_close(&own);
    return ok;
}

// ---- the plan of a clip
static double risen(double x) { return sin(PId * pow(x, 0.8)); }
/// Every stay of a foot in the clip, and one before and after it.
static void plan_leg(Gait *g, Leg_ *l) {
    const double c = g->cycle, down = g->stand * c, up = c - down;
    const int64_t first = (int64_t)floor(-l->lands) - 2, last = (int64_t)ceil(g->whole / c - l->lands) + 1;
    float near = 0.f;
    for (int64_t k = first; k <= last; k++) {
        Stay_ s = {.from = ((double)k + l->lands) * c};
        s.to = s.from + down;
        s.mid = s.from + down / 2.;
        // Out of standing a step that would be half done is not begun, or is made in what is left of it; and so at the end.
        if (g->starts && s.to <= 0.) { if (s.to + up < 0.5 * up) continue; s.mid = -1e9; s.from = -1e9; if (s.to < 0.) s.to = 0.; }
        else if (g->starts && s.from < 0.5 * up) { s.from = -1e9; s.mid = -1e9; }
        if (g->stops && s.from >= g->whole) { if (s.from - g->whole > 0.5 * up || (l->stays.n && l->stays.p[l->stays.n - 1].to >= g->whole)) continue; s.from = g->whole; s.mid = 1e9; }
        else if (g->stops && s.to > g->whole - 0.5 * up) { s.to = 1e9; s.mid = 1e9; }
        if (l->stays.n && l->stays.p[l->stays.n - 1].to >= 1e8) break;
        const double mid = s.mid < -1e8 ? 0. : s.mid > 1e8 ? g->whole : s.mid;
        s.at = home_at(g, l, mid, &s.yaw);
        s.at.c[2] = ground_at(g, s.at.c[0], s.at.c[1], near);
        near = s.at.c[2];
        // Two that begin before it does are one.
        if (l->stays.n && l->stays.p[l->stays.n - 1].from < -1e8 && s.from < -1e8) l->stays.n--;
        PUSH(g->m, l->stays, s);
    }
    // Over what lies between two places it goes in one curve that clears all of it.
    for (size_t k = 0; k < l->stays.n; k++) {
        Stay_ *s = &l->stays.p[k];
        s->rise = g->lift;
        if (g->flat || k + 1 == l->stays.n) continue;
        const V3 a = s->at, b = l->stays.p[k + 1].at;
        for (int i = 1; i < 24; i++) {
            const double x = (double)i / 24.;
            const V3 q = lerp(a, b, (float)soft01(x));
            const double over = (double)(ground_at(g, q.c[0], q.c[1], mostf(a.c[2], b.c[2])) - q.c[2]);
            if (over > 0.01 * g->high) s->rise = most(s->rise, least((over + 0.35 * g->lift) / most(risen(x), 0.25), 0.7 * (double)l->high));
        }
    }
}
typedef struct { V3 at; double yaw; bool down; double load, up; } Foot_;     // load: how much of the body it carries; up: how far through the air it is, 0 to 1
static Foot_ foot_at(const Gait *g, const Leg_ *l, double t) {
    size_t k = 0, past = l->stays.n;
    while (past - k > 1) { const size_t mid = (k + past) / 2; if (l->stays.p[mid].from <= t + 1e-9) k = mid; else past = mid; }
    const Stay_ *s = &AT(l->stays, k);
    if (t <= s->to + 1e-9 || k + 1 == l->stays.n) {
        const double soft = 0.2 * g->stand * g->cycle, in = s->from < -1e8 ? 1. : soft01(clamp01((t - s->from) / soft)), out = s->to > 1e8 ? 1. : soft01(clamp01((s->to - t) / soft));
        return (Foot_){s->at, s->yaw, true, 0.02 + least(in, out), 0.};
    }
    const Stay_ *n = &l->stays.p[k + 1];
    const double x = clamp01((t - s->to) / most(n->from - s->to, 1e-9)), e = soft01(x);
    Foot_ o = {.at = lerp(s->at, n->at, (float)e), .yaw = s->yaw + (n->yaw - s->yaw) * e, .load = 0., .up = x};
    // Up at once and forward after, and down onto its place, not along the ground to it.
    o.at.c[2] += (float)(s->rise * risen(x));
    return o;
}
/// A row of numbers over a clip smoothed, round where it goes round.
static void evened(Mem *m, Floats *v, bool looped, double wide) {
    const int64_t n = (int64_t)v->n, r = (int64_t)place(ceil(2.5 * wide));
    if (n < 3 || wide < 0.2) return;
    // Of a very slow walk not every frame is asked: a step of a minute would take as long to even out.
    const int64_t each = (int64_t)most(floor(wide / 12.), 1.);
    Floats was = {0};
    SIZED(m, was, v->n);
    copy(was.p, v->p, v->n * sizeof *v->p);
    for (int64_t i = 0; i < n; i++) {
        double sum = 0., all = 0.;
        for (int64_t k = -(r / each) * each; k <= r; k += each) {
            const int64_t j = looped ? remi(i + k, n - 1) : i + k < 0 ? 0 : i + k > n - 1 ? n - 1 : i + k;
            const double u = (double)k / wide, by = exp(-0.5 * u * u);
            sum += (double)AT(was, j) * by;
            all += by;
        }
        v->p[i] = (float)(sum / all);
    }
}
/// In the air and pressed down where it stands, as a hop goes: how high at a time of the cycle, 0 as it lands.
static double hopped(const Gait *g, double x, double *flies) {
    const double air = (1. - g->stand) * g->cycle, v = FALL * air / 2.;
    *flies = 0.;
    x = wrap(x);
    if (x >= g->stand) { const double t = (x - g->stand) * g->cycle; return *flies = v * t - FALL * t * t / 2.; }
    const double down = v * g->stand * g->cycle / PId;
    return -down * sin(PId * x / g->stand);
}
static void events_of(Mem *mem, const Gait *g, Clip *c) {
    Events all = {0};
    for (size_t i = 0; i < c->events.n; i++) PUSH(mem, all, c->events.p[i]);
    const size_t had = all.n;
    for (size_t i = 0; i < g->legs.n; i++) for (size_t k = 0; k < g->legs.p[i].stays.n; k++) {
        const Stay_ *s = &g->legs.p[i].stays.p[k];
        if (s->from < -1e-6 || s->from > g->whole + 1e-6 || (g->looped && s->from > g->whole - 1e-6)) continue;
        const KeysRow *r = &g->b.rows.p[g->legs.p[i].row];
        PUSH(mem, all, (Event){"footstep", (float)s->from, -1.f, g->f->joints.p[r->bones.p[r->bones.n - 1]].name});
    }
    if (g->bare) for (double t = 0.; t < g->whole - 1e-6; t += g->cycle) if (t > 0. || g->looped) PUSH(mem, all, (Event){"footstep", (float)t, -1.f, g->f->joints.p[g->b.body].name});
    for (size_t i = had + 1; i < all.n; i++) for (size_t k = i; k > had && all.p[k].t < all.p[k - 1].t; k--) { const Event e = all.p[k]; all.p[k] = all.p[k - 1]; all.p[k - 1] = e; }
    c->events = all;
}
static Quat about(V3 v, double degrees) { return turn_by(v, (float)degrees); }
/// A body on legs that do not bend: as high, and leaning as much, as brings each leg's end onto its place; what is planned stays where they leave it.
static void on_stiff(const Gait *g, const V3 *feet, const double *load, Trs *to) {
    const Trs rest = AT(g->b.rest, g->b.body);
    for (int turn = 0; turn < 6; turn++) {
        double a[3][4] = {{1e-9, 0., 0., 0.}, {0., 1e-3 * g->high * g->high, 0., 0.}, {0., 0., 1e-3 * g->high * g->high, 0.}};
        for (size_t k = 0; k < g->legs.n; k++) {
            const Leg_ *l = &g->legs.p[k];
            const V3 hip = trs_point(to, quat_turn(quat_inv(rest.r), sub(g->b.rows.p[l->row].root, rest.t))), d = sub(hip, feet[k]);
            const double flat = least((double)hypotf(d.c[0], d.c[1]), 0.95 * (double)l->long_), by = load[k] * load[k];
            const double up = (double)feet[k].c[2] + sqrt((double)l->long_ * (double)l->long_ - flat * flat) - (double)hip.c[2];
            const double row[3] = {1., (double)(hip.c[0] - to->t.c[0]), (double)(hip.c[1] - to->t.c[1])};
            for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) a[i][j] += by * row[i] * row[j]; a[i][3] += by * row[i] * up; }
        }
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { if (j == i) continue; const double by = a[j][i] / a[i][i]; for (int k = i; k < 4; k++) a[j][k] -= by * a[i][k]; }
        const double z = a[0][3] / a[0][0], x = a[1][3] / a[1][1], y = a[2][3] / a[2][2];
        to->t.c[2] += (float)z;
        to->r = quat_norm(quat_mul(quat_mul(about(XWAY, dto_degrees(atan(y))), about(YWAY, -dto_degrees(atan(x)))), to->r));
    }
}
static bool laid(Mem *mem, Mem *m, const Figure *f, Clip *c, const RWalk *w, NearAsk near, const char **why) {
    Gait g;
    if (!gait_of(m, f, w, near, &g, why)) return false;
    const KeysBody *b = &g.b;
    const size_t n = c->frames.n, legs = g.legs.n, body = b->body, over = f->joints.p[body].parent;
    if (n < 2) { *why = "no frames"; return false; }
    g.whole = (double)clip_length(c);
    g.looped = c->looped;
    double cycles = (double)w->cycles;
    if (g.line.n) cycles = most(round(g.whole / g.cycle), 1. + slow_of(&g));
    // As many as `cycles` may be told to be (act/act.c says the same of two feet): steps of next to nothing are without number.
    if (!(cycles <= 4096.)) { *why = g.line.n ? "walk() `path` takes over 4096 cycles at that speed: walk slower, or on longer legs" : "walk() `cycles`: 4096 at most"; return false; }
    if (!(cycles >= 1.) || !(g.whole > 0.)) { *why = "walk() takes one cycle at least, and a clip of some length"; return false; }
    g.cycle = g.whole / cycles;
    g.ramp = 0.6 * g.cycle;
    if (g.line.n) g.speed = g.line.p[g.line.n - 1].far / most(g.whole - 0.5 * g.ramp * slow_of(&g), 1e-6);
    g.moves = w->travel || g.line.n || g.starts || g.stops;
    if (w->over.is) {
        if (c->looped) { *why = "walk(over=…) goes over what stands there once: clip(…) without loop=True, and `cycles` as far as it goes"; return false; }
        if (!ground_scene(m, stage_of(c), w->over.v, near, &g.land, why)) return false;
        g.flat = false;
    }
    if (c->looped && !g.flat && (w->turn != 0. || w->path.n)) { *why = "walk(slope=…) in a loop goes straight on: the ground does not turn with the body, so each round would begin on another slope"; return false; }
    const double total = gone_by(&g, g.whole);
    g.curve = w->turn != 0. && total > 1e-6 ? dto_radians(w->turn) / total : 0.;
    const double stay = g.speed * g.cycle * g.stand;
    g.lift = w->lift.is ? w->lift.v : (g.stand < 0.5 ? 0.16 : 0.11) * g.high;
    if (g.hop) g.lift = 0.04 * g.high;
    // Out of standing the first foot to leave does so soon, and as few as may be are in the air already.
    if (g.starts && legs > 1 && !g.hop) {
        double best = 1e9, shift = 0.;
        for (size_t i = 0; i < legs; i++) {
            const double by = 0.1 - (g.legs.p[i].lands + g.stand);
            double in = 0.;
            for (size_t k = 0; k < legs; k++) { const double x = wrap(-(g.legs.p[k].lands + by)); if (x > g.stand) in += 1. + (x - g.stand); }
            if (in < best - 1e-9) { best = in; shift = by; }
        }
        for (size_t i = 0; i < legs; i++) g.legs.p[i].lands = wrap(g.legs.p[i].lands + shift);
    }
    Leg_ spot = {.home = v3(b->rest.p[body].t.c[0], b->rest.p[body].t.c[1], 0.f)};      // where one with no legs comes down
    for (size_t i = 0; i < legs; i++) plan_leg(&g, &g.legs.p[i]);
    if (g.bare) plan_leg(&g, &spot);
    // How its feet share the body, a frame: the middle of those that carry, how far each side is ahead, how high the ground is and how it leans.
    Floats cx = {0}, cy = {0}, twist = {0}, floor_ = {0}, lean_[2] = {{0}, {0}};
    float wide = 1e-3f, long_ = 1e-3f;
    for (size_t i = 0; i < legs; i++) { wide = mostf(wide, fabsf(g.legs.p[i].home.c[0])); long_ = mostf(long_, fabsf(g.legs.p[i].home.c[1])); }
    for (size_t i = 0; i < n; i++) {
        const double t = g.whole * (double)i / (double)(n - 1);
        const OnLine at = on_line(&g, t);
        double x = 0., y = 0., z = 0., all = 0., ahead[2] = {0., 0.}, many[2] = {0., 0.};
        for (size_t k = 0; k < (g.bare ? 1 : legs); k++) {
            const Leg_ *l = g.bare ? &spot : &g.legs.p[k];
            const Foot_ q = foot_at(&g, l, t);
            const V3 own = round_z(-at.yaw, v3(q.at.c[0] - at.at.c[0], q.at.c[1] - at.at.c[1], 0.f));
            const double by = q.load + 1e-4;
            x += (double)own.c[0] * by; y += (double)own.c[1] * by; z += (double)(q.down ? q.at.c[2] : ground_at(&g, q.at.c[0], q.at.c[1], q.at.c[2])) * by; all += by;
            const int side = own.c[0] < 0.f;
            ahead[side] -= (double)(own.c[1] - l->home.c[1]); many[side] += 1.;
        }
        PUSH(m, cx, (float)(x / all));
        PUSH(m, cy, (float)(y / all));
        PUSH(m, floor_, (float)(z / all));
        PUSH(m, twist, many[0] > 0. && many[1] > 0. ? (float)(ahead[1] / many[1] - ahead[0] / many[0]) : 0.f);
        double sx = 1e-9, sy = 1e-9, xy = 0., xz = 0., yz = 0.;
        for (size_t k = 0; !g.flat && k < legs; k++) {
            const Foot_ q = foot_at(&g, &g.legs.p[k], t);
            const V3 own = round_z(-at.yaw, v3(q.at.c[0] - at.at.c[0], q.at.c[1] - at.at.c[1], 0.f));
            const double by = q.load + 1e-4, dx = (double)own.c[0] - x / all, dy = (double)own.c[1] - y / all, dz = (double)(q.down ? q.at.c[2] : ground_at(&g, q.at.c[0], q.at.c[1], q.at.c[2])) - z / all;
            sx += by * dx * dx; sy += by * dy * dy; xy += by * dx * dy; xz += by * dx * dz; yz += by * dy * dz;
        }
        // The plane through them: how it rises ahead and to its side, each without the other. All but in a row they tell only one of the two.
        const double det = sx * sy - xy * xy, along = det > 0.05 * sx * sy ? (yz * sx - xz * xy) / det : yz / sy, over_ = det > 0.05 * sx * sy ? (xz * sy - yz * xy) / det : xz / sx;
        PUSH(m, lean_[0], !g.flat && legs > 2 && (double)long_ > 0.1 * g.high ? (float)dto_degrees(atan(along)) : 0.f);
        PUSH(m, lean_[1], !g.flat && legs > 2 && (double)wide > 0.1 * g.high ? (float)(-dto_degrees(atan(over_))) : 0.f);
    }
    const double frame = g.whole / (double)(n - 1), soft = 0.11 * g.cycle / frame;
    evened(m, &cx, c->looped, soft); evened(m, &cy, c->looped, soft); evened(m, &twist, c->looped, 0.5 * soft);
    evened(m, &floor_, c->looped, 1.6 * soft); evened(m, &lean_[0], c->looped, 1.6 * soft); evened(m, &lean_[1], c->looped, 1.6 * soft);
    // It dips as feet come down, or as it runs over them.
    double sway = 0., mean[2] = {0., 0.}, far = 0.;
    for (size_t i = 0; i < n; i++) { mean[0] += (double)cx.p[i] / (double)n; mean[1] += (double)cy.p[i] / (double)n; }
    for (size_t i = 0; i < n; i++) far = most(far, fabs((double)cx.p[i] - mean[0]));
    if (w->sway.is) sway = far > 1e-6 ? w->sway.v / far : 0.; else sway = legs < 3 ? 0.35 : legs < 5 ? 0.4 : 0.25;
    if (!w->sway.is && far * sway > 0.08 * g.high) sway = 0.08 * g.high / far;
    enum { DIPS = 96 };
    double dips[DIPS], lo = 1e9, hi = -1e9;
    size_t groups = 0;
    for (size_t i = 0; i < legs; i++) { bool own = true; for (size_t k = 0; k < i; k++) { const double d = wrap(g.legs.p[i].lands - g.legs.p[k].lands); own &= least(d, 1. - d) > 0.05; } groups += own; }
    g.beats = groups ? groups : 1;
    for (int i = 0; i < DIPS; i++) {
        dips[i] = 0.;
        for (size_t k = 0; k < legs; k++) { const double d = wrap((double)i / (double)DIPS - g.legs.p[k].lands - (g.stand < 0.5 ? g.stand / 2. : 0.09)), u = least(d, 1. - d) / (0.24 / (double)g.beats); dips[i] -= exp(-0.5 * u * u); }
        lo = least(lo, dips[i]); hi = most(hi, dips[i]);
    }
    for (int i = 0; i < DIPS; i++) dips[i] = hi - lo > 1e-6 ? 2. * (dips[i] - lo) / (hi - lo) - 1. : 0.;
    const double fly = most(1. / (double)g.beats - g.stand, 0.) * g.cycle;
    g.bob = w->bob.is ? w->bob.v : least((g.stand < 0.5 ? 0.045 : 0.05 / (double)g.beats) * g.high + FALL * fly * fly / 16., 0.2 * g.high);
    // Legs that do not bend are swung over: the body rolls off the one that must come up.
    const bool stiff = all_stiff(&g);
    const double rolls = stiff ? dto_degrees(atan(least(0.8 * g.lift, 0.16 * (double)wide) / (double)wide)) : least(2.2 * g.high / (double)wide, 3.), twists = w->twist.is ? w->twist.v : -1.;
    // A long body turned to and fro would take its first and last legs far off their feet.
    const double turns = least(8., dto_degrees(atan(0.2 * stay / most((double)long_, 1e-6))));
    const KeysRow *stalk = b->rows.n > 1 && b->rows.p[1].trunk ? &b->rows.p[1] : NULL;
    for (size_t k = 0; g.bare && !stalk && k < b->rows.n; k++) if (!b->rows.p[k].trunk && b->rows.p[k].bones.n > 1 && (!stalk || b->rows.p[k].tip.c[2] > stalk->tip.c[2])) stalk = &b->rows.p[k];
    Pose p, at = {0};
    // What one with no legs stands on, ahead and behind: tilted it stands on an edge of that, not in the ground.
    float edge[2] = {0.f, 0.f}, deep = 0.f;
    for (size_t v = 0; g.bare && v < f->skin.n && v < f->mesh.at.n; v++) {
        const V3 q = sub(f->mesh.at.p[v], AT(b->rest, body).t);
        if (f->mesh.at.p[v].c[2] > b->low + 0.03f * b->size) continue;
        edge[0] = leastf(edge[0], q.c[1]); edge[1] = mostf(edge[1], q.c[1]); deep = leastf(deep, q.c[2]);
    }
    float sink = 0.f, short_ = 0.f;
    double short_at = 0.;
    for (int pass = 0; pass < 2; pass++) {
        for (size_t i = 0; i < n; i++) {
            const double t = g.whole * (double)i / (double)(n - 1), phase = t / g.cycle, by = pace_at(&g, t);
            const OnLine o = on_line(&g, t);
            const V3 up = v3(o.at.c[0], o.at.c[1], w->over.is ? floor_.p[i] : ground_at(&g, o.at.c[0], o.at.c[1], 0.f));
            const Trs base = {g.moves ? up : v3(0.f, 0.f, 0.f), g.moves ? quat_axis(ZWAY, (float)o.yaw) : STILL, v3(1.f, 1.f, 1.f)};
            #define OWN(world) ({ const V3 w_ = (world); g.moves ? w_ : round_z(-o.yaw, sub(w_, up)); })
            p = c->frames.p[i];
            double z = 0., flies = 0., pitch = w->lean.is ? w->lean.v : g.hop ? 0. : 3. * least(sqrt(w->speed * w->speed / (FALL * g.high)), 1.6), roll = 0., yaw = 0.;
            V3 off = v3(0.f, 0.f, 0.f);
            if (g.hop) {
                z = hopped(&g, phase, &flies) * by;
                flies *= by;
                pitch += -7. * by * sin(TAUd * (phase - g.stand / 2.)) * least(g.speed / sqrt(FALL * g.high) * 1.5, 1.);
            } else {
                const double d = wrap(phase) * (double)DIPS;
                const size_t q = place(d) % DIPS;
                z = g.bob * (dips[q] + (dips[(q + 1) % DIPS] - dips[q]) * fractd(d)) * by;
                off = v3((float)(((double)cx.p[i] - mean[0]) * sway * by), (float)(((double)cy.p[i] - mean[1]) * sway * 0.5 * by), 0.f);
                roll = rolls * clamp01(fabs((double)cx.p[i] - mean[0]) / most(far, 1e-6)) * ((double)cx.p[i] > mean[0] ? 1. : -1.) * by * (stiff ? 1. : 0.7);
                yaw = twists >= 0. ? twists * within((double)twist.p[i] / most(stay, 1e-6) * 2., -1., 1.) : within(0.25 * dto_degrees(atan2((double)twist.p[i], 2. * (double)wide)), -turns, turns);
                yaw *= by;
            }
            off.c[2] = (float)(z - w->crouch) - sink;
            // Where the body is, and how it is turned, from how it rests.
            const Trs rest = AT(b->rest, body);
            Quat q = quat_mul(about(ZWAY, yaw), quat_mul(about(YWAY, roll), about(XWAY, pitch)));
            if (!g.flat) q = quat_mul(quat_mul(about(XWAY, 0.8 * (double)lean_[0].p[i]), about(YWAY, 0.8 * (double)lean_[1].p[i])), q);
            Trs to = {add(rest.t, off), quat_norm(quat_mul(q, rest.r)), rest.s};
            if (g.bare) {
                // It stands on its own end: that stays where it came down, and what is above it goes on.
                const Foot_ s = foot_at(&g, &spot, t);
                const V3 own = OWN(v3(s.at.c[0], s.at.c[1], s.down ? s.at.c[2] : s.at.c[2] - (float)(g.lift * risen(s.up))));
                const V3 local = g.moves ? round_z(-o.yaw, sub(own, up)) : own;
                const double behind = (double)(local.c[1] - rest.t.c[1]) / g.high;
                q = quat_mul(about(XWAY, within(dto_degrees(atan(behind)) * 0.55, -24., 24.)), about(XWAY, w->lean.is ? w->lean.v : 0.));
                const V3 a = quat_turn(q, v3(0.f, edge[0], deep)), z_ = quat_turn(q, v3(0.f, edge[1], deep));
                flies += (double)(deep - leastf(leastf(a.c[2], z_.c[2]), deep));
                to = (Trs){v3(local.c[0], local.c[1], rest.t.c[2] + local.c[2] + (float)flies), quat_norm(quat_mul(q, rest.r)), rest.s};
            }
            if (stiff) {
                V3 feet[64];
                double load[64];
                for (size_t k = 0; k < legs; k++) {
                    const Foot_ s = foot_at(&g, &g.legs.p[k], t);
                    const V3 own = OWN(s.at);
                    feet[k] = g.moves ? round_z(-o.yaw, sub(own, up)) : own;
                    feet[k].c[2] += b->rows.p[g.legs.p[k].row].tip.c[2] - mostf(b->low, 0.f);
                    if (g.hop) feet[k].c[2] += (float)flies * 1.12f;
                    load[k] = g.hop ? 1. : s.load;
                    feet[k] = sub(feet[k], g.legs.p[k].toe);
                }
                on_stiff(&g, feet, load, &to);
            }
            // The root goes over the ground, the body on it as it does on its spot.
            if (g.moves && body != 0) AT(p, 0) = trs_then(&base, &f->joints.p[0].rest);
            const Trs world = trs_then(&base, &to);
            if (over == NO_BONE) AT(p, body) = world;
            else {
                // Of what lies between a root and the body nothing moves.
                rig_globals(m, &f->joints, p, &at);
                AT(p, body) = trs_from(&world, &AT(at, over));
            }
            rig_globals(m, &f->joints, p, &at);
            if (g.bare && stalk && pass == 1) {
                // Pressed down it folds as it is bent.
                const V3 tip = keys_tip(stalk, at);
                const float down = (float)leastf(mostf((float)-z, 0.f), 0.4f * len(sub(tip, AT(at, stalk->bones.p[0]).t)));
                keys_lead(f, p, at, stalk->bones.p, stalk->bones.n, stalk->end, add(tip, v3(0.f, 0.f, -down)), v3(0.f, 0.f, 0.f));
            }
            for (size_t k = 0; k < legs; k++) {
                const Leg_ *l = &g.legs.p[k];
                const KeysRow *r = &b->rows.p[l->row];
                Foot_ s = foot_at(&g, l, t);
                if (g.hop) s.at.c[2] += (float)flies * 1.12f;
                V3 goes = OWN(s.at);
                goes.c[2] += r->tip.c[2] - mostf(b->low, 0.f);
                const V3 root = AT(at, r->bones.p[0]).t;
                if (pass == 0) {
                    if (!s.down) continue;
                    goes = sub(goes, round_z(g.moves ? s.yaw : s.yaw - o.yaw, l->toe));
                    const float most_ = 0.985f * l->long_, flat = hypotf(goes.c[0] - root.c[0], goes.c[1] - root.c[1]), full = l->stiff ? l->long_ : most_;
                    if (flat >= full * 0.995f) {
                        *why = rig_words(m, "walk(): steps of %.2f m are too long for %s, %.2f m long: slower, more cycles in that time, or a longer stand", stay, r->name, (double)l->long_);
                        return false;
                    }
                    const float drop = root.c[2] - goes.c[2] - sqrtf(full * full - flat * flat);
                    if (!stiff) sink = mostf(sink, drop);
                    continue;
                }
                const Quat turned = quat_mul(quat_axis(ZWAY, (float)(g.moves ? s.yaw : s.yaw - o.yaw)), AT(b->rest, r->bones.p[r->foot && r->foot < r->bones.n ? r->foot : r->bones.n - 1]).r);
                // In the air a foot hangs a little, its toes last.
                const Quat hangs = quat_mul(quat_axis(ZWAY, (float)(g.moves ? s.yaw : s.yaw - o.yaw)), quat_mul(about(XWAY, 20. * sin(PId * s.up) * (1. - s.up)), quat_axis(ZWAY, (float)(g.moves ? -s.yaw : o.yaw - s.yaw))));
                const Quat foot = quat_norm(quat_mul(s.down ? STILL : hangs, turned));
                const float off_ = keys_put(f, r, p, at, r->foot && r->foot < r->bones.n ? &foot : NULL, goes);
                if (s.down && off_ > short_) { short_ = off_; short_at = t; }
            }
            #undef OWN
        }
        if (pass == 0) { if (sink > 0.35f * (float)g.high) { *why = rig_words(m, "walk(): to reach its steps of %.2f m the body would come down %.2f m: slower, or more cycles in that time", stay, (double)sink); return false; } }
    }
    events_of(mem, &g, c);
    if (short_ > 0.03f * (float)g.high) ADDED(mem, c->notes, rig_words(mem, "a foot stops %.1f cm short of the ground it stands on at %.2f s", (double)short_ * 100., short_at));
    if (!g.flat) {
        const OnLine a = on_line(&g, 0.), z = on_line(&g, g.whole);
        const V3 goes = g.moves ? v3(0.f, 0.f, 0.f) : v3(z.at.c[0] - a.at.c[0], z.at.c[1] - a.at.c[1], ground_at(&g, z.at.c[0], z.at.c[1], 0.f) - ground_at(&g, a.at.c[0], a.at.c[1], 0.f));
        c->roam = (Roamed){.under = w->over.is ? UNDER_SCENE : UNDER_SLOPE, .goes = goes};
        if (!w->over.is) for (int k = 0; k < 2; k++) c->roam.slope[k] = (float)w->slope.c[k];
        c->roam.has_stands = g.moves && !c->looped;
        if (c->roam.has_stands) c->roam.stands = floor_.p[n - 1];
    } else if (!g.moves) c->roam.goes = v3((float)(total * sin(g.aside)), (float)(-total * cos(g.aside)), 0.f);
    JsonPairs did = {0}, land = {0};
    member_tell(mem, &did, "legs", member_whole(mem, legs));
    member_tell(mem, &did, "on_the_ground", member_real(mem, limb_near(g.stand, 100.)));
    member_tell(mem, &did, "cycle_s", member_real(mem, limb_near(g.cycle, 1000.)));
    member_tell(mem, &did, "stride_m", member_real(mem, limb_near(g.speed * g.cycle, 1000.)));
    for (size_t i = 0; i < legs; i++) member_tell(mem, &land, rig_words(mem, "%s", b->rows.p[g.legs.p[i].row].name), member_real(mem, limb_near(g.legs.p[i].lands, 100.)));
    if (legs) member_tell(mem, &did, "lands", limb_object(land));
    member_did(mem, c, "gait", limb_object(did));
    return true;
}
bool keys_walk(Mem *mem, const Figure *f, Clip *c, const RWalk *w, NearAsk near, const char **why) {
    Mem own;
    const char *said = "";
    mem_open(&own);
    const bool ok = laid(mem, &own, f, c, w, near, &said);
    if (!ok) *why = rig_words(mem, "%s", said);
    mem_close(&own);
    return ok;
}
