// Its bones, and what holds each point of its skin. A row's bones lie end to end; a point is held by the three it lies nearest, as a curve goes
// through the middles of a row of rods, so that a bend is round however few they are.
#include "serpent/work.h"

const char *serpent_called(Mem *m, const RSerpent *r, const char *what) { return recipe_is(r->name, "body") ? what : rig_words(m, "%.*s_%s", (int)r->name.n, r->name.p, what); }
static const char *nth(Mem *m, const RSerpent *r, size_t i) { return rig_words(m, "%.*s_%02zu", (int)r->name.n, r->name.p, i + 1); }
/// Along the line, its back up: x the way it goes, z its up.
static Quat framed(V3 way, V3 up) {
    way = unit(way); up = sub(up, mul(way, dot(up, way)));
    if (len(up) < 1e-4f) { up = fabsf(way.c[1]) < .9f ? v3(0.f, 1.f, 0.f) : v3(0.f, 0.f, 1.f); up = sub(up, mul(way, dot(up, way))); }
    up = unit(up);
    const V3 side = cross(up, way); const float a[3][3] = {{way.c[0], side.c[0], up.c[0]}, {way.c[1], side.c[1], up.c[1]}, {way.c[2], side.c[2], up.c[2]}}, t = a[0][0] + a[1][1] + a[2][2];
    Quat q;
    if (t > 0.f) { const float s = sqrtf(t + 1.f) * 2.f; q = (Quat){{(a[2][1] - a[1][2]) / s, (a[0][2] - a[2][0]) / s, (a[1][0] - a[0][1]) / s, s / 4.f}}; }
    else if (a[0][0] > a[1][1] && a[0][0] > a[2][2]) { const float s = sqrtf(1.f + a[0][0] - a[1][1] - a[2][2]) * 2.f; q = (Quat){{s / 4.f, (a[0][1] + a[1][0]) / s, (a[0][2] + a[2][0]) / s, (a[2][1] - a[1][2]) / s}}; }
    else if (a[1][1] > a[2][2]) { const float s = sqrtf(1.f + a[1][1] - a[0][0] - a[2][2]) * 2.f; q = (Quat){{(a[0][1] + a[1][0]) / s, s / 4.f, (a[1][2] + a[2][1]) / s, (a[0][2] - a[2][0]) / s}}; }
    else { const float s = sqrtf(1.f + a[2][2] - a[0][0] - a[1][1]) * 2.f; q = (Quat){{(a[0][2] + a[2][0]) / s, (a[1][2] + a[2][1]) / s, s / 4.f, (a[1][0] - a[0][1]) / s}}; }
    return quat_norm(q);
}
Quat serpent_framed(V3 way, V3 up) { return framed(way, up); }
static const float RIM = .35f;                              // how far before its end a sandworm's lobes turn, in half thicknesses
#define JAW_AT .085f
SerpentBones serpent_bones(Mem *m, const RSerpent *r) {
    SerpentBones o = {0}; Mem own;
    mem_open(&own);
    const SerpentMade s = serpent_made(&own, r); const char *last = NULL;
    if (s.kind->form == SERPENT_SLIME) {
        // Each by itself on what it stands on: none is pulled wide with another.
        static const float UP[3] = {.06f, .42f, .86f};
        for (size_t i = 0; i < 3; i++) { const SerpentAt f = serpent_on(&s.line, s.line.long_ * UP[i]); PUSH(m, o, ((SerpentBone){nth(m, r, i), NULL, f.at, framed(f.way, f.up), true})); }
        const SerpentAt f = serpent_on(&s.line, s.line.long_ * .36f);
        for (int i = 0; i < 6; i++) { const float a = 2.f * PIf * (float)i / 6.f; const V3 out = add(mul(f.side, sinf(a)), mul(f.up, cosf(a))); PUSH(m, o, ((SerpentBone){serpent_called(m, r, rig_words(m, "side_%d", i + 1)), NULL, add(f.at, mul(out, s.thick * .62f)), framed(f.way, out), true})); }
        mem_close(&own);
        return o;
    }
    for (size_t i = 0; i < r->bones; i++) {
        const SerpentAt a = serpent_on(&s.line, s.trunk * (float)i / (float)r->bones), b = serpent_on(&s.line, s.trunk * (float)(i + 1) / (float)r->bones); const V3 way = unit(sub(b.at, a.at)), up = unit(sub(a.up, mul(way, dot(a.up, way)))); const char *name = nth(m, r, i);
        PUSH(m, o, ((SerpentBone){name, last, a.at, framed(way, up), true}));
        last = name;
    }
#define ON(what) serpent_called(m, r, what)
    if (s.head > 0.f) {
        const Quat q = framed(s.neck.way, s.neck.up); const float in = s.kind->corner - .06f;
        PUSH(m, o, ((SerpentBone){ON("head"), last, s.neck.at, q, true}));
        PUSH(m, o, ((SerpentBone){ON("jaw"), ON("head"), snake_hinge(&s, JAW_AT, 0.f, .01f), q, true}));
        static const float T[3] = {0.f, .20f, .37f}; static const char *const TONGUE[3] = {"tongue_01", "tongue_02", "tongue_03"};
        for (int i = 0; i < 3; i++) PUSH(m, o, ((SerpentBone){ON(TONGUE[i]), i ? ON(TONGUE[i - 1]) : ON("head"), snake_hinge(&s, in + T[i], 0.f, snake_ring(&s, mostf(in + T[i], s.kind->corner)).lip - .012f), q, true}));
        if (s.kind->fang > 0.f) for (int i = 0; i < 2; i++) PUSH(m, o, ((SerpentBone){ON(i ? "fang_r" : "fang_l"), ON("head"), snake_fang_at(&s, !i), q, true}));
    }
    if (s.kind->form == SERPENT_MAW) {
        const SerpentAt f = serpent_on(&s.line, s.line.long_ - RIM * s.thick);
        for (int i = 0; i < 6; i++) { const float a = 2.f * PIf * (float)i / 6.f; const V3 out = add(mul(f.side, sinf(a)), mul(f.up, cosf(a))); PUSH(m, o, ((SerpentBone){ON(rig_words(m, "lip_%d", i + 1)), last, add(f.at, mul(out, s.thick * .92f)), framed(f.way, out), true})); }
    }
#undef ON
    mem_close(&own);
    return o;
}
const char *serpent_rides(Mem *m, const RSerpent *r, uint32_t piece) {
    const SerpentKind *k = serpent_kind(r->kind); const bool snake = k && k->form == SERPENT_SNAKE;
    switch (piece) {
        case SERPENT_EYE: return serpent_called(m, r, "head");
        case SERPENT_TEETH: return snake ? serpent_called(m, r, "head") : NULL;
        case SERPENT_JAW_TEETH: return serpent_called(m, r, "jaw");
        case SERPENT_FANG_L: return serpent_called(m, r, "fang_l");
        case SERPENT_FANG_R: return serpent_called(m, r, "fang_r");
        case SERPENT_RATTLE: return nth(m, r, 0);
        case SERPENT_CORE: return nth(m, r, 1);
        default: return NULL;
    }
}
/// The bones of a row that a place `u` bones along it hangs on, and how much: the quadratic B-spline round their middles.
static void along(float u, size_t n, float by[3], size_t on[3]) {
    const float x = withinf(u, 0.f, (float)n) - .5f, mid = floorf(x + .5f), d = x - mid; const float w[3] = {.5f * (.5f - d) * (.5f - d), .75f - d * d, .5f * (.5f + d) * (.5f + d)};
    for (int i = 0; i < 3; i++) { on[i] = (size_t)withinf(mid + (float)(i - 1), 0.f, (float)(n - 1)); by[i] = w[i]; }
}
static void shared(Mem *m, Shares *to, size_t bone, float by) {
    if (!(by > 0.f)) return;
    for (size_t i = 0; i < to->n; i++) if (to->p[i].bone == bone) { to->p[i].by += by; return; }
    PUSH(m, *to, ((Share){(uint16_t)bone, by}));
}
static float jawed(const SerpentMade *s, const SerpentFace *f) {
    const float c = s->kind->corner;
    if (f->t > c) return f->z < 0.f ? 1.f : 0.f;
    const float ahead = withinf((f->t - JAW_AT) / (c - JAW_AT), 0.f, 1.f), soft = .11f + (.012f - .11f) * ahead;
    return serpent_eased(ahead) * serpent_step(soft, -soft, f->z);
}
bool serpent_hold(Mem *m, const RSerpent *r, uint32_t piece, const Joints *names, V3s points, SharesList *out) {
    Mem own;
    mem_open(&own);
    const SerpentMade s = serpent_made(&own, r); const SerpentBones all = serpent_bones(&own, r); Ats at = {0}; bool there = true;
    for (size_t i = 0; i < all.n; i++) { size_t j = 0; while (j < names->n && strcmp(names->p[j].name, all.p[i].name)) j++; there &= j < names->n; PUSH(&own, at, j); }
    const size_t n = r->bones; const SerpentCups cups = piece == SERPENT_SUCKERS ? serpent_cups(&own, &s) : (SerpentCups){0};
    for (size_t v = 0; v < points.n && there; v++) {
        V3 p = points.p[v]; Shares w = {0};
        // A sucker goes whole, as its middle does.
        if (cups.n) { float best = 3e38f; size_t is = 0; for (size_t i = 0; i < cups.n; i++) { const float d = len(sub(cups.p[i].at, p)) / cups.p[i].r; if (d < best) { best = d; is = i; } } p = cups.p[is].at; }
        if (s.kind->form == SERPENT_SLIME) {
            const SerpentAt f = serpent_on(&s.line, 0.f); const V3 d = sub(p, f.at); const float up = withinf(dot(d, f.way) / s.line.long_, 0.f, 1.f), x = dot(d, f.side), z = dot(d, f.up), side = .62f * serpent_step(.10f, .32f, up) * serpent_step(.72f, .46f, up) * serpent_step(.35f, .9f, sqrtf(x * x + z * z) / s.thick);
            const float low = serpent_step(.42f, .06f, up), top = serpent_step(.42f, .86f, up); float a = atan2f(x, z) / (2.f * PIf) * 6.f;
            a = a < 0.f ? a + 6.f : a;
            const size_t k = (size_t)a % 6; const float t = serpent_eased(a - floorf(a));
            shared(m, &w, at.p[0], low * (1.f - side)); shared(m, &w, at.p[1], (1.f - low - top) * (1.f - side)); shared(m, &w, at.p[2], top * (1.f - side));
            shared(m, &w, at.p[3 + k], side * (1.f - t)); shared(m, &w, at.p[3 + (k + 1) % 6], side * t);
            PUSH(m, *out, w);
            continue;
        }
        if (piece == SERPENT_TONGUE) {
            const float t = serpent_face(&s, p).t - (s.kind->corner - .06f), two = serpent_step(.08f, .30f, t), three = serpent_step(.28f, .46f, t);
            shared(m, &w, at.p[n + 2], 1.f - two); shared(m, &w, at.p[n + 3], two * (1.f - three)); shared(m, &w, at.p[n + 4], two * three);
            PUSH(m, *out, w);
            continue;
        }
        const float far = serpent_nearest(&s.line, p, NULL); float by[3], rest = 1.f; size_t on[3];
        along(far / s.trunk * (float)n, n, by, on);
        if (s.head > 0.f) {
            const SerpentFace f = serpent_face(&s, p); const float gap = s.trunk / (float)n, h = far < s.trunk - gap * 2.f ? 0.f : serpent_step(-.35f * gap / s.head, .13f, f.t), jaw = h > 0.f ? jawed(&s, &f) : 0.f;
            shared(m, &w, at.p[n], h * (1.f - jaw)); shared(m, &w, at.p[n + 1], h * jaw);
            rest -= h;
        }
        if (s.kind->form == SERPENT_MAW) {
            const SerpentAt f = serpent_on(&s.line, s.line.long_); const V3 d = sub(p, f.at); const float e = serpent_step(-RIM - .1f, .08f, dot(d, f.way) / s.thick); float a = atan2f(dot(d, f.side), dot(d, f.up)) / (2.f * PIf) * 6.f;
            a = a < 0.f ? a + 6.f : a;
            const size_t k = (size_t)a % 6; const float t = serpent_step(.22f, .78f, a - floorf(a));
            shared(m, &w, at.p[n + k], e * (1.f - t)); shared(m, &w, at.p[n + (k + 1) % 6], e * t);
            rest -= e;
        }
        for (int i = 0; i < 3; i++) shared(m, &w, at.p[on[i]], by[i] * rest);
        PUSH(m, *out, w);
    }
    mem_close(&own);
    return there;
}

// ---- any row of bones
Ats serpent_row(Mem *m, const Joints *j, const char *name) {
    Ats o = {0}; const size_t n = strlen(name);
    // tail_01, tail_1 or tail_001: numbers one after another, wherever they begin.
    for (size_t i = 0; i < j->n; i++) {
        const char *p = j->p[i].name; size_t k = n + 1, digits = 0;
        if (strncmp(p, name, n) || p[n] != '_') continue;
        while (p[k] >= '0' && p[k] <= '9') { k++; digits++; }
        if (!digits || digits > 4 || p[k]) continue;
        // It has to hang on the one before: a row is one line.
        if (o.n && j->p[i].parent != o.p[o.n - 1]) continue;
        PUSH(m, o, i);
    }
    return o;
}
SharesList serpent_along(Mem *m, const Figure *f, Ats row, V3s points) {
    SharesList o = {0}; Mem own;
    mem_open(&own);
    const Pose g = rig_stands(&own, f); V3s at = {0};
    for (size_t i = 0; i < row.n; i++) PUSH(&own, at, AT(g, row.p[i]).t);
    // The last goes on as far as the one before it does.
    PUSH(&own, at, at.n > 1 ? sub(mul(at.p[at.n - 1], 2.f), at.p[at.n - 2]) : add(at.p[0], v3(0.f, 0.f, .1f)));
    for (size_t v = 0; v < points.n; v++) {
        float best = 3e38f, u = 0.f, by[3]; size_t on[3]; Shares w = {0};
        for (size_t i = 0; i + 1 < at.n; i++) {
            const V3 ab = sub(at.p[i + 1], at.p[i]), ap = sub(points.p[v], at.p[i]); const float t = withinf(dot(ap, ab) / mostf(dot(ab, ab), 1e-20f), 0.f, 1.f), d = len(sub(ap, mul(ab, t)));
            if (d < best) { best = d; u = (float)i + t; }
        }
        along(u, row.n, by, on);
        for (int i = 0; i < 3; i++) shared(m, &w, row.p[on[i]], by[i]);
        PUSH(m, o, w);
    }
    mem_close(&own);
    return o;
}
void serpent_shapes(Mem *m, const RSerpent *r, V3s at, Ids part, uint32_t own_, Morphs *out) {
    const SerpentKind *k = serpent_kind(r->kind);
    if (!k || !(k->form == SERPENT_SNAKE) || !(r->hood > 0.)) return;
    Mem own; MoveList moves = {0};
    mem_open(&own);
    const SerpentMade s = serpent_made(&own, r);
    for (size_t v = 0; v < at.n; v++) {
        if (AT(part, v) != own_) continue;
        const float far = serpent_nearest(&s.line, at.p[v], NULL) / s.trunk, much = serpent_step(.735f, .865f, far) * serpent_step(1.005f, .905f, far);
        if (!(much > 1e-3f)) continue;
        const SerpentAt f = serpent_on(&s.line, far * s.trunk); const V3 d = sub(at.p[v], f.at); const float x = dot(d, f.side), z = dot(d, f.up), rr = serpent_thick(&s, far * s.trunk), wider = 1.f + 2.5f * (float)r->hood * much;
        // The ribs spread to its sides and lay the skin flat between them, a little cupped to its belly.
        const float edge = withinf(fabsf(x) / mostf(rr, 1e-9f), 0.f, 1.f);
        PUSH(m, moves, ((Move){(uint32_t)v, add(mul(f.side, x * (wider - 1.f)), mul(f.up, -z * .46f * much * edge - rr * .55f * much * edge * edge))}));
    }
    // Its throat goes with its skin: one shape of both.
    const char *name = serpent_called(m, r, "hood"); Morph *had = NULL;
    for (size_t i = 0; i < out->n; i++) if (!strcmp(out->p[i].name, name)) had = &out->p[i];
    if (had) for (size_t i = 0; i < moves.n; i++) PUSH(m, had->moves, moves.p[i]);
    else if (moves.n) PUSH(m, *out, ((Morph){name, moves}));
    mem_close(&own);
}
