// src/rig/fbx.rs: `.fbx` files (Blender, Unreal, Mixamo, a motion tool), read by ufbx. What leaves relay-art is `.glb`.
#include "fig/fig.h"
#include "file/json.h"
#include "other/ufbx_code.h"

enum { MOST_FRAMES = 18000 };            // most frames a clip is read with: ten minutes at 30
static void *more(void *of, size_t size) { size_t cap = 0; return mem_grow(of, NULL, &cap, size, 1); }
static void *longer(void *of, void *old, size_t was, size_t size) { (void)was; return mem_grow(of, old, &was, size, 1); }
static void left(void *of, void *p, size_t size) { (void)of; (void)p; (void)size; }

static Xf xf(const ufbx_matrix *m) { return (Xf){{{m->m00, m->m01, m->m02, m->m03}, {m->m10, m->m11, m->m12, m->m13}, {m->m20, m->m21, m->m22, m->m23}}}; }
static Xf placed(const ufbx_transform *t) {
    double x = t->rotation.x, y = t->rotation.y, z = t->rotation.z, w = t->rotation.w;
    double r[3][3] = {
        {1. - 2. * (y * y + z * z), 2. * (x * y - z * w), 2. * (x * z + y * w)},
        {2. * (x * y + z * w), 1. - 2. * (x * x + z * z), 2. * (y * z - x * w)},
        {2. * (x * z - y * w), 2. * (y * z + x * w), 1. - 2. * (x * x + y * y)},
    };
    Xf o;
    for (int i = 0; i < 3; i++) { for (int k = 0; k < 3; k++) o.m[i][k] = r[i][k] * t->scale.v[k]; o.m[i][3] = t->translation.v[i]; }
    return o;
}
static V3 small(ufbx_vec3 v) { return v3((float)v.x, (float)v.y, (float)v.z); }
static const char *named(Mem *m, ufbx_string s) { size_t cap = 0; char *t = mem_grow(m, NULL, &cap, s.length + 1, 1); copy(t, s.data, s.length); return t; }
static uint8_t byte_of(double x) { double b = within(x, 0., 1.) * 255. + 0.5; return b >= 255. ? 255 : b > 0. ? (uint8_t)b : 0; }

typedef struct { Mem *m; const ufbx_scene *scene; Raw raw; Ats index; bool odd; const char *why; } In;       // index: where each node is in `raw`; odd: it moves a point it has not
static size_t of_node(const In *in, const ufbx_node *n) { return AT(in->index, n->typed_id); }

static void nodes_of(In *in) {
    const ufbx_scene *s = in->scene;
    SIZED(in->m, in->index, s->nodes.count);
    FILL(in->index, NO_BONE);
    for (size_t i = 0; i < s->nodes.count; i++) {
        const ufbx_node *n = s->nodes.data[i];
        AT(in->index, n->typed_id) = in->raw.nodes.n;
        PUSH(in->m, in->raw.nodes, (RawNode){.name = named(in->m, n->name), .parent = n->parent ? of_node(in, n->parent) : NO_BONE, .world = xf(&n->node_to_world), .joint = n->bone != NULL});
    }
}
/// The picture in the file that a part of a material shows, as a texture of a .glb; UINT32_MAX for none. `beside`: it has one, but as a file of its own or of a kind no .glb takes.
static uint32_t picture_of(In *in, const ufbx_material_map *of, Ids *at, bool *beside) {
    static const uint8_t PNG[] = {0x89, 'P', 'N', 'G'}, JPEG[] = {0xFF, 0xD8, 0xFF};
    Mem *m = in->m;
    const ufbx_texture *t = of->texture;
    if (!t || !of->texture_enabled) return UINT32_MAX;
    if (t->file_textures.count) t = t->file_textures.data[0];
    if (t->typed_id >= at->n) return UINT32_MAX;
    if (AT(*at, t->typed_id) != UINT32_MAX) return AT(*at, t->typed_id);
    const uint8_t *p = t->content.data;
    const bool png = t->content.size > 32 && !memcmp(p, PNG, sizeof PNG), jpeg = !png && t->content.size > 32 && !memcmp(p, JPEG, sizeof JPEG);
    if (!png && !jpeg) { *beside = true; return UINT32_MAX; }
    Bytes own = {0};
    Json said;
    JsonWrong wrong;
    bytes_put(m, &own, p, t->content.size);
    const char *one = rig_words(m, "{\"source\":%zu}", in->raw.look.images.n);
    if (!json_read(m, one, strlen(one), &said, &wrong)) give_up("a texture of our own words that cannot be read");
    PUSH(m, in->raw.look.images, (FileImage){png ? "image/png" : "image/jpeg", named(m, t->name), own});
    PUSH(m, in->raw.look.textures, said);
    return AT(*at, t->typed_id) = (uint32_t)in->raw.look.textures.n - 1;
}
static void shows(JsonOut *o, const char *key, uint32_t at) { json_key(o, key); json_open(o, '{'); json_key(o, "index"); json_whole(o, at); json_close(o, '}'); }
static void materials_of(In *in) {
    Mem *m = in->m;
    Ids at = {0};
    bool beside = false;
    SIZED(m, at, in->scene->textures.count);
    FILL(at, UINT32_MAX);
    for (size_t i = 0; i < in->scene->materials.count; i++) {
        const ufbx_material *x = in->scene->materials.data[i];
        const char *name = named(m, x->name);
        PUSH(m, in->raw.mats, name);
        ufbx_vec4 c = x->pbr.base_color.has_value ? x->pbr.base_color.value_vec4 : x->fbx.diffuse_color.value_vec4;
        const ufbx_material_map *const colors = x->pbr.base_color.texture ? &x->pbr.base_color : &x->fbx.diffuse_color, *const ways = x->pbr.normal_map.texture ? &x->pbr.normal_map : &x->fbx.normal_map;
        const uint32_t color = picture_of(in, colors, &at, &beside), way = picture_of(in, ways, &at, &beside);
        // Hair and leaves: the same picture says where there is any of it.
        const ufbx_texture *clear = x->pbr.opacity.texture ? x->pbr.opacity.texture : x->fbx.transparency_color.texture ? x->fbx.transparency_color.texture : x->fbx.transparency_factor.texture;
        if (color != UINT32_MAX) c = (ufbx_vec4){{{1., 1., 1., 1.}}};
        JsonOut o = json_out(m, false);
        json_open(&o, '{');
        json_key(&o, "name"); json_say(&o, name);
        json_key(&o, "pbrMetallicRoughness"); json_open(&o, '{');
        json_key(&o, "baseColorFactor"); json_open(&o, '['); json_real(&o, c.x); json_real(&o, c.y); json_real(&o, c.z); json_real(&o, 1.); json_close(&o, ']');
        if (color != UINT32_MAX) shows(&o, "baseColorTexture", color);
        json_key(&o, "metallicFactor"); json_real(&o, 0.);
        json_key(&o, "roughnessFactor"); json_real(&o, 0.7);
        json_close(&o, '}');
        if (way != UINT32_MAX) shows(&o, "normalTexture", way);
        if (color != UINT32_MAX && clear == colors->texture) { json_key(&o, "alphaMode"); json_say(&o, "MASK"); json_key(&o, "doubleSided"); json_word(&o, "true"); }
        json_close(&o, '}');
        Json said;
        JsonWrong wrong;
        if (!json_read(m, o.to.p, o.to.n, &said, &wrong)) give_up("a material of our own words that cannot be read");
        PUSH(m, in->raw.look.materials, said);
    }
    if (beside) PUSH(m, in->raw.notes, "a picture of it is not in the file and is not read: export it with its pictures inside (Blender: Path Mode Copy, and the box beside it), as .png or .jpg");
}
static void skin_of(In *in, const ufbx_skin_deformer *s, RawMesh *out, Xf *put) {
    Mem *m = in->m;
    bool first = true;
    for (size_t i = 0; i < s->clusters.count; i++) {
        const ufbx_skin_cluster *c = s->clusters.data[i];
        if (!c->bone_node) continue;
        RawNode *b = &AT(in->raw.nodes, of_node(in, c->bone_node));
        b->joint = true;
        if (!b->bound) { b->bind = xf(&c->bind_to_world); b->bound = true; }
        // The same for every bone of a skin: where the mesh stood when it was made.
        if (first) { Xf w = xf(&c->bind_to_world), g = xf(&c->geometry_to_bone); *put = xf_after(&w, &g); }
        first = false;
    }
    out->skinned = true;
    for (size_t v = 0; v < s->vertices.count; v++) {
        const ufbx_skin_vertex *x = &s->vertices.data[v];
        RawShares on = {0};
        for (size_t k = x->weight_begin; k < (size_t)x->weight_begin + x->num_weights && k < s->weights.count; k++) {
            const ufbx_skin_weight *w = &s->weights.data[k];
            const ufbx_node *b = w->cluster_index < s->clusters.count ? s->clusters.data[w->cluster_index]->bone_node : NULL;
            if (b) PUSH(m, on, (RawShare){of_node(in, b), (float)w->weight});
        }
        PUSH(m, out->skin, on);
    }
}
static void faces_in(In *in, const ufbx_node *node, const ufbx_mesh *mesh, const Xf *put, RawMesh *out) {
    Mem *m = in->m;
    double turn[3][3];
    xf_ways(put, turn);
    bool mirrored = xf_size(put) < 0.;
    Ids idx = {0};
    SIZED(m, idx, mesh->max_face_triangles * 3);
    for (size_t f = 0; f < mesh->faces.count; f++) {
        size_t n = ufbx_triangulate_face(idx.p, idx.n, mesh, mesh->faces.data[f]);
        // The node's own materials, where the mesh is shared by several nodes.
        size_t slot = f < mesh->face_material.count ? mesh->face_material.data[f] : SIZE_MAX;
        bool has = slot < node->materials.count;
        for (size_t i = 0; i < n * 3; i += 3) {
            uint32_t t[3] = {AT(idx, i), AT(idx, i + 1 + mirrored), AT(idx, i + 2 - mirrored)};
            Tri tri;
            for (int k = 0; k < 3; k++) tri.v[k] = mesh->vertex_indices.data[t[k]];
            PUSH(m, out->tris, tri);
            PUSH(m, out->mat, has ? node->materials.data[slot]->typed_id : 0);
            for (int k = 0; k < 3; k++) {
                V3 v = mesh->vertex_normal.exists ? small(ufbx_get_vertex_vec3(&mesh->vertex_normal, t[k])) : v3(0.f, 0.f, 0.f), o;
                for (int r = 0; r < 3; r++) o.c[r] = (float)(turn[r][0] * (double)v.c[0] + turn[r][1] * (double)v.c[1] + turn[r][2] * (double)v.c[2]);
                PUSH(m, out->normal, unit(o));
                V2 uv = {{0.f, 0.f}};
                if (mesh->vertex_uv.exists) { ufbx_vec2 u = ufbx_get_vertex_vec2(&mesh->vertex_uv, t[k]); uv = (V2){{(float)u.x, (float)u.y}}; }
                PUSH(m, out->uv, uv);
                if (mesh->vertex_color.exists) { ufbx_vec4 c = ufbx_get_vertex_vec4(&mesh->vertex_color, t[k]); PUSH(m, out->color, (Rgba){{byte_of(c.x), byte_of(c.y), byte_of(c.z), byte_of(c.w)}}); }
            }
        }
    }
}
static void morphs_of(In *in, const ufbx_mesh *mesh, const Xf *put, RawMesh *out) {
    Xf linear = *put;
    for (int r = 0; r < 3; r++) linear.m[r][3] = 0.;
    for (size_t i = 0; i < mesh->blend_deformers.count; i++) for (size_t k = 0; k < mesh->blend_deformers.data[i]->channels.count; k++) {
        const ufbx_blend_channel *c = mesh->blend_deformers.data[i]->channels.data[k];
        const ufbx_blend_shape *s = c->target_shape;
        if (!s) continue;
        Morph o = {.name = named(in->m, c->name)};
        for (size_t v = 0; v < s->offset_vertices.count && v < s->position_offsets.count; v++) {
            V3 by = xf_point(&linear, small(s->position_offsets.data[v]));
            if (!(len(by) > 1e-7f)) continue;
            if (s->offset_vertices.data[v] >= out->at.n) in->odd = true; else PUSH(in->m, o.moves, (Move){s->offset_vertices.data[v], by});
        }
        PUSH(in->m, out->morphs, o);
    }
}
static void meshes_of(In *in) {
    for (size_t i = 0; i < in->scene->nodes.count; i++) {
        const ufbx_node *node = in->scene->nodes.data[i];
        const ufbx_mesh *mesh = node->mesh;
        if (!mesh) continue;
        RawMesh out = {.node = of_node(in, node)};
        Xf put = xf(&node->geometry_to_world);
        if (mesh->skin_deformers.count) skin_of(in, mesh->skin_deformers.data[0], &out, &put);
        for (size_t v = 0; v < mesh->vertices.count; v++) PUSH(in->m, out.at, xf_point(&put, small(mesh->vertices.data[v])));
        while (out.skinned && out.skin.n < out.at.n) PUSH(in->m, out.skin, (RawShares){0});
        faces_in(in, node, mesh, &put, &out);
        morphs_of(in, mesh, &put, &out);
        PUSH(in->m, in->raw.meshes, out);
    }
}
static const char *shown(Mem *m, double x) {         // as `{}` writes it
    char t[REAL_ROOM];
    size_t n = real_text(x, t);
    if (n > 2 && t[n - 1] == '0' && t[n - 2] == '.') n -= 2;
    return rig_words(m, "%.*s", (int)n, t);
}
typedef struct { const In *in; const ufbx_anim_stack *s; double fps; RawClip *c; } Shown;
static void frames_of(void *of, size_t from, size_t to) {
    const Shown *x = of;
    const ufbx_scene *scene = x->in->scene;
    for (size_t f = from; f < to; f++) {
        RawXfs *w = &AT(x->c->worlds, f);
        double t = x->s->time_begin + (double)f / x->fps;
        for (size_t i = 0; i < scene->nodes.count; i++) {
            ufbx_transform l = ufbx_evaluate_transform(x->s->anim, scene->nodes.data[i], t);
            Xf here = placed(&l);
            size_t p = AT(x->in->raw.nodes, i).parent;
            AT(*w, i) = p == NO_BONE ? here : xf_after(&AT(*w, p), &here);
        }
    }
}
static void clips_of(In *in, unsigned threads) {
    Mem *m = in->m;
    const ufbx_scene *scene = in->scene;
    double rate = scene->settings.frames_per_second > 1. ? scene->settings.frames_per_second : 30.;
    double fps = fabs(rate - round(rate)) < 0.05 ? least(round(rate), 60.) : 30.;
    size_t stands = 0;
    for (size_t i = 0; i < scene->anim_stacks.count; i++) {
        const ufbx_anim_stack *s = scene->anim_stacks.data[i];
        double long_ = s->time_end - s->time_begin, r = round(long_ * fps);
        bool any = false;
        for (size_t k = 0; k < s->layers.count; k++) any |= s->layers.data[k]->anim_values.count > 0;
        if (!any || long_ <= 0.) continue;
        size_t count = r >= 18446744073709551616. ? 0 : (r > 0. ? (size_t)r : 0) + 1;
        const char *name = named(m, s->name);
        if (count > MOST_FRAMES) {
            PUSH(m, in->raw.notes, rig_words(m, "clip %s is %.0f s long and was cut at %s s", name, long_, shown(m, (double)MOST_FRAMES / fps)));
            count = MOST_FRAMES;
        }
        stands += count * (scene->nodes.count + scene->blend_channels.count / 16);
        if (stands > FIG_STANDS) { in->why = rig_words(m, FIG_LONG, scene->nodes.count, count); return; }
        // Blender writes `Armature|Walk`.
        const char *bar = strrchr(name, '|');
        RawClip c = {.name = bar ? bar + 1 : name, .fps = (float)fps};
        SIZED(m, c.worlds, count);
        for (size_t f = 0; f < count; f++) { AT(c.worlds, f) = (RawXfs){0}; SIZED(m, AT(c.worlds, f), scene->nodes.count); }
        Shown of = {in, s, fps, &c};
        share(count, 4, threads, frames_of, &of);
        for (size_t k = 0; k < scene->blend_channels.count; k++) {
            const ufbx_blend_channel *d = scene->blend_channels.data[k];
            RawMorph w = {.name = named(m, d->name)};
            bool moves = false;
            for (size_t f = 0; f < count; f++) {
                PUSH(m, w.by, (float)ufbx_evaluate_blend_weight(s->anim, d, s->time_begin + (double)f / fps));
                moves |= fabsf(AT(w.by, f)) > 1e-5f;
            }
            if (moves) PUSH(m, c.morphs, w);
        }
        PUSH(m, in->raw.clips, c);
    }
}
bool fig_fbx(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, Figure *out, const char **why) {
    // A list says how long it is, and room is made before a number of it is seen: no more than what is packed can hold, and a quarter of a gigabyte for all else.
    const size_t most_ = ((size_t)1 << 28) + (n < (size_t)1 << 23 ? n : (size_t)1 << 23) * 1032;
    ufbx_allocator_opts ours = {.allocator = {.alloc_fn = more, .realloc_fn = longer, .free_fn = left, .user = m}, .memory_limit = most_};
    ufbx_load_opts opts = {
        .temp_allocator = ours, .result_allocator = ours,
        .target_axes = ufbx_axes_right_handed_z_up,
        .target_unit_meters = 1.,
        .generate_missing_normals = true,
        .geometry_transform_handling = UFBX_GEOMETRY_TRANSFORM_HANDLING_HELPER_NODES,
        .inherit_mode_handling = UFBX_INHERIT_MODE_HANDLING_HELPER_NODES,
    };
    ufbx_error wrong = {0};
    In in = {.m = m, .scene = ufbx_load_memory(bytes, n, &opts, &wrong)};
    if (!in.scene) { *why = rig_words(m, "not a .glb and not an .fbx that can be read: %s", named(m, wrong.description)); return false; }
    nodes_of(&in);
    materials_of(&in);
    meshes_of(&in);
    // At one of these the Rust stops.
    if (in.odd) { *why = "a morph of a point it has not"; return false; }
    if (!in.raw.mats.n) { in.raw.look = (FileLook){0}; PUSH(m, in.raw.mats, "Default"); }
    clips_of(&in, threads);
    if (in.why) { *why = in.why; return false; }
    // A clip on its own names the bones it moves and nothing else.
    return !(*why = fig_of_raw(m, &in.raw, name, threads, out));
}
