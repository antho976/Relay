// `check low.glb high=heavy.npz`: a light model held to the heavy one its detail is to come from, whoever made the two. With a normal picture in the file: whether that shows what the heavy
// one does. Without: what a bake into its UVs would do, before anybody bakes. What is wrong is found by paint/proof.c, as for a recipe's own.
#include "service/body.h"
#include "ask/look.h"
#include "make/in.h"
#include "service/onto.h"
#include <string.h>

static const void *layer_of(const Mesh *m, const char *name, uint32_t kind, uint32_t by) {
    const Layer *l = mesh_layer(m, name);
    if (!l || l->by != by || l->data.kind != kind) return NULL;
    return kind == OF_V3 ? (const void *)l->data.v3.p : kind == OF_V2 ? (const void *)l->data.v2.p : (const void *)l->data.u32.p;
}
static size_t larger(size_t a, size_t b) { return a > b ? a : b; }
static const char *box_said(Mem *m, const Box3 *b) { const V3 s = sub(b->hi, b->lo); return jot_fmt(m, "%.3g x %.3g x %.3g m", (double)s.c[0], (double)s.c[1], (double)s.c[2]); }
static void found(Mem *m, ProbeFinds *to, const char *check, const char *message, const char *fix) {
    const ProbeSpots none = {0};
    PUSH(m, *to, ((ProbeFind){check, false, message, fix, none, NULL, false, {{0}, {0}, 0.f}}));
}
static const char *listed(Mem *m, const char *l, const char *more) { return *l ? jot_fmt(m, "%s, %s", l, more) : more; }

/// The file's triangles with what a bake asks of them: `part` the file's own; the UVs with their middle up, as the tool has them, moved as the file says its pictures are.
static Mesh light_of(Mem *m, const ProbeFile *f, V4s *tangent, unsigned threads) {
    Mesh o = mesh_of_tris(m, f->at, f->tris);
    Data uv = {.kind = OF_V2}, way = {.kind = OF_V3}, tan = {.kind = OF_V3}, mat = {.kind = OF_U32}, part = {.kind = OF_U32};
    const size_t n = f->tris.n;
    SIZED(m, uv.v2, n * 3); SIZED(m, way.v3, n * 3); SIZED(m, tan.v3, n * 3); SIZED(m, mat.u32, n); SIZED(m, part.u32, n);
    for (size_t p = 0; p < f->parts.n; p++) {
        const ProbePart *is = &f->parts.p[p];
        const ProbeMat *of = is->mat < f->mats.n ? &f->mats.p[is->mat] : NULL;
        ProbeTex x = {.size = {1., 1.}};
        if (of) for (int k = PROBE_KINDS; k--;) if (of->tex[k].image != PROBE_NONE) x = of->tex[k];
        if (of && of->tex[PROBE_NORMAL].image != PROBE_NONE) x = of->tex[PROBE_NORMAL];
        const double c = cos(x.turn), s = sin(x.turn);
        for (size_t t = is->from; t < is->to; t++) {
            mat.u32.p[t] = is->mat;
            part.u32.p[t] = (uint32_t)p;
            const V3 flat = unit(face_way(&o, t));
            for (size_t k = 0; k < 3; k++) {
                const uint32_t v = AT(f->tris, t).v[k];
                const V2 a = AT(f->uv, v);
                const double u = (double)a.c[0] * x.size[0], w = (double)a.c[1] * x.size[1];
                uv.v2.p[t * 3 + k] = (V2){{(float)(u * c + w * s + x.by[0]), (float)(1. - (w * c - u * s + x.by[1]))}};
                const V3 own = AT(f->way, v);
                way.v3.p[t * 3 + k] = is->has_way && dot(own, own) > .25f ? own : flat;
                tan.v3.p[t * 3 + k] = is->has_tan ? AT(f->tan, v) : v3(0.f, 0.f, 0.f);
            }
        }
    }
    if (!mesh_give(m, &o, "uv", BY_CORNER, &uv) || !mesh_give(m, &o, "normal", BY_CORNER, &way) || !mesh_give(m, &o, "tan", BY_CORNER, &tan) || !mesh_give(m, &o, "mat", BY_FACE, &mat) || !mesh_give(m, &o, "part", BY_FACE, &part)) give_up("a corner without its UV");
    // The points a file has twice for a seam are one: an edge has the faces of both its sides.
    o = mesh_weld(m, &o, 1e-6f, threads);
    const V2 *u = layer_of(&o, "uv", OF_V2, BY_CORNER);
    const V3 *t = layer_of(&o, "tan", OF_V3, BY_CORNER);
    if (!u || !t) give_up("a mesh that was given UVs and tangents has none");
    V2s all = {0};
    SIZED(m, all, o.corners.n);
    for (size_t i = 0; i < all.n; i++) all.p[i] = isfinite(u[i].c[0] + u[i].c[1]) ? u[i] : (V2){{0.f, 0.f}};
    *tangent = bake_tangents(m, &o, all);
    for (size_t i = 0; i < all.n; i++) {
        const float long_ = len(t[i]);
        if (long_ > .5f) tangent->p[i] = (V4){{t[i].c[0] / long_, t[i].c[1] / long_, t[i].c[2] / long_, long_ > 1.5f ? -1.f : 1.f}};
    }
    return o;
}
/// The light one with the heavy ones laid over it, whose stuffs are the light one's where they have the same name.
static Mesh both_of(Mem *m, const Mesh *low, const OntoHeavies *heavy, const ProbeFile *f) {
    const uint32_t *lmat = layer_of(low, "mat", OF_U32, BY_FACE), *lpart = layer_of(low, "part", OF_U32, BY_FACE);
    const V3 *lway = layer_of(low, "normal", OF_V3, BY_CORNER);
    V3s at = {0};
    Tris tris = {0};
    Data mats = {.kind = OF_U32}, part = {.kind = OF_U32}, normal = {.kind = OF_V3};
    size_t points = low->at.n, faces = faces_of(low);
    for (size_t i = 0; i < heavy->n; i++) { points += heavy->p[i].mesh.at.n; faces += faces_of(&heavy->p[i].mesh); }
    SIZED(m, at, points); SIZED(m, tris, faces); SIZED(m, mats.u32, faces); SIZED(m, part.u32, faces); SIZED(m, normal.v3, faces * 3);
    size_t point = 0, face = 0;
    for (size_t i = 0; i <= heavy->n; i++) {
        const OntoHeavy *h = i ? &heavy->p[i - 1] : NULL;
        const Mesh *is = h ? &h->mesh : low;
        const uint32_t *mat = h ? layer_of(is, "mat", OF_U32, BY_FACE) : lmat;
        const V3 *way = h ? layer_of(is, "normal", OF_V3, BY_CORNER) : lway;
        Ids same = {0};
        for (size_t k = 0; h && k < h->n; k++) {
            uint32_t x = 0;
            while (x < f->mats.n && strcmp(f->mats.p[x].name, h->names[k])) x++;
            PUSH(m, same, x < f->mats.n ? x : PROBE_NONE);
        }
        for (size_t t = 0; t < faces_of(is); t++, face++) {
            const V3 flat = unit(face_way(is, t));
            for (size_t k = 0; k < 3; k++) {
                tris.p[face].v[k] = is->corners.p[t * 3 + k] + (uint32_t)point;
                normal.v3.p[face * 3 + k] = way ? way[t * 3 + k] : flat;
            }
            mats.u32.p[face] = !h ? lmat[t] : mat && mat[t] < same.n ? same.p[mat[t]] : PROBE_NONE;
            part.u32.p[face] = h ? (uint32_t)f->parts.n : lpart[t];
        }
        for (size_t k = 0; k < is->at.n; k++) at.p[point + k] = is->at.p[k];
        point += is->at.n;
    }
    Mesh o = mesh_of_tris(m, at, tris);
    if (!mesh_give(m, &o, "mat", BY_FACE, &mats) || !mesh_give(m, &o, "part", BY_FACE, &part) || !mesh_give(m, &o, "normal", BY_CORNER, &normal)) give_up("a face without its stuff");
    return o;
}
static const char *percent(Mem *m, float x) { return jot_fmt(m, "%.0f %%", (double)floorf(x * 100.f)); }
const char *onto_held(Mem *m, const ProbeFile *f, const OntoHeavies *heavy_, size_t px, unsigned threads, ProbeFinds *out, ProbeSaid *said) {
    OntoHeavies heavy = {0};
    const char *called = "";
    size_t many = 0;
    Box3 b = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    for (size_t i = 0; i < heavy_->n; i++) {
        OntoHeavy h = heavy_->p[i];
        if (h.mesh.corners.n != faces_of(&h.mesh) * 3) h.mesh = mesh_triangulate(m, &h.mesh);
        if (!faces_of(&h.mesh) || mesh_wrong(&h.mesh)) return jot_fmt(m, "%s holds no triangles", h.called);
        Box3 one;
        mesh_box(&h.mesh, &one);
        b = i ? (Box3){lower(b.lo, one.lo), upper(b.hi, one.hi)} : one;
        many += faces_of(&h.mesh);
        called = listed(m, called, h.called);
        PUSH(m, heavy, h);
    }
    if (!heavy.n) return "there is no heavy model to hold it to";
    V4s tangent = {0};
    const Mesh low = light_of(m, f, &tangent, threads);
    if (!faces_of(&low)) return "yours has no surface to bake on: each of its triangles is only a line or a point";
    const Mesh both = both_of(m, &low, &heavy, f);
    High *h = bake_high(m, &both, (uint32_t)f->parts.n, &low, 0.f, threads);
    bake_high_grown(h, threads);
    ProbeSaid parts = {0};
    size_t laid = 0;
    float most_ = 0.f;
    bool judged = false;                                    // a normal picture of its own
    const char *not_ = "", *tiled = "";
    for (uint32_t p = 0; p < f->parts.n; p++) {
        PUSH(m, parts, f->parts.p[p].name);
        most_ = mostf(most_, bake_high_share(h, p));
        if (bake_high_laid(h, p)) laid++; else if (f->parts.p[p].to > f->parts.p[p].from) not_ = listed(m, not_, jot_fmt(m, "%s (%s)", f->parts.p[p].name, percent(m, bake_high_share(h, p))));
    }
    if (!laid && most_ < .25f) {
        Box3 a;
        mesh_box(&low, &a);
        const V3 off = sub(mul(add(b.lo, b.hi), .5f), mul(add(a.lo, a.hi), .5f));
        found(m, out, "bake_apart", jot_fmt(m, "%s does not lie on it: it is %s, yours %s, their middles %s apart, so rays find next to nothing", called, box_said(m, &b), box_said(m, &a), probe_mm(m, (double)len(off))),
            "export both from one place in one scene, at one size (a .glb is in metres, Y up)");
        bake_high_bare(h);
        return NULL;
    }
    if (*not_) PUSH(m, *said, jot_fmt(m, "not judged, for too little of it has %s over it: %s. A heavy model of several files: high=[each]", called, not_));
    for (uint32_t k = 0; k <= f->mats.n; k++) {
        Flags on = {0};
        SIZED(m, on, faces_of(&low));
        const uint32_t *mat = layer_of(&low, "mat", OF_U32, BY_FACE), *part = layer_of(&low, "part", OF_U32, BY_FACE);
        const char *name = k < f->mats.n ? f->mats.p[k].name : "no material";
        bool any = false, bare = false;
        for (size_t t = 0; t < on.n; t++) {
            const bool is = (k < f->mats.n ? mat[t] == k : mat[t] >= f->mats.n) && bake_high_laid(h, part[t]);
            on.p[t] = is && f->parts.p[part[t]].has_uv;
            any |= on.p[t]; bare |= is && !on.p[t];
        }
        if (bare) PUSH(m, *said, jot_fmt(m, "%s has no UVs: nothing can be baked on it", name));
        if (!any) continue;
        // Its own normal picture; else as large a picture as it wears, or was asked.
        Picture pic = {0};
        const char *why = NULL;
        size_t side = 0;
        const ProbeMat *x = k < f->mats.n ? &f->mats.p[k] : NULL;
        const ProbeImage *im = x && x->tex[PROBE_NORMAL].image < f->images.n ? &f->images.p[x->tex[PROBE_NORMAL].image] : NULL;
        const bool own = im && im->p && !px && look_picture(m, im->p, im->n, &pic, &why) && pic.px;
        for (int c = 0; x && !px && !own && c < PROBE_KINDS; c++) {
            Picture other = {0};
            const uint32_t i = x->tex[c].image;
            if (i < f->images.n && f->images.p[i].p && look_picture(m, f->images.p[i].p, f->images.p[i].n, &other, &why)) side = larger(side, larger(other.wide, other.high));
        }
        if (own) side = larger(pic.wide, pic.high);
        side = px ? px : side ? side : 2048;
        if (side < 16) continue;
        if (side > 8192) side = 8192;
        Layout layout;
        Wrong w = {0};
        if (!uv_kept(m, &low, on, (uint32_t)side, threads, &layout, &w)) { tiled = listed(m, tiled, name); continue; }
        for (size_t t = 0; t < on.n; t++) if (!on.p[t]) layout.piece.p[t] = NONE;
        Mem room;
        mem_open(&room);
        size_t twice;
        const Model model = bake_model(&room, &low, &layout, tangent);
        LIST(Rgba, Dots);
        Dots dots = {0};
        if (own) {
            SIZED(&room, dots, side * side);
            for (size_t r = 0; r < side; r++) for (size_t c = 0; c < side; c++) dots.p[r * side + c] = picture_dot(&pic, c * pic.wide / side, r * pic.high / side);
        }
        const BakeProof p = {.model = &model, .high = h, .faces = bake_raster(&room, &layout, side, 0, threads, &twice), .side = side, .kept = true, .picture = own ? dots.p : NULL, .bump = x ? x->bump : 1.f, .parts = parts.p};
        const BakeFlaws l = bake_proved(&room, &p, threads);
        for (size_t i = 0; i < l.n; i++) found(m, out, l.p[i].check, jot_fmt(m, "%s", l.p[i].message), jot_fmt(m, "%s", l.p[i].fix));
        mem_close(&room);
        judged |= own;
        PUSH(m, *said, jot_fmt(m, own ? "%s: its normal picture of %zu held to %zu triangles" : "%s: as a picture of %zu would be, baked from %zu triangles", name, side, many));
    }
    if (*tiled) PUSH(m, *said, jot_fmt(m, "%s: its UVs go outside the picture, so it is a tile and nothing is baked into it", tiled));
    bake_high_bare(h);
    // A steep side is steep in the picture too, and a bevel is no relief: what faces as the heavy one does is neither broken nor odd.
    bool off = !judged;
    for (size_t i = 0; i < out->n; i++) off |= !strcmp(out->p[i].check, "bake_off") || !strcmp(out->p[i].check, "bake_green");
    ProbeFinds left = {0};
    for (size_t i = 0; i < out->n; i++) if (off || (strcmp(out->p[i].check, "normal_broken") && strcmp(out->p[i].check, "normal_odd"))) PUSH(m, left, out->p[i]);
    *out = left;
    return NULL;
}

Tree *duty_onto(Duty *a, const ProbeFile *f, const Tree *high, ProbeFinds *out) {
    Mem *m = a->m;
    double px = 0.;
    if (jot_get(a->req, "px")->kind != JSON_NULL && (!duty_number(a->req, "px", &px) || !(px >= 16. && px <= 8192.))) return WRONG(a, "px is how large a picture is to be baked, 16 to 8192");
    RTextSpans files = {0};
    for (size_t i = 0; i < (high->kind == JSON_LIST ? high->n : 1); i++) {
        Text t;
        if (!jot_word(high->kind == JSON_LIST ? high->p[i].is : high, &t)) return WRONG(a, "high is a heavy model's file (.glb, .npz), or a list of them");
        PUSH(m, files, ((RTextSpan){.a = t}));
    }
    MakeReads read = {0};
    RSpan at = {0};
    const char *why = make_files(a->tool, m, a->root, &files, &read, &at);
    if (why) return WRONG(a, "%s", why);
    OntoHeavies l = {0};
    for (size_t i = 0; i < read.n; i++) PUSH(m, l, ((OntoHeavy){read.p[i].mesh, read.p[i].mats, read.p[i].n, read.p[i].name}));
    ProbeSaid said = {0};
    if ((why = onto_held(m, f, &l, (size_t)px, a->tool->threads, out, &said))) return WRONG(a, "%s", why);
    if (!duty_goes_on(a)) return WRONG(a, "it was stopped");
    Tree *o = jot_list(m);
    for (size_t i = 0; i < said.n; i++) jot_push(m, o, jot_words(m, jot_t(said.p[i])));
    return o;
}
