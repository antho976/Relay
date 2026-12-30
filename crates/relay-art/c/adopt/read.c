// A model from outside read whole, and its look at any place of it. See adopt.h.
#include "adopt/in.h"
#include "model/npz.h"

AdoptMarks adopt_marks(const char *path) {
    AdoptMarks o;
    uint32_t h = 2166136261u;
    for (const char *c = path; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    for (int k = 0; k < 4; k++) snprintf(o.is[k], sizeof o.is[k], "own%08x%.1s", h, k ? &"xyz"[k - 1] : "");
    return o;
}
Box3 adopt_box(const AdoptFile *f) { return f->box; }
AdoptLook adopt_look(const AdoptFile *f) { return f->look; }

typedef struct { const Picture *of; bool light; const AdoptSteps *is; float by[2][3]; } Had;
LIST(Had, Hads);
/// One picture is made ready once, whichever materials show it.
static AdoptLaid laid(Mem *m, const AdoptFile *f, const Materials *all, const MatLaid *l, size_t which, bool light, Hads *had, unsigned threads) {
    AdoptLaid o = {0};
    if (!l->of || !l->of->wide || !l->of->high) return o;
    memcpy(o.by, l->by, sizeof o.by);
    for (size_t i = 0; i < had->n && !o.of; i++) if (had->p[i].of == l->of && had->p[i].light == light) o.of = had->p[i].is;
    if (o.of) return o;
    Mem own;
    mem_open(&own);
    Flags uses = {0};
    bool one = true;
    for (size_t i = 0; i < all->n; i++) {
        const MatLaid *maps[] = {&all->p[i].color_map, &all->p[i].orm_map, &all->p[i].normal_map, &all->p[i].emit_map};
        const bool is = maps[which]->of == l->of;
        one &= !is || !memcmp(maps[which]->by, l->by, sizeof l->by);
        PUSH(&own, uses, is);
    }
    const AdoptUses how = {.mesh = one ? &f->mesh : NULL, .uv = &f->uv, .mat = &f->mat, .by = l->by, .uses = &uses};
    o.of = adopt_steps(m, l->of, light, &how, threads);
    mem_close(&own);
    PUSH(m, *had, (Had){.of = l->of, .light = light, .is = o.of});
    return o;
}
static V3 sound(V3 c, float top) { for (int k = 0; k < 3; k++) c.c[k] = isfinite(c.c[k]) ? withinf(c.c[k], 0.f, top) : 0.f; return c; }
static float held(float x, float or) { return isfinite(x) ? withinf(x, 0.f, 1.f) : or; }
static const AdoptFile *refused(Mem *own, Mem *m, Why *why, const char *is) { *why = ask_say(m, "%s", is); mem_close(own); return NULL; }
/// Room for what is found at the first asking.
void adopt_lamp(Mem *m, AdoptFile *f) {
    f->lock = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *f->lock);
    if (pthread_mutex_init(f->lock, NULL)) give_up("no lock to be had");
    f->found = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *f->found);
    *f->found = false;
    f->light = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *f->light);
    *f->light = (AdoptLight){0};
}
const AdoptFile *adopt_read(Mem *m, const void *file, size_t n, const char *name, unsigned threads, Why *why) {
    size_t cap = 0;
    AdoptFile *f = mem_grow(m, NULL, &cap, 1, sizeof *f);
    *f = (AdoptFile){.mem = m};
    if (adopt_is_card(file, n)) return adopt_card(m, file, n, threads, f, why) ? f : NULL;
    Mem own;
    mem_open(&own);
    DrawModel body = {0};
    const DrawModel *is = &body;
    Look look = {0};
    Notes notes = {0};
    const char *no = NULL;
    // numpy's arrays: read as the .glb they would have been.
    if (import_is_npz(file, n)) {
        Bytes glb;
        if ((*why = import_npz(m, file, n, &f->coded, &glb))) { mem_close(&own); return NULL; }
        file = glb.p;
        n = glb.n;
    }
    if (!viewed_read(&own, file, n, name, &body, &look, &notes, &no)) {
        // One with bones, or an .fbx: as it stands at rest.
        ShownFigure fig = {0};
        const char *no2 = NULL;
        if (!shown_file(&own, file, n, name, threads, &fig, &no2)) return refused(&own, m, why, n >= 4 && !memcmp(file, "glTF", 4) && !no2 ? no : no2);
        is = fig.whole;
        look = fig.look;
    }
    const Mesh *mesh = &is->mesh;
    const size_t faces = faces_of(mesh);
    if (!faces || mesh->corners.n != faces * 3) return refused(&own, m, why, "it has no triangles");
    const Layer *at = mesh_layer(mesh, "normal"), *uv = mesh_layer(mesh, "uv"), *mat = mesh_layer(mesh, "mat"), *color = mesh_layer(mesh, "color");
    // Only what is somewhere: a point that is no number takes its faces along.
    Tris tris = {0};
    for (size_t t = 0; t < faces; t++) {
        bool whole_ = true;
        for (size_t k = 0; k < 9; k++) { const float x = AT(mesh->at, AT(mesh->corners, t * 3 + k / 3)).c[k % 3]; whole_ &= isfinite(x) && fabsf(x) < 1e6f; }
        if (!whole_) continue;
        Tri v;
        for (size_t k = 0; k < 3; k++) {
            const size_t c = t * 3 + k;
            v.v[k] = AT(mesh->corners, c);
            const V3 w = at && at->by == BY_CORNER && at->data.kind == OF_V3 ? unit(AT(at->data.v3, c)) : unit(face_way(mesh, t));
            PUSH(m, f->normal, isfinite(dot(w, w)) ? w : v3(0.f, 0.f, 1.f));
            const V2 q = uv && uv->by == BY_CORNER && uv->data.kind == OF_V2 ? AT(uv->data.v2, c) : (V2){{0.f, 0.f}};
            PUSH(m, f->uv, isfinite(q.c[0]) && isfinite(q.c[1]) ? q : (V2){{0.f, 0.f}});
            const Rgba x = color && color->by == BY_CORNER && color->data.kind == OF_RGBA8 ? AT(color->data.rgba, c) : (Rgba){{255, 255, 255, 255}};
            f->tinted |= x.c[0] != 255 || x.c[1] != 255 || x.c[2] != 255;
            PUSH(m, f->tint, x);
        }
        PUSH(&own, tris, v);
        PUSH(m, f->mat, mat && mat->by == BY_FACE && mat->data.kind == OF_U32 ? AT(mat->data.u32, t) : 0);
    }
    if (!tris.n) return refused(&own, m, why, "it has no triangle that is anywhere");
    V3s points = {0};
    for (size_t i = 0; i < mesh->at.n; i++) { V3 p = mesh->at.p[i]; for (int k = 0; k < 3; k++) if (!isfinite(p.c[k]) || fabsf(p.c[k]) >= 1e6f) p = v3(0.f, 0.f, 0.f); PUSH(&own, points, p); }
    f->mesh = mesh_of_tris(m, points, tris);
    f->box = (Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    for (size_t c = 0; c < f->mesh.corners.n; c++) { const V3 p = AT(f->mesh.at, f->mesh.corners.p[c]); f->box.lo = lower(f->box.lo, p); f->box.hi = upper(f->box.hi, p); }
    if (!(len(sub(f->box.hi, f->box.lo)) > 1e-9f)) return refused(&own, m, why, "all of it lies in one point");
    f->tree = bvh_new(m, mesh_tri3s(&own, f->mesh.at, f->mesh.corners), threads);
    material_linear(&f->linear);
    LookKit kit;
    look_kit(&kit, &own, NULL, threads);
    LookMats mats = look_of(&kit, &look, is->mats.p, is->mats.n, &notes);
    LookReliefs reliefs = {0};
    for (size_t i = 0; i < mats.n; i++) PUSH(&own, reliefs, &mats.p[i].mat.normal_map);
    look_by_tangents(&own, file, n, reliefs);
    Materials all = {0};
    Hads had = {0};
    for (size_t i = 0; i < mats.n; i++) PUSH(&own, all, mats.p[i].mat);
    for (size_t i = 0; i < all.n; i++) {
        const Material *a = &all.p[i];
        AdoptMat o = {.name = ask_say(m, "%s", a->name), .color = sound(a->color, 1.f), .emit = sound(a->emit, 100.f), .rough = held(a->rough, .5f), .metal = held(a->metal, 0.f), .bump = isfinite(a->bump) ? a->bump : 1.f, .holes = a->holes != HOLES_NONE};
        o.color_map = laid(m, f, &all, &a->color_map, 0, true, &had, threads);
        o.orm_map = laid(m, f, &all, &a->orm_map, 1, false, &had, threads);
        o.normal_map = laid(m, f, &all, &a->normal_map, 2, false, &had, threads);
        o.emit_map = laid(m, f, &all, &a->emit_map, 3, true, &had, threads);
        PUSH(m, f->mats, o);
    }
    if (!f->mats.n) PUSH(m, f->mats, (AdoptMat){.name = "", .color = v3(.5f, .5f, .5f), .rough = .6f});
    for (size_t t = 0; t < f->mat.n; t++) if (f->mat.p[t] >= f->mats.n) f->mat.p[t] = 0;
    // Its mean, by how large each face is.
    double sum[5] = {0.}, area = 0.;
    const size_t step = faces_of(&f->mesh) / 20000 + 1;
    for (size_t t = 0; t < faces_of(&f->mesh); t += step) {
        const AdoptSpot s = {(uint32_t)t, {1.f / 3.f, 1.f / 3.f, 1.f / 3.f}, 1.f};
        const double by = (double)len(face_way(&f->mesh, t));
        const V3 c = adopt_color(f, &s, 0.f, 0.f), r = adopt_orm(f, &s, 0.f);
        for (int k = 0; k < 3; k++) sum[k] += by * (double)c.c[k];
        sum[3] += by * (double)r.c[0]; sum[4] += by * (double)r.c[1]; area += by;
    }
    if (area > 0.) { f->look.color = v3((float)(sum[0] / area), (float)(sum[1] / area), (float)(sum[2] / area)); f->look.rough = (float)(sum[3] / area); f->look.metal = (float)(sum[4] / area); }
    else f->look = (AdoptLook){.color = f->mats.p[0].color, .rough = f->mats.p[0].rough, .metal = f->mats.p[0].metal};
    for (size_t i = 0; i < f->mats.n; i++) {
        const AdoptMat *a = &f->mats.p[i];
        f->look.pictured |= a->color_map.of != NULL; f->look.bumped |= a->normal_map.of != NULL; f->look.rough_pictured |= a->orm_map.of != NULL; f->look.holes |= a->holes;
        f->look.glows |= a->emit.c[0] + a->emit.c[1] + a->emit.c[2] > 0.f;
    }
    
    f->look.boned = !is->thing;
    adopt_lamp(m, f);
    mem_close(&own);
    return f;
}

// ---- at a place
void adopt_spot(const AdoptFile *f, V3 raw, float own, V3 out, AdoptSpot *to) {
    const V3 d = sub(f->box.hi, f->box.lo);
    const float size = len(d);
    V3 p;
    for (int k = 0; k < 3; k++) p.c[k] = f->box.lo.c[k] + (isfinite(raw.c[k]) ? raw.c[k] : 0.f) * d.c[k];
    Near n;
    *to = (AdoptSpot){0};
    if (!(own > .02f) || !bvh_nearest(&f->tree, add(p, mul(out, size * 2e-4f)), size, &n)) return;
    const Tri3 t = AT(f->tree.tris, n.tri);
    const V3 a = t.p[0], b = t.p[1], c = t.p[2], w = cross(sub(b, a), sub(c, a));
    const float l = dot(w, w);
    to->tri = n.tri;
    to->w[0] = 1.f;
    if (l > 1e-30f) {
        to->w[1] = withinf(dot(cross(sub(n.at, a), sub(c, a)), w) / l, 0.f, 1.f);
        to->w[2] = withinf(dot(cross(sub(b, a), sub(n.at, a)), w) / l, 0.f, 1.f - to->w[1]);
        to->w[0] = 1.f - to->w[1] - to->w[2];
    }
    // A cut runs from rim to rim through what was inside: that is no skin of the file's either.
    to->is = leastf(own, 1.f - withinf((len(sub(n.at, p)) / size - .004f) / .008f, 0.f, 1.f));
}
static V2 uv_at(const AdoptFile *f, const AdoptSpot *s) {
    V2 o = {{0.f, 0.f}};
    for (size_t k = 0; k < 3; k++) for (int c = 0; c < 2; c++) o.c[c] += AT(f->uv, (size_t)s->tri * 3 + k).c[c] * s->w[k];
    return o;
}
/// How many times a picture is to be halved so that one of its pixels is about as wide as `foot`.
static float halvings(const AdoptFile *f, uint32_t t, const AdoptLaid *a, float foot) {
    const V2 p = AT(f->uv, (size_t)t * 3), q = AT(f->uv, (size_t)t * 3 + 1), r = AT(f->uv, (size_t)t * 3 + 2);
    const AdoptPic *full = &AT(a->of->of, 0);
    const float flat = fabsf((q.c[0] - p.c[0]) * (r.c[1] - p.c[1]) - (r.c[0] - p.c[0]) * (q.c[1] - p.c[1])) * fabsf(a->by[0][0] * a->by[1][1] - a->by[0][1] * a->by[1][0]) * (float)full->wide * (float)full->high;
    const float area = len(face_way(&f->mesh, t));
    if (!(foot > 0.f) || !(area > 0.f) || !(flat > 0.f)) return 0.f;
    return withinf(.5f * log2f(flat / area) + log2f(foot), 0.f, 20.f);
}
static void picture_at(const AdoptFile *f, const AdoptSpot *s, const AdoptLaid *a, float foot, float out[4]) {
    const V2 t = uv_at(f, s);
    const float u = t.c[0], v = 1.f - t.c[1], more = (1.f - s->is) * 5.f;               // where it is no skin of the file's, only what is about there
    adopt_look_at(a->of, &f->linear, a->by[0][0] * u + a->by[0][1] * v + a->by[0][2], a->by[1][0] * u + a->by[1][1] * v + a->by[1][2], halvings(f, s->tri, a, foot) + more, out);
}
static const AdoptMat *mat_at(const AdoptFile *f, const AdoptSpot *s) { return &AT(f->mats, AT(f->mat, s->tri)); }
V3 adopt_out(const AdoptFile *f, const AdoptSpot *s) {
    V3 o = v3(0.f, 0.f, 0.f);
    for (size_t k = 0; k < 3; k++) o = add(o, mul(AT(f->normal, (size_t)s->tri * 3 + k), s->w[k]));
    return unit(o);
}
V3 adopt_color(const AdoptFile *f, const AdoptSpot *s, float foot, float flat) {
    if (!(s->is > 0.f)) return f->look.color;
    const AdoptMat *a = mat_at(f, s);
    V3 c = a->color;
    float q[4];
    if (a->color_map.of) { picture_at(f, s, &a->color_map, foot, q); for (int k = 0; k < 3; k++) c.c[k] *= q[k]; }
    if (f->tinted) for (int k = 0; k < 3; k++) { float x = 0.f; for (size_t j = 0; j < 3; j++) { const uint8_t t = AT(f->tint, (size_t)s->tri * 3 + j).c[k]; x += (f->coded ? SPOT(f->linear.t, t) : (float)t / 255.f) * s->w[j]; } c.c[k] *= x; }
    if (flat > 0.f && f->light && f->light->share > 0.f) {
        // Brighter or darker, its hue as it is; nothing under a fifth nor over five times what it was.
        const float was = .2126f * c.c[0] + .7152f * c.c[1] + .0722f * c.c[2], by = expf(-withinf(adopt_shade(f, s, adopt_out(f, s)) * flat, -1.6f, 1.6f));
        const float now = withinf((was + .02f) * by - .02f, was * .2f, was * 5.f);   // near black, one step of a picture's noise would be a red or a blue speck
        if (was > 1e-6f) c = mul(c, now / was);
    }
    for (int k = 0; k < 3; k++) c.c[k] = withinf(c.c[k], 0.f, 1.f);
    return c;
}
V3 adopt_glow(const AdoptFile *f, const AdoptSpot *s, float foot) {
    if (!(s->is > 0.f)) return v3(0.f, 0.f, 0.f);
    const AdoptMat *a = mat_at(f, s);
    V3 c = a->emit;
    float q[4];
    if (a->emit_map.of) { picture_at(f, s, &a->emit_map, foot, q); for (int k = 0; k < 3; k++) c.c[k] *= q[k]; }
    return mul(c, s->is);
}
float adopt_there(const AdoptFile *f, const AdoptSpot *s, float foot) {
    if (!(s->is > 0.f)) return 0.f;
    float q[4] = {1.f, 1.f, 1.f, 1.f};
    const AdoptMat *a = mat_at(f, s);
    if (a->color_map.of) picture_at(f, s, &a->color_map, foot, q);
    return withinf(q[3], 0.f, 1.f);
}
V3 adopt_orm(const AdoptFile *f, const AdoptSpot *s, float foot) {
    if (!(s->is > 0.f)) return v3(f->look.rough, f->look.metal, 1.f);
    const AdoptMat *a = mat_at(f, s);
    float q[4] = {1.f, 1.f, 1.f, 1.f};
    if (a->orm_map.of) picture_at(f, s, &a->orm_map, foot, q);
    return v3(a->rough * q[1], a->metal * q[2], q[0]);
}
V3 adopt_lean(const AdoptFile *f, const AdoptSpot *s, float foot) {
    const V3 none = v3(0.f, 0.f, 0.f);
    if (!(s->is > 0.f)) return none;
    const AdoptMat *a = mat_at(f, s);
    if (!a->normal_map.of) return none;
    float q[4];
    picture_at(f, s, &a->normal_map, foot, q);
    const float x = (q[0] * 2.f - 1.f) * a->bump, y = (q[1] * 2.f - 1.f) * a->bump, z = mostf(q[2] * 2.f - 1.f, .2f);
    // The ways u and v run on its face, stood upright on its own skin.
    const size_t c = (size_t)s->tri * 3;
    const Tri3 t = AT(f->tree.tris, s->tri);
    const V3 e = sub(t.p[1], t.p[0]), g = sub(t.p[2], t.p[0]), n = adopt_out(f, s);
    const V2 p = AT(f->uv, c), r = AT(f->uv, c + 1), w = AT(f->uv, c + 2);
    const float du = r.c[0] - p.c[0], dv = r.c[1] - p.c[1], eu = w.c[0] - p.c[0], ev = w.c[1] - p.c[1], det = du * ev - eu * dv;
    if (!(fabsf(det) > 1e-20f)) return none;
    V3 along = mul(sub(mul(e, ev), mul(g, dv)), det < 0.f ? -1.f : 1.f);
    along = unit(sub(along, mul(n, dot(n, along))));
    const V3 up = mul(cross(n, along), det < 0.f ? -1.f : 1.f);
    return mul(add(mul(along, x), mul(up, y)), s->is / z);
}

// ---- several
typedef struct { const char *path; Mem mem; const AdoptFile *is; Why why; char key[17]; } Kept;
LIST(Kept *, Kepts);
struct Adopts { Mem *m; AdoptBytes bytes; void *of; unsigned threads; pthread_mutex_t lock; Kepts all; };
Adopts *adopt_open(Mem *m, AdoptBytes bytes, void *of, unsigned threads) {
    Adopts *a = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *a);
    *a = (Adopts){.m = m, .bytes = bytes, .of = of, .threads = threads};
    if (pthread_mutex_init(&a->lock, NULL)) give_up("no lock to be had");
    return a;
}
void adopt_close(Adopts *a) {
    if (!a) return;
    for (size_t i = 0; i < a->all.n; i++) { if (a->all.p[i]->is) pthread_mutex_destroy(a->all.p[i]->is->lock); mem_close(&a->all.p[i]->mem); }
    pthread_mutex_destroy(&a->lock);
}
const AdoptFile *adopt_find(Adopts *a, const char *path, Why *why) {
    *why = NULL;
    if (!a) return NULL;
    pthread_mutex_lock(&a->lock);
    Kept *k = NULL;
    for (size_t i = 0; i < a->all.n && !k; i++) if (!strcmp(a->all.p[i]->path, path)) k = a->all.p[i];
    const void *p;
    size_t n;
    uint8_t key[32];
    if (!k && a->bytes(a->of, path, &p, &n, key)) {
        k = mem_grow(a->m, NULL, &(size_t){0}, 1, sizeof *k);
        *k = (Kept){0};
        mem_open(&k->mem);
        k->path = ask_say(&k->mem, "%s", path);
        const char *name = strrchr(path, '/');
        k->is = adopt_read(&k->mem, p, n, name ? name + 1 : path, a->threads, &k->why);
        PUSH(a->m, a->all, k);
    }
    if (k) *why = k->why;
    pthread_mutex_unlock(&a->lock);
    return k ? k->is : NULL;
}
bool adopt_key(Adopts *a, const char *path, char hex[17]) {
    const void *p;
    size_t n;
    uint8_t key[32];
    hex[0] = 0;
    if (!a || !a->bytes(a->of, path, &p, &n, key)) return false;
    for (int i = 0; i < 8; i++) snprintf(hex + i * 2, 3, "%02x", key[i]);
    return true;
}

// ---- for body.c, whose words for a shape are not those of a picture
const Mesh *adopt_mesh(const AdoptFile *f);
const char *adopt_only(Mem *m, const AdoptFile *f, const char *name, Flags *keep);
const Mesh *adopt_mesh(const AdoptFile *f) { return &f->mesh; }
const char *adopt_only(Mem *m, const AdoptFile *f, const char *name, Flags *keep) {
    Bytes all = {0};
    bool any = false;
    for (size_t i = 0; i < f->mats.n; i++) { any |= !strcmp(f->mats.p[i].name, name); bytes_put(m, &all, ", ", i ? 2 : 0); bytes_put(m, &all, f->mats.p[i].name, strlen(f->mats.p[i].name)); }
    PUSH(m, all, 0);
    if (!any) return ask_say(m, "it has no material %s; it has %s", name, (const char *)all.p);
    for (size_t t = 0; t < f->mat.n; t++) PUSH(m, *keep, !strcmp(AT(f->mats, f->mat.p[t]).name, name));
    return NULL;
}
