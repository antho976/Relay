// Where places of a mesh are on a photograph whose camera `match` keeps, and how squarely it sees them: what is drawn on the photograph goes onto the mesh by it.
#include "door/door.h"
#include "photo/photo.h"
#include "view/folder.h"
#include "base/safe.h"

typedef struct { const SeeCam *cam; const Bvh *tree; const Tri3s *tris; const ImportArray *p; double wide, high; float near_; Floats *out; } Onto;
static void onto_some(void *of, size_t from, size_t to) {
    Onto *w = of;
    for (size_t i = from; i < to; i++) {
        const V3 p = v3((float)import_at(w->p, i, 0, 0), (float)import_at(w->p, i, 0, 1), (float)import_at(w->p, i, 0, 2));
        const V2 at = see_at(w->cam, p);
        float *o = &AT(*w->out, i * 3);
        o[0] = o[1] = o[2] = 0.f;
        if (!isfinite(at.c[0]) || !isfinite(at.c[1]) || at.c[0] < 0.f || at.c[0] > 1.f || at.c[1] < 0.f || at.c[1] > 1.f) continue;
        V3 a, b;
        see_ray(w->cam, at.c[0], at.c[1], &a, &b);
        const float l = len(b), far = dot(sub(p, a), b) / (l * l);
        Hit hit;
        o[0] = (float)((double)at.c[0] * w->wide); o[1] = (float)((double)at.c[1] * w->high);
        // Nothing is to lie before it. A ray through a corner may slip past the triangles that meet there: which one it is on is told by what is nearest.
        Near on;
        if (!(far > 0.f) || bvh_ray(w->tree, a, b, far - w->near_ / l, &hit) || !bvh_nearest(w->tree, p, w->near_ * 4.f, &on)) continue;
        const Tri3 t = AT(*w->tris, on.tri);
        o[2] = fabsf(dot(unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))), mul(b, 1.f / l)));
    }
}

const char *door_onto(Door *d) {
    Mem *m = d->m;
    const DoorIn *of = &d->in.p[0];
    const DoorNames names = door_names(d, "photos");
    const ImportArray *p = NULL;
    const char *why;
    PhotoKept k;
    Bytes file;
    PlateOf plate;
    Box3 box;
    if (names.n != 1) return "on_photo takes the name of one photograph whose camera match keeps: m.on_photo(\"1\", maps[\"p\"])";
    if (!d->root) return "on_photo needs a folder with photographs";
    for (size_t i = 0; i < of->all.n; i++) if (!strcmp(of->all.p[i].name, "p")) p = &of->all.p[i];
    if (!p || p->deep != 1 || p->each != 3) return "on_photo takes places, three metres each: maps[\"p\"] of a bake, or points of the mesh";
    if (!of->mesh.corners.n || !mesh_box(&of->mesh, &box)) return "m0 has no triangles";
    if (!photo_named(m, d->root, strncmp(names.p[0], "photo:", 6) ? names.p[0] : names.p[0] + 6, &k, &why) || !folder_read(m, d->root, k.photo, &file, &why)) return why;
    if (!snap_read(m, file.p, file.n, 64, d->threads, &plate, &why)) return jot_fmt(m, "%s: %s", k.photo, why);
    Tri3s tris = {0};
    SIZED(m, tris, of->mesh.corners.n / 3);
    for (size_t t = 0; t < tris.n; t++) for (size_t q = 0; q < 3; q++) tris.p[t].p[q] = AT(of->mesh.at, AT(of->mesh.corners, t * 3 + q));
    const Bvh tree = bvh_on(m, tris, d->threads);
    const SeeCam cam = {k.eye, {0.f, 0.f}};
    Floats out = {0};
    SIZED(m, out, p->rows * 3);
    Onto w = {&cam, &tree, &tris, p, round((double)plate.w * (double)plate.by), round((double)plate.h * (double)plate.by), len(sub(box.hi, box.lo)) * 1e-3f, &out};
    share(p->rows, 4096, d->threads, onto_some, &w);
    door_give(d, "xy", out.p, p->rows, 1, 3, 'f', 4);
    return NULL;
}
