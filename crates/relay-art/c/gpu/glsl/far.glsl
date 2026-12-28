// What lies behind a wide view as finely as it is drawn (render/sky.h, `Plate`), and the air of one (render/far.c): worked out once
// on a net of the eye's own, whose depths lie farther apart the farther off they are, and then only read.

/// What an eye sees behind all else.
vec3 see_behind(vec3 d) {
    if (WIDE) {
        vec2 u = seen_at(S.at + d).xy;
        if (all(greaterThanEqual(u, vec2(0.))) && all(lessThanEqual(u, vec2(1.)))) {
            uvec2 n = uvec2(heap[S.plate], heap[S.plate + 1u]);
            vec2 q = clamp(u * vec2(n) - 0.5, vec2(0.), vec2(n) - 1.001);
            uvec2 i = to_uvec2(q);
            vec2 x = q - vec2(i);
            uint a = S.plate + 2u + (i.y * n.x + i.x) * 3u;
            uint b = a + n.x * 3u;
            return f3(a) * ((1. - x.x) * (1. - x.y)) + f3(a + 3u) * (x.x * (1. - x.y)) + f3(b) * ((1. - x.x) * x.y) + f3(b + 3u) * (x.x * x.y);
        }
    }
    return see_world(d);
}

// ------------------------------------------------------------------ the net

uvec3 far_n() { return uvec3(heap[S.far], heap[S.far + 1u], heap[S.far + 2u]); }

/// How far off along the view a depth of the net is.
float far_deep(float z) {
    float u = z / float(heap[S.far + 2u]);
    float near_ = f(S.far + 4u);
    // Even steps near by, then each so many times the last.
    return near_ * (exp(u * log(f(S.far + 5u) / near_)) - 1.) + near_ * u;
}

float far_at(float deep) {
    // The way back, by halves: it only rises.
    float a = 0.;
    float b = float(heap[S.far + 2u]);
    for (uint i = 0u; i < 12u; i++) {
        float m = (a + b) / 2.;
        if (far_deep(m) < deep) { a = m; } else { b = m; }
    }
    return (a + b) / 2.;
}

/// From the eye to a place, `z` deep in the net: the light sent on to it, and how much of what is there gets through. Of
/// all the air, or of the mist alone: what is seen past the end of everything is the sky, which has the air before it already.
vec4 far_sum(vec3 at, float z, bool end) {
    uvec3 n = far_n();
    uint first = heap[S.far + 3u] + mix(0u, n.x * n.y * (n.z + 1u), end);
    return placed_in(first, uvec3(n.xy, n.z + 1u), vec3(at.xy * vec2(n.xy), z + 0.5));
}

/// Along the eye's ray to what it met `gone` on, or to the end of all things: the light the air adds, and how much gets through.
vec4 far_along(vec3 o, vec3 d, float gone) {
    float all_ = f(S.far + 5u);
    bool end = gone >= all_ * 50.;
    vec3 there_ = seen_at(o + d * mix(gone, all_, end));
    float z = float(heap[S.far + 2u]);
    if (!end) { z = far_at(there_.z); }
    vec4 v = far_sum(there_, z, end);
    // One that has come through a leaf or a pane has had what is before that already.
    vec3 from_ = seen_at(o);
    vec4 had = vec4(0., 0., 0., 1.);
    if (from_.z > f(S.far + 4u) * 0.5) { had = far_sum(from_, far_at(from_.z), end); }
    float k = max(had.w, 1e-4);
    return vec4(max((v.xyz - had.xyz) / k, vec3(0.)), clamp(v.w / k, 0., 1.));
}

// ------------------------------------------------------------------ how it comes to be

float far_hg(float g, float c) { float d = max(1. + g * g - 2. * g * c, 1e-4); return (1. - g * g) / (4. * PI * d * sqrt(d)); }
vec3 far_stir(vec3 q) { return stir_at(heap[S.far + 15u], q); }

/// What a metre of the mist that lies low stops at a place.
float far_low(vec3 at) {
    uint w = S.far;
    float mist = f(w + 9u);
    float up = at.z - f(w + 10u);
    if (mist <= 0. || up > mist * 6.) { return 0.; }
    float uneven = f(w + 11u);
    float flat_ = f(w + 12u);
    float k = 3.2 / f(w + 14u);
    vec3 q = vec3(at.x * k, at.y * k, at.z * k * 1.6);
    vec3 a = far_stir(q);
    vec3 b = far_stir(vec3(q.x * 2.3 + a.x * 0.6 + 5.2, q.y * 2.3 + a.y * 0.6, q.z * 2.3));
    vec3 c = far_stir(vec3(q.x * 5.1 + b.x * 0.5, q.y * 5.1 + b.y * 0.5 + 3.1, q.z * 5.1));
    float wave = a.z * 0.6 + b.x * 0.42 + c.y * 0.2;
    // Its top rises and falls; one that lies flat has a top like water, the other thins out upward.
    float top = mist * (1. + uneven * wave * (0.9 - 0.6 * flat_));
    float soft = exp(-max(up / max(top, 0.1), 0.) * 0.693147181 * 1.6);
    float edge = max(mist * 0.22, 0.5);
    float level = eased(edge, -edge, up - top);
    // Over it hang sheets of it, one above another, torn and thin: cold air lies in layers.
    vec3 l = far_stir(vec3(q.x * 0.55 + 9.3, q.y * 0.55, 2.7));
    float sheets = 0.;
    for (uint j = 0u; j < 3u; j++) {
        float high = float[3](1.8, 3.1, 4.6)[j];
        float t = (up / mist - high - 0.45 * l[(j + 1u) % 3u] - 0.10 * b[j]) / (0.10 + 0.03 * high);
        sheets += exp(-t * t) * eased(-0.10, 0.45, l[j] + 0.30 * a[j]);
    }
    // It gathers in banks, and between two the ground lies open.
    vec3 g = far_stir(vec3(q.x * 0.31 + 2.1, q.y * 0.31 + 7.7, 1.3));
    float bank = 0.10 + 1.75 * eased(-0.30, 0.42, g.x + 0.35 * a.y);
    float thick = (soft + (level - soft) * flat_ + sheets * 0.8 * uneven * (1. - flat_)) * (1. + uneven * (1. - flat_) * (bank - 1.));
    // Two thirds are hidden in as far as one sees.
    return thick * max(1. + uneven * (1. - flat_ * 0.6) * (b.y * 0.8 + c.x * 0.4), 0.05) / f(w + 13u);
}

/// And of the spray and mist that hang at places.
float far_spray(vec3 at) {
    float sum = 0.;
    uint list = heap[S.far + 23u];
    for (uint i = 0u; i < heap[S.far + 19u]; i++) {
        vec3 c = f3(list + i * 5u);
        float wide_ = f(list + i * 5u + 3u);
        vec3 d = at - c;
        // Spray rises: higher than it goes down, and thinner there. A bank of mist as wide as a field lies on it.
        vec3 e = vec3(d.xy, d.z * mix(1.6, 0.8 + 3.2 * eased(8., 60., wide_), d.z > 0.));
        float q = dot(e, e) / (wide_ * wide_);
        if (q >= 1.) { continue; }
        float k = 3.4 / wide_;
        vec3 a = far_stir(vec3(at.x * k, at.y * k, at.z * k * 0.8));
        vec3 b = far_stir(vec3(at.x * k * 2.6 + a.x * 0.5, at.y * k * 2.6 + 4.1, at.z * k * 2.2));
        float x = max((1. - q) * (1. - q) + 0.42 * a.z + 0.28 * b.x - 0.12, 0.) * (1. - q);
        sum += f(list + i * 5u + 4u) * x * 1.6 / wide_;
    }
    return sum;
}

/// Whether nothing at all is that way, clear or not.
bool all_free(vec3 o, vec3 d) {
    rayQueryEXT q;
    rayQueryInitializeEXT(q, tlas, FIRST_IS_ENOUGH | SOLID, MASK_ALL, o, 0., d, 1e30);
    while (rayQueryProceedEXT(q)) {}
    if (Q_KIND(q, true) != gl_RayQueryCommittedIntersectionNoneEXT) { return false; }
    if (GOING && has(TRIS_GO)) {
        Aside by = aside_of(o, d, FAR);
        if (by.to > by.from_) {
            rayQueryEXT g;
            rayQueryInitializeEXT(g, tlas, FIRST_IS_ENOUGH, MASK_GOES, o + by.shift, by.from_, d, by.to);
            while (rayQueryProceedEXT(g)) {
                if (Q_KIND(g, false) == gl_RayQueryCandidateIntersectionAABBEXT && cut(tri_now(Q_INST(g, false), Q_FACE(g, false)), o, d).x > 0.) { return false; }
            }
        }
    }
    return true;
}

/// Whether the sky is seen from a place, one way of many.
float far_up(vec3 p, uvec2 at, float z) {
    float a = 6.2831853 * fract(float(at.x) * 0.381966 + float(at.y) * 0.2451223 + z * 0.618034);
    float h = 0.45 + 0.5 * fract(float(at.x) * 0.5698403 + float(at.y) * 0.7548777 + z * 0.4142136);
    float r = sqrt(1. - h * h);
    return mix(0., 1., all_free(p, vec3(cos(a) * r, sin(a) * r, h)));
}

/// Goes down a column of the net, once for all rays that come by it.
#ifdef IS_FAR_DOWN
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    uint w = S.far;
    uvec3 n = far_n();
    uint across = n.x * n.y;
    if (i >= across) { return; }
    r.when = 0.;
    uvec2 at = uvec2(i % n.x, i / n.x);
    vec2 x = (vec2(at) + 0.5) / vec2(n.xy);
    vec2 slope = vec2(x.x * 2. - 1., 1. - x.y * 2.) * S.sees + S.off;
    vec3 aside_ = S.right * slope.x + S.up * slope.y;
    float slant_ = 1.;
    vec3 d = -S.back;
    vec3 from_ = S.at;
    if (S.flat_ != 0u) { from_ += aside_; } else {
        slant_ = sqrt(1. + dot(slope, slope));
        d = unit(aside_ - S.back);
    }
    vec3 way = f3(w + 16u);
    float cos_ = dot(d, way);
    // Mist throws most of what comes on ahead, and is seen by light from every side besides.
    // What comes into the shade of a hill has been thrown about before: it has no way it goes, and none of the glow round the sun.
    float on_ahead = 0.55 * far_hg(0.72, cos_) + 0.45 * far_hg(0., cos_);
    vec3 edge = f3(heap[w + 27u] + i * 6u);
    vec3 blue = f3(heap[w + 27u] + i * 6u + 3u);
    float clean = f(w + 6u);
    float rays = f(w + 8u);
    vec3 la = vec3(0.);
    vec3 ta = vec3(1.);
    vec3 lb = vec3(0.);
    float tb = 1.;
    float lit_ = 1.;
    float open_ = 1.;
    if (rays > 0.) { open_ = (far_up(from_, at, 0.5) + far_up(from_, at, 1.5) + far_up(from_, at, 2.5) + far_up(from_, at, 3.5)) / 4.; }
    uint first = heap[w + 3u];
    uint second = first + across * (n.z + 1u);
    rooms[first + i] = vec4(0., 0., 0., 1.);
    rooms[second + i] = vec4(0., 0., 0., 1.);
    for (uint z = 0u; z < n.z; z++) {
        float t0 = far_deep(float(z));
        float t1 = far_deep(float(z) + 1.);
        float u = 0.15 + 0.7 * fract(float(at.x) * 0.7548777 + float(at.y) * 0.5698403 + float(z) * 0.618034);
        float go = (t1 - t0) * slant_;
        if (rays > 0.) {
            // Light is looked for anywhere in a step, or shafts would have steps; what hangs there is taken in its middle, or it would be in dots.
            vec3 looks = from_ + d * ((t0 + (t1 - t0) * u) * slant_);
            // One look a place is rough: what was found before it counts too.
            lit_ = lit_ * 0.45 + mix(0., 0.55, way.z > 0. && all_free(looks, way));
            open_ = open_ * 0.75 + far_up(looks, at, float(z)) * 0.25;
        }
        float on = (t0 + t1) / 2. * slant_;
        vec3 q = from_ + d * on;
        float sky_ = 1. - rays * (1. - open_);
        float sun = 1. - rays * (1. - lit_);
        // Clean air is thinner higher up, as slowly as hills are high.
        float c0 = clean * exp(-max(q.z - f(w + 7u), 0.) / 1400.);
        float m = far_low(q) + far_spray(q);
        float deep = 1. - exp(-on * clean);
        // Near by it is blue, far off it is the sky's own edge.
        vec3 some = (blue * (1. - deep * lit_) + edge * (deep * lit_)) * ((0.42 + 0.58 * sun) * (0.25 + 0.75 * sky_));
        // Under leaves it has what comes through them and off the ground.
        vec3 leaf = vec3(0.92, 1., 0.55) * (1. - sky_);
        vec3 whole = (f3(w + 20u) * ((lit_ * on_ahead + (sun - lit_) * far_hg(0., cos_)) * 0.92 + 0.012 * leaf) + f3(w + 24u) * (0.86 * sky_ + 0.17 * leaf)) * f3(w + 28u);
        vec3 by = c0 * vec3(0.78, 1., 1.42);
        vec3 e = by + m;
        vec3 gone = 1. - exp(-e * go);
        la += ta * gone * (some * by + whole * m) / max(e, vec3(1e-12));
        ta *= 1. - gone;
        float less = exp(-m * go);
        lb += whole * (tb * (1. - less));
        tb *= less;
        float left = ta.x * ta.y * ta.z;
        rooms[first + i + across * (z + 1u)] = vec4(la, mix(0., pow(left, 1. / 3.), left > 0.));
        rooms[second + i + across * (z + 1u)] = vec4(lb, tb);
    }
}
#endif
