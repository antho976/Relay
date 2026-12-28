// The kernels light is followed by: samples of pixels for the film, and scouts for the pool.

layout(std430, set = 1, binding = 0) buffer Sums_ { Sum sums[]; };
layout(std430, set = 1, binding = 1) buffer Wants_ { uint wants[]; };
/// One after another: the pixels that want more; twice, in turn, the places in `sums` that a pass goes over; whose pixel each
/// spare place is; and of each pixel gone over, where its runs are, what it had and what it wants.
layout(std430, set = 1, binding = 2) buffer List_ { uint list[]; };

/// So many samples of a pixel are taken one after another. More of them are other runs, in spare places behind all pixels and
/// taken at the same time, for few pixels with many samples would leave the card waiting. Runs are the pixel's own affair and
/// added in their order, so that nothing else tells in the picture.
const uint RUN = 16u;

uint pixels() { return S.size.x * S.band_rows; }
uint spares() { return clamp(pixels(), 1u << 14u, 1u << 17u); }
uint held() { return pixels() + spares(); }
uint owners() { return pixels() + 2u * held(); }
uint joins() { return owners() + spares(); }

void add(inout Sum sum) {
    if (!(sound(brought.light.x) && sound(brought.light.y) && sound(brought.light.z) && sound(brought.air.x) && sound(brought.air.y) && sound(brought.air.z))) { return; }
    // Past all a screen or a halo shows, more is only a jagged edge and specks.
    vec3 light = dimmed(brought.light, 10. / S.exposure);
    float l = lum(light);
    
    sum.light += light;
    
    sum.square += l * l;
    
    sum.color += brought.color;
    
    sum.square_color += dot(brought.color, brought.color);
    
    sum.normal += brought.normal;
    
    sum.square_normal += dot(brought.normal, brought.normal);
    
    sum.glow += brought.glow;
    
    sum.square_clear += brought.clear * brought.clear;
    
    sum.air += brought.air;
    
    sum.veil += brought.veil;
    
    sum.clear += brought.clear;
    
    sum.subject += brought.subject;
    
    sum.shade += brought.shade;
    
    sum.dull += brought.dull;
    
    sum.hair += brought.hair;
    
    sum.shades += vec3(brought.shade.x * brought.shade.x, brought.shade.x * brought.shade.y, brought.shade.y * brought.shade.y);
}

Seen nothing() { Seen o = {}; return o; }

/// Takes the samples of a place until it has what it wants, or is out of steps: a piece of work in which one goes on for
/// long would leave the card waiting for that one. Says whether there is more to do.
bool film(uint place, uint most_) {
    uint px = place;
    if (place >= pixels()) { px = list[owners() + place - pixels()]; }
    uvec2 at = uvec2(px % S.size.x, px / S.size.x + S.band_top);
    Sum sum = sums[place];
    uint k = sum.n;
    uint want = wants[place];
    uint steps = 0u;
    bool begun = false;
    for (;;) {
        if (what == REST) {
            if (laters > 0u) { take_up(); } else {
                if (begun) { add(sum); }
                if (k >= want || steps >= most_) { break; }
                r = sampler_at(at.x, at.y, S.seed, k);
                if (has(MOVES)) { timed(); }
                vec2 q = (vec2(at) + 0.5 + tent(two())) / vec2(S.size);
                t = eye_way(eye_ray(q));
                brought = nothing();
                what = WALK;
                k += 1u;
                begun = true;
            }
        }
        step();
        steps += 1u;
    }
    sum.n = k;
    sums[place] = sum;
    return k < want;
}

/// Four by four pixels, in an order that is spread out however soon it is left off.
const uvec2[16] ORDER = uvec2[16](uvec2(0, 0), uvec2(2, 2), uvec2(2, 0), uvec2(0, 2), uvec2(1, 1), uvec2(3, 3), uvec2(3, 1), uvec2(1, 3), uvec2(1, 0), uvec2(3, 2), uvec2(3, 0), uvec2(1, 2), uvec2(0, 1), uvec2(2, 3), uvec2(2, 1), uvec2(0, 3));

/// A path from the eye that tells of the matte places it came by, and then from each the light that falls there.
void fill(uvec2 block, uint k) {
    uvec2 at = block * 4u + ORDER[k];
    r = sampler_at(block.x, block.y, hash(S.seed ^ 0x706f6f6cu), k);
    if (has(MOVES)) { timed(); }
    vec2 u = two();
    t = eye_way(eye_ray((vec2(at) + u) / vec2(S.size)));
    t.splits = 0u;
    pinned = false;
    brought = nothing();
    scouts = true;
    told = 0u;
    what = WALK;
    uint i = 0u;
    bool begun = false;
    for (;;) {
        if (what == REST) {
            if (laters > 0u) { take_up(); } else {
                if (begun && sound(brought.light.x) && sound(brought.light.y) && sound(brought.light.z)) { pool_add(places[i - 1u].at, places[i - 1u].n, brought.light); }
                scouts = false;
                if (i >= told) { break; }
                Place q = places[i];
                i += 1u;
                begun = true;
                brought = nothing();
                flat_at(q.at, q.n, q.lift, vec3(1.));
                Way w = {};
                w.keep = vec3(1.);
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

/// `round` places of the first of the two lists, of the second (`mode` 1), or pixels as they are (2), `most` steps each.
#ifdef IS_PATHS
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    if (i >= C.round) { return; }
    uint place = list[i + mix(pixels() + C.mode * held(), 0u, C.mode == 2u)];
    if (film(place, C.most)) { list[atomicAdd(counts[MORE], 1u) + pixels() + mix(0u, held(), C.mode == 0u)] = place; }
}
#endif

/// Parts what `round` pixels want, those from `mode` on, into runs.
#ifdef IS_PARTED
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    if (i >= C.round) { return; }
    uint px = list[C.mode + i];
    uint had = sums[px].n;
    uint want = wants[px];
    uint runs = max((want - had + RUN - 1u) / RUN, 1u);
    uint at = pixels() + atomicAdd(counts[MORE], runs);
    list[at] = px;
    uint spare = 0u;
    if (runs > 1u) {
        spare = atomicAdd(counts[SPARE], runs - 1u);
        wants[px] = had + RUN;
        for (uint j = 1u; j < runs; j++) {
            uint s = spare + j - 1u;
            Sum none = {};
            none.n = had + j * RUN;
            sums[pixels() + s] = none;
            wants[pixels() + s] = min(had + (j + 1u) * RUN, want);
            list[owners() + s] = px;
            list[at + j] = pixels() + s;
        }
    }
    uint own = joins() + i * 3u;
    list[own] = spare;
    list[own + 1u] = had;
    list[own + 2u] = want;
}
#endif

/// Adds the runs of the same pixels up, those that ran out of time as far as they came.
#ifdef IS_JOINED
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    if (i >= C.round) { return; }
    uint px = list[C.mode + i];
    uint own = joins() + i * 3u;
    uint had = list[own + 1u];
    uint want = list[own + 2u];
    uint runs = max((want - had + RUN - 1u) / RUN, 1u);
    if (runs == 1u) { return; }
    Sum sum = sums[px];
    for (uint j = 1u; j < runs; j++) {
        Sum s = sums[pixels() + list[own] + j - 1u];
        sum.light += s.light;
        sum.square += s.square;
        sum.color += s.color;
        sum.square_color += s.square_color;
        sum.normal += s.normal;
        sum.square_normal += s.square_normal;
        sum.glow += s.glow;
        sum.square_clear += s.square_clear;
        sum.air += s.air;
        sum.veil += s.veil;
        sum.clear += s.clear;
        sum.subject += s.subject;
        sum.shade += s.shade;
        sum.shades += s.shades;
        sum.dull += s.dull;
        sum.hair += s.hair;
        sum.n += s.n - (had + j * RUN);
    }
    sums[px] = sum;
    wants[px] = want;
}
#endif

/// Each of a round's scouts has its own turn through the picture; `most` is how many all of them are.
#ifdef IS_SCOUTING
layout(local_size_x = 64) in;
void main() {
    uvec3 id = gl_GlobalInvocationID;
    uint i = C.first + id.x;
    uvec2 blocks = (S.size + 3u) / 4u;
    uint all = blocks.x * blocks.y;
    if (i < C.most) { fill(uvec2(i % all % blocks.x, i % all / blocks.x), C.round + i / all); }
}
#endif
