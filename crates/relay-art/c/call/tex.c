// src/star_tex.rs: fields, layers of paint, ready materials, and what puts them on an asset.
#include "call/in.h"

// ---- a field: a number at every place of a surface
static Text show_field(Star *s, Val v) { (void)s; (void)v; return T("tex field"); }
static Val new_field(Star *s, RField f) { return BAD ? WRONG_ : star_host(s, &call_FIELD, NEW(RField, f)); }
RField call_field(Star *s, Val v, const char *what) {
    const RField *f = held(v, &call_FIELD);
    if (f) return *f;
    if (numeric(v)) return (RField){.is = FIELD_NUM, .num = num(s, v, what)};
    star_fail(s, "%s should be a number or a field such as tex.edge(.004), not %y `%v`", what, v, v);
    return (RField){0};
}
static bool painted(const RField *f) {
    switch (f->is) {
        case FIELD_RAISED: case FIELD_SUNK: return true;
        case FIELD_OP: for (size_t i = 0; i < f->op.of.n; i++) if (painted(&f->op.of.p[i])) return true; return false;
        case FIELD_STEP: return painted(f->step.of);
        case FIELD_CURVE: return painted(f->curve.of);
        case FIELD_WAVE: return painted(f->wave.of);
        case FIELD_POW: return painted(f->pow.of);
        default: return false;
    }
}
RField call_on_skin(Star *s, Val v, const char *what) {
    RField f = call_field(s, v, what);
    if (!BAD && painted(&f)) star_fail(s, "%s asks for tex.raised or tex.sunk, which are of painted height; on a solid use tex.edge(w) or tex.cavity(w)", what);
    return f;
}
static RField both(Star *s, uint32_t how, RField a, RField b) { RFields of = {0}; ADD(of, a); ADD(of, b); return (RField){.is = FIELD_OP, .op = {how, of}}; }
static RField number(double x) { return (RField){.is = FIELD_NUM, .num = x}; }
static Val op_field(Star *s, uint32_t op, Val a, Val b, bool turned) {
    RField me = *(const RField *)a.host->of; uint32_t how;
    if (op == OP_MINUS) return new_field(s, both(s, FIELD_HOW_MUL, me, number(-1.)));
    if (op == OP_DIV && !turned) {
        double n = num(s, b, "what a field is divided by");
        if (!BAD && n == 0.) STOP("a field divided by zero");
        return new_field(s, both(s, FIELD_HOW_MUL, me, number(1. / n)));
    }
    if (op == OP_ADD) how = FIELD_HOW_ADD; else if (op == OP_MUL) how = FIELD_HOW_MUL; else if (op == OP_SUB && !turned) how = FIELD_HOW_SUB; else return (Val){0};
    RField with = call_field(s, b, "what is added to or multiplied with a field");
    return new_field(s, both(s, how, me, with));
}
static RField *mine(Star *s, Val self) { return NEW(RField, *(const RField *)self.host->of); }
CALL(do_step) {
    UNUSED_;
    double from = num(s, a[0], "step() `a`"), to = num(s, a[1], "step() `b`");
    if (from == to) star_fail(s, "step() goes from one number to another; both are %g", from);
    return new_field(s, (RField){.is = FIELD_STEP, .step = {mine(s, self), from, to}});
}
CALL(do_curve) {
    UNUSED_;
    D2s p = call_points2(s, a[0], "curve()"); bool falls = p.n < 2;
    for (size_t i = 0; i + 1 < p.n; i++) falls |= p.p[i + 1].c[0] < p.p[i].c[0];
    if (falls) star_fail(s, "curve() takes two points or more, (x, y) with x rising");
    return new_field(s, (RField){.is = FIELD_CURVE, .curve = {mine(s, self), p}});
}
CALL(do_wave) { UNUSED_; double p = most(fabs(num(s, a[0], "wave()")), 1e-6); return new_field(s, (RField){.is = FIELD_WAVE, .wave = {mine(s, self), p}}); }
CALL(do_pow) { UNUSED_; double by = num(s, a[0], "pow()"); return new_field(s, (RField){.is = FIELD_POW, .pow = {mine(s, self), by}}); }
CALL(do_invert) { UNUSED_; return new_field(s, both(s, FIELD_HOW_SUB, number(1.), *mine(s, self))); }
CALL(do_clamp) {
    UNUSED_;
    double lo = given(a[0]) ? num(s, a[0], "clamp()") : 0., hi = given(a[1]) ? num(s, a[1], "clamp()") : 1.;
    return new_field(s, both(s, FIELD_HOW_MIN, both(s, FIELD_HOW_MAX, *mine(s, self), number(lo)), number(hi)));
}
static const Param AB[] = {{"a", P_ANY}, {"b", P_ANY}}, POINTS[] = {{"points", P_ANY}}, PERIOD[] = {{"period", P_ANY}}, BY[] = {{"by", P_ANY}}, LOHI[] = {{"lo", P_ANY | P_OPT}, {"hi", P_ANY | P_OPT}};
static const Native ON_FIELD[] = {{"step", do_step, PARAMS(AB), NULL, NULL}, {"curve", do_curve, PARAMS(POINTS), NULL, NULL}, {"wave", do_wave, PARAMS(PERIOD), NULL, NULL}, {"pow", do_pow, PARAMS(BY), NULL, NULL}, {"invert", do_invert, NULL, 0, NULL, NULL}, {"clamp", do_clamp, PARAMS(LOHI), NULL, NULL}};
const HostType call_FIELD = {.name = "field", .methods = ON_FIELD, .n = COUNT(ON_FIELD), .show = show_field, .op = op_field};

RTexture *call_texture(Star *s, const Val *a) { (void)a; call_later(s, "Asset.texture"); return NULL; }
bool call_stuff(Star *s, const Val *a, RStuff *out) { (void)a; (void)out; call_later(s, "material"); return false; }
const Native call_TEXS[] = {{"edge", NULL, NULL, 0, NULL, NULL}};
const size_t call_N_TEXS = 0;
