// What a vehicle's stuffs look like, painted: clean with the wear of use on its edges, dirty with mud below and dust above, or burnt,
// rusted and bleached. The C of src/vehicle/coat.rs. All of it is written down here; c/paint paints it.
#include "vehicle/coat.h"
#include "vehicle/parts.h"

#define CLEAN VEHICLE_STATE_CLEAN
#define WRECKED VEHICLE_STATE_WRECKED
/// Its kind, its paint, its second colour, whether the paint shines, how high mud goes.
typedef struct { const char *kind; uint32_t paint, second; bool shines; double mud; } Looks;
static const Looks LOOKS[] = {
    {"car", 0x8f1418, 0x17181a, true, 0.62},
    {"pickup", 0x27402f, 0x17181a, true, 0.85},
    {"truck", 0x1d4374, 0xd7d8d6, true, 1.05},
    {"armoured", 0x595d40, 0x595d40, false, 1.25},
    {"motorbike", 0x12386e, 0xc9cbcc, true, 0.55},
    {"rowboat", 0xe4e1d3, 0x1c4560, false, 0.24},
    {"ship", 0xb07d24, 0xb9b19a, false, 3.3},
    {"hovercraft", 0xc9520e, 0xe6e5df, true, 1.0},
    {"spaceship", 0xc9ccce, 0x9c2a18, false, 0.5},
    {"biplane", 0xd2951a, 0x1d3a63, false, 0.7},
    {"fighter", 0x4b5038, 0xc79a1e, false, 0.6},
    {"jet", 0x868e95, 0x38424d, false, 0.6},
    {"transport", 0xa7aeae, 0x1d4a7c, false, 1.0},
    {"helicopter", 0xb5300f, 0xe6e4db, true, 0.7},
    {"airship", 0xb4b8b6, 0x86201c, false, 0.5},
    {"balloon", 0xb8231a, 0xe2a51f, false, 0.6},
    {"drone", 0xd4d6d7, 0xcf4d14, true, 0.02},
    {"tank", 0x5a5c42, 0x5a5c42, false, 1.15},
    {"digger", 0xd9900f, 0x2a2b2d, false, 1.0},
    {"tractor", 0x1f5a2c, 0xd8b21a, true, 1.1},
    {"bus", 0xb01e1c, 0xe8e6df, true, 0.95},
    {"bicycle", 0x1d5a63, 0xc9b48a, true, 0.40},
    {"carriage", 0x4a1018, 0x14110f, true, 0.80},
    {"cart", 0x3d5a66, 0x7a2a1c, false, 0.85},
    {"locomotive", 0x15382a, 0x9c1f16, true, 0.75},
    {"coach", 0x5a161a, 0xd9c79a, true, 0.90},
    {"wagon", 0x6b3324, 0x2b2a29, false, 1.10},
    {"train", 0xe3e6e8, 0x1b4f8f, true, 0.90},
    {"railcar", 0xe3e6e8, 0x1b4f8f, true, 0.90},
    {"minecart", 0x5b5348, 0x3a3631, false, 0.60},
    {"rails", 0x6b4a36, 0x8f8a80, false, 0.},
    {"rails_new", 0x6b4a36, 0x9b968c, false, 0.},
    {"rails_mine", 0x6b4a36, 0x8f8a80, false, 0.},
};
static const Looks *looks(const char *kind) { for (size_t i = 0; i < sizeof LOOKS / sizeof *LOOKS; i++) if (craft_is(LOOKS[i].kind, kind)) return &LOOKS[i]; return LOOKS; }
/// Of what flies: how large its wear is beside a car's, whether what is painted is cloth, what its pilot looks at and sits on.
typedef struct { const char *kind; double size; bool cloth; uint32_t cabin, seat; } Flown;
static const Flown FLOWN[] = {
    {"biplane", 1.0, true, 0x4a3a28, 0x4c2c1a},
    {"fighter", 1.2, false, 0x4d5838, 0x33291f},
    {"jet", 1.4, false, 0x464c52, 0x2c3026},
    {"transport", 2.2, false, 0x5c6360, 0x3a3d40},
    {"helicopter", 1.0, false, 0x54585a, 0x34373b},
    {"airship", 2.6, true, 0x6a5638, 0x4c2c1a},
    {"balloon", 2.0, true, 0x4a3a28, 0x4f2f1b},
    {"drone", 0.12, false, 0x212225, 0x2b2a2c},
};
static const Flown *flown(const char *kind) { for (size_t i = 0; i < sizeof FLOWN / sizeof *FLOWN; i++) if (craft_is(FLOWN[i].kind, kind)) return &FLOWN[i]; return NULL; }

typedef struct { Mem *mem; const VehicleMats *mats; const char *kind; RVehicleState state; uint32_t seed; double mud; const Flown *flown; } Of;

// ---- colours, in linear light
static double light(uint32_t byte) { double x = (double)byte / 255.; return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4); }
static D3 c(uint32_t rgb) { return d3(light(rgb >> 16), light(rgb >> 8 & 255), light(rgb & 255)); }
static D3 shade(D3 a, double by, double gray) {
    double m = 0.2126 * a.c[0] + 0.7152 * a.c[1] + 0.0722 * a.c[2];
    for (int k = 0; k < 3; k++) a.c[k] = within((a.c[k] + (m - a.c[k]) * gray) * by, 0., 1.);
    return a;
}
static D3 to(D3 a, D3 b, double t) { for (int k = 0; k < 3; k++) a.c[k] = a.c[k] + (b.c[k] - a.c[k]) * t; return a; }
static D3 grey(double x) { return d3(x, x, x); }

// ---- fields
#define PUT(mem, T, ...) ({ size_t cap_ = 0; T *put_ = mem_grow(mem, NULL, &cap_, 1, sizeof *put_); *put_ = __VA_ARGS__; put_; })
static RField num(double x) { return (RField){.is = FIELD_NUM, .num = x}; }
static RPattern pattern(RPatternKind kind, double size, uint32_t seed) {
    return (RPattern){.kind = kind, .size = size, .stretch = {{1., 1., 1.}}, .octaves = 5, .rough = 0.5, .seed = seed, .share = 0.5, .laid = LIE_MODEL};
}
static RField noise(RPattern p) { return (RField){.is = FIELD_NOISE, .noise = p}; }
static RField long_cloud(double size, D3 stretch, double gain, double warp, uint32_t seed) {
    RPattern p = pattern(PATTERN_KIND_FBM, size, seed);
    p.octaves = 0; p.rough = gain; p.warp = warp; p.stretch = stretch;
    return noise(p);
}
static RField cloud(double size, double gain, double warp, uint32_t seed) { return long_cloud(size, d3(1., 1., 1.), gain, warp, seed); }
/// Streaks that run down.
static RField runs(double size, uint32_t seed) { return long_cloud(size, d3(1., 1., 11.), 0.6, 0.12, seed); }
static RField scratches(double size, double wide, double share, uint32_t seed) { RPattern p = pattern(PATTERN_KIND_SCRATCHES, size, seed); p.wide = wide; p.share = share; return noise(p); }
static RField spots(double size, double share, uint32_t seed) { RPattern p = pattern(PATTERN_KIND_SPOTS, size, seed); p.share = share; p.warp = 0.35; return noise(p); }
static RField op(const Of *k, RFieldHow how, RField a, RField b) {
    RFields of = {0};
    PUSH(k->mem, of, a);
    PUSH(k->mem, of, b);
    return (RField){.is = FIELD_OP, .op = {how, of}};
}
static RField plus(const Of *k, RField a, RField b) { return op(k, FIELD_HOW_ADD, a, b); }
static RField both(const Of *k, RField a, RField b) { return op(k, FIELD_HOW_MUL, a, b); }
static RField times(const Of *k, RField a, double by) { return both(k, a, num(by)); }
static RField larger(const Of *k, RField a, RField b) { return op(k, FIELD_HOW_MAX, a, b); }
static RField step(const Of *k, RField of, double a, double b) { return (RField){.is = FIELD_STEP, .step = {PUT(k->mem, RField, of), a, b}}; }
static RField upward(void) { return (RField){.is = FIELD_FACING, .facing = {{0., 0., 1.}}}; }
/// `a` about its middle, so many times as strong.
static RField rough(const Of *k, RField a, double by) { return times(k, plus(k, a, num(-0.5)), by); }
/// 1 at a height and under it, 0 from another.
static RField under(const Of *k, double low, double high) { return step(k, (RField){.is = FIELD_AXIS, .axis = 2}, high, low); }

// ---- coats
static RFieldMay is(const Of *k, RField f) { return PUT(k->mem, RField, f); }
static RPaintMay plain(const Of *k, D3 color) { return PUT(k->mem, RPaint, (RPaint){.is = PAINT_ONE, .one = color}); }
static RPaintMay ramp(const Of *k, RField f, D3s colors) { D3s own = AGAIN(k->mem, colors); return PUT(k->mem, RPaint, (RPaint){.is = PAINT_RAMP, .ramp = {f, own}}); }
static RLayer one(const Of *k, D3 color, double r, double metal, RField mask) {
    return (RLayer){.color = plain(k, color), .rough = is(k, num(r)), .metal = is(k, num(metal)), .mask = is(k, mask)};
}
static RLayer stain(const Of *k, D3 color, RField mask) { return (RLayer){.color = plain(k, color), .mask = is(k, mask), .multiply = true}; }
static RU8RealOpt grain(const Of *k, const char *name, double size) {
    int n = k->mats->grain(name);
    return n < 0 ? (RU8RealOpt){0} : (RU8RealOpt){true, {(uint8_t)n, size}};
}

static bool is_ship(const Of *k) { return craft_is(k->kind, "ship"); }
static bool afloat(const Of *k) { return is_ship(k) || craft_is(k->kind, "rowboat"); }
static bool flies(const Of *k) { return k->flown != NULL; }
static double size_of(const Of *k) { return flies(k) ? k->flown->size : 1.; }
static double pick(const Of *k, double clean, double dirty, double wrecked) { return k->state == CLEAN ? clean : k->state == WRECKED ? wrecked : dirty; }

/// Soot, and in the middle of it paint burnt off to rust and ash.
static void burnt(const Of *k, RLayers *v, double takes) {
    uint32_t s = k->seed;
    double w = is_ship(k) ? 3. : size_of(k);
    Fires fires = wreck_burnt(k->kind);
    if (!fires.n) return;
    RField near = {0};
    for (size_t i = 0; i < fires.n; i++) {
        RField f = step(k, (RField){.is = FIELD_BALL, .ball = {fires.p[i].at, d3(fires.p[i].far, fires.p[i].far, fires.p[i].far)}}, 1.15, 0.25);
        near = i ? larger(k, near, f) : f;
    }
    near = plus(k, plus(k, near, rough(k, cloud(0.30 * w, 0.62, 0.5, s + 21), 0.8)), rough(k, cloud(0.03 * w, 0.70, 0., s + 22), 0.35));
    PUSH(k->mem, *v, one(k, c(0x14110f), 0.95, 0., times(k, times(k, step(k, near, 0.20, 0.72), 0.93), takes)));
    PUSH(k->mem, *v, one(k, c(0x6d655c), 0.97, 0., times(k, times(k, both(k, step(k, near, 0.78, 1.1), step(k, cloud(0.07 * w, 0.70, 0.3, s + 23), 0.45, 0.68)), 0.75), takes)));
}
/// What lies on everything: dust from above, mud from below, soot where it burnt.
static void weather(const Of *k, RLayers *v, double takes) {
    uint32_t s = k->seed;
    double w = is_ship(k) ? 5. : size_of(k);
    // What gathers in corners even of a clean one.
    RField turned = op(k, FIELD_HOW_SUB, num(1.), (RField){.is = FIELD_AO, .ao = 0.04 * w});
    RField hid = larger(k, times(k, step(k, turned, 0.25, 0.9), 0.8), times(k, (RField){.is = FIELD_CAVITY, .cavity = 0.012 * w}, 0.8));
    hid = plus(k, hid, rough(k, cloud(0.05 * w, 0.65, 0.3, s + 1), 0.6));
    PUSH(k->mem, *v, one(k, c(0x221d17), 0.9, 0., times(k, times(k, step(k, hid, 0.15, 0.95), pick(k, 0.35, 0.85, 0.9)), takes)));
    if (k->state == CLEAN) return;
    bool wreck = k->state == WRECKED, wet = afloat(k);
    // Dust: settled on what faces up, rubbed thin in patches, run down the sides by rain.
    D3 dust = c(wet ? 0x8d8975 : 0x8f7f64);
    // A film and no pattern: thick on what lies flat and low down, where the wheels throw it, thin on the sides, and nowhere of a sudden.
    RField lie = plus(k, plus(k, times(k, step(k, upward(), 0.20, 0.98), 0.46), times(k, both(k, under(k, k->mud * 0.5, k->mud * 2.4), step(k, upward(), 0.9, 0.3)), 0.44)), num(0.07));
    RField patch = plus(k, times(k, step(k, cloud(0.60 * w, 0.55, 0.5, s + 2), 0.20, 0.80), wreck ? 0.5 : 0.30), num(wreck ? 0.5 : 0.70));
    RField fine = plus(k, times(k, step(k, cloud(0.008 * w, 0.72, 0.2, s + 3), 0.18, 0.78), 0.24), num(0.76));
    RField lies = times(k, both(k, both(k, lie, patch), fine), takes);
    if (wet && !wreck) PUSH(k->mem, *v, one(k, dust, 0.9, 0., times(k, lies, 0.30)));
    else PUSH(k->mem, *v, one(k, dust, 0.93, 0., times(k, lies, wreck ? 0.62 : 0.70)));
    RField side = step(k, upward(), 0.55, 0.05);
    PUSH(k->mem, *v, stain(k, to(dust, grey(0.5), 0.3), times(k, times(k, both(k, both(k, step(k, runs(0.011 * w, s + 4), 0.54, 0.86), side), step(k, cloud(0.5 * w, 0.55, 0.3, s + 12), 0.40, 0.75)), wreck ? 0.6 : 0.38), takes)));
    // Mud thrown up: solid at the foot, then splashes, then drops.
    D3 mud = c(wet ? 0x2c3320 : 0x3a2a1b), pale = c(wet ? 0x5b6244 : 0x7d6448);
    RField up = times(k, under(k, k->mud * 0.12, k->mud), 1.05);
    RField field = plus(k, plus(k, up, rough(k, cloud(0.17 * w, 0.60, 0.5, s + 5), wreck ? 1.5 : 0.85)), rough(k, cloud(0.016 * w, 0.74, 0.2, s + 6), 0.95));
    double cut = wreck ? 0.72 : 0.56;
    PUSH(k->mem, *v, ((RLayer){.color = ramp(k, cloud(0.06 * w, 0.66, 0.3, s + 7), THE(D3s, mud, to(mud, pale, 0.45), pale)), .rough = is(k, num(0.95)), .metal = is(k, num(0.)),
        .height = is(k, times(k, cloud(0.011, 0.68, 0.2, s + 8), 9e-4 * least(w, 1.))), .mask = is(k, times(k, step(k, field, cut, cut + 0.16), takes))}));
    if (!wet) {
        RField drops = larger(k, step(k, spots(0.020 * w, 0.42, s + 9), 0.25, 0.6), step(k, spots(0.007 * w, 0.5, s + 10), 0.3, 0.6));
        drops = both(k, both(k, drops, under(k, k->mud * 0.5, k->mud * 1.7)), step(k, cloud(0.3 * w, 0.55, 0.3, s + 11), 0.42, 0.62));
        PUSH(k->mem, *v, one(k, to(mud, pale, 0.6), 0.95, 0., times(k, times(k, drops, 0.9), takes)));
    }
    if (wreck) burnt(k, v, takes);
}
/// Rust that begins at edges and chips and spreads.
static void rust(const Of *k, RLayers *v, double much) {
    uint32_t s = k->seed;
    if (much <= 0.) return;
    RField at = plus(k, times(k, (RField){.is = FIELD_EDGE, .edge = 0.012}, 0.45), times(k, (RField){.is = FIELD_CAVITY, .cavity = 0.03}, 0.30));
    at = plus(k, plus(k, at, times(k, cloud(0.34, 0.66, 0.5, s + 31), 0.95)), rough(k, cloud(0.02, 0.74, 0.2, s + 32), 0.65));
    double cut = 1.02 - 0.55 * much;
    // It bleeds down the paint under it.
    PUSH(k->mem, *v, stain(k, c(0x9a5a31), times(k, both(k, step(k, at, cut - 0.28, cut + 0.05), step(k, runs(0.022, s + 34), 0.36, 0.72)), 0.8)));
    PUSH(k->mem, *v, ((RLayer){.color = ramp(k, cloud(0.045, 0.72, 0.3, s + 33), THE(D3s, c(0x23140e), c(0x40241a), c(0x5f3420), c(0x82492a), c(0x9c6039))), .rough = is(k, num(0.93)), .metal = is(k, num(0.)),
        .height = is(k, times(k, cloud(0.006, 0.74, 0., s + 35), 3.5e-4)), .mask = is(k, step(k, at, cut, cut + 0.09)), .grain = grain(k, "rust", 1.), .fill = 0.7}));
}
/// Sheet metal, painted: primer and bare metal where its edges were knocked.
static RLayers paint(const Of *k, D3 color, bool shines) {
    uint32_t s = k->seed;
    double wear = pick(k, shines ? 0.04 : 0.16, 0.42, 0.9), w = is_ship(k) ? 4. : size_of(k);
    bool on_wood = afloat(k), star = craft_is(k->kind, "spaceship");
    if (k->state != CLEAN) color = k->state == WRECKED ? shade(color, 0.82, 0.30) : shade(color, 0.94, 0.06);
    double r = shines ? pick(k, 0.34, 0.42, 0.66) : pick(k, 0.52, 0.62, 0.82);
    bool even = shines && k->state == CLEAN;
    RLayers v = {0};
    PUSH(k->mem, v, ((RLayer){
        .color = ramp(k, plus(k, times(k, cloud(0.5 * w, 0.6, 0.4, s + 41), 0.7), times(k, cloud(0.05 * w, 0.65, 0.2, s + 42), 0.3)),
            THE(D3s, even ? shade(color, 0.985, 0.) : k->state == WRECKED ? shade(color, 0.84, 0.04) : shade(color, 0.95, 0.02), color, even ? shade(color, 1.015, 0.) : k->state == WRECKED ? shade(color, 1.12, 0.10) : shade(color, 1.04, 0.03))),
        .rough = is(k, plus(k, num(r - 0.04), times(k, cloud(0.09 * w, 0.62, 0.3, s + 43), shines ? 0.06 : 0.14))),
        .metal = is(k, num(0.)),
        .height = is(k, times(k, cloud(0.004, 0.5, 0., s + 44), on_wood ? 1.2e-4 : 6e-6)),
        .grain = grain(k, shines ? "none" : "paint", 1.)}));
    // Bleached by the sun where it faces it.
    if (k->state == WRECKED) PUSH(k->mem, v, one(k, to(shade(color, 1.5, 0.5), grey(0.55), 0.25), 0.88, 0., times(k, both(k, step(k, upward(), -0.1, 0.9), step(k, cloud(0.25 * w, 0.66, 0.4, s + 45), 0.36, 0.7)), 0.55)));
    // Chips: at every edge that is touched, and in patches of the flats.
    RField rag = rough(k, cloud(0.016 * w, 0.70, 0.4, s + 46), 1.25);
    RField touched = plus(k, times(k, step(k, cloud(0.24 * w, 0.58, 0.4, s + 47), 0.30, 0.66), 0.6), num(0.45));
    RField flat = both(k, step(k, spots(0.030 * w, 0.30, s + 48), 0.1, 0.9), step(k, cloud(0.30 * w, 0.6, 0.4, s + 49), 0.66 - 0.26 * wear, 0.80 - 0.26 * wear));
    RField gone = plus(k, both(k, (RField){.is = FIELD_EDGE, .edge = (0.0035 + 0.007 * wear) * w}, touched), times(k, rag, 0.8));
    gone = larger(k, gone, plus(k, times(k, flat, even ? 0. : 0.35 + 0.75 * wear), times(k, rag, 0.5)));
    double cut = 1.02 - 0.62 * wear;
    RLayer primer = one(k, c(on_wood ? 0xa99a82 : flies(k) ? 0x7d7c45 : 0x77716a), 0.78, 0., step(k, gone, cut - 0.03, cut));
    primer.height = is(k, num(-5e-5));
    PUSH(k->mem, v, primer);
    RLayer base = one(k, c(on_wood ? 0x6f5136 : 0x8a8b8c), on_wood ? 0.85 : 0.42, on_wood ? 0. : 1., step(k, gone, cut + 0.07, cut + 0.10));
    base.height = is(k, num(-4e-5));
    PUSH(k->mem, v, base);
    if (wear > 0.3) PUSH(k->mem, v, one(k, to(shade(color, 1.7, 0.4), grey(0.6), 0.2), 0.7, 0., times(k, scratches(0.09 * w, 0.0006 * w, 0.5 * wear, s + 50), 0.6)));
    // What shines is a few years old at most: dirt lies on it, but no seam of it rusts yet.
    if (!on_wood && !star && !flies(k)) rust(k, &v, pick(k, 0., shines ? 0. : 0.10, 0.78));
    // Streaks of heat and oil back along it from every gap.
    if (star) PUSH(k->mem, v, stain(k, c(0x6b5f52), times(k, step(k, long_cloud(0.05, d3(1., 14., 1.), 0.6, 0.1, s + 51), 0.52, 0.86), pick(k, 0.28, 0.75, 0.9))));
    else if (flies(k)) PUSH(k->mem, v, stain(k, c(0x6b5f52), times(k, step(k, long_cloud(0.05 * w, d3(1., 14., 1.), 0.6, 0.1, s + 51), 0.56, 0.90), pick(k, 0.14, 0.55, 0.8))));
    return v;
}
/// What one sits among in a clean one: matt, even, a little darker in its folds.
static RLayers inside(const Of *k, uint32_t rgb, double r) {
    D3 color = c(rgb);
    RLayers v = {0};
    PUSH(k->mem, v, ((RLayer){.color = ramp(k, cloud(0.12, 0.6, 0.3, k->seed + 71), THE(D3s, shade(color, 0.92, 0.), shade(color, 1.08, 0.))),
        .rough = is(k, plus(k, num(r), times(k, cloud(0.03, 0.6, 0.2, k->seed + 72), 0.06))), .metal = is(k, num(0.))}));
    return v;
}
/// Cloth drawn tight over ribs or full of air, and painted: it fades and stains, but nothing of it chips.
static RLayers cloth(const Of *k, D3 color) {
    uint32_t s = k->seed;
    double w = size_of(k);
    if (k->state != CLEAN) color = k->state == WRECKED ? shade(color, 0.80, 0.30) : shade(color, 0.92, 0.10);
    RLayers v = {0};
    PUSH(k->mem, v, ((RLayer){.color = ramp(k, plus(k, times(k, cloud(0.9 * w, 0.6, 0.4, s + 81), 0.65), times(k, cloud(0.06 * w, 0.66, 0.2, s + 82), 0.35)), THE(D3s, shade(color, pick(k, 0.93, 0.86, 0.74), 0.03), color, shade(color, pick(k, 1.05, 1.10, 1.22), pick(k, 0.02, 0.06, 0.16)))),
        .rough = is(k, plus(k, num(pick(k, 0.50, 0.66, 0.86)), times(k, cloud(0.12 * w, 0.62, 0.3, s + 83), 0.10))), .metal = is(k, num(0.)), .height = is(k, times(k, cloud(0.012, 0.6, 0., s + 84), 6e-5)), .grain = grain(k, "linen", 1.)}));
    // Bleached where the sun stands on it, streaked where rain ran down.
    PUSH(k->mem, v, one(k, to(shade(color, 1.35, 0.35), grey(0.6), 0.15), 0.8, 0., times(k, both(k, step(k, upward(), 0.1, 0.95), step(k, cloud(0.5 * w, 0.62, 0.4, s + 85), 0.34, 0.74)), pick(k, 0.10, 0.34, 0.55))));
    PUSH(k->mem, v, stain(k, c(0x8d7f68), times(k, step(k, runs(0.05 * w, s + 86), 0.52, 0.86), pick(k, 0.10, 0.5, 0.8))));
    // Water marks with a dark rim, on one that stood out.
    if (k->state != CLEAN) PUSH(k->mem, v, stain(k, c(0x6e6350), times(k, step(k, cloud(0.7 * w, 0.62, 0.6, s + 87), 0.46, 0.80), pick(k, 0., 0.45, 0.8))));
    return v;
}
/// Willow, woven: every wand a little other than the next, dark between them.
static RLayers willow(const Of *k) {
    uint32_t s = k->seed;
    D3 base = c(k->state == CLEAN ? 0x9a6c3a : k->state == WRECKED ? 0x77654c : 0x94703f);
    RLayers v = {0};
    PUSH(k->mem, v, ((RLayer){.color = ramp(k, plus(k, times(k, long_cloud(0.018, d3(6., 6., 1.), 0.6, 0.2, s + 91), 0.75), times(k, cloud(0.25, 0.6, 0.3, s + 92), 0.25)), THE(D3s, shade(base, 0.52, 0.), shade(base, 0.85, 0.02), base, shade(base, 1.32, 0.05))),
        .rough = is(k, num(pick(k, 0.55, 0.72, 0.9))), .metal = is(k, num(0.)), .height = is(k, times(k, long_cloud(0.004, d3(9., 9., 1.), 0.6, 0., s + 93), 3e-4))}));
    PUSH(k->mem, v, one(k, c(0x23170c), 0.95, 0., times(k, step(k, op(k, FIELD_HOW_SUB, num(1.), (RField){.is = FIELD_AO, .ao = 0.02}), 0.35, 0.95), 0.8)));
    return v;
}
/// Canvas in cloths sewn side by side.
static RLayers sail(const Of *k) {
    uint32_t s = k->seed;
    D3 base = c(k->state == CLEAN ? 0xd8ccb0 : k->state == WRECKED ? 0x9f9072 : 0xc2b28f);
    RField aft = step(k, larger(k, (RField){.is = FIELD_FACING, .facing = {{0., 1., 0.}}}, (RField){.is = FIELD_FACING, .facing = {{0., -1., 0.}}}), 0.55, 0.75);
    RField across[3];
    for (int i = 0; i < 3; i++) across[i] = (RField){.is = FIELD_WAVE, .wave = {PUT(k->mem, RField, (RField){.is = FIELD_AXIS, .axis = (uint8_t)i}), i == 2 ? 3.1 : 0.62}};
    RLayers v = {0};
    PUSH(k->mem, v, ((RLayer){.color = ramp(k, plus(k, times(k, cloud(1.6, 0.62, 0.4, s + 61), 0.6), times(k, cloud(0.12, 0.7, 0.2, s + 62), 0.4)), THE(D3s, shade(base, 0.82, 0.05), base, shade(base, 1.10, 0.03))),
        .rough = is(k, num(0.92)), .metal = is(k, num(0.)), .height = is(k, times(k, cloud(0.02, 0.6, 0., s + 63), 4e-4)), .grain = grain(k, "linen", 2.)}));
    // Seams: two cloths thick, so darker, with the stitches' shade beside. Those of a sail set along the ship run the other way about.
    PUSH(k->mem, v, stain(k, c(0xa8977a), times(k, both(k, step(k, across[0], 0.955, 0.985), aft), 0.75)));
    PUSH(k->mem, v, stain(k, c(0xa8977a), times(k, both(k, step(k, across[1], 0.955, 0.985), plus(k, num(1.), times(k, aft, -1.))), 0.75)));
    PUSH(k->mem, v, stain(k, c(0xc9bb9e), times(k, step(k, across[2], 0.985, 0.995), 0.6)));
    PUSH(k->mem, v, stain(k, c(0x8d7c5c), times(k, step(k, runs(0.35, s + 64), 0.52, 0.85), pick(k, 0.25, 0.65, 0.85))));
    if (k->state != CLEAN) PUSH(k->mem, v, stain(k, c(0x5b5442), times(k, step(k, cloud(2.6, 0.62, 0.6, s + 65), 0.40, 0.85), pick(k, 0., 0.55, 0.75))));
    if (k->state == WRECKED) burnt(k, &v, 0.8);
    return v;
}

static VehicleLook ready(const Of *k, uint32_t color) {
    return (VehicleLook){.color = {true, c(color)}, .wear = pick(k, 0.25, 0.45, 0.75), .dirt = pick(k, 0.12, 0.6, 0.8), .age = pick(k, 0.1, 0.35, 0.85), .scale = size_of(k), .seed = k->seed};
}
static RLayers made(const Of *k, const char *name, VehicleLook l) { return k->mats->made(k->mats->of, k->mem, name, &l); }
static RLayers colour(const Of *k, D3 color, double r) { RLayers v = {0}; PUSH(k->mem, v, one(k, color, r, 0., num(1.))); return v; }

/// Rails and what they lie on: rusty but for the strip that wheels run on, creosote gone grey, broken stone brown with what falls from trains.
static bool of_rails(const Of *k) { return !strncmp(k->kind, "rails", 5); }
static RLayers railed(const Of *k, Stuff m, D3 first, D3 second) {
    uint32_t s = k->seed;
    bool clean = k->state == CLEAN, wreck = k->state == WRECKED, mine = craft_is(k->kind, "rails_mine");
    RLayers v = {0};
    VehicleLook l = ready(k, 0);
    D3 dust = c(mine ? 0x4a3c30 : 0x7d6a54);
    switch (m) {
    case METAL:
        l.color.v = c(0xb4b6b8);
        l.rough = (RRealOpt){true, pick(k, 0.24, 0.36, 0.7)};
        v = made(k, "steel", l);
        if (!clean) rust(k, &v, wreck ? 0.85 : 0.22);
        return v;
    case STEEL: case TRIM:
        PUSH(k->mem, v, ((RLayer){.color = ramp(k, plus(k, times(k, cloud(0.22, 0.6, 0.4, s + 91), 0.5), times(k, cloud(0.012, 0.72, 0.2, s + 92), 0.5)), THE(D3s, shade(first, 0.45, 0.1), shade(first, 0.8, 0.), first, shade(first, 1.35, 0.1))),
            .rough = is(k, num(m == TRIM ? 0.88 : 0.80)), .metal = is(k, num(0.12)), .height = is(k, times(k, cloud(0.005, 0.74, 0., s + 93), 2.5e-4)), .grain = grain(k, "rust", 1.)}));
        break;
    case WOOD:
        l.color.v = c(clean ? (mine ? 0x6b4c30 : 0x4a3a2c) : 0x5a5046);
        l.age = pick(k, 0.45, 0.75, 0.95);
        v = made(k, "wood", l);
        // Oil and iron in the middle, sun at the ends.
        PUSH(k->mem, v, stain(k, c(0x2a211a), times(k, step(k, cloud(0.35, 0.62, 0.4, s + 94), 0.42, 0.80), 0.6)));
        break;
    case SECOND:
        l.color.v = second;
        v = made(k, "concrete", l);
        break;
    case STONE: {
        // Broken stone: each with a tone and faces of its own, dark where they meet. One seed says where the stones lie, so that tone and height agree.
        double size = mine ? 0.034 : 0.056;
        D3 base = c(mine ? 0x62564c : 0x86817a);
        RPattern p = pattern(PATTERN_KIND_CELLS, size, s + 95);
        p.warp = 0.25;
        RField round = noise(p);
        p.kind = PATTERN_KIND_CRYSTALS;
        RField own = noise(p);
        RField gap = step(k, round, 0.62, 0.98);
        RPattern f = pattern(PATTERN_KIND_FACETS, size * 0.62, s + 96);
        RField face = noise(f);
        PUSH(k->mem, v, ((RLayer){.color = ramp(k, plus(k, times(k, own, 0.8), times(k, cloud(0.006, 0.65, 0., s + 101), 0.2)), THE(D3s, shade(base, 0.42, 0.), to(shade(base, 0.75, 0.), c(0x5a4030), 0.3), base, to(shade(base, 1.0, 0.), c(0x8a6a50), 0.35), shade(base, 1.55, 0.3))),
            .rough = is(k, num(0.9)), .metal = is(k, num(0.)), .height = is(k, plus(k, times(k, op(k, FIELD_HOW_SUB, num(1.), step(k, round, 0.30, 1.0)), size * 0.42), times(k, face, size * 0.22))), .grain = grain(k, "stone", 1.)}));
        PUSH(k->mem, v, stain(k, c(0x17130f), times(k, gap, 0.92)));
        // Browner toward the rails, with what falls from trains and grinds off their wheels.
        PUSH(k->mem, v, stain(k, c(0x7a5238), times(k, step(k, cloud(0.9, 0.62, 0.4, s + 97), 0.30, 0.75), pick(k, 0.45, 0.75, 0.75))));
        // Earth lies between the stones and leaves their tops bare.
        if (!clean) PUSH(k->mem, v, one(k, dust, 0.96, 0., times(k, both(k, step(k, round, 0.40, 0.75), step(k, cloud(0.7, 0.6, 0.5, s + 99), 0.36, 0.60)), 0.85)));
        if (wreck) burnt(k, &v, 1.);
        return v;
    }
    default: return colour(k, c(0x18181a), 0.85);
    }
    RField turned = op(k, FIELD_HOW_SUB, num(1.), (RField){.is = FIELD_AO, .ao = 0.05});
    PUSH(k->mem, v, one(k, c(0x1d1814), 0.95, 0., times(k, step(k, plus(k, turned, rough(k, cloud(0.03, 0.65, 0.3, s + 98), 0.4)), 0.30, 1.0), 0.75)));
    if (!clean) PUSH(k->mem, v, one(k, dust, 0.96, 0., times(k, both(k, step(k, upward(), 0.1, 0.9), step(k, plus(k, cloud(0.5, 0.6, 0.5, s + 99), times(k, cloud(0.02, 0.72, 0.2, s + 100), 0.4)), 0.50, 1.10)), 0.7)));
    if (wreck) burnt(k, &v, 1.);
    return v;
}

static RLayers coats(const Of *k, Stuff m, D3 first, D3 second, bool shines) {
    if (of_rails(k)) return railed(k, m, first, second);
    bool big = is_ship(k), bike = craft_is(k->kind, "motorbike"), wreck = k->state == WRECKED;
    // Mud does not stay on what a wiper goes over or what is within.
    double takes = 1.;
    VehicleLook l;
    RLayers v = {0};
    switch (m) {
    case PAINT: v = (flies(k) && k->flown->cloth) ? cloth(k, first) : paint(k, first, shines); break;
    case SECOND: v = (flies(k) && k->flown->cloth) ? cloth(k, second) : paint(k, second, false); break;
    case TRIM:
        l = ready(k, afloat(k) ? 0x1c1a18 : 0x1a1b1d);
        l.rough = (RRealOpt){true, afloat(k) ? 0.72 : 0.55};
        if (big) l.scale = 4.;
        v = made(k, "plastic", l);
        break;
    case METAL:
        if (big) { l = ready(k, 0xb98b3a); l.age = pick(k, 0.15, 0.5, 0.9); l.scale = 3.; v = made(k, "brass", l); break; }
        l = ready(k, 0xc3c5c8);
        l.rough = (RRealOpt){true, pick(k, 0.24, 0.36, 0.55)};
        l.rust = (RRealOpt){true, 0.};
        v = made(k, "steel", l);
        if (!flies(k)) rust(k, &v, pick(k, 0., 0., 0.62));
        break;
    case STEEL:
        l = ready(k, 0x56575a);
        l.rough = (RRealOpt){true, 0.5};
        l.rust = (RRealOpt){true, 0.};
        v = made(k, "steel", l);
        rust(k, &v, flies(k) ? pick(k, 0., 0., 0.36) : pick(k, 0., 0.14, 0.85));
        break;
    case RUBBER: v = made(k, "rubber", ready(k, 0x1c1c1d)); break;
    case CABIN:
        takes = k->state == CLEAN ? 0. : 0.35;
        if (k->state == CLEAN) { v = inside(k, flies(k) ? k->flown->cabin : 0x212225, 0.72); break; }
        l = ready(k, flies(k) ? k->flown->cabin : 0x26272a);
        l.rough = (RRealOpt){true, 0.68};
        v = made(k, "plastic", l);
        break;
    case SEAT:
        takes = k->state == CLEAN ? 0. : 0.35;
        if (k->state == CLEAN && !bike) { v = inside(k, flies(k) ? k->flown->seat : 0x2b2a2c, flies(k) ? 0.6 : 0.86); break; }
        l = ready(k, bike ? 0x1a1817 : flies(k) ? k->flown->seat : 0x2c2724);
        l.rough = (RRealOpt){true, 0.6};
        v = made(k, "leather", l);
        break;
    case WOOD:
        l = ready(k, wreck ? 0x7b6248 : big ? 0x5f4229 : 0x6f4526);
        l.kind = wreck ? "weathered" : "mahogany";
        l.rough = (RRealOpt){true, pick(k, 0.40, 0.58, 0.85)};
        l.scale = big ? 3. : 1.;
        v = made(k, "wood", l);
        break;
    case DECK:
        l = ready(k, big ? 0x8d7450 : 0xa27b4c);
        l.kind = wreck ? "weathered" : "pine";
        l.rough = (RRealOpt){true, pick(k, 0.6, 0.7, 0.88)};
        l.scale = big ? 2.5 : 1.;
        v = made(k, "wood", l);
        break;
    case SAIL:
        if (flies(k)) { v = cloth(k, c(0xddd3b8)); break; }
        v = sail(k);
        takes = 0.;
        break;
    case ROPE:
        if (craft_is(k->kind, "balloon")) { v = willow(k); takes = 0.7; break; }
        v = made(k, "rope", ready(k, 0x8a744f)); takes = 0.5; break;
    case GLASS: v = colour(k, c(0xb9c6c1), 0.02); takes = 0.55; break;
    case LAMP: v = colour(k, d3(0.92, 0.94, 1.), 0.2); break;
    case RED: v = colour(k, c(0x8c0a08), 0.16); break;
    case AMBER: v = colour(k, c(0xc8620a), 0.16); break;
    case PLATE: v = colour(k, c(0xdcdcd4), 0.42); break;
    case GLOW: v = colour(k, c(0x0b1a28), 0.12); takes = 0.3; break;
    case BRASS:
        l = ready(k, 0xb98b3a);
        l.rough = (RRealOpt){true, pick(k, 0.22, 0.40, 0.6)};
        v = made(k, "brass", l);
        break;
    case COAL:
        // Black, broken: a dull ground with faces that shine.
        PUSH(k->mem, v, ((RLayer){.color = ramp(k, cloud(0.05, 0.7, 0.3, k->seed + 81), THE(D3s, c(0x0c0c0d), c(0x17171a), c(0x232327))), .rough = is(k, plus(k, num(0.38), times(k, cloud(0.03, 0.6, 0.2, k->seed + 82), 0.4))), .metal = is(k, num(0.)),
            .height = is(k, times(k, cloud(0.03, 0.62, 0.3, k->seed + 83), 5e-3))}));
        takes = 0.3;
        break;
    case CLOTH:
        takes = k->state == CLEAN ? 0. : 0.35;
        l = ready(k, craft_is(k->kind, "bus") ? 0x1f3f78 : craft_is(k->kind, "coach") ? 0x6b1f22 : craft_is(k->kind, "carriage") ? 0x7a1a24 : 0x24505e);
        v = made(k, "wool", l);
        break;
    case STONE: v = made(k, "granite", ready(k, 0x7f7a73)); break;
    case NO_STUFF: break;
    }
    if (takes > 0.) weather(k, &v, takes);
    return v;
}

/// What a stuff of a vehicle in some state is called: one that is clean shines, and has other names than one that is not.
const char *vehicle_called(const char *kind, RVehicleState state, Stuff m) {
    if (m == PAINT) return looks(kind)->shines && state == CLEAN ? "Paint" : "OldPaint";
    // A canopy is clearer than the windows of a car: one is to see who sits in it.
    if (m == GLASS && flown(kind)) return state == WRECKED ? "BrokenCanopy" : state == CLEAN ? "Canopy" : "DustyCanopy";
    if (m == GLASS && state != CLEAN) return state == WRECKED ? "BrokenPane" : "DustyPane";
    if (state == WRECKED && (m == LAMP || m == GLOW)) return m == LAMP ? "DeadLamp" : "DeadGlow";
    return craft_stuff(m);
}

/// What a picture cannot say of one: a clear coat, glass, light. False: there is nothing.
static bool beyond(RStuff *s) {
    static const struct { const char *name; bool colored; D3 color; double rough, coat, coat_rough, glass; bool glows; D3 glow; double power; } ALL[] = {
        {.name = "Paint", .coat = 1., .coat_rough = 0.03},
        {.name = "RedLamp", .coat = 1., .coat_rough = 0.02},
        {.name = "AmberLamp", .coat = 1., .coat_rough = 0.02},
        {.name = "Pane", .colored = true, .color = {{0.66, 0.74, 0.72}}, .rough = 0., .glass = 1.},
        {.name = "BrokenPane", .colored = true, .color = {{0.62, 0.70, 0.67}}, .rough = 0.12, .glass = 0.9},
        {.name = "DustyPane", .colored = true, .color = {{0.56, 0.54, 0.47}}, .rough = 0.09, .glass = 0.88},
        {.name = "Canopy", .colored = true, .color = {{0.94, 0.97, 0.96}}, .rough = 0., .glass = 1.},
        {.name = "BrokenCanopy", .colored = true, .color = {{0.84, 0.89, 0.87}}, .rough = 0.09, .glass = 0.94},
        {.name = "DustyCanopy", .colored = true, .color = {{0.86, 0.85, 0.80}}, .rough = 0.04, .glass = 0.96},
        {.name = "Lamp", .colored = true, .color = {{0.9, 0.92, 1.}}, .rough = 0.2, .glows = true, .glow = {{1., 0.97, 0.90}}, .power = 1.6},
        {.name = "DeadLamp", .colored = true, .color = {{0.35, 0.34, 0.30}}, .rough = 0.5},
        {.name = "Glow", .colored = true, .color = {{0.01, 0.03, 0.06}}, .rough = 0.12, .glows = true, .glow = {{0.16, 0.55, 1.}}, .power = 1.1},
        {.name = "DeadGlow", .colored = true, .color = {{0.02, 0.022, 0.025}}, .rough = 0.35},
    };
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (recipe_is(s->name, ALL[i].name)) {
        __auto_type a = &ALL[i];
        if (a->coat > 0.) { s->coat = a->coat; s->coat_rough = (RRealOpt){true, a->coat_rough}; }
        if (a->colored) { s->color = (RD3Opt){true, a->color}; s->rough = (RRealOpt){true, a->rough}; s->metal = (RRealOpt){true, 0.}; }
        if (a->glass > 0.) { s->glass = a->glass; s->ior = (RRealOpt){true, 1.5}; s->depth = (RRealOpt){true, 0.}; }
        if (a->glows) { s->glow = (RD3Opt){true, a->glow}; s->power = (RRealOpt){true, a->power}; }
        return true;
    }
    return false;
}
static RStuff *stuff_of(RStuffs *all, Text name) { for (size_t i = 0; i < all->n; i++) if (recipe_alike(AT(*all, i).name, name)) return &AT(*all, i); return NULL; }
void vehicle_stuffs(Mem *mem, RTexts mats, RStuffs *all, RSpan span) {
    for (size_t i = 0; i < mats.n; i++) {
        RStuff s = {.name = AT(mats, i), .span = span};
        if (!stuff_of(all, s.name) && beyond(&s)) PUSH(mem, *all, s);
    }
}

RTexture vehicle_texture(Mem *mem, const Craft *b, const RVehicleSpec *s, RSpan span, const VehicleMats *mats) {
    // A kind it does not know is none of its words, and looks like a car.
    const char *kind = "";
    for (size_t i = 0; i < sizeof LOOKS / sizeof *LOOKS; i++) if (recipe_is(s->kind, LOOKS[i].kind)) kind = LOOKS[i].kind;
    const Looks *look = looks(kind);
    RVehicleState state = s->look.state;
    uint32_t size = s->look.pixels, margin = size / 256;
    margin = margin < 2 ? 2 : margin > 64 ? 64 : margin;
    D3 first = s->look.paint.is ? s->look.paint.v : c(look->paint), second = s->look.second.is ? s->look.second.v : craft_is(kind, "armoured") ? first : c(look->second);
    Of of = {mem, mats, kind, state, (uint32_t)s->seed * 131u + 7u, look->mud, flown(kind)};
    bool there[NO_STUFF] = {false};
    // Glass and lamps are said whole by vehicle_stuffs: no picture is painted for them.
    EACH(PartAt, p, b->parts) if (p->s.t.n && p->of != GLASS && p->of != LAMP && p->of != GLOW) SPOT(there, p->of) = true;
    RTexture out = {.size = size, .margin = margin, .grain = 1., .green = GREEN_UNREAL, .out = TEX_OUT_GLB, .span = span};
    RTexSet body = {.name = recipe_words("Body"), .size = size, .margin = margin};
    for (Stuff m = 0; m < NO_STUFF; m++) {
        if (!SPOT(there, m)) continue;
        Text name = recipe_words(vehicle_called(kind, state, m));
        PUSH(mem, out.mats, ((RTextMat){name, {coats(&of, m, first, second, look->shines)}}));
        // What is hidden or black needs fewer pixels.
        double dense = m == TRIM || m == STEEL || m == CABIN || m == SEAT ? 0.6 : m == RUBBER || m == RED || m == AMBER ? 0.8 : 0.;
        if (dense > 0.) PUSH(mem, out.dense, ((RTextReal){name, dense}));
        if (m == PAINT || (m == SECOND && !(look->shines && state == CLEAN))) PUSH(mem, body.mats, name);
    }
    // Rails have all in one: a second picture as large would be over what a game has for one thing.
    if (body.mats.n && strncmp(kind, "rails", 5)) PUSH(mem, out.sets, body);
    return out;
}

// ---- a recipe's vehicles given their looks
typedef struct { Text name; D3 color; double rough, metal; RSpan span; } Named;
LIST(Named, Nameds);
static Named usual(Stuff m, D3 first, D3 second) {
    static const struct { uint32_t rgb; double rough, metal; } ALL[] = {[TRIM] = {0x1b1c1e, 0.6, 0.}, [CABIN] = {0x1b1c1e, 0.6, 0.}, [METAL] = {0xc3c5c8, 0.3, 1.}, [STEEL] = {0x56575a, 0.5, 1.}, [RUBBER] = {0x1c1c1d, 0.85, 0.},
        [SEAT] = {0x2c2724, 0.7, 0.}, [WOOD] = {0x6f4526, 0.55, 0.}, [DECK] = {0xa27b4c, 0.65, 0.}, [SAIL] = {0xd8ccb0, 0.92, 0.}, [ROPE] = {0x8a744f, 0.95, 0.}, [RED] = {0x8c0a08, 0.16, 0.}, [AMBER] = {0xc8620a, 0.16, 0.},
        [PLATE] = {0xdcdcd4, 0.42, 0.}, [BRASS] = {0xb98b3a, 0.25, 1.}, [COAL] = {0x151517, 0.5, 0.}, [CLOTH] = {0x24505e, 0.9, 0.}, [STONE] = {0x77716a, 0.9, 0.}};
    if (m == PAINT) return (Named){.color = first, .rough = 0.4};
    if (m == SECOND) return (Named){.color = second, .rough = 0.5};
    if (m == GLASS || m == LAMP || m == GLOW) return (Named){.color = {{1., 1., 1.}}, .rough = 0.1};
    __auto_type a = &SPOT(ALL, m);
    return (Named){.color = c(a->rgb), .rough = a->rough, .metal = a->metal};
}
static void give(Mem *mem, Nameds *names, const RVehicleSpec *of, RSpan span, RTextureMay *texture, const VehicleMats *mats) {
    Craft *b = vehicle_built(mem, of);
    const Looks *look = LOOKS;
    for (size_t i = 0; i < sizeof LOOKS / sizeof *LOOKS; i++) if (recipe_is(of->kind, LOOKS[i].kind)) look = &LOOKS[i];
    D3 first = of->look.paint.is ? of->look.paint.v : c(look->paint), second = of->look.second.is ? of->look.second.v : c(look->second);
    EACH(PartAt, p, b->parts) {
        Named n = usual(p->of, first, second);
        const Flown *fly = flown(look->kind);
        if (fly && (p->of == CABIN || p->of == SEAT)) n.color = c(p->of == CABIN ? fly->cabin : fly->seat);
        n.name = recipe_words(vehicle_called(look->kind, of->look.state, p->of));
        n.span = span;
        bool had = false;
        for (size_t i = 0; i < names->n && !had; i++) had = recipe_alike(AT(*names, i).name, n.name);
        if (!had) PUSH(mem, *names, n);
    }
    if (!*texture && of->look.pixels > 0) *texture = PUT(mem, RTexture, vehicle_texture(mem, b, of, span, mats));
}
void vehicle_settle(Mem *mem, RRecipe *r, RStuffs *all, const VehicleMats *mats) {
    Nameds names = {0};
    bool bare = false;
    for (size_t i = 0; i < r->assets.n; i++) {
        RAssetRecipe *a = &AT(r->assets, i);
        const RVehiclePiece *k = NULL;
        size_t at = 0;
        for (; at < a->parts.n && !(k = vehicle_of(&AT(a->parts, at).shape)); at++) {}
        if (k) give(mem, &names, &k->of, AT(a->parts, at).span, &a->texture, mats);
        bare |= !a->texture;
    }
    for (size_t i = 0; i < r->figures.n; i++) {
        RFigureRecipe *f = &AT(r->figures, i);
        const RVehiclePiece *k = NULL;
        size_t at = 0;
        for (; at < f->parts.n && !(k = vehicle_of(&AT(f->parts, at).part.shape)); at++) {}
        if (k) give(mem, &names, &k->of, AT(f->parts, at).part.span, &f->texture, mats);
        bare |= !f->texture;
    }
    EACH(Named, n, names) {
        size_t had = all->n;
        vehicle_stuffs(mem, THE(RTexts, n.name), all, n.span);
        if (!bare) continue;
        if (!stuff_of(all, n.name)) PUSH(mem, *all, ((RStuff){.name = n.name, .span = n.span}));
        else if (all->n == had) continue;
        RStuff *s = &AT(*all, had);
        if (!s->color.is) { s->color = (RD3Opt){true, n.color}; s->rough = (RRealOpt){true, n.rough}; s->metal = (RRealOpt){true, n.metal}; }
    }
}
