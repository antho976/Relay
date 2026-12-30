// What lies over a body, by itself for the checkers, on bodies of dressed.h:
//   test bodies <n>   n bodies with garments, a plate and hair, sound and spoilt        test shared   the same from many threads at once
//   test into          a hollow ball the size of a head with a slot, with a few faces turned round, with a slit, and with a wall come through: what is told, how large, what stops
//   test upright       many closed bars of a large thing, whose upright edges fall on the pixels' middles: no back is seen of any
//   test hid           a hole under a coat: whose hide= made it
//   test drawn         what is drawn out: clothes cut from the skin have soft=, the skin itself has not
//   test crumbs <n>    n crumbs by themselves, some with a neighbour that touches: those alone are told of, and soon
//   test web           a wing's skin whose two sides changed places has no hole, a plate has
//   test lips          two lips that lay edge on edge part, each with its lining: no seam is open; with none behind them one is
// run: bodies 12
// run: web
// run: lips
// run: into
// run: hid
// run: fin
// run: drawn
// run: upright
// run: crumbs 12000
// threads: shared
#include "over/dressed.h"
#include "over/over.h"

static void mesh_sum(Trial *t, const Mesh *m) { for (size_t v = 0; v < m->at.n; v++) for (int k = 0; k < 3; k++) num(t, m->at.p[v].c[k]); put(t, m->corners.p, m->corners.n * 4); }
static uint64_t body(uint32_t seed, size_t *found, unsigned threads) {
    Mem m;
    mem_open(&m);
    Trial own = {.s = mixed(seed, 7), .bad = seed % 3 == 2, .m = &m, .sum = 14695981039346656037u}, *t = &own;
    Figure f = trial_dressed(t);
    turn(t);
    Clip c = trial_moved(t, &f, 1 + any(t, 12));
    PUSH(&m, f.clips, c);
    const char *why = "";
    Pose g = rig_stands(&m, &f);
    const size_t points = f.mesh.at.n;

    // A panel drawn on it, and a cord.
    turn(t);
    RReal6Bools line = {0};
    const V3 mid = g.p[any(t, (uint32_t)g.n)].t;
    for (int k = 0; k < 5; k++) {
        const double a = k * TAUd / 5.;
        RReal6Bool b = {.b = any(t, 2)};
        const double n[6] = {(double)mid.c[0] + .04 * cos(a), (double)mid.c[1] - .03, (double)mid.c[2] + .05 * sin(a), 0., odd(t, -1.), 0.};
        memcpy(&b.a, n, sizeof n);
        PUSH(&m, line, b);
    }
    RPanelRecipe p = {.name = said("Band"), .mat = said("White"), .out = odd(t, .002), .thick = odd(t, .003), .rim = odd(t, .004), .stiff = odd(t, .5), .fine = odd(t, .01), .inset = 0.};
    PUSH(&m, p.outline, line);
    if (any(t, 2)) p.along = (RRealOpt){true, .006};
    const Mesh *worn[1] = {&f.mesh};
    Mesh made;
    // (Calls keep a recipe's step from being so small that a panel is of millions of faces.)
    if (!(p.fine >= .004)) p.fine = .004;
    if (over_panel(&m, &p, &f.mesh, worn, any(t, 2), 1, 2, threads, &made, &why)) { mesh_sum(t, &made); ++*found; } else words(t, why);

    // What covers what, and the rings of its hems.
    turn(t);
    if (points) {
        OverFaced on = over_faced(&m, &f.mesh);
        Tri3s outer = {0};
        for (size_t i = f.mesh.corners.n / 6; i < f.mesh.corners.n / 3; i++) { Tri3 q; for (int k = 0; k < 3; k++) q.p[k] = AT(f.mesh.at, on.tris.p[i].v[k]); PUSH(&m, outer, q); }
        Bvh cloth = bvh_new(&m, outer, threads);
        V3s edges = {0};
        for (size_t v = 0; v < points; v += 17) PUSH(&m, edges, f.mesh.at.p[v]);
        Flags of = {0};
        Floats side = {0}, came = {0};
        for (size_t i = 0; i < f.mesh.corners.n / 3; i++) { PUSH(&m, of, i % 3 > 0); PUSH(&m, side, (float)(i % 3) - 1.f); PUSH(&m, came, .001f); }
        Ids a = over_out(&m, &f.mesh, &cloth, edges, of, threads), b = over_under(&m, &on, &cloth, edges, came, side, threads);
        put(t, a.p, a.n * 4);
        put(t, b.p, b.n * 4);
        OverStraps straps = {0};
        PUSH(&m, straps, over_strap(&m, 1, 0, outer, edges, threads));
        Ats before = {0};
        for (size_t v = 0; v < points; v++) PUSH(&m, before, v % 5 ? 0 : NO_BONE);
        Flags hid = over_strapped(&m, f.mesh.at, before, f.skin, &f, 1.f, straps, threads);
        put(t, hid.p, hid.n);
        for (size_t v = 0; v < points; v += 31) { const uint32_t w = over_free(&cloth, f.mesh.at.p[v], v3(0.f, -1.f, 0.f), 1.f); put(t, &w, 4); }
        Mesh rings;
        if (over_rings(&m, &f.mesh, .004f, &rings)) { over_lit(&m, &rings); mesh_sum(t, &rings); ++*found; }
    }
    // What is seen of it, what comes through, what is broken.
    LookWorn w;
    if (seem_worn(&m, &f, &w, threads)) for (size_t s = 0; s < LOOK_SIDES; s += 3) {
        const LookSide side = seem_side(s);
        LookSight l = seem_from(&m, &w, f.mesh.at, &side, s % 2);
        for (size_t i = 0; i < l.through.n; i++) { num(t, l.through.p[i].deep); num(t, l.through.p[i].area); }
        *found += l.shown.n > 0;
    }
    Pokes pokes = poke_all(&m, &f, &c, threads);
    for (size_t i = 0; i < pokes.n; i++) { words(t, pokes.p[i].garment); num(t, pokes.p[i].mm); num(t, pokes.p[i].cm2); }
    Ids deep = poke_buried(&m, &f, f.clips.p, f.clips.n, threads);
    put(t, deep.p, deep.n * 4);
    PendOfs hung = {0};
    if (f.joints.n > 3) { PendOf o = {.joint = f.joints.n - 1, .base = 1, .along = v3(0.f, 0.f, -1.f)}; for (int k = 0; k < 4; k++) PUSH(&m, o.inner, add(g.p[1].t, v3(.1f, .02f * (float)k, -.1f))); PUSH(&m, hung, o); }
    PendSwung swung = pend_swung(&m, &f, hung, threads);
    pend_onto(&swung, f.clips);
    for (size_t i = 0; i < c.frames.n; i++) for (size_t j = 0; j < c.frames.p[i].n; j++) for (int k = 0; k < 4; k++) num(t, c.frames.p[i].p[j].r.c[k]);
    RigFindingsList moving = {0};
    RigFindings all = broken_all(&m, &f, &moving, threads);
    for (size_t i = 0; i < moving.n; i++) broken_with(&m, &all, moving.p[i]);
    broken_sort(&m, &all);
    for (size_t i = 0; i < all.n; i++) { words(t, all.p[i].check); words(t, all.p[i].message); words(t, all.p[i].fix); }
    *found += all.n;
    Words posed = broken_posed(&m, &f, &c, .1f, threads);
    for (size_t i = 0; i < posed.n; i++) words(t, posed.p[i]);
    uint64_t sum = own.sum;
    mem_close(&m);
    return sum;
}
typedef struct { uint64_t sum[6]; size_t found[6]; } Shared;
static void some(void *of, size_t from, size_t to) { Shared *s = of; for (size_t i = from; i < to; i++) s->sum[i] = body((uint32_t)i, &s->found[i], 1); }
/// A ball .28 m across. `slot`: faces left out at its front, so wide and high; `turned`: these lie the other way round instead.
/// `cloth`: it is a garment of one thickness, 1, and of a material that is drawn on both its sides, 2; 3: any thing drawn on both its sides.
static bool into(const char *name, float wide, float high, bool turned, bool walled, const char *want, bool stops, int cloth) {
    enum { N = 96, M = 64 };
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    for (int j = 0; j <= M; j++) for (int i = 0; i < (j % M ? N : 1); i++) {
        const float a = (float)i * 6.2831853f / (float)N, b = (float)j * 3.1415927f / (float)M;
        PUSH(&m, at, v3(.14f * sinf(b) * cosf(a), .14f * sinf(b) * sinf(a), .14f * cosf(b)));
    }
    for (uint32_t j = 0; j < M; j++) for (uint32_t i = 0; i < N; i++) {
        const uint32_t k = (i + 1) % N, up = j ? 1 + (j - 1) * N : 0, low = 1 + j * N;
        const Tri two[2] = {{{j ? up + i : 0, j < M - 1 ? low + i : low, j < M - 1 ? low + k : low}}, {{up + i, j < M - 1 ? low + k : low, up + k}}};
        for (int q = 0; q < 2; q++) {
            if (q ? !j : j == M - 1) continue;
            if (walled && j == M - 1) continue;
            Tri t = two[q];
            const V3 mid = mul(add(add(AT(at, t.v[0]), AT(at, t.v[1])), AT(at, t.v[2])), 1.f / 3.f);
            const bool in = mid.c[1] < -.05f && fabsf(mid.c[0]) < wide / 2.f && fabsf(mid.c[2]) < high / 2.f;
            if (in && !turned && !walled) continue;
            if (in && turned) { const uint32_t x = t.v[1]; t.v[1] = t.v[2]; t.v[2] = x; }
            PUSH(&m, tris, t);
        }
    }
    // A wall inside, all closed, that comes through the outer one in front, and through a smaller place behind.
    // They meet round a small opening below, so all is one piece.
    const size_t own = at.n, faces = tris.n;
    for (size_t i = 0; walled && i < own; i++) {
        const V3 p = at.p[i];
        const float w = p.c[1] < -.05f ? wide : p.c[1] > .05f ? wide / 2.f : 0.f;
        PUSH(&m, at, mul(p, fabsf(p.c[0]) < w / 2.f && fabsf(p.c[2]) < high / 2.f ? 1.04f : .93f));
    }
    for (size_t i = 0; walled && i < faces; i++) { const Tri q = tris.p[i]; const uint32_t o = (uint32_t)own; PUSH(&m, tris, (Tri){{q.v[0] + o, q.v[2] + o, q.v[1] + o}}); }
    for (uint32_t i = 0; walled && i < N; i++) {
        const uint32_t p = 1 + (M - 2) * N + i, q = 1 + (M - 2) * N + (i + 1) % N, o = (uint32_t)own;
        PUSH(&m, tris, (Tri){{p, p + o, q + o}});
        PUSH(&m, tris, (Tri){{p, q + o, q}});
    }
    Figure f = {.name = "SM_Ball", .mesh = mesh_of_tris(&m, at, tris)};
    PUSH(&m, f.parts, "Steel");
    if (cloth) {
        Data worn = {.kind = OF_U32}, mat = {.kind = OF_U32}; const char *said = cloth > 2 ? "{\"doubleSided\":true}" : cloth > 1 ? "{\"doubleSided\":true,\"extras\":{\"relay\":{\"tint\":true}}}" : "{}"; Json is = {0}; JsonWrong wrong;
        for (size_t t = 0; t < tris.n; t++) { PUSH(&m, worn.u32, 2); PUSH(&m, mat.u32, 0); }
        if ((cloth < 3 && !mesh_set(&m, &f.mesh, "worn", BY_FACE, &worn)) || !mesh_set(&m, &f.mesh, "mat", BY_FACE, &mat) || !json_read(&m, said, strlen(said), &is, &wrong)) return false;
        f.dress = cloth < 3;
        PUSH(&m, f.mats, "Wool");
        PUSH(&m, f.look.materials, is);
        // Who judges it without its colours still knows which cloth is of one thickness: once it did not, and half a crowd was refused.
        f.look = broken_look(&m, &f.look);
        if (f.look.materials.n != (cloth > 1) || (cloth == 2 && !broken_thin(&f.look.materials.p[0]))) { printf("%s: of its look %zu are left  WRONG\n", name, f.look.materials.n); return false; }
    }
    PUSH(&m, f.joints, ((Joint){.name = "root", .parent = NO_BONE, .rest = {.r = {{0.f, 0.f, 0.f, 1.f}}}}));
    SIZED(&m, f.skin, at.n);
    FILL(f.skin, rig_whole(0));
    RigFindingsList moving = {0};
    const RigFindings all = broken_all(&m, &f, &moving, 1);
    const RigFinding *it = NULL;
    for (size_t i = 0; i < all.n && !it; i++) if (!strcmp(all.p[i].check, "torn")) it = &all.p[i];
    const bool good = want ? it && strstr(it->message, want) && it->error == stops && (!walled || strstr(it->message, "; also ")) : !it;
    printf("%s: %s%s%s\n", name, it ? it->message : "nothing", it && it->error ? ", stops" : "", good ? "" : "  WRONG");
    mem_close(&m);
    return good;
}
/// A body read from a file, a ball with a fin of one layer lying along it: its back is hardly seen, and is no hole where its material is drawn from both
/// sides. A bag as open is no sheet, and is what it was, whoever draws it.
static bool fin(bool both, bool bag) {
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    Data mat = {.kind = OF_U32};
    enum { N = 24, M = 12, L = 10 };
    for (int j = 0; j <= M; j++) for (int i = 0; i < N; i++) {
        const float a = (float)i * 6.2831853f / (float)N, b = (float)j * 3.1415927f / (float)M;
        PUSH(&m, at, v3(.1f * sinf(b) * cosf(a), .1f * sinf(b) * sinf(a), .1f * cosf(b)));
    }
    for (uint32_t j = 0; j < M; j++) for (uint32_t i = 0; i < N; i++) {
        const uint32_t k = (i + 1) % N, up = j * N, low = up + N;
        if (j < M - 1) { PUSH(&m, tris, ((Tri){{up + i, low + i, low + k}})); PUSH(&m, mat.u32, 0); }
        if (j) { PUSH(&m, tris, ((Tri){{up + i, low + k, up + k}})); PUSH(&m, mat.u32, 0); }
    }
    const uint32_t own = (uint32_t)at.n;
    for (int j = 0; j <= L; j++) for (int i = 0; i <= L; i++) {
        const float x = (float)i / (float)L, z = (float)j / (float)L, a = 6.2831853f * x;
        const float b = 1.6f * (x - .5f), up = 1.3f * z - .5f, r = .103f;
        PUSH(&m, at, bag ? v3(.3f + .06f * cosf(a), .06f * sinf(a), .3f * z) : v3(r * cosf(up) * cosf(b), r * cosf(up) * sinf(b), r * sinf(up)));
    }
    for (uint32_t j = 0; j < L; j++) for (uint32_t i = 0; i < L; i++) {
        const uint32_t a = own + j * (L + 1) + i, b = a + L + 1;
        PUSH(&m, tris, ((Tri){{a, a + 1, b + 1}}));
        PUSH(&m, tris, ((Tri){{a, b + 1, b}}));
        for (int q = 0; q < 2; q++) PUSH(&m, mat.u32, 1);
    }
    Figure f = {.name = "fish", .mesh = mesh_of_tris(&m, at, tris)};
    const char *said = both ? "{\"doubleSided\":true,\"alphaMode\":\"MASK\"}" : "{}";
    Json skin = {0}, is = {0};
    JsonWrong wrong;
    if (!mesh_set(&m, &f.mesh, "mat", BY_FACE, &mat) || !json_read(&m, "{}", 2, &skin, &wrong) || !json_read(&m, said, strlen(said), &is, &wrong)) return false;
    PUSH(&m, f.mats, "Skin");
    PUSH(&m, f.mats, "Fin");
    PUSH(&m, f.look.materials, skin);
    PUSH(&m, f.look.materials, is);
    f.look = broken_look(&m, &f.look);
    PUSH(&m, f.joints, ((Joint){.name = "root", .parent = NO_BONE, .rest = {.r = {{0.f, 0.f, 0.f, 1.f}}}}));
    SIZED(&m, f.skin, at.n);
    FILL(f.skin, rig_whole(0));
    const BrokenWhole w = broken_whole(&m, &f, 1);
    const bool thin = AT(w.thin, AT(w.piece, w.piece.n - 1));
    f.look = (FileLook){0};
    const BrokenWhole plain = broken_whole(&m, &f, 1);
    const bool good = bag ? thin == AT(plain.thin, AT(plain.piece, plain.piece.n - 1)) : thin == both;
    printf("a %s drawn from %s: %s%s\n", bag ? "bag" : "fin", both ? "both sides" : "one side", thin ? "a sheet" : "a wall", good ? "" : "  WRONG");
    mem_close(&m);
    return good;
}
/// A hole in a jumper under a coat, seen from outside: who left it out is named, where nothing was left out near nobody is, and hide= is no help.
static bool hid(void) {
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    Data part = {.kind = OF_U32}, worn = {.kind = OF_U32};
    for (uint32_t p = 0; p < 3; p++) for (uint32_t i = 0; i < 4; i++) {
        const float r = .2f + .02f * (float)p, z = .3f * (float)i;
        for (int k = 0; k < 4; k++) PUSH(&m, at, v3(k % 3 ? r : -r, k < 2 ? -r : r, z + 1.f));
        for (uint32_t k = 0; i && k < 4; k++) {
            const uint32_t to = p * 16 + i * 4, a = to + k, b = to + (k + 1) % 4;
            PUSH(&m, tris, ((Tri){{a - 4, b - 4, b}}));
            PUSH(&m, tris, ((Tri){{a - 4, b, a}}));
            for (int q = 0; q < 2; q++) { PUSH(&m, part.u32, p); PUSH(&m, worn.u32, p * 2); }
        }
    }
    Figure f = {.name = "SK_Hid", .dress = 1, .sewn = 1, .mesh = mesh_of_tris(&m, at, tris)};
    static const char *const PARTS[3] = {"", "Jumper", "Raincoat"};
    for (int i = 0; i < 3; i++) PUSH(&m, f.parts, PARTS[i]);
    for (size_t j = 0; j < 2; j++) PUSH(&m, f.joints, ((Joint){.name = j ? "spine_01" : "root", .parent = j ? 0 : NO_BONE, .rest = {.t = v3(0.f, 0.f, (float)j), .r = {{0.f, 0.f, 0.f, 1.f}}, .s = v3(1.f, 1.f, 1.f)}}));
    SIZED(&m, f.skin, at.n);
    FILL(f.skin, rig_whole(1));
    if (!mesh_set(&m, &f.mesh, "part", BY_FACE, &part) || !mesh_set(&m, &f.mesh, "worn", BY_FACE, &worn)) give_up("no such layer");
    PUSH(&m, f.hid, ((RigHid){0, 2, v3(0.f, -.2f, 1.15f)}));
    PUSH(&m, f.hid, ((RigHid){1, 3, v3(.07f, -.22f, 1.12f)}));
    const BrokenWhole w = broken_whole(&m, &f, 1);
    bool good = true;
    static const struct { size_t face; const char *says, *not; } TRIED[] = {{24, "Raincoat covers it", "Jumper covers"}, {41, "", "covers it"}, {0, "", "Raincoat"}, {13, "hide= does not help", "covers it"}};
    for (size_t i = 0; i < 4; i++) {
        const BrokenSpot s = {.kind = BROKEN_BACK, .cm2 = 20.f, .face = TRIED[i].face, .layer = w.layer.p[TRIED[i].face], .view = 0};
        const RigFinding x = broken_finding(&m, &w, &s, NULL, 1);
        const bool is = strstr(x.fix, TRIED[i].says) && !strstr(x.fix, TRIED[i].not);
        printf("%s: %s%s\n", x.message, x.fix, is ? "" : "  WRONG");
        good &= is;
    }
    mem_close(&m);
    return good;
}
/// A face of the body and one of clothes cut from it, both drawn out: what is told to do about each.
static bool drawn(void) {
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    Data part = {.kind = OF_U32}, worn = {.kind = OF_U32};
    for (uint32_t p = 0; p < 2; p++) {
        for (int k = 0; k < 3; k++) PUSH(&m, at, v3(k == 1 ? .1f : 0.f, -.1f - .02f * (float)p, k == 2 ? 1.1f : 1.f));
        PUSH(&m, tris, ((Tri){{p * 3, p * 3 + 1, p * 3 + 2}}));
        PUSH(&m, part.u32, p);
        PUSH(&m, worn.u32, 0);
    }
    Figure f = {.name = "SK_Drawn", .dress = 1, .cut = 1, .sewn = 2, .mesh = mesh_of_tris(&m, at, tris)};
    PUSH(&m, f.parts, "Skin");
    PUSH(&m, f.parts, "Jerkin");
    for (size_t j = 0; j < 2; j++) PUSH(&m, f.joints, ((Joint){.name = j ? "spine_01" : "root", .parent = j ? 0 : NO_BONE, .rest = {.t = v3(0.f, 0.f, (float)j), .r = {{0.f, 0.f, 0.f, 1.f}}, .s = v3(1.f, 1.f, 1.f)}}));
    SIZED(&m, f.skin, at.n);
    FILL(f.skin, rig_whole(1));
    if (!mesh_set(&m, &f.mesh, "part", BY_FACE, &part) || !mesh_set(&m, &f.mesh, "worn", BY_FACE, &worn)) give_up("no such layer");
    const BrokenWhole w = broken_whole(&m, &f, 1);
    bool good = true;
    for (size_t t = 0; t < 2; t++) {
        const BrokenSpot s = {.kind = BROKEN_DRAWN, .cm2 = 20.f, .times = 6.f, .face = t, .layer = w.layer.p[t]};
        const RigFinding x = broken_finding(&m, &w, &s, NULL, 1);
        const bool is = !strstr(x.fix, "soft= higher") == !t;
        printf("%s: %s%s\n", x.message, x.fix, is ? "" : "  WRONG");
        good &= is;
    }
    mem_close(&m);
    return good;
}
/// A coat that swings, skin that comes 2 mm through it and a button that lies 2 mm out on it: the skin goes, the button stays.
static bool button(void) {
    static const struct { uint32_t part, worn, swing; float wide, y, z; } IS[3] = {{0, 0, 0, .01f, -.202f, 1.3f}, {1, 2, 1, .2f, -.2f, 1.2f}, {2, 0, 0, .01f, -.202f, 1.1f}};
    static const char *const BONES[4] = {"root", "pelvis", "thigh_l", "thigh_r"}, *const PARTS[3] = {"", "Raincoat", "Horn"}, *const LAYERS[3] = {"part", "worn", "swing"};
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    Data is[3] = {{.kind = OF_U32}, {.kind = OF_U32}, {.kind = OF_U32}};
    for (uint32_t p = 0; p < 3; p++) {
        for (int k = 0; k < 4; k++) PUSH(&m, at, v3(k % 3 ? IS[p].wide : -IS[p].wide, IS[p].y, IS[p].z + (k < 2 ? -IS[p].wide : IS[p].wide)));
        for (uint32_t q = 0; q < 2; q++) {
            PUSH(&m, tris, ((Tri){{p * 4, p * 4 + q + 1, p * 4 + q + 2}}));
            PUSH(&m, is[0].u32, IS[p].part);
            PUSH(&m, is[1].u32, IS[p].worn);
            PUSH(&m, is[2].u32, IS[p].swing);
        }
    }
    Figure f = {.name = "SK_Button", .dress = 1, .sewn = 1, .mesh = mesh_of_tris(&m, at, tris)};
    for (int i = 0; i < 3; i++) PUSH(&m, f.parts, PARTS[i]);
    for (size_t j = 0; j < 4; j++) PUSH(&m, f.joints, ((Joint){.name = BONES[j], .parent = j ? j / 2 : NO_BONE, .rest = {.t = v3(j == 2 ? .1f : j == 3 ? -.1f : 0.f, 0.f, j == 1 ? .95f : 0.f), .r = {{0.f, 0.f, 0.f, 1.f}}, .s = v3(1.f, 1.f, 1.f)}}));
    SIZED(&m, f.skin, at.n);
    FILL(f.skin, rig_whole(1));
    for (int l = 0; l < 3; l++) if (!mesh_set(&m, &f.mesh, LAYERS[l], BY_FACE, &is[l])) give_up("no such layer");
    Clip c = {.name = "Still", .fps = 30.f};
    PUSH(&m, c.frames, rig_rest(&m, &f));
    const Ids gone = poke_buried(&m, &f, &c, 1, 1);
    const bool good = gone.n == 2 && gone.p[0] == 0 && gone.p[1] == 1;
    printf("through a coat: %zu faces go, the first of them %u%s\n", gone.n, gone.n ? gone.p[0] : 0, good ? "" : "  WRONG");
    mem_close(&m);
    return good;
}
/// A bar that is closed has no back to be seen, however its edges fall on the pixels.
static bool upright(void) {
    size_t backs = 0, all = 0, worst = 0;
    for (uint32_t seed = 0; seed < 200; seed++) {
        Mem m;
        mem_open(&m);
        Trial own = {.s = mixed(seed, 11), .m = &m}, *t = &own;
        V3s at = {0};
        Tris tris = {0};
        for (int i = 0; i < 400; i++) {
            // Eight-sided, as a bar with its corners cut, some metres from the middle.
            float at_[3];
            for (int c = 0; c < 3; c++) { turn(t); at_[c] = (float)any(t, 100000) * (c < 2 ? 1.6e-4f : 3e-5f); }
            const float x = at_[0] - 8.f, y = at_[1] - 8.f, z = at_[2], r = .03f, k = r - .008f;
            const float o[8][2] = {{r, -k}, {r, k}, {k, r}, {-k, r}, {-r, k}, {-r, -k}, {-k, -r}, {k, -r}};
            const uint32_t a = (uint32_t)at.n;
            for (int e = 0; e < 8; e++) for (int h = 0; h < 2; h++) PUSH(&m, at, v3(x + o[e][0], y + o[e][1], z + .3f * (float)h));
            for (uint32_t e = 0; e < 8; e++) {
                const uint32_t p = a + e * 2, q = a + (e + 1) % 8 * 2;
                PUSH(&m, tris, ((Tri){{p, q, q + 1}}));
                PUSH(&m, tris, ((Tri){{p, q + 1, p + 1}}));
                if (e > 1) { PUSH(&m, tris, ((Tri){{a, a + e * 2, a + e * 2 - 2}})); PUSH(&m, tris, ((Tri){{a + 1, a + e * 2 - 1, a + e * 2 + 1}})); }
            }
        }
        for (size_t v = 0; v < 8; v++) {
            const BrokenPicture p = broken_picture(&m, tris, at, v, .0123f);
            size_t here = 0;
            for (size_t i = 0; i < p.id.n; i++) { all += AT(p.id, i) > 0; here += AT(p.id, i) % 2; }
            backs += here;
            worst = here > worst ? here : worst;
        }
        mem_close(&m);
    }
    // Four side by side are told of (see_one): one or two that lie between two faces are not.
    printf("%zu pixels, %zu of them backs, %zu in one picture at most\n", all, backs, worst);
    return worst < 4 && all;
}
/// All faces were gone through for each crumb: 80,000 of them took minutes.
static bool crumbs(uint32_t n) {
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    const uint32_t side = (uint32_t)cbrtf((float)n) + 1;
    size_t alone_ = 0;
    for (uint32_t i = 0; i < n; i++) {
        // Every seventh lies half in the one before it.
        const bool by = i % 7 == 6 && i % side;
        const uint32_t c = by ? i - 1 : i, a = (uint32_t)at.n;
        const V3 o = v3((float)(c % side) * .1f + (by ? .004f : 0.f), (float)(c / side % side) * .1f, (float)(c / side / side) * .1f);
        for (int k = 0; k < 4; k++) PUSH(&m, at, add(o, v3(k == 1 ? .02f : 0.f, k == 2 ? .02f : 0.f, k == 3 ? .02f : 0.f)));
        PUSH(&m, tris, ((Tri){{a, a + 2, a + 1}})); PUSH(&m, tris, ((Tri){{a, a + 1, a + 3}}));
        PUSH(&m, tris, ((Tri){{a + 1, a + 2, a + 3}})); PUSH(&m, tris, ((Tri){{a, a + 3, a + 2}}));
        if (by) alone_--; else alone_++;
    }
    Figure f = {.name = "SK_Crumbs", .mesh = mesh_of_tris(&m, at, tris)};
    PUSH(&m, f.parts, "Crumbs");
    PUSH(&m, f.joints, ((Joint){.name = "root", .parent = NO_BONE, .rest = {.r = {{0.f, 0.f, 0.f, 1.f}}}}));
    SIZED(&m, f.skin, at.n);
    FILL(f.skin, rig_whole(0));
    BrokenWhole w = broken_whole(&m, &f, 1);
    FILL(w.shown, 1);
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    const BrokenSpots l = broken_still(&m, &w, 1);
    clock_gettime(CLOCK_MONOTONIC, &b);
    const double took = (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) * 1e-9;
    bool good = l.n == alone_ && took < 30.;
    for (size_t i = 0; i < l.n; i++) good &= l.p[i].kind == BROKEN_LOOSE && (!i || l.p[i].face > l.p[i - 1].face);
    printf("%u crumbs, %zu of %zu alone told of%s\n", n, l.n, alone_, good ? "" : "  WRONG");
    if (!good) printf("%.1f s\n", took);
    mem_close(&m);
    return good;
}
/// A thin sheet of two sides, each on a bone of its own, one drawn through the other: how much of its back is seen that stops it.
static bool web(const char *name, bool stops) {
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    Figure f = {.name = "SK_Web"};
    for (uint32_t side = 0; side < 2; side++) for (uint32_t x = 0; x < 9; x++) for (uint32_t z = 0; z < 19; z++) {
        PUSH(&m, at, v3(.1f * (float)x - .4f, side ? .0006f : -.0006f, .1f * (float)z));
        PUSH(&m, f.skin, rig_whole((uint16_t)(side + 1)));
        const uint32_t k = side * 171 + x * 19 + z;
        if (x == 8 || z == 18) continue;
        PUSH(&m, tris, (side ? (Tri){{k, k + 20, k + 19}} : (Tri){{k, k + 19, k + 20}}));
        PUSH(&m, tris, (side ? (Tri){{k, k + 1, k + 20}} : (Tri){{k, k + 20, k + 1}}));
    }
    // Its rim, that makes the two one.
    for (uint32_t i = 0; i < 52; i++) {
        uint32_t e[2];
        for (uint32_t q = 0; q < 2; q++) { const uint32_t k = (i + q) % 52; e[q] = k < 18 ? k : k < 26 ? (k - 18) * 19 + 18 : k < 44 ? 8 * 19 + 44 - k : (52 - k) * 19; }
        PUSH(&m, tris, ((Tri){{e[0], e[1], e[1] + 171}}));
        PUSH(&m, tris, ((Tri){{e[0], e[1] + 171, e[0] + 171}}));
    }
    f.mesh = mesh_of_tris(&m, at, tris);
    PUSH(&m, f.parts, name);
    Data part = {.kind = OF_U32};
    for (size_t t = 0; t < tris.n; t++) PUSH(&m, part.u32, 0);
    if (!mesh_set(&m, &f.mesh, "part", BY_FACE, &part)) return false;
    static const char *const BONES[3] = {"root", "front", "back"};
    for (size_t j = 0; j < 3; j++) PUSH(&m, f.joints, ((Joint){.name = BONES[j], .parent = j ? 0 : NO_BONE, .rest = TRS_HERE}));
    Clip c = {.name = "Shut", .fps = 30.f};
    for (int i = 0; i < 4; i++) { Pose p = rig_rest(&m, &f); p.p[1].t = v3(0.f, .004f * (float)(i > 0), 0.f); PUSH(&m, c.frames, p); }
    const BrokenWhole w = broken_whole(&m, &f, 1);
    const BrokenSpots l = broken_check(&m, &w, &c, 1);
    bool is = false;
    const char *told = "";
    for (size_t i = 0; i < l.n; i++) { const RigFinding x = broken_finding(&m, &w, &l.p[i], &c, c.frames.n); if (x.error) { is = true; told = x.message; } }
    printf("%s of two sides that changed places: %s%s%s\n", name, is ? "stops, " : "is well", told, is == stops ? "" : "  WRONG");
    mem_close(&m);
    return is == stops;
}
/// Two plates edge on edge, the lower one drawn down: a mouth that opens where each has a sheet of its own behind it, else a seam come open.
static bool lips(bool lined) {
    Mem m;
    mem_open(&m);
    V3s at = {0};
    Tris tris = {0};
    Figure f = {.name = "SK_Lips"};
    for (uint32_t sheet = 0; sheet < (lined ? 4 : 2); sheet++) {
        const bool low = sheet % 2, back = sheet > 1;
        const uint32_t from = (uint32_t)at.n;
        for (uint32_t x = 0; x < 7; x++) for (uint32_t k = 0; k < 2; k++) {
            const float far_ = k ? .1f : 0.f;
            PUSH(&m, at, v3(.05f * (float)x, back ? far_ : 0.f, .5f + (back ? .5f : 1.f) * (low ? -far_ : far_)));
            PUSH(&m, f.skin, rig_whole((uint16_t)(low + 1)));
        }
        for (uint32_t x = 0; x < 6; x++) {
            const uint32_t k = from + x * 2;
            PUSH(&m, tris, (low ? (Tri){{k, k + 1, k + 2}} : (Tri){{k, k + 2, k + 1}}));
            PUSH(&m, tris, (low ? (Tri){{k + 1, k + 3, k + 2}} : (Tri){{k + 1, k + 2, k + 3}}));
        }
    }
    f.mesh = mesh_of_tris(&m, at, tris);
    PUSH(&m, f.parts, "Head");
    Data part = {.kind = OF_U32};
    for (size_t t = 0; t < tris.n; t++) PUSH(&m, part.u32, 0);
    if (!mesh_set(&m, &f.mesh, "part", BY_FACE, &part)) return false;
    static const char *const BONES[3] = {"root", "head", "jaw"};
    for (size_t j = 0; j < 3; j++) PUSH(&m, f.joints, ((Joint){.name = BONES[j], .parent = j ? 0 : NO_BONE, .rest = TRS_HERE}));
    Clip c = {.name = "Bite", .fps = 30.f};
    for (int i = 0; i < 4; i++) { Pose p = rig_rest(&m, &f); p.p[2].t = v3(0.f, 0.f, -.03f * (float)(i > 0)); PUSH(&m, c.frames, p); }
    const BrokenWhole w = broken_whole(&m, &f, 1);
    const BrokenSpots l = broken_check(&m, &w, &c, 1);
    bool is = false;
    for (size_t i = 0; i < l.n; i++) is |= l.p[i].kind == BROKEN_OPEN;
    printf("two lips %s: %s%s\n", lined ? "with a lining each" : "with nothing behind them", is ? "a seam is open" : "no seam is open", is == !lined ? "" : "  WRONG");
    mem_close(&m);
    return is == !lined;
}
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "crumbs")) return !crumbs(argc > 2 ? (uint32_t)strtoul(argv[2], NULL, 10) : 12000);
    if (argc > 1 && !strcmp(argv[1], "lips")) return !lips(true) || !lips(false);
    if (argc > 1 && !strcmp(argv[1], "upright")) return !upright();
    if (argc > 1 && !strcmp(argv[1], "web")) return !web("Membrane", false) || !web("Steel", true);
    if (argc > 1 && !strcmp(argv[1], "hid")) return !hid() || !button();
    if (argc > 1 && !strcmp(argv[1], "fin")) return !fin(true, true) || !fin(false, true) || !fin(true, false) || !fin(false, false);
    if (argc > 1 && !strcmp(argv[1], "drawn")) return !drawn();
    if (argc > 1 && !strcmp(argv[1], "into")) {
        const bool all[] = {into("whole", 0.f, 0.f, false, false, NULL, false, 0), into("a slot", .16f, .08f, false, false, "through an opening", true, 0), into("turned", .1f, .08f, true, false, "turned round", true, 0),
            into("a slit", .08f, .0045f, false, false, NULL, false, 0), into("a wall through it", .1f, .08f, false, true, "its skin goes through itself", true, 0),
            into("two walls", 0.f, 0.f, false, true, NULL, false, 0), into("cloth of one side", .16f, .08f, false, false, "through an opening", true, 1),
            into("a crowd's cloth", .16f, .08f, false, false, NULL, false, 2), into("a wall drawn on both its sides", .16f, .08f, false, false, NULL, false, 3)};
        for (size_t i = 0; i < sizeof all; i++) if (!all[i]) return 1;
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "shared")) {
        Shared a = {0};
        share(6, 1, 3, some, &a);
        for (uint32_t i = 0; i < 6; i++) { size_t w = 0; if (body(i, &w, 3) != a.sum[i]) { printf("%u is not the same from many threads\n", i); return 1; } }
        printf("6 the same\n");
        return 0;
    }
    uint64_t sum = 0;
    size_t found = 0, n = argc > 2 ? strtoul(argv[2], NULL, 10) : 10;
    for (uint32_t i = 0; i < n; i++) sum = sum * 31 + body(i, &found, 1);
    printf("%zu bodies, %zu things found, %016lx\n", n, found, sum);
    return found ? 0 : 1;
}
