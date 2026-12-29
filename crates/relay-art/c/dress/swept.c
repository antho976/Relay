// Things worn that swing, as a body moves: each clip gone through with the cloth solver, against the body as it goes. src/rig/swing.rs's `run`
// and what it asks, in C; chain.c puts in the bones for what came of it.
#include <stdio.h>
#include "dress/in.h"
#include "dress/swept.h"

static const float STEP = 0.03f;                               // as in swing.c
static const double STIFF = 1000.;                             // points this far apart fold with the bends between them so much stiffer than the cloth's own
static const float RATE = 120.f;                               // times a second the body is put in its pose for the cloth
static const float THROWN = 0.2f;                              // its lower end is up by so much of its height: it was thrown there
static const float REACH = 0.14f;

// ---- what a clip asks for
static size_t bone_of(Words names, const char *stem, const char *side) { char b[32]; snprintf(b, sizeof b, "%s%s", stem, side); return moved_find(names, b); }
static const char *const SIDES[2] = {"_l", "_r"};
/// Whether a clip takes a body down: its hips by more than a quarter of its legs, or a thigh to where a seat has it; or it stands among things.
bool swing_deep(const Figure *f, const Clip *c) {
    if (c->things) return true;
    Mem own;
    mem_open(&own);
    Pose rest = rig_stands(&own, f), g = {0};
    Words names = moved_plains(&own, f);
    size_t legs[2][3], n = 0;
    for (int s = 0; s < 2; s++) {
        size_t a = bone_of(names, "thigh", SIDES[s]), b = bone_of(names, "calf", SIDES[s]), z = bone_of(names, "foot", SIDES[s]);
        if (a != NO_BONE && b != NO_BONE && z != NO_BONE) { legs[n][0] = a; legs[n][1] = b; legs[n++][2] = z; }
    }
    float long_ = n ? len(sub(rest.p[legs[0][0]].t, rest.p[legs[0][1]].t)) + len(sub(rest.p[legs[0][1]].t, rest.p[legs[0][2]].t)) : 1.f;
    bool is = false;
    for (size_t i = 0; i < c->frames.n && !is; i += 3) {
        rig_globals(&own, &f->joints, c->frames.p[i], &g);
        for (size_t k = 0; k < n; k++) {
            size_t a = legs[k][0], b = legs[k][1];
            is |= rest.p[a].t.c[2] - g.p[a].t.c[2] > long_ * 0.25f || quat_degrees(quat_between(sub(rest.p[b].t, rest.p[a].t), sub(g.p[b].t, g.p[a].t))) > 82.f;
        }
    }
    mem_close(&own);
    return is;
}
/// Whether a leg goes about in it, or is held well out from how the body stands: a knee comes up under a skirt then.
bool swept_strides(Mem *m, const Figure *f, const Clip *c) {
    Words names = moved_plains(m, f);
    size_t legs[2][2], n = 0;
    for (int s = 0; s < 2; s++) { size_t a = bone_of(names, "thigh", SIDES[s]), b = bone_of(names, "calf", SIDES[s]); if (a != NO_BONE && b != NO_BONE) { legs[n][0] = a; legs[n++][1] = b; } }
    Pose rest = rig_stands(m, f), first = {0}, g = {0};
    for (size_t i = 0; i < c->frames.n; i += 3) {
        rig_globals(m, &f->joints, c->frames.p[i], &g);
        if (!i) rig_globals(m, &f->joints, c->frames.p[0], &first);
        for (size_t k = 0; k < n; k++) {
#define WAY(p) sub(AT(p, legs[k][1]).t, AT(p, legs[k][0]).t)
            if (quat_degrees(quat_between(WAY(g), WAY(first))) > 12.f || quat_degrees(quat_between(WAY(g), WAY(rest))) > 40.f) return true;
#undef WAY
        }
    }
    return false;
}
/// Whether it goes round both legs to under the knees: a stride takes those as far through it as sitting down does.
bool swept_over_knees(Mem *m, const Figure *f, const struct Sway *s) {
    if (s->rope || !s->s.round || s->s.open) return false;
    Pose g = rig_stands(m, f);
    Words names = moved_plains(m, f);
    float knee = -FLT_MAX;
    for (size_t j = 0; j < names.n; j++) if (begins(names.p[j], "calf_")) knee = mostf(knee, g.p[j].t.c[2]);
    for (size_t i = 0; i < s->s.sheet.mesh.at.n; i++) if (s->s.sheet.mesh.at.p[i].c[2] < knee) return true;
    return false;
}

typedef struct { const Bvh *tree; V3s at; Flags on; } Lies;
static void lies(void *of, size_t from, size_t to) { Lies *o = of; Near n; for (size_t v = from; v < to; v++) AT(o->on, v) = bvh_nearest(o->tree, AT(o->at, v), 0.003f, &n); }
/// A sheet with what it lies on moved as that is in the finished figure: trousers get their last weights after a coat was cut to go over them.
struct Sway swept_as_worn(Mem *m, const Figure *f, const struct Sway *s, unsigned threads) {
    struct Sway o = *s;
    if (s->rope || !faces_of(&f->mesh)) return o;
    Ids swing = dress_layer(&f->mesh, "swing"), worn = dress_layer(&f->mesh, "worn");
    Flags keep = {0};
    SIZED(m, keep, faces_of(&f->mesh));
    for (size_t t = 0; t < keep.n; t++) keep.p[t] = (t >= swing.n || swing.p[t] == 0) && t < worn.n && worn.p[t] > 0;
    Figure still = dress_part(m, f, keep);
    if (!faces_of(&still.mesh)) return o;
    Bvh tree = tree_of(m, still.mesh.at, dress_tris(m, &still.mesh), threads);
    Lies l = {&tree, s->wall.mesh.at, {0}};
    SIZED(m, l.on, l.at.n);
    share(l.at.n, 64, threads, lies, &l);
    V3s at = {0};
    Ids on = {0};
    for (size_t v = 0; v < l.on.n; v++) if (l.on.p[v]) { PUSH(m, at, l.at.p[v]); PUSH(m, on, (uint32_t)v); }
    Ats everyone = {0};
    SIZED(m, everyone, f->joints.n);
    for (size_t j = 0; j < everyone.n; j++) everyone.p[j] = j;
    SharesList w = grow_copied(m, at, &still, everyone, (Flags){0}, threads);
    o.wall.skin = SAME_OF(m, s->wall.skin);
    for (size_t i = 0; i < on.n; i++) AT(o.wall.skin, on.p[i]) = rig_hang(AT(w, i));
    return o;
}

// ---- which way a sheet looks
Tris swing_outward(Mem *m, V3s at, Tris tris, const Mesh *on, unsigned threads) {
    Mem own;
    mem_open(&own);
    Bvh tree = tree_of(&own, on->at, dress_tris(&own, on), threads);
    float out = -0.f;
    for (size_t t = 0; t < tris.n; t++) {
        Tri3 c = tri_at(at, tris.p[t]);
        V3 mid = mul(add(add(c.p[0], c.p[1]), c.p[2]), 1.f / 3.f);
        Near n;
        if (bvh_nearest(&tree, mid, 0.2f, &n)) out += signf(dot(side_out(&c), sub(mid, n.at)));
    }
    mem_close(&own);
    Tris o = COPY_OF(m, tris);
    if (out < 0.f) for (size_t t = 0; t < o.n; t++) { uint32_t b = o.p[t].v[1]; o.p[t].v[1] = o.p[t].v[2]; o.p[t].v[2] = b; }
    return o;
}
/// Where the outer side of a sheet is when it is at `at`, which is changed; n: room for as many.
static void outside(const SweptDone *o, V3 *at, V3 *n) {
    for (size_t i = 0; i < o->rest.n; i++) n[i] = v3(0.f, 0.f, 0.f);
    for (size_t t = 0; t < o->tris.n; t++) {
        const uint32_t *v = o->tris.p[t].v;
        V3 d = cross(sub(at[v[1]], at[v[0]]), sub(at[v[2]], at[v[0]]));
        for (int k = 0; k < 3; k++) n[v[k]] = add(n[v[k]], d);
    }
    for (size_t i = 0; i < o->rest.n; i++) if (dot(n[i], n[i]) > 0.f) at[i] = add(at[i], mul(unit(n[i]), o->lift));
}

// ---- one clip gone through
typedef struct {
    Mem *m; const Figure *f; const struct Sway *s; const Clip *c; const SweptDones *over; size_t clip, per; float rate, k;
    V3s rest; Hangs holds; size_t holder; Pose still;
    const Pose *into; size_t steps; ClothMoment *out;                           // into: the first pose, gone to in so many steps; NULL: the clip itself
} Moments;
static void moments(void *of, size_t a, size_t b) {
    Moments *o = of;
    const struct Sway *s = o->s;
    Mem own;
    mem_open(&own);
    Pose pose = {0};
    Xfs by = {0};
    V3s ups = {0};
    size_t most_ = 0, points = s->wall.mesh.at.n;
    for (size_t i = 0; i < o->over->n; i++) { size_t n = o->over->p[i].rest.n; points += n; if (n > most_) most_ = n; }
    SIZED(&own, ups, most_);
    for (size_t i = a; i < b; i++) {
        float x = 0.f, frame = 0.f;
        if (o->into) {
            x = (float)i / (float)o->steps;
            x = x * x * (3.f - 2.f * x);
            SIZED(&own, pose, o->still.n);
            for (size_t j = 0; j < pose.n; j++) pose.p[j] = trs_mix(&o->still.p[j], &AT(*o->into, j), x);
        } else {
            clip_at(&own, o->c, (float)i / o->rate, &pose);
            frame = (float)i / (float)o->per;
        }
        rig_moves(&own, o->f, pose, &by);
        ClothMoment *t = &o->out[i];
        *t = (ClothMoment){0};
        SIZED(o->m, t->stiff, o->rest.n);
        SIZED(o->m, t->wall, points);
        for (size_t v = 0; v < o->rest.n; v++) { Xf k = rig_blend(by, &AT(o->holds, v)); t->stiff.p[v] = xf_point(&k, o->rest.p[v]); }
        for (size_t v = 0; v < s->wall.mesh.at.n; v++) { Xf k = rig_blend(by, &AT(s->wall.skin, v)); t->wall.p[v] = xf_point(&k, s->wall.mesh.at.p[v]); }
        // A rope lies at rest as it was made; its weight is felt as its holder leans.
        V3 down = v3(0.f, 0.f, -9.81f / o->k);
        if (s->plumb) {
            const V3 at = t->stiff.p[0];
            // A grip has laid it into the hand as the hand is made: straight down is from there.
            const Quat to = quat_between(sub(AT(o->rest, o->rest.n - 1), o->rest.p[0]), v3(0.f, 0.f, -1.f));
            for (size_t v = 1; v < o->rest.n; v++) t->stiff.p[v] = add(at, quat_turn(to, sub(o->rest.p[v], o->rest.p[0])));
            down = v3(0.f, 0.f, 0.f);
        } else if (s->rope) { const Xf *h = &AT(by, o->holder); down = sub(down, sub(xf_point(h, down), xf_point(h, v3(0.f, 0.f, 0.f)))); }
        t->down = wide(down);
        // What swung under it, where it was between two frames, or on the way from rest into the first.
        V3 *at = t->wall.p + s->wall.mesh.at.n;
        for (size_t d = 0; d < o->over->n; d++) {
            const SweptDone *u = &o->over->p[d];
            const FrameAts *all = &AT(u->at, o->clip);
#define PICK(k) AT(*all, (k) < all->n ? (k) : all->n - 1)
            if (o->into) { V3s to = PICK(0); for (size_t v = 0; v < u->rest.n; v++) at[v] = lerp(u->rest.p[v], AT(to, v), x); }
            else { size_t k = place((double)floorf(frame)); float y = frame - truncf(frame); V3s p = PICK(k), q = PICK(k + 1); for (size_t v = 0; v < u->rest.n; v++) at[v] = lerp(AT(p, v), AT(q, v), y); }
#undef PICK
            outside(u, at, ups.p);
            at += u->rest.n;
        }
    }
    mem_close(&own);
}
typedef struct { const FrameAts *at; const ClothMoment *own; size_t per; Tris tris; bool care; FloatsList out; } Counts;
static void counts(void *of, size_t a, size_t b) {
    Counts *o = of;
    Mem own;
    mem_open(&own);
    // Told anew every 24 frames, as the Rust shares it out.
    for (size_t from = a * 24; from < b * 24 && from < o->at->n; from += 24) {
        ClothSwept *under = cloth_swept(&own, o->own[from * o->per].wall, o->tris, 1);
        for (size_t i = from; i < from + 24 && i < o->at->n; i++) {
            cloth_swept_goes(under, o->own[i * o->per].wall);
            for (size_t v = 0; v < o->at->p[i].n; v++) {
                V3 p = o->at->p[i].p[v];
                float d;
                if (o->care && cloth_swept_pinched(under, p)) o->out.p[i].p[v] = 0.04f;
                else o->out.p[i].p[v] = cloth_swept_far(under, p, 0.06f, &d) ? 1.f + 7.f * expf(-((d / 0.02f) * (d / 0.02f))) : 1.f;
            }
        }
    }
    mem_close(&own);
}
typedef struct { const ClothLoose *loose; const Moments *moments; const ClothMoment *own; size_t wait; } Settling;
static Why settled(Mem *m, const Settling *o, size_t into, unsigned threads, D3s *x, D3s *v) {
    Mem own;
    mem_open(&own);
    LIST(ClothMoment, All);
    LIST(const ClothMoment *, Before);
    All first = {0};
    Before before = {0};
    ZEROES(&own, first, into + 1);
    Moments w = *o->moments;
    w.m = &own; w.into = &o->moments->c->frames.p[0]; w.steps = into; w.out = first.p;
    share(into + 1, 4, threads, moments, &w);
    *x = (D3s){0};
    *v = (D3s){0};
    SIZED(m, *x, w.rest.n);
    ZEROES(m, *v, w.rest.n);
    for (size_t i = 0; i < x->n; i++) x->p[i] = wide(first.p[0].stiff.p[i]);
    for (size_t i = 0; i < first.n; i++) PUSH(&own, before, &first.p[i]);
    for (size_t i = 0; i <= o->wait; i++) PUSH(&own, before, &o->own[0]);
    ClothRings at;
    Why bad = cloth_sway(&own, o->loose, *x, *v, before.p, before.n, &at);
    if (bad) bad = cloth_why(m, "%s", bad);
    mem_close(&own);
    return bad;
}
static float up_by(const Ids *low, const D3s *x, V3s stiff, float high) {
    float s = -0.f;
    for (size_t i = 0; i < low->n; i++) s += (float)x->p[low->p[i]].c[2] - stiff.p[low->p[i]].c[2];
    return s / (float)(low->n ? low->n : 1) / high;
}
static float thrown_by(const Ids *low, const FrameAts *at, const ClothMoment *own, size_t per, float high) {
    float n = 0.f, all = 0.f;
    for (size_t i = 0; i < at->n; i += 4) for (size_t k = 0; k < low->n; k++) { n += 1.f; all += at->p[i].p[low->p[k]].c[2] - own[i * per].stiff.p[low->p[k]].c[2]; }
    return all / mostf(n, 1.f) / high;
}
static void back_by(D3s x, D3 gone) { for (size_t i = 0; i < x.n; i++) x.p[i] = dsub(x.p[i], gone); }
LIST(ClothMoment, OwnMoments);
LIST(const ClothMoment *, EachMoment);
/// Whether it loops: a clip read from a file does not say so; one that ends as it starts does.
static bool comes_round(const Figure *f, const Clip *c) {
    const size_t n = c->frames.n;
    if (c->looped || n <= 8) return c->looped;
    bool is = true;
    Pose a = c->frames.p[0], b = c->frames.p[n - 1];
    for (size_t j = 0; j < a.n && j < b.n && is; j++) {
        float d = -0.f;
        for (int i = 0; i < 4; i++) d += a.p[j].r.c[i] * b.p[j].r.c[i];
        is = fabsf(d) > 0.9998f && (AT(f->joints, j).parent == NO_BONE || len(sub(a.p[j].t, b.p[j].t)) < 0.01f);
    }
    return is;
}
/// Gone through, but for `by`, which the body's own clip says.
static SweptRun gone_through(Mem *m, const Figure *f, const struct Sway *s, const Clip *c, size_t clip, const SweptDones *over, V3 wind, float k, bool care, bool quick, unsigned threads) {
    SweptRun out = {.care = care};
    Mem own;
    mem_open(&own);
    const bool rope = s->rope, gentle = quick && !care && !rope;                // for a draft a skirt on one who only stands goes from frame to frame
    size_t per = place((double)mostf(roundf((gentle ? RATE / 4.f : quick ? RATE / 2.f : RATE) / c->fps), 1.f));
    const float rate = c->fps * (float)per;
    const size_t n = c->frames.n, last = (n - 1) * per;
    const bool looped = out.looped = comes_round(f, c);
    Moments w = {.m = &own, .f = f, .s = s, .c = c, .over = over, .clip = clip, .per = per, .rate = rate, .k = k, .still = rig_rest(&own, f)};
    if (rope) { w.rest = s->nodes; SIZED(&own, w.holds, w.rest.n); FILL(w.holds, rig_whole(s->holder)); } else { w.rest = s->s.sheet.mesh.at; w.holds = s->s.sheet.skin; }
    const V3s rest = w.rest;
    int32_t top = INT32_MIN;
    for (size_t i = 0; i < w.holds.n; i++) if (rank(w.holds.p[i].c[0].by) >= top) { top = rank(w.holds.p[i].c[0].by); w.holder = w.holds.p[i].c[0].bone; }
    // What stands round it in the clip, which does not move.
    Tri3s stands = {0}, none = {0};
    float floor_ = 0.f;
    const bool floored = swept_stands(&own, c, k, &stands, &floor_);
    OwnMoments moments_ = {0};
    ZEROES(&own, moments_, last + 1);
    const ClothMoment *mine = w.out = moments_.p;
    share(last + 1, 4, threads, moments, &w);
    // A long loop is gone through once for a draft: it hung quiet before it began.
    const bool once = quick && looped && (float)last > 2.f * rate;
    // From how it hangs at rest into the first pose, and a while there.
    const size_t into = place((double)(rate * (care ? 1.2f : 0.5f))), wait = place((double)(rate * (looped && !once ? 0.1f : care ? 1.4f : 0.8f)));
    ClothSewn body = {0};
    if (!rope) {
        ClothPattern p = {.tris = dress_tris(&own, &s->s.sheet.mesh), .sided = true};
        SIZED(&own, p.at, rest.n);
        for (size_t i = 0; i < rest.n; i++) p.at.p[i] = wide(rest.p[i]);
        ZEROES(&own, p.flat, p.tris.n);
        SIZED(&own, p.sides, p.tris.n);
        for (size_t t = 0; t < p.tris.n; t++) for (int q = 0; q < 3; q++) p.sides.p[t].l[q] = (double)len(sub(AT(rest, p.tris.p[t].v[q]), AT(rest, p.tris.p[t].v[(q + 1) % 3])));
        RFabric fabric = s->s.fabric;
        fabric.bend = fabric.bend * STIFF;
        body = cloth_body(&own, &p, &fabric, (double)STEP, 0.);
    } else {
        for (size_t i = 1; i < rest.n; i++) PUSH(&own, body.ties, (Tie){{(uint32_t)i - 1, (uint32_t)i}, (double)len(sub(rest.p[i], rest.p[i - 1])), 1e6});
        SIZED(&own, body.mass, rest.n);
        SIZED(&own, body.at, rest.n);
        for (size_t i = 0; i < rest.n; i++) body.at.p[i] = wide(rest.p[i]);
        FILL(body.mass, 0.05);
    }
    const double amount = s->swing.amount;
    Reals free_ = {0}, gap = {0};
    SIZED(&own, free_, rest.n);
    float along = 0.f;
    for (size_t i = 0; i < rest.n; i++) {
        // A knee that comes up goes further from where the cloth would hang than the cloth is let go for a walk: held to that it would be
        // drawn into the knee.
        if (!rope) free_.p[i] = (double)AT(s->s.free, i) * (care ? 2. : 1.);
        else if (!i) free_.p[0] = 0.;
        else { along += len(sub(rest.p[i], rest.p[i - 1])); free_.p[i] = (double)along * 1.5; }
    }
    // As near to what it lies on as it was at rest: the body's faces, then those of each sheet under it, by where each point is in a moment's wall.
    Tris tris = dress_tris(&own, &s->wall.mesh);
    V3s made = COPY_OF(&own, s->wall.mesh.at);
    for (size_t d = 0; d < over->n; d++) {
        const SweptDone *o = &over->p[d];
        uint32_t base = (uint32_t)made.n;
        for (size_t t = 0; t < o->tris.n; t++) PUSH(&own, tris, (Tri){{o->tris.p[t].v[0] + base, o->tris.p[t].v[1] + base, o->tris.p[t].v[2] + base}});
        V3s ups = {0}, at = COPY_OF(&own, o->rest);
        SIZED(&own, ups, at.n);
        outside(o, at.p, ups.p);
        APPEND(&own, made, at);
    }
    Bvh tree = tree_of(&own, made, tris, threads);
    Ids hung = {0};
    SIZED(&own, gap, rest.n);
    SIZED(&own, hung, rest.n);
    for (size_t i = 0; i < rest.n; i++) {
        const V3 p = rest.p[i];
        const float near = rope ? AT(s->thick, i) : care ? 0.014f : 0.009f;
        Near at;
        if (!bvh_nearest(&tree, p, near, &at)) {
            // A lock that goes under a hood is further in than it is thick: there it stays, and is not driven out through the cloth. In is
            // where most ways out come to a back.
            int backs = 0;
            if (rope) for (int q = 0; q < 6; q++) {
                V3 way = v3(0.f, 0.f, 0.f);
                Hit h;
                way.c[q / 2] = q % 2 ? -1.f : 1.f;
                backs += bvh_ray(&tree, p, way, 0.6f, &h) && dot(side_out(&tree.tris.p[h.tri]), way) > 0.f;
            }
            gap.p[i] = backs > 3 && bvh_nearest(&tree, p, REACH, &at) ? (double)-at.d : (double)near;
        } else {
            // Folded over a knee, cloth as near the skin as it may be at rest would show it between its points; and its bones and shapes bring
            // one point in twenty no nearer than 11 mm to where it went.
            const float least_ = care && !rope ? 0.012f : 0.002f;
            if (dot(sub(p, at.at), side_out(&tree.tris.p[at.tri])) > 0.f) gap.p[i] = (double)mostf(at.d, least_);
            else gap.p[i] = rope ? (double)-at.d : care ? (double)least_ : 0.002;
        }
        hung.p[i] = NO_POINT;
        if (care && !rope && bvh_nearest(&tree, p, 0.12f, &at)) {
            const uint32_t *t = tris.p[at.tri].v;
            float best = 0.f;
            for (int q = 0; q < 3; q++) { float d = len(sub(AT(made, t[q]), at.at)); if (!q || rank(d) < rank(best)) { best = d; hung.p[i] = t[q]; } }
        }
    }
    // A chain goes through the air for long; a broad thing on a line of bones (a tabard, a banner) is slowed by it as cloth is.
    double air = 4.;
    if (rope) { float t = -0.f; for (size_t i = 0; i < s->thick.n; i++) t += s->thick.p[i]; air = 1.5 + 30. * (double)withinf(t / (float)(s->thick.n ? s->thick.n : 1) - 0.02f, 0.f, 0.1f); }
    // What is stiffer than its cloth is drawn back to how it was made.
    const ClothLoose loose = {
        .body = &body, .free = free_, .over = hung, .back = !rope && amount < 1. ? (1. / amount - 1.) * 10. : 0., .spring = rope ? 40. / amount : 0., .gap = gap, .wall = tris, .stands = care ? stands : none,
        .wind = d3((double)(wind.c[0] / k), (double)(wind.c[1] / k), (double)(wind.c[2] / k)), .floored = floored && care, .floor = (double)(floor_ / k), .care = care, .blow = (double)k, .air = air, .rate = (double)rate,
        .steps = gentle ? 10 : quick ? 8 : 5, .threads = threads,
    };
    Settling how = {&loose, &w, mine, wait};
    D3s x, v;
    if ((out.bad = settled(&own, &how, into, threads, &x, &v))) goto done;
    // The lowest points of a sheet, and how high it is.
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t i = 0; i < rest.n; i++) { lo = leastf(lo, rest.p[i].c[2]); hi = mostf(hi, rest.p[i].c[2]); }
    Ids low = {0};
    for (size_t i = 0; i < rest.n; i++) if (free_.p[i] > 0. && rest.p[i].c[2] < lo + 0.15f * (hi - lo)) PUSH(&own, low, (uint32_t)i);
    const float high = mostf(hi - lo, 0.05f);
    if (!rope) {
        // A cape that a shoulder plate threw over the other shoulder as the arm came down lies there for good: how far its lowest points are up
        // from where it would hang, of how high it is. Brought there slower it hangs, and of all tries the one that hangs best is it.
        float least_ = up_by(&low, &x, mine[0].stiff, high);
        for (size_t slower = 2; slower <= 4 && !(least_ < THROWN); slower += 2) {
            D3s a, b;
            if ((out.bad = settled(&own, &how, into * slower, threads, &a, &b))) goto done;
            float up = up_by(&low, &a, mine[0].stiff, high);
            if (up < least_) { least_ = up; x = a; v = b; }
        }
    }
    EachMoment all = {0};
    for (size_t i = 0; i <= last; i++) PUSH(&own, all, &mine[i]);
    ClothRings at = {0};
#define GO(to) do { if ((out.bad = cloth_sway(&own, &loose, x, v, all.p, all.n, &(to)))) goto done; } while (0)
    GO(at);
    const D3 went = dsub(wide(mine[last].stiff.p[0]), wide(mine[0].stiff.p[0]));
    // One that goes somewhere starts again from where it began.
    const D3 gone = dlen(went) > 0.05 ? d3(went.c[0], went.c[1], 0.) : d3(0., 0., 0.);
    if (quick && looped && last > 0) {
        // The second time round, as it goes on from the first; its end does not quite meet its start.
        if (!once) {
            if (dlen(went) > 0.05) for (size_t i = 0; i < x.n; i++) x.p[i] = d3(x.p[i].c[0] - went.c[0], x.p[i].c[1] - went.c[1], x.p[i].c[2]);
            GO(at);
        }
    } else if (looped && last > 0) {
        // Round and round until it comes back to where it was; what is left is spread over the loop.
        size_t most_ = place((double)ceilf(8.f / mostf(clip_length(c), 0.2f)));
        most_ = most_ < 3 ? 3 : most_ > 12 ? 12 : most_;
        ClothRings before = {0}, next = {0};                                    // the time round before this one, when this one went on from where it ended
        bool mixed = false, has = false;
        for (size_t turn = 0; turn < most_; turn++) {
            back_by(x, gone);
            D3s fx = COPY_OF(&own, x), fv = COPY_OF(&own, v);
            before = at;
            has = !mixed;
            GO(at);
            double d = -0.;
            for (size_t i = 0; i < fx.n; i++) { double l = dlen(dsub(AT(at.p[last], i), dadd(fx.p[i], gone))); d += l * l; }
            out.gap = (float)sqrt(d / (double)at.p[last].n);
            if (out.gap < 0.002f || turn + 1 == most_) break;
            // What swings one way in one round and the other way in the next never meets itself; from between the two it does.
            if (turn > 1) {
                for (size_t i = 0; i < x.n; i++) for (int q = 0; q < 3; q++) { x.p[i].c[q] = (x.p[i].c[q] + (fx.p[i].c[q] + gone.c[q])) / 2.; v.p[i].c[q] = (v.p[i].c[q] + fv.p[i].c[q]) / 2.; }
                mixed = true;
            }
        }
        // The end of one time round is the start of the next: two of them, one going over into the other.
        if (has) { next = at; at = before; } else { back_by(x, gone); GO(next); }
        for (size_t i = 0; i <= last; i++) {
            double t = (double)i / (double)last;
            t = t * t * (3. - 2. * t);
            for (size_t j = 0; j < at.p[i].n; j++) for (int q = 0; q < 3; q++) { double a = AT(next.p[i], j).c[q], b = at.p[i].p[j].c[q]; at.p[i].p[j].c[q] = a + (b - a) * t; }
        }
    }
    if (looped && last > 0) {
        // What a collar puts out of its way in the one moment and not in the next is shown elsewhere in the last than in the first, though it
        // swung round: the last of the loop goes over to where the first is.
        D3s left = {0};
        SIZED(&own, left, at.p[0].n);
        for (size_t i = 0; i < left.n; i++) left.p[i] = dsub(dadd(at.p[0].p[i], gone), AT(at.p[last], i));
        size_t many = place((double)(rate * 0.4f));
        many = many < 1 ? 1 : many > last ? last : many;
        for (size_t i = last - many; i <= last; i++) {
            double t = (double)(i + many - last) / (double)many;
            t = t * t * (3. - 2. * t);
            for (size_t j = 0; j < left.n; j++) for (int q = 0; q < 3; q++) at.p[i].p[j].c[q] = at.p[i].p[j].c[q] + left.p[j].c[q] * t;
        }
    }
    for (size_t i = 0; i <= last; i += per) {
        V3s to = {0};
        SIZED(m, to, at.p[i].n);
        for (size_t j = 0; j < to.n; j++) to.p[j] = thin3(at.p[i].p[j]);
        PUSH(m, out.at, to);
    }
    if (!rope && !care && amount > 0.3) {
        // Thrown over a shoulder in the clip itself, it stays up for all of it: held closer it hangs.
        const float was = thrown_by(&low, &out.at, mine, per, high);
        if (was > THROWN) {
            struct Sway closer = *s;
            closer.swing.amount = amount * SWEPT_CLOSER;
            SweptRun r = gone_through(m, f, &closer, c, clip, over, wind, k, care, quick, threads);
            if (r.bad || thrown_by(&low, &r.at, mine, per, high) < was) { mem_close(&own); return r; }
        }
    }
    for (size_t i = 0; i < out.at.n; i++) for (size_t j = 0; j < rest.n; j++) out.swings = mostf(out.swings, len(sub(out.at.p[i].p[j], mine[i * per].stiff.p[j])));
    if (!rope) {
        ZEROES(m, out.counts, out.at.n);
        for (size_t i = 0; i < out.at.n; i++) SIZED(m, out.counts.p[i], rest.n);
        Counts o = {&out.at, mine, per, tris, care, out.counts};
        share((out.at.n + 23) / 24, 1, threads, counts, &o);
    }
done:
#undef GO
    if (out.bad) out.bad = cloth_why(m, "%s", out.bad);
    mem_close(&own);
    return out;
}

// ---- one that was gone through before
/// The bones that a skin hangs on, those that hold these, and so on up: all that where it goes hangs on.
static void bones_of(const Figure *f, Flags on, Hangs skin) {
    for (size_t v = 0; v < skin.n; v++) for (int i = 0; i < HANGS; i++) if (skin.p[v].c[i].by != 0.f) for (size_t j = skin.p[v].c[i].bone; j != NO_BONE && !AT(on, j); j = f->joints.p[j].parent) on.p[j] = 1;
}
/// All it is told by but the clip and what comes with it, which is the same through all clips and by far the most of it.
SweptBase swept_base(Mem *keep, const Figure *f, const struct Sway *s) {
    SweptBase o = {0};
    Mem own, *m = &own;
    mem_open(m);
    HoardAsk a = hoard_ask("swept");
    const uint8_t rope = s->rope;
    HOARD_ONE(&a, rope);
    HOARD_ONE(&a, s->swing.amount);
    // Of the body only the bones it goes by: those of what else swings are others in every making.
    Ids to = {0};
    ZEROES(keep, o.on, f->joints.n);
    const Hang held = rig_whole(s->holder);
    const Hangs one = {(Hang *)(uintptr_t)&held, 1, 1};
    if (s->rope) bones_of(f, o.on, one); else bones_of(f, o.on, s->s.sheet.skin);
    bones_of(f, o.on, s->wall.skin);
    uint32_t many = 0;
    SIZED(m, to, o.on.n);
    for (size_t j = 0; j < o.on.n; j++) {
        to.p[j] = o.on.p[j] ? many++ : NO_POINT;
        if (!o.on.p[j]) continue;
        const Joint *x = &f->joints.p[j];
        const uint32_t up = x->parent == NO_BONE ? NO_POINT : AT(to, x->parent);
        HOARD_ONE(&a, up);
        HOARD_ONE(&a, x->rest);
    }
    HOARD_ONE(&a, many);
    if (s->rope) {
        const uint32_t by = AT(to, s->holder);
        HOARD_ONE(&a, by);
        HOARD_LIST(&a, s->nodes);
        HOARD_LIST(&a, s->thick);
    } else {
        Bytes fabric = {0};
        recipe_say_whole(m, &fabric, recipe_way_RFabric(), &s->s.fabric);
        HOARD_LIST(&a, fabric);
        HOARD_LIST(&a, s->s.sheet.mesh.at);
        HOARD_LIST(&a, dress_tris(m, &s->s.sheet.mesh));
        hoard_skin(&a, s->s.sheet.skin, to);
        HOARD_LIST(&a, s->s.free);
    }
    HOARD_LIST(&a, s->wall.mesh.at);
    HOARD_LIST(&a, dress_tris(m, &s->wall.mesh));
    hoard_skin(&a, s->wall.skin, to);
    o.key = hoard_key(&a);
    mem_close(m);
    return o;
}
static HoardKey known_by(const Figure *f, const SweptBase *base, const Clip *c, size_t clip, const SweptDones *over, V3 wind, float k, bool care, bool quick) {
    Mem own, *m = &own;
    mem_open(m);
    HoardAsk a = hoard_ask("swept in");
    HOARD_ONE(&a, base->key);
    const uint8_t is[] = {care, quick, comes_round(f, c)};
    HOARD_ONE(&a, is);
    HOARD_ONE(&a, k);
    HOARD_ONE(&a, wind);
    HOARD_ONE(&a, c->fps);
    Pose all = {0};
    for (size_t i = 0; i < c->frames.n; i++) for (size_t j = 0; j < base->on.n; j++) if (base->on.p[j]) PUSH(m, all, AT(c->frames.p[i], j));
    HOARD_ONE(&a, c->frames.n);
    HOARD_LIST(&a, all);
    // What swung under it, as it did in this clip.
    HOARD_ONE(&a, over->n);
    for (size_t d = 0; d < over->n; d++) {
        const SweptDone *o = &over->p[d];
        HOARD_ONE(&a, o->lift);
        HOARD_LIST(&a, o->rest);
        HOARD_LIST(&a, o->tris);
        const FrameAts *at = &AT(o->at, clip);
        HOARD_ONE(&a, at->n);
        for (size_t i = 0; i < at->n; i++) HOARD_LIST(&a, at->p[i]);
    }
    Tri3s stands = {0};
    float floor_ = 0.f;
    const uint8_t floored = swept_stands(m, c, k, &stands, &floor_);
    HOARD_ONE(&a, floored);
    HOARD_ONE(&a, floor_);
    HOARD_LIST(&a, stands);
    const HoardKey key = hoard_key(&a);
    mem_close(m);
    return key;
}
static void pack(Mem *m, Bytes *to, const SweptRun *r) {
    const uint8_t looped = r->looped;
    SHELF_ONE(m, to, looped);
    SHELF_ONE(m, to, r->gap);
    SHELF_ONE(m, to, r->swings);
    for (size_t i = 0; i < r->at.n; i++) SHELF_LIST(m, to, r->at.p[i]);
    for (size_t i = 0; i < r->counts.n; i++) SHELF_LIST(m, to, r->counts.p[i]);
}
/// `points`: how many swing; `n`: for how many frames. false: it is not that.
bool swept_kept(Mem *m, ShelfRead r, size_t points, size_t n, bool rope, SweptRun *out) {
    uint8_t looped;
    if (!shelf_that(&r, &looped, 1) || !SHELF_THAT(&r, out->gap) || !SHELF_THAT(&r, out->swings)) return false;
    out->looped = looped != 0;
    out->at = (FrameAts){0};
    out->counts = (FloatsList){0};
    for (size_t i = 0; i < n; i++) { V3s x = {0}; if (!SHELF_NEXT(m, &r, x) || x.n != points) return false; PUSH(m, out->at, x); }
    for (size_t i = 0; i < n && !rope; i++) { Floats x = {0}; if (!SHELF_NEXT(m, &r, x) || x.n != points) return false; PUSH(m, out->counts, x); }
    return !r.n;
}
SweptRun swept_run(Mem *m, const Figure *f, const struct Sway *s, const Clip *c, size_t clip, const SweptDones *over, V3 wind, float k, bool care, bool quick, unsigned threads, Hoard *hoard, const SweptBase *base) {
    SweptRun out = {.care = care};
    if (!c->frames.n) { out.bad = "a clip without a frame"; return out; }
    const size_t points = s->rope ? s->nodes.n : s->s.sheet.mesh.at.n;
    HoardKey key;
    ShelfRead there;
    bool had = false;
    if (hoard) {
        key = known_by(f, base, c, clip, over, wind, k, care, quick);
        had = hoard_had(hoard, &key, &there) && swept_kept(m, there, points, c->frames.n, s->rope, &out);
    }
    if (!had) out = gone_through(m, f, s, c, clip, over, wind, k, care, quick, threads);
    if (hoard && !had && !out.bad) {
        Mem own;
        Bytes b = {0};
        mem_open(&own);
        pack(&own, &b, &out);
        hoard_keep(hoard, &key, &b);
        mem_close(&own);
    }
    for (size_t i = 0; i < c->frames.n; i++) { Xfs by = {0}; rig_moves(m, f, c->frames.p[i], &by); PUSH(m, out.by, by); }
    return out;
}
