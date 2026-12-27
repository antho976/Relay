// Arms beside a body that is wide: in every clip they hang as far out as its flesh needs, and no farther. src/rig/girth.rs in C.
#include "dress/in.h"
#include "dress/moves.h"

enum { ROUND = GIRTH_ROUND };
static float sector(float x, float y) { return remf(atan2f(y, x) / (float)TAU, 1.f) * (float)ROUND; }
static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }

static void on_half(GirthHalf *h, float high, V3 p) {
    if (p.c[2] < h->low || p.c[2] > high) return;
    size_t z = place((double)((p.c[2] - h->low) / h->step)), a = place((double)sector(p.c[0], p.c[1] - h->y)), n = h->out.n;
    float far = hypotf(p.c[0], p.c[1] - h->y);
    // What a point covers of the round is as wide as the skin's triangles are.
    for (size_t i = z; i < z + 2; i++) for (size_t k = a; k < a + 2; k++) { float *o = &AT(h->out, i < n ? i : n - 1).c[k % ROUND]; *o = mostf(*o, far); }
}
typedef struct { const Figure *f; Flags trunk; const Ids *cloth; bool worn; } Own;
static bool is_own(const Own *o, size_t v) {
    if (!o->worn && o->cloth && v < o->cloth->n && o->cloth->p[v] > 0) return false;
    return AT(o->trunk, AT(o->f->skin, v).c[0].bone);
}
static const Ids *layer_at(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }

static bool girth_of(Mem *m, const Figure *f, bool worn, struct Girth *out) {
    Words names = moved_plains(m, f);
    Pose g = rig_stands(m, f);
    size_t hips = moved_find(names, "pelvis"), chest = moved_find(names, "spine_03"), neck = moved_find(names, "neck_01");
    if (hips == NO_BONE || chest == NO_BONE || neck == NO_BONE) return false;
    Own own = {.f = f, .worn = worn, .cloth = layer_at(&f->mesh, "worn")};
    SIZED(m, own.trunk, names.n);
    for (size_t j = 0; j < names.n; j++) {
        const char *n = names.p[j];
        size_t p = f->joints.p[j].parent;
        own.trunk.p[j] = !strcmp(n, "pelvis") || begins(n, "spine") || begins(n, "thigh");
        // And what hangs from it: a skirt's own bones.
        if (p != NO_BONE && AT(own.trunk, p) && !begins(n, "clavicle") && !begins(n, "neck") && !begins(n, "calf")) own.trunk.p[j] = 1;
    }
    float hz = AT(g, hips).t.c[2], cz = AT(g, chest).t.c[2], nz = AT(g, neck).t.c[2], size = nz - hz, split = 0.5f * (hz + cz);
    float ends[2][2] = {{hz - 0.9f * size, split}, {split, nz}};
    *out = (struct Girth){.size = size};
    for (int i = 0; i < 2; i++) {
        GirthHalf *h = &out->half[i];
        float low = ends[i][0], high = ends[i][1], step = 0.08f * size;
        *h = (GirthHalf){.bone = i ? chest : hips, .low = low, .step = step, .y = AT(g, i ? chest : hips).t.c[1]};
        ZEROES(m, h->out, place((double)ceilf((high - low) / step)) + 1);
        for (size_t v = 0; v < f->skin.n; v++) if (is_own(&own, v)) on_half(h, high, AT(f->mesh.at, v));
        // And along its edges: a plate of few triangles is as wide as the same one of many.
        for (size_t t = 0; t + 2 < f->mesh.corners.n; t += 3) for (int k = 0; k < 3; k++) {
            uint32_t v = f->mesh.corners.p[t + (size_t)k], w = f->mesh.corners.p[t + (size_t)(k + 1) % 3];
            V3 p = AT(f->mesh.at, v), q = AT(f->mesh.at, w);
            size_t parts = place((double)(len(sub(q, p)) / (0.5f * step)));
            if (!parts || !is_own(&own, v) || !is_own(&own, w)) continue;
            for (size_t e = 1; e <= parts; e++) on_half(h, high, lerp(p, q, (float)e / (float)(parts + 1)));
        }
    }
    return true;
}

bool girth_needed(Mem *m, const Figure *f, bool wide_, struct Girth *out) {
    if (!girth_of(m, f, true, out)) return false;
    if (wide_) return true;
    struct Girth skin;
    if (!girth_of(m, f, false, &skin)) return false;
    const GirthHalf *hips = &out->half[0];
    // Below the hips' joint, where hands hang.
    size_t low = place((double)(0.9f * out->size / hips->step));
    static const size_t BESIDE[6] = {0, 1, ROUND / 2 - 1, ROUND / 2, ROUND / 2 + 1, ROUND - 1};
    for (size_t z = 0; z < low && z < hips->out.n; z++) for (int k = 0; k < 6; k++)
        if (hips->out.p[z].c[BESIDE[k]] > AT(skin.half[0].out, z).c[BESIDE[k]] + 0.08f * out->size) return true;
    return false;
}

/// Whether a ball at a place, seen as it would be at rest, is in the flesh.
static bool holds(const struct Girth *b, Pose rest, Pose g, V3 p, float r) {
    for (int i = 0; i < 2; i++) {
        const GirthHalf *h = &b->half[i];
        const Trs *is = &AT(g, h->bone);
        V3 q = trs_point(&AT(rest, h->bone), quat_turn(quat_inv(is->r), sub(p, is->t)));
        float z = (q.c[2] - h->low) / h->step;
        if (z < 0.f || z >= (float)h->out.n) continue;
        if (hypotf(q.c[0], q.c[1] - h->y) < AT(h->out, place((double)z)).c[place((double)sector(q.c[0], q.c[1] - h->y)) % ROUND] + r) return true;
    }
    return false;
}

typedef struct { size_t bone; float r; } ArmEnd;
typedef struct { const struct Girth *girth; Pose rest, g; V3 o, ahead, tips[4]; ArmEnd ends[4]; size_t many, fingers; float hips, s; } Reach;
static bool is_clear(const Reach *w, float deg) {
    Quat q = quat_axis(w->ahead, -to_radians(deg) * w->s);
    V3 last = w->o;
    for (size_t i = 0; i < w->many; i++) {
        const ArmEnd *e = &w->ends[i];
        V3 p = add(w->o, quat_turn(q, sub(AT(w->g, e->bone).t, w->o))), mid = add(last, mul(sub(p, last), 0.5f));
        bool first = last.c[0] == w->o.c[0] && last.c[1] == w->o.c[1] && last.c[2] == w->o.c[2];
        last = p;
        if (holds(w->girth, w->rest, w->g, p, e->r) || (!first && holds(w->girth, w->rest, w->g, mid, e->r))) return false;
    }
    for (size_t i = 0; i < w->fingers; i++) {
        V3 t = w->tips[i];
        if (holds(w->girth, w->rest, w->g, add(w->o, quat_turn(q, sub(t, w->o))), (t.c[2] < w->hips ? 0.09f : 0.02f) * w->girth->size)) return false;
    }
    return true;
}
static size_t beside(bool looped, size_t n, size_t i, int64_t d) {
    int64_t at = (int64_t)i + d, last = (int64_t)n - 1;
    if (!looped) return (size_t)(at < 0 ? 0 : at > last ? last : at);
    if (!last) return 0;
    at %= last;
    return (size_t)(at < 0 ? at + last : at);
}

void girth_clear(Mem *m, const Figure *f, Clip *c) {
    if (!f->girth) return;
    Reach w = {.girth = f->girth, .rest = rig_stands(m, f)};
    Words names = moved_plains(m, f);
    size_t chest = moved_find(names, "spine_03"), n = c->frames.n, legs[2] = {moved_find(names, "thigh_l"), moved_find(names, "thigh_r")};
    if (chest == NO_BONE) return;
    Quat still = quat_inv(AT(w.rest, chest).r);
    for (size_t side = 0; side < 2; side++) {
        const char *of = side ? "r" : "l";
        w.s = side ? -1.f : 1.f;
        static const char *const BONES[5] = {"upperarm", "lowerarm", "hand", "middle_01", "middle_03"}, *const DIGITS[4] = {"index", "middle", "ring", "pinky"};
        static const float WIDE[5] = {0.f, 0.10f, 0.06f, 0.05f, 0.03f};
        size_t arm[5], tips[4][2];
        for (int k = 0; k < 5; k++) arm[k] = moved_find(names, rig_words(m, "%s_%s", BONES[k], of));
        if (arm[0] == NO_BONE || arm[1] == NO_BONE || arm[2] == NO_BONE) continue;
        w.many = w.fingers = 0;
        for (int k = 1; k < 5; k++) if (arm[k] != NO_BONE) SPOT(w.ends, w.many++) = (ArmEnd){arm[k], WIDE[k] * w.girth->size};
        // And its fingers to their ends, the first and the last of them too: a skirt stands widest where they are.
        for (int k = 0; k < 4; k++) {
            size_t a = moved_find(names, rig_words(m, "%s_02_%s", DIGITS[k], of)), b = moved_find(names, rig_words(m, "%s_03_%s", DIGITS[k], of));
            if (a != NO_BONE && b != NO_BONE) { SPOT(tips, w.fingers)[0] = a; tips[w.fingers++][1] = b; }
        }
        Floats want = {0};
        SIZED(m, want, n);
        bool any = false;
        for (size_t i = 0; i < n; i++) {
            rig_globals(m, &f->joints, c->frames.p[i], &w.g);
            for (size_t k = 0; k < w.fingers; k++) { V3 a = AT(w.g, tips[k][0]).t, b = AT(w.g, tips[k][1]).t; w.tips[k] = add(b, sub(b, a)); }
            // What hangs is not where it was at rest: a leg set forward or a hip let down brings it out by some centimetres, under the hips' joints.
            w.hips = -FLT_MAX;
            if (f->sways.n) for (int k = 0; k < 2; k++) if (legs[k] != NO_BONE) w.hips = mostf(w.hips, AT(w.g, legs[k]).t.c[2]);
            w.ahead = quat_turn(quat_mul(AT(w.g, chest).r, still), v3(0.f, 1.f, 0.f));
            w.o = AT(w.g, arm[0]).t;
            want.p[i] = 0.f;
            for (int d = 0; d <= 35; d++) if (is_clear(&w, (float)d * 2.f)) { want.p[i] = (float)d * 2.f; break; }
            any = any || want.p[i] != 0.f;
        }
        if (!any) continue;
        // Over a few frames about each, so that it neither jumps nor dips back in.
        int64_t k = whole((double)mostf(ceilf(c->fps * 0.15f), 1.f));
        Floats most_ = {0};
        SIZED(m, most_, n);
        for (size_t i = 0; i < n; i++) { float x = 0.f; for (int64_t d = -k; d <= k; d++) x = mostf(x, AT(want, beside(c->looped, n, i, d))); most_.p[i] = x; }
        for (size_t i = 0; i < n; i++) {
            float x = -0.f;
            for (int64_t d = -k; d <= k; d++) x += AT(most_, beside(c->looped, n, i, d));
            // One that lies on a thigh was put there by the flesh and the cloth as they are in that pose.
            x = x / (float)(2 * k + 1) * (1.f - (i < c->lap.n ? withinf(c->lap.p[i].c[side], 0.f, 1.f) : 0.f));
            if (x < 0.01f) continue;
            Pose p = c->frames.p[i];
            rig_globals(m, &f->joints, p, &w.g);
            V3 ahead = quat_turn(quat_mul(AT(w.g, chest).r, still), v3(0.f, 1.f, 0.f));
            size_t over = f->joints.p[arm[0]].parent;
            Quat up = over == NO_BONE ? STILL : AT(w.g, over).r;
            AT(p, arm[0]).r = quat_norm(quat_mul(quat_inv(up), quat_mul(quat_axis(ahead, -to_radians(x) * w.s), AT(w.g, arm[0]).r)));
        }
    }
}
