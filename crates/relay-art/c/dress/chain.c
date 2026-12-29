// Bones put in for what swung, moved and weighted so that the skin on them goes as the cloth did, and all of it put on a figure: the rest of
// src/rig/swing.rs in C.
#include "dress/in.h"
#include "dress/swept.h"

enum { TIMES = 3 };                                            // so many times at most a lock is held closer;
static const float UNMET = 12.f;                               // so is one whose loop's end is so far from its start, millimetres
static const float OVER = 0.03f, DEEP_OVER = 0.06f, LAP_OVER = 0.08f;      // how far down what swings it goes over from the body's bones to its own
enum { BONES = 32, DEEP_BONES = 64, POSES = 112, PASSES = 18 };
static const float LIFT = 0.01f;                               // how far out from a sheet what swings over it is kept, past its thickness

/// The bones of one thing that swings, their parents counted from the figure's own on.
typedef struct { size_t col, row; } Named;
LIST(Named, Nameds);
typedef struct { Joints joints; Nameds names; SwingClips clips; SwingSkin skin; float off[2]; bool limbs; float on[2]; float radius; } Boned;

/// The new bones' places from their parents', whose moves are the body's or among their own.
static Pose local(Mem *m, const Figure *f, Pose rest, Joints joints, Pose spots, Xfs by, Pose own) {
    Pose o = {0}, g = {0};
    SIZED(m, o, own.n);
    SIZED(m, g, own.n);
    for (size_t i = 0; i < own.n; i++) g.p[i] = trs_then(&own.p[i], &AT(spots, i));
    for (size_t i = 0; i < own.n; i++) {
        size_t p = AT(joints, i).parent;
        if (p == NO_BONE) p = 0;
        if (p < f->joints.n) { Xf r = trs_xf(&AT(rest, p)), x = xf_after(&AT(by, p), &r); Trs t = trs_of(&x); o.p[i] = trs_from(&g.p[i], &t); }
        else o.p[i] = trs_from(&g.p[i], &AT(g, p - f->joints.n));
    }
    return o;
}
/// A rope's bones: one from each of its points to the next.
static Boned line(Mem *m, const Figure *f, const struct Sway *s, SweptRuns runs) {
    Boned o = {0};
    const size_t n = s->nodes.n - 1, body = f->joints.n;
    Pose rest = rig_stands(m, f), spots = {0};
    for (size_t k = 0; k < n; k++) {
        PUSH(m, spots, trs_at(s->nodes.p[k]));
        PUSH(m, o.joints, (Joint){"", k ? body + k - 1 : s->holder, trs_from(&spots.p[k], k ? &spots.p[k - 1] : &AT(rest, s->holder))});
        PUSH(m, o.names, (Named){0, k});
    }
    for (size_t r = 0; r < runs.n; r++) {
        Poses frames = {0};
        for (size_t i = 0; i < runs.p[r].at.n; i++) {
            V3s x = runs.p[r].at.p[i];
            Xfs by = AT(runs.p[r].by, i);
            Quat q = trs_of(&AT(by, s->holder)).r;
            Pose own = {0};
            SIZED(m, own, n);
            for (size_t k = 0; k < n; k++) {
                V3 was = quat_turn(q, sub(s->nodes.p[k + 1], s->nodes.p[k]));
                q = quat_norm(quat_mul(quat_between(was, sub(AT(x, k + 1), AT(x, k))), q));
                own.p[k] = (Trs){sub(x.p[k], quat_turn(q, s->nodes.p[k])), q, {{1.f, 1.f, 1.f}}};
            }
            PUSH(m, frames, local(m, f, rest, o.joints, spots, by, own));
        }
        PUSH(m, o.clips, frames);
    }
    // A thin strip along it, each end's points on both its bones, to copy weights from.
    V3s at = {0};
    Tris tris = {0};
    static const float ALONG[4] = {0.f, 0.25f, 0.75f, 1.f};
    for (size_t k = 0; k < n; k++) {
        V3 a = s->nodes.p[k], b = s->nodes.p[k + 1];
        uint16_t mine = (uint16_t)(body + k);
        for (int i = 0; i < 4; i++) {
            V3 d = unit(sub(b, a)), aside = mul(unit(cross(d, fabsf(d.c[0]) < 0.7f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f))), 5e-4f);
            Share two[2] = {{mine, 1.f}, {0, 0.f}};
            size_t many = 1;
            if (i == 0 && k > 0) { two[0] = (Share){(uint16_t)(mine - 1), 0.5f}; two[1] = (Share){mine, 0.5f}; many = 2; }
            else if (i == 3 && k + 1 < n) { two[0] = (Share){mine, 0.5f}; two[1] = (Share){(uint16_t)(mine + 1), 0.5f}; many = 2; }
            for (int q = 0; q < 2; q++) {
                Share these[2] = {two[0], two[1]};
                PUSH(m, at, add(lerp(a, b, ALONG[i]), q ? mul(aside, -1.f) : aside));
                PUSH(m, o.skin.skin, rig_hang((Shares){these, many, 2}));
            }
        }
        uint32_t from = (uint32_t)k * 8;
        for (uint32_t i = 0; i < 6; i += 2) { PUSH(m, tris, (Tri){{from + i, from + i + 1, from + i + 2}}); PUSH(m, tris, (Tri){{from + i + 1, from + i + 3, from + i + 2}}); }
    }
    // Its very end stays where it is fixed.
    for (size_t i = 0; i < at.n; i++) PUSH(m, o.skin.new_, i < 2 ? 0.f : 1.f);
    o.skin.mesh = mesh_of_tris(m, at, tris);
    float t = -0.f;
    for (size_t i = 0; i < s->thick.n; i++) t += s->thick.p[i];
    o.radius = t / (float)s->thick.n;
    return o;
}

/// A sheet's points on `n[0]` chains of `n[1]` bones, by where they are: what bones and weights are fitted from. col: where round it each is.
typedef struct { V3s middle; Ats above; SharesList w; size_t n[2]; Floats col; size_t holder; Floats new_; } Chained;
static inline float side_far(const SwingSheet *s, float a, float b) { float d = fabsf(a - b); return s->open ? d : leastf(d, 1.f - d); }
typedef struct { Mem *m; const SwingSheet *s; const Chained *c; SharesList own; size_t body, bones; Shares *out; } First;
static void first_shares(void *of, size_t from, size_t to) {
    First *o = of;
    Mem own;
    mem_open(&own);
    Shares hats = {0};
    const size_t rows = o->c->n[1];
    for (size_t i = from; i < to; i++) {
        V2 at = AT(o->s->place, i);
        float down = leastf(at.c[1] * (float)rows * 2.f, 1.f) * AT(o->c->new_, i), sum = -0.f;
        Shares w = {0}, bare = AT(o->own, i);
        for (size_t k = 0; k < bare.n; k++) { float x = bare.p[k].by * (1.f - down); if (x > 0.f) PUSH(o->m, w, (Share){bare.p[k].bone, x}); }
        hats.n = 0;
        for (size_t b = 0; b < o->bones; b++) {
            size_t c = b / rows, r = b % rows;
            float x = side_far(o->s, at.c[0], AT(o->c->col, c)) * (float)o->c->n[0], y = (at.c[1] - ((float)r / (float)rows + 0.5f / (float)rows)) * (float)rows;
            float hat = mostf(1.f - hypotf(x, y) * 0.7f, 0.f);
            hat *= hat;
            if (hat > 0.f) { PUSH(&own, hats, (Share){(uint16_t)(o->body + b), hat}); sum += hat; }
        }
        sum = mostf(sum, 1e-9f);
        for (size_t k = 0; k < hats.n; k++) { float x = hats.p[k].by / sum * down; if (x > 0.f) PUSH(o->m, w, (Share){hats.p[k].bone, x}); }
        if (!w.n) for (size_t k = 0; k < bare.n; k++) PUSH(o->m, w, bare.p[k]);
        o->out[i] = w;
    }
    mem_close(&own);
}
/// `over`: how far down it, of what may swing, it goes over from the body's bones to those of its own.
static Chained chained(Mem *m, const Figure *f, const SwingSheet *s, float over, size_t cols, size_t rows, bool care, unsigned threads) {
    Chained o = {.n = {cols, rows}};
    const V3s rest = s->sheet.mesh.at;
    const size_t body = f->joints.n, bones = cols * rows;
    // Chains evenly over what hangs.
    Keyeds across = {0}, spare = {0};
    for (size_t i = 0; i < s->place.n; i++) if (AT(s->free, i) > 0.f) PUSH(m, across, (Keyed){rank_key(s->place.p[i].c[0]), (uint32_t)i});
    sort_keyed(m, &across, &spare, 1);
    for (size_t k = 0; k < cols; k++) PUSH(m, o.col, s->place.p[AT(across, place((double)(((float)k + 0.5f) / (float)cols * (float)across.n))).v].c[0]);
    SharesList own = {0};
    ZEROES(m, own, rest.n);
    ZEROES(m, o.w, rest.n);
    for (size_t i = 0; i < rest.n; i++) { const Hang *h = &AT(s->sheet.skin, i); for (int k = 0; k < HANGS && own.p[i].n < 4; k++) if (h->c[k].by > 0.01f) PUSH(m, own.p[i], h->c[k]); }
    // How much of a point may hang on new bones: none where it is held. A garment folded over the lap parts from the body at the hips already:
    // from there down it goes over.
    SIZED(m, o.new_, rest.n);
    for (size_t i = 0; i < rest.n; i++) { float x = s->free.p[i]; o.new_.p[i] = x <= 0.f ? 0.f : leastf(s->round && care ? s->place.p[i].c[1] * s->size[0] / LAP_OVER : x / over, 1.f); }
    First w = {m, s, &o, own, body, bones, o.w.p};
    share(rest.n, 256, threads, first_shares, &w);
    for (size_t b = 0; b < bones; b++) {
        V3 at = v3(0.f, 0.f, 0.f);
        float sum = 1e-9f;
        for (size_t i = 0; i < rest.n; i++) for (size_t k = 0; k < o.w.p[i].n; k++) if (o.w.p[i].p[k].bone == body + b) { float x = o.w.p[i].p[k].by; at = add(at, mul(rest.p[i], x)); sum += x; break; }
        PUSH(m, o.middle, mul(at, 1.f / sum));
        PUSH(m, o.above, b % rows ? b - 1 : NO_BONE);
    }
    // The body's bone they all hang from: the one that holds most of where the free part starts.
    Floats votes = {0};
    ZEROES(m, votes, body);
    for (size_t i = 0; i < rest.n; i++) if (s->free.p[i] < 0.06f) for (int k = 0; k < HANGS; k++) { Share x = s->sheet.skin.p[i].c[k]; AT(votes, x.bone) += x.by * (s->free.p[i] > 0.f ? 4.f : 1.f); }
    for (size_t j = 1; j < body; j++) if (rank(votes.p[j]) > rank(votes.p[o.holder])) o.holder = j;
    // What hangs round both legs hangs from what they hang from.
    if (s->round) while (begins(moved_plain(m, AT(f->joints, o.holder).name), "thigh")) { size_t up = f->joints.p[o.holder].parent; o.holder = up == NO_BONE ? 0 : up; }
    return o;
}
/// The cloth as it fell on the same bones as the few points it goes along with.
static SharesList spread(Mem *m, const GoesByList *with, const SharesList *of) {
    SharesList o = {0};
    ZEROES(m, o, with->n);
    for (size_t i = 0; i < with->n; i++) for (size_t k = 0; k < with->p[i].n; k++) {
        GoesBy x = with->p[i].p[k];
        const Shares *w = &AT(*of, x.v);
        for (size_t j = 0; j < w->n; j++) share_more(m, &o.p[i], w->p[j].bone, x.by * w->p[j].by);
    }
    return o;
}
/// What came of one clip: the poses, how far off its points are, summed and at worst, and the same of those on limbs with how many they are.
typedef struct { Poses all; double sum, on[3]; float worst; } Fitted;
LIST(Fitted, Fitteds);
typedef struct {
    Mem *m; const Figure *f; const SwingSheet *s; const SweptRuns *runs; const FollowFit *full; const FollowTurns *turns; Tris tris; Pose g, spots; Joints joints; Floats new_;
    const Edge *frames; FollowPoses poses; Fitted *out;
} Fitting;
/// Where all of the cloth's points are to be when its few are at `x`. turns: room for one a few.
static void to_be(const Fitting *o, V3s x, Xfs by, Mem *own, Xfs *turns, V3s *to) {
    follow_turns_at(own, o->turns, o->s->sheet.mesh.at, o->tris, x, 1, turns);
    const V3s every = o->s->whole.at;
    for (size_t v = 0; v < every.n; v++) {
        V3 p = follow_goes(every.p[v], &AT(o->s->with, v), turns->p);
        float k = AT(o->new_, v);
        if (!(k >= 1.f)) {
            V3 bare = v3(0.f, 0.f, 0.f);
            const Shares *w = &AT(o->full->own, v);
            for (size_t i = 0; i < w->n; i++) bare = add(bare, mul(xf_point(&AT(by, w->p[i].bone), every.p[v]), w->p[i].by));
            p = lerp(bare, p, k);
        }
        AT(*to, v) = p;
    }
}
static void start(const Fitting *o, Xfs by, Pose *own) { Trs at = trs_of(&AT(by, o->full->holder)); FILL(*own, at); }
static void posing(void *of, size_t a, size_t b) {
    Fitting *o = of;
    Mem own;
    mem_open(&own);
    Xfs turns = {0};
    for (size_t i = a; i < b; i++) {
        const SweptRun *r = &AT(*o->runs, o->frames[i].v[0]);
        size_t n = o->frames[i].v[1];
        FollowPose *p = &AT(o->poses, i);
        p->by = AT(r->by, n);
        to_be(o, AT(r->at, n), p->by, &own, &turns, &p->to);
        start(o, p->by, &p->own);
    }
    mem_close(&own);
}
static void moved(void *of, size_t a, size_t b) {
    Fitting *o = of;
    for (size_t c = a; c < b; c++) {
        const SweptRun *r = &o->runs->p[c];
        Fitted *out = &o->out[c];
        Mem own;
        mem_open(&own);
        const size_t n = o->s->whole.at.n;
        FollowPose p = {.by = AT(r->by, 0)};
        V3s now = {0}, got = {0};
        Xfs turns = {0};
        SIZED(&own, p.to, n);
        SIZED(&own, now, n);
        SIZED(&own, got, n);
        SIZED(&own, p.own, o->joints.n);
        to_be(o, AT(r->at, 0), p.by, &own, &turns, &p.to);
        start(o, p.by, &p.own);
        follow_bones(o->full, &p, 20, now);
        // Each frame from the one before, so a bone with little to go by does not jump. A loop goes round twice: its first frame then comes
        // from its last.
        for (int round = 0; round < (r->looped ? 2 : 1); round++) for (size_t i = 0; i < r->at.n; i++) {
            p.by = AT(r->by, i);
            to_be(o, r->at.p[i], p.by, &own, &turns, &p.to);
            follow_bones(o->full, &p, 6, now);
            if (r->looped && !round) continue;
            follow_at(o->full, p.by, p.own, 1, got);
            Floats k = i < r->counts.n ? r->counts.p[i] : (Floats){0};
            for (size_t v = 0; v < n; v++) {
                if (!(o->new_.p[v] > 0.f)) continue;
                float d = len(sub(got.p[v], p.to.p[v]));
                out->sum += (double)(d * d);
                out->worst = mostf(out->worst, d);
                const GoesBys *w = &o->s->with.p[v];
                if (w->n && w->p[0].v < k.n && k.p[w->p[0].v] > 4.f) { out->on[0] += (double)(d * d); out->on[1] = most(out->on[1], (double)d); out->on[2] += 1.; }
            }
            PUSH(o->m, out->all, local(o->m, o->f, o->g, o->joints, o->spots, p.by, p.own));
        }
        if (r->looped && out->all.n > 1) out->all.p[out->all.n - 1] = COPY_OF(o->m, out->all.p[0]);
        mem_close(&own);
    }
}
static size_t held(float x, size_t lo, size_t hi) { size_t n = place((double)roundf(x)); return n < lo ? lo : n > hi ? hi : n; }
/// The bones of a sheet that was weighed, moved through every clip.
static Boned sheet(Mem *m, const Figure *f, const struct Sway *sway, SweptRuns runs, bool quick, unsigned threads) {
    const SwingSheet *s = &sway->s;
    // Folded over knees and lying on a floor it takes more of them.
    bool care = false;
    for (size_t r = 0; r < runs.n; r++) care |= runs.p[r].care;
    const size_t many = sway->swing.bones ? sway->swing.bones : care ? DEEP_BONES : BONES;
    size_t rows = held(s->size[0] / (care ? 0.16f : 0.2f), 1, 5), cols = s->round ? held(s->size[1] / 0.1f, 4, 24) : held(s->size[1] / 0.1f, 1, 12);
    if (rows > many) rows = many;
    if (cols > many / rows) cols = many / rows;
    if (cols < 1) cols = 1;
    Chained c = chained(m, f, s, care ? DEEP_OVER : OVER, cols, rows, care, threads);
    const V3s rest = s->sheet.mesh.at, every = s->whole.at;
    const size_t body = f->joints.n, bones = cols * rows;
    Boned o = {.radius = 0.02f};
    Fitting w = {.m = m, .f = f, .s = s, .runs = &runs, .tris = dress_tris(m, &s->sheet.mesh), .g = rig_stands(m, f)};
    for (size_t b = 0; b < bones; b++) {
        // At its top: between its middle and that of the one above, or where the cloth starts to hang.
        const size_t r = b % rows;
        const float col = c.col.p[b / rows], row = (float)r / (float)rows;
        V3 at = v3(0.f, 0.f, 0.f);
        float sum = 1e-9f;
        for (size_t i = 0; i < rest.n; i++) {
            V2 p = s->place.p[i];
            float d = hypotf(side_far(s, p.c[0], col) * (float)cols, (p.c[1] - row) * (float)rows * 2.f), k = mostf(1.f - d, 0.f);
            at = add(at, mul(rest.p[i], k));
            sum += k;
        }
        PUSH(m, w.spots, trs_at(sum > 1e-6f ? mul(at, 1.f / sum) : mul(add(c.middle.p[b], r ? c.middle.p[b - 1] : c.middle.p[b]), 0.5f)));
        size_t up = c.above.p[b];
        PUSH(m, o.joints, (Joint){"", up == NO_BONE ? c.holder : body + up, trs_from(&w.spots.p[b], up == NO_BONE ? &AT(w.g, c.holder) : &w.spots.p[up])});
        PUSH(m, o.names, (Named){b / rows, r});
    }
    w.joints = o.joints;
    // Evened out over it: by the few points it was moved by it would go in steps.
    IdsList beside = dress_round(m, dress_tris(m, &s->whole), every.n);
    Floats keep = {0};
    SIZED(m, keep, every.n);
    SIZED(m, w.new_, every.n);
    SharesList bare = {0};
    ZEROES(m, bare, rest.n);
    for (size_t i = 0; i < rest.n; i++) for (int k = 0; k < HANGS; k++) if (s->sheet.skin.p[i].c[k].by > 0.f) PUSH(m, bare.p[i], s->sheet.skin.p[i].c[k]);
    for (size_t i = 0; i < every.n; i++) {
        const GoesBys *g = &AT(s->with, i);
        bool all = true;
        float x = -0.f;
        for (size_t k = 0; k < g->n; k++) { all &= AT(s->free, g->p[k].v) > 0.f; x += g->p[k].by * AT(c.new_, g->p[k].v); }
        keep.p[i] = all ? 0.1f : 1e6f;
        w.new_.p[i] = leastf(x * 4.f, 1.f);
    }
    SharesList fine = dress_held(m, &beside, spread(m, &s->with, &c.w), keep, s->folded ? 0 : 6, threads);
    for (size_t i = 0; i < fine.n; i++) fine.p[i] = dress_four(fine.p[i]);
    // Bones and weights fitted to all of the cloth, over all its clips, from there on.
    FollowFit full = {.rest = every, .near = &beside, .own = spread(m, &s->with, &bare), .share = w.new_, .above = c.above, .middle = c.middle, .holder = c.holder, .body = body, .w = fine, .threads = threads};
    follow_tell(m, &full);
    FollowTurns turns = follow_turns(m, rest, w.tris);
    w.full = &full;
    w.turns = &turns;
    size_t frames = 0;
    for (size_t r = 0; r < runs.n; r++) frames += runs.p[r].at.n;
    const size_t want = quick ? 24 : POSES, step = frames ? (frames + want - 1) / want : 1;
    Edges some = {0};
    for (size_t r = 0, i = 0; r < runs.n; r++) for (size_t k = 0; k < runs.p[r].at.n; k++, i++) if (i % step == 0) PUSH(m, some, (Edge){{(uint32_t)r, (uint32_t)k}});
    Mem own;
    mem_open(&own);
    ZEROES(&own, w.poses, some.n);
    for (size_t i = 0; i < some.n; i++) { SIZED(&own, w.poses.p[i].to, every.n); SIZED(&own, w.poses.p[i].own, bones); }
    w.frames = some.p;
    share(some.n, 1, threads, posing, &w);
    follow_fit(m, &full, w.poses, quick ? 2 : PASSES);
    Fitteds made = {0};
    ZEROES(&own, made, runs.n);
    w.out = made.p;
    share(runs.n, 1, threads, moved, &w);
    size_t count = 0;
    for (size_t i = 0; i < w.new_.n; i++) count += w.new_.p[i] > 0.f;
    count *= frames;
    double sum = 0., on[3] = {0};
    float worst = 0.f;
    for (size_t r = 0; r < runs.n; r++) {
        const Fitted *x = &made.p[r];
        sum += x->sum;
        worst = mostf(worst, x->worst);
        on[0] += x->on[0]; on[1] = most(on[1], x->on[1]); on[2] += x->on[2];
        PUSH(m, o.clips, x->all);
    }
    mem_close(&own);
    o.off[0] = (float)sqrt(sum / (double)(count ? count : 1));
    o.off[1] = worst;
    if (on[2] > 0.) { o.limbs = true; o.on[0] = (float)sqrt(on[0] / on[2]); o.on[1] = (float)on[1]; }
    o.skin.mesh = s->whole;
    o.skin.new_ = w.new_;
    SIZED(m, o.skin.skin, full.w.n);
    for (size_t i = 0; i < full.w.n; i++) o.skin.skin.p[i] = rig_hang(COPY_OF(m, full.w.p[i]));
    return o;
}

// ---- all of it
typedef struct { Mem *m; const Figure *f; const struct Sway *s; Clips clips; const SweptDones *over; const V3 *winds; float k; bool care, quick; unsigned threads; Hoard *hoard; const SweptBase *base; SweptRun *out; } Running;
static void running(void *of, size_t a, size_t b) { Running *o = of; for (size_t c = a; c < b; c++) o->out[c] = swept_run(o->m, o->f, o->s, &o->clips.p[c], c, o->over, add(o->winds[c], o->s->blown), o->k, o->care, o->quick, o->threads, o->hoard, o->base); }
/// Ropes one after another in the list hang on nothing of one another: all of them in all clips are gone through at once.
typedef struct { const Running *each; size_t clips; } Ropes;
static void roped(void *of, size_t a, size_t b) { const Ropes *o = of; for (size_t i = a; i < b; i++) running((void *)(uintptr_t)&o->each[i / o->clips], i % o->clips, i % o->clips + 1); }
static inline float tenth(float x) { return roundf(x * 1e4f) / 10.f; }
static bool taken(Words names, const char *stem) { size_t n = strlen(stem); for (size_t i = 0; i < names.n; i++) if (!strncmp(names.p[i], stem, n) && names.p[i][n] == '_' && names.p[i][n + 1] == '0') return true; return false; }
/// All as it is told to, for a body `k` times smaller than it is.
static Why swung_so(Mem *m, const Figure *f, Sways sways, Clips clips, const LevelAsk *levels, float k, bool quick, unsigned threads, Hoard *hoard, Swings *out) {
    *out = (Swings){0};
    Mem own;
    mem_open(&own);
    Why bad = NULL;
    bool care = false;
    // The wind of its own way that each goes against, read off its feet.
    V3s winds = {0};
    for (size_t c = 0; c < clips.n; c++) {
        V3 way = v3(0.f, 0.f, 0.f);
        Poses frames = {0};
        care |= swing_deep(f, &clips.p[c]);
        motion_stands(&own, f, &clips.p[c], false, levels ? &levels[c] : NULL, &way);
        PUSH(&own, winds, way);
        ZEROES(m, frames, clips.p[c].frames.n);
        PUSH(m, out->clips, frames);
    }
    Sways worn = {0};
    for (size_t i = 0; i < sways.n; i++) PUSH(&own, worn, swept_as_worn(&own, f, &sways.p[i], threads));
    Words names = {0};
    for (size_t j = 0; j < f->joints.n; j++) PUSH(&own, names, f->joints.p[j].name);
    // Sheets that swung, for those put on over them.
    SweptDones done = {0};
    LIST(Running, Runnings);
    Runnings now = {0};
    for (size_t i = 0, first = 0; i < worn.n; i++) {
        const struct Sway *s = &worn.p[i];
        if (i == first + now.n) {
            first = i;
            now.n = 0;
            do {
                const struct Sway *x = &worn.p[first + now.n];
                // A draft of one who only stands needs none of it: no knee comes up under the cloth.
                bool careful = care;
                if (!careful && swept_over_knees(&own, f, x)) { careful = !quick; for (size_t c = 0; c < clips.n && !careful; c++) careful = swept_strides(&own, f, &clips.p[c]); }
                SweptRuns is = {0};
                ZEROES(m, is, clips.n);
                SweptBase *told = ONE(&own, SweptBase);
                if (hoard) *told = swept_base(&own, f, x);
                PUSH(&own, now, ((Running){m, f, x, clips, &done, winds.p, k, careful, quick, threads, hoard, told, is.p}));
            } while (s->rope && first + now.n < worn.n && worn.p[first + now.n].rope);
            const size_t all = now.n * clips.n;
            if (all > 1) for (size_t j = 0; j < now.n; j++) now.p[j].threads = 1;
            Ropes w = {now.p, clips.n};
            share(all, 1, all > 1 ? threads : 1, roped, &w);
        }
        const SweptRuns runs = {AT(now, i - first).out, clips.n, clips.n};
        for (size_t c = 0; c < runs.n && !bad; c++) bad = runs.p[c].bad;
        if (bad) break;
        Boned made = s->rope ? line(m, f, s, runs) : sheet(m, f, s, runs, quick, threads);
        // Onto what is there: joints after the figure's own and those of what swung before it.
        const size_t base = f->joints.n + out->joints.n;
        const char *stem = s->name;
        for (unsigned n = 2; taken(names, stem); n++) stem = rig_words(m, "%s%u", s->name, n);
#define TO(j) ((j) < f->joints.n ? (j) : (j) - f->joints.n + base)
        size_t cols = 0;
        for (size_t j = 0; j < made.joints.n; j++) {
            Joint *x = &made.joints.p[j];
            x->name = rig_words(m, "%s_%02zu_%02zu", stem, made.names.p[j].col + 1, made.names.p[j].row + 1);
            PUSH(&own, names, x->name);
            if (x->parent != NO_BONE) x->parent = TO(x->parent);
            if (made.names.p[j].col > cols) cols = made.names.p[j].col;
        }
        for (size_t v = 0; v < made.skin.skin.n; v++) for (int q = 0; q < HANGS; q++) { Share *x = &made.skin.skin.p[v].c[q]; if (x->by > 0.f) x->bone = (uint16_t)TO(x->bone); }
#undef TO
        for (size_t c = 0; c <= cols; c++) {
            ChainOf one = {0};
            size_t first = NO_BONE;
            for (size_t j = 0; j < made.names.n; j++) if (made.names.p[j].col == c) { if (first == NO_BONE) first = j; PUSH(m, one.bones, made.joints.p[j].name); }
            if (first == NO_BONE || made.joints.p[first].parent == NO_BONE) continue;
            size_t p = made.joints.p[first].parent;
            struct Chain *chain = ONE(m, struct Chain);
            *chain = (struct Chain){s->name, p < f->joints.n ? f->joints.p[p].name : "", roundf(made.radius * 1e3f) / 1e3f};
            one.chain = chain;
            PUSH(m, out->chains, one);
        }
        for (size_t c = 0; c < clips.n; c++) for (size_t n = 0; n < out->clips.p[c].n && n < made.clips.p[c].n; n++) APPEND(m, out->clips.p[c].p[n], made.clips.p[c].p[n]);
        APPEND(m, out->joints, made.joints);
        struct Swung said = {.of = s->name, .bones = made.names.n, .off_mm = {tenth(made.off[0]), tenth(made.off[1])}, .limbs = made.limbs, .lined = s->rope};
        if (made.limbs) { said.on_limbs_mm[0] = tenth(made.on[0]); said.on_limbs_mm[1] = tenth(made.on[1]); }
        float swings = 0.f, gap = 0.f;
        for (size_t c = 0; c < runs.n; c++) { swings = mostf(swings, runs.p[c].swings); gap = mostf(gap, runs.p[c].gap); if (s->rope) PUSH(m, said.in_clips, runs.p[c].swings); }
        said.swings_mm = roundf(swings * 1e3f);
        said.loop_mm = tenth(gap);
        if (s->rope) { said.line = -0.f; for (size_t n = 1; n < s->nodes.n; n++) said.line += len(sub(s->nodes.p[n], s->nodes.p[n - 1])); }
        PUSH(m, out->said, said);
        FollowSim sim = {0};
        if (!s->rope) {
            sim = (FollowSim){.is = true, .rest = s->s.sheet.mesh.at, .tris = dress_tris(m, &s->s.sheet.mesh), .whole = s->s.whole, .with = s->s.with, .new_ = made.skin.new_, .thick = s->s.thick};
            for (size_t c = 0; c < runs.n; c++) PUSH(m, sim.at, runs.p[c].at);
            // Out by its thickness and by how far its finer folds stand off the sheet it swung as.
            PUSH(&own, done, (SweptDone){sim.rest, swing_outward(m, sim.rest, sim.tris, &s->wall.mesh, threads), sim.at, s->s.thick + LIFT});
            made.skin.thick = s->s.thick;
        }
        PUSH(m, out->sims, sim);
        PUSH(m, out->skins, made.skin);
    }
    mem_close(&own);
    return bad;
}
/// The same, and a lock that would leap out of its hair, caught on a collar as the head turns, or would never come back to where its loop
/// began, is held closer than the rest: by itself, as one who looked at the clip would hold all of it.
static Why swung_at(Mem *m, const Figure *f, Sways sways, Clips clips, const LevelAsk *levels, float k, bool quick, unsigned threads, Hoard *hoard, Swings *out) {
    Why bad = swung_so(m, f, sways, clips, levels, k, quick, threads, hoard, out);
    Sways closer = {0};
    for (int turn = 0; turn < TIMES && !bad && !quick; turn++) {
        Flags some = {0};
        bool any = false;
        ZEROES(m, some, sways.n);
        for (size_t c = 0; c < clips.n; c++) {
            SwingLocks all = swing_locks(m, out->said, c);
            for (size_t a = 0, b; a < all.n; a = b) {
                b = swing_same_lock(&all, a);
                if (b - a <= 2) continue;
                float mid = all.p[a + (b - a - 1) / 2].by;
                for (size_t i = a; i < b; i++) if (swing_apart(all.p[i].by, mid) || out->said.p[all.p[i].at].loop_mm > UNMET) { AT(some, all.p[i].at) = 1; any = true; }
            }
        }
        if (!any) break;
        if (!closer.n) closer = COPY_OF(m, sways);
        for (size_t i = 0; i < some.n; i++) if (some.p[i]) closer.p[i].swing.amount *= SWEPT_CLOSER;
        bad = swung_so(m, f, closer, clips, levels, k, quick, threads, hoard, out);
    }
    return bad;
}
static void scale_mesh(Mem *m, Mesh *mesh, float k) { mesh->at = v3s_scaled(m, mesh->at, k); }
static Floats floats_by(Mem *m, Floats x, float k) { Floats o = COPY_OF(m, x); for (size_t i = 0; i < o.n; i++) o.p[i] *= k; return o; }
/// What swings, at another size.
static struct Sway smaller(Mem *m, const struct Sway *s, float k) {
    struct Sway o = *s;
    scale_mesh(m, &o.wall.mesh, k);
    if (s->rope) { o.nodes = v3s_scaled(m, s->nodes, k); o.thick = floats_by(m, s->thick, k); return o; }
    scale_mesh(m, &o.s.sheet.mesh, k);
    scale_mesh(m, &o.s.whole, k);
    o.s.thick *= k;
    o.s.free = floats_by(m, s->s.free, k);
    o.s.size[0] *= k;
    o.s.size[1] *= k;
    return o;
}
/// A joint at another size: calls.rs's `turned` by no degrees.
static void sized(const Joint *j, Trs *t, float k) { t->t = mul(t->t, k); if (j->parent == NO_BONE) { t->t = quat_turn(STILL, t->t); t->r = quat_mul(STILL, t->r); } }
static inline float mm(float x, float k) { return roundf(x * k * 10.f) / 10.f; }
Why swing_all(Mem *m, const Figure *f, Sways sways, Clips clips, const LevelAsk *levels, bool quick, unsigned threads, Hoard *hoard, Swings *out) {
    // With no point that is free there is nowhere to put a bone; the Rust stops at that.
    for (size_t i = 0; i < sways.n; i++) {
        const struct Sway *of = &sways.p[i];
        bool any = of->rope;
        for (size_t v = 0; v < of->s.free.n && !any; v++) any = of->s.free.p[v] > 0.f;
        if (!any) return "it is held all over, so nothing of it hangs free to swing: pin one side of it only (pin=\"top\"), or leave out swing=";
    }
    const float k = swing_big(m, f);
    if (k == 1.f) return swung_at(m, f, sways, clips, levels, 1.f, quick, threads, hoard, out);
    // One much larger than a person is made and moved at a person's size, and brought back.
    Figure small = *f;
    const float less = 1.f / k;
    small.joints = COPY_OF(m, f->joints);
    for (size_t j = 0; j < small.joints.n; j++) sized(&f->joints.p[j], &small.joints.p[j].rest, less);
    small.mesh.at = COPY_OF(m, f->mesh.at);
    for (size_t i = 0; i < small.mesh.at.n; i++) small.mesh.at.p[i] = quat_turn(STILL, mul(small.mesh.at.p[i], less));
    Clips own = COPY_OF(m, clips);
    for (size_t c = 0; c < own.n; c++) {
        own.p[c].frames = (Poses){0};
        for (size_t i = 0; i < clips.p[c].frames.n; i++) { Pose p = COPY_OF(m, clips.p[c].frames.p[i]); for (size_t j = 0; j < p.n && j < f->joints.n; j++) sized(&f->joints.p[j], &p.p[j], less); PUSH(m, own.p[c].frames, p); }
    }
    small.clips = own;
    Sways of = {0};
    for (size_t i = 0; i < sways.n; i++) PUSH(m, of, smaller(m, &sways.p[i], less));
    Why bad = swung_at(m, &small, of, own, levels, k, quick, threads, hoard, out);
    if (bad) return bad;
#define GROW(x) (x).t = mul((x).t, k)
    for (size_t j = 0; j < out->joints.n; j++) GROW(out->joints.p[j].rest);
    for (size_t c = 0; c < out->clips.n; c++) for (size_t i = 0; i < out->clips.p[c].n; i++) for (size_t j = 0; j < out->clips.p[c].p[i].n; j++) GROW(out->clips.p[c].p[i].p[j]);
#undef GROW
    for (size_t i = 0; i < out->skins.n; i++) { scale_mesh(m, &out->skins.p[i].mesh, k); out->skins.p[i].thick *= k; }
    for (size_t i = 0; i < out->sims.n; i++) {
        FollowSim *s = &out->sims.p[i];
        if (!s->is) continue;
        s->rest = v3s_scaled(m, s->rest, k);
        for (size_t c = 0; c < s->at.n; c++) for (size_t n = 0; n < s->at.p[c].n; n++) s->at.p[c].p[n] = v3s_scaled(m, s->at.p[c].p[n], k);
        scale_mesh(m, &s->whole, k);
        s->thick *= k;
    }
    for (size_t i = 0; i < out->chains.n; i++) { struct Chain *c = ONE(m, struct Chain); *c = *out->chains.p[i].chain; c->radius *= k; out->chains.p[i].chain = c; }
    for (size_t i = 0; i < out->said.n; i++) {
        struct Swung *s = &out->said.p[i];
        for (int q = 0; q < 2; q++) { s->off_mm[q] = mm(s->off_mm[q], k); if (s->limbs) s->on_limbs_mm[q] = mm(s->on_limbs_mm[q], k); }
        s->swings_mm = mm(s->swings_mm, k);
        s->loop_mm = mm(s->loop_mm, k);
        if (s->lined) { s->line *= k; for (size_t c = 0; c < s->in_clips.n; c++) s->in_clips.p[c] *= k; }
    }
    return NULL;
}

// ---- put on
/// The points of a figure that are of the `k`th thing that swings on it, and those with their faces by themselves. Points on the edge of a
/// picture are there twice: one place, one point.
static Mesh of_sheet(Mem *m, const Figure *f, size_t k, Ids *own) {
    Ids of = dress_layer(&f->mesh, "swing");
    Tris tris = dress_tris(m, &f->mesh), on = {0};
    *own = (Ids){0};
    for (size_t t = 0; t < tris.n && t < of.n; t++) if (of.p[t] == (uint32_t)k + 1) { PUSH(m, on, tris.p[t]); for (int c = 0; c < 3; c++) PUSH(m, *own, tris.p[t].v[c]); }
    id_set(own);
    V3s at = {0};
    Ids first = {0}, to = {0};
    SIZED(m, at, own->n);
    ZEROES(m, to, f->mesh.at.n);
    Threes places = threes_of(m, own->n);
    for (size_t i = 0; i < own->n; i++) {
        V3 p = at.p[i] = AT(f->mesh.at, own->p[i]);
        uint32_t w[3];
        bool is_new;
        memcpy(w, &p, sizeof w);
        uint32_t s = threes_at(&places, w[0], w[1], w[2], &is_new);
        if (is_new) PUSH(m, first, (uint32_t)i);
        to.p[own->p[i]] = AT(first, s);
    }
    for (size_t t = 0; t < on.n; t++) for (int c = 0; c < 3; c++) on.p[t].v[c] = to.p[on.p[t].v[c]];
    return mesh_of_tris(m, at, on);
}
static Hangs shares_of(Mem *m, Floats new_) {
    Hangs o = {0};
    SIZED(m, o, new_.n);
    for (size_t i = 0; i < new_.n; i++) { Share two[2] = {{0, new_.p[i]}, {1, 1.f - new_.p[i]}}; o.p[i] = rig_hang((Shares){two, 2, 2}); }
    return o;
}
static float much_of(const Shares *s) { for (size_t i = 0; i < s->n; i++) if (s->p[i].bone == 0) return withinf(s->p[i].by, 0.f, 1.f); return 0.f; }
SwingPlaces swing_placed(Mem *m, const Figure *f, size_t k, const FollowSim *s, unsigned threads) {
    SwingPlaces o = {0};
    Mem own;
    mem_open(&own);
    Ids of;
    Mesh mesh = of_sheet(&own, f, k, &of);
    // A sheet has more points than a bone's number may be large: their weights go by its few, of which it has fewer.
    Hangs few = {0};
    for (size_t i = 0; i < s->with.n; i++) { Shares w = {0}; for (size_t j = 0; j < s->with.p[i].n; j++) PUSH(&own, w, (Share){(uint16_t)s->with.p[i].p[j].v, s->with.p[i].p[j].by}); PUSH(&own, few, rig_hang(w)); }
    Hangs much = shares_of(&own, s->new_);
    SharesList by = dress_sewn_on(&own, &mesh, &s->whole, &few, s->thick, threads), much_ = dress_sewn_on(&own, &mesh, &s->whole, &much, s->thick, threads);
    for (size_t i = 0; i < of.n; i++) {
        SwingPlace p = {.v = of.p[i], .much = much_of(&AT(much_, i))};
        for (size_t j = 0; j < AT(by, i).n; j++) PUSH(m, p.by, (GoesBy){by.p[i].p[j].bone, by.p[i].p[j].by});
        PUSH(m, o, p);
    }
    mem_close(&own);
    return o;
}
void swing_onto(Mem *m, const Swings *s, Figure *f, unsigned threads) {
    APPEND(m, f->joints, s->joints);
    for (size_t c = 0; c < f->clips.n && c < s->clips.n; c++) for (size_t i = 0; i < f->clips.p[c].frames.n && i < s->clips.p[c].n; i++) APPEND(m, f->clips.p[c].frames.p[i], s->clips.p[c].p[i]);
    const Layer *l = mesh_layer(&f->mesh, "swing");
    if (!l || l->data.kind != OF_U32) return;
    Mem own;
    mem_open(&own);
    Ats to = {0}, two = {0};
    for (size_t j = 0; j < f->joints.n; j++) PUSH(&own, to, j);
    PUSH(&own, two, (size_t)0);
    PUSH(&own, two, (size_t)1);
    for (size_t k = 0; k < s->skins.n; k++) {
        const SwingSkin *x = &s->skins.p[k];
        Ids of;
        Mesh mesh = of_sheet(&own, f, k, &of);
        // How much of it swings, by the same way.
        Figure skin = {.mesh = x->mesh, .skin = x->skin}, much = {.mesh = x->mesh, .skin = shares_of(&own, x->new_)};
        SharesList got, much_;
        if (x->thick > 0.f) { got = dress_sewn_on(&own, &mesh, &x->mesh, &x->skin, x->thick, threads); much_ = dress_sewn_on(&own, &mesh, &x->mesh, &much.skin, x->thick, threads); }
        else { got = grow_copied(&own, mesh.at, &skin, to, (Flags){0}, threads); much_ = grow_copied(&own, mesh.at, &much, two, (Flags){0}, threads); }
        for (size_t i = 0; i < of.n; i++) {
            float by = much_of(&AT(much_, i));
            Hang *h = &AT(f->skin, of.p[i]);
            Shares all = {0}, w = AT(got, i);
            for (int q = 0; q < HANGS; q++) if (h->c[q].by > 0.f) PUSH(&own, all, (Share){h->c[q].bone, h->c[q].by * (1.f - by)});
            for (size_t j = 0; j < w.n; j++) share_more(&own, &all, w.p[j].bone, w.p[j].by * by);
            size_t n = 0;
            for (size_t j = 0; j < all.n; j++) if (all.p[j].by > 0.004f) all.p[n++] = all.p[j];
            all.n = n;
            *h = rig_hang_on(all, x->thick > 0.f ? HANGS : 4);
        }
    }
    APPEND(m, f->chains, s->chains);
    APPEND(m, f->swung, s->said);
    mem_close(&own);
}
