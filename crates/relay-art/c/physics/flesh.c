// src/physics/flesh.rs in C: which bones of a figure carry weight, how each is shaped, what it weighs and how far it bends.
#include "base/sort.h"
#include "physics/physics.h"

typedef enum { PELVIS, SPINE, NECK, HEAD, UPPERARM, LOWERARM, HAND, THIGH, CALF, FOOT, NO_GROUP } Group;
static const char *const GROUPS[] = {"pelvis", "spine", "neck", "head", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot"};
/// A share of a body's weight by what it is of.
static const double SHARES[] = {14., 32., 1.8, 6.4, 2.7, 1.6, 0.6, 11., 4.6, 1.4, 1.};
static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static Group group(const char *p) {
    if (strstr(p, "twist") || strstr(p, "correct") || strstr(p, "ik")) return NO_GROUP;
    for (Group g = PELVIS; g < NO_GROUP; g++) { size_t n = strlen(GROUPS[g]); if (begins(p, GROUPS[g]) && (!p[n] || p[n] == '_')) return g; }
    return NO_GROUP;
}
double phys_round(double x, double by) { double y = round(x * by) / by; return y == 0. ? 0. : y; }

/// Points spread evenly over all ways there are.
static D3 way(size_t i, size_t n) {
    double z = 1. - (double)(2 * i + 1) / (double)n, r = sqrt(1. - z * z), a = (double)i * 2.399963229728653;
    return d3(r * cos(a), r * sin(a), z);
}
static uint32_t root(Ids *of, uint32_t v) { while (AT(*of, v) != v) { of->p[v] = AT(*of, of->p[v]); v = of->p[v]; } return v; }
/// Of each triangle, how many hang together with it.
static Ids pieces(Mem *m, const Mesh *mesh, Tris t) {
    Ids of = {0}, many = {0}, on = {0};
    SIZED(m, of, mesh->at.n); SIZED(m, many, mesh->at.n); SIZED(m, on, t.n); FILL(many, 0);
    for (size_t i = 0; i < of.n; i++) of.p[i] = (uint32_t)i;
    for (size_t i = 0; i < t.n; i++) { uint32_t a = root(&of, t.p[i].v[0]); for (int k = 1; k < 3; k++) { uint32_t b = root(&of, t.p[i].v[k]); of.p[b] = a; } }
    for (size_t i = 0; i < t.n; i++) { on.p[i] = root(&of, t.p[i].v[0]); many.p[on.p[i]]++; }
    for (size_t i = 0; i < t.n; i++) on.p[i] = many.p[on.p[i]];
    return on;
}
LIST(D3s, D3Lists);
static const Ids *numbers(const Mesh *mesh, const char *name) { const Layer *l = mesh_layer(mesh, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
DPoses flop_poses(Mem *m, const Joints *j, Pose p) {
    Pose g = {0}; DPoses o = {0};
    rig_globals(m, j, p, &g);
    SIZED(m, o, g.n);
    for (size_t i = 0; i < g.n; i++) o.p[i] = flop_pose(&g.p[i]);
    return o;
}
static void in_order(Mem *m, Reals *far) {
    Keyeds k = {0}, spare = {0}; Reals was = {0};
    SIZED(m, k, far->n); SIZED(m, was, far->n);
    for (size_t i = 0; i < far->n; i++) { k.p[i] = (Keyed){dkey(far->p[i]), (uint32_t)i}; was.p[i] = far->p[i]; }
    sort_keyed(m, &k, &spare, 1);
    for (size_t i = 0; i < far->n; i++) far->p[i] = AT(was, k.p[i].v);
}
/// The cell a number is in, as the Rust casts it.
static int64_t cell_of(double x, double cell) {
    double y = floor(x / cell);
    return y != y ? 0 : y >= 9223372036854775808. ? INT64_MAX : y < -9223372036854775808. ? INT64_MIN : (int64_t)y;
}
typedef struct { int64_t c[3]; D3 p; } Even;
LIST(Even, Evens);
static int by_cell(const Even *a, const Even *b) { for (int k = 0; k < 3; k++) if (a->c[k] != b->c[k]) return a->c[k] < b->c[k] ? -1 : 1; return 0; }
/// One point a cell, the first of those in it.
static D3s evened(Mem *m, D3s p, double cell) {
    Evens all = {0}, spare = {0}; D3s o = {0};
    SIZED(m, all, p.n); SIZED(m, spare, p.n);
    for (size_t i = 0; i < p.n; i++) all.p[i] = (Even){{cell_of(p.p[i].c[0], cell), cell_of(p.p[i].c[1], cell), cell_of(p.p[i].c[2], cell)}, p.p[i]};
    Even *a = all.p, *b = spare.p;
    for (size_t run = 1; run < p.n; run *= 2) {
        for (size_t from = 0; from < p.n; from += run * 2) {
            size_t mid = from + run < p.n ? from + run : p.n, to = mid + run < p.n ? mid + run : p.n, i = from, j = mid;
            for (size_t k = from; k < to; k++) b[k] = i < mid && (j >= to || by_cell(&a[i], &a[j]) <= 0) ? a[i++] : a[j++];
        }
        Even *c = a; a = b; b = c;
    }
    for (size_t i = 0; i < p.n; i++) if (!i || by_cell(&a[i - 1], &a[i])) PUSH(m, o, a[i].p);
    return o;
}

/// A convex piece's volume, middle and inertia about it, as if of density one.
static Heft solid(Mem *m, const Convex *s) {
    if (s->r > 0. && s->p.n <= 2) {
        D3 a = AT(s->p, 0), b = AT(s->p, s->p.n - 1); double l = dlen(dsub(b, a)), r = s->r;
        double c = PI_ * r * r * l, e = 4. / 3. * PI_ * (r * (r * r)), along = c * r * r / 2. + e * 0.4 * r * r;
        double about = c * (r * r / 4. + l * l / 12.) + e * (0.4 * r * r + l * l / 4. + 0.375 * l * r);
        D3 u = l > 1e-9 ? dunit(dsub(b, a)) : DUP(1.); Heft o = {.mass = c + e, .at = dmul(dadd(a, b), 0.5)};
        for (int x = 0; x < 3; x++) for (int y = 0; y < 3; y++) o.inertia.r[x].c[y] = (x == y ? about : 0.) + (along - about) * u.c[x] * u.c[y];
        return o;
    }
    PhTris fans = {0}; double v = 0.; D3 at = D0, o = s->middle; D33 cov = D33_NONE;
    convex_fans(m, s, &fans);
    for (size_t t = 0; t < fans.n; t++) {
        D3 q[3]; for (int k = 0; k < 3; k++) q[k] = dsub(fans.p[t].p[k], o);
        double d = ddot(q[0], dcross(q[1], q[2])); D3 c = dadd(dadd(q[0], q[1]), q[2]);
        v += d / 6.;
        at = dmad(at, c, d / 24.);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) cov.r[i].c[j] += d / 120. * (q[0].c[i] * q[0].c[j] + q[1].c[i] * q[1].c[j] + q[2].c[i] * q[2].c[j] + c.c[i] * c.c[j]);
    }
    if (v < 1e-12) return (Heft){1e-9, o, {{{{1e-12, 0., 0.}}, {{0., 1e-12, 0.}}, {{0., 0., 1e-12}}}}};
    at = dmul(at, 1. / v);
    D33 c; Heft h = {.mass = v, .at = dadd(at, o)};
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) c.r[i].c[j] = cov.r[i].c[j] - v * at.c[i] * at.c[j];
    double tr = c.r[0].c[0] + c.r[1].c[1] + c.r[2].c[2];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) h.inertia.r[i].c[j] = i == j ? tr - c.r[i].c[j] : -c.r[i].c[j];
    return h;
}
/// The turn whose X, Y and Z are these.
static Dq frame(D3 x, D3 z) {
    z = dunit(z);
    x = dunit(dmad(x, z, -ddot(x, z)));
    D33 r = {{x, dcross(z, x), z}}, t = d33_flip(&r);
    return dq_of(&t);
}
/// Of the limbs on `i` the end that is farthest; the last of as far ones.
static bool next_of(const Limbs *all, size_t i, size_t from, const DPoses *rest, D3 at, D3 *out) {
    bool is = false; int64_t best = 0;
    for (size_t k = from; k < all->n; k++) {
        if (all->p[k].parent != i) continue;
        D3 x = AT(*rest, all->p[k].bone).x; int64_t d = drank(dlen(dsub(x, at)));
        if (!is || d >= best) { is = true; best = d; *out = x; }
    }
    return is;
}
/// A joint's own axes in its bone's space and how far it goes about each. Of a person: X is what it bends about, forward or as a knee and an
/// elbow do; Y to its side; Z along it, its twist.
static void limits(Limbs *all, size_t i, const DPoses *rest, bool human) {
    Limb *l = &all->p[i]; DPose at = AT(*rest, l->bone); D3 end;
    if (!next_of(all, i, 0, rest, at.x, &end)) end = dpose_point(&at, l->shape.middle);
    D3 d = dsub(end, at.x), along = dlen(d) > 1e-4 ? dunit(d) : DUP(1.), up_ = DUP(1.), x, z = along;
    // How far up from level it points at rest: an arm goes from hanging to nearly upright.
    double up = in_degrees(asin(within(along.c[2], -1., 1.)));
    Group kind = human ? group(l->plain) : NO_GROUP;
    // Bodies face -Y: a turn about +X takes a head forward and a shin back.
    size_t len_ = strlen(l->plain); bool left = len_ > 1 && !strcmp(l->plain + len_ - 2, "_l"), many = false;
    size_t spines = 0;
    for (size_t k = 0; k < all->n; k++) spines += group(all->p[k].plain) == SPINE;
    double spine = (double)(spines ? spines : 1);
    D3 over = dcross(along, d3(0., -1., 0.)), right = d3(1., 0., 0.);
#define A(lo, hi) {{lo, hi}}
#define SET(...) do { D2 a_[3] = {__VA_ARGS__}; memcpy(l->ang, a_, sizeof a_); } while (0)
#define MIRROR(lo, hi) {{left ? (lo) : -(hi), left ? (hi) : -(lo)}}
    switch (kind) {
        case SPINE: x = right; z = up_; many = true; SET(A(-15., 40.), A(-22., 22.), A(-28., 28.)); break;
        case NECK: x = right; z = up_; SET(A(-25., 25.), A(-20., 20.), A(-30., 30.)); break;
        case HEAD: x = right; z = up_; SET(A(-30., 30.), A(-22., 22.), A(-45., 45.)); break;
        // Out to its side, an arm goes forward about the upright and up and down about the way ahead.
        case UPPERARM: x = over; SET(A(-45., 110.), MIRROR(up - 80., 95. + up), A(-60., 60.)); break;
        case LOWERARM: x = over; SET(A(-3., 145.), A(-3., 3.), A(-70., 70.)); break;
        case HAND: x = over; SET(A(-65., 65.), A(-25., 25.), A(-15., 15.)); break;
        // A turn about -X brings a leg that hangs forward.
        case THIGH: x = d3(-1., 0., 0.); SET(A(-20., 115.), MIRROR(-40., 22.), A(-30., 30.)); break;
        case CALF: x = right; SET(A(-3., 145.), A(-3., 3.), A(-10., 10.)); break;
        case FOOT: x = right; SET(A(-25., 45.), A(-15., 15.), A(-18., 18.)); break;
        case PELVIS: case NO_GROUP: default: x = daside(along); SET(A(-40., 40.), A(-40., 40.), A(-20., 20.)); break;
    }
    for (int k = 0; k < 3; k++) for (int e = 0; e < 2; e++) l->ang[k].c[e] = in_radians(many ? l->ang[k].c[e] / spine * 1.6 : l->ang[k].c[e]);
    if (dlen(dcross(x, z)) < 1e-3) x = daside(z);
    l->frame = dq_mul(dq_inv(at.q), frame(x, z));
}

static size_t find(Words names, const char *name) { for (size_t i = 0; i < names.n; i++) if (!strcmp(names.p[i], name)) return i; return NO_BONE; }
Limbs flop_limbs(Mem *mem, const Figure *f) {
    Limbs out = {0}; Mem own_, *m = &own_; mem_open(m);
    size_t n = f->joints.n; const Mesh *mesh = &f->mesh;
    DPoses rest = flop_poses(m, &f->joints, rig_rest(m, f)); Words names = moved_plains(mem, f); Flags added = rig_added(m, f);
    // The skin each bone has most of, clothes and what swings left out where there is a body under them.
    const Ids *swing = numbers(mesh, "swing"), *worn = numbers(mesh, "worn"); D3Lists skin = {0}; Flags met = {0}, had = {0};
    SIZED(m, skin, n); FILL(skin, (D3s){0}); SIZED(m, had, n);
    for (int bare = 1; bare >= 0; bare--) {
        SIZED(m, met, f->skin.n); FILL(met, 0);
        for (size_t j = 0; j < n; j++) had.p[j] = skin.p[j].n >= 8;
        for (size_t t = 0; t < faces_of(mesh); t++) {
            if ((swing && AT(*swing, t)) || (bare && worn && AT(*worn, t))) continue;
            for (uint32_t c = AT(mesh->from, t); c < AT(mesh->from, t + 1); c++) {
                uint32_t v = AT(mesh->corners, c); size_t j = AT(f->skin, v).c[0].bone;
                if (AT(had, j) || AT(met, v)) continue;
                met.p[v] = 1;
                PUSH(m, AT(skin, j), wide(AT(mesh->at, v)));
            }
        }
    }
    bool human = n > 0;
    static const char *const MAN[] = {"pelvis", "head", "thigh_l", "calf_l", "upperarm_l"};
    for (size_t i = 0; i < 5; i++) human = human && find(names, MAN[i]) != NO_BONE;
    // Which bones are bodies; the rest go with the one above them that is.
    Flags own = {0}; SIZED(m, own, n); FILL(own, 0);
    if (human) {
        size_t spine = 0, nth = 0;
        for (size_t j = 0; j < n; j++) spine += group(names.p[j]) == SPINE;
        for (size_t j = 0; j < n; j++) {
            Group g = group(names.p[j]); bool is = g != NO_GROUP;
            // Three for the back, however many bones it has.
            if (g == SPINE) { is = spine <= 3 || (nth + 1) * 3 / spine > nth * 3 / spine; nth++; }
            else if (is) for (size_t k = 0; k < j && is; k++) is = group(names.p[k]) != g || (g != NECK && strcmp(names.p[k], names.p[j]));
            // A tail bends by itself: gone with the pelvis it would be a box a metre long at a man's back.
            if (!is && begins(names.p[j], "tail_") && names.p[j][5] >= '0' && names.p[j][5] <= '9') is = AT(skin, j).n >= 8;
            own.p[j] = is && !AT(added, j);
        }
    } else {
        Reals size = {0}; double most_ = 0.; Keyeds all = {0}, spare = {0};
        SIZED(m, size, n);
        // A bird's flight feathers have bones to fold by and no weight: they go with the hand and the arm they stand on.
        static const char *const FEATHERS[] = {"primary_", "secondary_", "tertial_", "tail_fan_"};
        for (size_t j = 0; j < n; j++) for (size_t i = 0; i < 4; i++) if (begins(f->joints.p[j].name, FEATHERS[i])) skin.p[j].n = 0;
        for (size_t j = 0; j < n; j++) { D3 lo, hi; convex_bounds(skin.p[j], &lo, &hi); size.p[j] = skin.p[j].n < 8 ? 0. : dlen(dsub(hi, lo)); most_ = most(most_, size.p[j]); }
        for (size_t j = 0; j < n; j++) { own.p[j] = !AT(added, j) && size.p[j] > most_ * 0.12; if (own.p[j]) PUSH(m, all, (Keyed){~dkey(size.p[j]), (uint32_t)j}); }
        // The largest forty.
        sort_keyed(m, &all, &spare, 1);
        for (size_t i = 40; i < all.n; i++) own.p[all.p[i].v] = 0;
    }
    Ats of = {0}; SIZED(m, of, n);
    for (size_t j = 0; j < n; j++) {
        size_t p = f->joints.p[j].parent, up = p == NO_BONE ? NO_BONE : AT(of, p);
        if (!own.p[j]) { of.p[j] = up; if (up != NO_BONE && !AT(added, j)) PUSH(mem, AT(out, up).bones, j); continue; }
        of.p[j] = out.n;
        Limb l = {.bone = j, .plain = names.p[j], .parent = up, .frame = DQ_STILL};
        PUSH(mem, l.bones, j);
        PUSH(mem, out, l);
    }
    // What is above the first body, a clavicle's own skin and such, has gone with none: the first takes it.
    Box3 box; bool any = mesh_box(mesh, &box);
    double tall = most(any ? (double)box.hi.c[2] - (double)box.lo.c[2] : 0., 0.01);
    Reals far = {0}; D3s p = {0};
    for (size_t i = 0; i < out.n; i++) {
        Limb *l = &out.p[i]; DPose at = AT(rest, l->bone), back = dpose_undo(&at); Group kind = human ? group(l->plain) : NO_GROUP;
        // To the next body along it, or as far as its own skin goes.
        D3 next; bool is = next_of(&out, i, i + 1, &rest, at.x, &next);
        p.n = 0;
        for (size_t b = 0; b < l->bones.n; b++) { const D3s *s = &AT(skin, l->bones.p[b]); for (size_t k = 0; k < s->n; k++) PUSH(m, p, s->p[k]); }
        // A neck as thick as it is long is no capsule: one that fits between its ends is so thin that the nape goes into the floor. It is
        // as its skin is, without the shoulders.
        bool thick = false;
        if (kind == NECK && is) {
            D3 d = dsub(next, at.x); D3s mine = {0};
            far.n = 0;
            for (size_t k = 0; k < p.n; k++) {
                double t = ddot(dsub(p.p[k], at.x), d) / most(ddot(d, d), 1e-12);
                if (t >= 0.15 && t < 1.15) { PUSH(m, mine, p.p[k]); PUSH(m, far, dlen(dsub(p.p[k], dmad(at.x, d, t)))); }
            }
            in_order(m, &far);
            thick = mine.n >= 12 && AT(far, far.n * 3 / 5) > dlen(d) * 0.48;
            if (thick) p = mine;
        }
        if (!thick && (kind == UPPERARM || kind == LOWERARM || kind == THIGH || kind == CALF || kind == NECK)) {
            // Its own bone alone: a shoulder's skin is no arm.
            D3 end = is ? next : dadd(at.x, d3(0., 0., -0.1 * tall)), d = dsub(end, at.x);
            far.n = 0;
            for (size_t k = 0; k < p.n; k++) { double t = ddot(dsub(p.p[k], at.x), d) / most(ddot(d, d), 1e-12); if (t >= 0.15 && t < 0.85) PUSH(m, far, dlen(dsub(p.p[k], dmad(at.x, d, t)))); }
            in_order(m, &far);
            double usual = tall * (kind == THIGH ? 0.045 : kind == CALF || kind == NECK ? 0.03 : kind == UPPERARM ? 0.026 : 0.021);
            double r = least(within(far.n ? AT(far, far.n * 3 / 5) : usual, usual * 0.5, usual * 2.2), dlen(d) * 0.48);
            D3 u = dunit(d), a = dmad(at.x, u, r * 0.6), b = dmad(end, u, -r * (kind == CALF ? 0.2 : 0.5));
            l->shape = convex_capsule(mem, dpose_point(&back, a), dpose_point(&back, b), r);
            continue;
        }
        if (p.n < 4) {
            double r = 0.02 * tall; D3 ends[2] = {at.x, is ? next : dadd(at.x, d3(0., 0., r))};
            p.n = 0;
            for (int e = 0; e < 2; e++) for (size_t w = 0; w < 12; w++) PUSH(m, p, dmad(ends[e], way(w, 12), r));
        }
        // What stands far out of it, a feather or a blade, is no part of its shape. Told by where it is, not by how many points are there:
        // a face has more than the back of a head.
        D3s even = evened(m, p, 0.02 * tall), kept = {0}, round_ = {0}; D3 mid = D0;
        for (size_t k = 0; k < even.n; k++) mid = dadd(mid, even.p[k]);
        mid = dmul(mid, 1. / (double)even.n);
        far.n = 0;
        for (size_t k = 0; k < even.n; k++) PUSH(m, far, dlen(dsub(even.p[k], mid)));
        in_order(m, &far);
        double most_ = AT(far, far.n * 9 / 10) * 1.35;
        for (size_t k = 0; k < p.n; k++) if (dlen(dsub(p.p[k], mid)) <= most_) PUSH(m, kept, p.p[k]);
        // Skin at no numbers is near nothing: the Rust stops there.
        if (!kept.n) { l->shape = convex_ball(mem, D0, 0.02 * tall); continue; }
        // The farthest point each of many ways: round enough, and quick.
        for (size_t w = 0; w < 42; w++) {
            D3 u = way(w, 42); size_t best = 0; int64_t d = 0;
            for (size_t k = 0; k < kept.n; k++) { int64_t x = drank(ddot(kept.p[k], u)); if (!k || x >= d) { best = k; d = x; } }
            PUSH(m, round_, dpose_point(&back, AT(kept, best)));
        }
        if (!convex_hull(mem, round_, &l->shape)) l->shape = convex_ball(mem, D0, 0.02 * tall);
    }
    // Weights: a person's by its height and girth, shared as a body's is; any other's by its size.
    Reals mass = {0}; double all = -0.; size_t spines = 0;
    SIZED(m, mass, out.n);
    for (size_t i = 0; i < out.n; i++) { mass.p[i] = most(convex_volume(&out.p[i].shape) * 1000., 1e-4); all += mass.p[i]; spines += group(out.p[i].plain) == SPINE; }
    if (human) {
        Reals part = {0}; double sum = -0., made = all;
        all = within(all * 0.9, 13. * tall * tall, 40. * tall * tall);
        SIZED(m, part, out.n);
        for (size_t i = 0; i < out.n; i++) { Group g = group(out.p[i].plain); part.p[i] = g == NO_GROUP ? 0. : SHARES[g] / (g == SPINE ? (double)spines : 1.); sum += part.p[i]; }
        // Half as a body's usually is, half as this one is made.
        for (size_t i = 0; i < out.n; i++) mass.p[i] = all * (0.6 * part.p[i] / sum + 0.4 * mass.p[i] / made);
    } else {
        // A hull rounds out every hollow of what it is round: all of them together weigh what its skin holds.
        // What is small lies on it and holds nothing: a lock is a sheet, open under it.
        Tris t = thing_tris(m, mesh); Ids many = pieces(m, mesh, t); double holds = -0.;
        for (size_t i = 0; i < t.n; i++) if (many.p[i] >= 64) {
            const uint32_t *v = t.p[i].v;
            holds += ddot(wide(AT(mesh->at, v[0])), dcross(wide(AT(mesh->at, v[1])), wide(AT(mesh->at, v[2])))) / 6.;
        }
        double by = within(most(fabs(holds) - (double)f->fluff, fabs(holds) * 0.4) * 1000. / most(all, 1e-9), 0.2, 1.);
        for (size_t i = 0; i < out.n; i++) mass.p[i] *= by;
    }
    for (size_t i = 0; i < out.n; i++) {
        Limb *l = &out.p[i]; Heft s = solid(m, &l->shape); double w = mass.p[i], k = w / most(s.mass, 1e-12), low = w * square(l->shape.reach * 0.25);
        l->heft = (Heft){w, s.at, {{dmul(s.inertia.r[0], k), dmul(s.inertia.r[1], k), dmul(s.inertia.r[2], k)}}};
        for (int c = 0; c < 3; c++) l->heft.inertia.r[c].c[c] = most(l->heft.inertia.r[c].c[c], low);
    }
    for (size_t i = 0; i < out.n; i++) limits(&out, i, &rest, human);
    mem_close(m);
    return out;
}

bool flop_pass(const Limbs *all, size_t a, size_t b, double deep) {
    size_t p = AT(*all, a).parent;
    return deep > 0.012 || (p == AT(*all, b).parent && p != NO_BONE && begins(AT(*all, p).plain, "spine"));
}
static D3 mm(D3 v) { return d3(phys_round(v.c[0], 1e4), phys_round(v.c[1], 1e4), phys_round(v.c[2], 1e4)); }
bool flop_said(Mem *m, const Figure *f, FleshSaid *out) {
    Limbs all = flop_limbs(m, f);
    if (all.n < 2) return false;
    *out = (FleshSaid){0};
#define NAME(i) f->joints.p[all.p[i].bone].name
    // As the file has them, a hull as its box: a box reaches farther, and what lies in it is another's.
    DPoses rest = flop_poses(m, &f->joints, rig_rest(m, f)); World w = phworld_new(m, 1); Ats one = {0};
    w.has_floor = false;
    for (size_t i = 0; i < all.n; i++) {
        const Convex *s = &all.p[i].shape; size_t cap = 0; Convexes *box = mem_grow(m, NULL, &cap, 1, sizeof *box);
        PUSH(m, *box, s->p.n == 2 ? *s : convex_block(m, s->lo, s->hi));
        phworld_add(&w, phbody_fixed(m, all.p[i].plain, box, AT(rest, all.p[i].bone)));
    }
    SIZED(m, one, 1);
    for (size_t b = 0; b < all.n; b++) for (size_t a = 0; a < b; a++) {
        one.p[0] = a;
        if (all.p[b].parent != a && flop_pass(&all, a, b, phworld_sunk(&w, b, &one))) PUSH(m, out->pass, (Pair2){NAME(a), NAME(b)});
    }
    for (size_t i = 0; i < all.n; i++) {
        const Limb *l = &all.p[i]; const Convex *s = &l->shape; FleshBody b = {.bone = NAME(i), .capsule = s->p.n == 2, .mass_kg = phys_round(l->heft.mass, l->heft.mass < 0.01 ? 1e5 : 100.)};         // a snake's tail weighs grams, and not nothing
        if (b.capsule) { b.a = mm(s->p.p[0]); b.b = mm(s->p.p[1]); b.radius = phys_round(s->r, 1e4); }
        else { b.a = mm(dmul(dadd(s->lo, s->hi), 0.5)); b.b = mm(dmul(dsub(s->hi, s->lo), 0.5)); }
        PUSH(m, out->bodies, b);
        if (l->parent == NO_BONE) continue;
        D2 d[3]; FleshJoint j = {.bone = NAME(i), .on = NAME(l->parent)};
        for (int k = 0; k < 3; k++) for (int e = 0; e < 2; e++) d[k].c[e] = phys_round(in_degrees(l->ang[k].c[e]), 10.);
        for (int k = 0; k < 4; k++) j.frame.c[k] = phys_round(l->frame.c[k], 1e5);
        j.bend = d[0]; j.side = d[1]; j.twist = d[2];
        PUSH(m, out->joints, j);
    }
    return true;
}
