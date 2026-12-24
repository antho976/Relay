// What else is asked of the scene once a picture is drawn: which motes the eye sees and what light hangs there (mood.rs,
// `Scene::mote`), and what shape a flat picture had (relief.rs).

/// Of the `most` motes that lie in `rooms`, four places each (where, and how far off; from where it is looked for, and which
/// it is; which way, and its seed; the way on to the eye, and whether it is lit): the light there and what the air lets
/// through of it, less than nought for one that is hidden, behind them all.
@compute @workgroup_size(8)
fn motes(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    if i >= C.most { return; }
    let at = rooms[i * 4u];
    let from_ = rooms[i * 4u + 1u];
    let way = rooms[i * 4u + 2u];
    let to = rooms[i * 4u + 3u];
    let which = bitcast<u32>(from_.w);
    let seed = bitcast<u32>(way.w);
    // One that flies and is no light: as much as gets there and goes on to the eye.
    if to.w == 2. {
        rooms[C.most * 4u + i] = vec4f(floating(at.xyz, vec4f(to.xyz, 1.), 0.4, seed, 24u), 1.);
        return;
    }
    r = sampler_at(which, 77u, seed, 0u);
    let m = met(from_.xyz, way.xyz, FAR, EYES, 0u);
    var hidden = m.ok && m.t < at.w;
    if HAIRY && !hidden { let h = hair_first(from_.xyz, way.xyz, m.t); hidden = h.ok && h.t < at.w; }
    var o = vec4f(0., 0., 0., -1.);
    if !hidden {
        o.w = air_lets(from_.xyz, way.xyz, at.w);
        if to.w != 0. { o = vec4f(floating(at.xyz, vec4f(to.xyz, 1.), 0.72, hash(which ^ seed), 6u), o.w); }
    }
    rooms[C.most * 4u + i] = o;
}

const RAYS = 16u;

/// The way each pixel's surface faces, how near it is and how much of it is there; `mode` is the first pixel of `rooms`, `most`
/// and `round` how far off the nearest and the farthest of the subject are.
@compute @workgroup_size(64)
fn relief(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x + C.mode;
    if i >= S.size.x * S.size.y { return; }
    let at = vec2u(i % S.size.x, i / S.size.x);
    let first = bitcast<f32>(C.most);
    let deep = max(bitcast<f32>(C.round) - first, 1e-9);
    var n = vec3f(0.);
    var near_ = 0.;
    var on = 0.;
    for (var k = 0u; k < RAYS; k++) {
        r = sampler_at(at.x, at.y, S.seed, k);
        if has(MOVES) { timed(); }
        let q = eye_ray((vec2f(at) + 0.5 + tent(two())) / vec2f(S.size));
        let m = met(q.o, q.d, FAR, EYES, 0u);
        var far = m.t;
        var faces_ = vec3f(0.);
        var strand: Meets;
        if HAIRY { strand = hair_first(q.o, q.d, m.t); }
        if HAIRY && strand.ok {
            far = strand.t;
            _ = strand_at(strand, q.o + q.d * far, q.d);
            faces_ = hs.b;
        } else {
            if !m.ok || (insts[m.inst].id.w & SUBJECT) == 0u { continue; }
            t = eye_way(q);
            meet(m, breadth(m.t));
            faces_ = p.ns;
        }
        n += vec3f(dot(faces_, S.right), dot(faces_, S.up), dot(faces_, S.back));
        near_ += 1. - clamp((dot(S.at - (q.o + q.d * far), S.back) - first) / deep, 0., 1.);
        on += 1.;
    }
    let to = (C.first + id.x) * 2u;
    let there = on / f32(RAYS);
    let way = select(vec3f(0., 0., 1.), unit(n), dot(n, n) > 1e-12);
    rooms[to] = vec4f((way * 0.5 + 0.5) * there, there);
    rooms[to + 1u] = vec4f(vec3f(near_ / f32(RAYS)), there);
}
