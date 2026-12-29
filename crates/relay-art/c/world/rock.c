// Stones: a body of fracture planes, layers and blocks laid out on a grid, and its skin. The C of src/world/rock.rs.
#include "world/ground.h"

typedef struct { V3 n; float o; } Plane_;
typedef struct {
    V3 h, up, block;                        // which way up the layers lie; how large a block is each way
    Plane_ planes[20];
    size_t n;
    float k, layers[2], out, grain[2], foot, cell, reach;       // how round the planes' meetings are; a layer's height and how far one stands out
    bool wall;
    uint32_t seed;
} Stone;

static Stone stone_of(const RRock *s) {
    Rolls d = rolls_new(s->seed, 0x0C); Text kind = s->kind; Stone b = {.seed = folded(s->seed)}; float size[3], r = (float)within(s->rough, 0., 1.) * 2.f;
    for (int k = 0; k < 3; k++) size[k] = (float)s->size.c[k];
    float most_ = most3(v3(size[0], size[1], size[2])), least_ = leastf(leastf(leastf(3.40282347e38f, size[0]), size[1]), size[2]);
    bool boulder = IS(kind, "boulder"), pebble = IS(kind, "pebble"), slab = IS(kind, "slab"), layered = IS(kind, "layered");
    b.wall = IS(kind, "cliff");
    // It stands on its foot, a part of it cut away below.
    float sunk = b.wall ? 1.f : pebble ? 0.94f : 0.72f, k = boulder ? 0.055f : pebble ? 0.f : slab ? 0.03f : layered ? 0.05f : b.wall ? 0.04f : 0.022f;
    double near = boulder ? 0.70 : pebble ? 0.90 : slab ? 0.7 : layered ? 0.66 : b.wall ? 1. : 0.6, far = boulder ? 0.98 : pebble ? 1.02 : slab ? 0.96 : layered ? 0.95 : b.wall ? 1. : 0.94;
    b.h = v3(size[0] / 2.f, size[1] / 2.f, size[2] / (1.f + sunk));
    b.n = boulder ? 15 : pebble ? 5 : slab || layered ? 12 : b.wall ? 0 : 20;
    double turn = FROM(d, 0., TAU64);
    for (size_t i = 0; i < b.n; i++) {
        // Evenly over the ball, each a little off its place.
        double z = 1. - 2. * ((double)i + 0.5) / (double)b.n, a = turn + (double)i * 2.399963, q = sqrt(1. - z * z), x = q * cos(a) + FROM(d, -0.35, 0.35), y = q * sin(a) + FROM(d, -0.35, 0.35), up = z + FROM(d, -0.3, 0.3);
        V3 w = v3((float)x, (float)y, (float)up);
        // Sides of what lies in layers stand steep.
        if (layered || slab) w.c[2] *= 0.35f;
        w = unit(w);
        b.planes[i] = (Plane_){w, len(v3(w.c[0] * b.h.c[0], w.c[1] * b.h.c[1], w.c[2] * b.h.c[2])) * (float)FROM(d, near, far)};
    }
    double ux = FROM(d, -0.16, 0.16), uy = FROM(d, -0.16, 0.16);
    b.up = unit(v3((float)ux, (float)uy, 1.f));
    b.layers[0] = 1.f;
    if (layered) { b.layers[0] = size[2] / 7.f; b.layers[1] = 0.045f * most_; b.block = v3(most_ * 0.34f, most_ * 0.34f, size[2] / 3.f); b.out = 0.03f * most_; b.grain[0] = 0.12f * most_; b.grain[1] = 0.010f * most_; }
    else if (slab) { float w = most_ * 0.6f; b.layers[0] = least_ / 4.f; b.layers[1] = 0.02f * most_; b.block = v3(w, w, w); b.out = 0.012f * most_; b.grain[0] = 0.12f * most_; b.grain[1] = 0.007f * most_; }
    else if (b.wall) { b.layers[0] = size[2] / 9.f; b.layers[1] = 0.045f * most_; b.block = v3(size[2] * 0.19f, size[2] * 0.3f, size[2] * 0.42f); b.out = 0.10f * leastf(most_, size[2]); b.grain[0] = 0.10f * size[2]; b.grain[1] = 0.012f * size[2]; }
    else if (boulder) { float w = most_ * 0.42f; b.block = v3(w, w, w); b.out = 0.032f * most_; b.grain[0] = 0.17f * most_; b.grain[1] = 0.021f * most_; }
    else if (pebble) { b.block = v3(most_, most_, most_); b.grain[0] = 0.4f * most_; b.grain[1] = 0.012f * most_; }
    else { b.block = v3(most_ * 0.27f, most_ * 0.27f, most_ * 0.36f); b.out = 0.044f * most_; b.grain[0] = 0.13f * most_; b.grain[1] = 0.012f * most_; }
    // A pebble is worn as round as it is thick: by its length, a flat one came to a point at both ends.
    b.k = pebble ? 0.42f * least_ : k * most_;
    b.layers[1] *= r;
    b.out *= r;
    b.grain[1] *= r;
    // What is broken off a wall goes no deeper than half of it: a thin one was eaten through, and hung in pieces.
    if (b.wall) {
        const float eats = b.layers[1] * 0.85f + b.out * 1.4f + b.grain[1], less = leastf(1.f, leastf(b.h.c[0], b.h.c[1]) / mostf(eats, 1e-6f));
        b.layers[1] *= less; b.out *= less; b.grain[1] *= less;
    }
    b.foot = b.h.c[2] * sunk;
    b.reach = b.layers[1] + b.out + b.grain[1] * 2.f;
    return b;
}

/// The larger of two, run together over `k`.
static float most_of(float a, float b, float k) { return -grid_melt(-a, -b, mostf(k, 1e-6f)); }
static float stone_wild(const Stone *b, V3 p, uint32_t k) { return noise_smooth(p, b->seed + k, (Wrap){0}); }

/// How far off its rough shape a place is, and no more than `reach` is added by the rest.
static float rough_at(const Stone *b, V3 p) {
    float big = most3(b->h), w[3]; const float *h = b->h.c;
    for (uint32_t k = 0; k < 3; k++) w[k] = stone_wild(b, mul(p, 0.9f / big), k + 1) * big * 0.13f;
    V3 q = add(p, v3(w[0], w[1], w[2]));
    if (b->wall) {
        // A face that leans back, its top broken, its back and foot flat.
        float lean = q.c[1] + h[1] * 0.35f - (q.c[2] / h[2]) * h[1] * 0.4f, bulge = noise_smooth(v3(q.c[0] / h[2] * 0.9f, 3.1f, q.c[2] / h[2] * 0.6f), b->seed ^ 77, (Wrap){0}) * h[1] * 0.5f, front = -(lean + bulge) - h[1] * 0.1f;
        float top = q.c[2] - h[2] * (0.86f + 0.14f * noise_smooth(v3(q.c[0] / h[2] * 1.3f, 0.7f, 0.3f), b->seed ^ 78, (Wrap){0})), side = fabsf(p.c[0]) - h[0];
        return mostf(most_of(most_of(front, top, b->k * 2.f), most_of(side, p.c[1] - h[1], 1e-4f), 1e-4f), -p.c[2] - h[2]);
    }
    float e = len(v3(q.c[0] / h[0], q.c[1] / h[1], q.c[2] / h[2])), g = len(v3(q.c[0] / (h[0] * h[0]), q.c[1] / (h[1] * h[1]), q.c[2] / (h[2] * h[2]))), d = g > 1e-9f ? e * (e - 1.f) / g : -h[0];
    for (size_t i = 0; i < b->n; i++) d = most_of(d, dot(q, SPOT(b->planes, i).n) - b->planes[i].o, b->k);
    return mostf(d, -p.c[2] - b->foot);
}
static float layer_own(const Stone *b, float i) { return noise_unit(noise_hash(to_i32(i), 7, 7, b->seed)) - 0.5f; }
/// What layers, blocks and grain add there: more is farther in.
static float over_at(const Stone *b, V3 p) {
    float d = 0.f, w = b->grain[0], h = b->grain[1], by = 1.f;
#define N(f, k) stone_wild(b, mul(p, f), k)
    if (b->layers[1] > 0.f) {
        // Layers of different thickness: the numbers run faster here and slower there.
        float t = b->layers[0], l = (dot(p, b->up) + N(0.6f / t / 4.f, 11) * t * 0.5f) / t;
        l = l + 0.32f * sinf(l * 2.1f) + 0.2f * sinf(l * 0.9f + 1.f);
        // The top of one is a ledge; its face falls back to the crack under it.
        float i = floorf(l), f = l - i, least_ = b->cell / t, step = layer_own(b, i) + (layer_own(b, i + 1.f) - layer_own(b, i)) * grid_smoothstep(1.f - withinf(5.f * least_, 0.14f, 0.6f), 1.f, f);
        d += b->layers[1] * (step + 0.35f * (1.f - grid_smoothstep(0.f, withinf(4.f * least_, 0.10f, 0.4f), f)));
    }
    if (b->out > 0.f) {
        const float *k = b->block.c; float wild = k[0] * 0.18f; V3 q = v3(p.c[0] + N(1.6f / k[0], 21) * wild, p.c[1] + N(1.6f / k[0], 22) * wild, p.c[2] + N(1.6f / k[0], 23) * wild);
        V3 at = v3(q.c[0] / k[0], q.c[1] / k[1], q.c[2] / k[2]); Celled c = noise_cell(at, b->seed ^ 0x51); float open = grid_smoothstep(0.02f, 0.30f, N(1.15f / k[0], 24)), crack = open > 0.f ? 1.f - grid_smoothstep(0.f, withinf(3.f * b->cell / k[0], 0.05f, 0.3f) * (0.5f + 0.9f * open), c.b - c.a) : 0.f;
        // It broke along its joints: one face past the next, each leaned its own way. Few joints stand open: a groove round every block is mud that dried.
        d += b->out * ((noise_unit(c.own) - 0.5f) * 0.35f + (0.5f - noise_facet(at, b->seed ^ 0x51)) * 1.1f + crack * open * 0.40f);
        // What broke off its edges and corners since.
        d += b->out * 0.55f * (0.5f - noise_facet(mul(at, 2.7f), b->seed ^ 0x53));
    }
    for (uint32_t o = 0; o < 5; o++) {
        // Broken rather than soft: half of it is ridges.
        float x = N((float)(1u << o) / w, 31 + o);
        d += h * by * (x * 0.6f + (0.4f - fabsf(x)) * 0.7f);
        by *= 0.52f;
    }
    return d;
#undef N
}
static float stone_at(const void *of, V3 p, const size_t i[3]) {
    const Stone *b = of; float r = rough_at(b, p), foot = b->wall ? mostf(mostf(-p.c[2] - b->h.c[2], fabsf(p.c[0]) - b->h.c[0]), p.c[1] - b->h.c[1]) : -p.c[2] - b->foot;
    (void)i;
    return mostf(fabsf(r) > b->reach + b->cell * 4.f ? r : r + over_at(b, p), foot);
}

/// Where it stands out and where it lies low, for the paint.
typedef struct { const Grid *g; const Net *net; Floats bend; } Bends;
static void bent(void *of, size_t from, size_t to) {
    Bends *q = of; float cell = q->g->cell;
    for (size_t i = from; i < to; i++) {
        float sum = 0.f;
        for (int t = 0; t < 2; t++) for (int k = 0; k < 3; k++) for (int s = 0; s < 2; s++) { float h = t ? cell * 6.f : cell * 2.5f; V3 p = AT(q->net->p, i); p.c[k] += s ? h : -h; sum += 0.5f * grid_value(q->g, p) / h; }
        AT(q->bend, i) = sum / 6.f;
    }
}
void rock_bare(Mem *m, Mesh *o) {
    V2s uv = {0}; Floats wear = {0};
    SIZED(m, uv, o->corners.n); FILL(uv, ((V2){{0.f, 0.f}}));
    floats_to(m, &wear, faces_of(o), 0.f);
    set_v2(m, o, "uv", BY_CORNER, uv);
    set_f32(m, o, "wear", BY_FACE, wear);
}
Why rock_none(void) { return "the rock came to nothing; make it larger or give it another seed"; }
Why rock_mesh(Mem *m, const RRock *s, unsigned threads, Mesh *out) {
    Stone b = stone_of(s); V3 lo = mul(b.h, -1.04f), hi = mul(b.h, 1.04f), at; float most_ = most3(b.h) * 2.f; size_t n[3]; static const float OFF[3] = {0.137f, 0.211f, 0.173f};
    b.cell = grid_cell_for(lo, hi, v3(b.reach, b.reach, b.reach), most_ / (float)(s->fine < 12 ? 12 : s->fine > 400 ? 400 : s->fine));
    float cell = b.cell, pad = b.reach + cell * 3.5f;
    for (int k = 0; k < 3; k++) { at.c[k] = lo.c[k] - pad - cell * OFF[k]; n[k] = many_of((double)ceilf((hi.c[k] + pad - at.c[k]) / cell)) + 1; }
    sparse_whole(n);
    Grid g = grid_filled(n, at, cell, sparse_field(m, n, at, cell, stone_at, &b, threads)); Net net = grid_net(m, &g, true, threads);
    if (!net.tris.n) return rock_none();
    Bends q = {.g = &g, .net = &net}; Floats edge = {0}, low = {0}; Box3 box; Mesh o = net_mesh(m, &net);
    SIZED(m, q.bend, net.p.n);
    share(net.p.n, 256, threads, bent, &q);
    for (size_t i = 0; i < net.p.n; i++) { PUSH(m, edge, withinf(q.bend.p[i] * 5.f - 0.35f, 0.f, 1.f)); PUSH(m, low, withinf(-q.bend.p[i] * 5.f - 0.1f, 0.f, 1.f)); }
    set_f32(m, &o, MARK "edge", BY_POINT, edge);
    set_f32(m, &o, MARK "low", BY_POINT, low);
    // On its foot, and as large as was asked.
    if (!mesh_box(&o, &box)) return "the rock came to nothing";
    const float *a = box.lo.c, *z = box.hi.c; float k[3];
    for (int c = 0; c < 3; c++) k[c] = (float)s->size.c[c] / mostf(z[c] - a[c], 1e-6f);
    for (size_t i = 0; i < o.at.n; i++) { V3 *p = &o.at.p[i]; *p = v3((p->c[0] - (a[0] + z[0]) / 2.f) * k[0], (p->c[1] - (a[1] + z[1]) / 2.f) * k[1], (p->c[2] - a[2]) * k[2]); }
    rock_bare(m, &o);
    *out = o;
    return NULL;
}
