// What is laid on a body and tied or thrown round it, not sewn to its shape: src/cloth/worn.rs in C. An apron with a bib that a strap round
// the neck holds up, a shawl round the shoulders whose ends cross on the chest, what is wound round a neck. Each is laid where it goes as it
// would be by hand, taut over what stands out, and falls from there. tie.c has what they are tied by.
#include <stdlib.h>
#include "cloth/in.h"

static const double PI = 3.14159265358979323846264338327950288;
LIST(D3s, Rows);

static Why need(Mem *m, Words names, Pose g, const char *name, D3 *out) {
    size_t i = moved_find(names, name);
    if (i == NO_BONE) return cloth_why(m, "this needs the bone %s, and the body has none by that name or a like one", name);
    *out = wide(AT(g, i).t);
    return NULL;
}
Why cloth_seen(Mem *m, const Figure *f, WornOn *o) {
    Pose g = rig_stands(m, f);
    Words names = moved_plains(m, f);
    D3 head;
    Why why;
    *o = (WornOn){0};
    if (!cloth_throat(names, g, &o->neck, &head)) return "this goes round a neck, and the body has no bones for one";
    if ((why = need(m, names, g, "thigh_l", &o->leg[0])) || (why = need(m, names, g, "calf_l", &o->leg[1])) || (why = need(m, names, g, "foot_l", &o->leg[2])) || (why = need(m, names, g, "pelvis", &o->hips))) return why;
    o->k = within((o->neck.c[2] - o->leg[2].c[2]) / 1.4, 0.2, 4.);
    Flags arm = cloth_arm_bones(m, f, names);
    for (size_t v = 0; v < f->mesh.at.n; v++) {
        D3 p = wide(AT(f->mesh.at, v));
        PUSH(m, o->all, p);
        if (v >= f->skin.n) continue;
        float s = -0.f;
        for (int k = 0; k < HANGS; k++) if (AT(arm, AT(f->skin, v).c[k].bone)) s += AT(f->skin, v).c[k].by;
        if (s < 0.3f) PUSH(m, o->trunk, p);
    }
    return NULL;
}
/// The way round the trunk at a height, taut over it.
D2s cloth_seen_round(Mem *m, const WornOn *s, double z, double high) {
    D2s l = {0};
    for (size_t i = 0; i < s->trunk.n; i++) { D3 p = AT(s->trunk, i); if (fabs(p.c[2] - z) < high) PUSH(m, l, d2(p.c[0], p.c[1])); }
    return cloth_hull(m, l);
}

// ------------------------------------------------------------------ a loop round a body

enum { MANY = 180 };
/// By the way each side of it faces: the furthest any corner goes that way, and `off`.
static double furthest(D2s l, D2 c, double a, double off) {
    double x = cos(a), y = sin(a), far = -MOST;
    for (size_t i = 0; i < l.n; i++) far = most(far, (AT(l, i).c[0] - c.c[0]) * x + (AT(l, i).c[1] - c.c[1]) * y);
    return far + off;
}
bool cloth_ring(Mem *m, D2s l, double x, double off, WornRound *out) {
    *out = (WornRound){0};
    if (l.n < 3) return false;
    // As many-sided as is wanted, each corner drawn out by `off`.
    D2 c = d2(0., 0.), at[MANY];
    for (size_t i = 0; i < l.n; i++) c = d2(c.c[0] + AT(l, i).c[0] / (double)l.n, c.c[1] + AT(l, i).c[1] / (double)l.n);
    double step = TAU / 180.;
    for (int i = 0; i < MANY; i++) {
        // Where two such sides beside each other meet.
        double a = i * step, b = (i + 1) * step, p = furthest(l, c, a, off), q = furthest(l, c, b, off), s = sin(b - a);
        at[i] = d2(c.c[0] + (p * sin(b) - q * sin(a)) / s, c.c[1] + (q * cos(a) - p * cos(b)) / s);
    }
    // From where it passes the middle in front, on to the left.
    int i = 0;
    while (i < MANY && !(at[i].c[1] < c.c[1] && at[i].c[0] < x && at[(i + 1) % MANY].c[0] >= x)) i++;
    if (i == MANY) return false;
    D2 a = at[i], b = at[(i + 1) % MANY], first = d2(x, a.c[1] + (b.c[1] - a.c[1]) * (x - a.c[0]) / most(b.c[0] - a.c[0], 1e-9));
    PUSH(m, out->at, first);
    for (int k = 1; k <= MANY; k++) PUSH(m, out->at, at[(i + k) % MANY]);
    PUSH(m, out->at, first);
    double run = 0.;
    PUSH(m, out->far, run);
    for (size_t k = 1; k < out->at.n; k++) { run = run + hypot2(AT(out->at, k), AT(out->at, k - 1)); PUSH(m, out->far, run); }
    out->long_ = run;
    return true;
}
/// The place `s` metres round, and the way out of it there (`way` may be NULL).
D2 cloth_ring_at(const WornRound *r, double s, D2 *way) {
    s = rem_of(s, r->long_);
    size_t k = 0;
    while (k < r->far.n && AT(r->far, k) < s) k++;
    if (k < 1) k = 1;
    if (k > r->far.n - 1) k = r->far.n - 1;
    D2 a = AT(r->at, k - 1), b = AT(r->at, k);
    double l = most(AT(r->far, k) - AT(r->far, k - 1), 1e-9), t = within((s - AT(r->far, k - 1)) / l, 0., 1.);
    if (way) *way = d2((b.c[1] - a.c[1]) / l, -((b.c[0] - a.c[0]) / l));
    return d2(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t);
}

// ------------------------------------------------------------------ rows of points

/// A grid of points in rows onto a pattern: `flat` where each is on the flat cloth, moved aside from what is there. Its four edges by name:
/// first row, last row, both sides. The number of its first point.
static uint32_t grid(Mem *m, ClothPattern *p, Rows at, D2s flat, const char *const names[3]) {
    uint32_t from = (uint32_t)p->at.n;
    size_t rows = at.n, cols = AT(at, 0).n;
    double x0 = -MOST, lo = MOST;
    for (size_t t = 0; t < p->flat.n; t++) for (int k = 0; k < 3; k++) x0 = most(x0, AT(p->flat, t).p[k].c[0]);
    for (size_t i = 0; i < flat.n; i++) lo = least(lo, AT(flat, i).c[0]);
    x0 = x0 > -MOST ? x0 + 0.03 - lo : 0.;
    for (size_t j = 0; j < rows; j++) APPEND(m, p->at, AT(at, j));
    static const uint8_t CUT[2][2][3] = {{{0, 2, 1}, {0, 3, 2}}, {{0, 3, 1}, {1, 3, 2}}};
    for (size_t j = 0; j + 1 < rows; j++) for (size_t i = 0; i + 1 < cols; i++) {
        size_t q[4] = {j * cols + i, j * cols + i + 1, (j + 1) * cols + i + 1, (j + 1) * cols + i};
        for (int c = 0; c < 2; c++) {
            Tri t;
            Flat3 f;
            for (int k = 0; k < 3; k++) { size_t v = q[CUT[(i + j) % 2][c][k]]; t.v[k] = from + (uint32_t)v; f.p[k] = d2(AT(flat, v).c[0] + x0, AT(flat, v).c[1]); }
            PUSH(m, p->tris, t);
            PUSH(m, p->flat, f);
        }
    }
    Ids l[4] = {{0}, {0}, {0}, {0}};
    for (size_t i = 0; i < cols; i++) { PUSH(m, l[0], from + (uint32_t)i); PUSH(m, l[1], from + (uint32_t)((rows - 1) * cols + i)); }
    for (size_t j = 0; j < rows; j++) { PUSH(m, l[2], from + (uint32_t)(j * cols)); PUSH(m, l[3], from + (uint32_t)(j * cols + cols - 1)); }
    for (int k = 0; k < 4; k++) add_line(m, p, names[k < 2 ? k : 2], l[k], false);
    return from;
}
static void hold(Mem *m, ClothPattern *p, uint32_t from, size_t n) { for (size_t i = 0; i < n; i++) PUSH(m, p->held, from + (uint32_t)i); }

// ------------------------------------------------------------------ an apron

static size_t many(double x, size_t least_) { size_t n = place(round(x)); return n > least_ ? n : least_; }
static Why apron(Mem *m, const RWear *w, const WornOn *s, double step, double gap, uint32_t seed, ClothPattern *p) {
    double waist = cloth_waist(s), x = cloth_middle(s), k = s->k;
    WornRound round_;
    if (!cloth_ring(m, cloth_seen_round(m, s, waist, 0.02 * k), x, 0., &round_)) return "there is no waist to tie an apron round";
    double top = s->neck.c[2] - 0.155 * k, over = 0.235 * k, about = round_.long_ * 0.58;
    double long_ = dlen(dsub(s->leg[1], s->leg[0])) + dlen(dsub(s->leg[2], s->leg[1])), low = most(s->leg[0].c[2] - long_ * w->leg, s->leg[2].c[2]), off = gap + w->ease;
    // ---- the bib: from the chest to the waist, taut between what stands out furthest there
    if (w->neck > -0.5) {
        size_t rows = many((top - waist) / step, 4), cols = many(over / step, 6);
        LIST(WornRound, Rings);
        Rings rings = {0};
        Reals front = {0}, down = {0};
        for (size_t j = 0; j <= rows; j++) {
            WornRound r;
            if (!cloth_ring(m, cloth_seen_round(m, s, top + (waist - top) * (double)j / (double)rows, 0.02 * k), x, off, &r)) return "there is no chest for a bib";
            PUSH(m, rings, r);
            // Under a bust it goes straight down to the waist.
            PUSH(m, front, cloth_ring_at(&r, 0., NULL).c[1]);
        }
        Rows at = {0};
        D2s flat = {0};
        for (size_t j = 0; j <= rows; j++) {
            double taut = MOST, z = top + (waist - top) * (double)j / (double)rows, t = (double)j / (double)rows, wide_ = over + (about * 0.78 - over) * pow(t, 2.6);
            for (size_t a = 0; a <= j; a++) for (size_t b = j; b <= rows; b++) taut = least(taut, a == b ? AT(front, a) : AT(front, a) + (AT(front, b) - AT(front, a)) * (double)(j - a) / (double)(b - a));
            double out = taut - AT(front, j);
            D3s row = {0};
            for (size_t i = 0; i <= cols; i++) { D2 q = cloth_ring_at(&AT(rings, j), ((double)i / (double)cols - 0.5) * wide_, NULL); PUSH(m, row, d3(q.c[0], q.c[1] + out, z)); }
            PUSH(m, at, row);
            double far = j ? AT(down, j - 1) - dlen(dsub(AT(row, cols / 2), AT(AT(at, j - 1), cols / 2))) : 0.;
            PUSH(m, down, far);
            for (size_t i = 0; i <= cols; i++) PUSH(m, flat, d2(((double)i / (double)cols - 0.5) * wide_, far));
        }
        uint32_t from = grid(m, p, at, flat, (const char *const[3]){"neck", "waist", "front"});
        hold(m, p, from, cols + 1);
        hold(m, p, from + (uint32_t)(rows * (cols + 1)), cols + 1);
        hold(m, p, from + (uint32_t)((rows - 1) * (cols + 1)), cols + 1);
    }
    // ---- the skirt, gathered into the band
    double more = most((w->skirt.is ? w->skirt.v : 0.) + w->wide - 1., 0.), from = waist + 0.012 * k;
    size_t rows = many((from - low) / step, 4);
    double wide_ = about * (1. + more);
    size_t cols = many(wide_ / step, 8);
    // What has little to gather, as leather, lies in a few broad ones.
    double folds = most(round(wide_ / ((0.062 + 0.09 * within(1. - more / 0.3, 0., 1.)) * k)), 3.);
    double r1 = (double)luck(seed, 1, 911), r2 = (double)luck(seed, 2, 911), r3 = (double)luck(seed, 3, 911);
    D2s all = {0}, flat = {0};
    Rows at = {0};
    for (size_t j = 0; j <= rows; j++) {
        double z = from + (low - from) * (double)j / (double)rows;
        // It hangs from the furthest out above it.
        APPEND(m, all, cloth_seen_round(m, s, z, 0.02 * k));
        all = cloth_hull(m, all);
        WornRound ring;
        if (!cloth_ring(m, all, x, off + 0.004, &ring)) return "there are no hips for an apron";
        double t = (from - z) / (0.30 * k), own = about + (wide_ - about) * 0.45 * eased(t), left = most(wide_ / own - 1., 0.), deep = own / folds * sqrt(left) / PI * eased((t - 0.07) * 5.);
        D3s row = {0};
        for (size_t i = 0; i <= cols; i++) {
            double u = (double)i / (double)cols - 0.5;
            // Folds are not all as wide, and lean a little.
            double turn = TAU * (folds * (u + 0.012 * sin(TAU * (2.3 * u + r1)) + 0.008 * t * sin(TAU * (1.4 * u + r2))));
            D2 n, q = cloth_ring_at(&ring, u * own, &n);
            double out = deep * (1. + cos(turn) * (0.8 + 0.35 * sin(TAU * (1.7 * u + r3))));
            PUSH(m, row, d3(q.c[0] + n.c[0] * out, q.c[1] + n.c[1] * out, z));
            PUSH(m, flat, d2(((double)i / (double)cols - 0.5) * wide_, -(from - low) * (double)j / (double)rows));
        }
        PUSH(m, at, row);
    }
    uint32_t start = grid(m, p, at, flat, (const char *const[3]){"waist", "hem", "front"});
    hold(m, p, start, 2 * (cols + 1));
    SlackLimbs none = {0};
    p->slack = cloth_slack(m, &none, (double[2]){0., 0.}, (double[2]){waist, s->neck.c[2] - 0.05 * k}, 1., 9, true);
    return NULL;
}

// ------------------------------------------------------------------ a shawl

enum { WAYS = 72 };
typedef struct { double k, end, back, base, leg; } Cape;
/// How far down it starts and ends, by how far round from the back: a point behind, low on the breast in front, and blunt narrower ends:
/// points of a needle would be threads too fine to work with.
static double inner(const Cape *c, double b) { return 0.012 * c->k + 0.20 * c->k * pow(most((b - 92.) / 88., 0.), 1.25); }
static double outer(const Cape *c, double b) {
    double back = 0.30 * c->k + (0.02 + 0.21 * c->leg) * c->k * pow(most(1. - b / 80., 0.), 1.2), front = back + (0.335 * c->k - back) * eased((b - 90.) / 90.);
    return front + (inner(c, c->end) + 0.15 * c->k - front) * pow(within((b - 165.) / (c->end - 165.), 0., 1.), 1.15);
}
static double degrees(double r) { return r * (180. / PI); }
/// A point so far along such a line, off it by `off`.
static D2 along(D2s l, double d, double off) {
    double left = d;
    for (size_t i = 0; i + 1 < l.n; i++) {
        D2 a = AT(l, i), b = AT(l, i + 1);
        double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], n = hypot(x, y);
        if (left <= n || b.c[1] == AT(l, l.n - 1).c[1]) { double t = left / most(n, 1e-9); return d2(a.c[0] + x * t - y / n * off, a.c[1] + y * t + x / n * off); }
        left -= n;
    }
    return AT(l, l.n - 1);
}
static double loose(double more, double turn) { return more * (1. - eased((fabs(turn) - 100.) / 35.)); }
/// One end lies over the other where they cross.
static double lies_over(double a) { return a > 0. ? 0.011 * eased((a - 140.) / 30.) : 0.; }

static Why shawl(Mem *m, const RWear *w, const WornOn *s, double step, double gap, uint32_t seed, ClothPattern *p, Reals *over) {
    // How far round from the back each side goes: past the middle in front, where the two cross.
    Cape c = {.k = s->k, .end = 180. + 38., .leg = w->leg};
    double k = s->k, off = gap + w->ease, ax = s->neck.c[0], ay = s->neck.c[1], from = 0.076 * k, base = s->neck.c[2] + 0.02 * k;
    // Taut from the neck out over the shoulders and down, at each way out from it.
    D2s out[WAYS], lines[WAYS];
    memset(out, 0, sizeof out);
    memset(lines, 0, sizeof lines);
    for (size_t i = 0; i < s->all.n; i++) {
        D3 p3 = AT(s->all, i);
        if (!(p3.c[2] < base + 0.05 * k && p3.c[2] > s->neck.c[2] - 0.62 * k)) continue;
        double x = p3.c[0] - ax, y = p3.c[1] - ay, r = hypot(x, y);
        if (r < from) continue;
        int a = (int)within(rem_of(degrees(atan2(x, y)), 360.) / 360. * 72., 0., 1000.);
        for (int d = -1; d <= 1; d++) PUSH(m, out[(a + d + WAYS) % WAYS], d2(r, p3.c[2]));
    }
    for (int i = 0; i < WAYS; i++) {
        D2 at = d2(from, s->neck.c[2] - 0.02 * k);
        for (size_t j = 0; j < out[i].n; j++) if (AT(out[i], j).c[0] < from + 0.02 * k) at.c[1] = most(at.c[1], AT(out[i], j).c[1]);
        PUSH(m, lines[i], at);
        // Always to what is highest seen from there, further out; from the furthest straight down.
        for (;;) {
            bool any = false;
            double best = 0.;
            D2 to = at;
            for (size_t j = 0; j < out[i].n; j++) {
                D2 q = AT(out[i], j);
                if (!(q.c[0] > at.c[0] + 0.004)) continue;
                double up = (q.c[1] - at.c[1]) / (q.c[0] - at.c[0]);
                if (!any || order64(up, best) >= 0) { any = true; best = up; to = q; }
            }
            if (!any) break;
            at = to;
            PUSH(m, lines[i], at);
        }
        PUSH(m, lines[i], d2(at.c[0], at.c[1] - 2.));
    }
    double r1 = (double)luck(seed, 1, 913), r2 = (double)luck(seed, 2, 913), more = most((w->skirt.is ? w->skirt.v : 0.) + w->wide - 1., 0.), folds = 15.;
    // Cut as if it went round a pipe so thick, and laid from there round the neck: evenly sided, whatever its shape.
    double pipe = 0.24 * k;
    D2s rim = {0};
    for (int back = 0; back < 2; back++) for (int i = 0; i <= 160; i++) {
        double a = (double)(back ? 160 - i : i) / 80. - 1.;
        PUSH(m, rim, d2(-dto_radians(a * c.end) * pipe, -(back ? outer(&c, fabs(a * c.end)) : inner(&c, fabs(a * c.end)))));
    }
    size_t n = 0;
    Why why = cloth_outline(m, rim, NULL, 0, step, p, &n);
    if (why) return why;
    D2s flat = {0};
    Reals turn = {0}, down = {0};
    ZEROED(m, flat, p->at.n);
    for (size_t t = 0; t < p->tris.n; t++) for (int i = 0; i < 3; i++) AT(flat, AT(p->tris, t).v[i]) = AT(p->flat, t).p[i];
    for (size_t v = 0; v < flat.n; v++) {
        D2 q = AT(flat, v);
        // How far round, and how far down from its upper edge to its lower a place is.
        double a = degrees(-q.c[0] / pipe), b = fabs(a), in = inner(&c, b), d = within((-q.c[1] - in) / most(outer(&c, b) - in, 1e-6), 0., 1.), u = a / c.end;
        PUSH(m, turn, a);
        PUSH(m, down, d);
        PUSH(m, *over, lies_over(a));
        // Where the two ends lie over each other neither has folds yet: they would start through one another.
        double fold = 0.010 * k * sqrt(loose(more, a)) * 2. * sqrt(d) * (1. + cos(TAU * (folds * u * 0.5 + 0.25 * sin(TAU * (1.3 * u + r1)) + 0.3 * d * sin(TAU * (0.8 * u + r2)))));
        double far = -q.c[1], out_ = lies_over(a) + fold;
        // Between the lines on either side of it, and evened out with the next ones.
        double at = rem_of(a, 360.) / 360. * 72. - 0.5, all = 0.;
        D2 sum = d2(0., 0.);
        for (int i = -2; i <= 3; i++) {
            int o = (int)floor(at) + i;
            double h = most(1. - fabs(at - (double)o) / 3., 0.);
            D2 l = along(lines[((o % WAYS) + WAYS) % WAYS], far, off);
            sum = d2(sum.c[0] + l.c[0] * h, sum.c[1] + l.c[1] * h);
            all += h;
        }
        double r = sum.c[0] / all + out_, x = sin(dto_radians(a)), y = cos(dto_radians(a));
        AT(p->at, v) = d3(ax + r * x, ay + r * y, sum.c[1] / all);
    }
    // As long each way as it lies, and more of it round toward its lower edge.
    p->sided = true;
    p->sides = (Side3s){0};
    for (size_t t = 0; t < p->tris.n; t++) {
        Side3 o;
        for (int i = 0; i < 3; i++) {
            uint32_t a = AT(p->tris, t).v[i], b = AT(p->tris, t).v[(i + 1) % 3];
            double x = AT(flat, a).c[0] - AT(flat, b).c[0], y = AT(flat, a).c[1] - AT(flat, b).c[1];
            o.l[i] = dlen(dsub(AT(p->at, a), AT(p->at, b))) * (1. + 0.5 * (loose(more, AT(turn, a)) * AT(down, a) + loose(more, AT(turn, b)) * AT(down, b)) / 2. * x * x / most(x * x + y * y, 1e-12));
        }
        PUSH(m, p->sides, o);
    }
    Ids hem = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, hem, (uint32_t)i);
    p->lines = (ClothLines){0};
    add_line(m, p, "hem", hem, true);
    // It goes with whatever it lies on, an arm or the back: it has no sleeve that says which.
    p->arms = p->held = (Ids){0};
    for (size_t v = 0; v < flat.n; v++) {
        double b = fabs(AT(turn, v));
        PUSH(m, p->arms, (uint32_t)v);
        // It lies by its own weight but at the nape, and where it is pinned over itself.
        bool edge = -AT(flat, v).c[1] < inner(&c, b) + 0.004 * k;
        if ((edge && (b < 70. || fabs(b - 180.) < 9.)) || (AT(down, v) < 0.5 && fabs(b - 180.) < 5.)) PUSH(m, p->held, (uint32_t)v);
    }
    return NULL;
}

// ------------------------------------------------------------------ what is wound round a neck

/// A neckcloth in three turns up to the chin, or a kerchief rolled once.
static Why wound(Mem *m, const RWear *w, const WornOn *s, double gap, ClothPattern *p) {
    enum { MOST_ROWS = 14, COLS = 56 };
    double k = s->k, step, far[MOST_ROWS][WAYS];
    bool high = recipe_is(w->kind, "neckcloth");
    double low = s->neck.c[2] + (high ? 0.004 * k : 0.002 * k), tall = high ? 0.056 * k : 0.036 * k, turns = high ? 3. : 1.;
    int rows = high ? 13 : 9;
    // A neck leans forward: it is lower in front.
    #define LEAN(y) (((y) - s->neck.c[1]) * 0.42)
    // How far out what is under it goes at each height, by the way it faces: a collar or a shoulder is there from one row to the next, and
    // cloth wound over it goes out to that by and by, not in a step.
    for (int j = 0; j <= rows; j++) {
        double z = low + tall * (1. - (double)j / (double)rows);
        D2s l = {0};
        for (size_t i = 0; i < s->trunk.n; i++) {
            D3 q = AT(s->trunk, i);
            if (fabs(q.c[2] - LEAN(q.c[1]) - z) < 0.010 * k && hypot(q.c[0] - s->neck.c[0], q.c[1] - s->neck.c[1]) < 0.105 * k) PUSH(m, l, d2(q.c[0] - s->neck.c[0], q.c[1] - s->neck.c[1]));
        }
        l = cloth_hull(m, l);
        for (int a = 0; a < WAYS; a++) {
            double t = TAU * a / 72., x = cos(t), y = sin(t), best = 0.;
            for (size_t i = 0; i < l.n; i++) {
                D2 g = AT(l, i), q = AT(l, (i + 1) % l.n), d = d2(q.c[0] - g.c[0], q.c[1] - g.c[1]);
                double by = x * d.c[1] - y * d.c[0], r = (g.c[0] * d.c[1] - g.c[1] * d.c[0]) / by, e = (g.c[0] * y - g.c[1] * x) / by;
                if (fabs(by) > 1e-12 && r > 0. && e >= -1e-6 && e <= 1. + 1e-6) best = most(best, r);
            }
            SPOT(SPOT(far, j), a) = best;
        }
    }
    step = tall / (double)rows * 0.7;
    for (int j = 1; j <= rows; j++) for (int a = 0; a < WAYS; a++) far[j][a] = most(far[j][a], far[j - 1][a] - step);
    for (int j = rows; j-- > 0;) for (int a = 0; a < WAYS; a++) far[j][a] = most(far[j][a], far[j + 1][a] - step);
    Rows at = {0};
    D2s flat = {0};
    double long_ = TAU * 0.07 * k;
    for (int j = 0; j <= rows; j++) {
        double v = (double)j / (double)rows, z = low + tall * (1. - v);
        D2s l = {0};
        for (int a = 0; a < WAYS; a++) if (far[j][a] > 0.) { double t = TAU * a / 72.; PUSH(m, l, d2(s->neck.c[0] + cos(t) * far[j][a], s->neck.c[1] + sin(t) * far[j][a])); }
        WornRound ring;
        if (!cloth_ring(m, cloth_hull(m, l), s->neck.c[0], gap + w->ease, &ring)) return "there is no neck to wind this round";
        D3s row = {0};
        for (int i = 0; i <= COLS; i++) {
            double u = i / 56.;
            D2 n, q = cloth_ring_at(&ring, ring.long_ * u, &n);
            // Each turn bulges, and they cross a little as they go round.
            double x = v * turns + 0.22 * sin(TAU * u + 0.6) * v * (1. - v) * 4.;
            double out = k * ((high ? 0.0035 : 0.009) * sqrt(fabs(sin(PI * x))) + 0.0012 * most(sin(TAU * (2. * u) + 5. * v), 0.));
            PUSH(m, row, d3(q.c[0] + n.c[0] * out, q.c[1] + n.c[1] * out, z + LEAN(q.c[1])));
            PUSH(m, flat, d2((i / 56. - 0.5) * long_, -tall * 1.3 * (double)j / (double)rows));
        }
        PUSH(m, at, row);
    }
    grid(m, p, at, flat, (const char *const[3]){"neck", "hem", "front"});
    hold(m, p, 0, p->at.n);
    return NULL;
    #undef LEAN
}

static D3 down_line(D3s all, size_t rows, size_t cols, size_t i, double v) {
    double x = within(v, 0., 1.) * (double)(rows - 1);
    size_t j = place(x) < rows - 2 ? place(x) : rows - 2;
    double k = x - (double)j;
    return dadd(dmul(AT(all, j * cols + i), 1. - k), dmul(AT(all, (j + 1) * cols + i), k));
}
/// What is wound round a neck ends where the shoulders or a collar come up under it, sooner at the sides than before: each line down it is
/// drawn up to where it is still outside.
static void shallow(Mem *m, ClothPattern *p, const ClothWall *wall, double gap) {
    size_t cols = AT(p->lines, 0).v.n, rows = p->at.n / cols;
    D3s all = COPY_OF(m, p->at);
    Reals down = {0};
    for (size_t i = 0; i < cols; i++) {
        double last = 0.3, d;
        for (int n = 0; n <= 50; n++) {
            double v = n / 50.;
            D3 at, way;
            if (!(v < 0.3) && cloth_wall_look(wall, down_line(all, rows, cols, i, v), 0.1f, &d, &at, &way) && !(d > gap * 0.7)) break;
            last = v;
        }
        PUSH(m, down, last);
    }
    // By and by from one line to the next, and both ends of it alike.
    for (int turn = 0; turn < 2; turn++) {
        for (size_t i = 1; i < cols; i++) AT(down, i) = least(AT(down, i), AT(down, i - 1) + 0.05);
        for (size_t i = cols - 1; i-- > 0;) AT(down, i) = least(AT(down, i), AT(down, i + 1) + 0.05);
        AT(down, 0) = AT(down, cols - 1) = least(AT(down, 0), AT(down, cols - 1));
    }
    for (size_t i = 0; i < cols; i++) for (size_t j = 0; j < rows; j++) AT(p->at, j * cols + i) = down_line(all, rows, cols, i, (double)j / (double)(rows - 1) * AT(down, i));
}

typedef struct { const ClothPattern *p; const ClothWall *wall; Reals over; double gap; D3s push; } Clear;
static void pushed(void *of, size_t from, size_t to) {
    const Clear *c = of;
    for (size_t v = from; v < to; v++) {
        double d, gap = c->gap + (v < c->over.n ? AT(c->over, v) : 0.);
        D3 at, way;
        AT(c->push, v) = cloth_wall_look(c->wall, AT(c->p->at, v), 0.12f, &d, &at, &way) && d < gap ? dmul(way, least(gap - d, 0.012)) : d3(0., 0., 0.);
    }
}
Why cloth_worn(Mem *mem, const RWear *w, const Figure *body, const ClothWall *wall, double step, double gap, uint32_t seed, unsigned threads, ClothPattern *p) {
    *p = (ClothPattern){0};
    if (!body) return cloth_why(mem, "%.*s is put on a Figure: on=f", (int)w->kind.n, w->kind.p);
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    WornOn s;
    bool cape = recipe_is(w->kind, "shawl"), bib = recipe_is(w->kind, "apron");
    // Of a shawl's two ends the one that lies over the other stays so far over it, also where both are pushed out by what bulges under them.
    Reals over = {0};
    Why why = cloth_seen(m, body, &s);
    if (!why) why = cape ? shawl(m, w, &s, step, gap, seed, p, &over) : bib ? apron(m, w, &s, step, gap, seed, p) : wound(m, w, &s, gap, p);
    if (why) { why = cloth_why(mem, "%s", why); *p = (ClothPattern){0}; mem_close(&own); return why; }
    if (!cape && !bib) shallow(m, p, wall, gap);
    p->woven = true;
    // Said here and not left to the flat cloth: there its pieces lie side by side, and one would be tied to the other's edge.
    if (!p->sided) { for (size_t t = 0; t < p->tris.n; t++) PUSH(m, p->sides, cloth_sides(p, t)); p->sided = true; }
    // Taut from one place to the next it may still go through what is between.
    size_t n = p->at.n;
    Flags held = {0};
    ZEROED(m, held, n);
    if (!cape) for (size_t i = 0; i < p->held.n; i++) AT(held, AT(p->held, i)) = 1;
    // Each brings those beside it along, so that it stays as even as it was laid.
    Ids from = {0}, put = {0}, near = {0};
    ZEROED(m, from, n + 1);
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) AT(from, AT(p->tris, t).v[k] + 1) += 2;
    for (size_t v = 0; v < n; v++) AT(from, v + 1) += AT(from, v);
    put = COPY_OF(m, from);
    SIZED(m, near, AT(from, n));
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) for (int o = 1; o < 3; o++) { Tri v = AT(p->tris, t); AT(near, AT(put, v.v[k])++) = v.v[(k + o) % 3]; }
    Clear c = {.p = p, .wall = wall, .over = over, .gap = gap};
    SIZED(m, c.push, n);
    for (int turn = 0; turn < 8; turn++) {
        share(n, 256, threads, pushed, &c);
        bool any = false;
        for (size_t v = 0; v < n && !any; v++) { D3 d = AT(c.push, v); any = d.c[0] != 0. || d.c[1] != 0. || d.c[2] != 0.; }
        if (!any) break;
        for (int i = 0; i < 3; i++) {
            D3s was = COPY_OF(m, c.push);
            for (size_t v = 0; v < n; v++) {
                D3 mid = d3(0., 0., 0.);
                uint32_t all = AT(from, v + 1) - AT(from, v);
                for (uint32_t k = AT(from, v); k < AT(from, v + 1); k++) mid = dadd(mid, AT(was, AT(near, k)));
                mid = dmul(mid, 1. / (double)(all ? all : 1));
                AT(c.push, v) = dlen(mid) > dlen(AT(was, v)) ? mid : dmul(dadd(mid, AT(was, v)), 0.5);
            }
        }
        for (size_t v = 0; v < n; v++) if (!AT(held, v)) AT(p->at, v) = dadd(AT(p->at, v), AT(c.push, v));
    }
    id_set(&p->held);
    // Out of what is thrown away.
    ClothLines lines = {0};
    for (size_t i = 0; i < p->lines.n; i++) { ClothLine l = AT(p->lines, i); l.v = COPY_OF(mem, l.v); PUSH(mem, lines, l); }
    *p = (ClothPattern){.at = COPY_OF(mem, p->at), .tris = COPY_OF(mem, p->tris), .flat = COPY_OF(mem, p->flat), .sided = true, .sides = COPY_OF(mem, p->sides), .held = COPY_OF(mem, p->held), .woven = true, .lines = lines, .arms = COPY_OF(mem, p->arms),
        .slack = p->slack ? cloth_slack(mem, &p->slack->limbs, p->slack->ends, p->slack->trunk, 1., 9, true) : NULL};
    mem_close(&own);
    return NULL;
}

/// How long the sides are of one made of fewer points: an apron's as it was cut, a shawl's as it lies.
Side3s cloth_worn_sides(Mem *m, bool cape, const ClothPattern *p) {
    Side3s o = {0};
    for (size_t t = 0; t < p->tris.n; t++) {
        Side3 s;
        if (cape) for (int k = 0; k < 3; k++) s.l[k] = dlen(dsub(AT(p->at, AT(p->tris, t).v[k]), AT(p->at, AT(p->tris, t).v[(k + 1) % 3])));
        else s = cloth_sides(p, t);
        PUSH(m, o, s);
    }
    return o;
}
