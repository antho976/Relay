// Creases in clothes that are cut to the body, and lines of a recipe laid on what is worn: src/rig/crease.rs, and `laid` of panel.rs, in C.
// The body is bent every way a body bends; what its skin stretches and draws in is the cloth to spare at each place. The sheet is made fine,
// given that much more length, and let buckle.
#include "dress/in.h"
#include "dress/wear.h"
#include "tex/noise.h"

#define GIVE 0.55f                                           // how much of the way to a deep pose clothes are cut to give
#define TO_SPARE 0.16f                                       // the most cloth there is to spare, as a share of its length
#define PIF 3.14159265358979323846264338327950288f
enum { ROUNDS = 220 };

// ---- lines
#define LAYERS 0.022f                                        // clothes over each other nearer than this are met one after the other
#define THICK 0.055f                                         // the first thing worn is looked for so far out
#define LEAP 0.0305f                                         // star_lines::LEAP

/// The outermost of what is worn over a place of the body, on the way out: how far; 0 for nothing.
static float over_of(const Bvh *tree, V3 p, V3 d) {
    float from = -0.004f, far = 0.f;
    for (bool has = false;;) {
        Hit h;
        if (!bvh_ray(tree, add(p, mul(d, from)), d, has ? LAYERS - (from - far) : THICK, &h)) return far;
        Tri3 t = AT(tree->tris, h.tri);
        from += h.t + 2e-5f;
        if (dot(side_out(&t), d) > 0.f) { far = from; has = true; }
    }
}
/// From inside a body out: the last of the layers there.
static bool meet(const Bvh *tree, float most_, V3 o, V3 d, V3 *out) {
    Hit h;
    if (!bvh_ray(tree, o, d, most_, &h) && !bvh_ray(tree, add(o, v3(3e-4f, 2e-4f, 3e-4f)), d, most_, &h)) return false;
    V3 p = add(o, mul(d, h.t));
    *out = add(p, mul(d, over_of(tree, p, d)));
    return true;
}
typedef struct { V3 p, d; bool stays; } LinePoint;
LIST(LinePoint, LinePoints);
const char *crease_laid(Mem *m, RReal6Bools line, const Bvh *tree, size_t which, bool outline, LaidSegs *out) {
    Box3 box = bvh_box(tree);
    float most_ = len(sub(box.hi, box.lo));
    LinePoints pts = {0};
    for (size_t w = 0; w + 1 < line.n; w++) {
        V3 at[2], way[2], hit[2];
        bool all = true;
        for (size_t e = 0; e < 2; e++) {
            const double *v = AT(line, w + e).a.c;
            at[e] = v3((float)v[0], (float)v[1], (float)v[2]);
            way[e] = unit(v3((float)v[3], (float)v[4], (float)v[5]));
            all = all && meet(tree, most_, at[e], way[e], &hit[e]);
        }
        if (!all) continue;
        bool leap = len(sub(at[1], at[0])) > LEAP && dot(way[0], way[1]) < 0.995f;
        size_t n = place((double)withinf(ceilf(len(sub(hit[1], hit[0])) / 0.003f), 1.f, 200.f));
        for (size_t i = 0; i < n; i++) {
            float t = (float)i / (float)n;
            V3 d = unit(lerp(way[0], way[1], t)), p;
            // From one bone to another it goes straight, as near as the skin lets it.
            V3 from = leap ? sub(lerp(hit[0], hit[1], t), mul(d, 0.03f)) : lerp(at[0], at[1], t);
            if (meet(tree, most_, from, d, &p)) PUSH(m, pts, (LinePoint){p, d, i == 0 && AT(line, w).b});
        }
        if (AT(line, w + 1).b || w + 2 == line.n) PUSH(m, pts, (LinePoint){hit[1], way[1], AT(line, w + 1).b});
    }
    if (pts.n < 4) return "its outline finds nothing to lie on: its places should be on the body, and the degrees after @ the way out to the skin";
    double apart = -0.;
    for (int k = 0; k < 6; k++) { double e = AT(line, 0).a.c[k] - AT(line, line.n - 1).a.c[k]; apart += e * e; }
    // The way out counts as well: places round one bone all start from the same spot on it.
    bool ring = apart < 1e-8 || (outline && len(sub(pts.p[0].p, pts.p[pts.n - 1].p)) < 0.012f);
    if (ring && pts.n > 8) pts.n--;
    size_t n = pts.n;
    // The creases under it are not its own.
    for (int r = 0; r < 14; r++) {
        LinePoints was = SAME_OF(m, pts);
        for (size_t i = 0; i < n; i++) {
            if (was.p[i].stays || (!ring && (i == 0 || i == n - 1))) continue;
            pts.p[i].p = add(mul(was.p[i].p, 0.5f), mul(add(was.p[(i + n - 1) % n].p, was.p[(i + 1) % n].p), 0.25f));
        }
    }
    for (size_t i = 0; i < (ring ? n : n - 1); i++) {
        const LinePoint *p = &pts.p[i], *q = &pts.p[(i + 1) % n];
        // A leap is from one limb to another.
        float long_ = len(sub(q->p, p->p));
        if (long_ > 1e-6f && long_ < 0.05f) PUSH(m, *out, (LaidSeg){p->p, q->p, unit(add(p->d, q->d)), which});
    }
    return NULL;
}

// ---- what there is to spare
/// A share of its length, each way, as xx yy zz xy xz yz.
typedef struct { float c[6]; } Spare;
LIST(Spare, Spares);
static float along(const Spare *a, V3 v) {
    const float *s = a->c, *e = v.c;
    return s[0] * e[0] * e[0] + s[1] * e[1] * e[1] + s[2] * e[2] * e[2] + 2.f * (s[3] * e[0] * e[1] + s[4] * e[0] * e[2] + s[5] * e[1] * e[2]);
}
static void onto(Spare *s, V3 v, float k) {
    const float *e = v.c, o[6] = {e[0] * e[0], e[1] * e[1], e[2] * e[2], e[0] * e[1], e[0] * e[2], e[1] * e[2]};
    for (int i = 0; i < 6; i++) s->c[i] += o[i] * k;
}

/// Who is next to whom, all in one list.
typedef struct { Ids from, to; } Beside;
static Beside beside_of(Mem *m, size_t n, Tris tris, unsigned threads) {
    Keyeds all = {0}, spare = {0};
    SIZED(m, all, tris.n * 6);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = tris.p[t].v[k], b = tris.p[t].v[(k + 1) % 3];
        all.p[t * 6 + (size_t)k * 2] = (Keyed){way_key(a, b), 0};
        all.p[t * 6 + (size_t)k * 2 + 1] = (Keyed){way_key(b, a), 0};
    }
    sort_keyed(m, &all, &spare, threads);
    Beside o = {0};
    ZEROES(m, o.from, n + 1);
    for (size_t i = 0; i < all.n; i++) {
        if (i && all.p[i].key == all.p[i - 1].key) continue;
        AT(o.from, (all.p[i].key >> 32) + 1)++;
        PUSH(m, o.to, (uint32_t)all.p[i].key);
    }
    for (size_t i = 0; i < n; i++) o.from.p[i + 1] += o.from.p[i];
    return o;
}
typedef struct { const uint32_t *p; size_t n; } Few;
static inline Few few_of(const Beside *b, size_t i) { uint32_t a = AT(b->from, i), e = AT(b->from, i + 1); return (Few){b->to.p + a, e - a}; }

typedef struct { V3 a, b; const float *k; } Limb;
typedef struct { Spare s; float much; } SpareMuch;
LIST(SpareMuch, SpareMuches);
typedef struct { const WearSheet *sheet; V3s still, bent; SpareMuches all; Spares at, to; Beside near; Limb limbs[8]; size_t many; float folds; } Sparing;
static void on_skin(const WearSheet *s, V3s p, V3s to) { for (size_t i = 0; i < to.n; i++) { WearOf o = AT(s->of, i); to.p[i] = lerp(AT(p, o.a), AT(p, o.b), o.x); } }
static void drawn_some(void *of, size_t from, size_t to) {
    Sparing *w = of;
    for (size_t i = from; i < to; i++) {
        Tri t = AT(w->sheet->tris, i);
        Tri3 is = tri_at(w->still, t), now = tri_at(w->bent, t);
        V3 d1 = sub(is.p[1], is.p[0]), d2_ = sub(is.p[2], is.p[0]), n = cross(d1, d2_);
        if (dot(n, n) < 1e-16f) continue;
        V3 e1 = unit(d1), e2 = cross(unit(n), e1);
        float x1 = dot(d1, e1), x2 = dot(d2_, e1), y2 = dot(d2_, e2);
        // The two ways of the rest plane, where they went.
        V3 g1 = mul(sub(now.p[1], now.p[0]), 1.f / x1), g2 = mul(sub(sub(now.p[2], now.p[0]), mul(g1, x2)), 1.f / y2);
        float a = dot(g1, g1), b = dot(g1, g2), c = dot(g2, g2), h = (a - c) / 2.f;
        float mid = (a + c) / 2.f, d = sqrtf(h * h + b * b), turn = 0.5f * atan2f(2.f * b, a - c);
        Spare s = {{0}};
        for (int k = 0; k < 2; k++) {
            float l = k ? mid - d : mid + d, r = k ? turn + PIF / 2.f : turn, by = sqrtf(mostf(l, 1e-4f)) - 1.f;
            // Drawn out, it needs the length; drawn in, it has kept the crease.
            onto(&s, add(mul(e1, cosf(r)), mul(e2, sinf(r))), leastf(by > 0.f ? by * 0.55f : by * -0.65f, 0.2f));
        }
        float much = s.c[0] + s.c[1] + s.c[2];
        SpareMuch *o = &AT(w->all, i);
        for (int k = 0; k < 6; k++) o->s.c[k] += s.c[k] * much;
        o->much += much;
    }
}
static void shared_some(void *of, size_t from, size_t to) {
    Sparing *w = of;
    for (size_t i = from; i < to; i++) {
        Few n = few_of(&w->near, i);
        for (int k = 0; k < 6; k++) {
            float s = -0.f;
            for (size_t j = 0; j < n.n; j++) s += AT(w->at, n.p[j]).c[k];
            AT(w->to, i).c[k] = 0.4f * w->at.p[i].c[k] + 0.6f * s / (float)(n.n ? n.n : 1);
        }
    }
}
static void sleeves_some(void *of, size_t from, size_t to) {
    Sparing *w = of;
    for (size_t i = from; i < to; i++) {
        Spare *s = &AT(w->at, i);
        V3 p = AT(w->sheet->at, i);
        const Limb *is = NULL;
        float d = 0.f, t = 0.f;
        for (size_t l = 0; l < w->many; l++) {
            const Limb *b = &w->limbs[l];
            V3 way = sub(b->b, b->a);
            float u = dot(sub(p, b->a), way) / mostf(dot(way, way), 1e-9f), e = len(sub(p, lerp(b->a, b->b, withinf(u, 0.f, 1.f)))) / len(way);
            if (!is || rank(e) < rank(d)) { is = b; d = e; t = u; }
        }
        if (is && d < 0.42f && t >= -0.05f && t < 1.15f) {
            V3 way = unit(sub(is->b, is->a));
            float x = withinf((t - 0.45f) / 0.5f, 0.f, 1.f);
            // Nothing hangs quite straight: here it goes a little round the limb one way, there the other.
            V3 aside = cross(way, unit(sub(p, lerp(is->a, is->b, t))));
            float lean = 0.75f * noise_smooth(v3(p.c[0] / 0.11f + 5.7f, p.c[1] / 0.11f + 5.7f, p.c[2] / 0.11f + 5.7f), 23, (Wrap){{0, 0, 0}});
            way = unit(add(way, mul(aside, lean)));
            onto(s, way, (is->k[0] + (is->k[1] - is->k[0]) * x * x * (3.f - 2.f * x)) * (1.f - raised_to(d / 0.42f, 4)));
        }
        for (int k = 0; k < 6; k++) s->c[k] *= w->folds;
        float much = s->c[0] + s->c[1] + s->c[2];
        if (much > TO_SPARE) for (int k = 0; k < 6; k++) s->c[k] *= TO_SPARE / much;
    }
}
static float trunk_part(const Hang *h, Flags trunk) { float s = -0.f; for (int k = 0; k < HANGS; k++) if (AT(trunk, h->c[k].bone)) s += h->c[k].by; return s; }
/// What the skin does at each point of a sheet as the body bends.
static Spares spare_of(Mem *m, const WearSheet *sheet, const Figure *f, const Mesh *mesh, Hangs skin, float folds, unsigned threads) {
    Figure body = {.name = "", .joints = f->joints, .mesh = *mesh, .skin = skin};
    Pose rest = rig_rest(m, &body);
    Sparing w = {.sheet = sheet, .folds = folds};
    size_t n = sheet->pos.n, faces = sheet->tris.n;
    SIZED(m, w.still, n);
    SIZED(m, w.bent, n);
    on_skin(sheet, mesh->at, w.still);
    // By triangle: how it is drawn out and in, in each pose; the pose that does most to it counts most.
    ZEROES(m, w.all, faces);
    Poses poses = rig_poses(m, &body, false);
    for (size_t p = 0; p < poses.n; p++) {
        Pose half = SAME_OF(m, rest);
        for (size_t j = 0; j < half.n; j++) {
            const Trs *b = &AT(poses.p[p], j);
            half.p[j].t = lerp(rest.p[j].t, b->t, GIVE);
            half.p[j].r = quat_slerp(rest.p[j].r, b->r, GIVE);
        }
        on_skin(sheet, rig_posed(m, &body, half, (Floats){0}, threads), w.bent);
        share(faces, 1024, threads, drawn_some, &w);
    }
    Floats area = {0};
    ZEROES(m, w.at, n);
    ZEROES(m, area, n);
    for (size_t t = 0; t < faces; t++) {
        const SpareMuch *a = &w.all.p[t];
        Tri v = sheet->tris.p[t];
        Tri3 is = tri_at(w.still, v);
        float by = len(side_out(&is));
        for (int k = 0; k < 3; k++) {
            if (!(a->much < 1e-6f)) for (int i = 0; i < 6; i++) AT(w.at, v.v[k]).c[i] += a->s.c[i] / a->much * by;
            AT(area, v.v[k]) += by;
        }
    }
    // A trunk's cloth hangs from the shoulders or is drawn in at the waist: it slides over a belly where a sleeve gathers.
    Flags trunk = {0};
    SIZED(m, trunk, f->joints.n);
    for (size_t j = 0; j < trunk.n; j++) { const char *s = f->joints.p[j].name; trunk.p[j] = !strncmp(s, "pelvis", 6) || !strncmp(s, "spine", 5); }
    for (size_t i = 0; i < n; i++) {
        WearOf o = AT(sheet->of, i);
        float k = 1.f - 0.6f * withinf(trunk_part(&AT(skin, o.a), trunk) * (1.f - o.x) + trunk_part(&AT(skin, o.b), trunk) * o.x, 0.f, 1.f);
        for (int c = 0; c < 6; c++) { float *s = &w.at.p[i].c[c]; *s = *s / mostf(area.p[i], 1e-12f); *s *= k; }
    }
    // A skin on four bones bends in sudden places; cloth shares it out.
    w.near = beside_of(m, n, sheet->tris, threads);
    SIZED(m, w.to, n);
    for (int r = 0; r < 4; r++) { share(n, 2048, threads, shared_some, &w); Spares x = w.at; w.at = w.to; w.to = x; }
    // Sleeves and legs are cut long, and gather above where they end.
    Pose g = {0};
    rig_globals(m, &f->joints, rest, &g);
    Words names = moved_plains(m, f);
    static const char *const ENDS[4][2] = {{"upperarm", "lowerarm"}, {"lowerarm", "hand"}, {"thigh", "calf"}, {"calf", "foot"}};
    static const float MUCH[4][2] = {{0.026f, 0.04f}, {0.03f, 0.075f}, {0.006f, 0.02f}, {0.012f, 0.06f}};
    for (int s = 0; s < 2; s++) for (int l = 0; l < 4; l++) {
        size_t a = moved_find(names, rig_words(m, "%s%s", ENDS[l][0], s ? "_r" : "_l")), b = moved_find(names, rig_words(m, "%s%s", ENDS[l][1], s ? "_r" : "_l"));
        if (a != NO_BONE && b != NO_BONE) SPOT(w.limbs, w.many++) = (Limb){AT(g, a).t, AT(g, b).t, MUCH[l]};
    }
    share(n, 1024, threads, sleeves_some, &w);
    return w.at;
}

// ---- the sheet on its way: flat on the body (`base`), and where it has gone (`pos`)
typedef struct { V3s base, pos, at, up; Spares spare; Tris tris; } Level;
typedef struct { uint32_t a, b, over[2], n; } MidEdge;
LIST(MidEdge, MidEdges);
typedef struct { V3s v, to; size_t n; const Beside *near; Flags hem; MidEdges ends; } Rounding;
static void rounded_some(void *of, size_t from, size_t to) {
    const Rounding *w = of;
    for (size_t i = from; i < to; i++) {
        V3 o;
        if (i < w->n) {
            Few r = few_of(w->near, i);
            o = AT(w->v, i);
            if (!AT(w->hem, i) && r.n >= 3) {
                float b = r.n == 3 ? 3.f / 16.f : 3.f / (8.f * (float)r.n);
                o = mul(o, 1.f - b * (float)r.n);
                for (size_t k = 0; k < r.n; k++) o = add(o, mul(AT(w->v, r.p[k]), b));
            }
        } else {
            const MidEdge *e = &AT(w->ends, i - w->n);
            V3 a = AT(w->v, e->a), b = AT(w->v, e->b);
            o = e->n == 2 ? add(mul(add(a, b), 0.375f), mul(add(AT(w->v, e->over[0]), AT(w->v, e->over[1])), 0.125f)) : lerp(a, b, 0.5f);
        }
        AT(w->to, i) = o;
    }
}
static V3s rounded(Mem *m, Rounding *w, V3s v, unsigned threads) {
    w->v = v;
    w->to = (V3s){0};
    SIZED(m, w->to, w->n + w->ends.n);
    share(w->to.n, 2048, threads, rounded_some, w);
    return w->to;
}
static V3s halves(Mem *m, V3s v, MidEdges ends) {
    V3s o = {0};
    SIZED(m, o, v.n + ends.n);
    for (size_t i = 0; i < v.n; i++) o.p[i] = v.p[i];
    for (size_t i = 0; i < ends.n; i++) o.p[v.n + i] = lerp(AT(v, ends.p[i].a), AT(v, ends.p[i].b), 0.5f);
    return o;
}
static V3s gone_of(Mem *m, const Level *l) { V3s o = {0}; SIZED(m, o, l->pos.n); for (size_t i = 0; i < o.n; i++) o.p[i] = sub(l->pos.p[i], AT(l->base, i)); return o; }
/// Every triangle cut in four, the base rounded as it is (Loop's rule; hems stay where they are).
static Level finer(Mem *m, const Level *l, unsigned threads) {
    size_t n = l->base.n;
    Book mid = book_of(m, l->tris.n * 2);
    Rounding w = {.n = n};
    Level o = {0};
    SIZED(m, o.tris, l->tris.n * 4);
    for (size_t t = 0; t < l->tris.n; t++) {
        const uint32_t *v = l->tris.p[t].v;
        uint32_t c[3];
        for (int k = 0; k < 3; k++) {
            uint32_t a = v[k], b = v[(k + 1) % 3], *is = book_at(&mid, side_key(a, b));
            if (*is == UINT32_MAX) { *is = (uint32_t)w.ends.n; PUSH(m, w.ends, (MidEdge){low_of(a, b), high_of(a, b), {0, 0}, 0}); }
            MidEdge *e = &AT(w.ends, *is);
            if (e->n < 2) e->over[e->n] = v[(k + 2) % 3];
            e->n++;
            c[k] = (uint32_t)n + *is;
        }
        Tri *to = o.tris.p + t * 4;
        to[0] = (Tri){{v[0], c[0], c[2]}}; to[1] = (Tri){{c[0], v[1], c[1]}}; to[2] = (Tri){{c[2], c[1], v[2]}}; to[3] = (Tri){{c[0], c[1], c[2]}};
    }
    ZEROES(m, w.hem, n);
    for (size_t i = 0; i < w.ends.n; i++) if (w.ends.p[i].n != 2) AT(w.hem, w.ends.p[i].a) = AT(w.hem, w.ends.p[i].b) = 1;
    Beside near = beside_of(m, n, l->tris, threads);
    w.near = &near;
    V3s gone = rounded(m, &w, gone_of(m, l), threads);
    o.base = rounded(m, &w, l->base, threads);
    SIZED(m, o.pos, o.base.n);
    for (size_t i = 0; i < o.pos.n; i++) o.pos.p[i] = add(o.base.p[i], gone.p[i]);
    o.at = halves(m, l->at, w.ends);
    o.up = halves(m, l->up, w.ends);
    for (size_t i = 0; i < o.up.n; i++) o.up.p[i] = unit(o.up.p[i]);
    SIZED(m, o.spare, l->spare.n + w.ends.n);
    copy(o.spare.p, l->spare.p, l->spare.n * sizeof(Spare));
    for (size_t i = 0; i < w.ends.n; i++) for (int k = 0; k < 6; k++) o.spare.p[l->spare.n + i].c[k] = (AT(l->spare, w.ends.p[i].a).c[k] + AT(l->spare, w.ends.p[i].b).c[k]) / 2.f;
    return o;
}

/// A piece of a line a sheet is pulled along, and how much of the pull is left there.
typedef struct { V3 a, b; float much; } Pull;
LIST(Pull, Pulls);
typedef struct { Level *l; Pulls pulls; const Bvh *tree; float wide; } Pulling;
static void pulled_some(void *of, size_t from, size_t to) {
    const Pulling *w = of;
    float far = w->wide * 1.5f;
    for (size_t i = from; i < to; i++) {
        V3 b = AT(w->l->base, i), u = AT(w->l->up, i), *p = &AT(w->l->pos, i);
        Near hit;
        if (!bvh_nearest(w->tree, b, far, &hit)) continue;
        const Pull *k = &AT(w->pulls, hit.tri);
        V3 way = sub(k->b, k->a), near = add(k->a, mul(way, withinf(dot(sub(b, k->a), way) / mostf(dot(way, way), 1e-12f), 0.f, 1.f)));
        float d = len(sub(b, near)) / far, x = mostf(1.f - d * d, 0.f), fall = x * x * k->much;
        onto(&AT(w->l->spare, i), unit(cross(u, way)), 0.22f * fall);
        *p = add(*p, mul(u, w->wide * 0.12f * fall * cosf(d * 1.5f / 0.6f * PIF)));
    }
}

/// Lets the sheet go where its length takes it.
typedef struct { const Level *l; Beside near; Floats rest, hem; V2s stiff; V3s x, y, bent, next; float step, wide, by, low, high, push; const Bvh *seams; } Buckling;
static void sewn_some(void *of, size_t from, size_t to) {
    Buckling *w = of;
    for (size_t i = from; i < to; i++) { Near hit; if (bvh_nearest(w->seams, w->l->base.p[i], 0.02f, &hit)) w->hem.p[i] = leastf(w->hem.p[i], hit.d + 0.002f); }
}
static void stiff_some(void *of, size_t from, size_t to) {
    Buckling *w = of;
    for (size_t i = from; i < to; i++) {
        V3 p = w->l->base.p[i], q, r;
        for (int k = 0; k < 3; k++) { q.c[k] = p.c[k] / (w->wide * 3.2f) + 7.3f; r.c[k] = p.c[k] / (w->wide * 0.6f) + 3.1f; }
        // No two creases are as broad.
        float own = w->wide * (1.08f + 0.55f * noise_smooth(q, 11, (Wrap){{0, 0, 0}}));
        float hk = leastf(w->step * (float)TAU / mostf(own, w->step * 2.4f), 2.7f), lie = 0.0105f * hk * hk, bend = lie * 16.f / raised_to(hk, 4), h = w->hem.p[i], e = 1.f - h / 0.012f;
        w->stiff.p[i] = (V2){{bend, lie + (h < 0.012f ? 2.f * (e * e) : 0.f)}};
        // It starts a hair off flat, in no order.
        w->x.p[i] = add(w->l->pos.p[i], mul(w->l->up.p[i], 0.06f * w->step * noise_smooth(r, 5, (Wrap){{0, 0, 0}})));
    }
}
static void bent_some(void *of, size_t from, size_t to) {
    Buckling *w = of;
    for (size_t i = from; i < to; i++) {
        Few r = few_of(&w->near, i);
        V3 s = v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < r.n; k++) s = add(s, sub(AT(w->y, r.p[k]), w->l->base.p[r.p[k]]));
        w->bent.p[i] = sub(mul(s, 1.f / (float)(r.n ? r.n : 1)), sub(w->y.p[i], w->l->base.p[i]));
    }
}
static void next_some(void *of, size_t first, size_t end) {
    Buckling *w = of;
    for (size_t i = first; i < end; i++) {
        size_t from = w->near.from.p[i], to = w->near.from.p[i + 1];
        V3 p = w->y.p[i], gone = sub(p, w->l->base.p[i]), u = w->l->up.p[i], b = v3(0.f, 0.f, 0.f);
        // Toward the skin as it is, and more along it: cloth does not slide far on what it lies on.
        float off = dot(gone, u);
        V3 g = add(mul(gone, w->stiff.p[i].c[1] + 0.05f), mul(u, -0.05f * off));
        for (size_t k = from; k < to; k++) {
            uint32_t j = w->near.to.p[k];
            V3 d = sub(p, w->y.p[j]);
            float long_ = mostf(len(d), 1e-7f);
            g = add(g, mul(d, (long_ - w->rest.p[k]) / long_));
            b = add(b, w->bent.p[j]);
        }
        b = sub(mul(b, 1.f / (float)(to > from ? to - from : 1)), w->bent.p[i]);
        g = add(g, mul(b, w->stiff.p[i].c[0]));
        V3 q = sub(p, mul(g, w->by));
        // Never into the body, nor so far off that it would fold over.
        off = dot(sub(q, w->l->base.p[i]), u);
        if (off < w->low) q = add(q, mul(u, w->low - off)); else if (off > w->high) q = add(q, mul(u, w->high - off));
        w->next.p[i] = q;
    }
}
static void pushed_some(void *of, size_t from, size_t to) {
    Buckling *w = of;
    for (size_t i = from; i < to; i++) w->y.p[i] = add(w->next.p[i], mul(sub(w->next.p[i], w->x.p[i]), w->push));
}
static void buckle(Mem *m, Level *l, float out, const Bvh *seams, float wide_, float part, unsigned threads) {
    size_t n = l->base.n;
    Buckling w = {.l = l, .near = beside_of(m, n, l->tris, threads), .wide = wide_, .low = -0.62f * out, .high = 0.42f * wide_ + out, .seams = seams};
    float s = 0.f;
    size_t k = 0;
    for (size_t i = 0; i < n; i += n / 4000 ? n / 4000 : 1) { Few r = few_of(&w.near, i); for (size_t j = 0; j < r.n; j++, k++) s += len(sub(l->base.p[i], AT(l->base, r.p[j]))); }
    w.step = 0.f + s / (float)(k ? k : 1);
    // How long each piece between two points would be, laid flat.
    SIZED(m, w.rest, w.near.to.n);
    for (size_t i = 0; i < n; i++) for (size_t e = w.near.from.p[i]; e < w.near.from.p[i + 1]; e++) {
        size_t j = w.near.to.p[e];
        V3 d = sub(AT(l->base, j), l->base.p[i]);
        float long_ = mostf(len(d), 1e-7f);
        d = mul(d, 1.f / long_);
        w.rest.p[e] = long_ * (1.f + mostf((along(&AT(l->spare, i), d) + along(&AT(l->spare, j), d)) / 2.f * part, 0.f));
    }
    // How far each point is from a hem: there it is sewn.
    SIZED(m, w.hem, n);
    FILL(w.hem, FLT_MAX);
    Ids at = dress_rim(m, l->tris);
    for (size_t i = 0; i < at.n; i++) AT(w.hem, at.p[i]) = 0.f;
    for (float far = 0.f; far < 0.02f && at.n;) {
        far += w.step;
        Ids next = {0};
        for (size_t i = 0; i < at.n; i++) { Few r = few_of(&w.near, at.p[i]); for (size_t j = 0; j < r.n; j++) if (AT(w.hem, r.p[j]) == FLT_MAX) { w.hem.p[r.p[j]] = far; PUSH(m, next, r.p[j]); } }
        at = next;
    }
    if (seams) share(n, 512, threads, sewn_some, &w);
    // Stiffness against bending and against leaving the skin, so that what buckles first is `wide`.
    SIZED(m, w.stiff, n); SIZED(m, w.x, n); SIZED(m, w.bent, n); SIZED(m, w.next, n);
    share(n, 1024, threads, stiff_some, &w);
    float most_ = 0.f;
    for (size_t i = 0; i < n; i++) most_ = mostf(most_, 12.f + 4.f * w.stiff.p[i].c[0] + w.stiff.p[i].c[1]);
    w.by = 1.f / most_;
    w.y = SAME_OF(m, w.x);
    for (int r = 0; r < ROUNDS; r++) {
        share(n, 1024, threads, bent_some, &w);
        share(n, 1024, threads, next_some, &w);
        w.push = r < 10 ? 0.5f : 0.92f;
        share(n, 4096, threads, pushed_some, &w);
        V3s x = w.x; w.x = w.next; w.next = x;
    }
    l->pos = w.x;
}

static float long_of(const Level *l) {
    size_t n = l->tris.n, by = n / 3000 ? n / 3000 : 1;
    float s = -0.f;
    for (size_t t = 0; t < n; t += by) s += len(sub(AT(l->base, l->tris.p[t].v[1]), AT(l->base, l->tris.p[t].v[0])));
    return s / (float)((n + by - 1) / by);
}
static Bvh segs_tree(Mem *m, LaidSegs s, unsigned threads) { Tri3s t = {0}; SIZED(m, t, s.n); for (size_t i = 0; i < s.n; i++) t.p[i] = (Tri3){{s.p[i].a, s.p[i].b, s.p[i].b}}; return bvh_new(m, t, threads); }
static WearSheet sheet_of(const Level *l) { return (WearSheet){.pos = l->pos, .at = l->at, .up = l->up, .tris = l->tris}; }

Creased crease_of(Mem *m, const WearSheet *sheet, const Figure *f, const Mesh *mesh, Hangs skin, const CreaseAsk *ask, unsigned threads) {
    Creased o = {0};
    if (!sheet->tris.n) { o.light = o.fine = *sheet; o.light.of = o.fine.of = (WearOfs){0}; return o; }
    Bvh own = tree_of(m, sheet->pos, sheet->tris, threads);
    Pulls pulls = {0};
    LaidSegs lines = {0}, seams = {0};
    for (size_t k = 0; k < ask->pulls.n; k++) {
        LaidSegs segs = {0};
        if (crease_laid(m, ask->pulls.p[k], &own, 0, false, &segs) || !segs.n) PUSH(m, o.beside, k);
        float all = -0.f, gone = 0.f, turn = 0.f, most_ = 0.f;
        for (size_t i = 0; i < segs.n; i++) all += len(sub(segs.p[i].b, segs.p[i].a));
        for (size_t i = 0; i < segs.n; i++) {
            const LaidSeg *s = &segs.p[i];
            float long_ = len(sub(s->b, s->a)), t = (gone + long_ / 2.f) / mostf(all, 1e-9f), e = mostf(t - 0.3f, 0.f) / 0.7f;
            gone += long_;
            // What is pulled runs straight: where its line turns in the cloth the crease is lost, or lines led round a breast lie on it as rings.
            if (i) {
                V3 a = sub(segs.p[i - 1].b, segs.p[i - 1].a), b = sub(s->b, s->a);
                turn += atan2f(dot(cross(a, b), s->n), dot(a, b));
                most_ = mostf(most_, fabsf(turn));
            }
            const float bent = mostf(1.f - most_ * most_, 0.f);
            // Tightest near where it is held, and lost in the cloth at its end.
            PUSH(m, pulls, (Pull){s->a, s->b, leastf(t / 0.2f, 1.f) * (1.f - e * e) * bent * bent});
            PUSH(m, lines, *s);
        }
    }
    // One that is not on this garment is of another.
    for (size_t k = 0; k < ask->seams.n; k++) (void)crease_laid(m, ask->seams.p[k], &own, 0, false, &seams);
    Bvh pull = segs_tree(m, lines, threads), sewn = segs_tree(m, seams, threads);
    Level l = {.base = sheet->pos, .pos = SAME_OF(m, sheet->pos), .at = sheet->at, .up = sheet->up, .spare = spare_of(m, sheet, f, mesh, skin, ask->folds, threads), .tris = sheet->tris}, light = {0};
    // Fine enough that a crease is five points broad, and no finer than a machine holds.
    bool has_light = false;
    uint32_t cut = 0;
    for (;;) {
        if (cut == ask->fine) { light = l; light.pos = SAME_OF(m, l.pos); has_light = true; }
        float step = long_of(&l);
        bool last = step * 4.6f <= ask->wide || l.tris.n * 4 > 1600000;
        if (last && cut >= ask->fine) break;
        l = finer(m, &l, threads);
        cut++;
        step = long_of(&l);
        last = step * 4.6f <= ask->wide || l.tris.n * 4 > 1600000;
        // Broad creases first, from part of what there is to spare; then those it is made for.
        if (step * 3.2f <= ask->wide * 2.2f) {
            Spares was = l.spare;
            if (lines.n) { l.spare = SAME_OF(m, was); Pulling w = {&l, pulls, &pull, ask->wide * 1.2f}; share(l.pos.n, 1024, threads, pulled_some, &w); }
            buckle(m, &l, ask->out, seams.n ? &sewn : NULL, mostf(ask->wide, step * 3.2f) * (last ? 1.f : 1.6f), last ? 1.f : 0.6f, threads);
            l.spare = was;
        }
        if (last && cut >= ask->fine) break;
    }
    // The light sheet is the fine one where its points are, evened to what it can show.
    if (!has_light) { light = l; light.pos = SAME_OF(m, l.pos); }
    Beside near = beside_of(m, l.pos.n, l.tris, threads);
    V3s gone = gone_of(m, &l), to = {0};
    SIZED(m, to, gone.n);
    for (uint32_t r = 0; r < 3 * (cut > ask->fine ? cut - ask->fine : 0); r++) {
        for (size_t i = 0; i < gone.n; i++) {
            Few b = few_of(&near, i);
            V3 s = v3(0.f, 0.f, 0.f);
            for (size_t k = 0; k < b.n; k++) s = add(s, AT(gone, b.p[k]));
            to.p[i] = lerp(gone.p[i], mul(s, 1.f / (float)(b.n ? b.n : 1)), 0.5f);
        }
        V3s x = gone; gone = to; to = x;
    }
    for (size_t i = 0; i < light.pos.n; i++) light.pos.p[i] = add(AT(l.base, i), gone.p[i]);
    o.light = sheet_of(&light);
    o.fine = sheet_of(&l);
    return o;
}
