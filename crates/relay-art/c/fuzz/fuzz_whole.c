// Of what lies on the shelf (fuzz_kept.c has the first kinds): a finished asset, and the pictures of a tile. The first byte says which. What is changed at random is now and
// then one that is well, as the part itself writes it.
#include "built/built.h"
#include "file/png.h"
#include "fuzz/fuzz.h"
enum { SIDE = 8 };
/// Two faces of a square, with the layers a finished one has.
static Mesh square(Mem *m) {
    V3s at = {0};
    Tris tris = {0};
    for (int i = 0; i < 4; i++) PUSH(m, at, v3((float)(i % 2), (float)(i / 2), 0.f));
    PUSH(m, tris, (Tri){{0, 1, 3}});
    PUSH(m, tris, (Tri){{0, 3, 2}});
    Mesh o = mesh_of_tris(m, at, tris);
    Data part = {.kind = OF_U32}, mat = {.kind = OF_U32}, uv = {.kind = OF_V2}, n = {.kind = OF_V3};
    for (int i = 0; i < 2; i++) { PUSH(m, part.u32, 0); PUSH(m, mat.u32, 0); }
    for (size_t i = 0; i < 6; i++) { V3 p = at.p[o.corners.p[i]]; PUSH(m, uv.v2, (V2){{p.c[0], p.c[1]}}); PUSH(m, n.v3, v3(0.f, 0.f, 1.f)); }
    mesh_set(m, &o, "part", BY_FACE, &part);
    mesh_set(m, &o, "mat", BY_FACE, &mat);
    mesh_set(m, &o, "uv", BY_CORNER, &uv);
    mesh_set(m, &o, "normal", BY_CORNER, &n);
    return o;
}
/// What is done with a finished one, which takes its layers for what they are named, and its faces by threes.
static void used(Mem *m, const Mesh *x) {
    const Data *uv = NULL, *part = NULL;
    for (size_t i = 0; i < x->layers.n; i++) { const Layer *l = &x->layers.p[i]; if (!strcmp(l->name, "uv")) uv = &l->data; if (!strcmp(l->name, "part")) part = &l->data; }
    for (size_t f = 0; f < faces_of(x); f++) for (size_t k = 0; k < 3; k++) { const V3 *q = &AT(x->at, x->corners.p[f * 3 + k]); fuzz_look(q, sizeof *q); if (uv) fuzz_look(&uv->v2.p[f * 3 + k], sizeof(V2)); if (part) fuzz_look(&part->u32.p[f], 4); }
    (void)built_looks(m, x);
}
/// A picture as it goes out is as it lay there: who shows it looks at it then.
static void drawn(Mem *m, const Bytes *png) { Png o; Wrong w; if (png_read(m, png->p, png->n, true, &o, &w)) LOOK(o.px); }
static Bytes some(Mem *m, const char *s) { Bytes b = {0}; bytes_put(m, &b, s, strlen(s)); return b; }
static Bytes picture(Mem *m) {
    uint8_t px[SIDE * SIDE * 3];
    for (size_t i = 0; i < sizeof px; i++) px[i] = (uint8_t)(i * 7);
    Bytes o = {0}; Wrong w;
    if (!png_write(m, &(PngAsk){.wide = SIDE, .high = SIDE, .kind = PNG_RGB, .bits = 8}, px, sizeof px, &o, &w)) give_up(w.why);
    return o;
}
static Maps maps(Mem *m) {
    Maps o = {.size = SIDE, .material = "Clay", .green = GREEN_GODOT, .said = {.size = SIDE, .pieces = 1, .coverage = 50.f}};
    PUSH(m, o.files, ((Pic){.is = 0, .png = picture(m)}));
    PUSH(m, o.said.notes, "a note");
    PUSH(m, o.said.unpainted, "Wood");
    return o;
}
static Built finished(Mem *m) {
    Built o = {.name = "SM_A", .mesh = square(m), .glb = some(m, "glTF"), .painted = true, .maps = maps(m), .told = true, .report = {.points = 4, .faces = 2, .tris = 2, .edges = 5, .open = 4, .area = 1.}};
    PUSH(m, o.looks, ((BuiltLook){"open", "it is open", "close it", 1}));
    PUSH(m, o.mats, "Clay");
    PUSH(m, o.collision, square(m));
    PUSH(m, o.notes, "a note");
    PUSH(m, o.maps.others, maps(m));
    PUSH(m, o.far, ((BuiltFar){.tris = 1, .glb = some(m, "glTF")}));
    return o;
}
/// One of its layers of another kind, or of another thing each, or its faces of other than three corners, now and then: lengths and all as they would be then.
static void other(Mem *m, Mesh *x, unsigned seed) {
    Layer *l = &AT(x->layers, seed % x->layers.n);
    if (seed >> 3 & 1) {
        Layers kept = {0};
        for (size_t i = 0; i < x->layers.n; i++) if (AT(x->layers, i).by != BY_FACE) PUSH(m, kept, AT(x->layers, i));
        x->layers = kept;
        x->from = (Ids){0};
        for (uint32_t i = 0; i <= x->corners.n; i += 1 + (seed >> 4 & 1)) PUSH(m, x->from, i);
        return;
    }
    l->by = (seed >> 4) % 3;
    const size_t n = mesh_len(x, l->by);
    l->data = (Data){.kind = (seed >> 6) % 5};
    for (size_t i = 0; i < n; i++) switch (l->data.kind) { case OF_F32: PUSH(m, l->data.f32, 1.f); break; case OF_V2: PUSH(m, l->data.v2, (V2){{0}}); break; case OF_V3: PUSH(m, l->data.v3, (V3){{0}}); break; case OF_RGBA8: PUSH(m, l->data.rgba, (Rgba){{0}}); break; default: PUSH(m, l->data.u32, 1); }
}
static void well(Mem *m, uint8_t which, unsigned seed, Bytes *to) {
    if (which) { const Maps x = maps(m); built_maps_write(m, to, &x); return; }
    Built b = finished(m);
    if (seed & 1) other(m, seed & 2 ? &b.mesh : b.collision.p, seed >> 2);
    built_write(m, to, &b);
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const uint8_t which = (uint8_t)(seed / 61 % 2);
        bytes_put(&m, &b, &which, 1);
        well(&m, which, seed / 122, &b);
        if (b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
static void look_maps(Mem *m, const Maps *o) { for (size_t i = 0; i < o->files.n; i++) { LOOK(o->files.p[i].png); drawn(m, &o->files.p[i].png); } for (size_t i = 0; i < o->said.notes.n; i++) fuzz_look(o->said.notes.p[i], strlen(o->said.notes.p[i])); }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem m;
    mem_open(&m);
    Built b;
    Maps x;
    const RStuffs none = {0};
    if (p[0] % 2) { if (built_maps_back(&m, p + 1, n - 1, &x)) look_maps(&m, &x); }
    else if (built_back(&m, p + 1, n - 1, &none, 1, &b)) {
        LOOK(b.mesh.at); LOOK(b.mesh.from); LOOK(b.mesh.corners); LOOK(b.glb);
        look_maps(&m, &b.maps);
        for (size_t i = 0; i < b.maps.others.n; i++) look_maps(&m, &b.maps.others.p[i]);
        used(&m, &b.mesh);
        for (size_t i = 0; i < b.collision.n; i++) used(&m, &b.collision.p[i]);
        for (size_t i = 0; i < b.looks.n; i++) { const BuiltLook *l = &b.looks.p[i]; fuzz_look(l->check, strlen(l->check)); fuzz_look(l->message, strlen(l->message)); fuzz_look(l->fix, strlen(l->fix)); }
        for (size_t i = 0; i < b.mats.n; i++) fuzz_look(b.mats.p[i], strlen(b.mats.p[i]));
    }
    mem_close(&m);
    return 0;
}
