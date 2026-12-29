// How a number or a word is written into a text: the "03" of "Wall_%03d", the ".2f" of "{:.2f}". The Rust's language had none of it; every maker
// of numbered parts and of labels asks for it.
#include <stdio.h>
#include "star/in.h"

enum { WIDEST = 400, FINEST = 60 };
bool fill_read(Star *s, Text t, bool old, FillHow *o, size_t *took) {
    size_t i = 0, n = t.n; const char *p = t.p;
    *o = (FillHow){.fill = ' ', .places = -1};
    #define IS(c) (i < n && p[i] == (c))
    if (old) for (; i < n && p[i] && strchr("-0+", p[i]); i++) { if (p[i] == '-') o->to = '<'; else if (p[i] == '0') o->nought = true; else o->sign = '+'; }
    else {
        if (n > 1 && strchr("<>^=", p[1]) && p[1] && p[0] > 0) { o->fill = p[0]; o->to = p[1]; i = 2; } else if (n && strchr("<>^=", p[0]) && p[0]) o->to = p[i++];
        if (IS('+') || IS('-') || IS(' ')) { if (p[i] != '-') o->sign = p[i]; i++; }
        if (IS('0')) { o->nought = true; i++; }
    }
    size_t wide = 0, places = 0;
    for (; i < n && p[i] >= '0' && p[i] <= '9'; i++) wide = wide > WIDEST ? wide : wide * 10 + (size_t)(p[i] - '0');
    if (IS('.')) {
        const size_t from = ++i;
        for (; i < n && p[i] >= '0' && p[i] <= '9'; i++) places = places > FINEST ? places : places * 10 + (size_t)(p[i] - '0');
        if (i == from && !old) return star_fail(s, "Format specifier `%t` has a point and no number after it", t), false;
        o->places = (int)places;
    }
    #undef IS
    if (wide > WIDEST || places > FINEST) return star_fail(s, "Format `%t` is too wide or too fine: at most %i letters and %i places", t, (int64_t)WIDEST, (int64_t)FINEST), false;
    o->wide = wide;
    *took = i;
    return true;
}
/// What is written, its sign first, among as many letters as it is to be wide.
void fill_put(Buf *b, Text t, const FillHow *h, bool number) {
    size_t n = 0, sign = 0;
    for (size_t i = 0; i < t.n; i++) n += ((uint8_t)t.p[i] & 0xC0) != 0x80;
    const bool plain = number && h->sign && !(t.n && (t.p[0] == '-' || t.p[0] == '+'));
    if (plain) n++;
    const size_t more = h->wide > n ? h->wide - n : 0;
    const bool inner = number && (h->to == '=' || (!h->to && h->nought));
    const char to = h->to && h->to != '=' ? h->to : number ? '>' : '<', with = h->nought && h->fill == ' ' && (inner || h->to != '<') && number ? '0' : h->fill;
    const size_t left = inner ? 0 : to == '>' ? more : to == '^' ? more / 2 : 0;
    for (size_t i = 0; i < left; i++) put_c(b, with);
    if (plain) put_c(b, h->sign); else if (number && t.n && (t.p[0] == '-' || t.p[0] == '+')) { put_c(b, t.p[0]); sign = 1; }
    for (size_t i = 0; inner && i < more; i++) put_c(b, with);
    star_in_put(b, t.p + sign, t.n - sign);
    for (size_t i = left; !inner && i < more; i++) put_c(b, with);
}
Text fill_letters(Text t, int most) {
    size_t i = 0;
    for (int k = 0; i < t.n; i++) if (((uint8_t)t.p[i] & 0xC0) != 0x80 && k++ == most) break;
    return (Text){t.p, i};
}
void fill_real(Buf *b, double d, char kind, int places) {
    char t[400];                                            // the largest there is has 309 digits before the point
    if (!isfinite(d)) { put_s(b, isnan(d) ? "nan" : d < 0. ? "-inf" : "inf"); return; }
    switch (kind) {
        case 'e': snprintf(t, sizeof t, "%.*e", places, d); break;
        case 'E': snprintf(t, sizeof t, "%.*E", places, d); break;
        case 'g': snprintf(t, sizeof t, "%.*g", places, d); break;
        case 'G': snprintf(t, sizeof t, "%.*G", places, d); break;
        default: snprintf(t, sizeof t, "%.*f", places, d);
    }
    put_s(b, t);
}
bool fill_new(Buf *b, Val v, Text said) {
    Star *s = b->s; FillHow h; size_t took; Buf o = {.s = s}; double d; int32_t w;
    if (!fill_read(s, said, false, &h, &took)) return false;
    const char kind = took < said.n ? said.p[took] : 0;
    if (said.n - took > 1 || (kind && !strchr("sdxXofFeEgG%", kind))) return star_fail(s, "Unknown format `%t`: write it as in \"{:03d}\", \"{:.2f}\", \"{:>8}\"", said), false;
    const bool number = is_num(v);
    if (kind == 's' || (!kind && !number)) { put_str(&o, v); fill_put(b, h.places < 0 ? buf_text(&o) : fill_letters(buf_text(&o), h.places), &h, false); return !s->failed; }
    if (kind == 'd' || kind == 'x' || kind == 'X' || kind == 'o') {
        if (v.kind == V_NUM && floor(v.d) == v.d && num_32(v.d, &w)) v = star_int(w);
        if (!is_int(v)) return star_fail(s, "Format `%t` is for a whole number, not %y `%v`", said, v, v), false;
        if (kind != 'd' && (v.kind == V_INT ? v.i < 0 : v.big->minus)) put_c(&o, '-');
        put_int(&o, v, kind == 'd' ? 10 : kind == 'o' ? 8 : 16, kind == 'X');
    } else if (!num_of(v, &d)) return star_fail(s, "Format `%t` is for a number, not %y `%v`", said, v, v), false;
    else if (kind == '%') { fill_real(&o, d * 100., 'f', h.places < 0 ? 6 : h.places); put_c(&o, '%'); }
    else if (!kind && h.places < 0) put_str(&o, v);
    else fill_real(&o, d, kind ? kind : 'g', h.places < 0 ? 6 : h.places);
    fill_put(b, buf_text(&o), &h, true);
    return !s->failed;
}
