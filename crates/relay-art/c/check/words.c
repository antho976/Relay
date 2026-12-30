// Words that read back to front: a row of letters in a colour picture, held against the letters of the two fonts we have, and against those in a mirror;
// and which way round the picture lies where they are. A row that is not surely letters is none.
#include <math.h>
#include "check/spoilt.h"
#include "model/font.h"
#include "model/model.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
extern const Fonts make_fonts;
enum { SIDE = 20, MOST = 3000, WIDEST = 1024 };
/// A letter as large as its own box: a bit for each of so many places, and how wide that box is for its height.
typedef struct { uint32_t row[SIDE]; int full; double wide; char is; } Stamp;
LIST(Stamp, Stamps);
typedef struct { V2 from, now; V2s line; } Pen;           // two points for each side of it
LIST(int32_t, Marks);
typedef struct { int x0, y0, x1, y1; size_t px; int32_t is; } Blot;
LIST(Blot, Blots);
typedef struct { Mem *m; Pen p; } Writer;
static void side(Writer *w, V2 to) { PUSH(w->m, w->p.line, w->p.now); PUSH(w->m, w->p.line, to); w->p.now = to; }
static void starts(void *of, V2 p) { Writer *w = of; if (w->p.line.n) side(w, w->p.from); w->p.from = w->p.now = p; }
static void lines(void *of, V2 p) { side(of, p); }
static void bends(void *of, V2 a, V2 p) {
    Writer *w = of;
    const V2 o = w->p.now;
    for (int k = 1; k <= 6; k++) { const float t = (float)k / 6.f, q = 1.f - t; side(w, (V2){{q * q * o.c[0] + 2.f * q * t * a.c[0] + t * t * p.c[0], q * q * o.c[1] + 2.f * q * t * a.c[1] + t * t * p.c[1]}}); }
}
static void counted(Stamp *s) { s->full = 0; for (int k = 0; k < SIDE; k++) s->full += __builtin_popcount(SPOT(s->row, k)); }
static Stamps stamps(Mem *m) {
    static const char ALL[] = "ABCDEFGHJKLMNPQRSTUVWXYZ023456789abdefghkmnpqrtuy";
    Stamps l = {0};
    for (int f = 0; f < 2; f++) for (const char *c = ALL; *c; c++) {
        const FontFile *file = f ? &make_fonts.sans : &make_fonts.serif;
        Font font;
        uint16_t id;
        Writer w = {m, {{{0.f, 0.f}}, {{0.f, 0.f}}, {0}}};
        const FontPen pen = {&w, starts, lines, bends};
        if (font_open(file->p, file->n, &font) || !font_letter(&font, (uint32_t)*c, &id)) continue;
        font_draw(&font, id, &pen);
        if (!w.p.line.n) continue;
        side(&w, w.p.from);
        V2 lo = AT(w.p.line, 0), hi = lo;
        for (size_t i = 0; i < w.p.line.n; i++) for (int k = 0; k < 2; k++) { lo.c[k] = leastf(lo.c[k], w.p.line.p[i].c[k]); hi.c[k] = mostf(hi.c[k], w.p.line.p[i].c[k]); }
        const double wide = (double)hi.c[0] - (double)lo.c[0], high = (double)hi.c[1] - (double)lo.c[1];
        if (!(wide > 0.) || !(high > 0.)) continue;
        Stamp s = {.wide = wide / high, .is = *c};
        for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
            const double px = (double)lo.c[0] + wide * ((double)x + .5) / (double)SIDE, py = (double)hi.c[1] - high * ((double)y + .5) / (double)SIDE;
            int round_ = 0;
            for (size_t i = 0; i + 1 < w.p.line.n; i += 2) {
                const V2 a = w.p.line.p[i], b = w.p.line.p[i + 1];
                const bool up = (double)a.c[1] <= py, to = (double)b.c[1] <= py;
                if (up == to) continue;
                const double at = (double)a.c[0] + (py - (double)a.c[1]) / ((double)b.c[1] - (double)a.c[1]) * ((double)b.c[0] - (double)a.c[0]);
                if (at > px) round_ += up ? 1 : -1;
            }
            if (round_) SPOT(s.row, y) |= 1u << x;
        }
        counted(&s);
        PUSH(m, l, s);
    }
    return l;
}
/// What is darker than all about it (or lighter) as blots, each its own number in `of`, from 1 on.
static Blots blots(Mem *m, const Reals *sum, const Floats *light, int wide, int high, bool dark, Marks *of) {
    const int by = wide / 24 + 8;
    Blots l = {0};
    Marks go = {0};
    SIZED(m, *of, light->n);
    for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
        const int x0 = x > by ? x - by : 0, y0 = y > by ? y - by : 0, x1 = x + by < wide ? x + by : wide, y1 = y + by < high ? y + by : high;
        const size_t w = (size_t)wide + 1;
        const double all = AT(*sum, (size_t)y1 * w + (size_t)x1) - AT(*sum, (size_t)y0 * w + (size_t)x1) - AT(*sum, (size_t)y1 * w + (size_t)x0) + AT(*sum, (size_t)y0 * w + (size_t)x0);
        const double d = (double)AT(*light, (size_t)(y * wide + x)) - all / ((double)(x1 - x0) * (double)(y1 - y0));
        AT(*of, (size_t)(y * wide + x)) = (dark ? -d : d) > .08 ? -1 : 0;
    }
    for (int i = 0; i < wide * high; i++) {
        if (AT(*of, (size_t)i) >= 0) continue;
        Blot b = {i % wide, i / wide, i % wide, i / wide, 0, (int32_t)l.n + 1};
        go.n = 0;
        PUSH(m, go, i);
        AT(*of, (size_t)i) = b.is;
        while (go.n) {
            const int k = AT(go, go.n - 1), x = k % wide, y = k / wide;
            go.n--;
            b.px++;
            if (x < b.x0) b.x0 = x;
            if (x > b.x1) b.x1 = x;
            if (y < b.y0) b.y0 = y;
            if (y > b.y1) b.y1 = y;
            for (int q = 0; q < 4; q++) {
                const int u = x + (q == 0) - (q == 1), v = y + (q == 2) - (q == 3);
                if (u < 0 || v < 0 || u >= wide || v >= high || AT(*of, (size_t)(v * wide + u)) >= 0) continue;
                AT(*of, (size_t)(v * wide + u)) = b.is;
                PUSH(m, go, v * wide + u);
            }
        }
        PUSH(m, l, b);
    }
    return l;
}
/// A blot as a stamp, seen `how`: 0 as it lies, 1 to 3 turned by so many quarters, and from 4 on in a mirror after that.
static Stamp stamp(const Blot *b, const Marks *of, int wide, int how) {
    Stamp s = {0};
    const double w = (double)(b->x1 - b->x0 + 1), h = (double)(b->y1 - b->y0 + 1);
    s.wide = how & 1 ? h / w : w / h;
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) {
        double u = ((double)(how > 3 ? SIDE - 1 - x : x) + .5) / (double)SIDE, v = ((double)y + .5) / (double)SIDE;
        for (int k = 0; k < (how & 3); k++) { const double t = u; u = 1. - v; v = t; }
        const int px = b->x0 + (int)(u * w), py = b->y0 + (int)(v * h);
        if (AT(*of, (size_t)(py * wide + px)) == b->is) SPOT(s.row, y) |= 1u << x;
    }
    counted(&s);
    return s;
}
static double held(const Stamps *l, const Stamp *s, char *is) {
    double best = 0.;
    for (size_t i = 0; i < l->n; i++) {
        const Stamp *t = &l->p[i];
        if (s->wide > 1.7 * t->wide || t->wide > 1.7 * s->wide) continue;
        int both = 0;
        for (int k = 0; k < SIDE; k++) both += __builtin_popcount(SPOT(s->row, k) & SPOT(t->row, k));
        const double x = (double)both / (double)(s->full + t->full - both);
        if (x > best) { best = x; *is = t->is; }
    }
    return best;
}
typedef struct { bool back; double at[2][2]; char word[24]; } Row;       // back: it reads back to front in the picture; at: its two ends there, 0 to 1
LIST(Row, Rows);
static int by_place(const void *a, const void *b) { const Blot *x = a, *y = b; return x->x0 != y->x0 ? (x->x0 > y->x0) - (x->x0 < y->x0) : (x->is > y->is) - (x->is < y->is); }
/// The rows of one lot of blots, along x or along y.
static void rows(Mem *m, const Stamps *l, Blots *b, const Marks *of, int wide, int high, Rows *out) {
    size_t n = 0;
    for (size_t i = 0; i < b->n; i++) {
        const Blot x = b->p[i];
        const int w = x.x1 - x.x0 + 1, h = x.y1 - x.y0 + 1;
        const double full = (double)x.px / ((double)w * (double)h);
        if (w > 3 * h || h > 8 * w || (w > h ? w : h) < 11 || w > wide / 3 * 2 || h > high * 9 / 10 || full < .12 || full > .93) continue;
        AT(*b, n++) = x;
    }
    if (n < 4 || n > MOST) return;
    b->n = n;
    qsort(b->p, n, sizeof *b->p, by_place);
    for (int down = 0; down < 2; down++) {
        Flags used = {0};
        SIZED(m, used, n);
        FILL(used, 0);
        for (size_t i = 0; i < n; i++) {
            if (AT(used, i)) continue;
            Ids row = {0};
            PUSH(m, row, (uint32_t)i);
            // The next one to the right, as high and on the same line.
            for (;;) {
                const Blot *a = &AT(*b, AT(row, row.n - 1));
                const int a0 = down ? a->x0 : a->y0, a1 = down ? a->x1 : a->y1, end = down ? a->y1 : a->x1, size = a1 - a0 + 1;
                size_t next = n;
                int near = size;
                for (size_t k = 0; k < n; k++) {
                    const Blot *c = &b->p[k];
                    const int c0 = down ? c->x0 : c->y0, c1 = down ? c->x1 : c->y1, far = (down ? c->y0 : c->x0) - end;
                    if (AT(used, k) || k == AT(row, row.n - 1) || far <= -size / 8 || far >= near) continue;
                    if (abs(c0 - a0) > size / 7 + 1 || abs(c1 - a1) > size / 7 + 1) continue;
                    if ((down ? c->y0 <= a->y0 : c->x0 <= a->x0)) continue;
                    next = k;
                    near = far;
                }
                if (next == n) break;
                AT(used, next) = 1;
                PUSH(m, row, (uint32_t)next);
            }
            if (row.n < 4 || row.n > 60) continue;
            double as[4] = {0., 0., 0., 0.};
            char read[4][24] = {{0}};
            for (int q = 0; q < 4; q++) {
                const int how = (q & 1) * 2 + (q > 1 ? 4 : 0) + down;
                for (size_t k = 0; k < row.n; k++) {
                    const Stamp s = stamp(&AT(*b, row.p[k]), of, wide, how);
                    char is = '?';
                    // Bars say nothing.
                    SPOT(as, q) += s.wide < .3 ? .75 : held(l, &s, &is);
                    if (k < 23) SPOT(SPOT(read, q), k) = is;
                }
                SPOT(as, q) /= (double)row.n;
            }
            const int right = as[1] > as[0], back = as[3] > as[2] ? 3 : 2;
            const double a = SPOT(as, right), z = SPOT(as, back);
            const char *word = SPOT(read, a > z ? right : back);
            unsigned long long kinds = 0;
            for (const char *c = word; *c; c++) kinds |= *c == '?' ? 0ull : 1ull << ((*c - '0') & 63);
            // Of 200 rows in 155 files those that are words are over .7 with .04 between, but for some of thin letters; no other row is.
            const double best = most(a, z), by = fabs(a - z);
            if (!((best > .7 && by > .04) || (best > .66 && by > .06)) || __builtin_popcountll(kinds) < 3) continue;
            Row r = {.back = z > a};
            for (int k = 0; k < 2; k++) {
                const Blot *c = &AT(*b, AT(row, k ? row.n - 1 : 0));
                r.at[k][0] = (double)(c->x0 + c->x1 + 1) / 2. / (double)wide;
                r.at[k][1] = (double)(c->y0 + c->y1 + 1) / 2. / (double)high;
            }
            memcpy(r.word, word, sizeof r.word);
            if ((a > z ? right : back) & 1) for (size_t k = 0, e = strlen(r.word); k < e / 2; k++) { const char c = r.word[k]; r.word[k] = r.word[e - 1 - k]; r.word[e - 1 - k] = c; }
            PUSH(m, *out, r);
        }
    }
}
/// The rows of letters in a picture.
static Rows read_of(Mem *m, const Picture *p, const Stamps *l) {
    Rows out = {0};
    size_t by = 1;
    while (p->wide / by > WIDEST || p->high / by > WIDEST) by++;
    const int wide = (int)(p->wide / by), high = (int)(p->high / by);
    if (wide < 24 || high < 11) return out;
    Floats light = {0};
    Reals sum = {0};
    SIZED(m, light, (size_t)wide * (size_t)high);
    SIZED(m, sum, ((size_t)wide + 1) * ((size_t)high + 1));
    double mean = 0.;
    for (size_t i = 0; i < p->wide * p->high; i += 7) mean += p->px[i].c[1];
    // Behind what is cut out lies what is unlike it.
    const double behind = mean / ((double)(p->wide * p->high) / 7.) > 127. ? 0. : 255.;
    for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) {
        double s = 0.;
        for (size_t v = 0; v < by; v++) for (size_t u = 0; u < by; u++) {
            const Rgba c = p->px[((size_t)y * by + v) * p->wide + (size_t)x * by + u];
            const double a = (double)c.c[3] / 255.;
            s += a * (.3 * (double)c.c[0] + .59 * (double)c.c[1] + .11 * (double)c.c[2]) + (1. - a) * behind;
        }
        AT(light, (size_t)(y * wide + x)) = (float)(s / (double)(by * by) / 255.);
    }
    for (int x = 0; x <= wide; x++) AT(sum, (size_t)x) = 0.;
    for (int y = 0; y < high; y++) {
        const size_t w = (size_t)wide + 1, at = ((size_t)y + 1) * w;
        double line = AT(sum, at) = 0.;
        for (int x = 0; x < wide; x++) { line += (double)AT(light, (size_t)(y * wide + x)); AT(sum, at + (size_t)x + 1) = AT(sum, at - w + (size_t)x + 1) + line; }
    }
    for (int dark = 0; dark < 2; dark++) {
        Mem own;
        Marks of = {0};
        mem_open(&own);
        Blots b = blots(&own, &sum, &light, wide, high, dark, &of);
        Rows found = {0};
        rows(&own, l, &b, &of, wide, high, &found);
        for (size_t i = 0; i < found.n; i++) PUSH(m, out, found.p[i]);
        mem_close(&own);
    }
    return out;
}
void check_words(CheckSpoilt *w) {
    Mem *m = w->m, own;
    const ProbeFile *f = w->f;
    mem_open(&own);
    Stamps l = {0};
    ProbeSpots at = {0};
    const char *word = NULL;
    for (size_t i = 0; i < f->mats.n; i++) {
        const ProbeTex *t = &f->mats.p[i].tex[PROBE_COLOR];
        bool before = false;
        for (size_t k = 0; k < i; k++) before = before || f->mats.p[k].tex[PROBE_COLOR].image == t->image;
        if (t->image >= f->images.n || before) continue;
        Mem mine;
        Picture p;
        const char *why;
        mem_open(&mine);
        if (!l.n) l = stamps(&own);
        Rows r = {0};
        if (f->images.p[t->image].p && look_picture(&mine, f->images.p[t->image].p, f->images.p[t->image].n, &p, &why) && p.px) r = read_of(&mine, &p, &l);
        // Where they lie on the model, and from which side they are seen there.
        for (size_t q = 0; q < f->parts.n && r.n; q++) {
            const ProbePart *o = &f->parts.p[q];
            if (o->mat >= f->mats.n || !o->has_uv || f->mats.p[o->mat].tex[PROBE_COLOR].image != t->image) continue;
            const ProbeTex *x = &f->mats.p[o->mat].tex[PROBE_COLOR];
            for (size_t c = o->from; c < o->to; c++) {
                const Tri *v = &AT(f->tris, c);
                D2 u[3];
                V3 a[3];
                for (size_t k = 0; k < 3; k++) { const V2 e = check_laid(x, AT(f->uv, v->v[k])); u[k] = (D2){{(double)e.c[0], (double)e.c[1]}}; a[k] = AT(f->at, v->v[k]); }
                const double ux = u[1].c[0] - u[0].c[0], uy = u[1].c[1] - u[0].c[1], vx = u[2].c[0] - u[0].c[0], vy = u[2].c[1] - u[0].c[1], all = ux * vy - uy * vx;
                if (!(fabs(all) > 1e-12)) continue;
                for (size_t k = 0; k < r.n; k++) {
                    const Row *w_ = &r.p[k];
                    const double mx = (w_->at[0][0] + w_->at[1][0]) / 2., my = (w_->at[0][1] + w_->at[1][1]) / 2.;
                    // A picture's rows run down, so one that lies as it is seen turns against the clock on the model where it turns with it in there.
                    if ((all < 0.) != w_->back) continue;
                    const double dx = mx - u[0].c[0], dy = my - u[0].c[1], cx = (ux + vx) / 3., cy = (uy + vy) / 3., sx = dx + round(cx - dx), sy = dy + round(cy - dy);
                    const double s = (sx * vy - sy * vx) / all, e = (ux * sy - uy * sx) / all;
                    if (!(s >= 0. && e >= 0. && s + e <= 1.)) continue;
                    ProbeSpot spot = {.many = 1, .part = (uint32_t)q};
                    for (int j = 0; j < 3; j++) spot.at.c[j] = (float)((double)a[0].c[j] + s * ((double)a[1].c[j] - (double)a[0].c[j]) + e * ((double)a[2].c[j] - (double)a[0].c[j]));
                    PUSH(m, at, spot);
                    if (!word) word = F("%s", w_->word);
                }
            }
        }
        mem_close(&mine);
    }
    if (at.n) {
        const ProbeSpots g = probe_grouped(m, &at, w->s->big * .05f);
        check_told(w, "letters", F("words read back to front, \"%s\" or near it: %s", word, probe_where(m, f, &g, 3, NULL)), "turn the UVs over there (u to 1 - u), or lay that side on a piece of picture of its own", g, NULL);
    }
    mem_close(&own);
}
