// A line in a recipe's own words over meshes handed in: any call that gives a solid or adds to an asset, with no recipe round it. What it makes is
// what the recipe would have, of the same mesh; which triangle each came of goes along, for whatever else its maker keeps by triangle or point.
#include "make/in.h"
#include "mesh/bvh.h"
#include "door/door.h"
#include <float.h>

/// What is wrong with a mesh for work that wants it closed, with the triangle; NULL: it is closed.
static const char *gaping(Mem *m, const Mesh *of, unsigned threads) {
    const EdgeMap e = edges_of(m, of, threads);
    size_t many[5] = {0}, first[5] = {0};
    for (size_t i = 0; i < e.ends.n; i++) { const EdgeKind k = edge_kind(&e, of, i); if (!many[k]++) first[k] = i; }
    static const struct { EdgeKind is; const char *how; } SAY[] = {{EDGE_OPEN, "open, with a triangle on one side only"}, {EDGE_CROWDED, "of more than two triangles"}, {EDGE_FLIPPED, "between triangles that face opposite ways"}};
    const char *all = NULL;
    for (size_t k = 0; k < sizeof SAY / sizeof *SAY; k++) {
        const EdgeKind is = SAY[k].is;
        if (!many[is]) continue;
        const Edge at = AT(e.ends, first[is]);
        const uint32_t face = AT(e.corner_face, AT(e.corners, AT(e.start, first[is])));
        const V3 p = mul(add(AT(of->at, at.v[0]), AT(of->at, at.v[1])), .5f);
        all = make_say(m, "%s%s%zu edge%s %s (triangle %u, points %u and %u, at %.3f %.3f %.3f)", all ? all : "", all ? "; " : "", many[is], many[is] == 1 ? "" : "s", SAY[k].how, face, at.v[0], at.v[1], (double)p.c[0], (double)p.c[1], (double)p.c[2]);
    }
    return all;
}
/// Points on one another are one there: a mesh whose triangles have points of their own is closed all the same.
static const char *gapes(Door *d) {
    const char *all = NULL;
    for (size_t i = 0; i < d->in.n; i++) {
        const Mesh w = mesh_weld(d->m, &d->in.p[i].mesh, 1e-6f, d->threads);
        // Of its own numbers where nothing was put together.
        const bool same = w.at.n == d->in.p[i].mesh.at.n && faces_of(&w) == faces_of(&d->in.p[i].mesh);
        const char *one = gaping(d->m, &w, d->threads);
        if (one) all = make_say(d->m, "%s%sm%zu%s has %s", all ? all : "", all ? "; " : "", i, same ? "" : " (its points on one another taken as one)", one);
    }
    return all;
}

/// One of the meshes as the line lays it down, moved, turned over, one copy of many; `half`: only what of it lies on that side of `axis` was taken, 0 all.
typedef struct { uint32_t in; Xf xf; int half; uint32_t axis; } Stand;
LIST(Stand, Stands);
enum { STANDS_MOST = 20000 };
static void stands(Mem *m, const RShape *s, const Xf *lies, int half, uint32_t axis, size_t ins, Stands *out) {
    if (s->is != R_SHAPE_SOLID || out->n > STANDS_MOST) return;
    const RSolid *o = s->solid;
    switch (o->is) {
        case SOLID_MOVED: { const Xf x = xf_after(lies, &o->moved.xf); stands(m, &o->moved.of, &x, half, axis, ins, out); return; }
        case SOLID_MIX: stands(m, &o->mix.of, lies, half, axis, ins, out); for (size_t i = 0; i < o->mix.with.n; i++) stands(m, &o->mix.with.p[i], lies, half, axis, ins, out); return;
        case SOLID_FILE: for (size_t i = 0; i < ins; i++) if (recipe_is(o->file.path, make_say(m, "door:%zu.glb", i))) PUSH(m, *out, ((Stand){(uint32_t)i, *lies, half, axis})); return;
        case SOLID_MODEL:
            if (o->model->is == R_OP_COPIES) for (size_t i = 0; i < o->model->copies.at.n; i++) {
                const Xf x = xf_after(lies, &o->model->copies.at.p[i].b);
                if (o->model->copies.at.p[i].a < o->model->copies.of.n) stands(m, &o->model->copies.of.p[o->model->copies.at.p[i].a], &x, half, axis, ins, out);
            }
            if (o->model->is == R_OP_HALVES && o->model->halves.axis < 3) {
                D3 by = d3(1., 1., 1.);
                by.c[o->model->halves.axis] = -1.;
                const Xf over = xf_scale(by), x = xf_after(lies, &over);
                stands(m, &o->model->halves.of, lies, o->model->halves.keep, o->model->halves.axis, ins, out);
                stands(m, &o->model->halves.of, &x, o->model->halves.keep, o->model->halves.axis, ins, out);
            }
            return;
        default: return;
    }
}

typedef struct { const Bvh *tree; const Mesh *of; Ids src; Ids by; Ids face; Ids pface; Ids pby; V3s pw; } Whence;
static uint32_t of_tree(const Whence *w, V3 p, V3 *at) { Near n; if (!bvh_nearest(w->tree, p, FLT_MAX, &n)) return UINT32_MAX; *at = n.at; return n.tri; }
static void faces_some(void *of, size_t from, size_t to) {
    Whence *w = of;
    for (size_t f = from; f < to; f++) {
        V3 p = v3(0.f, 0.f, 0.f), at;
        for (size_t k = 0; k < 3; k++) p = add(p, AT(w->of->at, AT(w->of->corners, f * 3 + k)));
        const uint32_t t = of_tree(w, mul(p, 1.f / 3.f), &at);
        AT(w->face, f) = t == UINT32_MAX ? t : AT(w->src, t);
    }
}
static void points_some(void *of, size_t from, size_t to) {
    Whence *w = of;
    for (size_t v = from; v < to; v++) {
        V3 at = v3(0.f, 0.f, 0.f), o = v3(1.f, 0.f, 0.f);
        const uint32_t t = of_tree(w, AT(w->of->at, v), &at);
        if (t != UINT32_MAX) {
            const Tri3 x = AT(w->tree->tris, t);
            const V3 a = sub(x.p[1], x.p[0]), b = sub(x.p[2], x.p[0]), c = sub(at, x.p[0]);
            const float aa = dot(a, a), ab = dot(a, b), bb = dot(b, b), ca = dot(c, a), cb = dot(c, b), all = aa * bb - ab * ab;
            if (all > 0.f) { const float u = withinf((bb * ca - ab * cb) / all, 0.f, 1.f), v_ = withinf((aa * cb - ab * ca) / all, 0.f, 1.f - u); o = v3(1.f - u - v_, u, v_); }
        }
        AT(w->pface, v) = t == UINT32_MAX ? t : AT(w->src, t);
        AT(w->pby, v) = t == UINT32_MAX ? 0 : AT(w->by, t);
        AT(w->pw, v) = o;
    }
}
/// How often `one` stands in `is`, copy after copy with nothing welded, its triangles as they were or all turned over; 0: it is no such thing.
static size_t copies_of(const Mesh *one, const Mesh *is, bool *over) {
    const size_t n = one->at.n, k = n ? is->at.n / n : 0, c = one->corners.n;
    if (!k || k * n != is->at.n || k * c != is->corners.n) return 0;
    for (int way = 0; way < 2; way++) {
        bool same = true;
        for (size_t i = 0; i < is->corners.n && same; i++) { const size_t f = i % c; same = is->corners.p[i] == one->corners.p[way ? f / 3 * 3 + 2 - f % 3 : f] + i / c * n; }
        if (same) { *over = way; return k; }
    }
    return 0;
}
/// Of each triangle and point of `is` the triangle it lies on or came of, those of all meshes handed in counted through; of a point its share of that
/// one's corners. `s`, or NULL: the shape it is, for a copy lies elsewhere than what it is a copy of; how each lies is answered too.
static void whence(Door *d, const Mesh *is, const RShape *s) {
    Mem *m = d->m;
    Tri3s all = {0};
    Stands lies = {0};
    const Xf none = xf_none();
    if (s) stands(m, s, &none, 0, 0, d->in.n, &lies);
    if (lies.n > STANDS_MOST) lies.n = 0;
    // What no step above leads to lies as it is.
    const size_t known = lies.n;
    for (size_t i = 0; i < d->in.n; i++) { bool has = false; for (size_t k = 0; k < known && !has; k++) has = lies.p[k].in == i; if (!has) PUSH(m, lies, ((Stand){(uint32_t)i, none, 0, 0})); }
    const Mesh *one = &d->in.p[0].mesh;
    Whence w = {.of = is};
    const size_t faces = is->corners.n / 3;
    SIZED(m, w.face, faces); SIZED(m, w.pface, is->at.n); SIZED(m, w.pby, is->at.n); SIZED(m, w.pw, is->at.n);
    bool over = false, sure = true;
    const size_t many = d->in.n == 1 ? copies_of(one, is, &over) : 0;
    if (many) {
        // Moved, bent, roughened, one after another: each is still itself.
        const size_t mine = faces_of(one);
        sure = many == lies.n && !lies.p[0].half;
        for (size_t f = 0; f < faces; f++) {
            w.face.p[f] = (uint32_t)(f % mine);
            for (size_t k = 0; k < 3; k++) { const uint32_t v = is->corners.p[f * 3 + k]; const size_t c = over ? 2 - k : k; AT(w.pface, v) = (uint32_t)(f % mine); AT(w.pby, v) = (uint32_t)(f / mine); AT(w.pw, v) = v3(c == 0 ? 1.f : 0.f, c == 1 ? 1.f : 0.f, c == 2 ? 1.f : 0.f); }
        }
    } else {
        Ids from = {0};
        uint32_t at = 0;
        for (size_t i = 0; i < d->in.n; i++) { PUSH(m, from, at); at += (uint32_t)faces_of(&d->in.p[i].mesh); }
        for (size_t i = 0; i < lies.n; i++) {
            const Stand *l = &lies.p[i];
            const Mesh *x = &d->in.p[l->in].mesh;
            const bool still = !memcmp(&l->xf, &none, sizeof none);
            for (size_t f = 0; f < faces_of(x); f++) {
                Tri3 t;
                bool on = !l->half;
                for (size_t k = 0; k < 3; k++) { const V3 p = AT(x->at, AT(x->corners, f * 3 + k)); on |= l->half && p.c[l->axis] * (float)l->half > 0.f; t.p[k] = still ? p : xf_point(&l->xf, p); }
                if (on) { PUSH(m, all, t); PUSH(m, w.src, AT(from, l->in) + (uint32_t)f); PUSH(m, w.by, (uint32_t)i); }
            }
        }
        const Bvh tree = bvh_on(m, all, d->threads);
        w.tree = &tree;
        share(faces, 1024, d->threads, faces_some, &w);
        share(is->at.n, 1024, d->threads, points_some, &w);
    }
    door_give(d, "from", w.face.p, faces, 1, 1, 'u', 4);
    door_give(d, "pfrom", w.pface.p, is->at.n, 1, 1, 'u', 4);
    door_give(d, "pshare", w.pw.p, is->at.n, 1, 3, 'f', 4);
    if (!sure) return;
    door_give(d, "pby", w.pby.p, is->at.n, 1, 1, 'u', 4);
    LIST(Xf, Xfs);
    Xfs how = {0};
    for (size_t i = 0; i < lies.n; i++) PUSH(m, how, lies.p[i].xf);
    door_give(d, "lies", how.p, how.n, 3, 4, 'f', 8);
}

/// A mesh with fewer triangles, more of them left where its `keep`, a number a point if it has any, is higher.
const char *door_fewer(Door *d) {
    Mem *m = d->m;
    const DoorIn *of = &d->in.p[0];
    const char *why = NULL;
    const double tris = door_real(d, "tris", 0.);
    if (!(tris >= 4. && tris <= 1e9)) return "fewer needs `tris`, how many are left, 4 at least";
    const ImportArray *k = door_array(m, of, "keep", of->mesh.at.n, 1, 1, &why);
    if (why) return why;
    Floats finer = {0};
    if (k) SIZED(m, finer, of->mesh.at.n);
    for (size_t i = 0; i < finer.n; i++) {
        const double x = import_at(k, i, 0, 0);
        if (!(x > 0. && x <= 1000.)) return jot_fmt(m, "`keep`[%zu] is %g: it is above 0 and at most 1000, 1 as elsewhere, 4 for four times the triangles", i, x);
        finer.p[i] = (float)x;
    }
    Mesh all;
    DoorLines lines = {0}, kept = {0};
    const ImportArray *l = NULL;
    for (size_t i = 0; i < of->all.n; i++) if (!strcmp(of->all.p[i].name, "lines")) l = &of->all.p[i];
    if (l && l->deep * l->each != 3) return "lines is edges, (k, 3): two points, and which line";
    for (size_t i = 0; l && i < l->rows; i++) {
        const double x[3] = {import_at(l, i, 0, 0), import_at(l, i, 0, 1), import_at(l, i, 0, 2)};
        for (int c = 0; c < 2; c++) if (!(x[c] >= 0. && x[c] < (double)of->mesh.at.n)) return jot_fmt(m, "`lines`[%zu] has point %.0f, and there are %zu", i, x[c], of->mesh.at.n);
        if (!(x[2] >= 0. && x[2] < 4e9)) return "lines has a line that is no number";
        PUSH(m, lines, (DoorLine){{(uint32_t)x[0], (uint32_t)x[1]}, (uint32_t)x[2]});
    }
    if (door_less(m, &of->mesh, (size_t)tris, k ? &finer : NULL, lines.n ? &lines : NULL, &kept, d->threads, &all)) {
        if (l) door_give(d, "lines", kept.p, kept.n, 1, 3, 'u', 4);
    } else if (lines.n) return "its lines cannot be kept here: it has uv or n, or no more triangles than are asked for";
    else {
        if ((why = k ? solid_fewer_finer(m, &of->mesh, (size_t)tris, &finer, &all) : solid_fewer(m, &of->mesh, (size_t)tris, 0.f, &all))) return why;
        door_slim(&all, 0.f, d->threads);
    }
    door_give_mesh(d, &all);
    whence(d, &all, NULL);
    return NULL;
}

static void sized(const Mesh *of, double *area, double *volume) {
    *area = *volume = 0.;
    for (size_t f = 0; f < faces_of(of); f++) { const uint32_t c = AT(of->from, f); const D3 a = wide(face_way(of, f)); *area += dlen(a); *volume += ddot(a, wide(AT(of->at, AT(of->corners, c)))); }
}
/// `m.cut(b)` that left m as it was: what was to be taken away does not reach it, and nothing else would tell.
static void took_nothing(Door *d, const RShape *s, const Mesh *is) {
    while (s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    if (!d->in.n || s->is != R_SHAPE_SOLID || s->solid->is != SOLID_MIX || !recipe_is(s->solid->mix.how, "cut")) return;
    double area[2], volume[2];
    const Mesh *was = &d->in.p[0].mesh;
    sized(was, &area[0], &volume[0]);
    sized(is, &area[1], &volume[1]);
    if (fabs(area[1] - area[0]) > 1e-6 * area[0] || fabs(volume[1] - volume[0]) > 1e-6 * fabs(volume[0])) return;
    Box3 a, b;
    const char *where = "";
    if (d->in.n == 2 && mesh_box(was, &a) && mesh_box(&d->in.p[1].mesh, &b)) where = make_say(d->m, ": it goes from (%.3g, %.3g, %.3g) to (%.3g, %.3g, %.3g) m, and what was to be taken from (%.3g, %.3g, %.3g) to (%.3g, %.3g, %.3g)",
        (double)a.lo.c[0], (double)a.lo.c[1], (double)a.lo.c[2], (double)a.hi.c[0], (double)a.hi.c[1], (double)a.hi.c[2], (double)b.lo.c[0], (double)b.lo.c[1], (double)b.lo.c[2], (double)b.hi.c[0], (double)b.hi.c[1], (double)b.hi.c[2]);
    door_note(d, "wrong", make_say(d->m, "cut: it took nothing, the mesh is as it was%s", where));
}

const char *door_make(Door *d) {
    Mem *m = d->m;
    Text line = {0};
    if (!jot_word(jot_get(d->req, "say"), &line) || !line.n) return "make needs say, the line";
    MakeTool *t = d->tool;
    const char *text = "";
    for (size_t i = 0; i < d->in.n; i++) text = make_say(m, "%sm%zu = solid.file(\"door:%zu.glb\")\n", text, i, i);
    text = make_say(m, "%sa = Asset(\"SM_Door\")\n%.*s\n", text, (int)line.n, line.p);
    StarRules rules = star_rules();
    rules.file = "door";
    CallStore said;
    CallWrong w = {0};
    if (!call_run(m, &rules, text, strlen(text), &t->help, &said, &w) || !call_settle(&said, &w)) { if (w.fix.is) d->fix = make_word(m, w.fix.v); return make_word(m, w.message); }
    const RRecipe *r = &said.recipe;
    if (r->assets.n != 1 || !r->assets.p[0].parts.n) return "it gives no solid: a call that does, such as solid.box((1, 1, 1)) or cloth.rect(1, 1), or one of an asset's, such as a.bolt((0, 0, 0))";
    const RAssetRecipe *a = &r->assets.p[0];
    MakeNeeds needs;
    make_needs(&needs, t, d->threads);
    RTextSpans files = {0};
    for (size_t i = 0; i < d->in.n; i++) {
        MakeRead one = {.path = recipe_words(make_say(m, "door:%zu.glb", i)), .mesh = d->in.p[i].mesh, .name = "door", .plain = true};
        // What a mesh is told apart by where something of it is kept.
        ShelfKey key = shelf_key(one.mesh.at.p, one.mesh.at.n * sizeof(V3));
        key = shelf_key_with(&key, one.mesh.corners.p, one.mesh.corners.n * 4);
        memcpy(one.key.c, key.b, sizeof one.key.c);
        PUSH(&needs.mem, needs.files, one);
    }
    for (size_t i = 0; i < r->files.n; i++) if (r->files.p[i].a.n < 5 || memcmp(r->files.p[i].a.p, "door:", 5)) PUSH(m, files, r->files.p[i]);
    RSpan at = {0};
    const char *why = make_files(t, &needs.mem, d->root, &files, &needs.files, &at);
    make_cloths(&needs, &said);
    make_needs_while(&needs, d->go_on, d->of);
    DoorNames mats = {0};
    Mesh all = {0};
    if (!why && (a->stuffs.n || a->texture)) {
        // Strands, eyes, leaves, whatever is painted: it brings its look along, and is made as it is in a game's file, with that in it.
        RAssetRecipe one = *a;
        RTexture painted;
        if (one.texture) { painted = *one.texture; painted.out = TEX_OUT_GLB; one.texture = &painted; }
        MakeFiles out = {0};
        why = make_asset(t, m, &one, &needs, &out, &at);
        make_needs_done(&needs);
        if (why) return why;
        for (size_t i = 0; i < out.n; i++) if (!strcmp(out.p[i].name, "SM_Door.glb")) d->glb = out.p[i].b;
        return d->glb.n ? NULL : "nothing is left of it";
    }
    LIST(const Mesh *, Made);
    Made made = {0};
    bool rope = false;
    float off = 0.f;                // how far from the skin it may be thinned, where a part says so
    for (size_t i = 0; i < a->parts.n && !why; i++) {
        const RPart *p = &a->parts.p[i];
        const Shape shape = make_shape(m, &p->shape, &needs.kit);
        const Shape *last = &shape;
        rope = a->parts.n == 1 && model_is_rope(&shape);
        while (last->is != SHAPE_FEWER && last->is > SHAPE_MIX && last->is <= SHAPE_BURST) last = last->of;
        if (last->is == SHAPE_FEWER && last->fewer.error > 0.) off = off > 0.f ? leastf(off, (float)last->fewer.error) : (float)last->fewer.error;
        Mesh *one = NEW(m, Mesh, {0});
        if ((why = shape_mesh(m, &shape, &needs.by, one))) { why = make_say(m, "%s", why); break; }
        uint32_t slot[2];
        for (int k = 0; k < 2; k++) {
            const Text name = k && p->inside.is ? p->inside.v : p->mat;
            size_t s = 0;
            while (s < mats.n && !recipe_is(name, mats.p[s])) s++;
            if (s == mats.n) PUSH(m, mats, make_word(m, name));
            slot[k] = (uint32_t)s;
        }
        const Placing lies = {.xf = p->xf, .grain = p->grain, .uvscale = p->uvscale, .wear_all = p->wear_all, .box_uv = p->uv != UV_KEPT && !mesh_layer(one, "uv")};
        took_nothing(d, &p->shape, one);
        solid_placed(m, one, &lies, "SM_Door", (uint32_t)i, slot[0], slot[1]);
        PUSH(m, made, one);
    }
    if (!why) all = solid_joined(m, made.p, made.n);
    make_needs_done(&needs);
    if (why) {
        // Which mesh it is, and where: what is told of a body put together says no more than that it is open.
        if (strstr(why, "closed") || strstr(why, "NotClosed") || strstr(why, "open edge")) { const char *g = gapes(d); if (g) { d->fix = "close it first: m.mend() closes small holes and puts points on one another together, m.thicken(.002) gives a sheet two sides"; return g; } }
        return why;
    }
    all = mesh_triangulate(m, &all);
    if (!faces_of(&all)) return "nothing is left of it";
    if (jot_yes(jot_get(d->req, "slim"))) door_slim(&all, off, d->threads);
    door_give_mesh(d, &all);
    // A strand of a rope has five sides or six, which turn more than the 50 degrees an edge is from: left to itself it is hewn. Its ends, square to it, stay edges.
    if (rope) { const V3s n = door_ways_of(m, &all, 80., d->threads); door_give(d, "n", n.p, faces_of(&all), 3, 3, 'f', 4); }
    for (size_t i = 0; i < mats.n; i++) door_note(d, "mats", mats.p[i]);
    if (jot_yes(jot_get(d->req, "whence")) && d->in.n) whence(d, &all, a->parts.n == 1 ? &a->parts.p[0].shape : NULL);
    return NULL;
}
