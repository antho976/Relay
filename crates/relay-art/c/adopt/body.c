// The form of a model from outside made sound: see AdoptAsk and AdoptTold.
#include "model/form.h"
#include "solid/net.h"
#include "mesh/winding.h"
#include "adopt/adopt.h"
#include <float.h>
const char *adopt_only(Mem *m, const AdoptFile *f, const char *name, Flags *keep);         // read.c
const Mesh *adopt_mesh(const AdoptFile *f);

static float long_of(const Mesh *m) { Box3 b; return mesh_box(m, &b) ? len(sub(b.hi, b.lo)) : 0.f; }
/// The piece each face is of: those that share a point.
static uint32_t root(Ids *up, uint32_t i) { while (AT(*up, i) != i) { AT(*up, i) = AT(*up, AT(*up, i)); i = AT(*up, i); } return i; }
typedef struct { const Winding *all; V3s at; Flags in; } Asking;
static void ask_some(void *of, size_t from, size_t to) { Asking *w = of; for (size_t i = from; i < to; i++) AT(w->in, i) = winding_at(w->all, AT(w->at, i)) > .5f; }
/// Pieces that lie wholly inside another are seen by nobody, nor is the wall of a hollow shut in one: they cost triangles and pictures. How many went.
static size_t unhide(Mem *m, Mesh *mesh, bool closed, unsigned threads) {
    enum { LOOKS = 48 };
    Mem own;
    mem_open(&own);
    Ids up = {0}, first = {0}, many = zeroes_u32(&own, mesh->at.n), of = {0};
    const size_t faces = faces_of(mesh);
    for (uint32_t i = 0; i < mesh->at.n; i++) PUSH(&own, up, i);
    for (size_t f = 0; f < faces; f++) { const Tri t = tri_at(mesh, f); for (int k = 1; k < 3; k++) { const uint32_t a = root(&up, t.v[0]), b = root(&up, t.v[k]); if (a != b) AT(up, a > b ? a : b) = a < b ? a : b; } }
    SIZED(&own, first, mesh->at.n);
    FILL(first, UINT32_MAX);
    size_t pieces = 0, went = 0;
    for (size_t f = 0; f < faces; f++) { const uint32_t r = root(&up, tri_at(mesh, f).v[0]); PUSH(&own, of, r); pieces += !AT(many, r); AT(many, r)++; }
    if (pieces > 1) {
        const float off = long_of(mesh) * 2e-4f;
        Winding all = winding_of(&own, mesh, threads);
        Asking w = {.all = &all};
        Ids whose = {0}, seen = zeroes_u32(&own, mesh->at.n);
        for (size_t f = 0; f < faces; f++) {
            const uint32_t r = AT(of, f), step = AT(many, r) / LOOKS + 1;
            if (AT(seen, r)++ % step) continue;
            const Tri t = tri_at(mesh, f);
            V3 mid = v3(0.f, 0.f, 0.f);
            for (int k = 0; k < 3; k++) mid = add(mid, mul(AT(mesh->at, t.v[k]), 1.f / 3.f));
            PUSH(&own, w.at, add(mid, mul(unit(face_way(mesh, f)), off)));
            PUSH(&own, whose, r);
        }
        SIZED(&own, w.in, w.at.n);
        share(w.at.n, 64, threads, ask_some, &w);
        Flags out = flags(&own, mesh->at.n), keep = flags(&own, faces);
        for (size_t i = 0; i < whose.n; i++) if (!w.in.p[i]) AT(out, whose.p[i]) = 1;
        if (closed) {
            Floats holds = zeroes(&own, mesh->at.n);
            const V3 mid = AT(mesh->at, 0);
            for (size_t f = 0; f < faces; f++) { const Tri t = tri_at(mesh, f); AT(holds, AT(of, f)) += dot(sub(AT(mesh->at, t.v[0]), mid), cross(sub(AT(mesh->at, t.v[1]), mid), sub(AT(mesh->at, t.v[2]), mid))); }
            for (size_t i = 0; i < holds.n; i++) if (holds.p[i] < 0.f) AT(out, i) = 0;
        }
        for (size_t f = 0; f < faces; f++) AT(keep, f) = AT(out, AT(of, f));
        for (size_t i = 0; i < mesh->at.n; i++) went += AT(many, i) && !AT(out, i);
        if (went && went < pieces) *mesh = mesh_keep(m, mesh, keep); else went = 0;
    }
    mem_close(&own);
    return went;
}

size_t adopt_hollows(Mem *m, Mesh *mesh, unsigned threads) {
    const Report r = mesh_report(mesh, threads);
    if (!r.inside_out || r.inside_out >= r.shells) return 0;
    Mem own;
    mem_open(&own);
    Ids up = {0};
    for (uint32_t i = 0; i < mesh->at.n; i++) PUSH(&own, up, i);
    const size_t faces = faces_of(mesh);
    for (size_t f = 0; f < faces; f++) for (uint32_t c = AT(mesh->from, f) + 1; c < AT(mesh->from, f + 1); c++) {
        const uint32_t a = root(&up, AT(mesh->corners, c - 1)), b = root(&up, AT(mesh->corners, c));
        if (a != b) AT(up, a > b ? a : b) = a < b ? a : b;
    }
    Floats holds = zeroes(&own, mesh->at.n);
    const V3 mid = AT(mesh->at, 0);
#define PIECE(f) root(&up, AT(mesh->corners, AT(mesh->from, f)))
    for (size_t f = 0; f < faces; f++) AT(holds, PIECE(f)) += dot(sub(AT(mesh->at, AT(mesh->corners, AT(mesh->from, f))), mid), face_way(mesh, f));
    Flags keep = flags(&own, faces);
    for (size_t f = 0; f < faces; f++) AT(keep, f) = AT(holds, PIECE(f)) >= 0.f;
#undef PIECE
    *mesh = mesh_keep(m, mesh, keep);
    mem_close(&own);
    return r.inside_out;
}
static size_t pieces_of(Mem *m, const Mesh *mesh) { const Net n = net_bare(m, mesh); return net_pieces(&n); }
static Why bodied(Mem *m, Mem *own, const AdoptFile *f, const AdoptAsk *a, unsigned threads, Mesh *out, AdoptTold *told) {
    const Mesh *all = adopt_mesh(f);
    Mesh mesh = *all;
    Why why;
    if (a->only) {
        Flags keep = {0};
        if ((why = adopt_only(own, f, a->only, &keep))) return why;
        mesh = mesh_keep(own, all, keep);
        if (!faces_of(&mesh)) return solid_why(own, "nothing of it is of material %s", a->only);
    }
    const Box3 box = adopt_box(f);
    const V3 wide_ = sub(box.hi, box.lo);
    const float size = long_of(&mesh);
    if (!(size > 0.f)) return "all of it lies in one point";
    told->was = wide_;
    told->tris = faces_of(&mesh);
    const Mesh welded = mesh_weld(own, &mesh, mostf(size * 2e-5f, 1e-9f), threads);
    const Report was = mesh_report(&welded, threads);
    told->open = was.open; told->crowded = was.crowded; told->turned = was.flipped + was.inside_out;
    const size_t pieces = pieces_of(own, &welded);
    Mesh whole_, now;
    Mend mend = {.loose = a->loose, .close = true, .weld = (double)mostf(size * 2e-5f, 1e-9f)};
    if ((why = order_mend(own, &welded, &mend, threads, &whole_))) return why;
    if (a->own && was.open) {
        // A hole is small beside what it is in. A sheet that is closed from rim to rim is a bag.
        const Net first = net_bare(own, &welded), after = net_bare(own, &whole_);
        mend.close = net_area(&after, threads) <= net_area(&first, threads) * 1.15f;
        if (!mend.close && (why = order_mend(own, &welded, &mend, threads, &whole_))) return why;
    }
    V3 at;
    const Net first_ = net_bare(own, &whole_);
    const bool closed = net_closed(&first_, threads, &at);
    told->hidden = unhide(own, &whole_, closed, threads);
    const size_t left = pieces_of(own, &whole_) + told->hidden;
    told->crumbs = pieces > left ? pieces - left : 0;
    if (a->skin > 0 || (a->skin < 0 && !closed)) {
        const Fuse fuse = {.cell = {true, a->cell > 0. ? a->cell : (double)size / 360.}, .has_tris = true, .tris = (uint32_t)within((double)faces_of(&whole_), 60000., 400000.)};
        why = closed ? form_fuse(own, &fuse, &whole_, 1, threads, &now) : "it cannot be closed";
        if (!why) { told->skinned = true; whole_ = now; }
        else if (a->skin > 0) return why;
    }
    const Report done = mesh_report(&whole_, threads);
    told->left = closed ? 0 : done.open + done.crowded;
    if (a->whole && !closed) return solid_why(own, "it is not closed, and its class in art.toml has to be: %zu open edges, the first at [%.4g, %.4g, %.4g]", done.open, (double)done.leak.c[0], (double)done.leak.c[1], (double)done.leak.c[2]);
    // Where in the file each point is, for its look.
    whole_.layers = (Layers){0};
    const AdoptMarks names = adopt_marks(a->path);
    for (int k = 0; k < 4; k++) {
        Data d = {.kind = OF_F32};
        d.f32 = (Floats){0};
        SIZED(own, d.f32, whole_.at.n);
        for (size_t i = 0; i < whole_.at.n; i++) d.f32.p[i] = k ? withinf((AT(whole_.at, i).c[k - 1] - box.lo.c[k - 1]) / mostf(wide_.c[k - 1], 1e-12f), 0.f, 1.f) : 1.f;
        const char *name = solid_why(own, MARK "%s", names.is[k]);
        if (!mesh_set(own, &whole_, name, BY_POINT, &d)) give_up("a mark for each point that is not");
    }
    V2s uv = {0};
    SIZED(own, uv, whole_.corners.n);
    FILL(uv, uv2(0.f, 0.f));
    set_v2(own, &whole_, "uv", BY_CORNER, uv);
    set_f32(own, &whole_, "wear", BY_FACE, zeroes(own, faces_of(&whole_)));
    if (a->own) { told->now = wide_; *out = mesh_copy(m, &whole_); return NULL; }
    // Up, then its front to where a front is, and then its size.
    Fit fit = {.pivot = "keep", .up = a->up};
    if ((why = order_fit(own, &whole_, &fit))) return why;
    const double turn = !strcmp(a->front, "x") ? -90. : !strcmp(a->front, "-x") ? 90. : !strcmp(a->front, "y") ? 180. : 0.;
    const Xf by = xf_at(d3(0., 0., 0.), d3(0., 0., turn));
    if (turn != 0.) mesh_move(own, &whole_, &by);
    fit = (Fit){.size = {a->size > 0., a->size}, .height = {a->height > 0., a->height}, .pivot = "base", .up = "z"};
    if ((why = order_fit(own, &whole_, &fit))) return why;
    Box3 b;
    if (mesh_box(&whole_, &b)) told->now = sub(b.hi, b.lo);
    *out = mesh_copy(m, &whole_);
    return NULL;
}
Why adopt_body(Mem *m, const AdoptFile *f, const AdoptAsk *a, unsigned threads, Mesh *out, AdoptTold *told) {
    Mem own;
    AdoptTold none;
    mem_open(&own);
    told = told ? told : &none;
    *told = (AdoptTold){0};
    Why why = bodied(m, &own, f, a, threads, out, told);
    if (why) why = solid_why(m, "%s", why);
    mem_close(&own);
    return why;
}
