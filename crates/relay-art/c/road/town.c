// A town by its seed: its streets as lines, which plan.c then lays as it lays any other. What leads into it from outside ends at one of its gates and
// goes on inside as one of its streets.
#include "base/sort.h"
#include "road/road.h"

typedef struct { D2 at; double turn; } Gate;
LIST(Gate, Gates);
#define D2S_OF(m, ...) D2s_of(m, (const D2[]){__VA_ARGS__}, sizeof((const D2[]){__VA_ARGS__}) / sizeof(D2))
typedef struct { Mem *m; RRoads *out; const RRoad *said; const Ground *g; Rolls d; D2 mid; double r, land; uint64_t k; } Town;

/// A line of it. What would lie in water or off the land is left out from its end back.
static void street(Town *t, const char *kind, double width, double walk, D2s at) {
    const RoadKind *k = &SPOT(road_kinds, road_kind(recipe_words(kind))); RRoad r = {.kind = recipe_words(kind), .width = most(width, (double)t->g->step * 2.), .walk = walk, .plots = t->said->plots, .bridge = recipe_words(IS(t->said->bridge, "none") ? "none" : road_bridges[k->bridge]), .seed = t->said->seed * 31 + ++t->k};
    for (size_t i = 0; i < at.n; i++) {
        const D2 p = d2(within(at.p[i].c[0], -t->land, t->land), within(at.p[i].c[1], -t->land, t->land));
        if (!r.at.n || hypot(p.c[0] - LAST(r.at).c[0], p.c[1] - LAST(r.at).c[1]) > 0.6) PUSH(t->m, r.at, p);
    }
    while (r.at.n > 1 && t->g->wet.n) {
        const D2 p = LAST(r.at); const float half = t->g->step * (float)(t->g->n - 1) / 2.f; const size_t x = lower_n(place((double)(((float)p.c[0] + half) / t->g->step)), t->g->n - 1), y = lower_n(place((double)(((float)p.c[1] + half) / t->g->step)), t->g->n - 1);
        if (AT(t->g->wet, y * t->g->n + x) < 0.4f) break;
        r.at.n--;
    }
    if (r.at.n > 1) PUSH(t->m, *t->out, r);
}
static D2 out_at(const Town *t, double a, double r) { return d2(t->mid.c[0] + cos(a) * r, t->mid.c[1] + sin(a) * r); }
static void square_at(Town *t, D2 at, double wide_, double long_, double turn, const char *style) {
    const RRoad r = {.kind = recipe_words("square"), .at = D2s_of(t->m, &at, 1), .width = wide_, .long_ = long_, .turn = turn * 180. / PI64, .plots = t->said->plots, .style = recipe_words(style), .bridge = recipe_words("none"), .seed = t->said->seed * 31 + ++t->k};
    PUSH(t->m, *t->out, r);
}
static double about(Town *t, double x, double by) { return x * FROM(t->d, 1. - by, 1. + by); }

/// Streets that lead away from a square, a ring that joins them, lanes behind.
static void grown(Town *t, Gates gates) {
    LIST(double, Turns); Turns a = {0}; const double r = t->r, sq = within(r * 0.42, 20., 46.); const double turn = radians(t->said->turn);
    for (size_t i = 0; i < gates.n; i++) PUSH(t->m, a, gates.p[i].turn);
    if (!a.n) PUSH(t->m, a, turn + FROM(t->d, -0.3, 0.3));
    const size_t want = 4 + many_of(FROM(t->d, 0., 2.99)) + (r > 130. ? 1 : 0);
    while (a.n < want) {
        // One more where two are farthest apart.
        size_t best = 0; double wide_ = -1., at = 0.;
        for (size_t i = 0; i < a.n; i++) { double next = TAU64; for (size_t j = 0; j < a.n; j++) if (j != i) next = least(next, rest64(a.p[j] - a.p[i], TAU64)); if (next > wide_) { wide_ = next; best = i; } }
        at = a.p[best] + wide_ * (a.n == 1 ? FROM(t->d, 0.42, 0.58) : FROM(t->d, 0.40, 0.60));
        PUSH(t->m, a, rest64(at, TAU64));
    }
    for (size_t i = 1; i < a.n; i++) for (size_t j = i; j && rest64(a.p[j], TAU64) < rest64(a.p[j - 1], TAU64); j--) { const double x = a.p[j]; a.p[j] = a.p[j - 1]; a.p[j - 1] = x; }
    // Its dice one after the other: in one call, or in one sum, each compiler asks in an order of its own.
    const double along = about(t, sq, 0.12), across = about(t, sq * 0.82, 0.12), turned = turn + FROM(t->d, -0.2, 0.2);
    square_at(t, t->mid, along, across, turned, "old");
    D2s ring = {0}, second = {0}; const double inner = within(r * 0.60, sq * 0.75 + 16., r * 0.8);
    for (size_t i = 0; i < a.n; i++) {
        const double x = rest64(a.p[i], TAU64), next = rest64(a.p[(i + 1) % a.n], TAU64), gap = rest64(next - x, TAU64) > 0. ? rest64(next - x, TAU64) : TAU64; const Gate *g = NULL; D2s line = {0}; const double bend = FROM(t->d, -0.16, 0.16), far = r * FROM(t->d, 0.90, 1.0), wide_ = FROM(t->d, 4.4, 5.6);
        for (size_t k = 0; k < gates.n; k++) if (fabs(rest64(gates.p[k].turn - x + PI64, TAU64) - PI64) < 1e-6) g = &gates.p[k];
        PUSH(t->m, line, out_at(t, x, sq * 0.2)); PUSH(t->m, line, out_at(t, x + bend * 0.3, sq * 0.8)); PUSH(t->m, line, out_at(t, x + bend, inner)); PUSH(t->m, line, g ? g->at : out_at(t, x + bend * 0.4, far));
        street(t, "cobble", g ? 6. : wide_, g ? 1.6 : 1.3, line);
        PUSH(t->m, ring, out_at(t, x + bend, inner));
        const size_t many = upper_n(many_of(round(gap * inner / 26.)), 1);
        for (size_t j = 1; j < many; j++) PUSH(t->m, ring, out_at(t, x + bend + (gap - bend) * (double)j / (double)many, inner * FROM(t->d, 0.93, 1.07)));
        // A lane behind the houses, where there is room for one.
        if (gap * r * 0.86 > 38. && r > 60.) { const double o = r * FROM(t->d, 0.82, 0.9); second.n = 0; for (int j = 0; j <= 3; j++) PUSH(t->m, second, out_at(t, x + bend * 0.5 + (gap - bend * 0.5) * j / 3., o * FROM(t->d, 0.97, 1.03))); street(t, "lane", 3., 0., D2s_of(t->m, second.p, second.n)); }
    }
    PUSH(t->m, ring, ring.p[0]);
    street(t, "cobble", FROM(t->d, 4.0, 4.8), 1.1, ring);
}
/// Blocks between straight streets, one of them left open.
static void squared(Town *t, Gates gates) {
    const double turn = radians(t->said->turn), cs = cos(turn), sn = sin(turn), r = t->r; const size_t nx = upper_n(many_of(round(r * 2. / 62.)), 2), ny = upper_n(many_of(round(r * 2. / 50.)), 2); const double bx = r * 2. / (double)nx, by = r * 2. / (double)ny; const size_t sx = (nx - 1) / 2, sy = (ny - 1) / 2; D2s ends = {0};
#define PLACE(x, y) d2(t->mid.c[0] + (x) * cs - (y) * sn, t->mid.c[1] + (x) * sn + (y) * cs)
    for (int way = 0; way < 2; way++) {
        const size_t n = way ? ny : nx;
        for (size_t i = 0; i <= n; i++) {
            const double at = -r + (way ? by : bx) * (double)i, reach = i == 0 || i == n ? r : r + 15.; const bool main_ = i == (way ? sy + 1 : sx); D2s line = {0};
            for (int e = -1; e < 2; e += 2) PUSH(t->m, line, way ? PLACE(reach * e, at) : PLACE(at, reach * e));
            if (i && i < n) for (int e = 0; e < 2; e++) PUSH(t->m, ends, line.p[e]);
            street(t, "street", main_ ? 9. : 6.6, main_ ? 2.8 : 2.1, line);
        }
    }
    const double w = bx - (6.6 + 9.) / 2. - 2. * 2.6, h = by - (6.6 + 9.) / 2. - 2. * 2.6;
    if (w > 12. && h > 12.) square_at(t, PLACE(-r + bx * ((double)sx + 0.5) + 0.35 * (sx ? 0. : 1.), -r + by * ((double)sy + 0.5)), w, h, turn, "straight");
    // A road from outside goes on to the nearest street's end.
    for (size_t k = 0; k < gates.n && ends.n; k++) {
        const D2 p = gates.p[k].at; size_t best = 0;
        for (size_t i = 1; i < ends.n; i++) if (hypot(ends.p[i].c[0] - p.c[0], ends.p[i].c[1] - p.c[1]) < hypot(ends.p[best].c[0] - p.c[0], ends.p[best].c[1] - p.c[1])) best = i;
        street(t, "street", 6.6, 2.1, D2S_OF(t->m, p, ends.p[best]));
    }
#undef PLACE
}
/// One long street with a green beside it, and ways that leave it by turns.
static void strung(Town *t, Gates gates) {
    const double turn = gates.n ? gates.p[0].turn : radians(t->said->turn), r = t->r; double other = turn + PI64 + FROM(t->d, -0.35, 0.35); D2 a = out_at(t, turn, r), b; D2s main_ = {0};
    if (gates.n) a = gates.p[0].at;
    size_t far = 0; double best = 0.;
    for (size_t i = 1; i < gates.n; i++) { const double x = PI64 - fabs(rest64(gates.p[i].turn - turn, TAU64) - PI64); if (x > best) { best = x; far = i; } }
    if (best > 1.6) other = gates.p[far].turn; else far = 0;
    b = far ? gates.p[far].at : out_at(t, other, r);
    const double nx = -sin(turn), ny = cos(turn), far_ = FROM(t->d, 5., 11.), bow = far_ * (NEXT(t->d) < 0.5 ? -1. : 1.);
    PUSH(t->m, main_, a); PUSH(t->m, main_, d2((a.c[0] + t->mid.c[0]) / 2. + nx * bow, (a.c[1] + t->mid.c[1]) / 2. + ny * bow)); PUSH(t->m, main_, t->mid); PUSH(t->m, main_, d2((b.c[0] + t->mid.c[0]) / 2. - nx * bow * 0.8, (b.c[1] + t->mid.c[1]) / 2. - ny * bow * 0.8)); PUSH(t->m, main_, b);
    street(t, "street", 6., 1.8, main_);
    const double sq = within(r * 0.3, 16., 26.), side = NEXT(t->d) < 0.5 ? -1. : 1., mean = atan2(b.c[1] - a.c[1], b.c[0] - a.c[0]);
    square_at(t, t->mid, sq * 1.3, sq * 0.95, mean, "old");
    const size_t many = 2 + many_of(r / 45.); double way = -side;
    for (size_t i = 0; i < many; i++) {
        const double u = ((double)i + 0.8 + FROM(t->d, -0.15, 0.15)) / ((double)many + 0.6), s = u * 2. - 1., x = s < 0. ? a.c[0] + (t->mid.c[0] - a.c[0]) * (1. + s) : t->mid.c[0] + (b.c[0] - t->mid.c[0]) * s, y = s < 0. ? a.c[1] + (t->mid.c[1] - a.c[1]) * (1. + s) : t->mid.c[1] + (b.c[1] - t->mid.c[1]) * s, l = r * FROM(t->d, 0.45, 0.75), lean = mean + PI64 / 2. * way + FROM(t->d, -0.3, 0.3), curl = FROM(t->d, -0.4, 0.4); D2s line = {0};
        if (fabs(s) * r < sq * 0.65 + 9.) { way = -way; continue; }
        // It begins across the street, so that they meet wherever that has bent to.
        PUSH(t->m, line, d2(x - cos(lean) * 14., y - sin(lean) * 14.)); PUSH(t->m, line, d2(x + cos(lean) * l * 0.5, y + sin(lean) * l * 0.5)); PUSH(t->m, line, d2(x + cos(lean) * l * 0.5 + cos(lean + curl) * l * 0.5, y + sin(lean) * l * 0.5 + sin(lean + curl) * l * 0.5));
        street(t, "gravel", 3.6, 0., line);
        way = -way;
    }
}

/// Where a line goes in and out of a town: it is cut there, and each place is a gate.
static void gated(Mem *m, const RRoad *r, D2 mid, double by, RRoads *out, Gates *gates) {
    RRoad part = *r; bool in = hypot(r->at.p[0].c[0] - mid.c[0], r->at.p[0].c[1] - mid.c[1]) < by;
    part.at = (D2s){0};
    if (!in) PUSH(m, part.at, r->at.p[0]);
    for (size_t i = 0; i + 1 < r->at.n; i++) {
        const D2 a = r->at.p[i], b = r->at.p[i + 1]; const double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], qx = a.c[0] - mid.c[0], qy = a.c[1] - mid.c[1], A = x * x + y * y, B = 2. * (qx * x + qy * y), C = qx * qx + qy * qy - by * by, D = B * B - 4. * A * C;
        if (D > 0. && A > 1e-9) for (int k = 0; k < 2; k++) {
            const double t = (-B + (k ? 1. : -1.) * sqrt(D)) / (2. * A); const D2 p = d2(a.c[0] + x * t, a.c[1] + y * t);
            if (!(t > 0. && t < 1.) || gates->n > 11) continue;
            PUSH(m, *gates, (Gate){p, rest64(atan2(p.c[1] - mid.c[1], p.c[0] - mid.c[0]), TAU64)});
            PUSH(m, part.at, p);
            if (!in) { if (part.at.n > 1) PUSH(m, *out, part); part.at = (D2s){0}; }
            in = !in;
        }
        if (!in) PUSH(m, part.at, b);
    }
    if (!in && part.at.n > 1) PUSH(m, *out, part);
}
Why road_towns(Mem *m, const RRoads *said, const Ground *g, RRoads *out) {
    RRoads now = {0}; const double land = (double)(g->step * (float)(g->n - 1) / 2.f);
    for (size_t i = 0; i < said->n; i++) PUSH(m, now, said->p[i]);
    for (size_t i = 0; i < said->n; i++) {
        const RRoad *r = &said->p[i]; Gates gates = {0}; RRoads next = {0};
        if (!IS(r->kind, "town")) continue;
        const D2 mid = AT(r->at, 0); const double by = r->width / 2.;
        if (fabs(mid.c[0]) + by > land || fabs(mid.c[1]) + by > land) return wild_why(m, "a town %s metres across at (%s, %s) goes over the edge of the land, which is %s metres each way from its middle", wild_shown(m, r->width), wild_shown(m, mid.c[0]), wild_shown(m, mid.c[1]), wild_shown(m, land));
        for (size_t k = 0; k < now.n; k++) {
            const RRoad *o = &now.p[k]; const uint32_t is = road_kind(o->kind);
            if (is >= ROAD_KINDS || is == ROAD_SQUARE || is == ROAD_RAIL || road_line(is) || o->at.n < 2) { if (!IS(o->kind, "town") || !recipe_same(recipe_way_RRoad(), o, r)) PUSH(m, next, *o); continue; }
            gated(m, o, mid, IS(r->style, "grid") ? by * 1.42 + 14. : by, &next, &gates);
        }
        now = next;
        Town t = {.m = m, .out = &now, .said = r, .g = g, .d = rolls_new(r->seed, 0x70317), .mid = mid, .r = by, .land = land - 0.5};
        if (IS(r->style, "grid")) squared(&t, gates);
        else if (IS(r->style, "village")) strung(&t, gates);
        else grown(&t, gates);
    }
    *out = now;
    return NULL;
}
