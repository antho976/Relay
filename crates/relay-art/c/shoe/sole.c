// What is under the upper: a welt that stands out round it with its stitches, the outsole, a heel in its layers, and what a tread is cut into. All of
// it goes by the line where the upper ends. The C of src/rig/shoe/sole.rs.
#include "shoe/in.h"

Outline shoe_outline(Mem *m, V3s at) {
    Outline e = {.at = at};
    const size_t n = at.n;
    SIZED(m, e.out, n);
    // It goes round from the toes by the outer side, clockwise from above: out is to its left.
    for (size_t i = 0; i < n; i++) { const V3 d = sub(AT(at, (i + 1) % n), AT(at, (i + n - 1) % n)); AT(e.out, i) = unit(v3(-d.c[1], d.c[0], 0.f)); }
    Mem own;
    mem_open(&own);
    V3s was = {0};
    SIZED(&own, was, n);
    for (int t = 0; t < 2; t++) {
        copy(was.p, e.out.p, n * sizeof(V3));
        for (size_t i = 0; i < n; i++) AT(e.out, i) = unit(add(mul(AT(was, i), 2.f), add(AT(was, (i + 1) % n), AT(was, (i + n - 1) % n))));
    }
    mem_close(&own);
    return e;
}
Ids shoe_walls(Mem *m, FittedBits *o, Rows rows, FittedOf of) {
    const uint32_t first = (uint32_t)o->at.n;
    Ids last = {0};
    if (!rows.n) return last;
    const size_t n = AT(rows, 0).n;
    for (size_t j = 0; j < rows.n; j++) for (size_t i = 0; i < n; i++) { const V3 p = AT(AT(rows, j), i); fitted_point(m, o, p, p, 1.f); }
    for (size_t j = 0; j + 1 < rows.n; j++) for (size_t i = 0; i < n; i++) {
        const uint32_t a = first + (uint32_t)(j * n + i), b = first + (uint32_t)(j * n + (i + 1) % n), c = a + (uint32_t)n, d = b + (uint32_t)n;
        fitted_tri(m, o, (Tri){{a, b, d}}, of, false);
        fitted_tri(m, o, (Tri){{a, d, c}}, of, false);
    }
    for (size_t i = 0; i < n; i++) PUSH(m, last, first + (uint32_t)((rows.n - 1) * n + i));
    return last;
}
void shoe_shut(Mem *m, FittedBits *o, Ids r, FittedOf of) {
    size_t a = 1, b = r.n - 1;
    fitted_tri(m, o, (Tri){{AT(r, 0), AT(r, a), AT(r, b)}}, of, false);
    while (a + 1 < b) {
        fitted_tri(m, o, (Tri){{AT(r, a), AT(r, a + 1), AT(r, b)}}, of, false);
        a++;
        if (a + 1 < b || a < b - 1) { fitted_tri(m, o, (Tri){{AT(r, a), AT(r, b - 1), AT(r, b)}}, of, false); b--; }
    }
}
float shoe_under(const Last *l, const Design *d, float y) {
    const float t = last_share(l, y);
    // On a high heel it goes down as thin as a shank is, and is whole under the ball.
    if (d->stands) return d->sole - (d->sole - d->lugs) * (1.f - 0.45f * ease((0.66f - t) / 0.12f));
    if (!d->block) return d->lugs + d->spring * sq(mostf((t - 0.74f) / 0.26f, 0.f));
    // The waist is thinner than what is walked on.
    const float waist = ease((0.60f - t) / 0.12f) * 0.25f;
    return mostf(shoe_seat(l, y) - (d->sole - d->lugs) * (1.f - waist), d->lugs);
}
static float under_of(const void *of, float y) { const void *const *p = of; return shoe_under(p[0], p[1], y); }
/// Stitches along a row of an outline, all the way round.
static void sewn(Mem *m, Mem *own, FittedBits *o, V3s row, float length, float gap, float r) {
    FittedSpots way = {0};
    for (size_t i = 0; i <= row.n; i++) PUSH(own, way, ((FittedSpot){AT(row, i % row.n), v3(0.f, 0.f, 1.f)}));
    fitted_stitches(m, o, way, length, gap, r, 1.f);
}
static void heel(Mem *m, FittedBits *o, const Last *l, const Design *d, const Outline *e, float out);

#define WALLS(of, ...) ({ Rows rows_ = {0}; const V3s list_[] = {__VA_ARGS__}; for (size_t r_ = 0; r_ < sizeof list_ / sizeof *list_; r_++) PUSH(&own, rows_, list_[r_]); shoe_walls(m, o, rows_, of); })
void shoe_sole(Mem *m, FittedBits *o, const Last *l, const Design *d, V3s line) {
    Mem own;
    mem_open(&own);
    const float k = l->foot.k, e1 = 0.0007f * k;
    const Outline e = shoe_outline(&own, line);
#define SEAT shoe_seat(l, y)
#define DOWN shoe_under(l, d, y)
#define DEEP(s) (SEAT + (DOWN - SEAT) * (s))
    // ---- the welt: a strip of leather the upper is sewn to, stood out round it
    const float cut = d->welt > 0.0015f * k ? 0.36f : 0.f;
    if (cut > 0.f) {
        WALLS(FIT_WELT, ROW(e, -0.003f * k, SEAT + 0.0006f * k), ROW(e, d->welt - e1, SEAT + 0.0006f * k), ROW(e, d->welt, SEAT - 0.0002f * k), ROW(e, d->welt, DEEP(cut) + 0.0004f * k), ROW(e, d->welt - 0.0012f * k, DEEP(cut)));
        if (d->stitch) sewn(m, &own, o, ROW(e, d->welt * 0.60f, SEAT + 0.0006f * k), 0.0046f * k, 0.0022f * k, 0.00065f * k);
    }
    // ---- the outsole, its edge a little rounded
    const float out = cut > 0.f ? d->welt - 0.0004f * k : mostf(d->welt, 0.0004f * k), top = cut > 0.f ? cut : 0.f, inn = cut > 0.f ? -0.002f * k : -0.004f * k;
    const Ids last = WALLS(FIT_SOLE, ROW(e, inn, DEEP(top)), ROW(e, out - e1, DEEP(top)), ROW(e, out, DEEP(top) - e1), ROW(e, out + 0.0002f * k, DEEP((1.f + top) / 2.f)), ROW(e, out - 0.0002f * k, DOWN + e1), ROW(e, out - 1.6f * e1, DOWN));
    shoe_shut(m, o, last, FIT_SOLE);
    if (d->block) heel(m, o, l, d, &e, out);
    if (d->lugs > 0.f && !d->stands) shoe_tread(m, o, l, d, &e, out, &(High){(const void *const[2]){l, d}, under_of});
    mem_close(&own);
}
/// A bed under a bare foot: its upper side, a seam round it, and what is walked on.
void shoe_bed(Mem *m, FittedBits *o, const Last *l, const Design *d, V3s line) {
    Mem own;
    mem_open(&own);
    const float k = l->foot.k, e1 = 0.0009f * k, t = d->sole, out = d->welt;
    const Outline e = shoe_outline(&own, line);
    // On a high heel its lower side is that of any other shoe's sole there.
#define FLOOR (d->stands ? DOWN : 0.f)
#define CUT (FLOOR + (t - FLOOR) * 0.52f)
    const uint32_t up = (uint32_t)o->at.n;
    WALLS(FIT_UPPER, ROW(e, out - 2.2f * e1, t), ROW(e, out - 0.6f * e1, t - 0.35f * e1), ROW(e, out, t - 1.4f * e1), ROW(e, out, CUT + e1 * 0.5f), ROW(e, out - e1, CUT));
    // Its upper row, the other way round from the same point on.
    Ids r = {0};
    const uint32_t n = (uint32_t)line.n;
    for (uint32_t i = 0; i < n; i++) PUSH(&own, r, up + (n - i) % n);
    shoe_shut(m, o, r, FIT_UPPER);
    shoe_shut(m, o, WALLS(FIT_SOLE, ROW(e, out - e1, CUT), ROW(e, out + e1 * 0.2f, CUT - e1 * 0.6f), ROW(e, out, FLOOR + e1), ROW(e, out - e1 * 1.4f, FLOOR)), FIT_SOLE);
    if (d->stitch) sewn(m, &own, o, ROW(e, out - 0.0048f * k, t), 0.0046f * k, 0.0022f * k, 0.0006f * k);
    if (d->lugs > 0.f && !d->stands) shoe_tread(m, o, l, d, &e, out, &(High){(const void *const[2]){l, d}, under_of});
    mem_close(&own);
}

/// A ring of the heel, `s` of the way down and drawn in there, `by` further out.
typedef struct { const Last *l; const Design *d; V3s ring; V3 mid; float k, draw; } Lifts;
static V3s layer(Mem *m, const Lifts *w, float s, float by) {
    V3s r = {0};
    for (size_t i = 0; i < w->ring.n; i++) {
        const V3 p = AT(w->ring, i), c = sub(p, w->mid);
        const float x = 1.f - w->draw * s * sqrtf(s) + by / mostf(len(c), 0.01f);
        PUSH(m, r, v3(w->mid.c[0] + c.c[0] * x, w->mid.c[1] + c.c[1] * x + w->draw * 0.012f * w->k * s, (shoe_under(w->l, w->d, p.c[1]) + 0.0006f * w->k) * (1.f - s)));
    }
    return r;
}
static V3 crossed(V3 a, V3 b, float face) { return lerp(a, b, withinf((face - a.c[1]) / (b.c[1] - a.c[1]), 0.f, 1.f)); }
/// The heel, under the back quarter: layers of leather, and one to walk on.
static void heel(Mem *m, FittedBits *o, const Last *l, const Design *d, const Outline *e, float out) {
    Mem own;
    mem_open(&own);
    const float k = l->foot.k, face = l->y0 + (l->y1 - l->y0) * 0.262f;
    const size_t n = e->at.n;
    // The points behind its face, in order, with those where the line crosses it.
    const V3s at = ROW(*e, out - 0.0003f * k, 0.f);
    size_t first = 0;
    while (first < n && !(AT(at, first).c[1] < face)) first++;
    first = most_of(first < n ? first : n / 4, 1);
    size_t last = n;
    while (last > first && !(AT(at, last - 1).c[1] < face)) last--;
    last = last > first ? last - 1 : n * 3 / 4;
    Lifts w = {.l = l, .d = d, .k = k};
    PUSH(&own, w.ring, crossed(AT(at, first - 1), AT(at, first), face));
    for (size_t i = first; i <= last; i++) if (AT(at, i).c[1] < face - 0.002f * k) PUSH(&own, w.ring, AT(at, i));
    PUSH(&own, w.ring, crossed(AT(at, (last + 1) % n), AT(at, last), face));
    const size_t back = w.ring.n;
    const V3 a = AT(w.ring, back - 1), b = AT(w.ring, 0);
    // Its face is a little hollow.
    for (int i = 1; i < 6; i++) { const float t = (float)i / 6.f; V3 p = lerp(a, b, t); p.c[1] -= 0.0042f * k * (4.f * t * (1.f - t)); PUSH(&own, w.ring, p); }
    V3 sum = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < w.ring.n; i++) sum = add(sum, AT(w.ring, i));
    w.mid = mul(sum, 1.f / (float)w.ring.n);
    const float tall = shoe_under(l, d, l->y0) + 0.0006f * k;
    // Drawn in towards the floor, more behind than at the sides, for a tall one.
    w.draw = withinf(0.10f * (tall / (0.03f * k) - 0.35f), 0.01f, 0.30f) * d->draw;
    const float lift = leastf(0.0055f * k / tall, 0.5f);
    const size_t many = between(place((double)roundf((1.f - lift) * tall / (0.0058f * k))), 1, 6);
    Rows rows = {0};
    for (size_t i = 0; i < many; i++) {
        const float x = (1.f - lift) * (float)i / (float)many, y = (1.f - lift) * (float)(i + 1) / (float)many, g = leastf(0.0005f * k / tall, (y - x) * 0.2f);
        PUSH(&own, rows, layer(&own, &w, x, -0.0004f * k));
        PUSH(&own, rows, layer(&own, &w, x + g, 0.f));
        PUSH(&own, rows, layer(&own, &w, y - g, 0.f));
        PUSH(&own, rows, layer(&own, &w, y, -0.0004f * k));
    }
    shoe_walls(m, o, rows, d->lugs > 0.f ? FIT_SOLE : FIT_WELT);
    const float g = 0.0006f * k / tall;
    const Ids r = WALLS(FIT_SOLE, layer(&own, &w, 1.f - lift, -0.0003f * k), layer(&own, &w, 1.f - lift + g, 0.0004f * k), layer(&own, &w, 1.f - g, 0.0004f * k), layer(&own, &w, 1.f, -0.0006f * k));
    // Shut from side to side: the ring starts at one corner of its face, which its ladder has to start at too.
    Ids turned = {0};
    for (size_t i = 0; i < r.n; i++) PUSH(&own, turned, AT(r, (i + back + 2) % r.n));
    shoe_shut(m, o, turned, FIT_SOLE);
    mem_close(&own);
}

/// From the sole's lower side down to the floor, narrower there.
static void lug(Mem *m, FittedBits *o, const V3 c[4], const High *base, float k, float by) {
    V3 mid = v3(0.f, 0.f, 0.f), hi[4], lo[4];
    for (int i = 0; i < 4; i++) mid = add(mid, c[i]);
    mid = mul(mid, 0.25f);
    for (int i = 0; i < 4; i++) {
        const V3 q = lerp(c[i], mid, 0.09f);
        const float z = base->at(base->of, c[i].c[1]);
        hi[i] = v3(c[i].c[0], c[i].c[1], z + 0.0004f * k);
        lo[i] = v3(q.c[0], q.c[1], z - by);
    }
    fitted_bank(m, o, hi, lo, FIT_SOLE, mid);
}
/// Lugs: blocks round the edge of what is walked on, whose lower side is as high as `base` says, and bars across its middle.
void shoe_tread(Mem *m, FittedBits *o, const Last *l, const Design *d, const Outline *e, float out, const High *base) {
    Mem own;
    mem_open(&own);
    const float k = l->foot.k;
    const size_t n = e->at.n;
    const V3s edge = ROW(*e, out - 0.0008f * k, 0.f);
    Floats far = {0};
    PUSH(&own, far, 0.f);
    for (size_t i = 0; i < n; i++) { const float x = AT(far, i) + len(sub(AT(edge, (i + 1) % n), AT(edge, i))); PUSH(&own, far, x); }
    const float whole_ = AT(far, n), many = roundf(whole_ / (0.0175f * k)), step = whole_ / many;
    // A flat sole has them all along, one with a heel only before its waist.
    const float ball = d->block || d->stands ? l->y0 + (l->y1 - l->y0) * (d->stands && d->stand.platform > 0.f ? 0.60f : d->stands ? 0.52f : 0.40f) : -FLT_MAX;
    for (size_t i = 0; i < place((double)many); i++) {
        V3 p[2], u[2];
        for (int z = 0; z < 2; z++) {
            const float s = remf(((float)i + (z ? 0.86f : 0.14f)) * step, whole_);
            const size_t j = between(PARTED(far.n, x, AT(far, x) <= s), 1, n);
            const float t = (s - AT(far, j - 1)) / mostf(AT(far, j) - AT(far, j - 1), 1e-9f);
            p[z] = lerp(AT(edge, j - 1), AT(edge, j % n), t);
            u[z] = unit(lerp(AT(e->out, j - 1), AT(e->out, j % n), t));
        }
        if (p[0].c[1] < ball || p[1].c[1] < ball) continue;
        const float w = (i % 2 == 0 ? 0.021f : 0.0145f) * k;
        lug(m, o, (const V3[4]){p[0], p[1], sub(p[1], mul(u[1], w)), sub(p[0], mul(u[0], w))}, base, k, d->lugs);
    }
    // Across the ball, chevrons that meet on its middle.
    const float y0 = l->y0 + (l->y1 - l->y0) * 0.50f, y1 = l->y0 + (l->y1 - l->y0) * 0.88f, rows = mostf(floorf((y1 - y0) / (0.0155f * k)), 1.f);
    for (size_t i = 0; i < place((double)rows); i++) for (int z = 0; z < 2; z++) {
        const float y = y0 + (y1 - y0) * ((float)i + 0.5f) / rows, side = z ? -1.f : 1.f, mid = shoe_middle(l, y, 0.f), w = mostf(shoe_half(l, y, side) - 0.0215f * k, 0.f);
        if (w < 0.006f * k) continue;
        const float h = 0.0042f * k, up = 0.006f * k, a = mid + side * 0.0022f * k, b = mid + side * w;
        lug(m, o, (const V3[4]){v3(a, y - h, 0.f), v3(b, y - h + up, 0.f), v3(b, y + h + up, 0.f), v3(a, y + h, 0.f)}, base, k, d->lugs * 0.9f);
    }
    mem_close(&own);
}
