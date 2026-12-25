// What a ray meets: the triangle, and what it is made of there (scene.rs, material.rs).

struct Met { ok: bool, t: f32, u: f32, v: f32, inst: u32, face: u32, mat: u32 }

fn heap3(i: u32) -> vec3f { return bitcast<vec3f>(vec3u(heap[i], heap[i + 1u], heap[i + 2u])); }
fn heap2(i: u32) -> vec2f { return bitcast<vec2f>(vec2u(heap[i], heap[i + 1u])); }

/// Which face of its mesh the `prim`th of a part of it is: those that have to be asked about come in a second part.
fn face_of(geo: u32, part_: u32, prim: u32) -> u32 {
    let g = geos[geo].order;
    if g == NONE { return prim; }
    return heap[g + prim + select(0u, geos[geo].first, part_ == 1u)];
}

fn mat_of(inst: u32, geo: u32, face: u32) -> u32 {
    let id = insts[inst].id;
    let m = geos[geo].mat;
    if m == NONE { return id.y; }
    return id.y + min(heap[m + face], geos[geo].mats - 1u);
}

/// Said by every kind of ray to tell one triangle from the next.
fn tri_id(inst: u32, face: u32) -> u32 { return (insts[inst].id.z + face) ^ insts[inst].twin.y; }

fn placed(i: u32, p: vec3f) -> vec3f {
    let q = vec4f(p, 1.);
    return vec3f(dot(insts[i].m0, q), dot(insts[i].m1, q), dot(insts[i].m2, q));
}

/// The three corners a face has, in the order it faces by: turned round where its place is a mirrored one.
fn corners_of(inst: u32, face: u32) -> vec3u {
    let c = face * 3u;
    return select(vec3u(c, c + 1u, c + 2u), vec3u(c, c + 2u, c + 1u), (insts[inst].id.w & FLIPPED) != 0u);
}

struct Tri { a: vec3f, b: vec3f, c: vec3f }
fn tri_of(inst: u32, face: u32, k: vec3u) -> Tri {
    let g = insts[inst].id.x;
    let pos = geos[g].pos;
    let vert = geos[g].vert;
    return Tri(placed(inst, heap3(pos + heap[vert + k.x] * 3u)), placed(inst, heap3(pos + heap[vert + k.y] * 3u)), placed(inst, heap3(pos + heap[vert + k.z] * 3u)));
}

struct Uvs { a: vec2f, b: vec2f, c: vec2f }
fn uvs_of(geo: u32, k: vec3u) -> Uvs {
    let at = geos[geo].uv;
    if at == NONE { return Uvs(vec2f(0.), vec2f(0.), vec2f(0.)); }
    return Uvs(heap2(at + k.x * 2u), heap2(at + k.y * 2u), heap2(at + k.z * 2u));
}

fn uv_at(m: Met) -> vec2f {
    let t = uvs_of(insts[m.inst].id.x, corners_of(m.inst, m.face));
    return t.a * (1. - m.u - m.v) + t.b * m.u + t.c * m.v;
}

// ------------------------------------------------------------------ pictures

fn to_linear(c: vec3f) -> vec3f { return select(pow((c + 0.055) / 1.055, vec3f(2.4)), c / 12.92, c <= vec3f(0.04045)); }

fn texel(at: u32, srgb: bool) -> vec4f {
    let c = unpack4x8unorm(heap[at]);
    if srgb { return vec4f(to_linear(c.xyz), c.w); }
    return c;
}

/// Between the four nearest points, repeated past the edges. `at` in `heap`: where it lies, its size, and how it is laid.
fn pic(at: u32, uv: vec2f, srgb: bool) -> vec4f {
    let q = vec3f(uv.x, 1. - uv.y, 1.);
    let place = vec2f(dot(f3(at + 3u), q), dot(f3(at + 6u), q));
    let base = heap[at];
    let size = vec2i(i32(heap[at + 1u]), i32(heap[at + 2u]));
    let p = fract(place) * vec2f(size) - 0.5;
    let i = floor(p);
    let t = p - i;
    let a = vec2i(i);
    let x0 = u32((a.x + size.x) % size.x);
    let x1 = u32((a.x + 1) % size.x);
    let y0 = base + u32((a.y + size.y) % size.y) * u32(size.x);
    let y1 = base + u32((a.y + 1) % size.y) * u32(size.x);
    return mix(mix(texel(y0 + x0, srgb), texel(y0 + x1, srgb), t.x), mix(texel(y1 + x0, srgb), texel(y1 + x1, srgb), t.x), t.y);
}

// ------------------------------------------------------------------ materials

/// How much of the surface is there.
fn there(m: u32, uv: vec2f) -> f32 { return there_by(m, uv, 1.); }
fn there_by(m: u32, uv: vec2f, vertex: f32) -> f32 {
    let flags = mats[m].flags;
    if (flags & HOLES) == 0u { return 1.; }
    var a = vertex * mats[m].alpha;
    if mats[m].pics.x != NONE { a *= pic(mats[m].pics.x, uv, false).w; }
    if (flags & HOLES_CUT) != 0u { return select(1., 0., a < mats[m].cut); }
    return a;
}

/// The same, seen with `slant` between the way and the surface's own: thin cloth hides more from the side.
fn there_from(m: u32, uv: vec2f, slant: f32) -> f32 {
    let a = there(m, uv);
    if mats[m].over <= 0. || (mats[m].flags & HOLES_BLEND) == 0u || a <= 0. || a >= 1. { return a; }
    return 1. - pow(1. - a, 1. / max(abs(slant), 0.08));
}

/// What the mesh is painted at a point met: wear, dirt, and what else it says; nothing, and all of it there, where it is not.
fn marks_at(m: Met) -> vec4f {
    let c = geos[insts[m.inst].id.x].color;
    if c == NONE { return vec4f(0., 0., 0., 1.); }
    let k = corners_of(m.inst, m.face);
    return unpack4x8unorm(heap[c + k.x]) * (1. - m.u - m.v) + unpack4x8unorm(heap[c + k.y]) * m.u + unpack4x8unorm(heap[c + k.z]) * m.v;
}

/// The same where water falls: what the mesh's colour says and how much a look covers count too.
fn there_on(m: Met, uv: vec2f, foot: f32, slant: f32) -> f32 {
    if (mats[m.mat].flags & FALLS) != 0u { return fall_there(mats[m.mat].water, uv, marks_at(m).xyz, foot); }
    if (mats[m.mat].flags & LAYERED) != 0u { return there_by(m.mat, uv, marks_at(m).w); }
    return there_from(m.mat, uv, slant);
}

/// The cosine between a way and the way a triangle faces.
fn slant(inst: u32, face: u32, d: vec3f) -> f32 {
    let t = tri_now(inst, face);
    return dot(unit(cross(t.b - t.a, t.c - t.a)), d);
}

/// Where a triangle is at the path's moment.

// What goes about while the lens is open (scene.rs, `Goes`): the same mesh at an odd number of moments, straight on
// from each to the next. In `heap` a moment of it is three rows of its place, its points, its corners' ways, and two of
// nothing.
const MOMENT = 16u;

fn moment_of(goer: u32, k: u32) -> u32 { return S.movers + ((goer - 1u) * (S.steps + 1u) + k) * MOMENT; }

/// The moment before now, and how far on to the next it is.
fn moment_now() -> vec2f {
    let x = clamp(r.when, 0., 1.) * f32(S.steps);
    let k = min(floor(x), f32(S.steps) - 1.);
    return vec2f(k, x - k);
}

fn point_then(at: u32, v: u32) -> vec3f {
    let q = vec4f(heap3(heap[at + 12u] + v * 3u), 1.);
    return vec3f(dot(vec4f(heap3(at), f(at + 3u)), q), dot(vec4f(heap3(at + 4u), f(at + 7u)), q), dot(vec4f(heap3(at + 8u), f(at + 11u)), q));
}

fn tri_then(inst: u32, k: vec3u, moment: u32) -> Tri {
    let at = moment_of(insts[inst].id.w >> 8u, moment);
    let vert = geos[insts[inst].id.x].vert;
    return Tri(point_then(at, heap[vert + k.x]), point_then(at, heap[vert + k.y]), point_then(at, heap[vert + k.z]));
}

fn between(a: Tri, b: Tri, x: f32) -> Tri { return Tri(a.a + (b.a - a.a) * x, a.b + (b.b - a.b) * x, a.c + (b.c - a.c) * x); }

/// Where a triangle is at the path's moment.
fn tri_now(inst: u32, face: u32) -> Tri {
    let k = corners_of(inst, face);
    if !GOING || (insts[inst].id.w >> 8u) == 0u { return tri_of(inst, face, k); }
    let m = moment_now();
    return between(tri_then(inst, k, u32(m.x)), tri_then(inst, k, u32(m.x) + 1u), m.y);
}

fn emits(m: u32, uv: vec2f) -> vec3f {
    let e = mats[m].emit;
    if mats[m].pics.w == NONE || most(e) <= 0. { return e; }
    return e * pic(mats[m].pics.w, uv, true).xyz;
}

struct Read { s: Surface, bump: vec3f, bumped: bool, soft: f32 }

/// `ior` is ahead over behind, for glass; `least0` the roughness (squared) it is taken to have at least; `wide` how many
/// metres of it are seen at once.
fn made_of(i: u32, uv: vec2f, vertex: vec3f, ior: f32, least0: f32, wide: f32) -> Read {
    let m = mats[i];
    var o: Read;
    var color = m.color;
    if m.pics.x != NONE { color *= pic(m.pics.x, uv, true).xyz; }
    if (m.flags & OTHER) != 0u { color *= 1. + (m.other / max(m.color, vec3f(1e-3)) - 1.) * vertex.z; }
    var rough = m.rough;
    var metal = m.metal;
    if m.pics.y != NONE {
        let c = pic(m.pics.y, uv, false);
        rough *= c.y;
        metal *= c.z;
    }
    if (m.flags & TINT) != 0u { color *= vertex; } else {
        if (m.flags & WEAR) != 0u { color += (m.wear - color) * vertex.x; }
        if (m.flags & DIRT) != 0u {
            color += (m.dirt - color) * vertex.y;
            rough += max(0.9 - rough, 0.) * vertex.y;
            metal *= 1. - vertex.y;
        }
    }
    var fine: Fine;
    if m.grain != NONE { fine = grain_at(m.grain, vec2f(uv.x, 1. - uv.y) * m.grain_by, wide); }
    if fine.ok {
        color *= fine.tone;
        rough = max(rough + fine.rough, 0.03);
    }
    if m.pics.z != NONE {
        let c = pic(m.pics.z, uv, false).xyz * 2. - 1.;
        o.bump = unit(vec3f(c.xy * m.bumpy, max(c.z, 0.05)));
        o.bumped = true;
    }
    if fine.ok {
        // Both slopes one after the other.
        let b = select(vec3f(0., 0., 1.), o.bump, o.bumped);
        o.bump = unit(vec3f(b.xy + fine.lean, b.z * sqrt(max(1. - dot(fine.lean, fine.lean), 0.05))));
        o.bumped = true;
    }
    o.soft = m.soft;
    // All of it or none: light that goes next to no way under finds no way out, and a dark line would lie where two tiles meet.
    if m.soft_on != 0u && share_of(fine, m.soft_on) <= 0.5 { o.soft = 0.; }
    let k = (m.ior - 1.) / (m.ior + 1.);
    // Clear glass stays clear however the light got there: what is behind it is not guessed.
    let least = select(least0, 0., m.glass > 0.);
    o.s = Surface(
        clamp(color, vec3f(0.), vec3f(1.)), clamp(metal, 0., 1.), m.sheen, max(clamp(rough * rough, 0., 1.), least),
        min(k * k * m.shine, 1.), m.coat, max(m.coat_rough * m.coat_rough, least), m.glass,
        ior, m.over, (m.flags & THIN) != 0u, false, m.table, m.table_ior,
    );
    return o;
}
