// See sight.h: what a check found as one sheet. The whole model with a number at each place, and close to the worst of them, each from where it is
// seen best: clay, with the faulty faces and edges themselves in magenta, and the same number in the words beside it.
#include "sight/in.h"
#include "view/folder.h"
#include "view/view.h"
#include "review/bones.h"
#include "mesh/bvh.h"

#define SAY(...) ask_say(m, __VA_ARGS__)
enum { CLOSE = 6, OF_ONE = 3, LESSER = 2, SAMPLES = 24, SMALL_ = 56 };
static const Rgba MARK = {{255, 0, 170, 255}}, NUMBER = {{255, 232, 60, 255}};

/// The body as it stands at one time.
typedef struct { const char *clip; float time; const Mesh *mesh; V3s bones; Bvh tree; } Still;
LIST(Still, Stills);
/// `more`: how many others like it lie beside it; `twin`: and one on the other side, as in a mirror; `besides`: what else is wrong with the same faces; `lines`, `faces`: its own, as it stands then; `in`: of each of the body's triangles whether it is one, for what
/// is known by how it looks; `size`: how far they reach; `across`, `turn`, `tilt`: what is looked at of it and from where, `worth`: how much of it one sees so; `over`: what covers it in `rest`, where it
/// `covers`; `gap`: how high it is over the ground
/// it should stand on, which is then seen from the side and drawn as a line.
typedef struct { const SightFault *f; size_t more, still; const char *besides; bool twin; V3 at; Tri3s faces; V3s lines; Flags in; Bvh over; const Mesh *rest; bool covers; float size, gap, across, turn, tilt, worth; } Shown;
LIST(Shown, Showns);
typedef struct { Mem *m; Star *s; const BodyOf *b; unsigned threads; float side; Stills stills; Showns l; } Sheet;

static V3 middle(const Tri3 *t) { return mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); }
static V3 way_of(const Tri3 *t) { return cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); }

/// What spoils a shape comes before what is only a picture's; a second place of a finding after the first of others like it.
static float key_of(const SightFault *f) {
    static const char *const LESS[] = {"uv", "tex", "normal", "coarse", "untouched", "flat", "degenerate", "size", "foot"};
    float k = f->error ? 0.f : 1.f;
    for (size_t i = 0; i < sizeof LESS / sizeof *LESS; i++) if (!strncmp(f->check, LESS[i], strlen(LESS[i]))) k += 1.f;
    return k + (float)f->nth * 0.3f;
}
static bool same(const char *a, const char *b) { return a == b || (a && b && !strcmp(a, b)); }
static bool still_of(Sheet *k, const SightFault *f, size_t *out) {
    Mem *m = k->m;
    for (size_t i = 0; i < k->stills.n; i++) if (same(k->stills.p[i].clip, f->clip) && (!f->clip || k->stills.p[i].time == f->time)) { *out = i; return true; }
    ReviewStand at;
    const char *why;
    if (!review_stand(m, k->s, k->b, (ReviewWhen){f->clip, f->time}, k->threads, &at, &why)) return false;
    *out = k->stills.n;
    PUSH(m, k->stills, ((Still){f->clip, f->time, at.mesh, at.bones, bvh_new(m, mesh_tri3s(m, at.mesh->at, at.mesh->corners), k->threads)}));
    return true;
}
// ---- which faces
static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }
static const char *part_of(const BodyOf *b, size_t t) { return t < b->part.n && b->part.p[t] < b->parts.n ? b->parts.p[b->part.p[t]].name : ""; }
static const char *mat_of(const BodyOf *b, size_t t) {
    const Layer *l = mesh_layer(b->mesh, "mat");
    return l && l->data.kind == OF_U32 && AT(l->data.u32, t) < b->mats.n ? b->mats.p[l->data.u32.p[t]] : "";
}
/// `Top` is the part `Top_wear` too: a figure's parts are called after what they are made of.
static bool is_of(const BodyOf *b, size_t t, const char *name) {
    const char *part = part_of(b, t);
    const size_t n = strlen(name);
    return (!strncmp(part, name, n) && (!part[n] || part[n] == '_')) || !strcmp(mat_of(b, t), name);
}
/// Of what comes through something, only what that covers at rest, or lies close behind of now: an arm below a sleeve is bare as it should be.
/// Told for each point that is seen, for a large face lies half below it.
static void uncovered(Sheet *k, Shown *o, const Mesh *now) {
    Mem *m = k->m;
    Tri3s over = {0};
    o->rest = o->f->clip ? k->b->mesh : now;
    for (size_t t = 0; t < o->in.n; t++) if (is_of(k->b, t, o->f->by)) PUSH(m, over, review_tri(o->rest, t));
    if (!over.n) return;
    o->over = bvh_new(m, over, k->threads);
    o->covers = true;
}
static bool was_covered(const Shown *o, const Mesh *now, size_t t, V3 at, float side) {
    const Tri3 q = review_tri(now, t), r = review_tri(o->rest, t);
    const V3 w = see_weights(at, q.p[0], q.p[1], q.p[2]), p = add(add(mul(r.p[0], w.c[0]), mul(r.p[1], w.c[1])), mul(r.p[2], w.c[2])), out = unit(way_of(&r)), way = o->f->clip ? out : mul(out, -1.f);
    return isfinite(len(p)) && isfinite(len(way)) && bvh_meets(&o->over, add(p, mul(way, 1e-4f * side)), way, 0.05f * side);
}
/// Of one the check gave no faces of, by what kind of fault it is.
static void found(Sheet *k, Shown *o, float reach) {
    Mem *m = k->m;
    const Still *s = &AT(k->stills, o->still);
    const SightFault *f = o->f;
    const size_t n = s->mesh->corners.n / 3;
    Near near;
    if (f->how == SIGHT_HERE || !bvh_nearest(&s->tree, o->at, FLT_MAX, &near)) return;
    SIZED(m, o->in, n);
    FILL(o->in, 0);
    if (f->how == SIGHT_PIECE) {
        // Points in one place are one.
        const Mesh w = mesh_weld(m, &(Mesh){.at = s->mesh->at, .corners = s->mesh->corners, .from = s->mesh->from}, mostf(1e-5f * k->side, 1e-6f), k->threads);
        if (w.corners.n != n * 3) return;
        Ids up = {0};
        SIZED(m, up, w.at.n);
        for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
        for (size_t c = 0; c < n * 3; c++) { const uint32_t a = top(up, w.corners.p[c - c % 3]), b = top(up, w.corners.p[c]); if (a != b) up.p[a > b ? a : b] = a > b ? b : a; }
        const uint32_t is = top(up, AT(w.corners, near.tri * 3));
        for (size_t t = 0; t < n; t++) o->in.p[t] = top(up, w.corners.p[t * 3]) == is;
        return;
    }
    const Tri3 at = review_tri(s->mesh, near.tri);
    const V3 way = unit(way_of(&at));
    for (size_t t = 0; t < n; t++) {
        const Tri3 q = review_tri(s->mesh, t);
        const V3 mid = middle(&q);
        if (f->how == SIGHT_SIDE) { o->in.p[t] = dot(unit(way_of(&q)), way) > 0.9995f && fabsf(dot(sub(mid, at.p[0]), way)) < 1e-3f * k->side; continue; }
        bool in = len(sub(nearest_on(o->at, &q), o->at)) < reach;
        if (in && f->of) in = is_of(k->b, t, f->of);
        if (in && f->how == SIGHT_DRAWN && f->clip) {
            const Tri3 r = review_tri(k->b->mesh, t);
            float by = 0.f;
            for (size_t e = 0; e < 3; e++) by = mostf(by, len(sub(q.p[(e + 1) % 3], q.p[e])) / mostf(len(sub(r.p[(e + 1) % 3], r.p[e])), 1e-4f * k->side));
            in = by > 1.6f;
        }
        o->in.p[t] = in;
    }
    if (f->how == SIGHT_BARE && f->by) uncovered(k, o, s->mesh);
}
typedef struct { V3 at; uint32_t line; } End;
static int by_place(const void *a, const void *b) {
    const End *x = a, *y = b;
    for (int k = 0; k < 3; k++) if (x->at.c[k] != y->at.c[k]) return x->at.c[k] < y->at.c[k] ? -1 : 1;
    return x->line < y->line ? -1 : x->line > y->line;
}
/// The edges of the one rim whose middle is there.
static void rim_of(Sheet *k, Shown *o) {
    Mem *m = k->m;
    const V3s *l = o->f->lines;
    const size_t n = l->n / 2;
    LIST(End, Ends);
    Ends ends = {0};
    Ids up = {0};
    V3s mid = {0};
    Floats all = {0};
    for (uint32_t i = 0; i < n; i++) { PUSH(m, ends, ((End){l->p[i * 2], i})); PUSH(m, ends, ((End){l->p[i * 2 + 1], i})); PUSH(m, up, i); PUSH(m, mid, v3(0.f, 0.f, 0.f)); PUSH(m, all, 0.f); }
    if (!n) return;
    if (ends.p) qsort(ends.p, ends.n, sizeof *ends.p, by_place);
    for (size_t i = 1; i < ends.n; i++) if (!memcmp(&ends.p[i].at, &ends.p[i - 1].at, sizeof(V3))) { const uint32_t a = top(up, ends.p[i].line), b = top(up, ends.p[i - 1].line); if (a != b) up.p[a > b ? a : b] = a > b ? b : a; }
    for (uint32_t i = 0; i < n; i++) { const uint32_t r = top(up, i); const float w = len(sub(l->p[i * 2 + 1], l->p[i * 2])) + 1e-12f; AT(mid, r) = add(AT(mid, r), mul(lerp(l->p[i * 2], l->p[i * 2 + 1], .5f), w)); AT(all, r) += w; }
    size_t best = SIZE_MAX;
    float off = FLT_MAX;
    for (size_t i = 0; i < n; i++) if (AT(up, i) == i) { const float d = len(sub(mul(AT(mid, i), 1.f / AT(all, i)), o->at)); if (d < off) { off = d; best = i; } }
    for (uint32_t i = 0; i < n; i++) if (best != SIZE_MAX && top(up, i) == best) { PUSH(m, o->lines, l->p[i * 2]); PUSH(m, o->lines, l->p[i * 2 + 1]); }
}
static void marks_of(Sheet *k, Shown *o) {
    Mem *m = k->m;
    const SightFault *f = o->f;
    const float reach = f->reach > 0.f ? f->reach : 0.05f * k->side;
    for (size_t i = 0; f->faces && i < f->faces->n; i++) if (len(sub(nearest_on(o->at, &f->faces->p[i]), o->at)) < reach) PUSH(m, o->faces, f->faces->p[i]);
    for (size_t i = 0; f->how != SIGHT_RIM && f->lines && i + 1 < f->lines->n; i += 2) if (len(sub(lerp(f->lines->p[i], f->lines->p[i + 1], .5f), o->at)) < reach) { PUSH(m, o->lines, f->lines->p[i]); PUSH(m, o->lines, f->lines->p[i + 1]); }
    if (f->how == SIGHT_RIM && f->lines) rim_of(k, o);
    if (!o->faces.n && !o->lines.n) found(k, o, reach);
    // Looked at so near that they fill a good part of it, with enough round them to know the place by.
    const Mesh *s = AT(k->stills, o->still).mesh;
    for (size_t i = 0; i < o->faces.n; i++) for (int c = 0; c < 3; c++) o->size = mostf(o->size, len(sub(o->faces.p[i].p[c], o->at)));
    for (size_t i = 0; i < o->lines.n; i++) o->size = mostf(o->size, len(sub(o->lines.p[i], o->at)));
    if (f->how == SIGHT_PIECE || f->how == SIGHT_SIDE) for (size_t t = 0; t < o->in.n; t++) if (o->in.p[t]) { const Tri3 q = review_tri(s, t); for (int c = 0; c < 3; c++) o->size = mostf(o->size, len(sub(q.p[c], o->at))); }
    // A long face or a large piece is wrong only round the place.
    if (f->reach > 0.f && f->how != SIGHT_RIM) o->size = leastf(o->size, 1.5f * f->reach);
    if (!isfinite(o->size)) o->size = 0.f;
}

// ---- from where
static View close_view(V3 at, float turn, float tilt, float across) {
    View v = eye_view();
    v.lens = 85.f;
    v.turn = turn;
    v.tilt = tilt;
    v.to = (MaybeV3){true, at};
    v.from = (MaybeV3){true, add(at, mul(sight_toward(turn, tilt), across * v.lens / 36.f))};
    return v;
}
/// Whether a pixel shows a faulty face: `back` those seen from their wrong side.
static bool shows(const Sheet *k, const Shown *o, const Mesh *s, const SeeCam *cam, const SeeSeen *g, size_t i) {
    const uint32_t t = g->tri.p[i];
    if (t == SEE_NONE || !AT(o->in, t)) return false;
    if (o->f->how != SIGHT_BACK && !o->covers) return true;
    V3 at, ray;
    see_ray(cam, ((float)(i % g->w) + .5f) / (float)g->w, ((float)(i / g->w) + .5f) / (float)g->h, &at, &ray);
    if (o->covers) return was_covered(o, s, t, add(at, mul(ray, AT(g->z, i) / -dot(ray, cam->eye.back))), k->side);
    const Tri3 q = review_tri(s, t);
    return dot(way_of(&q), ray) > 0.f;
}
/// How much of a fault is seen from there, 0 to 1.
static float worth_of(Sheet *k, const Shown *o, float turn, float tilt, float across, V3 way) {
    const Still *s = &AT(k->stills, o->still);
    const V3 to = sight_toward(turn, tilt);
    const float dist = across * 85.f / 36.f, off = 2e-3f * k->side;
    if (o->in.n) {
        Mem own;
        mem_open(&own);
        const size_t size[2] = {SMALL_, SMALL_};
        const View v = close_view(o->at, turn, tilt, across);
        const SeeCam cam = see_around(&own, &o->at, 1, &v, size);
        const SeeSeen g = see_seen(&own, s->mesh, &cam, size, NULL, k->threads);
        size_t is = 0;
        for (size_t i = 0; i < g.tri.n; i++) is += shows(k, o, s->mesh, &cam, &g, i);
        mem_close(&own);
        return (float)is / (float)(SMALL_ * SMALL_);
    }
    float sum = 0.f;
    size_t many = 0;
    const size_t faces = o->faces.n, all = faces ? faces : o->lines.n / 2;
    for (size_t i = 0; i < (all ? all < SAMPLES ? all : SAMPLES : 1); i++) {
        const size_t j = all > SAMPLES ? i * all / SAMPLES : i;
        const V3 p = faces ? middle(&o->faces.p[j]) : all ? lerp(o->lines.p[j * 2], o->lines.p[j * 2 + 1], .5f) : o->at;
        many++;
        if (bvh_meets(&s->tree, add(p, mul(to, off)), to, dist - off)) continue;
        // A face is seen by its front; an edge from any side, a hole best from where one sees into it.
        const V3 n = faces ? unit(way_of(&o->faces.p[j])) : way;
        const float facing = dot(n, to);
        sum += faces ? fabsf(facing) * 0.9f + 0.1f : 0.35f + 0.65f * mostf(facing, 0.f);
    }
    return many ? sum / (float)many : 0.f;
}
/// Which way the surface looks at a fault.
static V3 facing_of(const Sheet *k, const Shown *o) {
    const Still *s = &AT(k->stills, o->still);
    V3 sum = v3(0.f, 0.f, 0.f);
    Near near;
    for (size_t i = 0; i < o->faces.n; i++) sum = add(sum, way_of(&o->faces.p[i]));
    // The faces round a hole go round it the one way: which way it looks.
    if (!strcmp(o->f->check, "hole") || !strcmp(o->f->check, "open")) for (size_t i = 0; i + 1 < o->lines.n; i += 2) sum = add(sum, cross(sub(o->lines.p[i + 1], o->at), sub(o->lines.p[i], o->at)));
    if (len(sum) > 1e-12f && isfinite(len(sum))) return unit(sum);
    if (!bvh_nearest(&s->tree, o->at, FLT_MAX, &near)) return sight_toward(35.f, 25.f);
    const Tri3 q = review_tri(s->mesh, near.tri);
    const V3 n = way_of(&q);
    return len(n) > 0.f && isfinite(len(n)) ? unit(n) : sight_toward(35.f, 25.f);
}
static void best_way(Sheet *k, Shown *o) {
    static const float TRY[][2] = {{0.f, 0.f}, {30.f, 0.f}, {-30.f, 0.f}, {0.f, 25.f}, {0.f, -25.f}, {40.f, 25.f}, {-40.f, 25.f}, {60.f, 0.f}, {-60.f, 0.f}, {50.f, -25.f}, {-50.f, -25.f}};
    static const float ROUND[][2] = {{35.f, 25.f}, {-35.f, 25.f}, {145.f, 25.f}, {-145.f, 25.f}, {0.f, 0.f}, {90.f, 0.f}, {180.f, 0.f}, {-90.f, 0.f}, {0.f, 80.f}, {0.f, -80.f}, {35.f, -30.f}, {-35.f, -30.f}, {145.f, -30.f}, {-145.f, -30.f}};
    const V3 way = facing_of(k, o);
    const float t0 = 57.29578f * atan2f(way.c[0], -way.c[1]), u0 = o->gap > 0.f ? 0.f : withinf(57.29578f * asinf(withinf(way.c[2], -1.f, 1.f)), -80.f, 80.f);
    const float asked = o->f->from ? 0.02f : 0.f;
    const size_t near = sizeof TRY / sizeof *TRY, all = near + sizeof ROUND / sizeof *ROUND;
    o->worth = -1.f;
    if (asked > 0.f) { o->turn = o->f->turn; o->tilt = o->f->tilt; o->worth = worth_of(k, o, o->turn, o->tilt, o->across, way); if (o->worth > asked) return; }
    for (size_t i = 0; i < all && o->worth < 0.9f; i++) {
        if (o->gap > 0.f && (i < near ? TRY[i][1] : ROUND[i - near][1]) != 0.f) continue;
        const float a = i < near ? t0 + TRY[i][0] : ROUND[i - near][0], b = i < near ? withinf(u0 + TRY[i][1], -85.f, 85.f) : ROUND[i - near][1], w = worth_of(k, o, a, b, o->across, way);
        if (w > o->worth + 0.02f) { o->worth = w; o->turn = a; o->tilt = b; }
    }
}

typedef struct { const char *check; size_t n, shown; } Among;
LIST(Among, Amongs);
static Among *kind_of(Mem *m, Amongs *l, const char *check) {
    for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].check, check)) return &l->p[i];
    PUSH(m, *l, ((Among){check, 0, 0}));
    return &l->p[l->n - 1];
}
static float low_of(const Mesh *s) { float z = FLT_MAX; for (size_t i = 0; i < s->at.n; i++) z = leastf(z, s->at.p[i].c[2]); return z; }
/// The worst of them, those of one kind that lie together as one. `every`: no more than a few of one check otherwise. Which were left out, and how many of each.
static Amongs chosen(Sheet *k, const SightFaults *l, bool every) {
    Mem *m = k->m;
    Flags done = {0};
    Showns hidden = {0};
    Amongs left = {0};
    SIZED(m, done, l->n);
    FILL(done, 0);
    for (size_t round_ = 0; round_ < l->n; round_++) {
        size_t at = SIZE_MAX, still, i = 0;
        for (size_t j = 0; j < l->n; j++) if (!done.p[j] && (at == SIZE_MAX || key_of(&l->p[j]) < key_of(&l->p[at]))) at = j;
        const SightFault *f = &AT(*l, at);
        done.p[at] = 1;
        bool twin = false;
        for (; i < k->l.n; i++) {
            const Shown *o = &k->l.p[i];
            if (strcmp(o->f->check, f->check) || !same(o->f->clip, f->clip) || o->f->bone || f->bone) continue;
            if (len(sub(o->at, f->at)) < 0.06f * k->side) break;
            if ((twin = len(sub(o->at, v3(-f->at.c[0], f->at.c[1], f->at.c[2]))) < 0.02f * k->side)) break;
        }
        if (i < k->l.n) { if (twin) k->l.p[i].twin = true; else k->l.p[i].more++; continue; }
        // A place that is none, or nowhere near it.
        const bool lost = !f->bone && !(len(f->at) < 1e6f);
        if (lost || k->l.n == CLOSE || (!every && kind_of(m, &left, f->check)->shown >= (f->error ? OF_ONE : LESSER)) || !still_of(k, f, &still)) { kind_of(m, &left, f->check)->n++; continue; }
        Shown o = {.f = f, .still = still, .at = f->at};
        const size_t joints = f->bone ? review_joints(k->b) : 0;
        for (size_t j = 0; j < joints && j < k->stills.p[still].bones.n; j++) if (!strcmp(review_joint(k->b, j), f->bone)) o.at = k->stills.p[still].bones.p[j];
        // Of what goes into something near a bone: its own end there, not the bone.
        if (f->bone && f->of) {
            const Mesh *now = k->stills.p[still].mesh;
            V3 to = o.at;
            float off = FLT_MAX;
            for (size_t t = 0; t < now->corners.n / 3; t++) if (is_of(k->b, t, f->of)) { const Tri3 q = review_tri(now, t); const V3 p = nearest_on(o.at, &q); const float d = len(sub(p, o.at)); if (d < off) { off = d; to = p; } }
            o.at = to;
        }
        marks_of(k, &o);
        for (i = 0; i < k->l.n; i++) { const Shown *w = &k->l.p[i]; if (w->still == still && len(sub(w->at, o.at)) < 0.03f * k->side && o.size > 0.f && w->size < 2.f * o.size && o.size < 2.f * w->size) break; }
        if (i < k->l.n) { Shown *w = &k->l.p[i]; w->besides = SAY("%s; %s here too%s%s", w->besides ? w->besides : "", f->check, *f->says ? ": " : "", f->says); continue; }
        o.gap = !strcmp(f->check, "foot") ? o.at.c[2] - low_of(k->stills.p[still].mesh) : 0.f;
        o.across = o.gap > 0.f ? withinf(8.f * o.gap, 0.02f * k->side, 0.8f * k->side) : withinf(2.6f * o.size, 0.14f * k->side, 0.8f * k->side);
        o.turn = 35.f;
        o.tilt = 25.f;
        best_way(k, &o);
        if (o.covers && o.worth <= 0.f) { o.covers = false; best_way(k, &o); }
        // Nothing that looks like it: the place itself is to be seen.
        if ((f->how == SIGHT_BACK || f->how == SIGHT_DRAWN) && o.in.n && o.worth <= 0.f) { o.in.n = 0; best_way(k, &o); }
        // Of a finding's lesser places those that nobody sees come last.
        if (f->nth && !f->error && o.worth < 0.02f) { if (hidden.n < CLOSE) PUSH(m, hidden, o); else kind_of(m, &left, f->check)->n++; } else { PUSH(m, k->l, o); kind_of(m, &left, f->check)->shown++; }
    }
    for (size_t i = 0; i < hidden.n; i++) { Among *is = kind_of(m, &left, hidden.p[i].f->check); if (k->l.n < CLOSE && (every || is->shown < LESSER)) { PUSH(m, k->l, hidden.p[i]); is->shown++; } else is->n++; }
    return left;
}

// ---- drawn
static void over_(Rgba *to, Rgba c, float a) { for (int j = 0; j < 3; j++) to->c[j] = (uint8_t)place((double)((float)to->c[j] * (1.f - a) + (float)c.c[j] * a + .5f)); to->c[3] = 255; }
static void dab(SeePhoto *p, float x, float y, float r, Rgba c, float a) {
    if (!(fabsf(x) < 1e4f && fabsf(y) < 1e4f && r < 1e3f)) return;
    for (int64_t j = whole((double)floorf(y - r)); j <= whole((double)ceilf(y + r)); j++) for (int64_t i = whole((double)floorf(x - r)); i <= whole((double)ceilf(x + r)); i++) {
        if (i < 0 || j < 0 || i >= (int64_t)p->w || j >= (int64_t)p->h || hypotf((float)i + .5f - x, (float)j + .5f - y) > r + .3f) continue;
        over_(&p->px.p[(size_t)j * p->w + (size_t)i], c, a);
    }
}
/// The faulty faces and edges of one over a picture: what lies behind others is drawn too, faintly, only where none of it is seen. How many pixels were bare, and
/// how far from `mid` they reach, in pixels.
static size_t marked(Sheet *k, const Shown *o, const Mesh *s, const SeeCam *cam, SeePhoto *p, float *far) {
    Mem own;
    mem_open(&own);
    const size_t size[2] = {p->w * 2, p->h * 2};
    const SeeSeen g = see_seen(&own, s, cam, size, NULL, k->threads);
    const V2 mid = see_at(cam, o->at);
    Flags bare = {0}, under = {0};
    size_t seen = 0, any = 0;
    SIZED(&own, bare, p->px.n);
    SIZED(&own, under, p->px.n);
    FILL(bare, 0);
    FILL(under, 0);
    // How deep a mark may lie under what is drawn and still be of it.
    const float skin = 1.5e-3f * k->side;
#define HIT(i, is) do { uint8_t *to_ = (is) ? &AT(bare, i) : &AT(under, i); if (*to_ < 4) ++*to_; } while (0)
    if (o->in.n) for (size_t i = 0; i < g.tri.n; i++) { if (shows(k, o, s, cam, &g, i)) HIT(i / size[0] / 2 * p->w + i % size[0] / 2, true); }
    Tri3s faces = o->faces;
    size_t bare_ = 0;
    for (size_t i = 0; o->in.n && i < bare.n; i++) bare_ += bare.p[i] > 1;
    const bool deep = o->f->bone && o->f->of;
    if (o->in.n && (deep || !bare_) && o->f->how != SIGHT_BACK) for (size_t t = 0; t < o->in.n; t++) if (o->in.p[t]) PUSH(&own, faces, review_tri(s, t));
    if (faces.n) {
        V3s at = {0};
        Tris t = {0};
        for (uint32_t i = 0; i < faces.n; i++) { for (int c = 0; c < 3; c++) PUSH(&own, at, faces.p[i].p[c]); PUSH(&own, t, ((Tri){{i * 3, i * 3 + 1, i * 3 + 2}})); }
        const Mesh only = mesh_of_tris(&own, at, t);
        const SeeSeen h = see_seen(&own, &only, cam, size, NULL, k->threads);
        for (size_t i = 0; i < h.tri.n; i++) if (h.tri.p[i] != SEE_NONE) HIT(i / size[0] / 2 * p->w + i % size[0] / 2, g.tri.p[i] == SEE_NONE || h.z.p[i] <= g.z.p[i] + skin);
    }
    for (size_t i = 0; i + 1 < o->lines.n; i += 2) {
        const V2 a = see_at(cam, o->lines.p[i]), b = see_at(cam, o->lines.p[i + 1]);
        const float l = hypotf((b.c[0] - a.c[0]) * (float)size[0], (b.c[1] - a.c[1]) * (float)size[1]);
        if (!(l < 4.f * (float)(size[0] + size[1]))) continue;
        const size_t steps = place((double)l) + 1;
        for (size_t q = 0; q <= steps; q++) {
            const V3 w = lerp(o->lines.p[i], o->lines.p[i + 1], (float)q / (float)steps);
            const V2 u = see_at(cam, w);
            if (!(u.c[0] >= 0.f && u.c[1] >= 0.f && u.c[0] < 1.f && u.c[1] < 1.f)) continue;
            const size_t x = place((double)(u.c[0] * (float)size[0])), y = place((double)(u.c[1] * (float)size[1])), j = y * size[0] + x;
            const bool is = AT(g.tri, j) == SEE_NONE || see_far(cam, w) <= AT(g.z, j) + skin;
            // Two pixels wide, so that a single edge is found.
            for (size_t d = 0; d < 4; d++) { const size_t c = x / 2 + d % 2, r = y / 2 + d / 2; if (c < p->w && r < p->h) { uint8_t *to = is ? &AT(bare, r * p->w + c) : &AT(under, r * p->w + c); *to = 4; } }
        }
    }
#undef HIT
    *far = 0.f;
    for (size_t i = 0; i < bare.n; i++) { seen += bare.p[i] > 1; any += AT(g.tri, i / p->w * 2 * size[0] + i % p->w * 2) != SEE_NONE; }
    // What covers much of it is tinted, so that its shape is still seen.
    const float dim = seen * 5 > any ? 0.55f : 1.f;
    for (size_t i = 0; i < bare.n; i++) {
        const bool open = seen && (!deep || bare.p[i]);
        const uint8_t is = open ? bare.p[i] : under.p[i];
        if (!is) continue;
        over_(&p->px.p[i], MARK, (open ? 0.78f : 0.42f) * dim * (float)is / 4.f);
        *far = mostf(*far, hypotf((float)(i % p->w) - mid.c[0] * (float)p->w, (float)(i / p->w) - mid.c[1] * (float)p->h));
    }
    mem_close(&own);
    return seen;
}
static void ringed(SeePhoto *p, V2 at, float r) {
    const float x = at.c[0] * (float)p->w, y = at.c[1] * (float)p->h;
    if (!isfinite(x + y) || fabsf(x) > 1e4f || fabsf(y) > 1e4f) return;
    for (int i = 0; i < 180; i++) { const float a = (float)i * 0.0349066f; dab(p, x + r * cosf(a), y + r * sinf(a), 0.6f, NUMBER, 0.8f); }
}

// ---- the whole of it
/// Where a fault of a clip is on the body at rest: the same place of the same face.
static V3 at_rest(const Sheet *k, const Shown *o) {
    const Still *s = &AT(k->stills, o->still);
    Near near;
    if (!s->clip || !bvh_nearest(&s->tree, o->at, FLT_MAX, &near)) return o->at;
    const Tri3 q = review_tri(s->mesh, near.tri), r = review_tri(k->b->mesh, near.tri);
    const V3 w = see_weights(near.at, q.p[0], q.p[1], q.p[2]);
    const V3 at = add(add(mul(r.p[0], w.c[0]), mul(r.p[1], w.c[1])), mul(r.p[2], w.c[2]));
    return isfinite(len(at)) ? at : r.p[0];
}
static bool bare_at(const Sheet *k, const Bvh *tree, const Shown *o, V3 at, V3 to) {
    const float off = 3e-3f * k->side;
    const bool own = !AT(k->stills, o->still).clip;
    const size_t n = !own ? 0 : o->faces.n ? o->faces.n : o->lines.n / 2, step = n / 12 + 1;
    size_t seen = 0, all = 0;
    for (size_t i = 0; i < n; i += step) { all++; seen += !bvh_meets(tree, add(o->faces.n ? middle(&o->faces.p[i]) : lerp(o->lines.p[i * 2], o->lines.p[i * 2 + 1], .5f), mul(to, off)), to, 4.f * k->side); }
    return all ? seen * 3 >= all : !bvh_meets(tree, add(at, mul(to, off)), to, 4.f * k->side);
}
/// Where its number stands: on it, for the middle of a wide rim or of what is bent lies on something else.
static V3 label_at(const Sheet *k, const Bvh *tree, const Shown *o, V3 at, V3 to) {
    const size_t n = AT(k->stills, o->still).clip ? 0 : o->faces.n ? o->faces.n : o->lines.n / 2, step = n / 60 + 1;
    V3 best = at;
    float off = FLT_MAX;
    for (size_t i = 0; i < n; i += step) {
        const V3 p = o->faces.n ? middle(&o->faces.p[i]) : lerp(o->lines.p[i * 2], o->lines.p[i * 2 + 1], .5f);
        const float d = len(sub(p, at));
        if (d < off && !bvh_meets(tree, add(p, mul(to, 3e-3f * k->side)), to, 4.f * k->side)) { off = d; best = p; }
    }
    return best;
}
typedef struct { const char *says; float turn, tilt; } Side;
/// One or two, one over the other, no higher than `high` in all; how wide they are.
static size_t whole_sheet(Sheet *k, SightPanels *to, const Sight *kit, size_t high) {
    static const Side SIDES[] = {{"3/4 front", 35.f, 25.f}, {"3/4 back", -145.f, 25.f}, {"3/4 front right", -35.f, 25.f}, {"3/4 back left", 145.f, 25.f}, {"front", 0.f, 5.f}, {"back", 180.f, 5.f}, {"left", 90.f, 5.f}, {"right", -90.f, 5.f},
        {"3/4 below", 35.f, -35.f}, {"3/4 back below", -145.f, -35.f}, {"top", 0.f, 85.f}, {"below", 0.f, -85.f}};
    enum { MANY = sizeof SIDES / sizeof *SIDES };
    Mem *m = k->m;
    const Mesh *s = k->b->mesh;
    const Bvh tree = bvh_new(m, mesh_tri3s(m, s->at, s->corners), k->threads);
    V3s at = {0};
    Flags told = {0};
    for (size_t i = 0; i < k->l.n; i++) { PUSH(m, at, at_rest(k, &k->l.p[i])); PUSH(m, told, 0); }
    size_t sides[2] = {0, 0}, n = 0, wide_ = 0;
    for (; n < 2; n++) {
        size_t best = 0;
        float most_ = 0.f;
        for (size_t q = 0; q < MANY; q++) {
            size_t is = 0;
            for (size_t i = 0; i < k->l.n; i++) is += !told.p[i] && bare_at(k, &tree, &k->l.p[i], at.p[i], sight_toward(SIDES[q].turn, SIDES[q].tilt));
            // From above or right below one knows a thing the least.
            const float worth = is ? (float)is - (q < 4 ? 0.f : q < 8 ? 0.4f : q < 10 ? 0.6f : 1.5f) * (is > 1 ? 1.f : 0.3f) : 0.f;
            if (worth > most_) { most_ = worth; best = q; }
        }
        size_t fresh = 0;
        bool grave = false;
        for (size_t i = 0; i < k->l.n; i++) if (!told.p[i] && bare_at(k, &tree, &k->l.p[i], at.p[i], sight_toward(SIDES[best].turn, SIDES[best].tilt))) { fresh++; grave |= k->l.p[i].f->error; if (most_ > 0.f && (!n || fresh)) told.p[i] = 1; }
        // A second for more than one lesser place that the first does not show.
        if (n && !(fresh > 1 || grave)) break;
        sides[n] = best;
    }
    FILL(told, 0);
    for (size_t turn = 0; turn < n; turn++) {
        const size_t best = sides[turn];
        View v = eye_view();
        v.turn = SIDES[best].turn;
        v.tilt = SIDES[best].tilt;
        v.fill = 0.9f;
        size_t size[2];
        (void)sight_sized(m, &v, s->at.p, s->at.n, 400, size);
        const float r = (float)size[0] / (float)size[1], h = n > 1 ? (float)(high - 2 - SIGHT_HEAD) / 2.f : (float)high;
        size[0] = place((double)(h * leastf(r, 1.2f)));
        size[1] = place((double)(r > 1.2f ? h * 1.2f / r : h));
        const SeeCam cam = see_around(m, s->at.p, s->at.n, &v, size);
        SeeSeen none = {0};
        SightPanel p = {.is = sight_draw(m, kit, LOOK_CLAY, &cam, size, SEE_LIGHT, &none), .head = SAY("%s, %s", k->b->name, SIDES[best].says)};
        SeePaper paper = {p.is.w, p.is.h, p.is.px};
        LIST(V2, V2s_);
        V2s_ names = {0};
        for (size_t i = 0; i < k->l.n; i++) {
            const Shown *o = &k->l.p[i];
            const bool is = bare_at(k, &tree, o, at.p[i], sight_toward(v.turn, v.tilt));
            if (!is && (turn || told.p[i])) continue;
            float far;
            if (!AT(k->stills, o->still).clip) marked(k, o, s, &cam, &p.is, &far);
        }
        for (size_t i = 0; i < k->l.n; i++) {
            const Shown *o = &k->l.p[i];
            const bool is = bare_at(k, &tree, o, at.p[i], sight_toward(v.turn, v.tilt));
            if (!is && (turn || told.p[i])) continue;
            const V2 u = see_at(&cam, label_at(k, &tree, o, at.p[i], sight_toward(v.turn, v.tilt)));
            const float x = u.c[0] * (float)size[0], y = u.c[1] * (float)size[1];
            if (!(x > -1e4f && x < 1e4f && y > -1e4f && y < 1e4f)) continue;
            dab(&p.is, x, y, 1.6f, NUMBER, 1.f);
            // Beside its place, where no other number is.
            static const float ROUND[8][2] = {{5.f, -14.f}, {-15.f, -14.f}, {5.f, 4.f}, {-15.f, 4.f}, {5.f, -27.f}, {-15.f, -27.f}, {5.f, 17.f}, {-15.f, 17.f}};
            V2 best_at = {{x + 5.f, y - 14.f}};
            for (int q = 0; q < 8; q++) {
                const V2 a = {{withinf(x + ROUND[q][0], 1.f, mostf((float)size[0] - 14.f, 1.f)), withinf(y + ROUND[q][1], 1.f, mostf((float)size[1] - 14.f, 1.f))}};
                bool clear = true;
                for (size_t j = 0; j < names.n; j++) clear &= fabsf(names.p[j].c[0] - a.c[0]) > 13.f || fabsf(names.p[j].c[1] - a.c[1]) > 12.f;
                if (clear) { best_at = a; break; }
            }
            PUSH(m, names, best_at);
            // Grey: it is on the side turned away.
            see_say(&paper, SAY("%zu", i + 1), whole((double)best_at.c[0]), whole((double)best_at.c[1]), 2, is ? NUMBER : (Rgba){{150, 150, 150, 255}});
            told.p[i] |= is;
        }
        p.y = turn * (place((double)h) + 2 + SIGHT_HEAD);
        wide_ = size[0] > wide_ ? size[0] : wide_;
        PUSH(m, *to, p);
    }
    return wide_;
}
static double plain(float x) { return fabsf(x) < 5e-4f ? 0. : (double)x; }
static const char *place_said(const Sheet *k, V3 p, bool twin) { Mem *m = k->m; const int d = k->side < 30.f ? 3 : 2; return SAY("(%s%.*f, %.*f, %.*f)", twin ? "+-" : "", d, plain(twin ? fabsf(p.c[0]) : p.c[0]), d, plain(p.c[1]), d, plain(p.c[2])); }

Doc *sight_faults(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, const SightFaults *l, const char *rest, unsigned threads) {
    Sheet k = {.m = m, .s = s, .b = b, .threads = threads, .side = mostf(review_size(b->mesh), 1e-9f)};
    Doc *v = stuff_doc_object(m), *lines = stuff_doc_list(m);
    uint64_t u;
    stuff_doc_set(m, v, "asset", stuff_doc_text(m, b->name));
    if (!b->mesh->corners.n) return folder_fail(m, SAY("%s has no triangles that can be drawn", b->name));
    const Amongs left = chosen(&k, l, json_get(req, "more")->kind != JSON_NULL);
    if (!k.l.n) {
        stuff_doc_set(m, v, "faults", stuff_doc_text(m, rest ? "none that has a place: nothing to draw" : "none: nothing to draw"));
        if (rest) stuff_doc_set(m, v, "besides", stuff_doc_text(m, rest));
        return v;
    }
    const bool looks[LOOKS] = {[LOOK_CLAY] = true};
    const SightFacts facts = {0};
    size_t side = json_u64(json_get(req, "size"), &u) ? u < 64 ? 64 : u > 700 ? 700 : (size_t)u : 210;
    SightPanels all = {0};
    const Sight rest_ = sight_open(m, b, b->mesh, &facts, looks, threads);
    // The close ones in two rows beside it.
    const size_t rows = k.l.n > 1 ? 2 : 1, wide_ = whole_sheet(&k, &all, &rest_, rows > 1 ? 2 * side + 2 + SIGHT_HEAD : side * 5 / 4) + 3;
    for (size_t i = 0; i < k.l.n; i++) {
        const Shown *o = &k.l.p[i];
        const SightFault *f = o->f;
        const Still *t = &AT(k.stills, o->still);
        float far;
        const View w = close_view(o->at, o->turn, o->tilt, o->across);
        const size_t size[2] = {side, side};
        const SeeCam cam = see_around(m, &o->at, 1, &w, size);
        const Sight kit = sight_open(m, b, t->mesh, &facts, looks, threads);
        SeeSeen none = {0};
        SightPanel p = {.is = sight_draw(m, &kit, LOOK_CLAY, &cam, size, SEE_LIGHT, &none)};
        const size_t seen = marked(&k, o, t->mesh, &cam, &p.is, &far);
        // A ring where there is little or nothing to colour.
        if (far < 0.12f * (float)side || (seen && seen * 900 < side * side)) ringed(&p.is, see_at(&cam, o->at), withinf(far * 1.4f, 0.09f * (float)side, 0.3f * (float)side));
        if (o->gap > 0.f) {
            const float y = see_at(&cam, sub(o->at, v3(0.f, 0.f, o->gap))).c[1] * (float)side;
            for (size_t x = 0; x < side; x++) dab(&p.is, (float)x + .5f, y, 0.6f, MARK, 1.f);
        }
        const bool inside = !seen && (o->faces.n || o->lines.n || (far > 0.f && o->in.n));
        p.head = SAY("%zu %s, %.3g cm across%s", i + 1, f->check, (double)o->across * 100., inside ? ", behind" : "");
        p.x = wide_ + i / rows * (side + 3);
        p.y = i % rows * (side + 2 + SIGHT_HEAD);
        PUSH(m, all, p);
        const char *when = f->clip ? SAY(" %s %.3g s", f->clip, (double)f->time) : "", *more = o->more ? SAY("; %zu more beside it%s", o->more, o->besides ? o->besides : "") : o->besides ? o->besides : "";
        stuff_doc_add(m, lines, stuff_doc_text(m, SAY("%zu %s%s %s%s%s%s%s", i + 1, f->check, when, place_said(&k, o->at, o->twin), *f->says ? ": " : "", f->says, inside ? "; behind other faces" : o->gap > 0.f ? "; pink line: the ground" : "", more)));
    }
    SeePaper paper = sight_sheet(m, &all, true);
    const Bytes png = see_png(m, &paper);
    const char *path = SAY(".relay-art/views/%s.faults%s.png", match_file(m, b->name), folder_mark(m, req, NULL)), *before, *why;
    if (!folder_picture(m, root, path, png.p, png.n, &before, &why)) return folder_fail(m, why);
    folder_few(m, root, ".relay-art/views", SAY("%s.faults", match_file(m, b->name)));
    stuff_doc_set(m, v, "path", stuff_doc_text(m, path));
    if (before) stuff_doc_set(m, v, "before", stuff_doc_text(m, before));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, see_tokens(&paper)));
    stuff_doc_set(m, v, "faults", lines);
    const char *others = NULL, *one = NULL;
    for (size_t i = 0; i < left.n; i++) if (left.p[i].n) {
        size_t of = 0;
        for (size_t j = 0; j < l->n; j++) of += !strcmp(l->p[j].check, left.p[i].check);
        // No more than so many of one were handed over.
        others = SAY("%s%s%s %zu%s", others ? others : "", others ? ", " : "", left.p[i].check, left.p[i].n, of >= SIGHT_PLACES ? "+" : ""); if (!one) one = left.p[i].check;
    }
    if (others) stuff_doc_set(m, v, "left_out", stuff_doc_text(m, SAY("%s; more=[\"%s\"]: that alone", others, one)));
    if (rest) stuff_doc_set(m, v, "besides", stuff_doc_text(m, rest));
    if (json_get(req, "inline")->kind == JSON_TRUE) stuff_doc_set(m, v, "png_base64", view_base64(m, &png));
    return v;
}
