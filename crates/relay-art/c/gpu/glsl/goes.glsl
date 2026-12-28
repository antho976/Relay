// What goes about (render/scene.h, `SceneGoes`), made ready for its trees: a box for each triangle over each part of its time.

/// The things `first` on of thing `mode`, from moment `round` to the next; their boxes go to `rooms` from `most` on, a box
/// two places: its low end and then its high one, one number after another.
#ifdef IS_GOES_BOXES
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uvec3 groups = gl_NumWorkGroups;
    uint i = id.x + id.y * groups.x * 64u;
    if (i >= C.first) { return; }
    uvec3 k = corners_of(C.mode, i);
    Tri a = tri_then(C.mode, k, C.round);
    Tri b = tri_then(C.mode, k, C.round + 1u);
    // A little more than they are: a ray is followed there from far off its true place, and so by rounder numbers.
    float more = (S.goes_wide * float(S.steps + 1u) + max(most(abs(S.goes_lo)), most(abs(S.goes_hi)))) * 4e-7;
    vec3 lo = min(min(min(a.a, a.b), a.c), min(min(b.a, b.b), b.c)) - more;
    vec3 hi = max(max(max(a.a, a.b), a.c), max(max(b.a, b.b), b.c)) + more;
    rooms[C.most + i * 2u] = vec4(lo, hi.x);
    rooms[C.most + i * 2u + 1u] = vec4(hi.yz, 0., 0.);
}
#endif

/// Boxes round each part of the hair, `hair_cuts` to a part, `first` in all and those from `mode` on, two places each as above.
#ifdef IS_HAIR_BOXES
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.mode + id.x;
    if (i >= C.first) { return; }
    uint cuts = hair_cuts();
    uint at = hair_at(0u) + i / cuts * HAIR_PART;
    vec3 a = mix(f3(at), f3(at + 3u), float(i % cuts) / float(cuts));
    vec3 b = mix(f3(at), f3(at + 3u), float(i % cuts + 1u) / float(cuts));
    float more = f(at + 6u) * 1.01 + most(max(abs(a), abs(b))) * 4e-7;
    vec3 lo = min(a, b) - more;
    vec3 hi = max(a, b) + more;
    rooms[i * 2u] = vec4(lo, hi.x);
    rooms[i * 2u + 1u] = vec4(hi.yz, 0., 0.);
}
#endif
