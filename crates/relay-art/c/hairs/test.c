// The real hairs beside a file, by themselves, for the tools that find memory errors and threads that clash (check.sh).
//   test read      what groom_curves writes comes back; a file cut short or with any of its bytes spoilt is refused or read, and nothing breaks
//   test beside    what lies beside a model and what does not: no list, a list without hairs, another model's, one written anew
//   test move      they go with the skin under them, place and turn, asked for at a moment or made for one, of one thread and of three; what a bend spoils is said, what it does not is not
//   test photo     hairs are there in a picture where strips were, in their colour, the same on one thread and on three
// run: read
// run: beside
// run: move
// run: photo
// threads: move
// threads: photo
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "hairs/hairs.h"
#include "view/folder.h"

/// groom/abc.h, which does not go with render/.
Bytes groom_curves(Mem *m, Ids counts, V3s at, Floats wide, V3s color, Ids group, Ids guide);
#define FAIL(...) do { printf(__VA_ARGS__); printf("\n"); fflush(stdout); exit(1); } while (0)
static char top[40];
static void begin(void) { snprintf(top, sizeof top, "/tmp/relay-hairs-XXXXXX"); if (!mkdtemp(top)) FAIL("no folder to be had"); }
static void end(void) { char t[80]; snprintf(t, sizeof t, "rm -r %s", top); if (system(t)) FAIL("the folder stays"); }
static void put(Mem *m, const char *rel, const void *p, size_t n) { const char *why; if (!folder_write(m, top, rel, p, n, &why)) FAIL("%s", why); }

/// `n` hairs that stand on a square .1 m wide, 2 cm long and half a millimetre thick, of 3 to 40 points; every tenth only guides others.
enum { HAIRS = 3000 };
static Bytes hairs_of(Mem *m, size_t n, V3 color) {
    Ids counts = {0}, group = {0}, guide = {0};
    V3s at = {0}, tone = {0};
    Floats wide_ = {0};
    for (size_t i = 0; i < n; i++) {
        const uint32_t many = 3 + (uint32_t)(i % 38);
        const float x = (float)(i * 7919 % 1000) / 100.f - 5.f, y = (float)(i * 104729 % 1000) / 100.f - 5.f;
        PUSH(m, counts, many); PUSH(m, group, i % 2); PUSH(m, guide, i % 10 == 9);
        for (uint32_t k = 0; k < many; k++) { PUSH(m, at, v3(x, -y, 2.f * (float)k / (float)(many - 1))); PUSH(m, tone, color); PUSH(m, wide_, .05f); }
    }
    return groom_curves(m, counts, at, wide_, tone, group, guide);
}
static int reads(void) {
    Mem m;
    HairsLines l;
    const char *why;
    mem_open(&m);
    const Bytes b = hairs_of(&m, 100, v3(.5f, .25f, .1f));
    if (!hairs_read(&m, b.p, b.n, &l, &why)) FAIL("what was written is not read: %s", why);
    if (l.counts.n != 90 || l.group.p[1] != 1 || l.counts.p[4] != 7) FAIL("%zu hairs of 100, ten of them guides", l.counts.n);
    if (fabsf(l.at.p[0].c[0] + .05f) > 1e-6f || fabsf(l.at.p[0].c[1] + .05f) > 1e-6f || fabsf(l.at.p[2].c[2] - .02f) > 1e-6f || fabsf(l.wide.p[0] - 5e-4f) > 1e-8f || l.color.p[0].c[1] != .25f) FAIL("they lie elsewhere: %g %g %g, %g wide", (double)l.at.p[0].c[0], (double)l.at.p[0].c[1], (double)l.at.p[2].c[2], (double)l.wide.p[0]);
    size_t is = 0, no = 0;
    for (size_t i = 0; i < 6000; i++) {
        Mem own;
        Bytes c = {0};
        mem_open(&own);
        // Cut short, or a byte of it another: near the end, where the tree is, more often than among the points.
        const size_t n = i % 3 ? b.n : i * 7919 % b.n, back = i * 104729 % (i % 2 ? b.n : b.n < 3000 ? b.n : 3000);
        SIZED(&own, c, n);
        copy(c.p, b.p, n);
        if (i % 3 && n) c.p[n - 1 - back] = (uint8_t)(i * 31);
        if (hairs_read(&own, c.p, n, &l, &why)) is++; else { no++; if (!why || !*why) FAIL("refused without a word"); }
        mem_close(&own);
    }
    if (!is || no < 1000) FAIL("%zu read and %zu refused of 6000 spoilt ones", is, no);
    mem_close(&m);
    return 0;
}
/// Ground, and .02 m over it what stands for its hair.
static DrawModel model_of(Mem *m, Materials *looks) {
    V3s at = {0};
    Tris t = {0};
    Ids mat = {0};
    for (uint32_t k = 0; k < 2; k++) {
        for (int i = 0; i < 4; i++) PUSH(m, at, v3(i % 2 ? .05f : -.05f, i / 2 ? .05f : -.05f, .02f * (float)k));
        PUSH(m, t, ((Tri){{k * 4, k * 4 + 1, k * 4 + 3}})); PUSH(m, t, ((Tri){{k * 4, k * 4 + 3, k * 4 + 2}}));
        PUSH(m, mat, k); PUSH(m, mat, k);
    }
    DrawModel a = {.name = "it", .mesh = mesh_of_tris(m, at, t)};
    if (!mesh_set(m, &a.mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat})) FAIL("no materials");
    PUSH(m, a.mats, "Skin"); PUSH(m, a.mats, "Fur");
    for (int i = 0; i < 2; i++) { Material g = material_plain(); g.name = a.mats.p[i]; g.color = i ? v3(0.f, 0.f, 1.f) : v3(.2f, .2f, .2f); PUSH(m, *looks, g); }
    return a;
}
#define LIST_OF(x) "{\"strips\":[\"" x "\"]}"
static int besides(void) {
    Mem m;
    HairsFile f, g;
    const char *why;
    begin();
    mem_open(&m);
    Materials looks = {0};
    const DrawModel bare = model_of(&m, &looks);
    const Bytes b = hairs_of(&m, HAIRS, v3(.8f, .1f, .05f));
    if (hairs_beside(&m, top, "a.glb", &f, &why) || why) FAIL("hairs of nothing");
    put(&m, "a_Groom.json", "{", 1);
    if (hairs_beside(&m, top, "a.glb", &f, &why) || !why) FAIL("a spoilt list is taken");
    put(&m, "a_Groom.json", LIST_OF("Fur"), strlen(LIST_OF("Fur")));
    if (hairs_beside(&m, top, "a.glb", &f, &why) || !why || !strstr(why, "not there")) FAIL("a list without hairs: %s", why ? why : "taken");
    put(&m, "a_Groom.abc", b.p, b.n);
    if (hairs_beside(&m, top, "a.fbx", &f, &why) || why) FAIL("hairs of a file of another kind");
    if (!hairs_beside(&m, top, "a.glb", &f, &why)) FAIL("they are there: %s", why ? why : "");
    const DrawModel *a = hairs_on(&m, top, &bare, &f, (HairsHow){.threads = 2}, &why);
    if (!a) FAIL("%s", why);
    if (hairs_many(a) != HAIRS / 10 * 9 || a->body->grooms != 2 || a->mesh.corners.n != 6 || bare.mesh.corners.n != 12) FAIL("%zu hairs of %zu kinds, %zu corners", hairs_many(a), a->body->grooms, a->mesh.corners.n);
    if (!strstr(hairs_said(&m, a, NULL, false, true), "2700 real hairs") || strncmp(hairs_said(&m, a, NULL, true, true), "strips,", 7)) FAIL("another word of them");
    put(&m, "a_Groom.json", LIST_OF("Mane"), strlen(LIST_OF("Mane")));
    if (!hairs_beside(&m, top, "a.glb", &g, &why) || !memcmp(f.key, g.key, sizeof f.key)) FAIL("another list is taken for the one before");
    if (hairs_on(&m, top, &bare, &g, (HairsHow){.threads = 2}, &why) || !strstr(why, "Mane")) FAIL("another model's hairs are put on");
    put(&m, "a_Groom.json", LIST_OF("Fur"), strlen(LIST_OF("Fur")));
    put(&m, "a_Groom.abc", b.p, b.n / 2);
    if (!hairs_beside(&m, top, "a.glb", &g, &why) || hairs_on(&m, top, &bare, &g, (HairsHow){.threads = 2}, &why) || !why) FAIL("half a file is taken");
    mem_close(&m);
    end();
    return 0;
}
/// The skin at a second of its clip: 0 as at rest, 1 turned a right angle about y and carried off, 2 drawn out to four times its size, 3 one corner of it lifted, as a face shape does.
static V3s skin_at(Mem *m, const DrawModel *a, float time) {
    V3s o = {0};
    for (size_t i = 0; i < a->mesh.at.n; i++) {
        const V3 p = a->mesh.at.p[i];
        const int is = (int)time;
        PUSH(m, o, is == 1 ? v3(p.c[2] + .3f, p.c[1] - .1f, .2f - p.c[0]) : is == 2 ? v3(p.c[0] * 2.f, p.c[1] * 2.f, p.c[2]) : is == 3 && i == 3 ? v3(p.c[0], p.c[1], p.c[2] + .05f) : p);
    }
    return o;
}
static bool test_mesh(const void *of, Mem *m, DrawPose at, Mesh *out) { const DrawModel *a = of; *out = a->mesh; out->at = skin_at(m, a, at.time); return true; }
static int moves(void) {
    Mem m;
    HairsFile f;
    const char *why;
    begin();
    mem_open(&m);
    Materials looks = {0};
    DrawModel bare = model_of(&m, &looks);
    const DrawBody body = {.mesh = test_mesh};
    const Bytes b = hairs_of(&m, HAIRS, v3(.8f, .1f, .05f));
    put(&m, "a_Groom.json", LIST_OF("Fur"), strlen(LIST_OF("Fur")));
    put(&m, "a_Groom.abc", b.p, b.n);
    if (!hairs_beside(&m, top, "a.glb", &f, &why)) FAIL("%s", why ? why : "none");
    bare.of = &(DrawModel){.mesh = bare.mesh};
    bare.body = &body;
    Tress first[4] = {{0}};
    for (unsigned threads = 1; threads < 4; threads += 2) {
        const DrawModel *a = hairs_on(&m, top, &bare, &f, (HairsHow){.moves = true, .threads = threads}, &why);
        if (!a) FAIL("%s", why);
        Tress rest;
        a->body->strands(a->of, &m, (DrawPose){-1, 0.f, 0.f}, 0, 1, &rest);
        for (int is = 0; is < 4; is++) {
            Mesh now = bare.mesh;
            now.at = skin_at(&m, &bare, (float)is);
            const DrawModel *c = hairs_on(&m, top, &bare, &f, (HairsHow){.now = &now, .threads = threads}, &why);
            Tress x, y, z;
            if (!c) FAIL("%s", why);
            a->body->strands(a->of, &m, (DrawPose){0, (float)is, 0.f}, 0, 1, &x);
            a->body->strands(a->of, &m, (DrawPose){0, (float)is, 0.f}, 0, 3, &z);
            c->body->strands(c->of, &m, (DrawPose){-1, 0.f, 0.f}, 0, 1, &y);
            if (x.at.n != y.at.n || memcmp(x.at.p, y.at.p, x.at.n * sizeof(V3))) FAIL("moment %d: made for it they lie elsewhere than asked for at it", is);
            for (size_t i = 0; i < z.wide.n; i++) if (memcmp(&z.at.p[i * z.points], &x.at.p[i * 3 * x.points], z.points * sizeof(V3))) FAIL("moment %d: a third of them lies elsewhere", is);
            if (threads > 1 && memcmp(first[is].at.p, x.at.p, x.at.n * sizeof(V3))) FAIL("moment %d: elsewhere on %u threads", is, threads);
            first[is] = x;
            for (size_t i = 0; i < x.at.n; i++) {
                const V3 p = rest.at.p[i], q = x.at.p[i], root = rest.at.p[i / x.points * x.points], on = x.at.p[i / x.points * x.points];
                const float was = len(sub(p, root)), far = len(sub(q, on));
                if (fabsf(was - far) > 2e-6f) FAIL("moment %d: hair %zu is stretched, %g for %g", is, i / x.points, (double)far, (double)was);
                const V3 want = is == 0 ? p : is == 1 ? v3(p.c[2] + .3f, p.c[1] - .1f, .2f - p.c[0]) : v3(p.c[0] * 2.f, p.c[1] * 2.f, p.c[2]);
                if (is < 3 && len(sub(q, want)) > 2e-6f) FAIL("moment %d: point %zu is %g off", is, i, (double)len(sub(q, want)));
            }
            const char *said = hairs_said(&m, c, NULL, false, true);
            if (!!strstr(said, "4.0 times") != (is == 2) || (is < 2 && strstr(said, "Here"))) FAIL("moment %d: %s", is, said);
        }
    }
    // Which way is out the corners say, where they do: the skin lies as it lay, and all of them lean by the same.
    V3s up = {0}, aside = {0};
    for (size_t c = 0; c < bare.mesh.corners.n; c++) { PUSH(&m, up, v3(0.f, 0.f, 1.f)); PUSH(&m, aside, v3(.6f, 0.f, .8f)); }
    Mesh rest = model_of(&m, &looks).mesh, lean = model_of(&m, &looks).mesh;
    mesh_set(&m, &rest, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = up});
    mesh_set(&m, &lean, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = aside});
    V3s line = {0};
    Flags all = {0};
    for (int i = 0; i < 4; i++) PUSH(&m, all, i < 2);
    PUSH(&m, line, v3(.01f, .02f, 0.f)); PUSH(&m, line, v3(.01f, .02f, .02f));
    const HairsHeld held = hairs_held(&m, &rest.at, &rest.corners, &all, &line, 2, 1);
    hairs_carry(&held, &rest, &lean, &line, 2, 1, 1);
    if (len(sub(line.p[0], v3(.01f, .02f, 0.f))) > 1e-6f || len(sub(line.p[1], v3(.022f, .02f, .016f))) > 1e-6f) FAIL("leaning: %g %g %g", (double)line.p[1].c[0], (double)line.p[1].c[1], (double)line.p[1].c[2]);
    // Lying flat, and the corners say more: they go under, and that is said; as they lay at rest it is not.
    {
        V3s flat = {0}, over = {0};
        Ids on = {0};
        for (int i = 0; i < 400; i++) {
            const V3 p = v3((float)(i % 20) * .002f - .02f, (float)(i / 20) * .002f - .02f, 0.f);
            PUSH(&m, flat, p); PUSH(&m, flat, add(p, v3(.01f, 0.f, .001f))); PUSH(&m, flat, add(p, v3(.02f, 0.f, .002f)));
            PUSH(&m, on, i % 2 ? 0u : 1u);
        }
        const HairsHeld h = hairs_held(&m, &rest.at, &rest.corners, &all, &flat, 3, 2);
        for (size_t i = 0; i < flat.n; i++) PUSH(&m, over, flat.p[i]);
        hairs_carry(&h, &rest, &lean, &over, 3, 1, 2);
        HairsSome f_ = {.rest = &rest.at, .now = &rest.at, .corners = &rest.corners, .keep = &all, .was = flat, .is = over, .tri = on, .n = 3};
        const char *no = hairs_amiss(&m, &f_, 2);
        if (!no || !strstr(no, "100 % of those") || !strstr(no, "sink under the skin")) FAIL("sunk: %s", no ? no : "not a word");
        f_.was = over;
        if ((no = hairs_amiss(&m, &f_, 2))) FAIL("sunk at rest already: %s", no);
        f_.was = f_.is = flat;
        if ((no = hairs_amiss(&m, &f_, 2))) FAIL("they lie on it: %s", no);
    }
    // A slab a centimetre thick that comes down among them: they go in at one side of it and out at the other. Where it lay among them from the first it is nobody's bend.
    V3s skin = {0}, now = {0};
    Ids corners = {0};
    Flags keep = {0};
    for (int k = 0; k < 3; k++) for (int i = 0; i < 4; i++) {
        const V3 p = v3(i % 2 ? .05f : -.05f, i / 2 ? .05f : -.05f, k ? .5f + .01f * (float)k : 0.f);
        PUSH(&m, skin, p);
        PUSH(&m, now, k ? v3(p.c[0], p.c[1], p.c[2] - .505f) : p);
    }
    for (uint32_t k = 0; k < 3; k++) for (int t = 0; t < 2; t++) { const uint32_t q[2][3] = {{0, 1, 3}, {0, 3, 2}}; for (int c = 0; c < 3; c++) PUSH(&m, corners, k * 4 + q[t][k == 1 ? 2 - c : c]); PUSH(&m, keep, true); }
    HairsSome s = {.rest = &skin, .now = &now, .corners = &corners, .keep = &keep, .n = 2};
    for (int i = 0; i < 100; i++) { const V3 p = v3(.04f * sinf((float)i), .04f * cosf((float)i * 3.f), 0.f); for (int e = 0; e < 2; e++) { PUSH(&m, s.was, v3(p.c[0], p.c[1], .02f * (float)e)); PUSH(&m, s.is, v3(p.c[0], p.c[1], .02f * (float)e)); } PUSH(&m, s.tri, 0u); }
    const char *said = hairs_amiss(&m, &s, 2);
    if (!said || !strstr(said, "100 % of them go in") || !strstr(said, "10 mm of flesh")) FAIL("through a slab: %s", said ? said : "not a word");
    s.rest = &now;
    if ((said = hairs_amiss(&m, &s, 2))) FAIL("as it was at rest: %s", said);
    s.rest = s.now = &skin;
    if ((said = hairs_amiss(&m, &s, 2))) FAIL("nothing in the way: %s", said);
    mem_close(&m);
    end();
    return 0;
}
static int photos(void) {
    Mem m;
    HairsFile f;
    const char *why;
    SceneTables tables;
    if (setenv("RELAY_ART_GPU", "0", 1)) FAIL("no room for a word");        // the card's picture differs a little: here it is the processor's
    begin();
    mem_open(&m);
    scene_tables(&tables);
    Materials looks = {0};
    const DrawModel bare = model_of(&m, &looks);
    const Bytes b = hairs_of(&m, HAIRS, v3(.8f, .1f, .05f));
    put(&m, "a_Groom.json", LIST_OF("Fur"), strlen(LIST_OF("Fur")));
    put(&m, "a_Groom.abc", b.p, b.n);
    if (!hairs_beside(&m, top, "a.glb", &f, &why)) FAIL("%s", why ? why : "none");
    View v = eye_view();
    const size_t size[2] = {48, 40};
    v.turn = 20.f; v.tilt = 50.f;
    const SeeCam cam = see_around(&m, bare.mesh.at.p, bare.mesh.at.n, &v, size);
    SeePhoto one = {0};
    for (unsigned threads = 1; threads < 4; threads += 2) {
        SeePhoto p;
        const DrawModel *a = hairs_on(&m, top, &bare, &f, (HairsHow){.threads = threads}, &why);
        if (!a) FAIL("%s", why);
        const DrawKit kit = {.star = star_open(&m, NULL), .tables = &tables, .threads = threads};
        if (!hairs_photo(&m, &(HairsShot){.kit = &kit, .model = a, .mats = looks}, &cam, size, SEE_LIGHT, &p, &why)) FAIL("%s", why);
        if (p.w != size[0] || p.h != size[1]) FAIL("%zu by %zu", p.w, p.h);
        const uint8_t *q = (const uint8_t *)&p.px.p[p.h / 2 * p.w + p.w / 2], *e = (const uint8_t *)p.px.p;
        if (q[0] < q[2] + 30) FAIL("red hairs in place of blue strips: %d %d %d", q[0], q[1], q[2]);
        if (abs(e[0] - 46) > 2 || abs(e[2] - 52) > 2) FAIL("behind it is another grey: %d %d %d", e[0], e[1], e[2]);
        if (threads > 1 && memcmp(one.px.p, p.px.p, p.px.n * sizeof *p.px.p)) FAIL("another picture on %u threads", threads);
        one = p;
    }
    mem_close(&m);
    end();
    return 0;
}
int main(int n, char **a) {
    if (n > 1 && !strcmp(a[1], "read")) return reads();
    if (n > 1 && !strcmp(a[1], "beside")) return besides();
    if (n > 1 && !strcmp(a[1], "photo")) return photos();
    if (n > 1 && !strcmp(a[1], "move")) return moves();
    printf("read, beside, move or photo\n");
    return 2;
}
