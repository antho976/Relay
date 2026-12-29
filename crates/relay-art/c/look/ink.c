// The line round a drawn thing: the thing itself once more, a hair larger and inside out, of a black that no light falls on. An engine leaves
// away what looks from it, so only what stands out past the thing is seen. It costs no pass of its own, and moves with what it is round.
#include "look/in.h"

void guise_inked(Mem *m, const RGuise *look, Guised *io, unsigned threads) {
    (void)threads;
    if (look->ink <= 0. || guise_is(look) == GUISE_REAL) return;
    Mem own;
    mem_open(&own);
    const size_t n = faces_of(&io->mesh);
    const Layer *l = mesh_layer(&io->mesh, "mat");
    Flags keep = {0};
    SIZED(&own, keep, n);
    for (size_t f = 0; f < n; f++) {
        const char *name = l && AT(l->data.u32, f) < io->mats.n ? io->mats.p[AT(l->data.u32, f)] : "";
        keep.p[f] = 1;
        for (size_t k = 0; k < io->worn.n; k++) if (recipe_is(io->worn.p[k].name, name) && (io->worn.p[k].sheer > .15 || io->worn.p[k].glass > .3 || io->worn.p[k].leaf.is || io->worn.p[k].cut.is)) keep.p[f] = 0;
    }
    if (io->hangs.n) {
        Mesh sewn_ = mesh_of_tris(&own, io->mesh.at, (Tris){0});
        sewn_.from = io->mesh.from; sewn_.corners = io->mesh.corners;
        sewn_ = mesh_weld(&own, &sewn_, 2e-5f, 1);
        if (faces_of(&sewn_) != n) sewn_ = io->mesh;
        // Eyes and teeth lie in what has the line.
        Ids piece = {0};
        const size_t many = guise_form_pieces(&own, &sewn_, &piece);
        Floats area = {0};
        SIZED(&own, area, many);
        FILL(area, 0.f);
        double all = 0.;
        for (size_t f = 0; f < n; f++) { const float a = len(face_way(&io->mesh, f)); AT(area, AT(piece, f)) += a; all += (double)a; }
        for (size_t f = 0; f < n; f++) if (AT(area, AT(piece, f)) < 4e-3f * (float)all && guise_tone_fine(io, AT(io->mesh.corners, f * 3)) > .5f) keep.p[f] = 0;
    } else {
        // Bricks, tiles, twigs by the hundred: the wall, the roof and the bough have a line, and each of them the one in its picture.
        Ids piece = {0};
        const size_t many = guise_form_pieces(&own, &io->mesh, &piece);
        // Ground, which has no back, has no outline either: it would be a second horizon over the first, and as many triangles again.
        V3s way = {0};
        Floats area = {0};
        SIZED(&own, way, many);
        SIZED(&own, area, many);
        FILL(way, v3(0.f, 0.f, 0.f));
        FILL(area, 0.f);
        for (size_t f = 0; f < n; f++) { const V3 w = face_way(&io->mesh, f); const uint32_t k = AT(piece, f); AT(way, k) = add(AT(way, k), w); AT(area, k) += len(w); }
        for (size_t f = 0; f < n; f++) { const uint32_t k = AT(piece, f); if (AT(area, k) > 60.f && len(AT(way, k)) > .5f * AT(area, k)) keep.p[f] = 0; }
        Box3 all;
        if (many > 90 && mesh_box(&io->mesh, &all)) {
            LIST(Box3, Boxes);
            Boxes b = {0};
            SIZED(&own, b, many);
            for (size_t i = 0; i < many; i++) b.p[i] = (Box3){{{HUGE_VALF, HUGE_VALF, HUGE_VALF}}, {{-HUGE_VALF, -HUGE_VALF, -HUGE_VALF}}};
            for (size_t f = 0; f < n; f++) for (size_t k = 0; k < 3; k++) { Box3 *x = &AT(b, AT(piece, f)); const V3 p = AT(io->mesh.at, AT(io->mesh.corners, f * 3 + k)); x->lo = lower(x->lo, p); x->hi = upper(x->hi, p); }
            for (size_t f = 0; f < n; f++) { const Box3 *x = &AT(b, AT(piece, f)); if (len(sub(x->hi, x->lo)) < .09f * len(sub(all.hi, all.lo))) keep.p[f] = 0; }
        }
    }
    // Points at one place go one way, whatever each wears: else the line opens at every seam.
    Mesh bare = mesh_of_tris(&own, io->mesh.at, (Tris){0});
    bare.from = io->mesh.from; bare.corners = io->mesh.corners;
    Data from = {.kind = OF_U32};
    from.u32 = (Ids){0};
    SIZED(&own, from.u32, io->mesh.at.n);
    for (uint32_t i = 0; i < from.u32.n; i++) from.u32.p[i] = i;
    if (!mesh_set(&own, &bare, "from", BY_POINT, &from)) give_up("points that do not know themselves");
    bare = mesh_keep(&own, &bare, keep);
    if (!faces_of(&bare)) { mem_close(&own); return; }
    const Layer *whose = mesh_layer(&bare, "from");
    Mesh sewn = bare;
    sewn.layers = (Layers){0};
    sewn = mesh_weld(&own, &sewn, 2e-5f, 1);
    const bool same = faces_of(&sewn) == faces_of(&bare);
    const V3s way = guise_form_ways(&own, same ? &sewn : &bare);
    Box3 box;
    if (!mesh_box(&bare, &box)) { mem_close(&own); return; }
    const V3 d = sub(box.hi, box.lo);
    // A line is as wide on all things a hand can hold; on one that is hardly larger than it, narrower, and wider on a house: that is seen from farther off.
    const float wide = leastf(mostf((float)look->ink, (io->hangs.n ? 0.f : .30f) * (float)look->ink * len(d)), .035f * len(d));
    V3s out = {0};
    SIZED(&own, out, bare.at.n);
    FILL(out, v3(0.f, 0.f, 0.f));
    // How far a point has to go so that its faces go `wide`: on a square corner farther than on a flat.
    Floats lean = {0};
    SIZED(&own, lean, same ? sewn.at.n : bare.at.n);
    FILL(lean, 1.f);
    const Mesh *on = same ? &sewn : &bare;
    for (size_t f = 0; f < faces_of(on); f++) { const V3 w = unit(face_way(on, f)); if (len(w) > .5f) for (size_t k = 0; k < 3; k++) { const uint32_t v = AT(on->corners, f * 3 + k); AT(lean, v) = leastf(AT(lean, v), mostf(dot(w, AT(way, v)), .45f)); } }
    for (size_t c = 0; c < bare.corners.n; c++) { const uint32_t v = AT(on->corners, c); AT(out, AT(bare.corners, c)) = mul(AT(way, v), wide / AT(lean, v)); }
    // On a face it is a thin pen's: there the line round an eye would be as wide as the eye.
    if (io->hangs.n) for (size_t i = 0; i < out.n; i++) out.p[i] = mul(out.p[i], 1.f - .68f * guise_tone_fine(io, AT(whose->data.u32, i)));
    Mesh hull = {0};
    V3s at = {0};
    Tris t = {0};
    for (size_t i = 0; i < bare.at.n; i++) PUSH(&own, at, add(bare.at.p[i], AT(out, i)));
    for (size_t f = 0; f < faces_of(&bare); f++) PUSH(&own, t, ((Tri){{AT(bare.corners, f * 3), AT(bare.corners, f * 3 + 2), AT(bare.corners, f * 3 + 1)}}));
    hull = mesh_of_tris(&own, at, t);
    Data mat = {.kind = OF_U32}, uv = {.kind = OF_V2}, color = {.kind = OF_RGBA8}, tw = {.kind = OF_F32}, tan_ = {.kind = OF_V3};
    mat.u32 = (Ids){0}; uv.v2 = (V2s){0}; color.rgba = (Rgbas){0}; tw.f32 = (Floats){0}; tan_.v3 = (V3s){0};
    for (size_t f = 0; f < t.n; f++) { PUSH(&own, mat.u32, (uint32_t)io->mats.n); for (int k = 0; k < 3; k++) { PUSH(&own, uv.v2, ((V2){{.5f, .5f}})); PUSH(&own, color.rgba, ((Rgba){{255, 255, 255, 255}})); PUSH(&own, tw.f32, 1.f); PUSH(&own, tan_.v3, v3(1.f, 0.f, 0.f)); } }
    guise_onto_normals(&own, &hull, 180.f);
    bool ok = mesh_set(&own, &hull, "mat", BY_FACE, &mat) && mesh_set(&own, &hull, "uv", BY_CORNER, &uv);
    if (mesh_layer(&io->mesh, "color")) ok = ok && mesh_set(&own, &hull, "color", BY_CORNER, &color);
    if (mesh_layer(&io->mesh, "tangent")) ok = ok && mesh_set(&own, &hull, "tangent", BY_CORNER, &tan_) && mesh_set(&own, &hull, "tangent_w", BY_CORNER, &tw);
    if (!ok) give_up("a line without a material");
    const uint32_t first = (uint32_t)io->mesh.at.n;
    if (!l) { Ids none = {0}; SIZED(m, none, n); FILL(none, 0); if (!mesh_set(m, &io->mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = none})) give_up("a material for each face that is not"); }
    mesh_add(m, &io->mesh, &hull);
    if (io->hangs.n) for (size_t i = 0; i < bare.at.n; i++) { const GuiseHang h = AT(io->hangs, AT(whose->data.u32, i)); PUSH(m, io->hangs, h); }
    if (io->morphs.n) {
        Ids to = {0};
        SIZED(&own, to, first);
        FILL(to, UINT32_MAX);
        for (uint32_t i = 0; i < bare.at.n; i++) AT(to, AT(whose->data.u32, i)) = first + i;
        for (size_t k = 0; k < io->morphs.n; k++) { GuiseMoves *of = &io->morphs.p[k]; const size_t had = of->n; for (size_t i = 0; i < had; i++) { const GuiseMove was = AT(*of, i); if (AT(to, was.v) != UINT32_MAX) PUSH(m, *of, ((GuiseMove){AT(to, was.v), was.by})); } }
    }
    PUSH(m, io->mats, "M_Ink");
    RStuff ink = {.name = recipe_words("M_Ink"), .ink = true};
    ink.color = (RD3Opt){true, d3(.012, .010, .014)};
    ink.rough = (RRealOpt){true, 1.};
    ink.metal = (RRealOpt){true, 0.};
    PUSH(m, io->worn, ink);
    mem_close(&own);
}
