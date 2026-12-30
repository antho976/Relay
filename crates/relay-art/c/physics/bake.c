// src/physics/bake.rs in C.
#include "physics/work.h"

static bool before(const Struck *a, const Struck *b, bool by_push) {
    int64_t x = drank(by_push ? b->push : a->t), y = drank(by_push ? a->push : b->t);
    if (x != y) return x < y;
    return by_push ? drank(a->t) < drank(b->t) : drank(b->push) < drank(a->push);
}
static Strucks ordered(Mem *m, Strucks all, bool by_push) {
    Strucks one = {0}, two = {0};
    SIZED(m, one, all.n); SIZED(m, two, all.n);
    copy(one.p, all.p, all.n * sizeof *all.p);
    for (size_t run = 1; run < all.n; run *= 2) {
        for (size_t from = 0; from < all.n; from += run * 2) {
            size_t mid = from + run < all.n ? from + run : all.n, to = mid + run < all.n ? mid + run : all.n, i = from, j = mid;
            for (size_t k = from; k < to; k++) two.p[k] = i < mid && (j >= to || !before(&one.p[j], &one.p[i], by_push)) ? one.p[i++] : one.p[j++];
        }
        Strucks c = one; one = two; two = c;
    }
    return one;
}
Strucks phys_loudest(Mem *m, Strucks all) {
    all = ordered(m, all, true);
    double low = (all.n ? all.p[0].push : 0.) * 0.02; Strucks out = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Struck *h = &all.p[i]; bool had = false;
        if (h->push < low || out.n >= 120) break;
        for (size_t k = 0; k < out.n && !had; k++) { const Struck *o = &out.p[k]; had = fabs(o->t - h->t) < 0.07 && ((!strcmp(o->bone, h->bone) && !strcmp(o->on, h->on)) || dlen(dsub(o->at, h->at)) < 0.35); }
        if (!had) PUSH(m, out, *h);
    }
    return ordered(m, out, false);
}
const Struck *phys_hardest(const Strucks *all) {
    const Struck *best = NULL;
    // `max_by` keeps the last of equals.
    for (size_t i = 0; i < all->n; i++) { const Struck *h = &all->p[i]; if (!best || !before(best, h, true)) best = h; }
    return best;
}

// ---- faces put on a figure
/// What every material is that says nothing but its name; a leaf is one sheet, seen from both its sides (gltf::plain_material).
static Json plain_material(Mem *m, const char *name) {
    static const char *const THIN[] = {"leaves", "leaf", "grass", "fern", "reed"};
    bool two = false; size_t all = strlen(name);
    for (size_t w = 0; w < 5; w++) for (size_t i = 0, n = strlen(THIN[w]); i + n <= all; i++) {
        size_t k = 0;
        while (k < n && (name[i + k] >= 'A' && name[i + k] <= 'Z' ? name[i + k] + 32 : name[i + k]) == THIN[w][k]) k++;
        two = two || k == n;
    }
    JsonOut o = json_out(m, false);
    json_open(&o, '{');
    put_text(&o, "name", name);
    if (two) put_bool(&o, "doubleSided", true);
    json_close(&o, '}');
    return written(m, &o);
}
static size_t among(Words all, const char *name) { for (size_t i = 0; i < all.n; i++) if (!strcmp(all.p[i], name)) return i; return NO_BONE; }
static void layer(Mem *m, Mesh *mesh, const char *name, Ids of) { Data d = {.kind = OF_U32, .u32 = of}; if (!mesh_set(m, mesh, name, BY_FACE, &d)) give_up("a layer of faces that does not fit"); }
void phys_put_on(Mem *m, Figure *f, Mesh mesh, const PhAsset *a, Hangs hangs, const PhShop *shop) {
    Ids slot = {0}, own = {0}; const char *of = starts(a->name, "SM_") ? a->name + 3 : a->name;
    for (size_t i = 0; i < a->mats.n; i++) {
        const char *mat = a->mats.p[i], *tries[2] = {mat, rig_words(m, "%s_%s", mat, of)}, *name = NULL;
        for (int k = 0; k < 2 && !name; k++) if (among(f->mats, tries[k]) == NO_BONE || !shop->same || shop->same(shop->of, f, tries[k], a, mat)) name = tries[k];
        if (!name) name = mat;
        size_t k = among(f->mats, name);
        if (k != NO_BONE) { PUSH(m, slot, (uint32_t)k); continue; }
        if (f->look.materials.n == f->mats.n) PUSH(m, f->look.materials, plain_material(m, name));
        PUSH(m, f->mats, name);
        // Glass on a lamp that hangs is glass still.
        if (shop->onto && shop->onto(shop->of, m, a, mat, NULL)) {
            if (f->look.materials.n != f->mats.n) { f->look.materials.n = 0; for (size_t j = 0; j < f->mats.n; j++) PUSH(m, f->look.materials, plain_material(m, f->mats.p[j])); }
            shop->onto(shop->of, m, a, mat, &f->look.materials.p[f->look.materials.n - 1]);
        }
        if (shop->joined) shop->joined(shop->of, m, f, name, a, mat);
        PUSH(m, slot, (uint32_t)(f->mats.n - 1));
    }
    const Ids *is = member_layer(&mesh, "mat"); size_t faces = faces_of(&mesh);
    for (size_t t = 0; t < faces; t++) PUSH(m, own, is && AT(*is, t) < slot.n ? slot.p[is->p[t]] : slot.n ? slot.p[0] : 0);
    if (member_layer(&f->mesh, "named") && f->named.n) {
        uint32_t first = (uint32_t)f->named.n; Ids named = {0};
        for (size_t i = 0; i < a->mats.n; i++) PUSH(m, f->named, a->mats.p[i]);
        for (size_t t = 0; t < faces; t++) PUSH(m, named, first + (is ? AT(*is, t) : 0));
        layer(m, &mesh, "named", named);
    }
    layer(m, &mesh, "mat", own);
    Ids part = {0}; SIZED(m, part, faces); FILL(part, (uint32_t)f->parts.n);
    layer(m, &mesh, "part", part);
    PUSH(m, f->parts, a->mats.n ? a->mats.p[0] : "");
    mesh_add(m, &f->mesh, &mesh);
    for (size_t i = 0; i < hangs.n; i++) PUSH(m, f->skin, hangs.p[i]);
}

// ---- things that move, made a clip
typedef struct { bool is; size_t body; const PhAsset *a; const PhThing *t; } Loose;    // `is` not: it never moves
LIST(Loose, Looses);
/// One bone of what is made: a whole thing, or one piece of it. `middle`: from the asset's origin to the bone's.
typedef struct { const char *bone; size_t thing, column; const Mesh *mesh; Words mats; D3 middle; } ABit;
LIST(ABit, Bits);
/// A rope one sees: its look, the bodies of its links, and the joint that holds it all.
typedef struct { const char *name; PhDress look; double step; Ats links; size_t all, ends[2]; } Seen_;
LIST(Seen_, Seens);
typedef struct { size_t thing; uint32_t piece; } Whole;
LIST(Whole, Wholes);
typedef struct { size_t body; double until, mass; D3 v, w; } Waits;
LIST(Waits, Waitses);
typedef struct { double t; size_t joint; } Cut;
LIST(Cut, Cuts);
typedef struct { const char *name, *stuff; } Named;
LIST(Named, Nameds);
typedef struct {
    Mem *m; const RSim *s; const PhShop *shop; unsigned threads; PhWrong *w;
    World world; Words names; Looses things; Nameds grounds; Seens lines; Cuts cut; Wholes whole; size_t still;    // still: the world's own body
    PhThings kept;
} Sim;
static bool no(Sim *k, RSpan at, const char *why, const char *fix) { phys_wrong(k->w, at, why, fix); return false; }
static size_t find(const Sim *k, Text n) { for (size_t i = 0; i < k->names.n; i++) if (strlen(k->names.p[i]) == n.n && !memcmp(k->names.p[i], n.p, n.n)) return i; return NO_BONE; }
static const char *quoted(Mem *m, Text t) { return rig_quoted(m, plain_text(m, t)); }
static bool holder(Sim *k, const RSimJoint *j, Text name, size_t *out) {
    size_t i = find(k, name);
    if (i == NO_BONE) return no(k, j->span, rig_words(k->m, "%s() of %s, which the sim does not have", plain_text(k->m, j->kind), quoted(k->m, name)), "add() it first; its name is the asset's, or name=");
    *out = k->things.p[i].is ? k->things.p[i].body : k->still;
    return true;
}
static PhJoint tied(const World *w, size_t a, size_t b, D3 pa, D3 pb) { PhJoint j = phworld_joint(w, a, b, DPOSE_HERE); j.fa = (DPose){pa, DQ_STILL}; j.fb = (DPose){pb, DQ_STILL}; return j; }
static bool bodies(Sim *k, Stage *stage, Words *notes) {
    Mem *m = k->m; World *w = &k->world;
    for (size_t i = 0; i < k->s->bodies.n; i++) {
        const RSimBody *b = &k->s->bodies.p[i]; const char *name = k->names.p[i], *asset = plain_text(m, b->asset); const PhAsset *a = k->shop->built ? k->shop->built(k->shop->of, asset) : NULL;
        if (!a) return no(k, b->span, rig_words(m, "physics.sim() has %s, which the recipe does not build", rig_quoted(m, asset)), "give it an asset of this recipe that ends with .done()");
        DPose at = {b->at, dq_euler(b->rot)}; PhMade made = phys_made(m, &b->made);
        const PhThing *t = thing_kept(m, &k->kept, a, &made, !b->fixed && b->breaks.is, k->threads);
        if (b->fixed) {
            Mesh mesh = mesh_copy(m, a->mesh); Xf xf = dpose_xf(&at); PhGround *g = FRESH(m, PhGround);
            mesh_move(m, &mesh, &xf);
            *g = terrain_new(m, phys_soup(m, &mesh, NULL));
            PUSH(m, w->ground, (PhLand){g, t->stuff.friction, t->stuff.bounce});
            PUSH(m, k->grounds, (Named){name, t->stuff.name});
            stage_put(m, stage, name, &mesh, false);
            PUSH(m, k->things, (Loose){0});
            continue;
        }
        if (b->breaks.is && t->own.n < 2) return no(k, b->span, rig_words(m, "%s is one part, and breaks into nothing", asset), "give the asset pieces: .done(shatter=shatter(20))");
        for (size_t u = 0; u < t->unknown.n; u++) {
            const char *n = rig_words(m, "%s says no stuff%s: weighed as %s kg/m3. made_of= or mass= says better", t->unknown.p[u], phys_painted(t->unknown.p[u]), solid_real(m, phys_UNKNOWN.density));
            if (among(*notes, n) == NO_BONE) PUSH(m, *notes, n);
        }
        PhBody o = b->breaks.is ? thing_breakable(m, t, name, at, b->breaks.v) : thing_body(m, t, name, at);
        o.tag = (uint32_t)k->things.n;
        o.v = b->push; o.w = d3(in_radians(b->spin.c[0]), in_radians(b->spin.c[1]), in_radians(b->spin.c[2]));
        PUSH(m, k->things, (Loose){true, phworld_add(w, o), a, t});
    }
    // Bodies put a hair into each other are let be: what stands in another by design is held by a joint or welds.
    Ats before = {0};
    for (size_t i = 0; i < k->things.n; i++) {
        if (!k->things.p[i].is) continue;
        double deep = phworld_sunk(w, k->things.p[i].body, &before);
        if (deep > 0.02) PUSH(m, *notes, rig_words(m, "%s begins %.0f cm in something: it will be pushed out, so put it clear", AT(w->bodies, k->things.p[i].body).name, deep * 100.));
        PUSH(m, before, k->things.p[i].body);
    }
    return true;
}
static bool joint(Sim *k, const RSimJoint *j) {
    Mem *m = k->m; World *w = &k->world; size_t a = k->still, b; const char *kind = plain_text(m, j->kind);
    if ((j->b.is && !holder(k, j, j->b.v, &a)) || !holder(k, j, j->a, &b)) return false;
    if (a == b) return no(k, j->span, rig_words(m, "%s() holds %s to itself", kind, quoted(m, j->a)), "to= another body, or none for the world");
    // Its own Z is what it turns about or slides along.
    PhJoint made = phworld_joint(w, a, b, (DPose){j->at, dq_between(DUP(1.), j->axis)}); D2 lim = PH_FREE, deg = PH_FREE;
    if (j->limits.is) { lim = j->limits.v; deg = (D2){{in_radians(lim.c[0]), in_radians(lim.c[1])}}; }
    bool hinge = !strcmp(kind, "hinge"), rope = !strcmp(kind, "rope"), slide = !strcmp(kind, "slide");
    if (hinge) { made.ang[0] = made.ang[1] = PH_LOCK; made.ang[2] = deg; }
    else if (slide) { made.ang[0] = made.ang[1] = made.ang[2] = made.lin[0] = made.lin[1] = PH_LOCK; made.lin[2] = lim; }
    else if (!strcmp(kind, "weld")) made.ang[0] = made.ang[1] = made.ang[2] = PH_LOCK;
    else if (rope) {
        D3 to = j->to.is ? j->to.v : j->at; DPose ua = dpose_undo(&AT(w->bodies, a).at), ub = dpose_undo(&AT(w->bodies, b).at), pa = {to, DQ_STILL}, pb = {j->at, DQ_STILL};
        made.fa = dpose_then(&ua, &pa); made.fb = dpose_then(&ub, &pb);
        made.is_rope = true; made.rope = (D2){{0., most(j->limits.is ? j->limits.v.c[1] : dlen(dsub(to, j->at)), 0.001)}};
    } else if (j->limits.is) { made.ang[0] = made.ang[1] = deg; made.ang[2] = PH_FREE; }
    // Hinges drag a little, or a door that was kicked would swing for a minute.
    if (hinge) made.motor = (PhMotor){.is = true, .axis = 2, .most = 0.12 * AT(w->bodies, b).mass};
    if (j->motor.is) made.motor = (PhMotor){.is = true, .along = slide, .axis = 2, .speed = slide ? j->motor.v.c[0] : in_radians(j->motor.v.c[0]), .most = fabs(j->motor.v.c[1])};
    if (j->snaps.is) made.snaps = j->snaps.v;
    made.name = kind;
    if (!rope) phworld_pass(w, a, b);
    if (j->to.is && made.is_rope) {
        double far = dlen(dsub(j->to.v, j->at)), long_ = made.rope.c[1];
        if (far > long_ * 1.001) return no(k, j->span, rig_words(m, "rope() of %s is %.2f m long and its ends are %.2f m apart", quoted(m, j->a), long_, far), "a longer long=, or none: then it is as long as it is far");
    }
    if (!j->seen) { if (j->until.is) PUSH(m, k->cut, (Cut){j->until.v, w->joints.n}); PUSH(m, w->joints, made); return true; }
    const RHung *h = j->seen; D3 from = j->to.is ? j->to.v : j->at; double long_ = made.is_rope ? made.rope.c[1] : 0.1; const PhAsset *link; LinkTube tube; const char *why = NULL;
    if (h->of.is == LINKS_ASSET) {
        link = k->shop->built ? k->shop->built(k->shop->of, plain_text(m, h->of.asset)) : NULL;
        if (!link) return no(k, j->span, rig_words(m, "rope() is of %s, which the recipe does not build", quoted(m, h->of.asset)), "give it an asset of this recipe that ends with .done()");
    } else {
        phys_link(m, &h->of, long_, &tube);
        *k->w = (PhWrong){j->span, "a rope's links cannot be made here", NULL};
        link = k->shop->link ? k->shop->link(k->shop->of, h, &tube, k->w) : NULL;
        if (!link) return false;
    }
    PhSlung line;
    if (!phys_between(m, &h->of, link, from, j->at, long_, &line, &why)) return no(k, j->span, why, "link=.05");
    Seen_ seen = {.name = plain_text(m, h->name), .look = line.look, .step = line.step};
    for (size_t i = 0; i < line.bodies.n; i++) { PhBody o = line.bodies.p[i]; o.tag = UINT32_MAX; o.name = seen.name; PUSH(m, seen.links, phworld_add(w, o)); }
    size_t first = w->joints.n, n = seen.links.n; D3 half = DUP(line.step / 2.), down = dmul(half, -1.);
    PhJoint one = tied(w, a, AT(seen.links, 0), made.fa.x, half), two = tied(w, AT(seen.links, n - 1), b, down, made.fb.x);
    PUSH(m, w->joints, one);
    PUSH(m, w->joints, two);
    for (size_t i = 0; i + 1 < n; i++) { PhJoint o = tied(w, seen.links.p[i], seen.links.p[i + 1], down, half); o.ang[0] = o.ang[1] = (D2){{-1.4, 1.4}}; o.ang[2] = (D2){{-0.6, 0.6}}; PUSH(m, w->joints, o); }
    // What it hangs from and what hangs on it do not push its last links about.
    for (size_t e = 0; e < 2; e++) for (size_t i = 0; i < 2 && i < n; i++) { size_t l = seen.links.p[e ? n - 1 - i : i]; phworld_pass(w, a, l); phworld_pass(w, b, l); }
    // Its links carry it; this one only sees that they are not drawn long.
    made.is_rope = true; made.rope = (D2){{0., long_ * 1.01}};
    if (j->until.is) PUSH(m, k->cut, (Cut){j->until.v, w->joints.n});
    seen.all = w->joints.n; seen.ends[0] = first; seen.ends[1] = first + 1;
    PUSH(m, k->lines, seen);
    PUSH(m, w->joints, made);
    return true;
}
/// Where every bone there may be is by now: each piece of each thing, then the links. Of a piece with no shape that holds (bad numbers: the
/// Rust stops there) it says so.
static bool looks(Mem *m, Sim *k, DPosesList *all) {
    const World *w = &k->world; DPoses out = {0};
    for (size_t i = 0; i < k->whole.n; i++) {
        size_t of = k->whole.p[i].thing; uint32_t p = k->whole.p[i].piece; const PhThing *t = k->things.p[of].t; const PhBody *b = NULL;
        // The body the piece is of by now.
        for (size_t n = 0; n < w->bodies.n && !b; n++) {
            const PhBody *o = &w->bodies.p[n];
            if (o->gone || o->tag != of || strcmp(o->name, k->names.p[of])) continue;
            bool has = !o->bonds;
            for (size_t s = 0; o->bonds && s < o->bonds->piece.n && !has; s++) has = o->bonds->piece.p[s] == p;
            if (has) b = o;
        }
        if (!b) return no(k, k->s->bodies.p[of].span, rig_words(m, "a piece of %s is of no size that falls", k->names.p[of]), "look at its numbers");
        // Where the asset's origin is in the body's own space.
        D3 origin = b->bonds && p < t->own.n ? dsub(AT(b->bonds->own, p).at, t->own.p[p].at) : dmul(t->heft.at, -1.);
        PUSH(m, out, (DPose){dpose_point(&b->at, origin), b->at.q});
    }
    for (size_t l = 0; l < k->lines.n; l++) for (size_t i = 0; i < k->lines.p[l].links.n; i++) PUSH(m, out, phys_top(&AT(w->bodies, k->lines.p[l].links.p[i]).at, k->lines.p[l].step));
    PUSH(m, *all, out);
    return true;
}
static Named stuff_of(const Sim *k, size_t i) {
    if (i == PH_FLOOR) return (Named){"floor", "floor"};
    if (i > PH_FLOOR) return AT(k->grounds, i - PH_FLOOR - 1);
    const PhBody *b = &AT(k->world.bodies, i); bool has = false; uint32_t piece = 0;
    // Of what broke, the piece it was.
    if (b->bonds) for (size_t s = 0; s < b->bonds->piece.n; s++) if (!has || b->bonds->piece.p[s] < piece) { has = true; piece = b->bonds->piece.p[s]; }
    return (Named){has ? rig_words(k->m, "%s_S%02u", b->name, piece) : b->name, b->tag < k->things.n && k->things.p[b->tag].is ? k->things.p[b->tag].t->stuff.name : ""};
}
static double starts_at(const RForce *f) { return f->is == FORCE_BLAST ? f->blast.start : f->is == FORCE_PUSH ? f->push.start : f->thrust.start; }
static void forces(Sim *k, double now) {
    World *w = &k->world;
    for (size_t i = 0; i < k->s->forces.n; i++) {
        const RForce *f = &k->s->forces.p[i]; double start = starts_at(f); bool at = now <= start + 1e-9 && start < now + w->dt - 1e-9;
        if (f->is == FORCE_BLAST) { if (at) phworld_blast(w, f->blast.at, f->blast.speed, f->blast.reach); continue; }
        if (f->is == FORCE_PUSH) {
            if (!at) continue;
            size_t of = find(k, f->push.body);
            for (size_t b = 0; b < w->bodies.n; b++) {
                const PhBody *o = &w->bodies.p[b];
                if (o->tag == of && phbody_moves(o) && b != k->still) phworld_kick(w, b, dmul(f->push.by, o->mass), f->push.at.is ? f->push.at.v : o->at.x);
            }
            continue;
        }
        const RForceThrust *t = &f->thrust;
        if (!(now >= t->start && (!t->end.is || now < t->end.v))) continue;
        size_t of = find(k, t->body);
        for (size_t b = 0; b < w->bodies.n; b++) {
            const PhBody *o = &w->bodies.p[b];
            if (o->tag != of || !phbody_moves(o)) continue;
            D3 force = t->force, arm = D0;
            if (t->own) { force = dq_turn(o->at.q, t->force); if (t->at.is) arm = dq_turn(o->at.q, dsub(t->at.v, k->things.p[of].is ? k->things.p[of].t->heft.at : D0)); }
            else if (t->at.is) arm = dsub(t->at.v, o->at.x);
            PUSH(w->mem, w->force, (PhForce){b, force, dcross(arm, force)});
            phworld_wake(w, b);
            break;
        }
    }
}
static Trs bone_at(const DPose *p, D3 middle) { return flop_trs(dpose_point(p, middle), p->q); }
static bool told(const Sim *k, Text n) { size_t i = find(k, n); return i != NO_BONE && !k->s->bodies.p[i].fixed; }
/// What was whole to the end has the one bone.
static const char *named_whole(const Sim *k, const Flags *broken, const char *n) {
    size_t cut = NO_BONE;
    for (size_t i = 0; n[i] && n[i + 1]; i++) if (n[i] == '_' && n[i + 1] == 'S') cut = i;
    if (cut == NO_BONE) return n;
    size_t i = find(k, (Text){n, cut});
    return i == NO_BONE || AT(*broken, i) ? n : k->names.p[i];
}
bool phys_figure(Mem *mem, Text name, RSpan at, const RSim *s, const PhShop *shop, unsigned threads, Figure *out, PhWrong *wrong) {
    Sim sim = {.m = mem, .s = s, .shop = shop, .threads = threads, .w = wrong}, *k = &sim; bool fixed = true; const char *called = plain_text(mem, name);
    for (size_t i = 0; i < s->bodies.n; i++) { fixed = fixed && s->bodies.p[i].fixed; PUSH(mem, k->names, plain_text(mem, s->bodies.p[i].name)); }
    if (fixed) return no(k, at, rig_words(mem, "physics.sim(%s) has nothing that moves", rig_quoted(mem, called)), "add(asset, at=(0, 0, 2))");
    // Whole steps between the clip's frames.
    double fps = within(s->fps, 1., 240.); size_t every = place(most(ceil(120. / fps), 1.));
    k->world = phworld_new(mem, threads);
    World *w = &k->world; Stage *stage = FRESH(mem, Stage); Words notes = {0};
    w->has_floor = s->floor.is; w->floor = s->floor.v; w->has_water = s->water.is; w->water = s->water.v; w->wind = s->wind; w->dt = 1. / (fps * (double)every);
    *stage = (Stage){.floored = s->floor.is, .floor = s->floor.is ? (float)s->floor.v : 0.f};
    if (!bodies(k, stage, &notes)) return false;
    static const Convexes NOTHING = {0};
    k->still = phworld_add(w, phbody_fixed(mem, "world", &NOTHING, DPOSE_HERE));
    for (size_t i = 0; i < s->joints.n; i++) if (!joint(k, &s->joints.p[i])) return false;
    for (size_t i = 0; i < s->forces.n; i++) {
        const RForce *f = &s->forces.p[i];
        if (f->is == FORCE_BLAST) continue;
        Text body = f->is == FORCE_PUSH ? f->push.body : f->thrust.body;
        if (!told(k, body)) return no(k, at, rig_words(mem, "a push on %s, which is nothing that moves in it", quoted(mem, body)), "name what was add()ed");
    }
    // Held until their time.
    Waitses held = {0};
    for (size_t i = 0; i < s->bodies.n; i++) if (s->bodies.p[i].start > 0. && k->things.p[i].is) {
        PhBody *o = &AT(w->bodies, k->things.p[i].body);
        PUSH(mem, held, (Waits){k->things.p[i].body, s->bodies.p[i].start, o->mass, o->v, o->w});
        o->mass = 0.; o->v = o->w = D0;
    }
    // Its bones: one a thing, or one a piece when it is broken before the end; which is known only then.
    double longest = within(s->seconds.is ? s->seconds.v : 10., 0.1, 120.), loud = 0.; size_t frames = place(round(longest * fps)), hits = 0, quiet = 0; DPosesList poses = {0}; Strucks heard = {0};
    for (size_t i = 0; i < k->things.n; i++) if (k->things.p[i].is) for (uint32_t p = 0; p < (k->things.p[i].t->own.n ? k->things.p[i].t->own.n : 1); p++) PUSH(mem, k->whole, (Whole){i, p});
    // What is a blow at all, by the weights there are: the rest is rattling.
    for (size_t i = 0; i < w->bodies.n; i++) if (w->bodies.p[i].mass > 0.) loud = most(loud, w->bodies.p[i].mass);
    loud *= 0.3;
    double later = 0., last_cut = 0.;
    for (size_t i = 0; i < s->forces.n; i++) later = most(later, starts_at(&s->forces.p[i]));
    for (size_t i = 0; i < s->joints.n; i++) if (s->joints.p[i].until.is) last_cut = most(last_cut, s->joints.p[i].until.v);
    if (!looks(mem, k, &poses)) return false;
    for (size_t frame = 0; frame < frames; frame++) {
        for (size_t sub = 0; sub < every; sub++) {
            double now = (double)(frame * every + sub) * w->dt; size_t left = 0;
            for (size_t i = 0; i < held.n; i++) {
                Waits *h = &held.p[i];
                if (now + 1e-9 < h->until) { held.p[left++] = *h; continue; }
                PhBody *o = &AT(w->bodies, h->body);
                o->mass = h->mass; o->v = h->v; o->w = h->w;
            }
            held.n = left;
            left = 0;
            for (size_t i = 0; i < k->cut.n; i++) {
                if (now + 1e-9 < k->cut.p[i].t) { k->cut.p[left++] = k->cut.p[i]; continue; }
                PhJoint *j = &AT(w->joints, k->cut.p[i].joint);
                j->on = false;
                phworld_wake(w, j->a);
                phworld_wake(w, j->b);
            }
            k->cut.n = left;
            forces(k, now);
            phworld_step(w);
            // Torn, it comes off where it hung.
            for (size_t i = 0; i < k->lines.n; i++) {
                const Seen_ *l = &k->lines.p[i]; PhJoint *end = &AT(w->joints, l->ends[1]);
                if (AT(w->joints, l->all).on || !end->on) continue;
                end->on = false;
                for (size_t b = 0; b < l->links.n; b++) phworld_wake(w, l->links.p[b]);
            }
            for (; hits < w->hits.n; hits++) {
                const PhHit *h = &w->hits.p[hits];
                if ((h->a < w->bodies.n && w->bodies.p[h->a].tag == UINT32_MAX) || (h->b < w->bodies.n && w->bodies.p[h->b].tag == UINT32_MAX)) continue;
                Named on = stuff_of(k, h->a), bone = stuff_of(k, h->b); D3 p = h->at;
                if (h->a == PH_FLOOR && w->has_floor) p.c[2] = w->floor;
                PUSH(mem, heard, (Struck){phys_round(h->t, 1e3), d3(phys_round(p.c[0], 1e3), phys_round(p.c[1], 1e3), phys_round(p.c[2], 1e3)), bone.name, on.name, {bone.stuff, on.stuff}, phys_round(h->speed, 100.), phys_round(h->push, 100.)});
            }
        }
        if (!looks(mem, k, &poses)) return false;
        // Still to the eye is still: where it was a third of a second ago.
        size_t third = 1 + place(fps / 3.); const DPoses *ago = &AT(poses, poses.n > third ? poses.n - third : 0), *is = &poses.p[poses.n - 1]; bool still = w->time > 0.5;
        for (size_t i = 0; i < is->n && still; i++) still = dlen(dsub(ago->p[i].x, is->p[i].x)) < 0.003 && dlen(dq_log(dq_mul(is->p[i].q, dq_inv(ago->p[i].q)))) < 0.02;
        quiet = (phworld_rests(w) || still) && !held.n && !k->cut.n ? quiet + 1 : 0;
        if (s->seconds.is) continue;
        // Left to itself it ends a moment after all lies still, and after all that was to happen has.
        if ((double)quiet > fps * 0.3 && w->time > later) break;
        // And what only swings on, or rolls, dies down sooner than it would, or no clip would end.
        double blow = 0.;
        for (size_t i = w->hits.n; i--;) if (w->hits.p[i].push > loud) { blow = w->hits.p[i].t; break; }
        if (!k->cut.n && w->time > most(most(later, last_cut), blow) + 1.2) { double by = pow(1.03, 30. / fps); for (size_t i = 0; i < w->bodies.n; i++) w->bodies.p[i].damp = least(most(w->bodies.p[i].damp, 0.05) * by, 8.); }
    }
    if (!s->seconds.is && !quiet) PUSH(mem, notes, rig_words(mem, "still moving after %s s, where it is cut: seconds= says how long", solid_real(mem, longest)));

    Flags broken = {0}; Bits bits = {0};
    SIZED(mem, broken, k->things.n); FILL(broken, 0);
    for (size_t i = 0; i < w->broke.n; i++) { uint32_t tag = AT(w->bodies, w->broke.p[i].body).tag; if (tag < broken.n) broken.p[tag] = 1; }
    for (size_t c = 0; c < k->whole.n; c++) {
        size_t of = k->whole.p[c].thing; uint32_t p = k->whole.p[c].piece; const Loose *t = &k->things.p[of]; const char *n = k->names.p[of];
        if (broken.p[of]) { const PhLook *l = &AT(t->t->looks, p); PUSH(mem, bits, (ABit){rig_words(mem, "%s_S%02u", n, p), of, c, &l->mesh, l->mats, l->at}); }
        else if (!p) PUSH(mem, bits, (ABit){n, of, c, t->a->mesh, t->a->mats, D0});
    }
    *out = (Figure){.name = called, .notes = notes};
    Clip clip = {.name = called, .fps = (float)fps, .stage = stage}; const Trs here = {v3(0.f, 0.f, 0.f), STILL, v3(1.f, 1.f, 1.f)}; const DPoses *first = &poses.p[0];
    PUSH(mem, out->joints, (Joint){"root", NO_BONE, here});
    for (size_t n = 0; n < bits.n; n++) {
        const ABit *b = &bits.p[n]; Trs rest = bone_at(&AT(*first, b->column), b->middle); PhAsset a = *k->things.p[b->thing].a; Mesh mesh = mesh_copy(mem, b->mesh); Xf xf = trs_xf(&rest); Hangs hangs = {0};
        PUSH(mem, out->joints, (Joint){b->bone, 0, rest});
        mesh_move(mem, &mesh, &xf);
        SIZED(mem, hangs, mesh.at.n); FILL(hangs, rig_whole(n + 1));
        a.mats = b->mats;
        phys_put_on(mem, out, mesh, &a, hangs, shop);
    }
    size_t c = k->whole.n;
    for (size_t l = 0; l < k->lines.n; l++) {
        const Seen_ *o = &k->lines.p[l]; size_t from = out->joints.n; Hangs hangs = {0};
        for (size_t i = 0; i < o->links.n; i++) PUSH(mem, out->joints, (Joint){rig_words(mem, "%s_%02zu", o->name, i + 1), 0, bone_at(&AT(*first, c + i), D0)});
        c += o->links.n;
        for (size_t v = 0; v < o->look.hangs.n; v++) PUSH(mem, hangs, phys_shifted(o->look.hangs.p[v], from));
        phys_put_on(mem, out, o->look.mesh, o->look.built, hangs, shop);
    }
    for (size_t i = 0; i < poses.n; i++) {
        Pose p = {0}; const DPoses *is = &poses.p[i];
        PUSH(mem, p, here);
        for (size_t n = 0; n < bits.n; n++) PUSH(mem, p, bone_at(&AT(*is, bits.p[n].column), bits.p[n].middle));
        for (size_t n = k->whole.n; n < is->n; n++) PUSH(mem, p, bone_at(&is->p[n], D0));
        PUSH(mem, clip.frames, p);
    }
    for (size_t i = 0; i < heard.n; i++) { heard.p[i].bone = named_whole(k, &broken, heard.p[i].bone); heard.p[i].on = named_whole(k, &broken, heard.p[i].on); }
    PhSaid *said = FRESH(mem, PhSaid); struct Baked *baked = FRESH(mem, struct Baked);
    *said = (PhSaid){.hits = phys_loudest(mem, heard)};
    for (size_t i = 0; i < w->broke.n; i++) PUSH(mem, said->broke, (BrokeUp){AT(w->bodies, w->broke.p[i].body).name, phys_round(w->broke.p[i].t, 1e3), w->broke.p[i].made.n});
    const Struck *hard = phys_hardest(&said->hits);
#define DID(...) do { JsonOut o = json_out(mem, false); json_open(&o, '{'); __VA_ARGS__; json_close(&o, '}'); PUSH(mem, clip.did, written(mem, &o)); } while (0)
    if (hard) DID(put_whole(&o, "hits", said->hits.n); json_key(&o, "hardest"); json_open(&o, '{'); put_real(&o, "t", hard->t); put_text(&o, "bone", hard->bone); put_text(&o, "on", hard->on); put_real(&o, "speed", hard->speed); json_close(&o, '}'));
    for (size_t i = 0; i < said->broke.n && i < 4; i++) DID(put_text(&o, "broke", said->broke.p[i].name); put_real(&o, "t", said->broke.p[i].t); put_whole(&o, "into", said->broke.p[i].into));
    for (size_t i = 0; i < w->snapped.n && i < 4; i++) DID(put_text(&o, "snapped", AT(w->joints, w->snapped.p[i].joint).name); put_real(&o, "t", phys_round(w->snapped.p[i].t, 1e3)));
    DID(if (quiet) put_real(&o, "rests", phys_round((double)poses.n / fps - (double)quiet / fps, 100.)); else put_bool(&o, "rests", false));
    *baked = (struct Baked){true, {0.f, 3.40282347e+38f}, said};
    clip.physics = baked;
    clip.things = stage->things.n;
    PUSH(mem, out->clips, clip);
    return true;
}
