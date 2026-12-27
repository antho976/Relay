// run: car pickup truck
// run: motorbike armoured rowboat
// run: ship hovercraft spaceship
// run: spoilt
// Every vehicle by itself: drawn, wrecked, made into meshes, its clips and its paint, with a sum of all of it for the two compilers
// to agree on; and what nobody ought to ask for.
#include <stdio.h>
#include "vehicle/craft.h"
#include "vehicle/vehicle.h"

static uint64_t sum = 0;
static size_t bad = 0, tris = 0;
static void add_up(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 0x100000001B3u; }
/// Every other triangle, or as many as are wanted of them.
static bool halved(void *of, Mem *mem, const Mesh *m, size_t want, Mesh *out) {
    if (!of) return false;
    Flags keep = {0};
    SIZED(mem, keep, faces_of(m));
    for (size_t i = 0; i < keep.n; i++) AT(keep, i) = i < want;
    *out = mesh_keep(mem, m, keep);
    return true;
}
static RLayers made(void *of, Mem *mem, const char *name, const VehicleLook *l) {
    (void)of;
    RLayers v = {0};
    if (l->scale > 0. && strcmp(name, "rope")) PUSH(mem, v, ((RLayer){.fill = l->wear, .like = {true, recipe_words(name)}}));
    return v;
}
static int grain(const char *name) { return !strcmp(name, "none") ? 0 : !strcmp(name, "rust") ? 7 : -1; }

static void told_of(Text kind, RVehicleState state, uint64_t seed, uint32_t many, bool thin) {
    Mem m;
    mem_open(&m);
    RVehicleSpec s = {.kind = kind, .wrecked = state == VEHICLE_STATE_WRECKED, .seed = seed, .tris = many, .look = {.state = state, .pixels = 1024}};
    RSpan span = {.file = recipe_words("a.star"), .line = 1, .col = 2};
    Craft *b = vehicle_built(&m, &s);
    for (size_t i = 0; i <= vehicle_parts(b); i++) {
        Mesh mesh = {0};
        const char *wrong = vehicle_mesh(&m, b, i, halved, thin ? &m : NULL, &mesh);
        if (wrong) { if (i < vehicle_parts(b) && vehicle_part(b, i, kind, state).tris) bad++; continue; }
        if (mesh_wrong(&mesh)) { bad++; continue; }
        const Shell *of = &AT(b->parts, i)->s;
        for (size_t k = 0; k < of->p.n; k++) for (int c = 0; c < 3; c++) if (!isfinite(AT(of->p, k).c[c]) || !isfinite(AT(of->n, k).c[c])) bad++;
        tris += faces_of(&mesh);
        add_up(mesh.at.p, mesh.at.n * sizeof(V3));
        VehiclePart p = vehicle_part(b, i, kind, state);
        add_up(p.mat, strlen(p.mat));
    }
    RClipRecipes clips = vehicle_clips(&m, b, kind, span);
    VehicleMats mats = {NULL, made, grain};
    RTexture t = vehicle_texture(&m, b, &s, span, &mats);
    Text said = recipe_debug(&m, recipe_way_RClipRecipes(), &clips), paint = recipe_debug(&m, recipe_way_RTexture(), &t);
    add_up(said.p, said.n);
    add_up(paint.p, paint.n);
    // A recipe of one asset that is this, moved, and one that is not.
    RSolid is = {.is = SOLID_MODEL}, moved = {.is = SOLID_MOVED};
    ROp op = {.is = OP_VEHICLE, .vehicle = {.of = s, .part = 1}};
    is.model = &op;
    moved.moved.of = (RShape){.is = SHAPE_SOLID, .solid = &is};
    RPart part = {.shape = {.is = SHAPE_SOLID, .solid = &moved}, .span = span};
    RAssetRecipe assets[2] = {{.parts = {&part, 1, 1}}, {.parts = {0}}};
    RRecipe r = {.assets = {assets, 2, 2}};
    RStuffs all = {0};
    vehicle_settle(&m, &r, &all, &mats);
    if (!assets[0].texture || assets[1].texture || all.n < 2) bad++;
    Text stuffs = recipe_debug(&m, recipe_way_RStuffs(), &all);
    add_up(stuffs.p, stuffs.n);
    mem_close(&m);
}
int main(int n, char **words) {
    // A run's words come as one.
    char *w = n > 1 ? words[1] : (char[]){"rowboat"};
    if (!strcmp(w, "spoilt")) {
        told_of(recipe_words("no such"), VEHICLE_STATE_WRECKED, UINT64_MAX, 0, false);
        told_of((Text){NULL, 0}, VEHICLE_STATE_DIRTY, 0, UINT32_MAX, true);
        told_of(recipe_words("rowboat"), VEHICLE_STATE_WRECKED, 1u << 31, UINT32_MAX, true);
        Mem m;
        mem_open(&m);
        Craft *b = vehicle_drawn(&m, recipe_words("rowboat"), 1.);
        Mesh out;
        if (!vehicle_mesh(&m, b, SIZE_MAX, halved, NULL, &out) || vehicle_kind(recipe_words("")) || !vehicle_kind(recipe_words("lorry"))) bad++;
        // Drawn far coarser and finer than it ever is.
        for (double coarse = 0.3; coarse < 40.; coarse *= 5.) for (int i = 0; i < 2; i++) tris += craft_tris(vehicle_drawn(&m, recipe_words(i ? "motorbike" : "car"), coarse));
        mem_close(&m);
    } else for (int i = 1; i < n; i++) {
        told_of(recipe_words(words[i]), VEHICLE_STATE_CLEAN, 1, 24000, true);
        told_of(recipe_words(words[i]), VEHICLE_STATE_DIRTY, 5, 9000, false);
        told_of(recipe_words(words[i]), VEHICLE_STATE_WRECKED, 3, 20000, true);
    }
    printf("%zu triangles, %zu bad, %016llx\n", tris, bad, (unsigned long long)sum);
    return bad != 0;
}
