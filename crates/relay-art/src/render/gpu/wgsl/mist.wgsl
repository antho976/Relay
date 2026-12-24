// The light in the air, found once before a picture is drawn (volume.rs, `Scene::light_air`): what lamps give each
// place, what each place sees all round it, that thrown on round after round, and what of it goes on to the eye.

/// How much light goes on from one way to another, the cosine between them given (Henyey and Greenstein), with a fifth
/// of it all ways alike.
fn ahead(g: f32, c: f32) -> f32 {
    let d = max(1. + g * g - 2. * g * c, 1e-4);
    return (0.8 * (1. - g * g) / (d * sqrt(d)) + 0.2) / (4. * PI);
}

/// The light of all lamps that gets to `p` in the air: with `to.w`, as much as goes on that way (`g` of it ahead);
/// without, all of it over all ways.
fn floating(p: vec3f, to: vec4f, g: f32, seed: u32, many: u32) -> vec3f {
    weigh_lights(p, vec4f(0.));
    var sum = vec3f(0.);
    by_mean = true;
    for (var i = 0u; i < many; i++) {
        r = sampler_at(seed, 0x61697221u, 7u, i);
        if has(TRIS_GO | GLOWS_GO) { timed(); }
        let u = two();
        // Lamps are taken in turn, each as often as it is worth.
        let pick = min((f32(i) + one()) / f32(many), 0.999999);
        let a = aim_at(p, pick, u);
        if !a.ok { continue; }
        let reaches = select(a.far * 0.9998, FAR, a.far >= FAR);
        let k = select(1. / (4. * PI), ahead(g, -dot(a.way, to.xyz)), to.w != 0.);
        var lets = unblocked(p, a.way, reaches, false).left;
        if HAIRY && most(lets) > 0. { lets *= hair_shade(p, a.way, reaches); }
        if most(lets) > 0. { lets *= air_lets(p, a.way, reaches); }
        // What the world gives a path finds as well: each has its share.
        var share_ = 1.;
        if a.deep > 0. {
            // Within a fire, what is next to a place would be all it got, now and then.
            let near_ = 0.3 * a.deep;
            share_ = a.far * a.far / (a.far * a.far + near_ * near_);
        } else if to.w == 0. && !a.sole {
            let b = 1. / (4. * PI);
            share_ = a.pdf * a.pdf / (a.pdf * a.pdf + b * b);
        }
        sum += a.glow * lets * (k * share_ / a.pdf);
    }
    by_mean = false;
    return sum / f32(many);
}

struct Round { light: vec3f, far: f32, front: bool }

/// What a place in the air sees one way.
fn around(p: vec3f, d: vec3f) -> Round {
    let m = met(p, d, FAR, ALL, 0u);
    var o = Round(vec3f(0.), m.t, true);
    if m.ok {
        let c = tri_now(m.inst, m.face);
        o.front = dot(cross(c.b - c.a, c.c - c.a), d) < 0.;
    }
    if has(CATCH) && d.z < 0. && p.z > S.catch_z { o.far = min(o.far, (S.catch_z - p.z) / d.z); }
    var w: Way;
    w.o = p;
    w.d = d;
    w.keep = vec3f(1.);
    w.flags = TOLD | LAST;
    w.last_p = p;
    w.last_pdf = 0.25 * OVER_PI;
    w.least = 0.25;
    w.parting = 1.;
    w.veil = 1.;
    w.bounced = 1u;
    t = w;
    out = nothing();
    what = WALK;
    loop {
        if what == REST { if laters > 0u { take_up(); } else { break; } }
        step();
    }
    o.light = dimmed(out.light, S.clamp_);
    return o;
}

/// The haze's room of one kind, or a cloud's.
fn work_room(w: u32) -> Room { if w == 0u { return air.lamps; } return air.cloud[w - 1u].lamps; }

/// Which way a place looked with its `k`th ray, `s` being its own number.
fn ray_way(s: u32, k: u32) -> vec3f {
    r = sampler_at(s, 11u, 3u, k);
    if has(TRIS_GO | GLOWS_GO) { timed(); }
    return ball(two());
}
fn seed_of(i: u32, id: u32) -> u32 { return hash(S.seed ^ hash(i ^ id)); }

/// What lamps give each place of a coarse room, all ways alike, and what it sees all round it. `mode`: whose room.
@compute @workgroup_size(8)
fn mist_around(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    let w = air.works[C.mode];
    if i >= w.many { return; }
    let room = work_room(C.mode);
    let p = room_place(room, i);
    var some = false;
    if C.mode == 0u { some = even(p) > 0.; } else {
        // A place of the coarse net is worth something when any of its smoke is near.
        let half_ = 0.75 / room.per;
        for (var k = 0u; k < 27u && !some; k++) { some = softly(C.mode - 1u, p + (vec3f(vec3u(k % 3u, k / 3u % 3u, k / 9u)) - 1.) * half_) > 1e-3; }
    }
    let from_ = w.rays + i * air.rays;
    var l = vec4f(0.);
    if some {
        let s_ = seed_of(i, C.mode + 1u);
        l = vec4f(floating(p, vec4f(0.), 0., s_, air.lights), 1.);
        var backs = 0u;
        for (var k = 0u; k < air.rays; k++) {
            let d = ray_way(s_, k);
            let o = around(p, d);
            backs += select(1u, 0u, o.front);
            rooms[from_ + k] = vec4f(o.light, o.far);
        }
        // One within something solid is dark, and would darken the air beside it.
        some = backs * 4u <= air.rays * 3u;
    }
    if !some { rooms[from_].w = -1.; l = vec4f(0.); }
    rooms[w.new_ + i] = l;
}

/// Each place gets what the others threw on in the round before.
@compute @workgroup_size(8)
fn mist_on(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    let w = air.works[C.mode];
    if i >= w.many { return; }
    let from_ = w.rays + i * air.rays;
    if rooms[from_].w < 0. { rooms[w.new_ + i] = vec4f(0.); return; }
    let p = room_place(work_room(C.mode), i);
    let s_ = seed_of(i, C.mode + 1u);
    var sum = vec3f(0.);
    for (var k = 0u; k < air.rays; k++) {
        let q = rooms[from_ + k];
        let a = along(p, ray_way(s_, k), q.w, WHO_SELF, 1.);
        sum += a.light + a.lets * q.xyz;
    }
    rooms[w.new_ + i] = vec4f(sum * (1. / f32(air.rays)), 1.);
}

/// What of the lamps goes on to the eye, finely. `mode`: nought for the eye's net through the haze, else whose cloud.
@compute @workgroup_size(16)
fn mist_eye(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    var p: vec3f;
    var g = air.ahead;
    var seed = 0x6579u;
    if C.mode == 0u {
        let n = air.net_n;
        if i >= n.x * n.y * n.z { return; }
        p = net_place(vec3u(i % n.x, i / n.x % n.y, i / (n.x * n.y)));
        if even(p) <= 0. { rooms[air.new_ + i] = vec4f(0.); return; }
    } else {
        let h = C.mode - 1u;
        let o = air.cloud[h].eye;
        if i >= o.n.x * o.n.y * o.n.z { return; }
        p = room_place(o, i);
        let half_ = 0.6 / o.per;
        var some = softly(h, p) > 1e-4;
        for (var c = 0u; c < 8u && !some; c++) { some = softly(h, p + select(-half_, half_, (vec3u(c) & vec3u(1u, 2u, 4u)) == vec3u(0u))) > 1e-4; }
        if !some { rooms[air.new_ + i] = vec4f(0.); return; }
        g = air.cloud[h].ahead;
        seed = 0x70756666u ^ h;
    }
    var to = S.back;
    if S.flat_ == 0u { to = unit(S.at - p); }
    rooms[air.new_ + i] = vec4f(floating(p, vec4f(to, 1.), g, seed_of(i, seed), air.some), 1.);
}

fn net_place(q: vec3u) -> vec3f {
    let n = vec3f(air.net_n);
    let deep = air.net_near + (air.net_far - air.net_near) * ((f32(q.z) + 0.5) / n.z);
    let x = (vec2f(q.xy) + 0.5) / n.xy;
    let slope = vec2f(x.x * 2. - 1., 1. - x.y * 2.) * S.sees + S.off;
    return S.at - S.back * deep + (S.right * slope.x + S.up * slope.y) * select(deep, 1., S.flat_ != 0u);
}

/// Goes down each column of the net once for all rays that come by it.
@compute @workgroup_size(64)
fn mist_down(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    let n = air.net_n;
    if i >= n.x * n.y { return; }
    let at = vec2u(i % n.x, i / n.x);
    let x = (vec2f(at) + 0.5) / vec2f(n.xy);
    let slope = vec2f(x.x * 2. - 1., 1. - x.y * 2.) * S.sees + S.off;
    // A ray to the side goes further from one depth to the next.
    let long = (air.net_far - air.net_near) / f32(n.z) * select(sqrt(1. + dot(slope, slope)), 1., S.flat_ != 0u);
    var sum = vec4f(0., 0., 0., 1.);
    rooms[air.net + i] = sum;
    for (var z = 0u; z < n.z; z++) {
        let p = net_place(vec3u(at, z));
        let k = within(p);
        if k > 0. {
            let l = rooms[air.other + i + n.x * n.y * z].xyz + room_at(air.rest, p);
            var stops = 0.;
            var gives = vec3f(0.);
            for (var y = 0u; y < air.layers; y++) {
                let s_ = k * layer_at(y, p) * billow(y, p);
                stops += s_;
                gives += s_ * layer_color(y, p) * l;
            }
            if stops > 0. {
                let go = exp(-stops * long);
                sum = vec4f(sum.xyz + gives * (sum.w * (1. - go) / stops), sum.w * go);
            }
        }
        rooms[air.net + i + n.x * n.y * (z + 1u)] = sum;
    }
}

const COPY = 4u;

/// Places evened out: `first` and `round` are from where and to where in `rooms`, `most` how many, `mode` what is done
/// (0: a place where nothing hangs takes light from those beside it, or the edges of a cloud would be dark; 1 to 3: each
/// with those beside it along one way, what luck there was in it goes; 4: as they are) and, from its fourth bit on,
/// whose room it is: works of the coarse rooms, then the net, then each cloud's own; 255 the net of a wide view (far.wgsl).
@compute @workgroup_size(64)
fn mist_even(@builtin(global_invocation_id) id: vec3u) {
    let i = id.x;
    if i >= C.most { return; }
    let from_ = C.first + i;
    let old = rooms[from_];
    let op = C.mode & 15u;
    var new_ = old;
    if op != COPY && !(op == 0u && old.w > 0.) {
        var n = air.net_n;
        let whose = C.mode >> 4u;
        if whose == 255u { n = far_n() + vec3u(0u, 0u, 1u); } else if whose < 9u { n = work_room(whose).n; } else if whose > 9u { n = air.cloud[whose - 10u].eye.n; }
        let q = vec3u(i % n.x, i / n.x % n.y, i / (n.x * n.y));
        let by = vec3u(1u, n.x, n.x * n.y);
        if op == 0u {
            var sum = vec4f(0.);
            for (var k = 0u; k < 3u; k++) {
                if q[k] > 0u { let x = rooms[from_ - by[k]]; if x.w > 0. { sum += x; } }
                if q[k] + 1u < n[k] { let x = rooms[from_ + by[k]]; if x.w > 0. { sum += x; } }
            }
            if sum.w > 0. { new_ = sum / sum.w; }
        } else {
            let k = op - 1u;
            let a = rooms[select(from_, from_ - by[k], q[k] > 0u)];
            let b = rooms[select(from_, from_ + by[k], q[k] + 1u < n[k])];
            new_ = old * 0.5 + (a + b) * 0.25;
        }
    }
    rooms[C.round + i] = new_;
}
