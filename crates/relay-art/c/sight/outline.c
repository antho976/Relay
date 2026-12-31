// Where a model's outline leaves that of the photograph it is made after: along each row and column of the picture how far the two ends of what stands there lie apart, and of
// that the worst one or two places, in millimetres and in words. Nothing where it fits. See sight.h.
#include "sight/in.h"

#define SAY(...) ask_say(m, __VA_ARGS__)
static int32_t less_(int32_t a, int32_t b) { return a < b ? a : b; }
static int32_t more_(int32_t a, int32_t b) { return a > b ? a : b; }
/// A stretch of a line that both have something on: from where to where in the photograph and in the model; whether each end can be told in the photograph.
typedef struct { int32_t at[2], is[2]; bool told[2]; } Span;
typedef struct { Span *p; size_t n, cap; } Spans;
typedef struct { Spans *p; size_t n, cap; } Lines;
/// `out`: how far the model goes past the photograph at the low and at the high end, in pixels; below 0 it ends before.
typedef struct { bool across, both[2]; size_t line; float out[2], wide, worth; int32_t is[2]; } Leaves;
typedef struct { Leaves *p; size_t n, cap; } LeavesAll;
typedef struct { const SightShape *s; const Flags *photo, *unsure; const Floats *to_photo, *to_model; size_t w, h, gap, few; bool part; } Laying;

static size_t pixel_of(const Laying *l, bool across, size_t line, size_t k) { return across ? line * l->w + k : k * l->w + line; }
/// The stretches of one line where `on` is, small gaps shut and crumbs left out.
static void runs_of(Mem *m, const Laying *l, const Flags *on, bool across, size_t line, Spans *out) {
    const size_t n = across ? l->w : l->h;
    out->n = 0;
    for (size_t k = 0; k < n; k++) {
        if (!AT(*on, pixel_of(l, across, line, k))) continue;
        size_t e = k;
        while (e + 1 < n && on->p[pixel_of(l, across, line, e + 1)]) e++;
        if (out->n && k - (size_t)out->p[out->n - 1].at[1] <= l->gap) out->p[out->n - 1].at[1] = (int32_t)e + 1;
        else PUSH(m, *out, ((Span){.at = {(int32_t)k, (int32_t)e + 1}}));
        k = e;
    }
    size_t keep = 0;
    for (size_t i = 0; i < out->n; i++) if ((size_t)(out->p[i].at[1] - out->p[i].at[0]) >= l->few) out->p[keep++] = out->p[i];
    out->n = keep;
}
static Lines spans_of(Mem *m, const Laying *l, bool across) {
    const size_t many = across ? l->h : l->w, n = across ? l->w : l->h;
    Lines out = {0};
    Spans a = {0}, b = {0};
    SIZED(m, out, many);
    FILL(out, ((Spans){0}));
    for (size_t y = 0; y < many; y++) {
        runs_of(m, l, l->photo, across, y, &a);
        runs_of(m, l, &l->s->on, across, y, &b);
        // What hangs together by lying over one another: an arm that touches the body in one of the two is part of it in both.
        for (size_t i = 0, k = 0; i < a.n && k < b.n;) {
            if (a.p[i].at[1] <= b.p[k].at[0]) { i++; continue; }
            if (b.p[k].at[1] <= a.p[i].at[0]) { k++; continue; }
            Span s = {.at = {a.p[i].at[0], a.p[i].at[1]}, .is = {b.p[k].at[0], b.p[k].at[1]}};
            for (;;) {
                if (i + 1 < a.n && a.p[i + 1].at[0] < s.is[1]) s.at[1] = a.p[++i].at[1];
                else if (k + 1 < b.n && b.p[k + 1].at[0] < s.at[1]) s.is[1] = b.p[++k].at[1];
                else break;
            }
            i++; k++;
            for (int e = 0; e < 2; e++) {
                const size_t in = (size_t)(e ? s.at[1] - 1 : s.at[0]), own = (size_t)(e ? s.is[1] - 1 : s.is[0]);
                const float off = (float)abs(s.at[e] - s.is[e]);
                bool sure = in > 1 && in + 2 < n && own > 1 && own + 2 < n;
                // Along a side that lies flat in this line a little is a long way: the lines across it tell that, and what leans half way is the rows'. And a soft shadow is no end.
                sure = sure && (off < 4.f || (AT(*l->to_photo, pixel_of(l, across, y, own)) > (across ? .6f : .75f) * off && AT(*l->to_model, pixel_of(l, across, y, in)) > (across ? .6f : .75f) * off));
                for (size_t q = 0; q < 4 && sure; q++) { const size_t o = e ? in >= q ? in - q : 0 : in + q; if (o < n) sure = !AT(*l->unsure, pixel_of(l, across, y, o)); }
                s.told[e] = sure;
            }
            PUSH(m, out.p[y], s);
        }
    }
    return out;
}
/// The largest place where the ground shows through in the photograph, between an arm and the body, and not in the model: `at` the pixel in its middle, `wide` its width there. False: none.
static bool shut_of(Mem *m, const Laying *l, float big, size_t *at, float *wide) {
    typedef struct { int32_t lo, hi; size_t line, lines, mid; float area, wide; } Gap;
    LIST(Gap, Gaps);
    Gaps now = {0}, was = {0};
    Spans runs = {0};
    Gap best = {0};
    for (size_t y = 0; y < l->h; y++) {
        now = (Gaps){0};
        runs_of(m, l, l->photo, true, y, &runs);
        for (size_t i = 1; i < runs.n; i++) {
            Gap g = {.lo = runs.p[i - 1].at[1], .hi = runs.p[i].at[0], .line = y, .lines = 1};
            const int32_t w = g.hi - g.lo;
            bool closed = (float)w > big * .007f;
            for (int32_t x = g.lo - w / 2; x < g.hi + w / 2 && closed; x++) closed = x >= 0 && (size_t)x < l->w && AT(l->s->on, y * l->w + (size_t)x) && !AT(*l->unsure, y * l->w + (size_t)x);
            if (!closed) continue;
            g.area = g.wide = (float)w;
            g.mid = y * l->w + (size_t)(g.lo + w / 2);
            for (size_t k = 0; k < was.n; k++) if (was.p[k].lo < g.hi && was.p[k].hi > g.lo) { const Gap *o = &was.p[k]; g.lines = o->lines + 1; g.area += o->area; if (o->wide >= g.wide) { g.wide = o->wide; g.mid = o->mid; } break; }
            if ((float)g.lines > big * .02f && g.area > best.area) best = g;
            PUSH(m, now, g);
        }
        was = now;
    }
    *at = best.mid; *wide = best.wide;
    return best.area > 0.f;
}
static float mid_of(Mem *m, Floats *f) { subject_sort(m, f); return f->n ? f->p[f->n / 2] : 0.f; }
/// Every line's stretches with those beside it, so that a tatter or a thread is no outline: the middle of what they have.
static void leaves_of(Mem *m, const Laying *l, bool across, float big, LeavesAll *out) {
    const Lines all = spans_of(m, l, across);
    const size_t round_ = place((double)mostf(big * .012f, 3.f));
    Floats f[2] = {{0}, {0}}, wide = {0};
    for (size_t y = round_; y + round_ < all.n; y++) for (size_t i = 0; i < all.p[y].n; i++) {
        const Span *s = &all.p[y].p[i];
        f[0].n = f[1].n = wide.n = 0;
        for (size_t o = y - round_; o <= y + round_; o++) for (size_t k = 0; k < all.p[o].n; k++) {
            const Span *b = &all.p[o].p[k];
            const float in = (float)(less_(s->at[1], b->at[1]) - more_(s->at[0], b->at[0])), both = (float)(more_(s->at[1], b->at[1]) - less_(s->at[0], b->at[0]));
            if (!(in > .6f * both)) continue;
            PUSH(m, wide, (float)(b->at[1] - b->at[0]));
            for (int e = 0; e < 2; e++) if (b->told[e]) PUSH(m, f[e], (float)(e ? b->is[1] - b->at[1] : b->at[0] - b->is[0]));
        }
        Leaves v = {.across = across, .line = y, .is = {s->is[0], s->is[1]}, .wide = mid_of(m, &wide)};
        for (int e = 0; e < 2; e++) {
            v.both[e] = f[e].n * 10 >= (2 * round_ + 1) * 7;
            v.out[e] = v.both[e] ? mid_of(m, &f[e]) : 0.f;
            if (l->part) v.out[e] = mostf(v.out[e], 0.f);     // of a part by itself the rest of the photograph is not missing
        }
        if (v.both[0] || v.both[1]) PUSH(m, *out, v);
    }
}
static float most_out(const Leaves *v) { return mostf(fabsf(v->out[0] + v->out[1]), mostf(fabsf(v->out[0]), fabsf(v->out[1]))); }
/// What goes on for a hand's breadth is worth more than a tooth of a hem as deep: by how many lines on either side of it are so too, up to a tenth of the thing.
/// `told`: one that has been told, which with all that goes on from it is worth nothing any more.
static void weighed(Mem *m, LeavesAll *l, float big, const Leaves *told) {
    const size_t far = place((double)mostf(big * .05f, 1.f)), last = told ? SIZE_MAX : far;
    struct { size_t *p; size_t n, cap; } from = {0};
    size_t lines = 0;
    for (size_t i = 0; i < l->n; i++) { const size_t at = l->p[i].line * 2 + l->p[i].across; if (at + 2 > lines) lines = at + 2; }
    // They lie in the order of their lines, those along the rows first.
    SIZED(m, from, lines);
    FILL(from, SIZE_MAX);
    for (size_t i = l->n; i-- > 0;) from.p[l->p[i].line * 2 + l->p[i].across] = i;
    for (size_t i = 0; i < l->n; i++) {
        Leaves *v = &l->p[i];
        if (told && v != told) continue;
        const int e = fabsf(v->out[1]) > fabsf(v->out[0]);
        size_t with = 1;
        for (int way = -1; way < 2; way += 2) {
            int32_t end = v->is[e];
            for (size_t k = 1; k <= last && (way > 0 || v->line >= k); k++) {
                const size_t at = (way > 0 ? v->line + k : v->line - k) * 2 + v->across;
                bool is = false;
                for (size_t o = at < lines ? from.p[at] : SIZE_MAX; o < l->n && l->p[o].line * 2 + l->p[o].across == at && !is; o++) {
                    Leaves *b = &l->p[o];
                    is = (float)abs(b->is[e] - end) < 3.f + big * .01f && b->both[e] && b->out[e] * v->out[e] > 0.f && most_out(b) > (told ? .3f : .5f) * most_out(v);
                    if (is) { end = b->is[e]; if (told) b->worth = 0.f; }
                }
                if (!is) break;
                with++;
            }
        }
        v->worth = told ? 0.f : most_out(v) * sqrtf((float)with / (float)(2 * far + 1));
    }
}
static const char *mm_(Mem *m, float metres) {
    const double x = fabs((double)metres) * 1e3;
    return x >= 1e4 ? SAY("%.2g m", x / 1e3) : x >= 10. ? SAY("%.0f mm", x) : x >= 1. ? SAY("%.1f mm", x) : SAY("%.2g mm", x);
}
static const char *told_of(Mem *m, const Laying *l, const Leaves *v, float big) {
    static const char *const FAR[2][2] = {{"too high", "too low"}, {"too far left", "too far right"}}, *const SIDE[2][2] = {{"at the top", "at the bottom"}, {"on the left of the picture", "on the right"}};
    const int main_ = fabsf(v->out[1]) > fabsf(v->out[0]);
    size_t at = pixel_of(l, v->across, v->line, (size_t)(main_ ? v->is[1] - 1 : v->is[0]));
    // Just inside it, where the model is what the eye takes for its edge.
    const float px = AT(l->s->metre, at), a = v->out[0] * px, b = v->out[1] * px, sum = a + b, limit = big * .012f * px;
    const V3 p = AT(l->s->at, at);
    const char *name = l->s->name ? l->s->name(l->s->of, at) : NULL;
    const char *where = SAY("%s (photo %s %.0f%s%s)", v->across ? SAY("z %.3g", (double)p.c[2]) : SAY("[%.3g, %.3g, %.3g]", (double)p.c[0], (double)p.c[1], (double)p.c[2]), v->across ? "y" : "x",
        (double)(((float)v->line + .5f) * l->s->by[v->across] + l->s->from[v->across]), name && *name ? ", " : "", name ? name : "");
    if (!v->both[0] || !v->both[1]) return v->out[main_] > 0.f ? SAY("%s: reaches %s %s", where, mm_(m, v->out[main_] * px), FAR[v->across][main_]) : SAY("%s: ends %s short %s", where, mm_(m, v->out[main_] * px), SIDE[v->across][main_]);
    if ((a > 0.f) != (b > 0.f) && fabsf(sum) < limit) return SAY("%s: lies %s %s", where, mm_(m, (b - a) / 2.f), FAR[v->across][b > a]);
    const char *more = sum > 0.f ? v->across ? "wider" : "taller" : v->across ? "narrower" : "shorter", *percent = v->wide > 0.f ? SAY(" (%.0f %%)", fabs((double)((v->out[0] + v->out[1]) / v->wide)) * 100.) : "";
    const float small = fabsf(main_ ? a : b);
    return SAY("%s: %s%s %s than the photo%s", where, mm_(m, sum), percent, more, (a > 0.f) == (b > 0.f) && small > .15f * fabsf(sum) ? SAY(": %s %s, %s %s", mm_(m, a), SIDE[v->across][0], mm_(m, b), SIDE[v->across][1]) : SAY(", nearly all of it %s", SIDE[v->across][main_]));
}
SightWords sight_outline(Mem *to, const PlateOf *plate, const SightShape *s, unsigned threads) {
    SightWords out = {0};
    Mem own, *m = &own;
    Flags whole, soft;
    if (!subject_plain(to, plate, threads, &whole, &soft)) { PUSH(to, out, "the photo's ground is not plain, so how far the outlines part is not measured: judge it by the red line"); return out; }
    mem_open(m);
    Flags photo = {0}, unsure = {0}, rim[2] = {{0}, {0}};
    SIZED(m, photo, s->w * s->h); SIZED(m, unsure, photo.n); SIZED(m, rim[0], photo.n); SIZED(m, rim[1], photo.n);
    if (s->on.n != photo.n || s->metre.n != photo.n || s->at.n != photo.n) give_up("an outline of another size than its picture");
    size_t has = 0, have = 0, both = 0;
    float box[4] = {FLT_MAX, FLT_MAX, 0.f, 0.f};
    for (size_t y = 0; y < s->h; y++) for (size_t x = 0; x < s->w; x++) {
        const size_t i = y * s->w + x;
        const double c[2] = {(double)(((float)x + .5f) * s->by[0] + s->from[0]) / (double)plate->by, (double)(((float)y + .5f) * s->by[1] + s->from[1]) / (double)plate->by};
        const double px = c[0] * (double)s->turn[0] - c[1] * (double)s->turn[1] + (double)s->turn[2] / (double)plate->by, py = c[0] * (double)s->turn[1] + c[1] * (double)s->turn[0] + (double)s->turn[3] / (double)plate->by;
        const bool in = px >= 0. && py >= 0. && px < (double)plate->w && py < (double)plate->h;
        const size_t o = in ? place(py) * plate->w + place(px) : 0;
        photo.p[i] = in && AT(whole, o);
        unsure.p[i] = !in || AT(soft, o);
        has += photo.p[i]; have += s->on.p[i] != 0; both += photo.p[i] && s->on.p[i];
        if (photo.p[i]) { box[0] = leastf(box[0], (float)x); box[1] = leastf(box[1], (float)y); box[2] = mostf(box[2], (float)x); box[3] = mostf(box[3], (float)y); }
    }
    if (has < 64 || have < 64 || both * 4 < have) { mem_close(m); return out; }    // it stands beside it: that is seen, and is no outline
    const float big = mostf(box[2] - box[0], box[3] - box[1]);
    for (size_t y = 0; y < s->h; y++) for (size_t x = 0; x < s->w; x++) {
        const size_t i = y * s->w + x;
        for (int k = 0; k < 2; k++) { const Flags *f = k ? &s->on : &photo; rim[k].p[i] = f->p[i] && (!x || !y || x + 1 == s->w || y + 1 == s->h || !f->p[i - 1] || !f->p[i + 1] || !f->p[i - s->w] || !f->p[i + s->w]); }
    }
    Floats far[2] = {{0}, {0}};
    Ids no = {0};
    for (int k = 0; k < 2; k++) subject_far(m, rim[k].p, s->w, s->h, threads, &far[k], &no);
    const Laying l = {s, &photo, &unsure, &far[0], &far[1], s->w, s->h, place((double)(big * .006f)) + 1, place((double)(big * .006f)) + 2, both * 10 < has * 8};
    LeavesAll all = {0};
    leaves_of(m, &l, true, big, &all);
    leaves_of(m, &l, false, big, &all);
    const float limit = mostf(big * .012f, 4.f);
    // All of it to one side is one thing to mend, and not of any place.
    float off[2] = {0.f, 0.f};
    for (int k = 0; k < 2 && !l.part; k++) {
        Floats f = {0};
        for (size_t i = 0; i < all.n; i++) { const Leaves *v = &all.p[i]; if (v->across == (k == 0) && v->both[0] && v->both[1]) PUSH(m, f, (v->out[1] - v->out[0]) / 2.f); }
        const float x = mid_of(m, &f);
        size_t with = 0;
        for (size_t i = 0; i < f.n; i++) with += (f.p[i] > 0.f) == (x > 0.f) && fabsf(f.p[i]) > .5f * fabsf(x);
        if (f.n * 4 > (k ? s->w : s->h) && fabsf(x) > limit * .6f && with * 4 > f.n * 3) off[k] = x;
    }
    if (off[0] != 0.f || off[1] != 0.f) {
        Floats px = {0};
        for (size_t i = 0; i < s->on.n; i += 7) if (s->on.p[i]) PUSH(m, px, s->metre.p[i]);
        const float by = mid_of(m, &px);
        PUSH(to, out, ask_say(to, "all of it lies%s%s%s: the camera, or where it stands", off[0] != 0.f ? SAY(" %s too far %s", mm_(m, off[0] * by), off[0] > 0.f ? "right" : "left") : "", off[0] != 0.f && off[1] != 0.f ? " and" : "", off[1] != 0.f ? SAY(" %s too %s", mm_(m, off[1] * by), off[1] > 0.f ? "low" : "high") : ""));
        for (size_t i = 0; i < all.n; i++) { Leaves *v = &all.p[i]; const float x = off[!v->across]; for (int e = 0; e < 2; e++) if (v->both[e]) v->out[e] += e ? -x : x; }
    }
    weighed(m, &all, big, NULL);
    V2 had = {{0.f, 0.f}};
    Leaves first = {0};
    for (int k = 0; k < 2; k++) {
        Leaves *best = NULL;
        V2 at = {{0.f, 0.f}};
        for (size_t i = 0; i < all.n; i++) {
            Leaves *v = &all.p[i];
            const int e = fabsf(v->out[1]) > fabsf(v->out[0]);
            const V2 is = v->across ? (V2){{(float)v->is[e], (float)v->line}} : (V2){{(float)v->line, (float)v->is[e]}};
            if (!(most_out(v) > limit) || !(v->worth > 0.f) || (k && (v->worth < .5f * first.worth || (v->across == first.across && fabsf(v->out[e] - first.out[e]) < .3f * fabsf(first.out[e])) || hypotf(is.c[0] - had.c[0], is.c[1] - had.c[1]) < .15f * big)) || (best && !(v->worth > best->worth))) continue;
            best = v; at = is;
        }
        if (!best) break;
        PUSH(to, out, ask_say(to, "%s", told_of(m, &l, best, big)));
        had = at; first = *best;
        weighed(m, &all, big, best);
    }
    size_t at;
    float wide;
    if (!l.part && shut_of(m, &l, big, &at, &wide)) {
        if (out.n > 1) out.n = 1;                           // no more than two
        PUSH(to, out, ask_say(to, "z %.3g (photo x %.0f, y %.0f): the photo's ground shows through there, %s wide, and the model is closed", (double)AT(s->at, at).c[2],
        (double)(((float)(at % s->w) + .5f) * s->by[0] + s->from[0]), (double)(((float)(at / s->w) + .5f) * s->by[1] + s->from[1]), mm_(m, wide * AT(s->metre, at))));
    }
    mem_close(m);
    return out;
}
