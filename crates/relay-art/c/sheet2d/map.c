// A map of a level: all that a recipe put somewhere, from straight above, north (+Y) up. As it is (`real`), drawn as on paper with its heights
// and shadows (`drawn`), or a plan of rooms cut through at a height (`plan`). See set.h.
#include "sheet2d/in.h"

typedef struct { size_t w, h, by; float metre; bool plan; Floats z; Flags there; } Ground_;     // z: metres, of what is seen in each pixel; by: pixels of one of the map

static float paper(float a, float b, float t) { return a + (b - a) * withinf(t, 0.f, 1.f); }
static float at_z(const Ground_ *g, int64_t x, int64_t y) {
    x = x < 0 ? 0 : x >= (int64_t)g->w ? (int64_t)g->w - 1 : x;
    y = y < 0 ? 0 : y >= (int64_t)g->h ? (int64_t)g->h - 1 : y;
    return AT(g->z, (size_t)y * g->w + (size_t)x);
}
/// Means over squares, as sums that run along: `r` pixels each way, of what is there.
static Floats spread(Mem *m, const Ground_ *g, const Floats *of, size_t r) {
    Floats a = {0}, n = {0}, o = {0};
    SIZED(m, a, of->n);
    SIZED(m, n, of->n);
    SIZED(m, o, of->n);
    for (size_t i = 0; i < of->n; i++) { a.p[i] = AT(g->there, i) ? of->p[i] : 0.f; n.p[i] = AT(g->there, i) ? 1.f : 0.f; }
    for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 2; k++) {
        Floats *l = k ? &n : &a;
        const size_t lines = pass ? g->w : g->h, long_ = pass ? g->h : g->w, step = pass ? g->w : 1, to = pass ? 1 : g->w;
        for (size_t q = 0; q < lines; q++) {
            double sum = 0.;
            #define ON(i) AT(*l, q * to + (i) * step)
            for (size_t i = 0; i < r && i < long_; i++) sum += (double)ON(i);
            for (size_t i = 0; i < long_; i++) { if (i + r < long_) sum += (double)ON(i + r); if (i > r) sum -= (double)ON(i - r - 1); AT(o, q * to + i * step) = (float)sum; }
            #undef ON
        }
        copy(l->p, o.p, o.n * sizeof *o.p);
    }
    for (size_t i = 0; i < o.n; i++) o.p[i] = n.p[i] > 0.f ? a.p[i] / n.p[i] : of->p[i];
    return o;
}
/// As a brush lays it: each pixel is the mean of the calmest of the four squares it is a corner of, so that grain goes and edges stay.
typedef struct { const Ground_ *g; const Print *from; Print *to; size_t r; } Brush;
static void brushed(void *of, size_t first, size_t last) {
    const Brush *b = of;
    const Ground_ *g = b->g;
    const int64_t r = (int64_t)b->r;
    for (size_t y = first; y < last; y++) for (size_t x = 0; x < g->w; x++) {
        float best = FLT_MAX;
        RenderPixel o = AT(b->from->px, y * g->w + x);
        if (AT(g->there, y * g->w + x)) for (int q = 0; q < 4; q++) {
            float sum[3] = {0.f}, two[3] = {0.f}, n = 0.f;
            for (int64_t v = 0; v <= r; v++) for (int64_t u = 0; u <= r; u++) {
                const int64_t px = (int64_t)x + (q & 1 ? u : -u), py = (int64_t)y + (q & 2 ? v : -v);
                if (px < 0 || py < 0 || px >= (int64_t)g->w || py >= (int64_t)g->h) continue;
                const size_t i = (size_t)py * g->w + (size_t)px;
                if (!AT(g->there, i)) continue;
                const RenderPixel *p = &AT(b->from->px, i);
                for (int k = 0; k < 3; k++) sum[k] += p->c[k] / p->c[3], two[k] += p->c[k] / p->c[3] * (p->c[k] / p->c[3]);
                n += 1.f;
            }
            if (n < 1.f) continue;
            float wild = 0.f;
            for (int k = 0; k < 3; k++) wild += two[k] / n - sum[k] / n * (sum[k] / n);
            if (wild < best) { best = wild; for (int k = 0; k < 3; k++) o.c[k] = sum[k] / n; o.c[3] = 1.f; }
        }
        AT(b->to->px, y * g->w + x) = o;
    }
}
/// A step in height that is a wall and no slope: as high as this, and far more than the ground goes up from one pixel to the next about there.
static float wall(const Ground_ *g, int64_t x, int64_t y, int64_t dx, int64_t dy) {
    // Over three pixels: the one an edge goes through is as high as something between the two.
    const float a = at_z(g, x - dx, y - dy), b = at_z(g, x + 2 * dx, y + 2 * dy), step = fabsf(a - b), on = fabsf(b - at_z(g, x + 3 * dx, y + 3 * dy)), back = fabsf(at_z(g, x - 2 * dx, y - 2 * dy) - a);
    return mostf(step - 3.f * mostf(on, back), 0.f);
}
/// Between two lines of height there is a whole number of this; about ten of them on a map.
static float between(float high) {
    const float want = mostf(high / 10.f, 1e-3f);
    float ten = 1e-3f;
    while (ten * 10.f <= want) ten *= 10.f;
    const float x = want / ten;
    return ten * (x < 1.5f ? 1.f : x < 3.5f ? 2.f : x < 7.5f ? 5.f : 10.f);
}
static void drawn(DeckJob *j, Mem *m, Ground_ *g, Print *pic, float lo, float hi, float cut) {
    // Ink and paper, in light.
    static const V3 INK = {{.045f, .035f, .028f}}, PAPER = {{.80f, .72f, .56f}}, SHADE = {{.42f, .44f, .58f}};
    Print flat = print_empty(m, g->w, g->h);
    Brush b = {g, pic, &flat, 3 * g->by};
    share(g->h, 8, j->t->threads, brushed, &b);
    // As light as paper is, whatever it is of.
    Ids many = {0};
    SIZED(m, many, 256);
    FILL(many, 0);
    size_t is = 0, sum = 0, mid = 0;
    #define GREY(p) (.3f * (p)->c[0] + .6f * (p)->c[1] + .1f * (p)->c[2])
    for (size_t i = 0; i < flat.px.n; i++) if (AT(g->there, i)) { many.p[place((double)(sqrtf(withinf(GREY(&flat.px.p[i]), 0.f, 1.f)) * 255.f))]++; is++; }
    while (mid < 255 && (sum += many.p[mid]) * 2 < is) mid++;
    const float half = (float)(mid + 1) / 256.f, gain = withinf(.36f / (half * half), .75f, 2.6f);
    #undef GREY
    const Floats soft = spread(m, g, &g->z, 2 * g->by), wide_ = spread(m, g, &g->z, 6 * g->by);
    const float pixel = 1.f / (g->metre * (float)g->by), step = between(hi - lo), least_ = mostf(.12f, 1.5f * pixel);
    const bool hills = hi - lo > 3.f;
    for (size_t y = 0; y < g->h; y++) for (size_t x = 0; x < g->w; x++) {
        const size_t i = y * g->w + x;
        const int64_t px = (int64_t)x, py = (int64_t)y;
        RenderPixel *o = &pic->px.p[i];
        if (!AT(g->there, i)) { *o = (RenderPixel){{0.f}}; continue; }
        const float a = o->c[3], here = g->z.p[i];
        float c[3];
        const float grey = .3f * flat.px.p[i].c[0] + .6f * flat.px.p[i].c[1] + .1f * flat.px.p[i].c[2];
        for (int k = 0; k < 3; k++) c[k] = paper(paper(flat.px.p[i].c[k], grey, .04f) * gain, PAPER.c[k], .16f);
        // Its slopes, lit from the upper left.
        const size_t l = x ? x - 1 : 0, r = x + 1 < g->w ? x + 1 : x, u = y ? y - 1 : 0, d = y + 1 < g->h ? y + 1 : y;
        const float gx = (AT(soft, y * g->w + r) - AT(soft, y * g->w + l)) / (2.f * pixel), gy = (AT(soft, d * g->w + x) - AT(soft, u * g->w + x)) / (2.f * pixel);
        const float lit = withinf(1.f + .30f * (-(-.7071f) * -1.f * gx + .7071f * gy) / sqrtf(1.f + gx * gx + gy * gy) * 1.6f, .62f, 1.28f);
        for (int k = 0; k < 3; k++) c[k] *= lit;
        // What is tall throws a shadow down to the right.
        float dark = 0.f;
        for (size_t s = 1; s <= 48 * g->by; s++) {
            const int64_t qx = px - (int64_t)s, qy = py - (int64_t)s;
            if (qx < 0 || qy < 0) break;
            const float over = at_z(g, qx, qy) - here - (float)s * pixel * 1.4142f * 1.15f;
            if (over > 0.f && at_z(g, qx, qy) - here > .25f) { dark = mostf(dark, withinf(over / (3.f * pixel), 0.f, 1.f)); if (dark >= 1.f) break; }
        }
        for (int k = 0; k < 3; k++) c[k] *= paper(1.f, SHADE.c[k], dark);
        // Lines of equal height, each fifth a strong one, where the ground is ground.
        if (hills) {
            const float at = AT(wide_, i) / step, right = AT(wide_, y * g->w + r) / step, down = AT(wide_, d * g->w + x) / step, steep = hypotf(right - at, down - at);
            const float off = fabsf(at - roundf(at)), rough_ = fabsf(here - AT(wide_, i));
            if (steep > 1e-6f && steep < .25f && rough_ < 1.2f + 4.f * step * steep) {
                const bool fifth = (long)lroundf(at) % 5 == 0;
                const float line = withinf((fifth ? .95f : .6f) * (float)g->by - off / steep + .5f, 0.f, 1.f) * (fifth ? .55f : .34f);
                for (int k = 0; k < 3; k++) c[k] = paper(c[k], INK.c[k] * 2.f, line);
            }
        }
        // Ink where something stands up from what is beside it.
        float ink = 0.f;
        const int64_t w = (int64_t)g->by;
        for (int64_t s = 1; s <= w && ink < 1.f; s++) {
            const int64_t WAYS[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int q = 0; q < 4; q++) {
                const int64_t sx = px + WAYS[q][0] * (s - 1), sy = py + WAYS[q][1] * (s - 1);
                const float jump = wall(g, sx, sy, WAYS[q][0], WAYS[q][1]);
                if (jump > least_ && here > at_z(g, sx + WAYS[q][0], sy + WAYS[q][1])) ink = mostf(ink, withinf(.35f + .5f * jump / 2.5f, 0.f, .9f));
            }
        }
        // And round all of it.
        if (x < g->by || y < g->by || x + g->by >= g->w || y + g->by >= g->h || !AT(g->there, i - g->by) || !AT(g->there, i + g->by) || !AT(g->there, i - g->by * g->w) || !AT(g->there, i + g->by * g->w)) ink = mostf(ink, .85f);
        if (here > cut - .004f) ink = .93f;
        for (int k = 0; k < 3; k++) o->c[k] = paper(c[k], INK.c[k], ink) * a;
    }
    if (hills) deck_set_num(j->m, j->told.more, "contours", (double)step);
}
/// A plan: what is cut through is solid ink, what stands lower is a line round a tint, the floor is paper.
static void planned(Mem *m, const Ground_ *g, const Print *normal, Print *pic, float cut, float low) {
    static const V3 INK = {{.022f, .024f, .030f}}, LINE = {{.10f, .11f, .14f}}, PAPER = {{.90f, .885f, .845f}}, TINT = {{.66f, .67f, .66f}};
    Print to = print_empty(m, g->w, g->h);
    for (size_t y = 0; y < g->h; y++) for (size_t x = 0; x < g->w; x++) {
        const size_t i = y * g->w + x;
        if (!AT(g->there, i)) continue;
        const int64_t px = (int64_t)x, py = (int64_t)y;
        const float z = g->z.p[i], a = pic->px.p[i].c[3];
        const bool solid = z > cut - .004f;
        float c[3], line = 0.f;
        const float up = withinf((z - low) / mostf(cut - low, .1f), 0.f, 1.f), grey = (.3f * pic->px.p[i].c[0] + .6f * pic->px.p[i].c[1] + .1f * pic->px.p[i].c[2]) / a;
        // A hint of what it is made of stays.
        for (int k = 0; k < 3; k++) c[k] = paper(PAPER.c[k], TINT.c[k], z - low > .04f ? .35f + .65f * up : 0.f) * (.86f + .14f * withinf(grey / .5f, 0.f, 1.2f)) * paper(1.f, pic->px.p[i].c[k] / a / mostf(grey, .02f), .22f);
        const int64_t WAYS[2][2] = {{1, 0}, {0, 1}};
        for (int64_t s = 0; s < (int64_t)g->by; s++) for (int q = 0; q < 2; q++) {
            const int64_t ax = px - WAYS[q][0] * s, ay = py - WAYS[q][1] * s;
            const float jump = wall(g, ax, ay, WAYS[q][0], WAYS[q][1]);
            line = mostf(line, withinf((jump - .004f) / .03f, 0.f, 1.f) * .9f);
            // And where it turns with no step, as at a ridge or a cushion.
            if (ax < 0 || ay < 0 || ax + WAYS[q][0] >= (int64_t)g->w || ay + WAYS[q][1] >= (int64_t)g->h) continue;
            const RenderPixel *n0 = &AT(normal->px, (size_t)ay * g->w + (size_t)ax), *n1 = &AT(normal->px, (size_t)(ay + WAYS[q][1]) * g->w + (size_t)(ax + WAYS[q][0]));
            float dot_ = 0.f;
            for (int k = 0; k < 3; k++) dot_ += (n0->c[k] * 2.f - 1.f) * (n1->c[k] * 2.f - 1.f);
            if (n0->c[3] > .9f && n1->c[3] > .9f) line = mostf(line, withinf((.80f - dot_) / .4f, 0.f, 1.f) * .6f);
        }
        for (int k = 0; k < 3; k++) to.px.p[i].c[k] = (solid ? INK.c[k] : paper(c[k], LINE.c[k], line)) * a;
        to.px.p[i].c[3] = a;
    }
    copy(pic->px.p, to.px.p, to.px.n * sizeof *to.px.p);
}
static Doc *corner(Mem *m, float x, float y) { Doc *l = stuff_doc_list(m); stuff_doc_add(m, l, stuff_doc_real(m, round((double)x * 100.) / 100.)); stuff_doc_add(m, l, stuff_doc_real(m, round((double)y * 100.) / 100.)); return l; }

bool deck_set_map(DeckJob *j) {
    enum { MOST_MARKS = 2000 };
    const DeckAsk *a = j->a;
    Mem *m = j->m;
    static const char *const LIGHT[] = {"light", "lights", "env", "sky", "mood"};
    const bool plan = !strcmp(deck_styles[a->style], "plan"), real = !strcmp(deck_styles[a->style], "real");
    Doc *ask = deck_set_ask(j, m, NULL);
    const Json *of = json_get(j->said, "of"), *cut_ = json_get(j->said, "cut");
    stuff_doc_set(m, ask, "of", of->kind != JSON_NULL ? stuff_doc(m, of) : stuff_doc_text(m, j->rel));
    // A plan is cut through a little above a table, as those of houses are.
    double x = 1.2;
    const bool cuts = json_f64(cut_, &x) || json_f64(json_get(cut_, "at"), &x) || plan;
    const float cut = (float)x;
    if (cuts && cut_->kind == JSON_NULL) deck_set_num(m, ask, "cut", x);
    DeckSeen seen;
    if (!deck_set_seen(j, m, ask, &seen)) return false;
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < seen.points.n; i++) { lo = lower(lo, seen.points.p[i]); hi = upper(hi, seen.points.p[i]); }
    if (cuts && lo.c[2] >= cut) return deck_set_failed(j, ask_say(m, "all of it is above the cut at %g m: it begins %.2f m up", (double)cut, (double)lo.c[2]));
    const V3 all[2] = {lo, hi};
    if (a->has_area) {
        if (a->area[0] >= hi.c[0] || a->area[1] >= hi.c[1] || a->area[2] <= lo.c[0] || a->area[3] <= lo.c[1]) return deck_set_failed(j, ask_say(m, "set `area`: nothing lies there; all of it goes from [%.1f, %.1f] to [%.1f, %.1f]", (double)lo.c[0], (double)lo.c[1], (double)hi.c[0], (double)hi.c[1]));
        for (int k = 0; k < 2; k++) lo.c[k] = a->area[k], hi.c[k] = a->area[k + 2];
    } else {
        // A place has land all round it that is there to be looked at from afar: what was put lies in the middle of that.
        V3 in[2] = {v3(FLT_MAX, FLT_MAX, 0.f), v3(-FLT_MAX, -FLT_MAX, 0.f)};
        for (size_t i = 0; i < seen.marks.n; i++) {
            const DeckMark *k = &seen.marks.p[i];
            if (k->many > 1 || k->hi.c[0] - k->lo.c[0] > .6f * (hi.c[0] - lo.c[0]) || k->hi.c[1] - k->lo.c[1] > .6f * (hi.c[1] - lo.c[1])) continue;
            in[0] = lower(in[0], k->lo);
            in[1] = upper(in[1], k->hi);
        }
        if (in[1].c[0] > in[0].c[0] && in[1].c[0] - in[0].c[0] < .5f * (hi.c[0] - lo.c[0]) && in[1].c[1] - in[0].c[1] < .5f * (hi.c[1] - lo.c[1]))
            deck_set_note(j, &j->notes, ask_say(m, "what was put lies in the middle of %.0f by %.0f m: set={\"kind\": \"map\", \"area\": [%.0f, %.0f, %.0f, %.0f]} for that alone", (double)(hi.c[0] - lo.c[0]), (double)(hi.c[1] - lo.c[1]), floor((double)in[0].c[0]), floor((double)in[0].c[1]), ceil((double)in[1].c[0]), ceil((double)in[1].c[1])));
    }
    // As large as was said, or as many pixels a metre as were; and no larger than it is.
    const float wide_ = mostf(hi.c[0] - lo.c[0], 1e-3f), high = mostf(hi.c[1] - lo.c[1], 1e-3f), edge = a->has_area ? 0.f : plan ? 8.f : 4.f;
    float metre = a->metre.is ? a->metre.x : leastf(((float)j->size[0] - 2.f * edge) / wide_, ((float)j->size[1] - 2.f * edge) / high);
    const size_t size[2] = {place(ceil((double)(wide_ * metre + 2.f * edge))), place(ceil((double)(high * metre + 2.f * edge)))};
    if (size[0] > 4096 || size[1] > 4096) return deck_set_failed(j, ask_say(m, "at %g pixels a metre the map is %zu by %zu pixels, and 4096 are the most: a smaller metre, or size", (double)metre, size[0], size[1]));
    j->size[0] = size[0];
    j->size[1] = size[1];
    const size_t by = size[0] > 1100 || size[1] > 1100 ? 1 : 2;
    const float pivot[2] = {edge - lo.c[0] * metre, edge + hi.c[1] * metre};
    const float px[2] = {pivot[0] * (float)by, pivot[1] * (float)by}, whole[2] = {(float)(size[0] * by), (float)(size[1] * by)};
    deck_set_flat(m, ask, 0.f, 90.f, (size_t[2]){size[0] * by, size[1] * by}, px, metre * (float)by);
    deck_set_nums(m, ask, "size", whole, 2);
    if (real) deck_set_sun(j, m, ask, 0.f);
    else for (size_t i = 0; i < sizeof LIGHT / sizeof *LIGHT; i++) stuff_doc_take(ask, SPOT(LIGHT, i));
    if (!real) stuff_doc_set(m, ask, "light", stuff_doc_text(m, "even"));
    // Its grain goes with the brush, and in a plan's paper.
    if (!real && !deck_set_said(j, "noise") && !deck_set_said(j, "samples")) deck_set_num(m, ask, "samples", by > 1 ? 6. : 12.);
    j->relief |= !real;
    DeckDrawn d;
    if (!deck_set_drawn(j, m, ask, by, "map", "the map", &d)) return false;
    j->told.metre = metre;
    if (!j->told.more) j->told.more = stuff_doc_object(m);
    if (!real) {
        Ground_ g = {.w = size[0] * by, .h = size[1] * by, .by = by, .metre = metre, .plan = plan};
        SIZED(m, g.z, g.w * g.h);
        SIZED(m, g.there, g.w * g.h);
        float low = FLT_MAX, top = -FLT_MAX;
        for (size_t i = 0; i < g.z.n; i++) {
            const RenderPixel *p = &AT(d.depth.px, i);
            g.there.p[i] = p->c[3] > .5f && AT(d.pic.px, i).c[3] > .02f;
            g.z.p[i] = g.there.p[i] ? hi.c[2] - (1.f - p->c[0] / p->c[3]) * d.deep : lo.c[2];
            if (g.there.p[i]) low = leastf(low, g.z.p[i]), top = mostf(top, g.z.p[i]);
        }
        if (low > top) return deck_set_failed(j, "nothing of it is seen from above");
        // The floor of a plan is what most of it is as high as.
        if (plan) {
            Ids many = {0};
            SIZED(m, many, 256);
            FILL(many, 0);
            for (size_t i = 0; i < g.z.n; i++) if (g.there.p[i]) many.p[place((double)withinf((g.z.p[i] - low) / mostf(top - low, 1e-4f) * 255.f, 0.f, 255.f))]++;
            size_t best = 0;
            for (size_t i = 0; i < 255; i++) if (i * (size_t)1 < 250 && many.p[i] > many.p[best]) best = i;
            planned(m, &g, &d.normal, &d.pic, cut, low + (float)(best + 1) / 255.f * (top - low));
        } else drawn(j, m, &g, &d.pic, low, top, cuts ? cut : FLT_MAX);
    }
    deck_set_cell(j, m, &d, by, NULL, j->name, NULL, 0, pivot);
    // Where in it a place of the level is: x = origin[0] + X * pixels_per_metre, y = origin[1] - Y * pixels_per_metre.
    Doc *more = j->told.more, *l = stuff_doc_list(m), *heights = corner(m, all[0].c[2], all[1].c[2]);
    stuff_doc_set(m, more, "origin", corner(m, pivot[0], pivot[1]));
    stuff_doc_set(m, more, "north", stuff_doc_text(m, "+Y is up"));
    stuff_doc_set(m, more, "heights", heights);
    if (cuts) deck_set_num(m, more, "cut", (double)cut);
    if (seen.marks.n > MOST_MARKS) deck_set_note(j, &j->notes, ask_say(m, "of %zu things the first %d are told in its file", seen.marks.n, MOST_MARKS));
    for (size_t i = 0; i < seen.marks.n && i < MOST_MARKS; i++) {
        const DeckMark *k = &seen.marks.p[i];
        Doc *o = stuff_doc_object(m);
        stuff_doc_set(m, o, "name", stuff_doc_text(m, k->name));
        if (k->many > 1) deck_set_num(m, o, "many", (double)k->many);
        else {
            const float box[4] = {roundf(pivot[0] + k->lo.c[0] * metre), roundf(pivot[1] - k->hi.c[1] * metre), roundf((k->hi.c[0] - k->lo.c[0]) * metre), roundf((k->hi.c[1] - k->lo.c[1]) * metre)};
            stuff_doc_set(m, o, "at", corner(m, pivot[0] + k->at.c[0] * metre, pivot[1] - k->at.c[1] * metre));
            deck_set_nums(m, o, "box", box, 4);
        }
        if (k->many < 2 && (k->hi.c[0] < lo.c[0] || k->hi.c[1] < lo.c[1] || k->lo.c[0] > hi.c[0] || k->lo.c[1] > hi.c[1])) continue;
        stuff_doc_add(m, l, o);
    }
    j->told.marks = l;
    return true;
}
