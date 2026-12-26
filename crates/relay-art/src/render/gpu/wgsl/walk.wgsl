// One path of light, from the eye back to what lit it (trace.rs), as steps of one loop: each step follows one ray,
// deals with what it met, aims for one light and chooses the way on. So all that a path can be doing (going on,
// wandering under skin, looking what light falls on the shadow floor) shares one place where rays are followed and
// one where lights are aimed for, and a new kind of thing to meet is a case here and no loop of its own.

/// What of all paths a ray sees.
const ALL = 0u;
const EYES = 1u;
/// Only what is made of `t_mat`: light under a surface.
const OWN = 2u;

const MASK_ALL = 1u;
const MASK_SEEN = 2u;
const MASK_GOES = 4u;
const MASK_GOES_SEEN = 8u;
const SOLID = 1u;
const NO_OPAQUE = 2u;
const FIRST_IS_ENOUGH = 4u;

const SPLITS = 6u;
/// Clear glass is gone both ways, the mirrored one this much more often than its share, and counted for as much less.
const OFTEN = 8.;

// ------------------------------------------------------------------ rays

/// The triangle a query is at, as all else here calls it.
fn asked(inst: u32, geo_part: u32, prim: u32, far: f32, bary: vec2f) -> Met {
    let g = insts[inst].id.x;
    let face = face_of(g, geo_part, prim);
    let b = select(bary, bary.yx, (insts[inst].id.w & FLIPPED) != 0u);
    return Met(true, far, b.x, b.y, inst, face, mat_of(inst, g, face));
}

/// Whether a ray stops at a triangle it meets.
/// Strips of hair let by what comes from a hair: how much there is on its way is reckoned.
var<private> past_hair: bool;

fn stops(m: Met, d: vec3f, kind: u32, only: u32, pick: f32) -> bool {
    if kind == OWN {
        if m.mat == only || mats[m.mat].soft <= 0. { return m.mat == only; }
        let k = tri_now(m.inst, m.face);
        return dot(cross(k.b - k.a, k.c - k.a), d) > 0.;
    }
    if (mats[m.mat].flags & HOLES) == 0u { return true; }
    let hair = HAIRY && mats[m.mat].strips != NONE;
    if hair && past_hair { return false; }
    var s = 1.;
    if mats[m.mat].over > 0. { s = slant(m.inst, m.face, d); }
    let a = there_on(m, uv_at(m), breadth(m.t), s);
    // The eye sees thin cloth and what is behind it: nothing is left to chance.
    if kind == EYES && mats[m.mat].over > 0. && !hair { return a > 0.; }
    // Its own chance for each face, so two sheets of leaves do not fail together.
    return a >= 1. || a > fract(pick + part(tri_id(m.inst, m.face) * 0x9e3779b9u));
}

/// Where a ray meets a triangle (its way, and the two shares of the place on it); nought or less where it does not.
fn cut(k: Tri, o: vec3f, d: vec3f) -> vec3f {
    let e1 = k.b - k.a;
    let e2 = k.c - k.a;
    let q = cross(d, e2);
    let det = dot(e1, q);
    if det == 0. { return vec3f(-1.); }
    let s = (o - k.a) / det;
    let u = dot(s, q);
    let c = cross(s, e1);
    let v = dot(d, c);
    if !(u >= 0. && v >= 0. && u + v <= 1.) { return vec3f(-1.); }
    return vec3f(dot(e2, c), u, v);
}

// What goes about has a tree for each part of its time, of boxes that hold each triangle all through that part. They lie
// side by side, `goes_wide` apart, each in a place of its own; a ray is followed through that of its own moment alone,
// from where it goes into the box of all that goes about to where it leaves it, and so meets none of the others.
struct Aside { shift: vec3f, from_: f32, to: f32 }
fn aside_of(o: vec3f, d: vec3f, far: f32) -> Aside {
    let s = boxed(S.goes_lo, S.goes_hi, o, d, far);
    return Aside(vec3f(S.goes_wide * (moment_now().x + 1.), 0., 0.), s.x, s.y);
}

fn met(o: vec3f, d: vec3f, far: f32, kind: u32, only: u32) -> Met {
    var pick = 0.;
    if kind != OWN && has(ASKS) { pick = one(); }
    var best = Met(false, FAR, 0., 0., 0u, 0u, 0u);
    {
        var q: ray_query;
        rayQueryInitialize(&q, tlas, RayDesc(select(0u, NO_OPAQUE, kind == OWN), select(MASK_ALL, MASK_SEEN, kind == EYES), 0., min(far, 1e30), o, d));
        while rayQueryProceed(&q) {
            let c = rayQueryGetCandidateIntersection(&q);
            if c.kind != RAY_QUERY_INTERSECTION_TRIANGLE { continue; }
            if stops(asked(c.instance_custom_data, c.geometry_index, c.primitive_index, c.t, c.barycentrics), d, kind, only, pick) { rayQueryConfirmIntersection(&q); }
        }
        let c = rayQueryGetCommittedIntersection(&q);
        if c.kind != RAY_QUERY_INTERSECTION_NONE { best = asked(c.instance_custom_data, c.geometry_index, c.primitive_index, c.t, c.barycentrics); }
    }
    if GOING && has(TRIS_GO) {
        let by = aside_of(o, d, min(best.t, far));
        if by.to > by.from_ {
            var q: ray_query;
            rayQueryInitialize(&q, tlas, RayDesc(0u, select(MASK_GOES, MASK_GOES_SEEN, kind == EYES), by.from_, by.to, o + by.shift, d));
            while rayQueryProceed(&q) {
                let c = rayQueryGetCandidateIntersection(&q);
                if c.kind != RAY_QUERY_INTERSECTION_AABB { continue; }
                let at = cut(tri_now(c.instance_custom_data, c.primitive_index), o, d);
                // Of two as near, on the edge they share, the first of the mesh: boxes come in any order.
                let nearer = at.x < best.t || (at.x == best.t && best.inst == c.instance_custom_data && c.primitive_index < best.face);
                if !(at.x > 0. && nearer && at.x <= far) { continue; }
                let m = Met(true, at.x, at.y, at.z, c.instance_custom_data, c.primitive_index, mat_of(c.instance_custom_data, insts[c.instance_custom_data].id.x, c.primitive_index));
                if stops(m, d, kind, only, pick) {
                    best = m;
                    rayQueryGenerateIntersection(&q, clamp(at.x, by.from_, by.to));
                }
            }
        }
    }
    return best;
}

struct Open { left: vec3f, glass: bool }

var<private> open: Open;
/// What glass on the way takes, by how far light goes in it.
var<private> in_glass: vec3f;

/// A light's way through a triangle it meets; false when nothing of it is left.
fn passes(m: Met, d: vec3f, caustics: bool) -> bool {
    let mat = m.mat;
    if mats[mat].glass <= 0. && (mats[mat].flags & HOLES) == 0u { open.left = vec3f(0.); return false; }
    if HAIRY && past_hair && mats[mat].strips != NONE { return true; }
    let uv = uv_at(m);
    let lets_through = mats[mat].glass > 0. && !caustics;
    var lets = vec3f(0.);
    var s = 1.;
    if lets_through || mats[mat].over > 0. { s = slant(m.inst, m.face, d); }
    if lets_through {
        if (mats[mat].flags & PANE) == 0u { open.glass = true; }
        var once = fresnel(s, mats[mat].ior);
        var color = mats[mat].color;
        if mats[mat].pics.x != NONE { color = clamp(color * pic(mats[mat].pics.x, uv, true).xyz, vec3f(0.), vec3f(1.)); }
        if (mats[mat].flags & THIN) != 0u { once = 2. * once / (1. + once); } else {
            color = sqrt(color);
            in_glass += mats[mat].absorb * select(m.t, -m.t, s < 0.);
        }
        lets = color * ((1. - once) * mats[mat].glass);
    }
    let a = there_on(m, uv, 0.02, s);
    open.left *= 1. - a + a * lets;
    return most(open.left) > 1e-4;
}

/// What of a light gets from `o` along `d`, and whether glass was on the way.
fn unblocked(o: vec3f, d: vec3f, far: f32, caustics: bool) -> Open {
    if has(CATCH) && d.z < 0. && o.z > S.catch_z && (o.z - S.catch_z) / -d.z < far { return Open(vec3f(0.), false); }
    open = Open(vec3f(1.), false);
    in_glass = vec3f(0.);
    var stopped = false;
    {
        var q: ray_query;
        rayQueryInitialize(&q, tlas, RayDesc(FIRST_IS_ENOUGH, MASK_ALL, 0., min(far, 1e30), o, d));
        while rayQueryProceed(&q) {
            let c = rayQueryGetCandidateIntersection(&q);
            if c.kind != RAY_QUERY_INTERSECTION_TRIANGLE { continue; }
            if !passes(asked(c.instance_custom_data, c.geometry_index, c.primitive_index, c.t, c.barycentrics), d, caustics) {
                stopped = true;
                rayQueryTerminate(&q);
                break;
            }
        }
        if !stopped { stopped = rayQueryGetCommittedIntersection(&q).kind != RAY_QUERY_INTERSECTION_NONE; }
    }
    if GOING && has(TRIS_GO) && !stopped {
        let by = aside_of(o, d, far);
        if by.to > by.from_ {
            var q: ray_query;
            rayQueryInitialize(&q, tlas, RayDesc(FIRST_IS_ENOUGH, MASK_GOES, by.from_, by.to, o + by.shift, d));
            while rayQueryProceed(&q) {
                let c = rayQueryGetCandidateIntersection(&q);
                if c.kind != RAY_QUERY_INTERSECTION_AABB { continue; }
                let at = cut(tri_now(c.instance_custom_data, c.primitive_index), o, d);
                if !(at.x > 0. && at.x <= far) { continue; }
                if !passes(Met(true, at.x, at.y, at.z, c.instance_custom_data, c.primitive_index, mat_of(c.instance_custom_data, insts[c.instance_custom_data].id.x, c.primitive_index)), d, caustics) {
                    stopped = true;
                    rayQueryTerminate(&q);
                    break;
                }
            }
        }
    }
    if stopped { return Open(vec3f(0.), open.glass); }
    return Open(open.left * exp(-max(in_glass, vec3f(0.))), open.glass);
}

// ------------------------------------------------------------------ a path on its way

const EYE = 1u;
const PAST = 2u;
const FIRST = 4u;
const TOLD = 8u;
const THROUGH = 16u;
/// Lights were aimed for where it comes from, by odds that knew which way that place faces, or not.
const LAST = 32u;
const LAST_N = 64u;
/// It comes from a hair, and what others leave of it is still to be told; and what it finds is little.
const COMBED = 128u;
const SHORT = 256u;
/// Clear glass before the eye threw it back.
const GLANCE = 512u;

struct Way {
    o: vec3f, d: vec3f, keep: vec3f,
    /// The glass it is in, innermost last, sixteen bits each, one more than its material.
    inside: vec2u,
    flags: u32,
    last_p: vec3f, last_n: vec3f, last_pdf: f32,
    least: f32, apart: f32, parting: f32, veil: f32,
    depth: u32, bounced: u32, splits: u32,
    /// How far it has come from the eye.
    gone: f32,
    /// How much of what it says of the way a surface faces counts: cloth and what is behind it share a pixel.
    tells: f32,
    /// What each hair on its way leaves of it, as a power.
    combed: vec3f,
}

/// What a sample found: all of it adds up, whatever number of ways it went.
struct Seen {
    light: vec3f, clear: f32,
    color: vec3f, veil: f32,
    normal: vec3f, subject: f32,
    glow: vec3f, shade: vec2f,
    /// And how dull it is: its roughness.
    air: vec3f, dull: f32,
    /// Of hair the way it goes in the picture, twice as far round (eye.rs, `Eye::along`).
    hair: vec2f,
}

const REST = 0u;
const WALK = 1u;
const WANDER = 2u;
const SHADE = 3u;
const FALL = 4u;
const COMB = 5u;

var<private> t: Way;
var<private> out: Seen;
/// What the path is doing.
var<private> what: u32;

fn is(flag: u32) -> bool { return (t.flags & flag) != 0u; }
/// The most one find may bring that is not the eye's own. What a dark hair gets by way of something bright beside it is
/// little: one path in many with much of it is a speck.
fn limit() -> f32 { if HAIRY && is(SHORT) { return S.clamp_ * 0.1; } return S.clamp_; }

fn eye_way(q: Ray) -> Way {
    var w: Way;
    w.o = q.o;
    w.d = q.d;
    w.keep = vec3f(1.);
    w.flags = EYE | PAST | FIRST;
    w.veil = 1.;
    w.splits = SPLITS;
    w.tells = 1.;
    return w;
}

/// One left for later. Where a path parts no light has been aimed for, and nothing has blurred it.
struct Later { o: vec3f, seed: u32, d: vec3f, pair: u32, keep: vec3f, flags: u32, inside: vec2u, veil: f32, tells: f32, depth: u32, bounced: u32, splits: u32, gone: f32 }
const ROOM = 8u;
var<private> later: array<Later, 8>;
var<private> laters: u32;

fn put_off(w: Way, s: Sampler) {
    if laters >= ROOM { atomicAdd(&counts[DROPPED], 1u); return; }
    later[laters] = Later(w.o, s.seed, w.d, s.pair, w.keep, w.flags, w.inside, w.veil, w.tells, w.depth, w.bounced, w.splits, w.gone);
    laters += 1u;
}

fn take_up() {
    laters -= 1u;
    let w = later[laters];
    t = Way(w.o, w.d, w.keep, w.inside, w.flags, vec3f(0.), vec3f(0.), 0., 0., 0., 0., w.veil, w.depth, w.bounced, w.splits, w.gone, w.tells, vec3f(0.));
    r.seed = w.seed;
    r.pair = w.pair;
    what = WALK;
}

// The glass a path is in: at most four, one in another.
fn glass_in(g: vec2u, m: u32) -> vec2u {
    let k = m + 1u;
    if (g.x & 0xffffu) == 0u { return vec2u(k, 0u); }
    if (g.x >> 16u) == 0u { return vec2u(g.x | (k << 16u), 0u); }
    if (g.y & 0xffffu) == 0u { return vec2u(g.x, k); }
    if (g.y >> 16u) == 0u { return vec2u(g.x, g.y | (k << 16u)); }
    return g;
}

fn glass_out(g: vec2u, m: u32) -> vec2u {
    let k = m + 1u;
    if (g.y >> 16u) == k { return vec2u(g.x, g.y & 0xffffu); }
    if (g.y & 0xffffu) == k { return vec2u(g.x, g.y >> 16u); }
    if (g.x >> 16u) == k { return vec2u((g.x & 0xffffu) | (g.y << 16u), g.y >> 16u); }
    if (g.x & 0xffffu) == k { return vec2u((g.x >> 16u) | (g.y << 16u), g.y >> 16u); }
    return g;
}

/// One more than the material of the innermost; nought in air.
fn innermost(g: vec2u) -> u32 {
    if (g.y >> 16u) != 0u { return g.y >> 16u; }
    if g.y != 0u { return g.y; }
    if (g.x >> 16u) != 0u { return g.x >> 16u; }
    return g.x;
}

fn ior_in(g: vec2u) -> f32 { let k = innermost(g); if k == 0u { return 1.; } return mats[k - 1u].ior; }

// ------------------------------------------------------------------ a surface met

struct Point {
    at: vec3f, front: bool,
    ng: vec3f, mat: u32,
    ns: vec3f, inst: u32,
    a: vec3f, face: u32,
    /// `soft`: how far light wanders under it, in metres.
    b: vec3f, soft: f32,
    lift: vec3f, emit: vec3f,
    /// The way its smooth side faces before a picture bends it; the flat one's of what is flat, clear, thin, or met from within;
    /// `wide` is nothing for those, and the longest side of the flat of all others.
    nv: vec3f, wide: f32,
}

var<private> p: Point;
var<private> s: Surface;
var<private> sh: Shares;

fn near(w: vec3f) -> vec3f { return vec3f(dot(w, p.a), dot(w, p.b), dot(w, p.ns)); }
fn wide(w: vec3f) -> vec3f { return p.a * w.x + p.b * w.y + p.ns * w.z; }
fn start(way: vec3f) -> vec3f { return off(p.at, select(-p.ng, p.ng, dot(way, p.ng) >= 0.)); }

/// A matte place that faces `n`.
fn flat_at(at: vec3f, n: vec3f, lift: vec3f, color: vec3f) {
    let e = frame(n);
    p = Point(at, true, n, 0u, n, 0u, e.a, 0u, e.b, 0., lift, vec3f(0.), n, 0.);
    s = matte(color);
}

/// How wide a point of the picture is so many metres on.
fn breadth(on: f32) -> f32 { return S.pixel.x + S.pixel.y * on; }

/// `broad`: how many metres across is what is seen of it at once, looked at straight.
fn meet(m: Met, broad: f32) {
    let geo = insts[m.inst].id.x;
    let k = corners_of(m.inst, m.face);
    let tri = tri_now(m.inst, m.face);
    let e1 = tri.b - tri.a;
    let e2 = tri.c - tri.a;
    let w = 1. - m.u - m.v;
    p.at = tri.a + e1 * m.u + e2 * m.v;
    p.mat = m.mat;
    p.inst = m.inst;
    p.face = m.face;
    let face = unit(cross(e1, e2));
    p.front = dot(face, t.d) < 0.;
    let side = select(-1., 1., p.front);

    var ior = mats[m.mat].ior;
    if mats[m.mat].glass > 0. && (mats[m.mat].flags & THIN) == 0u {
        if p.front { ior = ior / ior_in(t.inside); } else { ior = ior_in(glass_out(t.inside, m.mat)) / ior; }
    }
    let uvs = uvs_of(geo, k);
    let uv = uvs.a * w + uvs.b * m.u + uvs.c * m.v;
    let marks = marks_at(m);
    // Looked at aslant more of it is seen at once, one way; the many rays of a pixel see to half of that.
    var got = made_of(m.mat, uv, marks.xyz, ior, t.least, 0.6 * broad / sqrt(max(abs(dot(face, t.d)), 0.05)));
    s = got.s;
    p.soft = got.soft;
    if insts[m.inst].twin.x != NONE { s.color *= unpack4x8unorm(insts[m.inst].twin.x).xyz; }
    if mats[m.mat].water != NONE {
        let top = water_top(mats[m.mat].water, uv, marks.xyz, broad * 0.6);
        got.bump = unit(vec3f(top.lean, 1.));
        got.bumped = true;
        // Some of it is white and the rest clear: which, where a ray meets it, is left to where that is.
        let falls = (mats[m.mat].flags & FALLS) != 0u;
        let at = bitcast<vec3u>(p.at);
        if falls || part((at.x ^ ((at.y << 11u) | (at.y >> 21u)) ^ ((at.z << 19u) | (at.z >> 13u))) * 0x9e3779b9u) < top.white {
            s = matte(top.color);
            s.over = select(0., 0.5, falls);
            s.alpha = max(top.rough, t.least);
        }
    }
    p.emit = emits(m.mat, uv);

    // One that faces the other way than its triangle is a broken file's: the triangle's is taken.
    var na = face;
    var nb = face;
    var nc = face;
    if geos[geo].normal != NONE && mats[m.mat].strips == NONE {
        let n = ways_now(m.inst, m.face, k, false);
        na = select(face, n.a, dot(n.a, face) > 0.02);
        nb = select(face, n.b, dot(n.b, face) > 0.02);
        nc = select(face, n.c, dot(n.c, face) > 0.02);
    }
    let flat_ = min(dot(na, face), min(dot(nb, face), dot(nc, face))) > 0.9999;
    var ns = face;
    if !flat_ { ns = unit(na * w + nb * m.u + nc * m.v); }
    let round = !flat_ && p.front && s.glass <= 0. && s.over <= 0.;
    p.nv = select(face * side, ns, round);
    p.wide = select(0., max(length(e1), max(length(e2), length(e2 - e1))), round);
    // The way the picture's u goes along the surface.
    let d1 = uvs.b - uvs.a;
    let d2 = uvs.c - uvs.a;
    let det = d1.x * d2.y - d2.x * d1.y;
    let along = (e1 * d2.y - e2 * d1.y) * sign(det);
    if got.bumped && abs(det) > 1e-20 {
        let a = unit(along - ns * dot(along, ns));
        ns = unit(a * got.bump.x + cross(ns, a) * (sign(det) * got.bump.y) + ns * got.bump.z);
    }
    p.ng = face * side;
    ns *= side;
    if mats[m.mat].cover != NONE {
        let c = mats[m.mat].cover;
        var own: Own;
        if heap[c + 2u] != 0u && abs(det) > 1e-20 {
            let a = unit(along - ns * dot(along, ns));
            own = Own(true, uv, a, cross(ns, a) * sign(det));
        }
        // A land with water or paths says so in its B and A; anything else has a full A.
        var land = vec2f(0.);
        if geos[geo].color != NONE && all((vec3u(heap[geos[geo].color + k.x], heap[geos[geo].color + k.y], heap[geos[geo].color + k.z]) >> vec3u(24u)) < vec3u(140u)) { land = vec2f(marks.z, min(marks.w * 2., 1.)); }
        let l = lies_at(c, p.at, ns, vec4f(marks.xy, land), marks.z, broad, t.bounced > 0u, own);
        s.color = l.color;
        if insts[m.inst].twin.x != NONE { s.color *= unpack4x8unorm(insts[m.inst].twin.x).xyz; }
        s.alpha = max(l.rough * l.rough, t.least);
        ns = l.ns;
    }
    if GLOWS && p.front && s.glass <= 0. && mats[m.mat].water == NONE {
        for (var i = 0u; i < glow_word(17u); i++) {
            let c = char_on(glow_word(18u) + 8u + i * CHAR_WORDS, p.at, ns, char_stuff(m.mat, uv), s.color, sqrt(s.alpha), s.metal, t.bounced > 0u);
            if !c.some { continue; }
            s.color = c.color;
            s.metal = c.metal;
            s.shine *= c.dull;
            s.alpha = max(c.rough * c.rough, t.least);
            p.emit += c.glow;
            ns = c.n;
        }
    }
    // Near an edge the smooth side can face away from the eye, which sees it all the same.
    let c = -dot(ns, t.d);
    if c < 0.01 { ns = unit(ns - t.d * (0.01 - c)); }
    p.ns = ns;
    let e = frame(ns);
    p.a = e.a;
    p.b = e.b;
    p.lift = p.at;
    if !flat_ && p.front {
        // Hanika 2021: up to the planes of its corners, each as near as the point is to it.
        let up = (p.at - na * min(dot(p.at - tri.a, na), 0.)) * w + (p.at - nb * min(dot(p.at - tri.b, nb), 0.)) * m.u + (p.at - nc * min(dot(p.at - tri.c, nc), 0.)) * m.v - p.at;
        // No further than a round thing's side is from its flat: at a sharp corner it would be in what is beside it.
        let most_ = 0.1 * max(length(e1), max(length(e2), length(e2 - e1)));
        p.lift = p.at + up * min(most_ / max(length(up), 1e-9), 1.);
    }
}

/// The ways its corners face, in the world, at the path's moment.
/// `runs`: they say which way hair goes on a strip, not which way that faces.
fn ways_now(inst: u32, face: u32, k: vec3u, runs: bool) -> Tri {
    if !GOING || (insts[inst].id.w >> 8u) == 0u { return ways_by(inst, insts[inst].m0.xyz, insts[inst].m1.xyz, insts[inst].m2.xyz, geos[insts[inst].id.x].normal, k); }
    let m = moment_now();
    return between(ways_then(inst, k, u32(m.x), runs), ways_then(inst, k, u32(m.x) + 1u, runs), m.y);
}

fn ways_then(inst: u32, k: vec3u, moment: u32, runs: bool) -> Tri {
    let at = moment_of(insts[inst].id.w >> 8u, moment);
    let w = ways_by(inst, heap3(at), heap3(at + 4u), heap3(at + 8u), heap[at + 13u], k);
    if runs { return w; }
    let c = tri_then(inst, k, moment);
    let n = unit(cross(c.b - c.a, c.c - c.a));
    return Tri(select(n, w.a, dot(w.a, n) > 0.02), select(n, w.b, dot(w.b, n) > 0.02), select(n, w.c, dot(w.c, n) > 0.02));
}

fn ways_by(inst: u32, r0: vec3f, r1: vec3f, r2: vec3f, at: u32, k: vec3u) -> Tri {
    // What turns a way is its place's inverse the other way round; how long that is does not matter, only its side.
    let q = select(1., -1., (insts[inst].id.w & FLIPPED) != 0u);
    let c0 = cross(r1, r2) * q;
    let c1 = cross(r2, r0) * q;
    let c2 = cross(r0, r1) * q;
    let a = heap3(at + k.x * 3u);
    let b = heap3(at + k.y * 3u);
    let c = heap3(at + k.z * 3u);
    return Tri(
        unit(vec3f(dot(c0, a), dot(c1, a), dot(c2, a))),
        unit(vec3f(dot(c0, b), dot(c1, b), dot(c2, b))),
        unit(vec3f(dot(c0, c), dot(c1, c), dot(c2, c))),
    );
}

// ------------------------------------------------------------------ light met on the way

fn weigh(a: f32, b: f32) -> f32 { let x = a * a; let y = b * b; return select(0., x / (x + y), x + y > 0.); }

/// How much of a light that is met is counted: all of it where none was aimed for, its share where some was.
fn share(chance_: f32) -> f32 {
    if !is(LAST) { return 1.; }
    if is(THROUGH) { return select(0., 1., has(CAUSTICS)); }
    return weigh(t.last_pdf, chance_);
}

fn weigh_last() { weigh_lights(t.last_p, vec4f(t.last_n, select(0., 1., is(LAST_N)))); }

fn lit(l0: vec3f) {
    let l = t.keep * l0;
    out.light += select(l, dimmed(l, limit()), t.bounced > 1u || (t.bounced == 1u && is(THROUGH)));
}

/// Each lamp met on the way before `far`.
fn lamps_met(far: f32) {
    let eye = is(EYE);
    if eye && !has(LIT_SEEN) { return; }
    var known = false;
    var found = vec3f(0.);
    for (var i = 0u; i < count(); i++) {
        if (lamps[i].flags & GHOST) != 0u || (eye && ((lamps[i].flags & LAMP_SEEN) == 0u)) { continue; }
        let l = lamps[i];
        let d = meets(l, t.o, t.d);
        // The sun is behind everything there is.
        if d < 0. || (d >= far && far < FAR) { continue; }
        var c = 0.;
        if is(LAST) && !is(THROUGH) {
            if !known { weigh_last(); known = true; }
            c = odds[i] * chance(l, t.o, t.d, d);
        }
        var b = beam(l, t.d);
        if l.kind == RECT || l.kind == DISC { b = face(l, t.o + t.d * d - l.at); }
        found += l.glow * (b * share(c));
    }
    lit(found);
}

/// The eye's ray that met nothing: what is behind shows, stained by any glass on the way.
fn behind() {
    if has(SEE_WORLD) { out.light += t.keep * see_behind(t.d); } else {
        let least = min(t.keep.x, min(t.keep.y, t.keep.z));
        out.clear += least / max(t.veil, 1e-4);
        out.veil += least;
        out.light += (t.keep - least) * S.behind;
    }
    if !is(TOLD) { out.color += t.keep; }
}

// ------------------------------------------------------------------ one step

/// Of a path under a surface: what is left, how far each colour goes, what each turn leaves, and what its matte part gives back.
var<private> under_keep: vec3f;
var<private> under_color: vec3f;
var<private> under_back: vec3f;
var<private> under_mat: u32;
var<private> under_soft: f32;
/// Where it went in, and how far a picture bends the surface there.
var<private> under_from: vec3f;
var<private> under_lean: vec3f;
var<private> under_step: u32;
/// Whether it went in at the front, and how many more sheets of its own it is under than the one it came by.
var<private> under_front: bool;
var<private> under_more: u32;
/// Which of the shadow floor's lights is looked for.
var<private> shade_of: u32;
/// Of a strand: which of its lights is looked for, how many are aimed for, and whether what they bring has its limit.
var<private> comb_turn: u32;
var<private> comb_aims: u32;
var<private> comb_dims: bool;
/// Matte places a scout tells of.
struct Place { at: vec3f, n: vec3f, lift: vec3f, inside: vec2u }
var<private> places: array<Place, 4>;
var<private> told: u32;
var<private> scouts: bool;

/// The light others found to fall on a matte place, when the pool has it and this path is not so near that a patch
/// of it would show; tells of the place where places are asked for.
fn known() -> vec4f {
    if !has(POOL) || t.apart < pool_wide(p.at) * 1.5 { return vec4f(0.); }
    if scouts && told < 4u {
        places[told] = Place(p.at, p.ns, p.lift, t.inside);
        told += 1u;
    }
    let u = two();
    return pool_at(p.at, p.ns, u);
}

/// Sends the path on from a point the way it bounced. `aims`: lights were aimed for here.
fn sent(b: Bounce, aims: bool, clear: bool) {
    var way = wide(b.way);
    // A smooth side can send light into a flat face it should leave by: it leaves it all the same.
    let slant_ = dot(way, p.ng);
    let on = b.way.z > 0.;
    var pdf = b.pdf;
    // On what is smooth over its flats, lights are found by aiming alone where the two do not agree.
    let round = on && p.wide > 0.;
    if round && (slant_ <= 0. || dot(way, p.nv) <= 0.) { pdf = min(pdf, 1e-6); }
    if on != (slant_ > 0.) {
        way = unit(way - p.ng * (2. * slant_));
        if !round { pdf = 0.; }
    }
    t.keep *= b.keep;
    if !(b.glass && !on) { t.flags &= ~PAST; }
    if !on && !s.thin && b.glass {
        if p.front { t.inside = glass_in(t.inside, p.mat); } else { t.inside = glass_out(t.inside, p.mat); }
    }
    if b.glass && clear {
        // Still the same look, or the same aim, gone on through it.
        // Past a flat pane that finds what aiming does, and they share it. In one sum, with no branch on what is read of the
        // material: one driver (lavapipe) goes wrong there, and light through every glass was counted twice.
        let bends = on || (mats[p.mat].flags & PANE) == 0u;
        t.flags = (t.flags & ~THROUGH) | select(0u, THROUGH, is(LAST) && (bends || is(THROUGH)));
        if on { t.flags &= ~EYE; }
    } else {
        t.flags &= ~(EYE | THROUGH | LAST | LAST_N);
        // A mirror's way: nothing else could have found what is there.
        if aims && pdf > 0. && (on || !b.glass) {
            t.flags |= LAST | select(LAST_N, 0u, s.glass > 0. || s.over > 0.);
            t.last_p = p.at;
            t.last_n = p.nv;
            t.last_pdf = pdf;
        }
        t.bounced += 1u;
        // A shine seen in a matte thing is blurred: sharp, it would be a speck.
        t.least = max(t.least, select(b.alpha * 0.5, 0.12, b.alpha >= 1.));
        t.parting = max(t.parting, b.alpha);
    }
    t.o = start(way);
    t.d = way;
}

/// The hair a strip shows where it was met: it goes the way it is painted, round as the strip is, and which part of its width
/// was met no picture is fine enough to say.
fn strip_at(m: Met, d: vec3f) -> Shade {
    let geo = insts[m.inst].id.x;
    let k = corners_of(m.inst, m.face);
    let tri = tri_now(m.inst, m.face);
    let e1 = tri.b - tri.a;
    let e2 = tri.c - tri.a;
    let uvs = uvs_of(geo, k);
    let w = 1. - m.u - m.v;
    let uv = uvs.a * w + uvs.b * m.u + uvs.c * m.v;
    let got = made_of(m.mat, uv, vec3f(1.), 1.5, 0., FAR);
    let q = ways_now(m.inst, m.face, k, true);
    let down = unit(q.a * w + q.b * m.u + q.c * m.v);
    let d1 = uvs.b - uvs.a;
    let d2 = uvs.c - uvs.a;
    let det = d1.x * d2.y - d2.x * d1.y;
    // Its picture's way across.
    var a = vec3f(0.);
    if abs(det) > 1e-20 { a = unit((e1 * d2.y - e2 * d1.y) * sign(det)); }
    a = unit(a - down * dot(a, down));
    var x = 0.;
    if mats[m.mat].pics.y != NONE { x = clamp(pic(mats[m.mat].pics.y, uv, false).z * 2. - 1., -1., 1.); }
    let way = unit(a * x + down * sqrt(1. - x * x));
    lies(hair_at(2u) + mats[m.mat].strips * KIND, clamp(got.s.color, vec3f(0.003), vec3f(0.95)), way, clamp(one() * 2. - 1., -0.999, 0.999), PAINTED, tri.a + e1 * m.u + e2 * m.v, d);
    return Shade(got.s.color, emits(m.mat, uv));
}
/// How thick a hair is that is painted on a strip, metres.
const PAINTED = 45e-6;

/// A hair met, `hs`: what it shows by itself, before its light is aimed for.
fn comb(l: Shade, d: vec3f) {
    p.at = hs.at;
    comb_dims = t.bounced > 0u;
    var c = l.color * t.keep;
    if most(l.glow) > 0. {
        let g = t.keep * l.glow;
        out.light += select(g, dimmed(g, limit()), comb_dims);
        if is(EYE) {
            out.glow += g / max(most(l.glow), 1.);
            c = min(c + t.keep * min(l.glow, vec3f(1.)), vec3f(1.));
        }
    }
    if !is(TOLD) {
        t.flags |= TOLD;
        out.color += c;
        out.normal += hs.b * t.tells;
        out.hair += eye_along(hs.a, d) * t.tells;
    }
    comb_turn = 0u;
    comb_aims = select(1u, 2u, is(EYE));
    what = COMB;
}

/// What a step does once its light has been aimed for.
const END = 0u;
const ON = 1u;
const EVENLY = 2u;
const LOOK = 3u;
const COMBS = 4u;

fn step() {
    var o = t.o;
    var d = t.d;
    var far = FAR;
    var kind = select(ALL, EYES, is(EYE));
    var pick_k = 0u;
    var reach = vec3f(1.);
    if what == WALK {
        if t.depth >= S.depth { what = REST; return; }
        t.depth += 1u;
    }
    if what == WANDER {
        // One colour chooses how far; the others are weighed against it.
        let c = under_color;
        reach = under_soft * (0.25 + 0.75 * c) / (1.9 - c + 3.5 * (c - 0.8) * (c - 0.8));
        let u = two();
        var pick = one() * (under_keep.x + under_keep.y + under_keep.z);
        pick_k = 2u;
        if pick < under_keep.x { pick_k = 0u; } else if pick - under_keep.x < under_keep.y { pick_k = 1u; }
        far = -log(max(1. - u.x, 1e-7)) * reach[pick_k];
        kind = OWN;
    }
    var hit = Met(false, FAR, 0., 0., 0u, 0u, 0u);
    if HAIRY { past_hair = what == WALK && is(COMBED); }
    if what <= WANDER { hit = met(o, d, far, kind, under_mat); }

    // What is aimed for from, and what comes after.
    var after = END;
    var aims = false;
    var aim_n = vec4f(0.);
    var v = vec3f(0., 0., 1.);
    var clear = false;
    var dims = false;
    var colored = vec3f(1.);
    var wanders = false;
    var under_part = vec3f(0.);
    var often = 0.;

    if what == WALK {
        var gone = hit.t;
        let in_ = innermost(t.inside);
        var murky = false;
        if in_ != 0u && mats[in_ - 1u].water != NONE {
            let per = f(mats[in_ - 1u].water + 10u);
            if per > 0. {
                let go = -log(max(1. - one(), 1e-7)) / per;
                if go < gone {
                    // Met by what is in the water: as a matte thing that lies there, open to above.
                    murky = true;
                    gone = go;
                    t.keep *= exp(-mats[in_ - 1u].absorb * go) * f3(mats[in_ - 1u].water + 7u);
                    flat_at(o + d * go, vec3f(0., 0., 1.), o + d * go, vec3f(1.));
                    if !is(TOLD) {
                        t.flags |= TOLD;
                        out.color += t.keep;
                        out.normal += p.ns * t.tells;
                    }
                    t.flags &= ~PAST;
                }
            }
        }
        // Glass takes its colour from how far light went in it.
        if in_ != 0u && hit.ok && !murky { t.keep *= exp(-mats[in_ - 1u].absorb * gone); }
        var floor_ = !murky && has(CATCH) && d.z < 0. && o.z > S.catch_z && (S.catch_z - o.z) / d.z < gone;
        if floor_ { gone = (S.catch_z - o.z) / d.z; }
        // Hair before all that. What comes from a hair goes past the others, with what they leave of it.
        var strand: Meets;
        if HAIRY && !murky {
            if is(COMBED) {
                t.keep *= exp(hair_many(o, d, gone, one(), 0.) * t.combed);
                t.flags &= ~COMBED;
            } else {
                strand = hair_first(o, d, gone);
                if strand.ok { gone = strand.t; floor_ = false; }
            }
        }
        if !murky {
            t.apart += t.parting * min(gone, 1e30);
            t.gone += min(gone, 1e30);
        }
        if WIDE && S.far != NONE && is(EYE) && in_ == 0u {
            let w = far_along(o, d, gone);
            out.air += t.keep * w.xyz;
            t.keep *= w.w;
            t.veil *= w.w;
        }
        var hides = 1.;
        if GLOWS && in_ == 0u { hides = glow_met(o, d, gone); }
        if AIRY && has(AIR_READY) && in_ == 0u { air_met(gone); }
        if GLOWS {
            t.keep *= hides;
            t.veil *= hides;
        }
        if !murky { lamps_met(gone); }
        if murky {
            v = near(-d);
            aims = true;
            dims = true;
            after = EVENLY;
        } else if HAIRY && strand.ok {
            if is(FIRST) { out.subject = 1.; t.flags &= ~FIRST; }
            comb(strand_at(strand, o + d * gone, d), d);
        } else if floor_ {
            let at = o + d * gone;
            if is(EYE) || (is(PAST) && !has(SEE_WORLD)) {
                flat_at(at, vec3f(0., 0., 1.), at, vec3f(1.));
                what = SHADE;
                shade_of = 0u;
            } else {
                // To the rest it is a grey floor.
                flat_at(at, vec3f(0., 0., 1.), at, vec3f(S.catch_color));
                let l = known();
                if l.w > 0. {
                    out.light += t.keep * l.xyz * S.catch_color;
                    what = REST;
                    return;
                }
                v = near(-d);
                aims = true;
                dims = true;
                after = EVENLY;
                colored = s.color;
            }
        } else if !hit.ok {
            what = REST;
            if is(EYE) || (is(PAST) && !has(SEE_WORLD)) { behind(); return; }
            // An even world is aimed for by none, so all that find it bring it, past glass too.
            var w = 1.;
            if !(is(LAST) && has(EVEN)) {
                if is(LAST) && !is(THROUGH) {
                    weigh_last();
                    w = share(odds[count() + glows()] * world_chance(d));
                } else { w = share(0.); }
            } else if HAIRY && t.last_pdf <= 0. {
                // A hair has it already.
                w = 0.;
            }
            lit(see_world(d) * w);
            return;
        } else if HAIRY && mats[hit.mat].strips != NONE {
            // A strip of hair is lit as the hair it shows.
            if is(FIRST) { out.subject = select(0., 1., (insts[hit.inst].id.w & SUBJECT) != 0u); t.flags &= ~FIRST; }
            comb(strip_at(hit, d), d);
        } else {
            meet(hit, breadth(t.gone) + t.apart);
            let flags = insts[hit.inst].id.w;
            if is(FIRST) { out.subject = select(0., 1., (flags & SUBJECT) != 0u); t.flags &= ~FIRST; }
            // How much of what the eye meets here is this.
            var shows = 1.;
            if is(EYE) && mats[p.mat].over > 0. {
                let a = there_on(hit, uv_at(hit), breadth(hit.t), dot(p.ng, d));
                if a < 1. {
                    var past = t;
                    past.o = start(d);
                    past.d = d;
                    past.keep *= 1. - a;
                    past.tells *= 1. - a;
                    put_off(past, aside(r, 2u));
                    t.tells *= a;
                    shows = a;
                }
            }
            v = near(-d);
            if most(p.emit) > 0. {
                var w = 1.;
                let g = mats[p.mat].group;
                if g != NONE {
                    if is(LAST) && !is(THROUGH) {
                        weigh_last();
                        w = share(group_chance(g, distance(p.at, t.last_p), dot(d, p.ng)) * shrunk(p.inst, p.face, tri_now(p.inst, p.face)));
                    } else { w = share(0.); }
                }
                lit(p.emit * (w * shows));
                if is(EYE) { out.glow += t.keep * p.emit * (shows / max(most(p.emit), 1.)); }
            }
            if shows < 1. {
                // From here on it is a cloth seen: what is behind it is the other path's.
                t.keep *= shows;
                t.flags &= ~PAST;
            }
            // Glass the eye looks through: nothing is aimed for, so what is behind it is as it is bent.
            clear = s.glass > 0. && (s.alpha < 0.1 || is(THROUGH) || (is(LAST) && !has(CAUSTICS)));
            if !is(TOLD) && !(clear && s.glass > 0.5) {
                t.flags |= TOLD;
                var c = min(s.color * (1. - s.coat * 0.04) + s.shine, vec3f(1.));
                if most(p.emit) > 0. { c = min(p.emit, vec3f(1.)); }
                out.color += t.keep * c;
                out.normal += p.ns * t.tells;
                out.dull += sqrt(s.alpha) * t.tells;
            }
            sh = shares(s, max(v.z, 1e-4));
            let soft = p.soft;
            // What falls on its matte part is known already, from others that came here: only its shine goes on.
            if !is(EYE) && p.front && soft <= 0. && mats[p.mat].over <= 0. && most(sh.matte) > 0. {
                let l = known();
                if l.w > 0. {
                    out.light += t.keep * l.xyz * sh.matte;
                    let rest = rest_of(s, sh);
                    let go = clamp(rest, 0.05, 1.);
                    if rest <= 0. || one() >= go { what = REST; return; }
                    t.keep /= go;
                    s.bare = true;
                    sh = shares(s, v.z);
                }
            }
            // Clear glass near the eye: what is behind it always, and what it mirrors far more often than it does.
            if t.splits > 0u && t.parting <= 0. && s.glass >= 1. && s.alpha < MIRROR && s.coat <= 0. {
                let back_ = split(s, v.z);
                t.splits -= 1u;
                if back_ < 1. {
                    let main = r;
                    r = aside(r, 1u);
                    let tried = min(most(t.keep) * back_ * OFTEN, 1.);
                    if one() < tried {
                        let b = bounce(s, sh, v, 0.5, vec2f(0.), 0.);
                        if b.ok {
                            let was = t;
                            t.keep *= back_ / tried;
                            t.flags |= TOLD | GLANCE;
                            sent(b, false, clear);
                            put_off(t, r);
                            t = was;
                        }
                    }
                    r = main;
                    let b = bounce(s, sh, v, 0.5, vec2f(0.), 1.);
                    if !b.ok { what = REST; return; }
                    t.keep *= 1. - back_;
                    sent(b, false, clear);
                    return;
                }
            }
            // Under a soft surface light wanders before it comes out again: its matte part is lit where that is, and only its shine here.
            if soft > 0. && s.glass <= 0. && most(sh.matte) > 0. {
                under_part = sh.matte;
                let rest = rest_of(s, sh);
                s.bare = true;
                sh = shares(s, v.z);
                often = select(1., clamp(most(under_part) / (most(under_part) + rest), 0.1, 0.9), rest > 0.);
                wanders = true;
            }
            // Nor from inside glass, where every light is through a border that bends its way.
            aims = !is_mirror(s) && !((clear || !p.front) && s.glass >= 1.);
            aim_n = select(vec4f(p.nv, 1.), vec4f(0.), s.glass > 0. || s.over > 0.);
            dims = t.bounced > 0u;
            after = ON;
        }
    } else if what == WANDER {
        let left = 1. - exp(-5.09406 * under_color + 2.61188 * under_color * under_color - 4.31805 * under_color * under_color * under_color);
        let sum = under_keep.x + under_keep.y + under_keep.z;
        let chances = under_keep / sum;
        let e = exp(-min(hit.t, far) / reach);
        if !hit.ok {
            let all = dot(chances, e / reach);
            under_keep *= left * e / reach / max(all, 1e-9);
            if under_step > 8u {
                let go = clamp(most(under_keep), 0.05, 1.);
                if one() >= go { what = REST; return; }
                under_keep /= go;
            }
            t.o += t.d * far;
            t.d = ball(two());
            under_step += 1u;
            if under_step >= 96u { what = REST; }
            return;
        }
        under_keep *= e / max(dot(chances, e), 1e-9);
        let tri = tri_now(hit.inst, hit.face);
        let face = unit(cross(tri.b - tri.a, tri.c - tri.a));
        let at = tri.a + (tri.b - tri.a) * hit.u + (tri.c - tri.a) * hit.v;
        // A bent arm's skin lies within itself: in through a second sheet, and out through it again, is not out of the arm.
        let goes = (dot(face, d) > 0.) == under_front;
        if hit.mat == under_mat && (!goes || under_more > 0u) {
            under_more = select(under_more + 1u, under_more - 1u, goes);
            t.o = off(at, select(face, -face, dot(face, d) < 0.));
            under_step += 1u;
            if under_step >= 96u { what = REST; }
            return;
        }
        if hit.mat != under_mat {
            // It has the color of where it comes out.
            var own = mats[hit.mat].color;
            if mats[hit.mat].pics.x != NONE { own *= pic(mats[hit.mat].pics.x, uv_at(hit), true).xyz; }
            under_keep *= min(own / under_color, vec3f(8.));
        }
        let k = corners_of(hit.inst, hit.face);
        let w = 1. - hit.u - hit.v;
        var n = face;
        if geos[insts[hit.inst].id.x].normal != NONE {
            let q = ways_now(hit.inst, hit.face, k, false);
            n = unit(select(face, q.a, dot(q.a, face) > 0.02) * w + select(face, q.b, dot(q.b, face) > 0.02) * hit.u + select(face, q.c, dot(q.c, face) > 0.02) * hit.v);
        }
        // Out is the way it goes through the face, whatever its smooth side leans to: a bent elbow's leans far.
        if (dot(face, d) < 0.) != (dot(face, n) < 0.) { n = -n; }
        // The lines of a face and a palm are in its picture: near where it went in it comes out leaning as they do there.
        let leant = unit(n + under_lean * exp(-length(at - under_from) / under_soft));
        if dot(leant, n) > 0.1 { n = leant; }
        // Its colour is in what it gives back; what comes out has it from the way it went.
        t.keep *= under_back * under_keep;
        t.flags &= ~PAST;
        flat_at(at, n, at, vec3f(1.));
        // It starts off the face it came out of, by that one's own way: by a smooth side that leans it would start under it.
        p.ng = select(face, -face, dot(face, d) < 0.);
        p.wide = max(length(tri.b - tri.a), max(length(tri.c - tri.a), length(tri.c - tri.b)));
        aims = true;
        after = EVENLY;
    } else if what == FALL {
        aims = true;
        dims = true;
        after = EVENLY;
    }

    // The light on the shadow floor, as it is and with nothing on it: two lights, and an even world.
    if what == SHADE { after = LOOK; aims = true; aim_n = vec4f(p.ng, 1.); }
    if after == EVENLY { sh = shares(s, max(v.z, 1e-4)); aim_n = vec4f(p.ns, 1.); }
    // A strand's: one or two aimed for, and a world that is the same all round, which is aimed for by none.
    var all_round = false;
    if HAIRY && what == COMB { after = COMBS; aims = true; dims = comb_dims; all_round = comb_turn >= comb_aims; }

    // ---- one light aimed for, whoever asks
    var from_ = vec3f(0.);
    var way = vec3f(0.);
    var reaches = 0.;
    var much = vec3f(0.);
    var sole = 1.;
    if aims {
        if !all_round { weigh_lights(p.at, aim_n); }
        if after == LOOK && shade_of == 2u {
            way = cosine(two());
            reaches = FAR;
            much = vec3f(2. * lum(S.world_even) * PI);
        } else if HAIRY && all_round {
            way = ball(two());
            let side = two();
            reaches = FAR;
            much = strand_answer(way, hair_many(p.at, way, FAR, side.x, hs.wide), side.y) * S.world_even * (4. * PI);
            from_ = p.at + way * (2. * hs.wide);
        } else {
            let pick = one();
            let u = two();
            var side = vec2f(0.);
            if HAIRY && after == COMBS { side = two(); }
            let a = aim_at(p.at, pick, u);
            if a.ok {
                way = a.way;
                reaches = select(a.far * 0.9998, FAR, a.far >= FAR);
                if after == LOOK {
                    // What is lit by its own glow is no shadow: only lamps and the world count.
                    if !a.on && way.z > 0. { much = vec3f(lum(a.glow) * way.z / a.pdf); }
                } else if HAIRY && after == COMBS {
                    let q = strand_answer(way, hair_many(p.at, way, reaches, side.x, hs.wide), side.y);
                    if most(q) > 1e-6 { much = q * a.glow * (select(1., 0.5, is(EYE)) / a.pdf); }
                    from_ = p.at + way * (2. * hs.wide);
                } else {
                    let l = near(way);
                    let slant_ = dot(way, p.nv);
                    // Light must be on the side the thing itself is, whatever its picture says; what comes through rough
                    // glass comes from so few ways that it is left to the path that goes on through it.
                    if l.z * slant_ > 0. && (l.z > 0. || s.over > 0.) {
                        let q = answer(s, sh, v, l);
                        // What a picture turns to it goes out with the thing's own last light, not at a line.
                        much = q.f * a.glow * (min(2. * slant_ / l.z, 1.) / a.pdf);
                        // What a path finds past glass is not counted, so this has no other to share with.
                        if !(a.sole || (a.deep > 0. && !GLOWS && !has(AIR_READY))) { sole = weigh(a.pdf, select(q.pdf, q.pdf / a.deep, a.deep > 0.)); }
                        from_ = select(off(p.at, -p.ng), off(p.lift + p.ng * (p.wide * max(-dot(way, p.ng), 0.)), p.ng), slant_ > 0.);
                    }
                }
            }
        }
        if after == LOOK { from_ = off(p.at, p.ng); }
        if most(much) > 0. {
            if HAIRY { past_hair = after == COMBS; }
            var lets = unblocked(from_, way, reaches, has(CAUSTICS) && after != LOOK);
            if HAIRY && after != COMBS && most(lets.left) > 0. { lets.left *= hair_shade(from_, way, reaches); }
            if AIRY && most(lets.left) > 0. && has(HAZE) && !all_round { lets.left *= air_lets(select(from_, p.at, after == COMBS), way, reaches); }
            if after == LOOK {
                out.shade += vec2f(much.x * lum(lets.left), much.x) * lum(t.keep);
            } else {
                let l = t.keep * much * lets.left * select(sole, 1., lets.glass);
                out.light += select(l, dimmed(l, limit()), dims);
            }
        }
    }

    // ---- and the way on
    if after == LOOK {
        shade_of += 1u;
        if (shade_of == 2u && !(has(EVEN) && most(S.world_even) > 0.)) || shade_of > 2u {
            behind();
            what = REST;
        }
        return;
    }
    if HAIRY && after == COMBS {
        comb_turn += 1u;
        if comb_turn < comb_aims || (comb_turn == comb_aims && has(EVEN) && most(S.world_even) > 0.) { return; }
        if comb_dims { what = REST; return; }
        let pick = one();
        let u = two();
        let b = strand_bounce(pick, vec3f(u, one()));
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
        what = select(REST, WALK, most(t.keep) > 1e-3);
        return;
    }
    if after == EVENLY {
        let w = cosine(two());
        t.keep *= colored;
        t.o = off(p.at, p.ng);
        t.d = wide(w);
        // What smooth sides send into the flat finds lights by aiming alone, as in `sent`.
        let slant_ = dot(t.d, p.ng);
        if slant_ <= 0. { t.d -= p.ng * 2. * slant_; }
        t.last_p = p.at;
        t.last_n = p.ns;
        t.last_pdf = select(1e-6, w.z * OVER_PI, slant_ > 0.);
        t.flags = (t.flags & ~(EYE | THROUGH)) | LAST | LAST_N;
        t.least = 0.25;
        t.parting = 1.;
        if what != FALL { t.bounced += 1u; }
        // The floor has no luck to play for: it goes on until it has gone far enough.
        let plays = what == WANDER;
        what = WALK;
        if !plays { return; }
    }
    if after == ON {
        var pick = one();
        let u = two();
        let side = one();
        if wanders {
            if pick < often {
                // Its way in, and all it is to know until it is out again.
                under_color = clamp(s.color, vec3f(0.002), vec3f(0.995));
                under_back = under_part / often / max(s.color, vec3f(1e-4));
                under_keep = vec3f(1.);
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
        let b = bounce(s, sh, v, pick, u, side);
        if !b.ok { what = REST; return; }
        sent(b, aims, clear);
    }
    if t.depth > 4u {
        let go = clamp(most(t.keep), 0.02, 0.95);
        if one() >= go { what = REST; return; }
        t.keep /= go;
    }
}
