// Horns, maws, eyes and crusts put on bodies of tubes, with no Rust round them, for the tools check.sh has.
//   test all <threads> <seed>   test bad <threads> <seed>: bodies with numbers that are none, recipes past their ends
//   test worn <threads> <seed>: what is under a garment is left out of the skin: that is said, and by its name
//   test shorn <threads> <seed>: a lock of fur before a mouth or an eye goes, one beside it stays
//   test far <threads> <seed>: a crust on bodies so far off that no number of boxes says where, or with one point there
// run: all 1 1
// run: all 3 2
// run: bad 1 3
// run: bad 2 4
// run: far 1 1
// run: worn 1 1
// run: shorn 1 1
// threads: all 4 1
#include "graft/graft.h"
#include "hide/tubes.h"

static double odd(bool bad, double which, double x) { static const double BAD[4] = {0., 1e-9, 3., .001}; return bad && which < .05 ? BAD[(int)(which * 79.)] : x; }
static bool ahead(void *of, Mem *m, const char *s, D3 *from, D3 *way, const char **why) { (void)of; (void)m; (void)s; (void)why; *from = d3(0., 0., 1.2); *way = d3(0., -1., 0.); return true; }
static V3 MIDDLE;
static bool chested(void *of, Mem *m, const char *s, D3 *from, D3 *way, const char **why) { (void)of; (void)m; (void)s; (void)why; *from = wide(MIDDLE); *way = d3(0., -1., 0.); return true; }
/// Where a coat lies over the chest there is no skin for a maw or a row of horns: the coat is named; where nothing was left out, nothing is.
static int worn(unsigned threads) {
    for (int k = 0; k < 4; k++) {
        Mem own, *m = &own;
        mem_open(m);
        Figure f = tubes(m, false, false);
        const Mesh bare = f.mesh;
        V3s at = {0};
        Tris tris = {0};
        for (size_t i = 0; i < bare.at.n; i++) PUSH(m, at, bare.at.p[i]);
        for (size_t i = 0; i + 2 < bare.corners.n; i += 3) { const uint32_t *v = bare.corners.p + i; if (AT(at, v[0]).c[2] < 0.6f) PUSH(m, tris, ((Tri){{v[0], v[1], v[2]}})); }
        f.mesh = mesh_of_tris(m, at, tris);
        f.parts = (Words){0};
        PUSH(m, f.parts, "Coat");
        if (k < 2) PUSH(m, f.hid, ((RigHid){.at = v3(0.f, -.1f, 1.2f), .by = 1}));
        RGrafts all = {0};
        RGraft g = {.at = said("spine_02:.5@0")};
        if (k % 2) { g.what.is = GRAFT_WHAT_HORN; g.what.horn = (RGraftHorn){.kind = said("horn"), .long_ = .2, .thick = .04, .many = 1}; }
        else { g.what.is = GRAFT_WHAT_MAW; g.what.maw = (RMaw){.wide = .1, .high = .05, .deep = .05, .lip = .01, .teeth = 8, .rows = 1}; }
        PUSH(m, all, g);
        const PlaceAsk places = {NULL, ahead};
        const GraftAsk ask = {&all, true, false, false, NULL, &places, threads};
        RSpan span = {0};
        const char *why = "";
        const bool made = graft_add(m, &f, &ask, &span, &why), named = strstr(why, "Coat covers the skin");
        if (made || named != (k < 2)) { printf("%s where %s: %s\n", k % 2 ? "a horn" : "a maw", k < 2 ? "a coat lies" : "there is no skin", made ? "it was made" : why); return 1; }
        mem_close(m);
    }
    puts("the coat is named");
    return 0;
}
/// A lock of solid fur lay over the mouth cut under it: one before the opening goes, whole, and one that stands beside it stays.
static int shorn(unsigned threads) {
    for (int k = 0; k < 2; k++) {
        Mem own, *m = &own;
        mem_open(m);
        Figure f = tubes(m, false, false);
        const size_t chest = 1;
        const V3 mid = v3(0.f, 0.f, 1.2f);
        V3s at = {0};
        Tris tris = {0};
        Data mat = {.kind = OF_U32}, part = {.kind = OF_U32};
        // A round body, in place of the tubes: a mouth needs the room.
        f.skin = (Hangs){0};
        for (uint32_t r = 0; r <= 24; r++) for (uint32_t c = 0; c < 32; c++) {
            const float a = (float)r / 24.f * 3.14159265f, w = (float)c / 32.f * 6.2831853f;
            PUSH(m, at, add(mid, mul(v3(sinf(a) * cosf(w), sinf(a) * sinf(w), cosf(a)), .15f)));
            PUSH(m, f.skin, rig_whole((uint16_t)chest));
            if (!r) continue;
            const uint32_t up = (r - 1) * 32, down = r * 32, next = (c + 1) % 32;
            if (r > 1) { PUSH(m, tris, ((Tri){{up + c, down + c, up + next}})); PUSH(m, mat.u32, 0); PUSH(m, part.u32, 0); }
            if (r < 24) { PUSH(m, tris, ((Tri){{up + next, down + c, down + next}})); PUSH(m, mat.u32, 0); PUSH(m, part.u32, 0); }
        }
        // Two strips of four points: over the place itself, and a good way over it.
        for (int lock = 0; lock < 2; lock++) {
            const uint32_t from = (uint32_t)at.n;
            for (int i = 0; i < 4; i++) {
                const V3 by = v3(i % 2 ? .003f : -.003f, lock ? -.05f : -.155f, (i / 2 ? .004f : -.004f) + (lock ? .145f : 0.f));
                PUSH(m, at, add(mid, by));
                PUSH(m, f.skin, rig_whole((uint16_t)chest));
            }
            PUSH(m, tris, ((Tri){{from, from + 1, from + 2}}));
            PUSH(m, tris, ((Tri){{from + 1, from + 3, from + 2}}));
            for (int i = 0; i < 2; i++) { PUSH(m, mat.u32, 1); PUSH(m, part.u32, 1); }
        }
        f.mesh = mesh_of_tris(m, at, tris);
        mesh_set(m, &f.mesh, "mat", BY_FACE, &mat);
        mesh_set(m, &f.mesh, "part", BY_FACE, &part);
        V3s n = rig_smooth_normals(m, &f.mesh);
        Data normal = {.kind = OF_V3};
        for (size_t c = 0; c < f.mesh.corners.n; c++) PUSH(m, normal.v3, AT(n, AT(f.mesh.corners, c)));
        mesh_set(m, &f.mesh, "normal", BY_CORNER, &normal);
        PUSH(m, f.parts, "Fur");
        PUSH(m, f.mats, "Fur");
        RGrafts all = {0};
        RGraft g = {.at = said("spine_02:.5@0")};
        if (k) { g.what.is = GRAFT_WHAT_EYE; g.what.eye = (RGraftEye){.size = .02, .open = .6, .flesh = said("Lid"), .ball = said("Ball")}; }
        else { g.what.is = GRAFT_WHAT_MAW; g.what.maw = (RMaw){.wide = .1, .high = .08, .lip = .004, .teeth = 6, .rows = 1, .flesh = said("Gum"), .fang = said("Fang")}; }
        PUSH(m, all, g);
        MIDDLE = mid;
        const PlaceAsk places = {NULL, chested};
        const GraftAsk ask = {&all, true, false, false, NULL, &places, threads};
        RSpan span = {0};
        const char *why = "";
        if (!graft_add(m, &f, &ask, &span, &why)) { printf("%s was not made: %s\n", k ? "an eye" : "a maw", why); return 1; }
        const Layer *is = mesh_layer(&f.mesh, "mat");
        size_t left = 0;
        for (size_t i = 0; is && i < is->data.u32.n; i++) left += AT(is->data.u32, i) == 1;
        if (left != 2) { printf("%s leaves %zu of 4 triangles of fur, not the 2 beside it\n", k ? "an eye" : "a maw", left); return 1; }
        mem_close(m);
    }
    puts("the lock before it goes, the other stays");
    return 0;
}
#define ODD(x) odd(bad, PART, x)
int main(int n, char **a) {
    if (n < 4) return 1;
    bool bad = !strcmp(a[1], "bad"), far = !strcmp(a[1], "far");
    unsigned threads = (unsigned)atoi(a[2]);
    dice = (uint32_t)atoi(a[3]);
    static const char *const AT_[8] = {"spine_02:.5@30", "thigh_l:.4@90", "upperarm_l:.5@90", "head:.6@0", "brow", "crown", "spine_01:.3@180", "calf_r:.5@10"};
    if (!strcmp(a[1], "worn")) return worn(threads);
    if (!strcmp(a[1], "shorn")) return shorn(threads);
    size_t good = 0, told = 0;
    for (int body = 0; body < (bad ? 48 : 36); body++) {
        Mem own, *m = &own;
        mem_open(m);
        Figure f = tubes(m, bad, bad);
        if (far) for (size_t i = 0; i < f.mesh.at.n; i++) if (body % 2 || !i) AT(f.mesh.at, i).c[0] = 1e10f;
        HideFace own_face = face(head_of(m, &f));
        V3s was = {0};
        SIZED(m, was, f.mesh.at.n);
        copy(was.p, f.mesh.at.p, was.n * sizeof *was.p);
        PlaceAsk places = {&was, looks};
        RGrafts all = {0};
        for (uint32_t j = 1 + die(3); j; j--) {
            throw_all();
            RGraft g = {.at = said(AT_[PICK(8)]), .both = PICK(2), .seed = PICK(99)};
            switch (far ? 3 : die(4)) {
                case 0: throw_all(); g.what.is = GRAFT_WHAT_MAW; g.what.maw = (RMaw){.wide = ODD(.03 + PART * .1), .high = ODD(.02 + PART * .06), .deep = ODD(.02 + PART * .06), .turn = PART * 360., .lip = ODD(PART * .02), .teeth = 1 + PICK(20), .rows = 1 + PICK(3), .long_ = ODD(PART * .02), .bend = PART, .uneven = PART, .missing = PART * .5, .tongue = PART, .flesh = said("Flesh"), .fang = said("Fang")}; break;
                case 1: throw_all(); g.what.is = GRAFT_WHAT_EYE; g.what.eye = (RGraftEye){.size = ODD(PICK(3) ? .02 + PART * .05 : 0.), .open = PART, .sunk = PART, .turn = PART * 360., .ball = said("Eye"), .flesh = said("Flesh")}; break;
                case 2: throw_all(); { const GraftKind *k = &graft_KINDS[PICK(GRAFT_KINDS)]; g.what.is = GRAFT_WHAT_HORN; g.what.horn = (RGraftHorn){.kind = said(k->name), .long_ = ODD(k->long_), .thick = ODD(k->thick), .bend = k->bend, .turn = PART * 360., .lean = k->lean, .to = {!PICK(3), said(AT_[PICK(8)])}, .many = 1 + PICK(4), .uneven = PART, .mat = said("Horn")}; break; }
                default: throw_all(); g.what.is = GRAFT_WHAT_CRUST; g.at = said(hide_WORDS[PICK(HIDE_WORDS)]); g.what.crust = (RCrust){.kind = said(graft_CRUSTS[PICK(GRAFT_CRUSTS)].name), .much = PART, .size = .03 + PART * .03, .thick = .003 + PART * .01, .spikes = PART, .long_ = PART * .05, .reach = .05 + PART * .1, .mat = said("Crust")};
            }
            PUSH(m, all, g);
        }
        throw_all();
        GraftAsk ask = {&all, PICK(2), false, body % 3 == 0, PICK(2) ? &own_face : NULL, &places, threads};
        RSpan span = {0};
        const char *why = "";
        if (graft_add(m, &f, &ask, &span, &why)) {
            good++;
            for (size_t i = 0; i < f.mesh.at.n; i++) { place3(AT(f.mesh.at, i)); for (int k = 0; k < HANGS; k++) num(AT(f.skin, i).c[k].by); }
            put(f.mesh.corners.p, f.mesh.corners.n * sizeof *f.mesh.corners.p);
            for (size_t i = 0; i < f.mesh.corners.n; i++) if (AT(f.mesh.corners, i) >= f.mesh.at.n) { puts("a point that is not there"); return 1; }
            if (f.skin.n != f.mesh.at.n) { puts("points that hang on nothing"); return 1; }
        } else { told++; put(why, strlen(why)); if (n > 4) puts(why); }
        RTexts mats = graft_mats(m, &all);
        for (size_t i = 0; i < mats.n; i++) put(AT(mats, i).p, AT(mats, i).n);
        RTextMats painted = {0};
        bool some = graft_painted(m, &all, &painted);
        put(&some, sizeof some);
        put(&painted.n, sizeof painted.n);
        mem_close(m);
    }
    printf("%zu made, %zu refused, %016llx\n", good, told, (unsigned long long)sum);
    return 0;
}
