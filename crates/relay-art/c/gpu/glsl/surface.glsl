// What light does where it meets a surface (render/surface.c): a coat over metal, plastic, matte or glass.

const float MIRROR = 0.0009;

struct Surface {
    vec3 color; float metal;
    vec3 sheen; float alpha;
    float shine; float coat; float coat_alpha; float glass;
    float ior; float over; bool thin; bool bare;
    /// Where its glass's table is, and for which side of what.
    uint table; float table_ior;
};

/// The shares of the light each layer deals with, seen from one side, and what their tables say there.
struct Shares {
    vec3 matte; float coat;
    float metal; float shine; float glass;
    /// What the whole of its coat and of its shine gives back.
    float coated; float shone;
    /// What one bounce gives, of its own roughness and its coat's.
    float once; float coat_once; float keeps;
    /// The chance of each being tried: coat, metal, shine, matte; glass has the rest.
    vec4 pick; float pick_glass;
};

struct Bounce { bool ok; vec3 way; vec3 keep; float pdf; float alpha; bool glass; };
struct Answer { vec3 f; float pdf; };

Surface matte(vec3 color) {
    return Surface(color, 0., vec3(0.), 1., 0., 0., 1., 0., 1.5, 0., false, false, NONE, 1.5);
}

float fresnel(float cos_, float ior) {
    float c = min(abs(cos_), 1.);
    float g2 = ior * ior - 1. + c * c;
    if (g2 <= 0.) { return 1.; }
    float g = sqrt(g2);
    float a = (g - c) / (g + c);
    float b = (c * (g + c) - 1.) / (c * (g - c) + 1.);
    return min(0.5 * a * a * (1. + b * b), 1.);
}

float five(float x) { float y = clamp(1. - x, 0., 1.); float z = y * y; return z * z * y; }

float facets(vec3 h, float a) {
    float q = (h.x * h.x + h.y * h.y) / (a * a) + h.z * h.z;
    return 1. / (PI * a * a * q * q);
}

float hidden(vec3 v, float a) {
    float t2 = (v.x * v.x + v.y * v.y) / max(v.z * v.z, 1e-12);
    return (sqrt(1. + a * a * t2) - 1.) * 0.5;
}

vec3 facet(vec3 v, float a, vec2 u) {
    vec3 s = unit(vec3(v.x * a, v.y * a, v.z));
    float phi = u.x * TAU;
    float z = (1. - u.y) * (1. + s.z) - s.z;
    float q = sqrt(clamp(1. - z * z, 0., 1.));
    vec3 h = vec3(q * cos(phi), q * sin(phi), z) + s;
    return unit(vec3(h.x * a, h.y * a, max(h.z, 1e-7)));
}

vec3 back(vec3 v, vec3 h) { return h * (2. * dot(v, h)) - v; }

/// `v` bent through a border facing `h`; all nought where all of it is thrown back.
vec3 bent(vec3 v, vec3 h, float ior) {
    float e = 1. / ior;
    float c = dot(v, h);
    float k = 1. - e * e * (1. - c * c);
    if (k <= 0.) { return vec3(0.); }
    return h * (e * c - sqrt(k)) - v * e;
}

/// Read between the points of a table 32 by 32, two numbers each.
vec2 look(uint at, float cos_, float rough) {
    vec2 q = clamp(vec2(cos_ * 32. - 0.5, rough * 31.), vec2(0.), vec2(30.999));
    uvec2 i = to_uvec2(q);
    vec2 t = q - vec2(i);
    uint k = at + (i.y * 32u + i.x) * 2u;
    vec2 a = mix(vec2(f(k), f(k + 1u)), vec2(f(k + 2u), f(k + 3u)), t.x);
    vec2 b = mix(vec2(f(k + 64u), f(k + 65u)), vec2(f(k + 66u), f(k + 67u)), t.x);
    return mix(a, b, t.y);
}

float more(float once, float f0) { return 1. + f0 * (1. - once) / max(once, 0.05); }
vec3 more3(float once, vec3 f0) { return 1. + f0 * ((1. - once) / max(once, 0.05)); }

Shares shares(Surface s, float cos_) {
    Shares o = {};
    if (s.coat > 0.) {
        vec2 t = look(S.table, cos_, sqrt(s.coat_alpha));
        o.coat_once = t.x + t.y;
        o.coated = s.coat * (0.04 * t.x + t.y) * more(o.coat_once, 0.04);
    }
    vec2 t = look(S.table, cos_, sqrt(s.alpha));
    o.once = t.x + t.y;
    float shine = mix(0., (s.shine * t.x + t.y) * more(o.once, s.shine), s.shine > 0.);
    float under = 1. - o.coated;
    float rest = under * (1. - s.metal);
    float solid = rest * (1. - s.glass);
    o.coat = s.coat;
    o.metal = under * s.metal;
    o.glass = rest * s.glass;
    o.shine = mix(0., solid, s.shine > 0.);
    o.shone = o.shine * shine;
    o.keeps = 1.;
    if (s.glass > 0.) {
        if (s.thin) { o.keeps = o.once; } else if (s.table != NONE) {
            vec2 k = look(s.table, cos_, sqrt(s.alpha));
            // Glass inside something else is between the two; the table is for one of them in air.
            o.keeps = max(mix(k.y, k.x, (s.ior > 1.) == (s.table_ior > 1.)), 0.05);
        }
    }
    if (!s.bare) {
        o.matte = s.color * (solid * (1. - shine));
        // The nap takes the place of what is under it, so no light is made: more of it the more it is seen from the side.
        float nap = most(s.sheen);
        if (nap > 0.) {
            float c = clamp(1. - cos_, 0., 1.);
            o.matte = mix(o.matte, s.sheen * (solid * (1. - shine) / nap), nap * (0.06 + 0.94 * c * c * c));
        }
    }
    vec4 w = vec4(o.coated, o.metal * max(lum(s.color), 0.05), solid * shine, lum(o.matte));
    float sum = max(w.x + w.y + w.z + w.w + o.glass, 1e-6);
    // Each layer that is there is tried often enough not to be found by luck.
    vec4 some = mix(vec4(0.), max(w / sum, vec4(0.1)), greaterThan(w, vec4(0.)));
    float glass = mix(0., max(o.glass / sum, 0.1), o.glass > 0.);
    float all = max(some.x + some.y + some.z + some.w + glass, 1e-6);
    o.pick = some / all;
    o.pick_glass = glass / all;
    return o;
}

/// About how much all but its matte part sends on.
float rest_of(Surface s, Shares h) { return h.coated + h.metal * lum(s.color) + h.shone + h.glass; }

bool is_mirror(Surface s) {
    return s.alpha < MIRROR && (s.metal >= 1. || s.glass >= 1.) && (s.coat <= 0. || s.coat_alpha < MIRROR);
}

float split(Surface s, float c) {
    if (s.thin) { float k = fresnel(c, max(s.ior, 1. / s.ior)); return 2. * k / (1. + k); }
    return fresnel(c, s.ior);
}

vec3 stain(Surface s) { return mix(sqrt(s.color), s.color, bvec3(s.thin)); }

struct Lobe { vec3 f; float pdf; };
Lobe lobe(vec3 v, vec3 l, vec3 h, float far, float alpha, float once, float pick, vec3 f0, float w) {
    float d = facets(h, alpha) / (4. * v.z);
    float hv = hidden(v, alpha);
    vec3 fr = f0 + (1. - f0) * far;
    return Lobe(fr * more3(once, f0) * (w * d / (1. + hv + hidden(l, alpha))), pick * d / (1. + hv));
}

Answer through(Surface s, Shares sh, vec3 v, vec3 l);
/// What of the light from `l` is sent to `v`, and the chance of `bounce` taking `l`.
Answer answer(Surface s, Shares h, vec3 v, vec3 l) {
    Answer o = Answer(vec3(0.), 0.);
    if (v.z <= 0. || l.z == 0.) { return o; }
    if (l.z > 0.) {
        vec3 m = unit(v + l);
        float far = five(clamp(dot(v, m), 0., 1.));
        if (h.pick.x > 0. && s.coat_alpha >= MIRROR) {
            Lobe k = lobe(v, l, m, far, s.coat_alpha, h.coat_once, h.pick.x, vec3(0.04), h.coat);
            o.f += k.f; o.pdf += k.pdf;
        }
        if (s.alpha >= MIRROR) {
            if (h.pick.y > 0.) {
                Lobe k = lobe(v, l, m, far, s.alpha, h.once, h.pick.y, s.color, h.metal);
                o.f += k.f; o.pdf += k.pdf;
            }
            if (h.pick.z > 0.) {
                Lobe k = lobe(v, l, m, far, s.alpha, h.once, h.pick.z, vec3(s.shine), h.shine);
                o.f += k.f; o.pdf += k.pdf;
            }
        }
        float c = l.z * OVER_PI * (1. - max(s.over, 0.));
        o.f += h.matte * c;
        o.pdf += h.pick.w * c;
    } else if (s.over > 0.) {
        float c = -l.z * OVER_PI * s.over;
        o.f += h.matte * c;
        o.pdf += h.pick.w * c;
    }
    if (h.pick_glass > 0. && s.alpha >= MIRROR) {
        Answer k = through(s, h, v, l);
        o.f += k.f * h.glass;
        o.pdf += k.pdf * h.pick_glass;
    }
    return o;
}

Answer through(Surface s, Shares sh, vec3 v, vec3 l) {
    float a = s.alpha;
    bool same = l.z > 0.;
    float hv = 1. + hidden(v, a);
    if (same || s.thin) {
        vec3 m = vec3(l.x, l.y, abs(l.z));
        vec3 h = unit(v + m);
        float k = split(s, dot(v, h));
        float p = facets(h, a) / (4. * v.z * hv) * mix(1. - k, k, same);
        return Answer(mix(stain(s), vec3(1.), bvec3(same)) * (p * hv / (hv + hidden(m, a)) / sh.keeps), p);
    }
    vec3 h = v + l * s.ior;
    if (h.z < 0.) { h = -h; }
    h = unit(h);
    float cv = dot(v, h);
    float cl = dot(l, h);
    if (cv <= 0. || cl >= 0.) { return Answer(vec3(0.), 0.); }
    float q = cv + s.ior * cl;
    float turn = s.ior * s.ior * -cl / max(q * q, 1e-9);
    float p = facets(h, a) * max(cv, 0.) / (hv * max(v.z, 1e-7)) * turn * (1. - fresnel(cv, s.ior));
    return Answer(stain(s) * (p * hv / (hv + hidden(l, a)) / sh.keeps), p);
}

/// Where the light goes on from here, by chance. `pick0` chooses the layer.
Bounce bounce(Surface s, Shares h, vec3 v, float pick0, vec2 u, float side) {
    Bounce o = {};
    if (v.z <= 0.) { return o; }
    float pick = pick0;
    uint layer = 4u;
    float share = h.pick_glass;
    for (uint i = 0u; i < 4u; i++) {
        if (pick < h.pick[i]) { layer = i; share = h.pick[i]; break; }
        pick -= h.pick[i];
    }
    if (share <= 0.) { return o; }
    float alpha = mix(mix(s.alpha, s.coat_alpha, layer == 0u), 1., layer == 3u);
    o.glass = layer == 4u;
    if (layer != 3u && alpha < MIRROR) {
        float w = h.shine;
        vec3 f0 = vec3(s.shine);
        if (layer == 0u) { w = h.coat; f0 = vec3(0.04); }
        if (layer == 1u) { w = h.metal; f0 = s.color; }
        o.way = vec3(-v.x, -v.y, v.z);
        o.keep = f0 + (1. - f0) * five(v.z);
        if (layer == 4u) {
            w = h.glass;
            o.keep = vec3(1.);
            if (side >= split(s, v.z)) {
                o.way = mix(bent(v, vec3(0., 0., 1.), s.ior), -v, bvec3(s.thin));
                o.keep = stain(s);
            }
        }
        o.keep *= w / share;
        o.ok = o.way.z != 0.;
        return o;
    }
    vec3 way = vec3(0.);
    if (layer == 3u) {
        way = cosine(u);
        if (s.over > 0. && side < s.over) { way.z = -way.z; }
    } else {
        vec3 m = facet(v, alpha, u);
        if (layer < 4u || side < split(s, dot(v, m))) {
            way = back(v, m);
            if (way.z <= 0.) { return o; }
        } else if (s.thin) {
            way = back(v, m);
            if (way.z <= 0.) { return o; }
            way.z = -way.z;
        } else {
            way = bent(v, m, s.ior);
            if (way.z >= 0.) { return o; }
        }
    }
    Answer a = answer(s, h, v, way);
    o.ok = a.pdf > 0.;
    o.way = way;
    o.keep = a.f / a.pdf;
    o.pdf = a.pdf;
    o.alpha = alpha;
    return o;
}
