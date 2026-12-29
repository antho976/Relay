// How the pieces come to lie: let go one step after another in a world of their own (c/physics), until each step rests. What is built comes
// down into its place, and what opens turns; neither falls.
#include "physics/work.h"
#include "stages/stages.h"

typedef struct { uint64_t s; } Drawn;
static double toss(Drawn *d) {
    uint64_t z = d->s += 0x9E3779B97F4A7C15u;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
    z = (z ^ z >> 27) * 0x94D049BB133111EBu;
    return (double)((z ^ z >> 31) >> 11) / 9007199254740992.;
}
static double about(Drawn *d) { const double t = toss(d); return t * 2. - 1.; }
static D3 any_way(Drawn *d) { const double x = about(d), y = about(d), z = about(d); return d3(x, y, z); }
static const StagesPose HERE = {{{0., 0., 0.}}, {0., 0., 0., 1.}, 1.}, NONE = {{{0., 0., 0.}}, {0., 0., 0., 1.}, 0.};
static double eased(double t) { t = within(t, 0., 1.); return t * t * (3. - 2. * t); }
static D3 middle(const StagesBit *b) { return dmul(dadd(wide(b->lo), wide(b->hi)), 0.5); }
static void framed(Mem *m, StagesMoves *out, const StagesPoses *now) { for (size_t i = 0; i < now->n; i++) PUSH(m, out->poses, now->p[i]); out->frames++; }

// ---- what comes to its place
static void built(Mem *m, const StagesHow *how, const StagesBits *bits, StagesMoves *out) {
    Drawn d = {how->seed + 5};
    StagesPoses now = {0};
    Reals from = {0};
    const size_t each = place(out->fps * 1.3), one = place(out->fps * 0.45);
    for (size_t i = 0; i < bits->all.n; i++) {
        const StagesBit *b = &bits->all.p[i];
        // The low ones of a step first.
        const double up = ((double)b->lo.c[2] - (double)bits->lo.c[2]) / most((double)(bits->hi.c[2] - bits->lo.c[2]), 1e-6), t = toss(&d);
        PUSH(m, from, ((double)(b->when - 1) + within(up * 0.45 + t * 0.2, 0., 0.62)) * (double)each);
        PUSH(m, now, NONE);
    }
    for (size_t f = 0; f <= each * (how->steps + 1); f++) {
        for (size_t i = 0; i < now.n; i++) {
            const double t = eased(((double)f - from.p[i]) / (double)one);
            const uint32_t until = bits->all.p[i].until;
            now.p[i] = HERE;
            now.p[i].size = (double)f <= from.p[i] ? 0. : least(0.35 + t * 1.3, 1.);
            now.p[i].x = d3(0., 0., (1. - t) * bits->size * (until ? -0.02 : 0.16));
            if (until) { const double left = (double)(until * each) - (double)f; now.p[i].size *= within(left / (double)(one / 2 + 1), 0., 1.); }
        }
        framed(m, out, &now);
        if (f % each == 0 && f / each <= how->steps + 1 && f / each < STAGES_MOST + 2) out->ends[f / each] = f;
    }
}
static void opened(Mem *m, const StagesHow *how, const StagesBits *bits, StagesMoves *out) {
    const size_t all = place(out->fps * 1.2);
    const D3 way = dlen(how->axis) > 1e-9 ? dmul(how->axis, 1. / dlen(how->axis)) : d3(0., 0., 1.);
    for (size_t f = 0; f <= all; f++) {
        StagesPoses now = {0};
        const double t = (double)f / (double)all, much = eased(t) + (how->turn != 0. ? 0.04 * sin(t * PI_) * sin(t * 9.) : 0.), half = in_radians(how->turn * much) / 2.;
        for (size_t i = 0; i < bits->all.n; i++) {
            const StagesBit *b = &bits->all.p[i];
            StagesPose p = HERE;
            if (b->when != STAGES_STAYS) {
                const Dq q = {{way.c[0] * sin(half), way.c[1] * sin(half), way.c[2] * sin(half), cos(half)}};
                const D3 c = middle(b), arm = dsub(c, how->at);
                memcpy(p.q, q.c, sizeof p.q);
                p.x = dadd(dsub(dq_turn(q, arm), arm), dmul(how->slide, much));
            }
            PUSH(m, now, p);
        }
        framed(m, out, &now);
    }
    out->ends[1] = out->frames - 1;
}

// ---- what falls
/// Metal is seen in the shape it has at each step (`metal`), and by itself only once it falls.
static bool shaped(const StagesHow *how, const StagesBit *b) { return how->kind == STAGES_DAMAGE && how->steps > 1 && b->is == STAGES_METAL && b->when <= how->steps; }
typedef struct { size_t a, b; } Two;
LIST(Two, Twos);
typedef struct { const PhThing *t; D3 mid; double mass; bool free; } Falling;
LIST(Falling, Fallings);
/// A hair smaller than it is, so what stood wall to wall is not wedged.
static Mesh smaller(Mem *m, const StagesBit *b, double by) {
    Mesh o = mesh_copy(m, &b->mesh);
    const V3 mid = lerp(b->lo, b->hi, 0.5f);
    for (int k = 0; k < 3; k++) {
        const float e = b->hi.c[k] - b->lo.c[k], s = e > 1e-9f ? mostf(1.f - 2.f * (float)by / e, 0.8f) : 1.f;
        for (size_t i = 0; i < o.at.n; i++) o.at.p[i].c[k] = mid.c[k] + (o.at.p[i].c[k] - mid.c[k]) * s;
    }
    return o;
}
static void unpassed(World *w, Twos *near) {
    size_t kept = 0;
    bool less = false;
    for (size_t i = 0; i < near->n; i++) {
        const PhBody *a = &AT(w->bodies, near->p[i].a), *b = &AT(w->bodies, near->p[i].b);
        bool off = false;
        for (int k = 0; k < 3; k++) off |= a->lo.c[k] > b->hi.c[k] || b->lo.c[k] > a->hi.c[k];
        if (off) less = true; else near->p[kept++] = near->p[i];
    }
    near->n = kept;
    if (!less) return;
    w->apart.n = 0;
    for (size_t i = 0; i < near->n; i++) phworld_pass(w, near->p[i].a, near->p[i].b);
}
static void fallen(Mem *m, const StagesOf *of, const StagesHow *how, const StagesBits *bits, StagesMoves *out) {
    Mem own;
    mem_open(&own);
    Drawn d = {how->seed + 11};
    const size_t every = 5;
    World w = phworld_new(&own, of->threads);
    w.has_floor = true;
    w.floor = (double)bits->lo.c[2];
    w.dt = 1. / (out->fps * (double)every);
    w.floor_friction = most(w.floor_friction, 0.7);
    Words mats = {0};
    Fallings all = {0};
    StagesPoses now = {0};
    Reals born = {0};
    for (size_t i = 0; i < of->mats.n; i++) PUSH(&own, mats, of->mats.p[i]);
    const D3 heart = dmul(dadd(wide(bits->lo), wide(bits->hi)), 0.5);
    // The world keeps where it lies: one made in the loop would be gone with its round.
    static const Convexes none = {0};
    for (size_t i = 0; i < bits->all.n; i++) {
        const StagesBit *b = &bits->all.p[i];
        PUSH(&own, now, b->dust || shaped(how, b) ? NONE : HERE);
        PUSH(&own, born, 0.);
        Falling f = {.mid = middle(b)};
        if (!b->dust && faces_of(&b->mesh)) {
            const Mesh less = smaller(&own, b, least(bits->size * 0.004, 0.02));
            f.t = thing_new(&own, "bit", &less, mats, &(PhMade){0}, b->when > how->steps ? 3 : 1, of->threads);
        }
        PhBody body = f.t && f.t->heft.mass > 0. && f.t->shapes.n ? thing_body(&own, f.t, "bit", DPOSE_HERE) : phbody_fixed(&own, "none", &none, DPOSE_HERE);
        f.free = body.mass > 0.;
        f.mass = body.mass;
        body.mass = 0.;
        body.tag = (uint32_t)i;
        // Its middle of weight is where the body is; the mesh lies in the whole one's space.
        if (f.free) body.at = (DPose){f.t->heft.at, DQ_STILL};
        PUSH(&own, all, f);
        (void)phworld_add(&w, body);
    }
    framed(m, out, &now);
    Twos near = {0};
    // A state asks for no more than what led to it.
    for (uint32_t s = 1; s <= how->step; s++) {
        size_t loose = 0;
        for (size_t i = 0; i < all.n; i++) {
            const StagesBit *b = &bits->all.p[i];
            if (b->when != s) continue;
            if (b->dust) { const double t = toss(&d); born.p[i] = (double)out->frames + (0.35 + t * 0.9) * out->fps; continue; }
            Falling *f = &all.p[i];
            if (!f->free) { now.p[i] = NONE; continue; }
            PhBody *o = &AT(w.bodies, i);
            loose++;
            o->mass = f->mass;
            D3 way = dsub(f->mid, heart);
            way.c[2] *= 0.25;
            const double far = dlen(dsub(f->mid, how->at)) / bits->size, hard = sqrt(9.81 * bits->size) * 0.17 * exp(-1.6 * far) * how->much;
            const D3 turn = any_way(&d), off = any_way(&d);
            if (dlen(way) > 1e-9) way = dmul(way, 1. / dlen(way));
            o->v = dadd(dmul(way, hard), dmul(off, hard * 0.35));
            o->w = dmul(turn, 1.6 / most(sqrt(bits->size), 0.4) * (0.35 + exp(-2. * far)));
            // What stands in it by design it passes until it is clear of it.
            for (size_t k = 0; k < all.n; k++) {
                if (k == i || (bits->all.p[k].when == s && k < i) || bits->all.p[k].when < s || !all.p[k].free) continue;
                bool off_ = false;
                for (int c = 0; c < 3; c++) off_ |= bits->all.p[k].lo.c[c] > b->hi.c[c] || b->lo.c[c] > bits->all.p[k].hi.c[c];
                if (off_) continue;
                Ats one = {0};
                PUSH(&own, one, k);
                if (phworld_sunk(&w, i, &one) > least(0.004, bits->size * 0.003)) { PUSH(&own, near, ((Two){i, k})); phworld_pass(&w, i, k); }
            }
        }
        for (size_t i = 0; i < w.bodies.n; i++) phworld_wake(&w, i);
        const size_t most_ = place(out->fps * (loose ? 3.6 : 0.3)), began = out->frames;
        size_t quiet = 0;
        for (size_t f = 0; f < most_; f++) {
            for (size_t k = 0; k < every; k++) phworld_step(&w);
            unpassed(&w, &near);
            for (size_t i = 0; i < all.n; i++) {
                const StagesBit *b = &bits->all.p[i];
                const PhBody *o = &w.bodies.p[i];
                if (b->dust && b->when == s) { const double t = ((double)out->frames - born.p[i]) / 4.; if (t > 0.) { now.p[i] = HERE; now.p[i].size = within(t, 0.05, 1.); } }
                // What goes next has come loose: it hangs askew by a hair.
                if (!b->dust && b->when == s + 1 && how->steps > 1 && how->kind == STAGES_DAMAGE && !shaped(how, b)) {
                    const double t = eased((double)(f + 1) / 5.), by = within(bits->size * 0.0035, 0.0012, 0.03);
                    D3 out_ = dsub(all.p[i].mid, heart);
                    if (dlen(out_) > 1e-9) out_ = dmul(out_, by / dlen(out_));
                    const uint64_t z = (i + 1) * 0x9E3779B97F4A7C15u ^ how->seed;
                    const double lean = 0.010 * ((double)(z >> 40 & 1023) / 511.5 - 1.), lean2 = 0.010 * ((double)(z >> 20 & 1023) / 511.5 - 1.);
                    now.p[i].x = dmul(out_, t);
                    const Dq q = dq_norm((Dq){{lean * t, lean2 * t, lean * t * 0.5, 1.}});
                    memcpy(now.p[i].q, q.c, sizeof q.c);
                }
                if (b->dust || b->when > s || !all.p[i].free) continue;
                now.p[i].size = 1.;
                const D3 arm = dsub(all.p[i].mid, all.p[i].t->heft.at);
                now.p[i].x = dsub(dpose_point(&o->at, arm), all.p[i].mid);
                memcpy(now.p[i].q, o->at.q.c, sizeof now.p[i].q);
            }
            framed(m, out, &now);
            if (f > most_ / 3) for (size_t i = 0; i < w.bodies.n; i++) w.bodies.p[i].damp = least(most(w.bodies.p[i].damp, 0.1) * 1.08, 12.);
            // Still to the eye is still: where it was a quarter of a second ago.
            const size_t ago = 8, last = out->frames - 1;
            bool still = f > ago;
            for (size_t i = 0; still && i < all.n; i++) {
                const StagesPose *p = &AT(out->poses, last * all.n + i), *q = &AT(out->poses, (last - ago) * all.n + i);
                double turn = 0.;
                for (int c = 0; c < 4; c++) turn += fabs(p->q[c] - q->q[c]);
                still = dlen(dsub(p->x, q->x)) < bits->size * 0.002 && turn < 0.02 && p->size == q->size;
            }
            quiet = phworld_rests(&w) || still ? quiet + 1 : 0;
            if (quiet > place(out->fps * 0.12) && (double)(out->frames - began) > out->fps * 1.2) break;
        }
        for (size_t i = 0; i < w.bodies.n; i++) { PhBody *o = &w.bodies.p[i]; o->v = o->w = D0; o->damp = 0.; }
        out->ends[s] = out->frames - 1;
    }
    mem_close(&own);
}

void stages_falls(Mem *m, const StagesOf *of, const StagesHow *how, const StagesBits *bits, StagesMoves *out) {
    *out = (StagesMoves){.fps = 30., .bits = bits->all.n};
    if (!bits->all.n) return;
    if (how->kind == STAGES_BUILD) built(m, how, bits, out);
    else if (how->kind == STAGES_OPEN) opened(m, how, bits, out);
    else fallen(m, of, how, bits, out);
}
