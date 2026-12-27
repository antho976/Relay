// A garment that goes in under another: a shirt into its trousers. Drawn in to the waist it has more cloth there than room, and only pressed it
// is crushed. So what is held under the other stays where it was pressed to, and what comes out above it falls once more, for a moment, from
// there: the cloth to spare comes out over the belt in folds, as it does. src/cloth/tuck.rs in C.
#include "cloth/in.h"

/// How far from what holds it a garment is let loose, metres, for how long, in the cloth's seconds, and how much longer the cloth is than it hung.
static const double REACH = 0.26, TIME = 0.7, SPARE = 0.07;

/// Which points are not under anything and less than so far along the cloth from one that is, going up from it: over a belt it is held from
/// below. What comes out under a vest's hem or its armhole hangs from there, as it did before.
static Flags near_of(Mem *m, const ClothPattern *p, V3s at, Flags under) {
    Reals far = {0};
    Flags held = {0}, out = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(m, far, AT(under, i) ? 0. : MOST);
    ZEROED(m, held, at.n);
    // Nor does a sleeve come out of a waistband.
    for (size_t i = 0; i < p->held.n; i++) AT(held, AT(p->held, i)) = 1;
    for (size_t i = 0; i < p->arms.n; i++) AT(held, AT(p->arms, i)) = 1;
    for (int turn = 0; turn < 80; turn++) {
        bool more = false;
        for (size_t t = 0; t < p->tris.n; t++) {
            const Tri v = AT(p->tris, t);
            // As long as it was cut: pressed, it is shorter.
            const Side3 s = cloth_sides(p, t);
            for (int k = 0; k < 3; k++) for (int back = 0; back < 2; back++) {
                const uint32_t a = v.v[back ? (k + 1) % 3 : k], b = v.v[back ? k : (k + 1) % 3];
                const double to = AT(far, a) + s.l[k];
                if (AT(at, b).c[2] > AT(at, a).c[2] - 0.006f && to < AT(far, b) && to < REACH) { AT(far, b) = to; more = true; }
            }
        }
        if (!more) break;
    }
    for (size_t v = 0; v < at.n; v++) PUSH(m, out, AT(far, v) > 0. && AT(far, v) < MOST && !AT(held, v));
    return out;
}
static bool any_of(Flags f) { for (size_t i = 0; i < f.n; i++) if (AT(f, i)) return true; return false; }

static Why loosened(Mem *m, Mem *mem, const ClothFalls *o, const ClothPattern *p, V3s at, Flags under, V3s *out) {
    const RClothFall *f = o->f;
    if (f->cut.is != CUT_WEAR) return NULL;
    const RWear *w = f->cut.wear;
    if (!w->fit || p->at.n != at.n || under.n != at.n || !any_of(under)) return NULL;
    const Flags loose = near_of(m, p, at, under);
    if (!any_of(loose)) return NULL;
    const unsigned threads = o->ask.threads;
    ClothRings rims;
    Mesh worn = cloth_worn_on(m, w, o->body, o->whole, threads), body = cloth_ended(m, &worn, &rims, threads), skin;
    LIST(ClothWall *, Walls);
    Walls list = {0};
    for (size_t i = 0; i < o->n; i++) PUSH(m, list, cloth_wall(m, &o->on[i], threads));
    Why why = cloth_wrapped(m, &body, 0., NULL, NULL, threads, &skin);
    if (why) return why;
    ClothWall *wall = cloth_wall(m, &skin, threads);
    *cloth_wall_ends(wall) = rims;
    PUSH(m, list, wall);
    const ClothWalls walls = {list.p, list.n};
    // Only the cloth there, with the row that holds it.
    Ids to = {0}, from = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(m, to, NOT_ONE);
    ClothPattern few = {.woven = p->woven, .slack = p->slack, .sided = true};
    const double spare = 1. + SPARE * least(w->folds, 1.5) * w->fit->spare;
    for (size_t t = 0; t < p->tris.n; t++) {
        Tri v = AT(p->tris, t);
        if (!AT(loose, v.v[0]) && !AT(loose, v.v[1]) && !AT(loose, v.v[2])) continue;
        for (int k = 0; k < 3; k++) {
            const uint32_t i = v.v[k];
            if (AT(to, i) == NOT_ONE) {
                AT(to, i) = (uint32_t)from.n;
                PUSH(m, from, i);
                PUSH(m, few.at, wide(AT(at, i)));
                if (!AT(loose, i)) PUSH(m, few.held, AT(to, i));
            }
            v.v[k] = AT(to, i);
        }
        PUSH(m, few.tris, v);
        PUSH(m, few.flat, AT(p->flat, t));
        // Pulled out a little over the belt, as one does after tucking it in.
        Side3 s = cloth_sides(p, t);
        for (int k = 0; k < 3; k++) s.l[k] *= spare;
        PUSH(m, few.sides, s);
    }
    ClothSewn b = cloth_body(m, &few, &f->fabric, f->step, 0.);
    ClothRule r = cloth_rules_of(f, walls, threads);
    r.on.apart = least(f->gap * 1.3, f->step * 0.6);
    r.from = 1.;
    r.time = 1. + TIME;
    // Creases it was crushed into go first: a fold comes from the cloth there is, not from how it was pressed.
    cloth_fair(b.at, &few, b.held, 4, NULL);
    cloth_out_of(&b, &r.on, f->gap, f->least);
    (void)cloth_freed(&b, &r.on);
    ClothRings none = {0};
    ClothFell fell;
    if ((why = cloth_falls(m, o, &b, &r, 0, &none, &fell))) return why;
    Apart *own = apart_new(m, b.at.n, b.tris, b.seams, r.on.apart, b.step, threads);
    cloth_fair(b.at, &few, b.held, FAIR, own);
    const D3s was = COPY_OF(m, b.at);
    cloth_out_of(&b, &r.on, f->gap - 0.0005, f->least - 0.0003);
    cloth_gone(b.at, was, own, 40);
    *out = COPY_OF(mem, at);
    for (size_t i = 0; i < from.n; i++) AT(*out, AT(from, i)) = thin3(AT(b.at, i));
    return NULL;
}
Why cloth_loosened(Mem *mem, const ClothFalls *o, const ClothPattern *fell, V3s at, Flags under, V3s *out) {
    Mem own;
    mem_open(&own);
    *out = (V3s){0};
    Why why = loosened(&own, mem, o, fell, at, under, out);
    if (why) why = cloth_why(mem, "%s", why);
    mem_close(&own);
    return why;
}
