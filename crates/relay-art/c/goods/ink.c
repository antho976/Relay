#include "goods/ink.h"
#include "goods/words.h"

D3 litho_ink_hex(uint32_t n) { D3 o; for (int k = 0; k < 3; k++) { double x = (double)(n >> (16 - 8 * k) & 255) / 255.; o.c[k] = x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4); } return o; }
D3 litho_ink_mix(D3 a, D3 b, double t) { return d3(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t, a.c[2] + (b.c[2] - a.c[2]) * t); }
double litho_ink_light(D3 c) { return 0.2126 * c.c[0] + 0.7152 * c.c[1] + 0.0722 * c.c[2]; }

// ---- how much of each dot a shape covers: every edge leaves its area to the right of it, and the sums along a row are the shape
static void edge(Ink *k, D2 a, D2 b, int *top, int *low) {
    double x0 = a.c[0] * (double)k->h, y0 = a.c[1] * (double)k->h, x1 = b.c[0] * (double)k->h, y1 = b.c[1] * (double)k->h, way = 1.;
    if (!(isfinite(x0) && isfinite(y0) && isfinite(x1) && isfinite(y1)) || y0 == y1) return;
    if (y0 > y1) { double t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; way = -1.; }
    const double end = (double)k->h, side = (double)k->w, dx = (x1 - x0) / (y1 - y0);
    if (y1 <= 0. || y0 >= end) return;
    if (y0 < 0.) { x0 -= y0 * dx; y0 = 0.; }
    if (y1 > end) y1 = end;
    double x = x0;
    for (int row = (int)y0; row < (int)k->h && (double)row < y1; row++) {
        float *of = k->acc + (size_t)row * (k->w + 2);
        const double ya = most((double)row, y0), yb = least((double)row + 1., y1), dy = yb - ya, xb = x + dx * dy;
        double lo = within(least(x, xb), 0., side), hi = within(most(x, xb), 0., side), d = way * dy;
        x = xb;
        if (row < *top) *top = row;
        if (row > *low) *low = row;
        const int from = (int)lo, to = (int)ceil(hi);
        if (to <= from + 1) { const double mid = (lo + hi) / 2. - from; of[from] += (float)(d * (1. - mid)); of[from + 1] += (float)(d * mid); continue; }
        const double s = 1. / (hi - lo), first = 1. - (lo - from), a0 = .5 * s * first * first, last = hi - (to - 1), am = .5 * s * last * last;
        of[from] += (float)(d * a0);
        if (to == from + 2) of[from + 1] += (float)(d * (1. - a0 - am));
        else {
            const double a1 = s * (1.5 - (lo - from));
            of[from + 1] += (float)(d * (a1 - a0));
            for (int i = from + 2; i < to - 1; i++) of[i] += (float)(d * s);
            const double a2 = a1 + (double)(to - from - 3) * s;
            of[to - 1] += (float)(d * (1. - a2 - am));
        }
        of[to] += (float)(d * am);
    }
}
static D2 turned(const Ink *k, D2 p) {
    if (k->turn == 0.) return p;
    const double a = k->turn * PI64 / 180., s = sin(a), c = cos(a), x = p.c[0] - k->about[0], y = p.c[1] - k->about[1];
    return d2(k->about[0] + x * c - y * s, k->about[1] + x * s + y * c);
}
void litho_ink_fill(Ink *k, InkLoops l, D3 c, double cover) {
    int top = (int)k->h, low = -1;
    for (size_t i = 0; i < l.n; i++) { const D2s *q = &l.p[i]; for (size_t j = 0; j < q->n; j++) edge(k, turned(k, q->p[j]), turned(k, q->p[(j + 1) % q->n]), &top, &low); }
    for (int row = top; row <= low; row++) {
        float *of = k->acc + (size_t)row * (k->w + 2), sum = 0.f; LithoDot *to = k->px.p + (size_t)row * k->w;
        for (size_t i = 0; i < k->w; i++) {
            sum += of[i];
            const float a = leastf(fabsf(sum), 1.f) * (float)cover;
            if (a > 1e-4f) { for (int j = 0; j < 3; j++) to[i].c[j] += ((float)c.c[j] - to[i].c[j]) * a; to[i].c[3] += (1.f - to[i].c[3]) * a; }
        }
        memset(of, 0, (k->w + 2) * sizeof *of);
    }
}
static D2s own(Ink *k, const D2 *p, size_t n) { D2s l = {0}; for (size_t i = 0; i < n; i++) PUSH(k->m, l, p[i]); return l; }
static void fill1(Ink *k, D2s a, D3 c, double cover) { InkLoops l = {0}; PUSH(k->m, l, a); litho_ink_fill(k, l, c, cover); }
void litho_ink_poly(Ink *k, const D2 *p, size_t n, D3 c, double cover) { fill1(k, own(k, p, n), c, cover); }
void litho_ink_rect(Ink *k, double x0, double y0, double x1, double y1, D3 c, double cover) { POLY(k, c, cover, d2(x0, y0), d2(x1, y0), d2(x1, y1), d2(x0, y1)); }
static D2s oval(Ink *k, double x, double y, double rx, double ry, bool back) {
    D2s l = {0}; const size_t n = within_n((size_t)(most(most(rx, ry), 0.) * (double)k->h * .8) + 10, 12, 160);
    for (size_t i = 0; i < n; i++) { const double a = TAU64 * (double)(back ? n - i : i) / (double)n; PUSH(k->m, l, d2(x + rx * cos(a), y + ry * sin(a))); }
    return l;
}
static D2s rounded(Ink *k, double x0, double y0, double x1, double y1, double r, bool back) {
    D2s l = {0}, o = {0}; const D2 of[] = {d2(x1 - r, y0 + r), d2(x1 - r, y1 - r), d2(x0 + r, y1 - r), d2(x0 + r, y0 + r)};
    for (int q = 0; q < 4; q++) for (int i = 0; i <= 8; i++) { const double a = -PI64 / 2. + PI64 / 2. * (q + i / 8.); PUSH(k->m, l, d2(of[q].c[0] + r * cos(a), of[q].c[1] + r * sin(a))); }
    if (!back) return l;
    for (size_t i = l.n; i-- > 0;) PUSH(k->m, o, l.p[i]);
    return o;
}
void litho_ink_round(Ink *k, double x0, double y0, double x1, double y1, double r, D3 c, double cover) { fill1(k, rounded(k, x0, y0, x1, y1, least(r, least(x1 - x0, y1 - y0) / 2.), false), c, cover); }
void litho_ink_frame(Ink *k, double x0, double y0, double x1, double y1, double t, D3 c, double cover) {
    InkLoops l = {0};
    D2s a = rounded(k, x0, y0, x1, y1, 1e-5, false), b = rounded(k, x0 + t, y0 + t, x1 - t, y1 - t, 1e-5, true);
    PUSH(k->m, l, a); PUSH(k->m, l, b); litho_ink_fill(k, l, c, cover);
}
void litho_ink_oval(Ink *k, double x, double y, double rx, double ry, D3 c, double cover) { fill1(k, oval(k, x, y, rx, ry, false), c, cover); }
void litho_ink_ring(Ink *k, double x, double y, double r, double t, D3 c, double cover) {
    InkLoops l = {0};
    D2s a = oval(k, x, y, r, r, false), b = oval(k, x, y, most(r - t, 1e-6), most(r - t, 1e-6), true);
    PUSH(k->m, l, a); PUSH(k->m, l, b); litho_ink_fill(k, l, c, cover);
}
void litho_ink_path(Ink *k, const D2 *p, size_t n, double t, bool closed, D3 c, double cover) {
    // One piece a stretch, a round end on each: they overlap, so all of it goes down as one shape.
    InkLoops l = {0};
    for (size_t i = 0; i + (closed ? 0 : 1) < n; i++) {
        const D2 a = p[i], b = p[(i + 1) % n]; const double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], len = hypot(x, y);
        if (len < 1e-9) continue;
        D2s q = {0}; const double w = atan2(y, x), r = t / 2.; const int m = r * (double)k->h > 2. ? 6 : 3;
        for (int j = 0; j <= m; j++) { const double g = w + PI64 / 2. + PI64 * j / m; PUSH(k->m, q, d2(a.c[0] + r * cos(g), a.c[1] + r * sin(g))); }
        for (int j = 0; j <= m; j++) { const double g = w - PI64 / 2. + PI64 * j / m; PUSH(k->m, q, d2(b.c[0] + r * cos(g), b.c[1] + r * sin(g))); }
        PUSH(k->m, l, q);
    }
    litho_ink_fill(k, l, c, cover);
}
void litho_ink_line(Ink *k, double x0, double y0, double x1, double y1, double t, D3 c, double cover) { const D2 p[] = {d2(x0, y0), d2(x1, y1)}; litho_ink_path(k, p, 2, t, false, c, cover); }
void litho_ink_star(Ink *k, double x, double y, double r, double r1, int n, double turn, D3 c, double cover) {
    D2s l = {0};
    for (int i = 0; i < 2 * n; i++) { const double a = (turn - 90.) * PI64 / 180. + PI64 * i / n, q = i % 2 ? r1 : r; PUSH(k->m, l, d2(x + q * cos(a), y + q * sin(a))); }
    fill1(k, l, c, cover);
}
void litho_ink_blob(Ink *k, const D2 *p, size_t n, D3 c, double cover) {
    D2s l = {0};
    for (size_t i = 0; i < n; i++) {
        const D2 a = p[(i + n - 1) % n], b = p[i], e = p[(i + 1) % n], f = p[(i + 2) % n];
        for (int j = 0; j < 8; j++) {
            const double t = j / 8., t2 = t * t, t3 = t2 * t; D2 q;
            for (int z = 0; z < 2; z++) q.c[z] = .5 * (2. * b.c[z] + (e.c[z] - a.c[z]) * t + (2. * a.c[z] - 5. * b.c[z] + 4. * e.c[z] - f.c[z]) * t2 + (3. * b.c[z] - a.c[z] - 3. * e.c[z] + f.c[z]) * t3);
            PUSH(k->m, l, q);
        }
    }
    fill1(k, l, c, cover);
}

// ---- letters
static uint32_t letter_in(LithoWord t, size_t *at) {
    const uint8_t c = (uint8_t)t.p[*at]; const int more = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; uint32_t o = more == 0 ? c : more == 1 ? c & 31u : more == 2 ? c & 15u : c & 7u;
    ++*at;
    for (int i = 0; i < more && *at < t.n; i++) o = o << 6 | ((uint8_t)t.p[(*at)++] & 63u);
    return o;
}
typedef struct { Ink *k; InkLoops l; double x, y, s, lean, squeeze; D2 at; } Pen;
static D2 put(const Pen *p, V2 q) { return d2(p->x + (double)q.c[0] * p->s * p->squeeze + p->lean * (double)q.c[1] * p->s, p->y - (double)q.c[1] * p->s); }
static void pen_start(void *of, V2 q) { Pen *p = of; D2s l = {0}; p->at = put(p, q); PUSH(p->k->m, l, p->at); PUSH(p->k->m, p->l, l); }
static void pen_line(void *of, V2 q) { Pen *p = of; p->at = put(p, q); if (p->l.n) PUSH(p->k->m, p->l.p[p->l.n - 1], p->at); }
static void pen_bend(void *of, V2 a, V2 q) {
    Pen *p = of; const D2 b = p->at, c = put(p, a), e = put(p, q); const int n = p->s * 700. * (double)p->k->h > 40. ? 8 : 3;
    if (!p->l.n) return;
    for (int i = 1; i <= n; i++) { const double t = (double)i / n, u = 1. - t; PUSH(p->k->m, p->l.p[p->l.n - 1], d2(u * u * b.c[0] + 2. * u * t * c.c[0] + t * t * e.c[0], u * u * b.c[1] + 2. * u * t * c.c[1] + t * t * e.c[1])); }
    p->at = e;
}
static double scale_of(const Ink *k, int font, double size) { return size / most((double)k->fonts[font].high, 1.); }
double litho_ink_long(Ink *k, LithoWord t, double size, int font) {
    double x = 0.;
    if (!k->has[font]) return 0.;
    for (size_t i = 0; i < t.n;) { uint16_t id = 0; const uint32_t c = letter_in(t, &i); if (font_letter(&k->fonts[font], c, &id)) x += font_wide(&k->fonts[font], id); }
    return x * scale_of(k, font, size);
}
void litho_ink_slant(Ink *k, LithoWord t, double x, double y, double size, int font, double align, double most_, double lean, D3 c, double cover) {
    if (!k->has[font] || !t.n) return;
    const double all = litho_ink_long(k, t, size, font), by = most_ > 0. && all > most_ ? most_ / all : 1.;
    Pen p = {.k = k, .x = x - align * all * by, .y = y, .s = scale_of(k, font, size), .squeeze = by, .lean = lean};
    const FontPen pen = {&p, pen_start, pen_line, pen_bend};
    for (size_t i = 0; i < t.n;) { uint16_t id = 0; const uint32_t code = letter_in(t, &i); if (!font_letter(&k->fonts[font], code, &id)) continue; font_draw(&k->fonts[font], id, &pen); p.x += font_wide(&k->fonts[font], id) * p.s * by; }
    litho_ink_fill(k, p.l, c, cover);
}
double litho_ink_text(Ink *k, LithoWord t, double x, double y, double size, int font, double align, double most_, D3 c, double cover) {
    litho_ink_slant(k, t, x, y, size, font, align, most_, 0., c, cover);
    const double all = litho_ink_long(k, t, size, font);
    return most_ > 0. ? least(all, most_) : all;
}
void litho_ink_arc(Ink *k, LithoWord t, double x, double y, double r, double size, int font, bool under, D3 c, double cover) {
    if (!k->has[font] || !t.n) return;
    const double all = litho_ink_long(k, t, size, font) * 1.06, way = under ? -1. : 1.; double a = under ? PI64 + all / r / 2. : -all / r / 2.;
    Pen p = {.k = k, .s = scale_of(k, font, size), .squeeze = 1.};
    const FontPen pen = {&p, pen_start, pen_line, pen_bend};
    if (all / r > 6.) return;
    for (size_t i = 0; i < t.n;) {
        uint16_t id = 0; const uint32_t code = letter_in(t, &i);
        if (!font_letter(&k->fonts[font], code, &id)) continue;
        const double w = font_wide(&k->fonts[font], id) * p.s, g = a + way * w * .53 / r, cs = cos(g), sn = sin(g);
        const size_t was = p.l.n;
        font_draw(&k->fonts[font], id, &pen);
        // Each letter stands on the ring by its middle; those under it are read from the front too.
        for (size_t j = was; j < p.l.n; j++) for (size_t q = 0; q < p.l.p[j].n; q++) {
            D2 *o = &p.l.p[j].p[q]; const double e = (o->c[0] - w / 2.) * way, f = r - o->c[1] * way;
            *o = d2(x + f * sn + e * cs, y - f * cs + e * sn);
        }
        a += way * w * 1.06 / r;
    }
    litho_ink_fill(k, p.l, c, cover);
}

// ---- writing
static LithoWord nth(int which, size_t at) {
    const char *t = goods_WRITINGS[which % GOODS_WRITINGS]; size_t many = 1;
    for (const char *q = t; *q; q++) many += *q == ' ';
    at %= many;
    while (at--) t = strchr(t, ' ') + 1;
    const char *e = strchr(t, ' ');
    return (LithoWord){t, e ? (size_t)(e - t) : strlen(t)};
}
typedef struct { Ink *k; int which; size_t at; double x0, x1, size; int font; } Row;
/// Words from `at` on that fit in one row; how many, and how long they are without the gaps.
static size_t fits(const Row *r, double gap, double *all) {
    size_t n = 0; double x = 0.;
    *all = 0.;
    for (; n < 40; n++) { const double w = litho_ink_long(r->k, nth(r->which, r->at + n), r->size, r->font); if (n && x + w > r->x1 - r->x0) break; x += w + gap; *all += w; }
    return n;
}
void litho_ink_lines(Ink *k, int which, size_t from, double x0, double y0, double x1, double y1, double size, int font, bool even, D3 c, double cover) {
    const double step = size * 1.75, gap = size * .42; Row r = {k, which, from, x0, x1, size, font};
    if (!k->has[font] || !(size > 0.) || x1 - x0 < size * 4.) return;
    // What is under two dots high cannot be read anyway: a bar for each word.
    const bool bars = size * (double)k->h < 2.2;
    for (double y = y0 + size; y <= y1; y += step) {
        double all, x = x0; const size_t n = fits(&r, gap, &all); size_t many = n;
        // A paragraph ends where a sentence does.
        if (even && NEXT_(k->d) < .4) for (size_t i = n; i > 1 && many == n; i--) { const LithoWord w = nth(which, r.at + i - 1); if (w.n && w.p[w.n - 1] == '.') many = i; }
        const double wide_ = even && many == n && n > 2 ? (x1 - x0 - all) / (double)(n - 1) : gap;
        for (size_t i = 0; i < many; i++) {
            const LithoWord w = nth(which, r.at + i); const double l = litho_ink_long(k, w, size, font);
            if (x + l > x1 + size) break;
            if (bars) litho_ink_rect(k, x, y - size * .75, x + l, y, c, cover * .55); else litho_ink_text(k, w, x, y, size, font, 0., 0., c, cover);
            x += l + least(wide_, gap * 4.);
        }
        r.at += many;
    }
}
void litho_ink_hand(Ink *k, int which, size_t from, double x0, double y0, double x1, double y1, double size, D3 c, double cover) {
    // Joined up: each letter a few strokes of a wave whose height goes by the letter, so that it is somebody's hand and no print.
    // Each word's strokes go when it is written: on a thing a thousand times as wide as high there are tens of thousands.
    Mem word, *const all = k->m;
    size_t at = from;
    for (double y = y0 + size; y <= y1; y += size * 2.3) {
        const double lean = NEXT_(k->d) * .012 - .006; double x = x0 + NEXT_(k->d) * size * .6;
        while (x < x1 - size * 2.) {
            const LithoWord w = nth(which, at++); D2s l = {0};
            mem_open(&word);
            k->m = &word;
            for (size_t i = 0; i < w.n; i++) {
                const char ch = w.p[i]; const bool tall = strchr("bdfhklt", ch) || (ch >= 'A' && ch <= 'Z'), deep = strchr("gjpqyf", ch); const double s = size * .5, wob = NEXT_(k->d) * .12;
                if (ch == ',' || ch == '.') break;
                PUSH(k->m, l, d2(x, y));
                PUSH(k->m, l, d2(x + s * (tall ? .38 : .30 + wob), y - s * (tall ? 1.9 : .85 + wob)));
                PUSH(k->m, l, d2(x + s * (tall ? .22 : .12), y - s * (tall ? 1.1 : .40)));
                PUSH(k->m, l, d2(x + s * .42, y - s * .02));
                if (deep) { PUSH(k->m, l, d2(x + s * .34, y + s * .95)); PUSH(k->m, l, d2(x + s * .10, y + s * .80)); PUSH(k->m, l, d2(x + s * .55, y - s * .1)); }
                x += s * (strchr("mw", ch) ? .92 : strchr("il", ch) ? .42 : .64);
                if (x > x1) break;
            }
            for (size_t i = 0; i < l.n; i++) l.p[i].c[1] += (l.p[i].c[0] - x0) * lean;
            D3s smooth = {0};
            for (size_t i = 0; i < l.n; i++) PUSH(k->m, smooth, d3(l.p[i].c[0], l.p[i].c[1], 0.));
            if (smooth.n > 2) {
                D3s fine = curve_spline(k->m, smooth, false, 4); D2s q = {0};
                for (size_t i = 0; i < fine.n; i++) PUSH(k->m, q, d2(fine.p[i].c[0], fine.p[i].c[1]));
                litho_ink_path(k, q.p, q.n, most(size * .075, 1.1 / (double)k->h), false, c, cover);
            }
            mem_close(&word);
            k->m = all;
            x += size * .55;
        }
    }
}

// ---- fields
void litho_ink_each(Ink *k, LithoDot (*f)(const void *of, double x, double y, LithoDot was), const void *of) {
    for (size_t j = 0; j < k->h; j++) for (size_t i = 0; i < k->w; i++) { LithoDot *p = &k->px.p[j * k->w + i]; *p = f(of, ((double)i + .5) / (double)k->h, ((double)j + .5) / (double)k->h, *p); }
}
void litho_ink_fade(Ink *k, double x0, double y0, double x1, double y1, D3 a, D3 b) {
    const double h = (double)k->h; const size_t i0 = (size_t)within(x0 * h + .5, 0., (double)k->w), i1 = (size_t)within(x1 * h + .5, 0., (double)k->w), j0 = (size_t)within(y0 * h + .5, 0., h), j1 = (size_t)within(y1 * h + .5, 0., h);
    for (size_t j = j0; j < j1; j++) { const D3 c = litho_ink_mix(a, b, within((((double)j + .5) / h - y0) / (y1 - y0), 0., 1.)); for (size_t i = i0; i < i1; i++) k->px.p[j * k->w + i] = (LithoDot){{(float)c.c[0], (float)c.c[1], (float)c.c[2], 1.f}}; }
}
void litho_ink_bars(Ink *k, double x0, double y0, double x1, double y1, uint32_t seed) {
    Rolls r = rolls_new(seed, 0x4007); const double t = y1 - y0, one = (x1 - x0) / 66.; double x = x0 + one * 5.;
    litho_ink_rect(k, x0, y0, x1, y1, d3(.86, .86, .84), 1.);
    while (x < x1 - one * 6.) { const double w = one * (1. + floor(rolls_next(&r) * 3.)), g = one * (1. + floor(rolls_next(&r) * 2.6)); litho_ink_rect(k, x, y0 + t * .08, least(x + w, x1 - one * 4.), y1 - t * .2, HEX(111111), 1.); x += w + g; }
    char digits[14];
    for (int i = 0; i < 13; i++) digits[i] = (char)('0' + (int)(rolls_next(&r) * 9.99));
    digits[13] = 0;
    litho_ink_text(k, W(digits), (x0 + x1) / 2., y1 - t * .04, t * .12, SANS, .5, (x1 - x0) * .9, HEX(111111), 1.);
}
