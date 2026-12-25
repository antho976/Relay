// What goes about (scene.rs, `Goes`), made ready for its trees: a box for each triangle over each part of its time.

/// The things `first` on of thing `mode`, from moment `round` to the next; their boxes go to `rooms` from `most` on, a box
/// two places: its low end and then its high one, one number after another.
@compute @workgroup_size(64)
fn goes_boxes(@builtin(global_invocation_id) id: vec3u, @builtin(num_workgroups) groups: vec3u) {
    let i = id.x + id.y * groups.x * 64u;
    if i >= C.first { return; }
    let k = corners_of(C.mode, i);
    let a = tri_then(C.mode, k, C.round);
    let b = tri_then(C.mode, k, C.round + 1u);
    // A little more than they are: a ray is followed there from far off its true place, and so by rounder numbers.
    let more = (S.goes_wide * f32(S.steps + 1u) + max(most(abs(S.goes_lo)), most(abs(S.goes_hi)))) * 4e-7;
    let lo = min(min(min(a.a, a.b), a.c), min(min(b.a, b.b), b.c)) - more;
    let hi = max(max(max(a.a, a.b), a.c), max(max(b.a, b.b), b.c)) + more;
    rooms[C.most + i * 2u] = vec4f(lo, hi.x);
    rooms[C.most + i * 2u + 1u] = vec4f(hi.yz, 0., 0.);
}

/// Boxes round each part of the hair, `hair_cuts` to a part, `first` in all and those from `mode` on, two places each as above.
@compute @workgroup_size(64)
fn hair_boxes(@builtin(global_invocation_id) id: vec3u) {
    let i = C.mode + id.x;
    if i >= C.first { return; }
    let cuts = hair_cuts();
    let at = hair_at(0u) + i / cuts * HAIR_PART;
    let a = mix(f3(at), f3(at + 3u), f32(i % cuts) / f32(cuts));
    let b = mix(f3(at), f3(at + 3u), f32(i % cuts + 1u) / f32(cuts));
    let more = f(at + 6u) * 1.01 + most(max(abs(a), abs(b))) * 4e-7;
    let lo = min(a, b) - more;
    let hi = max(a, b) + more;
    rooms[i * 2u] = vec4f(lo, hi.x);
    rooms[i * 2u + 1u] = vec4f(hi.yz, 0., 0.);
}
