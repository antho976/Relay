// A built asset as a body: its convex pieces, its weight from the stuff it is made of, and where that weight has its middle.
#include "physics/work.h"

#define NO_LOT UINT32_MAX
Tris thing_tris(Mem *m, const Mesh *mesh) {
    Tris o = {0};
    SIZED(m, o, mesh->corners.n / 3);
    copy(o.p, mesh->corners.p, o.n * sizeof *o.p);
    return o;
}
/// A layer of whole numbers, if there is one for each of so many.
static const Ids *numbers(const Mesh *mesh, const char *name, size_t n) {
    const Layer *l = mesh_layer(mesh, name);
    return l && l->data.kind == OF_U32 && l->data.u32.n == n ? &l->data.u32 : NULL;
}
static PhLumps lumps_of(Mem *m, const Mesh *mesh, Tris t) { return convex_lumps(m, t, numbers(mesh, "part", t.n), mesh->at); }
static PhTri tri_at(const Mesh *mesh, Tris t, size_t i) { const uint32_t *v = AT(t, i).v; return (PhTri){{wide(AT(mesh->at, v[0])), wide(AT(mesh->at, v[1])), wide(AT(mesh->at, v[2]))}}; }

static void part_add(Mem *m, PhParts *by, const char *name, double mass) {
    for (size_t i = 0; i < by->n; i++) if (!strcmp(by->p[i].name, name)) { by->p[i].mass += mass; return; }
    PUSH(m, *by, (PhPart){name, mass});
}
/// Heaviest first, by their names where they are as heavy.
static void parts_in_order(PhParts *by) {
    for (size_t i = 1; i < by->n; i++) {
        PhPart x = by->p[i]; size_t j = i;
        for (; j; j--) { const PhPart *y = &by->p[j - 1]; int64_t a = drank(x.mass), b = drank(y->mass); if (!(a > b || (a == b && strcmp(x.name, y->name) < 0))) break; by->p[j] = *y; }
        by->p[j] = x;
    }
}
static void cov_add(D33 *cov, double k, const D3 q[3], D3 s) {
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) cov->r[i].c[j] += k * (q[0].c[i] * q[0].c[j] + q[1].c[i] * q[1].c[j] + q[2].c[i] * q[2].c[j] + s.c[i] * s.c[j]);
}
Heft thing_weigh(Mem *mem, const Mesh *mesh, Words mats, const PhStuff *all, const PhStuff *or, double *volume, PhParts *by) {
    Mem own_, *m = &own_; mem_open(m);
    Tris t = thing_tris(m, mesh); const Ids *slot = numbers(mesh, "mat", t.n); PhLumps lumps = lumps_of(m, mesh, t);
    Heft heft = {0}; PhParts area = {0};
    *volume = 0.; by->n = 0;
    for (size_t l = 0; l + 1 < lumps.from.n; l++) {
        const uint32_t *in = lumps.tri.p + lumps.from.p[l]; size_t n = lumps.from.p[l + 1] - lumps.from.p[l];
        // The stuff most of its skin is of.
        double sum = 0.; D3 side = D0;
        area.n = 0;
        for (size_t i = 0; i < n; i++) {
            PhTri q = tri_at(mesh, t, in[i]); D3 w = dmul(dcross(dsub(q.p[1], q.p[0]), dsub(q.p[2], q.p[0])), 0.5);
            size_t s = slot ? slot->p[in[i]] : SIZE_MAX;
            sum += dlen(w);
            side = dadd(side, w);
            part_add(m, &area, s < mats.n ? mats.p[s] : mats.n ? mats.p[0] : "", dlen(w));
        }
        if (sum <= 0.) continue;
        const char *mat = ""; double most_ = -1.;
        for (size_t i = 0; i < area.n; i++) if (area.p[i].mass > most_) { most_ = area.p[i].mass; mat = area.p[i].name; }
        const PhStuff *told = phys_stuff_of(m, mat), *s = all ? all : told ? told : or ? or : &phys_UNKNOWN;
        D3 o = tri_at(mesh, t, in[0]).p[0], at = D0; double v = 0., mass; D33 cov = D33_NONE;
        for (size_t i = 0; i < n; i++) {
            PhTri q = tri_at(mesh, t, in[i]);
            for (int k = 0; k < 3; k++) q.p[k] = dsub(q.p[k], o);
            double d = ddot(q.p[0], dcross(q.p[1], q.p[2])); D3 c = dadd(dadd(q.p[0], q.p[1]), q.p[2]);
            v += d / 6.;
            at = dmad(at, c, d / 24.);
            cov_add(&cov, d / 120., q.p, c);
        }
        if (dlen(side) < 1e-3 * sum && v > sum * 1e-5) {
            *volume += v;
            mass = v * s->density;
            at = dmul(at, 1. / v);
            for (int k = 0; k < 3; k++) cov.r[k] = dmul(cov.r[k], s->density);
        } else {
            // A sheet, as thick as such sheets are.
            double k = s->density * s->thick;
            at = D0; cov = D33_NONE;
            for (size_t i = 0; i < n; i++) {
                PhTri q = tri_at(mesh, t, in[i]);
                for (int c = 0; c < 3; c++) q.p[c] = dsub(q.p[c], o);
                double a = dlen(dcross(dsub(q.p[1], q.p[0]), dsub(q.p[2], q.p[0]))) / 2.; D3 c = dadd(dadd(q.p[0], q.p[1]), q.p[2]);
                at = dmad(at, c, a / 3.);
                cov_add(&cov, k * a / 12., q.p, c);
            }
            *volume += sum * s->thick;
            mass = sum * k;
            at = dmul(at, 1. / sum);
        }
        if (!(mass > 0. && isfinite(mass))) continue;
        // About its own middle.
        D33 c, inertia;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) c.r[i].c[j] = cov.r[i].c[j] - mass * at.c[i] * at.c[j];
        double tr = c.r[0].c[0] + c.r[1].c[1] + c.r[2].c[2];
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) inertia.r[i].c[j] = i == j ? tr - c.r[i].c[j] : -c.r[i].c[j];
        Heft one = {mass, dadd(at, o), inertia};
        heft = heft_with(&heft, &one);
        part_add(mem, by, !all && !or && !told ? rig_words(mem, "?%s", mat) : s->name, mass);
    }
    parts_in_order(by);
    mem_close(m);
    return heft;
}
/// A thing that is one ball, with nothing on it that stands out by more than a seam: it rolls as a ball does. The hull of its triangles has flat
/// sides, and each it rolled over took some of its speed: a marble let go at 1 m/s lay still after 35 cm.
static bool is_ball(const Mesh *mesh, Tris t, const PhLumps *l, Convex *out, Mem *mem) {
    size_t best = 0; double wide_ = 0.; D3 lo = D0, hi = D0;
    for (size_t i = 0; i + 1 < l->from.n; i++) {
        D3 a = d3(MOST_D, MOST_D, MOST_D), b = d3(-MOST_D, -MOST_D, -MOST_D);
        for (uint32_t k = l->from.p[i]; k < l->from.p[i + 1]; k++) { PhTri q = tri_at(mesh, t, l->tri.p[k]); for (int c = 0; c < 3; c++) { a = dlower(a, q.p[c]); b = dupper(b, q.p[c]); } }
        if (dlen(dsub(b, a)) > wide_) { wide_ = dlen(dsub(b, a)); best = i; lo = a; hi = b; }
    }
    const D3 mid = dmul(dadd(lo, hi), 0.5), size = dsub(hi, lo); const double r = (size.c[0] + size.c[1] + size.c[2]) / 6.;
    for (int k = 0; k < 3; k++) if (!(fabs(size.c[k] / 2. - r) < 0.01 * r)) return false;
    if (!(r > 0.) || !isfinite(r)) return false;
    // The corners of a cube are as far from its middle as a ball's: the middles of the faces are not.
    for (uint32_t k = l->from.p[best]; k < l->from.p[best + 1]; k++) {
        const PhTri q = tri_at(mesh, t, l->tri.p[k]);
        if (!(dlen(dsub(dmul(dadd(dadd(q.p[0], q.p[1]), q.p[2]), 1. / 3.), mid)) > 0.95 * r)) return false;
        for (int c = 0; c < 3; c++) if (!(fabs(dlen(dsub(q.p[c], mid)) - r) < 0.02 * r)) return false;
    }
    for (size_t v = 0; v < mesh->at.n; v++) if (!(dlen(dsub(wide(mesh->at.p[v]), mid)) < 1.04 * r)) return false;
    *out = convex_ball(mem, mid, r);
    return true;
}
static Convexes shapes_of(Mem *mem, const Mesh *mesh, size_t most_, unsigned threads) {
    Mem own_, *m = &own_; mem_open(m);
    Tris t = thing_tris(m, mesh); PhLumps l = lumps_of(m, mesh, t); PhTris all = {0};
    Convex ball; Convexes one = {0};
    if (is_ball(mesh, t, &l, &ball, mem)) { mem_close(m); PUSH(mem, one, ball); return one; }
    SIZED(m, all, l.tri.n);
    for (size_t i = 0; i < all.n; i++) all.p[i] = tri_at(mesh, t, l.tri.p[i]);
    Convexes o = convex_pieces(mem, all, l.from, most_, threads);
    mem_close(m);
    return o;
}
/// Never so light or so thin about any way that it cannot be simulated.
static Heft sound(Heft h, D3 lo, D3 hi) {
    double size = most(dlen(dsub(hi, lo)), 1e-3);
    if (h.mass < 1e-5 || !isfinite(h.mass)) h = (Heft){1e-3, dmul(dadd(lo, hi), 0.5), D33_NONE};
    double least_ = h.mass * square(size * 0.05);
    for (int k = 0; k < 3; k++) h.inertia.r[k].c[k] = most(h.inertia.r[k].c[k], 0.) + least_ * 0.2;
    return h;
}
static void weigh_as(Heft *h, double k) { h->mass *= k; for (int i = 0; i < 3; i++) h->inertia.r[i] = dmul(h->inertia.r[i], k); }
static PhThing *made_of(Mem *m, const char *name, Convexes shapes, Ids piece, Hefts own, Heft heft, double volume, const PhParts *by, const PhMade *made) {
    PhThing *t = FRESH(m, PhThing);
    *t = (PhThing){.name = name, .shapes = shapes, .piece = piece, .volume = volume, .stuff = phys_UNKNOWN};
    if (shapes.n) {
        t->lo = d3(MOST_D, MOST_D, MOST_D); t->hi = d3(-MOST_D, -MOST_D, -MOST_D);
        for (size_t i = 0; i < shapes.n; i++) { t->lo = dlower(t->lo, shapes.p[i].lo); t->hi = dupper(t->hi, shapes.p[i].hi); }
    }
    t->heft = sound(heft, t->lo, t->hi);
    for (size_t i = 0; i < own.n; i++) own.p[i] = sound(own.p[i], t->lo, t->hi);
    if (made->has_mass && made->mass > 0. && isfinite(made->mass)) {
        double k = made->mass / t->heft.mass;
        for (size_t i = 0; i < own.n; i++) weigh_as(&own.p[i], k);
        weigh_as(&t->heft, k);
    }
    t->own = own;
    const PhStuff *s = by->n ? phys_stuff_named(by->p[0].name) : NULL;
    if (s) t->stuff = *s;
    for (size_t i = 0; i < by->n; i++) if (by->p[i].name[0] == '?' && by->p[i].name[1]) PUSH(m, t->unknown, by->p[i].name + 1);
    return t;
}
PhThing *thing_new(Mem *m, const char *name, const Mesh *mesh, Words mats, const PhMade *made, size_t most_, unsigned threads) {
    const PhStuff *all = made->of ? phys_stuff_named(made->of) : NULL; double volume; PhParts by = {0};
    Convexes shapes = shapes_of(m, mesh, most_, threads);
    Heft heft = thing_weigh(m, mesh, mats, all, NULL, &volume, &by);
    return made_of(m, name, shapes, (Ids){0}, (Hefts){0}, heft, volume, &by, made);
}
PhThing *thing_of(Mem *m, const PhAsset *a, const PhMade *made, unsigned threads) { return thing_new(m, a->name, a->mesh, a->mats, made, 32, threads); }

typedef struct { double long_; D3 lo, hi; Ids tri; } Lot;
LIST(Lot, Lots);
/// An asset's own parts, each with its middle at nothing: what is small goes with the larger one it is on, a nail with its plank.
static PhLooks parts_of(Mem *mem, const Mesh *mesh, Words mats) {
    enum { MOST = 160 };
    PhLooks o = {0};
    Mem own_, *m = &own_; mem_open(m);
    Tris t = thing_tris(m, mesh); Lots all = {0}, out = {0}; Keyeds order = {0}, spare = {0};
    if (faces_of(mesh) == t.n) {
        const Layer *part = mesh_layer(mesh, "part");
        PhLumps l = convex_lumps(m, t, part && part->data.kind == OF_U32 ? &part->data.u32 : NULL, mesh->at);
        for (size_t i = 0; i + 1 < l.from.n; i++) {
            Lot a = {.lo = d3(MOST_D, MOST_D, MOST_D), .hi = d3(-MOST_D, -MOST_D, -MOST_D)};
            for (uint32_t k = l.from.p[i]; k < l.from.p[i + 1]; k++) {
                PhTri q = tri_at(mesh, t, l.tri.p[k]);
                for (int c = 0; c < 3; c++) { a.lo = dlower(a.lo, q.p[c]); a.hi = dupper(a.hi, q.p[c]); }
                PUSH(m, a.tri, l.tri.p[k]);
            }
            a.long_ = dlen(dsub(a.hi, a.lo));
            PUSH(m, all, a);
            PUSH(m, order, (Keyed){~dkey(a.long_), (uint32_t)i});
        }
    }
    sort_keyed(m, &order, &spare, 1);         // of as large ones the one that begins first: they are in that order
    double size = order.n ? all.p[order.p[0].v].long_ : 0.;
    for (size_t i = 0; i < order.n; i++) {
        const Lot *l = &all.p[order.p[i].v]; size_t host = SIZE_MAX; int64_t best = 0, small = 0;
        // How far apart the two boxes are, then the smaller host.
        if (l->long_ < size * 0.15 || out.n >= MOST) for (size_t k = 0; k < out.n; k++) {
            const Lot *b = &out.p[k]; double d = -0.;
            for (int c = 0; c < 3; c++) d += most(most(b->lo.c[c] - l->hi.c[c], l->lo.c[c] - b->hi.c[c]), 0.);
            int64_t x = drank(d), y = drank(b->long_);
            if (host == SIZE_MAX || x < best || (x == best && y < small)) { host = k; best = x; small = y; }
        }
        if (host == SIZE_MAX) PUSH(m, out, *l); else for (size_t k = 0; k < l->tri.n; k++) PUSH(m, out.p[host].tri, l->tri.p[k]);
    }
    if (out.n >= 2) for (size_t i = 0; i < out.n; i++) {
        const Lot *l = &out.p[i]; Flags keep = {0};
        SIZED(m, keep, t.n); FILL(keep, 0);
        for (size_t k = 0; k < l->tri.n; k++) keep.p[l->tri.p[k]] = 1;
        Mesh part = mesh_keep(mem, mesh, keep); D3 c = dmul(dadd(l->lo, l->hi), 0.5); DPose by = {dmul(c, -1.), DQ_STILL}; Xf xf = dpose_xf(&by);
        mesh_move(mem, &part, &xf);
        PUSH(mem, o, (PhLook){part, mats, wide(thin(c))});
    }
    mem_close(m);
    return o;
}

typedef struct { Convexes shapes; Heft heft; double volume; PhParts by; } Weighed;
LIST(Weighed, Weigheds);
typedef struct { Mem *m; const PhLooks *looks; const PhStuff *all, *whole_; Weigheds out; } Weighing;
static void weigh_some(void *of, size_t from, size_t to) {
    Weighing *s = of;
    for (size_t i = from; i < to; i++) {
        const PhLook *l = &AT(*s->looks, i); Weighed *w = &s->out.p[i]; DPose by = {l->at, DQ_STILL};
        w->shapes = shapes_of(s->m, &l->mesh, 4, 1);
        for (size_t k = 0; k < w->shapes.n; k++) w->shapes.p[k] = convex_moved(s->m, &w->shapes.p[k], &by);
        w->heft = thing_weigh(s->m, &l->mesh, l->mats, s->all, s->whole_, &w->volume, &w->by);
        w->heft.at = dadd(w->heft.at, l->at);
    }
}
PhThing *thing_broken(Mem *m, const PhAsset *a, const PhMade *made, unsigned threads) {
    const PhStuff *all = made->of ? phys_stuff_named(made->of) : NULL; PhLooks looks = {0};
    if (a->pieces.n) for (size_t i = 0; i < a->pieces.n; i++) { const PhPiece *p = &a->pieces.p[i]; PUSH(m, looks, (PhLook){*p->mesh, p->mats, wide(p->at)}); }
    else looks = parts_of(m, a->mesh, a->mats);
    // The faces of a break are of the stuff that broke.
    double volume; PhParts by = {0};
    thing_weigh(m, a->mesh, a->mats, all, NULL, &volume, &by);
    Weighing s = {.m = m, .looks = &looks, .all = all, .whole_ = by.n ? phys_stuff_named(by.p[0].name) : NULL};
    SIZED(m, s.out, looks.n); FILL(s.out, (Weighed){0});
    share(looks.n, 1, threads, weigh_some, &s);
    Convexes shapes = {0}; Ids piece = {0}; Hefts own = {0}; Heft heft = {0};
    volume = 0.; by.n = 0;
    for (size_t i = 0; i < s.out.n; i++) {
        const Weighed *w = &s.out.p[i];
        for (size_t k = 0; k < w->shapes.n; k++) { PUSH(m, shapes, w->shapes.p[k]); PUSH(m, piece, (uint32_t)i); }
        PUSH(m, own, w->heft);
        volume += w->volume;
        for (size_t k = 0; k < w->by.n; k++) part_add(m, &by, w->by.p[k].name, w->by.p[k].mass);
        heft = heft_with(&heft, &w->heft);
    }
    parts_in_order(&by);
    PhThing *t = made_of(m, a->name, shapes, piece, own, heft, volume, &by, made);
    t->looks = looks;
    return t;
}

PhBody thing_body(Mem *m, const PhThing *t, const char *name, DPose at) {
    PhBody b = phbody_new(m, name, &t->shapes, &t->heft, at);
    b.friction = t->stuff.friction; b.bounce = t->stuff.bounce;
    D3 size = dsub(t->hi, t->lo);
    // Round things of any size are stopped alike.
    b.roll = t->stuff.roll * least(least(least(MOST_D, size.c[0]), size.c[1]), size.c[2]) / 2.;
    return b;
}
static uint32_t root(const Ids *up, uint32_t i) { while (AT(*up, i) != i) i = up->p[i]; return i; }
static void join(Ids *up, uint32_t a, uint32_t b) { a = root(up, a); b = root(up, b); up->p[a > b ? a : b] = a < b ? a : b; }
/// Which pieces touch, how much of them and where.
static PhBonds bonds_of(Mem *mem, const Convexes *shapes, const Ids *piece, const Hefts *own) {
    Mem own_, *m = &own_; mem_open(m);
    PhBonds held = {0}; MeetRoom room = {0}; D33 one = D33_ONE;
    for (size_t i = 0; i < shapes->n; i++) for (size_t j = i + 1; j < shapes->n; j++) {
        const Convex *a = &shapes->p[i], *b = &shapes->p[j]; uint32_t pa = AT(*piece, i), pb = AT(*piece, j); bool off = pa == pb;
        for (int k = 0; k < 3; k++) off = off || a->lo.c[k] > b->hi.c[k] + 0.002 || b->lo.c[k] > a->hi.c[k] + 0.002;
        PhHint hint = {0}; PhMeeting met;
        if (off || !phmeet_pieces(m, &room, a, b, &one, D0, &hint, 0.002, &met)) continue;
        // As wide as the points it is held at spread.
        D3 c = D0; double r = 0.;
        for (size_t k = 0; k < met.count; k++) c = dadd(c, met.p[k].at);
        c = dmul(c, 1. / (double)(met.count ? met.count : 1));
        for (size_t k = 0; k < met.count; k++) r = most(r, dlen(dsub(met.p[k].at, c)));
        double area = most(r * r * 2., square(least(a->reach, b->reach)) * 0.02);
        uint32_t lo = pa < pb ? pa : pb, hi = pa < pb ? pb : pa; size_t at = 0, to = held.n;
        while (at < to) { size_t mid = (at + to) / 2; const PhBond *h = &held.p[mid]; if (h->a < lo || (h->a == lo && h->b < hi)) at = mid + 1; else to = mid; }
        if (at == held.n || held.p[at].a != lo || held.p[at].b != hi) {
            PUSH(mem, held, (PhBond){0});
            memmove(held.p + at + 1, held.p + at, (held.n - 1 - at) * sizeof *held.p);
            held.p[at] = (PhBond){lo, hi, 0., D0};
        }
        held.p[at].area += area;
        held.p[at].at = dmad(held.p[at].at, c, area);
    }
    // One that touches nothing goes with its nearest: whole until it is hit.
    Ids up = {0}; double small = MOST_D; uint32_t n = (uint32_t)own->n;
    SIZED(m, up, n);
    for (uint32_t i = 0; i < n; i++) up.p[i] = i;
    for (size_t i = 0; i < held.n; i++) { PhBond *h = &held.p[i]; h->at = dmul(h->at, 1. / h->area); join(&up, h->a, h->b); small = least(small, h->area); }
    small = least(small, 1e-2);
    for (;;) {
        uint32_t a = NO_LOT, b = 0; int64_t best = 0;
        for (uint32_t i = 0; i < n; i++) {
            if (root(&up, i) == 0) continue;
            for (uint32_t j = 0; j < n; j++) {
                if (root(&up, j) != 0) continue;
                int64_t d = drank(dlen(dsub(own->p[i].at, own->p[j].at)));
                if (a == NO_LOT || d < best) { a = i; b = j; best = d; }
            }
        }
        if (a == NO_LOT) break;
        PUSH(mem, held, (PhBond){a < b ? a : b, a < b ? b : a, small, dmul(dadd(own->p[a].at, own->p[b].at), 0.5)});
        join(&up, a, b);
    }
    mem_close(m);
    return held;
}
PhBody thing_breakable(Mem *m, const PhThing *t, const char *name, DPose at, double breaks) {
    PhBody b = thing_body(m, t, name, at);
    if (t->own.n < 2) return b;
    Bonds *o = FRESH(m, Bonds);
    *o = (Bonds){.piece = t->piece, .breaks = breaks};
    SIZED(m, o->own, t->own.n);
    for (size_t i = 0; i < t->own.n; i++) { o->own.p[i] = t->own.p[i]; o->own.p[i].at = dsub(t->own.p[i].at, t->heft.at); }
    o->held = bonds_of(m, b.shapes, &t->piece, &o->own);
    b.bonds = o;
    return b;
}
const PhThing *thing_kept(Mem *m, PhThings *kept, const PhAsset *a, const PhMade *made, bool broken, unsigned threads) {
    for (size_t i = 0; i < kept->n; i++) {
        const PhKept *k = &kept->p[i];
        if (k->a == a && k->broken == broken && k->made.has_mass == made->has_mass && (!made->has_mass || k->made.mass == made->mass) && !k->made.of == !made->of && (!made->of || !strcmp(k->made.of, made->of))) return k->t;
    }
    const PhThing *t = broken ? thing_broken(m, a, made, threads) : thing_of(m, a, made, threads);
    PUSH(m, *kept, (PhKept){a, *made, broken, t});
    return t;
}
PhTris phys_soup(Mem *m, const Mesh *mesh, const DPose *at) {
    PhTris o = {0}; D33 r = at ? dq_mat(at->q) : D33_ONE;
    SIZED(m, o, mesh->corners.n / 3);
    for (size_t i = 0; i < o.n; i++) for (size_t k = 0; k < 3; k++) {
        D3 p = wide(AT(mesh->at, mesh->corners.p[i * 3 + k]));
        o.p[i].p[k] = at ? dadd(d33_on(&r, p), at->x) : p;
    }
    return o;
}
