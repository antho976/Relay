// A mesh from anywhere broken and dented as each stuff is (c/crack), and its skin made for what lies on it (physics/skin.c).
// Ten bytes that say how; then a line turned round an axis, two bytes a point, up to a pair of zeros; then what is done to the mesh: four bytes
// each, a corner that is put elsewhere, a face that goes or is there twice.
#include "fuzz/fuzz.h"
#include "crack/crack.h"
#include "physics/skin.h"

static double odd(uint8_t b, double well) { static const double IS[8] = {0., -1., 1e-9, 1e9, NAN, INFINITY, -INFINITY, 1e30}; return b < 8 ? IS[b] : b * well / 128.; }
static Mesh thing(Mem *m, const uint8_t *p, size_t n, size_t *read, uint32_t sides) {
    V3s at = {0}; Tris t = {0}; size_t i = 0; uint32_t rows = 0;
    for (; i + 1 < n && rows < 24 && (p[i] || p[i + 1]); i += 2, rows++)
        for (uint32_t k = 0; k < sides; k++) { const double a = (double)k / sides * 6.28318530717958648; PUSH(m, at, v3((float)(cos(a) * p[i] / 256.), (float)(sin(a) * p[i] / 256.), (float)p[i + 1] / 256.f)); }
    *read = i + 2;
    for (uint32_t r = 0; r + 1 < rows; r++) for (uint32_t k = 0; k < sides; k++) { const uint32_t j = (k + 1) % sides, a = r * sides + k, b = r * sides + j; PUSH(m, t, ((Tri){{a, b, b + sides}})); PUSH(m, t, ((Tri){{a, b + sides, a + sides}})); }
    if (rows) for (uint32_t k = 1; k + 1 < sides; k++) { const uint32_t o = (rows - 1) * sides; PUSH(m, t, ((Tri){{0, k + 1, k}})); PUSH(m, t, ((Tri){{o, o + k, o + k + 1}})); }
    for (i += 2; i + 3 < n && at.n && t.n; i += 4) {
        const size_t v = (size_t)p[i + 1] * 7 % at.n, f = (size_t)p[i + 1] * 5 % t.n;
        switch (p[i] % 6) {
            case 0: at.p[v] = at.p[(size_t)p[i + 2] * 7 % at.n]; break;
            case 1: at.p[v].c[p[i + 2] % 3] = (float)odd(p[i + 3], 1.); break;
            case 2: t.p[f] = t.p[--t.n]; break;
            case 3: { const Tri x = t.p[f]; PUSH(m, t, x); break; }
            case 4: { const Tri x = t.p[f]; t.p[f] = (Tri){{x.v[0], x.v[2], x.v[1]}}; break; }
            default: at.p[v].c[p[i + 2] % 3] += (float)(p[i + 3] - 128) / 4096.f;
        }
    }
    Mesh o = mesh_of_tris(m, at, t); Data mat = {.kind = OF_U32};
    for (size_t f = 0; f < t.n; f++) PUSH(m, mat.u32, f % 3 ? 0 : 1);
    if (p[0] & 1) mesh_set(m, &o, "mat", BY_FACE, &mat);
    return o;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 16) return 0;
    Mem own, *m = &own; mem_open(m);
    size_t read = 0;
    const Mesh it = thing(m, p + 10, n - 10, &read, 3 + p[1] % 9), *parts[2] = {&it, &it};
    const D3 hit = d3(odd(p[2], .5), odd(p[3], .2), odd(p[4], .5));
    const CrackStuff of = (CrackStuff)(p[5] % CRACK_STUFFS); Why why;
    if (p[0] & 2) {
        const Crack how = {.of = of, .n = p[6] % 9, .seed = p[7], .along = d3(odd(p[8], 1.), 1., 1.), .hit = p[0] & 4 ? &hit : NULL, .size = p[9] < 128 ? 0. : odd((uint8_t)(p[9] - 128), .2)};
        Meshes out = {0}; V3s mid = {0};
        why = crack_pieces(m, parts, 1 + (p[0] >> 3 & 1), &how, 2, 1, &out, &mid);
        if (why) { if (!*why) give_up("refused without a reason"); }
        else {
            if (out.n != mid.n) give_up("pieces with no place");
            for (size_t i = 0; i < out.n; i++) { if (mesh_wrong(&out.p[i])) give_up("a piece that is none"); LOOK(out.p[i].at); LOOK(out.p[i].corners); }
        }
    }
    if (p[0] & 16) {
        Dented how = {.of = (int)of, .seed = p[7], .way = d3(odd(p[8], 1.), 0., 0.), .r = p[9] < 128 ? 0. : odd((uint8_t)(p[9] - 128), .2), .deep = p[6] < 128 ? 0. : odd((uint8_t)(p[6] - 128), .1)};
        Mesh out = {0};
        PUSH(m, how.at, hit); if (p[0] & 32) PUSH(m, how.at, d3(.1, .1, .3));
        why = crack_dent(m, &it, &how, 1, &out);
        if (why ? !*why : mesh_wrong(&out) != NULL) give_up("a dented thing that is none");
        LOOK(out.at);
    }
    if (p[0] & 64) {
        PhTris soup = {0}; PhSkin skin;
        for (size_t f = 0; f < faces_of(&it); f++) { const uint32_t *c = &AT(it.corners, f * 3 + 2) - 2; PhTri t; for (int k = 0; k < 3; k++) t.p[k] = wide(AT(it.at, c[k])); PUSH(m, soup, t); }
        if (husk_new(m, soup, p[0] & 128 ? SKIN_GROUND : SKIN_THING, odd(p[9], .01), 1, &skin)) {
            double d, gap; D3 way; const D33 as = {{{{1., 0., 0.}}, {{0., 0., -1.}}, {{0., 1., 0.}}}}; SkinRoom room = {0}; PhMeeting met[SKIN_WAYS];
            if (husk_near(&skin, hit, .05, &d, &way) && d != d) give_up("no number of a distance");
            if (husk_meet(m, &room, &skin, &skin, &as, d3(.1, 0., odd(p[8], .3)), .01, met) > SKIN_WAYS) give_up("more ways than there is room for");
            if (!(husk_deep(&skin, &skin, &as, d3(.1, 0., .2), .05, &gap) >= 0.)) give_up("no number of a depth");
        }
    }
    mem_close(m);
    return 0;
}
