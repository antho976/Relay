// What a ray meets: the triangle, and what it is made of there (render/scene.c, render/material.c).

struct Met { bool ok; float t; float u; float v; uint inst; uint face; uint mat; };

vec3 heap3(uint i) { return uintBitsToFloat(uvec3(heap[i], heap[i + 1u], heap[i + 2u])); }
vec2 heap2(uint i) { return uintBitsToFloat(uvec2(heap[i], heap[i + 1u])); }

/// Which face of its mesh the `prim`th of a part of it is: those that have to be asked about come in a second part.
uint face_of(uint geo, uint part_, uint prim) {
    uint g = geos[geo].order;
    if (g == NONE) { return prim; }
    return heap[g + prim + mix(0u, geos[geo].first, part_ == 1u)];
}

uint mat_of(uint inst, uint geo, uint face) {
    uvec4 id = insts[inst].id;
    uint m = geos[geo].mat;
    if (m == NONE) { return id.y; }
    return id.y + min(heap[m + face], geos[geo].mats - 1u);
}

/// Said by every kind of ray to tell one triangle from the next.
uint tri_id(uint inst, uint face) { return (insts[inst].id.z + face) ^ insts[inst].twin.y; }

vec3 placed(uint i, vec3 p) {
    vec4 q = vec4(p, 1.);
    return vec3(dot(insts[i].m0, q), dot(insts[i].m1, q), dot(insts[i].m2, q));
}

/// The three corners a face has, in the order it faces by: turned round where its place is a mirrored one.
uvec3 corners_of(uint inst, uint face) {
    uint c = face * 3u;
    return mix(uvec3(c, c + 1u, c + 2u), uvec3(c, c + 2u, c + 1u), bvec3((insts[inst].id.w & FLIPPED) != 0u));
}

struct Tri { vec3 a; vec3 b; vec3 c; };
Tri tri_of(uint inst, uint face, uvec3 k) {
    uint g = insts[inst].id.x;
    uint pos = geos[g].pos;
    uint vert = geos[g].vert;
    return Tri(placed(inst, heap3(pos + heap[vert + k.x] * 3u)), placed(inst, heap3(pos + heap[vert + k.y] * 3u)), placed(inst, heap3(pos + heap[vert + k.z] * 3u)));
}

struct Uvs { vec2 a; vec2 b; vec2 c; };
Uvs uvs_of(uint geo, uvec3 k) {
    uint at = geos[geo].uv;
    if (at == NONE) { return Uvs(vec2(0.), vec2(0.), vec2(0.)); }
    return Uvs(heap2(at + k.x * 2u), heap2(at + k.y * 2u), heap2(at + k.z * 2u));
}

vec2 uv_at(Met m) {
    Uvs t = uvs_of(insts[m.inst].id.x, corners_of(m.inst, m.face));
    return t.a * (1. - m.u - m.v) + t.b * m.u + t.c * m.v;
}

// ------------------------------------------------------------------ pictures

vec3 to_linear(vec3 c) { return mix(pow((c + 0.055) / 1.055, vec3(2.4)), c / 12.92, lessThanEqual(c, vec3(0.04045))); }

vec4 texel(uint at, bool srgb) {
    vec4 c = unpackUnorm4x8(heap[at]);
    if (srgb) { return vec4(to_linear(c.xyz), c.w); }
    return c;
}

/// Between the four nearest points, repeated past the edges. `at` in `heap`: where it lies, its size, and how it is laid.
vec4 pic(uint at, vec2 uv, bool srgb) {
    vec3 q = vec3(uv.x, 1. - uv.y, 1.);
    vec2 place = vec2(dot(f3(at + 3u), q), dot(f3(at + 6u), q));
    uint base = heap[at];
    ivec2 size = ivec2(int(heap[at + 1u]), int(heap[at + 2u]));
    vec2 p = fract(place) * vec2(size) - 0.5;
    vec2 i = floor(p);
    vec2 t = p - i;
    ivec2 a = to_ivec2(i);
    uint x0 = uint((a.x + size.x) % size.x);
    uint x1 = uint((a.x + 1) % size.x);
    uint y0 = base + uint((a.y + size.y) % size.y) * uint(size.x);
    uint y1 = base + uint((a.y + 1) % size.y) * uint(size.x);
    return mix(mix(texel(y0 + x0, srgb), texel(y0 + x1, srgb), t.x), mix(texel(y1 + x0, srgb), texel(y1 + x1, srgb), t.x), t.y);
}

// ------------------------------------------------------------------ materials

float there_by(uint m, vec2 uv, float vertex);
/// How much of the surface is there.
float there(uint m, vec2 uv) { return there_by(m, uv, 1.); }
float there_by(uint m, vec2 uv, float vertex) {
    uint flags = mats[m].flags;
    if ((flags & HOLES) == 0u) { return 1.; }
    float a = vertex * mats[m].alpha;
    if (mats[m].pics.x != NONE) { a *= pic(mats[m].pics.x, uv, false).w; }
    if ((flags & HOLES_CUT) != 0u) { return mix(1., 0., a < mats[m].cut); }
    return a;
}

/// The same, seen with `slant` between the way and the surface's own: thin cloth hides more from the side.
float there_from(uint m, vec2 uv, float slant) {
    float a = there(m, uv);
    if (mats[m].over <= 0. || (mats[m].flags & HOLES_BLEND) == 0u || a <= 0. || a >= 1.) { return a; }
    return 1. - pow(1. - a, 1. / max(abs(slant), 0.08));
}

/// What the mesh is painted at a point met: wear, dirt, and what else it says; nothing, and all of it there, where it is not.
vec4 marks_at(Met m) {
    uint c = geos[insts[m.inst].id.x].color;
    if (c == NONE) { return vec4(0., 0., 0., 1.); }
    uvec3 k = corners_of(m.inst, m.face);
    return unpackUnorm4x8(heap[c + k.x]) * (1. - m.u - m.v) + unpackUnorm4x8(heap[c + k.y]) * m.u + unpackUnorm4x8(heap[c + k.z]) * m.v;
}

/// The same where water falls: what the mesh's colour says and how much a look covers count too.
float there_on(Met m, vec2 uv, float foot, float slant) {
    if ((mats[m.mat].flags & FALLS) != 0u) { return fall_there(mats[m.mat].water, uv, marks_at(m).xyz, foot); }
    if ((mats[m.mat].flags & LAYERED) != 0u) { return there_by(m.mat, uv, marks_at(m).w); }
    return there_from(m.mat, uv, slant);
}

Tri tri_now(uint inst, uint face);
/// The cosine between a way and the way a triangle faces.
float slant(uint inst, uint face, vec3 d) {
    Tri t = tri_now(inst, face);
    return dot(unit(cross(t.b - t.a, t.c - t.a)), d);
}

/// Where a triangle is at the path's moment.

// What goes about while the lens is open (render/scene.h, `SceneGoes`): the same mesh at an odd number of moments, straight on
// from each to the next. In `heap` a moment of it is three rows of its place, its points, its corners' ways, and two of
// nothing.
const uint MOMENT = 16u;

uint moment_of(uint goer, uint k) { return S.movers + ((goer - 1u) * (S.steps + 1u) + k) * MOMENT; }

/// The moment before now, and how far on to the next it is.
vec2 moment_now() {
    float x = clamp(r.when, 0., 1.) * float(S.steps);
    float k = min(floor(x), float(S.steps) - 1.);
    return vec2(k, x - k);
}

vec3 point_then(uint at, uint v) {
    vec4 q = vec4(heap3(heap[at + 12u] + v * 3u), 1.);
    return vec3(dot(vec4(heap3(at), f(at + 3u)), q), dot(vec4(heap3(at + 4u), f(at + 7u)), q), dot(vec4(heap3(at + 8u), f(at + 11u)), q));
}

Tri tri_then(uint inst, uvec3 k, uint moment) {
    uint at = moment_of(insts[inst].id.w >> 8u, moment);
    uint vert = geos[insts[inst].id.x].vert;
    return Tri(point_then(at, heap[vert + k.x]), point_then(at, heap[vert + k.y]), point_then(at, heap[vert + k.z]));
}

Tri between(Tri a, Tri b, float x) { return Tri(a.a + (b.a - a.a) * x, a.b + (b.b - a.b) * x, a.c + (b.c - a.c) * x); }

/// Where a triangle is at the path's moment.
Tri tri_now(uint inst, uint face) {
    uvec3 k = corners_of(inst, face);
    if (!GOING || (insts[inst].id.w >> 8u) == 0u) { return tri_of(inst, face, k); }
    vec2 m = moment_now();
    return between(tri_then(inst, k, to_uint(m.x)), tri_then(inst, k, to_uint(m.x) + 1u), m.y);
}

vec3 emits(uint m, vec2 uv) {
    vec3 e = mats[m].emit;
    if (mats[m].pics.w == NONE || most(e) <= 0.) { return e; }
    return e * pic(mats[m].pics.w, uv, true).xyz;
}

struct Read { Surface s; vec3 bump; bool bumped; float soft; };

/// `ior` is ahead over behind, for glass; `least0` the roughness (squared) it is taken to have at least; `wide` how many
/// metres of it are seen at once.
/// `on`: the place on the mesh's second set of UVs and how a leaning there is turned into the first's (render/material.h, GrainOn); `has`: there is one.
struct Grained { bool has; vec2 at; mat2 turn; };
Read made_of(uint i, vec2 uv, Grained on, vec3 vertex, float ior, float least0, float wide) {
    Mat m = mats[i];
    Read o = {};
    vec3 color = m.color;
    if (m.pics.x != NONE) { color *= pic(m.pics.x, uv, true).xyz; }
    if ((m.flags & OTHER) != 0u) { color *= 1. + (m.other / max(m.color, vec3(1e-3)) - 1.) * vertex.z; }
    float rough = m.rough;
    float metal = m.metal;
    if (m.pics.y != NONE) {
        vec4 c = pic(m.pics.y, uv, false);
        rough *= c.y;
        metal *= c.z;
    }
    if ((m.flags & TINT) != 0u) { color *= vertex; } else {
        if ((m.flags & WEAR) != 0u) { color += (m.wear - color) * vertex.x; }
        if ((m.flags & DIRT) != 0u) {
            color += (m.dirt - color) * vertex.y;
            rough += max(0.9 - rough, 0.) * vertex.y;
            metal *= 1. - vertex.y;
        }
    }
    Fine fine = {};
    if (m.grain != NONE) { fine = grain_at(m.grain, vec2(uv.x, 1. - uv.y) * m.grain_by, on.at, on.has, wide); }
    if (fine.ok) {
        color *= fine.tone;
        rough = max(rough + fine.rough, 0.03);
        if (fine.spread > 0.) { 
            rough = sqrt(sqrt(rough * rough * rough * rough + fine.spread));
            color *= 1. - 0.2 * fine.spread * (1. - clamp(metal, 0., 1.));
        }
        if (on.has) { fine.lean = on.turn * fine.lean; }
    }
    if (m.pics.z != NONE) {
        vec3 c = pic(m.pics.z, uv, false).xyz * 2. - 1.;
        o.bump = unit(vec3(c.xy * m.bumpy, max(c.z, 0.05)));
        o.bumped = true;
    }
    if (fine.ok) {
        // Both slopes one after the other.
        vec3 b = mix(vec3(0., 0., 1.), o.bump, bvec3(o.bumped));
        o.bump = unit(vec3(b.xy + fine.lean, b.z * sqrt(max(1. - dot(fine.lean, fine.lean), 0.05))));
        o.bumped = true;
    }
    o.soft = m.soft;
    // All of it or none: light that goes next to no way under finds no way out, and a dark line would lie where two tiles meet.
    if (m.soft_on != 0u && share_of(fine, m.soft_on) <= 0.5) { o.soft = 0.; }
    float k = (m.ior - 1.) / (m.ior + 1.);
    // Clear glass stays clear however the light got there: what is behind it is not guessed.
    float least = mix(least0, 0., m.glass > 0.);
    o.s = Surface(
        clamp(color, vec3(0.), vec3(1.)), clamp(metal, 0., 1.), m.sheen, max(clamp(rough * rough, 0., 1.), least),
        min(k * k * m.shine, 1.), m.coat, max(m.coat_rough * m.coat_rough, least), m.glass,
        ior, m.over, (m.flags & THIN) != 0u, false, m.table, m.table_ior
    );
    return o;
}

/// Where a ray meets a triangle (its way, and the two shares of the place on it); nought or less where it does not.
vec3 cut(Tri k, vec3 o, vec3 d) {
    vec3 e1 = k.b - k.a;
    vec3 e2 = k.c - k.a;
    vec3 q = cross(d, e2);
    float det = dot(e1, q);
    if (det == 0.) { return vec3(-1.); }
    vec3 s = (o - k.a) / det;
    float u = dot(s, q);
    vec3 c = cross(s, e1);
    float v = dot(d, c);
    if (!(u >= 0. && v >= 0. && u + v <= 1.)) { return vec3(-1.); }
    return vec3(dot(e2, c), u, v);
}

// What goes about has a tree for each part of its time, of boxes that hold each triangle all through that part. They lie
// side by side, `goes_wide` apart, each in a place of its own; a ray is followed through that of its own moment alone,
// from where it goes into the box of all that goes about to where it leaves it, and so meets none of the others.
struct Aside { vec3 shift; float from_; float to; };
Aside aside_of(vec3 o, vec3 d, float far) {
    vec2 s = boxed(S.goes_lo, S.goes_hi, o, d, far);
    return Aside(vec3(S.goes_wide * (moment_now().x + 1.), 0., 0.), s.x, s.y);
}
