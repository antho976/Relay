// What is read of a font file: which letter is where, how wide, and its outline. The tables head, hhea, maxp, hmtx, loca, glyf, cmap
// (its format 4, which our two fonts have) and OS/2, as the crate ttf-parser 0.25.1 reads them. A file is never believed: every
// number is asked for by its place in the bytes there are, and what is not there is an answer.
#include "model/font.h"

typedef FontBytes B;
static B cut_of(B b, size_t from, size_t n) { return b.p && from <= b.n && n <= b.n - from ? (B){b.p + from, n} : (B){0}; }
static bool u8_at(B b, size_t at, uint8_t *out) { if (!b.p || at >= b.n) return false; *out = b.p[at]; return true; }
static bool u16_at(B b, size_t at, uint16_t *out) { if (!b.p || b.n < 2 || at > b.n - 2) return false; *out = (uint16_t)(b.p[at] << 8 | b.p[at + 1]); return true; }
static bool i16_at(B b, size_t at, int16_t *out) { uint16_t x; if (!u16_at(b, at, &x)) return false; *out = (int16_t)x; return true; }
static bool u32_at(B b, size_t at, uint32_t *out) { uint16_t x, y; if (!u16_at(b, at, &x) || !u16_at(b, at + 2, &y)) return false; *out = (uint32_t)x << 16 | y; return true; }

const char *font_open(const uint8_t *p, size_t n, Font *out) {
    B all = {p, n}, head = {0}, hhea = {0}, maxp = {0}, hmtx = {0}, loca = {0}, os2 = {0};
    uint32_t magic, version;
    uint16_t tables, per_em, format, last;
    *out = (Font){0};
    if (!u32_at(all, 0, &magic) || (magic != 0x00010000 && magic != 0x74727565 && magic != 0x4F54544F)) return "unknown magic";
    if (!u16_at(all, 4, &tables) || !cut_of(all, 12, (size_t)tables * 16).p) return "malformed font";
    for (size_t i = 0; i < tables; i++) {
        uint32_t tag, at, many;
        if (!u32_at(all, 12 + i * 16, &tag) || !u32_at(all, 20 + i * 16, &at) || !u32_at(all, 24 + i * 16, &many)) return "malformed font";
        B t = cut_of(all, at, many);
        switch (tag) {
            case 0x68656164: head = t; break;
            case 0x68686561: hhea = t; break;
            case 0x6D617870: maxp = t; break;
            case 0x686D7478: hmtx = t; break;
            case 0x6C6F6361: loca = t; break;
            case 0x676C7966: out->glyf = t; break;
            case 0x636D6170: out->cmap = t; break;
            case 0x4F532F32: os2 = t; break;
            default: break;
        }
    }
    if (head.n < 54 || !u16_at(head, 18, &per_em) || !u16_at(head, 50, &format) || per_em < 16 || per_em > 16384 || format > 1) return "the head table is missing or malformed";
    if (hhea.n < 36 || !u16_at(hhea, 34, &out->wides)) return "the hhea table is missing or malformed";
    if (!u32_at(maxp, 0, &version) || (version != 0x5000 && version != 0x10000) || !u16_at(maxp, 4, &out->glyphs) || !out->glyphs) return "the maxp table is missing or malformed";
    if (out->wides) out->hmtx = cut_of(hmtx, 0, (size_t)out->wides * 4);
    // Where each letter is: one place more than there are letters, as far as the table goes.
    out->far = format == 1;
    size_t places = loca.n / (out->far ? 4 : 2), want = out->glyphs == UINT16_MAX ? UINT16_MAX : out->glyphs + 1u;
    if (loca.p && places <= UINT16_MAX) { out->places = (uint16_t)(want < places ? want : places); out->loca = loca; }
    static const uint8_t LONG[6] = {78, 86, 96, 96, 96, 100};
    out->high = 700;
    if (u16_at(os2, 0, &last) && last < 6 && os2.n >= LONG[last] && last >= 2) { int16_t h; if (i16_at(os2, 88, &h)) out->high = h; }
    return NULL;
}

/// How many runs a table of the fourth way has; none: it is not all there.
static size_t runs_of(B t) { uint16_t twice; return u16_at(t, 6, &twice) && cut_of(t, 0, 16 + twice / 2u * (size_t)8).p ? twice / 2u : 0; }
/// A letter's number by that way: runs of codes, each with a shift or a list.
static bool found(B t, size_t runs, uint16_t code, uint16_t *out) {
    size_t ends = 14, starts = ends + runs * 2 + 2, shifts = starts + runs * 2, places = shifts + runs * 2;
    for (size_t lo = 0, hi = runs; hi > lo;) {
        size_t i = (lo + hi) / 2;
        uint16_t end, start, shift, place, value;
        if (!u16_at(t, ends + i * 2, &end)) return false;
        if (end < code) { lo = i + 1; continue; }
        if (!u16_at(t, starts + i * 2, &start)) return false;
        if (start > code) { hi = i; continue; }
        if (!u16_at(t, places + i * 2, &place) || !u16_at(t, shifts + i * 2, &shift)) return false;
        if (!place) { *out = (uint16_t)(code + shift); return true; }
        uint32_t by = (uint32_t)(code - start) * 2;
        if (place == 0xFFFF || by > UINT16_MAX || !u16_at(t, (uint16_t)(places + i * 2 + by + place), &value) || !value) return false;
        *out = (uint16_t)(value + shift);
        return *out < 0x8000;
    }
    return false;
}
bool font_letter(const Font *f, uint32_t code, uint16_t *out) {
    uint16_t many;
    if (code > UINT16_MAX || !u16_at(f->cmap, 2, &many) || !cut_of(f->cmap, 4, (size_t)many * 8).p) return false;
    for (size_t i = 0; i < many; i++) {
        uint16_t who, how, format;
        uint32_t at;
        if (!u16_at(f->cmap, 4 + i * 8, &who) || !u16_at(f->cmap, 6 + i * 8, &how) || !u32_at(f->cmap, 8 + i * 8, &at) || who > 4 || at > f->cmap.n) return false;
        B t = cut_of(f->cmap, at, f->cmap.n - at);
        if (!u16_at(t, 0, &format) || (format == 4 && !runs_of(t))) return false;
        if (format == 4 && (who == 0 || (who == 3 && how == 1)) && found(t, runs_of(t), (uint16_t)code, out)) return true;
    }
    return false;
}
uint16_t font_wide(const Font *f, uint16_t id) {
    uint16_t w, all = f->glyphs > f->wides ? f->glyphs : f->wides;
    if (!f->hmtx.p || id >= all || !u16_at(f->hmtx, (id < f->wides ? id : f->wides - 1u) * (size_t)4, &w)) return 500;
    return w;
}

// ---- outlines
typedef struct { float a, b, c, d, e, f; } Turned;
typedef struct { const Font *font; const FontPen *pen; float box[4]; size_t left; } Drawing;       // `left`: how many points it may still have
typedef struct { Drawing *d; Turned by; bool plain, on, off, last; V2 first_on, first_off, last_off; } Line;
static V2 v2(float x, float y) { return (V2){{x, y}}; }
static V2 half(V2 a, V2 b) { return v2(a.c[0] + 0.5f * (b.c[0] - a.c[0]), a.c[1] + 0.5f * (b.c[1] - a.c[1])); }
static V2 moved(const Line *l, V2 p) {
    if (!l->plain) p = v2(l->by.a * p.c[0] + l->by.c * p.c[1] + l->by.e, l->by.b * p.c[0] + l->by.d * p.c[1] + l->by.f);
    for (int k = 0; k < 2; k++) { l->d->box[k] = leastf(l->d->box[k], p.c[k]); l->d->box[k + 2] = mostf(l->d->box[k + 2], p.c[k]); }
    return p;
}
static void to_start(Line *l, V2 p) { p = moved(l, p); l->d->pen->start(l->d->pen->of, p); }
static void to_line(Line *l, V2 p) { p = moved(l, p); l->d->pen->line(l->d->pen->of, p); }
static void to_bend(Line *l, V2 a, V2 p) { a = moved(l, a); p = moved(l, p); l->d->pen->bend(l->d->pen->of, a, p); }
static void point(Line *l, V2 p, bool on, bool end) {
    if (!l->on) {
        if (on) { l->on = true; l->first_on = p; to_start(l, p); }
        else if (l->off) { V2 m = half(l->first_off, p); l->on = l->last = true; l->first_on = m; l->last_off = p; to_start(l, m); }
        else { l->off = true; l->first_off = p; }
    } else if (l->last) {
        if (on) { l->last = false; to_bend(l, l->last_off, p); }
        else { V2 was = l->last_off; l->last_off = p; to_bend(l, was, half(was, p)); }
    } else if (on) to_line(l, p);
    else { l->last = true; l->last_off = p; }
    if (!end) return;
    if (l->off && l->last) { l->last = false; to_bend(l, l->last_off, half(l->last_off, l->first_off)); }
    if (l->on && l->off) to_bend(l, l->first_off, l->first_on);
    else if (l->on && l->last) to_bend(l, l->last_off, l->first_on);
    else if (l->on) to_line(l, l->first_on);
    l->on = l->off = l->last = false;
}
static bool plain_letter(Drawing *d, B t, size_t lines, Turned by) {
    uint16_t end, skip, prev = 0;
    if (!cut_of(t, 0, lines * 2).p || !u16_at(t, lines * 2 - 2, &end) || end == UINT16_MAX) return false;
    size_t points = end + 1u;
    if (points == 1) return true;
    if (!u16_at(t, lines * 2, &skip)) return false;
    // How long each list is comes of the marks, which are gone through twice.
    size_t marks = lines * 2 + 2 + skip, at = marks, x_long = 0, y_long = 0;
    for (size_t left = points; left;) {
        uint8_t m, again = 0;
        if (!u8_at(t, at++, &m) || (m & 8 && !u8_at(t, at++, &again)) || again + 1u > left) return false;
        size_t many = again + 1u;
        x_long += many * (m & 2 ? 1 : m & 16 ? 0 : 2);
        y_long += many * (m & 4 ? 1 : m & 32 ? 0 : 2);
        left -= many;
    }
    B mark = cut_of(t, marks, at - marks), xs = cut_of(t, at, x_long), ys = cut_of(t, at + x_long, y_long);
    if (!mark.p || (x_long && !xs.p) || (y_long && !ys.p) || at + x_long > t.n || at + x_long + y_long > t.n) return false;
    if (points > d->left) return false;
    d->left -= points;
    if (!u16_at(t, 0, &prev)) return false;
    uint16_t left = prev;
    size_t line = 1, m_at = 0, x_at = 0, y_at = 0;
    uint8_t m = 0, again = 0;
    int16_t x = 0, y = 0;
    Line l = {.d = d, .by = by, .plain = by.a == 1.f && by.b == 0.f && by.c == 0.f && by.d == 1.f && by.e == 0.f && by.f == 0.f};
    for (size_t i = 0; i < points; i++) {
        bool last = left == 0;
        if (last) {
            uint16_t next;
            if (line < lines && u16_at(t, line * 2, &next)) { if (!u16_at(t, line * 2 - 2, &prev)) prev = 0; left = next > prev ? (uint16_t)(next - prev - 1) : 0; }
            if (line < UINT16_MAX) line++;
        } else left--;
        if (!again) { if (!u8_at(mark, m_at++, &m)) m = 0; if (m & 8 && !u8_at(mark, m_at++, &again)) again = 0; } else again--;
        for (int k = 0; k < 2; k++) {
            int16_t *to = k ? &y : &x, by_ = 0;
            uint8_t one = 0;
            size_t *from = k ? &y_at : &x_at;
            bool small = m & (k ? 4 : 2), same = m & (k ? 32 : 16);
            if (small) { if (!u8_at(k ? ys : xs, (*from)++, &one)) one = 0; by_ = same ? one : (int16_t)-one; }
            else if (!same) { if (!i16_at(k ? ys : xs, *from, &by_)) by_ = 0; *from += 2; }
            *to = (int16_t)(uint16_t)((uint16_t)*to + (uint16_t)by_);
        }
        point(&l, v2((float)x, (float)y), m & 1, last);
    }
    return true;
}
static B bytes_of(const Font *f, uint16_t id) {
    uint32_t from, to;
    if (id == UINT16_MAX || id + 1u >= f->places) return (B){0};
    if (f->far) { if (!u32_at(f->loca, id * (size_t)4, &from) || !u32_at(f->loca, id * (size_t)4 + 4, &to)) return (B){0}; }
    else { uint16_t a, b; if (!u16_at(f->loca, id * (size_t)2, &a) || !u16_at(f->loca, id * (size_t)2 + 2, &b)) return (B){0}; from = a * 2u; to = b * 2u; }
    return from >= to ? (B){0} : cut_of(f->glyf, from, to - from);
}
/// False: something in it is not as it should be, and what comes after is left out too.
static bool drawn(Drawing *d, B t, int deep, Turned by) {
    int16_t lines;
    if (deep >= 32 || !i16_at(t, 0, &lines)) return false;
    if (lines && t.n < 10) return false;
    B rest = cut_of(t, 10, t.n < 10 ? 0 : t.n - 10);
    if (lines > 0 && !plain_letter(d, rest, (size_t)lines, by)) return false;
    // Made of others, each moved.
    for (size_t at = 0; lines < 0;) {
        uint16_t how, id;
        Turned o = {1.f, 0.f, 0.f, 1.f, 0.f, 0.f};
        if (!u16_at(rest, at, &how) || !u16_at(rest, at + 2, &id)) break;
        at += 4;
        bool all = true;
        if (how & 2) {
            if (how & 1) { int16_t x, y; all = i16_at(rest, at, &x) && i16_at(rest, at + 2, &y); if (all) { o.e = (float)x; o.f = (float)y; } at += 4; }
            else { uint8_t x, y; all = u8_at(rest, at, &x) && u8_at(rest, at + 1, &y); if (all) { o.e = (float)(int8_t)x; o.f = (float)(int8_t)y; } at += 2; }
        }
        size_t many = how & 0x80 ? 4 : how & 0x40 ? 2 : how & 8 ? 1 : 0;
        float n[4] = {0};
        for (size_t i = 0; i < many && all; i++) { int16_t x; all = i16_at(rest, at, &x); if (all) SPOT(n, i) = (float)x / 16384.f; at += 2; }
        if (!all) break;
        if (many == 4) { o.a = n[0]; o.b = n[1]; o.c = n[2]; o.d = n[3]; } else if (many) { o.a = n[0]; o.d = n[many - 1]; }
        if (!d->left) return false;
        d->left--;
        B one = bytes_of(d->font, id);
        if (one.p) {
            Turned x = {by.a * o.a + by.c * o.b, by.b * o.a + by.d * o.b, by.a * o.c + by.c * o.d, by.b * o.c + by.d * o.d, by.a * o.e + by.c * o.f + by.e, by.b * o.e + by.d * o.f + by.f};
            if (!drawn(d, one, deep + 1, x)) return false;
        }
        if (!(how & 0x20)) break;
    }
    // One that goes out of what a font may say is an answer too.
    bool none = d->box[0] == FLT_MAX && d->box[1] == FLT_MAX && d->box[2] == -FLT_MAX && d->box[3] == -FLT_MAX;
    for (int k = 0; k < 4 && !none; k++) if (!(d->box[k] > -32769.f && d->box[k] < 32768.f)) return false;
    return true;
}
void font_draw(const Font *f, uint16_t id, const FontPen *pen) {
    Drawing d = {f, pen, {FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX}, 1000000};
    B t = bytes_of(f, id);
    if (t.p) drawn(&d, t, 0, (Turned){1.f, 0.f, 0.f, 1.f, 0.f, 0.f});
}
