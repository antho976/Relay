// A shape as a mesh: each kind sent to what makes it. The first half of src/solid.rs, `work`.
#include "solid/in.h"
#include "crack/crack.h"

/// What went wrong below, its words kept in `mem`.
static Why passed(Mem *mem, Why bad) { return bad == SOLID_LEFT ? bad : solid_why(mem, "%s", bad); }

/// What was made of a mesh, no point of it farther from it than `by` or so, with the marks that were on it.
static void kept(Mem *mem, const Mesh *from, Mesh *m, double by, unsigned threads) {
    if (!net_marked(from)) return;
    Box3 b = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    mesh_box(from, &b);
    net_carry(mem, &from, 1, m, mostf((float)fabs(by) * 1.5f / mostf(len(sub(b.hi, b.lo)), 1e-6f), 0.02f), threads);
}

/// Bends, twists or tapers along an axis, between two places on it.
Why solid_warped(Mem *mem, Mesh *m, const ShapeWarp *w) {
    static const char *const NAME[] = {"bend", "twist", "taper"};
    Box3 box;
    if (!mesh_box(m, &box)) return "nothing to bend";
    if (w->axis > 2) return "a solid is bent along an axis there is not";
    size_t axis = w->axis, u = (axis + 1) % 3, v = (axis + 2) % 3;
    double a = w->has_from ? w->from : (double)box.lo.c[axis], b = w->has_to ? w->to : (double)box.hi.c[axis];
    if (b - a < 1e-9) return solid_why(mem, "%s() has no length along that axis: it goes from start=%.4g to end=%.4g, and the thing lies from %.4g to %.4g on %c", NAME[w->how], a, b, (double)box.lo.c[axis], (double)box.hi.c[axis], "xyz"[axis]);
    for (size_t i = 0; i < m->at.n; i++) {
        D3 p = wide(m->at.p[i]), q = p;
        double t = within((p.c[axis] - a) / (b - a), 0., 1.);
        switch (w->how) {
            case WARP_BEND: {                   // round an arc, toward the axis after next: a bar along x bends up in z
                double all = turned_deg64(w->amount), r = (b - a) / all, g = all * t, over = p.c[axis] - (a + t * (b - a)), side = r - p.c[v];
                q.c[axis] = a + side * sin(g) + over * cos(g);
                q.c[v] = r - side * cos(g) + over * sin(g);
                break;
            }
            case WARP_TWIST: {
                double g = turned_deg64(w->amount * t), s = sin(g), c = cos(g);
                q.c[u] = p.c[u] * c - p.c[v] * s;
                q.c[v] = p.c[u] * s + p.c[v] * c;
                break;
            }
            case WARP_TAPER: {
                double k = 1. + (w->amount - 1.) * t;
                q.c[u] *= k;
                q.c[v] *= k;
                break;
            }
        }
        m->at.p[i] = v3((float)q.c[0], (float)q.c[1], (float)q.c[2]);
    }
    return NULL;
}

static bool uv_only(const char *n) { return !strcmp(n, "uv"); }
static bool not_inner(const char *n) { return strcmp(n, "inner") != 0; }

static Why from_file(Mem *mem, const ShapeFile *f, const Makers *by, Mesh *out) {
    const char *const *mats = NULL;
    size_t n = 0;
    const Mesh *m = by->file ? by->file(by->of, f->path, &mats, &n) : NULL;
    if (!m) return solid_why(mem, "%s was not read", f->path);
    if (!f->only) *out = mesh_copy(mem, m);
    else {
        size_t which = 0;
        while (which < n && strcmp(mats[which], f->only)) which++;
        if (which == n) {
            const char *all = "";
            for (size_t i = 0; i < n; i++) all = solid_why(mem, "%s%s%s", all, i ? ", " : "", mats[i]);
            return solid_why(mem, "%s has no material %s; it has %s", f->path, f->only, all);
        }
        const Ids *mat = u32s(m, "mat");
        Mem own;
        mem_open(&own);
        Flags keep = flags(&own, faces_of(m));
        for (size_t t = 0; t < keep.n; t++) keep.p[t] = mat && t < mat->n && mat->p[t] == which;
        *out = mesh_keep(mem, m, keep);
        mem_close(&own);
    }
    if (!faces_of(out)) return solid_why(mem, "%s has no triangles", f->path);
    solid_layers(out, uv_only);
    set_f32(mem, out, "wear", BY_FACE, zeroes(mem, faces_of(out)));
    return NULL;
}

/// Whether a shape is copies that may lie in one another.
static bool copied(const Shape *s) {
    while (s->is == SHAPE_MOVED) s = s->of;
    return s->is == SHAPE_MODEL;
}

static Why mixed_with(Mem *mem, const ShapeMix *x, const Mesh *own, const Mesh *tools, unsigned threads, Mesh *out) {
    static const char *const NAME[] = {"cut", "join", "keep"};
    size_t n = x->with.n;
    Mem room;
    mem_open(&room);
    Shop *shop = shop_open(&room, threads);
    Body first, left;
    Bodies others = {0};
    Why bad = shop_body(shop, own, false, "the solid", &first);
    for (size_t i = 0; i < n && !bad; i++) {
        Body b;
        bad = shop_body(shop, &tools[i], x->how != MIX_JOIN, "what it is worked with", &b);
        if (bad) break;
        if (copied(&AT(x->with, i))) {          // bodies that lie in one another as one
            Bodies parts = shop_apart(shop, &room, b);
            if (parts.n > 1) b = shop_mix_all(shop, parts.p, parts.n, BODY_JOIN);
        }
        PUSH(&room, others, b);
    }
    if (!bad && !n && x->how != MIX_KEEP) bad = "nothing to work it with";
    if (!bad) {
        left = first;
        if (x->how == MIX_KEEP) for (size_t i = 0; i < n; i++) left = shop_mix(shop, left, AT(others, i), BODY_KEEP);
        else {
            Body tool = n > 1 ? shop_mix_all(shop, others.p, n, BODY_JOIN) : AT(others, 0);
            left = shop_mix(shop, first, tool, x->how == MIX_CUT ? BODY_CUT : BODY_JOIN);
        }
        bad = shop_empty(shop, left) ? solid_why(mem, "%s() leaves nothing", NAME[x->how]) : shop_mesh(shop, mem, left, out);
    }
    if (bad) bad = solid_why(mem, "%s", bad);
    shop_close(shop);
    if (!bad) {
        typedef struct { const Mesh **p; size_t n, cap; } Marked;
        Marked with = {0};
        if (net_marked(own)) PUSH(&room, with, own);
        for (size_t i = 0; i < n; i++) if (net_marked(&tools[i])) PUSH(&room, with, &tools[i]);
        net_carry(mem, with.p, with.n, out, 2e-3f, threads);
    }
    mem_close(&room);
    return bad;
}

/// What something wet lies on, as the engine thins it for the game: to the triangle, or that would cover what lies on it.
static Why bed(Mem *mem, const Shape *s, const Makers *by, Mesh *out) {
    Shape own;
    uint32_t tris;
    if (s->is != SHAPE_MOVED || !sculpt_fine(mem, s->of, by, &own, &tris) || !tris) return shape_mesh(mem, s, by, out);
    Mesh m;
    Why bad = shape_mesh(mem, &own, by, &m);
    if (bad) return bad;
    solid_layers(&m, not_inner);
    Xf since;
    const ShapeRows *rows = sculpt_rows(s->of, &since);
    if (rows && by->rows) { bad = by->rows(mem, &m, rows, &since, tris, by->threads, out); if (bad) return bad; }
    else *out = net_thin(mem, &m, tris, true, by->threads);
    mesh_move(mem, out, &s->moved);
    return NULL;
}
static Why spilled(Mem *mem, Mem *own, const ShapeSpill *s, const Makers *by, Mesh *out) {
    Mesh all = {0};
    for (size_t i = 0; i < s->on.n; i++) {
        Mesh m;
        Why bad = bed(own, &AT(s->on, i), by, &m);
        if (bad) return passed(mem, bad);
        Mesh t = mesh_triangulate(own, &m);
        mesh_add(own, &all, &t);
    }
    return solid_spill(mem, &all, &s->how, by->threads, out);
}

static Why worked(Mem *mem, Mem *own, const Shape *s, const Makers *by, Mesh *out) {
    unsigned threads = by->threads;
    Mesh m, plain;
    if (s->is == SHAPE_SPILL) return spilled(mem, own, &s->spill, by, out);
    if (!s->of) return "a solid made of nothing";
    Why bad = shape_mesh(own, s->of, by, &m);
    if (bad) return passed(mem, bad);
    switch (s->is) {
        case SHAPE_MIX: {
            Meshes tools = {0};
            for (size_t i = 0; i < s->mix.with.n; i++) {
                Mesh t;
                bad = shape_mesh(own, &AT(s->mix.with, i), by, &t);
                if (bad) return passed(mem, bad);
                PUSH(own, tools, t);
            }
            return mixed_with(mem, &s->mix, &m, tools.p, threads, out);
        }
        case SHAPE_MOVED: *out = mesh_copy(mem, &m); mesh_move(mem, out, &s->moved); return NULL;
        case SHAPE_BEVEL: bad = solid_bevel(mem, &m, &s->bevel, threads, out); if (!bad) kept(mem, &m, out, s->bevel.r, threads); return bad;
        case SHAPE_THICKEN: *out = solid_thickened(mem, &m, (float)s->thicken, threads); kept(mem, &m, out, s->thicken, threads); return NULL;
        case SHAPE_SMOOTH: {
            Mesh first = mesh_weld(own, &m, 1e-6f, threads), at = first;
            for (uint32_t i = 1; i < s->smooth.steps; i++) {
                if (at.corners.n > UINT32_MAX / 32) return "smooth() in more steps than a mesh can hold";
                at = solid_rounded(own, &at, s->smooth.sharp, threads);
            }
            *out = solid_rounded(mem, &at, s->smooth.sharp, threads);
            kept(mem, &first, out, 0., threads);
            return NULL;
        }
        case SHAPE_FEWER:
            if (s->fewer.rows && by->rows) return by->rows(mem, &m, s->fewer.rows, NULL, s->fewer.tris, threads, out);
            if (s->fewer.tris && s->fewer.error == 0. && sculpt_is_fine(s->of, by)) { *out = net_thin(mem, &m, s->fewer.tris, true, threads); return NULL; }
            plain = solid_plain(own, &m, threads);
            return solid_fewer(mem, &plain, s->fewer.tris, (float)s->fewer.error, out);
        case SHAPE_DENSE: bad = solid_densed(mem, &m, (float)s->dense, threads, out); if (!bad) kept(mem, &m, out, 0., threads); return bad;
        case SHAPE_WARP: *out = mesh_copy(mem, &m); return solid_warped(mem, out, &s->warp);
        case SHAPE_ROUGH: {
            *out = mesh_weld(mem, &m, 1e-6f, threads);
            V3s n = solid_normals(own, out);
            const ShapeRough *r = &s->rough;
            for (size_t i = 0; i < n.n; i++) {
                D3 p = wide(out->at.p[i]);
                double x = solid_noise(d3(p.c[0] / r->size, p.c[1] / r->size, p.c[2] / r->size), r->seed);
                out->at.p[i] = add(out->at.p[i], mul(n.p[i], (float)(r->amount * x)));
            }
            return NULL;
        }
        case SHAPE_STRUCK: bad = crack_dent(mem, &m, &s->struck, threads, out); if (!bad) kept(mem, &m, out, 2e-3, threads); return bad;
        case SHAPE_BURST:
            bad = solid_burst(own, &m, &s->burst, threads, &plain);
            if (bad) return passed(mem, bad);
            *out = solid_plain(mem, &plain, threads);
            return NULL;
        case SHAPE_SCULPT: return sculpt_run(mem, s->sculpt, &m, by, out);
        default: return "a shape of no known kind";
    }
}

static Why made_of(Mem *mem, const Shape *s, const Makers *by, Mesh *out) {
    if (by->go_on && !by->go_on(by->of)) return SOLID_LEFT;
    if (s->is <= SHAPE_MESH) return solid_basic(mem, s, out);
    if (s->is == SHAPE_FILE) return from_file(mem, &s->file, by, out);
    if (s->is >= SHAPE_CLOTH) return !by->make || s->is >= SHAPE_KINDS ? "nothing here makes such a shape" : by->make(by->of, mem, s, by, out);
    Mem own;
    mem_open(&own);
    Why bad = worked(mem, &own, s, by, out);
    mem_close(&own);
    return bad;
}
/// What is wrong is said with the line of the step it is wrong in, not only of the part that is made of it.
Why shape_mesh(Mem *mem, const Shape *s, const Makers *by, Mesh *out) {
    Why bad = made_of(mem, s, by, out);
    return !bad || bad == SOLID_LEFT || !s->line || !strncmp(bad, "line ", 5) ? bad : solid_why(mem, "line %u: %s", s->line, bad);
}

static void path_once(Mem *mem, const char *path, Paths *out) {
    for (size_t i = 0; i < out->n; i++) if (!strcmp(AT(*out, i), path)) return;
    PUSH(mem, *out, path);
}
void shape_files(Mem *mem, const Shape *s, void (*more)(void *of, const Shape *s, Paths *out), void *of, Paths *out) {
    if (s->is == SHAPE_FILE) { path_once(mem, s->file.path, out); return; }
    if (s->is >= SHAPE_CLOTH) { if (more) more(of, s, out); return; }
    if (s->is == SHAPE_SPILL) { for (size_t i = 0; i < s->spill.on.n; i++) shape_files(mem, &AT(s->spill.on, i), more, of, out); return; }
    if (s->is < SHAPE_MIX) return;
    if (s->of) shape_files(mem, s->of, more, of, out);
    if (s->is == SHAPE_MIX) for (size_t i = 0; i < s->mix.with.n; i++) shape_files(mem, &AT(s->mix.with, i), more, of, out);
}
