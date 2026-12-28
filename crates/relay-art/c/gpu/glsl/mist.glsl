// The light in the air, found once before a picture is drawn (volume.rs, `Scene::light_air`): what lamps give each
// place, what each place sees all round it, that thrown on round after round, and what of it goes on to the eye.

/// How much light goes on from one way to another, the cosine between them given (Henyey and Greenstein), with a fifth
/// of it all ways alike.
float ahead(float g, float c) {
    float d = max(1. + g * g - 2. * g * c, 1e-4);
    return (0.8 * (1. - g * g) / (d * sqrt(d)) + 0.2) / (4. * PI);
}

/// The light of all lamps that gets to `p` in the air: with `to.w`, as much as goes on that way (`g` of it ahead);
/// without, all of it over all ways.
vec3 floating(vec3 p, vec4 to, float g, uint seed, uint many) {
    weigh_lights(p, vec4(0.));
    vec3 sum = vec3(0.);
    by_mean = true;
    for (uint i = 0u; i < many; i++) {
        r = sampler_at(seed, 0x61697221u, 7u, i);
        if (has(TRIS_GO | GLOWS_GO)) { timed(); }
        vec2 u = two();
        // Lamps are taken in turn, each as often as it is worth.
        float pick = min((float(i) + one()) / float(many), 0.999999);
        Aim a = aim_at(p, pick, u);
        if (!a.ok) { continue; }
        float reaches = mix(a.far * 0.9998, FAR, a.far >= FAR);
        float k = mix(1. / (4. * PI), ahead(g, -dot(a.way, to.xyz)), to.w != 0.);
        vec3 lets = unblocked(p, a.way, reaches, false).left;
        if (HAIRY && most(lets) > 0.) { lets *= hair_shade(p, a.way, reaches); }
        if (most(lets) > 0.) { lets *= air_lets(p, a.way, reaches); }
        // What the world gives a path finds as well: each has its share.
        float share_ = 1.;
        if (a.deep > 0.) {
            // Within a fire, what is next to a place would be all it got, now and then.
            float near_ = 0.3 * a.deep;
            share_ = a.far * a.far / (a.far * a.far + near_ * near_);
        } else if (to.w == 0. && !a.sole) {
            float b = 1. / (4. * PI);
            share_ = a.pdf * a.pdf / (a.pdf * a.pdf + b * b);
        }
        sum += a.glow * lets * (k * share_ / a.pdf);
    }
    by_mean = false;
    return sum / float(many);
}

struct Round { vec3 light; float far; bool front; };

/// What a place in the air sees one way.
Round around(vec3 p, vec3 d) {
    Met m = met(p, d, FAR, ALL, 0u);
    Round o = Round(vec3(0.), m.t, true);
    if (m.ok) {
        Tri c = tri_now(m.inst, m.face);
        o.front = dot(cross(c.b - c.a, c.c - c.a), d) < 0.;
    }
    if (has(CATCH) && d.z < 0. && p.z > S.catch_z) { o.far = min(o.far, (S.catch_z - p.z) / d.z); }
    Way w = {};
    w.o = p;
    w.d = d;
    w.keep = vec3(1.);
    w.flags = TOLD | LAST;
    w.last_p = p;
    w.last_pdf = 0.25 * OVER_PI;
    w.least = 0.25;
    w.parting = 1.;
    w.veil = 1.;
    w.bounced = 1u;
    t = w;
    brought = nothing();
    what = WALK;
    for (;;) {
        if (what == REST) { if (laters > 0u) { take_up(); } else { break; } }
        step();
    }
    o.light = dimmed(brought.light, S.clamp_);
    return o;
}

/// The haze's room of one kind, or a cloud's.
Room work_room(uint w) { if (w == 0u) { return air.lamps; } return air.cloud[w - 1u].lamps; }

/// Which way a place looked with its `k`th ray, `s` being its own number.
vec3 ray_way(uint s, uint k) {
    r = sampler_at(s, 11u, 3u, k);
    if (has(TRIS_GO | GLOWS_GO)) { timed(); }
    return ball(two());
}
uint seed_of(uint i, uint id) { return hash(S.seed ^ hash(i ^ id)); }

/// What lamps give each place of a coarse room, all ways alike, and what it sees all round it. `mode`: whose room.
#ifdef IS_MIST_AROUND
layout(local_size_x = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    Works w = air.works[C.mode];
    if (i >= w.many) { return; }
    Room room = work_room(C.mode);
    vec3 p = room_place(room, i);
    bool some = false;
    if (C.mode == 0u) { some = even(p) > 0.; } else {
        // A place of the coarse net is worth something when any of its smoke is near.
        vec3 half_ = 0.75 / room.per;
        for (uint k = 0u; k < 27u && !some; k++) { some = softly(C.mode - 1u, p + (vec3(uvec3(k % 3u, k / 3u % 3u, k / 9u)) - 1.) * half_) > 1e-3; }
    }
    uint from_ = w.rays + i * air.rays;
    vec4 l = vec4(0.);
    if (some) {
        uint s_ = seed_of(i, C.mode + 1u);
        l = vec4(floating(p, vec4(0.), 0., s_, air.lights), 1.);
        uint backs = 0u;
        for (uint k = 0u; k < air.rays; k++) {
            vec3 d = ray_way(s_, k);
            Round o = around(p, d);
            backs += mix(1u, 0u, o.front);
            rooms[from_ + k] = vec4(o.light, o.far);
        }
        // One within something solid is dark, and would darken the air beside it.
        some = backs * 4u <= air.rays * 3u;
    }
    if (!some) { rooms[from_].w = -1.; l = vec4(0.); }
    rooms[w.new_ + i] = l;
}
#endif

/// Each place gets what the others threw on in the round before.
#ifdef IS_MIST_ON
layout(local_size_x = 8) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    Works w = air.works[C.mode];
    if (i >= w.many) { return; }
    uint from_ = w.rays + i * air.rays;
    if (rooms[from_].w < 0.) { rooms[w.new_ + i] = vec4(0.); return; }
    vec3 p = room_place(work_room(C.mode), i);
    uint s_ = seed_of(i, C.mode + 1u);
    vec3 sum = vec3(0.);
    for (uint k = 0u; k < air.rays; k++) {
        vec4 q = rooms[from_ + k];
        Along a = along(p, ray_way(s_, k), q.w, WHO_SELF, 1.);
        sum += a.light + a.lets * q.xyz;
    }
    rooms[w.new_ + i] = vec4(sum * (1. / float(air.rays)), 1.);
}
#endif

/// What of the lamps goes on to the eye, finely. `mode`: nought for the eye's net through the haze, else whose cloud.
#ifdef IS_MIST_EYE
layout(local_size_x = 16) in;
vec3 net_place(uvec3 q);
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    vec3 p = {};
    float g = air.ahead;
    uint seed = 0x6579u;
    if (C.mode == 0u) {
        uvec3 n = air.net_n;
        if (i >= n.x * n.y * n.z) { return; }
        p = net_place(uvec3(i % n.x, i / n.x % n.y, i / (n.x * n.y)));
        if (even(p) <= 0.) { rooms[air.new_ + i] = vec4(0.); return; }
    } else {
        uint h = C.mode - 1u;
        Room o = air.cloud[h].eye;
        if (i >= o.n.x * o.n.y * o.n.z) { return; }
        p = room_place(o, i);
        vec3 half_ = 0.6 / o.per;
        bool some = softly(h, p) > 1e-4;
        for (uint c = 0u; c < 8u && !some; c++) { some = softly(h, p + mix(-half_, half_, equal((uvec3(c) & uvec3(1u, 2u, 4u)), uvec3(0u)))) > 1e-4; }
        if (!some) { rooms[air.new_ + i] = vec4(0.); return; }
        g = air.cloud[h].ahead;
        seed = 0x70756666u ^ h;
    }
    vec3 to = S.back;
    if (S.flat_ == 0u) { to = unit(S.at - p); }
    rooms[air.new_ + i] = vec4(floating(p, vec4(to, 1.), g, seed_of(i, seed), air.some), 1.);
}
#endif

vec3 net_place(uvec3 q) {
    vec3 n = vec3(air.net_n);
    float deep = air.net_near + (air.net_far - air.net_near) * ((float(q.z) + 0.5) / n.z);
    vec2 x = (vec2(q.xy) + 0.5) / n.xy;
    vec2 slope = vec2(x.x * 2. - 1., 1. - x.y * 2.) * S.sees + S.off;
    return S.at - S.back * deep + (S.right * slope.x + S.up * slope.y) * mix(deep, 1., S.flat_ != 0u);
}

/// Goes down each column of the net once for all rays that come by it.
#ifdef IS_MIST_DOWN
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    uvec3 n = air.net_n;
    if (i >= n.x * n.y) { return; }
    uvec2 at = uvec2(i % n.x, i / n.x);
    vec2 x = (vec2(at) + 0.5) / vec2(n.xy);
    vec2 slope = vec2(x.x * 2. - 1., 1. - x.y * 2.) * S.sees + S.off;
    // A ray to the side goes further from one depth to the next.
    float long_ = (air.net_far - air.net_near) / float(n.z) * mix(sqrt(1. + dot(slope, slope)), 1., S.flat_ != 0u);
    vec4 sum = vec4(0., 0., 0., 1.);
    rooms[air.net + i] = sum;
    for (uint z = 0u; z < n.z; z++) {
        vec3 p = net_place(uvec3(at, z));
        float k = within(p);
        if (k > 0.) {
            vec3 l = rooms[air.other + i + n.x * n.y * z].xyz + room_at(air.rest, p);
            float stops = 0.;
            vec3 gives = vec3(0.);
            for (uint y = 0u; y < air.layers; y++) {
                float s_ = k * layer_at(y, p) * billow(y, p);
                stops += s_;
                gives += s_ * layer_color(y, p) * l;
            }
            if (stops > 0.) {
                float go = exp(-stops * long_);
                sum = vec4(sum.xyz + gives * (sum.w * (1. - go) / stops), sum.w * go);
            }
        }
        rooms[air.net + i + n.x * n.y * (z + 1u)] = sum;
    }
}
#endif

const uint COPY = 4u;

/// Places evened out: `first` and `round` are from where and to where in `rooms`, `most` how many, `mode` what is done
/// (0: a place where nothing hangs takes light from those beside it, or the edges of a cloud would be dark; 1 to 3: each
/// with those beside it along one way, what luck there was in it goes; 4: as they are) and, from its fourth bit on,
/// whose room it is: works of the coarse rooms, then the net, then each cloud's own; 255 the net of a wide view (far.glsl).
#ifdef IS_MIST_EVEN
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = id.x;
    if (i >= C.most) { return; }
    uint from_ = C.first + i;
    vec4 old = rooms[from_];
    uint op = C.mode & 15u;
    vec4 new_ = old;
    if (op != COPY && !(op == 0u && old.w > 0.)) {
        uvec3 n = air.net_n;
        uint whose = C.mode >> 4u;
        if (whose == 255u) { n = far_n() + uvec3(0u, 0u, 1u); } else if (whose < 9u) { n = work_room(whose).n; } else if (whose > 9u) { n = air.cloud[whose - 10u].eye.n; }
        uvec3 q = uvec3(i % n.x, i / n.x % n.y, i / (n.x * n.y));
        uvec3 by = uvec3(1u, n.x, n.x * n.y);
        if (op == 0u) {
            vec4 sum = vec4(0.);
            for (uint k = 0u; k < 3u; k++) {
                if (q[k] > 0u) { vec4 x = rooms[from_ - by[k]]; if (x.w > 0.) { sum += x; } }
                if (q[k] + 1u < n[k]) { vec4 x = rooms[from_ + by[k]]; if (x.w > 0.) { sum += x; } }
            }
            if (sum.w > 0.) { new_ = sum / sum.w; }
        } else {
            uint k = op - 1u;
            vec4 a = rooms[mix(from_, from_ - by[k], q[k] > 0u)];
            vec4 b = rooms[mix(from_, from_ + by[k], q[k] + 1u < n[k])];
            new_ = old * 0.5 + (a + b) * 0.25;
        }
    }
    rooms[C.round + i] = new_;
}
#endif
