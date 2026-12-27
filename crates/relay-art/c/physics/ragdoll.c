// src/physics/ragdoll.rs in C.
#include "physics/work.h"

/// What a joint can hold against, newton metres, of a person of 75 kg.
static double strength(const char *plain) {
    static const struct { const char *of; double is; } ALL[] = {{"spine", 220.}, {"neck", 35.}, {"head", 25.}, {"upperarm", 75.}, {"lowerarm", 55.}, {"hand", 12.}, {"thigh", 230.}, {"calf", 190.}, {"foot", 110.}};
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (starts(plain, ALL[i].of)) return ALL[i].is;
    return 60.;
}
/// How far a joint of one that goes down folds, the way it bends.
static double folds(const char *plain) {
    static const struct { const char *of; double is; } ALL[] = {{"calf", 0.8}, {"thigh", 0.5}, {"lowerarm", 0.7}, {"spine_01", 0.12}, {"spine_02", 0.12}, {"spine_03", 0.12}, {"spine_04", 0.12}, {"spine_05", 0.12}, {"neck_01", 0.25}};
    size_t n = strlen(plain);
    while (n > 1 && !memcmp(plain + n - 2, "_l", 2)) n -= 2;
    while (n > 1 && !memcmp(plain + n - 2, "_r", 2)) n -= 2;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (n == strlen(ALL[i].of) && !memcmp(plain, ALL[i].of, n)) return ALL[i].is;
    return 0.;
}
typedef struct { size_t joint, up, limb; double strong; } Muscle;
LIST(Muscle, Muscles);
typedef struct { Mem *m; const Figure *f; Limbs all; NearAsk near; const char **why; } Doll;
static size_t find(const Doll *d, const char *n) {
    size_t j = rig_joint(d->f, n);
    if (j != NO_BONE) for (size_t i = 0; i < d->all.n; i++) for (size_t k = 0; k < d->all.p[i].bones.n; k++) if (d->all.p[i].bones.p[k] == j) return i;
    Words names = {0}; const char *has = "";
    for (size_t i = 0; i < d->all.n; i++) { const char *name = d->f->joints.p[d->all.p[i].bone].name; PUSH(d->m, names, name); has = i ? rig_words(d->m, "%s, %s", has, name) : name; }
    const char *near = d->near.near ? d->near.near(d->near.of, n, names.p, names.n) : NULL;
    *d->why = rig_words(d->m, "ragdoll(): no body on a bone named %s%s%s%s; it has %s", n, near ? "; did you mean " : "", near ? near : "", near ? "?" : "", has);
    return NO_BONE;
}
static DPoses at_frame(Mem *m, const Figure *f, const Clip *c, size_t i) { size_t last = c->frames.n - 1; return flesh_poses(m, &f->joints, AT(c->frames, i < last ? i : last)); }
static double low_of(const Limbs *all, const DPoses *g) {
    double low = MOST_D;
    for (size_t i = 0; i < all->n; i++) { const Limb *l = &all->p[i]; for (size_t k = 0; k < l->shape.p.n; k++) low = least(low, dpose_point(&AT(*g, l->bone), l->shape.p.p[k]).c[2] - l->shape.r); }
    return low;
}
static const struct Stage FLAT = {.has_floor = true};

bool phys_ragdoll(Mem *mem, const Figure *f, const Figure *flesh, Clip *c, const RRagdoll *want, NearAsk near, const LevelAsk *level, unsigned threads, const char **why) {
    if (c->looped) { *why = "ragdoll(): a clip that loops ends as it began, and a body that falls does not: clip(loop=False)"; return false; }
    Doll d = {mem, f, flesh_limbs(mem, flesh), near, why};
    const Limbs *all = &d.all;
    if (all->n < 2) { *why = "ragdoll() needs a body: bones with skin on them"; return false; }
    if (!c->frames.n) give_up("a ragdoll of a clip without frames");
    double fps = (double)c->fps; size_t last = c->frames.n - 1, from = place(round(want->start * fps));
    if (from > last) { *why = rig_words(mem, "ragdoll() starts at %s s and the clip is %.2f s long", solid_real(mem, want->start), (double)clip_length(c)); return false; }
    // A bone with no body of its own: the first body above it on the way out.
    size_t only = NO_BONE, hit = NO_BONE;
    if (want->only.is) {
        const char *n = plain_text(mem, want->only.v);
        only = find(&d, n);
        if (only == NO_BONE) return false;
        size_t j = rig_joint(f, n);
        if (j != NO_BONE && all->p[only].bone != j) for (size_t i = 0; i < all->n; i++) if (rig_under(f, all->p[i].bone, j)) { only = i; break; }
    }
    Mem own_, *m = &own_; mem_open(m);
    Flags free = {0}; SIZED(m, free, all->n);
    for (size_t i = 0; i < all->n; i++) { bool is = only == NO_BONE; for (size_t k = i; k != NO_BONE && !is; k = all->p[k].parent) is = k == only; free.p[i] = is; }
    DPoses rest = flesh_poses(m, &f->joints, rig_rest(m, f)), before = at_frame(m, f, c, from ? from - 1 : 0), now = at_frame(m, f, c, from), after = at_frame(m, f, c, from + 1);
    const struct Stage *stage = c->stage ? c->stage : &FLAT;

    // ---- the world it falls in
    size_t every = place(most(ceil(120. / fps), 1.));
    World w = phworld_new(m, threads);
    w.dt = 1. / (fps * (double)every); w.has_floor = stage->has_floor; w.floor = (double)stage->floor;
    w.floor_friction = 0.75; w.floor_bounce = 0.02; w.loud = 0.35; w.sleeps = only == NO_BONE;
    for (size_t i = 0; i < stage->things.n; i++) { PhGround *g = FRESH(m, PhGround); *g = ground_new(m, phys_soup(m, stage->things.p[i].mesh, NULL)); PUSH(m, w.ground, (PhLand){g, 0.7, 0.02}); }
#define COM(l) (&(DPose){(l)->heft.at, DQ_STILL})
    double mass = -0., tall = 0.1;
    for (size_t i = 0; i < all->n; i++) { mass += all->p[i].heft.mass; tall = most(tall, AT(now, all->p[i].bone).x.c[2]); }
    // A walk on the spot is a walk: the ground stops going by, and the body goes on.
    D3 going = from > 0 && only == NO_BONE && !want->back.is ? wide(motion_going(m, f, c, level)) : D0;
    for (size_t i = 0; i < all->n; i++) {
        const Limb *l = &all->p[i]; Convexes *shape = FRESH(m, Convexes); DPose p = AT(now, l->bone);
        PUSH(m, *shape, l->shape);
        PhBody b = phbody_new(m, f->joints.p[l->bone].name, shape, &l->heft, p);
        // Going as the clip had it going.
        DPose a = from > 0 ? AT(before, l->bone) : p, z = from > 0 ? p : AT(after, l->bone); double t = from > 0 || last > 0 ? 1. / fps : 1.;
        b.w = dmul(dq_log(dq_mul(z.q, dq_inv(a.q))), 1. / t);
        b.v = dmul(dsub(dpose_then(&z, COM(l)).x, dpose_then(&a, COM(l)).x), 1. / t);
        double v = dlen(b.v), s = dlen(b.w);
        if (v > 15.) b.v = dmul(b.v, 15. / v);
        b.v = dadd(b.v, going);
        if (s > 25.) b.w = dmul(b.w, 25. / s);
        b.friction = 0.65; b.bounce = 0.; b.damp = 0.12; b.roll = 0.35 * most(l->shape.r, l->shape.reach * 0.3);
        if (!free.p[i]) { b.mass = 0.; b.v = b.w = D0; }
        phworld_add(&w, b);
    }
    // ---- how its limbs hang together
    Muscles drives = {0};
    for (size_t i = 0; i < all->n; i++) {
        const Limb *l = &all->p[i]; size_t p = l->parent;
        if (p == NO_BONE) continue;
        DPose up = AT(now, all->p[p].bone), bone = AT(now, l->bone), back = dpose_undo(&up);
        // Where it is held is as the clip has it; which way is straight is as it stands at rest.
        D3 held = dpose_then(&back, &bone).x;
        Dq straight = dq_mul(dq_mul(dq_inv(AT(rest, all->p[p].bone).q), AT(rest, l->bone).q), l->frame);
        PhJoint j = phworld_joint(&w, p, i, DPOSE_HERE);
        j.fa = (DPose){dsub(held, all->p[p].heft.at), straight};
        j.fb = (DPose){dsub(D0, l->heft.at), l->frame};
        // Bent farther than a body goes, as a clip may have it, it may stay so and go no farther.
        D3 v = dq_log(dq_mul(dq_inv(dq_mul(up.q, straight)), dq_mul(bone.q, l->frame)));
        for (int k = 0; k < 3; k++) j.ang[k] = (D2){{least(l->ang[k].c[0], v.c[k] - 0.02), most(l->ang[k].c[1], v.c[k] + 0.02)}};
        j.name = f->joints.p[l->bone].name;
        PUSH(m, drives, (Muscle){w.joints.n, p, i, strength(l->plain) * mass / 75. * want->strong});
        PUSH(m, w.joints, j);
        phworld_pass(&w, p, i);
    }
    // Those that lie in each other as it stands do not push each other out: hips and a belly.
    Ats one = {0}; SIZED(m, one, 1);
    for (size_t i = 0; i < all->n; i++) for (size_t k = 0; k < i; k++) { one.p[0] = k; if (flesh_pass(all, k, i, phworld_sunk(&w, i, &one))) phworld_pass(&w, k, i); }

    // ---- the blow: most of it where it lands, the rest over what is near, so no joint is torn
    if (dlen(want->push) > 0.) {
        if (want->at.is) { hit = find(&d, plain_text(mem, want->at.v)); if (hit == NO_BONE) { mem_close(m); return false; } }
        else { hit = 0; for (size_t i = 0; i < all->n; i++) if (starts(all->p[i].plain, "spine")) hit = i; }
        D3 at = AT(w.bodies, hit).at.x; Reals part = {0}; double whole_ = -0., sum = -0.;
        SIZED(m, part, all->n);
        for (size_t i = 0; i < all->n; i++) { part.p[i] = free.p[i] ? exp(-dlen(dsub(w.bodies.p[i].at.x, at)) / 0.32) : 0.; whole_ += w.bodies.p[i].mass; sum += w.bodies.p[i].mass * part.p[i]; }
        double k = least(whole_ / most(sum, 1e-9), 6.);
        for (size_t i = 0; i < all->n; i++) { PhBody *b = &w.bodies.p[i]; if (b->mass > 0.) b->v = dmad(b->v, want->push, k * part.p[i]); }
    }

    // ---- and it falls
    bool lasts = want->back.is || only != NO_BONE;
    double most_ = within(want->seconds.is ? want->seconds.v : want->back.is ? want->back.v : only != NO_BONE ? (double)(last - from) / fps : 8., 1. / fps, 60.);
    size_t frames = place(most(round(most_ * fps), 1.)), quiet = 0, heard = 0; bool brace = want->fade >= 1. && only == NO_BONE && !want->back.is;
    DPosesList out = {0}; DPoses first = {0}, ahead = at_frame(m, f, c, from), aim; Strucks hits = {0};
    for (size_t i = 0; i < all->n; i++) PUSH(m, first, AT(now, all->p[i].bone));
    PUSH(m, out, first);
    for (size_t i = 0; i < frames; i++) {
        aim = ahead;
        ahead = at_frame(m, f, c, from + i + 1);
        for (size_t s = 0; s < every; s++) {
            double t = (double)(i * every + s) * w.dt, k0;
            // Its strength: gone over `fade`; of one that comes back, down for a moment and then up again.
            if (lasts) { double b = want->back.is ? want->back.v : MOST_D; k0 = least(0.25 + 0.75 * smooth((t / least(b, 0.8) - 0.25) / 0.75), 1.); }
            else k0 = square(most(1. - t / most(want->fade, 1e-3), 0.)) * 0.55;
            for (size_t n = 0; n < all->n; n++) {
                if (free.p[n]) continue;
                const Limb *l = &all->p[n]; PhBody *o = &w.bodies.p[n];
                DPose a0 = dpose_then(&AT(aim, l->bone), COM(l)), b0 = dpose_then(&AT(ahead, l->bone), COM(l));
                DPose a = dpose_mix(&a0, &b0, (double)s / (double)every), b = dpose_mix(&a0, &b0, (double)(s + 1) / (double)every);
                o->at = a;
                o->v = dmul(dsub(b.x, a.x), 1. / w.dt);
                o->w = dmul(dq_log(dq_mul(b.q, dq_inv(a.q))), 1. / w.dt);
            }
            double sum = 0.; D3 goes = D0;
            for (size_t n = 0; n < w.bodies.n; n++) { sum += w.bodies.p[n].mass; goes = dmad(goes, w.bodies.p[n].v, w.bodies.p[n].mass); }
            goes = sum > 0. ? dmul(goes, 1. / sum) : D0;
            // One that is to come back keeps its balance: drawn, softly, to where the clip has it.
            if (want->back.is) {
                double u = ((double)s + 0.5) / (double)every, o = TAU_ * (0.35 + 1.5 * k0);
                for (size_t n = 0; n < all->n; n++) {
                    if (!free.p[n]) continue;
                    const Limb *l = &all->p[n]; const PhBody *b = &w.bodies.p[n];
                    D3 a = dpose_then(&AT(aim, l->bone), COM(l)).x, z = dpose_then(&AT(ahead, l->bone), COM(l)).x, x = dlerp(a, z, u), v = dmul(dsub(z, a), fps);
                    D3 pull = dmul(dadd(dmul(dsub(x, b->at.x), o * o), dmul(dsub(v, b->v), 1.6 * o)), b->mass);
                    PUSH(m, w.force, (PhForce){n, pull, D0});
                }
            }
            for (size_t q = 0; q < drives.n; q++) {
                const Muscle *u = &drives.p[q]; PhJoint *j = &w.joints.p[u->joint]; Dq fa = j->fa.q, fb = j->fb.q; const char *plain = all->p[u->limb].plain; double k = k0;
                Dq on = w.bodies.p[u->up].at.q, own = w.bodies.p[u->limb].at.q, rel = dq_mul(dq_inv(dq_mul(on, fa)), dq_mul(own, fb));
                Dq to = dq_mul(dq_inv(dq_mul(AT(aim, all->p[u->up].bone).q, fa)), dq_mul(AT(aim, all->p[u->limb].bone).q, fb));
                // Going down, a body folds: what bends gives the way it bends, and is no plank.
                if (!lasts) {
                    double bend = folds(plain); size_t n = strlen(plain); double side = n > 1 && !strcmp(plain + n - 2, "_l") ? 1.12 : 0.88;
                    if (bend > 0.) to = dq_mul(to, dq_exp(d3(bend * side * smooth(t / 0.35), 0., 0.)));
                }
                bool arm = starts(plain, "upperarm");
                if (brace && goes.c[2] < -0.5 && (arm || starts(plain, "neck") || starts(plain, "head"))) {
                    // Arms go out to where it is falling, and the head comes away from the floor.
                    if (arm) {
                        D3 along = dq_turn(dq_mul(own, fb), DUP(1.)), way = dunit(dadd(dmul(dunit(d3(goes.c[0], goes.c[1], 0.)), 0.8), DUP(-1.)));
                        to = dq_mul(dq_inv(dq_mul(on, fa)), dq_mul(dq_between(along, way), dq_mul(own, fb)));
                    } else to = dq_exp(d3(dq_turn(on, d3(0., -1., 0.)).c[2] < 0. ? -0.35 : 0.45, 0., 0.));
                    k = most(k, 0.35);
                }
                // Limp, a joint only drags: held to where it is, and weakly.
                j->drive = (PhDrive){true, dq_slerp(rel, to, least(k * 1.5, 1.)), 1.5 + 6.5 * k, 1., u->strong * (0.02 + 0.98 * k)};
            }
            phworld_step(&w);
            for (; heard < w.hits.n; heard++) {
                const PhHit *h = &w.hits.p[heard];
                // An arm against its own side makes no sound.
                if (h->a < PH_FLOOR) continue;
                bool floor = h->a == PH_FLOOR;
                PUSH(m, hits, (Struck){phys_round(want->start + h->t, 1e3), d3(phys_round(h->at.c[0], 1e3), phys_round(h->at.c[1], 1e3), phys_round(h->at.c[2], 1e3)), f->joints.p[AT(*all, h->b).bone].name,
                    floor ? "floor" : AT(stage->things, h->a - PH_FLOOR - 1).name, {"flesh", floor ? "floor" : ""}, phys_round(h->speed, 100.), phys_round(h->push, 100.)});
            }
        }
        // What hardly moves is let hardly move: a limb that is pinned would tremble.
        size_t quarter = place(fps * 0.25);
        const DPoses *was = &out.p[out.n - 1], *ago = &AT(out, quarter < out.n ? out.n - quarter : 0); DPoses next = {0};
        bool still = (double)i > fps * 0.3;
        for (size_t n = 0; n < all->n; n++) {
            const Limb *l = &all->p[n]; const PhBody *b = &w.bodies.p[n]; DPose back = dpose_undo(COM(l)), p = dpose_then(&b->at, &back), o = was->p[n];
            double far = dlen(dsub(p.x, o.x)) + dlen(dq_log(dq_mul(p.q, dq_inv(o.q)))) * l->shape.reach;
            p = dpose_mix(&o, &p, b->mass > 0. ? within(far * fps / 0.25, 0.12, 1.) : 1.);
            PUSH(m, next, p);
            // Still to the eye is still: where it was a quarter of a second ago.
            o = ago->p[n];
            still = still && dlen(dsub(o.x, p.x)) < 0.004 * tall && dlen(dq_log(dq_mul(p.q, dq_inv(o.q)))) * l->shape.reach < 0.006 * tall;
        }
        quiet = phworld_rests(&w) || still ? quiet + 1 : 0;
        PUSH(m, out, next);
        // What only rocks a little yet is held back more and more.
        if (!lasts && (double)i / fps > 1.8) for (size_t n = 0; n < w.bodies.n; n++) w.bodies.p[n].damp = least(w.bodies.p[n].damp * 1.04, 20.);
        if (!want->seconds.is && !lasts && (double)quiet >= 0.25 * fps && i + 1 >= last - from) break;
    }

    // ---- back into bones: each as long as it was, and what has no body goes with what has
    Ats of = {0}; Pose was = AT(c->frames, from), still = rig_rest(m, f); Poses made = {0}; DPoses g = {0}; size_t ends = from + out.n - 1;
    SIZED(m, of, f->joints.n); FILL(of, NO_BONE);
    for (size_t i = all->n; i--;) of.p[all->p[i].bone] = i;
    for (size_t i = 0; i < from; i++) PUSH(mem, made, c->frames.p[i]);
    for (size_t i = 0; i < out.n; i++) {
        double t = (double)i / fps; Pose clip = AT(c->frames, from + i < last ? from + i : last), own = {0};
        g.n = 0;
        for (size_t j = 0; j < f->joints.n; j++) {
            size_t parent = f->joints.p[j].parent, n = of.p[j]; Trs local;
            if (n != NO_BONE && free.p[n]) {
                DPose l = out.p[i].p[n];
                if (parent != NO_BONE) { DPose back = dpose_undo(&AT(g, parent)); l = dpose_then(&back, &l); }
                if (all->p[n].parent != NO_BONE) l.x = wide(AT(was, j).t);
                local = flesh_trs(l.x, dq_norm(l.q));
                local.s = AT(was, j).s;
            // Fingers and toes let go; the root stays where it fell.
            } else if (lasts || parent == NO_BONE) local = parent == NO_BONE && !lasts ? AT(was, j) : AT(clip, j);
            else local = trs_mix(&AT(was, j), &AT(still, j), (float)smooth(t / (want->fade + 0.3)));
            DPose l = flesh_pose(&local);
            PUSH(m, g, parent == NO_BONE ? l : dpose_then(&AT(g, parent), &l));
            PUSH(mem, own, local);
        }
        // Led back into the clip, or into the pose it is to end in.
        if (want->back.is) { float k = (float)smooth((t / want->back.v - 0.35) / 0.65); for (size_t j = 0; j < own.n; j++) own.p[j] = trs_mix(&own.p[j], &AT(clip, j), k); }
        // Bone by bone between two poses its feet would go under the floor.
        if (want->back.is && stage->has_floor && free.p[0]) {
            DPoses there = flesh_poses(m, &f->joints, own), meant = flesh_poses(m, &f->joints, clip);
            double sunk = most(least((double)stage->floor, low_of(all, &meant)) - low_of(all, &there), 0.);
            size_t j = all->p[0].bone, up = f->joints.p[j].parent; Dq q = up == NO_BONE ? DQ_STILL : AT(there, up).q;
            if (sunk > 0.) own.p[j].t = thin(dadd(wide(own.p[j].t), dq_turn(dq_inv(q), DUP(sunk))));
        }
        PUSH(mem, made, own);
    }
    size_t total = lasts && last > ends ? last : ends;
    for (size_t i = made.n; i <= total; i++) PUSH(mem, made, AT(c->frames, i < last ? i : last));
    if (c->morphs.n) {
        FloatsList morphs = {0};
        for (size_t i = 0; i < made.n; i++) PUSH(mem, morphs, c->morphs.p[i < c->morphs.n ? i : c->morphs.n - 1]);
        c->morphs = morphs;
    }
    c->frames = made;
    hits = phys_loudest(mem, hits);
    const Struck *hard = phys_hardest(&hits); double end = want->start + (double)(out.n - 1) / fps;
    JsonOut o = json_out(mem, false);
    json_open(&o, '{'); json_key(&o, "ragdoll"); json_open(&o, '{');
    put_real(&o, "from", phys_round(want->start, 100.)); put_real(&o, "to", phys_round(end, 100.)); put_real(&o, "mass_kg", phys_round(mass, 10.)); put_bool(&o, "rests", quiet > 0);
    json_key(&o, "hardest");
    if (hard) { json_open(&o, '{'); put_real(&o, "t", hard->t); put_text(&o, "bone", hard->bone); put_text(&o, "on", hard->on); put_real(&o, "speed", hard->speed); json_close(&o, '}'); } else json_word(&o, "null");
    json_close(&o, '}'); json_close(&o, '}');
    // Lists that others may hold too are not written to: they are made anew.
    Jsons did = {0};
    for (size_t i = 0; i < c->did.n; i++) PUSH(mem, did, c->did.p[i]);
    PUSH(mem, did, written(mem, &o));
    c->did = did;
    struct Baked *b = FRESH(mem, struct Baked); Strucks heard_ = {0}; Words notes = {0};
    if (c->physics) *b = *c->physics;
    for (size_t i = 0; i < b->hits.n; i++) PUSH(mem, heard_, b->hits.p[i]);
    for (size_t i = 0; i < hits.n; i++) PUSH(mem, heard_, hits.p[i]);
    for (size_t i = 0; i < b->notes.n; i++) PUSH(mem, notes, b->notes.p[i]);
    if (!quiet && !lasts) PUSH(mem, notes, rig_words(mem, "the body still moves at the end, %.1f s: seconds= says longer", end));
    float start = (float)want->start;
    b->from[0] = b->has_from ? leastf(b->from[0], start) : start;
    b->from[1] = lasts ? (float)end : 3.40282347e+38f;
    b->has_from = true;
    b->hits = heard_; b->notes = notes;
    c->physics = b;
    mem_close(m);
    return true;
}
