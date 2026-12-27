#include "motion/move.h"

Quat ground_tilt(float ahead, float left) {
    if (ahead == 0.f && left == 0.f) return STILL;
    float a = tanf(to_radians(ahead)), b = tanf(to_radians(left));
    // The shortest turn that takes up to the slope's own up.
    return quat_between(ZWAY, unit(v3(-b, a, 1.f)));
}
static bool level(const RWalk *w) { return w->slope.c[0] == 0. && w->slope.c[1] == 0.; }
double ground_grade(const RWalk *w) {
    double a = tan(dto_radians(w->slope.c[0])), b = tan(dto_radians(w->slope.c[1])), way = dto_radians(w->way);
    return dto_degrees(atan(a * cos(way) + b * sin(way)));
}
static double across_of(const RWalk *w, double g) { return most(hypot(w->slope.c[0], w->slope.c[1]) - fabs(g), 0.); }
double ground_shorter(const RWalk *w) {
    if (level(w)) return 1.;
    double g = ground_grade(w), across = across_of(w, g);
    return most((g > 0. ? 1. - 0.006 * g : 1. + 0.010 * g) * (1. - 0.004 * across), 0.55);
}
/// It leans to where its weight is over its feet: into the hill, and hardly back on the way down. Backwards, up the hill is behind it.
static double leans(const RWalk *w, double up, double down) { return fabs(w->way) > 100. ? -0.3 * up + 0.5 * down : 0.8 * up - 0.28 * down; }
void ground_bent(const RWalk *w, double out[3]) {
    out[0] = 0.;
    out[1] = 1.;
    out[2] = 0.;
    if (level(w)) return;
    double g = ground_grade(w), up = most(g, 0.), down = most(-g, 0.);
    out[0] = leans(w, up, down);
    out[1] = within(1. + 0.018 * up - 0.012 * down, 0.6, 1.4);
    out[2] = 0.10 * up;
}
static void more(RRealOpt *to, RRealOpt told, double plain, double by, double plus) { if (!told.is) *to = (RRealOpt){true, (to->is ? to->v : plain) * by + plus}; }
RWalk ground_suits(RWalk o, const RWalk *w, double long_, bool trunk) {
    if (level(w)) return o;
    double g = ground_grade(w), up = most(g, 0.), down = most(-g, 0.), across = across_of(w, g);
    bool run = w->stand.is ? w->stand.v < 0.5 : w->speed * w->speed / (9.81 * long_) > 0.5;
    if (!trunk) {
        more(&o.lean, w->lean, run ? 9. : 2., 1., leans(w, up, down));
        more(&o.swing, w->swing, run ? 38. : 20., within(1. + 0.018 * up - 0.012 * down, 0.6, 1.4), 0.);
        more(&o.twist, w->twist, run ? 8. : 5., 1., 0.10 * up);
    }
    more(&o.bob, w->bob, (run ? 0.045 : 0.022) * long_, within(1. + 0.02 * up - 0.01 * down, 0.6, 1.5), 0.);
    // Down a hill the knees give; along one the legs are further apart.
    if (w->crouch == 0.) o.crouch += long_ * (0.0016 * down + 0.0004 * across);
    if (w->narrow == 0.75) o.narrow += 0.018 * least(across, 20.) + 0.008 * least(down, 20.);
    return o;
}
void ground_tips(double g, double *strike, double *push) {
    if (g == 0.) return;
    if (g > 0.) {
        // Flatter, then on the ball; off its toes with more behind it.
        *strike = least(*strike < 0. ? *strike * (1. - g / 13.) : *strike, 7.);
        *push = least(*push + 0.5 * g, 58.);
    } else {
        *strike *= most(1. + g / 60., 0.5);
        *push *= most(1. + g / 45., 0.5);
    }
}

// ---- what feet that are planned one by one are put on
static bool is_text(Text t, const char *s) { return t.n == strlen(s) && !memcmp(t.p, s, t.n); }
bool ground_scene(Mem *m, const Stage *s, RTexts names, NearAsk near, Land *out, const char **why) {
    for (size_t i = 0; i < names.n; i++) {
        bool has = false;
        for (size_t k = 0; k < s->things.n; k++) has |= is_text(names.p[i], s->things.p[k]->name);
        if (has) continue;
        Words all = {0};
        const char *list = "", *n = member_text(m, names.p[i]);
        for (size_t k = 0; k < s->things.n; k++) { PUSH(m, all, s->things.p[k]->name); list = rig_words(m, "%s%s%s", list, k ? ", " : "", all.p[k]); }
        const char *is = near.near ? near.near(near.of, n, all.p, all.n) : NULL;
        *why = rig_words(m, "walk() `over`: scene() has no %s%s%s%s; it has %s", n, is ? ", did you mean " : "", is ? is : "", is ? "?" : "", list);
        return false;
    }
    if (!s->things.n) { *why = "walk() `over` goes over what scene() holds: say c.scene({\"hill\": solid}) first"; return false; }
    Land o = {.tilt = STILL, .scene = true, .floored = s->floored, .floor = s->floor};
    for (size_t k = 0; k < s->things.n; k++) {
        bool in = !names.n;
        for (size_t i = 0; i < names.n; i++) in |= is_text(names.p[i], s->things.p[k]->name);
        if (in) PUSH(m, o.things, s->things.p[k]);
    }
    *out = o;
    return true;
}
bool ground_high(const Land *g, float x, float y, float top, float *out) {
    bool any = false;
    if (!g->scene) return false;
    for (size_t i = 0; i < g->things.n; i++) {
        Hit h;
        if (!bvh_ray(&g->things.p[i]->tree, v3(x, y, top), v3(0.f, 0.f, -1.f), 1000.f, &h)) continue;
        float z = top - h.t;
        if (!any || rank(z) >= rank(*out)) *out = z;
        any = true;
    }
    if (g->floored && g->floor <= top) {
        if (!any || rank(g->floor) >= rank(*out)) *out = g->floor;
        any = true;
    }
    return any;
}

/// A sole laid on points of the ground: the plane through them put on the highest, and how far from it they lie.
static float off_plane(V3 q, V3 m, float a, float b) { return q.c[2] - (m.c[2] + a * (q.c[0] - m.c[0]) + b * (q.c[1] - m.c[1])); }
static Lay rest_on(V3s p, V3 to, float *rough) {
    float n = (float)p.n, xx = 1e-9f, xy = 0.f, yy = 1e-9f, xz = 0.f, yz = 0.f, a = 0.f, b = 0.f;
    V3 m = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < p.n; i++) m = add(m, p.p[i]);
    m = v3(m.c[0] / n, m.c[1] / n, m.c[2] / n);
    for (size_t i = 0; i < p.n; i++) {
        V3 d = sub(p.p[i], m);
        xx += d.c[0] * d.c[0]; xy += d.c[0] * d.c[1]; yy += d.c[1] * d.c[1]; xz += d.c[0] * d.c[2]; yz += d.c[1] * d.c[2];
    }
    float det = xx * yy - xy * xy;
    if (fabsf(det) > 1e-12f) { a = (xz * yy - yz * xy) / det; b = (yz * xx - xz * xy) / det; }
    // An ankle goes no further than this.
    float steep = hypotf(a, b), most = tanf(to_radians(32.f));
    if (steep > most) { a = a * most / steep; b = b * most / steep; }
    float up = -3.40282347e+38f, sum = -0.f;
    for (size_t i = 0; i < p.n; i++) up = mostf(up, off_plane(p.p[i], m, a, b));
    for (size_t i = 0; i < p.n; i++) { float d = up - off_plane(p.p[i], m, a, b); sum += d * d; }
    *rough = sqrtf(sum / n);
    float z = m.c[2] + a * (to.c[0] - m.c[0]) + b * (to.c[1] - m.c[1]) + up;
    return (Lay){v3(to.c[0], to.c[1], z), quat_between(ZWAY, unit(v3(-a, -b, 1.f)))};
}

typedef struct { const Land *g; V3 at; Quat yaw; V3s sole; float near, size; bool goes; V3s *pts; Mem *m; } Laying;
static bool try_at(const Laying *l, float dx, float dy, float *cost, Lay *out) {
    float size = l->size, top = l->near + 0.75f * size, h, rough;
    V3 to = add(l->at, quat_turn(l->yaw, v3(dx, dy, 0.f)));
    l->pts->n = 0;
    for (size_t i = 0; i < l->sole.n; i++) {
        V3 q = add(to, quat_turn(l->yaw, l->sole.p[i]));
        if (ground_high(l->g, q.c[0], q.c[1], top, &h)) PUSH(l->m, *l->pts, v3(q.c[0], q.c[1], h));
    }
    if (l->pts->n < (l->sole.n > 3 ? l->sole.n : 3)) return false;
    Lay lay = rest_on(*l->pts, to, &rough);
    float steep = quat_degrees(lay.tilt), toe = 0.f, heel = 0.f, shut = 0.f;
    // Not with its heel or its toes against what goes up there.
    size_t by = 0;
    for (size_t i = 0; i < l->sole.n; i++) {
        V3 p = l->sole.p[i], t = quat_turn(l->yaw, mul(p, 1.4f));
        by += ground_high(l->g, to.c[0] + t.c[0], to.c[1] + t.c[1], top, &h) && h > lay.at.c[2] + 0.02f * size + 1.4f * len(p) * tanf(to_radians(steep));
        toe = leastf(toe, p.c[1]);
        heel = mostf(heel, p.c[1]);
    }
    // As far from a high edge as that asks: the shin leans over the toes as it leaves and over the heel as it lands, and the foot has to get up.
    V3 up = quat_turn(lay.tilt, ZWAY);
    if (l->goes) for (int way = -1; way <= 1; way += 2) for (int k = 1; k <= 12; k++) {
        float d = 0.02f * (float)k * size;
        V3 q = add(to, quat_turn(l->yaw, v3(0.f, way < 0 ? toe - d : heel + d, 0.f)));
        float plane = lay.at.c[2] - (up.c[0] * (q.c[0] - lay.at.c[0]) + up.c[1] * (q.c[1] - lay.at.c[1])) / up.c[2];
        float over = ground_high(l->g, q.c[0], q.c[1], top, &h) ? h - plane : 0.f;
        shut = mostf(shut, over < 0.10f * size ? 0.f : mostf(1.f - d / ((way < 0 ? 0.52f : 0.7f) * over), 0.f));
    }
    // As flat, as whole and as near to where the step was to go as can be.
    float s = steep / 24.f, f = hypotf(dx, dy) / (0.10f * size);
    *cost = 1.5f * (float)by + 16.f * shut * shut + rough / (0.012f * size) + s * s + f * f;
    *out = lay;
    return true;
}
Lay ground_lay(Mem *m, const Land *g, V3 at, Quat yaw, V3s sole, float near, float step, bool goes) {
    if (!g->scene) return (Lay){quat_turn(g->tilt, at), g->tilt};
    V3s pts = {0};
    Laying l = {g, at, yaw, sole, near, step, goes, &pts, m};
    Lay best = {at, STILL}, lay;
    float cost = 0.f, c;
    bool any = false;
    for (int i = -17; i <= 17; i++) for (int k = -1; k <= 1; k++) {
        if (!try_at(&l, (float)k * 0.035f * step, (float)i * 0.02f * step, &c, &lay) || (any && !(c < cost - 1e-4f))) continue;
        best = lay;
        cost = c;
        any = true;
    }
    if (!any && !ground_high(g, at.c[0], at.c[1], near + 0.75f * step, &best.at.c[2])) best.at.c[2] = near;
    return best;
}

Height ground_height(Mem *m, const Roamed *r, const Stage *s) {
    Height h = {.sloped = r->under == UNDER_SLOPE};
    const char *why;
    if (h.sloped) h.back = quat_inv(ground_tilt(r->slope[0], r->slope[1]));
    if (r->under == UNDER_SCENE) h.scene = ground_scene(m, s, (RTexts){0}, (NearAsk){0}, &h.over, &why);
    return h;
}
V3 ground_flatten(const void *height, V3 p) {
    const Height *h = height;
    if (h->sloped) return quat_turn(h->back, p);
    if (!h->scene) return p;
    float z;
    if (!ground_high(&h->over, p.c[0], p.c[1], p.c[2] + 0.06f, &z) && !ground_high(&h->over, p.c[0], p.c[1], p.c[2] + 1.f, &z)) z = -1000.f;
    return v3(p.c[0], p.c[1], p.c[2] - z);
}
