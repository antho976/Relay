// Loops put right before they come out: points in a line taken away, small loops where a ring crosses itself split off, and of those loops and
// of the smallest triangles only what the input really has kept (clipper2-rust's engine_twists.rs and the end of its engine.rs).
#include "flat/in.h"

#define NEAR 0.7                                 // nearer to an edge that went in than this, a point may be on either side of what comes out
#define BANDS 8                                  // the most bands an edge or ring is listed in, and a triangle looked up in
typedef struct { Pt a, b; bool cut; } Side;
typedef struct { int64_t dx, dy; __int128 at; uint32_t from, to; } Line;       // one line through many edges; `to` is 0 where there is none
typedef struct { int64_t lo, hi; } Stretch;
typedef struct { uint32_t ring, next; } Note;
typedef struct { bool is; Rim rim; } Noted;
LIST(Side, Sides);
LIST(Line, Lines);
LIST(Stretch, Stretches);
LIST(Note, Notes);
LIST(Noted, Noteds);
struct Input {
    Lines line; size_t mask;                     // looked up by what they are
    Stretches on;                                // and what each is covered in, in order
    Sides side;
    int64_t from, high;                          // bands of equal height
    Ids start, of, far;                          // the edges of each band; those of too many
    Noteds noted; Notes note; Ids slot; Ids tall;       // the rings in each band, by slots of bands; those of too many
};

static inline bool in_range(Pt p) { return p.x <= FAR && p.x >= -FAR && p.y <= FAR && p.y >= -FAR; }
static inline Pt twice(Pt p) { return (Pt){plus64(p.x, p.x), plus64(p.y, p.y)}; }
static inline bool two_near(int64_t a, int64_t b, int64_t end) { int64_t d = less64(a, b); return (d < 0 ? less64(0, d) : d) < end; }
static inline bool close_by(Pt a, Pt b) { return two_near(a.x, b.x, 2) && two_near(a.y, b.y, 2); }
bool flat_speck(Clip *c, uint32_t op) {
    uint32_t n = O(op).next, p = O(op).prev;
    if (O(n).next != p) return false;
    return close_by(O(p).at, O(n).at) || close_by(O(op).at, O(n).at) || close_by(O(op).at, O(p).at);
}
static bool is_ring(Clip *c, uint32_t op) { return op != NONE && O(op).next != op && O(op).next != O(op).prev && !flat_speck(c, op); }
static bool too_few(Clip *c, uint32_t op) { uint32_t n = O(op).next; return n == op || n == O(op).prev; }
static void let_go(Clip *c, uint32_t r) { R(r).pts = NONE; R(r).gone = true; }
static Rim rim_drawn(Clip *c, uint32_t start) {
    Rim r = {O(start).at, O(start).at};
    for (uint32_t i = O(start).next; i != start; i = O(i).next) {
        Pt p = O(i).at;
        r.lo.x = lower64(r.lo.x, p.x); r.lo.y = lower64(r.lo.y, p.y);
        r.hi.x = upper64(r.hi.x, p.x); r.hi.y = upper64(r.hi.y, p.y);
    }
    return r;
}
static inline bool rims_apart(const Rim *a, const Rim *b) { return a->hi.x < b->lo.x || a->lo.x > b->hi.x || a->hi.y < b->lo.y || a->lo.y > b->hi.y; }

// ---- how often edges go round a point
/// `q` in halves. False: it is on the edge, or an end is out of range.
static bool wound(Pt a, Pt b, Pt q, int *wind) {
    if (!in_range(a) || !in_range(b)) return false;
    a = twice(a);
    b = twice(b);
    if ((a.y <= q.y) == (b.y <= q.y)) return !(a.y == q.y && (a.x == q.x || (b.y == q.y && (a.x < q.x) != (b.x < q.x))));
    int side = bend_near(a, b, q);
    if (!side) return false;
    if ((b.y > a.y) == (side > 0)) *wind += side;
    return true;
}
/// The same about a third of `sum`, the sum of a triangle's corners.
static bool wound_third(Pt a, Pt b, const __int128 sum[2], int *wind) {
    __int128 ax = (__int128)a.x * 3, ay = (__int128)a.y * 3, bx = (__int128)b.x * 3, by = (__int128)b.y * 3;
    if ((ay <= sum[1]) == (by <= sum[1])) return !(ay == sum[1] && (ax == sum[0] || (by == sum[1] && (ax < sum[0]) != (bx < sum[0]))));
    __int128 k = less64(b.x, a.x) * (sum[1] - by) - less64(b.y, a.y) * (sum[0] - bx);
    if (!k) return false;
    int side = k > 0 ? 1 : -1;
    if ((b.y > a.y) == (side > 0)) *wind += side;
    return true;
}
/// Does an edge go through the inside of a triangle, or with `along` also along a part of its sides?
static bool enters(const Pt t[3], Pt a, Pt b, bool along) {
    if (same(a, b)) return false;
    int turn = bend_near(t[0], t[1], t[2]);
    bool on = false, below = false, above = false;
    for (int i = 0; i < 3; i++) {
        int p = bend_near(t[i], t[(i + 1) % 3], a), q = bend_near(t[i], t[(i + 1) % 3], b);
        if (along && !p && !q) on = true;
        else if (p != turn && q != turn) return false;
        int side = bend_near(a, b, t[i]);
        below |= side < 0;
        above |= side > 0;
    }
    return on || (below && above);
}

// ---- the edges that went in, by line and by height
static uint64_t mixed(uint64_t h) { h = (h ^ h >> 32) * 0xd6e8feb86659fd93u; return h ^ h >> 32; }
static Line line_of(Pt p, Pt r) {
    int64_t dx = less64(r.x, p.x), dy = less64(r.y, p.y);
    uint64_t a = size64(dx), b = size64(dy);
    while (b) { uint64_t t = a % b; a = b; b = t; }
    dx /= (int64_t)a;
    dy /= (int64_t)a;
    if (dx < 0 || (dx == 0 && dy < 0)) { dx = -dx; dy = -dy; }
    return (Line){dx, dy, (__int128)dx * p.y - (__int128)dy * p.x, 0, 0};
}
static Stretch stretch_of(const Line *l, Pt p, Pt r) {
    if (l->dx >= (l->dy < 0 ? -l->dy : l->dy)) return (Stretch){lower64(p.x, r.x), upper64(p.x, r.x)};
    return (Stretch){lower64(p.y, r.y), upper64(p.y, r.y)};
}
/// Where a line is among all, or the free place it would have.
static size_t line_at(const Input *in, const Line *l) {
    size_t i = (size_t)mixed(mixed(mixed((uint64_t)l->dx) + (uint64_t)l->dy) + (uint64_t)(unsigned __int128)l->at) & in->mask;
    for (;; i = (i + 1) & in->mask) {
        const Line *k = &AT(in->line, i);
        if (!k->to || (k->dx == l->dx && k->dy == l->dy && k->at == l->at)) return i;
    }
}
static int64_t band_in(const Input *in, int64_t y) {
    int64_t d = less64(y, in->from), b = d / in->high;
    return d % in->high < 0 ? b - 1 : b;
}
static void no_input(Clip *c, Input *in) {
    *in = (Input){.high = 1};
    SIZED(c->mem, in->line, 1);
    SIZED(c->mem, in->start, 2);
    in->line.p[0] = (Line){0};
    FILL(in->start, 0);
}
static void input_read(Clip *c) {
    size_t cap = 0;
    Input *in = c->input = mem_grow(c->mem, NULL, &cap, 1, sizeof *in);
    for (size_t i = 0; i < c->low.n; i++) {
        uint32_t v = c->low.p[i].at;
        do {
            uint32_t n = V(v).next;
            Pt a = V(v).at, b = V(n).at;
            if (!in_range(a) || !in_range(b)) { no_input(c, in); return; }
            if (!same(a, b)) PUSH(c->mem, in->side, (Side){a, b, c->low.p[i].cut});
            v = n;
        } while (!(V(v).is & LOW));
    }
    size_t n = in->side.n, room = 16;
    if (!n || n >= NONE) { no_input(c, in); return; }
    while (room < n * 2) room *= 2;
    in->mask = room - 1;
    SIZED(c->mem, in->line, room);
    FILL(in->line, (Line){0});
    Ids of = {0};
    uint32_t lines = 0;
    for (size_t i = 0; i < n; i++) {
        Line l = line_of(in->side.p[i].a, in->side.p[i].b);
        Line *k = &in->line.p[line_at(in, &l)];
        if (!k->to) { *k = l; k->from = lines++; k->to = 1; }         // `from`: its number, until the stretches are in order
        PUSH(c->mem, of, k->from);
    }
    Ids seat = {0};
    SIZED(c->mem, seat, lines);
    for (size_t i = 0; i < room; i++) if (in->line.p[i].to) AT(seat, in->line.p[i].from) = (uint32_t)i;
    c->rank.n = 0;
    for (size_t i = 0; i < n; i++) {
        Side s = in->side.p[i];
        PUSH(c->mem, c->rank, (Rank){of.p[i], stretch_of(&in->line.p[AT(seat, of.p[i])], s.a, s.b).lo, (uint32_t)i});
    }
    flat_sort(c, &c->rank);
    for (size_t i = 0; i < n;) {
        uint32_t line = (uint32_t)c->rank.p[i].a;
        Line *l = &in->line.p[AT(seat, line)];
        size_t from = in->on.n;
        for (; i < n && c->rank.p[i].a == line; i++) {
            Side s = in->side.p[c->rank.p[i].v];
            Stretch t = stretch_of(l, s.a, s.b), *was = in->on.n > from ? &in->on.p[in->on.n - 1] : NULL;
            if (was && t.lo <= was->hi) was->hi = upper64(was->hi, t.hi);
            else PUSH(c->mem, in->on, t);
        }
        l->from = (uint32_t)from;
        l->to = (uint32_t)in->on.n;
    }
    int64_t lo = INT64_MAX, hi = INT64_MIN;
    for (size_t i = 0; i < n; i++) {
        Side s = in->side.p[i];
        lo = lower64(lo, lower64(s.a.y, s.b.y));
        hi = upper64(hi, upper64(s.a.y, s.b.y));
    }
    size_t many = n < 65536 ? n : 65536;
    in->from = lo;
    in->high = (hi - lo) / (int64_t)many + 1;
    SIZED(c->mem, in->start, many + 1);
    FILL(in->start, 0);
    for (int put = 0; put < 2; put++) {
        for (size_t i = n; i-- > 0;) {
            Side s = in->side.p[i];
            int64_t a = band_in(in, lower64(s.a.y, s.b.y)), b = band_in(in, upper64(s.a.y, s.b.y));
            if (b - a >= BANDS) { if (!put) PUSH(c->mem, in->far, (uint32_t)i); continue; }
            for (; a <= b; a++) {
                if (put) AT(in->of, --AT(in->start, a)) = (uint32_t)i;
                else AT(in->start, a)++;
            }
        }
        if (put) break;
        for (size_t s = 1; s < in->start.n; s++) in->start.p[s] += in->start.p[s - 1];
        SIZED(c->mem, in->of, in->start.p[many]);
    }
}
static bool covered(const Input *in, Pt p, Pt r) {
    Line l = line_of(p, r), k = AT(in->line, line_at(in, &l));
    if (!k.to) return false;
    Stretch t = stretch_of(&l, p, r);
    uint32_t lo = k.from, hi = k.to;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (AT(in->on, mid).lo <= t.lo) lo = mid + 1;
        else hi = mid;
    }
    return lo > k.from && AT(in->on, lo - 1).hi >= t.hi;
}

// ---- loops that are a region of the input
static bool filled(const Clip *c, const int wind[2]) { return c->minus ? wind[0] > 0 && wind[1] <= 0 : wind[0] > 0 || wind[1] > 0; }

typedef struct { Pt at[3], q; int turn; } Loop;
static bool strictly_in(const Loop *l, Pt p) {
    for (int i = 0; i < 3; i++) if (bend_near(l->at[i], l->at[(i + 1) % 3], p) != l->turn) return false;
    return true;
}
static bool near_to(const Loop *l, Pt p, Pt a, Pt b) {
    double px = off(p.x, l->at[0].x), py = off(p.y, l->at[0].y), ax = off(a.x, l->at[0].x), ay = off(a.y, l->at[0].y), bx = off(b.x, l->at[0].x), by = off(b.y, l->at[0].y);
    if (ax != bx || ay != by) {
        double dx = bx - ax, dy = by - ay, q = (px - ax) * dx + (py - ay) * dy;
        q = within(q / (sqr(dx) + sqr(dy)), 0., 1.);
        ax += q * dx;
        ay += q * dy;
    }
    return sqr(px - ax) + sqr(py - ay) < NEAR * NEAR;
}
/// Is what u-v cuts off the loop, seen from its middle, all near a-b?
static bool cut_near(const Loop *l, Pt u, Pt v, Pt a, Pt b) {
    int side = bend_near(twice(u), twice(v), l->q);
    if (strictly_in(l, u) || strictly_in(l, v) || !near_to(l, u, a, b) || !near_to(l, v, a, b)) return false;
    for (int i = 0; i < 3; i++) if (bend_near(u, v, l->at[i]) * side <= 0 && !near_to(l, l->at[i], a, b)) return false;
    return true;
}
static bool deep_in(const Loop *l, const Rim *r, Pt p) {
    if (!(p.x > r->lo.x && p.x < r->hi.x && p.y > r->lo.y && p.y < r->hi.y) || !strictly_in(l, p)) return false;
    for (int i = 0; i < 3; i++) if (!(far_from_line(p, l->at[i], l->at[(i + 1) % 3]) >= NEAR * NEAR)) return false;
    return true;
}
static inline bool near_ip(const Loop *l, Pt p) { return two_near(p.x, l->at[0].x, (int64_t)1 << 40) && two_near(p.y, l->at[0].y, (int64_t)1 << 40); }
static int64_t middle(int64_t a, int64_t b) { return near_away(2. * (double)plus64(a, b) / 3.); }

/// A loop split off a ring, wound against it: has the input a region there, at whose middle it says what the loop says, and that no edge
/// parts? `waits`, for a small triangle that is no such loop: a loop not judged yet that goes round it is put there.
static bool twist_stays(Clip *c, uint32_t twist, uint32_t *waits) {
    uint32_t rest = R(twist).twist ? R(twist).owner : NONE, pts = R(twist).pts;
    if (pts == NONE) return false;
    uint32_t second = O(pts).next;
    Loop l = {{O(pts).at, O(second).at, O(O(second).next).at}, {0, 0}, 0};
    const Pt *t = l.at;
    if (!in_range(t[0]) || !in_range(t[1]) || !in_range(t[2]) || !near_ip(&l, t[1]) || !near_ip(&l, t[2])) return false;
    if (flat_speck(c, pts)) {
        int k = close_by(t[0], t[1]) ? 0 : close_by(t[1], t[2]) ? 1 : 2;
        Pt a = t[k], b = t[(k + 1) % 3], d = t[(k + 2) % 3];
        int64_t area = less64((int64_t)((uint64_t)less64(b.x, a.x) * (uint64_t)less64(d.y, a.y)), (int64_t)((uint64_t)less64(b.y, a.y) * (uint64_t)less64(d.x, a.x)));
        double round = sqrt(apart2(a, b)) + sqrt(apart2(b, d)) + sqrt(apart2(d, a));
        if ((double)size64(area) < NEAR * round) return false;
    }
    l.q = (Pt){plus64(2 * t[0].x, middle(less64(t[1].x, t[0].x), less64(t[2].x, t[0].x))), plus64(2 * t[0].y, middle(less64(t[1].y, t[0].y), less64(t[2].y, t[0].y)))};
    l.turn = bend_near(t[0], t[1], t[2]);
    int own = 0, wind[2] = {0, 0}, rest_wind = 0, others = 0;
    for (int i = 0; i < 3; i++) if (!wound(t[i], t[(i + 1) % 3], l.q, &own)) return false;
    Rim r = rim_of(t, 3);
    r.lo.x--; r.lo.y--; r.hi.x++; r.hi.y++;
    c->near.n = 0;
    for (size_t i = 0; i < c->low.n; i++) {
        uint32_t v = c->low.p[i].at;
        do {
            uint32_t n = V(v).next, was = v;
            Pt a = V(v).at, b = V(n).at;
            v = n;
            if (deep_in(&l, &r, a) && deep_in(&l, &r, b)) continue;
            if (!wound(a, b, l.q, &wind[c->low.p[i].cut])) return false;
            if (upper64(a.x, b.x) < r.lo.x || lower64(a.x, b.x) > r.hi.x || upper64(a.y, b.y) < r.lo.y || lower64(a.y, b.y) > r.hi.y) continue;
            bool local = near_ip(&l, a) && near_ip(&l, b);
            if (enters(t, a, b, true) && (!local || !cut_near(&l, a, b, a, b))) return false;
            if (local) PUSH(c->mem, c->near, (Edge){{was, n}});
        } while (!(V(v).is & LOW));
    }
    for (uint32_t i = 0; i < c->ring.n; i++) {
        uint32_t start = R(i).pts;
        if (i == twist || !is_ring(c, start)) continue;
        Rim its = rim_drawn(c, start);
        if (rims_apart(&its, &r)) continue;
        bool is_rest = i == rest;
        int twisted = 0, *to = is_rest ? &rest_wind : R(i).waits ? &twisted : &others;
        uint32_t op = start;
        do {
            uint32_t n = O(op).next;
            Pt u = O(op).at, v = O(n).at;
            op = n;
            if (!is_rest && !c->tree && deep_in(&l, &r, u) && deep_in(&l, &r, v)) continue;
            if (!wound(u, v, l.q, to)) return false;
            if (!enters(t, u, v, true)) continue;
            if (!is_rest || !near_ip(&l, u) || !near_ip(&l, v)) return false;
            size_t k = 0;
            while (k < c->near.n && !cut_near(&l, u, v, V(c->near.p[k].v[0]).at, V(c->near.p[k].v[1]).at)) k++;
            if (k == c->near.n) return false;
        } while (op != start);
        if (twisted) {
            if (!waits) return false;
            *waits = i;
        }
    }
    if (waits && *waits != NONE) return false;
    if (rest != NONE) {
        if (!own || rest_wind != -own || others != (rest_wind <= 0) || (c->tree && (R(rest).node == NONE || R(rest).node_hole != (rest_wind < 0)))) return false;
    } else {
        if (!own || others != (own <= 0)) return false;
        rest_wind = -own;
    }
    return filled(c, wind) == (rest_wind < 0);
}

// ---- small triangles the input has just so
/// Its corners, when each of its sides lies on edges that went in.
static bool on_input(Clip *c, uint32_t r, Pt t[3]) {
    uint32_t a = R(r).pts;
    if (a == NONE || R(r).twist) return false;
    uint32_t b = O(a).next, d = O(b).next;
    t[0] = O(a).at; t[1] = O(b).at; t[2] = O(d).at;
    if (O(d).next != a || !in_range(t[0]) || !in_range(t[1]) || !in_range(t[2]) || !bend_near(t[0], t[1], t[2])) return false;
    int64_t len[3];
    int least_ = 0;
    for (int i = 0; i < 3; i++) {
        int64_t x = less64(t[(i + 1) % 3].x, t[i].x), y = less64(t[(i + 1) % 3].y, t[i].y);
        len[i] = upper64(x < 0 ? -x : x, y < 0 ? -y : y);
        if (len[i] < len[least_]) least_ = i;
    }
    for (int k = 0; k < 3; k++) if (!covered(c->input, t[(least_ + k) % 3], t[(least_ + k + 1) % 3])) return false;
    return true;
}
static size_t slot_of(const Input *in, int64_t band) { return (size_t)mixed((uint64_t)band) & (in->slot.n - 1); }
/// The rings made since the last call, by the bands they touch: rings only become less from here on.
static void rings_noted(Clip *c) {
    Input *in = c->input;
    if (!in->slot.n) { SIZED(c->mem, in->slot, 4096); FILL(in->slot, NONE); }
    for (uint32_t r = (uint32_t)in->noted.n; r < c->ring.n; r++) {
        uint32_t start = R(r).pts;
        Noted k = {start != NONE, {{0, 0}, {0, 0}}};
        if (k.is) {
            k.rim = rim_drawn(c, start);
            int64_t a = band_in(in, k.rim.lo.y), b = band_in(in, k.rim.hi.y);
            if (less64(b, a) >= BANDS) PUSH(c->mem, in->tall, r);
            else for (; a <= b; a++) {
                uint32_t *slot = &AT(in->slot, slot_of(in, a));
                PUSH(c->mem, in->note, (Note){r, *slot});
                *slot = (uint32_t)(in->note.n - 1);
            }
        }
        PUSH(c->mem, in->noted, k);
    }
}
typedef struct { Pt t[3]; Rim rim; __int128 sum[2]; int others; } Small;
/// A ring about or beside a small triangle. False: it enters it.
static bool beside_it(Clip *c, uint32_t r, uint32_t self, Small *s) {
    uint32_t start = R(r).pts;
    if (r == self || start == NONE) return true;
    const Noteds *noted = &c->input->noted;
    Rim its = r < noted->n && noted->p[r].is ? noted->p[r].rim : rim_drawn(c, start);
    if (rims_apart(&its, &s->rim) || !is_ring(c, start)) return true;
    int wind = 0;
    uint32_t op = start;
    do {
        uint32_t n = O(op).next;
        Pt u = O(op).at, v = O(n).at;
        if (!in_range(u) || !in_range(v) || enters(s->t, u, v, false) || !wound_third(u, v, s->sum, &wind)) return false;
        op = n;
    } while (op != start);
    if (R(r).waits && wind) return false;
    s->others += wind;
    return true;
}
static bool small_stays(Clip *c, uint32_t r) {
    if (!c->input) input_read(c);
    Input *in = c->input;
    Small s = {.others = 0};
    if (!on_input(c, r, s.t)) return false;
    rings_noted(c);
    s.rim = rim_of(s.t, 3);
    s.sum[0] = (__int128)s.t[0].x + s.t[1].x + s.t[2].x;
    s.sum[1] = (__int128)s.t[0].y + s.t[1].y + s.t[2].y;
    int own = 0, wind[2] = {0, 0};
    for (int i = 0; i < 3; i++) if (!wound_third(s.t[i], s.t[(i + 1) % 3], s.sum, &own)) return false;
    __int128 y = s.sum[1] / 3;
    if (s.sum[1] % 3 < 0) y--;
    int64_t mid = band_in(in, (int64_t)y), a = band_in(in, s.rim.lo.y), b = band_in(in, s.rim.hi.y);
    for (uint32_t k = AT(in->start, mid), to = AT(in->start, mid + 1); k < to; k++) { Side e = AT(in->side, AT(in->of, k)); if (!wound_third(e.a, e.b, s.sum, &wind[e.cut])) return false; }
    for (size_t k = 0; k < in->far.n; k++) { Side e = AT(in->side, in->far.p[k]); if (!wound_third(e.a, e.b, s.sum, &wind[e.cut])) return false; }
    if (b - a >= BANDS) {
        for (size_t k = 0; k < in->side.n; k++) if (enters(s.t, in->side.p[k].a, in->side.p[k].b, false)) return false;
        for (uint32_t k = 0; k < c->ring.n; k++) if (!beside_it(c, k, r, &s)) return false;
    } else {
        for (uint32_t k = AT(in->start, a), to = AT(in->start, b + 1); k < to; k++) { Side e = AT(in->side, AT(in->of, k)); if (enters(s.t, e.a, e.b, false)) return false; }
        for (size_t k = 0; k < in->far.n; k++) { Side e = AT(in->side, in->far.p[k]); if (enters(s.t, e.a, e.b, false)) return false; }
        c->rank.n = 0;
        for (int64_t k = a; k <= b; k++) for (uint32_t i = AT(in->slot, slot_of(in, k)); i != NONE; i = AT(in->note, i).next) PUSH(c->mem, c->rank, (Rank){AT(in->note, i).ring, 0, 0});
        for (size_t k = 0; k < in->tall.n; k++) PUSH(c->mem, c->rank, (Rank){in->tall.p[k], 0, 0});
        for (size_t k = in->noted.n; k < c->ring.n; k++) PUSH(c->mem, c->rank, (Rank){(int64_t)k, 0, 0});
        flat_sort(c, &c->rank);
        for (size_t k = 0; k < c->rank.n; k++) if ((!k || c->rank.p[k].a != c->rank.p[k - 1].a) && !beside_it(c, (uint32_t)c->rank.p[k].a, r, &s)) return false;
    }
    return own && s.others == (own <= 0) && filled(c, wind) == (own > 0);
}

// ---- a ring that crosses itself
static bool cross_there(Pt a, Pt b, Pt p, Pt q) {
    double dy1 = off(b.y, a.y), dx1 = off(b.x, a.x), dy2 = off(q.y, p.y), dx2 = off(q.x, p.x), all = dy1 * dx2 - dy2 * dx1;
    if (all == 0.) return false;
    double x = off(a.x, p.x), y = off(a.y, p.y), t = x * dy2 - y * dx2;
    if (t == 0.) return false;
    if (t > 0. ? all < 0. || t >= all : all > 0. || t <= all) return false;
    t = x * dy1 - y * dx1;
    if (t == 0.) return false;
    return t > 0. ? all > 0. && t < all : all < 0. && t > all;
}
static double area_drawn(Clip *c, uint32_t start) {
    double all = 0.;
    uint32_t i = start;
    do {
        Pt p = O(O(i).prev).at, q = O(i).at;
        all += (double)plus64(p.y, q.y) * off(p.x, q.x);
        i = O(i).next;
    } while (i != start);
    return all * 0.5;
}
static void loop_off(Clip *c, uint32_t r, uint32_t op) {              // do_split_op
    uint32_t p = O(op).prev, n = O(op).next, n2 = O(n).next;
    R(r).pts = p;
    Pt at = O(p).at, a = O(op).at, b = O(n).at;
    flat_meet(O(p).at, a, b, O(n2).at, &at);
    double area = area_drawn(c, p);
    if (fabs(area) < 2.) { let_go(c, r); return; }
    double small = (double)plus64(b.y, at.y) * off(b.x, at.x) + (double)plus64(at.y, a.y) * off(at.x, a.x) + (double)plus64(a.y, b.y) * off(a.x, b.x);
    R(r).sweep_ring = false;
    if (same(at, O(p).at) || same(at, O(n2).at)) {
        O(n2).prev = p;
        O(p).next = n2;
    } else {
        uint32_t k = flat_point(c, at, O(p).ring);
        O(k).prev = p;
        O(k).next = n2;
        O(n2).prev = k;
        O(p).next = k;
    }
    bool twist = fabs(small) <= fabs(area) && (small > 0.) != (area > 0.);
    if (!(fabs(small) >= 1.)) return;
    uint32_t new = flat_ring(c);
    R(new).owner = twist ? r : R(r).owner;
    R(new).twist = R(new).waits = twist;
    O(op).ring = new;
    O(n).ring = new;
    uint32_t k = flat_point(c, at, new);
    O(k).prev = n;
    O(k).next = op;
    R(new).pts = k;
    O(op).prev = k;
    O(n).next = k;
    if (!c->tree || twist) return;
    bool within_ = flat_in_ring(c, p, k);
    uint32_t to = within_ ? new : r;
    R(to).has_splits = true;
    PUSH(c->mem, R(to).splits, within_ ? r : new);
}
static bool is_triangle(Clip *c, uint32_t op) { return O(op).prev == O(O(op).next).next; }
static void uncrossed(Clip *c, uint32_t r) {
    uint32_t op = R(r).pts;
    if (op == NONE || is_triangle(c, op)) return;
    for (;;) {
        uint32_t p = O(op).prev, n = O(op).next;
        if (cross_there(O(p).at, O(op).at, O(n).at, O(O(n).next).at)) {
            if (R(r).pts == op || R(r).pts == n) R(r).pts = O(R(r).pts).prev;
            loop_off(c, r, op);
            op = R(r).pts;
            if (op == NONE || is_triangle(c, op)) return;
            continue;
        }
        op = n;
        if (op == R(r).pts) return;
    }
}

void flat_tidy(Clip *c, uint32_t ring) {
    uint32_t r = flat_real(c, ring);
    if (r == NONE) return;
    bool judged = R(r).waits;
    if (too_few(c, R(r).pts) || (judged && !twist_stays(c, r, NULL) && !small_stays(c, r))) { let_go(c, r); return; }
    R(r).waits = false;
    uint32_t start = R(r).pts, op = start;
    for (;;) {
        uint32_t p = O(op).prev, n = O(op).next;
        Pt a = O(p).at, b = O(op).at, d = O(n).at;
        if (in_line(a, b, d) && (same(b, a) || same(b, d) || !c->keeps || off(b.x, a.x) * off(d.x, b.x) + off(b.y, a.y) * off(d.y, b.y) < 0.)) {
            if (R(r).pts == op) R(r).pts = p;
            O(p).next = n;
            O(n).prev = p;
            op = start = n;
            if (too_few(c, op)) { let_go(c, r); return; }
            continue;
        }
        op = n;
        if (op == start) break;
    }
    uncrossed(c, r);
    uint32_t pts = R(r).pts, twist = NONE;
    if (judged || pts == NONE || !flat_speck(c, pts) || twist_stays(c, r, &twist) || small_stays(c, r)) return;
    if (twist == NONE) { let_go(c, r); return; }
    uint32_t later = flat_ring(c);                                    // looked at again once that loop is judged
    R(later).owner = twist;
    R(later).waits = true;
    R(later).pts = pts;
    let_go(c, r);
    for (uint32_t i = pts;;) { O(i).ring = later; i = O(i).next; if (i == pts) break; }
}
