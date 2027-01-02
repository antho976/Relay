// Arrays read and checked, the job, arrays to be written. See door.h.
#include "door/door.h"
#include <math.h>
#include <stdio.h>


// ---- arrays
const ImportArray *door_array(Mem *m, const DoorIn *of, const char *name, size_t rows, size_t deep, size_t each, const char **why) {
    *why = NULL;
    for (size_t i = 0; i < of->all.n; i++) {
        const ImportArray *a = &of->all.p[i];
        if (strcmp(a->name, name)) continue;
        if (a->rows == rows && a->deep == deep && a->each == each) return a;
        *why = deep > 1 ? jot_fmt(m, "%s: its array `%s` is (%zu, %zu, %zu), and it is to be (%zu, %zu, %zu)", of->file, name, a->rows, a->deep, a->each, rows, deep, each)
                        : jot_fmt(m, "%s: its array `%s` is (%zu, %zu), and it is to be (%zu, %zu)", of->file, name, a->rows, a->deep * a->each, rows, each);
        return NULL;
    }
    return NULL;
}
typedef struct { const ImportArray *a; float *to; Ids bad; } Floating;
enum { LOT = 1 << 14 };
/// Every number of an array as a float; the first of each lot that is none is told.
static void float_some(void *of, size_t from, size_t to) {
    Floating *w = of;
    const ImportArray *a = w->a;
    const size_t wide_ = a->deep * a->each;
    const bool plain = a->kind == 'f' && a->size == 4 && !a->turned;
    for (size_t r = from; r < to; r++) {
        float *o = w->to + r * wide_;
        if (plain) memcpy(o, a->p + r * wide_ * 4, wide_ * 4);
        else for (size_t k = 0; k < wide_; k++) o[k] = (float)import_at(a, r, k / a->each, k % a->each);
        for (size_t k = 0; k < wide_; k++) if (!(fabsf(o[k]) < 1e9f) && AT(w->bad, r / LOT) == UINT32_MAX) w->bad.p[r / LOT] = (uint32_t)(r % LOT * wide_ + k);
    }
}
static const char *floats_of(Mem *m, const DoorIn *of, const ImportArray *a, unsigned threads, float *to) {
    Floating w = {.a = a, .to = to};
    SIZED(m, w.bad, a->rows / LOT + 1);
    FILL(w.bad, UINT32_MAX);
    share(a->rows, LOT, threads, float_some, &w);
    for (size_t i = 0; i < w.bad.n; i++) {
        if (w.bad.p[i] == UINT32_MAX) continue;
        const size_t at = i * LOT * a->deep * a->each + w.bad.p[i], row = at / (a->deep * a->each), k = at % (a->deep * a->each);
        return a->deep > 1 ? jot_fmt(m, "%s: `%s`[%zu, %zu, %zu] is %s", of->file, a->name, row, k / a->each, k % a->each, jot_r64(m, import_at(a, row, k / a->each, k % a->each)))
                           : jot_fmt(m, "%s: `%s`[%zu, %zu] is %s", of->file, a->name, row, k, jot_r64(m, import_at(a, row, 0, k)));
    }
    return NULL;
}
static const ImportArray *called(const DoorIn *of, const char *name) { for (size_t i = 0; i < of->all.n; i++) if (!strcmp(of->all.p[i].name, name)) return &of->all.p[i]; return NULL; }
static const char *mesh_in(Door *d, DoorIn *o) {
    Mem *m = d->m;
    const char *why;
    const ImportArray *v = called(o, "v"), *f = called(o, "f"), *a;
    if (!v || !f) return jot_fmt(m, "%s has no array `%s`: a mesh is v (n, 3), points in metres, Z up, and f (m, 3), its triangles", o->file, v ? "f" : "v");
    if (v->deep * v->each != 3 || !v->rows) return jot_fmt(m, "%s: `v` is (%zu, %zu), and points are (n, 3)", o->file, v->rows, v->deep * v->each);
    if (f->deep * f->each != 3 || !f->rows || f->kind == 'f') return jot_fmt(m, "%s: `f` is (%zu, %zu)%s, and triangles are (m, 3) whole numbers", o->file, f->rows, f->deep * f->each, f->kind == 'f' ? " of fractions" : "");
    if (v->rows >= UINT32_MAX / 32 || f->rows >= UINT32_MAX / 64) return jot_fmt(m, "%s is too large: %zu points, %zu triangles", o->file, v->rows, f->rows);
    V3s at = {0};
    Tris tris = {0};
    Mem own;
    mem_open(&own);
    SIZED(&own, at, v->rows);
    if ((why = floats_of(m, o, v, d->threads, at.p->c))) { mem_close(&own); return why; }
    SIZED(&own, tris, f->rows);
    for (size_t i = 0; i < f->rows; i++) for (size_t k = 0; k < 3; k++) {
        const double x = import_at(f, i, 0, k);
        if (!(x >= 0. && x < (double)v->rows)) { mem_close(&own); return jot_fmt(m, "%s: `f`[%zu, %zu] is %.0f, and there are %zu points", o->file, i, k, x, v->rows); }
        tris.p[i].v[k] = (uint32_t)x;
    }
    o->mesh = mesh_of_tris(m, at, tris);
    mem_close(&own);
    if ((a = door_array(m, o, "hue", v->rows, 1, 3, &why))) {     // what is painted at each point, as a screen has it: groom/sunk.h
        V3s l = {0};
        SIZED(m, l, v->rows);
        if ((why = floats_of(m, o, a, d->threads, l.p->c))) return why;
        (void)mesh_give(m, &o->mesh, "hue", BY_POINT, &(Data){.kind = OF_V3, .v3 = l});
    } else if (why) return why;
    if ((a = door_array(m, o, "uv", f->rows, 3, 2, &why))) {
        V2s l = {0};
        SIZED(m, l, f->rows * 3);
        if ((why = floats_of(m, o, a, d->threads, l.p->c))) return why;
        (void)mesh_give(m, &o->mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = l});
    } else if (why) return why;
    if ((a = door_array(m, o, "n", f->rows, 3, 3, &why))) {
        V3s l = {0};
        SIZED(m, l, f->rows * 3);
        if ((why = floats_of(m, o, a, d->threads, l.p->c))) return why;
        for (size_t i = 0; i < l.n; i++) l.p[i] = unit(l.p[i]);
        (void)mesh_give(m, &o->mesh, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = l});
    } else if (why) return why;
    if ((a = door_array(m, o, "mat", f->rows, 1, 1, &why))) {
        Ids l = {0};
        const Tree *lows = jot_get(d->req, "lows"), *names = !d->in.n && lows->kind == JSON_LIST ? lows : jot_get(d->req, "mats");        // the first of a bake has its own
        const size_t many = names->kind == JSON_LIST ? names->n : 1;
        SIZED(m, l, f->rows);
        for (size_t i = 0; i < f->rows; i++) {
            const double x = import_at(a, i, 0, 0);
            if (!(x >= 0. && x < (double)many)) return jot_fmt(m, "%s: `mat`[%zu] is %.0f, and there are %zu names in mats", o->file, i, x, many);
            l.p[i] = (uint32_t)x;
        }
        (void)mesh_give(m, &o->mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = l});
    } else if (why) return why;
    return NULL;
}
/// A closed one that is seen from within: taken for a hole in the world, it takes away where it should add.
static const char *inward(Door *d) {
    for (size_t i = 0; i < d->in.n; i++) {
        const Mesh *of = &d->in.p[i].mesh;
        double volume = 0.;
        for (size_t t = 0; t < faces_of(of); t++) { const V3 a = AT(of->at, AT(of->corners, t * 3)), b = AT(of->at, AT(of->corners, t * 3 + 1)), c = AT(of->at, AT(of->corners, t * 3 + 2)); volume += (double)dot(a, cross(b, c)); }
        if (volume >= 0.) continue;
        const Mesh w = mesh_weld(d->m, of, 1e-6f, d->threads);
        const Report r = mesh_report(&w, d->threads);
        if (!r.closed || r.volume >= 0.) continue;
        d->fix = "f = f[:, ::-1] turns it, and uv and n by corner go with it: uv[:, ::-1], n[:, ::-1]";
        return jot_fmt(d->m, "m%zu is inside out: seen from outside its triangles run clockwise, and they are to run anticlockwise", i);
    }
    return NULL;
}
const char *door_read(Door *d, const char *file, const void *bytes, size_t n, bool mesh) {
    static const char *const NEED[] = {"v", "f", "uv", "n", "mat", "c", "each", "hue"};
    DoorIn o = {.file = file, .raw = {(uint8_t *)(uintptr_t)bytes, n, n}};
    const char *why = import_is_npz(bytes, n) ? import_arrays(d->m, bytes, n, NEED, sizeof NEED / sizeof *NEED, &o.all) : "is no .npz of numpy's";
    if (why) return jot_fmt(d->m, "%s %s", file, why);
    if (mesh && (why = mesh_in(d, &o))) return why;
    PUSH(d->m, d->in, o);
    return NULL;
}
void door_give(Door *d, const char *name, const void *p, size_t rows, size_t deep, size_t each, char kind, size_t size) {
    ImportArray a = {.p = p, .rows = rows, .deep = deep, .each = each, .kind = kind, .size = size};
    snprintf(a.name, sizeof a.name, "%s", name);
    PUSH(d->m, d->out, a);
}
void door_give_mesh(Door *d, const Mesh *of) {
    static const struct { const char *layer, *name; uint32_t kind, by; size_t deep, each; char is; } GIVES[] = {
        {"uv", "uv", OF_V2, BY_CORNER, 3, 2, 'f'}, {"normal", "n", OF_V3, BY_CORNER, 3, 3, 'f'}, {"mat", "mat", OF_U32, BY_FACE, 1, 1, 'u'}};
    bool whole_ = true;
    for (size_t f = 0; f < faces_of(of) && whole_; f++) whole_ = of->from.p[f + 1] - of->from.p[f] == 3;
    const Mesh cut = whole_ ? *of : mesh_triangulate(d->m, of), *t = &cut;
    door_give(d, "v", t->at.p, t->at.n, 1, 3, 'f', 4);
    door_give(d, "f", t->corners.p, t->corners.n / 3, 1, 3, 'u', 4);
    for (size_t i = 0; i < sizeof GIVES / sizeof *GIVES; i++) {
        const Layer *l = mesh_layer(t, GIVES[i].layer);
        if (l && l->by == GIVES[i].by && l->data.kind == GIVES[i].kind) door_give(d, GIVES[i].name, l->data.f32.p, t->corners.n / 3, GIVES[i].deep, GIVES[i].each, GIVES[i].is, 4);
    }
}
void door_note(Door *d, const char *key, const char *text) {
    Tree *l = jot_there(d->say, key);
    if (!l) { l = jot_list(d->m); jot_set(d->m, d->say, key, l); }
    jot_push(d->m, l, jot_words(d->m, jot_t(text)));
}
DoorNames door_names(Door *d, const char *key) {
    DoorNames o = {0};
    const Tree *l = jot_get(d->req, key);
    Text t;
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) if (jot_word(l->p[i].is, &t)) PUSH(d->m, o, jot_word_of(d->m, t));
    return o;
}
double door_real(const Door *d, const char *key, double usual) { double x; return jot_f64(jot_get(d->req, key), &x) && isfinite(x) ? x : usual; }

// ---- the job
const char *door_do(Door *d, const char *job, const DoorNames *names, const Bytes *files, Bytes *glb) {
    static const struct { const char *is; const char *(*by)(Door *d); size_t least_, most_; } JOBS[] = {
        {"make", door_make, 0, SIZE_MAX}, {"coat", door_coat, 1, 2}, {"swaths", door_swaths, 2, 2}, {"sunk", door_sunk, 1, 2}, {"under", door_under, 2, 2}, {"unwrap", door_unwrap, 1, 1}, {"tailored", door_tailored, 1, 1}, {"drawn", door_drawn, 1, 1}, {"onto", door_onto, 1, 1}, {"bake", door_bake, 1, 2}, {"normals", door_ways, 1, 1}, {"fewer", door_fewer, 1, 1}, {"far", door_far, 1, 1}, {"collide", door_collide, 1, 1}, {"bones", door_bones, 1, 1}, {"heap", door_heap, 1, 2}, {"shown", door_shown, 1, 2}, {"hung", door_hung, 2, 2}, {"worn", door_worn, 2, 2}, {"taut", door_taut, 1, 64}, {"grasp", door_grasp, 1, 64}, {"cords", door_cords, 1, 65}, {"broken", door_broken, 1, 2}, {"onebody", door_onebody, 2, SIZE_MAX}, {"turns", door_turned, 2, SIZE_MAX}, {"cracks", door_cracks, 2, 2}};
    const bool writes = !strcmp(job, "write"), turns = !strcmp(job, "turns"), cracks = !strcmp(job, "cracks"), skin = turns || cracks || !strcmp(job, "onebody"), coat = !strcmp(job, "coat") || !strcmp(job, "swaths"), sunk = !strcmp(job, "sunk") || !strcmp(job, "under"), groom = !strcmp(job, "groom"), outline = !strcmp(job, "outline"), sheet = !strcmp(job, "sheet"), cords = !strcmp(job, "cords");
    const char *why;
    size_t at = 0;
    if (!strcmp(job, "pixels")) return names->n == 1 && (why = door_pixels(d, files[0].p, files[0].n)) ? jot_fmt(d->m, "%s: %s", names->p[0], why) : names->n == 1 ? NULL : "pixels takes one picture in `of`";
    while (at < sizeof JOBS / sizeof *JOBS && strcmp(JOBS[at].is, job)) at++;
    if (at == sizeof JOBS / sizeof *JOBS && !writes && !groom && !outline && !sheet) return jot_fmt(d->m, "door does make, coat, swaths, sunk, under, unwrap, tailored, bake, normals, far, collide, bones, hung, worn, taut, grasp, cords, drawn, onto, onebody, turns, cracks, heap, broken, write, groom, outline, sheet and pixels, not %s", jot_quoted(d->m, jot_t(job)));
    for (size_t i = 0; i < names->n; i++) if ((why = door_read(d, names->p[i], files[i].p, files[i].n, groom || outline || sheet ? false : cords ? i > 0 : writes || coat || sunk ? !i : !skin || i + 1 < names->n))) return why;
    if (groom) return d->in.n == 1 ? door_groom(d, glb) : "groom takes one file of arrays in `of`";
    if (outline) return d->in.n == 1 ? door_outlined(d) : "outline takes one file of arrays in `of`";
    if (sheet) return d->in.n == 1 ? door_sheet(d) : "sheet takes one file of arrays in `of`";
    if (writes) return !d->in.n ? "write needs of, the mesh and what goes with it" : (why = jot_none(jot_get(d->req, "bones")) ? door_write(d, glb) : door_write_boned(d, glb)) || (why = door_faded(d, glb)) ? why : door_parted(d, glb);
    if (d->in.n < JOBS[at].least_ || d->in.n > JOBS[at].most_) return jot_fmt(d->m, "%s takes %s in `of`, not %zu", job, cracks ? "a mesh, and what its layer is" : turns ? "the parts, and how they move" : skin ? "the parts, and what is said of their joints" : JOBS[at].least_ == 2 ? "two meshes" : JOBS[at].most_ == 2 ? "one mesh, or two" : "one mesh", d->in.n);
    if (!sunk && (why = inward(d))) return why;
    return JOBS[at].by(d);
}
