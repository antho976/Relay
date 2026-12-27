// Rock that is a place of its own, ten metres to some hundreds: towers, karst pillars, walls, arches, stacks of columns. Upright joints part
// it into ribs, each with a top of its own; the ribs break into tall blocks and those into chips; beds stand out over softer ones; what
// fell lies at its foot. All of it is one skin off a grid, so it overhangs where it will. The C of src/world/massif.rs.
#include "world/ground.h"

/// How a kind is built; lengths as shares of its narrower half width.
typedef struct {
    float square;                           // how square its plan is: 2 round
    float wander, swell;                    // how far it wanders on its way up, and swells here and there
    float rib, out, crack;                  // how wide a rib is, how far one stands out past the next, how deep the crack between them is
    float broken, slant;                    // how much lower the lowest rib ends, as a share of its height, and how steeply each top slopes
    float block, tall, block_out, chip;     // blocks: how wide, how much taller than wide, how far out
    float beds, many;                       // how far beds stand out, how many it has
    float flutes, dome;                     // grooves rain has cut down its sides; how round its shoulders are
    bool even;
} Habit;
typedef enum { TOWER, PILLAR, SPIRE, WALL, BUTTE, ARCH, COLUMNS, SPLINTERS, PLATEAU, MOUNT } MassifIs;
static const char *const KINDS[] = {"tower", "pillar", "spire", "wall", "butte", "arch", "columns", "splinters", "plateau", "mount"};
static const Habit HABITS[] = {
    [TOWER] = {2.4f, 0.16f, 0.30f, 0.62f, 0.34f, 0.16f, 0.42f, 0.5f, 0.22f, 4.5f, 0.10f, 0.045f, 0.05f, 9.f, 0.03f, 0.10f, false},
    [PILLAR] = {2.f, 0.34f, 0.40f, 0.62f, 0.30f, 0.15f, 0.24f, 0.2f, 0.30f, 2.6f, 0.10f, 0.05f, 0.07f, 11.f, 0.05f, 0.16f, false},
    [SPIRE] = {2.4f, 0.22f, 0.30f, 0.55f, 0.30f, 0.16f, 0.5f, 1.6f, 0.26f, 6.f, 0.10f, 0.045f, 0.05f, 9.f, 0.03f, 0.f, false},
    [WALL] = {5.f, 0.05f, 0.40f, 0.80f, 0.48f, 0.20f, 0.22f, 0.5f, 0.30f, 3.2f, 0.14f, 0.05f, 0.10f, 8.f, 0.03f, 0.06f, false},
    [BUTTE] = {2.8f, 0.02f, 0.28f, 0.34f, 0.16f, 0.10f, 0.05f, 0.05f, 0.14f, 2.6f, 0.05f, 0.02f, 0.10f, 14.f, 0.02f, 0.03f, false},
    [ARCH] = {4.f, 0.06f, 0.30f, 0.9f, 0.24f, 0.12f, 0.12f, 0.2f, 0.40f, 1.6f, 0.13f, 0.06f, 0.16f, 11.f, 0.02f, 0.4f, false},
    [COLUMNS] = {2.2f, 0.04f, 0.26f, 0.15f, 0.05f, 0.035f, 0.30f, 0.10f, 0.12f, 7.f, 0.012f, 0.012f, 0.012f, 24.f, 0.f, 0.35f, true},
    [SPLINTERS] = {2.6f, 0.08f, 0.40f, 0.26f, 0.26f, 0.09f, 0.62f, 2.4f, 0.15f, 9.f, 0.06f, 0.03f, 0.02f, 8.f, 0.f, 0.12f, true},
    [PLATEAU] = {3.f, 0.02f, 0.5f, 0.24f, 0.16f, 0.08f, 0.05f, 0.05f, 0.10f, 2.4f, 0.05f, 0.02f, 0.07f, 6.f, 0.01f, 0.02f, false},
    // What a castle stands on: buttresses with gullies between them, in steps with ledges trees can stand on.
    [MOUNT] = {2.1f, 0.10f, 0.34f, 0.30f, 0.17f, 0.12f, 0.10f, 0.5f, 0.15f, 2.6f, 0.10f, 0.055f, 0.05f, 17.f, 0.03f, 0.05f, false},
};
#define STEP 0.16f                          // how far a mount's steps are deep, as a share of its narrower half width

/// How wide it is at a share `t` of its height, 1 being its own width.
static float waist(MassifIs kind, float t) {
    t = withinf(t, 0.f, 1.f);
    switch (kind) {
        case PILLAR: return 0.92f + 0.08f * sinf((float)PI64 * t) + 0.16f * raisedf(1.f - t, 4) - 0.14f * grid_smoothstep(0.06f, 0.f, t);
        case SPIRE: return 0.10f + 0.90f * powf(1.f - t, 1.25f);
        case WALL: return 0.88f + 0.12f * (1.f - t);
        case MOUNT: return 0.36f + 0.64f * powf(1.f - t, 1.15f);
        case BUTTE: case PLATEAU: case ARCH: return 0.90f + 0.10f * (1.f - t);
        case COLUMNS: return 0.84f + 0.16f * (1.f - t);
        case SPLINTERS: return 0.70f + 0.30f * powf(1.f - t, 1.4f);
        default: return 0.66f + 0.34f * powf(1.f - t, 2.2f);
    }
}

/// A room: which way is out of it, the middle of its mouth, half its width, its floor, height and depth.
typedef struct { float way[2], at[2], half, floor, high, deep; } Cave;
LIST(Cave, Caves);
typedef struct {
    MassifIs kind;
    Habit k;
    float h[2], high, w;                    // half its width and depth, its height, and the lesser half
    uint32_t seed;
    float wild, beds, bed, scree, cell, reach, deep;
    Caves rooms;
    Floats foot;
    size_t n[3];
    V3 lo;
} Hill;
static float wild(const Hill *b, float x, float y, float z, uint32_t k) { return noise_smooth(v3(x, y, z), b->seed + k, (Wrap){0}); }

/// The nearest of scattered upright lines: how much farther the next is, its own number and where it stands.
typedef struct { float gap; uint32_t id; float at[2]; } Rib;
static Rib rib_at(const float p[2], bool even, uint32_t seed) {
    float a = 3.40282347e38f, b = a, xi = floorf(p[0]), yi = floorf(p[1]), loose = even ? 0.42f : 0.86f; Rib o = {0};
    for (int j = -2; j <= 2; j++) for (int i = -1; i <= 1; i++) {
        int32_t cx = plus(to_i32(xi), i), cy = plus(to_i32(yi), j); uint32_t h = noise_hash(cx, cy, 5, seed);
        // Every other row half a step on: near enough to six sides.
        float half = even && (cy & 1) ? 0.5f : 0.f, x = (float)cx + 0.5f + half + loose * ((float)(h & 1023) / 1023.f - 0.5f), y = (float)cy + 0.5f + loose * ((float)(h >> 10 & 1023) / 1023.f - 0.5f), d = sqrtf(squaref(x - p[0]) + squaref(y - p[1]));
        if (d < a) { b = a; a = d; o.id = h; o.at[0] = x; o.at[1] = y; } else if (d < b) b = d;
    }
    o.gap = b - a;
    o.id = noise_hash((int32_t)o.id, 3, 1, seed);
    return o;
}

/// How wide a mount is there: it goes up in steps, each buttress with ledges at heights of its own, gullies in between.
static float steps(const Hill *b, const float q[2], float t) {
    // One buttress and the next: far apart in height, and each keeps its own.
    float l = mostf(hypotf(q[0], q[1]), 1e-3f), x = q[0] / l, y = q[1] / l, n = 4.6f, own = 1.5f * wild(b, x * 1.7f, y * 1.7f, 0.4f, 31) + 0.5f * wild(b, x * 4.1f, y * 4.1f, 0.8f, 32), at = t * n + own, i = floorf(at), f = at - i;
    float up = (i + 0.30f * f + 0.70f * grid_smoothstep(0.76f, 1.f, f) - own) / n, gully = squaref(1.f - leastf(fabsf(wild(b, x * 2.3f, y * 2.3f, t * 0.5f, 33)) * 4.5f, 1.f));
    return waist(MOUNT, up) * (1.f + 0.16f * wild(b, x * 2.3f, y * 2.3f, t * 0.7f, 34) * (1.3f - t)) - 0.13f * gully * (1.15f - t);
}
/// How far out of its plain shape a place is, in metres and more or less, and where that is on it.
typedef struct { float d, q[2]; } Plain;
static Plain plain_at(const Hill *b, V3 p) {
    const Habit *k = &b->k; float t = p.c[2] / b->high; Plain o;
    for (uint32_t j = 0; j < 2; j++) o.q[j] = p.c[j] + wild(b, t * 2.2f + 0.3f, 0.7f, 0.2f, 40 + j) * k->wander * b->w * sqrtf(withinf(t, 0.f, 1.f));
    const float *q = o.q; float u[2] = {fabsf(q[0] / b->h[0]), fabsf(q[1] / b->h[1])}, r = powf(powf(u[0], k->square) + powf(u[1], k->square), 1.f / k->square), far = hypotf(q[0], q[1]), wide_ = 1.6f / (b->h[0] + b->h[1]);
    float swell = k->swell * (0.75f * wild(b, q[0] * wide_, q[1] * wide_, p.c[2] * wide_ * 0.45f, 1) + 0.35f * wild(b, q[0] * wide_ * 2.3f, q[1] * wide_ * 2.3f, p.c[2] * wide_, 2)), to = (b->kind == MOUNT ? steps(b, q, t) : waist(b->kind, t)) * (1.f + swell);
    // Metres along the way out from its middle.
    o.d = r < 0.05f ? -b->w * to : (r - to) * leastf(far / r, mostf(b->h[0], b->h[1]));
    if (k->square > 3.f) o.d = leastf(o.d, mostf(u[1] - to, u[0] - to) * b->w + b->w * 0.2f);
    return o;
}

static float hard(const Hill *b, float i) { return noise_unit(noise_hash(to_i32(i), 7, 7, b->seed)) - 0.5f; }
static float rib_own(const Hill *b, uint32_t id, int32_t j) { return noise_unit(noise_hash((int32_t)id, j, 9, b->seed)); }
/// As it is: less than 0 in the rock.
static float hill_at(const Hill *b, V3 p, const Plain *plain) {
    const Habit *k = &b->k; const float *q = plain->q; float w = b->w, wild_ = b->wild, d = plain->d, z = p.c[2], cell = b->cell;
    // Ribs. The joints between them lean and bend a little.
    float s = k->rib * w;
#define BEND(j, by) (wild(b, z / (s * 7.f), q[0] / (s * 5.f), q[1] / (s * 5.f), 10 + (j)) * (by))
#define OWN(j) rib_own(b, r.id, j)
    float a[2] = {q[0] / s + BEND(0, 0.5f), q[1] / s + BEND(1, 0.5f)}; Rib r = rib_at(a, k->even, b->seed ^ 0x31);
    // Thin and deep, and each rib's face flat with a slope of its own.
    float crack = mostf(1.f - r.gap / mostf(2.2f * cell / s, 0.13f), 0.f), turn[2] = {(OWN(8) - 0.5f) * (a[0] - r.at[0]), (OWN(9) - 0.5f) * (a[1] - r.at[1])};
    // A rib is not as far out all the way up: it has lost pieces.
    float part = floorf(z / (s * (2.5f + 2.f * OWN(4))) + OWN(5) * 7.f), lost = noise_unit(noise_hash((int32_t)r.id, to_i32(part), 21, b->seed));
    d += w * wild_ * (k->out * ((OWN(1) - 0.5f) * 0.75f + (lost - 0.5f) * 0.45f + (turn[0] + turn[1]) * 1.3f) + k->crack * crack);
    float far = hypotf(r.at[0] * s, r.at[1] * s) / (b->h[0] + b->h[1]) * 2.f, low = k->broken * leastf(wild_, 1.2f) * (0.25f + 0.75f * leastf(far, 1.2f)) * powf(OWN(2), 0.8f), slope[2] = {(OWN(6) - 0.5f) * k->slant, (OWN(7) - 0.5f) * k->slant};
    float u = leastf(hypotf(q[0] / b->h[0], q[1] / b->h[1]), 1.1f), top = b->high * (1.f - low - k->dome * (1.f - sqrtf(mostf(1.f - squaref(u * 0.9f), 0.f)))) + s * ((a[0] - r.at[0]) * slope[0] + (a[1] - r.at[1]) * slope[1]);
    // What is finer changes nothing this far off its skin.
    float fine = w * wild_ * (k->block_out * 1.1f + k->chip * 2.f + k->flutes) + b->beds * 1.2f + cell * 4.f;
    if (d > fine || z - top > w * 0.2f + cell * 4.f) return mostf(d, (z - top) * 0.8f - w * 0.09f);
    if (d < -fine && z - top < -w * (0.12f + 0.25f * k->dome) - fine && b->kind != ARCH) return mostf(d, (z - top) * 0.8f);
    // Tall blocks, and grooves down them.
    float bl = k->block * w; Celled g = noise_cell(v3(q[0] / bl + BEND(2, 0.8f), q[1] / bl + BEND(3, 0.8f), z / (bl * k->tall)), b->seed ^ 0x52); float bcrack = mostf(1.f - (g.b - g.a) / mostf(1.8f * cell / bl, 0.08f), 0.f);
    d += w * wild_ * k->block_out * ((noise_unit(g.own) - 0.5f) * 1.2f + bcrack * 0.30f);
    // Chips: flat faces.
    float c = bl * 0.75f;
    d += w * wild_ * k->chip * 2.6f * (0.5f - noise_facet(v3(p.c[0] / c, p.c[1] / c, z / (c * (1.f + k->tall * 0.35f))), b->seed ^ 0x77));
    c = c * 0.38f;
    if (c > cell * 1.5f) d += w * wild_ * k->chip * 1.1f * (0.5f - noise_facet(v3(p.c[0] / c, p.c[1] / c, z / (c * (1.f + k->tall * 0.2f))), b->seed ^ 0x78));
    if (k->flutes > 0.f) { float f = b->w * 0.11f; d += w * wild_ * k->flutes * (0.5f - fabsf(wild(b, q[0] / f, q[1] / f, z / (f * 14.f), 60)) * 2.2f); }
    // Beds of different thickness: the top of one is a ledge, its face falls back to the crack under it.
    if (b->beds > 0.f) {
        float l = (z + wild(b, q[0] / w * 0.5f, q[1] / w * 0.5f, z / w * 0.3f, 70) * b->bed * 0.8f) / b->bed;
        l = l + 0.32f * sinf(l * 2.1f) + 0.2f * sinf(l * 0.9f + 1.f);
        // One bed is not as hard all along.
        float i = floorf(l), f = l - i, along = 0.35f + 0.65f * grid_smoothstep(-0.35f, 0.3f, wild(b, q[0] / w * 0.9f, q[1] / w * 0.9f, i * 3.7f, 71)), least_ = leastf(cell / b->bed, 0.2f);
        float step = hard(b, i) + (hard(b, i + 1.f) - hard(b, i)) * grid_smoothstep(1.f - withinf(4.f * least_, 0.12f, 0.6f), 1.f, f);
        d += b->beds * along * (step * 1.3f + 0.30f * (1.f - grid_smoothstep(0.f, withinf(3.f * least_, 0.08f, 0.4f), f)));
    }
    // Its top: each rib ends where it broke.
    float rubble = wild(b, p.c[0] / (w * 0.13f), p.c[1] / (w * 0.13f), 0.5f, 80) * w * 0.035f + wild(b, p.c[0] / (w * 0.4f), p.c[1] / (w * 0.4f), 0.5f, 81) * w * 0.05f, over = (z - top - rubble) * 0.8f;
    d = -grid_melt(-d, -over, w * (0.03f + 0.25f * k->dome));
    if (b->kind == ARCH) {
        // Worn through: wider below, its roof an arch.
        float hw = b->h[0] * 0.50f, hh = b->high * 0.66f, bent = wild(b, z / b->high * 2.f, 0.4f, p.c[0] / b->h[0], 90) * b->h[0] * 0.10f, e = squaref((p.c[0] + bent) / hw) + squaref(mostf(z / hh, -0.2f));
        d = -grid_melt(-d, -((1.f - sqrtf(e)) * leastf(hw, hh) + (d - plain->d) * 0.6f), w * 0.08f);
    }
    return d;
}
/// What fell, at its foot: so far out of the rock itself there.
static float fallen(const Hill *b, V3 p, float foot) {
    if (b->scree <= 0.f) return 3.40282347e38f;
    // It lies at 36 degrees and runs out.
    float some = 0.55f + 0.6f * wild(b, p.c[0] / b->w * 0.9f, p.c[1] / b->w * 0.9f, 0.3f, 100), h = b->scree * mostf(some, 0.1f), x = withinf(foot / (h * 1.9f), -1.f, 1.f), stones = -0.f;
    float lies = x < 0.f ? h * (1.f - x * 0.5f) : h * (powf(1.f - x, 1.35f) * 1.08f - 0.08f) - (x >= 1.f ? b->high : 0.f);
    if (fabsf(p.c[2] - lies) > b->w * 0.12f + b->cell * 6.f) return (p.c[2] - lies) * 0.75f;
    for (int i = 0; i < 2; i++) { float c = mostf(b->w * (i ? 0.05f : 0.16f), b->cell * 2.5f); stones += (noise_facet(v3(p.c[0] / c, p.c[1] / c, p.c[2] / c), b->seed ^ 0x91) - 0.5f) * c * (i ? 0.45f : 0.5f); }
    return (p.c[2] - lies - stones) * 0.75f;
}
static float cut_at(const Hill *b, V3 p, float d, float loose) {
    for (size_t i = 0; i < b->rooms.n; i++) {
        const Cave *r = &b->rooms.p[i]; float v[2] = {p.c[0] - r->at[0], p.c[1] - r->at[1]}, out = v[0] * r->way[0] + v[1] * r->way[1], side = fabsf(v[0] * r->way[1] - v[1] * r->way[0]);
        // Its roof is a pointed arch, its floor is level.
        float z = p.c[2] - r->floor, spring = r->high * 0.55f, roof = z > spring ? squaref((z - spring) / (r->high - spring)) * r->half : 0.f, room = mostf(mostf(mostf(side + roof - r->half, -z), z - r->high), -out - r->deep), rough = z < b->cell ? 0.f : loose * 0.35f;
        d = mostf(d, -(room + rough));
    }
    return d;
}
static float field_at(const void *of, V3 p, const size_t i[3]) {
    const Hill *b = of; Plain plain = plain_at(b, p); float r = plain.d > b->reach + b->cell * 6.f || p.c[2] > b->high * 1.1f ? mostf(plain.d, b->cell * 4.f) : hill_at(b, p, &plain);
    if (b->foot.n) r = leastf(r, fallen(b, p, AT(b->foot, i[1] * b->n[0] + i[0])));
    return mostf(cut_at(b, p, r, withinf(r - plain.d, -b->w * 0.1f, b->w * 0.1f)), -p.c[2] - b->deep);
}
static void feet(void *of, size_t from, size_t to) { Hill *b = of; for (size_t i = from; i < to; i++) AT(b->foot, i) = plain_at(b, v3(b->lo.c[0] + (float)(i % b->n[0]) * b->cell, b->lo.c[1] + (float)(i / b->n[0]) * b->cell, b->scree * 0.3f)).d; }

/// Where it stands out and where it lies low, at the size of its blocks and of its chips.
typedef struct { const Grid *g; const Net *net; Floats edge, low; } Bends;
static float bend_of(const Grid *g, V3 p, float h) { float sum = 0.f; for (int k = 0; k < 3; k++) for (int s = 0; s < 2; s++) { V3 q = p; q.c[k] += s ? h : -h; sum += grid_value(g, q) / h; } return sum / 6.f; }
static void bent(void *of, size_t from, size_t to) {
    Bends *q = of; float cell = q->g->cell;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(q->net->p, i); float a = bend_of(q->g, p, cell * 2.2f), b = bend_of(q->g, p, cell * 5.f), c = bend_of(q->g, p, cell * 11.f);
        AT(q->edge, i) = withinf((a * 0.5f + b * 0.5f) * 5.f - 0.30f, 0.f, 1.f);
        AT(q->low, i) = withinf(-(a * 0.3f + b * 0.5f + c * 0.6f) * 4.f - 0.10f, 0.f, 1.f);
    }
}
Why massif_mesh(Mem *m, const RMassif *s, uint8_t level, unsigned threads, Mesh *out) {
    Hill b = {.seed = folded(s->seed), .high = (float)s->size.c[2]}; const Habit *k = &b.k; float half[2]; static const float OFF[3] = {0.137f, 0.211f, 0.173f}; V3 lo, hi;
    for (size_t i = 0; i < COUNT(KINDS); i++) if (IS(s->kind, KINDS[i])) b.kind = (MassifIs)i;
    b.k = HABITS[b.kind];
    for (int i = 0; i < 2; i++) b.h[i] = (float)s->size.c[i] / 2.f;
    // A long wall is as broken as its depth says, and one that is a slab as its height does.
    float high = b.high, w = leastf(leastf(b.h[0], b.h[1]), high * 0.55f);
    b.w = w;
    b.wild = 0.25f + 1.5f * (float)within(s->rough, 0., 1.);
    b.bed = s->bed > 0. ? (float)s->bed : high / k->many;
    b.beds = leastf(w * k->beds * 2.f * (float)s->beds * 0.5f, b.bed * 0.8f);
    b.scree = (float)s->scree * high;
    // The most the rest adds to its plain shape, either way.
    b.reach = (b.kind == MOUNT ? w * STEP : 0.f) + w * (k->out + k->crack + k->block_out * 1.6f + k->chip * 2.f + k->flutes) * b.wild + b.beds * 1.6f;
    // It goes on under the ground, so that it can be put on a slope.
    b.deep = leastf(high * 0.10f, w * 0.8f);
    float grow = (1.f + k->swell * 0.6f + k->wander * 0.3f) * 1.02f, spread = b.scree * 1.9f;
    for (int i = 0; i < 2; i++) half[i] = b.h[i] * grow + mostf(w * k->out * 0.6f * b.wild, spread * 0.9f);
    lo = v3(-half[0], -half[1], -b.deep);
    hi = v3(half[0], half[1], high * 1.06f);
    float cell = grid_cell_for(lo, hi, v3(0.f, 0.f, 0.f), most3(v3((float)s->size.c[0], (float)s->size.c[1], (float)s->size.c[2])) / withinf((float)s->fine / raisedf(1.7f, level), 16.f, 1200.f)), pad = cell * 3.5f;
    b.cell = cell;
    for (size_t i = 0; i < s->hollows.n; i++) {
        const double *o = s->hollows.p[i].c; float a = ((float)o[0] - 90.f) * ((float)PI64 / 180.f), z = (float)(o[1] + o[3] * 0.4), far = hypotf(half[0], half[1]), mid = 0.f; Cave r = {.way = {cosf(a), sinf(a)}, .half = (float)o[2] / 2.f, .floor = (float)o[1], .high = (float)o[3], .deep = (float)o[4]};
        // Out from the middle until the rock ends for good.
        for (int j = 400; j-- > 0;) { float t = far * (float)j / 400.f; V3 p = v3(r.way[0] * t, r.way[1] * t, z); Plain plain = plain_at(&b, p); if (hill_at(&b, p, &plain) < 0.f) { mid = t; break; } }
        for (int c = 0; c < 2; c++) r.at[c] = r.way[c] * mid;
        PUSH(m, b.rooms, r);
    }
    for (int c = 0; c < 3; c++) { b.lo.c[c] = lo.c[c] - pad - cell * OFF[c]; b.n[c] = many_of((double)ceilf((hi.c[c] + pad - b.lo.c[c]) / cell)) + 1; }
    sparse_whole(b.n);
    if (!(b.scree <= 0.f)) { SIZED(m, b.foot, b.n[0] * b.n[1]); share(b.foot.n, 256, threads, feet, &b); }
    Grid g = grid_filled(b.n, b.lo, cell, sparse_field(m, b.n, b.lo, cell, field_at, &b, threads)); Net net = grid_net(m, &g, true, threads);
    // Hollows shut up inside it nobody sees, and a game would draw them.
    net_drop_hollows(m, &net, 1.f);
    if (!net.tris.n) return rock_none();
    Bends q = {.g = &g, .net = &net};
    SIZED(m, q.edge, net.p.n); SIZED(m, q.low, net.p.n);
    share(net.p.n, 256, threads, bent, &q);
    *out = net_mesh(m, &net);
    set_f32(m, out, MARK "edge", BY_POINT, q.edge);
    set_f32(m, out, MARK "low", BY_POINT, q.low);
    rock_bare(m, out);
    return NULL;
}
