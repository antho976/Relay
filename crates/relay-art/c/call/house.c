// What a house and a heap of goods are put together of: `pieces` of src/world/house.rs and `goods` of src/world/yard.rs. No geometry,
// but which pieces there are, how large, and where each stands.
#include "call/house.h"

#define TOLD(list, ...) PUSH(m, list, __VA_ARGS__)
CallDice call_dice(uint64_t seed, uint64_t k) { return (CallDice){seed * 0xD6E8FEB86659FD93u ^ k * 0x9E3779B97F4A7C15u ^ 0x5851F42Du}; }
double call_next(CallDice *d) {
    uint64_t z = d->at += 0x9E3779B97F4A7C15u;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
    return (double)((z ^ (z >> 31)) >> 11) / 9007199254740992.;
}
double call_from(CallDice *d, double a, double b) { return a + (b - a) * call_next(d); }
double call_about(CallDice *d, double a, double by) { return a * (1. + by * (2. * call_next(d) - 1.)); }

static const char *const WOOD_PLASTER[] = {"Plaster", "Wood", NULL}, *const WOOD[] = {"Wood", NULL}, *const PLASTER[] = {"Plaster", "Stone", NULL}, *const BRICK[] = {"Brick", "Mortar", "Stone", NULL}, *const STONES[] = {"Stone", "Mortar", NULL},
    *const SLATE[] = {"Slate", "Wood", NULL}, *const CLAY[] = {"Clay", "Wood", NULL}, *const BEAMS[] = {"Wood", "Beams", NULL}, *const IRON[] = {"Iron", NULL}, *const STONE[] = {"Stone", NULL};
const char *const *call_kit_mats(Text what, Text kind) {
    bool planks = recipe_is(kind, "planks");
    if (recipe_is(what, "wall")) return recipe_is(kind, "timber") ? WOOD_PLASTER : planks ? WOOD : recipe_is(kind, "plaster") ? PLASTER : recipe_is(kind, "brick") ? BRICK : STONES;
    if (recipe_is(what, "stairs")) return recipe_is(kind, "wood") ? WOOD : STONE;
    if (recipe_is(what, "floor")) return planks ? WOOD : STONES;
    if (recipe_is(what, "fence")) return recipe_is(kind, "picket") || recipe_is(kind, "rail") ? WOOD : IRON;
    if (recipe_is(what, "roof")) return recipe_is(kind, "slate") ? SLATE : recipe_is(kind, "clay") ? CLAY : BEAMS;
    return STONE;
}

/// A hole in a front: the middle along it, how wide, how high, how far over its floor; what stands in it.
typedef struct { RReal4 at; bool door; double open; } Hole;
typedef struct { Hole *p; size_t n, cap; } Holes;
/// A front: which floor, whether it is the back, how far out it stands, and what is in it.
typedef struct { size_t storey; bool back; double y, z, high, thick; Holes holes; } Front;
typedef struct { Front *p; size_t n, cap; } Fronts;

/// Of each storey, how high it is: the ground is the highest.
static double high(const RHouse *h, size_t i) { return h->size.c[2] * (i == 0 ? 1.12 : 1.); }
/// The Rust adds up from -0, and a house that stands on the ground stands at -0.
static double foot(const RHouse *h, size_t i) { double z = -0.; for (size_t j = 0; j < i; j++) z += high(h, j); return z; }
static double thick(const RHouse *h, size_t storey) {
    if (storey && recipe_is(h->kind, "timber")) return 0.18;
    return recipe_is(h->kind, "brick") ? 0.24 : recipe_is(h->kind, "plaster") ? 0.30 : 0.36;
}
/// Its front and its back, floor by floor.
static Fronts fronts(Mem *m, const RHouse *h) {
    CallDice d = call_dice(h->seed, 0x4005); double w = h->size.c[0], deep = h->size.c[1]; Fronts out = {0};
    for (size_t storey = 0; storey < h->storeys; storey++) for (int back = 0; back < 2; back++) {
        double tall = high(h, storey), room = w - 0.7; Front f = {.storey = storey, .back = back, .high = tall, .thick = thick(h, storey)};
        if (storey == 0 && !back) {
            // A door to one side, and beside it a window, wide where something is sold.
            double side = call_next(&d) < 0.5 ? -1. : 1., dw = 1.02, dx = side * (w / 2. - 0.55 - dw / 2.);
            TOLD(f.holes, (Hole){{{dx + w / 2., dw, least(2.15, tall - 0.55), 0.}}, true, 0.});
            double a = side < 0. ? dx + dw / 2. + 0.55 : -w / 2. + 0.5, b = side < 0. ? w / 2. - 0.5 : dx - dw / 2. - 0.55, free_ = b - a;
            size_t n = h->shop ? 1 : place(most(floor((free_ + 0.7) / 1.75), 1.));
            double ow = h->shop ? least(free_, 2.8) : least(free_ / (double)n - 0.5, 1.15), oh = h->shop ? least(1.55, tall - 1.3) : least(1.25, tall - 1.5), z = h->shop ? 0.72 : 0.98;
            if (ow > 0.4) for (size_t i = 0; i < n; i++) {
                double x = a + free_ * ((double)i + 0.5) / (double)n;
                call_next(&d);                                              // whether it is lit
                TOLD(f.holes, (Hole){{{x + w / 2., ow, oh, z}}, false, h->shop ? 0. : call_next(&d)});
            }
        } else {
            size_t n = place(most(round((room + 0.5) / 1.75), 1.)); double ow = within(room / (double)n - 0.62, 0.5, 1.15), oh = within(tall * 0.50, 0.6, 1.45), z = tall * 0.32;
            for (size_t i = 0; i < n; i++) {
                double x = room * (((double)i + 0.5) / (double)n - 0.5);
                if (back && !(call_next(&d) < 0.6)) continue;
                call_next(&d);
                TOLD(f.holes, (Hole){{{x + w / 2., ow, oh, z}}, false, call_next(&d)});
            }
        }
        f.y = back ? deep / 2. : -deep / 2. - h->jetty * (double)storey;
        f.z = foot(h, storey);
        TOLD(out, f);
    }
    return out;
}
static bool shutters(const RHouse *h, const Hole *o) { return o->open > 0.45 && o->at.c[1] < 1.3 && !h->shop; }

static RKit piece(const RHouse *h, const char *what, Text kind, D3 size, uint64_t seed, double gable) {
    bool wall = !strcmp(what, "wall");
    return (RKit){.what = recipe_words(what), .kind = kind, .size = size, .seed = h->seed * 31 + seed, .age = h->age, .gable = gable, .end = true, .grime = wall ? least(0.80 + 0.5 * h->age, 1.) : 0., .foot = wall && ((seed < 100 && seed / 7 < 2) || seed == 100 || seed == 101)};
}
static Text kind_of(const RHouse *h, size_t storey) { return recipe_is(h->kind, "timber") && storey == 0 ? T("rubble") : recipe_is(h->kind, "stone") ? T("ashlar") : h->kind; }
/// Brick by brick only to the street: round the sides bricks are what the wall is covered with.
static Text plain(const RHouse *h, size_t storey) { Text k = kind_of(h, storey); return recipe_is(k, "brick") ? T("plaster") : k; }
CallPieces call_house(Mem *m, const RHouse *h) {
    double w = h->size.c[0], deep = h->size.c[1]; size_t n = h->storeys; bool gabled = recipe_is(h->front, "gable"); CallPieces out = {0}; Fronts all = fronts(m, h);
    for (size_t i = 0; i < all.n; i++) {
        const Front *f = &all.p[i]; double gable = gabled && f->storey + 1 == n ? h->ridge : 0.;
        RKit k = piece(h, "wall", f->back ? plain(h, f->storey) : kind_of(h, f->storey), d3(w, f->thick, f->high + gable), (uint64_t)i * 7 + 1, gable);
        for (size_t j = 0; j < f->holes.n; j++) TOLD(k.open, f->holes.p[j].at);
        D3 at = d3(-w / 2., f->y + (f->back ? -f->thick / 2. : f->thick / 2.), f->z);
        TOLD(out, (CallPiece){k, f->back ? xf_at(d3(w / 2., at.c[1], at.c[2]), d3(0., 0., 180.)) : xf_move(at)});
    }
    for (size_t storey = 0; storey < n; storey++) {
        double y0 = -deep / 2. - h->jetty * (double)storey, y1 = deep / 2., t = thick(h, storey), gable = !gabled && storey + 1 == n ? h->ridge : 0.;
        for (int side = 0; side < 2; side++) {
            double s = side ? 1. : -1.; RKit k = piece(h, "wall", plain(h, storey), d3(y1 - y0 - 0.04, t, high(h, storey) + gable), 100 + (uint64_t)storey * 2 + (uint64_t)side, gable);
            // A hair in from the fronts' ends, that no face lies in another's. Its outside out: a wall's is at its -Y.
            TOLD(out, (CallPiece){k, xf_at(d3(s * (w / 2. - t / 2. - 0.004), side ? y0 + 0.02 : y1 - 0.02, foot(h, storey)), d3(0., 0., 90. * s))});
        }
    }
    double y0 = -deep / 2. - h->jetty * (double)(n - 1), over = 0.38, mid = (y0 + deep / 2.) / 2., eaves = foot(h, n), z = eaves + 0.06, far = (gabled ? deep / 2. - y0 : w) + 2. * over;
    RKit roof = piece(h, "roof", h->roof, d3(far, gabled ? w : deep / 2. - y0, h->ridge + 0.10), 200, 0.);
    TOLD(out, (CallPiece){roof, gabled ? xf_at(d3(0., y0 - over, z), d3(0., 0., 90.)) : xf_move(d3(-far / 2., mid, z))});
    // Its chimney, out of the slope near the ridge.
    double side = h->seed & 1 ? 1. : -1., cx = side * w * (gabled ? 0.26 : 0.33), cy = gabled ? deep * 0.16 : mid + (deep / 2. - y0) * 0.16;
    TOLD(out, (CallPiece){piece(h, "wall", T("brick"), d3(0.95, 0.5, h->ridge * 0.75 + 1.1), 201, 0.), xf_at(d3(cx - 0.25, cy - 0.475, eaves + h->ridge * 0.35), d3(0., 0., 90.))});
    // Doors and shutters are boards side by side.
    for (size_t i = 0; i < all.n; i++) for (size_t j = 0; !all.p[i].back && j < all.p[i].holes.n; j++) {
        const Front *f = &all.p[i]; const Hole *o = &f->holes.p[j]; double x = o->at.c[0] - w / 2., ow = o->at.c[1], oh = o->at.c[2], up = o->at.c[3]; uint64_t seed = 300 + (uint64_t)i * 16 + (uint64_t)j;
        if (o->door) { TOLD(out, (CallPiece){piece(h, "wall", T("planks"), d3(ow - 0.04, 0.08, oh - 0.03), seed, 0.), xf_move(d3(x - ow / 2. + 0.02, f->y + f->thick * 0.42, 0.02))}); continue; }
        // Folded back against the wall, or half to; not all have them.
        if (shutters(h, o)) for (int k = 0; k < 2; k++) {
            double s = k ? 1. : -1., q = o->open * 7.3 + s * 0.31, turn = 4. + 24. * fabs(q - trunc(q)), sw = ow / 2. - 0.01, a = turn * (3.14159265358979323846264338327950288 / 180.), c = sw * cos(a), e = sw * sin(a);
            D3 at = k ? d3(x + ow / 2. + 0.04, f->y - 0.05, f->z + up - 0.02) : d3(x - ow / 2. - 0.04 - c, f->y - 0.05 - e, f->z + up - 0.02);
            TOLD(out, (CallPiece){piece(h, "wall", T("planks"), d3(sw, 0.05, oh + 0.04), seed + (k ? 8 : 0), 0.), xf_at(at, d3(0., 0., -turn * s))});
        }
    }
    return out;
}
Text call_house_mat(const RHouse *h, const RKit *k, const char *n) {
    if (!strcmp(n, "Wood") && !recipe_is(k->kind, "planks")) return recipe_is(k->kind, "shingle") ? T("Shingle") : T("Beams");
    return !strcmp(n, "Plaster") && recipe_is(h->kind, "brick") ? T("Brick") : recipe_words(n);
}

static RProp thing(CallDice *d, const char *what) {
    double r; RProp o = {.what = recipe_words(what)};
    if (!strcmp(what, "barrel")) { r = call_about(d, 0.58, 0.12); o.size = d3(r, r, r * call_from(d, 1.4, 1.55)); }
    else if (!strcmp(what, "keg")) { r = call_about(d, 0.36, 0.10); o.size = d3(r, r, r * 1.4); o.what = T("barrel"); }
    else if (!strcmp(what, "bucket")) { r = call_about(d, 0.30, 0.08); o.size = d3(r, r, r * 1.1); }
    else if (!strcmp(what, "jar")) { r = call_about(d, 0.32, 0.15); o.size = d3(r, r, r * 1.2); o.what = T("pot"); o.kind = T("jar"); }
    else {
        static const double CRATE[] = {0.72, 0.15, 0.55, 0.10, 0.50, 0.15}, BOXED[] = {0.46, 0.12, 0.36, 0.10, 0.28, 0.15}, SACK[] = {0.46, 0.10, 0.40, 0.10, 0.62, 0.12};
        const double *x = !strcmp(what, "crate") ? CRATE : !strcmp(what, "box") ? BOXED : SACK;
        for (int k = 0; k < 3; k++) o.size.c[k] = call_about(d, x[2 * k], x[2 * k + 1]);
        if (x == BOXED) o.what = T("crate");
    }
    o.seed = (uint64_t)(call_next(d) * 1e9); o.age = call_from(d, 0.15, 0.4);
    return o;
}
static const char *pick(CallDice *d, const char *const *of, size_t n) { return of[(size_t)(call_next(d) * (double)n) % n]; }
CallGoods call_goods(Mem *m, D3 size, uint64_t seed) {
    static const char *const BACK[] = {"barrel", "crate", "sack", "crate", "barrel", "sack", "jar"}, *const TOP[] = {"box", "crate", "jar", "sack", "", ""}, *const BEFORE[] = {"sack", "bucket", "keg", "jar", "box", "sack"};
    CallDice d = call_dice(seed, 0x600D); CallGoods out = {0}; double wide = size.c[0], x = -wide / 2.; D3s before = {0}; const char *last = "";
    // The back row. A gap now and then, so it is a heap and no shelf.
    while (x < wide / 2. - 0.3) {
        const char *what = pick(&d, BACK, 7);
        if (!strcmp(what, last) && call_next(&d) < 0.6) what = strcmp(what, "crate") ? "crate" : "barrel";
        last = what;
        RProp p = thing(&d, what); double w = p.size.c[0], l = p.size.c[1], h = p.size.c[2]; bool crate = !strcmp(what, "crate");
        if (x + w > wide / 2. + 0.05) break;
        double cx = x + w / 2., cy = -l / 2. - call_from(&d, 0.03, 0.10), turn = crate ? call_from(&d, -7., 7.) : call_from(&d, 0., 360.);
        if (crate) {
            // One on another, if there is room for it, or a small thing.
            const char *top = pick(&d, TOP, 6);
            if (*top) {
                RProp q = thing(&d, top);
                if (h + q.size.c[2] < size.c[2]) {
                    double ax = cx + call_from(&d, -0.08, 0.08), ay = cy + call_from(&d, -0.03, 0.03), a = !strcmp(top, "crate") || !strcmp(top, "box") ? call_from(&d, -16., 16.) : call_from(&d, 0., 360.);
                    TOLD(out, (CallGood){q, xf_at(d3(ax, ay, h - 0.004), d3(0., 0., a))});
                }
            }
        }
        TOLD(out, (CallGood){p, xf_at(d3(cx, cy, 0.), d3(0., 0., turn))});
        TOLD(before, d3(cx, cy - l / 2., w));
        double gap = call_from(&d, 0.015, 0.09), more = call_next(&d) < 0.18 ? call_from(&d, 0.2, 0.5) : 0.;
        x += w + gap + more;
    }
    // Before it, here and there.
    for (size_t i = 0; i < before.n; i++) {
        double cx = before.p[i].c[0], y = before.p[i].c[1], w = before.p[i].c[2];
        if (call_next(&d) > 0.55) continue;
        RProp p = thing(&d, pick(&d, BEFORE, 6));
        if (-y + p.size.c[1] > size.c[1] || p.size.c[0] > w * 1.35) continue;
        double ax = cx + call_from(&d, -0.10, 0.10), ay = y - p.size.c[1] / 2. - call_from(&d, 0.04, 0.14), a = call_from(&d, 0., 360.);
        TOLD(out, (CallGood){p, xf_at(d3(ax, ay, 0.), d3(0., 0., a))});
    }
    return out;
}
