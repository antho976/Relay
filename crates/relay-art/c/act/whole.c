#include <float.h>
#include <stdlib.h>
#include "act/act.h"

/// Hips moved (its left, back, up), hips turned, back turned (each about its left, its back and up), heels up, and for each of two arms its
/// shoulder forward and up.
enum { N = 14 };
typedef struct { float c[N]; } Help;
/// How much of each a body gives as readily as of the others: metres for a leg of 0.86 m, degrees.
static const float EASY[N] = {0.09f, 0.08f, 0.20f, 34.f, 10.f, 24.f, 36.f, 13.f, 20.f, 9.f, 14.f, 14.f, 14.f, 14.f};
/// The furthest each goes, both ways.
static const float ENDS[N][2] = {{-0.3f, 0.3f}, {-0.35f, 0.35f}, {-0.62f, 0.12f}, {-15.f, 62.f}, {-20.f, 20.f}, {-45.f, 45.f}, {-25.f, 62.f}, {-28.f, 28.f}, {-38.f, 38.f}, {0.f, 42.f}, {-15.f, 25.f}, {-6.f, 32.f}, {-15.f, 25.f}, {-6.f, 32.f}};
/// How high over the floor a point of a sole still carries weight: a heel modelled a little high is a heel.
#define TOUCH 0.025f
/// The share of an arm's length at which the body begins to help.
#define NEAR 0.93f

// ---- how much of the body is on each bone and where, seen from the bone
typedef struct { float by; V3 at; } Lump;
LIST(Lump, Lumps);
static float share_named(const char *plain, size_t spines) {
    size_t n = strlen(plain);
    while (n && (plain[n - 1] == 'l' || plain[n - 1] == 'r')) n--;
    while (n && plain[n - 1] == '_') n--;
    static const struct { const char *name; float by; } ALL[8] = {{"head", 0.08f}, {"pelvis", 0.14f}, {"upperarm", 0.028f}, {"lowerarm", 0.016f}, {"hand", 0.006f}, {"thigh", 0.1f}, {"calf", 0.047f}, {"foot", 0.014f}};
    for (int i = 0; i < 8; i++) if (strlen(ALL[i].name) == n && !memcmp(ALL[i].name, plain, n)) return ALL[i].by;
    return n >= 5 && !memcmp(plain, "spine", 5) ? 0.36f / (float)spines : 0.f;
}
/// Parts that weigh nothing: a thin sheet on a row of bones of its own, a flag that stands off the body. As if it were filled up to the bone it would
/// weigh as much as a leg and pull whoever carries it over. What swings, a skirt, has its place among the weights as before. Empty: there are none.
static Flags sheets(Mem *m, const Figure *f) {
    const Layer *part = mesh_layer(&f->mesh, "part");
    Flags o = {0}, swings = {0};
    bool any = false;
    for (size_t j = 0; j < f->joints.n; j++) any |= rig_row_named(f->joints.p[j].name) > 0;
    if (!any || !part || part->data.kind != OF_U32 || part->data.u32.n != faces_of(&f->mesh)) return o;
    swings = rig_added(m, f);
    Reals full = {0}, wide = {0}, rows = {0};
    uint32_t most_ = 0;
    for (size_t t = 0; t < part->data.u32.n; t++) if (part->data.u32.p[t] != UINT32_MAX && part->data.u32.p[t] > most_) most_ = part->data.u32.p[t];
    if ((size_t)most_ > faces_of(&f->mesh)) return o;
    SIZED(m, full, (size_t)most_ + 1); FILL(full, 0.);
    SIZED(m, wide, full.n); FILL(wide, 0.);
    SIZED(m, rows, full.n); FILL(rows, 0.);
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        const uint32_t k = part->data.u32.p[t];
        const size_t first = f->mesh.from.p[t], on = AT(f->skin, AT(f->mesh.corners, first)).c[0].bone;
        if (k == UINT32_MAX) continue;
        const V3 a = AT(f->mesh.at, AT(f->mesh.corners, first)), b = AT(f->mesh.at, AT(f->mesh.corners, first + 1)), c = AT(f->mesh.at, AT(f->mesh.corners, first + 2));
        const double area = (double)len(cross(sub(b, a), sub(c, a))) / 2.;
        AT(full, k) += (double)dot(a, cross(b, c)) / 6.;
        AT(wide, k) += area;
        if (on < f->joints.n && !AT(swings, on) && rig_row_named(f->joints.p[on].name)) AT(rows, k) += area;
    }
    SIZED(m, o, full.n);
    for (size_t k = 0; k < full.n; k++) o.p[k] = rows.p[k] > 0.6 * wide.p[k] && fabs(full.p[k]) < 0.01 * wide.p[k];
    return o;
}
/// Read off the skin, as if it were filled; shares of a person's body by name where there is none.
static Lumps weight_of(Mem *m, const Figure *f, Pose rest) {
    size_t n = f->joints.n;
    typedef struct { double by, at[3]; } Sum;
    LIST(Sum, Sums);
    Sums on = {0};
    SIZED(m, on, n);
    FILL(on, (Sum){0});
    LIST(V3s, Kids);
    Kids kids = {0};
    for (size_t j = 0; j < n; j++) PUSH(m, kids, (V3s){0});
    for (size_t k = 0; k < n; k++) if (f->joints.p[k].parent != NO_BONE) PUSH(m, AT(kids, f->joints.p[k].parent), AT(rest, k).t);
    const Flags thin = sheets(m, f);
    const Layer *part = thin.n ? mesh_layer(&f->mesh, "part") : NULL;
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        if (part && part->data.u32.p[t] != UINT32_MAX && AT(thin, part->data.u32.p[t])) continue;
        size_t first = f->mesh.from.p[t];
        V3 p[3];
        for (size_t k = 0; k < 3; k++) p[k] = AT(f->mesh.at, AT(f->mesh.corners, first + k));
        V3 mid = mul(add(add(p[0], p[1]), p[2]), 1.f / 3.f);
        for (size_t k = first; k < f->mesh.from.p[t + 1]; k++) {
            const Hang *h = &AT(f->skin, f->mesh.corners.p[k]);
            for (int q = 0; q < HANGS && h->c[q].by > 0.f; q++) {
                size_t j = h->c[q].bone;
                // A wedge from the bone out to the skin.
                V3 at = AT(rest, j).t, from = at;
                float near = 0.f;
                for (size_t i = 0; i < AT(kids, j).n; i++) { ToLine l = to_segment(mid, at, kids.p[j].p[i]); if (!i || rank(l.far) < rank(near)) { near = l.far; from = lerp(at, kids.p[j].p[i], l.along); } }
                V3 a = sub(p[0], from), b = sub(p[1], from), c = sub(p[2], from), mean = add(from, mul(add(add(a, b), c), 0.25f));
                double size = (double)dot(a, cross(b, c)) * (double)h->c[q].by / 18.;
                on.p[j].by += size;
                for (int i = 0; i < 3; i++) on.p[j].at[i] += (double)mean.c[i] * size;
            }
        }
    }
    double all = -0.;
    for (size_t j = 0; j < n; j++) all += most(on.p[j].by, 0.);
    Lumps o = {0};
    if (all < 1e-6) {
        Words plain = moved_plains(m, f);
        size_t spines = 0;
        for (size_t j = 0; j < n; j++) spines += starts_with(plain.p[j], "spine");
        for (size_t j = 0; j < n; j++) {
            V3 to = v3(0.f, 0.f, 0.f);
            float far = 0.f;
            for (size_t i = 0; i < kids.p[j].n; i++) { V3 d = sub(kids.p[j].p[i], rest.p[j].t); if (!i || rank(len(d)) >= rank(far)) { far = len(d); to = mul(d, 0.45f); } }
            PUSH(m, o, (Lump){share_named(plain.p[j], spines), quat_turn(quat_inv(rest.p[j].r), to)});
        }
        return o;
    }
    for (size_t j = 0; j < n; j++) {
        const Sum *s = &on.p[j];
        const Trs *g = &rest.p[j];
        PUSH(m, o, s->by <= 1e-9 ? (Lump){0.f, v3(0.f, 0.f, 0.f)}
            : (Lump){(float)(s->by / all), quat_turn(quat_inv(g->r), sub(v3((float)(s->at[0] / s->by), (float)(s->at[1] / s->by), (float)(s->at[2] / s->by)), g->t))});
    }
    return o;
}
/// The middle of the body's weight in a pose.
static V3 middle_of(Lumps w, Pose g) {
    float all = -0.f;
    V3 s = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < w.n; i++) all += w.p[i].by;
    for (size_t i = 0; i < w.n && i < g.n; i++) s = add(s, mul(trs_point(&g.p[i], w.p[i].at), w.p[i].by));
    return mul(s, 1.f / mostf(all, 1e-9f));
}

static int by_two(const void *a, const void *b) {
    const V2 *p = a, *q = b;
    int32_t x = rank(p->c[0]), y = rank(q->c[0]);
    if (x == y) { x = rank(p->c[1]); y = rank(q->c[1]); }
    return (x > y) - (x < y);
}
static float turn_of(V2 a, V2 b, V2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
V2s entire_outline(Mem *m, V2s p) {
    if (p.n) qsort(p.p, p.n, sizeof *p.p, by_two);
    size_t kept = 0;
    for (size_t i = 0; i < p.n; i++) if (!kept || p.p[kept - 1].c[0] != p.p[i].c[0] || p.p[kept - 1].c[1] != p.p[i].c[1]) p.p[kept++] = p.p[i];
    p.n = kept;
    if (p.n < 3) return p;
    V2s o = {0};
    for (int back = 0; back < 2; back++) {
        size_t start = o.n;
        for (size_t i = 0; i < p.n; i++) {
            V2 q = p.p[back ? p.n - 1 - i : i];
            while (o.n > start + 1 && turn_of(o.p[o.n - 2], o.p[o.n - 1], q) <= 1e-9f) o.n--;
            PUSH(m, o, q);
        }
        o.n--;
    }
    return o;
}
float entire_outside(V2s line, V2 p) {
    float near = FLT_MAX;
    bool inside = line.n > 2;
    for (size_t i = 0; i < line.n; i++) {
        V2 a = line.p[i], b = line.p[(i + 1) % line.n];
        float d[2] = {b.c[0] - a.c[0], b.c[1] - a.c[1]}, e[2] = {p.c[0] - a.c[0], p.c[1] - a.c[1]};
        float t = clamp01f((d[0] * e[0] + d[1] * e[1]) / mostf(d[0] * d[0] + d[1] * d[1], 1e-12f));
        near = leastf(near, hypotf(e[0] - d[0] * t, e[1] - d[1] * t));
        inside &= d[0] * e[1] - d[1] * e[0] >= 0.f;
    }
    return !line.n ? 0.f : inside ? -near : near;
}

// ---- the bones that help
typedef struct { size_t limb[3], toe; Sole sole; FootSkin skin; float upper, lower; } Stander;
LIST(Stander, Standers);
/// A limb that reaches: its length, 1 on the left and -1 on the right, the shoulder's own bone when it has one, and which bone of the trunk its
/// root rides on, counted as they move.
typedef struct { Ats line; float long_, side; size_t clavicle, on; bool leg; } Arm;
LIST(Arm, Arms);
/// `rides`: what each bone rides on: 0 the hips, then the back's bones, then the clavicles; NO_BONE for a leg or the limb that reaches.
typedef struct { size_t pelvis; Ats spine; Arms arms; Standers legs; Ats rides, groups; float long_; } Trunk;
typedef struct { V2 flat, tipped; } Down;
LIST(Down, Downs);
/// flat: how much its heel may come up: all, for a foot flat on the floor. down: what of its sole is on the floor, and what stays there.
typedef struct { Trs ankle; float flat; Downs down; float far; } Stood;
LIST(Stood, Stoods);
/// One frame before the body helps: what the search looks at. out: how far out over its feet it already is.
typedef struct { bool is; Help x; Pose g; Quat face; Stoods legs; Lumps lumps; float out; } Before;
LIST(Before, Befores);

static size_t root_of(const Arm *a) { return a->line.p[a->line.n - 1]; }
static bool within_line(Ats l, size_t j) { for (size_t i = 0; i < l.n; i++) if (l.p[i] == j) return true; return false; }
static float line_long(Pose rest, Ats line) { float s = -0.f; for (size_t i = 0; i + 1 < line.n; i++) s += len(sub(AT(rest, line.p[i]).t, AT(rest, line.p[i + 1]).t)); return s; }
static bool trunk_new(Mem *m, const Figure *f, Pose rest, Wants arms, Trunk *out, const char **why) {
    Words plain = moved_plains(m, f);
    Trunk t = {.pelvis = member_find(plain, "pelvis")};
    if (t.pelvis == NO_BONE) { *why = "body=True needs a pelvis"; return false; }
    for (size_t i = 0; i < arms.n; i++) {
        Ats line = arms.p[i].line, up = {0}, back = {0};
        size_t root = AT(line, line.n - 1), clavicle = NO_BONE;
        for (size_t j = root; j != t.pelvis;) {
            j = f->joints.p[j].parent;
            if (j == NO_BONE) { *why = rig_words(m, "body=True: %s does not hang on the pelvis", f->joints.p[line.p[0]].name); return false; }
            PUSH(m, up, j);
        }
        if (up.n) up.n--;
        if (up.n && rig_twin(m, f->joints.p[up.p[0]].name)) clavicle = up.p[0];
        for (size_t k = up.n; k-- > 0;) if (up.p[k] != clavicle) PUSH(m, back, up.p[k]);
        if (back.n > t.spine.n) t.spine = back;
        PUSH(m, t.arms, (Arm){line, line_long(rest, line), AT(rest, root).t.c[0] >= AT(rest, t.pelvis).t.c[0] ? 1.f : -1.f, clavicle, 0, !up.n});
    }
    if (!t.spine.n) for (size_t j = 0; j < f->joints.n; j++) if (starts_with(plain.p[j], "spine_")) PUSH(m, t.spine, j);
    Ats feet = motion_feet(m, f);
    for (size_t i = 0; i < feet.n; i++) {
        size_t j = feet.p[i];
        bool reaches = false;
        for (size_t k = 0; k < arms.n; k++) reaches |= within_line(arms.p[k].line, j);
        Stander l = {.toe = NO_BONE};
        if (reaches || !member_of(f, j, l.limb)) continue;
        for (size_t k = 0; k < f->joints.n && l.toe == NO_BONE; k++) if (f->joints.p[k].parent == j && rest.p[k].t.c[2] < rest.p[j].t.c[2]) l.toe = k;
        l.sole = sole_new(m, f, rest, j, l.toe);
        l.skin = motion_skin(m, f, j, rest, 300);
        l.upper = len(sub(rest.p[l.limb[1]].t, rest.p[l.limb[0]].t));
        l.lower = len(sub(rest.p[j].t, rest.p[l.limb[1]].t));
        t.long_ = mostf(t.long_, l.upper + l.lower);
        PUSH(m, t.legs, l);
    }
    if (!t.legs.n) { *why = "body=True needs feet to stand on"; return false; }
    // The bones moved, each after the one it hangs on.
    PUSH(m, t.groups, t.pelvis);
    for (size_t i = 0; i < t.spine.n; i++) PUSH(m, t.groups, t.spine.p[i]);
    for (size_t i = 0; i < t.arms.n; i++) if (t.arms.p[i].clavicle != NO_BONE) PUSH(m, t.groups, t.arms.p[i].clavicle);
    for (size_t i = 0; i < t.arms.n; i++) { size_t above = f->joints.p[root_of(&t.arms.p[i])].parent; for (size_t k = 0; k < t.groups.n; k++) if (t.groups.p[k] == above) { t.arms.p[i].on = k; break; } }
    for (size_t j = 0; j < f->joints.n; j++) {
        size_t on = NO_BONE;
        bool end = false;
        for (size_t k = j; k != NO_BONE && !end; k = f->joints.p[k].parent) {
            for (size_t i = 0; i < t.arms.n; i++) end |= root_of(&t.arms.p[i]) == k;
            for (size_t i = 0; i < t.legs.n; i++) end |= t.legs.p[i].limb[0] == k;
            for (size_t i = 0; i < t.groups.n && !end; i++) if (t.groups.p[i] == k) { on = i; end = true; }
        }
        PUSH(m, t.rides, on);
    }
    *out = t;
    return true;
}
/// A turn as degrees about its left, its back and up, `share` of it.
static Quat about(V3 v, float share) { float l = len(v); return l < 1e-6f ? STILL : quat_axis(v, to_radians(l * share)); }
enum { MOST = 40 };
/// Where the hips, the back's bones and the clavicles go: each a place and a turn from what it was.
typedef struct { Trs at[MOST]; size_t n; } Went;
static void went(const Trunk *t, const Before *b, const Help *x, Went *o) {
    float k = t->long_ / 0.86f;
    V3 v[3];
    for (int i = 0; i < 3; i++) v[i] = quat_turn(b->face, v3(x->c[i * 3], x->c[i * 3 + 1], x->c[i * 3 + 2]));
    Quat hips = about(v[1], 1.f);
    o->n = 0;
    SPOT(o->at, o->n) = (Trs){add(AT(b->g, t->pelvis).t, mul(v[0], k)), hips, v3(1.f, 1.f, 1.f)};
    o->n++;
    size_t last = t->pelvis;
    for (size_t i = 0; i < t->spine.n; i++) {
        size_t j = t->spine.p[i];
        const Trs *up = &o->at[o->n - 1];
        SPOT(o->at, o->n) = (Trs){trs_point(up, sub(AT(b->g, j).t, AT(b->g, last).t)), quat_norm(quat_mul(hips, about(v[2], (float)(i + 1) / (float)t->spine.n))), v3(1.f, 1.f, 1.f)};
        o->n++;
        last = j;
    }
    Trs up = o->at[o->n - 1];
    for (size_t i = 0; i < t->arms.n; i++) {
        const Arm *a = &t->arms.p[i];
        if (a->clavicle == NO_BONE) continue;
        // Forward and up, whichever side it is on.
        Quat q = about(quat_turn(b->face, v3(0.f, -SPOT(x->c, 11 + i * 2) * a->side, -SPOT(x->c, 10 + i * 2) * a->side)), 1.f);
        SPOT(o->at, o->n) = (Trs){trs_point(&up, sub(AT(b->g, a->clavicle).t, AT(b->g, last).t)), quat_norm(quat_mul(up.r, q)), v3(1.f, 1.f, 1.f)};
        o->n++;
    }
}
/// Where a point that rode on a bone of the trunk is now.
static V3 carried(const Trunk *t, const Before *b, const Went *w, size_t group, V3 p) {
    if (group >= w->n) give_up("a bone of the trunk that is not there");
    return trs_point(&w->at[group], sub(p, AT(b->g, AT(t->groups, group)).t));
}
/// The ankle of a leg with its heel `tip` degrees up, rolled over its toes.
static V3 ankle(const Stander *l, const Stood *s, float tip, Quat *how) {
    tip = (float)sole_worn(&l->sole, (double)(tip * s->flat));
    *how = STILL;
    if (tip <= 0.f) return s->ankle.t;
    Quat face = quat_yaw(s->ankle.r);
    V2 r = sole_roll(&l->sole, (double)tip), low = sole_roll(&l->sole, 0.);
    *how = quat_axis(quat_turn(face, XWAY), to_radians(tip));
    return add(s->ankle.t, quat_turn(face, v3(0.f, r.c[0], r.c[1] - low.c[1])));
}
static Before before(Mem *m, const Trunk *t, const Figure *f, Pose rest, Pose pose, Lumps w, float scale) {
    Before o = {.is = true, .g = rig_where(m, f, pose)};
    Pose g = o.g;
    o.face = quat_yaw(quat_mul(AT(g, t->pelvis).r, quat_inv(AT(rest, t->pelvis).r)));
    V2s feet = {0};
    for (size_t i = 0; i < t->legs.n; i++) {
        const Stander *l = &t->legs.p[i];
        size_t up = l->limb[0], end = l->limb[2];
        V3s sole = motion_skin_at(m, &l->skin, f, pose);
        float low = FLT_MAX;
        for (size_t k = 0; k < sole.n; k++) low = leastf(low, sole.p[k].c[2]);
        Quat turned = quat_mul(g.p[end].r, quat_inv(rest.p[end].r)), yaw = quat_yaw(turned);
        float tilt = quat_degrees(quat_mul(quat_inv(yaw), turned));
        V3 ball = l->toe == NO_BONE ? g.p[end].t : AT(g, l->toe).t, ahead = quat_turn(yaw, v3(0.f, -1.f, 0.f));
        // The ankle's own turn from rest, so its heading is the foot's.
        Stood s = {.ankle = {g.p[end].t, turned, v3(1.f, 1.f, 1.f)}, .far = len(sub(AT(g, up).t, g.p[end].t))};
        V2s near = {0};
        for (size_t k = 0; k < sole.n; k++) if (sole.p[k].c[2] < low + TOUCH * scale) PUSH(m, near, (V2){{sole.p[k].c[0], sole.p[k].c[1]}});
        V2s line = entire_outline(m, near);
        if (low < TOUCH * scale) for (size_t k = 0; k < line.n; k++) {
            // Behind the ball it leaves the floor as the heel does.
            V2 p = line.p[k];
            float back = mostf((ball.c[0] - p.c[0]) * ahead.c[0] + (ball.c[1] - p.c[1]) * ahead.c[1], 0.f);
            PUSH(m, s.down, (Down){p, {{p.c[0] + ahead.c[0] * back, p.c[1] + ahead.c[1] * back}}});
            PUSH(m, feet, p);
        }
        s.flat = !s.down.n || l->toe == NO_BONE ? 0.f : clamp01f((14.f - tilt) / 8.f);
        PUSH(m, o.legs, s);
    }
    SIZED(m, o.lumps, t->groups.n);
    FILL(o.lumps, (Lump){0});
    for (size_t j = 0; j < w.n && j < g.n; j++) if (AT(t->rides, j) != NO_BONE) { Lump *l = &AT(o.lumps, t->rides.p[j]); l->by += w.p[j].by; l->at = add(l->at, mul(trs_point(&g.p[j], w.p[j].at), w.p[j].by)); }
    for (size_t i = 0; i < o.lumps.n; i++) if (o.lumps.p[i].by > 0.f) o.lumps.p[i].at = mul(o.lumps.p[i].at, 1.f / o.lumps.p[i].by);
    V3 mid = middle_of(w, g);
    // On the leg that is left it is to stand, however it stood on two.
    bool leg = false;
    for (size_t i = 0; i < t->arms.n; i++) leg |= t->arms.p[i].leg;
    o.out = leg ? -0.01f * t->long_ / 0.86f : entire_outside(entire_outline(m, feet), (V2){{mid.c[0], mid.c[1]}});
    return o;
}

// ---- what there is to say against a way of helping
typedef struct { size_t root; V3 at; float long_; } Other;
LIST(Other, Others);
typedef struct { Mem *m; const Trunk *t; const Before *b; Lumps w; const bool *has; const V3 *to; Others held; V2s line; } Against;
static float over(float x) { return mostf(x, 0.f); }
/// Each a number to be made small.
static void against(Against *q, const Help *x, Floats *out) {
    const Trunk *t = q->t;
    const Before *b = q->b;
    Mem *mem = q->m;
    out->n = 0;
#define SAY(...) PUSH(mem, *out, (__VA_ARGS__))
    for (int i = 0; i < N; i++) SAY(x->c[i] / EASY[i]);
    for (int i = 0; i < N; i++) SAY((over(ENDS[i][0] - x->c[i]) + over(x->c[i] - ENDS[i][1])) / (ENDS[i][1] < 1.f ? 0.004f : 0.7f));
    Went m;
    went(t, b, x, &m);
    for (size_t i = 0; i < t->arms.n; i++) {
        const Arm *a = &t->arms.p[i];
        if (!q->has[i]) continue;
        V3 way = sub(q->to[i], carried(t, b, &m, a->on, AT(b->g, root_of(a)).t));
        // The place near enough for the arm; far past any help it pulls no harder.
        float e = over(len(way) / a->long_ - NEAR) / 0.012f;
        SAY(e > 10.f ? sqrtf(10.f * (2.f * e - 10.f)) : e);
        // Nor behind the shoulder: the body turns to it.
        if (!a->leg) {
            V3 u = quat_turn(quat_inv(quat_mul(SPOT(m.at, t->spine.n).r, b->face)), unit(way));
            float ahead = -u.c[1], away = u.c[0] * a->side;
            SAY(over(-0.1f - ahead - 0.35f * away) / 0.05f);
            SAY(over(-0.72f - away) / 0.05f);
        }
    }
    for (size_t i = 0; i < q->held.n; i++) {
        const Other *h = &q->held.p[i];
        V3 root = AT(b->g, h->root).t, p = AT(t->rides, h->root) == NO_BONE ? root : carried(t, b, &m, t->rides.p[h->root], root);
        float was = len(sub(root, h->at)) / h->long_;
        SAY(over(len(sub(h->at, p)) / h->long_ - mostf(was, 0.97f)) / 0.004f);
    }
    // The legs: long enough, not folded past their ends, the shin no further over the foot than an ankle lets it.
    V3 mid = v3(0.f, 0.f, 0.f), ahead = quat_turn(b->face, v3(0.f, -1.f, 0.f));
    float all = 0.f;
    for (size_t k = 0; k < m.n && k < b->lumps.n; k++) { mid = add(mid, mul(carried(t, b, &m, k, b->lumps.p[k].at), b->lumps.p[k].by)); all += b->lumps.p[k].by; }
    q->line.n = 0;
    for (size_t i = 0; i < t->legs.n; i++) {
        const Stander *l = &t->legs.p[i];
        const Stood *s = &b->legs.p[i];
        Quat how;
        V3 hip = carried(t, b, &m, 0, AT(b->g, l->limb[0]).t), foot = ankle(l, s, x->c[9], &how), way = sub(hip, foot);
        float d = len(way), full = l->upper + l->lower;
        SAY(over(d - mostf(full * 0.985f, s->far)) / 0.002f);
        float least_ = sqrtf(l->upper * l->upper + l->lower * l->lower - 2.f * l->upper * l->lower * 0.72f);
        SAY(over(leastf(least_, s->far) - d) / 0.004f);
        d = leastf(d, full * 0.999f);
        float along = (l->lower * l->lower - l->upper * l->upper + d * d) / (2.f * mostf(d, 1e-3f));
        V3 side = sub(ahead, mul(unit(way), dot(ahead, unit(way)))), bent = add(foot, add(mul(unit(way), along), mul(unit(side), sqrtf(mostf(l->lower * l->lower - along * along, 0.f)))));
        if (s->down.n) {
            V3 shin = sub(bent, foot);
            float tilt = to_degrees(atan2f(dot(shin, ahead), shin.c[2])) - (float)sole_worn(&l->sole, (double)(x->c[9] * s->flat));
            // An ankle that a heel turns down has the further to go.
            SAY(over(tilt - 32.f - l->sole.pitch) / 2.f);
        }
        V3 from[3] = {hip, bent, foot}, to[3] = {bent, foot, foot};
        for (int k = 0; k < 3; k++) { float by = AT(q->w, l->limb[k]).by; mid = add(mid, mul(lerp(from[k], to[k], 0.45f), by)); all += by; }
        float k = clamp01f(x->c[9] * s->flat / 8.f);
        for (size_t z = 0; z < s->down.n; z++) { V2 p = s->down.p[z].flat, r = s->down.p[z].tipped; PUSH(mem, q->line, (V2){{p.c[0] + (r.c[0] - p.c[0]) * k, p.c[1] + (r.c[1] - p.c[1]) * k}}); }
    }
    for (size_t i = 0; i < t->arms.n; i++) {
        const Arm *a = &t->arms.p[i];
        V3 root = carried(t, b, &m, a->on, AT(b->g, root_of(a)).t), end;
        // Where it reaches to, no further than it is long; one that does not, as it hangs.
        if (q->has[i]) { V3 d = sub(q->to[i], root); end = add(root, mul(d, leastf(a->long_ / mostf(len(d), 1e-3f), 1.f))); }
        else end = add(root, sub(AT(b->g, a->line.p[0]).t, AT(b->g, root_of(a)).t));
        for (size_t k = 0; k < a->line.n; k++) { float by = AT(q->w, a->line.p[k]).by; mid = add(mid, mul(lerp(end, root, (float)k / (float)(a->line.n - 1)), by)); all += by; }
    }
    if (q->line.n) {
        mid = mul(mid, 1.f / mostf(all, 1e-6f));
        Mem own;
        mem_open(&own);
        // A little inside, or no further out than the clip had it.
        float out_ = entire_outside(entire_outline(&own, q->line), (V2){{mid.c[0], mid.c[1]}});
        mem_close(&own);
        SAY(over(out_ - mostf(b->out, -0.03f * t->long_ / 0.86f)) / 0.002f);
    }
}
static void solve(double a[N][N + 1], double out[N]) {
    for (int i = 0; i < N; i++) {
        int p = i;
        for (int r = i + 1; r < N; r++) if (rank64(fabs(a[r][i])) >= rank64(fabs(a[p][i]))) p = r;
        double row[N + 1];
        memcpy(row, a[p], sizeof row);
        if (p != i) { memcpy(a[p], a[i], sizeof row); memcpy(a[i], row, sizeof row); }
        if (fabs(row[i]) < 1e-12) continue;
        for (int k = 0; k < N; k++) {
            if (k == i) continue;
            double by = a[k][i] / row[i];
            for (int c = 0; c <= N; c++) a[k][c] -= by * row[c];
        }
    }
    for (int i = 0; i < N; i++) out[i] = fabs(a[i][i]) < 1e-12 ? 0. : a[i][N] / a[i][i];
}
static double squares(Floats r) { double s = -0.; for (size_t i = 0; i < r.n; i++) s += (double)r.p[i] * (double)r.p[i]; return s; }
/// The least of the squares from `x`, by steps that look where each number leads.
static void least_of(Against *w, Help *x, int steps) {
    typedef struct { double c[N]; } Row;
    LIST(Row, Leads);
    Floats r = {0}, q = {0};
    Leads lead = {0};
    against(w, x, &r);
    double cost = squares(r), damp = 1e-2;
    for (int n = 0; n < steps; n++) {
        SIZED(w->m, lead, r.n);
        FILL(lead, (Row){{0.}});
        for (int k = 0; k < N; k++) {
            Help y = *x;
            y.c[k] += EASY[k] * 4e-3f;
            against(w, &y, &q);
            // Each counted in how readily it is given, so all are of a size.
            for (size_t i = 0; i < r.n && i < q.n; i++) lead.p[i].c[k] = ((double)q.p[i] - (double)r.p[i]) / 4e-3;
        }
        double sum[N][N + 1] = {{0.}};
        for (size_t l = 0; l < lead.n; l++) for (int i = 0; i < N; i++) {
            const double *c = lead.p[l].c;
            for (int k = 0; k < N; k++) sum[i][k] += c[i] * c[k];
            sum[i][N] -= c[i] * (double)r.p[l];
        }
        bool better = false;
        for (int t = 0; t < 6; t++) {
            double a[N][N + 1], step[N];
            memcpy(a, sum, sizeof a);
            for (int i = 0; i < N; i++) a[i][i] *= 1. + damp;
            solve(a, step);
            Help y = *x;
            for (int i = 0; i < N; i++) y.c[i] += withinf((float)step[i] * EASY[i], -EASY[i] * 1.5f, EASY[i] * 1.5f);
            against(w, &y, &q);
            double c = squares(q);
            if (c < cost) {
                better = cost - c > 1e-6 * most(cost, 1e-6);
                *x = y;
                cost = c;
                damp *= 0.2;
                Floats was = r;
                r = q;
                q = was;
                break;
            }
            damp = most(damp * 6., 1e-4);
        }
        if (!better) return;
    }
}

static float bounded(Floats v, int64_t i) { int64_t n = (int64_t)v.n; return v.p[i < 0 ? 0 : i > n - 1 ? n - 1 : i]; }
static Help help_at(Befores all, int64_t i, bool looped) {
    int64_t n = (int64_t)all.n;
    i = looped ? remi(i, n - 1 > 1 ? n - 1 : 1) : i < 0 ? 0 : i > n - 1 ? n - 1 : i;
    if (all.p[i].is) return all.p[i].x;
    // Before it begins it is as it begins with; how much of it there is comes after.
    int64_t near = -1, off = 0;
    for (int64_t k = 0; k < n; k++) { int64_t d = k > i ? k - i : i - k; if (all.p[k].is && (near < 0 || d < off)) { near = k; off = d; } }
    return near < 0 ? (Help){{0.f}} : all.p[near].x;
}
static float tenth(float x) { return roundf(x * 10.f) / 10.f; }
static void did(Mem *mem, Clip *c, const char *who, Json body) {
    JsonPairs o = {0};
    member_tell(mem, &o, "reach", limb_said(who));
    member_tell(mem, &o, "body", body);
    ADDED(mem, c->did, limb_object(o));
}
static bool helped(Mem *mem, Mem *m, const Figure *f, Clip *c, Wants arms, KeptOnes held, HelpedBy *out, const char **why) {
    Pose rest = rig_stands(m, f);
    Trunk t;
    if (!trunk_new(m, f, rest, arms, &t, why)) return false;
    if (t.groups.n > MOST) { *why = "body=True: a back of more bones than this knows"; return false; }
    Lumps w = weight_of(m, f, rest);
    float scale = mostf(t.long_ / 0.86f, 0.3f);
    size_t n = c->frames.n, early = place((double)roundf(c->fps * 0.22f));
    // A leg is lifted once the weight is off it: the body goes before it and comes back after.
    FloatsList comes = {0};
    for (size_t k = 0; k < arms.n; k++) {
        Floats by = {0}, most_ = {0}, soft = {0};
        for (size_t i = 0; i < n; i++) PUSH(m, by, AT(arms.p[k].to, i).by);
        if (!t.arms.p[k].leg) { PUSH(m, comes, by); continue; }
        for (size_t i = 0; i < n; i++) { float x = 0.f; for (size_t q = i > early ? i - early : 0; q <= i + early && q < n; q++) x = mostf(x, by.p[q]); PUSH(m, most_, x); }
        for (size_t i = 0; i < n; i++) { float x = -0.f, many = 0.f; for (size_t q = i > early / 2 ? i - early / 2 : 0; q <= i + early / 2 && q < n; q++) { x += most_.p[q]; many += 1.f; } PUSH(m, soft, x / many); }
        PUSH(m, comes, soft);
    }
    // The help each arm wants alone, and both at once.
    static const bool SETS[3][2] = {{true, false}, {false, true}, {true, true}};
    size_t sets = arms.n > 1 ? 3 : 1;
    Help x[3] = {{{0.f}}, {{0.f}}, {{0.f}}};
    bool fresh[3] = {true, true, true};
    Befores all = {0};
    Floats by = {0};
    Against q = {.m = m, .t = &t, .w = w};
    for (size_t i = 0; i < n; i++) {
        bool none = true;
        float left = 1.f;
        for (size_t k = 0; k < comes.n; k++) { none &= comes.p[k].p[i] <= 1e-5f; left *= 1.f - comes.p[k].p[i]; }
        PUSH(m, by, 1.f - left);
        // One less a hair is one again: what is hardly there is not there.
        if (none) { PUSH(m, all, (Before){0}); fresh[0] = fresh[1] = fresh[2] = true; continue; }
        Before b = before(m, &t, f, rest, c->frames.p[i], w, scale);
        q.b = &b;
        q.held.n = 0;
        for (size_t k = 0; k < held.n; k++) if (AT(held.p[k].by, i) > 0.5f) PUSH(m, q.held, (Other){held.p[k].line.p[held.p[k].line.n - 1], AT(b.g, held.p[k].line.p[0]).t, line_long(rest, held.p[k].line)});
        Help sum = {{0.f}};
        for (size_t s = 0; s < sets; s++) {
            float much = 1.f;
            V3 to[2] = {{{0.f}}, {{0.f}}};
            for (size_t k = 0; k < arms.n; k++) { much *= SETS[s][k] ? comes.p[k].p[i] : 1.f - comes.p[k].p[i]; SPOT(to, k) = arms.p[k].to.p[i].at; }
            if (much <= 0.f) { fresh[s] = true; continue; }
            if (fresh[s]) x[s] = (Help){{0.f}};
            q.has = SETS[s];
            q.to = to;
            least_of(&q, &x[s], fresh[s] ? 120 : 16);
            fresh[s] = false;
            for (int k = 0; k < N; k++) sum.c[k] += x[s].c[k] * much;
        }
        // Kept as if whole, so that smoothing over time does not see it come and go.
        for (int k = 0; k < N; k++) b.x.c[k] = sum.c[k] / (1.f - left);
        PUSH(m, all, b);
    }
    bool leg = false;
    for (size_t k = 0; k < t.arms.n; k++) leg |= t.arms.p[k].leg;
    for (size_t i = 0; i < n; i++) PUSH(mem, out->stood, all.p[i].is && (all.p[i].out < 0.f || leg));
    // One smooth way of helping: quick changes of a place are the arm's to follow.
    int64_t wide = whole((double)mostf(roundf(c->fps * 0.1f), 1.f));
    LIST(Help, Helps);
    Helps smooth = {0};
    for (int64_t i = 0; i < (int64_t)n; i++) {
        Help s = {{0.f}};
        float all_ = 0.f;
        for (int64_t k = -wide; k <= wide; k++) {
            float y = (float)k / (float)wide * 1.8f, v = expf(-(y * y) / 2.f);
            Help a = help_at(all, i + k, c->looped);
            for (int z = 0; z < N; z++) s.c[z] += a.c[z] * v;
            all_ += v;
        }
        for (int z = 0; z < N; z++) s.c[z] = s.c[z] / all_;
        PUSH(m, smooth, s);
    }
    const char *who = "";
    for (size_t k = 0; k < arms.n; k++) who = rig_words(mem, "%s%s%s", who, k ? ", " : "", f->joints.p[arms.p[k].line.p[0]].name);
    float most_ = 0.f;
    for (size_t i = 0; i < n; i++) { float o = 0.f; for (int z = 0; z < N; z++) o = mostf(o, fabsf(smooth.p[i].c[z] * by.p[i] / EASY[z])); most_ = mostf(most_, o); }
    bool needed = !(most_ < 0.02f);
    for (size_t k = 0; k < arms.n; k++) {
        Floats far = {0};
        const Arm *a = &t.arms.p[k];
        for (size_t i = 0; i < n; i++) {
            const Before *b = &all.p[i];
            float d = FLT_MAX;
            if (needed && b->is) { Went m_; went(&t, b, &smooth.p[i], &m_); d = len(sub(arms.p[k].to.p[i].at, carried(&t, b, &m_, a->on, AT(b->g, root_of(a)).t))); }
            PUSH(mem, far, d);
        }
        PUSH(mem, out->far, far);
    }
    if (!needed) { did(mem, c, who, limb_said("not needed")); return true; }
    // How far the hips must come down besides for the legs to be long enough, smoothly.
    Floats shorts = {0}, peak = {0}, down = {0};
    for (size_t i = 0; i < n; i++) {
        const Before *b = &all.p[i];
        float o = 0.f;
        if (b->is) {
            Help y = smooth.p[i];
            for (int z = 0; z < N; z++) y.c[z] = y.c[z] * by.p[i];
            Went m_;
            Quat how;
            went(&t, b, &y, &m_);
            for (size_t k = 0; k < t.legs.n; k++) {
                const Stander *l = &t.legs.p[k];
                V3 hip = carried(&t, b, &m_, 0, AT(b->g, l->limb[0]).t), foot = ankle(l, &b->legs.p[k], y.c[9], &how);
                float far = mostf((l->upper + l->lower) * 0.99f, b->legs.p[k].far), flat = hypotf(hip.c[0] - foot.c[0], hip.c[1] - foot.c[1]);
                o = mostf(o, hip.c[2] - foot.c[2] - sqrtf(far * far - leastf(flat * flat, far * far * 0.75f)));
            }
        }
        PUSH(m, shorts, o);
    }
    for (int64_t i = 0; i < (int64_t)n; i++) { float o = 0.f; for (int64_t k = -wide; k <= wide; k++) o = mostf(o, bounded(shorts, i + k)); PUSH(m, peak, o); }
    for (int64_t i = 0; i < (int64_t)n; i++) { float o = -0.f; for (int64_t k = -wide; k <= wide; k++) o += bounded(peak, i + k); PUSH(m, down, o / (float)(2 * wide + 1)); }

    Words plain = moved_plains(m, f);
    Ats hang[2] = {{0}, {0}};
    for (size_t j = 0; j < plain.n; j++) {
        bool root = false;
        for (size_t k = 0; k < arms.n; k++) root |= root_of(&t.arms.p[k]) == j;
        for (size_t k = 0; k < held.n; k++) root |= held.p[k].line.p[held.p[k].line.n - 1] == j;
        if (starts_with(plain.p[j], "upperarm_") && strlen(plain.p[j]) == 10 && !root) PUSH(m, hang[0], j);
        if (!strcmp(plain.p[j], "neck_01") || !strcmp(plain.p[j], "head")) PUSH(m, hang[1], j);
    }
    Poses kept = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, kept, rig_where(m, f, c->frames.p[i]));
    Help much = {{0.f}};
    float size_ = 0.f;
    size_t when = 0;
    for (size_t i = 0; i < n; i++) {
        const Before *b = &all.p[i];
        if (!b->is) continue;
        Help y = smooth.p[i];
        for (int z = 0; z < N; z++) y.c[z] = y.c[z] * by.p[i];
        y.c[2] -= down.p[i] / (t.long_ / 0.86f);
        Went g;
        went(&t, b, &y, &g);
        Pose p = c->frames.p[i];
        // The trunk where it goes, the rest riding on it, then what does not ride put back.
        for (size_t k = 0; k < t.groups.n; k++) {
            size_t j = t.groups.p[k];
            Trs now = {SPOT(g.at, k).t, quat_norm(quat_mul(g.at[k].r, b->g.p[j].r)), b->g.p[j].s};
            member_global(f, p, j, &now);
        }
        // An arm that does nothing hangs on, a little away from the body that leans, and the head stays nearer to level than the chest.
        Quat chest = SPOT(g.at, t.spine.n).r, upright = quat_yaw(chest);
        for (int k = 0; k < 2; k++) for (size_t z = 0; z < hang[k].n; z++) {
            size_t j = hang[k].p[z];
            Quat back = quat_mul(quat_slerp(chest, upright, k ? 0.25f : 0.5f), quat_inv(chest));
            if (!k) {
                float away = leastf(quat_degrees(chest) / 50.f, 1.f) * 14.f * signf(rest.p[j].t.c[0]);
                back = quat_mul(quat_axis(quat_turn(quat_mul(chest, b->face), v3(0.f, -1.f, 0.f)), to_radians(away)), back);
            }
            member_turned(f, p, j, quat_mul(back, member_at(f, p, j).r), 1.f);
        }
        V3 ahead = quat_turn(b->face, v3(0.f, -30.f, 0.f));
        for (size_t k = 0; k < t.legs.n; k++) {
            const Stander *l = &t.legs.p[k];
            const Stood *s = &b->legs.p[k];
            Quat tip;
            V3 foot = ankle(l, s, y.c[9], &tip);
            // The knee keeps to its own side, over the toes the more it bends.
            V3 knee = lerp(AT(b->g, l->limb[1]).t, AT(b->g, l->limb[0]).t, 0.5f), toward = quat_turn(quat_yaw(s->ankle.r), v3(0.f, -30.f, 0.f)), pole = add(knee, lerp(ahead, toward, 0.7f));
            float bent = 1.f - len(sub(foot, member_at(f, p, l->limb[0]).t)) / (l->upper + l->lower);
            member_bend(f, p, l->limb, foot, !member_knee_back(l->limb, rest) && bent > 0.02f ? &pole : NULL, 1.f, 0.f);
            member_turned(f, p, l->limb[2], quat_mul(tip, AT(b->g, l->limb[2]).r), 1.f);
            if (l->toe != NO_BONE) member_turned(f, p, l->toe, AT(b->g, l->toe).r, 1.f);
        }
        for (size_t k = 0; k < t.arms.n; k++) {
            const Arm *a = &t.arms.p[k];
            // Until it is lifted it stands where it stood.
            if (!a->leg || a->line.n != 3) continue;
            size_t end = a->line.p[0], limb[3] = {a->line.p[2], a->line.p[1], end};
            member_bend(f, p, limb, AT(kept.p[i], end).t, NULL, 1.f, 0.f);
            member_turned(f, p, end, kept.p[i].p[end].r, 1.f);
        }
        for (size_t k = 0; k < held.n; k++) {
            const KeptOne *h = &held.p[k];
            if (!(AT(h->by, i) > 0.f)) continue;
            size_t end = h->line.p[0];
            entire_lead(f, rest, p, h->line, AT(kept.p[i], end).t, NULL, h->by.p[i], 0.f, FLT_MAX);
            member_turned(f, p, end, kept.p[i].p[end].r, h->by.p[i]);
        }
        float size = -0.f;
        for (int z = 0; z < N; z++) { float e = y.c[z] / EASY[z]; size += e * e; }
        if (size > size_) { much = y; size_ = size; when = i; }
    }
    JsonPairs o = {0};
    const float *y = much.c;
    member_tell(mem, &o, "most_at", member_real32(mem, tenth((float)when / c->fps * 10.f) / 10.f));
    member_tell(mem, &o, "lean", member_real32(mem, tenth(y[3] + y[6])));
    member_tell(mem, &o, "turn", member_real32(mem, tenth(y[5] + y[8])));
    member_tell(mem, &o, "side_lean", member_real32(mem, tenth(y[4] + y[7])));
    member_tell(mem, &o, "hips_down_cm", member_real32(mem, tenth(-y[2] * scale * 100.f)));
    member_tell(mem, &o, "hips_back_cm", member_real32(mem, tenth(y[1] * scale * 100.f)));
    member_tell(mem, &o, "hips_side_cm", member_real32(mem, tenth(y[0] * scale * 100.f)));
    member_tell(mem, &o, "heels_up", member_real32(mem, tenth(y[9])));
    did(mem, c, who, limb_object(o));
    return true;
}
bool entire_help(Mem *mem, const Figure *f, Clip *c, Wants arms, KeptOnes held, HelpedBy *out, const char **why) {
    Mem own;
    mem_open(&own);
    const char *said = "";
    HelpedBy o = {0};
    if (arms.n < 1 || arms.n > 2) give_up("a body helps one arm or two");
    bool ok = helped(mem, &own, f, c, arms, held, &o, &said);
    if (!ok) *why = rig_words(mem, "%s", said);
    mem_close(&own);
    *out = o;
    return ok;
}

/// Led straight there, a hanging arm would snap to its full length at once: a hand swings to its place as arms do. `far`: how far away the
/// place will be once the body has come all the way; until then the arm is bent as it will be there, instead of straight till the last moment.
void entire_lead(const Figure *f, Pose rest, Pose pose, Ats line, V3 to, const V3 *pole, float by, float soft, float far) {
    Mem own;
    mem_open(&own);
    Pose there = member_copy(&own, pose);
    if (line.n == 3) {
        size_t end = line.p[0], up = line.p[2], limb[3] = {up, line.p[1], end}, above = f->joints.p[up].parent, chest = above == NO_BONE ? NO_BONE : f->joints.p[above].parent;
        V3 root = member_at(f, pose, up).t, out;
        float x = clamp01f((by - 0.96f) / 0.04f), d = len(sub(to, root));
        if (d > far) to = add(root, mul(sub(to, root), (far + (d - far) * x) / d));
        if (!pole && chest != NO_BONE && !within_line(motion_feet(&own, f), end)) {
            float side = signf(AT(rest, up).t.c[0]);
            out = add(root, quat_turn(quat_mul(member_at(f, pose, chest).r, quat_inv(AT(rest, chest).r)), v3(6.f * side, 3.5f, -7.f)));
            pole = &out;
        }
        member_bend(f, there, limb, to, pole, 1.f, soft);
        // The hand goes on as it sits on its forearm.
        there.p[end].r = AT(pose, end).r;
    } else member_curl(f, there, line, to, 1.f);
    for (size_t i = 0; i < line.n; i++) { size_t j = line.p[i]; AT(pose, j).r = quat_slerp(pose.p[j].r, there.p[j].r, by); }
    mem_close(&own);
}
bool entire_balance(Mem *mem, const Figure *f, const Clip *c, Flags when, float *cm, float *t) {
    (void)mem;
    Mem own, *m = &own;
    mem_open(m);
    Pose rest = rig_stands(m, f);
    Lumps w = weight_of(m, f, rest);
    float scale = motion_scale(f, rest);
    LIST(FootSkin, Skins);
    Skins soles = {0};
    Ats feet = motion_feet(m, f);
    for (size_t i = 0; i < feet.n; i++) PUSH(m, soles, motion_skin(m, f, feet.p[i], rest, 300));
    bool is = false;
    for (size_t i = 0; i < c->frames.n; i++) {
        if (!AT(when, i)) continue;
        V2s on = {0};
        for (size_t k = 0; k < soles.n; k++) { V3s at = motion_skin_at(m, &soles.p[k], f, c->frames.p[i]); for (size_t q = 0; q < at.n; q++) if (at.p[q].c[2] < TOUCH * scale) PUSH(m, on, (V2){{at.p[q].c[0], at.p[q].c[1]}}); }
        V2s line = entire_outline(m, on);
        if (line.n < 3) continue;
        V3 mid = middle_of(w, rig_where(m, f, c->frames.p[i]));
        float o = -entire_outside(line, (V2){{mid.c[0], mid.c[1]}}) * 100.f;
        if (!is || rank(o) < rank(*cm)) { *cm = o; *t = (float)i / c->fps; }
        is = true;
    }
    mem_close(m);
    return is;
}
