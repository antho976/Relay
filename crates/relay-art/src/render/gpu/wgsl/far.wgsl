// What lies behind a wide view as finely as it is drawn (sky.rs, `Plate`), and the air of one (far.rs): worked out once
// on a net of the eye's own, whose depths lie farther apart the farther off they are, and then only read.

/// What an eye sees behind all else.
fn see_behind(d: vec3f) -> vec3f {
    if WIDE {
        let u = seen_at(S.at + d).xy;
        if all(u >= vec2f(0.)) && all(u <= vec2f(1.)) {
            let n = vec2u(heap[S.plate], heap[S.plate + 1u]);
            let q = clamp(u * vec2f(n) - 0.5, vec2f(0.), vec2f(n) - 1.001);
            let i = vec2u(q);
            let x = q - vec2f(i);
            let a = S.plate + 2u + (i.y * n.x + i.x) * 3u;
            let b = a + n.x * 3u;
            return f3(a) * ((1. - x.x) * (1. - x.y)) + f3(a + 3u) * (x.x * (1. - x.y)) + f3(b) * ((1. - x.x) * x.y) + f3(b + 3u) * (x.x * x.y);
        }
    }
    return see_world(d);
}

// ------------------------------------------------------------------ the net

fn far_n() -> vec3u { return vec3u(heap[S.far], heap[S.far + 1u], heap[S.far + 2u]); }

/// How far off along the view a depth of the net is.
fn far_deep(z: f32) -> f32 {
    let u = z / f32(heap[S.far + 2u]);
    let near_ = f(S.far + 4u);
    // Even steps near by, then each so many times the last.
    return near_ * (exp(u * log(f(S.far + 5u) / near_)) - 1.) + near_ * u;
}

fn far_at(deep: f32) -> f32 {
    // The way back, by halves: it only rises.
    var a = 0.;
    var b = f32(heap[S.far + 2u]);
    for (var i = 0u; i < 12u; i++) {
        let m = (a + b) / 2.;
        if far_deep(m) < deep { a = m; } else { b = m; }
    }
    return (a + b) / 2.;
}

/// From the eye to a place, `z` deep in the net: the light sent on to it, and how much of what is there gets through. Of
/// all the air, or of the mist alone: what is seen past the end of everything is the sky, which has the air before it already.
fn far_sum(at: vec3f, z: f32, end: bool) -> vec4f {
    let n = far_n();
    let first = heap[S.far + 3u] + select(0u, n.x * n.y * (n.z + 1u), end);
    return placed_in(first, vec3u(n.xy, n.z + 1u), vec3f(at.xy * vec2f(n.xy), z + 0.5));
}

/// Along the eye's ray to what it met `gone` on, or to the end of all things: the light the air adds, and how much gets through.
fn far_along(o: vec3f, d: vec3f, gone: f32) -> vec4f {
    let all_ = f(S.far + 5u);
    let end = gone >= all_ * 50.;
    let there_ = seen_at(o + d * select(gone, all_, end));
    var z = f32(heap[S.far + 2u]);
    if !end { z = far_at(there_.z); }
    let v = far_sum(there_, z, end);
    // One that has come through a leaf or a pane has had what is before that already.
    let from_ = seen_at(o);
    var had = vec4f(0., 0., 0., 1.);
    if from_.z > f(S.far + 4u) * 0.5 { had = far_sum(from_, far_at(from_.z), end); }
    let k = max(had.w, 1e-4);
    return vec4f(max((v.xyz - had.xyz) / k, vec3f(0.)), clamp(v.w / k, 0., 1.));
}

// ------------------------------------------------------------------ how it comes to be

fn far_hg(g: f32, c: f32) -> f32 { let d = max(1. + g * g - 2. * g * c, 1e-4); return (1. - g * g) / (4. * PI * d * sqrt(d)); }
fn far_stir(q: vec3f) -> vec3f { return stir_at(heap[S.far + 15u], q); }

/// What a metre of the mist that lies low stops at a place.
fn far_low(at: vec3f) -> f32 {
    let w = S.far;
    let mist = f(w + 9u);
    let up = at.z - f(w + 10u);
    if mist <= 0. || up > mist * 6. { return 0.; }
    let uneven = f(w + 11u);
    let flat_ = f(w + 12u);
    let k = 3.2 / f(w + 14u);
    let q = vec3f(at.x * k, at.y * k, at.z * k * 1.6);
    let a = far_stir(q);
    let b = far_stir(vec3f(q.x * 2.3 + a.x * 0.6 + 5.2, q.y * 2.3 + a.y * 0.6, q.z * 2.3));
    let c = far_stir(vec3f(q.x * 5.1 + b.x * 0.5, q.y * 5.1 + b.y * 0.5 + 3.1, q.z * 5.1));
    let wave = a.z * 0.6 + b.x * 0.42 + c.y * 0.2;
    // Its top rises and falls; one that lies flat has a top like water, the other thins out upward.
    let top = mist * (1. + uneven * wave * (0.9 - 0.6 * flat_));
    let soft = exp(-max(up / max(top, 0.1), 0.) * 0.693147181 * 1.6);
    let edge = max(mist * 0.22, 0.5);
    let level = eased(edge, -edge, up - top);
    // Over it hang sheets of it, one above another, torn and thin: cold air lies in layers.
    let l = far_stir(vec3f(q.x * 0.55 + 9.3, q.y * 0.55, 2.7));
    var sheets = 0.;
    for (var j = 0u; j < 3u; j++) {
        let high = array<f32, 3>(1.8, 3.1, 4.6)[j];
        let t = (up / mist - high - 0.45 * l[(j + 1u) % 3u] - 0.10 * b[j]) / (0.10 + 0.03 * high);
        sheets += exp(-t * t) * eased(-0.10, 0.45, l[j] + 0.30 * a[j]);
    }
    // It gathers in banks, and between two the ground lies open.
    let g = far_stir(vec3f(q.x * 0.31 + 2.1, q.y * 0.31 + 7.7, 1.3));
    let bank = 0.10 + 1.75 * eased(-0.30, 0.42, g.x + 0.35 * a.y);
    let thick = (soft + (level - soft) * flat_ + sheets * 0.8 * uneven * (1. - flat_)) * (1. + uneven * (1. - flat_) * (bank - 1.));
    // Two thirds are hidden in as far as one sees.
    return thick * max(1. + uneven * (1. - flat_ * 0.6) * (b.y * 0.8 + c.x * 0.4), 0.05) / f(w + 13u);
}

/// And of the spray and mist that hang at places.
fn far_spray(at: vec3f) -> f32 {
    var sum = 0.;
    let list = heap[S.far + 23u];
    for (var i = 0u; i < heap[S.far + 19u]; i++) {
        let c = f3(list + i * 5u);
        let wide_ = f(list + i * 5u + 3u);
        let d = at - c;
        // Spray rises: higher than it goes down, and thinner there. A bank of mist as wide as a field lies on it.
        let e = vec3f(d.xy, d.z * select(1.6, 0.8 + 3.2 * eased(8., 60., wide_), d.z > 0.));
        let q = dot(e, e) / (wide_ * wide_);
        if q >= 1. { continue; }
        let k = 3.4 / wide_;
        let a = far_stir(vec3f(at.x * k, at.y * k, at.z * k * 0.8));
        let b = far_stir(vec3f(at.x * k * 2.6 + a.x * 0.5, at.y * k * 2.6 + 4.1, at.z * k * 2.2));
        let x = max((1. - q) * (1. - q) + 0.42 * a.z + 0.28 * b.x - 0.12, 0.) * (1. - q);
        sum += f(list + i * 5u + 4u) * x * 1.6 / wide_;
    }
    return sum;
}

/// Whether nothing at all is that way, clear or not.
fn all_free(o: vec3f, d: vec3f) -> bool {
    var q: ray_query;
    rayQueryInitialize(&q, tlas, RayDesc(FIRST_IS_ENOUGH | SOLID, MASK_ALL, 0., 1e30, o, d));
    while rayQueryProceed(&q) {}
    if rayQueryGetCommittedIntersection(&q).kind != RAY_QUERY_INTERSECTION_NONE { return false; }
    if GOING && has(TRIS_GO) {
        let by = aside_of(o, d, FAR);
        if by.to > by.from_ {
            var g: ray_query;
            rayQueryInitialize(&g, tlas, RayDesc(FIRST_IS_ENOUGH, MASK_GOES, by.from_, by.to, o + by.shift, d));
            while rayQueryProceed(&g) {
                let c = rayQueryGetCandidateIntersection(&g);
                if c.kind == RAY_QUERY_INTERSECTION_AABB && cut(tri_now(c.instance_custom_data, c.primitive_index), o, d).x > 0. { return false; }
            }
        }
    }
    return true;
}

/// Whether the sky is seen from a place, one way of many.
fn far_up(p: vec3f, at: vec2u, z: f32) -> f32 {
    let a = 6.2831853 * fract(f32(at.x) * 0.381966 + f32(at.y) * 0.2451223 + z * 0.618034);
    let h = 0.45 + 0.5 * fract(f32(at.x) * 0.5698403 + f32(at.y) * 0.7548777 + z * 0.4142136);
    let r = sqrt(1. - h * h);
    return select(0., 1., all_free(p, vec3f(cos(a) * r, sin(a) * r, h)));
}

/// Goes down a column of the net, once for all rays that come by it.
@compute @workgroup_size(64)
fn far_down(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    let w = S.far;
    let n = far_n();
    let across = n.x * n.y;
    if i >= across { return; }
    r.when = 0.;
    let at = vec2u(i % n.x, i / n.x);
    let x = (vec2f(at) + 0.5) / vec2f(n.xy);
    let slope = vec2f(x.x * 2. - 1., 1. - x.y * 2.) * S.sees + S.off;
    let aside_ = S.right * slope.x + S.up * slope.y;
    var slant_ = 1.;
    var d = -S.back;
    var from_ = S.at;
    if S.flat_ != 0u { from_ += aside_; } else {
        slant_ = sqrt(1. + dot(slope, slope));
        d = unit(aside_ - S.back);
    }
    let way = f3(w + 16u);
    let cos_ = dot(d, way);
    // Mist throws most of what comes on ahead, and is seen by light from every side besides.
    // What comes into the shade of a hill has been thrown about before: it has no way it goes, and none of the glow round the sun.
    let on_ahead = 0.55 * far_hg(0.72, cos_) + 0.45 * far_hg(0., cos_);
    let edge = f3(heap[w + 27u] + i * 6u);
    let blue = f3(heap[w + 27u] + i * 6u + 3u);
    let clean = f(w + 6u);
    let rays = f(w + 8u);
    var la = vec3f(0.);
    var ta = vec3f(1.);
    var lb = vec3f(0.);
    var tb = 1.;
    var lit_ = 1.;
    var open_ = 1.;
    if rays > 0. { open_ = (far_up(from_, at, 0.5) + far_up(from_, at, 1.5) + far_up(from_, at, 2.5) + far_up(from_, at, 3.5)) / 4.; }
    let first = heap[w + 3u];
    let second = first + across * (n.z + 1u);
    rooms[first + i] = vec4f(0., 0., 0., 1.);
    rooms[second + i] = vec4f(0., 0., 0., 1.);
    for (var z = 0u; z < n.z; z++) {
        let t0 = far_deep(f32(z));
        let t1 = far_deep(f32(z) + 1.);
        let u = 0.15 + 0.7 * fract(f32(at.x) * 0.7548777 + f32(at.y) * 0.5698403 + f32(z) * 0.618034);
        let go = (t1 - t0) * slant_;
        if rays > 0. {
            // Light is looked for anywhere in a step, or shafts would have steps; what hangs there is taken in its middle, or it would be in dots.
            let looks = from_ + d * ((t0 + (t1 - t0) * u) * slant_);
            // One look a place is rough: what was found before it counts too.
            lit_ = lit_ * 0.45 + select(0., 0.55, way.z > 0. && all_free(looks, way));
            open_ = open_ * 0.75 + far_up(looks, at, f32(z)) * 0.25;
        }
        let on = (t0 + t1) / 2. * slant_;
        let q = from_ + d * on;
        let sky_ = 1. - rays * (1. - open_);
        let sun = 1. - rays * (1. - lit_);
        // Clean air is thinner higher up, as slowly as hills are high.
        let c0 = clean * exp(-max(q.z - f(w + 7u), 0.) / 1400.);
        let m = far_low(q) + far_spray(q);
        let deep = 1. - exp(-on * clean);
        // Near by it is blue, far off it is the sky's own edge.
        let some = (blue * (1. - deep * lit_) + edge * (deep * lit_)) * ((0.42 + 0.58 * sun) * (0.25 + 0.75 * sky_));
        // Under leaves it has what comes through them and off the ground.
        let leaf = vec3f(0.92, 1., 0.55) * (1. - sky_);
        let whole = (f3(w + 20u) * ((lit_ * on_ahead + (sun - lit_) * far_hg(0., cos_)) * 0.92 + 0.012 * leaf) + f3(w + 24u) * (0.86 * sky_ + 0.17 * leaf)) * f3(w + 28u);
        let by = c0 * vec3f(0.78, 1., 1.42);
        let e = by + m;
        let gone = 1. - exp(-e * go);
        la += ta * gone * (some * by + whole * m) / max(e, vec3f(1e-12));
        ta *= 1. - gone;
        let less = exp(-m * go);
        lb += whole * (tb * (1. - less));
        tb *= less;
        let left = ta.x * ta.y * ta.z;
        rooms[first + i + across * (z + 1u)] = vec4f(la, select(0., pow(left, 1. / 3.), left > 0.));
        rooms[second + i + across * (z + 1u)] = vec4f(lb, tb);
    }
}
