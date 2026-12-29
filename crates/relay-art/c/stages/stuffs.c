// The stuffs that only a change shows: what is inside of what broke, char and embers, leaves that fell. Each a tile a metre wide.
#include "mats/ready.h"
#include "stages/said.h"

static RLayers wood(Mem *m, const MatsLook *l, D3 c, double rough) {
    RField fibres = LONG(0.006, d3(22., 1., 1.), 0.72, 0.25, 701), bands = LONG(0.045, d3(9., 1., 1.), 0.5, 0.4, 702), torn = LONG(0.0022, d3(30., 1., 1.), 0.7, 0.1, 703);
    RLayers v = {0};
    ADD(v, .color = RAMP(SUM({fibres, 0.75}, {bands, 0.6}, {torn, 0.4}), shade(c, 0.42, 0.), shade(c, 0.82, 0.), c, shade(c, 1.22, 0.1)), .rough = MAYBE(NUM(rough)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(fibres, 3.2e-3), BY(torn, 1.4e-3))));
    return v;
}
static RLayers rubble(Mem *m, const MatsLook *l, D3 c, D3 bits, double share_) {
    RField lumps = CLOUD(0.10, 0.72, 0.4, 711), fine = CLOUD(0.012, 0.74, 0.1, 712), stones = GRIT(0.018, share_, 713);
    RLayers v = {0};
    ADD(v, .color = RAMP(SUM({lumps, 0.6}, {fine, 0.7}), shade(c, 0.55, 0.), shade(c, 0.9, 0.), shade(c, 1.2, 0.1)), .rough = MAYBE(NUM(0.94)), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(lumps, 9e-3), BY(fine, 3e-3))));
    ADD(v, .color = RAMP(CLOUD(0.03, 0.6, 0., 714), shade(bits, 0.7, 0.), bits, shade(bits, 1.3, 0.1)), .rough = MAYBE(NUM(0.85)), .height = MAYBE(BY(stones, 3e-3)), .mask = MAYBE(STEPS(stones, 0.56, 0.68)));
    return v;
}
void stages_plain(Mem *m, D3 c, bool grained, double scale, uint32_t seed, RLayers *out) {
    MatsLook look = mats_usual();
    const MatsLook *l = &look;
    look.seed = seed;
    look.scale = scale;
    if (grained) { *out = wood(m, l, c, 0.8); for (size_t i = 0; i < out->n; i++) out->p[i].height = MAYBE(BY(LONG(0.006, d3(22., 1., 1.), 0.72, 0.25, 701), 8e-4)); return; }
    RField soft = CLOUD(0.30, 0.6, 0.3, 741), fine = CLOUD(0.02, 0.72, 0.1, 742);
    RLayers v = {0};
    ADD(v, .color = RAMP(SUM({soft, 0.55}, {fine, 0.45}), shade(c, 0.72, 0.05), c, shade(c, 1.16, 0.05)), .rough = MAYBE(NUM(0.88)), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(fine, 1.2e-3)));
    *out = v;
}
void stages_years(Mem *m, double old, double moss, double scale, uint32_t seed, RLayers *out) {
    MatsLook look = mats_usual();
    const MatsLook *l = &look;
    look.seed = seed;
    look.scale = scale;
    // Rain and soot darken it in clouds, sun pales it, and what is damp grows green.
    PUSH(m, *out, STAIN(made_hex("#8f8674"), BY(STEPS(SUM({CLOUD(0.55, 0.6, 0.5, 751), 0.8}, {CLOUD(0.05, 0.7, 0.2, 752), 0.35}), 0.40, 0.78), 0.9 * old)));
    PUSH(m, *out, coat(m, made_hex("#3a352b"), 0.95, 0., BY(STEPS(SUM({CLOUD(0.16, 0.7, 0.5, 753), 0.8}, {CLOUD(0.012, 0.74, 0., 754), 0.4}), 0.60, 0.84), 0.75 * old)));
    PUSH(m, *out, coat(m, made_hex("#b9b3a4"), 0.95, 0., BY(STEPS(CLOUD(0.07, 0.72, 0.3, 755), 0.66, 0.86), 0.40 * old)));
    if (moss > 0.) PUSH(m, *out, BUT(coat(m, made_hex("#4a5524"), 0.98, 0., STEPS(SUM({CLOUD(0.42, 0.62, 0.5, 756), 0.9}, {CLOUD(0.022, 0.74, 0.1, 757), 0.45}), 0.80 - 0.26 * moss, 0.90 - 0.26 * moss)), x_.height = MAYBE(BY(CLOUD(0.012, 0.7, 0., 758), 3e-3));));
}
void stages_soot(Mem *m, double much, double scale, uint32_t seed, RLayers *out) {
    MatsLook look = mats_usual();
    const MatsLook *l = &look;
    look.seed = seed;
    look.scale = scale;
    // Brown where it was only hot, black where it burnt, and in the black the squares that char cracks into and a little ash.
    RField soot = SUM({CLOUD(0.50, 0.58, 0.5, 761), 0.9}, {CLOUD(0.05, 0.7, 0.2, 762), 0.35});
    const double at = 0.86 - 0.62 * much;
    PUSH(m, *out, STAIN(made_hex("#5a4632"), BY(STEPS(soot, at - 0.20, at), 0.85)));
    PUSH(m, *out, BUT(coat(m, made_hex("#14110f"), 0.93, 0., BY(STEPS(soot, at - 0.05, at + 0.07), 0.97)), x_.height = MAYBE(BY(made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.03, 763), p_.warp = 0.4;)), 2.5e-3));));
    PUSH(m, *out, coat(m, made_hex("#6f6a64"), 0.98, 0., BY(TIMES(STEPS(CLOUD(0.03, 0.72, 0.3, 764), 0.68, 0.84), STEPS(soot, at + 0.02, at + 0.14)), 0.35)));
}
void stages_embers(Mem *m, double scale, bool lit, uint32_t seed, RLayers *out) {
    MatsLook look = mats_usual();
    const MatsLook *l = &look;
    look.seed = seed;
    look.scale = scale;
    // Where it still burns: patches, brightest along the cracks of the char.
    RField on = STEPS(CLOUD(0.30, 0.55, 0.4, 731), lit ? 0.50 : 0.62, lit ? 0.66 : 0.78), net = made_noise(PATTERN(OF(PATTERN_KIND_CRACKS, 0.055, 732), p_.warp = 0.5; p_.octaves = 4;)), gap = STEPS(net, 0.10, 0.);
    RField heat = TIMES(on, MOST(gap, BY(STEPS(CLOUD(0.05, 0.6, 0.3, 733), 0.62, 0.8), lit ? 0.5 : 0.2)));
    PUSH(m, *out, LAYER(.color = lit ? ONE(d3(0.10, 0.02, 0.008)) : RAMP(heat, d3(0.10, 0.010, 0.004), d3(0.55, 0.045, 0.005), d3(1., 0.22, 0.02), d3(1., 0.60, 0.15)), .glow = RAMP(heat, d3(0.02, 0.0008, 0.), d3(0.30, 0.018, 0.001), d3(0.85, 0.13, 0.01), d3(1., 0.42, 0.08)), .rough = MAYBE(NUM(0.9)), .mask = MAYBE(STEPS(heat, 0.04, 0.30))));
}
bool stages_layers(Mem *m, const char *name, uint32_t seed, RLayers *out) {
    MatsLook look = mats_usual();
    const MatsLook *l = &look;
    look.seed = seed;
    if (!strcmp(name, "Broken_Wood")) *out = wood(m, l, made_hex("#c9a878"), 0.9);
    else if (!strcmp(name, "Broken_Stone")) *out = rubble(m, l, made_hex("#a39c91"), made_hex("#7d766c"), 0.35);
    else if (!strcmp(name, "Broken_Brick")) *out = rubble(m, l, made_hex("#9c5a42"), made_hex("#b7a998"), 0.16);
    else if (!strcmp(name, "Charred")) { *out = wood(m, l, made_hex("#2a2320"), 0.95); mats_burnt(m, seed, out); }
    else if (!strcmp(name, "Snow")) {
        RField soft = CLOUD(0.35, 0.5, 0.3, 721), fine = CLOUD(0.006, 0.7, 0., 722);
        RLayers v = {0};
        ADD(v, .color = RAMP(SUM({soft, 0.7}, {fine, 0.3}), made_hex("#dfe7ef"), made_hex("#eef3f7"), made_hex("#fbfcfd")), .rough = MAYBE(PLUS(BY(fine, 0.12), NUM(0.60))), .metal = MAYBE(NUM(0.)), .height = MAYBE(PLUS(BY(soft, 6e-3), BY(fine, 1.2e-3))));
        *out = v;
    } else if (!strcmp(name, "Moss")) { look.color = (RD3Opt){true, made_hex("#4d5a24")}; return mats_made(m, T("moss"), l, out); }
    else if (!strcmp(name, "Fallen_Leaves")) return mats_made(m, T("litter"), l, out);
    else return false;
    return true;
}
