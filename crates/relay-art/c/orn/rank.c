#include "orn/in.h"

const Family RANK_FAMILIES[8] = {
    // its name, the medallion, what grows round that, the band of the great plates, the quiet one, the shape of the field
    {"acanthus", "rose", "filigree", "vine", "beads", "drop"},
    {"sun", "sun", "filigree", "arches", "beads", "round"},
    {"lily", "lily", "filigree", "leaves", "dots", "ogee"},
    {"rose", "rose", "vine", "leaves", "beads", "four"},
    {"knot", "knot", "knot", "knot", "rope", "lozenge"},
    {"star", "star", "lattice", "chevron", "dots", "round"},
    {"moon", "moon", "vine", "wave", "beads", "round"},
    {"cross", "cross", "vine", "lozenge", "rope", "four"},
};
const Family *rank_family(const char *name) {
    for (int i = 0; i < 8; i++) if (is(RANK_FAMILIES[i].name, name)) return &RANK_FAMILIES[i];
    return NULL;
}

static float sign(float x) { return x != x ? x : copysignf(1.f, x); }
V2s rank_field(Mem *mem, const char *kind, V2 at, float w, float h) {
    enum { N = 160 };
    V2s out = {0};
    for (int i = 0; i < N; i++) {
        float t = (float)i / (float)N, a = t * ORN_TAU - ORN_PI / 2.f, s = sinf(a), c = cosf(a);
        V2 p = v2(c, s);
        if (is(kind, "drop")) {
            // Broad above, drawn to a point below.
            float k = s < 0.f ? powf(mostf(1.f + s, 0.f), 0.72f) : sqrtf(mostf(1.f - sq(s * 0.98f), 0.f));
            p.c[0] = sign(c) * k * (fabsf(c) < 1e-6f ? 0.f : 1.f);
        } else if (is(kind, "ogee")) {
            // Points above and below, its sides swung out.
            float k = powf(1.f - fabsf(s), 0.60f) * (1.f + 0.22f * sinf(fabsf(s) * ORN_PI));
            p.c[0] = sign(c) * leastf(k, 1.f);
        } else if (is(kind, "lozenge")) { float k = fabsf(c) + fabsf(s); p = v2(c / k, s / k); }
        else if (is(kind, "four")) {
            float k = 0.80f + 0.20f * powf(fabsf(cosf(4.f * a)), 0.6f) * (cosf(4.f * a) > 0.f ? 1.f : -0.35f);
            p = v2(c * k, s * k);
        }
        PUSH(mem, out, add2(at, v2(p.c[0] * w, p.c[1] * h)));
    }
    return out;
}

/// The middle of a panel at one height, and how far it is from there to its edge.
static float row(const Panel *p, float y, float *wide) {
    float at = panel_mid(p), most = 0.f;
    for (int i = 0; i <= 64; i++) {
        float x = p->lo.c[0] + (p->hi.c[0] - p->lo.c[0]) * (float)i / 64.f, d = panel_deep(p, v2(x, y));
        if (d > most + 1e-6f) { at = x; most = d; }
    }
    *wide = most;
    return at;
}

/// Whether it is long and draws in to one end, as a blade does; `low`: its broad end is the lower one.
static bool tapers(const Panel *p, bool *low) {
    V2 size = sub2(p->hi, p->lo);
    if (size.c[1] < size.c[0] * 7.f) return false;
    float a, b;
    row(p, p->lo.c[1] + size.c[1] * 0.12f, &a);
    row(p, p->lo.c[1] + size.c[1] * 0.86f, &b);
    *low = a > b * 1.12f;
    return *low || b > a * 1.12f;
}

/// The field of such a panel: from close by its broad end over `share` of its length, `gap` in from its edges, run out to a point.
/// Counter-clockwise, and where its point is and how wide it was.
bool rank_blade(Mem *mem, const Panel *p, float gap, float share, V2s *out, V2 *tip, float *wide) {
    enum { N = 140 };
    bool low;
    if (!tapers(p, &low)) return false;
    V2 size = sub2(p->hi, p->lo), at[N + 1];
    float half[N + 1], from = size.c[0] * 0.42f, to = size.c[1] * share, most = 0.f;
    // Its point is some widths long.
    float point = leastf(size.c[0] * 2.6f, (to - from) * 0.4f);
    for (int i = 0; i <= N; i++) {
        float d = from + (to - from) * (float)i / (float)N, e = mostf(d, size.c[0] * 0.62f), across;
        float x = row(p, low ? p->lo.c[1] + e : p->hi.c[1] - e, &across), u = mostf((d - (to - point)) / point, 0.f);
        // Drawn in, swung out once more and then to its point; its corners by the guard taken off.
        float s = sinf(u * ORN_PI * 2.f), k = powf(mostf(1.f - u, 0.f), 0.75f) * (1.f - 0.30f * mostf(s, 0.f) + 0.26f * fabsf(leastf(s, 0.f)));
        float c = size.c[0] * 0.10f, near = mostf(1.f - (d - from) / c, 0.f), off = c * (1.f - sqrtf(mostf(1.f - near * near, 0.f)));
        at[i] = v2(x, low ? p->lo.c[1] + d : p->hi.c[1] - d);
        half[i] = mostf((across - gap) * k - off, 0.f);
        most = mostf(most, half[i]);
    }
    if (most < gap * 0.6f) return false;
    V2s l = {0};
    SIZED(mem, l, 2 * N + 1);
    for (int i = 0; i <= 2 * N; i++) {
        int k = i <= N ? i : 2 * N - i;
        AT(l, low ? i : 2 * N - i) = v2(i <= N ? at[k].c[0] + half[k] : at[k].c[0] - half[k], at[k].c[1]);
    }
    *out = l; *tip = at[N]; *wide = most;
    return true;
}

void rank_which(Lames all, Rank *out) {
    uint32_t last = 0;
    size_t main = 0;
    bool lames = false;
    for (size_t i = 0; i < all.n; i++) if (all.p[i].lame > last) last = all.p[i].lame;
    for (size_t i = 0; i < all.n; i++) {
        lames |= all.p[i].lame != last;
        if (rank(all.p[i].size) > rank(AT(all, main).size)) main = i;
    }
    for (size_t i = 0; i < all.n; i++) out[i] = !lames || i == main ? RANK_MAIN : all.p[i].lame == last ? RANK_EDGE : RANK_LAME;
}

// ---- what a panel gets
static Words words(Mem *mem, const char *a, const char *b, const char *c) {
    Words w = {0};
    PUSH(mem, w, a);
    if (b) PUSH(mem, w, b);
    if (c) PUSH(mem, w, c);
    return w;
}
/// "line" and nothing else.
static bool one_line(const Words *w) { return w->n == 1 && is(w->p[0], "line"); }

/// A blade's field: how far in from its edges, and over how much of its length.
static void by_the_guard(Design *o, float deep, float line) { o->field = "blade"; o->field_w = (double)mostf(deep * 0.24f, line * 2.5f); o->field_h = 0.36; }

/// How far in a border goes.
static float rim(const Design *o, float line, float wide) {
    float s = 0.f;
    for (size_t i = 0; i < o->border.n; i++) s += (is(o->border.p[i], "line") ? line : wide) + mostf(line * 0.65f, 1e-4f);
    return (float)o->gap + s;
}

static Design ranked(Mem *mem, const Design *d, const Panel *p, float share, float room) {
    Design o = *d;
    const Family *f = d->family ? rank_family(d->family) : NULL;
    if (!f) return o;
    float deep;
    panel_heart(p, &deep);
    V2 size = sub2(p->hi, p->lo);
    // Smaller on a smaller plate, but not as much smaller as that is.
    float k = withinf(sqrtf(withinf(room, 0.f, 1.f)), 0.55f, 1.f);
    o.line = most(d->line * (double)mostf(k, 0.75f), d->line * 0.6);
    o.size = d->size * (double)k; o.wide = d->wide * (double)k; o.gap = d->gap * (double)k;
    o.fill = o.centre = o.family = NULL;
    float line = (float)o.line, wide = (float)o.wide;
    bool own = d->border.n && !one_line(&d->border), low;
    if (!own && tapers(p, &low) && deep > line * 5.f) {
        // A blade has its work by the guard, and is plain steel from there on.
        o.border.n = 0;
        by_the_guard(&o, deep, line);
        o.fill = f->fill; o.centre = f->centre;
        o.size = most((double)(deep * 1.5f), o.line * 8.);
        return o;
    }
    if (!own && size.c[1] > size.c[0] * 20.f && deep > line * 3.f && deep <= wide * 1.7f) {
        // The groove of a blade: one band runs down it, finer than on a plate, and its walls are the border.
        o.border.n = 0;
        o.line = (double)leastf(line, deep * 0.11f);
        o.gap = (double)(deep * 0.05f);
        o.spine = f->band; o.spine_wide = (double)(deep * 1.66f);
        return o;
    }
    bool great = share > 0.45f && room > 0.55f;
    if (great && deep > wide * 2.4f) {
        if (!own) o.border = words(mem, "line", f->band, "line");
        float left = deep - rim(&o, line, wide);
        if (left > line * 14.f) {
            // Its field: two thirds of what is left, half as tall again where there is room for that.
            float w = mostf(left * 0.72f, line * 12.f), h = leastf(w * (is(f->field, "drop") || is(f->field, "ogee") ? 1.45f : 1.0f), size.c[1] * 0.36f);
            o.field = f->field; o.field_w = (double)w; o.field_h = (double)h;
            o.fill = f->fill; o.centre = f->centre;
            o.round = (double)(w * 0.40f);
            o.size = most((double)(w * 0.55f), o.line * 8.);
        }
    } else if (deep > wide * 1.7f) {
        if (!own) o.border = words(mem, "line", f->quiet, "line");
        float left = deep - rim(&o, line, wide);
        if (size.c[1] > size.c[0] * 1.5f && left > wide * 1.3f) {
            // A long one has a band down its middle.
            o.spine = f->band; o.spine_wide = (double)leastf(wide * 1.25f, left * 0.8f);
        } else if (left > wide * 1.1f) {
            o.centre = f->centre;
            o.round = (double)leastf(left * 0.55f, wide * 1.8f);
        }
    } else if (!own && size.c[1] > size.c[0] * 5.f && deep > line * 5.f) {
        // Narrow and long, as a guard's face is: its band, small, between two lines. Beads or a line alone are no engraving.
        o.border = words(mem, "line", NULL, NULL);
        float left = deep - rim(&o, line, wide);
        o.line = (double)leastf(line, left * 0.16f);
        o.spine = f->band; o.spine_wide = (double)(left * 1.7f);
    } else if (deep > wide * 0.85f) {
        if (own) {
            const char *one = d->border.p[0];
            for (size_t i = d->border.n; i--;) if (!is(d->border.p[i], "line")) one = d->border.p[i];
            o.border = words(mem, one, NULL, NULL);
        } else o.border = words(mem, "line", f->quiet, NULL);
        o.wide = most((double)leastf(deep * 0.55f, wide * 0.62f), o.line * 3.5);
    } else o.border = words(mem, "line", NULL, NULL);
    return o;
}

/// A plate is small whose area is less than this much of the greatest one of its stuff.
#define SMALL 0.2f

// No border on a lame between others, no medallion on two panels of a piece: where every plate has one, none is looked at. A fill
// that was asked for goes on all, but on a blade keeps to the field by its guard: from end to end it is a ribbon, and no steel is seen.
bool rank_of(Mem *mem, const Design *d, const Panel *panel, float share, float room, Rank which, Design *out) {
    bool ranks = d->family, low, line = false;
    Design o = ranks ? ranked(mem, d, panel, share, room) : *d;
    if (which != RANK_MAIN) { o.centre = o.field = NULL; if (ranks) o.fill = NULL; }
    if (which == RANK_LAME && !d->every) { o.border.n = 0; o.spine = NULL; }
    // Of a border of several bands a small plate has the lines alone: beads round every lame and finger, and it all looks stamped.
    for (size_t i = 0; i < o.border.n; i++) line |= is(o.border.p[i], "line");
    if (!ranks && !d->every && share < SMALL && line) o.border = words(mem, "line", NULL, NULL);
    float deep;
    panel_heart(panel, &deep);
    if (!ranks && !d->every && !d->field && d->fill && !is(d->fill, "plain") && tapers(panel, &low) && deep > (float)d->line * 5.f) {
        if (one_line(&d->border)) o.border.n = 0;
        by_the_guard(&o, deep, (float)d->line);
    }
    *out = o;
    return o.border.n || o.fill || o.centre || o.spine;
}
