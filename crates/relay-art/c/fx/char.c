// What a fire does to what stands in it and round it: wood in it is black char, split in blocks, that glows only deep in the cracks where
// it is hottest, with grey ash on top; cloth is a black crust with thin lines of ember that creep over it; stone and iron stay what they
// are and get soot. The C of src/fx/char.rs.
#include "fx/in.h"

int grain_number(const char *name);       // stuff/grain.h, whose own headers have another `Spot` than a picture's

static const char *const wood[] = {"oak", "finewood", "pine", "weathered", "endgrain", "bark", NULL};
static const char *const cloth[] = {"leather", "suede", "linen", "cotton", "canvas", "twill", "denim", "wool", "felt", "satin", "velvet", "knit", "rope", "hair", "leaf", NULL};
static const char *const metals[] = {"brushed", "polished", "forged", "cast", "tarnish", "rust", "verdigris", "mail", NULL};
/// What lies on something else: it is that which burns.
static const char *const coats[] = {"earth", "dirt", "moss", "matted", "snow", "sprayed", "wax", NULL};

void fx_tiles(uint64_t out[4]) {
    const char *const *const of[4] = {wood, cloth, metals, coats};
    for (int k = 0; k < 4; k++) {
        out[k] = 0;
        for (const char *const *w = of[k]; *w; w++) { int n = grain_number(*w); if (n >= 0) out[k] |= (uint64_t)1 << (n & 63); }
    }
}
FxStuff fx_of_tile(const uint64_t tiles[4], uint8_t n) {
    for (int k = 0; k < 3; k++) if (tiles[k] >> (n & 63) & 1) return (FxStuff)(k + 1);
    return FX_OTHER;
}
static bool any_in(const uint8_t *p, size_t n, const char *const *words) {
    for (; *words; words++) if (memmem(p, n, *words, strlen(*words))) return true;
    return false;
}
FxStuff fx_of_name(Text name) {
    static const char *const metal_[] = {"iron", "steel", "metal", "brass", "copper", "bronze", "gold", "silver", NULL};
    static const char *const wood_[] = {"wood", "log", "bark", "oak", "pine", "plank", "stick", "branch", "twig", "timber", "handle", "firewood", "beam", "endgrain", NULL};
    static const char *const cloth_[] = {"rag", "cloth", "linen", "canvas", "rope", "wrap", "wool", "cotton", "fabric", "leather", "straw", "leaves", NULL};
    Mem own;
    mem_open(&own);
    Bytes low = {0};
    for (size_t i = 0; i < name.n; i++) {
        uint8_t c = (uint8_t)name.p[i];
        // The one sign of another alphabet whose small letter is one of these: the Kelvin's K. (The Turkish I becomes an i and a dot, and no
        // word here goes on after that.)
        if (c == 0xe2 && name.n - i > 2 && (uint8_t)name.p[i + 1] == 0x84 && (uint8_t)name.p[i + 2] == 0xaa) { PUSH(&own, low, 'k'); i += 2; continue; }
        PUSH(&own, low, (uint8_t)(c >= 'A' && c <= 'Z' ? c + 32 : c));
    }
    FxStuff is = !low.n ? FX_OTHER : any_in(low.p, low.n, metal_) ? FX_METAL : any_in(low.p, low.n, wood_) ? FX_WOOD : any_in(low.p, low.n, cloth_) ? FX_CLOTH : FX_OTHER;
    mem_close(&own);
    return is;
}

static uint32_t mixed(uint32_t x, uint32_t y, uint32_t z, uint32_t seed) {
    uint32_t h = x * 0x9e3779b1u ^ y * 0x85ebca77u ^ z * 0xc2b2ae3du ^ seed;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    return h ^ (h >> 15);
}
static V3 split(V3 p, uint32_t i[3]) {
    V3 f;
    for (int k = 0; k < 3; k++) { float down = floorf(p.c[k]); f.c[k] = p.c[k] - down; i[k] = (uint32_t)to_i32(down); }
    return f;
}
/// Smooth, about -1 to 1.
static float cloud(V3 p, uint32_t seed) {
    uint32_t i[3];
    V3 f = split(p, i);
    float w[3], face[2];
    for (int k = 0; k < 3; k++) w[k] = f.c[k] * f.c[k] * (3.f - 2.f * f.c[k]);
    for (uint32_t z = 0; z < 2; z++) {
        float row[2];
        for (uint32_t y = 0; y < 2; y++) {
            float a = (float)(mixed(i[0], i[1] + y, i[2] + z, seed) >> 8) / 8388608.f - 1.f, b = (float)(mixed(i[0] + 1, i[1] + y, i[2] + z, seed) >> 8) / 8388608.f - 1.f;
            row[y] = a + (b - a) * w[0];
        }
        face[z] = row[0] + (row[1] - row[0]) * w[1];
    }
    return face[0] + (face[1] - face[0]) * w[2];
}
/// Blocks: how far off the wall to the next one is, in their size, and a number of this one's own.
static float blocks(V3 p, uint32_t seed, float *own) {
    uint32_t i[3];
    V3 f = split(p, i), pa = NOUGHT, pb = NOUGHT;
    float a = 9.f, b = 9.f;
    *own = 0.f;
    for (int k = 0; k < 27; k++) {
        int o[3] = {k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1};
        uint32_t h = mixed(i[0] + (uint32_t)o[0], i[1] + (uint32_t)o[1], i[2] + (uint32_t)o[2], seed);
        V3 q;
        for (int j = 0; j < 3; j++) q.c[j] = (float)o[j] + 0.12f + 0.76f * (float)(h >> (10 * j) & 1023) / 1023.f - f.c[j];
        float d = dot(q, q);
        if (d < a) { b = a; pb = pa; a = d; pa = q; *own = (float)(h >> 22) / 1023.f; } else if (d < b) { b = d; pb = q; }
    }
    return (b - a) * 0.5f / mostf(len(sub(pb, pa)), 1e-4f);
}
/// Char at a place, measured in blocks: how high it stands, how near a crack is, and the block's own number.
static float cracked(V3 p, uint32_t seed, float *wall, float *own) {
    // Pushed about, so that no crack is a ruled line.
    float x = p.c[0] * 1.9f, y = p.c[1] * 1.9f, z = p.c[2] * 1.9f, other;
    V3 q = add(p, mul(v3(cloud(v3(x, y, z), seed ^ 1), cloud(v3(y, z, x), seed ^ 2), cloud(v3(z, x, y), seed ^ 3)), 0.17f));
    *wall = blocks(q, seed, own);
    float small = blocks(mul(q, 2.7f), seed ^ 5, &other), fine = cloud(mul(p, 9.f), seed ^ 7);
    return 0.17f * step(0.f, 0.13f, *wall) + 0.045f * step(0.f, 0.16f, small) + 0.014f * fine + 0.07f * *own;
}

bool fx_char_on(const FxChar *c, V3 at, V3 n, FxStuff of, V3 color, float rough, float metal, bool whole_, FxCharred *out) {
    V3 q = sub(at, c->foot);
    float r = c->round, h = c->high;
    uint32_t seed = c->seed;
    if (q.c[2] < -1.2f * r || q.c[2] > 1.3f * h || q.c[0] * q.c[0] + q.c[1] * q.c[1] > 6.3f * r * r) return false;
    float rho = hypotf(q.c[0], q.c[1]) / r, uneven = cloud(mul(q, 3.1f / r), seed ^ 11);
    // How far what it is made of has burnt there, and how hot it is just now.
    float faces = dot(n, unit(sub(v3(0.f, 0.f, 0.3f * h), q))), z = q.c[2] / h;
    float burnt = step(-0.75f * r, 0.05f * r, q.c[2] + 0.2f * r * uneven) * (1.f - step(0.6f, 1.05f, z + 0.12f * uneven)) * (1.f - step(0.8f, 1.5f, rho + 0.2f * uneven));
    float near = 1.f - step(0.3f, 0.8f, rho), side = near + (1.f - near) * (0.12f + 0.88f * step(-0.3f, 0.5f, faces));
    float hot = step(-0.1f * r, 0.45f * r, q.c[2]) * (1.f - step(0.12f, 0.62f, z + 0.1f * uneven)) * (1.f - step(0.35f, 1.2f, rho)) * side;
    if (of == FX_OTHER || of == FX_METAL) {
        float soot = (1.f - step(0.9f, 2.4f, rho + 0.35f * uneven)) * step(-1.1f * r, 0.f, q.c[2]) * (1.f - step(0.7f, 1.25f, z)) * (0.3f + 0.7f * step(-0.35f, 0.5f, faces));
        if (soot <= 0.004f) return false;
        *out = (FxCharred){mul(color, 1.f - 0.82f * soot), rough + mostf(0.88f - rough, 0.f) * soot * 0.8f, metal * (1.f - 0.75f * soot), NOUGHT, n, 1.f - 0.6f * soot};
        return true;
    }
    if (burnt <= 0.004f) return false;
    // It goes brown before it goes black.
    float brown = step(0.f, 0.45f, burnt);
    static const float to_brown[3] = {0.30f, 0.20f, 0.14f};
    for (int k = 0; k < 3; k++) color.c[k] = color.c[k] * (1.f + (to_brown[k] - 1.f) * brown);
    if (whole_) {
        float k = step(0.3f, 0.6f, burnt);
        for (int j = 0; j < 3; j++) color.c[j] = color.c[j] + (0.022f - color.c[j]) * k;
        *out = (FxCharred){color, rough + (0.75f - rough) * k, metal, NOUGHT, n, 1.f - 0.75f * k};
        return true;
    }
    V3 p = mul(q, 1.f / c->block);
    float up = n.c[2], puff = cloud(mul(p, 0.55f), seed ^ 13) + 0.5f * cloud(mul(p, 1.7f), seed ^ 17);
    float breath = 0.8f + 0.2f * sinf(TAU_F * (c->breath + 0.5f * puff));
    if (of == FX_CLOTH) {
        float k = step(0.12f, 0.4f, burnt + 0.12f * puff);
        // Embers creep over it in thin lines; behind them it is ash.
        float f = cloud(mul(p, 0.9f), seed ^ 19) + 0.5f * cloud(mul(p, 2.3f), seed ^ 23) + 0.25f * cloud(mul(p, 5.9f), seed ^ 29), line = 1.f - step(0.02f, 0.10f, fabsf(f));
        hot = mostf(hot, 0.8f * side * step(-0.8f * r, 0.1f * r, q.c[2]) * (1.f - step(0.12f, 0.62f, z)));
        float ash = step(0.08f, 0.3f, f) * step(0.2f, 0.75f, hot + 0.25f * puff) * (0.35f + 0.65f * step(-0.2f, 0.6f, up));
        float deep = line * step(0.25f, 0.7f, hot + 0.2f * puff) * breath, to = 0.009f + 0.14f * ash;
        static const float ashen[3] = {1.f, 0.97f, 0.93f};
        for (int j = 0; j < 3; j++) color.c[j] = color.c[j] + (to * ashen[j] - color.c[j]) * k;
        *out = (FxCharred){color, rough + (0.86f - rough) * k, metal, mul(heat(c->ramp, 0.2f + 0.42f * deep), 1.5f * deep * k * c->by), n, 1.f - 0.8f * k};
        return true;
    }
    float wall, own, high = cracked(p, seed, &wall, &own);
    // It ends unevenly, and block by block a little: no line goes round a log there, and no block lies on whole wood.
    float k = step(0.1f, 0.62f, burnt + 0.14f * (own - 0.5f) + 0.12f * puff), wide_ = 0.025f + 0.045f * withinf(0.5f + 0.5f * puff, 0.f, 1.f);
    float crack = 1.f - step(0.25f * wide_, wide_, wall), deep = crack * step(0.27f, 0.9f, 0.85f * hot + 0.42f * puff + 0.12f * (own - 0.5f)) * breath;
    // What is next to it is red with it, and hardly more.
    float round_ = expf(-wall / 0.09f) * step(0.55f, 1.f, hot + 0.2f * puff) * 0.22f, g = mostf(deep, round_);
    V3 glow = mul(heat(c->ramp, 0.16f + 0.5f * g), 2.4f * g * sqrtf(g) * k * c->by);
    // Ash lies on what looks up, and rims the blocks that burn.
    float top = step(0.3f, 1.f, up + 0.4f * puff) * step(0.1f, 0.6f, burnt), rim = (1.f - step(0.05f, 0.17f, wall)) * step(0.35f, 0.8f, hot);
    float ash = leastf(0.75f * top * step(-0.35f, 0.5f, puff + 0.5f * cloud(mul(p, 6.f), seed ^ 31)) + 0.25f * rim, 0.9f) * (1.f - crack);
    float black = (0.006f + 0.012f * own) * (1.f - 0.75f * crack);
    // Char has the dull silk of coal, one block more than the next.
    float sheen = 0.6f + 0.26f * own, shines = sheen + (0.92f - sheen) * mostf(ash, crack);
    // How it leans, from how high it stands beside the place.
    const float e = 0.045f;
    V3 u = beside(n), v = cross(n, u);
    float x, y, lean_u = (cracked(add(p, mul(u, e)), seed, &x, &y) - high) / e * k, lean_v = (cracked(add(p, mul(v, e)), seed, &x, &y) - high) / e * k;
    static const float grey[3] = {1.f, 0.98f, 0.96f};
    for (int j = 0; j < 3; j++) color.c[j] = color.c[j] + ((black + (0.13f - black) * ash) * grey[j] - color.c[j]) * k;
    *out = (FxCharred){color, rough + (shines - rough) * k, metal * (1.f - k), glow, unit(sub(n, add(mul(u, lean_u), mul(v, lean_v)))), 1.f - 0.75f * k};
    return true;
}
