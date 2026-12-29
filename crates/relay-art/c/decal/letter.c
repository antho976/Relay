// Letters on a mark: the two fonts as outlines to be filled, and letters by hand as strokes.
#include "decal/in.h"

typedef struct { Mem *m; Loops2 *out; V2 at; float x, y, by, press; } Pen2;
static V2 where(const Pen2 *p, V2 q) { return (V2){{p->x + q.c[0] * p->by * p->press, p->y + q.c[1] * p->by}}; }
static void to2(Pen2 *p, V2 q) { PUSH(p->m, AT(*p->out, p->out->n - 1), where(p, q)); }
static void start(void *of, V2 q) { Pen2 *p = of; PUSH(p->m, *p->out, (Loop2){0}); to2(p, q); p->at = q; }
static void line(void *of, V2 q) { Pen2 *p = of; to2(p, q); p->at = q; }
static void bend(void *of, V2 a, V2 q) {
    Pen2 *p = of;
    const V2 o = p->at;
    for (int i = 1; i <= 8; i++) { const float t = (float)i / 8.f, u = 1.f - t; to2(p, (V2){{u * u * o.c[0] + 2.f * u * t * a.c[0] + t * t * q.c[0], u * u * o.c[1] + 2.f * u * t * a.c[1] + t * t * q.c[1]}}); }
    p->at = q;
}
static uint32_t next_letter(const char *t, size_t n, size_t *i) {
    const uint8_t a = (uint8_t)t[(*i)++];
    const int more = a >= 0xf0 ? 3 : a >= 0xe0 ? 2 : a >= 0xc0 ? 1 : 0;
    uint32_t c = more == 3 ? a & 7u : more == 2 ? a & 15u : more ? a & 31u : a;
    for (int k = 0; k < more && *i < n; k++) c = c << 6 | ((uint8_t)t[(*i)++] & 63u);
    return c;
}
static bool font(const Canvas *c, bool serif, Font *f) {
    const FontBytes *of = serif ? &c->ask->serif : &c->ask->sans;
    return of->p && !font_open(of->p, of->n, f) && f->high > 0;
}
float decal_wide(const Canvas *c, const char *t, size_t n, bool serif, float size) {
    Font f;
    float all = 0.f;
    if (!font(c, serif, &f)) return 0.f;
    for (size_t i = 0; i < n;) { uint16_t id; if (font_letter(&f, next_letter(t, n, &i), &id)) all += (float)font_wide(&f, id); }
    return all * size / (float)f.high;
}
void decal_line_in(const Canvas *c, const char *t, size_t n, bool serif, float x, float y, float size, float most_, Loops2 *out) {
    Font f;
    if (!font(c, serif, &f)) return;
    const float wide_ = decal_wide(c, t, n, serif, size);
    Pen2 p = {.m = c->m, .out = out, .y = y, .by = size / (float)f.high, .press = wide_ > most_ && wide_ > 0.f ? most_ / wide_ : 1.f};
    const FontPen pen = {&p, start, line, bend};
    p.x = x - wide_ * p.press * .5f;
    for (size_t i = 0; i < n;) {
        uint16_t id;
        if (!font_letter(&f, next_letter(t, n, &i), &id)) continue;
        font_draw(&f, id, &pen);
        p.x += (float)font_wide(&f, id) * p.by * p.press;
    }
}

// ---- by hand
/// Each letter as somebody draws it with a finger: points on a sheet 4 wide and 6 high, two digits each; a space lifts the finger.
static const char *const HAND[128] = {
    ['A'] = "002640 1232", ['B'] = "0006 0636453403 0333413000", ['C'] = "4526150401103041", ['D'] = "0006 062644422000", ['E'] = "46060040 0333", ['F'] = "460600 0333",
    ['G'] = "452615040110304143 4323", ['H'] = "0006 4640 0343", ['I'] = "2620", ['J'] = "3631201001", ['K'] = "0006 460340", ['L'] = "060040", ['M'] = "0006234640",
    ['N'] = "00064046", ['O'] = "26050120414526", ['P'] = "0006 0636453403", ['Q'] = "26050120414526 2240", ['R'] = "0006 0636453403 2340", ['S'] = "452605042342412001",
    ['T'] = "0646 2620", ['U'] = "060120304146", ['V'] = "062046", ['W'] = "0610243046", ['X'] = "0640 4600", ['Y'] = "062346 2320", ['Z'] = "06460040",
    ['0'] = "26050120414526", ['1'] = "142620", ['2'] = "052645430040", ['3'] = "0526453423 2342412001", ['4'] = "360242 3430", ['5'] = "46060434422001",
    ['6'] = "3604012041422303", ['7'] = "064610", ['8'] = "23040526454423020120414223", ['9'] = "4323040526454310", ['!'] = "2622 2120", ['?'] = "0526454322 2120",
    ['.'] = "2021", ['-'] = "1333", ['+'] = "2125 0343", ['/'] = "0046", ['\''] = "2625", [':'] = "2122 2425", [','] = "2110", ['#'] = "1016 3036 0444 0242",
};
float decal_by_hand(const Canvas *c, const char *t, size_t n, float x, float y, float size, float thick, float wild, Luck *l, Strokes *out) {
    const float unit_ = size / 6.f, from = x;
    for (size_t i = 0; i < n;) {
        uint32_t ch = next_letter(t, n, &i);
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        const char *g = ch < 128 ? HAND[ch] : NULL;
        if (!g) { x += unit_ * 3.2f; continue; }
        const float tall = luck_to(l, 1.f - wild * .22f, 1.f + wild * .2f), low = luck_to(l, -1.f, 1.f) * wild * size * .07f, lean = luck_to(l, -.12f, .16f) * wild;
        V2 pts[24];
        size_t many = 0;
        float right = 0.f, left = 6.f;
        for (const char *q = g; *q; q += *q == ' ' ? 1 : 2) if (*q != ' ') left = leastf(left, (float)(*q - '0'));
        for (const char *q = g;; q++) {
            // A pair is a point; what stands between pairs ends the stroke.
            if (*q >= '0' && *q <= '6' && q[1] >= '0' && q[1] <= '6' && many < 24) {
                const float gx = (float)(*q - '0') - left + luck_to(l, -.35f, .35f) * wild, gy = ((float)(q[1] - '0') + luck_to(l, -.35f, .35f) * wild) * tall;
                right = mostf(right, (float)(*q - '0') - left);
                pts[many++] = (V2){{x + (gx + gy * lean) * unit_, y + low + gy * unit_}};
                q++;
                continue;
            }
            if (*q && *q != ' ') continue;
            // Through its points in one bend, thicker where the finger is set down.
            for (size_t k = 0; k + 1 < many; k++) {
                const V2 a = pts[k ? k - 1 : 0], b = pts[k], d = pts[k + 1], e = pts[k + 2 < many ? k + 2 : many - 1];
                V2 had = b;
                for (int s = 1; s <= 6; s++) {
                    const float u = (float)s / 6.f, bow = .32f;
                    V2 p;
                    for (int m_ = 0; m_ < 2; m_++) {
                        const float t0 = (d.c[m_] - a.c[m_]) * bow, t1 = (e.c[m_] - b.c[m_]) * bow, w = d.c[m_] - b.c[m_];
                        p.c[m_] = b.c[m_] + u * (t0 + u * ((3.f * w - 2.f * t0 - t1) + u * (t0 + t1 - 2.f * w)));
                    }
                    const float ra = thick * (.5f + .12f * wild * (flat_noise(had.c[0] / size * 9.f, had.c[1] / size * 9.f, l->seed) - .5f) * 4.f), way = ((float)k + u) / (float)(many - 1);
                    PUSH(c->m, *out, ((Stroke){had.c[0], had.c[1], p.c[0], p.c[1], ra * (1.15f - .35f * (way - 1.f / 6.f)), ra * (1.15f - .35f * way)}));
                    had = p;
                }
            }
            many = 0;
            if (!*q) break;
        }
        x += unit_ * (right + 1.35f) + thick * .4f;
    }
    return x - from;
}
