// What light does where it meets a surface (surface.rs): a coat over metal, plastic, matte or glass.

const MIRROR = 0.0009;

struct Surface {
    color: vec3f, metal: f32,
    sheen: vec3f, alpha: f32,
    shine: f32, coat: f32, coat_alpha: f32, glass: f32,
    ior: f32, over: f32, thin: bool, bare: bool,
    /// Where its glass's table is, and for which side of what.
    table: u32, table_ior: f32,
}

/// The shares of the light each layer deals with, seen from one side, and what their tables say there.
struct Shares {
    matte: vec3f, coat: f32,
    metal: f32, shine: f32, glass: f32,
    /// What the whole of its coat and of its shine gives back.
    coated: f32, shone: f32,
    /// What one bounce gives, of its own roughness and its coat's.
    once: f32, coat_once: f32, keeps: f32,
    /// The chance of each being tried: coat, metal, shine, matte; glass has the rest.
    pick: vec4f, pick_glass: f32,
}

struct Bounce { ok: bool, way: vec3f, keep: vec3f, pdf: f32, alpha: f32, glass: bool }
struct Answer { f: vec3f, pdf: f32 }

fn matte(color: vec3f) -> Surface {
    return Surface(color, 0., vec3f(0.), 1., 0., 0., 1., 0., 1.5, 0., false, false, NONE, 1.5);
}

fn fresnel(cos_: f32, ior: f32) -> f32 {
    let c = min(abs(cos_), 1.);
    let g2 = ior * ior - 1. + c * c;
    if g2 <= 0. { return 1.; }
    let g = sqrt(g2);
    let a = (g - c) / (g + c);
    let b = (c * (g + c) - 1.) / (c * (g - c) + 1.);
    return min(0.5 * a * a * (1. + b * b), 1.);
}

fn five(x: f32) -> f32 { let y = clamp(1. - x, 0., 1.); let z = y * y; return z * z * y; }

fn facets(h: vec3f, a: f32) -> f32 {
    let q = (h.x * h.x + h.y * h.y) / (a * a) + h.z * h.z;
    return 1. / (PI * a * a * q * q);
}

fn hidden(v: vec3f, a: f32) -> f32 {
    let t2 = (v.x * v.x + v.y * v.y) / max(v.z * v.z, 1e-12);
    return (sqrt(1. + a * a * t2) - 1.) * 0.5;
}

fn facet(v: vec3f, a: f32, u: vec2f) -> vec3f {
    let s = unit(vec3f(v.x * a, v.y * a, v.z));
    let phi = u.x * TAU;
    let z = (1. - u.y) * (1. + s.z) - s.z;
    let q = sqrt(clamp(1. - z * z, 0., 1.));
    let h = vec3f(q * cos(phi), q * sin(phi), z) + s;
    return unit(vec3f(h.x * a, h.y * a, max(h.z, 1e-7)));
}

fn back(v: vec3f, h: vec3f) -> vec3f { return h * (2. * dot(v, h)) - v; }

/// `v` bent through a border facing `h`; all nought where all of it is thrown back.
fn bent(v: vec3f, h: vec3f, ior: f32) -> vec3f {
    let e = 1. / ior;
    let c = dot(v, h);
    let k = 1. - e * e * (1. - c * c);
    if k <= 0. { return vec3f(0.); }
    return h * (e * c - sqrt(k)) - v * e;
}

/// Read between the points of a table 32 by 32, two numbers each.
fn look(at: u32, cos_: f32, rough: f32) -> vec2f {
    let q = clamp(vec2f(cos_ * 32. - 0.5, rough * 31.), vec2f(0.), vec2f(30.999));
    let i = vec2u(q);
    let t = q - vec2f(i);
    let k = at + (i.y * 32u + i.x) * 2u;
    let a = mix(vec2f(f(k), f(k + 1u)), vec2f(f(k + 2u), f(k + 3u)), t.x);
    let b = mix(vec2f(f(k + 64u), f(k + 65u)), vec2f(f(k + 66u), f(k + 67u)), t.x);
    return mix(a, b, t.y);
}

fn more(once: f32, f0: f32) -> f32 { return 1. + f0 * (1. - once) / max(once, 0.05); }
fn more3(once: f32, f0: vec3f) -> vec3f { return 1. + f0 * ((1. - once) / max(once, 0.05)); }

fn shares(s: Surface, cos_: f32) -> Shares {
    var o: Shares;
    if s.coat > 0. {
        let t = look(S.table, cos_, sqrt(s.coat_alpha));
        o.coat_once = t.x + t.y;
        o.coated = s.coat * (0.04 * t.x + t.y) * more(o.coat_once, 0.04);
    }
    let t = look(S.table, cos_, sqrt(s.alpha));
    o.once = t.x + t.y;
    let shine = select(0., (s.shine * t.x + t.y) * more(o.once, s.shine), s.shine > 0.);
    let under = 1. - o.coated;
    let rest = under * (1. - s.metal);
    let solid = rest * (1. - s.glass);
    o.coat = s.coat;
    o.metal = under * s.metal;
    o.glass = rest * s.glass;
    o.shine = select(0., solid, s.shine > 0.);
    o.shone = o.shine * shine;
    o.keeps = 1.;
    if s.glass > 0. {
        if s.thin { o.keeps = o.once; } else if s.table != NONE {
            let k = look(s.table, cos_, sqrt(s.alpha));
            // Glass inside something else is between the two; the table is for one of them in air.
            o.keeps = max(select(k.y, k.x, (s.ior > 1.) == (s.table_ior > 1.)), 0.05);
        }
    }
    if !s.bare {
        o.matte = s.color * (solid * (1. - shine));
        // The nap takes the place of what is under it, so no light is made: more of it the more it is seen from the side.
        let nap = most(s.sheen);
        if nap > 0. {
            let c = clamp(1. - cos_, 0., 1.);
            o.matte = mix(o.matte, s.sheen * (solid * (1. - shine) / nap), nap * (0.06 + 0.94 * c * c * c));
        }
    }
    let w = vec4f(o.coated, o.metal * max(lum(s.color), 0.05), solid * shine, lum(o.matte));
    let sum = max(w.x + w.y + w.z + w.w + o.glass, 1e-6);
    // Each layer that is there is tried often enough not to be found by luck.
    let some = select(vec4f(0.), max(w / sum, vec4f(0.1)), w > vec4f(0.));
    let glass = select(0., max(o.glass / sum, 0.1), o.glass > 0.);
    let all = max(some.x + some.y + some.z + some.w + glass, 1e-6);
    o.pick = some / all;
    o.pick_glass = glass / all;
    return o;
}

/// About how much all but its matte part sends on.
fn rest_of(s: Surface, h: Shares) -> f32 { return h.coated + h.metal * lum(s.color) + h.shone + h.glass; }

fn is_mirror(s: Surface) -> bool {
    return s.alpha < MIRROR && (s.metal >= 1. || s.glass >= 1.) && (s.coat <= 0. || s.coat_alpha < MIRROR);
}

fn split(s: Surface, c: f32) -> f32 {
    if s.thin { let k = fresnel(c, max(s.ior, 1. / s.ior)); return 2. * k / (1. + k); }
    return fresnel(c, s.ior);
}

fn stain(s: Surface) -> vec3f { return select(sqrt(s.color), s.color, s.thin); }

struct Lobe { f: vec3f, pdf: f32 }
fn lobe(v: vec3f, l: vec3f, h: vec3f, far: f32, alpha: f32, once: f32, pick: f32, f0: vec3f, w: f32) -> Lobe {
    let d = facets(h, alpha) / (4. * v.z);
    let hv = hidden(v, alpha);
    let fr = f0 + (1. - f0) * far;
    return Lobe(fr * more3(once, f0) * (w * d / (1. + hv + hidden(l, alpha))), pick * d / (1. + hv));
}

/// What of the light from `l` is sent to `v`, and the chance of `bounce` taking `l`.
fn answer(s: Surface, h: Shares, v: vec3f, l: vec3f) -> Answer {
    var o = Answer(vec3f(0.), 0.);
    if v.z <= 0. || l.z == 0. { return o; }
    if l.z > 0. {
        let m = unit(v + l);
        let far = five(clamp(dot(v, m), 0., 1.));
        if h.pick.x > 0. && s.coat_alpha >= MIRROR {
            let k = lobe(v, l, m, far, s.coat_alpha, h.coat_once, h.pick.x, vec3f(0.04), h.coat);
            o.f += k.f; o.pdf += k.pdf;
        }
        if s.alpha >= MIRROR {
            if h.pick.y > 0. {
                let k = lobe(v, l, m, far, s.alpha, h.once, h.pick.y, s.color, h.metal);
                o.f += k.f; o.pdf += k.pdf;
            }
            if h.pick.z > 0. {
                let k = lobe(v, l, m, far, s.alpha, h.once, h.pick.z, vec3f(s.shine), h.shine);
                o.f += k.f; o.pdf += k.pdf;
            }
        }
        let c = l.z * OVER_PI * (1. - max(s.over, 0.));
        o.f += h.matte * c;
        o.pdf += h.pick.w * c;
    } else if s.over > 0. {
        let c = -l.z * OVER_PI * s.over;
        o.f += h.matte * c;
        o.pdf += h.pick.w * c;
    }
    if h.pick_glass > 0. && s.alpha >= MIRROR {
        let k = through(s, h, v, l);
        o.f += k.f * h.glass;
        o.pdf += k.pdf * h.pick_glass;
    }
    return o;
}

fn through(s: Surface, sh: Shares, v: vec3f, l: vec3f) -> Answer {
    let a = s.alpha;
    let same = l.z > 0.;
    let hv = 1. + hidden(v, a);
    if same || s.thin {
        let m = vec3f(l.x, l.y, abs(l.z));
        let h = unit(v + m);
        let k = split(s, dot(v, h));
        let p = facets(h, a) / (4. * v.z * hv) * select(1. - k, k, same);
        return Answer(select(stain(s), vec3f(1.), same) * (p * hv / (hv + hidden(m, a)) / sh.keeps), p);
    }
    var h = v + l * s.ior;
    if h.z < 0. { h = -h; }
    h = unit(h);
    let cv = dot(v, h);
    let cl = dot(l, h);
    if cv <= 0. || cl >= 0. { return Answer(vec3f(0.), 0.); }
    let q = cv + s.ior * cl;
    let turn = s.ior * s.ior * -cl / max(q * q, 1e-9);
    let p = facets(h, a) * max(cv, 0.) / (hv * max(v.z, 1e-7)) * turn * (1. - fresnel(cv, s.ior));
    return Answer(stain(s) * (p * hv / (hv + hidden(l, a)) / sh.keeps), p);
}

/// Where the light goes on from here, by chance. `pick0` chooses the layer.
fn bounce(s: Surface, h: Shares, v: vec3f, pick0: f32, u: vec2f, side: f32) -> Bounce {
    var o: Bounce;
    if v.z <= 0. { return o; }
    var pick = pick0;
    var layer = 4u;
    var share = h.pick_glass;
    for (var i = 0u; i < 4u; i++) {
        if pick < h.pick[i] { layer = i; share = h.pick[i]; break; }
        pick -= h.pick[i];
    }
    if share <= 0. { return o; }
    let alpha = select(select(s.alpha, s.coat_alpha, layer == 0u), 1., layer == 3u);
    o.glass = layer == 4u;
    if layer != 3u && alpha < MIRROR {
        var w = h.shine;
        var f0 = vec3f(s.shine);
        if layer == 0u { w = h.coat; f0 = vec3f(0.04); }
        if layer == 1u { w = h.metal; f0 = s.color; }
        o.way = vec3f(-v.x, -v.y, v.z);
        o.keep = f0 + (1. - f0) * five(v.z);
        if layer == 4u {
            w = h.glass;
            o.keep = vec3f(1.);
            if side >= split(s, v.z) {
                o.way = select(bent(v, vec3f(0., 0., 1.), s.ior), -v, vec3<bool>(s.thin));
                o.keep = stain(s);
            }
        }
        o.keep *= w / share;
        o.ok = o.way.z != 0.;
        return o;
    }
    var way: vec3f;
    if layer == 3u {
        way = cosine(u);
        if s.over > 0. && side < s.over { way.z = -way.z; }
    } else {
        let m = facet(v, alpha, u);
        if layer < 4u || side < split(s, dot(v, m)) {
            way = back(v, m);
            if way.z <= 0. { return o; }
        } else if s.thin {
            way = back(v, m);
            if way.z <= 0. { return o; }
            way.z = -way.z;
        } else {
            way = bent(v, m, s.ior);
            if way.z >= 0. { return o; }
        }
    }
    let a = answer(s, h, v, way);
    o.ok = a.pdf > 0.;
    o.way = way;
    o.keep = a.f / a.pdf;
    o.pdf = a.pdf;
    o.alpha = alpha;
    return o;
}
