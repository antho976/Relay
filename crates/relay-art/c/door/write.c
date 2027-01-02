// A still thing as its .glb: its mesh as it is, no point moved and none put together, with its pictures, what each material is beyond them, what is
// collided with and named places on it.
#include "make/in.h"
#include "door/door.h"

/// What is said of its materials, by the recipe's own material(..), so that every option of it is one here and is told of in the same words.
static const char *stuffs_of(Door *d, RStuffs *out) {
    Text line = {0};
    *out = (RStuffs){0};
    if (!jot_word(jot_get(d->req, "materials"), &line) || !line.n) return NULL;
    StarRules rules = star_rules();
    rules.file = "door";
    CallStore said;
    CallWrong w = {0};
    if (!call_run(d->m, &rules, line.p, line.n, &((MakeTool *)d->tool)->help, &said, &w)) { if (w.fix.is) d->fix = make_word(d->m, w.fix.v); return make_word(d->m, w.message); }
    *out = said.stuffs;
    return NULL;
}
const char *door_dressed(Door *d, const Bytes *bare, Bytes *out) {
    RStuffs worn;
    const char *why = stuffs_of(d, &worn);
    *out = *bare;
    for (size_t i = 0; i < worn.n; i++) AT(worn, i).dyed |= jot_yes(jot_get(d->req, "dyed"));
    if (!why && worn.n) stuff_dressed(d->m, bare->p, bare->n, &worn, &make_stuffs, out);
    return why;
}
const char *door_write(Door *d, Bytes *glb) {
    Mem *m = d->m;
    Mesh mesh = d->in.p[0].mesh;
    const DoorNames names = door_names(d, "mats");
    RStuffs worn;
    const char *why = stuffs_of(d, &worn), *name = "SM_Door";
    if (why) return why;
    Text t;
    if (jot_word(jot_get(d->req, "name"), &t) && t.n) name = make_word(m, t);
    if (!mesh_layer(&mesh, "normal")) (void)mesh_give(m, &mesh, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = door_ways_of(m, &mesh, door_real(d, "sharp", 50.), d->threads)});
    if (!mesh_layer(&mesh, "mat")) { Ids l = {0}; SIZED(m, l, faces_of(&mesh)); FILL(l, 0); (void)mesh_give(m, &mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = l}); }
    // Colours by point, for a file that is made to be looked at: no engine is to be handed them.
    const ImportArray *c = door_array(m, &d->in.p[0], "c", mesh.at.n, 1, 3, &why);
    if (why) return why;
    if (c) {
        Rgbas l = {0};
        SIZED(m, l, mesh.corners.n);
        for (size_t i = 0; i < l.n; i++) {
            Rgba *q = &AT(l, i);
            q->c[3] = 255;
            for (size_t k = 0; k < 3; k++) { const double x = within(import_at(c, AT(mesh.corners, i), 0, k) / (c->kind == 'f' ? 1. : 255.), 0., 1.); q->c[k] = (uint8_t)(255. * (x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4)) + 0.5); }
        }
        for (size_t i = 0; i < worn.n; i++) AT(worn, i).dyed = true;
        (void)mesh_give(m, &mesh, "color", BY_CORNER, &(Data){.kind = OF_RGBA8, .rgba = l});
    }
    const Layer *uv = mesh_layer(&mesh, "uv");
    if (uv) {
        const Tangents way = finish_tangents(m, &mesh, uv->data.v2);
        V3s along = {0};
        Floats side = {0};
        SIZED(m, along, way.n); SIZED(m, side, way.n);
        for (size_t i = 0; i < way.n; i++) { along.p[i] = v3(way.p[i].c[0], way.p[i].c[1], way.p[i].c[2]); side.p[i] = way.p[i].c[3]; }
        (void)mesh_give(m, &mesh, "tangent", BY_CORNER, &(Data){.kind = OF_V3, .v3 = along});
        (void)mesh_give(m, &mesh, "tangent_w", BY_CORNER, &(Data){.kind = OF_F32, .f32 = side});
    }
    Words mats = {0};
    for (size_t i = 0; i < names.n; i++) PUSH(m, mats, names.p[i]);
    if (!mats.n) PUSH(m, mats, "M");
    DoorPics pics;
    if ((why = door_pics(d, mats.n, &pics))) return why;
    Maps maps = {0};
    bool any = false;
    for (size_t i = 0; i < pics.n; i++) {
        static const PicIs IS[DOOR_PICS] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW, PIC_CLEAR};
        const DoorPic *p = &pics.p[i];
        if (!p->any) continue;
        if (!uv) return make_say(m, "%s has pictures, and the mesh has no uv for them to lie by: unwrap it first", mats.p[i]);
        Maps one = {.size = p->size, .material = mats.p[i], .out = OUT_GLB};
        for (size_t k = 0; k < DOOR_PICS; k++) if (p->file[k].n) PUSH(m, one.files, (Pic){IS[k], p->file[k]});
        if (any) PUSH(m, maps.others, one); else maps = one;
        any = true;
    }
    // What it is collided with: v and f of all the pieces one after another, and how many each has.
    Meshes hulls = {0};
    for (size_t i = 1; i < d->in.n; i++) {
        const char *no;
        const ImportArray *each = NULL, *v = NULL, *f = NULL;
        for (size_t k = 0; k < d->in.p[i].all.n; k++) { const ImportArray *a = &d->in.p[i].all.p[k]; if (!strcmp(a->name, "each")) each = a; else if (!strcmp(a->name, "v")) v = a; else if (!strcmp(a->name, "f")) f = a; }
        if (!each) continue;
        if (!v || !f || each->each * each->deep != 2 || !(v = door_array(m, &d->in.p[i], "v", v->rows, 1, 3, &no)) || !(f = door_array(m, &d->in.p[i], "f", f->rows, 1, 3, &no))) return "what it is collided with is v (n, 3), f (m, 3) and each (pieces, 2)";
        size_t pv = 0, pf = 0;
        for (size_t k = 0; k < each->rows; k++) {
            const size_t nv = place(import_at(each, k, 0, 0)), nf = place(each->deep == 2 ? import_at(each, k, 1, 0) : import_at(each, k, 0, 1));
            if (nv > v->rows - pv || nf > f->rows - pf || !nv || !nf) return make_say(m, "each[%zu] says more points or triangles than there are", k);
            V3s at = {0};
            Tris tris = {0};
            for (size_t j = 0; j < nv; j++) { V3 p; for (size_t c = 0; c < 3; c++) { p.c[c] = (float)import_at(v, pv + j, 0, c); if (!(fabsf(p.c[c]) < 1e9f)) return make_say(m, "piece %zu it is collided with has a point that is no number", k); } PUSH(m, at, p); }
            for (size_t j = 0; j < nf; j++) { Tri x; for (size_t c = 0; c < 3; c++) { const double q = import_at(f, pf + j, 0, c) - (double)pv; if (!(q >= 0. && q < (double)nv)) return make_say(m, "piece %zu it is collided with has a triangle of points that are not its own", k); x.v[c] = (uint32_t)q; } PUSH(m, tris, x); }
            PUSH(m, hulls, mesh_of_tris(m, at, tris));
            pv += nv; pf += nf;
        }
    }
    RSockets places = {0};
    const Tree *s = jot_get(d->req, "sockets");
    for (size_t i = 0; s->kind == JSON_OBJECT && i < s->n; i++) {
        RSocket o = {.name = s->p[i].key};
        const Tree *is = s->p[i].is, *at = is->kind == JSON_LIST && is->n == 2 ? jot_at(is, 0) : is, *rot = at == is ? jot_null(m) : jot_at(is, 1);
        for (size_t k = 0; k < 3; k++) if (!jot_f64(jot_at(at, k), &o.at.c[k]) || (!jot_none(rot) && !jot_f64(jot_at(rot, k), &o.rot.c[k]))) return make_say(m, "sockets: %.*s is a place (x, y, z), or that and its turn in degrees, ((x, y, z), (rx, ry, rz))", (int)o.name.n, o.name.p);
        PUSH(m, places, o);
    }
    Why bad = NULL;
    *glb = make_glb(m, name, &mesh, mats, &hulls, any ? &maps : NULL, &worn, &places, &bad);
    return bad;
}

/// What a .glb says of itself; `*long_`: how many bytes that takes in it. NULL with `*why`.
static Tree *said_in(Mem *m, const Bytes *glb, uint32_t *long_, const char **why) {
    JsonWrong w;
    *why = "a .glb without a beginning";
    if (glb->n < 20) return NULL;
    memcpy(long_, SPAN(*glb, 12, 4), 4);
    Tree *doc = jot_read(m, (Text){(const char *)SPAN(*glb, 20, *long_), *long_}, &w);
    *why = doc ? NULL : "a .glb that says nothing";
    return doc;
}
/// The same file with `doc` in the place of what it said in `n` bytes.
static Bytes said_anew(Mem *m, const Bytes *glb, const Tree *doc, uint32_t n) {
    const Text said = jot_text(m, doc, false);
    const size_t rest = 20 + (size_t)n, long_ = (said.n + 3) / 4 * 4;
    Bytes out = {0};
    bytes_put(m, &out, SPAN(*glb, 0, 8), 8);
    bytes_u32(m, &out, (uint32_t)(20 + long_ + glb->n - rest));
    bytes_u32(m, &out, (uint32_t)long_);
    bytes_put(m, &out, SPAN(*glb, 16, 4), 4);
    bytes_put(m, &out, said.p, said.n);
    for (size_t i = said.n; i < long_; i++) PUSH(m, out, ' ');
    bytes_put(m, &out, SPAN(*glb, rest, glb->n - rest), glb->n - rest);
    return out;
}
const char *door_faded(Door *d, Bytes *glb) {
    Mem *m = d->m;
    const DoorNames soft = door_names(d, "fades");
    if (!soft.n) return NULL;
    uint32_t n = 0;
    const char *why;
    Tree *doc = said_in(m, glb, &n, &why), *mats = doc ? jot_there(doc, "materials") : NULL;
    if (why) return why;
    for (size_t i = 0; mats && i < mats->n; i++) for (size_t k = 0; k < soft.n; k++) if (jot_is(jot_get(mats->p[i].is, "name"), soft.p[k])) jot_set(m, mats->p[i].is, "alphaMode", jot_words(m, jot_t("BLEND")));
    *glb = said_anew(m, glb, doc, n);
    return NULL;
}

/// What stands for its hairs, the primitives of the materials that `apart` names, as a mesh and a node of its own at the end of the file: whoever draws
/// the hairs themselves leaves that node out. Every number that was in the file stays what it was.
const char *door_parted(Door *d, Bytes *glb) {
    Mem *m = d->m;
    const DoorNames hair = door_names(d, "apart");
    if (!hair.n) return NULL;
    uint32_t n = 0;
    const char *why;
    Tree *doc = said_in(m, glb, &n, &why);
    if (!doc) return why;
    Tree *meshes = jot_there(doc, "meshes"), *nodes = jot_there(doc, "nodes"), *all = jot_there(doc, "scenes");
    if (!meshes || !nodes || !all || !meshes->n || !nodes->n || !all->n) return NULL;
    // The first node with a mesh is the thing itself.
    size_t at = 0;
    uint64_t of = 0;
    while (at < nodes->n && !jot_u64(jot_get(jot_at(nodes, at), "mesh"), &of)) at++;
    if (at == nodes->n || of >= meshes->n) return NULL;
    Tree *mesh = meshes->p[of].is, *stay = jot_list(m), *go = jot_list(m);
    const Tree *had = jot_get(mesh, "primitives"), *mats = jot_get(doc, "materials");
    for (size_t i = 0; i < had->n; i++) {
        uint64_t k;
        bool is = false;
        const Tree *one = jot_at(had, i);
        if (jot_u64(jot_get(one, "material"), &k)) for (size_t h = 0; h < hair.n; h++) is |= jot_is(jot_get(jot_at(mats, (size_t)k), "name"), hair.p[h]);
        // A shape of the face moves them by the node they are of.
        if (is && !jot_none(jot_get(one, "targets"))) return NULL;
        jot_push(m, is ? go : stay, jot_copy(m, one));
    }
    Tree *roots = jot_there(all->p[0].is, "nodes");
    if (!go->n || !stay->n || !roots) return NULL;
    Text own;
    const char *name = jot_fmt(m, "%s_Strips", jot_word(jot_get(mesh, "name"), &own) ? jot_word_of(m, own) : "Hair");
    Tree *strips = jot_object(m), *node = jot_object(m), *extras = jot_object(m), *relay = jot_object(m);
    jot_set(m, relay, "strips", jot_bool(m, true));
    jot_set(m, extras, "relay", relay);
    jot_set(m, strips, "name", jot_words(m, jot_t(name)));
    jot_set(m, strips, "primitives", go);
    jot_set(m, node, "name", jot_words(m, jot_t(name)));
    jot_set(m, node, "mesh", jot_whole(m, (int64_t)meshes->n));
    if (!jot_none(jot_get(jot_at(nodes, at), "skin"))) jot_set(m, node, "skin", jot_copy(m, jot_get(jot_at(nodes, at), "skin")));
    jot_set(m, node, "extras", extras);
    jot_set(m, mesh, "primitives", stay);
    jot_push(m, roots, jot_whole(m, (int64_t)nodes->n));
    jot_push(m, meshes, strips);
    jot_push(m, nodes, node);
    *glb = said_anew(m, glb, doc, n);
    return NULL;
}
