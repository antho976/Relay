// Things broken and dented by themselves, for the checkers:
//   test apart <threads>    a box, a wall, a plank, a pane, a pot, a chair of ten boxes, each broken as every stuff: closed, all of it there, broken faces told
//   test dents <threads>    the same hit in two places as every stuff
//   test torn <threads>     a wall, one of single bricks, a coat, a plank, a slab and a pot torn off along a line, through at a place (torn.h): closed, as much as
//                           there was, all of one side there and none of the other, and nothing hanging in the air
//   test weight <n>         n walls broken by dice: nothing stands that could not (weigh.h), reckoned in another way too
//   test bad <n>            n of all that spoilt: numbers that are none, meshes open or of nothing
// run: apart 1
// run: dents 1
// run: torn 1
// run: weight 24
// run: bad 60
// threads: apart 8
// threads: dents 8
// threads: torn 8
#include <stdio.h>
#include <stdlib.h>
#include "crack/in.h"
#include "crack/torn.h"
#include "crack/weigh.h"

static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void box(Mem *m, V3s *at, Tris *t, D3 lo, D3 hi) {
    static const uint32_t SIDE[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}}; const uint32_t o = (uint32_t)at->n;
    for (int i = 0; i < 8; i++) PUSH(m, *at, v3((float)(i & 1 ? hi : lo).c[0], (float)(i & 2 ? hi : lo).c[1], (float)(i & 4 ? hi : lo).c[2]));
    for (int i = 0; i < 6; i++) for (int k = 1; k < 3; k++) PUSH(m, *t, ((Tri){{o + SIDE[i][0], o + SIDE[i][k], o + SIDE[i][k + 1]}}));
}
/// Turned about z, from the axis to the axis, outside anticlockwise.
static void lathed(Mem *m, V3s *at, Tris *t, const double (*rz)[2], uint32_t n, uint32_t sides) {
    const uint32_t o = (uint32_t)at->n;
    PUSH(m, *at, v3(0.f, 0.f, (float)rz[0][1]));
    for (uint32_t i = 1; i + 1 < n; i++) for (uint32_t k = 0; k < sides; k++) { const double a = (double)k / sides * TAU_; PUSH(m, *at, v3((float)(cos(a) * rz[i][0]), (float)(sin(a) * rz[i][0]), (float)rz[i][1])); }
    PUSH(m, *at, v3(0.f, 0.f, (float)rz[n - 1][1]));
    const uint32_t last = (uint32_t)at->n - 1;
    for (uint32_t k = 0; k < sides; k++) {
        const uint32_t j = (k + 1) % sides;
        PUSH(m, *t, ((Tri){{o, o + 1 + j, o + 1 + k}})); PUSH(m, *t, ((Tri){{last, last - sides + k, last - sides + j}}));
        for (uint32_t i = 0; i + 3 < n; i++) { const uint32_t p = o + 1 + i * sides + k, q = o + 1 + i * sides + j; PUSH(m, *t, ((Tri){{p, q, q + sides}})); PUSH(m, *t, ((Tri){{p, q + sides, p + sides}})); }
    }
}
enum { THINGS = 6 };
static Mesh thing(Mem *m, int k) {
    static const double POT[][2] = {{0., 0.}, {.05, 0.}, {.09, .1}, {.085, .23}, {.045, .28}, {.06, .33}, {.055, .332}, {.039, .28}, {.079, .228}, {.084, .102}, {.045, .012}, {0., .012}};
    V3s at = {0}; Tris t = {0};
    if (k == 0) box(m, &at, &t, d3(-.2, -.2, 0.), d3(.2, .2, .4));
    if (k == 1) box(m, &at, &t, d3(-1., -.12, 0.), d3(1., .12, 1.6));
    if (k == 2) box(m, &at, &t, d3(-.6, -.07, 0.), d3(.6, .07, .025));
    if (k == 3) box(m, &at, &t, d3(-.3, -.003, 0.), d3(.3, .003, .8));
    if (k == 4) lathed(m, &at, &t, POT, (uint32_t)(sizeof POT / sizeof *POT), 24);
    if (k == 5) {
        box(m, &at, &t, d3(-.2, -.2, .43), d3(.2, .2, .46));
        for (int i = 0; i < 4; i++) { const double x = i & 1 ? .18 : -.18, y = i & 2 ? .18 : -.18; box(m, &at, &t, d3(x - .02, y - .02, 0.), d3(x + .02, y + .02, .43)); }
        for (int i = 0; i < 2; i++) { const double x = i ? .18 : -.18; box(m, &at, &t, d3(x - .02, .16, .46), d3(x + .02, .2, .95)); box(m, &at, &t, d3(-.16, .17, .6 + i * .2), d3(.16, .19, .68 + i * .2)); }
    }
    Mesh o = mesh_of_tris(m, at, t); Ids mat = {0};
    for (size_t i = 0; i < t.n; i++) PUSH(m, mat, 2);
    set_u32(m, &o, "mat", BY_FACE, mat);
    solid_box_uv(m, &o, 3, 1., (D2){{0., 0.}});
    return o;
}
static double holds(const Mesh *of) {
    Mem own; mem_open(&own); const Mesh t = mesh_triangulate(&own, of); double v = 0.;
    for (size_t f = 0; f < faces_of(&t); f++) { const Tri3 x = tri3_at(&t, f); v += ddot(wide(x.p[0]), dcross(wide(x.p[1]), wide(x.p[2]))) / 6.; }
    mem_close(&own);
    return v;
}
static bool bad_(const char *what, int k, int of) { printf("%s: thing %d as %s\n", what, k, crack_stuffs[of]); return false; }
static bool shut_(const Mesh *of) { const Report r = mesh_report(of, 1); return !r.open; }
static bool apart_all(unsigned threads) {
    for (int k = 0; k < THINGS; k++) for (int s = 0; s < CRACK_STUFFS; s++) {
        Mem own, *m = &own; mem_open(m);
        const Mesh whole_ = thing(m, k), *parts[1] = {&whole_}; const D3 hit = k == 3 ? d3(.05, 0., .5) : d3(.1, -.1, .2);
        const Crack how = {.of = (CrackStuff)s, .n = 11, .seed = (uint64_t)k + 3, .along = d3(1., 1., 1.), .hit = k % 2 ? &hit : NULL}; Meshes out = {0}; V3s mid = {0};
        const Why why = crack_pieces(m, parts, 1, &how, 7, threads, &out, &mid);
        if (why) { printf("%s\n", why); return bad_("refused", k, s); }
        double all = 0.; size_t shown = 0;
        for (size_t i = 0; i < out.n; i++) {
            const Mesh *p = &out.p[i]; const Ids *mat = u32s(p, "mat");
            all += holds(p);
            if (!shut_(p)) return bad_("a piece is open", k, s);
            for (size_t f = 0; mat && f < mat->n; f++) { if (mat->p[f] != 7 && mat->p[f] != 2) return bad_("a face of no material", k, s); shown += mat->p[f] == 7; }
            put(p->at.p, p->at.n * sizeof *p->at.p); put(p->corners.p, p->corners.n * sizeof *p->corners.p); put(&mid.p[i], sizeof mid.p[i]);
        }
        // The chair's boxes and all else are there still, but for crumbs; sheet that is bent holds what it holds.
        const double was = holds(&whole_);
        if (s != CRACK_SHEET && fabs(all - was) > .012 * was) { printf("%g of %g\n", all, was); return bad_("some of it is gone", k, s); }
        if (out.n < 2 || !shown) return bad_("not broken", k, s);
        // Bricks are as large as they are, and a wall of glue is a wall.
        if (k < 5 && s != CRACK_BRICK && s != CRACK_PLASTER && (out.n < 9 || out.n > 14)) { printf("%zu pieces\n", out.n); return bad_("not as many as were asked for", k, s); }
        mem_close(m);
    }
    return true;
}
static bool dents_all(unsigned threads) {
    for (int k = 0; k < THINGS; k++) for (int s = 0; s < CRACK_STUFFS; s++) {
        Mem own, *m = &own; mem_open(m);
        const Mesh whole_ = thing(m, k); Dented how = {.of = s, .seed = 5, .r = k == 2 || k == 4 ? .03 : k == 3 ? .05 : 0.}; Mesh out;
        PUSH(m, how.at, d3(.1, -.1, .2)); PUSH(m, how.at, d3(-.1, .1, .4));
        const Why why = crack_dent(m, &whole_, &how, threads, &out);
        if (why) { printf("%s\n", why); return bad_("refused", k, s); }
        const double was = holds(&whole_), is = holds(&out);
        if (!shut_(&out)) return bad_("open where it was hit", k, s);
        if (!(is < was * 1.01) || is < was * .55) { printf("%g of %g\n", is, was); return bad_("too much of it", k, s); }
        put(out.at.p, out.at.n * sizeof *out.at.p); put(out.corners.p, out.corners.n * sizeof *out.corners.p);
        mem_close(m);
    }
    return true;
}
/// A wall of single bricks, two skins of it, a hair between them.
static size_t bricks_of(Mem *m, Mesh *out, size_t most_) {
    size_t n = 0;
    for (int c = 0; c < 20; c++) for (int s = 0; s < 2; s++) for (int i = 0; i < 9 && n < most_; i++) {
        const double x = i * .25 + (c % 2 ? -.125 : 0.), y = s * .125, z = c * .075; V3s at = {0}; Tris t = {0}; Ids mat = {0};
        box(m, &at, &t, d3(x, y, z), d3(x + .24, y + .115, z + .065));
        for (size_t f = 0; f < t.n; f++) PUSH(m, mat, 2);
        out[n] = mesh_of_tris(m, at, t); set_u32(m, &out[n], "mat", BY_FACE, mat); solid_box_uv(m, &out[n], 3, 1., (D2){{0., 0.}}); n++;
    }
    return n;
}
enum { TORNS = 9, SINGLES = 360 };
static bool torn_all(unsigned threads) {
    static const int OF[TORNS] = {CRACK_BRICK, CRACK_BRICK, CRACK_BRICK, CRACK_PLASTER, CRACK_PLASTER, CRACK_WOOD, CRACK_STONE, CRACK_STONE, CRACK_GLASS};
    for (int k = 0; k < TORNS; k++) {
        Mem own, *m = &own; mem_open(m); Mesh single[SINGLES]; const Mesh *parts[SINGLES]; size_t many = 1; V3s at = {0}; Tris t = {0};
        if (k == 2) many = bricks_of(m, single, SINGLES);
        else if (k == 3 || k == 4) { box(m, &at, &t, d3(0., -.015, 0.), d3(2., 0., 1.5)); single[0] = mesh_of_tris(m, at, t); solid_box_uv(m, &single[0], 3, 1., (D2){{0., 0.}}); }
        else single[0] = thing(m, k < 2 ? 1 : k == 5 ? 2 : k == 6 ? 1 : k == 7 ? 4 : 3);
        for (size_t i = 0; i < many; i++) parts[i] = &single[i];
        Torn_ how = {.of = (CrackStuff)OF[k], .bite = k == 7 ? .1 : k == 8 ? .2 : .4, .joint = .01, .seed = 3 + (uint64_t)k, .most_ = 300, .slot = 7, .threads = threads, .mortar = k == 2, .mortar_slot = 9}; TornPieces out = {0}; TornParts was = {0};
        const D3 lo = k == 2 ? d3(1.1, 0., -.1) : k == 3 ? d3(1., 0., -.1) : d3(.2, 0., -.1), hi = k == 2 ? d3(.9, 0., 1.7) : k == 3 ? d3(.8, 0., 1.7) : d3(.3, 0., 1.9);
        if (k == 1) PUSH(m, how.at, d3(0., 0., .8)); else if (k == 5) PUSH(m, how.at, d3(.1, 0., .0125)); else if (k == 4) how.much = .3; else if (k == 7) { PUSH(m, how.along, d3(-.3, 0., .2)); PUSH(m, how.along, d3(.3, 0., .22)); } else { PUSH(m, how.along, lo); PUSH(m, how.along, hi); }
        if (k == 3 || k == 4) { how.faces = true; how.out = d3(0., -1., 0.); }
        // Behind this coat the wall ends before the line does: nothing of it hangs far out there.
        if (k == 3) { V3s w = {0}; Tris b = {0}; box(m, &w, &b, d3(1.2, .01, 0.), d3(2., .1, 1.5)); for (size_t i = 0; i < b.n; i++) PUSH(m, how.on, ((Tri3){{w.p[b.p[i].v[0]], w.p[b.p[i].v[1]], w.p[b.p[i].v[2]]}})); }
        const Why why = torn_off(m, parts, many, &how, &out, &was);
        if (why) { printf("%s\n", why); return bad_("refused", k, OF[k]); }
        double all = 0., stands = 0., left = 0.; size_t shown = 0, fell = 0;
        for (size_t i = 0; i < many; i++) all += holds(parts[i]);
        for (size_t i = 0; i < was.n; i++) if (was.p[i].is != TORN_CUT) { *(was.p[i].is == TORN_FELL ? &left : &stands) += holds(parts[i]); fell += was.p[i].is == TORN_FELL; put(&was.p[i].is, sizeof was.p[i].is); put(&was.p[i].by, sizeof was.p[i].by); }
        for (size_t i = 0; i < out.n; i++) {
            const Mesh *p = &out.p[i].mesh; const Ids *mat = u32s(p, "mat");
            if (!shut_(p)) return bad_("a piece is open", k, OF[k]);
            if (out.p[i].from != UINT32_MAX) *(out.p[i].fell ? &left : &stands) += holds(p);
            fell += out.p[i].fell;
            for (size_t v = 0; k == 3 && !out.p[i].fell && v < p->at.n; v++) if (p->at.p[v].c[0] < 1.f) return bad_("plaster where there is no wall", k, OF[k]);
            for (size_t f = 0; mat && f < mat->n; f++) shown += mat->p[f] == 7;
            put(p->at.p, p->at.n * sizeof *p->at.p); put(p->corners.p, p->corners.n * sizeof *p->corners.p);
        }
        // Joints opened and cracks sawn take a little; what fell deep in the gone part may be more than was asked for.
        // A board of .14 by .025 ends in splinters: its broken faces reach far along it, and most look across the grain, not along it.
        if (k == 5) {
            double lo_ = INFINITY, hi_ = -INFINITY, side = 0., end = 0.;
            for (size_t i = 0; i < out.n; i++) if (!out.p[i].fell) {
                const Mesh *p = &out.p[i].mesh; const Ids *mat = u32s(p, "mat");
                for (size_t f = 0; mat && f < mat->n; f++) if (mat->p[f] == 7) {
                    const D3 n = wide(face_way(p, f)); side += hypot(n.c[1], n.c[2]); end += fabs(n.c[0]);
                    for (size_t c = p->from.p[f]; c < p->from.p[f + 1]; c++) { const double x = (double)p->at.p[p->corners.p[c]].c[0]; lo_ = least(lo_, x); hi_ = most(hi_, x); }
                }
            }
            if (!(hi_ - lo_ > 0.14) || !(side > end * 2.)) { printf("%.3f m of splinters, %.4f along, %.4f across\n", hi_ - lo_, side, end); return bad_("wood is snapped, not split", k, OF[k]); }
        }
        printf("%d as %s: %.3f stand, %.3f fell of %.3f, %zu pieces\n", k, crack_stuffs[OF[k]], stands, left, all, fell);
        if (!(stands + left < all * 1.04) || (k != 7 && stands + left < all * (k == 3 ? .7 : k < 2 || k == 4 ? .8 : .95)) || !fell || !shown || !(stands > all * .2) || !(left > all * .005)) return bad_("too much or too little of it", k, OF[k]);
        if (k == 4 && fabs(stands / all - .7) > .12) return bad_("not as much off as was asked for", k, OF[k]);
        mem_close(m);
    }
    return true;
}
// ---- by weight: each wall broken by dice is reckoned again in another way than weigh.c does it
enum { LONG_ = 12, HIGH_ = 30, DEEP_ = 2, LAID = (LONG_ + 1) * HIGH_ * DEEP_ };
typedef struct { double lo[3], hi[3]; bool is, whole_; } Laid;       // along the wall, up, through it
static bool next_to(const Laid *a, const Laid *b, int *way, double *area, double lo[3], double hi[3]) {
    int over = 0; *way = -1; *area = 1.;
    for (int k = 0; k < 3; k++) { lo[k] = most(a->lo[k], b->lo[k]); hi[k] = least(a->hi[k], b->hi[k]); if (hi[k] - lo[k] > 0.004) { over++; *area *= hi[k] - lo[k]; } else if (hi[k] - lo[k] > -0.03) *way = k; }
    return over == 2 && *way >= 0;
}
/// Could all that stands past `x` (to the side `sign`) turn down about an edge of what holds it, against 1.4 times all that mortar bears anywhere, and a tenth more?
static bool falls_over(const Laid *l, size_t n, double x, double sign) {
    static uint8_t of[LAID]; bool more = true;
    // 1: past it and hanging, as far as is known; 2: past it, and it goes down to the ground on that side.
    for (size_t i = 0; i < n; i++) of[i] = l[i].is && ((l[i].lo[0] + l[i].hi[0]) / 2. - x) * sign > 0. ? l[i].lo[1] < 0.01 ? 2 : 1 : 0;
    int way; double area, lo[3], hi[3];
    while (more) { more = false; for (size_t i = 0; i < n; i++) for (size_t k = 0; of[i] == 2 && k < n; k++) if (of[k] == 1 && next_to(&l[i], &l[k], &way, &area, lo, hi)) { of[k] = 2; more = true; } }
    // One after another of what hangs together.
    for (size_t from = 0; from < n; from++) {
        if (of[from] != 1) continue;
        static size_t set[LAID]; size_t many = 0; double heavy = 0., at = 0.; set[many++] = from; of[from] = 3;
        for (size_t i = 0; i < many; i++) for (size_t k = 0; k < n; k++) if (of[k] == 1 && next_to(&l[set[i]], &l[k], &way, &area, lo, hi)) { of[k] = 3; set[many++] = k; }
        for (size_t i = 0; i < many; i++) { const Laid *b = &l[set[i]]; const double w = (b->hi[0] - b->lo[0]) * (b->hi[1] - b->lo[1]) * (b->hi[2] - b->lo[2]) * WEIGH_HEAVY * (b->whole_ ? 1. : 0.); heavy += w; at += w * (b->lo[0] + b->hi[0]) / 2.; }
        if (!(heavy > 0.)) goto done;
        at /= heavy;
        typedef struct { double lo[3], hi[3], area; int way; bool under; } Held_; static Held_ by[LAID * 8]; size_t holds_ = 0;
        for (size_t i = 0; i < many; i++) for (size_t k = 0; k < n; k++) if (l[k].is && of[k] != 3 && next_to(&l[set[i]], &l[k], &way, &area, lo, hi) && holds_ < LAID * 8) { Held_ *h = &by[holds_++]; memcpy(h->lo, lo, sizeof lo); memcpy(h->hi, hi, sizeof hi); h->area = area; h->way = way; h->under = way == 1 && l[k].hi[1] < l[set[i]].hi[1]; }
        for (size_t p = 0; p < holds_; p++) for (int corner = 0; corner < 4; corner++) {
            // It turns outward and down about this edge: past it goes down, over it goes out.
            const double px = corner & 1 ? by[p].hi[0] : by[p].lo[0], py = corner & 2 ? by[p].hi[1] : by[p].lo[1], arm = (at - px) * sign; double bears = 0.; bool may = arm > 0.;
            for (size_t i = 0; i < holds_ && may; i++) {
                const Held_ *h = &by[i]; const double ends[2] = {(h->lo[0] - px) * sign, (h->hi[0] - px) * sign}, tops[2] = {h->lo[1] - py, h->hi[1] - py}; double off = 0., on_ = 0., slide;
                for (int e = 0; e < 2; e++) {
                    // How fast its two faces part there: a lying joint by how far out it is, an upright one by how high.
                    const double part = h->way == 1 ? (h->under ? -ends[e] : ends[e]) : h->way == 0 ? tops[e] : 0.;
                    off += most(part, 0.) / 2.; on_ = most(on_, -part);
                }
                slide = h->way == 1 ? fabs(tops[0] + tops[1]) / 2. : h->way == 0 ? (fabs(ends[0]) + fabs(ends[1])) / 2. : hypot((ends[0] + ends[1]) / 2., (tops[0] + tops[1]) / 2.) + 0.1;
                if (on_ > 0.012) may = false;        // it would have to go into what holds it
                bears += h->area * 1.4 * ((h->way == 1 ? WEIGH_PULL_LYING : WEIGH_PULL_UPRIGHT) * off + WEIGH_SHEAR * slide);
            }
            if (may && heavy * arm > bears * 1.1) { printf("%zu bricks of %.0f N past %g, %.3f m out, are held by %.0f Nm of %.0f\n", many, heavy, x, arm, bears, heavy * arm); return true; }
        }
done:
        for (size_t i = 0; i < many; i++) of[set[i]] = 4;
    }
    return false;
}
static size_t laid_wall(Laid *l) {
    size_t n = 0;
    for (int c = 0; c < HIGH_; c++) for (int s = 0; s < DEEP_; s++) for (int i = 0; i <= LONG_; i++) {
        const double from = i * .25 - (c % 2 ? .125 : 0.), x = most(from, 0.), to = least(from + .24, (int)LONG_ * .25);
        if (to - x < .05) continue;
        l[n++] = (Laid){{x, c * .075, s * .125}, {to, c * .075 + .065, s * .125 + .115}, true, true};
    }
    return n;
}
/// masonry_weighed() itself, on what one can say beforehand.
static size_t weighed(const Laid *l, size_t n, double mortar) {
    Mem own, *m = &own; mem_open(m); WeighBlocks b = {0}; WeighJoints j = {0}; int way; double area, lo[3], hi[3];
    for (size_t i = 0; i < n; i++) { WeighBlock x = {.weak = mortar, .held = l[i].lo[1] < 0.01, .gone = !l[i].is}; memcpy(x.lo, l[i].lo, sizeof lo); memcpy(x.hi, l[i].hi, sizeof hi); PUSH(m, b, x); }
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < n; k++) if (i != k && next_to(&l[i], &l[k], &way, &area, lo, hi) && l[i].lo[way] < l[k].lo[way]) PUSH(m, j, ((WeighJoint){(uint32_t)i, (uint32_t)k, way}));
    const size_t fell = masonry_weighed(&b, &j, 5);
    put(&fell, sizeof fell); mem_close(m);
    return fell;
}
static bool weight_all(unsigned walls, unsigned threads) {
    static Laid l[LAID]; size_t n = laid_wall(l);
    if (weighed(l, n, 1.)) return bad_("a whole wall falls", 0, 0);
    // Eleven courses, two bricks wide, held up by two courses that reach out to them: what this was made for.
    for (size_t i = 0; i < n; i++) { const double x = (l[i].lo[0] + l[i].hi[0]) / 2., y = l[i].lo[1] / .075; l[i].is = x < 1. || (x < 2.35 && y > 13.5 && y < 15.5) || (x > 1.8 && x < 2.35 && y > 9.5 && y < 20.5); }
    bool seen = false;
    for (double x = .9; x < 1.7; x += .0625) seen = seen || falls_over(l, n, x, 1.);
    if (!seen) return bad_("the test does not see what hangs", 0, 0);
    {
        size_t hung = 0; for (size_t i = 0; i < n; i++) hung += l[i].is && l[i].lo[0] > 1.7;
        if (weighed(l, n, 1.) < hung) return bad_("a stack hangs in the air", 0, 0);
    }
    // Out by a third of a brick a course, six courses of it: that is how such walls stand.
    n = laid_wall(l);
    for (size_t i = 0; i < n; i++) { const double y = l[i].lo[1] / .075; l[i].is = l[i].hi[0] < 1.3 + .08 * within(y - 9.5, 0., 6.); }
    if (weighed(l, n, 1.) > 6) return bad_("a corbel falls", 0, 0);
    // A hole of two bricks across: the wall over it bears itself.
    n = laid_wall(l);
    for (size_t i = 0; i < n; i++) { const double x = (l[i].lo[0] + l[i].hi[0]) / 2., y = l[i].lo[1] / .075; l[i].is = !(x > 1.2 && x < 1.7 && y > 8.5 && y < 14.5); }
    if (weighed(l, n, 1.) > 12) return bad_("a small hole brings the wall down", 0, 0);
    size_t stood = 0, otherwise = 0;
    for (unsigned w = 0; w < walls; w++) {
        Mem own, *m = &own; mem_open(m); static Mesh single[LAID]; static const Mesh *parts[LAID]; uint64_t dice = 77 + w; TornPieces out = {0}; TornParts was = {0}; double r[8];
        n = laid_wall(l);
        for (int k = 0; k < 8; k++) r[k] = hash_unit(dice, (uint64_t)k);
        for (size_t i = 0; i < n; i++) { V3s at = {0}; Tris t = {0}; box(m, &at, &t, d3(l[i].lo[0], l[i].lo[2], l[i].lo[1]), d3(l[i].hi[0], l[i].hi[2], l[i].hi[1])); single[i] = mesh_of_tris(m, at, t); parts[i] = &single[i]; }
        Torn_ how = {.of = CRACK_BRICK, .bite = .25 + .5 * r[0], .joint = .01, .seed = 100 + w, .most_ = 300, .slot = 7, .threads = threads};
        // A line, often leaning out so that much of what it keeps hangs over; or holes.
        if (w % 3 < 2) { PUSH(m, how.along, d3(.5 + .9 * r[1], 0., -.1)); PUSH(m, how.along, d3(.5 + 1.8 * r[2], 0., 1.)); PUSH(m, how.along, d3(.7 + 2.2 * r[3], 0., 2.)); how.keeps = true; how.keep = d3(.1, 0., .3); }
        else { PUSH(m, how.at, d3(.6 + 1.8 * r[1], 0., .5 + 1.2 * r[2])); if (r[4] > .5) PUSH(m, how.at, d3(.6 + 1.8 * r[3], 0., .5 + 1.2 * r[5])); }
        const Why why = torn_off(m, parts, n, &how, &out, &was);
        if (why) { printf("%s\n", why); return bad_("refused", (int)w, 0); }
        for (size_t i = 0; i < n; i++) { l[i].is = AT(was, i).is != TORN_FELL; l[i].whole_ = was.p[i].is == TORN_STANDS; stood += l[i].is; put(&was.p[i].is, sizeof was.p[i].is); }
        // Nor by weigh.c's own way from the start again, all joints whole and twice as good. In which order joints break has a part in it, so one in twenty may
        // find no balance where there was one; without the weighing it is two in three.
        otherwise += weighed(l, n, 2.) > 0;
        for (double x = .1; x < 3.; x += .03125) for (int side = 0; side < 2; side++) if (falls_over(l, n, x, side ? 1. : -1.)) return bad_("it stands and cannot", (int)w, side);
        mem_close(m);
    }
    printf("%u walls, %zu bricks stand\n", walls, stood);
    if (otherwise * 20 > walls + 19) return bad_("they fall when they are weighed again", (int)otherwise, 0);
    return stood > walls * n / 4 ? true : bad_("too much falls", (int)(stood / walls), (int)n);
}
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
#define D3_NONE_ d3(0., 0., 0.)
static void spoilt(uint32_t s) {
    static const double BAD[8] = {0., -1., 1e30, -1e30, NAN, INFINITY, -INFINITY, 1e-30};
    Mem own, *m = &own; mem_open(m);
    Mesh it = thing(m, (int)(next(&s) % THINGS)); const Mesh *parts[2] = {&it, &it};
    for (int i = 0; i < 3; i++) if (next(&s) % 3 == 0) { const size_t at = next(&s) % it.at.n; it.at.p[at].c[next(&s) % 3] = (float)BAD[next(&s) % 8]; }
    if (next(&s) % 4 == 0) { it.from.n -= 2; it.corners.n -= 6; for (size_t i = 0; i < it.layers.n; i++) { Layer *l = &it.layers.p[i]; if (l->by == BY_FACE) l->data.u32.n -= 2; else if (l->by == BY_CORNER) l->data.v2.n -= 6; } }
    D3 hit = d3(.1, 0., .1); hit.c[next(&s) % 3] = BAD[next(&s) % 8];
    const Crack how = {.of = (CrackStuff)(next(&s) % CRACK_STUFFS), .n = next(&s) % 14, .seed = s, .along = d3(BAD[next(&s) % 8], 1., 1.), .hit = next(&s) % 2 ? &hit : NULL, .size = next(&s) % 3 ? 0. : BAD[next(&s) % 8]}; Meshes out = {0}; V3s mid = {0};
    const Why a = crack_pieces(m, parts, 1 + next(&s) % 2, &how, 3, 1, &out, &mid);
    Dented hurt = {.of = (int)(next(&s) % CRACK_STUFFS), .seed = s, .way = d3(0., BAD[next(&s) % 8], 0.), .r = next(&s) % 2 ? 0. : BAD[next(&s) % 8], .deep = next(&s) % 2 ? 0. : BAD[next(&s) % 8]}; Mesh o = {0};
    PUSH(m, hurt.at, hit);
    const Why b = crack_dent(m, &it, &hurt, 1, &o);
    Torn_ off = {.of = (CrackStuff)(next(&s) % CRACK_SHEET), .bite = next(&s) % 4 ? .4 : BAD[next(&s) % 8], .much = next(&s) % 3 ? 0. : .4, .brick = next(&s) % 3 ? D3_NONE_ : d3(.25, BAD[next(&s) % 8], .075), .joint = next(&s) % 4 ? .01 : BAD[next(&s) % 8], .seed = s, .most_ = 20, .slot = 3, .threads = 1, .keeps = next(&s) % 2, .keep = hit}; TornPieces got = {0}; TornParts was = {0};
    const uint32_t line = next(&s) % 4; for (uint32_t i = 0; i < line; i++) PUSH(m, off.along, d3(.1, 0., (double)i * .3));
    if (next(&s) % 2) PUSH(m, off.at, next(&s) % 4 ? d3(0., 0., .2) : hit);
    const Why c = torn_off(m, parts, 1 + next(&s) % 2, &off, &got, &was);
    const uint8_t told[3] = {a != NULL, b != NULL, c != NULL}; put(told, 3);
    mem_close(m);
}
int main(int n, char **a) {
    if (n < 3) return 1;
    const unsigned threads = (unsigned)atoi(a[2]);
    if (!strcmp(a[1], "apart")) { if (!apart_all(threads)) return 1; }
    else if (!strcmp(a[1], "dents")) { if (!dents_all(threads)) return 1; }
    else if (!strcmp(a[1], "torn")) { if (!torn_all(threads)) return 1; }
    else if (!strcmp(a[1], "weight")) { if (!weight_all(threads, 1)) return 1; }
    else if (!strcmp(a[1], "bad")) for (unsigned i = 0; i < threads; i++) spoilt(1000 + i * 7);
    else return 1;
    printf("%s: %016llx\n", a[1], (unsigned long long)sum);
    return 0;
}
