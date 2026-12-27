// What the options of a call are read by. See opts.h.
#include "render/opts.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "star/in.h"

const char *opts_zero(Star *s, Text t) {
    char *p = star_room(s, t.n + 1);
    copy(p, t.p, t.n);
    return p;
}
Text opts_say(Star *s, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) give_up("words that cannot be put together");
    char *p = star_room(s, (size_t)n + 1);
    vsnprintf(p, (size_t)n + 1, how, b);
    va_end(b);
    return (Text){p, (size_t)n};
}
Text opts_quoted(Star *s, Text t) { Buf b = {.s = s}; put_debug(&b, t); return buf_text(&b); }
Text opts_json(Star *s, const Json *v) {
    JsonOut o = json_out(s->mem, false);
    json_put(&o, v);
    return (Text){(const char *)o.to.p, o.to.n};
}
Text opts_listed(Star *s, const char *const *names, size_t n) {
    Buf b = {.s = s};
    for (size_t i = 0; i < n; i++) { if (i) put_s(&b, ", "); put_s(&b, names[i]); }
    return buf_text(&b);
}
double opts_short(float x) {
    char t[REAL_ROOM + 1] = {0};
    if (!isfinite(x)) return (double)x;
    t[real32_text(x, t)] = 0;
    return strtod(t, NULL);
}

Opts opts_of(Star *s, const Json *v, Text what, const char *const *names, size_t n) {
    Opts o = {s, what, NULL};
    if (star_failed(s) || !v || v->kind == JSON_NULL) return o;
    if (v->kind != JSON_OBJECT) { star_fail(s, "%t should be a dict of %t, not %t", what, opts_listed(s, names, n), opts_json(s, v)); return o; }
    for (size_t i = 0; i < v->n; i++) {
        Text k = {v->pairs[i].key, v->pairs[i].len};
        size_t at = 0;
        while (at < n && !(strlen(names[at]) == k.n && !memcmp(names[at], k.p, k.n))) at++;
        if (at < n) continue;
        const char *near = star_nearest(s, k, names, n);
        if (near) star_fail(s, "%t has no option `%t`; did you mean `%s`?", what, k, near);
        else star_fail(s, "%t has no option `%t`; it takes %t", what, k, opts_listed(s, names, n));
        return o;
    }
    o.map = v;
    return o;
}
const Json *opts_get(const Opts *o, const char *k) {
    const Json *v = o->map ? json_get(o->map, k) : NULL;
    return v && v->kind != JSON_NULL ? v : NULL;
}
float opts_num(const Opts *o, const char *k, float or) {
    const Json *v = opts_get(o, k);
    double x;
    if (!v || star_failed(o->s)) return or;
    if (json_f64(v, &x) && isfinite((float)x)) return (float)x;
    star_fail(o->s, "%t `%s` should be a number, not %t", o->what, k, opts_json(o->s, v));
    return or;
}
float opts_part(const Opts *o, const char *k, float or, float low_, float high) {
    float x = opts_num(o, k, or);
    if (star_failed(o->s) || !opts_get(o, k) || (x >= low_ && x <= high)) return x;
    star_fail(o->s, "%t `%s` goes from %g to %g, is %g", o->what, k, opts_short(low_), opts_short(high), opts_short(x));
    return or;
}
bool opts_flag(const Opts *o, const char *k, bool or) {
    const Json *v = opts_get(o, k);
    if (!v || star_failed(o->s)) return or;
    if (v->kind == JSON_TRUE || v->kind == JSON_FALSE) return v->kind == JSON_TRUE;
    star_fail(o->s, "%t `%s` should be true or false, not %t", o->what, k, opts_json(o->s, v));
    return or;
}
bool opts_text(const Opts *o, const char *k, Text *out) {
    const Json *v = opts_get(o, k);
    if (!v || star_failed(o->s)) return false;
    if (v->kind != JSON_TEXT) { star_fail(o->s, "%t `%s` should be text, not %t", o->what, k, opts_json(o->s, v)); return false; }
    *out = (Text){v->text, v->n};
    return true;
}
static Text named(const Opts *o, const char *k) { return opts_say(o->s, "%.*s `%s`", (int)o->what.n, o->what.p, k); }
bool opts_color(const Opts *o, const char *k, V3 *out) {
    const Json *v = opts_get(o, k);
    if (!v || star_failed(o->s)) return false;
    *out = opts_a_color(o->s, v, named(o, k));
    return true;
}
bool opts_v3(const Opts *o, const char *k, V3 *out) {
    const Json *v = opts_get(o, k);
    if (!v || star_failed(o->s)) return false;
    if (opts_nums(v, out->c, 3)) return true;
    star_fail(o->s, "%t `%s` should be three numbers, not %t", o->what, k, opts_json(o->s, v));
    return false;
}

bool opts_nums(const Json *v, float *out, size_t n) {
    double x;
    if (v->kind != JSON_LIST || v->n != n) return false;
    for (size_t i = 0; i < n; i++) {
        if (!json_f64(&v->list[i], &x)) return false;
        out[i] = (float)x;
    }
    return true;
}
static int digit_of(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
bool opts_hex(Text s, V3 *out) {
    if (!s.n || s.p[0] != '#') return false;
    char t[6];
    if (s.n == 4) for (size_t i = 0; i < 6; i++) t[i] = s.p[1 + i / 2];
    else if (s.n == 7) memcpy(t, s.p + 1, 6);
    else return false;
    uint32_t v = 0;
    // The Rust reads a whole number, which may have its sign.
    for (size_t i = t[0] == '+'; i < 6; i++) {
        int d = digit_of(t[i]);
        if (d < 0) return false;
        v = v * 16 + (uint32_t)d;
    }
    for (int k = 0; k < 3; k++) {
        float c = (float)(v >> (16 - 8 * k) & 255) / 255.f;
        out->c[k] = c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
    }
    return true;
}
V3 opts_a_color(Star *s, const Json *v, Text what) {
    V3 c = {{0.f, 0.f, 0.f}};
    if (star_failed(s)) return c;
    if (v->kind == JSON_TEXT && opts_hex((Text){v->text, v->n}, &c)) return c;
    if (opts_nums(v, c.c, 3) && c.c[0] >= 0.f && c.c[1] >= 0.f && c.c[2] >= 0.f) return c;
    star_fail(s, "%t is a colour, \"#rrggbb\" or three numbers of linear light, not %t", what, opts_json(s, v));
    return v3(0.f, 0.f, 0.f);
}
/// How far off something is, as it stands after a ^: three numbers with commas between.
static bool upright(Star *s, Text t, V3 *out) {
    const char *p = t.p, *end = t.p + t.n;
    for (int k = 0; k < 3; k++) {
        const char *to = memchr(p, ',', (size_t)(end - p));
        if (!to != (k == 2)) return false;
        if (!to) to = end;
        Text one = {p, (size_t)(to - p)};
        for (;;) {                       // the spaces round it, of any script
            const char *q = one.p;
            if (!one.n || !is_space(star_in_letter(&q, one.p + one.n))) break;
            one.n -= (size_t)(q - one.p);
            one.p = q;
        }
        while (one.n) {
            const char *q = one.p + one.n - 1, *r;
            while (q > one.p && ((uint8_t)*q & 0xc0) == 0x80) q--;
            r = q;
            if (!is_space(star_in_letter(&r, one.p + one.n))) break;
            one.n = (size_t)(q - one.p);
        }
        double d;
        if (!read_num(s, one, &d)) return false;
        // Read again as the smaller number it is to be: by way of the larger one it would be rounded twice.
        out->c[k] = isfinite(d) ? strtof(opts_zero(s, one), NULL) : (float)d;
        p = to + 1;
    }
    return true;
}
MoodSpot opts_a_spot(Star *s, const Json *v, Text what) {
    MoodSpot o = {NULL, {{0.f, 0.f, 0.f}}};
    if (star_failed(s)) return o;
    if (v->kind == JSON_TEXT) {
        const char *cut = v->n ? memchr(v->text, '^', v->n) : NULL;
        size_t n = cut ? (size_t)(cut - v->text) : v->n;
        o.of = opts_zero(s, (Text){v->text, n});
        if (cut && !upright(s, (Text){cut + 1, v->n - n - 1}, &o.at)) star_fail(s, "%t is %t: after ^ go three numbers, metres in the world's axes, such as \"hand_r^0,0,.15\"", what, opts_json(s, v));
        return o;
    }
    if (opts_nums(v, o.at.c, 3) && isfinite(o.at.c[0]) && isfinite(o.at.c[1]) && isfinite(o.at.c[2])) return o;
    star_fail(s, "%t is a place [x, y, z], or the name of a thing, a material or a bone in the picture, not %t", what, opts_json(s, v));
    return o;
}
