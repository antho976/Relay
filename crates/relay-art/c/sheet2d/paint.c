// What is done to one picture: lines round it and in it, plates behind it, letters. See deck.h.
#include "make/in.h"
#include "model/font.h"
#include "sheet2d/deck.h"

static const V3 BLACK = {{0.f, 0.f, 0.f}}, WHITE = {{1.f, 1.f, 1.f}};
static inline RenderPixel laid(RenderPixel under, V3 c, float a) {
    RenderPixel o;
    for (int k = 0; k < 3; k++) o.c[k] = c.c[k] * a + under.c[k] * (1.f - a);
    o.c[3] = a + under.c[3] * (1.f - a);
    return o;
}
static inline float cover(float inside) { return withinf(inside + .5f, 0.f, 1.f); }

// ---- how far off
/// Of a row of squares of distances the least of each and what lies between: the lower edge of parabolas (Felzenszwalb).
static void nearest(const float *f, size_t n, size_t step, float *out, size_t *at, float *from) {
    size_t k = 0;
    at[0] = 0;
    from[0] = -FLT_MAX;
    from[1] = FLT_MAX;
    for (size_t q = 1; q < n; q++) {
        float s;
        for (;;) {
            const float a = f[at[k] * step], b = f[q * step], i = (float)at[k], j = (float)q;
            s = a >= 1e12f && b >= 1e12f ? FLT_MAX : a >= 1e12f ? -FLT_MAX : b >= 1e12f ? FLT_MAX : (b + j * j - a - i * i) / (2.f * (j - i));
            if (s > from[k] || !k) break;
            k--;
        }
        if (s == FLT_MAX) continue;                                       // nothing there: it is nobody's nearest
        if (s <= from[k]) { at[k] = q; continue; }
        k++;
        at[k] = q;
        from[k] = s;
        from[k + 1] = FLT_MAX;
    }
    for (size_t q = 0, i = 0; q < n; q++) {
        while (i < k && from[i + 1] < (float)q) i++;
        const float d = (float)q - (float)at[i];
        out[q] = f[at[i] * step] + d * d;
    }
}
Floats deck_far(Mem *m, const Print *p, float there) {
    const size_t w = p->size[0], h = p->size[1], long_ = w > h ? w : h;
    Floats d = {0}, row = {0}, from = {0};
    LIST(size_t, Places);
    Places at = {0};
    SIZED(m, d, w * h);
    SIZED(m, row, long_);
    SIZED(m, from, long_ + 1);
    SIZED(m, at, long_ + 1);
    for (size_t i = 0; i < d.n; i++) d.p[i] = AT(p->px, i).c[3] >= there ? 0.f : 1e12f;
    for (size_t x = 0; x < w && h; x++) { nearest(d.p + x, h, w, row.p, at.p, from.p); for (size_t y = 0; y < h; y++) AT(d, y * w + x) = leastf(row.p[y], 1e12f); }
    for (size_t y = 0; y < h && w; y++) { nearest(d.p + y * w, w, 1, row.p, at.p, from.p); copy(SPAN(d, y * w, w), row.p, w * sizeof *row.p); }
    for (size_t i = 0; i < d.n; i++) d.p[i] = sqrtf(leastf(d.p[i], 1e12f));
    return d;
}
void deck_outline(Mem *m, Print *p, V3 color, float width) {
    Floats d = deck_far(m, p, .5f);
    for (size_t i = 0; i < d.n; i++) {
        RenderPixel *q = &AT(p->px, i);
        const float a = cover(width - d.p[i] + .5f);
        if (a <= 0.f || q->c[3] >= 1.f) continue;
        const RenderPixel line = laid((RenderPixel){{0.f}}, color, a);
        const float left = 1.f - q->c[3];
        for (int k = 0; k < 4; k++) q->c[k] += line.c[k] * left;
    }
}
void deck_over(Print *a, const Print *b) {
    for (size_t i = 0; i < a->px.n; i++) { RenderPixel *q = &a->px.p[i]; const RenderPixel *o = &AT(b->px, i); const float left = 1.f - o->c[3]; for (int k = 0; k < 4; k++) q->c[k] = o->c[k] + q->c[k] * left; }
}
Print deck_flipped(Mem *m, const Print *p) {
    Print o = print_empty(m, p->size[0], p->size[1]);
    for (size_t y = 0; y < p->size[1]; y++) for (size_t x = 0; x < p->size[0]; x++) AT(o.px, y * p->size[0] + x) = AT(p->px, y * p->size[0] + p->size[0] - 1 - x);
    return o;
}

// ---- edges within it
typedef struct { bool is; V3 n; float z; } Near_;
static Near_ side(const Print *normal, const Print *depth, float deep, size_t i) {
    const RenderPixel *n = &AT(normal->px, i), *d = &AT(depth->px, i);
    if (n->c[3] < .5f) return (Near_){0};
    const float k = 1.f / n->c[3];
    return (Near_){true, v3(n->c[0] * k * 2.f - 1.f, n->c[1] * k * 2.f - 1.f, n->c[2] * k * 2.f - 1.f), (1.f - d->c[0] / mostf(d->c[3], 1e-6f)) * deep};
}
void deck_ink(Mem *m, Print *p, const Print *normal, const Print *depth, float deep, float fold, V3 color, float width) {
    const size_t w = p->size[0], h = p->size[1];
    Print on = print_empty(m, w, h);
    const size_t step[2] = {1, w};
    for (size_t y = 2; y + 3 < h; y++) for (size_t x = 2; x + 3 < w; x++) {
        const size_t i = y * w + x;
        const Near_ c = side(normal, depth, deep, i);
        bool edge = false;
        for (int k = 0; k < 2 && c.is && !edge; k++) {
            const Near_ a = side(normal, depth, deep, i - step[k]), b = side(normal, depth, deep, i + step[k]), b2 = side(normal, depth, deep, i + 2 * step[k]);
            if (!a.is || !b.is || !b2.is) continue;
            // A slope goes on evenly; where the shape breaks off, its nearer side has the line.
            edge = b.z - c.z - (c.z - a.z) > fold && b.z > c.z;
            edge |= a.z - c.z - (c.z - b.z) > fold && a.z > c.z;
            // It turns there and hardly beside it: a thin round thing turns as fast everywhere, and has no fold.
            const Near_ a2 = side(normal, depth, deep, i - 2 * step[k]), b3 = side(normal, depth, deep, i + 3 * step[k]);
            edge |= dot(a.n, b2.n) < .5f && a2.is && b3.is && dot(a2.n, a.n) > .97f && dot(b2.n, b3.n) > .97f && fabsf(b.z - c.z) < fold;
        }
        if (edge) AT(on.px, i).c[3] = 1.f;
    }
    Floats d = deck_far(m, &on, .5f);
    for (size_t i = 0; i < d.n; i++) {
        RenderPixel *q = &AT(p->px, i);
        const float a = cover(width * .5f - d.p[i]) * q->c[3];
        if (a > 0.f) for (int k = 0; k < 3; k++) q->c[k] = q->c[k] * (1.f - a) + color.c[k] * a * q->c[3];
    }
}

// ---- plates
static float boxed(float x, float y, float a, float b, float r) {
    const float qx = fabsf(x) - a + r, qy = fabsf(y) - b + r;
    return hypotf(mostf(qx, 0.f), mostf(qy, 0.f)) + leastf(mostf(qx, qy), 0.f) - r;
}
/// How far outside of a shape a place is, both in the picture's shorter half; below 0 within. `a`, `b`: half of it across and down.
static float outside(uint8_t shape, float x, float y, float a, float b) {
    switch (shape) {
    case DECK_CIRCLE: return (hypotf(x / a, y / b) - 1.f) * leastf(a, b);
    case DECK_HEX: { const float r = .08f, u = fabsf(x) / a, v = fabsf(y) / b; return mostf(boxed(x, y, a, b, r), (v + u * .5f - 1.f + r * .5f) * .8944f * b - r * .5f) + 0.f; }
    case DECK_DIAMOND: { const float r = .1f, c = a * b / hypotf(a, b); return mostf((fabsf(x) / a + fabsf(y) / b - 1.f) * c, mostf(fabsf(x) - a + r * .45f, fabsf(y) - b + r * .45f)); }
    case DECK_SHIELD: {
        // Straight at the top, then two arcs that meet in a point.
        const float top = -b, knee = -b * .25f, low = b, k = y > knee ? (y - knee) / (low - knee) : 0.f, half = a * sqrtf(mostf(1.f - k * k * (.55f + .45f * k * k), 0.f));
        const float slope = y > knee ? hypotf(1.f, a * k * 1.2f / mostf(low - knee, 1e-3f)) : 1.f;
        return mostf((fabsf(x) - half) / slope, mostf(top - y, y - low));
    }
    case DECK_CARD: return boxed(x, y, a, b, .09f);
    default: return boxed(x, y, a, b, .2f);
    }
}
static V3 mixed(V3 a, V3 b, float t) { return lerp(a, b, t); }
static void blurred(Mem *m, Floats *a, size_t w, size_t h, size_t r) {
    Floats b = {0};
    if (!r) return;
    SIZED(m, b, a->n);
    for (int pass = 0; pass < 6; pass++) {
        const bool across = pass % 2 == 0;
        const size_t n = across ? w : h, lines = across ? h : w, step = across ? 1 : w, next = across ? w : 1;
        for (size_t l = 0; l < lines; l++) {
            float sum = 0.f;
            const size_t from = l * next;
            for (size_t i = 0; i < n + r; i++) {
                if (i < n) sum += AT(*a, from + i * step);
                if (i > 2 * r) sum -= AT(*a, from + (i - 2 * r - 1) * step);
                if (i >= r) AT(b, from + (i - r) * step) = sum / (float)(2 * r + 1);
            }
        }
        const Floats t = *a;
        *a = b;
        b = t;
    }
}
typedef struct { uint8_t shape; float s, a, b, mid[2], width; } Plate_;        // s: pixels a unit has
static float plate_far(const Plate_ *p, float x, float y) { return outside(p->shape, (x - p->mid[0]) / p->s, (y - p->mid[1]) / p->s, p->a, p->b) * p->s; }
/// A rim as cast metal has it, lit from above at the left.
static V3 rimmed(const Plate_ *p, float x, float y, float d, V3 rim) {
    const float e = 1.f, gx = plate_far(p, x + e, y) - plate_far(p, x - e, y), gy = plate_far(p, x, y + e) - plate_far(p, x, y - e), l = mostf(hypotf(gx, gy), 1e-6f);
    const float t = withinf(-d / p->width, 0.f, 1.f), up = cosf(3.14159265f * t), light = (gx * -.53f + gy * -.85f) / l * up;
    const float ridge = expf(-(t - .5f) * (t - .5f) * 30.f) * .22f, edge = smooth3(leastf(leastf(t, 1.f - t) * 6.f, 1.f));
    return mul(add(mul(rim, .62f + .5f * mostf(light, 0.f) - .42f * mostf(-light, 0.f) + ridge), mul(WHITE, .22f * mostf(light - .55f, 0.f))), .35f + .65f * edge);
}
static void plate(Print *out, const Plate_ *p, V3 back, V3 rim, const Print *on, const Floats *shadow, float drop) {
    const size_t w = out->size[0], h = out->size[1];
    const V3 light = add(mul(back, 1.9f), v3(.035f, .035f, .04f)), dark = mul(back, .28f);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const float fx = (float)x + .5f, fy = (float)y + .5f, d = plate_far(p, fx, fy), in = cover(-d);
        if (in <= 0.f) continue;
        RenderPixel q = {{0.f}};
        // Lighter behind the thing, darker to its edges and most just within the rim, which stands before it.
        const float u = (fx - p->mid[0]) / (p->s * p->a), v = (fy - p->mid[1]) / (p->s * p->b) + .12f, t = smooth3(withinf(hypotf(u, v) / 1.25f, 0.f, 1.f));
        const float sunk = withinf((-d - p->width) / (p->s * .16f), 0.f, 1.f), low = withinf(.5f - v * .5f, 0.f, 1.f);
        V3 c = mul(mixed(light, dark, t), (.45f + .55f * smooth3(sunk)) * (.8f + .3f * low));
        q = laid(q, c, 1.f);
        const size_t sx = x, sy = y >= (size_t)drop ? y - (size_t)drop : 0, i = y * w + x;
        if (on) {
            q = laid(q, BLACK, AT(*shadow, sy * w + sx) * .55f);
            const RenderPixel *o = &AT(on->px, i);
            for (int k = 0; k < 4; k++) q.c[k] = o->c[k] + q.c[k] * (1.f - o->c[3]);
        }
        if (p->width > 0.f) q = laid(q, rimmed(p, fx, fy, d, rim), cover(d + p->width));
        for (int k = 0; k < 4; k++) AT(out->px, i).c[k] = q.c[k] * in + AT(out->px, i).c[k] * (1.f - in);
    }
}
static Floats shade_of(Mem *m, const Print *p, float r) {
    Floats a = {0};
    SIZED(m, a, p->px.n);
    for (size_t i = 0; i < a.n; i++) a.p[i] = AT(p->px, i).c[3];
    blurred(m, &a, p->size[0], p->size[1], (size_t)mostf(r, 1.f));
    return a;
}
static V3 back_of(const DeckFrame *f, const DeckOne *one) { return one && one->back.is ? one->back.at : f->back.is ? f->back.at : v3(.045f, .058f, .082f); }
static V3 rim_of(const DeckFrame *f, const DeckOne *one, V3 back) {
    if (one && one->rim.is) return one->rim.at;
    if (f->rim.is) return f->rim.at;
    const float top = mostf(mostf(back.c[0], back.c[1]), mostf(back.c[2], .02f));
    return mixed(mul(back, .55f / top), v3(.5f, .47f, .42f), .45f);
}
Print deck_framed(Mem *m, const Print *p, const DeckFrame *f, const DeckOne *one, float px) {
    const size_t w = p->size[0], h = p->size[1], small = w < h ? w : h;
    Print out = print_empty(m, w, h);
    const float s = (float)small / 2.f, room = .5f * px / s;
    Plate_ q = {f->shape, s, (float)w / 2.f / s - room, (float)h / 2.f / s - room, {(float)w / 2.f, (float)h / 2.f}, f->width * (float)small};
    if (f->shape == DECK_HEX) q.a = leastf(q.a, q.b * .8660254f);
    if (f->shape == DECK_SHIELD) q.a = leastf(q.a, q.b * .86f);
    if (f->shape == DECK_CIRCLE) q.a = q.b = leastf(q.a, q.b);
    const V3 back = back_of(f, one);
    const Floats shadow = shade_of(m, p, (float)small * .018f);
    plate(&out, &q, back, rim_of(f, one, back), p, &shadow, (float)small * .025f);
    return out;
}

// ---- cards
enum { TITLE_AT = 61, TITLE_TO = 71, TEXT_AT = 74, TEXT_TO = 93 };       // hundredths of its height
void deck_window(const size_t size[2], size_t out[4]) {
    const float w = (float)size[0], h = (float)size[1];
    out[0] = (size_t)roundf(w * .075f); out[1] = (size_t)roundf(w * .075f);
    out[2] = size[0] - 2 * out[0]; out[3] = (size_t)mostf(roundf(h * (float)TITLE_AT / 100.f) - (float)out[1], 1.f);
}
Print deck_carded(Mem *m, const Print *p, const size_t size[2], const DeckFrame *f, const DeckOne *one, float px) {
    const size_t w = size[0], h = size[1], small = w < h ? w : h;
    const float s = (float)small / 2.f, fw = (float)w, fh = (float)h, room = .5f * px / s, in = fw * .075f;
    const V3 back = back_of(f, one), rim = rim_of(f, one, back), panel = mixed(mul(back, .5f), v3(.012f, .012f, .014f), .35f);
    size_t win[4];
    Print out = print_empty(m, w, h), art = print_empty(m, w, h);
    // Told of the card as large as it will be, or the two would be a pixel apart.
    const size_t by = (size_t)px, last[2] = {w / by, h / by};
    deck_window(last, win);
    for (int k = 0; k < 4; k++) win[k] *= by;
    if (p->size[0] == win[2] && p->size[1] == win[3]) print_put(&art, p, win[0], win[1]);
    const Plate_ whole_ = {DECK_CARD, s, fw / 2.f / s - room, fh / 2.f / s - room, {fw / 2.f, fh / 2.f}, f->width * (float)small};
    plate(&out, &whole_, mul(back, .45f), rim, NULL, NULL, 0.f);
    // The picture, a plate for its name over the picture's lower edge, and a field for what is said of it.
    const float thin = mostf(px, (float)small * .012f);
    const Plate_ window = {DECK_CARD, s, (float)win[2] / 2.f / s, (float)win[3] / 2.f / s, {fw / 2.f, (float)win[1] + (float)win[3] / 2.f}, thin};
    const Floats shadow = shade_of(m, &art, (float)small * .02f);
    plate(&out, &window, back, mul(rim, .7f), &art, &shadow, (float)small * .025f);
    const float t0 = fh * (float)TITLE_AT / 100.f - fh * .015f, t1 = fh * (float)TITLE_TO / 100.f, x0 = fh * (float)TEXT_AT / 100.f, x1 = fh * (float)TEXT_TO / 100.f;
    if (one->text) {
        const Plate_ field = {DECK_CARD, s, (fw / 2.f - in) / s, (x1 - x0) / 2.f / s, {fw / 2.f, (x0 + x1) / 2.f}, thin * .6f};
        plate(&out, &field, panel, mul(rim, .45f), NULL, NULL, 0.f);
        // Words into lines, larger or smaller so that all of it finds room.
        Mem own;
        mem_open(&own);
        for (float tall = (x1 - x0) * .24f;; tall *= .9f) {
            const size_t most_ = (size_t)mostf((fw - 2.4f * in) / (tall * .5f), 4.f), n = strlen(one->text);
            DeckNames lines = {0};
            for (size_t i = 0; i < n;) {
                size_t to = i, last = i;
                for (; to < n && to - i <= most_; to++) if (one->text[to] == ' ') last = to;
                if (to >= n) last = n; else if (last == i) { last = to; while (last < n && ((uint8_t)one->text[last] & 0xc0) == 0x80) last++; }
                char *l = mem_grow(&own, NULL, &(size_t){0}, last - i + 1, 1);
                copy(l, one->text + i, last - i);
                PUSH(&own, lines, l);
                for (i = last; i < n && one->text[i] == ' ';) i++;
            }
            if ((float)lines.n * tall * 1.32f > (x1 - x0) * .86f && tall > 4.f * px) continue;
            const float top = (x0 + x1) / 2.f - (float)(lines.n - 1) * tall * .66f;
            for (size_t i = 0; i < lines.n && top + (float)i * tall * 1.32f < x1; i++) deck_text(&out, lines.p[i], false, fw / 2.f, top + (float)i * tall * 1.32f, tall * .72f, fw - 2.4f * in, v3(.72f, .70f, .66f));
            break;
        }
        mem_close(&own);
    }
    const Plate_ name = {DECK_CARD, s, (fw / 2.f - in * .72f) / s, (t1 - t0) / 2.f / s, {fw / 2.f, (t0 + t1) / 2.f}, thin};
    plate(&out, &name, mixed(back, panel, .4f), rim, NULL, NULL, 0.f);
    if (one->title) {
        const float tall = (t1 - t0) * .40f, y = (t0 + t1) / 2.f;
        deck_text(&out, one->title, true, fw / 2.f + tall * .05f, y + tall * .08f, tall, fw - 2.8f * in, BLACK);
        deck_text(&out, one->title, true, fw / 2.f, y, tall, fw - 2.8f * in, v3(.93f, .89f, .8f));
    }
    return out;
}

// ---- letters
typedef struct { V2 a, b; } Line_;
LIST(Line_, Lines_);
typedef struct { Mem *m; Lines_ l; V2 first, last; float by, x; } Pen;
static V2 at(const Pen *p, V2 q) { return (V2){{p->x + q.c[0] * p->by, -q.c[1] * p->by}}; }
static void shut(Pen *p) { if (p->last.c[0] != p->first.c[0] || p->last.c[1] != p->first.c[1]) PUSH(p->m, p->l, ((Line_){p->last, p->first})); p->last = p->first; }
static void pen_start(void *of, V2 q) { Pen *p = of; shut(p); p->first = p->last = at(p, q); }
static void pen_line(void *of, V2 q) { Pen *p = of; const V2 to = at(p, q); PUSH(p->m, p->l, ((Line_){p->last, to})); p->last = to; }
static void pen_bend(void *of, V2 a, V2 q) {
    Pen *p = of;
    const V2 from = p->last, c = at(p, a), to = at(p, q);
    for (int i = 1; i <= 6; i++) {
        const float t = (float)i / 6.f, u = 1.f - t;
        const V2 n = {{u * u * from.c[0] + 2.f * u * t * c.c[0] + t * t * to.c[0], u * u * from.c[1] + 2.f * u * t * c.c[1] + t * t * to.c[1]}};
        PUSH(p->m, p->l, ((Line_){p->last, n}));
        p->last = n;
    }
}
/// The letter that begins at `p`; how many bytes it has.
static size_t letter(const uint8_t *p, size_t n, uint32_t *out) {
    const size_t k = p[0] < 0x80 ? 1 : p[0] >= 0xf0 ? 4 : p[0] >= 0xe0 ? 3 : 2;
    if (k > n) { *out = '?'; return n; }
    *out = k == 1 ? p[0] : p[0] & (0x7fu >> k);
    for (size_t i = 1; i < k; i++) *out = *out << 6 | (p[i] & 0x3fu);
    return k;
}
void deck_text(Print *to, const char *words, bool serif, float x, float y, float size, float wide_, V3 color) {
    const FontFile *file = serif ? &make_fonts.serif : &make_fonts.sans;
    Font f;
    if (font_open(file->p, file->n, &f)) return;
    Mem own;
    mem_open(&own);
    Pen p = {.m = &own, .by = size / (float)f.high};
    const FontPen pen = {&p, pen_start, pen_line, pen_bend};
    const uint8_t *t = (const uint8_t *)words;
    for (size_t n = strlen(words), i = 0; i < n;) {
        uint32_t code;
        uint16_t id;
        i += letter(t + i, n - i, &code);
        if (!font_letter(&f, code, &id) && !font_letter(&f, '?', &id)) continue;
        font_draw(&f, id, &pen);
        shut(&p);
        p.first = p.last = (V2){{0.f, 0.f}};
        p.x += (float)font_wide(&f, id) * p.by;
    }
    const float k = p.x > wide_ ? wide_ / p.x : 1.f, left = x - p.x * k / 2.f, foot = y + size * k / 2.f;
    // Four rows of a pixel's height, each a row of crossings; round what goes round it once or more it is filled.
    enum { ROWS = 5 };
    const size_t w = to->size[0], h = to->size[1];
    Floats line = {0};
    SIZED(&own, line, w);
    typedef struct { float x; int way; } Cross_;
    LIST(Cross_, Crosses);
    Crosses c = {0};
    const int64_t y0 = whole((double)floorf(foot - size * k * 1.6f)), y1 = whole((double)ceilf(foot + size * k * .6f));
    for (int64_t row = y0 < 0 ? 0 : y0; row < y1 && row < (int64_t)h; row++) {
        FILL(line, 0.f);
        for (int r = 0; r < ROWS; r++) {
            const float ly = ((float)row + ((float)r + .5f) / (float)ROWS - foot) / k;
            c.n = 0;
            for (size_t i = 0; i < p.l.n; i++) {
                const Line_ *s = &p.l.p[i];
                if ((s->a.c[1] <= ly) == (s->b.c[1] <= ly)) continue;
                const float cx = left + (s->a.c[0] + (ly - s->a.c[1]) / (s->b.c[1] - s->a.c[1]) * (s->b.c[0] - s->a.c[0])) * k;
                PUSH(&own, c, ((Cross_){cx, s->b.c[1] > s->a.c[1] ? 1 : -1}));
                for (size_t j = c.n - 1; j && c.p[j - 1].x > c.p[j].x; j--) { const Cross_ o = c.p[j]; c.p[j] = c.p[j - 1]; c.p[j - 1] = o; }
            }
            int round_ = 0;
            for (size_t i = 0; i + 1 < c.n; i++) {
                round_ += c.p[i].way;
                if (!round_) continue;
                const float a = withinf(c.p[i].x, 0.f, (float)w), b = withinf(c.p[i + 1].x, 0.f, (float)w);
                for (size_t q = (size_t)a; q < w && (float)q < b; q++) line.p[q] += (leastf(b, (float)q + 1.f) - mostf(a, (float)q)) / (float)ROWS;
            }
        }
        for (size_t q = 0; q < w; q++) if (line.p[q] > 0.f) { RenderPixel *o = &AT(to->px, (size_t)row * w + q); *o = laid(*o, color, leastf(line.p[q], 1.f)); }
    }
    mem_close(&own);
}
