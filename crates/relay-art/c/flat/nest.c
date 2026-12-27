// Which ring lies in which: a tree of them, each hole under the ring it is in and each island under its hole (clipper2-rust's
// engine_nesting.rs, stripe_index.rs and what engine_fns.rs has for them).
#include "flat/in.h"

// ---- a point in a ring
int flat_inside(const Pt *p, size_t n, Pt at) {
    if (n < 3) return -1;
    size_t first = 0;
    while (first < n && p[first].y == at.y) first++;
    if (first == n) return -1;
    bool above = p[first].y < at.y, was = above, in = false, round = false;
    size_t i = (first + 1) % n;
    for (;;) {
        if (i == n) {
            if (round || !first) break;
            round = true;
            i = 0;
        }
        size_t end = round ? first : n;
        while (i < end && (above ? p[i].y < at.y : p[i].y > at.y)) i++;
        if (i >= end) { if (round) break; continue; }
        Pt a = p[i ? i - 1 : n - 1], b = p[i];
        if (b.y == at.y) {
            if (b.x == at.x || (b.y == a.y && (at.x < a.x) != (at.x < b.x))) return 0;
            if (++i == first) break;
            continue;
        }
        if (at.x < b.x && at.x < a.x) {}
        else if (at.x > a.x && at.x > b.x) in = !in;
        else {
            int d = bend(a, b, at);
            if (!d) return 0;
            if ((d < 0) == above) in = !in;
        }
        above = !above;
        i++;
    }
    if (above != was) {
        if (i >= n) i = 0;
        int d = bend(p[i ? i - 1 : n - 1], p[i], at);
        if (!d) return 0;
        if ((d < 0) == above) in = !in;
    }
    return in ? 1 : -1;
}
int flat_inside_ring(Clip *c, Pt at, uint32_t start) {
    uint32_t next = O(start).next;
    if (next == start || O(start).prev == next) return -1;
    uint32_t op = start;
    while (O(op).at.y == at.y) { op = O(op).next; if (op == start) break; }
    if (O(op).at.y == at.y) return -1;
    bool above = O(op).at.y < at.y, was = above, in = false;
    uint32_t i = O(op).next;
    while (i != op) {
        while (i != op && (above ? O(i).at.y < at.y : O(i).at.y > at.y)) i = O(i).next;
        if (i == op) break;
        Pt a = O(O(i).prev).at, b = O(i).at;
        if (b.y == at.y) {
            if (b.x == at.x || (b.y == a.y && (at.x < a.x) != (at.x < b.x))) return 0;
            i = O(i).next;
            continue;
        }
        if (at.x < b.x && at.x < a.x) {}
        else if (at.x > a.x && at.x > b.x) in = !in;
        else {
            int d = bend(a, b, at);
            if (!d) return 0;
            if ((d < 0) == above) in = !in;
        }
        above = !above;
        i = O(i).next;
    }
    if (above != was) {
        int d = bend(O(O(i).prev).at, O(i).at, at);
        if (!d) return 0;
        if ((d < 0) == above) in = !in;
    }
    return in ? 1 : -1;
}

// ---- a ring in a ring
/// The ring without the points inside its level and upright stretches.
static void cleaned(Clip *c, uint32_t op, Pts *to) {
    uint32_t i = op;
    to->n = 0;
    for (uint32_t n; (n = O(i).next) != op; i = n) {
        Pt p = O(i).at, q = O(n).at, r = O(O(i).prev).at;
        if (!((p.x == q.x && p.x == r.x) || (p.y == q.y && p.y == r.y))) break;
    }
    Pt last = O(i).at;
    PUSH(c->mem, *to, last);
    for (i = O(i).next; i != op; i = O(i).next) {
        Pt p = O(i).at, q = O(O(i).next).at;
        if ((p.x == q.x && p.x == last.x) || (p.y == q.y && p.y == last.y)) continue;
        PUSH(c->mem, *to, p);
        last = p;
    }
}
static bool cleaned_in(Clip *c, uint32_t op, uint32_t about) {
    cleaned(c, op, &c->clean1);
    cleaned(c, about, &c->clean2);
    int is = 0;
    for (size_t i = 0; i < c->clean1.n; i++) {
        int now = flat_inside(c->clean2.p, c->clean2.n, c->clean1.p[i]);
        if (now && now == is) return now > 0;
        if (now) is = now;
    }
    if (is <= 0) return false;
    Rim r = rim_of(c->clean1.p, c->clean1.n);
    return flat_inside(c->clean2.p, c->clean2.n, (Pt){plus64(r.lo.x, r.hi.x) / 2, plus64(r.lo.y, r.hi.y) / 2}) > 0;
}
static bool all_in(Clip *c, uint32_t op, uint32_t about, const Bands *b) {
    int is = 0;
    uint32_t i = op;
    do {
        int now = b ? flat_in_bands(b, O(i).at) : flat_inside_ring(c, O(i).at, about);
        if (now && now == is) return now > 0;
        if (now) is = now;
        i = O(i).next;
    } while (i != op);
    return cleaned_in(c, op, about);
}
bool flat_in_ring(Clip *c, uint32_t op, uint32_t about) { return all_in(c, op, about, NULL); }

// ---- a large ring's edges, so that a point is held against few
static size_t band_of(const Bands *b, int64_t y) { return (size_t)held64(less_held(y, b->from) / b->high, 0, (int64_t)b->start.n - 2); }
void flat_banded(Mem *mem, Bands *b) {
    int64_t lo = INT64_MAX, hi = INT64_MIN;
    for (size_t i = 0; i < b->a.n; i++) {
        lo = lower64(lo, lower64(b->a.p[i].y, b->b.p[i].y));
        hi = upper64(hi, upper64(b->a.p[i].y, b->b.p[i].y));
    }
    size_t n = b->a.n;
    if (!n || lo == hi) { b->a.n = 0; return; }
    size_t many = (size_t)sqrt((double)n);
    many = many < 1 ? 1 : many > 65536 ? 65536 : many;
    __int128 high = ((__int128)hi - lo + (__int128)many - 1) / (__int128)many;
    b->from = lo;
    b->high = high > INT64_MAX ? INT64_MAX : (int64_t)high;
    SIZED(mem, b->start, many + 1);
    FILL(b->start, 0);
    uint64_t all = 0;
    for (size_t k = 0; k < n; k++) all += band_of(b, upper64(b->a.p[k].y, b->b.p[k].y)) - band_of(b, lower64(b->a.p[k].y, b->b.p[k].y)) + 1;
    if (all > (uint64_t)n * 8 || all >= NONE) { b->a.n = 0; return; }
    SIZED(mem, b->of, (size_t)all);
    for (int put = 0; put < 2; put++) {                               // counted, then filled from the end of each
        for (size_t k = n; k-- > 0;) for (size_t to = band_of(b, upper64(b->a.p[k].y, b->b.p[k].y)), s = band_of(b, lower64(b->a.p[k].y, b->b.p[k].y)); s <= to; s++) {
            if (put) AT(b->of, --AT(b->start, s)) = (uint32_t)k;
            else AT(b->start, s)++;
        }
        if (!put) for (size_t s = 1; s < b->start.n; s++) b->start.p[s] += b->start.p[s - 1];
    }
}
int flat_in_bands(const Bands *b, Pt at) {
    bool in = false;
    size_t s = band_of(b, at.y);
    for (uint32_t k = AT(b->start, s), to = AT(b->start, s + 1); k < to; k++) {
        Pt p = AT(b->a, AT(b->of, k)), q = AT(b->b, AT(b->of, k));
        if ((p.y < at.y && q.y < at.y) || (p.y > at.y && q.y > at.y) || (p.x < at.x && q.x < at.x)) continue;
        int d = bend(p, q, at);
        if (!d && at.x >= lower64(p.x, q.x)) return 0;
        if ((p.y > at.y) != (q.y > at.y) && (q.y > at.y ? d > 0 : d < 0)) in = !in;
    }
    return in ? 1 : -1;
}
static Bands *banded(Clip *c, uint32_t op) {
    size_t cap = 0;
    Bands *b = mem_grow(c->mem, NULL, &cap, 1, sizeof *b);
    if (O(op).next == op || O(op).prev == O(op).next) return b;
    uint32_t i = op;
    do {
        uint32_t n = O(i).next;
        Pt p = O(i).at, q = O(n).at;
        i = n;
        if (same(p, q)) continue;
        PUSH(c->mem, b->a, p);
        PUSH(c->mem, b->b, q);
    } while (i != op);
    flat_banded(c->mem, b);
    return b;
}
static bool ring_in(Clip *c, uint32_t op, uint32_t about) {
    uint32_t pts = R(about).pts;
    if (pts == NONE) return false;
    if (R(about).n <= 64) return all_in(c, op, pts, NULL);
    if (!R(about).bands) { Bands *b = banded(c, pts); R(about).bands = b; }
    const Bands *b = R(about).bands;
    return all_in(c, op, pts, b->a.n ? b : NULL);
}

// ---- a ring as it comes out
bool flat_drawn(Clip *c, uint32_t op, Pts *to) {
    uint32_t start = O(op).next;
    if (start == op || start == O(op).prev) return false;
    Pt last = O(start).at;
    PUSH(c->mem, *to, last);
    for (uint32_t i = O(start).next; i != start; i = O(i).next) {
        Pt p = O(i).at;
        if (same(p, last)) continue;
        last = p;
        PUSH(c->mem, *to, p);
    }
    return true;
}
bool flat_rim(Clip *c, uint32_t r) {
    if (R(r).pts == NONE) return false;
    if (!rim_none(&R(r).rim)) return true;
    flat_tidy(c, r);
    if (R(r).pts == NONE) return false;
    size_t from = c->drawn.n;
    if (!flat_drawn(c, R(r).pts, &c->drawn)) { R(r).n = 0; return false; }
    if (c->drawn.n >= NONE) give_up("more points than can be numbered");
    R(r).from = (uint32_t)from;
    R(r).n = (uint32_t)(c->drawn.n - from);
    R(r).rim = rim_of(c->drawn.p + from, c->drawn.n - from);
    return true;
}

// ---- whose it is
static bool owns(Clip *c, uint32_t r, uint32_t by) {
    for (; by != NONE; by = R(by).owner) if (by == r) return false;
    return true;
}
/// Is one of the pieces of `of`, or of their pieces, the ring that `r` is in? Then it owns `r`. A piece without points only leads on.
static bool piece_owns(Clip *c, uint32_t r, uint32_t of, uint32_t skip) {
    uint32_t next = 0, s;
    c->search.n = 0;
    for (;;) {
        if (R(of).has_splits && next < R(of).splits.n) {
            s = R(of).splits.p[next++];
            if (R(s).pts == NONE && R(s).has_splits) {
                if (R(s).asked == r) continue;
                R(s).asked = r;
                PUSH(c->mem, c->search, (Search){of, next, s, true});
                of = s;
                next = 0;
                continue;
            }
        } else {
            if (!c->search.n) return false;
            Search was = c->search.p[--c->search.n];
            of = was.list_of;
            next = was.next;
            s = was.of;
            if (!was.empty) goto look;
        }
        {
            bool gone = R(s).gone;
            s = flat_real(c, s);
            if (s == NONE || s == r || (gone && s == skip) || R(s).asked == r) continue;
            R(s).asked = r;
            if (R(s).has_splits) {
                PUSH(c->mem, c->search, (Search){of, next, s, false});
                of = s;
                next = 0;
                continue;
            }
        }
    look:
        if (!flat_rim(c, s) || !rim_holds(&R(s).rim, &R(r).rim) || !ring_in(c, R(r).pts, s)) continue;
        if (!owns(c, r, s)) { R(s).owner = R(r).owner; R(s).sweep_ring = false; }
        R(r).owner = s;
        return true;
    }
}

/// Is all that went in near this ring's height small enough that rounding could not nest rings where they do not lie?
static bool small_there(Clip *c, uint32_t r) {
    const int64_t end = (int64_t)1 << 44;
    if (!c->belt.n) {
        Belts all = {0};
        c->rank.n = 0;
        for (size_t i = 0; i < c->low.n; i++) {
            uint32_t v = c->low.p[i].at;
            Belt b = {V(v).at.y, V(v).at.y, true};
            do {
                Pt p = V(v).at;
                b.lo = lower64(b.lo, p.y);
                b.hi = upper64(b.hi, p.y);
                b.small = b.small && p.x <= end && p.x >= -end && p.y <= end && p.y >= -end;
                v = V(v).next;
            } while (!(V(v).is & LOW));
            b.hi = upper64(b.hi, V(v).at.y);
            PUSH(c->mem, all, b);
            PUSH(c->mem, c->rank, (Rank){b.lo, 0, (uint32_t)i});
        }
        flat_sort(c, &c->rank);
        for (size_t i = 0; i < c->rank.n; i++) {
            Belt b = AT(all, c->rank.p[i].v), *was = c->belt.n ? &c->belt.p[c->belt.n - 1] : NULL;
            if (was && b.lo <= was->hi) { was->hi = upper64(was->hi, b.hi); was->small = was->small && b.small; }
            else PUSH(c->mem, c->belt, b);
        }
    }
    size_t lo = 0, hi = c->belt.n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (c->belt.p[mid].lo <= R(r).rim.lo.y) lo = mid + 1;
        else hi = mid;
    }
    return lo && c->belt.p[lo - 1].small;
}
/// Has a ring a point that is on one side of another with some room about it?
static bool clearly(Clip *c, uint32_t op, uint32_t about, int side) {
    static const int64_t by[5][2] = {{0, 0}, {-2, -2}, {2, -2}, {-2, 2}, {2, 2}};
    uint32_t i = op;
    do {
        Pt p = O(i).at;
        int k = 0;
        while (k < 5 && flat_inside_ring(c, (Pt){plus64(p.x, by[k][0]), plus64(p.y, by[k][1])}, about) == side) k++;
        if (k == 5) return true;
        i = O(i).next;
    } while (i != op);
    return false;
}
enum { UNSETTLED, AS_SWEEP, AS_SWEEP_IN };
/// Where the sweep closed a ring settles what it is in, also where its points cannot.
static int as_swept(Clip *c, uint32_t r, uint32_t by) {
    if (!R(by).sweep_ring) return UNSETTLED;
    bool at_root = R(by).node == NONE && R(by).owner == NONE && flat_rim(c, by);
    if (!at_root && (R(by).node == NONE || !R(by).as_sweep)) return UNSETTLED;
    bool inside = R(by).sweep_outer != R(r).sweep_outer;
    uint32_t want = inside ? by : R(by).owner;
    if (R(r).owner == want) return AS_SWEEP;
    if ((!inside && R(r).owner != by) || !small_there(c, r)) return UNSETTLED;
    if (R(r).pts == NONE || R(by).pts == NONE || clearly(c, R(r).pts, R(by).pts, inside ? -1 : 1)) return UNSETTLED;
    R(r).owner = want;
    return want != NONE && R(want).node == NONE ? AS_SWEEP_IN : AS_SWEEP;
}

enum { FIND, OWNER_IN, SWEEP_OWNER_IN };
/// `p` goes into the tree, and NONE comes back; or a ring that has to be in it before.
static uint32_t put_in(Clip *c, Seating *p) {
    uint32_t r = p->ring;
    if (p->step == FIND) {
        if (R(r).node != NONE || rim_none(&R(r).rim)) return NONE;
        p->chain = R(r).sweep_ring;
        p->sweep_owner = p->chain ? R(r).owner : NONE;
        while (p->sweep_owner != NONE && R(p->sweep_owner).joined) p->sweep_owner = R(p->sweep_owner).owner;
        p->chain_end = NONE;
        bool skips = true;
        for (uint32_t o; !R(r).twist && (o = R(r).owner) != NONE;) {
            if (R(o).has_splits) {
                uint32_t skip = skips && R(o).owner != NONE ? flat_real(c, R(o).owner) : NONE;
                if (piece_owns(c, r, o, skip)) break;
            }
            if (R(o).pts != NONE && flat_rim(c, o) && rim_holds(&R(o).rim, &R(r).rim)) {
                if (ring_in(c, R(r).pts, o)) { p->chain_end = o; break; }
                skips = false;
            }
            p->chain = p->chain && ((R(o).sweep_ring && R(o).sweep_outer == R(r).sweep_outer && (R(o).node == NONE || R(o).as_sweep)) || R(o).joined);
            R(r).owner = R(o).owner;
        }
        p->step = OWNER_IN;
        uint32_t o = R(r).owner;
        if (o != NONE && R(o).node == NONE) return o;
    }
    if (p->step == OWNER_IN) {
        uint32_t o = R(r).owner, end = p->chain_end;
        bool outer = R(r).sweep_outer;
        R(r).as_sweep = p->chain && (o == NONE || (end == o && R(o).sweep_ring && R(o).sweep_outer != outer && R(o).as_sweep));
        if (p->chain && end != NONE && R(end).sweep_ring && R(end).sweep_outer == outer) p->sweep_owner = end;
        if (p->sweep_owner != NONE) {
            int is = as_swept(c, r, p->sweep_owner);
            if (is == AS_SWEEP) R(r).as_sweep = true;
            if (is == AS_SWEEP_IN) { p->step = SWEEP_OWNER_IN; return R(r).owner; }
        }
    } else R(r).as_sweep = true;
    uint32_t o = R(r).owner, up = o == NONE ? NONE : R(o).node, n = (uint32_t)c->node.n;
    bool hole = up != NONE && !R(o).node_hole;
    if (up == NONE) up = 0;
    PUSH(c->mem, c->node, (Node){up, NONE, NONE, NONE, r});
    if (OF(c->node, up).last == NONE) c->node.p[up].first = n;
    else OF(c->node, c->node.p[up].last).next = n;
    c->node.p[up].last = n;
    R(r).node = n;
    R(r).node_hole = hole;
    return NONE;
}
void flat_placed(Clip *c, uint32_t ring) {
    Seating p = {.ring = ring};
    c->placing.n = 0;
    for (;;) {
        uint32_t first = put_in(c, &p);
        if (first != NONE) { PUSH(c->mem, c->placing, p); p = (Seating){.ring = first}; }
        else if (c->placing.n) p = c->placing.p[--c->placing.n];
        else return;
    }
}
