// A finished asset as its .glb: src/gltf.rs `write_glb` and `Maps::put`, dressed with what its materials are (src/tex/stuff.rs).
#include "make/in.h"

static GlbMesh plain(const Mesh *m) {
    GlbMesh o = {.at = (const float (*)[3])(const void *)m->at.p, .corner = m->corners.p, .many = m->at.n, .n = m->corners.n};
    return o;
}
/// A layer's values, where it is of the kind meant.
static const void *of(const Mesh *m, const char *name, uint32_t kind) {
    const Layer *l = mesh_layer(m, name);
    if (!l || l->data.kind != kind) return NULL;
    if (data_len(&l->data) != mesh_len(m, l->by)) give_up("a layer that is not as long as its mesh");
    return l->data.f32.p;
}
static void put(Mem *m, const Maps *of, GlbMaps *to) {
    static const PicIs IS[MAP_KINDS] = {[MAP_COLOR] = PIC_COLOR, [MAP_NORMAL] = PIC_NORMAL, [MAP_ORM] = PIC_ORM, [MAP_GLOW] = PIC_GLOW, [MAP_GRAIN] = PIC_GRAIN, [MAP_CLEAR] = PIC_CLEAR};
    (void)m;
    *to = (GlbMaps){.material = of->material, .within = of->out == OUT_GLB || of->out == OUT_BOTH, .over = of->over, .grained = of->grained, .metres = of->metres, .strength = of->strength};
    for (int k = 0; k < MAP_KINDS; k++) { const Bytes *b = sheet_pic(of, IS[k]); if (b) { to->file[k].p = b->p; to->file[k].n = b->n; } }
}
Bytes make_glb(Mem *m, const char *name, const Mesh *mesh, Words mats, const Meshes *collision, const Maps *maps, const RStuffs *worn, const RSockets *sockets, Why *why) {
    Mem own;
    mem_open(&own);
    LIST(GlbMesh, GlbMeshes);
    LIST(GlbMaps, GlbMapss);
    GlbMeshes hulls = {0};
    GlbMapss pics = {0};
    GlbAsk ask = {.name = name, .mesh = plain(mesh), .mats = mats.p, .n_mats = mats.n};
    GlbMesh *g = &ask.mesh;
    g->normal = of(mesh, "normal", OF_V3);
    g->uv = of(mesh, "uv", OF_V2);
    g->uv2 = of(mesh, "uv2", OF_V2);
    g->tangent = of(mesh, "tangent", OF_V3);
    g->tangent_w = of(mesh, "tangent_w", OF_F32);
    g->color = of(mesh, "color", OF_RGBA8);
    g->mat = of(mesh, "mat", OF_U32);
    g->part = of(mesh, "part", OF_U32);
    // What its material moves by the marks of its points keeps them, painted or not.
    bool marked = false;
    for (size_t i = 0; worn && i < worn->n; i++) marked |= worn->p[i].swims != NULL;
    for (size_t i = 0; collision && i < collision->n; i++) PUSH(&own, hulls, plain(&collision->p[i]));
    for (size_t i = 0; maps && i < 1 + maps->others.n; i++) { GlbMaps x; put(&own, i ? &maps->others.p[i - 1] : maps, &x); x.marked = marked; PUSH(&own, pics, x); }
    ask.collision = hulls.p; ask.n_collision = hulls.n;
    ask.maps = pics.p; ask.n_maps = pics.n;
    LIST(GlbSocket, GlbSockets);
    GlbSockets marks = {0};
    for (size_t i = 0; sockets && i < sockets->n; i++) {
        const RSocket *o = &sockets->p[i]; GlbSocket x = {.name = make_say(&own, "%.*s", (int)o->name.n, o->name.p)};
        // About x, then y, then z, as xf_at has it.
        double c[3], n[3];
        for (int k = 0; k < 3; k++) { const double a = o->rot.c[k] * (3.14159265358979323846264338327950288 / 360.); c[k] = cos(a); n[k] = sin(a); x.at[k] = (float)o->at.c[k]; }
        x.turn[0] = (float)(n[0] * c[1] * c[2] - c[0] * n[1] * n[2]); x.turn[1] = (float)(c[0] * n[1] * c[2] + n[0] * c[1] * n[2]);
        x.turn[2] = (float)(c[0] * c[1] * n[2] - n[0] * n[1] * c[2]); x.turn[3] = (float)(c[0] * c[1] * c[2] + n[0] * n[1] * n[2]);
        PUSH(&own, marks, x);
    }
    ask.sockets = marks.p; ask.n_sockets = marks.n;
    // A place's assets are held as files all at once: each is as large as it is, and what it was put together from is let go of.
    Bytes bare = {0}, whole = {0}, out = {0};
    Wrong w = {{0}};
    if (!glb_write(&own, &ask, GLB_GAME, &bare, &w)) *why = make_say(m, "%s", w.why);
    else {
        if (worn && worn->n) stuff_dressed(&own, bare.p, bare.n, worn, &make_stuffs, &whole); else whole = bare;
        mem_hand(m, &own, whole.p);
        out = whole;
    }
    mem_close(&own);
    return out;
}
