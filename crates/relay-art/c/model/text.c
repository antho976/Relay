// Letters, runes and drawn outlines as flat shapes to give a thickness: two fonts of the open font licence (a serif and a sans), the
// elder runes by their strokes, and the path of an SVG. src/model/text.rs in C.
#include <float.h>
#include <stdlib.h>
#include "model/font.h"
#include "model/in.h"

const char *const LETTER_FONTS[3] = {"serif", "sans", "runes"};

// ---- an outline being followed, its curves cut into short straight steps, none farther off a curve than `near`
typedef struct { Mem *mem; Flats all; D2 at; double near; } Pen;
static void pen_start(Pen *p, D2 q) { D2s l = {0}; PUSH(p->mem, l, q); PUSH(p->mem, p->all, l); p->at = q; }
static void pen_to(Pen *p, D2 q) { if (!p->all.n) pen_start(p, p->at); PUSH(p->mem, AT(p->all, p->all.n - 1), q); p->at = q; }
static double far_off(D2 p, D2 q, D2 r) { return hypot(p.c[0] - 2. * q.c[0] + r.c[0], p.c[1] - 2. * q.c[1] + r.c[1]); }
static void pen_cubic(Pen *p, D2 b, D2 c, D2 d) {
    D2 a = p->at, q;
    size_t n = within_n(place(ceil(sqrt(most(far_off(a, b, c), far_off(b, c, d)) * 0.75 / p->near))), 1, 64);
    for (size_t i = 1; i <= n; i++) {
        double t = (double)i / (double)n, u = 1. - t;
        for (int k = 0; k < 2; k++) q.c[k] = u * u * u * a.c[k] + 3. * u * u * t * b.c[k] + 3. * u * t * t * c.c[k] + t * t * t * d.c[k];
        pen_to(p, q);
    }
}
static void pen_quad(Pen *p, D2 b, D2 c) {
    D2 a = p->at, x, y;
    for (int k = 0; k < 2; k++) { x.c[k] = a.c[k] + (b.c[k] - a.c[k]) * 2. / 3.; y.c[k] = c.c[k] + (b.c[k] - c.c[k]) * 2. / 3.; }
    pen_cubic(p, x, y, c);
}
static double two_of(double x) { return x * x; }
/// An SVG's arc: radii, its turn in degrees, the long way or not, which side, and its end.
static void pen_arc(Pen *p, double rx, double ry, double turn, bool large, bool sweep, D2 to) {
    D2 a = p->at;
    rx = fabs(rx); ry = fabs(ry);
    if (rx < 1e-12 || ry < 1e-12 || (a.c[0] == to.c[0] && a.c[1] == to.c[1])) { pen_to(p, to); return; }
    double s = sin(turned_deg64(turn)), c = cos(turned_deg64(turn)), dx = (a.c[0] - to.c[0]) / 2., dy = (a.c[1] - to.c[1]) / 2.;
    double x = c * dx + s * dy, y = -s * dx + c * dy, l = two_of(x / rx) + two_of(y / ry);
    if (l > 1.) { rx *= sqrt(l); ry *= sqrt(l); }
    double k = sqrt(most((two_of(rx * ry) - two_of(rx * y) - two_of(ry * x)) / most(two_of(rx * y) + two_of(ry * x), 1e-300), 0.)) * (large == sweep ? -1. : 1.);
    double cx = k * rx * y / ry, cy = -k * ry * x / rx;
    D2 mid = d2(c * cx - s * cy + (a.c[0] + to.c[0]) / 2., s * cx + c * cy + (a.c[1] + to.c[1]) / 2.);
    double from = atan2((y - cy) / ry, (x - cx) / rx), by = atan2((-y - cy) / ry, (-x - cx) / rx) - from;
    if (sweep && by < 0.) by += TAU64;
    if (!sweep && by > 0.) by -= TAU64;
    size_t n = within_n(place(ceil(fabs(by) * sqrt(most(rx, ry) / p->near / 8.))), 2, 128);
    for (size_t i = 1; i <= n; i++) {
        double t = from + by * (double)i / (double)n;
        x = rx * cos(t); y = ry * sin(t);
        pen_to(p, i == n ? to : d2(mid.c[0] + c * x - s * y, mid.c[1] + s * x + c * y));
    }
}
static D2 of_v2(V2 p) { return d2((double)p.c[0], (double)p.c[1]); }
static void letter_start(void *of, V2 p) { pen_start(of, of_v2(p)); }
static void letter_line(void *of, V2 p) { pen_to(of, of_v2(p)); }
static void letter_bend(void *of, V2 a, V2 p) { pen_quad(of, of_v2(a), of_v2(p)); }

// ---- outlines to shapes with their holes
static double area_of(const Flats *l) { double s = -0.; for (size_t i = 0; i < l->n; i++) s += loop_area2(AT(*l, i)); return s; }
static void turn_over(Flats *l) { for (size_t i = 0; i < l->n; i++) { D2s *q = &AT(*l, i); for (size_t j = 0; j < q->n / 2; j++) { D2 x = q->p[j]; q->p[j] = q->p[q->n - 1 - j]; q->p[q->n - 1 - j] = x; } } }
/// What is inside is told by a level line that goes up over all edges at once, and stops at every height that a point has: how often an edge is passed by one of those
/// is its work, and is counted before. Drawn things have a few million, however fine; arcs laid over each other by the hundred, all over the page, as many as the square
/// of their text: 3 KB of it 16 million and a third of a second, 24 KB many minutes.
Why letter_tangled(Mem *mem, Flats loops) {
    static const double MOST = 3e8;
    size_t n = 0;
    for (size_t i = 0; i < loops.n; i++) n += AT(loops, i).n;
    if ((double)n * (double)n <= MOST) return NULL;
    Mem own;
    mem_open(&own);
    LIST(uint64_t, Heights);
    Heights h = {0};
    SIZED(&own, h, n);
    n = 0;
    for (size_t i = 0; i < loops.n; i++) for (size_t j = 0; j < loops.p[i].n; j++) AT(h, n++) = rising(loops.p[i].p[j].c[1]);
    sort_numbers(h.p, h.n);
    size_t some = 0;
    for (size_t i = 0; i < h.n; i++) if (!i || h.p[i] != h.p[some - 1]) h.p[some++] = h.p[i];
    double all = 0.;
    for (size_t i = 0; i < loops.n; i++) {
        size_t last = 0;
        for (size_t j = 0; j <= loops.p[i].n && loops.p[i].n; j++) {
            const uint64_t y = rising(loops.p[i].p[j % loops.p[i].n].c[1]);
            size_t lo = 0, hi = some;
            while (lo < hi) { const size_t mid = (lo + hi) / 2; if (AT(h, mid) < y) lo = mid + 1; else hi = mid; }
            if (j) all += lo > last ? (double)(lo - last) : (double)(last - lo);
            last = lo;
        }
    }
    mem_close(&own);
    if (all <= MOST) return NULL;
    return solid_why(mem, "its outlines lie over each other too much to tell inside from outside: %zu points pass each other %.0f million times, and %.0f million is the most; draw it in parts, or with fewer points", n, all / 1e6, MOST / 1e6);
}
Letters letter_regions(Mem *mem, Flats loops, const Flatwork *flat) {
    Flats own = {0};
    Letters out = {0};
    for (size_t i = 0; i < loops.n; i++) {
        D2s l = AT(loops, i), to = {0};
        bool is = l.n > 2;
        for (size_t j = 0; j < l.n && is; j++) { is = isfinite(l.p[j].c[0]) && isfinite(l.p[j].c[1]); PUSH(mem, to, l.p[j]); }
        if (is) PUSH(mem, own, to);
    }
    if (area_of(&own) < 0.) turn_over(&own);
    Regions all = flat->apart(flat->of, mem, flat->clean(flat->of, mem, own));
    for (size_t i = 0; i < all.n; i++) {
        Flats l = AT(all, i);
        Keyeds order = {0}, spare = {0};
        for (size_t j = 0; j < l.n; j++) PUSH(mem, order, (Keyed){~rising(loop_area2(AT(l, j))), (uint32_t)j});
        sort_keyed(mem, &order, &spare, 1);
        if (!order.n) continue;
        Letter one = {.outer = AT(l, AT(order, 0).v)};
        for (size_t j = 1; j < order.n; j++) PUSH(mem, one.holes, AT(l, AT(order, j).v));
        PUSH(mem, out, one);
    }
    return out;
}
static Shape copied(Mem *mem, Shapes of) {
    size_t cap = 0;
    Op *op = mem_grow(mem, NULL, &cap, 1, sizeof *op);
    *op = (Op){.is = OP_COPIES, .many = of};
    for (uint32_t i = 0; i < of.n; i++) PUSH(mem, op->copies, (Put){i, xf_none()});
    return model_shape(op);
}
Shape letter_slab(Mem *mem, Letters l, double t, double bev) {
    Shapes of = {0};
    for (size_t i = 0; i < l.n; i++) PUSH(mem, of, (Shape){.is = SHAPE_SHEET, .sheet = {.outer = AT(l, i).outer, .holes = AT(l, i).holes, .t = t, .bev = bev, .seg = 1}});
    return of.n == 1 ? AT(of, 0) : copied(mem, of);
}
/// One outline as a tube: no corner sharper than glass bends.
static void bent(Mem *mem, D2s l, double r, double z, Shapes *of) {
#define FAR(a, b) hypot((a).c[0] - (b).c[0], (a).c[1] - (b).c[1])
    D2s p = {0};
    D3s pts = {0};
    Reals radii = {0};
    for (size_t i = 0; i < l.n; i++) if (!p.n || FAR(AT(p, p.n - 1), AT(l, i)) > r * 0.9) PUSH(mem, p, AT(l, i));
    while (p.n > 1 && FAR(AT(p, 0), AT(p, p.n - 1)) <= r * 0.9) p.n--;
    if (p.n < 3) return;
    for (size_t i = 0; i < p.n; i++) {
        D2 a = AT(p, (i + p.n - 1) % p.n), b = AT(p, i), c = AT(p, (i + 1) % p.n), s, t, q;
        double d = FAR(a, b), e = FAR(b, c), turn = ((b.c[0] - a.c[0]) * (c.c[0] - b.c[0]) + (b.c[1] - a.c[1]) * (c.c[1] - b.c[1])) / (d * e);
        if (turn > 0.93) { PUSH(mem, pts, d3(b.c[0], b.c[1], z)); continue; }
        double f = least(2.4 * r / d, 0.45), g = least(2.4 * r / e, 0.45);
        for (int k = 0; k < 2; k++) { s.c[k] = b.c[k] + (a.c[k] - b.c[k]) * f; t.c[k] = b.c[k] + (c.c[k] - b.c[k]) * g; }
        for (int j = 0; j <= 4; j++) {
            double u = (double)j / 4.;
            for (int k = 0; k < 2; k++) q.c[k] = s.c[k] * (1. - u) * (1. - u) + 2. * b.c[k] * u * (1. - u) + t.c[k] * u * u;
            PUSH(mem, pts, d3(q.c[0], q.c[1], z));
        }
    }
#undef FAR
    for (size_t i = 0; i < pts.n; i++) PUSH(mem, radii, r);
    PUSH(mem, *of, (Shape){.is = SHAPE_TUBE, .tube = {.pts = pts, .radii = radii, .seg = 10, .closed = true}});
}
Shape letter_tubes(Mem *mem, Letters l, double r, double z) {
    Shapes of = {0};
    for (size_t i = 0; i < l.n; i++) { bent(mem, AT(l, i).outer, r, z, &of); for (size_t j = 0; j < AT(l, i).holes.n; j++) bent(mem, AT(AT(l, i).holes, j), r, z, &of); }
    return copied(mem, of);
}

// ---- runes: each one's strokes, in a height of 1
static const struct { int n; double at[5][4]; } RUNES[24] = {
    {3, {{0., 0., 0., 1.}, {0., 0.42, 0.42, 0.7}, {0., 0.68, 0.48, 1.}}},
    {3, {{0., 0., 0., 1.}, {0., 1., 0.45, 0.7}, {0.45, 0.7, 0.45, 0.}}},
    {3, {{0., 0., 0., 1.}, {0., 0.78, 0.38, 0.5}, {0.38, 0.5, 0., 0.22}}},
    {3, {{0., 0., 0., 1.}, {0., 1., 0.42, 0.74}, {0., 0.7, 0.42, 0.44}}},
    {4, {{0., 0., 0., 1.}, {0., 1., 0.42, 0.76}, {0.42, 0.76, 0., 0.5}, {0., 0.5, 0.46, 0.}}},
    {2, {{0.38, 0.82, 0., 0.5}, {0., 0.5, 0.38, 0.18}}},
    {2, {{0., 0., 0.62, 1.}, {0., 1., 0.62, 0.}}},
    {3, {{0., 0., 0., 1.}, {0., 1., 0.4, 0.76}, {0.4, 0.76, 0., 0.52}}},
    {3, {{0., 0., 0., 1.}, {0.5, 0., 0.5, 1.}, {0., 0.66, 0.5, 0.36}}},
    {2, {{0.25, 0., 0.25, 1.}, {0., 0.64, 0.5, 0.38}}},
    {1, {{0., 0., 0., 1.}}},
    {4, {{0.32, 0.96, 0., 0.7}, {0., 0.7, 0.32, 0.44}, {0.2, 0.56, 0.52, 0.3}, {0.52, 0.3, 0.2, 0.04}}},
    {3, {{0.26, 0., 0.26, 1.}, {0.26, 1., 0.52, 0.78}, {0.26, 0., 0., 0.22}}},
    {5, {{0., 0., 0., 1.}, {0., 1., 0.24, 0.74}, {0.24, 0.74, 0.48, 1.}, {0., 0., 0.24, 0.26}, {0.24, 0.26, 0.48, 0.}}},
    {3, {{0.32, 0., 0.32, 1.}, {0.32, 0.52, 0., 0.96}, {0.32, 0.52, 0.64, 0.96}}},
    {3, {{0.4, 1., 0., 0.68}, {0., 0.68, 0.4, 0.34}, {0.4, 0.34, 0., 0.}}},
    {3, {{0.32, 0., 0.32, 1.}, {0.32, 1., 0., 0.7}, {0.32, 1., 0.64, 0.7}}},
    {5, {{0., 0., 0., 1.}, {0., 1., 0.4, 0.75}, {0.4, 0.75, 0., 0.5}, {0., 0.5, 0.4, 0.25}, {0.4, 0.25, 0., 0.}}},
    {4, {{0., 0., 0., 1.}, {0.6, 0., 0.6, 1.}, {0., 1., 0.3, 0.7}, {0.3, 0.7, 0.6, 1.}}},
    {4, {{0., 0., 0., 1.}, {0.6, 0., 0.6, 1.}, {0., 1., 0.6, 0.54}, {0.6, 1., 0., 0.54}}},
    {2, {{0., 0., 0., 1.}, {0., 1., 0.4, 0.7}}},
    {4, {{0.32, 0.84, 0., 0.5}, {0., 0.5, 0.32, 0.16}, {0.32, 0.16, 0.64, 0.5}, {0.64, 0.5, 0.32, 0.84}}},
    {4, {{0., 0., 0., 1.}, {0.62, 0., 0.62, 1.}, {0., 1., 0.62, 0.}, {0., 0., 0.62, 1.}}},
    {4, {{0.3, 1., 0., 0.66}, {0.3, 1., 0.6, 0.66}, {0., 0.66, 0.6, 0.}, {0.6, 0.66, 0., 0.}}},
};
/// The next letter of a text; `at` goes past it. False: it is no UTF-8.
static bool next_letter(const char *s, size_t n, size_t *at, uint32_t *out) {
    const uint8_t *p = (const uint8_t *)s;
    if (*at >= n) return false;
    uint32_t c = p[*at], many = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
    static const uint32_t LEAST[5] = {0, 0, 0x80, 0x800, 0x10000};
    if (!many || many > n - *at) return false;
    if (many > 1) c &= 0x7Fu >> many;
    for (uint32_t i = 1; i < many; i++) { uint8_t b = p[*at + i]; if (b >> 6 != 2) return false; c = c << 6 | (b & 63); }
    if (c < SPOT(LEAST, many) || c > 0x10FFFF || (c >= 0xD800 && c < 0xE000)) return false;
    *at += many;
    *out = c;
    return true;
}
static const uint32_t FUTHARK[24] = {0x16A0, 0x16A2, 0x16A6, 0x16A8, 0x16B1, 0x16B2, 0x16B7, 0x16B9, 0x16BA, 0x16BE, 0x16C1, 0x16C3, 0x16C7, 0x16C8, 0x16C9, 0x16CA, 0x16CF, 0x16D2, 0x16D6, 0x16D7, 0x16DA, 0x16DC, 0x16DE, 0x16DF};
static int rune_of(uint32_t c) { for (int i = 0; i < 24; i++) if (FUTHARK[i] == c) return i; return -1; }
/// A letter made small, as far as a rune could come of it; Turkish's dotted I is two.
static uint32_t small_letter(uint32_t c) {
    if ((c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7)) return c + 32;
    return c == 0x212A ? 'k' : c == 0x212B ? 0xE5 : c;
}
static int sound_of(uint32_t c) {
    static const struct { uint32_t c; int rune; } SOUNDS[] = {
        {'f', 0}, {'u', 1}, {0xFC, 1}, {0xFE, 2}, {'a', 3}, {0xE4, 3}, {0xE5, 3}, {'r', 4}, {'k', 5}, {'c', 5}, {'q', 5}, {'g', 6}, {'w', 7}, {'v', 7}, {'h', 8}, {'n', 9}, {'i', 10}, {'j', 11}, {'y', 11},
        {0xEF, 12}, {'p', 13}, {'z', 14}, {'x', 14}, {'s', 15}, {'t', 16}, {'b', 17}, {'e', 18}, {'m', 19}, {'l', 20}, {'d', 22}, {0xF0, 22}, {'o', 23}, {0xF6, 23}, {0xF8, 23}};
    for (size_t i = 0; i < sizeof SOUNDS / sizeof *SOUNDS; i++) if (SOUNDS[i].c == c) return SOUNDS[i].rune;
    return -1;
}
/// The runes a text is written in: runes as they are, letters by their sound; -1 where there is none.
static void runes(Mem *mem, Ids c, Ids *out) {
    Ids s = {0};
    for (size_t i = 0; i < c.n; i++) { if (AT(c, i) == 0x130) { PUSH(mem, s, 'i'); PUSH(mem, s, 0x307u); } else PUSH(mem, s, small_letter(AT(c, i))); }
    for (size_t i = 0; i < s.n; i++) {
        uint32_t a = AT(s, i), b = i + 1 < s.n ? AT(s, i + 1) : 0;
        int own = rune_of(a);
        if (own < 0 && a == 't' && b == 'h') { own = 2; i++; } else if (own < 0 && a == 'n' && b == 'g') { own = 21; i++; } else if (own < 0) own = sound_of(a);
        PUSH(mem, *out, (uint32_t)own);
    }
}

// ---- written
/// Something quoted as Rust's `{:?}` does it, as far as it is seen or is not.
static const char *quoted(Mem *mem, const char *s, size_t n, char mark) {
    LIST(char, Chars);
    Chars out = {0};
    static const char HEX[] = "0123456789abcdef";
    PUSH(mem, out, mark);
    for (size_t at = 0; at < n;) {
        size_t from = at;
        uint32_t c;
        if (!next_letter(s, n, &at, &c)) break;
        char plain = c == '\n' ? 'n' : c == '\r' ? 'r' : c == '\t' ? 't' : c == 0 ? '0' : c == '\\' ? '\\' : c == (uint32_t)mark ? mark : 0;
        if (plain) { PUSH(mem, out, '\\'); PUSH(mem, out, plain); }
        else if (c < 32 || (c >= 127 && c < 160) || c == 0xAD) { PUSH(mem, out, '\\'); PUSH(mem, out, 'u'); PUSH(mem, out, '{'); if (c > 15) PUSH(mem, out, HEX[c >> 4]); PUSH(mem, out, HEX[c & 15]); PUSH(mem, out, '}'); }
        else for (size_t i = from; i < at; i++) PUSH(mem, out, s[i]);
    }
    PUSH(mem, out, mark);
    PUSH(mem, out, (char)0);
    return out.p;
}
typedef struct { Flats all; double align; } Page;
static void set_line(Mem *mem, Page *page, Flats line, double end, size_t row, double high) {
    for (size_t i = 0; i < line.n; i++) {
        D2s l = AT(line, i);
        for (size_t j = 0; j < l.n; j++) { D2 *p = &AT(l, j); *p = d2(p->c[0] - end * page->align, p->c[1] - (double)row * high); }
        PUSH(mem, page->all, l);
    }
}
/// A line of runes, each stroke a bar `w` wide.
static double runes_line(Mem *mem, Ids c, double size, double spacing, double w, Flats *line) {
    Ids all = {0};
    double x = 0.;
    runes(mem, c, &all);
    for (size_t i = 0; i < all.n; i++) {
        uint32_t r = AT(all, i);
        if (r >= 24) { x += size * 0.4 * spacing; continue; }
        double far = 0.;
        for (int k = 0; k < RUNES[r].n; k++) { far = most(far, RUNES[r].at[k][0]); far = most(far, RUNES[r].at[k][2]); }
        far *= size;
        for (int k = 0; k < RUNES[r].n; k++) {
            const double *s = RUNES[r].at[k];
            D2 a = d2(x + s[0] * size, s[1] * size), b = d2(x + s[2] * size, s[3] * size);
            double l = most(hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]), 1e-12);
            D2 d = d2((b.c[0] - a.c[0]) / l * w / 2., (b.c[1] - a.c[1]) / l * w / 2.);
            a = d2(a.c[0] - d.c[0], a.c[1] - d.c[1]); b = d2(b.c[0] + d.c[0], b.c[1] + d.c[1]);
            D2s bar = {0};
            PUSH(mem, bar, d2(a.c[0] + d.c[1], a.c[1] - d.c[0])); PUSH(mem, bar, d2(b.c[0] + d.c[1], b.c[1] - d.c[0]));
            PUSH(mem, bar, d2(b.c[0] - d.c[1], b.c[1] + d.c[0])); PUSH(mem, bar, d2(a.c[0] - d.c[1], a.c[1] + d.c[0]));
            PUSH(mem, *line, bar);
        }
        x += far + size * 0.3 * spacing;
    }
    return most(x - size * 0.3 * spacing, 0.);
}
Why letter_written_n(Mem *mem, const char *text, size_t all, double size, const char *font, double spacing, double align, double wide_, const Fonts *fonts, const Flatwork *flat, Letters *out) {
    Page page = {.align = align};
    bool cut = !strcmp(font, "runes"), sans = !strcmp(font, "sans");
    Font face = {0};
    if (!cut) {
        if (!fonts) return "there is no font here";
        const FontFile *f = sans ? &fonts->sans : &fonts->serif;
        const char *why = font_open(f->p, f->n, &face);
        if (why) return why;
    }
    double cap = (double)(face.high > 1 ? face.high : 1), k = size / cap;
    size_t row = 0;
    for (size_t at = 0; at < all; row++) {
        // One line; what ends it is not of it.
        const char *end = memchr(text + at, '\n', all - at);
        size_t to = end ? (size_t)(end - text) : all, next = end ? to + 1 : to;
        if (end && to > at && text[to - 1] == '\r') to--;
        Ids c = {0}, from = {0};
        while (at < to) { uint32_t one; PUSH(mem, from, (uint32_t)at); if (!next_letter(text, to, &at, &one)) return "the text is no UTF-8"; PUSH(mem, c, one); }
        PUSH(mem, from, (uint32_t)to);
        at = next;
        Flats line = {0};
        if (cut) { double x = runes_line(mem, c, size, spacing, size * wide_, &line); set_line(mem, &page, line, x, row, size * 1.5); continue; }
        double x = 0.;
        for (size_t i = 0; i < c.n; i++) {
            uint16_t g;
            if (!font_letter(&face, AT(c, i), &g)) return solid_why(mem, "the %s font has no %s; it has the letters of western Europe%s", font, quoted(mem, text + AT(from, i), AT(from, i + 1) - AT(from, i), '\''), rune_of(AT(c, i)) >= 0 ? ", and font=\"runes\" the runes" : "");
            Pen pen = {.mem = mem, .near = cap * 0.004};
            FontPen by = {&pen, letter_start, letter_line, letter_bend};
            font_draw(&face, g, &by);
            for (size_t j = 0; j < pen.all.n; j++) { D2s l = AT(pen.all, j); for (size_t q = 0; q < l.n; q++) { D2 *p = &AT(l, q); *p = d2(x + p->c[0] * k, p->c[1] * k); } PUSH(mem, line, l); }
            x += (double)font_wide(&face, g) * k + size * 0.05 * (spacing - 1.) * 2.;
        }
        set_line(mem, &page, line, x, row, size * 1.7);
    }
    // A font's outlines go clockwise.
    if (!cut && area_of(&page.all) < 0.) turn_over(&page.all);
    *out = letter_regions(mem, page.all, flat);
    return out->n ? NULL : "there is nothing to write";
}
Why letter_written(Mem *mem, const char *text, double size, const char *font, double spacing, double align, double wide, const Fonts *fonts, const Flatwork *flat, Letters *out) { return letter_written_n(mem, text, strlen(text), size, font, spacing, align, wide, fonts, flat, out); }
void letter_middle(Letters *l, double size) {
    for (size_t i = 0; i < l->n; i++) {
        Letter *o = &AT(*l, i);
        for (size_t j = 0; j < o->outer.n; j++) AT(o->outer, j).c[1] -= size / 2.;
        for (size_t h = 0; h < o->holes.n; h++) for (size_t j = 0; j < AT(o->holes, h).n; j++) AT(AT(o->holes, h), j).c[1] -= size / 2.;
    }
}

// ---- an SVG's path
typedef struct { Mem *mem; const char *d; size_t n, i; } Path;
static bool digit(char c) { return c >= '0' && c <= '9'; }
static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static char seen_at(const Path *p, size_t i) { return i < p->n ? p->d[i] : 0; }
static void skip(Path *p) { while (p->i < p->n && (strchr(" \t\n\f\r,", p->d[p->i]) && p->d[p->i])) p->i++; }
/// Some bytes as a number, if they are one.
static bool number_in(Mem *mem, const char *s, size_t n, double *out) {
    size_t i = 0, had = 0;
    if (i < n && (s[i] == '-' || s[i] == '+')) i++;
    while (i < n && digit(s[i])) { i++; had++; }
    if (i < n && s[i] == '.') { i++; while (i < n && digit(s[i])) { i++; had++; } }
    if (!had) return false;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) { i++; if (i < n && (s[i] == '-' || s[i] == '+')) i++; size_t from = i; while (i < n && digit(s[i])) i++; if (i == from) return false; }
    if (i != n) return false;
    char small_[64], *to = small_;
    if (n >= sizeof small_) { size_t cap = 0; to = mem_grow(mem, NULL, &cap, n + 1, 1); }
    memcpy(to, s, n);
    to[n] = 0;
    *out = strtod(to, NULL);
    return true;
}
static bool number(Path *p, double *out) {
    skip(p);
    size_t from = p->i;
    bool dot = false;
    if (seen_at(p, p->i) == '-' || seen_at(p, p->i) == '+') p->i++;
    while (digit(seen_at(p, p->i)) || (seen_at(p, p->i) == '.' && !dot)) { dot |= p->d[p->i] == '.'; p->i++; }
    if (seen_at(p, p->i) == 'e' || seen_at(p, p->i) == 'E') { p->i++; if (seen_at(p, p->i) == '-' || seen_at(p, p->i) == '+') p->i++; while (digit(seen_at(p, p->i))) p->i++; }
    return number_in(p->mem, p->d + from, p->i - from, out);
}
static bool flag(Path *p, bool *out) { skip(p); char c = seen_at(p, p->i); if (p->i < p->n) p->i++; *out = c == '1'; return c == '0' || c == '1'; }
static bool within_letter(const Path *p, size_t i) { return i < p->n && ((uint8_t)p->d[i] >> 6) == 2; }
static Why wrong(const Path *p, size_t i, const char *what) {
    size_t a = i > 8 ? i - 8 : 0, b = i + 8 < p->n ? i + 8 : p->n;
    while (a && within_letter(p, a)) a--;
    while (within_letter(p, b)) b++;
    return solid_why(p->mem, "the path goes wrong at character %zu (%s): %s", i, what, quoted(p->mem, p->d + a, b > a ? b - a : 0, '"'));
}
Why letter_svg(Mem *mem, const char *d, const Maybe *size, Flats *out) { return letter_svg_n(mem, d, strlen(d), size, out); }
Why letter_svg_n(Mem *mem, const char *d, size_t n, const Maybe *size, Flats *out) {
    Path p = {mem, d, n, 0};
    double most_ = 1e-9;
    uint32_t one;
    for (size_t i = 0; i < p.n;) if (!next_letter(d, p.n, &i, &one)) return "the path is no UTF-8";
    // The scale of its numbers tells how fine its curves are to be.
    for (size_t i = 0, from = 0; i <= p.n; i++) if (i == p.n || !(digit(d[i]) || d[i] == '.')) { double x; if (number_in(mem, d + from, i - from, &x)) most_ = most(most_, x); from = i + 1; }
    Pen pen = {.mem = mem, .near = most_ * 1e-3};
    char cmd = 0, was = 0;                          // `was`: the kind of curve before, whose handle goes on in the next
    D2 start = d2(0., 0.), hand = start, q[3];
    for (;;) {
        skip(&p);
        if (p.i >= p.n) break;
        if (letter(d[p.i])) cmd = d[p.i++]; else if (!cmd || cmd == 'z' || cmd == 'Z') return wrong(&p, p.i, "a letter such as M or L should come first");
        bool on = cmd >= 'a', large = false, sweep = false;
        D2 from = on ? pen.at : d2(0., 0.);
        size_t at = p.i;
        char kind = on ? (char)(cmd - 32) : cmd, before = was;
        was = 0;
        size_t many = strchr("MLT", kind) ? 1 : strchr("SQ", kind) ? 2 : kind == 'C' ? 3 : 0;
        for (size_t i = 0; i < many * 2; i++) { double x; if (!number(&p, &x)) return wrong(&p, at, "a number is missing"); q[i / 2].c[i % 2] = x + from.c[i % 2]; }
        D2 on_ = pen.at;                            // the handle before, on the other side
        if (before == (kind == 'S' ? 'C' : 'Q')) on_ = d2(2. * pen.at.c[0] - hand.c[0], 2. * pen.at.c[1] - hand.c[1]);
        double x, r[3];
        switch (kind) {
            case 'M': pen_start(&pen, q[0]); start = q[0]; cmd = on ? 'l' : 'L'; break;
            case 'L': pen_to(&pen, q[0]); break;
            case 'H': if (!number(&p, &x)) return wrong(&p, at, "a number is missing"); pen_to(&pen, d2(x + from.c[0], pen.at.c[1])); break;
            case 'V': if (!number(&p, &x)) return wrong(&p, at, "a number is missing"); pen_to(&pen, d2(pen.at.c[0], x + from.c[1])); break;
            case 'C': pen_cubic(&pen, q[0], q[1], q[2]); was = 'C'; hand = q[1]; break;
            case 'S': pen_cubic(&pen, on_, q[0], q[1]); was = 'C'; hand = q[0]; break;
            case 'Q': pen_quad(&pen, q[0], q[1]); was = 'Q'; hand = q[0]; break;
            case 'T': pen_quad(&pen, on_, q[0]); was = 'Q'; hand = on_; break;
            case 'A': {
                bool all = number(&p, &r[0]) && number(&p, &r[1]) && number(&p, &r[2]) && flag(&p, &large) && flag(&p, &sweep) && number(&p, &q[0].c[0]) && number(&p, &q[0].c[1]);
                if (!all) return wrong(&p, at, "an arc is rx ry turn large sweep x y");
                pen_arc(&pen, r[0], r[1], r[2], large, sweep, d2(q[0].c[0] + from.c[0], q[0].c[1] + from.c[1]));
                break;
            }
            case 'Z': pen.at = start; break;
            default: return wrong(&p, at, solid_why(mem, "'%c' is no command of a path", kind));
        }
    }
    *out = (Flats){0};
    D2 lo = d2(DBL_MAX, DBL_MAX), hi = d2(-DBL_MAX, -DBL_MAX);
    for (size_t i = 0; i < pen.all.n; i++) {
        D2s l = AT(pen.all, i);
        if (l.n < 3) continue;
        for (size_t j = 0; j < l.n; j++) { D2 *v = &AT(l, j); v->c[1] = -v->c[1]; for (int k = 0; k < 2; k++) { lo.c[k] = least(lo.c[k], v->c[k]); hi.c[k] = most(hi.c[k], v->c[k]); } }
        PUSH(mem, *out, l);
    }
    if (!out->n) return "the path has no outline of three points or more";
    const Why much = letter_tangled(mem, *out);
    if (much) return much;
    if (!size || !size->has) return NULL;
    double k = size->x / most(most(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]), 1e-12);
    for (size_t i = 0; i < out->n; i++) for (size_t j = 0; j < AT(*out, i).n; j++) { D2 *v = &AT(AT(*out, i), j); for (int c = 0; c < 2; c++) v->c[c] = (v->c[c] - (lo.c[c] + hi.c[c]) / 2.) * k; }
    return NULL;
}
