// src/star_panel.rs in C: `f.panel(...)` and `f.cord(...)`, pieces laid on a body inside an outline, or along a line.
#include "call/figure.h"

const char *const call_LAID[14] = {"name", "mat", "outline", "trim", "both", "out", "thick", "rim", "inset", "layers", "step", "stiff", "fine", "on"};
const char *const call_CORD[7] = {"mat", "lines", "wide", "high", "both", "fine", "on"};

/// A line through places, its corners where a place ends in "!"; back to where it began when `round`.
RReal6Bools call_drawn(Star *s, const RFigureRecipe *f, const RTexts *places, bool round, const char *what) {
    Mem *m = store(s)->m; CallCorners all = {0}; RReal6Bools out = {0}; bool any = false; size_t first = 0;
    for (size_t i = 0; i < places->n; i++) {
        Text t = places->p[i]; CallCorner c = {0};
        if (t.n && t.p[t.n - 1] == '!') { t.n--; c.corner = true; }
        if (!call_line_at(s, &f->bones, t, &c.p)) return out;
        if (c.corner && !any) first = i;
        any |= c.corner;
        ADD(all, c);
    }
    if (all.n < (round ? 3 : 2)) { star_fail(s, "%s goes through %s places or more", what, round ? "three" : "two"); return out; }
    if (!round || any) {
        // From corner to corner, each stretch smooth by itself.
        if (round) {
            CallCorners whole_ = {0};
            for (size_t i = 0; i <= all.n; i++) ADD(whole_, AT(all, (first + i) % all.n));
            all = whole_;
        }
        for (size_t from = 0, to; from + 1 < all.n; from = to) {
            CallLooked run = {0};
            for (to = from + 1; to + 1 < all.n && !AT(all, to).corner;) to++;
            call_line_through(m, &AT(all, from), to - from + 1, &run);
            size_t skip = out.n > 0;
            if (out.n) AT(out, out.n - 1).b = AT(all, from).corner;
            for (size_t i = skip; i < run.n; i++) ADD(out, (RReal6Bool){AT(run, i), false});
        }
        if (round) { AT(out, 0).b = true; AT(out, out.n - 1).b = true; }
        return out;
    }
    // No corner: smooth where it closes too. The two stretches before the first place and after the last are only there to lead in and out.
    size_t n = all.n, a = 0, b = 0; CallCorners past = {0}; CallLooked run = {0};
    for (size_t i = 0; i < n + 5; i++) ADD(past, AT(all, (i + n - 2) % n));
    call_line_through(m, past.p, past.n, &run);
    for (size_t i = 0; i < 2 + n; i++) {
        CallLooked one = {0};
        call_line_through(m, &AT(past, i), 2, &one);
        b += one.n - 1;
        if (i < 2) a = b;
    }
    for (size_t i = a; i <= (b < run.n - 1 ? b : run.n - 1); i++) ADD(out, (RReal6Bool){AT(run, i), false});
    return out;
}
/// Lines as f.line(), f.ring() and f.seams() give them, or one line's places.
RReal6BoolsList call_body_lines(Star *s, const RFigureRecipe *f, Val v, bool round, const char *what) {
    RReal6BoolsList out = {0}; const Val *p; size_t n = 0, texts = 0; RTexts places = {0};
    if (BAD) return out;
    if (is_text(v)) { star_fail(s, "%s is a list of places, or lines of f.line(), f.ring() or f.seams(), not %q", what, said(v)); return out; }
    if (!star_a_list(s, v, what, &p, &n)) return out;
    for (size_t i = 0; i < n; i++) if (is_text(p[i])) { texts++; ADD(places, said(p[i])); }
    if (texts == n) { ADD(out, call_drawn(s, f, &places, round, what)); return out; }
    RLines way = call_lines(s, v, what);
    for (size_t i = 0; i < way.a.n && !BAD; i++) {
        RReal6Bools l = {0};
        for (size_t k = 0; k < AT(way.a, i).n; k++) {
            const RLineOn *o = &AT(AT(way.a, i), k);
            if (o->is != LINE_ON_OUT) { star_fail(s, "%s: %t says no way out of the body; name a place of it, such as \"spine_03@20\"", what, show(s, recipe_way_D3(), &o->near)); return out; }
            ADD(l, (RReal6Bool){{{o->out.a.c[0], o->out.a.c[1], o->out.a.c[2], o->out.b.c[0], o->out.b.c[1], o->out.b.c[2]}}, false});
        }
        ADD(out, l);
    }
    return out;
}
static double metres(Star *s, double v, double from, double to, const char *what) { if (!BAD && !among(v, from, to)) star_fail(s, "%s is in metres, %g to %g, not %g", what, from, to, v); return v; }
static RReal6Bools across(Star *s, const RReal6Bools *l) {
    RReal6Bools o = {0};
    for (size_t i = 0; i < l->n; i++) { RReal6Bool p = l->p[i]; p.a.c[0] = -p.a.c[0]; p.a.c[3] = -p.a.c[3]; ADD(o, p); }
    return o;
}
void call_panel(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; RPanelRecipe one = {.span = at};
    one.outline = call_body_lines(s, f, got(b, "outline"), true, "panel() `outline`");
    one.trim = maybe_text(b, "trim");
    one.thick = metres(s, real(b, "thick", 0.0025), 0.0003, 0.05, "panel() `thick`");
    one.rim = metres(s, real(b, "rim", one.trim.is ? 0.004 : 0.), 0., 0.03, "panel() `rim`");
    uint32_t layers = count(b, "layers", 1, 1); double step = metres(s, real(b, "step", 0.012), 0.001, 0.2, "panel() `step`");
    if (layers > 8) star_fail(s, "panel() `layers` is 8 at most");
    one.on = maybe_text(b, "on"); one.name = text(b, "name", ""); one.mat = text(b, "mat", "");
    one.inset = metres(s, real(b, "inset", 0.), 0., 0.3, "panel() `inset`"); one.out = real(b, "out", 0.0005); one.stiff = real(b, "stiff", 0.5);
    one.fine = metres(s, real(b, "fine", 0.007), 0.002, 0.05, "panel() `fine`");
    bool two = flag(b, "both", false);
    if (BAD) return;
    for (int side = 0; side <= two; side++) {
        RPanelRecipe p = one;
        if (two) p.name = SAY("%.*s_%s", TX(one.name), side ? "r" : "l");
        if (side) { p.outline = (RReal6BoolsList){0}; for (size_t i = 0; i < one.outline.n; i++) ADD(p.outline, across(s, &AT(one.outline, i))); }
        for (uint32_t k = 0; k < layers; k++) { RPanelRecipe q = p; if (k) q.name = SAY("%.*s_%u", TX(p.name), k + 1); q.inset = p.inset + step * (double)k; ADD(f->panels, q); }
    }
}
void call_cord(RFigureRecipe *f, Bound *b, RSpan at) {
    Star *s = b->s; double wide_ = metres(s, real(b, "wide", 0.005), 0.001, 0.08, "cord() `wide`"), high = metres(s, real(b, "high", wide_ * 0.5), 0.0003, 0.03, "cord() `high`");
    double fine = metres(s, real(b, "fine", within(wide_ * 1.4, 0.004, 0.012)), 0.002, 0.05, "cord() `fine`"); Text mat = text(b, "mat", "");
    RReal6BoolsList all = call_body_lines(s, f, got(b, "lines"), false, "cord() `lines`");
    bool two = flag(b, "both", false); RTextOpt on = maybe_text(b, "on");
    if (BAD) return;
    // Each by itself: two that cross lie one over the other.
    for (size_t i = 0; i < all.n; i++) for (int side = two; side >= 0; side--) {
        RPanelRecipe p = {.on = on, .name = SAY("%.*s_cord", TX(mat)), .mat = mat, .along = {true, wide_}, .thick = high, .stiff = 0.2, .fine = fine, .span = at};
        ADD(p.outline, side ? across(s, &AT(all, i)) : AT(all, i));
        ADD(f->panels, p);
    }
}
