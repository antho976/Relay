// A sign that hangs over a street: a box of sheet metal with a frame round it, and on both its faces a word in glass tubes, drawn stroke
// by stroke as a bender of glass does it, held off the metal by clips, their ends in black caps. The C of src/world/sign.rs.
#include "world/props.h"

enum { BOARD_, FRAME_, TUBES };
/// The strokes of a letter, each a line of places 0..4 across and 0..6 up.
static const char *strokes(uint8_t c) {
    switch (c) {
        case 'A': return "00 26 40;12 32";
        case 'B': return "00 06 36 45 44 33 03;33 42 41 30 00";
        case 'C': return "45 36 16 05 01 10 30 41";
        case 'D': return "00 06 26 44 42 20 00";
        case 'E': return "40 00 06 46;03 33";
        case 'F': return "00 06 46;03 33";
        case 'G': return "45 36 16 05 01 10 30 41 43 23";
        case 'H': return "00 06;40 46;03 43";
        case 'I': return "20 26";
        case 'J': return "01 10 30 41 46";
        case 'K': return "00 06;46 03 40";
        case 'L': return "06 00 40";
        case 'M': return "00 06 23 46 40";
        case 'N': return "00 06 40 46";
        case 'O': case '0': return "20 10 01 05 16 36 45 41 30 20";
        case 'P': return "00 06 36 45 44 33 03";
        case 'Q': return "20 10 01 05 16 36 45 41 30 20;31 40";
        case 'R': return "00 06 36 45 44 33 03;23 40";
        case 'S': return "41 30 10 01 02 13 33 44 45 36 16 05";
        case 'T': return "20 26;06 46";
        case 'U': return "06 01 10 30 41 46";
        case 'V': return "06 20 46";
        case 'W': return "06 10 24 30 46";
        case 'X': return "00 46;06 40";
        case 'Y': return "06 23 46;23 20";
        case 'Z': return "06 46 00 40";
        case '1': return "15 26 20";
        case '2': return "05 16 36 45 44 00 40";
        case '3': return "05 16 36 45 44 33 42 41 30 10 01";
        case '4': return "30 36 02 42";
        case '5': return "46 06 03 33 42 41 30 10 01";
        case '6': return "45 36 16 05 01 10 30 41 42 33 03";
        case '7': return "06 46 10";
        case '8': return "13 04 05 16 36 45 44 33 13 02 01 10 30 41 42 33";
        case '9': return "01 10 30 41 45 36 16 05 04 13 43";
        case '-': return "13 33";
        case '.': return "20 21";
        case '!': return "26 22;20 21";
        default: return "";
    }
}

static void tube(Works *w, size_t part, D3s p, double r) {
    Mem *m = w->m; Frames line = curve_frames(m, p, false, NULL); size_t seg = (size_t[]){10, 6, 4, 3}[lower_n(w->level, 3)]; V3Rows rings = {0}; Floats us = {0}, vs = {0}; D2s flat = {0}; Skin *k = mason_part(w, part);
    if (line.n < 2) return;
    for (size_t i = 0; i < line.n; i++) {
        const Frame *f = &line.p[i]; V3s ring = v3s_of(m, seg);
        for (size_t j = 0; j < seg; j++) { double a = TAU64 * (double)j / (double)seg; ring.p[j] = small(dadd(f->at, dadd(dmul(f->x, cos(a) * r), dmul(f->y, sin(a) * r)))); }
        PUSH(m, rings, ring);
        PUSH(m, us, (float)f->run);
    }
    for (size_t j = 0; j <= seg; j++) PUSH(m, vs, (float)(TAU64 * r * (double)j / (double)seg));
    for (size_t j = 0; j < seg; j++) { double a = TAU64 * (double)j / (double)seg; PUSH(m, flat, d2(cos(a) * r, sin(a) * r)); }
    k->soft = true;
    skin_rings(m, k, rings.p, rings.n, us, vs, false);
    k->soft = false;
    skin_cap(m, k, rings.p[0], flat, false);
    skin_cap(m, k, LAST(rings), flat, true);
    mason_one(w, part);
}
/// A bent line: every corner cut twice, as glass is bent round and not broken.
static D2s bent(Mem *m, D2s p) {
    for (int turn = 0; turn < 2; turn++) {
        D2s q = {0};
        PUSH(m, q, AT(p, 0));
        for (size_t i = 0; i + 1 < p.n; i++) for (int k = 0; k < 2; k++) { double t = k ? 0.78 : 0.22; D2 a = p.p[i], b = p.p[i + 1]; PUSH(m, q, d2(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t)); }
        PUSH(m, q, LAST(p));
        p = q;
    }
    return p;
}

/// A place on a face: `s` -1 the front, 1 the back.
typedef struct { D3 at; double s; } Faced;
static D3 screw_at(const void *of, D3 p) { const Faced *q = of; return d3(q->at.c[0] + p.c[0], q->at.c[1] + q->s * p.c[2], q->at.c[2] + p.c[1]); }
static D3 clip_at(const void *of, D3 p) { const Faced *q = of; return d3(q->at.c[0] + p.c[0], q->at.c[1] + q->s * (p.c[2] - 0.004), q->at.c[2] + p.c[1]); }
static D3 carted_by(const void *of, D3 p) { const D3 *q = of; return d3(q->c[0] + p.c[0], p.c[1], q->c[2] + p.c[2]); }
static D3 on_board(double s, double y, D2 q, double d) { return d3(-s * q.c[0], s * (y + d), q.c[1]); }

/// Its middle is the origin, the word reads to -y and to +y; it hangs by two rods from a bar over it.
void sign_hang(Works *w, const RProp *s) {
    Mem *m = w->m; double x = s->size.c[0] / 2., y = s->size.c[1] / 2., z = s->size.c[2] / 2., f = within(z * 0.10, 0.02, 0.05); Cut sheet = CUT(0.006, 0.0015, 0., 0, 0.), bar = CUT(0.004, 0.0006, 0., 0, 0.), post = cut_bevel(bar, 0.), over = cut_bevel(bar, 0.003);
    mason_block(w, BOARD_, d3(-x, -y, -z), d3(x, y, z), &sheet, FLAT_);
    // A frame round either face, screwed on.
    for (int e = -1; e < 2; e += 2) {
        double a = e < 0 ? -y - 0.016 : y - 0.004, b = e < 0 ? -y + 0.004 : y + 0.016;
        mason_block(w, FRAME_, d3(-x - 0.008, a, z - f), d3(x + 0.008, b, z + 0.008), &bar, FLAT_);
        mason_block(w, FRAME_, d3(-x - 0.008, a, -z - 0.008), d3(x + 0.008, b, -z + f), &bar, FLAT_);
        mason_block(w, FRAME_, d3(-x - 0.008, a, -z + f), d3(-x + f, b, z - f), &bar, FLAT_);
        mason_block(w, FRAME_, d3(x - f, a, -z + f), d3(x + 0.008, b, z - f), &bar, FLAT_);
        if (w->level > 0) continue;
        size_t n = many_of(most(round(x * 2. / 0.28), 2.));
        for (size_t i = 0; i <= n; i++) for (int k = 0; k < 2; k++) mason_turned(w, FRAME_, D2S(d2(0.0075, -0.001), d2(0.006, 0.003), d2(0., 0.0045)), 8, (Swell){0}, MAP(screw_at, (Faced){d3((x - f / 2.) * (2. * (double)i / (double)n - 1.), e < 0 ? a : b, k ? z - f / 2. : -z + f / 2.), e}));
    }
    // The word, as large as the board lets it be.
    Text word = s->kind; size_t letters = 0;
#define STARTS(c) (((uint8_t)(c) & 0xC0) != 0x80)
    for (size_t i = 0; i < word.n; i++) letters += STARTS(word.p[i]);
    double many = (double)letters, high = (z * 2. - 2. * f) * 0.62, wide_ = least(high * 0.56, (x * 2. - 2. * f) * 0.90 / most(many * 1.42 - 0.42, 1.)), step = wide_ * 1.42, r = within(high * 0.030, 0.007, 0.016), off = 0.046;
    for (int two = 0; two < 2; two++) {
        double e = two ? 1. : -1.; size_t nth = 0;
        for (size_t i = 0; i < word.n; i++) {
            if (!STARTS(word.p[i])) continue;
            double left = ((double)nth++ - (many - 1.) / 2.) * step - wide_ / 2.;
            for (const char *l = strokes((uint8_t)word.p[i]); *l;) {
                D2s p = {0}; D3s run = {0};
                for (; *l && *l != ';'; l += l[2] == ' ' ? 3 : 2) PUSH(m, p, d2(left + (l[0] - '0') / 4. * wide_, ((l[1] - '0') / 6. - 0.5) * high));
                if (*l) l++;
                p = bent(m, p);
                D2 ends[2] = {p.p[0], LAST(p)};
                // Its two ends go back into the box, through caps.
                PUSH(m, run, on_board(e, y, ends[0], 0.012));
                for (size_t j = 0; j < p.n; j++) PUSH(m, run, on_board(e, y, p.p[j], off));
                PUSH(m, run, on_board(e, y, ends[1], 0.012));
                tube(w, TUBES, run, r);
                for (int k = 0; k < 2; k++) { D3 c = on_board(e, y, ends[k], 0.); tube(w, FRAME_, D3S(c, dadd(c, d3(0., e * 0.030, 0.))), r * 1.7); }
                if (w->level > 0) continue;
                // A clip about every hand's breadth: a post, and a ring round the glass.
                double long_ = -0.;
                for (size_t j = 0; j + 1 < p.n; j++) long_ += hypot(p.p[j + 1].c[0] - p.p[j].c[0], p.p[j + 1].c[1] - p.p[j].c[1]);
                size_t n = many_of(round(long_ / 0.16));
                for (size_t k = 1; k < n; k++) {
                    D3 c = on_board(e, y, AT(p, k * (p.n - 1) / n), off);
                    mason_block(w, FRAME_, d3(c.c[0] - 0.0035, least(c.c[1], e * y), c.c[2] - 0.0035), d3(c.c[0] + 0.0035, most(c.c[1], e * y), c.c[2] + 0.0035), &post, FLAT_);
                    mason_turned(w, FRAME_, D2S(d2(r * 1.05, 0.), d2(r * 1.30, 0.), d2(r * 1.30, 0.008), d2(r * 1.05, 0.008)), 10, (Swell){0}, MAP(clip_at, (Faced){c, e}));
                }
            }
        }
    }
    // What it hangs by, and the wire that feeds it.
    for (int e = -1; e < 2; e += 2) {
        double q = e < 0 ? -x * 0.72 : x * 0.72;
        tube(w, FRAME_, D3S(d3(q, 0., z - 0.01), d3(q, 0., z + 0.16)), 0.009);
        mason_turned(w, FRAME_, D2S(d2(0.026, 0.), d2(0.026, 0.008), d2(0.012, 0.014), d2(0.012, 0.03)), 12, (Swell){0}, MAP(carted_by, (D3){{q, 0., z}}));
    }
    mason_block(w, FRAME_, d3(-x * 0.95, -0.014, z + 0.15), d3(x * 0.95, 0.014, z + 0.178), &over, FLAT_);
    D3s wire = {0};
    for (int i = 0; i <= 12; i++) { double t = i / 12.; PUSH(m, wire, d3(x * (0.72 + 0.20 * t), 0.018 + 0.02 * sin(t * 3.1), z + 0.15 - 0.17 * sqrt(1. - square(2. * t - 1.)) * 0.55 - 0.15 * (1. - t))); }
    tube(w, FRAME_, wire, 0.005);
}

/// A board of a post, seen from its front: x the way it points from the post's middle, z up from its own middle, y from its middle to who reads it; `back`: the
/// other side of it, where the word goes on the same way for who stands there.
typedef struct { double z, sn, cs; bool back; } Pointed;
static D3 point_at(const void *of, D3 p) { const Pointed *q = of; const double y = q->back ? p.c[1] : -p.c[1]; return d3(p.c[0] * q->cs - y * q->sn, p.c[0] * q->sn + y * q->cs, q->z + p.c[2]); }
/// A stroke of a letter: x along it, z across it, y out of the board.
typedef struct { const Pointed *on; D2 at, way; } Stroke;
static D3 stroke_at(const void *of, D3 p) { const Stroke *q = of; return point_at(q->on, d3(q->at.c[0] + q->way.c[0] * p.c[0] - q->way.c[1] * p.c[2], p.c[1], q->at.c[1] + q->way.c[1] * p.c[0] + q->way.c[0] * p.c[2])); }
/// It stands where ways part: a post with a board for each word, each pointing its own way, the word cut out of thin wood and painted on both its
/// sides. The words have a | between them. Its foot is the origin.
void sign_post(Works *w, const RProp *s) {
    Mem *m = w->m; const double high = s->size.c[2], tall = s->size.c[1], t = 0.017, post = 0.062; const Cut wood = {.bevel = w->level ? 0. : 0.007, .rough = 0.003, .grain = 2, .knock = 0.05}, bar = {.bevel = 0., .rough = 0.}; const Text all = s->kind; size_t nth = 0; double z = high - 0.12 - tall / 2.;
    mason_block(w, 0, d3(-post, -post, -0.6), d3(post, post, high), &wood, FLAT_);
    // Cut to a point, so that rain runs off its end.
    for (int k = 0; k < 3; k++) { const double a = post * (1.10 - 0.36 * k), h = high + 0.028 * k; mason_block(w, 0, d3(-a, -a, h - 0.002), d3(a, a, h + 0.028), &bar, FLAT_); }
    for (size_t from = 0; from <= all.n; nth++) {
        size_t to = from; double letters = 0.;
        for (; to < all.n && all.p[to] != '|'; to++) letters += STARTS(all.p[to]);
        const double letter = tall * 0.56, wide_ = letter * 0.52, step = wide_ * 1.45, long_ = letters * step + 0.22, turn = nth % 2 ? PI64 : 0., off = FROM(w->d, -0.32, 0.32) + (nth > 1 ? (nth % 2 ? 0.8 : -0.8) : 0.), a = turn + off, start = post * 0.2;
        const Pointed on = {z, sin(a), cos(a), false}, back = {z, sin(a), cos(a), true}; const double x1 = start + long_ + post, x2 = x1 + tall * 0.42;
        const D2s board = D2S(d2(-0.16, -tall / 2.), d2(x1, -tall / 2.), d2(x2, 0.), d2(x1, tall / 2.), d2(-0.16, tall / 2.)); const double y0 = post + 0.001 + 0.004 * (double)nth;
        mason_slab(w, 0, &board, 1, y0, y0 + 2. * t, MAP(point_at, on));
        for (int side = 0; side < 2; side++) {
            size_t i = 0;
            // On its back it reads towards the post, where the front reads away from it: there the letters begin at the point.
            const double face = side ? -y0 : y0 + 2. * t; const bool away = !side;
            const Pointed *q = side ? &back : &on;
            for (size_t c = from; c < to; c++) {
                if (!STARTS(all.p[c])) continue;
                const char *g = strokes((uint8_t)all.p[c]); const double slot = (double)(away ? i : (size_t)letters - 1 - i) * step + start + post + 0.11; i++;
                D2 was = {{0., 0.}}; bool any = false;
                if (w->level > 2) continue;
                for (; *g; g++) {
                    if (*g == ' ') continue;
                    if (*g == ';') { any = false; continue; }
                    const double u = (double)(*g - '0') / 4. * wide_, v = ((double)(g[1] - '0') / 6. - 0.5) * letter; const D2 now = d2(slot + (away ? u : wide_ - u), v); g++;
                    if (any) {
                        const double l = hypot(now.c[0] - was.c[0], now.c[1] - was.c[1]); const Stroke k = {q, was, d2((now.c[0] - was.c[0]) / l, (now.c[1] - was.c[1]) / l)}; const double r = letter * 0.075;
                        mason_block(w, 1, d3(-r * 0.8, face - 0.002, -r), d3(l + r * 0.8, face + 0.005, r), &bar, MAP(stroke_at, k));
                    }
                    was = now; any = true;
                }
            }
        }
        z -= tall + 0.05;
        from = to + 1;
    }
}
