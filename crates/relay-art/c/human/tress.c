// Hair: a cap over the scalp that gives it its fullness, and locks on it that run the way the style combs them, bend round the head and fall
// past it. Triangles, not cards: they need no see-through, throw a shadow and look the same in every engine. The C of src/rig/human/hair.rs.
#include "human/head.h"
#include "tex/noise.h"

#define PI_ 3.14159265358979323846264338327950288f
#define TAU_ 6.28318530717958647692528676655900577f
const char *const tress_STYLES[10] = {"crop", "short", "swept", "curly", "bob", "long", "bun", "ponytail", "mohawk", "bald"};
/// CROWN: out from the crown and forward over the brow. BACK: from the brow. TIED: gathered at a point behind. FALL: to both sides of a
/// parting, then down. UP: out of the middle. CURL: any way.
typedef enum { FLOW_CROWN, FLOW_BACK, FLOW_TIED, FLOW_FALL, FLOW_UP, FLOW_CURL } FlowIs;
/// How a style is combed, in centimetres on a head 23 cm tall: how far the cap stands off the scalp, and its lumps; how long, wide and thick
/// a lock is, and how far it lifts off the cap.
typedef struct { const char *style; float cap, lumps, long_, wide, thick, lift; FlowIs flow; V3 to; } Comb;
static const Comb COMBS[9] = {
    {"crop", 0.45f, 0.10f, 1.8f, 1.1f, 0.16f, -0.06f, FLOW_CROWN, {{0}}},
    {"short", 0.75f, 0.12f, 5.2f, 1.75f, 0.60f, 0.35f, FLOW_CROWN, {{0}}},
    {"swept", 0.95f, 0.10f, 8.5f, 1.8f, 0.62f, 0.45f, FLOW_BACK, {{0}}},
    {"curly", 2.1f, 0.75f, 3.2f, 1.5f, 0.95f, 0.35f, FLOW_CURL, {{0}}},
    {"bob", 0.95f, 0.06f, 19.f, 3.3f, 0.62f, 0.25f, FLOW_FALL, {{0}}},
    {"long", 0.95f, 0.06f, 40.f, 3.2f, 0.66f, 0.25f, FLOW_FALL, {{0}}},
    {"bun", 0.50f, 0.04f, 17.f, 1.8f, 0.42f, 0.12f, FLOW_TIED, {{0.f, 9.6f, 5.2f}}},
    {"ponytail", 0.50f, 0.04f, 17.f, 1.8f, 0.42f, 0.12f, FLOW_TIED, {{0.f, 9.8f, 4.6f}}},
    {"mohawk", 0.30f, 0.03f, 7.0f, 1.5f, 0.75f, 0.3f, FLOW_UP, {{0}}},
};
#define TRI(s, a, b, c) PUSH(m, (s)->tris, ((Tri){{a, b, c}}))
/// A number for a lock, 0 to 1.
static float die(uint32_t i, int32_t k, uint32_t seed) { return noise_unit(noise_hash((int32_t)i, k, 17, seed * 131u + 7u)); }
static V3 p_of(const RHumanFace *f, float x, float y, float z) { return add(f->at, v3(x * f->cm, y * f->cm, z * f->cm)); }
static float above(const RHumanFace *f, V3 p) { return facial_hairline(facial_cm(f, v3(fabsf(p.c[0]), p.c[1], p.c[2]))); }
static bool over_ear(const RHumanFace *f, V3 l) { return fabsf(l.c[0]) > facial_cm(f, f->ear).c[0] + 0.75f && l.c[2] < 2.4f * f->ear_size && fabsf(l.c[1] - 1.6f) < 2.9f; }

/// What the skin under some hair is cut and lifted by.
typedef struct { const RHumanFace *f; const FleshField *field; const HumanHair *x; const Comb *c; float by; V3s at; } Lift;
static float cap_edge(const void *of, V3 p) {                       // left out over the ears, and beside a crest
    const Lift *w = of;
    V3 l = facial_cm(w->f, p);
    float ear = facial_cm(w->f, w->f->ear).c[0] + 0.75f - fabsf(l.c[0]), up = above(w->f, p) + 0.2f;
    if (l.c[2] < 2.4f * w->f->ear_size && fabsf(l.c[1] - 1.6f) < 2.9f) up = leastf(up, ear);
    if (w->c->flow == FLOW_UP) up = leastf(up, 2.4f - fabsf(l.c[0]));
    return up * w->f->cm;
}
static float cap_by(const Lift *w, V3 p) {
    const Comb *c = w->c;
    const Wrap none = {{0, 0, 0}};
    V3 l = facial_cm(w->f, p);
    float thick = (float)w->x->thick, size = 0.55f + 0.45f * (float)w->x->long_, up = above(w->f, p);
    bool curl = c->flow == FLOW_CURL;
    float mid = c->flow == FLOW_UP ? easef((2.6f - fabsf(l.c[0])) / 0.8f) : 1.f, side = curl ? 0.72f + 0.28f * easef((l.c[2] - 1.f) / 6.f) : 1.f;
    float bumps = noise_smooth(mul(l, 1.f / 1.7f), w->x->seed, none) + 0.5f * noise_smooth(mul(l, 1.f / 0.8f), w->x->seed + 3, none);
    return (c->cap * mid * side * (curl ? size : 1.f) + c->lumps * bumps * size * mid) * thick * mostf(easef((up + 0.25f) / (curl ? 2.6f : 1.7f)), 0.06f);
}
static float beard_on(const Lift *w, V3 p) { return facial_is(w->f, FACE_IS_BEARD, p); }
static float beard_edge(const void *of, V3 p) { const Lift *w = of; return (beard_on(w, p) - 0.4f) * w->f->cm; }
static float beard_by(const Lift *w, V3 p) {
    const Wrap none = {{0, 0, 0}};
    float k = beard_on(w, p), by = w->by;
    V3 l = facial_cm(w->f, p);
    float chin = easef((-6.f - l.c[2]) / 4.f) * easef((-3.f - l.c[1]) / 4.f);
    return ((0.25f + 0.5f * by) + chin * 1.6f * by * by + 0.10f * noise_smooth(mul(l, 1.1f), w->x->seed + 5, none)) * mostf(easef((k - 0.3f) / 0.5f), 0.1f);
}
static void lift_some(void *of, size_t from, size_t to) {
    const Lift *w = of;
    for (size_t i = from; i < to; i++) { V3 p = AT(w->at, i); AT(w->at, i) = add(p, mul(unit(flesh_slope(w->field, p, w->f->cm * 0.25f)), (w->c ? cap_by(w, p) : beard_by(w, p)) * w->f->cm)); }
}
/// The skin inside the line where the edge is nothing, lifted.
static Rind lifted(Mem *m, const Rind *skin, Lift w, unsigned threads) {
    Rind s = rind_copy(m, skin);
    rind_keep(m, &s, (PlaceNumber){w.c ? cap_edge : beard_edge, &w}, 0.2f * w.f->cm, threads);
    w.at = s.at;
    share(s.at.n, 256, threads, lift_some, &w);
    return s;
}

/// Which way a lock runs at a place, in the head's centimetres.
static V3 flow(const Comb *c, V3 l, float side, float turn) {
    float y = l.c[1], z = l.c[2];
    switch (c->flow) {
    case FLOW_CROWN: {
        // A whorl a little to one side; on top it is all combed forward.
        V3 d = sub(l, v3(0.8f, 5.0f, 10.6f));
        float ahead = easef((z - 5.f) / 4.f) * easef((6.f - y) / 5.f);
        return add(add(unit(v3(d.c[0] + turn, d.c[1] + 0.6f, d.c[2] * 0.5f - 1.2f)), v3(0.f, -1.5f * ahead, 0.f)), v3(side * 0.25f * ahead, 0.f, -0.25f));
    }
    case FLOW_BACK: { float low = easef((2.f - z) / 5.f); return v3(0.12f * side + 0.25f * turn, 1.f, -0.25f - 0.8f * low - 0.5f * easef((y - 5.f) / 4.f)); }
    case FLOW_TIED: return unit(sub(c->to, l));
    case FLOW_FALL: { float top = easef((z - 5.5f) / 4.f), brow = easef((-3.f - y) / 3.f); return v3(side * (0.10f + 1.0f * top + 0.4f * brow), 0.32f * top + 0.12f + 0.75f * brow, -0.25f - 1.2f * (1.f - top)); }
    case FLOW_UP: return v3(0.15f * turn, 0.55f, 1.f);
    case FLOW_CURL: { float a = turn * PI_ * 1.3f; return v3(cosf(a), sinf(a) * 0.6f, sinf(a)); }
    }
    return l;
}

Rind tress_lock(Mem *m, V3s line, V3s out, float wide, float thick, bool blunt) {
    uint32_t n = (uint32_t)line.n;
    if (n < 2 || out.n != line.n) give_up("a lock along no line");
    Rind s = {0};
    for (uint32_t i = 0; i < n; i++) {
        float t = (float)i / (float)(n - 1);
        V3 p = AT(line, i), along = unit(sub(AT(line, i + 1 < n ? i + 1 : n - 1), AT(line, i ? i - 1 : 0))), across = unit(cross(along, AT(out, i))), up = unit(cross(across, along));
        // Narrow at the root, full in the middle, a point at the end.
        float full = blunt ? easef(t * 3.f + 0.45f) * (1.f - 0.75f * easef((t - 0.8f) / 0.2f)) : easef(t * 2.6f + 0.4f) * (1.f - powf(mostf((t - 0.35f) / 0.65f, 0.f), 1.6f) * 0.94f);
        float w = wide * 0.5f * full, h = thick * (0.35f + 0.65f * full);
        PUSH(m, s.at, add(p, mul(across, w)));
        PUSH(m, s.at, add(p, mul(up, h)));
        PUSH(m, s.at, add(p, mul(across, -w)));
    }
    for (uint32_t i = 0; i < n - 1; i++) for (uint32_t k = 0; k < 3; k++) { uint32_t a = i * 3 + k, b = i * 3 + (k + 1) % 3, c = i * 3 + 3 + (k + 1) % 3, d = i * 3 + 3 + k; TRI(&s, a, d, c); TRI(&s, a, c, b); }
    uint32_t e = (n - 1) * 3;
    TRI(&s, 0, 1, 2);
    TRI(&s, e, e + 2, e + 1);
    float vol = -0.f;
    V3 o = AT(s.at, 0);
    for (size_t i = 0; i < s.tris.n; i++) { Tri t = AT(s.tris, i); vol += dot(sub(AT(s.at, t.v[0]), o), cross(sub(AT(s.at, t.v[1]), o), sub(AT(s.at, t.v[2]), o))); }
    if (vol < 0.f) for (size_t i = 0; i < s.tris.n; i++) { Tri *t = &AT(s.tris, i); uint32_t a = t->v[1]; t->v[1] = t->v[2]; t->v[2] = a; }
    return s;
}
static void put(Mem *m, Tresses *out, Rind s, bool face) { if (s.tris.n) PUSH(m, *out, ((Tress){s, face})); }

/// What a head's hair is gathered into: a coil, or a tail with the band round it.
static void tied(Mem *m, const HumanHair *x, const RHumanFace *f, const FleshField *field, V3 at, bool bun, Tresses *all) {
    float long_ = (float)x->long_, thick = (float)x->thick, cm = f->cm;
    V3 foot = flesh_onto(field, p_of(f, at.c[0], at.c[1], at.c[2]), cm * 0.2f, cm * 4.f, 3), up = unit(flesh_slope(field, foot, cm * 0.5f));
    V3s line = {0}, outs = {0};
    if (bun) {
        // Locks wound round a ball.
        V3 mid = add(foot, mul(up, 2.0f * cm * sqrtf(thick))), a = unit(cross(up, v3(1.f, 0.f, 0.f))), b = cross(up, a);
        float r = 2.7f * cm * sqrtf(thick);
        for (int i = 0; i < 14; i++) {
            float k = (float)i / 14.f;
            line.n = outs.n = 0;
            for (int s = 0; s <= 8; s++) {
                // From its foot to its middle, winding.
                float t = (float)s / 8.f, turn = TAU_ * (k + 0.42f * t), high = -0.75f + 1.65f * t, round = sqrtf(mostf(1.f - high * high, 0.02f));
                V3 d = add(mul(up, high), mul(add(mul(a, cosf(turn)), mul(b, sinf(turn))), round));
                PUSH(m, line, add(mid, mul(d, r * 0.9f)));
                PUSH(m, outs, d);
            }
            put(m, all, tress_lock(m, line, outs, 2.0f * cm * thick, 0.6f * cm * thick, false), false);
        }
        Rind s = {0};
        for (int i = 0; i <= 8; i++) for (int j = 0; j < 10; j++) {
            float a1 = (float)i / 8.f * PI_, b1 = (float)j / 10.f * TAU_;
            PUSH(m, s.at, add(mid, mul(add(mul(up, cosf(a1)), mul(add(mul(a, cosf(b1)), mul(b, sinf(b1))), sinf(a1))), r * 0.93f)));
        }
        for (uint32_t i = 0; i < 8; i++) for (uint32_t j = 0; j < 10; j++) {
            uint32_t p = i * 10 + j, q = i * 10 + (j + 1) % 10, t = i * 10 + 10 + (j + 1) % 10, u = i * 10 + 10 + j;
            if (i > 0) TRI(&s, p, t, q);
            if (i < 7) TRI(&s, p, u, t);
        }
        rind_compact(m, &s);
        put(m, all, s, false);
        return;
    }
    for (uint32_t i = 0; i < 18; i++) {
        float a = (float)i * 2.4f, r = 1.25f * cm * thick * sqrtf(((float)i + 0.5f) / 18.f), far = (19.f + 5.f * die(i, 5, x->seed)) * long_, sn = sinf(a), cs = cosf(a);
        line.n = outs.n = 0;
        for (int s = 0; s <= 9; s++) {
            float t = (float)s / 9.f;
            // Out from the band, over, and down; fullest a third of the way.
            V3 run = add(mul(v3(0.f, 1.f, 0.f), (1.0f + 4.2f * easef(t * 2.2f) - 1.2f * t) * cm), v3(0.f, 0.f, (1.8f * easef(t * 4.f) - far * t * powf(t, 0.35f)) * cm));
            float swell = 0.75f + 1.1f * sinf(t * PI_ * 0.9f);
            V3 d = v3(cs, sn * (0.4f + 0.6f * t), sn * (1.f - t)), p = add(add(foot, run), mul(d, r * swell));
            float gap = flesh_at(field, p);
            if (gap < 0.8f * cm) p = add(p, mul(unit(flesh_slope(field, p, cm)), 0.8f * cm - gap));
            PUSH(m, line, p);
            PUSH(m, outs, unit(add(d, v3(0.f, 0.2f, 0.f))));
        }
        put(m, all, tress_lock(m, line, outs, 1.9f * cm * thick, 0.75f * cm * thick, false), false);
    }
}

/// Where the lock of a number starts, `n` spread evenly over the head; false where no hair grows.
static bool root(const RHumanFace *f, const FleshField *field, const Comb *c, size_t i, size_t n, V3 *out) {
    const V3 mid = v3(0.f, 0.9f, 2.4f);
    float t = ((float)i + 0.5f) / (float)n, up = 1.f - 1.75f * t, a = (float)i * 2.399963f, r = sqrtf(mostf(1.f - up * up, 0.f));
    V3 d = v3(r * cosf(a), r * sinf(a), up), p = flesh_onto(field, p_of(f, mid.c[0] + d.c[0] * 9.f, mid.c[1] + d.c[1] * 9.f, mid.c[2] + d.c[2] * 9.f), f->cm * 0.2f, f->cm * 5.f, 3), l = facial_cm(f, p);
    float high = above(f, p);
    *out = p;
    if (!(high > 0.15f && !over_ear(f, l) && len(sub(l, mid)) < 14.f)) return false;
    switch (c->flow) {
    case FLOW_UP: return fabsf(l.c[0]) < 1.5f && l.c[2] > -2.f;
    // A lock that would fall over the eyes starts further up; the back is covered from above.
    case FLOW_FALL: return (l.c[2] > 5.0f || (l.c[1] > -1.f && l.c[2] > 1.f)) && fabsf(l.c[0] - 0.9f) > 0.25f;
    case FLOW_TIED: return high < 5.f || l.c[2] > 6.f;
    case FLOW_CROWN: case FLOW_BACK: case FLOW_CURL: return true;
    }
    return true;
}
static void locks(Mem *m, const HumanHair *x, const RHumanFace *f, const FleshField *field, const Comb *c, size_t tris, Tresses *all) {
    float long_ = (float)x->long_, thick = (float)x->thick, cm = f->cm;
    bool hangs = c->flow == FLOW_FALL;
    // Hair this short is only the cap.
    if (c->long_ < 2.f) return;
    size_t steps = hangs ? 9 + place((double)(long_ * c->long_ / 9.f)) : 7, each = steps * 6 + 2, want = tris / each, kept = 0;
    if (steps > 1u << 20) give_up("hair without end");
    want = want < 8 ? 8 : want > 1200 ? 1200 : want;
    V3 p;
    for (size_t i = 0; i < 400; i++) kept += root(f, field, c, i, 400, &p);
    size_t n = want * 400 / (kept ? kept : 1);
    V3s line = {0}, out_of = {0}, had = {0};
    for (size_t i = 0; i < n; i++) {
        if (!root(f, field, c, i, n, &p)) continue;
#define R(k) die((uint32_t)i, k, x->seed)
        V3 l = facial_cm(f, p);
        float side = l.c[0] - (hangs ? 0.9f : 0.f) < 0.f ? -1.f : 1.f, turn = 2.f * R(0) - 1.f, far = c->long_ * long_ * (0.75f + 0.5f * R(1));
        if (hangs) {
            // Every lock ends at about the same height, whatever its root.
            float end = 3.0f - c->long_ * long_ * (0.92f + 0.16f * R(1)) + 7.5f * easef((-1.5f - l.c[1]) / 5.f) * (c->long_ < 25.f ? 1.f : 0.f);
            far = mostf(l.c[2] - end, 4.f) + easef((l.c[2] - 6.f) / 4.f) * 5.f;
        }
        if (c->flow == FLOW_CROWN || c->flow == FLOW_BACK) {
            // No longer than to a little past where hair grows, or it would hang over the ears.
            V3 q = p;
            float gone = 0.f;
            while (gone < far) {
                V3 up = unit(flesh_slope(field, q, cm * 0.5f)), at = facial_cm(f, q);
                if (above(f, q) < (at.c[1] < -5.f ? -2.6f : -0.5f) || over_ear(f, at)) break;
                V3 d = unit(flow(c, at, side, turn));
                q = flesh_onto(field, add(q, mul(unit(sub(d, mul(up, dot(d, up)))), 0.4f * cm)), cm * 0.2f, cm, 3);
                gone += 0.4f;
            }
            far = leastf(far, gone);
            if (far < 0.8f) continue;
        }
        float ds = far / (float)steps, base = c->cap * thick + (c->lift + 0.55f * R(2) * c->thick) * thick;
        V3 q = p, dir = v3(0.f, 0.f, 0.f);
        line.n = out_of.n = 0;
        for (size_t s = 0; s <= steps; s++) {
            float t = (float)s / (float)steps;
            V3 up = unit(flesh_slope(field, q, cm * 0.5f));
            // It rises out of the scalp and comes down at its end, or stands free.
            float off = hangs ? base * easef(t * 5.f + 0.35f) : c->flow == FLOW_UP ? base + t * far * 0.9f
                : base * easef(t * 3.f + 0.4f) * (1.f - 0.35f * t) + c->lift * thick * 0.8f * sinf(t * PI_);
            float gap = flesh_at(field, q) / cm;
            if (c->flow == FLOW_UP) {
                V3 o = add(p, mul(up, (c->cap * 0.3f + off) * cm));
                q = p;
                o = add(o, mul(v3(0.3f * turn, 0.6f * t * t * far * 0.35f, 0.f), cm));
                if (facial_cm(f, p).c[2] < 4.f) o = add(o, v3(0.f, 0.f, -t * t * far * 0.25f * cm));
                PUSH(m, line, o);
                PUSH(m, out_of, v3(0.f, -1.f, 0.f));
                continue;
            }
            // Kept so far off the head; past it, where it hangs, only kept out of it.
            if (gap < off || !hangs || facial_cm(f, q).c[2] > 1.f) q = add(q, mul(up, (off - gap) * cm));
            PUSH(m, line, q);
            V3 o = gap < off + 2.5f || !out_of.n ? up : AT(out_of, out_of.n - 1);
            PUSH(m, out_of, o);
            V3 at = facial_cm(f, q), d = unit(flow(c, at, side, turn));
            // Along the head while it is on it.
            if (!(hangs && gap > off + 0.6f && at.c[2] < 1.f)) d = unit(sub(d, mul(up, dot(d, up))));
            if (hangs && at.c[2] < 0.f) d = unit(add(mul(d, 0.35f), v3(0.03f * turn * sinf(at.c[2] * 0.5f), 0.f, -1.f)));
            // It does not turn in its own length.
            dir = s == 0 ? d : unit(add(mul(dir, 0.55f), mul(d, 0.65f)));
            q = add(q, mul(dir, ds * cm));
        }
        // The bends it was pushed into are eased.
        for (int again = 0; again < 2; again++) {
            SIZED(m, had, line.n);
            copy(had.p, line.p, line.n * sizeof *had.p);
            for (size_t k = 1; k + 1 < line.n; k++) AT(line, k) = add(mul(AT(had, k), 0.5f), mul(add(AT(had, k - 1), AT(had, k + 1)), 0.25f));
        }
        float wide = c->wide * (0.75f + 0.5f * R(3)) * (0.75f + 0.25f * thick) * cm;
        put(m, all, tress_lock(m, line, out_of, wide, c->thick * thick * (0.8f + 0.4f * R(4)) * cm, hangs), false);
#undef R
    }
    if (c->flow == FLOW_TIED) tied(m, x, f, field, c->to, !strcmp(x->style, "bun"), all);
}

/// A beard: the skin of the jaw lifted, and short locks down from it.
static void beard(Mem *m, const HumanHair *x, const RHumanFace *f, const FleshField *field, const Rind *skin, Tresses *all, unsigned threads) {
    float by = (float)x->beard, cm = f->cm;
    Lift w = {f, field, x, NULL, by, {0}};
    put(m, all, lifted(m, skin, w, threads), true);
    size_t n = 60 + place((double)(150.f * by));
    V3s roots = {0}, line = {0}, outs = {0};
    for (size_t i = 0; i < skin->at.n; i++) if (beard_on(&w, AT(skin->at, i)) > 0.75f) PUSH(m, roots, AT(skin->at, i));
    if (n > roots.n) n = roots.n;
    for (size_t i = 0; i < n; i++) {
#define R(k) die((uint32_t)i, k, x->seed + 9)
        V3 p = AT(roots, i * roots.n / n), l = facial_cm(f, p), q = p;
        float low = easef((-6.f - l.c[2]) / 4.f) * easef((-2.f - l.c[1]) / 5.f), far = (1.6f + 1.2f * R(0)) * (0.7f + 0.6f * by) + low * by * by * 6.f;
        line.n = outs.n = 0;
        for (int s = 0; s <= 5; s++) {
            float t = (float)s / 5.f, off = 0.12f + (0.25f + 0.5f * by + low * 1.4f * by * by) * easef(t * 3.f + 0.2f), gap = flesh_at(field, q) / cm;
            V3 up = unit(flesh_slope(field, q, cm * 0.4f));
            if (gap < off) q = add(q, mul(up, (off - gap) * cm));
            PUSH(m, line, q);
            PUSH(m, outs, gap < 3.f ? up : v3(0.f, -1.f, 0.2f));
            V3 d = unit(v3(-l.c[0] * 0.05f + 0.3f * (R(1) - 0.5f), low > 0.3f ? -0.12f : 0.15f, -1.f));
            if (!(low > 0.3f && t > 0.2f)) d = unit(sub(d, mul(up, dot(d, up))));
            q = add(q, mul(d, far / 5.f * cm));
        }
        put(m, all, tress_lock(m, line, outs, (0.8f + 0.5f * R(2)) * cm, 0.32f * cm, false), true);
#undef R
    }
}

Tresses tress_grow(Mem *m, const HumanHair *x, const RHumanFace *f, const FleshField *field, const Rind *scalp, unsigned threads) {
    Tresses out = {0};
    const Comb *c = NULL;
    for (int i = 0; i < 9 && !c; i++) if (!strcmp(x->style, COMBS[i].style)) c = &COMBS[i];
    if (c) {
        Rind cap = lifted(m, scalp, (Lift){f, field, x, c, 0.f, {0}}, threads);
        // The cap is as fine as the skin it is lifted off: on a body of many triangles it would leave the locks none.
        size_t left = x->tris > cap.tris.n ? x->tris - cap.tris.n : 0;
        put(m, &out, cap, false);
        locks(m, x, f, field, c, left > x->tris / 2 ? left : x->tris / 2, &out);
    }
    if (x->beard > 0.) beard(m, x, f, field, scalp, &out, threads);
    return out;
}
/// All with the head down to the chin, then the neck, then the top of the back, so that it does not swing through them.
void tress_hang(V3 p, const V3 bones[4], float w[4]) {
    int k = 0;
    for (int i = 0; i < 4; i++) w[i] = 0.f;
    if (p.c[2] >= bones[0].c[2]) { w[0] = 1.f; return; }
    while (k < 3 && !(p.c[2] >= bones[k + 1].c[2])) k++;
    if (k == 3) { w[3] = 1.f; return; }
    float t = (bones[k].c[2] - p.c[2]) / mostf(bones[k].c[2] - bones[k + 1].c[2], 1e-6f);
    w[k] = 1.f - t;
    w[k + 1] = t;
}
