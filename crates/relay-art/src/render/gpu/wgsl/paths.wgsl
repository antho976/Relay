// The kernels light is followed by: samples of pixels for the film, and scouts for the pool.

/// What the samples of a pixel brought.
struct Sum {
    light: vec3f, square: f32,
    color: vec3f, square_color: f32,
    normal: vec3f, square_normal: f32,
    glow: vec3f, square_clear: f32,
    air: vec3f, veil: f32,
    clear: f32, subject: f32, shade: vec2f,
    shades: vec3f, n: u32,
}
@group(1) @binding(0) var<storage, read_write> sums: array<Sum>;
@group(1) @binding(1) var<storage, read_write> wants: array<u32>;
/// The pixels that want more, one after another; in its other half those that still do when a pass over them is done.
@group(1) @binding(2) var<storage, read_write> list: array<u32>;

fn add(sum: ptr<function, Sum>) {
    if !(sound(out.light.x) && sound(out.light.y) && sound(out.light.z) && sound(out.air.x) && sound(out.air.y) && sound(out.air.z)) { return; }
    // Past all a screen or a halo shows, more is only a jagged edge and specks.
    let light = dimmed(out.light, 10. / S.exposure);
    let l = lum(light);
    (*sum).light += light;
    (*sum).square += l * l;
    (*sum).color += out.color;
    (*sum).square_color += dot(out.color, out.color);
    (*sum).normal += out.normal;
    (*sum).square_normal += dot(out.normal, out.normal);
    (*sum).glow += out.glow;
    (*sum).square_clear += out.clear * out.clear;
    (*sum).air += out.air;
    (*sum).veil += out.veil;
    (*sum).clear += out.clear;
    (*sum).subject += out.subject;
    (*sum).shade += out.shade;
    (*sum).shades += vec3f(out.shade.x * out.shade.x, out.shade.x * out.shade.y, out.shade.y * out.shade.y);
}

fn nothing() -> Seen { var o: Seen; return o; }

/// Samples a pixel until it has what it wants, or is out of steps: a piece of work in which one goes on for long would
/// leave the card waiting for that one. Says whether there is more to do.
fn film(px: u32, most_: u32) -> bool {
    let at = vec2u(px % S.size.x, px / S.size.x + S.band_top);
    var sum = sums[px];
    var k = sum.n;
    let want = wants[px];
    var steps = 0u;
    var begun = false;
    loop {
        if what == REST {
            if laters > 0u { take_up(); } else {
                if begun { add(&sum); }
                if k >= want || steps >= most_ { break; }
                r = sampler_at(at.x, at.y, S.seed, k);
                if has(MOVES) { timed(); }
                let q = (vec2f(at) + 0.5 + tent(two())) / vec2f(S.size);
                t = eye_way(eye_ray(q));
                out = nothing();
                what = WALK;
                k += 1u;
                begun = true;
            }
        }
        step();
        steps += 1u;
    }
    sum.n = k;
    sums[px] = sum;
    return k < want;
}

/// Four by four pixels, in an order that is spread out however soon it is left off.
const ORDER = array<vec2u, 16>(vec2u(0, 0), vec2u(2, 2), vec2u(2, 0), vec2u(0, 2), vec2u(1, 1), vec2u(3, 3), vec2u(3, 1), vec2u(1, 3), vec2u(1, 0), vec2u(3, 2), vec2u(3, 0), vec2u(1, 2), vec2u(0, 1), vec2u(2, 3), vec2u(2, 1), vec2u(0, 3));

/// A path from the eye that tells of the matte places it came by, and then from each the light that falls there.
fn fill(block: vec2u, k: u32) {
    let at = block * 4u + ORDER[k];
    r = sampler_at(block.x, block.y, hash(S.seed ^ 0x706f6f6cu), k);
    if has(MOVES) { timed(); }
    let u = two();
    t = eye_way(eye_ray((vec2f(at) + u) / vec2f(S.size)));
    t.splits = 0u;
    out = nothing();
    scouts = true;
    told = 0u;
    what = WALK;
    var i = 0u;
    var begun = false;
    loop {
        if what == REST {
            if laters > 0u { take_up(); } else {
                if begun && sound(out.light.x) && sound(out.light.y) && sound(out.light.z) { pool_add(places[i - 1u].at, places[i - 1u].n, out.light); }
                scouts = false;
                if i >= told { break; }
                let q = places[i];
                i += 1u;
                begun = true;
                out = nothing();
                flat_at(q.at, q.n, q.lift, vec3f(1.));
                var w: Way;
                w.keep = vec3f(1.);
                w.inside = q.inside;
                w.flags = TOLD;
                w.bounced = 1u;
                w.veil = 1.;
                t = w;
                what = FALL;
            }
        }
        step();
    }
}

/// The `round` pixels of the half `mode` of the list, `most` steps each.
@compute @workgroup_size(64)
fn paths(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    if i >= C.round { return; }
    let half_ = S.size.x * S.band_rows;
    let px = list[i + C.mode * half_];
    if film(px, C.most) { list[atomicAdd(&counts[MORE], 1u) + (1u - C.mode) * half_] = px; }
}

/// Each of a round's scouts has its own turn through the picture; `most` is how many all of them are.
@compute @workgroup_size(64)
fn scouting(@builtin(global_invocation_id) id: vec3u) {
    let i = C.first + id.x;
    let blocks = (S.size + 3u) / 4u;
    let all = blocks.x * blocks.y;
    if i < C.most { fill(vec2u(i % all % blocks.x, i % all / blocks.x), C.round + i / all); }
}
