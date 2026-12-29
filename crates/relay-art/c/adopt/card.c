// A picture alone taken in, a poster or what a screen shows: the plainest model there is of it, two triangles. See adopt_read.
#include "adopt/in.h"

bool adopt_is_card(const void *file, size_t n) {
    const uint8_t *p = file;
    return (n >= 4 && !memcmp(p, "\x89PNG", 4)) || (n >= 3 && !memcmp(p, "\xff\xd8\xff", 3)) || (n >= 12 && !memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WEBP", 4));
}
bool adopt_card(Mem *m, const void *file, size_t n, unsigned threads, AdoptFile *f, Why *why) {
    static const float ASIS[2][3] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}};
    static const float FLAT[6][2] = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}};
    Mem own;
    mem_open(&own);
    Picture px;
    const char *no = NULL;
    if (!look_picture(&own, file, n, &px, &no)) { *why = ask_say(m, "%s", no ? no : "it cannot be read"); mem_close(&own); return false; }
    if (!px.wide || !px.high) { *why = "a picture of no size"; mem_close(&own); return false; }
    const float w = withinf((float)px.wide / (float)px.high, 1e-3f, 1e3f);
    V3s at = {0};
    Tris tris = {0};
    PUSH(&own, at, v3(0.f, 0.f, 0.f)); PUSH(&own, at, v3(w, 0.f, 0.f)); PUSH(&own, at, v3(w, 0.f, 1.f)); PUSH(&own, at, v3(0.f, 0.f, 1.f));
    PUSH(&own, tris, ((Tri){{0, 1, 2}})); PUSH(&own, tris, ((Tri){{0, 2, 3}}));
    for (size_t k = 0; k < 6; k++) { PUSH(m, f->normal, v3(0.f, -1.f, 0.f)); PUSH(m, f->uv, ((V2){{FLAT[k][0], FLAT[k][1]}})); PUSH(m, f->tint, ((Rgba){{255, 255, 255, 255}})); }
    for (size_t k = 0; k < 2; k++) PUSH(m, f->mat, 0);
    f->mesh = mesh_of_tris(m, at, tris);
    f->box = (Box3){v3(0.f, 0.f, 0.f), v3(w, 0.f, 1.f)};
    f->tree = bvh_new(m, mesh_tri3s(&own, f->mesh.at, f->mesh.corners), threads);
    material_linear(&f->linear);
    const AdoptUses all = {0};
    AdoptMat o = {.name = "", .color = v3(1.f, 1.f, 1.f), .emit = v3(1.f, 1.f, 1.f), .rough = .5f, .bump = 1.f};
    o.color_map.of = adopt_steps(m, &px, true, &all, threads);
    memcpy(o.color_map.by, ASIS, sizeof ASIS);
    o.emit_map = o.color_map;
    PUSH(m, f->mats, o);
    // Its mean is its smallest.
    float mean[4];
    adopt_look_at(o.color_map.of, &f->linear, .5f, .5f, 32.f, mean);
    f->look = (AdoptLook){.color = v3(mean[0], mean[1], mean[2]), .rough = o.rough, .pictured = true};
    adopt_lamp(m, f);
    mem_close(&own);
    return true;
}
