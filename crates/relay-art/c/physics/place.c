// src/physics/place.rs in C.
#include "physics/work.h"

typedef struct { RPlaced p; const char *name; const PhAsset *a; bool level; } Stood;
LIST(Stood, Stoods);
typedef struct { size_t body, thing; } Who;
LIST(Who, Whos);
typedef struct { double far, turned; size_t of; } Went;
LIST(Went, Wents);
typedef struct { const PhAsset *a; const PhThing *t; } Taken;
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
/// How low a body may be where it is, over some others, without being in any: poured, not thrown.
static double lay(World *w, const PhBody *b, const Ats *near, double low_) {
    double low = b->at.x.c[2] - phbody_low(b), over = -MOST_D;
    for (size_t i = 0; i < near->n; i++) over = most(over, phbody_high(&AT(w->bodies, near->p[i])));
    over = over + low + 0.002;
    if (over <= low_) return low_;
    PhBody o = *b;
    o.at = (DPose){d3(b->at.x.c[0], b->at.x.c[1], over), b->at.q};
    size_t i = phworld_add(w, o); double step = phbody_far(b) * 0.2, z = over, free = 0., met = step;
    // Over nothing at all it would be felt for down to the last number there is (the Rust never comes back): it is left there, and is lost.
    if (!(over - low_ < step * 1e6)) { w->bodies.n--; return low_; }
#define CLEAR(to) ({ w->bodies.p[i].at.x.c[2] = (to); phworld_sunk(w, i, near) <= 0.; })
    while (z > low_ && CLEAR(z - step)) z -= step;
    for (int k = 0; k < 5; k++) { double half = (free + met) / 2.; if (CLEAR(z - half)) free = half; else met = half; }
    w->bodies.n--;
    return most(z - free, low_);
}
/// Things put into each other or into the ground lifted out before they are let go, or they would burst apart: each up until it is clear, the
/// lowest first.
static void lift(Mem *m, World *w, const Whos *who, Words *notes) {
    Keyeds k = {0}, spare = {0}; Ats set = {0}; size_t raised = 0;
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

static bool fall(Mem *mem, Mem *m, const RFall *f, Stoods *all, const PhShop *shop, unsigned threads, Json *out, PhWrong *wrong) {
#define NO(why, fix) do { phys_wrong(wrong, f->span, why, fix); return false; } while (0)
    static const char *const WORDS[] = {"drop", "pile", "scatter", "settle"};
    bool drop = f->how == FALL_HOW_DROP, pile = f->how == FALL_HOW_PILE, scatter = f->how == FALL_HOW_SCATTER, settle = f->how == FALL_HOW_SETTLE;
    const char *word = drop ? WORDS[0] : pile ? WORDS[1] : scatter ? WORDS[2] : WORDS[3]; Takens things = {0}; PhThings kept = {0}; PhMade made = phys_made(m, &f->made), plain = {0}; Words notes = {0}, unknown = {0};
    for (size_t i = 0; i < f->things.n; i++) {
        const char *n = plain_text(m, f->things.p[i]); const PhAsset *a = shop->built ? shop->built(shop->of, n) : NULL;
        if (!a) NO(rig_words(mem, "physics.%s() of %s, which the recipe does not build", word, rig_quoted(m, n)), "give it an asset of this recipe that ends with .done()");
        const PhThing *t = thing_kept(m, &kept, a, &made, false, threads);
        if (!t->shapes.n) NO(rig_words(mem, "%s has no shape to fall with", n), "give the asset a part");
        PUSH(m, things, (Taken){a, t});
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
    // What stands still under and round it, near enough to be met.
    double widest = most(spread[0], spread[1]), far = 3. + widest / 2. + size; Lands ground = {0};
    for (size_t i = 0; i < all->n; i++) {
        const Stood *s = &all->p[i];
        if (is_loose.p[i]) continue;
        DPose stood = stands_at(&s->p); D3 c = dpose_point(&stood, dmul(dadd(wide(s->a->lo), wide(s->a->hi)), 0.5)); double half = dlen(dsub(wide(s->a->hi), wide(s->a->lo))) / 2.;
        if (!settle && hypot(c.c[0] - at.c[0], c.c[1] - at.c[1]) > far + half) continue;
        PhGround *g = FRESH(m, PhGround);
        *g = terrain_new(m, phys_soup(m, s->a->mesh, &stood));
        PUSH(m, ground, (Land_){i, g});
        const PhThing *t = thing_kept(m, &kept, s->a, &plain, false, threads);
        PUSH(m, w.ground, (PhLand){g, t->stuff.friction, t->stuff.bounce});
    }
    PhDice d = {f->seed * 0x9E3779B9ull + 17}; Whos who = {0}; DPoses before = {0};
    if (settle) {
        for (size_t k = 0; k < loose.n; k++) {
            const Stood *s = &all->p[loose.p[k]]; const PhThing *t = thing_kept(m, &kept, s->a, &made, false, threads);
            for (size_t u = 0; u < t->unknown.n; u++) PUSH(m, unknown, t->unknown.p[u]);
            PhBody b = thing_body(m, t, s->name, stands_at(&s->p));
            PUSH(m, before, b.at);
            for (size_t p = 0; p < f->push.n; p++) if (same_text(f->push.p[p].a, s->name)) b.v = f->push.p[p].b;
            PUSH(m, things, (Taken){s->a, t});
            PUSH(m, who, (Who){phworld_add(&w, b), things.n - 1});
        }
        for (size_t p = 0; p < f->push.n; p++) {
            bool is = false;
            for (size_t k = 0; k < loose.n && !is; k++) is = same_text(f->push.p[p].a, all->p[loose.p[k]].name);
            if (!is) NO(rig_words(mem, "physics.settle() pushes %s, which is not among what it lets go of", rig_quoted(m, plain_text(m, f->push.p[p].a))), "push= is {placed asset: (x, y, z) metres a second}");
        }
        // What was put a hair into what it stands on is let out of it gently; what is deep is said.
        lift(m, &w, &who, &notes);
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
    size_t count = settle ? 0 : n, next = 0, quiet = 0; Ats ring = {0};
    // A heap is poured into a ring that is then taken away, or big things would each roll off alone.
    if (pile && n >= 3) {
        double r = most(widest / 2., size * 0.55);
        for (int k = 0; k < 14; k++) {
            double a = (double)k / 14. * TAU_, half = r * tan(PI_ / 14.) * 1.1; Convexes *wall = FRESH(m, Convexes);
            PUSH(m, *wall, convex_block(m, d3(0., -half, -2.), d3(0.1, half, 60. * most(size, 0.1))));
            PhBody b = phbody_fixed(m, "ring", wall, (DPose){d3(at.c[0] + r * cos(a), at.c[1] + r * sin(a), at.c[2]), dq_exp(DUP(a))});
            b.friction = 0.02;
            PUSH(m, ring, phworld_add(&w, b));
        }
    }
    // A ceiling is over it all: what is looked for is under that.
    double last = w.time, from = at.c[2] + 2.2; Mem step_, *few = &step_;
    while (next < count && w.time < 60.) {
        for (int k = 0; k < 3 && next < count; k++) {
            const PhThing *t = AT(things, next % f->things.n).t; double reach = 0., x = 0., y = 0., low = MOST_D;
            for (size_t s = 0; s < t->shapes.n; s++) reach = most(reach, dlen(dsub(t->shapes.p[s].middle, t->heft.at)) + t->shapes.p[s].reach);
            if (drop) { if (next) { x = phdice_from(&d, -0.2, 0.2) * size; y = phdice_from(&d, -0.2, 0.2) * size; } }
            else if (scatter) { x = AT(spots, next).c[0]; y = spots.p[next].c[1]; }
            // Nearer the middle more often, as a heap grows.
            else { double a = phdice_from(&d, 0., TAU_), r = 0.5 * sqrt(phdice_one(&d)) * most(1. - reach / most(widest, reach * 1.4) * 1.4, 0.); x = cos(a) * r * spread[0]; y = sin(a) * r * spread[1]; }
            Dq q = turned_by(f, &d); D33 r = dq_mat(q);
            for (size_t s = 0; s < t->shapes.n; s++) for (size_t p = 0; p < t->shapes.p[s].p.n; p++) low = least(low, ddot(r.r[2], dsub(t->shapes.p[s].p.p[p], t->heft.at)) - t->shapes.p[s].r);
            x = at.c[0] + x; y = at.c[1] + y;
            PhBody b = thing_body(m, t, t->name, DPOSE_HERE);
            b.at.q = q;
            if (drop && !next) { DPose first = {at, q}; b.at.x = dpose_point(&first, t->heft.at); }
            else {
                static const double ROUND[5][2] = {{0., 0.}, {0.7, 0.}, {-0.7, 0.}, {0., 0.7}, {0., -0.7}};
                double under = -MOST_D, high = most(from, at.c[2] + reach * 4.);
                mem_open(few);
                for (int o = 0; o < 5; o++) under = most(under, top_of(few, &ground, f, x + ROUND[o][0] * reach, y + ROUND[o][1] * reach, high));
                if (!ground.n && !f->floor.is) under = most(under, at.c[2]);
                double low_ = most(under, f->on.is || drop ? at.c[2] : -MOST_D) - low + 0.004; Ats near = {0}; bool falls = false;
                b.at.x = d3(x, y, low_);
                for (size_t i = 0; i < who.n; i++) {
                    const PhBody *o = &AT(w.bodies, who.p[i].body);
                    if (!(hypot(o->at.x.c[0] - x, o->at.x.c[1] - y) < reach + phbody_far(o))) continue;
                    PUSH(few, near, who.p[i].body);
                    falls = falls || o->v.c[2] < -0.4;
                }
                // In the way of what still falls there: a moment later.
                bool wait = falls && w.time - last < 0.4;
                if (!wait) b.at.x.c[2] = lay(&w, &b, &near, low_) + (scatter ? 0.01 : 0.04 * size);
                mem_close(few);
                if (wait) continue;
            }
            b.v = f->push.n ? f->push.p[0].b : D0;
            b.w = d3(in_radians(f->spin.c[0]), in_radians(f->spin.c[1]), in_radians(f->spin.c[2]));
            if (pile) b.damp = 0.5;
            PUSH(m, who, (Who){phworld_add(&w, b), next % f->things.n});
            next++;
            last = w.time;
        }
        phworld_step(&w);
    }
    if (ring.n) {
        for (size_t i = 0, steps = place(1.2 / w.dt); i < steps; i++) phworld_step(&w);
        for (size_t i = 0; i < ring.n; i++) w.bodies.p[ring.p[i]].gone = true;
        // It gives, and does not burst.
        for (size_t i = 0; i < who.n; i++) { phworld_wake(&w, who.p[i].body); w.bodies.p[who.p[i].body].damp = 2.; }
        last = w.time;
    }
    // Until all is at rest; what rocks on and on is held back more and more.
    double end = w.time + 25.;
    while (!phworld_rests(&w) && w.time < end) {
        phworld_step(&w);
        quiet++;
        if (w.time - last > 2. && quiet % 30 == 0) for (size_t i = 0; i < who.n; i++) { PhBody *b = &w.bodies.p[who.p[i].body]; b->damp = most(b->damp * 1.3, 0.1); }
        // Off the edge of the world.
        for (size_t i = 0; i < who.n; i++) { PhBody *b = &w.bodies.p[who.p[i].body]; if (b->at.x.c[2] < (f->floor.is ? f->floor.v : 0.) - 30.) b->gone = true; }
    }
    bool rests = phworld_rests(&w);
    // Weight has pressed them a hair into each other: hardly heavy for a moment, they part.
    w.gravity = dmul(w.gravity, 0.04);
    w.sleeps = false;
    for (size_t i = 0; i < who.n; i++) { PhBody *b = &w.bodies.p[who.p[i].body]; b->asleep = false; b->damp = 25.; b->v = b->w = D0; }
    double settled = w.time, high = -MOST_D; size_t lost = 0, off = 0;
    for (int i = 0; i < 40; i++) phworld_step(&w);
    for (size_t i = 0; i < who.n; i++) {
        const PhBody *b = &w.bodies.p[who.p[i].body]; D3 x = b->at.x;
        if (b->gone) lost++; else high = most(high, phbody_high(b));
        off += x.c[2] < hi.c[2] - 0.02 || x.c[0] < lo.c[0] || x.c[0] > hi.c[0] || x.c[1] < lo.c[1] || x.c[1] > hi.c[1];
    }
    if (lost) PUSH(m, notes, rig_words(m, "%zu fell out of the level and are left out: put() a floor under them, or leave floor=0", lost));
    if (!rests) PUSH(m, notes, "some still rocked after 25 s and were stopped where they were");
    if (f->on.is && off) PUSH(m, notes, rig_words(m, "%zu of %zu fell off %s: fewer, or a smaller wide=", off, who.n, on));

    JsonOut o = json_out(mem, false);
    json_open(&o, '{');
    put_text(&o, "physics", word);
#define PUT_N put_whole(&o, "n", who.n - lost); put_real(&o, "seconds", phys_round(settled, 100.))
#define PUT_OF json_key(&o, "of"); json_open(&o, '['); for (size_t i = 0; i < f->things.n; i++) json_say(&o, plain_text(m, f->things.p[i])); json_close(&o, ']')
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
    World w = phworld_new(m, threads); Whos who = {0}; DPoses before = {0}; Wents went = {0}, moved = {0}; PhThings kept = {0}; PhMade plain = {0};
    for (size_t i = 0; i < placed.n; i++) {
        const RPlaced *p = &placed.p[i]; const char *n = plain_text(m, p->mesh); const PhAsset *a = shop->built ? shop->built(shop->of, n) : NULL; DPose at = stands_at(p);
        if (!a) continue;
        if (a->level) { PhGround *g = FRESH(m, PhGround); *g = terrain_new(m, phys_soup(m, a->mesh, &at)); PUSH(m, w.ground, (PhLand){g, 0.6, 0.1}); continue; }
        size_t b = phworld_add(&w, thing_body(m, thing_kept(m, &kept, a, &plain, false, threads), n, at));
        PUSH(m, who, (Who){b, i});
        PUSH(m, before, w.bodies.p[b].at);
    }
    bool quiet = phworld_settle(&w, seconds);
    for (size_t k = 0; k < who.n; k++) { Went g = gone_from(&AT(w.bodies, who.p[k].body).at, &before.p[k], who.p[k].thing); if (g.far > 0.02 || g.turned > 6.) PUSH(m, went, g); }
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
