// Garments cut from the body they are worn on: src/cloth/wear.rs in C. A shell is laid round the body; cut off at the neck, the cuffs and
// the hem; taken apart along the seams a tailor would put in; each piece laid flat. shell.c has what is done to the shell, flat.c how a piece
// is laid flat.
#include <stdlib.h>
#include "cloth/in.h"

#define KIND(n, ...) {.name = n, .fabric = "cotton", .sleeve = 0.97, .leg = 0.06, .neck = 0.1, .ease = 0.008, .wide = 1.13, .long_ = 1.08, .skirt = -1., .open = -1., .fit = "regular", .room = 0., __VA_ARGS__}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverride-init"
#ifdef __clang__
#pragma clang diagnostic ignored "-Winitializer-overrides"
#endif
const ClothKind cloth_KINDS[16] = {
    KIND("shirt", .low = false),
    KIND("tshirt", .sleeve = 0.33, .neck = 0., .long_ = 1.03),
    KIND("jacket", .fabric = "denim", .sleeve = 0.93, .leg = 0.04, .neck = 0.3, .ease = 0.014, .open = 0.04, .wide = 1.12, .long_ = 1.06, .room = 0.004),
    KIND("coat", .fabric = "wool", .sleeve = 0.93, .leg = 0.62, .neck = 0.3, .ease = 0.016, .open = 0.03, .skirt = 0.12, .long_ = 1.04, .room = 0.005),
    KIND("vest", .fabric = "wool", .sleeve = 0., .leg = 0.02, .neck = 0., .ease = 0.012, .open = 0.03, .wide = 1.05, .long_ = 1., .fit = "slim", .room = 0.004),
    KIND("dress", .sleeve = 0.2, .leg = 0.6, .neck = 0., .skirt = 0.3, .long_ = 1., .fit = "slim"),
    KIND("trousers", .fabric = "denim", .leg = 0.97, .ease = 0.009, .wide = 1.1, .long_ = 1.05, .low = true),
    KIND("shorts", .leg = 0.42, .ease = 0.012, .wide = 1.12, .long_ = 1., .low = true),
    KIND("skirt", .leg = 0.45, .skirt = 0.35, .wide = 1.05, .long_ = 1., .low = true, .fit = NULL),
    KIND("kilt", .fabric = "leather", .leg = 0.42, .ease = 0.012, .skirt = 0.2, .wide = 1.05, .long_ = 1., .low = true, .fit = NULL),
    KIND("cowl", .fabric = "wool", .sleeve = 0.45, .ease = 0.02, .wide = 1.06, .long_ = 1.02, .over = true, .fit = NULL),
    // `skirt` of these two is how much more cloth there is in them than the way round.
    KIND("apron", .fabric = "linen", .leg = 0.42, .ease = 0.001, .wide = 1., .long_ = 1., .skirt = 0.3, .sleeve = 0.2, .fit = NULL),
    KIND("shawl", .fabric = "wool", .leg = 0.5, .ease = 0.003, .wide = 1., .long_ = 1., .skirt = 0.2, .sleeve = 0.9, .fit = NULL),
    KIND("neckcloth", .fabric = "linen", .ease = 0.001, .wide = 1., .long_ = 1., .fit = NULL),
    KIND("neckerchief", .fabric = "cotton", .ease = 0.001, .wide = 1., .long_ = 1., .fit = NULL),
    // From the neck to the wrists and the ankles, in one.
    KIND("suit", .fabric = "jersey", .leg = 0.97, .wide = 1.05, .long_ = 1., .whole = true, .fit = "skin"),
};
#pragma GCC diagnostic pop
/// The edges a garment may have; `front` where it is open.
const char *const cloth_EDGES[5] = {"neck", "waist", "cuff", "hem", "front"};

const ClothKind *cloth_kind(Text name) { for (int i = 0; i < 16; i++) if (recipe_is(name, cloth_KINDS[i].name)) return &cloth_KINDS[i]; return NULL; }

/// How far a full skirt's cone stands out for a start, a share: the rest of its cloth is in folds (`waved`).
static const double CONE = 0.5;
static bool full(const RWear *w) { return w->skirt.is && w->skirt.v >= 0.2 && !w->open.is; }
/// How it leans out where it is cut off, a metre down.
static double lean(const RWear *w) { return full(w) ? w->skirt.v * (CONE + 0.1) : w->skirt.v; }

/// Where a body's own bones say a garment ends, and the seams at its shoulders.
typedef struct { size_t cut; Limb3 limb; bool leg; } LimbAt;
LIST(LimbAt, LimbAts);
typedef struct {
    CutRings cuts;
    double broad;                                     // from shoulder to shoulder, what a neck is measured by
    CutRings shoulders;
    LimbAts limbs;                                    // which cuts go round an arm or a leg, and what they go round; not those said
    Limb3s arms;                                      // along each arm, for its sleeve to be unrolled round
    bool legs;                                        // two legs with a seam between them
    bool skirted; double skirt; D3s round;            // where a skirt starts, and the points it hangs round
    bool hooded; CutRing hood; double more;           // where a hood is sewn on, and how much more room there is in it
} Plan;

static D3 along(const D3 *line, double t, D3 *way) {
    double l[2] = {dlen(dsub(line[1], line[0])), dlen(dsub(line[2], line[1]))}, d = t * (l[0] + l[1]);
    int i = d <= l[0] ? 0 : 1;
    if (i) d -= l[0];
    *way = dunit(dsub(line[i + 1], line[i]));
    return dadd(line[i], dmul(*way, d));
}

typedef struct { Mem *m; const Figure *f; Pose g; Words names; } Bones;
static Bones bones_of(Mem *m, const Figure *f) { return (Bones){m, f, rig_stands(m, f), moved_plains(m, f)}; }
static bool bone(const Bones *b, const char *name, D3 *out) {
    size_t i = moved_find(b->names, name);
    if (i == NO_BONE) return false;
    *out = wide(AT(b->g, i).t);
    return true;
}
static Why need(const Bones *b, const char *kind, const char *name, D3 *out) {
    if (bone(b, name, out)) return NULL;
    const char *has = "";
    for (size_t i = 0; i < b->f->joints.n && i < 40; i++) has = cloth_why(b->m, "%s%s%s", has, i ? ", " : "", AT(b->f->joints, i).name);
    return cloth_why(b->m, "a %s needs the bone %s, and this body has none by that name or a like one; it has %s. Without the kind, cuts=[..] says where it ends", kind, name, has);
}
/// Three bones of one side: a limb's.
static Why limb(const Bones *b, const char *kind, const char *const of[3], char side, Limb3 *out) {
    for (int k = 0; k < 3; k++) { Why why = need(b, kind, cloth_why(b->m, "%s_%c", of[k], side), &out->p[k]); if (why) return why; }
    return NULL;
}
static const char *const ARM[3] = {"upperarm", "lowerarm", "hand"}, *const LEG[3] = {"thigh", "calf", "foot"};

/// The foot of a body's neck and of its head. One made to go under another's head may have no bone for either: then they are where they would
/// be over the middle of its shoulders.
bool cloth_throat(Words names, Pose g, D3 *neck, D3 *head) {
    size_t n = moved_find(names, "neck_01"), h = moved_find(names, "head");
    if (n != NO_BONE) *neck = wide(AT(g, n).t);
    if (h != NO_BONE) *head = wide(AT(g, h).t);
    if (n != NO_BONE && h != NO_BONE) return true;
    size_t a = moved_find(names, "upperarm_l"), b = moved_find(names, "upperarm_r");
    if (a == NO_BONE || b == NO_BONE) return false;
    D3 l = wide(AT(g, a).t), r = wide(AT(g, b).t), mid = dmul(dadd(l, r), 0.5);
    double broad = dlen(dsub(l, r));
    if (n == NO_BONE) *neck = h == NO_BONE ? dadd(mid, d3(0., 0., broad * 0.2)) : dadd(mid, dmul(dsub(*head, mid), 0.4));
    if (h == NO_BONE) *head = dadd(*neck, d3(0., 0., broad * 0.3));
    return true;
}

Flags cloth_arm_bones(Mem *m, const Figure *f, Words names) {
    Flags arm = {0};
    for (size_t j = 0; j < names.n; j++) {
        const char *n = AT(names, j);
        size_t p = AT(f->joints, j).parent;
        PUSH(m, arm, !strncmp(n, "upperarm", 8) || !strncmp(n, "lowerarm", 8) || !strncmp(n, "hand", 4) || (p != NO_BONE && p < j && AT(arm, p)));
    }
    return arm;
}
static float share_of(const Hang *h, Flags of) { float s = -0.f; for (int k = 0; k < HANGS; k++) if (AT(of, h->c[k].bone)) s += h->c[k].by; return s; }
/// The points of a body but its arms.
static D3s but_arms(Mem *m, const Figure *f, Flags arm) {
    D3s o = {0};
    for (size_t v = 0; v < f->mesh.at.n && v < f->skin.n; v++) if (share_of(&AT(f->skin, v), arm) < 0.3f) PUSH(m, o, wide(AT(f->mesh.at, v)));
    return o;
}

/// How far a point is from an arm or a leg, as a share of how long that is.
static double from_limb(const Limb3 *l, D3 p) {
    double off[2];
    for (int i = 0; i < 2; i++) { D3 a = l->p[i], d = dsub(l->p[i + 1], a); off[i] = dlen(dsub(p, dadd(a, dmul(d, within(ddot(dsub(p, a), d) / most(ddot(d, d), 1e-12), 0., 1.))))); }
    return least(off[0], off[1]) / most(dlen(dsub(l->p[1], l->p[0])) + dlen(dsub(l->p[2], l->p[1])), 1e-9);
}
static const D3 NIL = {{0., 0., 0.}};

static Why hooded(Mem *m, const RWear *w, const Bones *b, D3 neck, D3 head, Plan *p) {
    const Figure *f = b->f;
    // Open at the face: round where a plane goes down through the head's front, its top further forward.
    size_t j = moved_find(b->names, "head");
    Flags of = {0}, on = {0};
    ZEROED(m, of, 65536);
    AT(of, j == NO_BONE ? 0 : j & 65535) = 1;
    D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
    for (size_t v = 0; v < f->mesh.at.n && v < f->skin.n; v++) {
        bool is = share_of(&AT(f->skin, v), of) > 0.6f;
        PUSH(m, on, is);
        if (is) { D3 q = wide(AT(f->mesh.at, v)); lo = dleast(lo, q); hi = dmost(hi, q); }
    }
    if (lo.c[0] > hi.c[0]) return "a hood goes over the head, and none of this body hangs on the bone head";
    D3 at = d3(head.c[0], lo.c[1] + (hi.c[1] - lo.c[1]) * 0.22, (lo.c[2] + hi.c[2]) / 2.);
    double more = w->close ? 0. : (hi.c[2] - lo.c[2]) * 0.11, lean = -0.1;
    // Of one whose chest is as far forward as the face it leans back, to come out over the chest.
    for (size_t v = 0; v < on.n; v++) if (!AT(on, v)) {
        D3 q = wide(AT(f->mesh.at, v));
        if (q.c[2] < at.c[2] - 0.05 && q.c[2] > neck.c[2] - 0.35 && fabs(q.c[0] - at.c[0]) < 0.2) lean = most(lean, (at.c[1] - q.c[1] + w->ease + more + 0.015) / (at.c[2] - q.c[2]));
    }
    PUSH(m, p->cuts, (CutRing){"neck", at, dunit(d3(0., -1., least(lean, 1.))), NIL});
    p->hooded = true;
    p->hood = (CutRing){cloth_NECK, neck, dunit(d3(0., -0.35, 1.)), NIL};
    p->more = more;
    return NULL;
}

/// What the bones of a body say of a kind of garment.
static Why by_bones(Mem *m, const RWear *w, const ClothKind *k, const Bones *b, Plan *p) {
    Why why;
    Limb3 legs[2];
    if ((why = limb(b, k->name, LEG, 'l', &legs[0])) || (why = limb(b, k->name, LEG, 'r', &legs[1]))) return why;
    D3 mid = dmul(dadd(legs[0].p[0], legs[1].p[0]), 0.5), down = dmul(d3(0., 0., 1.), -1.), way;
    if (k->low) {
        D3 s, waist = bone(b, "spine_01", &s) ? dadd(s, dmul(dsub(s, mid), 0.3)) : dadd(mid, d3(0., 0., 0.12));
        PUSH(m, p->cuts, (CutRing){"waist", waist, d3(0., -0.06, 1.), NIL});
    } else {
        D3 l, r, neck, head;
        if ((why = need(b, k->name, "upperarm_l", &l)) || (why = need(b, k->name, "upperarm_r", &r))) return why;
        p->broad = dlen(dsub(l, r));
        if (!cloth_throat(b->names, b->g, &neck, &head)) { neck = l; head = r; }
        if (w->hood) {
            D3 any;
            if ((why = need(b, k->name, "head", &any)) || (why = hooded(m, w, b, neck, head, p))) return why;
        } else PUSH(m, p->cuts, (CutRing){cloth_NECK, neck, dsub(head, neck), NIL});
        for (int s = 0; s < 2; s++) {
            Limb3 arm;
            if ((why = limb(b, k->name, ARM, "lr"[s], &arm))) return why;
            CutRing seam = {cloth_SHOULDER, arm.p[0], d3(signum(arm.p[0].c[0] - neck.c[0]), 0., 0.), arm.p[1]};
            // Of arms held out level a cut across the body would leave them whole.
            if (k->over && dunit(dsub(arm.p[1], arm.p[0])).c[2] < -0.3) continue;
            PUSH(m, p->limbs, (LimbAt){p->cuts.n, arm, false});
            if (w->sleeve > 0.02) {
                D3 at = along(arm.p, w->sleeve, &way);
                PUSH(m, p->cuts, (CutRing){"cuff", at, way, NIL});
                PUSH(m, p->shoulders, seam);
                PUSH(m, p->arms, arm);
            } else PUSH(m, p->cuts, seam);
        }
    }
    if (w->skirt.is) {
        double flare = lean(w), top = mid.c[2] + 0.04;
        D3 a = along(legs[0].p, w->leg, &way);
        // It is made standing out as a cone and hangs down from there: as long as its side is, not as high as it stands.
        double z = top - (top - a.c[2]) / sqrt(1. + flare * flare);
        PUSH(m, p->cuts, (CutRing){"hem", d3(mid.c[0], mid.c[1], z), down, NIL});
        // Not the arms: they may hang beside the legs.
        p->round = but_arms(m, b->f, cloth_arm_bones(m, b->f, b->names));
        p->skirted = true;
        p->skirt = top;
    } else if (k->low || k->whole) {
        p->legs = k->low;
        for (int s = 0; s < 2; s++) {
            D3 at = along(legs[s].p, w->leg, &way);
            PUSH(m, p->limbs, (LimbAt){p->cuts.n, legs[s], true});
            PUSH(m, p->cuts, (CutRing){"cuff", at, way, NIL});
        }
    } else if (k->over) {
        Limb3 l, r;
        if ((why = limb(b, k->name, ARM, 'l', &l)) || (why = limb(b, k->name, ARM, 'r', &r))) return why;
        double x = along(l.p, w->sleeve, &way).c[2], y = along(r.p, w->sleeve, &way).c[2], z = least(most(x, y), l.p[0].c[2] - 0.05);
        // From arm to arm it hangs over what is between them, as a skirt does over two legs.
        for (size_t v = 0; v < b->f->mesh.at.n; v++) PUSH(m, p->round, wide(AT(b->f->mesh.at, v)));
        p->skirted = true;
        p->skirt = l.p[0].c[2];
        PUSH(m, p->cuts, (CutRing){"hem", d3(mid.c[0], mid.c[1], z), down, NIL});
    } else {
        D3 a = along(legs[0].p, w->leg, &way);
        PUSH(m, p->cuts, (CutRing){"hem", d3(mid.c[0], mid.c[1], a.c[2]), down, NIL});
    }
    return NULL;
}

static Why plan_of(Mem *m, const RWear *w, const Figure *body, const ClothAsk *ask, Plan *p) {
    *p = (Plan){0};
    Bones b = {0};
    if (body) b = bones_of(m, body);
    const ClothKind *k = cloth_kind(w->kind);
    if (k) {
        if (!body) return cloth_why(m, "a %s finds the arms and legs by bones, and what it is worn on has none: give on= a Figure, or leave the kind out and say where it ends with cuts=[(\"neck\", (x, y, z), (0, 0, 1)), ..]", k->name);
        Why why = by_bones(m, w, k, &b, p);
        if (why) return why;
    }
    size_t found = p->cuts.n;
    Flags said = {0};
    ZEROED(m, said, found);
    for (size_t i = 0; i < w->cuts.n; i++) {
        const RCutOff *c = &AT(w->cuts, i);
        const char *name = NULL;
        for (int e = 0; e < 5 && !name; e++) if (recipe_is(c->name, cloth_EDGES[e])) name = cloth_EDGES[e];
        if (!name) return "a cut has a name no edge has";
        D3 at;
        if (c->at.is == SPOT_AT) at = c->at.at;
        else {
            if (!body) return cloth_why(m, "a cut is at the bone %.*s, but what it is worn on has no bones", (int)c->at.on.n, c->at.on.p);
            V3 q;
            Why why = ask->spot(ask->of, m, body, b.g, c->at.on, &q);
            if (why) return why;
            at = wide(q);
        }
        if (dlen(c->way) < 1e-9) return cloth_why(m, "the %.*s cut needs a way that is past it, not (0, 0, 0)", (int)c->name.n, c->name.p);
        // One said is instead of the one found: there is one neck, waist and hem, and the cuff is that of the arm or leg it is on, however far
        // along. Those found and not said stay.
        size_t instead = NO_BONE;
        double near = 0.;
        for (size_t o = 0; o < found; o++) {
            const char *own = AT(p->cuts, o).name;
            if (named(own, cloth_NECK)) own = "neck"; else if (named(own, cloth_SHOULDER)) own = "cuff";
            if (!named(own, name)) continue;
            double d = 0.;
            bool any = true;
            for (size_t l = 0; l < p->limbs.n; l++) if (AT(p->limbs, l).cut == o) { d = from_limb(&AT(p->limbs, l).limb, at); any = d < 0.3; break; }
            if (any && (instead == NO_BONE || order64(d, near) < 0)) { instead = o; near = d; }
        }
        CutRing ring = {name, at, dunit(c->way), NIL};
        if (instead == NO_BONE) PUSH(m, p->cuts, ring);
        else { AT(p->cuts, instead) = ring; AT(said, instead) = 1; }
    }
    size_t n = 0;
    for (size_t l = 0; l < p->limbs.n; l++) if (!AT(said, AT(p->limbs, l).cut)) { AT(p->limbs, n) = AT(p->limbs, l); n++; }
    p->limbs.n = n;
    return NULL;
}
static const CutRing *cut_named(const Plan *p, const char *name) { for (size_t i = 0; i < p->cuts.n; i++) if (named(AT(p->cuts, i).name, name)) return &AT(p->cuts, i); return NULL; }

bool cloth_hem_of(Mem *m, const RWear *w, const Figure *body, const ClothAsk *ask, double *out) {
    const ClothKind *k = cloth_kind(w->kind);
    if (!w->skirt.is || !k || k->over || recipe_is(w->kind, "apron") || recipe_is(w->kind, "shawl")) return false;
    Plan p;
    if (plan_of(m, w, body, ask, &p) || !p.skirted) return false;
    const CutRing *hem = cut_named(&p, "hem");
    if (!hem) return false;
    double flare = lean(w);
    *out = p.skirt - (p.skirt - hem->at.c[2]) * sqrt(1. + flare * flare);
    return true;
}

// ------------------------------------------------------------------ what it lies on

static uint32_t root(Ids up, uint32_t x) {
    while (AT(up, x) != x) { AT(up, x) = AT(up, AT(up, x)); x = AT(up, x); }
    return x;
}
static int by_key(const void *a, const void *b) { uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return (x > y) - (x < y); }
LIST(uint64_t, Keys);
static Tri corners(const Mesh *m, size_t t) { return (Tri){{AT(m->corners, t * 3), AT(m->corners, t * 3 + 1), AT(m->corners, t * 3 + 2)}}; }
static double area(D3s at, Tri t) { D3 a = AT(at, t.v[0]); return dlen(dcross(dsub(AT(at, t.v[1]), a), dsub(AT(at, t.v[2]), a))) / 2.; }

/// Left open, a body's inside is as much outside as the rest: it is wrapped in and out, and a cut may take the inner layer of one sleeve and the
/// outer of the other.
Mesh cloth_ended(Mem *m, const Mesh *mesh, ClothRings *rims, unsigned threads) {
    *rims = (ClothRings){0};
    Mesh w = mesh_weld(m, mesh, 1e-6f, threads);
    w = mesh_triangulate(m, &w);
    Tris tris = {0};
    size_t n = w.corners.n / 3;
    Book sides = book_of(m, n * 3);
    for (size_t t = 0; t < n; t++) { Tri v = corners(&w, t); PUSH(m, tris, v); for (int k = 0; k < 3; k++) *book_at(&sides, way_key(v.v[k], v.v[(k + 1) % 3])) = 1; }
    // The other way round, as what closes it goes.
    Keys open = {0};
    for (size_t i = 0; i < sides.slot.n; i++) {
        BookSlot s = AT(sides.slot, i);
        uint32_t a = (uint32_t)(s.key >> 32), b = (uint32_t)s.key;
        if (s.used && book_has(&sides, way_key(b, a)) == NOT_ONE) PUSH(m, open, way_key(b, a));
    }
    if (!open.n) return *mesh;
    qsort(open.p, open.n, sizeof *open.p, by_key);
    D3s at = {0};
    for (size_t v = 0; v < w.at.n; v++) PUSH(m, at, wide(AT(w.at, v)));
    // Where each point's open sides start and end in that list, and how much skin there is of the piece it is on.
    Ids from = {0}, to = {0}, up = {0};
    Reals skin = {0};
    ZEROED(m, from, at.n);
    ZEROED(m, to, at.n);
    ZEROED(m, skin, at.n);
    for (size_t i = open.n; i-- > 0;) { uint32_t a = (uint32_t)(AT(open, i) >> 32); if (!AT(to, a)) AT(to, a) = (uint32_t)i + 1; AT(from, a) = (uint32_t)i; }
    for (size_t v = 0; v < at.n; v++) PUSH(m, up, (uint32_t)v);
    for (size_t t = 0; t < n; t++) for (int k = 1; k < 3; k++) { uint32_t a = root(up, AT(tris, t).v[0]), b = root(up, AT(tris, t).v[k]); AT(up, high_of(a, b)) = low_of(a, b); }
    for (size_t t = 0; t < n; t++) AT(skin, root(up, AT(tris, t).v[0])) += area(at, AT(tris, t));
    Box3 box;
    double small = mesh_box(&w, &box) ? 0.02 * dlen(dsub(wide(box.hi), wide(box.lo))) : 0.;
    Bvh tree = {0};
    Ids l = {0};
    for (uint32_t first = 0; first < at.n;) {
        if (AT(from, first) == AT(to, first)) { first++; continue; }
        l.n = 0;
        PUSH(m, l, first);
        for (uint32_t v = first; AT(from, v) < AT(to, v);) {
            v = (uint32_t)AT(open, AT(from, v)++);
            if (v == first) break;
            PUSH(m, l, v);
        }
        // An eye's or a mouth's hole is no end.
        double wide_ = 0.;
        for (size_t i = 0; i < l.n; i++) wide_ = most(wide_, dlen(dsub(AT(at, AT(l, i)), AT(at, first))));
        if (l.n < 3 || wide_ < small) continue;
        V3s round = {0};
        Ids ends = {0}, order = {0};
        for (size_t i = 0; i < l.n; i++) { PUSH(m, round, AT(w.at, AT(l, i))); PUSH(m, order, (uint32_t)i); }
        PUSH(m, ends, 0);
        PUSH(m, ends, (uint32_t)l.n);
        Mesh lid = mesh_of_faces(m, round, ends, order);
        lid = mesh_triangulate(m, &lid);
        // A sheet, a hair card or a cape, has an edge and no end: what would close it is as large as it is.
        double all = 0., across = 0., met = 0.;
        for (size_t i = 0; i < lid.corners.n; i++) AT(lid.corners, i) = AT(l, AT(lid.corners, i));
        for (size_t t = 0; t < lid.corners.n / 3; t++) all += area(at, corners(&lid, t));
        if (all * 4. > AT(skin, root(up, first))) continue;
        // Nor does a sleeve or a trouser leg end where the arm or the leg comes out of it.
        if (!tree.tris.n) tree = bvh_new(m, mesh_tri3s(m, w.at, w.corners), threads);
        for (size_t t = 0; t < lid.corners.n / 3; t++) for (int k = 0; k < 3; k++) {
            uint32_t a = corners(&lid, t).v[k], b = corners(&lid, t).v[(k + 1) % 3];
            if (a >= b || book_has(&sides, way_key(a, b)) != NOT_ONE || book_has(&sides, way_key(b, a)) != NOT_ONE) continue;
            D3 p = AT(at, a), d = dsub(AT(at, b), p);
            Hit hit;
            across += dlen(d);
            if (bvh_between(&tree, narrow(dadd(p, dmul(d, 0.03))), narrow(dadd(p, dmul(d, 0.97))), &hit)) met += dlen(d);
        }
        if (met * 4. > across) continue;
        for (size_t t = 0; t < lid.corners.n / 3; t++) PUSH(m, tris, corners(&lid, t));
        D3s rim = {0};
        for (size_t i = 0; i < l.n; i++) PUSH(m, rim, AT(at, AT(l, i)));
        PUSH(m, *rims, rim);
    }
    return rims->n ? mesh_of_tris(m, w.at, tris) : *mesh;
}

static bool starts_neck(Text t) { return t.n >= 4 && !memcmp(t.p, "neck", 4); }

/// A skirt has nothing of the arms past its sleeves: hands that hang beside the hips would be in the way of it, and it would be drawn tight
/// between them and the legs.
Mesh cloth_worn_on(Mem *m, const RWear *w, const Figure *f, const Mesh *whole_, unsigned threads) {
    const ClothKind *k = w->skirt.is ? cloth_kind(w->kind) : NULL;
    if (!k || !f) return f && (w->fit || starts_neck(w->kind)) ? f->mesh : *whole_;
    Bones b = bones_of(m, f);
    Flags arm = cloth_arm_bones(m, f, b.names);
    D3 end[2], way[2];
    int ends = 0;
    for (int s = 0; s < 2; s++) {
        D3 l[3];
        bool all = true;
        for (int i = 0; i < 3 && all; i++) all = bone(&b, cloth_why(m, "%s_%c", ARM[i], "lr"[s]), &l[i]);
        if (!all) continue;
        D3 at = along(l, k->low ? 0.1 : w->sleeve, &way[ends]);
        end[ends] = dadd(at, dmul(way[ends], 0.05));
        ends++;
    }
    Ids past = {0};
    for (size_t v = 0; v < f->mesh.at.n && v < f->skin.n; v++) {
        D3 p = wide(AT(f->mesh.at, v));
        bool is = false;
        if (share_of(&AT(f->skin, v), arm) > 0.5f && ends) {
            int i = ends == 2 && order64(dlen(dsub(p, end[1])), dlen(dsub(p, end[0]))) < 0;
            is = ddot(dsub(p, end[i]), way[i]) > 0.;
        }
        PUSH(m, past, is);
    }
    // Welded first: only where it is cut is it closed again, not along every seam of its pictures.
    Mesh o = mesh_copy(m, &f->mesh);
    Data mark = {.kind = OF_U32};
    for (size_t c = 0; c < o.corners.n; c++) PUSH(m, mark.u32, AT(past, AT(o.corners, c)));
    mesh_set(m, &o, "past", BY_CORNER, &mark);
    o = mesh_weld(m, &o, 1e-6f, threads);
    o = mesh_triangulate(m, &o);
    const Layer *is = mesh_layer(&o, "past");
    Tris tris = {0}, cut = {0};
    for (size_t t = 0; t < o.corners.n / 3; t++) {
        bool gone = false;
        for (size_t c = 0; c < 3 && is; c++) gone |= AT(is->data.u32, t * 3 + c) == 1;
        if (gone) PUSH(m, cut, corners(&o, t)); else PUSH(m, tris, corners(&o, t));
    }
    Book gone = book_of(m, cut.n * 3), own = book_of(m, tris.n * 3);
    for (size_t t = 0; t < cut.n; t++) for (int c = 0; c < 3; c++) *book_at(&gone, way_key(AT(cut, t).v[c], AT(cut, t).v[(c + 1) % 3])) = 1;
    Keys open = {0};
    for (size_t t = 0; t < tris.n; t++) for (int c = 0; c < 3; c++) {
        uint32_t a_ = AT(tris, t).v[c], b_ = AT(tris, t).v[(c + 1) % 3], *seen = book_at(&own, way_key(a_, b_));
        if (*seen == NOT_ONE && book_has(&gone, way_key(b_, a_)) != NOT_ONE) PUSH(m, open, way_key(a_, b_));
        *seen = 1;
    }
    if (open.n > 1) qsort(open.p, open.n, sizeof *open.p, by_key);
    // Each arm closed by a fan to the middle of its edge.
    Ids up = {0}, which = {0};
    for (size_t v = 0; v < o.at.n; v++) PUSH(m, up, (uint32_t)v);
    for (size_t i = 0; i < open.n; i++) { uint32_t a_ = root(up, (uint32_t)(AT(open, i) >> 32)), b_ = root(up, (uint32_t)AT(open, i)); AT(up, high_of(a_, b_)) = low_of(a_, b_); }
    SIZED(m, which, o.at.n);
    FILL(which, NOT_ONE);
    typedef struct { uint32_t n; D3 sum; } Middle;
    LIST(Middle, Middles);
    Middles mids = {0};
    for (size_t i = 0; i < open.n; i++) {
        uint32_t a_ = (uint32_t)(AT(open, i) >> 32), *x = &AT(which, root(up, a_));
        D3 p = wide(AT(o.at, a_));
        if (*x == NOT_ONE) { *x = (uint32_t)mids.n; PUSH(m, mids, (Middle){1, p}); }
        else { Middle *q = &AT(mids, *x); q->n++; q->sum = dadd(q->sum, p); }
    }
    V3s at = COPY_OF(m, o.at);
    for (size_t i = 0; i < mids.n; i++) PUSH(m, at, narrow(dmul(AT(mids, i).sum, 1. / AT(mids, i).n)));
    for (size_t i = 0; i < open.n; i++) { uint32_t a_ = (uint32_t)(AT(open, i) >> 32); PUSH(m, tris, (Tri){{(uint32_t)AT(open, i), a_, AT(which, root(up, a_)) + (uint32_t)o.at.n}}); }
    return mesh_of_tris(m, at, tris);
}

typedef struct { const ClothWall *wall; const LegsBetween *legs; double off, far, cell, skin; D3s at; } Wrap;
/// How far off a wall is, up to `far`: asked eight steps further, so that what is far from it is not asked for again.
static bool look_far(const ClothWall *w, D3 p, double far, double step, double *d, double *clear) {
    D3 at, way;
    if (*clear > far) return false;
    if (!cloth_wall_look(w, p, (float)(far + 8. * step), d, &at, &way)) { *clear = far + 8. * step; return false; }
    *clear = fabs(*d);
    return *clear <= far;
}
static double wrap_far(void *of, size_t row, D3 p, double *clear) {
    (void)row;
    const Wrap *w = of;
    double d;
    bool any = look_far(w->wall, p, w->far, w->cell, &d, clear);
    // Beside what is taken off between two legs it is flesh all through, or that would open into the hollow of them.
    if (w->legs) { double s = cloth_slot(w->legs, p); if (s > -w->far) return most(any ? d : w->far, s + w->off) - w->off; }
    return (any ? fabs(d) : w->far) - w->off;
}
/// Back to the skin, but not onto it: a thin plate keeps two sides a cloth can tell apart. Nor back into what is kept free between two legs.
static void wrap_back(void *of, size_t from, size_t to) {
    const Wrap *w = of;
    for (size_t i = from; i < to; i++) {
        D3 p = AT(w->at, i), q, way;
        double d;
        if (w->legs && cloth_slot(w->legs, p) > -w->cell * 0.6) continue;
        if (!cloth_wall_look(w->wall, p, (float)w->far * 2.f, &d, &q, &way)) continue;
        q = dadd(q, dmul(dunit(dsub(p, q)), w->skin));
        if (!w->legs || cloth_slot(w->legs, q) <= 0.) AT(w->at, i) = q;
    }
}
Why cloth_wrapped_at(Mem *m, const Mesh *mesh, double over, double skin, const D3 *within_, const LegsBetween *legs, unsigned threads, Mesh *out) {
    static const double CELL = 0.008;
    const ClothWall *wall = cloth_wall(m, mesh, threads);
    Box3 b = cloth_wall_box(wall);
    double off = most(over, CELL * 0.8), far = off + 2.5 * CELL, all = 1.;
    // Something very large is wrapped more coarsely.
    for (int k = 0; k < 3; k++) all *= (double)(b.hi.c[k] - b.lo.c[k]) + 2. * far;
    double cell = most(CELL, cbrt(all) / 210.);
    off = most(off, cell * 0.8);
    far = most(far, cell * 3.3);
    D3 lo = wide(b.lo), hi = wide(b.hi);
    bool cut = false;
    for (int k = 0; k < 3; k++) {
        lo.c[k] = lo.c[k] - far - cell;
        hi.c[k] = hi.c[k] + far + cell;
        if (within_ && within_[0].c[k] > lo.c[k]) { lo.c[k] = within_[0].c[k]; cut = true; }
        if (within_ && within_[1].c[k] < hi.c[k]) { hi.c[k] = within_[1].c[k]; cut = true; }
    }
    Wrap w = {.wall = wall, .legs = legs, .off = off, .far = far, .cell = cell, .skin = skin};
    Quad4s quads = {0};
    Why why = cloth_outer(m, lo, hi, cell, cut, &(OuterAsk){.of = &w, .far = wrap_far}, threads, &w.at, &quads);
    if (why) return why;
    share(w.at.n, 256, threads, wrap_back, &w);
    V3s at = {0};
    Ids from = {0}, round = {0};
    for (size_t i = 0; i < w.at.n; i++) PUSH(m, at, narrow(AT(w.at, i)));
    PUSH(m, from, 0);
    for (size_t i = 0; i < quads.n; i++) { for (int k = 0; k < 4; k++) PUSH(m, round, AT(quads, i).v[k]); PUSH(m, from, (uint32_t)round.n); }
    Mesh o = mesh_of_faces(m, at, from, round);
    *out = mesh_triangulate(m, &o);
    return NULL;
}

Why cloth_wrapped(Mem *m, const Mesh *mesh, double over, const D3 *within_, const LegsBetween *legs, unsigned threads, Mesh *out) { return cloth_wrapped_at(m, mesh, over, 0.0025, within_, legs, threads, out); }

// ------------------------------------------------------------------ the shell and its pieces

/// How a garment is cut, measured on the body it is for. False where it has no kind to go by.
static bool cutting(Mem *m, const RWear *w, const Plan *plan, const Figure *body, const ClothWall *wall, double ease, double step, ClothCutting *out, Limb3s *arms_) {
    const ClothKind *k = cloth_kind(w->kind);
    if (!k || !w->fit || !body) return false;
    Bones b = bones_of(m, body);
    Limb3s arms = {0}, legs = {0};
    for (int leg = 0; leg < 2; leg++) for (int s = 0; s < 2; s++) {
        Limb3 l;
        bool all = true;
        for (int i = 0; i < 3 && all; i++) all = bone(&b, cloth_why(m, "%s_%c", (leg ? LEG : ARM)[i], "lr"[s]), &l.p[i]);
        if (all) { if (leg) PUSH(m, legs, l); else PUSH(m, arms, l); }
    }
    FitMeasure of = {.sleeve = w->sleeve, .leg = w->leg, .has_top = !k->low};
    Tri3s t = cloth_wall_tris(wall);
    for (size_t i = 0; i < t.n; i++) for (int c = 0; c < 3; c++) PUSH(m, of.skin, wide(AT(t, i).p[c]));
    of.trunk = but_arms(m, body, cloth_arm_bones(m, body, b.names));
    const CutRing *hem = cut_named(plan, "hem");
    of.low = hem ? hem->at.c[2] : 0.;
    double top = -0.;
    for (size_t i = 0; i < arms.n; i++) top += AT(arms, i).p[0].c[2];
    of.top = of.has_top ? top / (double)(arms.n ? arms.n : 1) : 0.;
    if (!k->low) of.arms = arms;
    if (plan->legs || k->whole) of.legs = legs;
    RClothFit f = *w->fit;
    f.ease = ease;
    *out = cloth_cutting(m, &f, &of, step);
    *arms_ = of.arms;
    return true;
}

typedef struct {
    const ClothWall *wall; const Plan *plan; const ClothCutting *cut; const ClothGaps *gaps;
    double ease, step, reach, flare, wide;
    D2 middle; size_t waves;                        // of a full skirt: what its folds go round, and how many
    ClothLoops rounds;
} Round;
/// How far it stands off the body: a hood stands off the head and the neck.
static double room(const Round *r, D3 p) {
    double ease = r->cut ? cloth_room(r->cut, p) : r->ease;
    if (!r->plan->hooded) return ease;
    D3 c = r->plan->hood.at;
    double more = r->plan->more, x = more > 0. ? within((p.c[2] - c.c[2]) / (more * 2.5), 0., 1.) : 0.;
    return fabs(p.c[0] - c.c[0]) > more * 7. ? ease : ease + more * x * x * (3. - 2. * x);
}
/// A full skirt stands in folds all round from the start, as much round at every height as the cone it is cut as. Let fall from that cone it had them at
/// its sides alone, where it gave way first, and was a board in front.
static double waved(const Round *r, D3 p, double down) {
    const double x = p.c[0] - r->middle.c[0], y = p.c[1] - r->middle.c[1], round_ = r->wide + down * CONE, a = atan2(y, x), n = (double)r->waves;
    const double high = 2. * round_ / n * sqrt(down * (1. - CONE) / round_);
    return least(high, down * CONE) * cos(n * a + 0.7 * sin(2. * a + 1.) + 0.5 * sin(3. * a));
}
static double round_far(void *of, size_t z, D3 p, double *clear) {
    const Round *r = of;
    // One that lies closer than the grid is wide is all of the body's skin and what is under it, or the grid would see through it.
    double near = room(r, p), l, d = r->reach;
    if (look_far(r->wall, p, r->reach, r->step, &l, clear)) d = near < r->step ? l : fabs(l);
    d -= near;
    if (r->cut) d = least(d, most(cloth_off(r->cut, p), -r->reach));
    if (AT(r->rounds, z).n < 3) return d;
    double top = r->plan->skirted ? r->plan->skirt : 0.;
    const double out = cloth_from_loop(d2(p.c[0], p.c[1]), AT(r->rounds, z)) - r->ease, down = most(top - p.c[2], 0.) * r->flare;
    return least(d, r->waves ? out - down * CONE - waved(r, p, down) : out - down);
}
static bool round_shut(void *of, D3 a, D3 b) { const Round *r = of; return cloth_wall_between(r->wall, a, b); }
static double round_then(void *of, D3 p, double d) { const Round *r = of; return cloth_gaps_open(r->gaps, p, d, r->ease, r->step); }

/// The shell round a body, `ease` off it.
static Why round_body(Mem *m, const ClothWall *wall, const Plan *plan, const RWear *w, double ease, double step, const ClothCutting *cut, const ClothGaps *gaps, unsigned threads, Shell *out) {
    Box3 b = cloth_wall_box(wall);
    D3 lo = wide(b.lo), hi = wide(b.hi);
    // Nothing is needed far past where it ends.
    for (size_t i = 0; i < plan->cuts.n; i++) {
        CutRing c = AT(plan->cuts, i);
        if (c.way.c[2] < -0.98) lo.c[2] = most(lo.c[2], c.at.c[2] - 4. * step);
        if (c.way.c[2] > 0.98) hi.c[2] = least(hi.c[2], c.at.c[2] + 0.12);
    }
    Round r = {.wall = wall, .plan = plan, .cut = cut, .gaps = gaps, .ease = ease, .step = step, .flare = w->skirt.is ? w->skirt.v : 0.};
    double wider = plan->skirted ? most(plan->skirt - lo.c[2], 0.) * r.flare : 0.;
    r.reach = ease + (plan->hooded ? plan->more : 0.) + 2.5 * step + (cut && w->fit ? most(w->fit->cuff, w->fit->hem) * 1.5 : 0.);
    for (int k = 0; k < 2; k++) { lo.c[k] -= r.reach + step + wider; hi.c[k] += r.reach + step + wider; }
    lo.c[2] -= lo.c[2] > wide(b.lo).c[2] ? 0. : r.reach;
    hi.c[2] += hi.c[2] < wide(b.hi).c[2] ? 0. : r.reach;
    // A row of the grid between the legs, or it would not see a gap narrower than itself.
    if (gaps->has_legs) lo.c[0] = gaps->legs.x - ceil((gaps->legs.x - lo.c[0]) / step) * step;
    // The skirt goes straight down and out from the widest there is above.
    size_t rows = place(ceil((hi.c[2] - lo.c[2]) / step)) + 1;
    if (rows > 12000000) return cloth_why(m, "a step of %s m is too small for a garment on something %.1f m tall", solid_real(m, step), hi.c[2] - lo.c[2]);
    ZEROED(m, r.rounds, rows);
    if (plan->skirted) {
        D2s have = {0};
        for (size_t z = rows; z-- > 0;) {
            double h = lo.c[2] + (double)z * step;
            if (h > plan->skirt) continue;
            for (size_t i = 0; i < plan->round.n; i++) { D3 p = AT(plan->round, i); if (fabs(p.c[2] - h) <= step) PUSH(m, have, d2(p.c[0], p.c[1])); }
            have = cloth_hull(m, have);
            AT(r.rounds, z) = COPY_OF(m, have);
        }
        if (full(w) && have.n > 2) {
            D2 a = AT(have, 0), b = a;
            for (size_t i = 0; i < have.n; i++) for (int k = 0; k < 2; k++) { a.c[k] = least(a.c[k], AT(have, i).c[k]); b.c[k] = most(b.c[k], AT(have, i).c[k]); }
            r.middle = d2((a.c[0] + b.c[0]) / 2., (a.c[1] + b.c[1]) / 2.);
            r.wide = (b.c[0] - a.c[0] + b.c[1] - a.c[1]) / 4.;
            // A fold every 14 cm of hip, none finer than eight cells.
            r.waves = place(within(round(r.wide * TAU / 0.14), 5., r.wide * TAU / (8. * step)));
        }
    }
    Quad4s quads = {0};
    Shell s = {.threads = threads};
    Why why = cloth_outer(m, lo, hi, step, false, &(OuterAsk){&r, round_far, round_shut, round_then}, threads, &s.at, &quads);
    if (why) return why;
    if (!quads.n) return "there is nothing of the body between the cuts";
    for (size_t i = 0; i < quads.n; i++) {
        const uint32_t *q = AT(quads, i).v;
        if (dlen(dsub(AT(s.at, q[0]), AT(s.at, q[2]))) <= dlen(dsub(AT(s.at, q[1]), AT(s.at, q[3])))) { PUSH(m, s.tris, (Tri){{q[0], q[1], q[2]}}); PUSH(m, s.tris, (Tri){{q[0], q[2], q[3]}}); }
        else { PUSH(m, s.tris, (Tri){{q[0], q[1], q[3]}}); PUSH(m, s.tris, (Tri){{q[1], q[2], q[3]}}); }
    }
    ZEROED(m, s.rim, s.at.n);
    // Cloth does not go into every hollow: smooth over about a hand's width, and never into the body.
    double wide_ = 0.05 / step;
    garb_relax(m, &s, wall, ease * 0.8, w->taut > 0. ? 6 : place(within(wide_ * wide_ * 0.8, 6., 60.)), NULL, gaps);
    if (w->taut > 0.) {
        // A hood that stands off the head hangs, whatever the rest of it does.
        Reals much = {0};
        for (size_t v = 0; v < s.at.n; v++) PUSH(m, much, cloth_gaps_loose(gaps, AT(s.at, v)) * within(1. - (room(&r, AT(s.at, v)) - ease) / most(plan->more, 1e-6), 0., 1.));
        const double far = 0.05 / step;
        cloth_taut(m, &s, wall, ease, place(w->taut * far * far * 9.), much, gaps);
    }
    *out = s;
    return NULL;
}

Side3s cloth_cut_sides(Mem *m, D3s at, Tris tris, Flat3s flat, const RWear *w, double least_, const ClothSlack *slack, Ids arms) {
    Flags arm = {0};
    ZEROED(m, arm, at.n);
    if (slack) for (size_t i = 0; i < arms.n; i++) AT(arm, AT(arms, i)) = 1;
    Side3s o = {0};
    for (size_t t = 0; t < tris.n; t++) {
        Tri v = AT(tris, t);
        Flat3 f = AT(flat, t);
        Side3 s;
        for (int k = 0; k < 3; k++) {
            int j = (k + 1) % 3;
            D3 p = AT(at, v.v[k]), q = AT(at, v.v[j]);
            // Where a piece could not be laid flat without crushing it, near what it is on the body.
            double l = hypot((f.p[k].c[0] - f.p[j].c[0]) * w->wide, (f.p[k].c[1] - f.p[j].c[1]) * w->long_), own = dlen(dsub(p, q));
            double more = slack ? cloth_slack_side(slack, p, q, AT(arm, v.v[k]) && AT(arm, v.v[j])) : 1.;
            s.l[k] = most(within(l, own * 0.75, own * 1.5) * more, least_);
        }
        PUSH(m, o, s);
    }
    return o;
}

/// Where it is bunched up, by the names a recipe gives.
static Why gathers_of(Mem *m, const RWear *w, const Figure *body, const Plan *plan, uint32_t seed, Gathers *out) {
    *out = (Gathers){0};
    if (!w->gather.n) return NULL;
    if (!body) return "gather= finds its places by bones, and what it is worn on has none: on= is a Figure";
    const Bones b = bones_of(m, body);
    const ClothKind *k = cloth_kind(w->kind);
    for (size_t i = 0; i < w->gather.n; i++) {
        const RTextReal g = AT(w->gather, i);
        const bool leg = recipe_is(g.a, "ankle") || recipe_is(g.a, "knee") || recipe_is(g.a, "leg"), neck = recipe_is(g.a, "neck");
        if (!(g.b > 0.)) continue;
        if (neck) {
            D3 foot, head;
            if (k && k->low) return cloth_why(m, "a %s has no neck to gather", k->name);
            if (!cloth_throat(b.names, b.g, &foot, &head)) return "gather= at the neck needs a neck, and this body has none";
            const double l = dlen(dsub(head, foot));
            GatherAt o = {.many = 2, .from = -l * 0.15, .more = g.b, .wide = l * 1.9, .past = l * 5., .seed = seed + 7, .open = !w->hood, .loose = !(w->taut > 0.)};
            const CutRing *end = cut_named(plan, w->hood ? "neck" : cloth_NECK);
            o.line[0] = foot; o.line[1] = head;
            // As high as it goes; under a hood to beside the chin.
            o.to = w->hood || !end ? l * 1.1 : l * within(0.2 + w->neck, 0.4, 1.1);
            PUSH(m, *out, o);
            continue;
        }
        for (int s = 0; s < 2; s++) {
            Limb3 l;
            Why why = limb(&b, k ? k->name : "garment", leg ? LEG : ARM, "lr"[s], &l);
            if (why) return why;
            const double up = dlen(dsub(l.p[1], l.p[0])), all = up + dlen(dsub(l.p[2], l.p[1])), end = all * (leg ? w->leg : w->sleeve), tight = most(g.b / 1.35, 0.045);
            GatherAt o = {.many = 3, .more = g.b, .wide = all * 0.24, .past = all * 0.6, .sleeve = !leg, .loose = !(w->taut > 0.), .seed = seed + 11 * (uint32_t)(s + 1) + (leg ? 100 : 0)};
            for (int j = 0; j < 3; j++) o.line[j] = l.p[j];
            const bool joint = recipe_is(g.a, "elbow") || recipe_is(g.a, "knee"), low = recipe_is(g.a, "leg") || recipe_is(g.a, "sleeve");
            if (joint) { o.from = up - tight * 0.5; o.to = up + tight * 0.5; if (o.to > end) return cloth_why(m, "gather= at the %.*s: it ends above there", (int)g.a.n, g.a.p); }
            else { o.to = end; o.open = true; o.from = low ? least(up * 0.95, end * 0.6) : most(end - tight, end * 0.3); }
            PUSH(m, *out, o);
        }
    }
    return NULL;
}

static double wall_off(void *of, D3 p) { double d; D3 at, way; return cloth_wall_look(of, p, 0.1f, &d, &at, &way) ? d : 0.1; }
static Reals across(Mem *m, const Shell *s, double x) { Reals o = {0}; for (size_t v = 0; v < s->at.n; v++) PUSH(m, o, AT(s->at, v).c[0] - x); return o; }
static uint32_t most_piece(Ids p) { uint32_t o = 0; for (size_t i = 0; i < p.n; i++) o = high_of(o, AT(p, i)); return o; }


Why cloth_shell(Mem *m, const RWear *w, const Figure *body, const LegsBetween *legs, ClothWall *wall, double step, double gap, uint32_t seed, const ClothAsk *ask, ClothPattern *out) {
    Plan plan;
    Why why = plan_of(m, w, body, ask, &plan);
    if (why) return why;
    // An arm with no hand on it, or a leg with no foot, may end before its cuff would: the cuff is there.
    const ClothRings *ends = cloth_wall_ends(wall);
    Tri3s skin = cloth_wall_tris(wall);
    for (size_t i = 0; i < plan.limbs.n; i++) {
        const Limb3 *l = &AT(plan.limbs, i).limb;
        CutRing *c = &AT(plan.cuts, AT(plan.limbs, i).cut);
        for (size_t e = 0; e < ends->n; e++) {
            const D3s *rim = &AT(*ends, e);
            if (!named(c->name, "cuff") || !(from_limb(l, middle_of(*rim)) < 0.15)) continue;
            double off = MOST, far = -MOST;
            for (size_t k = 0; k < rim->n; k++) { double d = ddot(dsub(AT(*rim, k), c->at), c->way); off = least(off, d); far = most(far, d); }
            off -= 0.004;
            // Where the limb goes on past it, that is only the hem of something worn, or of the skin that is hidden under it.
            bool on = !(off < 0.);
            for (size_t t = 0; t < skin.n && !on; t++) for (int k = 0; k < 3 && !on; k++) { D3 p = wide(AT(skin, t).p[k]); on = ddot(dsub(p, c->at), c->way) > far + 0.03 && from_limb(l, p) < 0.1; }
            if (!on) c->at = dadd(c->at, dmul(c->way, off));
        }
    }
    if (!plan.cuts.n) return "a garment with no kind needs cuts=[(\"neck\", (x, y, z), (0, 0, 1)), ..]: without one it has no way in";
    double ease = w->taut > 0. ? w->ease : most(w->ease, gap + 0.002);
    ClothCutting cut_;
    Limb3s arms_ = {0};
    const ClothCutting *cut = cutting(m, w, &plan, body, wall, ease, step, &cut_, &arms_) ? &cut_ : NULL;
    ClothGaps gaps = {.has_legs = legs != NULL};
    if (legs) gaps.legs = *legs;
    if (cut && w->sleeve > 0.1) gaps.arms = cloth_armholes(m, cut, arms_, wall_off, wall);
    Shell s;
    if ((why = round_body(m, wall, &plan, w, ease, step, cut, &gaps, ask->threads, &s))) return why;
    if (recipe_is(w->kind, "shirt") && w->fit) s.tails = 0.06 * plan.broad / 0.36;
    s.torn = w->torn;
    s.seed = seed;
    // Where the sleeves are sewn on, told before they are cut off: the way round a short one that is shortest goes out by its hem.
    CutRings seams = {0};
    Flags sewn = {0};
    for (size_t i = 0; i < plan.shoulders.n; i++) {
        CutRing r = {0}, c = AT(plan.shoulders, i);
        bool ok = !garb_shoulder(m, &s, &c, c.past, &r);
        PUSH(m, seams, r);
        PUSH(m, sewn, ok);
    }
    for (size_t i = 0; i < plan.cuts.n; i++) {
        CutRing c = AT(plan.cuts, i), r;
        if (named(c.name, cloth_SHOULDER)) {
            if ((why = garb_shoulder(m, &s, &c, c.past, &r))) return why;
            r.name = "cuff";
            why = garb_cut(m, &s, &r);
        } else if (named(c.name, cloth_NECK)) {
            if ((why = garb_neck(m, &s, &c, w->neck, wall, plan.broad, ease, &r))) return why;
            why = garb_cut(m, &s, &r);
        } else if (s.torn > 0. && (named(c.name, "hem") || named(c.name, "cuff"))) {
            // A slit between two rags may close on itself where the shell's points happen to lie badly for it: other rags then.
            Shell was = garb_copy(m, &s);
            why = garb_cut(m, &s, &c);
            for (uint32_t k = 1; k < 8 && why; k++) {
                s = garb_copy(m, &was);
                s.seed = seed + k * 7919;
                why = garb_cut(m, &s, &c);
            }
            s.seed = seed;
        } else why = garb_cut(m, &s, &c);
        if (why) return why;
    }
    garb_largest(m, &s);
    garb_compact(m, &s);
    // ---- pieces: what a tailor cuts
    Ids piece = {0};
    ZEROED(m, piece, s.tris.n);
    for (size_t i = 0; i < seams.n; i++) {
        // Of a body with no neck, or a cut of one's own, it may lie past what was cut off since: then as the garment is now.
        Shell was = garb_copy(m, &s);
        Ids old = COPY_OF(m, piece);
        Flags past = {0}, on = {0};
        if (!AT(sewn, i) || garb_past(m, &s, &AT(seams, i), &piece, &past, &on)) {
            s = was;
            piece = old;
            CutRing c;
            if ((why = garb_shoulder(m, &s, &AT(plan.shoulders, i), AT(plan.shoulders, i).past, &c)) || (why = garb_past(m, &s, &c, &piece, &past, &on))) return why;
        }
        for (size_t t = 0; t < past.n; t++) if (AT(past, t)) AT(piece, t) = (uint32_t)i + 1;
    }
    uint32_t sleeves = (uint32_t)plan.shoulders.n;
    const CutRing *mid = NULL;
    for (size_t i = 0; i < plan.cuts.n && !mid; i++) { const char *n = AT(plan.cuts, i).name; if (named(n, "waist") || named(n, cloth_NECK) || named(n, "neck")) mid = &AT(plan.cuts, i); }
    D3 middle = mid ? mid->at : AT(plan.cuts, 0).at;
    if (plan.legs) {
        garb_split(m, &s, across(m, &s, middle.c[0]), &piece, -1);
        for (size_t t = 0; t < piece.n; t++) AT(piece, t) = garb_centre(&s, t).c[0] > middle.c[0] ? 1 : 2;
    }
    // A hood of two halves, sewn over the top of the head and down its back.
    uint32_t hood = most_piece(piece) + 1;
    if (plan.hooded) {
        Flags past = {0}, on = {0};
        if ((why = garb_past(m, &s, &plan.hood, &piece, &past, &on))) return why;
        for (size_t t = 0; t < past.n; t++) if (AT(past, t) && !AT(piece, t)) AT(piece, t) = hood;
        garb_split(m, &s, across(m, &s, middle.c[0]), &piece, hood);
        for (size_t t = 0; t < piece.n; t++) if (AT(piece, t) == hood && garb_centre(&s, t).c[0] > middle.c[0]) AT(piece, t) = hood + 1;
    }
    // Side seams, halfway between front and back at the body's widest.
    uint32_t first = plan.legs ? 1 : 0, bodies = plan.legs ? 2 : 1, from = most_piece(piece) + 1;
    // Cut down the middle, what of the back were taken for the front would leave a notch in it.
    double bare[2];
    bool is_bare = w->open.is && garb_bare(&s, plan.broad, bare);
    for (uint32_t i = 0; i < bodies; i++) {
        SideSeam side = garb_side(m, &s, piece, first + i, is_bare ? bare : NULL);
        Reals of = {0};
        for (size_t v = 0; v < s.at.n; v++) PUSH(m, of, AT(s.at, v).c[1] - garb_side_at(&side, AT(s.at, v).c[2]));
        garb_split(m, &s, of, &piece, first + i);
        for (size_t t = 0; t < piece.n; t++) { D3 c = garb_centre(&s, t); if (AT(piece, t) == first + i && c.c[1] > garb_side_at(&side, c.c[2])) AT(piece, t) = from + i; }
    }
    // An open front is two pieces.
    uint32_t right = from + bodies;
    if (w->open.is) {
        garb_split(m, &s, across(m, &s, middle.c[0]), &piece, 0);
        for (size_t t = 0; t < piece.n; t++) if (AT(piece, t) == 0 && garb_centre(&s, t).c[0] > middle.c[0]) AT(piece, t) = right;
    }
    garb_tidy(m, &s, &piece, step * 0.4);
    garb_relax(m, &s, wall, w->taut > 0. ? ease : ease * 0.8, w->taut > 0. ? 3 : 6, &piece, &gaps);
    if (w->taut > 0.) {
        const double fine = 0.009 / step;
        cloth_even_out(m, &s, piece, (int)within(30. * fine * fine, 2., 60.));
        cloth_lifted(&s, wall, ease * 0.7);
    }
    Gathers bunched;
    if ((why = gathers_of(m, w, body, &plan, seed, &bunched))) return why;
    D3s lies = {0};
    Flags sleeve = {0};
    if (bunched.n) {
        ZEROED(m, sleeve, s.at.n);
        for (size_t t = 0; t < s.tris.n; t++) if (AT(piece, t) >= 1 && AT(piece, t) <= sleeves) for (int k = 0; k < 3; k++) AT(sleeve, AT(s.tris, t).v[k]) = 1;
        cloth_gather_fine(m, &s, &piece, &bunched, &sleeve);
        lies = s.at;
        s.at = cloth_gather_long(m, &s, &bunched, sleeve);
    }
    if (w->open.is) garb_open(m, &s, middle, w->open.v, piece, (uint32_t[2]){0, right});
    ClothPattern p = {.at = s.at, .tris = s.tris, .woven = true, .lines = cloth_borders(m, s.tris, s.rim)};
    Flags arm = {0};
    ZEROED(m, arm, s.at.n);
    for (size_t t = 0; t < s.tris.n; t++) if (AT(piece, t) >= 1 && AT(piece, t) <= sleeves) for (int k = 0; k < 3; k++) AT(arm, AT(s.tris, t).v[k]) = 1;
    for (size_t v = 0; v < arm.n; v++) if (AT(arm, v)) PUSH(m, p.arms, (uint32_t)v);
    // ---- flat
    ZEROED(m, p.flat, s.tris.n);
    double x = 0.;
    uint32_t last = most_piece(piece);
    for (uint32_t k = 0; k <= last; k++) {
        Ids of = {0};
        for (size_t t = 0; t < s.tris.n; t++) if (AT(piece, t) == k) PUSH(m, of, (uint32_t)t);
        if (!of.n) continue;
        bool sleeve = k >= 1 && k <= sleeves, back = k >= from && k < from + bodies, hooded_ = plan.hooded && (k == hood || k == hood + 1);
        D2 view = hooded_ ? d2(0., 1.) : d2(back ? -1. : 1., 0.);
        Flat3s laid = garb_lay(m, &s, of, sleeve ? AT(plan.arms, k - 1).p : NULL, view);
        const char *name = sleeve ? "sleeve" : (plan.legs && (k == 1 || k == 2)) || k == 0 || (k == right && w->open.is) ? "front" : back ? "back" : hooded_ ? "hood" : "";
        // Each is laid as seen from outside it; both of a pair take the one drawing.
        for (size_t i = 0; i < w->pieces.n; i++) if (recipe_is(AT(w->pieces, i).a, name)) { cloth_drawn_onto(laid, AT(w->pieces, i).b); break; }
        D2 lo = d2(MOST, MOST), hi = d2(-MOST, -MOST);
        for (size_t t = 0; t < laid.n; t++) for (int c = 0; c < 3; c++) for (int i = 0; i < 2; i++) { double q = AT(laid, t).p[c].c[i]; lo.c[i] = least(lo.c[i], q); hi.c[i] = most(hi.c[i], q); }
        for (size_t t = 0; t < of.n; t++) for (int c = 0; c < 3; c++) { D2 q = AT(laid, t).p[c]; AT(p.flat, AT(of, t)).p[c] = d2(q.c[0] - lo.c[0] + x, q.c[1] - lo.c[1]); }
        x += hi.c[0] - lo.c[0] + 0.03;
    }
    Flags loose = {0};
    if (bunched.n) { s.at = lies; cloth_gather_fold(m, &s, &bunched, sleeve, &loose); p.at = s.at; }
    if (cut && !(w->taut > 0.)) p.slack = cloth_cutting_slack(m, cut, w->folds);
    p.sided = true;
    p.sides = cloth_cut_sides(m, p.at, p.tris, p.flat, w, step * 0.15, p.slack, p.arms);
    // Bunched cloth starts in the folds it has, and what is drawn tight is as long as it is now.
    for (size_t t = 0; t < p.tris.n; t++) {
        const Tri v = AT(p.tris, t);
        bool as_is = w->taut > 0.;
        for (int k = 0; k < 3 && bunched.n; k++) as_is |= AT(loose, v.v[k]) != 0;
        for (int k = 0; k < 3 && as_is; k++) AT(p.sides, t).l[k] = most(dlen(dsub(AT(p.at, v.v[k]), AT(p.at, v.v[(k + 1) % 3]))), step * 0.1);
    }
    for (size_t v = 0; v < loose.n; v++) if (AT(loose, v)) PUSH(m, p.loose, (uint32_t)v);
    if (w->taut > 0.) {
        const Round hood = {.plan = &plan};
        for (size_t v = 0; v < p.at.n; v++) if (!(v < loose.n && AT(loose, v)) && !(room(&hood, AT(p.at, v)) > 0.)) PUSH(m, p.held, (uint32_t)v);
    }
    for (size_t h = 0; h < w->hold.n; h++) {
        Ids l = {0};
        for (size_t i = 0; i < p.lines.n; i++) if (recipe_is(AT(w->hold, h), AT(p.lines, i).name)) APPEND(m, l, AT(p.lines, i).v);
        // What is buttoned round a wrist lies flat round it, and the sleeve gathers above.
        if (recipe_is(AT(w->hold, h), "cuff") && w->fit && w->sleeve > 0.8 && !plan.legs && !(w->taut > 0.) && !bunched.n) {
            static const double CUFF = 0.052;         // how deep one is on a grown person, metres
            double deep = most(CUFF * plan.broad / 0.36, step);
            for (size_t i = 0; i < p.arms.n; i++) {
                D3 q = AT(p.at, AT(p.arms, i));
                for (size_t j = 0; j < l.n; j++) if (dlen(dsub(q, AT(p.at, AT(l, j)))) < deep) { PUSH(m, p.held, AT(p.arms, i)); break; }
            }
        }
        APPEND(m, p.held, l);
    }
    *out = p;
    return NULL;
}
