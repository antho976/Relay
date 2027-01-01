// What common stuffs are in numbers: how much light they give back, whether they are metal, how rough, and how large what one sees in them is. Facts, each
// with where it was read, for who asks for one by its name; never shown unasked. Light: 0 to 100 % of what falls on it, as the eye weighs it; a colour is sRGB,
// a metal's is what it reflects straight on. "by eye": nobody's measurement, it is what looks right.
#include "skin_of/in.h"

// Who measured or gathered it. pb: physicallybased.info (CC0), which names a source for each; its roughness is by eye.
static const char *const FROM[][2] = {
    {"[pb]", "physicallybased.info"}, {"[ue]", "Unreal's page on physically based materials"}, {"[et]", "Engineering Toolbox, light reflecting factors"}, {"[dx]", "Decrolux, reflectance of building finishes"},
    {"[al]", "Wikipedia, Albedo"}, {"[ul]", "Ulay 2023, BioResources 18(3)"}, {"[ya]", "Yasar 2024, BioResources 19(3)"}, {"[ja]", "JALCA, vegetable tanned leather"}, {"[hh]", "Hamburg wood atlas"},
    {"[bs]", "Designing Buildings, brick sizes"}, {"[tn]", "Textile Notes, fabric constructions"}, {"[ad]", "Adobe, The PBR guide 2"}, {"[un]", "UNC Greensboro, elight, material properties"}, {"[tg]", "turfgrass spectra, PMC5703567"},
};
static const DyedReal REAL[] = {
    {"aluminium aluminum", 1, "92 % polished, #f5f6f6 [pb]; 55 to 75 % matte [et]. Roughness by eye: 0.05 polished, 0.3 to 0.5 brushed or cast"},
    {"iron steel", 1, "52 % bare, #c0bebb [pb]. Roughness by eye: 0.2 ground, 0.4 to 0.6 worked. Rust, scale and paint on it are no metal [ad]"},
    {"stainless", 1, "64 % polished, #d6d1cb [pb]; 50 to 65 % in use [et, un]. Roughness by eye: 0.1 polished, 0.3 brushed, more across the brushing than along it"},
    {"chrome chromium", 1, "60 to 70 % [et], #d3d8da [pb]. Roughness by eye: 0 to 0.1; what one sees is its surroundings"},
    {"nickel", 1, "65 % polished, #d9d1c6 [pb]; 50 to 60 % [et]"},
    {"copper", 1, "68 % bare, #f7cfbf [pb]; 70 to 75 % highly polished [et]. Brown and green on it are oxides, no metal [ad]"},
    {"brass", 1, "78 % bare, #f5e4ae [pb]. In use mostly darker: what dulls it is a film, metal still"},
    {"gold", 1, "80 %, #ffe496 [pb]. It does not tarnish; roughness by eye 0.1 to 0.3"},
    {"silver", 1, "98 % clean, #fefdfc [pb]; 90 to 92 % as polished [et]. Tarnish is brown to black, no metal"},
    {"titanium", 1, "41 %, #b1aaa2 [pb]: the darkest of the common metals"},
    {"lead", 1, "64 % freshly cut, #cfd1d9 [pb]; grey oxide within days, which is no metal"},
    {"zinc galvanised galvanized", 1, "84 % clean, #e8edef [pb]; weathered it is a grey film, no metal"},
    {"rust rusty corten", 0, "no metal [ad]; roughness by eye 0.8 to 1. No measured colour found that says what light it was measured in: by eye #6b3f2a to #a35a30, fresh more orange"},
    {"concrete cement", 0, "51 to 55 % new, #bdbdbd [ue, al]; 40 % smooth grey, 20 to 30 % rough [dx, et]. Roughness by eye 0.6 trowelled, 0.9 rough"},
    {"brick bricks brickwork", 0, "10 to 15 % red [et], #8c5746 [pb]; 30 % common, 15 % dark [dx]. Roughness 0.9 [pb]. 215 x 102.5 x 65 mm with 10 mm joints in Britain: a course each 75 mm; 194 x 92 x 57 mm in America [bs]"},
    {"granite", 0, "20 to 25 % [et]. Roughness by eye 0.1 polished, 0.7 split. Grains by eye 1 to 5 mm, each of one colour with a sharp edge"},
    {"marble", 0, "30 to 70 % polished [et]; pure white 80 %, #ebe6e1 [pb]. Light goes some mm into it. Roughness by eye 0.05 to 0.2 polished, 0.5 worn"},
    {"limestone", 0, "35 to 65 % [un]. Roughness by eye 0.7 to 0.9"},
    {"sandstone", 0, "20 to 40 % [et]. Roughness by eye 0.9; grains below 2 mm, in layers"},
    {"sand", 0, "38 to 42 % dry, 22 to 28 % wet [et], #b1a784 dry [pb]. Roughness 0.9 [pb], wet by eye 0.3. Grains below 2 mm"},
    {"soil earth mud dirt", 0, "22 to 34 % dry, 7 to 14 % dark and wet [et]; 13 to 17 % on the whole [ue, al]. Roughness by eye 0.9 to 1 dry, 0.2 to 0.4 where water stands"},
    {"asphalt tarmac", 0, "2 to 4 % fresh, 8 to 12 % worn [ue, al]: it gets lighter with age. Roughness by eye 0.8 to 0.95, driven tracks smoother. Its stones by eye 10 to 14 mm and below"},
    {"grass lawn turf", 0, "in visible light 5 to 6 % in green at most, next to nothing in blue and red [tg], by eye #3a4a1e. The 21 to 25 % of tables [ue, al] count the sun's infrared, which nobody sees: too light for a colour. Roughness by eye 0.6 to 0.8"},
    {"snow", 0, "80 to 85 % fresh, #ededed [ue, et], 45 % old [et]: the lightest thing there is out of doors. Roughness 0.5 [pb] to 0.9"},
    {"ice", 0, "clear, ior 1.31 [pb]; 32 to 38 % on a lake [et], 50 to 70 % on the sea with its bubbles [al]. Roughness by eye 0.02 wet, 0.3 frosted"},
    {"water", 0, "clear, ior 1.33, 2 % straight on, all of it at a flat angle [pb]; 7 to 9 % over a day outside [et]. Roughness 0; waves are its shape"},
    {"glass window", 0, "clear, ior 1.52, 4 % at each face straight on [pb]. Roughness 0; its thickness shows only green at the edge"},
    {"oak", 0, "31 % planed, #bb8f6c [ul]; 25 to 35 % light and polished [et]. Roughness by eye 0.3 oiled, 0.6 to 0.8 raw. Pores 0.13 to 0.42 mm wide, dense in rows along the rings; 5 to 12 rays a mm across [hh]"},
    {"pine spruce fir softwood", 0, "56 % planed, #e9be95; after nine months outdoors much darker and more orange [ul]. No pores: dark thin rings between broad light ones. Roughness by eye 0.6 to 0.8 raw"},
    {"walnut", 0, "10 %, #725138 [ya]. Roughness by eye 0.3 oiled, 0.6 raw"},
    {"beech", 0, "36 %, #c69979 [ul]. Even, with short dark flecks of a few mm. Roughness by eye 0.4 to 0.6"},
    {"mahogany sapele", 0, "9 %, #794b33, sapele [ul]; it gets lighter outdoors [ul]. Roughness by eye 0.15 lacquered, 0.5 raw"},
    {"leather hide", 0, "40 to 55 % tanned and new, #c2a480 to #d5c0a8; 16 to 20 % after a day of strong light, #9d612d to #a66e4d [ja]. Roughness by eye 0.3 worn or waxed, 0.5 to 0.7 new. Folds where it bends, not all over"},
    {"cotton poplin linen shirt", 0, "white below paper's 80 %; dyed it is what the dye is. Threads: 36 by 32 to 52 by 28 a cm in poplin, 24 by 24 in sheeting [tn]: from 0.2 to 0.4 mm each, gone from 2 m off. Roughness by eye 0.8 to 1"},
    {"denim jeans", 0, "28 threads a cm along, white 17 across, one over and three under: slanted lines about 1.2 mm apart [tn]. Faded where it rubs, dark in the seams. Roughness by eye 0.8 to 1. No measured colour found; by eye #20283c new"},
    {"rubber tyre tire", 0, "2.3 %, #2a2a2a, a tyre [pb]. Roughness 0.7 [pb], by eye 0.4 new to 0.9 dusty"},
    {"charcoal coal soot", 0, "2 to 4 %, #272727 [pb, ue, al]: about the darkest a colour should be. Roughness 0.9 [pb], coal's broken faces by eye 0.2"},
    {"paper card", 0, "70 to 80 % white [et], #e6ebf2 with its brightener [pb]. Roughness 0.8 [pb]"},
    {"porcelain ceramic china", 0, "74 % glazed white, #e0e0dd [pb]; enamel 65 to 75 % [et]. Roughness 0 to 0.1 glazed [pb], by eye 0.6 raw"},
    {"plaster stucco gypsum", 0, "90 % pure white [un], painted white 75 to 85 %, light 40 to 45 %, dark 15 to 25 % [et]. Roughness by eye 0.8 to 0.95"},
    {"bone ivory", 0, "78 %, #e6e6d5 [pb]. Roughness 0.9 dry [pb], by eye 0.3 polished"},
    {"skin", 0, "68 % the lightest, 47 % middle, 6 % the darkest: #edd1c4, #cfb09e, #553f27; ior 1.4 [pb]. Roughness by eye 0.3 where oily (nose, forehead), 0.5 to 0.6 elsewhere"},
};
enum { REALS = sizeof REAL / sizeof *REAL };

static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static char small(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
/// Whether `w` is one of the words of `l`.
static bool among(const char *l, const char *w, size_t n) {
    for (const char *p = l; *p;) {
        size_t k = strcspn(p, " ");
        if (k == n) { size_t i = 0; while (i < n && small(w[i]) == p[i]) i++; if (i == n) return true; }
        p += k;
        while (*p == ' ') p++;
    }
    return false;
}
/// The next word of a name, a new one at each capital behind a small letter: "WoodOak_02" is wood and oak.
static size_t next_word(const char **p) {
    while (**p && !letter(**p)) ++*p;
    size_t n = 0;
    while (letter((*p)[n]) && !(n && small((*p)[n]) != (*p)[n] && small((*p)[n - 1]) == (*p)[n - 1])) n++;
    return n;
}
const DyedReal *dyed_named(const char *name) {
    // What makes of a stuff's name another stuff, or says that it is only painted so.
    static const char NOT[] = "plastic paint painted fake cloth fabric velvet leaf leaves foil coat coated coating lacquer enamel dirty dust frame wool brush wood wooden metal light lamp shader";
    const DyedReal *is = NULL;
    for (const char *p = name; *p;) {
        const size_t n = next_word(&p);
        if (!n) break;
        if (among(NOT, p, n)) return NULL;
        for (size_t i = 0; i < REALS; i++) if (among(REAL[i].names, p, n)) { if (is && is != &REAL[i]) return NULL; is = &REAL[i]; }
        p += n;
    }
    return is;
}
bool dyed_as_bare(const DyedReal *of, V3 light) {
    const char *p = strchr(of->says, '#');
    unsigned hex = 0;
    if (!of->metal || !p || sscanf(p, "#%6x", &hex) != 1) return false;
    Linear line;
    material_linear(&line);
    const V3 own = v3(line.t[hex >> 16 & 255], line.t[hex >> 8 & 255], line.t[hex & 255]);
    const float a = own.c[0] + own.c[1] + own.c[2], b = light.c[0] + light.c[1] + light.c[2];
    float off = 0.f, grey = 0.f;
    if (!(b > .5f * a) || b > 1.15f * a) return false;
    for (int k = 0; k < 3; k++) { off += fabsf(own.c[k] / a - light.c[k] / b); grey += fabsf(own.c[k] / a - 1.f / 3.f); }
    return off < (grey > .15f ? .3f : .08f);
}
bool dyed_all_real(Text said) {
    size_t words = 0, found = 0;
    for (size_t i = 0, n; i < said.n; i += n ? n : 1) {
        for (n = 0; i + n < said.n && letter(said.p[i + n]);) n++;
        if (!n) continue;
        bool is = false;
        for (size_t k = 0; k < REALS && !is; k++) is = among(REAL[k].names, said.p + i, n);
        words++;
        found += is;
    }
    return found > 1 && found * 2 > words;
}
const char *dyed_real(Mem *m, Text said) {
    const char *o = "", *missing = "", *names = "";
    bool shown[REALS] = {false};
    size_t found = 0;
    for (size_t i = 0; i < said.n;) {
        size_t n = 0;
        while (i + n < said.n && letter(said.p[i + n])) n++;
        if (!n) { i++; continue; }
        bool is = false;
        for (size_t k = 0; k < REALS; k++) {
            if (!among(REAL[k].names, said.p + i, n)) continue;
            is = true;
            if (shown[k]) continue;
            shown[k] = true;
            found++;
            o = SAY("%s%.*s: %s%s\n", o, (int)strcspn(REAL[k].names, " "), REAL[k].names, REAL[k].metal ? "metal 1; " : "metal 0; ", REAL[k].says);
        }
        if (!is) missing = SAY("%s%s%.*s", missing, *missing ? ", " : "", (int)(n < 40 ? n : 40), said.p + i);
        i += n;
    }
    if (!found) {
        if (*missing) return NULL;
        for (size_t k = 0; k < REALS; k++) names = SAY("%s%s%.*s", names, k ? ", " : "", (int)strcspn(REAL[k].names, " "), REAL[k].names);
        return SAY("What a stuff is in numbers, by its name: art_spec(\"oak brass\"). There are %s.", names);
    }
    const char *from = "";
    for (size_t k = 0; k < sizeof FROM / sizeof *FROM; k++) {
        const size_t n = strlen(FROM[k][0]) - 2;
        // Written alone or in a list: [et], [ue, al].
        bool is = false;
        for (const char *p = strchr(o, '['); p && !is; p = strchr(p + 1, '[')) for (const char *q = p + 1; *q && *q != ']'; q++) if (!strncmp(q, FROM[k][0] + 1, n) && (q[-1] == '[' || q[-1] == ' ') && (q[n] == ',' || q[n] == ']')) is = true;
        if (is) from = SAY("%s%s%.*s %s", from, *from ? "; " : "", (int)n, FROM[k][0] + 1, FROM[k][1]);
    }
    return SAY("%s%s%sRead in: %s.", o, missing, *missing ? ": not among them.\n" : "", from);
}
