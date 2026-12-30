// src/physics/place.rs in C.
#include "physics/work.h"
#include "physics/lying.h"

typedef struct { RPlaced p; const char *name; const PhAsset *a; bool level; } Stood;
LIST(Stood, Stoods);
typedef struct { size_t body, thing; } Who;
LIST(Who, Whos);
typedef struct { double far, turned; size_t of; } Went;
LIST(Went, Wents);
/// An asset as what falls: one hull for the floor and for how far it reaches, and its own skin for all else it touches.
typedef struct { const PhAsset *a; PhMade made; bool ground; const PhThing *t; PhSkin *skin; Worn worn; } Taken;
LIST(Taken, Takens);

static bool same_text(Text a, const char *b) { return a.n == strlen(b) && (!a.n || !memcmp(a.p, b, a.n)); }
static DPose stands_at(const RPlaced *p) { return (DPose){p->at, dq_euler(p->rot)}; }
static double farther(const Went *g) { return g->far + g->turned / 90.; }
/// The farthest first; of as far ones those before stay before.
static Wents farthest(Mem *m, Wents all) {
    Keyeds k = {0}, spare = {0}; Wents out = {0};
    for (size_t i = 0; i < all.n; i++) PUSH(m, k, (Keyed){~dkey(farther(&all.p[i])), (uint32_t)i});
    sort_keyed(m, &k, &spare, 1);
    for (size_t i = 0; i < k.n; i++) PUSH(m, out, all.p[k.p[i].v]);
    return out;
}
static Went gone_from(const DPose *is, const DPose *was, size_t of) { return (Went){dlen(dsub(is->x, was->x)), in_degrees(dlen(dq_log(dq_mul(is->q, dq_inv(was->q))))), of}; }
static Taken taken(Mem *m, Takens *kept, const PhAsset *a, const PhMade *made, bool ground, unsigned threads) {
    for (size_t i = 0; i < kept->n; i++) {
        const Taken *k = &kept->p[i];
        if (k->a == a && k->ground == ground && k->made.has_mass == made->has_mass && (!made->has_mass || k->made.mass == made->mass) && !k->made.of == !made->of && (!made->of || !strcmp(k->made.of, made->of))) return *k;
    }
    Taken o = {.a = a, .made = *made, .ground = ground, .t = thing_new(m, a->name, a->mesh, a->mats, made, 1, threads), .skin = FRESH(m, PhSkin)};
    if (o.t->shapes.n && husk_new(m, phys_soup(m, a->mesh, NULL), ground ? SKIN_GROUND : SKIN_THING, o.t->stuff.thick, threads, o.skin)) {
        const Convex *hull = &o.t->shapes.p[0];
        o.worn = (Worn){.skin = o.skin, .middle = o.t->heft.at, .full = !ground && (hull->p.n < 3 || husk_hollow(o.skin, hull) < 0.009 * o.skin->size), .far = dlen(dsub(hull->middle, o.t->heft.at)) + hull->reach};
    }
    PUSH(m, *kept, o);
    return o;
}
/// How low a body may be where it is, from `from` down, without being in any of the others there: poured, not thrown. Up to where there is room first.
static double lay(World *w, const PhBody *b, const Worn *worn, const Ats *near, double from, double low_) {
    PhBody o = *b;
    const size_t i = phworld_add(w, o); const double step = most(worn->far * 0.2, 1e-6); double z = most(from, low_), free = 0., met = step;
    phworld_wear(w, i, *worn);
#define CLEAR(to) ({ w->bodies.p[i].at.x.c[2] = (to); phworld_sunk(w, i, near) <= 0.; })
    for (int k = 0; k < 400 && !CLEAR(z); k++) z += step;
    for (int k = 0; k < 4000 && z > low_ && CLEAR(z - step); k++) z -= step;
    for (int k = 0; k < 5; k++) { const double half = (free + met) / 2.; if (CLEAR(z - half)) free = half; else met = half; }
    w->bodies.n--;
    return most(z - free, low_);
}
/// Things put into each other or into the ground lifted out before they are let go, or they would burst apart: each up until it is clear, the
/// lowest first.
static void lift(Mem *m, World *w, const Whos *who, const Ats *still, Words *notes) {
    Keyeds k = {0}, spare = {0}; Ats set = {0}; size_t raised = 0;
    for (size_t i = 0; i < still->n; i++) PUSH(m, set, still->p[i]);
    for (size_t i = 0; i < who->n; i++) PUSH(m, k, (Keyed){dkey(phbody_low(&AT(w->bodies, who->p[i].body))), (uint32_t)who->p[i].body});
    sort_keyed(m, &k, &spare, 1);
    for (size_t n = 0; n < k.n; n++) {
        size_t i = k.p[n].v; double from = w->bodies.p[i].at.x.c[2];
        for (int t = 0; t < 40; t++) {
            double deep = phworld_sunk(w, i, &set);
            if (deep <= 0.0008) break;
            w->bodies.p[i].at.x.c[2] += deep + 0.0004;
        }
        if (w->bodies.p[i].at.x.c[2] - from > 0.02) raised++;
        PUSH(m, set, i);
    }
    if (raised) PUSH(m, *notes, rig_words(m, "%zu stood more than 2 cm in something and were lifted out before they were let go", raised));
}
static Dq turned_by(const RFall *f, PhDice *d) {
    if (f->rot.is && f->how == FALL_HOW_DROP) return dq_euler(f->rot.v);
    Dq base = f->rot.is ? dq_euler(f->rot.v) : DQ_STILL;
    if (f->tumble) return phdice_turn(d);
    Dq about = dq_exp(DUP(phdice_from(d, 0., TAU_))); double x = phdice_from(d, -0.12, 0.12), y = phdice_from(d, -0.12, 0.12);
    return dq_mul(about, dq_mul(dq_exp(d3(x, y, 0.)), base));
}
/// All let go of at once, what they weigh coming back bit by bit: none knows yet what it bears.
static void weigh_in(World *w, const Whos *who) {
    const size_t steps = place(0.15 / w->dt);
#define EACH(b) for (size_t i = 0; i < who->n; i++) for (PhBody *b = &w->bodies.p[AT(*who, i).body]; b; b = NULL) if (!b->gone)
    EACH(b) { b->asleep = false; b->still = 0.; b->damp = 30.; }
    for (size_t k = 0; k < steps; k++) { w->gravity = DUP(-9.81 * least(0.05 + 1.5 * (double)k / (double)steps, 1.)); EACH(b) b->still = 0.; phworld_step(w); }
    w->gravity = DUP(-9.81);
}
/// One that stands on an edge or its head with nothing to lean on is as good as falling: it gets a push that way, once. How many did.
static size_t pushed_over(Mem *m, World *w, const Whos *who, const Takens *things, Flags *had) {
    enum { WAYS = 16 };
    Floats held = {0}; size_t many = 0;
    // How far it is held on each side of its weight.
    SIZED(m, held, w->bodies.n * WAYS); FILL(held, -INFINITY);
    for (size_t i = 0; i < w->touches.n; i++) for (int e = 0; e < 4; e += 2) {
        const PhTouch *t = &w->touches.p[i];
        if (t->key[e] >= w->bodies.n) continue;
        for (size_t p = 0; p < t->count; p++) if (t->p[p].jn > 0.) for (int k = 0; k < WAYS; k++) {
            const D3 *at = e ? &t->p[p].rb : &t->p[p].ra; const double a = (double)k / (double)WAYS * TAU_; float *to = &AT(held, (size_t)t->key[e] * WAYS + (size_t)k);
            *to = mostf(*to, (float)(at->c[0] * cos(a) + at->c[1] * sin(a)));
        }
    }
    EACH(b) {
        const Taken *t = &AT(*things, who->p[i].thing); const D3 s = dsub(t->t->hi, t->t->lo); const float *is = &AT(held, who->p[i].body * WAYS); int way = 0;
        if (AT(*had, i) || !(is[0] > -INFINITY)) continue;
        for (int k = 1; k < WAYS; k++) if (is[k] < is[way]) way = k;
        if ((double)is[way] > 0.1 * t->worn.far || b->at.x.c[2] - phbody_low(b) < 0.75 * least(least(s.c[0], s.c[1]), s.c[2])) continue;
        const double a = (double)way / (double)WAYS * TAU_, fast = 0.5 / sqrt(t->worn.far);
        b->w = d3(-sin(a) * fast, cos(a) * fast, 0.); b->asleep = false; b->still = 0.; b->damp = 0.1;
        had->p[i] = 1; many++;
    }
    return many;
}
/// How often a heap is let go of that did not hold still yet: a great one less often.
static int held_by(size_t n) { return (int)within(800. / (double)most((double)n, 1.), 1., 8.); }
/// Until all is at rest; what rocks on and on is held back more and more. `heaped`: nobody asks how each came to where it lies.
static bool rested(Mem *m, World *w, const Whos *who, const Takens *things, double last, bool heaped, int asks, double floor_) {
    const double end = w->time + (heaped ? within(2400. / (double)most((double)who->n, 1.), 15., 30.) : 25.); double from = w->time; int asked = 0; DPoses was = {0}; Flags in = {0}, had = {0};
    SIZED(m, had, who->n); FILL(had, 0); SIZED(m, was, who->n); SIZED(m, in, w->bodies.n);
    double deep = MOST_D;
    for (size_t i = 0; i < things->n; i++) deep = least(deep, 0.02 * things->p[i].worn.far);
    phworld_alone(w, heaped);
    EACH(b) was.p[i] = b->at;
    for (size_t quiet = 1; w->time < end; quiet++) {
        if (phworld_rests(w)) {
            // Held one by one: does it hold with all of them let go of at once?
            if (!heaped || asked == asks) break;
            asked++;
            EACH(b) was.p[i] = b->at;
            weigh_in(w, who);
            // One on its edge begins to fall slowly; a great heap is not watched for as long.
            EACH(b) b->damp = 0.1;
            for (size_t k = 0, steps = place(1.2 * least(100. / (double)most((double)who->n, 1.), 1.) / w->dt); k < steps; k++) { EACH(b) b->still = 0.; phworld_step(w); }
            size_t went = 0;
#define SHIFTED(b) ({ const Went g_ = gone_from(&(b)->at, &was.p[i], i); g_.far > 0.03 * AT(*things, who->p[i].thing).worn.far || g_.turned > 4.; })
            EACH(b) went += SHIFTED(b);
            from = w->time;
            // It holds, but for a few that find their place while the others are held again.
            const bool holds = went <= who->n / 50;
            EACH(b) { b->asleep = holds && !SHIFTED(b); b->damp = 2.; was.p[i] = b->at; }
            const bool pushed = pushed_over(m, w, who, things, &had) > 0;
            if (!went && !pushed) break;
            // Where the pushed ones came to lie is asked once more, but in a great heap, whose rest holds as it is.
            if (holds && (!pushed || who->n > 200)) asks = asked; else if (pushed && asks == asked && asked < 12 && who->n <= 200) asks++;
        }
        phworld_step(w);
        const bool more = heaped ? quiet % 12 == 0 : w->time - last > 2. && quiet % 30 == 0;
        // Big things take longer to fall over, so they are held back less.
        if (more) EACH(b) {
            const double slow = sqrt(9.81 / AT(*things, who->p[i].thing).worn.far), most_ = heaped ? least(1.5 * slow, 25.) * (w->time - last < 8. ? 1. : 2.) : 60.;
            b->damp = least(most(b->damp * 1.3, heaped ? least(0.5 * slow, 4.) : 0.1), most(b->damp, most_));
        }
        // One that trembles where it is, pinched between others, lies there; one that is deep in another waits to be taken out of it.
        if (heaped && w->time - from > 0.5) {
            from = w->time;
            FILL(in, 0);
            for (size_t i = 0; i < w->touches.n; i++) for (size_t k = 0; k < w->touches.p[i].count; k++) if (w->touches.p[i].p[k].s0 < -deep) for (int e = 0; e < 4; e += 2) if (w->touches.p[i].key[e] < in.n) in.p[w->touches.p[i].key[e]] = 1;
            EACH(b) {
                const Went g = gone_from(&b->at, &was.p[i], i); const double far = AT(*things, who->p[i].thing).worn.far;
                if (!b->asleep && (AT(in, who->p[i].body) || (g.far < 0.02 * far && (in_radians(g.turned) < 0.03 || w->time - last > 3.)))) { b->asleep = true; b->v = b->w = D0; }
                was.p[i] = b->at;
            }
        }
        // Off the edge of the world.
        EACH(b) if (b->at.x.c[2] < floor_ - 30.) b->gone = true;
    }
    return w->time < end;
}
/// Weight has pressed them a hair into each other: hardly heavy for a moment, they part.
static void parted(World *w, const Whos *all, const Whos *who) {
    w->gravity = DUP(-9.81 * 0.04);
    for (size_t i = 0; i < all->n; i++) { PhBody *b = &w->bodies.p[all->p[i].body]; b->asleep = true; b->v = b->w = D0; }
    for (size_t i = 0; i < who->n; i++) { PhBody *b = &w->bodies.p[who->p[i].body]; b->asleep = false; b->damp = 25.; }
    for (int i = 0; i < 40; i++) { for (size_t k = 0; k < who->n; k++) w->bodies.p[who->p[k].body].still = 0.; phworld_step(w); }
}
/// Those that lie elsewhere than they did, and all near them.
static Whos shaken(Mem *m, const World *w, const Whos *who, const Takens *things, const DPoses *was, double by) {
    Whos o = {0}; Ats went = {0};
#define FAR(i) AT(*things, who->p[i].thing).worn.far
#define IS(i) AT(w->bodies, who->p[i].body).at.x
    for (size_t i = 0; i < who->n; i++) if (dlen(dsub(IS(i), was->p[i].x)) > by * FAR(i)) PUSH(m, went, i);
    for (size_t i = 0; i < who->n; i++) {
        bool near = false;
        for (size_t k = 0; k < went.n && !near; k++) near = dlen(dsub(IS(i), IS(went.p[k]))) < 1.02 * (FAR(i) + FAR(went.p[k]));
        if (near) PUSH(m, o, who->p[i]);
    }
#undef FAR
#undef IS
    return o;
}
/// Of each two that lie in each other the upper one is put over the heap, a little to one side, and let go of.
static void again(Mem *m, World *w, const Whos *who, const Takens *things, const Ats *still, const PhDepths *deep, PhDice *d, int go) {
    Flags up = {0}; SIZED(m, up, w->bodies.n); FILL(up, 0);
    for (size_t i = 0; i < deep->n; i++) {
        const PhBody *a = &AT(w->bodies, deep->p[i].a), *b = &AT(w->bodies, deep->p[i].b);
        if (up.p[deep->p[i].a] || up.p[deep->p[i].b]) continue;
        up.p[!phbody_moves(b) || (phbody_moves(a) && a->at.x.c[2] > b->at.x.c[2]) ? deep->p[i].a : deep->p[i].b] = 1;
    }
    // Who they leaned on or bore may move as well, the rest stay as they are.
    for (size_t k = 0; k < who->n; k++) { PhBody *b = &w->bodies.p[who->p[k].body]; b->v = b->w = D0; b->damp = 4.; b->asleep = true; b->still = 0.; }
    for (size_t i = 0; i < w->touches.n; i++) for (int e = 0; e < 4; e += 2) { const uint32_t *key = w->touches.p[i].key; if (key[e] < up.n && key[2 - e] < up.n && up.p[key[e]] && phbody_moves(&w->bodies.p[key[2 - e]])) w->bodies.p[key[2 - e]].asleep = false; }
    for (size_t k = 0; k < who->n; k++) {
        const size_t i = who->p[k].body; const Worn *worn = &AT(*things, who->p[k].thing).worn; Ats near = {0}; double from = -MOST_D;
        if (!AT(up, i) || w->bodies.p[i].gone) continue;
        PhBody b = w->bodies.p[i];
        const double side = worn->far * 0.4 * (double)(go + 1);
        b.at.x.c[0] += phdice_from(d, -side, side); b.at.x.c[1] += phdice_from(d, -side, side);
        for (size_t s = 0; s < still->n; s++) PUSH(m, near, still->p[s]);
        for (size_t o = 0; o < who->n; o++) {
            const PhBody *x = &w->bodies.p[who->p[o].body];
            if (o == k || x->gone || !(hypot(x->at.x.c[0] - b.at.x.c[0], x->at.x.c[1] - b.at.x.c[1]) < worn->far + AT(*things, who->p[o].thing).worn.far)) continue;
            PUSH(m, near, who->p[o].body);
            from = most(from, phbody_high(x));
        }
        w->bodies.p[i].gone = true;
        const double low = b.at.x.c[2] - phbody_low(&b);
        b.at.x.c[2] = lay(w, &b, worn, &near, from + low + 0.002, b.at.x.c[2]) + 0.02 * worn->far;
        b.gone = false; b.asleep = false; b.still = 0.; b.damp = 1.;
        w->bodies.p[i] = b;
    }
}
/// What has come to lie among others is held back, or a heap would tremble for as long as it is poured: `damp` more once it has slowed down.
static void settled(World *w, const Whos *who, double damp) {
    for (size_t i = 0; i < who->n && damp > 0.; i++) { PhBody *b = &w->bodies.p[who->p[i].body]; if (b->damp < damp && ddot(b->v, b->v) < square(0.15)) b->damp = least(damp, b->damp + damp * w->dt * 4.); }
}
/// One that came down harder than it bears is its pieces from now on, each going on as its place in it did and thrown out from where it struck.
static bool broken_up(Mem *mem, Mem *m, World *w, Whos *who, Takens *things, Takens *kept, size_t k, D3 went, const PhMade *made, PhDice *d, unsigned threads) {
    const Taken whole_ = AT(*things, who->p[k].thing); const PhAsset *a = whole_.a; const size_t at = who->p[k].body; const PhBody b = w->bodies.p[at]; const D33 r = dq_mat(b.at.q); const double fast = dlen(went);
    D3 struck = D0; double many = 0.; bool first = true; const PhMade own = {.of = made->of};
    for (size_t i = 0; i < w->touches.n; i++) for (size_t p = 0; p < w->touches.p[i].count; p++) { const PhTouch *t = &w->touches.p[i]; if (t->key[0] == at || t->key[2] == at) { struck = dadd(struck, t->key[0] == at ? t->p[p].ra : t->p[p].rb); many += 1.; } }
    struck = dadd(b.at.x, many > 0. ? dmul(struck, 1. / many) : D0);
    for (size_t i = 0; i < a->pieces.n; i++) {
        const PhPiece *x = &a->pieces.p[i]; PhAsset *is = FRESH(mem, PhAsset); Box3 box;           // it is asked for by those that fall after this
        if (!mesh_box(x->mesh, &box)) continue;
        *is = (PhAsset){.name = rig_words(mem, "%s_S%02zu", a->name, i), .mesh = x->mesh, .mats = x->mats, .lo = box.lo, .hi = box.hi};
        const Taken one = taken(m, kept, is, &own, false, threads);
        if (!one.t->shapes.n) continue;
        PhBody p = thing_body(m, one.t, one.t->name, DPOSE_HERE);
        p.at.q = b.at.q; p.at.x = dadd(b.at.x, d33_on(&r, dsub(dadd(wide(x->at), one.t->heft.at), whole_.t->heft.at)));
        const D3 off = dsub(p.at.x, struck); D3 out = d3(off.c[0], off.c[1], 0.);
        const double far = dlen(out), much = phdice_from(d, 0.12, 0.5), up = phdice_from(d, 0., 0.22);
        out = far > 1e-9 ? dmul(out, 1. / far) : D0;
        p.v = dadd(dmul(dadd(went, dcross(b.w, dsub(p.at.x, b.at.x))), 0.3), dadd(dmul(out, fast * much), d3(0., 0., fast * up)));
        const double x_ = phdice_from(d, -1., 1.), y_ = phdice_from(d, -1., 1.), z_ = phdice_from(d, -1., 1.);
        p.w = dadd(dmul(b.w, 0.5), dmul(d3(x_, y_, z_), fast * 1.5));
        PUSH(m, *things, one);
        const Who w_ = {phworld_add(w, p), things->n - 1};
        phworld_wear(w, w_.body, one.worn);
        if (first) who->p[k] = w_; else PUSH(m, *who, w_);
        first = false;
    }
    if (!first) w->bodies.p[at].gone = true;
    return !first;
}
typedef struct { size_t of; const PhGround *g; } Land_;
LIST(Land_, Lands);
static double top_of(Mem *m, const Lands *ground, const RFall *f, double x, double y, double from) {
    double own = -MOST_D, z;
    for (size_t i = 0; i < ground->n; i++) if (terrain_under(m, ground->p[i].g, d3(x, y, from), &z)) own = most(own, z);
    return most(own, f->floor.is ? f->floor.v : -MOST_D);
}
static int by_words(const char *a, const char *b) { return strcmp(a, b); }
static void put_went(JsonOut *o, const Went *g, const char *mesh, const char *where, D3 at) {
    json_open(o, '{'); put_text(o, "asset", mesh); put_d3(o, where, at); put_real(o, "went_cm", phys_round(g->far * 100., 10.)); put_real(o, "turned", phys_round(g->turned, 1.)); json_close(o, '}');
}

/// The world for them: `small` the size of the smallest, `thin_` how thick the thinnest wall is.
static void lying(World *w, double small, double thin_) {
    phworld_lying(w, within(small * 0.0015, 1e-5, PH_SKIN), within(small * 3., 0.05, 1.5));
    // The wall of a bowl is not to be passed in one step.
    const double fine = ceil(within(1. / (120. * most(thin_ * 1.2, 1e-9)), 1., 4.));
    w->dt = 1. / (120. * fine); w->steps = fine > 1. ? 2 : 4;
}
static bool fall(Mem *mem, Mem *m, const RFall *f, Stoods *all, const PhShop *shop, unsigned threads, Json *out, PhWrong *wrong) {
#define NO(why, fix) do { phys_wrong(wrong, f->span, why, fix); return false; } while (0)
    static const char *const WORDS[] = {"drop", "pile", "scatter", "settle"};
    bool drop = f->how == FALL_HOW_DROP, pile = f->how == FALL_HOW_PILE, scatter = f->how == FALL_HOW_SCATTER, settle = f->how == FALL_HOW_SETTLE;
    const char *word = drop ? WORDS[0] : pile ? WORDS[1] : scatter ? WORDS[2] : WORDS[3]; Takens things = {0}, kept = {0}; PhMade made = phys_made(m, &f->made), plain = {0}; Words notes = {0}, unknown = {0};
    for (size_t i = 0; i < f->things.n; i++) {
        const char *n = plain_text(m, f->things.p[i]); const PhAsset *a = shop->built ? shop->built(shop->of, n) : NULL;
        if (!a) NO(rig_words(mem, "physics.%s() of %s, which the recipe does not build", word, rig_quoted(m, n)), "give it an asset of this recipe that ends with .done()");
        const Taken one = taken(m, &kept, a, &made, false, threads); const PhThing *t = one.t;
        if (!t->shapes.n) NO(rig_words(mem, "%s has no shape to fall with", n), "give the asset a part");
        PUSH(m, things, one);
        for (size_t u = 0; u < t->unknown.n; u++) PUSH(m, unknown, t->unknown.p[u]);
    }
    World w = phworld_new(m, threads);
    w.has_floor = f->floor.is; w.floor = f->floor.v;

    // Who is let go of, of what stands.
    Ats loose = {0}; Flags is_loose = {0};
    SIZED(m, is_loose, all->n); FILL(is_loose, 0);
    if (settle) for (size_t i = 0; i < all->n; i++) {
        bool is = !f->things.n && !all->p[i].level;
        for (size_t k = 0; k < f->things.n && !is; k++) is = same_text(f->things.p[k], all->p[i].name);
        if (is) { PUSH(m, loose, i); is_loose.p[i] = 1; }
    }
    if (settle && !loose.n) NO("physics.settle() has nothing to let go of", "put() props first; an asset whose done() says collide=\"mesh\" is the level and stays");
    // Where it lands.
    const char *on = f->on.is ? plain_text(mem, f->on.v) : ""; D3 lo = D0, hi = D0;
    if (f->on.is) {
        const Stood *s = NULL; D3s p = {0};
        for (size_t i = 0; i < all->n && !s; i++) if (!strcmp(all->p[i].name, on)) s = &all->p[i];
        if (!s) NO(rig_words(mem, "physics.%s() on %s, which is not placed", word, rig_quoted(m, on)), "put() it first: on= is the name of a placed asset");
        DPose at = stands_at(&s->p);
        for (size_t v = 0; v < s->a->mesh->at.n; v++) PUSH(m, p, dpose_point(&at, wide(s->a->mesh->at.p[v])));
        convex_bounds(p, &lo, &hi);
    }
    double size = 0., heap = -0.; size_t n = f->n > 1 ? f->n : 1;
    for (size_t i = 0; i < things.n; i++) { D3 s = dsub(things.p[i].t->hi, things.p[i].t->lo); size = most(size, dlen(s)); heap += s.c[0] * s.c[1] * s.c[2]; }
    heap = heap / (double)(things.n ? things.n : 1) * (double)n;
    double own = drop ? 0. : pile ? most(2. * cbrt(heap * 0.8 / 2.8), size * 1.15) : most(cbrt(heap) * 2., size * sqrt((double)n) * 1.3), spread[2] = {own, own}; D3 at = f->at;
    if (f->on.is) {
        at = d3((lo.c[0] + hi.c[0]) / 2. + f->at.c[0], (lo.c[1] + hi.c[1]) / 2. + f->at.c[1], hi.c[2] + f->at.c[2]);
        for (int k = 0; k < 2; k++) { double full = most(hi.c[k] - lo.c[k] - size * 0.5, 0.) * 0.9; spread[k] = scatter ? full : least(full, own); }
    }
    if (f->wide.is) { spread[0] = f->wide.v.c[0]; spread[1] = f->wide.v.c[1]; }
    // A hair of air is left between two that lie on each other: less than one sees, by the smallest of them.
    double small = MOST_D, thin_ = MOST_D;
    for (size_t i = 0; i < things.n; i++) { small = least(small, dlen(dsub(things.p[i].t->hi, things.p[i].t->lo))); if (!things.p[i].worn.full && things.p[i].worn.skin) thin_ = least(thin_, things.p[i].skin->thin); }
    for (size_t i = 0; settle && i < loose.n; i++) { const Stood *s = &all->p[loose.p[i]]; small = least(small, (double)len(sub(s->a->hi, s->a->lo))); }
    lying(&w, small, thin_);
    if ((pile || scatter) && f->n > 1) phworld_slow(&w, within(0.5 * least(thin_, size) / w.dt, 0.1, 3.));
    // What stands still under and round it, near enough to be met.
    double widest = most(spread[0], spread[1]), far = 3. + widest / 2. + size; Lands ground = {0}; Ats still = {0};
    for (size_t i = 0; i < all->n; i++) {
        const Stood *s = &all->p[i];
        if (is_loose.p[i]) continue;
        DPose stood = stands_at(&s->p); D3 c = dpose_point(&stood, dmul(dadd(wide(s->a->lo), wide(s->a->hi)), 0.5)); double half = dlen(dsub(wide(s->a->hi), wide(s->a->lo))) / 2.;
        if (!settle && hypot(c.c[0] - at.c[0], c.c[1] - at.c[1]) > far + half) continue;
        PhGround *g = FRESH(m, PhGround);
        *g = terrain_new(m, phys_soup(m, s->a->mesh, &stood));
        PUSH(m, ground, (Land_){i, g});
        const Taken t = taken(m, &kept, s->a, &plain, true, threads);
        if (!t.worn.skin) continue;
        PhBody b = thing_body(m, t.t, s->name, stood);
        b.mass = 0.;
        PUSH(m, still, phworld_add(&w, b));
        phworld_wear(&w, w.bodies.n - 1, t.worn);
    }
    PhDice d = {f->seed * 0x9E3779B9ull + 17}; Whos who = {0}; DPoses before = {0};
    if (settle) {
        for (size_t k = 0; k < loose.n; k++) {
            const Stood *s = &all->p[loose.p[k]]; const Taken one = taken(m, &kept, s->a, &made, false, threads); const PhThing *t = one.t;
            for (size_t u = 0; u < t->unknown.n; u++) PUSH(m, unknown, t->unknown.p[u]);
            PhBody b = thing_body(m, t, s->name, stands_at(&s->p));
            PUSH(m, before, b.at);
            for (size_t p = 0; p < f->push.n; p++) if (same_text(f->push.p[p].a, s->name)) b.v = f->push.p[p].b;
            PUSH(m, things, one);
            PUSH(m, who, (Who){phworld_add(&w, b), things.n - 1});
            phworld_wear(&w, w.bodies.n - 1, one.worn);
        }
        for (size_t p = 0; p < f->push.n; p++) {
            bool is = false;
            for (size_t k = 0; k < loose.n && !is; k++) is = same_text(f->push.p[p].a, all->p[loose.p[k]].name);
            if (!is) NO(rig_words(mem, "physics.settle() pushes %s, which is not among what it lets go of", rig_quoted(m, plain_text(m, f->push.p[p].a))), "push= is {placed asset: (x, y, z) metres a second}");
        }
        // What was put a hair into what it stands on is let out of it gently; what is deep is said.
        lift(m, &w, &who, &still, &notes);
        phworld_settle(&w, 1.);
    }
    // The rest are let go one after another, each over what is there, where there is room.
    D2s spots = {0};
    // Each the farthest of some from those before it: spread as thrown grain is, not in rows.
    if (scatter) for (size_t i = 0; i < n; i++) {
        double best = -1.; D2 to = {{0., 0.}};
        for (int k = 0; k < 12; k++) {
            double x = phdice_from(&d, -0.5, 0.5) * spread[0], y = phdice_from(&d, -0.5, 0.5) * spread[1], near = MOST_D;
            for (size_t s = 0; s < spots.n; s++) near = least(near, hypot(spots.p[s].c[0] - x, spots.p[s].c[1] - y));
            if (near > best) { best = near; to = (D2){{x, y}}; }
        }
        PUSH(m, spots, to);
    }
    const double floor_ = f->floor.is ? f->floor.v : 0.;
    size_t count = settle ? 0 : n, next = 0; Ats ring = {0};
    // A ceiling is over it all: what is looked for is under that.
    double last = w.time, from = at.c[2] + 2.2; Mem step_, *few = &step_;
    // Into what is hollow, a chest or a bowl: only where its floor is seen from above, and nothing else holds them together.
    const double rim = hi.c[2] - 0.25 * size; double under = 0.;
    mem_open(few);
    const bool into = f->on.is && !scatter && !drop && top_of(few, &ground, f, at.c[0], at.c[1], most(from, at.c[2] + size * 4.)) < rim;
    mem_close(few);
    // A heap is poured into a ring that is then taken away, or big things would each roll off alone.
    if (pile && n >= 3 && !into) {
        double r = most(widest / 2., size * 0.55);
        for (int k = 0; k < 14; k++) {
            double a = (double)k / 14. * TAU_, half = r * tan(PI_ / 14.) * 1.1; Convexes *wall = FRESH(m, Convexes);
            PUSH(m, *wall, convex_block(m, d3(0., -half, -2.), d3(0.1, half, 60. * most(size, 0.1))));
            PhBody b = phbody_fixed(m, "ring", wall, (DPose){d3(at.c[0] + r * cos(a), at.c[1] + r * sin(a), at.c[2]), dq_exp(DUP(a))});
            b.friction = 0.02;
            PUSH(m, ring, phworld_add(&w, b));
        }
    }
    phworld_alone(&w, (pile || scatter) && count > 1);
    while (next < count && w.time < 60.) {
        for (int k = 0; k < 8 && next < count; k++) {
            const Taken *one = &AT(things, next % f->things.n); const PhThing *t = one->t; double reach = one->worn.far, x = 0., y = 0., low = MOST_D;
            if (drop) { if (next) { x = phdice_from(&d, -0.2, 0.2) * size; y = phdice_from(&d, -0.2, 0.2) * size; } }
            else if (scatter) { x = AT(spots, next).c[0]; y = spots.p[next].c[1]; }
            const Dq q = turned_by(f, &d); const D33 r = dq_mat(q); PhBody b = thing_body(m, t, t->name, DPOSE_HERE);
            for (size_t s = 0; s < t->shapes.n; s++) for (size_t p = 0; p < t->shapes.p[s].p.n; p++) low = least(low, ddot(r.r[2], dsub(t->shapes.p[s].p.p[p], t->heft.at)) - t->shapes.p[s].r);
            b.at.q = q;
            if (drop && !next) { DPose first = {at, q}; b.at.x = dpose_point(&first, t->heft.at); }
            else {
                static const double ROUND[5][2] = {{0., 0.}, {0.7, 0.}, {-0.7, 0.}, {0., 0.7}, {0., -0.7}};
                const double high = most(from, at.c[2] + reach * 4.); Ats near = {0}; bool falling = false; double heap_ = -MOST_D;
                mem_open(few);
                for (int go = 0; go < (into ? 24 : 1); go++) {
                    double worst = -MOST_D;
                    if (into) { x = phdice_from(&d, -0.5, 0.5) * most(hi.c[0] - lo.c[0] - reach, 0.); y = phdice_from(&d, -0.5, 0.5) * most(hi.c[1] - lo.c[1] - reach, 0.); }
                    // Nearer the middle more often, as a heap grows.
                    else if (pile) { double a = phdice_from(&d, 0., TAU_), r_ = 0.5 * sqrt(phdice_one(&d)) * most(1. - reach / most(widest, reach * 1.4) * 1.4, 0.); x = cos(a) * r_ * spread[0]; y = sin(a) * r_ * spread[1]; }
                    under = -MOST_D;
                    for (int o = 0; o < 5; o++) { const double z = top_of(few, &ground, f, at.c[0] + x + ROUND[o][0] * reach, at.c[1] + y + ROUND[o][1] * reach, high); under = most(under, z); worst = most(worst, z); }
                    if (!into || worst < rim) break;
                }
                x += at.c[0]; y += at.c[1];
                if (!ground.n && !f->floor.is) under = most(under, at.c[2]);
                // Over a table, from its top; into what is hollow, down in it.
                const double low_ = most(under, (f->on.is && !into) || drop ? at.c[2] : -MOST_D) - low + 0.1 * least(size, 0.04);
                b.at.x = d3(x, y, low_);
                for (size_t i = 0; i < who.n; i++) {
                    const PhBody *o = &AT(w.bodies, who.p[i].body);
                    if (!(hypot(o->at.x.c[0] - x, o->at.x.c[1] - y) < reach + AT(things, who.p[i].thing).worn.far)) continue;
                    PUSH(few, near, who.p[i].body);
                    heap_ = most(heap_, phbody_high(o));
                    falling = falling || o->v.c[2] < -0.4;
                }
                for (size_t i = 0; i < still.n; i++) PUSH(few, near, still.p[i]);
                // In the way of what still falls there: a moment later.
                bool wait = falling && w.time - last < 0.4;
                if (!wait) b.at.x.c[2] = lay(&w, &b, &one->worn, &near, most(low_, heap_ - low + 0.002), low_) + (scatter ? 0.01 : 0.04 * size);
                mem_close(few);
                if (wait) continue;
            }
            b.v = f->push.n ? f->push.p[0].b : D0;
            b.w = d3(in_radians(f->spin.c[0]), in_radians(f->spin.c[1]), in_radians(f->spin.c[2]));
            if (pile) b.damp = 0.5;
            PUSH(m, who, (Who){phworld_add(&w, b), next % f->things.n});
            phworld_wear(&w, w.bodies.n - 1, one->worn);
            next++;
            last = w.time;
        }
        settled(&w, &who, pile || scatter ? 6. : 0.);
        phworld_step(&w);
    }
    if (ring.n) {
        for (size_t i = 0, steps = place(0.5 / w.dt); i < steps; i++) { settled(&w, &who, 6.); phworld_step(&w); }
        for (size_t i = 0; i < ring.n; i++) w.bodies.p[ring.p[i]].gone = true;
        // It gives, and does not burst.
        for (size_t i = 0; i < who.n; i++) { phworld_wake(&w, who.p[i].body); w.bodies.p[who.p[i].body].damp = 4.; }
        last = w.time;
    }
    size_t broke = 0;
    if (f->breaks.is) {
        // Until none that is whole is still on its way.
        D3s went = {0}; const size_t all_ = who.n;
        SIZED(m, went, all_);
        for (bool any = true; any && w.time < 30.;) {
            for (size_t i = 0; i < all_; i++) went.p[i] = w.bodies.p[who.p[i].body].v;
            phworld_step(&w);
            any = false;
            for (size_t i = 0; i < all_; i++) {
                const size_t b = who.p[i].body; bool met = false;
                if (who.p[i].thing >= f->things.n || w.bodies.p[b].gone) continue;
                for (size_t t = 0; t < w.touches.n && !met; t++) if (w.touches.p[t].key[0] == b || w.touches.p[t].key[2] == b) for (size_t p = 0; p < w.touches.p[t].count; p++) met = met || w.touches.p[t].p[p].jn > 0.;
                if (met && dlen(went.p[i]) > f->breaks.v && broken_up(mem, m, &w, &who, &things, &kept, i, went.p[i], &made, &d, threads)) { broke++; continue; }
                any = any || (!w.bodies.p[b].asleep && w.bodies.p[b].at.x.c[2] > floor_ - 30.);
            }
        }
        last = w.time;
        if (!broke) PUSH(m, notes, rig_words(m, "nothing broke: none came down at %.1f m/s", f->breaks.v));
    }
    const bool heaped = ((pile || scatter) && count > 1) || broke;
    bool rests = rested(m, &w, &who, &things, last, heaped, held_by(who.n), floor_);
    const double settled_ = w.time; double high = -MOST_D; size_t lost = 0, off = 0;
    parted(&w, &who, &who);
    // One that was driven through the wall of another lies in it for good: it is taken out and let go of again.
    PhDepths deep = {0}; DPoses held = {0}, lay_ = {0}; bool shook = false, once_more = heaped;
    SIZED(m, held, who.n); SIZED(m, lay_, who.n);
#define LIE(to) for (size_t i = 0; i < who.n; i++) (to).p[i] = w.bodies.p[who.p[i].body].at
    LIE(held);
    for (int go = 0; go < 9; go++) {
        deep = phworld_depths(m, &w, 0.006);
        if (go == 8 || (!deep.n && !(once_more && shook))) break;
        LIE(lay_);
        w.gravity = DUP(-9.81);
        Whos some = who;
        if (deep.n) again(m, &w, &who, &things, &still, &deep, &d, go);
        else {
            // What was taken out changed what others lean on: do they hold still?
            once_more = false;
            some = shaken(m, &w, &who, &things, &held, 0.2);
            for (size_t i = 0; i < who.n; i++) { PhBody *b = &w.bodies.p[who.p[i].body]; b->asleep = true; b->v = b->w = D0; }
        }
        shook = deep.n > 0;
        rests = rested(m, &w, &some, &things, w.time, true, shook ? 0 : held_by(who.n), floor_) && rests;
        some = shaken(m, &w, &who, &things, &lay_, 0.03);
        parted(&w, &who, &some);
    }
    for (size_t i = 0; i < who.n; i++) {
        const PhBody *b = &w.bodies.p[who.p[i].body]; D3 x = b->at.x;
        if (b->gone) lost++; else high = most(high, phbody_high(b));
        off += (!into && x.c[2] < hi.c[2] - 0.02) || x.c[0] < lo.c[0] || x.c[0] > hi.c[0] || x.c[1] < lo.c[1] || x.c[1] > hi.c[1];
    }
    if (lost) PUSH(m, notes, rig_words(m, "%zu fell out of the level and are left out: put() a floor under them, or leave floor=0", lost));
    if (!rests) PUSH(m, notes, "some still rocked at the end and were stopped where they were");
    if (deep.n) {
        const PhDepth *x = &deep.p[0]; const char *in = w.bodies.p[x->b].name, *is = w.bodies.p[x->a].name; const D3 c = w.bodies.p[x->a].at.x;
        PUSH(m, notes, rig_words(m, "%zu still lie in another by more than 1/160 of their size, the worst %s in %s by %.1f mm at (%.3f, %.3f, %.3f): fewer of them, or wide=", deep.n, is, in, x->deep * 1e3, c.c[0], c.c[1], c.c[2]));
    }
    if (f->on.is && off) PUSH(m, notes, rig_words(m, "%zu of %zu fell off %s: fewer, or a smaller wide=", off, who.n, on));

    JsonOut o = json_out(mem, false);
    json_open(&o, '{');
    put_text(&o, "physics", word);
#define PUT_N put_whole(&o, "n", who.n - lost); put_real(&o, "seconds", phys_round(settled_, 100.))
#define PUT_OF json_key(&o, "of"); json_open(&o, '['); for (size_t i = 0; i < f->things.n; i++) json_say(&o, plain_text(m, f->things.p[i])); json_close(&o, ']')
    if (broke) put_whole(&o, "broke", broke);
    if (settle) {
        // Who went anywhere, the farthest first.
        Wents went = {0}, moved = {0};
        for (size_t k = 0; k < who.n; k++) PUSH(m, went, gone_from(&w.bodies.p[who.p[k].body].at, &before.p[k], k));
        went = farthest(m, went);
        for (size_t k = 0; k < went.n; k++) if (went.p[k].far > 0.02 || went.p[k].turned > 5.) PUSH(m, moved, went.p[k]);
#define PUT_FAR json_key(&o, "farthest"); json_open(&o, '['); for (size_t k = 0; k < moved.n && k < 6; k++) { const Stood *s = &all->p[loose.p[moved.p[k].of]]; put_went(&o, &moved.p[k], s->name, "from", s->p.at); } json_close(&o, ']')
        // Where "of" says nothing it is left out, and what was last stands in its place, as in the Rust.
        if (f->things.n) { PUT_OF; PUT_N; put_whole(&o, "moved", moved.n); if (moved.n) { PUT_FAR; } }
        else if (moved.n) { PUT_FAR; PUT_N; put_whole(&o, "moved", moved.n); }
        else { put_whole(&o, "moved", moved.n); PUT_N; }
    } else {
        PUT_OF;
        PUT_N;
        if (high > -MOST_D) put_real(&o, "top", phys_round(high, 1000.));
    }
    Words once = {0};
    // In order and each once.
    for (size_t i = 0; i < unknown.n; i++) {
        size_t to = 0;
        while (to < once.n && by_words(once.p[to], unknown.p[i]) < 0) to++;
        if (to < once.n && !by_words(once.p[to], unknown.p[i])) continue;
        PUSH(m, once, unknown.p[i]);
        for (size_t k = once.n - 1; k > to; k--) once.p[k] = once.p[k - 1];
        once.p[to] = unknown.p[i];
    }
    if (once.n) {
        const char *of = once.p[0];
        for (size_t i = 1; i < once.n; i++) of = rig_words(m, "%s, %s", of, once.p[i]);
        PUSH(m, notes, rig_words(m, "%s says no stuff%s: weighed as %s kg/m3. made_of= or mass= says better", of, phys_painted(of), solid_real(m, phys_UNKNOWN.density)));
    }
    if (notes.n) { json_key(&o, "notes"); json_open(&o, '['); for (size_t i = 0; i < notes.n; i++) json_say(&o, notes.p[i]); json_close(&o, ']'); }
    json_close(&o, '}');
    *out = written(mem, &o);
    Flags left_out = {0}; SIZED(m, left_out, all->n); FILL(left_out, 0);
    for (size_t k = 0; k < who.n; k++) {
        const PhBody *b = &w.bodies.p[who.p[k].body]; const Taken *t = &AT(things, who.p[k].thing); D3 x = dpose_point(&b->at, dmul(t->t->heft.at, -1.)), rot = dq_degrees(b->at.q);
        for (int c = 0; c < 3; c++) { x.c[c] = phys_round(x.c[c], 1e4); rot.c[c] = phys_round(rot.c[c], 1e3); }
        if (settle) { Stood *s = &all->p[loose.p[k]]; s->p.at = x; s->p.rot = rot; left_out.p[loose.p[k]] = b->gone; }
        else if (!b->gone) {
            RPlaced p = {.mesh = {t->a->name, strlen(t->a->name)}, .at = x, .rot = rot, .kind = f->kind, .props = {.kind = JSON_OBJECT}, .span = f->span};
            PUSH(mem, *all, (Stood){p, t->a->name, t->a, false});
        }
    }
    if (settle) { size_t left = 0; for (size_t i = 0; i < left_out.n; i++) if (!left_out.p[i]) all->p[left++] = all->p[i]; all->n = left; }
    return true;
}
bool phys_level(Mem *m, RPlaceds placed, RFalls falls, const PhShop *shop, unsigned threads, PhLevel *out, PhWrong *w) {
    Stoods all = {0};
    *out = (PhLevel){0};
    if (!falls.n) { for (size_t i = 0; i < placed.n; i++) PUSH(m, out->placed, placed.p[i]); return true; }
    for (size_t i = 0; i < placed.n; i++) {
        const char *n = plain_text(m, placed.p[i].mesh); const PhAsset *a = shop->built ? shop->built(shop->of, n) : NULL;
        if (a) PUSH(m, all, (Stood){placed.p[i], n, a, a->level});
    }
    for (size_t i = 0; i < falls.n; i++) {
        Mem own; Json said = {0}; mem_open(&own);
        bool is = fall(m, &own, &falls.p[i], &all, shop, threads, &said, w);
        mem_close(&own);
        if (!is) return false;
        PUSH(m, out->said, said);
    }
    for (size_t i = 0; i < all.n; i++) PUSH(m, out->placed, all.p[i].p);
    return true;
}
Json phys_holds(Mem *mem, RPlaceds placed, const PhShop *shop, double seconds, unsigned threads) {
    Mem own_, *m = &own_; mem_open(m);
    World w = phworld_new(m, threads); Whos who = {0}; DPoses before = {0}; Wents went = {0}, moved = {0}; Takens kept = {0}, things = {0}; PhMade plain = {0};
    double small = MOST_D, thin_ = MOST_D;
    // As they are let go of, each by its own skin: what lies in a chest is not lifted by the hull of the chest.
    for (size_t i = 0; i < placed.n; i++) {
        const RPlaced *p = &placed.p[i]; const char *n = plain_text(m, p->mesh); const PhAsset *a = shop->built ? shop->built(shop->of, n) : NULL; const DPose at = stands_at(p);
        if (!a) continue;
        const Taken t = taken(m, &kept, a, &plain, a->level, threads);
        if (a->level && !t.worn.skin) continue;
        PhBody one = thing_body(m, t.t, n, at);
        if (a->level) one.mass = 0.;
        const size_t b = phworld_add(&w, one);
        if (t.worn.skin) phworld_wear(&w, b, t.worn);
        if (a->level) continue;
        small = least(small, dlen(dsub(t.t->hi, t.t->lo)));
        if (!t.worn.full && t.worn.skin) thin_ = least(thin_, t.skin->thin);
        PUSH(m, things, t);
        PUSH(m, who, (Who){b, things.n - 1});
        PUSH(m, before, w.bodies.p[b].at);
    }
    lying(&w, small, thin_);
    weigh_in(&w, &who);
    for (size_t i = 0; i < who.n; i++) w.bodies.p[who.p[i].body].damp = 4.;
    const bool quiet = phworld_settle(&w, seconds);
    size_t k = 0;
    for (size_t i = 0; i < placed.n && k < who.n; i++) {
        const RPlaced *p = &placed.p[i]; const PhAsset *a = shop->built ? shop->built(shop->of, plain_text(m, p->mesh)) : NULL;
        if (!a || a->level) continue;
        const Went g = gone_from(&AT(w.bodies, who.p[k].body).at, &before.p[k], i);
        // A coin that turned a little is no level that falls down.
        if (g.far > 0.02 || (g.turned > 6. && in_radians(g.turned) * AT(things, k).worn.far > 0.005)) PUSH(m, went, g);
        k++;
    }
    moved = farthest(m, went);
    JsonOut o = json_out(mem, false);
    json_open(&o, '{');
    put_bool(&o, "holds", !moved.n); put_whole(&o, "things", who.n); put_whole(&o, "moved", moved.n);
    if (!quiet) put_real(&o, "still_moving_after_s", seconds);
    if (moved.n) {
        json_key(&o, "farthest"); json_open(&o, '[');
        for (size_t k = 0; k < moved.n && k < 8; k++) put_went(&o, &moved.p[k], plain_text(m, placed.p[moved.p[k].of].mesh), "at", placed.p[moved.p[k].of].at);
        json_close(&o, ']');
        put_text(&o, "fix", "physics.settle() leaves them where they come to rest");
    }
    json_close(&o, '}');
    mem_close(m);
    return written(mem, &o);
}
const char *phys_name_of(const World *w, size_t i, Words ground) {
    if (i == PH_FLOOR) return "floor";
    if (i > PH_FLOOR) return i - PH_FLOOR - 1 < ground.n ? ground.p[i - PH_FLOOR - 1] : "ground";
    return AT(w->bodies, i).name;
}
