#include <float.h>
#include "motion/move.h"

const char *member_num(Mem *m, double x) {
    if (x != x) return "NaN";
    if (isinf(x)) return x < 0. ? "-inf" : "inf";
    char t[REAL_ROOM];
    size_t n = real_text(x, t);
    if (memchr(t, 'e', n)) return rig_words(m, fabs(x) < 1. ? "%.20f" : "%.0f", x);        // none of what is said here is so large or small
    if (n > 2 && t[n - 1] == '0' && t[n - 2] == '.') n -= 2;
    // Halfway between two of so few digits Rust's own printing takes the farther from 0, and serde the even.
    const char *point = memchr(t, '.', n);
    int after = point ? (int)(t + n - point) - 1 : 0;
    if (after) {
        const char *all = rig_words(m, "%.*f", after + 60, x);
        size_t l = strlen(all) - 60;
        bool half = all[l] == '5';
        for (const char *q = all + l + 1; *q; q++) half &= *q == '0';
        if (half && all[l - 1] == t[n - 1] && t[n - 1] < '9') t[n - 1]++;
    }
    return rig_words(m, "%.*s", (int)n, t);
}
Stands ground_stands(Mem *m, const Figure *f, const Clip *c, bool own, V3 *way) {
    Height h = ground_height(m, &c->roam, stage_of(c));
    LevelAsk level = {&h, ground_flatten};
    return motion_stands(m, f, c, own, ground_level(&h) ? NULL : &level, way);
}

// ---- built
Mesh roamed_block(Mem *m, V3 lo, V3 hi) {
    static const uint32_t CORNERS[24] = {0, 2, 3, 1, 4, 5, 7, 6, 0, 1, 5, 4, 2, 6, 7, 3, 0, 4, 6, 2, 1, 3, 7, 5};
    V3s at = {0};
    Ids from = {0}, corners = {0};
    for (int i = 0; i < 8; i++) PUSH(m, at, v3(i & 1 ? hi.c[0] : lo.c[0], i & 2 ? hi.c[1] : lo.c[1], i & 4 ? hi.c[2] : lo.c[2]));
    for (uint32_t i = 0; i <= 6; i++) PUSH(m, from, i * 4);
    for (int i = 0; i < 24; i++) PUSH(m, corners, CORNERS[i]);
    Mesh o = mesh_of_faces(m, at, from, corners);
    return mesh_triangulate(m, &o);
}
/// A round bar from one end to the other, in pieces about as long as it is thick: on slivers a side is hard to tell.
Mesh roamed_bar(Mem *m, V3 a, V3 b, float r) {
    enum { N = 12 };
    V3 along = unit(sub(b, a)), x = unit(cross(along, fabsf(along.c[2]) < 0.9f ? ZWAY : XWAY)), y = cross(along, x);
    size_t n = place((double)ceilf(len(sub(b, a)) / (3.f * r)));
    if (n < 1) n = 1;
    if (n > 400) n = 400;
    V3s at = {0};
    Ids from = {0}, corners = {0};
    for (size_t k = 0; k <= n; k++) {
        V3 end = lerp(a, b, (float)k / (float)n);
        for (int i = 0; i < N; i++) { float t = (float)i / (float)N * TAUf; PUSH(m, at, add(end, add(mul(x, r * cosf(t)), mul(y, r * sinf(t))))); }
    }
    PUSH(m, from, 0);
    for (uint32_t k = 0; k < n; k++) for (uint32_t i = 0; i < N; i++) {
        uint32_t j = (i + 1) % N, face[4] = {k * N + i, k * N + j, k * N + N + j, k * N + N + i};
        for (int q = 0; q < 4; q++) PUSH(m, corners, face[q]);
        PUSH(m, from, (uint32_t)corners.n);
    }
    for (uint32_t i = N; i-- > 0;) PUSH(m, corners, i);
    PUSH(m, from, (uint32_t)corners.n);
    for (uint32_t i = 0; i < N; i++) PUSH(m, corners, (uint32_t)n * N + i);
    PUSH(m, from, (uint32_t)corners.n);
    Mesh o = mesh_of_faces(m, at, from, corners);
    return mesh_triangulate(m, &o);
}
Mesh roamed_moved(Mem *m, const Mesh *mesh, Elsewhere to) {
    V3s at = {0};
    for (size_t i = 0; i < mesh->at.n; i++) PUSH(m, at, to.to(to.of, mesh->at.p[i]));
    return mesh_of_faces(m, at, mesh->from, mesh->corners);
}

// ---- led on
Roamed roamed_timed(Mem *m, const Roamed *r, WhenAsk when) {
    Roamed o = *r;
    o.borne = (BorneTimes){0};
    o.grips = (GripTimes){0};
    o.away = (Ats){0};
    float to[2];
    for (size_t i = 0; i < r->borne.n; i++) { BorneTime b = r->borne.p[i]; if (when.when(when.of, (float[2]){b.from, b.to}, to)) PUSH(m, o.borne, (BorneTime){to[0], to[1], b.by}); }
    for (size_t i = 0; i < r->grips.n; i++) { GripTime g = r->grips.p[i]; if (when.when(when.of, (float[2]){g.from, g.to}, to)) PUSH(m, o.grips, (GripTime){g.limb, to[0], to[1]}); }
    for (size_t i = 0; i < r->away.n; i++) PUSH(m, o.away, r->away.p[i]);
    return o;
}
static bool from_end(const void *of, const float in[2], float out[2]) { float l = *(const float *)of; out[0] = mostf(l - in[1], 0.f); out[1] = l - in[0]; return true; }
static bool later(const void *of, const float in[2], float out[2]) { float by = *(const float *)of; out[0] = in[0] + by; out[1] = in[1] + by; return true; }
Roamed roamed_back(Mem *m, const Roamed *r, float long_) {
    Roamed o = roamed_timed(m, r, (WhenAsk){&long_, from_end});
    for (int k = 0; k < 3; k++) o.goes.c[k] = -r->goes.c[k];
    if (o.has_water) o.water = r->water - r->goes.c[2];
    o.has_edge = o.has_pit = false;
    o.stands = 0.f;
    return o;
}
Roamed roamed_mirrored(Mem *m, const Roamed *r) {
    float none = 0.f;
    Roamed o = roamed_timed(m, r, (WhenAsk){&none, later});
    for (size_t i = 0; i < o.grips.n; i++) { o.grips.p[i] = r->grips.p[i]; o.grips.p[i].limb ^= 1; }
    for (size_t i = 0; i < o.borne.n; i++) o.borne.p[i] = r->borne.p[i];
    o.goes.c[0] = -o.goes.c[0];
    if (o.under == UNDER_SLOPE) o.slope[1] = -o.slope[1];
    if (o.has_edge) o.edge.c[0] = -o.edge.c[0];
    return o;
}
/// The floor of a clip where a move goes on from it that has none. One it never goes under stays; else there is as much of it as was walked on
/// before, up to the edge it goes down over. `on`: the move, as `base` puts it there.
void roamed_floor(Mem *mem, const Figure *f, Clip *c, const Trs *base, Poses on, const Roamed *r) {
    const Stage *old = stage_of(c);
    if (!old->floored) return;
    Mem own, *m = &own;
    mem_open(m);
    float z = old->floor, size = motion_scale(f, rig_stands(m, f)), low = FLT_MAX, lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    Pose g = {0};
    for (size_t i = 0; i < on.n; i++) { rig_globals(m, &f->joints, on.p[i], &g); for (size_t j = 0; j < g.n; j++) low = leastf(low, trs_point(base, g.p[j].t).c[2]); }
    if (low > z - 0.02f * size) { mem_close(m); return; }
    Quat back = quat_inv(base->r);
    for (size_t i = 0; i < c->frames.n; i++) {
        rig_globals(m, &f->joints, c->frames.p[i], &g);
        for (size_t j = 0; j < g.n; j++) { V3 q = quat_turn(back, sub(g.p[j].t, base->t)); for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], q.c[k] - 0.5f * size); hi[k] = mostf(hi[k], q.c[k] + 0.5f * size); } }
    }
    if (r->has_pit) lo[1] = mostf(lo[1], -r->pit);
    Stage s = stage_copy(mem, old);
    s.floored = false;
    if (lo[0] < hi[0] && lo[1] < hi[1]) {
        Mesh b = roamed_block(m, v3(lo[0], lo[1], z - base->t.c[2] - 0.2f * size), v3(hi[0], hi[1], z - base->t.c[2]));
        b = roamed_moved(m, &b, (Elsewhere){base, roamed_point});
        stage_put(mem, &s, "ground", &b, true);
    }
    stage_give(mem, c, &s);
    c->roam.under = UNDER_SCENE;
    c->roam.slope[0] = c->roam.slope[1] = 0.f;
    mem_close(m);
}
/// What a clip goes over and holds, had by one that goes on with it from `begin` seconds, all of it `put` there.
void roamed_with(Mem *m, const Figure *f, Clip *c, const Clip *next, const Trs *put, float begin) {
    Roamed r = roamed_timed(m, &next->roam, (WhenAsk){&begin, later}), own = roamed_timed(m, &c->roam, (WhenAsk){&(float){0.f}, later});
    const Stage *there = stage_of(next);
    // The clip's own lists stay what they were for who else has them.
    for (size_t i = 0; i < own.borne.n; i++) own.borne.p[i] = c->roam.borne.p[i];
    for (size_t i = 0; i < own.grips.n; i++) own.grips.p[i] = c->roam.grips.p[i];
    c->roam = own;
    if (!there->floored) roamed_floor(m, f, c, put, next->frames, &r);
    bool made = false;
    for (size_t i = 0; i < there->things.n; i++) made |= there->things.p[i]->made;
    if (made) {
        Stage s = stage_copy(m, stage_of(c));
        for (size_t i = 0; i < there->things.n; i++) {
            const StageThing *t = there->things.p[i];
            if (!t->made) continue;
            Mesh b = roamed_moved(m, &t->mesh, (Elsewhere){put, roamed_point});
            stage_put(m, &s, t->name, &b, true);
        }
        stage_give(m, c, &s);
    }
    Roamed *o = &c->roam;
    for (size_t i = 0; i < r.away.n; i++) PUSH(m, o->away, r.away.p[i]);
    for (size_t i = 0; i < r.borne.n; i++) PUSH(m, o->borne, r.borne.p[i]);
    for (size_t i = 0; i < r.grips.n; i++) PUSH(m, o->grips, r.grips.p[i]);
    if (r.under != UNDER_NONE) { o->under = r.under; o->slope[0] = r.slope[0]; o->slope[1] = r.slope[1]; }
    if (r.has_water) { o->has_water = true; o->water = r.water + put->t.c[2]; }
    if (!o->has_pit && r.has_pit) {
        // How far ahead of the start of a clip the edge is that a move goes down over. Of one that has turned, only that it is past the toes.
        Mem own_;
        mem_open(&own_);
        o->has_pit = true;
        o->pit = quat_turn(put->r, v3(0.f, -1.f, 0.f)).c[1] < -0.999f ? r.pit - put->t.c[1] : 0.2f * motion_scale(f, rig_stands(&own_, f));
        mem_close(&own_);
    }
    o->has_edge = r.has_edge;
    o->edge = r.has_edge ? trs_point(put, r.edge) : v3(0.f, 0.f, 0.f);
    if (r.has_stands) { o->has_stands = true; o->stands = r.stands + put->t.c[2]; }
}

// ---- shown
static V3 tilted(const void *of, V3 p) { return quat_turn(*(const Quat *)of, p); }
bool roamed_shown(Mem *mem, const Figure *f, const Clip *c, Clip *out) {
    const Roamed *r = &c->roam;
    bool slope = r->under == UNDER_SLOPE;
    if (!slope && !r->has_water && ((r->goes.c[0] == 0.f && r->goes.c[1] == 0.f && r->goes.c[2] == 0.f) || !stage_of(c)->things.n)) return false;
    Clip o;
    if (!clip_travelled(mem, c, &o)) o = *c;
    Mem own, *m = &own;
    mem_open(m);
    // As much of it as the body goes over, and a little more.
    float size = motion_scale(f, rig_stands(m, f)), lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX}, room = (r->has_water ? 1.f : 0.55f) * size;
    size_t body = rig_joint(f, "pelvis");
    if (body == NO_BONE) body = 0;
    for (size_t i = 0; i < o.frames.n; i++) { V3 at = member_at(f, o.frames.p[i], body).t; for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], at.c[k]); hi[k] = mostf(hi[k], at.c[k]); } }
    for (int k = 0; k < 2; k++) { lo[k] -= room; hi[k] += room; }
    Stage s = stage_copy(mem, stage_of(&o));
    if (slope) {
        Quat q = ground_tilt(r->slope[0], r->slope[1]);
        Mesh b = roamed_block(m, v3(lo[0], lo[1], -0.02f * size), v3(hi[0], hi[1], -0.001f));
        b = roamed_moved(m, &b, (Elsewhere){&q, tilted});
        stage_put(mem, &s, "the slope", &b, false);
    }
    if (r->has_water) {
        // Only its rim, so that what is under it can be seen.
        float w = 0.03f * size, t = 0.004f * size, z = r->water;
        Mesh rim = roamed_block(m, v3(lo[0], lo[1], z - t), v3(hi[0], lo[1] + w, z));
        float more[3][4] = {{lo[0], hi[1] - w, hi[0], hi[1]}, {lo[0], lo[1], lo[0] + w, hi[1]}, {hi[0] - w, lo[1], hi[0], hi[1]}};
        for (int k = 0; k < 3; k++) { Mesh b = roamed_block(m, v3(more[k][0], more[k][1], z - t), v3(more[k][2], more[k][3], z)); mesh_add(m, &rim, &b); }
        stage_put(mem, &s, "the water", &rim, false);
    }
    stage_give(mem, &o, &s);
    mem_close(m);
    *out = o;
    return true;
}
