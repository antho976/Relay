// What a garment or a plate covers for good, faces nobody will see again, and weights for what lies under plates: src/rig/cover.rs in C, and
// `free` of make.rs.
#include "over/in.h"

#define DEEP 0.05f                                           // how far off a point what is straight over it may be
#define RIM 0.03f
#define OUT 0.08f                                            // how far out of a garment what is worn under it is looked for
#define BESIDE 0.012f
#define IN 0.5f                                              // from so far in from its outer side, past its own thickness: this share of what may have come out
#define SEEN 1.8f                                            // under the edge of a plate that stands off the body one sees in further: this many times as far
enum { WAYS = 26, PEEK = 3 };                                // of 26 ways out of it so many may be free: down a wide sleeve, up a coat's skirt

uint32_t over_free(const Bvh *cloth, V3 p, V3 out, float k) {
    V3 side = unit(cross(out, fabsf(out.c[0]) < 0.7f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f))), up = cross(out, side), from = add(p, mul(out, 0.001f * k));
    uint32_t o = 0;
    for (uint32_t i = 0; i < WAYS; i++) {
        // Evenly over the half it faces, less its lowest sixth: what grazes the skin meets the skin.
        float z = 1.f - ((float)i + 0.5f) / (float)WAYS * 0.84f, a = (float)i * 2.399963f, r = sqrtf(1.f - z * z);
        V3 d = add(mul(out, z), add(mul(side, r * cosf(a)), mul(up, r * sinf(a))));
        if (!bvh_meets(cloth, from, d, 0.6f * k)) o |= 1u << i;
    }
    return o;
}

static Ids faces_round(Mem *m, const Mesh *mesh, Ids *from) {
    size_t n = mesh->at.n;
    ZEROES(m, *from, n + 1);
    for (size_t c = 0; c < mesh->corners.n; c++) AT(*from, mesh->corners.p[c] + 1)++;
    for (size_t v = 0; v < n; v++) from->p[v + 1] += from->p[v];
    Ids next = SAME_OF(m, *from), o = {0};
    SIZED(m, o, from->p[n]);
    for (size_t t = 0; t < faces_of(mesh); t++) for (uint32_t c = AT(mesh->from, t); c < AT(mesh->from, t + 1); c++) AT(o, AT(next, AT(mesh->corners, c))++) = (uint32_t)t;
    return o;
}
OverFaced over_faced(Mem *m, const Mesh *mesh) {
    OverFaced o = {.m = mesh, .normal = rig_smooth_normals(m, mesh), .tris = dress_tris(m, mesh)};
    o.faces = faces_round(m, mesh, &o.from);
    return o;
}
/// Whether each point of a face is marked.
static bool all_marked(const Mesh *m, size_t t, Flags is) {
    for (uint32_t c = AT(m->from, t); c < AT(m->from, t + 1); c++) if (!AT(is, AT(m->corners, c))) return false;
    return true;
}

typedef struct { const Mesh *m; V3s normal; const Bvh *outer, *rim; Flags asked, came; } Coming;
static void coming_some(void *of, size_t from, size_t to) {
    Coming *w = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(w->m->at, v);
        Near q, r;
        AT(w->came, v) = 0;
        if (!AT(w->asked, v) || !bvh_nearest(w->outer, p, OUT, &q)) continue;
        // What is further off and looks back at it is a sleeve beside a vest's side, held off from it, and came through nothing.
        V3 up = side_out(&AT(w->outer->tris, q.tri));
        w->came.p[v] = q.d > 0.0002f && dot(sub(p, q.at), up) > 0.f && (q.d < BESIDE || dot(AT(w->normal, v), up) > 0.f) && !bvh_nearest(w->rim, q.at, RIM, &r);
    }
}
Ids over_out(Mem *m, const Mesh *mesh, const Bvh *outer, V3s edges, Flags of, unsigned threads) {
    Bvh rim = spots_tree(m, edges, threads);
    Coming w = {.m = mesh, .normal = rig_smooth_normals(m, mesh), .outer = outer, .rim = &rim};
    ZEROES(m, w.asked, mesh->at.n);
    SIZED(m, w.came, mesh->at.n);
    size_t n = faces_of(mesh);
    for (size_t t = 0; t < n; t++) if (AT(of, t)) for (uint32_t c = AT(mesh->from, t); c < AT(mesh->from, t + 1); c++) AT(w.asked, AT(mesh->corners, c)) = 1;
    share(mesh->at.n, 512, threads, coming_some, &w);
    Ids o = {0};
    for (size_t t = 0; t < n; t++) {
        bool is = false;
        if (AT(of, t)) for (uint32_t c = mesh->from.p[t]; c < mesh->from.p[t + 1]; c++) is |= AT(w.came, mesh->corners.p[c]) != 0;
        if (is) PUSH(m, o, (uint32_t)t);
    }
    return o;
}

typedef struct { const OverFaced *on; const Bvh *cloth, *rim, *held; Floats came, side; V3 lo, hi, middle; float wide; Flags hit, more; } Covering;
static bool is_near(const Covering *w, V3 p) {
    bool in = true;
    for (int k = 0; k < 3; k++) in = in && p.c[k] > w->lo.c[k] - DEEP - 0.002f && p.c[k] < w->hi.c[k] + DEEP + 0.002f;
    return in || len(sub(p, w->middle)) < w->wide;
}
/// The way out at a point, by the faces round it that are under it; false where none is.
static bool way_out(const Covering *w, size_t v, V3 *out) {
    float s = 0.f;
    bool any = false;
    for (uint32_t c = AT(w->on->from, v); c < AT(w->on->from, v + 1); c++) {
        float x = AT(w->side, AT(w->on->faces, c));
        if (x == 0.f) continue;
        s = any ? mostf(s, x) : x;
        any = true;
    }
    if (any) *out = mul(AT(w->on->normal, v), s);
    return any;
}
/// How long the sides of the faces round a point are.
static float wide_at(const OverFaced *on, size_t v) {
    float s = -0.f;
    uint32_t from = AT(on->from, v), to = AT(on->from, v + 1);
    for (uint32_t c = from; c < to; c++) {
        uint32_t at = AT(on->m->from, AT(on->faces, c));
        V3 a = AT(on->m->at, AT(on->m->corners, at)), b = AT(on->m->at, AT(on->m->corners, at + 1)), e = AT(on->m->at, AT(on->m->corners, at + 2));
        s += (len(sub(a, b)) + len(sub(b, e)) + len(sub(e, a))) / 3.f;
    }
    return s / (float)(to > from ? to - from : 1);
}
static void covered_some(void *of, size_t from, size_t to) {
    Covering *w = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(w->on->m->at, v), out;
        AT(w->hit, v) = 0;
        if (!is_near(w, p) || !way_out(w, v, &out)) continue;
        uint32_t first = AT(w->on->from, v);
        float came = w->came.n && AT(w->on->from, v + 1) > first ? AT(w->came, AT(w->on->faces, first)) : 0.f;
        // What came out through its outer side by no more than `came` is asked from inside: it is under it as much as what lies round it. A skin
        // thinned to few faces cuts the corner of an armpit by half of one, and the cloth fell on it as it was before.
        Near q;
        if (came > 0.f && bvh_nearest(w->cloth, p, mostf(came, leastf(wide_at(w->on, v) * 0.5f, came * 2.5f)), &q)) {
            V3 up = unit(side_out(&AT(w->cloth->tris, q.tri)));
            if (dot(up, out) > 0.f && dot(sub(p, q.at), up) > 0.f) p = sub(q.at, mul(up, came * IN));
        }
        Hit h;
        if (bvh_nearest(w->rim, p, RIM, &q)) continue;
        bool straight = bvh_ray(w->cloth, sub(p, mul(out, 0.001f)), out, DEEP, &h) && !bvh_nearest(w->rim, p, h.t * SEEN, &q);
        // Down a collar that stands off the neck one sees the shoulder, with the shirt straight over it.
        w->hit.p[v] = __builtin_popcount(over_free(w->cloth, p, out, 1.f)) <= (straight ? PEEK : 1);
    }
}
static void between_some(void *of, size_t from, size_t to) {
    Covering *w = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(w->on->m->at, v), out;
        Near q;
        AT(w->more, v) = 0;
        if (AT(w->hit, v) || !is_near(w, p) || !way_out(w, v, &out) || bvh_nearest(w->rim, p, RIM, &q)) continue;
        uint32_t own = over_free(w->held, p, out, 1.f);
        w->more.p[v] = own != (1u << WAYS) - 1 && __builtin_popcount(own & over_free(w->cloth, p, out, 1.f)) < 2;
    }
}
Ids over_under(Mem *m, const OverFaced *on, const Bvh *cloth, V3s edges, Floats came, Floats side, unsigned threads) {
    Bvh rim = spots_tree(m, edges, threads);
    // From farther off than a tenth more than its own half width no cloth is all round a point: of the ways `closed` looks, 25 of 26 lie in no
    // cone narrower than 75 degrees to a side, and it is seen under 66.
    Box3 box = bvh_box(cloth);
    Covering w = {.on = on, .cloth = cloth, .rim = &rim, .came = came, .side = side, .lo = box.lo, .hi = box.hi, .middle = mul(add(box.lo, box.hi), 0.5f), .wide = len(sub(box.hi, box.lo)) * 0.55f + 0.002f};
    size_t n = on->m->at.n;
    SIZED(m, w.hit, n);
    SIZED(m, w.more, n);
    share(n, 512, threads, covered_some, &w);
    Ids hits = {0}, o = {0};
    for (size_t v = 0; v < n; v++) if (w.hit.p[v]) PUSH(m, hits, (uint32_t)v);
    if (!hits.n) return o;
    // Between an arm and the side of the chest, both in one shirt, some ways end on what is covered itself: those are no way out either.
    // Without this a scrap of an armpit stays in there by itself, with all round it gone.
    Tri3s own = {0};
    for (size_t t = 0; t < on->tris.n; t++) { Tri v = on->tris.p[t]; if (AT(w.hit, v.v[0]) && AT(w.hit, v.v[1]) && AT(w.hit, v.v[2])) PUSH(m, own, tri_at(on->m->at, v)); }
    Bvh held = bvh_new(m, own, threads);
    w.held = &held;
    share(n, 512, threads, between_some, &w);
    for (size_t v = 0; v < n; v++) if (w.more.p[v]) { w.hit.p[v] = 1; PUSH(m, hits, (uint32_t)v); }
    // One ring of points in from where it ends.
    Flags well = {0};
    ZEROES(m, well, n);
    for (size_t i = 0; i < hits.n; i++) {
        uint32_t v = hits.p[i];
        bool all = true;
        for (uint32_t c = AT(on->from, v); all && c < AT(on->from, v + 1); c++) all = all_marked(on->m, AT(on->faces, c), w.hit);
        well.p[v] = all;
    }
    for (size_t i = 0; i < hits.n; i++) {
        uint32_t v = hits.p[i];
        if (!well.p[v]) continue;
        for (uint32_t c = AT(on->from, v); c < AT(on->from, v + 1); c++) { uint32_t t = AT(on->faces, c); if (AT(on->m->corners, AT(on->m->from, t)) == v && all_marked(on->m, t, well)) PUSH(m, o, t); }
    }
    return o;
}

// ---- under plates
/// How far in from the edge of a plate what lies under it goes wholly with that, and how far past the edge not at all, metres.
static const float HELD[2] = {0.02f, 0.035f};
/// The same for one on the trunk, beside which an arm goes up: over a hand's width, or what lies between is drawn out.
static const float WIDE[2] = {0.055f, 0.035f};
#define GONE 0.055f                                          // so far in from the edge of one on the trunk it is left out: in a sleeve of plate one can look up from the hand

OverStrap over_strap(Mem *m, uint16_t bone, size_t after, Tri3s outer, V3s rim, unsigned threads) { return (OverStrap){bone, after, bvh_new(m, outer, threads), spots_tree(m, rim, threads)}; }

typedef struct { float x; uint16_t bone; float d; } Holds1;
LIST(Holds1, Holds1s);
typedef struct { V3s at; Ats of; Hangs skin; float k; const OverStraps *plates; Flags arm, leg, gone; Ids sides; } Strapping;
static void strapped_some(void *of, size_t from, size_t to) {
    Strapping *w = of;
    float k = w->k;
    Mem own;
    mem_open(&own);
    Holds1s on = {0};
    Shares all = {0};
    for (size_t v = from; v < to; v++) {
        AT(w->gone, v) = 0;
        size_t mine = AT(w->of, v);
        if (mine == NO_BONE) continue;
        V3 p = AT(w->at, v);
        Hang *h = &AT(w->skin, v);
        float armed = -0.f;
        for (int i = 0; i < HANGS; i++) if (AT(w->arm, h->c[i].bone)) armed += h->c[i].by;
        bool gone = false;
        on.n = 0;
        for (size_t s = 0; s < w->plates->n; s++) {
            const OverStrap *a = &w->plates->p[s];
            // One of the right leg holds nothing of the left one, however near that stands.
            if (a->after < mine || (int32_t)AT(w->sides, a->bone) * (int32_t)AT(w->sides, h->c[0].bone) < 0) continue;
            Near q, r;
            if (!bvh_nearest(&a->outer, p, DEEP * k, &q)) continue;
            float far = bvh_nearest(&a->rim, p, 0.2f * k, &r) ? r.d : 0.2f * k;
            // Under it, or past its edge.
            bool beside = bvh_nearest(&a->rim, q.at, 0.004f * k, &r), limb = AT(w->arm, a->bone) || AT(w->leg, a->bone);
            if (!beside && dot(sub(q.at, p), side_out(&AT(a->outer.tris, q.tri))) <= 0.f) continue;
            const float *held = limb ? HELD : WIDE;
            float x = withinf(((beside ? -far : far) / k + held[1]) / (held[0] + held[1]), 0.f, 1.f);
            gone |= !beside && armed < 0.1f && !limb && far > GONE * k && q.d < DEEP * k * 0.7f;
            // It lets go by degrees of what lies deeper.
            x = x * withinf((DEEP * k - q.d) / (DEEP * k * 0.4f), 0.f, 1.f) * (AT(w->arm, a->bone) ? 1.f : mostf(1.f - 2.5f * armed, 0.f));
            if (x > 0.f) PUSH(&own, on, (Holds1){x * x * (3.f - 2.f * x), a->bone, q.d});
        }
        w->gone.p[v] = gone;
        // Where two lie over one another it goes with the one that lies on it.
        float low = FLT_MAX, most_ = 0.f, sum = -0.f;
        for (size_t i = 0; i < on.n; i++) low = leastf(low, on.p[i].d);
        low = mostf(low, 0.001f * k);
        for (size_t i = 0; i < on.n; i++) { Holds1 *o = &on.p[i]; o->x *= raised_to(low / mostf(o->d, low), 3); most_ = mostf(most_, o->x); sum += o->x; }
        if (most_ <= 0.f) continue;
        all.n = 0;
        for (int i = 0; i < HANGS; i++) if (h->c[i].by > 0.f) PUSH(&own, all, (Share){h->c[i].bone, h->c[i].by * (1.f - most_)});
        for (size_t i = 0; i < on.n; i++) share_more(&own, &all, on.p[i].bone, most_ * on.p[i].x / sum);
        *h = rig_hang_on(all, 4);
    }
    mem_close(&own);
}
/// Which bones hang on one whose name begins so, those themselves too.
static Flags bones_on(Mem *m, const Figure *f, const char *name) {
    Flags o = {0};
    SIZED(m, o, f->joints.n);
    for (size_t j = 0; j < o.n; j++) { const Joint *b = &f->joints.p[j]; o.p[j] = begins(b->name, name) || (b->parent != NO_BONE && AT(o, b->parent)); }
    return o;
}
Flags over_strapped(Mem *m, V3s at, Ats of, Hangs skin, const Figure *f, float k, OverStraps plates, unsigned threads) {
    Strapping w = {.at = at, .of = of, .skin = skin, .k = k, .plates = &plates};
    ZEROES(m, w.gone, at.n);
    if (!plates.n) return w.gone;
    SIZED(m, w.sides, f->joints.n);
    for (size_t j = 0; j < w.sides.n; j++) {
        const char *n = moved_plain(m, f->joints.p[j].name);
        size_t l = strlen(n);
        bool end = l >= 2;
        w.sides.p[j] = strstr(n, "_l_") || (end && !strcmp(n + l - 2, "_l")) ? 1u : strstr(n, "_r_") || (end && !strcmp(n + l - 2, "_r")) ? (uint32_t)-1 : 0u;
    }
    // Nor does the chest hold what is an arm's: in an armpit the two lie side by side, and an arm goes up.
    w.arm = bones_on(m, f, "upperarm");
    w.leg = bones_on(m, f, "thigh");
    share(skin.n, 512, threads, strapped_some, &w);
    return w.gone;
}
