// Pictures of a thing, read while a recipe runs: its outline in each, laid over each other by what they have in common, and which two of them tell its form. What is only guessed is said. See hewn.h.
#include <stdarg.h>
#include <stdio.h>
#include "hull/in.h"
#include "review/cut.h"

#define SAY(...) ask_say(m, __VA_ARGS__)
enum { READ = 720, FAR = 200, COARSE = 72 };        // pixels a picture is read at; how many times its size off a camera stands that has no lens; places along the longest side for a first look
static const double SQUARE = .97;                   // two ways are one from here on (their cosine)

/// One picture on its way: `box`: round the outline, in the file's pixels; `metre`: how long one of those is at the thing.
typedef struct {
    const HewnPic *pic;
    double wide, high, box[4], turn, tilt, lens, metre, even;       // even: how alike its left and right are, 0 to 1
    bool turned, tilted, runs, self;                                // self: the mirror image of the thing has the same outline there, turned over
    const char *how; float sure;
    RHewnView v;
} Sight;

// ---- the outline
/// How far each pixel is within, in pixels.
static Floats offs(Mem *m, const CutOf *c, unsigned threads) {
    const size_t n = c->w * c->h;
    Flags out = {0};
    Floats a = {0}, b = {0}, o = {0};
    Ids at = {0};
    SIZED(m, out, n);
    for (size_t i = 0; i < n; i++) AT(out, i) = !AT(c->mask, i);
    subject_far(m, out.p, c->w, c->h, threads, &a, &at);
    subject_far(m, c->mask.p, c->w, c->h, threads, &b, &at);
    SIZED(m, o, n);
    for (size_t i = 0; i < n; i++) AT(o, i) = withinf(AT(c->mask, i) ? AT(a, i) - .5f : .5f - AT(b, i), -64.f, 64.f);
    return o;
}
/// Its left laid over its right, about the middle of the outline's box.
static void turned_over(Mem *m, Floats *f, size_t w, size_t h, const size_t b[4]) {
    Floats o = {0};
    SIZED(m, o, w * h);
    for (size_t i = 0; i < o.n; i++) {
        const size_t x = i % w, y = i / w, other = b[0] + b[2] - 1 - x;
        AT(o, i) = b[0] + b[2] > x && other < w ? (AT(*f, i) + AT(*f, y * w + other)) / 2.f : leastf(AT(*f, i), -1.f);
    }
    *f = o;
}
static double evenness(const CutOf *c, const size_t b[4]) {
    double both = 0., any = 0.;
    for (size_t y = b[1]; y < b[3]; y++) for (size_t x = b[0]; x < b[2]; x++) {
        const bool a = AT(c->mask, y * c->w + x), d = AT(c->mask, y * c->w + b[0] + b[2] - 1 - x);
        both += a && d; any += a || d;
    }
    return any > 0. ? both / any : 0.;
}
static float evened(const Floats *f, size_t w, size_t h, long x, long y) {
    // One wider than the picture all round, where nothing is.
    float s = 0.f;
    for (long j = -1; j <= 1; j++) for (long i = -1; i <= 1; i++) {
        const long u = x + i, v = y + j;
        s += (float)((2 - labs(i)) * (2 - labs(j))) * (u >= 0 && v >= 0 && u < (long)w && v < (long)h ? AT(*f, (size_t)v * w + (size_t)u) : -1.f);
    }
    return s / 16.f;
}
static double area(const D2s *l) { double s = 0.; for (size_t i = 0; i < l->n; i++) { const D2 a = l->p[i], b = l->p[i + 1 == l->n ? 0 : i + 1]; s += a.c[0] * b.c[1] - a.c[1] * b.c[0]; } return s / 2.; }
/// Leaves out points that lie on the way between their neighbours to within `by`.
static D2s fewer(Mem *m, const D2s *l, double by) {
    typedef struct { size_t a, b; } Part;
    LIST(Part, Parts);
    Parts todo = {0};
    Flags stay = {0};
    D2s o = {0};
    const size_t n = l->n, half = n / 2;
    SIZED(m, stay, n + 1); FILL(stay, 0);
    AT(stay, 0) = AT(stay, half) = 1;
    PUSH(m, todo, ((Part){0, half})); PUSH(m, todo, ((Part){half, n}));
    while (todo.n) {
        const Part p = todo.p[--todo.n];
        const D2 a = l->p[p.a], b = l->p[p.b % n];
        const double dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1], over = dx * dx + dy * dy;
        double worst = by; size_t at = 0;
        for (size_t i = p.a + 1; i < p.b; i++) {
            const double u = l->p[i].c[0] - a.c[0], v = l->p[i].c[1] - a.c[1], t = over > 0. ? within((u * dx + v * dy) / over, 0., 1.) : 0., off = hypot(u - t * dx, v - t * dy);
            if (off > worst) { worst = off; at = i; }
        }
        if (at) { AT(stay, at) = 1; PUSH(m, todo, ((Part){p.a, at})); PUSH(m, todo, ((Part){at, p.b})); }
    }
    for (size_t i = 0; i < n; i++) if (AT(stay, i)) PUSH(m, o, l->p[i]);
    return o;
}
/// The lines where `f` goes through zero, closed, in the file's pixels; crumbs and pinholes are left out.
static RD2sList loops_of(Mem *m, const Floats *f, size_t w, size_t h, double by) {
    // One place more on each side. Edge `2 i` goes right from place i, `2 i + 1` down from it.
    const size_t W = w + 2, H = h + 2;
    Floats v = {0};
    Ids next = {0};
    RD2sList all = {0}, o = {0};
    SIZED(m, v, W * H); SIZED(m, next, 2 * W * H); FILL(next, UINT32_MAX);
    for (size_t i = 0; i < v.n; i++) { 
        const size_t x = i % W, y = i / W;
        const float is = evened(f, w, h, (long)x - 1, (long)y - 1);
        // A horn or a tip one pixel wide stays.
        const bool in = x && y && x <= w && y <= h && AT(*f, (y - 1) * w + x - 1) > 0.f;
        AT(v, i) = in ? mostf(is, .1f) : is == 0.f ? -1e-6f : is;
    }
    for (size_t y = 0; y + 1 < H; y++) for (size_t x = 0; x + 1 < W; x++) {
        const size_t i = y * W + x, edge[4] = {2 * i, 2 * (i + 1) + 1, 2 * (i + W), 2 * i + 1};      // top, right, bottom, left
        const bool c[4] = {AT(v, i) > 0.f, AT(v, i + 1) > 0.f, AT(v, i + W + 1) > 0.f, AT(v, i + W) > 0.f};     // round it from top left
        // What is within lies at the right hand of who goes along it: from each side where it begins (going round) to the one before it where it ends.
        for (int k = 0; k < 4; k++) if (!c[k] && c[(k + 1) % 4]) {
            int e = (k + 1) % 4;
            while (c[(e + 1) % 4]) e = (e + 1) % 4;
            AT(next, edge[e]) = (uint32_t)edge[k];
        }
    }
    double most_ = 0.;
    for (size_t s = 0; s < next.n; s++) {
        D2s l = {0};
        for (size_t at = s; AT(next, at) != UINT32_MAX;) {
            const size_t i = at / 2, j = at % 2 ? i + W : i + 1, to = AT(next, at);
            const double t = (double)(AT(v, i) / (AT(v, i) - AT(v, j)));
            AT(next, at) = UINT32_MAX;
            PUSH(m, l, ((D2){{((double)(i % W) - .5 + (at % 2 ? 0. : t)) * by, ((double)(i / W) - .5 + (at % 2 ? t : 0.)) * by}}));
            at = to;
        }
        if (l.n < 6) continue;
        most_ = most(most_, fabs(area(&l)));
        PUSH(m, all, l);
    }
    // The outermost is as all that are no holes.
    double sign = 0.;
    for (size_t i = 0; i < all.n; i++) if (fabs(area(&all.p[i])) == most_) sign = area(&all.p[i]);
    for (size_t i = 0; i < all.n; i++) {
        const double a = area(&all.p[i]);
        if (fabs(a) < (a * sign > 0. ? most_ * .004 : most(most_ * .0004, 12. * by * by))) continue;
        D2s l = fewer(m, &all.p[i], .2 * by);
        for (size_t k = 0; k < l.n; k++) for (int c = 0; c < 2; c++) l.p[k].c[c] = round(l.p[k].c[c] * 32.) / 32.;
        if (l.n >= 3) PUSH(m, o, l);
    }
    return o;
}

// ---- what the agent says of it
static bool side_of(Mem *m, Sight *s, const char **why) {
    static const struct { const char *name; double turn, tilt; } SIDES[] = {{"front", 0., 0.}, {"left", 90., 0.}, {"back", 180., 0.}, {"right", -90., 0.}, {"top", 0., 90.}, {"below", 0., -90.}, {"bottom", 0., -90.}};
    const Json none = {0}, *says = s->pic->says ? s->pic->says : &none, *turn = json_get(says, "turn"), *tilt = json_get(says, "tilt"), *lens = json_get(says, "lens");
    if (turn->kind == JSON_TEXT) {
        for (size_t i = 0; i < sizeof SIDES / sizeof *SIDES && !s->turned; i++) if (json_is(turn, SIDES[i].name)) { s->turn = SIDES[i].turn; s->tilt = SIDES[i].tilt; s->turned = true; s->tilted = s->tilt != 0.; }
        if (!s->turned) { *why = SAY("%s: turn is the side it shows: \"front\", \"right\" (its own), \"back\", \"left\", \"top\", \"below\", or degrees: 0 the front, 90 its left", s->pic->name); return false; }
    } else if (turn->kind != JSON_NULL) {
        if (!json_f64(turn, &s->turn) || !(fabs(s->turn) <= 720.)) { *why = SAY("%s: turn is a side or degrees, 0 the front, 90 its left, -90 its right", s->pic->name); return false; }
        s->turned = true;
    }
    if (tilt->kind != JSON_NULL) { if (!json_f64(tilt, &s->tilt) || !(fabs(s->tilt) <= 90.)) { *why = SAY("%s: tilt is degrees: 0 level, 20 a little from above, 90 straight down", s->pic->name); return false; } s->tilted = true; }
    if (lens->kind != JSON_NULL && (!json_f64(lens, &s->lens) || !(s->lens >= 8. && s->lens <= 2000.))) { *why = SAY("%s: lens is millimetres on a 36 mm picture, 8 to 2000: 24 a phone, 50 usual; left out: from far off, as a drawing", s->pic->name); return false; }
    const double a = s->turn * M_PI / 180., b = s->tilt * M_PI / 180., ca = cos(a), sa = sin(a), cb = cos(b), sb = sin(b);
    s->v.right = d3(ca, sa, 0.); s->v.back = d3(sa * cb, -ca * cb, sb); s->v.up = d3(-sa * sb, ca * sb, cb);
    for (int k = 0; k < 3; k++) for (int q = 0; q < 3; q++) { double *x = q == 0 ? &s->v.right.c[k] : q == 1 ? &s->v.up.c[k] : &s->v.back.c[k]; *x = round(*x * 1e12) / 1e12 + 0.; }
    return true;
}
static bool read_one(Mem *m, const HewnPic *p, unsigned threads, Sight *s, CutOf *cut, PlateOf *plate, const char **why) {
    const Json none = {0};
    *s = (Sight){.pic = p, .v = p->eye};
    if (!p->has && !side_of(m, s, why)) return false;
    if (!snap_read(m, p->file, p->n, READ, threads, plate, why)) { *why = SAY("%s: %s", p->path, *why); return false; }
    if (!subject_of(m, plate, p->says ? p->says : &none, NULL, 0, threads, cut, why)) { *why = SAY("%s: %s", p->path, *why); return false; }
    size_t b[4];
    subject_bounds(cut, b);
    if (b[2] < b[0] + 4 || b[3] < b[1] + 4) { *why = SAY("%s: nothing was found in it: say where, box=[x, y, x, y] or polygon=[[x, y], ..] in its pixels", p->path); return false; }
    s->wide = (double)((float)plate->w * plate->by); s->high = (double)((float)plate->h * plate->by);
    s->how = cut->how; s->sure = cut->sure;
    for (int k = 0; k < 4; k++) s->runs = s->runs || cut->runs[k];
    s->self = fabs(s->v.right.c[0]) > .995;
    s->even = evenness(cut, b);

    return true;
}
static void outline(Mem *m, Sight *s, const CutOf *cut, const PlateOf *plate, bool mirror, unsigned threads) {
    Floats f = offs(m, cut, threads);
    size_t b[4];
    subject_bounds(cut, b);
    if (mirror && s->self) turned_over(m, &f, cut->w, cut->h, b);
    s->v.loops = loops_of(m, &f, cut->w, cut->h, (double)plate->by);
    s->v.name = recipe_words(s->pic->name); s->v.path = recipe_words(s->pic->path);
    s->v.size = (D2){{s->wide, s->high}};
    s->box[0] = s->box[1] = INFINITY; s->box[2] = s->box[3] = -INFINITY;
    for (size_t l = 0; l < s->v.loops.n; l++) for (size_t i = 0; i < s->v.loops.p[l].n; i++) for (int k = 0; k < 2; k++) {
        s->box[k] = least(s->box[k], s->v.loops.p[l].p[i].c[k]); s->box[k + 2] = most(s->box[k + 2], s->v.loops.p[l].p[i].c[k]);
    }
}

// ---- how large it is, and how large each picture has it
/// Which axis a way lies along, or 3: none.
static int axis_of(D3 w) { for (int k = 0; k < 3; k++) if (fabs(w.c[k]) > SQUARE) return k; return 3; }
/// How far something so large in its three ways goes along another, if it is as round as it is not.
static bool reach(const double size[3], D3 w, double *out) {
    double s = 0.;
    for (int k = 0; k < 3; k++) { if (fabs(w.c[k]) > .25 && !(size[k] > 0.)) return false; s += size[k] * size[k] * w.c[k] * w.c[k]; }
    *out = sqrt(s);
    return *out > 0.;
}
static bool sizes(Mem *m, const HewnAsk *a, Sight *s, size_t n, double size[3], bool *said, const char **why) {
    static const char *const NAMES[] = {"width", "length", "height"};
    double given[3];
    *said = false;
    for (int k = 0; k < 3; k++) { given[k] = size[k] = a->size[k]; *said = *said || size[k] > 0.; }
    if (!*said) {
        // The first picture's longer side is a metre.
        const double w = s->box[2] - s->box[0], h = s->box[3] - s->box[1];
        s->metre = 1. / most(w, h);
    }
    for (int times = 0; times < 40; times++) {
        for (size_t i = 0; i < n; i++) {
            Sight *q = &s[i];
            double along = 0., by[2] = {0., 0.}, sum = 0., many = 0.;
            for (int c = 0; c < 2; c++) if (reach(size, c ? q->v.up : q->v.right, &along)) by[c] = along / (q->box[c + 2] - q->box[c]);
            if (!*said && !i) continue;                     // what all others go by
            // One that shows no side straight is as large as its height says, until `tied` lays it by the others.
            if (axis_of(q->v.right) == 3 && axis_of(q->v.up) == 3 && size[2] > 0. && fabs(q->v.up.c[2]) > .3) { q->metre = size[2] * fabs(q->v.up.c[2]) / (q->box[3] - q->box[1]); continue; }
            // By the sides it shows straight, else by any.
            for (int straight = 1; straight >= 0 && !(many > 0.); straight--) for (int c = 0; c < 2; c++) if (by[c] > 0. && (!straight || axis_of(c ? q->v.up : q->v.right) < 3)) { sum += log(by[c]); many += 1.; }
            if (!(many > 0.) && size[2] > 0. && fabs(q->v.up.c[2]) > .3) { sum = log(size[2] * fabs(q->v.up.c[2]) / (q->box[3] - q->box[1])); many = 1.; }
            if (many > 0.) q->metre = exp(sum / many);
        }
        for (int k = 0; k < 3; k++) {
            double sum = 0., many = 0.;
            if (given[k] > 0.) continue;
            for (size_t i = 0; i < n; i++) for (int c = 0; c < 2; c++) if (s[i].metre > 0. && axis_of(c ? s[i].v.up : s[i].v.right) == k) { sum += log(s[i].metre * (s[i].box[c + 2] - s[i].box[c])); many += 1.; }
            if (many > 0.) { size[k] = exp(sum / many); continue; }
            // Seen only aslant: no more than it could be there.
            double most_ = 0.;
            for (size_t i = 0; i < n && times; i++) for (int c = 0; c < 2; c++) if (s[i].metre > 0. && fabs((c ? s[i].v.up : s[i].v.right).c[k]) > .25) most_ = most(most_, s[i].metre * (s[i].box[c + 2] - s[i].box[c]) / fabs((c ? s[i].v.up : s[i].v.right).c[k]));
            if (most_ > 0.) size[k] = most_;
        }
    }
    for (size_t i = 0; i < n; i++) if (!(s[i].metre > 0.)) {
        int k = 0;
        while (k < 2 && !(given[k] > 0.)) k++;
        *why = SAY("%s does not show %s= of it, nor has it a side in common with one that does: say another size (width, length or height), or give a picture that shows both", s[i].pic->name, NAMES[k]);
        return false;
    }
    return true;
}
static void stands(Sight *s, D3 mid, double longest) {
    const double x = (s->box[0] + s->box[2]) / 2., y = (s->box[1] + s->box[3]) / 2.;
    RHewnView *v = &s->v;
    v->f = s->lens > 0. ? s->lens / 36. * most(s->wide, s->high) : (double)FAR * longest / s->metre;
    v->away = v->f * s->metre;
    v->mid = s->lens > 0. ? (D2){{s->wide / 2., s->high / 2.}} : (D2){{x, y}};
    const D3 along = dsub(dadd(dmul(v->right, (x - v->mid.c[0]) / v->f), dmul(v->up, (v->mid.c[1] - y) / v->f)), v->back);
    v->from = dsub(mid, dmul(along, v->away));
}
/// Makes its outline as wide and as high as the others have the thing, where that is little; how much it was off.
static double fitted(Mem *m, Sight *s, const double size[3]) {
    double worst = 0., by[2] = {1., 1.}, mid[2];
    for (int c = 0; c < 2; c++) {
        const int k = axis_of(c ? s->v.up : s->v.right);
        mid[c] = (s->box[c] + s->box[c + 2]) / 2.;
        if (k == 3 || !(size[k] > 0.)) continue;
        by[c] = size[k] / s->metre / (s->box[c + 2] - s->box[c]);
        worst = most(worst, fabs(log(by[c])));
        by[c] = within(by[c], .85, 1.18);
    }
    if (worst < 1e-4) return worst;
    RD2sList o = {0};
    for (size_t l = 0; l < s->v.loops.n; l++) {
        D2s q = {0};
        for (size_t i = 0; i < s->v.loops.p[l].n; i++) { D2 p = s->v.loops.p[l].p[i]; for (int c = 0; c < 2; c++) p.c[c] = round((mid[c] + (p.c[c] - mid[c]) * by[c]) * 32.) / 32.; PUSH(m, q, p); }
        PUSH(m, o, q);
    }
    s->v.loops = o;
    return worst;
}

// ---- which of them tell its form
typedef struct { bool is; size_t a, b; D3 axis; } Pair;
/// `n`: from there on they are mirror images, which say less.
static Pair pair_of(const RHewnViews *v, const double size[3], size_t n) {
    Pair o = {0};
    double best = 0., longest = most(most(size[0], size[1]), size[2]);
    for (size_t i = 0; i < v->n; i++) for (size_t k = i + 1; k < v->n; k++) {
        const D3 x = dcross(v->p[i].back, v->p[k].back);
        const double sharp = dlen(x);
        if (sharp < .45) continue;
        // Cut across its longest way it is roundest.
        const D3 w = dmul(x, 1. / sharp);
        double s = 0.;
        for (int c = 0; c < 3; c++) s += w.c[c] * w.c[c] * size[c] * size[c];
        s = sharp * (.3 + sqrt(s) / most(longest, 1e-12));
        if (k >= n) s *= .6;
        if (s > best * 1.001) { best = s; o = (Pair){true, i, k, w}; }
    }
    return o;
}
static double coarse(const RHewn *h) { const D3 s = dsub(h->hi, h->lo); return most(most(s.c[0], s.c[1]), s.c[2]) / (double)COARSE; }
/// How square it is between the two, by the others: cut square it throws the shadow they have, or one with corners that they have not. Below 0: no other tells.
static double roundness(Mem *m, const RHewn *h, const Pair *p, unsigned threads, const char **by) {
    double round_ = -1.;
    RHewn two = *h;
    two.views = (RHewnViews){0};
    PUSH(m, two.views, h->views.p[p->a]); PUSH(m, two.views, h->views.p[p->b]);
    two.first = 0; two.second = 1; two.round = 0.;
    Mem own;
    mem_open(&own);
    Grid g = {0};
    for (size_t i = 0; i < h->views.n; i++) {
        if (i == p->a || i == p->b || fabs(ddot(h->views.p[i].back, p->axis)) < .6) continue;            // only who looks along the slices sees their form
        double past;
        if (!g.d.n) g = hewn_grid(&own, &two, coarse(h), 160., threads, NULL);
        hewn_covers(&own, &g, &h->views.p[i], &past);
        const double is = within((past - .02) / .10, 0., 1.);
        if (is > round_) { round_ = is; *by = SAY("%.*s", (int)h->views.p[i].name.n, h->views.p[i].name.p); }
    }
    mem_close(&own);
    return round_;
}
/// From where to where an outline goes along a way across its picture, in metres, in the plane through the thing's middle.
static void spans(const Sight *s, D3 way, double out[2]) {
    const RHewnView *v = &s->v;
    out[0] = INFINITY; out[1] = -INFINITY;
    for (size_t l = 0; l < v->loops.n; l++) for (size_t i = 0; i < v->loops.p[l].n; i++) {
        const D2 q = v->loops.p[l].p[i];
        const D3 at = dadd(v->from, dmul(dsub(dadd(dmul(v->right, (q.c[0] - v->mid.c[0]) / v->f), dmul(v->up, (v->mid.c[1] - q.c[1]) / v->f)), v->back), v->away));
        const double x = ddot(at, way);
        out[0] = least(out[0], x); out[1] = most(out[1], x);
    }
}
/// Lays one that shows the thing aslant by the others: of any two pictures both have it from the same end to the same end along the way that is across both. That says how large it is there, and
/// where it is along each such way; where it is along what is left nobody knows of two pictures, nor does it matter.
static void tied(Sight *s, size_t n, size_t which, D3 mid, double longest) {
    Sight *q = &s[which];
    D3 move = {0};
    for (int times = 0; times < 4; times++) {
        double sum = 0., many = 0., a[3] = {0., 0., 0.}, b[2] = {0., 0.};
        for (int step = 0; step < 2; step++) {
            for (size_t i = 0; i < n; i++) {
                // By those that stand already.
                if (i == which || (i > which && axis_of(s[i].v.right) == 3 && axis_of(s[i].v.up) == 3)) continue;
                D3 w = dcross(q->v.back, s[i].v.back);
                const double sharp = dlen(w);
                double to[2], is[2];
                if (sharp < .25) continue;
                w = dmul(w, 1. / sharp);
                spans(&s[i], w, to); spans(q, w, is);
                if (!step) { sum += sharp * log((to[1] - to[0]) / most(is[1] - is[0], 1e-12)); many += sharp; continue; }
                const double x = ddot(w, q->v.right), y = ddot(w, q->v.up), off = (to[0] + to[1] - is[0] - is[1]) / 2.;
                a[0] += x * x; a[1] += x * y; a[2] += y * y; b[0] += x * off; b[1] += y * off;
            }
            if (!(many > 0.)) return;
            if (!step) {
                q->metre *= exp(within(sum / many, -1., 1.));
                stands(q, mid, longest);
                q->v.from = dadd(q->v.from, move);
            }
        }
        // The least move that does it.
        const double small = 1e-3 * (a[0] + a[2]), over = (a[0] + small) * (a[2] + small) - a[1] * a[1];
        const double x = ((a[2] + small) * b[0] - a[1] * b[1]) / over, y = ((a[0] + small) * b[1] - a[1] * b[0]) / over;
        const D3 by = dadd(dmul(q->v.right, x), dmul(q->v.up, y));
        move = dadd(move, by);
        q->v.from = dadd(q->v.from, by);
    }
}
static Box3 filled(const Grid *g, double *many) {
    Box3 b = {v3(INFINITY, INFINITY, INFINITY), v3(-INFINITY, -INFINITY, -INFINITY)};
    *many = 0.;
    for (size_t i = 0; i < g->d.n; i++) if (AT(g->d, i) < 0.f) {
        const V3 p = add(g->lo, mul(v3((float)(i % g->n[0]), (float)(i / g->n[0] % g->n[1]), (float)(i / g->n[0] / g->n[1])), g->cell));
        b.lo = lower(b.lo, p); b.hi = upper(b.hi, p);
        *many += 1.;
    }
    return b;
}

// ---- known cameras
/// Where the middle rays of all outlines meet, and how far from there it reaches at the most.
static void between(const Sight *s, size_t n, D3 *mid, double *far) {
    D3 at = {0};
    *far = 0.;
    for (size_t i = 0; i < n; i++) at = dadd(at, dmul(dsub(s[i].v.from, dmul(s[i].v.back, s[i].v.away)), 1. / (double)n));
    for (int times = 0; times < 200; times++) {
        D3 sum = {0};
        for (size_t i = 0; i < n; i++) {
            const RHewnView *v = &s[i].v;
            D3 w = dsub(dadd(dmul(v->right, ((s[i].box[0] + s[i].box[2]) / 2. - v->mid.c[0]) / v->f), dmul(v->up, (v->mid.c[1] - (s[i].box[1] + s[i].box[3]) / 2.) / v->f)), v->back);
            w = dmul(w, 1. / dlen(w));
            sum = dadd(sum, dmul(dadd(v->from, dmul(w, ddot(dsub(at, v->from), w))), 1. / (double)n));
        }
        at = sum;
    }
    *mid = at;
    for (size_t i = 0; i < n; i++) {
        double q[2];
        const double metre = hewn_at(&s[i].v, at, q);
        *far = most(*far, hypot(s[i].box[2] - s[i].box[0], s[i].box[3] - s[i].box[1]) / 2. * metre);
    }
}

// ---- what is told
static const char *listed(Mem *m, const char *all, const char *one) { return *all ? SAY("%s, %s", all, one) : one; }
static const char *length(Mem *m, double x) { return x < .01 ? SAY("%.1f mm", x * 1e3) : x < 1. ? SAY("%.1f cm", x * 100.) : SAY("%.2f m", x); }
static const char *text_of(Mem *m, Text t) { return SAY("%.*s", (int)t.n, t.p ? t.p : ""); }

bool hewn_seen(Mem *m, const HewnAsk *a, unsigned threads, RHewn *out, HewnSaid *said, const char **why) {
    const size_t n = a->pics.n;
    *out = (RHewn){0}; *said = (HewnSaid){0};
    if (!n || n > HEWN_MOST / 2) { *why = SAY("it takes 1 to %d pictures, not %zu", HEWN_MOST / 2, n); return false; }
    Sight *s = mem_grow(m, NULL, &(size_t){0}, n, sizeof *s);
    CutOf *cut = mem_grow(m, NULL, &(size_t){0}, n, sizeof *cut);
    PlateOf *plate = mem_grow(m, NULL, &(size_t){0}, n, sizeof *plate);
    const bool held = a->pics.p[0].has;
    for (size_t i = 0; i < n; i++) {
        if (a->pics.p[i].has != held) { *why = "pictures whose cameras match found (\"photo:..\") and others do not go together: give all by match, or all by the side they show"; return false; }
        if (!read_one(m, &a->pics.p[i], threads, &s[i], &cut[i], &plate[i], why)) return false;
        if (!held && !s[i].turned && n > 1) { *why = SAY("%s: say which side it shows: {\"path\": \"..\", \"turn\": \"front\"}, or a turn in degrees", s[i].pic->path); return false; }
        for (size_t k = 0; k < i && !held; k++) if (ddot(s[i].v.back, s[k].v.back) > .9998) { *why = SAY("%s and %s show the same side: one of them, or say the turn of each", s[k].pic->path, s[i].pic->path); return false; }
    }
    // Whether its left is its right.
    double even = 1.; bool any = false;
    for (size_t i = 0; i < n; i++) if (s[i].self) { any = true; even = least(even, s[i].even); }
    const bool mirror = a->mirror == 1 || (a->mirror < 0 && any && even > .93);
    for (size_t i = 0; i < n; i++) {
        outline(m, &s[i], &cut[i], &plate[i], mirror, threads);
        if (!s[i].v.loops.n) { *why = SAY("%s: what was found in it has no outline: say where it is, box=[x, y, x, y]", s[i].pic->path); return false; }
    }

    RHewn h = {.fine = a->fine, .round = 1.};
    double size[3] = {0., 0., 0.}, off[HEWN_MOST] = {0.}, longest = 0.;
    bool sized = true;
    if (held) {
        D3 mid; double far;
        between(s, n, &mid, &far);
        h.lo = dsub(mid, d3(far, far, far)); h.hi = dadd(mid, d3(far, far, far));
        for (int k = 0; k < 3; k++) size[k] = 2. * far;
    } else {
        if (!sizes(m, a, s, n, size, &sized, why)) return false;
        for (int k = 0; k < 3; k++) longest = most(longest, size[k]);
        for (int k = 0; k < 3; k++) if (!(size[k] > 0.)) size[k] = a->deep > 0. ? a->deep : longest;
        const D3 mid = d3(0., 0., size[2] / 2.);
        for (size_t i = 0; i < n; i++) {
            off[i] = fitted(m, &s[i], size);
            stands(&s[i], mid, longest);
        }
        h.lo = d3(-size[0] / 2., -size[1] / 2., 0.); h.hi = d3(size[0] / 2., size[1] / 2., size[2]);
    }
    if (!held) for (size_t i = 0; i < n; i++) if (axis_of(s[i].v.right) == 3 || axis_of(s[i].v.up) == 3) tied(s, n, i, d3(0., 0., size[2] / 2.), longest);
    for (size_t i = 0; i < n; i++) PUSH(m, h.views, s[i].v);
    // Nor so long where that is only a bound that it would reach to a camera.
    if (!held) for (int k = 0; k < 2; k++) {
        double near = INFINITY;
        for (size_t i = 0; i < n; i++) near = least(near, fabs(s[i].v.back.c[k]) > .25 ? s[i].v.away * .8 : INFINITY);
        for (int q = 0; q < 3; q++) if (q != k) near = most(sqrt(most(near * near - size[q] * size[q] / 4., 0.)), size[q] / 4.);
        if (size[k] / 2. > near) { size[k] = 2. * near; h.lo.c[k] = -near; h.hi.c[k] = near; }
    }
    // One alone, seen aslant: its mirror image is a second picture. Beside others one from near by or above is not: it would cut away what they have a little otherwise.
    if (mirror) for (size_t i = 0; i < n && h.views.n < HEWN_MOST; i++) {
        const RHewnView v = h.views.p[i];
        if (s[i].self || fabs(v.back.c[0]) > SQUARE || (n > 1 && (held || s[i].lens > 0. || fabs(s[i].tilt) > 3.))) continue;
        RHewnView o = v;
        o.name = recipe_words(SAY("%s, mirrored", s[i].pic->name));
        o.right = d3(v.right.c[0], -v.right.c[1], -v.right.c[2]); o.up.c[0] = -v.up.c[0]; o.back.c[0] = -v.back.c[0]; o.from.c[0] = -v.from.c[0];
        o.mid.c[0] = s[i].wide - v.mid.c[0];
        o.loops = (RD2sList){0};
        for (size_t l = 0; l < v.loops.n; l++) { D2s q = {0}; for (size_t k = 0; k < v.loops.p[l].n; k++) PUSH(m, q, ((D2){{s[i].wide - v.loops.p[l].p[k].c[0], v.loops.p[l].p[k].c[1]}})); PUSH(m, o.loops, q); }
        PUSH(m, h.views, o);
    }
    const Pair p = pair_of(&h.views, size, n);
    const char *by = NULL;
    bool guessed = false;
    h.first = p.is ? (uint32_t)p.a : 0; h.second = p.is ? (uint32_t)p.b : 0;
    if (!p.is) h.deep = a->deep;
    if ((*why = hewn_wrong(&h))) return false;
    if (a->round >= 0.) h.round = a->round;
    else { h.round = p.is ? roundness(m, &h, &p, threads, &by) : -1.; if (h.round < 0.) { h.round = 1.; guessed = true; } }
    h.round = round(h.round * 20.) / 20.;

    // A first look, for its box and what does not fit.
    Mem own;
    mem_open(&own);
    HewnLoose loose = {0};
    double many;
    Grid g = hewn_grid(&own, &h, coarse(&h), 160., threads, &loose);
    Box3 box = filled(&g, &many);
    // A way that no picture shows straight: how long it is there was only a bound, and where its middle is comes out now.
    bool open_[3] = {held, held, held};
    for (int k = 0; k < 3 && !held && p.is; k++) { open_[k] = true; for (size_t i = 0; i < n; i++) if (axis_of(s[i].v.right) == k || axis_of(s[i].v.up) == k) open_[k] = false; }
    if ((open_[0] || open_[1] || open_[2]) && many > 0.) {
        // Its box was only a guess: once more in the one that was found.
        const D3 pad = d3(2. * (double)g.cell, 2. * (double)g.cell, 2. * (double)g.cell);
        const D3 mid = dmul(dadd(h.lo, h.hi), .5);
        for (int k = 0; k < 3; k++) if (open_[k]) { h.lo.c[k] = (double)box.lo.c[k] - pad.c[k]; h.hi.c[k] = (double)box.hi.c[k] + pad.c[k]; }
        for (int k = 0; k < 2 && !held; k++) if (open_[k] && !(k == 0 && mirror)) {
            const double by = -(h.lo.c[k] + h.hi.c[k]) / 2.;
            h.lo.c[k] += by; h.hi.c[k] += by;
            for (size_t i = 0; i < h.views.n; i++) h.views.p[i].from.c[k] += by;
        }
        // The depth of one alone counts from its middle.
        if (!p.is) for (int k = 0; k < 3; k++) { const double r = most(mid.c[k] - h.lo.c[k], h.hi.c[k] - mid.c[k]); h.lo.c[k] = mid.c[k] - r; h.hi.c[k] = mid.c[k] + r; }
        g = hewn_grid(&own, &h, coarse(&h), 160., threads, &loose);
        box = filled(&g, &many);
    }
    if (!(many > 0.)) { mem_close(&own); *why = "their outlines have no room in common: is each side the right one (right is ITS right), and is the whole thing in each?"; return false; }
    const double cell = (double)g.cell;
    double worst = 1.; size_t least_ = 0;
    for (size_t i = 0; i < n; i++) { double past; const double is = hewn_covers(&own, &g, &h.views.p[i], &past); if (is < worst) { worst = is; least_ = i; } }
    mem_close(&own);
    // One alone is as deep as it came out.
    if (!p.is && !held) for (int k = 0; k < 3; k++) {
        if (fabs(h.views.p[0].back.c[k]) < SQUARE) continue;
        const double r = most((double)box.hi.c[k] - (h.lo.c[k] + h.hi.c[k]) / 2., cell) + cell, mid = (h.lo.c[k] + h.hi.c[k]) / 2.;
        h.lo.c[k] = mid - r; h.hi.c[k] = mid + r;
        if (k == 2) { const double up = -h.lo.c[2]; h.lo.c[2] += up; h.hi.c[2] += up; for (size_t i = 0; i < h.views.n; i++) h.views.p[i].from.c[2] += up; }
    }
    for (int k = 0; k < 3; k++) said->size[k] = (double)(box.hi.c[k] - box.lo.c[k]) + cell;
    said->litres = many * cell * cell * cell * 1e3;

    // ---- in words
    #define NOTE(...) PUSH(m, said->notes, SAY(__VA_ARGS__))
    const char *from = "", *unsure = "", *out_ = "", *level = "", *flat = "";
    for (size_t i = 0; i < n; i++) {
        from = listed(m, from, SAY("%s (by its %s)", s[i].pic->name, s[i].how));
        if (s[i].sure < .5f) unsure = listed(m, unsure, s[i].pic->name);
        if (s[i].runs) out_ = listed(m, out_, s[i].pic->name);
        if (!held && !s[i].tilted && fabs(s[i].tilt) < 1.) level = listed(m, level, s[i].pic->name);
        if (!held && !(s[i].lens > 0.)) flat = listed(m, flat, s[i].pic->name);
    }
    NOTE("pictures: %s x %s x %s (x, y, z), %.3g litres, from %s", length(m, said->size[0]), length(m, said->size[1]), length(m, said->size[2]), said->litres, from);
    // What nobody saw.
    const char *g_ = "";
    if (!sized) g_ = listed(m, g_, "its size (say height=, width= or length=)");
    if (!p.is) g_ = listed(m, g_, a->deep > 0. ? "its form in depth, puffed up from the outline to deep=" : SAY("all its depth, %s: as thick as its outline is wide (deep= says it, a picture from another side shows it)", length(m, said->size[fabs(h.views.p[0].back.c[0]) > .7 ? 0 : fabs(h.views.p[0].back.c[2]) > .7 ? 2 : 1])));
    else if (guessed) g_ = listed(m, g_, SAY("that it is oval where %s and %s cross (round=0: square, as a box; a picture from %s tells)", text_of(m, h.views.p[p.a].name), text_of(m, h.views.p[p.b].name), fabs(p.axis.c[2]) > .7 ? "above" : fabs(p.axis.c[1]) > .7 ? "the front" : "the side"));
    if (p.is) g_ = listed(m, g_, "the depth of parts that lie side by side in one picture (arms, legs), by how wide they are");
    if (*level) g_ = listed(m, g_, SAY("that the camera was level: %s (tilt=)", level));
    if (*flat) g_ = listed(m, g_, SAY("that it stood far off: %s (lens=)", flat));
    if (mirror && a->mirror < 0) g_ = listed(m, g_, SAY("that its left is as its right, %.0f%% alike (mirror=False)", even * 100.));
    if (*g_) NOTE("guessed: %s", g_);
    if (by && p.is) NOTE("%s where %s and %s cross, by %s: round=%.2g", h.round > .66 ? "oval" : h.round < .34 ? "square" : "half square", text_of(m, h.views.p[p.a].name), text_of(m, h.views.p[p.b].name), by, h.round);
    if (*unsure) NOTE("look at the outline of %s: it is hardly told from what is behind it; box= or polygon= says where it is", unsure);
    if (*out_) NOTE("%s: the thing runs out of the picture, it is cut off there", out_);
    for (size_t i = 0; i < n; i++) if (off[i] > .03) NOTE("%s has it %.0f%% %s than the others, and was %s: %s", s[i].pic->name, (exp(off[i]) - 1.) * 100., "otherwise proportioned", off[i] < .16 ? "stretched to fit" : "stretched by 15% only", off[i] < .16 ? "a camera that was not level or near does that" : "is it the same thing, whole, and the side right?");
    size_t bad = 0;
    for (size_t i = 0; i < n; i++) if (loose.share[i] > loose.share[bad]) bad = i;
    if (loose.share[bad] > .015) NOTE("%.0f%% of the outline in %s, round (%.0f, %.0f), has no room in the others: a side said wrong, another pose, or it is hidden there", loose.share[bad] * 100., s[bad].pic->name, loose.at[bad][0], loose.at[bad][1]);
    else if (worst < .97) NOTE("%.0f%% of the outline in %s is not covered", (1. - worst) * 100., s[least_].pic->name);
    #undef NOTE
    *out = h;
    return true;
}
