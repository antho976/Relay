// See boned.h.
#include "fig/boned.h"
#include "bones/bones.h"

/// One of the recipe's parts as it was made, with no point where it goes by a bone it names; and the numbers its materials had.
typedef struct { Mesh mesh; uint32_t own, inner; } Made;
LIST(Made, Mades);
struct FigBoned { BonesFound found; Mades parts; bool file; };

/// Whether bones are found in it: not what is hung on one, worn or mounted.
static bool body_of(const RWorn *w) { return !w->bone.is && (!w->on || w->on->is == SPOT_AT) && !w->swing && !w->plumb.is && !w->bend; }
static bool named_in(const RTexts *l, const char *mat) { for (size_t i = 0; i < l->n; i++) if (recipe_is(l->p[i], mat)) return true; return false; }
static BonesAsk ask_of(Mem *m, const RRigRecipe *r) {
    BonesAsk o = {.each = r->each, .only = r->only, .parts = r->pieces, .has_root = r->root.is, .root = v3((float)r->root.v.c[0], (float)r->root.v.c[1], (float)r->root.v.c[2])};
    for (size_t i = 0; i < r->said.n; i++) {
        BonesSaid x = {.name = fig_word(m, r->said.p[i].name)};
        for (size_t k = 0; k < r->said.p[i].at.n; k++) { const D3 p = r->said.p[i].at.p[k]; PUSH(m, x.at, v3((float)p.c[0], (float)p.c[1], (float)p.c[2])); }
        PUSH(m, o.said, x);
    }
    for (size_t i = 0; i < r->many.n; i++) PUSH(m, o.many, ((BonesMany){fig_word(m, r->many.p[i].limb), r->many.p[i].bones}));
    for (size_t i = 0; i < r->drop.n; i++) PUSH(m, o.drop, fig_word(m, r->drop.p[i]));
    return o;
}
static Ids mats_of(const Mesh *mesh) { const Layer *l = mesh_layer(mesh, "mat"); return l && l->data.kind == OF_U32 ? l->data.u32 : (Ids){0}; }
bool fig_boned(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigBoned **out, RSpan *at, const char **why) {
    size_t cap = 0; FigBoned *b = mem_grow(m, NULL, &cap, 1, sizeof *b); Mesh all = {0}; Flags stiff = {0}; const RRigRecipe *g = r->rig; BonesAsk ask = ask_of(m, g); Flags known = {0};
    *b = (FigBoned){.file = faces_of(&f->mesh) > 0};
    if (r->human || r->beast || r->bird) { *at = r->rig->span; *why = "rig(): this body has bones of its own: one or the other, or two figures"; return false; }
    if (b->file) {
        const Ids mat = mats_of(&f->mesh);
        all.at = f->mesh.at; all.from = f->mesh.from; all.corners = f->mesh.corners;
        for (size_t t = 0; t < faces_of(&f->mesh); t++) PUSH(m, stiff, t < mat.n && named_in(&g->hard, AT(f->mats, mat.p[t])));
        ask.floor = true;
    }
    for (size_t i = 0; i < g->hard.n; i++) { bool is = false; for (size_t k = 0; k < r->parts.n; k++) is |= recipe_alike(r->parts.p[k].part.mat, g->hard.p[i]); for (size_t k = 0; k < f->mats.n; k++) is |= recipe_is(g->hard.p[i], f->mats.p[k]); PUSH(m, known, is); }
    for (size_t i = 0; i < known.n; i++) if (!known.p[i]) {
        const char *has = "";
        for (size_t k = 0; k < r->parts.n; k++) if (body_of(&r->parts.p[k])) has = rig_words(m, "%s%s%s", has, *has ? ", " : "", fig_word(m, r->parts.p[k].part.mat));
        for (size_t k = 0; k < f->mats.n; k++) has = rig_words(m, "%s%s%s", has, *has ? ", " : "", f->mats.p[k]);
        *at = g->span; *why = *has ? rig_words(m, "rig(hard=): nothing is of %s; there is %s", fig_word(m, g->hard.p[i]), has) : rig_words(m, "rig(hard=): nothing is of %s, as nothing is on this figure yet: f.add(solid, \"%s\") comes first", fig_word(m, g->hard.p[i]), fig_word(m, g->hard.p[i]));
        return false;
    }
    for (size_t i = 0; i < r->parts.n; i++) {
        const RWorn *w = &r->parts.p[i]; RPart p = w->part; Mesh made = {0};
        PUSH(m, b->parts, ((Made){0}));
        if (b->file || !body_of(w)) continue;
        *at = p.span;
        if (w->on) { const Xf put = xf_at(w->on->at, d3(0., 0., 0.)); p.xf = xf_after(&put, &p.xf); }
        // Its materials are numbered as they will be: each part's by its own, in their order.
        uint32_t own = 0, inner = 0; RTexts names = {0};
        for (size_t k = 0; k <= i; k++) { const RPart *q = &r->parts.p[k].part; for (int e = 0; e < 1 + q->inside.is; e++) { const Text t = e ? q->inside.v : q->mat; size_t j = 0; while (j < names.n && !recipe_alike(names.p[j], t)) j++; if (j == names.n) PUSH(m, names, t); if (k == i) { if (e) inner = (uint32_t)j; else own = inner = (uint32_t)j; } } }
        if (!n->part(n->of, m, &p, f->name, (uint32_t)i, own, inner, &made, why)) return false;
        b->parts.p[i] = (Made){made, own, inner};
        // The points alone: what is on them is no matter here.
        const uint32_t from = (uint32_t)all.at.n;
        for (size_t v = 0; v < made.at.n; v++) PUSH(m, all.at, made.at.p[v]);
        if (!all.from.n) PUSH(m, all.from, 0);
        for (size_t t = 0; t < faces_of(&made); t++) { for (uint32_t c = made.from.p[t]; c < made.from.p[t + 1]; c++) PUSH(m, all.corners, from + AT(made.corners, c)); PUSH(m, all.from, (uint32_t)all.corners.n); }
    }
    *at = g->span;
    if (!faces_of(&all)) { *why = "rig() finds bones in what is added with no bone= of its own, or in a base() file: there is nothing yet. f.add(shape, \"Skin\") first"; return false; }
    const char *bad = NULL;
    if (!bones_find(m, &all, &ask, n->threads, &b->found, &bad)) { *why = rig_words(m, "rig(): %s", bad); return false; }
    f->joints = (Joints){0};
    for (size_t i = 0; i < b->found.joints.n; i++) PUSH(m, f->joints, b->found.joints.p[i]);
    for (size_t i = 0; i < b->found.notes.n; i++) PUSH(m, f->notes, b->found.notes.p[i]);
    if (b->file) {
        if (f->clips.n) PUSH(m, f->notes, "rig() puts new bones in place of the file's: its clips went with those");
        f->clips = (Clips){0}; f->guest = (typeof(f->guest)){0}; f->also = (typeof(f->also)){0}; f->loose = 0;
        f->skin = bones_hold(m, &b->found, &all, stiff, n->threads);
    }
    *out = b;
    return true;
}
bool fig_boned_is(const FigBoned *b, size_t part) { return b && part < b->parts.n && b->parts.p[part].mesh.at.n; }
const Mesh *fig_boned_part(const FigBoned *b, size_t part, size_t at, uint32_t own, uint32_t inner) { const Made *x = fig_boned_is(b, part) ? &b->parts.p[part] : NULL; return x && at == part && x->own == own && x->inner == inner ? &x->mesh : NULL; }
Ats fig_boned_bends(Mem *m, const FigBoned *b) {
    Ats o = {0};
    for (size_t i = 0; b && !b->found.pieces.n && i < b->found.rows.n; i++) for (size_t k = 1; k < b->found.rows.p[i].joints.n; k++) PUSH(m, o, b->found.rows.p[i].first + k);
    return o;
}
bool fig_boned_body(Mem *m, const FigBoned *b, const RFigureRecipe *r, Figure *under, unsigned threads) {
    if (!b || b->file) return false;
    Mesh all = {0}; Flags stiff = {0};
    for (size_t i = 0; i < b->parts.n; i++) {
        const Mesh *x = &b->parts.p[i].mesh; const uint32_t from = (uint32_t)all.at.n; const bool hard = named_in(&r->rig->hard, fig_word(m, r->parts.p[i].part.mat));
        for (size_t v = 0; v < x->at.n; v++) PUSH(m, all.at, x->at.p[v]);
        if (!all.from.n) PUSH(m, all.from, 0);
        for (size_t t = 0; t < faces_of(x); t++) { for (uint32_t c = x->from.p[t]; c < x->from.p[t + 1]; c++) PUSH(m, all.corners, from + AT(x->corners, c)); PUSH(m, all.from, (uint32_t)all.corners.n); PUSH(m, stiff, hard); }
    }
    bool worn = r->clothes.n || r->panels.n || r->plates.n;
    for (size_t i = 0; i < r->parts.n; i++) worn |= !fig_boned_is(b, i) && !(r->parts.p[i].bone.is && !recipe_is(r->parts.p[i].bone.v, "body"));
    if (!worn) return false;
    *under = (Figure){.mesh = mesh_triangulate(m, &all)};
    under->skin = bones_hold(m, &b->found, &all, stiff, threads);
    return true;
}
Hangs fig_boned_held(Mem *m, const FigBoned *b, const RFigureRecipe *r, const Mesh *mesh, Ids part, Flags found, uint32_t first, unsigned threads) {
    // Of those parts alone: what else there is has bones of its own.
    Ids to = {0}, from = {0}; Mesh one = {0}; Flags stiff = {0}; Hangs o = {0};
    SIZED(m, to, mesh->at.n); FILL(to, UINT32_MAX);
    PUSH(m, one.from, 0);
    for (size_t t = 0; t < part.n; t++) {
        if (!AT(found, part.p[t])) continue;
        for (uint32_t c = mesh->from.p[t]; c < mesh->from.p[t + 1]; c++) { const uint32_t v = AT(mesh->corners, c); if (AT(to, v) == UINT32_MAX) { to.p[v] = (uint32_t)one.at.n; PUSH(m, one.at, mesh->at.p[v]); PUSH(m, from, v); } PUSH(m, one.corners, to.p[v]); }
        PUSH(m, one.from, (uint32_t)one.corners.n);
        PUSH(m, stiff, part.p[t] >= first && named_in(&r->rig->hard, fig_word(m, AT(r->parts, part.p[t] - first).part.mat)));
    }
    const Hangs is = bones_hold(m, &b->found, &one, stiff, threads);
    SIZED(m, o, mesh->at.n); FILL(o, rig_hang((Shares){0}));
    for (size_t v = 0; v < is.n; v++) o.p[from.p[v]] = is.p[v];
    return o;
}
