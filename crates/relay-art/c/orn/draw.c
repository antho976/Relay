#include "orn/in.h"

const char *const ORN_LAID[3] = {"mark:lay.u", "mark:lay.v", "mark:lay.n"};

Design orn_usual(Mem *mem) {
    Design d = {.fill = "filigree", .line = 0.0016, .size = 0.05, .wide = 0.012, .gap = 0.004, .high = -1., .seed = 1};
    PUSH(mem, d.border, "line");
    return d;
}

/// What tells how far the ground is cut down at each place: the bands, the field, or all of it.
typedef struct {
    Drawn *d;
    const Panel *panel, *kept;
    bool full, bands, spined, crowned;
    float first, last, spine, crown, round;
    V2 crown_at, heart;
} Ground;
static void cut_ground(void *of, size_t from, size_t to) {
    const Ground *g = of;
    Drawn *d = g->d;
    size_t w = d->n[0];
    float mid = panel_mid(g->panel), *out = SPAN(d->ground, from, to - from);
    for (size_t i = from; i < to; i++) {
        V2 p = add2(d->lo, v2((float)(i % w) * d->cell, (float)(i / w) * d->cell));
        float deep = panel_deep(g->panel, p), v = -d->reach;
        if (g->full) v = mostf(v, deep - g->first);
        else if (g->bands) v = mostf(v, leastf(deep - g->first, g->last - deep));
        if (g->spined) v = mostf(v, leastf(g->spine - fabsf(p.c[0] - mid), deep - g->last));
        if (g->crowned) v = mostf(v, g->crown - len2(sub2(p, g->crown_at)));
        if (g->kept) v = mostf(v, panel_deep(g->kept, p));
        else if (g->round > 0.f) v = mostf(v, g->round - len2(sub2(p, g->heart)));
        out[i - from] = withinf(v, -d->reach, d->reach);
    }
}

/// Takes away what is not within the bands, or lies on the medallion.
typedef struct { Drawn *d; const Panel *room; float inner, round; V2 heart; } Trim;
static void trim(void *of, size_t from, size_t to) {
    const Trim *g = of;
    Drawn *d = g->d;
    size_t w = d->n[0];
    float *off = SPAN(d->off, from, to - from), *crest = SPAN(d->crest, from, to - from);
    for (size_t i = from; i < to; i++) {
        V2 p = add2(d->lo, v2((float)(i % w) * d->cell, (float)(i / w) * d->cell));
        float over = g->inner - panel_deep(g->room, p);
        if (g->round > 0.f) over = mostf(over, g->round - len2(sub2(p, g->heart)));
        if (!(over > off[i - from])) continue;
        off[i - from] = leastf(over, d->reach);
        if (over > 0.f) crest[i - from] = 0.f;
    }
}

Drawn orn_draw(Mem *mem, const Design *d, const Panel *panel, float cell, Strokes *lines, bool *whole, unsigned threads) {
    Mem own;
    mem_open(&own);
    float half = (float)d->line / 2.f, gap = mostf(half * 1.3f, cell * 1.5f);
    V2 size = sub2(panel->hi, panel->lo);
    float longest = mostf(size.c[0], size.c[1]);
    // No more than a picture of 3000 by 3000 holds.
    cell = mostf(cell, longest / 3000.f);
    float reach = mostf(half * 8.f, cell * 4.f);
    Drawn out = ink_new(mem, sub2(panel->lo, v2(cell * 2.f, cell * 2.f)), add2(panel->hi, v2(cell * 2.f, cell * 2.f)), cell, reach);
    // What is asked for has to live as long as its strokes are used; without a list to put them in that is here.
    Mem *keep = lines ? mem : &own;
    Strokes s = {0};
    // ---- along the edge
    float deep;
    V2 heart = panel_heart(panel, &deep);
    float rim = leastf((float)d->gap, deep * 0.16f), first = rim;
    // On a narrow lame a border keeps to its edges: a quarter of its width, and none that would be under 6 mm, but the line along it.
    size_t ruled = 0, asked = d->border.n;
    for (size_t k = 0; k < asked; k++) ruled += is(d->border.p[k], "line");
    // With its lines and what is between them it leaves a tenth of the way to the middle bare, as far as those 6 mm let it.
    float beside = rim + (float)ruled * half * 2.f + (float)(asked ? asked - 1 : 0) * gap;
    // A finger's scale is small every way, and has the line alone.
    bool small = longest < 0.062f || (deep < 0.022f && longest < 0.13f && leastf(size.c[0], size.c[1]) < 0.05f);
    float wide = (float)d->wide, band = small ? 0.f : deep * 2.f >= wide * 4.f ? wide : deep >= 0.0145f ? mostf(leastf(deep / 2.f, deep * 0.9f - beside), 0.006f) : 0.f;
    bool bands = false;
    uint32_t nth = 0;
    for (size_t k = 0; k < asked; k++) {
        const char *kind = d->border.p[k];
        bool line = is(kind, "line");
        if (!(band > 0.f || (line && (k == 0 || ruled == asked)))) continue;
        bands |= !line;
        float across = line ? half * 2.f : band;
        // As far in as there is a line to follow.
        Line2s along = panel_along(&own, panel, rim + across / 2.f);
        for (size_t l = 0; l < along.n; l++) motif_band(keep, kind, along.p[l].at, along.p[l].shut, across, half, d->seed + nth, &s);
        rim += across + gap;
        nth++;
    }
    if (!nth) rim = (float)d->gap;
    float last = rim - gap;
    // ---- in the middle
    if (d->high >= 0.) heart = v2(panel_mid(panel), panel->lo.c[1] + size.c[1] * (float)least(d->high, 1.));
    float room = (d->high >= 0. ? panel_deep(panel, heart) : deep) - rim;
    // A blade's field is by its guard, and what stands in the middle of others stands on the point of that.
    V2s blade = {0};
    V2 tip = {0};
    float blade_wide = 0.f;
    bool bladed = d->field && is(d->field, "blade") && rank_blade(&own, panel, (float)d->field_w, (float)d->field_h, &blade, &tip, &blade_wide);
    float round = 0.f;
    if (d->centre && !bladed && room > half * 6.f)
        round = d->round > 0. ? leastf((float)d->round, room) : d->fill ? leastf(mostf(room * 0.42f, half * 12.f), room) : room * 0.9f;
    if (d->centre && round > 0.f) {
        motif_round(keep, d->centre, heart, round * (d->fill ? 0.86f : 1.f), half, &s);
        if (d->fill) {
            V2 p[73];
            for (int i = 0; i <= 72; i++) p[i] = add2(heart, mul2(way2((float)i / 72.f * ORN_TAU), round - half));
            ink_even(keep, &s, p, 73, half);
        }
    }
    // ---- a band down its middle, from border to border
    float spine = (float)d->spine_wide;
    if (d->spine) {
        float x = panel_mid(panel);
        bool any = false;
        V2 a = {0}, b = {0};
        for (int i = 0; i <= 240; i++) {
            V2 p = v2(x, panel->lo.c[1] + size.c[1] * (float)i / 240.f);
            if (!(panel_deep(panel, p) > rim + gap)) continue;
            if (!any) a = p;
            b = p;
            any = true;
        }
        if (any) {
            for (float e = -1.f; e < 2.f; e += 2.f) {
                float at = x + e * (spine / 2.f - half);
                motif_band(keep, "line", (V2s){(V2[2]){v2(at, a.c[1]), v2(at, b.c[1])}, 2, 2}, false, half * 2.f, half, d->seed, &s);
            }
            motif_band(keep, d->spine, (V2s){(V2[2]){a, b}, 2, 2}, false, spine - half * 7.f, half, d->seed + 7, &s);
        }
    }
    // ---- what it is all kept in
    Ground g = {.d = &out, .panel = panel, .bands = bands, .first = first, .last = last, .spined = d->spine, .spine = spine / 2.f, .round = round, .heart = heart};
    if (bladed && d->centre) {
        float r = blade_wide * 0.62f;
        g.crown_at = v2(tip.c[0], tip.c[1] + r * 1.2f * (tip.c[1] > (panel->lo.c[1] + panel->hi.c[1]) / 2.f ? -1.f : 1.f));
        g.crown = r * 1.14f;
        g.crowned = true;
        motif_round(keep, d->centre, g.crown_at, r, half, &s);
    }
    Panel kept;
    if (d->field && (bladed || !is(d->field, "blade"))) {
        V2s l = bladed ? blade : rank_field(&own, d->field, heart, (float)d->field_w, (float)d->field_h);
        if (panel_outline(&own, (Loops){&l, 1, 1}, &kept)) {
            g.kept = &kept;
            PUSH(&own, l, AT(l, 0));
            ink_even(keep, &s, l.p, l.n, half * 1.25f);
        }
    }
    // Where the ground is cut down.
    g.full = !d->field && d->fill && !is(d->fill, "plain");
    share(out.ground.n, 1 << 14, threads, cut_ground, &g);
    // What grows, grows in the field if there is one.
    const Panel *in = g.kept ? g.kept : panel;
    float inner = g.kept ? half * 1.25f + gap : rim, free_ = round > 0.f ? round + gap : 0.f;
    bool all = true;
    if (!d->fill || is(d->fill, "plain")) ink_draw(&out, &s, half, gap, threads);
    else if (is(d->fill, "filigree") || is(d->fill, "vine")) {
        bool vine = is(d->fill, "vine");
        float most_ = mostf((float)d->size / 2.f, half * 5.f);
        Grow grow = {.half = vine ? half * 0.8f : half, .gap = gap, .most = vine ? most_ * 0.7f : most_, .rim = inner, .leaves = !vine, .kept = round > 0.f, .free = heart, .round = free_, .seed = d->seed};
        Strokes grown = {0};
        vine_grow(keep, in, &grow, &grown);
        ink_draw(&out, &grown, half, gap, threads);
        ink_draw(&out, &s, half, gap, threads);
        for (size_t i = 0; i < s.n; i++) ink_push(keep, &grown, s.p[i]);
        vine_fill(keep, &out, in, &grow, &grown, threads);
        s = grown;
    } else {
        Strokes over = {0};
        motif_over(&own, d->fill, in, mostf((float)d->size, half * 8.f), half, heart, &over);
        ink_draw(&out, &over, half, gap, threads);
        // Only within the bands, and clear of the medallion.
        Trim t = {&out, in, inner, free_, heart};
        share(out.off.n, 1 << 14, threads, trim, &t);
        ink_draw(&out, &s, half, gap, threads);
        all = false;
    }
    if (lines) *lines = s;
    if (whole) *whole = all;
    mem_close(&own);
    return out;
}
