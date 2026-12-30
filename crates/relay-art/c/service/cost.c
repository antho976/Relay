// {"cost": "SM_X"}: where the triangles of a model and the memory of its pictures go, the dearest first. What `parts` and a build told was each part by itself, eighty
// of them and no more, in the order they were made: of a net of three hundred cords nobody saw that one line of the recipe was nine tenths of it.
#include "service/cost.h"
#include "service/body.h"
#include <math.h>
#include <string.h>

/// All that one line of a recipe made of one material.
typedef struct { const char *mat, *from; size_t tris, things, pieces; double area; } CostLine;
LIST(CostLine, CostLines);
static int dearest(const void *a, const void *b) { const CostLine *x = a, *y = b; return x->tris != y->tris ? (x->tris < y->tris) - (x->tris > y->tris) : strcmp(x->from, y->from) ? strcmp(x->from, y->from) : strcmp(x->mat, y->mat); }
static uint32_t top_of(Ids up, uint32_t i) {
    while (AT(up, i) != i) { AT(up, i) = AT(up, AT(up, i)); i = AT(up, i); }
    return i;
}
/// `of`: which of the lines each number of the mesh's `part` layer is.
static void counted(Mem *m, const Mesh *mesh, const Ids *of, CostLines *l) {
    const Layer *part = mesh_layer(mesh, "part");
    Mem own;
    mem_open(&own);
    Ids up = {0}, seen = {0};
    SIZED(&own, up, mesh->at.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    SIZED(&own, seen, mesh->at.n);
    FILL(seen, 0);
    for (size_t f = 0; f < faces_of(mesh); f++) for (size_t k = AT(mesh->from, f) + 1; k < AT(mesh->from, f + 1); k++) { const uint32_t a = top_of(up, AT(mesh->corners, k - 1)), b = top_of(up, AT(mesh->corners, k)); AT(up, b) = a; }
    for (size_t f = 0; part && part->data.kind == OF_U32 && f < faces_of(mesh); f++) {
        const uint32_t p = AT(part->data.u32, f);
        const size_t a = AT(mesh->from, f), n = AT(mesh->from, f + 1) - a;
        if (p >= of->n || n < 3) continue;
        CostLine *c = &AT(*l, of->p[p]);
        const V3 o = AT(mesh->at, AT(mesh->corners, a));
        c->tris += n - 2;
        for (size_t k = 1; k + 1 < n; k++) c->area += (double)len(cross(sub(AT(mesh->at, AT(mesh->corners, a + k)), o), sub(AT(mesh->at, AT(mesh->corners, a + k + 1)), o))) * .5;
        uint32_t *s = &AT(seen, top_of(up, AT(mesh->corners, a)));
        if (!*s) c->pieces++;
        *s = 1;
    }
    (void)m;
    mem_close(&own);
}
static double rounded(double x, double by) { return round(x * by) / by; }
/// `far`: the triangles of each sparser version; `pics`: NULL for none; `glb`: bytes of its file without them.
static Tree *told_of(Mem *m, const Mesh *mesh, CostLines l, const Ids *far, const Maps *pics, size_t draws, bool clean) {
    enum { MOST = 40 };
    Tree *o = jot_object(m), *rows = jot_list(m), *some = jot_list(m), *way = jot_list(m), *names = jot_list(m);
    size_t all = 0;
    for (size_t i = 0; i < l.n; i++) all += l.p[i].tris;
    if (l.n) qsort(l.p, l.n, sizeof *l.p, dearest);
    jot_set(m, o, "tris", jot_whole(m, (int64_t)faces_of(mesh)));
    for (size_t i = 0; i < far->n; i++) jot_push(m, some, jot_whole(m, far->p[i]));
    if (some->n) jot_set(m, o, "lods", some);
    jot_set(m, o, "draws", jot_whole(m, (int64_t)draws));
    if (pics) {
        double mb = 0.;
        for (size_t i = 0; i <= pics->others.n; i++) {
            const Maps *x = i ? &pics->others.p[i - 1] : pics;
            jot_push(m, names, jot_say(m, "%s: %u pixels, %.1f MB", x->material, x->size, (double)x->said.memory_mb));
            mb += (double)x->said.memory_mb;
        }
        jot_set(m, o, "pictures", names);
        jot_set(m, o, "pictures_mb", jot_real(m, rounded(mb, 10.)));
    }
    // A point as an engine has it: where, which way, its picture, and three numbers a triangle.
    jot_set(m, o, "mesh_mb", jot_real(m, rounded(((double)mesh->at.n * 1.3 * 32. + (double)faces_of(mesh) * 12.) / 1048576., 100.)));
    static const char *const ROW[] = {"from", "material", "tris", "share_%", "pieces", "tris_each", "edge_mm"};
    for (size_t k = 0; k < sizeof ROW / sizeof *ROW; k++) jot_push(m, way, jot_words(m, jot_t(ROW[k])));
    size_t left = 0, of_left = 0, fine = SIZE_MAX;
    for (size_t i = 0; i < l.n; i++) {
        const CostLine *c = &l.p[i];
        if (!c->tris) continue;
        // The side of a triangle as large as they are on the whole.
        const double edge = sqrt(c->area / (double)c->tris * 4. / sqrt(3.)) * 1000.;
        if (fine == SIZE_MAX && c->tris * 10 > all) fine = i;
        if (rows->n >= MOST) { left += c->tris; of_left++; continue; }
        Tree *r = jot_list(m);
        jot_push(m, r, jot_words(m, jot_t(c->from)));
        jot_push(m, r, jot_words(m, jot_t(c->mat)));
        jot_push(m, r, jot_whole(m, (int64_t)c->tris));
        jot_push(m, r, jot_real(m, rounded((double)c->tris * 100. / (double)all, 10.)));
        jot_push(m, r, jot_whole(m, (int64_t)c->pieces));
        jot_push(m, r, jot_whole(m, (int64_t)(c->tris / (c->pieces ? c->pieces : 1))));
        jot_push(m, r, jot_real(m, rounded(edge, edge < 10. ? 10. : 1.)));
        jot_push(m, rows, r);
    }
    jot_set(m, o, "columns", way);
    jot_set(m, o, "lines", rows);
    if (of_left) jot_set(m, o, "more", jot_say(m, "%zu more, %zu triangles together", of_left, left));
    if (fine != SIZE_MAX) {
        const CostLine *c = &l.p[fine];
        const double share_ = (double)c->tris * 100. / (double)all;
        jot_set(m, o, "first", c->pieces > 11 ? jot_say(m, "%s is %.0f%% of it: %zu pieces of %zu. Half as many triangles each (seg=, n=, bev=, or .fewer(tris=%zu) on one before it is copied) takes %zu off", c->from, share_, c->pieces, c->tris / c->pieces, c->tris / c->pieces / 2, c->tris / 2)
            : jot_say(m, "%s is %.0f%% of it: .fewer(tris=%zu) there takes half of that off%s", c->from, share_, c->tris / 2, clean ? "" : ", or done(tris=) for what is sculpted"));
    }
    return o;
}
static uint32_t line_for(Mem *m, CostLines *l, const char *mat, const RSpan *at, const RSpan *own) {
    const char *from = !at || !at->line ? "" : !own || recipe_alike(own->file, at->file) ? jot_fmt(m, "line %u", at->line) : jot_fmt(m, "%.*s:%u", TREE_T(at->file), at->line);
    size_t k = 0;
    while (k < l->n && (strcmp(l->p[k].from, from) || strcmp(l->p[k].mat, mat))) k++;
    if (k == l->n) PUSH(m, *l, ((CostLine){.mat = mat, .from = from}));
    l->p[k].things++;
    return (uint32_t)k;
}
Tree *duty_cost(Duty *a, const char *rel, const Tree *q) {
    Mem *m = a->m;
    Made made;
    DutyBodies bodies;
    Words only = {0};
    const char *name = duty_said(a, q, "cost");
    if (name && strcmp(name, "all")) PUSH(m, only, name);
    if (!duty_made(a, rel, &only, &made) || !duty_bodies(a, rel, &made, &only, true, &bodies)) return NULL;
    const RRecipe *r = made.r.recipe;
    const RSpan *own = r->assets.n ? &r->assets.p[0].span : r->figures.n ? &r->figures.p[0].span : NULL;
    Tree *o = jot_object(m);
    for (size_t i = 0; i < made.ones.n; i++) {
        const Built *b = made.ones.p[i].built;
        const RAssetRecipe *is = made.ones.p[i].is_piece ? NULL : duty_asset(r, made.ones.p[i].name);
        CostLines l = {0};
        Ids of = {0}, far = {0};
        bool sculpted = false;
        RU32Opt tris;
        for (size_t k = 0; is && k < is->parts.n; k++) { PUSH(m, of, line_for(m, &l, jot_word_of(m, is->parts.p[k].mat), &is->parts.p[k].span, own)); sculpted |= recipe_fine(&is->parts.p[k].shape, &tris); }
        if (!is) continue;
        counted(m, &b->mesh, &of, &l);
        for (size_t k = 0; k < b->far.n; k++) PUSH(m, far, (uint32_t)b->far.p[k].tris);
        jot_set(m, o, made.ones.p[i].name, told_of(m, &b->mesh, l, &far, b->painted ? &b->maps : NULL, b->mats.n, !sculpted));
    }
    for (size_t i = 0; i < bodies.n; i++) {
        const DutyBody *b = &bodies.p[i];
        const FigureMesh is = service_mesh(b->all.is);
        const RWorns *worn = &b->recipe->parts;
        const FigureParts all = service_parts(m, b->all.is, worn->n);
        CostLines l = {0};
        Ids of = {0}, far = {0};
        for (size_t k = 0; k < all.n; k++) PUSH(m, of, line_for(m, &l, all.p[k].name, all.p[k].worn < worn->n ? &worn->p[all.p[k].worn].part.span : NULL, own));
        counted(m, is.mesh, &of, &l);
        jot_set(m, o, b->name, told_of(m, is.mesh, l, &far, b->maps, is.many, false));
    }
    if (!o->n) return WRONG(a, "%s makes no %s", rel, name ? name : "model");
    return o;
}
