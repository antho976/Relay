// How the tool's own functions take their options, and `math` and `vec` (src/starlib.rs).
#include "star/in.h"

// ---- the nearest name
static size_t distance(Star *s, Text a, Text b) {
    const char *p, *end = b.p + b.n; size_t n = 0, m = 0;
    if (!star_in_afford(s, b.n + 1, 16)) return SIZE_MAX;
    uint32_t *y = star_in_room(s, (b.n + 1) * 4), before = 0; size_t *row = star_in_room(s, (b.n + 1) * 8), *last = star_in_room(s, (b.n + 1) * 8), *next = star_in_room(s, (b.n + 1) * 8);
    for (p = b.p; p < end;) y[n++] = star_in_letter(&p, end);
    for (size_t j = 0; j <= n; j++) row[j] = j;
    end = a.p + a.n;
    for (p = a.p; p < end; m++) {
        uint32_t c = star_in_letter(&p, end);
        next[0] = m + 1;
        for (size_t j = 0; j < n; j++) {
            size_t d = row[j] + (c != y[j]);
            if (next[j] + 1 < d) d = next[j] + 1;
            if (row[j + 1] + 1 < d) d = row[j + 1] + 1;
            // Two letters the wrong way round are one slip.
            if (m && j && c == y[j - 1] && before == y[j] && last[j - 1] + 1 < d) d = last[j - 1] + 1;
            next[j + 1] = d;
        }
        size_t *was = last; last = row; row = next; next = was;
        before = c;
        if (!star_in_tock(s, 1 + n / 16)) return SIZE_MAX;
    }
    return row[n];
}
static Text name_of(const char *p) { return (Text){p, strlen(p)}; }
static bool begins(Text t, Text with) { return t.n >= with.n && !memcmp(t.p, with.p, with.n); }
/// What others call an option, where the nearest letters would name another: `t` is not `at`.
static const char *const SAME[][2] = {{"t", "time"}, {"frame", "time"}, {"seconds", "time"}, {"pos", "at"}, {"position", "at"}, {"rotation", "rot"}, {"angle", "turn"}, {"bg", "background"}, {"fov", "lens"}, {"zoom", "near"}, {"anim", "clip"},
    {"animation", "clip"}, {"thickness", "thick"}, {"diameter", "r"}, {"radius", "r"}, {"segments", "seg"}, {"material", "mat"}, {"name", "kind"}, {"length", "long"}, {"resolution", "size"}};
static const char *nearest(Star *s, Text name, const char *const *names, size_t n) {
    for (size_t i = 0; i < sizeof SAME / sizeof *SAME; i++) if (same_text(name, name_of(SAME[i][0]))) for (size_t k = 0; k < n; k++) if (!strcmp(names[k], SAME[i][1])) return names[k];
    // "+z" is z, though "-z" has as many letters.
    if (name.n > 1 && *name.p == '+') for (size_t k = 0; k < n; k++) if (same_text((Text){name.p + 1, name.n - 1}, name_of(names[k]))) return names[k];
    // A name far longer than any option is near none.
    if (name.n > 4096) name.n = 0;
    const char *best = NULL; size_t least = 0, second = 0;
    Text low = text_low(s, name), str;
    Str *t = str_make(s, low);
    for (size_t i = 0; i < n; i++) {
        str = text_low(s, name_of(names[i]));
        size_t own = str_chars(t), its = str_chars(str_make(s, str)), few = own < its ? own : its, most = (few + 1) / 3, d = distance(s, low, str);
        bool begun = few >= 3 && (begins(low, str) || begins(str, low));
        if (d > (most ? most : 1) && !begun) continue;
        if (begun && d > 2) d = 2;
        size_t e = distance(s, name, name_of(names[i]));
        if (best && (d > least || (d == least && (e > second || (e == second && strcmp(names[i], best) >= 0))))) continue;
        best = names[i]; least = d; second = e;
    }
    return best;
}
const char *star_nearest(Star *s, Text name, const char *const *names, size_t n) { return nearest(s, name, names, n); }

// ---- options
bool star_bind(Star *s, Bound *b, const char *fname, const char *const *names, size_t n, size_t required, Val args, Val words) {
    *b = (Bound){.fname = fname, .names = names, .s = s};
    if (n > sizeof b->v / sizeof *b->v || required > n) give_up("more options than a Bound has room for");
    const Tuple *t = tuple_of(args);
    if (t->n > n) { star_fail(s, "%s() takes at most %i arguments, got %i", fname, (int64_t)n, (int64_t)t->n); return false; }
    for (size_t i = 0; i < t->n; i++) b->v[i] = t->p[i];
    for (size_t i = 0; i < words.dict->n; i++) {
        const Pair *p = &words.dict->p[i]; Text k = text_of(p->key.text); size_t at = 0;
        while (at < n && !same_text(name_of(names[at]), k)) at++;
        if (at < n && given(b->v[at])) { star_fail(s, "%s() got `%t` twice", fname, k); return false; }
        if (at < n) { b->v[at] = p->value; continue; }
        const char *near = nearest(s, k, names, n);
        Buf all = {.s = s};
        for (size_t j = 0; j < n; j++) { if (j) put_s(&all, ", "); put_s(&all, names[j]); }
        if (near) star_fail(s, "%s() has no option `%t`; it takes %t; did you mean `%s`?", fname, k, buf_text(&all), near);
        else star_fail(s, "%s() has no option `%t`; it takes %t", fname, k, buf_text(&all));
        return false;
    }
    for (size_t i = 0; i < required; i++) if (!given(b->v[i]) || b->v[i].kind == V_NONE) { star_fail(s, "%s() needs `%s`", fname, names[i]); return false; }
    // What a call cannot be without is no option of it.
    for (size_t i = 0; i < required; i++) b->read[i >> 6] |= 1ull << (i & 63);
    b->n = n;
    return true;
}
bool star_has(const Bound *b, const char *name) { for (size_t i = 0; i < b->n; i++) if (!strcmp(b->names[i], name)) return true; return false; }
Val star_in_bound(Bound *b, const char *name) {
    for (size_t i = 0; i < b->n; i++) if (!strcmp(b->names[i], name)) {
        b->read[i >> 6] |= 1ull << (i & 63);
        return b->v[i].kind == V_NONE ? UNSET : b->v[i];
    }
    give_up("an option that the function does not have");
}
void star_unbind(Bound *b) {
    for (size_t i = 0; i < b->n; i++) {
        if (!given(b->v[i]) || b->v[i].kind == V_NONE || (b->read[i >> 6] >> (i & 63) & 1) || b->s->unread_call) continue;
        b->s->unread_call = b->fname; b->s->unread_option = b->names[i];
    }
    b->n = 0;
}

// ---- where an option stands that had no say: src/unread.rs
static bool a_word(const char *p, const char *end) { uint32_t c = star_in_letter(&p, end); return is_alpha(c) || is_numeric(c) || c == '_'; }
static bool word_before(const char *from, const char *at) {
    if (at == from) return false;
    const char *p = at - 1;
    while (p > from && ((uint8_t)*p & 0xC0) == 0x80) p--;
    return a_word(p, at);
}
static const char *skip_space(const char *p, const char *end) {
    while (p < end) { const char *q = p; if (!is_space(star_in_letter(&q, end))) break; p = q; }
    return p;
}
static const char *found(const char *p, const char *end, Text what) { size_t at; return p <= end && text_find((Text){p, (size_t)(end - p)}, what, &at) ? p + at : NULL; }
bool star_unread(const Star *s, const char **call, const char **option, uint32_t *at) {
    if (!s->unread_call) return false;
    *call = s->unread_call; *option = s->unread_option;
    const char *dot = strrchr(*call, '.'), *plain = NULL; char open[128];
    size_t n = strlen(dot ? dot + 1 : *call);
    if (n + 1 >= sizeof open) give_up("a call with a name longer than there is room for");
    memcpy(open, dot ? dot + 1 : *call, n); open[n] = '(';
    Text name = name_of(*option);
    size_t many = s->n_ran < RAN ? s->n_ran : RAN;
    for (size_t k = 0; k < many; k++) {
        const char *from = s->text.p + s->ran[(s->n_ran - 1 - k) % RAN].from, *end = s->text.p + s->ran[(s->n_ran - 1 - k) % RAN].to, *last = end;
        for (;;) {       // its calls, the last first
            const char *c = NULL;
            for (const char *p = from; (p = found(p, end, (Text){open, n + 1})) && p < last; p += n + 1) if (!word_before(from, p)) c = p;
            if (!c) break;
            for (const char *p = c; (p = found(p, end, name)); p += name.n) {
                const char *q = skip_space(p + name.n, end);
                if (!word_before(c, p) && q < end && *q == '=' && !(q + 1 < end && q[1] == '=')) { *at = (uint32_t)(p - s->text.p); return true; }
            }
            if (!plain) plain = c;
            last = c;
        }
    }
    *at = plain ? (uint32_t)(plain - s->text.p) : many ? s->ran[(s->n_ran - 1) % RAN].from : 0;
    return true;
}
static const char *what_of(Star *s, const Bound *b, const char *name) { Buf o = {.s = s}; put_s(&o, b->fname); put_s(&o, "() `"); put_s(&o, name); star_in_put(&o, "`", 2); return o.p; }
bool star_a_num(Star *s, Val v, const char *what, double *out) {
    if (v.kind == V_NUM && isnan(v.d)) star_fail(s, "%s is not a number (nan)", what);
    else if (v.kind == V_NUM && isinf(v.d)) star_fail(s, "%s is endless (%s)", what, v.d < 0. ? "-inf" : "inf");
    else if (v.kind == V_NUM) *out = v.d;
    else if (in_32(v)) *out = (double)v.i;
    else if (v.kind == V_BOOL) *out = v.b ? 1. : 0.;
    else star_fail(s, "%s should be a number, not %y `%v`", what, v, v);
    return !s->failed;
}
bool star_a_list(Star *s, Val v, const char *what, const Val **p, size_t *n) {
    if (s->failed) return false;
    if (star_items(s, v, p, n)) return true;
    s->failed = false;
    if (v.kind == V_NUM && !isfinite(v.d)) { double x; return star_a_num(s, v, what, &x); }
    Buf mat = {.s = s};
    // What is second in a call is often taken for the material.
    if (v.kind == V_TEXT && strstr(what, "`at`")) { put_s(&mat, "; a material is said by name, mat="); put_debug(&mat, text_of(v.text)); }
    star_fail(s, "%s should be a list or tuple, not %y `%v`%t", what, v, v, buf_text(&mat));
    return false;
}
bool star_a_vec(Star *s, Val v, const char *what, double *out, size_t n) {
    const Val *p; size_t m; double z = 1.;
    if (!star_a_list(s, v, what, &p, &m)) return false;
    // A line that lies flat, as path.spline() gives one from flat points, is an outline too.
    if (n == 2 && m == 3) { if (star_a_num(s, p[2], what, &z) && z == 0.) m = 2; s->failed = false; }
    if (m == 1 && p[0].kind == V_TEXT) { star_fail(s, "%s should have %i numbers, has 1: `%v`; a word is said without the list, `%v`", what, (int64_t)n, v, p[0]); return false; }
    if (m != n) { star_fail(s, "%s should have %i numbers, has %i: `%v`", what, (int64_t)n, (int64_t)m, v); return false; }
    for (size_t i = 0; i < n; i++) if (!star_a_num(s, p[i], what, &out[i])) return false;
    return true;
}
bool bound_num(Star *s, Bound *b, const char *name, double *out) { Val v = star_in_bound(b, name); return !given(v) || star_a_num(s, v, what_of(s, b, name), out); }
bool bound_nums(Star *s, Bound *b, const char *name, double *out, size_t n) { Val v = star_in_bound(b, name); return !given(v) || star_a_vec(s, v, what_of(s, b, name), out, n); }
bool bound_text(Star *s, Bound *b, const char *name, Text *out) {
    Val v = star_in_bound(b, name);
    if (v.kind == V_TEXT) *out = text_of(v.text);
    else if (given(v)) star_fail(s, "%s should be text, not `%v`", what_of(s, b, name), v);
    return !s->failed;
}
bool bound_bool(Star *s, Bound *b, const char *name, bool *out) {
    Val v = star_in_bound(b, name);
    if (v.kind == V_BOOL) *out = v.b;
    else if (given(v)) star_fail(s, "%s should be True or False, not `%v`", what_of(s, b, name), v);
    return !s->failed;
}
bool bound_count(Star *s, Bound *b, const char *name, uint32_t least, uint32_t *out) {
    double n = *out;
    if (!bound_num(s, b, name, &n)) return false;
    if (!(trunc(n) == n) || n < least || n > 4096.) { star_fail(s, "%s should be a whole number from %i to 4096, not %g", what_of(s, b, name), (int64_t)least, n); return false; }
    *out = (uint32_t)n;
    return true;
}

// ---- math
typedef enum { SIN, COS, TAN, ASIN, ACOS, ATAN, SQRT, RADIANS, DEGREES, FLOOR, CEIL, FABS, EXP, LOG, ATAN2, HYPOT, COPYSIGN, POW } Math;
static Val do_math(Star *s, Val self, const Val *a, const Native *of) {
    (void)self;
    double x = 0., y = 0.;
    if (!star_a_num(s, a[0], of->params[0].name, &x) || (of->n > 1 && !star_a_num(s, a[1], of->params[1].name, &y))) return WRONG;
    switch (*(const Math *)of->more) {
        case SIN: return star_num(sin(x));
        case COS: return star_num(cos(x));
        case TAN: return star_num(tan(x));
        case ASIN: return star_num(asin(x));
        case ACOS: return star_num(acos(x));
        case ATAN: return star_num(atan(x));
        case SQRT: return star_num(sqrt(x));
        case RADIANS: return star_num(x * (M_PI / 180.));
        case DEGREES: return star_num(x * (180. / M_PI));
        case FLOOR: return star_num(floor(x));
        case CEIL: return star_num(ceil(x));
        case FABS: return star_num(fabs(x));
        case EXP: return star_num(exp(x));
        case LOG: return star_num(log(x));
        case ATAN2: return star_num(atan2(x, y));
        case HYPOT: return star_num(hypot(x, y));
        case COPYSIGN: return star_num(copysign(x, y));
        case POW: return star_num(pow(x, y));
    }
    return WRONG;
}
static const Param X[] = {{"x", P_ANY}}, YX[] = {{"y", P_ANY}, {"x", P_ANY}}, XY[] = {{"x", P_ANY}, {"y", P_ANY}}, A[] = {{"a", P_ANY}}, AB[] = {{"a", P_ANY}, {"b", P_ANY}}, AS[] = {{"a", P_ANY}, {"s", P_ANY}}, ABT[] = {{"a", P_ANY}, {"b", P_ANY}, {"t", P_ANY}};
#define DO(name, what, params) {name, do_math, PARAMS(params), &(const Math){what}, NULL}
static const Native MATHS[] = {DO("sin", SIN, X), DO("cos", COS, X), DO("tan", TAN, X), DO("asin", ASIN, X), DO("acos", ACOS, X), DO("atan", ATAN, X), DO("sqrt", SQRT, X), DO("radians", RADIANS, X), DO("degrees", DEGREES, X), DO("floor", FLOOR, X),
    DO("ceil", CEIL, X), DO("fabs", FABS, X), DO("exp", EXP, X), DO("log", LOG, X), DO("atan2", ATAN2, YX), DO("hypot", HYPOT, XY), DO("copysign", COPYSIGN, XY), DO("pow", POW, XY)};

// ---- vec
static Val three(Star *s, double x, double y, double z) { return star_tuple(s, (const Val[]){star_num(x), star_num(y), star_num(z)}, 3); }
typedef enum { ADD, SUB, MUL, DOT, CROSS, LENGTH, NORM, LERP } Vec;
static Val do_vec(Star *s, Val self, const Val *v, const Native *of) {
    (void)self;
    Vec what = *(const Vec *)of->more; double a[3], b[3] = {0}, t = 0.;
    if (!star_a_vec(s, v[0], "a", a, 3)) return WRONG;
    if (what == MUL ? !star_a_num(s, v[1], "s", &t) : of->n > 1 && !star_a_vec(s, v[1], "b", b, 3)) return WRONG;
    if (what == LERP && !star_a_num(s, v[2], "t", &t)) return WRONG;
    switch (what) {
        case ADD: return three(s, a[0] + b[0], a[1] + b[1], a[2] + b[2]);
        case SUB: return three(s, a[0] - b[0], a[1] - b[1], a[2] - b[2]);
        case MUL: return three(s, a[0] * t, a[1] * t, a[2] * t);
        case DOT: return star_num(a[0] * b[0] + a[1] * b[1] + a[2] * b[2]);
        case CROSS: return three(s, a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]);
        case LENGTH: return star_num(sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]));
        case NORM: { double l = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); if (!(l > 1e-300)) l = 1e-300; return three(s, a[0] / l, a[1] / l, a[2] / l); }
        case LERP: return three(s, a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t);
    }
    return WRONG;
}
#undef DO
#define DO(name, what, params) {name, do_vec, PARAMS(params), &(const Vec){what}, NULL}
static const Native VECS[] = {DO("add", ADD, AB), DO("sub", SUB, AB), DO("mul", MUL, AS), DO("dot", DOT, AB), DO("cross", CROSS, AB), DO("length", LENGTH, A), DO("norm", NORM, A), DO("lerp", LERP, ABT)};
void star_math(Star *s, const Native *own, size_t n) {
    Val m = star_space(s, "math"), v = star_space(s, "vec");
    star_give_in(s, m, "pi", star_num(M_PI)); star_give_in(s, m, "tau", star_num(2. * M_PI));
    for (size_t i = 0; i < sizeof MATHS / sizeof *MATHS; i++) {
        const Native *is = &MATHS[i];
        for (size_t k = 0; k < n; k++) if (!strcmp(own[k].name, is->name)) is = &own[k];
        star_give_in(s, m, is->name, star_native(s, is));
        star_give(s, is->name, star_native(s, is));     // bare too: a recipe may still call a thing of its own `floor`
    }
    for (size_t i = 0; i < sizeof VECS / sizeof *VECS; i++) star_give_in(s, v, VECS[i].name, star_native(s, &VECS[i]));
    star_give(s, "math", m); star_give(s, "vec", v);
    star_give(s, "tau", star_num(2. * M_PI));
}
