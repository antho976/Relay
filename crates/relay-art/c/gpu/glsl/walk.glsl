// One path of light, from the eye back to what lit it (render/trace.c), as steps of one loop: each step follows one ray,
// deals with what it met, aims for one light and chooses the way on. So all that a path can be doing (going on,
// wandering under skin, looking what light falls on the shadow floor) shares one place where rays are followed and
// one where lights are aimed for, and a new kind of thing to meet is a case here and no loop of its own.

/// What of all paths a ray sees.
const uint ALL = 0u;
const uint EYES = 1u;
/// Only what is made of `t_mat`: light under a surface.
const uint OWN = 2u;

const uint SPLITS = 6u;
/// Clear glass is gone both ways, the mirrored one this much more often than its share, and counted for as much less.
const float OFTEN = 8.;

// ------------------------------------------------------------------ rays

/// The triangle a query is at, as all else here calls it.
Met asked(uint inst, uint geo_part, uint prim, float far, vec2 bary) {
    uint g = insts[inst].id.x;
    uint face = face_of(g, geo_part, prim);
    vec2 b = mix(bary, bary.yx, bvec2((insts[inst].id.w & FLIPPED) != 0u));
    return Met(true, far, b.x, b.y, inst, face, mat_of(inst, g, face));
}

/// Whether a ray stops at a triangle it meets.
/// Strips of hair let by what comes from a hair: how much there is on its way is reckoned.
bool past_hair = false;

/// Light that stands in the air: render/material.h, `material_sheds`.
bool sheds(uint m) { return (mats[m].flags & (HOLES_BLEND | 2048u)) == HOLES_BLEND && mats[m].over <= 0. && mats[m].glass <= 0. && mats[m].strips == NONE && mats[m].water == NONE && most(mats[m].emit) > 0.; }

float breadth(float on);
bool stops(Met m, vec3 d, uint kind, uint only, float pick) {
    if (kind == OWN) {
        if (m.mat == only || mats[m.mat].soft <= 0.) { return m.mat == only; }
        Tri k = tri_now(m.inst, m.face);
        return dot(cross(k.b - k.a, k.c - k.a), d) > 0.;
    }
    if ((mats[m.mat].flags & HOLES) == 0u) { return true; }
    bool hair = HAIRY && mats[m.mat].strips != NONE;
    if (hair && past_hair) { return false; }
    float s = 1.;
    if (mats[m.mat].over > 0.) { s = slant(m.inst, m.face, d); }
    float a = there_on(m, uv_at(m), breadth(m.t), s);
    // The eye sees thin cloth and what is behind it: nothing is left to chance.
    if (kind == EYES && !hair && (mats[m.mat].over > 0. || sheds(m.mat))) { return a > 0.; }
    // Its own chance for each face, so two sheets of leaves do not fail together.
    return a >= 1. || a > fract(pick + part(tri_id(m.inst, m.face) * 0x9e3779b9u));
}

Met met(vec3 o, vec3 d, float far, uint kind, uint only) {
    float pick = 0.;
    if (kind != OWN && has(ASKS)) { pick = one(); }
    Met best = Met(false, FAR, 0., 0., 0u, 0u, 0u);
    {
        rayQueryEXT q;
        rayQueryInitializeEXT(q, tlas, mix(0u, NO_OPAQUE, kind == OWN), mix(MASK_ALL, MASK_SEEN, kind == EYES), o, 0., d, min(far, 1e30));
        while (rayQueryProceedEXT(q)) {
            if (Q_KIND(q, false) != gl_RayQueryCandidateIntersectionTriangleEXT) { continue; }
            if (stops(asked(Q_INST(q, false), Q_PART(q, false), Q_FACE(q, false), Q_FAR(q, false), Q_AT(q, false)), d, kind, only, pick)) { rayQueryConfirmIntersectionEXT(q); }
        }
        if (Q_KIND(q, true) != gl_RayQueryCommittedIntersectionNoneEXT) { best = asked(Q_INST(q, true), Q_PART(q, true), Q_FACE(q, true), Q_FAR(q, true), Q_AT(q, true)); }
    }
    if (GOING && has(TRIS_GO)) {
        Aside by = aside_of(o, d, min(best.t, far));
        if (by.to > by.from_) {
            rayQueryEXT q;
            rayQueryInitializeEXT(q, tlas, 0u, mix(MASK_GOES, MASK_GOES_SEEN, kind == EYES), o + by.shift, by.from_, d, by.to);
            while (rayQueryProceedEXT(q)) {
                if (Q_KIND(q, false) != gl_RayQueryCandidateIntersectionAABBEXT) { continue; }
                vec3 at = cut(tri_now(Q_INST(q, false), Q_FACE(q, false)), o, d);
                // Of two as near, on the edge they share, the first of the mesh: boxes come in any order.
                bool nearer = at.x < best.t || (at.x == best.t && best.inst == Q_INST(q, false) && Q_FACE(q, false) < best.face);
                if (!(at.x > 0. && nearer && at.x <= far)) { continue; }
                Met m = Met(true, at.x, at.y, at.z, Q_INST(q, false), Q_FACE(q, false), mat_of(Q_INST(q, false), insts[Q_INST(q, false)].id.x, Q_FACE(q, false)));
                if (stops(m, d, kind, only, pick)) {
                    best = m;
                    rayQueryGenerateIntersectionEXT(q, clamp(at.x, by.from_, by.to));
                }
            }
        }
    }
    return best;
}

struct Open { vec3 left; bool glass; };

Open open = {};
/// What glass on the way takes, by how far light goes in it.
vec3 in_glass = vec3(0.);

/// A light's way through a triangle it meets; false when nothing of it is left.
bool passes(Met m, vec3 d, bool caustics) {
    uint mat = m.mat;
    if (mats[mat].glass <= 0. && (mats[mat].flags & HOLES) == 0u) { open.left = vec3(0.); return false; }
    if (HAIRY && past_hair && mats[mat].strips != NONE) { return true; }
    vec2 uv = uv_at(m);
    bool lets_through = mats[mat].glass > 0. && !caustics;
    vec3 lets = vec3(0.);
    float s = 1.;
    if (lets_through || mats[mat].over > 0.) { s = slant(m.inst, m.face, d); }
    if (lets_through) {
        if ((mats[mat].flags & PANE) == 0u) { open.glass = true; }
        float once = fresnel(s, mats[mat].ior);
        vec3 color = mats[mat].color;
        if (mats[mat].pics.x != NONE) { color = clamp(color * pic(mats[mat].pics.x, uv, true).xyz, vec3(0.), vec3(1.)); }
        if ((mats[mat].flags & THIN) != 0u) { once = 2. * once / (1. + once); } else {
            color = sqrt(color);
            in_glass += mats[mat].absorb * mix(m.t, -m.t, s < 0.);
        }
        lets = color * ((1. - once) * mats[mat].glass);
    }
    float a = there_on(m, uv, 0.02, s);
    open.left *= 1. - a + a * lets;
    return most(open.left) > 1e-4;
}

/// What of a light gets from `o` along `d`, and whether glass was on the way.
Open unblocked(vec3 o, vec3 d, float far, bool caustics) {
    if (has(CATCH) && d.z < 0. && o.z > S.catch_z && (o.z - S.catch_z) / -d.z < far) { return Open(vec3(0.), false); }
    open = Open(vec3(1.), false);
    in_glass = vec3(0.);
    bool stopped = false;
    {
        rayQueryEXT q;
        rayQueryInitializeEXT(q, tlas, FIRST_IS_ENOUGH, MASK_ALL, o, 0., d, min(far, 1e30));
        while (rayQueryProceedEXT(q)) {
            if (Q_KIND(q, false) != gl_RayQueryCandidateIntersectionTriangleEXT) { continue; }
            if (!passes(asked(Q_INST(q, false), Q_PART(q, false), Q_FACE(q, false), Q_FAR(q, false), Q_AT(q, false)), d, caustics)) {
                stopped = true;
                rayQueryTerminateEXT(q);
                break;
            }
        }
        if (!stopped) { stopped = Q_KIND(q, true) != gl_RayQueryCommittedIntersectionNoneEXT; }
    }
    if (GOING && has(TRIS_GO) && !stopped) {
        Aside by = aside_of(o, d, far);
        if (by.to > by.from_) {
            rayQueryEXT q;
            rayQueryInitializeEXT(q, tlas, FIRST_IS_ENOUGH, MASK_GOES, o + by.shift, by.from_, d, by.to);
            while (rayQueryProceedEXT(q)) {
                if (Q_KIND(q, false) != gl_RayQueryCandidateIntersectionAABBEXT) { continue; }
                vec3 at = cut(tri_now(Q_INST(q, false), Q_FACE(q, false)), o, d);
                if (!(at.x > 0. && at.x <= far)) { continue; }
                if (!passes(Met(true, at.x, at.y, at.z, Q_INST(q, false), Q_FACE(q, false), mat_of(Q_INST(q, false), insts[Q_INST(q, false)].id.x, Q_FACE(q, false))), d, caustics)) {
                    stopped = true;
                    rayQueryTerminateEXT(q);
                    break;
                }
            }
        }
    }
    if (stopped) { return Open(vec3(0.), open.glass); }
    return Open(open.left * exp(-max(in_glass, vec3(0.))), open.glass);
}

// ------------------------------------------------------------------ under the clear of an eye (render/trace.c, bent_to and aimed_bent)

/// The first triangle that is of such a skin, or (`other`) the first that is not.
Met lens_met(vec3 o, vec3 d, float far, bool other) {
    Met best = Met(false, FAR, 0., 0., 0u, 0u, 0u);
    rayQueryEXT q;
    rayQueryInitializeEXT(q, tlas, NO_OPAQUE, MASK_ALL, o, 0., d, min(far, 1e30));
    while (rayQueryProceedEXT(q)) {
        if (Q_KIND(q, false) != gl_RayQueryCandidateIntersectionTriangleEXT) { continue; }
        Met m = asked(Q_INST(q, false), Q_PART(q, false), Q_FACE(q, false), Q_FAR(q, false), Q_AT(q, false));
        if (((mats[m.mat].flags & LENS) == 0u) == other) { rayQueryConfirmIntersectionEXT(q); }
    }
    if (Q_KIND(q, true) != gl_RayQueryCommittedIntersectionNoneEXT) { best = asked(Q_INST(q, true), Q_PART(q, true), Q_FACE(q, true), Q_FAR(q, true), Q_AT(q, true)); }
    return best;
}

Tri ways_now(uint inst, uint face, uvec3 k, bool runs);
struct Bent { vec3 way; float far; vec3 at; vec3 n; vec3 out_; };
const uint BENT_NOWHERE = 0u;
const uint BENT_BARE = 1u;
const uint BENT_THERE = 2u;
Bent ray_in = {};

/// From `from` to a lamp that is `to` away (or, `endless`, that way), beginning with `ray_in.way`.
uint bent_to(vec3 from, vec3 to, bool endless, float ior, int steps) {
    bool low = true;
    float rest = 1.;
    for (int i = 0; i < steps; i++) {
        Met m = lens_met(from, ray_in.way, FAR, false);
        if (!m.ok) { return mix(BENT_NOWHERE, BENT_BARE, i == 0); }
        Tri at = tri_now(m.inst, m.face);
        vec3 n = unit(cross(at.b - at.a, at.c - at.a));
        if (geos[insts[m.inst].id.x].normal != NONE) {
            Tri w = ways_now(m.inst, m.face, corners_of(m.inst, m.face), false);
            n = unit(w.a * (1. - m.u - m.v) + w.b * m.u + w.c * m.v);
        }
        if (dot(n, ray_in.way) <= 0.) { return mix(BENT_NOWHERE, BENT_BARE, i == 0); }
        ray_in.at = from + ray_in.way * m.t;
        ray_in.far = m.t;
        ray_in.n = n;
        ray_in.out_ = to;
        if (!endless) { ray_in.out_ = unit(from + to - ray_in.at); }
        float c = dot(ray_in.out_, n);
        low = c <= 0.02;
        vec3 along = (ray_in.out_ - n * c) / ior;
        vec3 next = along + n * sqrt(max(1. - dot(along, along), 0.));
        vec3 off_ = next - ray_in.way;
        if (i < 3) { ray_in.way = next; } else { ray_in.way = unit(next + ray_in.way); }
        rest = dot(off_, off_);
        if (rest < 1e-10) { break; }
    }
    return mix(BENT_NOWHERE, BENT_THERE, (steps < 4 || rest < 1e-6) && !low);
}

/// The most one find may bring that is not the eye's own. What a dark hair gets by way of something bright beside it is
/// little: one path in many with much of it is a speck.
float limit() { if (HAIRY && is(SHORT)) { return S.clamp_ * 0.1; } return S.clamp_; }

Way eye_way(Ray q) {
    Way w = {};
    w.o = q.o;
    w.d = q.d;
    w.keep = vec3(1.);
    w.flags = EYE | PAST | FIRST;
    w.veil = 1.;
    w.splits = SPLITS;
    w.tells = 1.;
    return w;
}

/// One left for later. Where a path parts no light has been aimed for, and nothing has blurred it.
struct Later { vec3 o; uint seed; vec3 d; uint pair; vec3 keep; uint flags; uvec2 inside; float veil; float tells; uint depth; uint bounced; uint splits; float gone; };
const uint ROOM = 8u;
Later[8] later = {};
uint laters = 0u;

void put_off(Way w, Sampler s) {
    if (laters >= ROOM) { atomicAdd(counts[DROPPED], 1u); return; }
    later[laters] = Later(w.o, s.seed, w.d, s.pair, w.keep, w.flags, w.inside, w.veil, w.tells, w.depth, w.bounced, w.splits, w.gone);
    laters += 1u;
}

void take_up() {
    laters -= 1u;
    Later w = later[laters];
    t = Way(w.o, w.d, w.keep, w.inside, w.flags, vec3(0.), vec3(0.), 0., 0., 0., 0., w.veil, w.depth, w.bounced, w.splits, w.gone, w.tells, vec3(0.));
    r.seed = w.seed;
    r.pair = w.pair;
    what = WALK;
}

// The glass a path is in: at most four, one in another.
uvec2 glass_in(uvec2 g, uint m) {
    uint k = m + 1u;
    if ((g.x & 0xffffu) == 0u) { return uvec2(k, 0u); }
    if ((g.x >> 16u) == 0u) { return uvec2(g.x | (k << 16u), 0u); }
    if ((g.y & 0xffffu) == 0u) { return uvec2(g.x, k); }
    if ((g.y >> 16u) == 0u) { return uvec2(g.x, g.y | (k << 16u)); }
    return g;
}

uvec2 glass_out(uvec2 g, uint m) {
    uint k = m + 1u;
    if ((g.y >> 16u) == k) { return uvec2(g.x, g.y & 0xffffu); }
    if ((g.y & 0xffffu) == k) { return uvec2(g.x, g.y >> 16u); }
    if ((g.x >> 16u) == k) { return uvec2((g.x & 0xffffu) | (g.y << 16u), g.y >> 16u); }
    if ((g.x & 0xffffu) == k) { return uvec2((g.x >> 16u) | (g.y << 16u), g.y >> 16u); }
    return g;
}

/// One more than the material of the innermost; nought in air.
uint innermost(uvec2 g) {
    if ((g.y >> 16u) != 0u) { return g.y >> 16u; }
    if (g.y != 0u) { return g.y; }
    if ((g.x >> 16u) != 0u) { return g.x >> 16u; }
    return g.x;
}

float ior_in(uvec2 g) { uint k = innermost(g); if (k == 0u) { return 1.; } return mats[k - 1u].ior; }

// ------------------------------------------------------------------ a surface met

Surface s = {};
Shares sh = {};

vec3 near(vec3 w) { return vec3(dot(w, p.a), dot(w, p.b), dot(w, p.ns)); }
vec3 wide(vec3 w) { return p.a * w.x + p.b * w.y + p.ns * w.z; }
vec3 start(vec3 way) { return off(p.at, mix(-p.ng, p.ng, bvec3(dot(way, p.ng) >= 0.))); }

/// A matte place that faces `n`.
void flat_at(vec3 at, vec3 n, vec3 lift, vec3 color) {
    Frame e = frame(n);
    p = Point(at, true, n, 0u, n, 0u, e.a, 0u, e.b, 0., lift, vec3(0.), n, 0.);
    s = matte(color);
}

/// How wide a point of the picture is so many metres on.
float breadth(float on) { return S.pixel.x + S.pixel.y * on; }

Tri ways_now(uint inst, uint face, uvec3 k, bool runs);
/// `broad`: how many metres across is what is seen of it at once, looked at straight.
void meet(Met m, float broad) {
    uint geo = insts[m.inst].id.x;
    uvec3 k = corners_of(m.inst, m.face);
    Tri tri = tri_now(m.inst, m.face);
    vec3 e1 = tri.b - tri.a;
    vec3 e2 = tri.c - tri.a;
    float w = 1. - m.u - m.v;
    p.at = tri.a + e1 * m.u + e2 * m.v;
    p.mat = m.mat;
    p.inst = m.inst;
    p.face = m.face;
    vec3 face = unit(cross(e1, e2));
    p.front = dot(face, t.d) < 0.;
    float side = mix(-1., 1., p.front);

    float ior = mats[m.mat].ior;
    if (mats[m.mat].glass > 0. && (mats[m.mat].flags & THIN) == 0u) {
        if (p.front) { ior = ior / ior_in(t.inside); } else { ior = ior_in(glass_out(t.inside, m.mat)) / ior; }
    }
    Uvs uvs = uvs_of(geo, k);
    vec2 uv = uvs.a * w + uvs.b * m.u + uvs.c * m.v;
    vec4 marks = marks_at(m);
    // One that faces the other way than its triangle is a broken file's: the triangle's is taken.
    vec3 na = face;
    vec3 nb = face;
    vec3 nc = face;
    if (geos[geo].normal != NONE && mats[m.mat].strips == NONE) {
        Tri n = ways_now(m.inst, m.face, k, false);
        na = mix(face, n.a, bvec3(dot(n.a, face) > 0.02));
        nb = mix(face, n.b, bvec3(dot(n.b, face) > 0.02));
        nc = mix(face, n.c, bvec3(dot(n.c, face) > 0.02));
    }
    bool flat_ = min(dot(na, face), min(dot(nb, face), dot(nc, face))) > 0.9999;
    vec3 ns = face;
    if (!flat_) { ns = unit(na * w + nb * m.u + nc * m.v); }
    // The way the picture's u goes along the surface.
    vec2 d1 = uvs.b - uvs.a;
    vec2 d2 = uvs.c - uvs.a;
    float det = d1.x * d2.y - d2.x * d1.y;
    vec3 along = (e1 * d2.y - e2 * d1.y) * sign(det);
    vec3 pu = unit(along - ns * dot(along, ns));
    float hand = sign(det);
    Grained on = Grained(false, vec2(0.), mat2(1.));
    uint grain_ = mats[m.mat].grain;
    if (grain_ != NONE && geos[geo].second != NONE && (heap[grain_ + 4u] & 1u) != 0u) {
        uint at = geos[geo].second;
        vec2 a = heap2(at + k.x * 2u);
        vec2 b = heap2(at + k.y * 2u) - a;
        vec2 c = heap2(at + k.z * 2u) - a;
        float d = b.x * c.y - c.x * b.y;
        if (abs(d) > 1e-20) {
            vec3 x = (e1 * c.y - e2 * b.y) * sign(d);
            x = unit(x - ns * dot(x, ns));
            vec3 y = cross(ns, x) * sign(d);
            if (abs(det) <= 1e-20) { pu = x; hand = sign(d); }
            vec3 pv = cross(ns, pu) * hand;
            vec2 q = a + b * m.u + c * m.v;
            on = Grained(true, vec2(q.x, 1. - q.y), mat2(dot(pu, x), dot(pv, x), dot(pu, y), dot(pv, y)));
        }
    }
    // Looked at aslant more of it is seen at once, one way; the many rays of a pixel see to half of that.
    Read got = made_of(m.mat, uv, on, marks.xyz, ior, t.least, 0.6 * broad / sqrt(max(abs(dot(face, t.d)), 0.05)));
    s = got.s;
    p.soft = got.soft;
    if (s.glass <= 0. && s.metal < 0.5) {
        uint under = innermost(t.inside);
        // As in render/trace.c, `unwet`.
        if (under != 0u && (mats[under - 1u].flags & LENS) != 0u) { vec3 bare = s.color * 0.90; s.color = min(bare / (0.487 + 0.478 * bare), vec3(0.99)); }
    }
    if (insts[m.inst].twin.x != NONE) { s.color *= unpackUnorm4x8(insts[m.inst].twin.x).xyz; }
    if (mats[m.mat].water != NONE) {
        Top top = water_top(mats[m.mat].water, uv, marks.xyz, broad * 0.6);
        got.bump = unit(vec3(top.lean, 1.));
        got.bumped = true;
        // Some of it is white and the rest clear: which, where a ray meets it, is left to where that is.
        bool falls = (mats[m.mat].flags & FALLS) != 0u;
        uvec3 at = floatBitsToUint(p.at);
        if (falls || part((at.x ^ ((at.y << 11u) | (at.y >> 21u)) ^ ((at.z << 19u) | (at.z >> 13u))) * 0x9e3779b9u) < top.white) {
            s = matte(top.color);
            s.over = mix(0., 0.5, falls);
            s.alpha = max(top.rough, t.least);
        }
    }
    p.emit = emits(m.mat, uv);

    bool round = !flat_ && p.front && s.glass <= 0. && s.over <= 0.;
    p.nv = mix(face * side, ns, bvec3(round));
    p.wide = mix(0., max(length(e1), max(length(e2), length(e2 - e1))), round);
    if (got.bumped && (on.has || abs(det) > 1e-20)) { ns = unit(pu * got.bump.x + cross(ns, pu) * (hand * got.bump.y) + ns * got.bump.z); }
    p.ng = face * side;
    ns *= side;
    if (mats[m.mat].cover != NONE) {
        uint c = mats[m.mat].cover;
        Own own = {};
        if (heap[c + 2u] != 0u && abs(det) > 1e-20) {
            vec3 a = unit(along - ns * dot(along, ns));
            own = Own(true, uv, a, cross(ns, a) * sign(det));
        }
        // A land with water or paths says so in its B and A; anything else has a full A.
        vec2 land = vec2(0.);
        if (geos[geo].color != NONE && all(lessThan((uvec3(heap[geos[geo].color + k.x], heap[geos[geo].color + k.y], heap[geos[geo].color + k.z]) >> uvec3(24u)), uvec3(140u)))) { land = vec2(marks.z, min(marks.w * 2., 1.)); }
        Lies l = lies_at(c, p.at, ns, vec4(marks.xy, land), marks.z, broad, t.bounced > 0u, own);
        s.color = l.color;
        if (insts[m.inst].twin.x != NONE) { s.color *= unpackUnorm4x8(insts[m.inst].twin.x).xyz; }
        s.alpha = max(l.rough * l.rough, t.least);
        ns = l.ns;
    }
    if (GLOWS && p.front && s.glass <= 0. && mats[m.mat].water == NONE) {
        for (uint i = 0u; i < glow_word(17u); i++) {
            Made c = char_on(glow_word(18u) + 8u + i * CHAR_WORDS, p.at, ns, char_stuff(m.mat, uv), s.color, sqrt(s.alpha), s.metal, t.bounced > 0u);
            if (!c.some) { continue; }
            s.color = c.color;
            s.metal = c.metal;
            s.shine *= c.dull;
            s.alpha = max(c.rough * c.rough, t.least);
            p.emit += c.glow;
            ns = c.n;
        }
    }
    // Near an edge the smooth side can face away from the eye, which sees it all the same.
    float c = -dot(ns, t.d);
    if (c < 0.01) { ns = unit(ns - t.d * (0.01 - c)); }
    p.ns = ns;
    Frame e = frame(ns);
    p.a = e.a;
    p.b = e.b;
    p.lift = p.at;
    if (!flat_ && p.front) {
        // Hanika 2021: up to the planes of its corners, each as near as the point is to it.
        vec3 up = (p.at - na * min(dot(p.at - tri.a, na), 0.)) * w + (p.at - nb * min(dot(p.at - tri.b, nb), 0.)) * m.u + (p.at - nc * min(dot(p.at - tri.c, nc), 0.)) * m.v - p.at;
        // No further than a round thing's side is from its flat: at a sharp corner it would be in what is beside it.
        float most_ = 0.1 * max(length(e1), max(length(e2), length(e2 - e1)));
        p.lift = p.at + up * min(most_ / max(length(up), 1e-9), 1.);
    }
}

Tri ways_by(uint inst, vec3 r0, vec3 r1, vec3 r2, uint at, uvec3 k);
Tri ways_then(uint inst, uvec3 k, uint moment, bool runs);
/// The ways its corners face, in the world, at the path's moment.
/// `runs`: they say which way hair goes on a strip, not which way that faces.
Tri ways_now(uint inst, uint face, uvec3 k, bool runs) {
    if (!GOING || (insts[inst].id.w >> 8u) == 0u) { return ways_by(inst, insts[inst].m0.xyz, insts[inst].m1.xyz, insts[inst].m2.xyz, geos[insts[inst].id.x].normal, k); }
    vec2 m = moment_now();
    return between(ways_then(inst, k, to_uint(m.x), runs), ways_then(inst, k, to_uint(m.x) + 1u, runs), m.y);
}

Tri ways_then(uint inst, uvec3 k, uint moment, bool runs) {
    uint at = moment_of(insts[inst].id.w >> 8u, moment);
    Tri w = ways_by(inst, heap3(at), heap3(at + 4u), heap3(at + 8u), heap[at + 13u], k);
    if (runs) { return w; }
    Tri c = tri_then(inst, k, moment);
    vec3 n = unit(cross(c.b - c.a, c.c - c.a));
    return Tri(mix(n, w.a, bvec3(dot(w.a, n) > 0.02)), mix(n, w.b, bvec3(dot(w.b, n) > 0.02)), mix(n, w.c, bvec3(dot(w.c, n) > 0.02)));
}

Tri ways_by(uint inst, vec3 r0, vec3 r1, vec3 r2, uint at, uvec3 k) {
    // What turns a way is its place's inverse the other way round; how long that is does not matter, only its side.
    float q = mix(1., -1., (insts[inst].id.w & FLIPPED) != 0u);
    vec3 c0 = cross(r1, r2) * q;
    vec3 c1 = cross(r2, r0) * q;
    vec3 c2 = cross(r0, r1) * q;
    vec3 a = heap3(at + k.x * 3u);
    vec3 b = heap3(at + k.y * 3u);
    vec3 c = heap3(at + k.z * 3u);
    return Tri(
        unit(vec3(dot(c0, a), dot(c1, a), dot(c2, a))),
        unit(vec3(dot(c0, b), dot(c1, b), dot(c2, b))),
        unit(vec3(dot(c0, c), dot(c1, c), dot(c2, c)))
    );
}

// ------------------------------------------------------------------ light met on the way

float weigh(float a, float b) { float x = a * a; float y = b * b; return mix(0., x / (x + y), x + y > 0.); }

/// How much of a light that is met is counted: all of it where none was aimed for, its share where some was.
float share(float chance_) {
    if (!is(LAST)) { return 1.; }
    if (is(THROUGH)) { return mix(0., 1., has(CAUSTICS)); }
    return weigh(t.last_pdf, chance_);
}

void weigh_last() { weigh_lights(t.last_p, vec4(t.last_n, mix(0., 1., is(LAST_N)))); }

void lit(vec3 l0) {
    vec3 l = t.keep * l0;
    brought.light += mix(l, dimmed(l, limit()), bvec3(t.bounced > 1u || (t.bounced == 1u && is(THROUGH))));
}

/// Each lamp met on the way before `far`.
void lamps_met(float far) {
    bool eye = is(EYE);
    if (eye && !has(LIT_SEEN)) { return; }
    bool known = false;
    vec3 found = vec3(0.);
    for (uint i = 0u; i < count(); i++) {
        if ((lamps[i].flags & GHOST) != 0u || (eye && ((lamps[i].flags & LAMP_SEEN) == 0u))) { continue; }
        Lamp l = lamps[i];
        float d = meets(l, t.o, t.d);
        // The sun is behind everything there is.
        if (d < 0. || (d >= far && far < FAR)) { continue; }
        float c = 0.;
        if (is(LAST) && !is(THROUGH)) {
            if (!known) { weigh_last(); known = true; }
            c = odds[i] * chance(l, t.o, t.d, d);
        }
        float b = beam(l, t.d);
        if (l.kind == RECT || l.kind == DISC) { b = face(l, t.o + t.d * d - l.at); }
        found += l.glow * (b * share(c));
    }
    lit(found);
}

/// The eye's ray that met nothing: what is behind shows, stained by any glass on the way.
void behind() {
    if (has(SEE_WORLD)) { brought.light += t.keep * see_behind(t.d); } else {
        float least = min(t.keep.x, min(t.keep.y, t.keep.z));
        brought.clear += least / max(t.veil, 1e-4);
        brought.veil += least;
        brought.light += (t.keep - least) * S.behind;
    }
    if (!is(TOLD)) { brought.color += t.keep; }
}

// ------------------------------------------------------------------ one step

/// Of a path under a surface: what is left, how far each colour goes, what each turn leaves, and what its matte part gives back.
vec3 under_keep = vec3(0.);
vec3 under_color = vec3(0.);
vec3 under_back = vec3(0.);
uint under_mat = 0u;
float under_soft = 0.;
/// Where it went in, and how far a picture bends the surface there.
vec3 under_from = vec3(0.);
vec3 under_lean = vec3(0.);
uint under_step = 0u;
/// Whether it went in at the front, and how many more sheets of its own it is under than the one it came by.
bool under_front = false;
uint under_more = 0u;
/// Which of the shadow floor's lights is looked for.
uint shade_of = 0u;
/// Of a strand: which of its lights is looked for, how many are aimed for, and whether what they bring has its limit.
uint comb_turn = 0u;
uint comb_aims = 0u;
bool comb_dims = false;
/// Matte places a scout tells of.
struct Place { vec3 at; vec3 n; vec3 lift; uvec2 inside; };
Place[4] places = {};
uint told = 0u;
bool scouts = false;

/// The light others found to fall on a matte place, when the pool has it and this path is not so near that a patch
/// of it would show; tells of the place where places are asked for.
vec4 known() {
    if (!has(POOL) || t.apart < pool_wide(p.at) * 1.5) { return vec4(0.); }
    if (scouts && told < 4u) {
        places[told] = Place(p.at, p.ns, p.lift, t.inside);
        told += 1u;
    }
    vec2 u = two();
    return pool_at(p.at, p.ns, u);
}

/// Sends the path on from a point the way it bounced. `aims`: lights were aimed for here.
void sent(Bounce b, bool aims, bool clear) {
    vec3 way = wide(b.way);
    // A smooth side can send light into a flat face it should leave by: it leaves it all the same.
    float slant_ = dot(way, p.ng);
    bool on = b.way.z > 0.;
    float pdf = b.pdf;
    // On what is smooth over its flats, lights are found by aiming alone where the two do not agree.
    bool round = on && p.wide > 0.;
    if (round && (slant_ <= 0. || dot(way, p.nv) <= 0.)) { pdf = min(pdf, 1e-6); }
    if (on != (slant_ > 0.)) {
        way = unit(way - p.ng * (2. * slant_));
        if (!round) { pdf = 0.; }
    }
    t.keep *= b.keep;
    if (!(b.glass && !on)) { t.flags &= ~PAST; }
    if (!on && !s.thin && b.glass) {
        if (p.front) { t.inside = glass_in(t.inside, p.mat); } else { t.inside = glass_out(t.inside, p.mat); }
    }
    if (b.glass && clear) {
        // Still the same look, or the same aim, gone on through it.
        // Past a flat pane that finds what aiming does, and they share it. In one sum, with no branch on what is read of the
        // material: one driver (lavapipe) goes wrong there, and light through every glass was counted twice.
        bool bends = on || (mats[p.mat].flags & PANE) == 0u;
        t.flags = (t.flags & ~THROUGH) | mix(0u, THROUGH, is(LAST) && (bends || is(THROUGH)));
        if (on) { t.flags &= ~EYE; }
    } else {
        t.flags &= ~(EYE | THROUGH | LAST | LAST_N);
        // A mirror's way: nothing else could have found what is there.
        if (aims && pdf > 0. && (on || !b.glass)) {
            t.flags |= LAST | mix(LAST_N, 0u, s.glass > 0. || s.over > 0.);
            t.last_p = p.at;
            t.last_n = p.nv;
            t.last_pdf = pdf;
        }
        t.bounced += 1u;
        // A shine seen in a matte thing is blurred: sharp, it would be a speck.
        t.least = max(t.least, mix(b.alpha * 0.5, 0.12, b.alpha >= 1.));
        t.parting = max(t.parting, b.alpha);
    }
    t.o = start(way);
    t.d = way;
}

/// How thick a hair is that is painted on a strip, metres.
const float PAINTED = 45e-6;
/// The hair a strip shows where it was met: it goes the way it is painted, round as the strip is, and which part of its width
/// was met no picture is fine enough to say.
Shade strip_at(Met m, vec3 d) {
    uint geo = insts[m.inst].id.x;
    uvec3 k = corners_of(m.inst, m.face);
    Tri tri = tri_now(m.inst, m.face);
    vec3 e1 = tri.b - tri.a;
    vec3 e2 = tri.c - tri.a;
    Uvs uvs = uvs_of(geo, k);
    float w = 1. - m.u - m.v;
    vec2 uv = uvs.a * w + uvs.b * m.u + uvs.c * m.v;
    vec3 dyed = vec3(1.);
    if ((mats[m.mat].flags & (TINT | OTHER)) != 0u) { dyed = marks_at(m).xyz; }
    Read got = made_of(m.mat, uv, Grained(false, vec2(0.), mat2(1.)), dyed, 1.5, 0., FAR);
    Tri q = ways_now(m.inst, m.face, k, true);
    vec3 down = unit(q.a * w + q.b * m.u + q.c * m.v);
    vec2 d1 = uvs.b - uvs.a;
    vec2 d2 = uvs.c - uvs.a;
    float det = d1.x * d2.y - d2.x * d1.y;
    // Its picture's way across.
    vec3 a = vec3(0.);
    if (abs(det) > 1e-20) { a = unit((e1 * d2.y - e2 * d1.y) * sign(det)); }
    a = unit(a - down * dot(a, down));
    float x = 0.;
    if (mats[m.mat].pics.y != NONE) { x = clamp(pic(mats[m.mat].pics.y, uv, false).z * 2. - 1., -1., 1.); }
    vec3 way = unit(a * x + down * sqrt(1. - x * x));
    lies(hair_at(2u) + mats[m.mat].strips * KIND, clamp(got.s.color, vec3(0.003), vec3(0.95)), way, clamp(one() * 2. - 1., -0.999, 0.999), PAINTED, tri.a + e1 * m.u + e2 * m.v, d);
    return Shade(got.s.color, emits(m.mat, uv));
}
/// A hair met, `hs`: what it shows by itself, before its light is aimed for.
void comb(Shade l, vec3 d) {
    p.at = hs.at;
    comb_dims = t.bounced > 0u;
    vec3 c = l.color * t.keep;
    if (most(l.glow) > 0.) {
        vec3 g = t.keep * l.glow;
        brought.light += mix(g, dimmed(g, limit()), bvec3(comb_dims));
        if (is(EYE)) {
            brought.glow += g / max(most(l.glow), 1.);
            c = min(c + t.keep * min(l.glow, vec3(1.)), vec3(1.));
        }
    }
    if (!is(TOLD)) {
        t.flags |= TOLD;
        brought.color += c;
        brought.normal += hs.b * t.tells;
        brought.hair += eye_along(hs.a, d) * t.tells;
    }
    comb_turn = 0u;
    comb_aims = mix(1u, 2u, is(EYE));
    what = COMB;
}

/// What a step does once its light has been aimed for.
const uint END = 0u;
const uint ON = 1u;
const uint EVENLY = 2u;
const uint LOOK = 3u;
const uint COMBS = 4u;

vec3 bent_much = vec3(0.);
/// What of the lamp aimed for gets to a place under the clear of an eye, but for what is in its way outside, in `bent_much`; false where none
/// of the clear is over the place, and light comes to it as to any other.
bool through_lens(Aim a, vec3 v) {
    uint m = innermost(t.inside) - 1u;
    float ior = mats[m].ior;
    bool endless = a.far >= FAR;
    float far = mix(a.far, 1., endless);
    vec3 from = off(p.at, p.ng);
    bent_much = vec3(0.);
    ray_in.way = unit(a.way + p.ng * (1. - min(dot(a.way, p.ng), 0.)));
    uint is_ = bent_to(from, a.way * far, endless, ior, 16);
    if (is_ != BENT_THERE) { return is_ == BENT_NOWHERE; }
    Bent b = ray_in;
    vec3 l = near(b.way);
    float side = dot(b.way, p.nv);
    if (l.z <= 0. || side <= 0.) { return true; }
    vec3 q = answer(s, sh, v, l).f * min(2. * side / l.z, 1.);
    // What an animal's eye sends back goes to where it came from, within a few degrees.
    if (s.metal > 0.5 && mats[m].back != 0u) {
        const float broad = 0.040;
        float away = 2. * (1. - clamp(dot(l, v), -1., 1.)) / (broad * broad);
        if (away < 24.) { q += unpackUnorm4x8(mats[m].back).xyz * (exp(-0.5 * away) / (2. * PI * broad * broad)); }
    }
    if (most(q) <= 0. || lens_met(from, b.way, b.far * 0.9998, true).ok) { return true; }
    // How much of the lamp's own spread is left of it inside: two ways beside this one, bent too.
    const float step_ = 0.004;
    Frame e = frame(a.way);
    vec3 turned[2];
    for (int k = 0; k < 2; k++) {
        ray_in = b;
        if (bent_to(from, unit(a.way + mix(e.a, e.b, bvec3(k == 1)) * step_) * far, endless, ior, 3) != BENT_THERE) { return true; }
        turned[k] = (ray_in.way - b.way) / step_;
    }
    ray_in = b;
    float spread = min(length(cross(turned[0], turned[1])), 8.);
    bent_much = q * a.glow * (spread * (1. - fresnel(dot(b.way, b.n), ior)) * mats[m].glass / a.pdf);
    return true;
}

void step() {
    vec3 o = t.o;
    vec3 d = t.d;
    float far = FAR;
    uint kind = mix(ALL, EYES, is(EYE));
    uint pick_k = 0u;
    vec3 reach = vec3(1.);
    if (what == WALK) {
        if (t.depth >= S.depth) { what = REST; return; }
        t.depth += 1u;
    }
    if (what == WANDER) {
        // One colour chooses how far; the others are weighed against it.
        vec3 c = under_color;
        reach = under_soft * (0.25 + 0.75 * c) / (1.9 - c + 3.5 * (c - 0.8) * (c - 0.8));
        vec2 u = two();
        float pick = one() * (under_keep.x + under_keep.y + under_keep.z);
        pick_k = 2u;
        if (pick < under_keep.x) { pick_k = 0u; } else if (pick - under_keep.x < under_keep.y) { pick_k = 1u; }
        far = -log(max(1. - u.x, 1e-7)) * reach[pick_k];
        kind = OWN;
    }
    Met hit = Met(false, FAR, 0., 0., 0u, 0u, 0u);
    if (HAIRY) { past_hair = what == WALK && is(COMBED); }
    if (what <= WANDER) { hit = met(o, d, far, kind, under_mat); }

    // What is aimed for from, and what comes after.
    uint after = END;
    bool aims = false;
    vec4 aim_n = vec4(0.);
    vec3 v = vec3(0., 0., 1.);
    bool clear = false;
    bool dims = false;
    bool under_lens = false;
    vec3 colored = vec3(1.);
    bool wanders = false;
    vec3 under_part = vec3(0.);
    float often = 0.;

    if (what == WALK) {
        float gone = hit.t;
        uint in_ = innermost(t.inside);
        bool murky = false;
        if (in_ != 0u && mats[in_ - 1u].water != NONE) {
            float per = f(mats[in_ - 1u].water + 10u);
            if (per > 0.) {
                float go = -log(max(1. - one(), 1e-7)) / per;
                if (go < gone) {
                    // Met by what is in the water: as a matte thing that lies there, open to above.
                    murky = true;
                    gone = go;
                    t.keep *= exp(-mats[in_ - 1u].absorb * go) * f3(mats[in_ - 1u].water + 7u);
                    flat_at(o + d * go, vec3(0., 0., 1.), o + d * go, vec3(1.));
                    if (!is(TOLD)) {
                        t.flags |= TOLD;
                        brought.color += t.keep;
                        brought.normal += p.ns * t.tells;
                    }
                    t.flags &= ~PAST;
                }
            }
        }
        // Glass takes its colour from how far light went in it.
        if (in_ != 0u && hit.ok && !murky) { t.keep *= exp(-mats[in_ - 1u].absorb * gone); }
        bool floor_ = !murky && has(CATCH) && d.z < 0. && o.z > S.catch_z && (S.catch_z - o.z) / d.z < gone;
        if (floor_) { gone = (S.catch_z - o.z) / d.z; }
        // Hair before all that. What comes from a hair goes past the others, with what they leave of it.
        Meets strand = {};
        if (HAIRY && !murky) {
            if (is(COMBED)) {
                t.keep *= exp(hair_many(o, d, gone, one(), 0.) * t.combed);
                t.flags &= ~COMBED;
            } else {
                strand = hair_first(o, d, gone);
                if (strand.ok) { gone = strand.t; floor_ = false; }
            }
        }
        if (!murky) {
            t.apart += t.parting * min(gone, 1e30);
            t.gone += min(gone, 1e30);
        }
        if (WIDE && S.far != NONE && is(EYE) && in_ == 0u) {
            vec4 w = far_along(o, d, gone);
            brought.air += t.keep * w.xyz;
            t.keep *= w.w;
            t.veil *= w.w;
        }
        float hides = 1.;
        if (GLOWS && in_ == 0u) { hides = glow_met(o, d, gone); }
        if (AIRY && has(AIR_READY) && in_ == 0u) { air_met(gone); }
        if (GLOWS) {
            t.keep *= hides;
            t.veil *= hides;
        }
        if (!murky) { lamps_met(gone); }
        if (murky) {
            v = near(-d);
            aims = true;
            dims = true;
            after = EVENLY;
        } else if (HAIRY && strand.ok) {
            if (is(FIRST)) { brought.subject = 1.; t.flags &= ~FIRST; }
            comb(strand_at(strand, o + d * gone, d), d);
        } else if (floor_) {
            vec3 at = o + d * gone;
            if (is(EYE) || (is(PAST) && !has(SEE_WORLD))) {
                flat_at(at, vec3(0., 0., 1.), at, vec3(1.));
                what = SHADE;
                shade_of = 0u;
            } else {
                // To the rest it is a grey floor.
                flat_at(at, vec3(0., 0., 1.), at, vec3(S.catch_color));
                vec4 l = known();
                if (l.w > 0.) {
                    brought.light += t.keep * l.xyz * S.catch_color;
                    what = REST;
                    return;
                }
                v = near(-d);
                aims = true;
                dims = true;
                after = EVENLY;
                colored = s.color;
            }
        } else if (!hit.ok) {
            what = REST;
            if (is(EYE) || (is(PAST) && !has(SEE_WORLD))) { behind(); return; }
            // An even world is aimed for by none, so all that find it bring it, past glass too.
            float w = 1.;
            if (!(is(LAST) && has(EVEN))) {
                if (is(LAST) && !is(THROUGH)) {
                    weigh_last();
                    w = share(odds[count() + glows()] * world_chance(d));
                } else { w = share(0.); }
            } else if (HAIRY && t.last_pdf <= 0.) {
                // A hair has it already.
                w = 0.;
            }
            lit(see_world(d) * w);
            return;
        } else if (HAIRY && mats[hit.mat].strips != NONE) {
            // A strip of hair is lit as the hair it shows.
            if (is(FIRST)) { brought.subject = mix(0., 1., (insts[hit.inst].id.w & SUBJECT) != 0u); t.flags &= ~FIRST; }
            comb(strip_at(hit, d), d);
        } else {
            meet(hit, breadth(t.gone) + t.apart);
            uint flags = insts[hit.inst].id.w;
            if (is(FIRST)) { brought.subject = mix(0., 1., (flags & SUBJECT) != 0u); t.flags &= ~FIRST; }
            // How much of what the eye meets here is this.
            float shows = 1.;
            if (is(EYE) && mats[p.mat].over > 0.) {
                float a = there_on(hit, uv_at(hit), breadth(hit.t), dot(p.ng, d));
                if (a < 1.) {
                    Way past = t;
                    past.o = start(d);
                    past.d = d;
                    past.keep *= 1. - a;
                    past.tells *= 1. - a;
                    put_off(past, aside(r, 2u));
                    t.tells *= a;
                    shows = a;
                }
            }
            // All the light of it that is there, and then either itself or what is behind it: no step of a way.
            if (is(EYE) && sheds(p.mat)) {
                float a = there_on(hit, uv_at(hit), breadth(hit.t), 1.);
                lit(p.emit * a);
                brought.glow += t.keep * p.emit * (a / max(most(p.emit), 1.));
                p.emit = vec3(0.);
                if (a < 1. && one() >= a) { t.depth -= 1u; t.o = start(d); return; }
            }
            v = near(-d);
            if (most(p.emit) > 0.) {
                float w = 1.;
                uint g = mats[p.mat].group;
                if (g != NONE) {
                    if (is(LAST) && !is(THROUGH)) {
                        weigh_last();
                        w = share(group_chance(g, distance(p.at, t.last_p), dot(d, p.ng)) * shrunk(p.inst, p.face, tri_now(p.inst, p.face)));
                    } else { w = share(0.); }
                }
                lit(p.emit * (w * shows));
                if (is(EYE)) { brought.glow += t.keep * p.emit * (shows / max(most(p.emit), 1.)); }
            }
            if (shows < 1.) {
                // From here on it is a cloth seen: what is behind it is the other path's.
                t.keep *= shows;
                t.flags &= ~PAST;
            }
            // Glass the eye looks through: nothing is aimed for, so what is behind it is as it is bent.
            clear = s.glass > 0. && (s.alpha < 0.1 || is(THROUGH) || (is(LAST) && !has(CAUSTICS)));
            if (!is(TOLD) && !(clear && s.glass > 0.5)) {
                t.flags |= TOLD;
                vec3 c = min(s.color * (1. - s.coat * 0.04) + s.shine, vec3(1.));
                if (most(p.emit) > 0.) { c = min(p.emit, vec3(1.)); }
                brought.color += t.keep * c;
                brought.normal += p.ns * t.tells;
                brought.dull += sqrt(s.alpha) * t.tells;
            }
            sh = shares(s, max(v.z, 1e-4));
            float soft = p.soft;
            // What falls on its matte part is known already, from others that came here: only its shine goes on.
            if (!is(EYE) && p.front && soft <= 0. && mats[p.mat].over <= 0. && most(sh.matte) > 0.) {
                vec4 l = known();
                if (l.w > 0.) {
                    brought.light += t.keep * l.xyz * sh.matte;
                    float rest = rest_of(s, sh);
                    float go = clamp(rest, 0.05, 1.);
                    if (rest <= 0. || one() >= go) { what = REST; return; }
                    t.keep /= go;
                    s.bare = true;
                    sh = shares(s, v.z);
                }
            }
            // Clear glass near the eye: what is behind it always, and what it mirrors far more often than it does.
            if (t.splits > 0u && t.parting <= 0. && s.glass >= 1. && s.alpha < MIRROR && s.coat <= 0.) {
                float back_ = split(s, v.z);
                t.splits -= 1u;
                if (back_ < 1.) {
                    Sampler main = r;
                    r = aside(r, 1u);
                    float tried = min(most(t.keep) * back_ * OFTEN, 1.);
                    if (one() < tried) {
                        Bounce b = bounce(s, sh, v, 0.5, vec2(0.), 0.);
                        if (b.ok) {
                            Way was = t;
                            t.keep *= back_ / tried;
                            t.flags |= TOLD | GLANCE;
                            sent(b, false, clear);
                            put_off(t, r);
                            t = was;
                        }
                    }
                    r = main;
                    Bounce b = bounce(s, sh, v, 0.5, vec2(0.), 1.);
                    if (!b.ok) { what = REST; return; }
                    t.keep *= 1. - back_;
                    sent(b, false, clear);
                    return;
                }
            }
            // Under a soft surface light wanders before it comes out again: its matte part is lit where that is, and only its shine here.
            if (soft > 0. && s.glass <= 0. && most(sh.matte) > 0.) {
                under_part = sh.matte;
                float rest = rest_of(s, sh);
                s.bare = true;
                sh = shares(s, v.z);
                often = mix(1., clamp(most(under_part) / (most(under_part) + rest), 0.1, 0.9), rest > 0.);
                wanders = true;
            }
            // Nor from inside glass, where every light is through a border that bends its way.
            aims = !is_mirror(s) && !((clear || !p.front) && s.glass >= 1.);
            uint lens = innermost(t.inside);
            under_lens = lens != 0u && !has(CAUSTICS) && (mats[lens - 1u].flags & LENS) != 0u;
            aim_n = mix(vec4(p.nv, 1.), vec4(0.), bvec4(s.glass > 0. || s.over > 0. || under_lens));
            dims = t.bounced > 0u;
            after = ON;
        }
    } else if (what == WANDER) {
        vec3 left = 1. - exp(-5.09406 * under_color + 2.61188 * under_color * under_color - 4.31805 * under_color * under_color * under_color);
        float sum = under_keep.x + under_keep.y + under_keep.z;
        vec3 chances = under_keep / sum;
        vec3 e = exp(-min(hit.t, far) / reach);
        if (!hit.ok) {
            float all = dot(chances, e / reach);
            under_keep *= left * e / reach / max(all, 1e-9);
            if (under_step > 8u) {
                float go = clamp(most(under_keep), 0.05, 1.);
                if (one() >= go) { what = REST; return; }
                under_keep /= go;
            }
            t.o += t.d * far;
            t.d = ball(two());
            under_step += 1u;
            if (under_step >= 96u) { what = REST; }
            return;
        }
        under_keep *= e / max(dot(chances, e), 1e-9);
        Tri tri = tri_now(hit.inst, hit.face);
        vec3 face = unit(cross(tri.b - tri.a, tri.c - tri.a));
        vec3 at = tri.a + (tri.b - tri.a) * hit.u + (tri.c - tri.a) * hit.v;
        // A bent arm's skin lies within itself: in through a second sheet, and out through it again, is not out of the arm.
        bool goes = (dot(face, d) > 0.) == under_front;
        if (hit.mat == under_mat && (!goes || under_more > 0u)) {
            under_more = mix(under_more + 1u, under_more - 1u, goes);
            t.o = off(at, mix(face, -face, bvec3(dot(face, d) < 0.)));
            under_step += 1u;
            if (under_step >= 96u) { what = REST; }
            return;
        }
        if (hit.mat != under_mat) {
            // It has the color of where it comes out.
            vec3 own = mats[hit.mat].color;
            if (mats[hit.mat].pics.x != NONE) { own *= pic(mats[hit.mat].pics.x, uv_at(hit), true).xyz; }
            under_keep *= min(own / under_color, vec3(8.));
        }
        uvec3 k = corners_of(hit.inst, hit.face);
        float w = 1. - hit.u - hit.v;
        vec3 n = face;
        if (geos[insts[hit.inst].id.x].normal != NONE) {
            Tri q = ways_now(hit.inst, hit.face, k, false);
            n = unit(mix(face, q.a, bvec3(dot(q.a, face) > 0.02)) * w + mix(face, q.b, bvec3(dot(q.b, face) > 0.02)) * hit.u + mix(face, q.c, bvec3(dot(q.c, face) > 0.02)) * hit.v);
        }
        // Out is the way it goes through the face, whatever its smooth side leans to: a bent elbow's leans far.
        if ((dot(face, d) < 0.) != (dot(face, n) < 0.)) { n = -n; }
        // The lines of a face and a palm are in its picture: near where it went in it comes out leaning as they do there.
        vec3 leant = unit(n + under_lean * exp(-length(at - under_from) / under_soft));
        if (dot(leant, n) > 0.1) { n = leant; }
        // Its colour is in what it gives back; what comes out has it from the way it went.
        t.keep *= under_back * under_keep;
        t.flags &= ~PAST;
        flat_at(at, n, at, vec3(1.));
        // It starts off the face it came out of, by that one's own way: by a smooth side that leans it would start under it.
        p.ng = mix(face, -face, bvec3(dot(face, d) < 0.));
        p.wide = max(length(tri.b - tri.a), max(length(tri.c - tri.a), length(tri.c - tri.b)));
        aims = true;
        after = EVENLY;
    } else if (what == FALL) {
        aims = true;
        dims = true;
        after = EVENLY;
    }

    // The light on the shadow floor, as it is and with nothing on it: two lights, and an even world.
    if (what == SHADE) { after = LOOK; aims = true; aim_n = vec4(p.ng, 1.); }
    if (after == EVENLY) { sh = shares(s, max(v.z, 1e-4)); aim_n = vec4(p.ns, 1.); }
    // A strand's: one or two aimed for, and a world that is the same all round, which is aimed for by none.
    bool all_round = false;
    if (HAIRY && what == COMB) { after = COMBS; aims = true; dims = comb_dims; all_round = comb_turn >= comb_aims; }

    // ---- one light aimed for, whoever asks
    vec3 from_ = vec3(0.);
    vec3 way = vec3(0.);
    float reaches = 0.;
    vec3 to_ = vec3(0.);
    bool led = false;
    vec3 much = vec3(0.);
    float sole = 1.;
    if (aims) {
        if (!all_round) { weigh_lights(p.at, aim_n); }
        if (after == LOOK && shade_of == 2u) {
            way = cosine(two());
            reaches = FAR;
            much = vec3(2. * lum(S.world_even) * PI);
        } else if (HAIRY && all_round) {
            way = ball(two());
            vec2 side = two();
            reaches = FAR;
            much = strand_answer(way, hair_many(p.at, way, FAR, side.x, hs.wide), side.y) * S.world_even * (4. * PI);
            from_ = p.at + way * (2. * hs.wide);
        } else {
            float pick = one();
            vec2 u = two();
            vec2 side = vec2(0.);
            if (HAIRY && after == COMBS) { side = two(); }
            Aim a = aim_at(p.at, pick, u);
            if (a.ok) {
                way = a.way;
                reaches = mix(a.far * 0.9998, FAR, a.far >= FAR);
                if (after == LOOK) {
                    // What is lit by its own glow is no shadow: only lamps and the world count.
                    if (!a.on && way.z > 0.) { much = vec3(lum(a.glow) * way.z / a.pdf); }
                } else if (HAIRY && after == COMBS) {
                    vec3 q = strand_answer(way, hair_many(p.at, way, reaches, side.x, hs.wide), side.y);
                    if (most(q) > 1e-6) { much = q * a.glow * (mix(1., 0.5, is(EYE)) / a.pdf); }
                    from_ = p.at + way * (2. * hs.wide);
                } else if (under_lens && through_lens(a, v)) {
                    much = bent_much;
                    from_ = off(ray_in.at, ray_in.n);
                    to_ = ray_in.out_;
                    if (a.far < FAR) { reaches = length(p.at + way * a.far - ray_in.at) * 0.9998; }
                    led = true;
                } else {
                    vec3 l = near(way);
                    float slant_ = dot(way, p.nv);
                    // Light must be on the side the thing itself is, whatever its picture says; what comes through rough
                    // glass comes from so few ways that it is left to the path that goes on through it.
                    if (l.z * slant_ > 0. && (l.z > 0. || s.over > 0.)) {
                        Answer q = answer(s, sh, v, l);
                        // What a picture turns to it goes out with the thing's own last light, not at a line.
                        much = q.f * a.glow * (min(2. * slant_ / l.z, 1.) / a.pdf);
                        // What a path finds past glass is not counted, so this has no other to share with.
                        if (!(a.sole || (a.deep > 0. && !GLOWS && !has(AIR_READY)))) { sole = weigh(a.pdf, mix(q.pdf, q.pdf / a.deep, a.deep > 0.)); }
                        from_ = mix(off(p.at, -p.ng), off(p.lift + p.ng * (p.wide * max(-dot(way, p.ng), 0.)), p.ng), bvec3(slant_ > 0.));
                        // From where it was lifted to, the lamp is nearer than from the point itself, and in a way a little
                        // other: a glowing thing would be in its own light.
                        vec3 left = p.at + way * a.far - from_;
                        if (a.far < FAR && dot(left, way) > 0.) { reaches = length(left) * 0.9998; to_ = left / length(left); led = true; }
                    }
                }
            }
        }
        if (after == LOOK) { from_ = off(p.at, p.ng); }
        if (most(much) > 0.) {
            if (HAIRY) { past_hair = after == COMBS; }
            if (!led) { to_ = way; }
            Open lets = unblocked(from_, to_, reaches, has(CAUSTICS) && after != LOOK);
            if (HAIRY && after != COMBS && most(lets.left) > 0.) { lets.left *= hair_shade(from_, to_, reaches); }
            if (AIRY && most(lets.left) > 0. && has(HAZE) && !all_round) { lets.left *= air_lets(mix(from_, p.at, bvec3(after == COMBS)), to_, reaches); }
            if (after == LOOK) {
                brought.shade += vec2(much.x * lum(lets.left), much.x) * lum(t.keep);
            } else {
                vec3 l = t.keep * much * lets.left * mix(sole, 1., lets.glass);
                brought.light += mix(l, dimmed(l, limit()), bvec3(dims));
            }
        }
    }

    // ---- and the way on
    if (after == LOOK) {
        shade_of += 1u;
        if ((shade_of == 2u && !(has(EVEN) && most(S.world_even) > 0.)) || shade_of > 2u) {
            behind();
            what = REST;
        }
        return;
    }
    if (HAIRY && after == COMBS) {
        comb_turn += 1u;
        if (comb_turn < comb_aims || (comb_turn == comb_aims && has(EVEN) && most(S.world_even) > 0.)) { return; }
        if (comb_dims) { what = REST; return; }
        float pick = one();
        vec2 u = two();
        Onward b = strand_bounce(pick, vec3(u, one()));
        t.keep *= b.keep;
        t.flags = (t.flags & ~(EYE | PAST | THROUGH | LAST_N)) | LAST | COMBED | SHORT;
        t.last_p = p.at;
        t.last_pdf = 0.;
        t.combed = goes_on(hs.kind, hs.dark) - 1.;
        t.bounced += 1u;
        t.least = max(t.least, 0.25);
        t.parting = 1.;
        t.o = p.at + b.way * (2.5 * hs.wide);
        t.d = b.way;
        what = mix(REST, WALK, most(t.keep) > 1e-3);
        return;
    }
    if (after == EVENLY) {
        vec3 w = cosine(two());
        t.keep *= colored;
        t.o = off(p.at, p.ng);
        t.d = wide(w);
        // What smooth sides send into the flat finds lights by aiming alone, as in `sent`.
        float slant_ = dot(t.d, p.ng);
        if (slant_ <= 0.) { t.d -= p.ng * 2. * slant_; }
        t.last_p = p.at;
        t.last_n = p.ns;
        t.last_pdf = mix(1e-6, w.z * OVER_PI, slant_ > 0.);
        t.flags = (t.flags & ~(EYE | THROUGH)) | LAST | LAST_N;
        t.least = 0.25;
        t.parting = 1.;
        if (what != FALL) { t.bounced += 1u; }
        // The floor has no luck to play for: it goes on until it has gone far enough.
        bool plays = what == WANDER;
        what = WALK;
        if (!plays) { return; }
    }
    if (after == ON) {
        float pick = one();
        vec2 u = two();
        float side = one();
        if (wanders) {
            if (pick < often) {
                // Its way in, and all it is to know until it is out again.
                under_color = clamp(s.color, vec3(0.002), vec3(0.995));
                under_back = under_part / often / max(s.color, vec3(1e-4));
                under_keep = vec3(1.);
                under_mat = p.mat;
                under_soft = p.soft;
                under_from = p.at;
                // Light that went under does not come out square to the wall of a crease: less of a steep lean than of a slight one.
                under_lean = p.ns - p.nv;
                under_lean /= 1. + length(under_lean);
                under_step = 0u;
                under_front = p.front;
                under_more = 0u;
                t.d = wide(-cosine(two()));
                // By the wall of a crease in its picture some ways in lead out of the skin itself: a walk that began so would be lost.
                t.d -= p.ng * 2. * max(dot(t.d, p.ng), 0.);
                t.o = off(p.at, -p.ng);
                what = WANDER;
                return;
            }
            pick = (pick - often) / (1. - often);
            t.keep /= 1. - often;
        }
        Bounce b = bounce(s, sh, v, pick, u, side);
        if (!b.ok) { what = REST; return; }
        sent(b, aims, clear);
    }
    if (t.depth > 4u) {
        float go = clamp(most(t.keep), 0.02, 0.95);
        if (one() >= go) { what = REST; return; }
        t.keep /= go;
    }
}
