// src/forge/tie.rs in C: what a wire or a strap is fastened to. Its ends come to the surface of a solid that is there already, and the
// joint is made with them: an eye that is riveted on and the wire hooked through it, a collar it goes into, a drop of solder, a staple a
// strap is folded round and sewn.
#include "forge/in.h"
#include "mesh/bvh.h"
#include "forge/belay.h"

static const float REACH = 0.10f;                   // how far an end may be from what it is fastened to

/// Where an end is fastened, and the way out of the surface there.
typedef struct { V3 at, out; } Foot;

static V3 way_of(const Bvh *g, uint32_t t) { Tri3 q = AT(g->tris, t); return unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]))); }

/// The way out about a place: of all that is near it, so that a sharp edge or a facet does not turn it.
static V3 out_at(const Bvh *g, V3 at, uint32_t t, float near) {
    V3 n = way_of(g, t), x = unit(cross(n, fabsf(Z(n)) < 0.9f ? AXIS_Z : AXIS_X)), y = cross(n, x), sum = n;
    for (int i = 0; i < 8; i++) {
        float a = (float)i / 8.f * FTAU, s = sinf(a), c = cosf(a); Hit h;
        if (bvh_ray(g, add(add(at, mul(n, near)), add(mul(x, c * near), mul(y, s * near))), neg(n), near * 2.5f, &h)) { V3 o = way_of(g, h.tri); if (dot(o, n) > 0.3f) sum = add(sum, o); }
    }
    return unit(sum);
}

static float long_of(V3s l) { float s = -0.f; for (size_t i = 1; i < l.n; i++) s += len(sub(l.p[i], l.p[i - 1])); return s; }

/// A number with so many places, as the Rust's `{:.3}`.
static const char *fixed(Mem *m, float x, int places) { return x != x ? "NaN" : solid_why(m, "%.*f", places, (double)x); }

/// Where a line that ends at `l[0]` meets it: where it comes out of it, else the nearest place to its end.
static Why foot_of(Mem *m, const Bvh *g, V3s l, float near, const char *which, Foot *out) {
    // Its last stretch: further back it goes past other things.
    float all = long_of(l), gone = 0.f; size_t from = 0;
    for (size_t i = 1; i < l.n; i++) { gone += len(sub(l.p[i], l.p[i - 1])); if (!(gone < leastf(all * 0.25f, 0.05f))) break; from = i; }
    if (!from) from = 1;
    for (size_t i = from; i >= 1; i--) {
        V3 d = sub(AT(l, i - 1), AT(l, i)); float far = len(d); Hit h;
        if (far < 1e-7f) continue;
        if (bvh_ray(g, l.p[i], mul(d, 1.f / far), far, &h)) { V3 at = add(l.p[i], mul(d, h.t / far)); *out = (Foot){at, out_at(g, at, h.tri, near)}; return NULL; }
    }
    Near q; V3 p = AT(l, 0);
    if (!bvh_nearest(g, p, REACH, &q)) {
        const char *far = bvh_nearest(g, p, 1e3f, &q) ? solid_why(m, ", it is %.0f mm off", (double)(q.d * 1000.f)) : "";
        return solid_why(m, "its %s end at (%s, %s, %s) comes nowhere near what it is fastened to%s: bring it within %.0f mm", which, fixed(m, X(p), 3), fixed(m, Y(p), 3), fixed(m, Z(p), 3), far, (double)(REACH * 1000.f));
    }
    *out = (Foot){q.at, out_at(g, q.at, q.tri, near)};
    return NULL;
}

/// What is left of a line that begins at `l[0]` past `off` from a place.
static V3s past(Mem *m, V3s l, V3 from, float off) {
    size_t k = 0;
    for (size_t i = l.n / 2; i-- > 0;) if (len(sub(l.p[i], from)) < off) { k = i + 1; break; }
    return AGAIN(PART(l, k, l.n));
}

/// Smoothed about one place, so that a line goes into its hook without a kink.
static void smoothed(Mem *m, V3s l, V3 about, float near) {
    V3s was = AGAIN(l);
    for (int q = 0; q < 24; q++) {
        copy(was.p, l.p, l.n * sizeof *l.p);
        for (size_t i = 1; i + 1 < l.n; i++) { float k = mostf(1.f - len(sub(was.p[i], about)) / near, 0.f); l.p[i] = lerp(was.p[i], mul(add(was.p[i - 1], was.p[i + 1]), 0.5f), leastf(k, 0.9f)); }
    }
}

/// An eye on the surface, and the way a wire that comes along `l` (from that end) goes round through it: the points before `l`'s own.
static V3s eye(Loft *k, Foot f, V3s l, float r) {
    Mem *m = k->m;
    V3 n = f.out; float big = r * 2.7f, bar = r * 0.85f, round = r * 2.5f;
    V3 heart = add(f.at, mul(n, big + r * 0.35f));
    // The hook hangs in the eye by its inner side.
    V3 hook = add(heart, mul(n, big - bar - r * 1.03f + round));
    l = past(m, l, hook, r * 9.f);
    V3 to = sub(AT(l, 0), hook), flat = sub(to, mul(n, dot(to, n)));
    V3 along = len(flat) > r * 0.5f ? unit(flat) : unit(cross(n, fabsf(X(n)) < 0.9f ? AXIS_X : AXIS_Y)), side = cross(n, along);
    // The eye stands across the hook.
    loft_hoop(k, LINE(40, i, ({ float a = (float)i / 40.f * FTAU, s = sinf(a), c = cosf(a); add(heart, add(mul(side, c * big), mul(n, s * big))); })), along, join_wire(m, bar, 14), SMOOTH);
    loft_turned(k, sub(f.at, mul(n, r * 0.5f)), n, side, THE(V2s, v2(r * 3.9f, 0.f), v2(r * 3.9f, r * 1.05f), v2(r * 3.6f, r * 1.35f), v2(r * 1.7f, r * 1.45f), v2(r * 1.35f, r * 1.9f), v2(0.f, r * 2.0f)), 36, 1.f, PLAIN);
    // Straight to where it touches its own bow, once round and closed beside itself.
    float x = dot(to, along), y = dot(to, n), far = mostf(hypotf(x, y), round * 1.2f), at = atan2f(y, x), lean = acosf(round / far), way = sinf(at + lean) >= sinf(at - lean) ? 1.f : -1.f;
    V3s l2 = LINE(45, i, ({ float k = (float)i / 44.f, a = at + way * (lean + k * FTAU * 0.95f), s = sinf(a), c = cosf(a); add(hook, add(add(mul(along, c * round), mul(n, s * round)), mul(side, r * 2.15f * (k * k * (3.f - 2.f * k) - 0.35f)))); }));
    ROUND_AGAIN(l2);
    return l2;
}

/// A turned collar the wire goes into, or what the solder left round it.
static void collar(Loft *k, Foot f, float r, bool solder) {
    Mem *m = k->m;
    V3 side = unit(cross(f.out, fabsf(Z(f.out)) < 0.9f ? AXIS_Z : AXIS_X)); float low = -r * 0.6f;
    V2s prof = solder ? V2S(v2(3.0f, low / r), v2(2.9f, 0.12f), v2(2.35f, 0.32f), v2(1.8f, 0.62f), v2(1.42f, 1.1f), v2(1.18f, 1.75f), v2(1.02f, 2.5f)) : V2S(v2(3.1f, low / r), v2(3.1f, 0.55f), v2(2.85f, 0.8f), v2(2.0f, 0.9f), v2(1.85f, 1.15f), v2(1.85f, 2.5f), v2(2.05f, 2.7f), v2(2.05f, 3.25f), v2(1.75f, 3.5f), v2(1.0f, 3.5f));
    loft_turned(k, f.at, f.out, side, EACH_OF(V2s, p, prof, v2(X(p) * r, Y(p) * r)), 32, 1.f, solder ? SMOOTH : PLAIN);
}

static V3s line_of(Mem *m, D3s pts) { return LINE(pts.n, i, v3((float)pts.p[i].c[0], (float)pts.p[i].c[1], (float)pts.p[i].c[2])); }

static Why wired(Loft *k, const RLineWire *w, const Bvh *on) {
    Mem *m = k->m;
    float r = (float)w->r; V3s l = line_of(m, w->pts); float all = long_of(l); bool eyes = IS(w->ends, "eyes");
    l = loft_even(m, l, few(spot(ceilf(all / (r * 1.2f))), 24, 900));
    for (int end = 0; end < 2; end++) {
        // Each end in its turn as the first.
        Foot f; Why why = foot_of(m, on, l, r * 3.f, end ? "last" : "first", &f);
        if (why) return why;
        #define P(h) add(f.at, mul(f.out, r * (h)))
        V3s before, rest; V3 at;
        if (eyes) {
            before = eye(k, f, l, r); at = P(6.f);
            // The line is drawn over to where the hook leaves off, all of it a little and most near by, so that it goes on from there with no jog.
            rest = past(m, l, at, r * 7.f);
            V3 a = LAST(before), b = before.p[before.n - 2], by = sub(add(a, mul(unit(sub(a, b)), leastf(len(sub(AT(rest, 0), a)), r * 5.f))), rest.p[0]);
            float reach = mostf(all * 0.38f, r * 16.f), gone = 0.f;
            for (size_t i = 0; i < rest.n; i++) {
                if (i) gone += all / (float)l.n;
                float t = mostf(1.f - gone / reach, 0.f);
                rest.p[i] = add(rest.p[i], mul(by, t * t * (3.f - 2.f * t)));
            }
        } else if (IS(w->ends, "collars")) { collar(k, f, r, false); before = V3S(P(-1.2f), P(0.5f), P(2.f), P(3.6f), P(4.6f)); rest = past(m, l, f.at, r * 12.f); at = P(6.f); }
        else if (IS(w->ends, "solder")) { collar(k, f, r, true); before = V3S(sub(f.at, mul(f.out, r * 1.2f)), f.at, P(1.8f)); rest = past(m, l, f.at, r * 7.f); at = P(3.f); }
        else { before = V3S(sub(f.at, mul(f.out, r)), f.at); rest = past(m, l, f.at, r * 3.f); at = f.at; }
        #undef P
        if (rest.n < 4) return solid_why(m, "the wire is %.0f mm long and %.1f thick: too short for its two ends", (double)(all * 1000.f), (double)(r * 2000.f));
        // From what is made at its end to the line it was given, in one bow.
        // It leaves the one along its own way and comes into the other along that one's, so neither end of it is a kink.
        V3 a = LAST(before), b = rest.p[0]; float far = len(sub(b, a));
        V3 u = mul(unit(sub(a, before.p[before.n - 2])), far), v = mul(unit(sub(rest.p[2], b)), far);
        size_t bends = before.n + 6;
        for (int i = 1; i < 14; i++) { float t = (float)i / 14.f, t2 = t * t, t3 = t * t * t; PUSH(m, before, add(add(mul(a, 2.f * t3 - 3.f * t2 + 1.f), mul(u, t3 - 2.f * t2 + t)), add(mul(b, 3.f * t2 - 2.f * t3), mul(v, t3 - t2)))); }
        APPEND(before, rest);
        if (eyes) smoothed(m, before, AT(before, bends), r * 11.f);
        smoothed(m, before, eyes ? add(at, mul(f.out, r * 6.f)) : at, r * (eyes ? 5.f : 3.f));
        ROUND_AGAIN(before);
        l = before;
    }
    loft_touched(k, 0.7f);
    BAR(k, l, 16, t, r);
    return NULL;
}

static Foot stood(const Bvh *g, V3 at, V3 out, float ring) { Near q; return bvh_nearest(g, at, 0.03f, &q) ? (Foot){q.at, out_at(g, q.at, q.tri, ring * 2.f)} : (Foot){at, out}; }

static Why strapped(Loft o[3], const RLash *s, const Bvh *on) {
    Mem *m = o->m;
    float broad = (float)s->wide, thick = (float)s->thick, ring = (float)s->ring; V3s l = line_of(m, s->pts); float all = long_of(l);
    l = loft_even(m, l, few(spot(ceilf(all / (broad * 0.2f))), 16, 400));
    Loft metal = loft_new(m); Foot feet[2]; V3 bars[2];
    for (int k = 0; k < 2; k++) {
        Why why = foot_of(m, on, l, broad * 0.35f, k ? "last" : "first", &feet[k]);
        if (why) return why;
        bars[k] = add(feet[k].at, mul(feet[k].out, ring + thick * 1.35f + 0.0012f));
        V3s line = V3S(bars[k]);
        APPEND(line, past(m, l, bars[k], broad * 0.55f));
        if (line.n < 5) return solid_why(m, "the strap is %.0f mm long and %.0f wide: too short for its two ends", (double)(all * 1000.f), (double)(broad * 1000.f));
        ROUND_AGAIN(line);
        l = line;
    }
    RLash lash = *s; lash.ends = W("loops"); lash.pts = MANY_OF(D3s, l.n, i, wide(l.p[i]));
    V3s up = girth_ways(m, &lash, l);
    for (int k = 0; k < 2; k++) {
        // A staple over the surface, across the strap: two feet that are riveted down, and a bar between them.
        Foot f = feet[k]; size_t i = k ? l.n - 1 : 0, j = k ? l.n - 2 : 1;
        V3 side = cross(up.p[i], unit(sub(l.p[j], l.p[i])));
        side = unit(sub(side, mul(f.out, dot(side, f.out))));
        float half = broad / 2.f + ring * 1.6f, h = dot(sub(bars[k], f.at), f.out);
        #define ON(x, z) add(f.at, add(mul(side, x), mul(f.out, z)))
        Foot a = stood(on, ON(-1.f * (half + ring * 3.2f), 0.f), f.out, ring), b = stood(on, ON(1.f * (half + ring * 3.2f), 0.f), f.out, ring);
        V3s line = loft_curve(m, V3S(add(a.at, mul(a.out, ring * 0.35f)), ON(-half - ring * 0.9f, ring * 0.55f), ON(-half - ring * 0.1f, h * 0.72f), ON(-half + ring * 0.9f, h), ON(0.f, h), ON(half - ring * 0.9f, h), ON(half + ring * 0.1f, h * 0.72f), ON(half + ring * 0.9f, ring * 0.55f), add(b.at, mul(b.out, ring * 0.35f))), 7);
        #undef ON
        loft_touched(&metal, 0.5f);
        BAR(&metal, line, 14, t, ring);
        FOR(Foot, q, a, b) {
            loft_turned(&metal, sub(q.at, mul(q.out, ring * 0.5f)), q.out, side, THE(V2s, v2(ring * 3.1f, 0.f), v2(ring * 3.1f, ring * 1.0f), v2(ring * 2.85f, ring * 1.25f), v2(0.f, ring * 1.25f)), 28, 1.f, PLAIN);
            join_rivet(&metal, add(q.at, mul(q.out, ring * 0.75f)), q.out, ring * 1.25f, false);
        }
    }
    girth_parts(&lash, o);
    loft_add(&o[1], &metal, loft_places(&metal));
    return NULL;
}

/// A tree over what a mesh's faces are cut into, each from its first corner.
static Bvh tree_of(Mem *m, const Mesh *on, unsigned threads) {
    Tri3s tris = {0};
    for (size_t f = 0; f < faces_of(on); f++) {
        size_t a = AT(on->from, f), b = AT(on->from, f + 1);
        #define V(i) AT(on->at, AT(on->corners, i))
        for (size_t k = a + 1; k + 1 < b; k++) PUSH(m, tris, (Tri3){{V(a), V(k), V(k + 1)}});
        #undef V
    }
    return bvh_new(m, tris, threads);
}
Why tie_laid(Mem *m, const RLine *l, const Mesh *on, unsigned threads, Mesh out[4], bool has[4]) {
    Mem own; mem_open(&own);
    const Bvh g = tree_of(&own, on, threads); Loft k[4]; for (size_t i = 0; i < COUNT(k); i++) k[i] = loft_new(&own);
    Why why = !g.tris.n ? "there is nothing of what it lies on" : l->is == LINE_SWATHE ? swathe_round(k, &l->swathe, &g) : l->belay->cord ? hitch_cord(k, l->belay, &g) : belay_strap(k, l->belay, &g);
    if (why) why = solid_why(m, "%s", why);
    for (size_t i = 0; i < COUNT(k); i++) { has[i] = !why && !loft_none(&k[i]); if (has[i]) { const Mesh one = loft_mesh(&k[i], threads); out[i] = mesh_copy(m, &one); } }
    mem_close(&own);
    return why;
}

Why tie_make(Mem *m, const RTie *t, const Mesh *on, unsigned threads, Mesh *out) {
    if (t->what.is == LINE_BELAY || t->what.is == LINE_SWATHE) {
        Mesh all[4]; bool has[4]; const Why why = tie_laid(m, &t->what, on, threads, all, has); if (why) return why;
        if (t->part >= 4 || !has[t->part]) return "there is nothing of it in that stuff";
        *out = all[t->part]; return NULL;
    }
    Bvh g = tree_of(m, on, threads);
    if (!g.tris.n) return "there is nothing of what it is fastened to";
    Loft o[3] = {loft_new(m), loft_new(m), loft_new(m)};
    bool wire = t->what.is == LINE_WIRE;
    Why why = wire ? wired(o, &t->what.wire, &g) : strapped(o, t->what.strap, &g);
    if (why) return why;
    if (t->part >= (wire ? 1 : 3)) return "no such part";
    if (loft_none(&o[t->part])) return "there is nothing of it in that stuff";
    *out = loft_mesh(&o[t->part], threads);
    return NULL;
}

size_t tie_names(const RLine *l, const char *out[4]) {
    static const char *const WIRE[3] = {"Iron"}, *const HIDE[3] = {"Strap", "Brass", "Thread"}, *const WEB[3] = {"Webbing", "Steel", "Thread"};
    for (int i = 0; i < 4; i++) out[i] = NULL;
    if (l->is == LINE_BELAY) belay_names(l->belay, out); else if (l->is == LINE_SWATHE) swathe_names(&l->swathe, out);
    else for (int i = 0; i < 3; i++) out[i] = (l->is == LINE_WIRE ? WIRE : l->strap->web ? WEB : HIDE)[i];
    return 4;
}

/// A line that hangs between its ends: lower in its middle by `sag`.
D3s tie_hung(Mem *m, D3s pts, double sag) {
    V3s l = loft_even(m, line_of(m, pts), most_of(pts.n, 48));
    return MANY_OF(D3s, l.n, i, ({ float k = powf(sinf(FPI * (float)i / (float)(l.n - 1)), 1.2f); D3 p = wide(l.p[i]); d3(p.c[0], p.c[1], p.c[2] - sag * (double)k); }));
}
