// What else is asked of the scene once a picture is drawn: which motes the eye sees and what light hangs there (render/mood.c,
// `mood_mote`), and what shape a flat picture had (render/print.c, `sprite_of`).

/// Of the `most` motes that lie in `rooms`, four places each (where, and how far off; from where it is looked for, and which
/// it is; which way, and its seed; the way on to the eye, and whether it is lit): the light there and what the air lets
/// through of it, less than nought for one that is hidden, behind them all.
#ifdef IS_MOTES
layout(local_size_x = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    if (i >= C.most) { return; }
    vec4 at = rooms[i * 4u];
    vec4 from_ = rooms[i * 4u + 1u];
    vec4 way = rooms[i * 4u + 2u];
    vec4 to = rooms[i * 4u + 3u];
    uint which = floatBitsToUint(from_.w);
    uint seed = floatBitsToUint(way.w);
    // One that flies and is no light: as much as gets there and goes on to the eye.
    if (to.w == 2.) {
        rooms[C.most * 4u + i] = vec4(floating(at.xyz, vec4(to.xyz, 1.), 0.4, seed, 24u), 1.);
        return;
    }
    r = sampler_at(which, 77u, seed, 0u);
    Met m = met(from_.xyz, way.xyz, FAR, EYES, 0u);
    bool hidden = m.ok && m.t < at.w;
    if (HAIRY && !hidden) { Meets h = hair_first(from_.xyz, way.xyz, m.t); hidden = h.ok && h.t < at.w; }
    vec4 o = vec4(0., 0., 0., -1.);
    if (!hidden) {
        o.w = air_lets(from_.xyz, way.xyz, at.w);
        if (to.w != 0.) { o = vec4(floating(at.xyz, vec4(to.xyz, 1.), 0.72, hash(which ^ seed), 6u), o.w); }
    }
    rooms[C.most * 4u + i] = o;
}
#endif

const uint RAYS = 16u;

/// The way each pixel's surface faces, how near it is and how much of it is there; `mode` is the first pixel of `rooms`, `most`
/// and `round` how far off the nearest and the farthest of the subject are.
#ifdef IS_RELIEF
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x + C.mode;
    if (i >= S.size.x * S.size.y) { return; }
    uvec2 at = uvec2(i % S.size.x, i / S.size.x);
    float first = uintBitsToFloat(C.most);
    float deep = max(uintBitsToFloat(C.round) - first, 1e-9);
    vec3 n = vec3(0.);
    float near_ = 0.;
    float on = 0.;
    for (uint k = 0u; k < RAYS; k++) {
        r = sampler_at(at.x, at.y, S.seed, k);
        if (has(MOVES)) { timed(); }
        Ray q = eye_ray((vec2(at) + 0.5 + tent(two())) / vec2(S.size));
        Met m = met(q.o, q.d, FAR, EYES, 0u);
        float far = m.t;
        vec3 faces_ = vec3(0.);
        Meets strand = {};
        if (HAIRY) { strand = hair_first(q.o, q.d, m.t); }
        if (HAIRY && strand.ok) {
            far = strand.t;
            
            strand_at(strand, q.o + q.d * far, q.d);
            faces_ = hs.b;
        } else {
            if (!m.ok || (insts[m.inst].id.w & SUBJECT) == 0u) { continue; }
            t = eye_way(q);
            meet(m, breadth(m.t));
            faces_ = p.ns;
        }
        n += vec3(dot(faces_, S.right), dot(faces_, S.up), dot(faces_, S.back));
        near_ += 1. - clamp((dot(S.at - (q.o + q.d * far), S.back) - first) / deep, 0., 1.);
        on += 1.;
    }
    uint to = (C.first + id.x) * 2u;
    float there = on / float(RAYS);
    vec3 way = mix(vec3(0., 0., 1.), unit(n), bvec3(dot(n, n) > 1e-12));
    rooms[to] = vec4((way * 0.5 + 0.5) * there, there);
    rooms[to + 1u] = vec4(vec3(near_ / float(RAYS)), there);
}
#endif
