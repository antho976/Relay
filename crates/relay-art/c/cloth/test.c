// The C by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test falls        cloths of several kinds on one thread and on eight: the same to the last bit
//   test fuzz <n>     n cloths spoilt at random: each falls, or is refused, or bursts, and no memory is touched that is not its own
//   test race <n>     n falls at once from as many threads
//   test wear <n>     clothes on a made-up body on n threads: each kind cut, let fall, trimmed with all there is, and swaying
//   test spoilt <n>   the same coarse and in a hurry, with numbers and words no recipe would let through: each is made or told what is wrong
//   test whole        buttons of faces with four corners, a hole of kilometres, a hem that comes down too low
//   test fork         what is kept free between two legs ends under the body, and the skin round a body stays round it, whichever faces it has;
//                     and one face folded over does not say what is in the flesh
//   test sewn         cloth in every fold there is, and rows, ribbons and straps along it
// run: falls
// run: pulls
// run: whole
// run: fuzz 600
// run: wear 1
// run: spoilt 24
// run: sewn
// run: stuffed 20
// run: over
// run: fork
// threads: stuffed 14
// threads: race 4
// threads: wear 8
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cloth/make.h"
#include "cloth/sew.h"
#include "cloth/sway.h"


static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double real(uint32_t *s) { return next(s) / 16777216.; }

/// A ball and a slab, as the tool's bodies answer.
static bool look(void *of, size_t wall, const D3 *p, float far, double *d, D3 *at, D3 *way) {
    (void)of;
    D3 c = wall % 2 ? d3(0.12, 0.05, 0.1) : d3(0., 0., 0.), from = dsub(*p, c);
    double l = dlen(from), r = 0.15;
    if (l < 1e-9 || fabs(l - r) > (double)far) return false;
    *way = dmul(from, 1. / l); *d = l - r; *at = dadd(c, dmul(*way, r));
    return true;
}
static bool on(void *of) { (void)of; return true; }
static bool soon_not(void *of) { return --*(int *)of > 0; }
/// Reads all it is handed; a cloth that has burst is handed over too, as the Rust does.
static void mark(void *of, const D3 *at, size_t n) { (void)of; volatile double s = 0.; for (size_t i = 0; i < n; i++) s = s + at[i].c[0]; }

LIST(Tie, Ties); LIST(Bend, Bends); LIST(Tether, Tethers);
typedef struct { Mem mem; ClothBody b; ClothRules r; D3s at; Tris tris; Ties ties; Bends bends; Reals mass; Flags held; Edges seams; Tethers tethers; int asked; } Case;

/// `layers` squares of `m` cells a side, one over another, each crumpled a little.
static void lay(Case *c, size_t m, int layers, uint32_t seed, unsigned threads, bool more) {
    memset(c, 0, sizeof *c);
    mem_open(&c->mem);
    double step = 0.5 / (double)m;
    for (int l = 0; l < layers; l++) {
        uint32_t from = (uint32_t)c->at.n, w = (uint32_t)m + 1;
        for (uint32_t j = 0; j < w; j++) for (uint32_t i = 0; i < w; i++) {
            PUSH(&c->mem, c->at, d3(i * step - 0.25 + l * 0.003, j * step - 0.25, 0.2 + l * 0.02 + real(&seed) * step * 0.1));
            PUSH(&c->mem, c->mass, 0.2 * step * step);
            PUSH(&c->mem, c->held, more && l == 0 && j == 0 && i % 8 == 0);
        }
        for (uint32_t j = 0; j < w; j++) for (uint32_t i = 0; i < w; i++) {
            uint32_t v = from + j * w + i;
            if (i < m) PUSH(&c->mem, c->ties, (Tie){{v, v + 1}, step, 4000.});
            if (j < m) PUSH(&c->mem, c->ties, (Tie){{v, v + w}, step, 4000.});
            if (i < m && j < m) {
                PUSH(&c->mem, c->ties, (Tie){{v, v + w + 1}, step * sqrt(2.), 400.});
                PUSH(&c->mem, c->tris, (Tri){{v, v + 1, v + w + 1}});
                PUSH(&c->mem, c->tris, (Tri){{v, v + w + 1, v + w}});
            }
            if (i + 2 < w) PUSH(&c->mem, c->bends, (Bend){{v, v + 1, v + 2, v + 1}, {1., -1., 1., -1.}, 0.02});
            if (more && l && j == m) PUSH(&c->mem, c->seams, (Edge){{v, v - w * w}});
            if (more && !l && j) PUSH(&c->mem, c->tethers, (Tether){v, i / 8 * 8, 0.8});
        }
    }
    c->b = (ClothBody){.n = c->at.n, .at = c->at.p, .n_tris = c->tris.n, .tris = c->tris.p, .n_ties = c->ties.n, .ties = c->ties.p, .n_bends = c->bends.n, .bends = c->bends.p,
        .mass = c->mass.p, .held = c->held.p, .n_seams = c->seams.n, .seams = c->seams.p, .n_tethers = c->tethers.n, .tethers = c->tethers.p, .step = step, .blown = more && layers == 2, .air = 0.01};
    c->r = (ClothRules){.look = look, .go_on = on, .mark = mark, .walls = more ? 2 : 1, .every = 3, .floor = -0.1, .gap = 0.004, .least = 0.002, .apart = 0.005, .friction = 0.4, .gravity = 9.81,
        .wind = more ? d3(1., 0.5, 0.) : d3(0., 0., 0.), .air = 0.5, .time = 1.2, .rate = 1000., .easy = 1., .threads = threads, .floored = true};
}

static int falls(void) {
    for (int kind = 0; kind < 4; kind++) {
        size_t m = kind < 2 ? 16 : 40;
        Case a, b;
        lay(&a, m, 1 + kind % 2 * 2, 7, 1, kind % 2);
        lay(&b, m, 1 + kind % 2 * 2, 7, 8, kind % 2);
        a.r.time = b.r.time = kind < 2 ? 1.2 : 0.4;
        ClothFell f = cloth_fall(&a.b, &a.r), g = cloth_fall(&b.b, &b.r);
        bool same = f.what == g.what && f.steps == g.steps && !memcmp(a.at.p, b.at.p, a.at.n * sizeof(D3));
        printf("kind %d: %zu points, %zu steps, ended %u, one thread and eight %s\n", kind, a.at.n, f.steps, f.what, same ? "the same" : "NOT THE SAME");
        mem_close(&a.mem); mem_close(&b.mem);
        if (!same || f.what != FELL) return 1;
    }
    return 0;
}

/// What hangs by its upper edge is as long as its weight draws it, comes to rest, and is one round thing with another off it.
static int pulls(void) {
    int bad = 0;
    for (int kind = 0; kind < 3; kind++) {
        Case c;
        const size_t m = 16;
        const double k = kind == 1 ? 20. : 4000., step = 0.5 / (double)m;
        lay(&c, m, 1, 7, 2, false);
        for (size_t i = 0; i <= m; i++) AT(c.held, m * (m + 1) + i) = 1;
        for (size_t v = 0; v < c.at.n; v++) { const double y = AT(c.at, v).c[1]; AT(c.at, v) = d3(AT(c.at, v).c[0], kind == 2 ? -0.16 : 0.5, 0.3 + y); }
        for (size_t i = 0; i < c.ties.n; i++) AT(c.ties, i).k = AT(c.ties, i).k > 1000. ? k : k * 0.01;
        c.r.rate = 3000.; c.r.time = 6.; c.r.floor = -9.; c.r.air = 1.;
        const ClothFell f = cloth_fall(&c.b, &c.r);
        double longer = 0., off = 1e9;
        for (size_t i = 0; i <= m; i++) longer += dlen(dsub(AT(c.at, m * (m + 1) + i), AT(c.at, i))) / 0.5 - 1.;
        for (size_t v = 0; v < c.at.n; v++) off = least(off, dlen(AT(c.at, v)) - 0.15);
        longer /= (double)(m + 1);
        // Of all that hangs under it each thread carries its part: half of the whole on the mean.
        const double want = 0.2 * step * 9.81 * 0.25 / k;
        printf("hung %d: %.2f %% longer, %.2f %% wanted, %.1f mm/s, %.1f mm off a ball\n", kind, longer * 100., want * 100. * (double)m * 2., f.speed[0] * 1e3, off * 1e3);
        bad |= f.what != FELL || f.speed[0] > 0.004 || off < 0.0019;
        bad |= kind < 2 && fabs(longer - want * (double)m * 2.) > (kind ? 0.012 : 0.004);
        mem_close(&c.mem);
    }
    return bad;
}

static double odd(uint32_t *s) {
    static const double O[] = {0., -1., 1e300, -1e300, 1e-300, 1e9, NAN, INFINITY, -INFINITY, 0.5};
    return O[next(s) % 10];
}
static int fuzz(unsigned n) {
    unsigned ended[5] = {0};
    for (unsigned i = 0; i < n; i++) {
        uint32_t s = i * 2654435761u + 5;
        Case c;
        // One after another: in which order a call's arguments are worked out is not told, and compilers differ.
        size_t m = 2 + next(&s) % 9;
        int layers = 1 + (int)(next(&s) % 3);
        unsigned threads = 1 + next(&s) % 4;
        bool more = next(&s) % 2;
        lay(&c, m, layers, s, threads, more);
        c.r.time = 0.15;
        for (uint32_t k = next(&s) % 4; k; k--) {
            uint32_t at = next(&s);
            switch (next(&s) % 14) {
                case 0: AT(c.at, at % c.at.n).c[at % 3] = odd(&s); break;
                case 1: AT(c.tris, at % c.tris.n).v[at % 3] = next(&s) % 2 ? next(&s) : next(&s) % (uint32_t)c.at.n; break;
                case 2: AT(c.ties, at % c.ties.n).v[at % 2] = next(&s) % 2 ? next(&s) : next(&s) % (uint32_t)c.at.n; break;
                case 3: if (c.bends.n) AT(c.bends, at % c.bends.n).v[at % 4] = next(&s) % 2 ? UINT32_MAX : next(&s) % (uint32_t)c.at.n; break;
                case 4: AT(c.ties, at % c.ties.n).rest = odd(&s); break;
                case 5: AT(c.mass, at % c.mass.n) = odd(&s); break;
                case 6: AT(c.ties, at % c.ties.n).k = odd(&s); break;
                case 7: c.r.gap = odd(&s); break;
                case 8: c.r.apart = odd(&s); break;
                case 9: c.r.gravity = odd(&s); break;
                case 10: c.b.step = odd(&s); break;
                case 11: c.b.n_tris = at % (c.tris.n + 1); break;
                case 12: c.r.wind.c[at % 3] = odd(&s); break;
                case 13: for (size_t v = 0; v < c.at.n; v++) c.at.p[v].c[at % 3] = 0.; break;
            }
        }
        if (next(&s) % 8 == 0) { c.asked = (int)(next(&s) % 100); c.r.of = &c.asked; c.r.go_on = soon_not; }
        ClothFell f = cloth_fall(&c.b, &c.r);
        if (f.what > NOT_CLOTH) return 1;
        ended[f.what]++;
        mem_close(&c.mem);
    }
    printf("%u spoilt cloths: %u fell, %u burst, %u tore, %u were stopped, %u refused\n", n, ended[0], ended[1], ended[2], ended[3], ended[4]);
    return 0;
}

static void *one(void *of) {
    Case *c = of;
    c->r.time = 0.3;
    cloth_fall(&c->b, &c->r);
    return NULL;
}
static int race(unsigned n) {
    static Case c[16];
    pthread_t t[16];
    if (n > 16) n = 16;
    for (unsigned i = 0; i < n; i++) lay(&c[i], 70, 2, 7, 4, false);
    for (unsigned i = 0; i < n; i++) if (pthread_create(&t[i], NULL, one, &c[i])) return 1;
    for (unsigned i = 0; i < n; i++) pthread_join(t[i], NULL);
    bool same = true;
    for (unsigned i = 1; i < n; i++) same &= !memcmp(c[0].at.p, c[i].at.p, c[0].at.n * sizeof(D3));
    for (unsigned i = 0; i < n; i++) mem_close(&c[i].mem);
    printf("%u falls at once: %s\n", n, same ? "all the same" : "NOT THE SAME");
    return !same;
}


// ------------------------------------------------------------------ clothes

static uint64_t SUM(uint64_t h, const void *p, size_t n) { const unsigned char *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
static uint64_t sum_of(const Mesh *m) { uint64_t h = SUM(1469598103934665603u, m->at.p, m->at.n * sizeof *m->at.p); return SUM(h, m->corners.p, m->corners.n * sizeof *m->corners.p); }
static Text said(const char *s) { return (Text){s, strlen(s)}; }
static Why at_bone(void *of, Mem *m, const Figure *f, Pose g, Text name, V3 *out) {
    (void)of;
    Words names = moved_plains(m, f);
    for (size_t i = 0; i < names.n; i++) { size_t n = strlen(AT(names, i)); if (name.n >= n && !memcmp(AT(names, i), name.p, n) && (name.n == n || !strchr("abcdefghijklmnopqrstuvwxyz_0123456789", name.p[n]))) { *out = add(AT(g, i).t, v3(0.f, 0.f, 0.02f)); return NULL; } }
    return "no such place";
}
/// A person of tubes, one on each bone.
static Figure person(Mem *m, unsigned round_) {
    Build b = {1.75, 1., 1., 1., 1., 1., 1., false, 0};
    SkelBones bones;
    Figure f = {.name = "person"};
    const char *why;
    if (!skel_template(m, skel_KINDS[0], &b, (NearAsk){0}, &bones, &why) || !skel_hang(m, bones, (NearAsk){0}, &f.joints, &why)) give_up(why);
    Pose g = rig_stands(m, &f);
    V3s at = {0};
    Tris tris = {0};
    for (size_t j = 1; j < f.joints.n; j++) {
        const size_t up = AT(f.joints, j).parent;
        if (up == NO_BONE) continue;
        const char *n = AT(f.joints, j).name;
        const V3 a = AT(g, up).t, e = AT(g, j).t;
        const float long_ = len(sub(e, a));
        if (long_ < 0.01f) continue;
        const bool trunk = strstr(n, "spine") || strstr(n, "neck_01") || strstr(n, "clavicle") || strstr(n, "thigh");
        const float r = trunk ? 0.13f : strstr(n, "calf") ? 0.075f : strstr(n, "foot") ? 0.05f : strstr(n, "head") ? 0.06f : strstr(n, "lowerarm") ? 0.05f : strstr(n, "hand") ? 0.036f : 0.02f;
        const V3 way = unit(sub(e, a)), side = unit(cross(way, fabsf(way.c[1]) > 0.9f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f))), fore = cross(way, side);
        const uint32_t from = (uint32_t)at.n, rows = 4;
        for (uint32_t i = 0; i <= rows; i++) for (uint32_t k = 0; k < round_; k++) {
            const float w = (float)k / (float)round_ * 6.2831853f, t = (float)i / (float)rows, d = i == 0 || i == rows ? 0.6f * r : r;
            PUSH(m, at, add(lerp(a, e, t), add(mul(side, cosf(w) * d), mul(fore, sinf(w) * d))));
            PUSH(m, f.skin, rig_whole(up));
        }
        for (uint32_t i = 0; i < rows; i++) for (uint32_t k = 0; k < round_; k++) {
            const uint32_t p = from + i * round_ + k, q = from + i * round_ + (k + 1) % round_;
            PUSH(m, tris, ((Tri){{p, q, q + round_}}));
            PUSH(m, tris, ((Tri){{p, q + round_, p + round_}}));
        }
        for (uint32_t k = 1; k + 1 < round_; k++) { PUSH(m, tris, ((Tri){{from, from + k + 1, from + k}})); PUSH(m, tris, ((Tri){{from + rows * round_, from + rows * round_ + k, from + rows * round_ + k + 1}})); }
    }
    f.mesh = mesh_of_tris(m, at, tris);
    return f;
}
static const RFabric COTTON = {.weight = 0.18, .stretch = 3000., .shear = 60., .bend = 1.5e-5, .air = 1.2};
static RClothFall fall_of(RCut cut, double step) { return (RClothFall){.cut = cut, .fabric = COTTON, .step = step, .friction = 0.5, .gravity = 1., .time = 0.12, .gap = 0.004, .least = 0.0015, .seed = 3, .layers = true, .quick = true}; }
static const char *const KINDS_[] = {"shirt", "coat", "trousers", "skirt", "dress", "cowl", "apron", "shawl", "neckcloth", "neckerchief"};
static const char *const POCKETS_[] = {"hip", "chest", "front", "back"}, *const OUTFIT[] = {"facing", "lace", "epaulettes", "cords", "baldric", "plate", "sash", "braces", "lacing", "underskirt", "patches", "wings", "none"};
static RTextText pair(const char *a, const char *b) { return (RTextText){said(a), said(b)}; }
static RWear wear_of(Mem *m, const char *kind) {
    #define IS(k) (!strcmp(kind, k))
    const bool low = IS("trousers") || IS("skirt"), fit = IS("shirt") || IS("coat") || IS("trousers") || IS("dress");
    RWear w = {.kind = said(kind), .sleeve = IS("dress") ? 0.2 : IS("cowl") ? 0.45 : 0.9, .leg = low || IS("coat") || IS("dress") ? 0.55 : 0.05, .neck = 0.1, .ease = 0.01, .long_ = 1.02, .wide = 1.06, .folds = 1.};
    if (IS("skirt") || IS("dress") || IS("coat") || IS("apron") || IS("shawl")) w.skirt = (RRealOpt){true, 0.2};
    if (IS("coat")) { w.open = (RRealOpt){true, 0.05}; w.vee = true; }
    if (fit) { w.fit = ONE(m, RClothFit); *w.fit = (RClothFit){.ease = 0.012, .straight = 0.4, .cuff = 0.02, .hem = 0.02, .wide = 1.06, .long_ = 1.02, .spare = 1.}; }
    PUSH(m, w.hold, said(low ? "waist" : "neck"));
    #undef IS
    return w;
}
static Why no_strap(void *of, Mem *m, const RGirth *g, const ClothStrap *lines, size_t many, Mesh *out) {
    (void)of; (void)g;
    V3s at = {0};
    Tris tris = {0};
    for (size_t i = 0; i < many; i++) for (size_t k = 0; k < lines[i].line.n; k++) { PUSH(m, at, add(AT(lines[i].line, k), mul(AT(lines[i].up, k), lines[i].buckle * 0.01f))); if (at.n > 2) PUSH(m, tris, ((Tri){{(uint32_t)at.n - 3, (uint32_t)at.n - 2, (uint32_t)at.n - 1}})); }
    *out = mesh_of_tris(m, at, tris);
    return NULL;
}
/// Everything there is to put on a cloth that lies, each by itself; how many could be.
static size_t trimmed(const RCloth *c, const ClothPattern *p, const Figure *f, unsigned threads, uint32_t *s, uint64_t *sum) {
    size_t good = 0;
    for (int i = 0; i < 40; i++) {
        if (s && next(s) % 5) continue;
        Mem own;
        mem_open(&own);
        Mem *m = &own;
        RCloth x = *c;
        RGarmentTrim *t = ONE(m, RGarmentTrim);
        RExtra *e = ONE(m, RExtra);
        RSewnRow *r = ONE(m, RSewnRow);
        *t = (RGarmentTrim){0};
        *e = (RExtra){0};
        *r = (RSewnRow){.along = said(i % 2 ? "hem" : "top"), .size = s ? odd(s) : 0.03, .turn = 20.};
        #define W(x) (s && next(s) % 4 == 0 ? odd(s) : (x))
        if (i == 1) { t->collar = W(0.055); t->cuffs = W(0.05); t->band = W(0.04); t->placket = W(0.032); }
        if (i == 2) { t->collar = W(0.055); t->lapels = W(0.08); t->faced = true; t->under = true; t->cuffs = W(0.08); PUSH(m, t->outfit, pair("facing", "wool")); }
        if (i == 3) t->hood = true;
        if (i == 4) { t->rolled = true; t->cuffs = W(0.064); }
        if (i >= 5 && i < 9) { t->flaps = i % 2; t->yoke = i == 8; PUSH(m, t->pockets, said(POCKETS_[i - 5])); }
        if (i == 9) t->fly = t->yoke = t->loops = true;
        if (i > 0 && i < 10) x.trim = t;
        x.extra = i >= 10 ? e : NULL;
        if (i == 10) { e->is = EXTRA_BUTTONS; e->buttons.n = 6; e->buttons.r = W(0.008); }
        if (i == 11) { e->is = EXTRA_ZIP; e->zip.w = W(0.006); }
        if (i == 12) { e->is = EXTRA_BELT; e->belt.w = W(0.036); e->belt.t = W(0.0035); }
        if (i == 13) { e->is = EXTRA_BUCKLE; e->buckle.w = W(0.036); }
        if (i >= 14 && i < 27) { e->is = EXTRA_DRESS; e->dress.what = said(OUTFIT[i - 14]); e->dress.w = W(0.05); }
        if (i >= 27 && i < 33) { e->is = EXTRA_ROW; e->row = r; r->t = W(0.); if (!cloth_shape(m, said(cloth_SHAPES[i % 5]), &r->outline)) return 0; if (i == 30) r->n = 5; if (i == 31) r->every = W(0.07); }
        if (i >= 33 && i < 35) { e->is = EXTRA_RIBBON; e->ribbon.along = r->along; e->ribbon.w = W(0.02); e->ribbon.up = W(0.005); }
        if (i >= 35 && i < 37) { e->is = EXTRA_STRAP; e->strap = (RGirth){.w = W(0.028), .thick = 0.002, .buckle = {i == 35, 20.}, .sewn = true}; }
        if (i == 37) { x.extra = NULL; x.cord = (RCordOnRealOpt){true, {{.is = CORD_ON_NAMED, .named = said("hem")}, W(0.003)}}; }
        if (i == 38) { x.extra = NULL; x.trim = t; x.holes.is = true; x.holes.v.a = 5; x.holes.v.b = W(0.008); }
        if (i == 39) { x.extra = NULL; x.tris = 300; }
        #undef W
        ClothMake a = {.c = &x, .p = p, .body = f, .strap = no_strap, .threads = threads};
        Mesh out = {0};
        if (!cloth_made(m, &a, &out)) { good++; *sum = *sum * 31 + sum_of(&out); }
        if (i == 0 && !cloth_detailed(m, &a, &out)) *sum = *sum * 31 + sum_of(&out);
        mem_close(&own);
    }
    return good;
}
static int wear(unsigned threads) {
    uint64_t sum = 7;
    size_t fell = 0, good = 0;
    for (size_t i = 0; i < 13; i++) {
        Mem mem;
        mem_open(&mem);
        Mem *m = &mem;
        const Figure f = person(m, 12);
        RCut cut = {.is = CUT_WEAR};
        RWear w = {0};
        RHang h = {.h = 0.4, .flare = 0.2};
        RScarf k = {.h = 0.24, .at = said("neck_01"), .folds = 2};
        if (i < 10) { w = wear_of(m, KINDS_[i]); cut.wear = &w; }
        else if (i < 12) { cut.is = CUT_HANG; cut.hang = &h; PUSH(m, h.along, said("upperarm_l")); PUSH(m, h.along, said("neck_01")); PUSH(m, h.along, said("upperarm_r")); if (i == 11) h.face = (RD3Opt){true, d3(0., 1., 0.)}; }
        else { cut.is = CUT_SCARF; cut.scarf = &k; }
        const RClothFall fall = fall_of(cut, 0.045);
        const uint8_t worn = 1;
        const ClothFalls o = {.f = &fall, .on = &f.mesh, .worn = &worn, .n = i < 10 ? 0 : 1, .body = &f, .whole = &f.mesh, .ask = {.place = at_bone, .spot = at_bone, .threads = threads}};
        ClothFallen out;
        Why why = cloth_fallen(m, &o, &out);
        if (why) printf("%zu: %s\n", i, why);
        else {
            fell++;
            sum = SUM(sum, out.pattern.at.p, out.pattern.at.n * sizeof(D3));
            RCloth c = {.fall = fall, .t = 0.0012, .hem = 0.01};
            good += trimmed(&c, &out.pattern, &f, threads, NULL, &sum);
            // Pressed in below its middle, and let out above.
            V3s at = {0}, loose;
            Flags under = {0};
            double lo = 1e9, hi = -1e9;
            for (size_t v = 0; v < out.pattern.at.n; v++) { D3 p = AT(out.pattern.at, v); lo = least(lo, p.c[2]); hi = most(hi, p.c[2]); PUSH(m, at, thin3(p)); }
            for (size_t v = 0; v < at.n; v++) PUSH(m, under, AT(out.pattern.at, v).c[2] < lo + (hi - lo) * 0.3);
            if (!cloth_loosened(m, &o, &out.pattern, at, under, &loose)) sum = SUM(sum, loose.p, loose.n * sizeof(V3));
        }
        mem_close(&mem);
    }
    printf("%zu of 13 clothes fell, %zu things put on them, %016llx\n", fell, good, (unsigned long long)sum);
    return fell < 10 || good < 100;
}
/// What the garment is drawn with is put on whole, a hem hangs where it was asked for, and a hole is within reach.
static int hangs(void) {
    Mem mem;
    int bad = 0;
    mem_open(&mem);
    Mem *m = &mem;
    // A block of six faces with four corners each is as large afterwards.
    static const uint32_t FACES[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    V3s at = {0}; Ids from = {0}, corners = {0};
    for (int i = 0; i < 8; i++) PUSH(m, at, v3((float)(i & 1), (float)(i >> 1 & 1), (float)(i >> 2)));
    PUSH(m, from, 0u);
    for (int f = 0; f < 6; f++) { for (int k = 0; k < 4; k++) PUSH(m, corners, FACES[f][k]); PUSH(m, from, (uint32_t)corners.n); }
    const Mesh block = mesh_of_faces(m, at, from, corners);
    const TrimSheet s = {.m = m};
    const Mesh on_ = trim_plainly(&s, &block);
    float all = 0.f;
    for (size_t f = 0; f < faces_of(&on_); f++) { const uint32_t c = AT(on_.from, f); const V3 a = AT(on_.at, AT(on_.corners, c)); all += len(cross(sub(AT(on_.at, AT(on_.corners, c + 1)), a), sub(AT(on_.at, AT(on_.corners, c + 2)), a))) / 2.f; }
    if (faces_of(&on_) != 12 || fabsf(all - 6.f) > 1e-3f) { printf("a button is scrambled: %zu faces, %g\n", faces_of(&on_), (double)all); bad = 1; }
    // A hole far larger than its cloth.
    const Figure f = person(m, 16);
    const uint8_t worn = 1;
    ClothFallen out;
    RCut cut = {.is = CUT_SHEET};
    D2s hole = {0};
    static const double Q[4][2] = {{0., 0.}, {0.4, 0.}, {0.4, 0.3}, {0., 0.3}};
    for (int i = 0; i < 4; i++) { PUSH(m, cut.sheet.outer, d2(Q[i][0], Q[i][1])); PUSH(m, hole, d2(Q[i][0] * 3e5, Q[i][1] * 3e5)); }
    PUSH(m, cut.sheet.holes, hole);
    const RClothFall holed = fall_of(cut, 0.05);
    ClothFalls o = {.f = &holed, .on = &f.mesh, .worn = &worn, .n = 1, .whole = &f.mesh, .ask = {.place = at_bone, .spot = at_bone, .threads = 2}};
    if (!cloth_fallen(m, &o, &out)) { printf("a hole of kilometres\n"); bad = 1; }
    // Cloth that gives across its threads comes down lower than it was cut.
    RWear w = wear_of(m, "skirt");
    cut = (RCut){.is = CUT_WEAR, .wear = &w};
    RClothFall fall = fall_of(cut, 0.014);
    fall.quick = false; fall.time = 1.; fall.fabric.stretch = 60.; fall.fabric.shear = 4.;
    o = (ClothFalls){.f = &fall, .on = &f.mesh, .worn = &worn, .body = &f, .whole = &f.mesh, .ask = {.place = at_bone, .spot = at_bone, .threads = 2}};
    const Why why = cloth_fallen(m, &o, &out);
    double want = 0., low = 1e9;
    if (why || !cloth_hem_of(m, &w, &f, &o.ask, &want)) { printf("no skirt: %s\n", why ? why : "no hem"); return 1; }
    for (size_t i = 0; i < out.pattern.lines.n; i++) if (!strcmp(AT(out.pattern.lines, i).name, "hem")) for (size_t k = 0; k < AT(out.pattern.lines, i).v.n; k++) low = least(low, AT(out.pattern.at, AT(AT(out.pattern.lines, i).v, k)).c[2]);
    printf("a hem asked for at %.3f hangs at %.3f, of %zu points\n", want, low, out.pattern.at.n);
    // A cloak is cut so that its foot hangs level all round, however far out its line begins.
    RHang h = {.h = 1.1, .flare = 4.};
    PUSH(m, h.along, said("upperarm_l")); PUSH(m, h.along, said("neck_01")); PUSH(m, h.along, said("upperarm_r"));
    h.face = (RD3Opt){true, d3(0., 1., 0.)};
    cut = (RCut){.is = CUT_HANG, .hang = &h};
    fall = fall_of(cut, 0.03);
    fall.quick = false; fall.time = 2.5;
    PUSH(m, fall.pin, ((RPin){.is = PIN_LINE, .line = said("top")}));
    o.n = 1;
    double foot[2] = {1e9, -1e9};
    const Why loose = cloth_fallen(m, &o, &out);
    if (loose) { printf("no cloak: %s\n", loose); return 1; }
    for (size_t i = 0; i < out.pattern.lines.n; i++) if (!strcmp(AT(out.pattern.lines, i).name, "bottom")) for (size_t k = 0; k < AT(out.pattern.lines, i).v.n; k++) {
        const double z = AT(out.pattern.at, AT(AT(out.pattern.lines, i).v, k)).c[2];
        foot[0] = least(foot[0], z); foot[1] = most(foot[1], z);
    }
    // A dress with no room goes into who wears it: it is named, and told the next wider way to cut it.
    w = wear_of(m, "dress");
    *w.fit = cloth_FITS[0].fit; w.ease = 0.;
    cut = (RCut){.is = CUT_WEAR, .wear = &w};
    fall = fall_of(cut, 0.03);
    o = (ClothFalls){.f = &fall, .on = &f.mesh, .worn = &worn, .body = &f, .whole = &f.mesh, .ask = o.ask};
    const Why slim = cloth_fallen(m, &o, &out);
    bool named = false;
    for (size_t i = 0; !slim && i < out.said.findings.n; i++) named |= strstr(out.said.findings.p[i].message, "the cloth of the dress goes ") && strstr(out.said.findings.p[i].fix, "fit=\"slim\" (now \"tight\")");
    if (!named) { printf("a dress with no room is not told so: %s\n", slim ? slim : out.said.findings.n ? out.said.findings.p[0].message : "nothing found"); bad = 1; }
    // Five buttons down a shut coat with its hood up: down all of its front, not on the hood's own point under the chin.
    w = wear_of(m, "coat");
    w.open.is = false; w.vee = false; w.hood = true;
    cut = (RCut){.is = CUT_WEAR, .wear = &w};
    fall = fall_of(cut, 0.03);
    Figure headed = f;
    const size_t head = rig_joint(&f, "head");
    const Pose stands = rig_stands(m, &f);
    const V3 crown = AT(stands, head).t;
    V3s all_ = COPY_OF(m, f.mesh.at);
    Tris faces = {0};
    headed.skin = COPY_OF(m, f.skin);
    for (size_t c = 0; c < f.mesh.corners.n; c += 3) PUSH(m, faces, ((Tri){{f.mesh.corners.p[c], f.mesh.corners.p[c + 1], f.mesh.corners.p[c + 2]}}));
    for (uint32_t i = 0; i < 3; i++) for (uint32_t k = 0; k < 16; k++) {
        const float t = (float)k * 0.3926991f, r = i == 1 ? 0.09f : 0.05f;
        const uint32_t from_ = (uint32_t)all_.n, on = k < 15 ? from_ + 1 : from_ - 15;
        PUSH(m, all_, add(crown, v3(r * cosf(t), r * sinf(t) - 0.02f, 0.1f * (float)i)));
        PUSH(m, headed.skin, rig_whole(head));
        if (i < 2) { PUSH(m, faces, ((Tri){{from_, on, on + 16}})); PUSH(m, faces, ((Tri){{from_, on + 16, from_ + 16}})); }
        else if (k > 1) PUSH(m, faces, ((Tri){{from_ - k, from_ - 1, from_}}));
    }
    headed.mesh = mesh_of_tris(m, all_, faces);
    o = (ClothFalls){.f = &fall, .on = &headed.mesh, .worn = &worn, .body = &headed, .whole = &headed.mesh, .ask = o.ask};
    RExtra five = {.is = EXTRA_BUTTONS, .buttons = {5, 0.0075}};
    const RCloth coat = {.fall = fall, .t = 0.0012, .hem = 0.01, .extra = &five};
    const Why shut = cloth_fallen(m, &o, &out);
    const ClothMake a = {.c = &coat, .p = &out.pattern, .body = &headed, .strap = no_strap, .threads = 2};
    Mesh on_front = {0};
    const Why none = shut ? shut : cloth_made(m, &a, &on_front);
    float span[2] = {1e9f, -1e9f};
    for (size_t v = 0; v < on_front.at.n; v++) { span[0] = leastf(span[0], on_front.at.p[v].c[2]); span[1] = mostf(span[1], on_front.at.p[v].c[2]); }
    if (none || !(span[1] - span[0] > 0.3f)) { printf("five buttons on a hooded coat go down %.3f m of it: %s\n", (double)(span[1] - span[0]), none ? none : "all on one spot"); bad = 1; }
    printf("a cloak's foot hangs from %.3f to %.3f; ", foot[0], foot[1]);
    printf("a hem asked for at %.3f at %.3f\n", want, low);
    mem_close(&mem);
    return bad || low < want - 0.03 || !(foot[1] - foot[0] < 0.12);
}
static int spoilt(unsigned n) {
    size_t fell = 0, good = 0;
    uint64_t sum = 7;
    for (unsigned i = 0; i < n; i++) {
        uint32_t s = i * 2654435761u + 9;
        Mem mem;
        mem_open(&mem);
        Mem *m = &mem;
        Figure f = person(m, 10);
        RWear w = wear_of(m, i % 13 == 12 ? "toga" : KINDS_[i % 10]);
        RHang h = {.h = 0.4, .w = 0.5, .flare = 0.2};
        RCut cut = {.is = CUT_WEAR, .wear = &w};
        PUSH(m, h.along, said("upperarm_l"));
        PUSH(m, h.along, said(next(&s) % 3 ? "upperarm_r" : "nowhere"));
        const uint32_t kind = next(&s) % 12;
        const D2 square[4] = {{{0., 0.}}, {{0.5, 0.}}, {{0.5, 0.5}}, {{0., 0.5}}};
        if (kind == 6) { cut.is = CUT_HANG; cut.hang = &h; }
        if (kind == 7) { cut.is = CUT_RECT; cut.rect = (RCutRect){.w = 0.5, .h = 0.5}; }
        if (kind == 8) { cut.is = CUT_SHEET; cut.sheet = (RCutSheet){0}; for (int k = 0; k < 4; k++) PUSH(m, cut.sheet.outer, square[next(&s) % 5 ? k : 1]); }
        if (kind == 9) { cut.is = CUT_PILLOW; cut.pillow = (RCutPillow){.w = 0.4, .h = 0.3, .fill = 0.8, .pucker = 0.1}; }
        if (kind == 10) { cut.is = CUT_CUSHION; cut.cushion = (RCutCushion){.w = 0.4, .d = 0.3, .h = 0.1, .r = 0.03, .fill = 1.1, .pucker = 0.03}; }
        if (kind == 11) { cut.is = CUT_CURTAIN; cut.curtain = (RCutCurtain){.w = 0.8, .h = 0.5, .span = 0.4, .folds = 4}; }
        RClothFall fall = fall_of(cut, 0.05);
        for (uint32_t k = next(&s) % 4; k; k--) {
            const uint32_t which = next(&s) % 18, at = next(&s);
            const double x = odd(&s), near = real(&s) * 1.4 - 0.2;
            switch (which) {
                case 0: w.sleeve = near; break;
                case 1: w.leg = near; break;
                case 2: w.neck = near * 2. - 1.; break;
                case 3: w.wide = x; break;
                case 4: w.ease = x; break;
                case 5: w.skirt = (RRealOpt){true, x}; break;
                case 6: w.open = (RRealOpt){true, x}; break;
                case 7: w.torn = near; break;
                case 8: w.folds = near * 3.; break;
                case 9: AT(f.mesh.at, at % f.mesh.at.n).c[at % 3] = (float)x; break;
                case 10: fall.gap = x; break;
                case 11: fall.fabric.bend = x; break;
                case 12: fall.fabric.weight = x; break;
                case 13: AT(f.joints, at % f.joints.n).name = "gone"; break;
                case 14: h.h = x; break;
                case 15: fall.slack = near; fall.rumple = near; fall.floor = (RRealOpt){true, near}; break;
                case 16: { RPin p = {.is = PIN_LINE, .line = said(next(&s) % 2 ? "corners" : "hem")}; PUSH(m, fall.pin, p); break; }
                default: { RCutOff c = {.name = said("hem"), .at = {.is = SPOT_ON, .on = said("spine_01")}, .way = d3(x, 0., -1.)}; PUSH(m, w.cuts, c); }
            }
        }
        const uint8_t worn = (uint8_t)(next(&s) % 3);
        const ClothFalls o = {.f = &fall, .on = &f.mesh, .worn = &worn, .n = cut.is == CUT_WEAR ? 0 : 1, .body = cut.is == CUT_WEAR || cut.is == CUT_HANG ? &f : NULL, .whole = &f.mesh, .ask = {.place = at_bone, .spot = at_bone, .threads = 1 + next(&s) % 3}};
        ClothFallen out;
        if (!cloth_fallen(m, &o, &out)) {
            fell++;
            RCloth c = {.fall = fall, .t = 0.0012, .hem = 0.01};
            good += trimmed(&c, &out.pattern, o.body, 1, &s, &sum);
        }
        mem_close(&mem);
    }
    printf("%u spoilt clothes: %zu fell, %zu things could be put on them\n", n, fell, good);
    return 0;
}
/// A ring round the body at a height, looking out.
static SeamLine ring_at(Mem *m, D3 c, double r) {
    SeamLine l = {.closed = true};
    for (int i = 0; i <= 48; i++) { const double a = (double)(i % 48) / 48. * TAU; const D3 out = d3(cos(a), sin(a), 0.); PUSH(m, l.l, ((SeamLook){dadd(c, dmul(out, r)), out})); }
    return l;
}
static int sewn(void) {
    uint64_t sum = 7;
    size_t made = 0, not = 0, good = 0;
    for (uint32_t i = 0; i < 60; i++) {
        uint32_t s = i * 2654435761u + 21;
        Mem mem;
        mem_open(&mem);
        Mem *m = &mem;
        const Figure f = person(m, 16);
        RSewing w = {.folds = said(cloth_FOLDS[i % 8][0]), .hem = said(cloth_HEMS[i % 3]), .points = 8, .deep = 0.02, .h = 0.2, .full = 1.8, .flare = 0.3, .stand = 20., .tiers = 1 + i % 3, .lap = 0.3, .uneven = 0.5, .band = i % 4 ? 0. : 0.02, .head = i % 5 ? 0. : 0.01, .sewn = i % 6 ? 0. : 0.05, .free = i % 2};
        PUSH(m, w.along, said("somewhere"));
        const RCut cut = {.is = CUT_SEWN, .sewn = &w};
        RClothFall fall = fall_of(cut, 0.01);
        const RShape any = {0};
        PUSH(m, fall.on, any);
        SeamLines along = {0}, to = {0};
        const Pose g = rig_stands(m, &f);
        const D3 hip = wide(AT(g, 1).t);
        if (i % 7 == 3) {
            const size_t a = rig_joint(&f, "thigh_l"), b = rig_joint(&f, "calf_l");
            if (a == NO_BONE || b == NO_BONE) return 1;
            const D3 p = wide(AT(g, a).t), q = wide(AT(g, b).t), d = dsub(q, p);
            PUSH(m, along, ring_at(m, dadd(p, dmul(d, 0.5)), 0.05));
            PUSH(m, to, ring_at(m, dadd(p, dmul(d, 0.8)), 0.05));
            w.to = (RTextOpt){true, said("lower")};
        } else {
            SeamLine l = ring_at(m, dadd(hip, d3(0., 0., 0.05)), 0.1);
            if (i % 7 == 5) { l.closed = false; l.l.n = 20; }
            PUSH(m, along, l);
        }
        if (i >= 30) for (uint32_t k = 1 + next(&s) % 3; k; k--) switch (next(&s) % 10) {
            case 0: w.full = odd(&s); break;
            case 1: w.wide = odd(&s); break;
            case 2: w.h = odd(&s); break;
            case 3: w.flare = odd(&s); break;
            case 4: w.train = real(&s); w.slant = real(&s) - 0.5; break;
            case 5: w.uneven = odd(&s); break;
            case 6: w.sewn = odd(&s); break;
            case 7: w.points = 0; break;
            case 8: { const double x = odd(&s); const uint32_t at = next(&s); if (AT(along, 0).l.n) AT(AT(along, 0).l, at % AT(along, 0).l.n).at.c[0] = x; break; }
            default: { const size_t few = next(&s) % 5; if (few < AT(along, 0).l.n) AT(along, 0).l.n = few; }
        }
        const ClothSewing o = {.f = &fall, .body = &f, .along = along, .to = to, .threads = 1 + i % 3};
        ClothFallen out;
        Why why = cloth_sewn(m, &o, &out);
        if (why) { not++; mem_close(&mem); continue; }
        made++;
        const RideWith with = cloth_ride_with(m, out.pattern.ride, 2);
        sum = SUM(SUM(sum, out.pattern.at.p, out.pattern.at.n * sizeof(D3)), &with.n, sizeof with.n);
        RCloth c = {.fall = fall, .t = 0.0012, .hem = 0.01};
        if (i < 8) { good += trimmed(&c, &out.pattern, &f, 2, NULL, &sum); }
        mem_close(&mem);
    }
    printf("%zu sewn, %zu could not be, %zu things put on them, %016llx\n", made, not, good, (unsigned long long)sum);
    return made < 25;
}

/// The underside of two thighs that meet in a crease, lowest at the front; `flat`: a few faces of the crease look straight down further back.
static double under_at(double x, double y, bool flat) {
    const double crease = 0.87 + 0.3 * fabs(y + 0.04), off = fabs(x);
    return flat && y > 0.025 && y < 0.055 && off < 0.012 ? crease - 0.4 * off : crease - least(4. * off, 0.45);
}
/// Over a face that looks the wrong way, as one of a skin wrapped round a hem that is folded over, cloth in the air was told it was in the flesh, and
/// drawn in there: how far a place is in a block tells the block, not that one face.
static int folded(Mem *m) {
    enum { SIDE = 10 };
    V3s at = {0}; Tris tris = {0};
    // A block 20 cm wide, each side in squares, its points put together by their places.
    for (int axis = 0; axis < 3; axis++) for (int far = 0; far < 2; far++) for (int i = 0; i < SIDE; i++) for (int j = 0; j < SIDE; j++) {
        const uint32_t a = (uint32_t)at.n;
        for (int k = 0; k < 4; k++) { V3 p; p.c[axis] = far ? 0.1f : -0.1f; p.c[(axis + 1) % 3] = 0.02f * (float)(i + (k == 1 || k == 2)) - 0.1f; p.c[(axis + 2) % 3] = 0.02f * (float)(j + (k > 1)) - 0.1f; PUSH(m, at, p); }
        for (uint32_t k = 1; k < 3; k++) PUSH(m, tris, far ? ((Tri){{a, a + k, a + k + 1}}) : ((Tri){{a, a + k + 1, a + k}}));
    }
    const uint32_t a = (uint32_t)at.n;
    PUSH(m, at, v3(-0.01f, -0.01f, 0.1015f)); PUSH(m, at, v3(0.f, 0.012f, 0.1015f)); PUSH(m, at, v3(0.01f, -0.01f, 0.1015f));
    PUSH(m, tris, ((Tri){{a, a + 1, a + 2}}));
    const Mesh block = mesh_of_tris(m, at, tris);
    ClothWall *w = cloth_wall(m, &block, 1);
    int bad = !cloth_wall_closed(w);
    static const double UP[] = {0.007, 0.012, 0.018, -0.006, -0.012, -0.03};
    for (size_t i = 0; i < sizeof UP / sizeof *UP; i++) {
        double d = 0.; D3 on_, way;
        if (!cloth_wall_look(w, d3(0., 0., 0.1 + UP[i]), 0.06f, &d, &on_, &way) || (d < 0.) != (UP[i] < 0.) || !(way.c[2] > 0.)) { printf("%.0f mm over a block is told to be %.1f mm off it\n", UP[i] * 1e3, d * 1e3); bad = 1; }
    }
    // Cloth that lay well over it and that the last touches moved in goes back there, and only there.
    size_t n[2];
    const ClothPattern p = cloth_rect(m, 0.16, 0.16, 0.01, n);
    ClothSewn b = cloth_body(m, &p, &COTTON, 0.01, 1.);
    ClothWall *walls[] = {w};
    const ClothOn on_block = {.walls = {walls, 1}, .gap = 0.004, .least = 0.0015, .threads = 1};
    for (size_t i = 0; i < b.at.n; i++) b.at.p[i] = d3(b.at.p[i].c[0] - 0.08, b.at.p[i].c[1] - 0.08, 0.108);
    const D3s fell = COPY_OF(m, b.at);
    for (size_t i = 0; i < b.at.n; i++) b.at.p[i].c[2] = hypot(b.at.p[i].c[0], b.at.p[i].c[1]) < 0.012 ? 0.095 : 0.106;
    D3 deep;
    const double was = cloth_inside(&b, b.at, &on_block, &deep, 0., NULL), now = cloth_put_back(&b, fell, &on_block, NULL, was, &deep);
    if (!(was > 0.004) || now > 0.001 || fabs(b.at.p[0].c[2] - 0.106) > 1e-9) { printf("cloth %.1f mm in a block is left %.1f mm in it\n", was * 1e3, now * 1e3); bad = 1; }
    return bad;
}
/// A body made with few triangles has whichever faces its thinning left it. By one that chanced to look down, well above the lowest of the body, the
/// skin before it was taken for something between the legs and cut away: the inside of the body was outside then, and trousers were cut within it.
static int fork_(void) {
    Mem first;
    mem_open(&first);
    int bad = folded(&first);
    mem_close(&first);
    for (int flat = 0; flat < 2; flat++) for (int by = 1; by < 4; by++) {
        const int nx = 32 / by, ny = 20 / by;
        const uint32_t row = (uint32_t)nx + 1, many = row * ((uint32_t)ny + 1);
        Mem mem;
        mem_open(&mem);
        Mem *m = &mem;
        V3s at = {0}; Tris tris = {0};
        for (int top = 0; top < 2; top++) for (int j = 0; j <= ny; j++) for (int i = 0; i <= nx; i++) {
            const double x = 0.32 * i / nx - 0.16, y = 0.2 * j / ny - 0.1;
            PUSH(m, at, v3((float)x, (float)y, top ? 1.1f : (float)under_at(x, y, flat)));
        }
        #define QUAD(a, b, c, d) do { PUSH(m, tris, ((Tri){{a, b, c}})); PUSH(m, tris, ((Tri){{a, c, d}})); } while (0)
        for (uint32_t j = 0; j < (uint32_t)ny; j++) for (uint32_t i = 0; i < (uint32_t)nx; i++) { const uint32_t a = j * row + i, t = a + many; QUAD(a, a + row, a + row + 1, a + 1); QUAD(t, t + 1, t + row + 1, t + row); }
        for (uint32_t i = 0; i < (uint32_t)nx; i++) { const uint32_t a = i, b = (uint32_t)ny * row + i; QUAD(a, a + 1, a + 1 + many, a + many); QUAD(b + 1, b, b + many, b + 1 + many); }
        for (uint32_t j = 0; j < (uint32_t)ny; j++) { const uint32_t a = j * row, b = a + (uint32_t)nx; QUAD(a + row, a, a + many, a + row + many); QUAD(b, b + row, b + row + many, b + many); }
        #undef QUAD
        Tri3s faces = {0}; Flags keep = {0}; LegsBetween legs; Mesh skin;
        const D3 hips[2] = {{{-0.09, 0., 0.96}}, {{0.09, 0., 0.96}}};
        for (size_t t = 0; t < tris.n; t++) { const uint32_t *v = tris.p[t].v; PUSH(m, faces, ((Tri3){{AT(at, v[0]), AT(at, v[1]), AT(at, v[2])}})); }
        if (!cloth_between(hips, faces, &legs)) return 1;
        for (size_t t = 0; t < faces.n; t++) PUSH(m, keep, !cloth_across(&legs, &faces.p[t]));
        const Mesh whole_ = mesh_of_tris(m, at, tris), left = mesh_keep(m, &whole_, keep);
        if (cloth_wrapped(m, &left, 0., NULL, &legs, 2, &skin)) return 1;
        size_t within_ = 0;
        for (size_t v = 0; v < skin.at.n; v++) { const D3 p = wide(skin.at.p[v]); within_ += fabs(p.c[0]) > 0.03 && fabs(p.c[0]) < 0.13 && fabs(p.c[1]) < 0.07 && p.c[2] < 1.07 && p.c[2] > under_at(p.c[0], p.c[1], flat) + 0.04; }
        printf("%d x %d faces%s: free up to %.3f, %zu of %zu points of its skin in the flesh\n", nx, ny, flat ? ", some flat" : "", legs.top, within_, skin.at.n);
        // Lowest in the middle at 0.87, or between the two rows of a coarse one that are next to that.
        if (legs.top > 0.8755 || within_) { printf("into the body\n"); bad = 1; }
        mem_close(&mem);
    }
    return bad;
}

/// A box in triangles, and what is asked of cloth sewn to it, first as it should be, then with odd numbers in it: it is cloth, or it is told why not.
static Mesh crate(Mem *m, D3 half) {
    V3s at = {0};
    Tris tris = {0};
    static const uint32_t SIDES_[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    for (int i = 0; i < 8; i++) PUSH(m, at, v3((float)(i & 1 ? half.c[0] : -half.c[0]), (float)(i & 2 ? half.c[1] : -half.c[1]), (float)(i & 4 ? half.c[2] * 2. : 0.)));
    for (int i = 0; i < 6; i++) { const uint32_t *q = SPOT(SIDES_, i); PUSH(m, tris, ((Tri){{q[0], q[1], q[2]}})); PUSH(m, tris, ((Tri){{q[0], q[2], q[3]}})); }
    return mesh_of_tris(m, at, tris);
}
/// Pulled on over a post, a body that has no bones: it stays up, its ends are where they were cut, a belt holds what nothing else does.
static int over(void) {
    int bad = 0;
    for (int i = 0; i < 3; i++) {
        Mem mem;
        mem_open(&mem);
        Mem *m = &mem;
        const Mesh body = crate(m, d3(0.1, 0.1, 0.25)), form = crate(m, d3(0.115, 0.115, 0.2575));
        RStuffed r = {.worn = true, .fill = SOFT_NONE, .gather = 0.05};
        PUSH(m, r.open, ((RSoftLine){.name = said("top"), .axis = 2, .at = i == 1 ? 0.3 : 0.45}));
        PUSH(m, r.open, ((RSoftLine){.name = said("hem"), .axis = 2, .at = 0.1}));
        PUSH(m, r.cinch, ((RSoftLine){.name = said("belt"), .axis = 2, .at = 0.27, .tight = 0.05}));
        if (i == 2) { RSoftLine l = {.name = said("cut")}; PUSH(m, l.pts, d3(0., 0., 0.2)); PUSH(m, l.pts, d3(0., 0.02, 0.4)); PUSH(m, r.open, l); }
        RClothFall fall = fall_of((RCut){.is = CUT_STUFFED, .stuffed = &r}, 0.012);
        fall.slack = 0.1;
        fall.time = 1.;
        const ClothFalls o = {.f = &fall, .form = &form, .inside = &body, .n_inside = 1, .ask = {.threads = 2}};
        ClothFallen out;
        const Why why = cloth_fallen(m, &o, &out);
        if (why) { printf("over %d: %s\n", i, why); bad = 1; mem_close(&mem); continue; }
        double lo = 1e9, hi = -1e9;
        size_t mouths = 0;
        for (size_t v = 0; v < out.pattern.at.n; v++) { lo = least(lo, AT(out.pattern.at, v).c[2]); hi = most(hi, AT(out.pattern.at, v).c[2]); }
        for (size_t l = 0; l < out.pattern.lines.n; l++) mouths += strcmp(AT(out.pattern.lines, l).name, "belt") != 0;
        if (out.pattern.aired || mouths < 2 || lo < 0.03 || lo > 0.16 || hi < 0.27 || hi > 0.5) { printf("over %d: %zu mouths, from %.3f to %.3f\n", i, mouths, lo, hi); bad = 1; }
        mem_close(&mem);
    }
    if (!bad) puts("pulled on, and it stays up");
    return bad;
}
static int stuffed(unsigned rounds) {
    static const RSoftFill FILLS[] = {SOFT_PACKED, SOFT_WOOL, SOFT_GRAIN, SOFT_AIR, SOFT_NONE};
    size_t fell = 0, told = 0;
    int bad = 0;
    uint64_t first = 0;
    for (uint32_t i = 0; i < rounds; i++) {
        uint32_t s = i * 2654435761u + 9;
        Mem mem;
        mem_open(&mem);
        Mem *m = &mem;
        const bool plain = i < 12;
        Mesh form = crate(m, d3(0.15, 0.09, 0.2)), in = crate(m, d3(0.04, 0.03, 0.1));
        // The last of the plain ones are the first again on other threads: the same to the bit.
        const uint32_t as = i == 10 || i == 11 ? 0 : i;
        RStuffed r = {.edges = as % 3 != 1, .fill = FILLS[as % 5], .full = 0.8, .weight = 300., .give = 0.004, .lumps = 1., .plump = 0.005, .gather = 0.1};
        const bool open = as % 5 == 2 && as > 4;
        if (as % 2 == 0) PUSH(m, r.cinch, ((RSoftLine){.name = said("waist"), .axis = 2, .at = 0.22, .tight = 0.2, .wide = as % 4 ? 0. : 0.03}));
        if (as % 3 == 0) { RSoftLine l = {.name = said("front")}; PUSH(m, l.pts, d3(0., -0.09, 0.05)); PUSH(m, l.pts, d3(0., -0.09, 0.35)); PUSH(m, r.seams, l); }
        if (as % 4 == 1) PUSH(m, r.pull, ((RSoftPull){.at = d3(0., -0.09, 0.3), .deep = 0.02, .r = 0.01}));
        if (open) PUSH(m, r.open, ((RSoftLine){.name = said("mouth"), .axis = 2, .at = 0.35}));
        RClothFall fall = fall_of((RCut){.is = CUT_STUFFED, .stuffed = &r}, 0.02);
        fall.slack = 0.08;
        fall.time = plain ? 0.7 : 0.3;
        if (!plain) for (uint32_t k = 1 + next(&s) % 3; k; k--) switch (next(&s) % 16) {
            case 0: r.full = odd(&s); break;
            case 1: r.weight = odd(&s); break;
            case 2: r.give = odd(&s); break;
            case 3: r.lumps = odd(&s); break;
            case 4: r.plump = odd(&s); break;
            case 5: r.gather = odd(&s); break;
            case 6: fall.slack = odd(&s); break;
            case 7: { RSoftLine l = {.name = said("odd"), .axis = next(&s) % 5}; l.at = odd(&s); l.tight = odd(&s); l.wide = odd(&s); PUSH(m, r.cinch, l); break; }
            case 8: { RSoftLine l = {.name = said("odd")}; for (uint32_t j = next(&s) % 4; j; j--) { D3 p = d3(0., 0., 0.); p.c[0] = odd(&s); p.c[1] = odd(&s); PUSH(m, l.pts, p); } PUSH(m, r.seams, l); break; }
            case 9: { RSoftPull p = {.r = 0.01}; p.at.c[2] = odd(&s); p.deep = odd(&s); p.r = odd(&s); PUSH(m, r.pull, p); break; }
            case 10: { RSoftLine l = {.name = said("mouth"), .axis = next(&s) % 3}; l.at = odd(&s); PUSH(m, r.open, l); break; }
            case 11: fall.step = odd(&s); break;
            case 12: { const uint32_t v = next(&s) % 8, k = next(&s) % 3; AT(form.at, v).c[k] = (float)odd(&s); break; }
            case 13: form.corners.n -= 3; form.from.n = 0; break;
            case 14: r.fill = FILLS[next(&s) % 5]; r.pull.n = 0; break;
            default: { const uint32_t v = next(&s) % 8, k = next(&s) % 3; AT(in.at, v).c[k] = (float)odd(&s); break; }
        }
        const ClothFalls o = {.f = &fall, .form = &form, .inside = &in, .n_inside = as % 5 == 1 ? 1 : 0, .ask = {.threads = i == 10 ? 1 : i == 11 ? 5 : 2}};
        ClothFallen out;
        const Why why = cloth_fallen(m, &o, &out);
        if (why) { told++; if (plain) { printf("%u: %s\n", i, why); bad = 1; } mem_close(&mem); continue; }
        fell++;
        const ClothPattern *p = &out.pattern;
        D3 lo = d3(1e9, 1e9, 1e9), hi = d3(-1e9, -1e9, -1e9);
        bool waist = false, mouth = false;
        for (size_t v = 0; v < p->at.n; v++) for (int k = 0; k < 3; k++) { const double x = AT(p->at, v).c[k]; if (!isfinite(x)) bad = 1; lo.c[k] = least(lo.c[k], x); hi.c[k] = most(hi.c[k], x); }
        if (p->flat.n != p->tris.n) bad = 1;
        for (size_t l = 0; l < p->lines.n; l++) { waist |= !strcmp(AT(p->lines, l).name, "waist"); mouth |= !strcmp(AT(p->lines, l).name, "mouth"); }
        if (plain) {
            const uint64_t sum = SUM(7, p->at.p, p->at.n * sizeof(D3));
            if (!i) first = sum;
            if ((i == 10 || i == 11) && sum != first) { printf("other threads, other cloth\n"); bad = 1; }
            if (p->aired == open || mouth != open || waist != (as % 2 == 0)) { printf("%u: its lines or its mouth are not there\n", i); bad = 1; }
            // As large as its form about; grain stands on the floor its form stood on.
            for (int k = 0; k < 2; k++) if (hi.c[k] - lo.c[k] < 0.1 || hi.c[k] - lo.c[k] > 0.6) { printf("%u: %.3f across\n", i, hi.c[k] - lo.c[k]); bad = 1; }
            if (r.fill == SOFT_GRAIN && fabs(lo.c[2]) > 0.02) { printf("%u: grain at %.3f\n", i, lo.c[2]); bad = 1; }
            // A cord is as short as it is told.
            if (as % 4 == 0 && as != 4 && as != 8) for (size_t l = 0; l < p->lines.n; l++) if (!strcmp(AT(p->lines, l).name, "waist")) {
                const Ids *v = &AT(p->lines, l).v;
                double round_ = 0.;
                for (size_t k = 0; k < v->n; k++) round_ += dlen(dsub(AT(p->at, AT(*v, k)), AT(p->at, AT(*v, (k + 1) % v->n))));
                if (round_ < 0.6 || round_ > 0.96 * 0.9) { printf("%u: the cord is %.3f round\n", i, round_); bad = 1; }
            }
            ClothPaths at = {0};
            if (waist && (cloth_lines_at(m, p, said("waist"), &at) || !at.n)) bad = 1;
            if (!cloth_lines_at(m, p, said("no such"), &at)) bad = 1;
        }
        mem_close(&mem);
    }
    printf("%zu stuffed, %zu told why not\n", fell, told);
    return bad;
}
int main(int n, char **arg) {
    if (n > 1 && !strcmp(arg[1], "falls")) return falls();
    if (n > 1 && !strcmp(arg[1], "pulls")) return pulls();
    if (n > 1 && !strcmp(arg[1], "whole")) return hangs();
    if (n > 2 && !strcmp(arg[1], "fuzz")) return fuzz((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "race")) return race((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "wear")) return wear((unsigned)atoi(arg[2]));
    if (n > 2 && !strcmp(arg[1], "spoilt")) return spoilt((unsigned)atoi(arg[2]));
    if (n > 1 && !strcmp(arg[1], "sewn")) return sewn();
    if (n > 1 && !strcmp(arg[1], "over")) return over();
    if (n > 2 && !strcmp(arg[1], "stuffed")) return stuffed((unsigned)atoi(arg[2]));
    if (n > 1 && !strcmp(arg[1], "fork")) return fork_();
    return 2;
}
