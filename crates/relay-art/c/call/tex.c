// src/star_tex.rs: fields, layers of paint, ready materials, and what puts them on an asset.
#include "call/charges.h"
#include "call/in.h"
#include "goods/litho.h"

static Mem *mem(Star *s) { return store(s)->m; }
static double above(Star *s, double v, const char *what) { if (!(v > 0.)) star_fail(s, "%s should be above zero, is %g", what, v); return v; }
static const CallHelp *help(Star *s) { return store(s)->help; }

// ---- a field: a number at every place of a surface
static Text show_field(Star *s, Val v) { (void)s; (void)v; return T("tex field"); }
Val call_new_field(Star *s, RField f) { return !call_bearable(s, recipe_way_RField(), &f) ? WRONG_ : star_host(s, &call_FIELD, NEW(RField, f)); }
RField call_field(Star *s, Val v, const char *what) {
    const RField *f = held(v, &call_FIELD);
    if (f) return *f;
    if (numeric(v)) return (RField){.is = FIELD_NUM, .num = num(s, v, what)};
    star_fail(s, "%s should be a number or a field such as tex.edge(.004), not %y `%v`", what, v, v);
    return (RField){0};
}
RField call_share_field(Star *s, Val v, const char *what) {
    const RField f = call_field(s, v, what);
    if (!BAD && f.is == FIELD_NUM && !among(f.num, 0., 1.)) star_fail(s, "%s is from 0 to 1, not %g", what, f.num);
    return f;
}
/// What of a field is only there once a thing is painted, and what to take on a solid; NULL: nothing.
static const char *painted(const RField *f) {
    switch (f->is) {
        case FIELD_RAISED: case FIELD_SUNK: return "tex.raised or tex.sunk, which are of painted height; on a solid use tex.edge(w) or tex.cavity(w)";
        case FIELD_STROKES: return "tex.strokes, which are laid as paint: tex.paint(.., thick=.0004) stands up in its pictures; on a solid use its draw([points], wide=.02, high=.01)";
        case FIELD_JOINT: return "tex.joint, which is near another part, and a solid has none; on a solid use tex.cavity(w)";
        case FIELD_OP: for (size_t i = 0; i < f->op.of.n; i++) { const char *is = painted(&f->op.of.p[i]); if (is) return is; } return NULL;
        case FIELD_STEP: return painted(f->step.of);
        case FIELD_CURVE: return painted(f->curve.of);
        case FIELD_WAVE: return painted(f->wave.of);
        case FIELD_POW: return painted(f->pow.of);
        case FIELD_MARGIN: case FIELD_RUNS: return "tex.margin or tex.runs, which are found on a picture; on a solid use tex.edge(w) or tex.cavity(w)";
        default: return NULL;
    }
}
RField call_on_skin(Star *s, Val v, const char *what) {
    RField f = call_field(s, v, what);
    const char *is = BAD ? NULL : painted(&f);
    if (is) star_fail(s, "%s asks for %s", what, is);
    return f;
}
static bool of_height(const RField *f) {
    switch (f->is) {
        case FIELD_MARGIN: return of_height(f->margin.of);
        case FIELD_RUNS: return f->runs.of && of_height(f->runs.of);
        case FIELD_OP: for (size_t i = 0; i < f->op.of.n; i++) if (of_height(&f->op.of.p[i])) return true; return false;
        case FIELD_STEP: return of_height(f->step.of);
        case FIELD_CURVE: return of_height(f->curve.of);
        case FIELD_WAVE: return of_height(f->wave.of);
        case FIELD_POW: return of_height(f->pow.of);
        default: return f->is == FIELD_RAISED || f->is == FIELD_SUNK;
    }
}
RField call_on_paint(Star *s, Val v, const char *what) {
    const RField f = call_field(s, v, what);
    if (!BAD && of_height(&f)) star_fail(s, "%s asks for tex.raised or tex.sunk, which are known only after it: use the mask or height they come from, tex.cavity(w) or tex.edge(w)", what);
    return f;
}
/// Between what it lies, and how wide the widest thing in it is; false where nobody can say.
static bool spans(const RField *f, double *lo, double *hi, double *wide) {
    double l, h;
    *lo = 0.; *hi = 1.;
    switch (f->is) {
        case FIELD_NUM: *lo = *hi = f->num; return true;
        case FIELD_NOISE: *wide = most(*wide, f->noise.size); return true;
        case FIELD_AO: *wide = most(*wide, f->ao); return true;
        case FIELD_EDGE: *wide = most(*wide, f->edge); return true;
        case FIELD_CAVITY: *wide = most(*wide, f->cavity); return true;
        case FIELD_RIM: *wide = most(*wide, f->rim); return true;
        case FIELD_CREASE: *wide = most(*wide, f->crease); return true;
        case FIELD_STAMP: *wide = most(*wide, most(f->stamp.size.c[0], f->stamp.size.c[1])); return f->stamp.deep == 0.;
        case FIELD_PUNCH: *wide = most(*wide, most(f->punch.of->size.p[0].c[0], f->punch.of->size.p[0].c[1])); return true;
        case FIELD_SEEN: case FIELD_RUNS: case FIELD_STROKES: case FIELD_JOINT: return true;
        case FIELD_STEP: return spans(f->step.of, &l, &h, wide);
        case FIELD_OP: break;
        default: return false;
    }
    for (size_t i = 0; i < f->op.of.n; i++) {
        if (!spans(&f->op.of.p[i], &l, &h, wide)) return false;
        if (!i) { *lo = l; *hi = h; continue; }
        const double a = *lo, b = *hi;
        switch (f->op.how) {
            case FIELD_HOW_ADD: *lo = a + l; *hi = b + h; break;
            case FIELD_HOW_SUB: *lo = a - h; *hi = b - l; break;
            case FIELD_HOW_MUL: *lo = least(least(a * l, a * h), least(b * l, b * h)); *hi = most(most(a * l, a * h), most(b * l, b * h)); break;
            case FIELD_HOW_MIN: *lo = least(a, l); *hi = least(b, h); break;
            default: *lo = most(a, l); *hi = most(b, h);
        }
    }
    return f->op.of.n > 0;
}
void call_in_metres(Star *s, const RField *f, const char *what) {
    double lo, hi, wide = 0.;
    if (BAD || f->is == FIELD_NUM || !spans(f, &lo, &hi, &wide) || hi - lo < 0.999 || wide >= 2.) return;
    star_fail(s, "%s is in metres, and this field goes from %g to %g: times how high it should be at most, such as tex.noise(\"fbm\", .1) * .002", what, lo, hi);
}
static RField both(Star *s, uint32_t how, RField a, RField b) { RFields of = {0}; ADD(of, a); ADD(of, b); return (RField){.is = FIELD_OP, .op = {how, of}}; }
static RField number(double x) { return (RField){.is = FIELD_NUM, .num = x}; }
static Val op_field(Star *s, uint32_t op, Val a, Val b, bool turned) {
    RField me = *(const RField *)a.host->of; uint32_t how;
    if (op == OP_MINUS) return call_new_field(s, both(s, FIELD_HOW_MUL, me, number(-1.)));
    if (op == OP_DIV && !turned) {
        double n = num(s, b, "what a field is divided by");
        if (!BAD && n == 0.) STOP("a field divided by zero");
        return call_new_field(s, both(s, FIELD_HOW_MUL, me, number(1. / n)));
    }
    if (op == OP_ADD) how = FIELD_HOW_ADD; else if (op == OP_MUL) how = FIELD_HOW_MUL; else if (op == OP_SUB) how = FIELD_HOW_SUB; else return (Val){0};
    RField with = call_field(s, b, "what is added to or multiplied with a field");
    if (op == OP_SUB && turned) return call_new_field(s, both(s, how, with, me));
    return call_new_field(s, both(s, how, me, with));
}
static RField *mine(Star *s, Val self) { return NEW(RField, *(const RField *)self.host->of); }
CALL(do_step) {
    UNUSED_;
    double from = num(s, a[0], "step() `a`"), to = num(s, a[1], "step() `b`");
    if (from == to) star_fail(s, "step() goes from one number to another; both are %g", from);
    return call_new_field(s, (RField){.is = FIELD_STEP, .step = {mine(s, self), from, to}});
}
CALL(do_curve) {
    UNUSED_;
    D2s p = call_points2(s, a[0], "curve()"); bool falls = p.n < 2;
    for (size_t i = 0; i + 1 < p.n; i++) falls |= p.p[i + 1].c[0] < p.p[i].c[0];
    if (falls) star_fail(s, "curve() takes two points or more, (x, y) with x rising");
    return call_new_field(s, (RField){.is = FIELD_CURVE, .curve = {mine(s, self), p}});
}
CALL(do_wave) { UNUSED_; double p = most(fabs(num(s, a[0], "wave()")), 1e-6); return call_new_field(s, (RField){.is = FIELD_WAVE, .wave = {mine(s, self), p}}); }
CALL(do_pow) { UNUSED_; double by = num(s, a[0], "pow()"); return call_new_field(s, (RField){.is = FIELD_POW, .pow = {mine(s, self), by}}); }
CALL(do_invert) { UNUSED_; return call_new_field(s, both(s, FIELD_HOW_SUB, number(1.), *mine(s, self))); }
CALL(do_clamp) {
    UNUSED_;
    double lo = given(a[0]) ? num(s, a[0], "clamp() `lo`") : 0., hi = given(a[1]) ? num(s, a[1], "clamp() `hi`") : 1.;
    return call_new_field(s, both(s, FIELD_HOW_MIN, both(s, FIELD_HOW_MAX, *mine(s, self), number(lo)), number(hi)));
}

// ---- fields put together, as the Rust's operators do
static RField *kept(Star *s, RField f) { return NEW(RField, f); }
static RField times(Star *s, RField f, double by) { return both(s, FIELD_HOW_MUL, f, number(by)); }
static RField product(Star *s, RField a, RField b) { return both(s, FIELD_HOW_MUL, a, b); }
static RField plus(Star *s, RField a, RField b) { return both(s, FIELD_HOW_ADD, a, b); }
static RField turned(Star *s, RField f) { return both(s, FIELD_HOW_SUB, number(1.), f); }
static RField stepped(Star *s, RField f, double from, double to) { return (RField){.is = FIELD_STEP, .step = {kept(s, f), from, to}}; }
static RField noise(uint32_t kind, double size, uint32_t seed) { return (RField){.is = FIELD_NOISE, .noise = {.kind = kind, .size = size, .stretch = {{1., 1., 1.}}, .octaves = 5, .rough = 0.5, .seed = seed, .share = 0.5}}; }

static RField changed(Star *s, const RField *f, RField (*change)(Star *s, const RField *f, const void *by), const void *by);
static RField *changed_at(Star *s, const RField *f, RField (*change)(Star *s, const RField *f, const void *by), const void *by) { return f ? NEW(RField, changed(s, f, change, by)) : NULL; }
static RField changed(Star *s, const RField *f, RField (*change)(Star *s, const RField *f, const void *by), const void *by) {
    RField o = *f;
    switch (f->is) {
        case FIELD_OP: o.op.of = (RFields){0}; for (size_t i = 0; i < f->op.of.n; i++) ADD(o.op.of, changed(s, &f->op.of.p[i], change, by)); return o;
        case FIELD_STEP: o.step.of = changed_at(s, f->step.of, change, by); return o;
        case FIELD_CURVE: o.curve.of = changed_at(s, f->curve.of, change, by); return o;
        case FIELD_WAVE: o.wave.of = changed_at(s, f->wave.of, change, by); return o;
        case FIELD_POW: o.pow.of = changed_at(s, f->pow.of, change, by); return o;
        case FIELD_MARGIN: o.margin.of = changed_at(s, f->margin.of, change, by); return o;
        case FIELD_RUNS: o.runs.of = changed_at(s, f->runs.of, change, by); return o;
        default: return change(s, f, by);
    }
}
RLayers call_layers_with(Star *s, const RLayers *l, RField (*change)(Star *s, const RField *f, const void *by), const void *by) {
    RLayers o = {0};
    for (size_t i = 0; i < l->n; i++) {
        RLayer x = l->p[i]; RPaint **paint[] = {&x.color, &x.glow};
        x.rough = changed_at(s, x.rough, change, by); x.metal = changed_at(s, x.metal, change, by); x.height = changed_at(s, x.height, change, by); x.mask = changed_at(s, x.mask, change, by); x.alpha = changed_at(s, x.alpha, change, by); x.clear = changed_at(s, x.clear, change, by);
        for (int k = 0; k < 2; k++) {
            RPaint *p = *paint[k];
            if (!p || p->is != PAINT_RAMP) continue;
            RPaint *own = NEW(RPaint, *p);
            own->ramp.a = changed(s, &p->ramp.a, change, by);
            *paint[k] = own;
        }
        if (x.lean) { x.lean = NEW(RField3, *x.lean); for (int k = 0; k < 3; k++) x.lean->c[k] = changed(s, &x.lean->c[k], change, by); }
        ADD(o, x);
    }
    return o;
}
static const Param AB[] = {{"a", P_ANY}, {"b", P_ANY}}, POINTS[] = {{"points", P_ANY}}, PERIOD[] = {{"period", P_ANY}}, BY[] = {{"by", P_ANY}}, LOHI[] = {{"lo", P_ANY | P_OPT}, {"hi", P_ANY | P_OPT}};
static const Native ON_FIELD[] = {{"step", do_step, PARAMS(AB), NULL, NULL}, {"curve", do_curve, PARAMS(POINTS), NULL, NULL}, {"wave", do_wave, PARAMS(PERIOD), NULL, NULL}, {"pow", do_pow, PARAMS(BY), NULL, NULL}, {"invert", do_invert, NULL, 0, NULL, NULL}, {"clamp", do_clamp, PARAMS(LOHI), NULL, NULL}};
const HostType call_FIELD = {.name = "field", .methods = ON_FIELD, .n = COUNT(ON_FIELD), .show = show_field, .op = op_field, .alone = true};


// ---- paint
static Text show_ramp(Star *s, Val v) { (void)s; (void)v; return T("tex.ramp"); }
static Text show_layer(Star *s, Val v) { (void)s; (void)v; return T("tex.layer"); }
static Text show_mat(Star *s, Val v) { (void)s; (void)v; return T("tex material"); }
static const HostType RAMP = {.name = "ramp", .show = show_ramp, .alone = true}, LAYER = {.name = "layer", .show = show_layer, .alone = true};
static const HostType MATERIAL;
Val call_new_paint(Star *s, RPaint p) { return BAD ? WRONG_ : star_host(s, &RAMP, NEW(RPaint, p)); }
const RPaint *call_paint_held(Val v) { return held(v, &RAMP); }
Val call_new_layers(Star *s, RLayers l) { return BAD ? WRONG_ : star_host(s, &LAYER, NEW(RLayers, l)); }
Val call_mat(Star *s, RLayers l) { return BAD ? WRONG_ : star_host(s, &MATERIAL, NEW(RLayers, l)); }
static void extend(Star *s, RLayers *to, const RLayers *l) { for (size_t i = 0; i < l->n; i++) ADD(*to, l->p[i]); }
static bool in(const CallNames *of, Text name) { for (size_t i = 0; i < of->n; i++) if (recipe_is(name, of->of[i])) return true; return false; }

const CallLook call_LOOK = {.wear = 0.4, .dirt = 0.4, .age = 0.4, .scale = 1., .seed = 1, .weave = {"plain", 5}, .under = {"steel", 5}};
/// "cobble", "Oak" and "wood " are cobbles, oak and wood: a ready material by its name but for capitals and an s; else as it was said.
static Text meant(Star *s, Text name) {
    if (in(&call_PAINTS, name)) return name;
    Text t = star_lower(s, name);
    while (t.n && t.p[t.n - 1] == ' ') t.n--;
    for (size_t i = 0; i < call_PAINTS.n; i++) {
        const Text is = recipe_words(call_PAINTS.of[i]); const size_t both = t.n < is.n ? t.n : is.n;
        if (both > 2 && !memcmp(t.p, is.p, both) && (t.n == is.n || (t.n == is.n + 1 && t.p[is.n] == 's') || (is.n == t.n + 1 && is.p[t.n] == 's'))) return is;
    }
    return name;
}
static RLayers ready(Star *s, Text name, const CallLook *look) {
    RLayers o = {0};
    if (BAD) return o;
    name = meant(s, name);
    if (!help(s)->paint) { call_later(s, "a ready material"); return o; }
    if (help(s)->paint(s, name, look, &o) || BAD) return o;
    const char *near = star_nearest(s, name, call_PAINTS.of, call_PAINTS.n); const CallNames *of = NULL;
    for (size_t i = 0; i < call_N_SORTS && !of; i++) if (in(&call_SORTS[i], name)) of = &call_SORTS[i];
    if (of) star_fail(s, "%q is a kind of %s: tex.like(%q, kind=%q)", name, of->name, recipe_words(of->name), name);
    else if (recipe_is(name, "fur")) star_fail(s, "\"fur\" is hair, not a picture: tex.body(f) paints a beast's Fur with the rest of it, and f.groom(\"fur\", color, on=\"<its material>\") grows it on anything else");
    else if (near) star_fail(s, "no ready material %q; did you mean %q?", name, recipe_words(near));
    else star_fail(s, "no ready material %q; there are %t", name, call_listed(s, call_PAINTS.of, call_PAINTS.n));
    return o;
}
RLayers call_ready(Star *s, Text name, const CallLook *look) { return ready(s, name, look); }
bool call_layers_named(Star *s, Text name) { (void)s; return in(&call_PAINTS, name); }
D3 call_color_of(const char *hex) { D3 c = {0}; call_hex(recipe_words(hex), &c); return c; }
static void layers_into(Star *s, Val v, const char *what, RLayers *to, int deep) {
    const RLayers *l = held(v, &LAYER);
    if (!l) l = held(v, &MATERIAL);
    if (l) { extend(s, to, l); return; }
    if (is_text(v)) { RLayers r = ready(s, said(v), &call_LOOK); extend(s, to, &r); return; }
    if (v.kind != V_LIST && v.kind != V_TUPLE) { star_fail(s, "%s should be a layer, a material or a list of them, not %y `%v`", what, v, v); return; }
    const Val *p; size_t n = 0;
    if (deep > 200) { star_fail(s, "%s is a list in a list in a list", what); return; }
    if (star_a_list(s, v, what, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) layers_into(s, p[i], what, to, deep + 1);
}
RLayers call_layers(Star *s, Val v, const char *what) { RLayers o = {0}; layers_into(s, v, what, &o, 0); return o; }
CALL(mat_add) {
    UNUSED_;
    RLayers l = {0}; const Val *p; size_t n = 0;
    extend(s, &l, self.host->of);
    if (star_items(s, a[0], &p, &n)) for (size_t i = 0; i < n && !BAD; i++) layers_into(s, p[i], "add()", &l, 0);
    return call_mat(s, l);
}
static const Param MORE[] = {{"more", P_REST}};
static const Native ON_MAT[] = {{"add", mat_add, PARAMS(MORE), NULL, NULL}, TAKES("where", call_where)};
static const HostType MATERIAL = {.name = "material", .methods = ON_MAT, .n = COUNT(ON_MAT), .show = show_mat, .alone = true};

static double light(double x) { return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4); }
bool call_hex(Text t, D3 *out) {
    if (!t.n || t.p[0] != '#') return false;
    size_t i = 1, n = t.n - 1; uint64_t x = 0;
    if (i < t.n && t.p[i] == '+') i++;
    if (i == t.n) return false;
    for (; i < t.n; i++) {
        char c = t.p[i]; uint32_t d = c >= '0' && c <= '9' ? (uint32_t)(c - '0') : c >= 'a' && c <= 'f' ? (uint32_t)(c - 'a') + 10 : c >= 'A' && c <= 'F' ? (uint32_t)(c - 'A') + 10 : 16;
        if (d == 16 || (x = x << 4 | d) > UINT32_MAX) return false;
    }
    uint32_t rgb[3];
    if (n == 6) for (int k = 0; k < 3; k++) rgb[k] = (uint32_t)(x >> (16 - 8 * k)) & (k ? 255u : UINT32_MAX);
    else if (n == 3) for (int k = 0; k < 3; k++) rgb[k] = ((uint32_t)(x >> (8 - 4 * k)) & (k ? 15u : UINT32_MAX)) * 17;
    else return false;
    for (int k = 0; k < 3; k++) out->c[k] = light(rgb[k] / 255.);
    return true;
}
static D3 hex_of(const char *t) { D3 o = {0}; call_hex(recipe_words(t), &o); return o; }
D3 call_color(Star *s, Val v, const char *what) {
    D3 c = {0};
    if (BAD) return c;
    if (is_text(v)) {
        if (call_hex(said(v), &c)) return c;
        Text low = star_lower(s, said(v));
        for (size_t i = 0; i < call_N_COLORS; i++) if (recipe_is(low, call_COLORS[i][0])) { call_hex(recipe_words(call_COLORS[i][1]), &c); return c; }
        static const char *const MORE[][2] = {{"crimson", "#a01020"}, {"scarlet", "#d8281e"}, {"maroon", "#5e1420"}, {"burgundy", "#5e1420"}, {"rust", "#8a4522"}, {"gold", "#d4a637"}, {"golden", "#d4a637"}, {"silver", "#c0c2c6"}, {"bronze", "#8c6a3a"}, {"copper", "#b06a40"}, {"tan", "#c8a878"}, {"khaki", "#a89a6a"}, {"sand", "#d0b98c"},
            {"olive", "#5d6b3f"}, {"lime", "#8cc63a"}, {"mint", "#a4dcb8"}, {"emerald", "#1f8a56"}, {"navy", "#1c2a4e"}, {"azure", "#3a8ce0"}, {"sky", "#8cc0e8"}, {"turquoise", "#38b8a8"}, {"indigo", "#38307e"}, {"lavender", "#b4a4dc"}, {"magenta", "#c8288c"}, {"rose", "#d86a80"}, {"salmon", "#e88a72"}, {"coral", "#ec6a50"}, {"peach", "#f2b48c"},
            {"ivory", "#f2ecd8"}, {"charcoal", "#303236"}, {"dark", "#2a2a2e"}, {"pale", "#e6d0bc"}, {"amber", "#e8a020"}, {"chocolate", "#4a2c1c"}, {"wood", "#8a6b4f"}, {"skin", "#c98f6d"}, {"flesh", "#c98f6d"}, {"blood", "#6a0f12"}};
        for (size_t i = 0; i < COUNT(MORE); i++) if (recipe_is(low, MORE[i][0])) { star_fail(s, "%s should be a colour such as \"#8a6b4f\" or a word, not %q; did you mean \"%s\"?", what, said(v), MORE[i][1]); return c; }
        Bytes all = {0};
        for (size_t i = 0; i < call_N_COLORS; i++) { if (i) bytes_put(mem(s), &all, " ", 1); bytes_put(mem(s), &all, call_COLORS[i][0], strlen(call_COLORS[i][0])); }
        star_fail(s, "%s should be a colour such as \"#8a6b4f\" or one of the words %t, not %q", what, (Text){(const char *)all.p, all.n}, said(v));
        return c;
    }
    bool glow = strstr(what, "glow") != NULL;
    if (glow && ((v.kind == V_INT && numeric(v)) || v.kind == V_NUM)) { star_fail(s, "%s is the colour it shines in, such as \"#ffcc88\", not %v. How strongly it does is said once for the material: material(\"Lamp\", glow=\"#ffcc88\", power=3)", what, v); return c; }
#define SHAPE "%s is a colour: \"#8a6b4f\", three numbers from 0 to 1, or tex.ramp(field, [(0, \"#3a2a1e\"), (1, \"#c9a26b\")]) for one that goes with a field"
    if (held(v, &call_FIELD)) star_fail(s, SHAPE ". Where a layer lies is its mask: tex.layer(%s=\"#ff7a1a\", mask=<that field>)", what, glow ? "glow" : "color");
    else if (!call_tried(s, v, c.c, 3)) star_fail(s, SHAPE ", not `%v`", what, v);
    else if ((c.c[0] > 1. || c.c[1] > 1. || c.c[2] > 1.) && among(c.c[0], 0., 255.) && among(c.c[1], 0., 255.) && among(c.c[2], 0., 255.))
        star_fail(s, "%s should be \"#8a6b4f\" or three numbers from 0 to 1, not `%v`; did you mean \"%s\"?", what, v, call_say(s, "#%02x%02x%02x", (unsigned)c.c[0], (unsigned)c.c[1], (unsigned)c.c[2]));
    else if (!among(c.c[0], 0., 1.) || !among(c.c[1], 0., 1.) || !among(c.c[2], 0., 1.)) star_fail(s, "%s should be \"#8a6b4f\" or three numbers from 0 to 1, not `%v`", what, v);
#undef SHAPE
    return d3(light(c.c[0]), light(c.c[1]), light(c.c[2]));
}
static RD3Opt color_of(Bound *b, const char *n) { return has(b, n) ? (RD3Opt){true, call_color(b->s, got(b, n), call_what(b, n))} : (RD3Opt){0}; }
static RPaint *one(Star *s, D3 c) { return NEW(RPaint, (RPaint){.is = PAINT_ONE, .one = c}); }
static RPaint *ramp(Star *s, RField f, const D3 *c, size_t n) { D3s l = {0}; for (size_t i = 0; i < n; i++) ADD(l, c[i]); return NEW(RPaint, (RPaint){.is = PAINT_RAMP, .ramp = {f, l}}); }
static RPaint *glow_of(Bound *b) { Star *s = b->s; return has(b, "glow") ? one(s, call_color(s, got(b, "glow"), call_what(b, "glow"))) : NULL; }
static RPaint *paint_of(Bound *b, const char *n) {
    Star *s = b->s; Val v = got(b, n); const RPaint *r = held(v, &RAMP);
    return !given(v) ? NULL : r ? NEW(RPaint, *r) : one(s, call_color(s, v, call_what(b, n)));
}

/// The number a fine tile has; -1 where there is none so called.
static int grain_number(Text name) {
    if (recipe_is(name, "none")) return 0;
    for (size_t i = 0; i < call_GRAINS.n; i++) if (recipe_is(name, call_GRAINS.of[i])) return (int)i + 1;
    return -1;
}
/// tex/words.rs `tile`: that, or the fine tile on what is painted so.
static int tile_number(Star *s, Text name) {
    int n = grain_number(name); RLayers l = {0};
    if (n >= 0) return n;
    if (!help(s)->paint) { call_later(s, "a ready material"); return -1; }
    if (!help(s)->paint(s, name, &call_LOOK, &l)) return -1;
    for (size_t i = 0; i < l.n; i++) if (l.p[i].grain.is) return l.p[i].grain.v.a;
    return 0;
}
/// `n`, which is one of `all`, or told.
static Text known(Star *s, Text n, const char *what, const CallNames *all) {
    if (BAD || in(all, n)) return n;
    const char *near = star_nearest(s, n, all->of, all->n);
    if (near) star_fail(s, "%s has no %q; did you mean %q?", what, n, recipe_words(near)); else star_fail(s, "%s is one of %t, not %q", what, call_listed(s, all->of, all->n), n);
    return n;
}
static RU8RealOpt grain_of(Star *s, Val v) {
    const Val *p; size_t n = 0; Val name = v; double large = 1.;
    if (!is_text(v)) { if (!star_a_list(s, v, "layer() `grain`", &p, &n)) return (RU8RealOpt){0}; if (n == 2) { name = p[0]; large = num(s, p[1], "layer() `grain` size"); } }
    if (!is_text(name)) star_fail(s, "layer() `grain` is the name of a fine tile, \"none\", or (name, times its size), not %y", v);
    if (!among(large, 0.25, 4.)) star_fail(s, "layer() `grain` size is .25 to 4 times its own, not %g", large);
    if (BAD) return (RU8RealOpt){0};
    int k = tile_number(s, star_lower(s, said(name)));
    if (k < 0) k = grain_number(known(s, said(name), "layer() `grain`", &call_GRAINS));
    return (RU8RealOpt){true, {(uint8_t)(k < 0 ? 0 : k), large}};
}

// ---- tex.*: patterns
static const struct { const char *name; uint32_t is; } KINDS[] = {
    {"smooth", PATTERN_KIND_SMOOTH}, {"fbm", PATTERN_KIND_FBM}, {"ridge", PATTERN_KIND_RIDGE}, {"cells", PATTERN_KIND_CELLS}, {"cracks", PATTERN_KIND_CRACKS}, {"spots", PATTERN_KIND_SPOTS}, {"fibres", PATTERN_KIND_FIBRES}, {"wood", PATTERN_KIND_WOOD},
    {"scratches", PATTERN_KIND_SCRATCHES}, {"weave", PATTERN_KIND_WEAVE}, {"warp", PATTERN_KIND_WARP}, {"knit", PATTERN_KIND_KNIT}, {"bricks", PATTERN_KIND_BRICKS}, {"brick", PATTERN_KIND_BRICK}, {"leaves", PATTERN_KIND_LEAVES}, {"leaf", PATTERN_KIND_LEAF},
    {"grain", PATTERN_KIND_FIBRES}, {"grit", PATTERN_KIND_GRIT}, {"crystals", PATTERN_KIND_CRYSTALS}, {"facets", PATTERN_KIND_FACETS}, {"rings", PATTERN_KIND_RINGS}, {"knots", PATTERN_KIND_KNOTS}, {"end", PATTERN_KIND_END}, {"veins", PATTERN_KIND_VEINS},
    {"strokes", PATTERN_KIND_STROKES}, {"plates", PATTERN_KIND_PLATES}, {"fractures", PATTERN_KIND_FRACTURES}, {"pits", PATTERN_KIND_PITS}};
/// Which way a pattern runs, by a word or a direction. False: told.
static bool runs_along(Star *s, Val v, RPattern *o) {
    static const char *const WAYS[] = {"down", "along", "round", "grain", "x", "y", "z"};
    if (!is_text(v)) {
        const D3 w = vec3(s, v, "noise() `along`");
        if (!BAD && dlen(w) < 1e-9) star_fail(s, "noise() `along` as a direction is three numbers that are not all 0");
        o->laid = LIE_WAY; o->way = (RD3Opt){true, w};
        return !BAD;
    }
    const Text t = star_lower(s, said(v));
    if (recipe_is(t, "along")) o->laid = LIE_LONG;
    else if (recipe_is(t, "round") || recipe_is(t, "around")) o->laid = LIE_ROUND;
    else if (recipe_is(t, "grain")) o->laid = LIE_PIECE;
    else if (recipe_is(t, "down") || recipe_is(t, "up") || recipe_is(t, "z")) { o->laid = LIE_WAY; o->way = (RD3Opt){true, d3(0., 0., 1.)}; }
    else if (recipe_is(t, "x") || recipe_is(t, "y")) { o->laid = LIE_WAY; o->way = (RD3Opt){true, recipe_is(t, "x") ? d3(1., 0., 0.) : d3(0., 1., 0.)}; }
    else star_fail(s, "noise() `along` is one of %t (down the model, along each part, round it, by the grain of its piece) or a direction (x, y, z), not %q", call_listed(s, WAYS, COUNT(WAYS)), t);
    return !BAD;
}
/// Those that fill the room, and so can run any way: tex/pattern.c `pattern_led`.
static bool runs_any_way(uint32_t is) {
    switch (is) {
        case PATTERN_KIND_SMOOTH: case PATTERN_KIND_FBM: case PATTERN_KIND_RIDGE: case PATTERN_KIND_CELLS: case PATTERN_KIND_CRACKS: case PATTERN_KIND_SPOTS: case PATTERN_KIND_FIBRES: case PATTERN_KIND_GRIT:
        case PATTERN_KIND_CRYSTALS: case PATTERN_KIND_FACETS: case PATTERN_KIND_VEINS: case PATTERN_KIND_STROKES:
        case PATTERN_KIND_PLATES: case PATTERN_KIND_FRACTURES: case PATTERN_KIND_PITS: return true;
        default: return false;
    }
}
CALL(tex_noise) {
    UNUSED_;
    OPTIONS(b, "noise", 2, "kind", "size", "stretch", "octaves", "seed", "share", "wide", "shift", "rough", "warp", "along");
    Text name = text(&b, "kind", ""); size_t k = 0;
    while (k < COUNT(KINDS) && !recipe_is(name, KINDS[k].name)) k++;
    if (BAD) return WRONG_;
    if (k == COUNT(KINDS)) {
        const char *all[COUNT(KINDS)], *near;
        for (size_t i = 0; i < COUNT(KINDS); i++) all[i] = KINDS[i].name;
        if ((near = star_nearest(s, name, all, COUNT(all)))) STOP("no noise %q; did you mean %q?", name, recipe_words(near));
        STOP("no noise %q; there are %t", name, call_listed(s, all, COUNT(all)));
    }
    uint32_t is = KINDS[k].is; RPattern o = {.kind = is, .laid = LIE_MODEL};
    o.size = above(s, real(&b, "size", 1.), "noise() `size`");
    double usual = is == PATTERN_KIND_FIBRES ? 20. : is == PATTERN_KIND_BRICKS || is == PATTERN_KIND_BRICK ? 3. : 1.; Val v = got(&b, "stretch");
    o.stretch = !given(v) ? d3(usual, 1., 1.) : numeric(v) ? d3(num(s, v, "stretch"), 1., 1.) : vec3(s, v, "noise() `stretch`");
    if (has(&b, "along")) {
        if (!runs_any_way(is)) STOP("noise() `along` is for what fills the room (smooth, fbm, ridge, cells, cracks, spots, grit, veins, strokes, fibres ..); %q lies flat on each piece or grows with its part", name);
        if (!runs_along(s, got(&b, "along"), &o)) return WRONG_;
        if (!given(v) && is != PATTERN_KIND_FIBRES) o.stretch.c[0] = 6.;
        if (o.laid == LIE_PIECE && is == PATTERN_KIND_FIBRES) o.laid = LIE_MODEL;       // they run so by themselves
    } else if (given(v) && numeric(v) && o.stretch.c[0] != 1. && runs_any_way(is) && is != PATTERN_KIND_FIBRES)
        ADD(store(s)->recipe.warnings, (RWarning){here(s), recipe_words(call_say(s, "noise() stretch=%g with no `along` runs along the model's x (a tile's u), whatever it is on", o.stretch.c[0])),
            recipe_words("along=\"down\", \"along\" (each part), \"round\" (it) or a direction; along=\"x\" if that is meant")});
    if (o.stretch.c[0] <= 0. || o.stretch.c[1] <= 0. || o.stretch.c[2] <= 0.) star_fail(s, "noise() `stretch` should be above zero");
    bool over = is == PATTERN_KIND_WEAVE || is == PATTERN_KIND_WARP;
    o.rough = real(&b, "rough", 0.5); o.warp = real(&b, "warp", 0.);
    if (!among(o.rough, 0.1, 0.95)) star_fail(s, "noise() `rough` is how strong each finer layer is beside the one before: .5 cloud, .75 stone; not %g", o.rough);
    if (!among(o.warp, 0., 4.)) star_fail(s, "noise() `warp` is from 0 to 4 sizes, .3 to .8 for most stuffs, not %g", o.warp);
    // Rougher or warped, it goes down to what a pixel can show.
    bool fine = has(&b, "rough") || o.warp > 0.; uint32_t top = fine ? 12 : 10;
    o.octaves = count(&b, "octaves", over ? 1 : fine ? 0 : 5, !fine);
    if (o.octaves > top) o.octaves = top;
    o.seed = count(&b, "seed", 1, 0); o.share = real_from(&b, "share", 0.5, 0., 1.);
    o.wide = real_above(&b, "wide", is == PATTERN_KIND_RINGS || is == PATTERN_KIND_KNOTS ? 0.4 : o.size * 0.02, 1e-6); o.shift = real(&b, "shift", 0.5);
    return call_new_field(s, (RField){.is = FIELD_NOISE, .noise = o});
}
/// A field of one number of metres.
typedef struct { uint32_t is; const char *call, *what; double usual; } Reach;
CALL(tex_reach) {
    (void)self;
    const Reach *r = of->more; double x = given(a[0]) ? num(s, a[0], r->call) : r->usual; RField o = {.is = r->is};
    x = above(s, x, r->what);
    memcpy(&o.num, &x, sizeof x);                   // each of them is one number, at the same place
    return call_new_field(s, o);
}
_Static_assert(offsetof(RField, ao) == offsetof(RField, num) && offsetof(RField, edge) == offsetof(RField, num) && offsetof(RField, rim) == offsetof(RField, num) && offsetof(RField, crease) == offsetof(RField, num)
    && offsetof(RField, cavity) == offsetof(RField, num) && offsetof(RField, thin) == offsetof(RField, num) && offsetof(RField, proud) == offsetof(RField, num), "one number each");
/// How far something stands out of a skin or lies in it: over half a metre is no such thing any more.
static double off_skin(Star *s, Val v, const char *call, const char *what) {
    const double by = above(s, num(s, v, call), what);
    if (!BAD && by > 0.5) star_fail(s, "%s is how far, in metres, and %g is more than anything stands out of a skin or lies in it, over 0.5: %g cm is %g, %g mm is %g", what, by, by, call_plain(by / 100.), by, call_plain(by / 1000.));
    return by;
}
CALL(tex_raised) { UNUSED_; double w = above(s, num(s, a[0], "raised() `wide`"), "raised() `wide`"), by = off_skin(s, a[1], "raised()", "raised() `by`"); return call_new_field(s, (RField){.is = FIELD_RAISED, .raised = {w, by}}); }
CALL(tex_sunk) { UNUSED_; double w = above(s, num(s, a[0], "sunk() `wide`"), "sunk() `wide`"), by = off_skin(s, a[1], "sunk()", "sunk() `by`"); return call_new_field(s, (RField){.is = FIELD_SUNK, .sunk = {w, by}}); }
CALL(tex_axis) {
    UNUSED_;
    OPTIONS(b, "axis", 1, "name", "at", "rot");
    const Text t = text(&b, "name", "");
    const char c = t.n == 1 ? t.p[0] : 0;
    const bool there = has(&b, "at") || has(&b, "rot");
    const D3 at = three(&b, "at", d3(0., 0., 0.)), rot = three(&b, "rot", d3(0., 0., 0.));
    if (BAD) return WRONG_;
    const int k = c >= 'x' && c <= 'z' ? c - 'x' : recipe_is(t, "r") ? 3 : recipe_is(t, "angle") ? 4 : -1;
    if (there ? k >= 0 : k > 2) return call_new_field(s, (RField){.is = FIELD_THERE, .there = {at, rot, (uint8_t)k}});
    if (k >= 0) return call_new_field(s, (RField){.is = FIELD_AXIS, .axis = (uint8_t)k});
    if ((c == 'u' || c == 'v') && !there) return call_new_field(s, (RField){.is = FIELD_FLAT, .flat = (uint8_t)(c - 'u')});
    STOP(there && (c == 'u' || c == 'v') ? "axis(%q) is of the picture, and has no at= or rot=" : "axis() is \"x\", \"y\", \"z\", \"r\" metres off z, \"angle\" degrees round z, \"u\" or \"v\", not %q", t);
}
CALL(tex_facing) { UNUSED_; D3 w = vec3(s, a[0], "facing()"); return call_new_field(s, (RField){.is = FIELD_FACING, .facing = w}); }
CALL(tex_toward) { UNUSED_; D3 p = vec3(s, a[0], "toward() `a`"), q = vec3(s, a[1], "toward() `b`"); return call_new_field(s, (RField){.is = FIELD_TOWARD, .toward = {p, q}}); }
CALL(tex_ball) {
    UNUSED_;
    double x = numeric(a[1]) ? num(s, a[1], "r") : 0.; D3 r = numeric(a[1]) ? d3(x, x, x) : vec3(s, a[1], "ball() `r`");
    if (r.c[0] <= 0. || r.c[1] <= 0. || r.c[2] <= 0.) star_fail(s, "ball() `r` should be above zero");
    D3 at = vec3(s, a[0], "ball() `at`");
    return call_new_field(s, (RField){.is = FIELD_BALL, .ball = {at, r}});
}
CALL(tex_room) { UNUSED_; D3 p = vec3(s, a[0], "room() `a`"), q = vec3(s, a[1], "room() `b`"); return call_new_field(s, (RField){.is = FIELD_ROOM, .room = {p, q}}); }

// ---- lines on a surface
static bool a_point(Star *s, Val v, const Val **p, size_t *n) {
    if (BAD) return false;
    if (star_a_list(s, v, "", p, n)) return *n && numeric((*p)[0]);
    star_forgive(s);
    return false;
}
static void lines_into(Star *s, Val v, const char *what, uint32_t deep, RLines *to, const CallLens *seen) {
    const Val *p, *q; size_t n = 0, k;
    if (BAD || !star_a_list(s, v, what, &p, &n)) return;
    if (n && a_point(s, p[0], &q, &k)) {
        RLineOns l = {0};
        if (n < 2) star_fail(s, "%s should be two points or more", what);
        for (size_t i = 0; i < n && !BAD; i++) {
            RLineOn o = {.is = LINE_ON_NEAR}; double x[6] = {0.};
            if (seen && seen->is) {
                if (!a_point(s, p[i], &q, &k) || k != 2) { star_fail(s, "%s: with seen= a point is (x, y), a pixel of the photograph, not `%v`", what, p[i]); return; }
                o = call_through(seen, vec2(s, p[i], what));
            } else if (a_point(s, p[i], &q, &k) && k == 6) { star_a_vec(s, p[i], what, x, 6); o = (RLineOn){.is = LINE_ON_OUT, .out = {d3(x[0], x[1], x[2]), d3(x[3], x[4], x[5])}}; }
            else o.near = vec3(s, p[i], what);
            ADD(l, o);
        }
        bool goes = n < 2;
        for (size_t i = 1; i < l.n && !goes; i++) goes = l.p[i].is != LINE_ON_NEAR || l.p[0].is != LINE_ON_NEAR || dlen(dsub(l.p[i].near, l.p[0].near)) > 0.;
        if (!BAD && !goes) star_fail(s, "%s goes nowhere: its %i points are all in one place, `%v`", what, (int64_t)n, p[0]);
        ADD(to->a, l);
        return;
    }
    if (deep > 6) { star_fail(s, "%s is a line or a list of lines", what); return; }
    for (size_t i = 0; i < n; i++) lines_into(s, p[i], what, deep + 1, to, seen);
}
/// A line, or a list of lines, however deep. A point is (x, y, z) near the surface, or six numbers: a place inside, and the way to look out of it.
RLines call_lines_seen(Star *s, Val v, const char *what, const CallLens *l) {
    RLines o = {0};
    lines_into(s, v, what, 0, &o, l);
    if (!BAD && !o.a.n) star_fail(s, "%s should be two points or more", what);
    if (l && l->both) for (size_t i = 0, n = o.a.n; i < n; i++) { RLineOns m = {0}; for (size_t k = 0; k < o.a.p[i].n; k++) ADD(m, call_mirrored(o.a.p[i].p[k], l->both)); ADD(o.a, m); }
    return o;
}
RLines call_lines(Star *s, Val v, const char *what) { return call_lines_seen(s, v, what, NULL); }
/// The line of a call that takes seen= and both= too.
static RLines points_of(Bound *b, const char *n) { const CallLens l = call_lens(b); return call_lines_seen(b->s, got(b, n), call_what(b, n), &l); }
static RField line_at(RLines points, uint32_t is) { return (RField){.is = FIELD_LINE, .line = {points, is}}; }
CALL(tex_line) {
    UNUSED_;
    OPTIONS(b, "line", 1, "points", "what", "seen", "both");
    Text t = text(&b, "what", "off"); uint32_t is = recipe_is(t, "side") ? LINE_IS_SIDE : recipe_is(t, "along") ? LINE_IS_ALONG : LINE_IS_OFF;
    if (is == LINE_IS_OFF && !recipe_is(t, "off")) star_fail(s, "line() `what` is \"off\", \"side\" or \"along\", not %q", t);
    return call_new_field(s, line_at(points_of(&b, "points"), is));
}
CALL(tex_stitch) {
    UNUSED_;
    OPTIONS(b, "stitch", 1, "points", "off", "long", "gap", "wide", "seen", "both");
    RFieldStitch o = {.points = points_of(&b, "points")};
    o.off = real(&b, "off", 0.); o.long_ = above(s, real(&b, "long", 0.0045), "stitch() `long`"); o.gap = real_above(&b, "gap", 0.0016, 0.); o.wide = above(s, real(&b, "wide", 0.0011), "stitch() `wide`");
    return call_new_field(s, (RField){.is = FIELD_STITCH, .stitch = o});
}
/// A seam with no thread in it: one edge laid over the other and glued or melted, or a tape over both.
static Val joined(Bound *b, bool tape) {
    Star *s = b->s;
    static const char *const SEWN_ONLY[] = {"thread", "rows", "deep", "wide", "long", "gap", "pucker"};
    for (size_t i = 0; i < COUNT(SEWN_ONLY); i++) if (has(b, SEWN_ONLY[i])) { star_fail(s, "seam() `%s` is for a sewn seam: a glued or taped one has `lap`, how wide it is, `thick` and `color`", SEWN_ONLY[i]); return WRONG_; }
    RLines points = points_of(b, "points");
    const double lap = above(s, real(b, "lap", tape ? 0.016 : 0.008), "seam() `lap`"), thick = above(s, real(b, "thick", tape ? 0.0002 : 0.0004), "seam() `thick`"), half = lap / 2.;
    RD3Opt own = {0};
    if (has(b, "color")) own = (RD3Opt){true, call_color(s, got(b, "color"), "seam() `color`")};
    if (BAD) return WRONG_;
    RField off = line_at(points, LINE_IS_OFF), on = stepped(s, off, half + 0.0003, half - 0.0002);
    D2s p = {0};
    ADD(p, (D2){{half, 0.}}); ADD(p, (D2){{half + 0.0005, 1.}}); ADD(p, (D2){{half + 0.0016, 0.}});
    RLayers o = {0};
    ADD(o, (RLayer){.color = own.is ? one(s, own.v) : NULL, .height = kept(s, times(s, on, thick)), .mask = own.is ? kept(s, on) : NULL});
    // Dirt and glue lie along its edge.
    ADD(o, (RLayer){.color = one(s, d3(0.72, 0.71, 0.70)), .mask = kept(s, times(s, (RField){.is = FIELD_CURVE, .curve = {kept(s, off), p}}, 0.6)), .multiply = true});
    return call_new_layers(s, o);
}
CALL(tex_seam) {
    UNUSED_;
    OPTIONS(b, "seam", 1, "points", "thread", "rows", "deep", "wide", "long", "gap", "thick", "pucker", "seen", "both", "how", "lap", "color");
    static const char *const HOW[] = {"sewn", "glued", "taped"};
    Text how = has(&b, "how") ? call_one_of(&b, "how", "sewn", HOW, COUNT(HOW)) : T("sewn");
    if (BAD) return WRONG_;
    if (!recipe_is(how, "sewn")) return joined(&b, recipe_is(how, "taped"));
    if (has(&b, "lap") || has(&b, "color")) STOP("seam() `lap` and `color` are for how=\"glued\" or \"taped\": a sewn one has `thread` and `rows`");
    RLines points = points_of(&b, "points"); D3 thread = has(&b, "thread") ? call_color(s, got(&b, "thread"), "seam() `thread`") : d3(0.35, 0.3, 0.22);
    Reals rows = {0}; const Val *p; size_t n = 0;
    if (!has(&b, "rows")) ADD(rows, 0.0045); else if (star_a_list(s, got(&b, "rows"), "seam() `rows`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(rows, num(s, p[i], "seam() `rows`"));
    double deep = real(&b, "deep", 0.0009), wide = above(s, real(&b, "wide", 0.0016), "seam() `wide`"), long_ = above(s, real(&b, "long", 0.0045), "seam() `long`"), gap = real_above(&b, "gap", 0.0016, 0.), thick = above(s, real(&b, "thick", 0.0011), "seam() `thick`"), pucker = real_above(&b, "pucker", 0.5, 0.), far = wide * 2.;
    if (BAD) return WRONG_;
    RField off = line_at(points, LINE_IS_OFF), along = line_at(points, LINE_IS_ALONG);
    for (size_t i = 0; i < rows.n; i++) far = most(fabs(rows.p[i]), far);
    // Swollen beside the seam, and drawn in between the stitches.
    RField groove = stepped(s, off, wide, wide * 0.15), swell = stepped(s, off, far * 3.2, far * 0.9), wave = {.is = FIELD_WAVE, .wave = {kept(s, plus(s, along, times(s, noise(PATTERN_KIND_SMOOTH, 0.03, 9), 0.02))), (long_ + gap) * 3.1}};
    RLayers o = {0};
    ADD(o, (RLayer){.height = kept(s, plus(s, times(s, swell, deep * 0.55), times(s, product(s, wave, swell), deep * 0.5 * pucker)))});
    ADD(o, (RLayer){.color = one(s, d3(0.25, 0.23, 0.22)), .height = kept(s, number(-deep)), .mask = kept(s, groove), .multiply = true});
    ADD(o, (RLayer){.color = one(s, d3(0.72, 0.7, 0.68)), .mask = kept(s, product(s, stepped(s, off, far * 2.4, wide), times(s, noise(PATTERN_KIND_FBM, 0.012, 8), 0.8))), .multiply = true});
    for (size_t i = 0; i < rows.n; i++) {
        RField t = {.is = FIELD_STITCH, .stitch = {points, long_, gap, thick, rows.p[i]}}, dent = {.is = FIELD_STITCH, .stitch = {points, long_ + gap * 0.5, gap * 0.5, thick * 2.6, rows.p[i]}};
        // The dent a stitch pulls, then the thread in it.
        ADD(o, (RLayer){.height = kept(s, times(s, dent, -thick * 0.35))});
        ADD(o, (RLayer){.color = one(s, thread), .rough = kept(s, number(0.72)), .metal = kept(s, number(0.)), .height = kept(s, times(s, t, thick * 0.6)), .mask = kept(s, stepped(s, t, 0.02, 0.35))});
    }
    return call_new_layers(s, o);
}

/// A metal by its name, or a colour of paint: its colour, whether it is metal, and how rough.
typedef struct { RD3Opt tone; double metal, rough; } Metal;
static Metal metal_of(Bound *b, const char *usual) {
    static const struct { const char *name, *tone; double rough; } ALL[] = {{"gold", "#e2b55c", 0.24}, {"silver", "#d9d7d0", 0.24}, {"bronze", "#a9743f", 0.34}, {"copper", "#c9774f", 0.3}, {"iron", "#6d6a66", 0.45}, {"steel", "#c3c3c4", 0.26}, {"brass", "#c9a24e", 0.28}};
    Star *s = b->s; Val v = got(b, "metal");
    if (!given(v) && !usual) return (Metal){{0}, 0., 0.5};
    if (!given(v) || is_text(v)) {
        Text name = given(v) ? said(v) : recipe_words(usual);
        for (size_t i = 0; i < COUNT(ALL); i++) if (recipe_is(name, ALL[i].name)) return (Metal){{true, hex_of(ALL[i].tone)}, 1., ALL[i].rough};
        if (!name.n || name.p[0] != '#') { star_fail(s, "%s() `metal` is gold, silver, bronze, brass, copper, steel, iron, or a colour of paint such as \"#7a1f1f\", not %q", b->fname, name); return (Metal){0}; }
    }
    return (Metal){{true, call_color(s, v, call_what(b, "metal"))}, 0., 0.5};
}
static D3 toned(D3 c, double by) { return d3(c.c[0] * by, c.c[1] * by, c.c[2] * by); }
static D3 gray(double x) { return d3(x, x, x); }
CALL(tex_inlay) {
    UNUSED_;
    OPTIONS(b, "inlay", 1, "lines", "wide", "metal", "rise", "sunk", "rough", "shade", "double", "glow", "seen", "both");
    RLines way = points_of(&b, "lines"); double wide = above(s, real(&b, "wide", 0.0035), "inlay() `wide`"), half = wide / 2., raise = real_above(&b, "rise", wide * 0.35, 0.);
    bool sunk = flag(&b, "sunk", false); double shade = real_from(&b, "shade", 0.5, 0., 1.);
    if (BAD) return WRONG_;
    Metal m = metal_of(&b, sunk ? NULL : "gold"); double rough = real_from(&b, "rough", m.rough, 0.02, 1.);
    RField off = line_at(way, LINE_IS_OFF); Val two = got(&b, "double"); RLayers o = {0};
    if (given(two)) {
        double d = above(s, num(s, two, "inlay() `double`"), "inlay() `double`") / 2.; D2s p = {0};
        ADD(p, (D2){{0., d}}); ADD(p, (D2){{d, 0.}}); ADD(p, (D2){{1. + d, 1.}});
        off = (RField){.is = FIELD_CURVE, .curve = {kept(s, off), p}};
    }
    if (BAD) return WRONG_;
    RField round = {.is = FIELD_POW, .pow = {kept(s, stepped(s, off, half, 0.)), 0.6}}, on = stepped(s, off, half, half * 0.72);
    ADD(o, (RLayer){.color = one(s, gray(1. - shade)), .mask = kept(s, stepped(s, off, half * 2.4, half * 0.9)), .multiply = true});
    // A groove alone keeps the colour of what it is cut in.
    if (!m.tone.is) { ADD(o, (RLayer){.height = kept(s, times(s, round, -raise))}); return call_new_layers(s, o); }
    ADD(o, (RLayer){.color = ramp(s, stepped(s, round, 0., 0.7), (const D3[]){toned(m.tone.v, 0.5), m.tone.v}, 2), .rough = kept(s, plus(s, times(s, noise(PATTERN_KIND_FBM, wide * 3., 31), 0.1), number(rough))), .metal = kept(s, number(m.metal)),
        .height = kept(s, times(s, round, sunk ? -raise : raise)), .mask = kept(s, on), .glow = glow_of(&b)});
    return call_new_layers(s, o);
}

// ---- stamps and ornament
static D2s ring(Star *s, size_t n, const double *r, size_t each, double from) {
    D2s o = {0};
    for (size_t i = 0; i < n; i++) { double t = (from + (double)i / (double)n * 360.) * (3.14159265358979323846264338327950288 / 180.), k = r[i % each]; ADD(o, (D2){{cos(t) * k, sin(t) * k}}); }
    return o;
}
static D2s listed(Star *s, const D2 *p, size_t n, bool mirrored) {
    D2s o = {0};
    for (size_t i = 0; i < n; i++) ADD(o, p[i]);
    if (mirrored) for (size_t i = n; i-- > 0;) if (p[i].c[0] != 0.) ADD(o, (D2){{-p[i].c[0], p[i].c[1]}});
    return o;
}
/// Flat shapes to stamp, in a square from -1 to 1.
RD2sList call_stamp_shape(Star *s, Text n, const char *who, const char *more_) {
    static const char *const ALL[] = {"disc", "square", "diamond", "triangle", "hexagon", "star", "gear", "cross", "shield", "heart", "arrow", "chevron", "bolt"};
    static const double ONE[] = {1.}, STAR[] = {1., 0.42}, GEAR[] = {1., 1., 1., 0.78, 0.78, 0.78}, HOLE[] = {0.35};
    static const D2 SQUARE[] = {{{-1., -1.}}, {{1., -1.}}, {{1., 1.}}, {{-1., 1.}}}, CROSS[] = {{{-0.3, -1.}}, {{0.3, -1.}}, {{0.3, -0.3}}, {{1., -0.3}}, {{1., 0.3}}, {{0.3, 0.3}}, {{0.3, 1.}}, {{-0.3, 1.}}, {{-0.3, 0.3}}, {{-1., 0.3}}, {{-1., -0.3}}, {{-0.3, -0.3}}},
        SHIELD[] = {{{0., -1.}}, {{0.35, -0.72}}, {{0.66, -0.35}}, {{0.8, 0.1}}, {{0.82, 0.85}}, {{0.4, 0.88}}, {{0., 1.}}}, HEART[] = {{{0., -0.95}}, {{0.5, -0.4}}, {{0.92, 0.1}}, {{0.98, 0.5}}, {{0.78, 0.82}}, {{0.45, 0.88}}, {{0.15, 0.72}}, {{0., 0.45}}},
        ARROW[] = {{{0., 1.}}, {{0.7, 0.2}}, {{0.26, 0.2}}, {{0.26, -1.}}, {{-0.26, -1.}}, {{-0.26, 0.2}}, {{-0.7, 0.2}}}, CHEVRON[] = {{{-1., -0.6}}, {{0., 0.2}}, {{1., -0.6}}, {{1., 0.}}, {{0., 0.8}}, {{-1., 0.}}},
        BOLT[] = {{{0.15, 1.}}, {{-0.6, -0.1}}, {{-0.05, -0.1}}, {{-0.25, -1.}}, {{0.6, 0.2}}, {{0.05, 0.2}}, {{0.45, 1.}}};
    RD2sList o = {0}; size_t i = 0;
    if (call_charge(s, n, &o)) return o;
    while (i < COUNT(ALL) && !recipe_is(n, ALL[i])) i++;
    switch (i) {
        case 0: break;
        case 1: ADD(o, listed(s, SQUARE, COUNT(SQUARE), false)); break;
        case 2: ADD(o, ring(s, 4, ONE, 1, 0.)); break;
        case 3: ADD(o, ring(s, 3, ONE, 1, 90.)); break;
        case 4: ADD(o, ring(s, 6, ONE, 1, 0.)); break;
        case 5: ADD(o, ring(s, 10, STAR, 2, 90.)); break;
        case 6: ADD(o, ring(s, 48, GEAR, 6, 0.)); ADD(o, ring(s, 20, HOLE, 1, 0.)); break;
        case 7: ADD(o, listed(s, CROSS, COUNT(CROSS), false)); break;
        case 8: ADD(o, listed(s, SHIELD, COUNT(SHIELD), true)); break;
        case 9: ADD(o, listed(s, HEART, COUNT(HEART), true)); break;
        case 10: ADD(o, listed(s, ARROW, COUNT(ARROW), false)); break;
        case 11: ADD(o, listed(s, CHEVRON, COUNT(CHEVRON), false)); break;
        case 12: ADD(o, listed(s, BOLT, COUNT(BOLT), false)); break;
        default: {
            const char *all[COUNT(ALL) + CALL_CHARGES];
            for (size_t k = 0; k < COUNT(all); k++) all[k] = k < COUNT(ALL) ? ALL[k] : call_CHARGES[k - COUNT(ALL)];
            const char *near = star_nearest(s, n, all, COUNT(all));
            if (near) star_fail(s, "%s has no shape %q; did you mean %q?%s", who, n, recipe_words(near), more_); else star_fail(s, "%s has no shape %q; there are %t, or give loops of points from -1 to 1%s", who, n, call_listed(s, all, COUNT(all)), more_);
        }
    }
    return o;
}
/// Letters painted on: `size` is how high they are, as in solid.text(), or the room (wide, high) they are to fill. The middle of them is at `at`.
static void lettered(Bound *b, RFieldStamp *o) {
    static const char *const FONTS[] = {"serif", "sans", "runes"};
    Star *s = b->s; Text t = text(b, "text", ""), font = call_one_of(b, "font", "sans", FONTS, 3); const CallHelp *help = store(s)->help; CallRegions r = {0};
    double spacing = call_above(b, "spacing", 1.), wide = call_above(b, "wide", 0.14), lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY};
    if (t.n > 80) star_fail(s, "stamp() `text` is a line of up to 80 letters: a stamp for each line");
    if (BAD) return;
    if (!help->text) { call_later(s, "a stamp of text"); return; }
    if (!help->text(s, t, 1., font, spacing, 0.5, wide, &r)) { star_fail_in(s, "stamp() `text`: "); return; }
    for (size_t i = 0; i < r.n; i++) for (size_t k = 0; k < r.p[i].outer.n; k++) for (int c = 0; c < 2; c++) { lo[c] = least(lo[c], r.p[i].outer.p[k].c[c]); hi[c] = most(hi[c], r.p[i].outer.p[k].c[c]); }
    if (!r.n || !(hi[0] - lo[0] > 1e-9) || !(hi[1] - lo[1] > 1e-9)) { star_fail(s, "stamp() `text` has no letters to paint"); return; }
    const double w = hi[0] - lo[0], h = hi[1] - lo[1];
    for (size_t i = 0; i < r.n; i++) for (size_t l = 0; l <= r.p[i].holes.n; l++) {
        const D2s *of = l ? &r.p[i].holes.p[l - 1] : &r.p[i].outer; D2s to = {0};
        for (size_t k = 0; k < of->n; k++) ADD(to, (D2){{(of->p[k].c[0] - lo[0]) / w * 2. - 1., (of->p[k].c[1] - lo[1]) / h * 2. - 1.}});
        ADD(o->loops, to);
    }
    // One number is how high they are; two are the most room there is, and the letters keep their shape in it.
    const double by = numeric(got(b, "size")) ? o->size.c[1] : least(o->size.c[0] / w, o->size.c[1] / h);
    o->size = (D2){{w * by, h * by}};
}
CALL(tex_stamp) {
    UNUSED_;
    OPTIONS(b, "stamp", 2, "at", "size", "shape", "up", "dir", "ring", "soft", "deep", "text", "font", "spacing", "wide");
    RFieldStamp o = {0}; Val v = got(&b, "size"); const bool words = has(&b, "text");
    if (numeric(v)) { double x = num(s, v, "size"); o.size = (D2){{x, x}}; } else o.size = vec2(s, v, "stamp() `size`");
    if (o.size.c[0] <= 0. || o.size.c[1] <= 0.) star_fail(s, "stamp() `size` should be above zero");
    if (BAD) return WRONG_;
    v = got(&b, "shape");
    if (words && given(v)) star_fail(s, "stamp() has `shape` and `text`: one stamp for each, and a + b for both");
    static const char *const LETTERED[] = {"font", "spacing", "wide"};
    for (int i = 0; i < 3 && !words; i++) if (has(&b, LETTERED[i])) star_fail(s, "stamp() `%s` is of its `text`, and there is none", LETTERED[i]);
    if (words) lettered(&b, &o);
    else if (is_text(v)) o.loops = call_stamp_shape(s, said(v), "stamp()", "");
    else if (given(v)) {
        D2s flat = call_points2(s, v, "stamp() `shape`"); const Val *p; size_t n = 0;
        if (!BAD) ADD(o.loops, flat);
        else { star_forgive(s); if (star_a_list(s, v, "stamp() `shape`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.loops, call_points2(s, p[i], "stamp() `shape`")); }
    }
    if (has(&b, "dir")) o.dir = (RD3Opt){true, vec3(s, got(&b, "dir"), "stamp() `dir`")};
    o.ring = real_above(&b, "ring", 0., 0.);
    // From half its width on a rim leaves no middle free; often a share was meant.
    const double thin = least(o.size.c[0], o.size.c[1]); const RSpan at = here(s); const RWarnings *said_ = &store(s)->recipe.warnings;
    if (!BAD && o.ring >= thin / 2. && !(said_->n && said_->p[said_->n - 1].at.line == at.line && said_->p[said_->n - 1].at.col == at.col))
        ADD(store(s)->recipe.warnings, (RWarning){at, recipe_words(call_say(s, "stamp() `ring` is metres: a rim %g wide leaves nothing open in a stamp %g across, so all of it is filled", o.ring, thin)), recipe_words(call_say(s, "ring=%.2g is a tenth of it", thin / 10.))});
    double far = 0.;
    for (size_t i = 0; i < o.loops.n && given(v) && !is_text(v); i++) for (size_t k = 0; k < o.loops.p[i].n; k++) for (int c = 0; c < 2; c++) far = most(far, fabs(o.loops.p[i].p[k].c[c]));
    if (!BAD && far > 0. && !among(far, .4, 2.5)) ADD(store(s)->recipe.warnings, (RWarning){at, recipe_words(call_say(s, "stamp() `shape` is points from -1 to 1 of `size`, its middle at 0; these go to %.3g, so it is painted %.3g times its size", far, far)), T("divide each by half the size")});
    const RLineOns on = call_places(s, got(&b, "at"), "stamp() `at`");
    o.up = three(&b, "up", d3(0., 0., 1.)); o.soft = real_above(&b, "soft", 0., 0.); o.deep = fabs(real(&b, "deep", most(o.size.c[0], o.size.c[1])));
    if (BAD) return WRONG_;
    if (on.n > 200) STOP("stamp() `at` has up to 200 places, not %i: tex.marks(at=[..], shape=..) lays thousands", (int64_t)on.n);
    RFields all = {0};
    for (size_t i = 0; i < on.n; i++) {
        const RLineOn *p = &on.p[i];
        o.at = p->is == LINE_ON_OUT ? p->out.a : p->near; o.out = p->is == LINE_ON_OUT ? (RD3Opt){true, p->out.b} : (RD3Opt){0};
        ADD(all, ((RField){.is = FIELD_STAMP, .stamp = o}));
    }
    return call_new_field(s, all.n == 1 ? all.p[0] : (RField){.is = FIELD_OP, .op = {FIELD_HOW_MAX, all}});
}
/// A name in quotes, of those there are; `usual` where none is said.
static RTextOpt name_of(Bound *b, const char *n, RTextOpt usual, const CallNames *all) { return has(b, n) ? (RTextOpt){true, known(b->s, text(b, n, ""), call_what(b, n), all)} : usual; }
/// A design from a call's own words; `usual` is what is not said.
RDesign call_design(Bound *b, RDesign usual) {
    Star *s = b->s; RDesign o = usual; Val v = got(b, "border");
    if (given(v)) {
        const Val *p; size_t n = 0;
        o.border = (RTexts){0};
        if (is_text(v)) ADD(o.border, said(v));
        else if (star_a_list(s, v, call_what(b, "border"), &p, &n)) for (size_t i = 0; i < n && !BAD; i++) { if (!is_text(p[i])) star_fail(s, "%s should be names", call_what(b, "border")); ADD(o.border, said(p[i])); }
    }
    for (size_t i = 0; i < o.border.n && !BAD; i++) known(s, o.border.p[i], call_what(b, "border"), &call_BANDS);
    double line = above(s, real(b, "line", usual.line), call_what(b, "line"));
    // In ranks, unless what goes where is said.
    RTextOpt ranked = star_has(b, "family") ? name_of(b, "family", usual.family, &call_FAMILIES) : (RTextOpt){0}; Val fill = got(b, "fill"), centre = got(b, "centre");
    if (ranked.is && has(b, "family") && (given(fill) || given(centre))) star_fail(s, "%s says what each panel gets by its size: leave out fill= and centre=, or family=", call_what(b, "family"));
    RTextOpt family = given(fill) || given(centre) ? (RTextOpt){0} : ranked;
    if (is_text(fill) && !in(&call_FILLS, said(fill)) && in(&call_FAMILIES, said(fill))) {
        Bytes all = {0};
        for (size_t i = 0; i < call_FILLS.n; i++) { if (i) bytes_put(mem(s), &all, " ", 1); bytes_put(mem(s), &all, call_FILLS.of[i], strlen(call_FILLS.of[i])); }
        star_fail(s, "%s is one pattern all over, %t; %q is a family, which gives each panel what suits its size: family=%q in place of fill=", call_what(b, "fill"), (Text){(const char *)all.p, all.n}, said(fill), said(fill));
    }
    o.fill = name_of(b, "fill", family.is ? (RTextOpt){0} : usual.fill, &call_FILLS);
    if (o.fill.is && recipe_is(o.fill.v, "plain")) o.fill = (RTextOpt){0};
    o.family = family; o.line = line;
    o.centre = name_of(b, "centre", usual.centre, &call_ROUNDS);
    o.size = above(s, real(b, "size", most(usual.size, line * 12.)), call_what(b, "size")); o.wide = above(s, real(b, "wide", most(usual.wide, line * 5.)), call_what(b, "wide"));
    o.gap = real_above(b, "gap", usual.gap, 0.); o.round = real_above(b, "round", 0., 0.); o.high = real(b, "high", -1.); o.seed = count(b, "seed", 1, 0); o.every = star_has(b, "every") && flag(b, "every", false);
    if (o.size < line * 6.) star_fail(s, "%s is the largest curl or the repeat, in metres: at least six times line= (%g), not %g", call_what(b, "size"), line, o.size);
    return o;
}
/// The set a call asks for: on every panel, on one `at=`, or `along=` a line.
static ROrnSet *set_of(Bound *b) {
    Star *s = b->s; ROrnSet *o = NEW(ROrnSet, (ROrnSet){.place = {.is = ORN_PLACE_PANELS}}); Val at = got(b, "at"), along = got(b, "along");
    if (given(at) && given(along)) star_fail(s, "%s is on a panel at= a place or along= a line, not both", call_what(b, "at"));
    if (BAD) return o;
    if (given(along)) o->place = (ROrnPlace){.is = ORN_PLACE_ALONG, .along = call_lines(s, along, call_what(b, "along"))};
    if (given(at)) {
        Val v = got(b, "across"); ROrnPlaceAt p = {.round = numeric(v)};
        if (!given(v)) { star_fail(s, "%s needs across=, how large its panel is in metres: one number for a round one, (wide, high) for a square one", call_what(b, "at")); return o; }
        if (p.round) { double x = num(s, v, "across"); p.size = (D2){{x, x}}; } else p.size = vec2(s, v, call_what(b, "across"));
        if (p.size.c[0] <= 0. || p.size.c[1] <= 0.) star_fail(s, "%s should be above zero", call_what(b, "across"));
        // Under a fifth of a millimetre, or past what a number of the drawing holds, orn/ has no panel to draw on and would stop the program.
        for (int k = 0; k < 2; k++) if (!BAD && !(p.size.c[k] >= 0.0002 && p.size.c[k] <= 1e6)) star_fail(s, "%s is in metres: a panel %g across is none", call_what(b, "across"), p.size.c[k]);
        p.at = vec3(s, at, call_what(b, "at")); p.up = three(b, "up", d3(0., 0., 1.));
        if (has(b, "dir")) p.dir = (RD3Opt){true, vec3(s, got(b, "dir"), call_what(b, "dir"))};
        o->place = (ROrnPlace){.is = ORN_PLACE_AT, .at = p};
    }
    RDesign usual = {.fill = {true, T("filigree")}, .line = 0.0016, .size = 0.05, .wide = 0.012, .gap = 0.004, .high = -1., .seed = 1};
    ADD(usual.border, T("line"));
    if (given(along)) ADD(usual.border, T("vine"));
    if (o->place.is == ORN_PLACE_PANELS) usual.family = (RTextOpt){true, T("acanthus")};
    o->design = call_design(b, usual);
    if (given(along) && (has(b, "fill") || has(b, "centre"))) star_fail(s, "along= a line there are only bands: border= and wide=, no fill= or centre=");
    return o;
}
#define ORNAMENT "fill", "border", "centre", "line", "size", "wide", "gap", "round", "high", "seed", "at", "across", "up", "dir", "along"
CALL(tex_ornament) {
    UNUSED_;
    static const char *const IS[] = {"mask", "crest", "off", "ground"}; static const uint32_t WHAT[] = {ORN_IS_MASK, ORN_IS_CREST, ORN_IS_OFF, ORN_IS_GROUND};
    OPTIONS(b, "ornament", 0, ORNAMENT, "what", "family");
    Text t = text(&b, "what", "mask"); size_t i = 0;
    while (i < 4 && !recipe_is(t, IS[i])) i++;
    if (i == 4) star_fail(s, "ornament() `what` is \"mask\", \"crest\", \"off\" or \"ground\", not %q", t);
    if (BAD) return WRONG_;
    return call_new_field(s, (RField){.is = FIELD_ORNAMENT, .ornament = {set_of(&b), WHAT[i]}});
}
CALL(tex_engrave) {
    UNUSED_;
    static const char *const HOW[] = {"etched", "raised", "cut", "inlaid", "pierced"}; static const CallNames HOWS = {"", HOW, 5};
    OPTIONS(b, "engrave", 0, ORNAMENT, "metal", "rise", "sunk", "rough", "shade", "glow", "family", "how", "deep", "every");
    ROrnSet *set = set_of(&b); double line = set->design.line;
#define IS(what) ((RField){.is = FIELD_ORNAMENT, .ornament = {set, ORN_IS_##what}})
    // rise= and sunk= say how it is done too.
    bool cut = flag(&b, "sunk", false), stands = has(&b, "rise");
    Text how = name_of(&b, "how", (RTextOpt){true, cut ? T("cut") : stands || !set->design.family.is ? T("raised") : T("etched")}, &HOWS).v;
    bool etched = recipe_is(how, "etched"), raised = recipe_is(how, "raised"), pierced = recipe_is(how, "pierced"); cut = recipe_is(how, "cut");
    double raise = recipe_is(how, "inlaid") ? 0. : above(s, real(&b, "rise", line * (etched ? 0.10 : cut ? 0.32 : 0.4)), "engrave() `rise`");
    double deep = above(s, real(&b, "deep", within(line * 0.16, 0.00015, 0.0008)), "engrave() `deep`"), shade = real_from(&b, "shade", raised ? 0.55 : etched ? 0.35 : 0.25, 0., 1.);
    if (BAD) return WRONG_;
    Metal m = metal_of(&b, "gold"); double rough = real_from(&b, "rough", m.rough, 0.02, 1.); D3 tone = m.tone.v, dark = toned(tone, 0.42); RLayers o = {0};
    if (BAD) return WRONG_;
    if (etched || pierced) {
        // The ground round it is eaten away, matted with a punch and dark: what is drawn is left standing at the plate's own height.
        RField ground = product(s, IS(GROUND), turned(s, IS(MASK)));
        if (pierced) {
            ADD(o, (RLayer){.alpha = kept(s, turned(s, ground))});
            ADD(o, (RLayer){.color = one(s, tone), .rough = kept(s, number(rough)), .metal = kept(s, number(m.metal)), .height = kept(s, times(s, IS(CREST), raise)), .mask = kept(s, IS(MASK))});
            return call_new_layers(s, o);
        }
        // Steel blackened by the acid, whatever the drawing is gilt with: that in its colour too would be one brown ribbon.
        ADD(o, (RLayer){.color = ramp(s, noise(PATTERN_KIND_FBM, line * 5., 47), (const D3[]){{{0.020, 0.019, 0.019}}, {{0.062, 0.058, 0.054}}}, 2), .rough = kept(s, number(0.62)), .metal = kept(s, number(m.metal * 0.55)), .height = kept(s, number(-deep)),
            .mask = kept(s, ground), .grain = {true, {(uint8_t)grain_number(T("matted")), 1.}}});
    }
    // What is beside a line lies in its shade, and in old wax.
    ADD(o, (RLayer){.color = one(s, gray(1. - shade)), .mask = kept(s, stepped(s, IS(OFF), line * 0.9, -line * 0.1)), .multiply = true});
    RField crest = IS(CREST), grain = noise(PATTERN_KIND_FBM, line * 6., 31);
    // Cut and no metal said: the thing's own, bright at the lips the graver left and black where the wax stays.
    if (cut && !has(&b, "metal")) {
        ADD(o, (RLayer){.color = ramp(s, stepped(s, crest, 0.05, 0.70), (const D3[]){gray(1.15), gray(0.34), gray(0.10), gray(0.055)}, 4), .rough = kept(s, plus(s, plus(s, times(s, stepped(s, crest, 0.1, 0.8), 0.45), times(s, grain, 0.10)), number(0.22))),
            .height = kept(s, times(s, crest, -raise)), .mask = kept(s, IS(MASK)), .multiply = true, .glow = glow_of(&b)});
        return call_new_layers(s, o);
    }
    // In a groove the light is at its lips and the dirt at its bottom. Leaf of gold is thin: here and there it is rubbed through to what it was laid on.
    ADD(o, (RLayer){.color = cut ? ramp(s, stepped(s, crest, 0.15, 0.95), (const D3[]){tone, toned(tone, 0.80), toned(dark, 0.35)}, 3) : ramp(s, stepped(s, crest, 0., raised ? 0.75 : 0.35), (const D3[]){dark, tone}, 2),
        .rough = kept(s, plus(s, plus(s, times(s, stepped(s, crest, 0.2, 0.9), -0.12), times(s, grain, 0.12)), number(rough + 0.04))), .metal = kept(s, number(m.metal)), .height = kept(s, times(s, crest, cut ? -raise : raise)),
        .mask = kept(s, etched ? product(s, IS(MASK), stepped(s, noise(PATTERN_KIND_FBM, line * 26., 53), 0.26, 0.36)) : IS(MASK)), .glow = glow_of(&b)});
#undef IS
    return call_new_layers(s, o);
}
CALL(tex_part) { UNUSED_; return call_new_field(s, (RField){.is = FIELD_PART}); }
CALL(tex_mark) {
    UNUSED_;
    static const char *const LAND[] = {"rock", "soil", "flow", "high", "wind"}; static const CallNames LANDS = {"", LAND, 5}; Text name = said(a[0]);
    const RTexts *own = &store(s)->marks;
    bool clay = star_book_runs(s); const char *all = "";
    for (size_t i = 0; i < own->n; i++) { clay = clay || recipe_alike(own->p[i], name); all = call_say(s, "%s%s%.*s", all, i ? ", " : "", (int)own->p[i].n, own->p[i].p); }
    if (!clay && own->n && !in(&call_MARKS, name) && !in(&LANDS, name)) STOP("mark() is one of %t, %t, or what clay above was marked with (%s), not %q", call_listed(s, call_MARKS.of, call_MARKS.n), call_listed(s, LAND, 5), all, name);
    if (!clay && !in(&call_MARKS, name) && !in(&LANDS, name)) STOP("mark() is one of %t, %t, not %q", call_listed(s, call_MARKS.of, call_MARKS.n), call_listed(s, LAND, 5), name);
    return call_new_field(s, (RField){.is = FIELD_MARK, .mark = name});
}
CALL(tex_many) {
    (void)self;
    const Val *p; size_t n = 0; RFields l = {0};
    if (!star_items(s, a[0], &p, &n)) return WRONG_;
    if (n < 2) STOP("tex.%s() takes two fields or more", of->name);
    for (size_t i = 0; i < n && !BAD; i++) ADD(l, call_field(s, p[i], of->name));
    return call_new_field(s, (RField){.is = FIELD_OP, .op = {!strcmp(of->name, "min") ? FIELD_HOW_MIN : FIELD_HOW_MAX, l}});
}
CALL(tex_ramp) {
    UNUSED_;
    const Val *p; size_t n = 0; D3s c = {0};
    if (!star_a_list(s, a[1], "ramp() `colors`", &p, &n)) return WRONG_;
    for (size_t i = 0; i < n && !BAD; i++) ADD(c, call_color(s, p[i], "ramp() `colors`"));
    if (c.n < 2) star_fail(s, "ramp() takes two colours or more");
    RField by = call_field(s, a[0], "ramp() `by`");
    return BAD ? WRONG_ : star_host(s, &RAMP, NEW(RPaint, (RPaint){.is = PAINT_RAMP, .ramp = {by, c}}));
}
static RField *field_at(Bound *b, const char *n) { Star *s = b->s; return has(b, n) ? kept(s, call_field(s, got(b, n), call_what(b, n))) : NULL; }
static RField *share_at(Bound *b, const char *n) { Star *s = b->s; return has(b, n) ? kept(s, call_share_field(s, got(b, n), call_what(b, n))) : NULL; }
CALL(tex_layer) {
    UNUSED_;
    OPTIONS(b, "layer", 0, "color", "rough", "metal", "height", "mask", "fill", "glow", "multiply", "alpha", "grain", "level", "clear", "wet");
    RLayer l = {.color = paint_of(&b, "color")};
    l.rough = share_at(&b, "rough"); l.metal = share_at(&b, "metal"); l.height = field_at(&b, "height"); l.mask = share_at(&b, "mask"); l.fill = real_from(&b, "fill", 0., 0., 1.);
    l.glow = paint_of(&b, "glow"); l.multiply = flag(&b, "multiply", false); l.alpha = field_at(&b, "alpha"); l.clear = field_at(&b, "clear");
    if (has(&b, "grain") && !BAD) l.grain = grain_of(s, got(&b, "grain"));
    l.level = real_from(&b, "level", 0., 0., 1.); l.wet = call_share(&b, "wet", 0.);
    if (!l.color && !l.rough && !l.metal && !l.height && !l.glow && !l.alpha && !l.clear && !l.grain.is && l.fill == 0. && l.level == 0.) star_fail(s, "layer() says nothing: give it color, rough, metal, height, glow, alpha, clear or grain");
    if (l.height && l.height->is == FIELD_NUM && fabs(l.height->num) > 0.05) star_fail(s, "layer() `height` is in metres: %g is %g cm. A scratch is about .00003, a seam .001", l.height->num, l.height->num * 100.);
    if (l.height) call_in_metres(s, l.height, "layer() `height`");
    const struct { const char *n; const RField *f; } SHARES[] = {{"rough", l.rough}, {"metal", l.metal}, {"mask", l.mask}, {"alpha", l.alpha}, {"clear", l.clear}};
    for (size_t i = 0; i < COUNT(SHARES) && !BAD; i++) if (SHARES[i].f && SHARES[i].f->is == FIELD_NUM && !among(SHARES[i].f->num, 0., 1.)) star_fail(s, "layer() `%s` is from 0 to 1, not %g", SHARES[i].n, SHARES[i].f->num);
    RLayers o = {0};
    ADD(o, l);
    return call_new_layers(s, o);
}
CALL(tex_mat) {
    UNUSED_;
    RLayers l = {0}; const Val *p; size_t n = 0;
    if (star_items(s, a[0], &p, &n)) for (size_t i = 0; i < n && !BAD; i++) layers_into(s, p[i], "mat()", &l, 0);
    return call_mat(s, l);
}
static RRealOpt share_of(Bound *b, const char *n) { return has(b, n) ? (RRealOpt){true, call_share(b, n, 0.)} : (RRealOpt){0}; }
/// What was said of a ready material that it does not know: rust on chrome, a weave on stone. Asked of the material itself, once with much of it and once
/// with none, so that no list of who knows what has to be kept.
static void unheard(Star *s, Bound *b, Text name, const CallLook *l) {
    static const char *const OF[] = {"rust", "heat", "moss", "damp", "weave", "under", "boards"}, *const FIX[] = {
        "leave it out; steel, iron, mail and paint rust, and brass, bronze and copper go green by it", "leave it out; steel and iron are blued by heat", "leave it out, or lay it over: .add(tex.layer(..))", "leave it out, or lay it over: .add(tex.layer(..))",
        "leave it out; tex.like(\"cloth\", weave=..) is woven", "leave it out; tex.like(\"paint\", under=..) is laid on something", "leave it out; tex.like(\"wood\", boards=..) is of boards"};
    for (size_t i = 0; i < COUNT(OF) && !BAD; i++) {
        CallLook none = *l, much = *l;
        if (!has(b, OF[i])) continue;
        switch (i) {
            case 0: if (!(l->rust.v > 0.)) continue; none.rust = (RRealOpt){0}; much.rust.v = 1.; break;
            case 1: if (!(l->heat > 0.)) continue; none.heat = 0.; much.heat = 1.; break;
            case 2: if (!(l->moss.v > 0.)) continue; none.moss = (RRealOpt){0}; much.moss = (RRealOpt){true, 1.}; break;
            case 3: if (!(l->damp > 0.)) continue; none.damp = 0.; much.damp = 1.; break;
            case 4: none.weave = T("plain"); much.weave = T("knit"); break;
            case 5: none.under = T("steel"); much.under = T("brass"); break;
            default: if (!(l->boards.v > 0.)) continue; none.boards = (RRealOpt){0}; much.boards = (RRealOpt){true, 0.3}; break;
        }
        const RLayers x = ready(s, name, &none), y = ready(s, name, &much);
        if (BAD || !recipe_same(recipe_way_RLayers(), &x, &y)) continue;
        ADD(store(s)->recipe.warnings, (RWarning){here(s), recipe_words(call_say(s, "tex.like(\"%.*s\") has nothing that `%s` changes, so it does nothing", (int)name.n, name.p, OF[i])), recipe_words(FIX[i])});
    }
}
CALL(tex_like) {
    UNUSED_;
    OPTIONS(b, "like", 1, "name", "kind", "color", "wear", "dirt", "age", "moss", "damp", "rough", "scale", "seed", "rust", "heat", "weave", "under", "snow", "boards");
    CallLook l = {.weave = text(&b, "weave", "plain")};
    if (BAD) return WRONG_;
    l.weave = star_lower(s, l.weave);
    if (recipe_is(l.weave, "linen") || recipe_is(l.weave, "cloth") || recipe_is(l.weave, "fabric")) l.weave = T("plain");
    if (!in(&call_WEAVES, l.weave)) star_fail(s, "like() `weave` is one of %t, not %q", call_listed(s, call_WEAVES.of, call_WEAVES.n), l.weave);
    Text name = meant(s, text(&b, "name", "")); l.kind = maybe_text(&b, "kind");
    if (l.kind.is && !BAD) {
        const CallNames *own = NULL;
        for (size_t i = 0; i < call_N_SORTS; i++) if (recipe_is(name, call_SORTS[i].name)) own = &call_SORTS[i];
        if (!own) {
            Bytes all = {0};
            for (size_t i = 0; i < call_N_SORTS; i++) { if (i) bytes_put(mem(s), &all, " and ", 5); bytes_put(mem(s), &all, call_SORTS[i].name, strlen(call_SORTS[i].name)); }
            STOP("like(%q) has no kinds; %t have", name, (Text){(const char *)all.p, all.n});
        }
        if (!in(own, l.kind.v)) star_fail(s, "like(%q) `kind` is %t, not %q", name, call_listed(s, own->of, own->n), l.kind.v);
    }
    l.color = color_of(&b, "color"); l.wear = call_share(&b, "wear", 0.4); l.dirt = call_share(&b, "dirt", 0.4); l.age = call_share(&b, "age", 0.4);
    // On land it is snow that lies on top: 0 none, 1 down to its foot.
    l.moss = share_of(&b, recipe_is(name, "land") ? "snow" : "moss"); l.damp = call_share(&b, "damp", 0.); l.heat = call_share(&b, "heat", 0.);
    if (has(&b, "rough")) l.rough = (RRealOpt){true, call_share(&b, "rough", 0.5)};
    l.scale = above(s, real(&b, "scale", 1.), "like() `scale`"); l.seed = count(&b, "seed", 1, 0); l.rust = share_of(&b, "rust"); l.under = text(&b, "under", "steel");
    if (has(&b, "boards")) {
        double w = real(&b, "boards", 0.);
        if (w != 0. && !among(w, 0.02, 2.)) star_fail(s, "like() `boards` is how wide the boards are in metres, .02 to 2, or 0 for wood of one piece, not %g", w);
        l.boards = (RRealOpt){true, w};
    }
    ready(s, l.under, &call_LOOK);
    RLayers o = ready(s, name, &l);
    if (!BAD) unheard(s, &b, name, &l);
    return call_mat(s, o);
}
CALL(tex_age) {
    UNUSED_;
    OPTIONS(b, "age", 0, "age", "wear", "dirt", "moss", "damp", "color", "scale", "seed");
    CallLook l = call_LOOK; RLayers o = {0};
    l.color = color_of(&b, "color"); l.age = call_share(&b, "age", 0.5); l.wear = call_share(&b, "wear", 0.4); l.dirt = call_share(&b, "dirt", 0.5); l.moss = (RRealOpt){true, call_share(&b, "moss", 0.)}; l.damp = call_share(&b, "damp", 0.);
    l.scale = above(s, real(&b, "scale", 1.), "age() `scale`"); l.seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    if (!help(s)->years) return call_later(s, "tex.age");
    help(s)->years(s, &l, &o);
    return call_new_layers(s, o);
}

// ---- pictures
static uint32_t size_of(Bound *b, uint32_t usual) {
    uint32_t n = count(b, "size", usual, 64), up = 64;
    while (up < n) up *= 2;
    if (up != n) star_fail(b->s, "%s should be a power of two, as engines want it: %i or %i, not %i", call_what(b, "size"), (int64_t)(up / 2), (int64_t)(up < 4096 ? up : 4096), (int64_t)n);
    return n;
}
static uint32_t green_of(Bound *b) {
    Text t = text(b, "green", "unreal");
    if (recipe_is(t, "unreal") || recipe_is(t, "directx") || recipe_is(t, "down")) return GREEN_UNREAL;
    if (!recipe_is(t, "godot") && !recipe_is(t, "opengl") && !recipe_is(t, "up")) star_fail(b->s, "%s should be \"unreal\" (green down) or \"godot\" (green up), not %q", call_what(b, "green"), t);
    return GREEN_GODOT;
}
/// Where the pictures go, of the ways a call has.
typedef struct { const char *name; uint32_t is; const char *so; } Out;
static uint32_t out_of(Bound *b, const char *usual, const Out *ways, size_t n) {
    Star *s = b->s; Text t = text(b, "out", usual); Bytes all = {0};
    for (size_t i = 0; i < n; i++) if (recipe_is(t, ways[i].name)) return ways[i].is;
    for (size_t i = 0; i < n; i++) { const char *o = call_say(s, "%s\"%s\" (%s)", i ? ", " : "", ways[i].name, ways[i].so); bytes_put(mem(s), &all, o, strlen(o)); }
    star_fail(s, "%s is %t, not %q", call_what(b, "out"), (Text){(const char *)all.p, all.n}, t);
    return 0;
}
CALL(tex_tile) {
    UNUSED_;
    static const Out WAYS[] = {{"png", TEX_OUT_PNG, "pictures"}, {"png16", TEX_OUT_PNG16, "with normals in 16 bits"}, {"dds", TEX_OUT_DDS, "packed for the graphics card"}};
    OPTIONS(b, "tile", 2, "name", "mat", "size", "metres", "green", "out");
    RTile t = {.name = text(&b, "name", "")}; RTiles *all = &store(s)->recipe.tiles;
    t.size = size_of(&b, 1024); t.metres = above(s, real(&b, "metres", 1.), "tile() `metres`"); t.layers = call_layers(s, got(&b, "mat"), "tile() `mat`"); t.green = green_of(&b); t.out = out_of(&b, "png", WAYS, 3); t.span = here(s);
    if (!star_plain_name(t.name, "_-")) star_fail(s, "tile() `name` becomes file names: letters, digits, _ and -, not %q", t.name);
    for (size_t i = 0; i < all->n; i++) if (recipe_alike(all->p[i].name, t.name)) star_fail(s, "there is already a tile named %t", t.name);
    if (BAD) return WRONG_;
    ADD(*all, t);
    return star_none();
}

// ---- material("Veil", like="veil", sheer=.6)
static RRealOpt part_of(Bound *b, const char *n, double lo, double hi) {
    Val v = got(b, n);
    if (!given(v)) return (RRealOpt){0};
    double x = num(b->s, v, call_what(b, n));
    if (!among(x, lo, hi)) star_fail(b->s, "%s goes from %g to %g, is %g", call_what(b, n), lo, hi, x);
    return (RRealOpt){true, x};
}
/// `live="flicker"`, or steps of (second, how bright); what it is said of glows.
static RLiveOpt live_of(Bound *b, RLiveOpt was) {
    Star *s = b->s; Val v = got(b, "live");
    if (!given(v)) {
        if (!was.is && (has(b, "every") || has(b, "late"))) star_fail(s, "material() `every` and `late` are of a light that changes: live=\"blink\", \"strobe\", \"pulse\" or \"flicker\", or live=[(0, 1), (3, 0)], from which second on it is how bright");
        if (!was.is || BAD) return was;
    }
    RLive o = was.is ? was.v : (RLive){0};
    if (is_text(v)) {
        const Text t = said(v); const LiveHow how = live_how(t.p, t.n);
        if (how == LIVE_NONE || how == LIVE_STEPS) { star_fail(s, "material() `live` is one of blink, strobe, pulse, flicker, or steps such as [(0, 1), (3, 0)], from which second on it is how bright, not %q", t); return was; }
        o = (RLive){.how = t, .every = (double)live_every(how)};
    } else if (given(v)) {
        o = (RLive){.how = recipe_words("steps"), .steps = call_points2(s, v, "material() `live`")};
        if (BAD) return was;
        if (!o.steps.n || o.steps.n > LIVE_MOST) star_fail(s, "material() `live` has 1 to %i steps, not %i", (int64_t)LIVE_MOST, (int64_t)o.steps.n);
        for (size_t i = 0; i < o.steps.n && !BAD; i++) {
            const D2 p = o.steps.p[i];
            if (!(p.c[0] >= (i ? o.steps.p[i - 1].c[0] : 0.)) || !among(p.c[1], 0., 10.)) star_fail(s, "material() `live` step %i is (%g, %g): seconds that go up from 0, and how bright, 0 to 10", (int64_t)i + 1, p.c[0], p.c[1]);
        }
        if (!BAD && !has(b, "every")) star_fail(s, "material() `live` has steps, so say every=, how many seconds a round takes, more than %g", o.steps.p[o.steps.n - 1].c[0]);
    }
    RRealOpt every = part_of(b, "every", .05, 600.), late = part_of(b, "late", 0., 600.);
    if (every.is) o.every = every.v;
    if (late.is) o.late = late.v;
    if (!BAD && o.steps.n && !(o.every > o.steps.p[o.steps.n - 1].c[0])) star_fail(s, "material() `every` is how many seconds a round takes, more than its last step's %g, not %g", o.steps.p[o.steps.n - 1].c[0], o.every);
    return (RLiveOpt){true, o};
}
bool call_stuff(Star *s, const Val *a, RStuff *out) {
    static const char *const N[] = {"name", "like", "color", "rough", "metal", "glow", "power", "sheer", "glass", "ior", "depth", "soft", "coat", "coat_rough", "sheen", "sheen_color", "cut", "two_sided", "emit", "through", "other", "live", "every", "late", "strips"};
    BOUND(b);
    if (!star_bind(s, &b, "material", N, COUNT(N), 1, a[0], a[1])) return false;
    Text name = text(&b, "name", ""); RStuff o = {0}, plain = {0};
    if (!name.n) star_fail(s, "material() needs the name a part's `mat` has");
    if (has(&b, "like")) {
        Text k = text(&b, "like", "");
        if (BAD) return false;
        if (!help(s)->stuff) { call_later(s, "material"); return false; }
        if (!help(s)->stuff(s, k, &o)) {
            const char *near = star_nearest(s, k, call_PAINTS.of, call_PAINTS.n);
            if (near) star_fail(s, "no material() is like %q; did you mean %q?", k, recipe_words(near)); else star_fail(s, "no material() is like %q; there are %t", k, call_listed(s, call_PAINTS.of, call_PAINTS.n));
            return false;
        }
    }
    o.name = name; o.span = here(s);
    RD3Opt c = color_of(&b, "color"), glow = color_of(&b, "glow"), emit = color_of(&b, "emit"), sheen = color_of(&b, "sheen_color"), other = color_of(&b, "other"); bool own = c.is;
    if (c.is) o.color = c;
    if (glow.is) o.glow = glow; else if (emit.is) o.glow = emit;
    if (sheen.is) o.sheen_color = sheen;
    // One colour said of leaves: the others are its own, a little lighter and yellower.
    if (other.is) o.other = other;
    else if (own && o.other.is) {
        const double *x = o.color.v.c;
        o.other.v = x[0] > 0.62 && x[2] < x[0] * 0.5 ? d3(x[0] * 0.92, x[1] * 0.88, x[2] * 0.70) : d3(least(x[0] * 1.45 + 0.012, 0.95), least(x[1] * 1.18 + 0.006, 0.95), least(x[2] * 1.02, 0.95));
    }
    const struct { const char *k; double lo, hi; RRealOpt *to; } MAY[] = {{"rough", 0., 1., &o.rough}, {"metal", 0., 1., &o.metal}, {"power", 0., 1e4, &o.power}, {"coat_rough", 0., 1., &o.coat_rough}, {"cut", 0., 1., &o.cut}, {"ior", 1., 4., &o.ior}, {"depth", 0., 1e5, &o.depth}};
    for (size_t i = 0; i < COUNT(MAY); i++) { RRealOpt x = part_of(&b, MAY[i].k, MAY[i].lo, MAY[i].hi); if (x.is) *MAY[i].to = x; }
    const struct { const char *k; double *to; } SHARES[] = {{"sheer", &o.sheer}, {"glass", &o.glass}, {"soft", &o.soft}, {"coat", &o.coat}, {"sheen", &o.sheen}, {"through", &o.through}};
    for (size_t i = 0; i < COUNT(SHARES); i++) { RRealOpt x = part_of(&b, SHARES[i].k, 0., 1.); if (x.is) *SHARES[i].to = x.v; }
    if (has(&b, "two_sided")) o.two_sided = (RBoolOpt){true, flag(&b, "two_sided", true)};
    { RRealOpt x = part_of(&b, "strips", 0., 16384.); if (x.is) o.strips = (uint32_t)x.v; }
    o.live = live_of(&b, o.live);
    if (o.sheer > 0. && (o.glass > 0. || o.cut.is)) star_fail(s, "material(%q) is sheer, and %s: a cloth seen through, glass, or one with holes cut, one of them", o.name, o.glass > 0. ? "glass" : "cut");
    plain.name = o.name; plain.span = o.span;
    if (recipe_same(recipe_way_RStuff(), &o, &plain)) star_fail(s, "material(%q) says nothing: like=\"veil\", or glow, sheer, glass, soft, coat, sheen, cut, color, rough, metal", o.name);
    *out = o;
    return !BAD;
}

// ---- a.texture(...)
static const RTextMat *mat_named(const RTextMats *l, Text name) { for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].a, name)) return &l->p[i]; return NULL; }
/// Whether a field is of a kind, or anything in it.
static bool holds(const RField *f, bool (*is)(const RField *f)) {
    if (!f) return false;
    if (is(f)) return true;
    switch (f->is) {
        case FIELD_OP: for (size_t i = 0; i < f->op.of.n; i++) if (holds(&f->op.of.p[i], is)) return true; return false;
        case FIELD_STEP: return holds(f->step.of, is);
        case FIELD_CURVE: return holds(f->curve.of, is);
        case FIELD_WAVE: return holds(f->wave.of, is);
        case FIELD_POW: return holds(f->pow.of, is);
        case FIELD_MARGIN: return holds(f->margin.of, is);
        case FIELD_RUNS: return holds(f->runs.of, is);
        default: return false;
    }
}
static bool any_holds(const RTextMats *l, bool (*is)(const RField *f)) {
    for (size_t i = 0; i < l->n; i++) for (size_t k = 0; k < l->p[i].b.layers.n; k++) {
        const RLayer *x = &l->p[i].b.layers.p[k]; const RField *all[] = {x->rough, x->metal, x->height, x->mask, x->color && x->color->is == PAINT_RAMP ? &x->color->ramp.a : NULL, x->glow && x->glow->is == PAINT_RAMP ? &x->glow->ramp.a : NULL, x->alpha, x->clear,
            x->lean ? &x->lean->c[0] : NULL, x->lean ? &x->lean->c[1] : NULL, x->lean ? &x->lean->c[2] : NULL};
        for (size_t j = 0; j < COUNT(all); j++) if (holds(all[j], is)) return true;
    }
    return false;
}
static bool of_face(const RField *f) { return f->is == FIELD_FACE || f->is == FIELD_VISAGE; }
static bool of_pelt(const RField *f) { return f->is == FIELD_PELT; }
static RField unfine(Star *s, const RField *f, const void *by) { (void)s; (void)by; RField o = *f; if (o.is == FIELD_NOISE) o.noise.fine = false; return o; }
/// Painted whole, with no tile to draw its finest part.
static RLayers wholes(Star *s, const RLayers *l) { RLayers o = call_layers_with(s, l, unfine, NULL); for (size_t i = 0; i < o.n; i++) o.p[i].grain = (RU8RealOpt){0}; return o; }

/// `sets={"Head": ["Skin", "Eyes"], "Trim": {"mats": ["Trim"], "size": 512}}`: a name, and which of `mats` it takes from the rest.
static RTexSets sets_of(Star *s, Val v, const RTextMats *mats, uint32_t size, uint32_t margin) {
    RTexSets o = {0}; const Val *keys, *in_, *p; size_t n = 0, k = 0, m = 0;
    if (v.kind != V_DICT) { star_fail(s, "texture() `sets` is {\"Head\": [\"Skin\", \"Eyes\"]}: a name and the materials with pictures of their own, not %y", v); return o; }
    if (!star_items(s, v, &keys, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) {
        Text name = said(keys[i]); bool plain = is_text(keys[i]) && name.n; Val some = star_get(s, v, keys[i]); RTexSet t = {.name = name, .size = size}; bool gap = false;
        for (size_t j = 0; j < name.n; j++) { char c = name.p[j]; plain = plain && ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'); }
        if (!plain) { star_fail(s, "texture() `sets` are named by letters, digits and _ (\"Head\" makes M_<Asset>_Head), not %v", keys[i]); return o; }
        const char *what = call_say(s, "texture() `sets` \"%.*s\"", (int)name.n, name.p);
        if (some.kind == V_DICT) {
            Val own = some;
            if (!star_items(s, own, &in_, &k)) return o;
            for (size_t j = 0; j < k; j++) { Text x = said(in_[j]); if (!recipe_is(x, "mats") && !recipe_is(x, "size") && !recipe_is(x, "margin")) { star_fail(s, "%s has no `%t`: it takes mats, size and margin", what, x); return o; } }
            some = star_get(s, own, star_text(s, T("mats")));
            if (!given(some)) { star_fail(s, "%s says no `mats`: the materials it is of", what); return o; }
            Val x = star_get(s, own, star_text(s, T("size")));
            if (given(x)) {
                double d = num(s, x, call_say(s, "%s `size`", what)); t.size = (uint32_t)place(within(d, 64., 4096.));
                if (d != t.size || (t.size & (t.size - 1))) star_fail(s, "%s `size` is a power of two from 64 to 4096, not %g", what, d);
            }
            x = star_get(s, own, star_text(s, T("margin")));
            if (given(x)) { double d = most(num(s, x, call_say(s, "%s `margin`", what)), 1.); gap = true; t.margin = (uint32_t)place(least(d, 64.)); }
        }
        if (is_text(some)) ADD(t.mats, said(some));
        else if (star_a_list(s, some, what, &p, &m)) for (size_t j = 0; j < m && !BAD; j++) { if (!is_text(p[j])) star_fail(s, "%s names materials by text", what); ADD(t.mats, said(p[j])); }
        if (!t.mats.n) star_fail(s, "%s has no materials", what);
        for (size_t j = 0; j < t.mats.n && !BAD; j++) {
            Text x = t.mats.p[j];
            if (!mat_named(mats, x)) {
                const char **names = star_room(s, (mats->n + 1) * sizeof *names);
                for (size_t q = 0; q < mats->n; q++) names[q] = call_say(s, "%.*s", (int)mats->p[q].a.n, mats->p[q].a.p);
                const char *near = star_nearest(s, x, names, mats->n);
                if (near) star_fail(s, "%s takes %q, which `mats` does not paint; did you mean %q?", what, x, recipe_words(near)); else star_fail(s, "%s takes %q, which `mats` does not paint; it paints %t", what, x, call_listed(s, names, mats->n));
            }
            for (size_t q = 0; q < o.n && !BAD; q++) for (size_t r = 0; r < o.p[q].mats.n; r++) if (recipe_alike(o.p[q].mats.p[r], x)) { star_fail(s, "texture() `sets` has %q in both %q and %q: a material is in one", x, o.p[q].name, name); break; }
        }
        if (!gap) t.margin = t.size == size ? margin : t.size / 256 > 2 ? t.size / 256 : 2;
        ADD(o, t);
    }
    return o;
}
static RTexture *call_texture_of(Star *s, const Val *a, bool named) {
    static const char *const N[] = {"mats", "size", "margin", "light", "high", "cage", "over", "dense", "uv", "green", "out", "lightmap", "sets", "grain"};
    static const Out WAYS[] = {{"glb", TEX_OUT_GLB, "in the file"}, {"png", TEX_OUT_PNG, "beside it"}, {"both", TEX_OUT_BOTH, "in it and beside it"}, {"png16", TEX_OUT_PNG16, "beside it, normals in 16 bits"}, {"dds", TEX_OUT_DDS, "beside it, packed for the graphics card"}};
    // tex.body()'s own: a face is looked at closest.
    static const struct { const char *name; double by; } PELT[] = {{"Whisker", 0.2}, {"Head", 2.0}, {"Eye", 5.}, {"Teeth", 0.8}, {"Mouth", 0.6}, {"Fur", 0.75}, {"Hair", 0.9}, {"Membrane", 0.45}, {"Horn", 1.2}, {"Claw", 2.0}, {"Shell", 1.3}}, SKIN[] = {{"Head", 3.6}, {"Eye", 5.}, {"Hair", 1.2}, {"Teeth", 0.8}, {"Mouth", 0.5}};
    BOUND(b);
    if (!star_bind(s, &b, "texture", N, COUNT(N), named, a[0], a[1])) return NULL;
    RTexture *t = NEW(RTexture, (RTexture){.span = here(s)}); Val v = got(&b, "mats"); const Val *p; size_t n = 0;
    if (!named) v = star_dict(s);
    if (v.kind != V_DICT) { star_fail(s, "texture() `mats` is what each material looks like: {\"Steel\": tex.like(\"steel\")}, not %y", v); return NULL; }
    if (star_items(s, v, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
        if (!is_text(p[i])) { star_fail(s, "texture() `mats` names materials by text"); return NULL; }
        Text shown = show(s, recipe_way_Text(), &(Text){said(p[i]).p, said(p[i]).n}); RTextMat m = {.a = said(p[i])};
        m.b.layers = call_layers(s, star_get(s, v, p[i]), call_say(s, "texture() `mats` %.*s", (int)shown.n, shown.p));
        ADD(t->mats, m);
    }
    t->size = size_of(&b, 2048);
    if (has(&b, "dense")) {
        v = got(&b, "dense");
        if (v.kind != V_DICT) { star_fail(s, "texture() `dense` is {\"Material\": 1.5}: times the usual pixels"); return NULL; }
        if (!BAD && star_items(s, v, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) {
            Text k = said(p[i]);
            if (!mat_named(&t->mats, k)) star_fail(s, "texture() `dense` names %q, which `mats` does not", k);
            double x = num(s, star_get(s, v, p[i]), "texture() `dense`");
            if (!among(x, 0.05, 8.)) star_fail(s, "texture() `dense` is from .05 to 8, not %g", x);
            ADD(t->dense, (RTextReal){k, x});
        }
    }
    t->margin = count(&b, "margin", t->size / 256 > 2 ? t->size / 256 : 2, 1);
    if (t->margin > 64) t->margin = 64;
    if (has(&b, "sets") && !BAD) t->sets = sets_of(s, got(&b, "sets"), &t->mats, t->size, t->margin);
    if (BAD) return NULL;
    if (!has(&b, "dense")) {
        if (any_holds(&t->mats, of_pelt)) { for (size_t i = 0; i < COUNT(PELT); i++) if (mat_named(&t->mats, recipe_words(PELT[i].name))) ADD(t->dense, (RTextReal){recipe_words(PELT[i].name), PELT[i].by}); }
        else if (any_holds(&t->mats, of_face)) for (size_t i = 0; i < COUNT(SKIN); i++) if (mat_named(&t->mats, recipe_words(SKIN[i].name))) ADD(t->dense, (RTextReal){recipe_words(SKIN[i].name), SKIN[i].by});
    }
    v = got(&b, "high");
    if (given(v)) {
        bool alone = held(v, &call_SOLID) != NULL;
        n = 1; p = &v;
        if (!alone && !star_a_list(s, v, "texture() `high`", &p, &n)) return NULL;
        for (size_t i = 0; i < n && !BAD; i++) {
            Val x = p[i]; const Val *q; size_t k = 0; RTextOpt mat = {0};
            if (!held(x, &call_SOLID)) {
                if (!star_a_list(s, x, "texture() `high`", &q, &k)) return NULL;
                if (!k) { star_fail(s, "texture() `high` is solids, or (solid, \"Material\")"); return NULL; }
                if (k > 1 && is_text(q[1])) mat = (RTextOpt){true, said(q[1])};
                x = q[0];
            }
            RPart o = {.shape = call_shape(s, x, "what texture() `high` holds"), .mat = mat.is ? mat.v : t->mats.n ? t->mats.p[0].a : (Text){0}, .xf = xf_none(), .uv = UV_KEPT, .uvscale = 1., .span = t->span};
            ADD(t->high, o);
        }
    }
    v = got(&b, "grain"); t->grain = v.kind == V_BOOL ? (double)v.b : real(&b, "grain", 1.);
    if (v.kind != V_BOOL && !among(t->grain, 0., 3.)) star_fail(s, "texture() `grain` is how strong the fine tiles of the materials are, 0 (none) to 3, not %g", t->grain);
    if (has(&b, "over")) t->over = call_layers(s, got(&b, "over"), "texture() `over`");
    if (BAD) return NULL;
    if (t->grain == 0.) { for (size_t i = 0; i < t->mats.n; i++) t->mats.p[i].b.layers = wholes(s, &t->mats.p[i].b.layers); t->over = wholes(s, &t->over); }
    t->auto_ = !has(&b, "size"); t->light = flag(&b, "light", false); t->plain = !flag(&b, "light", true);
    if (has(&b, "cage")) t->cage = (RRealOpt){true, above(s, real(&b, "cage", 0.), "texture() `cage`")};
    Text uv = text(&b, "uv", "auto"); t->keep = recipe_is(uv, "keep");
    if (!t->keep && !recipe_is(uv, "auto")) star_fail(s, "texture() `uv` is \"auto\" or \"keep\", not %q", uv);
    t->green = green_of(&b); t->out = out_of(&b, "glb", WAYS, COUNT(WAYS)); t->lightmap = flag(&b, "lightmap", false);
    if (!BAD && named) call_same_everywhere(s, t);
    return BAD ? NULL : t;
}

RTexture *call_texture(Star *s, const Val *a) { return call_texture_of(s, a, true); }

#define REACH(call, field, word, metres) {call, tex_reach, PARAMS(IN_##field), &(const Reach){FIELD_##field, call "()", call "() `" word "`", metres}, NULL}
static const Param IN_AO[] = {{"reach", P_ANY | P_OPT}}, IN_THIN[] = {{"reach", P_ANY | P_OPT}}, IN_EDGE[] = {{"w", P_ANY | P_OPT}}, IN_RIM[] = {{"w", P_ANY | P_OPT}}, IN_CREASE[] = {{"w", P_ANY | P_OPT}}, IN_CAVITY[] = {{"w", P_ANY | P_OPT}}, IN_PROUD[] = {{"size", P_ANY | P_OPT}}, IN_JOINT[] = {{"r", P_ANY | P_OPT}},
    WIDE[] = {{"wide", P_ANY}, {"by", P_ANY}}, NAME[] = {{"name", P_TEXT}}, WAY[] = {{"way", P_ANY}}, BALL[] = {{"at", P_ANY}, {"r", P_ANY}}, ARGS[] = {{"args", P_REST}}, RAMPED[] = {{"by", P_ANY}, {"colors", P_ANY}};
// ---- a model from outside
static RField *own_of(Star *s, Text of, RAdoptIs is) { return NEW(RField, (RField){.is = FIELD_ADOPT, .adopt = {.of = of, .is_ = is}}); }
static RLayer own_layer(Star *s, Text of, double flat) {
    RLayer l = {.color = NEW(RPaint, (RPaint){.is = PAINT_ADOPT, .adopt = {.of = of, .flat = flat, .by = .15}}), .rough = own_of(s, of, ADOPT_IS_ROUGH), .metal = own_of(s, of, ADOPT_IS_METAL)};
    RField3 lean = {{*own_of(s, of, ADOPT_IS_X), *own_of(s, of, ADOPT_IS_Y), *own_of(s, of, ADOPT_IS_Z)}};
    l.lean = NEW(RField3, lean);
    return l;
}
RLayers call_adopted(Star *s, const RTexts *files) {
    RLayers o = {0};
    // Of several in one part each has its own skin.
    for (size_t i = 0; i < files->n; i++) { RLayer l = own_layer(s, files->p[i], 1.); if (i) l.mask = own_of(s, files->p[i], ADOPT_IS_OWN); ADD(o, l); }
    return o;
}
RTexture *call_texture_usual(Star *s, RSpan span) {
    const Val none[2] = {star_tuple(s, NULL, 0), star_dict(s)};
    RTexture *t = call_texture_of(s, none, false);
    if (t) t->span = span;
    return t;
}
CALL(tex_adopt) {
    UNUSED_;
    OPTIONS(b, "tex.adopt", 1, "path", "unlit", "swap", "by", "glow");
    const Text path = text(&b, "path", "");
    if (!call_reads(s, path)) return WRONG_;
    const Val lit = got(&b, "unlit");
    RLayer l = own_layer(s, path, lit.kind == V_BOOL ? (double)lit.b : call_share(&b, "unlit", 1.));
    const Val v = got(&b, "swap"), *p; size_t n = 0;
    l.color->adopt.by = real(&b, "by", .15);
    if (!among(l.color->adopt.by, .01, 1.)) star_fail(s, "tex.adopt() `by` is how unlike a colour may be and still be swapped, .01 to 1, not %g", l.color->adopt.by);
    if (given(v)) {
        if (v.kind != V_DICT) { star_fail(s, "tex.adopt() `swap` is {\"#7a3b20\": \"#30281f\"}: a colour of the model's and the one to put there, not %y", v); return WRONG_; }
        if (star_items(s, v, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(l.color->adopt.swap, ((RAdoptSwap){call_color(s, p[i], "tex.adopt() `swap`"), call_color(s, star_get(s, v, p[i]), "tex.adopt() `swap`")}));
    }
    if (flag(&b, "glow", false)) l.glow = NEW(RPaint, (RPaint){.is = PAINT_ADOPT, .adopt = {.of = path, .by = .15, .glow = true}});
    if (BAD) return WRONG_;
    RLayers o = {0};
    ADD(o, l);
    return call_mat(s, o);
}
/// Light with nothing behind it: lines across it as a projector draws them, or a net of cells, its edges brighter.
CALL(tex_hologram) {
    UNUSED_;
    OPTIONS(b, "tex.hologram", 0, "color", "line", "edge", "faint", "cells", "seed");
    const D3 c = has(&b, "color") ? call_color(s, got(&b, "color"), "tex.hologram() `color`") : d3(.04, .57, 1.);
    const double cells = has(&b, "cells") ? call_above(&b, "cells", .15) : 0., line = call_above(&b, "line", .012), edge = call_above(&b, "edge", .002), faint = real_from(&b, "faint", .2, 0., 1.);
    if (cells > 0. && has(&b, "line")) star_fail(s, "tex.hologram() has `line` and `cells`: lines across it or a net, not both");
    if (BAD) return WRONG_;
    const uint32_t seed = count(&b, "seed", 1, 0);
    // Bright on its lines, or on the walls between its cells.
    RField wave = {.is = FIELD_WAVE, .wave = {kept(s, (RField){.is = FIELD_AXIS, .axis = 2}), line}}, rim = {.is = FIELD_RIM, .rim = edge};
    RField drawn = cells > 0. ? stepped(s, noise(PATTERN_KIND_CRACKS, cells, seed), .22, .04) : stepped(s, wave, .35, .8);
    RField lit = plus(s, plus(s, times(s, drawn, .55), rim), number(faint * .5)), there = plus(s, plus(s, times(s, drawn, .5), rim), number(faint));
    const D3 white = d3(c.c[0] + (1. - c.c[0]) * .8, c.c[1] + (1. - c.c[1]) * .8, c.c[2] + (1. - c.c[2]) * .8);
    RLayers o = {0};
    ADD(o, (RLayer){.color = one(s, d3(.004, .008, .010)), .rough = kept(s, number(.9)), .metal = kept(s, number(0.)), .glow = ramp(s, stepped(s, lit, 0., 1.35), (const D3[]){d3(0., 0., 0.), c, white}, 3),
        .alpha = kept(s, stepped(s, there, 0., 1.)), .like = {true, recipe_words("hologram")}});
    return call_mat(s, o);
}
/// A picture of one's own on a thing: a poster, a sign, what a screen shows. Its clear places show what is under it.
CALL(tex_picture) {
    UNUSED_;
    OPTIONS(b, "tex.picture", 3, "path", "at", "size", "up", "dir", "deep", "rough", "metal", "glow", "what");
    const Text path = text(&b, "path", ""); const Val v = got(&b, "size"); RAdoptLaid l = {.at = three(&b, "at", d3(0., 0., 0.)), .up = three(&b, "up", d3(0., 0., 1.))};
    if (!call_reads_picture(s, path)) return WRONG_;
    if (!given(v)) star_fail(s, "tex.picture() needs size=, how wide it is in metres, or (wide, high) to draw it out to that");
    else if (numeric(v)) l.size.c[0] = num(s, v, "size"); else { l.size = vec2(s, v, "tex.picture() `size`"); if (!BAD && !(l.size.c[1] > 0.)) star_fail(s, "tex.picture() `size` should be above zero"); }
    if (!BAD && !(l.size.c[0] > 0.)) star_fail(s, "tex.picture() `size` should be above zero");
    if (has(&b, "dir")) l.dir = (RD3Opt){true, vec3(s, got(&b, "dir"), "tex.picture() `dir`")};
    l.deep = call_above(&b, "deep", most(l.size.c[0], l.size.c[1]) / 2.);
    const bool lit = flag(&b, "glow", false);
    const RAdoptLaidOpt laid = {true, l};
    if (has(&b, "what")) {
        // A stencil: what it shows as a number, for another layer's mask, height or colour.
        const Text what = text(&b, "what", ""); const RField light = {.is = FIELD_ADOPT, .adopt = {.laid = laid, .of = path, .is_ = ADOPT_IS_LIGHT}}, there = {.is = FIELD_ADOPT, .adopt = {.laid = laid, .of = path, .is_ = ADOPT_IS_OWN}};
        if (!recipe_is(what, "light") && !recipe_is(what, "dark") && !recipe_is(what, "there")) STOP("tex.picture() `what` is \"light\" (1 where it is white), \"dark\" (1 where it is black) or \"there\" (1 where it is not clear), a number for a mask; not %q", what);
        return BAD ? WRONG_ : call_new_field(s, recipe_is(what, "light") ? light : recipe_is(what, "there") ? there : both(s, FIELD_HOW_SUB, there, light));
    }
    RPaint *shown = NEW(RPaint, (RPaint){.is = PAINT_ADOPT, .adopt = {.laid = laid, .of = path, .by = .15, .glow = lit}});
    RLayer o = {.mask = NEW(RField, (RField){.is = FIELD_ADOPT, .adopt = {.laid = laid, .of = path, .is_ = ADOPT_IS_OWN}})};
    // A screen that is off is all but black: what it shows is its light.
    if (lit) { o.color = one(s, d3(.004, .004, .005)); o.glow = shown; } else o.color = shown;
    o.rough = share_at(&b, "rough"); o.metal = share_at(&b, "metal");
    if (!o.rough) o.rough = NEW(RField, (RField){.is = FIELD_NUM, .num = lit ? .12 : .55});
    if (!o.metal) o.metal = NEW(RField, (RField){.is = FIELD_NUM, .num = 0.});
    if (BAD) return WRONG_;
    RLayers all = {0};
    ADD(all, o);
    return call_new_layers(s, all);
}
CALL(tex_adopted) {
    UNUSED_;
    OPTIONS(b, "tex.adopted", 2, "path", "what", "by");
    const Text path = text(&b, "path", ""), what = text(&b, "what", "own");
    RFieldAdopt f = {.of = path, .by = real(&b, "by", .15)};
    if (!call_reads(s, path)) return WRONG_;
    if (what.n && what.p[0] == '#') { f.is_ = ADOPT_IS_NEAR; f.to = call_color(s, star_text(s, what), "tex.adopted() `what`"); }
    else if (recipe_is(what, "own")) f.is_ = ADOPT_IS_OWN;
    else if (recipe_is(what, "rough")) f.is_ = ADOPT_IS_ROUGH;
    else if (recipe_is(what, "metal")) f.is_ = ADOPT_IS_METAL;
    else star_fail(s, "tex.adopted() `what` is \"own\" (1 on the model's own skin, 0 on what is new), \"rough\", \"metal\", or a colour of it such as \"#7a3b20\", not %q", what);
    if (!among(f.by, .01, 1.)) star_fail(s, "tex.adopted() `by` is how unlike a colour may be and still count, .01 to 1, not %g", f.by);
    return call_new_field(s, (RField){.is = FIELD_ADOPT, .adopt = f});
}

// ---- what is printed
static RPrint print_of(Bound *b) {
    Star *s = b->s; RPrint o = {.kind = text(b, "kind", ""), .size = {{.1, .1}}, .fold = real(b, "fold", 0.), .age = has(b, "age") ? call_share(b, "age", 0.) : 0., .seed = (uint32_t)(call_seeded(b) % 0xffffffffu)};
    Val v = got(b, "words"); const Val *p; size_t n = 0; const char *all[80]; size_t k = 0;
    if (BAD) return o;
    while (litho_name(k) && k < COUNT(all)) { all[k] = litho_name(k); k++; }
    if (!litho_is((LithoWord){o.kind.p, o.kind.n})) {
        const char *near = star_nearest(s, o.kind, all, k);
        if (near) star_fail(s, "%s is one of %t, not %q; did you mean %q?", call_what(b, "kind"), call_listed(s, all, k), o.kind, recipe_words(near)); else star_fail(s, "%s is one of %t, not %q", call_what(b, "kind"), call_listed(s, all, k), o.kind);
        return o;
    }
    if (is_text(v)) ADD(o.words, said(v));
    else if (given(v) && v.kind != V_NONE && star_a_list(s, v, call_what(b, "words"), &p, &n)) for (size_t i = 0; i < n && !BAD; i++) { if (is_text(p[i])) ADD(o.words, said(p[i])); else star_fail(s, "%s is a list of texts, not %y", call_what(b, "words"), p[i]); }
    if (o.words.n > 16) star_fail(s, "%s is at most 16 texts, not %i", call_what(b, "words"), (int64_t)o.words.n);
    v = got(b, "inks"); n = 0;
    if (is_text(v)) ADD(o.inks, call_color(s, v, call_what(b, "inks")));
    else if (given(v) && v.kind != V_NONE && star_a_list(s, v, call_what(b, "inks"), &p, &n)) for (size_t i = 0; i < n && i < 4 && !BAD; i++) ADD(o.inks, call_color(s, p[i], call_what(b, "inks")));
    if (has(b, "size")) o.size = vec2(s, got(b, "size"), call_what(b, "size"));
    for (int i = 0; i < 2; i++) if (!BAD && !among(o.size.c[i], .001, 20.)) star_fail(s, "%s is (across, up) of the paper in metres, each .001 to 20, not %g", call_what(b, "size"), o.size.c[i]);
    if (!among(o.fold, 0., 1.)) star_fail(s, "%s is how much of a front and a side the front is, 0 to 1, not %g", call_what(b, "fold"), o.fold);
    return o;
}
/// `tex.print()`: a layer in the print's own colours, nothing where the paper is bare; `tex.printed()`: that alone as a field, 1 where there is ink.
CALL(tex_print) {
    (void)self;
    const bool layer = !of->more;
    OPTIONS(b, layer ? "tex.print" : "tex.printed", 1, "kind", "words", "inks", "size", "fold", "seed", "age", "rough", "metal", "raised", "glow");
    const RPrint a_ = print_of(&b);
    const RField cover = {.is = FIELD_PRINT, .print = a_};
    if (BAD) return WRONG_;
    if (!layer) return call_new_field(s, cover);
    RPaint *ink = NEW(RPaint, (RPaint){.is = PAINT_PRINT, .print = a_});
    RLayer l = {.color = ink, .mask = NEW(RField, cover), .rough = NEW(RField, (RField){.is = FIELD_NUM, .num = call_share(&b, "rough", .5)}), .metal = NEW(RField, (RField){.is = FIELD_NUM, .num = call_share(&b, "metal", 0.)})};
    if (flag(&b, "glow", false)) l.glow = ink;
    if (has(&b, "raised")) l.height = NEW(RField, (RField){.is = FIELD_NUM, .num = real(&b, "raised", 0.)});
    RLayers o = {0};
    if (BAD) return WRONG_;
    ADD(o, l);
    return call_mat(s, o);
}

/// Those that lay one stuff on another are above this part (star_cover.rs).
CALL(tex_over) { return help(s)->tex_over ? help(s)->tex_over(s, self, a, of) : call_later(s, "tex.over"); }
CALL(tex_water) { return help(s)->tex_water ? help(s)->tex_water(s, self, a, of) : call_later(s, "tex.water"); }
CALL(tex_cover) { return help(s)->tex_cover ? help(s)->tex_cover(s, self, a, of) : call_later(s, "tex.cover"); }
const Native call_TEXS[] = {TAKES("noise", tex_noise), REACH("ao", AO, "reach", 0.1), REACH("edge", EDGE, "w", 0.004), REACH("rim", RIM, "w", 0.001), REACH("crease", CREASE, "w", 0.002), REACH("cavity", CAVITY, "w", 0.01), REACH("thin", THIN, "reach", 0.02), REACH("proud", PROUD, "size", 0.012),
    {"raised", tex_raised, PARAMS(WIDE), NULL, NULL}, {"sunk", tex_sunk, PARAMS(WIDE), NULL, NULL}, TAKES("axis", tex_axis), {"facing", tex_facing, PARAMS(WAY), NULL, NULL}, {"toward", tex_toward, PARAMS(AB), NULL, NULL}, {"ball", tex_ball, PARAMS(BALL), NULL, NULL},
    {"room", tex_room, PARAMS(AB), NULL, NULL}, TAKES("line", tex_line), TAKES("stitch", tex_stitch), TAKES("seam", tex_seam), TAKES("inlay", tex_inlay), TAKES("stamp", tex_stamp), TAKES("marks", call_marks), TAKES("strokes", call_strokes), TAKES("paint", call_paint), TAKES("between", call_between), TAKES("cause", call_cause), REACH("joint", JOINT, "r", 0.01), TAKES("punch", call_punch), TAKES("seen", call_seen), TAKES("own", call_own), TAKES("coat", call_coated), TAKES("margin", call_margin), TAKES("runs", call_runs), TAKES("round", call_round), TAKES("ornament", tex_ornament), TAKES("engrave", tex_engrave), {"part", tex_part, NULL, 0, NULL, NULL},
    {"mark", tex_mark, PARAMS(NAME), NULL, NULL}, {"min", tex_many, PARAMS(ARGS), NULL, NULL}, {"max", tex_many, PARAMS(ARGS), NULL, NULL}, {"ramp", tex_ramp, PARAMS(RAMPED), NULL, NULL}, TAKES("layer", tex_layer), {"mat", tex_mat, PARAMS(ARGS), NULL, NULL}, TAKES("like", tex_like), TAKES("age", tex_age),
    TAKES("tile", tex_tile), TAKES("decal", call_decal), TAKES("over", tex_over), TAKES("water", tex_water), TAKES("cover", tex_cover), TAKES("adopt", tex_adopt), TAKES("adopted", tex_adopted), TAKES("picture", tex_picture), TAKES("hologram", tex_hologram), TAKES("print", tex_print), {"printed", tex_print, call_OPTIONS, 2, "field", NULL}};
const size_t call_N_TEXS = COUNT(call_TEXS);
