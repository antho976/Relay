// Pieces buildings are put together from: walls with their doors and windows, arches, columns, stairs, roofs, floors and fences. The C
// of src/world/kit.rs, but for `Works` (mason.c).
#include "world/in.h"

static const char *const *mats(Text what, Text kind) {
    static const char *const PLASTER_WOOD[] = {"Plaster", "Wood", NULL}, *const WOOD[] = {"Wood", NULL}, *const PLASTER[] = {"Plaster", "Stone", NULL}, *const BRICK[] = {"Brick", "Mortar", "Stone", NULL}, *const LAID[] = {"Stone", "Mortar", NULL},
        *const SLATE[] = {"Slate", "Wood", NULL}, *const CLAY[] = {"Clay", "Wood", NULL}, *const SHINGLE[] = {"Wood", "Beams", NULL}, *const IRON[] = {"Iron", NULL}, *const STONE[] = {"Stone", NULL};
    if (IS(what, "wall")) return IS(kind, "timber") ? PLASTER_WOOD : IS(kind, "planks") ? WOOD : IS(kind, "plaster") ? PLASTER : IS(kind, "brick") ? BRICK : LAID;
    if ((IS(what, "stairs") && IS(kind, "wood")) || (IS(what, "floor") && IS(kind, "planks")) || (IS(what, "fence") && (IS(kind, "picket") || IS(kind, "rail")))) return WOOD;
    if (IS(what, "floor")) return LAID;
    if (IS(what, "roof")) return IS(kind, "slate") ? SLATE : IS(kind, "clay") ? CLAY : SHINGLE;
    return IS(what, "fence") ? IRON : STONE;
}
size_t kit_parts(Text what, Text kind) { size_t n = 0; for (const char *const *p = mats(what, kind); p[n]; ) n++; return n; }
const char *kit_mat(Text what, Text kind, size_t part) { return part < kit_parts(what, kind) ? mats(what, kind)[part] : NULL; }

/// How high a wall may stand there.
static double peak(const RKit *k, double x) { return k->size.c[2] - k->gable * fabs(2. * x / k->size.c[0] - 1.); }

/// A hole in a wall, with how far its frame reaches round it.
typedef struct { double x, w, z, h; bool round; double ring; } Open;
LIST(Open, Opens);
static double spring_of(const Open *o) { return o->round ? o->z + o->h - o->w / 2. : o->z + o->h; }
/// What it takes of a course from `z0` to `z1`.
static bool takes(const Open *o, double z0, double z1, D2 *out) {
    double half = o->w / 2.;
    if (z1 <= o->z + 1e-6) return false;
    *out = d2(o->x - half, o->x + half);
    if (!o->round) return z0 < o->z + o->h - 1e-6;
    double up = z0 - spring_of(o), r = half + o->ring * 0.6;
    if (up <= 0.) return true;
    if (!(up < r)) return false;
    double w = sqrt(r * r - up * up);
    *out = d2(o->x - w, o->x + w);
    return true;
}
static D2s outline(Mem *m, const Open *o, double more, size_t seg) {
    double a = o->x - o->w / 2. - more, b = o->x + o->w / 2. + more, z = o->z, top = o->z + o->h + more;
    if (!o->round) return D2S(d2(a, z), d2(b, z), d2(b, top), d2(a, top));
    double r = o->w / 2. + more, s = spring_of(o);
    D2s v = D2S(d2(a, z), d2(b, z));
    for (size_t i = 0; i <= seg; i++) { double t = PI64 * (double)i / (double)seg; PUSH(m, v, d2(o->x + r * cos(t), s + r * sin(t))); }
    return v;
}

/// How far behind the stones round a hole what holds them lies: `back`, but where another hole, an end or the top is too near for that.
static double clear_of(const RKit *k, Opens opens, const Open *o, double back) {
    double a = o->x - o->w / 2., b = o->x + o->w / 2., top = o->z + o->h, gap = least(least(a, k->size.c[0] - b), least(peak(k, a), peak(k, b)) - top);
    for (size_t i = 0; i < opens.n; i++) { const Open *q = &opens.p[i]; if (q != o) gap = least(gap, most(q->x - q->w / 2. - b, a - q->x - q->w / 2.)); }
    return gap < back * 2.5 ? -back : back;
}

/// What is left of a wall's height over each place, after its years.
static double wild(const RKit *k, double x, double f, uint32_t s) { return (double)noise_smooth(v3((float)(x * f), 0.37f, 0.f), (uint32_t)k->seed ^ s, (Wrap){0}); }
static double left_of(const RKit *k, double x) {
    if (k->age < 0.3) return k->size.c[2] + 1.;
    double t = (k->age - 0.3) / 0.7;
    return k->size.c[2] * most(1.06 - t * (0.42 + 0.75 * wild(k, x, 0.55, 3) + 0.25 * wild(k, x, 1.9, 4)), 0.12);
}

Cut mason_cut(Text kind, double age) {
    double a = within(age, 0., 1.);
    if (IS(kind, "rubble")) return CUT(0.026 + 0.012 * a, 0.020, 0.020, 0, 0.12 + 0.3 * a);
    if (IS(kind, "brick")) return CUT(0.004 + 0.004 * a, 0.0022 + 0.003 * a, 0., 0, 0.03 + 0.25 * a);
    return CUT(0.009 + 0.012 * a, 0.003 + 0.006 * a, 0.004, 0, 0.03 + 0.30 * a);
}
#define ASHLAR ((Text){"ashlar", 6})

/// A course: from where up to where, and where its stones meet.
typedef struct { double z0, z1; D2s row; } Course;
LIST(Course, Courses);
static Courses courses(Works *w, Text kind, D3 size) {
    Mem *m = w->m; double lx = size.c[0], lz = size.c[2]; bool brick = IS(kind, "brick"), rubble = IS(kind, "rubble"); Courses out = {0};
    // Never more than some thousands, however large the wall.
    double many = sqrt(most((lx * lz) / 220., 1.)), high = brick ? 0.075 : rubble ? 0.21 : 0.31, wide[2] = {brick ? 0.225 : rubble ? 0.16 : 0.42, brick ? 0.225 : rubble ? 0.46 : 0.82};
    if (brick) many = sqrt(most((lx * lz) / 60., 1.));
    high *= many; wide[0] *= many; wide[1] *= many;
    size_t n = many_of(most(round(lz / high), 1.));
    Reals zs = {0};
    PUSH(m, zs, 0.);
    for (size_t i = 0; i < n; i++) { double by = rubble ? FROM(w->d, 0.62, 1.4) : brick ? 1. : FROM(w->d, 0.92, 1.08); PUSH(m, zs, LAST(zs) + by); }
    double by = lz / zs.p[n];
    for (size_t i = 0; i <= n; i++) zs.p[i] *= by;
    for (size_t i = 0; i < n; i++) {
        Reals xs = {0}; Course c = {zs.p[i], zs.p[i + 1], {0}};
        PUSH(m, xs, 0.);
        if (brick) {
            double b = lx / most(round(lx / wide[0]), 1.);
            if (i % 2 == 1) PUSH(m, xs, b / 2.);
            while (LAST(xs) < lx - b * 0.75) PUSH(m, xs, LAST(xs) + b);
        } else {
            if (i % 2 == 1) PUSH(m, xs, wide[0] * FROM(w->d, 0.45, 0.75));
            while (lx - LAST(xs) > wide[1] * 1.25) { double l = FROM(w->d, wide[0], wide[1]); PUSH(m, xs, LAST(xs) + l); }
            if (lx - LAST(xs) > wide[1]) PUSH(m, xs, (LAST(xs) + lx) / 2.);
        }
        if (LAST(xs) < lx - 1e-6) PUSH(m, xs, lx);
        for (size_t j = 0; j + 1 < xs.n; j++) if (xs.p[j + 1] - xs.p[j] > 1e-6) PUSH(m, c.row, d2(xs.p[j], xs.p[j + 1]));
        PUSH(m, out, c);
    }
    return out;
}

/// What lies at the foot of a ruin.
typedef struct { double st, ct, sy, cy, up; D2 at; } Lying;
static D3 lying(const void *of, D3 p) { const Lying *l = of; double x = p.c[0] * l->ct - p.c[2] * l->st, z = p.c[0] * l->st + p.c[2] * l->ct; return d3(l->at.c[0] + x * l->cy - p.c[1] * l->sy, l->at.c[1] + x * l->sy + p.c[1] * l->cy, most(z + l->up, 0.)); }
static void fell(Works *w, size_t part, D2 lo, D2 hi, size_t n, D3 size, const Cut *c) {
    D3s down = {0};                             // where, and how far round
    Cut own = cut_knock(*c, 0.35);
    for (size_t i = 0; i < lower_n(n, 60); i++) {
        double s = FROM(w->d, 0.35, 1.); D3 h;
        for (int k = 0; k < 3; k++) h.c[k] = size.c[k] / 2. * s * FROM(w->d, 0.7, 1.1);
        double r = hypot(h.c[0], h.c[1]); D2 at = {{0., 0.}}; bool free_ = false;
        for (int t = 0; t < 12 && !free_; t++) {
            double side = NEXT(w->d) < 0.6 ? -1. : 1., far = r * 1.05 + square(NEXT(w->d)) * 0.9;
            at.c[0] = FROM(w->d, lo.c[0] + r, most(hi.c[0] - r, lo.c[0] + r));
            at.c[1] = side < 0. ? lo.c[1] - far : hi.c[1] + far;
            free_ = true;
            for (size_t j = 0; j < down.n && free_; j++) free_ = hypot(down.p[j].c[0] - at.c[0], down.p[j].c[1] - at.c[1]) > (down.p[j].c[2] + r) * 0.9;
        }
        if (!free_) continue;
        PUSH(w->m, down, d3(at.c[0], at.c[1], r));
        double yaw = FROM(w->d, 0., TAU64), tip = FROM(w->d, -0.22, 0.22);
        Lying l = {sin(tip), cos(tip), sin(yaw), cos(yaw), 0., at};
        // Sunk by as much as it is tipped, so that it lies on the ground.
        l.up = h.c[2] * fabs(l.ct) + h.c[0] * fabs(l.st) - 0.02 * s;
        mason_block(w, part, dmul(h, -1.), h, &own, (Map){lying, &l});
    }
}

/// Flush where the next piece stands, however rough its stones.
typedef struct { const RKit *k; double lx; } Under;
static D3 under(const void *of, D3 p) { const Under *u = of; double x = within(p.c[0], 0., u->lx); return d3(x, p.c[1], within(p.c[2], 0., peak(u->k, x))); }
/// Round over a door: along x the way round it, z from its middle out.
typedef struct { double x, s, at; } Round;
static D3 round_(const void *of, D3 p) { const Round *r = of; double t = p.c[0] / r->at; return d3(r->x + p.c[2] * cos(t), p.c[1], r->s + p.c[2] * sin(t)); }

static bool stands(const RKit *k, const Open *o, double ring) {
    if (k->age < 0.3) return true;
    for (int i = 0; i <= 8; i++) if (!(left_of(k, o->x + o->w * ((double)i / 8. - 0.5)) > o->z + o->h + ring + 0.1)) return false;
    return true;
}
static void framed(Works *w, const RKit *k, Opens opens);
typedef struct { double a, b, z0, z1; } Laid;
LIST(Laid, Laids);
/// Whether an end of what is laid there is seen: at the wall's own ends, and beside its doors and windows.
static bool ends_there(Opens opens, const Laid *t, double lx) {
    if (t->a < 1e-6 || t->b > lx - 1e-6) return true;
    for (size_t i = 0; i < opens.n; i++) { const Open *o = &opens.p[i]; if (t->z1 > o->z && t->z0 < o->z + o->h && (fabs(o->x - o->w / 2. - t->b) < 1e-6 || fabs(o->x + o->w / 2. - t->a) < 1e-6)) return true; }
    return false;
}
static void by_x(Opens l) { for (size_t i = 1; i < l.n; i++) { Open x = l.p[i]; size_t j = i; for (; j && before64(x.x, l.p[j - 1].x); j--) l.p[j] = l.p[j - 1]; l.p[j] = x; } }
static void wall(Works *w, const RKit *k) {
    Mem *m = w->m; double lx = k->size.c[0], ly = k->size.c[1], lz = k->size.c[2]; bool brick = IS(k->kind, "brick"), plaster = IS(k->kind, "plaster"), rubble = IS(k->kind, "rubble");
    double ring = brick ? 0.22 : least(0.16 + 0.05 * lz, 0.34); Opens opens = {0};
    for (size_t i = 0; i < k->open.n; i++) { const double *o = k->open.p[i].c; PUSH(m, opens, (Open){.x = o[0], .w = o[1], .h = o[2], .z = o[3], .round = k->round, .ring = ring}); }
    if (IS(k->kind, "timber") || IS(k->kind, "planks")) { framed(w, k, opens); return; }
    size_t seg = (size_t[]){16, 10, 6, 4}[lower_n(w->level, 3)];
    Cut stone = mason_cut(brick ? ASHLAR : k->kind, k->age);
    // Its middle, a little behind the faces of its stones all round, at its ends and in its doors too: what holds them, and all there is of it from afar.
    bool bare = w->level >= 2 || plaster;
    double back = bare ? 0. : (rubble ? 0.022 : 0.010) * (w->level > 0 ? 2. : 1.);
    size_t core = plaster ? 0 : 1, trim = plaster ? 1 : brick ? 2 : 0;
    if (bare && !plaster) core = 0;
    Courses all = courses(w, k->kind, k->size);
    Under own = {k, lx};
    D3s tops = {0}; Laids laid = {0};
    for (size_t i = 0; i < all.n; i++) for (size_t j = 0; j < all.p[i].row.n; j++) {
        double z0 = all.p[i].z0, z1 = all.p[i].z1, x0 = all.p[i].row.p[j].c[0], x1 = all.p[i].row.p[j].c[1];
        if (left_of(k, (x0 + x1) / 2.) < (z0 + z1) / 2.) continue;
        PUSH(m, tops, d3(x0, x1, z1));
        // What its doors, lintels and sills leave of it, as far as the slope of its gable leaves it a hand's height.
        D2s parts = D2S(d2(x0, x1));
        if (k->gable > 0.) {
            double reach = lx / 2. * (1. - most(z0 + 0.05 - (lz - k->gable), 0.) / k->gable), p = most(x0, lx / 2. - reach), q = least(x1, lx / 2. + reach);
            parts.p[0] = d2(p, q);
            parts.n = q - p > 0.05;
        }
        for (size_t c = 0; c < opens.n; c++) {
            const Open *o = &opens.p[c]; D2 took[2]; size_t n = takes(o, z0, z1, &took[0]);
            if (!o->round && z1 > o->z + o->h + 1e-6 && z0 < o->z + o->h + ring - 1e-6) {
                double a = o->x - o->w / 2. - ring * 0.8, b = o->x + o->w / 2. + ring * 0.8, low = o->z + o->h, high = o->z + o->h + ring, p = most(x0, a), q = least(x1, b);
                // The course goes on below its ends, and over it.
                if (low - z0 > 0.03) {
                    double q1 = least(q, o->x - o->w / 2.), p2 = most(p, o->x + o->w / 2.);
                    if (q1 - p > 0.035) PUSH(m, laid, (Laid){p, q1, z0, low});
                    if (q - p2 > 0.035) PUSH(m, laid, (Laid){p2, q, z0, low});
                }
                if (z1 - high > 0.03 && q - p > 0.035) PUSH(m, laid, (Laid){p, q, high, z1});
                took[n++] = d2(a, b);
            }
            for (size_t t = 0; t < n; t++) parts = wild_split(m, parts, took[t].c[0], took[t].c[1], 0.035);
        }
        for (size_t c = 0; c < parts.n; c++) PUSH(m, laid, (Laid){parts.p[c].c[0], parts.p[c].c[1], z0, z1});
    }
    // The outline of what stands: along its foot, and back over the tops of its stones.
    size_t n = within_n(many_of(ceil(lx / 0.12)), 8, 400);
    D2s top = {0};
    if (k->age < 0.3 || (plaster && w->level > 1)) {
        PUSH(m, top, d2(lx - back, lz - k->gable - back));
        if (!(k->gable <= 0.)) PUSH(m, top, d2(lx / 2., lz - back));
        PUSH(m, top, d2(back, lz - k->gable - back));
    } else for (size_t i = n; i-- > 0;) {
        double x = lx * ((double)i + 0.5) / (double)n, z = 0.05;
        for (size_t t = 0; t < tops.n; t++) if (tops.p[t].c[0] <= x && x <= tops.p[t].c[1]) z = most(z, tops.p[t].c[2]);
        z = most(least(z, peak(k, x) - (k->gable > 0. ? 0.06 : 0.)), 0.05) - (bare ? 0. : 0.03);
        double a = least(lx * (double)(i + 1) / (double)n, lx - back), b = most(lx * (double)i / (double)n, back);
        if (top.n && fabs(LAST(top).c[1] - z) < 1e-6) LAST(top) = d2(b, z);
        else { PUSH(m, top, d2(a, z)); PUSH(m, top, d2(b, z)); }
    }
    // Doors cut its foot; windows are holes in it.
    D2s foot = D2S(d2(back, 0.)); RD2sList loops = {0}; Opens doors = {0}; D2s fallen = {0};
    PUSH(m, loops, foot);
    for (size_t i = 0; i < opens.n; i++) if (opens.p[i].z < 0.02) PUSH(m, doors, opens.p[i]);
    by_x(doors);
    for (size_t i = 0; i < doors.n; i++) {
        D2s v = outline(m, &doors.p[i], clear_of(k, doors, &doors.p[i], back), seg); double a = v.p[0].c[0], b = v.p[1].c[0];
        PUSH(m, foot, d2(a, 0.));
        if (stands(k, &doors.p[i], ring)) for (size_t j = v.n; j-- > 2;) PUSH(m, foot, v.p[j]);
        // Its top has fallen: only its sides stand.
        else { PUSH(m, foot, d2(a, 0.05)); PUSH(m, foot, d2(b, 0.05)); }
        PUSH(m, foot, d2(b, 0.));
    }
    for (size_t i = 0; i < opens.n; i++) {
        const Open *o = &opens.p[i]; bool up = stands(k, o, ring);
        if (o->z >= 0.02 && up) PUSH(m, loops, outline(m, o, clear_of(k, opens, o, back), seg));
        if (!up) PUSH(m, fallen, d2(o->x - o->w / 2., o->x + o->w / 2.));
    }
    PUSH(m, foot, d2(lx - back, 0.));
    for (size_t i = 0; i < top.n; i++) PUSH(m, foot, top.p[i]);
    loops.p[0] = wild_dedup(foot, 1e-9);
    // A fallen door leaves the wall in two: each side of it alone.
    double y = ly / 2. - back;
    if (!fallen.n) mason_slab(w, core, loops.p, loops.n, -y, y, FLAT_);
    else {
        Reals cuts = {0};
        for (size_t i = 0; i < fallen.n; i++) { PUSH(m, cuts, fallen.p[i].c[0]); PUSH(m, cuts, fallen.p[i].c[1]); }
        PUSH(m, cuts, 0.); PUSH(m, cuts, lx);
        wild_sorted(cuts);
        for (size_t i = 0; i + 1 < cuts.n; i += 2) {
            double c0 = cuts.p[i] + back, c1 = cuts.p[i + 1] - back;
            if (!(c1 - c0 > 0.05)) continue;
            size_t many = upper_n(many_of(ceil((c1 - c0) / 0.12)), 2);
            D2s v = D2S(d2(c0, 0.), d2(c1, 0.));
            for (size_t j = many; j-- > 0;) {
                double a = c0 + (c1 - c0) * (double)(j + 1) / (double)many, b = c0 + (c1 - c0) * (double)j / (double)many, x = (a + b) / 2., z = 0.05;
                for (size_t t = 0; t < laid.n; t++) if (laid.p[t].a <= x && x <= laid.p[t].b) z = most(z, laid.p[t].z1);
                z = most(least(z, peak(k, x)), 0.05) - 0.03;
                PUSH(m, v, d2(a, z)); PUSH(m, v, d2(b, z));
            }
            v = wild_dedup(v, 1e-9);
            mason_slab(w, core, &v, 1, -y, y, FLAT_);
        }
    }
    Cut c = mason_cut(k->kind, k->age); bool one_deep = brick && k->n == KIT_ASIDE;
    if (one_deep) c = CUT(0., c.rough, 0., 0, 0.);
    if (!bare) {
        double out = rubble ? 0.022 : brick ? 0.0025 : 0.006, joint = rubble ? 0.007 : brick ? 0.005 : 0.003;
        for (size_t i = 0; i < laid.n; i++) {
            Laid t = laid.p[i]; double f = FROM(w->d, -out, out), g = FROM(w->d, -out, out);
            // Flush with the next piece at its ends.
            double a = t.a < 1e-6 ? 0. : t.a + joint, b = t.b > lx - 1e-6 ? lx : t.b - joint, y0 = -ly / 2. + f, y1 = ly / 2. + g;
            // Of a side nobody comes near one brick deep is laid, to the street.
            if (one_deep) { mason_block(w, 0, d3(a, y0, t.z0 + joint), d3(b, y0 + 0.10, t.z1 - joint), &c, (Map){under, &own}); continue; }
            // Where it is seen from its end a thick wall is of several stones, which meet elsewhere in every other course.
            // Of bricks there is half a one more in each of those, of stones one less: a mason lays long ones through.
            size_t deep = 1; bool odd = false;
            if (ends_there(opens, &t, lx)) { deep = upper_n(many_of(round(ly / (brick ? 0.225 : ly < 1.5 ? 0.62 : 0.87))), 1); odd = deep > 1 && many_of(round(t.z0 / (t.z1 - t.z0))) % 2; if (odd && !brick) { deep--; odd = false; } }
            // In a joint as narrow as between cut stones it is flat; the last course is seen from above.
            Cut own_ = c;
            if (!brick && !rubble) own_.joined = (t.z1 < lz - k->gable - 0.01 ? 4 : 0) | (ends_there(opens, &t, lx) ? 0 : 1);
            for (size_t j = 0; j < deep + odd; j++) {
                double p = most(((double)j - (odd ? 0.5 : 0.)) / (double)deep, 0.), q = least(((double)j + (odd ? 0.5 : 1.)) / (double)deep, 1.);
                mason_block(w, 0, d3(a, j ? y0 + (y1 - y0) * p + joint : y0, t.z0 + joint), d3(b, j + 1 < deep + odd ? y0 + (y1 - y0) * q - joint : y1, t.z1 - joint), &own_, (Map){under, &own});
            }
        }
    }
    // What goes round its doors and windows.
    for (size_t e = 0; e < opens.n; e++) {
        const Open *o = &opens.p[e];
        if (!stands(k, o, ring)) continue;
        double y0 = -ly / 2. - 0.022, y1 = ly / 2. + 0.022;
        if (o->round) {
            double r = o->w / 2.; size_t many = upper_n(many_of(round(PI64 * (r + ring / 2.) / (brick ? 0.085 : 0.27))) | 1, 5);
            Round at = {o->x, spring_of(o), r + ring / 2.}; Cut by = cut_grain(brick ? mason_cut((Text){"brick", 5}, k->age) : stone, 2);
            for (size_t i = 0; i < many; i++) {
                bool key = i == many / 2 && !brick; double a = PI64 * (double)i / (double)many, b = PI64 * (double)(i + 1) / (double)many, more = key ? 0.05 : brick ? 0. : FROM(w->d, 0., 0.02);
                mason_block(w, brick ? 0 : trim, d3(a * at.at + 0.003, y0 - more * 0.4, r), d3(b * at.at - 0.003, y1 + more * 0.4, r + ring + more), &by, (Map){round_, &at});
            }
        } else mason_block(w, trim, d3(o->x - o->w / 2. - ring * 0.8, y0, o->z + o->h), d3(o->x + o->w / 2. + ring * 0.8, y1, least(o->z + o->h + ring, lz)), &stone, FLAT_);
        if (o->z >= 0.02) mason_block(w, trim, d3(o->x - o->w / 2. - 0.09, y0 - 0.04, o->z - 0.10), d3(o->x + o->w / 2. + 0.09, y1 + 0.04, o->z), &stone, FLAT_);
    }
    if (k->age > 0.45 && w->level < 2 && !plaster) fell(w, 0, d2(0., -ly / 2.), d2(lx, ly / 2.), many_of(lx * (k->age - 0.4) * 9.), brick ? d3(0.21, 0.10, 0.065) : d3(0.36, 0.28, 0.2), &c);
}

/// A frame of beams filled with plaster, or boards side by side.
static D3 beneath(const void *of, D3 p) { const Under *u = of; return d3(p.c[0], p.c[1], least(p.c[2], peak(u->k, within(p.c[0], 0., u->lx)))); }
typedef struct { double ux, uz, lx, lz; bool left; } Slope;
static D3 sloped(const void *of, D3 p) { const Slope *s = of; double x = s->ux * p.c[0] - s->uz * p.c[2]; return d3(s->left ? x : s->lx - x, p.c[1], s->lz + s->uz * p.c[0] + s->ux * p.c[2]); }
typedef struct { double ux, uz; D2 p; } Brace;
static D3 braced(const void *of, D3 v) { const Brace *b = of; return d3(b->p.c[0] + b->ux * v.c[0] - b->uz * v.c[2], v.c[1], b->p.c[1] + b->uz * v.c[0] + b->ux * v.c[2]); }
static bool within_one(Opens l, double a, double b, bool door) { for (size_t i = 0; i < l.n; i++) if (door ? l.p[i].z < 0.02 && a < l.p[i].x && b > l.p[i].x : l.p[i].x > a && l.p[i].x < b) return true; return false; }
static void framed(Works *w, const RKit *k, Opens opens) {
    Mem *m = w->m; double lx = k->size.c[0], ly = k->size.c[1], top = k->size.c[2], lz = top - k->gable, old = k->age; Under own = {k, lx};
    if (IS(k->kind, "planks")) {
        size_t n = many_of(most(round(lx / 0.17), 1.)); double t = least(ly * 0.45, 0.03), gap = 0.002 + 0.004 * old; Cut c = cut_knock(cut_grain(BOARD, 2), 0.05 + 0.3 * old), rail = BOARD;
        for (size_t i = 0; i < n; i++) {
            double a = lx * (double)i / (double)n, b = lx * (double)(i + 1) / (double)n, high = most(peak(k, a), peak(k, b));
            D2s runs = D2S(d2(0., high - NEXT(w->d) * 0.03 * (1. + 6. * old)));
            for (size_t j = 0; j < opens.n; j++) { const Open *o = &opens.p[j]; if (a < o->x + o->w / 2. - 0.01 && b > o->x - o->w / 2. + 0.01) runs = wild_split(m, runs, o->z, o->z + o->h, 0.03); }
            if (NEXT(w->d) < old * 0.18) continue;
            for (size_t j = 0; j < runs.n; j++) { double f = FROM(w->d, -0.004, 0.004); mason_block(w, 0, d3(a + gap, -ly / 2. + f, runs.p[j].c[0]), d3(b - gap, -ly / 2. + t + f, runs.p[j].c[1]), &c, (Map){beneath, &own}); }
        }
        // The rails that hold them, broken where a door goes through.
        for (int i = 0; i < 2; i++) {
            double z = lz * (i ? 0.86 : 0.14); D2s runs = D2S(d2(0., lx));
            for (size_t j = 0; j < opens.n; j++) { const Open *o = &opens.p[j]; if (z + 0.05 > o->z && z - 0.05 < o->z + o->h) runs = wild_split(m, runs, o->x - o->w / 2., o->x + o->w / 2., 0.03); }
            for (size_t j = 0; j < runs.n; j++) mason_block(w, 0, d3(runs.p[j].c[0], -ly / 2. + t, z - 0.055), d3(runs.p[j].c[1], ly / 2., z + 0.055), &rail, FLAT_);
        }
        return;
    }
    double b = within(lz * 0.055, 0.10, 0.22), y = ly / 2. - 0.02; Cut beam = CUT(0.008 + 0.01 * old, 0.005, 0., 0, 0.04 + 0.15 * old), up = cut_grain(beam, 2);
    // The fill, behind the faces of the beams.
    D2s foot = D2S(d2(0., 0.)); RD2sList loops = {0}; Opens by = {0};
    PUSH(m, loops, foot);
    for (size_t i = 0; i < opens.n; i++) PUSH(m, by, opens.p[i]);
    by_x(by);
    for (size_t i = 0; i < by.n; i++) {
        Open o = by.p[i];
        o.round = false;
        D2s v = outline(m, &o, 0., 1);
        if (o.z < 0.02) { PUSH(m, foot, d2(v.p[0].c[0], 0.)); PUSH(m, foot, v.p[3]); PUSH(m, foot, v.p[2]); PUSH(m, foot, d2(v.p[1].c[0], 0.)); } else PUSH(m, loops, v);
    }
    PUSH(m, foot, d2(lx, 0.)); PUSH(m, foot, d2(lx, lz));
    if (k->gable > 0.) PUSH(m, foot, d2(lx / 2., top));
    PUSH(m, foot, d2(0., lz));
    loops.p[0] = foot;
    mason_slab(w, 0, loops.p, loops.n, -y, y, FLAT_);
    // Posts: at its ends, beside each opening, and between them no farther apart than a man's reach.
    Reals ends = {0}, posts = {0};
    PUSH(m, ends, b / 2.); PUSH(m, ends, lx - b / 2.);
    for (size_t i = 0; i < opens.n; i++) { const Open *o = &opens.p[i]; PUSH(m, ends, o->x - o->w / 2. - b / 2.); PUSH(m, ends, o->x + o->w / 2. + b / 2.); }
    size_t n = 0;
    for (size_t i = 0; i < ends.n; i++) if (ends.p[i] > 0. && ends.p[i] < lx) ends.p[n++] = ends.p[i];
    ends.n = n;
    wild_sorted(ends);
    for (size_t i = 0; i < ends.n; i++) if (!posts.n || !(fabs(ends.p[i] - LAST(posts)) < b)) PUSH(m, posts, ends.p[i]);
    n = posts.n;
    for (size_t i = 0; i + 1 < n; i++) {
        double p = posts.p[i], q = posts.p[i + 1];
        if (within_one(opens, p, q, false)) continue;
        size_t many = many_of(ceil((q - p) / 1.25));
        for (size_t j = 1; j < many; j++) PUSH(m, posts, p + (q - p) * (double)j / (double)many);
    }
    wild_sorted(posts);
    for (size_t i = 0; i < posts.n; i++) { double x = posts.p[i], j = FROM(w->d, -0.006, 0.006); mason_block(w, 1, d3(x - b / 2., -ly / 2. + j, b * 0.9), d3(x + b / 2., ly / 2. + j, lz - b * 0.9), &up, FLAT_); }
    // Sill and head beams, the sill broken at a doorway.
    D2s runs = D2S(d2(0., lx));
    for (size_t i = 0; i < opens.n; i++) { const Open *o = &opens.p[i]; if (o->z < 0.02) runs = wild_split(m, runs, o->x - o->w / 2., o->x + o->w / 2., 0.05); }
    for (size_t i = 0; i < runs.n; i++) mason_block(w, 1, d3(runs.p[i].c[0], -ly / 2. - 0.008, 0.), d3(runs.p[i].c[1], ly / 2. + 0.008, b), &beam, FLAT_);
    mason_block(w, 1, d3(0., -ly / 2. - 0.008, lz - b), d3(lx, ly / 2. + 0.008, lz), &beam, FLAT_);
    for (size_t i = 0; i < opens.n; i++) for (int e = 0; e < 2; e++) {
        const Open *o = &opens.p[i]; double z = e ? o->z - b / 2. : o->z + o->h + b / 2.;
        if (z > b && z < lz - b) mason_block(w, 1, d3(o->x - o->w / 2., -ly / 2., z - b / 2.), d3(o->x + o->w / 2., ly / 2., z + b / 2.), &beam, FLAT_);
    }
    // Under a roof: two beams up its slope and the posts that carry them.
    if (k->gable > 0.) {
        double l = hypot(lx / 2., k->gable);
        for (int s = 0; s < 2; s++) { Slope at = {lx / 2. / l, k->gable / l, lx, lz, !s}; mason_block(w, 1, d3(0., -ly / 2. - 0.004, -b * 0.85), d3(l, ly / 2. + 0.004, 0.), &beam, (Map){sloped, &at}); }
        for (int i = 1; i < 4; i++) { double x = 0.25 * i; if (k->gable > 0.8 || i == 2) mason_block(w, 1, d3(lx * x - b / 2., -ly / 2., lz), d3(lx * x + b / 2., ly / 2., peak(k, lx * x) - b * 0.7), &up, FLAT_); }
    }
    // Rails half way up, and a brace in every other bay, each leaning the other way.
    for (size_t i = 0; i + 1 < posts.n; i++) {
        double g0 = posts.p[i], g1 = posts.p[i + 1], a = g0 + b / 2., c = g1 - b / 2., mid = lz * 0.5;
        if (c - a < 0.25 || within_one(opens, g0, g1, true) || within_one(opens, g0, g1, false)) continue;
        mason_block(w, 1, d3(a, -ly / 2. + 0.004, mid - b * 0.4), d3(c, ly / 2. - 0.004, mid + b * 0.4), &beam, FLAT_);
        double z0 = b, z1 = mid - b * 0.4; D2 p = d2(i % 2 ? c : a, z0), q = d2(i % 2 ? a : c, z1); double l = hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]), s = b * 0.36;
        // Its ends run in behind the posts.
        Brace at = {(q.c[0] - p.c[0]) / l, (q.c[1] - p.c[1]) / l, p};
        mason_block(w, 1, d3(s * 0.6, -ly / 2. + 0.008, -s), d3(l - s * 0.6, ly / 2. - 0.008, s), &beam, (Map){braced, &at});
    }
}

typedef struct { double at, mid, spring, r, ring, lz, squash; } Arched;
static D3 arched(const void *of, D3 p) { const Arched *a = of; double t = p.c[0] / a->at; return d3(a->mid + p.c[2] * cos(t), p.c[1], a->spring + p.c[2] * sin(t) * (p.c[2] > a->r + a->ring * 0.5 ? (a->lz - a->spring) / (a->r + a->ring) : a->squash)); }
static void arch(Works *w, const RKit *k) {
    double lx = k->size.c[0], ly = k->size.c[1], lz = k->size.c[2], pier = within(lx * 0.16, 0.12, 1.2), r = most(lx / 2. - pier, 0.05), ring = least(pier * 0.85, lz * 0.3), spring = most(lz - r - ring, lz * 0.1); Cut c = mason_cut(ASHLAR, k->age), side = cut_grain(c, 2);
    Arched on = {r + ring / 2., lx / 2., spring, r, ring, lz, within((lz - spring - ring) / r, 0.2, 1.6)}; bool fallen = k->age > 0.75;
    for (int s = 0; s < 2; s++) {
        size_t n = many_of(most(round(spring / 0.34), 1.));
        for (size_t i = 0; i < n; i++) {
            double z0 = spring * (double)i / (double)n, z1 = spring * (double)(i + 1) / (double)n;
            if (fallen && s && i > n / 2) continue;
            // A wider foot, and a band the arch springs from.
            double out = i == 0 ? 0.05 : i + 1 == n ? 0.035 : 0., a = s ? lx - pier : 0., b = s ? lx : pier, j = FROM(w->d, -0.004, 0.004);
            if (i % 2 == 0 && pier > 0.3) {
                double m = a + (b - a) * FROM(w->d, 0.4, 0.6);
                mason_block(w, 0, d3(a - out, -ly / 2. - out + j, z0 + 0.003), d3(m - 0.002, ly / 2. + out + j, z1 - 0.003), &c, FLAT_);
                mason_block(w, 0, d3(m + 0.002, -ly / 2. - out - j, z0 + 0.003), d3(b + out, ly / 2. + out - j, z1 - 0.003), &c, FLAT_);
            } else mason_block(w, 0, d3(a - out, -ly / 2. - out + j, z0 + 0.003), d3(b + out, ly / 2. + out + j, z1 - 0.003), &c, FLAT_);
        }
    }
    size_t n = upper_n(many_of(round(PI64 * (r + ring / 2.) / 0.32)) | 1, 5);
    for (size_t i = 0; i < n; i++) {
        if (fallen && i < n * 2 / 3) continue;
        double more = i == n / 2 ? ring * 0.4 : 0.;
        mason_block(w, 0, d3(PI64 * (double)i / (double)n * on.at + 0.003, -ly / 2. - more * 0.3, r), d3(PI64 * (double)(i + 1) / (double)n * on.at - 0.003, ly / 2. + more * 0.3, r + ring), &side, (Map){arched, &on});
    }
    if (fallen && w->level < 2) fell(w, 0, d2(r, -ly / 2.), d2(lx, ly / 2.), 9, d3(0.42, 0.34, 0.3), &c);
}

static void torus(Mem *m, D2s *v, double r, double z0, double z1) { double h = (z1 - z0) / 2.; for (int i = 0; i <= 8; i++) { double a = -HALF_PI + PI64 * i / 8.; PUSH(m, *v, d2(r - h + h * cos(a), z0 + h + h * sin(a))); } }
typedef struct { size_t flutes, rows; bool twist, last; const double *zs; double r, a, b, s, c; uint32_t seed; D2 winds; } Drum;       // `winds`: where the shaft that winds begins and ends
static double fluted(const void *of, double t, size_t row) {
    const Drum *d = of;
    if (!d->flutes || d->twist || !row || row + 1 == d->rows) return 1.;
    // Hollows that meet in sharp edges.
    double x = rest64(t / TAU64 * (double)d->flutes, 1.) * 2. - 1.;
    return 1. - 0.045 * sqrt(most(1. - x * x, 0.)) * least(20. / (double)d->flutes, 2.);
}
/// Where it broke it is not level. One that winds goes round its own middle like a rope of one strand, and stands straight on its foot and under its head.
static D3 drummed(const void *of, D3 p) {
    const Drum *d = of; double z = p.c[2], a = d->a, b = d->b;
    if (d->twist) {
        double turn = d->r * 2.9, far = d->r * 0.17 * square(sin(HALF_PI * least(least(z - d->winds.c[0], d->winds.c[1] - z) / (turn * 0.45), 1.))), q = TAU64 * (z - d->winds.c[0]) / turn;
        p.c[0] = p.c[0] * 0.84 + far * cos(q);
        p.c[1] = p.c[1] * 0.84 + far * sin(q);
    }
    if (d->last && z > a + (b - a) * 0.5) { double t = (z - a - (b - a) * 0.5) / ((b - a) * 0.5); z = z + t * least(b - a, d->r) * 0.4 * (double)noise_smooth(v3((float)(p.c[0] / d->r * 1.7), (float)(p.c[1] / d->r * 1.7), 0.4f), d->seed ^ 7, (Wrap){0}); }
    return d3(p.c[0] * d->c - p.c[1] * d->s, p.c[0] * d->s + p.c[1] * d->c, z);
}
/// Swelling a little a third of the way up, thinner at its neck.
static double shaft_wide(double shaft, double z0, double z1, double z) { double t = (z - z0) / (z1 - z0); return shaft * (1. - 0.17 * pow(t, 1.6) + 0.02 * sin(PI64 * t)); }
static void column(Works *w, const RKit *k) {
    Mem *m = w->m; double lz = k->size.c[2], r = k->size.c[0] / 2.; Cut c = mason_cut(ASHLAR, k->age);
    // Its parts are shares of how thick it is, as the orders have them.
    double foot = least(r * 0.55, lz * 0.12), head = least(r * 0.75, lz * 0.14), shaft = r * 0.78, z0 = foot, z1 = lz - head, plinth = foot * 0.45; bool broken = k->age > 0.55;
    double top = broken ? z0 + (z1 - z0) * within(1.25 - k->age * 0.9, 0.2, 1.) : z1;
    mason_block(w, 0, d3(-r, -r, 0.), d3(r, r, plinth), &c, FLAT_);
    if (IS(k->kind, "square")) {
        size_t n = many_of(most(round((z1 - z0) / (r * 1.1)), 1.)); const double at[3][3] = {{plinth, foot, 0.90}, {z1, z1 + head * 0.4, 0.86}, {z1 + head * 0.4, lz, 1.}};
        for (int i = 0; i < 3; i++) { double o = at[i][2]; if (at[i][0] < top) mason_block(w, 0, d3(-r * o, -r * o, at[i][0]), d3(r * o, r * o, at[i][1]), &c, FLAT_); }
        for (size_t i = 0; i < n; i++) {
            double a = z0 + (z1 - z0) * (double)i / (double)n, b = z0 + (z1 - z0) * (double)(i + 1) / (double)n;
            if (a > top) break;
            double j = FROM(w->d, -0.004, 0.004);
            mason_block(w, 0, d3(-shaft + j, -shaft - j, a + 0.002), d3(shaft + j, shaft - j, b - 0.002), &c, FLAT_);
        }
        if (broken) fell(w, 0, d2(-r, -r), d2(r, r), 5, d3(shaft * 1.6, shaft * 1.4, r), &c);
        return;
    }
    // Base: a round moulding, a hollow and a smaller one.
    D2s prof = D2S(d2(0., plinth)); double f = foot - plinth; Swell none = {0};
    torus(m, &prof, r * 0.99, plinth, plinth + f * 0.45);
    PUSH(m, prof, d2(r * 0.87, plinth + f * 0.52)); PUSH(m, prof, d2(r * 0.85, plinth + f * 0.62)); PUSH(m, prof, d2(r * 0.88, plinth + f * 0.70));
    torus(m, &prof, r * 0.92, plinth + f * 0.70, foot);
    PUSH(m, prof, d2(0., foot));
    mason_part(w, 0)->soft = false;
    mason_turned(w, 0, prof, 96, none, FLAT_);
    // The shaft, in drums.
    size_t n = many_of(most(round((z1 - z0) / (r * 2.6)), 1.)), flutes = IS(k->kind, "tuscan") ? 0 : k->n > 0 ? k->n : 20;
    for (size_t i = 0; i < n; i++) {
        double a = z0 + (z1 - z0) * (double)i / (double)n + 0.0012, b = least(z0 + (z1 - z0) * (double)(i + 1) / (double)n, top) - 0.0012;
        if (b - a < 0.02) break;
        // Their edges have gone round, more with age: the joint between two drums is seen from afar.
        double e = most(r * (0.012 + 0.030 * k->age), 0.002), zs[31]; int rows = IS(k->kind, "twisted") ? 26 >> lower_n(w->level, 2) : 6; bool last = broken && b >= top - 1e-3; D2s p = D2S(d2(0., a), d2(shaft_wide(shaft, z0, z1, a) - e, a));
        for (int j = 0; j <= rows; j++) { double z = a + e + (b - a - 2. * e) * j / rows; PUSH(m, p, d2(shaft_wide(shaft, z0, z1, z), z)); }
        PUSH(m, p, d2(shaft_wide(shaft, z0, z1, b) - e, b)); PUSH(m, p, d2(0., b));
        for (size_t j = 0; j < p.n; j++) SPOT(zs, j) = p.p[j].c[1];
        double turn = last || k->age > 0.4 ? FROM(w->d, -0.06, 0.06) : 0.;
        Drum d = {flutes, p.n, IS(k->kind, "twisted"), last, zs, r, a, b, sin(turn), cos(turn), (uint32_t)k->seed, d2(z0, z1)};
        mason_turned(w, 0, p, d.twist ? 48 : upper_n(flutes * 6, 48), (Swell){fluted, &d}, (Map){drummed, &d});
    }
    if (broken) { fell(w, 0, d2(-r, -r), d2(r, r), 6, d3(shaft * 1.5, shaft * 1.3, r * 0.9), &c); return; }
    // Head: a cushion and a square slab.
    double neck = shaft_wide(shaft, z0, z1, z1);
    prof = D2S(d2(0., z1), d2(neck, z1), d2(neck * 1.05, z1 + head * 0.06), d2(neck * 1.05, z1 + head * 0.14), d2(neck, z1 + head * 0.18), d2(neck * 1.01, z1 + head * 0.26));
    for (int i = 0; i <= 6; i++) { double t = i / 6.; PUSH(m, prof, d2(neck * 1.01 + (r * 0.97 - neck) * sin(t * HALF_PI), z1 + head * (0.28 + 0.34 * t))); }
    PUSH(m, prof, d2(0., z1 + head * 0.62));
    mason_turned(w, 0, prof, 96, none, FLAT_);
    mason_block(w, 0, d3(-r, -r, z1 + head * 0.62), d3(r, r, lz), &c, FLAT_);
}

typedef struct { double a, at; } Wedge;
static D3 wedge(const void *of, D3 p) { const Wedge *w = of; double t = w->a + p.c[0] / w->at; return d3(p.c[1] * cos(t), p.c[1] * sin(t), p.c[2]); }
static D3 stringer(const void *of, D3 p) { return d3(*(const double *)of + p.c[1], p.c[0], p.c[2]); }
static D3 across(const void *of, D3 p) { (void)of; return d3(p.c[1], p.c[0], p.c[2]); }
static void stairs(Works *w, const RKit *k) {
    Mem *m = w->m; double lx = k->size.c[0], ly = k->size.c[1], lz = k->size.c[2]; size_t n = k->n > 0 ? k->n : many_of(most(round(lz / 0.175), 1.));
    double rise = lz / (double)n, run = ly / (double)n; Cut c = cut_bevel(mason_cut(ASHLAR, k->age), 0.008 + 0.018 * k->age);
    if (IS(k->kind, "spiral")) {
        double r = lx / 2., post = most(r * 0.13, 0.05), per = within(round(TAU64 * r * 0.62 / 0.27), 8., 18.); int rows = w->level == 0 ? 2 : 1; Cut by = CUT(rows > 1 ? 0.003 : c.bevel, 0., 0., c.grain, 0.);
        for (size_t i = 0; i < n; i++) {
            // A wedge: narrow at the post, wide at the rim.
            double wide_ = TAU64 / per * 1.14, half; Wedge at = {TAU64 * (double)i / per, r * 0.75};
            half = wide_ / 2. * at.at;
            for (int q = 0; q < rows; q++) {
                double u = -half + 2. * half * q / rows, v = -half + 2. * half * (q + 1) / rows;
                mason_block(w, 0, d3(u, post * 0.9, rise * (double)(i + 1) - rise * 0.62), d3(v, r, rise * (double)(i + 1)), &by, (Map){wedge, &at});
            }
            mason_turned(w, 0, D2S(d2(0., rise * (double)i), d2(post, rise * (double)i + 0.002), d2(post, rise * (double)(i + 1) - 0.002), d2(0., rise * (double)(i + 1))), 32, (Swell){0}, FLAT_);
        }
    } else if (IS(k->kind, "wood")) {
        double t = least(0.038, rise * 0.4), side = least(0.05, lx * 0.1); Cut by = cut_knock(BOARD, 0.05 + 0.2 * k->age);
        for (size_t i = 0; i < n; i++) {
            double z = rise * (double)(i + 1);
            if (NEXT(w->d) < (k->age - 0.5) * 0.35) continue;
            mason_block(w, 0, d3(side * 0.4, run * (double)i - 0.03, z - t), d3(lx - side * 0.4, run * (double)(i + 1) + 0.01, z), &by, FLAT_);
        }
        // The two boards that carry them, cut level at the foot and upright at the top.
        for (int s = 0; s < 2; s++) {
            double x = s ? lx - side : 0., d = rise * 1.35; D2s v = D2S(d2(-0.0, 0.), d2(run * 1.2, 0.), d2(ly, lz - t - d), d2(ly, lz - t), d2(0., rise - t));
            mason_slab(w, 0, &v, 1, 0., side, (Map){stringer, &x});
        }
    } else {
        for (size_t i = 0; i < n; i++) {
            size_t many = lx > 1.1 ? 1 + (i % 2) + many_of(lx / 1.8) : 1; Reals xs = {0};
            PUSH(m, xs, 0.);
            for (size_t j = 1; j < many; j++) { double by = FROM(w->d, -0.12, 0.12); PUSH(m, xs, lx * ((double)j + by) / (double)many); }
            PUSH(m, xs, lx);
            for (size_t x = 0; x + 1 < xs.n; x++) {
                double j = FROM(w->d, -0.004, 0.004) * (1. + 2. * k->age), a = xs.p[x] < 1e-9 ? 0. : xs.p[x] + 0.0025, b = xs.p[x + 1] > lx - 1e-9 ? lx : xs.p[x + 1] - 0.0025;
                // Its nose stands out over the one below.
                mason_block(w, 0, d3(a, run * (double)i - 0.018 + j, rise * (double)i + 0.001), d3(b, i + 1 == n ? ly : run * (double)(i + 1) + run * 0.35, rise * (double)(i + 1) + j * 0.3), &c, FLAT_);
            }
        }
        // What they lie on.
        if (n > 1) {
            D2s v = D2S(d2(run * 0.5, 0.), d2(ly, 0.), d2(ly, lz - rise * 0.5));
            for (size_t i = n; i-- > 1;) { double y = run * (double)i + run * 0.12; PUSH(m, v, d2(y, rise * (double)i + rise * 0.5)); PUSH(m, v, d2(y, rise * (double)i - rise * 0.5)); }
            v = wild_dedup(v, 1e-9);
            mason_slab(w, 0, &v, 1, 0.012, lx - 0.012, (Map){across, NULL});
        }
    }
}

/// Along x, down the slope, and out of it; mirrored for one side: what is put through it must be turned over.
typedef struct { double s, ct, st, lx, lz; } Side;
static D3 on_side(const Side *s, double x, double d, double up) { return d3(x, s->s * (d * s->ct + up * s->st), s->lz - d * s->st + up * s->ct); }
static D3 sided(const void *of, D3 p) { const Side *s = of; return on_side(s, s->s > 0. ? p.c[0] : s->lx - p.c[0], p.c[1], p.c[2]); }
typedef struct { const Side *on; double m, d0, d1, turn, slip, thick; } Shingle;
static D3 shingled(const void *of, D3 p) {
    const Shingle *s = of; double x = p.c[0] - s->m, d = p.c[1] - s->d0, lift = within((p.c[1] - s->d0) / (s->d1 - s->d0), 0., 1.5) * s->thick * 1.6 + 0.001;
    return sided(s->on, d3(s->m + x - d * s->turn, s->d0 + d + x * s->turn + s->slip, p.c[2] + lift));
}
typedef struct { double s, sum, ct, st, high; } Ridge;
static D3 ridged(const void *of, D3 p) { const Ridge *r = of; double x = r->s > 0. ? p.c[0] : r->sum - p.c[0]; return d3(x, r->s * (p.c[1] * r->ct + p.c[2] * r->st), r->high - p.c[1] * r->st + p.c[2] * r->ct); }
/// A cover over two troughs: half a pipe, a little narrower at its top end.
static void clay(Works *w, const Shingle *own, double wide_, double b, double thick, double lx) {
    Mem *m = w->m; Skin *skin = mason_part(w, 0); int seg = w->level == 0 ? 7 : 4; double hw = wide_ * 0.5, d0 = own->d0, d1 = own->d1;
    skin->soft = true;
    for (int hollow = 0; hollow < 2; hollow++) {
        double cx = hollow ? b : own->m, up = hollow ? 0. : wide_ * 0.02; uint32_t id[4][8];
        for (int r = 0; r < 4; r++) for (int i = 0; i <= seg; i++) {
            double d = r & 1 ? d1 : d0, t = r & 1 ? 1. : 0.86, in = r > 1 ? thick * 0.7 : 0., q = PI64 * i / seg, rr = hw * 0.62 * t - in, z = hollow ? hw * 0.34 - sin(q) * rr * 0.55 : up + hw * 0.30 + sin(q) * rr * 0.75;
            id[r][i] = skin_point(m, skin, small(shingled(own, d3(within(cx - cos(q) * rr, 0., lx), d, most(z, 0.001)))));
        }
        for (int i = 0; i < seg; i++) {
            float v0 = (float)((double)i / seg * wide_ * 1.4), v1 = (float)((double)(i + 1) / seg * wide_ * 1.4), a = (float)(d0 - d0), c = (float)(d1 - d0), e = (float)(d1 + thick - d0);
            const uint32_t q[3][4] = {{id[0][i], id[1][i], id[1][i + 1], id[0][i + 1]}, {id[1][i], id[3][i], id[3][i + 1], id[1][i + 1]}, {id[2][i + 1], id[3][i + 1], id[3][i], id[2][i]}};
            const V2 t[3][4] = {{uv2(a, v0), uv2(c, v0), uv2(c, v1), uv2(a, v1)}, {uv2(c, v0), uv2(e, v0), uv2(e, v1), uv2(c, v1)}, {uv2(a, v1), uv2(c, v1), uv2(c, v0), uv2(a, v0)}};
            for (int f = 0; f < (w->level == 0 ? 3 : 2); f++) {
                if (hollow) skin_quad(m, skin, (uint32_t[]){q[f][0], q[f][3], q[f][2], q[f][1]}, (V2[]){t[f][0], t[f][3], t[f][2], t[f][1]});
                else skin_quad(m, skin, q[f], t[f]);
            }
        }
    }
    skin->soft = false;
    mason_one(w, 0);
}
static void roof(Works *w, const RKit *k) {
    double lx = k->size.c[0], ly = k->size.c[1], lz = k->size.c[2]; bool is_clay = IS(k->kind, "clay"), slate = IS(k->kind, "slate");
    // Its two sides, from the ridge down past the wall.
    double tilt = atan2(lz, ly / 2.), st = sin(tilt), ct = cos(tilt), eave = least(0.28, ly * 0.12), long_ = (ly / 2. + eave) / ct;
    double step = is_clay ? 0.30 : slate ? 0.19 : 0.17, wide_ = is_clay ? 0.21 : slate ? 0.24 : 0.15, thick = is_clay ? 0.016 : slate ? 0.009 : 0.014, big = sqrt(most((lx * long_) / 40., 1.));
    step *= big; wide_ *= big;
    size_t rows = many_of(most(round(long_ / step), 1.)), cols = many_of(most(round(lx / wide_), 1.));
    step = long_ / (double)rows; wide_ = lx / (double)cols;
    const double deck = 0.03; Cut grain = BOARD, rafter = cut_grain(BOARD, 1), flat = cut_bevel(BOARD, 0.), tile = CUT(slate ? 0.003 : 0.004, 0.002, 0., slate ? 0 : 1, 0.06 + 0.3 * k->age);
    for (int s = 0; s < 2; s++) {
        Side on = {s ? 1. : -1., ct, st, lx, lz}; Map map = {sided, &on};
        mason_block(w, 1, d3(0., 0., -deck), d3(lx, long_, 0.), &grain, map);
        if (w->level < 2) {
            size_t n = many_of(most(round(lx / 0.7), 1.));
            for (size_t i = 0; i <= n; i++) { double x = (lx - 0.07) * (double)i / (double)n; mason_block(w, 1, d3(x, 0.02, -deck - 0.12), d3(x + 0.07, long_ - 0.03, -deck), &rafter, map); }
        }
        if (w->level >= 2) { mason_block(w, 0, d3(0., 0., 0.), d3(lx, long_, thick * 2.), &flat, map); continue; }
        for (size_t r = 0; r < rows; r++) {
            // From the eave up, each row over the one below it.
            double d1 = long_ - step * (double)r, d0 = most(d1 - step * 1.55, 0.); bool half = r % 2 == 1 && !is_clay;
            for (size_t c = 0; c < cols + half; c++) {
                double a = half ? most(wide_ * ((double)c - 0.5), 0.) : wide_ * (double)c, b = half ? least(wide_ * ((double)c + 0.5), lx) : wide_ * (double)(c + 1);
                if (b - a < 0.02 || NEXT(w->d) < most(k->age - 0.25, 0.) * 0.22) continue;
                double slip = NEXT(w->d) < k->age * 0.12 ? FROM(w->d, 0.02, step * 0.4) : FROM(w->d, -0.006, 0.006), turn = FROM(w->d, -0.012, 0.012) * (1. + 5. * k->age);
                Shingle own = {&on, (a + b) / 2., d0, d1, turn, slip, thick};
                if (is_clay) { clay(w, &own, wide_, b, thick, lx); continue; }
                double foot = d1 + FROM(w->d, -0.008, 0.008);
                mason_block(w, 0, d3(a + (a < 1e-9 ? 0. : 0.0025), d0, 0.), d3(b - (b > lx - 1e-9 ? 0. : 0.0025), foot, thick), &tile, (Map){shingled, &own});
            }
        }
    }
    // Over the ridge.
    size_t n = many_of(most(round(lx / 0.38), 1.)); Cut cap = CUT(0.005, 0.002, BOARD.bulge, BOARD.grain, BOARD.knock);
    for (size_t i = 0; i < n; i++) for (int s = 0; s < 2; s++) {
        double a = lx * (double)i / (double)n, b = lx * (double)(i + 1) / (double)n;
        if (NEXT(w->d) < most(k->age - 0.4, 0.) * 0.4) continue;
        Ridge at = {s ? 1. : -1., a + b, ct, st, lz + 0.022 + thick};
        mason_block(w, IS(k->kind, "shingle") ? 1 : 0, d3(a + 0.002, -0.004, 0.), d3(b - 0.002, 0.13, 0.018), &cap, (Map){ridged, &at});
    }
}

typedef struct { double m[2], turn, lx, ly; } Cobble;
static D3 cobbled(const void *of, D3 p) { const Cobble *c = of; double x = p.c[0] - c->m[0], y = p.c[1] - c->m[1]; return d3(within(c->m[0] + x - y * c->turn, 0., c->lx), within(c->m[1] + y + x * c->turn, 0., c->ly), p.c[2]); }
typedef struct { double t, m, tip; } Tipped;
static D3 tipped(const void *of, D3 p) { const Tipped *t = of; return d3(p.c[0], p.c[1], p.c[2] > t->t * 0.5 ? p.c[2] + (p.c[0] - t->m) * t->tip : p.c[2]); }
static void floor_(Works *w, const RKit *k) {
    double lx = k->size.c[0], ly = k->size.c[1], t = k->size.c[2]; Cut bed = {0};
    if (IS(k->kind, "planks")) {
        size_t n = many_of(most(round(ly / 0.16), 1.)); Cut c = CUT(0.004 + 0.004 * k->age, 0.001, BOARD.bulge, BOARD.grain, BOARD.knock);
        for (size_t i = 0; i < n; i++) {
            double a = ly * (double)i / (double)n, b = ly * (double)(i + 1) / (double)n, x = 0.; bool first = true;
            while (x < lx - 1e-6) {
                double l = first ? FROM(w->d, 0.5, 2.2) : FROM(w->d, 1.4, 2.8), e = lx - x - l < 0.4 ? lx : x + l, z = FROM(w->d, -0.0015, 0.0015) * (1. + 4. * k->age);
                first = false;
                if (NEXT(w->d) >= (k->age - 0.4) * 0.3) mason_block(w, 0, d3(x + (x < 1e-9 ? 0. : 0.0012), a + 0.002, 0.), d3(e - (e > lx - 1e-9 ? 0. : 0.0012), b - 0.002, t + z), &c, FLAT_);
                x = e;
            }
        }
    } else if (IS(k->kind, "cobble")) {
        double s = 0.13 * sqrt(most((lx * ly) / 9., 1.)); size_t nx = many_of(most(round(lx / s), 1.)), ny = many_of(most(round(ly / (s * 0.9)), 1.)); double sx = lx / (double)nx, sy = ly / (double)ny; Cut c = CUT(0.022 * (s / 0.13), 0.008, 0.012, 0, 0.05);
        mason_block(w, 1, d3(0., 0., 0.), d3(lx, ly, t * 0.72), &bed, FLAT_);
        if (w->level >= 2) return;
        for (size_t j = 0; j < ny; j++) {
            bool half = j % 2 == 1;
            for (size_t i = 0; i < nx + half; i++) {
                double a = half ? most(sx * ((double)i - 0.5), 0.) : sx * (double)i, b = half ? least(sx * ((double)i + 0.5), lx) : sx * (double)(i + 1), y0 = sy * (double)j, y1 = sy * (double)(j + 1), g = 0.005, z = t - NEXT(w->d) * 0.012 * (1. + k->age);
                Cobble at = {{(a + b) / 2., (y0 + y1) / 2.}, FROM(w->d, -0.10, 0.10), lx, ly};
                mason_block(w, 0, d3(a + g, y0 + g, t * 0.4), d3(b - g, y1 - g, z), &c, (Map){cobbled, &at});
            }
        }
    } else {
        Cut c = CUT(0.007 + 0.010 * k->age, 0.004 + 0.008 * k->age, 0.002, 0, 0.05 + 0.3 * k->age);
        mason_block(w, 1, d3(0., 0., 0.), d3(lx, ly, t * 0.8), &bed, FLAT_);
        if (w->level >= 2) return;
        Courses all = courses(w, ASHLAR, d3(lx / 1.5, 1., ly / 1.5));
        for (size_t i = 0; i < all.n; i++) for (size_t j = 0; j < all.p[i].row.n; j++) {
            double x0 = all.p[i].row.p[j].c[0] * 1.5, x1 = all.p[i].row.p[j].c[1] * 1.5, y0 = all.p[i].z0 * 1.5, y1 = all.p[i].z1 * 1.5, g = 0.004;
            double tip = FROM(w->d, -0.004, 0.004) * (1. + 3. * k->age), z = t - NEXT(w->d) * 0.004 * (1. + 4. * k->age);
            Tipped at = {t, (x0 + x1) / 2., tip};
            mason_block(w, 0, d3(x0 + (x0 < 1e-9 ? 0. : g), y0 + (y0 < 1e-9 ? 0. : g), t * 0.3), d3(x1 - (x1 > lx - 1e-9 ? 0. : g), y1 - (y1 > ly - 1e-9 ? 0. : g), z), &c, (Map){tipped, &at});
        }
    }
}

typedef struct { double a, x, sunk; } Leaning;
static D3 leaning(const void *of, D3 p) { const Leaning *l = of; double y = p.c[1] - l->sunk; return d3(p.c[0] + p.c[2] * l->a + l->x, y + p.c[2] * l->a * 0.6, p.c[2]); }
static double lean_of(Works *w, const RKit *k) { return FROM(w->d, -0.05, 0.05) * k->age * 2.5; }
static D3 carted_x(const void *of, D3 p) { return d3(p.c[0] + *(const double *)of, p.c[1], p.c[2]); }
typedef struct { double x0, l, side, post, z, dz, wild; } Rail;
static D3 railed(const void *of, D3 p) { const Rail *r = of; double u = p.c[0] / r->l; return d3(r->x0 + p.c[0], p.c[1] + r->side * r->post * 0.55, r->z + r->dz * u + p.c[2] + 0.012 * sin(u * 5. + r->wild)); }
static bool at_post(double lx, size_t bays, double x, double near) { for (size_t b = 0; b <= bays; b++) if (fabs(lx * (double)b / (double)bays - x) < near) return true; return false; }
static void fence(Works *w, const RKit *k) {
    Mem *m = w->m; double lx = k->size.c[0], ly = k->size.c[1], lz = k->size.c[2]; size_t bays = many_of(most(round(lx / 2.2), 1.)); Cut old = cut_knock(BOARD, 0.05 + 0.3 * k->age);
    if (IS(k->kind, "iron")) {
        double bar = within(ly * 0.35, 0.008, 0.03), h = lz * 1.02; Cut own = CUT(bar * 0.12, 0., 0., 2, 0.), rail = cut_grain(own, 0);
        for (size_t i = 0; i <= bays; i++) {
            if (i == bays && !k->end) continue;
            double x = lx * (double)i / (double)bays;
            mason_block(w, 0, d3(x - ly / 2., -ly / 2., 0.), d3(x + ly / 2., ly / 2., h), &own, FLAT_);
            mason_turned(w, 0, D2S(d2(0., h), d2(ly * 0.62, h + 0.002), d2(ly * 0.62, h + ly * 0.2), d2(ly * 0.3, h + ly * 0.3), d2(ly * 0.52, h + ly * 0.75), d2(ly * 0.30, h + ly * 1.15), d2(0., h + ly * 1.3)), 20, (Swell){0}, (Map){carted_x, &x});
        }
        size_t n = many_of(most(round(lx / 0.125), 2.));
        for (int i = 0; i < 2; i++) { double z = lz * (i ? 0.80 : 0.12); mason_block(w, 0, d3(0., -bar * 0.9, z - bar * 0.6), d3(lx, bar * 0.9, z + bar * 0.6), &rail, FLAT_); }
        for (size_t i = 1; i < n; i++) {
            double x = lx * (double)i / (double)n, r = bar * 0.5;
            if (at_post(lx, bays, x, ly * 0.8) || NEXT(w->d) < (k->age - 0.4) * 0.25) continue;
            Leaning at = {lean_of(w, k), x, 0.}; double top = lz * FROM(w->d, 0.985, 1.);
            mason_turned(w, 0, D2S(d2(0., lz * 0.05), d2(r, lz * 0.05), d2(r, top - bar * 4.5), d2(r * 1.9, top - bar * 4.4), d2(r * 1.9, top - bar * 3.9), d2(r, top - bar * 3.8), d2(r * 2.3, top - bar * 2.5), d2(0., top)), 10, (Swell){0}, (Map){leaning, &at});
        }
        return;
    }
    double post = within(ly * 0.8, 0.04, 0.2); bool picket = IS(k->kind, "picket"); Cut foot = CUT(0.012, 0.004, old.bulge, 2, old.knock);
    for (size_t i = 0; i <= bays; i++) {
        if (i == bays && !k->end) continue;
        Leaning at = {lean_of(w, k), lx * (double)i / (double)bays, 0.}; double top = lz * (picket ? 1.06 : 1.);
        mason_block(w, 0, d3(-post / 2., -post / 2., 0.), d3(post / 2., post / 2., top), &foot, (Map){leaning, &at});
        if (picket) mason_block(w, 0, d3(-post * 0.62, -post * 0.62, top), d3(post * 0.62, post * 0.62, top + 0.025), &old, (Map){leaning, &at});
    }
    if (IS(k->kind, "rail")) {
        // Split rails, no two of a thickness, run past each post.
        size_t rails = k->n > 0 ? k->n : 3; int many = w->level == 0 ? 4 : 1; Cut c = CUT(0.014, 0.004, 0., 0, 0.);
        for (size_t b = 0; b < bays; b++) for (size_t r = 0; r < rails; r++) {
            if (NEXT(w->d) < (k->age - 0.4) * 0.4) continue;
            double x0 = lx * (double)b / (double)bays, x1 = lx * (double)(b + 1) / (double)bays, z = lz * (0.28 + 0.62 * (double)r / (double)upper_n(rails - 1, 1)), dz = FROM(w->d, -0.02, 0.02);
            dz = dz - (NEXT(w->d) < k->age * 0.3 ? z * 0.6 : 0.);
            double t = FROM(w->d, 0.035, 0.05), l = x1 - x0;
            Rail at = {x0, l, (b + r) % 2 == 0 ? -1. : 1., post, z, dz, FROM(w->d, 0., 50.)};
            for (int q = 0; q < many; q++) mason_block(w, 0, d3(l * q / many - (q == 0 ? 0.06 : 0.004), -t * 0.7, -t), d3(l * (q + 1) / many + (q + 1 == many ? 0.06 : 0.004), t * 0.7, t), &c, (Map){railed, &at});
        }
        return;
    }
    for (int i = 0; i < 2; i++) { double z = lz * (i ? 0.74 : 0.22); mason_block(w, 0, d3(0., -0.005, z - 0.04), d3(lx, 0.03, z + 0.04), &old, FLAT_); }
    size_t n = many_of(most(round(lx / 0.135), 2.)); double wide_ = lx / (double)n;
    for (size_t i = 0; i < n; i++) {
        double x = wide_ * ((double)i + 0.5), hw = wide_ * 0.36, tip = hw * 1.1, low = lz * 0.05;
        if (at_post(lx, bays, x, post * 0.5 + wide_ * 0.2) || NEXT(w->d) < (k->age - 0.3) * 0.35) continue;
        double top = lz * FROM(w->d, 0.985, 1.01);
        // Sawn to a point.
        Leaning at = {lean_of(w, k), x, 0.018}; D2s v = D2S(d2(-hw, low), d2(hw, low), d2(hw, top - tip), d2(0., top), d2(-hw, top - tip));
        mason_slab(w, 0, &v, 1, -0.0095, 0.0095, (Map){leaning, &at});
    }
}

Mesh kit_mesh(Mem *m, const RKit *k, uint8_t part, uint8_t level) {
    Works w = mason_new(m, k->seed, 0x4B17, level, kit_parts(k->what, k->kind));
    if (IS(k->what, "wall")) wall(&w, k);
    else if (IS(k->what, "arch")) arch(&w, k);
    else if (IS(k->what, "column")) column(&w, k);
    else if (IS(k->what, "stairs")) stairs(&w, k);
    else if (IS(k->what, "roof")) roof(&w, k);
    else if (IS(k->what, "floor")) floor_(&w, k);
    else if (IS(k->kind, "chainlink") || IS(k->kind, "barbed")) wire_fence(&w, k);
    else fence(&w, k);
    Mesh out = grime_lay(m, mason_lent(&w, part), k, part, level);
    // Its points lie behind the stones, in their dark; what is seen of it lies between them (model/finish.c).
    const char *mat = kit_mat(k->what, k->kind, part);
    if (mat && !strcmp(mat, "Mortar") && IS(k->what, "wall")) { Floats held = {0}; for (size_t i = 0; i < out.at.n; i++) PUSH(m, held, 1.f); set_f32(m, &out, "mark:held", BY_POINT, held); }
    return out;
}
