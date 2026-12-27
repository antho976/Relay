// A figure without what stands for its strands in a game, and joined to it. Of src/groom/cards.rs and Figure::with_faces of src/rig/make.rs.
#include "groom/cards.h"
#include "groom/in.h"
#include <strings.h>

Figure groom_faces(Mem *m, const Figure *f, Flags keep) {
    Figure o = *f;
    Mem own;
    mem_open(&own);
    // Which point each was, carried through as a corner layer of its own.
    Mesh mesh = f->mesh;
    mesh.layers = (Layers){0};
    for (size_t i = 0; i < f->mesh.layers.n; i++) PUSH(&own, mesh.layers, AT(f->mesh.layers, i));
    Data was = {.kind = OF_U32, .u32 = f->mesh.corners};
    mesh_set(&own, &mesh, "was", BY_CORNER, &was);
    o.mesh = mesh_keep(m, &mesh, keep);
    Ids to = {0};
    SIZED(&own, to, f->mesh.at.n);
    FILL(to, UINT32_MAX);
    o.skin = (Hangs){0};
    SIZED(m, o.skin, o.mesh.at.n);
    const Layer *l = mesh_layer(&o.mesh, "was");
    for (size_t c = 0; l && c < o.mesh.corners.n; c++) {
        const uint32_t v = AT(o.mesh.corners, c), w = AT(l->data.u32, c);
        AT(to, w) = v;
        AT(o.skin, v) = AT(f->skin, w);
    }
    size_t left = 0;
    for (size_t i = 0; i < o.mesh.layers.n; i++) if (strcmp(AT(o.mesh.layers, i).name, "was")) { AT(o.mesh.layers, left) = AT(o.mesh.layers, i); left++; }
    o.mesh.layers.n = left;
    o.morphs = (Morphs){0};
    for (size_t i = 0; i < f->morphs.n; i++) {
        const Morph *from = &AT(f->morphs, i);
        Morph one = {.name = from->name};
        for (size_t k = 0; k < from->moves.n; k++) { const Move *d = &AT(from->moves, k); if (AT(to, d->v) != UINT32_MAX) PUSH(m, one.moves, (Move){AT(to, d->v), d->by}); }
        PUSH(m, o.morphs, one);
    }
    o.loose = 0;
    mem_close(&own);
    return o;
}
static bool is_hairy(const Figure *f, const char *mat) {
    for (size_t i = 0; i < f->hairy.n; i++) if (!strcmp(AT(f->hairy, i), mat)) return true;
    return false;
}
Figure groom_in_strands(Mem *m, const Figure *f) {
    const Layer *mat = mesh_layer(&f->mesh, "mat");
    bool any = false;
    for (size_t i = 0; i < f->mats.n; i++) any |= is_hairy(f, AT(f->mats, i));
    if (!any || !mat || mat->data.kind != OF_U32) return *f;
    Mem own;
    mem_open(&own);
    Flags keep = {0};
    SIZED(&own, keep, faces_of(&f->mesh));
    for (size_t t = 0; t < keep.n; t++) AT(keep, t) = !is_hairy(f, AT(f->mats, AT(mat->data.u32, t)));
    Figure o = groom_faces(m, f, keep);
    mem_close(&own);
    return o;
}
/// A material a file is given that has only a name (gltf::plain_material).
static Json json_of(Mem *m, JsonOut *o) {
    Json out;
    JsonWrong w;
    if (!json_read(m, o->to.p, o->to.n, &out, &w)) give_up(w.why);
    return out;
}
static Json plain_material(Mem *m, const char *name) {
    const char *const SHEETS[5] = {"leaves", "leaf", "grass", "fern", "reed"};
    JsonOut o = json_out(m, false);
    json_open(&o, '{');
    json_key(&o, "name");
    json_say(&o, name);
    // A leaf is one sheet, seen from both its sides.
    bool sheet = false;
    for (int w = 0; w < 5; w++) for (const char *at = name; *at && !sheet; at++) sheet = !strncasecmp(at, SHEETS[w], strlen(SHEETS[w]));
    if (sheet) {
        json_key(&o, "doubleSided");
        json_word(&o, "true");
    }
    json_close(&o, '}');
    return json_of(m, &o);
}
static void one_onto(Mem *m, const GroomCards *c, const GroomPiece *p, Figure *f) {
    const bool known = f->look.materials.n == f->mats.n;
    const size_t had = f->mats.n;
    groom_piece_onto(m, p, f, c->mat);
    if (f->mats.n == had) return;
    Jsons materials = {0};
    Words hairy = {0};
    for (size_t i = 0; i < had; i++) PUSH(m, materials, known ? AT(f->look.materials, i) : plain_material(m, AT(f->mats, i)));
    PUSH(m, materials, c->said);
    for (size_t i = 0; i < f->hairy.n; i++) PUSH(m, hairy, AT(f->hairy, i));
    PUSH(m, hairy, c->mat);
    f->look.materials = materials;
    f->hairy = hairy;
}
void groom_cards_onto(Mem *m, const GroomCards *c, Figure *f, Figure *lods, size_t n) {
    for (size_t i = 0; i < c->lods.n && i <= n; i++) one_onto(m, c, &AT(c->lods, i), i ? &lods[i - 1] : f);
}
bool groom_said(Mem *m, const Figure *f, float mb, Json *out) {
    if (!f->grooms.n) return false;
    JsonOut o = json_out(m, false);
    json_open(&o, '{');
    json_key(&o, "of");
    json_open(&o, '[');
    for (size_t i = 0; i < f->grooms.n; i++) {
        const Groom *g = AT(f->grooms, i);
        json_open(&o, '{');
        json_key(&o, "kind");
        json_say(&o, g->kind);
        json_key(&o, "strands");
        json_whole(&o, g->roots.n);
        json_key(&o, "guides");
        json_whole(&o, g->free.n);
        json_close(&o, '}');
    }
    json_close(&o, ']');
    const Layer *mat = mesh_layer(&f->mesh, "mat");
    size_t tris = 0;
    if (mat && mat->data.kind == OF_U32) for (size_t t = 0; t < mat->data.u32.n; t++) { const uint32_t s = AT(mat->data.u32, t); tris += s < f->mats.n && is_hairy(f, AT(f->mats, s)); }
    json_key(&o, "game_tris");
    json_whole(&o, tris);
    json_key(&o, "memory_mb");
    json_real32(&o, roundf(mb * 100.f) / 100.f);
    json_close(&o, '}');
    *out = json_of(m, &o);
    return true;
}
