// A model beside a photograph (beside/): the points and faces of the one and the pixels of the other as they come, from a camera as it comes, with an outline
// that may have nothing to do with either. What is told has to be words and places, and the model as it should be one that can be looked at.
#include "beside/beside.h"
#include "fuzz/fuzz.h"
enum { W = 64, H = 56 };
/// What is left of the text, and nothing once it is out.
typedef struct { const uint8_t *p; size_t n, at; } Left;
static uint8_t byte(Left *l) { return l->at < l->n ? l->p[l->at++] : 0; }
static float part(Left *l) { return (float)byte(l) / 128.f - 1.f; }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const char *const MATS[] = {"One", "Two", "Three"};
    if (n < 24) return 0;
    Left l = {p, n, 0};
    Mem m;
    mem_open(&m);
    const uint8_t how = byte(&l), kind = byte(&l);
    const size_t points = 3 + byte(&l) % 30, faces = 1 + byte(&l) % 40;
    const float side = kind & 1 ? 100.f : .2f;
    V3s at = {0}, way = {0};
    Tris t = {0};
    Ids mat = {0};
    for (size_t i = 0; i < points; i++) { const float x = part(&l), y = part(&l), z = part(&l); PUSH(&m, at, v3(side * x, side * y, kind & 2 ? 0.f : side * z)); }
    for (size_t i = 0; i < faces; i++) {
        const uint32_t a = byte(&l) % (uint32_t)points, b = byte(&l) % (uint32_t)points, c = byte(&l) % (uint32_t)points;
        PUSH(&m, t, ((Tri){{a, b, c}}));
        PUSH(&m, mat, (uint32_t)(i * 3 / faces));
        const V3 up = cross(sub(at.p[b], at.p[a]), sub(at.p[c], at.p[a]));
        for (int k = 0; k < 3; k++) PUSH(&m, way, len(up) > 0.f ? unit(up) : v3(0.f, 0.f, 1.f));
    }
    Mesh a = mesh_of_tris(&m, at, t);
    mesh_set(&m, &a, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    mesh_set(&m, &a, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    mesh_set(&m, &a, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    BodyOf b = review_asset(&m, "SM_One", &a, MATS, 3, NULL, (Text){"", 0});
    for (int i = 0; i < 3; i++) {
        Material x = material_plain();
        x.color = v3(.2f * (float)(i + 1), .3f, .1f);
        material_ready(&m, &x, 1);
        PUSH(&m, b.looks, x);
    }
    View v = eye_view();
    v.turn = 180.f * part(&l);
    v.tilt = 80.f * part(&l);
    v.lens = 90.f + 60.f * part(&l);
    v.fill = .8f;
    const SeeCam cam = see_around(&m, b.mesh->at.p, b.mesh->at.n, &v, (size_t[2]){W, H});
    const SeeSeen seen = see_seen(&m, b.mesh, &cam, (size_t[2]){W, H}, NULL, 1);
    // The picture: what the model covers and a ground, both from the text; the outline the model's, or a box, with pieces from the text.
    PlateOf plate = {.w = W, .h = H, .by = 1.f};
    CutOf cut = {.w = W, .h = H, .how = "colour"};
    uint8_t is[2][3];
    for (int i = 0; i < 2; i++) for (int k = 0; k < 3; k++) is[i][k] = byte(&l);
    const uint8_t loud = 1 + byte(&l) % 32;
    uint32_t s = how * 77u + 1u;
    for (size_t i = 0; i < W * H; i++) {
        const bool box = i % W > 12 && i % W < 50 && i / W > 9 && i / W < 44, on = how & 1 ? box : seen.tri.p[i] != SEE_NONE;
        s = s * 1664525u + 1013904223u;
        const uint8_t by = (uint8_t)((s >> 8) % loud), other = i % 37 ? 0 : byte(&l);
        Rgba q = {{0, 0, 0, 255}};
        for (int k = 0; k < 3; k++) q.c[k] = (uint8_t)(is[on][k] + by + (how & 2 ? i / W : 0) + other);
        PUSH(&m, plate.px, q);
        PUSH(&m, cut.mask, on != (other > 200));
    }
    const Flags doubt = differ_cut(&m, &plate, &cut, 1);
    SeeLight lit;
    const PhotoStage stage = photo_stage(&m, &b, b.mesh, &plate, &cut, &cam.eye, (float[4]){0.f, 0.f, W, H}, (size_t[2]){W, H}, true, &lit, false, 1);
    BesideShot shot[2];
    shot[0] = (BesideShot){.g = &stage.g, .cut = &cut, .doubt = &doubt, .box = {0.f, 0.f, 1.f, 1.f}, .wide = (float)W / (float)H, .open = how & 4, .held = how & 8};
    shot[0].cam = (PhotoCam){.aim = {.turn = v.turn + 9.f, .tilt = v.tilt, .size = .8f, .at = {.5f, .5f}, .deep = .3f}, .reach = side};
    shot[1] = shot[0];
    const BesideForm f = differ_form(&m, &b, b.mesh, shot, how & 16 ? 2 : 1, 1);
    for (size_t i = 0; i < f.all.n; i++) {
        const BesideFault *x = &f.all.p[i];
        if (!x->text || !*x->text || !x->key || x->shot > 1) give_up("a fault without words");
        fuzz_look(x->text, strlen(x->text));
        if (x->guess) fuzz_look(x->guess, strlen(x->guess));
        if (!isfinite(x->off) || !isfinite(len(x->at))) give_up("a fault that is nowhere");
    }
    LOOK(f.unseen);
    LOOK(f.either);
    if (f.all.n) {
        const SeeSeen then = see_seen(&m, &f.then, &cam, (size_t[2]){W, H}, NULL, 1);
        for (size_t i = 0; i < then.tri.n; i++) if (then.tri.p[i] != SEE_NONE && AT(f.from, then.tri.p[i]) >= b.mesh->corners.n / 3) give_up("a triangle that comes from none");
        const BesideLit one = {&stage, &then, how & 32};
        const BesidePaint paint = differ_paint(&m, &b, b.mesh, &one, 1);
        for (size_t i = 0; i < paint.off.n; i++) fuzz_look(paint.off.p[i], strlen(paint.off.p[i]));
        ApartGround g = stage.g;
        Flags on = {0};
        for (size_t i = 0; i < then.tri.n; i++) PUSH(&m, on, then.tri.p[i] != SEE_NONE);
        differ_mend(&g, &on);
    }
    mem_close(&m);
    return 0;
}
